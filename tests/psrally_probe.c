/* Production Powershield Powershielded Laser with fixtures at the
 * engine boundary: a model of the laser's frame, the CPU's Wait IASA and the
 * hit check against its reflect and shield bubbles. */
#include "../src/psrally.c"
#include <stdarg.h>
static EventVars vars;
static GOBJ event, fighter[2], menu_object, items[4];
static FighterData ft[2];
static JOBJ joint[2], shield_bone[2], body_bone[2];
static FighterBone bones[2][100];
static ftData ft_data[2];
static u8 lookup[2][0x20];
static CmSubject camera[2];
static RallyData data;
static MenuData menu_data;
static Text text[2];
static ItemData item_data[4];
static GOBJ *gobj_lists[32];
static ftCommonData common;
static int paused, text_count, rows[2], saved, ended, overlay_color, restart_hmn = -2, restart_cpu = -2;
static int iasa_calls, sleeps, rebirths;
static u32 text_colors[2][3];
static char labels[2][3][80];
static const s16 *suppression;
static void (*contact_cb)(FighterData *, int, int, int, int);
static void (*timing_cb)(FighterData *, int, int);
static void (*clear_cb)(void);
/* The settings the powershield events share, the only ones this event reads:
 * Strict Powershield OSD, the global flags word's bit, and Powershield Bubble,
 * Powershield Training's saved row. */
static unsigned strict_flag, strict_writes, bubble_saved = TM_PS_BUBBLE_DEFAULT, bubble_writes, other_settings;
static u32 Read(unsigned field, unsigned index) {
    if (field == TM_SETTING_FLAG && index == TM_FLAG_STRICT_POWERSHIELD_OSD) return strict_flag;
    if (field == TM_SETTING_POWERSHIELD && index == TM_PS_BUBBLE) return bubble_saved;
    ++other_settings; return 0;
}
static void Write(unsigned field, unsigned index, u32 value) {
    if (field == TM_SETTING_FLAG && index == TM_FLAG_STRICT_POWERSHIELD_OSD) { strict_flag = value; ++strict_writes; }
    else if (field == TM_SETTING_POWERSHIELD && index == TM_PS_BUBBLE) { bubble_saved = value; ++bubble_writes; }
    else ++other_settings;
}
static const TMSettingsAPI settings_api = {Read, Write, 0};
void memset(void *to, int value, int size) { u8 *p = to; while (size--) *p++ = value; }
void memcpy(void *to, const void *from, int size) { u8 *d = to; const u8 *s = from; while (size--) *d++ = *s++; }
float sqrtf(float x) {
    if (x <= 0) return 0;
    float r = x > 1 ? x : 1;
    for (int i = 0; i < 40; ++i) r = .5f * (r + x / r);
    return r;
}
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
static int RestartFighters(int hmn, int hmn_costume, int cpu, int cpu_costume) { restart_hmn = hmn; restart_cpu = cpu; return 1; }
GOBJ *Fighter_GetGObj(int ply) { return &fighter[ply]; }
void Fighter_ZeroCPUInputs(FighterData *f) { memset(&f->cpu, 0, sizeof(f->cpu)); }
void Fighter_EnterSleep(GOBJ *object, int sub) { ((FighterData *)object->userdata)->state_id = ASID_SLEEP; ++sleeps; }
void Fighter_EnterRebirth(GOBJ *object) {
    FighterData *f = object->userdata;
    f->state_id = ASID_REBIRTH; f->flags.dead = 0; ++rebirths;
}
void Fighter_EnterWait(GOBJ *object) { ((FighterData *)object->userdata)->state_id = ASID_WAIT; }
void Fighter_SetGrounded(FighterData *f) { f->phys.air_state = 0; }
void Fighter_SetPosition(int ply, int sub, Vec3 *position) { }
void Fighter_UpdateCameraBox(GOBJ *object) { }
void Fighter_SetAllHurtboxState(GOBJ *object, int kind) { }
void JOBJ_SetMtxDirtySub(JOBJ *object) { }
/* As lb_8000B1CC: the joint's world matrix times the offset (none is 0). */
int JOBJ_GetWorldPosition(JOBJ *source, Vec3 *add, Vec3 *dest) {
    Vec3 v = add ? *add : (Vec3){0, 0, 0};
    float (*m)[4] = source->rotMtx;
    *dest = (Vec3){m[0][0] * v.X + m[0][1] * v.Y + m[0][2] * v.Z + m[0][3],
                   m[1][0] * v.X + m[1][1] * v.Y + m[1][2] * v.Z + m[1][3],
                   m[2][0] * v.X + m[2][1] * v.Y + m[2][2] * v.Z + m[2][3]};
    return 0;
}
/* The series, folded into a quarter turn, as powershield_probe.c's. */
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
/* Powershield Bubble's GX link, how many Event_Init has added, and the
 * batches its draw starts (shape, count, width, no depth). */
static GOBJ bubble_gobj;
static void (*bubble_draw)(GOBJ *gobj, int pass);
static int bubble_link, bubble_priority, bubble_links, batch_count, batches[4][4];
GOBJ *GObj_Create(int entity_class, int p_link, int p_priority) { return &bubble_gobj; }
void GObj_AddGXLink(GOBJ *gobj, void *cb, int gx_link, int gx_pri) {
    bubble_draw = cb; bubble_link = gx_link; bubble_priority = gx_pri; ++bubble_links;
}
static void DrawStart(u16 count, GFX_Params params) {
    if (batch_count < 4) {
        int *b = batches[batch_count];
        b[0] = params.shape; b[1] = count; b[2] = params.size; b[3] = params.no_depth;
    }
    ++batch_count;
}
void EnvironmentCollision_WaitLanding(GOBJ *object) { }
void Match_CorrectCamera(void) { }
void Match_EndVS(void) { ended = 1; }
void Memcard_SaveIfChanged(void) { ++saved; }
void __assert(const char *file, int line, const char *message) { }
int Pause_CheckStatus(int arg) { return paused; }
int SFX_PlayCommon(int sfx) { return 0; }
static int cpu_kind = CKIND_MARTH;
int Fighter_GetExternalID(int ply) { return ply ? cpu_kind : CKIND_FALCO; }
int Fighter_GetCostumeID(int ply) { return 0; }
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
    unsigned i = 0;
    for (; source[i] && i < 79; ++i) labels[which][row][i] = source[i];
    labels[which][row][i] = 0;
    va_end(args);
}

/* Final Destination's floor, one live line. */
static CollDataStage test_stage;
static CollLine test_lines[4];
static CollLineDesc test_descriptors[4];
static CollVert test_vertices[8];
int Stage_GetExternalID(void) { return GRKINDEXT_FD; }
int GrColl_CheckIfLineEnabled(int line) { return 1; }
int GrColl_RaycastGround(Vec3 *pos, int *line, int *kind, Vec3 *normal,
    int a, int b, int c, void *cb, float x, float y, float x2, float y2, float e) {
    *pos = (Vec3){x, 0, 0}; *line = -1; return 1;
}
static void AddFloor(void) {
    test_stage.line_num = 1; test_stage.vert_num = 2;
    test_lines[0].desc = &test_descriptors[0];
    test_descriptors[0].vert_prev = 0; test_descriptors[0].vert_next = 1;
    test_descriptors[0].is_floor = 1;
    test_vertices[0].pos_curr = (Vec2){-FD_EDGE, 0};
    test_vertices[1].pos_curr = (Vec2){FD_EDGE, 0};
}

/* The CPU's Wait IASA, as ftCo_80091A4C reads it: a fresh L/R press with the
 * analog trigger timer under PlCo's 2-frame window enters GuardReflect, whose
 * reflector lasts this frame's hit check and the next. */
static int reflect_frames;
static int WaitIASA(GOBJ *object) {
    FighterData *f = object->userdata;
    ++iasa_calls;
    if (f->state_id == ASID_WAIT && (f->input.down & (PAD_TRIGGER_R | PAD_TRIGGER_L)) &&
        (u8)f->input.timer_trigger_analog < 2) {
        f->state_id = ASID_GUARDREFLECT;
        reflect_frames = 2;
        return 1;
    }
    return 0;
}

/* The model: the body joint where the CPU stands in Wait; the shield pose
 * puts the reflector pose_dx (toward its facing), pose_dy from it. */
static float scale = 1.15f, shield_size = 11.75f, body_y = 11.33f, pose_dx, pose_dy;
static void PoseCPU(void) {
    body_bone[1].rotMtx[0][0] = scale; body_bone[1].rotMtx[1][1] = scale; body_bone[1].rotMtx[2][2] = scale;
    body_bone[1].rotMtx[0][3] = ft[1].phys.pos.X; body_bone[1].rotMtx[1][3] = ft[1].phys.pos.Y + body_y;
}
static Vec2 GuardCenter(void) {
    return (Vec2){ft[1].phys.pos.X + pose_dx * ft[1].facing_direction, ft[1].phys.pos.Y + body_y + pose_dy};
}
/* How far a point is from the segment a..b. */
static float SegmentDistance(Vec2 a, Vec2 b, Vec2 c) {
    float abx = b.X - a.X, aby = b.Y - a.Y, acx = c.X - a.X, acy = c.Y - a.Y;
    float len = abx * abx + aby * aby, t = len > 0 ? (acx * abx + acy * aby) / len : 0;
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    float dx = a.X + t * abx - c.X, dy = a.Y + t * aby - c.Y;
    return sqrtf(dx * dx + dy * dy);
}

/* Outcome of the shot: 0 none yet, 1 reflected, 2 shield hit, 3 hit the CPU. */
enum { SHOT_NONE, SHOT_REFLECTED, SHOT_SHIELD, SHOT_HURT };
static int outcome, outcome_frame, frame, press_frame, presses, guard_off;
static int hitlag[4];
#define HURT_RADIUS 5.f
/* One frame after the event's think: each item's physics moves it its
 * velocity unless it's in hitlag; its hitbox update places a new hitbox
 * (state 1) there, a lone spot, and sweeps a placed one (2, then 3) from
 * where it was (pos_prev to pos); the reflector's position goes stale
 * (Phys); then the hit check: reflector, then shield, then the body. */
static void EngineTick(void) {
    ft[1].reflect_bubble.is_checked = 0;
    for (int i = 0; i < 4; ++i) {
        ItemData *it = &item_data[i];
        itHit *hit = &it->hitbox[0];
        if (!hit->active) continue;
        if (!it->is_hitlag) { it->pos.X += it->self_vel.X; it->pos.Y += it->self_vel.Y; }
        else if (--hitlag[i] <= 0) it->is_hitlag = 0;
        hit->pos_prev = hit->active == 1 ? it->pos : hit->pos;
        hit->pos = it->pos;
        hit->active = hit->active == 1 ? 2 : 3;
        if (outcome || it->fighter_gobj == &fighter[1]) continue;
        Vec2 a = {hit->pos_prev.X, hit->pos_prev.Y}, b = {hit->pos.X, hit->pos.Y};
        float hit_radius = hit->size * it->scale, size = scale * shield_size;
        int shielding = ft[1].state_id == ASID_GUARDREFLECT;
        Vec2 center = GuardCenter();
        if (shielding && reflect_frames > 0) {
            ft[1].reflect_bubble.pos = (Vec3){center.X, center.Y, 0};
            ft[1].reflect_bubble.is_checked = 1;
            if (SegmentDistance(a, b, center) <= common.x2a8 * size + hit_radius) {
                outcome = SHOT_REFLECTED; outcome_frame = frame;
                it->fighter_gobj = &fighter[1];
                it->self_vel.X *= -.7f; it->self_vel.Y *= -.7f;
                continue;
            }
        }
        if (shielding && SegmentDistance(a, b, center) <= size + hit_radius) {
            outcome = SHOT_SHIELD; outcome_frame = frame; hit->active = 0; continue;
        }
        Vec2 body = {ft[1].phys.pos.X, ft[1].phys.pos.Y + body_y};
        if (SegmentDistance(a, b, body) <= HURT_RADIUS + hit_radius) {
            outcome = SHOT_HURT; outcome_frame = frame; hit->active = 0;
        }
    }
    if (reflect_frames > 0) --reflect_frames;
    /* Releasing R ends the shield into GuardOff, then Wait. */
    if (ft[1].state_id == ASID_GUARDOFF && --guard_off <= 0) ft[1].state_id = ASID_WAIT;
    if (ft[1].state_id == ASID_GUARDREFLECT && !(ft[1].input.held & PAD_TRIGGER_R) && !(ft[1].cpu.held & PAD_TRIGGER_R)) {
        ft[1].state_id = ASID_GUARDOFF;
        guard_off = 16;
    }
}

/* Frames: the event's think, then the engine. The CPU's input is decoded
 * from last frame's raw input before the think. */
static int last_held;
void TestRallyRun(int frames) {
    for (int i = 0; i < frames; ++i) {
        ++frame;
        int held = ft[1].cpu.held;
        ft[1].input.down = held & ~last_held; ft[1].input.held = held; last_held = held;
        ++stc_match->time_frames;
        PoseCPU();
        int before = ft[1].state_id;
        Event_Think(&event);
        if (before != ASID_GUARDREFLECT && ft[1].state_id == ASID_GUARDREFLECT) { press_frame = frame; ++presses; }
        last_held = ft[1].input.held;
        Event_Update();
        EngineTick();
    }
}
/* A laser in flight at x, height y (both thousandths), at speed (thousandths,
 * signed): its hitbox placed there, its last step its velocity. */
static ItemData *Shot(int slot, int x, int y, int speed, int owner) {
    ItemData *it = &item_data[slot];
    memset(it, 0, sizeof(*it));
    items[slot].userdata = it;
    it->fighter_gobj = owner < 0 ? 0 : &fighter[owner];
    it->self_vel = (Vec3){speed / 1000.f, 0, 0};
    it->pos = (Vec3){x / 1000.f, y / 1000.f, 0};
    it->scale = 1;
    it->hitbox[0].active = 3; it->hitbox[0].can_reflect = 1; it->hitbox[0].size = 1.f;
    it->hitbox[0].pos = it->pos;
    it->hitbox[0].pos_prev = (Vec3){(x - speed) / 1000.f, y / 1000.f, 0};
    GOBJ **link = &gobj_lists[MATCHPLINK_ITEM];
    items[slot].next = 0;
    while (*link && *link != &items[slot]) link = &(*link)->next;
    *link = &items[slot];
    hitlag[slot] = 0;
    outcome = outcome_frame = press_frame = 0;
    return it;
}
void TestRallyLaser(int slot, int x, int y, int speed, int owner) { Shot(slot, x, y, speed, owner); }
/* A laser fired this frame from a muzzle at x, y: the item's anim proc has
 * set its velocity, but its hitbox isn't placed yet (state 1) and still
 * holds an old shot's spots, far off, which the event mustn't read. */
void TestRallyFire(int slot, int x, int y, int speed, int owner) {
    ItemData *it = Shot(slot, x, y, speed, owner);
    it->hitbox[0].active = 1;
    it->hitbox[0].pos = (Vec3){-1000, -1000, 0};
    it->hitbox[0].pos_prev = (Vec3){-1000 - speed / 1000.f, -1000, 0};
}
/* A laser you just powershielded back at x, y: its last step was toward
 * you, and its velocity (speed, toward the CPU) is the reflected one. */
void TestRallyReflected(int slot, int x, int y, int speed) {
    ItemData *it = Shot(slot, x, y, speed, 0);
    it->hitbox[0].pos_prev = (Vec3){(x + speed) / 1000.f, y / 1000.f, 0};
}
/* The shot holds still in hitlag for this many frames. */
void TestRallyHitlag(int slot, int frames) { item_data[slot].is_hitlag = 1; hitlag[slot] = frames; }
void TestRallyHitbox(int slot, int can_reflect) { item_data[slot].hitbox[0].can_reflect = can_reflect; }
void TestRallyClearLasers(void) {
    gobj_lists[MATCHPLINK_ITEM] = 0; memset(item_data, 0, sizeof(item_data)); memset(hitlag, 0, sizeof(hitlag));
}
void TestRallyPose(int dx, int dy) { pose_dx = dx / 1000.f; pose_dy = dy / 1000.f; }
void TestRallyState(int which, int state) { ft[which].state_id = state; }
void TestRallyDead(int which) { ft[which].flags.dead = 1; }
void TestRallyPause(int value) { paused = value ? 2 : 0; menu_data.mode = value ? MenuMode_Paused : 0; }
/* Your buttons newly pressed for one frame. */
void TestRallyPress(int buttons) { ft[0].input.down = buttons; TestRallyRun(1); ft[0].input.down = 0; }
void TestRallyMove(int which, int x) { ft[which].phys.pos.X = x / 1000.f; }
void TestRallySetRow(int row, int value) {
    Options_Main[row].val_prev = Options_Main[row].val;
    Options_Main[row].val = value;
    if (Options_Main[row].OnChange) Options_Main[row].OnChange(0, value);
    Event_Update();
}
void TestRallyExit(void) { Menu_Main.on_exit(0); }
int TestRallySwapCPU(int index) {
    FighterSwap_Options[1].val = index;
    FighterSwap_Options[1].OnChange(0, index);
    return FighterSwap_RowHooks.input(0, &FighterSwap_Options[1], HSD_BUTTON_A);
}
void TestRallyContact(int kind, int frame_, int reason, int slot) { contact_cb(&ft[slot], kind, frame_, reason, 0); Event_Update(); }
/* A fresh match: both fighters where FD's spawns leave them. */
void TestRallyMatch(void) {
    for (int i = 0; i < 2; ++i) {
        ft[i].phys.pos = (Vec3){i ? 60 : -60, 0, 0};
        ft[i].facing_direction = i ? -1 : 1;
        ft[i].state_id = ASID_WAIT; ft[i].flags.dead = 0;
        memset(&ft[i].cpu, 0, sizeof(ft[i].cpu));
        ft[i].input.held = ft[i].input.down = 0;
    }
    TestRallyClearLasers();
    pose_dx = pose_dy = 0; frame = presses = press_frame = last_held = reflect_frames = guard_off = 0;
    text_count = rows[0] = rows[1] = 0;
    restart_hmn = restart_cpu = -2;
    Event_Init(&event); Event_Update();
}
void TestRallyInit(void) {
    *event_vars_ptr_loc = &vars;
    vars.event_gobj = &event; vars.menu_gobj = &menu_object; vars.settings = &settings_api;
    vars.set_powershield_observer = Observe; vars.set_osd_suppression = Suppress; vars.set_timing_overlay = Overlay;
    vars.restart_on_fighters = RestartFighters; vars.GFX_Start = DrawStart;
    event.userdata = &data; menu_object.userdata = &menu_data;
    *stc_colldata = &test_stage; *stc_collline = test_lines; *stc_collvert = test_vertices;
    *stc_ftcommon = &common; *stc_gobj_lookup = gobj_lists;
    common.x2a8 = .75f;
    AddFloor();
    for (int i = 0; i < 2; ++i) {
        fighter[i].userdata = &ft[i]; fighter[i].hsd_object = &joint[i];
        ft[i].fighter = &fighter[i]; ft[i].ply = i;
        ft[i].camera_subject = &camera[i];
        ft[i].ftData = &ft_data[i]; ft_data[i].modelLookup = lookup[i];
        ft[i].bones = bones[i];
        lookup[i][PS_BUBBLE_SHIELD_PART] = 88;
        bones[i][88].joint = &shield_bone[i];
        shield_bone[i].parent = &body_bone[i];
        ft[i].attr.initial_shield_size = shield_size;
    }
    ft[1].cb.IASA = WaitIASA;
    TestRallyMatch();
}
int TestRallyInfo(int key) {
    switch (key) {
    case 0: return (int)(ft[0].phys.pos.X * 1000);
    case 1: return (int)ft[0].facing_direction;
    case 2: return (int)(ft[1].phys.pos.X * 1000);
    case 3: return (int)ft[1].facing_direction;
    case 4: return ft[0].state_id;
    case 5: return ft[1].state_id;
    case 6: return outcome;
    case 7: return outcome_frame;
    case 8: return press_frame;
    case 9: return presses;
    case 10: return ft[1].cpu.held;
    case 11: return ft[1].input.held;
    case 12: return ft[1].input.down;
    case 13: return iasa_calls;
    case 14: return (int)(data.offset.X * 1000);
    case 15: return (int)(data.offset.Y * 1000);
    case 16: return ft[1].cpu.ai;
    case 17: return ft[1].flags.no_reaction_always;
    case 18: return (int)(ft[1].shield.health);
    case 19: return (int)(ft[0].shield.health);
    case 20: return contact_cb != 0;
    case 21: return suppression ? *suppression : -1;
    case 22: return text[0].hidden;
    case 23: return data.readouts.ps_valid;
    case 24: return overlay_color;
    case 25: return saved;
    case 26: return ended;
    case 27: return restart_hmn;
    case 28: return restart_cpu;
    case 29: return FighterSwap_Options[0].value_num;
    case 30: return FighterSwap_Options[1].value_num;
    case 31: return FighterSwap_Options[1].val;
    case 32: return FighterSwap_Options[0].disable;
    case 33: return frame;
    case 34: return rebirths;
    case 35: return (unsigned)Menu_Main.on_exit == (unsigned)Options_Main[OPT_EXIT].OnSelect;
    case 36: return ft[1].grab.vuln;
    case 37: return ft[1].flags.nudge_disable;
    case 38: return text_count;
    case 39: return Options_Main[OPT_SIDE].val;
    case 40: return Options_Main[OPT_SIDE].val_prev;
    case 41: return Options_Main[OPT_STRICT].val;
    case 42: return Options_Main[OPT_STRICT].val_prev;
    case 43: return strict_flag;
    case 44: return strict_writes;
    case 45: return other_settings;
    case 46: return text_colors[0][1];
    case 47: return OPT_STRICT;
    case 48: return (unsigned)Options_Main[OPT_STRICT].name;
    }
    return -999999;
}
/* Powershield Bubble: PlCo's shield constants, as the ISO has them. */
void TestRallyBubbleCommon(void) { common.x260 = 60; common.x264 = .15f; common.x2d8 = .5f; }
/* Your body (0) or shield bone (1): scale (thousandths) at x, y, z (thousandths). */
void TestRallyBubbleJoint(int which, int scale_, int x, int y, int z) {
    JOBJ *j = which ? &shield_bone[0] : &body_bone[0];
    memset(j->rotMtx, 0, sizeof(Mtx));
    j->rotMtx[0][0] = j->rotMtx[1][1] = j->rotMtx[2][2] = scale_ / 1000.f;
    j->rotMtx[0][3] = x / 1000.f; j->rotMtx[1][3] = y / 1000.f; j->rotMtx[2][3] = z / 1000.f;
}
/* You: your state, the air, your shield's health (hundredths), and your
 * reflector: 0 none, 1 on the shield bone with offset (thousandths) and size
 * (thousandths), 2 on another bone. */
void TestRallyBubbleYou(int state, int air, int health, int reflector, int ox, int oy, int mult) {
    FighterData *f = &ft[0];
    f->state_id = state; f->phys.air_state = air; f->shield.health = health / 100.f;
    f->flags.reflect_enable = reflector != 0;
    f->reflect_bubble.bone = reflector == 1 ? &shield_bone[0] : reflector == 2 ? &body_bone[0] : 0;
    f->reflect_bubble.offset = (Vec3){ox / 1000.f, oy / 1000.f, 0};
    f->reflect_bubble.size_mult = mult / 1000.f;
}
/* Run the bubble's GX link on a pass; returns how many batches it started. */
int TestRallyDrawBubble(int pass) {
    batch_count = 0;
    if (bubble_draw) bubble_draw(&bubble_gobj, pass);
    return batch_count;
}
int TestRallyBubble(int key) {
    switch (key) {
    case 0: return bubble_link;
    case 1: return bubble_priority;
    case 2: return bubble_links;
    case 3: return OPT_BUBBLE;
    case 4: return Options_Main[OPT_BUBBLE].val;
    case 5: return Options_Main[OPT_BUBBLE].val_prev;
    case 6: return bubble_saved;
    case 7: return bubble_writes;
    case 8: return (unsigned)Options_Main[OPT_BUBBLE].name;
    case 9: return Options_Main[OPT_BUBBLE].value_num;
    case 10: return (unsigned)Options_Main[OPT_HELP].name;
    case 11: return MATCHGX_4;
    case 12: return ASID_GUARDON;
    case 13: return ASID_GUARDREFLECT;
    }
    if (key >= 100 && key < 116) return (unsigned)Options_Main[OPT_BUBBLE].values[key - 100];
    if (key >= 120 && key < 124) return (unsigned)Options_Main[OPT_BUBBLE].desc[key - 120];
    if (key >= 200 && key < 216) return batches[(key - 200) / 4][(key - 200) % 4];
    return -999999;
}
void TestRallySavedBubble(int value) { bubble_saved = value; }
unsigned TestRallyLabel(int which, int row) { return (unsigned)labels[which][row]; }
/* The saved Strict Powershield OSD, as the next Event_Init reads it. */
void TestRallySavedStrict(int value) { strict_flag = value; }
void TestRallyReinit(void) { text_count = rows[0] = rows[1] = 0; Event_Init(&event); Event_Update(); }
/* A finished act out of a powershield: its act frame and the regular shield's
 * delay (PSReadouts_NormalShieldDelay), then the readouts' update. */
void TestRallyPowershieldAct(int act_frame, int normal) {
    PSReadouts *r = &data.readouts;
    r->ps_valid = 1; r->ps_kind = r->act_kind = TM_LASER_POWERSHIELD; r->ps_reason = TM_PS_SUCCESS;
    r->act_frame = act_frame; r->act_fail = ACT_OK; r->normal = normal;
    Event_Update();
}
unsigned TestRallyName(int slot, int index) { return (unsigned)FighterSwap_Options[slot].values[index]; }
