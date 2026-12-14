#ifndef TM_SETTINGS_H
#define TM_SETTINGS_H

#include <stdint.h>

/* Serialized bytes, not a C struct/bitfield ABI. All offsets are within 0x1F24..0x1F4F. */
#define TM_SETTINGS_OFFSET 0x1F24
#define TM_SETTINGS_SIZE 44
#define TM_SETTINGS_VERSION 3
#define TM_SETTINGS_OVERLAYS 18
#define TM_SETTINGS_LEGACY_OVERLAYS 17
#define TM_SETTINGS_OVERLAY_CHOICES 11
#define TM_SETTINGS_OSDS 19
#define TM_OSD_CATEGORIES (TM_SETTINGS_OSDS + 2) /* Append-only runtime categories; core palette unchanged. */
#define TM_GLOBAL_ASMASH_RELEASE_ID 30
#define TM_GLOBAL_ASMASH_RELEASE_NAME "A-Smash Release"
#define TM_GLOBAL_ACT_OO_ATTACK_ID 27 /* TYEX byte 8 bits 4-6. */
#define TM_GLOBAL_ACT_OO_ATTACK_NAME "Act OoAttack"
/* OSD categories whose palette (and synthesized enable bit) live in the extension. */
#define TM_EXTENSION_OSD(id) ((id) == TM_GLOBAL_ASMASH_RELEASE_ID || (id) == TM_GLOBAL_ACT_OO_ATTACK_ID)
#define TM_SETTINGS_FLAGS_OFFSET 10
#define TM_SETTINGS_OVERLAYS_OFFSET 12
#define TM_SETTINGS_COLORS_OFFSET 30
/* Previously unused capacity: byte 6 bits 1-5 human ID+1, bits 6-7 marker 10;
 * byte 37 bits 1-5 CPU ID+1. Palette occupies byte 37 bit 0 only.
 * Byte 37 bit 6 extends Ledgedash's criterion; bit 7 is Escape ICs Grab's
 * Actionable Flash (T10), inverted so an unset bit is On.
 * Byte 43 bit 7 stores Side-B Sweetspot's zoomed-out camera. */
#define TM_SETTINGS_CRITERION_HIGH_MASK 0x40 /* Byte 37: criterion bit 2. */
#define TM_SETTINGS_ESCAPE_IC_FLASH_OFF_MASK 0x80 /* Byte 37 bit 7: inverted; unset defaults On. */
#define TM_SETTINGS_SIGNATURE_OFFSET 38
#define TM_SETTINGS_RESERVED_OFFSET 40
#define TM_SETTINGS_EXTRA_FLAGS_OFFSET 40 /* Bits 0/1/2: TurnRun/protection/CPU OSD override. */
#define TM_SETTINGS_EVENT_INITIALIZED 0x08 /* Byte 40 bit 3; older format-3 saves leave it clear. */
#define TM_SETTINGS_EVENT_DELAY_MASK 0x30 /* Byte 40 bits 4-5: Ledgedash reset delay. */
#define TM_SETTINGS_EVENT_TIPS_MASK 0x40 /* Byte 40 bit 6: Ledgedash hints. */
#define TM_SETTINGS_SWEETSPOT_LINES_OFF_MASK 0x80 /* Byte 40 bit 7: inverted; unset defaults On. */
#define TM_SETTINGS_LAYOUT_MASK 0x60 /* Byte 43 bits 5-6: Recent / Fixed / Panel. */
#define TM_SETTINGS_SWEETSPOT_CAMERA_MASK 0x80 /* Byte 43 bit 7: Normal / Zoomed Out. */
#define TM_OSD_LAYOUT_NAMES "Recent", "Fixed Grid", "Practice Panel"
#define TM_OSD_DISPLAY_NAMES "HUD", "Sides", "Top Left", "Top Right", "Fixed Grid", "Practice Panel"
#define TM_SETTINGS_LEDGE_OFFSET 41
#define TM_SETTINGS_EGGS_OFFSET 42

/* Shared labels and native L-menu row bindings. Build-generated ASM uses these names too. */
#define TM_GLOBAL_TRAIL_VERY_FAST_ROW 2
#define TM_GLOBAL_TRAIL_INSTANT_ROW 4
#define TM_GLOBAL_OSDS_OFF_ROW 6
#define TM_GLOBAL_OSDS_OFF_NAME "OVERRIDE ALL OSDS OFF"
#define TM_GLOBAL_CPU_OSDS_OFF_ROW 29
#define TM_GLOBAL_CPU_OSDS_OFF_NAME "OVERRIDE CPU OSDS OFF"
#define TM_GLOBAL_MISSED_LCANCEL_ROW 7
#define TM_GLOBAL_ACTION_CUES_ROW 11
#define TM_GLOBAL_RUN_TURN_ROW 17
#define TM_GLOBAL_INFINITE_SHIELDS_ROW 23
#define TM_GLOBAL_INVINCIBILITY_ROW 25
#define TM_GLOBAL_INVINCIBILITY_NAME "Invincibility Overlay"
#define TM_GLOBAL_RANDALL_ROW 31 /* Editor-only logical row; never an OSD enable bit. */
#define TM_GLOBAL_RANDALL_NAME "Randall Overlay"
#define TM_GLOBAL_DONT_RESET_TIMERS_ROW 34 /* Editor-only logical row, after the positions page's 32/33. */
#define TM_GLOBAL_DONT_RESET_TIMERS_NAME "Don't Reset Timers"
#define TM_GLOBAL_BLAST_ZONES_ROW 35 /* Editor-only logical row. */
#define TM_GLOBAL_BLAST_ZONES_NAME "Blast Zone Overlay"
#define TM_GLOBAL_INVINCIBILITY_ENDING_ROW 36 /* Editor-only logical row. */
#define TM_GLOBAL_INVINCIBILITY_ENDING_NAME "Invincibility Stoplight"
#define TM_GLOBAL_DEBUG_CONSOLE_OFF_ROW 37 /* Editor-only logical row. */
#define TM_GLOBAL_DEBUG_CONSOLE_OFF_NAME "Disable Dev Debug Menu"
#define TM_GLOBAL_RANDALL_TIMER_ROW 38 /* Editor-only logical row. */
#define TM_GLOBAL_RANDALL_TIMER_NAME "Randall Timer Minimap"
#define TM_GLOBAL_TRAIL_TRANSLUCENT_ROW 39 /* Editor-only logical rows, under the two trail rows: */
#define TM_GLOBAL_TRAIL_BEHIND_ROW 40 /* See-Thru, then Behind. */
#define TM_GLOBAL_THREAT_LINES_ROW 41 /* Editor-only logical rows: every fighter's but human players', */
#define TM_GLOBAL_THREAT_LINES_NAME "Threat Lines (Opps)"
#define TM_GLOBAL_THREAT_LINES_YOU_ROW 42 /* and only human players'. */
#define TM_GLOBAL_THREAT_LINES_YOU_NAME "Threat Lines (You)"
/* Editor-only logical rows 43..48, one per TMLine: the line colors, the
 * Global Overlays & Gameplay page's legend in its bottom-right corner. */
#define TM_GLOBAL_LINE_COLOR_ROW 43
/* Editor-only logical row 49, past the line colors: Full Charge B Moves,
 * under Infinite Shields in character gameplay. */
#define TM_GLOBAL_FULL_CHARGE_ROW 49
#define TM_GLOBAL_FULL_CHARGE_NAME "Full Charge B Moves"
#define TM_GLOBAL_LINE_COLOR_NAMES "Double Jump Lines", "Full Hop Lines", "Short Hop Lines", "Dash Lines", "Wavedash Lines",     "Drop-Through Lines"
/* Editor-only logical rows 50 and 51, after Full Charge B Moves: Hop Peak
 * Lines and the Up-B Overlay for human players' fighters. */
#define TM_GLOBAL_HOP_LINES_YOU_ROW 50
#define TM_GLOBAL_HOP_LINES_YOU_NAME "Hop Peak Lines (You)"
#define TM_GLOBAL_UPB_OVERLAY_YOU_ROW 51
#define TM_GLOBAL_UPB_OVERLAY_YOU_NAME "Up-B Overlay (You)"
/* Only development builds (TM_DEBUG) have the L/R + Z console, so release
 * builds leave its editor row a gap. */
#if TM_DEBUG
#define TM_EDITOR_DEBUG_CONSOLE_OFF TM_GLOBAL_DEBUG_CONSOLE_OFF_ROW
#else
#define TM_EDITOR_DEBUG_CONSOLE_OFF 255
#endif
#define TM_GLOBAL_MISSED_LCANCEL_NAME "Missed L Cancel"
#define TM_GLOBAL_ACTION_CUES_NAME "Actionable Yellow>Green"
#define TM_GLOBAL_RUN_TURN_NAME "Run Turnaround"
#define TM_GLOBAL_INFINITE_SHIELDS_NAME "Infinite Shields"
#define TM_GLOBAL_TRAIL_VERY_FAST_NAME "Hitbox Trails Very Fast"
#define TM_GLOBAL_TRAIL_INSTANT_NAME "Hitbox Trails Instant"
#define TM_GLOBAL_TRAIL_TRANSLUCENT_NAME "Hitbox Trails See-Thru"
#define TM_GLOBAL_TRAIL_BEHIND_NAME "Hitbox Trails Behind"
#define TM_GLOBAL_TRAIL_STATE_NAMES "Global: Off", "Global: Very Fast", "Global: Instant", "Global: Both On", \
    "Global: Translucent Very Fast", "Global: Translucent Instant", "Global: Translucent Both On"
/* The TM_GLOBAL_TRAIL_STATE_NAMES entry for the three global trail flags.
 * Translucent only shows while a trail is on. */
#define TM_GLOBAL_TRAIL_STATE(very_fast, instant, translucent) \
    ((very_fast) || (instant) ? \
        ((very_fast) ? 1 : 0) + ((instant) ? 2 : 0) + ((translucent) ? 3 : 0) : 0)

enum TMSettingsStatus {
    TM_SETTINGS_READY,
    TM_SETTINGS_MIGRATED,
    TM_SETTINGS_REPAIRED,
    TM_SETTINGS_UNSUPPORTED,
    TM_SETTINGS_FOREIGN,
};

enum TMSettingsColor {
    TM_COLOR_OFF, TM_COLOR_WHITE, TM_COLOR_RED, TM_COLOR_GREEN,
    TM_COLOR_BLUE, TM_COLOR_YELLOW, TM_COLOR_CYAN, TM_COLOR_MAGENTA,
    TM_COLOR_LEGACY_COUNT, /* The saved 3-bit palettes hold Off..Magenta. */
    TM_COLOR_ORANGE = TM_COLOR_LEGACY_COUNT, TM_COLOR_PINK, TM_COLOR_PURPLE, TM_COLOR_TEAL,
    TM_COLOR_LIME, TM_COLOR_GRAY, TM_COLOR_SKY_BLUE, TM_COLOR_LAVENDER, /* Gray took Gold's value (T11): a saved Gold reads as Gray. */
    TM_COLOR_COUNT, /* Orange..Lavender also use a TYEX nibble per category. */
};

enum TMSettingsFlag {
    TM_FLAG_OSDS_OFF, TM_FLAG_TRAILS_VERY_FAST, TM_FLAG_TRAILS_INSTANT,
    TM_FLAG_MISSED_LCANCEL, TM_FLAG_LAST_BLOCKED_FRAME, TM_FLAG_INFINITE_SHIELDS,
    TM_FLAG_RUN_TURNAROUND,
    TM_FLAG_INVINCIBILITY,
    TM_FLAG_CPU_OSDS_OFF,
    TM_FLAG_COUNT, /* Core-record flags end here. */
    TM_FLAG_RANDALL = TM_FLAG_COUNT, /* TYEX byte 8 bit 3; routed by Settings_Get/Set. */
    TM_FLAG_DONT_RESET_TIMERS, /* TYEX byte 8 bit 7: savestate loads keep the match clock. */
    TM_FLAG_BLAST_ZONES, /* TYEX word 20 bit 23: red lines on every stage's blast zones. */
    TM_FLAG_INVINCIBILITY_ENDING, /* TYEX word 80 bit 6 (T10): Invincibility Stoplight, red then yellow. */
    TM_FLAG_DEBUG_CONSOLE_OFF, /* TYEX word 80 bit 9 (T10): L/R + Z never opens the development console. */
    TM_FLAG_RANDALL_TIMER, /* TYEX word 80 bit 20 (T10): Yoshi's Story's match timer maps Randall's loop. */
    /* Hitbox Trails See-Thru (T11), TYEX word 80 bit 3: draws whichever
     * global trail is on, Very Fast or Instant, translucent. Its own row, on
     * or off whatever the trail rows are. */
    TM_FLAG_TRAILS_TRANSLUCENT,
    /* Retired (T11): the Translucent Very Fast and Instant rows, which
     * Hitbox Trails See-Thru replaced. They read 0 and take no writes. */
    TM_FLAG_RETIRED_TRANSLUCENT_VERY_FAST,
    TM_FLAG_RETIRED_TRANSLUCENT_INSTANT,
    /* Global flags word bit 0 (T11, TYEX version 28, score slot 19): each
     * fighter's dash and burst jump distances as colored lines at its feet. */
    TM_FLAG_THREAT_LINES,
    /* Global flags word bit 1 (T11, no version bump): the same lines for human
     * players only. TM_FLAG_THREAT_LINES covers them when both are On. */
    TM_FLAG_THREAT_LINES_YOU,
    /* Global flags word bit 2 (T11, no version bump): Escape ICs Grab's Escape
     * DI row, the arrow showing which way to DI a throw. An event's On/Off, not
     * a global one: the TYEX record has no bit left for it. */
    TM_FLAG_ESCAPE_IC_DI,
    /* Global flags word bit 3 (T11, no version bump): Strict Powershield OSD,
     * the row Powershield Training and Powershield Powershielded Laser share.
     * On colors Act out of Laser by its frame from a powershield; Off, the
     * default, by its (s) frame from a regular shield hit's 1f. */
    TM_FLAG_STRICT_POWERSHIELD_OSD,
    /* Global flags word bit 4 (T11, no version bump): Hitbox Trails Behind,
     * which draws the global Very Fast or Instant trails behind the fighters
     * and items, as See-Thru draws them translucent. */
    TM_FLAG_TRAILS_BEHIND,
    /* Global flags word bit 5 (T11, no version bump): Full Charge B Moves,
     * every charge move fully charged every time (src/full_charge_game.c). */
    TM_FLAG_FULL_CHARGE,
    /* Global flags word bits 6 and 7 (T11, no version bump): Target Practice's
     * and Grabs-ercise's Hop Peak Lines, and Edgeguard's Up-B Overlay, for
     * every human player's fighter in any match (src/player_overlays_game.c). */
    TM_FLAG_HOP_LINES_YOU,
    TM_FLAG_UPB_OVERLAY_YOU,
};
/* Flags whose bit lives in the extension, not the full core record. */
#define TM_EXTENSION_FLAG(index) ((index) == TM_FLAG_RANDALL || (index) == TM_FLAG_DONT_RESET_TIMERS || \
    (index) == TM_FLAG_BLAST_ZONES || (index) == TM_FLAG_INVINCIBILITY_ENDING || (index) == TM_FLAG_DEBUG_CONSOLE_OFF || \
    (index) == TM_FLAG_RANDALL_TIMER || (index) == TM_FLAG_TRAILS_TRANSLUCENT || (index) == TM_FLAG_THREAT_LINES || \
    (index) == TM_FLAG_THREAT_LINES_YOU || (index) == TM_FLAG_ESCAPE_IC_DI || (index) == TM_FLAG_STRICT_POWERSHIELD_OSD ||     (index) == TM_FLAG_TRAILS_BEHIND || (index) == TM_FLAG_FULL_CHARGE || (index) == TM_FLAG_HOP_LINES_YOU ||     (index) == TM_FLAG_UPB_OVERLAY_YOU)

/* These field numbers are mirrored in ASM/Globals.s. Append; never reorder. */
enum TMSettingsField {
    TM_SETTING_OSD_MASK, TM_SETTING_OSD_POSITION, TM_SETTING_EVENT_PAGE,
    TM_SETTING_RECOMMENDED, TM_SETTING_ADVANCE, TM_SETTING_DECREMENT,
    TM_SETTING_DPAD_UP, TM_SETTING_DPAD_DOWN, TM_SETTING_DPAD_LEFT,
    TM_SETTING_DPAD_RIGHT, TM_SETTING_INPUT_DISPLAY, TM_SETTING_FLAG,
    TM_SETTING_OVERLAY_HMN, TM_SETTING_OVERLAY_CPU, TM_SETTING_OSD_COLOR,
    TM_SETTING_OSD_ENABLED,
    TM_SETTING_NATIVE_ROW,
    TM_SETTING_EDITOR_ROW, /* Native physical row ID -> grouped editor binding. */
    TM_SETTING_LEDGEDASH,
    TM_SETTING_EGGS,
    TM_SETTING_EVENT_RESET, /* Write 1, index TM_EVENT_*: reset only this event's saved fields. */
    TM_SETTING_OSD_LAYOUT,
    TM_SETTING_OSD_DISPLAY, /* Composite editor choice: four Recent anchors, Fixed, Panel. */
    TM_SETTING_OSD_PAGE, /* Runtime-only manual page; no memory-card allocation. */
    TM_SETTING_CHARACTER, /* Index 0 human / 1 CPU; external ID, UINT32_MAX = unset. */
    TM_SETTING_SWEETSPOT_LINES, /* Index 0 only: Enable Line Guides; default On. */
    TM_SETTING_EVENT_SELECTION, /* Byte 5 high six bits; page remains in low two. */
    TM_SETTING_TECHCHASE, /* Separate extension; manual chances are session-only. */
    TM_SETTING_LEDGECHASE, /* Separate extension; manual ledge chances are session-only. */
    TM_SETTING_UNDERFIRE, /* Event-local saved preferences in the extension. */
    TM_SETTING_LOW_LASER, /* Event OSDs, suppression, Puff position/height, Lowest Laser Lines in the extension. */
    TM_SETTING_POWERSHIELD, /* Powershield event menu, append-only identity. */
    TM_SETTING_SWEETSPOT_CAMERA, /* Index 0 only: Normal (0) / Zoomed Out (1). */
    TM_SETTING_REVERSAL,
    TM_SETTING_ATTACK_SHIELD,
    TM_SETTING_EDITOR_PAGE, /* Runtime-only Global Settings page; never saved. */
    TM_SETTING_OSD_COLOR_EXTRA, /* Internal: TYEX nibble by category slot. Use OSD_COLOR. */
    TM_SETTING_OSD_GRID_CELL, /* Index: OSD slot, or TM_OSD_CATEGORIES for JC Shine. 0 Auto, 1..30 a Fixed Grid cell. */
    TM_SETTING_COSTUME, /* Index 0 human / 1 CPU: costume of the saved CHARACTER, in the extension. */
    TM_SETTING_EDGEGUARD, /* Edgeguard event menu and each CPU's recovery toggles, in the extension. */
    TM_SETTING_SWEETSPOT_DJ, /* Index 0 only: Double-Jump Height Indicator, TYEX word 20 bit 22; default Off. */
    TM_SETTING_SWEETSPOT, /* Side-B Sweetspot's Success Criteria and Knockback, TYEX word 20 bits 26-29, and Marth, word 72 bit 31. */
    TM_SETTING_GRAB_PUNISH, /* 2v1 Grab Punish's menu and team colors; see TMGrabPunishPreference. */
    TM_SETTING_UPB_SWEETSPOT, /* Up-B Sweetspot's menu, TYEX word 68 bits 16-18 and word 72 bit 28. */
    TM_SETTING_EGGS_COUNTER, /* Index 0 only: Egg Counter Position, TYEX byte 51 bits 5-7. */
    TM_SETTING_EGGS_SPAWN, /* Free Practice's egg spots, TYEX byte 49 bits 6-7. */
    TM_SETTING_LEDGEGRAB_RESET, /* Index 0 only: Reset Speed, TYEX byte 34 bits 4-5. */
    TM_SETTING_DOOR_ZELDA, /* Index: CSS door. 1 if its Zelda icon means Zelda, not Sheik. Runtime-only. */
    TM_SETTING_PASSING, /* Passing Practice CPU Partner's menu, TYEX word 72 bits 14-27, 29 and 30; see TMPassingPreference. */
    TM_SETTING_ESCAPE_SAMUS, /* Escape Samus Up-B's menu, TYEX word 76 bits 0-10 and 31 (v22); see TMEscapeSamusPreference. */
    TM_SETTING_ESCAPE_IC, /* Escape ICs Grab's menu, TYEX word 76 bits 11-15 (v22), word 84 bits 13-15 (v25, T11) and the global flags word's byte 3 bits 0-1 (v28, T11); see TMEscapeICPreference. */
    TM_SETTING_GRABERCISE, /* Grabs-ercise's timed best and menu, TYEX word 76 bits 16-30, byte 51 bits 3-4 and word 80 bits 0-3 and 7-8 (T10), and word 84 bits 16-28 (T11); see TMGrabercisePreference. */
    TM_SETTING_ESCAPE_IC_FLASH, /* Index 0 only: Escape ICs Grab's Actionable Flash, core byte 37 bit 7 (T10); default On. */
    TM_SETTING_TARGETS, /* Target Practice's timed best and menu, TYEX word 80 bits 10-19, 29 and 30, word 12 bits 6-8 (v24) and word 84 bits 0-12 (v25) (T10), and the global flags word's byte 3 bits 3-6 (v28, T11); see TMTargetsPreference. */
    TM_SETTING_EVENT_LIST, /* Internal: All Events' place, TYEX word 80 bits 21-27 (T10); see TMEventListPreference. Use EVENT_PAGE and EVENT_SELECTION. */
    TM_SETTING_EVENT_HOME, /* Runtime-only, read-only: index is an event on the page shown; returns its index on its own page (Events_HomeEvent). */
    TM_SETTING_COOP_PASSING, /* Passing Practice Co-op's own menu rows, TYEX word 88 bits 18-27 (T11); see TMCoopPassingPreference. */
    TM_SETTING_EVENT_COLOR, /* Index: an event on the page shown. Its name's color on the Event Select Screen (T11), saved by its color slot; see TM_EVENT_COLOR_SLOTS. */
    TM_SETTING_EVENT_COLOR_SLOT, /* Internal: the same choice by color slot (Events_ColorSlot), 4 bits each below the TYEX record (v27). Use EVENT_COLOR. */
    TM_SETTING_EVENT_NAME_COLOR, /* Runtime-only, read-only: index is an event on the page shown; the RGBA its name is drawn in, 0 for the native white (Events_NameColor). */
    TM_SETTING_LINE_COLOR, /* Index: TMLine. A line color (T11), shared by Threat Range Lines, Hop Peak Lines and Double Jump Height; see TMLine. */
};
enum TMOSDLayout { TM_OSD_RECENT, TM_OSD_FIXED, TM_OSD_PANEL, TM_OSD_LAYOUT_COUNT };
/* Event Select pages: Minigames, General Tech, Character-specific Tech and
 * Doubles (T10) are byte 5's low two bits, so four is the most there. All
 * Events (Alphabetized) (T10) is page 4, after them; pages wrap, so it's the
 * one left of Minigames. It's saved in TYEX (TMEventListPreference), and byte
 * 5 keeps the categorized page and its cursor underneath, so each list keeps
 * its own place. */
#define TM_EVENT_PAGES 4
#define TM_EVENT_PAGE_ALL TM_EVENT_PAGES
/* TM_SETTING_EVENT_LIST's rows: 1 while All Events is the page shown, and its cursor. */
enum TMEventListPreference { TM_EVENT_LIST_SHOWN, TM_EVENT_LIST_SELECTION, TM_EVENT_LIST_PREF_COUNT };
/* Event name colors (T11): Z + D-pad left/right on the Event Select Screen
 * picks one for the highlighted event, shown on its own page and on All
 * Events. 0 is Default (the screen's own colors, Events_NameColor), and 1..15
 * the OSD palette's color of that number, TM_COLOR_WHITE to TM_COLOR_LAVENDER,
 * so every 4-bit value is a choice. Each event saves its choice by a
 * fixed color slot (Events_ColorSlot), never by its place on a page. 64 slots,
 * as many events as All Events' 6-bit cursor reaches. */
#define TM_EVENT_COLOR_SLOTS 64
#define TM_EVENT_COLOR_COUNT TM_COLOR_COUNT
#define TM_EVENT_COLOR_DEFAULT 0
int Events_ColorSlot(unsigned page, unsigned event); /* -1 for an event with no slot. */
uint32_t Events_NameColor(unsigned page, unsigned event);

/* Line colors (T11), the Global Overlays & Gameplay page's legend: what each
 * line in the air or on the floor means, in the same color everywhere. Lines
 * on the floors are solid (Threat Range Lines), a hop's peak dashed (Hop Peak
 * Lines) and a double jump's dotted (Double Jump Height). Each is a line
 * color, one of TM_TARGETS_COLOR_COUNT: the OSD palette's White..Lavender,
 * TM_COLOR_WHITE + the value. The full hop's and short hop's are Target
 * Practice's saved Hop Peak Lines colors (TM_TARGETS_FH_COLOR,
 * TM_TARGETS_SH_COLOR), which Grabs-ercise's Jump Lines share. The double
 * jump's, the dash's, the wavedash's and the platform drop's are the global
 * flags word's byte 1 low nibble, byte 1 high nibble, byte 2 low nibble and
 * byte 2 high nibble (no version bump), each stored as its distance from its
 * default, so the word's zeros read as the defaults, and a stored 15 reads as
 * the default too. Append-only: the legend's rows are its order. */
enum TMLine { TM_LINE_DOUBLE_JUMP, TM_LINE_FULL_HOP, TM_LINE_SHORT_HOP, TM_LINE_DASH, TM_LINE_WAVEDASH, TM_LINE_DROP,
              TM_LINE_COUNT };
#define TM_LINE_DOUBLE_JUMP_DEFAULT (TM_COLOR_RED - TM_COLOR_WHITE)
#define TM_LINE_DASH_DEFAULT (TM_COLOR_TEAL - TM_COLOR_WHITE)
#define TM_LINE_WAVEDASH_DEFAULT (TM_COLOR_LAVENDER - TM_COLOR_WHITE)
#define TM_LINE_DROP_DEFAULT (TM_COLOR_BLUE - TM_COLOR_WHITE)

/* Stable preference IDs, independent of either event's menu row order. */
enum TMLedgedashPreference {
    TM_LEDGE_START, TM_LEDGE_RESET, TM_LEDGE_CRITERION, TM_LEDGE_RESET_DELAY, TM_LEDGE_TIPS,
    TM_LEDGE_PREF_COUNT,
};
enum TMEggsPreference {
    TM_EGGS_DAMAGE, TM_EGGS_SCALE, TM_EGGS_VELOCITY, TM_EGGS_COLLISION,
    TM_EGGS_FREE_PRACTICE, TM_EGGS_PREF_COUNT,
};
/* Where Eggs-ercise draws its egg count and the label under it. */
enum TMEggsCounterPosition {
    TM_EGGS_COUNTER_TOP_LEFT, TM_EGGS_COUNTER_TOP_RIGHT, TM_EGGS_COUNTER_BOTTOM_LEFT,
    TM_EGGS_COUNTER_BOTTOM_RIGHT, TM_EGGS_COUNTER_UNDER_TIMER, TM_EGGS_COUNTER_COUNT,
};
/* Eggs Under Platforms and Eggs In The Air, both off by default. */
enum TMEggsSpawnPreference { TM_EGGS_UNDER_PLATFORMS, TM_EGGS_IN_AIR, TM_EGGS_SPAWN_PREF_COUNT };
/* How long Ledgegrab Speedrun shows a result before the restart. */
enum TMLedgegrabResetSpeed {
    TM_LEDGEGRAB_RESET_INSTANT, TM_LEDGEGRAB_RESET_SHORT, TM_LEDGEGRAB_RESET_LINGER, TM_LEDGEGRAB_RESET_COUNT,
};
enum TMEventPreferenceID { TM_EVENT_LEDGEDASH, TM_EVENT_EGGS, TM_EVENT_PREF_COUNT };
enum TMTechchasePreference {
    TM_TECHCHASE_PRESET, TM_TECHCHASE_REACTION_OSD, TM_TECHCHASE_TIMING_OSD,
    TM_TECHCHASE_RESET, TM_TECHCHASE_INVISIBILITY, TM_TECHCHASE_CAMERA,
    TM_TECHCHASE_LOCATION, TM_TECHCHASE_FOLLOWUP, TM_TECHCHASE_CPU_COLOR,
    TM_TECHCHASE_HEIGHT, TM_TECHCHASE_DISTANCE, TM_TECHCHASE_SIDE,
    TM_TECHCHASE_PREF_COUNT,
};
#define TM_TECHCHASE_PRESET_COUNT 10 /* Getup Attack Only (T10) is 9; 4 bits hold up to 16. */
#define TM_TECHCHASE_DISTANCE_COUNT 5 /* Right Next To, Close, Medium, Past Tech Roll, Random (T10). */
#define TM_TECHCHASE_SIDE_COUNT 3 /* Left, Right, Random (T10). */
/* CPU Followup Action (T10, was Spotdodge Punish Off/On): None, Spotdodge,
 * Roll Away, Roll In, Shine, Random. Word 9 bit 14 is its low bit, word 80
 * bits 4-5 the rest. */
#define TM_TECHCHASE_FOLLOWUP_COUNT 6
enum TMLedgechasePreference {
    TM_LEDGECHASE_SIDE, TM_LEDGECHASE_CPU_100, TM_LEDGECHASE_PLAYER_PERCENT,
    TM_LEDGECHASE_PRESET, TM_LEDGECHASE_DISTANCE, TM_LEDGECHASE_CPU_COLOR,
    TM_LEDGECHASE_CPU_ACTION, TM_LEDGECHASE_AIR_ATTACK,
    TM_LEDGECHASE_ENTRY, TM_LEDGECHASE_HOP_HEIGHT, TM_LEDGECHASE_PREF_COUNT,
};
enum TMUnderFirePreference {
    TM_UNDERFIRE_ATTACK_PARTICLES,
    TM_UNDERFIRE_COUNTER_SCORE, /* Record-format marker; old survival frames are not counts. */
    TM_UNDERFIRE_LAVA_OVERLAY, /* TYEX word 20 bit 21, still version 19. */
    TM_UNDERFIRE_REMOVE_PILLARS, /* TYEX word 9 bit 23, no version bump. */
    TM_UNDERFIRE_PREF_COUNT
};
enum TMLowLaserPreference {
    TM_LOW_LASER_OSDS, TM_LOW_LASER_SUPPRESS_GLOBAL,
    TM_LOW_LASER_POSITION, TM_LOW_LASER_HEIGHT, /* TYEX byte 35, still version 15. */
    TM_LOW_LASER_LOW_LINE, /* Lowest Laser Lines: TYEX word 12 bit 15, version 24 on, no bump. */
    TM_LOW_LASER_PREF_COUNT
};
enum TMPowershieldPreference {
    TM_PS_FIRE_SPEED, TM_PS_DELAY_MIN, TM_PS_DELAY_MAX,
    TM_PS_HEIGHT, /* Laser (Missile) Height Min and Max since T11, one TMPowershieldHeight: word 16 bits 14-16, top bit word 88 bit 31. */
    TM_PS_DIRECTION, TM_PS_MOVEMENT, TM_PS_NANA, TM_PS_OSDS,
    TM_PS_SUPPRESS_GLOBAL, TM_PS_OVERLAY,
    TM_PS_SAMUS_PATTERN, /* T11: word 84 bits 29-30 (version 25, no bump). Short Hop, the default, is stored as 0. */
    TM_PS_LASER_PATTERN, /* T11: word 88 bits 28-30 (version 26, no bump). Short Hop, the default, is stored as 0. */
    TM_PS_POSITION, /* T11: word 80 bits 0-2 (version 26, no bump). Falco's start, Ground or Platforms; Right, the default, is 0. */
    TM_PS_CPU_LINES, /* CPU Hop Peak Lines, T11: the second global word's bits 0-3 (version 29). Off, the default, is 0; 1 to 15 a line color (LineColorText). */
    TM_PS_CPU_VULN, /* CPU Vulnerability, T11: the second global word's bits 4-5 (version 29, no bump). TMPowershieldVulnerability; Off, the default, is 0. */
    TM_PS_BUBBLE, /* Powershield Bubble, T11: the second global word's byte 1 bits 0-3 (version 29, no bump). Off is 0, 1 to 15 a line color (LineColorText); Gray (TM_PS_BUBBLE_DEFAULT) is the default. */
    TM_PS_PREF_COUNT
};
/* Powershield Bubble's default (T11): Gray, LineColorText's 13, the Gecko
 * code's color. Stored as its distance from this mod 16, so the second
 * global word's zeros, and a save with no word, read as Gray. */
#define TM_PS_BUBBLE_DEFAULT 13
/* CPU Vulnerability (T11): Off, or On with the frames Falco holds his recovery
 * shine past its first jump-cancel frame (Samus: waits after her hitstun)
 * before he starts shooting again. */
enum TMPowershieldVulnerability { TM_PS_VULN_OFF, TM_PS_VULN_0F, TM_PS_VULN_4F, TM_PS_VULN_8F, TM_PS_VULN_COUNT };
enum TMPowershieldSamusPattern { TM_PS_SAMUS_SHORT_HOP, TM_PS_SAMUS_PLATFORM, TM_PS_SAMUS_RANDOM, TM_PS_SAMUS_PATTERN_COUNT };
/* Laser Height's range, Min to Max of Very Low, Low, Mid and High (T11). 0 to 4
 * keep what the single Laser Height row stored: Random, now Very Low to High,
 * and one height, now Min and Max both. The other ranges take 5 to 9. */
enum TMPowershieldHeight {
    TM_PS_HEIGHT_ANY, TM_PS_HEIGHT_VERY_LOW, TM_PS_HEIGHT_LOW, TM_PS_HEIGHT_MID, TM_PS_HEIGHT_HIGH,
    TM_PS_HEIGHT_VERY_LOW_LOW, TM_PS_HEIGHT_VERY_LOW_MID, TM_PS_HEIGHT_LOW_MID, TM_PS_HEIGHT_LOW_HIGH,
    TM_PS_HEIGHT_MID_HIGH, TM_PS_HEIGHT_COUNT
};
/* Falco's Laser Pattern (T11): short hop lasers, or Target Practice's full hop combos. */
enum TMPowershieldLaserPattern {
    TM_PS_LASER_SHORT_HOP, TM_PS_LASER_HI_HI_LOW, TM_PS_LASER_HIGH_MEDHIGH, TM_PS_LASER_HIGH_MEDIUM,
    TM_PS_LASER_HIGH_LOW, TM_PS_LASER_ALL_COMBOS, TM_PS_LASER_RANDOM, TM_PS_LASER_PATTERN_COUNT
};
/* Falco Position (T11), named as Direction Right places it; Direction Left
 * mirrors it. The platform ones are Falco Location's Platforms. */
enum TMPowershieldPosition {
    TM_PS_POS_RIGHT, TM_PS_POS_FAR_RIGHT, TM_PS_POS_CENTER_RIGHT, TM_PS_POS_CENTER, TM_PS_POS_CENTER_LEFT,
    TM_PS_POS_RIGHT_PLAT, TM_PS_POS_TOP_PLAT, TM_PS_POS_LEFT_PLAT, TM_PS_POSITION_COUNT
};
enum TMReversalPreference {
    TM_REV_ATTACK, TM_REV_DISTANCE, TM_REV_PLAYER_FACING, TM_REV_CPU_FACING,
    TM_REV_POSITION, TM_REV_PREF_COUNT
};
enum TMAttackShieldPreference {
    TM_AOS_ACTION, TM_AOS_HITS, TM_AOS_INFINITE, TM_AOS_DISTANCE, TM_AOS_SHIELD_DI, TM_AOS_PREF_COUNT
};
/* Custom Knockback ranges, then the percents, then Knockback Height and one
 * recovery-toggle mask per CPU (bit N = row N of that CPU's recovery menu).
 * Append; the CPUs from Yoshi on live in a later TYEX word. Player Position
 * uses word 60's spare top bits, Camera (Normal / Half Zoomed Out / Zoomed Out)
 * word 56's bit 30, with its top bit (T11) in the global flags word's byte 3,
 * Side word 20's bits 24-25. Fox's and Falco's side-B rows past their first
 * six are a second 5-bit mask each, in word 68's bits 19-23 and 24-28.
 * Knockback Height took over Hit Strength's field; Knockback Distance, word
 * 68's bits 29-31, is stored plus 1, so 0 means that field is still Hit
 * Strength (LoadKnockback in edgeguard.c). The Player and CPU Up-B Overlays
 * (T10) are word 12's bits 16 and 17, Off as 0, owned from version 24 on. */
enum TMEdgeguardPreference {
    TM_EG_KB_MIN, TM_EG_KB_MAX, TM_EG_ANGLE_MIN, TM_EG_ANGLE_MAX,
    TM_EG_PLAYER_PERCENT, TM_EG_CPU_PERCENT_MIN, TM_EG_CPU_PERCENT_MAX,
    TM_EG_KB_HEIGHT, TM_EG_RECOVERY_FOX, TM_EG_RECOVERY_FALCO, TM_EG_RECOVERY_SHEIK,
    TM_EG_RECOVERY_FALCON, TM_EG_RECOVERY_MARTH,
    TM_EG_RECOVERY_YOSHI, TM_EG_RECOVERY_PEACH, TM_EG_RECOVERY_LUIGI, TM_EG_RECOVERY_DRMARIO,
    TM_EG_RECOVERY_ICECLIMBERS, TM_EG_RECOVERY_PUFF, TM_EG_RECOVERY_SAMUS,
    TM_EG_PLAYER_POSITION, TM_EG_CAMERA, TM_EG_SIDE,
    TM_EG_RECOVERY_FOX_SIDEB, TM_EG_RECOVERY_FALCO_SIDEB, TM_EG_KB_DISTANCE,
    TM_EG_RECOVERY_FOX_UPB, TM_EG_RECOVERY_FALCO_UPB, TM_EG_RECOVERY_LUIGI2,
    TM_EG_UPB_OVERLAY_PLAYER, TM_EG_UPB_OVERLAY_CPU, TM_EG_PREF_COUNT
};
/* Side-B Sweetspot: Success Criteria in word 20 bit 26, Knockback in bits
 * 27-29, and Marth (T10) in word 72 bit 31. Zero, which every record that owns
 * those words has there, is the default. */
enum TMSweetspotPreference { TM_SWEETSPOT_SUCCESS, TM_SWEETSPOT_KNOCKBACK, TM_SWEETSPOT_MARTH, TM_SWEETSPOT_PREF_COUNT };
#define TM_SWEETSPOT_SUCCESS_COUNT 2 /* Sweetspot / Sweetspot + Ledgedash. */
#define TM_SWEETSPOT_KNOCKBACK_COUNT 8 /* Random, six presets, Random Preset. */
enum TMSweetspotMarth { TM_SWEETSPOT_MARTH_DTILT, TM_SWEETSPOT_MARTH_OFF, TM_SWEETSPOT_MARTH_COUNT };
/* 2v1 Grab Punish: its menu rows in row order (Grab Location, Your Location,
 * Enemy Percent, Teammate Percent, CPU Mashing, Teammate Facing and Release
 * Hit = Success), then the teams its character select last started a match with
 * and P3's and P4's last characters there. Those are this event's own, so the
 * normal saved costume stays out of it. The rows are in word 68 (version 20) but
 * for Teammate Percent, in byte 50's spare top bits; the teams take word 68's
 * bits 14-15 and word 20's bits 30-31. Both percents and CPU Mashing keep their
 * top bit apart from the rest, in word 32. The characters are in word 72 (version
 * 21): 0 means none yet, otherwise the external ID + 1. */
enum TMGrabPunishPreference {
    TM_GP_GRAB_SPOT, TM_GP_YOUR_SPOT, TM_GP_PERCENT, TM_GP_MATE_PERCENT, TM_GP_MASH, TM_GP_FACING,
    TM_GP_RELEASE_HITS, TM_GP_ROW_COUNT,
    TM_GP_YOUR_TEAM = TM_GP_ROW_COUNT, TM_GP_ENEMY_TEAM, TM_GP_P3_CHARACTER, TM_GP_P4_CHARACTER,
    /* Mash Out Release (T11), appended though its row sits under CPU Mashing. */
    TM_GP_MASH_RELEASE, TM_GP_PREF_COUNT
};
#define TM_GP_LOCATION_COUNT 8 /* Random, then seven spots. */
#define TM_GP_PERCENT_COUNT 11 /* 0% to 200% in steps of 20. */
#define TM_GP_MASH_COUNT 6 /* No Mash, Light, Medium, Heavy, Extreme, Inhuman: 0 to 50 inputs a second. */
#define TM_GP_FACING_COUNT 3
#define TM_GP_MASH_RELEASE_COUNT 3 /* Ground (the default, and the only release before T11), Air, Random. */
#define TM_GP_TEAM_COUNT 3 /* Red, Blue, Green. */
#define TM_GP_CHARACTER_COUNT 27 /* None yet, then the 26 external IDs. */
#define TM_GP_DEFAULT_PERCENT 3 /* 60% */
#define TM_GP_DEFAULT_MASH 2 /* Medium Mash (Light before T10) */
/* Passing Practice CPU Partner: its menu rows in row order (Teammate Aerial, Enemy Percent,
 * Percent Mode, Reset If Hitstun Ends, Distance, Your Side, Your Facing), in
 * word 72's spare bits 14-27, 29 and 30 (version 21, no bump). Each is stored
 * as its distance from its default, so a record that never wrote them, with
 * those bits zero, reads the defaults. */
enum TMPassingPreference {
    TM_PASS_AERIAL, TM_PASS_PERCENT, TM_PASS_MODE, TM_PASS_HITSTUN, TM_PASS_DISTANCE, TM_PASS_SIDE, TM_PASS_FACING,
    TM_PASS_PREF_COUNT
};
#define TM_PASS_AERIAL_COUNT 5 /* Neutral, Forward, Back, Up and Down Air. */
#define TM_PASS_PERCENT_COUNT 21 /* 0% to 200% in steps of 10. */
#define TM_PASS_MODE_COUNT 2 /* Frozen %, Rising %. */
#define TM_PASS_HITSTUN_COUNT 2 /* Off, On (T10). */
#define TM_PASS_DISTANCE_COUNT 5 /* Very Close to Very Far. */
#define TM_PASS_SIDE_COUNT 3 /* Left, Right, Random. */
#define TM_PASS_FACING_COUNT 2 /* Toward, Away from your teammate (T10). */
#define TM_PASS_DEFAULT_AERIAL 2 /* Back Air */
#define TM_PASS_DEFAULT_PERCENT 4 /* 40% */
#define TM_PASS_DEFAULT_DISTANCE 2 /* Medium */
/* Passing Practice Co-op (T11): its own menu rows, in row order, in word 88's spare
 * bits 18-27 (version 26, no bump). Each is stored as its distance from its
 * default, as Passing Practice CPU Partner's are, so the zeros every migration to 26 left
 * there read as the defaults. Its Enemy Percent, Percent Mode, Reset If
 * Hitstun Ends and Distance are Passing Practice CPU Partner's own (TM_SETTING_PASSING). */
enum TMCoopPassingPreference {
    TM_COOP_SIDE, TM_COOP_P1_FACING, TM_COOP_P2_FACING, TM_COOP_SPOT, TM_COOP_HEIGHT, TM_COOP_FRIENDLY_FIRE,
    TM_COOP_PREF_COUNT
};
#define TM_COOP_SIDE_COUNT 3 /* The first player's side: Left, Right, Random. */
#define TM_COOP_FACING_COUNT 2 /* Toward, Away from the other player. */
#define TM_COOP_SPOT_COUNT 5 /* Where the enemy hangs: Near P1, Toward P1, Middle, Toward P2, Near P2. */
#define TM_COOP_HEIGHT_COUNT 4 /* Low, Medium, High, Very High. */
#define TM_COOP_FRIENDLY_FIRE_COUNT 2 /* Off, On. */
#define TM_COOP_DEFAULT_SPOT 2 /* Middle */
#define TM_COOP_DEFAULT_FRIENDLY_FIRE 1 /* On, as in a doubles match. */
/* Escape Samus Up-B and Escape ICs Grab (T10): their saved menu rows, in row
 * order, in word 76, which version 22 appends. Each is stored as its distance
 * from its default, as Passing Practice CPU Partner's are, so the word's zeros read as the
 * defaults, and the settings added to it later (Grabs-ercise in bits 16-30,
 * Escape Samus's Goal in 31) need no bump. Escape ICs Grab's Handoff (T11) had
 * no room left there: it's word 84's bits 13-15, the same way. */
enum TMEscapeSamusPreference {
    TM_ESC_SAMUS_POSITION, TM_ESC_SAMUS_DISTANCE, TM_ESC_SAMUS_SIDE, TM_ESC_SAMUS_PERCENT,
    TM_ESC_SAMUS_GOAL, /* Added after, in word 76's last spare bit, 31: Escape is stored as 0. */
    TM_ESC_SAMUS_PREF_COUNT
};
enum TMEscapeICPreference {
    TM_ESC_IC_PERCENT,
    TM_ESC_IC_HANDOFF, /* T11: word 84 bits 13-15 (version 25, no bump). None, the default, is stored as 0. */
    /* T11: the global flags word's byte 3 bits 0-1 (no bump), not the record:
     * how exactly the climbers time each handoff. Perfect, the default, is 0. */
    TM_ESC_IC_PRECISION,
    TM_ESC_IC_PREF_COUNT
};
#define TM_ESC_IC_HANDOFF_COUNT 2 /* None, Down Throw. Its 3 bits leave room for 8. */
#define TM_ESC_IC_PRECISION_COUNT 4 /* Perfect, Tight, Human, Sloppy: every 2-bit value. */
#define TM_ESC_POSITION_COUNT 3 /* Ground, Air, Random. */
#define TM_ESC_DISTANCE_COUNT 4 /* On Top Of, Side, Far Side, Random. */
#define TM_ESC_SIDE_COUNT 3 /* Random, Left, Right: where Samus is from you. */
#define TM_ESC_PERCENT_COUNT 21 /* 0% to 200% in steps of 10. */
#define TM_ESC_DEFAULT_DISTANCE 1 /* Side */
#define TM_ESC_GOAL_COUNT 2 /* Escape, Punish. */
/* Grabs-ercise (T10): its timed best, then its saved menu rows, in word 76's
 * spare bits 16..30 and byte 51's bits 3-4 (Standing CPU), with no version
 * bump, and CPU Movement in word 80's bits 7-8, which version 23 appends, with
 * no bump, and the DI rows and Late Frames OSD (T11) in word 84's bits 16-28,
 * which version 25 appends, with no bump, and CPU Percent Min and Max (T11) in
 * word 88, which version 26 appends. Every row is stored as its distance from
 * its default, as the escape events' are (Standing CPU's appended Spotdodge
 * apart), so the zeros every record has there
 * read as the defaults: no best yet, timed mode, Throw, percents from 0% to
 * 120%, standing CPUs Random, every movement on, Fighter Collision off, CPU
 * Movement Random, CPU DI None, no Smash DI, Smash DI Direction and
 * ASDI Auto, Late Frames OSD On. The IDs follow the menu but for CPU Movement
 * and the T11 rows, appended after; each row's bits are its own
 * (the two in-place dash dances came later, in bits 29 and 30, and Success
 * Criteria later still, in bit 22, the best's old top bit). TM_GRABS_PERCENT,
 * the CPU Percent row the range replaced, is retired: it reads 0 and takes no
 * writes, and migrating to version 26 turns its word 80 bits 0-3 into the
 * range and frees them. */
enum TMGrabercisePreference {
    TM_GRABS_BEST, TM_GRABS_FREE_PRACTICE, TM_GRABS_SUCCESS, TM_GRABS_PERCENT, TM_GRABS_STANDING,
    /* The movements, in menu order. */
    TM_GRABS_WALK, TM_GRABS_RUN, TM_GRABS_DASH, TM_GRABS_DASH_FULL, TM_GRABS_DASH_HALF, TM_GRABS_ROLL,
    TM_GRABS_COLLISION,
    TM_GRABS_MOVEMENT, /* CPU Movement (T10): its row sits above Standing CPU. */
    TM_GRABS_DI, /* CPU DI (T11): word 84 bits 16-17 and its top bit, 19 (version 25, no bump); its row sits under CPU Percent. */
    TM_GRABS_LATE_OSD, /* Late Frames OSD (T11): word 84 bit 18, On stored as 0; its row sits under ASDI. */
    TM_GRABS_SDI_AMOUNT, /* Smash DI Amount (T11): word 84 bits 20-22, 0 stored as 0; its row sits under CPU DI. */
    TM_GRABS_SDI_DIR, /* Smash DI Direction (T11): word 84 bits 23-25, Auto stored as 0. */
    TM_GRABS_ASDI, /* ASDI (T11): word 84 bits 26-28, Auto stored as 0. */
    TM_GRABS_PERCENT_MIN, /* CPU Percent Min (T11): word 88 bits 0-8 (version 26), 0% stored as 0; its row sits under Success Criteria. */
    TM_GRABS_PERCENT_MAX, /* CPU Percent Max (T11): word 88 bits 9-17, 120% stored as 0; its row sits under Min. */
    TM_GRABS_PREF_COUNT
};
#define TM_GRABS_MOVES 6 /* Walk to Roll, from TM_GRABS_WALK. */
/* The best is 6 bits. A timed minute can't reach 63: every grab takes a whole
 * throw and a run to a spot at least 30 away. */
#define TM_GRABS_BEST_MAX 63
/* What counts: a grab, or a hit after a grab's throw. */
enum TMGrabsSuccess { TM_GRABS_SUCCESS_THROW, TM_GRABS_SUCCESS_HIT, TM_GRABS_SUCCESS_COUNT };
/* The CPU's percent in Hit mode: a new pick from Min to Max, both included,
 * each time it appears. Each is 0% to 256%, 9 bits. */
#define TM_GRABS_PERCENT_RANGE_COUNT 257
#define TM_GRABS_PERCENT_MIN_DEFAULT 0
#define TM_GRABS_PERCENT_MAX_DEFAULT 120
/* The retired CPU Percent row (T10), which version 26 migrates: Random (0 to
 * 120 in steps of 10), then 0% to 120% in steps of 10. */
#define TM_GRABS_PERCENT_RANDOM 0
#define TM_GRABS_PERCENT_COUNT 14
#define TM_GRABS_PERCENT_STEP 10
/* What a CPU that doesn't move does: stands, holds shield, any of them, or
 * (T11) spotdodges over and over. Spotdodge is appended, so the first three keep
 * their values; the menu lists Random, Stand, Spotdodge, Shield (Standing_Saved
 * in grabercise.c). */
enum TMGrabsStanding {
    TM_GRABS_STAND, TM_GRABS_SHIELD, TM_GRABS_STAND_RANDOM, TM_GRABS_SPOTDODGE, TM_GRABS_STANDING_COUNT
};
/* Which CPUs move: half of them (Random), none, or all. */
enum TMGrabsMovement {
    TM_GRABS_MOVEMENT_RANDOM, TM_GRABS_MOVEMENT_STILL, TM_GRABS_MOVEMENT_MOVING, TM_GRABS_MOVEMENT_COUNT
};
/* How the CPU DIs Hit mode's throws and hits, the Training Lab's Trajectory DI
 * choices but its custom ones. Stored as itself, so None, the default, is 0.
 * None and Natural (a random way of eight) were CPU DI's None and Random, its
 * first two, so they keep 0 and 1; the menu lists None, Random, Inwards,
 * Outwards, Natural, Ambiguous Only, Ambiguous Mixup (TDI_Saved in
 * grabercise.c). The two Ambiguous choices (T11) took the spare 5 and 6 with
 * no migration. Its 3 bits leave room for 8. */
enum TMGrabsDI {
    TM_GRABS_DI_NONE, TM_GRABS_DI_NATURAL, TM_GRABS_DI_IN, TM_GRABS_DI_OUT, TM_GRABS_DI_RANDOM,
    TM_GRABS_DI_AMBIGUOUS, TM_GRABS_DI_AMBIGUOUS_MIXUP, TM_GRABS_DI_COUNT
};
/* Smash DI inputs each hit: 0 to 7, as the Training Lab's Smash DI Amount. */
#define TM_GRABS_SDI_AMOUNT_COUNT 8
/* Which way they go: Auto follows CPU DI; Away and Towards are from you. */
enum TMGrabsSDIDir {
    TM_GRABS_SDI_AUTO, TM_GRABS_SDI_RANDOM, TM_GRABS_SDI_AWAY, TM_GRABS_SDI_TOWARD, TM_GRABS_SDI_LEFT,
    TM_GRABS_SDI_RIGHT, TM_GRABS_SDI_UP, TM_GRABS_SDI_DOWN, TM_GRABS_SDI_DIR_COUNT
};
/* The C-stick's ASDI: Auto leaves it to CPU DI's stick. */
enum TMGrabsASDI {
    TM_GRABS_ASDI_AUTO, TM_GRABS_ASDI_AWAY, TM_GRABS_ASDI_TOWARD, TM_GRABS_ASDI_LEFT, TM_GRABS_ASDI_RIGHT,
    TM_GRABS_ASDI_UP, TM_GRABS_ASDI_DOWN, TM_GRABS_ASDI_COUNT
};
/* Target Practice (T10): its timed best, Free Practice and SH Double Lasers,
 * in word 80's spare bits 10..19, and Hop Peak Lines, appended, in bit 29,
 * all with no version bump. Every migration to 23 zeroes the word and every
 * default is 0 (no best, timed runs, single targets, no lines), so each is
 * stored as itself. Only a version 23 or later record owns them. FH Multi
 * Lasers, appended after, is word 12's retired bits 6..8, which version 24
 * claims by zeroing them: only a version 24 record owns it, and 0 is Off.
 * Double Jump Height, appended after that, is word 80 bit 30, owned and
 * stored the way Hop Peak Lines is: 0 is Off. The Hop Peak Lines' colors,
 * appended after that, had no room left: version 25 appends word 84, and they
 * are its bits 0..3 (short hop) and 4..7 (full hop). Only a version 25 record
 * owns them. Target Pointers, appended after, is word 84 bit 8, On by
 * default, stored as its distance from On the way the colors are, so 0 is On.
 * Lowest Laser Lines, appended after, is word 84 bits 9..12: Off (0, the
 * default) or a line color plus one, stored as itself. Target Size (Single) and
 * Target Size (Combo) (T11), appended after that, found no room in the record:
 * they're the global flags word's byte 3 bits 3..4 and 5..6 (no bump), each
 * stored as its distance from its default (Tiny and Small), so the word's zeros
 * read as those. A stored 3 isn't a size and reads as the default. */
enum TMTargetsPreference { TM_TARGETS_BEST, TM_TARGETS_FREE_PRACTICE, TM_TARGETS_SHDL, TM_TARGETS_LINES,
                           TM_TARGETS_FULL_HOP, TM_TARGETS_DOUBLE_JUMP, TM_TARGETS_SH_COLOR, TM_TARGETS_FH_COLOR,
                           TM_TARGETS_POINTERS, TM_TARGETS_LOW_LINE, TM_TARGETS_SIZE, TM_TARGETS_COMBO_SIZE,
                           TM_TARGETS_PREF_COUNT };
/* How big a target is (TargetRadii in targets.c): Target Size (Single)'s for
 * single targets, Tiny by default, and Target Size (Combo)'s for SH pairs and
 * FH combos, Small by default. */
enum TMTargetsSize { TM_TARGETS_SIZE_TINY, TM_TARGETS_SIZE_SMALL, TM_TARGETS_SIZE_ACTUAL, TM_TARGETS_SIZE_COUNT };
#define TM_TARGETS_SIZE_DEFAULT TM_TARGETS_SIZE_TINY
#define TM_TARGETS_COMBO_SIZE_DEFAULT TM_TARGETS_SIZE_SMALL
/* A Hop Peak Line's base color: the OSD palette's White..Lavender, value v
 * being TM_COLOR_WHITE + v. Each is stored as its distance from its default,
 * Sky Blue for the short hop's and Gray for the full hop's, so word 84's zeros
 * read as those. A stored 15 isn't a color and reads as the default. (Orange
 * and Teal until T11, so a color picked before then reads shifted.) */
#define TM_TARGETS_COLOR_COUNT (TM_COLOR_COUNT - TM_COLOR_WHITE)
#define TM_TARGETS_SH_COLOR_DEFAULT (TM_COLOR_SKY_BLUE - TM_COLOR_WHITE)
#define TM_TARGETS_FH_COLOR_DEFAULT (TM_COLOR_GRAY - TM_COLOR_WHITE)
static inline unsigned TM_LineDefault(unsigned line) {
    return line == TM_LINE_DOUBLE_JUMP ? TM_LINE_DOUBLE_JUMP_DEFAULT : line == TM_LINE_FULL_HOP ? TM_TARGETS_FH_COLOR_DEFAULT :
        line == TM_LINE_SHORT_HOP ? TM_TARGETS_SH_COLOR_DEFAULT : line == TM_LINE_DASH ? TM_LINE_DASH_DEFAULT :
        line == TM_LINE_WAVEDASH ? TM_LINE_WAVEDASH_DEFAULT : TM_LINE_DROP_DEFAULT;
}
/* Lowest Laser Lines: 0 Off, else line color value - 1 (White 1..Lavender 15). */
#define TM_TARGETS_LOW_LINE_COUNT (TM_TARGETS_COLOR_COUNT + 1)
/* FH Multi Lasers as saved: Off, every combo at random, or one combo every
 * spawn. High-Low took Peak-Low's value, and High-Lowest's (6), which nothing
 * writes now, reads as High-Low too. The menu lists High-Medium before
 * High-Low (FullHopToSaved in targets.c). */
enum TMTargetsFullHop {
    TM_TARGETS_FH_OFF, TM_TARGETS_FH_ALL, TM_TARGETS_FH_HI_HI_LOW, TM_TARGETS_FH_HIGH_MEDHIGH,
    TM_TARGETS_FH_HIGH_LOW, TM_TARGETS_FH_HIGH_MEDIUM, TM_TARGETS_FH_OLD_HIGH_LOWEST, TM_TARGETS_FH_COUNT
};
/* The best is 8 bits. A target takes a laser's flight and usually a jump, so
 * a minute is nowhere near 255. */
#define TM_TARGETS_BEST_MAX 255
/* Up-B Sweetspot: Enable Line Guides (default On), Marth (Forward Smash / Down
 * Tilt / Off, with its top bit in word 56) and Camera (Normal / Zoomed Out), in
 * word 68 (version 20), B0XX Angles (default Off, T10) in word 72 bit 28, and
 * Landing Line (default Off, T10) in word 80 bit 28. Landing Line is appended,
 * though the menu lists it third; each row's bits are its own, wherever it sits. */
enum TMUpBSweetspotPreference { TM_UPB_GUIDES, TM_UPB_B0XX, TM_UPB_MARTH, TM_UPB_CAMERA, TM_UPB_LANDING,
                                TM_UPB_PREF_COUNT };
enum TMUpBMarth { TM_UPB_MARTH_FSMASH, TM_UPB_MARTH_DTILT, TM_UPB_MARTH_OFF, TM_UPB_MARTH_COUNT };
/* Edgeguard Side choices as saved: which ledge each attempt uses. The menu lists
 * them Left, Right, Random (edgeguard.h), but 0 stays Random for older saves. */
enum { TM_EG_SIDE_RANDOM, TM_EG_SIDE_LEFT, TM_EG_SIDE_RIGHT, TM_EG_SIDE_COUNT };
#define TM_EG_KB_HEIGHT_COUNT 7 /* Random, five heights, Custom. */
#define TM_EG_KB_DISTANCE_COUNT 5 /* Random, four distances. */
/* Edgeguard Camera choices, in menu order. Zoomed Out was the only zoom until
 * T11, so it keeps its stored 1 and Half Zoomed Out is stored as 2
 * (settings_extension.c). */
enum { TM_EG_CAMERA_NORMAL, TM_EG_CAMERA_HALF, TM_EG_CAMERA_ZOOMED_OUT, TM_EG_CAMERA_COUNT };
/* Edgeguard Player Position choices, ledge to center. Close is the original spot. */
enum { TM_EG_POSITION_AT_LEDGE, TM_EG_POSITION_CLOSE, TM_EG_POSITION_HALFWAY,
    TM_EG_POSITION_MID_STAGE, TM_EG_POSITION_COUNT };
#define TM_LEDGE_DEFAULT_RESET 1
#define TM_LEDGE_DEFAULT_DELAY 1
#define TM_LEDGE_DEFAULT_TIPS 1
#define TM_EGGS_DEFAULT_DAMAGE 12
#define TM_EGGS_DEFAULT_VELOCITY 1

extern const uint8_t TMSettings_OSDIDs[TM_SETTINGS_OSDS];
static inline unsigned TMSettings_OSDCategoryID(unsigned slot) {
    return slot < TM_SETTINGS_OSDS ? TMSettings_OSDIDs[slot] :
        slot == TM_SETTINGS_OSDS ? TM_GLOBAL_ASMASH_RELEASE_ID : TM_GLOBAL_ACT_OO_ATTACK_ID;
}
static inline int TMSettings_OSDCategorySlot(unsigned id) {
    for (unsigned slot = 0; slot < TM_OSD_CATEGORIES; ++slot)
        if (TMSettings_OSDCategoryID(slot) == id) return slot;
    return -1;
}
/* Fixed Grid positions: every category plus the Fox/Falco JC Shine cell. The
 * stored index is the runtime slot, so JC Shine (TM_OSD_CATEGORIES) must move
 * to a fixed index before another category is appended. */
#define TM_OSD_GRID_SLOTS (TM_OSD_CATEGORIES + 1)
#define TM_OSD_GRID_POSITIONS 30 /* Six rows of five on one page. */
#define TM_EDITOR_PAGES 3
#define TM_EDITOR_GRID_PAGE 2 /* Fixed Grid OSD Positions: page 0's OSD rows, editing positions. */
#define TM_EDITOR_ROWS 29
#define TM_GRID_JC_SHINE_ROW 32 /* Editor-only logical rows on the positions page. */
#define TM_GRID_RESET_ROW 33
extern const uint8_t TMSettings_EditorIDs[TM_EDITOR_PAGES][TM_EDITOR_ROWS];
/* Physical RSS row -> setting binding on one Global Settings page. */
int TMSettings_EditorIDFor(unsigned page, unsigned native_row);
int TMSettings_EditorID(unsigned native_row); /* Page 0. */
int TMSettings_NativeFlag(unsigned row);
void TMSettings_Init(uint8_t record[TM_SETTINGS_SIZE]);
int TMSettings_Prepare(uint8_t record[TM_SETTINGS_SIZE], int owns_save);
uint32_t TMSettings_Read(const uint8_t record[TM_SETTINGS_SIZE], unsigned field, unsigned index);
int TMSettings_Write(uint8_t record[TM_SETTINGS_SIZE], unsigned field, unsigned index, uint32_t value);

/* One runtime service in eventMenu.dat; event modules call it through EventVars. */
typedef struct TMSettingsAPI {
    uint32_t (*get)(unsigned field, unsigned index);
    void (*set)(unsigned field, unsigned index, uint32_t value);
    int (*status)(void);
} TMSettingsAPI;

uint32_t Settings_Get(unsigned field, unsigned index);
void Settings_Set(unsigned field, unsigned index, uint32_t value);
int Settings_Status(void);
void Settings_CommitPending(void);
/* cpu_default: the CPU (CKIND_*) a restricted CPU list starts on when the saved
 * one isn't on it; 0 (or one not on the list) takes the list's lowest ID. */
void Settings_Characters(unsigned save, int hmn_mask, int cpu_mask, int cpu_selectable, int cpu_default);
void Settings_RestoreCharacters(void);
/* humans: 1 opens you and two CPUs (your teammate and the enemy), 2 opens you,
 * a second human and a CPU (Passing Practice Co-op). */
void Settings_OpenTeamSelect(int humans);
void Settings_SaveTeamSelect(void);
void Settings_LoadDoorForms(void);
void Settings_ApplyDoorForms(void);
int Settings_DoorCharacter(int door, int kind);
/* What an event's character select and legacy events ask for. The ASM hooks pass
 * these numbers, and all of them share one rtoc slot. */
enum TMCharacterStep {
    TM_CHARACTERS_RESTORE, TM_CHARACTERS_SAVE, TM_CHARACTERS_OPEN,
    TM_CHARACTERS_NOTE_FORMS, TM_CHARACTERS_KEEP_FORMS, TM_CHARACTERS_CPU, TM_CHARACTERS_CSS_LOADED,
};
int Settings_EventCharacters(unsigned step);
void Settings_ResetEventRecords(void *card);
void *Settings_EventScoreSlot(unsigned event);
unsigned Events_ScoreIndex(unsigned page, unsigned event);
/* An event's index on its own page: itself on a categorized page, and on All
 * Events the index its descriptor has on its own page. */
unsigned Events_HomeEvent(unsigned page, unsigned event);

#endif
