# 338. Floor contact under flight seating

## Review correction on c94b5ada9662c3d9e817a46ab0f423844c140046

[Sunlit scene with the beam assembly and chairs](composite.jpg).
BROKEN1 e0, tile 19496, +138 degrees. Main is on the left, the
initial contact build in the middle and the fix on the right.
The floor mask was replacing the composite verdict texture on unit 11.
Resetting the floor rectangle did not restore the verdicts for subsequent
draws. Floor contact now uses unit 12 throughout.

Release SHA-256
d80483d03bf28aad65bb5e28b045c2e0174941c4015d8b2d1f42e2a2a52a29e4.
The corrected captures report c94b5ada9. The first incremental link
still reported the prior revision. Rebuilt the four object files that
read the version header and repeated both capture sequences on the
final executable. The first CTest run on the intermediate link failed
launcher_text_ui_tests with an empty voice list in both languages.
The launcher lock tests passed. The final Release build passed the full
CTest suite, 40/40 including launcher_text_ui_tests. No launcher files
were changed.

Use the same cache, main and initial flight executables listed below.
Capture all three builds on BROKEN1 e0, Still, SkipScriptBlocking,
1536 by 960, scale 2, ambient 65536, SunShadows, Hour 12. No initial
Solo. Each list follows the regular view. Tour stops are tile, radius,
turn and distance.

- ViewTile 11877, HeroTile 11879. Use 11877:-1:0/48:7,
  11877:14:0:7, 11702:18:-42:7, 18684:15:0:6 and 14740:8:48:5.
- ViewTile 19887, HeroTile 19889. Use 19887:18:48/138:8 and
  19496:10:0/138:6.

Across ten flight views, 316,882 pixels brightened incorrectly in the
initial build. Every one matched main after the fix. The 16,758
darkened floor pixels stayed identical to the initial build. The two
regular views matched across all three builds. In the illustrated
view, 62,725 pixels recovered their original shade and 2,331 floor
pixels kept the new contact. The corrected build had no brighter
pixels than main.

## Initial checks on 077f3adc7

The following sheets, tour, broad comparisons and timing predate the
texture unit correction. The focused checks above cover the final build.

[SS112 in the Abbey](ss112.jpg) shows the original painted card in the
ordinary game camera, then the same flight view before and after the
floor change. The left column uses a nearest-neighbour enlargement.
The last row uses a solo card at noon for reference and the full room
for both flight views. [Other chairs](chairs.jpg) compares the padded
chair in BROKEN1 and the swivel chair in DENBUS1. [Fitted seating](rows.jpg)
includes the separated chairs, shortened couch sections, a booth,
pews, stone and another slatted chair.

## What changes

The exporter strips detected floor paint before mapping the furniture.
The installed art has a non-empty painted_shadow mask in 26 of 63 FRMs.
This detector can also pick up dark outlines. The blue floor_shade
channel in light.png belongs to the donor viewer. CE uses its own
light map, and the sun caster pass generally skips short furniture.

At load time the renderer takes only the fitted LocalInFlight meshes.
The widest low horizontal face shades the area below the seat. Solid
feet and plinths add a tighter contact. The sixteen open boxes have
painted feet at the four bottom corners and no solid bottom. Their
corners get individual contacts. Everything uses world coordinates
after fitting, including the moved chairs and shortened rows.

The renderer clips the marks against nearby axis-aligned wall faces,
then stores the strongest coverage in one cropped R8 texture for this
elevation. It rebuilds with the wall batches, including changes of solo
radius. Only the flight floor samples the texture, in both direct and
baked lighting. The stronger of contact and solar attenuation wins.
Contact remains under local lights when sun shadows are off. The cache
format, picking, cards, furniture materials and geometry are unchanged.
The already dark vertical areas between some painted legs remain in
both images. Only the floor beneath the legs changes.

## Checks

Code 077f3adc7929d23ecd74bf9b75ff7476a7f21e89 against main 2098ea29d.
Release executable SHA-256 values:

- Main seating build supplied for comparison, embedded revision 225e7d52c.
  b7cce722b7507abfc8881db0e42f92500c628b2175207cf2db0222de58a1f1e9
- Floor contact.
  dc9fdaa5e382ced281d158852ac7e5b32723da6430daef3be94d7122f45a8d0c

Release, CTest 40/40 including floor_contact_tests, 218 exporter tests and
12 regression-tool tests. Checked the faces of all 63 profiles against the
installed art dimensions. Sixteen open profiles and 47 solid profiles
have floor contacts and a low cover. The placement list counts 1,267
open chairs and 1,587 other seats.

Exported the same 18 RP elevations on ten maps for both executables.
Decoded baked.bin and walls.bin. The 467 flagged objects matched the
placement list by map, elevation, tile and art. These include 238 open
and 229 solid instances of 51 profiles. MODINN 20502 had two distinct
ground centres 21.5/64 of a square apart. The plinth of the shortened
CHAR05 at KLADWTWN 18473 measured 25.5/64 across.

Replayed the exported lower faces and wall planes through the mask
builder, once with walls and once without, per object. Clipping removed
5,720 texels across 60 objects, leaving every object with some contact.
No nonzero texel centre fell beyond a tested wall plane within its span.
This checks the renderer's axis-aligned wall faces, not arbitrary
oblique geometry. Peak cropped mask size was 3,789,450 bytes.

## Reproduction

Use dev-snapshot.ps1 with the isolated RP game root, explicit executable,
the shared export, Still, SkipScriptBlocking, 1536 by 960, scale 2, e0.
Start on the first tile of each row with Solo 0. Capture the ordinary
view first and use Tour for the following views. Stops give tile, solo
radius, turn in degrees and distance. A radius of -1 keeps the prior
selection. In a new run without Solo it shows the room.

| Map | Full ambient 65536 |
| --- | --- |
| ABBEY | 27718:0:0/-42/48/138/180:3, 27718:2:-42:4.5, 18523:0:0/138:3, 27718:-1:48:4 |
| BROKEN1 | 15448:0:0/48:3, 15448:2:-42:4.6, 20888:0:138:3, 13853:0:48:3, 15448:-1:-42:4.6 |
| DENBUS1 | 21503:0:0/48/138:3, 21503:2:-42:4.6, 26958:0:48:6, 21503:-1:48:4.6 |
| KLADWTWN | 18473:1:-42/48/138:4.8, 18515:0:48/138:3, 14087:0:48:3, 18473:-1:48:4.8 |
| MODINN | 20502:0:-42/48:3.5, 20502:1:138:4.6, 20502:-1:48:4 |
| EPAMAIN2 | 26741:2:-42/48/138:5.8 |
| SFELRONB | 10310:2:48/138:5.8 |
| ARTEMPLE | 20100:0:48:3, 20100:2:-42:5 |

Use the first three stops in each of the first four rows at ambient
16384. Use the first and last stops on ABBEY, BROKEN1, DENBUS1 and
MODINN with SunShadows and Hour 12. On ABBEY with HeroTile 27722
also use 27718:-1:0/-42/48:3 with the noon sun, no startup Solo.
Both room logs show the shadow pass with 45,579 wall and 3,984 roof
vertices. For a wall with measured clipping use BROKEN1 13331,
HeroTile 13731, no Solo, ambient 65536 and stops 13331:-1:0:3,
13331:-1:-42/48/138:3.5. Run Classic on the first tile of the first three rows both
at the normal spawn and with HeroTile set to the view tile plus four.
Roofs or foreground objects can obscure this target in Classic.
The isolated ordinary view makes its original art visible.

At ABBEY 27718 and turn 0 the full-light solo difference covers
9,725 pixels within x 659 to 881 and y 442 to 535. Their mean luma
fell from 44.74 to 33.41 on the 8-bit scale. At noon with sun shadows
only 1,311 pixels changed in the solo view, and 1,310 in the room.
The camera metadata reports the fixed preview camera even during Tour.
The ordered tour stops and visible changes of perspective identify
the flight turns.

[Pixel counts](metrics.csv) cover 90 matched pairs on eight maps.
Matched the map, elevation, tile, resolution, camera metadata, lighting,
wall triangle count and both executable hashes. All 18 ordinary and
six Classic pairs matched pixel for pixel. Of 66 flight pairs, 57
darkened and none brightened. Nine were unchanged. They include the
stove, car, crate, two ARTEMPLE views, three recentered views retaining
the previous control's solo filter, and the +138 BROKEN1 wall view
outside the building. The other three BROKEN1 wall views show contact
beneath the chairs. The -1 stops after a solo selection retain that filter.
Only the separate ABBEY and BROKEN1 room runs start without Solo.

## Tour and frame time

[Standard fly tour](changed.jpg) with tools/tour/tour.py --before
build/base --after build/shadow --maps klamall,modmain,artemple
--reuse. Both local test roots used the same scene cache and game
resources. All 36 pairs were fresh. Checked the stamps against both
executables and matched the stops and scene hashes. Six of twelve
spots changed across 11 pairs. They were KLAMALL 23145, 27886, 28493
and MODMAIN 23333, 19333, 21333. No brightened pixels. The differences
are often near the edge outside the tour sheet's central crops. Checked
the changed regions in the full source frames. The close-up sheets above
show the floor contacts more clearly. All ARTEMPLE frames matched.

On BROKEN1 e0 use ViewTile 15448, HeroTile 15450, flight turn 38,
pitch 42, distance 6 and lift 0.5. Use ambient 65536, 1536 by 960,
scale 2, SkipScriptBlocking, frame_log=1, no Still, hold eight seconds.
Take the last 240 positive frame times after the last load in each CSV.

| Run | Mean ms | p95 ms | Max ms | CPU |
| --- | ---: | ---: | ---: | ---: |
| Before | 16.473 | 17.333 | 18.303 | 30.50% |
| After | 16.438 | 17.399 | 18.914 | 31.25% |
| Before repeat | 16.448 | 17.346 | 17.915 | 68.75% |
| After repeat | 16.405 | 17.409 | 18.919 | 73.75% |

The first pair used four total processor time samples. The repeat
used the project metric, four Win32_Processor LoadPercentage samples.
Both pairs exceeded 30% background load. Neither measures the cost
reliably. This is a static camera sample, not a motion or flicker test.
The full pixel regression, independent review and visual acceptance are
separate.
