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
// A shot from height `from` above the floor, unless it's landed or under the floor.
static inline int ShotFrom(const Blaster *blaster, float from, float *height) {
    if (from + blaster->ecb_bottom <= 0 || from + blaster->air <= 0) return 0;
    *height = from + blaster->air;
    return 1;
}
static inline int Shots(const Blaster *blaster, const float *y, int press, int count, float *heights) {
    if (press < 1) return 0;
    for (int i = 0; i < count; ++i) {
        int shot = press + blaster->delay + i * blaster->loop;
        if (shot >= JUMP_FRAMES || !ShotFrom(blaster, y[shot - 1], &heights[i])) return 0;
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
 * apex (PeakPress). The high shots of the doubles are on the full hop's Hop
 * Peak Line (or within a frame of it), and the second shots split the jump
 * into High, MedHigh, Medium and Low: halfway down to the short hop's line,
 * the short hop's line, and the lowest there is.
 *
 * - Hi-Hi-Low: looped twice for three shots, the press whose first two come
 *   nearest the same height, either side of the apex, the earliest of any
 *   that tie within .01, then a fastfall after the second shot for the lowest
 *   third shot there is (HiHiLow).
 * - High-MedHigh: the second shot halfway from the full hop's line down to
 *   the short hop's; High-Medium: on the short hop's line (NearPeak).
 * - High-Low: the first shot from the peak (the full hop's Hop Peak Line),
 *   B again, and a fastfall, for the lowest second shot there is after that
 *   first one (HighLow).
 *
 * A combo that doesn't fit the fighter has no shots. */
enum laser_combo { COMBO_HI_HI_LOW, COMBO_HIGH_MEDHIGH, COMBO_HIGH_MEDIUM, COMBO_HIGH_LOW, COMBO_COUNT };
typedef struct LaserCombo {
    int press, fastfall, shots; // press and fastfall: airborne frames, fastfall 0 for none.
    float heights[MAX_SHOTS];   // Above the floor the hop is from.
} LaserCombo;

static inline float FullHopVelocity(FighterData *ft) { return ft->attr.jump_v_initial_velocity; }
static inline void SetCombo(FighterData *ft, const Blaster *blaster, LaserCombo *c, int press, int shots) {
    c->press = press;
    c->shots = JumpShots(ft, blaster, FullHopVelocity(ft), press, shots, c->heights) ? shots : 0;
}
static inline float Miss(float a, float b) { return a > b ? a - b : b - a; }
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
/* Of every press and fastfall frame (or none), the two shots nearest the full
 * hop's peak laser (`peak`) and `goal`: the smallest sum of the two misses,
 * the earliest press and then fastfall, none first, of any within .0001. A
 * press past the last double lands before its second shot even with no
 * fastfall (a fastfall only lands sooner), and a fastfall after the second
 * shot's frame changes neither shot, so neither is tried. The first shot can
 * come a frame off the apex when that puts the second much nearer its goal:
 * Falco's frame before his apex is .02 under it.
 *
 * It's Jump's walk, done once for each of Walks' two hops with the speed each
 * frame ends with: a fastfall on frame f takes if the speed before it is under
 * 0, and leaves every frame before f as it was, so only the frames from f to
 * the second shot's are walked again, falling the fastfall speed each, the
 * way Jump adds it. */
static inline void NearPeak(FighterData *ft, const Blaster *blaster, float peak, float goal, LaserCombo *c) {
    float y[2][JUMP_FRAMES], speed[2][JUMP_FRAMES], shots[2], best = 0;
    for (int walk = 0; walk < 2; ++walk) { // B on the first frame (0), or later (1).
        float velocity = FullHopVelocity(ft);
        y[walk][0] = 0;
        speed[walk][0] = velocity;
        for (int frame = 1; frame < JUMP_FRAMES; ++frame) {
            if (frame > 1 || !walk) {
                velocity -= ft->attr.gravity;
                if (velocity < -ft->attr.terminal_velocity) velocity = -ft->attr.terminal_velocity;
            }
            speed[walk][frame] = velocity;
            y[walk][frame] = y[walk][frame - 1] + velocity;
        }
    }
    for (int press = 1; press + blaster->delay + blaster->loop < JUMP_FRAMES; ++press) {
        const float *walk = y[press > 1], *v = speed[press > 1];
        int first = press + blaster->delay - 1, second = first + blaster->loop; // The frames they're shot from.
        if (!Shots(blaster, walk, press, 2, shots)) break;
        for (int fastfall = 0; fastfall <= second; ++fastfall) {
            if (fastfall) {
                if (v[fastfall - 1] >= 0) continue; // Not falling yet: it doesn't take.
                float from = walk[fastfall - 1], first_from = walk[first];
                for (int frame = fastfall; frame <= second; ++frame) {
                    from += -ft->attr.fastfall_velocity;
                    if (frame == first) first_from = from;
                }
                if (!ShotFrom(blaster, first_from, &shots[0]) || !ShotFrom(blaster, from, &shots[1])) continue;
            } else {
                Shots(blaster, walk, press, 2, shots);
            }
            float miss = Miss(shots[0], peak) + Miss(shots[1], goal);
            if (c->shots && miss >= best - .0001f) continue;
            best = miss;
            c->press = press;
            c->fastfall = fastfall;
            c->shots = 2;
            c->heights[0] = shots[0];
            c->heights[1] = shots[1];
        }
    }
}
/* Every combo for this fighter, in combos[COMBO_COUNT]. The doubles' high
 * shot is the full hop's peak laser and the middles' low ones split the way
 * down to the short hop's (both Hop Peak Lines' heights). */
static inline void FullHopCombos(FighterData *ft, const Blaster *blaster, LaserCombo *combos) {
    float shots[2], peak_laser, short_laser;
    for (int i = 0; i < COMBO_COUNT; ++i) combos[i].shots = combos[i].fastfall = 0;
    if (!JumpShots(ft, blaster, FullHopVelocity(ft), 1, 2, shots)) return; // No double fits.
    PeakPress(ft, blaster, FullHopVelocity(ft), &peak_laser);
    PeakPress(ft, blaster, ft->attr.hop_v_initial_velocity, &short_laser);
    HiHiLow(ft, blaster, &combos[COMBO_HI_HI_LOW]);
    HighLow(ft, blaster, peak_laser, &combos[COMBO_HIGH_LOW]);
    NearPeak(ft, blaster, peak_laser, (peak_laser + short_laser) * .5f, &combos[COMBO_HIGH_MEDHIGH]);
    NearPeak(ft, blaster, peak_laser, short_laser, &combos[COMBO_HIGH_MEDIUM]);
}

#endif
