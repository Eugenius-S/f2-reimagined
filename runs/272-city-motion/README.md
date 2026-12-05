# 272 moving-camera Windows checks

Base `d142a16ca9588177cec52b8124c52a0133cd4307`. Draft PR 631. The first
binary is the Windows Release build from `f2r-gate-main-d142a16c`, SHA-256
`9b99fd646d5f6f81f2f4580f9f0c3624b739e9a585f1ac3c04877e2f9d810ce6`.
The controlled runs add a local measurement patch over the same product
code. Their exact binary SHA-256 is in each run's `run.txt` and snapshot JSON.

## Setup and sample window

- Isolated RP 2.4.34 assets copied from `E:/Projects/rp-scratch/game`. The
  exporter wrote a private cache for each map, identified by its provenance
  file. Saves and the installed game are outside this harness.
- Windows RTX 5070 with NVIDIA 621.47, 3440x1440 at 144 Hz, SDL borderless
  desktop, render/logical 3440x1440/1720x720, 2x, VSync requested and actual
  both 1, fps limiter 0. Rotate -123.69 degrees with the ordinary game camera,
  zoom 1.024. RP Russian, HUD FPS counter, clean edges, sharp interface text,
  sprite sides, lights, sun shadows, pixel 1.0, density 0.8, swing 40, glow 2.0,
  cloud shadows off. The matched config ships with the numeric logs.
- Pan is the same handler as holding the mouse at the left screen edge. It
  keeps the actor at the initial tile and moves the game center while it can.
  One sample includes the pan up to the final center change and an 80 ms tail
  for camera glide. The probe's longer wait at the stop is outside that window.
- Walk queues a legal route through the same pathfinding and animation used by
  gameplay. `recenter` also applies ordinary edge scroll to follow the actor.
  The CSV and final game log prove whether the center and hero moved. When the
  center did not move, the sample is ordinary walk. A route leaving its start
  map or finishing before its chosen destination is invalid for a city row.
- `frame_log.csv` times the interval between engine presents with QPC. The
  scripted walk's first interval includes the fixture's pre-walk search for a
  legal destination, and is omitted from the analyzed window. The CSV is
  flushed at the completion of the walk. The stdout end marker records the
  final hero and center after the last sampled interval. No frame cap or idle
  standstill is used as a result. Profiling runs are kept separately.
- Each measurement acquired the project's machine-wide performance mutex.
  The harness recorded four CPU counter samples immediately before launch and
  declined to run above 30 percent. No other Fallout process was active.
  NVIDIA FrameView SDK's PresentMon 1.9.12728.0 exited 1 without a trace or a
  diagnostic, so app intervals do not prove compositor displayed intervals.
- `summarize.py` uses total selected frames / total elapsed time, mean of the
  slowest ceiling(1%) for 1% low, reciprocal worst interval for minimum FPS,
  and a count of every measured interval over 12.5 ms.

## Exact Klamath baselines

- Exact KLADWTWN/e0 22298/22705 pan, three repeats: average 81.93-88.09 FPS,
  1% low 48.52-60.40 FPS, 40-48 intervals over 12.5 ms, 16.783-20.716 ms worst.
  All three moved the game camera 34 times to 14837.
- Exact KLADWTWN walk with edge scroll, three repeats: average 75.86-80.05 FPS,
  1% low 22.08-22.50 FPS, 136-188 intervals over 12.5 ms, 47.012-48.604 ms worst.
  All three walked from 22705 to 18907 and moved the center away from 22298.
- Exact KLADWTWN walk without scroll, one repeat: 97.63 FPS average, 34.75 FPS
  1% low, 72 late intervals, 31.371 ms worst. The hero walked the same route
  while the camera stayed on 22298.
- In the matched separate Klamath profile, the GPU spans for walking with
  scroll were around 11.7-13.5 ms per 2-second window. Walls took about
  5.0-5.8 ms and ground 2.8-3.5 ms. Several slow frames spent 32-37 ms inside
  the CPU measurement of OpenGL draw submissions, around 0.05 ms in swap.
  Those submission stalls alone do not identify a specific GL call or driver
  stage. They recur in non-profiled application logs as well.

## Differential controls and discarded experiments

Each control kept the same Windows borderless mode, build, map, elevation,
hero, camera route, angle and zoom. Rows change one setting each. These are
diagnostic runs. The product defaults and original-quality measurements above
still include lights, shadows, glow and VSync.

| Klamath walk + edge scroll | Average FPS | 1% low FPS | Minimum FPS | Over 12.5 ms | Worst ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Original quality, profiled | 79.41 | 21.99 | 21.37 | 118/622 | 46.794 |
| Shadows off | 103.63 | 54.94 | 48.53 | 96/799 | 20.604 |
| Glow off | 80.95 | 21.88 | 20.41 | 153/633 | 48.993 |
| Lights off | 143.91 | 96.18 | 83.19 | 0/1108 | 12.021 |
| VSync off, same borderless mode | 79.17 | 21.41 | 20.63 | 114/617 | 48.468 |

The sun's shadow map stays cached in these windows. With shadow receivers
enabled, GPU wall shading took roughly 5.0-5.8 ms and the GPU frame took
roughly 11.7-13.5 ms. Disabling shadows reduced walls to 1.6-1.9 ms and the
GPU frame to 5.2-6.0 ms. Disabling lights also bypasses receiver shading on
walls and objects and avoids the ground-light bake, so it does not isolate
local lighting from the shadow work.

Splitting the CPU draw span found 31-35 ms spent reading framebuffer and
viewport state in `bindStaticShadows` on cache hits. Passing known framebuffer
state instead moved the wait into the later glow draw commands, with almost
the same tail. Disabling glow alone also left the tail. The observed CPU wait
is a symptom of render queue back-pressure. The comparison points to the
combined shader workload and does not identify a single sufficient fix.

The trial that skipped redundant 2D strip painting in 3D held the same route
and edge but produced 39.63-57.66 FPS 1% lows during pan and 22.02-22.34 while
walking with scroll. A full-ambient fragment shortcut and a caster-id shortcut
for entirely self-owned blocks likewise failed to improve the matched
end-to-end result. The product diff contains none of these experiments.

## Initial city matrix

All rows are map elevation 0. Each cell lists average and 1% low FPS, count
over 12.5 ms, and worst frame in ms. The Klamath rows here use their first
repeat. [`samples.jsonl`](samples.jsonl) adds the minimum FPS and frame
counts for each run.

| Map | Pan FPS, late, worst ms | Walk FPS, late, worst ms | Walking camera |
| --- | --- | --- | --- |
| KLADWTWN | 84.92 / 60.07, 41, 16.783 | 78.18 / 22.39, 136, 47.012 | Edge scroll follows the hero |
| NEWR1 | 81.65 / 44.55, 58, 25.294 | 113.79 / 60.98, 31, 21.318 | Center held |
| VCTYCTYD | 108.44 / 69.92, 6, 14.659 | 121.46 / 86.35, 1, 12.562 | Center held |
| NCR1 | 95.02 / 65.96, 22, 16.350 | 94.29 / 38.57, 45, 33.454 | Edge scroll, walk from interior tile 20898 |
| SFCHINA | 83.77 / 14.60, 41, 117.471 | 67.66 / 14.53, 237, 132.953 | Edge scroll follows the hero |
| DENBUS1 | 127.93 / 87.16, 0, 11.636 | 122.04 / 34.25, 68, 29.776 | Edge scroll, walk from interior tile 17292 |
| BHRNDDST | 143.98 / 105.78, 0, 10.476 | 144.22 / 109.22, 1, 13.930 | Edge scroll follows the hero |
| REDDOWN | 91.46 / 64.27, 13, 15.559 | 91.42 / 48.27, 179, 36.982 | Edge scroll follows the hero |
| GECKSETL | 120.47 / 89.87, 0, 11.211 | 125.62 / 34.57, 48, 31.610 | Edge scroll follows the hero |
| MODMAIN | 99.09 / 69.00, 15, 14.617 | 100.67 / 73.16, 26, 15.009 | Edge scroll follows the hero |

The first NCR walk crossed into NCRENT and was excluded. The first Den route
from 13292 stopped reporting progress at 10492 and was stopped by the test
watchdog. The replacement walks stayed on the requested maps and reached
their path targets.

[`baselines.zip`](baselines.zip) contains the application frame logs, run
metadata, game step logs and cache provenance. [`controls.zip`](controls.zip)
contains the one-setting controls and the detailed baseline profiler trace.
[`experiments.zip`](experiments.zip) contains the discarded comparisons. The
archives contain numeric and text evidence. The raw PNGs remain local.

## Reproduce on Windows

1. Use a fresh worktree at the base above. Extract `shadow-diagnostic.patch`
   from `controls.zip` and apply it in that worktree. This patch adds
   measurements and a background input fixture.
2. Put a private RP 2.4.34 asset copy in `build/city-motion/game`. Copy its
   original archive order and language assets. Export the target maps into
   `build/scene-cache` using that private game root. Cache fingerprints are
   included with the measurements.
3. Build with `tools/configure-build.ps1 Release`. Put the resulting exe at
   `build/city-motion/baseline/fallout2-ce-measured.exe`.
4. Copy `fallout2.cfg.template` to `build/city-motion/baseline/fallout2.cfg`.
   Copy `run.ps1`, `city-baselines.ps1` and `summarize.py` to
   `build/city-motion`. Run the commands below. The script prints each raw
   folder. Use unique labels or repeat numbers to retain earlier runs.

```powershell
py -3 tools/scene_export/export.py --game-root build/city-motion/game --cache-root build/scene-cache --map kladwtwn --elevation 0
& build/city-motion/run.ps1 -Mode pan
& build/city-motion/run.ps1 -Mode recenter
& build/city-motion/run.ps1 -Mode walk
& build/city-motion/run.ps1 -Mode recenter -Label control -Profile
& build/city-motion/run.ps1 -Mode recenter -Label control-shadows -Profile -Disable shadows
& build/city-motion/city-baselines.ps1 -City newr1,vctyctyd
```

The current gate remains open at the original quality. The single runs for
other city routes establish initial results. They require matched repeats
before accepting a subsequent renderer change.

## Other checks

Windows Release builds completed for the baseline and experimental binaries.
The scroll experiment's full CTest was 38/39. The launcher UI case briefly
failed to save the `levy` choice, then hit WinError 32 while cleaning its
temporary lock. The isolated repeat passed both on pristine base and in this
worktree. Those checks do not certify the movement FPS target.

## Shadow receiver checkpoint

The first candidate keeps the 25-tap filter, lighting settings and scroll
bounds. It uses the nearest and farthest caster depths to skip provably
irrelevant comparisons, shares the ground walk's center lookup, and computes
each composite object's binary shadow verdict once per frame.

Three KLADWTWN repeats at the same RP camera, starting actor and destination
measured the combined change. All candidate pan samples reached 14837 in 34
steps, and all walks finished at 18907. Recorded pre-run CPU use was
11.75-18.75%. The matched measurement patch and executable hash apply to
the values in [receiver-samples.jsonl](receiver-samples.jsonl).

| Route | Build | Average FPS | 1% low FPS | Over 12.5 ms | Worst interval |
| --- | --- | ---: | ---: | ---: | ---: |
| Pan | Base | 81.93-88.09 | 48.52-60.40 | 40-48 | 16.783-20.716 ms |
| Pan | Receiver candidate | 101.24-106.05 | 62.99-79.09 | 2-20 | 12.645-16.143 ms |
| Walk and edge scroll | Base | 75.86-80.05 | 22.08-22.50 | 136-188 | 47.012-48.604 ms |
| Walk and edge scroll | Receiver candidate | 89.65-96.50 | 28.84-29.89 | 70-116 | 35.213-35.928 ms |

The separate range-only pilot improved the walking tail to 35.802 ms but
its pan reached 27.020 ms. The combined candidate still has late frames on
every measured route and does not reach the 80 FPS gate.

[Eight matched 3440x1440 frames](receiver-visual.jsonl) have zero RGB
changes. They cover ordinary and turned cameras, two pan endpoints,
daylight, moonlight, and a distinct open-door scene. The cloud invocation
yielded the same image as the ordinary daylight fixture, so it does not
prove a visible cloud case. The before and after executable and RGB hashes
are in the paired records.

## SFCHINA scroll stalls

An additional baseline SFCHINA profile reproduced a 141.900 ms play
interval with 129.54 ms between script handling and the end of loop
dispatch. Instrumenting that span found 133.06 and 125.51 ms in the
classic strip paint during 147.46 and 139.85 ms frames. The existing
overlay painter already cleared and redrew those strips for the 3D view.
After the normal scroll step resolves, the 3D path now redraws the
overlay once without rendering classic terrain. The same bounds, EDG
edge result and classic blit path still select and paint their steps.

Matched [diagnostic samples](sf-scroll-samples.jsonl) toggle this change
in one executable. Both pans reached 13814 in 54 steps, and both walks
reached 22504 with the center at 22904.

| SFCHINA route | Path | Average FPS | 1% low FPS | Over 12.5 ms | Worst interval |
| --- | --- | ---: | ---: | ---: | ---: |
| Pan | Classic strips under 3D | 87.07 | 14.89 | 31 | 118.011 ms |
| Pan | 3D overlay | 85.57 | 61.45 | 36 | 16.624 ms |
| Walk and edge scroll | Classic strips under 3D | 70.11 | 14.49 | 236 | 134.532 ms |
| Walk and edge scroll | 3D overlay | 66.83 | 25.67 | 262 | 42.402 ms |

Removing the strip paint eliminated the measured hundred-millisecond
scroll stalls. These two profiles each have one sample per route.
Average FPS and late frame counts do not show a general speedup from this
specific fix. Walking still misses the 80 FPS target.
