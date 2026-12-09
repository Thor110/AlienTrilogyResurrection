# ALTEngine bug reports

Bugs reported by players, newest last. Each entry keeps the report as it was given, what was found, and
where it stands. When one is fixed, the fix goes in `PATCH-NOTES.md` under the version that carries it, and
the entry here is marked fixed with that version.

---

## 1. Cutscenes skipped in languages other than English

- **Reported by:** Pox83, on Discord (0.9.7)
- **Status:** fixed in 0.9.8
- **Report:** "When using a language other than English, skip the cutscenes, as they are identified by a
  different name."

**What happens.** With French, Italian or Spanish chosen, ALTEngine looks only for that language's video:
the name with the language's letter in front, cut to eight characters (`INTRO` becomes `FINTRO.AVI`,
`GAMEOVER` becomes `FGAMEOVE.AVI`; `Bootstrap/Localization.h`, `LocalizedBaseName`). If that file isn't
there, for instance on an English disc or installation, the video is skipped without a word on screen
(only "Could not find ... - skipping." in the log).

The same lookup is in two places:
- `main.cpp`: the start-up videos (the intro);
- `Screens/GameOverSequence.h`, `PlayOne`: the death videos and the game-complete video.

**Fixed (0.9.8).** When the chosen language's video isn't there, the game plays the one that is: it tries the
chosen language's name, then the English name (no letter), then French, Italian and Spanish. One function,
`FindLocalizedVideo` in `Bootstrap/Localization.h`, does this for the intro, the death videos and the
game-complete video.

The other per-language files had the same gap and now fall back the same way: the mission briefing text
(`MISSION?.TXT`) and the computer and panel graphics (`PNL0GFX?.16`, `PNL1GFX?.16`) try the chosen
language's letter first, then every other letter (U, E, F, I, S, G, J). Before, with French, Italian or
Spanish chosen, a disc without that language showed no briefing and no panel graphics. The speech has no
language versions, so it needs nothing.

---

## 2. Smoothed textures: marks on the main door, pixels missing from the firing pulse rifle

- **Reported by:** a player on Discord (0.9.7)
- **Status:** rifle likely fixed in 0.9.9; door open, screenshot needed
- **Report:** "Images with the "smoothed" filter applied show artifacts on the main door, and pixels are missing
  from the pulse rifle when it fires."

**What is known.** Smoothed (Options > Graphics > Quality) switches the level's and the models' textures to
bilinear filtering (`Renderer/ModelRenderer.cpp`, `samplerLinear`). The textures are packed together on shared
sheets, so at the edge of a face the filter blends in a little of the texture next to it on the sheet: the
likely cause of the marks on the door. Cut-out texels (the see-through ones) are dropped where the filtered
alpha falls under one half (`model.frag`, `clip(color.a - 0.5)`), which can eat thin edges.

The weapon in hand is not filtered at all (it is drawn with nearest sampling whatever the setting,
`Renderer/WeaponView.cpp`), so the rifle's missing pixels may be the muzzle flash or the rounds, which are
drawn in the world, or something else.

**To do.** Screenshots of both, Smoothed and Original, to see which faces and which part of the rifle. Then
the likely fix for the door: keep each face's texture lookup half a texel inside its own rectangle on the
sheet while smoothing (Original is unaffected and stays as it is).


**Update (0.9.9).** The pulse rifle half is likely fixed: the port was drawing the rifle's GRENADE art when it
fired (PULSE.B16's sections run idle, grenade, firing, reload, and the port took them in state order), so its
firing frames were the wrong pictures - with or without smoothing. The door's marks are still open: a
screenshot would confirm.
---

## 3. Lift and bridge switches can only be used once

- **Reported by:** two players on Discord (0.9.7)
- **Status:** fixed in 0.9.8
- **Reports:**
  - "For me, the biggest problem is that some switches for elevators and bridges cannot be pressed more than
    once - they don't become reactivatable - which forces you to replay the level."
  - "For example, I'm playing level 2.3.2, and the elevators can't be reactivated if you don't hit the switches
    on the first try; the small switches become unpressable, leaving you stuck inside that area. In the
    original game, those small pillars could be reactivated whenever needed."

**What happened.** The port kept every switch thrown for good once used. In the original, throwing a switch
(FUN_00036f4c) is handed the trigger's uses left: on a trigger's last use the switch stays thrown (state 1), but
on any other (unlimited, or more than one left) it is given state 2, and the switch's own task (LAB_0003846c,
then 0x380f4) plays its 8 frames, holds, and 72 ticks after the throw puts state 2 back to 0 (0x38380), ready
again. Only the four switch types (0x16, 0x18, 0x1a, 0x1b) run that task; cryopods and the rest stay thrown.

On L232, lift 3 (cells 22,29) is called by two switches (triggers 7 and 23, unlimited uses, each "throw the
switch, then add 2 to the lift"); after one ride the lift came back down and could not be called again.

**Fixed (0.9.8).** `Game/Triggers.cpp` passes the trigger's uses to the switch handler; `GameplayScreen.cpp`
gives such a switch state 2 and counts it back to 0 after 72 ticks (a saved game restarts the wait). 35
switches on 11 levels are of this kind: L131, L141 (10), L213, L231, L232, L262, L311, L331, L371, L905, L908.

---

## 4. L232: a missing texture in the boiler room, near a grate

- **Reported by:** a player on Discord (0.9.7), with report 3
- **Status:** fixed in 0.9.9
- **Report:** "By the way, in this level, a texture is missing in the boiler room, near a grate."

**What it is.** Edward found the hole (Face Index Display, Level Cleanup off): the wall between faces 179, 3, 1
and 7. It is the level's record 0 (vertices 6552, 6553, 6550, 6551, texture 194), the first face of the level's
first cell, which the original never draws. With Level Cleanup on (the default) ALTEngine already puts it back,
with its shipped texture 194; with it off, it is missing.

**Fixed (0.9.9).** The missing faces are now a global stage of their own (`data/MissingFaces.json`, ALTViewer's
`MissingFaces.cs`), run after every byte patch with or without the Level Cleanup, so the wall is there in the
original game too. Record 0's copy is given texture 193, flipped horizontally (routine 2), as Edward picked.

---

## 5. Face hugger on the face: part of the view shows in the bottom-left corner

- **Reported by:** a player on Discord (0.9.7)
- **Status:** fixed in 0.9.6 (the filled rows), in the file since 0.9.9
- **Report:** "In general, from the very beginning of the game - when you are attacked by a facehugger - a small
  portion of the image remains visible in the bottom-left corner; this isn't present in the original game,
  which I often play via DOSBox."

**What is known.** Since 0.9.6 the two empty rows under each frame of the face hugger's art are filled with
copies of its last two rows (`Screens/FaceHugOverlay.h`, `RepeatBottomRows`), so the art reaches the bottom of
the screen. Where those rows are themselves see-through, at the left, the copies are too, and the view shows
through: probably this corner. The original draws on a 320x200 screen, so its bottom rows may simply be off
screen.

**To do.** A screenshot (ideally the same moment in DOSBox), to see whether the gap is in the art's own rows
or below them. That decides the fix: fill the see-through corner, or move the art down. To fold into the
planned file fix of FINGERS.B16 (the ALTEngine-only patch).

**Update (0.9.9).** The two filled rows are now in ALTEngine's copy of FINGERS.B16 (`Patch/FINGERS.txt`), the
same pictures as before, so this report is unchanged by it. Measured from the fixed frames: at rest the art's
bottom row is drawn only in the middle, x 152 to 172 of the 320-wide view (the creature's tail), and the left
half's frames start at x 38 to 62 - so the bottom corners show the view in every frame, by the art's own shape,
not through a gap in it. If the original shows nothing there, the difference is more likely in where the
original's view ends (its 200-row screen, under the panels) than in the art. Still wants a screenshot of both.

**Resolved (Edward, 0.9.9).** The corner was the strip of empty rows under the art, the one the two filled rows
close: the report predates that fill reaching every frame. With the rows now part of ALTEngine's FINGERS.B16, it
is fixed.

---

## 6. Smart gun: firing again and again, its firing sound stops

- **Reported by:** Edward, in play (0.9.8)
- **Status:** fixed in 0.9.9
- **Report:** "repetitive firing of the smart gun makes the firing sound stop"

**What happened.** Two things together.
- The smart gun's original firing animation has four frames drawn from two images; the port counted images
  instead of frames, rejected the original animation, and used a stand-in without the sound cue. Its report
  then went through the general sound voices, which refuse a sound that is still playing.
- And SDL3 never reported a finished sound as finished: without a flush it keeps a few resampler frames
  queued for ever. So after the first shot the report was "still playing" for good, and refused.

**Fixed (0.9.9).** Every one-shot sound is flushed (`Audio/SfxPlayer.cpp`), so it reads finished once played
- which also fixes sounds going missing at random everywhere. And each weapon state now maps its frames to
images (`Renderer/WeaponData.h`), so the smart gun, shotgun, pulse rifle and flamethrower play their own
animations with their own cues.

---

## 7. Ripley's voice clips do not play at all

- **Reported by:** Edward, in play (1.0.0)
- **Status:** fixed in 1.0.1
- **Report:** "ripleys voice clips don't play at all"

**What happened.** The speech bank's list, `SFX/SPCH.TXT`, was not in the install's file list
(`data/DiscFileManifest.json`): the SFX folder's text files were all left out as "the original's per-level
sound lists", and this one went with them. `Audio/Speech.h` reads that file for the sample names and says
nothing without it, so no install ever had a line to play. The samples themselves (`VC*.RAW`) were always
copied.

**Fixed (1.0.1).** The file is installed. An install made before now, which has no disc to copy it from, uses
the disc's 35 lines kept in `Audio/Speech.h` (`DISC_LINES`); the file wins where it is present. The list's
last line is DOS's end-of-file mark, which is no longer read as a sample. Untested by ear: the test machine
has no sound.

---

## 8. Face huggers seem to hurt after they fall off

- **Reported by:** a player, through Edward (1.0.0)
- **Status:** one fault fixed in 1.0.1; the damage itself open, more detail needed
- **Report:** "facehuggers seem to cause damage after they fall off the player I believe"; later, "I'm getting
  chipped even after the facehugger drops down the screen"

**What was found.**
- **Fixed:** the crawl could start again after it had slid off. The creature then lands in a free cell beside
  the player, drawing a place at random and trying again next pass if the cell is taken. The player's own cell
  is always taken, which is one draw in four; on that pass the creature was still "pouncing", so the crawl
  began again, climbed back onto the face and stayed there with no creature to let go of it. No damage came
  with it, but it looks like a hugger that never left. (`GameplayScreen.cpp`, the crawl's start.)
- **Not changed - the drain while it slides off.** 1.0.0 made the hug go on hurting until the crawl is fully
  off (LAB_00030918, 0x30a6f-0x30a7e). With the damage cooldown that is at most one more hit, about 26 passes
  after it lets go, as the creature leaves the bottom of the view.
- **Not changed - the body's acid.** Above Easy an alien's body turns bare floor to acid once its death has
  played (the common task's state 8), and the hugger lands and dies within a cell of the player. Walking onto
  that cell burns, 1 at a time, for as long as the player stands on it. This is the likeliest thing the
  player saw.

**To settle.** Neither of the last two could be checked this time: LAB_00030918 and the common task are not
in the decompile, only in the disassembly. Wanted: the difficulty the player was on, and whether the damage
came while standing still (the drain) or on moving off (the acid); and from the disassembly, whether the
creature goes back to the common task after the hug, so that its body leaves acid at all.

**Looked at again (zip 197), with the player's second wording.** Still not settled; what the numbers say:
- Everything in the hug runs on the alternate pass (the creature's task, the crawl, the damage cooldown). In
  those ticks the creature holds on for 0x40, the cooldown lets a hit through every 0x1e, and the slide off
  takes 14 or 15. A hug that starts with the cooldown clear hurts at 0, 30 and 60 and not again. One that
  starts part way through a cooldown (another hugger's bite just before) can land one hit during the slide,
  when the crawl is almost off the bottom of the view. So the drain during the slide is 1 at most, and only
  sometimes.
- "Chipped" reads as more than that, which points at the acid: the creature lands within a square of the
  player and dies there, and above Easy its body turns bare floor to acid. Standing on that square burns 1 every
  30 ticks for as long as the player stays. Nothing shows the square is acid.
- **The crawl's speed depends on the original's frame rate.** FUN_000307c0 moves the crawl only when the
  pass counter (0xa6164) is 1, which is the last pass of a drawn frame (FUN_00012590 counts the passes of a
  frame down to 1). The port runs it every other pass, which is the original at about 17 frames a second. On a
  faster machine or DOSBox setting the original runs one pass a frame, the crawl moves every pass, and it is
  off the view in half the time, well before the next hit is due. A player comparing with DOSBox would see the
  hugger leave sooner and never hurt on the way down.

**Still needed.** The decompile holds functions only. The hug's task (LAB_00030918) and the creatures' common
task (LAB_000342b4) are labels in it, with no code. In Ghidra: go to each address, press F to make a function
there, and export again; or send the disassembly for 0x30918-0x30ac0 and 0x34e80-0x34f10. With those: whether
the hug hurts during the slide at all, and whether a hugger that dies after a hug leaves acid.

---

## 9. Eggs have no sound when they open

- **Reported by:** Edward, in play (1.0.0)
- **Status:** fixed in 1.0.1
- **Report:** "Eggs dont seem to have a sound for when they open"

**What happened.** Two faults, the first much the larger.
- **No egg opened by itself.** The level's build gave an egg its closed animation by number only
  (`Enemies::Build`), without starting its script. The egg's task waits for that script to end before it
  measures the distance to the player (`CreatureTasks::Egg`, CLOSED to CHECK), and a script never started never
  ends. So an egg stayed closed however near the player came. The original starts it at the spawn
  (FUN_0002f4b0(egg, 0), the spawn's case 1). Seen on L141 with the player placed two squares from three eggs:
  closed for as long as the game ran.
- **An egg opened by a shot made no sound.** A hit does open an egg, and its opening script's first step cues
  sound 0x2d (1501eggo). But creature cues are held back until a creature's second tick, to keep the level
  start quiet, and the tick count starts again after a flinch: the cue fell on tick 1 and was dropped.

**Fixed (1.0.1).** The build starts the egg's closed script. An egg's cue is no longer held back by the tick
count (its closed script has no cue, so the level start stays quiet). On L141 the three eggs now open 33 ticks
in, 1501eggo plays, and at 67 they let their huggers out with 1503egge. A test builds an egg from a level
record and checks it opens and cues.

**To check in play.** The levels with eggs will have many more huggers than testers have met so far.

---

## 10. Extra mouse buttons do not bind (buttons 4 and 5)

- **Reported by:** testers, through Edward (1.0.0)
- **Status:** fixed in 1.0.1
- **Report:** "extra mouse buttons not binding, ie mouse button 4 & 5"

**What happened.** The buttons did bind: Controls > Mouse stored whatever button was pressed, and showed
"MOUSE 4". But nothing in play read the mouse's bindings. `GameplayScreen.cpp` took the left button as Fire 1
and the right as Fire 2 whatever they were bound to, and no other button, nor the wheel, was looked at; the
defaults listed for Use (middle), next weapon (wheel up) and the weapon menu (wheel down) had never worked.

**Fixed (1.0.1).** A mouse button bound to an action counts as that action's key held down (the original reads
its mouse into the same input word as its keys), for every action and any button; a wheel notch holds its
action for one frame. Buttons pressed and let go inside one frame are caught from their events. The weapon
menu opens from the Weapon Select action's key (Tab) and from either menu action's mouse binding as well as
from Esc. Checked in play with Fire 1 on buttons 4 and 5: they fire, and the left button no longer does.

**For Edward:** the wheel-down default now really opens the weapon menu. If that is not wanted as a default,
it is `DefaultMouseBinding` in `Bootstrap/InputActions.h`.

---

## 11. Run mode turns itself off when a new level starts

- **Reported by:** testers, through Edward (1.0.0)
- **Status:** fixed in 1.0.1
- **Report:** "runmode turns itself off after starting a new level"

**What happened.** The latch was a variable of the level's own loop, so each level began with it off. The
original keeps it in one bit (0xad584, bit 1) that Caps Lock flips (0x42946) and nothing ever clears.

**Fixed (1.0.1).** The latch is kept between levels (`runModeLatch`, `GameplayScreen.cpp`), for as long as the
game runs. It is not kept in the settings file: the original starts with it off.

---

## 12. Two testers' lists (December 2026)

- **Reported by:** TrialMacameau and Ryan's Bizarre Adventure, on Discord (1.0.0), through Edward
- **Status:** below, item by item. Numbers are Ryan's; TrialMacameau's remarks on the same numbers are folded in.

The task routines the decompile lacks were read this time from the executable Edward supplied (the build the
decompile was made from); see HANDOFF.md, "Reading the executable".

| No. | Report | Finding | Status |
|---|---|---|---|
| 0a | No face in 3.8.1 in the exit | The exit room is the level's first cells; its face is the "first cell" face the missing-faces stage has put back since 0.9.9 (L381, cell 67,0) | already fixed; a screenshot if it is still seen |
| 0b | UI and gun should go at 0 HP | The dead player's task draws neither | fixed |
| 1 | Aliens walk backwards | The view chosen matches the original (FUN_000314b8). A creature does slide against its drawn facing when pushed back by a hit or a death, and for up to 8 ticks while turning to a new waypoint, in the original too | not a fault found; needs the creature and the moment |
| 2 | Shotgun kills a warrior in 3, not 4 | Damage and health match. The default difficulty did not: the original starts on Raging Terror (4 shots), the port on Acid Reign (3) | fixed (default) |
| 3 | Hugger does not fall off, hurts for ever | The crawl was restarted on the pass it finished, so its end was never seen and the creature never let go. Also held twice too long | fixed |
| 4 | Sounds seem off (knows the console versions) | Nothing specific to check | needs examples |
| 5 | Sparks the wrong colour | Drawn white; the original colours them by what was struck | fixed, with the index one lower for a fragment's last eight ticks (colours read from SPRITES.PAL, inferred to be the palette in use) |
| 6 | Sounds at full volume whatever the range | As the original's formula has it: a creature's sound is full to about 4 squares and never under 70% (slider 8). Lifts, doors and vents do fall away. A round's impact was at one volume | impact fixed; the rest matches. The original also pans left and right, which the port does not |
| 7 | Tracker plays with no enemies in range | The click on an empty dish is the original's. But a creature that had stopped moving kept its blip and the contact tone | fixed |
| 8 | Music after the level and in the briefing | The original stops it at the level's end | fixed |
| 9 | Acid splash grey, not green | The drops match: green for aliens, red for people, grey-white for a synthetic. The splat where a drop lands is one grey puff for all three in the port; the original has a task for each | matches DOS as traced: the three splat tables do carry a tint (green, red, white at +0xa8), but the DOS fill routine was found earlier not to use it. Tinting it would be a Modern option (Notes/tester-ideas.md) |
| 10 | Locker's explosion behind the model | The original orders an effect 0x200 nearer than it is | fixed |
| 11 | Pistol cannot hit huggers very close | As the original: the round leaves 0x60 under the eye and passes over a hugger at your feet; no aim help exists. The port hits slightly more often than DOS | matches |
| 12, 17 | Grenade flies sideways | Its model had no heading | fixed; the turn's direction to be checked on screen |
| 13 | Flamethrower sparks and bullet sounds on walls | A blocked flame only stops (0x2da98) | fixed |
| 14, 28 | Switches, crates and containers do not ride lifts | Every object task takes the floor's height each pass (0x37c2a and five more) | fixed |
| 15 | A direct explosive hit should leave no body | FUN_0002a628 marks the creature and its task frees it | fixed |
| 16 | Synthetic shakes wildly when firing | Its firing animation is three frames, one tick each, of different widths and offsets, drawn as the original's data has them | no fault found; may only show more at the port's frame rate |
| 18 | Burst colonist stays on the tracker | The wrong state was given to the tracker's test | fixed |
| 19 | No acid damage on bodies | Matches, on Raging Terror and Xenomania; none on Acid Reign in the original either. The port's default was Acid Reign | fixed (default) |
| 20 | Medikit sunk in the floor, queen level | The pickups stand where the original puts them (floor + a height by type); only type 20's height is known to differ from 64 in the port's table | matches: the original's table (0xacde8) is 64 for every type but 20, as the port's is, and the floors under the level's health pickups are the drawn ones |
| 21 | Hugger stuck in a wall, second prison level | L212's object 44, a curtain in a wall cell (68,62), holds a hugger; if its first step is blocked it stays in the wall, in both | level data; a level fix if wanted |
| 22, 23 | Pistol has no slow shots when out of everything, unless already in hand | The rule matches the original and a test of it gives the slow shots after an automatic switch | not reproduced; needs the steps |
| 24 | Chest burster stuck in a wall, "level with bricks" | No burster starts in a wall cell in any level's data | needs the level |
| 25 | Sounds play too long, like lifts | The original starts the 6.6 s lift sample when a lift sets off and never cuts it, as the port does | matches |
| 26 | Stoves should hurt (2.3.1) | L231 has no burning floor (attribute 7) in the DOS data; 2.3.2 has 92 such cells and they hurt | matches the DOS data |
| 27 | Prison cells not see-through | Level faces with holes are drawn with them. L232's barred gate is a door model, which the original's loader draws solid | matches; a Modern option if wanted |
| 29 | Never says Night Vision | The original names the entry by what is carried, and by the level | fixed |

**Also asked:** the consoles let the Auto Mapper zoom and move. Noted with the ideas (Notes/tester-ideas.md).

**L381's "eight missing lifts"** (Edward). Nothing was culled: the Level Cleanup takes nothing out of L381, and
no model is removed from it. The level has 22 shafts of the same shape, each under a see-through floor, and 16
lift records, 14 of them for these shafts. The other eight shafts ((72,17), (59,22), (77,22), (64,27),
(82,27), (59,32), (72,32), (77,37)) have their floor fixed at the height a lift stands at when up, no trigger
and no lift record, so nothing shows under their see-through floors but the shaft. It is so in the shipped
file. If platforms are wanted there, eight lift records that never move (model 0, travel 0) would draw them:
a new kind of patch, since it lengthens the lift list.

