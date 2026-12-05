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
lights and ambient lighting continue to update each frame. Release A/B,
visual parity, session age and all-map coverage are pending at this checkpoint.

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
