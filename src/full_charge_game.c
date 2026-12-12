#include "events.h"
#include "full_charge.h"
#include <stddef.h>

/* Full Charge B Moves (T11): every charge move comes out fully charged, for
 * humans, CPUs and Kirby's copies alike. The game keeps a charge in one of
 * three places (names and offsets from doldecomp/melee's ft and it kinds):
 *
 * - Stored charges, a count in the fighter's variables that stays between
 *   uses: Samus's Charge Shot, Donkey Kong's Giant Punch, Mewtwo's Shadow Ball
 *   and Sheik's Needles. Kept full every frame, so B fires the full one at
 *   once, the way it does after you've charged it.
 * - Held charges, a count in the state's variables while B is held: Marth's
 *   Shield Breaker, Roy's Flare Blade, Link's and Young Link's bows, Luigi's
 *   Green Missile, Pikachu's and Pichu's Skull Bash and Jigglypuff's Rollout.
 *   FullCharge_Input fills them before the input callback can release them,
 *   so a tap releases the full one too.
 * - Projectile charges, a float on the item: Ness's PK Flash and Zelda's Din's
 *   Fire still travel while B is held, but explode full size whenever they go
 *   off. */

#define FIGHTER_VAR(data, offset) ((u8 *)(data) + 0x222C + (offset))
#define STATE_VAR(data, offset) ((u8 *)(data) + 0x2340 + (offset))
#define ITEM_KIRBY_PK_FLASH 145 /* It_Kind_Kirby_NessPKFlush; MexTK's enum skips the copy items. */
typedef char full_charge_layout[(offsetof(FighterData, fighter_var) == 0x222C &&
    offsetof(FighterData, state_var) == 0x2340 && offsetof(FighterData, special_attributes) == 0x2D4 &&
    offsetof(FighterData, cb.Anim) == 0x21A0 && offsetof(ItemData, itData) == 0xC4 &&
    offsetof(ItemData, item_var) == 0xDD4 && ITEM_NESSPKFLASH == 68 && ITEM_ZELDAFIRE == 108) ? 1 : -1];

static float attr_float(FighterData *data, unsigned offset) {
    return *(float *)((u8 *)data->special_attributes + offset);
}
static s32 attr_int(FighterData *data, unsigned offset) {
    return *(s32 *)((u8 *)data->special_attributes + offset);
}
/* Kirby's copy ability (ftKb_FighterVars hat.kind), the copied fighter's kind. */
static s32 kirby_copy(FighterData *data) { return *(s32 *)FIGHTER_VAR(data, 0xC); }
static int is(FighterData *data, int kind, int copy) {
    return data->kind == kind && (kind != FTKIND_KIRBY || kirby_copy(data) == copy);
}

/* Stored charges: the count's offset in the fighter variables, and its full
 * value's in the special attributes (a float, or Sheik's six needles). */
typedef struct StoredCharge {
    u8 kind, copy;
    u16 count, full;
    u8 how;
} StoredCharge;
enum { FULL_FLOAT, FULL_INT, FULL_SIX };
static const StoredCharge stored[] = {
    {FTKIND_SAMUS, 0, 0x4, 0x18, FULL_FLOAT}, /* u.ss.x2230 to ftSs_DatAttrs x18 (7). */
    {FTKIND_DK, 0, 0x0, 0x2C, FULL_INT}, /* u.dk.x222C to SpecialN.x2C_MAX_ARM_SWINGS (10). */
    {FTKIND_MEWTWO, 0, 0x8, 0x0, FULL_FLOAT}, /* x2234_shadowBallCharge to its charge cycles (7). */
    {FTKIND_SHEIK, 0, 0x0, 0, FULL_SIX}, /* u.sk.x0, the needles, at most 6. */
    {FTKIND_KIRBY, FTKIND_SAMUS, 0xA8, 0x168, FULL_FLOAT}, /* specialn_ss_charge_time */
    {FTKIND_KIRBY, FTKIND_DK, 0xBC, 0x190, FULL_INT}, /* specialn_dk_swings_to_full_charge */
    {FTKIND_KIRBY, FTKIND_MEWTWO, 0x9C, 0x384, FULL_FLOAT}, /* specialn_mt_charge_time */
    {FTKIND_KIRBY, FTKIND_SHEIK, 0xB4, 0, FULL_SIX},
};

/* Held charges, by how their charging state counts.
 * HOLD_COUNT: the animation callback adds 1 and launches once the count is
 *   past the full value, a float; the input callback launches with the count
 *   when B is let go (Luigi's ftLg_SpecialSHold_Anim, Pikachu's
 *   ftPk_SpecialSHold_Anim). Either way it's the first count past it.
 * HOLD_ANIM: Shield Breaker and Flare Blade release their full charge only
 *   from the animation callback, into a state of its own (SpecialNEnd1, with
 *   the full hitbox and Roy's self-damage), once the frame count passes the
 *   charge iterations times 30 (ftMs_SpecialNLoop_Anim). Letting go of B
 *   releases a weaker one, so FullCharge_Input sets the count there and runs
 *   that callback, as the game would one frame later.
 * HOLD_ROLLOUT: the count goes up to the full value and stays there
 *   (ftPr_SpecialNLoop_Anim); the input callback rolls at its speed.
 * HOLD_BOW: a float, full at the max charge, from the bow's start through the
 *   end state, whose collision callback fires the arrow with it. */
enum { HOLD_COUNT, HOLD_ANIM, HOLD_ROLLOUT, HOLD_BOW };
typedef struct HeldCharge {
    u8 kind, copy, how;
    u16 state, air; /* Its grounded and aerial charging states; a bow's first and last. */
    u16 count, full; /* Offsets into the state variables and the special attributes. */
} HeldCharge;
static const HeldCharge held[] = {
    {FTKIND_MARTH, 0, HOLD_ANIM, 342, 346, 0x0, 0x0}, /* SpecialNLoop, SpecialAirNLoop: 4 iterations. */
    {FTKIND_ROY, 0, HOLD_ANIM, 342, 346, 0x0, 0x0}, /* The same states, 7 iterations. */
    {FTKIND_KIRBY, FTKIND_MARTH, HOLD_ANIM, 493, 497, 0x0, 0x35C},
    {FTKIND_KIRBY, FTKIND_ROY, HOLD_ANIM, 531, 535, 0x0, 0x370},
    {FTKIND_LUIGI, 0, HOLD_COUNT, 344, 350, 0x0, 0xC}, /* SpecialSHold, SpecialAirSHold: past 90. */
    {FTKIND_PIKACHU, 0, HOLD_COUNT, 344, 349, 0x0, 0x24}, /* The same, past 90. */
    {FTKIND_PICHU, 0, HOLD_COUNT, 344, 349, 0x0, 0x24}, /* Past 180. */
    {FTKIND_JIGGLYPUFF, 0, HOLD_ROLLOUT, 348, 356, 0x2C, 0xA4}, /* SpecialNLoop, SpecialAirNChargeLoop: 180. */
    {FTKIND_KIRBY, FTKIND_JIGGLYPUFF, HOLD_ROLLOUT, 477, 485, 0x2C, 0x324},
    {FTKIND_LINK, 0, HOLD_BOW, 344, 349, 0x4, 0x0}, /* SpecialNStart to SpecialAirNEnd: 60. */
    {FTKIND_YOUNGLINK, 0, HOLD_BOW, 344, 349, 0x4, 0x0}, /* Link's states: 45. */
    {FTKIND_KIRBY, FTKIND_LINK, HOLD_BOW, 401, 406, 0x4, 0x268},
    {FTKIND_KIRBY, FTKIND_YOUNGLINK, HOLD_BOW, 514, 519, 0x4, 0x27C},
};
static const HeldCharge *held_charge(FighterData *data) {
    for (unsigned i = 0; i < countof(held); ++i) {
        const HeldCharge *charge = &held[i];
        if (!is(data, charge->kind, charge->copy)) continue;
        int state = data->state_id;
        if (charge->how == HOLD_BOW ? state >= charge->state && state <= charge->air :
            state == charge->state || state == charge->air) return charge;
    }
    return 0;
}
/* The first count the animation callback launches a HOLD_COUNT move at. */
static s32 launch_count(FighterData *data, const HeldCharge *charge) {
    return (s32)attr_float(data, charge->full) + 1;
}

static FighterData *live_fighter(GOBJ *fighter) {
    FighterData *data = fighter ? fighter->userdata : 0;
    return data && !data->flags.dead && !data->flags.sleep ? data : 0;
}

void FullCharge_Early(void) {
    for (int ply = 0; ply < 6; ++ply)
        for (int sub = 0; sub < 2; ++sub) {
            FighterData *data = live_fighter(Fighter_GetSubcharGObj(ply, sub));
            if (!data) continue;
            for (unsigned i = 0; i < countof(stored); ++i) {
                const StoredCharge *charge = &stored[i];
                if (!is(data, charge->kind, charge->copy)) continue;
                *(s32 *)FIGHTER_VAR(data, charge->count) = charge->how == FULL_SIX ? 6 :
                    charge->how == FULL_INT ? attr_int(data, charge->full) : (s32)attr_float(data, charge->full);
            }
            /* One short, so a held B's animation callback launches at exactly
             * the count it would have after a full charge. */
            const HeldCharge *charge = held_charge(data);
            if (charge && charge->how == HOLD_COUNT)
                *(s32 *)STATE_VAR(data, charge->count) = launch_count(data, charge) - 1;
        }
    if (!*stc_gobj_lookup) return;
    for (GOBJ *object = (*stc_gobj_lookup)[MATCHPLINK_ITEM]; object; object = object->next) {
        ItemData *item = object->userdata;
        if (!item || (item->kind != ITEM_NESSPKFLASH && item->kind != ITEM_KIRBY_PK_FLASH &&
            item->kind != ITEM_ZELDAFIRE)) continue;
        /* The charge (itemVar xDD8) and its max, the item's special attribute
         * x4: FLASH_HITBOX_SIZE_MUL, or Din's Fire's. The explosion takes it. */
        if (item->itData && item->itData->param_ext)
            memcpy(&item->item_var.var2, &item->itData->param_ext[1], sizeof(float));
    }
}

void FullCharge_Input(void) {
    for (int ply = 0; ply < 6; ++ply)
        for (int sub = 0; sub < 2; ++sub) {
            GOBJ *fighter = Fighter_GetSubcharGObj(ply, sub);
            FighterData *data = live_fighter(fighter);
            const HeldCharge *charge = data ? held_charge(data) : 0;
            /* Neither callback runs in hitlag, so nothing can release it there. */
            if (!charge || data->flags.hitlag || data->flags.freeze) continue;
            u8 *count = STATE_VAR(data, charge->count);
            switch (charge->how) {
            case HOLD_COUNT: *(s32 *)count = launch_count(data, charge); break;
            case HOLD_ROLLOUT: *(s32 *)count = (s32)attr_float(data, charge->full); break;
            case HOLD_BOW: *(float *)count = attr_float(data, charge->full); break;
            case HOLD_ANIM:
                *(s32 *)count = attr_int(data, charge->full) * 30;
                if (data->cb.Anim) data->cb.Anim(fighter);
                break;
            }
        }
}
