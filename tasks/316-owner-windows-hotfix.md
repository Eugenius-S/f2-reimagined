---
id: 316
title: Cumulative Windows hotfix for the owner's Temple reports
milestone: M1
status: blocked
owner: gpt
priority: high
tier: 0
claude-only: no
user-check: no
depends-on: []
reviewed: no
---

## Goal

Diagnose the player-release reports and verify the fixes together on an isolated Windows install.

## Context

The owner requested one urgent batch. [Inbox PR #552](https://github.com/Eugenius-S/f2-reimagined/pull/552) records the exact Temple viewpoints and the inventory recording. Reproduce against the installed `d01e850` release and implement on current main, including the Russian text choices from #551.

## Acceptance

The owner narrowed the immediate Windows hotfix to local 3D continuity, cursor trails, and manual camera travel and clipping.

- Walk Temple to Arroyo and back on the isolated game after combat and without combat. Record renderer and camera state separately. Check the agreed local map overlays and keep the world map 2D.
- Verify cursor movement and cursor shape changes in inventory and combat on Windows. Identify any stale pointer pixels in the presented frame.
- Preserve the additional manual 3D travel on local maps with and without EDG. Check the Temple sanctuary round door, the original and new stops, the lower corners, the return to 2D, and the New Reno floor notch. Compare matched ordinary and turned views and exercise the 3440x1440 borderless layout at 2x.
- Keep the existing region capture and held action menu fixes. Run the Windows Release build, project tests and CI at the final code revision. Submit the draft for Marvin's review before release.

## Next batch

- Isolate the reported silhouette and compare the fixed outline in ordinary and turned views.
- Correct Temple pot PID 243 at both angles and check another prop of the same class.
- Measure entry and exit fades for Pip-Boy, dialogue, inventory and character screens.
- Finish physical input checks for Ctrl+F12 and the held action menu.
- Investigate the reported performance stall independently of cursor trails.

## Out of scope

Changes to the owner's installation, localization, movement, door clickability, authored clipping planes or the 2D world map.

## Log

### 2026-11-22 gpt

The draft contains region capture, cursor cache, manual camera travel and held action menu candidates. Release is blocked pending the open visual and gameplay checks. [The investigation](../runs/316-windows-hotfix/README.md) records each report, the copied Windows fixtures, the observations and the open checks.

### 2026-11-22 gpt, narrowed hotfix

The owner restricted the release review to 3D continuity, cursor trails and camera travel and clipping. The latest code keeps 3D visible in Pip-Boy and continues the dry desert floor at the reported New Reno left edge. The original camera limits and the tile data used by movement and picking are preserved. The full walking route and live borderless door check still need evidence. The next-batch items above are outside this review.

### 2026-11-23 release reconciliation

The Windows hotfix shipped through the cumulative release `039d25da3`. Local 3D under overlays, native combat region capture, cursor trails, the Temple pot and outlines have separate landed fixes. Remaining: the continuous post-duel Temple to Arroyo route on a suitable save, and the round-door/edge sweep in 3440x1440 borderless at 2x. Do not rerun the shipped work as an unreleased batch.

### 2026-11-26 gpt

The hotfix has shipped. The remaining verification is blocked on the continuous story route and the interactive borderless check, tracked together in [317](317-night-player-regressions.md).

PR #601 (`5e8738eab`) preserves local 3D during and after the scripted challenge. Its isolated Windows tests confirmed the round door and authored cut at 3440 x 1440 / 2x in a hidden window, plus separate normal-click arrivals in 3D. The continuous route reached a second scripted encounter on ARCAVES e2; the test driver could not select that opponent. It did not reach Arroyo in the same run. This does not establish a player picking failure.

Next in 317: use a fixture that can continue through the second encounter with normal input, record the destination frames through Arroyo and back, and verify free scroll and the door in an isolated interactive borderless session. Do not take a second implementation of the shipped package or the separate world-map-return work in #588.

### 2026-12-05 Ctrl+F12 routing follow-up

Devtools intercepted the region-mark shortcut outside combat and in flight. Route Ctrl+F12 to the owner capture, and Ctrl+F11 to the game flight toggle even when devtools are enabled. Modal marks keep priority. The options window now retains the local 3D scene while simulation is paused; world map, save/load and map transitions remain excluded. Physical input requires separate Windows verification.
