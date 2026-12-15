# 337 and 338. Roof profiles in flight

The left side of each pair shows 1.17.0. The right side shows 1.18.0.
The normal camera keeps the original projected tiles. Only a flying or
turned 3D camera builds the profiles. No map names or square numbers
select them.

## Street, side and rear

- [New Reno opposite Desperado](newr1.jpg). The CHUR finial and front arch
  locate a six-square span over four walls. The pitches meet 71 art pixels
  above the wall top. The original material is sampled across the assembled
  tiles, including the exposed rafters and three openings.
- [Den](denbus2.jpg). The shorter span has one opening and a steeple.
  A repeated bay continues under its original projection. Two visible
  louvred panels and the roof triangles supply the four sides of the tower.
  The far faces repeat the opposing faces. The small dormers and rafters
  remain painted on the pitched surfaces.
- [General Store](broken1.jpg). The tall star panel folds down to the low
  side above the pipe panels. The return uses the plain end of the front
  strip. The inside brick and coping use the high wall, excluding the
  painted corner. [Navarro and Raiders](parapets.jpg) have the same GROF
  motifs and support layout. The flat GROF variant stays flat.
- [Adobe](adobe.jpg). Two supported ADB islands meet wood and concrete.
  The flat materials use the same outer corners and their own source art.
  The seven-square wall cap follows the body width with a 0.045-square
  lip. Its end follows the opaque wall top, ignoring thin trim and the
  projecting foot. Each end square carries three faces.
- [Inside](interiors.jpg). Placing the hero inside hides the complete
  assembly, including the steeple, without changing the visibility grid.
  Lighting and the flat shadow proxy are unchanged.

## Matched RPU captures

Each of the first three rows uses dev-snapshot.ps1, e0, 1720x900 at scale
1, ambient 65536, Still, NoPreview and SkipScriptBlocking. The three fly
angles are -25, +35 and +155 degrees at pitches 21, 21 and 24. For the
interior the hero is on the view tile with turn -25 and pitch 38.
The numbers count full-frame RGB differences before resizing.

| Map | View tile | Distance, lift | Side | Street | Rear | Interior | Normal | Classic |
| --- | ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| NEWR1 | 16925 | 19, 1.65 | 108077 | 162980 | 129058 | 30 | 0 | 0 |
| DENBUS2 | 22535 | 17, 1.5 | 100463 | 101509 | 108071 | 10 | 0 | 0 |
| BROKEN1 | 12515 | 17, 1.25 | 176036 | 197179 | 162271 | 6 | 0 | 0 |

The interior differences are isolated pixels in the surrounding scene.
All the NEWR1 differences are in the first 230 rows and all the DENBUS2
differences in the first 126 rows. BROKEN1 has five at the top and one
by the bottom edge. These frames are not exact matches.

The additional stops use the same settings in a snapshot tour with three
turns, pitch 23 and lift 1.4. RAIDERS1 uses e1. The other stops use e0.

| Map | View tile | Distance | -25 | +35 | +155 | Normal |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| NAVARRO | 24087 | 15 | 180827 | 197195 | 174697 | 0 |
| RAIDERS1 | 14103 | 17 | 180388 | 170092 | 163176 | 0 |
| NCR1 | 4529 | 10 | 18498 | 36418 | 37178 | 0 |
| NCR3 | 18095 | 21 | 198021 | 189361 | 156971 | 0 |
| VCTYCOCL | 22879 | 18 | 149776 | 179787 | 128195 | 0 |
| ABBEY | 14485 | 22 | 0 | 0 | 0 | 0 |
| KLADWTWN | 20100 | 16 | 0 | 0 | 0 | 0 |
| SFCHINA | 20100 | 16 | 0 | 0 | 0 | 0 |

[Unchanged controls](controls.jpg) include the mixed CHUR and LEVL church
in ABBEY. There the projected gable sits two extra storeys above the
ground walls. Its front and side share art with the upper annex. Treating
that island as a single gable would remove the annex or duplicate parts
of the facade. This case stays on its original path.

## Export and geometry checks

[Binary, scene and floor hashes](provenance.json) cover both sides of 21
elevations. The control is the supplied #640 binary with embedded revision
acfd44e5d. The candidate was incrementally compiled and linked from the
renderer changes in 3a8269f1b. The executable retained the earlier
94818c329 build label. Its SHA-256 starts with 995883aa. The earlier
candidate beginning 22233591 is excluded from these comparisons.

The final exporter check passed all 11 maps. Outside scene metadata, only
floor.bin and roof_fringe.png differed, on eight elevations. The patch
word retains its size. Values 4 through 9 select the six CHUR columns,
10 the parapet, 11 the narrow cap and 12 the adjoining flat material.
On GROF the 136 strip rows store the exterior, coping and interior.
The CHUR front uses 72 rows for the gable and, with a steeple, 192 more
for the tower. Exporter and runtime expect 1.18.0.

| Map | Profile squares | Runs | Flat neighbour squares | Consumed projection | Lost-square flags from projection |
| --- | ---: | ---: | ---: | ---: | ---: |
| NEWR1 | 84 | 4 | 0 | 67 | 16 |
| DENBUS2 | 48 | 4 | 0 | 49 | 10 |
| BROKEN1 | 72 | 4 | 0 | 54 | 18 |
| NAVARRO | 48 | 4 | 24 | 41 | 16 |
| RAIDERS1 | 63 | 4 | 6 | 49 | 19 |
| NCR1 | 7 | 4 | 0 | 0 | 0 |
| NCR3 | 144 | 4 | 52 | 0 | 0 |
| VCTYCOCL | 81 | 10 | 30 | 0 | 0 |

All 260 consumed squares in these five components were reachable from
the map perimeter by four-neighbour flood outside the new fields. The
detached CHUR018 finial fragment in New Reno also leaves no flat copy.
The source projection includes the areas now on upright and inclined
surfaces. The flat coverage diagnostic counts their removal. In Navarro,
two exposed PLK squares also go through the existing edge cleanup.

The edge check on these eight maps reported 105 lost-square flags before
and 188 after. The increase of 83 is the 79 flags in the last column above
plus the four roof openings. On NEWR1 squares 4063, 4463 and 4663 and
DENBUS2 square 5669, measured coverage changed from 0.988 to 0.869.
The transparent regions of the assembled pitches contain 4320 and 1438
texels respectively. No clear texels touched the ridge, eaves, gable
joins or sides. All new profiles had complete edges and paired corners.
All 82 material contact cells, all seven narrow cap cells and all three
parapet fields and strips were opaque.

The first prototype smeared a painted window onto the eave and flattened
the Den tower on the pitch. In a second pass the pitch ended above the
lights and the tower was missing. The final mesh restores both visible
tower faces with a pyramidal top. The first parapet repeated an angled
brick corner and stretched the last star-panel pixels across the return.
The final side view shows a plain return. The narrow cap now ends at
61.3326 on the rounded side, following the opaque top instead of the
projecting foot at 61.0234. Its width follows the slab at 11.823 to 12.223
plus the lip on both sides.

## Standard tour and timing

[Standard tour](changed.jpg), generated by
`py -3 tools/tour/tour.py --before build/base --maps newr1,denbus2,broken1 --reuse`,
checked 36 pairs. All seven e0 stops changed and the 15 e1 and e2 pairs
matched exactly. The centre crops omit some distant buildings. Full-frame
difference masks located the large changes on the three target roofs.
Seven views with only 20 to 56 differing pixels each had no changed
pixel surrounded by four changed neighbours. Isolated pixel differences
are consistent with nearest-neighbour sampling after atlas repacking.
Comparing strip and patch content independently of atlas positions
showed no changes to the New Reno upper facades.

A local frame log sample used DENBUS2 tile 22535, turn -25, pitch 21,
distance 17, lift 1.5 and a seven-second hold without Still. The last
240 non-loading frames averaged 16.482 ms before and 16.418 ms after.
P95 was 17.535 and 17.540 ms, worst 18.044 and 18.198 ms. This is one
paired measurement on this machine.

The complete Release build passed CTest 39/39. Exporter tests passed
198/198 and regression-tool tests passed 12/12. The project-wide paired regression and acceptance stay with Main.
