# Threat Range Lines (Slippi Gecko codes)

Two standalone Slippi Gecko codes for vanilla NTSC 1.02 Melee, including Slippi netplay and replays, for every character. They draw lines at a character's feet showing how far it can move in one burst: a dash, or a short or full hop out of a dash.

- [threat-range-lines-you.txt](threat-range-lines-you.txt) (**Threat Range Lines (You)**): your character's lines. Online, only yours; offline, every human player's, not CPUs'. Seeing only your own range shows how you want to approach.
- [threat-range-lines-all.txt](threat-range-lines-all.txt) (**Threat Range Lines (All)**): every character's lines, CPUs and opponents included, online too. Seeing both players' ranges is for footsies, though with more players it can get crowded.

They're Training Mode's **Threat Lines (You)** and **Threat Lines (All)** global settings, built from the same [src/threat_lines.h](../../src/threat_lines.h), so they draw the same lines. [docs/THREAT-RANGE-LINES.md](../../docs/THREAT-RANGE-LINES.md) has how the distances are worked out and every character's.

They only read the game and draw, so they can't cause a desync. Your opponent doesn't need them.

## What they draw

Five lines, each reaching that far in front of the character and the same distance behind:

- **Yellow:** the dash, as far as the initial dash goes before it would become a run.
- **Blue and cyan:** a short hop out of a dash, drifting back (blue) and forward (cyan).
- **Red and magenta:** a full hop out of a dash, drifting back (red) and forward (magenta).

The jumps leave the dash on its earliest frame with the most speed: dash frame 2, or 4 for Captain Falcon and 3 for Ganondorf. Each distance is from standing to where the character lands, with no fast fall. The longest line is drawn first, so the shorter ones sit on top and every color shows, and each line's ends have a short tick. They're 3 pixels wide, and nothing hides them.

On the ground the lines are at the character's feet. In the air they stay where it left the ground, and move up or down to the floor under it, a platform included, and after it lands they wait until it can act again, so a wavedash slides across them. A dash holds them where it started and eats the front half up to the character, keeping the back half since it can still dash back; a run drops the back half too, since it can't dash back or turn around quickly. A jump out of a dash keeps the dash's start, which the jumps are measured from. A drift back that lands behind where it started (Peach, Jigglypuff, Zelda, several full hops) is drawn by how far it goes.

Ice Climbers' lines are Popo's. Nana, the bosses and other characters outside the cast get none, and so does a character that's KO'd or on the revival platform.

## Install

1. Open Slippi Launcher → Settings → Netplay → Manage Gecko Codes → Add.
2. Paste all of **one** code's text file (above) into the box, its `$` title line included, and click Add. The launcher names the code from the `$` line, and says "Invalid Gecko code" without it. The `*` lines become its description, and it's added switched on.
3. Keep Slippi's standard required codes enabled and restart the game.
4. When a code changes, the version after its name goes up, like **v2**, so the same name and version is the same code. To update, add the new one and remove the old one: they hook the same place, so only one of them would run.

**Enable only one** of the two: they hook the same place. Either can run alongside every other code in this folder's parent, since none of them hooks InitHUD: [Actionable Yellow-Green](../actionable/README.md), the [Invincibility Overlay](../invincibility-overlay/README.md) and [Stoplight](../invincibility-stoplight/README.md), the [Hitbox Trails](../hitbox-trails/README.md), the [Randall Overlay](../randall-overlay/README.md) and [Timer Minimap](../randall-timer-minimap/README.md), the [Blast Zone Overlay](../blast-zone-overlay/README.md), the [Double-Jump Height Indicators](../dj-height-indicator/README.md), the [Double Jump Height](../double-jump-height/README.md) line, the [Hop Peak Lines](../hop-peak-lines/README.md) (Fox, Falco and the [whole cast](../whole-cast-hop-peak-lines/README.md)), the [Up-B Overlays](../up-b-overlay/README.md) and the [Air Dodge Ledge Lines](../airdodge-ledge-lines/README.md).

## How they work

- **Hook:** `802F390C`, the first instruction (`mflr r0`) of InitHUD. Only StartMelee calls it (`8016E8BC`), unconditionally, once per match, after the stage, camera and players are set up, and no other code here or in Slippi's own set touches it. Each code runs the whole original from `802F3910`, then forgets the last match's lines and creates one GObj for the match with a GX link 5 draw, and returns to StartMelee, which doesn't use the return value.
- **Drawing:** on the match camera's second pass, for each port's main fighter (Fighter_GetSubcharGObj, `8003418C`, never Nana) that's shown, one batch of `GX_LINES`: the five lines from the longest, then each line's ticks, or none when a run has passed every line's front. The You code shows a port online only if it's the local one: Slippi's in-game scene (major 8, minor 2) with its online data buffer (`R13 - 0x49E4`), whose first byte is the local port. Offline, it shows a human, a port PlayerBlock_LoadSlotType (`8003241C`) gives 0. The All code shows every port.
- **Placing them:** `ThreatLines_Track` in the shared header, from the fighter's state: landing lag (Landing, LandingFallSpecial and LandingAir until they can act), and a dash, run or jumpsquat out of them. In the air it casts a ray from 1 unit above the fighter's feet straight down to the bottom blast zone (Stage_GetBlastzoneBottom, `80224B80`) with the game's floor raycast (`8004F008`, the decomp's `mpCheckFloor`), which finds the floor nearest the ray's start, platforms included. A port that stops being shown, another fighter in the slot, a KO and a new match all start its lines over.
- **The distances** are a table in the header, from [scripts/threat_ranges.py](../../scripts/threat_ranges.py), which steps through each character's dash and jumps with its attributes from the vanilla ISO.

The C2 payload is position independent, with a one-time relocation of its data pointers, like the Air Dodge Ledge Lines'. It keeps each port's line position in its own data between frames. Only a C2 code type is used, since Slippi's bootloader doesn't run Gecko conditionals.

## Rebuild the text codes

With devkitPPC installed, from the repository root:

```sh
python scripts/build_threat_range_lines_gecko.py
```

It writes both codes' `.txt` and `.gct`, the All code built with `-DALL`. Compiler scratch files stay under `build/threat-range-lines-you-gecko` and `build/threat-range-lines-all-gecko`.

## Tests

[tests/test_threat_range_lines_gecko.py](../../tests/test_threat_range_lines_gecko.py) runs both built codes in a PowerPC emulator, with the game functions stubbed, the fighters laid out in memory and Battlefield-like floors. It checks:

- Match start runs the original InitHUD first, then creates the GObj and its draw, relocates once, preserves the registers it must, and skips the draw if the GObj can't be made. Both codes use the same hook, and no other code in the folder uses InitHUD.
- Every character's lines at its feet, longest first, with their ticks and colors; in the air, the takeoff spot kept on the floor under the fighter, with the ray straight down to the bottom blast zone; starting in the air; landing on a platform; a wavedash sliding across them until it can act; a dash eating the front half, and a run dropping the back half and, past every line, drawing nothing.
- The You code: not a CPU, every human offline, and online only the local player. The All code: every fighter, online too, without asking who's human.
- Nothing for Nana, characters outside the table, KO'd or reviving fighters, other render passes, or no fighters, and starting over for another fighter in the slot, a port that stops being shown and a new match.
- **The same as Training Mode:** with devkitPPC, each code and Training Mode's stage overlay ([tests/threat_lines_probe.c](../../tests/threat_lines_probe.c)) go through the same moves, a human Fox and a CPU Peach jumping onto platforms, landing and walking off the stage, then dashing, running and wavedashing, and draw the same vertices.
- With Slippi Launcher's netplay Dolphin installed, that Slippi's own codes leave InitHUD alone; with `melee.iso` at the repo root, that the hook is InitHUD's `mflr r0`, only StartMelee calls it, and the game functions match the map.

The renderer is stubbed, so it checks what the codes ask the game to draw, not the picture.

```sh
python tests/test_threat_range_lines_gecko.py -v
```

## Known limits

- **Untested in Dolphin and on Slippi.** They pass the emulator tests, but haven't been run in the real game yet.
- **Rollback.** The lines follow the frames the game draws, so after a rollback a jump's lines can start from where you were a frame or so before you really left the ground.
- **Burst movement from standing only:** not a jump out of a run or with other momentum, a fast fall, Peach's float, or the slide after landing (see the doc).
- **Vanilla characters.** The distances are vanilla 1.02's. A mod that changes a character's attributes or scripts won't match.
- **Possible hook conflict.** Another custom code that injects at `802F390C` would conflict.
