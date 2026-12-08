#ifndef THREAT_LINES_H
#define THREAT_LINES_H
/* Threat Range Lines (T11), a global overlay: colored lines on the floors
 * around each fighter, as far as its burst movement reaches on each. Yellow is
 * its dash, cyan a short hop out of a dash, magenta a full hop out of a dash and
 * green a platform drop. Each hop's line runs from its shortest landing (a fast
 * fall on the first frame it can, holding back) to its farthest (no fast fall,
 * holding forward), with a short tick down where it starts and a taller one up
 * where it ends; a line that reaches back to the fighter has no start tick. Each
 * is mirrored behind the fighter: a burst the other way covers the same ground.
 * The longest is drawn first, so the shorter ones show on top.
 *
 * Floors (ThreatLines_Plan): every enabled floor line of the stage. The one the
 * fighter stood on, and the floor lines it connects to, get the dash and the
 * hops landing back on it. Every other one gets the hops that land on it, at
 * its height, and the floors below a platform the fighter stood on the drop
 * too. Each is drawn only on its own line, and not where a floor in between
 * catches the burst first (ThreatLines_Catches): a hop can't pass down through
 * a platform in Melee (only a drop from crouching or shielding skips the one it
 * stands on), so the floor under a platform shows its hop lines only past the
 * platform's edges.
 *
 * Placement (ThreatLines_Track): on the ground they're where the fighter
 * stands, and nothing moves while it's in the air. After it lands they stay put
 * until it's actionable again: through a wavedash's slide and other landing
 * lag. A dash holds them where it started, the front halves eaten up to the
 * fighter as it goes; a run hides the back halves too, since it can't dash
 * back, until the fighter stops. A jump out of either keeps the dash's start,
 * which the jumps are measured from. Knockback and teching hide them until the
 * fighter is on the ground again.
 *
 * The flights (ThreatLines_Fly) are scripts/threat_ranges.py's fly(), from
 * docs/THREAT-RANGE-LINES.md: the fighter's own attributes, and this table for
 * what the game can't give at run time.
 *
 * The Threat Range Lines Gecko codes (slippi-gecko-codes/threat-range-lines)
 * include it too, so it uses no Training Mode globals, and calls only
 * GrColl_CheckIfLineEnabled, which they define as its address. Include MexTK
 * first. */

enum ThreatLine { THREAT_DASH, THREAT_SH, THREAT_FH, THREAT_DROP, THREAT_LINE_COUNT };

/* What a running game can't give: how far the dash goes before it would become
 * a run; where (past where the dash started) and how fast a hop out of it
 * leaves the ground, on the earliest dash frame with the fastest takeoff; the
 * ECB's bottom above the feet from the 10th airborne frame, while JumpF plays
 * and once Fall does; and JumpF's length. */
typedef struct ThreatChar {
    float dash, takeoff_x, takeoff_vx, ecb_jump, ecb_fall, jump_frames;
} ThreatChar;
/* scripts/threat_ranges.py prints this table, by internal kind (FTKIND_*);
 * Nana's row is Popo's. tests/test_threat_lines.py checks it against the
 * script on melee.iso. */
static const ThreatChar ThreatChars[FTKIND_ROY + 1] = {
    {13.5f, 4.7999997f, 1.5f, 3.671915f, 3.5800233f, 55.0f}, // Mario
    {21.76f, 4.82f, 1.7f, 5.1119576f, 3.8800416f, 40.0f}, // Fox
    {32.059998f, 12.059999f, 2.1f, 2.8554323f, 2.370995f, 35.0f}, // Captain Falcon
    {22.400003f, 5.8400006f, 1.6f, 0.0f, 0.0f, 35.0f}, // Donkey Kong
    {15.399998f, 3.2400002f, 1.4f, 0.0f, 0.0f, 52.0f}, // Kirby
    {16.159998f, 4.58f, 1.0f, 3.5759363f, 3.885522f, 50.0f}, // Bowser
    {14.300001f, 5.0999994f, 1.2f, 6.086316f, 5.959044f, 40.0f}, // Link
    {10.8f, 4.1400003f, 1.4f, 5.2150717f, 4.087361f, 45.0f}, // Sheik
    {16.759998f, 3.9999998f, 1.3f, 0.55297554f, 0.7201046f, 60.0f}, // Ness
    {18.2f, 3.6f, 1.05f, 1.3170518f, 2.4717653f, 50.0f}, // Peach
    {16.799997f, 3.7799995f, 1.4f, 1.4508437f, 2.596344f, 18.0f}, // Popo
    {16.799997f, 3.7799995f, 1.4f, 1.4508437f, 2.596344f, 18.0f}, // Nana
    {21.599998f, 4.3199997f, 1.8f, 3.241913f, 2.1298864f, 45.0f}, // Pikachu
    {11.340001f, 4.86f, 1.3f, 1.9968921f, 3.4036605f, 40.0f}, // Samus
    {18.960001f, 5.210001f, 1.5f, 1.2504041f, 2.2200735f, 40.0f}, // Yoshi
    {12.460001f, 4.3899994f, 1.29f, 0.0f, 0.0f, 52.0f}, // Jigglypuff
    {23.799995f, 5.7999997f, 1.4f, 0.76141775f, 1.4409264f, 60.0f}, // Mewtwo
    {12.06f, 4.7000003f, 0.75f, 4.1729856f, 4.0685654f, 55.0f}, // Luigi
    {24.599997f, 5.4000006f, 1.2f, 3.6410422f, 3.8175082f, 45.0f}, // Marth
    {15.4000025f, 3.0000002f, 0.84000003f, 1.6571141f, 2.7076304f, 50.0f}, // Zelda
    {17.760002f, 5.6000004f, 1.2f, 4.6976047f, 4.6703053f, 40.0f}, // Young Link
    {13.5f, 4.7999997f, 1.5f, 3.6719148f, 3.5668864f, 55.0f}, // Dr. Mario
    {15.799999f, 7.1800003f, 1.7f, 3.8404896f, 4.4457307f, 40.0f}, // Falco
    {20.64f, 4.2f, 1.7599999f, 2.2894182f, 2.2594533f, 45.0f}, // Pichu
    {10.5f, 4.7999997f, 1.5f, 0.6347489f, 1.4936426f, 60.0f}, // Mr. Game & Watch
    {18.900003f, 6.5800004f, 1.335f, 3.6171963f, 2.4755774f, 35.0f}, // Ganondorf
    {22.330002f, 5.56f, 1.2f, 3.4718525f, 3.594687f, 45.0f}, // Roy
};
/* The OSD palette's Yellow, Cyan, Magenta and Green (OSD_PaletteColor),
 * premultiplied at THREAT_LINE_ALPHA as GFX_AddVtx expects. */
#define THREAT_LINE_ALPHA 230
#define THREAT_COLOR(rgb) {(u8)(((rgb) >> 16 & 255) * THREAT_LINE_ALPHA / 255),     (u8)(((rgb) >> 8 & 255) * THREAT_LINE_ALPHA / 255), (u8)(((rgb) & 255) * THREAT_LINE_ALPHA / 255), THREAT_LINE_ALPHA}
static const GXColor ThreatColors[THREAT_LINE_COUNT] = {
    THREAT_COLOR(0xFFF000), THREAT_COLOR(0x00FFFF), THREAT_COLOR(0xFF50FF), THREAT_COLOR(0x8DFF6E),
};

/* The flights: each hop's farthest (drifting forward, no fast fall) and
 * shortest (holding back, fast falling the first frame it can), and the drop's
 * farthest (drifting forward). */
enum ThreatFlight { THREAT_SH_FAR, THREAT_SH_NEAR, THREAT_FH_FAR, THREAT_FH_NEAR, THREAT_DROP_FAR, THREAT_FLIGHT_COUNT };
#define THREAT_ECB_LOCK 10    /* The airborne frame the ECB's bottom leaves the feet (ftCommon_8007D5D4). */
#define THREAT_FLY_FRAMES 300 /* The longest flight followed. */
#define THREAT_NONE 1e30f     /* A flight that never comes down onto a floor's height. */

/* ftCommon_CalcGroundAccel_DashRun's step, as ftCommon_CalcSelfAccel_Drift
 * uses it in the air, with the stick held (target isn't 0). */
static inline float ThreatLines_Accel(float v, float accel, float target, float friction, float max) {
    if (!(v * accel < 0)) {
        if (accel > 0) {
            if (v + accel > target) {
                accel = -friction;
                if (v + accel < target) accel = target - v;
                if (v + accel > max) accel = max - v;
            }
        } else if (v + accel < target) {
            accel = friction;
            if (v + accel > target) accel = target - v;
            if (v + accel < -max) accel = -max - v;
        }
    }
    return accel;
}
/* ftCommon_CalcSelfAccel_Drift with the stick all the way forward (1) or back
 * (-1). */
static inline float ThreatLines_Drift(const FighterData *ft, float vx, float stick) {
    float base = stick > 0 ? ft->attr.aerial_drift_base : -ft->attr.aerial_drift_base;
    return ThreatLines_Accel(vx, stick * ft->attr.aerial_drift_stick_mult + base, stick * ft->attr.aerial_drift_max,
                             ft->attr.aerial_friction, ft->attr.horizontal_air_mobility_constant);
}
/* One flight, frame by frame, as threat_ranges.py's fly(): into land, where it
 * comes down onto each of count heights (above where it left the ground), or
 * THREAT_NONE; returns the highest its ECB's bottom gets. A hop leaves the
 * ground from the table's takeoff and skips its first airborne frame's physics
 * (ftCo_Jump_Phys). The drop (ftCo_8009A228, Pass) starts from standing, falling
 * at PlCo 0x46C, with physics from its first frame. Each frame takes the fast
 * fall (once it's falling: ftCommon_CheckFallFast) or gravity to terminal
 * velocity, then the drift (ft_80084DB0); Fall starting (JumpF over) holds the
 * speed to aerial_drift_max. It lands on a height when its ECB's bottom
 * crosses it going down, from above. */
static inline float ThreatLines_Fly(const FighterData *ft, const ThreatChar *c, int flight, const float *heights,
                                    int count, float *land) {
    bool drop = flight == THREAT_DROP_FAR, near = flight == THREAT_SH_NEAR || flight == THREAT_FH_NEAR;
    bool full = flight == THREAT_FH_FAR || flight == THREAT_FH_NEAR, fast = false;
    float stick = near ? -1 : 1, max = ft->attr.aerial_drift_max;
    float x = drop ? 0 : c->takeoff_x, vx = drop ? 0 : c->takeoff_vx, y = 0, prev = 0, apex = 0, lowest = 0;
    float vy = drop ? (**stc_ftcommon).x46c : full ? ft->attr.jump_v_initial_velocity : ft->attr.hop_v_initial_velocity;
    for (int i = 0; i < count; ++i) {
        land[i] = THREAT_NONE;
        if (heights[i] < lowest) lowest = heights[i];
    }
    for (int k = 1; k < THREAT_FLY_FRAMES; ++k) {
        if (k >= 2 || drop) {
            if (!drop && k - 1 == c->jump_frames && (vx > max || vx < -max)) vx = vx > 0 ? max : -max;
            if (near && !fast && vy < 0) fast = true;
            if (fast) vy = -ft->attr.fastfall_velocity;
            else {
                vy = vy - ft->attr.gravity;
                if (vy < -ft->attr.terminal_velocity) vy = -ft->attr.terminal_velocity;
            }
            vx = vx + ThreatLines_Drift(ft, vx, stick);
        }
        x = x + vx;
        y = y + vy;
        float bottom = y;
        if (k >= THREAT_ECB_LOCK && vy < 0) bottom = y + (!drop && k - 1 < c->jump_frames ? c->ecb_jump : c->ecb_fall);
        if (bottom > apex) apex = bottom;
        if (vy < 0)
            for (int i = 0; i < count; ++i)
                if (land[i] == THREAT_NONE && prev > heights[i] && bottom <= heights[i]) land[i] = x;
        prev = bottom;
        if (vy < 0 && bottom < lowest) break;
    }
    return apex;
}

/* An enabled floor line's ends, left first, from the live collision (so
 * moving platforms and Pokemon Stadium's layouts count), or 0. */
static inline const CollLineDesc *ThreatLines_Line(int i, Vec2 *a, Vec2 *b) {
    CollDataStage *stage = *stc_colldata;
    CollLine *lines = *stc_collline;
    CollVert *verts = *stc_collvert;
    if (!stage || !lines || !verts || i < 0 || i >= stage->line_num) return 0;
    const CollLineDesc *line = lines[i].desc;
    if (!line || !line->is_floor || line->disabled || line->vert_prev < 0 || line->vert_next < 0 ||
        line->vert_prev >= stage->vert_num || line->vert_next >= stage->vert_num || !GrColl_CheckIfLineEnabled(i))
        return 0;
    *a = verts[line->vert_prev].pos_curr;
    *b = verts[line->vert_next].pos_curr;
    if (a->X > b->X) {
        Vec2 swap = *a;
        *a = *b;
        *b = swap;
    }
    return b->X - a->X >= 0.01f ? line : 0;
}
/* A platform: native MapLine.lo_flags LINE_FLAG_PLATFORM, 0x0100. */
static inline bool ThreatLines_Platform(const CollLineDesc *line) { return ((const u8 *)line)[0xE] & 1; }
/* The lowest index among the floor lines connected to floor line i, through
 * each line's line_prev and line_next: one floor's lines share it. */
static inline int ThreatLines_Chain(int i) {
    int chain = i;
    for (int way = 0; way < 2; ++way) {
        int at = i;
        Vec2 a, b;
        for (int steps = 0; steps < 64; ++steps) {
            const CollLineDesc *line = ThreatLines_Line(at, &a, &b);
            if (!line) break;
            if (at < chain) chain = at;
            at = way ? line->line_next : line->line_prev;
            if (at == i) break;
        }
    }
    return chain;
}

/* Where one fighter's lines go. */
typedef struct ThreatAnchor {
    GOBJ *fighter;   /* Whose: another fighter in the slot starts over. */
    unsigned serial; /* The savestate restore serial it was placed under. */
    float x, y;      /* Where the bursts start: the fighter's feet when placed. */
    float eaten;     /* With dir: how far past x the dash has gone, the front halves' part that's gone. */
    int line;        /* The floor line it stood on (coll_data.ground_index). */
    signed char dir; /* The way the dash x is held for went, 1 right, -1 left; 0: whole lines. */
    bool back;       /* With dir: the back halves show (not in a run). */
    bool dashing;    /* Still on the ground in that dash, so a dash now is a new one only going the other way. */
    bool live;       /* Placed. */
} ThreatAnchor;

static inline bool ThreatLines_Cast(int kind) { return kind >= 0 && kind <= FTKIND_ROY; }
/* Dead, asleep (a player who isn't in), or on the revival platform. */
static inline bool ThreatLines_Hidden(const FighterData *ft) {
    return ft->flags.dead || ft->state_id <= ASID_REBIRTHWAIT;
}
/* In knockback (hitstun, tumble, the screw attack's spin) or teching. */
static inline bool ThreatLines_Stunned(const FighterData *ft) {
    int state = ft->state_id;
    return state == ASID_DAMAGEFALL || (state >= ASID_DAMAGEHI1 && state <= ASID_DAMAGEFLYROLL) ||
        state == ASID_DAMAGESCREW || state == ASID_DAMAGESCREWAIR || (state >= ASID_PASSIVE && state <= ASID_PASSIVECEIL);
}
/* Landing lag: on the ground but not actionable yet. Landing (a jump's) and
 * LandingFallSpecial (a wavedash's or waveland's air dodge, or a special
 * fall's) take actions once their frame reaches the normal landing lag, if
 * they allow it at all (state_var1, ftCo_Landing_IASA); a wavedash's doesn't,
 * and ends in Wait. LandingAir (an aerial's, L-canceled or not, and Mr. Game &
 * Watch's own three, 350 to 352) takes none. */
static inline bool ThreatLines_LandingLag(const FighterData *ft) {
    int state = ft->state_id;
    if (state == ASID_LANDING || state == ASID_LANDINGFALLSPECIAL)
        return !(ft->state_var.state_var1 && ft->state.frame >= ft->attr.normal_landing_lag);
    return (state >= ASID_LANDINGAIRN && state <= ASID_LANDINGAIRLW) ||
        (ft->kind == FTKIND_GAW && state >= 350 && state <= 352);
}
/* The lines where the fighter stands: whole (dir 0), or a dash's from here. */
static inline void ThreatLines_Place(ThreatAnchor *a, const FighterData *ft, int dir) {
    a->x = ft->phys.pos.X;
    a->y = ft->phys.pos.Y;
    a->line = ft->coll_data.ground_index;
    a->eaten = 0;
    a->dir = dir;
    a->back = true;
    a->dashing = dir != 0;
    a->live = true;
}
/* Each frame: place a fighter's lines, and say whether they show.
 * - On the ground they're where it stands.
 * - In the air nothing moves.
 * - Landing lag (ThreatLines_LandingLag) keeps them where they were until it's
 *   actionable: a wavedash slides across them.
 * - A dash (Dash) holds them where it started, facing (dir) the way it goes,
 *   and eats the front halves up to the fighter. A dash back is a new dash.
 * - A run (Run, RunDirect) keeps the dash's start and hides the back halves.
 *   One the other way (after TurnRun) starts over where it turned.
 * - Jumpsquat (KneeBend), RunBrake and TurnRun out of a dash or run keep
 *   holding it (RunBrake and TurnRun with no back halves), and a jump out of
 *   it keeps the dash's start.
 * - Anything else on the ground is whole lines where it stands again.
 * - Knockback and teching (ThreatLines_Stunned) hide them, and so does the air
 *   after it, until the fighter's on the ground again.
 * Starting in the air (after a revival, a savestate load, or turning the lines
 * on), they wait for the ground. It only reads the fighter as it is, so running
 * it twice in a frame, or while paused, changes nothing. */
static inline bool ThreatLines_Track(ThreatAnchor *a, GOBJ *fighter, unsigned serial) {
    FighterData *ft = fighter->userdata;
    if (a->fighter != fighter || a->serial != serial) a->live = false;
    a->fighter = fighter;
    a->serial = serial;
    if (!ThreatLines_Cast(ft->kind) || ThreatLines_Hidden(ft) || ThreatLines_Stunned(ft)) return a->live = false;
    if (ft->phys.air_state) {
        a->dashing = false;
        return a->live;
    }
    int state = ft->state_id, dir = ft->facing_direction < 0 ? -1 : 1;
    bool run = state == ASID_RUN || state == ASID_RUNDIRECT;
    if (state == ASID_DASH || run) {
        if (!a->live || !a->dashing || a->dir != dir) ThreatLines_Place(a, ft, dir);
        if (run) a->back = false;
    } else if (a->live && a->dashing && (state == ASID_KNEEBEND || state == ASID_RUNBRAKE || state == ASID_TURNRUN)) {
        if (state != ASID_KNEEBEND) a->back = false;
    } else if (a->live && ThreatLines_LandingLag(ft)) {
        a->dashing = false;
    } else {
        ThreatLines_Place(a, ft, 0);
    }
    float gone = a->dir * (ft->phys.pos.X - a->x);
    if (a->dashing && gone > a->eaten) a->eaten = gone;
    return a->live = true;
}
static inline void ThreatLines_Clear(ThreatAnchor *a) {
    a->fighter = 0;
    a->live = false;
}

/* One floor line's lines. */
#define THREAT_FLOORS 32 /* The most floor lines a fighter's lines use; any past these are left out. */
typedef struct ThreatFloor {
    float x0, y0, x1, y1; /* Its ends, left first. */
    float h;              /* How far above the anchor it is: 0 on the floor the fighter stood on. */
    int chain;            /* ThreatLines_Chain: the floor lines it's connected to share it. */
    float lo[THREAT_LINE_COUNT], hi[THREAT_LINE_COUNT]; /* Each line's reach out from the anchor; none unless hi > lo. */
} ThreatFloor;
typedef struct ThreatPlan {
    float ceiling[THREAT_LINE_COUNT]; /* A floor below this height (above the anchor) can catch the line. */
    int count;
    ThreatFloor floors[THREAT_FLOORS];
} ThreatPlan;
/* A placed fighter's lines on every floor, from the stage as it is now: the
 * flights to each floor line's height (its middle's), the dash and the hops
 * back on the floor it stood on (height 0), the hops on the rest, and the drop
 * on those below the platform it stood on. Each hop reaches from its shortest
 * landing, no less than 0, to its farthest. */
static inline void ThreatLines_Plan(const ThreatAnchor *a, const FighterData *ft, ThreatPlan *p) {
    const ThreatChar *c = &ThreatChars[ft->kind];
    CollDataStage *stage = *stc_colldata;
    Vec2 l, r;
    const CollLineDesc *stood = ThreatLines_Line(a->line, &l, &r);
    int mine = stood ? ThreatLines_Chain(a->line) : -1;
    float heights[THREAT_FLOORS], land[THREAT_FLIGHT_COUNT][THREAT_FLOORS], apex[THREAT_FLIGHT_COUNT];
    p->count = 0;
    for (int i = 0; stage && i < stage->line_num && p->count < THREAT_FLOORS; ++i) {
        if (!ThreatLines_Line(i, &l, &r)) continue;
        ThreatFloor *f = &p->floors[p->count];
        f->x0 = l.X;
        f->y0 = l.Y;
        f->x1 = r.X;
        f->y1 = r.Y;
        f->chain = ThreatLines_Chain(i);
        f->h = f->chain == mine ? 0 : (l.Y + r.Y) * 0.5f - a->y;
        heights[p->count++] = f->h;
    }
    for (int flight = 0; flight < THREAT_FLIGHT_COUNT; ++flight)
        apex[flight] = ThreatLines_Fly(ft, c, flight, heights, p->count, land[flight]);
    p->ceiling[THREAT_DASH] = p->ceiling[THREAT_DROP] = 0;
    p->ceiling[THREAT_SH] = apex[THREAT_SH_FAR];
    p->ceiling[THREAT_FH] = apex[THREAT_FH_FAR];
    for (int i = 0; i < p->count; ++i) {
        ThreatFloor *f = &p->floors[i];
        for (int line = 0; line < THREAT_LINE_COUNT; ++line) f->lo[line] = f->hi[line] = 0;
        if (f->chain == mine) f->hi[THREAT_DASH] = c->dash;
        for (int hop = 0; hop < 2; ++hop) {
            float far = land[hop ? THREAT_FH_FAR : THREAT_SH_FAR][i], near = land[hop ? THREAT_FH_NEAR : THREAT_SH_NEAR][i];
            if (far == THREAT_NONE) continue;
            float lo = near == THREAT_NONE || near < 0 ? 0 : near;
            if (far > lo) {
                f->lo[hop ? THREAT_FH : THREAT_SH] = lo;
                f->hi[hop ? THREAT_FH : THREAT_SH] = far;
            }
        }
        if (stood && ThreatLines_Platform(stood) && f->chain != mine && f->h < 0 && land[THREAT_DROP_FAR][i] != THREAT_NONE &&
            land[THREAT_DROP_FAR][i] > 0)
            f->hi[THREAT_DROP] = land[THREAT_DROP_FAR][i];
    }
}
/* Whether floor g catches line m before it reaches floor f: g isn't f's floor,
 * it's above f, and the line comes down from higher than g. A hop can't pass
 * down through a platform, and the drop only skips the one it left. */
static inline bool ThreatLines_Catches(const ThreatPlan *p, const ThreatFloor *g, const ThreatFloor *f, int m) {
    return g->chain != f->chain && g->h > f->h && g->h < p->ceiling[m];
}
static inline float ThreatLines_FloorY(const ThreatFloor *f, float x) {
    return f->y0 + (f->y1 - f->y0) * (x - f->x0) / (f->x1 - f->x0);
}
#define THREAT_LINE_WIDTH 18  /* 3 pixels, in sixths. */
#define THREAT_TICK 3.f       /* How far each line's far end rises above it. */
#define THREAT_START_TICK 1.5f /* How far a line's start drops below it. */
static inline int ThreatLines_Vertex(void (*vertex)(float x, float y, GXColor color), float x, float y, GXColor color) {
    if (vertex) vertex(x, y, color);
    return 1;
}
/* Line m from s to e on floor f, cut to the floor's ends and around the floors
 * that catch it first, left to right; side is the way it goes out (1 right),
 * so its far end is e going right and s going left. Without ticks, each piece's
 * ends; with them, a far end that's left whole rises THREAT_TICK, and with
 * start, a near end left whole drops THREAT_START_TICK. */
static inline int ThreatLines_Stretch(const ThreatPlan *p, const ThreatFloor *f, int m, float s, float e, int side,
                                      bool start, bool ticks, void (*vertex)(float x, float y, GXColor color)) {
    GXColor color = ThreatColors[m];
    float far = side > 0 ? e : s, near = side > 0 ? s : e;
    int count = 0;
    if (s < f->x0) s = f->x0;
    if (e > f->x1) e = f->x1;
    for (float at = s; at < e;) {
        for (bool moved = true; moved;) {
            moved = false;
            for (int i = 0; i < p->count; ++i) {
                const ThreatFloor *g = &p->floors[i];
                if (ThreatLines_Catches(p, g, f, m) && g->x0 <= at && at < g->x1) {
                    at = g->x1;
                    moved = true;
                }
            }
        }
        if (at >= e) break;
        float next = e;
        for (int i = 0; i < p->count; ++i) {
            const ThreatFloor *g = &p->floors[i];
            if (ThreatLines_Catches(p, g, f, m) && g->x0 > at && g->x0 < next) next = g->x0;
        }
        if (!ticks) {
            count += ThreatLines_Vertex(vertex, at, ThreatLines_FloorY(f, at), color);
            count += ThreatLines_Vertex(vertex, next, ThreatLines_FloorY(f, next), color);
        } else {
            if (far == at || far == next) {
                float y = ThreatLines_FloorY(f, far);
                count += ThreatLines_Vertex(vertex, far, y, color);
                count += ThreatLines_Vertex(vertex, far, y + THREAT_TICK, color);
            }
            if (start && (near == at || near == next)) {
                float y = ThreatLines_FloorY(f, near);
                count += ThreatLines_Vertex(vertex, near, y, color);
                count += ThreatLines_Vertex(vertex, near, y - THREAT_START_TICK, color);
            }
        }
        at = next;
    }
    return count;
}
/* A planned fighter's lines as GX_LINES vertices to vertex(x, y, color), and
 * how many; with no vertex, only how many, for GXBegin (0: nothing to draw).
 * Floor by floor, the lines from the farthest reaching, each side left then
 * right, then all their ticks in the same order so a tick shows over every
 * line. A held dash's front halves (dir) start at eaten, with no start tick
 * once it's past the line's start, and a run drops the back halves. */
static inline int ThreatLines_Emit(const ThreatAnchor *a, const ThreatPlan *p, void (*vertex)(float x, float y, GXColor color)) {
    int count = 0;
    for (int ticks = 0; ticks < 2; ++ticks)
        for (int i = 0; i < p->count; ++i) {
            const ThreatFloor *f = &p->floors[i];
            u8 order[THREAT_LINE_COUNT];
            for (int m = 0; m < THREAT_LINE_COUNT; ++m) {
                int j = m;
                for (; j > 0 && f->hi[order[j - 1]] < f->hi[m]; --j) order[j] = order[j - 1];
                order[j] = m;
            }
            for (int k = 0; k < THREAT_LINE_COUNT; ++k) {
                int m = order[k];
                if (!(f->hi[m] > f->lo[m])) continue;
                for (int side = -1; side <= 1; side += 2) {
                    if (a->dir && side == -a->dir && !a->back) continue;
                    float near = f->lo[m];
                    bool start = near > 0;
                    if (a->dir && side == a->dir && a->eaten > near) {
                        near = a->eaten;
                        start = false;
                    }
                    if (near >= f->hi[m]) continue;
                    float s = side > 0 ? a->x + near : a->x - f->hi[m], e = side > 0 ? a->x + f->hi[m] : a->x - near;
                    count += ThreatLines_Stretch(p, f, m, s, e, side, start, ticks, vertex);
                }
            }
        }
    return count;
}

#endif
