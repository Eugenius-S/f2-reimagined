# 274 - Classic's upper-floor wall band

The band from [find F2](../224-geometry-second-pass/f2-denbus2-e1-2d-vs-3d-now.jpg)
is leftover framebuffer content on RPU DENBUS2 e1. On a cleared buffer,
Classic draws the e1 dirt strip and hero. The draft carried e0 walls into
the 3D scene and expanded the fallback clip. The PR now retains the
production scene behavior of main `475ec2ccc3408bf12c5f5ec4186952762246ba70`.

## Classic draw and light

The Classic path in [tile.cc](../../ce/src/tile.cc) intersects the update
rectangle with the authored visible area for the current elevation.
`checkRectNeedsClear` skips the clear when that area contains the entire
update. `tileRefreshGame` then draws the current elevation's floors,
objects and roofs. In [object.cc](../../ce/src/object.cc),
`_obj_render_pre_roof` visits both flat and upright map objects only when
their elevation equals the render elevation. It shades those draws with
`max(ambient, lightGetTileIntensity(elevation, object->tile))`.
[light.cc](../../ce/src/light.cc) indexes the light grid by elevation.
The scroll repaint in [map.cc](../../ce/src/map.cc) clears its rectangle
first and also draws the current elevation.

The DENBUS2 e1 snapshot at hex 1110 transitions through e0 at hex 28098.
The logical world update is `[0,0,959,439]` and the authored visible
rectangle is `[-1761,-501,6207,3075]` (inclusive). The regular e1 refresh
logs `clear=0`. At the same camera, with the same executable and input,
forcing just that clear removes 603,680 old pixels. Their physical-pixel
bounding box is `[0,0,1920,554)` at 1920x1080, scale 2. The upper-floor
strip stays visible. Its painted footprint and the update history bound
the leftover band. There is no geometry selection for it.

- The diagnostic build with the clear disabled exactly reproduces the
  unmodified Classic frame at hex 1110.
- Hiding all 923 e0 walls changes 132,180 pixels in that uncleared e1
  frame. After the forced clear, the normal and lower-walls-hidden e1
  frames are identical across all pixels.
- 156,292 pixels from the removed band match the independently rendered
  e0 entry frame exactly, including 24,704 pixels affected by hiding
  e0 walls in that entry frame. Those pixels already contain the light
  from the e0 draw. The e1 draw does not shade them again.
- Both DENBUS2 Classic frames report ambient 65536. NCRent's e0/e1 frames
  report 65536 and 40960, respectively. Hiding e0 walls leaves NCRent e1
  unchanged. Hiding e1 walls changes the e1 frame.

[DENBUS2 buffer control](denbus2-e1-buffer-proof.jpg) shows the e0 entry,
the regular e1 draw, and the e1 draw after the diagnostic clear. The
[diagnostic patch](buffer-probe.diff) is solely a reproduction aid.

## Reproduce

Use English test copies of master.dat, critter.dat and sfall.dat. For RPU,
add rpu.dat and its mods_order.txt and ddraw.ini to an isolated game root.
The stock DENBUS2 resource has only e0. The RPU resource has 83 non-grid
floor squares and zero objects on e1. The RPU maps for all three pairs
are selected from mods/rpu.dat.

Copy the map into an additional test mod. Use `ReadOnlyGameFiles` and
`MapFile.from_bytes` from `tools/scene_export/export.py`, then set
`OBJECT_HIDDEN` on every visible wall FRM at the selected elevation.
Serialize with `to_bytes()`, confirm the base map round-trips exactly and
the control flips only those flags, and load the test mod after rpu.dat.
Repeat once for each elevation under test.

Run `tools/dev-snapshot.ps1 -GameRoot <isolated-root> -TestDirectory
<isolated-test> -Map denbus2 -Elevation 1 -ViewTile 1110 -Classic -Still
-Language english -ScreenWidth 1920 -ScreenHeight 1080 -Scale 2
-CaptureConsole`. Confirm the sidecar says DENBUS2.MAP, e1, 1110,
`vanilla-framebuffer`, and scene view off. For the private clear probe,
apply `git apply --unidiff-zero <buffer-probe.diff>` to the main commit,
build Windows Release and run that executable through `-BuildExecutable`
with `F2R_274_BUFFER_PROBE=0`, then `=1`. Compare decoded RGBA pixels.
Use a separate, clean checkout for any normal build.

## Historical evidence

The original three JPG files are preserved byte-for-byte from `d9cb8e04e`.
The DENBUS2 pair at 16497 already shows a blank Classic scene beside the
draft's carried 3D walls. The DENRES1 and NCRENT pairs show the draft result
at hexes 12657 and 19314. The new controls identify the actual layer
independently of the older interpretation.

## Verified Classic and 3D pairs

| RPU map and elevation | Cameras (hex) | Classic layer control | 3D scene wall triangles in the snapshot |
| --- | --- | --- | ---: |
| [DENBUS2 e1](denbus2-e1-verified-pair.jpg) | 16497 and 1110 | At 16497 the scene is blank. At 1110 the diagnostic clear leaves the e1 strip and hero. | 0 |
| [DENRES1 e1](denres1-e1-verified-pair.jpg) | 12657 | Hiding 617 e0 walls changes zero pixels on e1. Hiding 619 e1 walls changes 91,736 pixels. | 17,230 |
| [NCRENT e1](ncrent-e1-verified-pair.jpg) | 19314 and 22148 | Hiding 865 e0 walls changes zero pixels in either e1 view. Hiding 198 e1 walls changes 764 pixels at 19314 and 760,832 at 22148. | 3,351 |

At all five matched cameras the 3D snapshot shows the authored clip, and
the decoded main and PR 3D frames are identical. The e0 positive controls
at the historical cameras changed 351,888 pixels in DENBUS2, 91,736 in
DENRES1, and 286,416 in NCRENT.

## Scene byte comparison

Fresh exports on the same RPU fixture agree on the directory contents and
on every byte of each of 118 files, including scene.json, walls.bin and
provenance.json. The ten scenes were DENBUS2 e0/e1, DENRES1 e0/e1, NCRENT
e0/e1, RNDBESS e0/e1, NCR1 e1, and DENBUS1 e0. RNDBESS e1 is a direct
no-lower-walls case: the map has both elevations, and both have zero wall
objects with visible wall FRMs. The exporter version in all outputs is
1.14.0. The 3D face masks and the engine and exporter trees match main.

## Windows checks and regression

Windows Release built from `9aae5227f4c6dba0d17cf8818c744ab757b09897`,
which has the final runtime trees. CTest passed 39/39, the scene exporter
184/184, and the regression checker 12/12.

The matched pixel run uses 16 selected spots from
[the regression manifest](../../tools/regression/spots.json). It covers
the affected map family, older fences and clipping, and stock ground and
upper-level controls. Each side used its own Windows Release executable
and scene cache, with identical test DATs, configuration, language, hex,
elevation, 1920x1080 resolution, scale 2 and still snapshot mode.
The existing checker passed 16/16 against fresh main frames. Every
decoded frame also had zero differing RGBA pixels.

Against the committed references, each build passed the same 2/16 spots
with identical changed-pixel counts at all 16. DENBUS2 e1
(`den-brothel-upstairs`) and RNDBESS e1 (`encsp-bess-top`) matched.
The other 14 existing differences reproduce on main. The run covers
16 of the 154 manifest spots. The committed PNGs and their sidecars
retain the main tree `595b2a655c48e98f7d9e0af52a0933e28a81b2d4`.
See [verification.json](verification.json) for the spot list, counts,
fixture hashes, runtime hashes and scene file digests.

## Cold cache and stock control

On an empty stock cache, DENBUS1 e0 reported the wait frame, built its
scene in 17.512 seconds using the packaged exporter, and presented
`scene-gl` with `scene_view=full`. Its new provenance reports version
1.14.0. The stock DENBUS2 map contains e0 only. A separate request for
stock DENBUS2 e1 reported `accepted=0` and left the snapshot in
ARTEMPLE e0. The DENBUS2 e1 evidence above uses RPU.
