---
id: 224
title: Geometry second pass: re-walk the 3D-live maps hunting and fixing flaws
milestone: M1
status: done
owner: gpt
suggested: gpt
priority: normal
tier: 3
claude-only: no
user-check: no
depends-on: []
reviewed: yes
---

## Goal

A second pass over the geometry of every map that is live in 3D: walk
the spot list with fresh eyes, find what is wrong in the rendered
scene (a thing sunk, floating, poking through, split, z-fighting,
missing, an edge gap), and fix each find or hand it to its batch.

## Context

- Folded in from 243 (2026-11-09, owner: one object is not a task of its own): the artemple entrance base (stairs, dome bottoms) is baked into the floor and shades as ground while the building cards above take one shade (241). Look for the same on every multi-piece building in the pass; the exporter should leave such a base to the cards. Details in `tasks/243-composite-building-not-baked-into-floor.md`.
- The owner's ask (2026-11-06): a second geometry pass, hunting flaws
  and fixing them.
- Earlier sweeps each covered one slice: 075 the shapes algorithm, 129
  the Klamath graphics sweep, 168/170/171 the map batches, 190/191/192
  the roofs/furniture/vehicles batches. This pass re-walks the whole
  live set with the tooling those landed: the spot list in
  tools/regression/spots.json (154 spots, 111 maps), the owner shot's
  region mark (183) for pinning a find to hexes and objects, the
  teleport for reaching any spot in a live run.
- A find is pinned by spot, hex and frame before any fix: no
  silhouette-metric hunts (the beds' lean is the art, not a bug), and
  a proto's material line lies (the "Wooden Table" that is metal).

## Acceptance

- Every spot of the tour list reviewed; the pass's frames and the
  find register in runs/204-geometry-second-pass/ (one line per find:
  spot, hex, what is wrong, frame).
- Each find either fixed (its own PR, the gate green on the touched
  spots' stills) or folded into its batch task (190/191/192) or the
  inbox with the evidence link.
- No reference refresh without the owner's word.

## Out of scope

The floor extension pass (202), the regression harness (203), new
maps entering 3D (187), view-persistence (173, the owner's draft).

## Log
- 2026-11-08 claude: owner order 2026-11-08: 240 (inner-wall graffiti over the outer wall, kladwtwn tiles 28890/29091/29291, crop `runs/240-decal-through-wall/`) folded in; this pass waits behind glm's 239, 172, 211, 212.
- 2026-11-10 glm: the agent-side precursor sweep of the owner's city
  review (175–182) done - 66 city map-elevations × (hour12 3D,
  hour18 3D, classic 2D) on exact main ba79b58d; 183/198 frames
  valid and machine-validated, all judged. Three finds, all
  exporter/renderer-level, each wanting its own diagnosis:
  F1 kladwtwn e0 black map-edge wedge (2D dirt road continues
  there), F2 denbus2 e1 whole-elevation geometry missing (only a
  dirt strip + corner patch render; 2D shows the full level),
  F3 newr2 e0 Shark Club marquee upper sign face black (2D fully
  lit). Evidence pairs in `runs/224-geometry-second-pass/finds/`,
  register + coverage in `runs/224-geometry-second-pass/README.md`.
  Five maps hang the engine at load (classic too): klacanyn e0,
  klatoxcv e0/e1, broken2 e1, newrvb e0 - own task 246; their
  sweep coverage waits on it. Non-finds and the one low-confidence
  leftover (artemple e0 right-edge boulders) in the README.
  The full ~420 MB shot set stays on the machine, not committed.

### 2026-11-12 glm: F1 verified fixed; F2 re-diagnosed, not a 3D defect

- F1 kladwtwn e0 black map-edge wedge: FIXED on main. Fresh frame at the
  same view tile 24678 (build/probe-224-f1/, the copy in
  runs/224-geometry-second-pass/f1-kladwtwn-e0-now.jpg): the road and
  sidewalk continue to the map edge; the wedge is gone. The fix is 202's
  quadrant fill (merged #320), after this find was registered.
- F2 denbus2 e1: NOT a 3D defect. The map's own data at e1: 9917 of 10000
  floor squares are tile 1 (the retail void paint, undrawn in vanilla
  too), 66 drawn squares (the dirt strip), 0 objects on the elevation
  (the map's three object lists: 4091 objects all on elevation 0). The
  fresh classic 2D frame at e1 (build/probe-224-f2-2d/) renders the same
  content the 3D renders: the dirt strip, the void, and the level-0
  scenery sprites that poke into the view from the north. The old find's
  2D png over-described the content ("the whole level"): what it shows is
  the level-0 scenery's sprites and the void. The one real residual: at
  elevation 1 the vanilla 2D draws the tall walls of elevation 0 that
  reach into the view, and the 3D's upper-elevation scene does not
  include them - recorded as the next exporter rule (upper elevations
  include the lower one's tall walls), evidence pair
  runs/224-geometry-second-pass/f2-denbus2-e1-2d-vs-3d-now.jpg.
- F3 newr2 e0 Shark Club marquee: still open, untouched this pass.
- 2026-11-13 claude: finds F2 and F3 cut as 274 and 277; the full re-walk cut by region as 279-282. This file keeps the register and the finds of other kinds.
- 2026-11-27 glm: the artemple e0 narrow cross-check, from existing artifacts only (the
  Windows slot freed for Main's clean #285 release measurement; no captures this round).
  The 243 base-ownership rule's shipped form is the ownership mask, not cards over the
  base: the stairs and the two lower tower sections stay in the floor atlas (they are the
  original floor art, runs/224-geometry-second-pass/temple-floor-shadow.md) and take the
  scenery group's sun verdict through the authored mask - tools/scene_export/floor_receivers.json
  key "artemple:0" (artFile 33555805, tile 16491, three floor guards 2156/2169/2225) baked
  into the scene cache as floor-receiver.bin (magic F2FR, 251618 bytes), read by the renderer
  at floor.cc:48. Export match: the walk-era scene cache (exporter 1.13.0) already carries
  the receiver, so the export matches the current rule. Frame match: the 279 walk's own raw
  capture of the entrance view (artemple e0 view tile 17288, game camera, shot 2026-11-25
  21:33 on the walk build, raw PNG in build/walk/279/artemple-game/ per that run's README)
  shows the stairs, lower towers and braziers as one shaded structure - the "clean" verdict
  of the 279 walk holds for the base-ownership rule, and the 09:00 before/after
  (temple-floor-shadow-09.jpg) covers the same base at a second hour. Remaining artemple e0
  item: the low-confidence leftover in the register - the right-edge boulders (2D shows grey
  rocks at the right edge of the entrance view, 3D looks bare). Pinned spot for the next
  session, no capture taken: artemple e0, view tile 17288, hour 12, the right edge of the
  frame (x about 1700-1920 of 1920); the control is the classic 2D frame at the same view
  tile; the check is whether the grey rocks exist as objects/cards in the 3D export or are
  missing; coverage limit is this one zoomed crop - no silhouette-metric hunting.
- 2026-11-27 glm: the boulders leftover probed with one control pair from a separate stock install (Main's slot free): artemple e0 view 17288 hour 12, 1920x1080 both sides. The top grey pile (roks3.frm, tiles 17103/17104/17106/17304) renders in both engines, so the original "3D looks bare" does not reproduce there; the pair's cameras do not pixel-align (the 3D static preview frames wider and shifted versus the classic's centre-tile camera), so the classic's bottom-right rock stays inconclusive and no rule or mask changed. Pair, SHAs and the art linkage recorded in runs/224-geometry-second-pass/README.md ("The right-edge boulders pair"). Frame SHAs: classic e90522aa4cb362dcb8b3effe2ef3c9a1183d55656686715fa4cd4d8d11fb6318, 3D 01680412191bc91fa77c3be3a5a885f41cfd5dd82dbfc27e27c096fd4af6ee0f.

- 2026-12-04 GPT Main: PRs #621 and #623 retain the right-edge boulder comparison. Match Classic and 3D framing on ARTEMPLE e0 tile 17288 at noon and identify the lower-right object before proposing a geometry change.

### 2026-12-05 gpt

- At ARTEMPLE e0, view tile 17288 at noon, the historical lower-right rock
  matches the fresh Classic frame pixel for pixel. It is the stone scenery
  object at tile 21281, ID 472, PID `0x0200005A`, `rock07.frm`, distinct
  from the upper pile. The registered Classic and 3D crops both show it.
- Removing just that MAP object removes the rock in both engines. With
  standard 3D perspective the wider frame shows the same object beyond
  the original right edge in the compared strip. The geometry defect did
  not reproduce.
- [Paired crops, registration, controls and capture receipts](../runs/224-geometry-second-pass/artemple-noon/README.md).
  Windows Release CTest 39/39, exporter 184/184, regression tool 12/12.
