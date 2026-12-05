---
id: 272
title: Every map loads in 2 seconds and holds an 80 fps 1% low
milestone: M1
status: doing
owner: gpt
suggested: gpt
priority: high
tier: 1
claude-only: no
user-check: no
depends-on: [271]
reviewed: no
---

## Goal

No row of 271's table is over 2000 ms of load or under an 80 fps 1% low.

## Context

- Take the rows from `runs/271-all-map-health-table/README.md`, worst first. Group them by cause before fixing: one cause is one PR.
- Past causes are in the Logs of 155 and 157 (the atlas build, shadow passes, stdout flushes, the test game's own snapshot).
- Renderer speed work never runs alongside a geometry PR that touches the same files.

## Acceptance

- Each PR names its cause, the maps it covers, and the table rows before and after (three runs each, the machine idle).
- 271's table rerun on the final commit has no row over the bar, or each remaining row has its cause pinned in the Log with the measurement that shows it.
- ctest and the pixel regression pass on every PR.

## Out of scope

Lowering quality settings by default to reach the number.

## Log

- 2026-11-13 claude: cut for glm's weekend queue (the owner: more tasks for glm).

- 2026-12-04 GPT Main: Wait for #271. Start with the reproducible moving-camera case in KLADWTWN (20261129-164139-kladwtwn-e0, release 903621f8, HUD 49 FPS). Compare walking and standing separately with matched settings and three clean samples. PR #590 covers the stationary case.

### 2026-12-05 gpt

Done: Captured Windows RP 2.4.34 movement baselines on ten city maps at borderless 3440x1440, 2x, VSync on. Three exact KLADWTWN repeats put edge pan at 48.52-60.40 FPS 1% low and walk with edge scroll at 22.08-22.50. Diagnostic controls point to the shadow receiver and local-light shader workload. Removing synchronous GL queries moved the wait to later GL commands. The tested experiments did not improve the original-quality movement gate reliably.

Next: Continue the exact receiver-light profiling from the archived control trace. Rerun the other city routes three times with any verified candidate and keep the original quality before accepting the 80 FPS target.

Check: [Windows movement evidence and reproduction](../runs/272-city-motion/README.md), draft PR 631. The whole-map load acceptance remains open.

### 2026-12-05 gpt (shadow receiver checkpoint)

Done: Reused each composite shadow verdict across its pixels and skipped
disk comparisons where caster-depth bounds prove the result. Three matched
Windows Klamath repeats improved both motion routes with original settings.

Next: Continue reducing the remaining walking spikes and isolate SFCHINA's
separate CPU delay. The 80 FPS target and wider acceptance remain open.

Check: [Matched receiver samples and profiler results](../runs/272-city-motion/README.md#shadow-receiver-checkpoint).

### 2026-12-05 gpt (current motion fixes)

Done: Removed the classic strip paint under the 3D world and clipped
captured-text copies to the affected records. On `e3f68da2a`, Windows
Release passed 39/39 CTest and 15 Verify checks. Eight controlled main and
candidate views are pixel-identical. The 32-run candidate suite covers ten
cities with 25 matched baseline pairs. The 80 FPS 1% low remains open.

Next: Review the current fixes in draft PR 631. At the owner's stop, the
remaining city repeats and the RGBA copy experiment were left pending.
Klamath still misses the walking target, and the longer BHRNDDST walking
interval needs a repeat. Whole-map load acceptance remains open.

Check: [Matched city results and raw traces](../runs/272-city-motion/README.md#final-windows-city-runs).
