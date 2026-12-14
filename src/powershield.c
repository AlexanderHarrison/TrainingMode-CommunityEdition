#include "../MexTK/mex.h"
#include "events.h"
#include "powershield_osd.h"
#include "powershield_readouts.h"
#include "jump_lines.h"
#include "stage_swap.h"
#include "fighter_swap.h"

/* Final Destination's numbers. On another stage each scales by that side's
 * live edge (stage_points.h's FD_EDGE), so FD keeps them exactly: you start at
 * -60 and the CPU at +60, where FD's spawns put you and Falco, and Falco never
 * moves past +-70. */
#define START_X 60.f
#define LEDGE_X 70.f
#define FULL_FALCO_SHORTHOP_DISTANCE 30.f
#define SLIGHT_FALCO_SHORTHOP_DISTANCE 13.f

/* Samus's super missile, from PlSs.dat (docs/POWERSHIELD-TRAINING.md). It
 * flies flat from her cannon (joint 56), SAMUS_MISSILE_RISE (jump_lines.h,
 * 9.92) above her feet on the frame it spawns: the air move's 16th frame. The
 * event presses one frame before the move starts, so the spawn is
 * SAMUS_MISSILE_DELAY frames after the press. */
#define SAMUS_MISSILE_DELAY 16
/* Missile heights above the floor below: Very Low, Low, Mid, High. Each comes
 * out within half a frame's fall (0.7) of it. Very Low spawns with her feet
 * within that of the floor, well before her airborne ECB (3.25 over her feet
 * then) could land her and cancel it. */
static const float samus_heights[] = { 10.f, 13.f, 16.5f, 20.5f };
/* How high above her floor Samus's short hop can catch a platform (its 22.75
 * apex plus her airborne ECB's bottom), and her full hop (34.46 plus it).
 * Falco's short hop (11.58) catches only Fountain's lowest side platforms. */
#define SAMUS_SHORT_HOP_REACH 29.f
#define SAMUS_FULL_HOP_REACH 37.f
#define FALCO_SHORT_HOP_REACH 18.f
/* A start spot keeps this far from a platform it could land on, and from the edge. */
#define SPOT_MARGIN 8.f
#define SPOT_EDGE 10.f
/* Fountain's side platforms rise and sink; this is their lowest surface
 * (notes/LEGAL-STAGE-PLATFORMS.md), so a start spot keeps off them there too. */
#define FOUNTAIN_SIDE_LOWEST 12.375f
/* Frames the down input may take to drop through a platform before it's let go and tried again. */
#define SAMUS_DROP_LIMIT 20
/* Samus's side-B motion states: Homing and Super Missile, grounded and aerial. */
enum { SAMUS_SPECIALS = 349, SAMUS_SPECIALAIRS_SMASH = 352 };

/* The platform cancel (T11; docs/POWERSHIELD-TRAINING.md, "The platform
 * cancel"). From under a side platform Samus hops with a missile on the way
 * up and lands on the platform while it plays, after it's out. Her aerial
 * missile lands through AS_DecideLandingOrNoImpactLand (ft_80082B1C): falling
 * slower than PlCo 0x310 (1.0 a frame) it's a no-impact landing straight into
 * Wait, else Landing's 4 frames. The missile's pose raises her ECB's bottom 2
 * to 4 over her jump's, which is what lets a short hop catch Stadium's and
 * Yoshi's platforms at all, and its drops near her peak land her while she's
 * barely falling. Her ECB's bottom over her feet on each animation frame of
 * JumpF and the aerial homing and super missiles, posed from PlSs.dat by
 * scripts/samus_missile.py: change them only by rerunning it. */
static const float samus_ecb_jump[41] = {
    1.182f, 1.191f, 1.199f, 1.211f, 1.234f, 1.268f, 1.316f, 1.375f, 1.441f, 1.506f,
    1.564f, 1.610f, 1.641f, 1.659f, 1.672f, 1.681f, 1.684f, 1.684f, 1.680f, 1.672f,
    1.663f, 1.651f, 1.638f, 1.625f, 1.611f, 1.597f, 1.585f, 1.573f, 1.564f, 1.573f,
    1.615f, 1.739f, 1.927f, 2.186f, 2.515f, 2.904f, 3.329f, 3.755f, 4.141f, 3.658f,
    3.435f,
};
static const float samus_ecb_homing[61] = {
    3.435f, 3.836f, 4.281f, 4.697f, 4.823f, 4.912f, 4.995f, 5.090f, 5.224f, 5.241f,
    5.123f, 4.758f, 4.171f, 3.686f, 3.451f, 3.490f, 3.517f, 3.532f, 3.534f, 3.525f,
    3.508f, 3.489f, 3.471f, 3.456f, 3.451f, 3.773f, 4.249f, 4.818f, 4.219f, 4.741f,
    4.266f, 4.603f, 4.421f, 4.674f, 4.539f, 4.285f, 2.485f, 2.239f, 2.056f, 1.981f,
    1.951f, 1.957f, 1.990f, 2.041f, 2.099f, 2.151f, 2.188f, 2.178f, 2.180f, 2.210f,
    2.286f, 2.433f, 2.744f, 3.076f, 3.393f, 3.656f, 3.825f, 3.770f, 3.721f, 3.719f,
    3.435f,
};
static const float samus_ecb_super[51] = {
    3.435f, 3.802f, 4.704f, 4.226f, 3.910f, 5.008f, 5.799f, 5.113f, 3.953f, 3.136f,
    3.123f, 3.133f, 3.154f, 3.176f, 3.204f, 3.246f, 3.395f, 3.550f, 3.638f, 4.158f,
    3.615f, 4.130f, 3.857f, 4.118f, 3.975f, 4.128f, 4.109f, 4.133f, 4.082f, 3.868f,
    3.578f, 3.338f, 3.221f, 3.227f, 3.303f, 3.428f, 3.582f, 3.744f, 3.888f, 3.749f,
    3.053f, 2.644f, 2.494f, 2.405f, 2.371f, 2.390f, 2.544f, 2.767f, 3.073f, 3.472f,
    3.435f,
};
#define SAMUS_JUMP_LAST 40           /* JumpF's last frame. */
#define SAMUS_SUPER_SPAWN 15         /* The animation frames the missiles spawn on, */
#define SAMUS_HOMING_SPAWN 24
#define SAMUS_SUPER_LAST 50          /* and their last. */
#define SAMUS_HOMING_LAST 60
#define SAMUS_NO_IMPACT 1.f          /* PlCo 0x310: a missile landing falling slower is no-impact. */
#define SAMUS_ECB_LOCK 10            /* The airborne frame her ECB's bottom leaves her feet (ftCommon_8007D5D4). */
#define SAMUS_PRESS_LAST 30          /* The latest airborne think a rise's plan tries. */
#define SAMUS_SAFE_RUN 5             /* A window this long is taken first: 2 off either way still lands. */
/* 0.70 sideways (the CPU's stick is raw / 127, ftCo_GetCpuLStickX): past
 * side-B's 0.6 (PlCo 0x218) but under the 0.8 smash threshold, so the timer
 * ftSs_SpecialAirS_Enter reads stays 254 and it's a homing missile. */
#define SAMUS_HOMING_TILT 89

/* Falco's short hop laser at each height, Very Low to High: the thinks from
 * the first that finds him in the air, before airborne frame 1's physics, to
 * B (B lands on airborne frame delay + 1), and the falling thinks before the
 * fastfall. Random used to pick a delay of 2 to 5. */
static const u8 falco_shoot_delays[] = { 11, 5, 4, 2 };
static const u8 falco_fastfall_delays[] = { 8, 1, 1, 0 };
/* Falco Position's ground spots, FD's x as Direction Right places him, in
 * TMPowershieldPosition's order: Right is the old start. The platforms are
 * each one's side, Right Plat, Top Plat and Left Plat. Direction Left mirrors
 * them. */
static const float falco_ground_x[] = { START_X, 75.f, 30.f, 0.f, -30.f };
static const s8 falco_plat_side[] = { 1, 0, -1 };

void Exit(GOBJ *menu);
void ChangeFireSpeedOption(GOBJ *event_menu, int value);
void ChangeDirection(GOBJ *event_menu, int value);
void Reset(void);
void ChangeRandomFireDelayMin(GOBJ *event_menu, int value);
void ChangeRandomFireDelayMax(GOBJ *event_menu, int value);
int GetRandomLaserDelay(void);
void ChangeAllowNana(GOBJ *event_menu, int value);
static void ChangePreference(GOBJ *menu, int value);
static void ChangeOverlay(GOBJ *menu, int value);
static void ChangeStrict(GOBJ *menu, int value);
static void ChangeSamusPattern(GOBJ *menu, int value);
static void ChangeHeightMin(GOBJ *menu, int value);
static void ChangeHeightMax(GOBJ *menu, int value);
static void ChangeLocation(GOBJ *menu, int value);
static void ChangePosition(GOBJ *menu, int value);
static void ClearPlans(void);
static void Detach(void);

enum menu_options {
    OPT_CHARACTERS,
    OPT_STAGE,
    OPT_FIRE_SPEED,
    OPT_FIRE_DELAY_RANDOM_MIN,
    OPT_FIRE_DELAY_RANDOM_MAX,
    OPT_HEIGHT_MIN,
    OPT_HEIGHT_MAX,
    OPT_LASER_PATTERN,
    OPT_SAMUS_PATTERN,
    OPT_DIRECTION,
    OPT_LOCATION,
    OPT_POSITION,
    OPT_MOVEMENT,
    OPT_CPU_VULN,
    OPT_ALLOW_NANA,
    OPT_OSDS,
    OPT_STRICT,
    OPT_SUPPRESS,
    OPT_OVERLAY,
    OPT_CPU_LINES,
    OPT_BUBBLE,
    OPT_HELP,
    OPT_EXIT,
};

enum fire_speed {
    FIRE_SPEED_RANDOM,
    FIRE_SPEED_SLOW,
    FIRE_SPEED_MEDIUM,
    FIRE_SPEED_FAST,
};

/* Laser Height's levels, the Min and Max rows' values. */
enum laser_height {
    HEIGHT_VERY_LOW,
    HEIGHT_LOW,
    HEIGHT_MID,
    HEIGHT_HIGH,
    HEIGHT_COUNT,
};

enum falco_direction {
    DIRECTION_RIGHT,
    DIRECTION_LEFT,
};

enum movement {
    MOVEMENT_IN_PLACE,
    MOVEMENT_RANDOM,
    MOVEMENT_APPROACHING,
    MOVEMENT_RETREATING,
};

static const char *Options_FireSpeed[] = { "Random", "Slow", "Medium", "Fast" };
static const char *Options_Height[HEIGHT_COUNT] = { "Very Low", "Low", "Mid", "High" };
static const char *Options_Direction[] = { "Right", "Left" };
static const char *Options_Movement[] = { "In-Place", "Random", "Approaching", "Retreating" };
static const char *Options_Vulnerability[TM_PS_VULN_COUNT] = { "Off", "On 0f", "On 4f", "On 8f" };
static const char *Options_SamusPattern[TM_PS_SAMUS_PATTERN_COUNT] = { "Short Hop", "Platform", "Random" };
/* Final Destination has no platforms: both patterns with one play short hops. */
static const char *Options_SamusPatternFD[TM_PS_SAMUS_PATTERN_COUNT] = { "Short Hop", "Platform (N/A)", "Random (N/A)" };
static const char *Options_LaserPattern[TM_PS_LASER_PATTERN_COUNT] = {
    "Short Hop", "Hi-Hi-Low", "High-MedHigh", "High-Medium", "High-Low", "All Combos", "Random"
};
static const char *Options_Location[] = { "Ground", "Platforms" };
static const char *Options_LocationFD[] = { "Ground", "Platforms (N/A)" };
/* Falco Position's rows: the ground spots from Falco's side toward yours, or
 * the platforms, each named for where it is (Direction Left swaps sides). */
static const u8 ground_codes[] = { TM_PS_POS_FAR_RIGHT, TM_PS_POS_RIGHT, TM_PS_POS_CENTER_RIGHT, TM_PS_POS_CENTER, TM_PS_POS_CENTER_LEFT };
static const u8 plat_codes[] = { TM_PS_POS_RIGHT_PLAT, TM_PS_POS_TOP_PLAT, TM_PS_POS_LEFT_PLAT };
static const char *ground_names[2][5] = {
    { "Far Right", "Right", "Center Right", "Center", "Center Left" },
    { "Far Left", "Left", "Center Left", "Center", "Center Right" },
};
static const char *plat_names[2][2][3] = {
    { { "Right Plat", "Top Plat", "Left Plat" }, { "Left Plat", "Top Plat", "Right Plat" } },
    { { "Right Plat (N/A)", "Top Plat (N/A)", "Left Plat (N/A)" }, { "Left Plat (N/A)", "Top Plat (N/A)", "Right Plat (N/A)" } },
};
static const char *position_values[countof(ground_codes)];
static int position_code; /* TM_PS_POSITION, as saved. */
/* Laser Height's saved range (TMPowershieldHeight) as Min and Max. */
static const u8 height_min[TM_PS_HEIGHT_COUNT] = { 0, 0, 1, 2, 3, 0, 0, 1, 1, 2 };
static const u8 height_max[TM_PS_HEIGHT_COUNT] = { 3, 0, 1, 2, 3, 1, 2, 2, 3, 3 };
static const u8 Powershield_CPUKinds[] = { CKIND_FALCO, CKIND_SAMUS };

static EventOption help_options[] = {
    {.kind = OPTKIND_INFO, .name = "Hard Press L / R",
     .desc = {"Click L or R fully just before the shot arrives.",
              "Analog light shield alone does not start reflection.",
              "Release, then press crisply; avoid a slow squeeze."}},
    {.kind = OPTKIND_INFO, .name = "Two Reflect Frames",
     .desc = {"The projectile reflector lasts frames 1 and 2.",
              "The reflector is smaller than the normal shield.",
              "A shield hit during reflection is not proof of early input.",
              "Try a different spacing, posture, or shot height."}},
    {.kind = OPTKIND_INFO, .name = "Angling the Shield",
     .desc = {"The reflector is on your shield, not your body: a bubble",
              "3/4 its size at its center, shrinking as the shield does.",
              "Tilting moves it, but only as the shield comes up, so it",
              "has barely moved on reflect frames: angling won't help."}},
    {.kind = OPTKIND_INFO, .name = "Read Powershield",
     .desc = {"Success means Melee accepted a reflected projectile.",
              "The frame counts from hard-shield startup.",
              "Reflect active / shield hit: check spacing or height.",
              "No hard press: no eligible click. Reflect ended: late."}},
    {.kind = OPTKIND_INFO, .name = "After a Reflection",
     .desc = {"Reflected lasers and missiles cause no shieldstun.",
              "Green marks recovery; normal shield rules still apply.",
              "Releasing shield still has normal shield-drop lag.",
              "You cannot instantly drop shield into a dash."}},
    {.kind = OPTKIND_INFO, .name = "Choose a Follow-up",
     .desc = {"Jump into an aerial or wavedash to reposition.",
              "Or grab, or jump-cancel into up-smash / up-B.",
              "Wavedashing skips shield-drop lag, but has landing lag.",
              "Choose based on spacing and your character's options."}},
    {.kind = OPTKIND_INFO, .name = "Physical vs Projectile",
     .desc = {"Physical powershields still have shieldstun.",
              "Afterward, attacks can cancel their shield release.",
              "Reflected shots do not grant that attack cancel.",
              "Neither gives an instant shield-drop dash."}},
    {.kind = OPTKIND_INFO, .name = "Read Act out of Laser",
     .desc = {"Frame 1 is your first unfrozen chance after the stun.",
              "Laser / Missile hit, Shield hit or Powershield: the source.",
              "Shielding and walking do not finish the count.",
              "1f Cyan, 2f Green, 3f Yellow, 4+f Red; ROLL or DODGE fails."}},
    {.kind = OPTKIND_INFO, .name = "Read Powershield (s)",
     .desc = {"After a powershield, (#f) counts from when a regular",
              "shield hit's shieldstun would have let you act: 1f is",
              "its first frame and -1f the one before. Its color too,",
              "Lavender if early, unless Strict Powershield OSD is On."}},
    {.kind = OPTKIND_INFO, .name = "Recovery Cue",
     .desc = {"Yellow: final two frames of hitstun / shieldstun.",
              "Green: first 2 recovery frames; 4 after a reflection.",
              "Both your character and shield receive the cue.",
              "Green while shielding does not mean an instant dash."}},
    {.kind = OPTKIND_INFO, .name = "Samus's Patterns",
     .desc = {"Short Hop: a super missile on the way down, at its height.",
              "Platform: a platform cancel up to a side platform, then",
              "drop through and missile on the way down, at its height.",
              "Final Destination has no platforms: short hops only."}},
    {.kind = OPTKIND_INFO, .name = "Samus's Platform Cancel",
     .desc = {"She hops with a missile and lands on the platform after",
              "it's out, falling slower than 1.0 a frame: a no-impact",
              "landing, with no lag at all. The missile's pose raises",
              "her collision box, so a short hop reaches higher."}},
    {.kind = OPTKIND_INFO, .name = "Platform Cancel by Stage",
     .desc = {"Stadium, Yoshi's: short hop super missile. Battlefield:",
              "short hop homing missile, a 1-frame window. Dream Land:",
              "full hop homing missile. Fountain: when it's in reach.",
              "BF and DL drops fastfall into a low super missile."}},
    {.kind = OPTKIND_INFO, .name = "Falco's Laser Patterns",
     .desc = {"Hi-Hi-Low and the other combos are Target Practice's",
              "full hop lasers; only the last one or two fly low enough",
              "to hit a shield. Under a platform Falco drifts out first,",
              "or short hops when his full hop would land on it."}},
    {.kind = OPTKIND_INFO, .name = "Platforms and Position",
     .desc = {"Platforms: Falco lasers from the platforms. Approaching",
              "and Retreating hop him between them, a laser each hop.",
              "You start on a side platform: lasers fly flat.",
              "A on Falco Position puts him back at his spot."}},
};
static EventMenu help_menu = {.name = "Powershield Help", .option_num = countof(help_options), .options = help_options};

static EventMenu Menu_Characters = {
    .name = "Change Characters",
    .option_num = countof(FighterSwap_Options),
    .options = FighterSwap_Options,
    .row_hooks = &FighterSwap_RowHooks,
};

static EventOption Options_Main[] = {
    {
        .kind = OPTKIND_MENU,
        .name = "Change Characters",
        .desc = {"Pick your character and the CPU: Falco or Samus.",
                 "Restarts the match; saved settings are kept."},
        .menu = &Menu_Characters,
    },
    {
        .kind = OPTKIND_MENU,
        .name = "Change Stage",
        .desc = {"Restart on another tournament-legal stage.",
                 "Saved settings are kept."},
        .menu = &StageSwap_Menu,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(Options_FireSpeed) / 4,
        .name = "Fire Speed",
        .desc = {"Change the rate of fire."},
        .values = Options_FireSpeed,
        .OnChange = ChangeFireSpeedOption,
    },
    {
        .kind = OPTKIND_INT,
        .value_num = 61,
        .val = 0,
        .name = "Min Fire Delay",
        .desc = {"Adjust the minimum number of frames between shots"},
        .format = "%d",
        .OnChange = ChangeRandomFireDelayMin,
        .disable = false,
    },
    {
        .kind = OPTKIND_INT,
        .value_num = 61,
        .val = 20,
        .name = "Max Fire Delay",
        .desc = {"Adjust the maximum number of frames between shots"},
        .format = "%d",
        .OnChange = ChangeRandomFireDelayMax,
        .disable = false,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = HEIGHT_COUNT,
        .val = HEIGHT_VERY_LOW,
        .name = "Min Laser Height",
        .desc = {"The lowest laser height. Each laser picks one",
                 "from Min to Max; set both the same for one height.",
                 "This setting is saved."},
        .values = Options_Height,
        .OnChange = ChangeHeightMin,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = HEIGHT_COUNT,
        .val = HEIGHT_HIGH,
        .name = "Max Laser Height",
        .desc = {"The highest laser height. Each laser picks one",
                 "from Min to Max; set both the same for one height.",
                 "This setting is saved."},
        .values = Options_Height,
        .OnChange = ChangeHeightMax,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_PS_LASER_PATTERN_COUNT,
        .name = "Laser Pattern",
        .desc = {"Short Hop: one laser at the height above. The others",
                 "are Target Practice's full hop combos. All Combos",
                 "mixes them; Random mixes them with short hops.",
                 "Falco only. This setting is saved."},
        .values = Options_LaserPattern,
        .OnChange = ChangePreference,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_PS_SAMUS_PATTERN_COUNT,
        .name = "Samus Pattern",
        .desc = {"Short Hop: a super missile on the way down.",
                 "Platform: a platform cancel up to a side platform,",
                 "then drop through and missile on the way down.",
                 "Random mixes both. Samus only. This setting is saved."},
        .values = Options_SamusPattern,
        .OnChange = ChangeSamusPattern,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(Options_Direction) / 4,
        .name = "Direction",
        .desc = {"Change which way the CPU shoots."},
        .values = Options_Direction,
        .OnChange = ChangeDirection,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = countof(Options_Location),
        .name = "Falco Location",
        .desc = {"Ground, or Platforms: Falco lasers from the platforms",
                 "and you start on a side platform. Falco only;",
                 "not on Final Destination. This setting is saved."},
        .values = Options_Location,
        .OnChange = ChangeLocation,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = countof(ground_codes),
        .val = 1,
        .name = "Falco Position",
        .desc = {"Where Falco starts. Press A on this row to put",
                 "him back there. Direction Left mirrors it.",
                 "Falco only. This setting is saved."},
        .values = position_values,
        .OnChange = ChangePosition,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(Options_Movement) / 4,
        .name = "Movement",
        .desc = {"Change how Falco lasers around the stage."},
        .values = Options_Movement,
        .OnChange = ChangePreference,
    },
    /* LabelRows words it for the CPU. */
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_PS_VULN_COUNT,
        .name = "CPU Vulnerability",
        .desc = {"Your reflected lasers stun Falco. Once he can act,",
                 "he waits this many frames, then shines and jumps",
                 "out of it into a laser as soon as he can.",
                 "Defaults Off. This setting is saved."},
        .values = Options_Vulnerability,
        .OnChange = ChangePreference,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .val = 1,  // Default to both climbers
        .name = "Nana",
        .desc = {"Toggle Nana on or off."},
        .OnChange = ChangeAllowNana,
    },
    {.kind = OPTKIND_TOGGLE, .name = "Event OSDs", .val = 1, .OnChange = ChangePreference,
     .desc = {"Show Act out of Laser and Powershield side by side.",
              "Powershield (s): the number in parentheses counts",
              "from when regular shieldstun would have ended.",
              "Defaults On. This setting is saved."}},
    {.kind = OPTKIND_TOGGLE, .name = "Strict Powershield OSD", .OnChange = ChangeStrict,
     .desc = {"Off: after a powershield, Act out of Laser's color",
              "follows (s), Lavender before regular shieldstun ends.",
              "On: its color counts from the powershield instead.",
              "Defaults Off. Saved, shared with Powershielded Laser."}},
    {.kind = OPTKIND_TOGGLE, .name = "Suppress Global OSDs", .OnChange = ChangePreference,
     .desc = {"Hide global OSDs during this event only.", "Keeps the event's two OSDs independent.", "Defaults Off. This setting is saved."}},
    {.kind = OPTKIND_TOGGLE, .name = "Laser Recovery Cue", .val = 1, .OnChange = ChangeOverlay,
     .desc = {"Yellow for the final two hitstun / shieldstun frames.", "Green on recovery, including reflected lasers.", "Independent of global cues. This setting is saved."}},
    /* The values are LineColorText's, Off then the line colors (jump_lines.h);
     * LabelRows names the CPU's shot. */
    {.kind = OPTKIND_STRING, .name = "CPU Hop Peak Lines", .value_num = TM_TARGETS_LOW_LINE_COUNT,
     .values = LineColorText, .OnChange = ChangePreference,
     .desc = {"Off, or a color for lines where Falco's laser flies",
              "from his hop peaks and his lowest laser, over each",
              "floor. Pick a color apart from your own hop lines'.",
              "Defaults Off. This setting is saved."}},
    /* LineColorText's values again (DrawBubble). */
    {.kind = OPTKIND_STRING, .name = "Powershield Bubble", .value_num = TM_TARGETS_LOW_LINE_COUNT,
     .values = LineColorText, .OnChange = ChangePreference,
     .desc = {"Off, or a color for a dotted circle where a powershield",
              "would reflect if you pressed now, shrinking as your",
              "shield does, then the real one on its two frames.",
              "Defaults Off. This setting is saved."}},
    {.kind = OPTKIND_MENU, .name = "Help", .menu = &help_menu,
     .desc = {"Learn the native reflection window and read both OSDs."}},
    {
        .kind = OPTKIND_FUNC,
        .name = "Exit",
        .desc = {"Return to the Event Select Screen."},
        .OnSelect = Exit,
    },
};

static int PositionInput(GOBJ *menu, EventOption *option, int buttons);
/* A on Falco Position puts Falco back at his spot (ReturnFalco). */
static const EventMenuRowHooks Main_RowHooks = { PositionInput, 0 };

static EventMenu Menu_Main = {
    .on_exit = Exit,
    .name = "Powershield Training",
    .option_num = sizeof(Options_Main) / sizeof(EventOption),
    .options = Options_Main,
    .row_hooks = &Main_RowHooks,
};

static int falco_wait_delay = -1;
static int falco_shoot_delay = -1;
static int falco_fastfall_delay = -1;

static int falco_dash_direction = 0;
static int falco_jump_direction = 0;
static int falco_shoot_direction = 0;
/* This short hop's laser height (laser_height), picked from Min to Max. */
static int falco_height = HEIGHT_VERY_LOW;
/* Its short hop stays put: Platforms mode's lasers from the platform Falco's on. */
static int falco_in_place = 0;

/* Falco's planned hops (see "Planned hops" below): one full hop combo, or a
 * hop from one floor to another with a laser on the way. */
typedef struct HopPlan {
    int full;        /* Hold the jump through jumpsquat. */
    int press;       /* Airborne frame of the first B. */
    int shots;       /* 1 to 3: B again in time loops the laser. */
    int fastfall;    /* Airborne frame of the fastfall, 0 for none. */
    int mash_end;    /* The last airborne frame a B press loops the laser. */
    int dir;         /* Which way the laser goes. */
    int land_frame;  /* Airborne frame it lands on its floor. */
    int land_line;   /* That floor's line. */
    float target_x;  /* Where it lands. */
} HopPlan;
static struct {
    int active, started, air, wait;
    HopPlan plan;
} hop;
/* Laser Pattern's combos for Falco (laser_jumps.h), and each laser_height's
 * short hop laser above the floor, as the short hops shoot it: the heights a
 * hop between floors aims for, above the floor it lands on. */
static LaserCombo combos[COMBO_COUNT];
static float level_heights[HEIGHT_COUNT];
static int combos_ready;

/* Samus's plan, frame to frame. A cycle starts once she can act on the ground
 * or a platform and her fire delay runs out: on a platform she drops through,
 * and on the ground she short hops or, for Platform, hops for the platform
 * above with a rising missile, the platform cancel where one lands her with no
 * lag (PlanRise). Each airtime fires one missile. */
typedef struct SamusPlan {
    int wait;      /* Fire delay frames left; -1 until set. */
    int platform;  /* This cycle hops for the platform above. */
    int full_hop;  /* Holding the jump through jumpsquat. */
    int rising;    /* The rising missile is next, */
    int homing;    /* a homing missile, */
    int rise_press; /* pressed on this airborne think (1 is the first). */
    int attempt;   /* This rise is a platform cancel, until she lands. */
    int missed;    /* The last platform cancel came down on the ground. */
    int air;       /* Airborne thinks this airtime. */
    int fastfall;  /* A drop's fastfall: 1 neutral, 2 flick down, 3 done; 0 none. */
    int dropping;  /* Frames the drop's down input has been held; 0 when not dropping. */
    int fired;     /* This airtime's missile is out. */
    int press;     /* Frames since an unconfirmed press; 0 for none. */
    float target;  /* This airtime's missile height above the floor below. */
} SamusPlan;
static SamusPlan samus;
/* CPU Vulnerability (T11). Event_Think keeps the CPU from reacting to hits
 * (no_reaction_always: it takes the damage, and Training Mode's patch at
 * 0x8006D494 skips the reaction) except on thinks where one of its own shots
 * is coming back at it: a laser or missile item that was its own last think
 * and is someone else's now, which only a reflection does (Item_80269F14
 * hands the item to the reflector). The hit check comes after the think, so
 * the flag this think sets decides this frame's hits. A hit's reaction is
 * the shot's own: Falco's laser has set knockback (PlFc's WDSK 5, 23.4 at any
 * percent, about 9 frames of hitstun), and Samus's super missile's grows with
 * her percent, so the CPU stays at 0% while it's on. Once the hitstun is over
 * (the hitstun flag, which the Damage states' animation proc clears before
 * the think), Falco waits the setting's frames (vuln_delays), then presses
 * down-B, which their IASA (after the think) takes that frame, and holds the
 * shine to the first frame a jump cancels it (its Loop, the shine's 4th
 * frame). On the ground he jumps there into the next cycle's hop, with no
 * wait and no dash. In the air the Loop's IASA takes a double jump
 * (ftCo_800CB870) if he has one left (a hit in the air leaves his jumps as
 * they were; one that lifts him off the ground leaves him his double jump,
 * ftCommon_8007D5D4): he double jumps straight up, lasers on the jump's first
 * frame (turning first if he faces away), fastfalls on his first falling
 * frame and goes back to his cycle once he lands. Without one the air shine
 * falls into the ground Loop, which he jumps out of. Samus waits those
 * frames, then hops as soon as she can, firing nothing more in an airtime she
 * was hit in. */
#define SHOT_SLOTS 16
/* Fox's and Falco's reflector states (ftFx_MS_SpecialLwStart to
 * SpecialAirLwTurn): the ground and air Loops are the ones a jump cancels. */
#define FALCO_SHINE_FIRST 360
#define FALCO_SHINE_LOOP 361
#define FALCO_SHINE_AIR_LOOP 366
#define FALCO_SHINE_LAST 369
/* Thinks the down-B may take to come out before Falco goes back to his cycle. */
#define SHINE_TRIES 60
static const u8 vuln_delays[TM_PS_VULN_COUNT] = { 0, 0, 4, 8 };
static struct {
    GOBJ *shots[SHOT_SLOTS];  /* Its own shots, and its reflected ones, last think. */
    int shot_count;
    int hit;     /* Hit by a reflected shot, until it's back to its cycle. */
    int tries;   /* Falco: thinks since his hitstun ended without a shine. */
    int pressed; /* Falco: the last think pressed down-B. */
    int shined;  /* Falco: his shine came out. */
    int wait;    /* Frames of the delay left. */
    int jump;    /* Falco: this think jumps out of the ground shine. */
    int air;     /* Falco: he pressed the air shine's double jump (once at most). */
    int tilted;  /* Falco: the double jump's turnaround tilt is in. */
    int fired;   /* Falco: the double jump's laser is pressed. */
    int fall;    /* Falco: thinks the fastfall's stick has been held down. */
} vuln;
static int restarting;

typedef struct PowershieldData {
    EventDesc *desc;
    PSReadouts readouts;
} PowershieldData;
typedef char powershield_data_fits[(sizeof(PowershieldData) <= EVENT_DATASIZE) ? 1 : -1];
static PowershieldData *Data(void) { return event_vars->event_gobj->userdata; }
/* Each saved preference's row. Laser Height's range is both height rows, and
 * Falco Position's row holds the saved spot's place in its location's list. */
static const unsigned preference_rows[TM_PS_PREF_COUNT] = {
    OPT_FIRE_SPEED, OPT_FIRE_DELAY_RANDOM_MIN, OPT_FIRE_DELAY_RANDOM_MAX, OPT_HEIGHT_MIN,
    OPT_DIRECTION, OPT_MOVEMENT, OPT_ALLOW_NANA, OPT_OSDS, OPT_SUPPRESS, OPT_OVERLAY,
    OPT_SAMUS_PATTERN, OPT_LASER_PATTERN, OPT_POSITION, OPT_CPU_LINES, OPT_CPU_VULN, OPT_BUBBLE,
};
static int IsSamus(FighterData *ft) { return ft && ft->kind == FTKIND_SAMUS; }
static int CPUIsSamus(void) {
    GOBJ *cpu = Fighter_GetGObj(1);
    return cpu && IsSamus(cpu->userdata);
}
/* The shared powershield observer's calls, to the readouts (powershield_readouts.h). */
static void ApplyCue(void) { PSReadouts_ApplyCue(&Data()->readouts, Options_Main[OPT_OVERLAY].val); }
static void ClearTiming(void) { PSReadouts_Clear(&Data()->readouts, Options_Main[OPT_OVERLAY].val); }
static void LaserContact(FighterData *ft, int kind, int frame, int reason, int damage) {
    PSReadouts_Contact(&Data()->readouts, ft, kind, frame, reason, damage, Options_Main[OPT_OVERLAY].val);
}
static void LaserTiming(FighterData *ft, int phase, int next) {
    PSReadouts_Timing(&Data()->readouts, ft, phase, next, Options_Main[OPT_OVERLAY].val);
}
/* The platforms the stage has: none on Final Destination (or a stage that
 * isn't legal), and no top one on Pokémon Stadium. Fountain's side platforms
 * sink and come back, so they count; where each one is comes from the live
 * stage when Falco goes there. */
static int StageHasPlatform(int side) {
    int stage = Stage_GetExternalID();
    if (!LegalStage() || stage == GRKINDEXT_FD) return 0;
    return side || stage != GRKINDEXT_PSTAD;
}
static int OnPlatformSpot(int code) { return code >= TM_PS_POS_RIGHT_PLAT; }
/* Falco Location's Platforms, where the stage has some. */
static int PlatformMode(void) { return !CPUIsSamus() && OnPlatformSpot(position_code) && StageHasPlatform(1); }
/* The rows that name the CPU's shot, and the ones only one CPU uses. Final
 * Destination has no side platform, so Samus's patterns with one, and Falco's
 * Platforms, are N/A there. Falco Position lists its location's spots, named
 * for the side Direction puts them on. */
static void LabelRows(void) {
    int samus = CPUIsSamus();
    Options_Main[OPT_HEIGHT_MIN].name = samus ? "Min Missile Height" : "Min Laser Height";
    Options_Main[OPT_HEIGHT_MAX].name = samus ? "Max Missile Height" : "Max Laser Height";
    Options_Main[OPT_HEIGHT_MIN].desc[0] = samus ? "The lowest missile height. Each missile picks one" :
        "The lowest laser height. Each laser picks one";
    Options_Main[OPT_HEIGHT_MAX].desc[0] = samus ? "The highest missile height. Each missile picks one" :
        "The highest laser height. Each laser picks one";
    Options_Main[OPT_OVERLAY].name = samus ? "Missile Recovery Cue" : "Laser Recovery Cue";
    Options_Main[OPT_OVERLAY].desc[1] = samus ? "Green on recovery, including reflected missiles." :
        "Green on recovery, including reflected lasers.";
    Options_Main[OPT_OSDS].desc[0] = samus ? "Show Act out of Missile and Powershield side by side." :
        "Show Act out of Laser and Powershield side by side.";
    Options_Main[OPT_STRICT].desc[0] = samus ? "Off: after a powershield, Act out of Missile's color" :
        "Off: after a powershield, Act out of Laser's color";
    Options_Main[OPT_CPU_LINES].desc[0] = samus ? "Off, or a color for lines where Samus's missile flies" :
        "Off, or a color for lines where Falco's laser flies";
    Options_Main[OPT_CPU_LINES].desc[1] = samus ? "from her hop peaks and her lowest missile, over each" :
        "from his hop peaks and his lowest laser, over each";
    Options_Main[OPT_CPU_VULN].desc[0] = samus ? "Your reflected missiles hit Samus and knock her" :
        "Your reflected lasers stun Falco. Once he can act,";
    Options_Main[OPT_CPU_VULN].desc[1] = samus ? "back. Once she can act, she waits this many frames," :
        "he waits this many frames, then shines and jumps";
    Options_Main[OPT_CPU_VULN].desc[2] = samus ? "then goes back to her missiles." :
        "out of it into a laser as soon as he can.";
    Options_Main[OPT_SAMUS_PATTERN].disable = !samus;
    Options_Main[OPT_SAMUS_PATTERN].values = Stage_GetExternalID() == GRKINDEXT_FD ?
        Options_SamusPatternFD : Options_SamusPattern;
    Options_Main[OPT_MOVEMENT].disable = samus;
    Options_Main[OPT_MOVEMENT].desc[1] = samus ? "Falco only: Samus shoots from where she stands." :
        "On Platforms, Approaching and Retreating hop him";
    Options_Main[OPT_MOVEMENT].desc[2] = samus ? 0 : "from platform to platform toward you or away.";
    Options_Main[OPT_LASER_PATTERN].disable = Options_Main[OPT_LOCATION].disable =
        Options_Main[OPT_POSITION].disable = samus;
    Options_Main[OPT_LOCATION].values = StageHasPlatform(1) ? Options_Location : Options_LocationFD;
    int plats = OnPlatformSpot(position_code), mirror = Options_Main[OPT_DIRECTION].val == DIRECTION_LEFT;
    Options_Main[OPT_LOCATION].val = Options_Main[OPT_LOCATION].val_prev = plats;
    EventOption *row = &Options_Main[OPT_POSITION];
    if (plats) {
        row->value_num = countof(plat_codes);
        for (unsigned i = 0; i < countof(plat_codes); ++i)
            position_values[i] = plat_names[!StageHasPlatform(falco_plat_side[i])][mirror][i];
        row->val = row->val_prev = position_code - TM_PS_POS_RIGHT_PLAT;
    } else {
        row->value_num = countof(ground_codes);
        for (unsigned i = 0; i < countof(ground_codes); ++i) {
            position_values[i] = ground_names[mirror][i];
            if (ground_codes[i] == position_code) row->val = row->val_prev = i;
        }
    }
}
/* CPU Hop Peak Lines: the CPU's Hop Peak Lines (jump_lines.h), its short
 * hop's and full hop's alone, with no double jump dots, and its lowest shot's
 * line, all in the row's color: Falco's lasers' and Samus's super missiles',
 * from the live attributes, measured once the CPU is there. They draw over
 * each floor the way yours do, shaded for it, dashed short for the short hop
 * and long for the full hop and dash-dotted for the lowest shot
 * (laser_lines.h's DrawLowestLines), behind the fighters and items
 * (LINES_GX_LINK). */
static JumpLines cpu_lines;
/* The CPU's lowest shot over the floor it's shot from: Falco's lowest laser
 * (LowestLaser), or Samus's lowest super missile, her cannon over TopN with
 * TopN as far under the floor as her ECB's bottom lets her go the frame before
 * it spawns, the last landing that would cancel it (SamusCancels' rule):
 * 9.9186 - 3.2036, 6.715 (scripts/samus_missile.py). */
static float CPULowestShot(FighterData *ft) {
    return IsSamus(ft) ? SAMUS_MISSILE_RISE - samus_ecb_super[SAMUS_SUPER_SPAWN - 1] : LowestLaser(BlasterOf(ft));
}
static void DrawCPULines(GOBJ *gobj, int pass) {
    int value = Options_Main[OPT_CPU_LINES].val;
    GOBJ *cpu = Fighter_GetGObj(1);
    if (pass != LINES_GX_PASS || value <= 0 || value >= TM_TARGETS_LOW_LINE_COUNT || !cpu) return;
    JumpLines_Measure(&cpu_lines, cpu->userdata);
    int colors[2] = {value - 1, value - 1};
    const PeakPattern *patterns[2] = {&PeakShortHop, &PeakFullHop};
    DrawFloorLines(2, cpu_lines.hops, colors, patterns);
    DrawLowestLines(CPULowestShot(cpu->userdata), value - 1);
}
/* Powershield Bubble (T11): a dotted circle around your reflector. A
 * powershield's reflector (ftCo_8009370C) is a bubble on the shield bone (the
 * model's part 0x11) at its center, PlCo's 0.75 of the shield's size, in that
 * bone's space, so it grows and shrinks with the shield. On the ground out of
 * shield, it's where one would be if you pressed now: the shield zeroes the
 * bone's translation (ftCo_800921DC) and a powershield's states play no
 * animation (Ft_MF_SkipAnim), so it's at the bone's parent in the pose you
 * pressed in, and the bone's scale is a hard shield's (a held L or R reads as
 * a full press) at your shield's health: the shield's size times (1 - 0.15) *
 * health / 60 * 0.5 + 0.15 (inlineB0), or for Yoshi the size alone. On the
 * reflect frames it's the live reflector, the fighter's reflect bubble.
 * Hidden in the air (L or R there is an airdodge), in the shield's other
 * states, out of the match, and for another reflector (a shine). Drawn over
 * the fighters and the shield (an effect on MATCHGX_EFFECT at priority 1)
 * from MATCHGX_EFFECT's pass 2, which the match camera draws after them, with
 * no depth test (docs/POWERSHIELD-TRAINING.md, "Powershield Bubble"). */
#define SHIELD_PART 0x11
#define BUBBLE_GX_LINK MATCHGX_EFFECT
#define BUBBLE_GX_PASS 2
#define BUBBLE_MIN_DOTS 8
#define BUBBLE_MAX_DOTS 96
static float JointScale(JOBJ *joint) {
    float (*m)[4] = joint->rotMtx;
    return sqrtf(m[0][0] * m[0][0] + m[1][0] * m[1][0] + m[2][0] * m[2][0]);
}
static int ReflectorCircle(FighterData *ft, Vec3 *center, float *radius) {
    if (!ft->ftData || !ft->ftData->modelLookup || !ft->bones) return 0;
    JOBJ *bone = ft->bones[ft->ftData->modelLookup[SHIELD_PART]].joint;
    if (!bone) return 0;
    if (ft->flags.reflect_enable) {
        if (ft->reflect_bubble.bone != bone) return 0;
        JOBJ_GetWorldPosition(bone, &ft->reflect_bubble.offset, center);
        *radius = ft->reflect_bubble.size_mult * JointScale(bone);
        return 1;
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
    *radius = common->x2a8 * JointScale(body) * ft->attr.initial_shield_size * shield;
    return 1;
}
/* Dots as Double Jump Height's are (PEAK_DOT long, one every PEAK_DOT_EVERY
 * around), each a chord of the circle. */
static void DrawBubble(GOBJ *gobj, int pass) {
    int value = Options_Main[OPT_BUBBLE].val;
    GOBJ *you = Fighter_GetGObj(0);
    Vec3 at;
    float radius;
    if (pass != BUBBLE_GX_PASS || value <= 0 || value >= TM_TARGETS_LOW_LINE_COUNT || !you ||
        !ReflectorCircle(you->userdata, &at, &radius) || !(radius > 0)) return;
    int dots = (int)(2 * (float)M_PI * radius / PEAK_DOT_EVERY + .5f);
    if (dots < BUBBLE_MIN_DOTS) dots = BUBBLE_MIN_DOTS;
    if (dots > BUBBLE_MAX_DOTS) dots = BUBBLE_MAX_DOTS;
    float step = 2 * (float)M_PI / dots, arc = PEAK_DOT / radius;
    if (arc > step / 2) arc = step / 2;
    GXColor c = ShadedColor(value - 1, SHADE_BASE);
    event_vars->GFX_Start(dots * 2, (GFX_Params){.shape = GX_LINES, .size = PEAK_LINE_WIDTH, .no_depth = true});
    for (int i = 0; i < dots; ++i) {
        float a = i * step;
        GFX_AddVtx(at.X + radius * cos(a), at.Y + radius * sin(a), at.Z, c);
        GFX_AddVtx(at.X + radius * cos(a + arc), at.Y + radius * sin(a + arc), at.Z, c);
    }
}
/* Laser Height's saved range for the Min and Max rows. */
static int HeightCode(void) {
    int min = Options_Main[OPT_HEIGHT_MIN].val, max = Options_Main[OPT_HEIGHT_MAX].val;
    for (int code = 0; code < TM_PS_HEIGHT_COUNT; ++code)
        if (height_min[code] == min && height_max[code] == max) return code;
    return TM_PS_HEIGHT_ANY;
}
void Event_Init(GOBJ *event) {
    PowershieldData *data = event->userdata;
    EventDesc *desc = data->desc;
    memset(data, 0, sizeof(*data)); data->desc = desc;
    restarting = combos_ready = 0;
    ClearPlans();
    for (unsigned i = 0; i < TM_PS_PREF_COUNT; ++i) {
        unsigned value = TM_GetSetting(TM_SETTING_POWERSHIELD, i);
        if (i == TM_PS_HEIGHT) {
            if (value >= TM_PS_HEIGHT_COUNT) value = TM_PS_HEIGHT_ANY;
            Options_Main[OPT_HEIGHT_MIN].val = Options_Main[OPT_HEIGHT_MIN].val_prev = height_min[value];
            Options_Main[OPT_HEIGHT_MAX].val = Options_Main[OPT_HEIGHT_MAX].val_prev = height_max[value];
        } else if (i == TM_PS_POSITION) {
            position_code = value < TM_PS_POSITION_COUNT ? value : TM_PS_POS_RIGHT;
        } else {
            EventOption *option = &Options_Main[preference_rows[i]];
            option->val = option->val_prev = value;
        }
    }
    Options_Main[OPT_STRICT].val = Options_Main[OPT_STRICT].val_prev = PSReadouts_Strict();
    if (Options_Main[OPT_FIRE_DELAY_RANDOM_MIN].val > Options_Main[OPT_FIRE_DELAY_RANDOM_MAX].val)
        Options_Main[OPT_FIRE_DELAY_RANDOM_MAX].val = Options_Main[OPT_FIRE_DELAY_RANDOM_MAX].val_prev = Options_Main[OPT_FIRE_DELAY_RANDOM_MIN].val;
    Options_Main[OPT_FIRE_DELAY_RANDOM_MIN].disable = Options_Main[OPT_FIRE_DELAY_RANDOM_MAX].disable =
        Options_Main[OPT_FIRE_SPEED].val != FIRE_SPEED_RANDOM;
    Menu_Main.cursor = Menu_Main.scroll = help_menu.cursor = help_menu.scroll = 0;
    Menu_Characters.cursor = Menu_Characters.scroll = 0;
    StageSwap_Init();
    FighterSwap_Restrict(1, Powershield_CPUKinds, countof(Powershield_CPUKinds));
    FighterSwap_Init();
    FighterSwap_Options[1].desc[2] = "Left/Right: Falco or Samus. X/Y: costume color. A: restart the match.";
    LabelRows();
    event_vars->set_osd_suppression(&Options_Main[OPT_SUPPRESS].val);
    event_vars->set_powershield_observer(LaserContact, LaserTiming, ClearTiming);
    ClearTiming();
    PSReadouts_Create(&data->readouts, CPUIsSamus() ? "Act out of Missile" : "Act out of Laser");
    JumpLines_Reset(&cpu_lines);
    GObj_AddGXLink(GObj_Create(0, 7, 0), DrawCPULines, LINES_GX_LINK, 255);
    GObj_AddGXLink(GObj_Create(0, 7, 0), DrawBubble, BUBBLE_GX_LINK, 255);
}
void Event_Update(void) {
    int paused = ((MenuData *)event_vars->menu_gobj->userdata)->mode == MenuMode_Paused;
    PSReadouts_Update(&Data()->readouts, paused || !Options_Main[OPT_OSDS].val, CPUIsSamus(),
        Options_Main[OPT_STRICT].val);
}
static void ChangePreference(GOBJ *menu, int value) {
    for (unsigned i = 0; i < TM_PS_PREF_COUNT; ++i)
        TM_SetSetting(TM_SETTING_POWERSHIELD, i, i == TM_PS_HEIGHT ? HeightCode() :
            i == TM_PS_POSITION ? position_code : Options_Main[preference_rows[i]].val);
}
static void ChangeOverlay(GOBJ *menu, int value) { ChangePreference(menu, value); ApplyCue(); }
/* Strict Powershield OSD is in the global flags word, shared with Powershield
 * Powershielded Laser, not one of this event's preferences. */
static void ChangeStrict(GOBJ *menu, int value) { PSReadouts_SetStrict(value); }

/* Live stage geometry. */
static float SideScale(int side) {
    float left, right;
    GroundEdges(&left, &right);
    return (side < 0 ? -left : right) / FD_EDGE;
}
static float FloorBelow(float x) {
    Vec3 ground;
    int line;
    return FindSolidGround(x, &ground, &line) ? ground.Y : 0;
}
static int OnPlatform(FighterData *ft) {
    Vec2 a, b;
    int platform;
    return FloorLine(ft->coll_data.ground_index, &a, &b, &platform) && platform;
}
/* A platform over x that a jump reaching `reach` above the floor could land on. */
static int PlatformOver(float x, float margin, float reach, Vec2 *left, Vec2 *right) {
    float floor = FloorBelow(x);
    int fountain = Stage_GetExternalID() == GRKINDEXT_IZUMI;
    for (int i = 0; i < LineCount(); ++i) {
        Vec2 a, b;
        int platform;
        if (!FloorLine(i, &a, &b, &platform) || !platform) continue;
        float y = a.Y > b.Y ? a.Y : b.Y;
        if (fountain && fabs(a.X + b.X) > 20 && y > FOUNTAIN_SIDE_LOWEST) y = FOUNTAIN_SIDE_LOWEST;
        if (x > a.X - margin && x < b.X + margin && y > floor && y - floor < reach) {
            if (left) *left = a;
            if (right) *right = b;
            return 1;
        }
    }
    return 0;
}
/* The nearest spot to x, on its half, with no platform a hop reaching
 * `reach` could land on: outward if there's room, else inward. */
static float FreeSpot(float x, float reach) {
    float left, right;
    GroundEdges(&left, &right);
    for (int tries = 0; tries < 4; ++tries) {
        Vec2 a, b;
        if (!PlatformOver(x, SPOT_MARGIN, reach, &a, &b)) break;
        if (x >= 0) x = b.X + SPOT_MARGIN <= right - SPOT_EDGE ? b.X + SPOT_MARGIN : a.X - SPOT_MARGIN;
        else x = a.X - SPOT_MARGIN >= left + SPOT_EDGE ? a.X - SPOT_MARGIN : b.X + SPOT_MARGIN;
    }
    return x;
}
/* Samus's start on the right half (Direction Right; Reset mirrors it for
 * Left): FD's +60 scaled to the stage, off any platform her short hop could
 * catch. Her Platform and Random patterns stand her under the right side
 * platform instead, when there is one her full hop reaches. */
static float SamusStartX(void) {
    float x = START_X * SideScale(1);
    Vec3 platform;
    int line;
    if (Options_Main[OPT_SAMUS_PATTERN].val != TM_PS_SAMUS_SHORT_HOP && FindPlatform(1, &platform, &line) &&
        platform.Y - FloorBelow(platform.X) < SAMUS_FULL_HOP_REACH)
        return platform.X;
    return FreeSpot(x, SAMUS_SHORT_HOP_REACH);
}
/* A platform on side -1/0/1 that's there now: Fountain's sink into the stage. */
static int LivePlatform(int side, Vec3 *spot, int *line) {
    Vec3 ground;
    int ground_line;
    return FindPlatform(side, spot, line) &&
        (!FindSolidGround(spot->X, &ground, &ground_line) || spot->Y >= ground.Y + SUNK_PLATFORM);
}
/* Falco's start as Direction Right places him (Reset mirrors it for Left):
 * Falco Position's ground spot, FD's x scaled to that side of the stage and
 * kept off any platform his short hop could catch (Right is the old start), or
 * in Platforms mode its platform's middle. A platform that isn't there now
 * (one of Fountain's) gives way to his side's, then the top, then the other.
 * Returns the platform's side, or ON_GROUND. */
#define ON_GROUND 2
static int FalcoSpot(Vec3 *spot, int *line) {
    if (PlatformMode()) {
        int order[] = { falco_plat_side[position_code - TM_PS_POS_RIGHT_PLAT], 1, 0, -1 };
        for (unsigned i = 0; i < countof(order); ++i)
            if (LivePlatform(order[i], spot, line)) return order[i];
    }
    float x = OnPlatformSpot(position_code) ? START_X : falco_ground_x[position_code];
    GroundPoint(FreeSpot(x * SideScale(x < 0 ? -1 : 1), FALCO_SHORT_HOP_REACH), spot, line);
    return ON_GROUND;
}
/* Yours: FD's -60 scaled, or with Falco on a platform the side platform away
 * from him (yours when he's on the top one), since lasers fly flat. */
static void PlayerSpot(int falco_side, Vec3 *spot, int *line) {
    if (falco_side != ON_GROUND && LivePlatform(falco_side ? -falco_side : -1, spot, line)) return;
    GroundPoint(-START_X * SideScale(-1), spot, line);
}
static void PlaceFighter(GOBJ *fighter, Vec3 spot, int line) {
    FighterData *ft = fighter->userdata;
    GroundAt(fighter, spot, line);
    Fighter_EnterWait(fighter);
    Fighter_UpdateCameraBox(fighter);
    CmSubject *subject = ft->camera_subject;
    subject->boundtop_curr = subject->boundtop_proj;
    subject->boundbottom_curr = subject->boundbottom_proj;
    subject->boundleft_curr = subject->boundleft_proj;
    subject->boundright_curr = subject->boundright_proj;
}
/* Standing on the live floor at x, as Low Laser places its fighters: the
 * floor there nearest y, so one put on a platform stays on it (mirrored, or
 * on one of Fountain's that moved). */
static void StandAt(GOBJ *fighter, float x, float y) {
    Vec3 spot = {x, y, 0};
    int line = -1;
    float best = 0;
    for (int i = 0; i < LineCount(); ++i) {
        float at;
        if (!LineY(i, x, &at)) continue;
        if (line < 0 || fabs(at - y) < best) {
            best = fabs(at - y);
            line = i;
            spot.Y = at;
        }
    }
    if (line < 0) GroundPoint(x, &spot, &line);
    PlaceFighter(fighter, spot, line);
}
static void ClearFalco(void) {
    falco_wait_delay = -1;
    falco_shoot_delay = -1;
    falco_fastfall_delay = -1;
    falco_dash_direction = 0;
    falco_jump_direction = 0;
    falco_shoot_direction = 0;
    falco_in_place = 0;
    hop.active = 0;
}
static void ClearRecovery(void) {
    vuln.hit = vuln.tries = vuln.pressed = vuln.shined = vuln.wait = vuln.jump = 0;
    vuln.air = vuln.tilted = vuln.fired = vuln.fall = 0;
}
static void ClearPlans(void) {
    ClearFalco();
    samus = (SamusPlan){ .wait = -1 };
    ClearRecovery();
}
/* Place both fighters as Direction Right has them and keep it as the event's
 * savestate: you on the left facing left, as before, and the CPU facing you. */
static void SaveStart(void) {
    GOBJ *player = Fighter_GetGObj(0), *cpu = Fighter_GetGObj(1);
    FighterData *hmn = player->userdata, *ft = cpu->userdata;
    Vec3 spot, mine;
    int line, my_line, side = ON_GROUND;
    if (IsSamus(ft)) GroundPoint(SamusStartX(), &spot, &line);
    else side = FalcoSpot(&spot, &line);
    PlayerSpot(side, &mine, &my_line);
    hmn->facing_direction = -1;
    PlaceFighter(player, mine, my_line);
    ft->facing_direction = spot.X < mine.X ? 1 : -1;
    PlaceFighter(cpu, spot, line);
    Match_CorrectCamera();
    event_vars->Savestate_Save_v1(event_vars->savestate, Savestate_Silent);
}
/* A new start: Samus Pattern, Falco Location and Falco Position move both of
 * you to it. */
static void MoveToStart(void) {
    event_vars->Savestate_Load_v1(event_vars->savestate, Savestate_Silent);
    SaveStart();
    Reset();
}
static void ChangeSamusPattern(GOBJ *menu, int value) {
    ChangePreference(menu, value);
    /* Platform stands her under a platform and Short Hop away from one. */
    MoveToStart();
}
/* Falco back at his spot, mirrored for Direction Left as Reset puts him,
 * with you left where you are: A on Falco Position. */
static void ReturnFalco(void) {
    GOBJ *cpu = Fighter_GetGObj(1), *player = Fighter_GetGObj(0);
    if (!cpu || !player || CPUIsSamus()) return;
    FighterData *ft = cpu->userdata, *hmn = player->userdata;
    Vec3 spot;
    int line;
    FalcoSpot(&spot, &line);
    ClearFalco();
    StandAt(cpu, Options_Main[OPT_DIRECTION].val == DIRECTION_LEFT ? -spot.X : spot.X, spot.Y);
    ft->facing_direction = hmn->phys.pos.X < ft->phys.pos.X ? -1 : 1;
}
static int PositionInput(GOBJ *menu, EventOption *option, int buttons) {
    if (option != &Options_Main[OPT_POSITION] || !(buttons & HSD_BUTTON_A)) return 0;
    ReturnFalco();
    SFX_PlayCommon(1);
    return 1;
}
static void ChangeLocation(GOBJ *menu, int value) {
    if (value == OnPlatformSpot(position_code)) return;
    position_code = value ? TM_PS_POS_RIGHT_PLAT : TM_PS_POS_RIGHT;
    LabelRows();
    ChangePreference(menu, value);
    MoveToStart();
}
static void ChangePosition(GOBJ *menu, int value) {
    EventOption *row = &Options_Main[OPT_POSITION];
    if (OnPlatformSpot(position_code)) {
        /* Skip a platform the stage doesn't have, the way you were going. */
        int step = value > row->val_prev ? 1 : -1, any = 0, count = countof(plat_codes);
        for (int i = 0; i < count; ++i) any |= StageHasPlatform(falco_plat_side[i]);
        while (any && value >= 0 && value < count && !StageHasPlatform(falco_plat_side[value])) value += step;
        if (value < 0 || value >= count) value = row->val_prev;
        position_code = plat_codes[value];
    } else {
        position_code = ground_codes[value];
    }
    LabelRows();
    ChangePreference(menu, value);
    MoveToStart();
}
static void ChangeHeightMin(GOBJ *menu, int value) {
    EventOption *max = &Options_Main[OPT_HEIGHT_MAX];
    if (max->val < value) max->val = max->val_prev = value;
    ChangePreference(menu, value);
}
static void ChangeHeightMax(GOBJ *menu, int value) {
    EventOption *min = &Options_Main[OPT_HEIGHT_MIN];
    if (min->val > value) min->val = min->val_prev = value;
    ChangePreference(menu, value);
}
/* A laser's height from Min to Max, both included. A save with them the
 * other way still picks between them. */
static int PickHeight(void) {
    int min = Options_Main[OPT_HEIGHT_MIN].val, max = Options_Main[OPT_HEIGHT_MAX].val;
    if (min > max) { int swap = min; min = max; max = swap; }
    return min == max ? min : min + HSD_Randi(max - min + 1);
}

/* Planned hops ---------------------------------------------------------------
 *
 * Laser Pattern's full hop combos, and in Platforms mode Falco's hops between
 * floors, are planned before he jumps: the hop is walked frame by frame from
 * his live attributes over the live floors, the way the game moves him, and
 * only one that lands where it should with every shot out first is used.
 * Up and down it's Target Practice's walk (Jump in laser_jumps.h). Sideways,
 * the stick as he leaves the ground adds its share of jump_h_initial_velocity
 * to his speed, capped at jump_h_max_velocity (ftCo_800CB110), and every
 * airborne frame after the first drifts (ftCommon_CalcSelfAccel_DriftFrom:
 * stick * aerial_drift_stick_mult plus aerial_drift_base, toward stick *
 * aerial_drift_max; with the stick let go, aerial_friction slows him), in the
 * laser too, since its physics, ft_80084DB0, is the jump's. He steers toward
 * his landing spot every frame (HopStick), the same way in the walk and in the
 * game, so he corrects whatever the walk misses. A laser takes three frames
 * to turn him: the stick neutral, tilted toward you (aerial neutral B turns
 * to a fresh tilt, ftCo_SpecialAir_CheckInput), then B with it neutral, as the
 * short hops do. B again while it plays loops it (ftFox_SpecialN_CheckLoopInput):
 * Start is 5 frames and each loop 16, and a loop decides at its end whether
 * another follows, so a combo presses B every other frame until its last
 * shot's loop starts. Like the short hops, every input is a raw CPU input.
 * The think (priority 3) runs before the fighters' input proc, which takes
 * the same priority but a later p_link (the event's GObj is 7, fighters 8),
 * so the game reads it this frame, and after their animation proc
 * (priority 1), so the think sees jumpsquat's last frame already in the air
 * (ftCo_KneeBend_Anim) before that airborne frame's physics: the hop's Nth
 * airborne think writes airborne frame N's input. */
#define HOP_PRESS_MIN 4      /* Neutral, then the tilt, then B: two airborne frames before B. */
#define HOP_TILT 80          /* The turnaround tilt, the short hops' 80. */
#define STEER_SLACK .03f     /* Drift speed within this of what's needed is left alone. */
#define LAND_INSET 8.f       /* A landing spot keeps this far from its floor's ends. */
#define COMBO_EDGE 8.f       /* A combo's landing keeps this far inside the main floor's ends, */
#define COMBO_GAP 15.f       /* and coming toward you, this far short of you. */
#define HOP_TIMEOUT (JUMP_FRAMES + 30)
#define HOP_START_LIMIT 10   /* Thinks the jump may take to start before the hop is dropped. */
#define LASER_START 5        /* The aerial laser's Start, before its first loop. */
#define HOP_FLOORS 64
#define PLATFORM_MARGIN 3.f  /* See HopLandY. */
enum { INTENT_IN_PLACE, INTENT_APPROACH, INTENT_RETREAT };

typedef struct HopFloor { Vec2 a, b; int line, platform; } HopFloor;
static HopFloor hop_floors[HOP_FLOORS];
static int hop_floor_count;
static void CollectFloors(void) {
    hop_floor_count = 0;
    for (int i = 0; i < LineCount() && hop_floor_count < HOP_FLOORS; ++i) {
        HopFloor *f = &hop_floors[hop_floor_count];
        if (FloorLine(i, &f->a, &f->b, &f->platform)) {
            f->line = i;
            ++hop_floor_count;
        }
    }
}
static const HopFloor *FloorOf(int line) {
    for (int i = 0; i < hop_floor_count; ++i)
        if (hop_floors[i].line == line) return &hop_floors[i];
    return 0;
}
static int HopFloorY(const HopFloor *f, float x, float *y) {
    if (x < f->a.X || x > f->b.X) return 0;
    *y = f->a.Y + (f->b.Y - f->a.Y) * (x - f->a.X) / (f->b.X - f->a.X);
    return 1;
}
/* The same, but a platform counts PLATFORM_MARGIN wider each way: a walk that
 * only just misses one, or only just lands on it, isn't safe in the game. */
static int HopLandY(const HopFloor *f, float x, float *y) {
    float margin = f->platform ? PLATFORM_MARGIN : 0;
    if (x < f->a.X - margin || x > f->b.X + margin) return 0;
    *y = f->a.Y + (f->b.Y - f->a.Y) * (x - f->a.X) / (f->b.X - f->a.X);
    return 1;
}
/* One airborne frame's drift from speed vx with the stick at `stick`. */
static float DriftStep(FighterData *ft, float vx, float stick) {
    float friction = ft->attr.aerial_friction;
    if (stick == 0) {
        if (fabs(vx) <= friction) return 0;
        return vx > 0 ? vx - friction : vx + friction;
    }
    float accel = stick * ft->attr.aerial_drift_stick_mult +
        (stick > 0 ? ft->attr.aerial_drift_base : -ft->attr.aerial_drift_base);
    float target = stick * ft->attr.aerial_drift_max;
    if (vx * accel >= 0) {
        if (accel > 0 && vx + accel > target) {
            accel = -friction;
            if (vx + accel < target) accel = target - vx;
        } else if (accel < 0 && vx + accel < target) {
            accel = friction;
            if (vx + accel > target) accel = target - vx;
        }
    }
    return vx + accel;
}
/* The stick toward the landing spot: all the way while the speed it needs is
 * more than he has, let go once it isn't. */
static float SteerToward(float x, float vx, float target, int frames) {
    float want = (target - x) / (frames > 0 ? frames : 1);
    return want > vx + STEER_SLACK ? 1 : want < vx - STEER_SLACK ? -1 : 0;
}
static float TakeoffStick(const HopPlan *plan, float x) { return SteerToward(x, 0, plan->target_x, plan->land_frame); }
/* The stick on airborne frame `frame`, from where he ended the frame before. */
static float HopStick(const HopPlan *plan, int frame, float x, float vx) {
    if (plan->fastfall && frame == plan->fastfall) return 0;
    if (frame == plan->press - 2 || frame == plan->press) return 0;
    if (frame == plan->press - 1) return plan->dir * (HOP_TILT / 127.f);
    return SteerToward(x, vx, plan->target_x, plan->land_frame - frame + 1);
}
/* The airborne frame a walk from height y0 lands on a floor at dest_y, his
 * ECB's bottom crossing it on the way down. 0 if it never does. */
static int LandingFrame(const float *y, float y0, float dest_y) {
    float ecb = Blasters[1].ecb_bottom;
    for (int t = 1; t < JUMP_FRAMES; ++t)
        if (y[t] < y[t - 1] && y0 + y[t] + ecb < dest_y && y0 + y[t - 1] + ecb >= dest_y) return t;
    return 0;
}
typedef struct HopResult { int line, frame, fired; float x, y, shot_y[MAX_SHOTS]; } HopResult;
/* Walk a hop from x, y0, at ground speed vx (self_vel_ground, ftCo's
 * gr_vel): where it lands and each shot's height. Jumpsquat slides on the
 * ground's friction (ft_80084F3C, doubled above walk speed), and the jump
 * keeps that speed. A shot fires before its frame's physics, from where he
 * ended the frame before, so one on the frame he lands is out. */
static int SimulateHop(FighterData *ft, const HopPlan *plan, float x, float y0, float vx, HopResult *out) {
    const Blaster *b = &Blasters[1];
    float y[JUMP_FRAMES], cap = ft->attr.jump_h_max_velocity;
    for (int i = 0; i < (int)ft->attr.jump_startup_time; ++i) {
        float brake = ft->attr.ground_friction * (fabs(vx) > ft->attr.walk_maximum_velocity ? 2 : 1);
        vx = fabs(vx) <= brake ? 0 : vx > 0 ? vx - brake : vx + brake;
        x += vx;
    }
    Jump(ft, plan->full ? ft->attr.jump_v_initial_velocity : ft->attr.hop_v_initial_velocity, plan->press, plan->fastfall, y);
    vx = vx * ft->attr.ground_to_air_jump_momentum_multiplier + TakeoffStick(plan, x) * ft->attr.jump_h_initial_velocity;
    if (vx > cap) vx = cap;
    if (vx < -cap) vx = -cap;
    out->fired = 0;
    for (int t = 1; t < JUMP_FRAMES; ++t) {
        for (int k = 0; k < plan->shots; ++k)
            if (plan->press && t == plan->press + b->delay + k * b->loop) out->shot_y[out->fired++] = y0 + y[t - 1] + b->air;
        if (t > 1) vx = DriftStep(ft, vx, HopStick(plan, t, x, vx));
        x += vx;
        if (y[t] >= y[t - 1]) continue;
        float before = y0 + y[t - 1] + b->ecb_bottom, after = y0 + y[t] + b->ecb_bottom, hit_y = 0;
        const HopFloor *hit = 0;
        for (int i = 0; i < hop_floor_count; ++i) {
            float at;
            if (HopLandY(&hop_floors[i], x, &at) && before >= at && after < at && (!hit || at > hit_y)) {
                hit = &hop_floors[i];
                hit_y = at;
            }
        }
        if (hit) {
            out->line = hit->line; out->frame = t; out->x = x; out->y = hit_y;
            return 1;
        }
    }
    return 0;
}
/* A short hop or full hop from Falco's floor to line dest_line at dest_x,
 * with one laser on the way at `height` above that floor, or as near it as
 * the hop allows: the press whose shot, still before landing, comes nearest.
 * Each landing that far from dest_x counts half as much again, and a short hop
 * wins unless the full hop comes out 2 better. */
static int PlanMove(FighterData *ft, int dest_line, float dest_x, float height, int dir, HopPlan *out) {
    const Blaster *b = &Blasters[1];
    const HopFloor *dest = FloorOf(dest_line);
    float dest_y, best = 0, y0 = ft->phys.pos.Y;
    int found = 0;
    if (!dest || !HopFloorY(dest, dest_x, &dest_y)) return 0;
    for (int full = 0; full < 2; ++full) {
        float y[JUMP_FRAMES], off = 0;
        Jump(ft, full ? ft->attr.jump_v_initial_velocity : ft->attr.hop_v_initial_velocity, HOP_PRESS_MIN, 0, y);
        HopPlan plan = { .full = full, .shots = 1, .dir = dir, .land_line = dest_line, .target_x = dest_x };
        plan.land_frame = LandingFrame(y, y0, dest_y);
        for (int press = HOP_PRESS_MIN; plan.land_frame && press + b->delay <= plan.land_frame; ++press) {
            float miss = fabs(y0 + y[press + b->delay - 1] + b->air - dest_y - height);
            if (!plan.press || miss < off) {
                plan.press = press;
                off = miss;
            }
        }
        if (!plan.press) continue;
        plan.mash_end = plan.press;
        HopResult result;
        if (!SimulateHop(ft, &plan, ft->phys.pos.X, y0, ft->phys.self_vel_ground.X, &result) ||
            result.line != dest_line || result.fired < 1) continue;
        float score = off + fabs(result.x - dest_x) * .5f + full * 2;
        if (!found || score < best) {
            *out = plan;
            best = score;
            found = 1;
        }
    }
    return found;
}
/* A full hop combo that lands back on Falco's floor (on the ground, any floor
 * but a platform) with all its shots out, drifting toward you (never past
 * you), away or staying, as `intent` says, as near that as works: from under
 * a platform a full hop has to drift out before it comes down, or it lands
 * there. */
static int PlanCombo(FighterData *ft, int combo, int intent, int dir, int ground, float player_x, HopPlan *out) {
    static const s8 drifts[3][9] = {
        { 0, 8, -8, 16, -16, 24, -24, 32, -32 },
        { 30, 22, 13, 6, 0, -8, -16, -24, -32 },
        { -30, -22, -13, -6, 0, 8, 16, 24, 32 },
    };
    LaserCombo *c = &combos[combo];
    const HopFloor *from = FloorOf(ft->coll_data.ground_index);
    float x = ft->phys.pos.X, y0 = ft->phys.pos.Y, low, high, y[JUMP_FRAMES];
    if (ground || !from) {
        GroundEdges(&low, &high);
        low += COMBO_EDGE;
        high -= COMBO_EDGE;
    } else {
        low = from->a.X + LAND_INSET;
        high = from->b.X - LAND_INSET;
    }
    Jump(ft, ft->attr.jump_v_initial_velocity, c->press, c->fastfall, y);
    HopPlan plan = { .full = 1, .press = c->press, .shots = c->shots, .fastfall = c->fastfall, .dir = dir };
    plan.mash_end = c->shots > 1 ? c->press + LASER_START - 1 + Blasters[1].loop * (c->shots - 1) : c->press;
    plan.land_frame = LandingFrame(y, y0, y0);
    if (!c->shots || !plan.land_frame) return 0;
    /* Coming toward you stops short of you rather than crossing. */
    if (intent == INTENT_APPROACH) {
        float stop = player_x - dir * COMBO_GAP;
        if ((stop - x) * dir < 0) stop = x;
        if (dir > 0 && stop < high) high = stop > low ? stop : low;
        if (dir < 0 && stop > low) low = stop < high ? stop : high;
    }
    for (int i = 0; i < 9; ++i) {
        float target = x + drifts[intent][i] * dir;
        plan.target_x = target < low ? low : target > high ? high : target;
        HopResult result;
        if (!SimulateHop(ft, &plan, x, y0, ft->phys.self_vel_ground.X, &result) || result.fired < c->shots) continue;
        const HopFloor *at = FloorOf(result.line);
        if (ground ? !at || at->platform : result.line != ft->coll_data.ground_index) continue;
        plan.land_line = result.line;
        *out = plan;
        return 1;
    }
    return 0;
}
/* This cycle's combo for Laser Pattern, or -1 for a short hop laser. */
static int PickCombo(void) {
    int pattern = Options_Main[OPT_LASER_PATTERN].val, fits[COMBO_COUNT], count = 0;
    if (pattern <= TM_PS_LASER_SHORT_HOP || pattern >= TM_PS_LASER_PATTERN_COUNT) return -1;
    if (pattern <= TM_PS_LASER_HIGH_LOW) {
        int combo = pattern - TM_PS_LASER_HI_HI_LOW;
        return combos[combo].shots ? combo : -1;
    }
    for (int combo = 0; combo < COMBO_COUNT; ++combo)
        if (combos[combo].shots) fits[count++] = combo;
    if (!count || (pattern == TM_PS_LASER_RANDOM && !HSD_Randi(2))) return -1;
    return fits[count > 1 ? HSD_Randi(count) : 0];
}
/* Stay, come toward you or go away, at Movement's odds (the short hops'
 * table, its full and slight moves together). */
static int PickIntent(void) {
    static const u8 odds[][3] = { {1, 0, 0}, {4, 6, 4}, {2, 7, 2}, {4, 2, 6} };
    const u8 *o = odds[Options_Main[OPT_MOVEMENT].val];
    int total = o[0] + o[1] + o[2];
    if (o[0] == total) return INTENT_IN_PLACE;
    int pick = HSD_Randi(total);
    return pick < o[0] ? INTENT_IN_PLACE : pick < o[0] + o[1] ? INTENT_APPROACH : INTENT_RETREAT;
}
/* A Platforms hop's platform: for Approaching the one nearest you, for
 * Retreating the farthest (sideways, plus half the height between), or
 * Falco's own. Off a platform, staying picks the one nearest him. */
static int PickPlatform(int intent, FighterData *player, FighterData *ft, int *line, Vec3 *spot) {
    int found = 0;
    float best = 0;
    for (int side = -1; side <= 1; ++side) {
        Vec3 at;
        int at_line;
        if (!LivePlatform(side, &at, &at_line)) continue;
        if (intent == INTENT_IN_PLACE && at_line == ft->coll_data.ground_index) {
            *line = at_line; *spot = at;
            return 1;
        }
        FighterData *from = intent == INTENT_IN_PLACE ? ft : player;
        float score = fabs(at.X - from->phys.pos.X) + .5f * fabs(at.Y - from->phys.pos.Y);
        if (intent == INTENT_RETREAT) score = -score;
        if (!found || score < best) {
            *line = at_line; *spot = at;
            best = score;
            found = 1;
        }
    }
    return found;
}
/* x kept LAND_INSET inside floor `line`'s ends. */
static float InsideFloor(int line, float x) {
    const HopFloor *f = FloorOf(line);
    if (!f) return x;
    float low = f->a.X + LAND_INSET, high = f->b.X - LAND_INSET;
    return x < low ? low : x > high ? high : x;
}
/* Where on a platform to land: the nearest spot to Falco, or on your
 * platform PLAYER_GAP short of you on his side (past you if there's no room). */
#define PLAYER_GAP 6.f
static float LandingSpot(int line, FighterData *ft, FighterData *player) {
    float x = ft->phys.pos.X;
    if (player->coll_data.ground_index == line && player->phys.air_state == 0 && FloorOf(line)) {
        float side = x < player->phys.pos.X ? -1 : 1;
        x = player->phys.pos.X + side * PLAYER_GAP;
        if (InsideFloor(line, x) != x) x = player->phys.pos.X - side * PLAYER_GAP;
    }
    return InsideFloor(line, x);
}
/* A hop to the ground as far toward `toward` as one reaches: down off his
 * platform, or along the ground, on the way to a platform too far for one
 * hop (Pokémon Stadium's), or back to the ground in Ground mode. A spot under
 * his own platform can't be reached from it: he'd land on it. */
#define GROUND_STEP 8.f
static int PlanToGround(FighterData *ft, float toward, float height, int dir, HopPlan *plan) {
    float left, right, x = ft->phys.pos.X, step = x < toward ? -GROUND_STEP : GROUND_STEP;
    Vec3 ground;
    int line;
    GroundEdges(&left, &right);
    for (float at = toward; (at - x) * step <= 0; at += step)
        if (at > left + COMBO_EDGE && at < right - COMBO_EDGE && FindSolidGround(at, &ground, &line) &&
            PlanMove(ft, line, at, height, dir, plan)) return 1;
    return 0;
}
static int StartHop(const HopPlan *plan) {
    hop.plan = *plan;
    hop.active = 1;
    hop.started = hop.air = hop.wait = 0;
    return 1;
}
/* This cycle's planned hop, if it has one: a combo, or in Platforms mode a
 * hop to the platform Movement picks (or toward it by the top platform, or
 * on Pokémon Stadium the ground) and a combo where he is. Otherwise the short
 * hop lasers take the cycle, staying put on a platform. Ground mode with a
 * short hop Laser Pattern draws nothing here, so it plays as it always has. */
static int StartPlannedHop(FighterData *player, FighterData *ft) {
    falco_in_place = 0;
    if (!combos_ready) return 0;
    int combo = PickCombo(), platforms = PlatformMode(), on_platform = OnPlatform(ft);
    if (combo < 0 && !platforms && !on_platform) return 0;
    CollectFloors();
    int dir = player->phys.pos.X < ft->phys.pos.X ? -1 : 1, here = ft->coll_data.ground_index, line;
    int intent = platforms || combo >= 0 ? PickIntent() : INTENT_IN_PLACE;
    float height = level_heights[PickHeight()];
    HopPlan plan;
    Vec3 spot;
    if (platforms) {
        if (PickPlatform(intent, player, ft, &line, &spot) && line != here) {
            if (PlanMove(ft, line, LandingSpot(line, ft, player), height, dir, &plan)) return StartHop(&plan);
            Vec3 top;
            int top_line;
            if (LivePlatform(0, &top, &top_line) && top_line != here &&
                PlanMove(ft, top_line, LandingSpot(top_line, ft, player), height, dir, &plan)) return StartHop(&plan);
            if (PlanToGround(ft, spot.X, height, dir, &plan)) return StartHop(&plan);
        }
        /* Off the platforms, back up onto whichever one a hop reaches. */
        for (int side = -1; side <= 1 && !on_platform; ++side)
            if (LivePlatform(side, &spot, &line) && PlanMove(ft, line, LandingSpot(line, ft, player), height, dir, &plan))
                return StartHop(&plan);
        if (combo >= 0 && on_platform && PlanCombo(ft, combo, INTENT_IN_PLACE, dir, 0, player->phys.pos.X, &plan)) return StartHop(&plan);
        /* Each short hop in place drifts a little with the laser's turn: near
         * an end, a hop back to the middle. */
        const HopFloor *at = on_platform ? FloorOf(here) : 0;
        if (at && InsideFloor(here, ft->phys.pos.X) != ft->phys.pos.X &&
            PlanMove(ft, here, (at->a.X + at->b.X) * .5f, height, dir, &plan)) return StartHop(&plan);
        falco_in_place = on_platform;
        return 0;
    }
    /* Ground: back down off a platform first (a combo never lands on one, but
     * a short hop can reach Fountain's side ones when they're low), then the
     * combo. */
    if (on_platform) {
        const HopFloor *from = FloorOf(here);
        float off = !from ? ft->phys.pos.X : ft->phys.pos.X < (from->a.X + from->b.X) * .5f ?
            from->a.X - 2 * LAND_INSET : from->b.X + 2 * LAND_INSET;
        if (from && PlanToGround(ft, off, height, dir, &plan)) return StartHop(&plan);
        falco_in_place = 1;
        return 0;
    }
    return combo >= 0 && PlanCombo(ft, combo, intent, dir, 1, player->phys.pos.X, &plan) ? StartHop(&plan) : 0;
}
static int GroundActionable(FighterData *ft) {
    return ft->state_id == ASID_WAIT || (ft->state_id == ASID_LANDING && ft->TM.state_frame > 4);
}
/* The game's fastfall check (ftCommon_CheckFallFast) takes a stick held down
 * while its tilt timer is under PlCo 0x8C (4): this many frames from the flick.
 * The plan's frame is one the walk has him falling on, so it takes there; the
 * hold is in case the game's speed is a hair off the walk's, so it still takes
 * a frame or so late instead of never. A held stick does nothing once it has. */
#define FASTFALL_HOLD 4
/* The hop's inputs this think, which the game reads on this airborne frame. */
static void RunHop(FighterData *player, FighterData *ft) {
    HopPlan *plan = &hop.plan;
    if (ft->phys.air_state != 1) {
        if (hop.air) {  /* Landed: the cycle's over. */
            hop.active = 0;
            return;
        }
        if (ft->state_id == ASID_KNEEBEND) {
            if (plan->full) ft->cpu.held |= PAD_BUTTON_Y;
            ft->cpu.lstickX = 127 * TakeoffStick(plan, ft->phys.pos.X);
        } else if (!hop.started && (GroundActionable(ft) || vuln.jump)) {
            ft->cpu.held |= PAD_BUTTON_Y;
            hop.started = 1;
        } else if (++hop.wait > HOP_START_LIMIT) {
            hop.active = 0;
        }
        return;
    }
    if (++hop.air > HOP_TIMEOUT) {
        hop.active = 0;
        return;
    }
    int frame = hop.air;
    if (frame == plan->press - 1) plan->dir = player->phys.pos.X < ft->phys.pos.X ? -1 : 1;
    float stick = HopStick(plan, frame, ft->phys.pos.X, ft->phys.self_vel.X);
    ft->cpu.lstickX = frame == plan->press - 1 ? HOP_TILT * plan->dir : 127 * stick;
    if (frame == plan->press || (frame > plan->press && frame <= plan->mash_end && !((frame - plan->press) & 1)))
        ft->cpu.held |= PAD_BUTTON_B;
    if (plan->fastfall && frame >= plan->fastfall && frame < plan->fastfall + FASTFALL_HOLD) ft->cpu.lstickY = -127;
}
/* Laser Pattern's combos and each height's short hop laser, from Falco's
 * live attributes: the fastfall the short hop's falling thinks reach, as
 * FalcoThink counts them. */
static void PrepareFalco(FighterData *ft) {
    const Blaster *b = &Blasters[1];
    FullHopCombos(ft, b, combos);
    for (int level = 0; level < HEIGHT_COUNT; ++level) {
        int press = falco_shoot_delays[level] + 1, fastfall = 0, falls = falco_fastfall_delays[level];
        float y[JUMP_FRAMES];
        Jump(ft, ft->attr.hop_v_initial_velocity, press, 0, y);
        for (int t = 1; t < JUMP_FRAMES - 1; ++t) {
            if (y[t] > y[t - 1]) continue;
            if (falls > 0) --falls;
            if (!falls) {
                fastfall = t + 1;
                break;
            }
        }
        Jump(ft, ft->attr.hop_v_initial_velocity, press, fastfall, y);
        level_heights[level] = y[press + b->delay - 1] + b->air;
    }
    combos_ready = 1;
}

/* Falco's lasers. Distances that keep him on the stage scale like START_X.
 * A planned hop (above) takes over the cycle it's picked for. */
static void FalcoThink(FighterData *player_data, FighterData *falco_data) {
    if (hop.active) {
        RunHop(player_data, falco_data);
        return;
    }
    int state = falco_data->state_id;
    int state_frame = falco_data->TM.state_frame;

    /* Out of the recovery shine (CPU Vulnerability), the cycle starts now:
     * its delay came before the shine. */
    bool ground_actionable = (state == ASID_LANDING && state_frame > 4) || state == ASID_WAIT || vuln.jump;
    if (vuln.jump) falco_wait_delay = 0;
    bool in_turn = state == ASID_TURN;
    bool in_dash = state == ASID_DASH;
    bool in_jumpsquat = state == ASID_KNEEBEND;
    bool air_actionable = state == ASID_JUMPF || state == ASID_JUMPB || (state == ASID_KNEEBEND && state_frame == 5);
    bool can_fastfall = falco_data->phys.air_state == 1 && falco_data->phys.self_vel.Y <= 0.f;

    if (ground_actionable && falco_wait_delay > 0)
        falco_wait_delay--;

    if (air_actionable && falco_shoot_delay > 0)
        falco_shoot_delay--;

    if (can_fastfall && falco_fastfall_delay > 0)
        falco_fastfall_delay--;


    if (ground_actionable && falco_wait_delay == -1) {
        // set wait timer

        int delay_option = Options_Main[OPT_FIRE_SPEED].val;

        if (delay_option == FIRE_SPEED_RANDOM)
            falco_wait_delay = GetRandomLaserDelay();
        else if (delay_option == FIRE_SPEED_SLOW)
            falco_wait_delay = 20;
        else if (delay_option == FIRE_SPEED_MEDIUM)
            falco_wait_delay = 10;
        else if (delay_option == FIRE_SPEED_FAST)
            falco_wait_delay = 0;
    }

    if (ground_actionable && falco_wait_delay == 0) {
        // choose shoot type: a planned hop, a short hop staying on his platform, or the short hops' moves
        if (falco_shoot_direction == 0 && StartPlannedHop(player_data, falco_data)) {
            falco_wait_delay = -1;
            RunHop(player_data, falco_data);
            return;
        }
        /* A short hop in place, as on a platform, out of the shine, which can't dash. */
        if (falco_shoot_direction == 0 && (falco_in_place || vuln.jump)) {
            falco_shoot_direction = falco_data->phys.pos.X < player_data->phys.pos.X ? 1 : -1;
            falco_dash_direction = 0;
            falco_jump_direction = 0;
        }
        if (falco_shoot_direction == 0) {
            float falco_x = falco_data->phys.pos.X;
            float player_x = player_data->phys.pos.X;
            float left_x = -LEDGE_X * SideScale(-1), right_x = LEDGE_X * SideScale(1);

            float approaching_dir = player_x < falco_x ? -1.f : 1.f;
            float retreating_dir = -approaching_dir;
            #define ON_STAGE(x) ((x) > left_x && (x) < right_x)
            bool can_in_place = true;
            bool can_full_approach = ON_STAGE(falco_x + FULL_FALCO_SHORTHOP_DISTANCE*approaching_dir);
            bool can_slight_approach = ON_STAGE(falco_x + SLIGHT_FALCO_SHORTHOP_DISTANCE*approaching_dir);
            bool can_full_retreat = ON_STAGE(falco_x + FULL_FALCO_SHORTHOP_DISTANCE*retreating_dir);
            bool can_slight_retreat = ON_STAGE(falco_x + SLIGHT_FALCO_SHORTHOP_DISTANCE*retreating_dir);
            #undef ON_STAGE

            typedef struct {
                int in_place_odds;
                int full_approaching_odds;
                int slight_approaching_odds;
                int full_retreating_odds;
                int slight_retreating_odds;
            } ShootOdds;

            static ShootOdds odds_table[] = {
                { 1, 0, 0, 0, 0 }, // MOVEMENT_IN_PLACE
                { 4, 3, 3, 1, 3 }, // MOVEMENT_RANDOM
                { 2, 4, 3, 0, 2 }, // MOVEMENT_APPROACHING
                { 4, 0, 2, 2, 4 }, // MOVEMENT_RETREATING
            };

            int movement = Options_Main[OPT_MOVEMENT].val;
            ShootOdds *odds = &odds_table[movement];

            int odds_total = 0;
            if (can_in_place) odds_total += odds->in_place_odds;
            if (can_full_approach) odds_total += odds->full_approaching_odds;
            if (can_slight_approach) odds_total += odds->slight_approaching_odds;
            if (can_full_retreat) odds_total += odds->full_retreating_odds;
            if (can_slight_retreat) odds_total += odds->slight_retreating_odds;

            int dir_to_player = falco_data->phys.pos.X < player_data->phys.pos.X ? 1 : -1;

            int rng = HSD_Randi(odds_total);
            if (can_in_place && (rng -= odds->in_place_odds) < 0) {
                falco_shoot_direction = dir_to_player;
                falco_dash_direction = 0;
                falco_jump_direction = 0;
            }
            else if (can_full_approach && (rng -= odds->full_approaching_odds) < 0) {
                if (fabs(falco_data->phys.pos.X - player_data->phys.pos.X) > FULL_FALCO_SHORTHOP_DISTANCE) {
                    falco_shoot_direction = dir_to_player;
                } else {
                    falco_shoot_direction = -dir_to_player;
                }
                falco_dash_direction = dir_to_player;
                falco_jump_direction = dir_to_player;
            }
            else if (can_slight_approach && (rng -= odds->slight_approaching_odds) < 0) {
                if (fabs(falco_data->phys.pos.X - player_data->phys.pos.X) > SLIGHT_FALCO_SHORTHOP_DISTANCE) {
                    falco_shoot_direction = dir_to_player;
                } else {
                    falco_shoot_direction = -dir_to_player;
                }
                falco_dash_direction = dir_to_player;
                falco_jump_direction = 0;
            }
            else if (can_full_retreat && (rng -= odds->full_retreating_odds) < 0) {
                falco_shoot_direction = dir_to_player;
                falco_dash_direction = -dir_to_player;
                falco_jump_direction = -dir_to_player;
            }
            else if (can_slight_retreat && (rng -= odds->slight_retreating_odds) < 0) {
                falco_shoot_direction = dir_to_player;
                falco_dash_direction = -dir_to_player;
                falco_jump_direction = 0;
            }
            else {
                assert("no shoot type available!");
            }
        }

        // start movement
        falco_wait_delay = -1;

        if (falco_dash_direction == 0 || state == ASID_DASH) {
            // start jump

            falco_data->cpu.held |= PAD_BUTTON_Y;
        } else {
            // start dash

            falco_data->cpu.lstickX = 127 * falco_dash_direction;
        }
    }

    if (in_turn) {
        // finish dashback

        falco_data->cpu.lstickX = 127 * falco_dash_direction;
    }

    if (in_dash) {
        // start jump

        falco_data->cpu.held |= PAD_BUTTON_Y;
    }

    if (in_jumpsquat) {
        // maintain jump momentum

        falco_data->cpu.lstickX = 127 * falco_jump_direction;
    }

    if (air_actionable && falco_shoot_delay == -1) {
        // set shoot timer: a height from Min to Max

        falco_height = PickHeight();
        falco_shoot_delay = falco_shoot_delays[falco_height];
        falco_fastfall_delay = falco_fastfall_delays[falco_height];
    }

    if (air_actionable && falco_shoot_delay > 1) {
        // drift before shooting

        falco_data->cpu.lstickX = 127 * falco_jump_direction;
    }

    if (air_actionable && falco_shoot_delay == 1) {
        // set laser direction 1f before shooting

        falco_data->cpu.lstickX = 80 * falco_shoot_direction;
        falco_shoot_direction = 0;
    }

    if (air_actionable && falco_shoot_delay == 0) {
        // start laser

        falco_shoot_delay = -1;
        falco_data->cpu.held |= PAD_BUTTON_B;
    }

    if (can_fastfall && falco_fastfall_delay == 0) {
        falco_data->cpu.lstickY = -127;
        falco_fastfall_delay = -1;
    }
}

/* Samus's missiles, from raw inputs the fighters' input proc reads after the
 * think, as Falco's: a press on the first think that finds her in the air
 * starts the move on her first airborne frame. A super missile is B with the
 * stick flicked fully sideways: it must cross the smash threshold within 3
 * frames (PlSs special attribute 0x28), so every press comes after a frame
 * with the stick neutral, and never with the stick up or down, which would be
 * up-B or a bomb. A homing missile, which only a platform cancel's rise uses,
 * tilts the stick instead (SAMUS_HOMING_TILT). She fastfalls only on
 * Battlefield's and Dream Land's drops. */
static int SamusFireDelay(void) {
    int speed = Options_Main[OPT_FIRE_SPEED].val;
    return speed == FIRE_SPEED_RANDOM ? GetRandomLaserDelay() : speed == FIRE_SPEED_SLOW ? 20 :
        speed == FIRE_SPEED_MEDIUM ? 10 : 0;
}
static float SamusTarget(void) { return samus_heights[PickHeight()]; }
/* Where a missile pressed `later` frames from now would fly, above the floor
 * below her: her height SAMUS_MISSILE_DELAY frames after the press, falling as
 * the move falls (gravity to terminal speed, the same as a jump's or a
 * fall's: a fastfall's speed drops back to it on the move's first frame,
 * ftCommon_FallBasic), plus the cannon. Until the press a fastfall keeps its
 * speed. */
static float SamusMissileHeight(FighterData *ft, int later, float *speed) {
    float y = ft->phys.pos.Y, v = ft->phys.self_vel.Y;
    float gravity = ft->attr.gravity, terminal = ft->attr.terminal_velocity;
    for (int i = 0; i < SAMUS_MISSILE_DELAY + later; ++i) {
        if (i < later && ft->flags.is_fastfall) v = -ft->attr.fastfall_velocity;
        else {
            v -= gravity;
            if (v < -terminal) v = -terminal;
        }
        y += v;
    }
    *speed = v;
    return y + SAMUS_MISSILE_RISE - FloorBelow(ft->phys.pos.X);
}
static int SamusCanShoot(int state) {
    return state == ASID_JUMPF || state == ASID_JUMPB || (state >= ASID_FALL && state <= ASID_FALLB) ||
        state == ASID_PASS;
}
static void SamusPress(FighterData *ft, int dir, int homing) {
    ft->cpu.lstickX = (homing ? SAMUS_HOMING_TILT : 127) * dir;
    ft->cpu.held |= PAD_BUTTON_B;
    samus.press = 1;
}
/* Whether a hop at `v0` with the homing or super missile pressed on airborne
 * think `press` lands her on a platform `height` over her floor, moving `rise`
 * a frame, with a no-impact landing after the missile is out. Frame k is her
 * airborne frame k, its physics then its landing check. Jumpsquat's last
 * frame takes off in the animation proc, so a hop's first frame skips gravity
 * (ftCo_Jump_Phys) unless the missile starts on it. Her ECB's bottom stays at
 * her feet until frame SAMUS_ECB_LOCK, then it's JumpF's frame k - 1 or the
 * missile's frame k - press. A platform lands her when her ECB's bottom
 * crosses it going down, rising or not, as mpColl's floor check does. */
static int SamusCancels(const FighterData *ft, float v0, int homing, int press, float height, float rise) {
    const float *ecb = homing ? samus_ecb_homing : samus_ecb_super;
    int spawn = homing ? SAMUS_HOMING_SPAWN : SAMUS_SUPER_SPAWN;
    int last = homing ? SAMUS_HOMING_LAST : SAMUS_SUPER_LAST;
    float gravity = ft->attr.gravity, terminal = ft->attr.terminal_velocity;
    float squat = ft->attr.jump_startup_time, y = 0, v = v0, before = 0;
    for (int k = 1; k - press <= last; ++k) {
        int j = k - press;
        if (k > 1 || press == 1) {
            v -= gravity;
            if (v < -terminal) v = -terminal;
        }
        y += v;
        float bottom = y + (k < SAMUS_ECB_LOCK ? 0 :
            j >= 0 ? ecb[j] : samus_ecb_jump[k - 1 < SAMUS_JUMP_LAST ? k - 1 : SAMUS_JUMP_LAST]);
        float platform = height + rise * (squat + k);
        if (before >= platform && bottom < platform) return j >= spawn && v > -SAMUS_NO_IMPACT;
        if (before >= 0 && bottom < 0) return 0;  /* Back on her floor. */
        before = bottom;
    }
    return 0;  /* The move ended first: a normal landing. */
}
/* The rise for a platform `height` over her floor, moving `rise` a frame. It
 * tries a short hop with a super missile, a short hop with a homing missile,
 * a full hop with a homing missile and one with a super missile, in that
 * order, and takes the first that cancels on SAMUS_SAFE_RUN airborne thinks
 * in a row, or else the one that cancels on the most (the first on a tie),
 * pressed in the middle of them so a frame or two off still lands. 0 if none
 * does. In the walk that's Stadium's and Yoshi's short hop super missiles
 * (Yoshi's homing one cancels on a think more, but players use the super
 * one), Battlefield's short hop homing missile (on the second think only),
 * Dream Land's full hop homing missile, and Fountain's short hop when its
 * platform is in reach. */
typedef struct SamusRise { int full_hop, homing, press; } SamusRise;
static int PlanSamusRise(const FighterData *ft, float height, float rise, SamusRise *plan) {
    static const u8 tries[][2] = { {0, 0}, {0, 1}, {1, 1}, {1, 0} };
    int best = 0;
    for (unsigned i = 0; i < countof(tries) && best < SAMUS_SAFE_RUN; ++i) {
        float v0 = tries[i][0] ? ft->attr.jump_v_initial_velocity : ft->attr.hop_v_initial_velocity;
        for (int press = 1, run = 0; press <= SAMUS_PRESS_LAST + 1 && best < SAMUS_SAFE_RUN; ++press) {
            if (press <= SAMUS_PRESS_LAST && SamusCancels(ft, v0, tries[i][1], press, height, rise)) {
                ++run;
                continue;
            }
            if (run > best) {
                best = run;
                *plan = (SamusRise){ tries[i][0], tries[i][1], press - run + (run - 1) / 2 };
            }
            run = 0;
        }
    }
    return best > 0;
}
/* The live platform over x that her full hop reaches, the nearest: its height
 * over the floor and how fast it's moving (Fountain's, from its ends' last
 * frame). */
static int PlatformAbove(float x, float *height, float *rise) {
    float floor = FloorBelow(x);
    int found = 0;
    for (int i = 0; i < LineCount(); ++i) {
        Vec2 a, b;
        int platform;
        float y;
        if (!FloorLine(i, &a, &b, &platform) || !platform || !LineY(i, x, &y) || y <= floor ||
            y - floor >= SAMUS_FULL_HOP_REACH || (found && y - floor >= *height)) continue;
        CollLineDesc *line = (*stc_collline)[i].desc;
        CollVert *prev = &(*stc_collvert)[line->vert_prev], *next = &(*stc_collvert)[line->vert_next];
        float moved = (prev->pos_curr.Y - prev->pos_prev.Y + next->pos_curr.Y - next->pos_prev.Y) / 2;
        *height = y - floor;
        *rise = fabs(moved) < 1 ? moved : 0;
        found = 1;
    }
    return found;
}
/* This cycle's rise: the platform cancel where one lands her (PlanSamusRise),
 * else the full hop with a super missile on its first airborne frame, which
 * lands on the platform with Landing's lag. A cancel that came down on the
 * ground instead (the walk a frame off in game) makes the next rise the full
 * hop, then it tries again. */
static void PlanRise(FighterData *ft) {
    SamusRise plan;
    float height, rise;
    samus.full_hop = 1;
    samus.homing = samus.attempt = 0;
    samus.rise_press = 1;
    if (samus.missed) {
        samus.missed = 0;
        return;
    }
    if (!PlatformAbove(ft->phys.pos.X, &height, &rise) || !PlanSamusRise(ft, height, rise, &plan)) return;
    samus.full_hop = plan.full_hop;
    samus.homing = plan.homing;
    samus.rise_press = plan.press;
    samus.attempt = 1;
}
/* Battlefield's and Dream Land's are the high platforms: their drops fastfall
 * into the missile, as players do for a low one. */
static int FastfallDrops(void) {
    int stage = Stage_GetExternalID();
    return stage == GRKINDEXT_BATTLE || stage == GRKINDEXT_OLDPU;
}
/* A Damage state whose hitstun is over: its IASA takes what Wait's would. */
static int OutOfHitstun(FighterData *ft) {
    return ft->state_id >= ASID_DAMAGEHI1 && ft->state_id <= ASID_DAMAGEFLYROLL && !ft->flags.hitstun;
}
static void SamusThink(FighterData *player_data, FighterData *ft) {
    int state = ft->state_id;
    int dir = player_data->phys.pos.X < ft->phys.pos.X ? -1 : 1;
    int airborne = ft->phys.air_state == 1;
    if (samus.dropping) {
        if (airborne) samus.dropping = 0;
        /* The native drop didn't take: let go, and try again once she can act. */
        else if (++samus.dropping > SAMUS_DROP_LIMIT) { samus.dropping = 0; return; }
        else { ft->cpu.lstickY = -127; return; }
    }
    if (!airborne) {
        if (samus.attempt && samus.air) {  /* Landed (jumpsquat is on the ground too). */
            samus.missed = !OnPlatform(ft);
            if (samus.missed) TMLOG("Powershield: Samus's platform cancel landed on the ground\n");
            samus.attempt = 0;
        }
        samus.fired = samus.press = samus.air = samus.fastfall = 0;
        if (state == ASID_KNEEBEND) {
            if (samus.full_hop) ft->cpu.held |= PAD_BUTTON_Y;
            return;
        }
        samus.full_hop = samus.rising = 0;
        if (!((state == ASID_LANDING && ft->TM.state_frame > 4) || state == ASID_WAIT || OutOfHitstun(ft))) return;
        if (samus.wait < 0) samus.wait = SamusFireDelay();
        if (samus.wait > 0) { --samus.wait; return; }
        samus.wait = -1;
        samus.target = SamusTarget();
        if (OnPlatform(ft)) {
            /* Drop through: the stick from neutral to fully down. */
            samus.dropping = 1;
            samus.fastfall = FastfallDrops();
            ft->cpu.lstickY = -127;
            return;
        }
        int pattern = Options_Main[OPT_SAMUS_PATTERN].val;
        samus.platform = pattern != TM_PS_SAMUS_SHORT_HOP &&
            PlatformOver(ft->phys.pos.X, 0, SAMUS_FULL_HOP_REACH, 0, 0) &&
            (pattern == TM_PS_SAMUS_PLATFORM || HSD_Randi(2));
        samus.rising = samus.platform;
        if (samus.platform) PlanRise(ft);
        ft->cpu.held |= PAD_BUTTON_Y;
        return;
    }
    ++samus.air;
    if (state >= SAMUS_SPECIALS && state <= SAMUS_SPECIALAIRS_SMASH) { samus.fired = 1; samus.press = 0; return; }
    if (samus.fired || !SamusCanShoot(state)) return;
    /* An unconfirmed press gets a frame to start the move; then the stick goes
     * back to neutral for a frame before the next try. */
    if (samus.press) {
        if (++samus.press > 2) samus.press = 0;
        return;
    }
    /* The rising missile, on its planned airborne think. */
    if (samus.rising) {
        if (samus.air < samus.rise_press) return;
        samus.rising = 0;
        SamusPress(ft, dir, samus.homing);
        return;
    }
    /* A drop's fastfall: the stick neutral a think, since the drop's own down
     * doesn't count (ftCo_Pass sets active_timer.lstick.y to 254), then a fresh
     * flick down (PlCo 0x88 within 0x8C's 4 frames, ftCommon_CheckFallFast). */
    if (samus.fastfall == 1) { samus.fastfall = 2; return; }
    if (samus.fastfall == 2) {
        if (ft->phys.self_vel.Y < 0) {
            ft->cpu.lstickY = -127;
            samus.fastfall = 3;
        }
        return;
    }
    /* On the way down, on whichever frame comes closest to the height: now, if
     * it's already there or waiting a frame would miss by more. */
    float speed, later_speed, now = SamusMissileHeight(ft, 0, &speed);
    float next = SamusMissileHeight(ft, 1, &later_speed);
    if (speed < 0 && (now <= samus.target || (next < samus.target && samus.target - next > now - samus.target)))
        SamusPress(ft, dir, 0);
}

/* Whether one of the CPU's own shots is coming back at it (see vuln above).
 * Called every think, it keeps the list of its shots up to date. */
static int ShotComingBack(GOBJ *cpu) {
    GOBJ *now[SHOT_SLOTS];
    int count = 0, back = 0;
    for (GOBJ *item = (*stc_gobj_lookup)[MATCHPLINK_ITEM]; item; item = item->next) {
        ItemData *it = item->userdata;
        if (!it || (it->kind != ITEM_FALCOLASER && it->kind != ITEM_SAMUSMISSILE)) continue;
        int was = 0;
        for (int i = 0; i < vuln.shot_count; ++i) if (vuln.shots[i] == item) was = 1;
        if (it->fighter_gobj != cpu) {
            if (!was) continue;  /* Someone else's own. */
            back = 1;
        }
        if (count < SHOT_SLOTS) now[count++] = item;
    }
    for (int i = 0; i < count; ++i) vuln.shots[i] = now[i];
    vuln.shot_count = count;
    return back;
}
/* Out of the air shine's double jump (see vuln above): B on the jump's first
 * think, neutral, so the laser fires the way he faces, or if he faces away
 * from you, the short hops' turnaround tilt toward you first and B the think
 * after. Then the stick down from his first falling think, which the
 * fastfall check (ftCommon_CheckFallFast, before gravity) takes, held as a
 * hop's is, and back to his cycle once he's down. */
static int AirLaser(FighterData *player, FighterData *ft) {
    if (ft->phys.air_state != 1) {
        ClearRecovery();
        return 0;
    }
    if (!vuln.fired) {
        int dir = player->phys.pos.X < ft->phys.pos.X ? -1 : 1;
        if (ft->facing_direction * dir < 0 && !vuln.tilted) {
            vuln.tilted = 1;
            ft->cpu.lstickX = HOP_TILT * dir;
        } else {
            vuln.fired = 1;
            ft->cpu.held |= PAD_BUTTON_B;
        }
        return 1;
    }
    if (ft->phys.self_vel.Y < 0 && vuln.fall < FASTFALL_HOLD) {
        ++vuln.fall;
        ft->cpu.lstickY = -127;
    }
    return 1;
}
/* CPU Vulnerability's recovery: whether it drives the CPU this think, which
 * its own think then sits out (see vuln above). */
static int Recover(FighterData *player, FighterData *ft) {
    int setting = Options_Main[OPT_CPU_VULN].val;
    vuln.jump = 0;
    if (setting <= TM_PS_VULN_OFF || setting >= TM_PS_VULN_COUNT) {
        ClearRecovery();
        return 0;
    }
    if (ft->flags.hitstun) {
        /* Hit (again): whatever it was doing is over. */
        if (!vuln.hit) {
            ClearFalco();
            samus = (SamusPlan){ .wait = -1 };
        }
        ClearRecovery();
        vuln.hit = 1;
        vuln.wait = vuln_delays[setting];
        return 1;
    }
    if (!vuln.hit) return 0;
    if (IsSamus(ft)) {
        if (vuln.wait > 0) {
            --vuln.wait;
            return 1;
        }
        ClearRecovery();
        samus.wait = 0;  /* Her next hop as soon as she can, */
        samus.fired = ft->phys.air_state == 1;  /* and nothing more in this airtime. */
        return 0;
    }
    int state = ft->state_id, shining = state >= FALCO_SHINE_FIRST && state <= FALCO_SHINE_LAST;
    /* Out of the shine's double jump. If it didn't take, he holds the shine
     * down to the ground Loop, as with no double jump. */
    if (vuln.air && !shining) return AirLaser(player, ft);
    if (!vuln.shined) {
        if (shining) vuln.shined = 1;
        else {
            /* The delay first, then down-B, a fresh press every other think until one takes. */
            if (vuln.wait > 0) {
                --vuln.wait;
                return 1;
            }
            if (++vuln.tries > SHINE_TRIES) {
                ClearRecovery();
                return 0;
            }
            vuln.pressed = !vuln.pressed;
            if (vuln.pressed) {
                ft->cpu.held |= PAD_BUTTON_B;
                ft->cpu.lstickY = -127;
            }
            return 1;
        }
    }
    /* The shine ended some other way: back to the cycle. */
    if (!shining) {
        ClearRecovery();
        return 0;
    }
    /* Hold it to the first frame a jump cancels: the air Loop's double jump,
     * with B let go so the laser's B is a fresh press, and the stick neutral
     * (a tilt would turn the shine), or the ground Loop's jump, which an air
     * shine without a double jump falls and lands in. */
    if (state == FALCO_SHINE_AIR_LOOP && !vuln.air && ft->jump.jumps_used < ft->attr.max_jumps) {
        vuln.air = 1;
        ft->cpu.held |= PAD_BUTTON_Y;
        return 1;
    }
    if (state != FALCO_SHINE_LOOP) {
        ft->cpu.held |= PAD_BUTTON_B;
        return 1;
    }
    ClearRecovery();
    vuln.jump = 1;
    return 0;
}

void Event_Think(GOBJ *menu) {
    if (restarting) return;
    /* Only the six legal stages. The stage select's others, which Random can
     * pick, restart on Final Destination, the event's original stage. */
    if (!LegalStage()) {
        Detach();
        event_vars->restart_on_stage(GRKINDEXT_FD);
        return;
    }
    GOBJ *player = Fighter_GetGObj(0);
    FighterData *player_data = player->userdata;
    GOBJ *cpu = Fighter_GetGObj(1);
    FighterData *cpu_data = cpu->userdata;

    if (event_vars->game_timer == 1) {
        // Disable Nana option for non-Ice Climbers
        Options_Main[OPT_ALLOW_NANA].disable = (player_data->kind != FTKIND_POPO);
        LabelRows();
        if (!IsSamus(cpu_data)) PrepareFalco(cpu_data);
        SaveStart();
        Reset();
    }

    Fighter_ZeroCPUInputs(cpu_data);
    int vulnerable = Options_Main[OPT_CPU_VULN].val > TM_PS_VULN_OFF;
    cpu_data->flags.no_reaction_always = !(ShotComingBack(cpu) && vulnerable);
    if (vulnerable && cpu_data->dmg.percent != 0) {
        cpu_data->dmg.percent = 0;
        Fighter_SetHUDDamage(cpu_data->ply, 0);
    }
    cpu_data->grab.vuln = 0x1FF;
    player_data->shield.health = 60;

    // Manage Nana based on option
    if (player_data->kind == FTKIND_POPO) {
        GOBJ *nana = Fighter_GetSubcharGObj(0, 1);
        int nana_option = Options_Main[OPT_ALLOW_NANA].val;

        if (nana_option == 0 && nana) {
            FighterData *nana_data = nana->userdata;
            if (nana_data->state_id != ASID_SLEEP) {
                Fighter_EnterSleep(nana, 1);
            }
            nana_data->phys.pos.X = 999.f;
            nana_data->phys.pos.Y = -999.f;
        }
    }

    int new_direction = -1;
    if (player_data->input.down & HSD_BUTTON_DPAD_LEFT) {
        new_direction = DIRECTION_RIGHT;
    } else if (player_data->input.down & HSD_BUTTON_DPAD_RIGHT) {
        new_direction = DIRECTION_LEFT;
    }
    if (new_direction != -1) {
        Options_Main[OPT_DIRECTION].val = Options_Main[OPT_DIRECTION].val_prev = new_direction;
        ChangePreference(menu, new_direction);
        LabelRows();
        Reset();
    }

    int state = cpu_data->state_id;
    if (ASID_DEADDOWN <= state && state <= ASID_REBIRTHWAIT)
        Reset();

    if (Recover(player_data, cpu_data)) return;
    if (IsSamus(cpu_data)) SamusThink(player_data, cpu_data);
    else FalcoThink(player_data, cpu_data);
}

/* Restarting for another stage or fighters: let go of what Exit lets go of.
 * The restart service saves and ends the match. */
static void Detach(void) {
    restarting = 1;
    event_vars->set_powershield_observer(0, 0, 0);
    event_vars->set_osd_suppression(0);
    GOBJ *player = Fighter_GetGObj(0);
    if (player) event_vars->set_timing_overlay(player, 0);
}
static void StageSwap_BeforeRestart(void) { Detach(); }
static void FighterSwap_BeforeRestart(void) { Detach(); }

void Exit(GOBJ *menu) {
    event_vars->set_powershield_observer(0, 0, 0);
    event_vars->set_osd_suppression(0);
    GOBJ *player = Fighter_GetGObj(0);
    if (player) event_vars->set_timing_overlay(player, 0);
    Memcard_SaveIfChanged();
    stc_match->state = 3;
    Match_EndVS();
}

void ChangeFireSpeedOption(GOBJ *event_menu, int value) {
    ChangePreference(event_menu, value);
    bool disable_random_bounds = value != FIRE_SPEED_RANDOM;
    Options_Main[OPT_FIRE_DELAY_RANDOM_MIN].disable = disable_random_bounds;
    Options_Main[OPT_FIRE_DELAY_RANDOM_MAX].disable = disable_random_bounds;
}

/* Back to the start: the savestate, mirrored for Direction Left, with both
 * fighters standing on the live floor where it puts them. */
void Reset(void) {
    int direction = Options_Main[OPT_DIRECTION].val;
    int mirror = direction == DIRECTION_LEFT ? Savestate_Mirror : 0;
    event_vars->Savestate_Load_v1(event_vars->savestate, Savestate_Silent | mirror);

    ClearPlans();

    GOBJ *player = Fighter_GetGObj(0);
    GOBJ *cpu = Fighter_GetGObj(1);
    FighterData *hmn = player->userdata, *ft = cpu->userdata;

    StandAt(player, hmn->phys.pos.X, hmn->phys.pos.Y);
    StandAt(cpu, ft->phys.pos.X, ft->phys.pos.Y);
    Match_CorrectCamera();
}

void ChangeDirection(GOBJ *event_menu, int value) {
    ChangePreference(event_menu, value);
    LabelRows();
    Reset();
}

void ChangeRandomFireDelayMin(GOBJ *event_menu, int value) {
    int random_fire_delay_min = Options_Main[OPT_FIRE_DELAY_RANDOM_MIN].val;
    int random_fire_delay_max = Options_Main[OPT_FIRE_DELAY_RANDOM_MAX].val;

    // Ensure the min is never greater than the max
    if (random_fire_delay_min > random_fire_delay_max) {
        Options_Main[OPT_FIRE_DELAY_RANDOM_MAX].val = Options_Main[OPT_FIRE_DELAY_RANDOM_MAX].val_prev = random_fire_delay_min;
    }
    ChangePreference(event_menu, value);
}

void ChangeRandomFireDelayMax(GOBJ *event_menu, int value) {
    int random_fire_delay_min = Options_Main[OPT_FIRE_DELAY_RANDOM_MIN].val;
    int random_fire_delay_max = Options_Main[OPT_FIRE_DELAY_RANDOM_MAX].val;

    // Ensure the max is never less than the min
    if (random_fire_delay_max < random_fire_delay_min) {
        Options_Main[OPT_FIRE_DELAY_RANDOM_MIN].val = Options_Main[OPT_FIRE_DELAY_RANDOM_MIN].val_prev = random_fire_delay_max;
    }
    ChangePreference(event_menu, value);
}

int GetRandomLaserDelay(void) {
    int random_fire_delay_min = Options_Main[OPT_FIRE_DELAY_RANDOM_MIN].val;
    int random_fire_delay_max = Options_Main[OPT_FIRE_DELAY_RANDOM_MAX].val;

    return HSD_Randi(random_fire_delay_max - random_fire_delay_min + 1) + random_fire_delay_min;
}

void ChangeAllowNana(GOBJ *event_menu, int value) {
    ChangePreference(event_menu, value);
    GOBJ *player = Fighter_GetGObj(0);
    if (!player) return;

    FighterData *player_data = player->userdata;
    if (player_data->kind != FTKIND_POPO) return;

    GOBJ *nana = Fighter_GetSubcharGObj(0, 1);

    if (value == 1 && nana) {
        FighterData *nana_data = nana->userdata;
        if (nana_data->state_id == ASID_SLEEP) {
            Fighter_EnterDeadDown(player);
        }
    }
}

EventMenu *Event_Menu = &Menu_Main;
