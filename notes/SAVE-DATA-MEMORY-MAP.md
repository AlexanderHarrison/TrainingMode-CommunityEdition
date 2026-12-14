# Save data memory map

What Tyro stores in the memory card save, where it lives, and how much room is left. Current as of T11 (core settings format 3, `TYEX` extension version 29).

Everything here is inside Melee's existing main save entry, so it uses the game's own save, checksum and encryption. Tyro never adds a new file or grows the save. Offsets are from the start of the game-data object (`stc_memcard`), not raw GCI offsets.

## Summary

| Area | Offsets | Size | Used | Free |
| --- | --- | --- | --- | --- |
| [Core settings record](#core-settings-record-0x1f240x1f4f) | `0x1F24..0x1F4F` | 44 bytes | 44 bytes | none |
| [Event-played flags](#event-score-area-0x1a680x1b3f) (native) | `0x1A68..0x1A6F` | 8 bytes | native | none |
| [Event high scores](#event-score-area-0x1a680x1b3f), slots 0..17 | `0x1A70..0x1AB7` | 72 bytes | 7 scores | **11 slots (44 bytes)** no event writes ([free score slots](#free-score-slots)) |
| [Second global word](#second-global-word-0x1ab80x1abb), slot 18 | `0x1AB8..0x1ABB` | 4 bytes | 10 of 32 bits (Powershield Training's CPU Hop Peak Lines, CPU Vulnerability and Powershield Bubble) | **22 bits**: byte 0's bits 6-7, byte 1's bits 4-7 and bytes 2-3 |
| [Global flags word](#global-flags-word-0x1abc0x1abf), slot 19 | `0x1ABC..0x1ABF` | 4 bytes | 31 of 32 bits (8 flags, 4 line colors, Handoff Precision, Edgeguard Camera's top bit, Target Practice's two target sizes) | **1 bit**: byte 3's bit 7 |
| [Event name colors](#event-name-colors-0x1ac00x1adf), slots 20..27 | `0x1AC0..0x1ADF` | 32 bytes | 39 of 64 colors | **25 colors**, one for each event added later |
| [`TYEX` extension record](#tyex-extension-record-0x1ae00x1b3b) | `0x1AE0..0x1B3B` | 92 bytes | 92 bytes | none |
| Native completion word | `0x1B3C..0x1B3F` | 4 bytes | native | not ours |

**Bottom line:** the `TYEX` record is full, and 11 score slots (44 bytes) are free but not yet claimed. Version 27 (T11) took 8 of the 21 the audit freed, slots 20..27 (`0x1AC0..0x1ADF`), for the event name colors: enough for 64 events, so every event added later already has its color. Version 28 (T11) took slot 19 (`0x1ABC..0x1ABF`) as a word of global flags, for Threat Range Lines' two settings. Escape ICs Grab's Escape DI (T11) took a third, an event's On/Off with nowhere else to go, the global line colors (T11) took 16 more for four 4-bit colors, Escape ICs Grab's Handoff Precision (T11) 2 more, the powershield events' Strict Powershield OSD (T11) one, Edgeguard Training's Half Zoomed Out Camera (T11) one, Hitbox Trails Behind (T11) one, Target Practice's Target Size (Single) and Target Size (Combo) (T11) 4 more, Full Charge B Moves (T11) one, and Hop Peak Lines (You) and Up-B Overlay (You) (T11) one each, which fills byte 0 and leaves it 1 free bit. Version 29 (T11) took slot 18 (`0x1AB8..0x1ABB`) as a second global word, for Powershield Training's CPU Hop Peak Lines color, which needed 4 bits, and its CPU Vulnerability (T11) took 2 more and Powershield Bubble (T11) 4, which leaves 22 free. T11's [score audit](SCORE-STORAGE-AUDIT.md#t11-which-score-slots-are-written) found that only 7 of the 29 score slots are ever written: Eggs-ercise's, Slalom's, Shined Blind's, Under Fire's, Combo Training's, SDI Training's and Ledgetech Training's. `Events_ScoreIndex` gives the other 22 events no slot since T11, so the game reads 0 for them and never writes them. Version 26 (T11) took one of those 22, slot 50 (`0x1B38..0x1B3B`, Ledgechase's, which no build ever wrote), as word 88, for Grabs-ercise's CPU Percent Min and Max. That freed CPU Percent's old bits 0-3 in word 80. Passing Practice Co-op (T11) took word 88's bits 18-27, and Powershield Training (T11) its bits 28-31 (Laser Pattern and Laser Height's top bit) and word 80's bits 0-2 (Falco Position). Grab Punish Practice's Mash Out Release (T11) took word 84's bit 31 and word 80's bit 31, and the global hitbox trails' Translucent (T11) word 80's bit 3, the last free bit. The core record is full too, so the next setting goes in the second global word's 22 free bits (or the global flags word's last bit, if it's an On/Off), and after those a free score slot.

The `TYEX` record fills 92 bytes (`0x1AE0..0x1B3B`) that used to be event score slots 28..50: 28..49 were never used, and Ledgechase never wrote slot 50. The event name colors fill the 32 bytes just below it, slots 20..27, the global flags word the 4 below those, slot 19, and the second global word the 4 below that, slot 18, which no event ever wrote either. See the [score storage audit](SCORE-STORAGE-AUDIT.md) for how that space was proven safe. In particular, "Reset records" keeps all these bytes on Tyro saves.

### Growth of the `TYEX` record

| Version | Tyro build | Size | Added |
| --- | --- | --- | --- |
| 1..7 | T4 | 12 → 16 bytes | A-Smash Release color, Techchase, Ledgechase, Under Fire, Low Laser toggles |
| 8..10 | T4 | 20 bytes | Powershield, more Ledgechase |
| 11..12 | T4 | 24 bytes | Reversal and Attack on Shield |
| 13..14 | T5 | 24 bytes | Randall Overlay, Act OoAttack color (in spare bits) |
| 15 | T5 | 36 bytes | 8 extra OSD colors, Low Laser Puff position/height |
| 16 | T6 | 50 bytes | Fixed Grid OSD positions |
| 17 | T6 | 52 bytes | Player/CPU costume colors |
| 18 | T6 | 64 bytes | Edgeguard settings and per-CPU recovery options |
| 19 | T6 | 68 bytes | Recovery options of the CPUs added to Edgeguard (Yoshi to Samus) |
| 20 | T9 | 72 bytes | 2v1 Grab Punish and Up-B Sweetspot settings |
| 21 | T9 | 76 bytes | 2v1 Grab Punish's P3 and P4 characters |
| 22 | T10 | 80 bytes | Escape Samus Up-B and Escape ICs Grab settings |
| 23 | T10 | 84 bytes | Grabs-ercise's CPU Percent. Version 22 never shipped, but T10 builds wrote it, so it migrates |
| 24 | T10 | 84 bytes | Target Practice's FH Multi Lasers, in word 12's retired bits 6-8, which every migration to 24 zeroes (with 15-17). No bytes appended |
| 25 | T10 | 88 bytes | Target Practice's line colors, in word 84, the last 4 bytes before slot 50. Migrating version 24 keeps FH Multi Lasers' bits; only versions 23 and older have the retired bits cleared |
| 26 | T11 | 92 bytes | Grabs-ercise's CPU Percent Min and Max, in word 88: score slot 50, which Ledgechase held but never wrote. Every migration to 26 zeroes word 88, turns the old CPU Percent (word 80 bits 0-3, in versions 23 to 25) into the range, and zeroes those 4 bits |
| 27 | T11 | 92 bytes, and the 32 below it | The [event name colors](#event-name-colors-0x1ac00x1adf), in score slots 20..27, just below the record. Every migration to 27, and every new record, zeroes them. A version 26 record keeps every byte: only its version changes |
| 28 | T11 | 92 bytes, and the 36 below it | The [global flags word](#global-flags-word-0x1abc0x1abf), score slot 19, just below the event name colors, for Threat Range Lines. Every migration to 28, and every new record, zeroes it. A version 27 record keeps every byte and its colors: only its version changes. A version 26 record claims both the colors and the word |
| 29 | T11 | 92 bytes, and the 40 below it | The [second global word](#second-global-word-0x1ab80x1abb), score slot 18, just below the global flags, for Powershield Training's CPU Hop Peak Lines. Every migration to 29, and every new record, zeroes it. A version 28 record keeps every byte, its colors and its flags: only its version changes. Versions 26 and 27 claim what's below them too |

## Core settings record (`0x1F24..0x1F4F`)

The original Training Mode settings bytes, repacked by Tyro (format 3). Code: [src/settings.c](../src/settings.c). Byte numbers are relative to `0x1F24`.

| Byte | Bits | Setting |
| --- | --- | --- |
| 0..3 | 32 | OSD on/off mask, one bit per native OSD ID (big-endian). Bits 27 and 30 are kept in sync for older builds, but the real values live in `TYEX`. |
| 4 | 8 | OSD position (HUD / Sides / Top Left / Top Right) |
| 5 | 0-1 | Event menu page: Minigames, General Tech, Character-specific Tech, Doubles. Since T10 all four values are pages, so nothing here is ever invalid; the Event Select Screen resets a selection past the page's last event. The fifth page, All Events (Alphabetized), is `TYEX` word 80 bit 21: while it's shown, this keeps the categorized page it was entered from |
| 5 | 2-7 | Selected event on that page (kept, under All Events, for when you come back to it) |
| 6 | 0 | "Recommended OSDs" flag (legacy) |
| 6 | 1-5 | Saved **Player character** (ID + 1, 0 = none) |
| 6 | 6-7 | Marker `10` = the character fields are valid |
| 7 | 0-3 / 4-7 | Lab frame advance button / frame decrement button |
| 8 | 0-3 / 4-7 | Lab D-Pad Up / D-Pad Down |
| 9 | 0-3 / 4-7 | Lab D-Pad Left / D-Pad Right |
| 10 | 0-5 | Flags: Override All OSDs Off, Hitbox Trails Very Fast, Hitbox Trails Instant, Missed L-Cancel, Actionable Yellow>Green, Infinite Shields. `TYEX` word 80 bit 3 (Hitbox Trails See-Thru, T11) draws Very Fast or Instant translucent |
| 10 | 6-7 | Format version (3) |
| 11 | 8 | Lab CPU input display |
| 12..29 | 18 × 8 | 18 character overlays: Player choice in the low nibble, CPU choice in the high nibble |
| 30..37 | 57 (to byte 37 bit 0) | Title colors of the 19 core OSDs, 3 bits each |
| 37 | 1-5 | Saved **CPU character** (ID + 1, 0 = none) |
| 37 | 6 | Ledgedash success criterion, high bit |
| 37 | 7 | Escape ICs Grab: Actionable Flash Off (T10), inverted so an unset bit is On. No format change: migrating formats 1 and 2 clears it, and nothing else ever wrote it (the CPU character, Ledgedash's criterion and the last OSD color keep it) |
| 38..39 | 16 | Signature `TY` |
| 40 | 0-2 | Flags: Run Turnaround, Invincibility Overlay, Override CPU OSDs Off |
| 40 | 3 | Event preferences initialized |
| 40 | 4-5 | Ledgedash reset delay |
| 40 | 6 | Ledgedash tips |
| 40 | 7 | Side-B Sweetspot line guides Off (inverted, so 0 = On) |
| 41 | 0-2 / 3-5 / 6-7 | Ledgedash starting position / reset / success criterion (low bits) |
| 42 | 8 | Eggs-ercise damage threshold |
| 43 | 0-1 | Eggs-ercise scale |
| 43 | 2 / 3 / 4 | Eggs-ercise spawn velocity / fighter collision / Free Practice |
| 43 | 5-6 | OSD layout (Recent / Fixed Grid / Practice Panel) |
| 43 | 7 | Side-B Sweetspot camera (Normal / Zoomed Out) |

> `MexTK/include/memcard.h` still names bytes 41..43 `TM_SettingsReserved[3]`. That name is out of date: those bytes are in use.

## Event score area (`0x1A68..0x1B3F`)

Each high score is a 4-byte slot at `0x1A70 + slot × 4`. Score slots don't follow menu order, so adding or moving a menu row never moves an old score.

`0x1A68..0x1A6F` is the game's 64-bit event-played field: the game sets bit N when the event at index N on its page finishes a run, record or not, and the Event Select Screen shows a high score only when its bit is set (a dash otherwise). The four categorized pages share each index's bit. All Events (Alphabetized) uses its events' own pages' bits (T10), so it shows a score exactly when that page does.

Slots 0..27 were the original 28 events' (each event's slot is in the table). Since T11 slot 19 is the [global flags word](#global-flags-word-0x1abc0x1abf) and slots 20..27 the [event name colors](#event-name-colors-0x1ac00x1adf), and only the seven events that save a high score have a slot (`Events_ScoreIndex` in [src/events.c](../src/events.c)); the "Written by" column says what writes it. Every other event reads 0 through the native getter and writes nothing through the setter, which is what it always read, since nothing ever wrote its slot.

| Slot | Offset | Event | Written by |
| --- | --- | --- | --- |
| 0 | `0x1A70` | Eggs-ercise | `src/eggs.c` at match end |
| 1 | `0x1A74` | Slalom | `src/slalom.c` at match end |
| 2 | `0x1A78` | Shined Blind | Legacy event code: `EventMatch_OnWinCondition` at time-up, then `Event_ExitFunction` |
| 3 | `0x1A7C` | Reaction Test | **Free** since T11: nothing ever wrote it |
| 4 | `0x1A80` | Under Fire (perfect-refresh count) | `src/events.c` on Exit |
| 5 | `0x1A84` | Training Lab | **Free** since T11 |
| 6 | `0x1A88` | L-Cancel Training | **Free** since T11 |
| 7 | `0x1A8C` | Ledgedash Training | **Free** since T11 |
| 8 | `0x1A90` | Wavedash Training | **Free** since T11 |
| 9 | `0x1A94` | Techchase Training | **Free** since T11 |
| 10 | `0x1A98` | Combo Training | Legacy event code: its KO counter, by `Event_ExitFunction` |
| 11 | `0x1A9C` | Attack on Shield | **Free** since T11 |
| 12 | `0x1AA0` | Reversal Training | **Free** since T11 |
| 13 | `0x1AA4` | SDI Training | Legacy event code: its KO counter, by `Event_ExitFunction` |
| 14 | `0x1AA8` | Powershield Training | **Free** since T11 (its legacy code had a score, but was rewritten in C in February 2025, before Tyro) |
| 15 | `0x1AAC` | Ledgetech Training | Legacy event code: its KO counter, by `Event_ExitFunction` |
| 16 | `0x1AB0` | Amsah-Tech Training | **Free** since T11 |
| 17 | `0x1AB4` | Shield Drop Training | **Free** since T11 |
| 18 | `0x1AB8` | Waveshine SDI | The [second global word](#second-global-word-0x1ab80x1abb) since version 29 (T11). Nothing wrote it before |
| 19 | `0x1ABC` | Slide-Off Training | The [global flags word](#global-flags-word-0x1abc0x1abf) since version 28 (T11). Nothing wrote it before |
| 20..27 | `0x1AC0..0x1ADF` | Grab Mash Training, Ledgetech Marth Counter (which shows a KO count, but never sets up the exit function that saves it), Edgeguard Training, Side-B Sweetspot, Laser Land Training, Escape Sheik Techchase, Escape DThrow Knee, Float Cancel Training | The [event name colors](#event-name-colors-0x1ac00x1adf) since version 27 (T11). Nothing wrote them before |
| 28..50 | `0x1AE0..0x1B3B` | `TYEX` record (next section). Slot 50 was Ledgechase Training's until T11, which never wrote it; version 26 made it word 88 | — |
| — | — | No event added after the original 28 but Ledgechase ever had a slot | — |
| — | — | Grabs-ercise (T10) keeps its timed best in `TYEX` word 76 bits 16-21, not a score slot | — |
| — | — | Target Practice (T10) keeps its timed best in `TYEX` word 80 bits 10-17, not a score slot | — |

### Free score slots

The 11 slots marked **Free** (44 bytes) belong to no event and no setting yet. They're spread out: 3, 5..9, 11, 12, 14, then 16 and 17, which are 8 bytes in a row (`0x1AB0..0x1AB7`) ending right where the second global word starts. A setting that claims any of them has to do what version 27 did for slots 20..27, version 28 for slot 19 and version 29 for slot 18:

1. **Zero them when it claims them.** They're 0 in every Tyro save, as far as the [audit](SCORE-STORAGE-AUDIT.md#t11-which-score-slots-are-written) can tell, but the claiming version's migration zeroes them anyway, the way version 26 zeroed slot 50, version 27 slots 20..27, version 28 slot 19 and version 29 slot 18.
2. **Survive Reset Records.** `Settings_ResetEventRecords` ([src/settings_game.c](../src/settings_game.c)) clears all of `0x1A68..0x1AB7`, played flags and slots 0..17, so it has to skip a claimed slot. Older builds clear slots 0..27 all the same, so a setting stored there resets to its default (stored as 0) if someone resets records in an older build.
3. **Stay out of `Events_ScoreIndex`.** A slot an event maps to is written by the native setter. `Settings_EventScoreSlot` only hands out slots below 18.
4. **Teach the codec where they are.** The `TYEX` codec takes the record's address and reaches the name colors at the 32 bytes before it, the global flags at the 4 before those and the second global word at the 4 before that. Slots 16 and 17 could extend that the same way (the private record in `settings_game.c` keeps that many bytes before it too, `EXTENSION_BELOW`); the others would need their own access.

## Second global word (`0x1AB8..0x1ABB`)

Score slot 18, Waveshine SDI's until T11, which never wrote it. A `TYEX` record of version 29 (T11) owns it. Code: [src/settings_extension.c](../src/settings_extension.c) (`globals2`). It's for settings with no room left in the record or the global flags word, global or an event's.

| Byte | Bit | Setting |
| --- | --- | --- |
| 0 | 0-3 | Powershield Training: CPU Hop Peak Lines (`TM_SETTING_POWERSHIELD`, `TM_PS_CPU_LINES`, appended to `TMPowershieldPreference`): 0 Off (default), 1 White to 15 Lavender (`LineColorText`, the line colors plus one, as Lowest Laser Lines stores them), stored as itself, so every value is a choice. The CPU's short hop and full hop lines in that color ([docs/POWERSHIELD-TRAINING.md](../docs/POWERSHIELD-TRAINING.md#cpu-hop-peak-lines)). An event row that the record's `powershield_preferences` leaves out (`POWERSHIELD_RECORD_ROWS`), as `escape_ic_preferences` leaves out Handoff Precision |
| 0 | 4-5 | Powershield Training: CPU Vulnerability (`TM_PS_CPU_VULN`, appended after CPU Hop Peak Lines, T11, no version bump): 0 Off (default), 1 On 0f, 2 On 4f, 3 On 8f (`TMPowershieldVulnerability`), stored as itself, so every value is a choice. The CPU's own reflected shots hit it, and it shines out of its hitstun and shoots again that many frames later ([docs/POWERSHIELD-TRAINING.md](../docs/POWERSHIELD-TRAINING.md#cpu-vulnerability)). Another row the record's `powershield_preferences` leaves out |
| 0 | 6-7 | Free |
| 1 | 0-3 | Powershield Training: Powershield Bubble (`TM_PS_BUBBLE`, appended after CPU Vulnerability, T11, no version bump): 0 Off, 1 White to 15 Lavender (`LineColorText`), 13 Gray the default (`TM_PS_BUBBLE_DEFAULT`), stored as its distance from Gray mod 16 (`ps_row_default`): stored 0 is Gray, 3 Off, 4 White, so the word's zeros read Gray, a record that doesn't own the word reads Gray, and every value is a choice. A color picked before Gray became the default (T11) was stored as itself, so it reads shifted until it's picked again. A dotted circle around your powershield's reflector ([docs/POWERSHIELD-TRAINING.md](../docs/POWERSHIELD-TRAINING.md#powershield-bubble)). Powershield Powershielded Laser's Powershield Bubble row reads and writes the same bits, so it's shared. Another row the record's `powershield_preferences` leaves out, and the first in byte 1 (`ps_row_byte`) |
| 1 | 4-7 | Free |
| 2-3 | all | Free |

- **Ownership.** Every migration to version 29, and every new record, zeroes all 4 bytes, so every setting in it reads as its default. Version 29 has every byte version 28 had, its colors and its flags, so migrating 28 changes only the version byte. Until a record migrates, the word's settings read as their defaults (`owns_globals()` says which records own the global flags word, which version 28 still does). A record this build can't read keeps the card's word untouched, and the session uses a private one.
- **A new setting** takes free bits here and needs no version bump: every record that owns the word has it zeroed. Store it so 0 is its default, and read and write it in `TMExtension_Read` and `TMExtension_Write` beside `global_ps_row` (an event row's byte is `ps_row_byte` and its bits `ps_row_shift` and `ps_row_mask`, as CPU Vulnerability's and Powershield Bubble's are).
- **Reset Records** keeps it, with the global flags, the colors and the record. An older build's Reset Records clears it, which turns CPU Hop Peak Lines and CPU Vulnerability Off and Powershield Bubble back to Gray, and its Event Select Screen reads slot 18 as Waveshine SDI's score, though that event never saved one.

## Global flags word (`0x1ABC..0x1ABF`)

Score slot 19, Slide-Off Training's until T11, which never wrote it. A `TYEX` record of version 28 or later (T11) owns it. Code: [src/settings_extension.c](../src/settings_extension.c) (`globals`).

| Byte | Bit | Setting |
| --- | --- | --- |
| 0 | 0 | Global: Threat Lines (Opps) (`TM_FLAG_THREAT_LINES`, T11; named Threat Lines (All) until (You) came), Off as 0. Every fighter's but human players' dash, hops and platform drop as lines on the floors they reach ([docs/THREAT-RANGE-LINES.md](../docs/THREAT-RANGE-LINES.md)) |
| 0 | 1 | Global: Threat Lines (You) (`TM_FLAG_THREAT_LINES_YOU`, T11, no version bump), Off as 0. The same lines for human players' fighters; both On draws everyone's |
| 0 | 2 | Escape ICs Grab: Escape DI (`TM_FLAG_ESCAPE_IC_DI`, T11, no version bump), Off as 0. An arrow on you while you're thrown, the way to hold the control stick for the DI that gets you away. An event's setting, here because the `TYEX` record had no bit left |
| 0 | 3 | Powershield Training and Powershield Powershielded Laser: Strict Powershield OSD (`TM_FLAG_STRICT_POWERSHIELD_OSD`, T11, no version bump), Off as 0. One row both events show and share: On colors Act out of Laser after a powershield by its frame from the powershield, Off by its (s) frame from a regular shield hit's 1f ([docs/POWERSHIELD-TRAINING.md](../docs/POWERSHIELD-TRAINING.md#act-out-of-laser)). Events' settings, here because the `TYEX` record had no bit left and Powershielded Laser saves nothing else |
| 0 | 4 | Global: Hitbox Trails Behind (`TM_FLAG_TRAILS_BEHIND`, T11, no version bump), Off as 0. Draws whichever global trail is on, core byte 10 bit 1 (Very Fast) or 2 (Instant), behind the fighters and items. Its own row, independent of those two and of See-Thru (`TYEX` word 80 bit 3), and kept while both trails are off. Here because the record had no bit left beside See-Thru |
| 0 | 5 | Global: Full Charge B Moves (`TM_FLAG_FULL_CHARGE`, T11, no version bump), Off as 0. Every charge move comes out fully charged, for every fighter and Kirby's copies ([DEVELOPMENT.md](../DEVELOPMENT.md#full-charge-b-moves-t11)). A gameplay On/Off like Infinite Shields (core byte 10 bit 5), here because the core byte has no bit left |
| 0 | 6 | Global: Hop Peak Lines (You) (`TM_FLAG_HOP_LINES_YOU`, T11, no version bump), Off as 0. Target Practice's and Grabs-ercise's Hop Peak Lines for every human player's fighter, in any match on the legal stages |
| 0 | 7 | Global: Up-B Overlay (You) (`TM_FLAG_UPB_OVERLAY_YOU`, T11, no version bump), Off as 0. Edgeguard's Player Up-B Overlay for every human player's fighter, at both ledges of the legal stages |
| 1 | 0-3 | Global: Double Jump Lines color (`TM_SETTING_LINE_COLOR`, `TM_LINE_DOUBLE_JUMP`, T11, no version bump): the OSD palette's White (0) to Lavender (14), `TM_COLOR_WHITE` + the value, stored as its distance from the default Red (1) mod 15, so 0 reads as Red. A stored 15 isn't a color and reads as Red. The Double Jump Height line's color, and the Threat Range Lines' run double jump's ([line colors](../docs/THREAT-RANGE-LINES.md#line-colors)) |
| 1 | 4-7 | Global: Dash Lines color (`TM_LINE_DASH`), the same way, default Teal (10; Cyan (5) until the defaults changed in T11, so a color picked before then reads shifted). The Threat Range Lines' dash |
| 2 | 0-3 | Global: Wavedash Lines color (`TM_LINE_WAVEDASH`), the same way, default Lavender (14; Magenta (6) before). The Threat Range Lines' wavedash |
| 2 | 4-7 | Global: Drop-Through Lines color (`TM_LINE_DROP`), the same way, default Blue (3; Green (2) before). The Threat Range Lines' platform drop |
| 3 | 0-1 | Escape ICs Grab: Handoff Precision (`TM_SETTING_ESCAPE_IC`, `TM_ESC_IC_PRECISION`, T11, no version bump): 0 Perfect (default), 1 Tight, 2 Human, 3 Sloppy, stored as itself, so every value is a choice. How late the Ice Climbers time Popo's down throw and each regrab. An event's setting, here because the `TYEX` record had no room for it; the event's other rows are word 76's and word 84's |
| 3 | 2 | Edgeguard Training: Camera's top bit (`TM_SETTING_EDGEGUARD`, `TM_EG_CAMERA`, T11, no version bump), its low bit word 56's bit 30 ([below](#bit-fields-in-the-words)). Stored 0 Normal (default), 1 Zoomed Out, 2 Half Zoomed Out, so a saved Zoomed Out keeps its 1; the menu lists Normal, Half Zoomed Out, Zoomed Out (`EG_CAMERA_STORED`, the mapping Up-B Sweetspot's Marth uses). A stored 3 reads as Normal. An event's setting, here because the `TYEX` record had no room for it; a record that doesn't own this word reads word 56's bit alone |
| 3 | 3-4 | Target Practice: Target Size (Single) (`TM_SETTING_TARGETS`, `TM_TARGETS_SIZE`, T11, no version bump): Tiny (0, default), Small (1) or Actual Size (2), stored as its distance from Tiny mod 3, so 0 reads as Tiny. A stored 3 isn't a size and reads as Tiny. How big the single targets are ([docs/TARGET-PRACTICE.md](../docs/TARGET-PRACTICE.md#target-sizes)). An event's setting, here because the `TYEX` record had no room for it; the event's other rows are words 80, 12 and 84's |
| 3 | 5-6 | Target Practice: Target Size (Combo) (`TM_TARGETS_COMBO_SIZE`, T11, no version bump): the same sizes, stored as their distance from Small, its default, mod 3, so 0 reads as Small and a stored 3 as Small. How big SH Double Lasers' pairs and FH Multi Lasers' combos are |
| 3 | 7 | Free |

The legend's other two rows, Full Hop Lines and Short Hop Lines, take no bits here: they're Target Practice's Full Hop and Short Hop Line Colors (word 84's bits 4-7 and 0-3), so the events' hop lines and the Threat Range Lines' hops are one color.

- **Ownership.** Every migration to version 28, and every new record, zeroes all 4 bytes, so every flag reads Off. Version 28 has every byte version 27 had, and its colors, so migrating 27 changes only the version byte. Until a record migrates, its flags read Off. A record this build can't read keeps the card's word untouched, and the session uses a private one.
- **A new flag** takes the next free bit of byte 0 and needs no version bump: every record that owns the word has it zeroed. Store it so 0 is its default, give it a `TM_FLAG_*` (append-only) in `TM_EXTENSION_FLAG`, and teach `global_bit` in `settings_extension.c` its bit, as Threat Lines (You) and Escape DI did. Global On/Offs come first, but an event's On/Off can go here when its own record has no room, as Escape DI's did. A bigger setting can take a nibble or more the same way, stored so 0 reads as its default, as the line colors did (`line_byte` and `line_shift`), and Escape ICs Grab's Handoff Precision (`global_precision`), an event row that `TMEscapeICPreference` appends but the record's `escape_ic_preferences` leaves out.
- **Reset Records** keeps it, with the second global word, the colors and the record. An older build's Reset Records clears it, which turns every flag Off, and its Event Select Screen reads slot 19 as Slide-Off Training's score, though that event never saved one.

## Event name colors (`0x1AC0..0x1ADF`)

Score slots 20..27, owned by a `TYEX` record of version 27 or later (T11). Code: [src/settings_extension.c](../src/settings_extension.c) (`event_color`), [src/events.c](../src/events.c) (`Events_ColorSlot`, `Events_NameColor`).

- **Layout.** 64 nibbles, one per color slot, low nibble first: slot N is byte N / 2's low nibble for an even N, its high nibble for an odd one. 0 is Default, the Event Select Screen's own colors (white, gray, cyan or muted cyan by what Tyro changed). 1..15 is the OSD palette's color of that number, White to Lavender (`OSD_PaletteColor`), so every value is a choice and none needs repairing.
- **Slots.** An event's slot is its place in `EventColor_Slots` in [src/events.c](../src/events.c), never its place on a page. The first 39 are the categorized pages' order when the colors were added; a new event appends the next one. Powershield Powershielded Laser (T11) took slot 39. 64 is as many events as All Events' 6-bit cursor reaches, so every event that can be added already has room. 24 are free.
- **Ownership.** Every migration to version 27, and every new record, zeroes all 32 bytes. Version 27 has every byte version 26 had, so migrating 26 changes only the version byte. Until a record migrates, its colors read Default. A record this build can't read keeps the card's colors untouched, and the session uses private ones.
- **Settings.** `TM_SETTING_EVENT_COLOR` (field 57) takes an event's index on the page shown, as `TM_SETTING_EVENT_HOME` does, and finds its slot, so the same color shows on its own page and All Events. `TM_SETTING_EVENT_COLOR_SLOT` (58) is the codec's field, by slot, and `TM_SETTING_EVENT_NAME_COLOR` (59) is runtime-only, the RGBA the screen draws a name in.
- **Reset Records** keeps them, with the record. An older build's Reset Records clears them, and its Event Select Screen reads slots 20..27 as scores for the events that used to own them, though none of those ever saves one.

## `TYEX` extension record (`0x1AE0..0x1B3B`)

Tyro's own versioned record. Code: [src/settings_extension.c](../src/settings_extension.c). Byte numbers are relative to `0x1AE0`. Multi-byte words are little-endian, and "word N" means the 4 bytes starting at byte N.

### Byte layout

| Bytes | Owner | Contents | Free inside |
| --- | --- | --- | --- |
| 0..7 | Header | `TYEX`, version (28), payload size (84), marker `A5 5A` | — |
| 8 | Global OSDs / overlays / gameplay | bits 0-2 A-Smash Release color, bit 3 Randall Overlay, bits 4-6 Act OoAttack color, bit 7 Don't Reset Timers (T8, no version bump: every record zeroed byte 8 and nothing ever set bit 7) | — |
| 9..11 | Techchase, Under Fire | word 9 bits 0-23, fully used (table below). Bit 15 (byte 10 bit 7) is Player Distance's top bit since T10, and bit 14 CPU Followup Action's low bit | — |
| 12..15 | Ledgechase, Under Fire, Low Laser, Target Practice, Edgeguard | word 12 (table below) | — |
| 16..19 | Powershield, Ledgechase | word 16, fully used | — |
| 20..23 | Reversal, Attack on Shield, Under Fire, Side-B Sweetspot, Blast Zone Overlay, Edgeguard Side, 2v1 Grab Punish | word 20, fully used (Side-B Sweetspot's Marth is word 72 bit 31) | — |
| 24..34 | Global OSD colors, Ledgegrab Speedrun, 2v1 Grab Punish | one 4-bit "extra color" nibble per OSD category (21 categories): 0 = use the core 3-bit color, 1..8 = Orange..Lavender. Byte 34 bits 4-5 are Ledgegrab Speedrun's Reset Speed (T9), stored as an offset from the default: 0 Short, 1 Linger, 2 Instant, and an invalid 3 reads as Short. Byte 34 bits 6-7 are the top bits of Grab Punish's Enemy Percent and Teammate Percent (T9). No version bump: every migration to version 15 zeroed this nibble and the color code keeps it. Read only from version 15 on, and Grab Punish's only from version 20 on | — |
| 35 | Low Laser Puff Practice, 2v1 Grab Punish | bits 0-3 Puff position, bits 4-6 Puff height, bit 7 the top bit of Grab Punish's CPU Mashing (T9, no version bump: nothing else ever wrote it) | — |
| 36..49 | Fixed Grid OSD positions, Eggs-ercise | 22 × 5-bit cells (21 OSDs + JC Shine): 0 = Auto, 1..30 = grid cell. Byte 49 bits 6-7 are Eggs Under Platforms and Eggs In The Air (T9), Off by default. No version bump: every migration to version 16 zeroed them and the grid cells keep them. Read only from version 17 on, like the Egg Counter Position | — |
| 50 | Character select, 2v1 Grab Punish | bits 0-2 **Player costume** (0..5), bits 5-7 the low bits of Teammate Percent (T9): 0% to 200% in steps of 20, default 0%, with its top bit in byte 34 bit 7. No version bump, for the same reason as the Egg Counter Position below. Bits 3-4 are Techchase's **Player Side** (T10): 0 Left (default), 1 Right, 2 Random, and an invalid 3 repairs to Left. No version bump: every costume write stored 0..5 and every repair cleared the low 5 bits, so they're clear in every record that owns the byte. Read only from version 17 on. Since T10 the costume is read and repaired through the low 3 bits (5 before) | — |
| 51 | Character select, Eggs-ercise, Grabs-ercise | bits 0-2 **CPU costume** (0..5), bits 3-4 Grabs-ercise Standing CPU (T10): T10's three choices stored as their distance from Random, the default (0 Random, 1 Stand, 2 Shield), and 3 Spotdodge (T11, appended, no version bump: older builds read the 3 as Random), with no version bump, since these bits are clear in every record that owns the byte (below), and read only from version 22 records on, like the rest of Grabs-ercise. Bits 5-7 Eggs-ercise Egg Counter Position (T9): 0 Top Left (default), 1 Top Right, 2 Bottom Left, 3 Bottom Right, 4 Under Timer. No version bump: a costume is at most 5 and a higher byte always repaired to 0, so these bits are clear in every record that owns the byte. Read only from records that do (version 17 on). The costume is read and repaired through the low 3 bits (5 before T10), so a damaged costume still repairs to Default and keeps the position and bits 3-4 | — |
| 52..63 | Edgeguard, Up-B Sweetspot | words 52, 56 and 60 (tables below) | — |
| 64..67 | Edgeguard | word 64: recovery options of the later CPUs (table below) | — |
| 68..71 | 2v1 Grab Punish, Up-B Sweetspot, Edgeguard (Fox's and Falco's side-B rows, Knockback Distance) | word 68 (table below) | — |
| 72..75 | Grab Punish's team select, Edgeguard's newer recovery rows, Passing Practice CPU Partner, Up-B Sweetspot, Side-B Sweetspot | word 72 (table below) | — |
| 76..79 | Escape Samus Up-B, Escape ICs Grab, Grabs-ercise | word 76 (table below) | — |
| 80..83 | Powershield, Global hitbox trails, Techchase, Invincibility Stoplight, Grabs-ercise, Disable Dev Debug Menu, Target Practice, Randall Timer Minimap, All Events, Up-B Sweetspot, Grab Punish | word 80 (table below) | — |
| 84..87 | Target Practice, Escape ICs Grab, Grabs-ercise, Powershield, Grab Punish | word 84: the Hop Peak Lines' colors, Target Pointers, Lowest Laser Lines, the Handoff, the DI rows and Late Frames OSD, Samus Pattern and Mash Out Release (table below) | — |
| 88..91 | Grabs-ercise, Passing Practice Co-op, Powershield | word 88, score slot 50 until version 26: CPU Percent Min and Max, Passing Practice Co-op's own rows, and Powershield's Laser Pattern and Laser Height's top bit (table below) | — |

Free bits inside the record: words 72 and 76 are full (in T10, Side-B Sweetspot's Marth took word 72 bit 31, Grabs-ercise took word 76 bits 16-30, and Escape Samus's Goal took 31), and word 80 is full too. Powershield's Falco Position (T11) took bits 0-2 of the 4 that version 26 freed, and the global hitbox trails' Translucent (T11) the last, bit 3. Techchase took word 9 bit 15, byte 50 bits 3-4 and word 80 bits 4-5 in T10, the Invincibility Stoplight word 80 bit 6, Grabs-ercise byte 51 bits 3-4 and word 80 bits 7-8, Disable Dev Debug Menu word 80 bit 9, Target Practice word 80 bits 10-19, the Randall Timer Minimap word 80 bit 20, All Events (Alphabetized) word 80 bits 21-27, Up-B Sweetspot's Landing Line word 80 bit 28, and Target Practice's Hop Peak Lines and Double Jump Height word 80 bits 29 and 30, and Grab Punish's Mash Out Release (T11) bit 31, its top bit. Word 12's six retired bits held the Ledgechase preset and action in versions 2..8, and could still hold them in a record that came up from there, until version 24 zeroed them in every migration. Target Practice's FH Multi Lasers took bits 6-8, Low Laser Puff Practice's Lowest Laser Lines bit 15 and Edgeguard's Up-B Overlays bits 16-17, so word 12 is full. Version 25 appended word 84 for Target Practice's line colors, which take bits 0-7, Target Pointers took bit 8, Lowest Laser Lines bits 9-12, Escape ICs Grab's Handoff (T11) bits 13-15, Grabs-ercise's DI rows and Late Frames OSD (T11) bits 16-28 and Powershield's Samus Pattern (T11) bits 29-30 and Grab Punish's Mash Out Release (T11) bit 31 with no version bump, so word 84 is full. Version 26 appended word 88 for Grabs-ercise's CPU Percent Min and Max, which take bits 0-17, and Passing Practice Co-op (T11) took bits 18-27 and Powershield (T11) bits 28-31 with no version bump, so word 88 is full.

### Bit fields in the words

**Word 9: Techchase, Under Fire**

| Bits | Setting |
| --- | --- |
| 0-3 | Preset |
| 4 | Reaction OSD |
| 5 | Timing OSD |
| 6-7 | Reset |
| 8-9 | Invisibility |
| 10-11 | Camera |
| 12-13 | Location |
| 14 | CPU Followup Action, low bit (T10; it was Spotdodge Punish's Off/On bit, so a saved Off or On reads as None or Spotdodge). The high bits are word 80 bits 4-5 |
| 15 | Distance's top bit (T10), so Random is 4. No version bump: no version ever wrote this bit, so saved distances keep their meaning; migrating a version 1 record clears it |
| 16-18 | CPU invincibility color |
| 19-20 | Height |
| 21-22 | Distance, low bits: 0 Right Next To, 1 Close, 2 Medium, 3 Past Tech Roll, 4 Random (T10, with bit 15). A stored 5-7 repairs to Right Next To |
| 23 | Under Fire: Remove Fleshy Pillars (T9). No version bump: every record started with it zero and migrations only keep it |

**Word 12: Ledgechase, Under Fire, Low Laser, Target Practice, Edgeguard** (fully used)

Bits 6-8 and 15-17 held Ledgechase's preset and action in versions 2-8. Version 9 moved both, and their migrations copied the old values out but never cleared them, so a record that came up from those versions can still hold them. Every migration to version 24 zeroes all six, after the version 2-8 migration has read them, so in a version 24 record they read 0. Target Practice's FH Multi Lasers took bits 6-8 that way, Low Laser Puff Practice's Lowest Laser Lines bit 15, and Edgeguard's Up-B Overlays bits 16-17, each with no version bump since its stored 0 is its default. Only a version 24 or later record owns them. Migrating version 24 to 25 leaves them alone, so all of them carry over.

| Bits | Setting |
| --- | --- |
| 0-1 | Ledgechase side |
| 2 | Ledgechase CPU 100% |
| 3-5 | Ledgechase player percent |
| 6-8 | Target Practice: FH Multi Lasers (T10, version 24, `TM_TARGETS_FULL_HOP`): 0 Off (default), 1 All Combos, 2 Hi-Hi-Low, 3 High-MedHigh, 4 High-Low (Peak-Low until High-Low replaced it), 5 High-Medium. 6 was High-Lowest: nothing writes it now, and it reads as High-Low. A stored 7 reads as Off. The menu lists High-Medium before High-Low (`FullHopToSaved` in `src/targets.c`). Version 2-8's old preset until version 24 zeroed them; older records read Off |
| 9-11 | Ledgechase distance |
| 12-14 | Ledgechase CPU invincibility color |
| 15 | Low Laser: Lowest Laser Lines (T10, `TM_LOW_LASER_LOW_LINE`, no version bump): 0 Off (default), 1 On. Version 2-8's old action until version 24 zeroed it; older records read Off |
| 16 | Edgeguard: Player Up-B Overlay (T10, `TM_EG_UPB_OVERLAY_PLAYER`, no version bump): 0 Off (default), 1 On. Version 2-8's old action until version 24 zeroed it; older records read Off |
| 17 | Edgeguard: CPU Up-B Overlay (T10, `TM_EG_UPB_OVERLAY_CPU`), the same way |
| 18 | Under Fire: disable attack particles |
| 19 | Under Fire: score is a refresh count (format marker) |
| 20 | Low Laser: event OSDs |
| 21 | Low Laser: suppress global OSDs |
| 22-23 | Ledgechase entry |
| 24-29 | Ledgechase CPU action |
| 30-31 | Ledgechase hop height |

**Word 16: Powershield, Ledgechase**

Powershield's Samus Pattern (T11) had no room here: it's word 84's bits 29-30 (below), and so did its Laser Pattern and Falco Position (T11), words 88 and 80, and its CPU Hop Peak Lines, CPU Vulnerability and Powershield Bubble (T11), the [second global word's](#second-global-word-0x1ab80x1abb) byte 0's bits 0-3 and 4-5 and byte 1's bits 0-3. Its height (bits 14-16) is Falco's Laser Height or Samus's Missile Height, whichever CPU you pick. Since T11 it's a range, Min and Max (`TMPowershieldHeight`): 0 Very Low to High (Random's old value), 1-4 one height (Very Low, Low, Mid, High, as before), and the other ranges 5-9 (Very Low-Low, Very Low-Mid, Low-Mid, Low-High, Mid-High), whose top bit is word 88's bit 31. Every record that owns word 16 stored 0-4, so they keep their meaning; only a version 26 or later record owns the top bit, and an older one reads the low bits alone. A stored 10-15 isn't a range and is repaired to 0. An older T11 build reads 5-7 as invalid (Random) and 8-9 as Random and Very Low.

| Bits | Setting |
| --- | --- |
| 0-1 | Powershield fire speed |
| 2-7 | Powershield delay min |
| 8-13 | Powershield delay max |
| 14-16 | Powershield height: Laser (Missile) Height's range, low bits |
| 17 | Powershield direction |
| 18-19 | Powershield movement |
| 20 | Powershield Nana |
| 21 | Powershield OSDs |
| 22 | Powershield suppress global OSDs |
| 23 | Powershield overlay |
| 24-27 | Ledgechase preset |
| 28-31 | Ledgechase aerial attack |

**Word 20: Reversal, Attack on Shield, Under Fire, Side-B Sweetspot, Blast Zone Overlay, Edgeguard Side, 2v1 Grab Punish**

| Bits | Setting |
| --- | --- |
| 0-3, 20 | Reversal attack (bit 20 is the 5th bit) |
| 4-5 | Reversal distance |
| 6 | Reversal player facing |
| 7 | Reversal CPU facing |
| 8 | Reversal position (ground / platform) |
| 9-12 | Attack on Shield action |
| 13-15 | Attack on Shield hits |
| 16 | Attack on Shield infinite shield |
| 17-18 | Attack on Shield distance |
| 19 | Attack on Shield shield DI |
| 21 | Under Fire: Lava Overlay (no version bump: every record that owns word 20 zeroed it) |
| 22 | Side-B Sweetspot: Double-Jump Height Indicator (no version bump, same reason) |
| 23 | Blast Zone Overlay, a global flag (T8, no version bump, same reason) |
| 24-25 | Edgeguard Side (T8): 0 Random (default), 1 Left, 2 Right. No version bump. Migrations keep this padding as it was, so only choosing a Side writes it, and an invalid 3 reads as Random. Read only from records that own the Edgeguard words |
| 26 | Side-B Sweetspot: Success Criteria (T9): 0 Sweetspot (default), 1 Sweetspot + Ledgedash. No version bump: every record that owns word 20 zeroed it and nothing else ever wrote it |
| 27-29 | Side-B Sweetspot: Knockback (T9): 0 Random (default), 1..6 the presets (Above, Close to Below, Far), 7 Random Preset. No version bump, same reason |
| 30-31 | 2v1 Grab Punish: the enemy's team in your last match (T9): 0 Red, 1 Blue, 2 Green. No version bump. Like Edgeguard Side, migrations keep this padding, so only a match writes it, and an invalid 3 reads as Red. The character select moves the enemy off your team if they match, so a fresh save is Red vs Blue |

**Word 52: Edgeguard Custom Knockback** (fully used)

| Bits | Setting |
| --- | --- |
| 0-8 | Knockback min (0..300, default 100) |
| 9-17 | Knockback max (0..300, default 120) |
| 18-24 | Angle min (0..90, default 45) |
| 25-31 | Angle max (0..90, default 60) |

**Word 56: Edgeguard percents**

| Bits | Setting |
| --- | --- |
| 0-9 | Player percent (0..998, default 0) |
| 10-19 | CPU percent min (0..999, default 50) |
| 20-29 | CPU percent max (0..999, default 80) |
| 30 | Camera (T8): 0 Normal (default), 1 Zoomed Out. Every record that owned word 56 had this bit clear, so older saves read as Normal with no version bump. Half Zoomed Out (T11) is stored as 2, its top bit the [global flags word's](#global-flags-word-0x1abc0x1abf) byte 3 bit 2 |
| 31 | Up-B Sweetspot: Marth's top bit (T9), see word 68. No version bump: nothing else ever wrote it, so it's clear in every record |

**Word 60: Edgeguard Knockback Height, recovery options and Player Position** (fully used)

Each recovery mask has one bit per row of that CPU's Recovery Options menu, in row order ([src/recovery.c](../src/recovery.c)). Defaults match the menu's defaults.

| Bits | Setting |
| --- | --- |
| 0-2 | Knockback Height (T9): 0 Random, 1 Very High, 2 High, 3 Level, 4 Low, 5 Very Low, 6 Custom. While word 68's Knockback Distance is still 0, this field is the Hit Strength it replaced (0 Weak, 1 Normal, 2 Hard, 3 Shallow, 4 Custom, default Normal), which `LoadKnockback` converts ([the knockback notes](EDGEGUARD-KNOCKBACK.md)) |
| 3-8 | Fox recovery, first six bits (default Firefox Low). Since T9 these are Firefox Low, Mid and High (rows 1-3), Double Jump (row 5), Illusion Instant (row 7, the old Illusion bit), then Fast Fall (row 6); the other side-B rows are in word 68, and Firefox To Ledge (row 4) in word 72 |
| 9-14 | Falco recovery, first six bits (default Firebird Low), laid out like Fox's |
| 15-20 | Sheik recovery (6 rows, default the three Vanish rows) |
| 21-25 | Captain Falcon recovery (5 rows, default Falcon Dive + Drift Back) |
| 26-29 | Marth recovery (4 rows, default Dolphin Slash Early + Double Jump) |
| 30-31 | Player Position (T7), stored as an offset from Close: 0 Close (default), 1 Halfway, 2 Mid Stage, 3 At Ledge. Every record that owned word 60 had these bits clear, so older saves read as Close with no version bump. |

**Word 64: recovery options of the later Edgeguard CPUs** (fully used)

Same layout as word 60's masks. These CPUs' recoveries are described in [the Edgeguard notes](EDGEGUARD-NEW-CHARACTERS.md).

| Bits | Setting |
| --- | --- |
| 0-4 | Yoshi (5 rows, default Jump High + Jump Low + Air Dodge to Ledge) |
| 5-9 | Peach (5 rows, default Float to Stage + Float Low + Parasol) |
| 10-14 | Luigi's first five rows, Fast Mashing in bit 14 though it's now the last row (default Double Jump + Cyclone + Green Missile); Up B Sweetspot and Backflip Jump Sweetspot are in word 72 |
| 15-19 | Dr. Mario (5 rows, default Double Jump + Dr. Tornado) |
| 20-22 | Ice Climbers (3 rows, default Belay + Squall Hammer) |
| 23-26 | Jigglypuff (4 rows, all on) |
| 27-31 | Samus (5 rows, all on but Screw Attack High) |

**Word 68: 2v1 Grab Punish, Up-B Sweetspot and Edgeguard** (T9, version 20)

Migrating to version 20 zeroes this word and then writes the defaults, so the spare bits are zero in every record that owns it. Any event can grow into its spare bits with no version bump if the new setting's default is 0, which is how Edgeguard took bits 19-31. Version 19 and older records read the defaults.

| Bits | Setting |
| --- | --- |
| 0-2 | Grab Punish: Grab Location (8 choices, default Random) |
| 3-5 | Grab Punish: Your Location (8 choices, default Random) |
| 6-8 | Grab Punish: Enemy Percent, low bits (0% to 200% in steps of 20, default 60%), with its top bit in byte 34 bit 6 |
| 9-10 | Grab Punish: CPU Mashing, low bits (No / Light / Medium / Heavy / Extreme / Inhuman: 0, 10, 20, 30, 40, 50 inputs a second, default Medium), with its top bit in byte 35 bit 7. T10 renamed 4 from Very Heavy (60 a second) to Extreme and slowed Inhuman from 120 to 50, with no version bump: each saved value keeps its name. The default was Light before T10, and records that already hold Light keep it. Grabs-ercise's CPU Mashing (T11) reads and writes this same value, so it has no bits of its own and a change in either event shows in both |
| 11-12 | Grab Punish: Teammate Facing (Random / Toward You / Away From You, default Random) |
| 13 | Grab Punish: Release Hit = Success, stored inverted: 0 On (default), 1 Off, so a save that never touched it reads On |
| 14-15 | Grab Punish: your team in your last match (T9): 0 Red (default), 1 Blue, 2 Green. These are this event's own, apart from the normal costumes in bytes 50-51. Its Mash Out Release (T11) had no room here: it's word 84 bit 31, with its top bit word 80 bit 31 |
| 16 | Up-B Sweetspot: Enable Line Guides (default On) |
| 17 | Up-B Sweetspot: Marth's low bit, with its top bit in word 56 bit 31. Stored 0 Forward Smash (default), 1 Off, 2 Down Tilt, so a save from when this row was Tipper / Off keeps its meaning. The menu order is Forward Smash, Down Tilt, Off |
| 18 | Up-B Sweetspot: Camera (Normal / Zoomed Out, default Normal). Its B0XX Angles (T10) is word 72 bit 28, and its Landing Line (T10) word 80 bit 28 |
| 19-23 | Edgeguard: Fox's side-B rows 8-12 (Ledge Sweetspot, To Ledge, To Main Stage, To Side Plat, Shortest Shorten), default all off |
| 24-28 | Edgeguard: Falco's side-B rows 8-12, the same way |
| 29-31 | Edgeguard: Knockback Distance plus 1: 1 Random, 2 Close, 3 Near, 4 Medium, 5 Far. 0 means no choice saved yet, so word 60 bits 0-2 still hold Hit Strength |

**Word 72: Grab Punish's team select, Edgeguard's newer recovery rows, Passing Practice CPU Partner, Up-B Sweetspot and Side-B Sweetspot** (T9, version 21)

Every migration to version 21 zeroes this word, so its spare bits are zero in every record that owns it, and any event can grow into them with no version bump if the new setting's default is 0. Version 20 and older records read no character saved.

| Bits | Setting |
| --- | --- |
| 0-4 | P3's last character: 0 none yet (Fox), otherwise the external ID + 1, so Zelda and Sheik are told apart |
| 5-9 | P4's, the same way |
| 10 | Edgeguard: Firefox To Ledge, default off. No version bump |
| 11 | Edgeguard: Firebird To Ledge, the same way |
| 12-13 | Edgeguard: Luigi's Up B Sweetspot and Backflip Jump Sweetspot, default off, the same way |
| 14-16 | Passing Practice CPU Partner (T10): Teammate Aerial (Neutral / Forward / Back / Up / Down Air, default Back Air). No version bump |
| 17-21 | Passing Practice CPU Partner: Enemy Percent (0% to 200% in steps of 10, default 40%) |
| 22 | Passing Practice CPU Partner: Percent Mode (Frozen % / Rising %, default Frozen %) |
| 23-25 | Passing Practice CPU Partner: Distance (Very Close / Close / Medium / Far / Very Far, default Medium) |
| 26-27 | Passing Practice CPU Partner: Your Side (Left / Right / Random, default Left) |
| 28 | Up-B Sweetspot (T10): B0XX Angles, default Off. No version bump. Its other rows are in word 68 (and Landing Line in word 80 bit 28); the menu lists it second, as `TMUpBSweetspotPreference` does |
| 29 | Passing Practice CPU Partner (T10): Reset If Hitstun Ends (Off / On, default Off). It's fourth in the menu, and `TMPassingPreference` follows the menu |
| 30 | Passing Practice CPU Partner (T10): Your Facing (Toward / Away from your teammate, default Toward), last in the menu |
| 31 | Side-B Sweetspot (T10): Marth (Down Tilt / Off, default Down Tilt, stored as 0). No version bump. Its other rows are in word 20 |

Passing Practice CPU Partner stores each row as its distance from its default, `(value + count - default) % count`, so the zeros every record has there read as the defaults. A stored value past the row's choices reads as invalid and is repaired to the default. Version 20 and older records read the defaults. Its Session Best and Previous counts are RAM-only (below).

P1 and P2 use the normal saved characters (core bytes 6 and 37), which already tell Zelda and Sheik apart.

**Word 76: Escape Samus Up-B, Escape ICs Grab and Grabs-ercise** (T10, version 22)

Every migration to version 22 zeroes this word, and each row is stored as its distance from its default, `(value + count - default) % count`, the way Passing Practice CPU Partner's are, so those zeros read as the defaults. A stored value past a row's choices reads as invalid and is repaired to the default. Version 21 and older records read the defaults.

| Bits | Setting |
| --- | --- |
| 0-1 | Escape Samus Up-B: Your Position (Ground / Air / Random, default Ground) |
| 2-3 | Escape Samus Up-B: Distance (On Top Of / Side / Far Side / Random, default Side) |
| 4-5 | Escape Samus Up-B: Samus Side (Random / Left / Right, default Random) |
| 6-10 | Escape Samus Up-B: Your Percent (0% to 200% in steps of 10, default 0%) |
| 11-15 | Escape ICs Grab: Your Percent (0% to 200% in steps of 10, default 0%) |
| 16-21 | Grabs-ercise (T10): timed best, 0 (none yet) to 63. No version bump, like the rest of Grabs-ercise's bits: every migration to 22 zeroed them. Saved here rather than in a score slot, so Reset Records doesn't clear it |
| 22 | Grabs-ercise: Success Criteria (Throw / Hit, default Throw). The best's top bit until it went to 6 bits, before T10 shipped |
| 23 | Grabs-ercise: Free Practice (Off / On, default Off, so timed runs) |
| 24-27 | Grabs-ercise: Full Speed Walk, Full Speed Run, Traveling Dash Dance (was Full Speed Dash, then Dash Dance), Rolling (default On, stored inverted as each row's distance from its default). The event turns them all back on if a save has every one off |
| 28 | Grabs-ercise: Fighter Collision (default Off) |
| 29-30 | Grabs-ercise: Full Dash Dance and Half Dash Dance (default On, stored inverted like the other movements). They sit between Traveling Dash Dance and Rolling in the menu, so `TMGrabercisePreference` follows the menu and each row's bits are its own |
| 31 | Escape Samus Up-B: Goal (Escape / Punish, default Escape, stored as 0). Added after version 22 with no bump: every migration to 22 zeroed it |

Escape ICs Grab's Handoff (T11) had no room left here: it's word 84's bits 13-15 (below), and so did Grabs-ercise's DI rows and Late Frames OSD (T11), word 84's bits 16-28. Its Escape DI (T11) found none in word 84 either, so it's the [global flags word's](#global-flags-word-0x1abc0x1abf) byte 0 bit 2, and its Handoff Precision (T11) that word's byte 3 bits 0-1.

**Word 80: Grabs-ercise, Global hitbox trails, Techchase, Invincibility Stoplight, Disable Dev Debug Menu, Target Practice, Randall Timer Minimap, All Events, Up-B Sweetspot, Grab Punish** (T10, version 23)

Every migration to version 23 zeroes this word, and rows are stored as their distance from their default, like word 76's, so those zeros read as the defaults. Grabs-ercise's CPU Percent was bits 0-3 until version 26 moved it to word 88, and Powershield's Falco Position (T11) took bits 0-2 and the global hitbox trails' Translucent (T11) bit 3. Techchase's CPU Followup Action took bits 4-5 that way, the Invincibility Stoplight bit 6, Grabs-ercise's CPU Movement bits 7-8, Disable Dev Debug Menu bit 9, Target Practice bits 10-19, the Randall Timer Minimap bit 20, All Events bits 21-27, Up-B Sweetspot's Landing Line bit 28, Target Practice's Hop Peak Lines bit 29 and Double Jump Height bit 30, and Grab Punish's Mash Out Release's top bit 31, so the word is full. Version 22 and older records read the defaults (for the followup, word 9's bit alone).

| Bits | Setting |
| --- | --- |
| 0-2 | Powershield Training: Falco Position (`TM_PS_POSITION`, T11, no version bump, appended to `TMPowershieldPreference`): 0 Right (default), 1 Far Right, 2 Center Right, 3 Center, 4 Center Left, 5 Right Plat, 6 Top Plat, 7 Left Plat, named as Direction Right places them, stored as itself; the menu lists the ground ones from Far Right. The platform ones are Falco Location's Platforms, which has no bits of its own. Every value is a choice. Grabs-ercise's CPU Percent until version 26, which every migration to 26 zeroes, so only a version 26 record owns them; older records read Right |
| 3 | Hitbox Trails See-Thru (`TM_FLAG_TRAILS_TRANSLUCENT`, T11, no version bump), 0 Off (default): draws whichever global trail is on, core byte 10 bit 1 (Very Fast) or 2 (Instant), translucent. Its own row, independent of those two, and kept while both are off. Earlier T11 builds wrote the same bit for their Translucent Very Fast and Instant rows, which kept their on/off in those core bits, so their saves read the same. CPU Percent's top bit until version 26, which every migration to 26 zeroes, so only a version 26 record owns it; older records read Off, and an older build reads the trails as opaque |
| 4-5 | Techchase: CPU Followup Action's high bits (T10, no version bump), above word 9 bit 14: 0 None (default), 1 Spotdodge, 2 Roll Away, 3 Roll In, 4 Shine, 5 Random. A stored 6 or 7 repairs to None. Older records read word 9's bit alone |
| 6 | Global: Invincibility Stoplight (`TM_FLAG_INVINCIBILITY_ENDING`, T10, no version bump; Off is 0). Older records read Off |
| 7-8 | Grabs-ercise: CPU Movement (T10, no version bump): 0 Random (default), 1 Still Only, 2 Moving Only. A stored 3 isn't a choice and reads as Random. Older records read Random |
| 9 | Global: Disable Dev Debug Menu (`TM_FLAG_DEBUG_CONSOLE_OFF`, T10, no version bump; Off is 0). L/R + Z never opens the development builds' console. Older records read Off |
| 10-17 | Target Practice (T10, no version bump): timed best, 0 (none yet) to 255, stored as itself. Saved here rather than in a score slot, so Reset Records doesn't clear it. Older records read 0 |
| 18 | Target Practice: Free Practice (Off / On, default Off, so timed runs). Older records read Off |
| 19 | Target Practice: SH Double Lasers (Off / On, default Off). Free Practice only, and only for Fox. Older records read Off |
| 20 | Global: Randall Timer Minimap (`TM_FLAG_RANDALL_TIMER`, T10, no version bump; Off is 0). On Yoshi's Story, a map of Randall's loop runs through the match timer, with an arrow where Randall is. Older records read Off |
| 21 | Event Select: All Events (Alphabetized) is the page shown (`TM_SETTING_EVENT_LIST` row 0, T10, no version bump; 0 is a categorized page, byte 5's). Read and written through `TM_SETTING_EVENT_PAGE` as page 4. Older records read 0 |
| 22-27 | Event Select: All Events' selected event, 0 to 63 (`TM_SETTING_EVENT_LIST` row 1, T10, no version bump). `TM_SETTING_EVENT_SELECTION` reads and writes it while All Events is shown, so each list keeps its own place. Older records read 0, the top |
| 28 | Up-B Sweetspot: Landing Line (Off / On, default Off; T10, no version bump, `TM_UPB_LANDING`, appended to `TMUpBSweetspotPreference` though the menu lists it third). Fox and Falco only. Older records read Off |
| 29 | Target Practice: Hop Peak Lines (Off / On, default Off; T10, no version bump, `TM_TARGETS_LINES`, appended to `TMTargetsPreference` though the menu lists it after SH Double Lasers). Older records read Off. Grabs-ercise's Jump Lines submenu (T11) reads and writes this row too |
| 30 | Target Practice: Double Jump Height (Off / On, default Off; T10, no version bump, `TM_TARGETS_DOUBLE_JUMP`, appended to `TMTargetsPreference` after FH Multi Lasers, though the menu lists it after Hop Peak Lines). Owned like bit 29: only a version 23 or later record, so older records read Off. Grabs-ercise's Jump Lines share it too |
| 31 | Grab Punish Practice: Mash Out Release's top bit (T11, `GP_MASH_RELEASE_TOP_BIT`, no version bump: no record ever wrote it), see word 84 bit 31. Versions 23 and 24 own this word but not word 84, and read Ground |

Both events' totals and session bests are RAM-only (below).

**Word 84: Target Practice's line colors, Target Pointers and Lowest Laser Lines, Escape ICs Grab's Handoff, Grabs-ercise's DI rows and Late Frames OSD, Powershield's Samus Pattern, and Grab Punish's Mash Out Release** (T10, version 25)

The 4 bytes before slot 50, appended by version 25. Every migration to 25 zeroes the word, and each color is stored as its distance from its default, `(value + 15 - default) % 15`, the way Passing Practice CPU Partner's rows are, so those zeros read as the defaults. Target Pointers took bit 8 that way with no version bump, Lowest Laser Lines bits 9-12, Off stored as 0, and in T11 Escape ICs Grab's Handoff bits 13-15 and Grabs-ercise's CPU DI bits 16-17 and 19, each with None stored as 0, Grabs-ercise's Late Frames OSD bit 18, On stored as 0, its Smash DI Amount, Smash DI Direction and ASDI bits 20-28, each with its default stored as 0, and Powershield's Samus Pattern bits 29-30, Short Hop stored as 0. Bit 31 can take a setting whose stored 0 is its default with no version bump. Version 24 and older records read the defaults.

| Bits | Setting |
| --- | --- |
| 0-3 | Target Practice: Short Hop Line Color (`TM_TARGETS_SH_COLOR`): the OSD palette's White (0) to Lavender (14), `TM_COLOR_WHITE` + the value; default Sky Blue (13), stored as 0. A stored 15 isn't a color and reads as Sky Blue. The default was Orange (7) until T11, so a T10 save's picked color reads as the same distance from Sky Blue, a different color, until it's picked again. Since T11 it's also the global Short Hop Lines color (`TM_SETTING_LINE_COLOR`, `TM_LINE_SHORT_HOP`), and bits 4-7 the global Full Hop Lines color |
| 4-7 | Target Practice: Full Hop Line Color (`TM_TARGETS_FH_COLOR`), the same way; default Gray (12; Teal (10) until T11), stored as 0. Both colors are Grabs-ercise's Jump Lines' too (T11) |
| 8 | Target Practice: Target Pointers (`TM_TARGETS_POINTERS`, appended after the colors, no version bump): On (default) or Off, stored as its distance from On, so 0 is On and 1 Off. Older records read On |
| 9-12 | Target Practice: Lowest Laser Lines (`TM_TARGETS_LOW_LINE`, appended after Target Pointers, no version bump, though the menu lists it after the hop colors): 0 Off (default), else the line color plus one, White (1) to Lavender (15), stored as itself. The 16 values fill the bits. Older records read Off |
| 13-15 | Escape ICs Grab: Handoff (`TM_ESC_IC_HANDOFF`, T11, no version bump, appended to `TMEscapeICPreference`; its other row is word 76's): 0 None (default), 1 Down Throw, stored as itself. A stored 2 to 7 isn't a choice yet: the repair pass sets it back to None, as it does word 76's rows, so a later handoff can take the next value with no migration. Older records read None |
| 16-17 | Grabs-ercise: CPU DI's low bits (`TM_GRABS_DI`, T11, no version bump, appended to `TMGrabercisePreference` though the menu lists it under CPU Percent Max; its other rows are words 76 and 80 and byte 51's), with its top bit in bit 19: 0 None (default), 1 Natural, 2 Inwards, 3 Outwards, 4 Random, 5 Ambiguous Only, 6 Ambiguous Mixup, stored as itself. 0 and 1 were its old None and Random (a way of eight) before it took the Training Lab's choices, so they keep their meaning; the menu lists None, Random, Inwards, Outwards, Natural, Ambiguous Only, Ambiguous Mixup. Ambiguous Only and Mixup (T11) took the spare 5 and 6 with no migration, since they read as None until then. A stored 7 isn't a choice yet and reads as None without being repaired, like Grabs-ercise's other spare values, so a later choice can take it with no migration. Older records read None |
| 18 | Grabs-ercise: Late Frames OSD (`TM_GRABS_LATE_OSD`, T11, no version bump, appended after CPU DI): On (default) or Off, stored as its distance from On, so 0 is On and 1 Off. Older records read On |
| 19 | Grabs-ercise: CPU DI's top bit (T11, no version bump: no record ever wrote it). An older T11 build reads only bits 16-17, so it reads Random (4) as None, and Ambiguous Only and Mixup (5, 6) as Natural and Inwards |
| 20-22 | Grabs-ercise: Smash DI Amount (`TM_GRABS_SDI_AMOUNT`, T11, no version bump, appended after Late Frames OSD): 0 (default) to 7 Smash DI inputs a hit, stored as itself. Older records read 0 |
| 23-25 | Grabs-ercise: Smash DI Direction (`TM_GRABS_SDI_DIR`, T11, no version bump): 0 Auto (default), 1 Random, 2 Away, 3 Towards, 4 Left, 5 Right, 6 Up, 7 Down, stored as itself. Older records read Auto |
| 26-28 | Grabs-ercise: ASDI (`TM_GRABS_ASDI`, T11, no version bump): 0 Auto (default), 1 Away, 2 Towards, 3 Left, 4 Right, 5 Up, 6 Down, stored as itself. A stored 7 isn't a choice yet and reads as Auto without being repaired. Older records read Auto |
| 29-30 | Powershield Training: Samus Pattern (`TM_PS_SAMUS_PATTERN`, T11, no version bump, appended to `TMPowershieldPreference`, whose other rows fill word 16): 0 Short Hop (default), 1 Platform, 2 Random, stored as itself. A stored 3 isn't a choice yet: the repair pass sets it back to Short Hop, as it does the Handoff, so a later pattern can take it with no migration. Older records read Short Hop |
| 31 | Grab Punish Practice: Mash Out Release's low bit (`TM_GP_MASH_RELEASE`, T11, no version bump, appended to `TMGrabPunishPreference` though the menu lists it under CPU Mashing; its other rows are word 68's), with its top bit in word 80 bit 31: 0 Ground (default, the only release before), 1 Air, 2 Random, stored as itself. A stored 3 isn't a choice: the repair pass sets it back to Ground. Older records read Ground |

**Word 88: Grabs-ercise's CPU Percent Min and Max, Passing Practice Co-op, and Powershield** (T11, version 26)

Score slot 50 until version 26. Ledgechase held it from when it was added but never saved a score there, and no other build wrote it. Version 26 appended it to the record. Every migration to 26 zeroes the word, then writes the range the old CPU Percent row becomes. Both rows are stored as their distance from their default, like Grabs-ercise's other rows, so zeros read as 0% to 120%. Passing Practice Co-op's rows (field 56, `TM_SETTING_COOP_PASSING`, `TMCoopPassingPreference`, in menu order) took bits 18-27 after, with no version bump, each stored as its distance from its default, `(value + count - default) % count`, as Passing Practice CPU Partner's are, so the zeros read as the defaults. A stored value past a row's choices reads as invalid and is repaired to its default. Only a version 26 record owns them: an older one reads the defaults. Powershield Training (T11) took bits 28-31 the same way, so the word is full.

| Bits | Setting |
| --- | --- |
| 0-8 | Grabs-ercise: CPU Percent Min (`TM_GRABS_PERCENT_MIN`, appended to `TMGrabercisePreference` though the menu lists it under Success Criteria): 0% (default) to 256%, stored as itself. A stored 257 to 511 reads as 0% |
| 9-17 | Grabs-ercise: CPU Percent Max (`TM_GRABS_PERCENT_MAX`): 0% to 256%, default 120%, stored as `(value + 257 - 120) % 257`, so 0 is 120%. A stored 257 to 511 reads as 120% |
| 18-19 | Passing Practice Co-op: P1 Side, the lower port's (Left / Right / Random, default Left) |
| 20 | Passing Practice Co-op: P1 Facing (Toward / Away from the other player, default Toward) |
| 21 | Passing Practice Co-op: P2 Facing, the same way |
| 22-24 | Passing Practice Co-op: Enemy Spot (Near P1 / Toward P1 / Middle / Toward P2 / Near P2, default Middle) |
| 25-26 | Passing Practice Co-op: Enemy Height (Low / Medium / High / Very High, default Low) |
| 27 | Passing Practice Co-op: Friendly Fire (Off / On, default On) |
| 28-30 | Powershield Training: Laser Pattern (`TM_PS_LASER_PATTERN`, T11, no version bump, appended to `TMPowershieldPreference`): 0 Short Hop (default), 1 Hi-Hi-Low, 2 High-MedHigh, 3 High-Medium, 4 High-Low, 5 All Combos, 6 Random, stored as itself. A stored 7 isn't a choice: the repair pass sets it back to Short Hop, so a later pattern can take it with no migration. Older records read Short Hop |
| 31 | Powershield Training: Laser (Missile) Height's top bit (T11, `top_bit`), above its low bits in word 16. Older records read the low bits alone |

Passing Practice Co-op's Enemy Percent, Percent Mode, Reset If Hitstun Ends and Distance are Passing Practice CPU Partner's own (word 72), so a change in either event shows in both.

Each time the CPU appears in Hit mode it takes a new percent from Min to Max, both included. The menu keeps Min at or below Max, but a save with them the other way still picks between them. Migrating a version 23 to 25 record turns its CPU Percent into the range: Random (and the unused 14 and 15) becomes 0% to 120%, and a fixed percent becomes Min and Max both. Version 22 and older records, which have no CPU Percent, read 0% to 120%. Reading an older record without migrating it gives the same range. `TM_GRABS_PERCENT`, the old row's ID, stays in the enum (it's append-only) but has no bits: it reads 0 and takes no writes.

The range takes 18 bits, two 9-bit numbers, since 0% to 256% is 257 values. 0% to 255% would have fit 16. CPU Percent's 4 bits are free again, so it costs 14 more bits than before.

## Not saved

These live in RAM only and reset when the game closes:

- The game's character-select backup (`stc_memcard + 0xD10`, 3344). Tyro restores it at boot from the saved character (core bytes 6/37) and costume (`TYEX` bytes 50/51).
- Which form each character select door has on the Zelda icon (`TM_SETTING_DOOR_ZELDA`). It comes from the saved characters each time the select opens.
- The Global Settings page, the manual OSD page, Techchase/Ledgechase manual chances, and custom camera coordinates.
- Passing Practice CPU Partner's Session Best and Previous counts for each Percent Mode, and what it has measured of the teammate's aerial and jumps. The event's `.dat` reloads with every match, which clears them.
- Passing Practice Co-op's Session Best for each Percent Mode, its team kills and each player's passes and kills. Its `.dat` reloads with every match too.
- Escape Samus Up-B's escape and SDI totals, and Escape ICs Grab's fastest escape at each percent (its Session Bests). Both events' `.dat`s reload with every match, which clears them.
- Up-B Sweetspot's **Start**, **Knockback** and **Knockback Angle** (T11). They'd need 7 bits, more than the record's 3 spare ones (none since T11's Mash Out Release and Hitbox Trails See-Thru). Change Stage keeps them with the event's carry store, along with its success rate.
- All Training Lab menu options. Saving them was estimated at about 100 bytes, more than the 44 bytes of [free score slots](#free-score-slots) left (84 before the event name colors took 32 and the global words 4 each).

## Adding something new

1. **A few bits:** use one of the free bits above, if the setting is small and fits next to related settings. Old records must already have 0 there, or the migration must clear it. None are left in the record since T11's Hitbox Trails See-Thru took word 80's bit 3, but a small setting can take the [second global word's](#second-global-word-0x1ab80x1abb) 22 free bits, or the [global flags word's](#global-flags-word-0x1abc0x1abf) last free bit, byte 3's bit 7, with no version bump.
2. **Whole bytes:** the record fills the 92-byte region (`0x1AE0..0x1B3B`) since version 26, and the static assert in [src/settings_extension.h](../src/settings_extension.h) stops the build if it outgrows it; past `0x1B3B` is the game's own completion word. Versions 25 and 26 show how an append goes: bump `TM_EXTENSION_VERSION` and `TM_EXTENSION_SIZE`, add a `versionN()` check for the previous version (and to every "this version or later" list in `settings_extension.c`), and zero the new bytes in `TMExtension_Prepare` when migrating. Version 26 also moved a setting (CPU Percent) out of its old bits, which its migration converts and then zeroes. Version 27 claimed bytes outside the record without changing its layout: `full()` reads a version 26 record as the current one, and `TMExtension_Prepare` only changes its version byte and zeroes the claimed bytes. Version 28 did the same for slot 19 and version 29 for slot 18, so `full()` reads versions 26 to 28 as the current one, `owns_colors()` says which own the colors and `owns_globals()` which own the global flags.
3. **More bytes:** the 11 [free score slots](#free-score-slots) (44 bytes). Slots 16 and 17 are 8 bytes in a row just below the second global word. Claiming one takes the four steps listed there, as versions 27 to 29 did. Past that, Tyro would need a separate save file, which hasn't been designed.
