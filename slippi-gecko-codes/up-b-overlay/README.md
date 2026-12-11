# Up-B Overlay (Slippi Gecko codes)

Standalone versions of the line guides from Tyro Edition's **Up-B Sweetspot** event, for vanilla NTSC 1.02 Melee, including Slippi netplay. There is one code for each of the 17 characters the event has a guide for, a **B0XX** code for each of the 7 that aim their up-B, which draws the event's **B0XX Angles** instead, and **Landing Line** add-ons for Fox and Falco. Each draws its character's targets at both ledges on the six legal stages, while that character is in the match (any port). Enable the ones for the characters you play, the regular code or the B0XX one, plus the add-on if you want it (it goes with either). All 26 can be on at once, and each stays hidden until its character is in the match, but a character's regular and B0XX codes draw over each other.

**For Fox and Falco, one code with all of it:** [fox-all-up-b-overlay.txt](fox-all-up-b-overlay.txt) (**Fox Up-B Overlay All-in-One**) and [falco-all-up-b-overlay.txt](falco-all-up-b-overlay.txt) (**Falco Up-B Overlay All-in-One**) each draw that character's regular code and Landing Line together, plus the event's **knockback ring**, which only they have. That's one code to replace when they change. Use one instead of the regular code and the Landing Line, not with them, or its guide draws twice. The B0XX code goes on separately, alongside it, if you want its dots.

They only draw: they read the stage's ledges and which characters are playing (and the All-in-One codes, which ports are human or yours online, those characters' knockback and the stage's collision lines), and never change game state, so they can't cause a desync. Your opponent doesn't need them.

## Reading the marks

All of them are measured from the **white X**: where you are when the ledge sits in the middle of your ledge-grab box. Get there at the end of your up-B and you grab the ledge.

The aimed up-Bs also get a **white bar** over the X, at the top of the box. The game only checks for the ledge while you're moving down, and then grabs as soon as it can, so an up-B coming down grabs at the bar, on its way to the X. Coming down, aim at the bar.

- **Aimed up-Bs** (Fox, Falco, Sheik, Zelda, Mewtwo, Pikachu, Pichu): a **blue ring** at the up-B's travel distance. Up-B from on the ring and aim at the X, or from above it, at the bar: the quarter of the ring above, where you come down, is around the bar, and the rest around the X. The ring is the offstage half, from straight above to straight below, except for Fox's and Falco's, which carry on under the stage, because they can also recover from under it, to 30 degrees short of level, so it doesn't stick up into the stage. Theirs also goes on past straight above, over the stage, to 43 degrees past it, so the gap after straight up shows. It stops about where coming down and back onto the ledge would start to clip the stage's corner. (There's no gap at the 45 degree notch: only near straight does the stick snap.) Everything draws over the stage.
  - **Gaps:** the ring leaves out the 16.8 degrees either side of straight across, up and down. Melee reads a stick axis at or under 0.28 as 0, so near straight reads exactly straight, and the shallowest angle off it is 23/80 of the stick across with 76/80 along. No stick or controller can aim into a gap. A **white tick** on each straight direction marks where holding straight sweetspots, with 2 degrees of the ring either side running through it at the right distance.
  - Fox's and Falco's codes fill the gaps with a **faint translucent red** band along the ring, from 6 inside it to 6 outside, as far as the ticks reach, leaving each straight direction clear: up-B from that part of the ring and you can't angle into the X (or the bar, above level), only hold straight, at the tick. Fighters and items (Shy Guys, lasers) draw over it, so it doesn't cover who you're edgeguarding.
  - The teleports and Quick Attack go farther the more you tilt the stick, so they also get a **dim edge** at the least tilt that still aims each way. That's the 0.5 threshold, curving out to meet the ring at the gaps, where only a near-full tilt reads off straight. Up-B from between the two and tilt the stick less the closer you are. Their white marks run from the dim edge to the ring, since straight works at any tilt that aims, with 2 degrees of each through their ends.
  - Fox and Falco go the same distance at any tilt, so they only get the one ring.
- **B0XX codes** (the same seven): the white X and bar, and a **dot** where each of the B0XX's up-B angles sweetspots, instead of the ring (from the bar for the ones that come down). Up-B from a dot and hold its input. **White** dots have no modifier: straight, or a diagonal. **Blue** ones are Mod X or Mod Y on a diagonal, alone or with a C-button, which step 4.4 degrees at a time from 23 to 67, plus Mod X or Mod Y straight. The teleports and Quick Attack go less far without B held, so their blue dots are with B (the B0XX's extended up-B angles), and they also get a **dim** dot for each without B, closer in. The coordinates are the B0XX V3's, as [HayBox's Melee mode](https://github.com/JonnyHaystack/HayBox/blob/master/src/modes/Melee20Button.cpp) has them.
- **Fixed paths** (Mario, Dr. Mario, Luigi, Marth, Roy, Captain Falcon, Ganondorf, Peach, Kirby, Samus): a **blue dot** where to up-B from for the fastest grab, at the top of the up-B, and a line up from it to where it still grabs, more slowly, on the way back down.
  - Mario, Dr. Mario, Marth and Roy also get a **dim dot and line** for holding the stick toward the stage during the up-B.
- **Landing Line codes** (Fox and Falco, an add-on to either of their codes): a **pink line** for the lowest you can up-B from and still land on the stage, for each angle the stick can aim up toward it, and a pink tick for straight across. From above it, aim just over the ledge and the travel carries you onto the stage without touching its side. Below it, only the ledge is in reach. It doesn't count on what's left of your speed after the travel, or on wallriding up the stage's side, so it's the safe line.

- **Knockback ring** (Fox's and Falco's All-in-One codes): while you have knockback left, the regular ring fades to a **faint line**, just enough to see where it normally is, and the whole ring shows again in its own colors (blue, white ticks, faint red gap fill), moved back by how far the knockback will still carry you. Knockback keeps carrying you through Firefox (about 9 units at 1 a frame, 38 at 2), so when you're knocked down, the regular ring is too far: up-B from the moved one instead. All of it moves, above level too, since the knockback carries you during the charge whichever way you then aim: hit up and away by a forward smash, the top moves down and toward the stage. It's the event's knockback ring, drawn the same way.
  - Where the stage is in the way, it fades out: a spot inside the stage, or one the knockback would carry you into the stage from during the charge, isn't one you can up-B from. The code asks the game's own line check, the one it uses for collisions, for each point.
  - It follows the knockback exactly, worked out each frame the way the event does it, down to the last of it, and it goes once the up-B starts.
  - In hitstun, it's where the ring will be when hitstun ends.
  - In a meteor smash's hitstun it isn't drawn, because an up-B then cancels the knockback.
  - Only your knockback moves it: hitting a CPU Fox leaves your ring alone, and in a Slippi online match so does hitting your opponent's. On one console the code can't tell which human is you, so each human Fox with knockback left gets one.

What the event shows on top of this, and these codes leave out: the line out from each ledge, the lines for the angle you're holding and the angle you need, the Held / Need row, and the yellow X where your up-B started.

## The codes

Every point is relative to the ledge, so the marks are the same on all six stages. "Out" is away from the stage, and "down" is below the ledge.

For the aimed up-Bs, the bar is over the X at the top of the grab box: Fox and Falco 8.5 down, Sheik 9.5, Zelda 4.5, Mewtwo 8, Pikachu 6 and Pichu 3.

| Character | Code | Hook | White X | Guide |
| --- | --- | --- | --- | --- |
| Fox | [fox-up-b-overlay.txt](fox-up-b-overlay.txt) | `8016E898` | 6.50 out, 13 down | ring 81.5 under and a little over the stage, gaps filled faint red, ticks |
| Falco | [falco-up-b-overlay.txt](falco-up-b-overlay.txt) | `8016E89C` | 6.65 out, 13 down | ring 60.1 under and a little over the stage, gaps filled faint red, ticks |
| Marth | [marth-up-b-overlay.txt](marth-up-b-overlay.txt) | `8016E8A0` | 7.00 out, 17 down | dot 17.2 out, 64.3 down; dim (20°) 32.8 out, 58.0 down |
| Sheik | [sheik-up-b-overlay.txt](sheik-up-b-overlay.txt) | `8016E8A4` | 7.04 out, 15 down | ring 40.0, least 30.0, gaps |
| Captain Falcon | [falcon-up-b-overlay.txt](falcon-up-b-overlay.txt) | `8016E8CC` | 6.54 out, 17 down | dot 18.4 out, 54.6 down |
| Peach | [peach-up-b-overlay.txt](peach-up-b-overlay.txt) | `8016E908` | 6.00 out, 15 down | dot 9.4 out, 51.8 down |
| Pikachu | [pikachu-up-b-overlay.txt](pikachu-up-b-overlay.txt) | `8016E91C` | 5.50 out, 11 down | ring 49.5, least 39.5, gaps |
| Samus | [samus-up-b-overlay.txt](samus-up-b-overlay.txt) | `8016E920` | 6.01 out, 10 down | dot 6.0 out, 57.3 down |
| Luigi | [luigi-up-b-overlay.txt](luigi-up-b-overlay.txt) | `8016E924` | 7.18 out, 15 down | dot 7.2 out, 60.9 down |
| Mario | [mario-up-b-overlay.txt](mario-up-b-overlay.txt) | `8016E928` | 7.08 out, 15 down | dot 24.7 out, 55.4 down; dim (18°) 36.3 out, 48.0 down |
| Dr. Mario | [drmario-up-b-overlay.txt](drmario-up-b-overlay.txt) | `8016E92C` | 7.07 out, 15 down | dot 24.7 out, 55.4 down; dim (18°) 36.3 out, 48.0 down |
| Ganondorf | [ganondorf-up-b-overlay.txt](ganondorf-up-b-overlay.txt) | `8016E80C` | 7.33 out, 17 down | dot 20.5 out, 58.9 down |
| Mewtwo | [mewtwo-up-b-overlay.txt](mewtwo-up-b-overlay.txt) | `8016E804` | 7.07 out, 14 down | ring 50.0, least 40.0, gaps |
| Zelda | [zelda-up-b-overlay.txt](zelda-up-b-overlay.txt) | `8016E800` | 6.50 out, 10 down | ring 84.0, least 62.0, gaps |
| Roy | [roy-up-b-overlay.txt](roy-up-b-overlay.txt) | `8016E7F8` | 7.11 out, 17 down | dot 19.4 out, 61.5 down; dim (40°) 45.1 out, 43.2 down |
| Pichu | [pichu-up-b-overlay.txt](pichu-up-b-overlay.txt) | `8016E7F4` | 5.50 out, 6 down | ring 35.2, least 26.4, gaps |
| Kirby | [kirby-up-b-overlay.txt](kirby-up-b-overlay.txt) | `8016E7EC` | 6.00 out, 8.5 down | dot 6.0 out, 60.7 down |
| Fox B0XX | [fox-b0xx-up-b-overlay.txt](fox-b0xx-up-b-overlay.txt) | `8016E7D8` | 6.50 out, 13 down | 39 dots |
| Falco B0XX | [falco-b0xx-up-b-overlay.txt](falco-b0xx-up-b-overlay.txt) | `8016E7D0` | 6.65 out, 13 down | 39 dots |
| Sheik B0XX | [sheik-b0xx-up-b-overlay.txt](sheik-b0xx-up-b-overlay.txt) | `8016E7BC` | 7.04 out, 15 down | 46 dots |
| Zelda B0XX | [zelda-b0xx-up-b-overlay.txt](zelda-b0xx-up-b-overlay.txt) | `8016E7B0` | 6.50 out, 10 down | 50 dots |
| Mewtwo B0XX | [mewtwo-b0xx-up-b-overlay.txt](mewtwo-b0xx-up-b-overlay.txt) | `8016E76C` | 7.07 out, 14 down | 46 dots |
| Pikachu B0XX | [pikachu-b0xx-up-b-overlay.txt](pikachu-b0xx-up-b-overlay.txt) | `8016E764` | 5.50 out, 11 down | 46 dots |
| Pichu B0XX | [pichu-b0xx-up-b-overlay.txt](pichu-b0xx-up-b-overlay.txt) | `8016E760` | 5.50 out, 6 down | 46 dots |
| Fox Landing Line | [fox-landing-up-b-overlay.txt](fox-landing-up-b-overlay.txt) | `8016E754` | (none: add-on) | 81.5 back from crossing the ledge's x 2.2 below it, 0.2 at the steepest |
| Falco Landing Line | [falco-landing-up-b-overlay.txt](falco-landing-up-b-overlay.txt) | `8016E758` | (none: add-on) | 60.1 back from crossing it 2.5 below, 1.0 at the steepest |
| Fox All-in-One | [fox-all-up-b-overlay.txt](fox-all-up-b-overlay.txt) | `8016E738` | 6.50 out, 13 down | Fox's regular code and Landing Line in one, and the knockback ring |
| Falco All-in-One | [falco-all-up-b-overlay.txt](falco-all-up-b-overlay.txt) | `8016E778` | 6.65 out, 13 down | Falco's, the same |

There are no codes for Donkey Kong, Bowser, Link, Young Link, Ness, Game & Watch or the Ice Climbers, because the event has no guide for them yet. Yoshi and Jigglypuff don't recover with up-B. The B0XX codes' dot counts are after merging spots under a unit apart: holding B moves Fox's and Falco's angles under half a degree, so they get one dot per angle. Only Fox and Falco have a Landing Line: it needs their travel's ECB, posed at each angle. Only they have a knockback ring. Their 42-frame charge can't drift, and it spends any knockback under about 220 before the travel starts, so the knockback only moves where the travel starts. The teleports' and Quick Attack's startups are shorter, and some of them can drift.

## Install

1. Open Slippi Launcher → Settings → Netplay → Manage Gecko Codes → Add.
2. Paste a code's whole text file into the box, its `$` title line included, and click Add. The launcher names the code from the `$` line, and says "Invalid Gecko code" without it. The `*` lines become its description, and it's added switched on. You can paste several files one after another to add them together. For Fox, paste just [fox-all-up-b-overlay.txt](fox-all-up-b-overlay.txt), plus his B0XX code if you want its dots.
3. Keep Slippi's standard required codes enabled and restart the game.
4. When a code changes, the version after its name goes up, like **v2**, so the same name and version is the same code. To update, add the new one and remove the old one: they hook the same place, so only one of them would run.

On other stages they do nothing. Every code has its own hook, so they run alongside each other and alongside the other codes in this folder's parent: the [Randall Overlay](../randall-overlay/README.md) (`8016E8C8`), the [Blast Zone Overlay](../blast-zone-overlay/README.md) (`8016E8C0`), the [Double-Jump Height Indicators](../dj-height-indicator/README.md) (`8016E8E0` and `8016E8E8`), [Actionable Yellow-Green](../actionable/README.md) and the [Invincibility Overlay](../invincibility-overlay/README.md).

## How it works

- **Hooks:** each code replaces one instruction in StartMelee, which runs once per match, and creates its own GObj with a GX link 5 draw callback, at priority 0. The 28 hooks are unconditional instructions that aren't branches. Fox's All-in-One takes StartMelee's third instruction, `8016E738`, which makes its frame. Falco's, `8016E778`, is the one that's left: StartMelee holds a float in `f1` across it (loaded at `8016E774`, divided by at `8016E788`), so that code saves `f1` before its calls and puts it back (`KEEP_F1`). The others have no float register live across them: 11 near the end of StartMelee and 15 before it loads the stage, the B0XX codes' 7 (`8016E760` to `8016E7D8`) and the Landing Line codes' 2 (`8016E754` and `8016E758`) the earliest. The Fox and Falco [Hop Peak Lines](../hop-peak-lines/README.md) codes took the last two, `8016E740` and StartMelee's final `blr` at `8016E930`. Slippi's own codes use `8016E748`, `8016E74C` and `8016E904`, and the [Randall Timer Minimap](../randall-timer-minimap/README.md) `8016E750`, not these. The hook keeps every register the native code might still need, including `r0` and the link register, then runs the instruction it replaced.
- **Who's playing:** each frame the callback asks the game for each port's active fighter (`Player_GetEntity`, which follows Zelda and Sheik as they transform) and draws only if one of them is its character, whoever's playing it: the shapes are the same for every Fox. The knockback ring is only yours. An All-in-One code counts a Fox's knockback when the game says the port is human (`PlayerBlock_LoadSlotType`, `8003241C`), so not a CPU's. In a Slippi online match (scene `0x0208` at `80479D30`), it counts only the local player's port instead, the first byte of Slippi's online data buffer (`r13 - 0x49E4`), the way Slippi's own rumble code finds it, so your opponent's knockback doesn't move your ring.
- **Knockback:** for each of your Foxes (or Falcos), every frame, an All-in-One code reads:
  - FighterData's knockback velocity (`0x8C`), whether they're in the air (`0xE0`), the action state (`0x10`), the hitstun flag (`0x221C`) and what's left of it (`0x2340`), the damage state's meteor bytes (`0x235A`, `0x235B`) and the frames since up-B was pressed (`0x686`);
  - `kb_frameDecay` and the meteor cancel's 40-frame lockout from `ftCommonData`.

  It works out the carry the way `UpB_KnockbackAtUpB` does in the event ([upb_guides.h](../../src/upb_guides.h)). The speed loses `kb_frameDecay` a frame, from the next frame or from the one hitstun ends, and there's none once a meteor's up-B can cancel it. Then, in place of the regular guide, the code draws the ring's points in the faint gray where they are, and the ring again in its colors moved back by the carry (a shape record's `moved` byte says which). For each moved point, it asks the game's line check (`mpCheckMultiple`, `80051EC8`) whether the line the knockback carries you along, from there back onto the regular ring, hits the stage: any floor, ceiling or wall going that way, or a ceiling or wall coming back (the point is inside the stage). Those points are drawn clear, so the ring fades out there. There's no knockback ring once no carry is left, or once the up-B starts. See [the research notes](../../notes/UPB-SWEETSPOT-RESEARCH.md#knockback-t11).
- **Ledges:** it calls the game's `Stage_GetLeftOfLineCoordinates` and `Stage_GetRightOfLineCoordinates` with the line IDs the Tyro events use. The game walks to the end of the floor and returns the live ledge, already scaled for stages like Battlefield and Yoshi's Story.
- **Drawing:** each code holds its shapes as a list of points for the right ledge, (out, up), and mirrors them for the left one. Depth testing is off through `HSD_StateSetZMode` (the same way as the Randall Overlay), so nothing hides them, except for the gap fill: it's depth tested without writing depth (`GX_LEQUAL`), so anything solid in front of the plane the fighters move in hides it, fighters, items and the stage's front, while the background behind doesn't. Line widths, dot size and colors are the event's.
- **Numbers:** [scripts/upb_overlay_numbers.py](../../scripts/upb_overlay_numbers.py) reads them from a vanilla ISO, the same way the event reads the live character data:
  - **White X:** out by half of (the ECB's front + the ledge-grab box's reach), down by the box's height above the feet. The event reads the ECB live while you stand on the platform. The codes use a fixed value, from posing each character's skeleton in its standing animation the way the game sizes the ECB. For most characters that's the game's 2-unit minimum, so the X lands within about a unit of the event's.
  - **Bar:** half the box's height (`ftData + 0x44`, 0x18) above the X.
  - **Landing Line:** Fox's and Falco's ECB at the end of the travel, posed with the skeleton pitched to the travel's angle (`LANDING_ECB` in the script). See [the research notes](../../notes/UPB-SWEETSPOT-RESEARCH.md#the-landing-line-t10).
  - **Rings:** the up-B's travel distance from its special attributes. `UNDER_STAGE` in the script lists who gets the ring under the stage and a little over it (`UNDER_STAGE_SWEEP`, `OVER_STAGE_ARC`): Fox and Falco, as in the event.
  - **Gaps:** from the stick deadzones in PlCo.dat (`ftLoadCommonData` 0x0 and 0x4), the way the game reads the stick: in 80ths inside a circle of radius 80, with an axis at or under its deadzone read as 0. The dim edge is the least tilt with both axes past their deadzones and past the up-B's threshold.
  - **B0XX dots:** the B0XX's sticks (`B0XX_PLAIN`, `B0XX_MOD_B` and `B0XX_MOD` in the script) run through each up-B's own rule, as the event does: Fox and Falco go straight up below 0.5 of |x| + |y|, the rest below a 0.5 tilt, and the teleports' distance grows with the tilt.
  - **Dots:** the up-B's root motion, the same table as the event's.

The sources are one `.asm` per character, which the script writes, and the shared drawing code in [up-b-overlay.inc](up-b-overlay.inc). This folder sits outside `ASM/`, so the Tyro ISO build doesn't include it.

## Rebuild the text codes

With devkitPPC installed and `DEVKITPPC` set, from the repository root:

```sh
python -I scripts/upb_overlay_numbers.py melee.iso --write   # only when the shapes change
python -I scripts/build_upb_overlay_gecko.py
```

The first rewrites the `.asm` files from the ISO. The second assembles them with `bin/hgecko` into `build/up-b-overlay.gct`, then writes one text file per character.

## Tests

[tests/test_upb_overlay_gecko.py](../../tests/test_upb_overlay_gecko.py) runs all 28 text codes in a PowerPC emulator, installed together the way the Gecko handler installs them. It checks that:

- Every hook creates its own GObj and then leaves every register as the instruction it replaced would have, compares included.
- Each legal stage draws the code's shapes at both ledges, mirrored for the left, with Fox's ring, gaps, gap fill, ticks and bar, Fox's B0XX dots, Fox's and Falco's Landing Lines and Mario also worked out by hand.
- A code draws nothing until its character is in the match, and nothing on other stages or render passes.
- Fox's and Falco's All-in-One codes hold exactly the regular code's and the Landing Line's shapes, and draw only while their character is in the match. With knockback left they draw the guide with the ring in the faint gray on exactly its points, with no gap fill, then the whole ring again in its colors, moved by the carry. That's checked straight down and on an angle, in hitstun (from where it ends), with the game's decay, down to the last of it, and with one ring per human Fox in slot order, none for a CPU, and online, only the local player's (outside an online match, or without Slippi's buffer, the slot types decide). They draw the regular guide for a meteor an up-B can cancel, on the ground, under a frame's decay, or in Firefox. Falco's keeps `f1` across its hook.
- Against a stage stood in for by a box, each moved point is drawn clear exactly where the carry runs into it or the point is inside it, from the game's line check asked along the carry with every kind of line and back with ceilings and walls.
- When `melee.iso` is at the repo root, each hook replaces exactly the instruction the vanilla DOL has there, the `.asm` files match what the ISO gives, and the stick deadzones are vanilla's 0.28.

[tests/test_upbsweetspot.py](../../tests/test_upbsweetspot.py) checks that the event draws the same shapes as the script, gaps, gap fill, B0XX dots, the quarter around the bar and the Landing Line included.

The game functions are stubbed and the GX writes are recorded, so it checks what the codes ask to draw, not the picture.

```sh
python tests/test_upb_overlay_gecko.py -v
```

## Known limits

- **Untested in Dolphin and on Slippi.** They pass the emulator tests, but haven't been run in the real game yet.
- **A fixed X.** The event moves the X with your ECB; these use a standing value, which can be a unit off for the widest characters.
- **The regular rings are for a standstill.** Knockback that's left keeps carrying you through the up-B, so when you're knocked down, Fox's and Falco's real ring is higher by about v² / 0.102 for a speed v left (9 units at 1 a frame). The All-in-One codes draw that moved ring; the other characters have none. See [the research notes](../../notes/UPB-SWEETSPOT-RESEARCH.md#knockback-t11).
- **Every human's knockback ring on one console.** Offline the code can't tell which human is you, so in a ditto (or doubles) on one console, or watching a replay, each human Fox with knockback left gets one, in the same colors, and the regular ring fades for either. CPUs never get one, and online only you do.
- **Bigger All-in-One codes.** The knockback ring and its stage check make each about 770 lines, up from 648.
- **The stage check is for your position.** It checks the line your position takes, not your ECB, and where the regular ring itself runs through a stage's body, so that neither end of the line is outside it, it finds nothing there.
- **A posed Landing Line.** Its ECB comes from posing the skeleton, not from the game, and two numbers stand in for every angle's: within 0.3 of Fox's own and 0.6 of Falco's.
- **B0XX V3 coordinates.** The B0XX codes use the B0XX V3's (HayBox's Melee mode). Older B0XX firmware, or a box with other coordinates, would need its own added to the script.
- **Vanilla only.** The numbers are fixed, so a mod that changes a character's up-B or ledge grab would need them rebuilt.
- **Possible hook conflict.** Another custom code that injects at one of these hooks would conflict with that character's code.
