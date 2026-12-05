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
- Group repeatable failures by asset family. Compare original assets and matched Classic/3D views, then validate each shared conversion rule on other examples, including a map not used to derive it.
- Report verified coverage, open exceptions and performance impact. Preserve the original view and the movement performance priority.

## Out of scope

One-off placement patches as a substitute for shared conversion rules.

## Log

2026-12-05: Owner assigned priority two. Evidence intake is open. No implementation started.
