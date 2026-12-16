# 338. Recurring seating

## Review corrections on 90f2d223a

[Lighting](lights.jpg) and [complete rows](rows.jpg) compare the original
PR build on the left with the revised build on the right. Each pair
uses the same camera, light, scale and crop. All measurements in this
section compare these two builds unless indicated.

- Previous code 085c510ebf8159ea5c387348bec29d3b9bcb9b4b, exporter 1.23.0.
  Release SHA-256
  b21547de74c558c7a342b5e622633cafa52b8d5909692377311d1f6034f1bdf6.
- Revised code 90f2d223a3348ac0c25ec31080d254da601992e5, exporter 1.23.1.
  Release SHA-256
  51f97869ce2d20cca4edcb7b981ada9660360368413df9faea0bc25d3602cd3c.
  Exporter tests 215/215. CTest passed 39/39 on the full rerun. On
  the first run launcher_text_ui_tests could not remove a temporary
  lock file on Windows.

### Mesh and light checks

Baked format 9 adds a local lighting bit for the exported seat meshes.
The loader checks the wall table before applying the bit. It keeps
the shadow flag separate. Other flight-only solids keep their old
lighting. The old Flat card of char03 still yields only to a mesh
owned by the same object in flight.

Exported all elevations of ABBEY, ARTEMPLE, BROKEN1, DENBUS1,
DEPOLVA, EPAMAIN2, GECKPWPL, GECKSETL, KLACANYN, KLADWTWN, KLAGRAZ,
KLAMALL, KLARATCV, KLATOXCV, KLATRAP, MBCLOSE, MODINN, MODMAIN,
SFELRONB, SFSUB and VAULT15. Read baked.bin and walls.bin independently.
Of 35,125 baked entries in 38 scenes, 625 had LOCAL_LIGHT. Every one
matched the placement list, tile, FID and expected flight triangle
count. They cover all 63 variants, including 228 hidden boards, ten
hidden panels, 180 objects with separate regular and flight triangles
and 99 sharing a hex with another object. Categories overlap. No
orphan flags. The modes were 444 FlySkip, 180 Skip and one Flat.
In the 36 scenes with previous exports, clearing that bit reproduced
the previous object modes. Per-object triangle counts by camera
also matched, including 23,223 non-seat rows, 276 of them flight-only.

For all 2,854 placed views, read each installed map and FRM, reconstruct
the ground anchors with instance offsets and compare horizontal bounds
of the actual component vertices in pairs on each elevation. This is a
geometry check outside the renderer. It found 47 positive-area overlaps
before and zero after. The old counts were 27 char05, 15 pue01, one
necpew1, one tempsf04 and three mixed pairs. The layout narrows 41
couch sections, 32 pews and two stone benches. Each keeps its centre
and leaves half a 64th of a square at the nearest joint. On KLADWTWN
18273, 18473 and 18673 that changes the width from 54 to 31.5 for a
spacing of 32. The two chairs on MODINN 20502 (e0 and e1) had identical
centres. These pairs and the close pair on MBCLOSE 24286 and 24486
split their displacement equally in flight. Logical positions stay put.
This check concerns seat-to-seat overlaps only.

### Revised captures

Run the isolated dev snapshot at 1536 by 960 with Still,
SkipScriptBlocking and Tour. All entries below are e0, each shot at
ambient 16384 and again at 65536. The stop fields after each tile give
solo radius, turn in degrees and distance. Discard startup frames.

| Map | Tour stops |
| --- | --- |
| KLADWTWN | 18473:1:-42/48/138:4.8, 18473:2:-12:5, 18515:0:48/138:3, 14087:0:48:3, 20937:0:48:3 |
| BROKEN1 | 15448:0:48:3, 15448:2:-42:4.6, 13853:0:48:3 |
| DENBUS1 | 21503:0:48:3, 21503:2:138:4.6, 26958:0:48:6 |
| MODINN | 20502:0:-42/48:3.5, 20502:1:138:4.6 |
| MBCLOSE | 24286:1:-42/48:4 |
| ARTEMPLE | 20100:0:48:3, 20100:2:-42:5 |
| EPAMAIN2 | 26741:2:-42/48/138:5.8 |
| SFELRONB | 10310:2:48/138:5.8 |

Checked metadata and RGB pixels on 52 matched pairs. At low ambient
20 of 26 changed. At full ambient 14 of 26 changed, all on maps with
resized or separated seats in view. The six controls per light level
matched exactly, including the crate, two stove views, a car and two
ARTEMPLE views. The six lighting-only views matched at full ambient.
In dim light the mean 8-bit luma over pixels that changed at +48
fell from 54.50 to 36.89 for char03 and from 52.00 to 24.85 for
chr5000. The ss109 near a warm light changed hue while retaining
almost the same luma (69.13 to 69.20). MBCLOSE is partly obscured by
rocks. The pew rows are easier to see at full light. Furniture shadow
work is separate.

### Camera and click checks after revision

At KLADWTWN/e0 18515, the regular and Classic images matched both the
previous PR and main pixel for pixel. The regular angle includes a wall
in front of the target, so it verifies the camera and occlusion only.

Used the game's existing click probe on KLADWTWN/e0 at 1536 by 960,
ambient 65536. It checks critters and then clicks a floor hex four steps
southeast of the supplied hero tile. At view 18515 the probe reported
five critters hit, two hidden and none missed. With the hero placed on
17715 it aimed at 18515, the cell of char03. The forced start coincides
with a wall. With the hero on 17915 it aimed at nearby 18715. At view
24678 and hero 25075 it aimed at 25875 and reported nine critters hit,
two hidden and none missed. In all three cases both builds returned
cursor tile -1 and the hero stayed put. The logs agreed except for
transient busy frames on the first run. This exercise does not prove
movement or a direct object pick on the chair. Picking was unchanged.

### Revised tour and timing

[Standard tour against main](changed.jpg). Repeated the same three-map
selection and turns described below with build/seat-rev. The stamped
main captures were reused and all 36 revised views were fresh. Six
KLAMALL views and eight MODMAIN views differed from main, at the same
seven spots. ARTEMPLE matched main. Compared directly against the
previous PR frames, all 36 matched exactly. These wide views do not
exercise the specific dim-room and seating-row cases above.

Repeated the BROKEN1 frame log procedure below for the two PR builds.
The previous and revised sets of 240 frames averaged 16.411 and
16.370 ms. The p95 values were 17.322 and 17.306 ms. Maxima were
18.930 and 17.993 ms. System CPU load was 81% and 83.5%, respectively.
This noisy pair cannot establish a performance improvement or regression.

## Initial implementation evidence on 085c510eb

The remaining comparisons below predate the review corrections.
They compare 5c65b3770 with 085c510eb.

[Chairs](chairs.jpg) and [benches, booths and couches](benches.jpg)
show matched crops at -42 and +138 degrees. Each angle has its own
before and after pair. [Eight additional variants](profiles.jpg) use the
new build at -42 and +48. The original standard tour is summarized below.

### Scope and rule

Count one placement per map, elevation and map-file serial, including
repeated art. Count each static scenery FRM used at least twice as one
variant. The installed Restoration Project census of 270 elevations
contains 2,854 such seats on 140 elevations of 97 maps. There are
2,304 chairs, 267 couches, 196 pews and 87 stone benches. There was no
separate Stool category. Pedestal and swivel seats are among Chair.
The single chair8, president's chair, throne and electric chair stay
out. The command station includes a console. Gym equipment and
workbenches are separate objects.

The [placement list](placements.csv) gives the original serial, hex,
art and input to the conversion. Across 63 variants, a profile names
the expected frame dimensions, front, ground contact and one of 15
shared shapes. The anchor includes the FRM offsets and the instance's
pixel offset. Seat-local dimensions drive the closed parts including rails,
posts, individual feet or base, cushion, arms and back as appropriate.
Each exposed face samples the original art. Hidden faces reuse the
opposing side. The material extends painted pixels to the edges of
the components. It leaves real openings between components. The
wooden slats exclude the blue-black outline of the cutout from their
wood surface.

The game camera retains the previous cards, panels and fitted solids.
The flight batches carry the original tile and FID for picking and
occlusion. Blocking and map data are unchanged. An old solid's
projections are retained only for the game camera. A panel that
supplied an anonymous box also retains the link to any copy trimmed
against a neighbour. This prevents either the sheet or its fitted
box from standing behind a new pew.

### Coverage checks

Read the installed maps and their FRMs. Run SceneBuilder.build_tiles
and build_objects on elevations containing the selected art, without
writing full scene caches. The first pass found 2,819 boards including
previously fitted boxes, 19 thin panels, two explicit flat seats and
14 inferred floor pictures. All 19 panels got seat geometry, including
the ten bspew instances. The two SFSUB/e1 seats retain their map FLAT
flag, which keeps the regular camera flat even with a flight skip.

The 14 inferred cases are char03. The paint-order fit put them on
the ground without a map FLAT flag. Rechecked the affected elevations
after adding this path. All 2,854 placements now select a shape.
Selection alone cannot establish visual quality or the project's
overall coverage percentage.

On KLADWTWN/e0 tile 18515 the only object is char03, serial 2042.
It was decal 707, absent from flyDecals, boards, panels and the wall
triangle table. The old turned view showed only a floor picture.
The regular view still needs the baked Flat mode. The loader now
resolves once, when loading the map, whether a Flat entry has a
matching object row whose vertices are exclusively for flight. Only
then does that card yield to its geometry in flight. No file format
change or extra per-frame object lookup is required.

The 27 paired exports contain 6,079 baseline Flat entries. None had
an exclusive flight mesh. In 30 new exports only that KLADWTWN seat
qualified among 6,564 Flat entries. The two SFSUB entries now have
a flight skip. Read the actual wall batches and baked modes. Check
the exact triangle count per seat, one floor minimum at zero,
positive height and matching tile and FID. This passed at 405
placements covering all 63 FRMs. Unit tests check closed components,
outward winding, UV bounds, retained regular geometry, material fills
and the relationship between panels and cut copies.

### Reproduction

- Base 5c65b3770235c041e87c7b718c424b4c0da041e0, exporter 1.22.0.
  Verified roof survey binary, SHA-256
  f9b95bf397c68a791128bb119a9bb387d57c9c913b0dcaca90a663a07ee462f4.
- Code 085c510ebf8159ea5c387348bec29d3b9bcb9b4b, exporter 1.23.0.
  Release SHA-256
  b21547de74c558c7a342b5e622633cafa52b8d5909692377311d1f6034f1bdf6.
  CTest 39/39 and exporter tests 213/213.
- Separate scene caches for BROKEN1, ABBEY, DEPOLVA, DENBUS1,
  MODMAIN, SFSUB, ARTEMPLE and the Klamath group. Additional profiles
  on GECKSETL/e0, VAULT15/e2 and GECKPWPL/e0.
- Run the isolated dev snapshot with the RP game root, Still,
  SkipScriptBlocking, Ambient 65536, 1536 by 960, scale 2. In Tour,
  each tile below uses solo radius 0 at -42, +48 and +138 degrees
  from distance 3. On each first tile except ARTEMPLE also use
  radius -1 at +35 and -40 from distance 6. Exclude the startup
  image. The ordinary and Classic checks use the first tile on
  rows marked yes.

| Map and elevation | Tiles | Regular and Classic |
| --- | --- | --- |
| BROKEN1/e0 | 20888, 15448, 20494, 16474 | yes |
| ABBEY/e0 | 18523, 27718, 25749, 17540, 16106 | yes |
| ABBEY/e2 | 17151 | |
| DEPOLVA/e1 | 27094 | |
| DENBUS1/e0 | 21503, 16705 | yes |
| KLADWTWN/e0 | 18515 | yes |
| MODMAIN/e0 | 20906 | |
| ARTEMPLE/e0 | 20100 | yes |

All ten regular and Classic pairs matched exactly. In flight 58 of
62 pairs differed. All 45 isolated seat pairs changed. The three
ARTEMPLE control pairs and the wider DENBUS1 -40 shot matched.
The wide cameras can be above the roof. The isolated views show
the furniture itself. DENBUS1 checks the shapes away from the
initial BROKEN1 and ABBEY sites. Grass shares the GECKSETL tile
with bvs01, so the sheet uses VAULT15/e2 tile 17697 instead.

The click probe logs matched the baseline on both BROKEN1/e0
(view 15448, hero 15450) and KLADWTWN/e0 (view 24678, hero 25075).
KLADWTWN found ten critters, two hidden, zero missed. Both runs
on each map stopped at the inside walk control because the hero stayed
on the start tile. This does not demonstrate movement or a direct
click on each chair.

Material and shape limits remain. The images have a single small
painted view, so the opposite side and undersides are estimates.
Large close-ups expose the coarse texture, especially the swivel
frames and damaged lounge chairs. The shapes simplify upholstery,
round base rims and torn trim. Review individual rooms for nearby
furniture, clutter and wall intersections. Owner fly-through pending.

### Standard tour

Run tools/tour/tour.py with --maps klamall,modmain,artemple and
--reuse against the matching before and after trees. At -45, 0
and +45 degrees the 12 spots yielded 36 pairs. Seven spots met the
change threshold. KLAMALL/e0 changed at 21700, 23145, 27886 and
28493. MODMAIN/e0 changed at 23333, 19333 and 21333. Neither
ARTEMPLE/e0 spot met the threshold. Some views show roofs and
ground shadows. Use the dedicated pairs above to inspect seats.
The unrestricted tour stopped at an unexported NEWR1. These counts
cover only the three named maps. Full regression remains with Main.

### Frame timing

Run dev-snapshot.ps1 with frame_log=1 and no Still on BROKEN1/e0,
view 15448, hero 15450. Use flight turn 38, pitch 42, distance 6,
lift 0.5, ambient 65536, 1536 by 960 and hold for eight seconds.
Take the last 240 positive frame times after the last load on each
build. The CPU column averages four system samples before launch.

| Release | Mean ms | p95 ms | Max ms | CPU |
| --- | ---: | ---: | ---: | ---: |
| Base | 16.387 | 17.309 | 17.975 | 43.25% |
| Seats | 16.437 | 17.360 | 18.281 | 59.50% |

Both runs exceeded 30% background load. This pair cannot resolve
the performance cost of the change.
