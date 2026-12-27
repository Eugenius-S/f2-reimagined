# 272: Sharp text texture transfers during city movement

Changing a short line of text used to clear the entire CPU glyph surface and submit the entire texture to OpenGL. A 3440 by 1440 RGBA layer occupies 19,814,400 bytes. The renderer now marks the rows used by glyphs, shadows, outlines and underlines. It clears the previous CPU rows and uploads the union of the current and previously uploaded rows. A new or resized texture still receives its complete contents. Text layout, glyph rasterization, all scene settings and the render resolution stay the same.

Timing base `ec4f8d1d91be03a4d07cf97c443b29361d7a734d`; product `aed38878944c84f41e3b92523a70f9421d123867`. The branch incorporates main `4d4372d4f90e8797bca4ec387a32ae0dc5568412`; the only intervening changes were task documents. [Executable SHA-256 values](builds.csv) distinguish clean Windows Release builds from instrumented Release builds.

## City routes

Isolated RP 2.4.34, Windows, RTX 5070, NVIDIA 621.47, 3440x1440 borderless, logical 1720x720, VSync requested, 2x, zoom 0.875, default game camera with zero rotation. The FPS counter, sharp text, lights, shadows, sprite sides and glow were on. The new Reno fixture uses the owner's second screenshot tile 19903 and camera center 18310. Klamath uses hero 22705 and center 22298 from [the previous measurements](../272-city-motion/README.md). The historical Klamath timings use different zoom/rotation and are separate controls. The fixture fixes the start of each route to noon; the original screenshot sidecar does not record the hour.

Each executable traversed each city three times. Paired order was base/candidate, candidate/base, base/candidate. Each repeat used a separate process. Both sides used the same scripted input, seeded map entry and separated output directories. Timing used actual engine present intervals. Standard output went directly to a file. Each run acquired the project performance mutex, checked the CPU before launch and refused to start alongside another game. During these timing runs there was no GPU readback or detailed profiling.

Each cell gives the median 1% low FPS, median p99 frame time in ms, worst frame across three repeats in ms, and total frames over 12.5 ms / total measured frames. The 1% low of a single run is the reciprocal of the average slowest ceiling(1%) intervals. The first interval straddling each input change is excluded. Pan stops 80 ms after the last camera movement. [Every repeat, frame count and endpoint](city-routes.csv). [Reno raw traces](newr2-traces.zip). [Klamath raw traces](kladwtwn-traces.zip).

| Map | Mode | Base | Candidate |
| --- | --- | --- | --- |
| NEWR2 | stand | 33.5 / 29.1 / 32.4 / 554/779 | 30.7 / 31.3 / 35.8 / 563/773 |
| NEWR2 | pan | 36.0 / 27.7 / 35.1 / 73/236 | 47.1 / 21.2 / 22.2 / 83/229 |
| NEWR2 | walk | 59.4 / 15.9 / 26.0 / 49/2074 | 65.4 / 13.0 / 51.5 / 53/2123 |
| NEWR2 | follow | 43.9 / 17.5 / 42.4 / 85/2168 | 44.4 / 17.8 / 44.5 / 57/2239 |
| NEWR2 | npc | 51.6 / 15.4 / 39.6 / 52/2646 | 68.0 / 11.5 / 27.5 / 16/2688 |
| KLADWTWN | stand | 70.8 / 13.1 / 15.4 / 24/1685 | 75.6 / 11.7 / 37.1 / 5/1673 |
| KLADWTWN | pan | 69.7 / 14.2 / 15.8 / 12/543 | 71.4 / 13.8 / 17.6 / 7/539 |
| KLADWTWN | walk | 54.9 / 16.7 / 30.9 / 110/2571 | 59.4 / 15.1 / 20.7 / 71/2619 |
| KLADWTWN | follow | 38.8 / 22.7 / 41.0 / 185/2297 | 38.7 / 23.1 / 39.3 / 148/2321 |
| KLADWTWN | npc | 68.0 / 14.0 / 17.4 / 35/2301 | 67.3 / 11.3 / 41.4 / 15/2349 |

During ordinary walking the worst Reno interval grew from 26.0 to 51.5 ms and the late count from 49/2074 to 53/2123, despite the improvement in median 1% low. Klamath improved on all three walking tail measures. The 80 FPS movement requirement remains open. NPC motion here is a commanded nearby critter with the player and camera stationary. Follow combines walking with camera motion. The city FPS tests retained normal ambient scripts.

## Cost of the transfer

In the separate New Reno walking trace, OpenGL received 18.896 MiB per update on base and 0.236 MiB on the candidate. The median CPU duration of the upload call went from 1.444 to 0.029 ms during ordinary walking and from 1.46 to 0.03 ms during follow. [Transfer durations by phase](transfers.csv). [Raw profiles and readbacks](profile-and-readback.zip).

A separate direct-output base profile puts the median light update at about 1.28 ms during the Reno walk. There were 193 ground rebakes during 644 measured walking intervals, versus 318 in 686 following intervals. The shadow map did not redraw in either window. The profiler adds per-object clocks; do not pool those FPS numbers with the unprofiled routes. The raw profile includes the GPU stage timings, resource counters, map names, center and hero at each present.

The initial PowerShell-redirected runs had recurring 32 ms stalls at different logging sites. Direct file handles removed this pattern from the detailed walk. The matched comparison uses direct handles on both sides. Neither observation attributes the owner's original 9 FPS HUD reading to redirection or to glyph uploads.


## Session age

An initial live-crowd tour and a matched stay are included in the raw results. The controlled repeat uses direct stdout, the same RP resource copy, seeded map entry and a preliminary lap on all three maps before the first timed window. It disables background critter scripts and fidgets during the controlled test. The test commands one nearby NPC to walk in its own phase and restores it afterwards. The process, loaded map, player, camera, clock and crowd signature are recorded at each boundary. The table uses the beginning of the standing window for resources and the ensuing walks for FPS.

| Process / visit | Age from warm start (s) | NPCs / signature | Live object cards | GL textures | Private MiB | Walk 1% low | Follow 1% low |
| --- | ---: | --- | ---: | ---: | ---: | ---: | ---: |
| resource-tour / 0 | 3.0 | 105 / 4d4fd277 | 4195 | 603 | 1317.5 | 50.09 | 47.39 |
| resource-tour / 1 | 48.0 | 105 / 4d4fd277 | 4195 | 614 | 1328.0 | 61.3 | 50.22 |
| resource-tour / 2 | 93.0 | 105 / 4d4fd277 | 4195 | 614 | 1353.9 | 50.14 | 50.56 |
| resource-stay / 0 | 3.0 | 105 / 4d4fd277 | 4195 | 603 | 1320.7 | 55.31 | 47.85 |
| resource-stay / 1 | 48.0 | 105 / 4d4fd277 | 4195 | 648 | 1314.6 | 51.05 | 47.53 |
| resource-stay / 2 | 93.0 | 105 / 4d4fd277 | 4195 | 648 | 1295.9 | 60.05 | 45.6 |
| resource-restart / 0 | 3.0 | 105 / 4d4fd277 | 4195 | 603 | 1320.5 | 53.92 | 48.81 |

Each tour leg set traverses NEWR1, KLADWTWN and NEWR2 twice. Visit 1 follows two laps; visit 2 follows four. The stay uses the observed tour deadlines with no additional transitions. Restart is a new process and the same warm prelude. The signature hashes the sorted (prototype ID, tile) pairs of every rendered non-player critter. OpenGL resources are counted at creation/deletion in the renderer; this excludes driver internals. Private bytes and working set come from the Windows process counters at the phase marker.

[Synchronized resource checkpoints](resource-checkpoints.csv). [All five modes, including the initial live-crowd series](session.csv). [Controlled tour](resource-tour-trace.zip), [matched stay](resource-stay-trace.zip), [restart](resource-restart-trace.zip).

The warm tour retained 11 additional textures on the first measured return and none on the second. Live object cards, VBO, VAO, FBO and RBO counts stayed flat. Private bytes continued to vary. Walking at the fourth-lap return matched the initial warm sample within 0.1 FPS at 1% low. A persistent slowdown from these four laps was not reproduced. Longer sessions remain open.

## Quality and checks

Windows Release was built from scratch for each revision. All 39 CTest cases passed on the clean candidate, including the moved and removed glyph test. The initial incremental candidate exposed a stale UI fixture object from missing Ninja header dependencies. Its results are excluded from the city comparison.

Both 3440x1440 fixed city views match byte for byte across builds. Both Russian bark fixtures verified 1,955 visible outline pixels for the first line, 595 for its replacement, and zero remaining records after removal. The 470x160 HUD crop on the active message log is pixel-identical. [Base and candidate crops](hud-log.png). Both English HUD log fixtures verified the final green pixel (75, 213, 31). Live UI screens include animated actors and may have different whole-frame hashes. In a separate matched Reno route, 388 rendered CPU glyph layers matched the original full-clear rasterizer on the exact same glyph inputs. All 388 complete OpenGL texture readbacks matched the CPU pixel buffer. [Capture hashes and active-text state](visual-checks.json).

The stock entrance golden failed on base and candidate. Their current entrance images match each other exactly. The canonical suite stopped at its first failed spot. No references were regenerated. The first entrance differs from the stock reference by 517,359 pixels on each build. Full-suite visual acceptance remains open. Hosted checks are recorded on the pull request. The exporter, regression and shapes Python suites passed (184, 12 and 15 cases). General tool tests passed (60 cases, one skipped).

## Reproduction

1. Use the private RP assets from the previous city-motion harness or copy the same resource set into `build/city-motion/game`. Export `newr2`, `newr1` and `kladwtwn`, elevation 0, with `py -3 tools/scene_export/export.py --game-root build/city-motion/game --cache-root build/scene-cache --map <map> --elevation 0`. The reported NEWR2 cache fingerprint is `893f302e4eb26a558ca1cf9a95d378534d4223153b3e802796af07c2016ba99c`.
2. Extract [the diagnostic sources and runners](measurement-tools.zip) under `build/`. In separate clean checkouts of the base and product commits apply the matching movement diff. Configure and build with `powershell -NoProfile -ExecutionPolicy Bypass -File tools/configure-build.ps1 Release`. Keep a copy of each measured executable as `build/verified-base-probe.exe` and `build/verified-rows-probe.exe` in the run checkout. These patches only drive and observe the test game.
3. Run `build/series.ps1` from the run checkout. It will make distinct run directories and reject a preexisting one. The two separate trace runs log the actual row count and call duration, and the readback run checks the candidate rasterizer against a copy of the base routine and each uploaded GPU texture against the CPU image. `F2R_GLYPH_VERIFY` and `F2R_IDLE_CROWD` are only used for that last run.
4. For the controlled return test build the base with `base-session-resources.diff` alone and copy that executable to `build/resources.exe`. Run `build/age.ps1`; it derives the stationary control deadlines from the actual map tour. `py -3 build/collect.py` summarizes the raw movement windows. Loading, route search and readback runs are outside the FPS comparison.

For the optional Klamath upload traces, start a fresh shell with only F2R_GLYPH_TRACE=1 among the measurement flags. Use build/direct.ps1 with -Map kladwtwn and the corresponding instrumented executable and unique label for each side.

## Session-age diagnostic v2

The [disposable Windows test kit](session-age-v2/README.md) fixes the tour controller's false stop on a late transition and keeps incomplete records separate. It does not change the shipping game or establish a cause for sustained FPS drops.
