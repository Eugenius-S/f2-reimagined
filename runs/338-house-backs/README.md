# 338. Exterior panels on the far sides of houses

## Source inventory

This is a selection check on the existing RPU cache. It predates the
fresh paired captures. The unit is one placed scene wall row, including
repeated pieces of an FRM and separate cuts of one object. These numbers
do not measure visual correctness or progress toward the 90 percent goal.

The 270 elevations in the 338 inventory contain 104,433 non-hidden wall
rows with positive thickness and a source object. The roof test finds
9,754 street fronts, 10,289 possible street backs and 84,390 other rows.
A roof must cover the room side at both 0.5 and 1.25 squares and leave
the other side open at 1.25. This looks past a one-square eave. A roofless
ruin or a covered alley need not qualify.

Each continuous edge gets its own strip. A parallel street panel must
project onto that edge across an uninterrupted line of roof squares
and overlap the actual rear wall span by at least one pixel. Gaps between
the ends of a run can contain openings. At the centre of each projected
panel, a nearer continuous street wall blocks the farther one. This
test runs before material selection. A solid wall or roof-height siding
still counts when every exposed cut is a window or too narrow to copy.
Low thin rails and counters do not block a farther wall. Offsets up to
half a cell count as one face. An unblocked recess can supply panels
on a stepped facade. A perpendicular street run must share a roof
corner with the target. Both wall spans must reach the corner to
within 1.25 squares. The map has no explicit building
IDs. Fully attached structures with an unbroken roof, one wall kit and
no detectable outside break may still read as one.

The source is the original visible face below the cap, with an unbroken
band of solid columns at least six pixels and half a panel wide. Each kit
lists its ordinary panels because even a painted window, sign or carved
corner can be fully opaque. Kits with dedicated room art separate the
street and lining lists. Only the street list can supply colour. The
target keeps its own cutout, UV direction, joints and geometry.

| Art kit | Same axis | Other axis | No source | Mixed | One kind |
| --- | ---: | ---: | ---: | ---: | ---: |
| NEC | 3201 | 337 | 397 | 3402 | 136 |
| ADB | 1200 | 48 | 52 | 1139 | 109 |
| J (wood and sheet metal) | 1161 | 77 | 11 | 1160 | 78 |
| WARE | 407 | 55 | 0 | 452 | 10 |
| MMB | 104 | 4 | 7 | 104 | 4 |
| V (VA and VB) | 83 | 8 | 2 | 61 | 30 |
| ST | 84 | 0 | 2 | 75 | 9 |
| DV | 54 | 3 | 22 | 54 | 3 |
| ENCLAV | 50 | 0 | 0 | 50 | 0 |
| SHIP | 14 | 0 | 1 | 9 | 5 |
| Total | 6358 | 532 | 494 | 6506 | 384 |

The 6,890 matches span 288 roof components on 68 elevations of 62 maps.
Every source and its destination were checked against the same connected
roof, map, elevation and kit. If only the perpendicular facade qualifies,
its columns are resampled at the target axis scale.

* The 494 rows without a supported source keep the vendor backing, or
  the original face below its cap when no backing exists. This includes
  102 rows that would have matched by connected roof alone. NCR3 roof
  4042 has fences on the street side. Several SFDOCK ruins use room art
  there. GECKJUNK roofs 5329 and 5340 have DV rows opposite J panels.
* The old J override could cross a connected roof. Eleven rows with
  no vendor backing now use their own face. On the cached scenes, the
  comparison with main changed 1,449 and 1,443 opaque pixels on SFSHENG
  e0 roof 4442, JAS1000 rows 11 and 15. MBCLOSE e0 roof 4236, JBS1000
  row 56, changed 1,421. VILL roof 4742 lost a distant street source on
  e1 rows 27/28/29/33 and e2 rows 47/48/49/53. That changed 7,181
  pixels on each floor. All eleven masks matched.
* Another 12 potential lining rows stand above the floor support limit.
  Elevated fragments are excluded as sources too, including nine WARE
  cuts on BROKEN1 and NEWRST.
* The remaining 2,893 candidates fall outside the supported lining list.
  They include 1,060 NEC cuts, 611 CNI/CNX/CORN joints and returns, 343
  other J rows, 131 fences, 120 WARE rows, 40 ADB rows and 588 others.
  They include openings, decorative pieces, the wrong side of a kit,
  cave pieces and unclassified art. They keep their original treatment.

## Order and proportions

The exporter reads panels in projected order along the wall,
retaining repeated instances and intact column widths. It walks the
target spans in the same order. Openings consume no panels and overlaps
share their columns. For a partial repeat it starts on the panel boundary
that best preserves the source shares by FRM, with the first boundary
winning ties. A single kind stays single.

The inventory has 658 matched exterior runs. All 76 single-kind runs use
one kind throughout. Of 582 mixed runs, 575 use multiple kinds. Each of
the seven exceptions has room for only one target cut, 2 to 16 pixels
wide. Across the mixed runs, counting columns before the target mask,
the mean half-sum of absolute differences in FRM shares falls from
7.23 to 5.78 percentage points compared with always starting at the
first panel. 249 mixed runs improve and none get worse. This compares
starting positions in the same ordered strip.

Checked all 77 original runs with source planes more than a square
apart. Eight now have one plane. NCR1 roof 4822 retains two offsets only
0.2032 squares apart. The other 68 keep distinct projections on stepped
fronts. Across all 667 original runs the wall limits removed nine
selections (28 target rows) and reduced nine mixed runs (61 rows) to
one eligible kind. Four runs (41 rows) switched to a perpendicular
facade at the same corner.

The last change counts walls without usable panels. Against f650b320
the cached inventory shows nine affected runs on seven elevations.
Those runs contain 100 placements. Of these, 96 changed visible colour
(101,197 opaque texels) and all 5,654 masks on those elevations matched.
EPAX e0 now leaves three cuts to the fallback. REDWAME e0 uses its
perpendicular front for 15 cuts. VILL accounts for the eight above.
The three remaining maps were checked on fresh exports and in flight.

[Per-facade results](facades.csv) list all 658 runs. The first row is
the zero-based wall index of the first target along the run. The roof
number is the first square of its four-connected component. The source
order lists each art stem and intact width in source pixels. Applied
counts are widths after axis scaling, rotation and partial repeats.
The start offset is in scaled columns. The CSV measures material
selection before masks and corner trimming.

## Fresh RPU comparison

[Panelled buildings](panels.jpg) and [masonry](masonry.jpg) show the
street face at left, the old rear in the centre and the new rear at
right. The first panel row compares f650b320 with the revision. All
other rows compare main with the revision. All nine street crops matched
exactly before scaling.
The full flight frames can include changed buildings in the background.
Trees and props obscure part of the second Gecko street view.

Main 1a802e7a7e57ac15981324220f8937acc4da3057 uses the supplied build
with the same runtime code, embedded revision c94b5ada9. The candidate
is c9b2ff1504775e2ecad654bdd8489b4a1e4ced52, embedded revision c9b2ff15,
exporter 1.24.0. Release executable SHA-256 values follow.

- Main d80483d03bf28aad65bb5e28b045c2e0174941c4015d8b2d1f42e2a2a52a29e4
- Prior f650b320 1741d83542cea2d0e48554cbca818d707541a10212e38c147b6124d9172eadd3
- Candidate 0f939e7302b00c3e77ccb782aab5d20d064972e457b7667a7d803fc2224f3910

All exporters read the same RPU data. Reused seven main scenes and
captures from the previous comparisons. The revised build used
a new empty cache for all seven maps. Checked each scene's exporter
source hash and artifact hashes against its provenance. Rebuilt
the back atlases in memory from each export and checked them against the
written PNGs. Of 6,239 backs, 1,195 qualified and 1,189 changed. All alpha
masks matched. Source sprites, scene JSON apart from cache identity, floor,
tiles, lighting, baked, projection and shadow files matched byte for byte
or, for the scene, by decoded value.

| Map e0 | Backs | Selected | RGB changed | Street crop changes | Rear crop changes |
| --- | ---: | ---: | ---: | ---: | ---: |
| NEWR4 | 840 | 175 | 175 | 0 / 0 | 61620 / 18653 |
| GECKSETL | 538 | 126 | 126 | 0 / 0 | 102755 / 119033 |
| KLADWTWN | 1232 | 289 | 288 | 0 | 76639 |
| NEWRST | 789 | 127 | 127 | 0 | 118526 |
| ABBEY | 719 | 76 | 75 | 0 / 0 | 32397 / 23741 |
| NEWR1 | 1175 | 175 | 174 | separate wings | see full frames |
| NEWR3 | 946 | 227 | 224 | partial view | see full frames |

* NEWR4 roof 4821 joins two buildings. In the first draft the U back at
  V 49.082 took 240 of 371 columns from the second building's NEC030/031.
  The V back at U 22.0182 took 95 of 303 from NEC035. Both counts are
  now zero. Rows 512, 510, 509, 508 and 507 at V 59.082 supply NEC052/053
  (211 and 160 columns). The end wall uses ten panels at U 32.0443 up to
  V 59, producing 112 NEC060, 96 NEC061 and 95 NEC062 columns. It excludes
  rows 612, 619, 669 and 678 beyond that span. Reassembled both strips
  directly from the 5 and 10 original panels and matched their pixels
  against all 17 and 20 rear selections. The map clips most of the end
  wall in flight. The second crop shows only its visible tip.
* GECKSETL roof 4835 has six different JCS sources across 317 columns
  and six JDS sources across 144. The 368-column JA and 224-column JB
  runs both contain all six kinds on their own axis. The JA run begins
  41 columns into its cycle. The original opening stays at its location.
* NEWRST roof 3629 has four WARE kinds along each axis. All four reach
  each back. The 35 U cuts previously showed only four distinct full
  textures including shape and mask. The new result has 13. The V side
  has 16 across 39 cuts, up from 12. A texture count includes crops of
  a panel, so the FRM counts in the CSV are the material check.
* On KLADWTWN roof 5234 five ordinary brick panels supply the U return.
  The previous nearest-piece selection also repeated a dark window
  design across plain wall. The actual window cuts keep their textures.
  An intermediate version stretched the picture after dropping the
  bottom pixel stairs. This displaced the masonry belt beside openings.
  The final version extends the last intact row in place.
* ABBEY roofs 4265 and 5965 have three NEC031 and five NEC060 source
  instances respectively on the illustrated sides. Their rear runs use
  only those respective materials. Existing doors, corners and framing
  are excluded from the material count.
* NEWR1 roof 3116 first pooled several wings. The V edge at 16.013
  now uses only NEC013/014/015. At 38.0547 the same connected roof uses
  only NEC035/036. Two collinear U edges at 51.0977 have different
  sources, NEC011 and NEC008. The NEWR3 wall near 16706 no longer has
  enough evidence across the interrupted roof. Its previous inference
  stays in place. The Reno frames are partial views near map edges.

## Direct checks of the last change

Compared f650b320 with c9b2ff15 on three affected buildings. All
3,653 back masks matched. Visible changes on fresh exports agree
with the inventory. On the other six main comparison maps all back
textures matched f650b320, including both NEWR4 sides.

* KLADWTWN roof 3343 changed 10 cuts (13,852 opaque texels).
  JDS2000 row 136 at U 47.143 has only six intact columns of 16.
  Its wall blocks the four JDS panels at U 52.268. The return at
  U 43.138 takes eight JCS kinds from the side at V 40.0352. The first
  row of panels.jpg shows this wall behind the barrels. The street
  crop had zero changes and the rear crop had 136,230. Two pixels
  at the far left changed outside the street crop.
* KLAMALL roof 2543 changed 44 cuts (45,074 opaque texels). The
  28-cut side at V 26.0898 uses NEC003/008/011. Two short runs
  follow their own perpendicular front. The openings stayed in place.
* VCTYDWTN roof 4761 changed 16 cuts (9,577 opaque texels). At
  U 61.0495 only ADB0991 remains eligible for the 20-cut return.
  The opposite wall at U 71.185 is behind a nearer roof-height
  partition at U 64.0495. The return repeats one plaster panel. The
  street view with two circular windows matched exactly.

These flights used the settings below, with no extra Classic pass.
Each initial game frame matched. Counts cover the entire flight frame,
including nearby returns in the street views.

| Map e0 | Tile | Flight stops | Full-frame changes |
| --- | ---: | --- | --- |
| KLADWTWN | 14686 | 15896/32/10, 14686/128/8, 14686/157/9, 14686/103/10 | 2, 136230, 89135, 81754 |
| KLAMALL | 10301 | 12698/32/11, 10301/212/16, 12721/212/9, 14102/128/10 | 25437, 47157, 46634, 70859 |
| VCTYDWTN | 20522 | 20742/-52/11, 20522/128/11, 20522/162/12 | 0, 52310, 36463 |

## Capture checks against main

Use dev-snapshot.ps1 on each side at elevation 0, 1536 by 960, scale 2,
Still, SkipScriptBlocking, ambient 65536. The initial ViewTile is the
table tile with HeroTile two higher. Each row has an ordinary view, a
separate Classic view and a flight tour. The flight stops below are
tile/turn/distance, solo -1. All fourteen ordinary and Classic pairs are
pixel identical. The counts are differing RGB pixels before compression.

| Map | Tile | Flight stops | Full-frame changes |
| --- | ---: | --- | --- |
| NEWR4 | 19454 | 23454/32/12, 19454/212/12, 21464/-52/11, 21444/128/11, 19846/170/14 | 10206, 80642, 0, 51504, 63357 |
| GECKSETL | 19478 | 22677/32/12, 19478/212/12, 19478/176/13, 20690/-52/10, 21070/128/10 | 7908, 110372, 134879, 10430, 193640 |
| KLADWTWN | 20678 | 24280/32/11, 20678/212/11, 20678/171/12, 22268/126/9 | 5052, 83932, 88175, 136116 |
| NEWRST | 14678 | 23079/32/15, 14678/212/15, 14678/169/17 | 2105, 137215, 107119 |
| ABBEY | 17139 | 20341/32/10, 17139/212/10, 17139/173/11, 24948/-52/8, 25132/128/8 | 0, 48847, 46545, 45, 90562 |
| NEWR1 | 14032 | 14644/-52/9, 14032/128/10, 12636/212/9, 23476/128/11, 24696/-52/11 | 88142, 53698, 21054, 75139, 0 |
| NEWR3 | 16706 | 18334/-52/9, 16706/128/9, 16706/160/10 | 15319, 12062, 35951 |

The [standard KLADWTWN flight tour](changed.jpg) joins the three
tools/tour/tour.py pages. The final run reused the matching main
captures. 37 of 57 views across 19 stops changed. The starting game
frame matched. The three sheets include five zero-turn flight
differences. Four show a narrow side of a distant sheet wall
at the left of the frame. Tile 17699 shows the back of a wall down the
left of the alley. The perspective flight camera can see those faces
even at zero turn.

## Timing and tests

Each paired flight sequence used frame_log=1 with a two-second hold.
The table excludes loading frames and the first second after loading.
The first seven rows compare main with c9b2ff15. The final three
compare f650b320 with c9b2ff15. Maxima include capture stalls. Every
pair has at least one CPU sample above the 30 percent noise threshold.
These runs provide no speed verdict.

| Map | CPU percent | Play frames | Median ms | Maximum ms |
| --- | ---: | ---: | ---: | ---: |
| NEWR4 | 66 / 74 | 334 / 525 | 8.82 / 5.72 | 333.80 / 337.94 |
| GECKSETL | 52 / 35 | 657 / 524 | 5.04 / 6.14 | 402.82 / 421.84 |
| KLADWTWN | 40 / 53 | 398 / 489 | 8.26 / 6.62 | 422.77 / 421.95 |
| NEWRST | 69 / 17 | 510 / 499 | 5.24 / 5.15 | 387.61 / 333.85 |
| NEWR1 | 43 / 54 | 556 / 528 | 5.26 / 5.65 | 314.47 / 302.81 |
| NEWR3 | 45 / 43 | 596 / 559 | 4.70 / 4.82 | 293.42 / 302.81 |
| ABBEY | 74 / 38 | 488 / 549 | 6.65 / 5.80 | 427.48 / 417.55 |
| KLADWTWN 14686 | 52 / 24 | 516 / 498 | 6.73 / 6.38 | 391.32 / 344.47 |
| KLAMALL 10301 | 19 / 39 | 575 / 499 | 5.66 / 6.10 | 305.99 / 384.07 |
| VCTYDWTN 20522 | 62 / 80 | 592 / 511 | 5.07 / 5.06 | 327.32 / 355.97 |

Release built at c9b2ff15. All 222 exporter tests and four version
checks passed. CTest passed all 40 tests on the first run in 92.69
seconds, including the launcher UI test in 2.94 seconds
(`build/house-window-ctest.log`).

The previous f650b320 passed 40/40 CTest checks in
100.41 seconds, including the launcher UI test in 3.22 seconds
(`build/house-revision-ctest.log`).

The game and exporter use 1.24.0 in both the preview and this revision.
Main still uses 1.23.2. Use a fresh cache for this revision if testing
after a preview build since the game checks the version on load.

On earlier builds, CTest passed 40/40 on the first link before the
roof-edge and belt corrections. The first run at 4fc723f0 passed 39/40.
The unchanged launcher_text_ui_tests saw an empty Russian voice list.
Isolated reruns failed the saved Levy selection in Russian and English,
including one at 34 percent CPU. The root cause is unconfirmed.
Main repeated the full suite on the same 4fc723f0 executable. All
40 tests passed, including the launcher UI test (3.07 seconds), in
103.84 seconds. The local log is `build/Main-648-163032-ctest.log`.

Main owns independent review, full paired regression and handover.
This evidence covers only exterior wall backs.
