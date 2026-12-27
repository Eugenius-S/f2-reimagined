---
id: 276
title: Chain-link fences show what is behind them
milestone: M1
status: blocked
owner: gpt
suggested: gpt
priority: high
tier: 2
claude-only: no
user-check: no
depends-on: []
reviewed: no
---

## Goal

A chain-link fence in 3D is a mesh you see through, not a black wall with specks.

## Context

- The owner's find of 2026-11-08, 191 find 1: the Den's fences (denbus1) stand as solid black walls with bright specks. Crop: `runs/191-furniture-props/den-fence-black.jpg`.
- Fences have their own working algorithm (173's note): find why this art loses its transparency (the alpha of the mesh holes, the draw order, a shadow or see-through pass) before changing the algorithm.

## Acceptance

- Before | after crops on denbus1 and on every other map that uses this fence art (list them by art id), game camera and one turned view, in `runs/276-chain-link-fences-see-through/`.
- The ground and objects behind the fence are visible through the holes; the wire itself keeps its colour.
- ctest and the pixel regression pass; changed spots listed.

## Out of scope

Other fence kinds that already look right.

## Log

- 2026-11-13 claude: cut for glm's weekend queue (the owner: more tasks for glm).
- 2026-11-19 glm: root cause - task 115's anti-sparkle fill (props.fill_holes)
  runs on every wall face and filled the chain-link's mesh holes with the
  edge colours; the wire drew, the holes turned black. Fix: `mesh_face()` -
  a face whose picture is mostly see-through (the fence FRMs are 42-58%
  opaque; solid walls 90%+) keeps its holes and the alpha cut-out shows
  what is behind; solid walls fill exactly as 115 built them. 30 maps use
  the fence arts (list in runs/276-chain-link-fences-see-through/README.md,
  by art id fence01/04/15/18). Evidence: before|after crops, game camera
  and one turned view, denbus1 hex 14532, same camera, only the scene cache
  differs. Tests: test_mesh_face.py 4; scene_export suite 152/152.

- Follow-up: removed the separate displaced mesh ribbons in the turned camera. See the [matched native and fly evidence](../runs/276-chain-link-fences-see-through/README.md#follow-up-keep-the-mesh-upright-in-a-turned-camera). Coverage remains representative and the full map survey is not closed.

- 2026-12-04 GPT Main: Continue coverage in PR #542 against the fixes already on main. Check fence01/04/15/18 across the 30 listed maps, including a turned view. Keep the accepted DENBUS1 pairs.

- 2026-12-05 gpt: Blocked. PR #542 integrates main
  `33e57941e1f710209cd12e8faed96fff1950b348` with the original PR commits
  and the DENBUS1 pairs intact. The [survey record](../runs/276-chain-link-fences-see-through/README.md)
  contains the fixture and executable hashes, cache version and provenance,
  replay commands, coordinates, crops and the list of changed regression
  spots. The stock/RPU survey verified 94/96 combinations
  on the same fence segment with both cameras. Windows Release, CTest
  39/39, exporter 184/184, regression checker 12/12 and the #273 cold
  DENBUS1 3D launch passed. The 154-spot reference gate has 152 red
  spots. At 9 independently repeated red spots the PR and
  current main frames match pixel for pixel. The upright turned fence
  check also passed on DENBUS1, KLAMALL and NCRENT.

  Continue when a valid engine capture is available for SFSHENG e1 at
  the listed fence01 positions and NEWR1 has a fixture with fence01
  inside the authored playable clip, or those placements are explicitly
  removed from acceptance. The pixel gate requires reference-matched
  fixture inputs or a separately accepted reference update.
