---
id: 309
title: Only one launcher worker changes a game folder at a time
milestone: M1
status: done
owner: gpt
suggested: gpt
priority: high
tier: 0
claude-only: no
user-check: no
depends-on: [307]
reviewed: yes
---

## Goal

Two launcher processes cannot update, restore or remove the same installation simultaneously; separate game folders remain independent.

## Context

- Standalone cross-process protection: 308's `g_busy` exists only inside one window. Neither `launcher_main.cc` nor `launcher_ui.cc` currently has a per-root mutex/file lock. Two UI windows or CLI workers can race their copies, backup cleanup and removal.
- `ce/src/launcher_main.cc:1475-1501` resolves the game root, removes the old launcher and dispatches uninstall, translation removal and rollback before the normal update path. Acquire ownership before this first mutation, not just around the update copies.
- Follow the single installer chain through 307. Use a small native OS lock with lifetime tied to the worker; no service, global machine-wide serialization or polling framework.

## Acceptance

- While a deliberately paused fixture worker owns a root, a second worker attempting update, RP/translation installation or removal, uninstall, or rollback reports that folder busy and changes no files. Protect interrupted-update recovery and launcher cleanup too.
- Relative/absolute paths, case differences and directory aliases resolving to the same physical installation share ownership. Two genuinely different roots can proceed independently.
- A lock holder that exits or crashes releases ownership automatically; a subsequent worker can enter recovery. A read-only release check does not take the mutation lock.
- Add a focused two-process scratch-folder test for exclusion, alias identity, different-root independence and abandoned ownership. CTest and the existing install/update/rollback fixture pass.

## Out of scope

The renderer/perf lock (290), stopping the player's game, serializing all installations globally, or replacing 307's rollback with a lock.

## Log

- 2026-11-15 gpt: cut from the unguarded worker entry path. Test concurrent scratch workers before changing the filesystem boundary.

- 2026-12-04 GPT Main: Continue the existing PR #522. After #307, verify same-root exclusion, independent roots and recovery after a holder exits.

### 2026-12-05 gpt

- PR #522 retains the original `215cf0dac009faffeb52d1c2eb18ac4e1bbc79ef` and merges main `fa6a804531513531833091088d334de9ffcdb3af`, including accepted #307 recovery. The worker claims the installation before its first write and reports busy with exit 3. Exporters and the deferred launcher removal helper retain the same lock while they can still write. A pre-existing file at the reserved lock name is preserved and acquisition fails.
- Windows Release at `f05f2d05a5f285a29bdb558603a7f85ea77b9c61` passed CTest 38/38, including the install, update, rollback and recovery fixtures. The focused test passed 7/7 with real CLI and UI workers, absolute and relative paths, case differences, junctions, independent roots, release check, interrupted-update and translation recovery, text, voice, RP, and uninstall. It compares every file's bytes and the directory inventory around each refusal. For example, the redirected INI preference attempt produced the same SHA-256 before and after, `6d5397224d5906854d526ebbaaf3da286e92a13e6f800c4f9c5b7b8f4d237d24`.
- Killing the paused worker released the root for #307 recovery and another update. A surviving exporter kept the root busy until exiting, and the deferred cleanup held it until the installed launcher window closed. On the main build the orphaned-exporter control entered recovery with exit 0 while the exporter was still active. On the first PR build the redirected INI changed while the root was busy. Both controls passed after the fixes.
- Windows launcher SHA-256 `614e057fe7ee1025622849b3f837ff600daf442c3b749f2273a3077f9604b046`. The verbose lock test log SHA-256 is `7f378bd321f834660e3072d87a2573d2039ac77f438c327192c51a2515a1201e`. Independent Terra review found the redirected INI gap and gave READY after checking the fix. [Verify run for the reviewed code](https://github.com/Eugenius-S/f2-reimagined/actions/runs/47392652538).

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/configure-build.ps1 Release
ctest --test-dir build -V -R '^launcher_lock_tests$'
ctest --test-dir build --output-on-failure
Get-FileHash build/fallout2-ce-3d-launcher.exe -Algorithm SHA256
```

Coverage uses disposable installs, a local release server, synthetic saves and translation files, and an exporter stub. Network shares, mixed launcher versions, live gameplay and external translation payloads were outside this run.
