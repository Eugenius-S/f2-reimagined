# 338. Adobe roof caps

The ADB001-027 edge art and ADB028-035 field art previously shared the same flat projection. The wall faces ended at different heights and sometimes short of the roof edge. The fly view now extends the wall to a common rim, bevels it inward by a quarter square and joins the raised field at shared corners. The rim and field heights are 0.22 and 0.38 squares above the original roof plane. They are an interpretation of the original art. The flat camera, visibility grid and shadow proxies keep the original geometry. Exporter 1.15.0 sets profile 1 in the reserved word of a floor.bin roof patch. Existing zero-profile patches stay flat.

## Matched captures

Left is 07eb083ee, right is this change. Both Release builds used an isolated copy with RPU data (rpu.dat only). Output is 1720x720, scale 1. All listed views are on elevation 0. The visual checks cover selected buildings, not all placements.

| Sheet | Map | View tile | Fly turn, pitch, distance, lift |
| --- | --- | ---: | --- |
| vault-city.jpg | VCTYDWTN | 25297 | -23, 16, 16, 0.8 |
| vault-city.jpg | VCTYDWTN | 18504 | 154, 18, 11, 0.6 |
| other-buildings.jpg | VCTYCTYD | 21887 | 152, 26, 18, 0.6 |
| other-buildings.jpg | NCR1 | 21727 | 164, 25, 17, 0.8 |
| roof-visibility.jpg | VCTYDWTN | 25297 | Classic |
| roof-visibility.jpg | VCTYDWTN | 25297 | -23, 22, 16, 0.8 with hero tile 26099 |

Full-frame RGB comparisons of the Classic and unturned 3D cameras at 25297 each changed zero pixels. With the hero inside, the visible interior rectangle x 710..914, y 330..479 also changed zero pixels. Nearby exterior roofs changed. The final 240 frames of the two Tap House fly runs averaged 16.48 and 16.44 ms (p95 17.55 and 17.52 ms). These are local samples only.

The official tour used a separate baseline build and cache. With the paired RPU game and cache in game/ and build/scene-cache/, run `py -3 tools/tour/tour.py --before build/base --maps vctyctyd,vctydwtn,vctycocl,ncr1`. The sheets changed.jpg and changed-2.jpg show 9 changed spots out of 12 across 36 pairs. The three NCR1 e1 spots were unchanged. Full-frame difference masks localized changes to roofs, including buildings outside the sheets' center crops.

## Coverage and limits

The rule selected 2,615 ADB squares across 49 connected roofs on 12 RPU scenes. It skipped mixed components on VCTYCOCL and NCR3 (81 and 144 ADB squares) and a seven-square NCR1 fragment. The four exported e0 maps contained 1,656 selected squares. Running `py -3 tools/scene_export/roof_edge_check.py --cache-root build/paired-rpu-cache --maps vctydwtn,vctycocl,vctyctyd,ncr1` found zero missing or duplicate perimeter edges, broken corner pairs, transparent cap texels or lost squares. Its wall-slab proximity test found 39 stretches without a continuous parallel support, including run ends and openings. This checks the inferred supports separately from the mesh joins.

A separate decoration still cuts through an inside corner at VCTYDWTN e0, view 15125, fly 32, 24, 12, 0.6. The local wall rows include vccorn06.frm (row 1218), adb1018.frm (257), adb1033.frm (251) and adb1006.frm (258). The trim sits almost one square beyond the roof boundary. Keep it for the corner and window placement pass. The lower wall art and signs were not adjusted.

Release, 39 CTest checks and 186 exporter tests passed. The full game regression and independent review remain with Main.
