# 276 - chain-link fences show what is behind them

## Root cause

The Den's chain-link fences (denbus1; fence01/04/15/18, art indices 334,
337, 348, 351) stood as solid black walls with bright specks. The wire
draws fine; the MESH HOLES were black. Cause: task 115's anti-sparkle fill
(`props.fill_holes`) runs on every wall face and fills the art's enclosed
transparent texels with the edge colours - the fence's mesh holes are
exactly such texels, so the see-through holes turned into a black plane.

## The fix

`vendor/fp/scene.py mesh_face()`: a face whose picture is mostly
see-through (the fence FRMs measure 42-58% opaque; a solid wall's picture
is 90%+ opaque) is a mesh and keeps its holes - the alpha cut-out shows
what is behind, and the wire keeps its colour. Solid walls fill exactly as
115 built it. `tools/scene_export/test_mesh_face.py` pins the two classes
and the threshold between them.

## Maps that use this fence art (by art id)

fence01 (334), fence04 (337), fence15 (348), fence18 (351): 30 maps -
abbasem, abbey, denbus1, denbus2, denres1, depolv1, geckjunk, klamall,
mbclose, modinn, navarro, ncr1, ncrent, newr1, newr2, newr3, newrba,
newrcs, newrst, raiders1, raiders2, redment, redwame, sfchina, sfsheng,
sftanker, slvcamp, vctycocl, vctyctyd, vctydwtn. Every one changes with
the rule (their scenes rebuild).

## Evidence

denbus1 at the fences (hex 14532), before (left) | after (right):
- denbus1-fence-game-camera.jpg: the game camera. Before: black walls with
  specks. After: the mesh is see-through - the ground, the truck and the
  concrete pad show through the holes; the wire keeps its colour.
- denbus1-fence-turned-view.jpg: one turned view, the same verdict; the
  diamond mesh reads as a mesh.

The captures: the same build, the same camera (`-ViewTile 14532`, and
`-Turn 2` for the turned pair); the only difference is the scene cache:
before = the exporter without the gate (the 273 worktree's unmodified
scene.py), after = this branch's.

## Checks

- tools/scene_export/test_mesh_face.py: 4 tests.
- scene_export suite: 152/152.
- The fence arts' faces keep their holes: the denbus1 atlas pages measure
  53.9%/55.8% transparent texels (the holes; before the fix they filled).

## Follow-up: keep the mesh upright in a turned camera

The holes fix is unrelated to a second issue: a broad horizontal wall
cap reprojected the mesh art beside the fence when the camera turned.
On stock KLAMALL at hex 27336, removing the whole row's horizontal
triangles in a disposable diagnostic cache removed the ribbons. Removing
the nearby rear faces alone did not. The exporter now treats open stock
fence01 through fence23 as an upright plane in the free camera. It
retains the original front geometry for the fixed game camera and does
not change solid replacements or non-fence faces.

[Native before and after](planar-native-before-after.jpg) uses the same
exact game (94f5b988d) with fresh matched caches that differ only in wall
geometry and its manifest. The fixed camera was pixel-identical in The Den
and Klamath; at the NCR entrance three fence-edge pixels changed at one
screen column. The turned camera removed the false slabs in Klamath and
at the NCR entrance while retaining transparent wire; The Den was an
unchanged control.

The mandatory fly comparison covered 12 stock elevation-zero spots
and three turns per side (72 images). [Changes](planar-fly-changed.jpg),
[continuation](planar-fly-changed-2.jpg) and
[difference audit](planar-fly-difference-audit.jpg) show that the flagged
nearby building viewpoints changed where their frames include fences,
not on the roofs. This is a representative check, not a claim that all
30 mapped locations were played. The full exporter suite passed 158/158.

## Thirty-map survey

The survey uses the FID's wall type and low 12 bits to enumerate the four
arts in every authored map elevation. [Map inventory](map-inventory.csv)
records the resolved map resource and the number of placements for each
art. A zero means the map was read and contained no placement of that art.
Blank counts mean the map resource was absent. Stock data has no ABBASEM,
ABBEY, SFSHENG or SLVCAMP map and no target art on NEWR1 or RAIDERS1. The
English RPU archive supplies all six cases. The survey uses an isolated
test copy containing the stock DATs and `rpu.dat` as its only mod. All four
wall FRMs resolve to the stock `master.dat` in this fixture. Their first
frames are 58.43% opaque (334), 48.59% (337), 42.06% (348), and 56.63% (351).

For the before/after comparison, the current exporter creates the open
cache once. The disposable filled control changes the target sprites'
enclosed alpha with the existing `props.fill_holes` function. The hidden
control clears target alpha to show the background. The tagged control
recolours wire texels to identify the displayed art by FID. The engine,
map, camera, original opaque texels in the filled control, and wall
geometry are matched. [Cache hashes](caches.csv) identify the actual
1.14.0 exports and confirm identical version 5 `walls.bin` across all
four sides. The two historical DENBUS1 pairs above are the original
reproduction. The survey controls isolate the alpha effect on current
geometry, with the upright turned mesh from #583 in place.

To reproduce a view, copy the test config, stock DATs and English RPU
archive to a private game directory, list only `rpu.dat` in its
`mods/mods_order.txt`, and build Release. Use the map, elevation, camera
hex and yaw in the survey; for each elevation containing a target placement, run the current
exporter into `$proof/open` and prepare the controls with the survey
script. The script checks the source cache against the supplied game
root before making any controls. Keep the archives and the output cache outside tracked files.

```powershell
py -3 tools/scene_export/export.py --game-root $game --map abbasem --elevation 0 --cache-root "$proof/open"
# Repeat the previous command for each survey elevation before preparing the controls.
py -3 runs/276-chain-link-fences-see-through/survey.py $game $proof --cache "$proof/open"
$env:F2CE_NO_EGG = '1'
& ./tools/dev-snapshot.ps1 -GameRoot $game -SceneCache "$proof/open" -TestDirectory "$proof/test" `
  -Map abbasem -Elevation 0 -ViewTile 17681 -Tour 'abbasem:0:17681,abbasem:0:17681:-1:25:12' `
  -Still -ScreenWidth 1280 -ScreenHeight 960 -Scale 2 -CaptureConsole -OutputDirectory "$proof/shots/open"
```

Repeat the snapshot command for the other three caches with separate
output directories. The first frame starts the background run. The two
tour frames carry the level and camera hex for the game view and the
scripted orbit. The crop coordinates are physical pixels in those frames.
The egg is switched off for these captures to isolate the mesh alpha.

The measurement projects the target FID's owned sidecar triangles, so a
crop can name the **visible fence tile** separately from the camera hex.
A counted wire pixel takes the tag colour, changes when the mesh is hidden,
and stays within 2/255 per channel of the same pixel in the filled view.
A counted hole pixel sits near that wire, differs from the filled control,
and agrees with the hidden control within 2/255. A crop requires at least
60 wire pixels and 50 hole pixels in the same projected piece of fence.
The hole pixels must either show at least eight distinct background colours
or have at least 50 pixels differ from the fill by 12/255 in a channel. The
SFTANKER deck behind fence01 at hex 17089 has five shades in the game
crop. All 402 measured hole pixels differ from the fill by 16/255 or
more. Substituting the open frame for any of the
control frames makes that part of the DENBUS1 check fail.

The current `walls.bin` controls contain 328 turned triangles for the four
art IDs in DENBUS1, 150 in KLAMALL, and 219 in NCRENT. Every one has vertical
extent. The KLAMALL object table includes the original ribbon report's
hex 27336 with the target art. This checks the retained upright geometry
directly in addition to the capture pairs.

The only RPU NEWR1 fence01 sits at e0 hex 31161, outside the same authored
clip plane in both cameras. Projecting all owned sidecar triangles against
that plane puts the best vertex at signed distance -0.70 in the game pass
(two triangles) and -0.65 in the turned pass (eight triangles). None of
this art reaches the visible map. The two game captures and their turned
views therefore provide no fence crop for this placement.

## Survey results

The isolated fixture contains 96 map and art combinations on
30 maps. 94 combinations have evidence from both cameras on the
same actual fence segment across 28 fully
covered maps. [Coverage](coverage.csv) gives camera and hero hexes, the
visible segment hex, crop rectangle and hashes of the four corresponding
PNG frames. Before and after are paired at each camera position in the
labelled sheets ([survey-01](survey-01.jpg), [survey-02](survey-02.jpg), [survey-03](survey-03.jpg), [survey-04](survey-04.jpg)). An absent crop indicates an unproven view.
The earlier DENBUS1 comparison pairs remain available above.

The first survey used the game view and a scripted orbit. The second
used a closer orbit where both sides were not yet visible. For the roofed
New Reno and Slaver Camp positions, the dev fixture places the hero in
an adjacent interior hex and the game applies its normal roof visibility.
The NAVARRO fence18 control at hex 26079 uses the native camera rotation
override of -8 degrees for its turned crop.

The two blocked fence placements are detailed in
[unresolved attempts](unresolved-attempts.csv). NEWR1 fence01 is the
clip-plane case above. SFSHENG fence01 is present at e1 hexes 18103 and
18111. A direct frozen start at e1, a frozen tour following a warm e0
start, and a live tour following the same e0 start reached the 30-second
step watchdog without a valid e1 frame. The live run reported an e0
scene with the preview available before it timed out.

## Windows regression

Windows Release and the full CTest repeat passed (39/39). The first
CTest run hit a transient launcher voice-choice fixture failure and the
targeted rerun passed. A cold DENBUS1 launch recorded the #273 wait
presentation and then the 3D scene after generating a 1.14.0 cache.

The renderer and exporter used for the run are from integration commit
`a063a7a5ff9effe173ee52704de22c7c79f677be` with the exact code tree from
`33e57941e1f710209cd12e8faed96fff1950b348`. The Windows executable SHA-256
was `88225f40483a5ab76f22169dc546f5eb0d2440b42882c4025147ac7ef3a1017b`.
The English RPU archive SHA-256 was
`27db830e0fb67d02b60e166e2acb772a92292f5f4dd88f733b740b406a0864ee`.
The fixture read the stock master archive with SHA-256
`9b096d3035edafd4077deeb8ee7877a803b9db98497aa4596624b5c058a84711`.

[Regression results](regression.csv) list every manifest spot. 2
references matched, 152 exceeded tolerance, and 0 could not be
compared. The three e1 spots without a stock floor use the isolated RPU
fixture. The checked-in KLAMALL reference uses RPU's authored clip planes.
The stock capture uses the floor fallback. A separate KLAMALL capture
with the matching RPU clip still exceeds the repository tolerance
(12,692 pixels). At all 9 independently recaptured red spots,
the exact main executable produced zero different RGBA pixels versus the
PR executable on the same fixture and fresh cache.
