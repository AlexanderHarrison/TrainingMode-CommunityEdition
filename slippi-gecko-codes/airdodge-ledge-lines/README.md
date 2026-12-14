# Air Dodge Ledge Lines (Slippi Gecko code)

A standalone Slippi Gecko code for vanilla NTSC 1.02 Melee, including Slippi netplay and replays, for every character: [airdodge-ledge-lines.txt](airdodge-ledge-lines.txt) (**Air Dodge Ledge Lines**). Off both ledges it draws how high you have to be to air dodge and still grab the ledge, so you can learn when it's too late to air dodge back.

It isn't in a Training Mode event yet. Its rules are in [src/airdodge_ledge.h](../../src/airdodge_ledge.h), so an event can share them.

It only reads the game and draws, so it can't cause a desync. Your opponent doesn't need it.

## What it draws

On the six legal stages, two dotted lines run straight out from each ledge, on the offstage side only:

- **Red, the air dodge line:** air dodge with your feet on this line or higher and you still grab the ledge. Air dodge below it and you've fallen past the ledge by the time the air dodge ends and your helpless fall can grab it.
- **Green, the fast fall line:** air dodge on this line or higher and you can also fast fall as soon as the air dodge lets you, and still grab the ledge. Between the lines you grab it if you don't fast fall, or fast fall later.
- **A line under the ledge** means you can air dodge that far under the ledge and still grab it.
- **Length:** the lines run out to where an air dodge straight toward the stage, holding toward it afterward, just reaches the ledge on the first frame you can grab it. Inside that, only your height matters. A neutral air dodge doesn't carry you in, so near the far end, air dodge toward the stage.
- **Dots** are 4 pixels, 5 units apart, from the ledge out to the end of the line, and nothing hides them.

They're your character's lines: online, the local player's; offline, every human player's, not CPUs'. Two humans offline each get their own pair. The heights are measured from your feet, the bottom of your character, where they are when you press air dodge.

To grab after a fast fall, **let go of down**: the game won't grab a ledge while the stick is more than 0.66 down. The fast fall keeps going after you let go. You also have to face the ledge.

### Every character

From `python -I scripts/airdodge_ledge_lines.py --markdown` on a vanilla 1.02 ISO. Heights and reach are in the game's units: a negative line is under the ledge. Gravity comes back on the frame in **Gravity back**, which is when the air dodge lets you drift and fast fall. The air dodge ends on the frame in **Helpless fall**, the first frame you can grab. **Box top** is how far over your feet the top of your ledge-grab box is.

| Character | Gravity back | Helpless fall | Box top | Air dodge line | Fast fall line | Reach |
| --- | --- | --- | --- | --- | --- | --- |
| Mario | frame 30 | frame 49 | 20.00 | **-2.06** | **21.49** | 50.5 |
| Fox | frame 30 | frame 50 | 17.50 | **22.84** | **47.33** | 52.4 |
| Captain Falcon | frame 30 | frame 50 | 22.50 | **4.80** | **44.13** | 51.7 |
| Donkey Kong | frame 30 | frame 50 | 20.00 | **1.00** | **36.34** | 53.9 |
| Kirby | frame 30 | frame 50 | 12.50 | **4.30** | **25.58** | 49.9 |
| Bowser | frame 30 | frame 50 | 18.00 | **7.05** | **27.73** | 52.4 |
| Link | frame 30 | frame 50 | 21.00 | **2.03** | **36.11** | 52.9 |
| Sheik | frame 30 | frame 50 | 20.50 | **4.25** | **36.62** | 51.1 |
| Ness | frame 30 | frame 49 | 17.00 | **0.10** | **22.69** | 52.5 |
| Peach | frame 20 | frame 50 | 20.50 | **11.18** | **37.58** | 65.2 |
| Ice Climbers | frame 30 | frame 49 | 18.00 | **0.40** | **18.10** | 49.6 |
| Pikachu | frame 30 | frame 50 | 16.00 | **6.53** | **35.41** | 48.8 |
| Samus | frame 30 | frame 50 | 14.50 | **-0.64** | **29.27** | 47.2 |
| Yoshi | frame 30 | frame 50 | 15.50 | **4.03** | **40.26** | 53.7 |
| Jigglypuff | frame 30 | frame 50 | 14.50 | **-1.06** | **15.96** | 61.9 |
| Mewtwo | frame 30 | frame 40 | 20.00 | **-15.49** | **0.78** | 42.5 |
| Luigi | frame 30 | frame 49 | 20.00 | **-6.89** | **16.07** | 48.9 |
| Marth | frame 30 | frame 50 | 22.50 | **-4.65** | **25.08** | 52.2 |
| Zelda | frame 20 | frame 50 | 15.50 | **13.77** | **38.22** | 61.9 |
| Young Link | frame 30 | frame 50 | 20.00 | **3.03** | **21.91** | 52.9 |
| Dr. Mario | frame 30 | frame 49 | 20.00 | **-2.06** | **21.49** | 50.5 |
| Falco | frame 30 | frame 50 | 17.50 | **17.77** | **49.17** | 52.0 |
| Pichu | frame 30 | frame 50 | 9.00 | **13.53** | **38.61** | 48.8 |
| Game & Watch | frame 30 | frame 50 | 20.00 | **-0.36** | **23.79** | 52.7 |
| Ganondorf | frame 30 | frame 50 | 22.50 | **3.10** | **27.03** | 48.9 |
| Roy | frame 30 | frame 50 | 22.50 | **1.44** | **32.71** | 52.2 |

Ice Climbers' lines are Popo's. Nana gets none.

## Install

1. Open Slippi Launcher → Settings → Netplay → Manage Gecko Codes → Add.
2. Paste all of [airdodge-ledge-lines.txt](airdodge-ledge-lines.txt) into the box, its `$` title line included, and click Add. The launcher names the code from the `$` line, and says "Invalid Gecko code" without it. The `*` lines become its description, and it's added switched on.
3. Keep Slippi's standard required codes enabled and restart the game.
4. When the code changes, the version after its name goes up, like **v2**, so the same name and version is the same code. To update, add the new one and remove the old one: they hook the same place, so only one of them would run.

It hooks `80021A18`, outside StartMelee, so it can run alongside every other code in this folder's parent: [Actionable Yellow-Green](../actionable/README.md), the [Invincibility Overlay](../invincibility-overlay/README.md) and [Stoplight](../invincibility-stoplight/README.md), the [Hitbox Trails](../hitbox-trails/README.md), the [Randall Overlay](../randall-overlay/README.md) and [Timer Minimap](../randall-timer-minimap/README.md), the [Blast Zone Overlay](../blast-zone-overlay/README.md), the [Double-Jump Height Indicators](../dj-height-indicator/README.md), the [Double Jump Height](../double-jump-height/README.md) line, the [Hop Peak Lines](../hop-peak-lines/README.md) (each character's and the [whole cast](../whole-cast-hop-peak-lines/README.md)), the [Up-B Overlays](../up-b-overlay/README.md), the [Threat Range Lines](../threat-range-lines/README.md) and the [Powershield Bubble](../powershield-bubble/README.md).

## How it works

- **Hook:** `80021A18`, the first instruction (`mflr r0`) of ScreenFlash_Init. Only StartMelee calls it (`8016E8C4`), once per match, after the stage, camera and players are set up. The other codes have taken StartMelee's own instructions, so this one wraps a function it calls: it runs the whole original from `80021A1C`, then creates one GObj for the match with a GX link 5 draw, and returns to StartMelee, which doesn't use the return value.
- **Drawing:** on the match camera's second pass, on a legal stage (Stage_GetExternalID, `80225194`), it finds both ledges from the same floor lines as the Double-Jump Height Indicators (`80053ECC` and `80053DA4`). For each port with a fighter (`80034110`) that's yours, it works out the lines and draws them as one batch of points, red then green, left ledge then right. Online is Slippi's in-game scene (major 8, minor 2) with its online data buffer (`R13 - 0x49E4`), whose first byte is the local port. Offline, a human is a port PlayerBlock_LoadSlotType (`8003241C`) gives 0.
- **The lines:** [src/airdodge_ledge.h](../../src/airdodge_ledge.h) steps through the air dodge frame by frame in single precision, like the game, with the fighter's live attributes (gravity, terminal velocity, aerial drift, fast fall speed, air speed limit and ledge-grab box) and the game's air dodge speed (3.1) and decay (0.9). Only each character's two frames, when gravity comes back and when the air dodge ends, are a table, read from the vanilla ISO.
- **The rules:** an air dodge sets your speed along the stick and keeps 0.9 of it each frame with no gravity, until the frame its script brings gravity back (30, or 20 for Peach and Zelda). From then on it falls and drifts like a normal fall, fast fall included, but it can't grab a ledge. On the frame its animation ends you're in the helpless fall, which can, and that first check sweeps the ledge-grab box down from where the air dodge's last frame left you. So the red line is how far the air dodge's falling frames drop you, less the box's top. A fast fall needs you to be moving down, so the soonest is the frame after gravity comes back: the green line falls one frame, then fast falls.

The C2 payload is position independent, with a one-time relocation of its data pointers, like the Invincibility Overlay's. Only a C2 code type is used, since Slippi's bootloader doesn't run Gecko conditionals.

## Rebuild the text code

With devkitPPC installed, from the repository root:

```sh
python scripts/build_airdodge_ledge_gecko.py
```

It writes `airdodge-ledge-lines.txt` and `.gct`. Compiler scratch files stay under `build/airdodge-ledge-gecko`. The table above comes from a vanilla ISO:

```sh
python -I scripts/airdodge_ledge_lines.py [path/to/melee.iso] [--markdown]
```

## Tests

[tests/test_airdodge_ledge_gecko.py](../../tests/test_airdodge_ledge_gecko.py) runs the built code in a PowerPC emulator. Its expected lines come from [scripts/airdodge_ledge_lines.py](../../scripts/airdodge_ledge_lines.py), which reads each character's air dodge and attributes from the ISO on its own. It checks:

- Match start runs the original ScreenFlash_Init with its argument first, then creates the GObj and its draw, relocates once, preserves the registers it must, and skips the draw if the GObj can't be made. No other code in the folder uses the hook.
- Fox on Final Destination worked out by hand: 22.84 and 47.33 over each ledge, 52.4 out, 12 dots a line.
- Every legal stage draws off both its ledges, and every character draws the ISO's lines (all 26 when `melee.iso` is at the repo root).
- The lines are the rules, worked out again on their own: the red line is the drop over the air dodge's falling frames, with no movement up or down before them, less the box's top, and the green line falls one frame, then fast falls.
- Only your fighters: not a CPU, both of two humans, and online only the local player, even with other humans in the match.
- Nothing for Nana, the bosses, an unknown character, other stages, other render passes, or no fighters.
- When `melee.iso` is at the repo root, that the hook is ScreenFlash_Init's `mflr r0` and only StartMelee calls it, the game functions match the map, and the frames table and air dodge speed and decay match the disc.

The renderer is stubbed, so it checks what the code asks the game to draw, not the picture.

```sh
python tests/test_airdodge_ledge_gecko.py -v
```

## Known limits

- **Untested in Dolphin and on Slippi.** It passes the emulator tests, but hasn't been run in the real game yet.
- **Level air dodges.** The lines are for a neutral air dodge, or one straight toward or away from the stage. A diagonal down air dodge drops you more, so you need to be higher than the red line; a diagonal up one carries you up, so you can be lower.
- **Knockback** you're still carrying when you air dodge moves you along with it, and the lines don't count it.
- **A little short.** The length doesn't count your character's width, so you can grab from slightly farther out than the lines go.
- **Walls.** Under the ledge, the stage's wall can stop you before you reach it.
- **Vanilla air dodges.** The two frames per character are vanilla 1.02's. A mod that changes an air dodge's script or animation won't match, though one that changes attributes will.
- **Legal stages only:** Fountain of Dreams, Pokémon Stadium, Yoshi's Story, Dream Land, Battlefield and Final Destination.
- **Possible hook conflict.** Another custom code that injects at `80021A18` would conflict.
