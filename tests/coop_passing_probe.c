/* Production Passing Practice Co-op event, with a small engine at the native
 * boundaries: the enemy's flight (gravity, knockback that decays like the
 * game's), hitlag, hitstun (run down outside hitlag), its double jump once it
 * can act, landing on Final Destination's floor, catching the ledge and
 * Final Destination's blast zones. The two humans stand where they're put;
 * their hits are scripted. The procs run in the game's order around the
 * event's think: hitlag and animation before it, then input and physics. */
#include "../src/coop_passing.c"
#include <stdarg.h>

#define PORTS 4
#define BLAST_BOTTOM -140.f // Final Destination's blast zones.
#define BLAST_SIDE 246.f
#define BLAST_TOP 188.f
static EventVars vars;
static GOBJ event, fighters[PORTS];
static FighterData ft[PORTS];
static JOBJ joints[PORTS];
static Playerblock blocks[6];
static CollDataStage test_stage;
static CollLine test_line;
static CollLineDesc test_descriptor;
static CollVert test_vertices[2];
static ftCommonData common;
static unsigned passing_prefs[TM_PASS_PREF_COUNT] = {
    TM_PASS_DEFAULT_AERIAL, TM_PASS_DEFAULT_PERCENT, 0, 0, TM_PASS_DEFAULT_DISTANCE, 0, 0,
};
static unsigned coop_prefs[TM_COOP_PREF_COUNT] = {0, 0, 0, TM_COOP_DEFAULT_SPOT, 0, TM_COOP_DEFAULT_FRIENDLY_FIRE};
static int loads, saves, sfx, randi, enemy;
/* The HUD's texts, in the order the event makes them, and their rows in the
 * order it adds them: the top text's, the bottom one's, then each corner's.
 * Each text's rows by their place in it, and each row's text. */
#define HUD_TEXTS 4
#define HUD_ROWS (ROW_COUNT + 2)
static Text hud[HUD_TEXTS];
static int texts, rows, added[HUD_TEXTS], text_rows[HUD_TEXTS][HUD_ROWS], row_text_index[HUD_ROWS];
static char row_text[HUD_ROWS][48];
static GXColor row_color[HUD_ROWS];
static float decay = .051f;
/* The enemy: hitstun frames left, held still (as on the ledge), its double
 * jumps and the stick of the last one, and last frame's buttons. */
static int enemy_hitstun, enemy_held, enemy_jumps, enemy_jump_stick, enemy_prev_held;

void memset(void *dest, int value, int size) { u8 *p = dest; while (size--) *p++ = value; }
void memcpy(void *dest, const void *src, int size) { u8 *d = dest; const u8 *s = src; while (size--) *d++ = *s++; }
float sqrtf(float value) {
    if (value <= 0) return 0;
    union { float f; u32 i; } guess = { value };
    guess.i = 0x1FBD1DF5 + (guess.i >> 1);
    float x = guess.f;
    for (int i = 0; i < 3; i++) x = .5f * (x + value / x);
    return x;
}
static char *Number(char *out, int value) {
    char digits[12];
    int count = 0;
    if (value < 0) { *out++ = '-'; value = -value; }
    do { digits[count++] = '0' + value % 10; value /= 10; } while (value);
    while (count) *out++ = digits[--count];
    return out;
}
/* The event's formats: %d, %s and %%. */
static void Format(char *out, const char *fmt, va_list args) {
    for (; *fmt; ++fmt) {
        if (*fmt != '%') { *out++ = *fmt; continue; }
        ++fmt;
        if (*fmt == 'd') out = Number(out, va_arg(args, int));
        else if (*fmt == 's') { const char *s = va_arg(args, const char *); while (*s) *out++ = *s++; }
        else if (*fmt == '%') *out++ = '%';
    }
    *out = 0;
}
static u32 Read(unsigned field, unsigned index) {
    if (field == TM_SETTING_PASSING) return passing_prefs[index];
    if (field == TM_SETTING_COOP_PASSING) return coop_prefs[index];
    return 0;
}
static void Write(unsigned field, unsigned index, u32 value) {
    if (field == TM_SETTING_PASSING) passing_prefs[index] = value;
    if (field == TM_SETTING_COOP_PASSING) coop_prefs[index] = value;
}
static const TMSettingsAPI api = {Read, Write, 0};
static int Save(void *state, int flags) { ++saves; return 1; }
/* The real load rewinds game_timer and every fighter. */
static int Load(void *state, int flags) {
    ++loads;
    vars.game_timer = 1;
    for (int i = 0; i < PORTS; ++i) {
        ft[i].dmg.percent = ft[i].dmg.percent_temp = 0;
        ft[i].phys.self_vel = ft[i].phys.kb_vel = (Vec3){0};
        ft[i].flags.freeze = 0;
        ft[i].flags.hitstun = 0;
        ft[i].flags.dead = 0;
        ft[i].dmg.hitlag_frames = 0;
        ft[i].state_id = ASID_WAIT;
        ft[i].phys.air_state = 0;
        ft[i].jump.jumps_used = 0;
        ft[i].cb.Phys = 0;
        ft[i].cb.Coll = 0;
        ft[i].grab.attacker = 0;
        ft[i].cpu.held = 0;
        ft[i].cpu.lstickX = 0;
    }
    enemy_hitstun = enemy_held = enemy_prev_held = 0;
    return 1;
}
static void Panel(const char **label, const char **info, int count) { }

GOBJ *Fighter_GetGObj(int player) { return player < PORTS && blocks[player].state ? &fighters[player] : 0; }
GOBJ *Fighter_GetSubcharGObj(int player, int ms) { return 0; }
Playerblock *Fighter_GetPlayerblock(int player) { return &blocks[player]; }
void GObj_AddGXLink(GOBJ *gobj, void *cb, int gx_link, int gx_pri) { }
GOBJ *GObj_Create(int entity_class, int p_link, int p_priority) { static GOBJ gobj; return &gobj; }
GOBJProc *GObj_AddProc(GOBJ *gobj, void *cb, int s_link) { return 0; }
void JOBJ_SetMtxDirtySub(JOBJ *joint) { }
void Fighter_SetPosition(int ply, int ms, Vec3 *pos) { }
void Fighter_SetGrounded(FighterData *f) { f->phys.air_state = 0; }
void Fighter_SetAirborne(FighterData *f) { f->phys.air_state = 1; f->jump.jumps_used = 1; }
int GrColl_CheckIfLineEnabled(int line) { return 1; }
int GrColl_RaycastGround(Vec3 *pos, int *line, int *kind, Vec3 *slope, int a, int b, int c, void *d,
    float x1, float y1, float x2, float y2, float e) { return 0; }
int Stage_GetExternalID(void) { return GRKINDEXT_FD; }
void Fighter_SetAllHurtboxState(GOBJ *f, int kind) { }
void Fighter_UpdateCameraBox(GOBJ *f) { }
void EnvironmentCollision_WaitLanding(GOBJ *f) { }
void Fighter_EnterWait(GOBJ *f) { ((FighterData *)f->userdata)->state_id = ASID_WAIT; }
void Fighter_EnterSleep(GOBJ *f, int ms) { ((FighterData *)f->userdata)->state_id = ASID_SLEEP; }
void ActionStateChange(float frame, float rate, float blend, GOBJ *f, int state, int flags, GOBJ *alt) {
    ((FighterData *)f->userdata)->state_id = state;
}
void Match_CorrectCamera(void) { }
void Fighter_SetHUDDamage(int player, u16 percent) { }
void Fighter_ZeroCPUInputs(FighterData *f) {
    f->cpu.held = 0;
    f->cpu.lstickX = f->cpu.lstickY = f->cpu.cstickX = f->cpu.cstickY = 0;
}
int Pause_CheckStatus(int kind) { return 0; }
int SFX_Play(int id) { sfx = id; return 0; }
int HSD_Randi(int max) { return randi % max; }
void Memcard_SaveIfChanged(void) { }
void Match_EndVS(void) { }
int Text_CreateCanvas(int sis, GOBJ *cam, int a, int b, int c, int d, int e, int f) { return 0; }
Text *Text_CreateText(int sis, int canvas) { return texts < HUD_TEXTS ? &hud[texts++] : 0; }
int Text_AddSubtext(Text *text, float x, float y, char *string, ...) {
    int index = text - hud;
    if (added[index] % ROW_SUBTEXTS == 0) {
        text_rows[index][added[index] / ROW_SUBTEXTS] = rows;
        row_text_index[rows++] = index;
    }
    return added[index]++;
}
// The row a text's subtext is on, across all the texts.
static int Row(Text *text, int subtext) { return text_rows[text - hud][subtext / ROW_SUBTEXTS]; }
void Text_SetScale(Text *text, int subtext, float x, float y) { }
void Text_SetColor(Text *text, int subtext, GXColor *color) {
    if (subtext % ROW_SUBTEXTS == ROW_FOREGROUND) row_color[Row(text, subtext)] = *color;
}
void Text_SetText(Text *text, int subtext, const char *fmt, ...) {
    if (subtext % ROW_SUBTEXTS != ROW_FOREGROUND) return;
    va_list args;
    va_start(args, fmt);
    Format(row_text[Row(text, subtext)], fmt, args);
    va_end(args);
}
static Text *RowText(int row) { return &hud[row_text_index[row]]; }

// The engine ----------------------------------------------------------------

static float Stick(s8 value) { return value > 0 ? value / 127.f : value / 128.f; }

/* Hitlag (0), then the damage state's animation runs its hitstun down, as
 * ftCo_8008F744 does. */
static void BeforeThink(void) {
    for (int i = 0; i < PORTS; ++i) {
        FighterData *f = &ft[i];
        if (f->dmg.hitlag_frames > 0) {
            f->dmg.hitlag_frames -= 1;
            if (f->dmg.hitlag_frames <= 0) { f->dmg.hitlag_frames = 0; f->flags.freeze = 0; }
        }
    }
    FighterData *e = &ft[enemy];
    if (!e->flags.freeze && e->flags.hitstun) {
        if (enemy_hitstun > 0) enemy_hitstun--;
        if (enemy_hitstun <= 0) e->flags.hitstun = 0;
    }
}

/* Proc 3, after the event: out of hitstun in the air, X is a double jump the
 * stick's way. */
static void EngineInput(void) {
    FighterData *e = &ft[enemy];
    int pressed = e->cpu.held & ~enemy_prev_held;
    enemy_prev_held = e->cpu.held;
    if ((pressed & PAD_BUTTON_X) && e->phys.air_state && !e->flags.hitstun && !e->flags.freeze && !e->cb.Phys &&
        e->jump.jumps_used < 2) {
        e->jump.jumps_used = 2;
        e->state_id = ASID_JUMPAERIALF;
        e->phys.self_vel = (Vec3){Stick(e->cpu.lstickX), 2.5f, 0};
        enemy_jumps++;
        enemy_jump_stick = e->cpu.lstickX;
    }
}

/* Proc 4: the enemy's physics, landing on the floor from above, and its KO
 * past a blast zone. */
static void Physics(void) {
    FighterData *e = &ft[enemy];
    // Its hurtbox, around its body 8 over its feet, as the hurtbox proc puts it.
    e->hurt_num = 1;
    if (e->cb.Phys) {
        e->cb.Phys(&fighters[enemy]);
    } else if (enemy_held || e->flags.dead || e->grab.attacker) {
        // On the ledge, held, or gone.
    } else if (!e->flags.freeze && e->phys.air_state) {
        e->phys.self_vel.Y -= e->attr.gravity;
        if (e->phys.self_vel.Y < -e->attr.terminal_velocity) e->phys.self_vel.Y = -e->attr.terminal_velocity;
        float kx = e->phys.kb_vel.X, ky = e->phys.kb_vel.Y, k = sqrtf(kx * kx + ky * ky);
        if (k < decay) e->phys.kb_vel = (Vec3){0};
        else { e->phys.kb_vel.X -= decay * kx / k; e->phys.kb_vel.Y -= decay * ky / k; }
        float y = e->phys.pos.Y;
        e->phys.pos.X += e->phys.self_vel.X + e->phys.kb_vel.X;
        e->phys.pos.Y += e->phys.self_vel.Y + e->phys.kb_vel.Y;
        if (e->phys.pos.Y <= 0 && y > 0 && fabs(e->phys.pos.X) <= 85.5657f) {
            e->phys.pos.Y = 0;
            e->phys.air_state = 0;
            e->state_id = ASID_DOWNBOUNDU;
            e->phys.kb_vel = e->phys.self_vel = (Vec3){0};
        }
        if (e->phys.pos.Y < BLAST_BOTTOM || e->phys.pos.Y > BLAST_TOP || fabs(e->phys.pos.X) > BLAST_SIDE) {
            e->flags.dead = 1;
            e->state_id = ASID_DEADDOWN;
        }
    }
    e->hurtbox[0].hurt1_pos = (Vec3){e->phys.pos.X, e->phys.pos.Y + 3, 0};
    e->hurtbox[0].hurt2_pos = (Vec3){e->phys.pos.X, e->phys.pos.Y + 13, 0};
}

// Tests -----------------------------------------------------------------------

/* kinds: each port's p_kind (PKIND_HMN, PKIND_CPU, or 3 for nobody), packed
 * a byte a port from the lowest. */
int TestCoopInit(int kinds) {
    // load_probe runs this once before the test does: the HUD starts over.
    texts = rows = 0;
    memset(hud, 0, sizeof(hud));
    memset(added, 0, sizeof(added));
    *event_vars_ptr_loc = &vars;
    vars.event_gobj = &event;
    vars.settings = &api;
    vars.Savestate_Save_v1 = (void *)Save;
    vars.Savestate_Load_v1 = (void *)Load;
    vars.HUD_DrawInfoPanel = Panel;
    static MenuData menu_data;
    static GOBJ menu_gobj;
    menu_gobj.userdata = &menu_data;
    vars.menu_gobj = &menu_gobj;
    common.kb_frameDecay = decay;
    *stc_ftcommon = &common;
    enemy = -1;
    for (int i = 0; i < PORTS; ++i) {
        int kind = kinds >> (i * 8) & 0xFF;
        fighters[i].userdata = &ft[i];
        fighters[i].hsd_object = &joints[i];
        ft[i].ply = i;
        ft[i].pad_index = i;
        ft[i].state.rate = 1;
        ft[i].facing_direction = 1;
        ft[i].scale = (Vec3){1, 1, 1};
        ft[i].attr.gravity = .085f;
        ft[i].attr.terminal_velocity = 2.2f;
        ft[i].attr.aerial_drift_max = .9f;
        ft[i].attr.aerial_friction = .005f;
        blocks[i].state = kind == PKIND_HMN || kind == PKIND_CPU;
        blocks[i].p_kind = kind;
        blocks[i].team = kind == PKIND_CPU ? 1 : 0;
        if (kind == PKIND_CPU && enemy < 0) enemy = i;
    }
    if (enemy < 0) enemy = PORTS - 1;
    test_stage.line_num = 1;
    test_stage.vert_num = 2;
    test_line.desc = &test_descriptor;
    test_descriptor.vert_prev = 0;
    test_descriptor.vert_next = 1;
    test_descriptor.is_floor = 1;
    test_vertices[0].pos_curr = (Vec2){-85.5657f, 0};
    test_vertices[1].pos_curr = (Vec2){85.5657f, 0};
    *stc_colldata = &test_stage;
    *stc_collline = &test_line;
    *stc_collvert = test_vertices;
    Event_Init(&event);
    return 0;
}
void TestCoopThink(int frames) {
    while (frames--) {
        BeforeThink();
        ++vars.game_timer;
        Event_Think(&event);
        EngineInput();
        Physics();
        Event_Update();
    }
}
/* A hit by the player at port `who`: the enemy launched with this velocity
 * (hundredths a frame) and this much hitstun, as after a collision at the end
 * of last frame. */
void TestCoopHit(int who, int vx100, int vy100, int damage, int hitstun) {
    FighterData *e = &ft[enemy];
    e->phys.kb_vel = (Vec3){vx100 / 100.f, vy100 / 100.f, 0};
    e->phys.self_vel = (Vec3){0};
    e->dmg.percent += damage;
    e->dmg.source_ply = who;
    e->state_id = ASID_DAMAGEFLYN;
    e->phys.air_state = 1;
    e->cb.Phys = 0;
    e->cb.Coll = 0;
    e->grab.attacker = 0;
    enemy_held = 0;
    e->flags.freeze = 1;
    e->dmg.hitlag_frames = 4;
    e->flags.hitstun = 1;
    enemy_hitstun = hitstun;
}
/* The player at port `who` grabs the enemy out of its float, or lets it go
 * (who -1) onto the ground there, unhurt. */
void TestCoopGrab(int who) {
    FighterData *e = &ft[enemy];
    if (who >= 0) {
        e->grab.attacker = &fighters[who];
        e->state_id = ASID_CAPTUREPULLEDHI;
        e->cb.Phys = 0;
        e->cb.Coll = 0;
    } else {
        e->grab.attacker = 0;
        e->state_id = ASID_CAPTURECUT;
        e->phys.air_state = 0;
        e->phys.pos.Y = 0;
    }
}
void TestCoopEnemyOnLedge(void) {
    ft[enemy].state_id = ASID_CLIFFWAIT;
    enemy_held = 1;
}
/* Held still in the air, as nothing else would: it never lands or falls. */
void TestCoopHold(void) { enemy_held = 1; }
void TestCoopKill(int port) { ft[port].flags.dead = 1; }
int TestCoopPreference(int coop, int index) { return coop ? coop_prefs[index] : passing_prefs[index]; }
void TestCoopSetPreference(int coop, int index, int value) {
    if (coop) coop_prefs[index] = value;
    else passing_prefs[index] = value;
}
void TestCoopPad(int port, int down) {
    for (int i = 0; i < PORTS; ++i) PadGetEngine(i)->down = PadGetEngine(i)->held = 0;
    if (port >= 0) PadGetEngine(port)->down = PadGetEngine(port)->held = down;
}
void TestCoopChoose(int row, int value) {
    Options_Main[row].val = value;
    Options_Main[row].OnChange(0, value);
}
void TestCoopRandom(int value) { randi = value; }
int TestCoopInfo(int key) {
    FighterData *e = &ft[enemy];
    switch (key) {
    case 0: return phase;
    case 1: return volley.passes;
    case 2: return volley.last;
    case 3: return records[MODE_FROZEN].best;
    case 4: return records[MODE_RISING].best;
    case 5: return team_kills;
    case 6: return tally[0].passes;
    case 7: return tally[0].kills;
    case 8: return tally[1].passes;
    case 9: return tally[1].kills;
    case 10: return e->phys.pos.X * 10;
    case 11: return e->phys.pos.Y * 10;
    case 12: return e->dmg.percent;
    case 13: return Floating(e);
    case 14: return float_spot.X * 10;
    case 15: return float_spot.Y * 10;
    case 16: return loads;
    case 17: return layout.toward;
    case 18: return players[0];
    case 19: return players[1];
    case 20: return enemy_ply;
    case 21: return RolesReady();
    case 22: return stc_match->match.unk2;
    case 23: return sfx;
    case 24: return enemy_jumps;
    case 25: return enemy_jump_stick;
    case 26: return escape.dir;
    case 27: return volley.killed;
    case 28: return hud[0].hidden && hud[1].hidden && hud[2].hidden;
    case 29: return !hud[0].hidden && !hud[1].hidden && !hud[2].hidden;
    }
    if (key >= 100 && key < 100 + PORTS) return ft[key - 100].phys.pos.X * 10;
    if (key >= 200 && key < 200 + PORTS) return ft[key - 200].facing_direction;
    if (key >= 300 && key < 300 + HUD_ROWS) {
        GXColor *c = &row_color[key - 300];
        return c->r << 16 | c->g << 8 | c->b;
    }
    // Where a row's text is, and how it lines up (0 left, 1 center, 2 right).
    if (key >= 400 && key < 400 + HUD_ROWS) return RowText(key - 400)->trans.X;
    if (key >= 500 && key < 500 + HUD_ROWS) return RowText(key - 500)->trans.Y;
    if (key >= 600 && key < 600 + HUD_ROWS) return RowText(key - 600)->align;
    return -1;
}
char *TestCoopText(int row) { return row_text[row]; }
const char *TestCoopRowName(int row) { return Options_Main[row].name; }
const char *TestCoopValueName(int row, int value) { return Options_Main[row].values[value]; }
