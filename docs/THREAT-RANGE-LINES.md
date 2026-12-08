# Threat Range Lines

**Threat Range Lines** are two global settings on the Global Overlays & Gameplay page, the last character overlays in the left column, under Invincibility Stoplight:

- **Threat Lines (All)** draws them for every fighter, players and CPUs. Seeing both players' ranges is for footsies, but with every fighter's lines on screen it can get crowded.
- **Threat Lines (You)** draws them only for human players, not CPUs. Seeing only your own range shows how you want to approach.

Both are also in the Training Lab's Global Settings, at the end. They're Off by default and saved, and the Lab and the page change the same settings. With both On, All covers it.

[Two Slippi Gecko codes](../slippi-gecko-codes/threat-range-lines/README.md) draw the same lines in vanilla Melee, netplay and replays: one for your character (online, only yours), one for every character.

They draw colored lines at a fighter's feet, out in front of it and behind it, as far as its burst movement goes:

| Line | Color |
| --- | --- |
| Dash | Yellow |
| Short hop out of a dash, drifting back | Blue |
| Short hop out of a dash, drifting forward | Cyan |
| Full hop out of a dash, drifting back | Red |
| Full hop out of a dash, drifting forward | Magenta |

Each line goes from the fighter to where that movement lands, the same distance on both sides. The longest is drawn first, so each shorter line covers the middle of the longer ones and every color shows as its own band, and each line's ends have a short tick that shows over everything. Which band is outside which changes by character: Fox's dash band is inside all four jump bands but the full hop drifting back, and Captain Falcon's is inside all of them.

With Threat Lines (All), every port's fighter gets them (not Nana: the Ice Climbers get Popo's), players and CPUs; with Threat Lines (You), only the ports a human plays (`Fighter_GetSlotType` 0). Either way, in every match, on every stage. Dead fighters, fighters on the revival platform and players who aren't in don't. Zelda's and Sheik's swap when they transform.

## Where they go

- **On the ground** they're at the fighter's feet and move with it.
- **In the air** they stay at the X where it left the ground, and sit on the floor under the fighter: a platform it's above, or the main floor once it's past one or below one. With no floor under it (off the stage) they stay where they were.
- **Landing** keeps that X, on whatever the fighter landed on, through the landing lag, and puts them at its feet once it can act again. That shows how far across them a wavedash or waveland slides. A wavedash usually lands on the frame it leaves the ground, so the lines never see it in the air, only jumpsquat and then the landing. Landing lag is:
  - **Landing** (a jump's) until its frame reaches the character's normal landing lag (`normal_landing_lag`), when `ftCo_Landing_IASA` takes actions.
  - **LandingFallSpecial** (a wavedash's, a waveland's or a special fall's) the same way if it allows actions (`state_var1`). A wavedash's doesn't, so it holds them to its end, when it becomes Wait.
  - **LandingAir** (an aerial's, L-canceled or not, and Mr. Game & Watch's own three, states 350 to 352) all the way through, since it takes no actions.
- **A dash** holds them at the X it started from, and eats the front half of each line up to the fighter as it goes: what's left of the front starts at the fighter, and a line it's passed has no front half left, tick and all. The back half stays whole, since the fighter can still dash back. A dash back is a new dash, held where it turned.
- **A run** (Run and RunDirect) keeps the dash's X and goes on eating, and hides the back half, since a run can't dash back or turn around quickly. RunBrake and TurnRun keep it that way, and a run the other way after TurnRun starts over where it turned. A run past every line's front draws nothing until the fighter stops.
- **Jumpsquat out of a dash or run** keeps holding it, and a jump out of it keeps the dash's X: the jumps' distances are measured from where the dash started. In the air nothing more is eaten.
- **Anything else on the ground** (Wait, a turn, a crouch, a shield, a dash attack, or a landing that can act) puts whole lines at its feet again.

A fighter starting in the air (off the revival platform, after a savestate load, or with the setting just turned on) gets them where it is once there's a floor under it, and one starting in landing lag or a dash, at its feet. A savestate load places them again from where the fighter is. The ledge counts as the air: the lines stay where the fighter last stood.

## The distances

Every distance starts from standing still. They're [scripts/threat_ranges.py](../scripts/threat_ranges.py)'s, which walks the game's own movement code frame by frame in single precision, with each character's attributes and animations from the ISO.

- **The dash** is how far the initial dash goes before it would become a run, holding forward: the longest a dash dance's leg can be. A dash's first frame doesn't move (the initial speed comes in after that frame's movement), and holding forward it becomes Run on the frame the Dash script sets command variable 0, so it moves for one frame less than that.
- **The jumps** come out of a dash, as early as gives the most momentum. Jumping on a later dash frame leaves the ground faster, until the speed stops growing: either it reaches the character's jump speed limit (`jump_h_max_velocity`), or the dash has reached its top speed. Each jump uses the **earliest dash frame that leaves the ground at the fastest speed any dash frame gives**. That's the dash's **second frame** for everyone but Captain Falcon (fourth) and Ganondorf (third). The second frame is the earliest there is: on the first frame, Wait's inputs are read with the jump checked before the dash, so pressing both is a standing jump, not one out of a dash. Jumpsquat then slides with ground friction (doubled above walking speed), and the jump leaves the ground at that speed times the ground-to-air multiplier plus the stick's push, held to the limit.
- **The drift** starts on the second frame in the air, the first frame the stick moves anything (the first airborne frame skips its physics). The stick is held forward through jumpsquat and the takeoff, then forward or back. No fast fall and no Peach float.
- **Landing** is the frame the bottom of the fighter's collision box (ECB) reaches the floor. For the first 9 frames in the air the box's bottom is held at the feet. After that it's the lowest of the six ECB bones in that frame's pose, which in a jump is above the feet, so a hop lands a frame or two later than its feet alone would.
- **Behind** is the mirror of in front: a dash or jump the other way covers the same ground. A jump drifting back can land behind where it started (Peach, Jigglypuff, Zelda, and many full hops). Its line is that distance's size, which is where the mirrored jump, out of a dash backward and drifting forward, lands in front.

Everything is in Melee units, measured to the landing point. Negative numbers land behind where the fighter stood:

| Character | Dash | Jump on dash frame | SH back | SH forward | FH back | FH forward |
| --- | --- | --- | --- | --- | --- | --- |
| Mario | 13.5 (10 frames) | 2 | 30.5 | 45.9 | 22.3 | 63.5 |
| Fox | 21.8 (11 frames) | 2 | 23.7 | 37.6 | 16.2 | 53.4 |
| Captain Falcon | 32.1 (15 frames) | 4 | 49.5 | 74.3 | 43.6 | 96.4 |
| Donkey Kong | 22.4 (15 frames) | 2 | 37.5 | 48.1 | 33.8 | 71.1 |
| Kirby | 15.4 (12 frames) | 2 | 13.5 | 43.6 | 3.4 | 53.7 |
| Bowser | 16.2 (13 frames) | 2 | 13.7 | 29.1 | -0.5 | 45.1 |
| Link | 14.3 (12 frames) | 2 | 13.0 | 42.1 | -4.5 | 59.2 |
| Sheik | 10.8 (7 frames) | 2 | 14.4 | 40.1 | 4.0 | 49.7 |
| Ness | 16.8 (13 frames) | 2 | 13.8 | 39.0 | -8.3 | 61.3 |
| Peach | 18.2 (15 frames) | 2 | -9.6 | 50.8 | -28.3 | 69.5 |
| Ice Climbers (Popo) | 16.8 (13 frames) | 2 | 25.3 | 35.0 | 10.4 | 53.9 |
| Pikachu | 21.6 (13 frames) | 2 | 37.6 | 61.4 | 32.4 | 80.5 |
| Samus | 11.3 (8 frames) | 2 | 27.6 | 63.3 | 16.6 | 75.8 |
| Yoshi | 19.0 (13 frames) | 2 | 27.4 | 58.0 | 14.1 | 77.2 |
| Jigglypuff | 12.5 (12 frames) | 2 | -27.7 | 50.2 | -52.0 | 74.5 |
| Mewtwo | 23.8 (18 frames) | 2 | 24.7 | 50.4 | 0.3 | 80.4 |
| Luigi | 12.1 (10 frames) | 2 | 0.4 | 35.6 | -22.1 | 57.3 |
| Marth | 24.6 (15 frames) | 2 | 15.2 | 48.5 | -3.4 | 68.0 |
| Zelda | 15.4 (15 frames) | 2 | -8.3 | 48.4 | -22.6 | 63.6 |
| Young Link | 17.8 (12 frames) | 2 | 14.2 | 41.5 | -5.0 | 61.7 |
| Dr. Mario | 13.5 (10 frames) | 2 | 31.1 | 45.9 | 23.7 | 64.1 |
| Falco | 15.8 (11 frames) | 2 | 28.6 | 44.9 | 10.2 | 69.5 |
| Pichu | 20.6 (13 frames) | 2 | 36.0 | 58.4 | 30.2 | 78.6 |
| Mr. Game & Watch | 10.5 (8 frames) | 2 | 28.1 | 43.9 | 16.6 | 64.9 |
| Ganondorf | 18.9 (15 frames) | 3 | 18.3 | 41.1 | 10.6 | 48.1 |
| Roy | 22.3 (15 frames) | 2 | 19.8 | 39.4 | 6.6 | 58.2 |

The table in [src/threat_lines.h](../src/threat_lines.h) (`ThreatRanges`, by internal kind) is the script's output. Rerun `python -I scripts/threat_ranges.py` (the C table) and `--markdown` (this table) after changing the model.

What isn't modeled: the slide after landing (about 4 more units for Fox), an aerial's pose moving the ECB and the landing by a frame (about 1 unit), Peach's float, and any jump from a run or with other momentum. A dash backward from standing takes a turn frame first, which changes when, not how far.

## Drawing

`StageOverlay_GX` (the stage camera's GX link 5 callback, render pass 2) draws them after Blast Zone Overlay and Randall Overlay, from [src/threat_lines.h](../src/threat_lines.h):

- **One `GX_LINES` batch per fighter**, 3 pixels wide, with no depth test: the five lines from the longest, then each line's ticks (3 units up from its ends) in the same order. Whole lines go from x − d to x + d. A held dash's are two halves, left first: the back one, x − dir·d to x, unless a run hid it, and what's left of the front one, x + dir·eaten to x + dir·d. Each half that shows has its tick, so a batch has up to 40 vertices (`THREAT_VERTICES`), and none at all skips it. The colors are the OSD palette's Yellow, Blue, Cyan, Red and Magenta, premultiplied at alpha 230.
- **`ThreatLines_Emit`** sends a placed fighter's vertices and returns how many (with no callback, it only counts them for `GXBegin`), and `ThreatLines_Draw(all)` asks `Fighter_GetSlotType` for each port with a fighter only without All, forgetting the lines of a port it doesn't draw. The [Gecko codes](../slippi-gecko-codes/threat-range-lines/README.md) include the same header, so the table, the placement and the vertices are the same code.
- **`ThreatLines_Track`** places each port's lines every frame (`threat_anchors`, by port, with `Fighter_GetSubcharGObj(ply, 0)`), from the fighter's state: `ThreatLines_LandingLag` for the landings, and the anchor's `dir` (the way the held dash went), `eaten` (how far past the anchor it's gone, never less), `back` and `dashing` (still on the ground in that dash, so a later dash the same way, after a jump, starts over). In the air it casts a ray from 1 unit above the fighter's feet straight down to the bottom blast zone with `GrColl_RaycastGround` (0x8004F008, the decomp's `mpCheckFloor`), which keeps the floor crossed nearest the ray's start, platforms and moving floors included. It only reads the fighter as it is, so drawing twice in a frame, or while paused, changes nothing.
- **Starting over:** another fighter in the slot (`GOBJ` changed), a different savestate restore serial (`event_vars->get_restore_serial`), a dead or reviving fighter, both settings Off, a port that isn't drawn (a CPU with only You On) and a scene change all forget where the lines were.

## Saved setting

Threat Lines (All) is `TM_FLAG_THREAT_LINES` (field 11, index 18), logical row 41 (`TM_GLOBAL_THREAT_LINES_ROW`), and Threat Lines (You) `TM_FLAG_THREAT_LINES_YOU` (index 19), logical row 42 (`TM_GLOBAL_THREAT_LINES_YOU_ROW`). They're bits 0 and 1 of the **global flags word**, score slot 19 (`0x1ABC`), which `TYEX` version 28 claims the way version 27 claimed the event name colors: every migration to 28 and every new record zeroes it, and only a version 28 record owns it, so older records read Off. (You) took bit 1 with no version bump, since every record that owns the word has it zeroed. The other 30 bits are free. See the [save map](../notes/SAVE-DATA-MEMORY-MAP.md#global-flags-word-0x1abc0x1abf).

## Tests

`tests/test_threat_lines.py` builds `tests/threat_lines_probe.c`, which includes the production `src/stage_overlay_game.c`, and runs it in Unicorn with the fighters, floors, settings and restore serial as fixtures, recording the GX FIFO:

- the lines at a grounded fighter's feet, longest first with their ticks, for all 27 kinds, in the palette's colors, 3 pixels wide with no depth test, and a negative distance drawn by its size;
- a wavedash and a waveland sliding across the lines until Wait; Landing until its normal landing lag when it allows actions, LandingFallSpecial to its end when it doesn't, LandingAir whatever its frame, Mr. Game & Watch's own landings (and not another character's states 350 to 352), and starting in landing lag;
- a dash right and left eating its front halves, the dash line's front gone past its end, a dash back and a dash out of a turn starting over, a run hiding the back halves and eating on through RunDirect and RunBrake to no batch at all, TurnRun and the run back starting over, starting in a run, a jump out of a dash keeping its start (eaten no further in the air) and a dash out of its landing starting over, a wavedash out of a run, other ground states and a standing jumpsquat at the feet, and a savestate load mid-dash;
- in the air, the takeoff X kept and the floor under the fighter followed over Battlefield-like floors (each platform, the main floor under and past them, nothing off the stage), with the ray straight down from 1 unit above its feet to the live bottom blast zone, and landing on a platform;
- starting in the air with and without a floor, dead, asleep and reviving fighters, a savestate load, another fighter in the slot, kinds outside the table, several ports and never Nana, render passes other than 2, drawing twice, turning the setting off and on in the air, and a scene change;
- All drawing CPUs without asking who's human, You drawing only human players (asking only about ports with a fighter), both On drawing everyone, and switching from All to You keeping a human's lines where they were and dropping a CPU's.

`tests/test_threat_range_lines_gecko.py` runs both Gecko codes, and checks each draws the same vertices as this overlay through the same moves (see [their README](../slippi-gecko-codes/threat-range-lines/README.md#tests)).

With `melee.iso` it checks the header's table, and this page's, against the script, each jump's dash frame (the earliest with the fastest takeoff, Captain Falcon's 4, Ganondorf's 3 and everyone else's 2), and Fox's dash (21.76 in 11 frames) and takeoff by hand. `tests/test_settings_extension.py` and `tests/test_score_storage.py` cover the save, and `tests/test_settings.py` the editor rows.

## Checking in Dolphin

- That Fox's lines match a real dash (the yellow end) and a short hop out of a dash's second frame drifting forward (the cyan end), and the same for a character whose jumps come later (Captain Falcon, dash frame 4).
- That the lines stay put through a jump, move up onto a platform you're above and back down past it, and come with you once you can act after landing.
- That a wavedash and a waveland slide across the lines, which come to your feet when you're actionable, and an aerial's landing lag too.
- That a dash holds them and eats the front half up to you, a dash dance starts them over each way, a run drops the back half, and the lines come back at your feet when you stop. That a short hop out of a dash's second frame lands at the cyan end measured from where the dash started.
- Peach's or Jigglypuff's drift back lines (those land behind).
- The Ice Climbers (only Popo's), Zelda turning into Sheik, a KO and the revival platform, and a Training Lab savestate.
- That turning each on in the Lab and on the Global Overlays & Gameplay page changes the same setting, and that they're saved.
- Threat Lines (You) in the Training Lab: your lines and not the CPU's; and both On.
- Both Gecko codes in a Slippi match: You online only for you, All for both players.
