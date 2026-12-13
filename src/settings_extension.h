#ifndef TM_SETTINGS_EXTENSION_H
#define TM_SETTINGS_EXTENSION_H
#include "settings.h"

/* Event scores keep slots 0..27, though since T11 only the seven events that
 * save a high score own one (Events_ScoreIndex; notes/SCORE-STORAGE-AUDIT.md).
 * Slots 28..50 are the TYEX record: 28..49 since version 1, and slot 50,
 * Ledgechase's until T11 (it never saved a score there), since version 26.
 * Slots 20..27, right below the record, are the event name colors since
 * version 27 (T11), which no event's score ever used either, slot 19,
 * right below those, is a word of global flags since version 28 (T11), and
 * slot 18, below that, a second global word since version 29 (T11). */
#define TM_EVENT_SCORE_OFFSET 0x1A70
#define TM_EVENT_LEGACY_SCORE_SLOTS 28
#define TM_EVENT_UNDERFIRE_SCORE_SLOT 4
#define TM_EVENT_NATIVE_SCORE_SLOTS 51
#define TM_EXTENSION_OFFSET 0x1AE0
#define TM_EXTENSION_REGION_END (TM_EVENT_SCORE_OFFSET + TM_EVENT_NATIVE_SCORE_SLOTS * 4)
#define TM_EXTENSION_SIZE 92
#define TM_EXTENSION_REGION_SIZE (TM_EXTENSION_REGION_END - TM_EXTENSION_OFFSET)
#define TM_EXTENSION_VERSION 29
/* The event name colors (TM_SETTING_EVENT_COLOR_SLOT): one nibble per color
 * slot, low nibble first, in the 32 bytes just before the record. A record of
 * version 27 or later owns them, and every migration to 27 and every new record
 * zeroes them, so they read as Default. The codec reaches them through the
 * record's address, so the 32 bytes before any record it's given must be
 * these: the card's, or the private fallback's (settings_game.c). Reset
 * Records keeps them with the record. */
#define TM_EVENT_COLOR_FIRST_SLOT 20
#define TM_EVENT_COLOR_SIZE (TM_EVENT_COLOR_SLOTS / 2)
#define TM_EVENT_COLOR_OFFSET (TM_EVENT_SCORE_OFFSET + TM_EVENT_COLOR_FIRST_SLOT * 4)
typedef char TMExtension_ColorsBelowRecord[(TM_EVENT_COLOR_OFFSET + TM_EVENT_COLOR_SIZE == TM_EXTENSION_OFFSET &&
    TM_EVENT_COLOR_FIRST_SLOT + TM_EVENT_COLOR_SIZE / 4 == TM_EVENT_LEGACY_SCORE_SLOTS && TM_EVENT_COLOR_COUNT == 16) ? 1 : -1];
/* The global flags word (T11): score slot 19, the 4 bytes just before the
 * event name colors, which no event's score ever used. A record of version 28
 * or later owns it, and every migration to 28 and every new record zeroes it,
 * so each flag reads Off. The codec reaches it through the record's address
 * too, so the 36 bytes before any record it's given must be these and the
 * colors. Reset Records keeps it with the record. */
#define TM_GLOBALS_SLOT 19
#define TM_GLOBALS_SIZE 4
#define TM_GLOBALS_OFFSET (TM_EVENT_SCORE_OFFSET + TM_GLOBALS_SLOT * 4)
typedef char TMExtension_GlobalsBelowColors[(TM_GLOBALS_OFFSET + TM_GLOBALS_SIZE == TM_EVENT_COLOR_OFFSET &&
    TM_GLOBALS_SLOT + 1 == TM_EVENT_COLOR_FIRST_SLOT) ? 1 : -1];
/* The second global word (T11), for settings with no room left in the record
 * or the global flags: score slot 18, the 4 bytes just before the global
 * flags, which no event's score ever used. A record of version 29 or later
 * owns it, and every migration to 29 and every new record zeroes it, so each
 * setting in it reads as its default. The codec reaches it through the
 * record's address too, so the 40 bytes before any record it's given must be
 * these, the global flags and the colors. Reset Records keeps it with the
 * record. */
#define TM_GLOBALS2_SLOT 18
#define TM_GLOBALS2_SIZE 4
#define TM_GLOBALS2_OFFSET (TM_EVENT_SCORE_OFFSET + TM_GLOBALS2_SLOT * 4)
typedef char TMExtension_Globals2BelowGlobals[(TM_GLOBALS2_OFFSET + TM_GLOBALS2_SIZE == TM_GLOBALS_OFFSET &&
    TM_GLOBALS2_SLOT + 1 == TM_GLOBALS_SLOT) ? 1 : -1];
#define TM_EXTENSION_COSTUMES 6 /* Most costumes any character has (Falcon, Kirby, Yoshi). */
#define TM_EXTENSION_LEGACY_SIZE 12
typedef char TMExtension_FitsSpareScores[(TM_EXTENSION_SIZE <= TM_EXTENSION_REGION_SIZE) ? 1 : -1];
enum { TM_EXTENSION_ABSENT, TM_EXTENSION_READY, TM_EXTENSION_REPAIRED, TM_EXTENSION_UNSUPPORTED,
       TM_EXTENSION_MIGRATED };
void TMExtension_Init(uint8_t *record);
int TMExtension_Prepare(uint8_t *record);
uint32_t TMExtension_Read(const uint8_t *record, unsigned field, unsigned index);
int TMExtension_Write(uint8_t *record, unsigned field, unsigned index, uint32_t value);
#endif
