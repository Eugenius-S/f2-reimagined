# 338. Sheet-metal walls and exposed roof steel

## Scope and source scan

The source inventory covers 270 cached elevations from 176 maps. Counts
below are per scene wall row or roof square. They are selection counts,
not an estimate of how many objects look correct.

* In GECKSETL/e0 the 311 JA/JB/JC/JD wall rows have no exterior sprite
  override. The thin sheets are 0.05 units deep, below the ordinary
  solid-wall donor threshold of 0.1. Their backs display the room lining,
  including a pasted picture. The free-camera back atlas now samples the
  ordered strips of JC/JD siding facing the street on that same connected
  roof and axis. Only JA/JB sheet backs with an indoor front and outdoor
  back qualify. Hidden wall rows, openings and room partitions cannot
  supply sections. The target keeps its original alpha.
* Of 3,130 sheet rows, 1,611 are JA/JB linings. The rule selects 1,183
  exterior backs in 35 elevations, including 122 on GECKSETL/e0 and 115
  on GECKJUNK/e0. All eight JA/JB series 2 picture sections on GECKSETL
  qualify. Across the inventory 77 of 109 series 2 rows qualify. The
  remaining 32 lack the required roof on the room side, have roof on
  both sides or have insufficient depth to establish an exterior.
* The TP shingle kit paints wall tops over full diamonds as well as on
  transparent overhangs. The latter can stand on a wall at the inner
  edge of their square. On RNDCAFE/e0 one such building has walls at
  grid lines 42 and 48 on one axis, 44 and 52 on the other. The outer
  footprint had displaced the two low-side runs by a square. Clear
  filler art also broke the opposite run in two.
* Of 1,321 mixed TP squares, 1,314 have clean TP field art on the same
  connected roof (62 roofs across 21 elevations). The flat replacement
  additionally requires a band on the square or its direct neighbour.
  The transparent overhang rule tests the actual wall before placement.
  Native supported strips keep the painted spaces between rods.

## Paired RPU captures

The left side is 1.18.0 (337) and the right side is 1.19.0, code commit
`a709f0eaff025ab72aa1b0617dd4aa4be9de32f1`. Both exporters read the
same isolated RPU installation. Release executable SHA-256 values follow.

| Build | SHA-256 |
| --- | --- |
| Before | `995883aad5773cf92143d62e57fd1227b37c8487dec3c4789ac71e05e2acf18b` |
| After | `39c68d403441887190d932765b06e4f64bb40d467df40cbe8744b6dc874fd63f` |

These are new angles on the examples in the owner's 180247, 180003 and
180008 shots. The original fly camera's complete pose was unavailable.
The 44 pairs use dev-snapshot.ps1 on e0, 1720x900, scale 1, ambient
65536, Still, NoPreview and SkipScriptBlocking. Each row below uses
two tour stops at four turns, in degrees. The first stop also has the
normal game view and Classic. All eight normal and Classic pairs have
zero changed pixels. Counts below use any RGB difference across the
whole frame, before cropping or compression.

| Map | Tile | Distance | -25 | +35 | +145 | +205 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| [RNDCAFE](rebar.jpg) | 18889 | 14 | 112246 | 145166 | 137904 | 100180 |
| RNDCAFE | 19317 | 20 | 127710 | 137606 | 210423 | 143978 |
| [GECKSETL](sheets.jpg) | 21279 | 16 | 755 | 6545 | 140518 | 83998 |
| GECKSETL | 16507 | 16 | 179 | 1 | 90658 | 82131 |
| [GECKJUNK](controls.jpg) | 22463 | 14 | 0 | 66246 | 58859 | 51365 |
| GECKJUNK | 29295 | 16 | 0 | 10375 | 41626 | 28408 |
| [DENBUS1](controls.jpg) | 18069 | 17 | 79769 | 97307 | 113691 | 96336 |
| DENBUS1 | 17711 | 19 | 121911 | 177557 | 75090 | 68067 |

Four closer fly pairs use the first two target buildings. RNDCAFE at
18889 uses pitch 26, distance 12 and lift 1.65. At +175 and +135 the
counts are 142353 and 173463. GECKSETL at 21279 uses pitch 9, distance
13 and lift 1.2. The counts are 164955 and 185474. Trees obscure part
of the +135 wall. The +175 view shows both returns and the corner.
The visible GECKSETL facade at +35 matches pixel for pixel in the crop
x 336..1387, y 300..781. All 6545 changes lie on a background building.

## Geometry and material checks

The roof_edge_check.py results below count ragged flat texels by shape,
then the new band and corner counts. The detector for dark grey colour
alone also reports 1803 texels on DENBUS1 and 1252 on KLADWTWN.

| Map | Flat before | Flat after | Bands | Corners |
| --- | ---: | ---: | ---: | ---: |
| RNDCAFE | 13957 | 0 | 35 | 38 |
| DENBUS1 | 13933 | 0 | 36 | 52 |
| KLADWTWN | 12635 | 387 | 33 | 32 |

These maps have no detected unsupported bands, open corners, overshoot,
lost whole squares, spill or unfilled lanes behind supported roofs.
Maximum face offset is zero on the first two and remains 0.008 square on
KLADWTWN. Its remaining TP076 at square 7259 has no supporting wall on
any of its four edges. The fallback keeps its original art.

The four joined RNDCAFE planes above are at 41.73, 48.04, 43.87 and 52.06.
Their lower belts are opaque. The upper 18 rows retain 52 to 65 percent
painted coverage. Actual sharpness and density still depend on the art.

Across all five e0 pairs, scene data apart from cache identity, source
sprite pages, tiles, lighting, baked objects and shadow files match.
Every changed wall back retains the original cutout mask. GECKSETL
changed 122 of 538 backs, GECKJUNK 115 of 1217, DENBUS1 4 of 874,
KLADWTWN 50 of 1232 and RNDCAFE 0 of 484.

The [KLADWTWN flight tour](changed.jpg) uses the standard 19 stops and
three turns in tools/tour/tour.py, with separate builds and caches.
All 57 pairs changed somewhere in the frame. Visual checks of the tour
sheets include the foreground roof at 24292 and the ruined corners at
22958 and 20736. Distant buildings can change when the subject
is a different wall. The compact sheet joins all three tour pages.

Release built, CTest passed 39/39 and exporter tests passed 200/200.
Main owns the full paired regression, independent review and handover.
This evidence covers the two families only. It does not close task 338.
