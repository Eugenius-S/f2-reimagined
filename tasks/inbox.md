# Inbox: the owner's finds

- 2026-11-15 (-> 293-304, tooling follow-up to 183/188/220/225/242/248/249/252 and geometry re-walks 279-282) The owner asked for more bounded GLM work. Source inspection found gaps in cache completeness and publication, JSON rule fingerprints, reused tour validation, packaged-export smoke coverage, tool-test discovery, wide-art validation, board metadata checks, snapshot output ownership, RP failure summaries, tour coverage reporting and the exporter guide. These tasks verify the stated gaps without assuming a game bug cause. Existing 288 and 290 are suggested for GLM; 271 waits for 290. The installer sequence 287, 289, 292 remains one executor's separate batch.

What the owner notices and sends in chat goes here first, one line each: the
date, what is wrong, where (map, hex, turn), the picture in `runs/inbox/`.
A find is not urgent unless the owner says "now". Every line ends in one
state, marked after its date: `(-> NNN)` folded into an open task or batch,
or its own new task; `(done: ...)` settled, with the task or commit. Fold
first: a new task only when no open task or batch fits (AGENTS.md, Tasks).

- 2026-10-21 (-> 145, the map edge batch) The 3D scene cuts the map edge farther out than the original
  game (kladwtwn, the bottom edge by the cornfield): the game cuts closer, so
  the wall there would stick out past the edge
  (`runs/inbox/2026-10-21-map-edge-cut.webp`, the red line is where the
  original cuts). Not now. First screenshot the exit zones of the original
  maps to learn where the game cuts a map, then fit the clean edges (016)
  to that.
- 2026-10-21 (-> 183 step 3, the dev tools batch) Dev mode: teleport the hero to any spot of any map (map,
  elevation, hex), and let an agent do it in the owner's running game on the
  owner's word in chat (for example a command file the game watches). Start
  options exist (`--dev-map`, `--dev-elevation`, a view hex); a jump inside a
  running game does not. Not now.
- 2026-10-21 (-> 183 step 4, the dev tools batch) The dev panel's floor change put the hero inside the rock on
  the lowest floor of the toxic caves (klatoxcv elevation 2). The hex check
  (`docs/p1-devtools.md`, "Tile choice on a floor change") looks at the floor
  tile and blockers within 4 hexes, not at whether the hero can walk out.
  Belongs with the teleport line above: pick a hex the hero can walk from (a
  path to the map's entrance or to a few hexes around), or let the owner name
  the hex.
- 2026-10-24 (-> 111) No glows in the owner's live Klamath run. 022 is in main and
  050 (the wide halo) merged on 2026-10-25; Klamath screens are dead art, but
  the burning barrels should glow. Look again in the next build before
  calling it art.
- 2026-10-25 (task 075) The 3D furniture looks gone in the owner's live game: the
  bathhouse shelves read flat (`runs/inbox/2026-10-25-bathhouse-shelves-flat.png`,
  `2026-10-25-bathhouse-interior.png`), though glm's eval shots had them in
  3D; the stove the owner sent glm the day before belongs here too. First
  check whether the owner's build or cache lost the solids (040, 039), or
  whether these things were never covered. Not now.
- 2026-10-25 (task 075) A table in the bathhouse sticks through its walls
  (`runs/inbox/2026-10-25-bathhouse-interior.png`). Not now.
- 2026-10-25 (task 076; 04, 07's holes and 09 in 075; 03, 08, 10 in 081) The owner's live
  review after 071 round 4 and 072
  (`runs/inbox/2026-10-25-review2-01..12.png`). The owner's verdict: fix
  the 3D-fication algorithm itself, no hand-made cases.
  - 01: the STOP corner still meets wrong.
  - 02: a corner of the dark building on the left: a striped strip of
    other material on the corner.
  - 03: a wall shows through another wall (the light patch in the middle
    of the dark wall).
  - 04: a stove fell out through a house wall, and the wall's texture is
    broken around it.
  - 05, 06: the corner of the dark house: a light striped strip down the
    corner.
  - 07: holes where the stove is; another corner with stripes.
  - 08: walls and triangular pieces stick out of the roofs in the 3D view.
  - 09: clothes lines stick out over the roof.
  - 10: a corner of the house is broken (an open door leaf and the
    corner's material).
- 2026-10-25 (-> 193, the UI text batch) Dialogue answer options: use a hanging indent. Keep bullet
  markers to the left of the text column, and align every wrapped continuation
  line with the first text character after the bullet, rather than with the
  bullet itself. The text should have a straight left edge independent of
  the markers. Not now; backlog only.
- 2026-10-25 (done: 081, the wall feet) A brick house corner in flight (owner's shot
  `runs/inbox/2026-10-25-corner-wall-floats.png`): the lower stretch of both
  walls near the corner is missing, so the brick bottom floats above the
  street, and a flat brown box (the corner core) stands under it alone; the
  bricks above also look see-through near the edge. Belongs to the corner
  work of 076/083 (`_corner_fits`, `_corner_core`) or to glm's build.
  Task 081: main shows the floating bottom too (wall pictures end above the
  floor); fixed there with feet. The see-through bricks were not seen on
  main; if they stay, they come from 082's `walls.cc` (PR #104).
- 2026-10-25 (done: 082, #104 `c05a0f34`, `shadow_density` and `sun_swing` in [3d]) Two sun options in the [3d] settings, after 082 lands (it
  rewrites `ce/src/scene/sun.cc`): (1) the darkness of building shadows as a
  slider (none on main or in PR #104 today); (2) how far the sun swings from
  overhead, default 30 degrees each way (morning -30, evening +30; this
  replaces 082's 15), adjustable by the player. The owner gave glm these
  instructions for 082 directly; check what 082 lands before cutting a task.
- 2026-10-26 (073, resolved in the 073 branch) The apparently dark
  monitr7 screen and inert slime pool were caused by the test fixture:
  it froze palette cycling, then restored unmapped _cmap entries as zeros.
  Correct cycle.cc rest-phase colors restore both glows. The final comparison
  also reframes an entire slime pool, rather than cropping its edge.
  No new emission marks or game-source repair was needed.
- 2026-10-25 (-> 194, alone: no open sky or light task, 142 and 153 are done) The owner, on the night look: at night nothing changes
  visually; there should be a moon of some kind (his words, for later: a
  moon light at night, presumably a dim cool directional like the sun
  line but weak).
- 2026-10-26 (task 099; found in 090) The point lights' wall normal in
  `sceneLighting` (uLightMode 2) takes `dFdx/dFdy(vWorld)` after the alpha
  `discard`; next to a discarded pixel NVIDIA gives zero derivatives and the
  normal turns NaN. 090 fixed it for the sun only; the same fix in the
  point lights changes 179 to 1155 px in the caves (klaratcv, klatoxcv),
  so it needs its own task with a look check there.
- 2026-10-27 (093 leftover 4, task 100) The owner reproduced the thing poking
  out of the bathhouse wall in the live 3D game:
  `runs/inbox/2026-10-27-shadow-leftover-4b-bathhouse.jpg`. A grey box
  sticks out of the bathhouse's west wall (the long wall facing the alley),
  a few hexes up from its south corner, the hero standing at that corner.
  Inside (`2026-10-27-shadow-leftover-4c-bathhouse-inside.jpg`, roof off) the
  owner names it: a table with junk on it inside the bathhouse, its picture
  crossing the wall. So it is a scene object, not the painted crates 093
  compared. From above (`-4d-bathhouse-top.jpg`, fly view) the junk is not on
  the table at all: the box, plate and cans sit against the alley wall, and
  two grey pipes lie outside it in the alley. The items are placed away from
  their table, through the wall.
- 2026-10-27 (task 102) Inside the bathhouse, roof off, in flight (owner's shot
  `runs/inbox/2026-10-27-bathhouse-inside-light-strips.jpg`): the inner face of
  the far wall shows vertical strips of bright specks, the window columns of the
  wall's outside picture lit as if daylight came through. The owner reads them
  as stray strips of light. Check what the inside face of a wall shows (its own
  art, a flat dark face, or the outside picture mirrored) against the original.
- 2026-10-27 (096) The bathhouse's south corner in the 3D view, roof off (owner's shot
  `runs/inbox/2026-10-27-bathhouse-corner-piece-gone.jpg`): the corner piece
  (the striped pillar seen at that corner in `2026-10-27-shadow-leftover-4b-bathhouse.jpg`)
  is gone; the corner is a plain grey box. The owner: the corner element fell off.
  In the isometric camera of the same 3D view the striped pillar is in place
  (owner's shot in chat, not on disk); only the turned perspective camera
  loses it. Likely 096's corner pieces.
- 2026-10-27 (096) A house corner from close by in flight (owner's shot in chat,
  not on disk): the shadow on one wall runs on past the corner onto the next
  face while the corner piece with its striped pillar stays lit. The owner: the
  shadow flowed round the corner, ignoring the corner piece. One more case of
  096's class; check it there once 096 lands.
- 2026-10-27 (task 101) Roof horns, fewer than before but still there (owner's shot
  `runs/inbox/2026-10-27-roof-horns.jpg`, flight over Klamath with the 095
  build): dark wall-top strips stand up through the big brick building's roof
  (a broken dashed line across it, a black triangle at its right edge) and
  through the roof left of the bathhouse. Walls poking above the roof they sit
  under; follow-up of the 081 roofs work.
- 2026-10-27 (task 103) The see-through halo round the hero is gone (owner's shot
  `runs/inbox/2026-10-27-hero-see-through-halo-gone.jpg`, the 095 build, inside
  the bathhouse by its south wall): the wall in front of the hero is drawn solid,
  with no cut-out round him. Find which change lost it (git bisect between the
  last build where the owner saw it and 095).
- 2026-10-27 (096) More corner shadows from the owner's live run: at Vic's
  house the shadow flows round the corner too
  (`runs/inbox/2026-10-27-vic-house-shadow-round-corner.jpg`), and the bottom-edge
  shot `runs/inbox/2026-10-27-bottom-edge-exit-zone.jpg` has a shadow flaw by the
  house (the owner did not mark which; compare it with the original view).
- 2026-10-27 (tasks 101-104) The owner's later shots in `runs/inbox/2026-10-27-*`:
  roof ends and fringe (101), walls from inside and holes (102), the halo on
  walls (103), the camera's bottom edge (104).
- (-> 129, the Klamath sweep) KLAGRAZ e0 still differs from the stored regression reference by 132 px; clean 098 baseline has the same deviation.
- 2026-10-27 (-> 128, the wide art batch) The 4:3 full-screen art (main menu, splash and loading screens,
  death and ending slides, the like) extended to 16:9 and 21:9. The owner's
  method, to extend the originals rather than replace them: regenerate the art
  wider from the original, downscale it to the game's pixel size, add dithering
  to match, then lay the untouched original over the middle with a small mask
  at its edges (a gradient to 0) so the original blends into the extension.
  Not now; a note only.
- 2026-10-27 (-> 173) A list of the unique objects that will need their own 3D model,
  because the generic wall, roof and box rules cannot shape them: the big
  stone head in Arroyo, the Vault City gate, the Reno signs, the vertibirds,
  and the like (other one-off landmarks, vehicles and large signs). Go
  through the maps and the prototypes once, name each object with its map and
  shot, and order them by how much a player sees them. Not now; a note only.
- 2026-10-28 The owner's live review on main `9705aca4`, Klamath
  (`runs/inbox/2026-10-28-*`): the STOP corner seam and a dark house's
  corner seam (110); the trough and the sandwich-board sign dark whole with
  no shadow on them, corner pieces shaded whole (109); the hero's cut-out
  only on roofs, not walls (103); no glow on the slime pools and no
  visible point lights in the toxic caves (111). The bottom stop (108)
  passed with no remarks.
- 2026-10-28 (done: 142, #204 `3bd28ea5`; 153, #219 `fd8329b4`) A sky in the 3D view (flight and turned camera), like the
  first-person port https://github.com/Apolotary/fallout2-first-person
  (`runs/inbox/2026-10-28-sky-reference.webp`: a dusk gradient sky above
  the walls instead of black). The owner: the 3D view looks better with
  it. Could follow the time of day (sun, night look). The donor's sky is one
  full-screen shader (`viewer/render.js`, `SKY_FS` and `MOODS`: horizon
  haze, a gradient to the zenith, the sun's glow, stars at night, two far
  mesa ridges), drawn first from the camera's ray. Not now; a note only.
- 2026-10-28 (task 114) The bathhouse's corner by its door
  (`runs/inbox/2026-10-28-bathhouse-corner-piece.png`): the grey thing on
  the wall left of the hero is not the corner; it is the thing in the wall
  that 100 did not fix.
- 2026-10-28 The owner's live review on main `ff5f4ed0`
  (`runs/inbox/2026-10-28-*`): the thing in the bathhouse wall still there
  (114); holes in the tub and inside buildings, fill by the edge colour
  (115, with 102); the stove flat and the lockers flat (116); the message
  window's last line cut (117); the hero's halo still missing (103, in
  work).
- 2026-10-28 (-> 097, the release goal the video serves) The owner's goal after M1, not for profit: a free release that
  installs from Steam onto the player's own bought Fallout 2 (Steam checks
  the base game, the mod reads its data), the way Enderal ships for Skyrim.
  Needs Bethesda's written consent for the Fallout IP; GOG (Fallout: London
  went out there for Fallout 4) is the other door. The owner's order: first
  a fully working game with most graphic bugs gone, a polished UI, the
  full-screen art extended to 21:9 (the 2026-10-27 line) and every landmark
  object remodelled (the 2026-10-27 unique-objects line); only then think
  about Steam. Before asking: a release build, the showcase video (097), a
  project page; tell the authors of fallout2-ce and of the donor (both
  Sustainable Use License) first.
- 2026-10-29 (done: 126) Main menu, Russian labels: on the owner's screenshot
  (`runs/inbox/2026-10-29-main-menu-russian-labels.jpg`), «ВСТУПЛЕНИЕ» and
  «НОВАЯ ИГРА» extend left over the red circular button in their rows. The
  owner says both labels do not fit on the buttons. Not now.
- 2026-10-29 (-> 127 and 157) FPS: during a live check, the owner felt that the frame rate
  seemed low. No measured value or reproduction conditions were provided.
  Not now.
- 2026-10-30 (-> 127) FPS counter: the owner requests an in-game FPS counter that can
  be turned on and off. Not now.
- 2026-11-01 (-> 128, the wide art batch) Wide HUD bar: the owner found a screenshot
  (`runs/inbox/2026-11-01-wide-hud-bar.webp`) where the bottom interface bar
  spans the whole wide screen: the stock panel in the middle, metal side
  panels with a round vault-gear ornament filling the space to each edge.
  Find which mod ships that art and its license, and take it into our wide
  HUD if the license allows. Not now.
- 2026-11-01 (-> 184-188) Restoration Project compatibility: the owner wants our build to
  run with Killap's Fallout 2 Restoration Project installed on top. It is a
  content mod (maps, scripts, dialogue) that leans on sfall; fallout2-ce
  covers sfall only partly. First find which sfall opcodes, hooks and ini
  settings the mod uses that CE lacks, and whether its new maps and art pass
  through our scene export; then cut the work. Not now.
- 2026-11-01 Cut for gpt: the Russian menu labels (126), the FPS counter and
  the frame rate (127), the wide HUD bar source (128), the 3D options
  screen finish to the owner's notes (130).
- 2026-11-01 Cut for glm: a non-stop Klamath graphics sweep (129).
- 2026-11-01 The owner's live check on main `e434c327`: a long straight hard
  shadow edge across the downtown street (137); the loading screens blue
  (131); a blocky band in the main menu's lower left (132).
- 2026-11-01 Cut for glm: Arroyo in 3D, the opening area exported and swept (136).
- 2026-11-01 Live check: the halo spot and its save went to 103, the toxic caves staying 2D to 111, the save preview in 3D to 134.
- 2026-11-01 The 3D view stops in combat, dialogue and open windows; the owner wants it always on (135). The toxic caves 2D shots were combat, 111 corrected.
- 2026-11-01 The street blotches are cloud shadows (#169), not a regression; the owner wants fewer, smaller, soft-edged desert clouds (138).
- 2026-11-01 The owner: the game scale in the options menu in 0.1x steps
  (139); letters cut in the dialogue answers
  (`runs/inbox/2026-11-01-dialogue-letters-cut.png`, 140, gpt); the 3D
  options checkboxes out of line, "[ ]" narrower than "[X]" (141, gpt).
- 2026-11-01 The owner: glm is not with us for now; every task goes to gpt
  or claude. Moved: 107, 111, 137 to gpt; 135, 136, 139 to claude. 103 and
  129 still read `doing` by glm; whoever takes them continues from their
  branches.
- 2026-11-01 The 3D sky is a saturated blue with daylight stars and soft orange ridges; the owner wants a dusty post-nuclear desert sky (142).
- 2026-11-01 After #199 the cloud shadows show a hard edge on the dark street; cut as 143.
- 2026-11-01 The owner: camera turn in 10-degree steps, 30 by default; edge scrolling goes the wrong way on a turned camera (144).
- 2026-11-01 (-> 148, the README batch) Bolt clips in the README: put the two night projectile clips
  from 097 (laser pistol, plasma rifle) side by side in one video, compress it for GitHub, and insert it in the middle of the repository
  description. Not now.
- 2026-11-01 (done: 137, the asphalt art) Sun shadow blotches: on main `fc37980e` (with the 138 cloud fix)
  and `cloud_shadows=0`, the Klamath downtown street still shows big dark
  shapeless patches (`runs/inbox/2026-11-01-sun-shadow-blotches.png`). With
  the clouds off these are the sun shadows: `shadows=1`, `sun_swing=44`,
  `shadow_pixel_size=3`, `shadow_density=0.85`. Find what casts them; may be
  137.
- 2026-11-01 The owner: Claude stops only reviewing and takes tasks. Closed at merge: 103, 126, 132. To claude: 129 (glm out), 137 with the sun shadow blotches above. Claude starts with 137.
- 2026-11-01 137 closed: the patches and the straight edge are the asphalt art, the same in 2D and with all shadows off. Found on the way: an orange dithered band at the map edge in 3D (145, gpt).
- 2026-11-01 The owner asked gpt directly: cloud shadows become an option, off by default, for now (143 notes it).
- 2026-11-01 The owner: the camera turn step should ease in and out on the brackets (150, gpt).
- 2026-11-01 Task pool: 146 combat fixture, 147 map transitions in 3D, 148 README turn and combat (gpt); 149 combat overlays follow the turn and zoom (claude, from Codex on #211). 139 moved to gpt. Claude's order: 135, 149, 129, 136.
- 2026-11-02 The owner played a fight in Klamath on main `a4d47b26` (135 step 1): combat stays in 3D. The only flaw: the target outlines do not scale with the 3D zoom (`runs/inbox/2026-11-02-combat-outlines-unscaled.png`, 149). UI finds: the message log lines start at different left edges (151, gpt); a dark pixel fringe round the main menu's yellow letters (152, gpt).
- 2026-11-02 After #204 the sky glows bright yellow in flight and haloes the map; the glow pass likely takes the sky as an emitter (153, gpt).
- 2026-11-02 The owner: in the 3D settings' Main section a resolution dropdown, a fullscreen / window / borderless dropdown and a 1x-3x scale slider in 0.2x steps, high priority (154, gpt; 139 folded in).
- 2026-11-02 The owner: hitches on load, a stall when sun shadows are turned on, low FPS overall (155, claude); resolution, window mode and scale should change on the fly without a stall (156, gpt).
- 2026-11-02 The owner on main `e8f168a2`: the game still runs unevenly, wants a steady 60 FPS (157, claude, after 155); wants the FPS counter (127 raised to high, gpt, #181).
- 2026-11-03 (-> 190, the roofs batch) The owner: roof borders in flight are thick on one side and missing on others, also in the game's own view; they should be even, as thick as a wall (not critical, 129 follow-up).
- 2026-11-03 (-> 145, the map edge batch) An orange translucent wedge at the map edge, seen in fly shots: pre-existing and unrelated to roofs (see 145).
- 2026-11-04 The owner: glm sweeps every map in the game's order, non-stop.
  Cut: 136 Arroyo (to glm), 158 Den, 159 Modoc and the Ghost Town, 160 Vault
  City, 161 Gecko, 162 Broken Hills, 163 New Reno, 164 Redding, 165 NCR and
  Vault 15, 166 Vault 13 and the Sierra Army Depot, 167 the Military Base, 168
  San Francisco and Navarro, 169-171 the random encounters.
- 2026-11-04 The owner: every open task to gpt. Moved to gpt: the area sweeps
  164-171 (from glm), 129 and 149 (from claude). Claude keeps the
  design-heavy 135 and 157 in progress; 090 and 097 stay claude-only.
- 2026-11-04 The owner's strategy: merge on green CI, review later per city
  (175-182, claude); 3D never off on a local map, a plane for what cannot be
  built (173); multi-part objects as one (174); speed first: the frame-time
  log and baselines (127), a 2 s warm-cache load (172), no stall on a
  settings change (156), a steady 60 FPS (157). AGENTS.md updated.
- 2026-11-04 The owner: 173 by kind (a bulky unique object is a billboard,
  a flat thing a fixed plane, fences untouched); the feedback screenshot with
  its JSON (183, right after 127).
- 2026-11-04 The owner: the Restoration Project, top priority, to gpt.
  Cut: 184 install into a scratch copy and boot, 185 the sfall gap list,
  186 fill the gaps, 187 RP content in 3D, 188 an RP boot check.
- 2026-11-04 The owner's board order: 0 crashes and blockers, 1 measuring
  (127, 183), 2 whole-game systems (speed, 173, 174, RP), 3 batches by kind
  (189-192 geometry, the UI), 4 local fixes from the owner's shots last. A
  `tier` field on every open task; tasks.ps1 -Next sorts by it.
- 2026-11-04 The owner: one task pool for gpt and glm. Open tasks are
  `owner: any`; a draft PR `NNN: ...` is the lock; Claude's reviews stay
  `owner: claude`. AGENTS.md and tasks.ps1 updated.
- 2026-11-04 The owner: the per-city reviews (175-182) are the owner's
  flights with 183's shots; agents turn them into fixes. A find: a dark
  fringe strip past a building's wall over the street on a Modoc-like farm
  map (needs a devshot after 183), folded into 190 roofs as find 1.
- 2026-11-04 The owner: dialogue text indents its first line and sits too
  tight; flush left and about 130% line height for every sharp text block
  (193, the UI batch).
- 2026-11-04 Inbox sweep (the owner: fold first, AGENTS.md). 22 lines had
  no task: 16 folded into open tasks and batches (145 map edge, 183 dev
  tools, 111, 193 UI text, 129, 128 wide art, 173, 097, 127, 157, 184-188,
  148 README, 190 roofs), 5 marked done, 1 new task (194 the moon, alone).
  107 folded into 189 walls as its first rule.
- 2026-11-04 (-> 130, the UI batch) The owner: a cursor movement speed
  setting in the game settings.
- 2026-11-04 (-> 195, alone: no open camera task) The owner: the camera turn
  easing from 150 feels harsh; soft starts and soft stops wanted.
- 2026-11-04 (-> 156, the renderer lifetime) The owner: in fullscreen the
  NVIDIA overlay toast keeps popping up during play; the device is
  recreated mid-run.
- 2026-11-04 (-> 193, the UI text batch) The owner: the message log's left
  edge slants and its lines sit tight
  (`runs/inbox/2026-11-04-message-log-left-edge.png`).
- 2026-11-04 (-> 156, settings without a restart) The owner: the sharp-text
  switch should apply on the fly (`runs/inbox/2026-11-04-sharp-text-live.png`).
- 2026-11-04 (-> 193 part B, the UI batch)
  The owner: full-screen screens on a fading black backdrop, the panel's
  corners rounded 4 to 6 px.
- 2026-11-04 (-> 196, tier 0, alone: under every batch) gpt stopped 156,
  127, 140, 146 and the 165 walk probes on live checks that hang (map
  dialogues, the combat start, the display change). 165 merged as #265;
  #259 closed, superseded by #263.
- 2026-11-04 (-> 197, alone: an art pipeline trial) The owner: a trial AI
  HD remaster of one character's standing and walk frames, for gpt, not
  urgent (`runs/inbox/2026-11-04-hd-sprite-remaster-reference.png`).
- 2026-11-04 (-> 198, alone: the local machine) The owner: the showcase
  project, the final video and the logo into `marketing/`; clean up the
  the projects folder root.
- 2026-11-04 The owner: the Restoration Project up, 184, 185, 186 and 188 to
  tier 1 (184 suggested gpt; 187 stays tier 2, it needs the map work). The
  remaining maps 166-171 to glm, in id order, one after another.
- 2026-11-04 (-> 168, owner priority) The owner: San Francisco's sea fills
  the horizon past the map; the tanker's side a vertical plane at the pier
  (173's plane rule).
- 2026-11-04 (-> 199, tier 1 high, alone: builds on 091's launcher) The owner: a proper
  installer with the logo, one-click updates from GitHub, a Russian option
  and a disabled Restoration Project option.
- 2026-11-08 Audit (the owner: "something from our work got lost"). Found:
  18 open PRs, 16 drafts with green checks, their tasks back to `todo` on
  main (-> 221, tier 0, the rescue in value order); glm's task files
  202-205 on #320 collide with other tasks of those ids (-> 221 renumbers
  them 222-225); #336 claims 219 with no task file (-> 221); the launcher
  builds only Klamath in 3D for players (-> 220, claude); the READMEs still
  say 70% (-> 220, with the launcher fix); merged 183, 203, 208-210 and
  213-215 were still open on the board (closed); 218 had no header (added).
  Map coverage checked: the export groups hold all 152 playable maps.
- 2026-11-08 (-> 191, find 1) The owner: the Den's chain-link fences are black walls with specks; the mesh holes should show what is behind.
- 2026-11-08 (done: 239, #371 `0a825d85a`) The owner: the screenshot region mark stays drawn on the bottom panel and is never erased.
- 2026-11-08 (-> 193 part A) The owner: message window bullets - bullet, gap, text; wrapped lines align with the text, not the bullet; one straight left edge.
- 2026-11-08 (-> 128) The owner: in the player install from the GitHub release the background art (splash/menus) shows 4:3, while the dev game shows it widescreen. Find which file gives the wide art in the dev game folder and ship or generate it for players.
- 2026-11-08 (-> 234) The launcher says "no network" when GitHub release downloads answer 504 (seen through a VPN exit, even for RPU's releases); say "GitHub does not answer" and show the error.
- 2026-11-08 (-> new task, tier 0, after 234/235) The owner on main 0f0f1823 (video "Запись 2026-11-08 160620.mp4" on his desktop): sharp text is fixed, but the screen flickers black.
- 2026-11-08 (-> same task) The owner: in 3D camera mode the movement controls do nothing and the mouse does not aim the camera.
- 2026-11-08 (done: 239, #371 `0a825d85a`) The owner, shot game/shots/dev/2026-11-08/20261108-181235 (kladwtwn): the hex move cursor has dotted ghost outlines (halo rings) around it in 3D.
- 2026-11-08 (-> 224, was 240) The owner, shot 20261108-181055 (kladwtwn, rect 880,309,85,62): graffiti of an inner wall draws over the outer wall in front of it.
- 2026-11-08 (done: 239, #371 `0a825d85a`) The owner, shot 20261108-181209 (kladwtwn, top edge rect 482,0,157,82): the scroll-edge cursor (arrow with red X) has an opaque black box, no transparency.
- 2026-11-08 (-> 193 part A) The owner, shot 20261108-181342: the bullet alignment went the wrong way; text lines now start left of the window edge and get clipped. Shift the whole text block right: bullet, gap, text, wrapped lines aligned with the text.
- 2026-11-08 (-> 128, again) The owner in the Steam install (build 364beb2): the menu wallpaper is still 4:3.
- 2026-11-08 (-> claude, tier 0, after 157) The owner in the Steam install, shot shots/dev/2026-11-08/20261108-221627 (artemple e0): at the temple entrance everything left and right of the narrow strip is black (rect 0,7,534,670 empty).
- 2026-11-08 (-> same) The owner, shot 20261108-221655 (arcaves e0, zoom 0.5): inside the temple only one block of the map shows, the rest is black.
- 2026-11-08 (-> 239) The owner: F12 shots land in <game>/shots/dev/<date>/ with a json beside them; he expected <game>/screenshots. Move them there (drop "dev") and say the path when a shot is taken.
- 2026-11-08 (-> 128, found) Why the GitHub install shows 4:3: the wide art is only in the owner's dev game folder. Main menu: ce/src/mainmenu.cc:316-326 loads game/user-assets/fullscreen-20261028/wallpapers-selected/hires/menu/*21-9.png and hr_mainmenu.png (git-ignored owner assets); loading screens: data/art/splash/splash0-6.rix and data/art/russian/splash/splash0-6.rix (551,338 bytes each), absent from the install. The installer or release must ship these files (or 128 regenerates them) and the menu should load them from a shipped path, not user-assets.
- 2026-11-09 (-> 145, the map edge batch) owner: artemple entrance, sides black because the authored EDG edge is ~704 px wide. Future task: grow the map left and right (extend side clip planes and terrain) and plant pines there so a 21:9 screen sees forest, not black.
- 2026-11-09 (-> 241) owner: artemple entrance is part in shade, part in sun. Rule for every multi-piece sprite (a group of cards built from one composite object or adjacent pieces): when the group stands on a plane that is in shadow and one piece falls in the shadow, the whole group is shaded together.
- 2026-11-09 (-> 128) owner: the bottom panel with brown leather straps at the edges (seen in the build/test-run dev-snapshot shots, e.g. arcaves 20261109-084616) is NOT wanted. Keep the default iron panel with the Vault-Tec logo at the edges everywhere (install, dev game, test runs). 128 ships only the wide menu wallpaper and splash art.
- 2026-11-11 Audit (`runs/audit-2026-11-11.md`): eleven tasks stuck on live captures and a 65-row review queue (-> 248); the board script hands out live 186 as stale (-> 249); the frame log's coarse clock (-> 250); no speed check (-> 251); CI skips two test sets (-> 252); players get unchecked builds (-> 253); one-off scripts and long dashes (-> 254). Folded: the cut-off download (-> 227), frame timers and wall threads (-> 157), menus keep 3D (-> 173), worktrees and branches (-> 198); 246 raised to tier 0.
- 2026-11-13 claude (-> 271-286) The owner: glm has a 500M-token weekend, cut more tasks for it. Sixteen tasks cut from the open batches (173, 224, 191) and from sweeps nobody had run (roofs over the hero, doors, towns at night, animated scenery).
- 2026-11-15 (-> 287-292) Repo audit by claude (the owner's ask): the launcher writes a failed update down as done and takes a failed unpack for a good one (287); a push to main cancels the players' publish, 4 of 12 runs (288); an RP install cannot be undone (289); perf-check runs alongside other agents' runs (290); runs/ is 810 MB in git (291); launcher duplicates and leftovers (292).

- 2026-11-15 (-> 305-309, project lead handover and installer/renderer follow-ups) The owner requested Astra to cut work for GPT. Five bounded tasks cover current leadership rules, the bake renderer prerequisite excluded by 270, build-update rollback excluded by 287, launcher UI operation ownership and cross-process installer exclusion. Keep existing 287/289/292 as the same installer chain; coordinate the shared update commit point with GLM task 288.

- 2026-11-20 (-> 315, installer/launch batch, separate from 314) Urgent: on a clean Windows install, selecting 3440 x 1440 in the launcher and starting Fallout 2 makes the game exit or crash before it is playable. Owner report; not yet reproduced or diagnosed.

## November 22 urgent cumulative player-release bugfix

Queue these owner findings together for the next bugfix, without interrupting the active Russian-localization work. The matched screenshot sidecars report build `d01e850`. Use an isolated test copy; no changes to the owner's running installation.

- 2026-11-22 (urgent hotfix, capture tools follow-up to 183 and 239) In combat, Ctrl+F12 opens region capture, but the prompt asks for Enter, which is the End Combat binding. Tell the player to press Ctrl+F12 again to confirm and Esc to cancel. The repeated shortcut may already work. Verify PNG and JSON during and outside combat without forwarding confirmation to combat. `20261122-164641-arcaves-e0-marked.png` confirms the combat and capture context, not the incorrect hint.
- 2026-11-22 (urgent hotfix, cursor/presentation follow-up to 239) Intermittent stale cursor imprints. At 00:15 of the owner's feedback recording, two yellow arrows appear to the right of open inventory. The overlay reads 1 FPS / 928.8 ms and the recording is largely static. Investigate redraw and the stall separately; this does not prove one caused the other. Exercise cursor movement and changes, inventory and combat; leave one current cursor with no old imprints.
- 2026-11-22 (urgent hotfix, silhouette/overlay follow-up to 239, distinct from cursor trails) The owner reports rough, incorrect silhouette outlines, including previously seen examples. Identify the exact outline layer and source capture first. Compare ordinary and turned local views: the outline should follow the visible silhouette without doubled or stray edges.
- 2026-11-22 (urgent hotfix, furniture and props batch 191) The pot bottom appears over the lid. Locator: `20261122-164935-arcaves-e0[-marked].png` and JSON, Temple entrance, `ARCAVES.SAV` e0, player hex [67,102], zoom 1.28. The message log names a pot; the sidecar cursor is on a cave wall and does not confirm the pot PID. Verify the correct overlap at the original view, another camera angle and another prop of the same class.
- 2026-11-22 (urgent hotfix, map-edge batch 145; camera follow-up to 095 and 104) `20261122-165838-arcaves-e2-marked.png` and JSON show the left round door clipped on the Temple sanctuary map, `ARCAVES.SAV` e2, player hex [125,105], camera center tile 22307, zoom 1.28, yaw -123.69 degrees, borderless 3440 x 1440 at 2x. The door is still clickable but the camera cannot move farther left, per the owner. Identify the restriction and allow roughly one third of the visible viewport of additional local camera travel past the map edge, proportional to viewport and zoom. Test the exact wall/door, other sides and a corner at ordinary and ultrawide sizes. Keep movement, clickability, rendered map boundaries and the world map unchanged.
- 2026-11-22 (urgent hotfix, fullscreen UI transition follow-up to the 193 UI batch) Check the reported black fades on fullscreen screens. Record the exact screen and enter/exit steps; verify no black layer lingers or flashes an extra frame. Preserve intentional transitions until this case is reproduced.
- 2026-11-22 (urgent hotfix, local 3D presentation follow-up to 173) The owner reports local 3D switched off after combat in the Temple and was also absent immediately outside the Temple in Arroyo. Isolate two transitions: combat to free play on the same local map, and Temple exit to Arroyo with and without prior combat. Distinguish the renderer disabling from a camera-state reset. Both maps must remain in local 3D without manual intervention, also on reentering the Temple. The 2D world map is unaffected.


## November 22 night queue

The owner asked GPT to implement this queue directly. The latest instruction replaces the earlier separate reviewer: GPT self-reviews each packet, submits it to CI, and starts the next independent task without waiting. Run CI as tested changes become available. The earlier 316 release shipped with known coverage gaps. Preserve completed work and release only a verified revision.

1. **P0: Local navigation and edge camera (-> 317, 145/173/316 follow-up).** Missing transition cues in the second Arroyo area and a random encounter, seen in 3D; test whether exit navigation itself is affected. Compare the released build with its predecessor, with normal and marked screenshots as separate variables. Verify the larger pan range, sticking while moving along a limit, straight clipping, the Temple round door, and the route to Arroyo and back with and without combat. Keep local 3D and the 2D world map distinct.
2. **P1: Capture and UI regression (-> 183/193/239/316).** Ordinary F12 must work in dialogue, all menus and gameplay; Ctrl+F12 remains region capture, including combat. Diagnose the purplish masked-looking bridge after a screenshot by comparing the live frame, capture and later frame. Cursor artifacts while hovering dialogue text, prior inventory trails and the main-menu wallpaper strip that occludes the cursor are separate cases. Check character-creation text centering, fitting and pressed-state fallback; kept 3D, fullscreen transitions, silhouette outlines and the held action-menu click remain coverage items.
3. **P1: Lighting and composite sprites (-> 174/191/316).** Ground appears bright after night falls in Arroyo; investigate whether more maps are affected. Independently make the night darker without flattening the daytime palette or losing local lights and UI legibility. Check the partly white Chosen One head and grouped sprite shading; include Temple gates and braziers where relevant. The pot at PID 243 must keep correct depth at original and turned angles. Add softer shadow falloff, checking contacts and matched daytime/night views.
4. **P1: Display settings (-> 156/157/315).** Live resolution changes must retain the current scene, camera state and input alignment. Add or correct usable VSync for visible tearing; check on Windows in windowed, borderless and fullscreen modes, including 3440 x 1440 at 2x. Do not reopen working 3D mode or overwrite user settings without need.
5. **P2: Fly-through and object sweep (-> 189/191).** After critical delivery, run targeted flights and inspect furniture and walls; fix confirmed issues in their existing class batches. Keep large raw captures out of Git. Preserve the deferred New Arena experiment separately unless an existing task demonstrates a player blocker.

## 2026-12-05 New Reno owner captures (build 4c1893af, RP 2.4.34)

- **Upper facades, wall batch 189.** On NEWR2/e0 Shark Club and Salvatore's Bar, and NEWR1/e0 Desperado, the second-storey walls should rise from the first-storey wall line to the roof. Keep facade planes, corners and piers aligned in the game view and through a camera turn. This is visible from street level; it is distinct from showing the floor below when changing map elevation (274). [Shark Club](../runs/182-new-reno-owner-20261205/shark-club.webp), [Salvatore's Bar](../runs/182-new-reno-owner-20261205/salvatores-bar.webp), [Desperado](../runs/182-new-reno-owner-20261205/desperado.webp).
- **Desperado sign, wall-mounted art, batch 189.** Place the painted sign on a fixed facade plane above the entrance. Its orientation and attachment point must remain fixed when the camera orbits; preserve the outline and transparent openings. The attached Desperado crop also shows the upper wall behind it.
- **Damaged pitched roofs, roof batch 190.** The building opposite Desperado is the reference. Try two sloped faces meeting at a ridge with the original art and openings, then check it from the street and side-on. Compare the ridge, eaves and exposed rafters to Classic before choosing the shape. Validate with another roof of the same family before applying across maps. [Owner crop](../runs/182-new-reno-owner-20261205/pitched-roof.webp).
- **Exterior void, edge batch 145.** In 3D the beige strip beyond the ground must match the surrounding black exterior. NEWR1/e0 at 16:08:41 and KLADWTWN/e0 at 15:01:45 are independent controls. Keep the playable ground, scroll range and true sky above the horizon. [Owner crop](../runs/182-new-reno-owner-20261205/outside-edge.webp).

The original captures are 20261205-160828-newr1-e0, 20261205-160841-newr1-e0, 20261205-161040-newr1-e0 and 20261205-161211-newr2-e0 in the installed game's screenshots directory. These findings are open.

Tracked as 335 (upper facades), 336 (mounted signs and the RENO arch), 337 (damaged pitched roofs) and existing 145 (exterior void). Movement performance takes priority in 272.

- 2026-12-27 (deferred to visual finalization after 272 and the location and object work in 338) The owner liked the atmosphere of the earlier swamp planet and finds some later locations flatter. Revisit the overall look with subtle glow, highlights and other low-cost shader effects. Start with existing passes and shared material or lighting rules that scale across maps. Compare matched day and night views in several environments, preserve readability, and measure GPU time, 1% low and p99 during movement before accepting any effect. Keep the performance and 3D conversion passes visually unchanged by this request.
