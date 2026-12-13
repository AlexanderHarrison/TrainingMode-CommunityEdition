# Double Jump Height (Slippi Gecko code)

A standalone version of the **Double Jump Height** line from Tyro Edition's Grabs-ercise (its Jump Lines submenu) and Target Practice, for vanilla NTSC 1.02 Melee, including Slippi netplay. One code covers the whole cast: whoever you play, on any stage.

While you're in the air and can still jump, a **densely dotted red line** runs from blast zone to blast zone at the height your next jump in the air would peak at from where you are now. It follows you as you move. Once you jump, it stays at that jump's peak in **dark red** until you land, grab the ledge or die, so you can see whether the jump got you where you wanted. Kirby and Jigglypuff, with five jumps, keep the last jump they used held in dark red, with their next jump's line live in red beside it, sparser each jump.

It only draws: it reads the fighters and the blast zones, and never changes game state, so it can't cause a desync. Your opponent doesn't need it.

This isn't the [Sweetspot Side-B Double-Jump Height Indicator](../dj-height-indicator/README.md), which marks where Fox and Falco should double jump from under each ledge to side-B onto it. For the submenu's other lines, how high a short hop and a full hop take you, see the [Whole Cast Hop Peak Lines](../whole-cast-hop-peak-lines/README.md).

## Reading the line

- **The height** is the top of your character (its highest hurtbox) at the jump's peak, measured from the ISO. For **Fox** and **Falco** it's where a laser shot at the peak flies instead, and for **Samus** a super missile, as in the events.
- **Held and live:** the dark red line is the jump you just used, where it peaks; the red one is the jump you'd do next, from where you are now. Both stand out from the [Hop Peak Lines](../whole-cast-hop-peak-lines/README.md)' light red highest double jump lines.
- **Kirby** and **Jigglypuff** jump five times in the air, each lower than the last. After each jump but the last, that jump's line holds in dark red, and the red line goes on following you at the next jump's height. Only the last jump used holds: the next one you use takes its place. Each line is in its jump's dots: densely dotted for the first, then pairs, threes, fours and fives, sparser each time, the same dots as that jump's line in the [Whole Cast Hop Peak Lines](../whole-cast-hop-peak-lines/README.md). After the fifth only the held line is left, since there's no jump to come.
- **It isn't there** while you can't jump: on the ground, with no jump left, helpless, air dodging, on the ledge, dead, during an up-B (except Yoshi's and Jigglypuff's, which keep the jump) or during a side-B that ends helpless (Fox, Falco, Captain Falcon, Ganondorf, the Ice Climbers, Yoshi and Zelda). Other side-Bs, neutral-Bs and down-Bs leave it.
- **Whose:** only human players get them, not CPUs. In a Slippi online match only you do. On one console with two humans (or watching a replay), each gets their own lines, in the same reds.

| Character | Over the feet | | Character | Over the feet |
| --- | --- | --- | --- | --- |
| Mario | 38.92 | | Pikachu | 41.37 |
| Fox (laser) | 49.75 | | Samus (super missile) | 36.04 |
| Captain Falcon | 42.41 | | Yoshi | 73.26 |
| Donkey Kong | 48.74 | | Jigglypuff | 35.23, 33.09, 29.65, 26.62, 23.79 |
| Kirby | 36.53, 36.00, 29.32, 25.38, 20.81 | | Mewtwo | 75.08 |
| Bowser | 49.56 | | Luigi | 47.20 |
| Link | 37.75 | | Marth | 41.67 |
| Sheik | 50.82 | | Zelda | 34.01 |
| Ness | 58.30 | | Young Link | 36.38 |
| Peach | 45.04 | | Dr. Mario | 38.92 |
| Ice Climbers | 43.13 | | Falco (laser) | 51.10 |
| Pichu | 43.26 | | Mr. Game & Watch | 37.01 |
| Ganondorf | 37.39 | | Roy | 34.69 |

## Install

1. Open Slippi Launcher → Settings → Netplay → Manage Gecko Codes → Add.
2. Paste all of [double-jump-height.txt](double-jump-height.txt) into the box, its `$` title line included, and click Add. The launcher names the code from the `$` line, and says "Invalid Gecko code" without it. The `*` lines become its description, and it's added switched on.
3. Keep Slippi's standard required codes enabled and restart the game.
4. When the code changes, the version after its name goes up, like **v2**, so the same name and version is the same code. To update, add the new one and remove the old one: they hook the same place, so only one of them would run.

It hooks `80171AD8`, outside StartMelee, so it runs alongside every other code in this folder's parent and Slippi's own.

## How it works

- **Hook:** every free instruction in StartMelee is taken by the other codes here and Slippi's (see the [Hop Peak Lines](../hop-peak-lines/README.md#how-it-works)), so this one hooks `zz_0171ad4`, a small function that only StartMelee calls (`8016E8E4`, once per match, after the stage, fighters and HUD are set up). It replaces its second instruction, `lis r3,0x8047`, which is unconditional and not a branch, with no float register live across it. Slippi's codes don't touch the function. The hook keeps every register the native code might still need, `r0` (the function's return address), the link register and CR included, then runs the instruction it replaced.
- **Per match:** it creates one GObj, gives it 168 bytes of `HSD_MemAlloc`'d userdata (each port's tracking, freed with the match), a proc at priority 15 and a GX link 5 draw callback.
- **Tracking:** the proc runs each frame after the fighters move, as Grabs-ercise's own tracking does, and not while paused. For each port's active fighter (`Player_GetEntity`, which follows Zelda and Sheik), it notes whether a jump in the air could come, how many jumps are used (`jumps_used`), and the line's height and dots if one could. The frame after one could, if one more jump is used and the fighter is in a jump in the air's state (JumpAerialF or B, Kirby's JumpAerialF1 to F5 and F1Met to F5Met, states 341 to 350, or Jigglypuff's 341 to 345), it holds that line where it was. Kirby and Jigglypuff can still jump in their jumps' states, so the count going up is what marks each new jump. Landing, the ledge, a KO or the jump coming back (the count going down) lets it go. Since it runs in the game's frame loop, frames Slippi replays after a rollback are tracked again.
- **When the jump can come:** in the air (`0xE0`), `jumps_used` (`0x1968`) under `max_jumps` (`0x168`), not in a state up to RebirthWait (13), FallSpecial to FallSpecialB (35 to 37), EscapeAir (236) or CliffCatch to CliffEscapeQuick (252 to 259), and not in an up-B or helpless side-B, found by the state's attack kind (`0x2068`: 20 up-B, 19 side-B).
- **Who's yours:** in a Slippi online match (scene `0x0208` at `80479D30`), the local player's port, the first byte of Slippi's online data buffer (`r13 - 0x49E4`). Otherwise a port the game says is human (`PlayerBlock_LoadSlotType`). The same check as the [Up-B Overlay All-in-One](../up-b-overlay/README.md#how-it-works) codes.
- **Drawing:** each frame, every line in one `GX_LINES` batch, 2 pixels wide, from `Stage_GetBlastzoneLeft` to `Stage_GetBlastzoneRight` but no more than 1200 units from the middle, which no legal stage's blast zones reach. For each of your fighters, the held line comes first, in the events' Double Jump Lines red darkened (`SHADE_DARK`, 3/5 as bright: `993C3C`), then the live one, in the red as it is (Training Mode's palette Red, `FF4646`), so the live one is on top where they meet, both at alpha 230, premultiplied. Each line is its jump's dots (`Dots`, the events' `PeakDots`, a copy in the data table's `D_PATTERNS`): dots half a unit long, 1.5 apart, in groups from every multiple of the pattern's every in x: one every 1.5 for the first jump, and for Kirby's and Jigglypuff's later ones 2 every 6, 3 every 10, 4 every 15 and 5 every 20. `Height` picks the pattern with the height. They're lined up from x = -1200, stepping 60 at a time to the first ones on the line (a whole number of each pattern's every), so they stay put as the camera moves. Lines in different dots share the batch, each counted on its own. Depth testing is off through `HSD_StateSetZMode`, the same way as the Randall Overlay, so nothing hides it. With no line to draw it sets up nothing.
- **Numbers:** [scripts/double_jump_height.py](../../scripts/double_jump_height.py) reads them from a vanilla ISO: everyone's top of the character at their double jump's peak from [scripts/jump_tops.py](../../scripts/jump_tops.py) (the events' `JumpTops` and `MultiJumpTops`), Fox's and Falco's double jump rise plus their aerial laser's height from [scripts/laser_heights.py](../../scripts/laser_heights.py), and Samus's plus her super missile's from [scripts/samus_missile.py](../../scripts/samus_missile.py). The events work Fox's, Falco's and Samus's out from the live character instead.

The source is [Double Jump Height.asm](Double%20Jump%20Height.asm), which the script writes with the heights, the hook and the replaced instruction, and includes the code in [double-jump-height.inc](double-jump-height.inc). This folder sits outside `ASM/`, so the Tyro ISO build doesn't include it.

## Rebuild the text code

With devkitPPC installed and `DEVKITPPC` set, from the repository root:

```sh
python -I scripts/double_jump_height.py melee.iso --write   # only when the numbers change
python -I scripts/build_double_jump_height_gecko.py
```

The first rewrites the `.asm` from the ISO. The second assembles it with `bin/hgecko` into `build/double-jump-height.gct`, then writes `double-jump-height.txt`.

## Tests

[tests/test_double_jump_height_gecko.py](../../tests/test_double_jump_height_gecko.py) runs the text code in a PowerPC emulator, installed the way the Gecko handler installs it. It checks that:

- The hook is free, creates the GObj with cleared tracking, its proc and its draw link, then leaves every register as the instruction it replaced would, and skips the rest if the GObj or the memory can't be had.
- Each character's line is at the table's height over its feet, the table is the events' (`JumpTops`, `MultiJumpTops`, and Fox's, Falco's and Samus's by hand), and the color, width, dots (the data table's patterns against `PeakDots`) and rules are the events'. The dots are worked out by hand on Battlefield, Kirby's second and fifth jumps' too, a stage with blast zones past 1200 gets dots only to 1200, and lines in different dots share the batch.
- The line shows only while the jump can come, for the states either side of each range, up-B for all 27 kinds with Yoshi and Jigglypuff keeping it, and side-B with the seven that end helpless.
- A jump holds it in dark red through aerials and helpless until landing, the ledge or a KO, the jump coming back lets it go and shows it live, up-B holds nothing, Kirby's and Jigglypuff's last jump used holds dark in its dots beside the next one's live line (Kirby's Met states too), then alone after the last until they land, held and live lines of several ports share the batch, and Zelda turns into Sheik.
- Only yours: each human's line in slot order, no CPU's, and online only the local player's. Each port tracks its own. A character outside the cast, an empty port or one being set up draws nothing and forgets what it held.
- **Against the events:** it builds [tests/double_jump_height_probe.c](../../tests/double_jump_height_probe.c), which runs `src/jump_lines.h`'s own `JumpLines_Measure`, `JumpLines_Track` and `JumpLines_Ready`, and feeds it and the code the same fighter, frame by frame, for every character: jumps, drifting, landing, the ledge, KOs, specials. The two draw the same lines in the same order, dots and colors, or none, on every frame.
- When `melee.iso` is at the repo root, the `.asm` matches what the script gives, Fox's, Falco's and Samus's attributes in the test are the ISO's, and so is Samus's cannon, the hook replaces exactly the instruction the vanilla DOL has there, and only StartMelee calls the hooked function. With Slippi Launcher installed, none of Slippi's codes write inside that function.

The game functions are stubbed and the GX writes are recorded, so it checks what the code asks to draw, not the picture.

```sh
python tests/test_double_jump_height_gecko.py -v
```

## Known limits

- **Untested in Dolphin and on Slippi.** It passes the emulator tests, but hasn't been run in the real game yet.
- **The double jump's own pose.** The top of the character is measured in its double jump's animation. An aerial or special during the jump poses it differently, so its top can be higher or lower at the peak, and a move that stalls or boosts you in the air changes the peak itself. The events' line has the same limit.
- **Vanilla only.** The heights are fixed, so a mod that changes the characters' jumps, animations or hurtboxes (or Fox's and Falco's lasers, or Samus's super missile) would need them rebuilt.
- **One color.** With two humans on one console, both players' lines are the same reds.
- **Possible hook conflict.** Another custom code that also injects at `80171AD8` would conflict.
