# Hitbox Trails (Slippi Gecko codes)

Standalone versions of Tyro Edition's **Hitbox Trails** for vanilla NTSC 1.02 Melee, including Slippi netplay and replays. There are eight: one for each combination of Training Mode's global trail settings Very Fast or Instant with Hitbox Trails See-Thru and Hitbox Trails Behind each off or on. Each file name starts with the trail's speed, then `-behind` for the ones behind the fighters, then `-translucent` for the translucent ones.

- **Very Fast** ([hitbox-trails-very-fast.txt](hitbox-trails-very-fast.txt)): every hitbox is drawn while it's out, and each frame it leaves a faint copy behind that fades within a third of a second. You can see where a move swept and where it hit, not just the frame you happened to catch.
- **Instant** ([hitbox-trails-instant.txt](hitbox-trails-instant.txt)): every hitbox is drawn while it's out, with no trail. Use it to see the hitboxes without the clutter.
- **Translucent Very Fast** ([hitbox-trails-very-fast-translucent.txt](hitbox-trails-very-fast-translucent.txt)) and **Translucent Instant** ([hitbox-trails-instant-translucent.txt](hitbox-trails-instant-translucent.txt)): the same, drawn a little under half as opaque, so you can still see the characters clearly through a pile of hitboxes like Fox's drill.
- **Very Fast Behind** ([hitbox-trails-very-fast-behind.txt](hitbox-trails-very-fast-behind.txt)) and **Instant Behind** ([hitbox-trails-instant-behind.txt](hitbox-trails-instant-behind.txt)): drawn behind the fighters and items instead of over them, so you can see the move itself with its hitboxes around it. They're Training Mode's Very Fast and Instant with Hitbox Trails Behind on. The stage still hides the parts of a hitbox behind it.
- **Translucent Very Fast Behind** ([hitbox-trails-very-fast-behind-translucent.txt](hitbox-trails-very-fast-behind-translucent.txt)) and **Translucent Instant Behind** ([hitbox-trails-instant-behind-translucent.txt](hitbox-trails-instant-behind-translucent.txt)): both at once, the translucent alphas drawn behind the fighters and items, as Training Mode draws with Hitbox Trails See-Thru and Behind both on. The fighters already cover the hitboxes, so the lighter fill is for seeing the stage and the other hitboxes through them.

Enable only one. They use the same hook, so with more than one on only one runs.

They only read the game and draw, so they can't cause a desync. Your opponent doesn't need them.

## What it draws

- **Current frame:** each active hitbox as the game's own hitbox capsule (from where it was last frame to where it is now), mostly opaque (alpha 216 of 255; 96 in the translucent codes).
- **Trail (Very Fast only):** the copies from earlier frames, faint for 5 frames (alpha 84; 32 translucent), then fading out over the next 15. A hitbox is gone 21 frames after its last frame. This is exactly Training Mode's Very Fast setting (`TMTrail_Alpha` in [src/trails.c](../../src/trails.c)). Instant draws none, as Training Mode's Instant setting does.
- **Frozen hitboxes** (hitlag) stay one current capsule instead of stacking copies.
- **Colors:** the port color, the same as Training Mode's trails. CPUs are gray. A stronger hit shifts the color toward a brighter shade (3 damage or less is the plain color, 15 or more the full shade):

| P1 | P2 | P3 | P4 | CPU |
|---|---|---|---|---|
| Red → magenta | Blue → cyan | Yellow → orange | Green → neon green | Gray → white |

In teams, players take their team's color. Ice Climbers' Nana uses her player's color, and projectiles and other items use their owner's. An item with no owner in the match is gray.

## Install

1. Open Slippi Launcher → Settings → Netplay → Manage Gecko Codes → Add.
2. Paste all of one code's text file (above) into the box, its `$` title line included, and click Add. The launcher names the code from the `$` line, and says "Invalid Gecko code" without it. The `*` lines become its description, and it's added switched on.
3. Keep Slippi's standard required codes enabled and restart the game.
4. When a code changes, the version after its name goes up, like **v2**, so the same name and version is the same code. To update, add the new one and remove the old one: they hook the same place, so only one of them would run.

All eight hook `8016E730`, StartMelee's first instruction. Every other code in the parent folder hooks inside StartMelee or elsewhere, so any one of them can run alongside all of them: [Actionable Yellow-Green](../actionable/README.md), the [Invincibility Overlay](../invincibility-overlay/README.md) and [Stoplight](../invincibility-stoplight/README.md), the [Randall Overlay](../randall-overlay/README.md) and [Timer Minimap](../randall-timer-minimap/README.md), the [Blast Zone Overlay](../blast-zone-overlay/README.md), the [Double-Jump Height Indicators](../dj-height-indicator/README.md), the [Double Jump Height](../double-jump-height/README.md) line, the [Hop Peak Lines](../hop-peak-lines/README.md) (Fox, Falco and the [whole cast](../whole-cast-hop-peak-lines/README.md)), the [Up-B Overlays](../up-b-overlay/README.md), the [Air Dodge Ledge Lines](../airdodge-ledge-lines/README.md), the [Threat Range Lines](../threat-range-lines/README.md) and the [Powershield Bubble](../powershield-bubble/README.md).

## How it works

- **Hook:** `8016E730`, the first instruction (`mflr r0`) of StartMelee, which sets up every match. The code wraps the whole function: it runs the original from `8016E734`, then creates one GObj for the match. Slippi's own StartMelee hooks (`8016E748`, `8016E74C` and `8016E904`) and the other codes' still run, since the original code runs unchanged.
- **The GObj** has a process at priority 22, after fighters and items (the same as Training Mode's trails), and a draw on GX link 5, render pass 2, after the fighters. The Behind codes' draw is on GX link 4, pass 0 instead: the match camera draws link 4 before the fighters' link 5 and the items' link 6, so they cover it, as with Training Mode's Hitbox Trails Behind ([src/trails_game.c](../../src/trails_game.c)). Its history of up to 128 capsules is allocated on the match heap (5 KB) and freed with the match.
- **Sampling:** once per frame of the match counter (MatchInfo `0x8046B6A0` + `0x24`, which the match update at `8016CD98` advances each unpaused frame), it records every active hitbox of every fighter (`8003418C`, both Ice Climbers) and every item (the item GObj list), like Training Mode's [src/trails_game.c](../../src/trails_game.c). Dead fighters are skipped. Colors come from each port's player block (`80453080`, `0xE90` apart).
- **Rollback:** each capsule is stamped with its match frame. When Slippi rolls back and replays frames, the code drops everything stamped at or after the frame being replayed before recording it again, so a rollback replaces the predicted frames instead of stacking them. That works whether or not Slippi's savestate restores the history along with the match heap. New capsules take an empty slot, or else the oldest, so replayed frames can't push visible trail out.
- **Drawing:** history first, then the current frame on top, with the game's hitbox capsule renderer (`80008FC8`, what Develop mode's hitbox display uses).

The fade, colors and damage shades come from [src/trails.c](../../src/trails.c), the same code Training Mode uses, so both always match. The source is [overlay.c](overlay.c) and [entry.S](entry.S), the same for every code: Instant is built with `-DMODE=TM_TRAIL_INSTANT`, so only the fade differs, the translucent codes OR `TM_TRAIL_TRANSLUCENT` into their mode, so only the alphas differ, and the Behind codes are built with `-DBEHIND=1`, so only their GX link and render pass differ. The game's capsule renderer turns on blending for any alpha under 255 on any pass, so a translucent code is just as see-through behind the fighters as over them. It keeps the same history, which still holds a frozen hitbox to one capsule and lets a rollback replace the frames it replays. The C2 payload is position independent, with a one-time relocation of its data pointers, like the Invincibility Overlay's. Only a C2 code type is used, since Slippi's bootloader doesn't run Gecko conditionals.

## Rebuild the text code

With devkitPPC installed, from the repository root:

```sh
python scripts/build_hitbox_trails_gecko.py
```

It writes each code's `.txt` and `.gct`: `hitbox-trails-very-fast`, `hitbox-trails-instant`, `hitbox-trails-very-fast-translucent`, `hitbox-trails-instant-translucent`, `hitbox-trails-very-fast-behind`, `hitbox-trails-instant-behind`, `hitbox-trails-very-fast-behind-translucent` and `hitbox-trails-instant-behind-translucent`. Compiler scratch files stay under `build/<name>-gecko`.

## Tests

[tests/test_hitbox_trails_gecko.py](../../tests/test_hitbox_trails_gecko.py) runs the built codes in a PowerPC emulator, installed at two unrelated addresses the way the Gecko handler installs them. Match start, colors, items, paused frames and render passes are checked for all eight, each translucent code runs its opaque code's checks with its own alphas, and each Behind code runs its code-over-the-fighters' checks on its own link and pass. It checks:

- Match start runs the original StartMelee with its argument first, then creates the GObj, its zeroed history, process and draw, and preserves the registers it must.
- The Very Fast fade frame by frame, the capsule's ends and size, and that the current frame draws over its trail.
- Frozen hitboxes, port colors, gray CPUs, damage shades, Nana, dead fighters, inactive hitboxes, and items with a live, stale or missing owner.
- A paused frame is recorded once. A rollback, with or without the history restored, ends up drawing exactly what a run without the rollback draws, even rolling back 7 frames every frame.
- A full history keeps the newest 128 capsules, and other render passes draw nothing.
- Instant draws only the current frame: nothing the frame a hitbox goes away, only where a moving one is now, one capsule for a frozen one, the resimulated frame after a rollback, and every current hitbox on a screen busy enough to fill the history.
- Each translucent code draws exactly the capsules its opaque code does, in the same order, with every alpha lowered the same way for the same age.
- Each Behind code adds its draw on GX link 4 and draws only on pass 0, exactly the capsules its code over the fighters draws, alphas included, in the same order, and each translucent Behind code draws Very Fast Behind's or Instant Behind's capsules with only the alpha lowered.
- When `melee.iso` is at the repo root, that the hook, the frame counter, the player blocks and the game functions match the disc.

The renderer is stubbed, so it checks what the code asks the game to draw, not the picture.

```sh
python tests/test_hitbox_trails_gecko.py -v
```

## Known limits

- **Untested in Dolphin and on Slippi.** It passes the emulator tests, but hasn't been run in the real game yet.
- **Busy screens.** More than 128 capsules inside 21 frames (lots of projectiles at once) drops the oldest trail first.
- **Possible hook conflict.** Another custom code that injects at `8016E730` would conflict.
