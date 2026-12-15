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

The hide tent rule requires the exporter to have fitted the picture to
four walls. The free camera reads the two pitches from one assembled
picture. The lower rear strips continue the cloth down to the short
walls. The two potential door faces end at the lintel. Profiles 13-17
use the existing roof patch word in floor.bin. The normal view, shadow
proxy and square visibility still use the original roof grid.

The art only, before checking supports, gives 12 potential warehouse
rims and eight brick rims. The incomplete or mixed outlines on NEWRCS,
DEPOLV1, HUBSTASH, BROKEN1, NCRENT and SFCHINA do not pass that filter.
There are 87 candidate tent assemblies including the COAST8 mixed
component, counted once. The isolated VILL fragments have no ridge.
ABBEY combines a unique Gothic roof with a lower annex. Its silhouette
does not match the shared church profile. The NAVARRO hangar, Vault
City dome, individual BLD and MBRF facades, signs and standalone roof
ornaments are outside this change. Skylights and vents stay painted.
