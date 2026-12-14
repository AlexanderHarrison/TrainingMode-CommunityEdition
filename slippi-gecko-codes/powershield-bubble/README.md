# Powershield Bubble (Slippi Gecko code)

A standalone Slippi Gecko code for vanilla NTSC 1.02 Melee, including Slippi netplay and replays, for every character: [powershield-bubble.txt](powershield-bubble.txt) (**Powershield Bubble**). It's Powershield Training's [Powershield Bubble](../../docs/POWERSHIELD-TRAINING.md#powershield-bubble) setting, in gray: a dotted circle around where a powershield would reflect if you pressed now, so you can see what a shot has to touch and know when to press.

It only reads the game and draws, so it can't cause a desync. Your opponent doesn't need it.

## What it draws

A gray dotted circle around your powershield's reflector, behind your character and your shield, on any stage:

- **Before you press**, on the ground and out of shield, it's where the reflector would be on its first frame if you pressed now: centered on your body, in the pose you're in, 3/4 of your shield's size. A powershield is always a hard shield (a digital press reads as a full one, and a light shield never powershields), so it's a hard shield's size. A smaller shield has a smaller reflector, so the circle shrinks as your shield takes damage: 63% of full at half health. Yoshi's shield doesn't change size, so neither does his circle.
- **On the two reflect frames** it's the real reflector, so you can see where the shot had to be.
- **Hidden** in the air (L or R there is an air dodge), while you're shielding (a press there doesn't powershield), while you're dead or respawning, and while your reflector is on something else, like Fox's or Falco's shine.

It's your character's circle: online, the local player's; offline, every human player's, not CPUs'. Ice Climbers' is Popo's. It draws behind the fighters, so your character and your shield draw over it, and the shield's translucent, so it shows through. The dots are 2 pixels wide, one every 1.5 units around (8 at least).

The reflector is a bubble on the shield, 3/4 of its size, at its center. The research, with the game's functions, is in [Powershield Training's doc](../../docs/POWERSHIELD-TRAINING.md#where-the-reflector-is-and-angling-the-shield).

## Install

1. Open Slippi Launcher → Settings → Netplay → Manage Gecko Codes → Add.
2. Paste all of [powershield-bubble.txt](powershield-bubble.txt) into the box, its `$` title line included, and click Add. The launcher names the code from the `$` line, and says "Invalid Gecko code" without it. The `*` lines become its description, and it's added switched on.
3. Keep Slippi's standard required codes enabled and restart the game.
4. When the code changes, the version after its name goes up, like **v2**, so the same name and version is the same code. To update, add the new one and remove the old one: they hook the same place, so only one of them would run.

It hooks `80225298`, outside StartMelee, so it can run alongside every other code in this folder's parent: [Actionable Yellow-Green](../actionable/README.md), the [Invincibility Overlay](../invincibility-overlay/README.md) and [Stoplight](../invincibility-stoplight/README.md), the [Hitbox Trails](../hitbox-trails/README.md), the [Randall Overlay](../randall-overlay/README.md) and [Timer Minimap](../randall-timer-minimap/README.md), the [Blast Zone Overlay](../blast-zone-overlay/README.md), the [Double-Jump Height Indicators](../dj-height-indicator/README.md), the [Double Jump Height](../double-jump-height/README.md) line, the [Hop Peak Lines](../hop-peak-lines/README.md) (each character's and the [whole cast](../whole-cast-hop-peak-lines/README.md)), the [Up-B Overlays](../up-b-overlay/README.md), the [Air Dodge Ledge Lines](../airdodge-ledge-lines/README.md) and the [Threat Range Lines](../threat-range-lines/README.md).

## How it works

- **Hook:** `80225298`, the first instruction (`mflr r0`) of Stage_RunOnLoadFunction_Prefunction. Only StartMelee calls it (`8016E884`), once per match, right after the players load. The other codes have taken StartMelee's own instructions, so this one wraps a function it calls: it runs the whole original from `8022529C`, then creates one GObj for the match with a GX link 4 draw, and returns to StartMelee, which doesn't use the return value.
- **Drawing:** on the match camera's first pass (pass 0) of GX link 4, which it draws before the fighters (link 5) and items (6), with no depth test, so the stage never hides it and the fighters and the shield (an effect, link 7) draw over it. For each port with a fighter (`80034110`) that's yours, it draws the circle as one batch of lines, a short chord for each dot. Online is Slippi's in-game scene (major 8, minor 2) with its online data buffer (`R13 - 0x49E4`), whose first byte is the local port. Offline, a human is a port PlayerBlock_LoadSlotType (`8003241C`) gives 0.
- **The circle:** [src/powershield_bubble.h](../../src/powershield_bubble.h), which Powershield Training and Powershield Powershielded Laser use too. The reflector (`ftCo_8009370C`) is a bubble on the shield bone (the model's part `0x11`) at its center, PlCo's 0.75 of the bone's scale. The shield's start (`ftCo_800921DC`) zeroes the bone's translation and a powershield plays no animation, so before you press the circle is at the bone's parent, your body, from its world matrix (`8000B1CC`). Its radius is 0.75 times the body's scale times your shield size attribute times a hard shield's scale at your shield's health, `(1 - 0.15) * health / 60 * 0.5 + 0.15` (PlCo `0x264`, `0x260` and `0x2D8`). On the reflect frames it's your reflect bubble: its bone's world position with its offset, and its size times the bone's scale.

The C2 payload is position independent, with a one-time relocation of its data pointers, like the Air Dodge Ledge Lines'. Only a C2 code type is used, since Slippi's bootloader doesn't run Gecko conditionals.

## Rebuild the text code

With devkitPPC installed, from the repository root:

```sh
python scripts/build_powershield_bubble_gecko.py
```

It writes `powershield-bubble.txt` and `.gct`. Compiler scratch files stay under `build/powershield-bubble-gecko`. The color is `gray` in [overlay.c](overlay.c), a line color in its base shade, premultiplied.

## Tests

[tests/test_powershield_bubble_gecko.py](../../tests/test_powershield_bubble_gecko.py) runs the built code in a PowerPC emulator, with the fighters and their models laid out in memory. It checks:

- Match start runs the original function with its argument first, then creates the GObj and its GX link 4 draw, relocates once, preserves the registers it must, and skips the draw if the GObj can't be made. No other code in the folder uses the hook.
- The circle before you press, at full, half, low and empty shield health, Yoshi's, and the real reflector's on the reflect frames, vertex by vertex, in gray, 2 pixels wide with no depth test.
- It draws only on pass 0, and nothing in the air, while shielding, dead or respawning, for another reflector, or with no model.
- Only your fighters: not a CPU, both of two humans, and online only the local player, even with other humans in the match.
- When `melee.iso` is at the repo root, that the hook is `mflr r0`, only StartMelee calls it, after the players load, and ignores what it returns, the game functions match the map, and PlCo's shield constants match the disc.

[tests/test_powershield.py](../../tests/test_powershield.py)'s `BubbleTests` check the same circle in Powershield Training.
