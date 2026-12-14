#ifndef TM_POWERSHIELD_BUBBLE_H
#define TM_POWERSHIELD_BUBBLE_H
/* Powershield Bubble (T11): a dotted circle around a fighter's powershield
 * reflector. Shared by Powershield Training, Powershield Powershielded Laser
 * and the Powershield Bubble Slippi Gecko code, so it uses no Training Mode
 * globals: the Gecko code #defines JOBJ_GetWorldPosition, sqrtf, sin and cos
 * as their addresses before including it, and every caller starts its own
 * GX_LINES batch of PSBubble_Dots' count times 2 (docs/POWERSHIELD-TRAINING.md,
 * "Powershield Bubble").
 *
 * A powershield's reflector (ftCo_8009370C) is a bubble on the shield bone
 * (the model's part 0x11) at its center, PlCo's 0.75 of the shield's size, in
 * that bone's space, so it grows and shrinks with the shield. On the ground
 * out of shield, it's where one would be if the fighter pressed now: the
 * shield zeroes the bone's translation (ftCo_800921DC) and a powershield's
 * states play no animation (Ft_MF_SkipAnim), so it's at the bone's parent in
 * the pose it pressed in, and the bone's scale is a hard shield's (a held L or
 * R reads as a full press) at its shield's health: the shield's size times
 * (1 - 0.15) * health / 60 * 0.5 + 0.15 (inlineB0), or for Yoshi the size
 * alone. On the reflect frames it's the live reflector, the fighter's reflect
 * bubble. Hidden in the air (L or R there is an airdodge), in the shield's
 * other states, out of the match, and for another reflector (a shine).
 *
 * It draws behind the fighter, as lines across the stage do: from a GObj on
 * PS_BUBBLE_GX_LINK (MATCHGX_4) on pass PS_BUBBLE_GX_PASS (0) only, with no
 * depth test. The match camera draws links 4, 5 (the fighters) and 6 (items)
 * a pass at a time, link 4 first (Camera_800311EC in the decomp's
 * cm/camera.c), so the fighters draw over it, and the shield, an effect on
 * link 7, draws over it too, translucent, so it shows through. */
#include "peak_dashes.h"

#define PS_BUBBLE_GX_LINK MATCHGX_4
#define PS_BUBBLE_GX_PASS 0

#define PS_BUBBLE_SHIELD_PART 0x11
#define PS_BUBBLE_MIN_DOTS 8
#define PS_BUBBLE_MAX_DOTS 96

/* The fighter's shield bone, through the model lookup, or 0 with no model. */
static inline JOBJ *PSBubble_ShieldBone(const FighterData *ft) {
    if (!ft->ftData || !ft->ftData->modelLookup || !ft->bones) return 0;
    return ft->bones[ft->ftData->modelLookup[PS_BUBBLE_SHIELD_PART]].joint;
}
/* A joint's world scale: its matrix's first column's length. */
static inline float PSBubble_JointScale(JOBJ *joint) {
    float (*m)[4] = joint->rotMtx;
    return sqrtf(m[0][0] * m[0][0] + m[1][0] * m[1][0] + m[2][0] * m[2][0]);
}
/* The circle's center and radius for ft, or 0 where it's hidden. */
static inline int PSBubble_Circle(FighterData *ft, Vec3 *center, float *radius) {
    JOBJ *bone = PSBubble_ShieldBone(ft);
    if (!bone) return 0;
    if (ft->flags.reflect_enable) {
        if (ft->reflect_bubble.bone != bone) return 0;
        JOBJ_GetWorldPosition(bone, &ft->reflect_bubble.offset, center);
        *radius = ft->reflect_bubble.size_mult * PSBubble_JointScale(bone);
        return *radius > 0;
    }
    int state = ft->state_id;
    if (ft->phys.air_state || state < ASID_WAIT || (state >= ASID_GUARDON && state <= ASID_GUARDREFLECT)) return 0;
    JOBJ *body = bone->parent ? bone->parent : bone;
    JOBJ_GetWorldPosition(body, 0, center);
    ftCommonData *common = *stc_ftcommon;
    float health = ft->shield.health / common->x260, shield = 1;
    if (health < 0) health = 0;
    if (health > 1) health = 1;
    if (ft->kind != FTKIND_YOSHI) shield = (1 - common->x264) * health * common->x2d8 + common->x264;
    *radius = common->x2a8 * PSBubble_JointScale(body) * ft->attr.initial_shield_size * shield;
    return *radius > 0;
}
/* How many dots go around a circle of radius: one every PEAK_DOT_EVERY, as
 * Double Jump Height's are, from PS_BUBBLE_MIN_DOTS to PS_BUBBLE_MAX_DOTS.
 * Each is two GX_LINES vertices. */
static inline int PSBubble_Dots(float radius) {
    int dots = (int)(2 * (float)M_PI * radius / PEAK_DOT_EVERY + .5f);
    if (dots < PS_BUBBLE_MIN_DOTS) dots = PS_BUBBLE_MIN_DOTS;
    if (dots > PS_BUBBLE_MAX_DOTS) dots = PS_BUBBLE_MAX_DOTS;
    return dots;
}
/* The dots into the batch the caller began: each PEAK_DOT long, a chord of
 * the circle, at the center's depth, in color (premultiplied). */
static inline void PSBubble_Emit(Vec3 at, float radius, int dots, GXColor color) {
    float step = 2 * (float)M_PI / dots, arc = PEAK_DOT / radius;
    if (arc > step / 2) arc = step / 2;
    for (int i = 0; i < dots * 2; ++i) {
        float a = (i >> 1) * step + (i & 1 ? arc : 0);
        gx_pipe->d.F32 = at.X + radius * cos(a);
        gx_pipe->d.F32 = at.Y + radius * sin(a);
        gx_pipe->d.F32 = at.Z;
        gx_pipe->d.U8 = color.r;
        gx_pipe->d.U8 = color.g;
        gx_pipe->d.U8 = color.b;
        gx_pipe->d.U8 = color.a;
    }
}
#endif
