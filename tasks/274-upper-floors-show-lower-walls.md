---
id: 274
title: An upper floor shows the tall walls of the floor below, as the original does
milestone: M1
status: blocked
owner: gpt
suggested: gpt
priority: normal
tier: 2
claude-only: no
user-check: no
depends-on: []
reviewed: no
---

## Goal

On an upper elevation the 3D view shows the lower elevation's tall walls where the original 2D picture draws them.

## Context

- 224's find F2 (denbus2 e1): the original draws the lower elevation's tall walls into the upper view, the 3D upper scene does not. Evidence: `runs/224-geometry-second-pass/f2-denbus2-e1-2d-vs-3d-now.jpg`.
- One exporter rule for every map with stacked elevations, not a denbus2 case.

## Acceptance

- Classic | 3D pairs on denbus2 e1 and two other maps with a floor above walls, in `runs/274-upper-floors-show-lower-walls/`.
- Maps without such walls keep their scene files byte for byte (name the check).
- Exporter tests, ctest and the pixel regression pass; changed spots listed with the reason.

## Out of scope

Roofs (190) and the floors' own tiles.

## Log

- 2026-11-13 claude: cut for glm's weekend queue (the owner: more tasks for glm).

- 2026-12-04 GPT Main: Continue PR #541. Capture the same upper-floor view in Classic and 3D on two maps. Check where the lower-wall band stops and which floor supplies the light.

### 2026-11-19 glm (historical branch log)

- 2026-11-19 glm: the mechanism established with fresh classic-2D captures
  (dev-snapshot -Classic, DENBUS2.MAP elevation 1, verified in the sidecar):
  denbus2 e1's own data is 83 floor squares - a dirt strip at the map's
  north edge (rows 0-2), 0 objects, 0 roofs; everything else in the 2D view
  (street, building, walls) is elevation 0's scene the game draws past the
  upper floor's boundary. The 3D upper scene had none of it. Exporter rule
  (f91b25bb): an upper elevation's scene carries the lower elevations' wall
  objects, drawn first like the lower scene is, VISUAL ONLY - their faces
  never join this floor's blocking or light (the original upper floor keeps
  its own walkability and light grid). Serials name the combined list; the
  sidecars take it from the builder (export.py). denbus2 e1: 0 -> 833 wall
  rows. Byte-for-byte: without lower walls nothing changes - denbus2 e0's
  game-read files (floor/walls/baked/shadows/projection.bin, all png) are
  byte-identical across the rule, scene.json differs only in the
  exporterVersion stamp (bumped 1.13.0 -> 1.14.0; the game-side expected
  version constant rides PR 540 and needs the rebase after 540 lands).
  Tests: tools/scene_export/test_lower_walls.py (3), scene_export suite
  151/151.
- 2026-11-19 glm, later: the renderer half - walls.bin's rows must NAME
  their object (the sidecar takes the combined list) or the game view skips
  them; and the loaded walls' ground rectangle unions into the map clip
  (walls.cc staticWallExtent, scene_view.cc authoredMapClip) so a tight
  floor hull never hides a carried wall. Proof: denbus2 e1 -ViewTile 16497
  shows the lower walls over the void (before: only the strips). Evidence
  pairs for denbus2/denres1/ncrent e1 (same -ViewTile camera, classic left,
  3D right) in runs/274-upper-floors-show-lower-walls/; ctest 29/29.
  Honest limits in the README: the 3D shows the walls everywhere, the 2D's
  band was not traced to its code path (a zone-limited rule is the possible
  refinement); the lower walls take the upper floor's ambient, not the lower
  scene's light.

### 2026-12-05 gpt

- Diagnosis before changing the draft implementation: on main 475ec2ccc, the
  RPU DENBUS2 e1 camera at hex 1110 reproduced the street and walls from
  F2. The Classic room and wall passes render the current elevation only.
  The full viewport fits within the authored visible area, so the tile
  refresh skips its clear, and previously drawn e0 pixels survive where
  e1 does not paint. A private build that only forced the e1 clear removed
  603,680 pixels of the apparent band. Its cleared e1 frames with and
  without the 923 e0 walls were pixel-identical. The e1 floor strip
  remained. The retained wall pixels already contain the e0 draw's light.
  See the buffer comparison and instrumentation in
  [the run](../runs/274-upper-floors-show-lower-walls/README.md).

- Disposition: retire the draft carry and clip union. The engine,
  exporter, version 1.14.0, and face masks match integrated main
  `475ec2ccc3408bf12c5f5ec4186952762246ba70`. Git preserves both
  main and the historical PR head `d9cb8e04e3cc4ee9adabc7c6013883c97a37d7e0`.
- Reproduce: use the isolated stock and RPU fixtures, run Classic and
  3D snapshots with the same map, elevation and view hex, then repeat
  with the lower or upper walls hidden or the diagnostic clear forced.
  The [run](../runs/274-upper-floors-show-lower-walls/README.md) gives
  exact commands and includes new pairs for DENBUS2, DENRES1 and NCRENT.
  Five matched 3D cameras have zero differing pixels against main,
  with the authored clip active.
- Byte check: independently export both revisions on the same RPU
  fixture. Compare the complete file list and every byte for the ten
  scenes, including the no-wall RNDBESS e1. All 118 files match.
  [Input and output SHA-256s](../runs/274-upper-floors-show-lower-walls/verification.json)
  include the MAP, captures, scene files and executable hashes.
- Windows Release tested `9aae5227f4c6dba0d17cf8818c744ab757b09897`
  with executable SHA-256
  `5812f6c4af2ffb88581796761dfc445b34dc0000c11eb2554f07992ecd5390d8`.
  CTest 39/39, Python exporter 184/184, regression checker 12/12.
  The cold stock DENBUS1 e0 run reached full 3D from an empty cache.
  Stock DENBUS2 e1 was rejected. The final changes after the tested
  runtime commit are evidence and task documentation.
- Pixel regression: 16 of 154 spots, same input and camera per spot,
  separately rendered on main and the PR. All 16 comparisons passed
  with zero differing pixels. Against the committed references, both
  builds matched 2/16 and reproduced the same 14 mismatches.
  The reference tree was preserved. Coverage and per-spot counts are
  in the run data. The stock tests used Fallout 2 CE Classic mode.
- Independent review: `/root/terra_274_review`, gpt-6.1-terra, XHigh.
  The reviewer confirmed the framebuffer and lighting explanation,
  historical pair preservation, byte comparison and matched regression.
  See [PR #541](https://github.com/Eugenius-S/f2-reimagined/pull/541)
  for the CI on the final head.

- Blocked on the card's historical pixel gate. The same 14 selected
  references fail on independent main and PR builds with exactly the
  same pixels and counts, while the matched comparison passes 16/16.
  The full 154-spot historical comparison has no passing result on the
  available isolated fixtures. To close the card, supply the historical
  reference fixture/configuration that passes the baseline and rerun
  the full gate, or have Main explicitly accept the diagnostic-only
  disposition with the recorded targeted check. The old references
  were left intact.
