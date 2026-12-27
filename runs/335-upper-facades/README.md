# 335. Upper facades in New Reno

A 96-pixel storey projects two roof squares along u and three along v.
For a complete flat-topped LEVL or SALBR assembly the exporter tests one
and two storeys against the ground walls, follows the rear supports and
ends each recessed entrance at the perpendicular pier. It unshears the
front and side art. A return without a matching painted face, or a back
hidden in the original view, repeats an intact bay from the same building
and orientation. Each raised field shares its corner positions with the
vertical faces. Profiles 2 and 3 use the existing floor.bin patch word.
Only the flying or turned view uses these profiles.

## Windows comparison

Left is the 1.16.0 control (#639, CE code matching 30d311908). Right is
1.17.0 at 3251d65a5. Its Release binary was built at acfd44e5d; the
following change only adjusted the exporter and its test. The supplied
baseline binary embeds 837a069be. [Hashes](provenance.json) identify the
two binaries, RPU archive, scene provenance and roof data. All 133 files
in the 11-scene tour and timing cache matched the final export byte for
byte. ABBEY and BROKEN1 were captured on the first 1.17.0 export. The final
export matched the control render inputs on both maps when excluding
cache metadata.

The paired shots use dev-snapshot.ps1 with the isolated RPU game, e0,
1720x900, scale 1, ambient 65536, Still, NoPreview and SkipScriptBlocking.
The before and after images have the same map, tile, camera, hero,
resolution, scale and renderer. Counts below use all RGB pixels before
cropping or JPEG compression. Fly pitch is 21 degrees at -25 and +35,
24 degrees at +155. The last row in each sheet is the normal 3D view.

| Location | Map and view tile | Distance, lift | -25 | +35 | +155 | Normal | Classic |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: |
| [Desperado](desperado.jpg) | NEWR1 15287 | 19, 1.8 | 144913 | 268639 | 765736 | 0 | 0 |
| [Shark Club](shark.jpg) | NEWR2 17689 | 21, 2.35 | 321689 | 358608 | 891610 | 0 | 0 |
| [Salvatore's Bar](bar.jpg) | NEWR2 18529 | 18, 1.7 | 246659 | 240634 | 352128 | 0 | 0 |
| Mixed church roof | ABBEY 17303 | 22, 2 | 0 | 0 | untested | 0 | 0 |
| General Store | BROKEN1 12315 | 17, 1.1 | 0 | 0 | untested | 0 | 0 |

The independent controls cover different roof types. ABBEY has mixed
CHUR and LEVL art. The store has a GROF parapet (component 2453) with STB
walls. No fourth complete upper-storey roof was identified in the RPU
census. The controls do not establish coverage of a fourth positive case.

## Geometry checks

Only NEWR1/e0 and NEWR2/e0 changed in the 11 scenes. Excluding provenance
and scene.json cache metadata, the differences were floor.bin and
roof_fringe.png. Matching patch and band art by content instead of atlas
coordinates localized every change to the three components below.

| Component | Source squares | Raised squares | Low annex | Flat copies removed | Perimeter runs |
| --- | ---: | ---: | ---: | ---: | ---: |
| NEWR1 2430 | 407 | 268 | 0 | 139 | 14 |
| NEWR2 1731 | 682 | 480 | 0 | 202 | 8 |
| NEWR2 3458 | 184 | 108 | 36 | 40 | 4 |

roof_edge_check.py on both New Reno maps found zero missing or duplicate
upper edges, bad corner pairs or transparent upper texels. The flat
coverage diagnostic reports 305 lost squares, versus 1 on the control.
It counts the original painted projection. Of the 381 removed flat copies,
104, 166 and 34 respectively met its loss threshold. A four-neighbour
flood from the map perimeter on the complement of the raised field reached
every one of the 381. None is an enclosed roof hole. The other loss was
already present at NEWR1/8341, with identical patch pixels on both sides.

The marquee cards and unique graphics were left in place. The existing
black obstruction at the Desperado entrance is visible on both sides.
Parts of the tilted Shark Club canopy overlap the building footprint and
are hidden by the new walls at some angles. Sign placement belongs to
336. The ordinary camera, visibility grid and shadow proxy are unchanged.

## Tour and timing

[Standard tour](changed.jpg), run with
`py -3 tools/tour/tour.py --before build/base --maps newr1,newr2`, checked
24 pairs at eight stops. The four e0 stops saw changed upper surfaces.
The 12 e1/e2 pairs matched exactly. The standard sheet crops the centre,
so distant roofs at the top of the frame may be outside its crop. The
full-frame difference masks placed the changes on the raised buildings.
All twelve run stamps matched their expected binary and scene hashes.

For a local timing sample the same Shark Club view at -25 degrees ran
with frame_log=1 and a seven-second hold, without Still. The last 240
non-loading frames averaged 16.427 ms before and 16.490 ms after.
P95 was 17.645 and 17.767 ms, worst 18.007 and 18.600 ms. This is one
pair on this machine. The full regression and release gates stay with Main.

Release built, CTest passed 39/39, exporter tests passed 193/193 and
regression-tool tests passed 12/12. The final cache passed the exporter
check for NEWR1, NEWR2, ABBEY and BROKEN1.
