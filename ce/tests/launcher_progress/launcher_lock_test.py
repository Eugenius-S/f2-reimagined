"""Two real launcher processes, loopback releases and disposable Windows installs."""

import contextlib
import ctypes
from ctypes import wintypes
import functools
import hashlib
import msvcrt
import os
from pathlib import Path
import shutil
import subprocess
import sys
import threading
import time
import unittest

from launcher_install_test import LAUNCHER, LauncherFixture, ReleaseHandler
from launcher_recovery_test import BACKUPS, BUILD_FILES, MANIFEST, MARKER, write_receipt
from launcher_text_ui_test import CALLBACK, user

EXPORTER = Path(sys.argv.pop(1)).resolve()
LOCK = "f2reimagined.lock"
OLD_LAUNCHER = "Fallout 2 Reimagined.exe.old"
BUSY = "game folder is busy"

kernel = ctypes.WinDLL("kernel32", use_last_error=True)
kernel.CreateFileW.argtypes = (wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD,
                              wintypes.LPVOID, wintypes.DWORD, wintypes.DWORD, wintypes.HANDLE)
kernel.CreateFileW.restype = wintypes.HANDLE


def read_bytes(path):
    if path.name != LOCK:
        return path.read_bytes()
    # The reader must share the writer's write and delete access.
    handle = kernel.CreateFileW(str(path), 0x80000000, 7, None, 3, 0, None)
    if handle == wintypes.HANDLE(-1).value:
        raise ctypes.WinError(ctypes.get_last_error())
    with os.fdopen(msvcrt.open_osfhandle(handle, os.O_RDONLY | os.O_BINARY), "rb") as file:
        return file.read()


def tree(root):
    return {p.relative_to(root).as_posix(): read_bytes(p) if p.is_file() else None
            for p in root.rglob("*")}


def digest(snapshot):
    contents = repr(sorted(snapshot.items())).encode("utf-8")
    return hashlib.sha256(contents).hexdigest()


class PausedRelease(ReleaseHandler):
    def do_GET(self):
        if self.path == "/hold/version.txt":
            self.server.holding.set()
            if not self.server.resume.wait(timeout=90):
                self.send_error(503)
                return
        self.path = self.path.removeprefix("/hold")
        try:
            super().do_GET()
        except (ConnectionResetError, ConnectionAbortedError, BrokenPipeError):
            # The fixture deliberately terminates this launcher.
            pass


class LockTests(LauncherFixture):
    def setUp(self):
        super().setUp()
        self.server.holding = threading.Event()
        self.server.resume = threading.Event()
        self.server.RequestHandlerClass = functools.partial(PausedRelease, directory=str(self.release))
        config = b"[system]\r\nlanguage=russian\r\nmaster_patches=profiles\\Player Path\\data\n"
        (self.root / "fallout2.cfg").write_bytes(config)
        (self.root / "mods").mkdir()
        (self.root / "mods" / "mods_order.txt").write_bytes(b"player.dat\r\nrpu_russian.dat\r\n")
        (self.root / "mods" / "rpu_russian.dat").write_bytes(b"fixture translation")
        (self.root / "SAVEGAME").mkdir()
        (self.root / "SAVEGAME" / "save.dat").write_bytes(b"fixture save")

    def wait_until(self, condition, timeout=15):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            found = condition()
            if found:
                return found
            time.sleep(0.025)
        self.fail("timed out waiting for " + condition.__name__)

    def run_at(self, *args, root=None, cwd=None, language="en"):
        command = self.command(language, "--release-info-url", self.url + "/notes.json", *args)
        if root is not None:
            command[2] = str(root)
        result = subprocess.run(command, env=self.env, cwd=cwd, capture_output=True, timeout=15)
        return result.returncode, (result.stdout + result.stderr).decode("utf-8", errors="replace")

    def assert_unchanged(self, before, label):
        after = tree(self.root)
        self.assertEqual(before, after, label)
        print(f"{label}: {len(before)} entries, SHA-256 before={digest(before)} after={digest(after)}", flush=True)

    def assert_busy(self, before, *args, root=None, cwd=None, language="en"):
        code, output = self.run_at(*args, root=root, cwd=cwd, language=language)
        self.assertEqual(code, 3, output)
        self.assertIn(BUSY if language == "en" else "папка игры занята", output)
        self.assert_unchanged(before, f"CLI {args or ('update',)} via {root or 'absolute root'}")

    @contextlib.contextmanager
    def worker(self, *args, stdout=subprocess.PIPE):
        with subprocess.Popen(self.command("en", *args), env=self.env,
                              stdout=stdout, stderr=subprocess.STDOUT) as process:
            try:
                yield process
            finally:
                if process.poll() is None:
                    process.kill()
                process.communicate(timeout=15)

    @contextlib.contextmanager
    def paused_update(self):
        with self.worker("--update-url", self.url + "/hold") as process:
            try:
                self.assertTrue(self.server.holding.wait(timeout=15), "worker did not reach the HTTP gate")
                self.assertTrue((self.root / LOCK).is_file())
                yield process
            finally:
                self.server.resume.set()

    def seed_recovery(self):
        backup = self.root / BACKUPS / "old-build"
        backup.mkdir(parents=True)
        for name in BUILD_FILES:
            if (self.root / name).is_file():
                shutil.copyfile(self.root / name, backup / name)
        write_receipt(backup)
        (self.root / "ce.dat").write_bytes(b"partially replaced")
        (backup.parent / MANIFEST).write_bytes(b"Y ce.dat\nEND 1\n")
        (backup.parent / MARKER).write_bytes(b"old-build\n")

    def test_cli_modes_and_aliases_with_a_live_worker(self):
        junction = self.base / "game-junction"
        subprocess.run(["cmd.exe", "/d", "/c", "mklink", "/J", str(junction), str(self.root)],
                       check=True, capture_output=True)
        self.addCleanup(os.rmdir, junction)
        other = self.base / "other-game"
        shutil.copytree(self.root, other)

        with self.paused_update() as owner:
            (self.root / OLD_LAUNCHER).write_bytes(b"stale launcher cleanup target")
            before = tree(self.root)
            for args in ((), ("--force-export",), ("--rollback",), ("--uninstall",),
                         ("--restoration-project",), ("--remove-restoration-project",),
                         ("--russian",), ("--remove-russian",), ("--recover-text",),
                         ("--text-translation", "official"), ("--text-translation", "original"),
                         ("--voice-translation", "vanilla-1c"), ("--voice-translation", "original"),
                         ("--text-translation", "official", "--text-with-install")):
                with self.subTest(args=args):
                    self.assert_busy(before, *args)
            self.assert_busy(before, root=str(self.root).upper())
            self.assert_busy(before, root=self.root.name, cwd=self.base)
            self.assert_busy(before, root=junction, language="ru")

            code, output = self.run_at("--check-release")
            self.assertEqual(code, 0, output)
            self.assertIn("RELEASE_VERSION:new-build", output)
            self.assert_unchanged(before, "read-only check")
            code, output = self.run_at(root=other)
            self.assertEqual(code, 0, output)
            self.assertEqual((other / "version.txt").read_bytes(), b"new-build")
            self.assertIsNone(owner.poll())
            self.assert_unchanged(before, "second installation updated independently")

            self.server.resume.set()
            output, _ = owner.communicate(timeout=20)
            self.assertEqual(owner.returncode, 0, output)
        self.assertFalse((self.root / LOCK).exists())
        self.assertEqual((self.root / "version.txt").read_bytes(), b"new-build")
        for keep in ("fallout2.cfg", "SAVEGAME/save.dat", "mods/mods_order.txt", "mods/rpu_russian.dat", OLD_LAUNCHER):
            self.assertEqual(read_bytes(self.root / keep), before[keep])

    def test_kill_releases_lock_and_allows_real_recovery_and_update(self):
        with self.paused_update() as owner:
            self.seed_recovery()
            before = tree(self.root)
            self.assert_busy(before, "--recover-update")
            self.assert_busy(before, "--rollback")
            self.assert_busy(before)
            owner.kill()
            owner.communicate(timeout=10)
        self.assertFalse((self.root / LOCK).exists())
        code, output = self.run_at("--recover-update")
        self.assertEqual(code, 0, output)
        self.assertFalse((self.root / BACKUPS / MARKER).exists())
        self.assertFalse((self.root / BACKUPS / MANIFEST).exists())
        self.assertEqual((self.root / "ce.dat").read_bytes(), b"old-build")
        self.assertEqual((self.root / "version.txt").read_bytes(), b"old-build")
        code, output = self.run_at()
        self.assertEqual(code, 0, output)
        self.assertEqual((self.root / "version.txt").read_bytes(), b"new-build")
        self.assertFalse((self.root / LOCK).exists())

    def test_orphaned_writing_child_keeps_ownership_until_it_exits(self):
        ready = self.base / "export.log"
        gate = self.base / "export.gate"
        gate.touch()
        self.env.update(F2R_RP_EXPORT_LOG=str(ready), F2R_RP_EXPORT_GATE=str(gate))
        self.payload["scene-exporter.exe"] = EXPORTER.read_bytes()
        self.package()
        trace = self.base / "worker.log"
        # The worker logs the full download before reaching the exporter.
        # An unread stdout pipe can fill before that gate on Windows.
        with trace.open("wb") as output, self.worker(stdout=output) as owner:
            try:
                self.wait_until(lambda: ready.is_file() or owner.poll() is not None)
                self.assertTrue(ready.is_file(), trace.read_bytes())
                owner.kill()
                owner.wait(timeout=10)
                code, output = self.run_at("--recover-update")
                self.assertEqual(code, 3, output)
                self.assertIn(BUSY, output)
            finally:
                gate.unlink(missing_ok=True)
        self.wait_until(lambda: not (self.root / LOCK).exists())
        self.assertEqual((self.root / "mod-cache/scene/fixture-scene.txt").read_bytes(), b"vanilla")
        code, output = self.run_at("--recover-update")
        self.assertEqual(code, 0, output)

    def test_preexisting_lock_name_keeps_user_bytes(self):
        (self.root / LOCK).write_bytes(b"user file that must not be removed")
        before = tree(self.root)
        code, output = self.run_at()
        self.assertEqual(code, 1, output)
        self.assertIn("cannot lock the game folder", output)
        self.assert_unchanged(before, "pre-existing lock name")

    @contextlib.contextmanager
    def gui(self, exe=LAUNCHER, auto=False, settings=None, default_settings=False, discover_root=False):
        if default_settings:
            settings = Path(self.env["APPDATA"]) / "Fallout2Reimagined/launcher.ini"
            settings.parent.mkdir(parents=True, exist_ok=True)
            settings.write_text(f"[launcher]\nlanguage=en\nauto_updates={int(auto)}\ngame_root={self.root}\n",
                                encoding="utf-8")
        elif settings is None:
            settings = self.base / "launcher-test.ini"
            settings.write_text(f"[launcher]\nlanguage=en\nauto_updates={int(auto)}\n", encoding="ascii")
        args = [str(exe), "--ui", "--no-activate", "--update-url", self.url,
                "--release-info-url", self.url + "/notes.json"]
        if not discover_root:
            args += ["--game-root", str(self.root)]
        if not default_settings:
            args += ["--settings-file", str(settings)]
        with subprocess.Popen(args, env=self.env) as process:
            def window_with(control):
                matches = []

                @CALLBACK
                def find(hwnd, _):
                    pid = wintypes.DWORD()
                    user.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
                    if pid.value == process.pid and user.GetDlgItem(hwnd, control):
                        matches.append(hwnd)
                    return True

                user.EnumWindows(find, 0)
                return matches[0] if matches else None

            window = None
            try:
                # The status control is created before the action buttons.
                window = self.wait_until(lambda: (hwnd := window_with(1013))
                                         and user.GetDlgItem(hwnd, 1008) and hwnd)
                yield window, window_with
            finally:
                if window:
                    user.PostMessageW(window, 0x10, 0, 0)  # WM_CLOSE
                try:
                    process.wait(timeout=8)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait(timeout=8)

    def status_is(self, window, phrase):
        status = ctypes.create_unicode_buffer(1024)
        user.SendMessageW(user.GetDlgItem(window, 1008), 0xD, len(status), ctypes.addressof(status))
        return phrase.casefold() in status.value.casefold()

    def click(self, window, control):
        user.SendMessageW(window, 0x111, control, user.GetDlgItem(window, control))

    def confirm_uninstall(self, window, window_with):
        self.assertTrue(user.PostMessageW(window, 0x111, 1013, user.GetDlgItem(window, 1013)))
        dialog = self.wait_until(lambda: window_with(6))  # IDYES
        self.click(dialog, 6)
        self.wait_until(lambda: not window_with(6))

    def assert_ui_busy(self, window, before, label):
        self.wait_until(lambda: self.status_is(window, "Game folder is busy"))
        self.assert_unchanged(before, label)

    def test_ui_writers_use_the_same_lock(self):
        with self.paused_update():
            with self.gui() as (window, dialogs):
                def blocked(button, label, choice=None):
                    before = tree(self.root)
                    if choice is None:
                        self.click(window, button)
                    else:
                        combo = user.GetDlgItem(window, button)
                        self.assertEqual(user.SendMessageW(combo, 0x14E, choice, 0), choice)
                        user.SendMessageW(window, 0x111, button | (1 << 16), combo)
                    self.assert_ui_busy(window, before, label)

                blocked(1012, "UI install or update")
                blocked(1004, "UI remove text", choice=0)
                blocked(1017, "UI change voice", choice=1)
                blocked(1005, "UI install RP")
                (self.root / "mods/rpu.dat").write_bytes(b"fixture RP")
                blocked(1005, "UI remove RP")
                (self.root / "mods/rpu.dat").unlink()
                before = tree(self.root)
                self.confirm_uninstall(window, dialogs)
                self.assert_ui_busy(window, before, "UI confirmed uninstall")
                (self.root / ".f2r-text-transaction").mkdir()
                blocked(1014, "UI Play triggers text recovery")
                (self.root / ".f2r-text-transaction").rmdir()

            before = tree(self.root)
            with self.gui(auto=True) as (window, _):
                self.assert_ui_busy(window, before, "UI automatic update")
            self.seed_recovery()
            before = tree(self.root)
            with self.gui() as (window, _):
                self.assert_ui_busy(window, before, "UI automatic interrupted-update recovery")

    def test_running_installed_launcher_cleanup_keeps_the_lock(self):
        self.root = self.root.rename(self.base / "game %fixture%")
        installed = self.root / "Fallout 2 Reimagined.exe"
        shutil.copyfile(LAUNCHER, installed)
        with self.held_image(installed):
            with self.gui(exe=installed, default_settings=True) as (window, dialogs):
                self.confirm_uninstall(window, dialogs)
                self.wait_until(lambda: list(self.root.glob("f2r*.tmp")))
                user.PostMessageW(window, 0x10, 0, 0)  # Also try closing while helper startup is pending.
                code, output = self.run_at("--recover-update")
                self.assertEqual(code, 3, output)
                self.assertIn(BUSY, output)
        self.wait_for_launcher_cleanup()
        self.assertFalse(installed.exists())
        self.assertFalse((Path(self.env["APPDATA"]) / "Fallout2Reimagined/launcher.ini").exists())
        code, output = self.run_at("--recover-update")
        self.assertEqual(code, 0, output)

    def test_automatic_update_then_relaunch_replacement_from_installation(self):
        previous = os.environ.get("F2R_314_PREVIOUS_LAUNCHER")
        newer = LAUNCHER.read_bytes()
        older = Path(previous).read_bytes() if previous else newer + b"older fixture image"
        self.assertNotEqual(older, newer)
        installed = self.root / "Fallout 2 Reimagined.exe"
        installed.write_bytes(older)
        settings = self.base / "automatic-update.ini"
        settings.write_bytes(b"[launcher]\nlanguage=en\nauto_updates=0\n")
        with self.gui(exe=installed, settings=settings) as (window, _):
            self.wait_until(lambda: self.status_is(window, "A newer build is available"))
            self.assertEqual((self.root / "version.txt").read_bytes(), b"old-build")
            self.assertEqual(installed.read_bytes(), older)
            self.click(window, 1006)  # Enable auto-update through the checkbox.
            self.assertIn(b"auto_updates=1", settings.read_bytes())
            self.assertEqual(installed.read_bytes(), older)
        with self.gui(exe=installed, settings=settings) as (window, _):
            self.wait_until(lambda: self.status_is(window, "Installation complete"))
            self.assertEqual((self.root / "version.txt").read_bytes(), b"new-build")
            self.assertEqual(installed.read_bytes(), newer)
        with self.gui(exe=installed, settings=settings) as (window, _):
            self.wait_until(lambda: self.status_is(window, "up to date"))
            self.assertEqual(installed.read_bytes(), newer)
        print("installed older SHA256", hashlib.sha256(older).hexdigest(), flush=True)
        print("relaunched replacement SHA256", hashlib.sha256(newer).hexdigest(), flush=True)

    def test_recovery_exe_opens_if_the_installed_launcher_name_is_missing(self):
        self.seed_recovery()
        marker = self.root / BACKUPS / MARKER
        backup = marker.parent / marker.read_text().strip()
        launcher = self.root / "Fallout 2 Reimagined.exe"
        original = LAUNCHER.read_bytes() + b"previous installed launcher"
        (backup / launcher.name).write_bytes(original)
        write_receipt(backup)
        journal = marker.parent / MANIFEST
        paths = journal.read_text().splitlines()[:-1]
        paths.append("Y " + launcher.name)
        journal.write_text("\n".join(paths + [f"END {len(paths)}", ""]), encoding="ascii")
        swap = marker.parent / "launcher-swap"
        swap.mkdir()
        # The old file has been moved aside and the candidate is staged.
        # Stop at this exact disk state, before the second rename.
        (swap / "f2r1234.tmp").write_bytes(original)
        shutil.copyfile(LAUNCHER, swap / "f2s1234.tmp")
        rescue = swap / "Recover F2R.exe"
        shutil.copyfile(LAUNCHER, rescue)
        self.assertFalse(launcher.exists())
        with self.gui(exe=rescue, discover_root=True) as (window, _):
            self.wait_until(lambda: self.status_is(window, "Previous build restored"))
            self.assertEqual(launcher.read_bytes(), original)
            self.assertFalse(marker.exists())
        code, output = self.run_at("--recover-update")
        self.assertEqual(code, 0, output)
        self.assertEqual(list(swap.iterdir()), [])

    def test_keyboard_moves_the_active_row_in_the_open_text_dropdown(self):
        (self.root / "fallout2-ce.exe").unlink()
        with self.gui() as (window, _):
            self.wait_until(lambda: self.status_is(window, "Press Install / Update"))
            combo = user.GetDlgItem(window, 1004)
            self.assertGreater(user.SendMessageW(combo, 0x146, 0, 0), 1)  # CB_GETCOUNT
            self.assertEqual(user.SendMessageW(combo, 0x14E, 0, 0), 0)  # CB_SETCURSEL
            self.assertTrue(user.SendMessageW(combo, 0x14F, 1, 0))  # CB_SHOWDROPDOWN
            user.SendMessageW(combo, 0x100, 0x28, 0)  # WM_KEYDOWN, VK_DOWN
            user.SendMessageW(combo, 0x101, 0x28, 0)  # WM_KEYUP
            self.assertEqual(user.SendMessageW(combo, 0x147, 0, 0), 1)  # CB_GETCURSEL
            self.assertTrue(user.SendMessageW(combo, 0x157, 0, 0))  # CB_GETDROPPEDSTATE
            user.SendMessageW(combo, 0x14F, 0, 0)

    def test_redirected_ui_settings_use_the_installation_lock(self):
        junction = self.base / "settings-junction"
        subprocess.run(["cmd.exe", "/d", "/c", "mklink", "/J", str(junction), str(self.root)],
                       check=True, capture_output=True)
        self.addCleanup(os.rmdir, junction)
        settings = junction / "launcher-test.ini"
        settings.write_bytes(b"[launcher]\r\nlanguage=en\r\nauto_updates=0\r\n")
        with self.paused_update():
            before = tree(self.root)
            with self.gui(settings=settings) as (window, _):
                self.assert_unchanged(before, "UI startup settings through junction")
                self.click(window, 1006)  # Auto-update preference writes only the INI.
                self.assert_ui_busy(window, before, "UI preference with settings through junction")
                self.click(window, 1012)
                self.assert_ui_busy(window, before, "UI update with settings through junction")
            self.assert_unchanged(before, "UI close with settings through junction")
        with self.gui(settings=settings):
            def settings_written():
                try:
                    return b"game_root=" in settings.read_bytes()
                except PermissionError as error:
                    # The Windows INI writer can briefly deny a concurrent read.
                    if error.errno != 13 or getattr(error, "winerror", None) not in (None, 32, 33):
                        raise
                    return False

            self.wait_until(settings_written)


if __name__ == "__main__":
    unittest.main()
