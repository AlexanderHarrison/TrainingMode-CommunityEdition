#ifndef EVENTS_H
#define EVENTS_H

#include "../MexTK/mex.h"
#include "menu.h"
#include "savestate.h"
#include <stdint.h>

#include "../version.h"
#include "settings.h"
#include "trails.h"
#include "osd_style.h"
#include "action_cues.h"
#define EVENT_DATASIZE 512
#define TM_FUNC -(50 * 4)

#define ANALOG_TRIGGER_THRESHOLD 43

// disable all logs in release mode
#if TM_DEBUG
#define TMLOG(...) do { \
    DevelopText_AddString(event_vars->db_console_text, __VA_ARGS__); \
    OSReport(__VA_ARGS__); \
} while (0)
#define TMLOG_ONCE(...) do { \
    static int __logged_once = 0; \
    if (!__logged_once) { \
        __logged_once = 1; \
        TMLOG(__VA_ARGS__); \
    } \
} while (0)
#else
#define TMLOG(...) (void)0
#endif

typedef struct EventMatchData //r8
{
    unsigned int timer : 2;
    unsigned int matchType : 3;
    unsigned int hideGo : 1;
    unsigned int hideReady : 1;
    unsigned int isCreateHUD : 1;       // Display Stocks/Percents/Timer
    unsigned int timerRunOnPause : 1;
    unsigned int isCheckForZRetry : 1;
    unsigned int isShowScore : 1;
    unsigned int isRunStockLogic : 1;
    unsigned int isDisableHit : 1;
    unsigned int useKOCounter : 1;
    unsigned int timerSeconds : 32;   // 0xFFFFFFFF
} EventMatchData;
enum CSSID {
    CSSID_DOCTOR_MARIO   = 1 << 0,
    CSSID_MARIO          = 1 << 1,
    CSSID_LUIGI          = 1 << 2,
    CSSID_BOWSER         = 1 << 3,
    CSSID_PEACH          = 1 << 4,
    CSSID_YOSHI          = 1 << 5,
    CSSID_DONKEY_KONG    = 1 << 6,
    CSSID_CAPTAIN_FALCON = 1 << 7,
    CSSID_GANONDORF      = 1 << 8,
    CSSID_FALCO          = 1 << 9,
    CSSID_FOX            = 1 << 10,
    CSSID_NESS           = 1 << 11,
    CSSID_ICE_CLIMBERS   = 1 << 12,
    CSSID_KIRBY          = 1 << 13,
    CSSID_SAMUS          = 1 << 14,
    CSSID_ZELDA          = 1 << 15,
    CSSID_LINK           = 1 << 16,
    CSSID_YOUNG_LINK     = 1 << 17,
    CSSID_PICHU          = 1 << 18,
    CSSID_PIKACHU        = 1 << 19,
    CSSID_JIGGLYPUFF     = 1 << 20,
    CSSID_MEWTWO         = 1 << 21,
    CSSID_GAME_AND_WATCH = 1 << 22,
    CSSID_MARTH          = 1 << 23,
    CSSID_ROY            = 1 << 24
};
// This order must match the EventJumpTable in Globals.s
enum JumpTableIndex {
    JUMP_AMSAHTECH,
    JUMP_ATTACKONSHIELD,
    JUMP_COMBO,
    JUMP_ESCAPESHIEK,
    JUMP_GRABMASH,
    JUMP_LEDGESTALL,
    JUMP_LEDGETECH,
    JUMP_LEDGETECHCOUNTER,
    JUMP_MULTISHINE,
    JUMP_REACTION,
    JUMP_REVERSAL,
    JUMP_SDITRAINING,
    JUMP_SHIELDDROP,
    JUMP_SLIDEOFF,
    JUMP_WAVESHINESDI
};
typedef struct AllowedCharacters
{
    // whitelist bitfields of CSSID_* characters
    int hmn;
    int cpu;
} AllowedCharacters;
typedef struct EventDesc
{
    char *eventName;
    char *eventDescription;
    char *eventFile;
    int jumpTableIndex;
    char *eventCSSFile;
    u8 disable_hazards : 1; // removes stage hazards
    u8 force_sopo : 1;
    u8 tyro_edited : 1; // event-specific Tyro changes; ESS reads byte 0x14, mask 0x20
    u8 tyro_muted : 1; // muted cyan legacy events; ESS reads byte 0x14, mask 0x10
    /* The event draws Hop Peak Lines or the Up-B Overlay itself (mask 0x08
     * and 0x04), so the global (You) ones leave it alone and the event draws
     * them while its row or the global one is On (player_overlays_game.c). */
    u8 own_hop_lines : 1;
    u8 own_upb_overlay : 1;
    u8 CSSType;
    AllowedCharacters allowed_characters;
    s8 playerKind;                    // -1 = use selected fighter
    s8 cpuKind;                       // -1 = no CPU
    s16 stage;                        // -1 = use selected stage
    u8 scoreType;
    u8 callbackPriority;
    EventMatchData *matchData;
    /* Training CSS with a CPU list (allowed_characters.cpu): the CPU it starts
     * on when the saved one isn't on the list (CKIND_*). 0 takes the list's
     * lowest ID, as before. */
    s8 cpuDefault;
} EventDesc;
typedef struct EventPage
{
    char *name;
    int eventNum;
    EventDesc **events;
} EventPage;

typedef struct evFunction
{
    void (*Event_Init)(GOBJ *event);
    void (*Event_Update)(void);
    void (*Event_Think)(GOBJ *event);
    EventMenu **menu_start;
} evFunction;

typedef Vec2 Tri[3];

typedef struct Rect
{
    float x, y, w, h;
} Rect;

static inline void RectShrink(Rect *dst, float size)
{
    dst->x += size;
    dst->y += size;
    dst->w -= size * 2.f;
    dst->h -= size * 2.f;
}

static inline void RectCentreW(Rect *dst, float new_w)
{
    float dx = dst->w - new_w;
    dst->x += dx * 0.5;
    dst->w -= dx;
}

static inline void RectCentreH(Rect *dst, float new_h)
{
    float dy = dst->h - new_h;
    dst->y += dy * 0.5;
    dst->h -= dy;
}

static inline void RectSplitL(Rect *dst, Rect *src, float size, float padding)
{
    *dst = (Rect) { src->x, src->y, size, src->h };
    src->x += size + padding;
    src->w -= size + padding;
}

static inline void RectSplitR(Rect *dst, Rect *src, float size, float padding)
{
    *dst = (Rect) { src->x + src->w - size, src->y, size, src->h };
    src->w -= size + padding;
}

static inline void RectSplitU(Rect *dst, Rect *src, float size, float padding)
{
    *dst = (Rect) { src->x, src->y, src->w, size };
    src->y += size + padding;
    src->h -= size + padding;
}

static inline void RectSplitD(Rect *dst, Rect *src, float size, float padding)
{
    *dst = (Rect) { src->x, src->y + src->h - size, src->w, size };
    src->h -= size + padding;
}

// GFX_Start and GFX_AddVtx is an incomplete reimplementation of the PRIM_LITE functions.
// I don't know why, but it very occasionally crashes on console.
// This reimplementation aims to not crash on console.

typedef struct GFX_Params {
    u8 shape; // GX_TRIANGLES, GX_LINES, etc.
    u8 size; // width of lines and points
    u8 no_depth; // draw over everything, even what's in front of it

    // more fields may be added in the future
} GFX_Params;

void GFX_Start(u16 vtx_count, GFX_Params params);

// This is an inline function to avoid calling a function pointer for every single vtx.
// It just writes to the gx_pipe anyways.
//
// EXPECTS PREMULTIPLIED COLORS
static inline void GFX_AddVtx(f32 x, f32 y, f32 z, GXColor color) {
    gx_pipe->d.F32 = x;
    gx_pipe->d.F32 = y;
    gx_pipe->d.F32 = z;
    gx_pipe->d.U8 = color.r;
    gx_pipe->d.U8 = color.g;
    gx_pipe->d.U8 = color.b;
    gx_pipe->d.U8 = color.a;
}

void HUD_DrawRects(Rect *rects, GXColor *colors, int count);
void HUD_DrawTris(Tri *tris, GXColor *colors, int count);
void HUD_DrawText(const char *text, Rect *pos, float size);
void HUD_DrawTextEx(
    const char *text, Rect *pos, float size,
    GXColor text_color, GXColor border_color,
    float border_offset, int align
);
Rect HUD_DrawActionLogBar(u8 *action_log, GXColor *color_lookup, int log_count);
void HUD_DrawActionLogKey(char **action_names, GXColor *action_colors, int action_count);
void HUD_DrawInfoPanel(const char **label, const char **info, int count);
void HUD_DrawInfoPanelWithStick(const char **label, const char **info, int count,
    int stick_row, const Vec2 *direction);

typedef struct RNGControl
{
    u8 peach_item;      // 0x0
    u8 peach_fsmash;    // 0x1
    u8 luigi_misfire;   // 0x2
    u8 gnw_hammer;      // 0x3
    u8 nana_throw;      // 0x4
} RNGControl;

typedef struct HUDCamData {
    bool hide;
    int canvas;
    u32 text_cache_used;
    Text *text_cache[32];
} HUDCamData;

#define EventVarsFlag_ForceGameLoop (1u << 0) // forces the update loop to continuously run

typedef struct EventVars
{
    EventDesc *event_desc;                                                                   // event information
    evMenu *menu_assets;                                                                     // menu assets
    GOBJ *event_gobj;                                                                        // event gobj
    GOBJ *menu_gobj;                                                                         // event menu gobj
    RNGControl *rng;                                                                         // rng struct pointer
    int game_timer;                                                                          // amount of game frames passed
    u32 flags;                                                                               // misc flags
    int (*Savestate_Save_v1)(Savestate_v1 *savestate, int flags);                                  // function pointer to save state
    int (*Savestate_Load_v1)(Savestate_v1 *savestate, int flags);                                  // function pointer to load state
    GOBJ *(*Message_Display)(int msg_kind, int queue_num, int msg_color, char *format, ...); // function pointer to display message
    int (*Tip_Display)(int lifetime, char *fmt, ...);
    void (*Tip_Destroy)(void);      // function pointer to destroy tip
    Savestate_v1 *savestate;       // points to the events main savestate

    // To allow minor savestates during mirrored playback, 
    // we need to record if the minor savestate was saved duting mirroring.
    // Otherwise, the savestate will be loaded as mirrored AGAIN.
    int savestate_saved_while_mirrored;
    int loaded_mirrored;

    evFunction evFunction;      // event specific functions
    HSD_Archive *event_archive; // event archive header
    DevText *db_console_text;
    Text *watermark;
    GOBJ *hudcam_gobj;
    void (*GFX_Start)(u16 vtx_count, GFX_Params params);
    void (*HUD_DrawRects)(Rect *rects, GXColor *colors, int count);
    void (*HUD_DrawTris)(Tri *tris, GXColor *colors, int count);
    void (*HUD_DrawText)(const char *text, Rect *pos, float size);
    void (*HUD_DrawTextEx)(
        const char *text, Rect *pos, float size,
        GXColor text_color, GXColor border_color,
        float border_offset, int align
    );
    Rect (*HUD_DrawActionLogBar)(u8 *action_log, GXColor *color_lookup, int log_count);
    void (*HUD_DrawActionLogKey)(char **action_names, GXColor *action_colors, int action_count);
    void (*HUD_DrawInfoPanel)(const char **label, const char **info, int count);
    const TMSettingsAPI *settings;
    const TMTrailAPI *trails;
    void (*clear_action_cues)(void);
    void (*set_local_overlay)(GOBJ *, const GXColor *);
    unsigned (*get_restore_serial)(void);
    int (*is_protected)(GOBJ *);
    void (*set_tangibility_overlay)(const s16 *);
    void (*set_cpu_invincibility_overlay)(const s16 *);
    void (*set_osd_suppression)(const s16 *);
    void (*set_powershield_observer)(void (*)(FighterData *, int, int, int, int),
        void (*)(FighterData *, int, int), void (*)(void));
    void (*set_timing_overlay)(GOBJ *, const GXColor *);
    void (*HUD_DrawInfoPanelWithStick)(const char **label, const char **info, int count,
        int stick_row, const Vec2 *direction);
    void *(*shield_training)(int command, void *native_data);
    /* Appended after shield_training (ASM uses its 0xAC offset). Restart this
     * stage-select event on another stage (GRKINDEXT_*), skipping the CSS/SSS. */
    void (*restart_on_stage)(int stage);
    /* RAM that survives that restart (event .dat statics do not). A store is
     * only taken by the restarted event; any other event start discards it. */
    void *(*carry_store)(u32 tag, u32 size);
    const void *(*carry_take)(u32 tag, u32 size);
    /* Restart with other fighters (external CKIND_* and costume; a kind of -1
     * keeps that one), skipping the CSS/SSS. Only for fighters the event takes
     * from the CSS; returns 0 when refused. Carry works as for a stage change. */
    int (*restart_on_fighters)(int hmn_kind, int hmn_costume, int cpu_kind, int cpu_costume);
    /* What Actionable Yellow>Green reads (ActionCues_Remaining): updates until
     * the fighter can act, 0 if it can now, 1 or 2 in the yellow window, 3 if
     * further, and -1 for a state it doesn't cue. Events pass it to TMCue_Update
     * (action_cues.c, compiled into the event) for the same yellow and green. */
    int (*cue_remaining)(GOBJ *fighter);
} EventVars;
#define TM_EVENT_CARRY_SIZE 2048
#define event_vars_ptr_loc ((EventVars**)0x803d7054)
#define event_vars (*event_vars_ptr_loc)

static inline u32 TM_GetSetting(unsigned field, unsigned index) {
    return event_vars->settings->get(field, index);
}
static inline void TM_SetSetting(unsigned field, unsigned index, u32 value) {
    event_vars->settings->set(field, index, value);
}

// Function prototypes
EventDesc *GetEventDesc(int page, int event);
void EventInit(int page, int eventID, MatchInit *matchData);
void EventLoad(void);
int Text_AddSubtextManual(Text *text, char *string, int posx, int posy, int scalex, int scaley);
GOBJ *GOBJToID(GOBJ *gobj);
FighterData *FtDataToID(FighterData *fighter_data);
JOBJ *BoneToID(FighterData *fighter_data, JOBJ *bone);
GOBJ *IDToGOBJ(GOBJ *id_as_ptr);
FighterData *IDToFtData(FighterData *id_as_ptr);
JOBJ *IDToBone(FighterData *fighter_data, JOBJ *id_as_ptr);
void UpdateDevCamera(void);
void EventUpdate(void);
void Event_IncTimer(GOBJ *gobj);
void Events_StoreEventScore(int event_id, int score);
int Events_GetSavedScore(int event_id);
void Event_Retry(void);
void Events_SetEventAsPlayed(int event_id);
void Test_Think(GOBJ *gobj);
void Hazards_Disable(int keep_randall);
void TM_CreateWatermark(void);

/* Randall, Yoshi's Story's cloud: map GObj 2. Joint 1 of it (as
 * Stage_GetMapGObjJObj counts) is the cloud, which rides a 1200 frame path
 * animation (see docs/RANDALL-TIMER-MINIMAP.md). In a match, its animation frame is
 * RANDALL_TIMER_OFFSET ahead of the match timer: measured in a VS match at
 * 7:50.31 (582 timer frames, Randall at frame 707), and within a frame or two
 * of Slippi's 123 frames from a match's first frame to its timer starting.
 * 28800 frames, 8 minutes, are exactly 24 laps. */
#define RANDALL_MAP_GOBJ 2
#define RANDALL_CLOUD_JOINT 1
#define RANDALL_LOOP_FRAMES 1200
#define RANDALL_TIMER_OFFSET 125
/* The frames the match timer shows as run: its time counting up, or its start
 * less what's left counting down. Counting down, the game still counts
 * time_ms up within each second, from 59 at the start; 0 shows .99. */
static inline int Match_TimerFrames(void)
{
    Match *match = stc_match;
    int shown = match->time_seconds * 60 + match->time_ms;
    if (match->match.timer != MATCH_TIMER_COUNTDOWN) return shown;
    int start_ms = match->match.timer_subseconds ? match->match.timer_subseconds - 1 : 59;
    int start_left = match->match.timer_seconds * 60 + 59 - start_ms;
    return start_left - (match->time_seconds * 60 + 59 - match->time_ms);
}

// GX Link args
#define GXLINK_MENUMODEL 12
#define GXPRI_MENUMODEL 80
#define GXLINK_MENUTEXT 12
#define GXPRI_MENUTEXT GXPRI_MENUMODEL + 1

#define GXLINK_HUD 18
#define GXPRI_HUD 78

// Message
void Message_Init(void);
GOBJ *Message_Display(int msg_kind, int queue_num, int msg_color, char *format, ...);
void Message_Manager(GOBJ *mngr_gobj);
void Message_EndCombo(int queue_num);
void Message_Retire(int queue_num, int settings_id);
void Message_Destroy(GOBJ **msg_queue, int msg_num);
void Message_Add(GOBJ *msg_gobj, int queue_num);
void Message_CObjThink(GOBJ *gobj);

void HUD_CObjThink(GOBJ *gobj);

#define MSGQUEUE_NUM 7
#define MSGQUEUE_SIZE 8
#define MSGQUEUE_GENERAL 6
enum MsgState
{
    MSGSTATE_WAIT,
    MSGSTATE_SHIFT,
    MSGSTATE_DELETE,
};
enum MsgArea
{
    MSGKIND_P1,
    MSGKIND_P2,
    MSGKIND_P3,
    MSGKIND_P4,
    MSGKIND_P5,
    MSGKIND_P6,
    MSGKIND_GENERAL,
};
#define MSG_CHARMAX 32 // characters per producer line
typedef struct MsgData
{
    Text *text;      // text pointer
    int kind;        // the type of message this is
    int state;       // unused atm
    int prev_index;  // used to animate the messages position during shifts
    int orig_index;  // used to tell if the message moved throughout the course of the frame
    int anim_timer;  // used to track animation frame
    int lifetime;    // amount of frames after spawning to kill this message
    int alive_timer; // amount of frames this message has been alive for
    int settings_id; // independent of kind/queue replacement identity; -1 = event-owned text
    int timing_frame; // displayed, one-based measurement; -1 = no timing rule
    int timing_subtext;
    unsigned timing_best;
    unsigned timing_hitlag; // snapshot at creation; never read later match context while drawing
    int timing_prefix; // separate neutral-colored prefix; -1 when absent
    int queue_num; // player ownership for live CPU suppression; 6 = general feedback
    int timing_turn; // first shine turnaround's actionable opportunity; 0 = absent
    int timing_second_turn; // terminal turnaround outcome; final marker is always red
    int timing_encoded; // color commands inside one timing row; no separate centered runs
    int line_count; // original producer rows; native subtext indices never change for a layout
    int layout_owned; // 1: newly emitted bank result; 2: finalized Recent import; 0: recent queue
    int layout_key;
    unsigned native_frame; // creation update, used to coalesce duplicate history notifications
    Text *layout_footer; // separate text; never inserts rows ahead of native caller edits
    int layout_footer_state;
    int layout_captured;
    int timing_failed;
    char layout_title[MSG_CHARMAX + 1];
    Text *layout_timing; // One fitted large glyph stream for prefix + result in Practice Panel.
    Vec2 stick_direction; // Snapshot of the attempt, in controller coordinates (+Y = up).
    int stick_angle; // Angle row has an octagonal stick diagram; currently Wavedash row 1.
    int timing_jump_frame; // Fastfall: jump frame the result took effect on; 0 = absent
    int timing_blank; // Act Oo attempt with no result in TM_NO_ACTION_FRAMES; the result reads "--"
} MsgData;
void OSD_DrawStickDiagram(Text *text, float x, float y, Vec2 direction);
void Message_FreeObject(GOBJ *object);
void Message_LayoutInit(int canvas, COBJ *camera);
int Message_LayoutAdd(GOBJ *object, int queue);
int Message_LayoutImport(GOBJ *object, int queue);
void Message_LayoutUpdate(void);
void Message_LayoutClear(void);
int Message_LayoutVisible(MsgData *msg);
void Message_LayoutGeometry(GOBJ *object);
void Message_LayoutRecent(void);
void Message_LayoutEndCombo(int queue);
unsigned Message_LayoutPageCount(void);
void OSD_ApplyMessageStyle(MsgData *msg);
void OSD_MessageGX(GOBJ *gobj, int pass);
void OSD_SetEventSuppression(const s16 *enabled);
int OSD_IsSuppressed(void);
void OSD_EditorInit(void *data);
int OSD_EditorInput(void *data, unsigned buttons, unsigned row);
void ActionCues_LCancel(GOBJ *gobj);
int ActionCues_Remaining(GOBJ *gobj);
int ActionCues_CommonState(int kind, int state);
void ActionCues_SetLocalOverlay(GOBJ *gobj, const GXColor *color);
void ActionCues_SetTimingOverlay(GOBJ *gobj, const GXColor *color);
int ActionCues_IsProtected(GOBJ *gobj);
int ActionCues_ProtectionLeft(GOBJ *gobj); /* Invincibility Stoplight's count; see action_cues.h. */
void ActionCues_SetTangibilityOverlay(const s16 *enabled);
/* Global Blast Zone Overlay (every stage), Randall Overlay and Randall Timer
 * Minimap (Yoshi's Story); driven by TM_FLAG_BLAST_ZONES, TM_FLAG_RANDALL and
 * TM_FLAG_RANDALL_TIMER. */
void StageOverlay_MatchStart(void);
void StageOverlay_SceneChange(void);
/* Global Hop Peak Lines (You) and Up-B Overlay (You), TM_FLAG_HOP_LINES_YOU
 * and TM_FLAG_UPB_OVERLAY_YOU (player_overlays_game.c): a GX callback made at
 * each match start, behind the fighters. */
void PlayerOverlays_MatchStart(void);
void PlayerOverlays_SceneChange(void);
void ActionCues_SetCPUInvincibilityOverlay(const s16 *palette);
void UnderFire_InitMenu(void);
void UnderFire_UpdateScore(int perfect_refresh);
int UnderFire_Control(GOBJ *fighter, int reset, int effect_id);
void UnderFire_Regrab(GOBJ *fighter);
void UnderFire_SetCamera(CmSubject *camera);
void UnderFire_Timing(FighterData *fighter, int phase, int value);
void OSDContext_Clear(void);
void OSDContext_Tick(FighterData *fighter);
void OSDContext_LCancel(GOBJ *fighter);
unsigned OSDContext_MessageHitlag(int queue, unsigned category);
void OSDContext_Result(int queue, int settings_id);
void OSD_ActOutWait(GOBJ *fighter);
void OSD_FormatTiming(MsgData *message, int inline_layout, int y);
void OSD_TimingText(MsgData *message, char *line, int part); /* 0: full, 1: prefix, 2: result */
uint32_t OSD_ResultColor(const MsgData *message);
void OSD_ShineBeforeIASA(GOBJ *fighter);
void OSD_ShineAfterIASA(GOBJ *fighter);
void Events_NotifyRestore(void);
typedef struct MsgMngrData
{
    COBJ *cobj;
    int state;
    int canvas;
    GOBJ *msg_queue[MSGQUEUE_NUM][MSGQUEUE_SIZE]; // array 7 is for miscellaneous messages, not related to a player
} MsgMngrData;

enum MsgColors
{
    MSGCOLOR_WHITE,
    MSGCOLOR_GREEN,
    MSGCOLOR_RED,
    MSGCOLOR_YELLOW
};

#define MSGTIMER_SHIFT 6
#define MSGTIMER_DELETE 6
#define MSG_LIFETIME (2 * 60)
#define MSG_LINEMAX 3  // lines per message
#define MSG_HUDYOFFSET 8
#define MSGJOINT_SCALE 3
#define MSGJOINT_X 0
#define MSGJOINT_Y 0
#define MSGJOINT_Z 0
#define MSGTEXT_BASESCALE 1.4
#define MSGTEXT_BASEWIDTH (330 / MSGTEXT_BASESCALE)
#define MSGTEXT_BASEX 0
#define MSGTEXT_BASEY -1
#define MSGTEXT_YOFFSET 30

// GX stuff
#define MSG_GXLINK 13
#define MSG_GXPRI 80
#define MSGTEXT_GXPRI MSG_GXPRI + 1
#define MSG_COBJLGXLINKS (1 << MSG_GXLINK)
#define MSG_COBJLGXPRI 8
#define MSG_CLIPBOTTOM 400 // OSD camera scissor at y -16.18: keeps Recent stacks off the percent HUD
#define MSG_CLIPSCREEN 480 // No clip, while Fixed Grid shows its bottom row (see Message_LayoutUpdate)

typedef struct TipMgr
{
    GOBJ *gobj;   // tip gobj
    Text *text;   // tip text object
    int state;    // state this tip is in. 0 = in, 1 = wait, 2 = out
    int lifetime; // tips time spent onscreen
} TipMgr;

int Tip_Display(int lifetime, char *fmt, ...);
void Tip_Destroy(void); // 0 = immediately destroy, 1 = force exit
void Tip_Think(GOBJ *gobj);
void Tip_Init(void);

#define TIP_TXTJOINT 2

#endif
