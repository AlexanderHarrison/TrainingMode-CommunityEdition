#ifndef TM_FULL_CHARGE_H
#define TM_FULL_CHARGE_H

/* Full Charge B Moves (T11), a global setting (TM_FLAG_FULL_CHARGE): every
 * charge move comes out fully charged every time, with no charging. The
 * shared match service (action_cues_game.c) calls these while it's On. */

/* Before fighter processing (priority 0): stored charges, the held charges
 * whose animation releases them one short of full, and the projectiles. */
void FullCharge_Early(void);
/* After the fighters' animation callbacks and before their input callbacks
 * (priority 3, on a p_link below the fighters'): the held charges full, so
 * letting go of B on any frame releases the full one. */
void FullCharge_Input(void);

#endif
