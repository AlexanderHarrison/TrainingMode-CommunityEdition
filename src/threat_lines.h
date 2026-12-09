#ifndef THREAT_LINES_H
#define THREAT_LINES_H
/* Threat Range Lines (T11), a global overlay: colored lines on the floors
 * around each fighter, as far as its burst movement reaches on each. Cyan is
 * its dash, orange a short hop out of a dash, teal a full hop out of a dash and
 * green a platform drop, each over a black outline so it shows on any stage.
 * All but the drop's are the Global Overlays page's line colors (TMLine), which
 * Training Mode passes to ThreatLines_Emit; the Gecko codes draw the defaults
 * (ThreatColors). Each hop's line runs from its shortest landing (a fast
 * fall on the first frame it can, holding back) to its farthest (no fast fall,
 * holding forward), with a short tick down where it starts and a taller one up
 * where it ends; a line that reaches back to the fighter has no start tick. Each
 * is mirrored behind the fighter: a burst the other way covers the same ground.
 * The longest is drawn first, so the shorter ones show on top, and the dash
 * over all of them.
 *
 * In a run (ThreatLines_PlanRun) they follow the fighter instead, ahead of it
 * only, and show what it can do from the run at its speed now: a short hop
 * (orange) and a wavedash (magenta, on its own floor). A short or full hop
 * and a double jump (red) was one too, and is commented out. Each runs from landing as far back as it can
 * (holding back) to as far forward (holding forward), which can be behind the
 * fighter, with the start tick at the back end. In a dash the hops and the
 * wavedash follow it the same way, at the dash's speed, with the full hop
 * (teal) too, so a jump late in the dash still
 * lands inside them; the dash's own line stays where it started.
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
 * lag. A dash's own line is held where the dash started, both ways, its front
 * half eaten up to the fighter as it goes, while its other lines follow the
 * fighter. A run's lines follow the fighter. A jump or wavedash out of either
 * keeps the following lines where it pressed jump. Knockback and teching hide
 * them until the fighter is on the ground again.
 *
 * The flights (ThreatLines_Fly, and in a run or dash ThreatLines_RunLaunch,
 * ThreatLines_DoubleJump and ThreatLines_Wavedash) are scripts/threat_ranges.py's, from
 * docs/THREAT-RANGE-LINES.md: the fighter's own attributes, and this table for
 * what the game can't give at run time.
 *
 * The Threat Range Lines Gecko codes (slippi-gecko-codes/threat-range-lines)
 * include it too, so it uses no Training Mode globals, and calls only
 * GrColl_CheckIfLineEnabled, which they define as its address. Include MexTK
 * first. */

/* The lines. A run's or dash's short hop is THREAT_SH and a dash's full hop
 * THREAT_FH, and THREAT_WD is in a run or a dash. THREAT_DJ was a run's double
 * jump, which isn't drawn (it's commented out in ThreatLines_PlanRun), but it
 * keeps its place and color in case it comes back. */
enum ThreatLine { THREAT_DASH, THREAT_SH, THREAT_FH, THREAT_DROP, THREAT_DJ, THREAT_WD, THREAT_LINE_COUNT };

/* What a running game can't give: how far the dash goes before it would become
 * a run; where (past where the dash started) and how fast a hop out of it
 * leaves the ground, on the earliest dash frame with the fastest takeoff; the
 * ECB's bottom above the feet from the 10th airborne frame, while JumpF plays
 * and once Fall does; JumpF's length; and the same for the double jump
 * (JumpAerialF): its ECB's bottom from its 10th frame and its length, both 0
 * for those who'd get no double jump line if it came back. Kirby's and Jigglypuff's are
 * several jumps, and Ness's, Peach's, Yoshi's and Mewtwo's rise by their
 * animation (ftCo_JumpAerial_CheckInput), not the common physics. */
typedef struct ThreatChar {
    float dash, takeoff_x, takeoff_vx, ecb_jump, ecb_fall, jump_frames, ecb_dj, dj_frames;
} ThreatChar;
/* scripts/threat_ranges.py prints this table, by internal kind (FTKIND_*);
 * Nana's row is Popo's. tests/test_threat_lines.py checks it against the
 * script on melee.iso. */
static const ThreatChar ThreatChars[FTKIND_ROY + 1] = {
    {13.5f, 4.7999997f, 1.5f, 3.671915f, 3.5800233f, 55.0f, 3.0590177f, 60.0f}, // Mario
    {21.76f, 4.82f, 1.7f, 5.1119576f, 3.8800416f, 40.0f, 6.1357656f, 50.0f}, // Fox
    {32.059998f, 12.059999f, 2.1f, 2.8554323f, 2.370995f, 35.0f, 5.21289f, 50.0f}, // Captain Falcon
    {22.400003f, 5.8400006f, 1.6f, 0.0f, 0.0f, 35.0f, 0.0f, 35.0f}, // Donkey Kong
    {15.399998f, 3.2400002f, 1.4f, 0.0f, 0.0f, 52.0f, 0.0f, 0.0f}, // Kirby
    {16.159998f, 4.58f, 1.0f, 3.5759363f, 3.885522f, 50.0f, 4.1260734f, 50.0f}, // Bowser
    {14.300001f, 5.0999994f, 1.2f, 6.086316f, 5.959044f, 40.0f, 5.172786f, 55.0f}, // Link
    {10.8f, 4.1400003f, 1.4f, 5.2150717f, 4.087361f, 45.0f, 4.4896226f, 50.0f}, // Sheik
    {16.759998f, 3.9999998f, 1.3f, 0.55297554f, 0.7201046f, 60.0f, 0.0f, 0.0f}, // Ness
    {18.2f, 3.6f, 1.05f, 1.3170518f, 2.4717653f, 50.0f, 0.0f, 0.0f}, // Peach
    {16.799997f, 3.7799995f, 1.4f, 1.4508437f, 2.596344f, 18.0f, 1.4506004f, 18.0f}, // Popo
    {16.799997f, 3.7799995f, 1.4f, 1.4508437f, 2.596344f, 18.0f, 1.4506004f, 18.0f}, // Nana
    {21.599998f, 4.3199997f, 1.8f, 3.241913f, 2.1298864f, 45.0f, 1.3077564f, 60.0f}, // Pikachu
    {11.340001f, 4.86f, 1.3f, 1.9968921f, 3.4036605f, 40.0f, 3.7322667f, 48.0f}, // Samus
    {18.960001f, 5.210001f, 1.5f, 1.2504041f, 2.2200735f, 40.0f, 0.0f, 0.0f}, // Yoshi
    {12.460001f, 4.3899994f, 1.29f, 0.0f, 0.0f, 52.0f, 0.0f, 0.0f}, // Jigglypuff
    {23.799995f, 5.7999997f, 1.4f, 0.76141775f, 1.4409264f, 60.0f, 0.0f, 0.0f}, // Mewtwo
    {12.06f, 4.7000003f, 0.75f, 4.1729856f, 4.0685654f, 55.0f, 3.4763558f, 60.0f}, // Luigi
    {24.599997f, 5.4000006f, 1.2f, 3.6410422f, 3.8175082f, 45.0f, 4.636203f, 50.0f}, // Marth
    {15.4000025f, 3.0000002f, 0.84000003f, 1.6571141f, 2.7076304f, 50.0f, 1.5029131f, 50.0f}, // Zelda
    {17.760002f, 5.6000004f, 1.2f, 4.6976047f, 4.6703053f, 40.0f, 4.021697f, 55.0f}, // Young Link
    {13.5f, 4.7999997f, 1.5f, 3.6719148f, 3.5668864f, 55.0f, 3.0161746f, 60.0f}, // Dr. Mario
    {15.799999f, 7.1800003f, 1.7f, 3.8404896f, 4.4457307f, 40.0f, 6.895456f, 50.0f}, // Falco
    {20.64f, 4.2f, 1.7599999f, 2.2894182f, 2.2594533f, 45.0f, 1.5069447f, 60.0f}, // Pichu
    {10.5f, 4.7999997f, 1.5f, 0.6347489f, 1.4936426f, 60.0f, 0.17848212f, 70.0f}, // Mr. Game & Watch
    {18.900003f, 6.5800004f, 1.335f, 3.6171963f, 2.4755774f, 35.0f, 5.4616528f, 50.0f}, // Ganondorf
    {22.330002f, 5.56f, 1.2f, 3.4718525f, 3.594687f, 45.0f, 4.3501315f, 50.0f}, // Roy
};
/* The lines' default colors, the OSD palette's (OSD_PaletteColor) Cyan,
 * Orange, Teal, Green, Red and Magenta, premultiplied at THREAT_LINE_ALPHA as
 * GFX_AddVtx expects, and the outline's black under them. Training Mode draws
 * each line but the drop in its line color instead (TMLine). */
#define THREAT_LINE_ALPHA 230
#define THREAT_COLOR(rgb) {(u8)(((rgb) >> 16 & 255) * THREAT_LINE_ALPHA / 255),     (u8)(((rgb) >> 8 & 255) * THREAT_LINE_ALPHA / 255), (u8)(((rgb) & 255) * THREAT_LINE_ALPHA / 255), THREAT_LINE_ALPHA}
static const GXColor ThreatColors[THREAT_LINE_COUNT] = {
    THREAT_COLOR(0x00FFFF), THREAT_COLOR(0xFF9628), THREAT_COLOR(0x00B4A0), THREAT_COLOR(0x8DFF6E),
    THREAT_COLOR(0xFF4646), THREAT_COLOR(0xFF50FF),
};
static const GXColor ThreatOutline = THREAT_COLOR(0x000000);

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
/* A flight's start (threat_ranges.py's launch()): where (past the anchor) and
 * how fast, the stick held (1 forward, -1 back), whether it fast falls the
 * first frame it can (once it's falling: ftCommon_CheckFallFast), whether its
 * first frame skips physics (a jump from the ground: ftCo_Jump_Phys), whether
 * Fall starting holds the speed to aerial_drift_max (ftCommon_ClampAirDrift;
 * FallAerial after a double jump doesn't), and its animation's length and its
 * ECB's bottom from the 10th airborne frame (the table's ecb_fall after). */
typedef struct ThreatLaunch {
    float x, vx, vy, stick, frames, ecb;
    bool fast, skip, clamp;
} ThreatLaunch;
/* A flight in progress: where and how fast, its airborne frame, and whether
 * it's fast falling. */
typedef struct ThreatBody {
    float x, y, vx, vy;
    int k;
    bool fast;
} ThreatBody;
static inline void ThreatLines_Start(ThreatBody *b, const ThreatLaunch *l) {
    b->x = l->x;
    b->y = 0;
    b->vx = l->vx;
    b->vy = l->vy;
    b->k = 0;
    b->fast = false;
}
/* One frame of a flight (threat_ranges.py's step()), and its ECB's bottom:
 * the fast fall or gravity to terminal velocity, then the drift
 * (ft_80084DB0), then the move. The ECB's bottom is the feet for the first 9
 * frames (ftCommon_8007D5D4) and while rising. */
static inline float ThreatLines_Step(const FighterData *ft, const ThreatChar *c, const ThreatLaunch *l, ThreatBody *b) {
    int k = ++b->k;
    if (!(l->skip && k == 1)) {
        float max = ft->attr.aerial_drift_max;
        if (l->clamp && k - 1 == l->frames && (b->vx > max || b->vx < -max)) b->vx = b->vx > 0 ? max : -max;
        if (l->fast && !b->fast && b->vy < 0) b->fast = true;
        if (b->fast) b->vy = -ft->attr.fastfall_velocity;
        else {
            b->vy = b->vy - ft->attr.gravity;
            if (b->vy < -ft->attr.terminal_velocity) b->vy = -ft->attr.terminal_velocity;
        }
        b->vx = b->vx + ThreatLines_Drift(ft, b->vx, l->stick);
    }
    b->x = b->x + b->vx;
    b->y = b->y + b->vy;
    if (k >= THREAT_ECB_LOCK && b->vy < 0) return b->y + (k - 1 < l->frames ? l->ecb : c->ecb_fall);
    return b->y;
}
/* One flight, frame by frame, as threat_ranges.py's fly_launch(): into land,
 * where it comes down onto each of count heights (above where it left the
 * ground), or THREAT_NONE; returns the highest its ECB's bottom gets. It
 * lands on a height when its ECB's bottom crosses it going down, from above. */
static inline float ThreatLines_FlyLaunch(const FighterData *ft, const ThreatChar *c, const ThreatLaunch *l,
                                          const float *heights, int count, float *land) {
    ThreatBody b;
    ThreatLines_Start(&b, l);
    float prev = 0, apex = 0, lowest = 0;
    for (int i = 0; i < count; ++i) {
        land[i] = THREAT_NONE;
        if (heights[i] < lowest) lowest = heights[i];
    }
    for (int k = 1; k < THREAT_FLY_FRAMES; ++k) {
        float bottom = ThreatLines_Step(ft, c, l, &b);
        if (bottom > apex) apex = bottom;
        if (b.vy < 0)
            for (int i = 0; i < count; ++i)
                if (land[i] == THREAT_NONE && prev > heights[i] && bottom <= heights[i]) land[i] = b.x;
        prev = bottom;
        if (b.vy < 0 && bottom < lowest) break;
    }
    return apex;
}
/* The standing flights (threat_ranges.py's stand_launch()): a hop leaves the
 * ground from the table's takeoff. The drop (ftCo_8009A228, Pass) starts from
 * standing, falling at PlCo 0x46C, with physics from its first frame. */
static inline float ThreatLines_Fly(const FighterData *ft, const ThreatChar *c, int flight, const float *heights,
                                    int count, float *land) {
    ThreatLaunch l;
    bool near = flight == THREAT_SH_NEAR || flight == THREAT_FH_NEAR;
    bool full = flight == THREAT_FH_FAR || flight == THREAT_FH_NEAR;
    l.stick = near ? -1 : 1;
    l.fast = near;
    if (flight == THREAT_DROP_FAR) {
        l.x = l.vx = l.frames = 0;
        l.vy = (**stc_ftcommon).x46c;
        l.ecb = c->ecb_fall;
        l.skip = l.clamp = false;
    } else {
        l.x = c->takeoff_x;
        l.vx = c->takeoff_vx;
        l.vy = full ? ft->attr.jump_v_initial_velocity : ft->attr.hop_v_initial_velocity;
        l.frames = c->jump_frames;
        l.ecb = c->ecb_jump;
        l.skip = l.clamp = true;
    }
    return ThreatLines_FlyLaunch(ft, c, &l, heights, count, land);
}

/* A product that a sum uses, kept from fusing with it into a multiply-add,
 * which rounds once: threat_ranges.py rounds the product, then the sum. */
static inline float ThreatLines_Round(float v) {
    __asm__("" : "+f"(v));
    return v;
}
/* ftCommon_CalcGroundAccel_Deaccel's step toward 0. */
static inline float ThreatLines_Deaccel(float v, float friction) {
    if ((friction < 0 ? -friction : friction) > (v < 0 ? -v : v)) return -v;
    return v > 0 ? -friction : friction;
}
/* frames of ground friction from ground speed *gr (threat_ranges.py's slide()),
 * as jumpsquat and the landings slow down (ft_80084F3C): ground_friction,
 * times PlCo 0x6C above walking speed. Returns how far it goes; *gr is the
 * speed left. */
static inline float ThreatLines_Slide(const FighterData *ft, float *gr, int frames) {
    float x = 0, v = *gr, walk = ft->attr.walk_maximum_velocity;
    for (int i = 0; i < frames; ++i) {
        float friction = ft->attr.ground_friction;
        if (v > walk || v < -walk) friction = ThreatLines_Round(friction * (**stc_ftcommon).friction_mult);
        float acc = ThreatLines_Deaccel(v, friction);
        x = x + (v + acc);
        v = v + acc;
    }
    *gr = v;
    return x;
}
/* A hop out of a run or dash at ground speed v (forward), pressed now
 * (threat_ranges.py's run_launch()): jumpsquat slides, and the hop leaves the
 * ground at that speed times ground_to_air_jump_momentum_multiplier plus the
 * stick's push, held to jump_h_max_velocity (ftCo_800CB110). JumpB's ECB and
 * length are taken as JumpF's. */
static inline void ThreatLines_RunLaunch(ThreatLaunch *l, const FighterData *ft, const ThreatChar *c, float v,
                                         float stick, bool full, bool fast) {
    float gr = v, max = ft->attr.jump_h_max_velocity;
    l->x = ThreatLines_Slide(ft, &gr, (int)ft->attr.jump_startup_time);
    l->vx = ThreatLines_Round(gr * ft->attr.ground_to_air_jump_momentum_multiplier) + stick * ft->attr.jump_h_initial_velocity;
    if (l->vx > max || l->vx < -max) l->vx = l->vx < 0 ? -max : max;
    l->vy = full ? ft->attr.jump_v_initial_velocity : ft->attr.hop_v_initial_velocity;
    l->stick = stick;
    l->frames = c->jump_frames;
    l->ecb = c->ecb_jump;
    l->fast = fast;
    l->skip = l->clamp = true;
}
#define THREAT_PATH_FRAMES 128 /* The longest double jump followed (threat_ranges.py's PATH_FRAMES). */
/* Out of a run at speed v, a short or full hop and a double jump on any frame
 * before it lands, holding forward (far: into land, the farthest landing on
 * each height) or back (near: the farthest back), as threat_ranges.py's
 * double_jump(). Neither fast falls: after the double jump it moves the way
 * the stick holds all the way down, so floating longer goes farther. The
 * double jump (ftCo_JumpAerial_Enter_Basic) replaces the speed with the stick
 * times air_jump_h_multiplier, rises at jump_v_initial_velocity times
 * air_jump_v_multiplier, has physics from its first frame, and locks the ECB
 * again. Its path from where it starts is the same on every frame, so it's
 * followed once, and each frame of each hop tries it from there. Returns the
 * highest its ECB's bottom can get. */
static inline float ThreatLines_DoubleJump(const FighterData *ft, const ThreatChar *c, float v, bool near,
                                           const float *heights, int count, float *land) {
    float stick = near ? -1 : 1, lowest = 0, top = 0, rise = 0;
    for (int i = 0; i < count; ++i) {
        land[i] = THREAT_NONE;
        if (heights[i] < lowest) lowest = heights[i];
    }
    ThreatLaunch l;
    ThreatBody b;
    for (int full = 0; full < 2; ++full) { /* How high either hop gets. */
        ThreatLines_RunLaunch(&l, ft, c, v, stick, full, false);
        ThreatLines_Start(&b, &l);
        for (int k = 1; k < THREAT_PATH_FRAMES && b.vy >= 0; ++k) {
            ThreatLines_Step(ft, c, &l, &b);
            if (b.y > top) top = b.y;
        }
    }
    /* The double jump's own path: how far it's gone and its ECB's bottom,
     * frame by frame, until it falls below every floor from the highest start;
     * it falls from frame fall on. */
    ThreatLaunch dj;
    dj.x = 0;
    dj.vx = stick * ft->attr.air_jump_h_multiplier;
    dj.vy = ThreatLines_Round(ft->attr.jump_v_initial_velocity * ft->attr.air_jump_v_multiplier);
    dj.stick = stick;
    dj.frames = c->dj_frames;
    dj.ecb = c->ecb_dj;
    dj.fast = dj.skip = dj.clamp = false;
    float dx[THREAT_PATH_FRAMES], db[THREAT_PATH_FRAMES], below = lowest - top;
    int n = 0, fall = -1;
    ThreatLines_Start(&b, &dj);
    while (n < THREAT_PATH_FRAMES - 1) {
        float bottom = ThreatLines_Step(ft, c, &dj, &b);
        dx[n] = b.x;
        db[n] = bottom;
        if (bottom > rise) rise = bottom;
        if (b.vy < 0 && fall < 0) fall = n;
        ++n;
        if (b.vy < 0 && bottom < below) break;
    }
    if (fall < 0) return top + rise;
    for (int full = 0; full < 2; ++full) {
        ThreatLines_RunLaunch(&l, ft, c, v, stick, full, false);
        ThreatLines_Start(&b, &l);
        unsigned landed = 0; /* The heights this hop has come down on: no double jump after. */
        float prev = 0;
        for (int k = 1; k < THREAT_PATH_FRAMES; ++k) {
            float x0 = b.x, y0 = b.y; /* The double jump on frame k starts where frame k - 1 left it. */
            for (int i = 0; i < count; ++i) {
                float h = heights[i], reach = x0 + dx[n - 1];
                /* Skip it if it can't get above h, or can't beat the best: its
                 * path only moves one way, so it ends at its farthest. */
                if (landed >> i & 1 || !(y0 + rise > h)) continue;
                if (land[i] != THREAT_NONE && (near ? reach >= land[i] : reach <= land[i])) continue;
                float before = fall ? y0 + db[fall - 1] : y0;
                for (int j = fall; j < n; ++j) {
                    float bottom = y0 + db[j];
                    if (before > h && bottom <= h) {
                        float x = x0 + dx[j];
                        if (land[i] == THREAT_NONE || (near ? x < land[i] : x > land[i])) land[i] = x;
                        break;
                    }
                    before = bottom;
                }
            }
            float bottom = ThreatLines_Step(ft, c, &l, &b);
            if (b.vy < 0)
                for (int i = 0; i < count; ++i)
                    if (prev > heights[i] && bottom <= heights[i]) landed |= 1u << i;
            prev = bottom;
            if (b.vy < 0 && bottom < lowest) break;
        }
    }
    return top + rise;
}
/* The shallowest wavedash's angle: the stick at (75, -23) / 80, 17.1 degrees
 * below level (threat_ranges.py's WD_COS). */
#define THREAT_WD_COS 0.9560542f
/* Out of a run or dash at speed v, a wavedash forward (stick 1) or back (-1), as
 * threat_ranges.py's wavedash(): how far from where jump is pressed it is when
 * it can act. Jumpsquat slides, the air dodge on the frame it leaves the
 * ground replaces the speed with PlCo 0x338 at its angle (ftCo_80099A9C),
 * decays a frame by 0x33C and lands, and the landing (its speed held to
 * grounded_max_horizontal_velocity) slides through its lag, 0x344. */
static inline float ThreatLines_Wavedash(const FighterData *ft, float v, float stick) {
    ftCommonData *common = *stc_ftcommon;
    float gr = v, max = ft->attr.grounded_max_horizontal_velocity;
    float x = ThreatLines_Slide(ft, &gr, (int)ft->attr.jump_startup_time);
    float vx = ThreatLines_Round(common->escapeair_vel * (stick * THREAT_WD_COS) * common->escapeair_veldecaymult);
    x = x + vx;
    gr = vx > max ? max : vx < -max ? -max : vx;
    return x + ThreatLines_Slide(ft, &gr, (int)common->x344);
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
    float dash_x;    /* Where the dash line starts: where the dash started, or x. */
    float eaten;     /* With dash: how far past dash_x it has gone, the dash line's front half that's gone. */
    float speed;     /* With run or dash: how fast it was going the way dir says (a dash's can be negative). */
    int line;        /* The floor line it stood on (coll_data.ground_index). */
    signed char dir; /* The way the run or dash goes, 1 right, -1 left; 0: whole lines. */
    bool dashing;    /* Still on the ground in that dash, so a dash now is a new one only going the other way. */
    bool dash;       /* A dash's lines: its own held at dash_x, the rest a run's (ThreatLines_PlanRun) ahead of x. */
    bool run;        /* A run's lines (ThreatLines_PlanRun), ahead of x only. */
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
/* Whole lines where the fighter stands, or (dir, for ThreatLines_Follow and
 * ThreatLines_Dash) ahead of it. */
static inline void ThreatLines_Place(ThreatAnchor *a, const FighterData *ft, int dir) {
    a->x = a->dash_x = ft->phys.pos.X;
    a->y = ft->phys.pos.Y;
    a->line = ft->coll_data.ground_index;
    a->eaten = 0;
    a->speed = 0;
    a->dir = dir;
    a->dashing = a->dash = a->run = false;
    a->live = true;
}
/* A dash's lines going dir: the dash line held where it started, the same
 * dash's start if it's still going that way (or a new one's here), and the rest
 * following the fighter at its ground speed the way it dashes. */
static inline void ThreatLines_Dash(ThreatAnchor *a, const FighterData *ft, int dir) {
    bool same = a->live && a->dashing && a->dir == dir;
    float start = same ? a->dash_x : ft->phys.pos.X, eaten = same ? a->eaten : 0;
    ThreatLines_Place(a, ft, dir);
    a->dash_x = start;
    a->eaten = eaten;
    a->dashing = a->dash = true;
    a->speed = dir * ft->phys.self_vel_ground.X;
}
/* A run's lines where the fighter is, going the way it moves (the way it
 * faces if it's stopped), at its ground speed (phys.self_vel_ground.X: world
 * space, so it's signed). */
static inline void ThreatLines_Follow(ThreatAnchor *a, const FighterData *ft, int facing) {
    float speed = ft->phys.self_vel_ground.X;
    ThreatLines_Place(a, ft, speed > 0 ? 1 : speed < 0 ? -1 : facing);
    a->run = true;
    a->speed = speed < 0 ? -speed : speed;
}
/* Each frame: place a fighter's lines, and say whether they show.
 * - On the ground they're where it stands.
 * - In the air nothing moves.
 * - Landing lag (ThreatLines_LandingLag) keeps them where they were until it's
 *   actionable: a wavedash slides across them.
 * - A dash (Dash) holds its dash line where it started, facing (dir) the way
 *   it goes, and eats its front half up to the fighter; its hops and wavedash
 *   follow the fighter (ThreatLines_Dash). A dash back is a new dash.
 * - A run (Run, RunDirect, RunBrake and TurnRun) follows the fighter
 *   (ThreatLines_Follow) with its run lines.
 * - Jumpsquat (KneeBend) out of a dash or run keeps holding them, and so does
 *   the jump or wavedash out of it: where it pressed jump, which is where the
 *   following lines were measured from (and the dash line its start).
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
    if (state == ASID_RUN || state == ASID_RUNDIRECT || state == ASID_RUNBRAKE || state == ASID_TURNRUN) {
        ThreatLines_Follow(a, ft, dir);
    } else if (state == ASID_DASH) {
        ThreatLines_Dash(a, ft, dir);
    } else if (a->live && state == ASID_KNEEBEND && (a->dashing || a->run)) {
    } else if (a->live && ThreatLines_LandingLag(ft)) {
        a->dashing = false;
    } else {
        ThreatLines_Place(a, ft, 0);
    }
    float gone = a->dir * (ft->phys.pos.X - a->dash_x);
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
/* Hop line m (THREAT_SH, or THREAT_FH with full) on p's floors, at heights,
 * out of a run or dash at the anchor's speed: from its farthest back landing to
 * its farthest forward, and its ceiling. The back end is the farther back of
 * fast falling the first frame it can and never: the momentum can carry it
 * forward a while, so floating isn't always farther back. */
static inline void ThreatLines_PlanHop(const ThreatAnchor *a, const FighterData *ft, const ThreatChar *c, ThreatPlan *p,
                                       const float *heights, bool full, int m) {
    float far[THREAT_FLOORS], fast[THREAT_FLOORS], floating[THREAT_FLOORS];
    ThreatLaunch l;
    ThreatLines_RunLaunch(&l, ft, c, a->speed, 1, full, false);
    p->ceiling[m] = ThreatLines_FlyLaunch(ft, c, &l, heights, p->count, far);
    ThreatLines_RunLaunch(&l, ft, c, a->speed, -1, full, true);
    ThreatLines_FlyLaunch(ft, c, &l, heights, p->count, fast);
    l.fast = false;
    ThreatLines_FlyLaunch(ft, c, &l, heights, p->count, floating);
    for (int i = 0; i < p->count; ++i) {
        float lo = fast[i] < floating[i] ? fast[i] : floating[i];
        if (far[i] != THREAT_NONE && far[i] > lo) {
            p->floors[i].lo[m] = lo;
            p->floors[i].hi[m] = far[i];
        }
    }
}
/* A run's or a dash's lines on p's floors, at heights (ThreatLines_Plan), out
 * of it at the anchor's speed: the short hop on every floor, then a dash's full
 * hop on every floor, each from its farthest back landing to its farthest
 * forward, and the wavedash on the floor it's on, and a dash's own line there.
 * A run's double jump on every floor is commented out: it wasn't needed in a
 * run. To bring it back, put the block back (it searches the double jump once
 * for each different height), and the tests' Mirror.plan_run with it. */
static inline void ThreatLines_PlanRun(const ThreatAnchor *a, const FighterData *ft, const ThreatChar *c, ThreatPlan *p,
                                       const float *heights, int mine) {
    ThreatLines_PlanHop(a, ft, c, p, heights, false, THREAT_SH);
    if (a->dash) {
        ThreatLines_PlanHop(a, ft, c, p, heights, true, THREAT_FH);
    }
    /* A run's double jump, not drawn:
    else if (c->dj_frames > 0) {
        float unique[THREAT_FLOORS], dj_far[THREAT_FLOORS], dj_near[THREAT_FLOORS];
        u8 which[THREAT_FLOORS];
        int count = 0;
        for (int i = 0; i < p->count; ++i) {
            int u = 0;
            while (u < count && unique[u] != heights[i]) ++u;
            if (u == count) unique[count++] = heights[i];
            which[i] = u;
        }
        p->ceiling[THREAT_DJ] = ThreatLines_DoubleJump(ft, c, a->speed, false, unique, count, dj_far);
        ThreatLines_DoubleJump(ft, c, a->speed, true, unique, count, dj_near);
        for (int i = 0; i < p->count; ++i) {
            ThreatFloor *f = &p->floors[i];
            if (dj_far[which[i]] != THREAT_NONE && dj_far[which[i]] > dj_near[which[i]]) {
                f->lo[THREAT_DJ] = dj_near[which[i]];
                f->hi[THREAT_DJ] = dj_far[which[i]];
            }
        }
    }
    */
    float back = ThreatLines_Wavedash(ft, a->speed, -1), forward = ThreatLines_Wavedash(ft, a->speed, 1);
    for (int i = 0; i < p->count; ++i) {
        ThreatFloor *f = &p->floors[i];
        if (f->chain != mine) continue;
        if (forward > back) {
            f->lo[THREAT_WD] = back;
            f->hi[THREAT_WD] = forward;
        }
        if (a->dash) f->hi[THREAT_DASH] = c->dash;
    }
}
/* A placed fighter's lines on every floor, from the stage as it is now: the
 * flights to each floor line's height (its middle's), the dash and the hops
 * back on the floor it stood on (height 0), the hops on the rest, and the drop
 * on those below the platform it stood on. Each hop reaches from its shortest
 * landing, no less than 0, to its farthest. In a run or a dash,
 * ThreatLines_PlanRun's instead. */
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
        for (int line = 0; line < THREAT_LINE_COUNT; ++line) f->lo[line] = f->hi[line] = 0;
    }
    for (int line = 0; line < THREAT_LINE_COUNT; ++line) p->ceiling[line] = 0;
    if (a->run || a->dash) {
        ThreatLines_PlanRun(a, ft, c, p, heights, mine);
        return;
    }
    for (int flight = 0; flight < THREAT_FLIGHT_COUNT; ++flight)
        apex[flight] = ThreatLines_Fly(ft, c, flight, heights, p->count, land[flight]);
    p->ceiling[THREAT_SH] = apex[THREAT_SH_FAR];
    p->ceiling[THREAT_FH] = apex[THREAT_FH_FAR];
    for (int i = 0; i < p->count; ++i) {
        ThreatFloor *f = &p->floors[i];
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
#define THREAT_OUTLINE_WIDTH 36 /* The outline: 6 pixels, so 1.5 past each side of a line. */
#define THREAT_OUTLINE_REACH 0.25f /* How far it reaches past each piece's ends: about 1.5 pixels on Battlefield. */
#define THREAT_TICK 3.f       /* How far each line's far end rises above it. */
#define THREAT_START_TICK 1.5f /* How far a line's start drops below it. */
/* One piece of a line, (x0, y0) to (x1, y1), as two vertices to vertex (if
 * any). With outline it's ThreatOutline, and THREAT_OUTLINE_REACH longer at
 * each end along the piece, so the outline goes round the ends too. */
static inline int ThreatLines_Piece(void (*vertex)(float x, float y, GXColor color), float x0, float y0, float x1,
                                    float y1, GXColor color, bool outline) {
    if (!vertex) return 2;
    if (outline) {
        color = ThreatOutline;
        if (x0 == x1) {
            float d = y1 > y0 ? THREAT_OUTLINE_REACH : -THREAT_OUTLINE_REACH;
            y0 -= d;
            y1 += d;
        } else {
            float d = x1 > x0 ? THREAT_OUTLINE_REACH : -THREAT_OUTLINE_REACH, rise = (y1 - y0) / (x1 - x0) * d;
            x0 -= d;
            y0 -= rise;
            x1 += d;
            y1 += rise;
        }
    }
    vertex(x0, y0, color);
    vertex(x1, y1, color);
    return 2;
}
/* Line m from s to e on floor f, in colors[m], cut to the floor's ends and
 * around the floors that catch it first, left to right; side is the way it goes out (1 right),
 * so its far end is e going right and s going left. Without ticks, each piece's
 * ends; with them, a far end that's left whole rises THREAT_TICK, and with
 * start, a near end left whole drops THREAT_START_TICK. With outline, each
 * piece's outline (ThreatLines_Piece). */
static inline int ThreatLines_Stretch(const ThreatPlan *p, const ThreatFloor *f, int m, float s, float e, int side,
                                      bool start, bool ticks, void (*vertex)(float x, float y, GXColor color),
                                      const GXColor *colors, bool outline) {
    GXColor color = colors[m];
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
            count += ThreatLines_Piece(vertex, at, ThreatLines_FloorY(f, at), next, ThreatLines_FloorY(f, next), color,
                                       outline);
        } else {
            if (far == at || far == next) {
                float y = ThreatLines_FloorY(f, far);
                count += ThreatLines_Piece(vertex, far, y, far, y + THREAT_TICK, color, outline);
            }
            if (start && (near == at || near == next)) {
                float y = ThreatLines_FloorY(f, near);
                count += ThreatLines_Piece(vertex, near, y, near, y - THREAT_START_TICK, color, outline);
            }
        }
        at = next;
    }
    return count;
}
/* A planned fighter's lines as GX_LINES vertices to vertex(x, y, color), line
 * m in colors[m] (ThreatColors, or the line colors), and how many; with no vertex, only how many, for GXBegin (0: nothing to draw).
 * With outline, their outline instead: the same pieces, black and a little
 * longer, to draw THREAT_OUTLINE_WIDTH wide before the lines, with as many
 * vertices.
 * Floor by floor, the lines from the farthest reaching, each side left then
 * right, then the dash's over them all, then all their ticks in the same order
 * so a tick shows over every line. A run's and a dash's lines are only ahead
 * (dir), each with its start tick, however far back it starts. The dash line
 * starts at dash_x, and a dash's front half (dir) at eaten, with no start tick
 * past the line's start. */
static inline int ThreatLines_Emit(const ThreatAnchor *a, const ThreatPlan *p, void (*vertex)(float x, float y, GXColor color),
                                   const GXColor *colors, bool outline) {
    int count = 0;
    for (int ticks = 0; ticks < 2; ++ticks)
        for (int dash = 0; dash < 2; ++dash)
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
                    if ((m == THREAT_DASH) != dash || !(f->hi[m] > f->lo[m])) continue;
                    for (int side = -1; side <= 1; side += 2) {
                        float near = f->lo[m], x = dash ? a->dash_x : a->x;
                        bool start = near > 0;
                        if (dash) {
                            if (a->dash && side == a->dir && a->eaten > near) {
                                near = a->eaten;
                                start = false;
                            }
                        } else if (a->run || a->dash) {
                            if (side != a->dir) continue;
                            start = true;
                        }
                        if (near >= f->hi[m]) continue;
                        float s = side > 0 ? x + near : x - f->hi[m], e = side > 0 ? x + f->hi[m] : x - near;
                        count += ThreatLines_Stretch(p, f, m, s, e, side, start, ticks, vertex, colors, outline);
                    }
                }
            }
    return count;
}

#endif
