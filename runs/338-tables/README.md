# 338. Tables in flight

## Census scope

Reviewed all 109 FRM names in the recurring tables census, including
existing boxes, drums, cut panels, cards and parts of grouped objects.
They account for 1,656 map records. Each strip or depth fragment counts
as one record. Several records can describe a single table.

The 42 profiles in table_models.py cover 61 source names (1,212 candidate
records). These are eligibility counts, before checking actual scenes.
The set includes both wooden round tables, iron and wood long tables,
square and metal tables, single and double pedestal desks, the workbench,
the two-part counter, billiard tables, roulette and craps. Six profiles
reassemble either two or five slices. Four desk orientations have optional
separate depth fragments. All matches use the original frame dimensions.
Only a complete set at the original painted offsets can replace a sliced
table. A loose fragment stays as it was. Lifted objects and animated or
rotating art are excluded. Loose items retain their original lift. The fit
rejects conflicting heights or a difference greater than four pixels.

| Excluded source names | Records | Reason |
| --- | ---: | --- |
| bar001 to bar020 | 221 | Modular wall runs with corners and end caps |
| bar01 | 21 | Distillery with pipes and vats |
| table3 to table7 | 97 | Overturned or broken tables and detached pieces |
| medtbl01 to 04, 06 to 08, 10 | 60 | Operating equipment or loaded shelves |
| brotbl01 to 06, wartable, wartabl2 | 26 | Sliced consoles with separate displays |
| encl47, encl48 | 6 | Desks with projecting lamps and separate trim |
| ccpodium, bspodium, altar2, coffin06 | 13 | Podiums, altar and ceremonial furniture |

## Placement checks

[Placement inventory](placements.csv) covers all 270 map and elevation
checks from the census. The fit selected 1,209 source records on 82 maps
and 119 map elevations. There are 1,002 mesh owners and 207 joined
fragments. Of the owners, 121 support existing lifted items. The
occupied_px column records the existing support heights in pixels.
The inventory ran at 7fb9b34fa. The only later code change moved two
texture samples in faces(), outside placement selection.

Three eligible records keep the original rendering. NCR3 e0 tile 19888
has an isolated ltable4. In SFSHENG e0 the original exporter groups
ltable5 and ltable6 at 20086 and 20486 with box03 at 19885. Replacing
only part of that group would risk losing or duplicating the crate.

## Metal revision and cache update

Commit bf4d97b23c59d73691af924f6ac7df2648e02fc0 changes both exporter
version constants to 1.24.1. The new Release executable has SHA-256
01b2ed28c0809920b505a23f2fc5c1eaa2f6604b7539b12e1c5841bd59f77f95.
Its embedded CE stamp still reads c804c547a. Use the hash to identify
this build. CTest passed 40/40, test_export.py passed 205/205 and the
version sync tests passed 4/4.

An isolated copy of the DEPOLVA e0 cache from 1820c32fb (1.24.0)
failed the new exporter's --check as expected. Running --maps depolva
rebuilt e0, changed walls.bin and created e1 and e2. The next check
passed. A second export reported all three elevations current. All 36
file hashes and modification times stayed unchanged. The original copy
also stayed intact. This verified the exporter CLI. Automatic launcher
recovery was not exercised. Fresh exports covered 13 scenes on 11 maps.

[Metal comparisons](metal.jpg) show 1820c32fb on the left and bf4d97b23
on the right. The upright takes dark metal from inside the tabletop.
The bright foot stays separate. The original tblmetl4 has a solid
bottom plate. The earlier V supports came from the old flight model.
All four source patches excluded the painted shadow. Average RGB
intensity on the upright was 42 to 52 versus 67 to 113 on the foot.

| e0 map | Tile | Art | Changed pixels at 48 / 138 degrees |
| --- | ---: | --- | ---: |
| DEPOLVA | 25886 | tblmetl4 | 7113 / 15303 |
| NCR1 | 27054 | tblmetl2 | 29384 / 17762 |
| NEWR1 | 23688 | tblrust4 | 7160 / 15192 |

Matched engine captures used radius 0, distance 4, plus a wide 40 degree
view for each location. All three normal frames matched pixel for pixel.
The fourth type, tblrust2, had a source check only. At the requested stop,
the broader tour, Classic checks and frame samples below remained evidence
for the earlier build only.

## Earlier builds and exports

| Check | Main | Revised |
| --- | --- | --- |
| Exporter commit | 248768e772ae95aae1ae1ebb825aa5eaf5f0e5ea | 1820c32fb839da4867f467a6e8b402161309f1f4 |
| Release executable stamp | c9b2ff15 | c804c547a |
| Executable SHA-256 | 0f939e7302b00c3e77ccb782aab5d20d064972e457b7667a7d803fc2224f3910 | 623cc2e697d4162af169e266051e3aa62ed295b9e92f5937573b73003e7d9ebb |

Release built and CTest passed 40/40 at c804c547a. All subsequent
code edits were in the Python exporter. Its final suite passed 226/226.
The main exporter came from the published tree. Both exporters used
the same read-only RPU data with separate caches.

Fresh e0 exports covered the eight maps below plus ABBEY, KLAMALL and
KLADWTWN. Checked artifact and adapter hashes, resource reads, owners,
local light flags, triangle counts and floor contact for 204 tables
(14,488 flight triangles). Each owner had exactly the expected geometry.
All 116 lift rows matched main. The floor, projection, tiles, light,
shadow and roof fringe artifacts matched where present.

## Game captures

[Desks and work surfaces](desks.jpg) and [tables and games](games.jpg)
show matching crops. [Paired views](pairs.csv) list every view and the
number of pixels with any RGB difference. Compared the same map,
elevation, camera, hero and output size in the game metadata.

- BROKEN1, RNDCAFE and SFELRONB cover the reported locations. Used
  turns 0, 48, 138 and 180 degrees at radius 0 and distance 4.
- DEPOLVA and NCR1 show other placements of the furniture at 48 and
  138 degrees with the same radius and distance.
- REDMENT, NEWR1 and DENBUS1 use 48 and 138 degrees at radius 4 and
  distance 6 to show joined pieces and their neighbors. Single-tile
  filtering may show just one piece of a baseline assembly.
- Every map also has a wide turn at 40 degrees, radius -1 and distance
  6. The target can be hidden at this distance.

Used tools/dev-snapshot.ps1 in still mode at 1536x960, scale 2, e0,
ambient 65536, SkipScriptBlocking, first listed tile for ViewTile and
that tile plus two for HeroTile. Ran the engine tour with the listed
stops. Classic used a separate launch on the first three maps.
Of 91 pairs, all eight normal views and all three Classic views matched
pixel for pixel. Of 80 flight pairs, 75 changed and five wide shots
matched. After the final texture sample fix, recaptured DEPOLVA, NCR1,
NEWR1 and the separate KLADWTWN tour. The other five paired maps used
7fb9b34fa captures after verifying identical final exported payloads
apart from scene cache metadata.

The new views show open desk fronts, divided legs, a single standing
bottle on BROKEN1, a console on DEPOLVA 24113 and joined game tables.
The first review found a defect. At DEPOLVA 25886 the new tblmetl4 base
looks like a flat gray panel at 138 degrees. The source has a solid
bottom plate. The previous flight rendering has open V supports.
See the metal revision above for the correction. No interaction or scripted sequence
was played. This change only affects export and leaves game code intact.

## KLADWTWN tour

Ran tools/tour/tour.py on KLADWTWN e0 with 19 stops and three turns
per stop. Reused the matching main capture and reran the revised cache.
The starting frame matched. [Changed spots](changed.jpg) covers eight
stops and ten turns that reached the tour threshold. The spool at tile
22958, turn -45, accounts for 9,030 pixels at channel difference 8 or
more. The smaller changes follow views into buildings through existing
roof gaps. A temporary table-only tint intersected the changed pixels
at all ten turns. It was used only to identify their source. Repacking
tables separately also preserved the three sampled roof views.

## Frame samples

Used frame_log=1 with a five-second hold, flight turn 48 and distance 6.
Excluded loading and the following second. Each cell gives main / revised.

| Map and tile | Frames | Median ms | Mean ms | Max ms |
| --- | ---: | ---: | ---: | ---: |
| BROKEN1 20120 | 707 / 716 | 7.28 / 7.29 | 7.61 / 7.60 | 13.16 / 28.86 |
| BROKEN1 repeat | 614 / 595 | 8.10 / 7.94 | 8.22 / 8.11 | 16.25 / 15.22 |
| RNDCAFE 24330 | 1490 / 1461 | 3.35 / 3.39 | 3.49 / 3.52 | 10.55 / 7.03 |

System load varied. CPU reached 36% after the first BROKEN1 baseline
and 31% after its repeat. Treat these as short samples. Independent
review, full regression and visual acceptance remain separate.
