---
id: 272
title: Every map loads in 2 seconds and holds an 80 fps 1% low
milestone: M1
status: todo
owner: gpt
suggested: gpt
priority: high
tier: 0
claude-only: no
user-check: no
depends-on: []
reviewed: no
---

## Goal

No row of 271's table is over 2000 ms of load or under an 80 fps 1% low.

## Context

- Owner priority, 2026-12-05: diagnose unstable frame times during movement first. Start from the existing Windows captures now. Task 271 remains the final all-map coverage check and does not block profiling. Find a shared cause and validate on another populated city at unchanged visual settings.
- NEWR2/e0, build 4c1893af, RP 2.4.34: screenshots at 16:11:51 (hero 27707, HUD 9 FPS, 300-frame average 15.4 FPS) and 16:12:11 (hero 19903, average 13.4 FPS, slow percentile 203.99 ms). The owner saw about 2 FPS; that exact sustained rate is unconfirmed. The last 605 non-loading CSV rows (4639-5243) span 38.2 s, average 15.8 FPS, worst 309.385 ms. Across the entire CSV no interval reached 500 ms. The adjacent 3D log windows read 9.8, 8.9, 9.9 FPS with 4198 objects. The 0.4 line spans a change in object count; do not use it as a walking baseline. Neither log records movement events or per-row map names.
- On the same route compare standing, camera-only movement, hero walking with fixed camera, then walking with follow. Compare moving NPCs with a controlled idle crowd. Capture frame-time percentiles and spikes, CPU/GPU timings, live-object update counts and shadow/light/ground invalidations. Reproduce on the same camera and perform a matched comparison on another city before assigning a cause. Target 80 FPS at 1% low in gameplay, including movement; keep loading and screenshot overhead separate.

- Session-age hypothesis (owner, unverified): on one isolated Windows install and warm cache, repeat the same New Reno route in one process (entry, intermediate loops, final return), compare an equal-duration stay on the same map and repeat after restarting the process. Match map, player tile, game time, camera, route, crowd and settings. Log frame times for stationary, pan and walking windows, private bytes and live renderer/cache/resource counts per return. Distinguish retained resources with growing frame cost from bounded cache warm-up, time alone and scene workload.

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

### 2026-12-05 gpt (New Reno session returns and sharp HUD upload)

Did: Measured identical warm NEWR2 visits after zero, two and four additional map circuits, a timed stationary control and a fresh process. The fourth-lap walking low matched the initial value. Reduced full-resolution sharp text clearing and OpenGL uploads to the occupied rows. Tested with three matched walking, follow, pan, standing and NPC runs in each city.

Check: Windows Release, 39/39 CTest, matched city stills, in-game HUD and bark fixtures, and a full-texture readback against the base rasterizer. The stock entrance reference differs equally from the clean base and candidate. [Measurements, exact builds, limitations and raw traces](../runs/272-reno-session/README.md).

Next: Main review and hosted CI. The original sustained severe drop and the all-map 80 FPS walking target remain open.

### 2026-12-05 gpt (frame budget)

Checkpoint: Reproduced walking and follow stalls in the isolated NEWR2 release.
The first candidate reuses the small-light colour field when the native light
spreads and resolved colours are equal. [Trace and current coverage](../runs/272-frame-budget/README.md).

### 2026-12-05 gpt (returned to the queue at the usage limit)

PR #636 merged in c93c83579. In three paired Release runs per city at
3440x1440, median walking 1% low rose from 66.0 to 67.2 FPS in New Reno
and from 67.3 to 68.3 in Klamath. With camera follow it fell from 58.7
to 57.9 and from 43.8 to 43.5 respectively. [Paired runs](../runs/272-frame-budget/README.md).

In a separate Klamath follow trace, 50 of 51 intervals above 12.5 ms
coincided with a local-light input change. The extended run stopped logging
frames after 15 map changes. Session degradation remains unverified.
The owner stopped the work at 5% remaining. The text and ground experiments
remain outside the product. [Checkpoint and traces](https://github.com/Eugenius-S/f2-reimagined/blob/708e46bbbff386a006b1a3b73e467445d9403486/runs/272-session-age/README.md).

Next: Verify the installed RP key binding for the in-game map panel.
Ctrl+D is untested. CE handles Alt+D and F7. Run four successive panel
transitions to different maps in one process, then compare the last route
with a direct start there. Stable 80 FPS across all maps remains open.
