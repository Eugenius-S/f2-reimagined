# 338. Vault City wall attachments

Exporter 1.16.0 projects the 12 static VCWIND frames onto their same-hex adobe support and folds the six VCCORN drawings over two perpendicular wall ends in the fly and turned cameras. The folds, widths and sampled artwork are interpretations of the source frames. The edge-on grilles reuse the visible face for the return. A shared upper edge fits below the lower wall's roof belt. The original board or panel stays in the game camera and remains the fallback without a matching support.

A high, thin ADB1018 return under VCCORN06 can have its foot lifted to the line of a railing. In that case the flight wall moves back along the game ray to the floor, together with its ADB1006 and ADB1033 segments. Accept the move only when the grille can fold onto that restored wall and a second wall. VCTYDWTN object 1108 illustrates the case. Its wall front moves from v 39.863 to 39.219, with the grille on the outside corner at u 60.646, v 39.223. This also changes the inferred end fill at the adjoining RL03000 rail, whose six affected triangles now end at rail height. Map objects, door rows, movement and the map clipping planes were left alone.

## Matched views

The left column uses the supplied #638 Release build and its 1.15.0 cache. The right column uses the new Release build and 1.16.0 cache. Both sides use isolated copies of the same RPU resources, elevation 0, 1720x720 at scale 1 and still snapshots. The sheets crop matching regions of the raw captures.

| Sheet | Map | View tile | Turn, pitch, distance, lift |
| --- | --- | ---: | --- |
| [Corners](corners.jpg) | VCTYDWTN | 15125 | 32, 24, 12, 0.6 |
| [Corners](corners.jpg) | VCTYDWTN | 16927 | 99, 15, 8, 0.8 |
| [Windows](windows.jpg) | VCTYDWTN | 25297 | -23, 16, 16, 0.8 |
| [Windows](windows.jpg) | VCTYCOCL | 23512 | 28, 16, 13, 0.7 |

Additional views included VCTYDWTN 15723 at +72, 15125 at -92, 18504 at +154 and VCTYCOCL 24288 at -85. The latter shows the doorway behind a repaired corner from the other side. The restored wall obscures part of that more distant doorway at +28. The sign area of the Tap House (x 526..588, y 429..504) had zero changed pixels. Full-frame comparisons also had zero changed pixels in Classic at 25297, the unturned game camera at 25297 and 15125, and NCR1 21727 at +164.

The [flight tour](changed.jpg) compared 12 spots at three turns. All 18 Vault City pairs changed at facades, including buildings outside the center crops. All 18 NCR1 pairs on elevations 0 and 1 matched exactly. Use the two built checkouts with their own game/ and build/scene-cache/ copies and run:

    py -3 tools/tour/tour.py --before build/base --maps vctyctyd,vctydwtn,vctycocl,ncr1 --out build/tour

## Verification and limits

| Map | Portholes | Corner trim | Wall triangles before / after |
| --- | ---: | ---: | ---: |
| VCTYDWTN | 52 | 40 | 34519 / 35196 |
| VCTYCOCL | 32 | 20 | 20522 / 20694 |
| VCTYCTYD | 6 | 3 | 13034 / 13063 |

The decoded fly geometry contained all 90 windows in single wall planes and all 63 trim placements on two faces sharing a vertical edge. Fifty-four live cards gained a flight-only skip. The other 99 were already panels. All five scenes kept the same game-camera triangle positions and depth points per object. The two NCR1 scenes had identical binary and image assets. Geometry counts do not establish visual acceptance or an overall coverage percentage.

At the outer map limit, VCTYDWTN 15125 at -92 still shows an opening at the information center. The authored clip plane cuts through the corner near u 67.189, v 35.623 (signed distance -0.366). That boundary is separate from this change. Stretched material on inferred wall strips remains visible. No performance claim is made. The full game regression and review are with Main.

Release built successfully. CTest passed 39/39 and the exporter passed 188 tests, including missing support, incompatible artwork, the lower belt and unchanged game panels. The final fallback guard was checked by re-exporting the five scenes. All 54 binary and image files matched the captures' cache byte for byte. Scene JSON matched except for the exporter fingerprint.

| Capture side | Embedded ce_commit | SHA-256 of executable |
| --- | --- | --- |
| Supplied #638 build | 07eb083ee | 22eabd63a16a180457286845fe1037ca97339cda66f9fd8eff62bad8af1d83de |
| Candidate | 837a069be | 38ac1d597012da5aa24fc53006546abfae43271516773d5041c4570f71f53221 |

The supplied baseline's embedded revision predates #638. The file hash identifies the executable used. Changes after the candidate build were confined to the Python exporter, tests and evidence. Exporter code was finalized at b9efb51e6.
