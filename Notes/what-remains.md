# What remains (after zip 120)

Everything still to do, gathered from `engine-remaining-work.md`, `review-and-plan.md`, `uv-review-log.md` and
what came up in zips 71-79. The last section is the final step: the missing faces and a triple check of the
textures, done once everything else is in.

## 1. Check in play

Confirmed by Edward: doors, pickups, the window glass, the cryopods, the older list (3.5.1, the resupply
countdown, Save Anywhere, the assessment, music per level, the vent jets), the thrown seismic charge (zip 83)
and its explosion (zip 84).

Noted in play on L321 (Edward, after zip 107), face numbers as the Face Index Display shows them with Level
Cleanup off (the vertex lists were taken with it on or off as marked; matched to the fixed file):
- **Taken out by hand** (data/LevelCleanupExtra.json): the lift faces a sight line still reached in the two inner
  lifts and at (6,15) - 1052, 1053, 1319, 1320, 1322-1332, 3169, 3170, 3408, 3646, 3876, 3878, 4165, 4166. Of the
  27 the list named, 2961, 2962, 4163 and 4164 were not among them: still to look at.
- **Texture to check, fix unsure** (vertices taken with the cleanup off): 6080 and 6081 (cell 36,52) and 6061 and
  6062 (cell 31,52), triangles with texture 126, routine 1.
- **L322 and L323** have the same badly textured faces (Edward). L323: the lift behind the bottom door (cells
  31-36,64), faces 7109, 7112, 7118, 7123, 7128 and 7135, taken out by hand too. L322 (Edward's FaceLog, zip
  110): 57, 83, 211, 3062-3069, 3316-3319, 3556-3558, 3785-3787, 4059-4061, 4063, 4286-4289, 5775-5788, 6592,
  6717, 7109 and 7135 by hand, and the central room behind the gate at (31-36, 50) (gate tiles 5864-5866,
  5870-5872, 5876-5878, 5883-5885, z = 7936) as a `rooms` entry: every face crawled from the gate tile 5864
  goes, about 1117 of them. Checked by dense sight lines from every reachable cell: none of them can be seen.
- **L323-L325** (Edward's second FaceLog, zip 111), all by hand in data/LevelCleanupExtra.json, matched to the
  fixed files by corners and texture: 40 more on L323 (46 in all: the lifts at (31-36, 64) and round (-6400,
  -7000) and (-1000, -8700), and the gate's doorway at z 6912-7936), 50 on L324 and 38 on L325 (the same
  lifts, the side lifts at x = +-15616 and the corner lifts). 14346 faces in all; the view walk is unchanged in
  every level. Next: Edward flies round every level for strays.
- **Strays** (Edward's third FaceLog, zip 112), by hand: the black (texture 0) strips at the map's far ends on
  L112 (4), L113, L114 and L115 (7 each: 0-2 and 8829-8832), L122 (4) and L131 (4), and 24 more on L323 and 2
  on L325 (the lifts at x = +-15616, round (-11800, 13800), (5600, 5600) and the top lift). 14405 faces in all;
  the view walk is unchanged in every level. Edward thinks that is all of them.
- **L361 is off the level list** (zip 112): the unused, unfinished copy of another level, which does not load. Its
  map was never copied at install, but data/LevelManifest.json still listed it, so Level Select showed it. It is
  not in the original's campaign (Progression's CAMPAIGN_ORDER), so nothing else changes; 361GFX.B16 is no
  longer copied either (DiscFileManifest.json). MusicPlayer's ORDER keeps "361", as that is the original's table.
- **L325's twin ceiling face** (zips 114-115): face 4253 (texture 103, at y 5630 over (1280-1792, 768-1280),
  routine 0) is wound like a floor, facing up; face 4251 lies on the same four corners wound the other way, as
  every ceiling face round it is. Zip 114 took out 4251, which left only the wrong-facing one (Edward: "facing
  the wrong way"); zip 115 takes out 4253 instead, which leaves one ceiling face facing down.
- **The first cell's first face** (zip 116; Edward, L325: a face missing between 0, 2, 3 and 23). Record 0 is
  not a blank in any level: it is the first face of the first cell's run, which the cell's start of 0 hides
  with the rest. Giving the cell back from record 1 left it out, so every given-back first cell lacked one face
  (L325's diagonal wall at (-1792..-1280, 1536..2048, -17152..-17664), texture 307). Apply now puts a copy of
  record 0 at the head of the run (record 0 stays, as the start of the cells left empty, its corners now kept
  valid too). The list does not change; installs remake their cleaned copies (the state file's "apply", now 2).
  Header counts (vertices, faces), MAP0 and FORM sizes are written for every cleaned file, as before.
  The 10 levels said below to lack their first cell's faces (L111, L113-L115, L155, L162, L311, L331, L900,
  L908) do not: in each, record 0 lies in the first cell and ends its run (0x80 set) - the cell's one face, a
  texture 0 strip on the map's first row (texture 280 on L155). Giving them back is the same copy, with a
  judgement of whether it is ever seen; to do with the face additions, after the removals.
- **L141's end-room floor** (zip 119; Edward's FaceLog, then: "compare with the floor of L111's spawn"). The
  strip is one 128 x 32 picture in four slices - end, middle, middle, end - which L111 uses whole (299-302).
  L141's sheet had only the first two (221, 222), so no layout of them could be seamless. The two missing
  slices go into 141GFX/903GFX's unused slots 223 and 246, made of L141's own colours (each texel the L141
  texel where L111's first two slices match its surroundings; averages within half a step of 221/222's), and
  the first four rows become 221, 222, 223, 246 across the room, unturned like L111's; the last row is 73.
  L903 (made from L141) has the same room and sheet page and gets the same. The first fix that patches a
  texture sheet. See Patch/L141LEV.txt. To check in play.
- **L371's lift at the start** (zip 117; Edward: a lift visible from the start, overlapping faces, that the
  original never shows). Lift 6, at (97, 72-75) beside the start, is used: trigger action 15, on the cells at
  x = 90 (71-76) the way out, runs logic 19 (op 7, add 1) once, and with threshold 1 the lift rises its 31
  units from floor 224 to the ceiling (255), sealing the start room behind the player. It names model 5, but
  L371 has five lift models (L000-L004): the original fills its 32-entry model table (0x248354) from the L0
  sections in order and leaves the rest 0, and FUN_00041ba4 draws nothing for a lift whose entry is 0. The port
  fell back to model 0 (a 4 x 4 platform). Now such a lift draws nothing, as in the original; it still moves
  its cells' floors. Only L371 has any: lifts 6-26, 21 of its 27. Nothing in the file changed.
- **L909's holding rooms taken out by hand** (Edward's FaceLog, zip 115): 163 faces, the floors, walls,
  ceilings and lift-door dressing of both rooms behind the corridor's doorways (the doorway faces themselves,
  textures 26 and 0-5, stay as the corridor's wall). 14581 faces in all.
- **L909's holding rooms** (zip 114), dressed as lifts that do not work: the start room (1-3, 37-40) and its
  mirror at the corridor's east end (82-84, 37-40). The start room is sealed again (the testing patch that
  opened (5,37)-(5,40) is undone: Patches.json now sets them back to 01, which also puts back an install the
  old patch changed). The east room was open: (80,37)-(80,40), in front of its painted lift door, had
  attribute 0 where the start room's have 1, so a player could walk through the paint, open door 0 at (81,38)
  and walk in. They are set to 1 too. Edward picks the rooms' faces by hand.
- **Level Select on a multiplayer map** starts at a random path node as a multiplayer game does
  (GameplayScreen, MultiplayerSpawn; node 0 skipped on L909 by its digits, not the session's). The cleanup
  tool's reachable cells on a multiplayer map now start from those path nodes only, not the header's start.
- **Next, from Edward:** textures that do not match their neighbours, faces drawn two-sided that need not be.
- **The eye keeps clear of walls** (zip 110): the mover holds the player's centre PROBE_LEAD (200) short of a
  wall cell, ahead and to each side, so the sight-line test now takes the eye no nearer than 190 to a side of
  its cell that borders a wall cell (8 elsewhere). Before, an eye 49 units from the wall beside L322's gate saw
  into the room through the gap at its left. It also lets a few more lift faces go on L322-L325 (14218 faces in
  all, from 14158).
- **Face logger (kept, Edward):** with Testing > Face Index Display on, every Fire 1 press appends the face under
  the crosshair to `FaceLog.txt` beside the executable: the level, the face's vertices as the display shows them,
  then its number, texture, routine and corners (GameplayScreen's LogShotFace). The corners place a face whether
  the level was cleaned or not. It stays in, with the index display, for finding a face quickly.
- **Faces with no texture**, to look at once the other levels are checked: the triangles with texture 183 at the
  lift doors - 2949 (14,31), 2954 (15,31), 4151 (14,36), 4156 (15,36), 955 (31,14), 1118 (31,15), 976 (36,14),
  1131 (36,15), 4302 (53,36), 4297 (52,36), 3079 (53,31), 3074 (52,31). Routine 1, except 4151 and 4156 (5).

Changed in zips 106-107, to check: **Level Cleanup is worked out once, not at install, and trims face by face**
(Edward: L321's trim left the faces behind the door walls; then "we shouldn't be putting all this work in client
side", and the lift crawl).
- **Worked out once:** `ALTLevelCleanupList <CD folder>` (src/Tools/LevelCleanupListMain.cpp,
  Game/LevelCleanupPlan) judges every level as the fixes leave it and writes `data/LevelCleanupList.json`: per
  level, the CRC32 of the file it judged, the face records to take out, the cells that become FF FF FF FF and the
  first cell to give back. The install only applies that (Game/LevelCleanup::Apply, a few milliseconds a level),
  and only to a file with that CRC; another file is reported `[skipped]` and left as the fixes leave it. **Remake
  the list whenever a Patches.json fix changes a level** (run the install with the option off, then the tool on
  its CD folder; about two minutes). A cleaned copy made from an older list is made again.
- **Facing away:** a one-sided face (routines 0, 1, 2, 8, 10) whose front no place the eye can be in a cell that
  draws it ever looks at goes. A quad is judged by all four of its triangles (bent quads show two sides).
- **Sealed lifts (L321-L325):** from each lift door (its six tiles, textures 254/255, 262/263, 270/271) the faces
  behind it are crawled corner to shared corner (within 3 units - the corners are often a unit or two apart),
  staying behind the door's plane. A crawl that stays lift-sized (at most 120 faces, 2600 units deep; a lift is 74
  and 2048), touches no cell the player can reach and sits behind a door with no clear texel is a sealed lift; its
  faces go where no sight line reaches them (sight lines alone, not the walk's cones - that takes the slanted faces
  just behind each door's corners that zip 106 could not). Taking them whole was tried first: on L321 it got all
  of them, but on L322-L325 it took 50 lift-floor faces just inside doors that a low eye (a dying player's) sees
  under the door's bottom edge. A lift a level uses is reached, and a door that opens onto more than a lift crawls
  far more than 120 faces: both are left.
- **What a sight line still reaches** is listed, lift by lift, in `Notes/level-cleanup-lift-remainder.md` (face
  numbers as the Face Index Display shows them with the cleanup off, and corners). Any that should go after all:
  name them in `data/LevelCleanupExtra.json` (by face number, or by corners, which do not move when the cleanup
  renumbers) and run ALTLevelCleanupList again.
- **Cut-outs that are solid:** every cut-out texture on L321-L325 (the lift doors drawn with routines 4 and 6
  among them) has no clear texel, so they hide what is behind them; they now count as opaque, from both sides,
  in the hidden-face test and for the lift doors (cut-outs elsewhere, the vents and grilles of L111 say, have
  hundreds of clear texels and still count as see-through).
- **Hidden:** an opaque face in a cell the player cannot walk into goes if, from every reachable cell whose walk
  draws it, sight lines from points over the whole cell (the walkable half of a diagonal cell; every eye height
  from dying to a Modern jump; slopes and lifts) to points over the face all hit opaque faces facing the eye
  (`Game/LevelOcclusion`, now only run by the tool). A blocker counts only when its cell is drawn at every facing
  and screen width (a 4:3 window up to all round, as Free Look's steep pitches give) at which the face's cell is
  drawn with that line on screen; a line must pass 8 units inside a blocker's open edges (wall tops, door sides);
  and a face with any see-through face between it and the eye's cell is kept. Doors, lifts, windows and crates are
  objects, never counted as blocking; nothing in a level file that blocks can move.
- **The walk is untouched:** a drawn cell left with no faces starts at 0 (the blank record, which draws nothing -
  the first cell's own trick) rather than FF FF FF FF, because the walk only spreads through a cell's zones while it
  has a start. Checked: from every reachable cell of all 45 levels, at 16 facings and four cone widths, the cleaned
  levels draw exactly the cells the fixed ones do.
- **Checked independently:** every face removed from a drawn cell was either confirmed facing away, or re-tested
  with about six times the sight lines against the cleaned level's own faces (solid cut-outs blocking). For zip
  107's list, two faces are reached that way, both on L323, just inside a lift door, from 13 cells away under
  the door's bottom edge; the port's walk never draws their cell with that line on screen, so it never shows them
  (the check ignores the walk's cones). Everything else removed is out of every sight line. (The check caught two
  faces on L113's top edge in zip 106, seen over a wall top only by a jumping player nine cells away - the 8-unit
  margin fixed it - and the 50 lift-floor faces of the lifts-whole try.)
- Per level: `Notes/level-cleanup-test-list.md`.

Changed in zip 104, to check: **Level Cleanup** (Options > Modern > Testing > Level Cleanup, off by default;
`Game/LevelCleanup`, run from `Bootstrap/InstallPipeline`). At the next start, in this order: Update Fixes ->
the option -> Trim -> Add Faces.
- **Update Fixes:** a level cleaned before is put back as the fixes left it first (`<file>.untrimmed`, the
  cleaned copy set aside as `<file>.cleaned`), so every model removal and byte patch runs against the layout it
  was written for.
- **Trim:** faces the original can never draw are taken out, with the vertices only they use (section 6b's
  survey, now in code): 311 KB over the 45 levels, most of it L321-L324 (the walled-off core) and L902 (the
  outer rings).
- **Add Faces:** the first cell's faces are put back where they are already in the file (31 levels; L321-L324
  and L902's first cells can never be seen, so theirs are trimmed instead). The 10 levels whose first cell has
  no faces in the file are left for the insertion step.
- Every face of every cell that can be drawn is checked identical before and after (texture, routine, light,
  corners); cleaning a cleaned file changes nothing; on -> on -> off leaves the files byte for byte as a run
  with the option off. A cleaned copy is reused while the level it was made from is unchanged (its CRC is kept
  in `CD/LevelCleanup.json`); a fix that changes a level makes it cleaned again.
- **Off** puts the files back as the fixes left them, so the original face and vertex numbers (the ones
  Patches.json, the review log and the Face Index Display use) are there to work with.
- ALTViewer's patch button does not know about it.
- **What to test, level by level:** `Notes/level-cleanup-test-list.md`.
- To trim out later (Edward): the .untrimmed backups and the menu option (a plain boolean was meant).
- **L321's elevator** (Edward asked about the red cell in it): the room at (18-23, 42-45) is L323's way out (its
  end-of-level trigger covers (18-23, 43-44)); in L321 it is walled in, (23,44) is one of its wall cells, and no
  cell the player can reach ever takes it in. A check of the method: the original's own cones, at 64 facings
  from every reachable cell, never draw a cell the full-circle walk does not, so the trim is if anything short.

Changed in zip 103: **a review of the network, bot and trigger code** (no change to play):
- Every message from another machine is checked before use: a player slot past the roster (a Welcome naming
  slot 200 would have indexed past it), a position or velocity that is not a finite number, or a shot of a
  kind no player fires (acid blood, vent jets) is refused (`Net::Protocol`, `Sane`).
- The Join list counts players only: a game whose places are bots no longer shows as full.
- Bots look for a target nearest first and stop at the first clear line (one ray most ticks, not one per
  player), and their path search reuses its buffers.
- Bot settings are reset with each hosted game; small tidy-ups.
- The Doom-style marine (green armour, helmet and visor) made from the Synthetic's frames: a separate
  download, not in the repo.

Changed in zip 147 (version 0.9.6), to check:
- **Weapon select in the pause menu** (always on since zip 171; it was the Modern option Pause Weapon Select):
  Enter or Right on a weapon in the pause menu's list switches to it, the menu staying open (FUN_00044b48 cases
  2-6, the original's). Uses the same switch as the number keys.
- **The host's rules in a network game** (`Bootstrap/SessionRules.h`, sent in the Welcome, protocol 7): each
  Modern feature is Shared (the host's for everyone), Off, or Local (`ModernSettings::NetworkRuleFor`); the
  weapon pacing is shared; Disable Enemy Spawn, Ghost Mode and Disable Resupply Timer are off. In force for the
  whole of `playMultiplayer` (main.cpp), through `ModernSettings::IsActive`, `TestingSettings::IsOn` and
  `WeaponPacingSettings::Get`, so the pause menu and the level loop follow it too. The player's own settings
  are never written over (SetFeature reads `IsActiveHere`). To check: host with a feature on and join from a
  machine with it off.
- **PATCH-NOTES.md** in the repository's root: the changes since 0.9.5. VERSION is 0.9.6 (and vcpkg.json).

Changed in zip 157, to check: **what carries between levels, as the original** (Edward asked; zip 156 had
removed Keep Items). Traced, single player:
- FUN_000407d0, the full reset (pistol 15 + 2 magazines, health 100, armour 0, every ammunition word, grenades,
  seismic charges, the owned bits and the weapon in hand to 0), runs only on going back to the menu (0x114db)
  and on a network respawn (0x405cd).
- Every level's start re-creates the player task (FUN_000124f4(0xa, 0x402f8) at 0x10815); its set-up,
  FUN_000402f8, in single player clears only (0x40655-0x406a0): batteries 0x10ad2, shoulder lamps 0x10ad4 and
  their ticks 0x10ad6, goggles 0x10ad8 and 0x10ada, the speed item 0x10abc, ID badges 0x10ae2, the shield
  0x10ae4, and 0x10ab4 & 0xbe7f (bit 0x80 the Auto Mapper; 0x100 and 0x4000 are per-tick flags), plus the
  assessment counts at 0x10ae6. So health 0x10ab8, armour 0x10aba, the weapons and ammunition, grenades,
  seismic charges and the weapon in hand 0x10aae CARRY. (Zip 146's audit note put this at FUN_000402c0; that is a
  four-line routine of its own.)
- FUN_00017c44 snapshots at each level start (0x115ad) - health, armour, the owned weapons, the weapon in hand,
  every ammunition count and magazines, grenades, seismic charges, the level (FUN_000178b8, the save's own
  format); a failed mission restores it (FUN_00017c58 at 0x1189c) and replays.
Port, before: health and armour fresh every level; batteries, lamps, goggles and the Auto Mapper carried; a
failed mission replayed with the end-of-attempt loadout; the pistol in hand at every start. Now:
`PlayerInventoryState::health/armour` carry (the HUD takes them at the start and hands them back on
LevelComplete); `PlayerInventoryState::StartLevel` clears what FUN_000402f8 clears (the speed, shield and ID
badges are the level's own state already); the weapon marked equipped is in hand at the start; main.cpp keeps
the level-start loadout and, on a failed mission, rebuilds from it as FUN_00017a68 does (zip 176: not a copy -
the start's ammo is added onto what the attempt left, within the pickup caps, every weapon but the pistol
disowned first; Pickups::RetryInventory); saves keep health and armour. Co-operative games
carry the same way (the original's network games reset fully each level, but co-op is the port's own story
mode); deathmatch starts each game fresh. Death goes to the menu, which starts afresh, as the original's does.

Changed in zip 154, to check: **the face hug overlay reaches the bottom** (Edward). Checked against
FINGERS.B16 itself: every one of the eight frames ends its drawn art on view row 236 at rest, two sprite rows
(four view rows at DRAW_SCALE) short of 240 - the frames run to 238-242 but end in one to three empty rows
(magenta in ALTViewer). `FaceHugOverlay::RepeatBottomRows` fills the two rows under the art with copies of its
last two rows, growing a frame only where it has one empty row (A1, B2, B3, +1 each); all eight then end on
240. Zips 152-153 repeated the frames' own last rows, which are empty, so they showed nothing.
**A native patch of FINGERS.B16** (Edward, for after the split between global and ALTEngine-only fixes): five
frames have room inside them (two or three empty rows), but A1, B2 and B3 have one, so they would need to grow
by a row - and a frame's size is in the executable's tables (EnemyAnimData), not the file. The frames are also
compressed, so any change means re-encoding them (there is no encoder yet) and moving the later frames' offsets,
which are in the same tables. Until then the load-time fix stands. **Done in zip 169** without moving any offset:
each frame re-compressed fits in its old space (Patch/FINGERS.txt).

Changed in zip 150, to check:
- **Mouse Sensitivity scales both axes** (Edward): the mouse's Y now goes through it too - Free Look's pitch
  already did; without Free Look the mouse's forward/back walking (the original's mouse move, a dead zone then
  a flat speed) now reaches its threshold sooner or later with the slider. 5 is unchanged.
- **HUD Size** (Graphics, slider sentinel -6; config `HudSizeStep`, `Bootstrap::HudSizeSettings`, 1-10, scale
  0.5 + 0.05 a step; 10, the default, = 1.0, the original's size and the largest - Edward, zip 151): the panels go on a layer of their own, cut at x 180 / y 150 into four corners,
  each blitted scaled toward its corner (`Renderer::HudScaleRect`); the text layer (messages, resupply, the
  face index display) with the top-left group; the tracker (drawn straight to the window) and the Live Minimap
  placed the same way. The weapon (under) and the face hugger (over) are their own layers at full size. At 10
  the frame is the same as before, except that a half-transparent panel pixel over the weapon now blends
  twice (the layers are separate) - not expected to show. Not seen in play yet: check 1 and 5 at a few
  window sizes, and with the Live Minimap on.

Changed in zip 149, to check: **Invert Look** (Options > Controls > Mouse, under Mouse Sensitivity; config
`InvertLook`, `Bootstrap::InvertLookSettings`): turns the mouse's Y round for Free Look's pitch. Without Free
Look the mouse's Y still walks forward and back as in the original, and isn't inverted. Mouse Sensitivity was
already there (1-10, the same list, zip 70s); requested again, so perhaps people don't find it under Mouse.

Changed in zip 148, to check:
- **Enable Cheats is the host's** (Shared, not Off): with it on, each player turns their own cheats on in the
  pause menu.
- **The version check.** Join and Reject are the handshake: read whatever the datagram's protocol byte, their
  layouts never to change (new fields on the end only). A Join carries the player's ALTEngine version
  (`Net::GameVersion`, from ALTEngine/VERSION, compiled into ALTGame); the host refuses a different version or
  protocol with Reject{Version, its own version}, and the player sees why on `MultiplayerNoticeScreen` (also
  for a full game and a host that never answered, `JoinRefusedText`). A version before 0.9.6 can't read it
  and times out as before. Not done: the Join list doesn't show games of another version (DiscoverReply is not
  part of the handshake); it could, with a version field read across versions the same way.
- **To do (Edward):** move **Disable Resupply Timer** from Testing to the Modern options. Which preset it
  belongs in is open, and the Modern list may in time want splitting into categories (play, display,
  convenience, multiplayer...) as it grows.

Changed in zip 146, to check (from the routine-by-routine audit: 15 agents over every function, their findings
checked against the disassembly before anything was changed):
- **Pickups give what the record says** (FUN_000387c0): byte 3 into the loaded counter, byte 4 into the spare
  magazines, each clamped to its own cap. The port multiplied the two and poured the total into both: a box of
  10 shotgun shells gave 110, a fuel can 530. An ammo pickup for the pistol, pulse rifle or smart gun in hand,
  idle, starts its reload (FUN_00040000).
- **The light flash**: firing and an exploding barrel light the level at 0x2000 for a tick (DAT_000b0cc1 bit 4);
  the port had the flash but never raised it. The weapon in hand is drawn in its cell's light (light 0 on a
  flash tick), as the original does (FUN_0003e93c); it only darkens here.
- **Sounds**: a hit plays 0202ripl (3), or 5003metl (0x24) for a cause-3 hit on armour (FUN_0003e4a8); a blast,
  barrel, crate or kill by a blast sounds by distance (FUN_00040c38 mode 1), not at full volume; the pulse
  grenade's throw plays sound 8; the flamethrower's sample stops when the trigger is let go (0x3fbe8).
- **Dying**: the eye sinks 0xc a pass from standing to 0x180, the pitch walking home and the controls dead,
  before the death video (FUN_0003ee4c); the port cut to it at once.
- **Creatures**: the handler walks at half speed (0x2efc0); a record whose bytes 7 and 8 are already equal starts
  in play (29 vents on L122, L222 and L232 waited for a trigger that could never start them); a colonist whose
  burster is out can't be hurt; the mirror bit is kept across a new animation (only the walk, an attack pick and
  the queen's hit change it), so a creature seen mirrored flinches and dies mirrored. The flamethrower's flames
  converge (0x38).
- **Level**: doors are lit by light 10, not their cell's; texture animations show a frame for `speed` ticks, not
  one more; 909 plays track 15 (the word after the music table is static data, not the current-track slot);
  objects with an odd rotation (31 of them: L211's double crates, L141's coils, crates on L311 and L381) turn
  the other way (0x800 + r * 0x200); switches are drawn at (0.75, 0.85, 0.75), the triple once wrongly applied to
  every object; the speed and shield boxes count in 0x1e-tick units; the burning/acid footstep plays only when
  the floor is actually hurting (not with the speed item or shield running).
- In a network game the hit cooldown is 8 ticks, not 0x1e.
- Left for later, checked but not done: the flame cue the original skips once after a release (0x5b25c);
  reusable switches (35 switches have 0xff uses; the thrown-switch task 0x380f4 counts down and goes back to
  0x3846c when +0x1a is 2).

Changed in zip 144, to check: **a creature coming into play can't be hurt for 0x40 ticks** (Edward: with the
Modern options on, the hugger in L111's middle row of barrels died in the chain instead of leaping out). The
original does give this grace: FUN_0002e638, which every creature coming into play goes through (the level's
start, a trigger, a crate or barrel, an egg), sets +0x4e to 0x40 (0x2e7dc), and FUN_000313b0 refuses damage while
it runs. The port never set it, and No Hit Immunity ignored that cooldown altogether. Now every creature starts
with it (`Enemies::BringIntoPlay`), and the option lifts only the cooldown a hit leaves, as its description says.
Zip 145: **not for a hugger from an egg** (or a colonist's burster). The original gives them the grace too
(FUN_00035530 goes through FUN_0002e638), but a hugger flying at the player that can't be shot for 1.8 seconds
feels wrong (Edward) - the port's own choice, in `Enemies::ReleaseFromEgg`.

Changed in zip 143, to check: **facehuggers no longer show through wall vents** (Edward: L111, and likely other
levels). The original draws a creature only when its cell's zones meet the zones the view walk took in
(FUN_00030304); a duct's cells - the cells with no face, where vent creatures wait - have none on L111 (all
5,774 of them, and all 11 of its duct huggers) and seldom share one with the room elsewhere. The port ran that
test only with the distance fade on, so with Render Distance (on in Modern On and both presets) the huggers
showed through the grilles. A creature in a duct cell now takes the test whatever the settings; creatures in
ordinary cells keep the old behaviour, so Render Distance still shows far-off creatures.

Changed in zip 142, to check:
- **Level music.** The music table is indexed by the original's level number, and that number is now traced:
  it is the index of the level file table at 0xa4dec (0x1069b reads it with the level number), whose 45 entries
  run 111, 112, 113, 122, 131, 114, 141, 115, ... (`Formats/LevelOrder.h`; the campaign order is its first 35).
  The port had guessed the manifest's order, which gave 27 levels the wrong track. Now the four levels on the
  main menu's track 2 are the bonus levels 113, 114, 115 and 155. 909 reads the word after the table, which
  is static data holding 15, so it plays track 15 (the current-track slot is the word after that).
- **Messages without the Live Minimap** start at the original's place, (0x10, 0x3a), still below the item
  boxes when there are any; with it they stay under the map.

Changed in zip 141, to check (from a second pass over the decompilation):
- **Ripley speaks** (new, `Audio/Speech.h`). The original has a speech bank, SFX/SPCH.TXT (the name is the
  pointer at 0x4de8, just before the per-level lists), played by FUN_000572e4: never in a network game,
  and not again for 0x8c passes after a line. The lines come on: being hurt off health (FUN_0003e618 - a
  remark by how much health is left, one for dying); weapon keys 3 and 4, half the time (FUN_0004d438);
  firing the flamethrower, 5 in 16 (FUN_0002c0a0); the queen hit (1 in 8), under 0x1a health, and killed
  (3 in 4); a face hugger killed (half the time); a battery switch with no battery (half the time); and,
  while a creature holds the pounce lock, a 4-in-8 chance each time a second cooldown runs out
  (FUN_00057338). Which line each id plays is the table at DAT_000ae0ac. NOT HEARD: the SPCH files are not
  in the test data here, so this wants a listen - if SPCH.TXT is missing, nothing plays.
- **Pickups make a sound** - the port had none. FUN_0003c6f4 plays 0x28 for most things and a weapon's
  own report for that weapon and its ammunition (`Pickups::SoundFor`).
- **"Battery required"** is printed when a battery switch is used without one (FUN_00036f4c); the port
  refused silently.
- **The message panel's timing is the original's** (the task at 0x3b0c8): one message at a time, a
  character a pass, a caret after it that blinks four on, four off once typed, held 0x28 passes; four
  slots, the newest into the highest free one and the lowest shown next, a fifth dropped. It used to show
  up to four lines at once at guessed speeds. Which action prints which notice is now traced (comment in
  `Screens/HudMessages.h`); the port's pairings were right.

Changed in zip 140, to check: **the motion tracker's sound** (Edward: crunchy, not blippy). The sweep is
stepped by the timer interrupt itself (FUN_00039f8c, called from the 69.74 Hz handler), so one sweep is
96 ticks, about 1.38 s; the port stepped it on the alternate world pass, which took twice that. The pulse
(FUN_0003a1d0 -> FUN_00040b2c with EBX set) halves the volume and goes through the general channels
(FUN_0005aed9), which won't start a sample still playing; it was on the player's channel and restarted every
sweep. The idle sample (1002moti) is four clicks 1.31 s apart over 5.2 s, so each restart landed on its third
click - a doubled tick. Now it plays through at half volume, and the contact tone (1003moti) likewise. The
dish's sweep animation runs twice as fast as before, which is the original's rate.

Changed in zip 102, to check: **no motion tracker in multiplayer**, as in the original (Edward). Its tracker
routine (FUN_0003a1d0) runs only with both network flags clear (DAT_000ae0a4 and DAT_000ae0a5), so neither
the dish nor its sweep is there in a network game. The original also moves the health bar to the bottom
right in multiplayer (FUN_0003aac8 / FUN_0003a7a4: 0xc6 in place of 0x16 when both flags are set) - left as
the single-player layout on purpose (Edward).

Changed in zip 101, to check: **bots a little slower** (Edward: they moved a little too fast). They walk
0x40-0x60 a tick by skill (was 0x50-0x78; the player's forward walk is 0x78), and sidestep at half that, as
the player's strafe is halved (it was their full speed, twice the player's).

Changed in zip 100, to check: **multiplayer starts (Edward: every map loaded into empty space).**
- **Players now start where the original puts them: a random path node.** The four Synthetic records the port
  used as starts (zip 94) are parked OUTSIDE each map, in cells with no faces - they are the bodies the
  original draws the other players with (their task, LAB_00035290, picks walk 0-7, hit 8/9, death 10/11 and
  firing 12-19 by view), not starts. Traced (the spawn at 0x402fc): in a multiplayer game the player goes to
  path node N, at the node's cell corner (node x, z << 9), with 100 health. N is random: masked to 0-127 at
  the level's start (0x108b6) and to 0-63 after a death (0x1034e), drawn again until it is below the level's
  node count; on L909 (the original's level 0x2c) node 0 is taken as node 1. Bots come back the same way.
  Every node of the ten maps was checked: all are on the map, in open cells, except L909's node 6, which is
  in a wall cell - OURS: such a node is drawn again. Tested: three bots on L900 all spawn on the floor
  (height 2048) and find each other.
- The single-player start is unchanged (the header's).

Changed in zip 98, to check: **doors that open as you walk up to them, and the player's trigger runner.**
- **Walk-up doors**, as in the original (Edward: match it). A trigger's "unlock door" (command 1) runs as
  the player walks onto its cells, no key needed; at the door's threshold it opens. Most doors in L113-L115,
  the multiplayer maps and the L3xx levels open this way, and on L111 door 5.
- **The player's trigger runner is now the original's** (FUN_00040ff0, `Triggers::OnPlayerTick`), run every
  tick with the use key's state instead of a walk-on run plus a separate use-key run:
  - on a new entry the effects, unlocks and lifts run; a switch (4) and a door's final opening (6) run only
    while the use key is held;
  - a chain that fails clears the latch, so it is tried again next tick - a door still moving takes the
    unlock as soon as it stops, and the use key works whenever it is pressed on the cell;
  - standing on, with the key held, only the switch and the opening are tried again.
- **L111's middle room** (Edward: the far door seemed to wait for the room to be cleared, then only opened on
  walking back towards the first door). Traced: there is no clear-the-room rule anywhere in the trigger
  commands. Door 4 (the way in, at 40,73) is opened with the use key from trigger 7's cells outside it; its
  open time is 40, so it holds 160 ticks and closes once you are more than 1024 away, and as its trigger
  cells are all outside, it can't be opened again from within. Door 5 (the way out, at 24,73, open time 0,
  stays open) is unlocked by trigger 13, the line of cells just inside door 4 (39,71-76), which also turns
  two wall panels (texture animators 5 and 6). In the original that happens the moment you walk in. The
  port made trigger doors wait for the use key, so door 5 only opened when you pressed it on that line -
  which is where you stand when going back to door 4.

Changed in zip 97, to check: **creatures coming out of wall vents, and the level scripts traced.**
- **Creatures in the ducts behind wall vents now come out**, as in the original - L111's huggers among them,
  and about 400 creatures across most levels (L112, L122, L131, L141, L154, L161-L162, L211-L213, L222,
  L231-L232, L262-L263, L331, L351, L381, L391). How the original does it, traced:
  - A duct is a cell with no face of its own: its first four bytes are FF FF FF FF on disk, and the level
    load writes 0 there in place of a face pointer (0x27983).
  - "Has the creature noticed the player" (FUN_00033a70) skips its view test for such a cell. A creature in a
    duct notices the player by distance alone - inside half its wake range, or all of it while the player's
    gun is still loud - and becomes alerted. (The cone test, FUN_00033a1c, has no such exception.)
  - It then walks to the player through the vent: a cell of attribute 1, which is a wall to the player but
    not to a creature (the creature mover, FUN_000315f0, refuses only 0x14-0x2c).
  - A trigger's "spawn monster" (FUN_0002f224) only adds to the creature's counter and spawns it at the
    threshold; it never alerts it. The port's guess (alert anything released into a duct) is gone.
  Tested on this machine: standing in L111's room at (19,82), the hugger in the duct at (15,82) noticed the
  player at 2048 units (half its wake range is 2433), came through the vent at (16,82) and leapt.
- **Creatures set off triggers** marked for them (flag 0x04, FUN_0004129c, run by the creature mover each
  time a creature crosses into another cell, unless dying). Only L231 uses it: its lifts 2 and 3 are called
  by a creature walking onto their cells.
- **A round, a grenade and a creature pass over a door's final opening (command 6) as well as a switch
  (4)**, and the chain's result carries over a pass-over, starting as a failure (see "Level scripts" below).
  Only two chains in the game are affected: L212's trigger 12 (shot-only, "open door 3") does nothing when
  shot, as in the original; L331's trigger 9 is a player trigger and is unchanged.

Changed in zip 96, to check: **bots, player limit, and the player look preview.**
- **The preview showed a hit frame for some views** (the Synthetic's 2, 3, 4 and 7, the Guard's 1, 2, 4, 6
  and 7). It decoded each view's first frame on its own, and a single frame can decode cleanly from the wrong
  section of the file; a whole animation only fits its own section, as in play. It now decodes each view's
  whole walk, walks on the spot and turns a view every half second, each frame stood on its own anchor.
  The layouts, from Edward's files: SYNTH.B16 has 20 sections, one per animation, all eight walking views
  its own; SOLDIER and GUARD have 8 and HANDLER 9 - five walking views (5-7 are 3-1 mirrored), then the
  hit and death animations. Their animations 11-13 (Handler 12-14) have no frames in these files at all.
- **Player limit** (Start Multiplayer Game): 4-8, bots included; the original's four is the default. (Starts: see zip 100 -
  a random path node, as in the original.) The protocol is now version 3 (eight places, and a bot flag in the roster).
- **Bots** (Start Multiplayer Game): NONE, or 3 up to the limit less one (always room for the host), at skill
  1-5. Saved with the limit (MultiplayerPlayerLimit, MultiplayerBots, MultiplayerBotSkill). The host runs them
  (`Game/Bots.h`); each takes a player place, so everyone sees, shoots and is shot by them as by a player, and
  their frags count in the roster. A player joining a full game takes a bot's place, and a bot comes back when
  they leave. Named BOT 1, BOT 2 and so on, in the four looks in turn.
  How they play - a variant of the Synthetic's task: follow the path network toward the nearest player
  (the flow field's walk, FUN_000281cc / FUN_00033114), and once there is a clear line (as FUN_0003231c, out
  to 0x4000) turn to them, wait their reaction time and fire a pulse rifle round from the hip (0x240, a
  gunner's height); close in they sidestep. They move with the player's own mover, take a quarter of a
  round's damage as a player does, and come back after about three seconds. Skill sets reaction time
  (1.0 s at 1 to 0.2 s at 5), aim error, rate of fire, turning and walking speed (up to the player's walk).
  Tested on this machine: five bots on L900 for 40 seconds found each other and the host and scored 16 frags.

Changed in zip 94, to check: **multiplayer, players' looks, starts, shots and chat.**
- **The players are Synthetics in the original.** Every multiplayer map (L900-L909) has exactly four
  creature records, all type 0x0d, the Synthetic; FUN_0002e638's case 0xd spawns them with a task of their
  own, and in a multiplayer game types 0xb and 0x0a are left out of cell occupancy. They are parked
  outside the map: the other players' bodies (corrected in zip 100; they are not starts).
- **Player starts:** WRONG in zip 94 (the records outside the map, so every map loaded into empty space);
  see zip 100. The records are not spawned as creatures.
- **Player look:** Multiplayer Options has a new last row, PLAYER: < SYNTHETIC >, changed with Left/Right
  or Enter: Synthetic (the original's), Soldier, Guard or Handler. The chosen creature turns on the right
  of the screen, a view every quarter second. It is saved (MultiplayerSkin) along with your name
  (MultiplayerName), and sent when joining; the protocol is now version 2. Room is left for more looks.
- **Other players** are drawn as that creature, with its walking animation while they move, from the view
  that matches the way they face, as a creature is (FUN_000314b8); they were a coloured column.
- **Their shots** are seen: each round fired is sent and flies on the other machines, striking the level
  (walls, glass, crates) as it does on theirs; only the machine that fired it decides whether it hit a
  player.
- **Chat:** F2-F9 send the messages set in Multiplayer Options; everyone sees "NAME: message".

Changed in zip 93, to check: **multiplayer, first version.**
- **Networking** (`src/Net`): the original's IPX packet loop (FUN_00054a60, types 4-0x16, four 0x3c-byte
  player records at 0x402b50) can't run on today's networks, so the port does the same job over UDP: a
  host (player 1) and up to three more, the original's four. Port 27960. Tested on this machine: joining,
  each player's position passed on to the others, hits, frags, a fifth player turned away, a silent player
  dropped (after 30 seconds, so the pause menu - which stops the game loop - doesn't drop anyone), leaving.
- **Start Multiplayer Game** hosts: "Start at level" 1-10 is L900-L909, "Name Of Game" is what others see.
  **Join Multiplayer Game** lists the games on the local network in the original's five slots as they
  answer, plus an ADDRESS line (Enter to type, e.g. 192.168.1.20 or a host name, :port optional) for one
  further away; Enter joins, and the host's level loads.
- **In play:** other players are drawn and can be shot; a hit is sent to the player hit, who takes a
  quarter of it through the armour, as the original's type 8 does (FUN_0003e5c4, cause 5). A death is
  scored to whoever last hit you (anything else counts against you) and you start again at the level's
  start with 100 health instead of the game ending. Joins, leaves, frags and losing the host show as HUD
  messages; losing the host ends the level. Your name is the one in Multiplayer Options.

Changed in zip 92, to check:
- **Held sounds.** A vent's jet holds its sound while it jets: steam and flame are looping samples, started
  through FUN_00040c38's mode 2 (half volume at the vent, fading to almost nothing 0x1e00 away) and stopped by
  the vent's task when the jet stops, goes out of view or range, is switched off or is knocked back to dormant
  (the original loses the sound in that last case). They play on voices of their own, at most six, which other
  sounds never cut off. They used to play once as the jet started.
- **The light's sound 0x18** (1202-nit) is not a hum: the original plays it once, on the player's channel, as
  the lamp or goggles reach full strength 32 ticks on (0x29e37), and cuts it off if the light runs out first.
  The port never played it.
- **Lift sounds** come from the lift, by distance (FUN_00040c38's mode 0, or 3 when the player's trigger set it
  off), instead of at full volume from anywhere. The original never plays the lift-running loop (3611lrun).
- **Sounds on Linux and macOS:** the sound bank's names are mixed case and the disc's upper case, so on a
  case-sensitive file system most samples were not found; the SFX folder is now searched without regard to
  case.
- **Explosions' colour** (FUN_000429f0): within 0x1000 they are drawn in (0x80, light 0's green, light 0's
  blue) - a little cool, more so in a flash - and past it faded by distance as the original does (FUN_0004ecdc
  at d * 4 - 0x1200, from about 0x11c8 to the 0x1e00 cut) instead of by the level's fog. The colour the
  original fades is the explosion task's +0xa8, which nothing sets (task blocks are reused uncleared), so the
  port fades the near colour.
- **The draw limit for models and creatures:** doors, lifts, crates, switches, pickups and creatures are drawn
  only when their cell's zones are among those the view walk took in, as every one of the original's draws
  tests (FUN_00028f00, FUN_00041ba4, FUN_0003765c and its siblings, FUN_0003c6f4, FUN_00030304). Particles
  and explosions have no such test. Off with Render Distance on, like the level's.

Changed in zip 91 (review and optimisation pass), to check:
- **Creatures' distances and bearings** are over a hundred times cheaper: the square root behind them
  (FUN_0004de04's 256-entry table) counted its root up one step at a time, up to 16,000 steps a call, for every
  creature every tick. The table is now built once; every entry is checked against the old count, and the
  emulator-checked values still match.
- **A light change** (a flicker, the lamp or goggles coming up, a flash) recolours the level's vertices from the
  light table instead of building the level again: about 0.35 ms where it was 1.3 (and 2.6 before zip 86). An
  animated texture still rebuilds. Renders after flicker, the goggles and a flash are byte for byte the same as
  before.
- A weapon whose graphic is missing is no longer looked for, and logged, every frame; the tick's cell
  occupancy reuses its buffers instead of allocating two map-sized arrays a tick.
- clang-tidy (bugprone, performance and the static analyser, headers included) over all 98 files found
  nothing else that needed changing.

Changed in zip 90, to check:
- **Modern > Level Timer** (requested, for speedrunners): the mission assessment shows "Time" (the level, from
  its first tick to the End Level trigger) and "Run" (every level played to its assessment since the game was
  started or a save loaded, failed missions included) on one line under the bars, with "press any key" moved
  to the bottom. Game time: one tick's length for each logic tick the player ran, so pauses, loading and the
  screens between levels never count. Off by default and in no preset. The times also go to the console.
  Loading a save starts a new run total; a broken run is added up by hand.

Changed in zip 89, to check:
- **Bullets** point the way they fly. They were strips centred on the round and turned a quarter-turn out, so a
  shot fired ahead lay across the screen. Now each is the original's line (FUN_0002d3e4): from the round to
  position + velocity (+ velocity/2 for the pistol), one pixel wide, coloured from the level's lights 0 and 1:
  the pistol yellow to white, the pulse rifle teal to white, the smartgun cyan to white, a creature's dark red
  to white (they were all white). The shotgun's pellets are not drawn, as in the original (FUN_0002d6ec).
  The original leaves rounds out at its lower detail settings (DAT_000a63fc: the player's at 2, creatures' at
  1 and 2, 1 being its default); the port has no such setting and draws them all, as its highest does.

Changed in zips 87-88, to check:
- **Creatures attack up close again** (zip 87): every creature but the gunners had its line to the player
  cleared each tick (the gunners' ray test's `else` sat after the ground test), so huggers never pounced and
  no close attacker reached its attack. Confirmed by Edward for the huggers.
- **Damaged level files** (zip 88): a player reported `BndParser: unexpected end of data reading tag` on L141,
  which only an empty or nearly empty L141LEV.MAP or 141GFX.B16 gives. The cause was theirs: a "play from the
  CD" install, whose level files never reached the hard drive; the archive.org copy works. Made sturdier anyway:
  the byte patcher writes beside the file and moves the result over it (writing in place emptied the file
  first, so an interrupted write could leave it empty), the installer counts a copy whose size differs from
  the disc's as failed, and a level too short to read says which file and asks for it to be copied from the
  disc again.

Changed in zip 86, to check:
- **The draw limit.** The level draws only the cells the original's view walk takes in from the camera's cell
  (0x2745b), out to its last ring (14 cells): about 4% of a level's faces in a view, against all of them before.
  Each cell's faces are its run from bytes 0-3 to the face whose +0x13 has bit 0x80 (an exact split of every
  level's faces). The cones widen to the port's wider screen, the first two rings are taken whole, and each
  ring adds a cell's width, so nothing at the screen's edges drops out; looking at a straight corridor at 45
  degrees, its far end now stops where the original's does, before the fog has hidden it. With Render Distance
  on (no fog) the whole level is drawn as before.
- **Loading:** the "loading" screen holds for one second (two before), and each model file is parsed once for
  all the models in it rather than once per model.
- **Speed:** a light or texture change rebuilds the level in one walk over the faces (three before) and sends it
  in one upload (up to fifteen); the frame, sprite and culling uploads reuse their buffers.

Changed in zip 85, to check:
- **Models lit by their cell.** Crates, switches, pickups, doors, lifts and anything thrown take the light of
  the cell they stand in (its byte 0x0e; FUN_000269b8 and its siblings), as do the creatures' sprites
  (FUN_0002fb84). They were all at full brightness. The model shader has a new tint uniform: the Vulkan and
  Metal shaders are rebuilt here; the Direct3D one is compiled from the HLSL by dxc when building on Windows.
- **The map** shows what the view walk has seen (every cell it takes in, not a 3x3 patch round the player), in
  the areas the player has stood in; the Auto Mapper shows the whole of each discovered area rather than the
  whole level (0x2745b, FUN_00043078). Every cell of L111 is in area 0, the one counted from the start, so
  there the Auto Mapper shows the whole level, as in the original. Most other levels have 1 to 21 small extra
  areas (tens to hundreds of cells each; 21 on L331), which look like the secret areas.
- **The shoulder lamp and night-vision goggles** can be used: Enter on the pause menu's Shoulder Lamp entry
  lights a lamp, or goggles if there is no lamp (FUN_00044b48). The lamp is a warm light, the goggles a
  green-blue one; they come up over 32 ticks, last 0x708 and 0xa8c ticks, and fade over 64 (FUN_00029d94).
  Each pickup adds one.
- **Explosives** follow the original's rules for what they hit (FUN_0002a2d8, FUN_0002a628): any creature but
  the queen is killed outright and sprays 0x40 big drops of blood; an object they strike loses 0x140; walls
  and windows (0x15, 0x1c, 0x1d) and objects within 0x200 of the floor set them off; they set off the cell
  triggers a bullet would, and a handler's grenade its own (flag 8). Ordinary wall cells don't stop them, in
  the original either.
- **Creature sprites** are drawn at each type's own scale (+0xb4, 7.6 to 11 world units a pixel; 8 before)
  and placed across the view by each frame's own x offset.
- **Sparks and tracers** keep the original's on-screen size (a 2x2 pixel spark, a one-pixel line).
- **A creature's dropped item** starts 0x200 above the floor.
- **Run Mode** is a toggle, as Caps Lock is in the original.

Still open:
- **CD music from a real drive on Linux and macOS:** untested.
- **Creature scripting** still feels a little off to Edward. The timing is the original's own: every creature
  type runs its own animation scripts (EnemyAnimSequences.h) and its thresholds come from its level record,
  so a note of what looks wrong, and where, is what's needed to go further.

## 2. Audit against the original (zips 84-85)

Method: every routine the port cites was compared with the decompile where it touches what is seen or played,
and every game-side routine the port never cites (about 240 of the 1,242 Ghidra found; the rest are the C
library, the sound and video drivers and the DOS extender) was looked at to see what it does.

### Known to be missing
1. **Multiplayer: a working version is in (zips 93-94); see "Multiplayer" below for what is still to do.**

### Scratched (Edward): known differences, not to be done
- **The detail setting** (DAT_000a63fc, 0-2, the original's default 1, saved in its config): at 1 it leaves
  out the creatures' rounds and at 2 the player's too (FUN_0002d6ec); 2 also sets DAT_000b0cc1 bit 0x80. The
  port has no such setting and draws everything, as the original's highest setting does.
- **The pause menu's zoomed map** (FUN_00044b48's entry 0): a 28-cell window round the player. The port's
  pause map shows the whole level.

### Inferred, or the port's own on purpose
1. **HUD:** some icon artwork and the message presentation are the port's; which action prints which message
   is inferred from the text; a one-shot gate's reset isn't traced.
2. **Creature sound cues** are cut past 0x1400 or out of sight (the original only quietens them) - asked for
   in play. (A creature in a wall vent's duct now notices the player as the original does, zip 97, instead of
   coming out alerted.)
3. **Casings** vanish at the floor; the original's fall through it out of sight.
4. **Spawn grace** (zip 145): a creature out of an egg or a colonist can be hurt at once; the original gives it
   the same 0x40 ticks as every other new creature.
5. The assessment bars' colours, routine 14 on level faces, L371's lifts 6-9, the weapon noise value, the
   shatter launch speed, mouse sensitivity and two settings defaults; open question A (pistol rounds against a
   standing hugger).

### Settled in this pass
- The neutral light value is 0x80 (an effect near the player is drawn in 0x80; every level's light 0 is
  128,128,128) - the port already used it.
- Pickup 0x0f (ID badges, 0xae2) is counted and copied once into a value nothing reads (0x14c78): it does
  nothing in the original either. Pickup 7 is the batteries, already in.
- The weapon view's frame offsets, scripts and anchor are all the original's (`WeaponData.h`); its comments
  were out of date.
- Creature animation timing and attack timing come from the scripts for every creature type; the fixed values
  in `Enemies.h` are fallbacks nothing reaches.

### Creature AI audit (zip 158, v0.9.7)
Four agents went through the creature routines (FUN_000314b8 to FUN_000364d4) against the port, and a fifth
reviewed the port's AI code. Fixed in zip 158, each checked in the disassembly:
- **Walking backwards and sideways:** an idle creature picks its walk view again every tick, facing the
  player (0x343fe-0x34424); the port kept the view from when it stopped. And the wall probes now lead from
  the position after this tick's step (0x31607-0x3162c), so a creature no longer stops a step short and turns.
- A creature that stops while rising falls back (0x32f4c).
- The tasks that run every pass (eggs, face huggers' hold, the queen, colonists, vents) now do; only the
  common creature task runs every other pass (`[0x6164]&1`, 0x342c1).
- **Face huggers:** one from an egg leaps out on animation 10 (0x357d0); one from a crate leaps out too
  (speed 0x40, lift 0x60) instead of walking; a hold lasts 0x40 ticks, costs 1 health a tick, then it lets go
  and falls; a waiting creature wakes on either sight line (the floor one or the ray), not just its own.
- A creature with a pickup throws it out as it dies (0x30b78 → FUN_0003bc9c; not eggs, type 7 or vents).

Left from that audit, to look at:
1. The three wall probes' spread test is max(probe 0, probe 1) against probe 2; which port probe is which is
   unclear.
2. The rise and headroom tests use the creature's Y, the port the floor's.
3. An egg reacts to a hit by its phase, not its state, and waits out the hit cooldown.
4. The idle and attack timers (+0x52, +0x68) count down in every state, the port's only in some.
5. Recovering from a hit returns a tick late.
6. Gunners: CHASE falls back to ATTACK, ATTACK makes no reach test on the ray, and the end of ACT prefers a
   reposition.
7. A co-op host picks the walk views against the AI's target, not each machine's own player.
8. A few random draws the original doesn't make (the random sequence drifts).
9. The queen's alert needs the sight cone.
10. The walk view is chosen a tick late; a hug's landing spot can be up to 0x200 off; whether the egg's
    hugger inherits the egg's end bit is unsure.

### Feel audit, round 3 (zip 166, v0.9.9)
Six agents compared the original with the port for what makes play feel off: timing and frame rate, the
player's movement, creature physics (and L232's pit), creature decisions, weapons and sound, and the world.
Fixed in zip 166, each checked in the code: falling and climbing (Game/PlayerFall.h, 0x40040/0x3eafc/0x3ed70)
with landing damage; the mover's reference height is the floor before the move; no movement while dying;
the ramp pitch windows in the port's yaw; mouse turning drawn once; every one-shot sound flushed (SDL3 kept a
finished sound "playing" - the smart gun's lost report, random missing sounds, the flamethrower's loop); the
weapons' frame -> image maps and PULSE.B16's section order (WeaponData.h); the first animation step in
PlayState (FUN_000400fc) and cues held until played; the weapon switch every pass, 9 down + 8 up, no firing
while busy; the lamp's sound on a general voice; the walk view picked after the turn (Agent::pickView); no
node scatter for a near or far node; the creatures' climb and headroom from their own Y and the original's
spread test; their timers in every state; the queen's cone; Hard's revival of bodies far off (0x3431b); doors'
sounds and their 0x200 noise; light modes 2, 3 and 5 and the unarmed reload; lights 0 and 1 outside the
flash; "lift activated" every time; tracker blips on cells; flame/jet flicker per tick; triggers and pickups
at most once per tick; bots at the players' rate.

**L232's pit.** The alien that rose to the walkway did so by the original's own arithmetic: a step refused by a
side probe is clamped from the lead probe's cell (FUN_000315b4 / FUN_00031ab8), which can push a creature back
across into a cell no probe tested, and the next tick stands it on that cell's floor - here the bridge gap
(cells 22-24, 29-32) beside a walkway at 0x600. Simulated on L232's data, it happens with the port's mover and
with an original-exact one alike (about every 5-6 minutes of steady traffic through the gap). Not changed:
to settle, stand at (21,30) or (25,30) in DOSBox while dogs run through the gap. If it never happens there, a
guard (keep the old position when the clamped cell's floor is over 0x100 above the creature) is the fix.

Left from that audit, to look at:
1. **Weapon pacing - done (zip 167, Edward):** the default is now 2, the original under -so (the weapon every
   pass); it was 3, two passes of three, firing and the weapon's animation at 2/3 of the world's speed.
2. **Gunners (types 0xb-0xe) - done (zip 175):** CHASE falls back to ATTACK when all pickers fail; ATTACK fires
   on the ray with no reach test in any mode below 3; the end of ACT fires again from the near band but first
   tries to close in from the middle band; mode-0 contact uses the ground line (0x344c2, 0x3477d, 0x34930,
   0x34534).
3. Rounds hit before creatures move in a pass (task priority 0x28 before 0x32): the port runs creatures first,
   so every flinch, push and death lands a tick late.
4. The egg's hit by its phase, and its recovery waiting out the hit cooldown (0x311f7, 0x357ea).
5. **The hugger's landing spot after a hug - done (zip 175):** random within +-0x200 of the player, retried
   until clear (0x3093d-0x30a28).
6. The light flash is lost on a frame with two or more ticks (below about 35 fps); the eye's bob, pitch and the
   world's objects aren't interpolated between ticks.
7. The player's step: the original floors each part of the move separately (sar 12); the port rounds the sum.
   The shot fires before the move in the original, after it in the port.
8. Switches: a thrown switch flashes for 40 passes before it settles, the idle blink is 17 passes per switch on
   its own clock, and 0x5c plays twice (0x3846c, 0x380f4).
9. Speed Compensation (Modern) runs messages and switch timers at half rate (lights and animators every pass
   since zip 182; the noise timer once a frame since zip 181).
10. The seismic charge and grenade aren't tied to the weapon pass; the reload clip sounds look port-own.

### Every routine, round 4 (zip 176, v0.9.9)
Fifteen agents compared each block of the program with the port. Fixed in zip 176, each checked in the
disassembly: strafe + turn (0x3f0xx `mov edx,4/8`); weapon keys gated on the switch, first key wins; Next Weapon
only when idle; "Run Mode" (FUN_0003e698); the Pause/Break freeze (FUN_0004f7b0/4f81c/101f8, font A at
(0x84,0x70), music held); use key on its press for triggers; the pulse rifle kept with grenades; a dry weapon
with nothing to change to -> pistol with one round; smart gun spare speeds; pickups' flight (FUN_0003c258,
DroppedPickups::Step) and collection in the air; one crate explosion, scatter only for 0x15/0x1d; 0x21-0x25 at
scale 1; fragments' gravity, rest height and radial spread (0x2e2dd, FUN_0002b534); gravity after the move and
explosives moved first (FUN_00047524 at 0x2d958); tracers by difficulty (FUN_0002d6ec / FUN_00013078); the
explosive's zone test (FUN_0002a628); the blast rings (FUN_000368c8); light mode 4 flat and the byte wraps
(light toggle, command 9); door notices; the lift's byte dwell; release heights from eggs and colonists;
perception before the lines; the hug bob; the vent's hit arm after its culls; the queen's chain on her first
state-8 tick; the chapter films and GAMEOVER (main.cpp); no assessment for bonus levels and L321-L325
(Progression::SkipsAssessment); the retry inventory (FUN_00017a68, Pickups::RetryInventory); the attacker
reset on every damage entry; the sound curve (0x5b032: ((v>>3)*slider*10)>>10, held at 0x63), the fixed path's
overlap (FUN_0005b0a6), 7 pool voices + the player's, a new sound dropped when all are busy.

Left from that review, to look at:
1. **Screen fades - done (zip 177).** Formats/ScreenFade.h holds FUN_0004eec0/4eefc/4ef64/4f020: in, 5 steps
   of 0x55 off each colour; out, 25 steps of 11 (44 for a colour with a channel over 0x7e); black held after
   an out. Applied per colour to the level's vertices (on upload), the models' tints, the sprites (not the
   half-blended ones) and the weapon's light; the HUD's layers, tracker and map at the neutral rate; 2D
   screens by a multiply over the frame (ScreenFadeDraw). Wired: the level (in at the start; out for 17
   passes on every end but a closed window - the world held still meanwhile, where the original runs it with
   the last input), the Mission Assessment (in, out in full), the end-level prompt (30 passes black, in, out).
   Zip 178: the main menu - in as it opens (FUN_00010e38, 0x1150b; not when coming back from its own pages:
   MenuController::SkipNextFadeIn), out when it starts a game (0x12f70, Start Game and Level Select); the
   load screen out once a save is chosen (FUN_00016dc8, 0x17033; a load from the pause menu then skips the
   level's own fade out). Zip 179: a network respawn - out on the death (0x1038a), the
   respawn once the fade is done (0x3eefe), in after it (FUN_000402c0, 0x40325); OURS: no "press a key" wait
   between, as before. Zip 180: the attract demo's start (0x13802) and the multiplayer results
   (FUN_0001560c). One step a drawn
   frame, at most 34.87 a second.
2. **Done in zip 180 - the muzzle test** (FUN_0002b534): a player's round is tested at the muzzle and one step on before it is
   linked, freed silently on a hit. The port starts it at the muzzle untested, so it reaches one step less and
   misses a target pressed against the muzzle. Needs a silent mode in the particle callback.
3. **Save names** (FUN_000170fc / FUN_00015c70): the original asks for a name; the port uses DefaultName.
4. **The map without the Auto Mapper** (FUN_00043078): no crates, and doors in the outline colour. The port's
   map was matched to screenshots by count (Edward) - check which mapper state they were taken in first.
5. **Crate shards** (FUN_000464ec): the original zeroes the centre and makes only two corners relative, so every
   piece starts at the crate's origin - spiky shards. The port's are clean quarters. Visual; compare first.
6. The queen's 2x from an explosive depends on its +0x1d byte, which the throw never sets (the reused slot's
   value); the port always doubles, as a fresh slot does.
7. Decisions for Edward, not changed: the carried-item stack's place and art (the original's right column), the
   message font (font A), font A's digit advance, the assessment's count skip, the briefing's typewriter, the
   mouse rate (the original halves X), the attract demos, deathmatch's weapon loss and the results screen.

### Attract demos and the multiplayer results (zip 180)
- Demos (Game/DemoPlayback.h): GFX/DEMO111/211/311.BIN, 900 input words each (DAT_000b0cc8), one a pass of
  the player's task (0x3eff4 -> FUN_00010928), 0xffff past the end (cc0 | 8). The menu's idle count (0x6d6
  frames, 0x1376c) steps the cycle at 0x62c4: title sequence, 111, title, 211, title, 311. Lowest difficulty
  (0x1097e), default input bits (0x10998), RNG reseeded at every level start (0x1072d from 0x4dd0) - so a demo
  replays the same in the original at a given frame rate. A word is read every pass (n = c/2 + 1 passes a
  frame of c interrupts), so the walk is the same at any frame rate; what changes with it is what runs on the
  last or odd passes only (firing, creatures). The port takes one word a player tick (69.74 Hz, a pass at the
  design point): 900 words, 12.9 s. The original in DOSBox (cycles 120000) drew a frame every three interrupts,
  two passes a frame, so its 1.1.1 demo took about 19 s of wall clock.
- 1.1.1 compared, port against DOSBox (zip 181). Traced with a per-word log of the player and the creatures:
  1. The port played the demo under its default -so pacing (one pass per two interrupts, a creature tick
     every pass). The recordings were made with speed compensation on (two passes a frame, the creatures on
     one), so every recorded word got a whole creature tick instead of half: the first hugger closed twice as
     fast. FIXED: a demo now plays with speed compensation on and Faster Xenomorphs off.
  2. The creatures' pass was the first of each pair; the original's is the second (the pass counter runs
     down to 1 and `test [0x6164], 1` picks pass 1, the drawing pass, the same pass as firing). FIXED.
  3. The weapon noise (DAT_000b0adc) counted down every pass; FUN_0003e698 runs on the last pass only
     (0x3ed4b, 0x3ee2a, 0x400d9), so a noise lasts its count in frames. FIXED. (A door setting off from shut
     stores 0x200 there too, 0x29243 - so the first door's noise is what wakes L111's first hugger from
     8396 out, its record's own +0x50, rather than half that.)
  After these the walk matches much further: the first hugger now leaps (as it does in the original, ~4.2 s
  into its recording), the clips and the 9mm ammunition are picked up (060, then 090) and health stays near
  100. What still parts: the original's rounds hit the hugger mid-leap; the port's pass 350-450 units to its
  side, because it came up a different line (its waypoints are random draws, FUN_00032fcc / FUN_000333c8 /
  FUN_00033ad0), lands its hit (word 236, cause 4), and the run ends short of the terminal at 92.
- The generator (zip 182, Game/OriginalRandom.h): FUN_000100ec ported exactly - six words at 0x109b0, seeded
  from the constant table at 0xa4dd0 (0xabcd0123, 0x10, 0xf0ad0000, 0xda0e0, 1, 0x1aa01001) at every level
  start (0x1072d). One shared stream: Particles::Rng (rounds, casings, blood, glass, fuses, drops, shatter,
  explosions), the creatures' draws (was an LCG seeded 0x1234567), the lights (two draws a pass, 0x29f98 -
  was one SDL_rand a creature pass), the texture animations' random holds (FUN_00042d7c opcodes 7-10), the
  speech choices (were SDL_rand). Level start in the original's order: reseed, the spawns (FUN_0002f490; a
  colonist's draw in FUN_0002e638, 0x2ee7f), the texture animations run to their first frames
  (FUN_00042fac), one draw at 0x108b6. FUN_0002f3b0's draws are behind its type remap (0x23fd78, the
  identity in play) and FUN_0003b5a0's are network only, so neither draws.
  The lights' and animations' tasks have no pass test, so they now tick every pass, not on the creature pass
  (item 9 under "round 3" below, for those two).
  RESULT on 1.1.1: health 100 to the end, the first hugger killed in its leap, the cartridges, the clips and
  the 9mm ammunition (060, 057, 056, 090), the WY corridor and the barrels to the terminal - the original's
  walk. They part at the terminal (words 703-707, use held): the original gets "Door powered up" and goes
  through the door; the port's player slides along z 11831 and is not on the terminal's trigger cell.
  LEFT: (1) the terminal - where the port's player stands at word 703 against the original (a collision or
  slide difference); (2) the order of the draws inside a pass - the original's task list order (by each
  task's priority, FUN_000124f4) against the port's fixed order; (3) the draws the original makes while
  drawing (the jets' and flames' frames, picked per particle drawn, FUN_0002d6ec family): the port picks those
  from a hash so the stream does not depend on what is in view; (4) multiplayer spawn points (MultiplayerSpawn,
  its own generator) and the bots (OURS) stay off the stream.
- Results (Screens/MultiplayerResultsScreen): FUN_0001560c / FUN_00015228, layout exact for up to four players;
  OURS: eight players (columns close up), and no "Waiting for players" handshake between machines.

### Edward's list (zip 183)
- Done: the six routine-3 floor triangles (L111/L900 face 9040, L131 2476/2494/2989/3007) - routine 3 is in no
  draw table, so they were holes in the original too; routine 2 now, L131's texture 191, L111's 18. L381's
  first see-through floor (faces 3283/3099 half-turned, 2850/2860 textures swapped). L906's 53 converted
  export remaps taken out. Modern: Speed Compensation removed (value 9 retired). Pickups ride lifts.
  MissingFaces CRCs for L131, L381 and L906 remade; LevelCleanupList and TextureBlankList regenerated (L361 and
  361GFX now listed too - they had been left out).
- Zip 184: L906's 36 bridge-side faces (texture 117, from Edward's FaceLog) turned a quarter-turn clockwise,
  (d, a, b, c); zip 185: 13 of them mirrored (routine 0 -> 2): 5361, 5365, 5369, 5572, 5934, 6641, 6825, 7809,
  7813, 7817, 8558, 8576, 8580. Zip 186: the side at x -10240, 6722, 6822, 6873, 6924, 6992, 7071 turned
  clockwise, 6722, 6873, 6992 mirrored too; 28 faces flipped vertically ((c, d, a, b) with the routine toggled
  0 <-> 2: 4508, 4524, 5343, 5359 and the far side 8627-10924); the side at x -12288, 6716, 6816, 6867, 6918,
  6986, 7065 turned clockwise, 6816, 6918, 7065 mirrored too. The "missing" face between 10560 and 10945 is
  the shipped face 10899 (0x50BD8), wound the wrong way so it faced away (the old fix list's "still isn't
  visible"): turned to run as its neighbours, texture 217 (patch 10's 0x50BE8 changed from 117). Edward: L906
  done for now; the other levels to follow.
- Zip 186: L131's four floor triangles copy their counterparts round the other console (2476 <- 4544,
  2989 <- 4972, 2494 <- 4562, 3007 <- 4990): texture 191, routine 1, corners rotated to sit as theirs do. ALTViewer's patch button carries every patch
  of zips 183-184, and its MissingFaces.cs the new CRCs.
- Answered: (1) yes, add the object-record removal stage; (2) the lift is the bottom-left one of L381's group on
  the minimap; (4) the invisible wall is reported on several levels. (3) Edward is still looking.
- Open, waiting on Edward: (1) done in zip 189: L906's duplicate box - crate 9 at cell 57,79 (empty) on crate 8 (drop 1);
  removing a record needs a new stage (the file shortens, crates 10-22 renumber, later offsets move; only logic
  3 names an object, crate 2, so it is safe); (2) L381's lift that starts up - lift 12 (54,32: floor 0, travel
  84, at the top, threshold 2) is the odd one among the lifts under the see-through floor (0-11, 15: floor 56,
  travel 24, at the bottom); (3) L381's lift textures and the see-through floors' corners, to copy the first
  floor's fix onto the rest; (4) the "invisible wall" when a lift is activated - nothing marks a moving lift's
  cells; which lift?
- Demo 1.1.1, word 703: the player slides along z 11831 and misses the terminal's trigger cell.
- Zip 187: L381's lift platform (L000, all 13 of the 4 x 4 lifts): corner faces 1 and 14 mirrored from 7 and 8
  (Edward picked it from rendered options). The original cannot draw it: FUN_00041a20 rewrites every lift face's
  +0x13 byte to routine 0, 1 or 2 (from +0x12: < 2 -> 0, 0x0b -> 2, else 1), all culled, and a mirrored triangle
  must be turned over (every rotation and flag was tried: a triangle facing the right way only shows the x0y1-x1y0
  halves with one handedness, the x0y0-x1y1 halves with the other). So it is ALTEngine's alone: a new kind of
  stage-5 file fix, EngineFilePatches.json "modelFaces" (Formats/EngineModelFaceEdits), which turns the face over
  and sets +0x13 to 5 (ENGINE_DOUBLE_SIDED; 0 on all 4,430 shipped door/lift faces, never read by the original);
  door and lift meshes draw a marked face from both sides (BuildRenderMeshPerGroup, honourEngineMarker). Found by
  section and face, made after the cleanup and blanking, taken out at the start of every run before the cleaned
  copies are set aside; checked with the cleanup on and off and run twice each. No global file changes, so no
  CRC or list to remake.
- Zip 188: L381's 22 see-through floors (Patch 75, texture stage, global): ovals left, left, right, left, right,
  right by column (54, 59, 64, 72, 77, 82; Edward from rendered sheets); floors 6, 11, 15, 17, 18, 20, 22 mirrored
  whole (quads keep winding, routine 12<->34 / 30<->32; triangles reversed, routine 13 = 0x224e8 projects with
  0x48924 and never tests facing, as routine 5); floor 14's top-right triangle mirrored from its bottom-right.
  97 faces. Open: floor 14's two left triangles (no corner order or nearby tile looked right to Edward); floor 22's
  two left triangles use texture 0 (page 0) in the shipped file. recrc.sh now takes ALTEngine's model face edits
  out before reading a CRC (they are made after the missing faces).
- Zip 189: the object-record removal stage (Formats/ObjectRemoval, ALTViewer BinaryUtility.RemoveMapObject;
  Patches.json "objectRemovals", stage 1 after the model removals). L906's crate 9 (cell 57,79, the copy of crate 8
  without its pickup) removed: 16 bytes at 0x7ED40, count 23 -> 22, crates 10-22 renumbered (only logic 3 names an
  object, crate 2). Patch 10's three edits past it moved down 16 (0x801C2/0x80172/0x80262 -> 0x801B2/0x80162/
  0x80252); L906 MissingFaces CRCs remade; checked byte for byte against the old patched file less the record, and
  the C# copy run under mono on the real file.
- Zip 191: version 1.0.0 (PATCH-NOTES: 0.9.9 is the testers' build, commit bdf3b81 of 17 November 01:57; 1.0.0
  holds everything since). L371's squashed-quad corners double-sided (Notes/uv-review-log.md): patches 51-53 routine
  2 -> 6 on 28 faces, patch 54 face 6064 0 -> 4; L371 CRCs remade.
- Zip 192: the invisible walls on lifts (L141 Garage's big lift, Edward's video; L154 near face 4941) were objects
  placed before the lifts. The original's level start runs FUN_00042550 (the lifts, FUN_000423e8: cells take the
  start floor) before FUN_00037638 (the objects, FUN_00037184: each placed on its cell's floor); the port placed
  the objects first, so on a lift that starts at the top they sat at the shaft's floor, under the platform, still
  marking their cells. L141: lift 7's switch (object 47, type 0x16) in cell 56,93 (its attribute 1 goes with the
  switch - L903, which has no switch there, has 0; a patch clearing it was made and taken back out). L154: lift 0's
  crates 0-2. Also L351 lifts 2 and 4, L371 lift 3, L908 lift 4 (objects on lifts that start at the top; on the
  lifts that start at the bottom nothing changes). GameplayScreen now runs Lifts::Build before the object loop.
- Open (Edward): global patches that may not suit the original should be separated like this one. The only
  known candidate: the "mirrored, other half" quads ((a, b, c, c) with routine 2, Notes/uv-review-log.md), which
  are unverified in DOS.

## 3. Code health

Done in zip 81:
1. **The old creature movement path is gone** (`Enemies.h`): the turn-then-walk movement, its melee leap and
   ranged attack, `TURN_RATE`, `ALIGN_BEFORE_MOVING`, `SPEED_SCALE`, and the fields only it used. Every monster
   type in the data (1-14, 0x10-0x13) has its own task, so `Tick` now requires the AI world. The tests that drove
   the old path run the real tasks on an open-floor world (`tests/TestWorld.h`); one that described the old
   path's rule (a burster's damage only on landing) is dropped, since the common task lands the hit when the
   attack's script says. `BARREL_HEALTH_UNKNOWN`, `REST_SECTION` and `FRAME_DURATION_GUESS` are gone too
   (`NON_LEAP_ACT_TICKS` stays: the common task uses it).
2. **One tick loop:** the world's tick now runs exactly the player's passes, each with that pass's own alternate
   flag, instead of its own accumulator and counter.
3. **`GameplayScreen.cpp`, first step:** the object rules (each type's model, the switch families, the windows,
   the cryopods, the glass texture) are in `Screens/GameplayObjects.h`; the glass sheet and the cryopod cover are
   built in `Screens/GameplayLevelBuild.h`; both tested. `Run` itself is still one function of about 4,300 lines
   with its state in local variables; the next step is to gather that state into a struct so the level load,
   the tick, the draw and the HUD can become functions of their own.
4. **Tests added:** the light table (flat, flash, gouraud, blink), texture animation (speed, loop, gate, stop),
   the BND and BX parsers (synthetic and the demo's 111GFX), the sprite RLE and the LZSS frame decoder, the boot
   sequence, and the object rules.
5. **The TODOs:** the pause menu's briefing wraps to the window's width; the intro videos come from
   `BootSequence.json` (the original's four if it is missing); the speaker-texture note was already handled
   (`ModelPreviewSource::ForOptobj`) and its dead code is gone.
6. **Files looked for in the wrong place:** none left - only the level's MAP and GFX are looked for in the SECT
   folders, which is where they are.

Done in zip 139 (a review of zips 121-138, and a scan for repeated code - every run of 8 or more lines
appearing twice):
1. **One copy each now:** the Modern/Testing settings read (level start and after the pause menu -
   `readGameplaySettings`); the light tick's two GPU vertex uploads (`UploadVertexSpans`); a mesh's
   buffer-and-texture binding (`BindMesh`, five draws); the texture animator's program walk (`RunToFrame`,
   shared by Prime and the tick); the option descriptions' word wrap (`Bootstrap::WrapText`, boot and pause
   menus); the full-screen background loader (the boot menu and the briefing each had their own copy -
   now `LoadSplashBackground`, with `LoadMenuBackground` a one-line call); a model's centre and radius
   (`BoundsOf`, single and batch loads);
   `ClearReadOnly` (`RetryOpen.h`, for the installer and the patcher); the menu colours and the pulsing
   selection colour (`Screens/MenuStyle.h`, five screens); the round's particle looked up once.
2. **A crash path closed:** the level override lookup had its own case-insensitive file search, which could
   throw on a folder name the system code page cannot hold (the Windows crash fixed in the installer in zip
   128); it uses `FsUtil.h`'s now.
3. **The MU/TH/UR readout** wraps only the rows it shows, newest first, instead of all 400 kept lines each
   frame - which a typing headline redraws once a character.
Looked at and left: the three-item menus' Up/Down/Enter switches (a few lines each, the items differ); the
language tables' identical first lines (data).

Done in zip 141: the option descriptions' wrap-and-draw (boot and pause menus: `Bootstrap::DrawDescription`);
a render pass's cleared colour and depth targets (`ClearColourTarget`, `ClearDepthTarget`, two passes); the
menu path's parent, three copies (`Menu::ParentOf`, which also makes an empty path safe in the pause menu's
Enter); a dropped pickup's 0x18 -> 0x15 written out again beside `RemapDroppedType`. Removed as dead:
`HudRenderer::TrackerTick`, `PlayerInventoryState::NextAvailable` (NextSelectable is the one used), and the
256-unit hit box placeholder in DamageSystem.h (the real boxes are ProjectileCollision's).

Done in zip 142: `-Wshadow` is on for GCC and Clang, with every warning it gave fixed (the settings classes'
`config` parameters, and twelve inner variables reusing an outer name); the Windows header's set-up is one
guarded header (`Bootstrap/WindowsHeader.h`) instead of four copies, which also stops MinGW's NOMINMAX
redefinition warning; the level order is one list (`Formats/LevelOrder.h`) for the campaign and the music.

Still open:
- **Splitting `Run`** further (above).

## 4. Performance

Done in zip 86: the draw limit (about 4% of the faces in a view), one walk and one upload per light change
(half the time it took), and the frame, sprite and culling uploads keep their buffers. Shutdown now also
frees the sprite buffers and sheets, which a later Initialize would otherwise have drawn with.

1. Texture animation: a frame change still rebuilds the level (about 1.3 ms in a release build). Light changes
   only recolour it (zip 91); moving the light colours into a small GPU table would save that copy too.
2. The frame's GPU -> CPU -> GPU copy: draw straight to the window (needs real hardware; the HUD is drawn with
   SDL's 2D renderer over the frame, so it means moving the HUD too).
3. Sprites: the render pass is still closed and reopened for their upload.

## 4b. Multiplayer: what is still to do

The networking, menus, joining, positions, hits and frags are in (zip 93); the players' looks,
seen shots and F2-F9 chat in zip 94, the original's starts (a random path node) in zip 100. Still to come, roughly in order:
1. **The score table and the end of a game:** done in update 215 (see its section at the end): the minimum
   game length, the exit switch, the evacuation, the next map and what is kept. Still open there: the 0x3f
   chain's effect on L908/L909 seen in play, and the countdown's font.
2. **Pickups, doors and lifts kept the same on every machine** - each machine runs its own level for now
   (seen shots do break the same glass everywhere).
3. **L909's sealed start room.** Done in zip 114: the testing patch is undone and both holding rooms
   are sealed (see section 1).
4. **Over the internet:** works by address if the host's UDP port 27960 is open (firewall allowed, and
   forwarded on the router); there is no NAT help. The README has a boxed note on this ("Multiplayer: the
   port to open"), and the Start Multiplayer Game screen says it under its options.
5. **The rest of the original's packet types** (FUN_00054a60), traced one by one.
6. **More looks**, such as a Doom Guy: a new `Net::Skin` value and its sprites.
7. **Bots:** they don't use doors, lifts or pickups, and don't dodge. Rounds from a player on a client are
   checked against a bot where the client saw it, as for any player.

## 4c. Level scripts (trigger commands), as the original runs them

Traced from FUN_00040ff0, FUN_000414f0, FUN_00041784, FUN_0004129c and FUN_00040e2c, and their jump tables.

**Data.** A cell's byte 15 is its trigger id (0 none). 64 triggers of 4 bytes at 0x248248: flags, first
command, uses (0xff unlimited), 0. 64 commands of 4 bytes at DAT_0024834c: action, next (0xff ends), amount,
target. Flags: 0x01 the player, 0x02 a round, 0x04 a creature, 0x08 a handler's grenade.

**The five runners**, each with its own latch (the id last set off):

| Runner | Called by | Flag | Latch |
|---|---|---|---|
| FUN_00040ff0 | the player's mover, every tick, with the use key | 0x01 | DAT_000b0b56 |
| FUN_000414f0 | the particle task, each live round | 0x02 | particle +0x1f |
| FUN_00041784 | a handler's grenade | 0x08 | particle +0x1f |
| FUN_0004129c | the creature mover, on a change of cell | 0x04 | creature +0x71 |
| FUN_00040e2c | a dying queen (her record's byte 6) | none | none, no uses |

Each: a cell with no trigger clears the latch; otherwise the trigger must have its flag and uses left. "New"
means the latch differs from the cell's id.

**The commands.**

| Action | Does | Runs when |
|---|---|---|
| 0 light (FUN_00029d44), 2 pickup (FUN_0003bb14), 3 monster (FUN_0002f224), 9 texture (FUN_00042fcc) | effect; result = success | new |
| 1 unlock door (FUN_00029594), 5 lift final (FUN_00041e20), 7 lift add (FUN_00041dd8) | result = its answer | new |
| 4 switch (FUN_00036f4c) | result = its answer | the player's runner only, with the use key |
| 6 open door (FUN_00029610) | result = its answer | the player's runner only, with the use key |
| 8 end level | result = success | always |
| anything else (0xff an empty slot) | nothing | - |

The result starts as a failure (ECX cleared) and a command that doesn't run leaves it as it was; the loop
stops when it reads failure. At the end, success uses the trigger once (unless 0xff) and sets the latch;
failure on a new entry clears the latch, so the next tick tries again.

**The port** follows all five (zip 98: `Triggers::OnPlayerTick` for the player's, run each frame). The one
small difference: standing on a cell without the key, the original re-runs a chain that starts with the
level's end every tick, which changes nothing; the port doesn't.

## 5. Larger features

- **Multiplayer:** see 4b.
- ~~**The face hug overlay's bottom rows as a file fix**~~ - **done in zip 169**: ALTEngine's FINGERS.B16 carries
  them (`data/EngineFilePatches.json`, `Patch/FINGERS.txt`) and `RepeatBottomRows` is gone. Every re-compressed
  frame fits in its old space, so no offset moved; only A1, B2 and B3's heights (+1) are in the code
  (`FaceHugOverlay::FIXED_HEIGHTS`), with the shipped heights as the fallback for an unfixed file.
- **The Modern options, reorganised** (Edward, zip 148): move Disable Resupply Timer from Testing into Modern
  (which preset is open), and split the Modern list into categories once it grows further.
- **Direct-to-window rendering.**
- **ALTViewer:** a compressor for replacing compressed images; level object export; its patcher checking every
  file before it starts.

## 6. UV review: levels still to go through

The log has fixes for L111/L900, L112-L114 (left as shipped), L131, L141/L903, L161, L211, L212, L232, L242,
L243, L262, L371, and L321-L325 (scratched for now). No entries yet for:

- **Campaign:** L115, L122, L154, L155, L162, L213, L222, L231, L263, L311, L331, L351, L352, L353, L381,
  L391.
- **Multiplayer:** L901, L902, L904-L909. Several share geometry with a campaign level (L900 is L111, L903 is
  L141), so their fixes may only need copying across.
- **The texture scan's candidates** not yet looked at: L263 (5), L351 (82), L371 (51; may already be covered by
  the L371 rounds).
- **Door and lift models:** the scan only covers level geometry.
- **To look at again:** L262 face 11915 (the animated cabinet), and L321-L325 once the doors across the versions
  are understood.
- **Optional:** L212's three unreachable pickups (7, 10, 18) can be made inert with a byte each.

## 6b. Geometry that is never drawn (zip 103 survey)

Method (a probe, not in the repo): every cell the player can walk to, flooded from the level's start through
anything that is not a wall to the player (attribute 1, 0x14-0x18; every door counted open, heights ignored, so
it over-counts what can be reached); from each, the original's own view walk (CreatureSight::DrawnCells, the
ring walk of 0x2745b) in every direction at once; and every face whose cell's run is never taken in. On the
multiplayer maps every path node is a start too. Treating doors that no trigger opens as shut finds nothing
more: every unreachable area is walled off, not just locked.

| What | Faces | Bytes (faces 20, vertices 8) |
|---|---|---|
| L321-L325 (the chapter-3 level met several times; its central core is walled off in all but L325) | 672-2706 each, 10024 in all | about 274 KB |
| L902 (rings outside the arena's wall) | 1200 | 35 KB |
| L906 | 28 | 1.1 KB |
| L111 and L900: the four faces just behind the start (cells (36,98)-(36,101), start (39,100)) and three at the map's top edge | 7 each | 300 bytes each |
| L213 2, L371 1 | 3 | - |
| All 45 levels | 11273 faces, 10740 vertices freed | 314 KB of the 18.8 MB of level files (1.7%) |

The 153 faces no cell lists are NOT junk: they are each level's first cell's own faces (section 7, item 2), to
be restored, not trimmed.

Trimming them would mean, per level: drop the faces and the vertices only they use; renumber every cell's
run start (bytes 0-3) and every face's vertex indices; set the dropped cells' run start to FF FF FF FF; move
the header counts and the MAP0 and FORM sizes; and renumber every Patches.json entry and review-log note that
names a face of that level (the L321-L325 and L902 texture fixes do). Best done as one tool pass after the
section 7 insertions, since both renumber the same lists. NOT done: Edward's call.

## 6b2. Finishing the geometry cleanup (Edward's plan)

1. Finish the list: the faces judged by ALTLevelCleanupList plus those picked by hand in play
   (data/LevelCleanupExtra.json, logged with the temporary face logger).
2. When the list is complete, ship it through Patches.json like every other fix: the face (and vertex) removals,
   run starts and first-cell fixes written as Patches.json entries, applied with the fixes. Then
   data/LevelCleanupList.json, data/LevelCleanupExtra.json, Bootstrap's ApplyLevelCleanup, the .untrimmed/.cleaned
   swapping and the Testing > Level Cleanup option go.
3. Do away with the working-out code once the list is compiled: Game/LevelCleanupPlan, Game/LevelOcclusion,
   src/Tools/LevelCleanupListMain.cpp (ALTLevelCleanupList), CreatureSight::DrawnCellList if nothing else uses it,
   and GameplayScreen's LogShotFace. Keep the record of how the list was made in these notes.
4. Then bring the README.md, the patch folder's notes and ALTViewer up to date with it. Patches.json entries and
   review-log notes that name a face or vertex of a trimmed level by number must be renumbered to match.

## 6c. Texture blanking - done in zip 120 (Edward)

Every texel of a level's sheet that no texture the level draws covers takes its page's background: the texels of
the unused textures that no used one overlaps, and the texels no texture covers. Used: what a face names (an
animated face: its animator's frames), every animator program's frames, the door and lift models' faces, and the
faces the Level Cleanup adds (Game/TextureUse). The background is the most common colour of the space blanked,
placeholder magenta left out (Edward: most common, not averaged; it gives the 0xFA of his 371GFX fix). Worked out
by `ALTTextureBlankList` into `data/TextureBlankList.json` (per sheet: its CRC32, the unused textures, each page's
background); applied at install after the Level Cleanup, with the same option, keeping `<sheet>.unblanked`
(Game/TextureBlank). 45 sheets: 4088 of 15100 textures unused, 2,730,471 bytes changed; the sheets deflate 18.8%
smaller (LZMA 19.1%). Report: `Notes/texture-use.md`. The whole routine, in order: `Notes/cleanup-procedure.md`.
(141GFX and 903GFX's slots 223 and 246 hold the end-room floor's slices, zip 119: in use.)

## 7. The final step: missing faces, then a triple check of the textures

1. **Missing faces - done in zip 118**, as the Level Cleanup's last step, after the removals (so the work reads
   back in order: the fixes, then the removals, then the additions, each against the file the step before leaves):
   - **L212, L242, L243 and L161** were record 0 all along - the first face of the first cell's run, which the
     cell's start of 0 hides. Record 0's copy at the head of the run (zip 116) puts them in. L161's interim
     (face 3758 given over to the hole) is set back to its shipped triangle in Patches.json and taken out by the
     cleanup, as the same triangle 3757 draws (3758 differs only in its light, 0x08 against 0x0F).
   - **L211** is the one real insertion: the floor over face 990 (990 is the same quad wound the other way,
     facing down). `data/LevelCleanupExtra.json` names it by corners, texture 264, routine 0, light 0x0B, in
     cell (49, 19); the tool copies it into the list (`"add"`), and Apply puts it at the head of that cell's
     run: the cell keeps its start, every later run start moves up one, a corner with no vertex at its point
     gets a new vertex, and the header counts, MAP0 and FORM sizes follow.
2. **The level's first cell, every level - done (zips 116 and 118).** Its run is the file's first, from record
   0. On 35 levels it goes on into records 1 to n; on the other 10 (L111, L113-L115, L155, L162, L311, L331,
   L900, L908) record 0 is the cell's one face, its run bit set - nothing is missing from the file, only hidden.
   The plan now judges record 0 like every other face (in view, facing a place the eye can be) and gives it back
   as a copy only if it is seen. L111 and L900: out of view. L113-L115: record 0 is the fourth of the black
   (texture 0) strips at the map's end whose other three Edward took out by hand, so `"recordZero": false` keeps
   it out, as for the texture 0 faces of L162, L311, L331 and L908 (to look at in play: flip to true to give
   one back). L155's (texture 280) is given back.
3. **Renumber everything that names a face after an insertion:** later Patches.json entries for the same level,
   the review log, and ALTViewer's fixer.
4. **Triple check the textures:** every level once more with the Face Index Display after the insertions, the
   texture scan run again on the patched files, and the multiplayer copies checked against their campaign levels.
5. **Bring the rest up to date in one pass - done (zip 121).** Every `Patch/LxxxLEV.txt` (and new 141GFX, 371GFX,
   903GFX, L131LEV, L162LEV and L232LEV files) ends with every patch to that file in bytes, shipped -> patched, made
   from Patches.json. ALTViewer's fixer has patches 49-64 (the UV reviews, L161's face 3758 put back, L141/L903's end
   room floor and its sheet slices) and patch 13/14's second quarter-turn, and shows its button until L903's floor is
   in. The README has before and after screenshots of every patch, the cleanup and the blanking
   (`Images/<level>/`), made by ALTEngine's renderer from an untouched copy of the shipped levels. The byte counts
   (`Notes/patching-byte-counts.md`) were measured again from that copy: the first level set used had 13 files that
   already carried patches 0-19.
   Zip 122: the end room floor's far slice (texture 246, in 141GFX and 903GFX) given the strip's grey outline on its
   right edge - its last two columns are texture 221's first two, mirrored, as L111's 302 carries 299's (Edward,
   FaceLog); the blanking list's two CRCs follow. Testing > Level Cleanup is now on by default.
   Zip 123: the HUD's left side laid out as one column (Renderer/HudLayout.h) - with the Live Minimap on, the
   resupply countdown, the CHRG/GREN/ARMR/SPD/SHLD boxes and the typed messages start below the map, in that order,
   and the messages never start inside the item boxes; without it the countdown and boxes keep the original's places.
   Code review and optimisation pass: the texture blanking is cached like the cleanup (a second start renames files
   instead of rewriting 30 MB); a failed swap of a cached cleaned or blanked file puts the uncleaned one back rather
   than leaving the file missing; the live minimap tests each cell's blocking once instead of up to nine times and
   uploads its image only when it changed, its texture kept per renderer; the item boxes come from one list that the
   drawing and the layout share.
   Zip 124 (v0.9.5): an animated texture moving no longer builds the whole level again. Each animated face's vertices
   are one run in its page's mesh (RenderMesh::animatedFaces); a frame change builds just that face with the level
   build's own code (Formats::BuildLevelFaceVertices) over its run, and only the runs that changed go to the GPU. On
   L111 and L371: 1.9 ms of CPU and about 1.3 MB of upload a change become 0.05 ms and about 20 KB. L906's 23
   animators drive no face at all and used to rebuild the level 450 times a minute for nothing. A frame on another
   page (none found on L111, L161, L371 or L906) still builds the level again. Tested against the whole build, frame
   by frame (RenderMeshTests).

## 7b. ALTEngine-only fixes, and the order every fix is applied in

**Two kinds of fix.** *Global* fixes correct the game's own files and suit the original as well (ALTViewer's patch
button, Patches.json, the `Patch/` files). *ALTEngine-only* fixes are made for ALTEngine and are never offered for
the original game. Every ALTEngine-only fix, done or planned, is listed here, so the split stays clear:

| Fix | Where it lives now | Status |
|---|---|---|
| Level Cleanup: the faces no one can see taken out, cells never drawn cleared (ALTLevelCleanupList, `data/LevelCleanupList.json` and `LevelCleanupExtra.json`) | applied at install, `.untrimmed` copies kept | done (zips 103-118) |
| ~~Level Cleanup: each level's record 0 given back, L211's floor added~~ | moved: now the global missing faces (`data/MissingFaces.json`, ALTViewer's `MissingFaces.cs`) | global since zip 168; L232's copy has texture 193 flipped |
| Texture blanking: unused texture slots blanked (`data/TextureBlankList.json`) | applied at install, `.unblanked` copies kept | done (zip 120) |
| The face hugger's two empty bottom rows filled (FINGERS.B16) | in the file: `data/EngineFilePatches.json`, `Patch/FINGERS.txt`; the three taller frames' heights in `FaceHugOverlay::FIXED_HEIGHTS` | done (zip 169); the load-time fill (`RepeatBottomRows`) removed |
| The gaps above the doors | not yet | planned (below, "Later: patch in the gaps above the doors") |
| Trimming the bytes nothing uses (the padding trim) | `Formats/LevelTrim` (MAPT layout), the install's very last step, `.padded` copies kept; Testing > Padding Trim | done (zip 170); ALTViewer reads trimmed levels (`LevelTrim.cs`) |

**The order (zip 168).** Applied one after another, each stage reading the files as the stage before leaves them,
the same in ALTEngine (`Bootstrap/InstallPipeline.cpp`, RunPatches) and ALTViewer (the patch button); the four
global stages give byte-identical files in both. `Patch/README.txt` describes each for players.

1. **duplicate model removals** (global: `modelRemovals` in Patches.json, `Patch/DUPLICATE-MODELS.txt`);
2. **level fixes** (global: Patches.json entries with `"stage": "level"` - geometry, objects, lifts, doors);
3. **texture fixes** (global: `"stage": "texture"` - the UV review, texture numbers and turns, the sheets);
4. **missing faces** (global: `data/MissingFaces.json`, ALTViewer's `MissingFaces.cs`) - each level's first cell
   given its run, a copy of record 0 where it is seen, L211's floor, L232's copy's texture;
5. **ALTEngine-only fixes** (the table above): the Level Cleanup, then the texture blanking, then the file fixes
   (`data/EngineFilePatches.json`, CRC-checked before and after; FINGERS.B16), then, truly last, the padding trim
   (`Formats/LevelTrim`: MAP0 -> MAPT; every offset named before it is in the untrimmed layout).

Why this order holds: the byte patches (2, 3) never change a file's size, so their offsets hold against the files
stage 1 leaves; the missing faces are checked by CRC against the file stages 1-3 leave (`crc`, and `facedCrc` the
result), so a patch changing under them is caught, not misapplied; the cleanup's list is read against the faced
files (its CRCs are the faced ones, its face numbers too). ALTLevelCleanupList plans on the unfaced file (where the
first cell's judgement is made) and writes the result in faced numbering.

Re-running over a patched game: the byte patches are written against files without the missing faces, so a faced
level is unfaced first - ALTEngine from its `.unfaced` copy, or, installed from a game ALTViewer patched (no copy),
by taking them back out exactly (`LevelCleanup::RemoveMissingFaces`, checked against `crc`); ALTViewer always the
latter (`MissingFaces.RemoveAll`). Both verified: an install from an ALTViewer-patched game gives the same 253 files,
byte for byte, as one from the shipped files.

The one rule left: **anything that names a face by number names it in the file its stage reads.** A Patches.json
entry: before the missing faces. The cleanup's list and `LevelCleanupExtra.json`: after them.

## Install size (v0.9.4, Edward's measurements)

The original installed: 129,751,918 bytes (its music streams off the disc). ALTEngine: 548,430,318, of which the ripped
music is 413,606,960 and the Level Cleanup's kept copies (`.untrimmed` levels, `.unblanked` sheets) 31,827,936. The
install itself is 102,995,422 bytes: **26,756,496 smaller than the original**, with no trimming needed.

If it is ever wanted smaller still: FFmpeg is about 13 MB, and the videos need only its TrueMotion 1 decoder and AVI
reader (Duck `DUCK` video, PCM audio), so a cut-down LGPL build would be under 1 MB; once the cleanup is always on,
the kept copies need not be kept; the music would be about half as FLAC.

## Towards the end of the project: trim the bytes nothing uses (ALTEngine only)

**Done in zip 170.** `Formats/LevelTrim.h/.cpp`: the level chunk becomes MAPT, every record shorter by the bytes
below (the table there and in `Patch/README.txt`). Expand puts them back - the always-the-same ones with their value,
the never-read and level-start ones (header +34, cell +12, monster +9, pickup +7, lift +13..15) as 0 - and
LevelLoader::Parse expands a MAPT file before reading it, so the game and every offset it reports (the Face Index
Display's file offsets included) are the untrimmed layout. Trim refuses a level whose fixed bytes are not their usual
values (left as it is, reported). The install's very last step (`ApplyPaddingTrim`), with the untrimmed file kept as
`<file>.padded` and put back first at every start (`SetPaddedAside`), so every stage before meets untrimmed files;
the trimmed copy is kept (`.trimmed`) and reused when unchanged. Testing > Padding Trim (on by default) off restores
the untrimmed levels. Checked on the 45 levels shipped, faced and cleaned: each trims, expands back to the same bytes
(less the zeroed ones) and loads the same; an install trims 1,930,078 bytes, a second start rewrites nothing, and
off restores every level byte for byte. The dev tools that edit offsets (ALTLevelCleanupList, ALTTextureBlankList)
refuse a trimmed level with a message saying so. ALTViewer: `LevelTrim.cs` (the same layout; checked to expand all
45 the same as ALTEngine), used by the Level Viewer for every MAP0 read; its patch button hides for, and refuses, a
trimmed install. What follows is the plan as it was.

Edward's idea (zip 126). Every byte of MAP0 is now accounted for (Notes/unread-bytes-notes.txt), and some hold
nothing: data the editor left that the game never reads, and runtime space the level start rebuilds anyway. A last
patch layer could drop them, run after the Level Cleanup, for ALTEngine's copies only. **Not in ALTViewer**, so its
fixer keeps producing files the original game can run.

What it would save across the 45 levels, as cleaned (1,930,104 bytes, about 10% of the level files):

| Bytes | What |
|---|---|
| 946,018 | vertex +6..7, always 0 |
| 943,554 | cell +4, +7, +12: runtime, rebuilt at level start (FUN_000282c8) |
| 23,040 | the pad byte after each light colour (+3/+7/+11/+15) |
| 5,196 | object +5 (never read) and the always-0 high bytes +11/+13/+15 |
| 3,974 | pickup +5 (runtime counter) and +7 (never read) |
| 2,880 | action group +3 |
| 2,541 | path node +2 (runtime) |
| 1,554 | monster +9 (never read) |
| 966 | lift +4 and +11 (runtime), +6 and +13..15 (never read) |
| 201 | door +5 (runtime) |
| 180 | header +34 (vent types) and +28 (the fixed 64, 64) |

It changes every record's size, so it is a new, ALTEngine-only layout: the loader would read both (a marker in the
FORM header, or a chunk name other than MAP0), the runtime fields would be rebuilt at load as they already are
(LevelLoader zeroes +4 and +12 and rebuilds +7), and every tool that reads or writes offsets (the patches, the Level
Cleanup, the blanking scan, the Face Index Display's file offsets) would have to run on the original layout first,
with the trim truly last. Worth doing only once the patching is finished, since it moves every offset after it.

**ALTViewer must read the trimmed levels too (Edward, zip 137).** ALTViewer's own fixer keeps writing files the
original game can run, but the viewer itself has to open ALTEngine's trimmed copies (the levels an ALTEngine
install actually holds), not only the original layout: recognise the marker the trim leaves, read the shorter
records, and show the runtime fields as the loader rebuilds them. To be worked out with the trim itself.

## Later: patch in the gaps above the doors (and other added detail)

Edward (zip 137). With free look the slit above most door frames shows - the original never let the player look
up at it. The **-GAP overlay is gone** (zip 137): it loaded `CD/OVERRIDE/<section>/<level>-GAP.obj` and drew it
beside the level, but the faces had no part in the level's own lighting, texture animation or cell-by-cell
drawing, needed hand-named materials, and any vertex placed by hand could miss. The full-level OBJ override
(`CD/OVERRIDE/<section>/<level>.obj`) stays - that is expected, for replacing a level's look outright.

The fills are to be **patched into the level data instead**, as an ALTEngine-only patch layer in the same family
as the planned byte trim (not ALTViewer's fixer). Not only for the gaps: the same patches can add any detail.
What Edward's L111 attempt (`L111LEV-GAP.obj`, six door headers, 18 quads) showed:
- the positions were right with no axis change - 68 of its 72 vertices are existing L111 vertices exactly, so a
  header fill is a few new faces over vertices the level already has, plus a handful of new ones;
- its faces wind the same way as the level faces they meet (every shared edge runs the opposite way);
- four vertices sat at x 5312 where the level's are at 5314 - hand placement is the risk the patch removes, by
  naming the level's own vertices;
- what it did not carry, and a patch must: a texture descriptor (UV rectangle) per face, the face's light, and
  the cell the face is drawn with (so it is culled with its doorway).
Order: after the Level Cleanup's additions and before the trim (which moves every offset), like the other
geometry the cleanup adds (`data/LevelCleanupExtra.json` already inserts a face by its corners - the natural
place to start).

## The MU/TH/UR folder picker (zip 127)

Edward pointed it at an installed copy (C:\Program Files (x86)\Collection Chamber\Alien Trilogy), and at its HDD
and CD folders: it crashed, the SELECT button could not be clicked, and the path drew over the button.
- **Crash:** folder names went through path::string(), which on Windows throws on a name outside the code page, and
  the folder loops used range-for, which throws if a folder stops being readable part way. Both are now safe
  (FsUtil::PathText / PathFromText, iterators stepped with an error code) in the picker, the locator, the
  installer and main.cpp.
- **SELECT:** the layout is in the renderer's pixels but mouse events came in window units, which differ under
  Windows display scaling; events are converted (SDL_ConvertEventToRenderCoordinates).
- **The path box:** its own box left of SELECT, clipped (the end of a long path shows); click it or press Tab to
  type, Ctrl+V to paste, Enter to go there.
- **An existing installation** (its folder, its CD folder or its HDD folder) is now installed from, into
  ALTEngine's own GameData, as a disc is - never patched where it is, which would change the original game's files
  and fails in Program Files anyway. An ALTEngine install is told apart by the CD\LevelCleanup.json every start
  writes. A missing README.TXT no longer fails an install. Its music: only a disc's audio tracks can be ripped, so an
  installed copy without them installs silent (CD\MUSIC\trackNN.wav can be added by hand).
- **Repackaged releases are not supported** (Edward, 2026). Tested on the Collection Chamber release (zip 128): no
  crash, but its copy under HDD\TRILOGY lacks some of the disc's files (SFX/SYNHIT8.RAW and others), so the install
  stops. The message now says so and names what does work: the disc, a mounted image of it, or a full copy of its files.

## The boot on the MU/TH/UR screen (zip 129)

Everything the boot prints - the locator, the install from a disc or an installation, the music rip, the model
removals, the patches, the Level Cleanup and the texture blanking - is traced out on the game window in the MU/TH/UR
style (Bootstrap/MuthurConsole: std::cout teed, so the command window still gets every line, behind - to be hidden or
removed later). Headline lines type out a character at a time; the per-file lines (indented) show dim and at once,
so a full install is not slowed. Any key or click skips the typing. After an install it waits for a key ("PRESS ANY
KEY TO CONTINUE."); an ordinary start holds for under a second (about 2.3 s in all, the six summary lines typed).
Closing the window during it ends the boot.
- **Later: make the readout easier to read** (Edward, 2026). Its lines are the command window's, written for
  debugging and too verbose for players: e.g. "[cleaned] SECT90/L906LEV.MAP: 76 faces (28 out of view, 44 facing
  away, 0 in sealed lifts, 4 hidden) and 87 vertices taken out, first cell's 8 faces restored". Give the MU/TH/UR
  screen its own short wording (one line per step, the counts that matter), and keep the long form for the log.
  Rows wrap after the last comma that fits (zip 130), so a count stays with its word.

## Zip 193: a review of the whole engine, and what it found (1.0.1)

A read of every part against the decompile, the tests under the address and undefined-behaviour checkers, an
install from the USA disc and a play of L111 under them. The fixes are in PATCH-NOTES.md, 1.0.1. What a later
session should know:

- **Speech** needs `SFX/SPCH.TXT`, which no install had (BUG-REPORTS.md, 7). `Audio/Speech.h` now carries the
  disc's list as a fallback and draws from `OriginalRandom`.
- **The install's kept copies carry their own CRC** (`"made"` in `CD/LevelCleanup.json` and
  `CD/TextureBlank.json`). A kept copy goes back only if it is the file that was made; an install copied over
  an install used to put the disc's file back as "clean". An install from before has no `"made"`, so its first
  start cleans and blanks again, once.
- **Blocked files** (`BlockedFiles` in `InstallPipeline.cpp`): a file a stage could not put back at the start
  of a run, a level still trimmed with no `.padded` copy, or one whose model or object removal failed, gets no
  removal and no byte patch that run, and is named in the readout.
- **`GameLocator::Locate`** installs into `GameData` from any folder that is not an ALTEngine install, by all
  three routes. `RunPatches` is only ever given ALTEngine's own install.
- **`path::string()` is gone from `src`**: everything goes through `PathText` (FsUtil.h). Keep it that way.
- **The cell trigger runs once for each pass** (`passCells` in `GameplayScreen.cpp`). The pickups, doors and
  lifts are still done once a frame after the frame's passes; moving them into the pass is the next step and
  wants `GameplayScreen.cpp` split first.
- **Face hug** (BUG-REPORTS.md, 8): the crawl's restart is fixed; the drain during the slide and the body's
  acid are as they were, to be checked against the disassembly.

Found and left, in rough order of worth:
- A join takes a slot for 30 seconds on one message, and puts a bot out, before the joiner has shown it can
  hear the reply. Wants a challenge in the join.
- A guest's world events and thrown grenades are kept without limit for the level.
- A frag's killer is taken on the sender's word.
- Save files: a lift's phase and the current weapon are not range-checked on load.
- The film player does not check several FFmpeg and SDL results, and does not drain the decoder at the end.
- `surfaceChanges` grows for as long as the player stands on a cell whose chain fails part way.
- A door's threshold of 0 is made 1 (`Doors.cpp`); the original's door task is not in the decompile.
- The music cannot be read from a disc image's track files (bin/cue), only from a drive.
- `Patches.json`, `ALTViewer.cs` and `Patch/*.txt` credit an assistant by name in 58 notes, which the install
  readout shows; HANDOFF.md says no such names in anything committed. Edward to say whether they go.

## Zip 195: L381's see-through floors, edges and corners (1.0.1)

- Edward found the 22 floors still wrong after 1.0.0: the middle edge squares of the top row and of the bottom row
  were each other's, half turned. Patch 75 (texture stage, global) now also swaps and half-turns them on every
  floor.
- Earlier sheets were drawn flat from the file and came out mirrored left to right against the game. Every sheet
  since is rendered in the engine from above (in game, "left" is high x, "top" low z).
- Floor 14's four corner triangles: every tile on page 4 and every corner order was tried for the seams; Edward
  picked 294, 300, 292, 300 (the two 300s the closest available, one seam each not quite meeting).
- Every floor's corner triangles and middle edge squares are then made the same as floor 14's: moved across, or
  mirrored on the 11 floors whose oval is on the other side (1, 4, 6, 9, 11, 12, 15, 17, 18, 20, 22). Floor 22's
  two texture-0 triangles go with it. 219 faces (was 97); checked by re-reading every floor's edges against
  floor 14's, and by Edward on the in-game sheet.
- Remade: MissingFaces crc/facedCrc for L381 (JSON and MissingFaces.cs), LevelCleanupList.json,
  TextureBlankList.json, ALTViewer's patch block, Patch/L381LEV.txt (new face table), README (text and in-game
  before/after sheets), PATCH-NOTES 1.0.1.

## Zip 196: L351's wall top (1.0.1)

- Edward asked for four faces copied above faces 3615/3624/3630/3636. They were there already (3616, 3625, 3631,
  3637, texture 234), single-sided and facing the other room. Patch 76 (texture stage, global) makes them
  double-sided (1, 2, 0, 1 -> 5, 6, 4, 5) and gives 3616 the mirror image of 3637's corners. Shown in-engine from
  both rooms first; Edward approved.
- Remade: L351's MissingFaces crc/facedCrc (JSON and MissingFaces.cs), LevelCleanupList.json,
  TextureBlankList.json, ALTViewer's patch block, Patch/L351LEV.txt, README (Fix 11), PATCH-NOTES 1.0.1.

## Zip 197: the eggs, and the face hug looked at again (1.0.1)

- **Eggs** (BUG-REPORTS.md, 9): `Enemies::Build` now starts the egg's closed script, as the original's spawn
  does, so eggs open on approach; an egg's cue is let through on any tick. This changes play on every level
  with eggs: to be play-checked.
- **The same pattern, not changed:** the build also gives the colonist (animation 0x0c) and the queen (8) their
  first animation by number only, where the original's spawn starts the script (FUN_0002f4b0 with 0xc and 8).
  Neither task was seen to wait on that script's end, and both have been play-tested as they are, so they are
  left. Worth a look if either is ever seen stuck in its first pose.
- **The face hug** (BUG-REPORTS.md, 8): no change. The pass counter at 0xa6164 is the number of passes left in
  the drawn frame, not an odd/even flag: routines that test it for 1 (the crawl, FUN_000307c0, among some
  twenty) run once a drawn frame. The port's alternate pass is that at two passes a frame. Whether to run them
  every pass (one pass a frame, the original on a fast machine) is a choice for Edward; it would change every
  one of them, not only the crawl.
- **How to see a creature's state in a run:** a save file with only `version`, `level` and `inventory` loads
  any level from Load Game; the review used that to reach L141.

## Zip 198: a second comparison with the original's code (1.0.1)

Three passes over routines the decompile holds whole: the creature spawn (FUN_0002e638 and the release
routines), the weapons and the player's keys (FUN_0003efcc, FUN_0004d438, FUN_0003d5b0, FUN_0003d794 and the
weapons' own), and the objects, pickups, lights, tracker and level start. The fixes are in PATCH-NOTES.md.
What was found faithful is long and is not repeated here. What a later session should know:

- **Pickups are instances now.** `takePickupInstance` (GameplayScreen.cpp) gives the record's own pickup the
  first time and a copy after (`LivePickup::copy`, `addPickupCopy`), as FUN_0003bf64 and FUN_0003bc9c take a
  fresh entry each time. Copies are saved (`"copy"`, `"record"`) and made again on load. **Not done for a
  trigger's Spawn Pickup** (FUN_0003bb14 does the same): no trigger was checked for running one again after
  its pickup is out, and a wrong guess there would hand out an item on every visit.
- **Co-operative:** a copy made on the host has no counterpart on a guest, so its drop is not seen there. To
  do with the rest of the shared world.
- **Weapon keys** are slot order (key n is slot n - 1); `SlotForSelectKey` is gone.

Found and left, with the original's rule:
- **Fire 2** (FUN_0003efcc's first weapon switch, FUN_0003d794). Both throws happen on a frame's last pass
  only. Pulse rifle: the idle test is taken once, before the shot, so a held trigger and a grenade on the same
  idle pass fire both; the port's shot blocks the grenade. Flamethrower: a charge can be thrown in any state
  but lowering and raising, the port wants idle. Smart gun and flamethrower: holding Fire 1 blocks the charge
  altogether. Small in play; wants doing in one piece with the weapon pass.
- **A round is spent only if its projectile was made** (FUN_0002bb74 and the others take one when the spawn
  returns non-zero); the port always spends one. Differs only with the particle pool full.
- **Pickups turn each on its own angle**, from 0 when made, and only while their cell is in a drawn zone
  (FUN_0003c6f4); the port turns them all together, always. It also draws one only between 0x180 and 0x2000
  deep in the view.
- **A creature spawned again from a record that a crate or an egg has moved** comes out at the crate or egg in
  the original (the record's cell is rewritten for good); the port's copy comes out where the level put it.
  No level was checked for the case.
- **The 128-creature pool** (FUN_0002e438): the original has room for 0x80 creatures and vents and makes no
  more; the port has no limit.
- **The record's clamps are signed** in the original (cone, near threshold, wake range); the port's fields are
  unsigned. Differs only for a record with 0x8000 or more.
- **Battery switches in a network game** (FUN_00036f4c with 0xae0a4 set) do not touch the battery count and
  are gated on two flags the port has no counterpart for.
- **Activate Object** tests the object's health word, not a latch of its own; every such command on the disc
  aims at a type whose health is 0, so nothing differs.
- **Spawn Pickup with a negative amount** wraps and spawns in the original; every one on the disc is +1.

**Still out of reach:** everything inside a task label. The decompile has no code for the hug (LAB_00030918),
the common task (LAB_000342b4), the egg's (LAB_000356a0), the queen's (LAB_00035bec), the colonist's
(LAB_000364d4), the door, lift, pickup and object tasks. In Ghidra: make a function at each (F) and export
again.

## Zip 199: the mouse's bindings and run mode (1.0.1)

- **Mouse bindings** (BUG-REPORTS.md, 10) are folded into the key state at the top of the frame's input
  (`mergedKeys`, GameplayScreen.cpp): everything below reads one array. An action whose keyboard key is
  unbound cannot take a mouse button this way (there is no key to hold down); none is unbound by default.
- **The weapon menu** opens from Pause's or Weapon Select's key or mouse binding (`menuPress`).
- **Run mode's latch** (BUG-REPORTS.md, 11) lasts the program's run, as the original's does.

## Zip 200: the shared hooks, builds as seldom as possible, save versions (1.0.1, notes only)

- **No engine change.** Notes for tying ALTEngine to WoWEngine and Sieve: `Notes/game-hooks.md` (what ALTEngine
  has toward Game Hooks v1, the steps in order, and the save-version steps), and a section in HANDOFF.md.
- **The build workflow** (`.github/workflows/build.yml`) builds only when `ALTEngine/` code changes (not `.md`
  files), never while the repository variable `AUTO_BUILD` is "off", always by "Run workflow", and not for a push
  whose message has "[skip ci]" (already in from the 30 November commit; written down here).
- **Next, when wanted:** the shared hash and rules fingerprint, a state checksum and its test, then the recorder
  (Notes/game-hooks.md, steps 1-3).

## ALTEngine-update-201: the zips' new names (1.0.1, notes only)

- Zips are now named `ALTEngine-update-NNN.zip` (HANDOFF.md), numbered on from zip200.
- Notes/game-hooks.md: trimming down to the last padding byte, and what the original accepts (to find out).

## ALTEngine-update-202: the shared handoff (1.0.1, notes only)

- `SIEVE-PROJECTS.md` (new, the same in all three repositories): how ALTEngine, WoWEngine and Potentia's Sieve fit,
  and ALTEngine's plan toward the shared hooks. HANDOFF.md points to it first.

## ALTEngine-update-203: a level editor noted (1.0.1, notes only)

- Notes/game-hooks.md: Edward's idea of a cell-based level editor making maps for every engine and version of the
  game, the original's DOS engine among them, through to Blender (not planned yet). SIEVE-PROJECTS.md updated.

## ALTEngine-update-204: crossovers noted (1.0.1, notes only)

- Notes/game-hooks.md: Edward's idea of crossing ALTEngine and WoWEngine over. SIEVE-PROJECTS.md updated.

## ALTEngine-update-205-321: the update log and the paired numbers (1.0.1, notes only)

- `SIEVE-UPDATES.md` (new, the same in all three repositories): one line a round. Zips are now
  `ALTEngine-update-NNN-RRR.zip` (HANDOFF.md). Notes/game-hooks.md: the version lattice, personal options.

## ALTEngine-update-206-322: patch notes made by the build (1.0.1, no engine change)

- `sieve_notes.py` (new, the same in all three repositories) and a "Patch notes" step in .github/workflows/build.yml:
  each build's numbers, the update log's round and the commits, on the run's page and kept as `patch-notes`.
- With this the notes and preparation for the hooks are closed (Notes/game-hooks.md has the steps); work here goes
  back to 1.0.1 until a session takes the hooks up.

## ALTEngine-update-207-323: shared files only

- SIEVE-PROJECTS.md and SIEVE-UPDATES.md: WoWEngine's final task list (its docs/FINAL.md). Its arena and trained AI
  are the pattern for ALTEngine's step 7 (Notes/game-hooks.md) once the hooks exist here.

## ALTEngine-update-208-324: shared files only

- SIEVE-PROJECTS.md, SIEVE-UPDATES.md (WoWEngine's wave 1 and replay tools). Notes/game-hooks.md: one state, three forms.
- Sieve is optional, never on, barely a side note in ALTEngine (HANDOFF.md, the standing rule from round 324).

## ALTEngine-update-209-331: notes only

- Notes/game-hooks.md: profile colours (a colour picker for the multiplayer profiles' sprites), an idea of Edward's.
- SIEVE-PROJECTS.md and SIEVE-UPDATES.md brought to round 331 (rounds 325-330 were WoWEngine's and Potentia's).

## ALTEngine-update-210-332: Edward's reminders (notes only)

- **The main menu's font**: the main menu doesn't use the original's font as the original does; the font could be
  used in more places, and made adjustable (a setting, as WoWEngine's menu scale is).
- **Every version of the game**: in theory ALTEngine could load each version's files, the PC (DOS), PlayStation and
  Sega Saturn releases, which are much alike, with their palettes, scales and differences as settings.
- **The Saturn's sound**: emulating its Yamaha sound chip as a Modern option in the sound settings (not yet planned
  in detail; noted here so it isn't lost).
- **Profile colours** (round 331, Notes/game-hooks.md): a picker for the multiplayer profiles' colours; WoWEngine's
  colour picker was built in its update 332 as the pattern (sliders turning each side's colours, samples shown).

## ALTEngine-update-211-334: the next trailer (notes only)

- When the work in hand is done, ALTEngine gets a new trailer, long and short, showing its updates since the last
  one; planned much more thoroughly than before, with no rush. Its description links the owner's other work
  (WoWEngine, Sieve) as fellow projects only; ALTEngine never needs Sieve (HANDOFF.md "Sieve is optional").

## ALTEngine-update-212-341: notes only

- Notes/game-hooks.md: the order of operations shared with WoWEngine (a review of both, round 341).

## ALTEngine-update-213: two testers' lists, and the executable read (1.0.1)

The fixes are in PATCH-NOTES.md and the findings, item by item, in BUG-REPORTS.md, 12. What a later session
should know:

- **The executable can be read.** Edward supplied TRILOGY.EXE, the build the decompile was made from. The task
  routines the decompile has only as labels are there: HANDOFF.md, "Reading the executable". Read so far: the
  hug (0x30918), the crate task's start (0x37c1c), the particle step's blocked arm (0x2da89).
- **The face hug is settled** (BUG-REPORTS.md, 8 and 12). Its count runs every pass; the crawl moves on a
  frame's last pass; it drains while it slides; the creature is put down, dies and goes back to the common
  task, so its body leaves acid. The port's two faults were its own: the count on the alternate pass, and the
  crawl restarted before its end was read.
- **The default difficulty is Raging Terror** (FUN_000519a4 -> FUN_00013084(1)).
- **Objects take their floor's height every pass** (`standingObjects`, GameplayScreen.cpp).
- **A creature killed by a striking explosive** is given `bodyRemoved` at the hit; the original frees it on its
  next tick.

Open from the lists:
- The splat of a blood drop: one grey puff for all three kinds; the original has three tasks (0x428e8, 0x42940,
  0x42998) and their tables.
- The pickups' height table (0xacde8): the port knows type 20's and gives the rest 64.
- A fragment's colour in its last eight ticks (FUN_0004ecdc changes the index; by how much is not in the
  decompile).
- Stereo: FUN_00040c38 works out a left-right place for a sound (table 0xaceb8) that the port does not use.
- Vents and the lamp loop a sample the DOS driver plays once (it has no loop call).
- The other disc build: the testers' reports were checked in part against the USA disc's executable (T84.SHR),
  whose addresses are 0xb0 to 0xd0 higher than the decompile's.
- The ideas: Notes/tester-ideas.md, ideas only.

## ALTEngine-update-214-343: the bug lists closed off, and the Auto Mapper's zoom (1.0.1)

- **Read from the executable:** the pickups' height table (0xacde8: 64 throughout, 96 for type 20 - the port's
  already); a fragment's colour (FUN_0004ecdc on the index when its life is under 9: x 255 / 256, one index
  down - now drawn); the three blood splat tables (0xad20c, 0xad2b8, 0xad364: the same frames, a tint at +0xa8
  of green, red and white, which the DOS fill was found earlier not to use).
- **Auto Mapper Zoom** (Modern, value 13; 12 stays unused). `MinimapStyle::zoom`, `centreX`, `centreZ`
  (Renderer/Minimap): the same box shows part of the level, larger. The pause menu's map mode
  (PauseMenuScreen.cpp, `mapMode`) is entered with Enter on the Auto Mapper while its map shows. The live
  minimap is not zoomed. The mouse works without map mode: the wheel over the map sizes it round the cell
  under the pointer and the left button drags it (`mapDrawnRect` is the rectangle DrawMinimap returned,
  `mapDragging` the hold; events go through SDL_ConvertEventToRenderCoordinates first). Its three strings are after the Testing ones in StringId.h and Strings_English.h.
- Left open in BUG-REPORTS.md, 12: 1, 4, 16, 22-23 and 24 want detail from the testers; 21 is level data.

## ALTEngine-update-224-350: the frames at joins wear the level's own trim

The frame Explorer Mode stands in a join now wears the texture that level's own narrow upright faces (posts,
ribs, door surrounds) wear most, laid the way the level lays it, and turned to run along the lintel. Before,
it was the commonest wall panel squeezed to the frame's width. 17 of the 27 source levels have such a
texture; the ten hive levels have none and keep the wall panel. Nothing else about a generated level
changes, and with Modern off nothing changes at all. The account is in `Notes/procedural-levels.md` ("Frame
textures"); `docs/img/join_frames.jpg` shows three joins before and after.

To check in play (Edward):

- Whether each level's frame suits it. 1.1.x get plain dark steel, which is what their own posts are; it is
  the least like a made doorway of the seventeen.
- A mixed level: each frame wears the trim of the level its first piece came from.

Seen while testing, not looked into: installing from the disc image the repository's notes cite, the missing
faces and the cleanup both skip `SECT32/L381LEV.MAP` ("listed for another version of the file"). The other
levels are done.

Not done: a frame for the hive levels; the floor and ceiling at a join; the wedges beside a frame where a
corridor's walls slope.

## ALTEngine-update-223-349: Explorer Mode dresses its joins (replaces zip 222, which it holds)

Where two pieces of a generated level meet, the holes above a lower ceiling and below a higher floor are now
walled, and a frame (two jambs and a lintel) stands in the join when the pieces were not neighbours in their
own level. A new row, Frames At Joins, on the Explorer Mode screen. The walls the generator adds are now lit
as the room they stand in. With Modern off nothing changes. The account is in `Notes/procedural-levels.md`
("Seams").

To check in play (Edward):

- Any generated level: look up at the joins between rooms; there should be no black holes above doorways.
- Whether the frames suit. Frames At Joins off shows the joins without them.

Not done: the floor and ceiling at a join; the wedges beside a frame where a corridor's walls slope. (The
frame's texture came in 224-350.)

## ALTEngine-update-222-349: Explorer Mode keeps locked doors and works its lifts

A generated level is now walked by the generator before it is accepted. A locked door keeps its lock where
its switch is reached first (and its battery, if the switch takes one); a lift that could strand the player
is set going up and down by itself; the exit may lie beyond a lift. A new row, Locked Doors, on the Explorer
Mode screen. A new tool, ALTLevelWalk, plays a level file with the engine's own door, lift and trigger code
and says whether the exit was reached: it finished every one of 414 generated levels and 108 mixed ones.
With Modern off nothing changes. The account is in `Notes/procedural-levels.md` ("Locked doors and lifts").

Corrected on the way: a door that had opening cells only on its far side was counted as openable.

To check in play (Edward):

- A level with a locked door (1.1.1, seed 1, size 6 has one, behind the first door): the door refuses, the
  switch in the room to the left unlocks it, the door then opens.
- A level with a lift (3.5.1 and 2.1.3 give them most often): the lift goes up and down by itself and can be
  ridden.
- Locked Doors off: no door refuses.

Not done: anything that tells the player which door a switch unlocked (the seams came in 223-349).

## ALTEngine-update-221-348: Explorer Mode mixes levels (replaces zip 220, which it holds)

A new row on the Explorer Mode screen, Mix Levels (Off, 2 or 3): one generated level made of pieces from up
to three levels of the same episode. The mixed level has a graphics file of its own with every level's
texture pages, so the renderer now reads up to twenty pages for a level (five for every level of the game,
as before). With Modern off nothing changes. The account is in `Notes/procedural-levels.md` ("Mixing
levels").

Also corrected: the generator took command 9 for a path-node command; it is "change texture".

To check in play (Edward):

- Mix Levels at 2 and at 3: play a level through to the exit.
- Doors and lifts in the pieces from the second and third levels: that they show and open.
- Animated textures and switched lights in those pieces.
- Creatures in those pieces.

Not done: mixing across episodes; anything to dress the seam where two levels' walls meet.

## ALTEngine-update-220-348: Explorer Mode (a new Modern option, off until turned on)

The level generator is in the game. Options > Modern > Explorer Mode adds Explorer Mode to the main menu; its
screen sets the seed, the level the pieces come from, the size, turning, creatures, pickups and whether the
exit leads to the next seed. With Modern off nothing changes. The account, with what was checked and what was
not, is in `Notes/procedural-levels.md` ("Explorer Mode: the generator in the game").

To check in play (Edward):

- Turn it on, start a run with "Any" and the default size, and play a few levels through.
- Doors: each should open with the use key from either side.
- A source with lifts (3.2.1 to 3.2.4, 3.8.1): whether the lifts work where they land.
- A death, and Load Game from the pause menu, during a run.
- A gamepad on the Explorer Mode screen.

Still to do (locked doors came in 222-349): the seed shown in play; the two new strings and the screen's rows in the other languages.

## ALTEngine-update-219-347: turned pieces, and the vents corrected (no change to the game)

Takes the place of 218-347, which did not go up; it holds that update too.

- **Scripts**: `join.py` turns pieces (stairs, ramps, diagonals, facings, doors, start angle); a door needs
  something behind it; a locked door without its switch is unlocked; heights kept in range; walls over unused
  openings in panels. `cat.py`, `analyse.py`, `figures.py`: vent shafts are the low cells, not attribute 6.
- **Correction**: update 217 called attribute 6 "vent cells" (724 of them). They are the cells under doors.
  The page, the pictures and the notes now count the low runs instead: 288 cells in 41 pieces.
- **`docs/`**: the page has a new section, "Real level files from the pieces", with three plans and two views
  from the game; all pictures drawn again.
- **Notes**: `Notes/procedural-levels.md`, "Turned pieces".
- **Checked**: stairs in all four turns against the floor-height rule; 53 turned doors on their door cells;
  12 of 12 seeds of 1.1.1 end and can be walked; a turned level played part of the way; the page at desktop
  and phone width. **Not checked**: a turned door opening, ramps walked, the exit by hand, lifts.
- **Not started**: pieces from different levels in one file.

## ALTEngine-update-218-347: the first joined level file (no change to the game)

- **Scripts** (`ALTEngine/tools/LevelCatalogue`): `rawmap.py` (reads and writes a level file exactly),
  `join.py` (writes a new level from pieces of one level), `check.py` (can the exit be walked to); `gen.py`
  records its plan, heads for the exit from half way and lets a door sit beside its neighbour.
- **Notes**: `Notes/procedural-levels.md`, "The first joined level file": how it is built, the limits found
  (128 cells each way, one source level, no turning yet).
- **Checked**: all 45 disc levels read and written back byte for byte; a joined 1.1.1 loaded and played in a
  test install through four pieces (door, corridor, steps, room); 11 joined files with exits pass the walk
  check. **Not checked**: the walk to the exit by hand, a lift in a joined level, anything in the original game.

## ALTEngine-update-217-346: the catalogue as a website, with vents, lifts, queens, door frames and enemies (no change to the game)

- **`docs/`**: the catalogue page and 60 pictures, for GitHub Pages. Edward turns it on in the repository's
  settings (Pages, deploy from `main`, folder `/docs`).
- **Scripts** (`ALTEngine/tools/LevelCatalogue`): vent cells, jets, queen chambers, door frames and texture
  sets recorded per piece; `figures.py` for the totals; `page.py` writes the page; the assembler keeps doors to
  their own texture set and can end a route in a queen chamber.
- **Notes**: `Notes/procedural-levels.md`, "second pass" and "Enemies" (the Expanded toggle, and that it cannot
  go with export).
- **Checked**: all 45 levels cut again; the page drawn at desktop and phone width. The game's code is
  untouched. **Not checked**: the page as served by GitHub Pages.

## ALTEngine-update-216-345: the first level catalogue for procedural levels (no change to the game)

- **New tool** `ALTLevelCatalogue` (src/Tools/LevelCatalogueMain.cpp): writes every level out as plain data.
- **Trial scripts** in `ALTEngine/tools/LevelCatalogue`: the cutting rules, the pictures, a trial assembler.
- **Findings and the plan**: `Notes/procedural-levels.md`, "The first catalogue". 1,432 pieces from 36 grounds;
  the 4-cell, 48-unit opening is the common join and the door's size.
- **Checked**: the tool builds without warnings and reads all 45 levels; the 325 tests still pass; every level
  was cut and drawn; the assembler made four layouts. **Not checked**: anything in play. No generated level
  file exists yet, so nothing has been walked through.
- **Open, for Edward**: go through the cuts; say whether the nine kinds and the proposed settings are right.

## ALTEngine-update-215-344: gamepads, the ARM64 build, the waiting room, and how a deathmatch ends (1.0.1)

**Gamepads (OURS).** `Bootstrap/Gamepad.h/.cpp`. Every event loop calls `Gamepad::PollEvent` in place of
SDL_PollEvent. In the menus it follows each pad press with a made key event (d-pad and left stick the arrows,
A and Start Return, B and Back Escape, X Backspace, Y Tab, shoulders and triggers Page Down / Page Up), so no
screen knows of pads. In play (`SetMenuKeys(false)`, GameplayScreen's `PadInPlay`, on again for the pause menu)
no keys are made: the bindings (`KeyBindings::GetPadBinding`, config `Key_2_N`, DeviceKind::Joystick; value
1 + SDL_GamepadButton, 100 and 101 the triggers) are folded into `mergedKeys` as the mouse's are, the left
stick holds the four move keys past 0.35, and the right stick adds to `pendingMouseYaw` (Turn Speed, config
`PadTurnSpeed`, slider sentinel -7). Redefine for the pad turns the made keys off while it waits.
Not done: typing with a pad (names, addresses), rumble, a second player's pad. Tested with SDL's virtual pad
only, not with real hardware.

**ARM64.** `.github/workflows/build.yml` has `ubuntu-24.04-arm` in its matrix; its artifact is
ALTEngine-Linux-ARM64, and the patch-notes steps run on the x86-64 Linux job only. Not yet seen to run: the
workflow has not been run since the change. The source was checked for the usual traps (no x86-only code, files
read byte by byte, the tests pass with plain char unsigned). The renderer needs Vulkan on Linux (SDL's GPU
layer); there is no OpenGL ES path, which rules out many cheap handhelds until there is one.

**The waiting room (OURS).** `Session::OpenLobby / InLobby / StartGame`; the Welcome carries `lobby`; StartGame
is a LevelStart for the level already named, with the serial one up. LevelStart is now said again every second
in every mode. `MultiplayerLobbyScreen` (Screens/MultiplayerScreens). Protocol version 10.

**How a deathmatch ends**, from the original (state: the minimum-length timer DAT_00248178, exit active
DAT_00248182, evacuation started DAT_00402d8d and its timer DAT_00402d3c, reached-the-exit DAT_000ace21; the
timer interrupt at 0x5a87a is 70 a second):

| Rule | Original | Port |
|---|---|---|
| Minimum game length, minutes 1-60, x 4200 ticks | 0x16552, 0x16218, FUN_00056d50, 0x118af | `Session::SetMinGameLength`, counted from the level's start |
| At nought the host shows 173, sets exit active, sends 0x1b on every poll; runs command chain 0x3f on levels 0x2b, 0x2c | FUN_0003b6dc, FUN_000419f0 | Event ExitActive; `Match{ExitActive}`; the chain run on every machine (OURS) |
| The exit switch (types 0x16, 0x18, 0x1a): nothing unless active, nothing once started; else 0x834 ticks, send 0x1c; no battery | FUN_00036f4c | the switch handler in GameplayScreen; `Session::StartEvacuation` |
| 0x1c heard: 174, own countdown | 0x55dc8 | Event Evacuate |
| Countdown: 177 with ticks / 70 + 1 at (0x20, 0x32); sound 0x63 at 0x2bc; at 0 the level is over | FUN_0005703c, 0x5a8c1, 0x5720e | `evacEndsAt` in GameplayScreen |
| End Level (command 8): level over, send 0x1d, reached-the-exit set | 0x40e72 | `reachedExit`; `Session::ReportLevelOver`; `PlayerInventoryState::reachedNetworkExit` |
| 0x1d heard while counting: 175, level over. Heard before the countdown: nothing | 0x55e5c | Event Beaten |
| Scores, then 0x1e until all are ready or 0x348 ticks; next level = this + 1 on each machine | FUN_00010e38 at 0x1187d, FUN_0001560c | `ReportResultsDone`, `AllResultsDone`; the host names the next level (AdvanceLevel) |
| Level start and respawn: no reset for the one who reached the exit (health made 100); a full reset for all others; the pistol with 15 and 6 either way | FUN_000402f8 at 0x405a9, FUN_000407d0 | `PlayerInventoryState::NetworkStart`, at a deathmatch level's start and in `netRespawn` |
| Kills kept from map to map; a suicide is -1 | FUN_00056d50, FUN_000563ec | the session's roster and kill table, never cleared by a new level |

Ours, or not settled:
- After L909 the port goes back to L900. The original adds one with no bound; what it loads was not traced.
- The host names the next level; the original has each machine count by itself.
- The countdown's font is not traced (font C is used) and its colour is a green-to-white pulse for the
  original's run through palette entries 0xbf-0xfe.
- What chain 0x3f does on L908 and L909 was not looked at in play.
- A player who reaches the End Level trigger before the switch is thrown ends the level for themself alone, as
  the original has it, and waits for the host's next level. Whether any map lets that happen is level data.
- FUN_0003b5a0 (the host, at a level's start: objects scattered to random path nodes, type 7 objects hidden)
  is not ported; nor is the flag DAT_000a4d64 & 0x20 that skips the reset.
- Seen in play only with one machine (the host alone, the switch thrown by a test hook since removed): the
  message, the countdown, the scores, the next map and the loadout. Two machines are covered by the tests
  (NetTests: the waiting room; the exit switch, thirty seconds and the first one out), not by play.

**Ideas noted, not built:** Notes/procedural-levels.md (levels from sections and seeds).
