---
id: 337
title: Damaged pitched roofs retain their silhouette and openings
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

Determine how to represent the damaged pitched roof family in 3D.

## Context

Roof batch 190. The [reference opposite Desperado](../runs/182-new-reno-owner-20261205/pitched-roof.webp) shows a ridge, sloped surfaces and exposed rafters. Compare with the original assets before selecting the geometry.

## Acceptance

Prototype two slopes meeting at the ridge with the original material and openings. Compare the eaves, ridge and holes from the street and a side view on this roof and another of the same family. Keep flat roofs and the classic view intact.

## Out of scope

Performance tuning and other geometry families.

## Log

2026-12-05: Recorded from the owner's New Reno walkthrough. Open.

### 2026-12-16 gpt

Done: Both CHUR slopes meet at the ridge. The original roof art retains three openings in NEWR1 and one in DENBUS2. The tower in Den has four sides and a cap. [Street, side, rear and interior views](../runs/337-roof-profiles/README.md).
Check: Independent review accepted 8b52b5a4. CTest passed 39/39, the exporter passed 198 tests and the regression tools passed 12. All 154 regular views matched the #640 control pixel for pixel. All three targeted Classic pairs matched. Inside the buildings the roof hides over the hero. Three interior captures have 6 to 30 isolated pixel differences outside the rooms.
Next: Keep the mixed gable and upper annex in ABBEY open under 338. That component stays unchanged.
