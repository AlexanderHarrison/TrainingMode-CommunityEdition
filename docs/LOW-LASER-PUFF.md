# Low Laser Puff Practice

Select **Character-specific Tech → Low Laser Puff Practice** (the eighth event). Every character is available. The event opens the stage select and is designed for the six legal stages: Final Destination, Battlefield, Dream Land, Yoshi's Story, Fountain of Dreams and Pokémon Stadium. The CPU is always a frozen Jigglypuff, and percent HUDs are enabled. Hazards are disabled as in other events, so Stadium stays in its base layout and Randall and Dream Land's wind are removed. Fountain's platforms still move.

Grounded Puff holds frame 2 of crouch startup (`Squat`), with animation speed zero and its animation/interrupt callbacks disabled. It never enters idle crouch (`SquatWait`). Its normal hurtboxes and native percent accumulation remain enabled; knockback, pushing, CPU inputs and grabs are disabled. Position and velocity are held without restoring a fighter savestate or resetting its damage after hits. The pose uses the game's [native startup crouch state](https://github.com/doldecomp/melee/blob/master/src/melee/ft/kinds/ftCommon/ftCo_Squat.c).

The crouch transition passes `-1` for animation blending so the startup pose is applied immediately, followed by resolving the joint matrices. This happens only on placement or restore. The ongoing position lock runs through Puff's native physics callback at priority 4, before Melee's collision and model passes. The event's later priority-16 callback measures timing without rewriting or invalidating Puff's visual transforms. Previously it invalidated those transforms on every active update; opening the menu stopped that late work, which matched the user's report that Puff appeared correctly only while paused or after repositioning. Disabling animation blending alone did not resolve that reported issue.

The pause menu contains:

- **Puff Position:** Center, Far Left, Center Left, Center Right, Far Right, On Left Plat, On Top Plat, On Right Plat, Under Left Plat, Under Right Plat. Saved on the memory card. Repositioning preserves Puff's percent.
- **Puff Height:** Grounded (default), Short Hop, Full Hop, Short Hop + Double Jump, Full Hop + Double Jump. Saved on the memory card.
- **Change Stage:** restart on Final Destination, Battlefield, Dream Land, Yoshi's Story, Fountain of Dreams or Pokémon Stadium without going back through the character and stage select. The current stage is greyed out. The saved settings carry over; Puff's percent resets with the new match. This uses the shared restart described in [notes/MID-EVENT-CHARACTER-STAGE-SWAP.md](../notes/MID-EVENT-CHARACTER-STAGE-SWAP.md).
- **Event OSDs:** defaults **On**, saved in memory-card settings.
- **Suppress Global OSDs:** defaults **Off**, saved independently. This hides global OSDs only within this event and preserves their saved global choices.
- **Lowest Laser Lines:** defaults **Off**, saved. On draws [red lines](#lowest-laser-lines) where Fox's or Falco's lowest laser flies, off the main floor and each platform. It's always an On/Off row, but only Fox and Falco get lines.
- **Exit:** return to event selection and save pending settings.
- **Reset %:** reset only Puff's damage and percent HUD to zero.

## Positions

Static reference coordinates for every legal stage's platforms are in [notes/LEGAL-STAGE-PLATFORMS.md](../notes/LEGAL-STAGE-PLATFORMS.md). Positions come from the stage's live collision lines: the current vertices of enabled floor lines, the same approach Techchase's Starting Location uses. Nothing is a fixed per-stage coordinate.

- **Ground positions** scale FD's original X values (0, ±35, ±70) by each side's main-floor edge divided by FD's edge (85.5657). FD therefore keeps its exact old coordinates. Puff stands on the highest solid floor at that X.
- **On Left/Top/Right Plat** places Puff at the center of the matching one-way platform (native platform flag `0x0100`). Left and right are the side platforms nearest center (center beyond ±10). Top is the highest platform spanning X = 0. Platform positions are offered only on the six legal stages.
- **Under Left/Right Plat** places Puff on the main floor below that platform's center.
- The player starts on the main floor on the other side of Puff, facing it: X = +50 or −50, scaled the same way. The player goes to the right whenever Puff is left of X = −1.

Choices a stage lacks show as **(N/A)**. For example, FD has no platforms and Stadium has no top platform. The selector skips these in the direction you were scrolling. If the saved position isn't available on the current stage, the event uses Center for that match but leaves the saved value unchanged, so it returns on a stage that has that platform.

On a platform, Puff follows the platform's live line every physics frame, so it rides Fountain's moving platforms. If that line is disabled or no longer under Puff, Puff uses the main floor below until the platform returns. If you change a menu option while the platform is gone, Puff is re-placed and falls back to Center.

## Heights

Puff Height lifts Puff straight up from the chosen position's surface. A raised Puff stays above a moving platform as the platform moves. Each height is a jump's apex rise. It is computed from Puff's live attributes using the native order, where gravity is applied before each frame's movement: `rise(v) = Σ (v − k·g)` for k = 1, 2, … while that term is positive. The double-jump velocity comes from the first entry of Jigglypuff's multi-jump table (special attributes `+0x14`), because its generic aerial-jump multiplier is 0. With the ISO values (gravity 0.064, short hop 1.05, full hop 1.6, first aerial jump 1.65), the heights are:

| Height | Units above the surface |
| --- | --- |
| Short Hop | 8.096 |
| Full Hop | 19.2 |
| Short Hop + Double Jump | 28.546 |
| Full Hop + Double Jump | 39.65 |

A raised Puff is airborne in a frozen frame-0 `Fall` pose, not a crouch. Its collision callback is a no-op, so it never lands or grabs a ledge while it's held. The event uses a no-op instead of NULL because one native caller doesn't null-check that callback. Grounded Puff restores the native Squat callbacks. Raised Puffs below a platform can overlap it; the position is still exact.

## Timing readouts

The two white timing readouts form a centered pair at the same height and scale as Under Fire's timing displays:

- **Laser Start** (Fox and Falco) / **B Press Start** (everyone else): the first aerial laser, or the first aerial B press, of the jump. Frame 1 is the first airborne frame; jumpsquat, hitlag and paused updates do not add frames. A new jump clears both results; landing leaves the last results visible.
  - Fox and Falco use their shared `SpecialAirNStart` state (344), unchanged from earlier versions.
  - Other characters count the first airborne frame with B in `input.down` (0x668), the native press-this-frame flags. It reads the button rather than a move, so every special counts (Samus's side-B missiles), and so does a press that starts no move, such as one during an aerial. Grounded presses and presses during hitlag don't count.
- **Fastfall:** the regular Fastfall OSD measurement, read from the same `TM.can_fastfall_frames` counter used by `Display FF Timing.asm`. It counts eligible fastfall frames, so 1 means the first possible fastfall frame. It does not count from takeoff. Repeated updates during the same fastfall retain its activation result.

Neither readout applies timing-result colors or the global OSD palette. Both hide during the event pause menu. Event OSDs and global suppression work independently.

## Lowest Laser Lines

Target Practice's [Lowest Laser Lines](TARGET-PRACTICE.md#lowest-laser-lines), from the same code in `src/laser_lines.h`, in one fixed color, the OSD palette's Red (`FF4646`). While you play Fox or Falco, each floor gets one line at the lowest laser you can shoot from it: the aerial laser's height over TopN less the laser loop's ECB bottom, 5.11 up for Fox and 4.10 for Falco. Other characters get no lines, with the row on or off.

- **The floors:** the main floor at the middle, then the left, top and right platforms (`FindPlatform`, as Puff Position uses), found from the live lines every frame, so Fountain's follow its side platforms and go while one is sunk into the stage. They don't depend on where Puff is.
- **Across and shading:** the main floor's and top platform's lines go from blast zone to blast zone, darker red over the main floor and lighter over the top platform. A side platform's goes from its side's blast zone to the middle, in the base red.
- **Dash-dotted** (T11), as Target Practice's are: an 8-unit dash from each multiple of 14 in x and a dot in the gap after it (`LowDashDots`), so the line reads apart from the solid Threat Range Lines on the floors.
- **Drawing:** one `GX_LINES` batch, 2 pixels wide at alpha 230 premultiplied, with no depth test so the stage never hides them, and behind Puff, you and items: `LowLaser_GX`, from `Event_Init`, is on GX link 4 (`LINES_GX_LINK`) and draws on pass 0, which the match camera draws before the fighters (see [Target Practice](TARGET-PRACTICE.md)). They show behind the paused menu too, and a change to the row shows on the next frame.

## Clock

The match timer stays hidden (`MATCH_TIMER_HIDE`), and the event draws its own clock in the bottom left corner instead: white, full-size, left-aligned at (50, 433) on the 640x480 HUD canvas, the same spot and size as Eggs-ercise's Bottom Left egg counter. Full-size digits sit 4 to 22 into their 32-tall line, so they end 25 above the bottom edge. Melee's 2-player damage HUD uses its own two-slot layout near the center (`ifAll_802F343C`, joints 11 and 12), which leaves the corner free.

It shows `MM:SS`, and `H:MM:SS` from an hour on. The time is `stc_match->time_frames / 60`, the match's own frame count at `0x24`. The game advances that count on every unpaused frame while the HUD exists, whether or not the timer is shown (`fn_8016CD98`), so the clock stops while paused. It hides with the pause menu, like the timing readouts. Neither Event OSDs nor Suppress Global OSDs affects it. Dying and repositioning Puff leave it running; Change Stage starts a new match, which starts it over.

## Persistence and validation

Event OSDs and Suppress Global OSDs use bits 20–21 of the extension word at bytes 12–14, introduced in `TYEX` version 6. Lowest Laser Lines (`TM_LOW_LASER_LOW_LINE`, appended) is bit 15 of the same word, with no version bump: one of word 12's retired bits, which held Ledgechase's old action in versions 2-8 and which every migration to version 24 zeroes. Off is 0, so every version 24 or 25 record reads Off until you turn it on, and older records read Off without looking at the bit. Puff Position (bits 0–3) and Puff Height (bits 4–6) use byte 35, the last byte of the version-15 record. Every migration to version 15 already zeroed that byte, so existing saves read as Center and Grounded, and no version bump was needed. Reads of older, unmigrated records return the defaults without looking at byte 35. Out-of-range values repair to the defaults. The color-nibble size check now stops at byte 34. The event is unscored; its catalogue entry does not claim a legacy score or the preference region.

`tests/test_lowlaser.py` executes the production PowerPC event and its optimized relocated DAT. It covers:

- the startup pose and callback locks, position changes, retained damage and Reset %
- airborne timing, frozen/paused clocks, independent saved toggles and neutral colors
- all-character and stage-select catalogue entries, and score isolation
- Change Stage: the current stage greyed out and labelled, each row's stage ID, and OSD suppression released before the restart
- the clock: its corner spot, the seconds it shows from the match's frame count (with hours from 1:00:00 on), hiding while paused, and never writing over the timing label
- Lowest Laser Lines: an On/Off row after Suppress Global OSDs, Off by default, saving at once without placing anything again, a saved On loading into the row, and the draw link added

`LowLaserStageTests` loads each legal stage's real collision lines from the ISO (Stadium's base group, Yoshi's without Randall) and checks every position: Puff's surface point, the player's side, ground height and facing, the availability masks and the saved value. FD keeps its exact old coordinates. Other tests cover direction-aware skipping and (N/A) labels, falling back from a saved missing platform without overwriting the save, every height on every Battlefield position (state, airborne flag and no-op collision included), and Fountain-style moving and disappearing platforms. Lowest Laser Lines: on each legal stage, for Fox and Falco, one batch of one line a floor at the lowest laser over it (5.1149 and 4.0994, checked against the ISO), laid out and shaded in Red as Target Practice's are; nothing while off, for other characters (Puff included) or on other passes; drawn while paused; the same lines wherever Puff is; and Fountain-style platforms moving, sinking and hiding. The B press test covers the label, grounded presses, presses during hitlag, other buttons, a press with no move, only the jump's first press counting, and Fox ignoring presses outside his laser state.

Update-order regressions run physics/model preparation before the late event callback and check that it leaves the prepared matrices valid during play, pause/resume and damage. Native DOL tests verify blend-argument semantics and the regular fastfall routine with its existing counter hook. Settings tests cover migration, byte-35 ownership and repair, Lowest Laser Lines alone in word 12's bit 15 (its neighbors' writes keeping it, a bad write ignored, version 23 records reading Off migrated or not, and version 24 carrying it over), older records ignoring byte 35, fresh-service and relocated-DAT reloads, field isolation and native score/reset boundaries.

These tests do not render GPU output or run Fountain's real platform animation. Still to check in Dolphin: Puff's look in the frozen Fall pose, Fountain riding, the stage-select flow, the clock's spot next to the damage HUD, and Lowest Laser Lines: that a short hop fastfall laser timed to come out just before landing flies along the line as Fox and as Falco, how the dash-dotted lines read against Puff and each stage, and that the row stays on through a restart and a trip through the memory card. UI checks stay disabled at the user's request.
