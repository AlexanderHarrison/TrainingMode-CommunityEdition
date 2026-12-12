/* Hop Peak Lines (You) and Up-B Overlay (You) from the production
 * src/player_overlays_game.c: whose overlays it draws, where and when.
 * jump_lines.h and upb_guides.h, which draw them, have their own tests
 * (test_targets.py, test_grabercise.py, test_edgeguard.py), so here they're
 * stand-ins that record each call; laser_lines.h is the real one, for
 * LINES_GX_LINK and LegalStage. tests/test_player_overlays.py drives it. */
#define TM_JUMP_LINES_H
#define TM_UPB_GUIDES_H
#include "../src/laser_lines.h"

typedef struct JumpLines { int kind, measures; } JumpLines;
typedef struct UpBColors { int id; } UpBColors;
static const UpBColors UpB_Colors = {1};

/* Every call to the stand-ins, in order: what, the port (from the fighter or
 * the lines), and three values. */
enum { CALL_MEASURE, CALL_HOPS, CALL_UPB };
#define TEST_CALLS 32
static int test_calls, test_call[TEST_CALLS][5];
static FighterData test_data[6];
static GOBJ test_fighters[6];
static JumpLines *test_lines_base;

static void TestRecord(int what, int ply, int a, int b, int c) {
    if (test_calls >= TEST_CALLS) return;
    int *call = test_call[test_calls++];
    call[0] = what, call[1] = ply, call[2] = a, call[3] = b, call[4] = c;
}
static inline void JumpLines_Reset(JumpLines *lines) { lines->kind = -1; }
static inline bool JumpLines_Cast(const FighterData *ft) { return ft->kind >= 0 && ft->kind <= FTKIND_ROY; }
static inline void JumpLines_Measure(JumpLines *lines, FighterData *ft) {
    if (lines->kind == ft->kind) return;
    lines->kind = ft->kind;
    ++lines->measures;
    TestRecord(CALL_MEASURE, ft - test_data, ft->kind, lines->measures, 0);
}
static inline void JumpLines_DrawHops(const JumpLines *lines, int short_color, int full_color, int dj_color) {
    TestRecord(CALL_HOPS, lines - test_lines_base, short_color, full_color, dj_color);
}
static inline void UpB_DrawOverlay(FighterData *ft, Vec2 ledge, float outward, const UpBColors *colors) {
    TestRecord(CALL_UPB, ft - test_data, ledge.X, outward, colors->id);
}

#include "../src/player_overlays_game.c"

static unsigned test_flags; /* TM_SETTING_FLAG bits that read On. */
static int test_slot_type[6], test_stage, test_major, test_links, test_link, test_creates;
static EventVars test_event_vars;
static EventDesc test_desc;

uint32_t Settings_Get(unsigned field, unsigned index) {
    if (field == TM_SETTING_LINE_COLOR) return 10 + index; /* So each line's color reads apart. */
    return field == TM_SETTING_FLAG && index < 32 && (test_flags >> index & 1);
}
int Fighter_GetSlotType(int ply) { return ply >= 0 && ply < 6 ? test_slot_type[ply] : 3; }
GOBJ *Fighter_GetGObj(int ply) { return ply >= 0 && ply < 6 && test_slot_type[ply] != 3 ? &test_fighters[ply] : 0; }
int Stage_GetExternalID() { return test_stage; }
u8 Scene_GetCurrentMajor() { return test_major; }
/* Each line's ledge, at x = minus or plus 100 more than its ID. */
void Stage_GetLeftOfLineCoordinates(int line, Vec3 *pos) { *pos = (Vec3){-100 - line, 5, 0}; }
void Stage_GetRightOfLineCoordinates(int line, Vec3 *pos) { *pos = (Vec3){100 + line, 5, 0}; }
GOBJ *GObj_Create(int entity_class, int p_link, int p_priority) { ++test_creates; return &test_fighters[0]; }
void GObj_AddGXLink(GOBJ *gobj, void *cb, int gx_link, int gx_pri) {
    test_links += cb == (void *)PlayerOverlays_GX;
    test_link = gx_link;
}

static void TestClear(void *at, unsigned size) {
    for (unsigned i = 0; i < size; ++i) ((volatile unsigned char *)at)[i] = 0;
}
int TestInit(void) {
    TestClear(&test_event_vars, sizeof(test_event_vars));
    TestClear(&test_desc, sizeof(test_desc));
    TestClear(test_data, sizeof(test_data));
    TestClear(test_fighters, sizeof(test_fighters));
    TestClear(test_slot_type, sizeof(test_slot_type));
    event_vars = &test_event_vars;
    test_lines_base = hop_lines;
    for (int ply = 0; ply < 6; ++ply) {
        test_fighters[ply].userdata = &test_data[ply];
        test_slot_type[ply] = 3;
        hop_lines[ply].measures = 0;
    }
    test_flags = test_calls = test_links = test_creates = test_major = 0;
    test_stage = GRKINDEXT_BATTLE;
    PlayerOverlays_SceneChange();
    PlayerOverlays_MatchStart();
    return 0;
}
/* Port ply: its slot type (0 human, 1 CPU, 3 not present) and kind. */
void TestPort(int ply, int slot_type, int kind) {
    test_slot_type[ply] = slot_type;
    test_data[ply].kind = kind;
}
void TestFlags(unsigned flags) { test_flags = flags; }
void TestStage(int stage) { test_stage = stage; }
/* In an event's match (or not), that owns hop lines and up-B overlay or not. */
void TestEvent(int major, int own_hops, int own_upb) {
    test_major = major;
    test_desc.own_hop_lines = own_hops;
    test_desc.own_upb_overlay = own_upb;
    test_event_vars.event_desc = &test_desc;
}
int TestDraw(int pass) {
    test_calls = 0;
    PlayerOverlays_GX(0, pass);
    return test_calls;
}
int TestCall(int i, int key) { return test_call[i][key]; }
void TestSceneChange(void) { PlayerOverlays_SceneChange(); }
void TestMatchStart(void) { PlayerOverlays_MatchStart(); }
int TestInfo(int what) {
    switch (what) {
        case 0: return test_links;
        case 1: return test_link;
        case 2: return test_creates;
        case 3: return LINES_GX_LINK;
        case 4: return LINES_GX_PASS;
        case 5: return TM_FLAG_HOP_LINES_YOU;
        case 6: return TM_FLAG_UPB_OVERLAY_YOU;
        case 7: return MJRKIND_EVENT;
        case 8: return TM_LINE_SHORT_HOP;
        case 9: return TM_LINE_FULL_HOP;
        case 10: return TM_LINE_DOUBLE_JUMP;
        case 11: return FTKIND_ZELDA;
        case 12: return FTKIND_SHEIK;
        case 13: return FTKIND_ROY;
    }
    return -1;
}
/* The legal stages' external IDs, in LegalLedges' order, then -1. */
int TestStageID(int i) {
    static const int ids[] = {GRKINDEXT_IZUMI, GRKINDEXT_PSTAD, GRKINDEXT_STORY, GRKINDEXT_OLDPU,
                              GRKINDEXT_BATTLE, GRKINDEXT_FD};
    return i < (int)countof(ids) ? ids[i] : -1;
}
