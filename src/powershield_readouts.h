#ifndef TM_POWERSHIELD_READOUTS_H
#define TM_POWERSHIELD_READOUTS_H
/* Powershield Training's event OSDs, for any event that registers the shared
 * powershield observer (powershield_osd.h): Act out of Laser (the first frame
 * you act after a laser or missile, or ROLL or DODGE), Powershield (the frame
 * your shield came up and why it did or didn't reflect), and the Laser
 * Recovery Cue (your fighter flashes yellow two frames before laser stun or
 * shieldstun ends, then green). After a powershield, Act out of Laser also
 * gives (#f), the same action counted from when a regular shield hit by that
 * shot would have let you act, and takes its color from it unless Strict
 * Powershield OSD is on. They follow port 1's fighter only.
 *
 * An event keeps a PSReadouts in its event data and passes the observer's
 * calls through, with whether its recovery cue row is on:
 *
 *     static void Contact(FighterData *ft, int kind, int frame, int reason, int damage) {
 *         PSReadouts_Contact(&Data()->readouts, ft, kind, frame, reason, damage, cue_row.val);
 *     }
 *
 * PSReadouts_Create makes the two texts in Event_Init and PSReadouts_Update
 * fills them in Event_Update, with the saved Strict Powershield OSD
 * (PSReadouts_Strict), which every event with them shares. Events.h and MEX
 * come first. */
#include "powershield_osd.h"

typedef struct PSReadouts {
    FighterData *fighter;
    int spawn, kind, armed, ready, opportunities, opportunity_tick, input_tick, input_state, in_iasa;
    int tick, seen_tick, cue_green, cue_color;
    int act_frame, act_kind, act_fail, ps_valid, ps_kind, ps_frame, ps_reason;
    int normal; /* A powershield's PSReadouts_NormalShieldDelay, or -1. */
    Text *text[2];
} PSReadouts;
/* Rolling or spotdodging out of laser stun fails the attempt, whatever its frame. */
enum { ACT_OK, ACT_FAIL_ROLL, ACT_FAIL_DODGE };

static int PSReadouts_CommonState(FighterData *ft, int state) {
    return ft->kind == FTKIND_YOSHI && state >= 341 && state <= 345 ? state - 341 + ASID_GUARDON : state;
}
static int PSReadouts_IgnoredAction(FighterData *ft, int state) {
    state = PSReadouts_CommonState(ft, state);
    /* Include walking turns/stops and shield release so these cannot finish
     * an attempt indirectly after the initial shield/walk was ignored. */
    return (state >= ASID_WAIT && state <= ASID_TURN) ||
           (state >= ASID_GUARDON && state <= ASID_GUARDREFLECT);
}
static void PSReadouts_ApplyCue(PSReadouts *r, int cue) {
    GOBJ *fighter = Fighter_GetGObj(0);
    if (!fighter) return;
    static const GXColor yellow = {255,240,0,220}, green = {80,255,90,220};
    const GXColor *color = !cue ? 0 :
        r->cue_color == TM_CUE_YELLOW ? &yellow : r->cue_color == TM_CUE_GREEN ? &green : 0;
    event_vars->set_timing_overlay(fighter, color);
}
static void PSReadouts_Clear(PSReadouts *r, int cue) {
    r->fighter = 0;
    r->armed = r->ready = r->opportunities = r->in_iasa = 0;
    r->seen_tick = r->cue_green = r->cue_color = r->ps_valid = 0;
    r->opportunity_tick = r->input_tick = -1;
    r->act_frame = r->normal = -1; r->act_fail = ACT_OK;
    PSReadouts_ApplyCue(r, cue);
}
/* Every character's shieldstun animation (GuardDamage, which GuardSetOff
 * plays) is 20 frames long. Yoshi's egg shield has none. */
#define GUARD_DAMAGE_END 20.f
/* How many frames after a powershield's contact a regular shield hit by the
 * same shot would have first let you act, past a reflection's 1f: Act out of
 * Laser's (#f) is the act frame less this. The regular hit freezes you for its
 * hitlag (the game's own Fighter_CalcHitlagFrames). The frame the hitlag runs
 * out unfreezes you before that frame's animation, which plays GuardSetOff at
 * ftCo_80092F2C's rate, (0.1 + end) / stun, and the frame it reaches the end
 * goes back to Guard, ready for that frame's input. So its 1f is hitlag +
 * frames - 1 frames after the hit, while a reflection, with neither, has 1f
 * the frame after it. */
static int PSReadouts_NormalShieldDelay(FighterData *ft, int damage) {
    ftCommonData *common = *stc_ftcommon;
    int hitlag = Fighter_CalcHitlagFrames(damage, ASID_GUARD, 1);
    if (hitlag > common->hitlag_max) hitlag = common->hitlag_max;
    /* Without an animation, Yoshi's GuardDamage ends on its first frame. */
    int frames = 1;
    if (ft->kind != FTKIND_YOSHI) {
        float light = ft->shield.lightshield_amt;
        float stun = common->x28c * (damage * (1 - (light * (common->x2e8 - common->x2e4) +
            common->x2e4))) + common->x290;
        float rate = (0.1f + GUARD_DAMAGE_END) / stun, frame = rate;
        while (frame < GUARD_DAMAGE_END && frames < 255) { frame += rate; ++frames; }
    }
    return hitlag + frames - 2;
}
/* Act out of Laser's (#f) after a powershield: the act frame counted from a
 * regular shield hit's 1f. You act on 1f, so there's no 0f: the frame before
 * 1f is -1f, and earlier ones count down from there. */
static int PSReadouts_ShieldFrame(PSReadouts *r) {
    int frame = r->act_frame - r->normal;
    return frame > 0 ? frame : frame - 1;
}
/* Strict Powershield OSD, the row every event with these readouts shares, in
 * the global flags word. Off by default. */
static int PSReadouts_Strict(void) { return !!TM_GetSetting(TM_SETTING_FLAG, TM_FLAG_STRICT_POWERSHIELD_OSD); }
static void PSReadouts_SetStrict(int strict) { TM_SetSetting(TM_SETTING_FLAG, TM_FLAG_STRICT_POWERSHIELD_OSD, !!strict); }
/* The observer's contact: kind, shield frame, reason, and for an accepted
 * reflection the hit's damage (0 for the other kinds). */
static void PSReadouts_Contact(PSReadouts *r, FighterData *ft, int kind, int frame, int reason, int damage, int cue) {
    if (ft->ply != 0 || ft->flags.ms) return;
    r->fighter = ft; r->spawn = ft->spawn_num;
    r->kind = kind; r->armed = 1; r->ready = r->opportunities = r->in_iasa = 0;
    r->opportunity_tick = r->input_tick = -1;
    r->act_frame = -1; r->act_kind = kind; r->act_fail = ACT_OK;
    r->ps_valid = 1; r->ps_kind = kind; r->ps_frame = frame; r->ps_reason = reason;
    r->normal = kind == TM_LASER_POWERSHIELD && damage > 0 ? PSReadouts_NormalShieldDelay(ft, damage) : -1;
    r->cue_green = r->cue_color = 0;
    PSReadouts_ApplyCue(r, cue);
}
static void PSReadouts_Timing(PSReadouts *r, FighterData *ft, int phase, int next, int cue) {
    if (ft != r->fighter || ft->ply != 0 || ft->flags.ms) return;
    if (ft->spawn_num != r->spawn || ft->flags.dead || ft->flags.sleep) { PSReadouts_Clear(r, cue); return; }
    if (phase == 1) { r->in_iasa = 0; return; }
    if (ft->flags.hitlag || ft->flags.freeze || ft->dmg.hitlag_frames > 0) {
        if (phase == 4) { r->cue_color = 0; PSReadouts_ApplyCue(r, cue); }
        return;
    }
    int tick = stc_match->time_frames;
    if (phase == 4) {
        if (r->seen_tick && tick < r->tick) { PSReadouts_Clear(r, cue); return; }
        if (r->seen_tick && tick == r->tick) return;
        r->seen_tick = 1; r->tick = tick;
        int state = PSReadouts_CommonState(ft, ft->state_id);
        int ready = r->kind == TM_LASER_HIT ? !ft->flags.hitstun : state != ASID_GUARDSETOFF;
        if (ready && !r->ready) {
            r->ready = 1;
            r->cue_green = r->kind == TM_LASER_POWERSHIELD ? 4 : 2;
        } else if (r->cue_green) --r->cue_green;
        r->cue_color = 0;
        if (r->kind == TM_LASER_HIT) {
            float stun;
            memcpy(&stun, &ft->state_var.state_var1, sizeof(stun));
            if (ft->flags.hitstun && stun > 0 && stun <= 2) r->cue_color = TM_CUE_YELLOW;
        } else if (state == ASID_GUARDSETOFF && ft->state.rate > 0) {
            /* Shieldstun is a rate-scaled animation, not a hitstun timer.
             * Read its native boundary (including animation blending) and
             * wait for the real state exit before showing recovery green. */
            float end = Fighter_GetCurrentAnimLength(ft->fighter);
            if (end > 0 && ft->state.frame >= 0 && ft->state.frame < end &&
                ft->state.frame + 2 * ft->state.rate >= end)
                r->cue_color = TM_CUE_YELLOW;
        }
        if (!r->cue_color && r->cue_green) r->cue_color = TM_CUE_GREEN;
        PSReadouts_ApplyCue(r, cue);
    } else if (phase == 0 && r->armed && r->ready) {
        r->in_iasa = 1; r->input_tick = tick; r->input_state = ft->state_id;
        if (r->opportunity_tick != tick) {
            r->opportunity_tick = tick;
            if (r->opportunities < 32767) ++r->opportunities;
        }
    } else if (phase == 2 && r->armed && r->ready && r->in_iasa &&
        r->input_tick == tick && r->input_state == ft->state_id && next != ft->state_id &&
        !(next >= ASID_DAMAGEHI1 && next <= ASID_DAMAGEFLYROLL) &&
        next > ASID_REBIRTHWAIT && !PSReadouts_IgnoredAction(ft, next)) {
        r->act_frame = r->opportunities; r->act_kind = r->kind;
        r->act_fail = next == ASID_ESCAPE ? ACT_FAIL_DODGE :
            next == ASID_ESCAPEF || next == ASID_ESCAPEB ? ACT_FAIL_ROLL : ACT_OK;
        r->armed = r->in_iasa = 0;
    }
}
/* The two readouts on the HUD, Act out of Laser on the left (titled
 * act_label) and Powershield on the right, each a title over two rows. */
static void PSReadouts_Create(PSReadouts *r, char *act_label) {
    int canvas = Text_CreateCanvas(2, 0, 0, 0, 0, GXLINK_HUD, 81, 19);
    GXColor white = {255,255,255,255};
    for (int i = 0; i < 2; ++i) {
        Text *text = r->text[i] = Text_CreateText(2, canvas);
        if (!text) continue;
        text->kerning = text->align = 1;
        text->trans = (Vec3){i ? 385 : 255, 100, 0};
        text->viewport_scale.X = text->viewport_scale.Y = 1;
        text->scale.X = text->scale.Y = .45f;
        Text_AddSubtext(text, 0, 0, i ? "Powershield" : act_label);
        Text_AddSubtext(text, 0, 22, "-");
        Text_AddSubtext(text, 0, 44, "-");
        for (int row = 0; row < 3; ++row) Text_SetColor(text, row, &white);
    }
}
/* Fills both readouts, or hides them. missile names Samus's missile in place
 * of the laser. strict is Strict Powershield OSD: after a powershield, color
 * Act out of Laser by its act frame, not its (#f). */
static void PSReadouts_Update(PSReadouts *r, int hidden, int missile, int strict) {
    static const char *laser_sources[] = {"Laser hit", "Shield hit", "Powershield"};
    static const char *missile_sources[] = {"Missile hit", "Shield hit", "Powershield"};
    const char **sources = missile ? missile_sources : laser_sources;
    static const char *reasons[] = {"Reflected laser", "Reflect active", "Reflect ended", "No hard press", "No shield"};
    static const char *fails[] = {"", "ROLL", "DODGE"};
    GXColor white = {255,255,255,255}, cyan = {0,255,255,255}, green = {141,255,110,255}, yellow = {255,240,0,255}, red = {255,80,80,255};
    GXColor fail = {255,162,186,255}; /* Jump Out Of Shine's FAIL color. */
    GXColor early = {200,160,255,255}; /* The OSD palette's Lavender: before a regular shield's 1f. */
    for (int i = 0; i < 2; ++i) if (r->text[i]) r->text[i]->hidden = hidden;
    if (r->text[0]) {
        /* After a powershield, (#f) counts the same action from when a regular
         * shield hit by that shot would have let you act ("(s)"), since you
         * can't count on getting the powershield. Its color follows (#f),
         * Lavender before that 1f, unless Strict Powershield OSD holds you to
         * the powershield's own frames. */
        int normal = r->act_frame >= 0 && !r->act_fail &&
            r->act_kind == TM_LASER_POWERSHIELD && r->normal >= 0;
        int shield = normal ? PSReadouts_ShieldFrame(r) : 0;
        int timing = normal && !strict ? shield : r->act_frame;
        if (r->act_frame < 0) Text_SetText(r->text[0], 1, "-");
        else if (r->act_fail) Text_SetText(r->text[0], 1, "%s", fails[r->act_fail]);
        else if (normal) Text_SetText(r->text[0], 1, "%df (%df)", r->act_frame, shield);
        else Text_SetText(r->text[0], 1, "%df", r->act_frame);
        Text_SetText(r->text[0], 2, "%s", !r->ps_valid ? "-" : normal ? "Powershield (s)" :
            sources[r->act_kind]);
        Text_SetColor(r->text[0], 1, r->act_frame < 0 ? &white : r->act_fail ? &fail : timing < 1 ? &early :
            timing == 1 ? &cyan : timing == 2 ? &green : timing == 3 ? &yellow : &red);
    }
    if (r->text[1]) {
        if (!r->ps_valid || !r->ps_frame || r->ps_kind == TM_LASER_HIT) Text_SetText(r->text[1], 1, "-");
        else Text_SetText(r->text[1], 1, r->ps_kind == TM_LASER_POWERSHIELD ? "Success: %df" : "Shield: %df", r->ps_frame);
        Text_SetText(r->text[1], 2, "%s", r->ps_valid ? (r->ps_reason == TM_PS_SUCCESS && missile ?
            "Reflected missile" : reasons[r->ps_reason]) : "-");
        Text_SetColor(r->text[1], 1, !r->ps_valid ? &white : r->ps_kind == TM_LASER_POWERSHIELD ? &green : &red);
    }
}
#endif
