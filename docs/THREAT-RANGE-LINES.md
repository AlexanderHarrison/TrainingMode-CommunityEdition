# Threat Range Lines

**Threat Range Lines** are two global settings on the Global Overlays & Gameplay page, the last character overlays in the left column, under Invincibility Stoplight:

- **Threat Lines (Opponents)** draws them for every fighter that isn't a human player's: the CPUs you're practicing against. Seeing their ranges is for footsies.
- **Threat Lines (You)** draws them only for human players' fighters. Seeing only your own range shows how you want to approach.

With both On, every fighter gets them. Lines for more than one fighter are hard to tell apart where they cross, which is why the settings split yours from everyone else's. Both are also in the Training Lab's Global Settings, at the end. They're Off by default and saved, and the Lab and the page change the same settings.

[Three Slippi Gecko codes](../slippi-gecko-codes/threat-range-lines/README.md) draw the same lines in vanilla Melee, netplay and replays: one for your character (online, only yours), one for your opponents' (everyone else's) and one for every character.

They draw colored lines on the floors around a fighter, as far as its burst movement reaches on each:

| Line | Color | Where |
| --- | --- | --- |
| Dash | Yellow | The floor it's standing on |
| Short hop out of a dash | Cyan | Every floor it can land on |
| Full hop out of a dash | Magenta | Every floor it can land on |
| Drop through the platform it's standing on | Green | The floors below that platform |

Each hop's line is a range, from its shortest landing (fast falling on the first frame it can, holding back) to its farthest (no fast fall, holding forward), so it shows where that hop can come down. It has a short tick down where it starts and a taller tick up where it ends, so where the ranges overlap you can still see where each one starts and stops. The dash and the drop start at the fighter and have only the end tick. Each line is mirrored behind the fighter, since a burst the other way covers the same ground. On each floor the farthest-reaching line is drawn first, so the shorter ones sit on top, and the ticks are drawn over every line.

Every port's main fighter can get them (not Nana: the Ice Climbers get Popo's), in every match, on every stage. Dead fighters, fighters on the revival platform and players who aren't in don't. Zelda's and Sheik's swap when they transform.

## Which floors

Every enabled floor line of the stage counts, read live from the game's collision each frame, so moving platforms and Pokémon Stadium's transformations are followed. A floor is one or more connected floor lines (each line's previous and next line); a wall between two floor lines splits them.

- **The floor the fighter stands on** gets the dash and the hops landing back on it.
- **Every other floor** gets the hops that can land on it: one as high as the fighter's floor shows the same ranges, one above shows them only if the hop gets that high, and one below shows how far the hop drifts on the longer fall.
- **The floors below a platform the fighter stands on** get the drop: crouching through it and drifting forward with no fast fall, out to where it lands.

A hop can't pass down through a platform in Melee (only a drop from crouching or shielding skips the platform it's on), so a floor doesn't show a line where a higher floor in between would catch the fighter first: one that's above the lower floor and below the hop's peak. That's why the main floor under a platform shows its hop lines only past the platform's edges, and a full hop that gets above the top platform skips the main floor under that too. The drop isn't caught by the platform it leaves, only by floors below it. The ranges are where the fighter can land on that floor's height. They don't follow a sloped floor's height along the way, which is a small difference on the legal stages.

## Where they go

- **On the ground** they're where the fighter stands, and move with it.
- **In the air nothing moves**: they stay where the fighter left the ground until it lands.
- **Landing** keeps them where they were through the landing lag, and puts them where the fighter stands once it can act again. That shows how far across them a wavedash or waveland slides. A wavedash usually lands on the frame it leaves the ground, so the lines never see it in the air, only jumpsquat and then the landing. Landing lag is:
  - **Landing** (a jump's) until its frame reaches the character's normal landing lag (`normal_landing_lag`), when `ftCo_Landing_IASA` takes actions.
  - **LandingFallSpecial** (a wavedash's, a waveland's or a special fall's) the same way if it allows actions (`state_var1`). A wavedash's doesn't, so it holds them to its end, when it becomes Wait.
  - **LandingAir** (an aerial's, L-canceled or not, and Mr. Game & Watch's own three, states 350 to 352) all the way through, since it takes no actions.
- **A dash** holds them where it started, and eats the front half of each line up to the fighter as it goes: what's left of the front starts at the fighter, with no start tick, and a line it's passed has no front half left, tick and all. The back half stays whole, since the fighter can still dash back. A dash back is a new dash, held where it turned.
- **A run** (Run and RunDirect) keeps the dash's start and goes on eating, and hides the back half, since a run can't dash back or turn around quickly. RunBrake and TurnRun keep it that way, and a run the other way after TurnRun starts over where it turned. A run past every line's front draws nothing until the fighter stops.
- **Jumpsquat out of a dash or run** keeps holding it, and a jump out of it keeps the dash's start: the jumps are measured from where the dash started.
- **Knockback and teching** (hitstun, tumble, the screw attack's spin, and every tech) hide them, and they stay hidden through the air after it until the fighter is on the ground again.
- **Anything else on the ground** (Wait, a turn, a crouch, a shield, a dash attack, or a landing that can act) puts whole lines where it stands again.

A fighter starting in the air (off the revival platform, after a savestate load, or with the setting just turned on) gets them once it's on the ground, and one starting in landing lag or a dash, where it stands. A savestate load places them again from where the fighter is. The ledge counts as the air: the lines stay where the fighter last stood.

## The distances

Every distance starts from standing still. The dash and the takeoff are [scripts/threat_ranges.py](../scripts/threat_ranges.py)'s, which walks the game's own movement code frame by frame in single precision, with each character's attributes and animations from the ISO. The flights are flown at run time by the same code the script's `fly()` mirrors, with the fighter's own attributes and a small per-character table for the rest.

- **The dash** is how far the initial dash goes before it would become a run, holding forward: the longest a dash dance's leg can be. A dash's first frame doesn't move (the initial speed comes in after that frame's movement), and holding forward it becomes Run on the frame the Dash script sets command variable 0, so it moves for one frame less than that.
- **The hops** come out of a dash, as early as gives the most momentum. Jumping on a later dash frame leaves the ground faster, until the speed stops growing: either it reaches the character's jump speed limit (`jump_h_max_velocity`), or the dash has reached its top speed. Each hop uses the **earliest dash frame that leaves the ground at the fastest speed any dash frame gives**. That's the dash's **second frame** for everyone but Captain Falcon (fourth) and Ganondorf (third). The second frame is the earliest there is: on the first frame, Wait's inputs are read with the jump checked before the dash, so pressing both is a standing jump, not one out of a dash. Jumpsquat then slides with ground friction (doubled above walking speed), and the hop leaves the ground at that speed times the ground-to-air multiplier plus the stick's push, held to the limit.
- **The flight** skips its first airborne frame's physics, as the game does. Each frame after, the stick is held forward (the farthest) or back (the shortest), with the game's drift. The farthest never fast falls. The shortest fast falls on the first frame it can, the frame after it starts falling. When JumpF ends and Fall starts, the speed is held to the character's air speed limit. No Peach float.
- **The drop** is Pass, from crouching on a platform: it starts falling at PlCo's drop speed (0.5 units a frame), with physics from its first frame, drifting forward with no fast fall.
- **Landing** is the frame the bottom of the fighter's collision box (ECB) comes down onto the floor's height. For the first 9 frames in the air the box's bottom is held at the feet. After that the flights use the bottom's average height above the feet over JumpF (from its 10th airborne frame to its end), and over Fall once it starts, from the table, instead of posing the box every frame. On the floor the fighter left, that lands within one frame of the full per-frame model (1.5 units at most, and exactly for most characters), which the tests check for every character.
- **Behind** is the mirror of in front. A hop drifting back can land behind where it started (Peach, Jigglypuff, Zelda, Luigi and many full hops): its range starts at the fighter.

Everything is in Melee units, measured from where the fighter stood to the landing point. The hops are their ranges (shortest–farthest), on the floor the fighter left and on a floor 27.2 above and below (Battlefield's side platforms). A — is a floor the line can't reach. The drop is from a platform to a floor 27.2 below:

| Character | Dash | Jump on dash frame | SH | FH | SH up 27.2 | FH up 27.2 | Drop down 27.2 | SH down 27.2 | FH down 27.2 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Mario | 13.5 (10 frames) | 2 | 27.9–45.9 | 29.4–63.5 | — | 30.0–48.7 | 0.0–12.0 | 30.5–60.1 | 23.1–77.3 |
| Fox | 21.8 (11 frames) | 2 | 22.4–37.6 | 22.2–53.4 | — | 23.6–42.5 | 0.0–8.5 | 23.5–49.3 | 16.2–61.4 |
| Captain Falcon | 32.1 (15 frames) | 4 | 44.4–74.3 | 49.8–96.4 | — | 49.0–84.1 | 0.0–10.3 | 48.6–87.5 | 47.2–106.5 |
| Donkey Kong | 22.4 (15 frames) | 2 | 31.8–48.1 | 38.6–71.1 | — | 37.5–58.1 | 0.0–7.6 | 36.8–61.1 | 36.4–82.1 |
| Kirby | 15.4 (12 frames) | 2 | 19.8–43.6 | 13.5–53.7 | — | — | 0.0–12.5 | 12.0–56.8 | 2.6–67.0 |
| Bowser | 16.2 (13 frames) | 2 | 15.1–29.1 | 7.5–45.1 | — | 14.0–33.9 | 0.0–10.0 | 11.8–40.3 | 0.0–57.1 |
| Link | 14.3 (12 frames) | 2 | 17.7–41.0 | 10.5–59.2 | — | 16.4–45.2 | 0.0–13.2 | 15.0–54.2 | 1.5–72.2 |
| Sheik | 10.8 (7 frames) | 2 | 20.7–40.9 | 14.4–49.7 | — | 20.0–40.1 | 0.0–11.1 | 16.0–50.5 | 8.0–60.1 |
| Ness | 16.8 (13 frames) | 2 | 18.5–39.0 | 3.8–61.3 | — | 14.5–46.5 | 0.0–12.8 | 12.1–53.0 | 0.0–75.3 |
| Peach | 18.2 (15 frames) | 2 | 3.6–49.7 | 0.0–69.5 | — | 2.5–47.5 | 0.0–18.3 | 0.0–70.6 | 0.0–90.4 |
| Ice Climbers (Popo) | 16.8 (13 frames) | 2 | 23.7–35.0 | 18.8–54.6 | — | 25.0–42.0 | 0.0–11.2 | 24.6–46.9 | 9.0–66.5 |
| Pikachu | 21.6 (13 frames) | 2 | 33.7–59.9 | 37.5–80.5 | — | 35.8–64.3 | 0.0–10.2 | 37.5–78.0 | 34.3–93.3 |
| Samus | 11.3 (8 frames) | 2 | 31.4–63.3 | 30.0–75.8 | — | 31.4–58.8 | 0.0–11.4 | 29.7–80.2 | 24.0–93.6 |
| Yoshi | 19.0 (13 frames) | 2 | 29.1–58.0 | 27.4–77.2 | — | 29.4–59.2 | 0.0–11.1 | 28.7–74.8 | 21.4–95.2 |
| Jigglypuff | 12.5 (12 frames) | 2 | 0.0–50.2 | 0.0–74.5 | — | — | 0.0–31.2 | 0.0–79.9 | 0.0–102.9 |
| Mewtwo | 23.8 (18 frames) | 2 | 25.8–50.4 | 19.3–80.4 | — | 25.6–57.6 | 0.0–13.8 | 24.3–72.0 | 6.3–103.2 |
| Luigi | 12.1 (10 frames) | 2 | 8.9–35.6 | 0.0–57.3 | — | 0.0–45.8 | 0.0–11.6 | 0.0–47.1 | 0.0–68.9 |
| Marth | 24.6 (15 frames) | 2 | 20.3–48.5 | 9.2–68.0 | — | 17.7–55.4 | 0.0–12.1 | 16.5–60.8 | 0.0–78.8 |
| Zelda | 15.4 (15 frames) | 2 | 4.6–47.5 | 0.0–63.6 | — | 4.6–42.7 | 0.0–15.8 | 0.0–66.5 | 0.0–81.7 |
| Young Link | 17.8 (12 frames) | 2 | 18.0–41.5 | 5.0–61.7 | — | 15.5–47.7 | 0.0–13.2 | 11.9–53.7 | 0.0–74.7 |
| Dr. Mario | 13.5 (10 frames) | 2 | 28.2–45.9 | 30.2–64.1 | — | 30.4–48.7 | 0.0–11.9 | 31.1–60.5 | 24.5–78.5 |
| Falco | 15.8 (11 frames) | 2 | 27.1–44.9 | 19.3–69.5 | — | 25.7–62.9 | 0.0–9.6 | 28.6–54.8 | 12.7–77.0 |
| Pichu | 20.6 (13 frames) | 2 | 32.6–58.4 | 35.8–78.6 | — | 34.6–61.3 | 0.0–10.2 | 36.1–76.1 | 31.0–91.3 |
| Mr. Game & Watch | 10.5 (8 frames) | 2 | 26.3–43.9 | 26.3–64.9 | — | 27.9–44.9 | 0.0–11.5 | 27.9–60.9 | 17.6–80.9 |
| Ganondorf | 18.9 (15 frames) | 3 | 22.0–41.1 | 19.0–48.9 | — | 22.1–37.2 | 0.0–10.1 | 16.8–51.2 | 11.4–59.0 |
| Roy | 22.3 (15 frames) | 2 | 20.1–39.4 | 17.3–58.2 | — | 20.4–44.6 | 0.0–10.3 | 19.8–51.7 | 9.3–68.1 |

The table in [src/threat_lines.h](../src/threat_lines.h) (`ThreatChars`, by internal kind) is the script's output: each character's dash, the takeoff's position and speed, the ECB bottoms and JumpF's length. Rerun `python -I scripts/threat_ranges.py` (the C table) and `--markdown` (this table) after changing the model.

What isn't modeled: the slide after landing (about 4 more units for Fox), an aerial's pose moving the ECB and the landing by a frame (about 1 unit), Peach's float, a hop that passes under a platform and comes down past its edge, and any jump from a run or with other momentum. A dash backward from standing takes a turn frame first, which changes when, not how far.

## Drawing

`StageOverlay_GX` (the stage camera's GX link 5 callback, render pass 2) draws them after Blast Zone Overlay and Randall Overlay, from [src/threat_lines.h](../src/threat_lines.h):

- **`ThreatLines_Track`** places each port's lines every frame (`threat_anchors`, by port, with `Fighter_GetSubcharGObj(ply, 0)`), from the fighter's state: where it stands and the floor line it's on (`coll_data.ground_index`), `ThreatLines_LandingLag` for the landings, `ThreatLines_Stunned` for knockback and teching, and the anchor's `dir` (the way the held dash went), `eaten` (how far past the anchor it's gone, never less), `back` and `dashing` (still on the ground in that dash, so a later dash the same way, after a jump, starts over). It only reads the fighter as it is, so drawing twice in a frame, or while paused, changes nothing.
- **`ThreatLines_Plan`** reads the stage's floor lines (`stc_colldata`, `stc_collline` and `stc_collvert`, skipping walls, disabled lines and those `GrColl_CheckIfLineEnabled` turns off, up to 32 a fighter), finds each one's floor (`ThreatLines_Chain`) and height, and flies the five flights (each hop's farthest and shortest, and the drop) to every height at once (`ThreatLines_Fly`), which gives each floor's ranges and each hop's peak.
- **One `GX_LINES` batch per fighter**, 3 pixels wide, with no depth test (`ThreatLines_Emit`): floor by floor, the lines from the farthest-reaching, each side left then right, cut to the floor's ends and around the floors that catch them first (`ThreatLines_Stretch`, `ThreatLines_Catches`), then all their ticks the same way: 3 units up at an end that wasn't cut, and 1.5 down at a hop's start. With no callback it only counts the vertices, for `GXBegin`, and a fighter with none gets no batch. The colors are the OSD palette's Yellow, Cyan, Magenta and Green, premultiplied at alpha 230.
- **`ThreatLines_Draw(you, opponents)`** asks `Fighter_GetSlotType` about each port with a fighter unless both are On, and forgets the lines of a port it doesn't draw. The [Gecko codes](../slippi-gecko-codes/threat-range-lines/README.md) include the same header, so the table, the flights, the placement and the vertices are the same code.
- **Starting over:** another fighter in the slot (`GOBJ` changed), a different savestate restore serial (`event_vars->get_restore_serial`), a dead or reviving fighter, knockback or a tech, both settings Off, a port that isn't drawn and a scene change all forget where the lines were.

## Saved setting

Threat Lines (Opponents) is `TM_FLAG_THREAT_LINES` (field 11, index 18), logical row 41 (`TM_GLOBAL_THREAT_LINES_ROW`), and Threat Lines (You) `TM_FLAG_THREAT_LINES_YOU` (index 19), logical row 42 (`TM_GLOBAL_THREAT_LINES_YOU_ROW`). Opponents was Threat Lines (All) until it was split from You, with the same bit. They're bits 0 and 1 of the **global flags word**, score slot 19 (`0x1ABC`), which `TYEX` version 28 claims the way version 27 claimed the event name colors: every migration to 28 and every new record zeroes it, and only a version 28 record owns it, so older records read Off. (You) took bit 1 with no version bump, since every record that owns the word has it zeroed. The other 30 bits are free. See the [save map](../notes/SAVE-DATA-MEMORY-MAP.md#global-flags-word-0x1abc0x1abf).

## Tests

`tests/test_threat_lines.py` builds `tests/threat_lines_probe.c`, which includes the production `src/stage_overlay_game.c`, and runs it in Unicorn with the fighters (their attributes from `melee.iso`), the stage's collision, PlCo's drop speed, the settings and the restore serial as fixtures, recording the GX FIFO. Its `Mirror` replays the header's plan and lines in Python with the script's `fly()`, and every draw is checked against it vertex by vertex:

- the header's table against the script, this page's table against the script, every character's flights against the script's bit for bit, the flights' ECB shortcut within 1.5 units of the full model, and every character's plan and lines on the floor, a side platform and the top platform;
- the dash and each hop's range with its ticks on a flat floor, the longest first, a line over a join between floor lines, hops up onto the platforms they reach, a platform's drop and hops down only past the platforms, the drop only from a platform and not caught by the one it leaves, connected lines sharing a floor, walls, disabled, switched-off and zero-length lines skipped, a slope, the 32-line limit, a stood line the stage no longer has, and the drop speed read from PlCo;
- nothing moving in the air, starting in the air, knockback and teching hiding them until the ground, dead, asleep and reviving fighters, a savestate load, another fighter in the slot, kinds outside the table, several ports and never Nana, render passes other than 2, drawing twice, turning the settings off and on, and a scene change;
- Opponents drawing every fighter but human players', You only human players', both On everyone without asking who's human, and switching between them;
- a wavedash and a waveland sliding across the lines until they can act, each landing's lag, Mr. Game & Watch's own landings, starting in landing lag, a dash right and left eating its front halves, a dash back and a dash out of a turn starting over, a run hiding the back halves and eating on to no batch at all, a run turned around, starting in a run, and a jump out of a dash keeping its start.

`tests/test_threat_range_lines_gecko.py` runs the three Gecko codes, and checks each draws the same vertices as this overlay through the same moves (see [their README](../slippi-gecko-codes/threat-range-lines/README.md#tests)). `tests/test_settings_extension.py` and `tests/test_score_storage.py` cover the save, and `tests/test_settings.py` the editor rows.

## Checking in Dolphin

- On Battlefield: that Fox's dash ends at the yellow end, a short hop out of a dash's second frame lands inside the cyan range (at its far end drifting forward, at its start fast falling and holding back), and a full hop onto a side platform lands inside the magenta range there.
- That standing on a side platform shows the green drop on the main floor below, and the hop lines on the main floor only past the platforms' edges, and the lines no longer flicker moving above and below the platforms.
- On a stage with moving platforms (Yoshi's Story's cloud, Pokémon Stadium's transformations): the lines follow the floors.
- That the lines stay put through a jump and come with you once you can act after landing, that a wavedash and a waveland slide across them, and an aerial's landing lag too.
- That getting hit or teching hides them until you're on the ground again.
- That a dash holds them and eats the front half up to you, a dash dance starts them over each way, a run drops the back half, and the lines come back where you stand when you stop.
- Peach's or Jigglypuff's ranges that start at the fighter (those can land behind).
- The Ice Climbers (only Popo's), Zelda turning into Sheik, a KO and the revival platform, and a Training Lab savestate.
- That turning each on in the Lab and on the Global Overlays & Gameplay page changes the same setting, and that they're saved.
- Threat Lines (You) and (Opponents) in the Training Lab: yours alone, the CPU's alone, and both.
- The Gecko codes in a Slippi match: You online only for you, Opponents only for the other player, All for both.
