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
the other side open at 1.25. This looks past a one-square eave. A house
is one four-connected roof footprint on one map elevation. A shared roof
can join wings. A roofless ruin or a covered alley need not qualify.

The source is the original visible face below the cap, with an unbroken
band of solid columns at least six pixels and half a panel wide. Each kit
lists its ordinary panels because even a painted window, sign or carved
corner can be fully opaque. Kits with dedicated room art separate the
street and lining lists. Only the street list can supply colour. The
target keeps its own cutout, UV direction, joints and geometry.

| Art kit | Same axis | Other axis | No source | Mixed | One kind |
| --- | ---: | ---: | ---: | ---: | ---: |
| NEC | 3296 | 311 | 328 | 3553 | 54 |
| ADB | 1215 | 38 | 47 | 1174 | 79 |
| J (wood and sheet metal) | 1183 | 66 | 0 | 1201 | 48 |
| WARE | 407 | 55 | 0 | 453 | 9 |
| MMB | 111 | 4 | 0 | 113 | 2 |
| V (VA and VB) | 87 | 6 | 0 | 63 | 30 |
| ST | 84 | 2 | 0 | 75 | 11 |
| DV | 63 | 0 | 16 | 63 | 0 |
| ENCLAV | 50 | 0 | 0 | 50 | 0 |
| SHIP | 14 | 0 | 1 | 9 | 5 |
| Total | 6510 | 482 | 392 | 6754 | 238 |

The 6,992 matches span 295 roof components on 73 elevations of 67 maps.
If only the perpendicular facade qualifies, its columns are resampled at
the target axis scale. There is no search outside the kit and roof.

* The 392 rows without a compatible source keep the previous exporter
  result, including any existing inferred backing. NCR3 roof 4042 has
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

The inventory has 553 roof, kit and axis groups. All 48 single-kind
groups use one kind throughout. Of 505 mixed groups, 500 use multiple
kinds. The other five have a single 16-pixel target each, on CITY1,
CITY3, CITY4, NEWR1 and NEWR2. Counting columns before the target mask,
the mean half-sum of absolute differences between source and target FRM
shares falls from 6.94 to 5.24 percentage points compared with always
starting at the first panel. 251 mixed groups improve and none get worse.
This compares starting positions in the same ordered strip.
