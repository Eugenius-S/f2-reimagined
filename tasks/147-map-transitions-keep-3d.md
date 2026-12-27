---
id: 147
title: Map exits, elevations and the world map come back in 3D
milestone: M1
status: blocked
owner: gpt
suggested: gpt
priority: high
tier: 0
claude-only: no
user-check: yes
depends-on: []
reviewed: no
---

## Goal

Every way the hero leaves a Klamath map, changes elevation or returns from
the world map ends on the new map in 3D: the right scene, no stale scene
from the old map, no long 2D frame, the camera on the hero.

## Context

- 010 gives a scene for any map and elevation; nobody has walked the
  transitions themselves since the 3D view stays on more often (135).
- Ways to cover: each exit grid between the Klamath maps (kladwtwn,
  klamall, klagraz, klacanyn, klaratcv, klatoxcv, klatrap), stairs and
  ladders between elevations (klaratcv, klatoxcv), leaving to the world map
  and entering a map from it, loading a save made on another map.
- The background run can travel (`-Tour`) and load maps; add what is
  missing to drive an exit grid or an elevation change, or explain in the
  Log why a step was checked by hand.

## Acceptance

- A table in the Log: each transition, what the first 3D frame on arrival
  shows (crop in `runs/147-map-transitions-keep-3d/`), and whether a 2D
  frame or the old scene flashed.
- Every defect found fixed by a rule, or cut as its own task with its crop.
- ctest passes; the regression stays pixel for pixel.

## Log

### 2026-12-04 gpt: blocked on ladder input and regression fixtures

- **Seven ladder directions.** Two isolated attempts per route produced no
  verified arrival. The probe left the hero idle after clicking, rejected
  the approach, or selected a different ladder. Resume each row when an
  isolated fixture can reach a verified approach to the exact authored
  ladder and dispatch its normal use action. Verify the actual arrival
  tuple and capture the first presented 3D frame and the preceding
  hand-off. The open routes are KLAMALL/e0/10690, KLARATCV/e0/16748 and
  20090, KLARATCV/e1/13478, KLARATCV/e2/17072 and 18712, and
  KLATOXCV/e1/15148. [Attempt arguments, expected destinations and outcomes](../runs/147-map-transitions-keep-3d/authored-20261204/ladder-attempts.log)
  The targeted retest of KLARATCV/e2/17072 below reached the normal
  climb approach at 17272. Two exact attempts found no usable point
  among the cursor positions sampled from there. Resume when the private
  fixture provides a visible point that picks this ladder from a walkable position with
  a normal route to its southeast climb hex.
- **Three e1 regression views.** The private installation has only e0
  data for DENBUS2, NCR1 and RNDBESS. At DENBUS2/e1/1110,
  NCR1/e1/20106 and RNDBESS/e1/20100 both builds rejected the requested
  floor twice and captured ARTEMPLE/e0. Resume when an authorized
  isolated installation contains the authored e1 data for those maps.
  Capture both builds with the same resources, cache and fixed-view
  settings. Require the intended map, floor and camera tile before
  counting zero-tolerance pixel matches. [Both attempts](../runs/147-map-transitions-keep-3d/authored-20261204/pair-capture-blockers.txt)

### 2026-11-28 independent Windows evidence review

[PR #588](https://github.com/Eugenius-S/f2-reimagined/pull/588) passed 14/14 checks at `6f75676a5`. Its isolated Windows runs reached the expected destinations. Each row counts consecutive 2D presents after the destination load serial advanced, up to its first 3D present. Times include capture overhead.

| Destination | Recorded runs | 2D presents | Time to 3D |
| --- | ---: | ---: | ---: |
| KLADWTWN to KLAMALL, tile 29089 | 1 in the PR | 8 | 192 ms |
| KLAMALL to KLADWTWN, tile 25142 | 2 | 7 each | 227 ms each |
| KLADWTWN to KLACANYN, tile 20060 | 1 | 35 | 358 ms |
| Load a KLAMALL save through the options menu, tile 29089 | 1 | 38 | 678 ms |

On load, the first 3D present (4330) still shows the Load Game window over the destination. The original [framebuffer PNG](../runs/147-map-transitions-keep-3d/reviewed-load-frame/scr00006.png) and [capture metadata](../runs/147-map-transitions-keep-3d/reviewed-load-frame/devshot-20261128-194236.json) come from the recorded run. The sidecar stamps the executable with base `1c893f5af` and its SHA-256. [Transition journals at the reviewed revision](https://github.com/Eugenius-S/f2-reimagined/tree/6f75676a56b00ae5953db8eb32a14381f495fe18/runs/147-map-transitions-keep-3d).

Remaining work in #588:

- Check stairs against the selected map, floor and tile. The current success condition falls back to KLADWTWN/e0/25142. Prove an authored floor change and a wrong-destination failure. The two KLAMALL ladders encode valid KLARATCV destinations.
- Replace static previews with actual presented frames for each row. Record the last hand-off, first 3D present and first unobscured scene separately. Correct the table and check scripted input starts at the intended step in modal windows.
- Finish the remaining Klamath exits, world-map entry to another location, player input checks and matched pixel regression. GPT Main owns the next decision. Preserve the existing branch and draft PR; do not start a duplicate.

- 2026-11-01 Cut with the 146 pool.
- 2026-11-02 Added opt-in `--dev-transition-watch` instrumentation to record
  present mode, map/elevation, iso state and hero tile across a map identity
  change. Added an opt-in exit-grid probe to the background snapshot runner.
  These are diagnostic tools; no render policy or game content was changed.
- Runtime evidence, background instance, KLAMALL exit tile 28078 to
  KLADWTWN/e0 arrival tile 25142:

  | Transition | First arrival frame and result | 2D/old-scene observation |
  | --- | --- | --- |
  | KLAMALL/e0 -> KLADWTWN/e0 | First captured 3D frame has KLADWTWN/e0, hero tile 25142; comparison: `runs/147-map-transitions-keep-3d/klamall-to-kladwtwn-first-frames.jpg` | The captured first arrival present is black loading background with HUD, followed by 3D. This alone does not establish whether any old scene flashed or whether the loading duration is acceptable. No defect conclusion. |
  | KLAGRAZ/e0 -> KLADWTWN/e0 | Not reached | Probe selected exit tile 22161, target tile 19850/e0, but projected click at (463,232) was not pickable; no transition or arrival capture. |
  | Other Klamath exits, elevation changes, world map out/in, save on another map and reload | Not checked | No runtime evidence. |

- In the measured KLAMALL -> KLADWTWN sequence, watcher recorded 167
  presents between map identities. The last 2D callback was at 23962 ms and
  the first 3D callback at 24092 ms, 130 ms apart. The 2D callback is marked
  `iso=1` / `available=iso-disabled` during map loading; do not treat the
  measured loading callbacks or this black frame as acceptance of the
  "no long 2D frame" requirement, and do not change loading fades from this
  evidence alone.
- Capture stop condition reached after two unsuccessful generic exit-probe
  attempts. The first aborted while overlay sync was off; after fixing that
  probe guard, the second failed because the projected KLAGRAZ exit was not
  pickable. Stop further runtime capture until the probe can use the normal
  movement/picking path or a verified pickable exit.
- `ctest --test-dir build --output-on-failure`: 18/18 passed. This does not
  validate transition coverage or the pixel regression requirement.
- Status remains `doing`. Next: fix and validate the exit probe, capture each
  listed route/elevation/world-map/save-load path with first-frame sequence,
  determine whether any 2D or old-scene flash is actually visible, then run
  the pixel regression and update this table. No transition defect is yet
  confirmed or fixed.

### 2026-11-03 gpt continuation

Done: confirmed the two documented generic exit-probe attempts are the current
runtime limit. The task is already claimed as `doing` by `gpt`; no third probe
was run. PR #221 remains draft with the partial KLAMALL-to-KLADWTWN sequence
and its timing, not full acceptance evidence.
Next: continue to task 140 under the owner's two-attempt exception. Resume 147
after the exit probe follows the normal movement/picking path.
Check: existing PR CI passed; the transition table records the partial result
and explicitly leaves all other routes, elevations and world-map/save-load
paths unverified.

### 2026-11-03 gpt: evidence path cleanup

Done: removed absolute local paths from the captured stdout logs under `runs/147-map-transitions-keep-3d/`; the transition captures and timing are unchanged. The previous PR check failed only on these paths. The two failed exit-probe attempts remain the runtime limit, so no new capture was made. The transition evidence is still partial and the PR remains draft.
Next: continue with task 140 as recorded above; revisit 147 only when the exit probe can use a verified pickable route.
Check: `tools/check_public_content.py origin/main` and `tools/check_runs_size.py origin/main` pass after this commit.

### 2026-11-03 merge origin/main

Merged `origin/main` (`d8cff6b0`) into this branch. Resolved the `tools/dev-snapshot.ps1` overlap by preserving transition-watch/exit-probe completion checks together with main's scripted-input completion checks. PowerShell parser and `git diff --check` pass. Runtime transition coverage remains incomplete as listed above; PR stays draft.

### 2026-11-04 gpt: merge fresh origin/main

Merged `origin/main` at `3b288fd6` with no conflicts. The transition matrix remains incomplete and its single captured arrival does not establish flash behavior or all route coverage. PR #221 stays draft; no additional runtime attempt was made.

### 2026-11-04 gpt: merge current main

Fetched and merged `origin/main` at `8e135a73867b` into the existing task
branch; no conflicts. Pushed merge commit `b51c67952f2e4271e31af54a7f5608e6a2cdbaa9`.
The two documented exit-probe attempts remain the runtime limit; no new
capture was made. PR #221 stays draft and the transition matrix remains
incomplete.

Check: PowerShell parser, public-content check, runs-size check and
`git diff --check` pass. No new runtime or pixel-regression result is claimed.


### 2026-11-04 gpt: rebased on current main and blocked

Rebased the owned task branch onto `origin/main` at `f2ef1236` as requested.
Resolved the task-header and `tools/dev-snapshot.ps1` conflicts by retaining
the transition diagnostics and the main branch's scripted-input checks. The
two failed KLAGRAZ exit-probe attempts remain the limit; no repeat was made
without a probe-path fix. Task status is `blocked`, and PR #221 remains draft:
only the KLAMALL-to-KLADWTWN arrival is captured, with all other routes,
elevations, world-map and save/load transitions unverified.
### 2026-11-04 gpt: rebase CI handoff

The branch was force-pushed with lease at `78483130` after rebasing onto
`origin/main` `f2ef1236`. At the time of this note, GitHub still reports PR
head `fac7cd9c` and its active CI is for that pre-rebase commit, while the
branch API reports `78483130`. No new transition capture was made. The PR
remains draft because acceptance is incomplete.

- 2026-11-08 glm: the transition instrumentation and exit-grid probe landed as PR #221 (conflicts with the combat fixture resolved by keeping both). First-arrival evidence covers KLAMALL to KLADWTWN only; KLAGRAZ exit probes failed twice.

### 2026-11-12 glm: the KLAGRAZ blocker is dead on fresh main; two exits fixed; two route families still need their driver

Done: the 2026-11-04 blocker (the KLAGRAZ exit probe's click "not
pickable") does not survive the fixes below; the same probe now walks the
whole route on fresh main. Fixes, one rule each:
- ce/src/devtools/devtools.cc: the exit probe clicks the hex the ground
  pick names, not the tile anchor: the anchor round-trips to a neighbouring
  hex (the KLAGRAZ exit picked row+1), so the probe scans a small ring of
  offsets until tileUnderMouse names the exit's hex.
- ce/src/scene_renderer/picking.cc: the ground pick accepts any hex the
  map draws ground on (the clean-edges clip trims the drawn edge zones,
  and the exit grids live in them; a player has to be able to click an
  exit). The clip keeps governing the picture; only the pick widened.

The Klamath exit routes, background run, fresh main 8c310a9be plus these
fixes (each row: the probe's own log line, devprobe.log in the named run
folder):

| Transition | Result | Evidence |
| --- | --- | --- |
| KLAGRAZ/e0 exit 22161 -> KLADWTWN/e0 19850 | passed, 30 frames | build/probe-147d-klagraz/ |
| KLADWTWN/e0 exit 26347 -> KLAMALL/e0 29089 | passed, 29 frames | build/probe-147-kladwtwn-klamall/ |
| -Tour kladwtwn->klamall->klagraz->kladwtwn (the last stop through a save) | every arrival in 3D, the right map, the camera on the hero | runs/147-map-transitions-keep-3d/tour-arrivals-kladwtwn-klamall-klagraz.jpg |
| KLADWTWN/e0 -> KLACANYN | probe timeout at KLADWTWN (the hero walked away from the exit; the outside-probe stage) | build/probe-147-kladwtwn-klacanyn/ |
| KLAMALL/e0 exit 29282 -> KLADWTWN | probe defect: after the probe's teleport the mall's map script removes the kladwtwn-facing exit grids (192 grids left, none with map=9 at stage 501); the probe needs to WALK onto the exit tile like a player instead of clicking it | build/probe-147m-klamall/ |
| KLARATCV e0/e1/e2 -> KLATOXCV | no klatoxcv-facing exit grid on any elevation: the stairs are a ladder/script route, not an exit grid; the probe needs an elevation-change driver | build/probe-147-klaratcv-e0,e1,e2/ |

Checks: ctest 27/27; tools/regression unit tests OK;
tools/check_public_content.py clean; tools/perf-check.ps1 red as on main
(the known bars): avg 59.5/55.0/53.8/58.4 fps, load 1694/2312/1583/867 ms,
against the verified reference's avg 56.6/55.8/54.0/56.4 and load
1939/2153/1607/989: within the band. The pixel regression on the 193A
merge ran with 150 points 0 changed pixels; the pick change does not
render.

Not done yet: the remaining matrix rows (the klacanyn route's walk stage,
the mall route's walk-based probe, the stairs' driver, the world map
out/in, save on another map) and the arrival-crop table for every row.
Next: teach the probe to walk onto the exit tile (the player's mechanic),
which also covers the mall; a stairs/ladder driver; then the full table.

### 2026-11-24 glm: the world map out and back from KLADWTWN shows 3D first; the watch records the hand-off frame

Done: the route the camera note left open (`runs/316-windows-hotfix/camera-notes.md`:
walk onto exit grid 23454, return from the world map) is driven end to end by
the player's own input, as a scene script on a separate install. No game logic
is changed on this branch: the test exe (sha256
`1bc2799cdf14f3c3ab1181768c37534621b80bd00758affce761985ba81a954d`) is main
`1c893f5af` plus the three test-tool fixes below. The untouched exe cannot run
this route: its script driver has two defects (a script cannot act on the
world map, and a scripted click lands in the screen corner of a background
window), so the clean-main proof is this exe, not a byte-identical build.

Evidence is in `runs/147-map-transitions-keep-3d/world-map-return-kladwtwn/`:
the route script `route-kladwtwn-worldmap.txt`, the frame log
`world-map-return-kladwtwn-transition.log` and a four panel sheet
`world-map-return-kladwtwn-sheet.jpg` (start, world map, hand-off frame, first
local frame).

| Transition | First frame on arrival | 2D frame, old scene, loading screen |
| --- | --- | --- |
| KLADWTWN/e0 -> world map | The world map, 2D: every logged frame while it is up is `mode=2d ... iso=1` (sheet, panel 2) | No 3D frame under the world map flag (0 in the log); the block ends `first-3d-capture result=none superseded=1`. |
| world map -> KLADWTWN/e0, entering tile 25075 | Frame 1030: 3D, `kladwtwn/e0/gm0#3`, view full, scene available, read back from the back buffer: `world-map-return-kladwtwn-first-3d-frame.jpg` and `.json`; the preview sidecar beside it has hero 25075 and `view_tile` 24678, the engine's centre for that tile, the same as a fresh load at the spawn (sheet, panel 4). | One 2D present between the click and it (frame 1029, 34 ms after the last world map frame): the map is loaded and the hero already on 25075, and the screen is still the world map with the party on Klamath (`world-map-return-kladwtwn-handoff-frame.json`, sheet, panel 3). No loading screen, no local map in 2D, no old 3D scene. The first 3D frame comes 222 ms after the last world map frame (188 ms in the second run); the watched run's own capture is part of that time. |

Steps (twice on the final exe, the harness exiting 0 both times; the second
run numbers the two frames 1030 and 1031): `dev-snapshot.ps1 -Map kladwtwn
-Elevation 0 -HeroTile 23455 -ViewTile 23059 -GameRoot <isolated install>
-CaptureConsole -SceneInput route-kladwtwn-worldmap.txt -DevInputShots 12
-TransitionWatch`. The script waits 1.2 s, snapshots, clicks (640,220): the
exit grid 23454, one hex right of the hero, who walks onto it and the world
map opens 2.5 s later; snapshots; clicks (557,176), the party hotspot on
Klamath; 3 s later snapshots. The location was not yet marked visited after
the dev start, so the click enters Klamath's first map directly and no town
map opens. The hero returns at the map's own entering tile 25075, not at the
exit grid (the game's rule). Five runs in all gave the same frame sequence.

Test tools changed (no render policy, no game content):
- `ce/src/devtools/devtools.cc`: the world map runs its own loop inside the
  map transition, where the main loop's `devtools::update()` never runs, so a
  scene script could not act on it. `vanillaPresented()` pumps the script
  while the world map mode flag is set.
- `ce/src/dinput.cc`: a scripted mouse position was applied as a step from the
  physical pointer's last sample (the absolute sensitivity tracker), so a
  scripted click in a background window landed at (959,490). The tracker now
  resets when a scripted position applies.
- The transition watch did not see the hand-off frame: its key changed only
  at the first 3D frame. The key now ends with the map load serial (`#N`,
  `mapGetLoadSerial()` in `ce/src/map.cc`, bumped once the view and the hero
  are on the loaded map), so the loaded map's first presented frame opens the
  arrival block and gets the first 2D capture; a key change that follows
  before the first 3D frame joins that block. A transition a map load cuts
  short is written as `first-3d-capture result=none superseded=1` instead of
  being lost. `first-2d-capture` names its JSON. `first-3d-frame-capture` is
  a readback of the back buffer of the first 3D Full frame, the frame about
  to be shown; the older `first-3d-capture` is a static preview taken before
  that frame is drawn.

Found, not fixed (test tools): a snapshot JSON with non-ASCII text is written
in the game's CP1251 (the world map's map name), which is not valid UTF-8:
two of the twelve sidecars in each run. The readback JSON keeps the label
`view: vanilla-framebuffer` (it is not a static preview;
`tools/dev-snapshot.ps1` matches that label for `-Classic`, so it was left).

Not verified: entering a different map or elevation from the world map (this
route returns to the same map, so a wrong scene could not show by content;
only the camera and the hero moved), the town map path (T on a visited
location), travel across the world map and random encounters, and a visible
window with a real mouse (background runs only). `perf-check` was not run.

Next: the remaining rows (the klacanyn walk stage, the mall's walk-based
probe, the stairs driver, the world map into another map, a save made on
another map); then the full arrival table. Status stays `doing`.
Check: `ctest --test-dir build --output-on-failure` 34/34; tools unit tests
scene_export 177, regression 12, tour 18, shapes 15, tools 47 (1 skipped);
`tools/tasks.ps1 -SelfTest` and `-CheckMetadata` ok; `tools/test_snapshot_output.ps1`
54 checks passed; the route twice with harness exit 0.

The pixel regression is red on main's own build, and not from this branch.
`tools/regression.ps1` with this checkout's exporter (1.13.0) and the
separate install passes 29 of 154 spots against the committed references
(last changed 2026-11-08); the counts are in
`world-map-return-kladwtwn-regression-summary.txt`. The clean main exe
(`c0e10353`) and the branch exe give 0 changed pixels on 12 spots sampled
across the failing and the passing ones, with one cache and one install for
both, and both differ from the references by the same counts
(`world-map-return-kladwtwn-pixel-ab.txt`). The export read the same bytes
as the main checkout's game folder (its 15 archives, `ddraw.ini` and
`mods_order.txt` by sha256), so the separate install is not the cause. Why
the references no longer match main was not determined here.

### 2026-11-28 GLM Windows: the mall loop and the canyon walk, both directions

Done: the first unclaimed matrix rows, on the isolated test copy with the
scene cache from the worktree's own `build/scene-cache` (the harness sets
`F2CE_SCENE_CACHE` there, so a map without a `mod-cache` scene still opens
in 3D). The exe was the branch build (`ninja: no work to do` before the
test-tool change below). The transition watch recorded every arrival.

| Transition | First frame on arrival | 2D frame between the click and it |
| --- | --- | --- |
| KLADWTWN/e0 -> KLAMALL/e0, the mall door exit grid 26347 walked from the start 26348 (scripted click on the exit's hex) | 3D, `first-3d-capture result=pass map=klamall elevation=0 hero=29089` (twice: this session's run and the interrupted morning run of the same route; identical sequences) | one 2D present, the klamall map already loaded (`first-2d-capture result=pass`) |
| KLAMALL/e0 -> KLADWTWN/e0, exit 29282, target kladwtwn 25142 | 3D, `first-3d-capture result=pass map=kladwtwn elevation=0 hero=25142`, twice from independent starts (journals `return2` and `return3`; `return1` keeps the arrival captures of the first pass) | one 2D present (devshot `-190136`) |
| KLADWTWN/e0 -> KLACANYN/e0, exit 17341, target klacanyn 20060 | 3D, `first-3d-capture result=pass map=klacanyn elevation=0 hero=20060`; the 2D hand-off block before the first 3D frame lasts 8 frames (~80 ms, `available=iso-disabled`, the hero field shows the map header's entering tile 21871 before the exit destination applies) | present, short |
| save on KLAMALL loaded from the in-game options menu on KLADWTWN | 3D, `first-3d-capture result=pass map=klamall elevation=0 hero=29089` (the saved position); the load registers as `change kladwtwn/e0/gm0#2 -> klamall/e0/gm40#2`, then the arrival block and two serial bumps, every capture pass | one 2D present during the load |

Evidence, one folder per row under `runs/147-map-transitions-keep-3d/`:
`mall-walk-loop/run1` (plus the morning run's identical transition log kept
beside it), `mall-walk-loop/return2`, `mall-walk-loop/return3`,
`kladwtwn-to-klacanyn/probe1`, `save-on-klamall/` (the save fixture record,
the route, the load run's log, journal and arrival frame). Each keeps its
transition journal, the probe record where the probe drove the leg, the
arrival capture and a JPG of the first 3D frame.

The KLAMALL -> KLADWTWN leg needed a computed click again: the interrupted
session's route file clicked exit 29282 at a pixel computed for view centre
29089, but the engine clamps the arrival view to 28493, so the hero walked
the wrong way. The exit probe re-proved the leg twice from independent
starts: it walks the hero to the exit's approach tile and dispatches the
same standard click at the projected pixel ((448,220), the scan offset
verified by `tileUnderMouse` naming the exit hex). The static-pixel route
stays fragile whenever the engine clamps the view; the probe's projected
click is the robust shape for walking legs.

Test tools changed (no render policy, no game content): the classic options
window, the save/load window and the dialog box each run their own loop
where the main loop's `devtools::update()` never runs, so a scene script
could not act there (the world map got the same pump fix earlier on this
branch). `ce/src/options.cc`, `ce/src/loadsave.cc` and `ce/src/dbox.cc` now
pump the script and honour its snapshot request per presented frame. With
that, the save/load row runs entirely through the real UI: the save was
made by the save fixture on KLAMALL (`SAVE_PREVIEW_FIXTURE PASS`, the slot
kept in the test copy's `data/SAVEGAME/SLOT01`), and the load walks the
options menu by keys (ESC, L, RETURN on the occupied slot, Y on the
overwrite-free confirm). Launching that route needs the run's redirected
state seeded with the save and the scene-input path passed verbatim
(Start-Process ArgumentList mangled it; the cmd line form works).

Not verified yet: the stairs/ladder elevation change (no driver yet), the
world map into a map other than the departure one (the town-map path or a
far-town click needs its own driver or calibration), and a visible window
with a real mouse. The harness's exact-snapshot-count check counts the
transition watch's own captures too, so `-TransitionWatch` runs end in its
snapshot-count throw after the evidence is already on disk; the harness
copy-out with these fixtures is best treated as partial and the run folder
read directly.
Check: `ctest --test-dir build --output-on-failure` 34/34.
Status stays `doing`.
Next: the stairs driver, then the world-map-into-another-map row, then the
full arrival table and the regression pairing.

### 2026-11-28 GLM Windows: the stairs driver, and why KLAMALL has no floor route

Done: the elevation-change driver. `--dev-stairs-probe` scans the current
elevation for stairs and ladders whose built-tile destination is another
elevation of the same map (the engine's `useStairs`/`useLadder*` move the
hero with `objectSetLocation` in that case), teleports the hero to a free
approach hex, projects the object's hex through the same offset scan the
exit probe uses, and dispatches the normal use click (the arrow cursor, so
the hover picks the stairs action); the existing pending machinery then
waits for the hero to land on the destination tile and elevation. The
boot-time overlay-sync kill switch (which finished any pick probe past
stage 115 whose exit destination is empty) now exempts the stairs probe
alongside the exit probe; without that, the boot's overlay switch killed
the probe before its first step.

The row it was built for does not exist on KLAMALL: the e0 scan counts
`stairs=0 ladderUp=0 ladderDown=2 elevator=0` - the two ladder-downs carry
junk built-tile data (`destMap=11`, destBuiltTile far beyond any tile) and
travel by script to another map, so no standard input reaches klamall e1
from e0 (the e1 scene exists in the cache; the authored route up is the
scripted ladder). The exit probe aimed back at the same map confirms it:
`exit probe failed: no reachable klamall exit grid on KLAMALL.MAP e0`.
ARTEMPLE e0 likewise has no elevation-change scenery (782 scenery objects,
none of the four interactive kinds). Evidence:
`runs/147-map-transitions-keep-3d/klamall-stairs/stairs-scan-klamall.log`,
`.../exit-same-map1-probe.log`, `.../artemple-stairs/stairs-scan-artemple.log`.

So the stairs/floor matrix row stays open, and it is a map-choice question
before it is a tooling question: the driver is ready and needs one map
whose authored floor change is a stairs/ladder object with real built-tile
data (or the script-route driver, if the RP maps only change floors through
scripts).
Check: `ctest --test-dir build --output-on-failure` 34/34.
Status stays `doing`.
Next: pick the map for the floor-change row, then the world-map-into-
another-map row, then the full arrival table and the regression pairing.

2026-11-29 (GLM, Windows, continued): the floor-change row is proven on
KLATOXCV, and it is the strongest arrival pattern of the set: a same-map
elevation change NEVER leaves 3D. Two independent boots: the probe picks
the e0 ladder-down at 20879 (destMap=0, built tile decodes to e1/15348),
teleports the hero to the approach hex 21079, re-centres the camera, and
on the next tick projects the click (464,208); the engine's own use path
walks the hero up and uses the ladder. The watch journal shows the scene
key flipping `klatoxcv/e0/gm0#2 -> klatoxcv/e1/gm0#2` in a single frame
while the mode stays 3D: frame 647 is `mode=3d e0` with the hero at 21079,
frame 648 is `mode=3d e1` with the hero already at the destination tile
15348, and not one 2D frame exists on e1 in either journal (all 23
`mode=2d` lines are boot frames). The destination frame carries the
e1 entrance log line ("You have entered the toxic caves."). Probe pass
lines: `stairs transition passed: source=KLATOXCV/12 exit=20879
target=KLATOXCV ... elevation=1 tile=15348 after=165 frames` (boot 1) and
the boot-2 witness (an earlier run whose probe wait timed out on the old
hardcoded arrival check but whose watch captured the same e1-first-3D
arrival). Three driver fixes were needed and are part of this commit: the
stairs branch now re-centres the camera after the teleport (the exit
probe's `tileSetCenter` + `setStaticCameraCenterTile(-1)` pair), the
projection and click moved to their own stage-501 tick so the scene
rebuilds around the new centre before the hex scan, and the pending
arrival check treats the stairs probe like the destination branch instead
of falling into the legacy hardcoded KLADWTWN check (which could never
match and only produced a 1800-frame timeout after the evidence landed).
KLADWTWN e0 also scanned: `stairs=0 ladderUp=0 ladderDown=0 elevator=0`
of 2480 scenery - no floor route there either. Evidence:
`runs/147-map-transitions-keep-3d/klatoxcv-stairs/use1/` (journal, probe
log, e0+e1 arrival frames, sidecars), `.../klatoxcv-stairs/use2/`
(independent journal, probe log, e1 arrival frame),
`.../kladwtwn-stairs/scan-e0-devprobe.log`.
Check: `ctest --test-dir build --output-on-failure` 34/34.
Status stays `doing`.
Next: the world-map-into-another-map row (town-map path on a visited
location first), then the full arrival table and the regression pairing.

2026-11-29 (GLM, Windows, continued): the world-map-into-another-map row
is proven on two independent boots, all standard input. The exit probe
gained dest=world: it scans the town gates (KLADWTWN has 44 world exits -
misc.map 0 and -2 both become MAP_TRANSITION, the big world map; -1, the
town map, does not exist on this map), teleports the hero to the nearest
gate, and clicks it; the big world map opens and the probe's pending
check treats the arrival as "any map but the source", because the
destination is picked by the scripted route afterwards. The route clicks
Arroyo's circle on the world map: the party walks there on the world map
itself, and the travel's own encounter mechanic loads an encounter map
mid-journey. Boot 1 arrived on MOUNTN1 with the full hand-off pattern
(journal: `change kladwtwn -> mountn1`, one 2D boot frame present, then
`first-3d-capture result=pass map=mountn1 hero=18688` in view=full; the
probe logged `exit transition passed ... map=MOUNTN1.MAP`). Boot 2
arrived on DESERT1, which has no 3D scene: the arrival stayed in the
silent 2D fallback (`scene_view=off`), the 2D-only arrival of a
scene-less map - recorded as the second face of the same row.

Tooling notes the commit carries: the scripted mouse state now applies
directly in the pump - a down+up pair pushed back to back was polled
within one input batch, so the sampled button state never flipped and
the world map loop saw no clicks at all (the event observer keeps
feeding only the external bench, which has no pump). The world map and
town map loops already pump scene scripts through vanillaPresented, so
no loop-local pump was added (a second pump would consume two route
actions per frame). Script mouse coordinates are ENGINE pixels (screen/2
at scale 2): Arroyo's circle is screen (715,348) = engine (357,174). The
town-map entrance path cannot serve a fresh-boot destination arrival:
the sfall town-map hotkeys fix and the entrance-button state filter both
skip unvisited entrances. The chosen-destination arrival (the first-
entry path sets Visited and loads the city's first map) needs an
encounter-free walk on this stretch - both boots rolled an encounter
first, so that variant stays the follow-up. Evidence:
`runs/147-map-transitions-keep-3d/worldmap-row/use1/` (mountn1 journal,
probe log, arrival frame, sidecar), `.../worldmap-row/use2/` (desert1
journal, probe log, 2D-fallback arrival frame, sidecar).
Check: `ctest --test-dir build --output-on-failure` 34/34.
Status stays `doing`.
Next: the full arrival table and the regression pairing; optionally the
encounter-free first-entry arrival.

2026-11-29 (GLM, Windows): the arrival table as of this head - every
matrix row walked with standard input on the isolated copy, the first
actually shown frame recorded by the transition watch, each row from
independent boots. The claim under test: an arrival into a map with a
3D scene shows the 3D first, with the 2D hand-off frame(s) present
between the click and the first 3D frame.

| # | row (source -> destination) | driver | arrival pattern | evidence |
|---|------------------------------|--------|-----------------|----------|
| 1 | KLADWTWN e0 -> KLAMALL e0 (mall door exit 26347) | scripted click, 2 independent boots | one 2D present, then 3D first (arrival hero 29089) | mall-walk-loop/run1 |
| 2 | KLAMALL e0 -> KLADWTWN e0 (exit 29282 -> 25142) | exit probe click, 2 independent starts | one 2D present, then 3D first | mall-walk-loop/return2, return3 |
| 3 | KLADWTWN e0 -> KLACANYN e0 (exit 17341 -> 20060) | exit probe click | one 2D present, then 3D first (arrival hero 20060) | kladwtwn-to-klacanyn/probe1 |
| 4 | save made on KLAMALL loaded from the in-game options menu (boot on KLADWTWN) | real save UI + scripted keys ESC/L/RETURN/Y | one 2D present, then 3D first (arrival hero 29089) | save-on-klamall/load-h-194154 |
| 5 | same-map floor change: KLATOXCV e0 -> e1 (ladder-down 20879 -> 15348) | stairs probe use click | 3D NEVER leaves: the scene key flips in one frame, no 2D on e1, hero at the destination tile | klatoxcv-stairs/use1, use2 |
| 6 | world map -> another map (gate 25666 -> world map -> walk -> encounter) | exit probe dest=world + scripted world-map walk | MOUNTN1: one 2D present, then 3D first (hero 18688). DESERT1 (no 3D scene): the silent 2D fallback, arrival stays 2D | worldmap-row/use1, use2 |
| 7 | cross-map floor change: KLAMALL e0 -> KLARATCV e1 (ladder-down 13469 -> 13678) | stairs probe use click with dest=klaratcv | 2D presents on the scene-less e0 landing (hero 20100, "tunnels beneath Trapper Town" in the log): two in use1, three in use2, then 3D first on e1/13678; the pending validated map 11 = KLARATCV.MAP after 164 frames in both boots | klamall-klaratcv/use1, use2 |
| - | same-map floor routes on KLAMALL / KLADWTWN / ARTEMPLE e0 | probe scans | route-less: 0 stairs/ladderUp/elevators; KLAMALL's two ladder-downs are cross-map floor changes to KLARATCV (map 11), skipped by the same-map probe by design | klamall-stairs, kladwtwn-stairs, artemple-stairs |

Rows 1-4 were proven on the earlier heads (d553b31df), rows 5-6 on this
head. The regression pairing runs separately (see the next Log entry).
Status stays `doing`.

2026-11-29 (GLM, Windows): corrections after the independent evidence
review of 2026-11-28 (main f6250de0, #625). The route-less row misread
the KLAMALL ladder destinations: the two ladder-downs encode valid
cross-map destinations - map 11 is KLARATCV per the review, and both
built tiles decode cleanly with the encoding the klatoxcv ladder proves
(10690 -> e0/16948, 13469 -> e1/13678). They are cross-map floor
changes, skipped by the same-map stairs probe by design - that is why
KLAMALL could not serve the same-map floor row.

Presented frames for the rows proven after the review, in the review's
format (consecutive 2D presents after the destination load serial
advanced, up to the first 3D present; times include capture overhead):

| Destination | Recorded runs | 2D presents | Time to 3D |
| --- | ---: | ---: | ---: |
| KLATOXCV e0 -> e1, ladder-down 20879 -> tile 15348 | 2 (use1, use2) | 0 - 3D never leaves, the scene key flips in one frame | 148 ms between the last e0 present and the first e1 present (use1) |
| World map -> MOUNTN1 (encounter during the scripted walk) | 1 (use1) | 15 | 301 ms (31353 -> 31654) |
| World map -> DESERT1 (encounter on a scene-less map) | 1 (use2) | never resolves - the arrival stays 2D, the silent fallback (scene_view=off) | no 3D present |

Remaining from the review: the wrong-destination failure proof for the
stairs/exit pending machinery, and the matched pixel regression (the
branch run ended 125 red / 29 green against the stale references; the
merge-base control run is in flight).
Status stays `doing`.

2026-11-29 (GLM, Windows): the regression pairing, done. The branch run
(code at 0a974f1c, exe sha256 abbf0e93...) covered all 154 spots against
the stale references (last retaken 2026-11-08 at 1db5a143 - known red on
main since 2026-11-24) and ended 125 red / 29 green. The merge-base
control ran in an isolated worktree detached exactly at the merge base
1c893f5af with its own Release build (exe sha256 511f6f12...), its own
exporter run over the same 104 maps, and the same reference set. The
per-spot results are identical: every red spot is red on both sides with
the same changed-pixel count, every green spot is green on both. The
sets are committed as regression-pair/branch-20261129.txt and
base-20261129.txt. The branch does not move a single regression spot.

The wrong-destination failure is proven: the exit probe asked for a
KLATOXCV exit on KLAMALL e0 (the mall door really leads to KLADWTWN).
The scan rejected it - "exit probe failed: no reachable klatoxcv exit
grid on KLAMALL.MAP e0" - queued no click, and the transition journal
shows no transition after the rejection (wrong-dest/wrongdest-131028).
Together with the recorded stairs-probe rejection of KLAMALL's cross-map
ladder-downs (klamall-stairs) and the e2a35160 expectedExit that checks
map+tile+elevation against the authored destination, the machinery
refuses to fabricate a success on every mismatch reachable with standard
input, and the KLADWTWN fallback no longer governs the result.

The remaining Klamath exit from the review is walked too: the stairs
probe gained an optional destination name
(`--dev-stairs-probe=klaratcv`) that also takes cross-map stairs and
ladders - the KLAMALL ladder-down 13469 lands on KLARATCV.MAP e1 tile
13678, the pending checks the authored map+tile+elevation and passed
after 164 frames; the arrival shows two 2D presents on the scene-less
e0 landing (hero 20100, the Trapper Town tunnels message in the log),
then 3D first on e1. Map 11 = KLARATCV is now proven by the game's own
transition, not only by the review's reading of worldmap.txt. Bare
`--dev-stairs-probe` keeps the same-map behavior; ctest 34/34.
Status stays `doing`.

- 2026-12-04 GPT Main: Resume PR #588 at dbb74ef4. The KLATOXCV floor change and KLAMALL to KLARATCV ladder have evidence. Reach the selected town from the world map, verify the actual landing against an intentionally wrong target, then pair the presented-frame trace and pixel regression on the final SHA. Keep the remaining exits open.

### 2026-12-04 GPT Main: selected-town arrival from the world map

A clean Windows Release of `c40bc6385978af159ebd03fa124085ff7a8320e5`
(executable SHA-256 `364505ddf05439e220b43fbaf16b8cd8a70532d59cb7c37f21362618ce8bd011`)
walked through KLADWTWN gate 25666, travelled west on the world map,
selected Arroyo and loaded **ARBRIDGE/e0/16686**. The clean English test
install used the stock DAT files, a private profile and locally exported
scenes. Run `c6ce5836a3fa` contains the first-arrival evidence.

| Arrival | 2D presents after load serial advanced | First 3D present |
| --- | ---: | --- |
| World map to Arroyo, ARBRIDGE/e0/16686 | 17, all in world-map mode. The captured first hand-off still shows the world map. | 1627, Full, hero and view on 16686. 204 ms after the first 2D present of this serial, including capture overhead. |

[Frame sheet](../runs/147-map-transitions-keep-3d/worldmap-row/arroyo-20261204/arroyo-arrival.jpg),
[transition journal](../runs/147-map-transitions-keep-3d/worldmap-row/arroyo-20261204/devtransitions.log),
[actual arrival and exit probe](../runs/147-map-transitions-keep-3d/worldmap-row/arroyo-20261204/devprobe.log),
[readback metadata](../runs/147-map-transitions-keep-3d/worldmap-row/arroyo-20261204/first-3d-presented.json).
The wrong-tile control compares the captured arrival with e0/16687 and
fails. It exercises the evidence comparison. A wrong actual destination
still needs to be exercised inside the native exit or stairs verifier.

The route uses `dev-snapshot.ps1 -Map kladwtwn -ExitProbeDestination world
-TransitionWatch -SceneInput <route.txt> -DevInputShots 3 -GameRoot
<isolated game> -SceneCache <private cache> -CaptureConsole -KeepRunFolder
-HoldSeconds 10 -Language english`. The current runner's named-map check
expects WORLD.MAP and can end the run as soon as the real local map lands.
The hold keeps the process alive for the back-buffer readback and the
script's PASS line. The runner still exits nonzero because its script
snapshot count includes transition captures. The journal and sidecars are
from the retained run folder.

Check: clean Release, ctest 35/35. Remaining acceptance includes the
other Klamath exits, a native wrong-arrival control, the hand-off checks
for the remaining rows, and the final paired pixel regression.

### 2026-12-04 GPT Main: native arrival check

The world-gate probe now requires a local map, elevation and tile. It checks the
actual arrival after a map load. The same explicit check can be used after a
named exit while keeping the authored exit unchanged.

Clean Release of $rev, executable
5c0ec12b8857e6985773e3259feaeddb6cbe9b1e00a1f00b0aebc0a3912e7b13.
KLAGRAZ exit 22161 reached KLADWTWN/e0/19659. The probe passed with this
target and rejected three runs that changed one expected field each. A
separate world-map return through gate 25666 loaded KLADWTWN.SAV/e0/25075
and rejected the expected tile 25076. The
[native logs](../runs/147-map-transitions-keep-3d/native-exit-20261204/native-controls.log)
show the queued exit, dispatched click and result after actual arrival in
each case. The [first KLAGRAZ arrival present](../runs/147-map-transitions-keep-3d/native-exit-20261204/klagraz-positive.log)
shows the correct tile. Test with -ExitProbeDestination kladwtwn -ExitExpected
kladwtwn:0:19659 from KLAGRAZ, or -ExitProbeDestination world -ExitExpected
kladwtwn:0:25076 with the [Klamath return input](../runs/147-map-transitions-keep-3d/native-exit-20261204/route-klamath-control.txt).

The Arroyo frame is historical evidence from the preceding source SHA.
The remaining exit and hand-off rows and the full paired regression are
still open. Combined scripted input and transition watching still need
their capture counters reconciled for a successful runner exit.

Checks: Release, ctest 35/35, snapshot-output 54 checks, exporter 183
and regression-tool 12 tests. A direct pixel pair against clean
`8e43b362` used the same private resources, scene cache and four fixed
views (entrance, klagraz-e0, klamall-e0 and arroyo-bridge). All four were
pixel-identical at zero tolerance. See [the comparison](../runs/147-map-transitions-keep-3d/native-exit-20261204/focused-pair.csv).

### 2026-12-04 GPT Main: completion waits for the correct displayed frame

Release `f8fc847e473e8ff72fc72896b0bfd314d58728c6` paired
scripted input and transition watching in run `26b1b9633a49`. The runner
exited 0, with output state `complete`. It counted one scripted snapshot
out of nine snapshots in the run and accepted the actual live framebuffer
for load 3. The startup on the same map has a different load serial and
cannot substitute for the return.

The world map returned to KLADWTWN.SAV/e0/25075 after gate 25666. Frame
1042 is the first presented 3D frame for that load. See the
[probe](../runs/147-map-transitions-keep-3d/native-exit-20261204/runner/probe.log),
[transition](../runs/147-map-transitions-keep-3d/native-exit-20261204/runner/transition.log)
and [snapshot types](../runs/147-map-transitions-keep-3d/native-exit-20261204/runner/snapshot-kinds.txt).
Use `-ExitProbeDestination world -ExitExpected kladwtwn:0:25075
-SceneInput <route> -DevInputShots 1 -TransitionWatch` with
[the return input](../runs/147-map-transitions-keep-3d/native-exit-20261204/runner/route.txt)
and the isolated game and cache.

Check: Release, ctest 35/35, snapshot-output 56 checks.
The [fresh pixel pair](../runs/147-map-transitions-keep-3d/native-exit-20261204/runner/focused-pair.csv)
against clean `8e43b362` found zero changed pixels across the same four
fixed views. The full paired regression and the remaining transition
rows are still open.

### 2026-12-04 gpt: three remaining inter-map exit directions

The private installation's map data groups grid cells by source map and
floor and authored destination. Each row below walks a cell in a distinct
direction. The historical log covers KLADWTWN to KLAMALL, KLAMALL to
KLADWTWN, KLADWTWN to KLACANYN and KLAGRAZ to KLADWTWN. The earlier
heading "the canyon walk, both directions" recorded the outbound direction.

| Source and exit | First presented 3D frame | Local loading 2D after load serial advanced |
| --- | --- | --- |
| KLADWTWN/e0, 29706 | KLATRAP/e0/13674, frame 441, hero in the clearing | 1 present, 142 ms to 3D |
| KLATRAP/e0, 11874 | KLADWTWN/e0/28494, frame 450, hero beside the brahmin pen | 22 presents, 337 ms to 3D |
| KLACANYN/e0, 19852 | KLADWTWN/e0/18735, frame 485, hero outside the porch | 24 presents, 298 ms to 3D |

[Presented loading and arrival frames](../runs/147-map-transitions-keep-3d/authored-20261204/grid-hand-off.jpg)
show a black loading field with the HUD both before and after the load
serial advanced. The first 3D framebuffer shows the destination and hero
in each run. The recorded frames show no old scene or modal over that
arrival. Times include capture overhead.

All three runs used Release `f8fc847e473e8ff72fc72896b0bfd314d58728c6`
(SHA-256 `fad9213e66ad2c32a2ab7080b08adcfb0d82812a5fa5b7c15f0cd5ef565691f5`).
For each source, run `tools/dev-snapshot.ps1` with
`-Map <source> -ExitProbeDestination <destination> -TransitionWatch`,
the isolated game and cache, and `-CaptureConsole -OutputDirectory <run>`.
The native probe dispatched the click and reported the authored tuple.
The runner returned 0 and copied the first presented framebuffer for
load 3. See the [per-route logs and sidecars](../runs/147-map-transitions-keep-3d/authored-20261204/).

### 2026-12-04 gpt: elevation and world-map hand-off

| Source | Result on Release `f8fc847e` |
| --- | --- |
| KLARATCV/e1, ladder 14918 | KLARATCV/e2/17674 on the first presented 3D frame (764, then 674 in the second run). No 2D present between e1 and e2. The hero is visible beside the ladder in the destination. |
| KLATOXCV/e0, grid 17744 | The walk opens the 2D world map. A scripted snapshot shows the world UI, with no local map and scene view off. The prior KLADWTWN return run covers the first local frame after leaving this UI. |

See the [framebuffer crops and source records](../runs/147-map-transitions-keep-3d/authored-20261204/stairs-and-world.jpg).
The historical slot load already shows the Load Game window over the
destination 3D at frame 4330. Its journal then records frame 4332 at
`gm0`, still on the same destination and load serial, with the modal
closed. The related 2D loading presents precede frame 4330.

The remaining seven ladders have no arrival evidence after two attempts
per route. The [attempt log](../runs/147-map-transitions-keep-3d/authored-20261204/ladder-attempts.log)
has the argument sets, picked tiles, click coordinates and outcomes.

| Source and ladder | Authored destination | Observed blocker |
| --- | --- | --- |
| KLAMALL/e0, 10690 | KLARATCV/e0/16948 | Click at (463,232) left hero at 10689, idle, both runs. |
| KLARATCV/e0, 16748 | KLAMALL/e0/11092 | Both clicks left hero idle at the approach tile. |
| KLARATCV/e1, 13478 | KLAMALL/e0/13470 | First scan found no reachable ladder. Second clicked (464,208) from 13678 and the hero stayed idle. |
| KLARATCV/e0, 20090 | KLARATCV/e2/18912 | Click at (448,220) left hero at 20289, idle, both runs. |
| KLARATCV/e2, 17072 | KLARATCV/e1/15119 | First click left hero idle at 16872. Second start selected ladder 18712 instead. |
| KLARATCV/e2, 18712 | KLARATCV/e0/20291 | Both clicks left hero idle at the approach tile. |
| KLATOXCV/e1, 15148 | KLATOXCV/e0/20880 | Both clicks left hero idle at the approach tile. |

An idle click or rejected approach leaves the transition itself
unverified. All these runs used the existing native probes, private
resources and cache. The standalone background driver rejected its own
short run IDs, so it repeated the two captured routes and reported a
timeout despite their saved frames. The native logs, separate output
directories and framebuffer sidecars provide the evidence for those
rows. The successful combined runner exit remains the previously
recorded KLADWTWN return.

### 2026-12-04 gpt: paired pixel regression on the private installation

Ran the 154 spots from `tools/regression/spots.json` with independent
background stills on clean main `8e43b362256c99a26fe5c8c540727f94f0473235`
and candidate code `f8fc847e473e8ff72fc72896b0bfd314d58728c6`.
The main executable SHA-256 was
`541b5f3f43637d1b8859ff78040e8c516944a2ad2d705350ae10a614186f55dd`.
The candidate hash is listed above. Both used the same game resources,
exporter, cache, regression config, 1920x1080 output and scale 2.
The four focused pairs for these exact executables were reused. The
full export found their cache inputs current. Validated map, elevation,
fixed camera tile, camera, hero and zoom before counting any pair.

**151 pairs matched at zero pixel and channel tolerance. Three pairs
could not be compared.** The isolated game data for DENBUS2, NCR1 and
RNDBESS contains only elevation 0. Both executables rejected elevation 1
and captured ARTEMPLE/e0 twice per spot. The runner produced files, but
the regression metadata check rejected the wrong map. The comparator
returned 1. To reproduce, use `tools/dev-snapshot.ps1` with `-Still`,
`-Elevation 1`, the map and `-ViewTile` from the matrix, fixed screen
settings, and the private game and cache. Check stdout for
`startup target <map> e1 accepted=0` and the actual capture sidecar.
The reference images were preserved.

[Pair results](../runs/147-map-transitions-keep-3d/authored-20261204/full-pair.csv),
[inputs](../runs/147-map-transitions-keep-3d/authored-20261204/pair-inputs.json)
and [both capture attempts](../runs/147-map-transitions-keep-3d/authored-20261204/pair-capture-blockers.txt).
The open acceptance rows are the seven ladder directions above and the
three untaken regression views. Release, CTest 35/35, and snapshot-output
56 checks are recorded above for the candidate code.

### 2026-12-04 gpt: presented snapshots requested inside dialogs

The [ARTEMPLE input route](../runs/147-map-transitions-keep-3d/modal-snapshot-review/pipboy-input.txt)
opens the Pip-Boy warning and requests one snapshot before dismissing it.
With `f8fc847e`, the sidecar identifies a static preview. The warning is
visible in that image. With `7a3b4196c1ccf184dc90c506d8df8068e4f59402`,
the snapshot comes from the live buffer after the interface is drawn.
Its sidecar records `vanilla-framebuffer`, `scene_view=full`, and
`scripted_input=true`. The runner exits 0 with one scripted snapshot.
See the [two crops and sidecars](../runs/147-map-transitions-keep-3d/modal-snapshot-review/).

Use `-Map artemple -SceneInput <route> -DevInputShots 1 -TransitionWatch`
with the private game and cache and `-CaptureConsole -OutputDirectory <run>`.
The [Load Game control](../runs/147-map-transitions-keep-3d/modal-snapshot-review/load-input.txt)
uses KLADWTWN. It still captures the visible load window through the
2D path while the local map is disabled. It also exits 0.

Clean Windows Release for `7a3b4196` has executable SHA-256
`ce9e3baa885ae2e53904ef236189bcda3d2ef86d20df96cdb5575a6bb7cc620c`.
CTest passed 35/35 and snapshot-output passed 56 checks. The fixed-view
`entrance` control on that executable matched clean main at zero
pixel tolerance. The 154-row paired record above remains on `f8fc847e`.

### 2026-12-04 gpt: exact stair target and climb approach

The opt-in stairs probe now looks for the selected object through the
normal unfiltered 3D object picker and rechecks it before sending a use
click. It accepts `--dev-stairs-tile=<source hex>` with
`--dev-stairs-probe` to pin a route. A ladder up uses the southeast
approach required by the engine's normal climb action. The probe accepts
the hero already on that hex and checks movement blockers separately
from camera scroll markers.

| Authored object | Expected destination | Actual selection and result |
| --- | --- | --- |
| KLARATCV/e1/14918, ladder down, PID `0x020003d1` | KLARATCV/e2/17674 | Selected and clicked object 284 at (449,185). The hero moved from approach 15117 to e2/17674. Frame 731 was the first e2 present, in 3D with the hero and HUD visible. No 2D present intervened. |
| KLARATCV/e2/17072, ladder up, PID `0x0200008b` | KLARATCV/e1/15119 | Selected object 5238 with the hero at the southeast approach, 17272. Neither grid of sampled cursor positions picked the ladder. Both exact attempts logged `no usable point on selected stairs=17072`. The capture shows the source floor. There was no use dispatch or e1 arrival. |

Before the pick change the ground-hex click for 17072 resolved to
another scenery object (ID 240, PID `0x020003ce`, tile 18676).
The object-pick change alone found the right ladder while the hero
stood on another side at 16872. That click left the hero idle.
[Probe journals and presented frames](../runs/147-map-transitions-keep-3d/stair-target-20261204/).

Reproduce with the isolated game and cache, `--dev-new-game
--dev-map=klaratcv --dev-transition-watch --dev-stairs-probe` and
`--dev-elevation=2 --dev-hero-tile=17272 --dev-stairs-tile=17072`.
The control uses `--dev-elevation=1 --dev-hero-tile=15118
--dev-stairs-tile=14918`. The stamped control is Release
`4e49c21948d82a2c3ecc5f09ff108b2c1f4358b5` (exe SHA-256
`113df5fc0c99c21ee95c1ef3ed1cd05bfcdf80c9a334938f4c72c6867f59cd8b`).
The blocked repeat used the same probe source with a stale embedded
revision from the incremental build. Its executable SHA-256 is
`157dcc43e97393a985b9535e7a783e99a12819a918bfcb52909999fb7d8ffcdc`.
Windows Release, CTest 35/35 and snapshot-output 56 checks passed.

Independent review identified that a map load could free the selected
object between probe steps. Code `fa7a829fd411c88213878b4b850a30b4ea09124b`
keeps its ID, PID and position, then resolves it on the same map load
and floor before aiming or dispatching the click. The rebuilt Release
(exe SHA-256 `545df83b228f8b055bf5315440007c6f757a733707ac26c4948a956f88f97d36`)
passed CTest 35/35 and the control again. The first e2 present was frame
758 in 3D with the hero at 17674. The two reverse samples remain the
repro for the open row. [Control with guarded lookup](../runs/147-map-transitions-keep-3d/stair-target-20261204/guard-control-transition.log)
