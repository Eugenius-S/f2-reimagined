---
id: 314
title: The launcher self-updates safely and removes only its own files
milestone: M1
status: done
owner: gpt
suggested: gpt
priority: high
tier: 0
claude-only: no
user-check: yes
depends-on: [292, 307, 309]
reviewed: yes
---

# Goal

With automatic updates enabled, the installed Windows launcher updates itself and the mod from the official GitHub release on a later start. A failed update remains recoverable without reinstalling through Steam. Full mod removal deletes every mod-owned file and launcher setting, while leaving vanilla Fallout 2 files, other mods and saves untouched. Launcher text, menu labels and entries have no unwanted rectangles or backplates.

# Context

Folded into the existing launcher recovery batch 292, 307 and 309 rather than duplicating their HTTP, rollback or per-game writer work. The accepted implementations are integrated from main at 9099c0bf. The launcher update and uninstall share their recovery journal and per-game writer lock. The user's recent failure was a Windows permission-denied replacement of `Fallout 2 Reimagined.exe`; do not touch the live Steam folder or launch the user's game during this task.

# Acceptance

- A previous published-like launcher build with auto-update on can obtain and stage the official update, replace itself safely, and start the updated version on the next launch; auto-update off does not replace it.
- Interrupted or failed update keeps the installation launchable or restores the previous complete version without Steam repair or reinstall; no partial files are presented as success.
- Full uninstall removes all positively identified mod-owned install files, update/recovery artifacts and launcher settings, including settings recreated on window close, without deleting vanilla files, other mods, saves, junction targets or arbitrary user files.
- Existing install/settings UI text and menu entries render without the reported rectangular backplates. Keep the current intended design; no broad UX redesign.
- Add or extend bounded Windows fixture tests for prior-build self-update, restart into the replacement, interruption/recovery, exact install/uninstall inventory, settings cleanup, and relevant backplate rendering if fixture capture supports it.
- Build and focused launcher tests pass. No interaction with the live Steam game folder, no release workflow, and no merge to main.

# Out of scope

- Steam, vanilla Fallout 2, other mods or save migration.
- Publishing or republishing any release, changing global installer UX, or replacing the launcher's visual design.
- Reimplementing the already-open 292, 307 or 309 draft work without first checking and integrating its exact behavior.

# Log

### 2026-11-20 gpt
Started: isolated worktree from origin/main at de6d5267; reviewed repository rules and confirmed no task 314 branch or PR exists. Existing drafts 292/307/309 cover adjacent recovery and locking work and are dependencies, not accepted behavior. Next: trace the Windows launcher path and add focused regression fixtures before changing implementation.
Check: focused launcher test command to be recorded with implementation.

### 2026-11-20 gpt checkpoint
Draft #545 now publishes launcher hash metadata with the package, detects a stale installed launcher even with the same game version, stages replacement beside the destination, and refuses externally locked launchers before touching the game build. It reports deferred launcher removal as pending and handles a locked orphan `.old` on retry. Matching settings are removed without deleting an INI configured for another game root. No live installation or release was changed.

Windows checks: 26/26 install tests, including a SHA-verified copy of published `Install-F2R.exe` migrating through the console to the fixture build and starting its replacement; 23/23 console RP tests. A separate unmerged trial tree `48fd4726d686e3cb29d81c3e013bc58f73f4ed79` combines this work with #309 at `215cf0da` (which includes #307 at `8e8ea2df`), preserves recovery and concurrency gates, and passes 9/9 non-GUI launcher CTest targets plus 23/23 selected console RP cases.

Still open before release:

- Review and integrate #307 and #309. Make `launcher_update.h::copyLauncherFile` reuse the staged launcher replacement contract instead of falling back to copying over a locked executable. Prove recovery of a post-replacement interruption while the prior launcher image is live, and repeat with a real denied handle and a later retry.
- Replace broad cleanup of `user-assets/fullscreen-20261028` with positively identified file ownership. Use exact installed paths and digests from a validated package inventory and record whether each path was introduced or replaced, saving originals for replaced paths. For older installs without a receipt, use only demonstrated package identities; retain unmatched, user-modified or unprovable files. Refuse traversal through reparse points and remove only empty parents. An unbound legacy AppData INI also needs ownership proof before deletion. Test mixed files inside the same asset subtree, not just a different sibling folder.
- Verify worker/GUI behavior without disturbing the live game setup: auto-update on and off, stale asynchronous release replies after changing roots, and confirmed delayed cleanup after the GUI and helper exit. The published migration test exercised console mode, not the original GUI sharing-denial scenario. Keep the replacement bootstrap path documented for old launchers that cannot update themselves.
- Confirm the exact reported UI backplate states before touching rendering. No visual acceptance or design change has been made.

### 2026-12-05 gpt

- Integrated main `9099c0bf6597c8244a1e1ab413a2f8e6a01b5637` (#292, #307 and #309) into PR head `2a4af485bda51725db2c06103ab31bec3ba72ba0`. Both old Windows failures reported an AppData cleanup error on a nonempty directory. Both original fixtures passed locally on the integrated baseline `a768b3680c75552bc8d03cfc9721842ec36a57a9`. The cleanup now checks that the directory is empty before removing it. [Earlier Verify](https://github.com/Eugenius-S/f2-reimagined/actions/runs/44781776039) and [handed-off Verify](https://github.com/Eugenius-S/f2-reimagined/actions/runs/44783462376).
- Local Windows Release code `5c3270f2e45e93a29a851f1e977ab7e46940452e` and the full CTest suite passed (38/38). The launcher SHA-256 is `ab186bf1b6541f0666f2c68604e3567543323bdac3cba64ded0c69d955749ab4`. The publication script passed 230 checks against a fake remote. External RP, text and voice cases that require optional DAT fixtures remained skipped within their suites.
- The genuine published `Install-F2R.exe` for `903621f8b5db65bfb01833f1f1f54c6cfb713d05` has SHA-256 `3dc6a975147c7d78dae20741074aedbef9a56bf884dc45af4aabbdc0e9d29e87`. The installed GUI left its bytes in place with auto-update off. Turning auto-update on left that running install intact until the next start. The next start updated the build and the launcher, and a third started the replacement from the installed path. The candidate package and hash sidecar were served over loopback. The integrated baseline, also exercised as an older installed build, has launcher SHA-256 `8d7f8800f0b8f21cfa1133cefcac376ba8fecd843e0e812dedcd94ea309a7389`.
- Recovery tests killed the worker after replacement and before the version stamp changed. A Windows handle that denied deletion kept recovery pending. Closing the handle let the installed replacement restore the old launcher and build bytes. A separate test stops the on-disk fixture between the two renames and opens `f2reimagined-backups/launcher-swap/Recover F2R.exe` from its own location. The GUI finds its game root and restores the canonical executable and prior build. This is also the standalone path if Windows interrupts the two renames in a real install.
- Normal uninstall and external-handle denial were checked separately. The denial left the whole fixture byte-for-byte intact and a retry succeeded. Normal removal cleared mod-owned files, the scoped settings INI, backups, and the deferred executable after close. The vanilla files, save, third-party mod, user settings and junction target survived. If the user edited art after installation, uninstall kept the edit and returned the pre-install original alongside it. It also restored an original when the installed art had already been deleted. Legacy art without a receipt is recognized only by the fixed release's exact path and SHA-256. See the [file-level inventory](../runs/314-launcher-self-update/uninstall-inventory.tsv).
- Windows captures show the installed UI controls before and after, with the integrated baseline on the left. The keyboard test sends Down while the Text list is open and observes row 0 to row 1. The active row retains a visible focus outline. See [settings controls](../runs/314-launcher-self-update/launcher-settings-controls.png) and the [open list with keyboard focus](../runs/314-launcher-self-update/launcher-keyboard-controls.png).
- The candidate ZIP, standalone launcher, and hash marker still need a check against the actual published GitHub release and dist mirror after an authorized publication. Local testing used a disposable installation, mock packages and a loopback server. Steam and the owner's installation were outside this test.

Reproduce with `powershell -NoProfile -ExecutionPolicy Bypass -File tools/configure-build.ps1 Release` followed by `ctest --test-dir build --output-on-failure`. Set `F2R_314_PREVIOUS_LAUNCHER` to the SHA-verified previous binary for the two-generation fixtures. The stock fixture runs the same paths locally without that external binary. The two old removal tests are `launcher_uninstall_tests` and `InstallTests.test_uninstall_removes_only_mod_files_settings_and_delayed_launcher`.

The first hosted Windows run found a fixture teardown race after successful uninstall. The test's temporary-folder cleanup hit WinError 32 while the deferred launcher helper still held `f2reimagined.lock`. The fixture now waits for both the renamed executable and the writer lock to disappear, and verifies that the other installation's INI stays byte-for-byte intact. That case and the full local CTest suite (38/38) passed again with the same launcher binary. [First hosted run](https://github.com/Eugenius-S/f2-reimagined/actions/runs/47404320786).
