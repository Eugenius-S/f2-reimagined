"""Windows launcher integration checks: local HTTP packages and disposable installs only."""

import contextlib
import ctypes
from ctypes import wintypes
import hashlib
import functools
import http.server
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import threading
import time
import unittest
import zipfile

sys.stdout.reconfigure(encoding="utf-8", errors="replace")
sys.stderr.reconfigure(encoding="utf-8", errors="replace")
LAUNCHER = Path(sys.argv.pop(1)).resolve()
REQUIRED = ("fallout2-ce.exe", "ce.dat", "scene-exporter.exe")
ZIP = "fallout2-ce-3d-win64.zip"
ART = "user-assets/fullscreen-20261028/wallpapers-selected/hires/menu/art__intrface__hr_mainmenu__d0_f0_21-9.png"


class QuietHandler(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *_args):
        pass


class ReleaseHandler(QuietHandler):
    def do_GET(self):
        if self.path.startswith("/redirect/"):
            self.send_response(302)
            self.send_header("Location", self.path.removeprefix("/redirect"))
            self.end_headers()
        elif self.path == "/short/version.txt":
            self.send_response(200)
            self.send_header("Content-Length", "100")
            self.end_headers()
            self.wfile.write(b"new-build")
        else:
            super().do_GET()


@contextlib.contextmanager
def read_lock(path):
    # Allow backup reads, but deny writes and renames just like a running exe.
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel.CreateFileW.argtypes = (wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD,
                                  wintypes.LPVOID, wintypes.DWORD, wintypes.DWORD, wintypes.HANDLE)
    kernel.CreateFileW.restype = wintypes.HANDLE
    kernel.CloseHandle.argtypes = (wintypes.HANDLE,)
    handle = kernel.CreateFileW(str(path), 0x80000000, 1, None, 3, 0, None)
    if handle == wintypes.HANDLE(-1).value:
        raise ctypes.WinError(ctypes.get_last_error())
    try:
        yield
    finally:
        kernel.CloseHandle(handle)


@unittest.skipUnless(os.name == "nt", "the launcher uses Windows system tools")
class LauncherFixture(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="f2r-install-test-")
        self.addCleanup(self.temp.cleanup)
        self.base = Path(self.temp.name)
        temp = self.base / "tmp"
        temp.mkdir()
        self.env = dict(os.environ, TMP=str(temp), TEMP=str(temp))
        self.root = self.base / "game"
        self.root.mkdir()
        for name in ("master.dat", "critter.dat", *REQUIRED, "version.txt", "fallout2.cfg"):
            (self.root / name).write_bytes(b"old-build")
        self.payload = {name: b"new-build" for name in REQUIRED}
        # A tiny existing console test stands in for the exporter; the game never runs.
        self.payload["scene-exporter.exe"] = LAUNCHER.with_name("launcher_routes_tests.exe").read_bytes()
        self.payload.update({"version.txt": b"new-build", ART: b"art", "fallout2.cfg": b"default-config"})
        self.release = self.base / "release"
        self.release.mkdir()
        (self.release / "version.txt").write_text("new-build", encoding="ascii")
        self.package()
        self.server = http.server.ThreadingHTTPServer(("127.0.0.1", 0),
            functools.partial(ReleaseHandler, directory=str(self.release)))
        thread = threading.Thread(target=self.server.serve_forever, daemon=True)
        thread.start()
        self.addCleanup(self.server.server_close)
        self.addCleanup(thread.join)
        self.addCleanup(self.server.shutdown)
        self.url = f"http://127.0.0.1:{self.server.server_port}"

    def package(self):
        with zipfile.ZipFile(self.release / ZIP, "w", zipfile.ZIP_DEFLATED) as package:
            for name, content in self.payload.items():
                package.writestr(name, content)

    def command(self, language, *args):
        return [str(LAUNCHER), "--game-root", str(self.root), "--update-url", self.url,
                "--mirror-url", self.url, "--ui-language", language, "--no-start", *args]

    def run_launcher(self, language="en", *args):
        result = subprocess.run(self.command(language, *args), env=self.env,
                                capture_output=True, timeout=90)
        output = result.stdout.decode("utf-8", errors="replace") + result.stderr.decode("utf-8", errors="replace")
        print(f"\n{self.id()}: exit {result.returncode}\n{output}", flush=True)
        return result.returncode, output



class InstallTests(LauncherFixture):
    def assert_failed(self, code, output, filename):
        self.assertNotEqual(code, 0, output)
        self.assertIn(filename, output)
        self.assertEqual((self.root / "version.txt").read_bytes(), b"old-build")
        self.assertNotIn("done (--no-start)", output)

    def test_version_with_short_body_is_rejected(self):
        # The offline fallback may check the installed exporter. Omit the
        # fixture's placeholder exe so this case can finish without it.
        (self.root / "scene-exporter.exe").unlink()
        self.url += "/short"
        code, output = self.run_launcher()
        self.assertEqual(code, 0, output)
        self.assertIn("the response was cut short", output)
        self.assertIn("the installed game is used as it is", output)
        self.assertEqual((self.root / "version.txt").read_bytes(), b"old-build")
        self.assertEqual((self.root / REQUIRED[0]).read_bytes(), b"old-build")
        self.assertFalse((self.root / "f2reimagined-backups").exists())

    def test_version_and_zip_follow_redirects(self):
        self.url += "/redirect"
        code, output = self.run_launcher()
        self.assertEqual(code, 0, output)
        self.assertEqual((self.root / "version.txt").read_bytes(), b"new-build")
        self.assertEqual((self.root / REQUIRED[0]).read_bytes(), b"new-build")

    def test_config_replace_keeps_old_bytes_on_failure(self):
        path = self.root / "fallout2.cfg"
        before = b" [SYSTEM] ; comment\r\nlanguage=russian\r\nmaster_patches=profiles\\Custom Path\\data\n [other]\nlanguage=keep"
        path.write_bytes(before)
        mods = self.root / "mods"
        mods.mkdir()
        order = mods / "mods_order.txt"
        order.write_bytes(b"player.dat\r\n")
        for locked in (path, order):
            with self.subTest(locked=locked.name), read_lock(locked):
                code, output = self.run_launcher("en", "--text-translation", "original")
                self.assertNotEqual(code, 0, output)
                self.assertEqual(path.read_bytes(), before)
                self.assertEqual(order.read_bytes(), b"player.dat\r\n")
                self.assertFalse((self.root / ".f2r-text-transaction").exists())
        code, output = self.run_launcher("en", "--text-translation", "original")
        self.assertEqual(code, 0, output)
        self.assertEqual(path.read_bytes(), before.replace(b"russian", b"english"))
        self.assertEqual(order.read_bytes(), b"player.dat\r\n")

    def test_uninstall_restores_language_in_formatted_config(self):
        path = self.root / "fallout2.cfg"
        before = b" [SYSTEM] ; comment\r\nlanguage=russian\r\nmaster_patches=profiles\\Player Game\\data\n"
        path.write_bytes(before)
        with read_lock(path):
            code, output = self.run_launcher("en", "--uninstall")
            self.assertNotEqual(code, 0, output)
            self.assertIn("cannot write fallout2.cfg", output)
            self.assertEqual(path.read_bytes(), before)
            self.assertEqual(list(self.root.glob("fallout2.cfg.tmp-*")), [])
        code, output = self.run_launcher("en", "--uninstall")
        self.assertEqual(code, 0, output)
        self.assertEqual(path.read_bytes(), before.replace(b"russian", b"english"))

    def test_config_journal_before_and_after_replace(self):
        cfg = self.root / "fallout2.cfg"
        work = self.root / ".f2r-text-transaction"
        old = b"[system]\r\nlanguage=english\r\n"
        new = old.replace(b"english", b"russian")
        for case in ("pending", "legacy with no live config", "replaced"):
            with self.subTest(case=case):
                work.mkdir()
                (work / "journal").write_text("1" + "2" * (7 if case == "legacy with no live config" else 14))
                (work / "old0").write_bytes(old)
                cfg.write_bytes(new if case == "replaced" else old)
                if case != "replaced":
                    (work / "new0").write_bytes(new)
                if case == "legacy with no live config":
                    cfg.unlink()
                lock = read_lock(cfg) if case == "pending" else contextlib.nullcontext()
                with lock:
                    code, output = self.run_launcher("en", "--recover-text")
                self.assertEqual(code, 0, output)
                self.assertEqual(cfg.read_bytes(), old)
                self.assertFalse(work.exists())

    def test_zip_version_wins_over_remote_version(self):
        (self.release / "version.txt").write_text("remote-build-A", encoding="ascii")
        self.payload["version.txt"] = b"package-build-B\r\n"
        self.package()
        code, output = self.run_launcher()
        self.assertEqual(code, 0, output)
        self.assertEqual((self.root / REQUIRED[0]).read_bytes(), b"new-build")
        self.assertEqual((self.root / "version.txt").read_bytes(), b"package-build-B")
        self.assertIn("the game folder holds build package-build-B", output)

    def test_zip_version_matches_installed_keeps_previous_backup(self):
        self.payload["version.txt"] = b"old-build"
        previous = self.root / "f2reimagined-backups" / "previous-build"
        previous.mkdir(parents=True)
        (previous / "version.txt").write_bytes(b"previous-build")
        self.package()
        code, output = self.run_launcher()
        self.assertEqual(code, 0, output)
        self.assertEqual((self.root / "version.txt").read_bytes(), b"old-build")
        self.assertEqual({p.name for p in previous.parent.iterdir()}, {"old-build", "previous-build"})
        self.assertIn("user-assets: installed", output)

    def test_invalid_zip_version_changes_nothing(self):
        for invalid in (None, b"", b" \t\r\n", b"first\nsecond", b"first\n\n",
                        b"\nsecond", b"first\rsecond", b"bad\x00version", b".", b".."):
            with self.subTest(version=invalid):
                self.payload.pop("version.txt", None)
                if invalid is not None:
                    self.payload["version.txt"] = invalid
                self.package()
                before = {p.relative_to(self.root): p.read_bytes() for p in self.root.rglob("*") if p.is_file()}
                code, output = self.run_launcher("ru" if invalid == b"" else "en")
                self.assert_failed(code, output, "version.txt")
                if invalid == b"":
                    self.assertIn("в скачанном пакете некорректный version.txt; ничего не изменено", output)
                after = {p.relative_to(self.root): p.read_bytes() for p in self.root.rglob("*") if p.is_file()}
                self.assertEqual(before, after)
                self.assertFalse((self.root / "f2reimagined-backups").exists())

    def test_zip_version_is_a_directory(self):
        self.payload.pop("version.txt")
        self.payload["version.txt/"] = b""
        self.package()
        code, output = self.run_launcher()
        self.assert_failed(code, output, "version.txt")
        self.assertEqual((self.root / REQUIRED[0]).read_bytes(), b"old-build")
        self.assertFalse((self.root / "f2reimagined-backups").exists())

    def test_locked_exe_and_retry(self):
        with read_lock(self.root / REQUIRED[0]):
            code, output = self.run_launcher()
        self.assert_failed(code, output, REQUIRED[0])
        self.assertEqual((self.root / REQUIRED[0]).read_bytes(), b"old-build")
        code, output = self.run_launcher()
        self.assertEqual(code, 0, output)
        self.assertEqual((self.root / REQUIRED[0]).read_bytes(), b"new-build")
        self.assertEqual((self.root / "version.txt").read_bytes(), b"new-build")
        self.assertEqual((self.root / "fallout2.cfg").read_bytes(), b"old-build")

    def test_corrupt_zip_tries_fallback(self):
        (self.release / ZIP).write_bytes(b"this is not a zip")
        code, output = self.run_launcher("ru")
        self.assert_failed(code, output, "Expand-Archive")
        self.assertIn("скачанный файл не распаковался", output)
        self.assertNotIn("installing into the game folder:", output)

    def test_missing_required_files_change_nothing(self):
        for missing in REQUIRED:
            with self.subTest(missing=missing):
                saved = self.payload.pop(missing)
                self.package()
                self.payload[missing] = saved
                before = {p.relative_to(self.root): p.read_bytes() for p in self.root.rglob("*") if p.is_file()}
                code, output = self.run_launcher()
                self.assert_failed(code, output, missing)
                after = {p.relative_to(self.root): p.read_bytes() for p in self.root.rglob("*") if p.is_file()}
                self.assertEqual(before, after)

    def test_required_file_is_a_directory(self):
        self.payload.pop("ce.dat")
        self.payload["ce.dat/"] = b""
        self.package()
        code, output = self.run_launcher()
        self.assert_failed(code, output, "ce.dat")
        self.assertEqual((self.root / REQUIRED[0]).read_bytes(), b"old-build")
        self.assertFalse((self.root / "f2reimagined-backups").exists())

    def test_missing_optional_files_are_skipped(self):
        self.payload.pop(ART)
        self.payload.pop("fallout2.cfg")
        self.package()
        (self.root / "fallout2.cfg").unlink()
        code, output = self.run_launcher()
        self.assertEqual(code, 0, output)
        self.assertEqual((self.root / "version.txt").read_bytes(), b"new-build")

    def test_default_config_copy_failure(self):
        (self.root / "fallout2.cfg").unlink()
        self.payload.pop("fallout2.cfg")
        self.payload["fallout2.cfg/blocked"] = b"not a config file"
        self.package()
        code, output = self.run_launcher()
        self.assert_failed(code, output, "fallout2.cfg")

    def test_present_optional_tree_failure_changes_nothing(self):
        (self.root / "user-assets").write_bytes(b"blocks the destination directory")
        before = {p.relative_to(self.root): p.read_bytes() for p in self.root.rglob("*") if p.is_file()}
        code, output = self.run_launcher("ru")
        self.assert_failed(code, output, "user-assets")
        after = {p.relative_to(self.root): p.read_bytes() for p in self.root.rglob("*") if p.is_file()}
        differing = sorted(str(p) for p in before.keys() | after.keys() if before.get(p) != after.get(p))
        self.assertEqual(differing, [])
        self.assertFalse((self.root / "f2reimagined-backups").exists())

    def test_file_at_parent_of_optional_splash_prevents_core_writes(self):
        (self.root / "data").mkdir()
        parent = self.root / "data" / "art"
        parent.write_bytes(b"kept existing file")
        self.payload["data/art/splash/test.frm"] = b"fixture splash"
        self.package()
        code, output = self.run_launcher()
        self.assert_failed(code, output, "data/art/splash")
        self.assertEqual(parent.read_bytes(), b"kept existing file")
        self.assertEqual((self.root / REQUIRED[0]).read_bytes(), b"old-build")
        self.assertFalse((self.root / "f2reimagined-backups").exists())

    def test_absent_optional_tree_does_not_touch_unmanaged_file(self):
        original = self.root / "user-assets"
        original.write_bytes(b"the player's file")
        self.payload.pop(ART)
        self.package()
        code, output = self.run_launcher()
        self.assertEqual(code, 0, output)
        self.assertEqual(original.read_bytes(), b"the player's file")
        self.assertEqual((self.root / REQUIRED[0]).read_bytes(), b"new-build")

    def test_present_optional_launcher_failure(self):
        name = "Fallout 2 Reimagined.exe"
        (self.root / name).write_bytes(b"old-launcher")
        self.payload["fallout2-ce-3d-launcher.exe"] = b"new-launcher"
        self.package()
        with read_lock(self.root / name):
            code, output = self.run_launcher()
        self.assert_failed(code, output, name)
        self.assertEqual((self.root / name).read_bytes(), b"old-launcher")

    def test_locked_version_keeps_the_entire_old_build(self):
        before = {path.relative_to(self.root): path.read_bytes()
                  for path in self.root.rglob("*") if path.is_file()}
        with read_lock(self.root / "version.txt"):
            code, output = self.run_launcher()
        self.assert_failed(code, output, "version.txt")
        after = {path.relative_to(self.root): path.read_bytes()
                 for path in self.root.rglob("*") if path.is_file()}
        changed = sorted(str(path) for path in before.keys() | after.keys()
                         if before.get(path) != after.get(path))
        self.assertEqual(changed, [])
        self.assertFalse((self.root / "f2reimagined-backups").exists())

    def test_an_unstamped_manual_install_can_still_update(self):
        (self.root / "version.txt").unlink()
        code, output = self.run_launcher()
        self.assertEqual(code, 0, output)
        self.assertEqual((self.root / "version.txt").read_bytes(), b"new-build")
        self.assertEqual((self.root / REQUIRED[0]).read_bytes(), b"new-build")
        self.assertEqual((self.root / "fallout2.cfg").read_bytes(), b"old-build")


class UpdateRecoveryTests(LauncherFixture):
    OLD = b"53667eb-old"
    NEW = b"2988fa7-new"
    SPLASH = "data/art/splash/locked.frm"
    INTRODUCED = "user-assets/introduced.dat"
    ZIP_LAUNCHER = "fallout2-ce-3d-launcher.exe"
    ROOT_LAUNCHER = "Fallout 2 Reimagined.exe"
    PLAYER = {
        "fallout2.cfg": b"[system]\r\nlanguage=english\r\n",
        "data/SAVEGAME/SLOT01/SAVE.DAT": b"saved game",
        "mods/my-mod.dat": b"unrelated mod",
        "mods/mods_order.txt": b"my-mod.dat\r\n",
        "user-assets/player-wallpaper.png": b"custom wallpaper",
    }

    def put(self, name, contents):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(contents)

    def serve_build(self, stamp, payload):
        self.payload.update(payload)
        self.payload["version.txt"] = stamp
        (self.release / "version.txt").write_bytes(stamp)
        self.package()

    def install_previous(self):
        for name in (*REQUIRED, "version.txt", "fallout2.cfg"):
            (self.root / name).unlink()
        for name, data in self.PLAYER.items():
            self.put(name, data)
        self.serve_build(self.OLD, {
            REQUIRED[0]: self.payload[REQUIRED[2]], "ce.dat": b"old engine data",
            ART: b"old art", self.SPLASH: b"old splash", self.ZIP_LAUNCHER: b"old launcher",
        })
        code, output = self.run_launcher()
        self.assertEqual(code, 0, output)
        baseline = self.snapshot(self.root)
        self.serve_build(self.NEW, {
            REQUIRED[0]: b"new engine", "ce.dat": b"new engine data",
            ART: b"new art", self.SPLASH: b"new splash", self.INTRODUCED: b"new file",
            self.ZIP_LAUNCHER: b"new launcher",
        })
        return baseline

    def snapshot(self, root):
        return {path.relative_to(root).as_posix(): hashlib.sha256(path.read_bytes()).hexdigest()
                for path in root.rglob("*") if path.is_file()
                and "f2reimagined-backups" not in path.relative_to(root).parts}

    def assert_restored(self, baseline):
        self.assertEqual(self.snapshot(self.root), baseline)
        self.assertFalse((self.root / "f2reimagined-backups/update-in-progress.txt").exists())
        launch = subprocess.run([str(self.root / REQUIRED[0])], cwd=self.root,
                                creationflags=subprocess.CREATE_NO_WINDOW, capture_output=True, timeout=10)
        self.assertEqual(launch.returncode, 0, launch.stderr)
        self.assertIn(b"launcher_routes_tests: ok", launch.stdout)

    def test_late_failures_restore_and_keep_backup_until_success(self):
        baseline = self.install_previous()
        backup = self.root / "f2reimagined-backups" / self.OLD.decode()
        original_backup = None
        for target, already_written in (("ce.dat", REQUIRED[0]), (self.SPLASH, "user-assets"), (self.SPLASH, "user-assets")):
            with self.subTest(target=target, retry=original_backup is not None), read_lock(self.root / target):
                code, output = self.run_launcher()
                self.assertNotEqual(code, 0, output)
                self.assertIn(f"{already_written}: installed", output)
                self.assertIn("previous build was restored in full", output)
                self.assert_restored(baseline)
                saved = self.snapshot(backup), (backup / "f2r-backup-receipt.txt").stat().st_mtime_ns
                if original_backup is None:
                    original_backup = saved
                else:
                    self.assertEqual(saved, original_backup)
        code, output = self.run_launcher()
        self.assertEqual(code, 0, output)
        self.assertEqual((self.root / "version.txt").read_bytes(), self.NEW)
        for name in (*REQUIRED, ART, self.SPLASH, self.INTRODUCED):
            self.assertEqual((self.root / name).read_bytes(), self.payload[name])
        self.assertEqual((self.root / self.ROOT_LAUNCHER).read_bytes(), self.payload[self.ZIP_LAUNCHER])
        for name, data in self.PLAYER.items():
            self.assertEqual((self.root / name).read_bytes(), data)
        code, output = self.run_launcher()
        self.assertEqual(code, 0, output)
        self.assertNotIn("installing into the game folder", output)

    def test_rollback_keeps_player_edits_and_restores_unstamped_build(self):
        self.install_previous()
        (self.root / "version.txt").unlink()
        (self.root / "fallout2.cfg").unlink()
        baseline = self.snapshot(self.root)
        code, output = self.run_launcher()
        self.assertEqual(code, 0, output)
        self.assertEqual((self.root / "version.txt").read_bytes(), self.NEW)
        self.assertTrue((self.root / self.INTRODUCED).is_file())
        self.assertTrue((self.root / "fallout2.cfg").is_file())
        edits = {
            "user-assets/player-wallpaper.png": b"modified after update",
            "fallout2.cfg": b"player settings after update",
            "data/SAVEGAME/SLOT01/SAVE.DAT": b"new progress",
        }
        for name, data in edits.items():
            self.put(name, data)
            baseline[name] = hashlib.sha256(data).hexdigest()
        code, output = self.run_launcher("en", "--rollback")
        self.assertEqual(code, 0, output)
        self.assert_restored(baseline)

    def test_killed_worker_is_repaired_before_rollback_returns(self):
        baseline = self.install_previous()
        # Give the observer a bounded window between the first replacement and commit.
        self.serve_build(self.NEW, {"ce.dat": b"x" * (128 * 1024 * 1024)})
        worker_log = self.base / "killed-worker.log"
        with worker_log.open("wb") as out:
            with subprocess.Popen(self.command("en"), env=self.env, stdout=out, stderr=subprocess.STDOUT) as worker:
                deadline = time.monotonic() + 45
                try:
                    exe = self.root / REQUIRED[0]
                    while worker.poll() is None and time.monotonic() < deadline:
                        try:
                            if exe.stat().st_size == len(self.payload[REQUIRED[0]]):
                                worker.kill()
                                break
                        except FileNotFoundError:
                            pass
                        time.sleep(0.001)
                    else:
                        self.fail("worker did not reach its first replacement in time")
                    worker.wait(timeout=10)
                finally:
                    if worker.poll() is None:
                        worker.kill()
        self.assertEqual((self.root / REQUIRED[0]).read_bytes(), self.payload[REQUIRED[0]])
        self.assertEqual((self.root / "version.txt").read_bytes(), self.OLD)
        marker = self.root / "f2reimagined-backups/update-in-progress.txt"
        self.assertTrue(marker.is_file(), worker_log.read_bytes())
        backup = marker.parent / self.OLD.decode()
        saved = self.snapshot(backup)
        with read_lock(self.root / REQUIRED[0]):
            code, output = self.run_launcher("en", "--recover-update")
            self.assertNotEqual(code, 0, output)
            self.assertIn(f"recovery blocked: {REQUIRED[0]}", output)
            self.assertTrue(marker.is_file())
            self.assertTrue((marker.parent / "update-manifest.txt").is_file())
            self.assertEqual(self.snapshot(backup), saved)
        code, output = self.run_launcher("en", "--rollback")
        self.assertEqual(code, 0, output)
        self.assertIn("the interrupted update was rolled back", output)
        self.assert_restored(baseline)


if __name__ == "__main__":
    unittest.main(verbosity=2)
