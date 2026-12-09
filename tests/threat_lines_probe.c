/* Threat Range Lines from the production stage overlay. The fighters (with
 * their attributes), the stage's floor lines (through the game's own collision
 * pointers), PlCo's values the flights use, the settings and the savestate
 * restore serial are fixtures; tests/test_threat_lines.py drives it. The GX state calls
 * are recorded here, and the test reads the vertices from the GX FIFO writes.
 * Floats cross as their bits. */
#include "../src/stage_overlay_game.c"
#include "../src/osd_style.c" /* OSD_PaletteColor, for the line colors. */

float cos(float x) { return 1; }
float sin(float x) { return 0; }

static unsigned test_flags; /* TM_SETTING_FLAG bits that read On. */
static u8 test_line_colors[TM_LINE_COUNT]; /* TM_SETTING_LINE_COLOR's, the defaults unless set. */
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

/* The stage's collision: lines, each two vertices of its own, and which are
 * enabled (GrColl_CheckIfLineEnabled). */
#define TEST_LINES 40
static CollDataStage test_stage;
static CollLine test_lines[TEST_LINES];
static CollLineDesc test_descs[TEST_LINES];
static CollVert test_verts[TEST_LINES * 2];
static u8 test_enabled[TEST_LINES];
static int test_enabled_requests;
static ftCommonData test_common;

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
    if (field == TM_SETTING_LINE_COLOR) return index < TM_LINE_COUNT ? test_line_colors[index] : 0;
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
int GrColl_CheckIfLineEnabled(int line) {
    ++test_enabled_requests;
    return line >= 0 && line < TEST_LINES && test_enabled[line];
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
    for (int line = 0; line < TM_LINE_COUNT; ++line) test_line_colors[line] = TM_LineDefault(line);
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
    test_sub_requests = test_slot_requests = test_enabled_requests = 0;
    TestClear(&test_stage, sizeof(test_stage));
    TestClear(test_lines, sizeof(test_lines));
    TestClear(test_descs, sizeof(test_descs));
    TestClear(test_verts, sizeof(test_verts));
    TestClear(test_enabled, sizeof(test_enabled));
    TestClear(&test_common, sizeof(test_common));
    test_common.x46c = -0.5f;
    test_common.friction_mult = 2;
    test_common.escapeair_vel = 3.1f;
    test_common.escapeair_veldecaymult = 0.9f;
    test_common.x344 = 10;
    test_stage.verts = 0;
    test_stage.lines = test_descs;
    for (int i = 0; i < TEST_LINES; ++i) test_lines[i].desc = &test_descs[i];
    *stc_colldata = &test_stage;
    *stc_collline = test_lines;
    *stc_collvert = test_verts;
    *stc_ftcommon = &test_common;
    StageOverlay_SceneChange();
    live = 1; /* As StageOverlay_MatchStart leaves it, without the GObjs. */
    return 1;
}
void TestSet(int what, int value) {
    switch (what) {
    case 0: test_flags = value; break;
    case 1: test_serial = value; break;
    case 2: test_bottom = value; break;
    case 3: test_stage.line_num = value, test_stage.vert_num = value * 2; break;
    case 4: test_sub_requests = test_slot_requests = test_enabled_requests = 0; break;
    case 5: test_line_colors[value >> 8] = value & 255; break; /* A line (TMLine) and its color. */
    }
}
/* Line i from (x0, y0) to (x1, y1), with vertices 2i and 2i + 1. Bit 0 of
 * how: a floor (else a wall); bit 1: a platform (MapLine.lo_flags 0x0100, byte
 * 0xE bit 0); bit 2: disabled in its flags; bit 3: GrColl_CheckIfLineEnabled
 * says no. prev and next are the lines it connects to, -1 for none. */
void TestLine(int i, uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1, int how, int prev, int next) {
    CollLineDesc *d = &test_descs[i];
    TestClear(d, sizeof(*d));
    d->vert_prev = i * 2;
    d->vert_next = i * 2 + 1;
    d->line_prev = prev;
    d->line_next = next;
    d->is_floor = how & 1;
    d->is_left = !(how & 1);
    d->disabled = how >> 2 & 1;
    ((u8 *)d)[0xE] |= how >> 1 & 1;
    test_enabled[i] = !(how >> 3 & 1);
    test_verts[i * 2].pos_curr = (Vec2){test_float(x0), test_float(y0)};
    test_verts[i * 2 + 1].pos_curr = (Vec2){test_float(x1), test_float(y1)};
}
/* PlCo 0x46C: how fast the platform drop starts falling. */
void TestPassSpeed(uint32_t vy) { test_common.x46c = test_float(vy); }
/* PlCo's other values the run lines use: 0, 0x6C (ground friction's multiplier
 * above walking speed); 1, 0x338 (the air dodge's speed); 2, 0x33C (its decay);
 * 3, 0x344 (its landing lag). */
void TestCommon(int what, uint32_t value) {
    float v = test_float(value);
    switch (what) {
    case 0: test_common.friction_mult = v; break;
    case 1: test_common.escapeair_vel = v; break;
    case 2: test_common.escapeair_veldecaymult = v; break;
    case 3: test_common.x344 = v; break;
    }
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
 * state_var1 (Landing's and LandingFallSpecial's allow_interrupt), its normal
 * landing lag, the floor line it stands on (coll_data.ground_index) and its
 * ground speed (phys.self_vel_ground.X). */
void TestFighterMore(int ply, uint32_t facing, uint32_t frame, int var1, uint32_t landing_lag, int ground,
                     uint32_t speed) {
    FighterData *ft = &test_data[ply][test_which[ply]];
    ft->phys.self_vel_ground.X = test_float(speed);
    ft->facing_direction = test_float(facing);
    ft->state.frame = test_float(frame);
    ft->state_var.state_var1 = var1;
    ft->attr.normal_landing_lag = test_float(landing_lag);
    ft->coll_data.ground_index = ground;
}
/* One of a port's current fighter's common attributes, by its index from
 * walk_initial_velocity (threat_ranges.py's ATTRS). */
void TestAttr(int ply, int index, uint32_t value) {
    FighterData *ft = &test_data[ply][test_which[ply]];
    ((uint32_t *)&ft->attr)[index] = value;
}
void TestNoUserdata(int ply) { test_fighters[ply][test_which[ply]].userdata = 0; }
void TestStageGX(int pass) {
    test_begins = 0;
    StageOverlay_GX(0, pass);
}
void TestSceneChange(void) { StageOverlay_SceneChange(); }
int TestBegins(void) { return test_begins; }
int TestBegin(int i, int what) { return test_begin[i][what]; }
int TestEnabledRequests(void) { return test_enabled_requests; }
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
    case 5: return a->run;
    case 6: return a->dashing;
    case 7: return (uint32_t)a->line;
    case 8: return test_bits(a->speed);
    case 9: return a->dash;
    case 10: return test_bits(a->dash_x);
    }
    return 0;
}
/* The last fighter's plan (stage_overlay_game.c's threat_plan): 0, how many
 * floors; for floor i, 1 its h, 2 its chain, 3 line n's lo, 4 its hi, 5 end n
 * (x0, y0, x1, y1); 6, line n's ceiling. */
uint32_t TestPlan(int i, int what, int n) {
    const ThreatFloor *f = &threat_plan.floors[i];
    switch (what) {
    case 0: return threat_plan.count;
    case 1: return test_bits(f->h);
    case 2: return f->chain;
    case 3: return test_bits(f->lo[n]);
    case 4: return test_bits(f->hi[n]);
    case 5: return test_bits((&f->x0)[n]);
    }
    return test_bits(threat_plan.ceiling[n]);
}
/* A port's current fighter's run flights out of a run or dash at speed, to one
 * height h: 0, the short hop forward's landing; 1, back fast falling; 2, back
 * floating; 3, its apex; 4, the double jump forward's landing; 5, back's; 6,
 * its highest; 7, the wavedash forward; 8, back; 9, where the short hop forward
 * leaves the ground; 10, how fast; 11, back's speed; 12 to 15, the full hop's
 * as 0 to 3. */
uint32_t TestRun(int ply, int what, uint32_t speed, uint32_t h) {
    const FighterData *ft = &test_data[ply][test_which[ply]];
    const ThreatChar *c = &ThreatChars[ft->kind];
    float v = test_float(speed), height = test_float(h), land = THREAT_NONE, apex = 0;
    bool full = what >= 12;
    if (full) what -= 12;
    ThreatLaunch l;
    switch (what) {
    case 0: case 3: case 9: case 10:
        ThreatLines_RunLaunch(&l, ft, c, v, 1, full, false);
        if (what == 9) return test_bits(l.x);
        if (what == 10) return test_bits(l.vx);
        apex = ThreatLines_FlyLaunch(ft, c, &l, &height, 1, &land);
        return test_bits(what == 3 ? apex : land);
    case 1: case 2: case 11:
        ThreatLines_RunLaunch(&l, ft, c, v, -1, full, what == 1);
        if (what == 11) return test_bits(l.vx);
        ThreatLines_FlyLaunch(ft, c, &l, &height, 1, &land);
        return test_bits(land);
    case 4: case 5: case 6:
        apex = ThreatLines_DoubleJump(ft, c, v, what == 5, &height, 1, &land);
        return test_bits(what == 6 ? apex : land);
    case 7: case 8:
        return test_bits(ThreatLines_Wavedash(ft, v, what == 7 ? 1 : -1));
    }
    return 0;
}
/* ThreatLines_Fly for a port's current fighter to one height: what 0, where it
 * lands there (THREAT_NONE if it doesn't); 1, its apex. */
uint32_t TestFly(int ply, int flight, uint32_t h, int what) {
    const FighterData *ft = &test_data[ply][test_which[ply]];
    float height = test_float(h), land;
    float apex = ThreatLines_Fly(ft, &ThreatChars[ft->kind], flight, &height, 1, &land);
    return test_bits(what ? apex : land);
}
/* The table's values for a kind, in ThreatChar's order. */
uint32_t TestChar(int kind, int what) { return test_bits(((const float *)&ThreatChars[kind])[what]); }
uint32_t TestColor(int line) {
    GXColor c = line < 0 ? ThreatOutline : ThreatColors[line];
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
    case 9: return THREAT_FLOORS;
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
    case 22: return ASID_DAMAGEFALL;
    case 23: return ASID_DAMAGEHI1;
    case 24: return ASID_DAMAGEFLYROLL;
    case 25: return ASID_DAMAGESCREW;
    case 26: return ASID_DAMAGESCREWAIR;
    case 27: return ASID_PASSIVE;
    case 28: return ASID_PASSIVECEIL;
    case 29: return (int)((u8 *)&test_data[0][0].coll_data.ground_index - (u8 *)&test_data[0][0]);
    case 30: return (int)((u8 *)&test_data[0][0].attr - (u8 *)&test_data[0][0]);
    case 31: return (int)((u8 *)&test_data[0][0].phys.self_vel_ground.X - (u8 *)&test_data[0][0]);
    case 32: return THREAT_OUTLINE_WIDTH;
    }
    return -1;
}
uint32_t TestConstant(int what) {
    switch (what) {
    case 0: return test_bits(THREAT_TICK);
    case 1: return test_bits(THREAT_START_TICK);
    case 2: return test_bits(THREAT_WD_COS);
    case 3: return test_bits(THREAT_OUTLINE_REACH);
    }
    return 0;
}
