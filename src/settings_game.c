#include "events.h"
#include "settings.h"
#include "settings_extension.h"
#include <stddef.h>

typedef char settings_mask_offset[(offsetof(Memcard, TM_OSDEnabled) == TM_SETTINGS_OFFSET) ? 1 : -1];
typedef char settings_extra_offset[(offsetof(Memcard, TM_SettingsExtraFlags) == 0x1F4C) ? 1 : -1];
typedef char settings_tail_offset[(offsetof(Memcard, TM_SettingsReserved) == 0x1F4D) ? 1 : -1];
typedef char settings_boundary[(offsetof(Memcard, unk2004) == TM_SETTINGS_OFFSET + TM_SETTINGS_SIZE) ? 1 : -1];
typedef char card_dirty_word[(sizeof(((MemcardState *)0)->memcard_changed) == 4 && offsetof(MemcardState, memcard_changed) == 0xC) ? 1 : -1];
typedef char card_enable_word[(sizeof(((MemcardState *)0)->enable) == 4 && offsetof(MemcardState, enable) == 0x18 && offsetof(MemcardState, x5C) == 0x5C) ? 1 : -1];

static u8 last_record[TM_SETTINGS_SIZE];
static u8 fallback[TM_SETTINGS_SIZE];
static int seen;
static int last_owns;
static int status;
static unsigned osd_page, editor_page;
/* ASM/Globals.s mirrors this as SettingsField_EditorPage. */
typedef char TMSettings_EditorPageField[TM_SETTING_EDITOR_PAGE == 35 ? 1 : -1];
/* And TM_SETTING_EVENT_HOME as SettingsField_EventHome. */
typedef char TMSettings_EventHomeField[TM_SETTING_EVENT_HOME == 55 ? 1 : -1];
/* And the event name colors as SettingsField_EventColor and SettingsField_EventNameColor. */
typedef char TMSettings_EventColorFields[(TM_SETTING_EVENT_COLOR == 57 && TM_SETTING_EVENT_NAME_COLOR == 59) ? 1 : -1];
static int pending_save; /* Survives native archive unload clearing its own xC. */
static int queued_to_native;
/* The private record, after its own global words and event name colors: the
 * codec reaches those through the record's address (TM_GLOBALS2_OFFSET,
 * TM_GLOBALS_OFFSET, TM_EVENT_COLOR_OFFSET). */
#define EXTENSION_BELOW (TM_GLOBALS2_SIZE + TM_GLOBALS_SIZE + TM_EVENT_COLOR_SIZE)
static u8 extension_fallback_area[EXTENSION_BELOW + TM_EXTENSION_SIZE];
#define extension_fallback (extension_fallback_area + EXTENSION_BELOW)
static int extension_private_mode;
static int card_ready(void) {
    return stc_memcard_state->enable && stc_memcard_state->x5C &&
        stc_memcard_work->work_area && stc_memcard_work->buffer && stc_memcard_state->x8 == 0;
}
static void mark_changed(void) {
    pending_save = 1;
    queued_to_native = 0;
    if (card_ready()) { stc_memcard_state->memcard_changed = true; queued_to_native = 1; }
}

/* Keep pointers as runtime arguments. Inlining this against low-memory identity
 * can make GCC emit a symbol-minus-0x80000000 relocation; the MEX loader does
 * not preserve that addend and the resulting indexed read wraps into low RAM. */
__attribute__((noinline)) static int same_bytes(const u8 *a, const u8 *b, unsigned count) {
    for (unsigned i = 0; i < count; ++i)
        if (a[i] != b[i]) return 0;
    return 1;
}

static u8 *settings_view(void) {
    u8 *record = (u8 *)stc_memcard + TM_SETTINGS_OFFSET;
    int owns = same_bytes((const u8 *)0x80000000, (const u8 *)TM_GAME_ID, 6);
    if (!seen || owns != last_owns || !same_bytes(record, last_record, TM_SETTINGS_SIZE)) {
        status = TMSettings_Prepare(record, owns);
        if (status == TM_SETTINGS_UNSUPPORTED || status == TM_SETTINGS_FOREIGN)
            TMSettings_Init(fallback);
        else if (status == TM_SETTINGS_MIGRATED || status == TM_SETTINGS_REPAIRED) {
            mark_changed();
        }
        memcpy(last_record, record, TM_SETTINGS_SIZE);
        seen = 1;
        last_owns = owns;
    }
    return status == TM_SETTINGS_UNSUPPORTED || status == TM_SETTINGS_FOREIGN ? fallback : record;
}

static const u8 extension_osds[] = { TM_GLOBAL_ASMASH_RELEASE_ID, TM_GLOBAL_ACT_OO_ATTACK_ID };
#define EXTENSION_OSD_BITS ((1u<<TM_GLOBAL_ASMASH_RELEASE_ID)|(1u<<TM_GLOBAL_ACT_OO_ATTACK_ID))
/* New colors keep the nearest original color in the 3-bit palette, so the OSD
 * stays enabled and an older build still draws a close color. */
static const u8 legacy_color[TM_COLOR_COUNT-TM_COLOR_LEGACY_COUNT] = {
    TM_COLOR_YELLOW, TM_COLOR_MAGENTA, TM_COLOR_MAGENTA, TM_COLOR_CYAN,
    TM_COLOR_GREEN, TM_COLOR_WHITE, TM_COLOR_BLUE, TM_COLOR_MAGENTA,
};
/* The extension's last validated bytes and what validating them found, as
 * settings_view keeps for the core record. TMExtension_Prepare checks every
 * row of every event (about 10,000 instructions), and the extension is read
 * every frame (the Blast Zone and Randall overlays, enabled OSDs' colors), so
 * it runs again only when the bytes change: a write, a card load or anything
 * else that touches them. A read that finds them unchanged is about 1,400. */
static u32 last_extension[TM_EXTENSION_SIZE / 4];
static int extension_seen, last_extension_status;
typedef char TMSettings_ExtensionWords[(TM_EXTENSION_SIZE % 4 == 0 && TM_EXTENSION_OFFSET % 4 == 0) ? 1 : -1];
/* Word compare, non-inlined for the same relocation reason as same_bytes. */
__attribute__((noinline)) static int same_words(const u32 *a, const u32 *b, unsigned count) {
    for (unsigned i = 0; i < count; ++i)
        if (a[i] != b[i]) return 0;
    return 1;
}
static int extension_prepare(u8 *extension) {
    if (extension_seen && same_words((const u32 *)extension, last_extension, countof(last_extension)))
        return last_extension_status;
    int status=TMExtension_Prepare(extension);
    memcpy(last_extension, extension, TM_EXTENSION_SIZE);
    extension_seen=1;
    /* A migration or repair is reported once; the bytes it left are ready. */
    last_extension_status=status==TM_EXTENSION_MIGRATED || status==TM_EXTENSION_REPAIRED ? TM_EXTENSION_READY : status;
    return status;
}
static u8 *extension_view(void) {
    u8 *core=settings_view();
    u8 *extension=(u8 *)stc_memcard+TM_EXTENSION_OFFSET;
    int mode=core==fallback?1:0;
    int ext_status=mode?TM_EXTENSION_UNSUPPORTED:extension_prepare(extension);
    if(!mode && ext_status==TM_EXTENSION_UNSUPPORTED) mode=2;
    if(mode) {
        if(extension_private_mode!=mode) TMExtension_Init(extension_fallback);
        extension_private_mode=mode;
        return extension_fallback;
    }
    extension_private_mode=0;
    if(ext_status==TM_EXTENSION_REPAIRED || ext_status==TM_EXTENSION_MIGRATED) mark_changed();
    return extension;
}
static void extension_set(unsigned field,unsigned index,u32 value) {
    u8 *view=extension_view();
    if(TMExtension_Write(view,field,index,value) && view!=extension_fallback) mark_changed();
}
static void core_set(unsigned field, unsigned index, uint32_t value) {
    u8 *view = settings_view();
    if (TMSettings_Write(view, field, index, value) && view != fallback) {
        mark_changed();
        memcpy(last_record, view, TM_SETTINGS_SIZE);
    }
}
static int all_events_shown(void) {
    return TMExtension_Read(extension_view(), TM_SETTING_EVENT_LIST, TM_EVENT_LIST_SHOWN);
}
static u8 door_zelda[4]; /* See TM_SETTING_DOOR_ZELDA, and Settings_DoorCharacter. */
uint32_t Settings_Get(unsigned field, unsigned index) {
    if (field == TM_SETTING_DOOR_ZELDA) return index < 4 ? door_zelda[index] : 0;
    if (field == TM_SETTING_OSD_PAGE) return osd_page;
    if (field == TM_SETTING_EDITOR_PAGE) return editor_page;
    if (field == TM_SETTING_EVENT_HOME) return Events_HomeEvent(Settings_Get(TM_SETTING_EVENT_PAGE, 0), index);
    if (field == TM_SETTING_EVENT_NAME_COLOR) return Events_NameColor(Settings_Get(TM_SETTING_EVENT_PAGE, 0), index);
    /* An event's name color is saved by its color slot, so it's the same on
     * its own page and on All Events. */
    if (field == TM_SETTING_EVENT_COLOR) {
        int slot = Events_ColorSlot(Settings_Get(TM_SETTING_EVENT_PAGE, 0), index);
        return slot < 0 ? TM_EVENT_COLOR_DEFAULT : Settings_Get(TM_SETTING_EVENT_COLOR_SLOT, slot);
    }
    /* All Events is page 4 to everything but the save: see TM_EVENT_PAGE_ALL. */
    if ((field == TM_SETTING_EVENT_PAGE || field == TM_SETTING_EVENT_SELECTION) && all_events_shown())
        return field == TM_SETTING_EVENT_PAGE ? TM_EVENT_PAGE_ALL :
            TMExtension_Read(extension_view(), TM_SETTING_EVENT_LIST, TM_EVENT_LIST_SELECTION);
    if(field==TM_SETTING_EDITOR_ROW) { index=TMSettings_EditorIDFor(editor_page,index); field=TM_SETTING_NATIVE_ROW; }
    if(field==TM_SETTING_NATIVE_ROW && TM_EXTENSION_FLAG(TMSettings_NativeFlag(index))) { index=TMSettings_NativeFlag(index); field=TM_SETTING_FLAG; }
    if(field==TM_SETTING_OSD_COLOR) {
        int slot=TMSettings_OSDCategorySlot(index);
        u32 base=TM_EXTENSION_OSD(index)?TMExtension_Read(extension_view(),field,index):
            TMSettings_Read(settings_view(),field,index);
        if(slot<0 || !base) return base; /* Off wins over a retained new color. */
        u32 extra=TMExtension_Read(extension_view(),TM_SETTING_OSD_COLOR_EXTRA,slot);
        return extra?TM_COLOR_LEGACY_COUNT-1+extra:base;
    }
    if(field==TM_SETTING_TECHCHASE || field==TM_SETTING_LEDGECHASE || field==TM_SETTING_UNDERFIRE || field==TM_SETTING_LOW_LASER || field==TM_SETTING_POWERSHIELD || field==TM_SETTING_REVERSAL || field==TM_SETTING_ATTACK_SHIELD || (field==TM_SETTING_OSD_COLOR && TM_EXTENSION_OSD(index)) || (field==TM_SETTING_FLAG && TM_EXTENSION_FLAG(index)) || field==TM_SETTING_OSD_COLOR_EXTRA || field==TM_SETTING_OSD_GRID_CELL || field==TM_SETTING_COSTUME || field==TM_SETTING_EDGEGUARD || field==TM_SETTING_SWEETSPOT_DJ || field==TM_SETTING_SWEETSPOT || field==TM_SETTING_GRAB_PUNISH || field==TM_SETTING_UPB_SWEETSPOT || field==TM_SETTING_EGGS_COUNTER || field==TM_SETTING_EGGS_SPAWN || field==TM_SETTING_LEDGEGRAB_RESET || field==TM_SETTING_PASSING || field==TM_SETTING_ESCAPE_SAMUS || field==TM_SETTING_ESCAPE_IC || field==TM_SETTING_GRABERCISE || field==TM_SETTING_TARGETS || field==TM_SETTING_LINE_COLOR || field==TM_SETTING_EVENT_LIST || field==TM_SETTING_COOP_PASSING || field==TM_SETTING_EVENT_COLOR_SLOT)
        return TMExtension_Read(extension_view(),field,index);
    if((field==TM_SETTING_OSD_ENABLED || field==TM_SETTING_NATIVE_ROW) && TM_EXTENSION_OSD(index))
        return !!Settings_Get(TM_SETTING_OSD_COLOR,index);
    if(field==TM_SETTING_OSD_MASK) {
        u32 mask=TMSettings_Read(settings_view(),field,index)&~EXTENSION_OSD_BITS;
        for(unsigned i=0;i<countof(extension_osds);++i)
            if(Settings_Get(TM_SETTING_OSD_COLOR,extension_osds[i])) mask|=1u<<extension_osds[i];
        return mask;
    }
    return TMSettings_Read(settings_view(), field, index);
}

void Settings_Set(unsigned field, unsigned index, uint32_t value) {
    if (field == TM_SETTING_DOOR_ZELDA) { if (index < 4) door_zelda[index] = !!value; return; }
    if (field == TM_SETTING_OSD_PAGE) { if (value < 19) osd_page = value; return; }
    if (field == TM_SETTING_EDITOR_PAGE) { if (value < TM_EDITOR_PAGES) editor_page = value; return; }
    if(field==TM_SETTING_EDITOR_ROW) { index=TMSettings_EditorIDFor(editor_page,index); field=TM_SETTING_NATIVE_ROW; }
    if(field==TM_SETTING_NATIVE_ROW && TM_EXTENSION_FLAG(TMSettings_NativeFlag(index))) { index=TMSettings_NativeFlag(index); field=TM_SETTING_FLAG; }
    if(field==TM_SETTING_OSD_COLOR_EXTRA || field==TM_SETTING_EVENT_LIST || field==TM_SETTING_EVENT_HOME || field==TM_SETTING_EVENT_NAME_COLOR) return; /* Written through OSD_COLOR, and EVENT_PAGE and EVENT_SELECTION; HOME and NAME_COLOR are read-only. */
    if (field == TM_SETTING_EVENT_COLOR) {
        int slot = Events_ColorSlot(Settings_Get(TM_SETTING_EVENT_PAGE, 0), index);
        if (slot >= 0) extension_set(TM_SETTING_EVENT_COLOR_SLOT, slot, value);
        return;
    }
    if (field == TM_SETTING_EVENT_SELECTION && all_events_shown()) {
        extension_set(TM_SETTING_EVENT_LIST, TM_EVENT_LIST_SELECTION, value);
        return;
    }
    /* Each list keeps its own cursor. All Events keeps its own, and so does the
     * categorized page it was entered from, which byte 5 keeps under it; any
     * other page starts at the top, as a new page always has. The flag is
     * written only when it changes, so the categorized pages alone never make
     * the extension record. */
    if (field == TM_SETTING_EVENT_PAGE) {
        if (value > TM_EVENT_PAGE_ALL) return;
        if ((value == TM_EVENT_PAGE_ALL) != all_events_shown())
            extension_set(TM_SETTING_EVENT_LIST, TM_EVENT_LIST_SHOWN, value == TM_EVENT_PAGE_ALL);
        if (value == TM_EVENT_PAGE_ALL || value == TMSettings_Read(settings_view(), field, 0)) return;
        core_set(TM_SETTING_EVENT_SELECTION, 0, 0);
        core_set(field, 0, value);
        return;
    }
    if(field==TM_SETTING_OSD_COLOR) {
        int slot=TMSettings_OSDCategorySlot(index);
        if(slot<0 || value>=TM_COLOR_COUNT) return;
        int extended=value>=TM_COLOR_LEGACY_COUNT;
        extension_set(TM_SETTING_OSD_COLOR_EXTRA,slot,extended?value-TM_COLOR_LEGACY_COUNT+1:0);
        if(extended) value=legacy_color[value-TM_COLOR_LEGACY_COUNT];
    }
    if(field==TM_SETTING_TECHCHASE || field==TM_SETTING_LEDGECHASE || field==TM_SETTING_UNDERFIRE || field==TM_SETTING_LOW_LASER || field==TM_SETTING_POWERSHIELD || field==TM_SETTING_REVERSAL || field==TM_SETTING_ATTACK_SHIELD || (field==TM_SETTING_OSD_COLOR && TM_EXTENSION_OSD(index)) || (field==TM_SETTING_FLAG && TM_EXTENSION_FLAG(index)) || field==TM_SETTING_OSD_GRID_CELL || field==TM_SETTING_COSTUME || field==TM_SETTING_EDGEGUARD || field==TM_SETTING_SWEETSPOT_DJ || field==TM_SETTING_SWEETSPOT || field==TM_SETTING_GRAB_PUNISH || field==TM_SETTING_UPB_SWEETSPOT || field==TM_SETTING_EGGS_COUNTER || field==TM_SETTING_EGGS_SPAWN || field==TM_SETTING_LEDGEGRAB_RESET || field==TM_SETTING_PASSING || field==TM_SETTING_ESCAPE_SAMUS || field==TM_SETTING_ESCAPE_IC || field==TM_SETTING_GRABERCISE || field==TM_SETTING_TARGETS || field==TM_SETTING_LINE_COLOR || field==TM_SETTING_COOP_PASSING || field==TM_SETTING_EVENT_COLOR_SLOT) {
        extension_set(field,index,value); return;
    }
    if((field==TM_SETTING_OSD_ENABLED || field==TM_SETTING_NATIVE_ROW) && TM_EXTENSION_OSD(index)) {
        if(value>1) return;
        unsigned old=Settings_Get(TM_SETTING_OSD_COLOR,index);
        extension_set(TM_SETTING_OSD_COLOR,index,value?(old?old:TM_COLOR_WHITE):TM_COLOR_OFF); return;
    }
    if(field==TM_SETTING_OSD_MASK) {
        for(unsigned i=0;i<countof(extension_osds);++i) {
            unsigned id=extension_osds[i], old=Settings_Get(TM_SETTING_OSD_COLOR,id);
            extension_set(TM_SETTING_OSD_COLOR,id,value&(1u<<id)?(old?old:TM_COLOR_WHITE):TM_COLOR_OFF);
        }
        /* Existing core bytes and palette mappings stay compatible. The new
         * enables are synthesized; these formerly unused bits are never repurposed. */
        value=(value&~EXTENSION_OSD_BITS)|(TMSettings_Read(settings_view(),TM_SETTING_OSD_MASK,0)&EXTENSION_OSD_BITS);
    }
    core_set(field, index, value);
}

int Settings_Status(void) {
    settings_view();
    return status;
}
void *Settings_EventScoreSlot(unsigned event) {
    unsigned slot = Events_ScoreIndex(Settings_Get(TM_SETTING_EVENT_PAGE, 0), event);
    /* Under Fire now records perfect-refresh counts. Keep old time records
     * untouched and invisible until the first counter record replaces one.
     * Never claim an opaque future/foreign record for the new score format. */
    if(slot==TM_EVENT_UNDERFIRE_SCORE_SLOT && (extension_view()==extension_fallback ||
        !Settings_Get(TM_SETTING_UNDERFIRE,TM_UNDERFIRE_COUNTER_SCORE))) return 0;
    /* Slot 50, Ledgechase's until T11, is the TYEX record's since version 26,
     * slots 20..27 its event name colors since version 27, slot 19 its global
     * flags since version 28, and slot 18 its second global word since
     * version 29. */
    return slot<TM_GLOBALS2_SLOT ? (u8 *)stc_memcard+TM_EVENT_SCORE_OFFSET+slot*4 : 0;
}
void Settings_ResetEventRecords(void *card) {
    u8 *bytes = card;
    if (!bytes) return;
    if (same_bytes((const u8 *)0x80000000, (const u8 *)TM_GAME_ID, 6)) {
        /* Clear the played flags and score slots 0..17, and the native word
         * after slot 50, but keep slots 18..50: the global words, the event
         * name colors and the TYEX record, whatever its version. Until T11 a
         * record this build couldn't read kept slot 50 and one it could lost
         * it, as Ledgechase's score; since version 26 every record keeps it.
         * A record older than version 27 doesn't own slots 20..27, nor one
         * older than 28 slot 19, nor one older than 29 slot 18, which hold
         * zeros, and claims them by zeroing them when it migrates. Slots
         * 0..17 that no event writes any more are cleared with the scores
         * until a setting claims one. */
        memset(bytes+0x1A68,0,TM_GLOBALS2_OFFSET-0x1A68);
        memset(bytes+TM_EXTENSION_REGION_END,0,0x1B40-TM_EXTENSION_REGION_END);
    } else memset(bytes + 0x1A68, 0, 216);
}

void Settings_CommitPending(void) {
    if (!pending_save) return;
    if (!same_bytes((const u8 *)0x80000000, (const u8 *)TM_GAME_ID, 6)) return;
    if (!card_ready()) return;
    /* Native per-frame autosave owns requests, polling, checksums and errors.
     * Requeue after returning to ESS, even if archive teardown reset dirty. */
    if (queued_to_native && stc_memcard_state->x10 == 1 && !stc_memcard_state->memcard_changed) {
        pending_save = 0; /* Native request has accepted the current data. */
        return;
    }
    stc_memcard_state->memcard_changed = true;
    queued_to_native = 1;
}

/* These native CSS backups are RAM-only (outside the card manifest). Keep
 * costumes during a session when the character matches; otherwise restore the
 * saved costume of the saved character, or use default.
 * The whitelist uses CSS icon IDs, not external fighter IDs. Sheik shares Zelda. */
static const u8 character_css_id[26] = {
    7,6,10,22,13,3,16,2,1,23,21,11,4,19,12,20,14,5,15,15,9,17,0,24,18,8,
};
/* Costumes per external ID; matches the game's table (CSS_GetCostumeNum). */
static const u8 character_costumes[26] = {
    6,5,4,4,6,4,5,4,5,5,4,4,5,4,4,5,5,6,5,5,4,5,5,5,4,5,
};
static int character_allowed(unsigned kind, int mask) {
    return kind < 26 && (mask == -1 || ((u32)mask & (1u << character_css_id[kind])));
}
void Settings_Characters(unsigned save, int hmn_mask, int cpu_mask, int cpu_selectable, int cpu_default) {
    u8 *backup = (u8 *)stc_memcard + 3344;
    for (unsigned player = 0; player < 2; ++player) {
        unsigned offset = player ? 140 : 104, costume = player ? 143 : 107;
        int mask = player ? cpu_mask : hmn_mask;
        if (save) {
            /* Fixed/restricted events are exercises, not a new general choice.
             * Never persist None/Random/nonplayable IDs from a closed door. */
            if (mask == -1 && (!player || cpu_selectable) && backup[offset] < 26) {
                Settings_Set(TM_SETTING_CHARACTER, player, backup[offset]);
                Settings_Set(TM_SETTING_COSTUME, player,
                    backup[costume] < character_costumes[backup[offset]] ? backup[costume] : 0);
            }
            continue;
        }
        unsigned saved = Settings_Get(TM_SETTING_CHARACTER, player), kind = saved;
        if (kind >= 26) kind = backup[offset];
        if (!character_allowed(kind, mask)) {
            kind = 2; /* Fox for an uninitialized unrestricted backup. */
            if (mask != -1) {
                /* The event's own default CPU, if it names one on the list. */
                if (player && cpu_default > 0 && character_allowed(cpu_default, mask)) kind = cpu_default;
                else {
                    for (kind = 0; kind < 26; ++kind)
                        if (character_allowed(kind, mask)) break;
                    if (kind == 26) continue; /* Empty whitelist: leave native behavior. */
                }
            }
        }
        if (kind != backup[offset]) {
            unsigned color = kind == saved ? Settings_Get(TM_SETTING_COSTUME, player) : 0;
            backup[costume] = color < character_costumes[kind] ? color : 0;
        }
        backup[offset] = kind;
    }
}
/* The CSS has one icon for Zelda and Sheik and its own code only knows Zelda, so
 * she stays Zelda in everything it sees. Each door keeps which of them the icon
 * means there, Sheik unless Z chose Zelda, and the choice joins the character at
 * these edges: from the save into the door before the CSS loads, and from the
 * door to what's saved and what the match starts as when it's done. */
int Settings_DoorCharacter(int door, int kind) {
    return kind == CKIND_ZELDA && !door_zelda[door] ? CKIND_SHEIK : kind;
}
void Settings_LoadDoorForms(void) {
    u8 *backup = (u8 *)stc_memcard + 3344;
    for (unsigned door = 0; door < 4; ++door) door_zelda[door] = 0;
    for (unsigned door = 0; door < 2; ++door) {
        u8 *kind = &backup[door ? 140 : 104];
        door_zelda[door] = *kind == CKIND_ZELDA;
        if (*kind == CKIND_SHEIK) *kind = CKIND_ZELDA;
    }
}
void Settings_ApplyDoorForms(void) {
    u8 *backup = (u8 *)stc_memcard + 3344;
    for (unsigned door = 0; door < 2; ++door) {
        u8 *kind = &backup[door ? 140 : 104];
        *kind = Settings_DoorCharacter(door, *kind);
    }
    /* Legacy events start you from here, and it was copied before this ran. */
    stc_memcard->EventBackup.c_kind = Settings_DoorCharacter(0, stc_memcard->EventBackup.c_kind);
}
/* A team character select dresses everyone in their team's costume, so what
 * the native backup just copied from it is nobody's normal choice. Put the
 * saved choices back, for the next event's character select. Settings_SaveTeamSelect
 * has already saved the characters. */
void Settings_RestoreCharacters(void) {
    u8 *backup = (u8 *)stc_memcard + 3344;
    for (unsigned player = 0; player < 2; ++player) {
        unsigned offset = player ? 140 : 104, costume = player ? 143 : 107;
        unsigned kind = Settings_Get(TM_SETTING_CHARACTER, player);
        if (kind >= 26) { backup[costume] = 0; continue; }
        unsigned color = Settings_Get(TM_SETTING_COSTUME, player);
        backup[offset] = kind;
        backup[costume] = color < character_costumes[kind] ? color : 0;
    }
}

/* The team select's memories go to its doors in this order: yours, the CPU's
 * (where Restore Event CPU.asm puts them: your port, then the first other one),
 * then P3's and P4's on the next two. With your controller in port 1 that's
 * simply P1 to P4. */
#define EVENT_CSS ((VSMinorData *)0x80497758) /* Restore Event CPU.asm's CSS Match Info. */
#define TEAM_SELECT_SHARED 2 /* The memories every event shares: yours and the CPU's. */
#define TEAM_SELECT_OPEN 3 /* You and two others, all the event uses. */
#define NO_NAMETAG 120
static void team_select_doors(int doors[4]) {
    int hmn = EVENT_CSS->snglply_port - 1, slot = 1;
    doors[0] = hmn;
    for (int i = 0; i < 4; ++i)
        if (i != hmn) doors[slot++] = i;
}
/* Runs between the native character restore and the CSS's load, which builds
 * each door from its player, the same as coming back from a VS match. So the
 * pucks, portraits and door animations are all the native ones. P4 stays closed
 * but keeps their character, for grabpunish_css.c to open them with. With two
 * humans (Passing Practice Co-op), the second door, the one the CPU teammate's memory
 * goes to, is the other human's, and the third is the enemy CPU. */
void Settings_OpenTeamSelect(int humans) {
    PlayerData *players = EVENT_CSS->vs_data.match_init.playerData;
    int doors[4];
    team_select_doors(doors);
    for (int slot = 0; slot < 4; ++slot) {
        PlayerData *player = &players[doors[slot]];
        unsigned saved;
        if (slot >= TEAM_SELECT_SHARED) {
            saved = Settings_Get(TM_SETTING_GRAB_PUNISH, TM_GP_P3_CHARACTER + slot - TEAM_SELECT_SHARED);
            saved = saved ? saved - 1 : CKIND_FOX;
            player->c_kind = saved;
        } else {
            saved = Settings_Get(TM_SETTING_CHARACTER, slot);
        }
        door_zelda[doors[slot]] = saved == CKIND_ZELDA;
        if (player->c_kind == CKIND_SHEIK) player->c_kind = CKIND_ZELDA;
        if (slot) player->nametag = NO_NAMETAG; /* The native restore gives the CPU a stale one. */
        if (slot < TEAM_SELECT_OPEN) player->p_kind = slot < humans ? PKIND_HMN : PKIND_CPU;
    }
}
/* Start on a team select. A closed door keeps its memory. Your character and the
 * CPU's are the ones every event shares, but their costumes here are the teams',
 * so the saved costume only changes with the character it belongs to. */
void Settings_SaveTeamSelect(void) {
    const PlayerData *players = EVENT_CSS->vs_data.match_init.playerData;
    int doors[4];
    team_select_doors(doors);
    for (int slot = 0; slot < 4; ++slot) {
        const PlayerData *player = &players[doors[slot]];
        if (player->p_kind == PKIND_NONE || player->c_kind >= 26) continue;
        int kind = Settings_DoorCharacter(doors[slot], player->c_kind);
        if (slot >= TEAM_SELECT_SHARED) {
            Settings_Set(TM_SETTING_GRAB_PUNISH, TM_GP_P3_CHARACTER + slot - TEAM_SELECT_SHARED, kind + 1);
        } else if (Settings_Get(TM_SETTING_CHARACTER, slot) != (unsigned)kind) {
            Settings_Set(TM_SETTING_CHARACTER, slot, kind);
            Settings_Set(TM_SETTING_COSTUME, slot, 0);
        }
    }
    Settings_RestoreCharacters();
}
