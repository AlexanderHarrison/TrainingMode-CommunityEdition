#ifndef TM_AMBIGUOUS_DI_H
#define TM_AMBIGUOUS_DI_H
/* Ambiguous DI, a Trajectory DI choice in Grabs-ercise's CPU DI and the
 * Training Lab's Trajectory DI: the CPU DIs a throw or a hit just enough to
 * land nearly on top of you, AMBIGUOUS_PAST past you on the other side of you
 * from where it would land with no DI, so which side it comes down on is hard
 * to read. When no DI can get it that far, it DIs as far toward there as it
 * can. The stick's deadzone can keep DI from turning a launch only a little
 * (a nearly straight up one), and then it lands past there by as little as
 * DI can.
 *
 * The game turns a launch by 18 degrees (PlCo 0x1A8) times the square of the
 * stick's part across it, toward that side (ftCo_8008E5A4), so the CPU holds
 * the stick all the way out, leaning off the launch toward where it wants to
 * go: a little lean turns it a little, straight across turns it the most, as
 * Inwards and Outwards do. A lean whose axis would sit in the deadzone (PlCo
 * 0x0 and 0x4: the input proc zeroes it) leaves that axis at 0, so the stick
 * is one a controller could hold.
 *
 * It finds the least lean that lands far enough by following each lean's
 * flight the way the game flies a launch: each frame gravity pulls the CPU
 * down to its fall speed (DamageFly's ft_80084DB0) and the knockback slows by
 * PlCo 0x204 along its own heading (fighter.c's physics), until it comes down
 * to the floor under you. A hit's hitlag end ASDIs first (ftCo_Damage_OnExitHitlag):
 * by PlCo 0x4BC times the C-stick if it's PlCo 0x4B0 (0.7) out, else times
 * the stick if that is. A throw lets go with no ASDI.
 *
 * A throw is aimed before it lets go, so its launch is worked out as the
 * release will (AmbiguousDI_ThrowSpeed). Each event points it the way it aims
 * its Inwards and Outwards (the throw hitbox's angle and the thrower's
 * facing), and works the stick out again every frame up to the release, and
 * every hitlag frame up to a hit's end, so the stick the game reads is from
 * where the CPU is then. */
#include "stage_points.h"

#define AMBIGUOUS_PAST 2.f    // How far past you it lands: overlapping you, just past your middle.
#define AMBIGUOUS_STICK 126.f // The stick's length: all the way out, and never past 127 once rounded.
#define AMBIGUOUS_LEANS 16    // Leans tried, from along the launch to straight across it,
#define AMBIGUOUS_HONE 10     // then halved this many times between the last short one and the first far enough.
#define AMBIGUOUS_FLIGHT 600  // The longest flight followed, in frames.

typedef struct AmbiguousLaunch {
    Vec2 pos;             // Where the CPU is as the launch starts, before any ASDI.
    Vec2 kb;              // Its knockback velocity, before DI.
    Vec2 cstick;          // A hit's C-stick (processed), which ASDIs instead of the stick if it's out far enough.
    int hit;              // A hit's hitlag end ASDIs; a throw doesn't.
    int grounded;         // On the ground, where ASDI only moves it across.
    float gravity, fall;  // The CPU's gravity and fall speed.
    float floor;          // The height it lands at.
    float you;            // Your X.
} AmbiguousLaunch;

/* A stick axis as the input proc reads it: past the deadzone, or nothing. */
static float AmbiguousDI_Axis(s8 value, float deadzone) {
    float axis = value / 127.f;
    return (axis < 0 ? -axis : axis) <= deadzone ? 0 : axis;
}

/* The launch DI'd with this stick (ftCo_8008E5A4): turned toward the stick's
 * side of it by PlCo 0x1A8 degrees times the square of the stick's part across it. */
static Vec2 AmbiguousDI_Turn(Vec2 kb, float x, float y) {
    float length = kb.X * kb.X + kb.Y * kb.Y;
    if ((!x && !y) || length < .00001f) return kb;
    float across = kb.Y * x - kb.X * y;
    across = across * across / length;
    if (kb.X * y - kb.Y * x < 0) across = -across;
    float turn = (*stc_ftcommon)->tdi_maxAngle * M_1DEGREE * across, c = cos(turn), s = sin(turn);
    return (Vec2){kb.X * c - kb.Y * s, kb.X * s + kb.Y * c};
}

/* Where a launch from `pos` comes down to the floor: the X it crosses it at
 * on the way down (from under the floor, it has to come up past it first).
 * Once the knockback has run out it only falls, straight down, so that X is
 * where it is then, as it is after AMBIGUOUS_FLIGHT frames. */
static float AmbiguousDI_Land(const AmbiguousLaunch *a, Vec2 pos, Vec2 kb) {
    float decay = (*stc_ftcommon)->kb_frameDecay, speed = sqrtf(kb.X * kb.X + kb.Y * kb.Y);
    float ux = speed > 0 ? kb.X / speed : 0, uy = speed > 0 ? kb.Y / speed : 0, fall = 0;
    int above = pos.Y >= a->floor;
    for (int i = 0; i < AMBIGUOUS_FLIGHT && speed > 0; ++i) {
        fall -= a->gravity;
        if (fall < -a->fall) fall = -a->fall;
        speed = speed < decay ? 0 : speed - decay;
        float vx = ux * speed, y = pos.Y + uy * speed + fall;
        if (above && y < a->floor) return pos.X + vx * (pos.Y - a->floor) / (pos.Y - y);
        pos.X += vx;
        pos.Y = y;
        if (y >= a->floor) above = 1;
    }
    return pos.X;
}

/* Where the launch lands with this stick: ASDI'd as a hit's hitlag ends, then DI'd. */
static float AmbiguousDI_LandWith(const AmbiguousLaunch *a, const s8 stick[2]) {
    ftCommonData *common = *stc_ftcommon;
    float x = AmbiguousDI_Axis(stick[0], common->x0), y = AmbiguousDI_Axis(stick[1], common->x4);
    Vec2 pos = a->pos;
    if (a->hit) {
        float out = common->asdi_mag * common->asdi_mag;
        Vec2 asdi = {0, 0};
        if (a->cstick.X * a->cstick.X + a->cstick.Y * a->cstick.Y >= out) asdi = a->cstick;
        else if (x * x + y * y >= out) asdi = (Vec2){x, y};
        pos.X += asdi.X * common->asdi_units;
        if (!a->grounded) pos.Y += asdi.Y * common->asdi_units;
    }
    return AmbiguousDI_Land(a, pos, AmbiguousDI_Turn(a->kb, x, y));
}

/* The stick leaning `lean` (0 along the launch `u`, 1 straight across it,
 * toward `across`), with any axis the deadzone would zero left at 0. */
static void AmbiguousDI_Lean(Vec2 u, Vec2 across, float lean, s8 stick[2]) {
    float along = sqrtf(1 - lean * lean) * AMBIGUOUS_STICK, out = lean * AMBIGUOUS_STICK;
    float axis[2] = {u.X * along + across.X * out, u.Y * along + across.Y * out};
    float deadzone[2] = {(*stc_ftcommon)->x0, (*stc_ftcommon)->x4};
    for (int i = 0; i < 2; ++i) {
        stick[i] = (s8)(axis[i] + (axis[i] < 0 ? -.5f : .5f));
        if (!AmbiguousDI_Axis(stick[i], deadzone[i])) stick[i] = 0;
    }
}

/* The ambiguous DI stick for this launch. `side` is where no DI lands (from
 * you, -1 or 1), and the target is AMBIGUOUS_PAST past you the other way: the
 * least lean toward there that lands at least that far, honed between the
 * last lean short of it and the first past it, or else the lean that lands
 * farthest toward it. The launch leans toward the perpendicular on the
 * target's side (a launch straight across leans up). */
static void AmbiguousDI_Stick(const AmbiguousLaunch *a, s8 stick[2]) {
    stick[0] = stick[1] = 0;
    float speed = sqrtf(a->kb.X * a->kb.X + a->kb.Y * a->kb.Y);
    if (speed < .001f) return;
    int side = AmbiguousDI_LandWith(a, stick) >= a->you ? 1 : -1;
    float target = a->you - side * AMBIGUOUS_PAST;
    Vec2 u = {a->kb.X / speed, a->kb.Y / speed}, across = {-u.Y, u.X};
    if (across.X * side > 0 || (!across.X && across.Y < 0)) across = (Vec2){u.Y, -u.X};
    float short_of = -1, best = 0, best_miss = 0;
    for (int i = 0; i <= AMBIGUOUS_LEANS; ++i) {
        float lean = (float)i / AMBIGUOUS_LEANS;
        s8 lean_stick[2];
        AmbiguousDI_Lean(u, across, lean, lean_stick);
        float miss = side * (AmbiguousDI_LandWith(a, lean_stick) - target); // How far short of the target.
        if (miss <= 0) {
            if (short_of >= 0) {
                float enough = lean;
                for (int j = 0; j < AMBIGUOUS_HONE; ++j) {
                    float mid = (short_of + enough) / 2;
                    AmbiguousDI_Lean(u, across, mid, lean_stick);
                    if (side * (AmbiguousDI_LandWith(a, lean_stick) - target) <= 0) enough = mid;
                    else short_of = mid;
                }
                lean = enough;
            }
            AmbiguousDI_Lean(u, across, lean, stick);
            return;
        }
        short_of = lean;
        if (i == 0 || miss < best_miss) {
            best = lean;
            best_miss = miss;
        }
    }
    AmbiguousDI_Lean(u, across, best, stick);
}

/* The height a launch lands at: yours on the ground, else the highest floor
 * under you, or your own height over none. */
static float AmbiguousDI_Floor(FighterData *you) {
    float x = you->phys.pos.X, top = you->phys.pos.Y, floor = top, y;
    if (you->phys.air_state == 0) return top;
    int found = 0;
    for (int i = 0; i < LineCount(); ++i) {
        if (!LineY(i, x, &y) || y > top) continue;
        if (!found || y > floor) floor = y;
        found = 1;
    }
    return floor;
}

/* How fast a throw will launch the CPU as it lets go (ftCo_800DDDE4): its
 * thrower's throw hitbox's knockback (ftColl_80079AB0) at the CPU's percent
 * with the throw's damage pending (ftColl_80076640 adds it there first), at
 * the throw's set weight (PlCo 0x10C), times PlCo 0x100. */
static float AmbiguousDI_ThrowSpeed(FighterData *cpu) {
    GOBJ *attacker = cpu->grab.attacker;
    if (!attacker) return 0;
    FighterData *thrower = attacker->userdata;
    ftHit *hit = &thrower->throw_hitbox[0];
    ftCommonData *common = *stc_ftcommon;
    float pending = cpu->dmg.percent_temp;
    cpu->dmg.percent_temp += hit->dmg_f;
    float kb = Fighter_KnockbackCalculate(Match_GetDamageRatio(), Fighter_GetAttackRatio(thrower->ply),
        Fighter_GetDefenseRatio(cpu->ply), common->x10c, cpu, hit, hit->dmg);
    cpu->dmg.percent_temp = pending;
    return kb > 0 ? kb * common->force_applied_to_kb_mag_multiplier : 0;
}

/* The CPU's ambiguous DI stick against you: for a hit, from its knockback
 * (set as the hit landed) with `cstick` its C-stick ASDI; for a throw, from
 * `throw_dir`, the way the throw will send it, at the throw's speed. */
static void AmbiguousDI(FighterData *cpu, FighterData *you, const Vec2 *throw_dir, const s8 cstick[2], s8 stick[2]) {
    AmbiguousLaunch a = {
        .pos = {cpu->phys.pos.X, cpu->phys.pos.Y},
        .kb = {cpu->phys.kb_vel.X, cpu->phys.kb_vel.Y},
        .hit = !throw_dir,
        .grounded = cpu->phys.air_state == 0,
        .gravity = cpu->attr.gravity,
        .fall = cpu->attr.terminal_velocity,
        .floor = AmbiguousDI_Floor(you),
        .you = you->phys.pos.X,
    };
    if (throw_dir) {
        float speed = AmbiguousDI_ThrowSpeed(cpu);
        a.kb = (Vec2){throw_dir->X * speed, throw_dir->Y * speed};
        a.grounded = 0;
    } else if (cstick) {
        a.cstick = (Vec2){cstick[0] / 127.f, cstick[1] / 127.f};
    }
    AmbiguousDI_Stick(&a, stick);
}

#endif
