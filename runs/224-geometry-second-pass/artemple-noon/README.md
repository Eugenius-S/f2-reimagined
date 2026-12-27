# ARTEMPLE e0 lower-right boulder

The boulder in the historical Classic strip is the stone scenery object at
tile **21281**, MAP object ID **472** (zero-based e0 record **773**), PID
`0x0200005A` (`proto/scenery/00000091.pro`), FID `0x020000B1`
(`art/scenery/rock07.frm`). The prototype also points to that FID. The
fresh Classic crop at `x=[1600,1920), y=[0,830)` matches every pixel of
the accepted Classic strip. This lower object is separate from the upper
`roks3.frm` pile recorded by #621 and #623.

![Registered Classic and 3D crops with removal controls](registered-rock.png)

## Registration at tile 17288, noon

Both views use 1920 × 1080 physical pixels at scale 2, a 960 × 540 logical
frame, turn 0 and zoom 1. At this viewport the shared hex center lands at
physical `(960,440)` because the original interface reserves 100 logical
pixels at the bottom. `projection.bin` gives screen basis vectors `(-48,12)`
and `(32,24)` in logical pixels for the two ground axes. Classic uses
parallel projection. `-Parallel` sets the 3D camera distance to 9000 world
units, yielding an almost parallel view with the same projected axes and
local scale. The usual camera uses distance 100.

For the check below, the Classic pixel offset `(dx,dy)` from `(960,440)`
maps to the 3D offset `(dx/w,dy/w)` on the floor, where
`w = 1 - 0.03330324361514179 × (dy/2) / distance`. This follows the floor
projection in `game_view.cc` from the exported `projection.bin`.
For each listed floor patch, a 37 × 37-pixel Classic luminance template
matched the camera-reprojected 3D image with zero residual displacement in
a ±6-pixel search on both axes. The scores are normalized correlations.

| Ground hex | Classic center (physical px) | Near-parallel | Usual perspective |
| --- | --- | ---: | ---: |
| 17896 | (672,608) | 0.963 | 0.946 |
| 18694 | (896,680) | 0.931 | 0.926 |
| 18488 | (1152,584) | 0.926 | 0.917 |
| 18684 | (1376,560) | 0.931 | 0.893 |
| 18679 | (1600,488) | 0.923 | 0.882 |
| 19679 | (1760,608) | 0.923 | 0.892 |
| 18075 | (1696,368) | 0.909 | 0.869 |
| 17271 | (1760,224) | 0.907 | 0.868 |

## Same object in the usual 3D perspective

Deleting just the tile 21281 object from a private MAP copy removes the
boulder in Classic and near-parallel 3D (5200 and 5122 changed pixels in
the historical strip). All exported binary sidecars, including floor and
walls, match byte for byte with and without the object. The control changes
a live scenery draw.

With the usual 3D perspective, enlarging only the horizontal viewport to
2240 pixels keeps the eye, target, height, axes and scale. Its centered
1920-pixel slice matches 1,593,555 of 1,593,600 pixels of the separate
1920-pixel capture above y=830. The same stone boulder is visible beyond
the old right edge. For rows 0 through 829, removing it changes 7572 pixels
to the right of the old edge and zero inside it. At rows 830 through 879,
258 changed pixels reach the old viewport. The apparent missing rock in
the compared strip follows from the camera framing. The geometry defect
did not reproduce.

![Usual 3D perspective with and without the object](perspective-edge.png)

## Reproduction and receipts

Use a private Windows test install with the RPU asset set listed in
[verification.json](verification.json). The RPU archive provides
`maps/artemple.map`; both paths use the same data for the comparison.
The Classic process starts directly on this single-elevation map. The
one-record removal clears the corresponding rock pixels in a separate
fresh process, including where the trees overlap it. Each 3D capture starts
on a freshly exported, complete cache. Its run log selects that exact
cache and the sidecar confirms `scene_view=full` and
`preview_availability=available`.

For each install, export `artemple` e0 with
`py -3 tools/scene_export/export.py --game-root <private-install> --maps artemple --elevation 0 --cache-root <private-cache>`.
Use `tools/dev-snapshot.ps1 -Map artemple -Elevation 0 -ViewTile 17288 -Hour 12 -Scale 2 -Still -CaptureConsole`
with the corresponding `-GameRoot`, `-SceneCache` and a new
`-OutputDirectory` for each mode. Use `-Classic` and `-Parallel` for the
registered pair. Omit both flags for usual perspective. Add
`-ScreenWidth 2240 -ScreenHeight 1080` for the wider controls. For the
negative control, parse the same MAP with the vendored `MapFile`, remove
e0 record 773 after checking its ID, tile, PID and FID, and write it to
`data/maps/artemple.map` in the second private install. Export that copy to
its own cache before taking its 3D frames.

Windows Release CTest 39/39, exporter 184/184, regression tool 12/12.
The native build was made from `6bc1c9f118b7a76122a24a4cd93644c462998109`,
with the same engine and tools as `1f135b64245eceebe704f6bcac7025ba73f72393`.
The full visual check is the seven targeted captures listed in the
manifest. The archived PNGs, sidecars, run logs, completion manifests and
cache provenance are in [the evidence ZIP](https://github.com/Eugenius-S/f2-reimagined/releases/download/evidence/224-artemple-noon-6bc1c9f11.zip).
ZIP SHA-256 `4ab56886be1faeae013095437e699cde166f22b65b0bb97499bb9b236611fc35`.
