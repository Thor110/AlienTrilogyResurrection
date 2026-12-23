# ALTEngine patch notes

What changed in each version of ALTEngine, newest first. The version number lives in `ALTEngine/VERSION`;
it goes up with each release, and each release gets a section here.

The aim stays the same: with every Modern option off, the game plays as the 1996 original does. The Modern
options (Options > Modern) are the deliberate departures, each one off until you turn it on.

---

## 1.0.1

Everything since 1.0.0 (the build sent to testers on 22 November 2026).

### New

- **Gamepads.** A pad now plays the whole game. In the menus the d-pad or left stick moves, A selects, B or
  Back goes back, Start is Enter, and the shoulders or triggers are Page Up and Page Down (they size the pause
  menu's map with Auto Mapper Zoom on). In play the left stick moves and the right stick turns; with Free Look
  on it looks up and down too, and without it the stick's up and down are the original's Look Up and Look Down
  keys. The buttons are set under Options > Controls > Joystick, which is no longer greyed out: Redefine,
  Restore Defaults and a Turn Speed slider. As they come: right trigger fires, left trigger is Fire 2, A is Do
  / Use, B jumps (with Player Jumping on), X turns round, Y is the next weapon, LB runs, RB is the strafe
  modifier, the left stick pressed in is Run Mode, the d-pad picks weapons 1 to 4, Back opens the weapon menu
  and Start pauses. A pad cannot type a name or an address; that still needs a keyboard.
- **A waiting room for multiplayer.** Start Multiplayer Game now opens a room that lists who has joined, and
  the game begins when the host presses Enter. Those who join wait there too, and F2 to F9 send your messages.
  Joining a game already under way goes straight in, as before.
- **An ARM64 Linux build.** The build workflow now also builds and tests on a 64-bit ARM Linux machine
  (artifact `ALTEngine-Linux-ARM64`), for ARM boards and handhelds. The 3D view needs Vulkan on Linux, so a
  device without a working Vulkan driver will not draw the levels.

### Closer to the original: how a deathmatch ends

Read from the original's code. Until now a deathmatch was one map with no end.

- **Minimum game length** (Start Multiplayer Game, 1 to 60 minutes, 2 unless changed) now does what it says.
  When it is up, everyone is told "The exit switch is now active!". Before that the level's exit switch does
  nothing. It needs no battery in a network game.
- **Throwing the switch** gives everyone thirty seconds, counted on screen, with a warning sound at ten.
- **The first player out ends the level for everyone**: "Someone beat you out!!". So does anyone's count
  reaching nought, wherever they stand.
- **Then the scores, and the next map.** The game goes on to the next of the ten maps (after the tenth, the
  first again, which is ours: the original has no map after the tenth), and the kills go on counting from map
  to map.
- **What you keep.** Only the player who reached the exit keeps their weapons, ammunition and armour, with
  health made up to 100. Everyone else starts the next map with the pistol alone. Every player starts every
  map with 15 rounds loaded and 6 magazines.
- **Dying in a deathmatch loses what you carried**: you come back with the pistol, 15 rounds and 6 magazines,
  no armour, as the original has it. Before, you kept everything.

### New Modern option

- **Explorer Mode** (Options > Modern, off until turned on). Adds Explorer Mode to the main menu: new levels
  put together from pieces of the game's own levels by a seed. Its screen sets the seed (typed, stepped or
  picked at random), the level the pieces come from (or Any, where the seed picks), the size (4 to 40
  pieces), whether pieces may be turned, creatures, pickups, and whether the exit leads on to the next seed
  or back to the screen. The same seed and choices always give the same level. There is no briefing, no
  assessment and no saving in a generated level, and the game's own levels are not changed. Mix Levels on
  its screen (Off, 2 or 3) builds one level from pieces of up to three levels of the same episode, each with
  its own textures. Locked Doors (On or Off): a door stays locked where its switch can be reached first. A
  lift that could leave you stranded goes up and down by itself. Where two pieces meet, the gaps above and
  below are walled and a frame stands in the join (Frames At Joins, On or Off), in the texture that level's
  own posts and ribs wear. The original has no such mode. OURS.
- **Auto Mapper Zoom** (Options > Modern, off until turned on). The weapon menu's map can be made larger and
  moved about, as the Saturn's and PlayStation's can. With the map showing, the mouse wheel over it changes
  its size up to eight times, keeping what the pointer is on in place, and holding the left button on it
  drags it about. Or press Enter on Auto Mapper: the arrows then move the map, + and - (or Page Up and Page
  Down) change its size, and Enter or Escape gives the keys back to the menu. The DOS original shows the whole level at
  one size, which is what you get with the option off.

### Fixed

From two testers' lists (December 2026; BUG-REPORTS.md, 12):

- **A face hug ends.** After a hugger slid off your face it was never let go: it stayed "on" you unseen and
  took 1 health every second or so for the rest of the level, and no other hugger could jump. Loading a save
  cleared it. The hug also lasted twice as long as the original's and bit three times where the original
  bites twice. It now holds for the original's time, drops beside you and dies.
- **The game starts on Raging Terror**, the original's own default, unless you have chosen a difficulty. It
  started on Acid Reign, on which creatures have less health (a warrior fell to three shotgun rounds, not
  four) and their bodies leave no acid. If you never set a difficulty, yours changes with this.
- **Objects on a lift go with it**: its switch, crates, containers and barrels. They hung in the air or sat
  under the platform. Every object now stands on the floor under it at all times, as in the original.
- **The motion tracker** no longer shows, or sounds for, a creature that has stopped moving, nor a colonist
  whose chest has burst.
- **A creature killed by a grenade or charge that strikes it** leaves no body, so no acid and, on Xenomania,
  nothing to rise again. (One caught only by the blast still leaves a body, as in the original.)
- **Once you are dead** the panels, the tracker and the weapon are gone from the screen.
- **The level's music stops when the level ends**; it played on through the assessment and the next briefing.
- **Explosions are drawn in front of what blew up**, not hidden behind it.
- **A grenade points the way it was fired**; it faced one way on the map whatever way it flew.
- **The flamethrower** no longer makes a bullet's ricochet sound and puff where its flame meets a wall.
- **A round's impact is heard from where it struck**, fading with distance.
- **Sparks have their colours**: pale yellow off a wall or floor, teal and green off the two liquids, each a
  shade down as it dies. They were white.
- **The weapon menu's second entry reads "Night Vision"** when you carry goggles and no lamp, and from the
  thirteenth level on when you carry neither, as in the original. It always read "Shoulder Lamp".


- **Mouse buttons can be bound, the side buttons included.** Controls > Mouse let you choose a button or the
  wheel for any action, but the game never looked at the choices: the left and right buttons fired and
  nothing else on the mouse did anything. Every binding there now works, with any button the mouse has
  (4 and 5 are the side buttons), and a click shorter than a frame is no longer missed. The bindings that
  were always listed now do what they say: the middle button is Use, the wheel up is next weapon and the
  wheel down opens the weapon menu.
- **Tab opens the weapon menu** as well as Esc, as in the original; its key under Controls did nothing.
- **Run mode stays on from one level to the next.** It was switched off at every level's start; the original
  never switches it off by itself.

- **Eggs open as you come near, and are heard.** An egg never opened by itself: it sat closed until it was
  shot, and then opened in silence. Its closed animation was never started when the level began, and the egg
  waits for that animation to finish before it looks for the player. Now an egg opens when you come within
  six squares, with its sound, and lets its hugger out when you are within four and in its line of sight, as
  in the original. Expect far more face huggers than before on the levels with eggs (L141, L154, L161, L162,
  L222, L232, L262, L263, L381, L391).
- **Ripley speaks.** None of her remarks played, in any install: the list of speech samples (`SFX/SPCH.TXT`)
  was left out when the game was installed, so the game had nothing to say. New installs copy it; an install
  made before now uses the same list kept inside the game, so nothing needs installing again. Her remarks also
  draw from the game's one run of random numbers now, as the original's do.
- **Loading a save made in mid-level** (Save Anywhere) no longer leaves every creature standing still: they
  lost their speed and the range they wake at, so they never woke and never moved.
- **Replaying a failed mission** gives the flamethrower and the smart gun their own limits (500, and 100 with
  9 spare). The two were the wrong way round, so the flamethrower came back with 100 at most and the smart
  gun lost its spare magazines.
- **The face hugger's crawl no longer comes back.** About one hug in four, once the creature had slid off, it
  climbed back onto the face and stayed there, with nothing behind it (new in 1.0.0, with the creature landing
  beside you). See also BUG-REPORTS.md, report 8.
- Closing the window during a death film closes the game; it went back to the menu.

### Level fixes (these suit the original game too, and are in ALTViewer's patch button)

- **L381's see-through floors over the lift shafts**: the edges and corners now meet. On all 22 floors the two
  middle edge squares at the top swap places and turn half way round, as do the two at the bottom; the corner
  triangles take the tiles and corner orders Edward picked, and every floor's edges and corners now match one
  model floor's (mirrored where its oval runs the other way). 219 faces in one patch, replacing 1.0.0's 97; the
  floor at cells 77/37 no longer borrows a texture from another page. See Patch/L381LEV.txt.
- **L351, the top of the wall above faces 3615-3636**: the four faces along it showed only from one room, leaving
  a gap from the other; they are now double-sided, like the wall below, and the stretched left corner triangle
  mirrors the right one. See Patch/L351LEV.txt.

### Closer to the original

A second comparison against the original's code: the creature spawn, the weapons and keys, the objects and
the pickups.

- **Keys 4 and 5 are the smart gun and the flamethrower**, as in the original. ALTEngine had them the other
  way round. If you have set your own keys for "Select Weapon 4" and "5", they follow the same change.
- **The weapon keys are read as held.** Holding "next weapon" goes on stepping through your weapons, one each
  time the weapon in hand is ready; a number key held while a weapon is being changed takes effect when the
  change ends. They needed a fresh press each time.
- **The weapon menu opens only from a weapon at rest**: not in mid-shot, during a reload or while a weapon is
  being raised or lowered. A press at those moments is dropped, as in the original.
- **A pulse rifle with grenades and no rounds can be taken out again.** Once put away it could not be chosen.
- **The flamethrower flickers the level's light** and makes its noise once at the start of each burst. Held, it
  lit the level and alerted creatures for as long as it flamed.
- **Replaying a failed mission** starts with the weapon you began the level holding, not the one you failed
  with.
- **Creatures drop what they should.** Seventeen soldiers and handlers on L212, L222 and L231 dropped nothing
  when killed; they now drop their pulse ammunition and grenades.
- **A pickup named by more than one crate or creature comes out every time.** It came out once: L371's seismic
  charges (three synthetics carry them, one dropped), and items shared by two crates on L122, L141, L222 and
  L903.
- **A pickup that is out from the start stays out** even when a crate also holds one: pistol ammunition on
  L112 and an item on L222 were hidden until their crate was broken.
- **Objects on a sloping floor stand at the right height**: L381's egg husks, two objects on L908 and L131's
  windows were 64 units too low or too high.
- **A creature let out of a crate** starts its leap from the right height, and only a hugger or a chest
  burster takes the crate's facing; other creatures keep their own.
- **The colonists and the queen start their first animation as the original does**, like the eggs in the last
  zip.
- A door whose record gives it a threshold of 0 stays shut (no shipped level has one).

- **Trigger cells are tested once for each game pass**, on the cell that pass ended on. A slow frame, or the
  doubled rate with speed compensation, ran two or three passes and tested only the last cell, so a trigger
  crossed in between did not fire.
- **A round keeps its mark over another trigger's cell.** A round that had set off a trigger, crossed a cell
  of one that rounds do not set off, and came back onto the first set it off a second time.
- **A battery pickup is one battery**, whatever amount its record carries.
- **Network games:** a weapon you already hold is left lying, as in the original; it was taken for its
  ammunition.

### Installing

- **Installing over an existing install** no longer leaves the disc's own files in place of the fixed ones.
  The texture sheets (and, with the Padding Trim off, the levels) came out exactly as on the disc while the
  readout said "already blanked" and "already clean". Each kept copy is now checked against what was made.
- **A fix is never written into a file in the wrong layout.** If a level's untrimmed copy has gone, or a file
  cannot be put back at the start, that file is left alone and named; it used to be patched by offset in the
  wrong place and then read as "already applied" for good.
- **An original game's folder is never changed.** A folder named in `altengine.cfg`, or the disc's files copied
  beside the executable, is now installed from into `GameData`, as a folder picked on the MU/TH/UR screen
  already was. Before, ALTEngine's own changes (the Level Cleanup, the blanking, the trim), which the original
  cannot read, were made to it where it stood.
- **A disc whose names show in lower case** (Linux, an ISO without long names) installs; its films and
  language files are installed under the names the game looks for.
- A folder name outside the Windows code page no longer stops the game at start.
- A source that already has the music as `CD/MUSIC/trackNN.wav` has it copied. The message when no music
  could be read says what to do, rather than "this can be retried later".
- "ALTEngine model face edits" reports "already made" on an ordinary start, like every other stage.

### Multiplayer

- An empty network message no longer holds up the rest of that frame's messages.
- A player who leaves a co-operative game and joins again is sent everything that was set off before,
  including what they set off themselves.
- A hit with negative damage is refused (it added health).

### Overrides

- A level replaced by an OBJ file draws every group of a texture page; only the last was drawn.

---

## 1.0.0

Everything since 0.9.9 (the build sent to testers on 17 November 2026).

### Closer to the original

- **Eggs always let a hugger out.** The original makes a new creature every time something spawns one; it
  never checks whether that creature is already in play. On L232 eight eggs hold huggers that are in play from
  the start, so those eggs opened with nothing inside. The same goes for a trigger or crate that spawns a
  creature a second time.
- **Steam and flame vents pause.** 27 vents (L112's steam pipes among them) have a stop point of 0, which was
  being replaced by a default, so they jetted without the gap you wait for. A pipe with health can now be
  burst from its first moment and takes automatic fire at the rate it comes; it was shrugging off hits for 16
  ticks after each one.
- **Soldiers, synthetics and handlers fire as the original's do.** One that can't find a way forward opens
  fire from where it stands; one on a balcony or down in a pit fires up or down at you; one that has fired
  from a distance first tries to close in. Their rounds now hit crates, barrels and switches, are stopped by
  water and acid floors, pass through gaps a round fits through, set off the triggers that respond to them,
  and shatter on walls.
- **The face hug:** the fingers keep wriggling for the whole hug (they played once and froze), the creature
  climbs and falls at the original's pace, bobs as it holds on, keeps hurting until it has slid fully off,
  and drops to the floor beside you rather than exactly where you stand.
- **The queen's death** sets off what it opens only once her death has played out, not on the killing shot.
- **No more invisible walls on lifts.** The lifts are set up before the level's objects, as in the original, so a
  crate or switch on a lift that starts at the top stands on the platform. They were placed first, at the floor of
  the shaft, hidden under the platform while still blocking their cells: an invisible wall on the big lifts of L141
  (Garage, the lift's switch) and L154 (three crates), and on lifts on L351, L371 and L908.
- A creature shot dead in mid-leap falls at once instead of carrying on upward.
- Ceiling creatures carry on under a lower stretch of ceiling (the original's test against it never fires).
- Creatures settle onto stairs and steps on the same tick as the original, not one ahead.
- Colonists sit where their level puts them: each one's distance from its wall is in the level file, and many
  sit into it. They were all moved a fixed 0x40 out.

### Every routine, compared again

A review of every routine in the original against ALTEngine's, one block of the program at a time.

**Missions**
- **The chapter films play**: S1_2 before the first level of chapter 2, S2_3 before chapter 3, and GAMEOVER
  when the last level is done, as in the original. They were never played.
- The bonus levels and L321-L325 go straight on, with no Mission Assessment and no end-of-level prompt, as in
  the original.
- **Replaying a failed mission** gives back what the original does: the pistol, plus the ammunition you started
  the level with added to what you have left (within each weapon's limits), and your starting grenades, charges,
  health and armour. It used to restore the start exactly.

**The player and weapons**
- Holding strafe with a turn key strafes straight, as in the original (it also walked forwards or back).
- Weapon keys do nothing while a weapon is being raised or lowered; the first key pressed in a tick wins.
  "Next weapon" waits until the weapon is idle.
- **"Run Mode"** shows at the top left while Caps Lock's run is on, as in the original.
- **The Pause/Break key** freezes the game with "P A U S E D" on screen and the music held, until it is pressed
  again (not in a network game). Escape still opens the pause menu.
- The use key works triggers on its press, not while held.
- The pulse rifle stays in your hands while it has grenades left. A weapon that runs dry with nothing else to go
  to drops to the pistol with one round, as in the original, rather than reloading.
- The smart gun's spare rounds (with one or two targets locked) fly at the original's speeds.

**Items, objects and effects**
- **Items thrown out of a crate or a creature** now fall, bounce and stop against walls the original's way:
  they bounce three times, lower each time, and stop sideways on the first landing. They can be picked up
  while still in the air. (They used to fall with a made-up gravity, never bounce, and could not be collected
  until they landed.)
- A broken crate makes one explosion at itself, as in the original; only the two wall types go up in the
  scattered six. Objects 0x21-0x25 are drawn at their own size.
- A round's shattered pieces fly outwards in all directions and fall back down; they spread less over water.
- Blood and casings fall after they move, not before, as in the original. Grenades and charges move before
  their fuse is checked, so they go off where they have moved to.
- On Hard the player's tracer rounds aren't drawn, and creatures' rounds are drawn only on Easy, as in the
  original.
- A grenade or charge hits a creature only in an area of the map it can reach, the same test a round has.
- An explosion's blast reaches the original's cells: the inner ring skips low cells under a ceiling (attribute
  6), and the outer ring follows any open inner cell.
- Lights (light mode 4) are flat, as in the original, and lights and animated textures wrap round as the
  original's do.

**Creatures**
- A creature's sight and hearing use this tick's distance, not the last tick's.
- A hugger out of an egg starts 0x20 above the floor, and a colonist's burster 0x40.
- A face hugger on your face bobs at the original's speed.
- A vent hit while switched off, out of sight or far away stays in its hit state until it can act, as in the
  original. The queen's death sets off her commands a tick after her death has played.

**Doors and lifts**
- "Door powered up" and "Door activated" show as in the original: activated when the door's last switch is
  thrown (not in a network game), powered up for the ones before.
- A lift's wait is a byte, as in the original's.

**Sound**
- **Volumes follow the original's curve.** Most sounds are at full volume from slider 6 up; a creature's or a
  vent's sound is full close to and fades only a little with distance. ALTEngine's sounds were about half as
  loud close to.
- Footsteps, pickups and other fixed-volume sounds can overlap themselves, as in the original.
- Seven sounds at once besides your own, as in the original; when all seven are busy, a new sound is dropped
  rather than cutting another off.

**Screen fades**
- **The original's fades are in.** A level fades in as it starts and fades out however it ends (the exit,
  death, quitting from the pause menu); the Mission Assessment and the end-of-level prompt fade in and out, with
  the original's moment of black between them. As in the original, it is not a black curtain: each colour is
  taken down by a fixed amount a frame, so bright things (the HUD, your gun, lit walls) go first and dim
  corners last. Glass, flames and steam are drawn without that colour in the original and stay as they are.
- The main menu fades in as it opens and fades out when a game starts (Start Game or a level from Level
  Select); the load screen fades out once a save is chosen. Moving between the menu's own pages (Options, the
  load screen, multiplayer) does not fade, as in the original.
- Killed in a network game, the screen fades out where you fell and fades in again where you come back, as in
  the original. You stay down (no moving, firing or picking up) until it is black; the frag is scored at once.

**Multiplayer**
- A hit from another player names them as the attacker even when it does no damage; a frag goes to the player
  who hit you last.

**The attract demos and the multiplayer scores**
- **The attract demos are in.** Leave the main menu alone for about fifty seconds and, as in the original, it
  fades out and plays the next step of its cycle: the intro, then the demo of 1.1.1, the intro, 2.1.1, the
  intro, 3.1.1. A demo is the original's own recording (GFX/DEMO111.BIN and the others), played at the lowest
  difficulty; any key ends it. "DEMO" blinks at the top of the screen, as in the original.
- **A round fired at a creature right against the gun now hits it.** The original tests a new round at the
  muzzle and one step out before it flies; ALTEngine now does the same.
- **The demos play at the pace they were recorded at**: with the original's speed compensation on (and
  without Faster Xenomorphs), whatever your own setting. Under the one-pass pacing the creatures got twice
  the time against each recorded keypress, and the first face hugger was on the player before the first shot.
- **The creatures move on the same pass as the gun fires**, the second of each pair, as in the original
  (they were on the first).
- **A gunshot's (or a door's) noise lasts as long as in the original.** With speed compensation on it was
  dying away twice as fast, so creatures stopped hearing it early.
- **The original's own random numbers.** ALTEngine now uses the game's generator, seeded the same way at the
  start of every level, for everything that was random: the creatures' choices, the spread of shots and
  sparks, the lights' flicker, the texture animations, the debris, Ripley's remarks. The attract demo of 1.1.1
  now plays out as the original's does almost to the end - the face hugger shot in mid-leap, every pickup on
  the way, not a scratch taken.
- **Flickering lights and animated textures keep the original's pace** with speed compensation on (they ran at
  half speed).
- **The scores after a deathmatch**: the original's results screen - who killed whom, each player's own
  deaths taken off in their own column, and the total, highest first, in each player's colour. Any key, or
  twenty seconds, goes on. (It has room for all eight of ALTEngine's players.)

### The level fixes

The fix stages are as in 0.9.9 (`Patch/README.txt`), with two additions: the first stage now also takes out
duplicate object records, after the duplicate models, and ALTEngine's own file fixes (stage 5) now also cover
door and lift faces the original cannot draw, kept apart from the fixes made for both.

- **Six floor triangles that nothing drew are back**: one on L111 and L900 by the foot of the slanted wall (face
  9040), and one at each corner of L131's raised centre (faces 2476, 2494, 2989, 3007). They are in the
  original's files with draw routine 3, which the game has no way to draw. L131's now match the four round the
  other console - texture, routine and the way they sit on their tiles (Edward); L111's has routine 2 and its
  neighbours' texture, 18.
- **L381: the see-through floor over the lifts**, the first of its kind put right (Edward): two faces turned
  half way round and two given each other's texture. The rest of them are still to follow.
- **L906: the doubled-up crate is gone** (Edward). Two identical crates stood in the same cell, one inside the
  other, so shooting one revealed the second. The empty one is taken out of the level file, in a new step of the
  first stage: duplicate object records, after the duplicate models. For the original game too.
- **L381: the 22 see-through floors over the lift shafts follow one pattern** (Edward). The oval in each floor's
  middle runs left, left, right, left, right, right across the room's columns; seven floors had it the wrong way
  round and are mirrored whole, and one floor's corner triangle is put right. For the original game too.
- **L381: the lift platforms' corners** (ALTEngine only, Edward). Two of the four corner triangles of the
  platform all 13 of the level's big lifts use had their texture cut the wrong way; each is now the mirror image
  of the corner across from it. The original game cannot draw that (it hides the back of every lift face, and a
  mirrored triangle is a turned-over one), so this is one of ALTEngine's own file fixes, never offered for the
  original: ALTEngine marks the two faces and draws them from both sides (`Patch/L381LEV.txt`, its ALTENGINE
  ONLY section).
- **L906: the 53 bridge and fence faces turned and mirrored in the file are back as they were.** They were
  converted from ALTViewer's old model-export remaps, and most, if not all, were wrong; only the fixes made by
  hand stay. (A game patched by an older ALTViewer keeps them until L906LEV.MAP is copied from the disc again.)
- **L906: the bridge sides turned the right way** - 48 faces turned a quarter-turn clockwise (19 of them also
  mirrored), and 28 more flipped top to bottom (Edward). The piece of bridge side under the railing at the
  far end, missing from the start, is there now: it was always in the file but faced the wrong way (texture 217).

- **L371: the 29 corner faces drawn as squashed quads are double-sided** (Edward). The original hides a squashed
  quad when its facing test lands on the two corners that are the same point; the double-sided version of the
  same draw tests nothing, and looks the same (no see-through texels in those tiles). For the original game too.

### Changed

- **Modern: Speed Compensation is gone** - far too fast to play. ALTEngine always runs at the original's -so
  pacing; only the attract demos play at the pacing they were recorded at.
- **Items on a lift ride it.** A pickup lying on a lift's floor goes up and down with the platform; it used to
  stay hanging where the level put it.

---

## 0.9.9

Everything since 0.9.8.

A third review of the original's code against ALTEngine, this time looking for what makes play feel slightly
off: rates, timing, rounding and the order things happen in.

### Closer to the original

**The player**
- **Falling and climbing.** Walking off a ledge, you now drop to the floor at the original's speed (0x100 a
  step) instead of landing at once, and climb up the same way. A long fall that lands exactly on the floor
  hurts, as in the original (it skips armour); landing in water or slime makes its sound.
- The killing hit's knockback no longer slides your body two cells while you die.
- The view tips on ramps the way the original's does when facing along them (one direction was the wrong way
  round).
- Mouse turning is smooth at high frame rates. The view used to run ahead and jump back every tick, a fine
  judder while turning.

**Weapons**
- **The smart gun's firing sound no longer stops** (bug report 6). The real cause hit every sound: once a sound
  had finished, the audio system still counted it as playing, so the same sound was refused from then on, and
  sounds went missing at random once a dozen had played. Fixed for every sound.
- The smart gun, shotgun, pulse rifle and flamethrower now play the original's own animations, with their own
  sounds at the right frame: the shotgun's pump, the smart gun's reload. Their rates of fire and reload times
  are the original's (the smart gun was firing 60% too fast).
- **The pulse rifle shows its own firing art.** It was drawing its grenade art when firing, its firing art when
  reloading, and its reload art for the grenade.
- Switching weapons runs at the original's speed: down for 9 steps, up for 8. You can't fire or throw while
  the weapon is lowered.
- The lamp's sound no longer cuts off your gunfire.
- **Weapons fire and animate at the original's speed against the world.** The weapon pacing's default is now 2
  (it was 3): with ALTEngine's default timing the original steps the weapon every game tick, and 3 ran it on
  only two ticks of three, so every gun fired and moved at two thirds of its speed. A `WeaponFrameInterrupts`
  value already in your config file is kept; remove it (or set 2) to get the new default.

**Creatures**
- **Warriors walking backwards and sideways:** a creature now picks the view it is drawn in after it has
  turned, as the original does. It used to show the way it faced a moment before, so on setting off each new
  leg it walked a step in a view up to 45 degrees off its path.
- A creature near a path node no longer heads for a random point around it, often beside or behind it.
- Creatures climb and duck the original's heights. They step up a little more (0x120), aren't let into
  passages too low for them, and walk along a drop's edge as the original's do.
- Their timers keep counting while they flinch, as in the original.
- The queen notices you only in her sight cone.
- **On Hard, the dead come back.** As in the original: a body left lying while you're far away gets up again.

**The world**
- **Doors make their sounds** (opening, closing, the thud). A door opening also makes the noise that wakes
  creatures nearby, as a shot does.
- **Flickering, strobing and pulsing lights** (three light modes the port didn't have) now work, on most
  levels. L111's red alarm lights pulse for good instead of dying out after 18 seconds.
- The gun is no longer blown out white by its own muzzle flash.
- "Lift activated" shows every time a lift is called, not only the first.
- Motion tracker blips move a cell at a time, as the original's do.
- Flames and steam jets flicker at the original's speed at any frame rate.
- Triggers and pickups are checked once per game tick, not once per frame (at high frame rates some trigger
  commands ran several times over). No pickups are collected while you're dying.

**Multiplayer**
- Bots move, turn and fire at the players' own rate (they were twice as fast).

### The level fixes, in stages

Every fix to the game's files now runs in a fixed order, each stage working on the files as the stage before
leaves them, the same in ALTEngine and in ALTViewer's patch button (`Patch/README.txt` explains each one):

1. the duplicate door and lift models taken out;
2. the level fixes (geometry, objects, lifts, doors);
3. the texture fixes (texture numbers, turns, flips, the texture sheets);
4. **the missing faces** - new in the global fixes;
5. ALTEngine only: the Level Cleanup, the texture blanking, ALTEngine's own file fixes, and last the padding trim.

- **The missing faces are now fixed for the original game too.** On 36 levels the first cell of the map never
  had its faces drawn (an off-by-one in the original's level files); some of those faces fill real holes, like
  the floors on L212, L242 and L243 and the wall on L161. ALTEngine's Level Cleanup used to put them back, so
  with the cleanup off they were missing. They are now a stage of their own, with L211's missing floor, applied
  whether the cleanup is on or off, and ALTViewer's patch button puts them in for the original game.
- **L232: the missing wall in the boiler room, by the grate** (reported on Discord), is in, with the texture
  Edward picked (193, flipped).
- **The padding trim** (ALTEngine only, Options > Testing > Padding Trim, on by default): the level files lose
  the bytes the game never reads, about 10% of them (1.9 MB across the 45 levels). The levels play exactly the
  same. Turned off, the untrimmed files come back at the next start. ALTViewer reads the trimmed levels too.
- **The face hugger's art is fixed in ALTEngine's copy of FINGERS.B16** (ALTEngine only). The two rows under
  the creature, filled since 0.9.6 so it reaches the bottom of the screen, were made in code every time the art
  loaded; they are now in the file itself, the same pictures (`Patch/FINGERS.txt`).
- With the faces in, face numbers on most levels are one higher than before from the first cell's faces on
  (the Face Index Display shows the new numbers).
- ALTViewer's patch button can be pressed again over a patched game: it takes the missing faces out, checks the
  byte patches, and puts them back. ALTEngine does the same when it is installed from a game ALTViewer patched.
- **ALTViewer reads ALTEngine's files**: the trimmed levels (Level Viewer) and the face hugger's taller frames
  (Graphics Viewer). Its patch button stays hidden on an ALTEngine install, whose patches are already in, and
  refuses one if pressed: its byte patches are for the original game's files.

### New

- **Options > Graphics > Renderer**: Auto (the default, SDL's own choice), or Vulkan, Direct3D 12 or Metal -
  whichever this machine can run, so only those are listed. It takes effect the next time ALTEngine starts; one
  that will not start there falls back to Auto. The log says which one is drawing. (There is no OpenGL: the
  game's 3D is drawn through SDL's GPU API, which has none.)
- **ALTViewer beside ALTEngine** finds the game files ALTEngine installed (its `altengine.cfg`, else
  `GameData\CD`), and if ALTEngine has not been run yet, says so and closes: ALTEngine installs the files on its
  first start.

### Changed

- **No command window on Windows.** The window that opened behind the game is gone; what it showed now goes to
  `altengine.log` beside `ALTEngine.exe`, made afresh at every start - the file to send with a bug report. (A
  build configured with `-DALTENGINE_CONSOLE=ON` brings the window back, for testing.)
- **Picking a weapon from the pause menu is always on**, as in the original: Enter (or Right) on a weapon in the
  list switches to it. It was the Modern option Pause Weapon Select, which is gone.

---

## 0.9.8

Everything since 0.9.7.

### Fixes

- **Cutscenes in other languages** (reported by Pox83). With French, Italian or Spanish chosen, the game looked
  only for that language's videos, and skipped every one the disc or installation didn't have. It now plays
  the one that is there: the chosen language's, else the English one, else another language's. The same goes
  for the mission briefing text and the panel graphics, which were left blank.
- **Lift and bridge switches can be used again**, as in the original (reported on Discord). A switch thrown by a
  trigger with uses left comes back about a second later, ready to be thrown again; only a switch on a trigger's
  last use stays thrown. Before, every switch stayed thrown for good, so a lift called once could never be
  called back, and on L232 a player could be left stuck. 35 switches on 11 levels work this way (L131, L141,
  L213, L231, L232, L262, L311, L331, L371, L905, L908).
- **Cheats in the pause menu** stay as you set them. Turning one on and backing out showed it off again (it was
  still on underneath until the menu closed), and closing the menu could switch off a cheat that hadn't been
  touched that time. Now the menu shows what you picked, and the game takes every cheat's setting as the menu
  closes.

---

## 0.9.7

Everything since 0.9.6.

### Closer to the original

**Creatures** (a second audit of the creature routines against the original's code)
- Warriors walk backwards and sideways much less: a creature standing idle keeps turning its walk to face you
  each moment, as in the original, instead of keeping the view it had when it stopped.
- Creatures no longer stop a step short of a wall and turn: they look ahead from where this step takes them.
- A creature that stops while rising falls back down.
- Eggs, face huggers, the queen, colonists and vents run at the original's rate; before, some ran half as often.
- **Face huggers:**
  - one from an egg leaps out of it, on its leap animation;
  - one from a crate leaps out too, instead of walking out;
  - one on your face holds on for the original's time, taking 1 health each moment it holds, then lets go and
    falls away;
  - a waiting face hugger (or any creature) wakes when it sees you either way the original checks, not just
    one.
- A creature carrying a pickup throws it out when it dies, as in the original.

### Fixes

- A weapon switched to after another ran out of ammunition fires again. Running the shotgun dry and going back
  to the pistol left the pistol unable to fire.

---

## 0.9.6

Everything since 0.9.5.

### New

- **Invert Look** (Options > Controls > Mouse, under Mouse Sensitivity): moving the mouse forward looks down.
  It applies with Free Look on, the only time the mouse tips the view.
- **Mouse Sensitivity applies to both axes**: turning, Free Look's up and down, and (without Free Look) the
  mouse's forward and back walking, which it didn't scale before. 5 is the default and unchanged.
- **HUD Size** (Options > Graphics, a slider): the in-game HUD drawn smaller, down to 55% of the original's
  size, each part shrinking into its own corner - the map, items and messages top left, health top right,
  ammunition bottom left, the motion tracker bottom right. Full, the default, is the original's size, which
  already takes up a lot of the screen. The weapon in hand and a face hugger on your face keep their size, as
  they're part of the view.
- **Pause Weapon Select** (Modern option). Pick the weapon in hand from the pause menu's list: Enter (or Right)
  on a weapon you carry, with ammunition, switches to it, and the menu stays open. The original game has this;
  here it can be turned off. On in the Convenience and Modernised presets.
- **Multiplayer plays by the host's rules.** In deathmatch and co-operative games, every option that changes
  how the game plays is the host's choice, for every player:
  - **The host's choice for everyone:** Player Jumping, No Hit Immunity, Free Look, Render Distance,
    Live Minimap, Faster Xenomorphs, Speed Compensation, Pause Weapon Select, Enable Cheats, and the weapon
    pacing. With the host's cheats on, each player can turn their own on from the pause menu.
  - **Off for everyone:** Save Anywhere, and the testing aids Disable Enemy Spawn, Ghost Mode and Disable
    Resupply Timer.
  - **Each player's own:** Level Timer, Level Select, Skip End Level Screen, and everything else (sound, video,
    controls).

  Your own settings are left as they are and come back when the game ends.
- **Version check when joining.** Every player in a network game must run the same version of ALTEngine. A
  player on another version is turned away with a message saying which version the host runs and which they
  run. The same screen explains a full game, or a host that never answered (with a reminder about the UDP
  port). From 0.9.6 on, any two versions can tell each other this; a version before 0.9.6 can't read the
  message and still just times out.
- **Co-operative mode.** Play the story missions together over the network. Every player must reach the exit
  before the level ends, and the doors, lifts, switches, pickups and creatures are shared between machines.
  A guest joining a level already in progress is caught up behind a short loading screen.
- **Ripley speaks.** The original's speech lines play: when you're hurt (depending on how much health you have
  left), when you're killed, on some weapon changes and flamethrower bursts, when the queen is hit or killed,
  when a face hugger dies, at a battery switch with no battery, and while a face hugger has hold of you. Not in
  network games, as in the original. (Needs the SPCH files from the disc.)
- **The MU/TH/UR boot screen.** Everything the start-up does (finding the game, installing, ripping the music,
  patching, cleaning the levels) is now typed out on the game window in the MU/TH/UR style. Any key skips the
  typing.
- **A music playlist** (`extra/AlienTrilogyPlaylist.m3u8`) ships with releases, for playing the soundtrack
  outside the game.

### Closer to the original

**Pickups and weapons**
- **What carries into the next level is now the original's**, checked in its code:
  - **kept:** the weapons, their ammunition and spare magazines, grenades, seismic charges, the weapon in hand,
    and your health and armour (health and armour used to go back to 100 and 0 every level);
  - **taken away at each level's start:** batteries, shoulder lamps and night-vision goggles (and one still
    lit), and the Auto Mapper - the port used to keep these;
  - **a failed mission** is played again with what you had when you started it, not what you had left;
  - a level started from the main menu, or dying and going back to the menu, starts afresh: the pistol, full
    health, no armour.
  The Modern option "Keep Items" is gone: it was added on the mistaken belief that the original took the
  weapons away each level.
  Saves keep health and armour too.
- Pickups give what the level says: the amount into the loaded rounds and the spare magazines separately, each
  capped. They had been giving far too much (a box of 10 shotgun shells gave 110, a fuel can 530).
- Picking up magazines for the pistol, pulse rifle or smart gun in hand starts a reload.
- Firing and exploding barrels light up the level for a moment, as in the original.
- The weapon in your hand is drawn in the light of where you stand.
- The flamethrower's flames converge, as in the original.

**Creatures**
- A creature coming into play can't be hurt for a moment, as in the original. This is why the face hugger in
  the first level's middle row of barrels now leaps out instead of dying in the blast. Face huggers from eggs
  are the exception: they can be shot at once.
- Handlers walk at the original's speed (they were twice as fast).
- 29 vents on L122, L222 and L232 now start working at the beginning of the level; before, they waited for a
  trigger that never came.
- A colonist whose chestburster has come out can no longer be hurt.
- Creatures seen mirrored stay mirrored when they flinch or die.
- Face huggers no longer show through wall vents.

**The player**
- Dying: the view sinks to the floor before the death video, instead of cutting straight to it.
- In a network game, the pause between hits you can take is the original's shorter one.

**Sound**
- Taking a hit makes a sound again (a metallic clank when armour takes it).
- Blasts, barrels and breaking crates are quieter the further away they are.
- The pulse grenade's throw has its sound.
- The flamethrower's sound stops when you let go of the trigger.
- Picking things up makes a sound (each weapon and its ammunition its own).
- The burning and acid footstep plays only while the floor is actually hurting you.
- The motion tracker sounds as it should: clean blips at the original's sweep rate, not a crunchy doubled tick.
- The shotgun's sound plays once per shot.

**Levels and graphics**
- Each level plays its own music track. 27 levels had the wrong track; level 909 now has music.
- Doors are lit as in the original, not by the room they're in (some inner doors were much too dark).
- Animated textures run at the original's speed.
- 31 objects turned at an angle (L211's double crates, L141's steel coils, crates on L311 and L381) now face
  the right way.
- Switches are drawn at their original size.
- Flames and steam are drawn half see-through, as in the original.

**HUD and messages**
- Messages type out one at a time, a letter at a time, with a blinking caret, as in the original.
- "Battery required" shows at a battery switch when you have none.
- The speed and shield boxes count down in the original's units, not raw ticks.
- The item boxes are wide enough that a number never runs into its label.
- Messages start at the original's place when the Live Minimap is off.

### Fixes

- The face hugger on your face now reaches the bottom of the screen in every frame; a two-pixel strip of the
  world used to show under it. As each frame loads, the two empty rows under its drawn art are filled with
  copies of the art's last two rows (ALTEngine only; the game's files are unchanged).
- **Choosing the game folder:** no crash on a folder name with unusual characters; the SELECT button works with
  Windows display scaling; the path box can be clicked or typed into (Tab, Ctrl+V, Enter).
- **Installing from an existing installation** (not just the disc) now works, into ALTEngine's own folder; the
  original game's files are never changed. Repackaged releases missing some of the disc's files are reported
  clearly rather than half-installed.
- The level override geometry loads again; the old door-gap overlay (-GAP files) has been removed.

### Under the hood

- Every routine of the original game was compared with the port, one by one; this release carries the first
  batch of fixes from that audit. The rest are listed in `Notes/what-remains.md`.
- Every byte of the level files is now accounted for.
- Code clean-ups: duplicate code merged, stricter compiler warnings, and more tests (283 now).

---

## 0.9.5 and earlier

Not recorded here. See the repository's history and `Notes/` for what came before.
