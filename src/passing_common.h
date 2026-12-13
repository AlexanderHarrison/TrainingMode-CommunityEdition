#ifndef PASSING_COMMON_H
#define PASSING_COMMON_H

/* What Passing Practice CPU Partner (passing.c) and Passing Practice Co-op (coop_passing.c) share:
 * the menu values both show, placing the players, the floating enemy and the
 * enemy's escape when its hitstun ends. Everything is static, so each event's
 * DAT has its own copy, as with stage_points.h. */
#include "events.h"
#include "stage_points.h"

// Menu values -------------------------------------------------------------------

enum mode { MODE_FROZEN, MODE_RISING, MODE_COUNT };
static const char *Values_Mode[] = {"Frozen %", "Rising %"};
static const char *Values_Percent[] = {
    "0%", "10%", "20%", "30%", "40%", "50%", "60%", "70%", "80%", "90%", "100%",
    "110%", "120%", "130%", "140%", "150%", "160%", "170%", "180%", "190%", "200%",
};
static const char *Values_OnOff[] = {"Off", "On"};
static const char *Values_Distance[] = {"Very Close", "Close", "Medium", "Far", "Very Far"};
static const float Distances[] = {20, 30, 42, 55, 70};
enum side { SIDE_LEFT, SIDE_RIGHT, SIDE_RANDOM };
static const char *Values_Side[] = {"Left", "Right", "Random"};
enum facing { FACING_TOWARD, FACING_AWAY };
static const char *Values_Facing[] = {"Toward", "Away"};

// Players ---------------------------------------------------------------------

static GOBJ *Body(int ply, int ms) {
    GOBJ *leader = Fighter_GetGObj(ply);
    if (!ms) return leader;
    // Zelda and Sheik's second GOBJ is a sleeping form; only Nana follows along.
    if (!leader || !((FighterData *)leader->userdata)->flags.has_follower) return 0;
    return Fighter_GetSubcharGObj(ply, ms);
}
static FighterData *Data(int ply) { return Fighter_GetGObj(ply)->userdata; }

static void SetPercent(int ply, float percent) {
    for (int ms = 0; ms < 2; ms++) {
        GOBJ *fighter = Body(ply, ms);
        if (!fighter) continue;
        FighterData *ft = fighter->userdata;
        ft->dmg.percent = percent;
        // Pending damage to add, not a copy of the percent.
        ft->dmg.percent_temp = 0;
    }
    Fighter_SetHUDDamage(ply, percent);
}

static float Sign(float x) { return x < 0 ? -1 : 1; }

static void PlaceAt(GOBJ *fighter, Vec3 ground, int line, int facing) {
    if (!fighter) return;
    FighterData *ft = fighter->userdata;
    GroundAt(fighter, ground, line);
    ft->facing_direction = ft->facing_direction_prev = facing;
    Fighter_EnterWait(fighter);
    Fighter_UpdateCameraBox(fighter);
}
// The fighter, and Nana a little behind Popo.
static void PlacePlayer(int ply, Vec3 ground, int line, int facing) {
    PlaceAt(Body(ply, 0), ground, line, facing);
    ground.X -= facing * 6;
    Vec3 behind;
    int behind_line;
    GroundPoint(ground.X, &behind, &behind_line);
    PlaceAt(Body(ply, 1), behind, behind_line, facing);
}
// A CPU's Nana sits out: only Popo is passed around.
static void BenchFollower(int ply) {
    GOBJ *nana = Body(ply, 1);
    if (!nana) return;
    FighterData *ft = nana->userdata;
    if (ft->state_id != ASID_SLEEP) Fighter_EnterSleep(nana, 1);
    ft->phys.pos.X = 999.f;
    ft->phys.pos.Y = -999.f;
}

/* Where a fighter's body is: the middle of its hurtboxes, from its feet. */
static Vec2 BodyOffset(FighterData *ft) {
    float x = 0, y = 0;
    int count = 0;
    for (int i = 0; i < ft->hurt_num && i < 15; i++) {
        FtHurt *hurt = &ft->hurtbox[i];
        x += (hurt->hurt1_pos.X + hurt->hurt2_pos.X) * .5f;
        y += (hurt->hurt1_pos.Y + hurt->hurt2_pos.Y) * .5f;
        count++;
    }
    Vec2 standing = {0, 8 * ft->scale.Y};
    if (!count) return standing;
    Vec2 offset = {x / count - ft->phys.pos.X, y / count - ft->phys.pos.Y};
    // Right after it's moved, the hurtboxes are still where it was.
    if (fabs(offset.X) > 15 * ft->scale.Y || offset.Y < -10 * ft->scale.Y || offset.Y > 25 * ft->scale.Y)
        return standing;
    return offset;
}

static bool OnLedge(FighterData *ft) { return ft->state_id >= ASID_CLIFFCATCH && ft->state_id <= ASID_CLIFFJUMPQUICK2; }

// The floating enemy -------------------------------------------------------

/* While it waits to be hit, the enemy is held in Fall, as Low Laser Puff
 * Practice holds Puff: its own physics callback pins it, and a no-op
 * collision callback keeps it from landing. Any hit replaces both. */
static Vec3 float_spot;   // Feet.
static void HoldEnemy(GOBJ *fighter) {
    FighterData *ft = fighter->userdata;
    ft->phys.pos = float_spot;
    ClearVelocity(ft);
}
static void HoldEnemyCollision(GOBJ *fighter) { }
static bool Floating(FighterData *ft) { return ft->cb.Phys == HoldEnemy; }

static void FloatEnemy(int ply, Vec3 feet, int facing) {
    GOBJ *fighter = Body(ply, 0);
    FighterData *ft = fighter->userdata;
    float_spot = feet;
    ft->phys.pos = feet;
    ClearVelocity(ft);
    ft->facing_direction = ft->facing_direction_prev = facing;
    Fighter_SetAirborne(ft);
    ActionStateChange(0, 1, -1, fighter, ASID_FALL, 0, 0);
    ft->cb.Anim = 0;
    ft->cb.IASA = 0;
    ft->cb.Phys = HoldEnemy;
    ft->cb.Coll = HoldEnemyCollision;
    ft->cpu.ai = 15;
    Fighter_ZeroCPUInputs(ft);
    ft->hurt.kind_game = ft->hurt.kind_script = 0;
    ft->hurt.intang_frames.ledge = ft->hurt.intang_frames.respawn = 0;
    Fighter_SetAllHurtboxState(fighter, 0);
    UpdatePosition(fighter);
    Fighter_UpdateCameraBox(fighter);
}
// Puts the enemy's body, not its feet, at a spot.
static void MoveFloat(int ply, Vec2 body) {
    FighterData *ft = Data(ply);
    Vec2 offset = BodyOffset(ft);
    float_spot = (Vec3){body.X - offset.X, body.Y - offset.Y, 0};
}

/* Reset If Hitstun Ends: the frame the enemy can act in the air again, it
 * double jumps away (escape.dir), and the volley is over. */
static struct escape { int dir, at; } escape;
static bool CanAct(FighterData *enemy) {
    return enemy->phys.air_state && !enemy->flags.hitstun && !enemy->flags.freeze && !Floating(enemy);
}
/* The enemy never acts on its own: no DI, no tech, no jump out of tumble. An
 * escape holds the stick away, and presses X on its first frame (escape.at,
 * the event's frame count `now`), which the enemy's own input proc reads later
 * this frame. */
static void EnemyInputs(FighterData *enemy, int now) {
    enemy->cpu.ai = 15;
    Fighter_ZeroCPUInputs(enemy);
    if (!escape.dir) return;
    enemy->cpu.lstickX = escape.dir > 0 ? 127 : -128;
    if (now == escape.at) enemy->cpu.held = PAD_BUTTON_X;
}

// The D-pad and the HUD ---------------------------------------------------------

#define DPAD_BUTTONS (HSD_BUTTON_DPAD_LEFT | HSD_BUTTON_DPAD_RIGHT | HSD_BUTTON_DPAD_DOWN | HSD_BUTTON_DPAD_UP)
/* The savestate rewinds the fighter's buttons to none held, so the D-pad press
 * that restarted would look new again next frame. */
static void KeepDPadHeld(FighterData *ft) {
    int dpad = PadGetEngine(ft->pad_index)->held & DPAD_BUTTONS;
    ft->input.held |= dpad;
    ft->input.x664 |= dpad;
}

static GXColor White = {0xff, 0xff, 0xff, 0xff};
static GXColor Cyan = {0x00, 0xff, 0xff, 0xff};
static GXColor Red = {0xff, 0x28, 0x28, 0xff};
static GXColor Outline = {0x00, 0x00, 0x00, 0xff};

#endif
