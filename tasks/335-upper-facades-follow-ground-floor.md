---
id: 335
title: Upper-storey facades continue the ground-floor walls
milestone: M1
status: doing
owner: gpt
suggested: gpt
priority: normal
tier: 3
claude-only: no
user-check: no
depends-on: []
reviewed: no
---

## Goal

Keep upper facade planes, corners and piers aligned with the lower storey up to the roof.

## Context

Wall batch 189. Shark Club and Salvatore's Bar (NEWR2/e0), Desperado (NEWR1/e0), build 4c1893af. See the owner-marked [Shark Club](../runs/182-new-reno-owner-20261205/shark-club.webp), [bar](../runs/182-new-reno-owner-20261205/salvatores-bar.webp) and [Desperado](../runs/182-new-reno-owner-20261205/desperado.webp).

## Acceptance

Compare all three in the standard view and from both sides. Walls meet at corners and reach the roof without a recess, overlap or gap. Retain the original facade art.

## Out of scope

Performance tuning and other geometry families.

## Log

2026-12-05: Recorded from the owner's New Reno walkthrough. Open.

### 2026-12-16 gpt

Rebuilt the LEVL and SALBR upper facades from the original roof art and the walls beneath. This covers the Desperado, Shark Club and Salvatore's Bar. [Paired views, roof checks, hashes and limits](../runs/335-upper-facades/README.md). Classic and regular 3D pairs matched the control. All 24 flight tour pairs were checked. The unrelated GROF parapet at the General Store is tracked under 338. The Desperado entrance mask and the angled canopy at Shark Club remain under 336.
