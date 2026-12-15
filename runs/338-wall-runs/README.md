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

## Preparation checks

The three focused exporter suites (RoofEdgeTests, RoofFringeTests and
WallSidecarTests) passed 81 tests. An isolated calculation on the
RNDCAFE building above yielded four joined bands. The outer planes were
41.73, 48.04, 43.87 and 52.06 in map coordinates. In-game validation
and the paired regression are pending.
