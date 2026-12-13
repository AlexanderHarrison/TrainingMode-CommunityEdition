#include "osd_context.h"
#include "../MexTK/mex.h"
static void increment(unsigned *value) { if (*value < 999) ++*value; }
static int shine_state(int state) { return state >= 360 && state <= 369; }
static int shine_start(int state) { return state == 360 || state == 365; }
static int shine_loop(int state) { return state == 361 || state == 366; }
static int shine_turn(int state) { return state == 364 || state == 369; }
void TMShine_Tick(TMShineEpisode *s, uint32_t frame, int state, int hitlag, int dead) {
    if (s->seen && frame == s->frame) return;
    if (dead || (!shine_state(state) && !s->released) || (s->seen && frame < s->frame) ||
        (shine_start(state) && !shine_start(s->state))) *s = (TMShineEpisode){0};
    if (!dead && shine_state(state) && hitlag && !s->done) increment(&s->hitlag);
    s->seen = 1; s->frame = frame; s->state = state;
}
void TMShine_Before(TMShineEpisode *s, uint32_t frame, int state, int frozen, int jump_available) {
    if (s->prepared_frame == frame && s->prepared_state) return;
    s->prepared = 0;
    if (frozen || s->done || !shine_loop(state)) return;
    /* Turn IASA is empty. Wait for the engine to restore the loop, rather than
     * treating the two native turn-animation steps as actionable delay. */
    if (s->waiting_turn) { s->opportunity = s->jump_opportunity = 0; s->waiting_turn = 0; }
    increment(&s->opportunity);
    increment(&s->elapsed);
    if (jump_available) increment(&s->jump_opportunity);
    s->prepared = 1; s->prepared_frame = frame; s->prepared_state = state;
}
int TMShine_After(TMShineEpisode *s, uint32_t frame, int state, int frozen) {
    if (frozen || s->done) return TM_SHINE_PENDING;
    if (!s->prepared || s->prepared_frame != frame) {
        if (!s->released) return TM_SHINE_PENDING;
        if (s->prepared_frame != frame || s->prepared_state != -1) {
            increment(&s->elapsed); s->prepared_frame = frame; s->prepared_state = -1;
        }
        if (s->elapsed < 15) return TM_SHINE_PENDING;
        s->done = 1; return TM_SHINE_FAIL;
    }
    s->prepared = 0;
    if (shine_turn(state)) {
        if (!s->turns) {
            s->first_turn = s->opportunity; s->turns = 1; s->waiting_turn = 1;
            if (s->elapsed >= 15) { s->done = 1; return TM_SHINE_FAIL; }
            return TM_SHINE_PENDING;
        }
        s->turns = 2; s->done = 1;
        return TM_SHINE_DOUBLE_TURN;
    }
    if (state >= ASID_KNEEBEND && state <= ASID_JUMPAERIALB && s->jump_opportunity) {
        s->done = 1;
        return TM_SHINE_JUMP;
    }
    if (state == 363 || state == 368) { s->released = 1; s->prepared_state = -1; }
    if (s->elapsed >= 15) { s->done = 1; return TM_SHINE_FAIL; }
    return TM_SHINE_PENDING; /* A released shine remains pending until the deadline. */
}
int TMAttack_Grab(int state) { return state == ASID_CATCH || state == ASID_CATCHDASH; }
int TMAttack_Tracked(int state) {
    return (state >= ASID_ATTACK11 && state <= ASID_ATTACKLW4) ||
        (state >= ASID_THROWF && state <= ASID_THROWLW) ||
        state == ASID_CLIFFATTACKSLOW || state == ASID_CLIFFATTACKQUICK || TMAttack_Grab(state);
}
int TMAttack_Idle(int state) {
    return state == ASID_WAIT || (state >= ASID_WALKSLOW && state <= ASID_TURN) ||
        (state >= ASID_SQUAT && state <= ASID_SQUATRV);
}
void TMAttack_Tick(TMAttackEpisode *a, int state, unsigned instance, int hitlag, int dead) {
    if (dead) { *a = (TMAttackEpisode){0}; return; }
    if (!TMAttack_Tracked(state)) return;
    if (!a->active || state != a->state || instance != a->instance)
        *a = (TMAttackEpisode){.state = state, .instance = instance, .active = 1};
    if (hitlag) increment(&a->hitlag);
}
void TMAttack_Before(TMAttackEpisode *a, uint32_t frame, int state, unsigned instance,
    int actionable, int frozen) {
    a->prepared = 0;
    if (frozen || !a->active) return;
    if (TMAttack_Tracked(state)) {
        /* The animation tick normally starts the episode; cover a missed one. */
        if (state != a->state || instance != a->instance) TMAttack_Tick(a, state, instance, 0, 0);
        if (!actionable) return;
    } else if (!TMAttack_Idle(state)) {
        /* Hit or grabbed. Throws into Wait are reported here and by Act OoWait. */
        a->active = 0;
        return;
    }
    if (++a->opportunity > TM_ATTACK_WINDOW) { a->active = 0; return; }
    a->prepared = 1; a->prepared_frame = frame;
    a->prepared_state = state; a->prepared_instance = instance;
}
unsigned TMAttack_After(TMAttackEpisode *a, uint32_t frame, int state, unsigned instance, int frozen) {
    if (frozen || !a->prepared || a->prepared_frame != frame) return 0;
    a->prepared = 0;
    if (state == a->prepared_state && instance == a->prepared_instance) return 0;
    if (TMAttack_Idle(state)) return 0;
    a->active = 0;
    return a->opportunity;
}
void TMNoAction_Start(TMNoAction *n, int delay, const char *label) {
    n->pending = 1; n->elapsed = -delay; n->label = label;
}
void TMNoAction_Result(TMNoAction *n) { n->pending = 0; }
int TMNoAction_Tick(TMNoAction *n, int frozen, int dead) {
    if (dead) n->pending = 0;
    if (!n->pending || frozen || ++n->elapsed < TM_NO_ACTION_FRAMES) return 0;
    n->pending = 0;
    return 1;
}
void TMOSDContext_Step(TMOSDContext *c, uint32_t frame, int state, int attack,
    int airborne, int shine, int shield, int victim, int hitlag, int dead) {
    if (c->seen && frame == c->frame) return;
    if (dead || state <= ASID_REBIRTHWAIT ||
        (state >= ASID_CLIFFCATCH && state <= ASID_CLIFFWAIT) || (c->seen && frame < c->frame)) {
        *c = (TMOSDContext){0};
        c->seen = 1; c->frame = frame; c->state = state; c->attack = attack;
        return;
    }
    int changed = c->seen && (state != c->state || attack != c->attack);
    if (changed) {
        c->previous_hl = c->state_hl;
        int was_landing = c->state == ASID_LANDING || c->state == ASID_LANDINGFALLSPECIAL ||
            (c->state >= ASID_LANDINGAIRN && c->state <= ASID_LANDINGAIRLW);
        if ((state == ASID_WAIT && !was_landing) || state == ASID_LANDING || state == ASID_LANDINGFALLSPECIAL ||
            (state >= ASID_LANDINGAIRN && state <= ASID_LANDINGAIRLW))
            c->recovery_hl = c->airborne ? c->air_hl : c->state_hl;
        c->state_hl = 0;
    }
    if (airborne && !c->airborne) c->air_hl = 0;
    if (shine && !c->shine) c->shine_hl = 0;
    if (shield && !c->shield) c->shield_hl = 0;
    if (victim && !c->victim) c->victim_hl = 0;
    if (hitlag) {
        increment(&c->state_hl);
        int landing = state == ASID_LANDING || state == ASID_LANDINGFALLSPECIAL ||
            (state >= ASID_LANDINGAIRN && state <= ASID_LANDINGAIRLW);
        if (airborne || landing) increment(&c->air_hl);
        if (landing || state == ASID_WAIT) increment(&c->recovery_hl);
        if (shine) increment(&c->shine_hl);
        if (shield) increment(&c->shield_hl);
        if (victim) increment(&c->victim_hl);
    }
    c->seen = 1; c->frame = frame; c->state = state; c->attack = attack;
    c->airborne = airborne; c->shine = shine; c->shield = shield; c->victim = victim;
}
unsigned TMOSDContext_Hitlag(const TMOSDContext *c, unsigned category) {
    switch (category) {
    case 0: case 1: case 18: case 20: return c->air_hl;
    case 3: return c->shield_hl;
    case 8: return c->shine ? c->shine_hl : c->state_hl;
    case 16: return c->recovery_hl;
    case 28: return c->victim_hl;
    default: return c->state_hl;
    }
}
int TMOSD_WaitFrames(const uint16_t *states, const uint16_t *frames, unsigned count,
    unsigned normal_lag, int *anchor, int *source) {
    if (count > 6) count = 6;
    unsigned i = 0;
    for (; i < count; ++i) {
        int state = states[i];
        if (state == ASID_WAIT || state == ASID_LANDING || state == ASID_LANDINGFALLSPECIAL ||
            (state >= ASID_LANDINGAIRN && state <= ASID_LANDINGAIRLW)) break;
        if (state != ASID_WALKSLOW && state != ASID_WALKMIDDLE && state != ASID_WALKFAST &&
            state != ASID_TURN && state != ASID_SQUAT) return 0;
    }
    if (i == count) return 0;
    *anchor = i;
    *source = states[i] == ASID_WAIT ? i + 1 : i;
    if ((unsigned)*source >= count) return 0;
    int result = 1 - (states[i] == ASID_LANDING ? (int)normal_lag : 0);
    if (states[i] == ASID_LANDINGFALLSPECIAL ||
        (states[i] >= ASID_LANDINGAIRN && states[i] <= ASID_LANDINGAIRLW)) result -= frames[i];
    for (unsigned j = 0; j <= i; ++j) {
        result += frames[j];
        if (states[j] == ASID_TURN || states[j] == ASID_WAIT) --result;
    }
    return result >= 1 && result <= 13 ? result : 0;
}
