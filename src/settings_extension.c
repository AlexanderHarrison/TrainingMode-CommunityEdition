#include "settings_extension.h"
#include "cpu_ground_actions.h"
#include "cpu_air_attacks.h"
#include "ledgechase_logic.h"
#include "shield_training.h"
#include <string.h>

typedef struct ExtensionPreference { uint8_t shift, width; uint16_t count, initial; } ExtensionPreference;
/* Player Distance's Random (T10) needs a third bit: word 9's spare bit 15 is
 * its top bit (see top_bit). No version bump: no record ever wrote that bit,
 * so saved distances keep their meaning, and v1 migration clears it. Player
 * Side (T10) takes byte 50 bits 3..4 (word 48 bits 19..20), see
 * preference_offset. CPU Followup Action (T10) grew out of Spotdodge
 * Punish's one bit, word 9 bit 14, which stays its low bit, so a saved Off or
 * On still reads as None or Spotdodge. Its high bits are word 80's spare bits
 * 4..5 (see TECH_FOLLOWUP_HIGH_SHIFT). */
static const ExtensionPreference tech_preferences[TM_TECHCHASE_PREF_COUNT] = {
    {0,4,TM_TECHCHASE_PRESET_COUNT,0}, {4,1,2,0}, {5,1,2,1}, {6,2,3,0},
    {8,2,3,0}, {10,2,3,0}, {12,2,4,0}, {14,1,TM_TECHCHASE_FOLLOWUP_COUNT,0}, {16,3,8,7},
    {19,2,4,0}, {21,2,TM_TECHCHASE_DISTANCE_COUNT,0}, {19,2,TM_TECHCHASE_SIDE_COUNT,0},
};
/* The Lava Overlay bit is word 20's former padding: every record that owns
 * word 20 (version 11 on) zeroed it, so no version bump is needed. Remove
 * Fleshy Pillars takes word 9's padding bit 23 the same way: every record
 * started with it zero, and migrations only keep it. */
static const ExtensionPreference under_fire_preferences[TM_UNDERFIRE_PREF_COUNT] = {{18,1,2,0}, {19,1,2,0}, {21,1,2,0}, {23,1,2,0}};
/* Side-B Sweetspot's Double-Jump Height Indicator takes the next bit of that
 * zeroed padding, word 20 bit 22, also without a version bump. */
static const ExtensionPreference sweetspot_dj_preference = {22,1,2,0};
/* Its Success Criteria and Knockback take bits 26..29 of the same padding,
 * which nothing ever wrote, so zero reads as Sweetspot and Random. Marth (T10)
 * takes word 72's last spare bit, 31, with no version bump: every migration to
 * 21 zeroed it, and Down Tilt, the default, is 0. */
static const ExtensionPreference sweetspot_preferences[TM_SWEETSPOT_PREF_COUNT] = {
    {26,1,TM_SWEETSPOT_SUCCESS_COUNT,0}, {27,3,TM_SWEETSPOT_KNOCKBACK_COUNT,0},
    {31,1,TM_SWEETSPOT_MARTH_COUNT,0},
};
/* The global Blast Zone Overlay flag takes the last bit of that padding, word
 * 20 bit 23 (byte 22 bit 7), the same way. */
#define BLAST_ZONES_BYTE 22
#define BLAST_ZONES_BIT 0x80u
/* Position and height occupy byte 35 (word at 32, bits 24..30). Lowest Laser
 * Lines (T10), appended after, is back in word 12 next to the toggles: bit 15,
 * one of the retired bits every migration to version 24 zeroes (see
 * RETIRED_LEDGE_BITS), with no version bump. Off, the default, is 0, and only
 * a version 24 or later record owns it. */
#define LOW_LASER_LOW_LINE_SHIFT 15
static const ExtensionPreference low_laser_preferences[TM_LOW_LASER_PREF_COUNT] = {
    {20,1,2,1}, {21,1,2,0}, {24,4,10,0}, {28,3,5,0}, {LOW_LASER_LOW_LINE_SHIFT,1,2,0},
};
/* Samus Pattern (T11), appended after word 16 filled, is word 84's bits
 * 29..30 (POWERSHIELD_PATTERN_SHIFT, above Grabs-ercise's ASDI), with no
 * version bump: Short Hop, its default, is stored as 0, so the zeros every
 * migration to 25 writes read as Short Hop, and only a version 25 record owns
 * it. A stored 3 isn't a choice: the repair pass sets it back to Short Hop, as
 * it does Escape ICs Grab's Handoff, so a later pattern can take it with no
 * migration. */
#define POWERSHIELD_PATTERN_SHIFT 29
/* Laser Height became a range (T11), Min and Max, which needs 10 values: its
 * 3 bits keep their old meanings (TMPowershieldHeight) and its top bit is word
 * 88's bit 31 (POWERSHIELD_HEIGHT_TOP_BIT, see top_bit), which only a version
 * 26 or later record owns: an older one reads the low bits alone. Laser
 * Pattern (T11) is word 88's bits 28..30, under that top bit, and Falco
 * Position (T11) word 80's bits 0..2, which version 26 freed, each with no
 * version bump: their defaults, Short Hop and Right, are stored as 0, so the
 * zeros every migration to 26 writes read as the defaults, and only a version
 * 26 or later record owns them. A stored 10 to 15 height or 7 pattern isn't a
 * choice: the repair pass sets it back to the default. Every position is one.
 * CPU Hop Peak Lines, CPU Vulnerability and Powershield Bubble (T11) aren't in
 * the record: they're the second global word's (globals2), so the table stops
 * before them. */
#define POWERSHIELD_LASER_PATTERN_SHIFT 28
#define POWERSHIELD_POSITION_SHIFT 0
#define POWERSHIELD_RECORD_ROWS TM_PS_CPU_LINES
static const ExtensionPreference powershield_preferences[POWERSHIELD_RECORD_ROWS] = {
    {0,2,4,0}, {2,6,61,0}, {8,6,61,20}, {14,3,TM_PS_HEIGHT_COUNT,TM_PS_HEIGHT_ANY},
    {17,1,2,0}, {18,2,4,0}, {20,1,2,1}, {21,1,2,1},
    {22,1,2,0}, {23,1,2,1},
    {POWERSHIELD_PATTERN_SHIFT,2,TM_PS_SAMUS_PATTERN_COUNT,TM_PS_SAMUS_SHORT_HOP},
    {POWERSHIELD_LASER_PATTERN_SHIFT,3,TM_PS_LASER_PATTERN_COUNT,TM_PS_LASER_SHORT_HOP},
    {POWERSHIELD_POSITION_SHIFT,3,TM_PS_POSITION_COUNT,TM_PS_POS_RIGHT},
};
#define IS_POWERSHIELD_WORD_84(field,index) ((field)==TM_SETTING_POWERSHIELD && (index)==TM_PS_SAMUS_PATTERN)
#define IS_POWERSHIELD_WORD_88(field,index) ((field)==TM_SETTING_POWERSHIELD && (index)==TM_PS_LASER_PATTERN)
#define IS_POWERSHIELD_WORD_80(field,index) ((field)==TM_SETTING_POWERSHIELD && (index)==TM_PS_POSITION)
typedef char TMExtension_PowershieldPattern[(TM_PS_SAMUS_PATTERN==TM_PS_OVERLAY+1 &&
    TM_PS_SAMUS_SHORT_HOP==0 && TM_PS_SAMUS_PATTERN_COUNT<=1u<<2 && POWERSHIELD_PATTERN_SHIFT+2<=31) ? 1 : -1];
typedef char TMExtension_PowershieldT11Rows[(TM_PS_LASER_PATTERN==TM_PS_SAMUS_PATTERN+1 &&
    TM_PS_POSITION==TM_PS_LASER_PATTERN+1 && TM_PS_CPU_LINES==TM_PS_POSITION+1 &&
    TM_PS_BUBBLE==TM_PS_CPU_VULN+1 && TM_PS_PREF_COUNT==TM_PS_BUBBLE+1 &&
    TM_PS_LASER_SHORT_HOP==0 && TM_PS_LASER_PATTERN_COUNT<=1u<<3 && POWERSHIELD_LASER_PATTERN_SHIFT+3==31 &&
    TM_PS_POS_RIGHT==0 && TM_PS_POSITION_COUNT==1u<<3 && POWERSHIELD_POSITION_SHIFT+3<=4 &&
    TM_PS_HEIGHT_ANY==0 && TM_PS_HEIGHT_HIGH==4 && TM_PS_HEIGHT_COUNT<=1u<<4) ? 1 : -1];
/* Appended word at bytes 20..23; older settings retain all of their bits. */
static const ExtensionPreference reversal_preferences[TM_REV_PREF_COUNT] = {
    {0,4,REV_ACTION_COUNT,0}, {4,2,4,0}, {6,1,2,0}, {7,1,2,0}, {8,1,2,0},
};
static const ExtensionPreference attack_shield_preferences[TM_AOS_PREF_COUNT] = {
    {9,4,AOS_ACTION_COUNT,0}, {13,3,5,0}, {16,1,2,1}, {17,2,4,0}, {19,1,2,0},
};
static const ExtensionPreference ledge_preferences[TM_LEDGECHASE_PREF_COUNT] = {
    {0,2,4,0}, {2,1,2,0}, {3,3,7,0}, {24,4,LC_PRESET_COUNT,0},
    {9,3,5,1}, {12,3,8,7}, {24,6,CPU_GROUND_ACTION_COUNT,0},
    {28,4,CPU_AIR_ATTACK_COUNT,0},
    {22,2,LC_ENTRY_COUNT,LC_ENTRY_JUMP}, {30,2,LC_HOP_HEIGHT_COUNT,LC_HOP_LOW},
};
/* Version 18 appends bytes 52..63, three words: 52 the Custom Hit Strength
 * ranges, 56 the percents, 60 Hit Strength and the recovery masks. Version 19
 * appends word 64: the recovery masks of the CPUs added after Marth. Each
 * mask's initial value is its recovery menu's defaults in recovery.c.
 * Player Position takes word 60's spare bits 30..31, which every record that
 * owns word 60 zeroed. It is stored as an offset from Close so those zero bits
 * read as Close, the original spot, with no version bump. Camera takes word
 * 56's spare bit 30 the same way: zero is Normal. Its Half Zoomed Out (T11)
 * found no room in the record, so it's a top bit in the global flags word
 * (EG_CAMERA_TOP_BIT). Side takes word 20's spare
 * bits 24..25: zero is Random. Word 20's padding is kept through migrations,
 * so only a Settings_Set writes Side; an invalid 3 reads as Random. The Player
 * and CPU Up-B Overlays (T10) take word 12's bits 16..17, two of the retired
 * bits every migration to version 24 zeroes (see RETIRED_LEDGE_BITS), with no
 * version bump: Off, the default, is 0, and only a version 24 or later record
 * owns them. */
#define EDGEGUARD_OFFSET 52
#define EDGEGUARD_SIZE 12
#define EDGEGUARD2_OFFSET 64
#define EDGEGUARD2_SIZE 4
#define EDGEGUARD_UPB_OVERLAY_OFFSET 12
#define EDGEGUARD_UPB_OVERLAY_SHIFT 16
static const ExtensionPreference edgeguard_preferences[TM_EG_PREF_COUNT] = {
    {0,9,301,100}, {9,9,301,120}, {18,7,91,45}, {25,7,91,60},
    {0,10,999,0}, {10,10,1000,50}, {20,10,1000,80},
    {0,3,TM_EG_KB_HEIGHT_COUNT,1}, {3,6,64,1}, {9,6,64,1}, {15,6,64,7}, {21,5,32,3}, {26,4,16,3},
    /* word 64: Yoshi, Peach, Luigi, Dr. Mario, Ice Climbers, Jigglypuff, Samus */
    {0,5,32,7}, {5,5,32,7}, {10,5,32,7}, {15,5,32,3}, {20,3,8,3}, {23,4,16,15}, {27,5,32,15},
    /* word 60 again: Player Position */
    {30,2,TM_EG_POSITION_COUNT,TM_EG_POSITION_CLOSE},
    /* word 56 again: Camera */
    {30,1,TM_EG_CAMERA_COUNT,0},
    /* word 20: Side */
    {24,2,TM_EG_SIDE_COUNT,TM_EG_SIDE_RANDOM},
    /* word 68: Fox's and Falco's side-B rows after their first six, Knockback Distance */
    {19,5,32,0}, {24,5,32,0}, {29,3,TM_EG_KB_DISTANCE_COUNT+1,0},
    /* word 72: Firefox To Ledge, Firebird To Ledge, Luigi's Up B Sweetspot and
     * Backflip Jump Sweetspot */
    {10,1,2,0}, {11,1,2,0}, {12,2,4,0},
    /* word 12: Player and CPU Up-B Overlay */
    {EDGEGUARD_UPB_OVERLAY_SHIFT,1,2,0}, {EDGEGUARD_UPB_OVERLAY_SHIFT+1,1,2,0},
};
/* Version 20 appends word 68: 2v1 Grab Punish's menu in bits 0..13 and Up-B
 * Sweetspot's in bits 16..18. Every record that owns word 68 zeroed the rest,
 * so Edgeguard's spacie side-B masks took bits 19..28, its Knockback Distance
 * bits 29..31, and Grab Punish's Release Hit = Success bit 13 and your team bits
 * 14..15, with no version bump (zero is the default, Red, or a save from before
 * Distance). */
#define EVENT_MENUS_OFFSET 68
#define EVENT_MENUS_SIZE 4
/* Version 21 appends word 72: P3's and P4's last characters on Grab Punish's
 * team select, in bits 0..9. Every migration to 21 zeroes it, so the spare bits
 * 10..31 are free for a setting whose default is 0, with no version bump, which
 * is how Edgeguard's newer recovery rows took bits 10..13. */
#define TEAM_CHARACTERS_OFFSET 72
#define TEAM_CHARACTERS_SIZE 4
#define GP_MASH_RELEASE_SHIFT 31
static const ExtensionPreference grab_punish_preferences[TM_GP_PREF_COUNT] = {
    {0,3,TM_GP_LOCATION_COUNT,0}, {3,3,TM_GP_LOCATION_COUNT,0},
    {6,3,TM_GP_PERCENT_COUNT,TM_GP_DEFAULT_PERCENT},
    /* Teammate Percent takes the top bits of the human costume's byte, word 48
     * bits 21..23, the way Egg Counter Position took the CPU costume's. Zero is
     * 0%, the teammate's old fixed percent. */
    {21,3,TM_GP_PERCENT_COUNT,0},
    {9,2,TM_GP_MASH_COUNT,TM_GP_DEFAULT_MASH},
    /* Release Hit = Success is stored inverted: it used to default to Off, so a
     * clear bit reads as its default, On, in saves that never touched it. */
    {11,2,TM_GP_FACING_COUNT,0}, {13,1,2,1},
    /* The teams take word 68's last spare bits and word 20's. Zero is Red, and
     * the event never puts the enemy on your team, so a fresh save is Red vs Blue.
     * Word 20's padding is kept through migrations, as for Edgeguard's Side, so
     * only a match writes the enemy's team, and an invalid 3 reads as Red. */
    {14,2,TM_GP_TEAM_COUNT,0}, {30,2,TM_GP_TEAM_COUNT,0},
    {0,5,TM_GP_CHARACTER_COUNT,0}, {5,5,TM_GP_CHARACTER_COUNT,0},
    /* Mash Out Release (T11): the record's word 84 bit 31 and, for its top
     * bit, word 80 bit 31 (GP_MASH_RELEASE_TOP_BIT), two of the last three
     * spare bits, with no version bump. Stored as itself: Ground, its default
     * and what the enemy always did before, is 0, so the zeros every record
     * that owns both words has there read as Ground. Only a version 25 or
     * later record owns word 84 (TMExtension_Read). A stored 3 isn't a choice,
     * and the repair pass sets it back to Ground. */
    {GP_MASH_RELEASE_SHIFT,1,TM_GP_MASH_RELEASE_COUNT,0},
};
/* Enemy Percent, Teammate Percent and CPU Mashing outgrew their fields, and the
 * bits next to them are taken, so each keeps its top bit in word 32's spare
 * bits: 22 and 23 (byte 34 bits 6-7) and 31 (byte 35 bit 7). Every record that
 * owns word 68 has those clear, so saved values keep their meaning with no
 * version bump. Up-B Sweetspot's Marth did the same with word 56's spare bit 31
 * (byte 59 bit 7). This returns the top bit's place in the record, byte * 8 +
 * bit. Zero means the row has no top bit. */
#define GP_TOP_BITS_OFFSET 32
#define RECORD_BIT(offset,bit) ((offset)*8+(bit))
typedef char TMExtension_GrabPunishTopBits[(TM_GP_PERCENT_COUNT<=16 && TM_GP_MASH_COUNT<=8) ? 1 : -1];
typedef char TMExtension_UpBMarthTopBit[(TM_UPB_MARTH_COUNT<=4) ? 1 : -1];
/* Grabs-ercise's CPU DI outgrew its 2 bits in T11 the same way, and
 * Late Frames OSD is right above them: its top bit is word 84's bit 19, which
 * no record ever wrote (GRABS_DI_TOP_SHIFT, checked against the word below). */
#define GRABS_DI_TOP_BIT RECORD_BIT(84,19)
typedef char TMExtension_GrabsDITopBit[(TM_GRABS_DI_COUNT<=8) ? 1 : -1];
/* Powershield's Laser Height range (T11) the same way: word 88's bit 31, above
 * Laser Pattern. Only a version 26 or later record owns it (TMExtension_Read). */
#define POWERSHIELD_HEIGHT_TOP_BIT RECORD_BIT(88,31)
/* Grab Punish's Mash Out Release (T11) the same way: word 80's bit 31, which no
 * record ever wrote, above Double Jump Height (checked against the word below). */
#define GP_MASH_RELEASE_TOP_BIT RECORD_BIT(80,31)
typedef char TMExtension_GrabPunishReleaseTopBit[(TM_GP_MASH_RELEASE_COUNT<=4) ? 1 : -1];
static unsigned top_bit(unsigned field,unsigned index) {
    if(field==TM_SETTING_TECHCHASE) return index==TM_TECHCHASE_DISTANCE?RECORD_BIT(9,15):0;
    if(field==TM_SETTING_UPB_SWEETSPOT) return index==TM_UPB_MARTH?RECORD_BIT(56,31):0;
    if(field==TM_SETTING_GRABERCISE) return index==TM_GRABS_DI?GRABS_DI_TOP_BIT:0;
    if(field==TM_SETTING_POWERSHIELD) return index==TM_PS_HEIGHT?POWERSHIELD_HEIGHT_TOP_BIT:0;
    if(field!=TM_SETTING_GRAB_PUNISH) return 0;
    return index==TM_GP_PERCENT?RECORD_BIT(GP_TOP_BITS_OFFSET,22):index==TM_GP_MATE_PERCENT?RECORD_BIT(GP_TOP_BITS_OFFSET,23):
        index==TM_GP_MASH?RECORD_BIT(GP_TOP_BITS_OFFSET,31):index==TM_GP_MASH_RELEASE?GP_MASH_RELEASE_TOP_BIT:0;
}
/* Marth was Tipper / Off, one bit. The menu is now Forward Smash, Down Tilt,
 * Off, so a saved Off keeps its 1 and Down Tilt takes the top bit. */
#define UPB_MARTH_STORED(value) ((value)?3-(value):0)
/* B0XX Angles (T10) takes word 72's spare bit 28 with no version bump: every
 * migration to 21 zeroed it, and its default, Off, is 0. Landing Line (T10)
 * takes word 80's bit 28 the same way (every migration to 23 zeroes word 80),
 * so only a version 23 record owns it. */
#define UPB_LANDING_SHIFT 28
static const ExtensionPreference upb_sweetspot_preferences[TM_UPB_PREF_COUNT] = {
    {16,1,2,1}, {28,1,2,0}, {17,1,TM_UPB_MARTH_COUNT,0}, {18,1,2,0}, {UPB_LANDING_SHIFT,1,2,0},
};
/* Passing Practice CPU Partner's menu takes word 72's spare bits 14..27, then 29 and 30
 * for Reset If Hitstun Ends and Your Facing (bit 28 is Up-B Sweetspot's, and
 * 31 Side-B Sweetspot's Marth), with
 * no version bump: every migration to 21 zeroed them. Each row is stored as its
 * distance from its default, so those zeros read as the defaults; a stored
 * value past the row's choices reads as invalid (count) and is repaired. */
static const ExtensionPreference passing_preferences[TM_PASS_PREF_COUNT] = {
    {14,3,TM_PASS_AERIAL_COUNT,TM_PASS_DEFAULT_AERIAL}, {17,5,TM_PASS_PERCENT_COUNT,TM_PASS_DEFAULT_PERCENT},
    {22,1,TM_PASS_MODE_COUNT,0}, {29,1,TM_PASS_HITSTUN_COUNT,0},
    {23,3,TM_PASS_DISTANCE_COUNT,TM_PASS_DEFAULT_DISTANCE}, {26,2,TM_PASS_SIDE_COUNT,0},
    {30,1,TM_PASS_FACING_COUNT,0},
};
#define PASS_STORED(p,value) (((value)+(p)->count-(p)->initial)%(p)->count)
#define PASS_READ(p,stored) ((stored)<(p)->count?((stored)+(p)->initial)%(p)->count:(p)->count)
/* Version 22 appends word 76: Escape Samus Up-B's menu in bits 0..10 (Your
 * Position, Distance, Samus Side, Your Percent) and Escape ICs Grab's in bits
 * 11..15 (Your Percent). Escape Samus's Goal, added after, takes bit 31 with
 * no version bump: Escape, its default, is stored as 0. Each row is stored as its distance from its default,
 * the way Passing Practice CPU Partner's are, so the zeros every migration to 22 writes
 * read as the defaults, and bits 16..31 can take a setting whose stored 0 is
 * its default with no version bump. */
#define ESCAPES_OFFSET 76
#define ESCAPES_SIZE 4
static const ExtensionPreference escape_samus_preferences[TM_ESC_SAMUS_PREF_COUNT] = {
    {0,2,TM_ESC_POSITION_COUNT,0}, {2,2,TM_ESC_DISTANCE_COUNT,TM_ESC_DEFAULT_DISTANCE},
    {4,2,TM_ESC_SIDE_COUNT,0}, {6,5,TM_ESC_PERCENT_COUNT,0}, {31,1,TM_ESC_GOAL_COUNT,0},
};
/* Escape ICs Grab's Handoff (T11) had no room in word 76: it's word 84's bits
 * 13..15 (ESCAPE_IC_HANDOFF_SHIFT), above Target Practice's Lowest Laser
 * Lines, with no version bump. None, its default, is stored as 0, the way word
 * 76's rows are, so the zeros every migration to 25 writes read as None. Only
 * a version 25 record owns it. Like word 76's rows, a stored value past the
 * choices is repaired to None (TMExtension_Prepare), so a later handoff can
 * take the next value with no migration: an older build sets it back to None. */
#define ESCAPE_IC_HANDOFF_SHIFT 13
/* Its Handoff Precision (T11) found no room in the record: it's the global
 * flags word's (global_precision, below). The record's rows end before it. */
#define ESCAPE_IC_RECORD_ROWS TM_ESC_IC_PRECISION
static const ExtensionPreference escape_ic_preferences[ESCAPE_IC_RECORD_ROWS] = {
    {11,5,TM_ESC_PERCENT_COUNT,0}, {ESCAPE_IC_HANDOFF_SHIFT,3,TM_ESC_IC_HANDOFF_COUNT,0},
};
#define IS_ESCAPE_IC_HANDOFF(field,index) ((field)==TM_SETTING_ESCAPE_IC && (index)==TM_ESC_IC_HANDOFF)
/* Version 23 (T10) appends word 80: Grabs-ercise's CPU Percent in bits 0..3,
 * stored as its distance from Random, its default, as word 76's rows are.
 * Every migration to 23 zeroes the word, so bits 4..31 can take a setting
 * whose stored 0 is its default with no version bump. Techchase's CPU
 * Followup Action took bits 4..5 for its high bits that way: an older record
 * reads only its low bit, word 9 bit 14, which is all it ever held. */
#define GRABS_OFFSET 80
#define GRABS_SIZE 4
#define TECH_FOLLOWUP_HIGH_SHIFT 4
#define TECH_FOLLOWUP_HIGH_MASK 3u
/* The global Invincibility Stoplight flag takes word 80 bit 6 (byte 80 bit 6)
 * the same way: Off is 0. Older records read it Off. */
#define ENDING_BYTE 80
#define ENDING_BIT 0x40u
/* So does Disable Dev Debug Menu, word 80 bit 9 (byte 81 bit 1),
 * above CPU Movement. Older records read Off. */
#define CONSOLE_OFF_BYTE 81
#define CONSOLE_OFF_BIT 0x02u
typedef char TMExtension_TechFollowupBits[(TM_TECHCHASE_FOLLOWUP_COUNT<=8) ? 1 : -1]; /* 1 + 2 bits. */
static int is_tech_followup(unsigned field,unsigned index) {
    return field==TM_SETTING_TECHCHASE && index==TM_TECHCHASE_FOLLOWUP;
}
/* Grabs-ercise (T10) takes word 76's bits 16..30 with no version bump: its
 * timed best (6 bits, 16-21), Success Criteria (22, which the best had before
 * T10 shipped), Free Practice (23), the movements (default On, so stored 0)
 * and Fighter Collision. Walk, Run, Traveling Dash Dance and Roll are bits
 * 24-27, Collision 28, and the in-place dash dances, added after, 29 and 30.
 * Bit 31 is Escape Samus's Goal. Standing CPU, which word 76 had no room for, is byte 51's
 * spare bits 3-4 (bits 27-28 of the word at 48, under Eggs-ercise's counter):
 * costume writes and repairs keep to the low 3 bits, so they're clear in every
 * record that owns the byte, and Random, the default, is stored as 0
 * (Spotdodge, T11, took the spare 3: GRABS_STANDING_STORED). CPU
 * Percent, added after, needed a version bump: it's word 80's bits 0..3. CPU
 * Movement, added after that, is word 80's bits 7..8 (above the Stoplight's
 * bit 6), with no bump: Random, its default, is stored as 0. CPU DI (T11),
 * added after that, is word 84's bits 16..17 (GRABS_DI_SHIFT, above Escape IC
 * Grab's Handoff), with no bump: None, its default, is stored as 0, so the
 * zeros every migration to 25 writes read as None, and only a version 25
 * record owns it. Late Frames OSD (T11), added after that, is word 84's bit
 * 18, the same way: On, its default, is stored as its distance from On, 0.
 * CPU DI switched to the Training Lab's choices (T11), five, so
 * it took bit 19 as its top bit (top_bit), and the other DI rows, appended
 * after, took bits 20..28 the same way: Smash DI Amount (0, the default, is
 * 0), Smash DI Direction and ASDI (Auto, the default, is 0). A stored value
 * past the choices (CPU DI's 7, ASDI's 7) reads as the default and isn't
 * repaired, so a later choice can take it with no migration: CPU DI's
 * Ambiguous Only and Ambiguous Mixup (T11) took its 5 and 6 that way.
 * CPU Percent became CPU Percent Min and Max (T11), 0% to 256% each, which
 * needed a version bump: version 26 appends word 88, the score slot Ledgechase
 * never used, and they're its bits 0..8 and 9..17 (GRABS_RANGE_OFFSET), each
 * stored as its distance from its default, 0% and 120%, like every other
 * Grabs-ercise row. Migrating to 26 turns the old row (Random, or 0% to 120%)
 * into the range, Random as 0% to 120% and a fixed percent as Min and Max
 * both, and zeroes its bits 0..3 in word 80, which are free now. TM_GRABS_PERCENT
 * has no bits: preference() leaves it out. A stored 257 to 511 reads as the
 * default. */
#define GRABS_MOVEMENT_SHIFT 7
#define GRABS_DI_SHIFT 16
#define GRABS_LATE_OSD_SHIFT 18
#define GRABS_DI_TOP_SHIFT 19
#define GRABS_SDI_AMOUNT_SHIFT 20
#define GRABS_SDI_DIR_SHIFT 23
#define GRABS_ASDI_SHIFT 26
#define GRABS_RANGE_OFFSET 88
#define GRABS_RANGE_SIZE 4
#define GRABS_RANGE_MAX_SHIFT 9
#define OLD_GRABS_PERCENT_MASK 15u /* Word 80 bits 0..3: CPU Percent in versions 23 to 25. */
static const ExtensionPreference grabercise_preferences[TM_GRABS_PREF_COUNT] = {
    {16,6,TM_GRABS_BEST_MAX+1,0}, {23,1,2,0}, {22,1,TM_GRABS_SUCCESS_COUNT,TM_GRABS_SUCCESS_THROW},
    {0,0,0,0}, /* TM_GRABS_PERCENT, retired. */
    {27,2,TM_GRABS_STANDING_COUNT,TM_GRABS_STAND_RANDOM},
    {24,1,2,1}, {25,1,2,1}, {26,1,2,1}, {29,1,2,1}, {30,1,2,1}, {27,1,2,1}, {28,1,2,0},
    {GRABS_MOVEMENT_SHIFT,2,TM_GRABS_MOVEMENT_COUNT,TM_GRABS_MOVEMENT_RANDOM},
    {GRABS_DI_SHIFT,2,TM_GRABS_DI_COUNT,TM_GRABS_DI_NONE}, {GRABS_LATE_OSD_SHIFT,1,2,1},
    {GRABS_SDI_AMOUNT_SHIFT,3,TM_GRABS_SDI_AMOUNT_COUNT,0}, {GRABS_SDI_DIR_SHIFT,3,TM_GRABS_SDI_DIR_COUNT,TM_GRABS_SDI_AUTO},
    {GRABS_ASDI_SHIFT,3,TM_GRABS_ASDI_COUNT,TM_GRABS_ASDI_AUTO},
    {0,9,TM_GRABS_PERCENT_RANGE_COUNT,TM_GRABS_PERCENT_MIN_DEFAULT},
    {GRABS_RANGE_MAX_SHIFT,9,TM_GRABS_PERCENT_RANGE_COUNT,TM_GRABS_PERCENT_MAX_DEFAULT},
};
/* Standing CPU keeps T10's bits: its first three choices stored as their
 * distance from Random, the default, among themselves (0 Random, 1 Stand,
 * 2 Shield), and Spotdodge (T11), appended, takes the spare 3, which read as
 * Random until then. PASS_STORED over four choices would move Stand and Shield. */
#define IS_GRABS_STANDING(field,index) ((field)==TM_SETTING_GRABERCISE && (index)==TM_GRABS_STANDING)
#define GRABS_STANDING_SPARE 3u
#define GRABS_STANDING_STORED(value) ((value)==TM_GRABS_SPOTDODGE?GRABS_STANDING_SPARE: \
    ((value)+GRABS_STANDING_SPARE-TM_GRABS_STAND_RANDOM)%GRABS_STANDING_SPARE)
#define GRABS_STANDING_READ(stored) ((stored)==GRABS_STANDING_SPARE?(unsigned)TM_GRABS_SPOTDODGE: \
    ((stored)+TM_GRABS_STAND_RANDOM)%GRABS_STANDING_SPARE)
typedef char TMExtension_GrabsStanding[(TM_GRABS_STAND_RANDOM<GRABS_STANDING_SPARE &&
    TM_GRABS_SPOTDODGE==GRABS_STANDING_SPARE && TM_GRABS_STANDING_COUNT==GRABS_STANDING_SPARE+1) ? 1 : -1];
/* Every T11 row in word 84: CPU DI to ASDI. */
#define IS_GRABS_WORD_84(field,index) ((field)==TM_SETTING_GRABERCISE && \
    (index)>=TM_GRABS_DI && (index)<=TM_GRABS_ASDI)
#define IS_GRABS_RANGE(field,index) ((field)==TM_SETTING_GRABERCISE && \
    ((index)==TM_GRABS_PERCENT_MIN || (index)==TM_GRABS_PERCENT_MAX))
typedef char TMExtension_GrabsRangeBits[(TM_GRABS_PERCENT_MIN==TM_GRABS_ASDI+1 &&
    TM_GRABS_PERCENT_MAX==TM_GRABS_PERCENT_MIN+1 && TM_GRABS_PREF_COUNT==TM_GRABS_PERCENT_MAX+1 &&
    TM_GRABS_PERCENT_RANGE_COUNT<=1u<<9 && TM_GRABS_PERCENT_MAX_DEFAULT<TM_GRABS_PERCENT_RANGE_COUNT &&
    TM_GRABS_PERCENT_MIN_DEFAULT==0 && GRABS_RANGE_MAX_SHIFT==9 && GRABS_RANGE_MAX_SHIFT+9<=32 &&
    (TM_GRABS_PERCENT_COUNT-2)*TM_GRABS_PERCENT_STEP<TM_GRABS_PERCENT_RANGE_COUNT &&
    TM_GRABS_PERCENT_COUNT<=OLD_GRABS_PERCENT_MASK+1) ? 1 : -1];
/* The old CPU Percent choice as the range: Random is 0% to 120%, a fixed
 * percent is Min and Max both. 14 and 15 weren't choices and read as Random. */
static unsigned old_percent_range(unsigned choice,unsigned index) {
    if(choice==TM_GRABS_PERCENT_RANDOM || choice>=TM_GRABS_PERCENT_COUNT)
        return index==TM_GRABS_PERCENT_MIN?0:(TM_GRABS_PERCENT_COUNT-2)*TM_GRABS_PERCENT_STEP;
    return (choice-1)*TM_GRABS_PERCENT_STEP;
}
/* Passing Practice Co-op (T11) takes word 88's spare bits 18..27, right above
 * Grabs-ercise's percent range, with no version bump: every migration to 26
 * zeroes word 88 before it writes the range. Each row is stored as its
 * distance from its default, as Passing Practice CPU Partner's are, so those zeros read
 * as the defaults. Only a version 26 record owns them; a stored value past a
 * row's choices reads as invalid and is repaired to its default. */
#define COOP_SHIFT 18
static const ExtensionPreference coop_preferences[TM_COOP_PREF_COUNT] = {
    {COOP_SHIFT,2,TM_COOP_SIDE_COUNT,0}, {COOP_SHIFT+2,1,TM_COOP_FACING_COUNT,0}, {COOP_SHIFT+3,1,TM_COOP_FACING_COUNT,0},
    {COOP_SHIFT+4,3,TM_COOP_SPOT_COUNT,TM_COOP_DEFAULT_SPOT}, {COOP_SHIFT+7,2,TM_COOP_HEIGHT_COUNT,0},
    {COOP_SHIFT+9,1,TM_COOP_FRIENDLY_FIRE_COUNT,TM_COOP_DEFAULT_FRIENDLY_FIRE},
};
typedef char TMExtension_CoopBits[(COOP_SHIFT==GRABS_RANGE_MAX_SHIFT+9 && COOP_SHIFT+10<=32 &&
    TM_COOP_PREF_COUNT==6 && TM_COOP_SIDE_COUNT<=4 && TM_COOP_SPOT_COUNT<=8 && TM_COOP_HEIGHT_COUNT<=4) ? 1 : -1];
/* Powershield's Laser Pattern (bits 28..30) and its height's top bit (31) fill
 * word 88 above Passing Practice Co-op, and Falco Position word 80's bits 0..2,
 * under Techchase's followup bits. */
typedef char TMExtension_PowershieldWords[(COOP_SHIFT+10==POWERSHIELD_LASER_PATTERN_SHIFT &&
    POWERSHIELD_HEIGHT_TOP_BIT==RECORD_BIT(GRABS_RANGE_OFFSET,POWERSHIELD_LASER_PATTERN_SHIFT+3) &&
    POWERSHIELD_POSITION_SHIFT+3<=TECH_FOLLOWUP_HIGH_SHIFT && OLD_GRABS_PERCENT_MASK==15u) ? 1 : -1];
/* Word 80: free bits 0..3 (CPU Percent's until version 26), the followup's
 * high bits 4..5, the Stoplight's 6, CPU Movement 7..8, Disable Dev Debug
 * Menu 9. */
typedef char TMExtension_Word80Bits[(TECH_FOLLOWUP_HIGH_SHIFT>=4 && (TECH_FOLLOWUP_HIGH_MASK<<TECH_FOLLOWUP_HIGH_SHIFT)<ENDING_BIT &&
    ENDING_BIT==1u<<6 && GRABS_MOVEMENT_SHIFT==7 && ENDING_BYTE==GRABS_OFFSET &&
    (CONSOLE_OFF_BYTE-GRABS_OFFSET)*8+1==GRABS_MOVEMENT_SHIFT+2 && CONSOLE_OFF_BIT==1u<<1) ? 1 : -1];
/* The global hitbox trails' Translucent (T11) takes word 80's last free bit,
 * 3 (byte 80 bit 3), between Falco Position and Techchase's followup, with no
 * version bump: Opaque is 0, every migration to 26 zeroes it, and only a
 * version 26 or later record owns it. Older records read Opaque. */
#define TRAILS_TRANSLUCENT_BYTE 80
#define TRAILS_TRANSLUCENT_BIT 0x08u
typedef char TMExtension_TrailsTranslucentBit[(TRAILS_TRANSLUCENT_BYTE==GRABS_OFFSET &&
    TRAILS_TRANSLUCENT_BIT==1u<<3 && POWERSHIELD_POSITION_SHIFT+3==3 && TECH_FOLLOWUP_HIGH_SHIFT==4 &&
    (OLD_GRABS_PERCENT_MASK&TRAILS_TRANSLUCENT_BIT)) ? 1 : -1];
/* Target Practice (T10) takes word 80's bits 10..19 with no version bump: its
 * timed best (8 bits, 10-17), Free Practice (18) and SH Double Lasers (19),
 * above Disable Dev Debug Menu's bit 9. Each is stored as itself, so
 * the zeros every migration to 23 writes read as the defaults, and every value
 * fills its bits exactly, so none needs repairing. Only a version 23 record
 * owns them. */
#define TARGETS_SHIFT 10
/* Hop Peak Lines (T10), appended, takes bit 29, after Up-B Sweetspot's
 * Landing Line, the same way: Off is 0. */
#define TARGETS_LINES_SHIFT 29
/* FH Multi Lasers (T10), appended after, had no room in word 80. It takes word
 * 12's retired bits 6..8, Ledgechase's old preset in versions 2..8. Their
 * migrations copied the preset out but never cleared it, so version 24 zeroes
 * all six retired bits (6..8 and the old action's 15..17) in every record it
 * migrates (RETIRED_LEDGE_BITS), and only a version 24 record owns them. Off,
 * the default, is 0, and a stored 7, no choice, reads as Off. Bits 15..17
 * are zero in every version 24 record: Low Laser Puff Practice's Lowest Laser
 * Lines took bit 15 that way, and Edgeguard's Up-B Overlays 16..17. */
#define TARGETS_FULL_HOP_OFFSET 12
#define TARGETS_FULL_HOP_SHIFT 6
#define RETIRED_LEDGE_BITS (7u<<6 | 7u<<15)
typedef char TMExtension_LowLaserLowLine[(TM_LOW_LASER_LOW_LINE==4 && TM_LOW_LASER_PREF_COUNT==5 &&
    (RETIRED_LEDGE_BITS & 1u<<LOW_LASER_LOW_LINE_SHIFT) && TARGETS_FULL_HOP_OFFSET==12) ? 1 : -1];
typedef char TMExtension_EdgeguardUpBOverlay[(TM_EG_UPB_OVERLAY_CPU==TM_EG_UPB_OVERLAY_PLAYER+1 &&
    TM_EG_PREF_COUNT==TM_EG_UPB_OVERLAY_CPU+1 && EDGEGUARD_UPB_OVERLAY_OFFSET==TARGETS_FULL_HOP_OFFSET &&
    (RETIRED_LEDGE_BITS & 3u<<EDGEGUARD_UPB_OVERLAY_SHIFT)==3u<<EDGEGUARD_UPB_OVERLAY_SHIFT &&
    !(1u<<LOW_LASER_LOW_LINE_SHIFT & 3u<<EDGEGUARD_UPB_OVERLAY_SHIFT)) ? 1 : -1];
/* Double Jump Height (T10), appended after FH Multi Lasers, is back in word
 * 80: bit 30, after Hop Peak Lines, the same way (Off is 0, only a version 23
 * or later record owns it). Bit 31 is Grab Punish's Mash Out Release's top bit
 * (T11, GP_MASH_RELEASE_TOP_BIT). */
#define TARGETS_DOUBLE_JUMP_SHIFT 30
/* The Hop Peak Lines' colors (T10), appended after, had no room left in the
 * record: version 25 appends word 84, the last free score bytes until slot 50
 * (version 26), and
 * they're its bits 0..3 (short hop) and 4..7 (full hop). Each is stored as its
 * distance from its default, Sky Blue and Gray (Orange and Teal until T11), the way Passing Practice CPU Partner's rows
 * are, so the zeros every migration to 25 writes read as the defaults, and a
 * stored 15, no color, reads as the default. Only a version 25 or later
 * record owns the word. Target Pointers (T10), appended after, is bit 8 with no version
 * bump: On by default, stored the same way as its distance from On, so the
 * zeros read as On. Lowest Laser Lines (T10), appended after, is bits 9..12
 * with no version bump: Off, its default, or a color plus one, so its 16
 * values fill the bits and the zeros read as Off. Escape ICs Grab's Handoff
 * (T11) took bits 13..15 the same way (see escape_ic_preferences), and
 * Grabs-ercise's DI rows and Late Frames OSD (T11) bits 16..28 (see
 * grabercise_preferences), Powershield's Samus Pattern (T11) bits 29..30, and
 * Grab Punish's Mash Out Release (T11) bit 31, so the word is full.
 * IS_TARGETS_WORD_84 is every Target Practice row in it. */
#define TARGETS_COLOR_OFFSET 84
#define TARGETS_COLOR_SIZE 4
#define TARGETS_POINTERS_SHIFT 8
#define TARGETS_LOW_LINE_SHIFT 9
#define IS_TARGETS_WORD_84(field,index) ((field)==TM_SETTING_TARGETS && \
    ((index)==TM_TARGETS_SH_COLOR || (index)==TM_TARGETS_FH_COLOR || (index)==TM_TARGETS_POINTERS || \
     (index)==TM_TARGETS_LOW_LINE))
/* Target Size (Single) and Target Size (Combo) (T11) found no room in the
 * record: they're the global flags word's (global_target_size, below). The
 * record's rows end before them. */
#define TARGETS_RECORD_ROWS TM_TARGETS_SIZE
static const ExtensionPreference targets_preferences[TARGETS_RECORD_ROWS] = {
    {TARGETS_SHIFT,8,TM_TARGETS_BEST_MAX+1,0}, {TARGETS_SHIFT+8,1,2,0}, {TARGETS_SHIFT+9,1,2,0},
    {TARGETS_LINES_SHIFT,1,2,0}, {TARGETS_FULL_HOP_SHIFT,3,TM_TARGETS_FH_COUNT,TM_TARGETS_FH_OFF},
    {TARGETS_DOUBLE_JUMP_SHIFT,1,2,0},
    {0,4,TM_TARGETS_COLOR_COUNT,TM_TARGETS_SH_COLOR_DEFAULT}, {4,4,TM_TARGETS_COLOR_COUNT,TM_TARGETS_FH_COLOR_DEFAULT},
    {TARGETS_POINTERS_SHIFT,1,2,1}, {TARGETS_LOW_LINE_SHIFT,4,TM_TARGETS_LOW_LINE_COUNT,0},
};
typedef char TMExtension_TargetsColors[(TM_TARGETS_SH_COLOR==6 && TM_TARGETS_FH_COLOR==7 &&
    TM_TARGETS_POINTERS==8 && TM_TARGETS_LOW_LINE==9 && TARGETS_RECORD_ROWS==10 &&
    TM_TARGETS_COMBO_SIZE==TM_TARGETS_SIZE+1 && TM_TARGETS_PREF_COUNT==TM_TARGETS_COMBO_SIZE+1 &&
    TARGETS_POINTERS_SHIFT==4+4 && TARGETS_LOW_LINE_SHIFT==TARGETS_POINTERS_SHIFT+1 &&
    TM_TARGETS_LOW_LINE_COUNT==1u<<4 &&
    TM_TARGETS_COLOR_COUNT==15 && TM_TARGETS_SH_COLOR_DEFAULT<TM_TARGETS_COLOR_COUNT &&
    TM_TARGETS_FH_COLOR_DEFAULT<TM_TARGETS_COLOR_COUNT) ? 1 : -1];
/* Escape ICs Grab's Handoff sits right above Lowest Laser Lines in word 84. */
typedef char TMExtension_EscapeICHandoffBits[(ESCAPE_IC_HANDOFF_SHIFT==TARGETS_LOW_LINE_SHIFT+4 &&
    TM_ESC_IC_HANDOFF==1 && ESCAPE_IC_RECORD_ROWS==2 && TM_ESC_IC_HANDOFF_COUNT<=1u<<3 &&
    ESCAPE_IC_HANDOFF_SHIFT+3<=32) ? 1 : -1];
/* Grabs-ercise's CPU DI sits right above the Handoff in word 84, Late
 * Frames OSD right above that, then CPU DI's top bit and the other DI
 * rows, each 3 bits, leaving bits 29..31 spare. */
typedef char TMExtension_GrabsDIBits[(GRABS_DI_SHIFT==ESCAPE_IC_HANDOFF_SHIFT+3 &&
    TM_GRABS_DI==TM_GRABS_MOVEMENT+1 && TM_GRABS_DI_NONE==0 && TM_GRABS_DI_COUNT<=1u<<3 &&
    GRABS_LATE_OSD_SHIFT==GRABS_DI_SHIFT+2 && TM_GRABS_LATE_OSD==TM_GRABS_DI+1 &&
    GRABS_DI_TOP_SHIFT==GRABS_LATE_OSD_SHIFT+1 && GRABS_DI_TOP_BIT==RECORD_BIT(TARGETS_COLOR_OFFSET,GRABS_DI_TOP_SHIFT) &&
    GRABS_SDI_AMOUNT_SHIFT==GRABS_DI_TOP_SHIFT+1 && TM_GRABS_SDI_AMOUNT==TM_GRABS_LATE_OSD+1 &&
    TM_GRABS_SDI_AMOUNT_COUNT<=1u<<3 && GRABS_SDI_DIR_SHIFT==GRABS_SDI_AMOUNT_SHIFT+3 &&
    TM_GRABS_SDI_DIR==TM_GRABS_SDI_AMOUNT+1 && TM_GRABS_SDI_DIR_COUNT<=1u<<3 && TM_GRABS_SDI_AUTO==0 &&
    GRABS_ASDI_SHIFT==GRABS_SDI_DIR_SHIFT+3 && TM_GRABS_ASDI==TM_GRABS_SDI_DIR+1 && TM_GRABS_ASDI_COUNT<=1u<<3 &&
    TM_GRABS_ASDI_AUTO==0 && TM_GRABS_ASDI==TM_GRABS_PERCENT_MIN-1 && GRABS_ASDI_SHIFT+3<=29) ? 1 : -1];
/* Powershield's Samus Pattern takes bits 29..30, right above ASDI, and Grab
 * Punish's Mash Out Release bit 31, with its top bit word 80's bit 31, right
 * above Double Jump Height. */
typedef char TMExtension_PowershieldPatternBits[(POWERSHIELD_PATTERN_SHIFT==GRABS_ASDI_SHIFT+3) ? 1 : -1];
typedef char TMExtension_GrabPunishReleaseBits[(GP_MASH_RELEASE_SHIFT==POWERSHIELD_PATTERN_SHIFT+2 &&
    GP_MASH_RELEASE_TOP_BIT==RECORD_BIT(GRABS_OFFSET,TARGETS_DOUBLE_JUMP_SHIFT+1) &&
    TM_GP_MASH_RELEASE==TM_GP_PREF_COUNT-1) ? 1 : -1];
typedef char TMExtension_TargetsBits[(TM_TARGETS_BEST_MAX+1==1u<<8 &&
    TM_TARGETS_LINES==3 && TM_TARGETS_FULL_HOP==4 && TM_TARGETS_DOUBLE_JUMP==5 &&
    TARGETS_LINES_SHIFT+1==TARGETS_DOUBLE_JUMP_SHIFT &&
    TM_TARGETS_FH_COUNT<=8 && TM_TARGETS_FH_OFF==0 &&
    (CONSOLE_OFF_BYTE-GRABS_OFFSET)*8+1<TARGETS_SHIFT && CONSOLE_OFF_BIT==1u<<1 && TARGETS_SHIFT+10<=32) ? 1 : -1];
/* The global Randall Timer Minimap flag takes word 80 bit 20 (byte 82 bit 4),
 * just above Target Practice, the same way as the Stoplight: Off is 0, and
 * every migration to 23 zeroes it. Older records read Off. */
#define RANDALL_TIMER_BYTE 82
#define RANDALL_TIMER_BIT 0x10u
typedef char TMExtension_RandallTimerBit[((RANDALL_TIMER_BYTE-GRABS_OFFSET)*8+4==TARGETS_SHIFT+10 &&
    RANDALL_TIMER_BIT==1u<<4) ? 1 : -1];
/* All Events (Alphabetized) (T10) takes word 80's bits 21..27, above the
 * Randall Timer Minimap, with no version bump: bit 21 is 1 while it's the Event Select
 * page shown, and bits 22..27 are its cursor, as byte 5's top six bits are the
 * categorized pages'. Zero, what every migration to 23 writes, is the
 * categorized pages and the top of All Events, and every value fills its bits,
 * so none needs repairing. Only a version 23 record owns them. */
#define EVENT_LIST_SHIFT 21
static const ExtensionPreference event_list_preferences[TM_EVENT_LIST_PREF_COUNT] = {
    {EVENT_LIST_SHIFT,1,2,0}, {EVENT_LIST_SHIFT+1,6,64,0},
};
typedef char TMExtension_EventListBits[((RANDALL_TIMER_BYTE-GRABS_OFFSET)*8+5==EVENT_LIST_SHIFT &&
    RANDALL_TIMER_BIT==1u<<4 && TM_EVENT_LIST_PREF_COUNT==2 && EVENT_LIST_SHIFT+7<=32) ? 1 : -1];
/* Up-B Sweetspot's Landing Line is the bit after All Events' cursor, then
 * Target Practice's Hop Peak Lines and Double Jump Height. */
typedef char TMExtension_UpBLandingBit[(EVENT_LIST_SHIFT+7==UPB_LANDING_SHIFT && TM_UPB_LANDING==TM_UPB_PREF_COUNT-1) ? 1 : -1];
typedef char TMExtension_TargetsLinesBit[(UPB_LANDING_SHIFT+1==TARGETS_LINES_SHIFT) ? 1 : -1];
#define IS_ESCAPE(field) ((field)==TM_SETTING_ESCAPE_SAMUS || (field)==TM_SETTING_ESCAPE_IC ||     (field)==TM_SETTING_GRABERCISE) /* Everything in word 76. */
#define EG_POSITION_STORED(value) (((value)+TM_EG_POSITION_COUNT-TM_EG_POSITION_CLOSE)%TM_EG_POSITION_COUNT)
#define EG_POSITION_READ(stored) (((stored)+TM_EG_POSITION_CLOSE)%TM_EG_POSITION_COUNT)
/* Reset Speed is stored the same way, so a clear field reads as its default. */
#define LEDGEGRAB_RESET_STORED(value) (((value)+TM_LEDGEGRAB_RESET_COUNT-TM_LEDGEGRAB_RESET_SHORT)%TM_LEDGEGRAB_RESET_COUNT)
#define LEDGEGRAB_RESET_READ(stored) (((stored)+TM_LEDGEGRAB_RESET_SHORT)%TM_LEDGEGRAB_RESET_COUNT)
typedef char TMExtension_EdgeguardPosition[(TM_EG_POSITION_COUNT==4) ? 1 : -1]; /* Exactly fills bits 30..31. */
static int signature(const uint8_t *r) { return r[0]=='T' && r[1]=='Y' && r[2]=='E' && r[3]=='X'; }
static int format(const uint8_t *r, unsigned version, unsigned payload_size) {
    return signature(r) && r[4]==version && r[5]==payload_size && r[6]==0xA5 && r[7]==0x5A;
}
static int supported(const uint8_t *r) { return format(r,TM_EXTENSION_VERSION,TM_EXTENSION_SIZE-8); }
static int legacy(const uint8_t *r) { return format(r,1,TM_EXTENSION_LEGACY_SIZE-8); }
static int version2(const uint8_t *r) { return format(r,2,8); }
static int version3(const uint8_t *r) { return format(r,3,8); }
static int version4(const uint8_t *r) { return format(r,4,8); }
static int version5(const uint8_t *r) { return format(r,5,8); }
static int version6(const uint8_t *r) { return format(r,6,8); }
static int version7(const uint8_t *r) { return format(r,7,8); }
static int version8(const uint8_t *r) { return format(r,8,12); }
static int version9(const uint8_t *r) { return format(r,9,12); }
static int version10(const uint8_t *r) { return format(r,10,12); }
static int version11(const uint8_t *r) { return format(r,11,16); }
static int version12(const uint8_t *r) { return format(r,12,16); }
static int version13(const uint8_t *r) { return format(r,13,16); }
static int version14(const uint8_t *r) { return format(r,14,16); }
static int version15(const uint8_t *r) { return format(r,15,28); }
static int version16(const uint8_t *r) { return format(r,16,42); }
static int version17(const uint8_t *r) { return format(r,17,44); }
static int version18(const uint8_t *r) { return format(r,18,56); }
static int version19(const uint8_t *r) { return format(r,19,60); }
static int version20(const uint8_t *r) { return format(r,20,64); }
static int version21(const uint8_t *r) { return format(r,21,68); }
static int version22(const uint8_t *r) { return format(r,22,72); }
static int version23(const uint8_t *r) { return format(r,23,76); }
static int version24(const uint8_t *r) { return format(r,24,76); }
static int version25(const uint8_t *r) { return format(r,25,80); }
static int version26(const uint8_t *r) { return format(r,26,TM_EXTENSION_SIZE-8); }
static int version27(const uint8_t *r) { return format(r,27,TM_EXTENSION_SIZE-8); }
static int version28(const uint8_t *r) { return format(r,28,TM_EXTENSION_SIZE-8); }
/* Version 27 has version 26's bytes, and only adds the event name colors below
 * the record (TM_EVENT_COLOR_OFFSET), version 28 version 27's, and only adds
 * the global flags word below those (TM_GLOBALS_OFFSET), and version 29
 * version 28's, and only adds the second global word below that
 * (TM_GLOBALS2_OFFSET), so a version 26, 27 or 28 record reads as the current
 * one but for what's below it. */
static int full(const uint8_t *r) { return supported(r) || version28(r) || version27(r) || version26(r); }
/* Records that own the event name colors, and the global flags word. */
static int owns_colors(const uint8_t *r) { return supported(r) || version28(r) || version27(r); }
static int owns_globals(const uint8_t *r) { return supported(r) || version28(r); }
typedef char TMExtension_Version26Size[(TM_EXTENSION_VERSION==29 && TM_EXTENSION_SIZE==92) ? 1 : -1];
/* The event name colors are the 32 bytes before the record. */
static uint8_t *event_colors(uint8_t *r) { return r-TM_EVENT_COLOR_SIZE; }
static unsigned event_color(const uint8_t *r,unsigned slot) {
    return ((r-TM_EVENT_COLOR_SIZE)[slot/2]>>((slot&1)*4))&15;
}
static void set_event_color(uint8_t *r,unsigned slot,unsigned value) {
    unsigned shift=(slot&1)*4;
    uint8_t *byte=&event_colors(r)[slot/2];
    *byte=(*byte&~(15u<<shift))|(value<<shift);
}
/* The global flags word is the 4 bytes before the colors (TM_GLOBALS_OFFSET).
 * Threat Range Lines (T11) is its byte 0 bit 0, its human players' version
 * bit 1, Escape ICs Grab's Escape DI bit 2, the powershield events' Strict
 * Powershield OSD bit 3, Hitbox Trails Behind bit 4, Full Charge B Moves bit
 * 5, and Hop Peak Lines (You) and Up-B Overlay (You) bits 6 and 7 (T11, none
 * with a version bump: every record that owns the word zeroed it), each Off
 * as 0. The double
 * jump's, the dash's, the wavedash's and the platform drop's line colors (T11,
 * no version bump either) are byte 1's low nibble, its high nibble, byte 2's
 * low nibble and its high nibble, each stored as its distance from its default
 * (TMLine). Escape ICs Grab's Handoff Precision (T11, no version bump either)
 * is byte 3's bits 0..1, stored as itself: Perfect, its default, is 0, and
 * every 2-bit value is a choice. Edgeguard's Camera (T11, no version bump
 * either) keeps its top bit in byte 3's bit 2 (EG_CAMERA_TOP_BIT). Target
 * Practice's Target Size (Single) and Target Size (Combo) (T11, no version bump
 * either) are byte 3's bits 3..4 and 5..6, each stored as its distance from its
 * default (Tiny and Small), so the zeros read as those; a stored 3 isn't a size
 * and reads as the default. Byte 0 is full, and the one free bit left is byte
 * 3's bit 7. */
static uint8_t *globals(uint8_t *r) { return r-TM_EVENT_COLOR_SIZE-TM_GLOBALS_SIZE; }
/* The second global word is the 4 bytes before the global flags
 * (TM_GLOBALS2_OFFSET), which only a version 29 record owns. Powershield
 * Training's CPU Hop Peak Lines (T11) is its byte 0's bits 0..3 and CPU
 * Vulnerability (T11, no version bump) byte 0's bits 4..5, each stored as
 * itself: Off, the default, is 0, and every value fills its bits and is a
 * choice (1 to 15 a line color; 1 to 3 On 0f, 4f and 8f). Powershield Bubble
 * (T11, no version bump) is byte 1's bits 0..3, Off or a line color the same
 * way, stored as its distance from its default, Gray (TM_PS_BUBBLE_DEFAULT),
 * mod 16, so the word's zeros and a record that doesn't own the word read as
 * Gray (ps_row_default). The other 22 bits are free. */
static uint8_t *globals2(uint8_t *r) { return globals(r)-TM_GLOBALS2_SIZE; }
#define PS_CPU_LINES_MASK 15u
#define PS_CPU_VULN_SHIFT 4
#define PS_CPU_VULN_MASK 3u
#define PS_BUBBLE_BYTE 1
typedef char TMExtension_PowershieldCPULines[(TM_TARGETS_LOW_LINE_COUNT==PS_CPU_LINES_MASK+1 &&
    TM_PS_VULN_COUNT==PS_CPU_VULN_MASK+1 && (PS_CPU_LINES_MASK&(PS_CPU_VULN_MASK<<PS_CPU_VULN_SHIFT))==0 &&
    TM_PS_CPU_VULN==TM_PS_CPU_LINES+1 && TM_PS_BUBBLE==TM_PS_CPU_VULN+1 && TM_PS_BUBBLE==TM_PS_PREF_COUNT-1 &&
    PS_BUBBLE_BYTE<TM_GLOBALS2_SIZE && TM_PS_BUBBLE_DEFAULT<=PS_CPU_LINES_MASK) ? 1 : -1];
/* Powershield's rows past the record's (POWERSHIELD_RECORD_ROWS), and each one's byte and bits. */
static int global_ps_row(unsigned field,unsigned index) {
    return field==TM_SETTING_POWERSHIELD && index>=TM_PS_CPU_LINES && index<TM_PS_PREF_COUNT;
}
static unsigned ps_row_byte(unsigned index) { return index==TM_PS_BUBBLE?PS_BUBBLE_BYTE:0; }
static unsigned ps_row_shift(unsigned index) { return index==TM_PS_CPU_VULN?PS_CPU_VULN_SHIFT:0; }
static unsigned ps_row_mask(unsigned index) { return index==TM_PS_CPU_VULN?PS_CPU_VULN_MASK:PS_CPU_LINES_MASK; }
/* What a row's zeros read as: each is stored as its distance from this, mod its count. */
static unsigned ps_row_default(unsigned index) { return index==TM_PS_BUBBLE?TM_PS_BUBBLE_DEFAULT:0; }
#define THREAT_LINES_BIT 0x01u
#define THREAT_LINES_YOU_BIT 0x02u
#define ESCAPE_IC_DI_BIT 0x04u
#define STRICT_POWERSHIELD_OSD_BIT 0x08u
#define TRAILS_BEHIND_BIT 0x10u
#define FULL_CHARGE_BIT 0x20u
#define HOP_LINES_YOU_BIT 0x40u
#define UPB_OVERLAY_YOU_BIT 0x80u
#define ESCAPE_IC_PRECISION_BYTE 3
#define ESCAPE_IC_PRECISION_MASK 3u
/* Edgeguard's Camera was Normal / Zoomed Out, word 56's bit 30. Half Zoomed
 * Out (T11) is stored as 2, its top bit here, so a saved Zoomed Out keeps its
 * 1; the menu lists it between them (EG_CAMERA_STORED, the mapping Up-B
 * Sweetspot's Marth uses). A stored 3 isn't a choice, and reads as Normal.
 * Only a version 28 or later record owns the word: an older one reads its bit
 * alone. */
#define EG_CAMERA_TOP_BYTE 3
#define EG_CAMERA_TOP_BIT 0x04u
#define EG_CAMERA_STORED(value) ((value)?3-(value):0)
#define IS_EG_CAMERA(field,index) ((field)==TM_SETTING_EDGEGUARD && (index)==TM_EG_CAMERA)
typedef char TMExtension_EdgeguardCamera[(TM_EG_CAMERA_COUNT==3 && TM_EG_CAMERA_ZOOMED_OUT==2 &&
    !(EG_CAMERA_TOP_BIT&ESCAPE_IC_PRECISION_MASK)) ? 1 : -1];
typedef char TMExtension_EscapeICPrecision[(TM_ESC_IC_PRECISION_COUNT==ESCAPE_IC_PRECISION_MASK+1 &&
    TM_ESC_IC_PRECISION==TM_ESC_IC_PREF_COUNT-1) ? 1 : -1];
/* Escape ICs Grab's Handoff Precision, kept in the global flags word. */
static int global_precision(unsigned field,unsigned index) {
    return field==TM_SETTING_ESCAPE_IC && index==TM_ESC_IC_PRECISION;
}
/* Target Practice's Target Size (Single) and Target Size (Combo), kept in the
 * global flags word: byte 3's bits 3..4 and 5..6, past Handoff Precision and
 * Edgeguard's Camera's top bit. */
#define TARGETS_SIZE_BYTE 3
#define TARGETS_SIZE_MASK 3u
#define TARGETS_SIZE_SHIFT 3
#define TARGETS_COMBO_SIZE_SHIFT 5
typedef char TMExtension_TargetsSizes[(TM_TARGETS_SIZE_COUNT==TARGETS_SIZE_MASK &&
    !(((TARGETS_SIZE_MASK<<TARGETS_SIZE_SHIFT)|(TARGETS_SIZE_MASK<<TARGETS_COMBO_SIZE_SHIFT)) &
      (ESCAPE_IC_PRECISION_MASK|EG_CAMERA_TOP_BIT)) &&
    TARGETS_SIZE_MASK<<TARGETS_SIZE_SHIFT<0x100u && TARGETS_SIZE_MASK<<TARGETS_COMBO_SIZE_SHIFT<0x100u &&
    TARGETS_SIZE_BYTE==ESCAPE_IC_PRECISION_BYTE && TARGETS_SIZE_BYTE==EG_CAMERA_TOP_BYTE &&
    TM_TARGETS_SIZE_DEFAULT<TM_TARGETS_SIZE_COUNT && TM_TARGETS_COMBO_SIZE_DEFAULT<TM_TARGETS_SIZE_COUNT) ? 1 : -1];
static int global_target_size(unsigned field,unsigned index) {
    return field==TM_SETTING_TARGETS && (index==TM_TARGETS_SIZE || index==TM_TARGETS_COMBO_SIZE);
}
static unsigned target_size_shift(unsigned index) {
    return index==TM_TARGETS_SIZE?TARGETS_SIZE_SHIFT:TARGETS_COMBO_SIZE_SHIFT;
}
static unsigned target_size_default(unsigned index) {
    return index==TM_TARGETS_SIZE?TM_TARGETS_SIZE_DEFAULT:TM_TARGETS_COMBO_SIZE_DEFAULT;
}
/* A global flag's bit in byte 0 of the word, or 0 for any other setting. */
static unsigned global_bit(unsigned field,unsigned index) {
    if(field!=TM_SETTING_FLAG) return 0;
    return index==TM_FLAG_THREAT_LINES?THREAT_LINES_BIT:index==TM_FLAG_THREAT_LINES_YOU?THREAT_LINES_YOU_BIT:
        index==TM_FLAG_ESCAPE_IC_DI?ESCAPE_IC_DI_BIT:
        index==TM_FLAG_STRICT_POWERSHIELD_OSD?STRICT_POWERSHIELD_OSD_BIT:
        index==TM_FLAG_TRAILS_BEHIND?TRAILS_BEHIND_BIT:
        index==TM_FLAG_FULL_CHARGE?FULL_CHARGE_BIT:
        index==TM_FLAG_HOP_LINES_YOU?HOP_LINES_YOU_BIT:index==TM_FLAG_UPB_OVERLAY_YOU?UPB_OVERLAY_YOU_BIT:0;
}
/* A line color kept in the global flags word, or 0 for any other setting. */
static int global_line(unsigned field,unsigned index) {
    return field==TM_SETTING_LINE_COLOR &&
        (index==TM_LINE_DOUBLE_JUMP || index==TM_LINE_DASH || index==TM_LINE_WAVEDASH || index==TM_LINE_DROP);
}
static uint8_t *line_byte(uint8_t *r,unsigned line) { return &globals(r)[line==TM_LINE_WAVEDASH || line==TM_LINE_DROP?2:1]; }
static unsigned line_shift(unsigned line) { return line==TM_LINE_DASH || line==TM_LINE_DROP?4:0; }
/* The hops' line colors are Target Practice's Hop Peak Lines colors. */
static int hop_line(unsigned field,unsigned index) {
    return field==TM_SETTING_LINE_COLOR && (index==TM_LINE_FULL_HOP || index==TM_LINE_SHORT_HOP);
}
static unsigned hop_line_index(unsigned index) { return index==TM_LINE_FULL_HOP?TM_TARGETS_FH_COLOR:TM_TARGETS_SH_COLOR; }
typedef char TMExtension_LineColors[(TM_TARGETS_COLOR_COUNT==15 && TM_LINE_DOUBLE_JUMP_DEFAULT<TM_TARGETS_COLOR_COUNT &&
    TM_LINE_DASH_DEFAULT<TM_TARGETS_COLOR_COUNT && TM_LINE_WAVEDASH_DEFAULT<TM_TARGETS_COLOR_COUNT &&
    TM_LINE_DROP_DEFAULT<TM_TARGETS_COLOR_COUNT && TM_LINE_COUNT==6) ? 1 : -1];
/* Byte 8: A-Smash Release palette in bits 0..2, Randall Overlay in bit 3,
 * Act OoAttack palette in bits 4..6 (version 14). Don't Reset Timers takes bit
 * 7 without a version bump: every record zeroed byte 8 and no writer set it. */
#define RANDALL_BIT 0x08u
#define DONT_RESET_TIMERS_BIT 0x80u
#define ACT_OO_ATTACK_SHIFT 4
#define ACT_OO_ATTACK_BITS (7u<<ACT_OO_ATTACK_SHIFT)
/* Version 15 appends bytes 24..35: one nibble per OSD category slot, low nibble
 * first. 0 keeps the 3-bit palette; 1..8 select Orange..Lavender. Byte 35 holds
 * Low Laser's position and height: every migration to 15 zeroes it, so existing
 * version-15 records already read as the defaults (Center, Grounded). */
#define COLOR_EXTRA_OFFSET 24
#define COLOR_EXTRA_COUNT (TM_COLOR_COUNT-TM_COLOR_LEGACY_COUNT+1)
typedef char TMExtension_ColorNibbles[(COLOR_EXTRA_OFFSET+(TM_OSD_CATEGORIES+1)/2<=35) ? 1 : -1]; /* Byte 35 is Low Laser's. */
static unsigned color_extra(const uint8_t *r,unsigned slot) {
    return (r[COLOR_EXTRA_OFFSET+slot/2]>>((slot&1)*4))&15;
}
static void set_color_extra(uint8_t *r,unsigned slot,unsigned value) {
    unsigned shift=(slot&1)*4;
    uint8_t *byte=&r[COLOR_EXTRA_OFFSET+slot/2];
    *byte=(*byte&~(15u<<shift))|(value<<shift);
}
/* Version 16 appends bytes 36..49: a 5-bit Fixed Grid cell per OSD slot plus
 * JC Shine (0 Auto, 1..30), packed from bit 0 of byte 36. Every migration to 16
 * zeroes them, so older saves keep the default order. */
#define GRID_OFFSET 36
#define GRID_BITS 5
#define GRID_END (GRID_OFFSET+(TM_OSD_GRID_SLOTS*GRID_BITS+7)/8)
/* Version 17 appends bytes 50..51: the human and CPU costume (0..5) of the
 * saved character. Every migration to 17 zeroes them (Default costume). A
 * costume is read and repaired through bits 0..2 only. It used to be bits
 * 0..4, but every write stored 0..5 there and every repair cleared them, so
 * bits 3..4 are clear in every record that owns the byte. Techchase's Player
 * Side (T10) takes byte 50's, with no version bump; byte 51's stay spare. */
#define COSTUME_OFFSET 50
#define COSTUME_MASK 0x07u
/* Egg Counter Position takes the top bits of the CPU costume's byte, word 48
 * bits 29..31. A costume is at most 5 and a higher byte always repaired to 0, so
 * every record that owns that byte has them clear: zero is Top Left, the
 * original spot, with no version bump. The low five bits stay the costume, so
 * a damaged byte still repairs to Default. */
#define COSTUME_WORD_OFFSET 48
static const ExtensionPreference eggs_counter_preference = {29,3,TM_EGGS_COUNTER_COUNT,TM_EGGS_COUNTER_TOP_LEFT};
/* Free Practice's egg spots take the two bits above the last Fixed Grid cell,
 * byte 49 bits 6..7 (word 48 bits 14..15). Every migration to version 16 zeroed
 * them and set_grid_cell keeps them, so zero is Off with no version bump. */
static const ExtensionPreference eggs_spawn_preferences[TM_EGGS_SPAWN_PREF_COUNT] = {{14,1,2,0}, {15,1,2,0}};
/* Ledgegrab Speedrun's Reset Speed takes the spare nibble after the last extra
 * color, byte 34 bits 4..5 (word 32 bits 20..21). Every migration to version 15
 * zeroed it and set_color_extra keeps it, so no version bump is needed. */
#define LEDGEGRAB_RESET_OFFSET 32
static const ExtensionPreference ledgegrab_reset_preference = {20,2,TM_LEDGEGRAB_RESET_COUNT,TM_LEDGEGRAB_RESET_SHORT};
typedef char TMExtension_GridCells[(TM_OSD_GRID_SLOTS==22 && TM_OSD_GRID_POSITIONS<32 &&
    GRID_END<=COSTUME_OFFSET && COSTUME_OFFSET+2<=EDGEGUARD_OFFSET &&
    EDGEGUARD_OFFSET+EDGEGUARD_SIZE<=EDGEGUARD2_OFFSET && EDGEGUARD2_OFFSET+EDGEGUARD2_SIZE<=EVENT_MENUS_OFFSET &&
    EVENT_MENUS_OFFSET+EVENT_MENUS_SIZE<=TEAM_CHARACTERS_OFFSET &&
    TEAM_CHARACTERS_OFFSET+TEAM_CHARACTERS_SIZE<=ESCAPES_OFFSET &&
    ESCAPES_OFFSET+ESCAPES_SIZE<=GRABS_OFFSET && GRABS_OFFSET+GRABS_SIZE<=TARGETS_COLOR_OFFSET &&
    TARGETS_COLOR_OFFSET+TARGETS_COLOR_SIZE<=GRABS_RANGE_OFFSET &&
    GRABS_RANGE_OFFSET+GRABS_RANGE_SIZE<=TM_EXTENSION_SIZE) ? 1 : -1];
/* Escape Samus Up-B's rows fill bits 0..10 and 31, and Escape ICs Grab's 11..15. */
/* Each Grabs-ercise row but CPU Movement, CPU DI, ASDI and the percent
 * range fills its bits exactly (Standing CPU since Spotdodge took its 3), so
 * none needs repairing; a stored 3 in CPU Movement reads as its default,
 * Random, a stored 7 in CPU DI as None, a 7 in ASDI as Auto, and a 257 to
 * 511 in CPU Percent Min or Max as 0% or 120%. */
typedef char TMExtension_GrabsBits[(TM_GRABS_BEST_MAX+1==1u<<6 && TM_GRABS_PREF_COUNT==20 &&
    TM_GRABS_STANDING_COUNT==4 && TM_GRABS_SUCCESS_COUNT==2 && TM_GRABS_PERCENT_COUNT<=16 &&
    TM_GRABS_MOVEMENT_COUNT==3 && TM_GRABS_DI_COUNT==7 && TM_GRABS_SDI_AMOUNT_COUNT==8 &&
    TM_GRABS_SDI_DIR_COUNT==8 && TM_GRABS_ASDI_COUNT==7) ? 1 : -1];
typedef char TMExtension_EscapeBits[(TM_ESC_POSITION_COUNT<=4 && TM_ESC_DISTANCE_COUNT<=4 &&
    TM_ESC_SIDE_COUNT<=4 && TM_ESC_PERCENT_COUNT<=32 && TM_ESC_GOAL_COUNT==2 &&
    TM_ESC_SAMUS_PREF_COUNT==5) ? 1 : -1];
static unsigned grid_cell(const uint8_t *r,unsigned slot) {
    unsigned bit=slot*GRID_BITS, at=GRID_OFFSET+bit/8;
    unsigned pair=r[at]|(at+1<GRID_END?(unsigned)r[at+1]<<8:0);
    return (pair>>(bit&7))&31;
}
static void set_grid_cell(uint8_t *r,unsigned slot,unsigned value) {
    unsigned bit=slot*GRID_BITS, at=GRID_OFFSET+bit/8, shift=bit&7;
    unsigned mask=31u<<shift, pair=r[at]|(at+1<GRID_END?(unsigned)r[at+1]<<8:0);
    pair=(pair&~mask)|((value<<shift)&mask);
    r[at]=pair;
    if(at+1<GRID_END) r[at+1]=pair>>8;
}
/* Old None, Spotdodge, inward Roll, Dash, Smash menu choices. */
static unsigned migrate_ledge_action(unsigned action) {
    static const uint8_t choices[] = {0,1,13,31,11};
    return action < sizeof(choices) ? choices[action] : 0;
}
static unsigned preference_count(unsigned field) {
    return field==TM_SETTING_TECHCHASE ? TM_TECHCHASE_PREF_COUNT :
        field==TM_SETTING_LEDGECHASE ? TM_LEDGECHASE_PREF_COUNT :
        field==TM_SETTING_UNDERFIRE ? TM_UNDERFIRE_PREF_COUNT :
        field==TM_SETTING_LOW_LASER ? TM_LOW_LASER_PREF_COUNT :
        field==TM_SETTING_POWERSHIELD ? POWERSHIELD_RECORD_ROWS :
        field==TM_SETTING_REVERSAL ? TM_REV_PREF_COUNT :
        field==TM_SETTING_ATTACK_SHIELD ? TM_AOS_PREF_COUNT :
        field==TM_SETTING_EDGEGUARD ? TM_EG_PREF_COUNT :
        field==TM_SETTING_SWEETSPOT_DJ ? 1 :
        field==TM_SETTING_SWEETSPOT ? TM_SWEETSPOT_PREF_COUNT :
        field==TM_SETTING_GRAB_PUNISH ? TM_GP_PREF_COUNT :
        field==TM_SETTING_UPB_SWEETSPOT ? TM_UPB_PREF_COUNT :
        field==TM_SETTING_EGGS_COUNTER ? 1 :
        field==TM_SETTING_EGGS_SPAWN ? TM_EGGS_SPAWN_PREF_COUNT :
        field==TM_SETTING_LEDGEGRAB_RESET ? 1 :
        field==TM_SETTING_PASSING ? TM_PASS_PREF_COUNT :
        field==TM_SETTING_ESCAPE_SAMUS ? TM_ESC_SAMUS_PREF_COUNT :
        field==TM_SETTING_ESCAPE_IC ? ESCAPE_IC_RECORD_ROWS :
        field==TM_SETTING_GRABERCISE ? TM_GRABS_PREF_COUNT :
        field==TM_SETTING_TARGETS ? TARGETS_RECORD_ROWS :
        field==TM_SETTING_EVENT_LIST ? TM_EVENT_LIST_PREF_COUNT :
        field==TM_SETTING_COOP_PASSING ? TM_COOP_PREF_COUNT : 0;
}
static const ExtensionPreference *preference(unsigned field,unsigned index) {
    if(field==TM_SETTING_TECHCHASE && index<TM_TECHCHASE_PREF_COUNT) return &tech_preferences[index];
    if(field==TM_SETTING_LEDGECHASE && index<TM_LEDGECHASE_PREF_COUNT) return &ledge_preferences[index];
    if(field==TM_SETTING_UNDERFIRE && index<TM_UNDERFIRE_PREF_COUNT) return &under_fire_preferences[index];
    if(field==TM_SETTING_LOW_LASER && index<TM_LOW_LASER_PREF_COUNT) return &low_laser_preferences[index];
    if(field==TM_SETTING_POWERSHIELD && index<POWERSHIELD_RECORD_ROWS) return &powershield_preferences[index];
    if(field==TM_SETTING_REVERSAL && index<TM_REV_PREF_COUNT) return &reversal_preferences[index];
    if(field==TM_SETTING_ATTACK_SHIELD && index<TM_AOS_PREF_COUNT) return &attack_shield_preferences[index];
    if(field==TM_SETTING_EDGEGUARD && index<TM_EG_PREF_COUNT) return &edgeguard_preferences[index];
    if(field==TM_SETTING_SWEETSPOT_DJ && index==0) return &sweetspot_dj_preference;
    if(field==TM_SETTING_SWEETSPOT && index<TM_SWEETSPOT_PREF_COUNT) return &sweetspot_preferences[index];
    if(field==TM_SETTING_GRAB_PUNISH && index<TM_GP_PREF_COUNT) return &grab_punish_preferences[index];
    if(field==TM_SETTING_UPB_SWEETSPOT && index<TM_UPB_PREF_COUNT) return &upb_sweetspot_preferences[index];
    if(field==TM_SETTING_EGGS_COUNTER && index==0) return &eggs_counter_preference;
    if(field==TM_SETTING_EGGS_SPAWN && index<TM_EGGS_SPAWN_PREF_COUNT) return &eggs_spawn_preferences[index];
    if(field==TM_SETTING_LEDGEGRAB_RESET && index==0) return &ledgegrab_reset_preference;
    if(field==TM_SETTING_PASSING && index<TM_PASS_PREF_COUNT) return &passing_preferences[index];
    if(field==TM_SETTING_ESCAPE_SAMUS && index<TM_ESC_SAMUS_PREF_COUNT) return &escape_samus_preferences[index];
    if(field==TM_SETTING_ESCAPE_IC && index<ESCAPE_IC_RECORD_ROWS) return &escape_ic_preferences[index];
    if(field==TM_SETTING_GRABERCISE && index<TM_GRABS_PREF_COUNT && index!=TM_GRABS_PERCENT) return &grabercise_preferences[index];
    if(field==TM_SETTING_TARGETS && index<TARGETS_RECORD_ROWS) return &targets_preferences[index];
    if(field==TM_SETTING_EVENT_LIST && index<TM_EVENT_LIST_PREF_COUNT) return &event_list_preferences[index];
    if(field==TM_SETTING_COOP_PASSING && index<TM_COOP_PREF_COUNT) return &coop_preferences[index];
    return 0;
}
static unsigned preference_offset(unsigned field, unsigned index) {
    if(field==TM_SETTING_GRAB_PUNISH)
        return index==TM_GP_MASH_RELEASE?TARGETS_COLOR_OFFSET:index>=TM_GP_P3_CHARACTER?TEAM_CHARACTERS_OFFSET:
            index==TM_GP_MATE_PERCENT?COSTUME_WORD_OFFSET:index==TM_GP_ENEMY_TEAM?20:EVENT_MENUS_OFFSET;
    if(field==TM_SETTING_UPB_SWEETSPOT)
        return index==TM_UPB_B0XX?TEAM_CHARACTERS_OFFSET:index==TM_UPB_LANDING?GRABS_OFFSET:EVENT_MENUS_OFFSET;
    if(field==TM_SETTING_PASSING || (field==TM_SETTING_SWEETSPOT && index==TM_SWEETSPOT_MARTH)) return TEAM_CHARACTERS_OFFSET;
    if(field==TM_SETTING_GRABERCISE && index==TM_GRABS_STANDING) return COSTUME_WORD_OFFSET;
    if(field==TM_SETTING_TARGETS && index==TM_TARGETS_FULL_HOP) return TARGETS_FULL_HOP_OFFSET;
    if(IS_TARGETS_WORD_84(field,index) || IS_ESCAPE_IC_HANDOFF(field,index) || IS_GRABS_WORD_84(field,index) ||
        IS_POWERSHIELD_WORD_84(field,index))
        return TARGETS_COLOR_OFFSET;
    if(IS_GRABS_RANGE(field,index) || field==TM_SETTING_COOP_PASSING || IS_POWERSHIELD_WORD_88(field,index))
        return GRABS_RANGE_OFFSET;
    if(IS_POWERSHIELD_WORD_80(field,index)) return GRABS_OFFSET;
    if((field==TM_SETTING_GRABERCISE && index==TM_GRABS_MOVEMENT) ||
        field==TM_SETTING_TARGETS || field==TM_SETTING_EVENT_LIST) return GRABS_OFFSET;
    if(IS_ESCAPE(field)) return ESCAPES_OFFSET;
    if(field==TM_SETTING_EGGS_COUNTER || field==TM_SETTING_EGGS_SPAWN ||
        (field==TM_SETTING_TECHCHASE && index==TM_TECHCHASE_SIDE)) return COSTUME_WORD_OFFSET;
    if(field==TM_SETTING_LEDGEGRAB_RESET) return LEDGEGRAB_RESET_OFFSET;
    if(field==TM_SETTING_EDGEGUARD)
        return index>=TM_EG_UPB_OVERLAY_PLAYER?EDGEGUARD_UPB_OVERLAY_OFFSET:
            index>=TM_EG_RECOVERY_FOX_UPB?TEAM_CHARACTERS_OFFSET:
            index>=TM_EG_RECOVERY_FOX_SIDEB?EVENT_MENUS_OFFSET:
            index==TM_EG_PLAYER_POSITION?EDGEGUARD_OFFSET+8:
            index==TM_EG_CAMERA?EDGEGUARD_OFFSET+4:
            index==TM_EG_SIDE?20:
            index>=TM_EG_RECOVERY_YOSHI?EDGEGUARD2_OFFSET:
            EDGEGUARD_OFFSET+(index>=TM_EG_KB_HEIGHT?8:index>=TM_EG_PLAYER_PERCENT?4:0);
    if(field==TM_SETTING_REVERSAL || field==TM_SETTING_ATTACK_SHIELD || field==TM_SETTING_SWEETSPOT_DJ ||
        field==TM_SETTING_SWEETSPOT || (field==TM_SETTING_UNDERFIRE && index==TM_UNDERFIRE_LAVA_OVERLAY)) return 20;
    if(field==TM_SETTING_LEDGECHASE && (index==TM_LEDGECHASE_PRESET || index==TM_LEDGECHASE_AIR_ATTACK)) return 16;
    if(field==TM_SETTING_LOW_LASER && (index==TM_LOW_LASER_POSITION || index==TM_LOW_LASER_HEIGHT)) return 32;
    if(field==TM_SETTING_UNDERFIRE && index==TM_UNDERFIRE_REMOVE_PILLARS) return 9;
    return field==TM_SETTING_TECHCHASE?9:field==TM_SETTING_POWERSHIELD?16:12;
}
static unsigned read_bits(const uint8_t *r,unsigned offset) {
    return r[offset] | ((unsigned)r[offset+1]<<8) | ((unsigned)r[offset+2]<<16) | ((unsigned)r[offset+3]<<24);
}
static unsigned preference_value(const uint8_t *r,unsigned field,unsigned index) {
    const ExtensionPreference *p=preference(field,index);
    unsigned bits=read_bits(r,preference_offset(field,index));
    unsigned value=(bits>>p->shift)&((1u<<p->width)-1);
    /* Retain the original four attack bits; the fifth occupies new padding. */
    if(field==TM_SETTING_REVERSAL && index==TM_REV_ATTACK) value|=((bits>>20)&1)<<4;
    if(field==TM_SETTING_EDGEGUARD && index==TM_EG_PLAYER_POSITION) value=EG_POSITION_READ(value);
    if(field==TM_SETTING_LEDGEGRAB_RESET) value=LEDGEGRAB_RESET_READ(value);
    if(field==TM_SETTING_GRAB_PUNISH && index==TM_GP_RELEASE_HITS) value=!value;
    if(IS_GRABS_STANDING(field,index)) value=GRABS_STANDING_READ(value);
    else if(field==TM_SETTING_PASSING || field==TM_SETTING_COOP_PASSING || IS_ESCAPE(field) || IS_TARGETS_WORD_84(field,index))
        value=PASS_READ(p,value);
    unsigned top=top_bit(field,index);
    if(top) value|=((r[top/8]>>(top%8))&1)<<p->width;
    if(field==TM_SETTING_UPB_SWEETSPOT && index==TM_UPB_MARTH) value=UPB_MARTH_STORED(value);
    if(IS_EG_CAMERA(field,index)) {
        if(owns_globals(r) && (globals((uint8_t *)r)[EG_CAMERA_TOP_BYTE]&EG_CAMERA_TOP_BIT)) value|=2;
        value=EG_CAMERA_STORED(value);
    }
    /* Only a version 23 or later record owns word 80. */
    if(is_tech_followup(field,index) && (full(r) || version23(r) || version24(r) || version25(r)))
        value|=((read_bits(r,GRABS_OFFSET)>>TECH_FOLLOWUP_HIGH_SHIFT)&TECH_FOLLOWUP_HIGH_MASK)<<p->width;
    return value;
}
static void set_preference(uint8_t *r,unsigned field,unsigned index,unsigned value) {
    const ExtensionPreference *p=preference(field,index);
    if(field==TM_SETTING_EDGEGUARD && index==TM_EG_PLAYER_POSITION) value=EG_POSITION_STORED(value);
    if(field==TM_SETTING_LEDGEGRAB_RESET) value=LEDGEGRAB_RESET_STORED(value);
    if(field==TM_SETTING_GRAB_PUNISH && index==TM_GP_RELEASE_HITS) value=!value;
    if(field==TM_SETTING_UPB_SWEETSPOT && index==TM_UPB_MARTH) value=UPB_MARTH_STORED(value);
    if(IS_EG_CAMERA(field,index)) value=EG_CAMERA_STORED(value);
    if(IS_GRABS_STANDING(field,index)) value=GRABS_STANDING_STORED(value);
    else if(field==TM_SETTING_PASSING || field==TM_SETTING_COOP_PASSING || IS_ESCAPE(field) || IS_TARGETS_WORD_84(field,index))
        value=PASS_STORED(p,value);
    unsigned offset=preference_offset(field,index), mask=((1u<<p->width)-1)<<p->shift;
    unsigned bits=(read_bits(r,offset)&~mask)|((value<<p->shift)&mask);
    if(field==TM_SETTING_REVERSAL && index==TM_REV_ATTACK) bits=(bits&~(1u<<20))|((value>>4)<<20);
    for(unsigned byte=0;byte<4;++byte) r[offset+byte]=bits>>(byte*8);
    unsigned top=top_bit(field,index);
    if(top) {
        uint8_t *byte=&r[top/8], bit=1u<<top%8;
        *byte=value>>p->width?*byte|bit:*byte&~bit;
    }
    /* Only a version 28 or later record owns the global flags word. */
    if(IS_EG_CAMERA(field,index) && owns_globals(r)) {
        uint8_t *byte=&globals(r)[EG_CAMERA_TOP_BYTE];
        *byte=value>>p->width?*byte|EG_CAMERA_TOP_BIT:*byte&~EG_CAMERA_TOP_BIT;
    }
    if(is_tech_followup(field,index) && supported(r)) {
        unsigned high=read_bits(r,GRABS_OFFSET)&~(TECH_FOLLOWUP_HIGH_MASK<<TECH_FOLLOWUP_HIGH_SHIFT);
        high|=((value>>p->width)&TECH_FOLLOWUP_HIGH_MASK)<<TECH_FOLLOWUP_HIGH_SHIFT;
        for(unsigned byte=0;byte<4;++byte) r[GRABS_OFFSET+byte]=high>>(byte*8);
    }
}
static void init_shield_preferences(uint8_t *r) {
    memset(r+20,0,4);
    for(unsigned field=TM_SETTING_REVERSAL;field<=TM_SETTING_ATTACK_SHIELD;++field)
        for(unsigned i=0;i<preference_count(field);++i)
            set_preference(r,field,i,preference(field,i)->initial);
}
/* Initialize the Edgeguard preferences from index `first`, whose bytes the
 * caller has just claimed. Side and the Up-B Overlays (word 12, which the
 * migration to version 24 clears) are not in those bytes. */
static void init_edgeguard_preferences(uint8_t *r, unsigned first) {
    for(unsigned i=first;i<TM_EG_UPB_OVERLAY_PLAYER;++i)
        if(i!=TM_EG_SIDE) set_preference(r,TM_SETTING_EDGEGUARD,i,edgeguard_preferences[i].initial);
}
/* Initialize the event menus in word 68, which the caller has just claimed. */
static void init_event_menu_preferences(uint8_t *r) {
    for(unsigned i=0;i<TM_GP_PREF_COUNT;++i)
        if(i!=TM_GP_ENEMY_TEAM) set_preference(r,TM_SETTING_GRAB_PUNISH,i,grab_punish_preferences[i].initial);
    for(unsigned i=0;i<TM_UPB_PREF_COUNT;++i)
        set_preference(r,TM_SETTING_UPB_SWEETSPOT,i,upb_sweetspot_preferences[i].initial);
    for(unsigned i=0;i<TM_PASS_PREF_COUNT;++i)
        set_preference(r,TM_SETTING_PASSING,i,passing_preferences[i].initial);
}
/* Initialize the escape events' menus in word 76, which the caller has just
 * claimed, and Grabs-ercise's in every word it has rows in. */
static void init_escape_preferences(uint8_t *r) {
    for(unsigned i=0;i<TM_ESC_SAMUS_PREF_COUNT;++i)
        set_preference(r,TM_SETTING_ESCAPE_SAMUS,i,escape_samus_preferences[i].initial);
    for(unsigned i=0;i<ESCAPE_IC_RECORD_ROWS;++i)
        set_preference(r,TM_SETTING_ESCAPE_IC,i,escape_ic_preferences[i].initial);
    for(unsigned i=0;i<TM_GRABS_PREF_COUNT;++i)
        if(i!=TM_GRABS_PERCENT) set_preference(r,TM_SETTING_GRABERCISE,i,grabercise_preferences[i].initial);
}
void TMExtension_Init(uint8_t *r) {
    memset(r,0,TM_EXTENSION_SIZE);
    memset(event_colors(r),0,TM_EVENT_COLOR_SIZE); /* Every name Default. */
    memset(globals(r),0,TM_GLOBALS_SIZE); /* Every global flag Off, */
    memset(globals2(r),0,TM_GLOBALS2_SIZE); /* and every setting in the second word its default. */
    init_shield_preferences(r);
    r[0]='T'; r[1]='Y'; r[2]='E'; r[3]='X';
    r[4]=TM_EXTENSION_VERSION; r[5]=TM_EXTENSION_SIZE-8; r[6]=0xA5; r[7]=0x5A;
    for(unsigned i=0;i<TM_TECHCHASE_PREF_COUNT;++i)
        set_preference(r,TM_SETTING_TECHCHASE,i,tech_preferences[i].initial);
    for(unsigned i=0;i<TM_LEDGECHASE_PREF_COUNT;++i)
        set_preference(r,TM_SETTING_LEDGECHASE,i,ledge_preferences[i].initial);
    for(unsigned i=0;i<TM_UNDERFIRE_PREF_COUNT;++i)
        set_preference(r,TM_SETTING_UNDERFIRE,i,under_fire_preferences[i].initial);
    for(unsigned i=0;i<TM_LOW_LASER_PREF_COUNT;++i)
        set_preference(r,TM_SETTING_LOW_LASER,i,low_laser_preferences[i].initial);
    for(unsigned i=0;i<POWERSHIELD_RECORD_ROWS;++i)
        set_preference(r,TM_SETTING_POWERSHIELD,i,powershield_preferences[i].initial);
    init_edgeguard_preferences(r,0);
    init_event_menu_preferences(r);
    init_escape_preferences(r);
}
int TMExtension_Prepare(uint8_t *r) {
    if(!signature(r)) return TM_EXTENSION_ABSENT;
    /* Version 27 keeps every byte of version 26's and claims the event name
     * colors below the record, version 28 every byte of 27's and claims the
     * global flags word below those, and version 29 every byte of 28's and
     * claims the second global word below that (each zeroed below, with every
     * older migration's). Nothing else changes, so none of the older
     * migrations below run. */
    int claimed=version26(r), claimed_globals=claimed||version27(r), claimed_globals2=claimed_globals||version28(r);
    if(claimed_globals2) r[4]=TM_EXTENSION_VERSION;
    int v14=version14(r), v15=version15(r), v16=version16(r), v17=version17(r), v18=version18(r), v19=version19(r), v20=version20(r), v21=version21(r), v22=version22(r), v23=version23(r), v24=version24(r), v25=version25(r), migrated=legacy(r),
        keep_shield=version11(r)||version12(r)||version13(r)||v14||v15||v16||v17||v18||v19||v20||v21||v22||v23||v24||v25, keep_randall=version13(r)||v14||v15||v16||v17||v18||v19||v20||v21||v22||v23||v24||v25;
    if(migrated) {
        uint8_t old[TM_EXTENSION_LEGACY_SIZE]; memcpy(old,r,sizeof(old));
        TMExtension_Init(r);
        /* Existing palette/Tech fields and still-unclaimed padding retain
         * their bits. Initialize CPU color to Lavender and the two new selectors
         * to zero in byte 11, preserving its remaining high padding bit.
         * Byte 10's top padding bit is now Player Distance's top bit. */
        memcpy(r+8,old+8,3);
        r[10]&=0x7F;
        r[11]=(old[11]&0x80)|(r[11]&7);
    } else if(version11(r)) {
        /* Keep every previous preference/padding bit except the newly claimed
         * Shield DI bit. Old invalid actions must not become new choices. */
        unsigned action=(read_bits(r,20)>>9)&15;
        if(action>=10) set_preference(r,TM_SETTING_ATTACK_SHIELD,TM_AOS_ACTION,0);
        set_preference(r,TM_SETTING_ATTACK_SHIELD,TM_AOS_SHIELD_DI,0);
        unsigned attack=read_bits(r,20)&15;
        set_preference(r,TM_SETTING_REVERSAL,TM_REV_ATTACK,attack<14?attack:0);
        r[4]=TM_EXTENSION_VERSION;
        migrated=1;
    } else if(version12(r) || version13(r) || v14 || v15 || v16 || v17 || v18 || v19 || v20 || v21 || v22 || v23 || v24 || v25) {
        r[4]=TM_EXTENSION_VERSION; /* Only the byte-8 bits below and appended bytes are newly owned. */
        migrated=1;
    } else if(version10(r)) {
        r[4]=TM_EXTENSION_VERSION; r[5]=TM_EXTENSION_SIZE-8;
        migrated=1;
    } else if(version2(r) || version3(r) || version4(r) || version5(r) || version6(r) || version7(r) || version8(r) || version9(r)) {
        // Move the expanded action index to the spare final byte. Keep all
        // older choices and the intervening event preferences intact.
        int v2=version2(r), v4=version4(r), v5=version5(r), v6=version6(r), v7=version7(r), v8=version8(r), v9=version9(r);
        unsigned action=(read_bits(r,12)>>15)&(v2?3:7);
        unsigned preset=v9?r[19]&15:(read_bits(r,12)>>6)&7;
        r[4]=TM_EXTENSION_VERSION;
        r[5]=TM_EXTENSION_SIZE-8;
        if(!v7 && !v8 && !v9) set_preference(r,TM_SETTING_LEDGECHASE,TM_LEDGECHASE_CPU_ACTION,migrate_ledge_action(action+v2));
        if(!v4 && !v5 && !v6 && !v7 && !v8 && !v9) {
            set_preference(r,TM_SETTING_TECHCHASE,TM_TECHCHASE_HEIGHT,0);
            set_preference(r,TM_SETTING_TECHCHASE,TM_TECHCHASE_DISTANCE,0);
            set_preference(r,TM_SETTING_UNDERFIRE,TM_UNDERFIRE_ATTACK_PARTICLES,0);
        }
        if(!v5 && !v6 && !v7 && !v8 && !v9) set_preference(r,TM_SETTING_UNDERFIRE,TM_UNDERFIRE_COUNTER_SCORE,0);
        if(!v6 && !v7 && !v8 && !v9) for(unsigned i=0;i<TM_LOW_LASER_PREF_COUNT;++i)
            set_preference(r,TM_SETTING_LOW_LASER,i,low_laser_preferences[i].initial);
        /* Claim only the four newly owned bytes, never inherited score padding. */
        if(!v8 && !v9) {
            memset(r+16,0,4);
            for(unsigned i=0;i<POWERSHIELD_RECORD_ROWS;++i)
                set_preference(r,TM_SETTING_POWERSHIELD,i,powershield_preferences[i].initial);
        }
        set_preference(r,TM_SETTING_LEDGECHASE,TM_LEDGECHASE_PRESET,preset<(v9?14:7)?preset:0);
        if(!v9) set_preference(r,TM_SETTING_LEDGECHASE,TM_LEDGECHASE_AIR_ATTACK,0);
        set_preference(r,TM_SETTING_LEDGECHASE,TM_LEDGECHASE_ENTRY,LC_ENTRY_JUMP);
        set_preference(r,TM_SETTING_LEDGECHASE,TM_LEDGECHASE_HOP_HEIGHT,LC_HOP_LOW);
        migrated=1;
    } else if(!supported(r)) return TM_EXTENSION_UNSUPPORTED;
    if(migrated && !keep_shield) init_shield_preferences(r);
    /* Older records never owned these padding bits; they must not turn anything on. */
    if(migrated && !keep_randall) r[8]&=~RANDALL_BIT;
    if(migrated && !v14 && !v15 && !v16 && !v17 && !v18 && !v19 && !v20 && !v21 && !v22 && !v23 && !v24 && !v25) r[8]&=~ACT_OO_ATTACK_BITS;
    /* Version 25 ends at byte 87: claim word 88, the score slot Ledgechase
     * never used (it can't hold a score: no build wrote one, but zero it all
     * the same). Versions 23 and 24 end at byte 83: claim word 84 too, and for
     * 23 word 12's retired bits below. Version 22 ends at byte 79: claim only Grabs-ercise's word 80. Version 21
     * ends at byte 75: claim the escape events' word too. Version
     * 20 ends at byte 71: claim the team select's word too, keeping the event
     * menus. Version 19 ends at byte 67: claim the event menus' word
     * too. Version 18 ends at byte 63: claim the second Edgeguard word too.
     * Version 17 ends at
     * byte 51: claim all the Edgeguard words. Version 16 ends at byte 49: claim
     * the costumes too. Version 15 ends at byte 35: keep its colors and Low
     * Laser byte and claim the grid cells too. Every older record ends at byte
     * 23: claim the color bytes as all-legacy too. */
    if(migrated) {
        unsigned from=v25?GRABS_RANGE_OFFSET:v23||v24?TARGETS_COLOR_OFFSET:v22?GRABS_OFFSET:v21?ESCAPES_OFFSET:v20?TEAM_CHARACTERS_OFFSET:v19?EVENT_MENUS_OFFSET:v18?EDGEGUARD2_OFFSET:v17?EDGEGUARD_OFFSET:v16?COSTUME_OFFSET:v15?GRID_OFFSET:COLOR_EXTRA_OFFSET;
        r[5]=TM_EXTENSION_SIZE-8; memset(r+from,0,TM_EXTENSION_SIZE-from);
        if(!v19 && !v20 && !v21 && !v22 && !v23 && !v24 && !v25) init_edgeguard_preferences(r,v18?TM_EG_RECOVERY_YOSHI:0);
        if(!v20 && !v21 && !v22 && !v23 && !v24 && !v25) init_event_menu_preferences(r);
        if(!v22 && !v23 && !v24 && !v25) init_escape_preferences(r);
        /* Version 24 claims word 12's retired bits from every older record,
         * after the version 2..8 migration above has read the old preset out
         * of them. FH Multi Lasers reads 0 there: Off. A version 24 or 25
         * record already owns them, and keeps its FH Multi Lasers. */
        if(!v24 && !v25) {
            unsigned word12=read_bits(r,TARGETS_FULL_HOP_OFFSET)&~RETIRED_LEDGE_BITS;
            for(unsigned byte=0;byte<4;++byte) r[TARGETS_FULL_HOP_OFFSET+byte]=word12>>(byte*8);
        }
        /* Version 26 turns Grabs-ercise's CPU Percent, word 80 bits 0..3 in
         * versions 23 to 25, into CPU Percent Min and Max in the word 88 just
         * claimed, and frees those bits. Older records zeroed word 80 above,
         * which reads as Random: the range's defaults. */
        unsigned word80=read_bits(r,GRABS_OFFSET), choice=word80&OLD_GRABS_PERCENT_MASK;
        set_preference(r,TM_SETTING_GRABERCISE,TM_GRABS_PERCENT_MIN,old_percent_range(choice,TM_GRABS_PERCENT_MIN));
        set_preference(r,TM_SETTING_GRABERCISE,TM_GRABS_PERCENT_MAX,old_percent_range(choice,TM_GRABS_PERCENT_MAX));
        word80&=~OLD_GRABS_PERCENT_MASK;
        for(unsigned byte=0;byte<4;++byte) r[GRABS_OFFSET+byte]=word80>>(byte*8);
    }
    /* Version 27 claims score slots 20..27 from every older record. No event
     * ever saved a score there (notes/SCORE-STORAGE-AUDIT.md), but zero them
     * all the same: every name starts Default. Every value is a choice, so
     * they never need repairing. */
    if(migrated || claimed) memset(event_colors(r),0,TM_EVENT_COLOR_SIZE);
    /* Version 28 claims score slot 19 from every older record the same way:
     * every global flag starts Off. */
    if(migrated || claimed_globals) memset(globals(r),0,TM_GLOBALS_SIZE);
    /* Version 29 claims score slot 18 the same way: every setting in it starts
     * as its default. */
    if(migrated || claimed_globals2) memset(globals2(r),0,TM_GLOBALS2_SIZE);
    int changed=0;
    for(unsigned slot=0;slot<TM_OSD_CATEGORIES;++slot)
        if(color_extra(r,slot)>=COLOR_EXTRA_COUNT) { set_color_extra(r,slot,0); changed=1; }
    for(unsigned slot=0;slot<TM_OSD_GRID_SLOTS;++slot)
        if(grid_cell(r,slot)>TM_OSD_GRID_POSITIONS) { set_grid_cell(r,slot,0); changed=1; }
    for(unsigned player=0;player<2;++player)
        if((r[COSTUME_OFFSET+player]&COSTUME_MASK)>=TM_EXTENSION_COSTUMES) { r[COSTUME_OFFSET+player]&=~COSTUME_MASK; changed=1; }
    static const uint8_t fields[]={TM_SETTING_TECHCHASE,TM_SETTING_LEDGECHASE,TM_SETTING_UNDERFIRE,
        TM_SETTING_LOW_LASER,TM_SETTING_POWERSHIELD,TM_SETTING_REVERSAL,TM_SETTING_ATTACK_SHIELD,TM_SETTING_EDGEGUARD,
        TM_SETTING_GRAB_PUNISH,TM_SETTING_UPB_SWEETSPOT,TM_SETTING_EGGS_COUNTER,TM_SETTING_PASSING,
        TM_SETTING_ESCAPE_SAMUS,TM_SETTING_ESCAPE_IC,TM_SETTING_COOP_PASSING};
    /* Grabs-ercise is left out: every value of each of its rows is valid but
     * CPU Movement's 3, CPU DI's 5 to 7, ASDI's 7
     * and the percents' 257 to 511, which read as their defaults (see
     * TMExtension_GrabsBits), so checking them would only cost time. */
    for(unsigned f=0;f<sizeof(fields);++f) {
        unsigned field=fields[f], count=preference_count(field);
        for(unsigned i=0;i<count;++i) {
            const ExtensionPreference *p=preference(field,i);
            /* Every value of a field this wide is valid (the toggle masks);
             * Reversal's attack has a fifth bit elsewhere. */
            if(p->count==(1u<<p->width) && !(field==TM_SETTING_REVERSAL && i==TM_REV_ATTACK)) continue;
            /* Read-tolerant padding. */
            if((field==TM_SETTING_EDGEGUARD && i==TM_EG_SIDE) || (field==TM_SETTING_GRAB_PUNISH && i==TM_GP_ENEMY_TEAM)) continue;
            unsigned value=preference_value(r,field,i);
            if(value>=p->count) { set_preference(r,field,i,p->initial); changed=1; }
        }
    }
    return migrated||claimed_globals2?TM_EXTENSION_MIGRATED:changed?TM_EXTENSION_REPAIRED:TM_EXTENSION_READY;
}
uint32_t TMExtension_Read(const uint8_t *r,unsigned field,unsigned index) {
    int v2=version2(r), older=v2||version3(r), v4=version4(r), v5=version5(r), v6=version6(r), v7=version7(r), v8=version8(r), v9=version9(r), v10=version10(r), v11=version11(r), v12=version12(r), v13=version13(r), v14=version14(r), v15=version15(r), v16=version16(r), v17=version17(r), v18=version18(r), v19=version19(r), v20=version20(r), v21=version21(r), v22=version22(r), v23=version23(r), v24=version24(r), v25=version25(r),
        current=full(r)||older||v4||v5||v6||v7||v8||v9||v10||v11||v12||v13||v14||v15||v16||v17||v18||v19||v20||v21||v22||v23||v24||v25, old=legacy(r);
    /* Only a version 27 or later record owns the event name colors, only a
     * version 28 or later one the global flags, and only a version 29 one the
     * second global word. */
    if(field==TM_SETTING_EVENT_COLOR_SLOT)
        return owns_colors(r) && index<TM_EVENT_COLOR_SLOTS?event_color(r,index):TM_EVENT_COLOR_DEFAULT;
    if(global_ps_row(field,index)) {
        unsigned count=ps_row_mask(index)+1, initial=ps_row_default(index);
        if(!supported(r)) return initial;
        return (((globals2((uint8_t *)r)[ps_row_byte(index)]>>ps_row_shift(index))&ps_row_mask(index))+initial)%count;
    }
    if(global_bit(field,index))
        return owns_globals(r)?!!(globals((uint8_t *)r)[0]&global_bit(field,index)):0;
    if(global_precision(field,index))
        return owns_globals(r)?globals((uint8_t *)r)[ESCAPE_IC_PRECISION_BYTE]&ESCAPE_IC_PRECISION_MASK:0;
    if(hop_line(field,index)) return TMExtension_Read(r,TM_SETTING_TARGETS,hop_line_index(index));
    if(global_target_size(field,index)) {
        unsigned initial=target_size_default(index);
        unsigned stored=owns_globals(r)?(globals((uint8_t *)r)[TARGETS_SIZE_BYTE]>>target_size_shift(index))&TARGETS_SIZE_MASK:0;
        return stored<TM_TARGETS_SIZE_COUNT?(stored+initial)%TM_TARGETS_SIZE_COUNT:initial;
    }
    if(global_line(field,index)) {
        unsigned initial=TM_LineDefault(index);
        unsigned stored=owns_globals(r)?(*line_byte((uint8_t *)r,index)>>line_shift(index))&15:0;
        return stored<TM_TARGETS_COLOR_COUNT?(stored+initial)%TM_TARGETS_COLOR_COUNT:initial;
    }
    if(field==TM_SETTING_LINE_COLOR) return 0;
    if(field==TM_SETTING_OSD_COLOR_EXTRA) {
        unsigned value=(full(r)||v15||v16||v17||v18||v19||v20||v21||v22||v23||v24||v25) && index<TM_OSD_CATEGORIES?color_extra(r,index):0;
        return value<COLOR_EXTRA_COUNT?value:0;
    }
    if(field==TM_SETTING_OSD_GRID_CELL) {
        unsigned value=(full(r)||v16||v17||v18||v19||v20||v21||v22||v23||v24||v25) && index<TM_OSD_GRID_SLOTS?grid_cell(r,index):0;
        return value<=TM_OSD_GRID_POSITIONS?value:0;
    }
    if(field==TM_SETTING_COSTUME) {
        unsigned value=(full(r)||v17||v18||v19||v20||v21||v22||v23||v24||v25) && index<2?r[COSTUME_OFFSET+index]&COSTUME_MASK:0;
        return value<TM_EXTENSION_COSTUMES?value:0;
    }
    if(field==TM_SETTING_OSD_COLOR && index==TM_GLOBAL_ASMASH_RELEASE_ID)
        return current||old?r[8]&7:0;
    if(field==TM_SETTING_OSD_COLOR && index==TM_GLOBAL_ACT_OO_ATTACK_ID)
        return full(r)||v14||v15||v16||v17||v18||v19||v20||v21||v22||v23||v24||v25?(r[8]&ACT_OO_ATTACK_BITS)>>ACT_OO_ATTACK_SHIFT:0;
    if(field==TM_SETTING_FLAG && index==TM_FLAG_RANDALL)
        return full(r)||v13||v14||v15||v16||v17||v18||v19||v20||v21||v22||v23||v24||v25?!!(r[8]&RANDALL_BIT):0;
    if(field==TM_SETTING_FLAG && index==TM_FLAG_DONT_RESET_TIMERS)
        return current||old?!!(r[8]&DONT_RESET_TIMERS_BIT):0;
    /* Records before version 11 end before word 20. */
    if(field==TM_SETTING_FLAG && index==TM_FLAG_BLAST_ZONES)
        return full(r)||v11||v12||v13||v14||v15||v16||v17||v18||v19||v20||v21||v22||v23||v24||v25?!!(r[BLAST_ZONES_BYTE]&BLAST_ZONES_BIT):0;
    /* Only a version 23 or later record owns word 80. */
    if(field==TM_SETTING_FLAG && index==TM_FLAG_INVINCIBILITY_ENDING)
        return full(r)||v23||v24||v25?!!(r[ENDING_BYTE]&ENDING_BIT):0;
    if(field==TM_SETTING_FLAG && index==TM_FLAG_DEBUG_CONSOLE_OFF)
        return full(r)||v23||v24||v25?!!(r[CONSOLE_OFF_BYTE]&CONSOLE_OFF_BIT):0;
    if(field==TM_SETTING_FLAG && index==TM_FLAG_RANDALL_TIMER)
        return full(r)||v23||v24||v25?!!(r[RANDALL_TIMER_BYTE]&RANDALL_TIMER_BIT):0;
    /* Bit 3 was CPU Percent's top bit until version 26. */
    if(field==TM_SETTING_FLAG && index==TM_FLAG_TRAILS_TRANSLUCENT)
        return full(r)?!!(r[TRAILS_TRANSLUCENT_BYTE]&TRAILS_TRANSLUCENT_BIT):0;
    const ExtensionPreference *p=preference(field,index);
    if(!p) return 0;
    /* Version 18 records own the first Edgeguard words, version 19 the rest
     * but word 68, which version 20 records own too, and version 21 word 72.
     * Only a version 24 or later record owns the Up-B Overlays' word 12 bits:
     * before that, they could still hold Ledgechase's old action. */
    if(field==TM_SETTING_EDGEGUARD) {
        int owned=index>=TM_EG_UPB_OVERLAY_PLAYER?full(r)||v24||v25:
            full(r)||v21||v22||v23||v24||v25||(index<TM_EG_RECOVERY_FOX_UPB && (v20||(index<TM_EG_RECOVERY_FOX_SIDEB && (v19||(v18 && index<TM_EG_RECOVERY_YOSHI)))));
        unsigned value=owned?preference_value(r,field,index):p->initial;
        return value<p->count?value:p->initial;
    }
    /* Version 17 is the first to own the costume bytes. */
    if(field==TM_SETTING_EGGS_COUNTER || field==TM_SETTING_EGGS_SPAWN ||
        (field==TM_SETTING_TECHCHASE && index==TM_TECHCHASE_SIDE)) {
        unsigned value=full(r)||v17||v18||v19||v20||v21||v22||v23||v24||v25?preference_value(r,field,index):p->initial;
        return value<p->count?value:p->initial;
    }
    /* Version 15 is the first to own byte 34. */
    if(field==TM_SETTING_LEDGEGRAB_RESET)
        return full(r)||v15||v16||v17||v18||v19||v20||v21||v22||v23||v24||v25?preference_value(r,field,index):p->initial;
    /* Only a version 23 or later record owns word 80, only a version 24 or
     * later record FH Multi Lasers' bits in word 12, and only a version 25 or
     * later record the colors' word 84: older ones read the defaults. A stored
     * FH Multi Lasers or color past its choices reads as the default. */
    if(field==TM_SETTING_TARGETS || field==TM_SETTING_EVENT_LIST) {
        unsigned offset=preference_offset(field,index);
        int owned=full(r)||v25||((v23||v24) && offset==GRABS_OFFSET)||(v24 && offset==TARGETS_FULL_HOP_OFFSET);
        unsigned value=owned?preference_value(r,field,index):p->initial;
        return value<p->count?value:p->initial;
    }
    /* Version 22 records own word 76, only version 23 and later records word
     * 80, only version 25 and later records Escape ICs Grab's Handoff and
     * Grabs-ercise's DI rows and Late Frames OSD in word 84, and only a
     * version 26 record Grabs-ercise's percent range in word 88. An older
     * record reads the range its CPU Percent becomes when it migrates. */
    if(IS_GRABS_RANGE(field,index) && !full(r))
        return old_percent_range(v23||v24||v25?read_bits(r,GRABS_OFFSET)&OLD_GRABS_PERCENT_MASK:0,index);
    /* Only a version 26 record owns Passing Practice Co-op's bits in word 88. */
    if(field==TM_SETTING_COOP_PASSING) {
        unsigned value=full(r)?preference_value(r,field,index):p->initial;
        return value<p->count?value:p->initial;
    }
    if(IS_ESCAPE(field)) {
        unsigned offset=preference_offset(field,index);
        int owned=full(r)||(v25 && offset!=GRABS_RANGE_OFFSET)||((v23||v24) && offset!=TARGETS_COLOR_OFFSET)||
            (v22 && offset!=GRABS_OFFSET && offset!=TARGETS_COLOR_OFFSET);
        unsigned value=owned?preference_value(r,field,index):p->initial;
        return value<p->count?value:p->initial;
    }
    /* Version 20 is the first to own the event menus' word, and version 21 the
     * team select's. */
    /* Only version 21 records own word 72. */
    if(field==TM_SETTING_PASSING || (field==TM_SETTING_SWEETSPOT && index==TM_SWEETSPOT_MARTH)) {
        unsigned value=full(r)||v21||v22||v23||v24||v25?preference_value(r,field,index):p->initial;
        return value<p->count?value:p->initial;
    }
    /* Only a version 25 or later record owns Grab Punish's Mash Out Release,
     * in words 84 and 80: an older one reads Ground. */
    if(field==TM_SETTING_GRAB_PUNISH && index==TM_GP_MASH_RELEASE) {
        unsigned value=full(r)||v25?preference_value(r,field,index):p->initial;
        return value<p->count?value:p->initial;
    }
    if(field==TM_SETTING_GRAB_PUNISH || field==TM_SETTING_UPB_SWEETSPOT) {
        int team_word=field==TM_SETTING_GRAB_PUNISH?index>=TM_GP_P3_CHARACTER:index==TM_UPB_B0XX;
        int word80=field==TM_SETTING_UPB_SWEETSPOT && index==TM_UPB_LANDING;
        unsigned value=full(r)||v23||v24||v25||(!word80 && (v21||v22||(v20 && !team_word)))?preference_value(r,field,index):p->initial;
        return value<p->count?value:p->initial;
    }
    if((field==TM_SETTING_REVERSAL || field==TM_SETTING_ATTACK_SHIELD) && !full(r) && !v11 && !v12 && !v13 && !v14 && !v15 && !v16 && !v17 && !v18 && !v19 && !v20 && !v21 && !v22 && !v23 && !v24 && !v25) return p->initial;
    /* Records before version 11 end before word 20. */
    if(((field==TM_SETTING_UNDERFIRE && index==TM_UNDERFIRE_LAVA_OVERLAY) || field==TM_SETTING_SWEETSPOT_DJ || field==TM_SETTING_SWEETSPOT) && !full(r) && !v11 && !v12 && !v13 && !v14 && !v15 && !v16 && !v17 && !v18 && !v19 && !v20 && !v21 && !v22 && !v23 && !v24 && !v25) return p->initial;
    if(v11 && field==TM_SETTING_ATTACK_SHIELD && index==TM_AOS_SHIELD_DI) return p->initial;
    if(v11 && field==TM_SETTING_ATTACK_SHIELD && index==TM_AOS_ACTION) {
        unsigned action=(read_bits(r,20)>>9)&15;
        return action<10?action:0;
    }
    if(v11 && field==TM_SETTING_REVERSAL && index==TM_REV_ATTACK) return (r[20]&15)<14?r[20]&15:0;
    /* Only a version 25 or later record owns word 84, and only a version 26 or
     * later record Laser Pattern's and Falco Position's bits in words 88 and
     * 80, and Laser Height's top bit (word 88 bit 31): an older one reads the
     * height's low bits alone, which hold all it ever stored. */
    if(IS_POWERSHIELD_WORD_84(field,index) && !full(r) && !v25) return p->initial;
    if((IS_POWERSHIELD_WORD_88(field,index) || IS_POWERSHIELD_WORD_80(field,index)) && !full(r)) return p->initial;
    if(field==TM_SETTING_POWERSHIELD && index==TM_PS_HEIGHT && !full(r)) {
        unsigned value=v8||v9||v10||v11||v12||v13||v14||v15||v16||v17||v18||v19||v20||v21||v22||v23||v24||v25?
            preference_value(r,field,index)&((1u<<p->width)-1):p->initial;
        return value<=TM_PS_HEIGHT_HIGH?value:p->initial;
    }
    if(field==TM_SETTING_POWERSHIELD && !full(r) && !v8 && !v9 && !v10 && !v11 && !v12 && !v13 && !v14 && !v15 && !v16 && !v17 && !v18 && !v19 && !v20 && !v21 && !v22 && !v23 && !v24 && !v25) return p->initial;
    /* Only a version 24 or later record owns word 12's retired bits: before
     * that, bit 15 could still hold Ledgechase's old action. */
    if(field==TM_SETTING_LOW_LASER && index==TM_LOW_LASER_LOW_LINE && !full(r) && !v24 && !v25) return p->initial;
    /* Older records end before byte 35. */
    if(field==TM_SETTING_LOW_LASER && index>=TM_LOW_LASER_POSITION && !full(r) && !v15 && !v16 && !v17 && !v18 && !v19 && !v20 && !v21 && !v22 && !v23 && !v24 && !v25) return p->initial;
    if(field==TM_SETTING_LOW_LASER && !full(r) && !v6 && !v7 && !v8 && !v9 && !v10 && !v11 && !v12 && !v13 && !v14 && !v15 && !v16 && !v17 && !v18 && !v19 && !v20 && !v21 && !v22 && !v23 && !v24 && !v25) return p->initial;
    if(field==TM_SETTING_LEDGECHASE && !full(r) && !v10 && !v11 && !v12 && !v13 && !v14 && !v15 && !v16 && !v17 && !v18 && !v19 && !v20 && !v21 && !v22 && !v23 && !v24 && !v25) {
        if(index==TM_LEDGECHASE_ENTRY || index==TM_LEDGECHASE_HOP_HEIGHT) return p->initial;
        if(v9 && index==TM_LEDGECHASE_PRESET) return (r[19]&15)<14?r[19]&15:0;
    }
    if(field==TM_SETTING_LEDGECHASE && !full(r) && !v10 && !v11 && !v12 && !v13 && !v14 && !v15 && !v16 && !v17 && !v18 && !v19 && !v20 && !v21 && !v22 && !v23 && !v24 && !v25 && !v9) {
        if(index==TM_LEDGECHASE_AIR_ATTACK) return p->initial;
        if(index==TM_LEDGECHASE_PRESET) {
            unsigned preset=current?(read_bits(r,12)>>6)&7:0;
            return preset<7?preset:0;
        }
    }
    if(v4 && field==TM_SETTING_UNDERFIRE && index==TM_UNDERFIRE_COUNTER_SCORE) return 0;
    if(older && ((field==TM_SETTING_TECHCHASE && index>=TM_TECHCHASE_HEIGHT) || field==TM_SETTING_UNDERFIRE)) return p->initial;
    unsigned value=p->initial;
    if((older||v4||v5||v6) && field==TM_SETTING_LEDGECHASE && index==TM_LEDGECHASE_CPU_ACTION)
        return migrate_ledge_action(((read_bits(r,12)>>15)&(v2?3:7))+v2);
    if(current || (old && field==TM_SETTING_TECHCHASE && index<TM_TECHCHASE_CPU_COLOR))
        value=preference_value(r,field,index);
    return value<p->count?value:p->initial;
}
int TMExtension_Write(uint8_t *r,unsigned field,unsigned index,uint32_t value) {
    if(hop_line(field,index)) return TMExtension_Write(r,TM_SETTING_TARGETS,hop_line_index(index),value);
    int line=global_line(field,index);
    int color=field==TM_SETTING_OSD_COLOR && index==TM_GLOBAL_ASMASH_RELEASE_ID;
    int attack=field==TM_SETTING_OSD_COLOR && index==TM_GLOBAL_ACT_OO_ATTACK_ID;
    int randall=field==TM_SETTING_FLAG && index==TM_FLAG_RANDALL;
    int timers=field==TM_SETTING_FLAG && index==TM_FLAG_DONT_RESET_TIMERS;
    int blast=field==TM_SETTING_FLAG && index==TM_FLAG_BLAST_ZONES;
    int ending=field==TM_SETTING_FLAG && index==TM_FLAG_INVINCIBILITY_ENDING;
    int console=field==TM_SETTING_FLAG && index==TM_FLAG_DEBUG_CONSOLE_OFF;
    int randall_timer=field==TM_SETTING_FLAG && index==TM_FLAG_RANDALL_TIMER;
    int translucent=field==TM_SETTING_FLAG && index==TM_FLAG_TRAILS_TRANSLUCENT;
    unsigned threat=global_bit(field,index);
    int precision=global_precision(field,index);
    int size=global_target_size(field,index);
    int ps_row=global_ps_row(field,index);
    int extra=field==TM_SETTING_OSD_COLOR_EXTRA && index<TM_OSD_CATEGORIES;
    int grid=field==TM_SETTING_OSD_GRID_CELL && index<TM_OSD_GRID_SLOTS;
    int costume=field==TM_SETTING_COSTUME && index<2;
    int name=field==TM_SETTING_EVENT_COLOR_SLOT && index<TM_EVENT_COLOR_SLOTS;
    const ExtensionPreference *p=preference(field,index);
    if(!color && !attack && !randall && !timers && !blast && !ending && !console && !randall_timer && !translucent && !threat && !precision && !size && !ps_row && !line && !extra && !grid && !costume && !name && !p) return 0;
    if(value >= (color||attack?8:randall||timers||blast||ending||console||randall_timer||translucent||threat?2:precision?TM_ESC_IC_PRECISION_COUNT:size?TM_TARGETS_SIZE_COUNT:ps_row?ps_row_mask(index)+1:line?TM_TARGETS_COLOR_COUNT:extra?COLOR_EXTRA_COUNT:grid?TM_OSD_GRID_POSITIONS+1:costume?TM_EXTENSION_COSTUMES:name?TM_EVENT_COLOR_COUNT:p->count)) return 0;
    if(signature(r) && !supported(r) && !legacy(r) && !version2(r) && !version3(r) && !version4(r) && !version5(r) && !version6(r) && !version7(r) && !version8(r) && !version9(r) && !version10(r) && !version11(r) && !version12(r) && !version13(r) && !version14(r) && !version15(r) && !version16(r) && !version17(r) && !version18(r) && !version19(r) && !version20(r) && !version21(r) && !version22(r) && !version23(r) && !version24(r) && !version25(r) && !version26(r) && !version27(r) && !version28(r)) return 0;
    uint8_t before[TM_EXTENSION_SIZE]; memcpy(before,r,sizeof(before));
    uint8_t name_before=name?event_colors(r)[index/2]:0; /* Migrating changes the record's bytes too. */
    uint8_t globals_before=threat?globals(r)[0]:0;
    uint8_t precision_before=precision?globals(r)[ESCAPE_IC_PRECISION_BYTE]:0;
    /* Half Zoomed Out's top bit is outside the record. */
    int camera=IS_EG_CAMERA(field,index);
    uint8_t camera_before=camera?globals(r)[EG_CAMERA_TOP_BYTE]:0;
    uint8_t size_before=size?globals(r)[TARGETS_SIZE_BYTE]:0;
    uint8_t ps_row_before=ps_row?globals2(r)[ps_row_byte(index)]:0;
    uint8_t line_before=line?*line_byte(r,index):0;
    if(legacy(r) || version2(r) || version3(r) || version4(r) || version5(r) || version6(r) || version7(r) || version8(r) || version9(r) || version10(r) || version11(r) || version12(r) || version13(r) || version14(r) || version15(r) || version16(r) || version17(r) || version18(r) || version19(r) || version20(r) || version21(r) || version22(r) || version23(r) || version24(r) || version25(r) || version26(r) || version27(r) || version28(r)) TMExtension_Prepare(r);
    else if(!supported(r)) TMExtension_Init(r);
    if(color) r[8]=(r[8]&~7u)|value;
    else if(attack) r[8]=(r[8]&~ACT_OO_ATTACK_BITS)|(value<<ACT_OO_ATTACK_SHIFT);
    else if(randall) r[8]=(r[8]&~RANDALL_BIT)|(value?RANDALL_BIT:0);
    else if(timers) r[8]=(r[8]&~DONT_RESET_TIMERS_BIT)|(value?DONT_RESET_TIMERS_BIT:0);
    else if(blast) r[BLAST_ZONES_BYTE]=(r[BLAST_ZONES_BYTE]&~BLAST_ZONES_BIT)|(value?BLAST_ZONES_BIT:0);
    else if(ending) r[ENDING_BYTE]=(r[ENDING_BYTE]&~ENDING_BIT)|(value?ENDING_BIT:0);
    else if(console) r[CONSOLE_OFF_BYTE]=(r[CONSOLE_OFF_BYTE]&~CONSOLE_OFF_BIT)|(value?CONSOLE_OFF_BIT:0);
    else if(randall_timer) r[RANDALL_TIMER_BYTE]=(r[RANDALL_TIMER_BYTE]&~RANDALL_TIMER_BIT)|(value?RANDALL_TIMER_BIT:0);
    else if(translucent) r[TRAILS_TRANSLUCENT_BYTE]=(r[TRAILS_TRANSLUCENT_BYTE]&~TRAILS_TRANSLUCENT_BIT)|(value?TRAILS_TRANSLUCENT_BIT:0);
    else if(threat) globals(r)[0]=(globals(r)[0]&~threat)|(value?threat:0);
    else if(precision) {
        uint8_t *byte=&globals(r)[ESCAPE_IC_PRECISION_BYTE];
        *byte=(*byte&~ESCAPE_IC_PRECISION_MASK)|value;
    }
    else if(size) {
        unsigned shift=target_size_shift(index), stored=(value+TM_TARGETS_SIZE_COUNT-target_size_default(index))%TM_TARGETS_SIZE_COUNT;
        uint8_t *byte=&globals(r)[TARGETS_SIZE_BYTE];
        *byte=(*byte&~(TARGETS_SIZE_MASK<<shift))|(stored<<shift);
    }
    else if(ps_row) {
        unsigned stored=(value+ps_row_mask(index)+1-ps_row_default(index))%(ps_row_mask(index)+1);
        uint8_t *byte=&globals2(r)[ps_row_byte(index)];
        *byte=(*byte&~(ps_row_mask(index)<<ps_row_shift(index)))|stored<<ps_row_shift(index);
    }
    else if(line) {
        unsigned shift=line_shift(index), stored=(value+TM_TARGETS_COLOR_COUNT-TM_LineDefault(index))%TM_TARGETS_COLOR_COUNT;
        uint8_t *byte=line_byte(r,index);
        *byte=(*byte&~(15u<<shift))|(stored<<shift);
    }
    else if(extra) set_color_extra(r,index,value);
    else if(grid) set_grid_cell(r,index,value);
    else if(costume) r[COSTUME_OFFSET+index]=(r[COSTUME_OFFSET+index]&~COSTUME_MASK)|value;
    else if(name) set_event_color(r,index,value);
    else set_preference(r,field,index,value);
    if(name && event_colors(r)[index/2]!=name_before) return 1;
    if(threat && globals(r)[0]!=globals_before) return 1;
    if(precision && globals(r)[ESCAPE_IC_PRECISION_BYTE]!=precision_before) return 1;
    if(camera && globals(r)[EG_CAMERA_TOP_BYTE]!=camera_before) return 1;
    if(size && globals(r)[TARGETS_SIZE_BYTE]!=size_before) return 1;
    if(ps_row && globals2(r)[ps_row_byte(index)]!=ps_row_before) return 1;
    if(line && *line_byte(r,index)!=line_before) return 1;
    for(unsigned i=0;i<TM_EXTENSION_SIZE;++i) if(before[i]!=r[i]) return 1;
    return 0;
}
