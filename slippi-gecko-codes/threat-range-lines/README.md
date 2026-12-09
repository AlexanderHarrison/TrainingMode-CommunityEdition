# Threat Range Lines (Slippi Gecko codes)

Three standalone Slippi Gecko codes for vanilla NTSC 1.02 Melee, including Slippi netplay and replays, for every character. They draw lines on the floors around a character showing how far it can move in one burst: a dash, a short or full hop out of a dash, or a drop through the platform it's standing on, in a dash a short hop, full hop or wavedash out of the dash, and in a run a short hop, double jump or wavedash out of the run.

- [threat-range-lines-you.txt](threat-range-lines-you.txt) (**Threat Range Lines (You)**): your character's lines. Online, only yours; offline, every human player's, not CPUs'. Seeing only your own range shows how you want to approach.
- [threat-range-lines-opponents.txt](threat-range-lines-opponents.txt) (**Threat Range Lines (Opponents)**): every other character's lines. Online, everyone's but yours; offline, the CPUs'. Seeing your opponent's range is for footsies.
- [threat-range-lines-all.txt](threat-range-lines-all.txt) (**Threat Range Lines (All)**): every character's lines, yours and your opponents', online too. Lines for several characters are hard to tell apart where they cross, which is why the other two split them.

They're Training Mode's **Threat Lines (You)** and **Threat Lines (Opps)** global settings (All is both On), built from the same [src/threat_lines.h](../../src/threat_lines.h), so they draw the same lines. [docs/THREAT-RANGE-LINES.md](../../docs/THREAT-RANGE-LINES.md) has how the ranges are worked out and every character's.

They only read the game and draw, so they can't cause a desync. Your opponent doesn't need them.

## What they draw

- **Cyan:** the dash, on the floor the character stands on, as far as the initial dash goes before it would become a run.
- **Orange:** a short hop out of a dash, on every floor it can land on.
- **Teal:** a full hop out of a dash, on every floor it can land on.
- **Green:** a drop through the platform the character stands on, drifting forward, on the floors below it.

In a dash the cyan line stays where the dash started, its front half used up as the character passes over it, and drawn over the other lines. The others switch to what the character can do out of the dash at its speed, in front of it only, so a jump late in the dash still lands inside them: orange a short hop, teal a full hop and magenta a wavedash, as in a run below.

In a run they switch to what the character can do out of the run at its speed, in front of it only:

- **Orange:** a short hop, on every floor it can land on.
- **Red:** a short or full hop and a double jump on whichever frame goes farthest, on every floor it can land on. Not for Kirby, Jigglypuff, Ness, Peach, Yoshi or Mewtwo, whose double jumps aren't the usual one.
- **Magenta:** a wavedash at the shallowest angle, on the floor it's running on.

These are Training Mode's default line colors, which its Global Settings let you change. The codes can't read those, so they always use the defaults. They're the same colors as the [Hop Peak Lines](../hop-peak-lines/README.md) (orange short hop, teal full hop) and the [Double Jump Height](../double-jump-height/README.md) line (red), so a hop's line on the floor matches its peak line in the air.

Each (in a dash too) runs from as far back as it can land (holding back) to as far forward, measured from where it would press jump, so it can start behind the character, with the short tick down at the back end.

Each hop's line runs from its shortest landing (fast falling on the first frame it can, holding back) to its farthest (no fast fall, holding forward), with a short tick down where it starts and a taller tick up where it ends, so where ranges overlap you can still see where each starts and stops. The dash and the drop start at the character. Every line is mirrored behind it, and on each floor the farthest-reaching one is drawn first, so the shorter ones sit on top, with the dash over them all. Standing, the hops leave the dash on its earliest frame with the most speed: dash frame 2, or 4 for Captain Falcon and 3 for Ganondorf. They're 3 pixels wide, and nothing hides them.

The floors are the stage's own, read live, moving platforms included. A hop can't fall through a platform in Melee, so the floor under one shows its hop lines only past the platform's edges.

On the ground the lines are where the character stands. In the air they don't move, and after it lands they wait until it can act again, so a wavedash slides across them. A dash holds its cyan line where it started and eats the front half up to the character, keeping the back half since it can still dash back, while its other lines follow the character. A run's lines follow the character. A jump or wavedash out of a dash or run keeps the lines where it pressed jump. Getting hit or teching hides them until the character is on the ground again.

Ice Climbers' lines are Popo's. Nana, the bosses and other characters outside the cast get none, and so does a character that's KO'd or on the revival platform.

## Install

1. Open Slippi Launcher → Settings → Netplay → Manage Gecko Codes → Add.
2. Paste all of **one** code's text file (above) into the box, its `$` title line included, and click Add. The launcher names the code from the `$` line, and says "Invalid Gecko code" without it. The `*` lines become its description, and it's added switched on.
3. Keep Slippi's standard required codes enabled and restart the game.
4. When a code changes, the version after its name goes up, like **v2**, so the same name and version is the same code. To update, add the new one and remove the old one: they hook the same place, so only one of them would run.

**Enable only one** of the three: they hook the same place. Any one of them can run alongside every other code in this folder's parent, since none of them hooks InitHUD: [Actionable Yellow-Green](../actionable/README.md), the [Invincibility Overlay](../invincibility-overlay/README.md) and [Stoplight](../invincibility-stoplight/README.md), the [Hitbox Trails](../hitbox-trails/README.md), the [Randall Overlay](../randall-overlay/README.md) and [Timer Minimap](../randall-timer-minimap/README.md), the [Blast Zone Overlay](../blast-zone-overlay/README.md), the [Double-Jump Height Indicators](../dj-height-indicator/README.md), the [Double Jump Height](../double-jump-height/README.md) line, the [Hop Peak Lines](../hop-peak-lines/README.md) (Fox, Falco and the [whole cast](../whole-cast-hop-peak-lines/README.md)), the [Up-B Overlays](../up-b-overlay/README.md) and the [Air Dodge Ledge Lines](../airdodge-ledge-lines/README.md).

## How they work

- **Hook:** `802F390C`, the first instruction (`mflr r0`) of InitHUD. Only StartMelee calls it (`8016E8BC`), unconditionally, once per match, after the stage, camera and players are set up, and no other code here or in Slippi's own set touches it. Each code runs the whole original from `802F3910`, then forgets the last match's lines and creates one GObj for the match with a GX link 5 draw, and returns to StartMelee, which doesn't use the return value.
- **Drawing:** on the match camera's second pass, for each port's main fighter (Fighter_GetSubcharGObj, `8003418C`, never Nana) that's shown, two batches of `GX_LINES`: the lines' black outline, 6 pixels wide and a little longer at each end, then the lines, 3 pixels wide. Each is floor by floor, the lines from the farthest-reaching, then their ticks, or none when there's nothing to draw. "Yours" online is the local port only: Slippi's in-game scene (major 8, minor 2) with its online data buffer (`R13 - 0x49E4`), whose first byte is the local port. Offline, it's a human, a port PlayerBlock_LoadSlotType (`8003241C`) gives 0. The You code shows yours, the Opponents code every other port, and the All code every port.
- **Floors:** the stage's collision through the game's own pointers, each enabled floor line (Line_CheckIfEnabled, `80054ED8`), so the codes follow moving platforms and Pokémon Stadium's transformations.
- **Placing them:** `ThreatLines_Track` in the shared header, from the fighter's state and the floor line it stands on: landing lag (Landing, LandingFallSpecial and LandingAir until they can act), a dash, run or jumpsquat out of them, and knockback and techs. A port that stops being shown, another fighter in the slot, a KO and a new match all start its lines over.
- **The ranges:** each frame the header flies each hop's farthest and shortest flight and the drop to every floor's height, with the character's own attributes and a small table from [scripts/threat_ranges.py](../../scripts/threat_ranges.py), which steps through each character's dash and takeoff with its attributes from the vanilla ISO. In a run it flies the run's short hop from the character's ground speed, searches every frame of a short and full hop for the farthest double jump, and works out the wavedash, with PlCo's friction and air dodge values. In a dash it flies the short and full hop from the dash's ground speed the same way, and works out the wavedash.

The C2 payload is position independent, with a one-time relocation of its data pointers, like the Air Dodge Ledge Lines'. It keeps each port's line position in its own data between frames, and works out each frame's floors on the stack. Only a C2 code type is used, since Slippi's bootloader doesn't run Gecko conditionals.

## Rebuild the text codes

With devkitPPC installed, from the repository root:

```sh
python scripts/build_threat_range_lines_gecko.py
```

It writes the three codes' `.txt` and `.gct`, the Opponents code built with `-DOPPONENTS` and the All code with `-DALL`. Compiler scratch files stay under `build/threat-range-lines-<code>-gecko`.

## Tests

[tests/test_threat_range_lines_gecko.py](../../tests/test_threat_range_lines_gecko.py) runs the three built codes in a PowerPC emulator, with the game functions stubbed, and the fighters, a Battlefield-like stage's collision and PlCo's data laid out in memory. Each draw is checked against [tests/test_threat_lines.py](../../tests/test_threat_lines.py)'s replay of the header. It checks:

- Match start runs the original InitHUD first, then creates the GObj and its draw, relocates once, preserves the registers it must, and skips the draw if the GObj can't be made. The three codes use the same hook, and no other code in the folder uses InitHUD.
- Every character's lines on the floor and on a platform, on every floor, with their ticks and colors; the drop at PlCo's speed; switched-off and disabled lines skipped; nothing moving in the air; starting in the air; landing on a platform; knockback and teching hiding them until the ground; a wavedash sliding across them until it can act; a dash holding its line and eating its front half while its short hop, full hop and wavedash follow; and a run's short hop, double jump and wavedash following the character, right and left.
- The You code: not a CPU, every human offline, and online only the local player. The Opponents code: the CPUs offline, and online everyone but the local player. The All code: every fighter, online too, without asking who's human.
- Nothing for Nana, characters outside the table, KO'd or reviving fighters, other render passes, or no fighters, and starting over for another fighter in the slot, a port that stops being shown and a new match.
- **The same as Training Mode:** with devkitPPC, each code and Training Mode's stage overlay ([tests/threat_lines_probe.c](../../tests/threat_lines_probe.c)) go through the same moves, a human Fox and a CPU Peach jumping onto platforms, landing, falling to the floor, getting hit, then dashing, running and wavedashing, and draw the same vertices.
- With Slippi Launcher's netplay Dolphin installed, that Slippi's own codes leave InitHUD alone; with `melee.iso` at the repo root, that the hook is InitHUD's `mflr r0`, only StartMelee calls it, and the game functions match the map.

The renderer is stubbed, so it checks what the codes ask the game to draw, not the picture. The drawing tests need `melee.iso` for the characters' attributes.

```sh
python tests/test_threat_range_lines_gecko.py -v
```

## Known limits

- **Untested in Dolphin and on Slippi.** They pass the emulator tests, but haven't been run in the real game yet.
- **Rollback.** The lines follow the frames the game draws, so after a rollback a jump's lines can start from where you were a frame or so before you really left the ground.
- **Burst movement from standing, a dash or a run only:** not a jump with other momentum, Peach's float, a hop that passes under a platform and comes down past its edge, or the slide after landing (see the doc). A run's or dash's back hops and double jumps use the forward animations' collision boxes.
- **Vanilla characters.** The distances are vanilla 1.02's. A mod that changes a character's attributes or scripts won't match.
- **Possible hook conflict.** Another custom code that injects at `802F390C` would conflict.
