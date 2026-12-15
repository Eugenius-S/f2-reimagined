# 338. Door leaves and runway railings

[Matched crops](pairs.jpg) and [the flight tour](changed.jpg) show the old build on the left and the new build on the right. These checks cover the door and railing rules only.

## What changed

* The wall exporter fits jambs with parallel projection rays. The live renderer used rays from the game eye, so moving the game camera relative to the door could skew its texture even on the correct plane. In flight, live panels now follow the same parallel rays as the jambs. They stay on the exported plane when the camera turns. This also applies to existing wall cards such as exposed steel. An edge-on projection leaves the original four vertices intact.
* The owner's BROKEN1 view shows the warehouse shutter next to the corrugated fence and the wrecks, at tile 26723. The 2D game camera's recorded centre 12315 is a different door. After correcting the projection, the closed shutter still hung above the ground. In the exported quads the bottom was at 0.1947 on BROKEN1 and 0.2388 and 0.2192 at KLAMALL 12675 and 15869. For the recurring 70 by 109 closed WAREH13 frame only, the lower left and upper right corners locate the sill and lintel. The flight view scales the leaf vertically down to the threshold with the lintel fixed. Intermediate frames keep the original art. The existing fully open rule still hides the live leaf in flight.
* A standing SFROAD11 railing spans one square along the u axis. The lower edge of its post is four pixels below the anchor at screen x zero. Use its plane in flight only, retaining ordinary card lighting in the game view. The source map places 172 sections on four rows. Of these, 161 are standing and 11 explicitly flat. The latter keep their original entries. Across 154 adjacent standing pairs the largest difference from an exact one-square step in the binary is below 0.000002 units. Keep the ends, flat sections and gaps in the authored layout. No return wall is inferred across an opening.

## Scope and verification

The isolated RPU copy supplied BROKEN1, SFSHUTL1, KLAMALL, KLADWTWN and DENBUS1, all at elevation zero. Across these five cache pairs the scene payloads match after removing cache identity. Every atlas, wall file, projection, floor, light image and shadow file matches byte for byte. The 131 door rows and one existing wall card are unchanged. All prior baked records survive. The 161 standing railings are the only new records. These counts do not show visual coverage of all doors. Hatches, unsupported doors and the static WAREH05 panel were not reclassified.

The engine and exporter use version 1.20.0. The new baked version 8 adds mode 7 for flight-only planes. Normal cache checks rejected an unmodified 1.19.0 KLADWTWN cache as stale (exit 3) and accepted the new one (exit 0). For a separate binary reader check, a scratch copy of the current cache used the original version 7 baked.bin. Its full game view loaded and matched version 8 pixel for pixel. This test isolates the reader. It does not exercise automatic regeneration by the packaged launcher.

The paired route used tools/dev-snapshot.ps1 at 1720 by 900, scale 1, Still, NoPreview, SkipScriptBlocking and ambient 65536, with separate executables and caches. Raw shots and metadata stay in the worktree under build. The following stops cover the two rules.

| Map | Tile centres | Flight turns in degrees | Distance |
| --- | --- | --- | --- |
| BROKEN1 | 26723, 27308, 28316, 12315 | -30, 40, 140, 210 | 6 |
| BROKEN1 | 26723 | 178, 180, 190, 197, 208, 225, 238, 245, 250 | 6 |
| KLAMALL | 12675, 15869, 21945 | -30, 40, 140, 210 | 6 |
| SFSHUTL1 | 17288, 18250, 26081, 27079 | -30, 40, 140, 210 | 10 |
| SFSHUTL1 | 26095, 26103, 26145, 27107 | 0, 35, 165, 215 | 10 |

The final row checks the ends from the new build only. The railing stops show the slats, the two parallel rows and their separate ends around the pipes and equipment. Some oblique shots are clipped by the existing map boundary. Roofs and foreground objects obscure some door stops. The paired sheet uses visible subjects only. The opposite wall orientation was checked at BROKEN1 27308 and a wooden door at KLAMALL 21945. The source screenshot and a matched test pair are different cameras.

OpenDoors forced the last animation frame. At BROKEN1 26723 all four turns and at KLADWTWN 13484, 14072 and 17896 both turns (-30, 40) matched the previous build exactly. The open portal is visible at BROKEN1 +210. This checks the last frame only. No movement, collision, door scripts or save files changed.

## Evidence and build identity

The old executable was the reviewed wall build with embedded revision a709f0eaf and exporter 1.19.0. The published wall tree at 23a2e12d8 is identical to the starting tree at 341cd58fe. Both new executables came from code commit 6ec81810783823a8d113b7d0850127da0aee8842.

| Executable | SHA-256 |
| --- | --- |
| Before | `39c68d403441887190d932765b06e4f64bb40d467df40cbe8744b6dc874fd63f` |
| After, incremental | `ab686879b8a6aaaae5f461eab1aed31fbbb5eee29127d5061c723fce4af29a4f` |
| After, refreshed build stamp | `3eacf53fc8e015ba6ecb4793cb43bd5ea492191312dde29d7be6c42cbe5acfcc` |

The incremental Release compiled the changed renderer but kept a stale devtools revision string d619739fb. The matched crops and tour are from this executable, identified by SHA-256 in the capture metadata. Recompiling the four consumers of git_version.h restored the correct 6ec818107 stamp. The refreshed build repeated the BROKEN1 nine closed and four open views plus their two starting frames. All 15 images matched the incremental executable byte for byte in RGB. Copies of the executables and hashes are in build/evidence-exe locally.

Regular views matched the baseline at BROKEN1 26723, KLAMALL 12675, KLADWTWN 13484, SFSHUTL1 17288 and DENBUS1 13440. Classic also matched on the first four maps. These are full-frame RGB comparisons. SFSHUTL1 uses the refreshed executable. A prior comparison with different tile centres was discarded. The other regular and Classic comparisons use the incremental executable. Chain-link wall geometry and the mesh transparency rule are unchanged.

The standard KLADWTWN and KLAMALL tour used tools/tour/tour.py with both elevation-zero groups, separate executables and caches, and turns -45, 0, +45. Metadata matched for all 78 pairs at 26 stops. The tour marked 23 stops changed. The combined sheet preserves all three change pages. The camera can see distant doors while the centre is occupied by a roof. Inspection of the largest differences at KLADWTWN 17467 and 23481 and KLAMALL 23145 and 27886 shows door panels in the frame. This is a selected tour, not a full-world regression.

Release CTest passed 39/39 and the exporter suite passed 201/201. Median frame times from the logged flight windows in milliseconds were 20.59 to 22.44 on BROKEN1, 19.48 to 19.26 on KLAMALL and 12.35 to 11.01 on SFSHUTL1. These are short capture runs with other checks active. They cannot establish a speed change. No per-frame map search was added. Main owns the full paired regression and independent review.
