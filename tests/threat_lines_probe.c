/* Threat Range Lines from the production stage overlay. The fighters, the
 * floors the ground raycast finds, the settings and the savestate restore
 * serial are fixtures; tests/test_threat_lines.py drives it. The GX state calls
 * are recorded here, and the test reads the vertices from the GX FIFO writes.
 * Floats cross as their bits. */
#include "../src/stage_overlay_game.c"

float cos(float x) { return 1; }
float sin(float x) { return 0; }

static unsigned test_flags; /* TM_SETTING_FLAG bits that read On. */
static unsigned test_serial;
static float test_bottom;
static EventVars test_event_vars;

/* Each port's fighter, and a second one to swap into its slot. */
#define TEST_PORTS 6
static GOBJ test_fighters[TEST_PORTS][2];
static FighterData test_data[TEST_PORTS][2];
static u8 test_present[TEST_PORTS], test_which[TEST_PORTS], test_slot_type[TEST_PORTS];
static int test_sub_requests; /* Fighter_GetSubcharGObj calls for anything but the main fighter. */
static int test_slot_requests; /* Fighter_GetSlotType calls. */

/* Floors for the raycast: flat lines from x0 to x1 at y. */
#define TEST_FLOORS 8
static float test_floor[TEST_FLOORS][3];
static int test_floor_count, test_rays;
static float test_ray[4];

/* Every GXBegin, with the line width and depth mode set before it. */
#define TEST_BEGINS 16
static int test_begins, test_line_width, test_z_compare, test_z_update;
static int test_begin[TEST_BEGINS][5];

static float test_float(uint32_t bits) {
    union { uint32_t u; float f; } v = {bits};
    return v.f;
}
static uint32_t test_bits(float value) {
    union { float f; uint32_t u; } v = {value};
    return v.u;
}

uint32_t Settings_Get(unsigned field, unsigned index) {
    return field == TM_SETTING_FLAG && index < 32 && (test_flags >> index & 1);
}
static unsigned TestRestoreSerial(void) { return test_serial; }
float Stage_GetBlastzoneBottom() { return test_bottom; }
GOBJ *Fighter_GetSubcharGObj(int ply, int ms) {
    if (ms != 0) ++test_sub_requests;
    if (ply < 0 || ply >= TEST_PORTS || ms != 0 || !test_present[ply]) return 0;
    return &test_fighters[ply][test_which[ply]];
}
int Fighter_GetSlotType(int ply) {
    ++test_slot_requests;
    return ply >= 0 && ply < TEST_PORTS ? test_slot_type[ply] : 3;
}
/* As mpCheckFloor finds floors: the line crossed nearest the ray's start. The
 * fixtures are flat, so for a ray straight down that's the highest floor at x
 * from the start down to the end. */
int GrColl_RaycastGround(Vec3 *coll_pos, int *line_index, int *line_kind, Vec3 *unk1, int unk2, int unk3, int unk4,
                         void *cb, float fromX, float fromY, float toX, float toY, float unk5) {
    ++test_rays;
    test_ray[0] = fromX, test_ray[1] = fromY, test_ray[2] = toX, test_ray[3] = toY;
    int found = -1;
    for (int i = 0; i < test_floor_count; ++i) {
        float x0 = test_floor[i][0], x1 = test_floor[i][1], y = test_floor[i][2];
        if (fromX < x0 || fromX > x1 || y > fromY || y < toY) continue;
        if (found < 0 || y > test_floor[found][2]) found = i;
    }
    if (found < 0) return 0;
    coll_pos->X = fromX;
    coll_pos->Y = test_floor[found][2];
    coll_pos->Z = 0;
    *line_index = found;
    return 1;
}
void HSD_ClearVtxDesc() {}
void GXSetCurrentMtx(GXPosNormMtx mtx) {}
COBJ *COBJ_GetCurrent(void) { return 0; }
void COBJ_GetViewingMtx(COBJ *cobj, Mtx *out) {}
void GXLoadPosMtxImm(Mtx mtx, GXPosNormMtx id) {}
void HSD_StateSetLineWidth(u8 width, int tex_offsets) { test_line_width = width; }
void HSD_StateSetPointSize(u8 size, int unk) {}
void HSD_SetupRenderMode(u32 params) {}
void HSD_StateSetZMode(GXBool compare_enable, GXCompare func, GXBool update_enable) {
    test_z_compare = compare_enable;
    test_z_update = update_enable;
}
void GXSetVtxAttrFmt(GXVtxFmt vtxfmt, GXAttribute attribute, GXComponentContents contents,
                     GXComponentType type, u8 fracBits) {}
void GXSetVtxDesc(GXAttribute attribute, GXAttributeType type) {}
void HSD_StateSetCullMode(GXCullMode cull_mode) {}
void GXBegin(GXPrimitive type, GXVtxFmt vtxfmt, u16 nverts) {
    if (test_begins >= TEST_BEGINS) return;
    int *begin = test_begin[test_begins++];
    begin[0] = type;
    begin[1] = nverts;
    begin[2] = test_line_width;
    begin[3] = test_z_compare;
    begin[4] = test_z_update;
}
GOBJ *GObj_Create(int entity_class, int p_link, int p_priority) { return 0; }
void GObj_AddGXLink(GOBJ *gobj, void *cb, int gx_link, int gx_pri) {}

static void TestClear(void *at, unsigned size) {
    for (unsigned i = 0; i < size; ++i) ((volatile unsigned char *)at)[i] = 0;
}
int TestInit(void) {
    test_flags = 1u << TM_FLAG_THREAT_LINES;
    test_serial = 0;
    test_bottom = -140;
    TestClear(&test_event_vars, sizeof(test_event_vars));
    test_event_vars.get_restore_serial = TestRestoreSerial;
    event_vars = &test_event_vars;
    TestClear(test_fighters, sizeof(test_fighters));
    TestClear(test_data, sizeof(test_data));
    TestClear(test_present, sizeof(test_present));
    TestClear(test_which, sizeof(test_which));
    TestClear(test_slot_type, sizeof(test_slot_type));
    for (int ply = 0; ply < TEST_PORTS; ++ply)
        for (int i = 0; i < 2; ++i) test_fighters[ply][i].userdata = &test_data[ply][i];
    test_sub_requests = test_slot_requests = test_floor_count = test_rays = 0;
    StageOverlay_SceneChange();
    live = 1; /* As StageOverlay_MatchStart leaves it, without the GObjs. */
    return 1;
}
void TestSet(int what, int value) {
    switch (what) {
    case 0: test_flags = value; break;
    case 1: test_serial = value; break;
    case 2: test_bottom = value; break;
    case 3: test_floor_count = value; break;
    case 4: test_rays = test_sub_requests = test_slot_requests = 0; break;
    }
}
void TestFloor(int i, uint32_t x0, uint32_t x1, uint32_t y) {
    test_floor[i][0] = test_float(x0);
    test_floor[i][1] = test_float(x1);
    test_floor[i][2] = test_float(y);
}
/* A port's fighter. Bit 0 of how: present; bit 1: the other fighter in its
 * slot; bit 2: in the air; bit 3: dead; bit 4: a CPU (slot type 1, or else 0,
 * a human). (Eight arguments at most: the rest would go on the stack.) */
void TestFighter(int ply, int kind, uint32_t x, uint32_t y, int state, int how) {
    int which = how >> 1 & 1;
    test_present[ply] = how & 1;
    test_which[ply] = which;
    FighterData *ft = &test_data[ply][which];
    ft->kind = kind;
    ft->phys.pos.X = test_float(x);
    ft->phys.pos.Y = test_float(y);
    ft->phys.air_state = how >> 2 & 1;
    ft->state_id = state;
    ft->flags.dead = how >> 3 & 1;
    test_slot_type[ply] = how >> 4 & 1;
}
/* The rest of a port's current fighter: the way it faces, its state's frame,
 * state_var1 (Landing's and LandingFallSpecial's allow_interrupt) and its
 * normal landing lag. */
void TestFighterMore(int ply, uint32_t facing, uint32_t frame, int var1, uint32_t landing_lag) {
    FighterData *ft = &test_data[ply][test_which[ply]];
    ft->facing_direction = test_float(facing);
    ft->state.frame = test_float(frame);
    ft->state_var.state_var1 = var1;
    ft->attr.normal_landing_lag = test_float(landing_lag);
}
void TestNoUserdata(int ply) { test_fighters[ply][test_which[ply]].userdata = 0; }
void TestStageGX(int pass) {
    test_begins = 0;
    StageOverlay_GX(0, pass);
}
void TestSceneChange(void) { StageOverlay_SceneChange(); }
int TestBegins(void) { return test_begins; }
int TestBegin(int i, int what) { return test_begin[i][what]; }
int TestRays(void) { return test_rays; }
uint32_t TestRay(int i) { return test_bits(test_ray[i]); }
int TestSubRequests(void) { return test_sub_requests; }
int TestSlotRequests(void) { return test_slot_requests; }
uint32_t TestAnchor(int ply, int what) {
    ThreatAnchor *a = &threat_anchors[ply];
    switch (what) {
    case 0: return test_bits(a->x);
    case 1: return test_bits(a->y);
    case 2: return a->live;
    case 3: return test_bits(a->eaten);
    case 4: return (uint32_t)(int)a->dir;
    case 5: return a->back;
    case 6: return a->dashing;
    }
    return 0;
}
uint32_t TestRange(int kind, int line) { return test_bits(ThreatRanges[kind][line]); }
uint32_t TestColor(int line) {
    GXColor c = ThreatColors[line];
    return (uint32_t)c.r << 24 | c.g << 16 | c.b << 8 | c.a;
}
int TestInfo(int what) {
    switch (what) {
    case 0: return TM_FLAG_THREAT_LINES;
    case 1: return THREAT_LINE_COUNT;
    case 2: return THREAT_LINE_WIDTH;
    case 3: return ASID_REBIRTHWAIT;
    case 4: return FTKIND_ROY;
    case 5: return THREAT_LINE_ALPHA;
    case 6: return TM_FLAG_BLAST_ZONES;
    case 7: return live;
    case 8: return TM_FLAG_THREAT_LINES_YOU;
    case 9: return THREAT_VERTICES;
    case 10: return ASID_TURN;
    case 11: return ASID_TURNRUN;
    case 12: return ASID_DASH;
    case 13: return ASID_RUN;
    case 14: return ASID_RUNDIRECT;
    case 15: return ASID_RUNBRAKE;
    case 16: return ASID_KNEEBEND;
    case 17: return ASID_LANDING;
    case 18: return ASID_LANDINGFALLSPECIAL;
    case 19: return ASID_LANDINGAIRN;
    case 20: return ASID_LANDINGAIRLW;
    case 21: return FTKIND_GAW;
    }
    return -1;
}
uint32_t TestConstant(int what) {
    switch (what) {
    case 0: return test_bits(THREAT_TICK);
    case 1: return test_bits(THREAT_RAY_LIFT);
    }
    return 0;
}
