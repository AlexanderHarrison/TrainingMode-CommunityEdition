#ifndef TM_LASER_LINES_H
#define TM_LASER_LINES_H
/* Fox's and Falco's laser heights, and lines across the stage's floors where a
 * laser flies. Shared by Target Practice (its Hop Peak Lines and Lowest Laser
 * Lines), Low Laser Puff Practice (its Lowest Laser Lines) and Powershield
 * Training (its CPU Hop Peak Lines, Samus's missile's too). How the heights
 * are measured is in src/targets.c's header comment. */
#include "stage_points.h"
#include "peak_dashes.h"

/* Laser heights above TopN, the airborne ECB bottom on the frame before the
 * aerial shot, and the frames from a B press to the aerial shot and between
 * looped shots. Measured by scripts/laser_heights.py, which
 * tests/test_targets.py runs against melee.iso. */
typedef struct Blaster {
    float air, ground, ecb_bottom;
    int delay, loop;
} Blaster;
static const Blaster Blasters[2] = {
    {9.5471f, 7.6407f, 4.4322f, 9, 10},  // Fox
    {9.3201f, 8.0905f, 5.2207f, 12, 16}, // Falco
};

static inline const Blaster *BlasterOf(FighterData *ft) { return &Blasters[ft->kind == FTKIND_FALCO]; }

/* The lowest laser above the floor it's shot from: TopN as far under the
 * floor as the ECB bottom allows, never under the floor itself. */
static inline float LowestLaser(const Blaster *blaster) {
    float height = blaster->air - blaster->ecb_bottom;
    return height > 0 ? height : 0;
}

#define PEAK_LINE_WIDTH 12    // 2 pixels, in sixths.
/* Lines across the stage draw behind the fighters and items, so they never
 * cover a character: from a GObj on GX link LINES_GX_LINK (MATCHGX_4), on pass
 * LINES_GX_PASS only. The match camera draws links 4, 5 (the fighters) and 6
 * (items) a pass at a time, link 4 first in each (Camera_800311EC in the
 * decomp's cm/camera.c), so everything on 5 and 6 draws over these. With no
 * depth test, the stage drawn before them never hides them, and they write no
 * depth, so they hide nothing drawn after. */
#define LINES_GX_LINK MATCHGX_4
#define LINES_GX_PASS 0
#define PEAK_FLOORS 4         // The main floor and up to three platforms.
/* A side platform closer than this to the main floor is sunk: Fountain's
 * settle 0.37 above it, inside the stage, while they're hidden. */
#define SUNK_PLATFORM 1.f

/* The line colors: the OSD palette's (osd_style.c) White to Lavender,
 * TM_COLOR_WHITE + the index, and each one's RGB. */
static const u8 LineColors[TM_TARGETS_COLOR_COUNT][3] = {
    {255, 255, 255}, {255, 70, 70}, {141, 255, 110}, {70, 145, 255}, {255, 240, 0}, {0, 255, 255},
    {255, 80, 255}, {255, 150, 40}, {255, 140, 200}, {160, 100, 255}, {0, 180, 160}, {200, 255, 50},
    {160, 160, 160}, {120, 200, 255}, {200, 160, 255},
};

/* A floor's line in line color `value` (LineColors), at alpha 230,
 * premultiplied. Darker over the main floor (3/5 of each channel), as picked
 * over the side platforms, and lighter over the top platform (halfway to
 * white). */
#define PEAK_ALPHA 230
enum { SHADE_DARK, SHADE_BASE, SHADE_LIGHT };
static inline GXColor ShadedColor(int value, int shade) {
    u8 rgb[3];
    for (int i = 0; i < 3; ++i) {
        int v = LineColors[value][i];
        v = shade == SHADE_DARK ? v * 3 / 5 : shade == SHADE_LIGHT ? v + (255 - v) / 2 : v;
        rgb[i] = v * PEAK_ALPHA / 255;
    }
    return (GXColor){rgb[0], rgb[1], rgb[2], PEAK_ALPHA};
}

/* Each floor's line, from left to right x at its height, and its shade: the
 * main floor at the middle (dark), then each platform FindPlatform finds
 * (left, top, right) above it, a side one (base) only on its side of x = 0,
 * the top one light. */
typedef struct PeakFloor { float left, right, y; int shade; } PeakFloor;
static inline int PeakFloors(PeakFloor *floors) {
    Vec3 ground, at;
    int line, count = 0;
    if (!FindSolidGround(0, &ground, &line)) return 0;
    float left = Stage_GetBlastzoneLeft(), right = Stage_GetBlastzoneRight();
    floors[count++] = (PeakFloor){left, right, ground.Y, SHADE_DARK};
    for (int side = -1; side <= 1; ++side)
        if (FindPlatform(side, &at, &line) && at.Y >= ground.Y + SUNK_PLATFORM)
            floors[count++] = (PeakFloor){side > 0 ? 0 : left, side < 0 ? 0 : right, at.Y,
                                          side ? SHADE_BASE : SHADE_LIGHT};
    return count;
}
static inline void PeakVertex(float x, float y, unsigned rgba) {
    GFX_AddVtx(x, y, 0, (GXColor){rgba >> 24, rgba >> 16, rgba >> 8, rgba});
}
/* `lines` lines over each of `count` floors in one GX_LINES batch, line i at
 * heights[i] above it in line color colors[i], shaded for the floor, and
 * dashed in patterns[i] (PeakDashes) if there are patterns. 2 pixels wide,
 * with no depth test so the stage never hides them. Draw them on
 * LINES_GX_LINK's LINES_GX_PASS, behind the fighters and items. */
static inline void DrawOverFloors(const PeakFloor *floors, int count, int lines, const float *heights,
                                  const int *colors, const PeakPattern *const *patterns) {
    int vertices = 0;
    if (!count) return;
    for (int f = 0; f < count; ++f)
        for (int i = 0; i < lines; ++i)
            vertices += patterns ? PeakDashes(floors[f].left, floors[f].right, 0, patterns[i], 0, 0) : 2;
    event_vars->GFX_Start(vertices, (GFX_Params){.shape = GX_LINES, .size = PEAK_LINE_WIDTH, .no_depth = true});
    for (int f = 0; f < count; ++f)
        for (int i = 0; i < lines; ++i) {
            float y = floors[f].y + heights[i];
            GXColor color = ShadedColor(colors[i], floors[f].shade);
            if (patterns) {
                PeakDashes(floors[f].left, floors[f].right, y, patterns[i],
                           (unsigned)color.r << 24 | color.g << 16 | color.b << 8 | color.a, PeakVertex);
            } else {
                GFX_AddVtx(floors[f].left, y, 0, color);
                GFX_AddVtx(floors[f].right, y, 0, color);
            }
        }
}
// The same over each floor PeakFloors finds now.
static inline void DrawFloorLines(int lines, const float *heights, const int *colors,
                                  const PeakPattern *const *patterns) {
    PeakFloor floors[PEAK_FLOORS];
    DrawOverFloors(floors, PeakFloors(floors), lines, heights, colors, patterns);
}
/* The lowest shot's line (T11) is dash-dotted, so it reads apart from the
 * Threat Range Lines' solid lines on the floors, the hops' dashes and the
 * double jumps' dots (peak_dashes.h): a dash LOW_DASH long from each multiple
 * of LOW_EVERY in x, and a dot (PEAK_DOT) halfway across the gap after it,
 * cut to the line, so they line up from floor to floor and stay put as the
 * camera moves. It's here, not in peak_dashes.h, since only the events draw
 * it, and that header goes into the Gecko codes too. */
#define LOW_DASH 8.f
#define LOW_EVERY 14.f
#define LOW_DOT (LOW_DASH + (LOW_EVERY - LOW_DASH - PEAK_DOT) / 2)
/* The dashes and dots of the line from left to right at y, each one's two
 * ends to vertex(x, y, rgba) if there is one, left first. Returns how many
 * vertices. The dot before the multiple at or before left ends before it. */
static inline int LowDashDots(float left, float right, float y, unsigned rgba,
                              void (*vertex)(float x, float y, unsigned rgba)) {
    int k = (int)(left / LOW_EVERY), count = 0;
    if (k * LOW_EVERY > left) --k;
    for (float x = k * LOW_EVERY; x < right; x += LOW_EVERY) {
        count += PeakDash(x, LOW_DASH, left, right, y, rgba, vertex);
        count += PeakDash(x + LOW_DOT, PEAK_DOT, left, right, y, rgba, vertex);
    }
    return count;
}
/* The lowest shot's line `height` over each floor PeakFloors finds, in line
 * color `value` shaded for the floor, dash-dotted (LowDashDots), in one
 * GX_LINES batch drawn as DrawOverFloors draws. Draw it on LINES_GX_LINK's
 * LINES_GX_PASS, behind the fighters and items. */
static inline void DrawLowestLines(float height, int value) {
    PeakFloor floors[PEAK_FLOORS];
    int count = PeakFloors(floors), vertices = 0;
    if (!count) return;
    for (int f = 0; f < count; ++f) vertices += LowDashDots(floors[f].left, floors[f].right, 0, 0, 0);
    event_vars->GFX_Start(vertices, (GFX_Params){.shape = GX_LINES, .size = PEAK_LINE_WIDTH, .no_depth = true});
    for (int f = 0; f < count; ++f) {
        GXColor color = ShadedColor(value, floors[f].shade);
        LowDashDots(floors[f].left, floors[f].right, floors[f].y + height,
                    (unsigned)color.r << 24 | color.g << 16 | color.b << 8 | color.a, PeakVertex);
    }
}
/* The lowest laser's line over each floor, for Fox or Falco, in line color
 * `value`. */
static inline void DrawLowestLaserLines(FighterData *ft, int value) {
    DrawLowestLines(LowestLaser(BlasterOf(ft)), value);
}

#endif
