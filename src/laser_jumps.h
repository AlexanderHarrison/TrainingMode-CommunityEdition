#ifndef TM_LASER_JUMPS_H
#define TM_LASER_JUMPS_H
/* Fox's and Falco's hops, walked frame by frame from the fighter's live
 * attributes, and when to press B in one for each laser combo. Shared by
 * Target Practice (its SH pairs, FH Multi Lasers and Hop Peak Lines) and
 * Powershield Training (Falco's Laser Pattern), so both use the same combos.
 * How a jump and a shot are measured is in src/targets.c's header comment. */
#include "laser_lines.h"

#define JUMP_FRAMES 96        // Longer than Fox's or Falco's full hop.
#define MAX_SHOTS 3           // Hi-Hi-Low.

/* Height after each airborne frame of a jump off the ground from `velocity`,
 * frame 1 the first, with B on airborne frame `press` (0 for none) and a
 * fastfall on frame `fastfall` (0 for none). The first frame skips gravity
 * unless B comes on it (see Jumps). ft_80084DB0 checks for a fastfall before
 * gravity (ftCommon_CheckFallFast): it takes only if the fighter was already
 * falling, and from then on the fall is fastfall_velocity every frame.
 * Returns whether it took. */
static inline bool Jump(FighterData *ft, float velocity, int press, int fastfall, float *y) {
    float gravity = ft->attr.gravity, fall = ft->attr.terminal_velocity;
    bool fast = false;
    y[0] = 0;
    for (int frame = 1; frame < JUMP_FRAMES; ++frame) {
        if (frame > 1 || press == 1) {
            if (frame == fastfall && velocity < 0) fast = true;
            if (fast) {
                velocity = -ft->attr.fastfall_velocity;
            } else {
                velocity -= gravity;
                if (velocity < -fall) velocity = -fall;
            }
        }
        y[frame] = y[frame - 1] + velocity;
    }
    return fast;
}
/* B on airborne frame `press` of jump `y` shoots on press + delay and,
 * looped, every Loop after, each from where the fighter was the frame before.
 * Fills `count` heights above the floor, or returns 0 if the fighter lands
 * first or a shot would start under the floor (it dies at once, see
 * LowestLaser). Past the apex each frame is lower than the last, so a shot
 * from the air means every frame before it was in the air. */
static inline int Shots(const Blaster *blaster, const float *y, int press, int count, float *heights) {
    if (press < 1) return 0;
    for (int i = 0; i < count; ++i) {
        int shot = press + blaster->delay + i * blaster->loop;
        if (shot >= JUMP_FRAMES) return 0;
        float from = y[shot - 1];
        if (from + blaster->ecb_bottom <= 0 || from + blaster->air <= 0) return 0;
        heights[i] = from + blaster->air;
    }
    return 1;
}
// The same with no fastfall.
static inline int JumpShots(FighterData *ft, const Blaster *blaster, float velocity, int press, int count, float *heights) {
    float y[JUMP_FRAMES];
    Jump(ft, velocity, press, 0, y);
    return Shots(blaster, y, press, count, heights);
}
/* A jump's two walks with no fastfall: B on its first frame (0), which keeps
 * that frame's gravity, and B on any later frame (1). */
static inline void Walks(FighterData *ft, float velocity, float (*walks)[JUMP_FRAMES]) {
    Jump(ft, velocity, 1, 0, walks[0]);
    Jump(ft, velocity, 2, 0, walks[1]);
}
/* The press whose first shot is the jump's highest laser, the earliest of any
 * that tie, and that laser's height above the floor. It's the shot from the
 * apex when a press can reach it. */
static inline int PeakPress(FighterData *ft, const Blaster *blaster, float velocity, float *laser) {
    float walks[2][JUMP_FRAMES], shot;
    int best = 0;
    Walks(ft, velocity, walks);
    *laser = 0;
    for (int press = 1; press < JUMP_FRAMES; ++press)
        if (Shots(blaster, walks[press > 1], press, 1, &shot) && (!best || shot > *laser)) {
            best = press;
            *laser = shot;
        }
    return best;
}

/* The full hop combos, each one B press in a full hop. With no fastfall,
 * from press 2 on a later press makes a lower second shot (it's past the apex
 * for every press), and press 1's hop is lower still (see Jumps), so the
 * doubles run from press 1 to the last whose second shot comes before
 * landing, and the peak press is the one whose first shot comes from the
 * apex (PeakPress):
 *
 * - Hi-Hi-Low: looped twice for three shots, the press whose first two come
 *   nearest the same height, either side of the apex, the earliest of any
 *   that tie within .01, then a fastfall after the second shot for the lowest
 *   third shot there is (HiHiLow).
 * - High-MedHigh: no fastfall, the second shot nearest halfway from the peak
 *   press's up to the highest any double has; High-Medium: halfway down to
 *   the last double's.
 * - High-Low: the first shot from the peak (the full hop's Hop Peak Line),
 *   B again, and a fastfall, for the lowest second shot there is after that
 *   first one (HighLow).
 *
 * A combo that doesn't fit the fighter has no shots. */
enum laser_combo { COMBO_HI_HI_LOW, COMBO_HIGH_MEDHIGH, COMBO_HIGH_MEDIUM, COMBO_HIGH_LOW, COMBO_COUNT };
typedef struct LaserCombo {
    int press, fastfall, shots; // press and fastfall: airborne frames, fastfall 0 for none.
    float heights[MAX_SHOTS];   // Above the floor the hop is from.
    float offsets[MAX_SHOTS];   // Target Practice's: each target across from the group's x.
} LaserCombo;

static inline float FullHopVelocity(FighterData *ft) { return ft->attr.jump_v_initial_velocity; }
static inline float SecondShot(FighterData *ft, const Blaster *blaster, int press) {
    float shots[2];
    return JumpShots(ft, blaster, FullHopVelocity(ft), press, 2, shots) ? shots[1] : 0;
}
static inline void SetCombo(FighterData *ft, const Blaster *blaster, LaserCombo *c, int press, int shots) {
    c->press = press;
    c->shots = JumpShots(ft, blaster, FullHopVelocity(ft), press, shots, c->heights) ? shots : 0;
}
// The press from `from` to `to` whose second shot comes nearest `height`.
static inline int PressNear(FighterData *ft, const Blaster *blaster, int from, int to, float height) {
    int best = from;
    float best_off = -1;
    for (int press = from; press <= to; ++press) {
        float off = SecondShot(ft, blaster, press) - height;
        if (off < 0) off = -off;
        if (best_off < 0 || off < best_off) {
            best = press;
            best_off = off;
        }
    }
    return best;
}
/* Each press that fits three shots with no fastfall, from the first: a later
 * one only lands sooner. Then the fastfall, which only lowers the frames from
 * its own on: from the second shot's frame (that shot comes from the frame
 * before, so it keeps its height) to the frame before the third's. The
 * earliest that takes and still gets the third shot out before landing wins:
 * a later one falls less. If none does, the combo keeps no fastfall. */
static inline void HiHiLow(FighterData *ft, const Blaster *blaster, LaserCombo *c) {
    float shots[MAX_SHOTS], best_gap = 0, y[JUMP_FRAMES];
    int best = 0;
    for (int press = 1; JumpShots(ft, blaster, FullHopVelocity(ft), press, 3, shots); ++press) {
        float gap = shots[0] - shots[1];
        if (gap < 0) gap = -gap;
        if (!best || gap < best_gap - .01f) {
            best = press;
            best_gap = gap;
        }
    }
    if (!best) return;
    SetCombo(ft, blaster, c, best, 3);
    int second = best + blaster->delay + blaster->loop;
    for (int fastfall = second; fastfall < second + blaster->loop; ++fastfall)
        if (Jump(ft, FullHopVelocity(ft), best, fastfall, y) && Shots(blaster, y, best, 3, shots)) {
            c->fastfall = fastfall;
            for (int s = 0; s < 3; ++s) c->heights[s] = shots[s];
            return;
        }
}
/* Of every press and fastfall frame whose first shot is from the peak
 * (`peak`, the full hop's peak laser), the lowest second shot, the earliest
 * fastfall and then press of any that tie. The apex can hold two frames
 * (Fox's 16th and 17th, 2e-7 apart), so either can shoot it, and the later
 * press has longer to fall. A fastfall only lowers the frames from its own on,
 * so only a press whose first shot is the peak with no fastfall can be one,
 * and a fastfall after the second shot changes nothing. The earliest fastfall
 * that takes and still gets the second shot out before landing wins: a later
 * one falls less. */
#define PEAK_HOLD .001f
static inline void HighLow(FighterData *ft, const Blaster *blaster, float peak, LaserCombo *c) {
    float walks[2][JUMP_FRAMES], y[JUMP_FRAMES], shots[2];
    Walks(ft, FullHopVelocity(ft), walks);
    for (int press = 1; press + blaster->delay + blaster->loop < JUMP_FRAMES; ++press) {
        if (!Shots(blaster, walks[press > 1], press, 1, shots) || shots[0] < peak - PEAK_HOLD) continue;
        for (int fastfall = 1; fastfall <= press + blaster->delay + blaster->loop; ++fastfall) {
            if (!Jump(ft, FullHopVelocity(ft), press, fastfall, y) || !Shots(blaster, y, press, 2, shots) ||
                shots[0] < peak - PEAK_HOLD)
                continue;
            if (c->shots && (shots[1] > c->heights[1] || (shots[1] == c->heights[1] && fastfall >= c->fastfall)))
                continue;
            c->press = press;
            c->fastfall = fastfall;
            c->shots = 2;
            c->heights[0] = shots[0];
            c->heights[1] = shots[1];
        }
    }
}
/* Every combo for this fighter, in combos[COMBO_COUNT]. */
static inline void FullHopCombos(FighterData *ft, const Blaster *blaster, LaserCombo *combos) {
    float shots[2], top = 0, peak_laser;
    int doubles = 0, highest = 1;
    for (int i = 0; i < COMBO_COUNT; ++i) {
        combos[i].shots = combos[i].fastfall = 0;
        for (int s = 0; s < MAX_SHOTS; ++s) combos[i].offsets[s] = 0;
    }
    while (JumpShots(ft, blaster, FullHopVelocity(ft), doubles + 1, 2, shots)) {
        ++doubles;
        if (shots[1] > top) {
            top = shots[1];
            highest = doubles;
        }
    }
    if (!doubles) return;
    int peak = PeakPress(ft, blaster, FullHopVelocity(ft), &peak_laser);
    HiHiLow(ft, blaster, &combos[COMBO_HI_HI_LOW]);
    HighLow(ft, blaster, peak_laser, &combos[COMBO_HIGH_LOW]);
    if (peak < 1 || peak > doubles) return; // The middles are timed around the peak press.
    float middle = SecondShot(ft, blaster, peak);
    SetCombo(ft, blaster, &combos[COMBO_HIGH_MEDHIGH],
             PressNear(ft, blaster, highest < peak ? highest : peak, peak, (middle + top) * .5f), 2);
    SetCombo(ft, blaster, &combos[COMBO_HIGH_MEDIUM],
             PressNear(ft, blaster, peak, doubles, (middle + SecondShot(ft, blaster, doubles)) * .5f), 2);
}

#endif
