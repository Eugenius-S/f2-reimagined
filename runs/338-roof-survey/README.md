# 338. Repeated roof profiles

## Source survey

The installed RPU inventory counts 38,696 placed roof squares in 698
four-connected components. Count a square once per map and elevation,
including repeated maps and art variants. A component can combine families.
These are source counts, not visually accepted objects or a quality score.

| Source art | Squares | Observation from the assembled tile art |
| --- | ---: | --- |
| RUF | 2,068 | Corrugated metal. A dithered eave shadow is part of the flat picture. |
| PLK | 1,571 | Flat boards, including individual broken ends. |
| JRT | 345 | Narrow projecting ends along the far side of PLK and RUF. |
| WROOF | 2,046 | Flat warehouse deck with a low metal return. Preserve the painted skylights. |
| YRF | 1,222 | Hide tents, two isolated fragments and a piece in a mixed tent. |
| ARRF | 1,104 | Woven tents with the same ridge and different door shadows. |
| VROF | 809 | Flat concrete with light edging, painted vents and hatches. Keep 001-008 out of the rebar cut. |
| EPAGH | 685 | The 100-107 edges are flat. Other tiles include vents, church pieces and brick corners. |
| REDBRK | 538 | Low brick parapet around flat tar or gravel. |
| ROFBK | 83 | Flat dark edging in Den, Hubstash and San Francisco. |
| EXTRA | 446 | Preserve the openings in the 002 grate. Other variants include skylights. |
| GRT, STLFLR, WOODFL, ENFL, ROFGY, EDG | 343 | Flat grates, panels, floors and trim. No common pitched span in the samples. |
| CAV, FOM | 5,674 | Cave cover and transparent filler. |
| TP, ADB, GROF, CHUR, LEVL, SALBR, CASA, CASB | 20,787 | Existing conversion families and their variants. TP supplies field art under some brick rims. |
| BLD, MBRF, NAV A-D, VCR A-D, CARER, STOP, CRBM, ROOFCNR | 975 | Black cover, individual buildings, decorative assemblies and junctions. No new standalone type here. |

On exposed tiles, compare the opaque centre of the unprojected cell
(88 by 88 texels, excluding the six-texel sampling margin) before and
after the old tidy pass. The following placements lost over 1% of that
area to cleanup alone. This exercise isolates the filter. It does not
measure the final frame or include the independent band placement pass.

| Art | Exposed candidates | Lost over 77 texels | Largest loss |
| --- | ---: | ---: | ---: |
| RUF | 902 | 234 | 790 |
| PLK | 663 | 245 | 766 |
| JRT | 343 | 343 | 722 |
| VROF 001-008 | 170 | 170 | 496 |
| EPAGH 100-107 | 97 | 97 | 496 |
| EXTRA 002 | 7 | 7 | 4,659 |

The flat families now keep the original atlas cells. Low parapets require
the far and near motifs, clean field tiles, a known set of borders and
wall support along each side. The far projection folds into the rim.
Both faces and the coping use an unsheared straight bay. Metal repeats
its inner face outside. The 16 pixel height is an interpretation.

On each fitted four by four tent, two slopes meet 100 art pixels above the floor, 20 above
the eaves. The fitted tent walls keep their foot anchors and use the
same eave offsets as the roof. Their upper edge meets the cloth at
76 pixels. The back and the lining reuse the first-person skin and
door cuts. Some bays repeat or stretch. The fly pass replaces only
the fitted sheets. The game camera keeps its wall triangles. The
shadow proxy and roof visibility still follow the original grid.

## Component results

[The inventory](hits.csv) records every component by map, elevation
and lowest square in the 100 by 100 grid. For each checked map and
elevation, compare the scene and map hashes with the cached provenance,
then match the connected components and their tile name counts against
the source inventory. Of 270 checked pairs across 176 maps, 91 maps
contain roof components. Compare the old and new fringe and patch
indices on the candidate scenes with the same source tiles and wall
slabs. The census omits wall belt colour sampling. Verify the profile
counts separately against the fitted groups and the 20 full exports
below. Only the selected views were checked in the game.

The new rules affected 207 of 698 components across 69 maps.
Of 2,833 protected placements previously given a patch or a band
(`formerly_cut`), 2,501 return to the original atlas (`restored`).
The other 332 belong to rebuilt profiles. This includes edges extended
by the old band pass, which the isolated filter test above excludes.

| Restored flat art | Placements | Components | Maps |
| --- | ---: | ---: | ---: |
| RUF | 903 | 55 | 27 |
| PLK | 665 | 41 | 20 |
| JRT | 343 | 60 | 27 |
| WROOF | 258 | 6 | 6 |
| VROF | 170 | 12 | 4 |
| EPAGH | 97 | 3 | 2 |
| ROFBK | 58 | 3 | 3 |
| EXTRA002 | 7 | 1 | 1 |

These rows overlap in 108 distinct components. The other 99 components
use the following profiles. Source squares include painted projections
and mixed field tiles. Profile cells count only the rebuilt deck or
slopes. The COAST8 mixed tent counts once under ARRF.

| Profile | Components | Maps | Source squares | Profile cells |
| --- | ---: | ---: | ---: | ---: |
| ARRF | 38 | 15 | 1,002 | 608 |
| YRF | 45 | 17 | 1,219 | 720 |
| WROOF | 9 | 7 | 1,051 | 876 |
| REDBRK | 7 | 6 | 1,366 | 1,161 |

The art test admitted 12 warehouse and eight brick candidates. Incomplete
or mixed sets on NEWRCS 3643, DEPOLV1 2616, HUBSTASH 5262, BROKEN1 3263,
NCRENT 8450 and SFCHINA 6941 failed that first step. Support and outline
checks excluded BROKEN1 6653, NEWR2 1957, NEWRST 3760 and NCR2 3866.
Four ARRF components on DNSLVRUN e1 lacked a fit. Two isolated VILL
fragments have no ridge. ABBEY combines a unique Gothic roof with a
lower annex. The shared church rule does not fit it. The NAVARRO hangar,
Vault City dome, individual BLD and MBRF facades, signs and standalone
ornaments are outside this change. The EXTRA002 grate on BROKEN1 has
census and unit coverage only.

## In-game results

Code `a782fdd86`, Windows Release, exporter 1.22.0. Baseline tools and
scenes use `68d0dc11f` and the supplied #644 executable. Snapshot commit
labels reflect the checkouts at build time (262e91640 and 21b855325).
The binaries are identified by SHA256.

- Before `91be08bc8cdd845c9be848b69c8bd26915c26ea062f551717d626a57891089bf`
- After `f9b95bf397c68a791128bb119a9bb387d57c9c913b0dcaca90a663a07ee462f4`

CTest passed 39/39, scene export tests 207/207, regression tool tests
12/12. Exported 12 maps, 20 elevations in isolated caches. The roof
checker found 96 pitched and 1,130 parapet cells with no bad edges,
bad corners, clear joins or missing strip texels. No flat slab, lane
or spill squares. Its 36 lost squares are the REDBRK02 and REDBRK03
far projection on NCR1 (3542 to 3553) and NEWR4 (4839 to 4862).
Each has a blank flat cell and a profile 13 deck one row in. The
outer band now stands there. Other diagnostics remain, including
17 flat squares (15 ABBEY and two NEWR4), one corner offset each on
SFDOCK and NEWRST, 19 unsupported bevel stretches and 139 lanes with
no donor. These checks do not establish all buildings are correct.

See the paired views of [tents](tents.jpg), [rims](rims.jpg),
[flat edges](edges.jpg) and [interiors](inside.jpg). Each row shows
the same crop before and after. The game captured e0 stills at
1720 by 900, scale 1 and ambient 65536. Start on ARBRIDGE with
`-FlyTurn -25 -FlyPitch 23 -FlyDistance 10 -FlyLift 1.1`.
Use `-Tour` stops `map:0:tile:-1:turn:distance` in the order below,
skipping the first view already captured. Compare all RGB pixels
before JPEG compression. All three views differed from each other
at each stop on both builds. A separate pass without flight and a
Classic pass both matched exactly at all 13 stops (26 pairs).

| Stop | Tile | Distance | -25 | +35 | +155 |
| --- | ---: | ---: | ---: | ---: | ---: |
| ARBRIDGE | 17695 | 10 | 141,990 | 206,899 | 377,046 |
| COAST10 | 17307 | 10 | 125,850 | 120,731 | 170,643 |
| SFDOCK | 17649 | 16 | 112,659 | 125,268 | 99,564 |
| GECKJUNK | 25291 | 16 | 10,460 | 26,904 | 28,486 |
| GECKJUNK | 22463 | 11 | 5,891 | 5,644 | 12,038 |
| NCR1 | 14095 | 17 | 477,650 | 648,953 | 132,592 |
| NEWR4 | 24101 | 24 | 404,278 | 246,602 | 489,215 |
| KLAMALL | 13671 | 14 | 109,362 | 134,506 | 77,313 |
| ENCTRP | 20075 | 15 | 1,695 | 2,835 | 3,391 |
| DEPOLVB | 20481 | 16 | 1,155 | 1,168 | 1,308 |
| NEWRST | 18477 | 25 | 210,752 | 235,917 | 169,661 |
| DENBUS1 | 28521 | 13 | 41,343 | 47,060 | 34,744 |
| ABBEY | 14485 | 18 | 8 | 23 | 84 |

The ARBRIDGE back now reaches the ground and the entrance is open.
COAST10 retains the opening and has a closed end. KLAMALL and SFDOCK
show the raised metal return. NEWR4 follows the recess and NCR1 keeps
the flat field. GECKJUNK, DEPOLVB and ENCTRP show local repairs along
the exposed edges. DENBUS1 keeps the dark painted edge. NEWRST has
both a raised warehouse rim and a separate flat fallback. ABBEY 14485
checks the Gothic assembly. Only components 6333 and 6558 received
flat edge repairs there. Small scattered pixel differences remain
in those three views, with no new Gothic profile.

Repeat with the hero on the view tile, turn -25 and pitch 40. The
roof disappears on ARBRIDGE (distance 10, lift 1.1), COAST10 (10, 1.1),
SFDOCK (16, 1.2) and NCR1 (17, 1.3). The fitted tent walls remain
visible with 125,312 and 102,809 changed pixels respectively. SFDOCK
matches exactly. NCR1 has 23 changed pixels outside the central room.

The stock tour used `tools/tour/tour.py --before build/base --maps
arbridge,coast10,sfdock,ncr1,geckjunk --reuse` at 1920 by 1080.
[Page 1](changed.jpg) and [page 2](changed-2.jpg) show nine of
12 named spots with changes. The two NCR1 e0 entries at tile 13915
repeat the same cameras. Of 36 pairs, 26 differ. All nine NCR1 e1
views and SFDOCK +45 match exactly. Some stock views show only
the periphery of a building. The closer pairs above establish coverage.

For NEWR4 e0 tile 24101 use flight at -25, pitch 23, distance 24,
lift 1.25 with frame_log enabled, no still freeze and an eight second
hold. Take the last 240 positive frame times outside loading. One
before and one after run gave mean 16.466 and 16.441 ms, nearest-rank
p95 17.578 and 17.571 ms, maximum 18.280 and 18.168 ms. This is one
matched view at the frame cap. Timing preceded the window fix.
The executable and NEWR4 render assets have identical hashes after it.

## Warehouse window clearance

[Warehouse comparisons](warehouse.jpg) start with the first pass
(`1edd72ac5`) and the correction (`a782fdd86`) on the same SFDOCK
views. The following six rows compare #644 with the correction.
The first rim passed the edge continuity checks, but the windows
overlapped its outer face. WAREH01 at 18458 and 19258 and WAREH02
at 19848 and 19854 are wall sheets. They sit 0.03 square outside
the slab. The painted skylights, ladder and sign are separate.

The new WROOF lip sits 0.07 square outside the slab. This leaves
0.04 for the sloped shoulder of the coping at the top of a window.
The foot overlaps the wall vertically by 0.08 units. At the warehouse
on SFDOCK the face moves from x 29.033 to 29.083 and z 50.110 to
50.160. The windows stay at x 29.043 and z 50.1198. REDBRK and
other profiles keep the previous clearance. The unit test checks
both directions on both axes against a window 111 art pixels high.

Compared the exported sheet vertices to the matching rim planes.
At depth `d` behind the outer face the bevel height in art pixels
is `108 + min(4, 4 * d / 0.05)`. All 19 WAREH01 and WAREH02
sheets along the five fitted warehouses cleared it. The smallest
margin was 0.38 art pixel on SFDOCK. Among 202 cache files outside
scene and provenance JSON, only four floor binaries changed since
the first pass. All changes were to the planes of 20 runs on SFDOCK,
KLAMALL, NEWRST and GECKJUNK. The roof checker returned identical
counts on their six elevations.

Eight additional pairs used the same 1720 by 900 capture settings.
For the low views use pitch 2 and lift 0.9. Angles and distances
below are in degrees and world units.

| Stop | Turn | Distance | Changed pixels | Observation |
| --- | ---: | ---: | ---: | --- |
| SFDOCK 17649 | -25 | 11 | 128,296 | Continuous lip above both WAREH01 windows. |
| SFDOCK 17649 | +35 | 12 | 94,107 | Foreground posts obscure part of the end wall. |
| SFDOCK 17649 | +35 | 9 | 333,222 | Clear WAREH02 top edge and ladder at close range. |
| SFDOCK 17649 | +2 | 12 | 48,789 | Outside corner visible beside the sign. |
| KLAMALL 13671 | -25 | 11 | 103 | Neighbouring interior blocks this line of sight. |
| KLAMALL 13671 | +35 | 10 | 214,153 | Shutter and door below the metal return. |
| KLAMALL 13671 | +155 | 10 | 43,885 | Closed rear corner from below. |
| KLAMALL 13671 | -25 | 14 | 65 | Hero inside, pitch 40 and lift 1.2. Roof hidden. |

The unobstructed views show no daylight between the rim and the
wall or detached ends at the corners. The slight projection of
the metal lip is intentional. These captures cover two locations.
They do not establish the appearance of every warehouse.
