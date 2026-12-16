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
panel, a nearer continuous candidate wall blocks the farther one even at
a window. Offsets up to half a cell count as one face. An unblocked
recess can supply panels on a stepped facade. A perpendicular street
run must share a roof corner with the target. Both wall spans must reach
the corner to within 1.25 squares. The map has no explicit building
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
| NEC | 3232 | 306 | 397 | 3397 | 141 |
| ADB | 1200 | 48 | 52 | 1159 | 89 |
| J (wood and sheet metal) | 1179 | 67 | 3 | 1168 | 78 |
| WARE | 407 | 55 | 0 | 452 | 10 |
| MMB | 104 | 4 | 7 | 104 | 4 |
| V (VA and VB) | 83 | 8 | 2 | 61 | 30 |
| ST | 84 | 0 | 2 | 75 | 9 |
| DV | 57 | 3 | 19 | 54 | 6 |
| ENCLAV | 50 | 0 | 0 | 50 | 0 |
| SHIP | 14 | 0 | 1 | 9 | 5 |
| Total | 6410 | 491 | 483 | 6529 | 372 |

The 6,901 matches span 288 roof components on 68 elevations of 62 maps.
Every source and its destination were checked against the same connected
roof, map, elevation and kit. If only the perpendicular facade qualifies,
its columns are resampled at the target axis scale.

* The 483 rows without a supported source keep the vendor backing, or
  the original face below its cap when no backing exists. This includes
  91 rows that would have matched by connected roof alone. NCR3 roof
  4042 has fences on the street side. Several SFDOCK ruins use room art
  there. GECKJUNK roofs 5329 and 5340 have DV rows opposite J panels.
* The old J override could cross a connected roof. Three rows now use
  their own face since they have no vendor backing. On cached e0 scenes
  compared with main, SFSHENG roof 4442, JAS1000 rows 11
  and 15, changed 1,449 and 1,443 opaque pixels. MBCLOSE roof 4236,
  JBS1000 row 56, changed 1,421. All three masks matched.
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

The inventory has 661 matched exterior runs. All 77 single-kind runs use
one kind throughout. Of 584 mixed runs, 577 use multiple kinds. Each of
the seven exceptions has room for only one target cut, 2 to 16 pixels
wide. Across the mixed runs, counting columns before the target mask,
the mean half-sum of absolute differences in FRM shares falls from
7.20 to 5.76 percentage points compared with always starting at the
first panel. 248 mixed runs improve and none get worse. This compares
starting positions in the same ordered strip.

Checked all 77 original runs with source planes more than a square
apart. Six now have one plane. NCR1 roof 4822 retains two offsets only
0.2032 squares apart. The other 70 keep distinct projections on stepped
fronts. Across all 667 original runs the wall limits removed six selections
(17 target rows) and reduced eight mixed runs (41 rows) to one eligible
kind. No new sources were added.

[Per-facade results](facades.csv) list all 661 runs. The first row is
the zero-based wall index of the first target along the run. The roof
number is the first square of its four-connected component. The source
order lists each art stem and intact width in source pixels. Applied
counts are widths after axis scaling, rotation and partial repeats.
The start offset is in scaled columns. The CSV measures material
selection before masks and corner trimming.

## Fresh RPU comparison

[Panelled buildings](panels.jpg) and [masonry](masonry.jpg) show the
street face at left, the old rear in the centre and the new rear at
right. All eight displayed street crops matched exactly before scaling.
The full flight frames can include changed buildings in the background.
Trees and props obscure part of the second Gecko street view.

Main 1a802e7a7e57ac15981324220f8937acc4da3057 uses the supplied build
with the same runtime code, embedded revision c94b5ada9. The candidate
is f650b3202cd8633818ab6da2c44ccc5f97ed8b44, embedded revision f650b320,
exporter 1.24.0. Release executable SHA-256 values follow.

- Main d80483d03bf28aad65bb5e28b045c2e0174941c4015d8b2d1f42e2a2a52a29e4
- Candidate 1741d83542cea2d0e48554cbca818d707541a10212e38c147b6124d9172eadd3

Both exporters read the same RPU data. Reused six main scenes and
captures and exported NEWR4 on both sides. The revised build used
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

## Capture checks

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
| KLADWTWN | 20678 | 24280/32/11, 20678/212/11, 20678/171/12, 22268/126/9 | 5029, 83932, 88175, 136116 |
| NEWRST | 14678 | 23079/32/15, 14678/212/15, 14678/169/17 | 2105, 137215, 107119 |
| ABBEY | 17139 | 20341/32/10, 17139/212/10, 17139/173/11, 24948/-52/8, 25132/128/8 | 0, 48847, 46545, 45, 90562 |
| NEWR1 | 14032 | 14644/-52/9, 14032/128/10, 12636/212/9, 23476/128/11, 24696/-52/11 | 88142, 53698, 21054, 75139, 0 |
| NEWR3 | 16706 | 18334/-52/9, 16706/128/9, 16706/160/10 | 15319, 12062, 35951 |

The [standard KLADWTWN flight tour](changed.jpg) joins the three
tools/tour/tour.py pages. The final run reused the matching main
captures. 37 of 57 views across 19 stops changed. The starting game
frame matched. Inspected the three sheets and the five zero-turn
flight differences. Four show a narrow side of a distant sheet wall
at the left of the frame. Tile 17699 shows the back of a wall down the
left of the alley. The perspective flight camera can see those faces
even at zero turn.

## Timing and tests

Each paired flight sequence used frame_log=1 with a two-second hold.
The table excludes loading frames and the first second after loading.
The maxima include capture stalls. Every pair has at least one CPU sample
above the 30 percent noise threshold. These runs provide no speed verdict.

| Map | CPU percent | Play frames | Median ms | Maximum ms |
| --- | ---: | ---: | ---: | ---: |
| NEWR4 | 66 / 68 | 334 / 434 | 8.82 / 8.15 | 333.80 / 309.26 |
| GECKSETL | 52 / 96 | 657 / 557 | 5.04 / 6.51 | 402.82 / 449.08 |
| KLADWTWN | 40 / 79 | 398 / 516 | 8.26 / 6.67 | 422.77 / 396.43 |
| NEWRST | 69 / 97 | 510 / 356 | 5.24 / 9.75 | 387.61 / 502.29 |
| NEWR1 | 43 / 40 | 556 / 628 | 5.26 / 4.94 | 314.47 / 257.48 |
| NEWR3 | 45 / 29 | 596 / 683 | 4.70 / 4.35 | 293.42 / 318.53 |
| ABBEY | 74 / 71 | 488 / 397 | 6.65 / 8.56 | 427.48 / 456.99 |

Release built at f650b320. All 222 exporter tests and four version
checks passed. CTest passed 40/40 on the first run at this revision
in 100.41 seconds, including the launcher UI test in 3.22 seconds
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
