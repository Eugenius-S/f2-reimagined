---
id: 338
title: Systematic 3D conversion for 90 percent of objects
milestone: M1
status: todo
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

Second owner priority after movement performance (272): use shared conversion rules to make at least 90% of objects look correct in 3D.

## Context

The owner is supplying screenshots and expected behavior. Initial examples include aligned upper facades (335), fixed sign planes and visible joins (336), and damaged pitched roofs (337). Owner captures of the charging robot on ENCDET/e0 also show an occlusion defect and a reported color mismatch to check against Classic. The examples identify symptoms; they do not establish a single cause. The exterior void is tracked separately in 145.

## Acceptance

- After intake, agree what counts as an object and define the coverage denominator before reporting a percentage. Record how variants, repeated instances and unclassified objects are counted.
- Count placed instances across maps, rank families by frequency and start with the most common. Use shared conversion rules first. When geometry cannot be inferred reliably, define one explicit shape or placement override for the recurring asset and reuse it at every instance.
- Owner examples: give tables real tops and sides, keep tabletop clutter attached, fix fences and doors to their own planes, and seat portholes, corner trim and exposed rebar on the supporting wall. Keep multipart sprites joined until modeled; use the shuttle and Poseidon facade as examples. Compare Poseidon in Classic as its 2D presentation was also reported incorrect. Vary inferred back walls using compatible sections of the same original exterior without repeating unique signage.
- Group repeatable failures by asset family. Compare original assets and matched Classic/3D views, then validate each shared conversion rule on other examples, including a map not used to derive it.
- Report verified coverage, open exceptions and performance impact. Preserve the original view and the movement performance priority.

## Out of scope

One-off placement patches as a substitute for shared conversion rules.

## Log

2026-12-05: Owner assigned priority two. Evidence intake is open. No implementation started.
