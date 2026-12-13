#ifndef TM_OSD_CONTEXT_H
#define TM_OSD_CONTEXT_H
#include <stdint.h>
/* Runtime side table: no fighter-layout, recording-format or save changes. */
typedef struct TMOSDContext {
    uint32_t frame, seen;
    int state, attack, airborne, shine, shield, victim;
    unsigned state_hl, previous_hl, air_hl, shine_hl, shield_hl, victim_hl, recovery_hl;
    int cancelled;
} TMOSDContext;
void TMOSDContext_Step(TMOSDContext *ctx, uint32_t frame, int state, int attack,
    int airborne, int shine, int shield, int victim, int hitlag, int dead);
unsigned TMOSDContext_Hitlag(const TMOSDContext *ctx, unsigned category);
/* Return the native opportunity count and anchor/source indexes; 0 = no result. */
int TMOSD_WaitFrames(const uint16_t *states, const uint16_t *frames, unsigned count,
    unsigned normal_lag, int *anchor, int *source);
enum { TM_SHINE_PENDING, TM_SHINE_JUMP, TM_SHINE_DOUBLE_TURN, TM_SHINE_FAIL };
typedef struct TMShineEpisode {
    uint32_t frame, seen;
    int state;
    unsigned hitlag, opportunity, first_turn, turns, done;
    uint32_t prepared_frame;
    int prepared, prepared_state, waiting_turn;
    unsigned jump_opportunity; // Airborne loops with no remaining jump do not advance it.
    unsigned elapsed, released; // Fifteen unfrozen opportunities; delayed failure also survives B release.
} TMShineEpisode;
void TMShine_Tick(TMShineEpisode *shine, uint32_t frame, int state, int hitlag, int dead);
void TMShine_Before(TMShineEpisode *shine, uint32_t frame, int state, int frozen, int jump_available);
int TMShine_After(TMShineEpisode *shine, uint32_t frame, int state, int frozen);
/* Act OoAttack: one grounded attack, throw, ledge attack or missed grab, then its
 * actionable recovery. States are already normalized by ActionCues_CommonState. */
#define TM_ATTACK_WINDOW 13
typedef struct TMAttackEpisode {
    int state, active;
    unsigned instance, hitlag, opportunity;
    uint32_t prepared_frame;
    int prepared, prepared_state;
    unsigned prepared_instance;
} TMAttackEpisode;
int TMAttack_Tracked(int state);
/* Catch or CatchDash: a grab whose IASA is empty, so it acts only from the Wait
 * its animation ends in. One that catches moves on to CatchPull and reports nothing. */
int TMAttack_Grab(int state);
/* Wait, crouch and Act OoWait's buffered walk/turn/squat: not yet an action. */
int TMAttack_Idle(int state);
void TMAttack_Tick(TMAttackEpisode *attack, int state, unsigned instance, int hitlag, int dead);
void TMAttack_Before(TMAttackEpisode *attack, uint32_t frame, int state, unsigned instance,
    int actionable, int frozen);
/* Return the 1-based actionable frame of the action just taken; 0 = none. */
unsigned TMAttack_After(TMAttackEpisode *attack, uint32_t frame, int state, unsigned instance, int frozen);
/* Act Oo OSDs other than Jump Out Of Shine, which reports FAIL: an attempt with
 * no result after this many unfrozen updates shows a blank "--" result, so a
 * stable layout never keeps showing an older attempt's frame. */
#define TM_NO_ACTION_FRAMES 20
typedef struct TMNoAction {
    int pending, elapsed;
    const char *label; /* Source row (Act OoWait/OoAttack); 0 = two-row result. */
} TMNoAction;
/* delay: updates before the first actionable one, e.g. normal landing lag. */
void TMNoAction_Start(TMNoAction *wait, int delay, const char *label);
void TMNoAction_Result(TMNoAction *wait);
/* Advance one update; return 1 once, when the attempt runs out. */
int TMNoAction_Tick(TMNoAction *wait, int frozen, int dead);
#endif
