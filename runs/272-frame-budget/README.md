# Frame budget during movement

Base: c919ed029290f07f3663f0ef6e4c1c19083debac. Its ce tree equals the timing base
product aed38878944c84f41e3b92523a70f9421d123867 from [the HUD study](../272-reno-session/README.md).
The first fresh NEWR2/e0 background run uses that product's matched movement
probe (SHA-256 in setup.txt). This is a live Windows Release process with NPC
scripts running, 3440x1440, 2x, zoom 0.875, RP 2.4.34, RTX 5070 and NVIDIA 621.47.

[Frame statistics](routes.csv) include the number of late intervals, the number
of separate runs of late frames, and the longest such run. Loading and the
first interval across each input change are excluded. [Raw baseline](initial-reno.zip).
[Collector](summarize.py) reads the previous study's measurement format.
The recorded final hero tile is the last presented frame inside the walking
window. WALK_END in stdout records the subsequently completed target.

The old fine-direct CPU profile measured median 1.28 ms in updateLightsFromGame
during ordinary walking, 1.95 ms within the intervals above 12.5 ms. The
object walk occupied 3.12 and 4.09 ms respectively. These are overlapping or
partial CPU spans, not an additive decomposition of the present interval.
The new candidate reuses the 40,000-cell light field only while its native
spread inputs and resolved per-light RGB inputs still match. Dynamic point
lights and ambient lighting continue to update each frame. Session age and all-map gameplay acceptance remain open.

## CPU and GPU traces

The separate candidate profiling runs tag SDL performance-counter durations
and the existing asynchronous OpenGL timestamp queries with the originating
present interval. [CPU and GPU phase medians](profile.csv) use the same trimmed
windows as the route measurements. CPU scopes nest: in particular text_copy
lies within floating-text drawing and window refresh. The GPU runs concurrently.
Missing unflushed tail rows are excluded. The normal game-loop limiter measured
below 0.001 ms. VSync was requested. GPU timestamps measure rendering rather
than physical display latency.

* NEWR2/e0 stand: text copies took 6.92 ms median. During the subsequent
  ordinary walk the time dropped to 1.98 ms. The simulation span was 0.014 ms
  median in the walk; input, which includes tickers, was 1.19 ms. The GPU took
  5.77 ms including 2.43 ms for the floor.
* NEWR2/e0 follow: 342 ground bakes in 791 intervals and 174 small-field
  rebuilds, versus 171 and 170 in 718 ordinary walking intervals.
* KLADWTWN/e0 follow: 362 bakes and 88 field rebuilds in 785 intervals.
  During the pan the GPU floor median was 4.36 ms and total GPU time 8.43 ms.

For both cities the measured ambient value was exactly 1.0 in every window.
The GPU still ran the local light loop at that value. A separate local
experiment is under evaluation. The profile is diagnostic, not benchmark FPS.
Raw files: [Reno CPU](profile-reno-cpu.zip), [GPU](profile-reno-gpu.zip),
[engine and configuration identifiers](profile-reno-engine.zip);
[Klamath CPU](profile-klamath-cpu.zip), [GPU](profile-klamath-gpu.zip),
[engine](profile-klamath-engine.zip). [Executable hashes](executables.csv).
The two clean Release city framebuffer pairs match exactly at 3440x1440
([RGBA digests](visual.json)). [CTest](ctest.txt) passed 39/39.
The [map inventory](map-inventory.json) from draft PR 516 at
1652f399be3dbc2b15dfef5eb2cf6f273d2e6b39 contains 270 playable map/elevation
pairs in this RP installation, with zero missing named maps. Enumeration is
not a gameplay timing result.

## Three alternating Release pairs on each city route

The table lists median 1% low, median p99 ms, maximum ms across the repeats,
late intervals / measured intervals, and longest consecutive late run.
Each run's individual tail and streak count are in [routes.csv](routes.csv).
The matching vpair ZIP contains the raw present intervals, route events and
process memory. B uses verified-rows-probe, C uses candidate-probe. Separate
processes start from the same copy and use the same nonzero NPC population
and normal scripts. NPC identities and endpoints may vary; consult stdout.
The controlled hero walks end at 16702 in Reno and 19504 in Klamath.

| Map/elevation | Scenario | B | C |
| --- | --- | --- | --- |
| NEWR2/e0 | stand | 33.5, 27.71, 35.02, 567/777, 147 | 30.4, 29.03, 40.03, 505/782, 151 |
| NEWR2/e0 | pan | 40.5, 24.71, 26.34, 79/229, 26 | 38.2, 26.16, 28.30, 75/241, 26 |
| NEWR2/e0 | walk | 66.0, 12.86, 26.56, 40/2104, 3 | 67.2, 13.03, 20.30, 31/2217, 2 |
| NEWR2/e0 | follow | 58.7, 13.96, 21.30, 71/2133, 5 | 57.9, 13.81, 22.00, 38/2391, 1 |
| NEWR2/e0 | npc | 66.9, 12.03, 25.79, 20/2669, 3 | 71.8, 11.71, 25.58, 20/2848, 2 |
| KLADWTWN/e0 | stand | 80.4, 11.04, 17.30, 6/1706, 1 | 84.1, 10.68, 14.28, 4/1723, 1 |
| KLADWTWN/e0 | pan | 81.8, 12.07, 12.55, 1/545, 1 | 81.7, 12.22, 19.79, 7/541, 5 |
| KLADWTWN/e0 | walk | 67.3, 12.98, 23.54, 39/2605, 2 | 68.3, 13.77, 31.73, 50/2617, 4 |
| KLADWTWN/e0 | follow | 43.8, 21.81, 23.95, 145/2337, 1 | 43.5, 22.05, 24.26, 153/2352, 1 |
| KLADWTWN/e0 | npc | 81.4, 11.02, 14.24, 8/2418, 1 | 80.0, 11.45, 44.83, 19/2227, 3 |

Ordinary walking improved slightly at 1% low in both cities. Reno walking had
fewer late frames. Klamath walking had more late frames and a higher maximum.
Neither city's follow low improved across all three repeats. This is a CPU
work reduction, not acceptance of a stable gameplay rate.

One Klamath candidate launch rejected walk registration before the measured
walk. It is excluded. The repeated route reached the same target and camera
endpoint as base. [Rejected attempt](walk-registration.zip).

For reproduction, unpack the [probe and runner files](replay.zip) in build/.
Use a private copy of the game and caches as in the HUD study. Build Release
at the product revision, then use that study's candidate-movement.diff to add
the route and per-present CSV for the paired runs. For the additional profile
build apply stages.diff alone and put frame272.h under ce/src; build the
fallout2-ce game target. Run direct.ps1 with -Profile for each city.
current-profile.py summarizes the timings. age-long.diff is a distinct probe
on the clean product, with a warm prelude and two measured return windows.

The matched clean products also produced identical RGBA images at New Reno
midnight and at the stock entrance (1920x1080). Both entrance captures differ
from the stored golden by 517,359 pixels. The paired comparison passed and
the golden comparison failed on both products. [Digests](visual-extra.json).
