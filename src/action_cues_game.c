#include "events.h"
#include "powershield_osd.h"
#include "action_cues.h"
#include "asmash_osd.h"
#include "full_charge.h"
#include <stddef.h>

typedef char cue_script_layout[(sizeof(TMCueScript) == 0x24 &&
    offsetof(FighterData, script) == 0x3E4 && offsetof(FighterData, color) == 0x408) ? 1 : -1];
typedef struct CueFighter {
    GOBJ *object;
    int spawn;
    void (*draw)(GOBJ *, int);
    TMCueState cue;
    unsigned color;
    int missed_entry;
    GXColor local_color;
    int local_active;
    unsigned tangible_red;
    GXColor timing_color;
    int timing_active;
    /* Last simulated frame's ledge, respawn and starman timers, and which of
     * them went down by one since the frame before (TMCueEngine.counting). */
    int timers[3], timers_seen;
    unsigned counting;
} CueFighter;
static CueFighter fighters[12];
static GOBJ *manager;
static unsigned last_frame;
static int seen_frame, live;
/* Borrow the event's existing Boolean option. Draw-time reads also work paused. */
static const s16 *tangibility_option;
static const s16 *cpu_invincibility_option;
static const s16 *infinite_shields_option;
void ActionCues_SetInfiniteShields(const s16 *option) { infinite_shields_option = option; }
static int tangibility_enabled(void) { return tangibility_option && *tangibility_option; }
static int cpu_fighter(FighterData *data) {
    Playerblock *player = Fighter_GetPlayerblock((u8)data->ply);
    return player && player->p_kind == 1;
}
/* Teams: teammates (CPUs too) get their own shades of the team color. */
static uint32_t protection_color(FighterData *data) {
    unsigned own = (u8)data->ply;
    Playerblock *player = Fighter_GetPlayerblock(own);
    uint8_t teams[6];
    for (unsigned ply = 0; ply < 6; ++ply) {
        Playerblock *other = Fighter_GetPlayerblock(ply);
        teams[ply] = other && (other->state || ply == own) ? other->team : TM_TEAM_NONE;
    }
    return TMCue_InvincibilityColor(stc_match->match.is_teams ? teams : 0, own,
        player ? player->color_accent : 0, !player || player->p_kind == 1);
}
static void Cue_Draw(GOBJ *gobj, int pass);
static void Shield_Draw(GOBJ *gobj, int pass);
/* All four native shield models (startup, hold, hit and reflection) use
 * efLib_Cb_ApplyStoredAlpha, and carry their owning fighter in Effect.parent. */
#define SHIELD_ALPHA_CALLBACK ((void *)0x8005FAB8)
typedef char shield_effect_layout[(offsetof(Effect, parent) == 8 && offsetof(Effect, callback) == 0x10) ? 1 : -1];
static CueFighter *TimingOwner(GOBJ *owner) {
    if (!live || !owner) return 0;
    for (unsigned i = 0; i < countof(fighters); ++i) {
        CueFighter *entry = &fighters[i];
        if (entry->object != owner || !entry->timing_active) continue;
        FighterData *data = owner->userdata;
        if (data && !data->flags.dead && data->spawn_num == entry->spawn) return entry;
    }
    return 0;
}
static void BindTimingShields(int detach) {
    if (!*stc_gobj_lookup) return;
    for (GOBJ *object = (*stc_gobj_lookup)[MATCHPLINK_EFFECT1]; object; object = object->next) {
        if (detach) {
            if (object->gx_cb == Shield_Draw) object->gx_cb = GXLink_Common;
            continue;
        }
        Effect *effect = object->userdata;
        if (effect && effect->gobj == object && effect->callback == SHIELD_ALPHA_CALLBACK &&
            object->gx_cb == GXLink_Common && TimingOwner(effect->parent)) object->gx_cb = Shield_Draw;
    }
}
typedef struct ShieldTint {
    struct _HSD_TObjTev *tev;
    GXColor constant, tev0;
} ShieldTint;
static void TintShield(JOBJ *joint, GXColor color, ShieldTint *saved, unsigned *count) {
    for (; joint; joint = joint->sibling) {
        for (DOBJ *dobj = joint->dobj; dobj; dobj = dobj->next) {
            for (TOBJ *tobj = dobj->mobj ? dobj->mobj->tobj : 0; tobj; tobj = tobj->next) {
                struct _HSD_TObjTev *tev = tobj->tev;
                if (!tev || *count >= 16) continue;
                /* Some models share a material between joints. Save it once. */
                unsigned i = 0;
                for (; i < *count && saved[i].tev != tev; ++i) {}
                if (i < *count) continue;
                saved[(*count)++] = (ShieldTint){tev, tev->constant, tev->tev0};
                tev->constant.r = tev->tev0.r = color.r;
                tev->constant.g = tev->tev0.g = color.g;
                tev->constant.b = tev->tev0.b = color.b;
            }
        }
        TintShield(joint->child, color, saved, count);
    }
}
static void Shield_Draw(GOBJ *gobj, int pass) {
    Effect *effect = gobj->userdata;
    CueFighter *entry = effect && effect->gobj == gobj && effect->callback == SHIELD_ALPHA_CALLBACK ?
        TimingOwner(effect->parent) : 0;
    ShieldTint saved[16];
    unsigned count = 0;
    if (entry) TintShield(gobj->hsd_object, entry->timing_color, saved, &count);
    GXLink_Common(gobj, pass);
    /* Preserve animated alpha, player colors and the powershield white flash
     * outside this draw. No effect or collision state is changed. */
    for (unsigned i = 0; i < count; ++i) {
        saved[i].tev->constant = saved[i].constant;
        saved[i].tev->tev0 = saved[i].tev0;
    }
}
/* Both swordsmen share ground/air counter stance states. The native counter
 * script enables a special shield: 0x221B bits 7 + 6. Bit 6 can remain
 * latched during recovery, so the live enable bit is essential. */
static int countering(FighterData *data) {
    return (data->kind == FTKIND_MARTH || data->kind == FTKIND_ROY) &&
        (data->state_id == 369 || data->state_id == 371) &&
        data->flags.shield_enable && data->flags.shield_x40;
}
static int yoshi_armor(FighterData *data) { return data->kind == FTKIND_YOSHI && data->dmg.armor > 0; }
int ActionCues_IsProtected(GOBJ *gobj) {
    if (!gobj || !gobj->userdata) return 0;
    FighterData *data = gobj->userdata;
    if (data->flags.dead) return 0;
    if (countering(data)) return 1;
    if (data->hurt.kind_script > 0 || data->hurt.kind_game > 0 ||
        Fighter_GetIntangibleFrames(gobj) > 0 || yoshi_armor(data)) return 1;
    /* SetAllHurtCapsules (script opcode 0x6C) does not set the aggregate status.
     * Include whole-body protection through that path, excluding a lone limb. */
    if (!data->hurt_num || data->hurt_num > countof(data->hurtbox)) return 0;
    for (unsigned i = 0; i < data->hurt_num; ++i)
        if (data->hurtbox[i].state <= 0) return 0;
    return 1;
}
/* Invincibility Stoplight's count: protected frames left, counting this one
 * (see TMCue_ProtectionLeft). Counters and Yoshi's armor end on no countdown
 * the game keeps, so while either is up it reads as five or more. */
int ActionCues_ProtectionLeft(GOBJ *gobj) {
    if (!ActionCues_IsProtected(gobj)) return 0;
    FighterData *data = gobj->userdata;
    if (countering(data) || yoshi_armor(data)) return TM_CUE_ENDING_FRAMES + 1;
    TMCueScript script;
    memcpy(&script, &data->script, sizeof(script));
    TMCueHurt hurt = {.kind = data->hurt.kind_script, .count = data->hurt_num};
    for (unsigned i = 0; i < hurt.count && i < countof(data->hurtbox); ++i) {
        hurt.state[i] = data->hurtbox[i].state;
        hurt.bone[i] = data->hurtbox[i].bone_index;
    }
    const u8 *raw = (const u8 *)data;
    CueFighter *entry = 0;
    for (unsigned i = 0; i < countof(fighters); ++i)
        if (fighters[i].object == gobj) { entry = &fighters[i]; break; }
    /* MexTK names 0x221D 0x02 ground_ignore; 0x8007B868 reads it as starman. */
    TMCueEngine engine = {
        .kind = data->hurt.kind_game, .ledge = data->hurt.intang_frames.ledge,
        .respawn = data->hurt.intang_frames.respawn, .held = raw[0x2221] & 0x80,
        .star = raw[0x221D] & 0x02, .star_frames = data->x2004,
        .counting = entry && live ? entry->counting : 0,
    };
    /* The native gate for the script, unlike the timers, is the freeze bit. */
    return TMCue_ProtectionLeft(&script, data->state.rate, data->flags.freeze, &hurt, &engine);
}

static CueFighter *get_fighter(GOBJ *gobj) {
    FighterData *data = gobj->userdata;
    /* Key on the player's fighter object, not ms: Zelda/Sheik transforms swap
     * the two forms' ms bits, which would hand each the other's renderer. */
    Playerblock *player = Fighter_GetPlayerblock((u8)data->ply);
    unsigned second = player ? player->gobj[1] == gobj : !!data->flags.ms;
    unsigned slot = (unsigned)(u8)data->ply * 2 + second;
    if (slot >= countof(fighters)) return 0;
    CueFighter *entry = &fighters[slot];
    if (entry->object != gobj) {
        *entry = (CueFighter){.object = gobj, .spawn = data->spawn_num};
        entry->missed_entry = -1;
    } else if (entry->spawn != data->spawn_num) {
        /* Native respawn reuses the GOBJ. Keep its original renderer even when
         * gx_cb is already our wrapper; losing it makes the reborn fighter vanish. */
        entry->spawn = data->spawn_num;
        entry->cue = (TMCueState){0}; entry->color = TM_CUE_NONE; entry->missed_entry = -1;
        entry->local_active = 0; entry->tangible_red = 0; entry->timing_active = 0;
        entry->timers_seen = 0; entry->counting = 0;
    }
    /* Retain the wrapper even for local Off, so a paused palette edit is
     * visible immediately without waiting for the next simulation update. */
    int wrap = entry->local_active || entry->timing_active || tangibility_enabled() ||
        (cpu_invincibility_option && cpu_fighter(data)) || Settings_Get(TM_SETTING_FLAG, TM_FLAG_LAST_BLOCKED_FRAME) ||
        Settings_Get(TM_SETTING_FLAG, TM_FLAG_MISSED_LCANCEL) ||
        Settings_Get(TM_SETTING_FLAG, TM_FLAG_RUN_TURNAROUND) ||
        Settings_Get(TM_SETTING_FLAG, TM_FLAG_INVINCIBILITY) ||
        Settings_Get(TM_SETTING_FLAG, TM_FLAG_INVINCIBILITY_ENDING);
    if (gobj->gx_cb && gobj->gx_cb != Cue_Draw) {
        entry->draw = gobj->gx_cb;
        if (wrap) gobj->gx_cb = Cue_Draw;
    } else if (!wrap && entry->draw) gobj->gx_cb = entry->draw;
    return entry;
}
void ActionCues_SetLocalOverlay(GOBJ *gobj, const GXColor *color) {
    CueFighter *entry = get_fighter(gobj);
    if (!entry) return;
    entry->local_active = color != 0;
    if (color) entry->local_color = *color;
    get_fighter(gobj); /* Reconcile the draw wrapper after changing local ownership. */
}
void ActionCues_SetTimingOverlay(GOBJ *gobj, const GXColor *color) {
    CueFighter *entry = get_fighter(gobj);
    if (!entry) return;
    entry->timing_active = color != 0;
    if (color) entry->timing_color = *color;
    get_fighter(gobj);
    if (color) BindTimingShields(0); /* Also cover toggling the cue while paused. */
}
void ActionCues_SetTangibilityOverlay(const s16 *enabled) {
    tangibility_option = enabled;
    for (int ply = 0; ply < 6; ++ply)
        for (int sub = 0; sub < 2; ++sub) {
            GOBJ *ft = Fighter_GetSubcharGObj(ply, sub);
            if (!ft || !ft->userdata) continue;
            CueFighter *entry = get_fighter(ft);
            if (entry) entry->tangible_red = 0;
        }
}
void ActionCues_SetCPUInvincibilityOverlay(const s16 *palette) {
    cpu_invincibility_option = palette;
    for (int ply = 0; ply < 6; ++ply)
        for (int sub = 0; sub < 2; ++sub) {
            GOBJ *ft = Fighter_GetSubcharGObj(ply, sub);
            if (ft && ft->userdata) get_fighter(ft);
        }
}

/* Normalize exceptional ordinary attacks; these are not character specials. */
int ActionCues_CommonState(int kind, int state) {
    if (kind == FTKIND_GAW && state >= 341 && state <= 352) {
        static const short common[] = {
            ASID_ATTACK11, ASID_ATTACK100START, ASID_ATTACK100LOOP, ASID_ATTACK100END,
            ASID_ATTACKLW3, ASID_ATTACKS4S, ASID_ATTACKAIRN, ASID_ATTACKAIRB, ASID_ATTACKAIRHI,
            ASID_LANDINGAIRN, ASID_LANDINGAIRB, ASID_LANDINGAIRHI,
        };
        return common[state - 341];
    }
    /* Kirby's grounded dash attack and its aerial continuation share recovery. */
    if (kind == FTKIND_KIRBY && (state == 351 || state == 352)) return ASID_ATTACKDASH;
    return state;
}
static int neutral(int state) {
    return (state >= ASID_WAIT && state <= ASID_RUN) ||
        (state >= ASID_JUMPF && state <= ASID_FALLAERIALB) ||
        state == ASID_SQUATWAIT || state == ASID_OTTOTTOWAIT ||
        state == ASID_GUARD || state == ASID_GUARDREFLECT || state == ASID_PASS;
}
int ActionCues_Remaining(GOBJ *gobj) {
    FighterData *data = gobj->userdata;
    int state = ActionCues_CommonState(data->kind, data->state_id);
    if (neutral(state)) return 0;
    int landing = state == ASID_LANDING || state == ASID_LANDINGFALLSPECIAL ||
        (state >= ASID_LANDINGAIRN && state <= ASID_LANDINGAIRLW);
    int attack = state >= ASID_ATTACK11 && state <= ASID_ATTACKAIRLW;
    /* Ordinary throws recover at their animation end; weight-scaled rates are
     * already in state.rate. Character-special throws (cargo, swallow) are not. */
    int thrown = state >= ASID_THROWF && state <= ASID_THROWLW;
    /* Ledge getup, attack and roll (both percent variants) recover into Wait at
     * their animation end. Ledge jump's first stage leads into a second
     * uninterruptible stage, which ends in Fall: cue that second stage. */
    if (state == ASID_CLIFFJUMPSLOW1 || state == ASID_CLIFFJUMPQUICK1) return 3;
    int ledge = (state >= ASID_CLIFFCLIMBSLOW && state <= ASID_CLIFFESCAPEQUICK) ||
        state == ASID_CLIFFJUMPSLOW2 || state == ASID_CLIFFJUMPQUICK2;
    /* Grab releases, such as after mashing out. The ground release, CaptureCut,
     * has no interrupt and ends in Wait (or Fall) at its animation end
     * (800DC7F0). The air release, CaptureJump, falls at its end (800DC110),
     * but takes aerial actions (800DC160) once its frame count, state_var1,
     * reaches PlCo 0x3B8 (30). Its animation callback counts that frame before
     * the interrupt check, the way TMCue_Remaining counts frames. */
    int release = state == ASID_CAPTURECUT || state == ASID_CAPTUREJUMP;
    /* Missed grabs: Catch (standing, shield and jump-cancel grabs) and
     * CatchDash (running grabs, and boost grabs, which are dash attack's IASA
     * entering CatchDash, 800D8AE0). Both IASA callbacks are empty (800D8D80,
     * 800D8D84), so they act only once their animation ends into Wait
     * (800D8CC8, 800D8D24). A grab that catches moves on to CatchPull, which
     * isn't cued. */
    int grab = state == ASID_CATCH || state == ASID_CATCHDASH;
    if ((!landing && !attack && !thrown && !ledge && !release && !grab) || state == ASID_ATTACK100START ||
        state == ASID_ATTACK100LOOP || data->action_flags.loop_anim || !(data->state.rate > 0))
        return -1;
    float end = Fighter_GetCurrentAnimLength(gobj);
    if (!(end > 0)) return -1;
    float boundary = end;
    if ((state == ASID_LANDING || state == ASID_LANDINGFALLSPECIAL) &&
        data->state_var.state_var1 && data->attr.normal_landing_lag < boundary)
        boundary = data->attr.normal_landing_lag;
    int remaining = TMCue_Remaining(data->state.frame, data->state.rate, boundary);
    if (state == ASID_CAPTUREJUMP) {
        float held; /* A float, whatever MexTK's int says. */
        memcpy(&held, &data->state_var.state_var1, sizeof(held));
        int air = TMCue_Remaining(held, 1, (**stc_ftcommon).x3b8);
        if (air >= 0 && air < remaining) remaining = air;
    }
    if (attack &&!(data->kind == FTKIND_KIRBY && data->state_id == 352)) {
        if (data->flags.past_iasa) return 0; /* These attack entries clear the bit themselves. */
        TMCueScript script;
        memcpy(&script, &data->script, sizeof(script));
        int iasa = TMCue_ScriptIASA(&script, data->state.rate);
        if (iasa >= 0 && iasa < remaining) remaining = iasa;
    }
    if (thrown || ledge) {
        /* past_iasa can be stale from an earlier attack; use the tracked IASA. */
        if (data->TM.iasa_frames && data->TM.iasa_frames <= data->TM.state_frame) return 0;
        TMCueScript script;
        memcpy(&script, &data->script, sizeof(script));
        int iasa = TMCue_ScriptIASA(&script, data->state.rate);
        if (iasa >= 0 && iasa < remaining) remaining = iasa;
    }
    return remaining;
}

/* Called at the actual aerial landing entry, before the trigger timer can age.
 * Autocancels bypass this entry; G&W's uncancellable custom landing states are
 * not counted as missed cancels. Native rate scaling remains authoritative. */
void ActionCues_LCancel(GOBJ *gobj) {
    if (!live || !gobj || !gobj->userdata) return;
    FighterData *data = gobj->userdata;
    if (data->state_id < ASID_LANDINGAIRN || data->state_id > ASID_LANDINGAIRLW) return;
    OSDContext_LCancel(gobj);
    CueFighter *entry = get_fighter(gobj);
    if (entry) entry->missed_entry = (u8)data->input.timer_trigger_any_ignore_hitlag >= (**stc_ftcommon).lcancel_input_window;
}
static void full_shields(void) {
    if (!live || !(infinite_shields_option ? !!*infinite_shields_option :
        Settings_Get(TM_SETTING_FLAG, TM_FLAG_INFINITE_SHIELDS))) return;
    float health = (**stc_ftcommon).x260;
    for (int ply = 0; ply < 6; ++ply)
        for (int sub = 0; sub < 2; ++sub) {
            GOBJ *ft = Fighter_GetSubcharGObj(ply, sub);
            if (ft && !((FighterData *)ft->userdata)->flags.dead)
                ((FighterData *)ft->userdata)->shield.health = health;
        }
}
static int full_charge(void) { return live && Settings_Get(TM_SETTING_FLAG, TM_FLAG_FULL_CHARGE); }
static void Cue_Early(GOBJ *gobj) {
    full_shields();
    if (full_charge()) FullCharge_Early();
}
/* Between the fighters' animation (1) and input (3) callbacks: this p_link (7)
 * runs before theirs (MATCHPLINK_FIGHTER) at the same priority. */
static void Cue_Input(GOBJ *gobj) { if (full_charge()) FullCharge_Input(); }
static void Cue_Think(GOBJ *gobj) {
    if (!live) return;
    full_shields(); /* Runs after event-local shield writes. */
    unsigned frame = stc_match->time_frames;
    if (seen_frame && frame == last_frame) return;
    if (seen_frame && frame < last_frame) ActionCues_Clear();
    seen_frame = 1; last_frame = frame;
    int timing = Settings_Get(TM_SETTING_FLAG, TM_FLAG_LAST_BLOCKED_FRAME);
    int missed = Settings_Get(TM_SETTING_FLAG, TM_FLAG_MISSED_LCANCEL);
    int turn = Settings_Get(TM_SETTING_FLAG, TM_FLAG_RUN_TURNAROUND);
    for (int ply = 0; ply < 6; ++ply)
        for (int sub = 0; sub < 2; ++sub) {
            GOBJ *ft = Fighter_GetSubcharGObj(ply, sub);
            if (!ft) continue;
            FighterData *data = ft->userdata;
            CueFighter *entry = get_fighter(ft);
            if (!entry) continue;
            if (data->flags.dead) {
                entry->cue = (TMCueState){0}; entry->color = TM_CUE_NONE; entry->missed_entry = -1;
                entry->local_active = 0; entry->tangible_red = 0; entry->timing_active = 0;
                entry->timers_seen = 0; entry->counting = 0;
                continue;
            }
            /* After event code, so a timer it re-arms every frame never counts. */
            int timers[3] = {data->hurt.intang_frames.ledge, data->hurt.intang_frames.respawn, data->x2004};
            entry->counting = 0;
            for (unsigned i = 0; i < 3; ++i)
                if (entry->timers_seen && timers[i] > 0 && entry->timers[i] == timers[i] + 1)
                    entry->counting |= 1u << i;
            memcpy(entry->timers, timers, sizeof(timers));
            entry->timers_seen = 1;
            int frozen = data->flags.hitlag || data->flags.freeze;
            if (!tangibility_enabled() || ActionCues_IsProtected(ft)) entry->tangible_red = 0;
            else if (!entry->tangible_red) entry->tangible_red = 1;
            else if (!frozen) entry->tangible_red = entry->tangible_red % TM_CUE_PULSE_FRAMES + 1;
            if (data->state_id < ASID_LANDINGAIRN || data->state_id > ASID_LANDINGAIRLW)
                entry->missed_entry = -1;
            else if (entry->missed_entry < 0)
                entry->missed_entry = (u8)data->input.timer_trigger_any_ignore_hitlag >= (**stc_ftcommon).lcancel_input_window;
            int red = (turn && data->state_id == ASID_TURNRUN ? 2 : 0) |
                      (missed && entry->missed_entry > 0 ? 1 : 0);
            if (!missed && !turn) entry->cue.red = 0;
            entry->color = TMCue_Update(&entry->cue, data->state_id, data->state.frame, data->atk_instance,
                timing ? ActionCues_Remaining(ft) : -1, frozen, timing, red);
        }
    BindTimingShields(0); /* Include shield/flash effects spawned earlier this update. */
}
static void Cue_Draw(GOBJ *gobj, int pass) {
    FighterData *data = gobj->userdata;
    CueFighter *entry = 0;
    for (unsigned i = 0; i < countof(fighters); ++i)
        if (fighters[i].object == gobj) { entry = &fighters[i]; break; }
    if (!entry || !entry->draw) return;
    unsigned cue = live && !data->flags.dead ? entry->color : TM_CUE_NONE;
    if ((cue == TM_CUE_YELLOW || cue == TM_CUE_GREEN) &&
        !Settings_Get(TM_SETTING_FLAG, TM_FLAG_LAST_BLOCKED_FRAME)) cue = TM_CUE_NONE;
    unsigned red_enabled = (Settings_Get(TM_SETTING_FLAG, TM_FLAG_MISSED_LCANCEL) ? 1 : 0) |
        (Settings_Get(TM_SETTING_FLAG, TM_FLAG_RUN_TURNAROUND) ? 2 : 0);
    if (cue == TM_CUE_RED && !(red_enabled & entry->cue.red_source)) cue = TM_CUE_NONE;
    /* Use current effective whole-body hurt status, not the action name or a
     * remaining-frame timer: script dodges and engine ledge/respawn protection
     * meet here. Read at draw time so pause, toggles and restores are immediate. */
    int tangibility = live && !data->flags.dead && tangibility_enabled();
    int tangible = tangibility && !ActionCues_IsProtected(gobj);
    int cpu_override = cpu_invincibility_option && cpu_fighter(data);
    uint32_t cpu_color = cpu_override ? TMCue_CPUInvincibilityColor(*cpu_invincibility_option) : 0;
    int protected = live && !data->flags.dead && !tangibility &&
        (cpu_override ? !!cpu_color : Settings_Get(TM_SETTING_FLAG, TM_FLAG_INVINCIBILITY)) &&
        ActionCues_IsProtected(gobj);
    int local = live && !data->flags.dead && entry->local_active;
    int timing_local = live && !data->flags.dead && entry->timing_active;
    /* Invincibility Stoplight: its own setting, for everyone, whatever the
     * protection tint's color, CPU palette or Ledgedash highlight. */
    int ending = live && !data->flags.dead && ActionCues_IsProtected(gobj) &&
        Settings_Get(TM_SETTING_FLAG, TM_FLAG_INVINCIBILITY_ENDING) ? ActionCues_ProtectionLeft(gobj) : 0;
    if (ending < 1 || ending > TM_CUE_ENDING_FRAMES) ending = 0;
    if (!cue && !protected && !local && !tangible && !timing_local && !ending) { entry->draw(gobj, pass); return; }
    /* Render-time composition: native/event colanim state survives byte-for-byte.
     * Timing explicitly replaces missed-cancel red, including Lab's own overlay. */
    ColorOverlay saved[3];
    memcpy(saved, data->color, sizeof(saved));
    /* Native 0x800C0658 selects slot 0 when its colanim ID is nonzero,
     * otherwise slot 1. Disabling slot 0's color flag does not select slot 1. */
    unsigned selected = data->color[0].colanim ? 0 : 1;
    for (unsigned i = 0; i < 3; ++i) data->color[i].color_enable = 0;
    static const GXColor colors[] = {{0,0,0,0}, TM_CUE_YELLOW_COLOR, TM_CUE_GREEN_COLOR, TM_CUE_RED_COLOR};
    GXColor color = colors[cue];
    if (!cue && !protected && local) color = entry->local_color;
    if (cue == TM_CUE_RED) color.a = TMCue_RedAlpha(entry->cue.red);
    if (protected && cue != TM_CUE_YELLOW && cue != TM_CUE_GREEN) {
        uint32_t rgba = cpu_override ? cpu_color : protection_color(data);
        color = (GXColor){rgba >> 24, rgba >> 16, rgba >> 8, 112};
    }
    /* Red on the 8th to 5th frames from the end, yellow on the last four.
     * Actionable Yellow/Green keeps its priority, as over protection. */
    if (ending && cue != TM_CUE_YELLOW && cue != TM_CUE_GREEN) {
        static const GXColor stoplight[] = {TM_CUE_ENDING_YELLOW_COLOR, TM_CUE_ENDING_RED_COLOR};
        color = stoplight[ending > TM_CUE_ENDING_YELLOW_FRAMES];
    }
    /* Dropped invincibility must remain visible even over timing/local tints. */
    if (tangible) {
        color = colors[TM_CUE_RED];
        color.a = TMCue_RedAlpha(entry->tangible_red ? entry->tangible_red - 1 : 0);
    }
    /* Event-specific recovery confirmation keeps the same timing priority,
     * including an immediate next action with its own global cue/protection. */
    if (timing_local) color = entry->timing_color;
    data->color[selected].hex = color;
    data->color[selected].color_enable = 1;
    entry->draw(gobj, pass);
    memcpy(data->color, saved, sizeof(saved));
}
void ActionCues_Clear(void) {
    Powershield_Clear();
    OSDContext_Clear();
    ASMash_Clear();
    for (unsigned i = 0; i < countof(fighters); ++i) {
        fighters[i].cue = (TMCueState){0};
        fighters[i].color = TM_CUE_NONE; fighters[i].missed_entry = -1;
        fighters[i].local_active = 0; fighters[i].timing_active = 0;
        fighters[i].tangible_red = 0;
        fighters[i].timers_seen = 0; fighters[i].counting = 0;
    }
    seen_frame = 0; /* Retain original draw callbacks while clearing tracking. */
}
void ActionCues_SceneChange(void) {
    BindTimingShields(1);
    live = 0; manager = 0;
    infinite_shields_option = 0;
    tangibility_option = 0;
    cpu_invincibility_option = 0; /* Event modules may unload after this callback. */
    ActionCues_Clear(); /* Native scene cleanup owns fighters and the service GOBJ. */
}
void ActionCues_MatchStart(void) {
    if (manager) return;
    infinite_shields_option = 0;
    tangibility_option = 0;
    cpu_invincibility_option = 0;
    memset(fighters, 0, sizeof(fighters)); ActionCues_Clear(); live = 1;
    manager = GObj_Create(0, 7, 0);
    if (!manager) { live = 0; return; }
    GObj_AddProc(manager, Cue_Early, 0);
    GObj_AddProc(manager, Cue_Input, 3);
    GObj_AddProc(manager, Cue_Think, 23); /* After fighter/item/event and trail callbacks. */
}
