# 338. Missing wall sections and opaque glass

The [wall views](panels.jpg) show the Enclave fight room at three angles.
The [window comparison](glass.jpg) puts Classic beside the two game-camera
views. The [flight views](flight.jpg) look through the same windows. The
[tour sheet](changed.jpg) covers the changed standard spots.

## What changed

Some solid wall sections carry FLAT for the original paint order. The
exporter laid them on the ground with the decals. Flight now accepts a
straight, dense, full-height wall only when its own silhouette fits and its
end meets a solid run on the same plane. It checks for occupied spans and
doors before extending that run. Static nonblocking fixtures of matching
slope on the same hex follow it. The game camera keeps its original cards.

In ENCFITE e0 the front at v=42.1055 now covers u=49.4036..50.4036
(16699, 16700) and 51.4036..52.4036 (16703, 16704). The backing is at
v=41.8360, the grilles at 42.1355 and the fans at 42.1655. All 27 recovered
objects have flight-only geometry. The two low PAP pieces at 18441 stay
flat. The paired game view is pixel-identical.

CE draws OBJECT_TRANS_GLASS with its cyan tint and glass gray table
(`object.cc`, `_obj_render_object`). The static thin sheet instead showed
the FRM pixels directly. Index 108 in VWIN02 produced solid RGB 40/68/108
at full light. The pane now uses the existing live blend. Its original art
and flag determine the result. Panels in a window share one plane in both
views, avoiding a one-pixel seam between separate cards under perspective.
Existing live wall cards keep their original projection. The wall around
the pane stays solid.

## Matched captures

The counts below are full-frame changed RGB pixels, with no tolerance.
The last three columns use distance 6. All four maps use e0, 1920x1080,
scale 2, still mode, ambient 65536 and the same RPU resources on both sides.

| Map | View tile | Added wall sections | Live panes | Game | -45 deg | 0 deg | +45 deg |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| ENCFITE | 16700 | 16 | 0 | 0 | 360689 | 276062 | 341091 |
| SFELRONB | 11524 | 17 | 48 | 30202 | 36784 | 156644 | 121975 |
| ENCDET | 19496 | 7 | 24 | 30444 | 24451 | 54994 | 75175 |
| GECKPWPL | 18280 | 0 | 4 | 11801 | 1841 | 42356 | 51226 |

In the three game views with glass, 28482, 28274 and 10759 changed
pixels respectively had the old flat blue. The comparison shows the
partitions, floor joints and machinery that Classic shows through the
panes. Classic is a visual control. Palette quantization and perspective
still differ between the two renderers.

The SFELRONB delta is confined to x=709..1035, y=268..438, and GECKPWPL to
x=905..1035, y=268..387, inclusive. ENCDET has four visible
window groups plus five pixels at x=1734..1735, y=77..79. A control export
keeping just the pane at 18074 in the old static path changed exactly those
five pixels back to the baseline. VWIN05 has a single nontransparent pixel
on row 96, below the main glass. The source was left intact.

The ground, lighting, projection, shadow and tile files match byte for byte
on all four maps. The original wall rows, door quads, collision grids and
other scene data match apart from provenance, flight skip lists and atlas
metadata for new pictures. No game data, donor modules or references changed.

## Verification and limits

- Baseline tree `996879566b6b27146630b363af72200fdf44c706`. Baseline EXE SHA256
  `3eacf53fc8e015ba6ecb4793cb43bd5ea492191312dde29d7be6c42cbe5acfcc`.
- Candidate `a59133c10ed6803a8e6fce6ec72f6054ad8e0bc5`. Release EXE SHA256
  `91be08bc8cdd845c9be848b69c8bd26915c26ea062f551717d626a57891089bf`.
- The four Classic controls came from `262e916408f9e569abe24a1ac531f3041e431cdf`,
  EXE SHA256 `151cad4c8c7e7d0d9afde7f0804e970d858dbfe08b7a2556709280a1df0566d3`.
  Each reports `vanilla-framebuffer` and `scene_view=off`. The later change
  affects the 3D projection only.
- Release build and 39/39 CTest passed. Exporter tests passed 203/203
  and the exporter version checks passed 4/4. Cache version 1.21.0.
- The standard four-map tour compared 15 pairs. Three of five spots changed
  as expected. SFELRONB 23155 and ENCDET 20100 show glass, ENCFITE 20100
  shows repaired wall sections. GECKPWPL 20533 and 16533 gave identical
  frames at all three turns. The extra view at 18280 shows its glass.
- The ordinary camera can change wherever a formerly baked pane is visible.
  Main's regression inventory found candidate panes in GECKPWPL e0, VCTYVLT
  e0, VAULT15 e0/e2, VAULT13 e0/e2, DEPOLVA e1, DEPOLVB e0 and RNDFORVR e1.
  Presence on a map does not establish visibility in a given frame.
  Main runs the full regression and independent review separately.
- This slice covers matching straight sections and static panes. Isolated
  pieces, low debris and ambiguous fits remain unchanged. It makes no
  overall conversion percentage claim.

## Reproduction

Export each map at e0 with each revision's own exporter and a separate cache.
Run the matching executable with `tools/dev-snapshot.ps1` using the map and
tile from the table. For example, the SFELRONB pair used the following
options on each side, with separate output folders.

```powershell
./tools/dev-snapshot.ps1 -Map sfelronb -Elevation 0 -ViewTile 11524 -Still -Ambient 65536 -CaptureConsole -SceneCache build/cache-after -OutputDirectory build/final/sfelronb-after -Tour 'sfelronb:0:11524:-1:-45:6,sfelronb:0:11524:-1:0:6,sfelronb:0:11524:-1:45:6'
```

For Classic replace the tour with `-Classic`. The standard tour used a
local baseline checkout with the matching EXE and cache, then the new cache
with the candidate build.

```powershell
py -3 tools/tour/tour.py --before build/base-source --after build/cache-after --maps encfite,encdet,sfelronb,geckpwpl --out build/tour/final
```
