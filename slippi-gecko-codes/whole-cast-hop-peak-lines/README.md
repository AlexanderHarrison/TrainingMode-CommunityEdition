# Whole Cast Hop Peak Lines (Slippi Gecko code)

A standalone version of the **Hop Peak Lines** from Tyro Edition's Grabs-ercise (its Jump Lines submenu), for vanilla NTSC 1.02 Melee, including Slippi netplay. One code covers the whole cast: whoever you play, on the six legal stages.

Over the main floor and each platform it draws two dashed lines for your character: **sky blue** at the top of your character at a short hop's peak, in short dashes close together, and **gray** at a full hop's, in longer dashes farther apart. For **Fox** and **Falco** they're where the highest laser each hop can shoot flies instead, and for **Samus** where her highest super missile flies, as in the events and their own [Hop Peak Lines](../hop-peak-lines/README.md) codes. So you can see how high each hop takes you, and what it can reach on the platforms above.

On top of them all, a line of **light red** dots marks the highest your character gets: a full hop off the stage's highest floor and a double jump at the top of it (for Fox and Falco, the laser at that double jump's peak, and for Samus a super missile). **Kirby** and **Jigglypuff** get five, one for each of their jumps in the air, each one sparser than the one under it.

It only draws: it reads the stage's collision lines and the fighters, and never changes game state, so it can't cause a desync. Your opponent doesn't need it.

## Reading the lines

- **The heights** are above the floor you hop from: the top of your character's highest hurtbox at its highest in the hop, measured from the ISO, the same as Grabs-ercise's. The table below has everyone's. The [Double Jump Height](../double-jump-height/README.md) code draws the same kind of line for your next jump in the air.
- **Shades:** like the events' lines, each is darker over the main floor and lighter over the top platform, so you can tell which floor a line belongs to. Over the side platforms they're plain Sky Blue and Gray. The events let you pick the two colors; this code always uses those defaults.
- **Behind the fighters:** fighters and items draw over the lines, as they do over the [Up-B Overlay](../up-b-overlay/README.md)'s gap fill, so the lines don't cover the characters. The stage's background stays behind them. The events draw theirs over everything.
- **The main floor's and top platform's lines** go all the way across, from blast zone to blast zone. **A side platform's** go from its side's blast zone to the middle of the stage and stop, so the two sides read apart.
- **Fountain of Dreams:** the side platforms' lines follow them up and down, and go while one is sunk into the stage. **Pokémon Stadium:** while the stage is transformed, its two platforms are gone, and so are their lines. **Final Destination** has only the main floor's and the dots.
- **The light red dots** are the top of your character at the peak of a double jump from a full hop's peak, the highest a double jump can start. A double jump sets its own speed (Ness's, Peach's, Yoshi's and Mewtwo's rise with their animation), so it rises the same wherever it starts. They go all the way across, over the highest floor there is: the top platform, Pokémon Stadium's side platforms (the main floor while it's transformed), or Final Destination's main floor. They're the [Double Jump Height](../double-jump-height/README.md) code's red, light like the top platform's lines, and the events draw the same line in their Double Jump Lines color.
- **Kirby and Jigglypuff** jump five times in the air, each lower than the last, and each jump sets its own speed too, so they get five lines of dots: their first jump in the air from a full hop's peak, then each next jump from the peak of the one before. Each line's dots are grouped so you can tell which jump it's for: the first densely dotted, then pairs, threes, fours and fives, sparser each time. The [Double Jump Height](../double-jump-height/README.md) code's line uses the same dots for the jump you'd do next.
- **Whose:** only human players' characters get lines, not CPUs'. In a Slippi online match only yours do. On one console with two humans on different characters (or watching a replay), both characters' lines show, in the same colors. Two humans on the same character share one set.
- **Zelda and Sheik** swap lines when they transform. The Ice Climbers' are Popo's. On other stages it draws nothing.

| Character | Short hop | Full hop | Highest double jump | | Character | Short hop | Full hop | Highest double jump |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Mario | 25.42 | 43.33 | 67.92 | | Pikachu | 26.66 | 44.07 | 73.41 |
| Fox (laser) | 20.20 | 40.83 | 81.03 | | Samus (super missile) | 32.67 | 44.38 | 70.51 |
| Captain Falcon | 33.98 | 55.24 | 80.93 | | Yoshi | 34.47 | 49.98 | 108.11 |
| Donkey Kong | 42.29 | 64.47 | 86.54 | | Jigglypuff | 20.52 | 31.87 | 56.03 |
| Kirby | 25.36 | 38.86 | 62.53 | | Mewtwo | 28.34 | 49.04 | 108.49 |
| Bowser | 32.22 | 53.15 | 81.13 | | Luigi | 31.38 | 59.60 | 90.14 |
| Link | 29.17 | 48.58 | 67.42 | | Marth | 31.11 | 52.15 | 76.76 |
| Sheik | 37.00 | 46.83 | 84.90 | | Zelda | 31.78 | 44.76 | 65.27 |
| Ness | 24.60 | 47.30 | 94.28 | | Young Link | 26.09 | 48.23 | 68.90 |
| Peach | 29.72 | 44.60 | 76.40 | | Dr. Mario | 25.53 | 43.44 | 67.92 |
| Ice Climbers | 23.50 | 45.64 | 78.23 | | Falco (laser) | 20.76 | 60.82 | 102.60 |
| Pichu | 23.45 | 43.93 | 75.30 | | Mr. Game & Watch | 21.08 | 39.08 | 66.01 |
| Ganondorf | 38.27 | 46.87 | 64.69 | | Roy | 26.94 | 47.27 | 65.65 |

Kirby's five jumps in the air top out at 62.53, 86.00, 103.32, 117.23 and 127.10, and Jigglypuff's at 56.03, 74.34, 89.86, 102.98 and 113.93: the table has their first.

The highest double jump is over the highest floor: Marth's 76.76 is 131.16 on Battlefield, whose top platform is 54.4 up. [docs/JUMP-LINES.md](../../docs/JUMP-LINES.md#the-heights) has how the tops are measured, and the [Hop Peak Lines README](../hop-peak-lines/README.md#reading-the-lines) how Fox's and Falco's lasers and Samus's super missiles are.

## Install

1. Open Slippi Launcher → Settings → Netplay → Manage Gecko Codes → Add.
2. Paste all of [whole-cast-hop-peak-lines.txt](whole-cast-hop-peak-lines.txt) into the box, its `$` title line included, and click Add. The launcher names the code from the `$` line, and says "Invalid Gecko code" without it. The `*` lines become its description, and it's added switched on.
3. Keep Slippi's standard required codes enabled and restart the game.
4. When the code changes, the version after its name goes up, like **v2**, so the same name and version is the same code. To update, add the new one and remove the old one: they hook the same place, so only one of them would run.

The [Hop Peak Lines](../hop-peak-lines/README.md) codes draw the same lines, one code for each character, so you don't need your character's with this one: with both on, it gets two of each line in the same places. The difference is whose: those draw whenever their character is in the match, a CPU or your opponent included, and this one only for your character.

It hooks `80321900`, outside StartMelee, so it runs alongside every other code in this folder's parent and Slippi's own: [Actionable Yellow-Green](../actionable/README.md), the [Invincibility Overlay](../invincibility-overlay/README.md) and [Stoplight](../invincibility-stoplight/README.md), the [Hitbox Trails](../hitbox-trails/README.md), the [Randall Overlay](../randall-overlay/README.md) and [Timer Minimap](../randall-timer-minimap/README.md), the [Blast Zone Overlay](../blast-zone-overlay/README.md), the [Double-Jump Height Indicators](../dj-height-indicator/README.md), the [Double Jump Height](../double-jump-height/README.md) line, each character's [Hop Peak Lines](../hop-peak-lines/README.md), the [Up-B Overlays](../up-b-overlay/README.md), the [Air Dodge Ledge Lines](../airdodge-ledge-lines/README.md), the [Threat Range Lines](../threat-range-lines/README.md) and the [Powershield Bubble](../powershield-bubble/README.md).

## How it works

- **Hook:** `80321900`, the first instruction (`mflr r0`) of CrowdSFXManager_Create. Only StartMelee calls it (`8016E894`), unconditionally, once per match, after the stage and players are loaded, and no other code here or in Slippi's own set touches it (every free instruction in StartMelee is taken: see the [Hop Peak Lines](../hop-peak-lines/README.md#how-it-works)). It runs the whole original from `80321904`, then creates one GObj for the match with a GX link 5 draw, and returns to StartMelee, which loads r3 next, so a return value isn't used.
- **Whose:** on the match camera's second pass, for each port's active fighter (Player_GetEntity, `80034110`, which follows Zelda and Sheik) that's one of the cast and yours. Online, yours is the local port: Slippi's in-game scene (major 8, minor 2) with its online data buffer (`R13 - 0x49E4`), whose first byte is the local port. Offline, it's a human, a port PlayerBlock_LoadSlotType (`8003241C`) gives 0. The same check as the [Double Jump Height](../double-jump-height/README.md#how-it-works) code. Each character is drawn once, in port order.
- **Floors:** the Hop Peak Lines codes' stage table: the main floor's height at the middle, a fixed number for each stage, and each platform's collision line ID. Every frame it asks the game whether each platform's line is on (`GrColl_CheckIfLineEnabled`, which Stadium's transformations turn off), then reads where its two ends are now. A line spanning the middle (the top platform) draws across and lighter, one on one side from that side's blast zone (`Stage_GetBlastzoneLeft` and `Stage_GetBlastzoneRight`) to the middle, and one less than 1 above the main floor is sunk (a hidden Fountain platform sits 0.375 up, inside the stage) and gets no lines. The events find the same platforms by searching the stage's lines (`FindPlatform`).
- **Drawing:** one batch of 2-pixel `GX_LINES`: each floor's lines, each of your characters' short hop then full hop, dashed by the events' own `PeakDashes` ([src/peak_dashes.h](../../src/peak_dashes.h)): 3 units at each multiple of 5 in x for a short hop, 6 at each multiple of 12 for a full hop. The colors are the events' Sky Blue (`78C8FF`) and Gray (`A0A0A0`), shaded the way `ShadedColor` in [src/laser_lines.h](../../src/laser_lines.h) shades them (3/5 of each channel over the main floor, halfway to white over the top platform), at alpha 230, premultiplied. After the floors, each of your characters' highest double jump: dots half a unit every 1.5 (the events' `PeakDots`, its first) from blast zone to blast zone at the highest floor's height plus its number, and Kirby's and Jigglypuff's five, each in its jump's `PeakDots` (2 dots every 6, 3 every 10, 4 every 15, 5 every 20, the dots 1.5 apart), in the Double Jump Height code's Red (`FF4646`) made light the same way, `FFA2A2`. The lines are depth tested without writing depth (`GX_LEQUAL`, through `HSD_StateSetZMode`), as the Up-B Overlay's gap fill is: they're at z = 0, the plane the fighters move in, so anything solid in front of it, fighters, items and the stage's front, hides them, and the background behind doesn't. With nothing to draw it sets up nothing.
- **Numbers:** [tables.h](tables.h), which [scripts/whole_cast_hop_peak_lines.py](../../scripts/whole_cast_hop_peak_lines.py) writes from a vanilla ISO: everyone's tops from [scripts/jump_tops.py](../../scripts/jump_tops.py) (the events' `JumpTops`), Fox's and Falco's lasers and the stage table from [scripts/hop_peak_lines.py](../../scripts/hop_peak_lines.py), the same numbers as the Fox and Falco codes, and Samus's super missiles from [scripts/samus_missile.py](../../scripts/samus_missile.py), her own code's. The highest double jump is the full hop's peak, from the character's jump speed and gravity (the speed plus the rise after it, since a hop's first frame skips gravity), plus its double jump's top (Fox's and Falco's double jump rise plus the laser, and Samus's plus her missile). Kirby's and Jigglypuff's five (`multi_heights`) add each jump's rise from its speed in their special attributes to the peak the next starts from, and each jump's top (the events' `MultiJumpTops`). The events work Fox's and Falco's out from the live character instead, and Kirby's and Jigglypuff's from their live speeds.

The C2 payload is position independent, with a one-time relocation of its data pointers, like the Threat Range Lines'. It keeps nothing between frames. Only a C2 code type is used, since Slippi's bootloader doesn't run Gecko conditionals. This folder sits outside `ASM/`, so the Tyro ISO build doesn't include it.

## Rebuild the text code

With devkitPPC installed, from the repository root:

```sh
python -I scripts/whole_cast_hop_peak_lines.py melee.iso --write   # only when the numbers change
python scripts/build_whole_cast_hop_peak_lines_gecko.py
```

The first rewrites `tables.h` from the ISO. The second compiles [overlay.c](overlay.c) and [entry.S](entry.S) and writes `whole-cast-hop-peak-lines.txt` and `.gct`. Compiler scratch files stay under `build/whole-cast-hop-peak-lines-gecko`.

## Tests

[tests/test_whole_cast_hop_peak_lines_gecko.py](../../tests/test_whole_cast_hop_peak_lines_gecko.py) runs the built code in a PowerPC emulator, with the game functions stubbed and the fighters and each stage's collision lines in memory where the game keeps them. It checks:

- Match start runs the original CrowdSFXManager_Create first, then creates the GObj and its draw, relocates once, preserves the registers it must, and skips the draw if the GObj can't be made. No other code in the folder hooks that function.
- The heights are the events' (`JumpTops` for everyone but Fox, Falco and Samus, whose are the Fox and Falco codes' lasers and the Samus code's super missiles, by hand too), the highest double jump each one's full hop peak from the ISO plus its double jump (Kirby's and Jigglypuff's first, Fox's, Falco's and Samus's the codes'), Kirby's and Jigglypuff's five each from the last one's peak (Kirby's by hand), the stages are the Fox and Falco codes', and the width, alpha, sunk height, colors and shades are the events' and the Fox and Falco codes', the dots' red the Double Jump Height code's made light. The lines are depth tested without writing depth.
- Every character's lines over Battlefield's four floors and its dots over the top platform, Marth's by hand, and Kirby's five lines of grouped dots by hand. Fox's and Falco's lines are where their own codes draw them, in the same shades, on every legal stage. Each legal stage asks about its own platform lines and draws two lines a floor and the dots over its highest; Dream Land's sides read apart; Fountain's lines follow its side platforms and go while one is sunk; a platform whose line is off has none; and the lines reach the live blast zones.
- Only yours: no CPU's, each human's in port order offline, online only the local player's, and the slot types without Slippi's buffer. Each character once, up to six. Zelda turning into Sheik. Nothing for characters outside the cast or a fighter still being set up, on other stages (where it never asks about a line, since the game's check hangs on one the stage doesn't have) or on other render passes.
- With `melee.iso` at the repo root, that `tables.h` is what the script gives, the hook is CrowdSFXManager_Create's `mflr r0`, only StartMelee calls it, always, without using a return value, and the game functions match the map. With Slippi Launcher's netplay Dolphin installed, that Slippi's own codes leave the function alone.

The renderer is stubbed, so it checks what the code asks the game to draw, not the picture.

```sh
python tests/test_whole_cast_hop_peak_lines_gecko.py -v
```

## Known limits

- **Untested in Dolphin and on Slippi.** It passes the emulator tests, but hasn't been run in the real game yet.
- **The hop's own pose.** The top of the character is measured in its jump's animation, so an aerial during the hop poses it differently, and its top can be higher or lower at the peak. The events' lines have the same limit.
- **The peak only.** A line is how high the hop gets; it doesn't show the rest of the jump. The dots are the highest double jump, and one from lower in the hop tops out lower (the Double Jump Height code shows where yours will).
- **One color each.** With two humans on different characters, both sets of lines are the same sky blue, gray and light red.
- **Vanilla only.** The heights and line IDs are fixed, so a mod that changes the characters' jumps, animations or hurtboxes (or Fox's and Falco's lasers, or Samus's super missile), or the legal stages' collision, would need them rebuilt.
- **Possible hook conflict.** Another custom code that also injects at `80321900` would conflict.
