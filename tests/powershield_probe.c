/* Production event with fixtures only at engine/render/save boundaries. */
#include "../src/powershield.c"
#include <stdarg.h>
static EventVars vars;
static GOBJ event, fighter[3], menu_object;
static FighterData ft[3];
static JOBJ joint[3];
static CmSubject camera[3];
static PowershieldData data;
static MenuData menu_data;
static Text text[2];
static int paused, text_count, rows[2], result[2], second[2], saved, ended, rng_bound, overlay_color;
static float animation_end;
static u32 text_colors[2][3];
static char labels[2][3][80];
static unsigned preferences[TM_PS_PREF_COUNT] = {0,0,20,0,0,0,1,1,0,1,0};
/* CPU Hop Peak Lines' gobj and its GX link, and the batches it starts: each
 * GFX_Start's shape, count, width and depth test. The vertices go to the GX
 * FIFO, which the test records. */
static GOBJ lines_gobj;
static void (*lines_draw)(GOBJ *gobj, int pass);
static int lines_link, lines_gx_priority, lines_gobjs;
/* Powershield Bubble's GX link, Event_Init's other one, and how many it's added. */
static void (*bubble_draw)(GOBJ *gobj, int pass);
static int bubble_link, bubble_gx_priority, bubble_links;
GOBJ *GObj_Create(int entity_class, int p_link, int p_priority) { lines_gobjs++; return &lines_gobj; }
void GObj_AddGXLink(GOBJ *gobj, void *cb, int gx_link_id, int gx_pri) {
    if (cb == DrawBubble) { bubble_draw = cb; bubble_link = gx_link_id; bubble_gx_priority = gx_pri; ++bubble_links; }
    else { lines_draw = cb; lines_link = gx_link_id; lines_gx_priority = gx_pri; }
}
/* lb_8000B1CC: the joint's world matrix times the offset, or its translation. */
int JOBJ_GetWorldPosition(JOBJ *source, Vec3 *add, Vec3 *dest) {
    Vec3 v = add ? *add : (Vec3){0, 0, 0};
    float (*m)[4] = source->rotMtx;
    *dest = (Vec3){m[0][0] * v.X + m[0][1] * v.Y + m[0][2] * v.Z + m[0][3],
                   m[1][0] * v.X + m[1][1] * v.Y + m[1][2] * v.Z + m[1][3],
                   m[2][0] * v.X + m[2][1] * v.Y + m[2][2] * v.Z + m[2][3]};
    return 0;
}
float sqrtf(float v) {
    float x = v > 1.f ? v : 1.f;
    if (v <= 0.f) return 0.f;
    for (int i = 0; i < 24; ++i) x = .5f * (x + v / x);
    return x;
}
/* The series, folded into a quarter turn, as grabercise_probe.c's. */
#define PROBE_PI 3.14159265f
float sin(float a) {
    while (a > PROBE_PI) a -= 2 * PROBE_PI;
    while (a < -PROBE_PI) a += 2 * PROBE_PI;
    if (a > PROBE_PI / 2) a = PROBE_PI - a;
    if (a < -PROBE_PI / 2) a = -PROBE_PI - a;
    float a2 = a * a;
    return a * (1.f - a2 / 6.f * (1.f - a2 / 20.f * (1.f - a2 / 42.f * (1.f - a2 / 72.f))));
}
float cos(float a) { return sin(a + PROBE_PI / 2); }
/* Your model for Powershield Bubble: the model lookup's part 0x11 (the shield
 * bone) is bone 5, the shield bone, whose parent is the body. Bone 6 is
 * another reflector's. */
static ftData bubble_ftdata;
static u8 bubble_lookup[0x20];
static FighterBone bubble_bones[8];
static JOBJ bubble_body, bubble_bone, bubble_other;
/* CPU Vulnerability: the match's item list, with a few shots in it, and the
 * HUD's percent. */
static GOBJ *gobj_lists[32];
static GOBJ shot_items[4];
static ItemData shot_data[4];
static int hud_damage = -1, hud_calls;
void Fighter_SetHUDDamage(int player, u16 damage) { if (player == 1) { hud_damage = damage; ++hud_calls; } }
#define DRAWS 4
static int draws, draw_info[DRAWS][4];
static void GFXStart(u16 count, GFX_Params params) {
    if (draws < DRAWS) {
        draw_info[draws][0] = params.shape; draw_info[draws][1] = count;
        draw_info[draws][2] = params.size; draw_info[draws][3] = params.no_depth;
    }
    ++draws;
}
static float blast_left = -224, blast_right = 224;
float Stage_GetBlastzoneLeft() { return blast_left; }
float Stage_GetBlastzoneRight() { return blast_right; }
static const s16 *suppression;
static void (*contact_cb)(FighterData *, int, int, int, int);
static void (*timing_cb)(FighterData *, int, int);
static void (*clear_cb)(void);
/* Strict Powershield OSD, the global flags word's bit the powershield events share. */
static unsigned strict_flag, strict_writes;
static u32 Read(unsigned field, unsigned index) {
    if (field == TM_SETTING_FLAG) return index == TM_FLAG_STRICT_POWERSHIELD_OSD ? strict_flag : 0;
    return preferences[index];
}
static void Write(unsigned field, unsigned index, u32 value) {
    if (field == TM_SETTING_FLAG) {
        if (index == TM_FLAG_STRICT_POWERSHIELD_OSD) { strict_flag = value; ++strict_writes; }
        return;
    }
    preferences[index] = value;
}
static const TMSettingsAPI settings_api = {Read, Write, 0};
void memset(void *to, int value, int size) { u8 *p = to; while (size--) *p++ = value; }
void memcpy(void *to, const void *from, int size) { u8 *d = to; const u8 *s = from; while(size--) *d++ = *s++; }
int sprintf(char *out, const char *format, ...) {
    va_list args;
    va_start(args, format);
    for (; *format; ++format) {
        if (format[0] == '%' && format[1] == 's') {
            for (const char *s = va_arg(args, const char *); *s; ++s) *out++ = *s;
            ++format;
        } else *out++ = *format;
    }
    *out = 0;
    va_end(args);
    return 0;
}
static void Observe(void (*contact)(FighterData *, int, int, int, int), void (*timing)(FighterData *, int, int), void (*clear)(void)) {
    contact_cb = contact; timing_cb = timing; clear_cb = clear;
}
static void Suppress(const s16 *value) { suppression = value; }
static void Overlay(GOBJ *obj, const GXColor *color) { overlay_color = color ? *(u32 *)color : 0; }
GOBJ *Fighter_GetGObj(int ply) { return &fighter[ply]; }
GOBJ *Fighter_GetSubcharGObj(int ply, int sub) { return &fighter[sub ? 2 : ply]; }
void Fighter_ZeroCPUInputs(FighterData *data) { memset(&data->cpu, 0, sizeof(data->cpu)); }
void Fighter_EnterSleep(GOBJ *object, int sub) { ((FighterData *)object->userdata)->state_id = ASID_SLEEP; }
void Fighter_EnterDeadDown(GOBJ *object) { ((FighterData *)object->userdata)->state_id = ASID_DEADDOWN; }
void Fighter_EnterWait(GOBJ *object) {
    FighterData *f = object->userdata;
    f->state_id = ASID_WAIT; f->TM.state_frame = 0;
}
void Fighter_SetGrounded(FighterData *data) { data->phys.air_state = 0; }
void Fighter_SetPosition(int ply, int sub, Vec3 *position) { }
void Fighter_UpdateCameraBox(GOBJ *object) { }
void Fighter_SetAllHurtboxState(GOBJ *object, int kind) { }
float Fighter_GetCurrentAnimLength(GOBJ *object) { return animation_end; }
/* PlCo.dat's ftLoadCommonData, which the tests copy in from the ISO. */
static float common_data[0x200];
/* The native routine (ftCommon_CalcHitlag), with its constants from PlCo.dat;
 * the relocated event test runs the real one. Squat's multiplier never applies
 * to a shield hit. */
float Fighter_CalcHitlagFrames(int dmg, int state, float mult) {
    int frames = dmg * common_data[0x198 / 4] + common_data[0x19C / 4];
    return (int)(frames * mult);
}
void JOBJ_SetMtxDirtySub(JOBJ *object) { }
void EnvironmentCollision_WaitLanding(GOBJ *object) { }
void Match_CorrectCamera(void) { }
void Match_EndVS(void) { ended = 1; }
void Memcard_SaveIfChanged(void) { ++saved; }
/* A fixed draw, or a repeating list of draws, each taken modulo the bound. */
static int rng_values[16], rng_count, rng_next;
int HSD_Randi(int bound) {
    rng_bound = bound;
    if (!rng_count || bound <= 0) return 0;
    int value = rng_values[rng_next++ % rng_count];
    return value % bound;
}
void __assert(const char *file, int line, const char *message) { }
int Pause_CheckStatus(int arg) { return paused; }
int SFX_PlayCommon(int sfx) { return 0; }
int Fighter_GetExternalID(int ply) {
    if (ply) return ft[1].kind == FTKIND_SAMUS ? CKIND_SAMUS : CKIND_FALCO;
    return CKIND_FOX;
}
int Fighter_GetCostumeID(int ply) { return 0; }
/* The savestate keeps where each fighter stands; a mirrored load flips it. */
static struct { Vec3 pos; float facing; int state, line; } snapshot[2];
static int saves, loads, last_load_flags;
static int Save(Savestate_v1 *state, int flags) {
    for (int i = 0; i < 2; ++i)
        snapshot[i].pos = ft[i].phys.pos, snapshot[i].facing = ft[i].facing_direction,
        snapshot[i].state = ft[i].state_id, snapshot[i].line = ft[i].coll_data.ground_index;
    ++saves;
    return 1;
}
static int Load(Savestate_v1 *state, int flags) {
    if (clear_cb) clear_cb();
    ++loads; last_load_flags = flags;
    if (!saves) return 1;
    for (int i = 0; i < 2; ++i) {
        ft[i].phys.pos = snapshot[i].pos; ft[i].facing_direction = snapshot[i].facing;
        ft[i].state_id = snapshot[i].state; ft[i].coll_data.ground_index = snapshot[i].line;
        if (flags & Savestate_Mirror) { ft[i].phys.pos.X *= -1; ft[i].facing_direction *= -1; }
    }
    return 1;
}
int Text_CreateCanvas(int a, GOBJ *b, int c, int d, int e, int f, int g, int h) { return 1; }
Text *Text_CreateText(int sis, int canvas) { return &text[text_count++]; }
int Text_AddSubtext(Text *t, float x, float y, char *format, ...) {
    unsigned which = t - text;
    if (rows[which] == 0) {
        unsigned i = 0;
        for (; format[i] && i < 79; ++i) labels[which][0][i] = format[i];
        labels[which][0][i] = 0;
    }
    return rows[which]++;
}
void Text_SetColor(Text *t, int row, GXColor *color) { text_colors[t - text][row] = *(u32 *)color; }
void Text_SetText(Text *t, int row, const char *format, ...) {
    unsigned which = t - text;
    va_list args; va_start(args, format);
    const char *source = format;
    if (format[0] == '%' && format[1] == 's') source = va_arg(args, const char *);
    else if (row == 1) {
        result[which] = format[0] == '-' ? -1 : va_arg(args, int);
        second[which] = -1000; /* No second number. */
        for (const char *s = format + 1; *s; ++s) if (s[0] == '%' && s[1] == 'd') second[which] = va_arg(args, int);
    }
    unsigned i = 0;
    for (; source[i] && i < 79; ++i) labels[which][row][i] = source[i];
    labels[which][row][i] = 0;
    va_end(args);
}

/* Live collision lines, as in the Low Laser probe. */
static CollDataStage test_stage;
static CollLine test_lines[180];
static CollLineDesc test_descriptors[180];
static CollVert test_vertices[360];
static int test_enabled[180], test_stage_id = GRKINDEXT_FD, restarted = -1, restart_cpu = -2;
int Stage_GetExternalID(void) { return test_stage_id; }
int GrColl_CheckIfLineEnabled(int line) { return test_enabled[line]; }
int GrColl_RaycastGround(Vec3 *pos, int *line, int *kind, Vec3 *normal,
    int a, int b, int c, void *cb, float x, float y, float x2, float y2, float e) {
    *pos = (Vec3){x, 0, 0}; *line = -1; return 1;
}
static void RestartStage(int stage) { restarted = stage; }
static int RestartFighters(int hmn, int hmn_costume, int cpu, int cpu_costume) { restart_cpu = cpu; return 1; }
int TestPSStage(int stage) { test_stage_id = stage; test_stage.line_num = test_stage.vert_num = 0; return stage; }
int TestPSAddLine(int ax, int ay, int bx, int by, int native_flags, int enabled) {
    int i = test_stage.line_num++;
    test_stage.vert_num += 2;
    test_lines[i].desc = &test_descriptors[i];
    memset(&test_descriptors[i], 0, sizeof(test_descriptors[i]));
    test_descriptors[i].vert_prev = 2 * i;
    test_descriptors[i].vert_next = 2 * i + 1;
    test_descriptors[i].is_floor = 1;
    ((u8 *)&test_descriptors[i])[0xE] = native_flags >> 8;
    ((u8 *)&test_descriptors[i])[0xF] = native_flags;
    test_enabled[i] = enabled;
    test_vertices[2 * i].pos_curr = test_vertices[2 * i].pos_prev = (Vec2){ax / 1000.f, ay / 1000.f};
    test_vertices[2 * i + 1].pos_curr = test_vertices[2 * i + 1].pos_prev = (Vec2){bx / 1000.f, by / 1000.f};
    return i;
}
/* Move a live line, as Fountain's platforms do between frames: here at once,
 * so last frame's position moves with it. */
void TestPSMoveLine(int line, int dy, int enabled) {
    for (int v = 2 * line; v <= 2 * line + 1; ++v) {
        test_vertices[v].pos_curr.Y += dy / 1000.f;
        test_vertices[v].pos_prev.Y += dy / 1000.f;
    }
    test_enabled[line] = enabled;
}
/* A line moving `dy` a frame: where it was last frame. */
void TestPSLineSpeed(int line, int dy) {
    for (int v = 2 * line; v <= 2 * line + 1; ++v)
        test_vertices[v].pos_prev.Y = test_vertices[v].pos_curr.Y - dy / 1000.f;
}

/* A model of Samus for the event's raw inputs, which each tick reads from the
 * think before it, as the game's input proc reads a CPU's after the think. Its
 * numbers are PlSs.dat's and PlCo.dat's (see the doc): a 3-frame jumpsquat into
 * a 1.7 short hop or 2.1 full hop (whose first frame skips gravity unless a
 * missile starts on it), 0.066 gravity to 1.4, and a fastfall (2.3) once
 * falling in Jump, Fall or Pass with the stick flicked down. B with the stick
 * 0.6 or more sideways (and less than 0.55 up or down) is side-B, a super
 * missile if the stick crossed 0.8 fewer than 3 frames before, else a homing
 * one; a super missile spawns 9.92 over her feet on its 16th frame and lasts
 * 50, a homing one on its 25th and lasts 60, and either drops a fastfall to
 * terminal speed. A smash down (0.66 within 6 frames) on a platform squats 2
 * frames, then Pass drops through at -0.5, its own down not counting for a
 * fastfall. Her ECB's bottom is her feet for her first 9 airborne frames
 * (ftCommon_8007D5D4's lock), then her pose's on that frame, the ISO's
 * (TestPSSamusECB), and she lands where it crosses a floor going down, rising
 * or not: from either missile falling slower than 1.0 straight into Wait (a
 * no-impact landing), else into Landing, which lasts until she acts. */
#define SIM_HOP 1.7f
#define SIM_JUMP 2.1f
#define SIM_GRAVITY .066f
#define SIM_TERMINAL 1.4f
#define SIM_FASTFALL 2.3f
#define SIM_ECB 3.4f
#define SIM_RISE 9.92f
#define SIM_NO_IMPACT 1.f
#define SIM_ECB_LOCK 10
enum { SIM_HOMING = 351, SIM_SUPER = 352 };
/* Her ECB's bottom over her feet on each animation frame, from the ISO. */
enum { SIM_ECB_JUMP, SIM_ECB_HOMING, SIM_ECB_SUPER, SIM_ECB_FALL, SIM_ECB_PASS, SIM_ECB_KINDS };
#define SIM_ECB_FRAMES 64
static float sim_ecb[SIM_ECB_KINDS][SIM_ECB_FRAMES];
static int sim_ecb_frames[SIM_ECB_KINDS];
typedef struct SimMissile { int height, x, dir, smash, descending, from_platform, frame, fastfall; } SimMissile;
static SimMissile missiles[64];
static int missile_count, wrong_moves, fastfalls, platform_landings, drops, ground_landings, sim_frames;
static int no_impact_landings, lag_platform_landings;
static struct {
    int held, x, y, x_cross, y_cross, frame, squat, pass_line, first_air, from_platform, stun, hit_tick;
    int air_frames, fastfell;
    float bottom;
} sim = { .x_cross = 255, .y_cross = 255, .pass_line = -1 };
/* CPU Vulnerability's Damage states (see Falco's model below). */
static int IsDamage(int state) { return state == ASID_DAMAGEN2 || state == ASID_DAMAGEAIR2; }
static void SimState(FighterData *f, int state) { f->state_id = state; f->TM.state_frame = 0; sim.frame = 0; }
/* The tables' address, for the test to write, and how many frames each has. */
float *TestPSSamusECB(int kind, int frames) {
    sim_ecb_frames[kind] = frames;
    return sim_ecb[kind];
}
static float SimTable(int kind, int frame) {
    int last = sim_ecb_frames[kind] - 1;
    return last < 0 ? SIM_ECB : sim_ecb[kind][frame < 0 ? 0 : frame > last ? last : frame];
}
/* Her ECB's bottom over her feet this frame: Jump and Pass come in at the
 * animation proc, so their frame is one behind the count; a missile comes in
 * at the input proc, on its frame 0. */
static float SimECB(FighterData *f) {
    if (sim.air_frames < SIM_ECB_LOCK) return 0;
    switch (f->state_id) {
    case ASID_JUMPF: return SimTable(SIM_ECB_JUMP, sim.frame - 1);
    case ASID_PASS: return SimTable(SIM_ECB_PASS, sim.frame - 1);
    case SIM_HOMING: return SimTable(SIM_ECB_HOMING, sim.frame);
    case SIM_SUPER: return SimTable(SIM_ECB_SUPER, sim.frame);
    case ASID_FALL: return SimTable(SIM_ECB_FALL, sim_ecb_frames[SIM_ECB_FALL] > 1 ? sim.frame % (sim_ecb_frames[SIM_ECB_FALL] - 1) : 0);
    }
    return SimTable(SIM_ECB_FALL, 0);
}
/* Leaving the ground: the ECB's bottom at her feet, locked. */
static void SimTakeOff(FighterData *f) {
    sim.air_frames = 0; sim.fastfell = 0; sim.bottom = f->phys.pos.Y; f->flags.is_fastfall = 0;
}
static float SimFloor(float x, int solid_only, int *index) {
    float best = -1000;
    *index = -1;
    for (int i = 0; i < LineCount(); ++i) {
        Vec2 a, b;
        int platform;
        float y;
        if (!FloorLine(i, &a, &b, &platform) || (solid_only && platform) || !LineY(i, x, &y)) continue;
        if (y > best) { best = y; *index = i; }
    }
    return best;
}
static void SimLand(FighterData *f, int line, float y) {
    Vec2 a, b;
    int platform = 0, state = f->state_id;
    int no_impact = (state == SIM_SUPER || state == SIM_HOMING) && f->phys.self_vel.Y > -SIM_NO_IMPACT;
    FloorLine(line, &a, &b, &platform);
    f->phys.pos.Y = y; f->phys.self_vel.Y = 0; f->phys.air_state = 0; f->flags.is_fastfall = 0;
    f->coll_data.ground_index = line;
    if (platform) ++platform_landings; else ++ground_landings;
    if (no_impact) ++no_impact_landings;
    else if (platform) ++lag_platform_landings;
    SimState(f, no_impact ? ASID_WAIT : ASID_LANDING);
}
void TestPSEngineTick(void) {
    FighterData *f = &ft[1];
    int held = f->cpu.held, x = f->cpu.lstickX, y = f->cpu.lstickY;
    int pressed = held & ~sim.held;
    float sx = x / 127.f, sy = y / 127.f, px = sim.x / 127.f, py = sim.y / 127.f;
    sim.x_cross = fabs(sx) >= .8f && fabs(px) < .8f ? 0 : sim.x_cross < 255 ? sim.x_cross + 1 : 255;
    sim.y_cross = sy <= -.66f && py > -.66f ? 0 : sim.y_cross < 255 ? sim.y_cross + 1 : 255;
    sim.held = held; sim.x = x; sim.y = y;
    int state = f->state_id, air = f->phys.air_state;
    ++sim_frames;
    int damage_act = IsDamage(state) && !f->flags.hitstun, fresh_hit = sim.hit_tick;
    sim.hit_tick = 0;
    if (IsDamage(state) && f->flags.hitstun && !fresh_hit && (held || x || y)) ++wrong_moves;
    if (!air) {
        Vec2 a, b;
        int platform = 0;
        FloorLine(f->coll_data.ground_index, &a, &b, &platform);
        if (state == ASID_KNEEBEND) {
            if (sim.frame >= 2) {
                f->phys.self_vel.Y = held & PAD_BUTTON_Y ? SIM_JUMP : SIM_HOP;
                f->phys.air_state = 1; sim.first_air = 1; sim.from_platform = 0;
                SimTakeOff(f);
                SimState(f, ASID_JUMPF);
            }
        } else if (state == ASID_SQUAT) {
            if (sim.squat && --sim.squat == 0) {
                f->phys.air_state = 1; f->phys.self_vel.Y = -.5f; sim.pass_line = f->coll_data.ground_index;
                sim.from_platform = 1; ++drops;
                SimTakeOff(f);
                sim.y_cross = 255;  /* ftCo_Pass: the drop's own down isn't a fresh flick. */
                SimState(f, ASID_PASS);
            } else if (!sim.squat && sy > -.6875f) SimState(f, ASID_WAIT);
        } else if (state == ASID_WAIT || (state == ASID_LANDING && f->TM.state_frame >= 4) || damage_act) {
            if (pressed & PAD_BUTTON_Y) SimState(f, ASID_KNEEBEND);
            else if (pressed & PAD_BUTTON_B) ++wrong_moves;
            else if (sy < -.6875f) {
                SimState(f, ASID_SQUAT);
                sim.squat = platform && sy <= -.66f && sim.y_cross < 6 ? 2 : 0;
            } else if (state == ASID_LANDING && f->TM.state_frame >= 29) SimState(f, ASID_WAIT);
        }
    } else {
        int can_act = state == ASID_JUMPF || state == ASID_FALL || state == ASID_PASS || damage_act;
        if (can_act && (pressed & PAD_BUTTON_B)) {
            if (fabs(sy) >= .55f || fabs(sx) < .6f) ++wrong_moves;
            else {
                if (sx * f->facing_direction < -.2f) f->facing_direction = sx > 0 ? 1 : -1;
                f->phys.self_vel.X /= 2;
                f->flags.is_fastfall = 0;
                SimState(f, sim.x_cross < 3 ? SIM_SUPER : SIM_HOMING);
            }
        } else if (can_act && !damage_act && f->phys.self_vel.Y < 0 && sy <= -.66f && sim.y_cross < 4 &&
                   !f->flags.is_fastfall) {
            f->flags.is_fastfall = 1; sim.fastfell = 1; ++fastfalls;
        }
        state = f->state_id;
        /* Physics: the jump's first frame rises its whole speed. */
        ++sim.air_frames;
        if (state == ASID_JUMPF && sim.first_air) sim.first_air = 0;
        else if (f->flags.is_fastfall) f->phys.self_vel.Y = -SIM_FASTFALL;
        else {
            f->phys.self_vel.Y -= SIM_GRAVITY;
            if (f->phys.self_vel.Y < -SIM_TERMINAL) f->phys.self_vel.Y = -SIM_TERMINAL;
        }
        sim.first_air = 0;
        float before = sim.bottom;
        f->phys.pos.Y += f->phys.self_vel.Y;
        float after = sim.bottom = f->phys.pos.Y + SimECB(f);
        if ((state == SIM_SUPER && sim.frame == 15) || (state == SIM_HOMING && sim.frame == 24)) {
            int line;
            float floor = SimFloor(f->phys.pos.X, 1, &line);
            if (missile_count < 64) missiles[missile_count++] = (SimMissile){
                (f->phys.pos.Y + SIM_RISE - floor) * 1000, f->phys.pos.X * 1000, f->facing_direction,
                state == SIM_SUPER, f->phys.self_vel.Y < 0, sim.from_platform, sim_frames, sim.fastfell };
        }
        /* Land on a floor her ECB's bottom crossed from above, rising or not; a
         * dropped platform lets her through. */
        int best = -1;
        float best_y = -1000;
        for (int i = 0; i < LineCount(); ++i) {
            float line_y;
            if (i == sim.pass_line || !LineY(i, f->phys.pos.X, &line_y)) continue;
            if (before >= line_y && after < line_y && line_y > best_y) { best = i; best_y = line_y; }
        }
        if (best >= 0 && IsDamage(state) && f->flags.hitstun) {
            f->phys.pos.Y = best_y; f->phys.self_vel.Y = 0; f->phys.air_state = 0;
            f->coll_data.ground_index = best; f->state_id = ASID_DAMAGEN2; sim.pass_line = -1;
        } else if (best >= 0) { SimLand(f, best, best_y); sim.pass_line = -1; return; }
        float pass_y;
        if (f->phys.self_vel.Y < 0 && sim.pass_line >= 0 &&
            (!LineY(sim.pass_line, f->phys.pos.X, &pass_y) || after < pass_y - 1))
            sim.pass_line = -1;
        int end = state == SIM_SUPER ? 50 : state == SIM_HOMING ? 60 : state == ASID_JUMPF ? 40 : state == ASID_PASS ? 30 : 0;
        if (end && sim.frame + 1 >= end) { SimState(f, ASID_FALL); return; }
    }
    /* The next frame's animation proc: the hitstun counts down. */
    if (IsDamage(f->state_id)) {
        if (sim.stun > 0 && --sim.stun == 0) f->flags.hitstun = 0;
        if (!f->flags.hitstun && sim.frame + 1 >= 24) { SimState(f, f->phys.air_state ? ASID_FALL : ASID_WAIT); return; }
    }
    ++sim.frame;
    ++f->TM.state_frame;
}
/* A model of Falco for the event's raw inputs, from PlFc.dat's attributes (set
 * in TestPSMatch) and the decomp's rules, written apart from the event's own
 * walk. Each tick is the input proc reading the think's raw inputs, then the
 * physics and landing, then the next frame's animation proc, which the game
 * runs before the next think: jumpsquat's last frame takes off there
 * (ftCo_KneeBend_Anim), and a state entered anywhere counts its first frame
 * there (TM's frame count follows the animation callback). A 5-frame
 * jumpsquat goes into a 1.9 short hop or, with the jump held through it, a
 * 4.1 full hop, whose first airborne frame has no physics unless B on it
 * starts the laser; the stick then adds 0.7 of itself to the ground speed,
 * capped at 1.7. In the air, gravity 0.17 to 3.1, a fastfall (3.5) once
 * falling with the stick flicked down, and drift (0.05 x stick + 0.02 toward
 * 0.83 x stick, air friction 0.02 let go), in the laser too. B in Jump or
 * Fall is the aerial laser: neutral B with the stick under 0.6 sideways and
 * 0.55 up or down, turning to a tilt under 3 frames old (aerial neutral B's
 * turnaround). Start is 5 frames, then 16-frame loops; the first shot is on
 * frame 13 and each loop's 16 later, from where he ended the frame before,
 * 9.3201 over his feet; a fresh B after the first frame loops it once more.
 * He lands when his ECB's bottom (5.2207 over his feet) crosses a floor on
 * the way down, cancelling a shot still to come. On the ground a dash is
 * 1.9 and friction 0.08, doubled above walk speed (1.4); a dash runs off a
 * floor's end, and the rest stop at it. */
#define FALCO_ECB 5.2207f
#define FALCO_AIR 9.3201f
enum { FALCO_LASER_START = 344, FALCO_LASER_LOOP, FALCO_LASER_END };
typedef struct FalcoShot { int y, x, dir, frame, hop, from_line, landed_line; } FalcoShot;
typedef struct FalcoLanding { int line, x, y, frame, hop, platform; } FalcoLanding;
static FalcoShot falco_shots[256];
static FalcoLanding falco_landings[128];
static int falco_shot_count, falco_landing_count, falco_wrong, falco_cancelled, falco_falls, falco_fastfalls, falco_hops;
static struct {
    int held, x, y, x_cross, y_cross, frame, released, first_air, laser, loop_flag, fastfall, tilt_dir, tilt_age, hop, from_line;
    int stun, gravity_delay, hit_tick;
    float vg;
} fs;
/* CPU Vulnerability's model, for Falco and Samus alike. A reflected shot's
 * hit (TestPSHit) puts the CPU in DamageN2 on the ground or DamageAir2 in the
 * air with the hitstun flag and `stun` frames, which each animation proc
 * counts down (ftCo_8008F744), clearing the flag at 0; DamageN2's 24 frames
 * then end in Wait or Fall. No hitlag: the event doesn't count it. Once the
 * flag is clear, the Damage state's IASA is Wait's or Fall's. A landing with
 * the flag set stays in the Damage state on the ground (a small knockback's,
 * ftCommon_8007D7FC). Falco's shine is B with the stick down (0.5 or more)
 * from anything that can act: Start (360, 365 in the air) for 3 frames, so
 * its ground Loop (361) is the shine's 4th frame, the first a jump cancels.
 * Held B keeps the Loop; letting go of B counts as letting go (the shine
 * would end 18 frames later). A fresh jump in the ground Loop is the jump
 * cancel into jumpsquat, and in the air Loop (366) it's a double jump
 * (ftCo_800CB870) if he has one left: of his 2 jumps, a takeoff or a fall off
 * a floor uses 1 and a landing gives them back (ftCommon_8007D5D4 and
 * ftCommon_8007D6A4), a hit that lifts him off the ground leaves him 1 and a
 * hit in the air leaves them as they were. The double jump goes straight up
 * at 4.1 x 0.94 (PlFc's air jump multipliers, ftCo_JumpAerial_Enter_Basic)
 * into JumpAerialF, whose physics run on that frame, and acts as Fall does.
 * Anything else in a shine (a turn, a drop, a jump in the Start or with no
 * double jump, a double jump with the stick tilted) is a wrong move. The air
 * shine stops his fall and halves his speed, holds 4 frames, then falls at
 * 0.0267 a frame, and a landing takes it into the ground Loop
 * (ftFx_SpecialAirLwLoop_AirToGround). */
enum { FALCO_SHINE = 360, FALCO_SHINE_LOOP_STATE, FALCO_AIR_SHINE = 365, FALCO_AIR_SHINE_LOOP };
static int falco_shines, falco_shine_letgo, falco_shine_jumps, falco_air_jumps;
static void FalcoState(FighterData *f, int state) { f->state_id = state; f->TM.state_frame = 0; fs.frame = 0; }
static int FalcoIsPlatform(int line) { Vec2 a, b; int platform = 0; FloorLine(line, &a, &b, &platform); return platform; }
static void FalcoLand(FighterData *f, int line, float y) {
    /* A shot still due in this loop, or a loop asked for, never comes. */
    if (fs.laser && (f->state_id == FALCO_LASER_START || f->state_id == FALCO_LASER_LOOP)) {
        int due = fs.laser <= 5 ? 13 : 13 + 16 * ((fs.laser - 6) / 16);
        if (fs.laser < due || fs.loop_flag) ++falco_cancelled;
    }
    for (int i = 0; i < falco_shot_count; ++i) if (falco_shots[i].hop == fs.hop) falco_shots[i].landed_line = line;
    f->phys.pos.Y = y; f->phys.self_vel.Y = 0; f->phys.air_state = 0; f->coll_data.ground_index = line;
    fs.vg = f->phys.self_vel.X; fs.laser = fs.loop_flag = fs.fastfall = 0; f->jump.jumps_used = 0;
    if (falco_landing_count < 128) falco_landings[falco_landing_count++] = (FalcoLanding){
        line, f->phys.pos.X * 1000, y * 1000, sim_frames, fs.hop, FalcoIsPlatform(line) };
    FalcoState(f, ASID_LANDING);
}
/* The next frame's animation proc: the animation's frame, jumpsquat's takeoff
 * on its fifth (ftCo_KneeBend_Anim into ftCo_Jump_Enter, with the stick the
 * last input proc read), then TM's frame count, which comes after the
 * animation callback, so a state it enters reads 1 at the think. */
static void FalcoAnim(FighterData *f, float sx) {
    ++fs.frame;
    if (IsDamage(f->state_id)) {
        if (fs.stun > 0 && --fs.stun == 0) f->flags.hitstun = 0;
        if (!f->flags.hitstun && fs.frame >= 24) {
            FalcoState(f, f->phys.air_state ? ASID_FALL : ASID_WAIT);
            ++f->TM.state_frame;
            return;
        }
    }
    if ((f->state_id == FALCO_SHINE || f->state_id == FALCO_AIR_SHINE) && fs.frame >= 3) {
        FalcoState(f, f->state_id + 1);
        ++fs.frame;
        ++f->TM.state_frame;
        return;
    }
    if (f->state_id == ASID_KNEEBEND && fs.frame >= 5) {
        float vx = fs.vg + sx * .7f;
        if (vx > 1.7f) vx = 1.7f;
        if (vx < -1.7f) vx = -1.7f;
        f->phys.self_vel.X = vx;
        f->phys.self_vel.Y = fs.released ? 1.9f : 4.1f;
        f->phys.self_vel_ground.X = 0;
        f->phys.air_state = 1; fs.first_air = 1; fs.from_line = f->coll_data.ground_index; ++fs.hop; ++falco_hops;
        f->jump.jumps_used = 1;
        FalcoState(f, sx * f->facing_direction < -.2f ? ASID_JUMPB : ASID_JUMPF);
    }
    ++f->TM.state_frame;
}
static void FalcoTick(FighterData *f) {
    int held = f->cpu.held, x = f->cpu.lstickX, y = f->cpu.lstickY, pressed = held & ~fs.held;
    float sx = x / 127.f, sy = y / 127.f, px = fs.x / 127.f, py = fs.y / 127.f;
    fs.x_cross = fabs(sx) >= .8f && fabs(px) < .8f ? 0 : fs.x_cross < 255 ? fs.x_cross + 1 : 255;
    fs.y_cross = sy <= -.66f && py > -.66f ? 0 : fs.y_cross < 255 ? fs.y_cross + 1 : 255;
    int tilt = fabs(sx) >= .2875f ? (sx > 0 ? 1 : -1) : 0, last_tilt = fabs(px) >= .2875f ? (px > 0 ? 1 : -1) : 0;
    if (tilt && tilt != last_tilt) { fs.tilt_dir = tilt; fs.tilt_age = 0; } else if (fs.tilt_age < 255) ++fs.tilt_age;
    fs.held = held; fs.x = x; fs.y = y;
    float drift = fabs(sx) >= .2875f ? sx : 0;
    int state = f->state_id;
    ++sim_frames;
    int shine_input = (pressed & PAD_BUTTON_B) && sy <= -.5f, fresh_hit = fs.hit_tick;
    fs.hit_tick = 0;
    /* Hitstun: nothing to press. A hit's first tick is the frame it landed on,
     * after that frame's IASA took the think's inputs. */
    if (IsDamage(state) && f->flags.hitstun && !fresh_hit && (held || x || y)) ++falco_wrong;
    if (!f->phys.air_state) {
        int actionable = state == ASID_WAIT || (state == ASID_LANDING && fs.frame >= 4) ||
            (state == ASID_DAMAGEN2 && !f->flags.hitstun);
        if (state == FALCO_SHINE || state == FALCO_SHINE_LOOP_STATE) {
            if (state == FALCO_SHINE_LOOP_STATE && (pressed & PAD_BUTTON_Y)) {
                ++falco_shine_jumps; fs.released = 0; FalcoState(f, ASID_KNEEBEND);
            } else {
                if (!(held & PAD_BUTTON_B)) ++falco_shine_letgo;
                if (state == FALCO_SHINE_LOOP_STATE && (fabs(sx) >= .8f || sy <= -.66f)) ++falco_wrong;
            }
        } else if (actionable && shine_input) {
            ++falco_shines; FalcoState(f, FALCO_SHINE);
        } else if (state == ASID_KNEEBEND) {
            if (!(held & PAD_BUTTON_Y)) fs.released = 1;
        } else if (state == ASID_TURN) {
            if (fabs(sx) >= .8f && (sx > 0 ? 1 : -1) == f->facing_direction) { fs.vg = 1.9f * f->facing_direction; FalcoState(f, ASID_DASH); }
            else if (fs.frame >= 10) FalcoState(f, ASID_WAIT);
        } else if (state == ASID_DASH) {
            if (pressed & PAD_BUTTON_Y) { fs.released = 0; FalcoState(f, ASID_KNEEBEND); }
            else if (pressed & PAD_BUTTON_B) ++falco_wrong;
            else fs.vg = 1.9f * f->facing_direction;
        } else if (actionable) {
            if (pressed & PAD_BUTTON_Y) { fs.released = 0; FalcoState(f, ASID_KNEEBEND); }
            else if (pressed & PAD_BUTTON_B) ++falco_wrong;
            else if (fabs(sx) >= .8f && fs.x_cross < 2) {
                int way = sx > 0 ? 1 : -1;
                if (way == f->facing_direction) { fs.vg = 1.9f * way; FalcoState(f, ASID_DASH); }
                else { f->facing_direction = way; FalcoState(f, ASID_TURN); }
            } else if (state == ASID_LANDING && fs.frame >= 30) FalcoState(f, ASID_WAIT);
        }
        /* Ground friction, doubled above walk speed (1.4), and off a floor's end. */
        if (f->state_id != ASID_DASH) {
            float brake = fabs(fs.vg) > 1.4f ? .16f : .08f;
            if (fabs(fs.vg) <= brake) fs.vg = 0; else fs.vg -= fs.vg > 0 ? brake : -brake;
        }
        if (f->phys.air_state == 0) {
            float ly;
            f->phys.pos.X += fs.vg;
            Vec2 a, b;
            int platform, next = -1;
            /* Past this line's end, a floor line that carries on from it (Battlefield's
             * main floor is three) takes over. */
            for (int i = 0; i < LineCount() && !LineY(f->coll_data.ground_index, f->phys.pos.X, &ly); ++i)
                if (i != f->coll_data.ground_index && LineY(i, f->phys.pos.X, &ly) && fabs(ly - f->phys.pos.Y) < 1) next = i;
            if (next >= 0) f->coll_data.ground_index = next;
            if (LineY(f->coll_data.ground_index, f->phys.pos.X, &ly)) f->phys.pos.Y = ly;
            else if (f->state_id != ASID_DASH && FloorLine(f->coll_data.ground_index, &a, &b, &platform)) {
                /* Only a dash runs off an end; the rest stop at it. */
                f->phys.pos.X = f->phys.pos.X < a.X ? a.X : b.X; fs.vg = 0;
                LineY(f->coll_data.ground_index, f->phys.pos.X, &f->phys.pos.Y);
            } else {
                ++falco_falls;
                f->phys.air_state = 1; f->phys.self_vel.X = fs.vg; f->phys.self_vel.Y = 0; f->jump.jumps_used = 1;
                FalcoState(f, ASID_FALL);
            }
        }
        f->phys.self_vel_ground.X = f->phys.air_state ? 0 : fs.vg;
        if (f->phys.air_state == 0) {
            FalcoAnim(f, sx);
            return;
        }
    }
    /* The air. */
    float before_y = f->phys.pos.Y, before_x = f->phys.pos.X;
    int can_act = state == ASID_JUMPF || state == ASID_JUMPB || state == ASID_FALL ||
        state == ASID_JUMPAERIALF || (state == ASID_DAMAGEAIR2 && !f->flags.hitstun);
    int air_shine = state == FALCO_AIR_SHINE || state == FALCO_AIR_SHINE_LOOP;
    if (can_act && shine_input) {
        ++falco_shines; fs.laser = 0;
        f->phys.self_vel.Y = 0; f->phys.self_vel.X /= 2; fs.gravity_delay = 4;
        FalcoState(f, FALCO_AIR_SHINE);
    } else if (state == FALCO_AIR_SHINE_LOOP && (pressed & (PAD_BUTTON_X | PAD_BUTTON_Y)) &&
               f->jump.jumps_used < f->attr.max_jumps) {
        if (fabs(sx) >= .2875f) ++falco_wrong;
        ++falco_shine_jumps; ++falco_air_jumps; ++f->jump.jumps_used; ++fs.hop; ++falco_hops;
        f->phys.self_vel.X = sx * f->attr.air_jump_h_multiplier;
        f->phys.self_vel.Y = f->attr.jump_v_initial_velocity * f->attr.air_jump_v_multiplier;
        FalcoState(f, ASID_JUMPAERIALF);
    } else if (air_shine) {
        if (!(held & PAD_BUTTON_B)) ++falco_shine_letgo;
        if (pressed & (PAD_BUTTON_X | PAD_BUTTON_Y) || fabs(sx) >= .8f) ++falco_wrong;
    } else if (IsDamage(state) && f->flags.hitstun) {
        /* Hitstun: no input counts. */
    } else if (can_act && (pressed & PAD_BUTTON_B)) {
        if (fabs(sx) >= .6f || fabs(sy) >= .55f) ++falco_wrong;
        else {
            if (fs.tilt_age < 3 && fs.tilt_dir == -f->facing_direction) f->facing_direction = fs.tilt_dir;
            fs.laser = 1; fs.loop_flag = 0;
            FalcoState(f, FALCO_LASER_START);
        }
    } else if (fs.laser) {
        /* The animation decides first, then this frame's B counts toward the next loop. */
        ++fs.laser;
        if (fs.laser == 6) FalcoState(f, FALCO_LASER_LOOP);
        else if (fs.laser > 6 && (fs.laser - 6) % 16 == 0 && f->state_id == FALCO_LASER_LOOP) {
            if (fs.loop_flag) { fs.loop_flag = 0; FalcoState(f, FALCO_LASER_LOOP); }
            else FalcoState(f, FALCO_LASER_END);
        } else if (f->state_id == FALCO_LASER_END && fs.frame >= 8) { fs.laser = 0; FalcoState(f, ASID_FALL); }
        if ((pressed & PAD_BUTTON_B) && (f->state_id == FALCO_LASER_START || f->state_id == FALCO_LASER_LOOP)) fs.loop_flag = 1;
        if (fs.laser >= 13 && (fs.laser - 13) % 16 == 0 && f->state_id == FALCO_LASER_LOOP && falco_shot_count < 256)
            falco_shots[falco_shot_count++] = (FalcoShot){ (before_y + FALCO_AIR) * 1000, before_x * 1000,
                f->facing_direction, sim_frames, fs.hop, fs.from_line, -1 };
    } else if (state == ASID_JUMPF || state == ASID_JUMPB || state == ASID_JUMPAERIALF) {
        if (fs.frame >= 60) FalcoState(f, ASID_FALL);
    }
    /* Physics: the jump's first frame has none (ftCo_Jump_Phys), unless B on it
     * started the laser, whose physics always runs. */
    if (fs.first_air) {
        fs.first_air = 0;
        if (!fs.laser) {
            f->phys.pos.X += f->phys.self_vel.X; f->phys.pos.Y += f->phys.self_vel.Y;
            FalcoAnim(f, sx);
            return;
        }
    }
    /* Then fastfall, gravity and drift. */
    state = f->state_id;
    air_shine = state == FALCO_AIR_SHINE || state == FALCO_AIR_SHINE_LOOP;
    if (IsDamage(state) && f->flags.hitstun) drift = 0;
    if (air_shine) {
        if (fs.gravity_delay > 0) --fs.gravity_delay;
        else if ((f->phys.self_vel.Y -= .0266667f) < -3.1f) f->phys.self_vel.Y = -3.1f;
        drift = 0;
    } else if (!fs.fastfall && f->phys.self_vel.Y < 0 && sy <= -.66f && fs.y_cross < 4 && !IsDamage(state)) { fs.fastfall = 1; ++falco_fastfalls; }
    if (air_shine) ;
    else if (fs.fastfall) f->phys.self_vel.Y = -3.5f;
    else {
        f->phys.self_vel.Y -= .17f;
        if (f->phys.self_vel.Y < -3.1f) f->phys.self_vel.Y = -3.1f;
    }
    float vx = f->phys.self_vel.X;
    if (!drift) vx = fabs(vx) <= .02f ? 0 : vx - (vx > 0 ? .02f : -.02f);
    else {
        float accel = drift * .05f + (drift > 0 ? .02f : -.02f), target = drift * .83f;
        if (vx * accel >= 0) {
            if (accel > 0 && vx + accel > target) { accel = -.02f; if (vx + accel < target) accel = target - vx; }
            else if (accel < 0 && vx + accel < target) { accel = .02f; if (vx + accel > target) accel = target - vx; }
        }
        vx += accel;
    }
    f->phys.self_vel.X = vx;
    f->phys.pos.X += vx;
    f->phys.pos.Y += f->phys.self_vel.Y;
    if (f->phys.self_vel.Y < 0) {
        float bottom_before = before_y + FALCO_ECB, bottom = f->phys.pos.Y + FALCO_ECB, best_y = -1000;
        int best = -1;
        for (int i = 0; i < LineCount(); ++i) {
            float ly;
            if (!LineY(i, f->phys.pos.X, &ly)) continue;
            if (bottom_before >= ly && bottom < ly && ly > best_y) { best = i; best_y = ly; }
        }
        if (best >= 0 && (air_shine || (IsDamage(state) && f->flags.hitstun))) {
            f->phys.pos.Y = best_y; f->phys.self_vel.Y = 0; f->phys.air_state = 0; f->coll_data.ground_index = best;
            fs.vg = f->phys.self_vel.X; fs.laser = fs.loop_flag = fs.fastfall = 0; f->jump.jumps_used = 0;
            if (air_shine) { f->state_id = FALCO_SHINE_LOOP_STATE; }
            else f->state_id = ASID_DAMAGEN2;
        } else if (best >= 0) FalcoLand(f, best, best_y);
    }
    FalcoAnim(f, sx);
}
int TestPSFalcoShot(int index, int key) {
    if (index >= falco_shot_count) return -99999;
    FalcoShot *s = &falco_shots[index];
    return (int[]){ s->y, s->x, s->dir, s->frame, s->hop, s->from_line, s->landed_line }[key];
}
int TestPSFalcoLanding(int index, int key) {
    if (index >= falco_landing_count) return -99999;
    FalcoLanding *l = &falco_landings[index];
    return (int[]){ l->line, l->x, l->y, l->frame, l->hop, l->platform }[key];
}
int TestPSFalco(int key) {
    switch (key) {
    case 0: return falco_shot_count;
    case 1: return falco_landing_count;
    case 2: return falco_wrong;
    case 3: return falco_cancelled;
    case 4: return falco_falls;
    case 5: return falco_fastfalls;
    case 6: return falco_hops;
    case 7: return position_code;
    case 8: return hop.active;
    case 9: return combos_ready;
    case 10: return ft[1].facing_direction;
    }
    return 0;
}
int TestPSLevelHeight(int level) { return level_heights[level] * 1000; }
int TestPSCombo(int combo, int key) {
    LaserCombo *c = &combos[combo];
    return key == 0 ? c->shots : key == 1 ? c->press : key == 2 ? c->fastfall : c->heights[key - 3] * 1000;
}
/* Stand you on line `line` at x (thousandths). */
void TestPSPlacePlayer(int x, int line) {
    float y = 0;
    LineY(line, x / 1000.f, &y);
    ft[0].phys.pos = (Vec3){ x / 1000.f, y, 0 }; ft[0].phys.air_state = 0; ft[0].coll_data.ground_index = line;
    ft[0].state_id = ASID_WAIT;
}
/* A press on a main menu row, as the menu gives it to the row hooks. */
int TestPSRowInput(int row, int buttons) { return Menu_Main.row_hooks->input(0, &Options_Main[row], buttons); }
void TestPSSetRow(int row, int value) {
    Options_Main[row].val_prev = Options_Main[row].val;
    Options_Main[row].val = value;
    if (Options_Main[row].OnChange) Options_Main[row].OnChange(0, value);
    Event_Update();
}

/* One frame: the engine, then the event's think and update. */
void TestPSRun(int frames) {
    for (int i = 0; i < frames; ++i) {
        if (vars.game_timer) { if (ft[1].kind == FTKIND_FALCO) FalcoTick(&ft[1]); else TestPSEngineTick(); }
        ++vars.game_timer;
        ++stc_match->time_frames;
        Event_Think(&menu_object);
        Event_Update();
    }
}
/* A fresh match with this CPU on the current stage, as the restart would load it. */
void TestPSMatch(int samus) {
    ft[1].kind = samus ? FTKIND_SAMUS : FTKIND_FALCO;
    ft[1].attr.gravity = samus ? SIM_GRAVITY : .17f;
    ft[1].attr.terminal_velocity = samus ? SIM_TERMINAL : 3.1f;
    /* PlFc.dat's (docs/POWERSHIELD-TRAINING.md). */
    ft[1].attr.hop_v_initial_velocity = 1.9f; ft[1].attr.jump_v_initial_velocity = 4.1f;
    ft[1].attr.fastfall_velocity = 3.5f; ft[1].attr.jump_h_initial_velocity = .7f;
    ft[1].attr.jump_h_max_velocity = 1.7f; ft[1].attr.ground_to_air_jump_momentum_multiplier = 1;
    ft[1].attr.aerial_drift_stick_mult = .05f; ft[1].attr.aerial_drift_base = .02f;
    ft[1].attr.aerial_drift_max = .83f; ft[1].attr.aerial_friction = .02f;
    ft[1].attr.jump_startup_time = 5; ft[1].attr.ground_friction = .08f; ft[1].attr.walk_maximum_velocity = 1.4f;
    ft[1].attr.air_jump_v_multiplier = ft[1].attr.air_jump_h_multiplier = .94f; ft[1].attr.max_jumps = 2;
    ft[1].jump.jumps_used = 0;
    if (samus) {  /* PlSs.dat's, for the event's platform cancel. */
        ft[1].attr.hop_v_initial_velocity = SIM_HOP; ft[1].attr.jump_v_initial_velocity = SIM_JUMP;
        ft[1].attr.fastfall_velocity = SIM_FASTFALL; ft[1].attr.jump_startup_time = 3;
    }
    ft[1].flags.is_fastfall = 0;
    memset(&fs, 0, sizeof(fs)); fs.x_cross = fs.y_cross = 255;
    falco_shot_count = falco_landing_count = falco_wrong = falco_cancelled = falco_falls = falco_fastfalls = falco_hops = 0;
    falco_shines = falco_shine_letgo = falco_shine_jumps = falco_air_jumps = 0; hud_damage = -1; hud_calls = 0;
    gobj_lists[MATCHPLINK_ITEM] = 0; ft[1].flags.hitstun = 0; ft[1].dmg.percent = 0;
    for (int i = 0; i < 2; ++i) {
        ft[i].phys.pos = (Vec3){i ? 30 : -30, 10, 0}; ft[i].phys.self_vel = (Vec3){0};
        ft[i].phys.air_state = 0; ft[i].state_id = ASID_WAIT; ft[i].facing_direction = i ? -1 : 1;
        ft[i].coll_data.ground_index = -1;
    }
    memset(&sim, 0, sizeof(sim)); sim.x_cross = sim.y_cross = 255; sim.pass_line = -1;
    missile_count = wrong_moves = fastfalls = platform_landings = drops = ground_landings = sim_frames = 0;
    no_impact_landings = lag_platform_landings = 0;
    saves = loads = 0; vars.game_timer = 0; restarted = -1; restart_cpu = -2;
    text_count = rows[0] = rows[1] = 0;
    Event_Init(&event); Event_Update();
}
void TestPSSetPreference(int index, int value) { preferences[index] = value; }
void TestPSRandom(int count, int a, int b, int c, int d) {
    rng_values[0] = a; rng_values[1] = b; rng_values[2] = c; rng_values[3] = d;
    rng_count = count; rng_next = 0;
}
/* Draws past the first four, for a longer repeating list. */
void TestPSRandomValue(int index, int value) { rng_values[index] = value; }
int TestPSMissile(int index, int key) {
    if (index >= missile_count) return -99999;
    SimMissile *m = &missiles[index];
    return (int[]){m->height, m->x, m->dir, m->smash, m->descending, m->from_platform, m->frame, m->fastfall}[key];
}
/* The event's ECB tables (kind: SIM_ECB_JUMP, _HOMING or _SUPER), thousandths, or -1 past the end. */
int TestPSEventECB(int kind, int frame) {
    const float *table = kind == SIM_ECB_JUMP ? samus_ecb_jump : kind == SIM_ECB_HOMING ? samus_ecb_homing : samus_ecb_super;
    int count = kind == SIM_ECB_JUMP ? countof(samus_ecb_jump) : kind == SIM_ECB_HOMING ? countof(samus_ecb_homing) :
        countof(samus_ecb_super);
    return frame < count ? (int)(table[frame] * 1000 + .5f) : -1;
}
/* The event's rise for a platform `height` thousandths over her floor, moving
 * `rise` thousandths a frame: 0 for none, else 1 << 24 | full hop << 16 |
 * homing << 8 | the airborne think it presses on. */
int TestPSSamusRise(int height, int rise) {
    SamusRise plan;
    if (!PlanSamusRise(&ft[1], height / 1000.f, rise / 1000.f, &plan)) return 0;
    return 1 << 24 | plan.full_hop << 16 | plan.homing << 8 | plan.press;
}
/* The platform the event's rise plans with over x: its height over the floor
 * (key 0) or how fast it's moving (1), thousandths, or -1 for none. */
int TestPSPlatformAbove(int x, int key) {
    float height, rise;
    if (!PlatformAbove(x / 1000.f, &height, &rise)) return -1;
    float value = (key ? rise : height) * 1000;
    return (int)(value + (value < 0 ? -.5f : .5f));
}
/* Whether the event's walk cancels: a hop (full or short), the missile, the think. */
int TestPSSamusCancels(int full_hop, int homing, int press, int height, int rise) {
    FighterData *f = &ft[1];
    float v0 = full_hop ? f->attr.jump_v_initial_velocity : f->attr.hop_v_initial_velocity;
    return SamusCancels(f, v0, homing, press, height / 1000.f, rise / 1000.f);
}
int TestPSSim(int key) {
    switch (key) {
    case 0: return missile_count;
    case 1: return wrong_moves;
    case 2: return fastfalls;
    case 3: return platform_landings;
    case 4: return drops;
    case 5: return ground_landings;
    case 6: return ft[1].phys.pos.X * 1000;
    case 7: return ft[1].phys.pos.Y * 1000;
    case 8: return ft[0].phys.pos.X * 1000;
    case 9: return ft[0].phys.pos.Y * 1000;
    case 10: return ft[0].facing_direction;
    case 11: return ft[1].facing_direction;
    case 12: return restarted;
    case 13: return ft[1].state_id;
    case 14: return ft[1].cpu.held | (u8)ft[1].cpu.lstickX << 8 | (u8)ft[1].cpu.lstickY << 16;
    case 15: return saves;
    case 16: return last_load_flags;
    case 17: return ft[1].coll_data.ground_index;
    case 18: return contact_cb != 0;
    case 19: return suppression ? *suppression : -1;
    case 20: return no_impact_landings;
    case 21: return lag_platform_landings;
    }
    return 0;
}
/* Menu rows: their kind, gating, values and labels. */
int TestPSRow(int row, int key) {
    EventOption *o = &Options_Main[row];
    switch (key) {
    case 0: return o->disable;
    case 1: return o->val;
    case 2: return (unsigned)o->name;
    case 3: return (unsigned)o->values;
    case 4: return o->value_num;
    case 5: return o->kind == OPTKIND_MENU ? (unsigned)o->menu : 0;
    case 6: return (unsigned)o->desc[0];
    case 7: return (unsigned)o->desc[1];
    case 8: return (unsigned)o->desc[2];
    }
    return 0;
}
unsigned TestPSRowValue(int row, int value) { return (unsigned)Options_Main[row].values[value]; }
int TestPSPrefRow(int index) { return preference_rows[index]; }
int TestPSSwap(int key) {
    switch (key) {
    case 0: return FighterSwap_Options[1].value_num;
    case 1: return (unsigned)FighterSwap_Options[1].values[0];
    case 2: return (unsigned)FighterSwap_Options[1].values[1];
    case 3: return FighterSwap_Options[1].disable;
    case 4: return FighterSwap_Options[0].disable;
    case 5: return (unsigned)&StageSwap_Menu;
    case 6: return (unsigned)&Menu_Characters;
    case 7: { int mask = 0; for (int i = 0; i < STAGE_SWAP_COUNT; ++i) mask |= StageSwap_Options[i].disable << i; return mask; }
    case 8: return restart_cpu;
    case 9: return FighterSwap_Options[1].val;
    }
    return 0;
}
/* Pick a CPU on the CPU Character row, then press A. */
int TestPSSwapCPU(int index) {
    FighterSwap_Options[1].val = index;
    FighterSwap_Options[1].OnChange(0, index);
    return FighterSwap_RowHooks.input(0, &FighterSwap_Options[1], HSD_BUTTON_A);
}
void TestPSStageSwap(int row) { StageSwap_Options[row].OnSelect(0); }

void TestPSInit(void) {
    *event_vars_ptr_loc = &vars;
    vars.event_gobj = &event; vars.menu_gobj = &menu_object; vars.settings = &settings_api;
    vars.set_powershield_observer = Observe; vars.set_osd_suppression = Suppress; vars.set_timing_overlay = Overlay;
    vars.Savestate_Save_v1 = Save; vars.Savestate_Load_v1 = Load;
    vars.restart_on_stage = RestartStage; vars.restart_on_fighters = RestartFighters;
    vars.GFX_Start = GFXStart;
    event.userdata = &data; menu_object.userdata = &menu_data;
    *stc_colldata = &test_stage; *stc_collline = test_lines; *stc_collvert = test_vertices;
    for (int i = 0; i < 3; ++i) {
        fighter[i].userdata = &ft[i]; fighter[i].hsd_object = &joint[i];
        ft[i].fighter = &fighter[i]; ft[i].ply = i == 2 ? 0 : i; ft[i].flags.ms = i == 2;
        ft[i].camera_subject = &camera[i]; ft[i].state_id = ASID_WAIT;
    }
    ft[1].kind = FTKIND_FALCO;
    *stc_ftcommon = (ftCommonData *)common_data;
    *stc_gobj_lookup = gobj_lists;
    Event_Init(&event); Event_Update();
}
/* The CPU's kind and jump attributes (x 10000), as its fighter data has them. */
void TestPSCPUJumps(int kind, int hop_v, int jump_v, int air_jump_mult, int gravity, int terminal) {
    FighterData *f = &ft[1];
    f->kind = kind;
    f->attr.hop_v_initial_velocity = hop_v / 10000.f;
    f->attr.jump_v_initial_velocity = jump_v / 10000.f;
    f->attr.air_jump_v_multiplier = air_jump_mult / 10000.f;
    f->attr.gravity = gravity / 10000.f;
    f->attr.terminal_velocity = terminal / 10000.f;
}
// Run the lines' GX link; returns how many batches it started.
int TestPSDrawLines(int pass) {
    draws = 0;
    if (lines_draw) lines_draw(&lines_gobj, pass);
    return draws;
}
int TestPSDrawInfo(int draw, int key) { return draw < DRAWS ? draw_info[draw][key] : -1; }
void TestPSBlast(int left, int right) { blast_left = left / 1000.f; blast_right = right / 1000.f; }
int TestPSLines(int key) {
    switch (key) {
    case 0: return lines_link;
    case 1: return lines_gx_priority;
    case 2: return lines_gobjs;
    case 3: return lines_draw == DrawCPULines;
    case 4: return cpu_lines.kind;
    case 5: return cpu_lines.hops[0] * 10000;
    case 6: return cpu_lines.hops[1] * 10000;
    case 7: return OPT_CPU_LINES;
    }
    return -1;
}
void TestPSReenter(void) { text_count = rows[0] = rows[1] = 0; TestPSInit(); }
void TestPSContact(int kind, int frame, int reason, int slot, int damage) { contact_cb(&ft[slot], kind, frame, reason, damage); Event_Update(); }
void TestPSTiming(int phase, int next) { timing_cb(&ft[0], phase, next); Event_Update(); }
void TestPSSample(int tick, int state, int stun, int frozen) {
    stc_match->time_frames = tick; ft[0].state_id = state;
    float remaining = stun; memcpy(&ft[0].state_var.state_var1, &remaining, 4);
    ft[0].flags.hitstun = stun > 0; ft[0].flags.hitlag = frozen; ft[0].flags.freeze = frozen;
}
/* index is a saved preference (TM_PS_*), changed on its menu row. */
void TestPSChoice(unsigned index, int value) {
    unsigned row = preference_rows[index];
    Options_Main[row].val = value;
    if (Options_Main[row].OnChange) Options_Main[row].OnChange(0, value);
    else if (Options_Main[row].OnSelect) Options_Main[row].OnSelect(0);
    Event_Update();
}
void TestPSPause(int value) { paused = value ? 2 : 0; menu_data.mode = value; Event_Update(); }
void TestPSRestore(void) { clear_cb(); Event_Update(); }
void TestPSYoshi(void) { ft[0].kind = FTKIND_YOSHI; }
void TestPSLightShield(int hundredths) { ft[0].shield.lightshield_amt = hundredths / 100.f; }
void TestPSAnimation(int frame_tenths, int rate_tenths, int end_tenths) {
    ft[0].state.frame = frame_tenths / 10.f;
    ft[0].state.rate = rate_tenths / 10.f;
    animation_end = end_tenths / 10.f;
}
void TestPSExit(void) { Exit(0); }
/* Powershield Bubble. A joint's world matrix: `scale` (thousandths) turned
 * `turn` quarter turns about z, then moved to (x, y, z) (thousandths). which
 * is 0 for the body, 1 the shield bone, 2 another reflector's bone. */
void TestPSBubbleJoint(int which, int scale, int turn, int x, int y, int z) {
    JOBJ *joint = which == 0 ? &bubble_body : which == 1 ? &bubble_bone : &bubble_other;
    float s = scale / 1000.f, c = turn & 1 ? 0 : turn & 2 ? -s : s, n = turn & 1 ? (turn & 2 ? -s : s) : 0;
    memset(joint->rotMtx, 0, sizeof(Mtx));
    joint->rotMtx[0][0] = c; joint->rotMtx[0][1] = -n; joint->rotMtx[1][0] = n; joint->rotMtx[1][1] = c;
    joint->rotMtx[2][2] = s;
    joint->rotMtx[0][3] = x / 1000.f; joint->rotMtx[1][3] = y / 1000.f; joint->rotMtx[2][3] = z / 1000.f;
}
void TestPSBubbleModel(int model) {
    FighterData *f = &ft[0];
    f->ftData = model ? &bubble_ftdata : 0;
    f->bones = bubble_bones;
    bubble_ftdata.modelLookup = bubble_lookup;
    bubble_lookup[0x11] = 5;
    bubble_bones[5].joint = &bubble_bone; bubble_bones[6].joint = &bubble_other;
    bubble_bone.parent = &bubble_body; bubble_other.parent = &bubble_body;
}
/* Your state, whether you're in the air and your shield (hundredths of its
 * health, and its size in thousandths). */
void TestPSBubbleYou(int state, int air, int health, int size) {
    FighterData *f = &ft[0];
    f->state_id = state; f->phys.air_state = air;
    f->shield.health = health / 100.f; f->attr.initial_shield_size = size / 1000.f;
}
/* Your reflector: which bone it's on (0 none, 1 the shield bone, 2 another),
 * its offset and size (thousandths). */
void TestPSBubbleReflector(int reflector, int ox, int oy, int oz, int mult) {
    FighterData *f = &ft[0];
    f->flags.reflect_enable = reflector != 0;
    f->reflect_bubble.bone = reflector == 1 ? &bubble_bone : reflector == 2 ? &bubble_other : 0;
    f->reflect_bubble.offset = (Vec3){ox / 1000.f, oy / 1000.f, oz / 1000.f};
    f->reflect_bubble.size_mult = mult / 1000.f;
}
void TestPSKind(int kind) { ft[0].kind = kind; }
/* Run the bubble's GX link; returns how many batches it started. */
int TestPSDrawBubble(int pass) {
    draws = 0;
    if (bubble_draw) bubble_draw(&lines_gobj, pass);
    return draws;
}
int TestPSBubble(int key) {
    switch (key) {
    case 0: return bubble_link;
    case 1: return bubble_gx_priority;
    case 2: return bubble_links;
    case 3: return OPT_BUBBLE;
    case 4: return TM_PS_BUBBLE;
    case 5: return ASID_GUARDON;
    case 6: return ASID_GUARDREFLECT;
    case 7: return ASID_WAIT;
    case 8: return FTKIND_YOSHI;
    case 9: return PS_BUBBLE_GX_LINK;
    }
    return -1;
}
int TestPSEscape(int which) { return (int[]){ASID_ESCAPEF, ASID_ESCAPEB, ASID_ESCAPE}[which]; }
int TestPSDelay(int low, int high) {
    Options_Main[OPT_FIRE_DELAY_RANDOM_MIN].val = low;
    Options_Main[OPT_FIRE_DELAY_RANDOM_MAX].val = high;
    GetRandomLaserDelay(); return rng_bound;
}
int TestPSInfo(unsigned field) {
    switch (field) {
    case 0: return data.readouts.act_frame;
    case 1: return data.readouts.act_kind;
    case 2: return overlay_color;
    case 3: return data.readouts.opportunities;
    case 4: return text[0].hidden;
    case 5: return text[1].hidden;
    case 6: return suppression ? *suppression : -1;
    case 7: return text_colors[0][1];
    case 8: return text_colors[1][1];
    case 9: return data.readouts.ps_valid;
    case 10: return contact_cb != 0;
    case 11: return saved;
    case 12: return ended;
    case 13: return text_count;
    case 14: return result[1];
    case 15: return (unsigned)&Options_Main;
    case 16: return (unsigned)&help_menu;
    case 17: return (unsigned)&ft[0];
    case 18: return (unsigned)common_data;
    case 19: return second[0];
    case 20: return Options_Main[OPT_STRICT].val;
    case 21: return Options_Main[OPT_STRICT].val_prev;
    case 22: return strict_flag;
    case 23: return strict_writes;
    case 24: return OPT_STRICT;
    }
    return 0;
}
unsigned TestPSLabel(unsigned which, unsigned row, unsigned index) { return labels[which][row][index]; }
unsigned TestPSPreference(unsigned index) { return preferences[index]; }
/* The saved Strict Powershield OSD, as the next Event_Init reads it. */
void TestPSSavedStrict(int value) { strict_flag = value; }

/* CPU Vulnerability. A reflected shot's hit on the CPU, between thinks:
 * `stun` frames of hitstun, moving (vx, vy) thousandths, `lift` thousandths
 * up in the air (0 on the ground). */
void TestPSHit(int stun, int vx, int vy, int lift) {
    FighterData *f = &ft[1];
    f->flags.hitstun = 1; fs.stun = sim.stun = stun; fs.hit_tick = sim.hit_tick = 1; fs.laser = fs.loop_flag = fs.fastfall = 0;
    if (lift) {
        if (!f->phys.air_state) f->jump.jumps_used = 1;  /* Lifted off the ground (ftCommon_8007D5D4). */
        f->phys.pos.Y += lift / 1000.f; f->phys.air_state = 1;
        f->phys.self_vel.X = vx / 1000.f; f->phys.self_vel.Y = vy / 1000.f;
        f->state_id = ASID_DAMAGEAIR2; f->flags.is_fastfall = 0;
        /* Samus's model: an unlocked ECB where the hit put her. */
        sim.air_frames = SIM_ECB_LOCK; sim.bottom = f->phys.pos.Y + SimTable(SIM_ECB_FALL, 0);
    } else {
        fs.vg = vx / 1000.f; f->state_id = ASID_DAMAGEN2;
    }
    f->TM.state_frame = 0; fs.frame = sim.frame = 0;
}
/* Shot `slot` in the item list (live), Falco's laser (kind 0), Samus's missile
 * (1) or another item (2), owned by fighter `owner` (-1: none). */
void TestPSShot(int slot, int live, int kind, int owner) {
    GOBJ **link = &gobj_lists[MATCHPLINK_ITEM];
    while (*link && *link != &shot_items[slot]) link = &(*link)->next;
    if (*link) *link = shot_items[slot].next;
    if (!live) return;
    shot_items[slot].userdata = &shot_data[slot]; shot_items[slot].next = gobj_lists[MATCHPLINK_ITEM];
    gobj_lists[MATCHPLINK_ITEM] = &shot_items[slot];
    shot_data[slot].kind = kind == 0 ? ITEM_FALCOLASER : kind == 1 ? ITEM_SAMUSMISSILE : ITEM_FOXLASER;
    shot_data[slot].fighter_gobj = owner >= 0 ? &fighter[owner] : 0;
}
void TestPSPercent(int tenths) { ft[1].dmg.percent = tenths / 10.f; }
int TestPSVuln(int key) {
    switch (key) {
    case 0: return ft[1].flags.no_reaction_always;
    case 1: return vuln.hit;
    case 2: return vuln.shot_count;
    case 3: return hud_damage;
    case 4: return hud_calls;
    case 5: return ft[1].dmg.percent * 10;
    case 6: return falco_shines;
    case 7: return falco_shine_letgo;
    case 8: return falco_shine_jumps;
    case 9: return ft[1].flags.hitstun;
    case 10: return OPT_CPU_VULN;
    case 11: return ft[1].phys.air_state;
    case 12: return ASID_DAMAGEN2;
    case 13: return ASID_DAMAGEAIR2;
    case 14: return ASID_KNEEBEND;
    case 15: return ASID_LANDING;
    case 16: return ASID_WAIT;
    case 17: return ft[1].jump.jumps_used;
    case 18: return ASID_JUMPAERIALF;
    case 19: return ft[1].phys.self_vel.Y * 1000;
    case 20: return falco_air_jumps;
    case 21: return falco_fastfalls;
    }
    return 0;
}
/* Falco's jumps used, and which way he faces, as a hit might leave them. */
void TestPSFalcoJumps(int used) { ft[1].jump.jumps_used = used; }
void TestPSFalcoFacing(int dir) { ft[1].facing_direction = dir; }
