# Hop Peak Lines (Slippi Gecko codes)

Standalone versions of the **Hop Peak Lines** from Tyro Edition's Target Practice event, for vanilla NTSC 1.02 Melee, including Slippi netplay. There's one code for Fox and one for Falco. Each one draws its character's lines on the six legal stages while that character is in the match (any port). Enable the one for the character you play, or both.

Over the main floor and each platform, a code draws two dashed lines: **orange** where the highest laser a short hop can shoot flies, in short dashes close together, and **teal** where a full hop's does, in longer dashes farther apart. That's the laser shot at the jump's peak (for Falco's short hop, as near it as a laser gets). A laser shot on the way up or down goes lower.

On top of them all, a line of **light red** dots marks the highest laser you can shoot: a full hop off the stage's highest floor, a double jump at the top of it, and a laser at that double jump's peak.

They only draw: they read the stage's collision lines and which characters are playing, and never change game state, so they can't cause a desync. Your opponent doesn't need them.

For every other character, the [Whole Cast Hop Peak Lines](../whole-cast-hop-peak-lines/README.md) code draws the same kind of lines at the top of your character at each hop's peak, as Grabs-ercise does. It draws Fox's and Falco's laser lines too, but only for your character, so you don't need these with it.

## Reading the lines

| | Short hop: B on, from | Full hop: B on, from | Laser over the feet | **Orange (short hop)** | **Teal (full hop)** |
| --- | --- | --- | --- | --- | --- |
| Fox | frame 2, 10.65 | frame 8, 31.28 | 9.55 | **20.20** | **40.83** |
| Falco | frame 2, 11.44 | frame 14, 51.5 | 9.32 | **20.76** | **60.82** |

The heights are above the floor you jump from. "B on" is the airborne frame you press B on for that laser (the first airborne frame is 1), and "from" is how high you are on the frame before it fires, where the shot comes from. A jump off the ground skips gravity on its first frame, so it rises its whole jump speed then, unless you press B on that frame: the laser's physics takes over and applies gravity at once, and the hop peaks lower. That's why B on frame 1 can't reach the line, and why Falco's short hop line is 0.14 under his peak, which only B on frame 1 could shoot from.

| | Full hop's peak | Double jump rises | Laser over the feet | **Light red (highest double jump)** |
| --- | --- | --- | --- | --- |
| Fox | 31.28 | 40.20 | 9.55 | **81.03** |
| Falco | 51.5 | 41.78 | 9.32 | **102.60** |

A double jump sets its own speed, so it rises the same height wherever you jump, and the highest you can start one is the top of a full hop. These are over the highest floor: 135.43 and 157.00 on Battlefield, whose top platform is 54.4 up. Target Practice's highest targets are at this height.

- **Shades:** like Target Practice's lines, each is darker over the main floor and lighter over the top platform, so you can tell which floor a line belongs to. Over the side platforms they're plain Orange and Teal. The event lets you pick the two colors; these codes always use those defaults.
- **Behind the fighters:** fighters and items draw over the lines, as they do over the [Up-B Overlay](../up-b-overlay/README.md)'s gap fill, so the lines don't cover the characters. The stage's background stays behind them.
- **The main floor's and top platform's lines** go all the way across, from blast zone to blast zone.
- **A side platform's lines** go from its side's blast zone to the middle of the stage and stop. Each side's lines sit over that side, so you can compare them: Dream Land's right platform is 0.1 higher than its left, and its lines are that much higher too.
- **Fountain of Dreams:** the side platforms' lines follow them up and down. When a platform sinks into the stage, its lines go until it comes back up.
- **Pokémon Stadium:** while the stage is transformed, its two platforms are gone, and so are their lines.
- **The light red dots** go all the way across, over the highest floor there is: the top platform, Pokémon Stadium's side platforms (the main floor while it's transformed), or Final Destination's main floor. Light like the top platform's lines, they're the faded version of the [Double Jump Height](../double-jump-height/README.md) code's red.
- Final Destination has only the main floor's two lines and the dots.

## Install

1. Open Slippi Launcher → Settings → Netplay → Manage Gecko Codes → Add.
2. Paste all of [fox-hop-peak-lines.txt](fox-hop-peak-lines.txt) for Fox or [falco-hop-peak-lines.txt](falco-hop-peak-lines.txt) for Falco into the box, its `$` title line included, and click Add (paste both, one after the other, to add both). The launcher names the code from the `$` line, and says "Invalid Gecko code" without it. The `*` lines become its description, and it's added switched on.
3. Keep Slippi's standard required codes enabled and restart the game.
4. When a code changes, the version after its name goes up, like **v2**, so the same name and version is the same code. To update, add the new one and remove the old one: they hook the same place, so only one of them would run.

On other stages they do nothing. The Fox code hooks `8016E740` and the Falco code `8016E930`, so both can be on at once, alongside every other code in this folder's parent: the [Up-B Overlays](../up-b-overlay/README.md), the [Double-Jump Height Indicators](../dj-height-indicator/README.md) (`8016E8E0` and `8016E8E8`), the [Randall Overlay](../randall-overlay/README.md) (`8016E8C8`), the [Randall Timer Minimap](../randall-timer-minimap/README.md) (`8016E750`), the [Blast Zone Overlay](../blast-zone-overlay/README.md) (`8016E8C0`), the [Double Jump Height](../double-jump-height/README.md) line (`80171AD8`), [Actionable Yellow-Green](../actionable/README.md), the invincibility codes, the [Air Dodge Ledge Lines](../airdodge-ledge-lines/README.md) (`80021A18`), the [Threat Range Lines](../threat-range-lines/README.md) (`802F390C`) and the [Whole Cast Hop Peak Lines](../whole-cast-hop-peak-lines/README.md) (`80321900`).

## How it works

- **Hooks:** each code replaces one instruction in StartMelee, which runs once per match, and creates its own GObj with a GX link 5 draw callback. Every other unconditional, non-branch instruction in StartMelee with no float register live across it is taken by the codes above or by Slippi's own (`8016E748`, `8016E74C` and `8016E904`), and Training Mode's frame counter uses `8016E744`. That leaves `8016E740` (`mr r31,r3`, just after the prologue) for Fox and the function's last instruction, `8016E930` (`blr`), for Falco. The Falco code ends with that `blr` itself, so it returns from StartMelee as the game would. Each hook keeps every register the native code might still need, `r0`, the link register and CR included, then runs the instruction it replaced.
- **Who's playing:** each frame the callback asks the game for each port's active fighter (`Player_GetEntity`) and draws only if one of them is its character.
- **Floors:** the main floor's height at the middle is a fixed number for each stage. Each platform is a fixed collision line ID. Every frame the code asks the game whether the line is on (`GrColl_CheckIfLineEnabled`, which Stadium's transformations turn off), then reads where its two ends are right now. That's how Fountain's moving platforms are followed. A line spanning the middle (the top platform) draws across, and one on one side draws from that side's blast zone to the middle. One less than 1 above the main floor is sunk (a hidden Fountain platform sits 0.375 up, inside the stage) and gets no lines.
- **Blast zones:** the game's `Stage_GetBlastzoneLeft` and `Stage_GetBlastzoneRight`.
- **Drawing:** one batch of 2-pixel lines, Training Mode's palette Orange (`FF9628`) and Teal (`00B4A0`) at alpha 230, premultiplied, shaded the way `ShadedColor` in [src/laser_lines.h](../../src/laser_lines.h) shades them: 3/5 of each channel over the main floor, halfway to white over the top platform. The data table holds all six colors, and each floor in Draw's frame keeps its shade as an offset into them. Each is dashed the way Target Practice's are (`PeakDashes` in [src/peak_dashes.h](../../src/peak_dashes.h)): a short hop's dashes are 3 units long at each multiple of 5 in x, and a full hop's 6 units at each multiple of 12, each cut to the line, so the dashes stay put as the camera moves. `Dashes` in [hop-peak-lines.inc](hop-peak-lines.inc) walks them from x = -600, with the two patterns in its data table. After the floors, the same batch gets the highest double jump's dots, half a unit long every 1.5 (`PeakDots`, as the Double Jump Height line's), from blast zone to blast zone at the highest floor's height (each floor keeps the highest so far in Draw's frame) plus the character's number, in the palette's Red (`FF4646`) made light the way the top platform's lines are: `FFA2A2`. The lines are depth tested without writing depth (`GX_LEQUAL`, through `HSD_StateSetZMode`, which keeps HSD's state cache in sync), as the Up-B Overlay's gap fill is: they're at z = 0, the plane the fighters move in, so anything solid in front of it, fighters, items and the stage's front, hides them, and the background behind doesn't.
- **Numbers:** [scripts/hop_peak_lines.py](../../scripts/hop_peak_lines.py) reads them from a vanilla ISO: each jump's highest laser, walking the jump from the character's jump speed and gravity for every B press (`laser_heights.peak_laser`: a jump off the ground skips gravity on its first frame unless B comes on it, and gravity comes before the move after that), and the aerial laser's height from the character's skeleton, the same way Target Practice does ([scripts/laser_heights.py](../../scripts/laser_heights.py)). The highest double jump is the full hop's peak (its jump speed plus the rise after it, since the first frame skips gravity), plus the double jump's rise (its speed is the jump speed times `air_jump_v_multiplier`, with gravity from its first frame), plus the laser. It also finds each stage's platform lines and main floor height. The Tyro event works the heights out from the live character instead.

| Stage | Main floor (y at x = 0) | Platform lines |
| --- | --- | --- |
| Fountain of Dreams | 0.0028 | 0, 1, 2 (they move) |
| Pokémon Stadium | 0 | 35, 36 (base layout) |
| Yoshi's Story | 0 | 1, 4, 5 (not Randall's) |
| Dream Land | 0.0088 | 0, 1, 2 |
| Battlefield | 0 | 2, 3, 4 |
| Final Destination | 0 | none |

The sources are [Fox Hop Peak Lines.asm](Fox%20Hop%20Peak%20Lines.asm) and [Falco Hop Peak Lines.asm](Falco%20Hop%20Peak%20Lines.asm), which the script writes. Each holds only its character's numbers, the stage table and its hook, and includes the shared drawing code in [hop-peak-lines.inc](hop-peak-lines.inc). This folder sits outside `ASM/`, so the Tyro ISO build doesn't include it.

## Rebuild the text codes

With devkitPPC installed and `DEVKITPPC` set, from the repository root:

```sh
python -I scripts/hop_peak_lines.py melee.iso --write   # only when the numbers change
python -I scripts/build_hop_peak_lines_gecko.py
```

The first rewrites the `.asm` files from the ISO. The second assembles them with `bin/hgecko` into `build/hop-peak-lines.gct`, then writes `fox-hop-peak-lines.txt` and `falco-hop-peak-lines.txt`.

## Tests

[tests/test_hop_peak_lines_gecko.py](../../tests/test_hop_peak_lines_gecko.py) runs both text codes in a PowerPC emulator, installed together the way the Gecko handler installs them, with each stage's collision lines in memory where the game keeps them. It checks that:

- Each hook is free and creates its own GObj, then leaves every register as the instruction it replaced would, and Falco's still returns from StartMelee.
- Each legal stage draws two lines per floor at the right heights, colors and shades, each in its own hop's dashes, and the light red dots over its highest floor, worked out by hand for Fox on Battlefield and Falco on Final Destination, depth tested without writing depth. The main floor's and top platform's lines and the dots reach the live blast zones, and the side platforms' stop at the middle, Dream Land's included.
- Fountain's lines follow its side platforms and go while one is sunk, and a platform whose line is off has none.
- A code draws nothing until its character is in the match, and nothing on other stages (where it never asks about a line, since the game's check hangs on one the stage doesn't have) or render passes.
- The line width, colors, shades and sunk height are Target Practice's (its default Orange and Teal in each of its three shades; the event also lets you pick the colors, which the codes don't).
- When `melee.iso` is at the repo root, the `.asm` files match what the script gives, the heights are Target Practice's (the highest double jump the ISO's full hop peak plus its double jump and laser, walked frame by frame too), the platform lines are the stages', and each hook replaces exactly the instruction the vanilla DOL has there.

The game functions are stubbed and the GX writes are recorded, so it checks what the codes ask to draw, not the picture.

```sh
python tests/test_hop_peak_lines_gecko.py -v
```

## Known limits

- **Untested in Dolphin and on Slippi.** They pass the emulator tests, but haven't been run in the real game yet.
- **The peak, not the whole jump.** A line is the highest laser that jump can shoot. Lower targets take a laser shot earlier or later in the jump. The dots are the highest double jump; a double jump from lower in the hop tops out lower (the [Double Jump Height](../double-jump-height/README.md) code shows where yours will).
- **Vanilla only.** The numbers and line IDs are fixed, so a mod that changes Fox's or Falco's jumps or laser, or the legal stages' collision, would need them rebuilt.
- **Possible hook conflict.** Another custom code that also injects at `8016E740` or `8016E930` would conflict.
