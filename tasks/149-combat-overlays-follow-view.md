---
id: 149
title: Combat outlines, the hex cursor and floating text follow the 3D turn and zoom
milestone: M1
status: blocked
owner: gpt
suggested: gpt
priority: high
tier: 2
claude-only: no
user-check: yes
depends-on: []
reviewed: no
---

## Goal

On a turned or zoomed 3D view, what the game draws over the map in combat
sits on the thing it belongs to: the friend and foe outline follows the
critter's shown sprite, the hex cursor and its to-hit number sit on the
hex, floating text above the head.

## Context

- 135 step 1 (#211) draws the combat outlines from the scene module, the 2D
  outline moved to the hex the scene shows (`scene_overlay.cc`
  `drawOutline`). Codex on #211: `scene_objects.cc::shownArt()` picks a
  camera-relative sprite side while the outline uses `object->fid` and
  `object->rotation` at the original size, so a turned view outlines
  another silhouette and a zoomed view an unscaled one.
- Build the outline from the shown art, with the card's projection and
  scale (in the renderer, as an edge pass on the sprite card, or by
  drawing the shown frame's outline into the overlay at the card's size).
  Check the hex cursor and floating text the same way at zoom 0.5 and 2 and
  turn ±30.

## Acceptance

- Captures at zoom 0.5, 1, 2 and turn 0, +30, -30 in combat (146's fixture
  when it lands, or a still with highlighting on) in
  `runs/149-combat-overlays-follow-view/`, outline on the sprite in each.
- The 2D picture and the unturned zoom 1 view look as before.
- ctest passes.

## Log

- 2026-11-01 Cut from Codex's review of #211.
- 2026-11-02 The owner, live: the outlines keep their size on a zoomed view (`runs/inbox/2026-11-02-combat-outlines-unscaled.png`).

### 2026-11-05 gpt

Done: Turned/zoomed outlines now use `shownObjectArt()` and the projected
sprite card. Floating text anchors project from the same game-space tile and
height; cursor/tile anchors and ground/object picks use the active camera
projection. The old path is kept at zoom 1 with no turn. Preliminary live
captures and sidecars are in `runs/149-combat-overlays-follow-view/`.

Next: Capture the combat outline, hex cursor/to-hit number and damage text at
zoom 0.5/1/2 and turns 0/+30/-30, plus the unchanged 2D and unturned zoom 1
views. The available background save is not in combat. PR #220's combat
fixture remains draft after its two startup failures. A Klamath bark-fixture
run at zoom 2/turn 30 stopped after one scene capture and did not complete the
fixture. Its diagnostic image and metadata are in
`runs/149-combat-overlays-follow-view/`. No combat-overlay acceptance is
claimed; keep this PR draft.

Check: Release build passed; CTest 20/20, scene-export tests 125/125,
regression tests 12/12, `git diff --check`, `check_runs_size.py origin/main`,
and `check_public_content.py origin/main` passed. A live scene snapshot showed
30 degrees at zoom 0.5. The unturned probe snapshot showed the zoom 0.5 cursor.
The first probe used the wrong `-SceneCache` directory and correctly failed
with a missing `floor.bin`; the run passed after using `build/scene-cache`.
### 2026-11-05 gpt

Done: Added two inspected runtime JPEGs showing the live Klamath bark text at zoom 2 with no camera turn: `devhero-20261105-153127-000-zoom2-unturned-bark.jpg` and `devhero-20261105-153132-000-zoom2-unturned-bark.jpg`. Both have JSON sidecars; images are below 1 MB. The source PNGs and harness logs were preserved under ignored `build/149-runtime-text-zoom-source/`.

Next: Combat outline, cursor/to-hit and damage-text acceptance is still missing. This new text capture is unturned and does not establish combat behavior or camera-turn projection. Keep PR #300 draft.

Check: `dev-snapshot.ps1 -UiFixture bark -Zoom 2` completed with `UI_FIXTURE PASS`, first/replacement text visible, and clear of old runs. Inspected the captured game frames. The earlier passing build and test results remain applicable because this documentation/evidence-only update does not change code.

### 2026-11-05 gpt blocked
Done: Added a live unturned zoom-2 Klamath bark capture; the floating text fixture passes. It does not establish combat overlays or turned projection.
Next: Resume the combat acceptance when task 146's fixture works, or a separate safe combat save becomes available. Keep PR #300 draft.
Blocked: The combat fixture PR #220 is draft after two startup failures, and the available background save is not in combat. The one turned zoom-2 bark fixture attempt stopped after its initial scene capture; it was not repeated. No combat overlay acceptance is claimed.
Check: `runs/149-combat-overlays-follow-view/devhero-20261105-153127-000-zoom2-unturned-bark.jpg` and sidecar; #220 is still draft at 3751e138, #300 remains draft.

- 2026-11-08 glm: the fly-camera projection work landed as PR #300 (6e65fccb); what 149 still owes (matched combat captures at zoom 0.5/1/2, turns 0/+30/-30) waits on task 146's fixture.

- 2026-11-08 glm: the fly-camera projection work landed as PR #300 (6e65fccb). Still owed: matched combat captures at zoom 0.5/1/2 and turns 0/+30/-30, waiting on task 146's fixture.

### 2026-11-12 glm: the zoom half proven on the 146 fixture; the turn half blocked with the diagnosis

Done: the acceptance's zoom captures, on the merged combat fixture
(#408). kladwtwn e0, the fixture's player-targeting frame at zoom 0.5, 1
and 2 (turn 0): the outline hugs the critter's shown sprite at every zoom;
the runs complete all four phases and PASS. Evidence in
runs/149-combat-overlays-follow-view/ (zoom05/zoom1/zoom2-turn0-targeting
.jpg). The unturned zoom-1 view and the 2D picture are unchanged (the
pixel regression on the 146 merge: 150 points, 0 changed pixels).

Blocked (the turn half, two attempts):
- Attempt 1: the outline's projected path already engages at a turn (the
  renderer's gFlying is true once the turn's pose lands, so
  sceneCameraTransformed() is already true); adding cameraTurned() to the
  gate changed nothing. Captures at turn +30/-30 still show no outline on
  any critter (zoom1-turn30-targeting.jpg, zoom1-turn-30-targeting.jpg).
- Attempt 2: instrumented the whole path (F2CE_OUTLINE_DIAG). Findings:
  shownOutlineProjection succeeds for every outlined critter;
  objectDrawSceneOutline places its ink (157/133/107 pixels placed) but the
  placed positions sit far from the drawn critters: the same card's quad
  projects about 120 logical px above (and left of) where the renderer
  draws that card, and one critter's outline placed on the hero's hex.
  The suspect pair: scene_renderer's staticScreenFromWorld fly path
  (flyCameraMvp over gFly) versus the mvp the cards actually draw with at
  the turn; the zoom path works because it projects through
  gameViewProject (the game's oblique view) instead. The second gap: the
  target's own outline draws in the mouse-cursor pass (the legacy
  objectDrawOutline), which does not follow the turn at all.
  What is missing: the exact transform the drawn cards get at the turn
  (the fly-mvp pipeline in scene_draw versus the camera path the overlay
  projects with), and a projected outline for the cursor pass.

Next: align the overlay's projection with the card draw's turn pipeline
(the renderer owns both), then the turn captures complete the acceptance.
Check: the diag runs' logs under build/probe-149[bcdef]-t30/
(process.stderr.log); the captures in
runs/149-combat-overlays-follow-view/.

- 2026-12-04 GPT Main: Blocked on the rotated combat overlay projection. The #146 fixture works at zoom. Compare the drawn card transform and the cursor-pass outline at +30 and -30 degrees on the same target before resuming acceptance.
