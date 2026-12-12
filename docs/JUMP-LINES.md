# Jump Lines

Target Practice's **Hop Peak Lines** and **Double Jump Height**, for any character. [Target Practice](TARGET-PRACTICE.md#hop-peak-lines) draws them for Fox and Falco, at the height a laser shot at a jump's peak flies. **Grabs-ercise**'s **Jump Lines** submenu draws them for whoever you play: Fox and Falco get the same laser lines, and everyone else gets lines at the top of the character at each jump's peak. The code is `src/jump_lines.h`, which both events include.

## Grabs-ercise's Jump Lines submenu

**Jump Lines** sits on the main page above **Counter Position**. It opens four rows:

- **Hop Peak Lines** (Off / On): a short hop's and a full hop's dashed line over the main floor and each platform, a full hop's dashes longer and sparser, and a dotted line on top at the highest double jump: from a full hop's peak off the highest floor, in the Double Jump Lines color made light. Kirby and Jigglypuff get five dotted lines there, one for each jump in the air, each from the last one's peak ([Drawing](#drawing)).
- **Short Hop Line Color** and **Full Hop Line Color**: each hop's color, one of the 15 OSD colors (White to Lavender). Orange and Teal by default. The lines are that color over the side platforms, darker over the main floor and lighter over the top platform. They're also the Global Overlays & Gameplay page's Short Hop Lines and Full Hop Lines rows, which color the Threat Range Lines' hops ([Line colors](THREAT-RANGE-LINES.md#line-colors)).
- **Double Jump Height** (Off / On): a densely dotted line at your next jump in the air's peak, from where you are now, in the Global Overlays & Gameplay page's Double Jump Lines color (red by default). Once you jump, that jump's line holds where you placed it, darkened, until you land ([Holding the line](#holding-the-line)). Kirby's and Jigglypuff's lines are in their jump's dots, the same as its Hop Peak Lines line, and their next jump's stays live beside the held one.

They're Target Practice's saved rows, so changing one in either event changes it in both, and they take no save bits of their own, the way Grabs-ercise's CPU Mashing is Grab Punish's ([save map](../notes/SAVE-DATA-MEMORY-MAP.md)). Grabs-ercise's **Reset Event Settings** leaves them alone. Target Practice's turns both lines off and puts the colors back, in Grabs-ercise too. None of them is greyed out: they show in timed runs and Free Practice alike, behind the paused menu too, and a change shows on the next frame drawn.

## The heights

Fox's and Falco's lines are their lasers', worked out from the live attributes as Target Practice does: the highest laser each hop can shoot (`PeakPress`), a laser at the double jump's peak (`DoubleJumpRise` plus the aerial laser's height over TopN), and for the highest double jump both from a full hop's apex (`FullHopApex`, the jump speed plus `Rise` of it, since a hop's first frame skips gravity). See [Hop Peak Lines](TARGET-PRACTICE.md#hop-peak-lines) and [Double Jump Height](TARGET-PRACTICE.md#double-jump-height).

Everyone else's are the top of the character: the highest the top of any hurtbox gets during the jump, above where it started. [scripts/jump_tops.py](../scripts/jump_tops.py) measures them from the ISO and prints the `JumpTops` and `MultiJumpTops` tables in `src/jump_lines.h`:

- **The top of the character** is the top of its highest hurtbox. `ftData + 0x30` holds the count and the hurtboxes (bone, height, grabbable, two offsets and a radius, `0x28` bytes each). The game puts each end at its bone's world matrix times the offset (`lb_8000B1CC`) and measures the radius in that matrix's space (`lbColl_80006E58`), so a capsule's top is its higher end plus the radius times the length of the matrix's y row.
- **The bone** is a part (`fp->parts`). `ftParts_SetupParts` numbers the joints depth first, children before the next joint, not into an instance's children, and leaves the kind's reserved parts empty (PlCo's `ftLoadCommonData + 0x14`: Kirby's hats). A FigaTree's nodes go to the joints in that same order. TransN is PlCo's parts table's (`ftLoadCommonData + 0x10`), which is joint 1 for everyone but Mewtwo, whose is 2.
- **The pose** is the move's animation, frame by frame, posed the way `scripts/laser_heights.py` poses Fox's and Falco's skeletons. A jump's state starts at frame 0 in the frame it starts, so airborne frame k shows frame k - 1. Past the animation's end the fighter is in Fall (a hop) or FallAerial (a jump in the air).
- **A hop** (JumpF) rises its whole speed on its first frame, since `ftCo_Jump_Phys` skips gravity once, then takes gravity before each move, falling no faster than the terminal speed.
- **A double jump** (JumpAerialF) starts at the full hop's speed times `air_jump_v_multiplier` and takes gravity before each move from its first frame (`ftCo_JumpAerial_Enter_Basic`, `ft_80084DB0`), measured from where the fighter was the frame before.
- **Ness's, Peach's, Yoshi's and Mewtwo's double jumps** start with no speed and rise with their animation instead (`ftNs/ftPe/ftYs/ftMt_JumpAerial_Enter` set the physics to `ft_800851D0`: each frame's vertical speed is TransN's change, times the model scale). Their JumpAerialF's first animation flag (`x594_b0`, the action table's `0x80000000`) takes TransN out of the pose (`ftAnim_8006E054`), and `Fighter_ChangeMotionState` zeroes the first frame's change. Most dip a little before they rise.
- **Kirby and Jigglypuff** jump five times in the air, each from its own speed in their special attributes (`x14`, the first jump's first: `ftCo_800D74A4`), with gravity first (`ft_80084E1C`), in JumpAerialF1 to F5. Each jump has its own line, and their double jump row is the first. The events read the speeds live, through `multi_jump_desc` (the decomp's `x2D0`, which their OnLoad points at their special attributes), so each jump rises `Rise` of its speed.

| Character | Short hop | Full hop | Double jump | Highest double jump |
| --- | --- | --- | --- | --- |
| Mario | 25.42 | 43.33 | 38.92 | 67.92 |
| Captain Falcon | 33.98 | 55.24 | 42.41 | 80.93 |
| Donkey Kong | 42.29 | 64.47 | 48.74 | 86.54 |
| Kirby | 25.36 | 38.86 | 36.53, 36.00, 29.32, 25.38, 20.81 | 62.53, 86.00, 103.32, 117.23, 127.10 |
| Bowser | 32.22 | 53.15 | 49.56 | 81.13 |
| Link | 29.17 | 48.58 | 37.75 | 67.42 |
| Sheik | 37.00 | 46.83 | 50.82 | 84.90 |
| Ness | 24.60 | 47.30 | 58.30 | 94.28 |
| Peach | 29.72 | 44.60 | 45.04 | 76.40 |
| Ice Climbers (Popo) | 23.50 | 45.64 | 43.13 | 78.23 |
| Pikachu | 26.66 | 44.07 | 41.37 | 73.41 |
| Samus | 36.92 | 48.52 | 36.80 | 71.27 |
| Yoshi | 34.47 | 49.98 | 73.26 | 108.11 |
| Jigglypuff | 20.52 | 31.87 | 35.23, 33.09, 29.65, 26.62, 23.79 | 56.03, 74.34, 89.86, 102.98, 113.93 |
| Mewtwo | 28.34 | 49.04 | 75.08 | 108.49 |
| Luigi | 31.38 | 59.60 | 47.20 | 90.14 |
| Marth | 31.11 | 52.15 | 41.67 | 76.76 |
| Zelda | 31.78 | 44.76 | 34.01 | 65.27 |
| Young Link | 26.09 | 48.23 | 36.38 | 68.90 |
| Dr. Mario | 25.53 | 43.44 | 38.92 | 67.92 |
| Pichu | 23.45 | 43.93 | 43.26 | 75.30 |
| Mr. Game & Watch | 21.08 | 39.08 | 37.01 | 66.01 |
| Ganondorf | 38.27 | 46.87 | 37.39 | 64.69 |
| Roy | 26.94 | 47.27 | 34.69 | 65.65 |

The pose matters as much as the jump: a character's top over its feet changes through the animation, so a short hop's line isn't always the same distance above its peak as a full hop's (Sheik is 16.8 over her short hop's peak and 12.8 over her full hop's), and the highest point can come a few frames from the peak (Kirby's comes after his short hop's peak, Ganondorf's before his full hop's). Donkey Kong's arms go up as he jumps. The table also has rows for Fox and Falco, measured the same way, which aren't used.

The highest double jump is the double jump's top from the full hop's apex (`FullHopApex` plus `JumpTops`' double jump column, from the live attributes): a double jump sets its own speed (or, for Ness, Peach, Yoshi and Mewtwo, rises with its animation), so it rises the same height from anywhere, and the highest place to start one is the top of a full hop. The column above is over the floor the full hop leaves: the line goes that far over the highest floor (Battlefield's top platform, Stadium's side platforms, Final Destination's main floor).

Kirby and Jigglypuff get one for each of their five jumps in the air (`JumpLines.highest`, `highests` of them): each jump sets its own speed too, so the highest place to start the next is the last one's apex. Their first line is their first jump in the air from the full hop's apex, and each one after is the next jump from the apex before it: the full hop's apex, plus `Rise` of each jump's speed so far, plus that jump's top (`MultiJumpTops`). Kirby's full hop peaks 26 up, and his first two jumps in the air start at 2 and lose 0.08 a frame, rising 1.92 + 1.84 + ... + 0.08 = 24 each, so his second line is 26 + 24 + 36.00 = 86.00. Over Battlefield's top platform Kirby's last line is 181.50 up and Jigglypuff's 168.33, under its top blast zone's 200.

## Drawing

- **Hop Peak Lines** go over the main floor at the middle and each platform `FindPlatform` finds, from the live lines each frame, as Target Practice's do (`PeakFloors`, then `DrawOverFloors`): the main floor's and top platform's from blast zone to blast zone, a side platform's from its side's blast zone to the middle, Fountain's riding its side platforms and going while one is sunk. Dashed, as Target Practice's are, a short hop's 3 units every 5 and a full hop's 6 every 12 (`PeakDashes`, in `src/peak_dashes.h`). One `GX_LINES` batch, 2 pixels wide at alpha 230 premultiplied, depth tested without writing depth (`on_top` false), as Up-B Sweetspot's gap fill is: they're at z = 0, the plane the fighters move in, so fighters, items and anything else solid in front of it draw over them and the lines don't cover the characters, while the background behind still shows them. Then the highest double jump, a second batch of dots, drawn the same way, as the Double Jump Height line's, from blast zone to blast zone (no more than 1200 units from the middle) over the highest of those floors, in the Double Jump Lines color made light the way the top platform's hop lines are (`SHADE_LIGHT`: Red `FF4646` draws `FFA2A2`). Kirby's and Jigglypuff's five lines are all in that batch, each in its jump's dots (`PeakDots`, below), so you can tell which jump a line is for.
- **Each jump's dots** are `PeakDots[jump]` in `src/peak_dashes.h`, a `PeakPattern` with a `group` of dots `apart` from each multiple of its `every`: the first jump in the air's (everyone's double jump) a dot half a unit long every 1.5, and Kirby's and Jigglypuff's next four sparser and grouped, 2 dots every 6, 3 every 10, 4 every 15 and 5 every 20, the dots in a group 1.5 apart, so the gap after each group is about twice its width, as a lone dot's is. Every group's start is a multiple of its `every` in x, so the groups line up from line to line and stay put as the camera moves. `PeakDashes` has a loop of its own for lone dashes (`group` 1), every other line's, so the grouping costs them nothing.
- **Double Jump Height** is up to two lines of dots, each from blast zone to blast zone (no more than 1200 units from the middle), drawn after the hop lines, in the same width and alpha, but over everything (no depth test), as its Gecko code draws it. First the last jump used, held ([Holding the line](#holding-the-line)), in its jump's dots and the Double Jump Lines color darkened (`SHADE_DARK`: Red `FF4646` draws `993C3C`). Then, while a jump in the air can come, the next one, live at your position plus its height, in its dots (`JumpLines_NextJump`: the first jump's for everyone but Kirby and Jigglypuff, and theirs for the jump they're on) and the color as it is, on top where they meet. Both read apart from the highest double jump's light line. Grabs-ercise's lines are its own gobj's GX link (`MATCHGX_EFFECT`, priority 255, as Target Practice's), on pass 2 only, once your heights are known.
- **Measured per kind:** `JumpLines_Measure` measures again whenever your kind changes, so Zelda's and Sheik's lines swap when they transform.

## When the double jump line shows

`JumpLines_Ready`: in the air with a jump left (`jumps_used` under `max_jumps`), and not helpless (FallSpecial, F and B), air dodging (it ends helpless), on the ledge (`CliffCatch` through `CliffEscapeQuick`), dead or on the revival platform, or in an up-B or a side-B that ends helpless.

- **Moves** are found by their attack kind: `Fighter_ChangeMotionState` sets `atk_kind` from each state's move ID (`ft_800890D0`), and every state of a character's up-B is `ATKKIND_SPECIALHI` and of its side-B `ATKKIND_SPECIALS` (the decomp's motion state tables; Fox's 347-352 and 353-359 are his side-B's and up-B's).
- **Up-B** takes it away for everyone but Yoshi (Egg Throw) and Jigglypuff (Sing), whose up-Bs neither end helpless nor spend the jump. Every other up-B ends helpless or on the ground.
- **Side-B** takes it away for Fox, Falco, Captain Falcon, Ganondorf, the Ice Climbers, Yoshi and Zelda, whose side-Bs enter FallSpecial in the air (`ftCo_80096900` in their side-B code). Everyone else can still jump after theirs.
- **Neutral-B and down-B** leave it: you can jump after them.

## Holding the line

`JumpLines_Track` runs each frame after the fighters move (Target Practice's think, at priority 15; Grabs-ercise's own process at priority 15, since its think runs before the fighters). While a jump in the air can come, it keeps the line it would hold (`line`, in `line_jump`'s dots). A jump in the air comes on the frame its state starts and `jumps_used` goes up, the frame after one was last ready: its line holds (`held`, `held_jump`) at the height it showed the frame before, the jump's own peak, through the rest of the jump, the fall, aerials and even helpless, until you land, grab the ledge or die. A jump in the air is JumpAerialF or B, or Kirby's and Jigglypuff's own states (`JumpLines_AirJump`: JumpAerialF1 to F5, their states 341 to 345 from `MULTI_JUMP_FIRST`; Kirby's 346 to 350 are the same jumps, the decomp's JumpAerialF1Met to F5Met). Kirby and Jigglypuff still have jumps after each but the last, and they stay ready through their jump's state, so the count going up is what marks a new one: their next jump's line is live beside the held one, and the next jump they use holds in its place, so only the last one used shows. After the last, the held line shows alone. The jump coming back (`jumps_used` going down: the ledge gives it back) lets the held line go. Up-B spends the jump without being one, so it holds nothing and the live line just goes. Nothing is tracked while paused.

## Slippi Gecko codes

These codes draw the lines in any match on vanilla Melee or Slippi, netplay included, for the whole cast, and none has settings. The Whole Cast and Double Jump Height codes draw for each human player's character, or online only for yours, and the Hop Peak Lines codes, one per character, for whoever plays their character.

- The [Whole Cast Hop Peak Lines Gecko code](../slippi-gecko-codes/whole-cast-hop-peak-lines/README.md) draws Hop Peak Lines with the same heights (`JumpTops`, and Fox's and Falco's lasers), floors and shades as the events, in the default Orange and Teal, and the highest double jump in light red (Kirby's and Jigglypuff's five, in their jumps' dots), on the six legal stages. Its platforms are fixed collision line IDs from the ISO rather than a search like `FindPlatform`'s, the same as the Hop Peak Lines codes'. A change to the hop heights, the highest double jump or the floor shades here needs the same change in the code: its test checks its table against `JumpTops` and the ISO's full hops, and its colors against `ShadedColor`. Like the events', its lines are depth tested without writing depth, so fighters and items draw over them, as they do over Up-B Sweetspot's gap fill.
- The [Hop Peak Lines Gecko codes](../slippi-gecko-codes/hop-peak-lines/README.md), one for each character, draw the Whole Cast code's lines and heights one character at a time, whenever that character is in the match, a CPU's or your opponent's included, so you can add only the ones you want, or see an opponent's. They're Target Practice's Fox and Falco codes' assembly (`hop-peak-lines.inc`, with its own copy of the patterns), and each hooks its own instruction, so all 26 can be on at once. Their numbers come from the Whole Cast code's script, and their test checks them against its table.
- The [Double Jump Height Gecko code](../slippi-gecko-codes/double-jump-height/README.md) draws the double jump line with the same heights, rules and dots as the events, in the default red, on any stage. A change to the double jump's rules, heights or dots here needs the same change in the code (see its README; its assembly has its own copy of `PeakDots`); its test runs `src/jump_lines.h` beside it to check they agree.

## Tests

`tests/test_grabercise.py` (`GrabJumpLineTests`) checks the `JumpTops` and `MultiJumpTops` tables against `scripts/jump_tops.py` on `melee.iso`, the submenu's rows (names, kinds, the 15 colors, never greyed out) and that they're Target Practice's saved rows (loaded, saved with no restart, kept by Reset Event Settings), the process's priority and the GX link's, each character's hop and double jump heights against the table, Fox's and Falco's against `scripts/laser_heights.py` and by hand, each character's highest double jump against the ISO's full hop apex plus its double jump (Marth's, Kirby's and Jigglypuff's first jump, and Fox's and Falco's lasers by hand), Kirby's and Jigglypuff's five against the ISO's speeds (Kirby's second and third by hand), the dotted top lines over Battlefield's top platform in the lightened Double Jump Lines color and each jump's dots (Kirby's second's by hand), Kirby's and Jigglypuff's line for each jump in the air and its dots, the hop lines over Battlefield's four floors at the right heights and shades (and the default colors for values out of range), the double jump line across the live blast zones, nothing before your first frame or on other passes, drawing paused, the ready rules (the common states either side of each range, up-B for all 27 kinds with Yoshi and Jigglypuff keeping it, side-B with the seven that end helpless), holding through the jump until landing, darkened (with a landing while paused not seen until unpaused), the ledge and KOs ending it, up-B holding nothing, Kirby's and Jigglypuff's last jump used held dark in its dots beside the next one's live line, then held alone after the last until they land (Kirby's Met states too, and only when a jump is counted), Zelda turning into Sheik, and a retry starting over. `tests/test_targets.py` checks Target Practice's lines as before (the held line darkened, and the jump coming back showing it live), with the probe giving each of Fox's states its move ID.

## Checking in Dolphin

- That the line at the top of your character matches the top of its hurtboxes at a short hop's and full hop's peak (Fighter Collision shows them in Free Practice), for a few characters of different sizes: Kirby, Marth, Bowser, Donkey Kong, Ganondorf.
- Double jumps: a basic one (Marth, Captain Falcon), each animation-driven one (Ness, Peach, Yoshi, Mewtwo), and Kirby's and Jigglypuff's five: the line you jumped from holds in dark red, in its dots, where your jump peaks, with the next jump's live in regular red and sparser beside it, and only the last one used held. After the last, the dark one stays alone until you land.
- That the dark held line, the regular red live line and the light red highest double jump lines read apart from each other.
- Kirby's and Jigglypuff's five dotted top lines: that each jump from the last one's peak tops out at the next line, and that the grouped dots (pairs, threes, fours, fives) read apart at the usual camera zoom.
- That a double jump at the peak of a full hop off the highest floor (Battlefield's top platform, Stadium's side platforms, Final Destination's floor) tops out at the dotted top line, with Double Jump Height's line rising to meet it as you full hop.
- That up-B takes the line away (and Yoshi's and Jigglypuff's don't), the seven helpless side-Bs do, and other side-Bs, neutral-Bs and down-Bs leave it.
- Zelda turning into Sheik mid-match, and the Ice Climbers.
- That changing a row in Grabs-ercise shows in Target Practice and back.
