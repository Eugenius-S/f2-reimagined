# 272 moving-camera Windows checks

Base `d142a16ca9588177cec52b8124c52a0133cd4307`. Draft PR 631. The first
binary is the Windows Release build from `f2r-gate-main-d142a16c`, SHA-256
`9b99fd646d5f6f81f2f4580f9f0c3624b739e9a585f1ac3c04877e2f9d810ce6`.
The controlled runs add a local measurement patch over the same product
code. Their exact binary SHA-256 is in each run's `run.txt` and snapshot JSON.

## Setup and sample window

- Isolated RP 2.4.34 assets copied from `<private-rp-game>`. The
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
archives contain numeric and text evidence. The raw PNGs remain local. Host-specific paths use portable directory labels. Python can extract the baseline archive with `py -3 -m zipfile -e baselines.zip baseline`.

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

## Remaining frame time

The Windows Release code at `46ace9278c949c9541858957ed1b6f6b425b5e01`
passed 39/39 CTest cases. The clean executable SHA-256 is
`f54445db60e9a8d428a8543f868b00ae3f76c16e16d19784b6e716a05f505c1c`.
Movement timing uses the same product code with the isolated input and
QPC instrumentation applied. The timed executable SHA-256 is
`d2214d37c089cf20b863f07ee3479d9c6633b4c77f56e966523f8119ff00d43f`.

[Per-frame OpenGL timestamps](gpu-cost.jsonl) come from separate profiling
runs. The scene draws after the game's own update and overlay preparation.
Submit-and-swap time can include driver waits for prior GPU work. The table
counts samples above 12.5 ms and lists each maximum in parentheses.

| Walk and edge scroll | GPU | Before draw | CPU submit and swap |
| --- | ---: | ---: | ---: |
| KLADWTWN | 4 (12.580 ms) | 3 (15.009 ms) | 70 (30.805 ms) |
| SFCHINA | 0 (9.587 ms) | 217 (73.833 ms) | 0 (4.100 ms) |
| NEWR1 | 0 (8.766 ms) | 164 (37.934 ms) | 0 (4.858 ms) |
| VCTYCTYD | 0 (6.177 ms) | 10 (17.589 ms) | 0 (3.027 ms) |
| NCR1 | 0 (9.317 ms) | 11 (18.116 ms) | 0 (2.463 ms) |
| DENBUS1 | 0 (8.357 ms) | 0 (11.458 ms) | 7 (18.822 ms) |
| GECKSETL | 0 (8.391 ms) | 0 (11.126 ms) | 6 (19.769 ms) |
| MODMAIN | 0 (7.637 ms) | 4 (14.666 ms) | 0 (3.214 ms) |

Klamath still benefits from reducing work in its receiver shaders and from
tracking where the driver stalls. San Francisco and New Reno benefit first
from reducing the pre-draw cost. The recorded slow spans include game
input and overlay sync, plus object and light preparation on some frames.

The [pacing trials](pacing-samples.jsonl) kept VSync at 1 and counted waits in the full present
interval. In Klamath, waiting for the prior GPU fence at the beginning of
present reduced the worst walking interval from 37.910 to 22.163 ms, while
average FPS dropped from 94.39 to 56.18 and late intervals rose from 75 to
447. Waiting after scene refresh left 264 late intervals and reduced the
pan 1% low from 75.06 to 41.76 FPS. Deferring the overlay refresh alone had
a clean single pan but more late walking intervals (172 versus 75). A
second wall depth pass and spatial light-window bins also failed to
improve both motion routes. The product diff keeps the shadow receiver
reuse and the 3D strip-paint fix.

## Floating text on the moving overlay

[Overlay profiles](overlay-profiles.jsonl) split the contour scan, text,
cursor and window paint on the same routes. SFCHINA spent 94.048 ms in
1,192 contour visits, 984 empty, versus 1,446.540 ms on text and 1,101.909
ms in window paint. NEWR1 spent 90.371 ms in 913 contour visits, versus
750.089 ms on text and 1,615.192 ms in window paint. The contour scan
remained below 0.36 ms per call. Neither route needed an outline index.

The text detail profile separates projection and pixel copying.
Projection took less than 2 ms over an entire walk. The copy and
overwrite paths now skip text records outside the rectangles involved.
The destination lookup builds entries only for ink that a copy can find
in its pre-copy snapshot. Owner witnesses, coverage, palette values and
overlap ordering still use the existing code.

| Profiled route | Text blit before, total / max | Text blit after, total / max | 1% low before / after | Worst interval before / after |
| --- | ---: | ---: | ---: | ---: |
| SFCHINA walk and edge scroll | 1,182.549 / 9.776 ms | 265.781 / 1.569 ms | 22.93 / 41.25 FPS | 50.838 / 30.545 ms |
| NEWR1 walk and edge scroll | 2,450.697 / 13.840 ms | 377.775 / 1.613 ms | 29.96 / 61.76 FPS | 36.329 / 20.407 ms |

These are single on/off profiles in one executable. The after runs
contained more text blit calls, 3,349 versus 3,013 in SFCHINA and 1,796
versus 681 in NEWR1. The maximum full overlay sync fell from 28.172
to 6.733 ms in SFCHINA and 18.243 to 5.020 ms in NEWR1.

Three [unprofiled pairs on the same experimental executable](text-copy-pairs.jsonl)
held their walk destinations and final camera centers. The following
values cover the full movement intervals.

| Route | Work mode | Average FPS | 1% low FPS | Over 12.5 ms | Worst interval |
| --- | --- | ---: | ---: | ---: | ---: |
| SFCHINA | Previous | 68.91-82.67 | 28.07-35.78 | 170-299 | 38.987-49.705 ms |
| SFCHINA | Clipped | 78.20-86.60 | 38.56-43.35 | 183-252 | 27.087-31.074 ms |
| NEWR1 | Previous | 71.34-101.78 | 37.13-60.74 | 65-346 | 17.881-30.103 ms |
| NEWR1 | Clipped | 76.37-93.19 | 44.73-56.91 | 106-354 | 18.737-29.146 ms |

SFCHINA improved its 1% low and worst interval in all three pairs. NEWR1
improved in two pairs and fell back in the first. Its median 1% low rose
from 42.85 to 54.16 FPS. Neither route met the 80 FPS gate.

## Walking with the camera held

The [separate Klamath stationary-camera series](stationary-walk.jsonl)
kept center 22298 while the player walked 22705 to 18907. It is distinct
from the walking-and-edge-scroll row.

| Windows build | Average FPS | 1% low FPS | Over 12.5 ms | Worst interval |
| --- | ---: | ---: | ---: | ---: |
| Base | 97.63-100.02 | 30.63-34.75 | 72-80 | 31.371-34.241 ms |
| Candidate | 104.96-112.85 | 56.11-64.79 | 20-38 | 17.467-22.247 ms |

The first fresh base launch was refused at 30.25% CPU. The first row uses
the earlier matching quiet base run and two fresh quiet repeats.

## Renderer and scroll visual checks

The clean main and candidate executables produced
[eight pixel-identical deterministic pairs](final-visual.jsonl) at
3440x1440/2x. The cases cover a turned low daylight angle, moonlight,
visible cloud shadows, doors open, the unturned New Reno view, a laser
with the dynamic-light fixture, and the fixed 2D and 3D scroll endpoints.
Both runs of the laser fixture reported
`EFFECT_LIGHT_CHECK PASS move/offset/hide/restore/lights-off/native-map`.
The cloud image differs from the cloud-free day image, and the open-door
image differs from the closed-door image.

The separate live scroll probes reached the same SFCHINA endpoints. The
left step in Classic moved 26504 to 26505. The turned 3D pan stopped at
13814 with the same authored clip, hero cell and screen displacement.
The live screenshots changed 4,972 and 572 pixels respectively. Their
fixed endpoint recaptures were identical, while retaining the live probes
as the evidence for movement and the stop.

The three-spot Klamath automated fly tour covered nine views against the
same RP scene cache. One live view differed in
[72 pixels around an NPC hoof](tour-live-changed.jpg). The controlled
rerun at tile 24292 with animations held was pixel-identical at all three
turns. [Fixed tour summary](tour-still-changed.jpg).

## Floating text release and screen checks

The clean Windows Release executable at
`e3f68da2ac9daf998edd4e2a981a6b30a4b55951` has SHA-256
`da771c492501275ed5b3a0c725d41e0f2aee253cb59f1a4c3b05997de1abf6b8`.
CTest passed all 39 cases. [Verify](https://github.com/Eugenius-S/f2-reimagined/actions/runs/47481948121)
passed all 15 checks for this commit. The publish job was skipped.
[All eight deterministic scenes](text-product-scenes.jsonl) were repeated
with this executable and were pixel-identical to the clean main build.

The [live text fixtures](text-product-fixtures.jsonl) use that Release
build and the preceding clean scroll build on KLADWTWN e0, tile 25075,
3440x1440 at 2x. The Russian bark shows 1,955 foreground pixels for the
first line and 595 for its replacement in both builds. Both clear all
visible runs at expiry. The English message log presents font 101 and
preserves the real in-game date and HUD green (`75,213,31`) in both builds.
These live scenes contain unrelated changing runs, so the fixture compares
the requested text, coverage and replacement behavior.

The turned bark confirmed the same visible and replacement pixels and a
camera screen shift of `-28,50` in both logs. The snapshot wrapper refused
both with `Sharp-on bark snapshot lacks a drawn font-101 pass`. An earlier
inventory check also timed out at `engine_key=105` on both executables.
Both screen checks remain incomplete.

## Final Windows city runs

The final candidate ran 32 quiet passes on ten cities, with pan and walk
with edge scroll measured separately. The timed executable uses the
`e3f68da2a` product code and diagnostic input/QPC patch. Its SHA-256 is
`ada0f2ad05a1e6b536959f12c99f701d2e5566f41e5faea75bbebf94d37a2c8c`.
The base snapshots identify their instrumentation worktree commit as
`943c90a30`. Its tracked `ce/` source matches `d142a16ca`.

[Full rows](text-product-routes.jsonl) record configuration, input, cells,
host CPU and timings per run. They include 25 matched pairs, one pair with
a different VCTYCTYD walking camera path, and six candidate runs still
missing a matching baseline. The process ended after the final candidate
pass at the owner's stop. Further paired repeats and the RGBA diagnostic
were left pending. The [pan traces](text-product-pan.zip) and
[walking traces](text-product-recenter.zip) retain the raw samples,
including the nonmatched runs.

Klamath improved average FPS and reduced late walking frames in all three
pairs. Its 1% low remains 28.11-28.95 FPS while walking and edge scrolling.
The two matched San Francisco walking passes reduced the worst interval
from 132.953-137.062 ms to 29.131-32.288 ms, while late frame counts varied.
New Reno's matched walking pair improved 26.51 to 55.99 FPS at the 1% low.
BHRNDDST's one matched walking pair rose from one late frame to three and
its worst interval went from 13.930 to 21.771 ms. A repeat is still needed
to distinguish that change from run-to-run variance. The 80 FPS movement
target remains open.
