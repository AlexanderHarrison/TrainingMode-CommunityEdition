#include "events.h"
#include "fighter_swap.h"
#include "jump_lines.h"
#include "stage_points.h"
#include "stage_swap.h"

/* Target Practice (Minigames): Fox and Falco shoot targets with their blaster,
 * on the six legal stages. A target is a small bullseye somewhere over the
 * main stage, centered on its spot, with four ticks pointing to it unless
 * Target Pointers is off. Shoot it and the next one appears. Target Size
 * (Single) makes single targets Tiny (the default), Small or Actual Size, Break
 * the Targets' size, and Target Size (Combo) the same for pairs and combos
 * (Small by default). A timed minute counts targets, with the best saved; Free
 * Practice has no clock, and its SH Double Lasers makes about half the spawns a
 * pair that one short hop double laser can hit, off the main floor, a side
 * platform or the top one.
 * FH Multi Lasers does the same with two or three targets for one full hop.
 *
 * Heights. Lasers fly flat, so a target's height is the height of the laser
 * that hits it. The lowest spot is the lowest laser that can be shot from the
 * floor under it; the highest is a laser shot at the peak of a full hop and a
 * double jump from the highest floor on the stage. Laser heights are from the
 * fighters' own skeletons (scripts/laser_heights.py):
 *
 * - ftFx_SpecialN_FtGetHoldJoint puts a shot at common part 49's matrix
 *   times (0, 1.2325, 4.2636), with z zeroed. Part 49 is RHaveN, the right
 *   hand's item-hold joint the blaster sits on, so that's its muzzle (the
 *   decomp's part enum calls it RThumbNb; MexTK's RThumbNb is 51, a finger).
 *   It fires on the frame the Loop script sets cmd_vars[2]: Fox's frame 5,
 *   Falco's 8 in the air and 16 standing. That's in the animation proc, before
 *   the frame's physics, so it's from where the fighter ended the frame before.
 * - Airborne, the fighter lands once TopN plus the ECB bottom reaches the
 *   floor (mpColl_LoadECB_JObj, with Fighter_procMap putting the skeleton at
 *   the new position first). In the laser loop the legs are tucked, so the ECB
 *   bottom is 4.43 (Fox) or 5.22 (Falco) above TopN, and TopN can be that far
 *   under the floor and still shoot. So the lowest laser is 9.55 - 4.43 = 5.11
 *   up for Fox and 9.32 - 5.22 = 4.10 for Falco. (A shot that started under
 *   the floor would be destroyed at once, since itFoxlaser's first collision
 *   check runs from the fighter's ECB center to the shot; neither can.)
 * - Standing lasers come out 7.64 (Fox) and 8.09 (Falco) up, 2.53 and 3.99
 *   above the lowest laser, and a laser's hitbox is 1.17 across each way
 *   (0x12C / 256), so a target smaller than 1.35 (Tiny) needs a low laser at
 *   the bottom of its range.
 *
 * Jumps. A jump off the ground skips gravity on its first frame
 * (ftCo_Jump_Phys: mv.co.jump.x4 starts false), so it rises its whole speed
 * that frame, and Fox's full hop peaks at 31.28, not 27.6. B on that first
 * frame takes the skip away: the anim proc starts the jump and the input proc
 * runs before the physics, so the aerial laser's physics (ft_80084DB0, gravity
 * first) runs instead. A double jump never skips it (ftCo_JumpAerial_Phys).
 *
 * Hits. A laser's hitboxes sweep from last frame's spot to this one's
 * (it_80272674: state 1 is a new hitbox, 2 and on hold both ends), so a laser
 * moving 5 to 7 units a frame can't skip a target. One whose swept capsule
 * touches a target breaks it, the one nearest where the sweep started if it
 * touches two, and the laser ends there the way it does on a wall: no more
 * hitboxes, one frame left to live.
 *
 * SHDL pairs. The aerial laser fires 9 frames after the B press (Start's 5
 * frames and the Loop's fire frame), then every Loop (Fox 10 frames, Falco 16)
 * while B is pressed again in time. ShortHopPresses walks a short hop with no
 * fastfall (fastfalling only lands sooner) and finds the press frames whose
 * second shot comes before the landing. For Fox that's B on airborne frames 1
 * to 3: shots at 18.1 and 5.7 above the floor, 20.2 and 7.8, or 20.0 and 5.3
 * (B on frame 1 keeps the hop lower, see Jumps). Falco's slower laser never
 * fits, so the row reads (N/A) for him. A pair's floor is the main floor, a
 * side platform or the top platform, each kind as likely as the others where
 * the stage has one that holds still: Fountain's side platforms move, Stadium
 * has no top platform and FD no platforms.
 *
 * FH combos. FullHopCombos walks a full hop the same way and times one B
 * press per combo: Hi-Hi-Low (three shots, the first two either side of the
 * apex at about the same height, then a fastfall that puts the third as low
 * as it gets before landing), High-MedHigh and High-Medium (the first shot on
 * the full hop's Hop Peak Line, the second halfway down to the short hop's
 * line or on it, with a fastfall if it takes one), and High-Low: the first
 * shot from the peak, B again, and a fastfall that puts the second shot as low
 * as it gets before landing (ft_80084DB0, every aerial laser state's physics,
 * checks for one, so the fastfalls take mid-laser). A combo stacks over a
 * floor the way a pair does, but any two of a group's targets so close in
 * height that one's pointer would reach the other sit side by side (Hi-Hi-Low's
 * high two at every size). All Combos makes about half the spawns a combo at
 * random; one combo picked makes every spawn that combo, but for SH pairs if
 * they're on too.
 *
 * Hop Peak Lines. Each floor gets two lines, a short hop's and a full hop's,
 * at the highest laser that jump can shoot (PeakPress): the one from its peak,
 * since a shot comes from where the fighter was the frame before. Falco's
 * short hop peaks on airborne frame 12, which only B on frame 1 could shoot
 * from, and that B takes away the skipped gravity, so his line is B on frame
 * 2's, 0.14 under the peak. Each hop has a base color
 * (Sky Blue and Gray unless picked otherwise), darker over the main floor and
 * lighter over the top platform. The main floor's and the top platform's go
 * from blast zone to blast zone; a side platform's stop at the middle (x = 0),
 * so the two sides' read apart (Dream Land's right platform is 0.1 higher).
 * They're found from the live lines every frame, so Fountain's follow its side
 * platforms, and go while one is sunk into the stage.
 *
 * Lowest Laser Lines. Each floor gets one line at the lowest laser that can be
 * shot from it (LowestLaser), the bottom of a target's range, laid out and
 * shaded the way Hop Peak Lines are, in the row's color. Off by default. Fox's
 * is 5.11 up, Falco's 4.10.
 *
 * Double Jump Height. A double jump sets the vertical speed to the full hop's
 * times air_jump_v_multiplier whatever it was (ftCo_JumpAerial_Enter_Basic),
 * then falls the way a jump does, so from anywhere it rises the same Rise. So
 * while the fighter is in the air with its double jump, a red line from blast
 * zone to blast zone marks where a laser shot at the double jump's peak flies:
 * Rise and the aerial laser height over TopN, as Hop Peak Lines mark a hop's.
 * It can't come while helpless, air dodging, on the ledge, dead, or during
 * side-B and up-B, which end helpless or on the ground. When the double jump
 * comes (JumpAerialF or B), the line stays at the height it showed the frame
 * before, the jump's own peak laser, until the fighter lands, grabs the ledge
 * or dies. Up-B spends the jump too (ftFx_SpecialHi), and the line just goes.
 *
 * The lines' heights, the double jump's tracking and the drawing are in
 * jump_lines.h, which Grabs-ercise shares for any character, and Grabs-ercise's
 * Jump Lines rows are these rows, saved once for both. */

#define TIMED_FRAMES 3600     // The timed run's minute.
/* Target Size (Single) and Target Size (Combo): a target's radius. Tiny is
 * under 2.53 - 1.17 (see above). Small is three times as wide, so a laser a
 * frame early or late still breaks it, even falling a fastfall's 3.5 a frame
 * (its reach is 5.07). Actual Size is Break the Targets': the hurtbox of item
 * 209 (itMato) in every target test stage's DAT, 6.6 at scale 1. */
static const float TargetRadii[TM_TARGETS_SIZE_COUNT] = {1.3f, 3.9f, 6.6f};
#define SPAWN_INSET 8.f       // From the main floor's ends, and a platform's.
#define SPAWN_FROM_YOU 30.f
#define SPAWN_FROM_LAST 25.f
#define SPAWN_TRIES 40
#define MAX_TARGETS MAX_SHOTS
#define POP_FRAMES 12         // A broken target's ring.
#define CIRCLE_STEPS 20
#define CAMERA_MARGIN 10.f    // Around a Tiny target's center; it grows with the target.
#define EDGE .25f             // The bullseye's black rim, past its radius.
#define TICK_OUT 3.5f         // A pointer's far end, past the radius.
/* A group's two targets closer in height than SideBySide would have one's
 * pointer reaching into the other's bullseye, so they sit side by side, each
 * Spread left and right of the group's x, SIDE_GAP between their pointers:
 * 6 for Tiny targets. */
#define SIDE_GAP 2.4f
static float SideBySide(float radius) { return 2 * radius + TICK_OUT + EDGE; }
static float Spread(float radius) { return radius + TICK_OUT + SIDE_GAP / 2; }
/* The Blasters table, LowestLaser, the line colors and the floor lines are in
 * laser_lines.h, which Low Laser Puff Practice shares; the hop and double
 * jump lines in jump_lines.h, which Grabs-ercise shares. */

enum options_main {
    OPT_RETRY, OPT_STAGE, OPT_CHARACTER, OPT_FREEPRACTICE, OPT_SIZE, OPT_COMBO_SIZE, OPT_SHDL, OPT_FULL_HOP,
    OPT_LINES, OPT_SH_COLOR, OPT_FH_COLOR, OPT_LOW_LINE, OPT_DOUBLE_JUMP, OPT_POINTERS, OPT_COUNTER, OPT_DEFAULTS,
    OPT_EXIT, OPT_COUNT
};

static void Retry(GOBJ *menu);
static void Exit(GOBJ *menu);
static void ChangeFreePractice(GOBJ *menu, int value);
static void ChangeSize(GOBJ *menu, int value);
static void ChangeDoubleLasers(GOBJ *menu, int value);
static void ChangeFullHop(GOBJ *menu, int value);
static void ChangeComboSize(GOBJ *menu, int value);
static void ChangePeakLines(GOBJ *menu, int value);
static void ChangeShortHopColor(GOBJ *menu, int value);
static void ChangeFullHopColor(GOBJ *menu, int value);
static void ChangeLowLine(GOBJ *menu, int value);
static void ChangeDoubleJump(GOBJ *menu, int value);
static void ChangePointers(GOBJ *menu, int value);
static void ChangeCounterPosition(GOBJ *menu, int value);
static void ResetSettings(GOBJ *menu);

static const char *CounterPositionText[TM_EGGS_COUNTER_COUNT] = {
    "Top Left", "Top Right", "Bottom Left", "Bottom Right", "Under Timer"
};
static const char *SizeText[TM_TARGETS_SIZE_COUNT] = {"Tiny", "Small", "Actual Size"};
static char DoubleLasersName[] = "SH Double Lasers";
static char DoubleLasersUnavailable[] = "SH Double Lasers (N/A)";
/* FH Multi Lasers' values as the menu lists them, the combos from the highest
 * second laser to the lowest. They're saved in TMTargetsFullHop's order. */
enum full_hop_row { FH_OFF, FH_ALL, FH_HI_HI_LOW, FH_HIGH_MEDHIGH, FH_HIGH_MEDIUM, FH_HIGH_LOW, FH_COUNT };
static const char *FullHopText[FH_COUNT] = {
    "Off", "All Combos", "Hi-Hi-Low", "High-MedHigh", "High-Medium", "High-Low"
};
static const u8 FullHopSaved[FH_COUNT] = {
    TM_TARGETS_FH_OFF, TM_TARGETS_FH_ALL, TM_TARGETS_FH_HI_HI_LOW, TM_TARGETS_FH_HIGH_MEDHIGH,
    TM_TARGETS_FH_HIGH_MEDIUM, TM_TARGETS_FH_HIGH_LOW
};
static int FullHopToSaved(int row) { return row >= FH_OFF && row < FH_COUNT ? FullHopSaved[row] : TM_TARGETS_FH_OFF; }
/* High-Lowest's old value reads as High-Low; anything else not a row, as Off. */
static int FullHopFromSaved(int saved) {
    if (saved == TM_TARGETS_FH_OLD_HIGH_LOWEST) return FH_HIGH_LOW;
    for (int row = FH_OFF; row < FH_COUNT; ++row)
        if (FullHopSaved[row] == saved) return row;
    return FH_OFF;
}
static char FullHopName[] = "FH Multi Lasers";
/* The line colors' names are LineColorText, in jump_lines.h: Lowest Laser
 * Lines lists them all, from Off; the hop color rows from White
 * (LineColorText + 1). */
static char FullHopUnavailable[] = "FH Multi Lasers (N/A)";

/* Fox or Falco, the only characters the event's CSS offers. There's no CPU,
 * so the submenu lists only the player's row. */
static const u8 Character_Kinds[] = {CKIND_FOX, CKIND_FALCO};
static EventMenu Menu_Character = {
    .name = "Change Character",
    .option_num = 1,
    .options = FighterSwap_Options,
    .row_hooks = &FighterSwap_RowHooks,
};

static EventOption Options_Main[OPT_COUNT] = {
    {
        .kind = OPTKIND_FUNC,
        .name = "Retry",
        .desc = {"Retry this event. Pressing Z while paused also does this."},
        .OnSelect = Retry,
    },
    {
        .kind = OPTKIND_MENU,
        .name = "Change Stage",
        .desc = {"Restart on another tournament-legal stage.",
                 "A timed run starts over; Free Practice stays on",
                 "with its saved settings."},
        .menu = &StageSwap_Menu,
    },
    {
        .kind = OPTKIND_MENU,
        .name = "Change Character",
        .desc = {"Play as Fox or Falco in any costume, then restart.",
                 "A timed run starts over; Free Practice stays on",
                 "with its saved settings."},
        .menu = &Menu_Character,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = "Free Practice",
        .desc = {"Practice with no time limit. Off is the timed",
                 "minute, with your best saved.",
                 "Changing this restarts the event. Saved."},
        .OnChange = ChangeFreePractice,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_TARGETS_SIZE_COUNT,
        .name = "Target Size (Single)",
        .desc = {"How big single targets are. Tiny takes a laser",
                 "right on it, Small is three times as wide, and",
                 "Actual Size is Break the Targets' size. Saved."},
        .values = SizeText,
        .OnChange = ChangeSize,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_TARGETS_SIZE_COUNT,
        .name = "Target Size (Combo)",
        .desc = {"How big SH Double Lasers' and FH Multi Lasers'",
                 "targets are: Small by default, three times Tiny's",
                 "width, so a laser a frame off still hits. Free",
                 "Practice only. Saved."},
        .values = SizeText,
        .disable = 1,
        .OnChange = ChangeComboSize,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = DoubleLasersName,
        .desc = {"About half the targets come in pairs for one short",
                 "hop double laser off the floor, a side platform or",
                 "the top platform. Fox only: Falco's laser is too",
                 "slow. Free Practice only. Saved."},
        .disable = 1,
        .OnChange = ChangeDoubleLasers,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = FH_COUNT,
        .name = FullHopName,
        .desc = {"Targets stacked for one full hop multi laser.",
                 "All but High-MedHigh fastfall. All Combos:",
                 "about half the targets, any combo. A combo: every",
                 "target, to drill it. Free Practice only. Saved."},
        .values = FullHopText,
        .disable = 1,
        .OnChange = ChangeFullHop,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = "Hop Peak Lines",
        .desc = {"Lines where a laser shot at the peak of a short",
                 "hop or a full hop flies, off the floor, the top",
                 "platform and each side platform (on that side of",
                 "the middle). Saved, shared with Grabs-ercise."},
        .OnChange = ChangePeakLines,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_TARGETS_COLOR_COUNT,
        .name = "Short Hop Line Color",
        .desc = {"The short hop's Hop Peak Lines: this color over",
                 "the side platforms, darker over the main floor",
                 "and lighter over the top platform. Saved, and",
                 "shared with Grabs-ercise's Jump Lines."},
        .values = LineColorText + 1,
        .OnChange = ChangeShortHopColor,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_TARGETS_COLOR_COUNT,
        .name = "Full Hop Line Color",
        .desc = {"The full hop's Hop Peak Lines: this color over",
                 "the side platforms, darker over the main floor",
                 "and lighter over the top platform. Saved, and",
                 "shared with Grabs-ercise's Jump Lines."},
        .values = LineColorText + 1,
        .OnChange = ChangeFullHopColor,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_TARGETS_LOW_LINE_COUNT,
        .name = "Lowest Laser Lines",
        .desc = {"Lines where the lowest laser you can shoot flies,",
                 "off the floor and each platform, in this color:",
                 "darker over the main floor and lighter over the",
                 "top platform. Saved."},
        .values = LineColorText,
        .OnChange = ChangeLowLine,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = "Double Jump Height",
        .desc = {"A red line where a laser shot at the peak of your",
                 "double jump would fly. It follows you, and holds",
                 "once you jump, until you land. Saved, and shared",
                 "with Grabs-ercise's Jump Lines."},
        .OnChange = ChangeDoubleJump,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = "Target Pointers",
        .desc = {"The four short lines around each target that",
                 "point to it, so it's easy to spot zoomed out.",
                 "Off shows just the bullseye. Saved."},
        .OnChange = ChangePointers,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = countof(CounterPositionText),
        .name = "Counter Position",
        .desc = {"Move the target count and the text under it to a",
                 "corner of the screen or under the timer.",
                 "Shared with Eggs-ercise and Grabs-ercise."},
        .values = CounterPositionText,
        .OnChange = ChangeCounterPosition,
    },
    {
        .kind = OPTKIND_FUNC,
        .name = "Reset Event Settings",
        .desc = {"Restore this event's defaults and restart in",
                 "timed mode. Your best and the counter position",
                 "stay. The lines reset in Grabs-ercise too."},
        .OnSelect = ResetSettings,
    },
    {
        .kind = OPTKIND_FUNC,
        .name = "Exit",
        .desc = {"Return to the Event Select Screen."},
        .OnSelect = Exit,
    },
};
static EventMenu Menu_Main = {
    .on_exit = Exit,
    .name = "Target Practice",
    .option_num = countof(Options_Main),
    .options = Options_Main,
};
EventMenu *Event_Menu = &Menu_Main;

// Session state, set up again by Event_Init.
static struct target { Vec2 pos; bool live; } targets[MAX_TARGETS];
static struct pop { Vec2 pos; float radius; int age; } pops[MAX_TARGETS]; // age 0: none.
static int group;            // The spawn's targets: 1 for a single, else a pair's or combo's.
static float group_x;        // A pair's or combo's x, over its floor.
static Vec2 last_spot;
static bool placed;          // Targets have appeared this match.
static bool checked;         // The fighter's been looked at (CheckFighter).
static int pair_presses;     // Press frames that fit a short hop double laser.
static float low_laser;      // The lowest laser above the floor (LowestLaser).
/* Hop Peak Lines' heights (a short hop's and a full hop's peak laser) and
 * Double Jump Height's line (jump_lines.h). */
static JumpLines jump_lines;
static int score, best;
static bool reset_clock;
static bool restarting;      // Leaving a stage that isn't legal.
static CmSubject *cam;
static Text *hud_score_text, *hud_best_text;
static GXColor text_gold = {255, 211, 0, 255};
static GXColor text_white = {255, 255, 255, 255};

// Heights ---------------------------------------------------------------------

/* A full hop's apex, with no B on its first frame (see Jumps: the first frame
 * rises the whole speed), then a double jump from there (FullHopApex and
 * DoubleJumpRise are in jump_lines.h, whose Hop Peak Lines mark this plus the
 * aerial laser over the highest floor). */
static float FullHopDoubleJump(FighterData *ft) {
    return FullHopApex(ft) + DoubleJumpRise(ft);
}

/* Jump, Shots, JumpShots, Walks and PeakPress walk a hop (laser_jumps.h,
 * which Powershield Training shares). */
// A short hop double laser's two shots. 0 if it lands before the second.
static int ShortHopShots(FighterData *ft, const Blaster *blaster, int press, float *high, float *low) {
    float shots[2];
    if (!JumpShots(ft, blaster, ft->attr.hop_v_initial_velocity, press, 2, shots)) return 0;
    *high = shots[0];
    *low = shots[1];
    return 1;
}
/* How many press frames from the first fit both shots. B on frame 2 shoots a
 * frame later than B on frame 1 but from a hop its speed higher (see Jumps),
 * so it fits if 1 does, and from there a later press is a later, lower second
 * shot. So they're 1 to the count. */
static int ShortHopPresses(FighterData *ft, const Blaster *blaster) {
    float high, low;
    int count = 0;
    while (ShortHopShots(ft, blaster, count + 1, &high, &low)) ++count;
    return count;
}

/* FH Multi Lasers' combos (FullHopCombos in laser_jumps.h, which Powershield
 * Training shares for Falco's Laser Pattern), in the rows' order from
 * FH_HI_HI_LOW. Hi-Hi-Low's two high targets go side by side (Across): a
 * laser at either height reaches both, so it breaks the nearer one. A combo
 * that doesn't fit the fighter has no shots. */
static LaserCombo full_hops[FH_COUNT];
typedef char targets_combo_rows[(FH_HIGH_MEDHIGH - FH_HI_HI_LOW == COMBO_HIGH_MEDHIGH &&
    FH_HIGH_MEDIUM - FH_HI_HI_LOW == COMBO_HIGH_MEDIUM && FH_HIGH_LOW - FH_HI_HI_LOW == COMBO_HIGH_LOW &&
    FH_COUNT - FH_HI_HI_LOW == COMBO_COUNT) ? 1 : -1];
static void TargetCombos(FighterData *ft, const Blaster *blaster) {
    FullHopCombos(ft, blaster, &full_hops[FH_HI_HI_LOW]);
}
static bool FullHopFits(void) {
    for (int c = FH_HI_HI_LOW; c < FH_COUNT; ++c)
        if (full_hops[c].shots) return true;
    return false;
}

// Settings --------------------------------------------------------------------

static bool FreePractice(void) { return stc_match->match.timer == MATCH_TIMER_COUNTUP; }
static bool PairsOn(void) { return FreePractice() && Options_Main[OPT_SHDL].val && pair_presses > 0; }
/* A target's radius at a size row's value, and the targets out's: Target
 * Size (Single)'s for a single, Target Size (Combo)'s for a pair or combo. */
static float RadiusOf(int size) { return TargetRadii[size > 0 && size < TM_TARGETS_SIZE_COUNT ? size : 0]; }
static float Radius(void) { return RadiusOf(Options_Main[group > 1 ? OPT_COMBO_SIZE : OPT_SIZE].val); }
/* The combo a full hop spawn uses: the row's, or for All Combos any that fits
 * the fighter. -1 if there's none. Only All Combos draws a number. */
static int FullHopCombo(bool pick) {
    int value = Options_Main[OPT_FULL_HOP].val, fits[FH_COUNT], count = 0;
    if (!FreePractice() || value <= FH_OFF || value >= FH_COUNT) return -1;
    if (value != FH_ALL) return full_hops[value].shots ? value : -1;
    for (int c = FH_HI_HI_LOW; c < FH_COUNT; ++c)
        if (full_hops[c].shots) fits[count++] = c;
    return !count ? -1 : pick ? fits[HSD_Randi(count)] : fits[0];
}

/* Free Practice only, and only for a fighter whose short hop fits two lasers
 * (or full hop, a combo), which isn't known until its first frame. */
static void GateLaserRows(void) {
    Options_Main[OPT_SHDL].disable = !FreePractice() || !pair_presses;
    Options_Main[OPT_SHDL].name = checked && !pair_presses ? DoubleLasersUnavailable : DoubleLasersName;
    Options_Main[OPT_FULL_HOP].disable = !FreePractice() || !FullHopFits();
    Options_Main[OPT_FULL_HOP].name = checked && !FullHopFits() ? FullHopUnavailable : FullHopName;
    Options_Main[OPT_COMBO_SIZE].disable = !FreePractice();
}
static void LoadSettings(void) {
    Options_Main[OPT_FREEPRACTICE].val = Options_Main[OPT_FREEPRACTICE].val_prev =
        TM_GetSetting(TM_SETTING_TARGETS, TM_TARGETS_FREE_PRACTICE);
    Options_Main[OPT_SHDL].val = Options_Main[OPT_SHDL].val_prev =
        TM_GetSetting(TM_SETTING_TARGETS, TM_TARGETS_SHDL);
    Options_Main[OPT_FULL_HOP].val = Options_Main[OPT_FULL_HOP].val_prev =
        FullHopFromSaved(TM_GetSetting(TM_SETTING_TARGETS, TM_TARGETS_FULL_HOP));
    Options_Main[OPT_LINES].val = Options_Main[OPT_LINES].val_prev =
        TM_GetSetting(TM_SETTING_TARGETS, TM_TARGETS_LINES);
    Options_Main[OPT_DOUBLE_JUMP].val = Options_Main[OPT_DOUBLE_JUMP].val_prev =
        TM_GetSetting(TM_SETTING_TARGETS, TM_TARGETS_DOUBLE_JUMP);
    Options_Main[OPT_SH_COLOR].val = Options_Main[OPT_SH_COLOR].val_prev =
        TM_GetSetting(TM_SETTING_TARGETS, TM_TARGETS_SH_COLOR);
    Options_Main[OPT_FH_COLOR].val = Options_Main[OPT_FH_COLOR].val_prev =
        TM_GetSetting(TM_SETTING_TARGETS, TM_TARGETS_FH_COLOR);
    Options_Main[OPT_LOW_LINE].val = Options_Main[OPT_LOW_LINE].val_prev =
        TM_GetSetting(TM_SETTING_TARGETS, TM_TARGETS_LOW_LINE);
    Options_Main[OPT_POINTERS].val = Options_Main[OPT_POINTERS].val_prev =
        TM_GetSetting(TM_SETTING_TARGETS, TM_TARGETS_POINTERS);
    Options_Main[OPT_SIZE].val = Options_Main[OPT_SIZE].val_prev = TM_GetSetting(TM_SETTING_TARGETS, TM_TARGETS_SIZE);
    Options_Main[OPT_COMBO_SIZE].val = Options_Main[OPT_COMBO_SIZE].val_prev =
        TM_GetSetting(TM_SETTING_TARGETS, TM_TARGETS_COMBO_SIZE);
    Options_Main[OPT_COUNTER].val = Options_Main[OPT_COUNTER].val_prev = TM_GetSetting(TM_SETTING_EGGS_COUNTER, 0);
    best = TM_GetSetting(TM_SETTING_TARGETS, TM_TARGETS_BEST);
}
// The next targets to appear follow it; the ones out stay.
static void ChangeDoubleLasers(GOBJ *menu, int value) {
    TM_SetSetting(TM_SETTING_TARGETS, TM_TARGETS_SHDL, value);
}
static void ChangeFullHop(GOBJ *menu, int value) {
    TM_SetSetting(TM_SETTING_TARGETS, TM_TARGETS_FULL_HOP, FullHopToSaved(value));
}
/* The lines, their colors, the lowest laser's lines, the double jump's line and
 * the targets' pointers change on the next frame drawn, behind the paused menu
 * too. */
static void ChangePeakLines(GOBJ *menu, int value) {
    TM_SetSetting(TM_SETTING_TARGETS, TM_TARGETS_LINES, value);
}
static void ChangeShortHopColor(GOBJ *menu, int value) {
    TM_SetSetting(TM_SETTING_TARGETS, TM_TARGETS_SH_COLOR, value);
}
static void ChangeFullHopColor(GOBJ *menu, int value) {
    TM_SetSetting(TM_SETTING_TARGETS, TM_TARGETS_FH_COLOR, value);
}
static void ChangeLowLine(GOBJ *menu, int value) {
    TM_SetSetting(TM_SETTING_TARGETS, TM_TARGETS_LOW_LINE, value);
}
static void ChangeDoubleJump(GOBJ *menu, int value) {
    TM_SetSetting(TM_SETTING_TARGETS, TM_TARGETS_DOUBLE_JUMP, value);
}
static void ChangePointers(GOBJ *menu, int value) {
    TM_SetSetting(TM_SETTING_TARGETS, TM_TARGETS_POINTERS, value);
}
/* The sizes reach the targets out at once: a pair or combo lays itself out
 * again for its new size (LayOut). */
static void LayOut(void);
static void ChangeSize(GOBJ *menu, int value) {
    TM_SetSetting(TM_SETTING_TARGETS, TM_TARGETS_SIZE, value);
}
static void ChangeComboSize(GOBJ *menu, int value) {
    TM_SetSetting(TM_SETTING_TARGETS, TM_TARGETS_COMBO_SIZE, value);
    LayOut();
}

/* Where the count goes for each Counter Position: Eggs-ercise's spots, with
 * the label COUNTER_LABEL_Y under the count. */
#define COUNTER_LABEL_Y 15
static const struct { float x, y; u8 align; } Counter_Spots[TM_EGGS_COUNTER_COUNT] = {
    [TM_EGGS_COUNTER_TOP_LEFT] = {50, 25, 0},
    [TM_EGGS_COUNTER_TOP_RIGHT] = {590, 25, 2},
    [TM_EGGS_COUNTER_BOTTOM_LEFT] = {50, 408, 0},
    [TM_EGGS_COUNTER_BOTTOM_RIGHT] = {590, 408, 2},
    [TM_EGGS_COUNTER_UNDER_TIMER] = {320, 75, 1},
};
static void PlaceCounter(int position) {
    if (position < 0 || position >= TM_EGGS_COUNTER_COUNT) position = TM_EGGS_COUNTER_TOP_LEFT;
    hud_score_text->trans.X = hud_best_text->trans.X = Counter_Spots[position].x;
    hud_score_text->trans.Y = Counter_Spots[position].y;
    hud_best_text->trans.Y = Counter_Spots[position].y + COUNTER_LABEL_Y;
    hud_score_text->align = hud_best_text->align = Counter_Spots[position].align;
}
static void ChangeCounterPosition(GOBJ *menu, int value) {
    TM_SetSetting(TM_SETTING_EGGS_COUNTER, 0, value);
    PlaceCounter(value);
}

static void Retry(GOBJ *menu) {
    Memcard_SaveIfChanged();
    stc_match->end_kind = MATCHENDKIND_RETRY;
    stc_match->state = 3;
    Match_EndVS();
}
static void Exit(GOBJ *menu) {
    Memcard_SaveIfChanged();
    stc_match->state = 3;
    Match_EndVS();
}
// Everything this event keeps is saved, so a restart keeps it.
static void StageSwap_BeforeRestart(void) { }
static void FighterSwap_BeforeRestart(void) { }

/* The saved choice is the mode: Event_Init enters it as every match starts,
 * so a change restarts the match, which gives a timed run its countdown back
 * or takes it away. */
static void ChangeFreePractice(GOBJ *menu, int value) {
    TM_SetSetting(TM_SETTING_TARGETS, TM_TARGETS_FREE_PRACTICE, value);
    Retry(menu);
}
static void EnterFreePractice(void) {
    reset_clock = true;
    stc_match->match.timer = MATCH_TIMER_COUNTUP;
    GateLaserRows();
}
static void ResetSettings(GOBJ *menu) {
    TM_SetSetting(TM_SETTING_TARGETS, TM_TARGETS_FREE_PRACTICE, 0);
    TM_SetSetting(TM_SETTING_TARGETS, TM_TARGETS_SHDL, 0);
    TM_SetSetting(TM_SETTING_TARGETS, TM_TARGETS_FULL_HOP, TM_TARGETS_FH_OFF);
    TM_SetSetting(TM_SETTING_TARGETS, TM_TARGETS_LINES, 0);
    TM_SetSetting(TM_SETTING_TARGETS, TM_TARGETS_DOUBLE_JUMP, 0);
    TM_SetSetting(TM_SETTING_TARGETS, TM_TARGETS_SH_COLOR, TM_TARGETS_SH_COLOR_DEFAULT);
    TM_SetSetting(TM_SETTING_TARGETS, TM_TARGETS_FH_COLOR, TM_TARGETS_FH_COLOR_DEFAULT);
    TM_SetSetting(TM_SETTING_TARGETS, TM_TARGETS_LOW_LINE, 0);
    TM_SetSetting(TM_SETTING_TARGETS, TM_TARGETS_POINTERS, 1);
    TM_SetSetting(TM_SETTING_TARGETS, TM_TARGETS_SIZE, TM_TARGETS_SIZE_DEFAULT);
    TM_SetSetting(TM_SETTING_TARGETS, TM_TARGETS_COMBO_SIZE, TM_TARGETS_COMBO_SIZE_DEFAULT);
    LoadSettings();
    Retry(menu);
}

// Spots -----------------------------------------------------------------------

static float RandomRange(float low, float high) { return low + (high - low) * HSD_Randf(); }
static float DistanceSquared(Vec2 a, Vec2 b) {
    float x = a.X - b.X, y = a.Y - b.Y;
    return x * x + y * y;
}
// Far enough from you and the last targets, unless the tries are running out.
static bool Clear(Vec2 at, Vec2 you, int tries) {
    if (tries >= SPAWN_TRIES - 5) return true;
    return DistanceSquared(at, you) >= SPAWN_FROM_YOU * SPAWN_FROM_YOU &&
        (!placed || DistanceSquared(at, last_spot) >= SPAWN_FROM_LAST * SPAWN_FROM_LAST);
}
// The highest floor on the stage, platforms included.
static float HighestFloor(void) {
    float top = 0;
    int found = 0;
    for (int i = 0; i < LineCount(); ++i) {
        Vec2 a, b;
        int platform;
        if (!FloorLine(i, &a, &b, &platform)) continue;
        float y = a.Y > b.Y ? a.Y : b.Y;
        if (!found || y > top) top = y;
        found = 1;
    }
    return top;
}
/* A spot over the main stage, between a low laser from the ground under it and
 * a laser at the peak of a full hop and a double jump off the highest floor. */
static void PickSingle(FighterData *ft, Vec2 you, Vec2 *spot) {
    const Blaster *blaster = BlasterOf(ft);
    float left, right, top = HighestFloor() + FullHopDoubleJump(ft) + blaster->air;
    GroundEdges(&left, &right);
    for (int tries = 0; tries < SPAWN_TRIES; ++tries) {
        Vec3 ground;
        int line;
        float x = RandomRange(left + SPAWN_INSET, right - SPAWN_INSET);
        if (!FindSolidGround(x, &ground, &line)) continue;
        float low = ground.Y + LowestLaser(blaster);
        Vec2 at = {x, RandomRange(low, top > low ? top : low)};
        if (!Clear(at, you, tries)) continue;
        *spot = at;
        return;
    }
    Vec3 ground;
    int line;
    GroundPoint(0, &ground, &line);
    *spot = (Vec2){0, ground.Y + LowestLaser(blaster)};
}
/* A spot on a floor, at least SPAWN_INSET from its ends: the main floor for
 * line -1, else that platform's line. */
static bool FloorSpot(int line, Vec2 *at) {
    float left, right;
    if (line < 0) {
        GroundEdges(&left, &right);
    } else {
        Vec2 a, b;
        int platform;
        if (!FloorLine(line, &a, &b, &platform)) return false;
        left = a.X;
        right = b.X;
    }
    at->X = RandomRange(left + SPAWN_INSET, right - SPAWN_INSET);
    if (line >= 0) return LineY(line, at->X, &at->Y);
    Vec3 ground;
    if (!FindSolidGround(at->X, &ground, &line)) return false;
    at->Y = ground.Y;
    return true;
}
/* Each of a group's `count` targets across from its x, at `heights`, for
 * targets of `radius`: at it, but for any two closer in height than
 * SideBySide, which sit side by side, the first on the left. */
static void Across(const float *heights, int count, float radius, float *across) {
    for (int i = 0; i < count; ++i) across[i] = 0;
    for (int i = 0; i < count; ++i)
        for (int j = i + 1; j < count; ++j) {
            float dy = heights[i] - heights[j];
            if (dy < 0) dy = -dy;
            if (dy >= SideBySide(radius)) continue;
            across[i] = -Spread(radius);
            across[j] = Spread(radius);
        }
}
/* A pair's or combo's targets across from its x again, for the size now. */
static void LayOut(void) {
    float heights[MAX_TARGETS], across[MAX_TARGETS];
    if (group < 2) return;
    for (int i = 0; i < group; ++i) heights[i] = targets[i].pos.Y;
    Across(heights, group, Radius(), across);
    for (int i = 0; i < group; ++i) targets[i].pos.X = group_x + across[i];
}
/* Target i of a group over a floor spot: `heights` above it, and `across`. */
static Vec2 GroupSpot(Vec2 floor, const float *heights, const float *across, int i) {
    return (Vec2){floor.X + across[i], floor.Y + heights[i]};
}
/* Targets stacked at one x at the `count` heights of one multi laser off a
 * floor, over that floor, but for any side by side (Across). The floor is the
 * main floor, a side platform (left or right) or the top platform, each kind
 * as likely as the others where the stage has one that holds still:
 * Fountain's side platforms move, so groups leave them out, Stadium has no top
 * platform and FD no platforms. The kind holds for half the tries, so it stays
 * even wherever you stand, and then gives way when no spot on it is far enough
 * from you (you're on the top platform, say). */
static void PickGroup(Vec2 you, const float *heights, int count) {
    int sides[2], side_count = 0, top_line, line;
    Vec3 center;
    if (Stage_GetExternalID() != GRKINDEXT_IZUMI)
        for (int side = -1; side <= 1; side += 2)
            if (FindPlatform(side, &center, &line)) sides[side_count++] = line;
    if (!FindPlatform(0, &center, &top_line)) top_line = -1;
    // Kind 0 is the main floor, then the side platforms if any, then the top.
    int kinds = 1 + (side_count > 0) + (top_line >= 0), kind = HSD_Randi(kinds);
    float across[MAX_TARGETS];
    Across(heights, count, RadiusOf(Options_Main[OPT_COMBO_SIZE].val), across);
    for (int tries = 0; tries < SPAWN_TRIES; ++tries) {
        if (tries >= SPAWN_TRIES / 2) kind = HSD_Randi(kinds);
        line = !kind ? -1 : kind == 1 && side_count ? sides[HSD_Randi(side_count)] : top_line;
        Vec2 spot;
        bool clear = true;
        if (!FloorSpot(line, &spot)) continue;
        for (int i = 0; i < count && clear; ++i)
            clear = Clear(GroupSpot(spot, heights, across, i), you, tries);
        if (!clear) continue;
        for (int i = 0; i < count; ++i) targets[i].pos = GroupSpot(spot, heights, across, i);
        group_x = spot.X;
        return;
    }
    Vec3 ground;
    GroundPoint(0, &ground, &line);
    for (int i = 0; i < count; ++i) targets[i].pos = GroupSpot((Vec2){0, ground.Y}, heights, across, i);
    group_x = 0;
}

/* The live targets' middle, with CAMERA_MARGIN around them, more for bigger
 * targets. */
static void AimCamera(void) {
    float bottom = 0, top = 0, left = 0, right = 0, margin = CAMERA_MARGIN + Radius() - TargetRadii[0];
    int found = 0;
    for (int i = 0; i < MAX_TARGETS; ++i) {
        if (!targets[i].live) continue;
        Vec2 at = targets[i].pos;
        if (!found || at.Y < bottom) bottom = at.Y;
        if (!found || at.Y > top) top = at.Y;
        if (!found || at.X < left) left = at.X;
        if (!found || at.X > right) right = at.X;
        found = 1;
    }
    if (!found) return;
    float half = (top - bottom) * .5f, across = (right - left) * .5f;
    cam->cam_pos.X = left + across;
    cam->cam_pos.Y = bottom + half;
    cam->cam_pos.Z = 0;
    cam->boundleft_proj = -across - margin;
    cam->boundright_proj = across + margin;
    cam->boundtop_proj = half + margin;
    cam->boundbottom_proj = -half - margin;
}

static bool AnyLive(void) {
    for (int i = 0; i < MAX_TARGETS; ++i)
        if (targets[i].live) return true;
    return false;
}
/* Each spawn is a single, a short hop pair or a full hop combo, evenly among
 * those that are on. One FH combo picked (not All Combos) drops the singles,
 * so it comes every spawn but the pairs'. */
enum { SPAWN_SINGLE, SPAWN_PAIR, SPAWN_FULL_HOP };
static void Spawn(FighterData *ft) {
    Vec2 you = {ft->phys.pos.X, ft->phys.pos.Y};
    int kinds[3], count = 0, shots = 1;
    bool full_hop = FullHopCombo(false) >= 0;
    if (!full_hop || Options_Main[OPT_FULL_HOP].val == FH_ALL) kinds[count++] = SPAWN_SINGLE;
    if (PairsOn()) kinds[count++] = SPAWN_PAIR;
    if (full_hop) kinds[count++] = SPAWN_FULL_HOP;
    int kind = count > 1 ? kinds[HSD_Randi(count)] : kinds[0];
    for (int i = 0; i < MAX_TARGETS; ++i) targets[i].live = false;
    if (kind == SPAWN_PAIR) {
        float pair[2];
        ShortHopShots(ft, BlasterOf(ft), 1 + HSD_Randi(pair_presses), &pair[0], &pair[1]);
        PickGroup(you, pair, shots = 2);
    } else if (kind == SPAWN_FULL_HOP) {
        LaserCombo *combo = &full_hops[FullHopCombo(true)];
        PickGroup(you, combo->heights, shots = combo->shots);
    } else {
        PickSingle(ft, you, &targets[0].pos);
    }
    group = shots;
    for (int i = 0; i < shots; ++i) targets[i].live = true;
    last_spot = targets[0].pos;
    placed = true;
    AimCamera();
}

// Lasers ----------------------------------------------------------------------

static bool IsLaser(ItemData *item) { return item->kind == ITEM_FOXLASER || item->kind == ITEM_FALCOLASER; }

// The squared distance from p to the segment from a to b, in the stage's plane.
static float SegmentDistanceSquared(Vec3 a, Vec3 b, Vec2 p) {
    float dx = b.X - a.X, dy = b.Y - a.Y, length = dx * dx + dy * dy, t = 0;
    if (length > 0) {
        t = ((p.X - a.X) * dx + (p.Y - a.Y) * dy) / length;
        t = t < 0 ? 0 : t > 1 ? 1 : t;
    }
    float x = a.X + dx * t - p.X, y = a.Y + dy * t - p.Y;
    return x * x + y * y;
}

static void Break(int i) {
    targets[i].live = false;
    pops[i].pos = targets[i].pos;
    pops[i].radius = Radius();
    pops[i].age = 1;
    ++score;
    SFX_PlayRaw(303, 255, 128, 0, 3); // Laser Land Training's success sound.
}

/* Your lasers whose hitboxes swept through a target this frame break it and
 * stop there. A laser breaks one target at most: of two it swept through,
 * the one nearest where it came from, the one it reached first. */
static void ShootTargets(GOBJ *you) {
    float radius = Radius();
    for (GOBJ *item = (*stc_gobj_lookup)[MATCHPLINK_ITEM]; item; item = item->next) {
        ItemData *laser = item->userdata;
        if (!laser || !IsLaser(laser) || laser->fighter_gobj != you) continue;
        int hit = -1;
        for (int h = 0; h < 4 && hit < 0; ++h) {
            itHit *box = &laser->hitbox[h];
            if (box->active < 2) continue; // Off, or not placed yet.
            float reach = radius + box->size, nearest = 0;
            Vec2 from = {box->pos_prev.X, box->pos_prev.Y};
            for (int i = 0; i < MAX_TARGETS; ++i) {
                if (!targets[i].live || SegmentDistanceSquared(box->pos_prev, box->pos, targets[i].pos) > reach * reach)
                    continue;
                float distance = DistanceSquared(from, targets[i].pos);
                if (hit < 0 || distance < nearest) {
                    hit = i;
                    nearest = distance;
                }
            }
        }
        if (hit < 0) continue;
        Break(hit);
        Item_RemoveAllHitboxes(item);
        Item_SetLifeTimer(item, 1);
    }
}

// Drawing ---------------------------------------------------------------------

static const GXColor TargetRed = {230, 32, 32, 255}, TargetWhite = {255, 255, 255, 255},
    TargetEdge = {0, 0, 0, 255};

static void Disc(Vec2 center, float radius, GXColor color) {
    event_vars->GFX_Start(CIRCLE_STEPS + 2, (GFX_Params){.shape = GX_TRIANGLEFAN, .no_depth = true});
    GFX_AddVtx(center.X, center.Y, 0, color);
    for (int i = 0; i <= CIRCLE_STEPS; ++i) {
        float angle = i * (2 * M_PI / CIRCLE_STEPS);
        GFX_AddVtx(center.X + cos(angle) * radius, center.Y + sin(angle) * radius, 0, color);
    }
}
static void Circle(Vec2 center, float radius, GXColor color, u8 width) {
    event_vars->GFX_Start(CIRCLE_STEPS + 1, (GFX_Params){.shape = GX_LINESTRIP, .size = width, .no_depth = true});
    for (int i = 0; i <= CIRCLE_STEPS; ++i) {
        float angle = i * (2 * M_PI / CIRCLE_STEPS);
        GFX_AddVtx(center.X + cos(angle) * radius, center.Y + sin(angle) * radius, 0, color);
    }
}
/* A bullseye the size of the target, with four ticks around it (Target
 * Pointers, On unless it's turned off) so it's easy to spot zoomed out, the
 * same length at every size. With no depth test the stage never hides it. */
static void DrawTicks(Vec2 c, float radius) {
    static const float ticks[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    event_vars->GFX_Start(16, (GFX_Params){.shape = GX_LINES, .size = 18, .no_depth = true});
    for (int i = 0; i < 4; ++i)
        for (int end = 0; end < 2; ++end) {
            float r = radius + (end ? TICK_OUT : 1.f);
            GFX_AddVtx(c.X + ticks[i][0] * r, c.Y + ticks[i][1] * r, 0, TargetEdge);
        }
    for (int i = 0; i < 4; ++i)
        for (int end = 0; end < 2; ++end) {
            float r = radius + (end ? 3.2f : 1.3f);
            GFX_AddVtx(c.X + ticks[i][0] * r, c.Y + ticks[i][1] * r, 0, TargetWhite);
        }
}
/* Red and white bands of equal width, red outermost and in the middle: three
 * red rings like Break the Targets' targets, but two at Tiny, where five bands
 * would be too thin to see. */
static void DrawTarget(Vec2 c, float radius) {
    if (Options_Main[OPT_POINTERS].val) DrawTicks(c, radius);
    Disc(c, radius + EDGE, TargetEdge);
    int bands = radius > TargetRadii[0] ? 5 : 3;
    for (int i = 0; i < bands; ++i)
        Disc(c, radius * (bands - i) / bands, i % 2 ? TargetWhite : TargetRed);
}
// A white ring that grows and fades where a target broke.
static void DrawPop(struct pop *pop) {
    float t = pop->age / (float)POP_FRAMES;
    u8 alpha = 255 * (1 - t);
    GXColor color = {alpha, alpha, alpha, alpha}; // Premultiplied.
    Circle(pop->pos, pop->radius + 6 * t, color, 18);
}
// Lowest Laser Lines in its row's color: the value less one, 0 being Off.
static void DrawLowLines(int value) {
    int color = value - 1;
    DrawFloorLines(1, &low_laser, &color, 0);
}
/* The lines, behind the fighters and items (LINES_GX_LINK, in laser_lines.h),
 * so they never cover a character, and so under the targets too: the hop
 * lines, then the lowest laser's, then the double jump's. The heights are the
 * fighter's, known from its first frame. The hop lines also show while the
 * global Hop Peak Lines (You) is On, which leaves this event to draw them
 * (EventDesc's own_hop_lines). */
static void Targets_LinesGX(GOBJ *gobj, int pass) {
    if (pass != LINES_GX_PASS) return;
    if (checked && (Options_Main[OPT_LINES].val || TM_GetSetting(TM_SETTING_FLAG, TM_FLAG_HOP_LINES_YOU)))
        JumpLines_DrawHops(&jump_lines, Options_Main[OPT_SH_COLOR].val, Options_Main[OPT_FH_COLOR].val,
                           TM_GetSetting(TM_SETTING_LINE_COLOR, TM_LINE_DOUBLE_JUMP));
    int low = Options_Main[OPT_LOW_LINE].val;
    if (checked && low > 0 && low < TM_TARGETS_LOW_LINE_COUNT) DrawLowLines(low);
    GOBJ *you = Fighter_GetGObj(0);
    if (checked && Options_Main[OPT_DOUBLE_JUMP].val && you)
        JumpLines_DrawDoubleJump(&jump_lines, you->userdata, TM_GetSetting(TM_SETTING_LINE_COLOR, TM_LINE_DOUBLE_JUMP));
}
// The targets and their pops, over everything.
static void Targets_GX(GOBJ *gobj, int pass) {
    if (pass != 2) return;
    for (int i = 0; i < MAX_TARGETS; ++i)
        if (pops[i].age > 0) DrawPop(&pops[i]);
    for (int i = 0; i < MAX_TARGETS; ++i)
        if (targets[i].live) DrawTarget(targets[i].pos, Radius());
}

// Event -----------------------------------------------------------------------

/* Pairs, the peak and lowest laser lines and the double jump's line depend on
 * the fighter, which isn't known until its first frame. */
static void CheckFighter(FighterData *ft) {
    const Blaster *blaster = BlasterOf(ft);
    checked = true;
    pair_presses = ft->kind == FTKIND_FOX || ft->kind == FTKIND_FALCO ? ShortHopPresses(ft, blaster) : 0;
    if (ft->kind == FTKIND_FOX || ft->kind == FTKIND_FALCO) TargetCombos(ft, blaster);
    JumpLines_Measure(&jump_lines, ft);
    low_laser = LowestLaser(blaster);
    GateLaserRows();
}
static void FinishTimedRun(void) {
    Match_SetEndGraphic(MATCHENDKIND_VSGAME);
    if (score > best) {
        MatchInfo_0x0010_store(0x9c40); // The "new record" voice, as Eggs-ercise does.
        Match_SetPostMatchSFX(325);
        TM_SetSetting(TM_SETTING_TARGETS, TM_TARGETS_BEST, score < TM_TARGETS_BEST_MAX ? score : TM_TARGETS_BEST_MAX);
    } else {
        Match_SetPostMatchSFX(324);
    }
    // The setting is saved to the card with the rest, back at the event select.
    Match_EndImmediate();
}
static void UpdateHUD(void) {
    if (Pause_CheckStatus(1) == 2) {
        Text_SetText(hud_score_text, 0, "");
        Text_SetText(hud_best_text, 0, "");
        return;
    }
    Text_SetText(hud_score_text, 0, "%d", score);
    if (FreePractice()) {
        Text_SetText(hud_best_text, 0, "Free Practice");
        Text_SetColor(hud_best_text, 0, &text_gold);
    } else if (best > 0) {
        Text_SetText(hud_best_text, 0, "Best: %d", best);
        Text_SetColor(hud_best_text, 0, &text_white);
    } else {
        Text_SetText(hud_best_text, 0, "");
    }
}
static Text *CreateText(int canvas, float scale) {
    Text *text = Text_CreateText(2, canvas);
    text->kerning = 1;
    text->use_aspect = 1;
    text->scale.X = text->scale.Y = scale;
    text->viewport_scale.X = text->viewport_scale.Y = 1;
    Text_AddSubtext(text, 0, 0, "-");
    return text;
}

void Event_Init(GOBJ *gobj) {
    for (int i = 0; i < MAX_TARGETS; ++i) {
        targets[i].live = false;
        pops[i].age = 0;
    }
    placed = checked = reset_clock = restarting = false;
    group = 1;
    group_x = 0;
    JumpLines_Reset(&jump_lines);
    pair_presses = score = 0;
    for (int i = 0; i < FH_COUNT; ++i) full_hops[i].shots = 0;
    LoadSettings();
    // A retry may reuse the module: rebuild the gating from the saved mode.
    Options_Main[OPT_SHDL].disable = Options_Main[OPT_FULL_HOP].disable = Options_Main[OPT_COMBO_SIZE].disable = 1;
    Options_Main[OPT_SHDL].name = DoubleLasersName;
    Options_Main[OPT_FULL_HOP].name = FullHopName;
    if (Options_Main[OPT_FREEPRACTICE].val) EnterFreePractice();
    StageSwap_Init();
    // No CPU: slot 1 is empty, so FighterSwap_Init greys out its row.
    FighterSwap_Restrict(0, Character_Kinds, countof(Character_Kinds));
    FighterSwap_Init();
    FighterSwap_Options[0].desc[2] = "Left/Right: Fox or Falco. X/Y: costume color. A: restart the match.";
    cam = CameraSubject_Alloc();
    cam->boundleft_proj = cam->boundbottom_proj = -CAMERA_MARGIN;
    cam->boundright_proj = cam->boundtop_proj = CAMERA_MARGIN;
    int canvas = Text_CreateCanvas(2, 0, 0, 0, 0, GXLINK_HUD, 81, 19);
    hud_score_text = CreateText(canvas, 1);
    hud_best_text = CreateText(canvas, .35f);
    PlaceCounter(Options_Main[OPT_COUNTER].val);
    GObj_AddGXLink(GObj_Create(0, 7, 0), Targets_LinesGX, LINES_GX_LINK, 255);
    GObj_AddGXLink(GObj_Create(0, 7, 0), Targets_GX, MATCHGX_EFFECT, 255);
    stc_match->end_kind = MATCHENDKIND_NONE;
}
void Event_Think(GOBJ *event) {
    // Only the six legal stages: the stage select's others restart on Battlefield.
    if (restarting) return;
    if (!LegalStage()) {
        restarting = true;
        event_vars->restart_on_stage(GRKINDEXT_BATTLE);
        return;
    }
    // The match starts with the timed minute loaded; Free Practice counts up from 0:00.
    if (reset_clock) {
        stc_match->time_seconds = 0;
        stc_match->time_ms = 0;
        reset_clock = false;
    }
    GOBJ *you = Fighter_GetGObj(0);
    if (you && Pause_CheckStatus(1) != 2) {
        FighterData *ft = you->userdata;
        if (!checked) CheckFighter(ft);
        JumpLines_Track(&jump_lines, ft);
        for (int i = 0; i < MAX_TARGETS; ++i)
            if (pops[i].age > 0 && ++pops[i].age > POP_FRAMES) pops[i].age = 0;
        // The first targets wait for you to have control: Go, in a timed run.
        if (placed) ShootTargets(you);
        if (ft->flags.input_enable && (!placed || !AnyLive())) Spawn(ft);
        AimCamera();
    }
    UpdateHUD();
    if (stc_match->time_frames == TIMED_FRAMES && !FreePractice())
        FinishTimedRun();
}
