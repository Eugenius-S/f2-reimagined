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
project onto that edge across an uninterrupted line of roof squares.
A perpendicular street run must meet the target edge at a common roof
corner. These checks keep an alley or a stepped return from merging
disjoint runs even if a roof connects them elsewhere. The map has no
explicit building IDs. Fully attached structures with an unbroken roof,
one wall kit and no detectable outside break may still read as one.

The source is the original visible face below the cap, with an unbroken
band of solid columns at least six pixels and half a panel wide. Each kit
lists its ordinary panels because even a painted window, sign or carved
corner can be fully opaque. Kits with dedicated room art separate the
street and lining lists. Only the street list can supply colour. The
target keeps its own cutout, UV direction, joints and geometry.

| Art kit | Same axis | Other axis | No source | Mixed | One kind |
| --- | ---: | ---: | ---: | ---: | ---: |
| NEC | 3242 | 306 | 387 | 3421 | 127 |
| ADB | 1200 | 48 | 52 | 1167 | 81 |
| J (wood and sheet metal) | 1179 | 67 | 3 | 1174 | 72 |
| WARE | 407 | 55 | 0 | 452 | 10 |
| MMB | 109 | 4 | 2 | 111 | 2 |
| V (VA and VB) | 85 | 8 | 0 | 63 | 30 |
| ST | 84 | 0 | 2 | 75 | 9 |
| DV | 57 | 3 | 19 | 57 | 3 |
| ENCLAV | 50 | 0 | 0 | 50 | 0 |
| SHIP | 14 | 0 | 1 | 9 | 5 |
| Total | 6427 | 491 | 466 | 6579 | 339 |

The 6,918 matches span 289 roof components on 69 elevations of 63 maps.
Every source and its destination were checked against the same connected
roof, map, elevation and kit. If only the perpendicular facade qualifies,
its columns are resampled at the target axis scale.

* The 466 rows without a supported source keep the previous exporter
  result, including any existing inferred backing. This includes 74 rows
  that would have matched by connected roof alone. NCR3 roof 4042 has
  fences on the street side. Several SFDOCK ruins use room art there.
  GECKJUNK roofs 5329 and 5340 have DV rows opposite J panels.
* Another 12 potential lining rows stand above the floor support limit.
  Elevated fragments are excluded as sources too, including nine WARE
  cuts on BROKEN1 and NEWRST.
* The remaining 2,893 candidates fall outside the supported lining list.
  They include 1,060 NEC cuts, 611 CNI/CNX/CORN joints and returns, 343
  other J rows, 131 fences, 120 WARE rows, 40 ADB rows and 588 others.
  They include openings, decorative pieces, the wrong side of a kit,
  cave pieces and unclassified art. They keep their original treatment.

## Order and proportions

The exporter reads the panels in physical order along each plane,
retaining repeated instances and intact column widths. It walks the
target spans in the same order. Openings consume no panels and overlaps
share their columns. For a partial repeat it starts on the panel boundary
that best preserves the source shares by FRM, with the first boundary
winning ties. A single kind stays single.

The inventory has 667 matched exterior runs. All 72 single-kind runs use
one kind throughout. Of 595 mixed runs, 588 use multiple kinds. Each of
the seven exceptions has room for only one target cut, 2 to 16 pixels
wide. Counting columns before the target mask, the mean half-sum of
absolute differences between source and target FRM shares falls from
7.68 to 6.04 percentage points compared with always starting at the
first panel. 273 mixed runs improve and none get worse. This compares
starting positions in the same ordered strip.


[Per-facade results](facades.csv) list all 667 runs. The first row is
the zero-based wall index of the first target along the run. The roof
number is the first square of its four-connected component. The source
order lists each art stem and intact width in source pixels. Applied
counts are widths after axis scaling, rotation and partial repeats.
The start offset is in scaled columns. The CSV measures material
selection before masks and corner trimming.

## Fresh RPU comparison

[Panelled buildings](panels.jpg) and [masonry](masonry.jpg) show the
street face at left, the old rear in the centre and the new rear at
right. All six displayed street crops matched exactly before scaling.
The full flight frames can include changed buildings in the background.
Trees and props obscure part of the second Gecko street view.

Main 1a802e7a7e57ac15981324220f8937acc4da3057 uses the supplied build
with the same runtime code, embedded revision c94b5ada9. The candidate
is 4fc723f0db7d698389f5991f6e267e287d7f5f2b, embedded revision 4fc723f0,
exporter 1.24.0. Release executable SHA-256 values follow.

- Main d80483d03bf28aad65bb5e28b045c2e0174941c4015d8b2d1f42e2a2a52a29e4
- Candidate 9d5bbdccf72c2e5bc8f0f2d30f82c29e6f69e932c63835d02252eeb529162e27

Both exporters read the same RPU data and wrote separate caches. Rebuilt
the back atlases in memory from each export and checked them against the
written PNGs. Of 5,399 backs, 1,023 qualified and 1,017 changed. All alpha
masks matched. Source sprites, scene JSON apart from cache identity, floor,
tiles, lighting, baked, projection and shadow files matched byte for byte
or, for the scene, by decoded value.

| Map e0 | Backs | Selected | RGB changed | Street crop changes | Rear crop changes |
| --- | ---: | ---: | ---: | ---: | ---: |
| GECKSETL | 538 | 126 | 126 | 0 / 0 | 102755 / 119033 |
| KLADWTWN | 1232 | 289 | 288 | 0 | 76639 |
| NEWRST | 789 | 127 | 127 | 0 | 118527 |
| ABBEY | 719 | 76 | 75 | 0 / 0 | 32397 / 23741 |
| NEWR1 | 1175 | 175 | 174 | separate wings | see full frames |
| NEWR3 | 946 | 230 | 227 | partial view | see full frames |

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
tile/turn/distance, solo -1. All twelve ordinary and Classic pairs are
pixel identical. The counts are differing RGB pixels before compression.

| Map | Tile | Flight stops | Full-frame changes |
| --- | ---: | --- | --- |
| GECKSETL | 19478 | 22677/32/12, 19478/212/12, 19478/176/13, 20690/-52/10, 21070/128/10 | 7908, 110372, 134879, 10430, 193640 |
| KLADWTWN | 20678 | 24280/32/11, 20678/212/11, 20678/171/12, 22268/126/9 | 5029, 83932, 88175, 136116 |
| NEWRST | 14678 | 23079/32/15, 14678/212/15, 14678/169/17 | 2106, 137309, 107318 |
| ABBEY | 17139 | 20341/32/10, 17139/212/10, 17139/173/11, 24948/-52/8, 25132/128/8 | 0, 48847, 46545, 45, 90562 |
| NEWR1 | 14032 | 14644/-52/9, 14032/128/10, 12636/212/9, 23476/128/11, 24696/-52/11 | 88141, 54542, 21056, 75218, 0 |
| NEWR3 | 16706 | 18334/-52/9, 16706/128/9, 16706/160/10 | 15320, 12063, 36018 |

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
The maxima include capture stalls. Every CPU sample exceeds the
30 percent noise threshold. These runs provide no speed verdict.

| Map | CPU percent | Play frames | Median ms | Maximum ms |
| --- | ---: | ---: | ---: | ---: |
| GECKSETL | 52 / 73 | 657 / 637 | 5.04 / 4.75 | 402.82 / 1432.60 |
| KLADWTWN | 40 / 58 | 398 / 325 | 8.26 / 10.35 | 422.77 / 463.93 |
| NEWRST | 69 / 72 | 510 / 529 | 5.24 / 5.44 | 387.61 / 380.76 |
| ABBEY | 74 / 76 | 488 / 406 | 6.65 / 8.63 | 427.48 / 505.55 |
| NEWR1 | 43 / 59 | 556 / 581 | 5.26 / 6.28 | 314.47 / 324.68 |
| NEWR3 | 45 / 65 | 596 / 527 | 4.70 / 5.08 | 293.42 / 331.84 |

Release built and the exporter suite passed 221/221. CTest passed
40/40 on the first link before the roof-edge and belt corrections.
The first run on the final build passed 39/40. The unchanged launcher_text_ui_tests
saw an empty Russian voice list. Isolated reruns failed the saved
Levy selection in Russian and English, including one at 34 percent CPU.
The root cause is unconfirmed. Main repeated the full suite on the
same final executable. All 40 tests passed, including the launcher UI
test (3.07 seconds), in 103.84 seconds. The local log is
`build/Main-648-163032-ctest.log`. Main owns independent review, full
paired regression and handover. This evidence covers only exterior wall
backs.
