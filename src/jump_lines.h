#ifndef TM_JUMP_LINES_H
#define TM_JUMP_LINES_H
/* Hop Peak Lines and Double Jump Height, for any character. Shared by Target
 * Practice and Grabs-ercise, whose Jump Lines submenu saves to Target
 * Practice's rows. Fox's and Falco's lines are their lasers (laser_jumps.h):
 * where a laser shot at the jump's peak flies. Everyone else's are the top of
 * the character: the highest its hurtboxes reach in a short hop, a full hop or
 * a double jump, measured from the ISO by scripts/jump_tops.py. See
 * docs/JUMP-LINES.md. */
#include "laser_jumps.h"

/* The top of each character's highest hurtbox, at its highest: a short hop's
 * and a full hop's above the floor they're from, and a double jump's above
 * where the fighter was the frame before it. By internal kind, Mario to Roy
 * (Nana's is Popo's). Fox's and Falco's are measured too, but their lines are
 * their lasers. scripts/jump_tops.py prints this, and tests/test_grabercise.py
 * checks it against the ISO. */
static const float JumpTops[FTKIND_ROY + 1][3] = {
    {25.4237f, 43.3278f, 38.9203f}, // Mario
    {25.0705f, 46.1507f, 54.0952f}, // Fox
    {33.9823f, 55.2353f, 42.4083f}, // Captain Falcon
    {42.2896f, 64.4716f, 48.7423f}, // Donkey Kong
    {25.3591f, 38.8591f, 36.5262f}, // Kirby
    {32.2201f, 53.1518f, 49.5578f}, // Bowser
    {29.1737f, 48.5832f, 37.7470f}, // Link
    {37.0045f, 46.8346f, 50.8249f}, // Sheik
    {24.5971f, 47.2981f, 58.2953f}, // Ness
    {29.7162f, 44.5961f, 45.0419f}, // Peach
    {23.5029f, 45.6377f, 43.1270f}, // Popo
    {23.5029f, 45.6377f, 43.1270f}, // Nana
    {26.6645f, 44.0673f, 41.3656f}, // Pikachu
    {36.9225f, 48.5216f, 36.8018f}, // Samus
    {34.4728f, 49.9826f, 73.2571f}, // Yoshi
    {20.5160f, 31.8654f, 35.2330f}, // Jigglypuff
    {28.3362f, 49.0384f, 75.0781f}, // Mewtwo
    {31.3827f, 59.5988f, 47.1998f}, // Luigi
    {31.1105f, 52.1510f, 41.6699f}, // Marth
    {31.7808f, 44.7618f, 34.0110f}, // Zelda
    {26.0926f, 48.2323f, 36.3828f}, // Young Link
    {25.5337f, 43.4378f, 38.9204f}, // Dr. Mario
    {28.6339f, 68.5523f, 56.8650f}, // Falco
    {23.4494f, 43.9308f, 43.2639f}, // Pichu
    {21.0790f, 39.0790f, 37.0115f}, // Mr. Game & Watch
    {38.2677f, 46.8679f, 37.3939f}, // Ganondorf
    {26.9420f, 47.2681f, 34.6894f}, // Roy
};
/* Kirby and Jigglypuff jump five times in the air, each from its own speed
 * (ftCo_800D74A4), so each has its own height; JumpTops' double jump is the
 * first. */
#define JUMP_LINES_MULTI 5
static const float MultiJumpTops[2][JUMP_LINES_MULTI] = {
    {36.5262f, 35.9975f, 29.3190f, 25.3803f, 20.8078f}, // Kirby
    {35.2330f, 33.0935f, 29.6485f, 26.6178f, 23.7931f}, // Jigglypuff
};
/* Kirby's and Jigglypuff's jumps in the air, JumpAerialF1 to F5, are their
 * first states after the common ones; Kirby's next five are the same jumps
 * (the decomp's JumpAerialF1Met to F5Met). */
#define MULTI_JUMP_FIRST 341

static inline bool JumpLines_Lasers(const FighterData *ft) {
    return ft->kind == FTKIND_FOX || ft->kind == FTKIND_FALCO;
}
static inline bool JumpLines_Cast(const FighterData *ft) { return ft->kind >= 0 && ft->kind <= FTKIND_ROY; }

/* Apex rise for a jump that applies gravity before moving from its first
 * frame: a double jump (ftCo_JumpAerial_Phys). */
static inline float Rise(float velocity, float gravity) {
    float height = 0;
    if (gravity <= 0) return 0;
    for (int i = 0; i < 256; ++i) {
        velocity -= gravity;
        if (velocity <= 0) break;
        height += velocity;
    }
    return height;
}
// A double jump sets its own speed, so it rises this much from anywhere.
static inline float DoubleJumpRise(FighterData *ft) {
    return Rise(ft->attr.jump_v_initial_velocity * ft->attr.air_jump_v_multiplier, ft->attr.gravity);
}
/* A full hop's apex above the floor, with no B on its first frame: that frame
 * rises the whole speed (ftCo_Jump_Phys skips its gravity, see Jump), then it
 * rises as a double jump does. A double jump sets its own speed, so it goes
 * highest from there. */
static inline float FullHopApex(FighterData *ft) {
    float velocity = ft->attr.jump_v_initial_velocity;
    return velocity + Rise(velocity, ft->attr.gravity);
}

/* One fighter's lines: the heights, for the kind they were measured for, and
 * Double Jump Height's line from frame to frame. */
typedef struct JumpLines {
    int kind;           // -1 until measured.
    float hops[2];      // A short hop's and a full hop's line, above the floor.
    float dj_rise;      // Fox and Falco: a double jump's rise.
    float highest;      // The highest double jump's line above the floor: from a full hop's apex.
    bool ready;         // The double jump could come last frame.
    bool frozen;        // It came: the line holds at `held` until the fighter lands.
    float held;
} JumpLines;

static inline void JumpLines_Reset(JumpLines *lines) {
    lines->kind = -1;
    lines->ready = lines->frozen = false;
}
/* Measure the fighter's lines, again only when its kind changes (Zelda and
 * Sheik swap in the match). Fox's and Falco's are walked from the live
 * attributes: the highest laser each hop can shoot (PeakPress), and the
 * double jump's rise. The highest double jump is one from a full hop's apex
 * (FullHopApex, from the live attributes too): its laser line for Fox and
 * Falco, and everyone else's top at its highest (JumpTops' double jump, which
 * is Kirby's and Jigglypuff's first jump in the air). */
static inline void JumpLines_Measure(JumpLines *lines, FighterData *ft) {
    if (lines->kind == ft->kind) return;
    lines->kind = ft->kind;
    lines->hops[0] = lines->hops[1] = lines->dj_rise = lines->highest = 0;
    if (JumpLines_Lasers(ft)) {
        const Blaster *blaster = BlasterOf(ft);
        PeakPress(ft, blaster, ft->attr.hop_v_initial_velocity, &lines->hops[0]);
        PeakPress(ft, blaster, ft->attr.jump_v_initial_velocity, &lines->hops[1]);
        lines->dj_rise = DoubleJumpRise(ft);
        lines->highest = FullHopApex(ft) + lines->dj_rise + blaster->air;
    } else if (JumpLines_Cast(ft)) {
        lines->hops[0] = JumpTops[ft->kind][0];
        lines->hops[1] = JumpTops[ft->kind][1];
        lines->highest = FullHopApex(ft) + JumpTops[ft->kind][2];
    }
}
/* The next jump in the air's line above TopN now: a laser at a double jump's
 * peak for Fox and Falco, the top of the character for everyone else, Kirby's
 * and Jigglypuff's for the jump they're on (their first in the air comes with
 * one jump used). */
static inline float JumpLines_DoubleJump(const JumpLines *lines, const FighterData *ft) {
    if (JumpLines_Lasers(ft)) return lines->dj_rise + BlasterOf((FighterData *)ft)->air;
    if (ft->kind == FTKIND_KIRBY || ft->kind == FTKIND_JIGGLYPUFF) {
        int jump = ft->jump.jumps_used > 1 ? ft->jump.jumps_used - 1 : 0;
        if (jump >= JUMP_LINES_MULTI) jump = JUMP_LINES_MULTI - 1;
        return MultiJumpTops[ft->kind == FTKIND_JIGGLYPUFF][jump];
    }
    return JumpLines_Cast(ft) ? JumpTops[ft->kind][2] : 0;
}
static inline float JumpLines_DoubleJumpLine(const JumpLines *lines, const FighterData *ft) {
    return ft->phys.pos.Y + JumpLines_DoubleJump(lines, ft);
}

/* Side-Bs that leave the fighter helpless in the air (they enter FallSpecial,
 * ftCo_80096900): Fox's and Falco's, Captain Falcon's and Ganondorf's, the
 * Ice Climbers', Yoshi's and Zelda's. */
static inline bool SideBHelpless(int kind) {
    return kind == FTKIND_FOX || kind == FTKIND_FALCO || kind == FTKIND_FALCON || kind == FTKIND_GANONDORF ||
           kind == FTKIND_POPO || kind == FTKIND_NANA || kind == FTKIND_YOSHI || kind == FTKIND_ZELDA;
}
/* In the air with a jump left, and able to use it later: not helpless, air
 * dodging (it ends helpless), on the ledge, dead or on the revival platform,
 * or in an up-B or a side-B that ends helpless. A move's states all carry its
 * attack kind (Fighter_ChangeMotionState sets atk_kind from each state's move
 * ID), so every character's up-B is ATKKIND_SPECIALHI. Every up-B ends
 * helpless or on the ground but Yoshi's Egg Throw and Jigglypuff's Sing. */
static inline bool JumpLines_Ready(const FighterData *ft) {
    int state = ft->state_id;
    if (!ft->phys.air_state || ft->jump.jumps_used >= ft->attr.max_jumps) return false;
    if (state <= ASID_REBIRTHWAIT || (state >= ASID_FALLSPECIAL && state <= ASID_FALLSPECIALB) ||
        state == ASID_ESCAPEAIR || (state >= ASID_CLIFFCATCH && state <= ASID_CLIFFESCAPEQUICK))
        return false;
    if (ft->atk_kind == ATKKIND_SPECIALHI) return ft->kind == FTKIND_YOSHI || ft->kind == FTKIND_JIGGLYPUFF;
    return ft->atk_kind != ATKKIND_SPECIALS || !SideBHelpless(ft->kind);
}
/* A jump in the air's first state: JumpAerialF or B, or Kirby's and
 * Jigglypuff's own (MULTI_JUMP_FIRST). */
static inline bool JumpLines_AirJump(const FighterData *ft) {
    int state = ft->state_id;
    if (state == ASID_JUMPAERIALF || state == ASID_JUMPAERIALB) return true;
    int jumps = ft->kind == FTKIND_KIRBY ? 2 * JUMP_LINES_MULTI : ft->kind == FTKIND_JIGGLYPUFF ? JUMP_LINES_MULTI : 0;
    return state >= MULTI_JUMP_FIRST && state < MULTI_JUMP_FIRST + jumps;
}
/* Each frame, after the fighters move: the jump comes on the frame its state
 * starts, the frame after it was last ready, and the line holds at last
 * frame's height, the one the jump peaks at, until the fighter lands, grabs
 * the ledge or dies. A jump left after it (Kirby's and Jigglypuff's), or the
 * jump coming back (it does on the ledge), shows the line live again. */
static inline void JumpLines_Track(JumpLines *lines, FighterData *ft) {
    int state = ft->state_id;
    bool ready = JumpLines_Ready(ft);
    if (ready)
        lines->frozen = false;
    else if (lines->ready && JumpLines_AirJump(ft))
        lines->frozen = true;
    else if (!ft->phys.air_state || state <= ASID_REBIRTHWAIT ||
             (state >= ASID_CLIFFCATCH && state <= ASID_CLIFFESCAPEQUICK))
        lines->frozen = false;
    if (ready) lines->held = JumpLines_DoubleJumpLine(lines, ft);
    lines->ready = ready;
}

/* The line colors' names (their RGB is LineColors, in laser_lines.h), after
 * Off: Target Practice's Lowest Laser Lines lists them all, and the hop color
 * rows, Target Practice's and Grabs-ercise's, from White (LineColorText + 1). */
static const char *LineColorText[TM_TARGETS_LOW_LINE_COUNT] = {
    "Off", "White", "Red", "Green", "Blue", "Yellow", "Cyan", "Magenta", "Orange", "Pink", "Purple", "Teal", "Lime",
    "Gray", "Sky Blue", "Lavender"
};
// A hop's color: its row's, Orange (FF9628) and Teal (00B4A0) unless picked otherwise.
static inline int JumpLines_HopColor(int value, int hop) {
    if (value < 0 || value >= TM_TARGETS_COLOR_COUNT)
        value = hop ? TM_TARGETS_FH_COLOR_DEFAULT : TM_TARGETS_SH_COLOR_DEFAULT;
    return value;
}
/* How far out from the middle the double jump's dots go at most, whatever
 * the blast zones: a multiple of PEAK_DOT_EVERY, past every legal stage's. */
#define JUMP_LINES_DOTS_REACH 1200.f
/* A densely dotted line (PeakDots) at y from blast zone to blast zone, as the
 * main floor's Hop Peak Lines go, in line color `color` (the Global Overlays
 * page's Double Jump Lines, TM_LINE_DOUBLE_JUMP: red unless picked otherwise)
 * in `shade`. One GX_LINES batch, 2 pixels wide, over everything if on_top,
 * and otherwise behind fighters and items (DrawOverFloors). */
static inline void JumpLines_DrawDots(float y, int color, int shade, bool on_top) {
    if (color < 0 || color >= TM_TARGETS_COLOR_COUNT) color = TM_LINE_DOUBLE_JUMP_DEFAULT;
    float left = Stage_GetBlastzoneLeft(), right = Stage_GetBlastzoneRight();
    if (left < -JUMP_LINES_DOTS_REACH) left = -JUMP_LINES_DOTS_REACH;
    if (right > JUMP_LINES_DOTS_REACH) right = JUMP_LINES_DOTS_REACH;
    GXColor c = ShadedColor(color, shade);
    int count = PeakDashes(left, right, y, &PeakDots, 0, 0);
    if (!count) return;
    event_vars->GFX_Start(count, (GFX_Params){.shape = GX_LINES, .size = PEAK_LINE_WIDTH, .no_depth = on_top});
    PeakDashes(left, right, y, &PeakDots, (unsigned)c.r << 24 | c.g << 16 | c.b << 8 | c.a, PeakVertex);
}
/* Hop Peak Lines: each hop's dashed line over each floor (DrawOverFloors, in
 * laser_lines.h), in its row's color, darker over the main floor and lighter
 * over the top platform; the short hop's dashes short and close together, the
 * full hop's long and far apart (peak_dashes.h). Then, above them all, the
 * highest a double jump goes: from a full hop's apex off the highest floor
 * there is now (the top platform, Stadium's side ones, or the main floor),
 * dotted like Double Jump Height's line, in line color `dj_color` lightened as
 * over the top platform. All of them behind fighters and items, so they don't
 * cover the characters, as the Hop Peak Lines Gecko codes draw them. */
static inline void JumpLines_DrawHops(const JumpLines *lines, int short_color, int full_color, int dj_color) {
    int colors[2] = {JumpLines_HopColor(short_color, 0), JumpLines_HopColor(full_color, 1)};
    const PeakPattern *patterns[2] = {&PeakShortHop, &PeakFullHop};
    PeakFloor floors[PEAK_FLOORS];
    int count = PeakFloors(floors);
    DrawOverFloors(floors, count, 2, lines->hops, colors, patterns, false);
    if (!count || lines->highest <= 0) return;
    float top = floors[0].y;
    for (int f = 1; f < count; ++f)
        if (floors[f].y > top) top = floors[f].y;
    JumpLines_DrawDots(top + lines->highest, dj_color, SHADE_LIGHT, false);
}
/* Double Jump Height: a densely dotted line from blast zone to blast zone, live
 * while the jump can come and held once it has, in line color `color` as it
 * is (JumpLines_DrawDots), over everything, as its Gecko code draws it. */
static inline void JumpLines_DrawDoubleJump(const JumpLines *lines, const FighterData *ft, int color) {
    if (JumpLines_Ready(ft)) JumpLines_DrawDots(JumpLines_DoubleJumpLine(lines, ft), color, SHADE_BASE, true);
    else if (lines->frozen) JumpLines_DrawDots(lines->held, color, SHADE_BASE, true);
}

#endif
