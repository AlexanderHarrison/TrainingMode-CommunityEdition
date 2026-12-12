#include "lab_common.h"
#include "osds.h"
#include "fountain.h"

// DECLARATIONS #############################################

// todo: move structs from lab_common.h to here

static ShortcutList Lab_ShortcutList;
static const char *Lab_MenuUnavailable(EventOption *option);
static EventMenuTab LabMenuTabs[8];
static EventMenu LabMenu_General;
static EventMenu LabMenu_Controls;
static EventMenu LabMenu_OverlaysHMN;
static EventMenu LabMenu_OverlaysCPU;
static EventMenu LabMenu_InfoDisplayHMN;
static EventMenu LabMenu_InfoDisplayCPU;
static EventMenu LabMenu_CharacterRng;
static EventMenu LabMenu_CPU;
static EventMenu LabMenu_AdvCounter;
static EventMenu LabMenu_Record;
static EventMenu LabMenu_Tech;
static EventMenu LabMenu_Stage_FOD;
static EventMenu LabMenu_CustomOSDs;
static EventMenu LabMenu_SlotManagement;
static EventMenu LabMenu_AlterInputs;
static EventMenu LabMenu_OSDs;
static EventMenu LabMenu_OSDDisplay;
static void Lab_ChangeOSDDisplay(GOBJ *menu, int value);
static EventMenu LabMenu_ActionLog;
static EventMenu LabMenu_HitboxTrails;

#define AUTORESTORE_DELAY 20
#define INTANG_COLANIM 10
#define STICK_DEADZONE 0.2750f
#define TRIGGER_DEADZONE 0.2f

#define CPUMASHRNG_MED 35
#define CPUMASHRNG_HIGH 55

typedef struct CustomTDI {
    float lstickX;
    float lstickY;
    float cstickX;
    float cstickY;
    u32 reversing: 1;
    u32 direction: 1; // 0 = left of player, 1 = right of player
} CustomTDI;

enum hit_kind
{
    HITKIND_DAMAGE,
    HITKIND_SHIELD,
};

// FUNCTION PROTOTYPES ##############################################################

static u32 lz77Compress(u8 *uncompressed_text, u32 uncompressed_size, u8 *compressed_text, u8 pointer_length_width);
static u32 lz77Decompress(u8 *compressed_text, u8 *uncompressed_text);
static void DistributeChances(s16 *chances[], unsigned int chance_count);
static void ReboundChances(s16 *chances[], unsigned int chance_count, int just_changed_option);
static int IsTechAnim(int state);
static bool CanWalljump(GOBJ* fighter);
static int GetCurrentStateName(GOBJ *fighter, char *buf);
static bool CheckHasJump(GOBJ *g);
static int InHitstunAnim(int state);
static int IsHitlagVictim(GOBJ *character);
static int InShieldStun(int state);
int CustomTDI_Update(GOBJ *gobj);
void CustomTDI_Destroy(GOBJ *gobj);
int CustomTDI_DirectionFactor(GOBJ *cpu, GOBJ *hmn, CustomTDI *di);
void CPUResetVars(void);
void Lab_ChangeAdvCounterHitNumber(GOBJ *menu_gobj, int value);
void Lab_ChangeAdvCounterLogic(GOBJ *menu_gobj, int value);
void Lab_ChangeInputs(GOBJ *menu_gobj, int value);
void Lab_ChangeAlterInputsFrame(GOBJ *menu_gobj, int value);
int Lab_SetAlterInputsMenuOptions(GOBJ *menu_gobj);
void Lab_ChangeActionNumber(GOBJ *menu_gobj, int value);
void Lab_SetActionLogState(GOBJ *menu_gobj);
void ActionLog_GX(GOBJ *gobj, int pass);
void ActionLog_Think(void);
void Lab_ChangeHitboxTrails(GOBJ *menu_gobj, int value);
void Lab_ChangeGlobalVeryFast(GOBJ *menu_gobj, int value);
void Lab_ChangeGlobalInstant(GOBJ *menu_gobj, int value);
void Lab_ChangeGlobalTranslucent(GOBJ *menu_gobj, int value);
void Lab_ChangeGlobalBehind(GOBJ *menu_gobj, int value);
void DIDraw_Init(void);
void DIDraw_Reset(int ply);
void DIDraw_Update(void);
void DIDraw_GX(void);

#include "cpu_actions.h"

// MENUS ###################################################

// MAIN MENU --------------------------------------------------------------

enum lab_option
{
    OPTLAB_GENERAL_OPTIONS,
    OPTLAB_CPU_OPTIONS,
    OPTLAB_RECORD_OPTIONS,
    OPTLAB_INFODISP_HMN,
    OPTLAB_INFODISP_CPU,
    OPTLAB_CHAR_RNG,
    OPTLAB_STAGE,
    OPTLAB_HELP,
    OPTLAB_EXIT,

    OPTLAB_COUNT
};

static const char *LabOptions_CheckBox[] = {"", "X"};

static EventOption LabOptions_Main[OPTLAB_COUNT] = {
    {
        .kind = OPTKIND_MENU,
        .menu = &LabMenu_General,
        .name = "General",
        .desc = {"Toggle player percent, overlays,",
                 "frame advance, and camera settings."},
    },
    {
        .kind = OPTKIND_MENU,
        .menu = &LabMenu_CPU,
        .name = "CPU Options",
        .desc = {"Configure CPU behavior."},
    },
    {
        .kind = OPTKIND_MENU,
        .menu = &LabMenu_Record,
        .name = "Recording",
        .desc = {"Record and playback inputs."},
    },
    {
        .kind = OPTKIND_MENU,
        .menu = &LabMenu_InfoDisplayHMN,
        .name = "HMN Info Display",
        .desc = {"Display various game information onscreen."},
    },
    {
        .kind = OPTKIND_MENU,
        .menu = &LabMenu_InfoDisplayCPU,
        .name = "CPU Info Display",
        .desc = {"Display various game information onscreen."},
    },
    {
        .kind = OPTKIND_MENU,
        .menu = &LabMenu_CharacterRng,
        .disable = 1,
        //.disable is set in Event_Init depending on fighters
        .name = "Character RNG",
        .desc = {"Change RNG behavior of Peach, Luigi, GnW, and Icies."},
    },
    {
        .kind = OPTKIND_MENU,
        .disable = 1,
        //.menu and .disable are set in Event_Init depending on stage
        .name = "Stage Options",
        .desc = {"Configure stage behavior."},
    },
    {
        .kind = OPTKIND_MENU,
        .menu = &LabMenu_Controls,
        .name = "Controls",
        .desc = {"Change controls for lab options."}
    },
    {
        .kind = OPTKIND_FUNC,
        .name = "Exit",
        .desc = {"Return to the Event Select Screen."},
        .OnSelect = Lab_Exit,
    },
};

static EventMenu LabMenu_Main = {
    .on_exit = Lab_Exit,
    .name = "Main Menu",
    .option_num = sizeof(LabOptions_Main) / sizeof(EventOption),
    .options = LabOptions_Main,
    .shortcuts = &Lab_ShortcutList,
    .tabs = LabMenuTabs,
    .tab_num = countof(LabMenuTabs),
    .unavailable_reason = Lab_MenuUnavailable,
};

// CONTROLS MENU --------------------------------------------------------------

enum lab_controls {
    OPTCTRL_FRAME_ADVANCE,
    OPTCTRL_FRAME_DECREMENT,
    OPTCTRL_DPAD_UP,
    OPTCTRL_DPAD_DOWN,
    OPTCTRL_DPAD_LEFT,
    OPTCTRL_DPAD_RIGHT,

    OPTCTRL_COUNT
};

enum lab_dpad_up {
    DPAD_U_TAUNT,
    DPAD_U_DISABLED,
};

enum lab_dpad_down {
    DPAD_D_PLACE_CPU,
    DPAD_D_DISABLED,
    DPAD_D_FRAME_ADVANCE,
};

enum lab_dpad_left {
    DPAD_L_LOAD_STATE,
    DPAD_L_DISABLED,
};

enum lab_dpad_right {
    DPAD_R_SAVE_STATE,
    DPAD_R_DISABLED,
};

// These options are serialized: do not re-order
static const char *LabOptions_FrameAdvButton[] = {"L", "Z", "X", "Y", "R"};
static const char *LabOptions_FrameDecButton[] = {"None", "Z", "L", "R", "X", "Y"};
static const char *LabOptions_DPadUp[] = {"Taunt", "None"};
static const char *LabOptions_DPadDown[] = {"Place CPU", "None", "Frame Advance"};
static const char *LabOptions_DPadLeft[] = {"Load State", "None"};
static const char *LabOptions_DPadRight[] = {"Save State", "None"};

static int LabValues_FrameAdvButtonMask[] = {HSD_TRIGGER_L, HSD_TRIGGER_Z, HSD_BUTTON_X, HSD_BUTTON_Y, HSD_TRIGGER_R};
static int LabValues_FrameDecButtonMask[] = {0, HSD_TRIGGER_Z, HSD_TRIGGER_L, HSD_TRIGGER_R, HSD_BUTTON_X, HSD_BUTTON_Y};

static EventOption LabOptions_Controls[OPTCTRL_COUNT] = {
    {
        .kind = OPTKIND_STRING,
        .name = "Frame Advance Button",
        .desc = {"The button to advance a frame.",
                 "Hold to advance at normal speed."},
        .values = LabOptions_FrameAdvButton,
        .value_num = countof(LabOptions_FrameAdvButton),
        .OnChange = Lab_ChangeFrameAdvanceButton,
    },
    {
        .kind = OPTKIND_STRING,
        .name = "Frame Decrement Button",
        .desc = {"The button to go back one frame.",
                 "Only works during playback."},
        .values = LabOptions_FrameDecButton,
        .value_num = countof(LabOptions_FrameDecButton),
        .OnChange = Lab_ChangeFrameDecrementButton,
    },
    {
        .kind = OPTKIND_STRING,
        .name = "DPad Up",
        .desc = {"Change what D-pad up does."},
        .values = LabOptions_DPadUp,
        .value_num = countof(LabOptions_DPadUp),
        .OnChange = Lab_ChangeDPadOption,
    },
    {
        .kind = OPTKIND_STRING,
        .name = "DPad Down",
        .desc = {"Change what D-pad down does."},
        .values = LabOptions_DPadDown,
        .value_num = countof(LabOptions_DPadDown),
        .OnChange = Lab_ChangeDPadOption,
    },
    {
        .kind = OPTKIND_STRING,
        .name = "DPad Left",
        .desc = {"Change what D-pad left does."},
        .values = LabOptions_DPadLeft,
        .value_num = countof(LabOptions_DPadLeft),
        .OnChange = Lab_ChangeDPadOption,
    },
    {
        .kind = OPTKIND_STRING,
        .name = "DPad Right",
        .desc = {"Change what D-pad right does."},
        .values = LabOptions_DPadRight,
        .value_num = countof(LabOptions_DPadRight),
        .OnChange = Lab_ChangeDPadOption,
    },
};

static EventMenu LabMenu_Controls = {
    .name = "Controls",
    .option_num = sizeof(LabOptions_Controls) / sizeof(EventOption),
    .options = LabOptions_Controls,
    .shortcuts = &Lab_ShortcutList,
};

// GENERAL MENU --------------------------------------------------------------

enum input_display_mode {
    INPUTDISPLAY_OFF,
    INPUTDISPLAY_HMN,
    INPUTDISPLAY_CPU,
    INPUTDISPLAY_HMN_AND_CPU,
};

enum model_display {
    MODELDISPLAY_ON,
    MODELDISPLAY_STAGE,
    MODELDISPLAY_CHARACTERS,
};

enum gen_option
{
    OPTGEN_FRAME,
    OPTGEN_HMNPCNT,
    OPTGEN_HMNPCNTLOCK,
    OPTGEN_MODEL,
    OPTGEN_HIT,
    OPTGEN_ITEMGRAB,
    OPTGEN_COLL,
    OPTGEN_CAM,
    OPTGEN_OVERLAYS_HMN,
    OPTGEN_OVERLAYS_CPU,
    OPTGEN_HUD,
    OPTGEN_DI,
    OPTGEN_INPUT,
    OPTGEN_SPEED,
    OPTGEN_STALE,
    OPTGEN_CUSTOM_OSD,
    OPTLAB_ACTIONLOG,
    OPTLAB_HITBOXTRAILS,
    OPTGEN_OSDS,
    OPTGEN_TIMER_LOOP, /* Shown in Session, after Game Speed. */

    OPTGEN_COUNT
};

static const char *LabOptions_CamMode[] = {"Normal", "Zoom", "Fixed", "Advanced", "Static"};
static const char *LabOptions_ShowInputs[] = {"Off", "HMN", "CPU", "HMN and CPU"};

static const char *LabOptions_ModelDisplay[] = {"On", "Stage Only", "Characters Only"};
static const bool LabValues_CharacterModelDisplay[] = {true, false, true};
static const bool LabValues_StageModelDisplay[] = {true, true, false};

static float LabOptions_GameSpeeds[] = {1.f, 5.f/6.f, 2.f/3.f, 1.f/2.f, 1.f/4.f};
static const char *LabOptions_GameSpeedText[] = {"1", "5/6", "2/3", "1/2", "1/4"};

static EventOption LabOptions_General[OPTGEN_COUNT] = {
    {
        .kind = OPTKIND_TOGGLE,
        .name = "Frame Advance",
        .desc = {"Enable frame advance."},
    },
    {
        .kind = OPTKIND_INT,
        .value_num = 999,
        .name = "Player Percent",
        .desc = {"Adjust the player's percent."},
        .format = "%d%%",
        .OnChange = Lab_ChangePlayerPercent,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = "Lock Player Percent",
        .desc = {"Locks Player percent to current percent"},
        .OnChange = Lab_ChangePlayerLockPercent,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num =
            sizeof(LabOptions_ModelDisplay) / sizeof(*LabOptions_ModelDisplay),
        .val = 0,
        .name = "Model Display",
        .desc = {"Toggle player and item model visibility."},
        .values = LabOptions_ModelDisplay,
        .OnChange = Lab_ChangeModelDisplay,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = "Fighter Collision",
        .desc = {"Toggle hitbox and hurtbox visualization.",
                 "Hurtboxes: yellow=hurt, purple=ungrabbable, blue=shield.",
                 "Hitboxes: (by priority) red, green, blue, purple."},
        .OnChange = Lab_ChangeHitDisplay,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = "Item Grab Sizes",
        .desc = {"Toggle item grab range visualization.",
                 "Blue=z-catch, light grey=grounded catch,",
                 "dark grey=unknown"},
        .OnChange = Lab_ChangeItemGrabDisplay,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = "Environment Collision",
        .desc = {"Toggle environment collision visualization.",
                 "Also displays the players' ECB (environmental ",
                 "collision box)."},
        .OnChange = Lab_ChangeEnvCollDisplay,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabOptions_CamMode) / 4,
        .name = "Camera Mode",
        .desc = {"Adjust the camera's behavior.",
                 "In advanced mode, use C-Stick while holding",
                 "A/B/Y to pan, rotate and zoom, respectively."},
        .values = LabOptions_CamMode,
        .OnChange = Lab_ChangeCamMode,
    },
    {
        .kind = OPTKIND_MENU,
        .menu = &LabMenu_OverlaysHMN,
        .name = "HMN Color Overlays",
        .desc = {"Set up color indicators for",
                 "action states."},
    },
    {
        .kind = OPTKIND_MENU,
        .menu = &LabMenu_OverlaysCPU,
        .name = "CPU Color Overlays",
        .desc = {"Set up color indicators for",
                 "action states."},
    },
    {
        .kind = OPTKIND_TOGGLE,
        .val = 1,
        .name = "HUD",
        .desc = {"Toggle player percents and timer visibility."},
        .OnChange = Lab_ChangeHUD,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = "DI Display",
        .desc = {"Display knockback trajectories.",
                 "Use frame advance to see the effects of DI",
                 "in realtime during hitstop."},
    },
    {
        .kind = OPTKIND_STRING,
        .value_num =
            sizeof(LabOptions_ShowInputs) / sizeof(*LabOptions_ShowInputs),
        .name = "Input Display",
        .desc = {"Display player inputs onscreen."},
        .values = LabOptions_ShowInputs,
        .OnChange = Lab_ChangeInputDisplay,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabOptions_GameSpeedText) /
                     sizeof(*LabOptions_GameSpeedText),
        .name = "Game Speed",
        .desc = {"Change how fast the game engine runs."},
        .values = LabOptions_GameSpeedText,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .val = 1,
        .name = "Move Staling",
        .desc = {"Toggle the staling of moves. Attacks become ",
                 "weaker the more they are used."},
    },
    {
        .kind = OPTKIND_MENU,
        .menu = &LabMenu_CustomOSDs,
        .name = "Custom OSDs",
        .desc = {"Set up a display for any action state."},
    },
    {
        .kind = OPTKIND_MENU,
        .menu = &LabMenu_ActionLog,
        .name = "Action Log",
        .desc = {"Create a log describing your action states,",
                 "similar to the ledgedash event."},
    },
    {
        .kind = OPTKIND_MENU,
        .menu = &LabMenu_HitboxTrails,
        .name = "Hitbox Trails",
        .desc = {"Create a trail of your hitboxes to visualize spacing."}
    },
    {
        .kind = OPTKIND_MENU,
        .menu = &LabMenu_OSDs,
        .name = "Global Settings",
        .desc = {"Choose global OSD colors, overlays and other shared controls."},
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = "Timer 8m Inf Loop",
        .desc = {"Show the timer as an 8 minute countdown that",
                 "starts again at 8:00 each time it reaches 0:00.",
                 "Switch any time: both show the same moment, so",
                 "Randall is where an 8 minute match has him."},
    },
};
static EventMenu LabMenu_General = {
    .name = "General",
    .option_num = sizeof(LabOptions_General) / sizeof(EventOption),
    .options = LabOptions_General,
};

// INFO DISPLAY MENU --------------------------------------------------------------

enum infdisp_rows
{
    INFDISP_NONE,
    INFDISP_POS,
    INFDISP_STATE,
    INFDISP_FRAME,
    INFDISP_SELFVEL,
    INFDISP_KBVEL,
    INFDISP_TOTALVEL,
    INFDISP_ENGLSTICK,
    INFDISP_SYSLSTICK,
    INFDISP_ENGCSTICK,
    INFDISP_SYSCSTICK,
    INFDISP_ENGTRIGGER,
    INFDISP_SYSTRIGGER,
    INFDISP_LEDGECOOLDOWN,
    INFDISP_INTANGREMAIN,
    INFDISP_HITSTOP,
    INFDISP_HITSTUN,
    INFDISP_SHIELDHEALTH,
    INFDISP_SHIELDSTUN,
    INFDISP_GRIP,
    INFDISP_ECBLOCK,
    INFDISP_ECBBOT,
    INFDISP_JUMPS,
    INFDISP_WALLJUMPS,
    INFDISP_CANWALLJUMP,
    INFDISP_JAB,
    INFDISP_LINE,
    INFDISP_BLASTLR,
    INFDISP_BLASTUD,

    INFDISP_COUNT
};

enum info_disp_option
{
    OPTINF_PRESET,
    OPTINF_SIZE,
    OPTINF_ROW1,
    OPTINF_ROW2,
    OPTINF_ROW3,
    OPTINF_ROW4,
    OPTINF_ROW5,
    OPTINF_ROW6,
    OPTINF_ROW7,
    OPTINF_ROW8,

    OPTINF_COUNT
};

#define OPTINF_ROW_COUNT (OPTINF_COUNT - OPTINF_ROW1)

static const char *LabValues_InfoDisplay[INFDISP_COUNT] = {"None", "Position", "State Name", "State Frame", "Velocity - Self", "Velocity - KB", "Velocity - Total", "Engine LStick", "System LStick", "Engine CStick", "System CStick", "Engine Trigger", "System Trigger", "Ledgegrab Timer", "Intangibility Timer", "Hitlag", "Hitstun", "Shield Health", "Shield Stun", "Grip Strength", "ECB Lock", "ECB Bottom", "Jumps", "Walljumps", "Can Walljump", "Jab Counter", "Line Info", "Blastzone Left/Right", "Blastzone Up/Down"};

static const char *LabValues_InfoSizeText[] = {"Small", "Medium", "Large"};
static float LabValues_InfoSizes[] = {0.7, 0.85, 1.0};

static const char *LabValues_InfoPresets[] = {"None", "State", "Ledge", "Damage"};
static int LabValues_InfoPresetStates[][OPTINF_ROW_COUNT] = {
    // None
    { 0 },

    // State
    {
        INFDISP_STATE,
        INFDISP_FRAME,
    },

    // Ledge
    {
        INFDISP_STATE,
        INFDISP_FRAME,
        INFDISP_SYSLSTICK,
        INFDISP_ENGLSTICK,
        INFDISP_INTANGREMAIN,
        INFDISP_ECBLOCK,
        INFDISP_ECBBOT,
        INFDISP_NONE,
    },

    // Damage
    {
        INFDISP_STATE,
        INFDISP_FRAME,
        INFDISP_SELFVEL,
        INFDISP_KBVEL,
        INFDISP_TOTALVEL,
        INFDISP_HITSTOP,
        INFDISP_HITSTUN,
        INFDISP_SHIELDSTUN,
    },
};

// copied from LabOptions_InfoDisplayDefault in Event_Init
static EventOption LabOptions_InfoDisplayHMN[OPTINF_COUNT];
static EventOption LabOptions_InfoDisplayCPU[OPTINF_COUNT];

static EventOption LabOptions_InfoDisplayDefault[OPTINF_COUNT] = {
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_InfoPresets) / 4,
        .name = "Display Preset",
        .desc = {"Choose between pre-configured selections."},
        .values = LabValues_InfoPresets,

        // set as Lab_ChangeInfoPresetHMN/CPU after memcpy.
        .OnChange = 0,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_InfoSizeText) / 4,
        .val = 1,
        .name = "Size",
        .desc = {"Change the size of the info display window.",
                 "Large is recommended for CRT.",
                 "Medium/Small recommended for Dolphin Emulator."},
        .values = LabValues_InfoSizeText,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_InfoDisplay) / 4,
        .name = "Row 1",
        .desc = {"Adjust what is displayed in this row."},
        .values = LabValues_InfoDisplay,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_InfoDisplay) / 4,
        .name = "Row 2",
        .desc = {"Adjust what is displayed in this row."},
        .values = LabValues_InfoDisplay,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_InfoDisplay) / 4,
        .name = "Row 3",
        .desc = {"Adjust what is displayed in this row."},
        .values = LabValues_InfoDisplay,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_InfoDisplay) / 4,
        .name = "Row 4",
        .desc = {"Adjust what is displayed in this row."},
        .values = LabValues_InfoDisplay,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_InfoDisplay) / 4,
        .name = "Row 5",
        .desc = {"Adjust what is displayed in this row."},
        .values = LabValues_InfoDisplay,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_InfoDisplay) / 4,
        .name = "Row 6",
        .desc = {"Adjust what is displayed in this row."},
        .values = LabValues_InfoDisplay,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_InfoDisplay) / 4,
        .name = "Row 7",
        .desc = {"Adjust what is displayed in this row."},
        .values = LabValues_InfoDisplay,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_InfoDisplay) / 4,
        .name = "Row 8",
        .desc = {"Adjust what is displayed in this row."},
        .values = LabValues_InfoDisplay,
    },
};

static EventMenu LabMenu_InfoDisplayHMN = {
    .name = "HMN Info Display",
    .option_num = sizeof(LabOptions_InfoDisplayHMN) / sizeof(EventOption),
    .options = LabOptions_InfoDisplayHMN,
};

static EventMenu LabMenu_InfoDisplayCPU = {
    .name = "CPU Info Display",
    .option_num = sizeof(LabOptions_InfoDisplayCPU) / sizeof(EventOption),
    .options = LabOptions_InfoDisplayCPU,
};

// CHARACTER RNG MENU --------------------------------------------------------

static const char *LabValues_CharacterRng_Turnip[] =
    { "Default", "Regular Turnip", "Winky Turnip", "Dot Eyes Turnip", "Stitch Face Turnip", "Mr. Saturn", "Bob-omb", "Beam Sword" };
static const char *LabValues_CharacterRng_PeachFSmash[] =
    { "Default", "Golf Club", "Frying Pan", "Tennis Racket" };
static const char *LabValues_CharacterRng_Misfire[] =
    { "Default", "Always Misfire", "Never Misfire" };
static const char *LabValues_CharacterRng_Hammer[] =
    { "Default", "1", "2", "3", "4", "5", "6", "7", "8", "9" };
static const char *LabValues_CharacterRng_NanaThrow[] =
    { "Default", "Forward Throw", "Backward Throw", "Up Throw", "Down Throw", "Forward/Down Throw" };
    
static EventOption LabOptions_CharacterRngPeach[] = {
    {
        .kind = OPTKIND_STRING,
        .name = "Peach Turnip",
        .desc = {"Choose the turnip or item Peach will pull."},
        .value_num = countof(LabValues_CharacterRng_Turnip),
        .values = LabValues_CharacterRng_Turnip,
        .OnChange = Lab_ChangeCharacterRng_Turnip,
    },
    {
        .kind = OPTKIND_STRING,
        .name = "Peach Forward Smash",
        .desc = {"Choose what Peach will use in her Forward Smash."},
        .value_num = countof(LabValues_CharacterRng_PeachFSmash),
        .values = LabValues_CharacterRng_PeachFSmash,
        .OnChange = Lab_ChangeCharacterRng_PeachFSmash,
    },
};
static EventOption LabOptions_CharacterRngLuigi[] = {
    {
        .kind = OPTKIND_STRING,
        .name = "Luigi Misfire",
        .desc = {"Choose if Luigi's SideB will misfire."},
        .value_num = countof(LabValues_CharacterRng_Misfire),
        .values = LabValues_CharacterRng_Misfire,
        .OnChange = Lab_ChangeCharacterRng_Misfire,
    },
};
static EventOption LabOptions_CharacterRngGnW[] = {
    {
        .kind = OPTKIND_STRING,
        .name = "GnW Hammer",
        .desc = {"Choose Game and Watch's SideB number."},
        .value_num = countof(LabValues_CharacterRng_Hammer),
        .values = LabValues_CharacterRng_Hammer,
        .OnChange = Lab_ChangeCharacterRng_Hammer,
    },
};
static EventOption LabOptions_CharacterRngIcies[] = {
    {
        .kind = OPTKIND_STRING,
        .name = "Nana Throw",
        .desc = {"Choose Nana's throw direction."},
        .value_num = countof(LabValues_CharacterRng_NanaThrow),
        .values = LabValues_CharacterRng_NanaThrow,
        .OnChange = Lab_ChangeCharacterRng_NanaThrow,
    }
};

#define OPTCHARRNG_MAXCOUNT 8
static EventMenu LabMenu_CharacterRng = {
    .name = "Character RNG",
    .options = (EventOption[OPTCHARRNG_MAXCOUNT]){},
};

// CHARACTER RNG OPTIONS TABLE --------------------------------------------------------

typedef struct CharacterRngOptions {
    int len;
    EventOption *options;
} CharacterRngOptions;

static const CharacterRngOptions character_rng_options[FTKIND_SANDBAG] = {
    [FTKIND_PEACH] = { countof(LabOptions_CharacterRngPeach), LabOptions_CharacterRngPeach },
    [FTKIND_POPO] = { countof(LabOptions_CharacterRngIcies), LabOptions_CharacterRngIcies },
    [FTKIND_GAW] = { countof(LabOptions_CharacterRngGnW), LabOptions_CharacterRngGnW },
    [FTKIND_LUIGI] = { countof(LabOptions_CharacterRngLuigi), LabOptions_CharacterRngLuigi },
};

// STAGE MENUS -----------------------------------------------------------

// STAGE MENU STADIUM --------------------------------------------------------

enum stage_stadium_option
{
    OPTSTAGE_STADIUM_TRANSFORMATION,
    OPTSTAGE_STADIUM_COUNT,
};

static const char *LabValues_StadiumTransformation[] = { "Normal", "Fire", "Grass", "Rock", "Water" };

static EventOption LabOptions_Stage_Stadium[OPTSTAGE_STADIUM_COUNT] = {{
    .kind = OPTKIND_STRING,
    .value_num = sizeof(LabValues_StadiumTransformation) /
                 sizeof(*LabValues_StadiumTransformation),
    .name = "Transformation",
    .desc = {"Choose and hold a Pokemon Stadium form.",
             "Resume play to transform; works with Hazards Off.",
             "Changing forms returns through Normal first."},
    .values = LabValues_StadiumTransformation,
    .OnChange = Lab_ChangeStadiumTransformation,
}};

static EventMenu LabMenu_Stage_Stadium = {
    .name = "Stage Options",
    .option_num = sizeof(LabOptions_Stage_Stadium) / sizeof(EventOption),
    .options = LabOptions_Stage_Stadium,
};

// STAGE MENU FOD --------------------------------------------------------

enum stage_fod_option
{
    OPTSTAGE_FOD_PLAT_HEIGHT_LEFT,
    OPTSTAGE_FOD_PLAT_HEIGHT_RIGHT,
    OPTSTAGE_FOD_COUNT,
};

/* Random, Hidden, then every height the game can stop a platform at, in the Y
 * you stand at on it (see src/fountain.h). */
static EventOption LabOptions_Stage_FOD[OPTSTAGE_FOD_COUNT] = {
    {
        .kind = OPTKIND_STRING,
        .value_num = FOUNTAIN_CHOICE_COUNT,
        .name = "Left Platform Height",
        .desc = {"Hold the left platform at one height.",
                 "Random moves it as in a match; Hidden sinks it.",
                 "12.375 to 27.375, the Y you stand at on it.",
                 "It starts at 16.125 and resurfaces at 19.875."},
        .values = Fountain_Labels,
        .OnChange = Lab_ChangeFountainPlatform,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = FOUNTAIN_CHOICE_COUNT,
        .name = "Right Platform Height",
        .desc = {"Hold the right platform at one height.",
                 "Random moves it as in a match; Hidden sinks it.",
                 "12.375 to 27.375, the Y you stand at on it.",
                 "It starts at 22.125 and resurfaces at 19.875."},
        .values = Fountain_Labels,
        .OnChange = Lab_ChangeFountainPlatform,
    }
};

static EventMenu LabMenu_Stage_FOD = {
    .name = "Stage Options",
    .option_num = sizeof(LabOptions_Stage_FOD) / sizeof(EventOption),
    .options = LabOptions_Stage_FOD,
};

// STAGE MENU YOSHI'S STORY -------------------------------------------------

enum stage_story_option
{
    OPTSTAGE_STORY_RANDALL_ON, /* The Lab's own, unsaved: Randall himself. */
    OPTSTAGE_STORY_RANDALL,
    OPTSTAGE_STORY_RANDALL_TIMER,
    OPTSTAGE_STORY_COUNT,
};

static EventOption LabOptions_Stage_Story[OPTSTAGE_STORY_COUNT] = {{
    .kind = OPTKIND_TOGGLE,
    .val = 1,
    .val_prev = 1,
    .name = "Randall",
    .desc = {"Randall, the moving cloud. On by default, even",
             "with Hazards Off. Off hides him and his platform,",
             "but he keeps his timing, so the Randall Timer",
             "Minimap still shows where he is."},
    .OnChange = Lab_ChangeRandallOn,
}, {
    .kind = OPTKIND_TOGGLE,
    .name = TM_GLOBAL_RANDALL_NAME,
    .desc = {"Always show Randall's platform and cloud,",
             "even while it passes behind the stage.",
             "Shares the Global Overlays & Gameplay setting."},
    .OnChange = Lab_ChangeRandallOverlay,
}, {
    .kind = OPTKIND_TOGGLE,
    .name = TM_GLOBAL_RANDALL_TIMER_NAME,
    .desc = {"A red arrow follows Randall around a track through",
             "the match timer, behind the numbers while Randall",
             "is behind the stage. Shares the Global setting."},
    .OnChange = Lab_ChangeRandallTimer,
}};

static EventMenu LabMenu_Stage_Story = {
    .name = "Stage Options",
    .option_num = sizeof(LabOptions_Stage_Story) / sizeof(EventOption),
    .options = LabOptions_Stage_Story,
};

// STAGE MENU TABLE --------------------------------------------------------

static EventMenu *stage_menus[] = {
    0,                          // GRKINDEXT_DUMMY,
    0,                          // GRKINDEXT_TEST,
    &LabMenu_Stage_FOD,         // GRKINDEXT_IZUMI,
    &LabMenu_Stage_Stadium,     // GRKINDEXT_PSTAD,
    0,                          // GRKINDEXT_CASTLE,
    0,                          // GRKINDEXT_KONGO,
    0,                          // GRKINDEXT_ZEBES,
    0,                          // GRKINDEXT_CORNERIA,
    &LabMenu_Stage_Story,       // GRKINDEXT_STORY,
    0,                          // GRKINDEXT_ONETT,
    0,                          // GRKINDEXT_MUTECITY,
    0,                          // GRKINDEXT_RCRUISE,
    0,                          // GRKINDEXT_GARDEN,
    0,                          // GRKINDEXT_GREATBAY,
    0,                          // GRKINDEXT_SHRINE,
    0,                          // GRKINDEXT_KRAID,
    0,                          // GRKINDEXT_YOSTER,
    0,                          // GRKINDEXT_GREENS,
    0,                          // GRKINDEXT_FOURSIDE,
    0,                          // GRKINDEXT_MK1,
    0,                          // GRKINDEXT_MK2,
    0,                          // GRKINDEXT_AKANEIA,
    0,                          // GRKINDEXT_VENOM,
    0,                          // GRKINDEXT_PURA,
    0,                          // GRKINDEXT_BIGBLUE,
    0,                          // GRKINDEXT_ICEMT,
    0,                          // GRKINDEXT_ICETOP,
    0,                          // GRKINDEXT_FLATZONE,
    0,                          // GRKINDEXT_OLDPU,
    0,                          // GRKINDEXT_OLDSTORY,
    0,                          // GRKINDEXT_OLDKONGO,
    0,                          // GRKINDEXT_BATTLE,
    0,                          // GRKINDEXT_FD,
};

// CUSTOM OSDS MENU --------------------------------------------------------------

enum custom_osds_option
{
    OPTCUSTOMOSD_ADD,

    OPTCUSTOMOSD_FIRST_CUSTOM,
    OPTCUSTOMOSD_MAX_ADDED = 8,
    OPTCUSTOMOSD_MAX_COUNT = OPTCUSTOMOSD_FIRST_CUSTOM + OPTCUSTOMOSD_MAX_ADDED,
};

static EventOption LabOptions_CustomOSDs[OPTCUSTOMOSD_MAX_COUNT] = {
    {
        .kind = OPTKIND_FUNC,
        .name = "Add Custom OSD",
        .desc = {"Add a new OSD based on the player's",
                 "current action state."},
        .OnSelect = Lab_AddCustomOSD,
    },
    { .disable = true },
    { .disable = true },
    { .disable = true },
    { .disable = true },
    { .disable = true },
    { .disable = true },
    { .disable = true },
    { .disable = true },
};

static EventMenu LabMenu_CustomOSDs = {
    .name = "Custom OSDs",
    .option_num = OPTCUSTOMOSD_MAX_COUNT,
    .options = LabOptions_CustomOSDs,
};

static u8 LabOSD_ID[] = {
    OSD_Wavedash,
    OSD_LCancel,
    OSD_ActOoS,
    OSD_Dashback,
    OSD_FighterSpecificTech,
    OSD_Powershield,
    OSD_SDI,
    OSD_LockoutTimers,
    OSD_RollAirdodgeInterrupt,
    OSD_BoostGrab,
    OSD_ActOoWait,
    OSD_ActOoAirborne,
    OSD_ActOoJumpSquat,
    OSD_Fastfall,
    OSD_FrameAdvantage,
    OSD_ComboCounter,
    OSD_GrabBreakout,
    OSD_Ledge,
    OSD_ActOoHitstun,
};

// Must match LabOSD_ID order
static const char *LabOSD_ColorNames[] = { TM_OSD_COLOR_NAMES };
// Appended after OSD Display so the existing TM_SETTINGS_OSDS + N rows keep their indices.
#define LABOSD_ACT_OO_ATTACK (TM_SETTINGS_OSDS + 11)
#define LABOSD_INVINCIBILITY_ENDING (TM_SETTINGS_OSDS + 12)
#define LABOSD_TRAILS_TRANSLUCENT (TM_SETTINGS_OSDS + 13)
#define LABOSD_THREAT_LINES (TM_SETTINGS_OSDS + 14)
#define LABOSD_THREAT_LINES_YOU (TM_SETTINGS_OSDS + 15)
#define LABOSD_TRAILS_BEHIND (TM_SETTINGS_OSDS + 16)
#define LABOSD_FULL_CHARGE (TM_SETTINGS_OSDS + 17)
#define LABOSD_HOP_LINES_YOU (TM_SETTINGS_OSDS + 18)
#define LABOSD_UPB_OVERLAY_YOU (TM_SETTINGS_OSDS + 19)
static EventOption LabOptions_OSDs[] = {
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_COLOR_COUNT,
        .values = LabOSD_ColorNames,
        .name = "Wavedash",
        .OnChange = Lab_ChangeOSDs,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_COLOR_COUNT,
        .values = LabOSD_ColorNames,
        .name = "L-Cancel",
        .OnChange = Lab_ChangeOSDs,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_COLOR_COUNT,
        .values = LabOSD_ColorNames,
        .name = "Act OoS Frame",
        .OnChange = Lab_ChangeOSDs,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_COLOR_COUNT,
        .values = LabOSD_ColorNames,
        .name = "Dashback",
        .OnChange = Lab_ChangeOSDs,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_COLOR_COUNT,
        .values = LabOSD_ColorNames,
        .name = "Fighter-specific Tech",
        .OnChange = Lab_ChangeOSDs,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_COLOR_COUNT,
        .values = LabOSD_ColorNames,
        .name = "Powershield Frame",
        .OnChange = Lab_ChangeOSDs,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_COLOR_COUNT,
        .values = LabOSD_ColorNames,
        .name = "SDI Inputs",
        .OnChange = Lab_ChangeOSDs,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_COLOR_COUNT,
        .values = LabOSD_ColorNames,
        .name = "Lockout Timers",
        .OnChange = Lab_ChangeOSDs,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_COLOR_COUNT,
        .values = LabOSD_ColorNames,
        .name = "Item Throw Interrupts",
        .OnChange = Lab_ChangeOSDs,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_COLOR_COUNT,
        .values = LabOSD_ColorNames,
        .name = "Boost Grab",
        .OnChange = Lab_ChangeOSDs,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_COLOR_COUNT,
        .values = LabOSD_ColorNames,
        .name = "Act OoWait",
        .OnChange = Lab_ChangeOSDs,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_COLOR_COUNT,
        .values = LabOSD_ColorNames,
        .name = "Act OoJump",
        .OnChange = Lab_ChangeOSDs,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_COLOR_COUNT,
        .values = LabOSD_ColorNames,
        .name = "Jump Cancel Timing",
        .OnChange = Lab_ChangeOSDs,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_COLOR_COUNT,
        .values = LabOSD_ColorNames,
        .name = "Fastfall Timing",
        .OnChange = Lab_ChangeOSDs,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_COLOR_COUNT,
        .values = LabOSD_ColorNames,
        .name = "Frame Advantage",
        .OnChange = Lab_ChangeOSDs,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_COLOR_COUNT,
        .values = LabOSD_ColorNames,
        .name = "Combo Counter",
        .OnChange = Lab_ChangeOSDs,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_COLOR_COUNT,
        .values = LabOSD_ColorNames,
        .name = "Grab Breakout",
        .OnChange = Lab_ChangeOSDs,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_COLOR_COUNT,
        .values = LabOSD_ColorNames,
        .name = "Ledgedash Info",
        .OnChange = Lab_ChangeOSDs,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = TM_COLOR_COUNT,
        .values = LabOSD_ColorNames,
        .name = "Act OoHitstun",
        .OnChange = Lab_ChangeOSDs,
    },
    {
        .kind = OPTKIND_STRING, .name = TM_GLOBAL_ASMASH_RELEASE_NAME,
        .value_num = TM_COLOR_COUNT, .values = LabOSD_ColorNames, .OnChange = Lab_ChangeOSDs,
        .desc = {"Time your A-button release after starting a smash.", "1f is fastest; C-stick and automatic full charge are excluded."},
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = TM_GLOBAL_CPU_OSDS_OFF_NAME,
        .desc = {"Hide messages belonging to CPU players in every match.", "Preserves individual OSD choices and player messages."},
        .OnChange = Lab_ChangeOSDsOff,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = TM_GLOBAL_OSDS_OFF_NAME,
        .desc = {"Hide global OSD messages without clearing their colors.", "Trails and event feedback remain active."},
        .OnChange = Lab_ChangeOSDsOff,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = TM_GLOBAL_TRAIL_VERY_FAST_NAME,
        .desc = {"Enable Very Fast trails in every gameplay match.", "Hitbox Trails See-Thru makes them translucent."},
        .OnChange = Lab_ChangeGlobalVeryFast,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = TM_GLOBAL_TRAIL_INSTANT_NAME,
        .desc = {"Show only current-frame hitboxes in every match.", "Very Fast takes precedence when both are On.", "Hitbox Trails See-Thru makes them translucent."},
        .OnChange = Lab_ChangeGlobalInstant,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = TM_GLOBAL_MISSED_LCANCEL_NAME,
        .desc = {"Pulse red throughout uncancelled aerial landing lag.", "Actionable Yellow/Green takes priority over this flash."},
        .OnChange = Lab_ChangeGlobalCue,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = TM_GLOBAL_RUN_TURN_NAME,
        .desc = {"Pulse red throughout the Run Turnaround state.", "Standing and dash turns do not trigger this flash."},
        .OnChange = Lab_ChangeGlobalCue,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = TM_GLOBAL_ACTION_CUES_NAME,
        .desc = {"Yellow: last two blocked frames. Green: recovery completes.", "Green lasts two frames, even if you start your next action.", "Covers landings, aerials and ordinary grounded attacks."},
        .OnChange = Lab_ChangeGlobalCue,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = TM_GLOBAL_INFINITE_SHIELDS_NAME,
        .desc = {"Keep all players' and CPUs' shields at full health.", "Overrides event-local shield health while On."},
        .OnChange = Lab_ChangeGlobalCue,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = TM_GLOBAL_INVINCIBILITY_NAME,
        .desc = {"Show protected fighters in their translucent trail color.", "Includes Nana Up-B, counters, dodges, ledge and Yoshi armor.", "Actionable Yellow/Green takes priority while active."},
        .OnChange = Lab_ChangeGlobalCue,
    },
    {
        .kind = OPTKIND_MENU, .name = "OSD Display", .menu = &LabMenu_OSDDisplay,
        .desc = {"Choose Recent, Fixed Grid or Practice Panel.", "Stable styles retain results; paused L/R changes page."},
    },
    {
        .kind = OPTKIND_STRING, .name = TM_GLOBAL_ACT_OO_ATTACK_NAME,
        .value_num = TM_COLOR_COUNT, .values = LabOSD_ColorNames, .OnChange = Lab_ChangeOSDs,
        .desc = {"Frames to act once a grounded attack or throw is actionable.", "1f = first frame. Includes Wait after the animation ends."},
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = TM_GLOBAL_INVINCIBILITY_ENDING_NAME,
        .desc = {"Last 8 invincible frames: 4 red, then 4 yellow.", "Same colors for everyone. Works with or without the Overlay.", "Ledge, respawn, dodges and techs; not counters or armor."},
        .OnChange = Lab_ChangeGlobalCue,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = TM_GLOBAL_TRAIL_TRANSLUCENT_NAME,
        .desc = {"Draws the global Very Fast or Instant trails translucent.", "Fighters stay visible through busy trails.", "Does nothing while both trails are Off."},
        .OnChange = Lab_ChangeGlobalTranslucent,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = TM_GLOBAL_THREAT_LINES_NAME,
        .desc = {"How far every fighter but yours dashes (teal), short hops",
                 "(sky blue) and full hops (gray), and drops through (blue).",
                 "On every floor it reaches, each hop shortest to farthest."},
        .OnChange = Lab_ChangeGlobalCue,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = TM_GLOBAL_THREAT_LINES_YOU_NAME,
        .desc = {"Threat Range Lines for human players: you, not the CPUs.",
                 "Teal dash, sky blue short hop, gray full hop, blue drop.",
                 "Threat Lines (Opps) adds everyone else's while it's On."},
        .OnChange = Lab_ChangeGlobalCue,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = TM_GLOBAL_TRAIL_BEHIND_NAME,
        .desc = {"Draws the global Very Fast or Instant trails behind fighters.",
                 "You see the move itself, with the trail around it.",
                 "Does nothing while both trails are Off."},
        .OnChange = Lab_ChangeGlobalBehind,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = TM_GLOBAL_FULL_CHARGE_NAME,
        .desc = {"Every charge move comes out fully charged, for everyone.",
                 "Samus, DK, Mewtwo, Sheik, Marth, Roy, the Links, Luigi,",
                 "Pikachu, Pichu, Puff, Ness, Zelda and Kirby's copies."},
        .OnChange = Lab_ChangeGlobalCue,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = TM_GLOBAL_HOP_LINES_YOU_NAME,
        .desc = {"Lines at the top of your character at the peak of a short",
                 "hop and a full hop, off the floor and each platform, and",
                 "dots for your highest double jump. Legal stages only."},
        .OnChange = Lab_ChangeGlobalCue,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = TM_GLOBAL_UPB_OVERLAY_YOU_NAME,
        .desc = {"Your up-B's sweetspots at both ledges, as in Up-B",
                 "Sweetspot: up-B from the blue ring or dot and you grab",
                 "the ledge at the white X. Legal stages only."},
        .OnChange = Lab_ChangeGlobalCue,
    },
};

static EventMenu LabMenu_OSDs = {
    .name = "Global Settings",
    .option_num = sizeof(LabOptions_OSDs) / sizeof(EventOption),
    .options = LabOptions_OSDs,
};
static const char *LabOSD_LayoutNames[] = { TM_OSD_LAYOUT_NAMES };
static const char *LabOSD_PositionNames[] = {"HUD", "Sides", "Top Left", "Top Right"};
static EventOption LabOptions_OSDDisplay[] = {
    {.kind = OPTKIND_STRING, .name = "Display Style", .value_num = TM_OSD_LAYOUT_COUNT,
     .values = LabOSD_LayoutNames, .OnChange = Lab_ChangeOSDDisplay,
     .desc = {"Recent slides; Fixed reserves grid cells.", "Practice Panel keeps compact rows and timing history."}},
    {.kind = OPTKIND_STRING, .name = "Recent Position", .value_num = 4,
     .values = LabOSD_PositionNames, .OnChange = Lab_ChangeOSDDisplay,
     .desc = {"Anchor for the Recent queue; stable styles use the top left."}},
    {.kind = OPTKIND_INFO, .name = "L/R: OSD Page",
     .desc = {"Use L/R while paused to choose a page.", "The OSD footer shows the page after unpausing.", "Pages never rotate automatically."}},
};
static EventMenu LabMenu_OSDDisplay = {.name = "OSD Display", .option_num = countof(LabOptions_OSDDisplay),
    .options = LabOptions_OSDDisplay};

// ACTION LOG --------------------------------------------------------------

static u8 action_log[35];
static u32 action_log_cur = countof(action_log); // start disabled

#define ACTION_LOG_MAX 10

enum action_log_option {
    OPTACTIONLOG_NUMBER,
    OPTACTIONLOG_ACTION,
    OPTACTIONLOG_STATE,
    OPTACTIONLOG_FRAME,
    OPTACTIONLOG_LSTICK_X,
    OPTACTIONLOG_LSTICK_Y,
    OPTACTIONLOG_FASTFALL,
    OPTACTIONLOG_IASA,

    OPTACTIONLOG_COUNT
};

static EventOption LabOptions_ActionLog[ACTION_LOG_MAX][OPTACTIONLOG_COUNT];

static char action_log_state_name_buffers[ACTION_LOG_MAX][32];

static const char *LabValues_ActionLogBehaviour[ACTION_LOG_MAX] = {
    "Start Log",
    "Red",
    "Green",
    "Blue",
    "Yellow",
    "Orange",
    "Cyan",
    "Purple",
    "White",
    "Grey"
};

static GXColor action_colors[ACTION_LOG_MAX] = {
    { 0x2a, 0x2a, 0x2a, 0xb4 }, // none
    { 0xd5, 0x4e, 0x53, 0xb4 }, // red
    { 0xb9, 0xca, 0x4a, 0xb4 }, // green
    { 0x7a, 0xa6, 0xda, 0xb4 }, // blue
    { 0xe7, 0xc5, 0x47, 0xb4 }, // yellow
    { 0xe7, 0x8c, 0x45, 0xb4 }, // orange
    { 0x70, 0xc0, 0xb1, 0xb4 }, // cyan
    { 0xc3, 0x97, 0xd8, 0xb4 }, // purple
    { 0xea, 0xea, 0xea, 0xb4 }, // white
    { 0x96, 0x98, 0x96, 0xb4 }, // grey
};

static EventOption LabOptions_ActionLog_Default[OPTACTIONLOG_COUNT] = {
    {
        .kind = OPTKIND_INT,
        .name = "Action Number",
        .format = "%d",
        .value_min = 1,
        .value_num = ACTION_LOG_MAX,
        .desc = {"What action to set."},
        .OnChange = Lab_ChangeActionNumber,
    },
    {
        .kind = OPTKIND_STRING,
        .name = "Action Behaviour",
        .values = LabValues_ActionLogBehaviour,
        .value_num = countof(LabValues_ActionLogBehaviour),
        .desc = {"What happens when this action registers."},
    },
    {
        .kind = OPTKIND_FUNC,
        .name = "Set State",
        .desc = {"Set the required state for this action."},
        .OnSelect = Lab_SetActionLogState,
    },
    {
        .kind = OPTKIND_INT,
        .value_num = 999,
        .format = "%d",
        .name = "State Frame",
        .desc = {"Set the minimum state frame."},
    },
    {
        .kind = OPTKIND_INT,
        .value_min = -80,
        .value_num = 161,
        .val = 0,
        .format = "%d",
        .name = "Min Stick X",
        .desc = {"Minimum lstick X value for this state to register."},
    },
    {
        .kind = OPTKIND_INT,
        .value_min = -80,
        .value_num = 161,
        .val = 0,
        .format = "%d",
        .name = "Min Stick Y",
        .desc = {"Minimum lstick Y value for this state to register."},
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = "Fastfall",
        .desc = {"Require this state to be in fast fall."},
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = "IASA",
        .desc = {"Require this state to be in IASA."},
    },
};

static EventMenu LabMenu_ActionLog = {
    .name = "Action Log",
    .option_num = sizeof(LabOptions_ActionLog[0]) / sizeof(EventOption),
    .options = LabOptions_ActionLog[0],
};

// HITBOX TRAILS --------------------------------------------------------------

enum hitbox_trails_option
{
    OPTHITBOXTRAILS_ENABLED,
    OPTHITBOXTRAILS_DECAY,
    OPTHITBOXTRAILS_INFO,

    OPTHITBOXTRAILS_COUNT
};

static const char *LabOptions_HitboxTrailDecay[] = { TM_TRAIL_DECAY_LABELS };

static EventOption LabOptions_HitboxTrails[OPTHITBOXTRAILS_COUNT] = {
    {
        .kind = OPTKIND_TOGGLE,
        .name = "Enable (local)",
        .desc = {"Enable trails when every global trail is Off."},
        .OnChange = Lab_ChangeHitboxTrails,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = countof(LabOptions_HitboxTrailDecay),
        .name = "Decay",
        .desc = {"How quickly the hitbox will fade away."},
        .values = LabOptions_HitboxTrailDecay,
        .OnChange = Lab_ChangeHitboxTrails,
    },
    {
        .kind = OPTKIND_INFO,
        .name = "Global: Off",
        .desc = {"Global trails, opaque or translucent, override local.", "Both On draws the Very Fast union once.", "Change global trails in the OSD menu."},
    },
};

static EventMenu LabMenu_HitboxTrails = {
    .name = "Hitbox Trails",
    .option_num = countof(LabOptions_HitboxTrails),
    .options = LabOptions_HitboxTrails,
};

// CPU MENU --------------------------------------------------------------

enum cpu_behave
{
    CPUBEHAVE_STAND,
    CPUBEHAVE_SHIELD,
    CPUBEHAVE_CROUCH,
    CPUBEHAVE_JUMP,
    CPUBEHAVE_POWERSHIELD,

    CPUBEHAVE_COUNT
};

enum cpu_sdi
{
    CPUSDI_RANDOM,
    CPUSDI_NONE,

    CPUSDI_COUNT
};

enum cpu_tdi
{
    CPUTDI_RANDOM,
    CPUTDI_IN,
    CPUTDI_OUT,
    CPUTDI_NATURAL,
    CPUTDI_CUSTOM,
    CPUTDI_RANDOM_CUSTOM,
    CPUTDI_NONE,
    CPUTDI_AMBIGUOUS,
    CPUTDI_AMBIGUOUS_MIXUP,
    CPUTDI_NUM,

    CPUTDI_COUNT
};

enum cpu_shield_angle
{
    CPUSHIELDANG_NONE,
    CPUSHIELDANG_UP,
    CPUSHIELDANG_TOWARD,
    CPUSHIELDANG_DOWN,
    CPUSHIELDANG_AWAY,

    CPUSHIELDANG_COUNT
};

enum cpu_tech
{
    CPUTECH_RANDOM,
    CPUTECH_NEUTRAL,
    CPUTECH_AWAY,
    CPUTECH_TOWARDS,
    CPUTECH_NONE,

    CPUTECH_COUNT
};

enum cpu_getup
{
    CPUGETUP_RANDOM,
    CPUGETUP_STAND,
    CPUGETUP_AWAY,
    CPUGETUP_TOWARD,
    CPUGETUP_ATTACK,

    CPUGETUP_COUNT
};
enum cpu_state
{
    CPUSTATE_START,
    CPUSTATE_GRABBED,
    CPUSTATE_SDI,
    CPUSTATE_TDI,
    CPUSTATE_TECH,
    CPUSTATE_GETUP,
    CPUSTATE_COUNTER,
    CPUSTATE_RECOVER,
    CPUSTATE_NONE,

    CPUSTATE_COUNT
};

enum cpu_mash
{
    CPUMASH_NONE,
    CPUMASH_MED,
    CPUMASH_HIGH,
    CPUMASH_PERFECT,

    CPUMASH_COUNT
};

enum cpu_grab_release
{
    CPUGRABRELEASE_GROUNDED,
    CPUGRABRELEASE_AIRBORN,

    CPUGRABRELEASE_COUNT
};

enum cpu_inf_shield {
    CPUINFSHIELD_OFF,
    CPUINFSHIELD_UNTIL_HIT,
    CPUINFSHIELD_ON,

    CPUINFSHIELD_COUNT
};

enum asdi
{
    ASDI_AUTO,
    ASDI_AWAY,
    ASDI_TOWARD,
    ASDI_LEFT,
    ASDI_RIGHT,
    ASDI_UP,
    ASDI_DOWN,

    ASDI_COUNT
};

enum sdi_dir
{
    SDIDIR_AUTO,
    SDIDIR_RANDOM,
    SDIDIR_AWAY,
    SDIDIR_TOWARD,
    SDIDIR_LEFT,
    SDIDIR_RIGHT,
    SDIDIR_UP,
    SDIDIR_DOWN,

    SDIDIR_COUNT
};

enum controlled_by
{
    CTRLBY_NONE,
    CTRLBY_PORT_1,
    CTRLBY_PORT_2,
    CTRLBY_PORT_3,
    CTRLBY_PORT_4,

    CTRLBY_COUNT,
};

enum cpu_option
{
    OPTCPU_PCNT,
    OPTCPU_LOCKPCNT,
    OPTCPU_TECHOPTIONS,
    OPTCPU_TDI,
    OPTCPU_CUSTOMTDI,
    OPTCPU_SDINUM,
    OPTCPU_SDIDIR,
    OPTCPU_ASDI,
    OPTCPU_BEHAVE,
    OPTCPU_CTRGRND,
    OPTCPU_CTRAIR,
    OPTCPU_CTRSHIELD,
    OPTCPU_CTRFRAMES,
    OPTCPU_CTRADV,
    OPTCPU_SHIELD,
    OPTCPU_SHIELDHEALTH,
    OPTCPU_SHIELDDIR,
    OPTCPU_INTANG,
    OPTCPU_MASH,
    OPTCPU_GRABRELEASE,
    OPTCPU_SET_POS,
    OPTCPU_CTRL_BY,
    OPTCPU_FREEZE,
    OPTCPU_RECOVERY,

    OPTCPU_COUNT
};

static const char *LabValues_Shield[] = {"Off", "On Until Hit", "On"};
static const char *LabValues_ShieldDir[] = {"Neutral", "Up", "Towards", "Down", "Away"};
static const char *LabValues_CPUBehave[] = {"Stand", "Shield", "Crouch", "Jump", "Powershield"};
static const char *LabValues_TDI[] = {"Random", "Inwards", "Outwards", "Natural", "Custom", "Random Custom", "None",
    "Ambiguous Only", "Ambiguous Mixup"};
static const char *LabValues_ASDI[] = {"Auto", "Away", "Towards", "Left", "Right", "Up", "Down"};
static const char *LabValues_SDIDir[] = {"Auto", "Random", "Away", "Towards", "Left", "Right", "Up", "Down"};
static const char *LabValues_Tech[] = {"Random", "In Place", "Away", "Towards", "None"};
static const char *LabValues_Getup[] = {"Random", "Stand", "Away", "Towards", "Attack"};
static const char *LabValues_GrabEscape[] = {"None", "Medium", "High", "Perfect"};
static const char *LabValues_GrabRelease[] = {"Grounded", "Airborn"};
static const char *LabValues_CPUControlledBy[] = {"None", "Port 1", "Port 2", "Port 3", "Port 4"};

static const EventOption LabOptions_CPU_MoveCPU = {
    .kind = OPTKIND_FUNC,
    .name = "Move CPU",
    .desc = {"Manually set the CPU's position."},
    .OnSelect = Lab_StartMoveCPU,
};

static const EventOption LabOptions_CPU_FinishMoveCPU = {
    .kind = OPTKIND_FUNC,
    .name = "Finish Moving CPU",
    .desc = {"Finish setting the CPU's position."},
    .OnSelect = Lab_FinishMoveCPU,
};

static EventOption LabOptions_CPU[OPTCPU_COUNT] = {
    {
        .kind = OPTKIND_INT,
        .value_num = 999,
        .name = "CPU Percent",
        .desc = {"Adjust the CPU's percent."},
        .format = "%d%%",
        .OnChange = Lab_ChangeCPUPercent,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = "Lock CPU Percent",
        .desc = {"Locks CPU percent to current percent"},
        .OnChange = Lab_ChangeCPULockPercent,
    },
    {
        .kind = OPTKIND_MENU,
        .menu = &LabMenu_Tech,
        .name = "Tech Options",
        .desc = {"Configure CPU Tech Behavior."},
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_TDI) / 4,
        .name = "Trajectory DI",
        .desc = {"Adjust how the CPU will alter their knockback",
                 "trajectory. Ambiguous Only: just enough to land",
                 "behind you. Ambiguous Mixup: that or no DI."},
        .values = LabValues_TDI,
    },
    {
        .kind = OPTKIND_FUNC,
        .name = "Custom TDI",
        .desc = {"Create custom trajectory DI values for the",
                 "CPU to perform."},
        .OnSelect = Lab_SelectCustomTDI,
    },
    {
        .kind = OPTKIND_INT,
        .value_num = 8,
        .name = "Smash DI Amount",
        .desc = {"Adjust how often the CPU will alter their position",
                 "during hitstop."},
        .format = "%df",
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_SDIDir) / 4,
        .name = "Smash DI Direction",
        .desc = {"Adjust the direction in which the CPU will alter ",
                 "their position during hitstop."},
        .values = LabValues_SDIDir,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_ASDI) / 4,
        .name = "ASDI",
        .desc = {"Set CPU C-stick ASDI direction"},
        .values = LabValues_ASDI,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_CPUBehave) / 4,
        .name = "Behavior",
        .desc = {"Adjust the CPU's default action."},
        .values = LabValues_CPUBehave,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_CounterGround) / 4,
        .val = 1,
        .name = "Counter Action (Ground)",
        .desc = {"Select the action to be performed after a",
                 "grounded CPU's hitstun ends."},
        .values = LabValues_CounterGround,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_CounterAir) / 4,
        .val = 4,
        .name = "Counter Action (Air)",
        .desc = {"Select the action to be performed after an",
                 "airborne CPU's hitstun ends."},
        .values = LabValues_CounterAir,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_CounterShield) / 4,
        .val = 1,
        .name = "Counter Action (Shield)",
        .desc = {"Select the action to be performed after the",
                 "CPU's shield is hit."},
        .values = LabValues_CounterShield,
    },
    {
        .kind = OPTKIND_INT,
        .value_num = 100,
        .name = "Counter Delay",
        .desc = {"Adjust the amount of actionable frames before ",
                 "the CPU counters."},
        .format = "%df",
    },
    {
        .kind = OPTKIND_MENU,
        .menu = &LabMenu_AdvCounter,
        .name = "Advanced Counter Options",
        .desc = {"More options for adjusting how the CPU counters."},
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_Shield) / 4,
        .val = 1,
        .name = "Infinite Shields",
        .desc = {"Adjust how shield health deteriorates."},
        .values = LabValues_Shield,
    },
    {
        .kind = OPTKIND_INT,
        .val = 60,
        .value_num = 61,
        .name = "Infinite Shields Health",
        .format = "%i",
        .desc = {"Adjust the max shield health when using",
                 "infinite shields."},
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_ShieldDir) / 4,
        .name = "Shield Angle",
        .desc = {"Adjust how CPU angles their shield."},
        .values = LabValues_ShieldDir,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = "Intangibility",
        .desc = {"Toggle the CPU's ability to take damage."},
        .OnChange = Lab_ChangeCPUIntang,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_GrabEscape) / 4,
        .val = CPUMASH_NONE,
        .name = "Grab Escape",
        .desc = {"Adjust how the CPU will attempt to escape",
                 "grabs."},
        .values = LabValues_GrabEscape,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_GrabRelease) / 4,
        .val = CPUGRABRELEASE_GROUNDED,
        .name = "Grab Release",
        .desc = {"Adjust how the CPU will escape grabs."},
        .values = LabValues_GrabRelease,
    },

    // swapped between LabOptions_CPU_MoveCPU and LabOptions_CPU_FinishMoveCPU
    LabOptions_CPU_MoveCPU,

    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_CPUControlledBy) / 4,
        .val = 0,
        .name = "Controlled By",
        .desc = {"Select another port to control the CPU."},
        .values = LabValues_CPUControlledBy,
    },
    {
        .kind = OPTKIND_FUNC,
        .name = "Freeze CPU",
        .desc = {"Freeze the CPU and their hitboxes."},
        .OnSelect = Lab_FreezeCPU,
    },
    {
        .kind = OPTKIND_MENU,
        .menu = 0, // Set in Event_Init
        .name = "Recovery Options",
        .desc = {"Alter the CPU's recovery options."},
    }
};

static EventMenu LabMenu_CPU = {
    .name = "CPU Options",
    .option_num = sizeof(LabOptions_CPU) / sizeof(EventOption),
    .options = LabOptions_CPU,
};

// ADVANCED COUNTER OPTIONS -------------------------------------------------

enum advanced_counter_option {
    OPTCTR_HITNUM,
    OPTCTR_LOGIC,
    
    OPTCTR_CTRGRND,
    OPTCTR_CTRAIR,
    OPTCTR_CTRSHIELD,
    
    OPTCTR_DELAYGRND,
    OPTCTR_DELAYAIR,
    OPTCTR_DELAYSHIELD,
    
    OPTCTR_COUNT,
};

enum counter_logic {
    CTRLOGIC_DEFAULT,
    CTRLOGIC_DISABLED,
    CTRLOGIC_CUSTOM,
    
    CTRLOGIC_COUNT
};

typedef struct CounterInfo {
    int disable;
    int action_id;
    int counter_delay;
} CounterInfo;
CounterInfo GetCounterInfo(void);

static const char *LabValues_CounterLogic[] = {"Default", "Disable", "Custom"};

#define ADV_COUNTER_COUNT 10

static EventOption LabOptions_AdvCounter[ADV_COUNTER_COUNT][OPTCTR_COUNT];

static EventOption LabOptions_AdvCounter_Default[OPTCTR_COUNT] = {
    {
        .kind = OPTKIND_INT,
        .name = "Hit Number",
        .val = 1,
        .value_min = 1,
        .value_num = ADV_COUNTER_COUNT,
        .format = "%d",
        .desc = {"Which hit number to alter."},
        .OnChange = Lab_ChangeAdvCounterHitNumber,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_CounterLogic) / 4,
        .name = "Counter Logic",
        .desc = {"How to alter the counter option.",
                 "Default = use basic counter options.",
                 "Disable = no counter. Custom = custom behavior."},
        .values = LabValues_CounterLogic,
        .OnChange = Lab_ChangeAdvCounterLogic,
    },
    
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_CounterGround) / 4,
        .val = 1,
        .name = "Counter Action (Ground)",
        .desc = {"Select the action to be performed after a",
                 "grounded CPU's hitstun ends."},
        .values = LabValues_CounterGround,
        .disable = 1,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_CounterAir) / 4,
        .val = 4,
        .name = "Counter Action (Air)",
        .desc = {"Select the action to be performed after an",
                 "airborne CPU's hitstun ends."},
        .values = LabValues_CounterAir,
        .disable = 1,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_CounterShield) / 4,
        .val = 1,
        .name = "Counter Action (Shield)",
        .desc = {"Select the action to be performed after the",
                 "CPU's shield is hit."},
        .values = LabValues_CounterShield,
        .disable = 1,
    },
    
    {
        .kind = OPTKIND_INT,
        .value_num = 100,
        .name = "Delay (Ground)",
        .desc = {"Adjust the amount of actionable frames before ",
                 "the CPU counters on the ground."},
        .format = "%df",
        .disable = 1,
    },
    {
        .kind = OPTKIND_INT,
        .value_num = 100,
        .name = "Delay (Air)",
        .desc = {"Adjust the amount of actionable frames before ",
                 "the CPU counters in the air."},
        .format = "%df",
        .disable = 1,
    },
    {
        .kind = OPTKIND_INT,
        .value_num = 100,
        .name = "Delay (Shield)",
        .desc = {"Adjust the amount of actionable frames before ",
                 "the CPU counters in shield."},
        .format = "%df",
        .disable = 1,
    },
};

static EventMenu LabMenu_AdvCounter = {
    .name = "Advanced Counter Options",
    .option_num = sizeof(LabOptions_AdvCounter_Default) / sizeof(EventOption),
    .options = LabOptions_AdvCounter[0],
};

// TECH MENU --------------------------------------------------------------

enum tech_trap {
    TECHTRAP_NONE,
    TECHTRAP_EARLIEST,
    TECHTRAP_LATEST,
};

enum tech_lockout {
    TECHLOCKOUT_EARLIEST,
    TECHLOCKOUT_LATEST,
};

static const char *LabOptions_TechTrap[] = {"Off", "Earliest Tech Input", "Latest Tech Input"};
static const char *LabOptions_TechLockout[] = {"Earliest Tech Input", "Latest Tech Input"};

static int tech_frame_distinguishable[27] = {
     8, // Mario
     4, // Fox
     6, // Captain Falcon
     9, // Donkey Kong
     3, // Kirby
     1, // Bowser
     6, // Link
     8, // Sheik
     8, // Ness
     3, // Peach
     9, // Popo (Ice Climbers)
     9, // Nana (Ice Climbers)
     7, // Pikachu
     6, // Samus
     9, // Yoshi
     3, // Jigglypuff
    16, // Mewtwo
     8, // Luigi
     7, // Marth
     6, // Zelda
     6, // Young Link
     8, // Dr. Mario
     4, // Falco
     8, // Pichu
     3, // Game & Watch
     6, // Ganondorf
     7, // Roy
};

enum tech_option
{
    OPTTECH_TECH,
    OPTTECH_GETUP,
    OPTTECH_INVISIBLE,
    OPTTECH_INVISIBLE_DELAY,
    OPTTECH_SOUND,
    OPTTECH_TRAP,
    OPTTECH_LOCKOUT,

    OPTTECH_TECHINPLACECHANCE,
    OPTTECH_TECHAWAYCHANCE,
    OPTTECH_TECHTOWARDCHANCE,
    OPTTECH_MISSTECHCHANCE,
    OPTTECH_GETUPWAITCHANCE,
    OPTTECH_GETUPSTANDCHANCE,
    OPTTECH_GETUPAWAYCHANCE,
    OPTTECH_GETUPTOWARDCHANCE,
    OPTTECH_GETUPATTACKCHANCE,

    OPTTECH_COUNT
};

static EventOption LabOptions_Tech[OPTTECH_COUNT] = {
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_Tech) / 4,
        .name = "Tech Option",
        .desc = {"Adjust what the CPU will do upon colliding",
                 "with the stage."},
        .values = LabValues_Tech,
        .OnChange = Lab_ChangeTech,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_Getup) / 4,
        .name = "Get Up Option",
        .desc = {"Adjust what the CPU will do after missing",
                 "a tech input."},
        .values = LabValues_Getup,
        .OnChange = Lab_ChangeGetup,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = "Tech Invisibility",
        .desc = {"Toggle the CPU turning invisible during tech","animations."},
    },
    {
        .kind = OPTKIND_INT,
        .value_num = 16,
        .name = "Tech Invisibility Delay",
        .format = "%df",
        .desc = {"Set the delay in frames on tech invisibility."},
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = "Tech Sound",
        .desc = {"Play a sound cue for reacting to techs.",
                 "Only useful on console."},
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabOptions_TechTrap)/sizeof(*LabOptions_TechTrap),
        .name = "Simulate Tech Trap",
        .desc = {"Set a window where the CPU cannot tech",
                 "after being hit out of tumble."},
        .values = LabOptions_TechTrap,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabOptions_TechLockout)/sizeof(*LabOptions_TechLockout),
        .name = "Tech Lockout",
        .desc = {"Prevent the CPU from teching in succession.",
                 "Earliest - as little lockout as possible",
                 "Latest - as much lockout as possible."},
        .values = LabOptions_TechLockout,
    },
    {
        .kind = OPTKIND_INT,
        .value_num = 101,
        .val = 25,
        .name = "Tech in Place Chance",
        .desc = {"Adjust the chance the CPU will tech in place."},
        .format = "%d%%",
        .OnChange = Lab_ChangeTechInPlaceChance,
    },
    {
        .kind = OPTKIND_INT,
        .value_num = 101,
        .val = 25,
        .name = "Tech Away Chance",
        .desc = {"Adjust the chance the CPU will tech away."},
        .format = "%d%%",
        .OnChange = Lab_ChangeTechAwayChance,
    },
    {
        .kind = OPTKIND_INT,
        .value_num = 101,
        .val = 25,
        .name = "Tech Toward Chance",
        .desc = {"Adjust the chance the CPU will tech toward."},
        .format = "%d%%",
        .OnChange = Lab_ChangeTechTowardChance,
    },
    {
        .kind = OPTKIND_INT,
        .value_num = 101,
        .val = 25,
        .name = "Miss Tech Chance",
        .desc = {"Adjust the chance the CPU will miss tech."},
        .format = "%d%%",
        .OnChange = Lab_ChangeMissTechChance,
    },
    {
        .kind = OPTKIND_INT,
        .value_num = 101,
        .val = 0,
        .name = "Miss Tech Wait Chance",
        .desc = {"Adjust the chance the CPU will wait 15 frames",
                 "after a missed tech."},
        .format = "%d%%",
    },
    {
        .kind = OPTKIND_INT,
        .value_num = 101,
        .val = 25,
        .name = "Stand Chance",
        .desc = {"Adjust the chance the CPU will stand."},
        .format = "%d%%",
        .OnChange = Lab_ChangeStandChance,
    },
    {
        .kind = OPTKIND_INT,
        .value_num = 101,
        .val = 25,
        .name = "Roll Away Chance",
        .desc = {"Adjust the chance the CPU will roll away."},
        .format = "%d%%",
        .OnChange = Lab_ChangeRollAwayChance,
    },
    {
        .kind = OPTKIND_INT,
        .value_num = 101,
        .val = 25,
        .name = "Roll Toward Chance",
        .desc = {"Adjust the chance the CPU will roll toward."},
        .format = "%d%%",
        .OnChange = Lab_ChangeRollTowardChance,
    },
    {
        .kind = OPTKIND_INT,
        .value_num = 101,
        .val = 25,
        .name = "Getup Attack Chance",
        .desc = {"Adjust the chance the CPU will getup attack."},
        .format = "%d%%",
        .OnChange = Lab_ChangeGetupAttackChance,
    },
};

static EventMenu LabMenu_Tech = {
    .name = "Tech Options",
    .option_num = sizeof(LabOptions_Tech) / sizeof(EventOption),
    .options = LabOptions_Tech,
};

// PLAYBACK CHANCES MENU -----------------------------------------------------

enum slot_chance_menu
{
    OPTSLOTCHANCE_1,
    OPTSLOTCHANCE_2,
    OPTSLOTCHANCE_3,
    OPTSLOTCHANCE_4,
    OPTSLOTCHANCE_5,
    OPTSLOTCHANCE_6,
    OPTSLOTCHANCE_PERCENT,
    OPTSLOTCHANCE_COUNT
};

static EventOption LabOptions_SlotChancesHMN[OPTSLOTCHANCE_COUNT] = {
    {
        .kind = OPTKIND_INT,
        .name = "Slot 1",
        .desc = {"Chance of slot 1 occuring."},
        .format = "%d%%",
        .value_num = 101,
        .disable = 1,
        .OnChange = Lab_ChangeSlot1ChanceHMN,
    },
    {
        .kind = OPTKIND_INT,
        .name = "Slot 2",
        .desc = {"Chance of slot 2 occuring."},
        .format = "%d%%",
        .value_num = 101,
        .disable = 1,
        .OnChange = Lab_ChangeSlot2ChanceHMN,
    },
    {
        .kind = OPTKIND_INT,
        .name = "Slot 3",
        .desc = {"Chance of slot 3 occuring."},
        .format = "%d%%",
        .value_num = 101,
        .disable = 1,
        .OnChange = Lab_ChangeSlot3ChanceHMN,
    },
    {
        .kind = OPTKIND_INT,
        .name = "Slot 4",
        .desc = {"Chance of slot 4 occuring."},
        .format = "%d%%",
        .value_num = 101,
        .disable = 1,
        .OnChange = Lab_ChangeSlot4ChanceHMN,
    },
    {
        .kind = OPTKIND_INT,
        .name = "Slot 5",
        .desc = {"Chance of slot 5 occuring."},
        .format = "%d%%",
        .value_num = 101,
        .disable = 1,
        .OnChange = Lab_ChangeSlot5ChanceHMN,
    },
    {
        .kind = OPTKIND_INT,
        .name = "Slot 6",
        .desc = {"Chance of slot 6 occuring."},
        .format = "%d%%",
        .value_num = 101,
        .disable = 1,
        .OnChange = Lab_ChangeSlot6ChanceHMN,
    },
    {
        .kind = OPTKIND_INT,
        .name = "Random Percent",
        .desc = {"A random percentage up to this value will be",
                 "added to the character's percentage each load."},
        .format = "%d%%",
        .value_num = 201,
    },
};

static EventOption LabOptions_SlotChancesCPU[OPTSLOTCHANCE_COUNT] = {
    {
        .kind = OPTKIND_INT,
        .name = "Slot 1",
        .desc = {"Chance of slot 1 occuring."},
        .format = "%d%%",
        .value_num = 101,
        .disable = 1,
        .OnChange = Lab_ChangeSlot1ChanceCPU,
    },
    {
        .kind = OPTKIND_INT,
        .name = "Slot 2",
        .desc = {"Chance of slot 2 occuring."},
        .format = "%d%%",
        .value_num = 101,
        .disable = 1,
        .OnChange = Lab_ChangeSlot2ChanceCPU,
    },
    {
        .kind = OPTKIND_INT,
        .name = "Slot 3",
        .desc = {"Chance of slot 3 occuring."},
        .format = "%d%%",
        .value_num = 101,
        .disable = 1,
        .OnChange = Lab_ChangeSlot3ChanceCPU,
    },
    {
        .kind = OPTKIND_INT,
        .name = "Slot 4",
        .desc = {"Chance of slot 4 occuring."},
        .format = "%d%%",
        .value_num = 101,
        .disable = 1,
        .OnChange = Lab_ChangeSlot4ChanceCPU,
    },
    {
        .kind = OPTKIND_INT,
        .name = "Slot 5",
        .desc = {"Chance of slot 5 occuring."},
        .format = "%d%%",
        .value_num = 101,
        .disable = 1,
        .OnChange = Lab_ChangeSlot5ChanceCPU,
    },
    {
        .kind = OPTKIND_INT,
        .name = "Slot 6",
        .desc = {"Chance of slot 6 occuring."},
        .format = "%d%%",
        .value_num = 101,
        .disable = 1,
        .OnChange = Lab_ChangeSlot6ChanceCPU,
    },
    {
        .kind = OPTKIND_INT,
        .name = "Random Percent",
        .desc = {"A random percentage up to this value will be",
                 "added to the character's percentage each load."},
        .format = "%d%%",
        .value_num = 201,
    },
};

static EventMenu LabMenu_SlotChancesHMN = {
    .name = "HMN Playback Slot Chances",
    .option_num = sizeof(LabOptions_SlotChancesHMN) / sizeof(EventOption),
    .options = LabOptions_SlotChancesHMN,
};

static EventMenu LabMenu_SlotChancesCPU = {
    .name = "CPU Playback Slot Chances",
    .option_num = sizeof(LabOptions_SlotChancesCPU) / sizeof(EventOption),
    .options = LabOptions_SlotChancesCPU,
};

// RECORDING MENU --------------------------------------------------------------

enum autorestore
{
    AUTORESTORE_NONE,
    AUTORESTORE_PLAYBACK_END,
    AUTORESTORE_COUNTER,

    AUTORESTORE_COUNT
};

enum rec_mode_hmn
{
    RECMODE_HMN_OFF,
    RECMODE_HMN_RECORD,
    RECMODE_HMN_PLAYBACK,
    RECMODE_HMN_RERECORD,

    RECMODE_COUNT
};

enum rec_mode_cpu
{
    RECMODE_CPU_OFF,
    RECMODE_CPU_CONTROL,
    RECMODE_CPU_RECORD,
    RECMODE_CPU_PLAYBACK,
    RECMODE_CPU_RERECORD,

    RECMODE_CPU_COUNT
};

enum rec_option
{
   OPTREC_SAVE_LOAD,
   OPTREC_HMNMODE,
   OPTREC_HMNSLOT,
   OPTREC_CPUMODE,
   OPTREC_CPUSLOT,
   OPTREC_MIRRORED_PLAYBACK,
   OPTREC_PLAYBACK_COUNTER,
   OPTREC_LOOP,
   OPTREC_AUTORESTORE,
   OPTREC_STARTPAUSED,
   OPTREC_TAKEOVER,
   OPTREC_RESAVE,
   OPTREC_PRUNE,
   OPTREC_DELETE,
   OPTREC_SLOTMANAGEMENT,
   OPTREC_HMNCHANCE,
   OPTREC_CPUCHANCE,
   OPTREC_EXPORT,

   OPTREC_COUNT
};

enum rec_playback_counter
{
    PLAYBACKCOUNTER_OFF,
    PLAYBACKCOUNTER_ENDS,
    PLAYBACKCOUNTER_ON_HIT_CPU,
    PLAYBACKCOUNTER_ON_HIT_HMN,
    PLAYBACKCOUNTER_ON_HIT_EITHER,
};

enum rec_mirror
{
    OPTMIRROR_OFF,
    OPTMIRROR_ON,
    OPTMIRROR_RANDOM,
};

enum rec_takeover_target
{
    TAKEOVER_HMN,
    TAKEOVER_CPU,
    TAKEOVER_NONE,
};

// Aitch: Please be aware that the order of these options is important.
// The option idx will be serialized when exported, so loading older replays could load the wrong option if we reorder/remove options.
static const char *LabValues_RecordSlot[] = {"Random", "Slot 1", "Slot 2", "Slot 3", "Slot 4", "Slot 5", "Slot 6"};
static const char *LabValues_HMNRecordMode[] = {"Off", "Record", "Playback", "Re-Record"};
static const char *LabValues_CPURecordMode[] = {"Off", "Control", "Record", "Playback", "Re-Record"};
static const char *LabValues_AutoRestore[] = {"Off", "Playback Ends", "CPU Counters"};
static const char *LabValues_PlaybackCounterActions[] = {"Off", "After Playback Ends", "On CPU Hit", "On HMN Hit", "On Any Hit"};
static const char *LabOptions_ChangeMirroredPlayback[] = {"Off", "On", "Random"};

static const EventOption Record_Save = {
    .kind = OPTKIND_FUNC,
    .name = "Save Positions",
    .desc = {"Capture the current match state as the start",
             "of this recording: positions, damage and actions.",
             "Unlocks the recording controls. This creates",
             "a fresh recording setup and clears all input slots."},
    .OnSelect = Record_InitState,
};

static const EventOption Record_Load = {
    .kind = OPTKIND_FUNC,
    .name = "Restore Positions",
    .desc = {"Reload the saved match state and restart the",
             "input timeline. Existing clips are kept.",
             "Random slots and extra percent are rerolled.",
             "Use this to repeat the same practice situation."},
    .OnSelect = Record_RestoreState,
};

static const char *LabOptions_TakeoverTarget[] = {"HMN", "CPU", "None"};

static EventOption LabOptions_Record[OPTREC_COUNT] = {
    // swapped between Record_Save and Record_Load
    Record_Save,

    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_HMNRecordMode) / 4,
        .name = "HMN Mode",
        .desc = {"HMN means your human fighter. Off: play normally.",
                 "Record: store your live inputs in the chosen slot.",
                 "Playback: replay that slot. Re-Record: replay",
                 "until you input, then replace the remaining inputs."},
        .values = LabValues_HMNRecordMode,
        .OnChange = Record_ChangeHMNMode,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_RecordSlot) / 4,
        .val = 1,
        .name = "HMN Record Slot",
        .desc = {"Choose one of six human input clips to record",
                 "or replay. Changing slot reloads the saved start.",
                 "Random uses Set HMN Chances during playback.",
                 "Recording/Re-Record needs a numbered slot."},
        .values = LabValues_RecordSlot,
        .OnChange = Record_ChangeHMNSlot,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_CPURecordMode) / 4,
        .name = "CPU Mode",
        .desc = {"Off: CPU follows CPU Options. Control: your",
                 "controller moves the CPU without recording.",
                 "Record: control and capture CPU inputs. Playback",
                 "replays them; Re-Record replaces them after takeover."},
        .values = LabValues_CPURecordMode,
        .OnChange = Record_ChangeCPUMode,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_RecordSlot) / 4,
        .val = 1,
        .name = "CPU Record Slot",
        .desc = {"Choose one of six CPU input clips to record",
                 "or replay. Changing slot reloads the saved start.",
                 "Random uses Set CPU Chances during playback.",
                 "Recording/Re-Record needs a numbered slot."},
        .values = LabValues_RecordSlot,
        .OnChange = Record_ChangeCPUSlot,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabOptions_ChangeMirroredPlayback) / 4,
        .name = "Mirrored Playback",
        .desc = {"Flip left/right positions, facing and stick inputs.",
                 "On always mirrors; Random rerolls on each restore.",
                 "Turn Off before changing human/CPU modes.",
                 "Use symmetrical stages; current code needs CPU Playback."},
        .values = LabOptions_ChangeMirroredPlayback,
        .OnChange = Record_ChangeMirroredPlayback,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_PlaybackCounterActions) / 4,
        .name = "CPU Counter",
        .val = 1,
        .desc = {"Choose when the CPU leaves its recorded inputs.",
                 "Off: no automatic handoff. Ends: return to Lab AI",
                 "after the clip. CPU Hit: use hit/grab counter timing.",
                 "HMN Hit/Any Hit: hand off when that fighter is hit."},
        .values = LabValues_PlaybackCounterActions,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = "Loop Input Playback",
        .desc = {"Repeat the input timeline after the longest active",
                 "clip ends. Does NOT restore positions or damage.",
                 "Random playback slots reroll each loop.",
                 "No looping during Record/Re-Record or CPU Control."},
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabValues_AutoRestore) / 4,
        .name = "Auto Restore",
        .desc = {"Off: restart manually. Playback Ends: reload the",
                 "saved situation after the longest clip finishes.",
                 "CPU Counters: reload after a counter, death or ledge wait.",
                 "Restore waits 20 frames; unlike Loop, it resets state."},
        .values = LabValues_AutoRestore,
    },
    {
        .kind = OPTKIND_TOGGLE,
        .name = "Start Paused",
        .desc = {"Hold the recording at its first frame until you",
                 "press an action button, move a stick or a trigger.",
                 "Useful for getting ready after a restore.",
                 "Independent of opening the Training Lab pause menu."},
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabOptions_TakeoverTarget) / 4,
        .name = "Playback Takeover",
        .desc = {"When you input during playback, control HMN or CPU",
                 "with your controller; None disables input takeover.",
                 "Normal Playback keeps the saved clip unchanged.",
                 "Re-Record instead overwrites, and chooses its actor."},
        .values = LabOptions_TakeoverTarget,
    },
    {
        .kind = OPTKIND_FUNC,
        .name = "Re-Save Positions",
        .desc = {"Make the current match state the new start for",
                 "all human/CPU slots, keeping their full input clips.",
                 "Use to change starting damage or placement.",
                 "Use Prune instead to remove the played beginning."},
        .OnSelect = Record_ResaveState,
    },
    {
        .kind = OPTKIND_FUNC,
        .name = "Prune Positions",
        .desc = {"After advancing into a replay, make this state",
                 "the new start and remove inputs before this point.",
                 "Affects all human/CPU slots; shorter clips can empty.",
                 "Re-Save keeps the beginning; Prune removes it."},
        .OnSelect = Record_PruneState,
    },
    {
        .kind = OPTKIND_FUNC,
        .name = "Delete Positions",
        .desc = {"Remove the saved recording start and all clips",
                 "in all six human and six CPU slots.",
                 "Recording controls lock until Save Positions.",
                 "To remove just one clip, use Delete Slot."},
        .OnSelect = Record_DeleteState,
    },
    {
        .kind = OPTKIND_MENU,
        .name = "Slot Management",
        .desc = {"Choose human or CPU and a clip slot, then edit",
                 "its frame inputs, copy it or delete only that clip.",
                 "These tools keep the shared saved match state."},
        .menu = &LabMenu_SlotManagement,
    },
    {
        .kind = OPTKIND_MENU,
        .name = "Set HMN Chances",
        .desc = {"Weight the human clips used by the Random slot.",
                 "Only slots with recordings participate.",
                 "Random Percent adds extra damage on each restore."},
        .menu = &LabMenu_SlotChancesHMN,
    },
    {
        .kind = OPTKIND_MENU,
        .name = "Set CPU Chances",
        .desc = {"Weight the CPU clips used by the Random slot.",
                 "Only slots with recordings participate.",
                 "Random Percent adds extra damage on each restore."},
        .menu = &LabMenu_SlotChancesCPU,
    },
    {
        .kind = OPTKIND_FUNC,
        .name = "Export",
        .desc = {"Write the saved start, input slots and recording",
                 "settings to a memory-card recording file.",
                 "Choose card A/B, a name, then confirm the save.",
                 "Load recordings through Import on character select."},
        .OnSelect = Export_Init,
    },
};

static EventMenu LabMenu_Record = {
    .name = "Recording",
    .option_num = sizeof(LabOptions_Record) / sizeof(EventOption),
    .options = LabOptions_Record,
};

// SLOT MANAGEMENT MENU --------------------------------------------------------------

enum state_options {
    OPTSLOT_PLAYER,
    OPTSLOT_SRC,
    OPTSLOT_MODIFY,
    OPTSLOT_DELETE,
    OPTSLOT_DST,
    OPTSLOT_COPY,

    OPTSLOT_COUNT
};

enum player_type {
    PLAYER_HMN,
    PLAYER_CPU,
};

static const char *LabOptions_HmnCpu[] = {"HMN", "CPU"};
static const char *LabOptions_Slot[] = {"Slot 1", "Slot 2", "Slot 3", "Slot 4", "Slot 5", "Slot 6"};

static EventOption LabOptions_SlotManagement[OPTSLOT_COUNT] = {
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabOptions_HmnCpu) / 4,
        .name = "Player",
        .desc = {"Choose the human or CPU input bank.", "Each actor has six separate clip slots."},
        .values = LabOptions_HmnCpu,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabOptions_Slot) / 4,
        .name = "Slot",
        .desc = {"Choose the source clip for editing, deleting or copying.", "The shared saved starting state stays unchanged."},
        .values = LabOptions_Slot,
    },
    {
        .kind = OPTKIND_MENU,
        .name = "Modify Inputs",
        .desc = {"Edit the selected clip one frame at a time.",
                 "Analog and Buttons pages share the same Frame.",
                 "Choosing a later frame can extend the clip.",
                 "Edits change this slot's recorded input data."},
        .menu = &LabMenu_AlterInputs,
    },
    {
        .kind = OPTKIND_FUNC,
        .name = "Delete Slot",
        .desc = {"Clear only the selected actor's selected input clip.",
                 "The saved starting state and other clips stay.",
                 "This slot leaves the Random playback pool."},
        .OnSelect = Record_DeleteSlot,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = sizeof(LabOptions_Slot) / 4,
        .name = "Copy Slot To",
        .desc = {"Choose a destination in the selected actor's bank.",
                 "Selecting it does not copy yet; use Copy Slot."},
        .values = LabOptions_Slot,
    },
    {
        .kind = OPTKIND_FUNC,
        .name = "Copy Slot",
        .desc = {"Replace Copy Slot To with the selected source clip.",
                 "Copies input timing/data and Random availability.",
                 "Source equals destination: no change.",
                 "The saved starting match state stays unchanged."},
        .OnSelect = Record_CopySlot,
    },
};

static EventMenu LabMenu_SlotManagement = {
    .name = "Slot Management",
    .option_num = sizeof(LabOptions_SlotManagement) / sizeof(EventOption),
    .options = LabOptions_SlotManagement,
};

// ALTER INPUTS MENU ---------------------------------------------------------

enum alter_inputs_options {
    OPTINPUT_FRAME,
    OPTINPUT_LSTICK_X,
    OPTINPUT_LSTICK_Y,
    OPTINPUT_CSTICK_X,
    OPTINPUT_CSTICK_Y,
    OPTINPUT_TRIGGER,

    OPTINPUT_A,
    OPTINPUT_B,
    OPTINPUT_X,
    OPTINPUT_Y,
    OPTINPUT_Z,
    OPTINPUT_L,
    OPTINPUT_R,

    OPTINPUT_COUNT,
};

static EventOption LabOptions_AlterInputs[OPTINPUT_COUNT] = {
    {
        .kind = OPTKIND_INT,
        .value_min = 1,
        .val = 1,
        .value_num = 3600,
        .name = "Frame",
        .desc = {"Which frame's inputs to alter."},
        .format = "%d",
        .OnChange = Lab_ChangeAlterInputsFrame,
    },
    {
        .kind = OPTKIND_INT,
        .value_min = -80,
        .value_num = 161,
        .name = "Stick X",
        .format = "%d",
        .OnChange = Lab_ChangeInputs,
    },
    {
        .kind = OPTKIND_INT,
        .value_min = -80,
        .value_num = 161,
        .name = "Stick Y",
        .format = "%d",
        .OnChange = Lab_ChangeInputs,
    },
    {
        .kind = OPTKIND_INT,
        .value_min = -80,
        .value_num = 161,
        .name = "C-Stick X",
        .format = "%d",
        .OnChange = Lab_ChangeInputs,
    },
    {
        .kind = OPTKIND_INT,
        .value_min = -80,
        .value_num = 161,
        .name = "C-Stick Y",
        .format = "%d",
        .OnChange = Lab_ChangeInputs,
    },
    {
        .kind = OPTKIND_INT,
        .value_min = 0,
        .value_num = 141,
        .name = "Analog Trigger",
        .format = "%d",
        .OnChange = Lab_ChangeInputs,
    },
    {
        .kind = OPTKIND_STRING,
        .name = "A",
        .value_num = 2,
        .values = LabOptions_CheckBox,
        .OnChange = Lab_ChangeInputs,
    },
    {
        .kind = OPTKIND_STRING,
        .name = "B",
        .value_num = 2,
        .values = LabOptions_CheckBox,
        .OnChange = Lab_ChangeInputs,
    },
    {
        .kind = OPTKIND_STRING,
        .name = "X",
        .value_num = 2,
        .values = LabOptions_CheckBox,
        .OnChange = Lab_ChangeInputs,
    },
    {
        .kind = OPTKIND_STRING,
        .name = "Y",
        .value_num = 2,
        .values = LabOptions_CheckBox,
        .OnChange = Lab_ChangeInputs,
    },
    {
        .kind = OPTKIND_STRING,
        .name = "Z",
        .value_num = 2,
        .values = LabOptions_CheckBox,
        .OnChange = Lab_ChangeInputs,
    },
    {
        .kind = OPTKIND_STRING,
        .name = "L",
        .value_num = 2,
        .values = LabOptions_CheckBox,
        .OnChange = Lab_ChangeInputs,
    },
    {
        .kind = OPTKIND_STRING,
        .name = "R",
        .value_num = 2,
        .values = LabOptions_CheckBox,
        .OnChange = Lab_ChangeInputs,
    },
};

static EventMenu LabMenu_AlterInputs = {
    .name = "Alter Inputs",
    .option_num = sizeof(LabOptions_AlterInputs) / sizeof(EventOption),
    .options = LabOptions_AlterInputs,
};

// OVERLAY MENU --------------------------------------------------------------

#define OVERLAY_COLOUR_COUNT 11
static const char *LabValues_OverlayNames[OVERLAY_COLOUR_COUNT] = { 
    "None", "Red", "Green", "Blue", "Yellow", "White", "Black", 
    "Remove Overlay", "Show Collision", "Invisible", "Play Sound"
};

typedef struct Overlay {
    u32 invisible : 1;
    u32 play_sound : 1;
    u32 occur_once : 1;
    u32 show_collision : 1;
    GXColor color;
} Overlay;

static Overlay LabValues_OverlayColours[OVERLAY_COLOUR_COUNT] = {
    { .color = { 0  , 0  , 0  , 0   } },
    { .color = { 255, 20 , 20 , 180 } },
    { .color = { 20 , 255, 20 , 180 } },
    { .color = { 20 , 20 , 255, 180 } },
    { .color = { 220, 220, 20 , 180 } },
    { .color = { 255, 255, 255, 180 } },
    { .color = { 20 , 20 , 20 , 180 } },

    { .color = { 0  , 0  , 0  , 0   } },
    { .show_collision = 1 },
    { .invisible = 1 },
    { .play_sound = 1, .occur_once = 1 }
};

typedef enum overlay_type
{
    OVERLAY_ACTIONABLE,
    OVERLAY_HITSTUN,
    OVERLAY_INVINCIBLE,
    OVERLAY_LEDGE_ACTIONABLE,
    OVERLAY_MISSED_LCANCEL,
    OVERLAY_CAN_FASTFALL,
    OVERLAY_AUTOCANCEL,
    OVERLAY_CROUCH,
    OVERLAY_WAIT,
    OVERLAY_WALK,
    OVERLAY_DASH,
    OVERLAY_RUN,
    OVERLAY_JUMPS_USED,
    OVERLAY_FULLHOP,
    OVERLAY_SHORTHOP,
    OVERLAY_IASA,
    OVERLAY_SHIELD_STUN,

    OVERLAY_COUNT,
} OverlayGroup;

// copied from LabOptions_OverlaysDefault in Event_Init
static EventOption LabOptions_OverlaysCPU[OVERLAY_COUNT];
static EventOption LabOptions_OverlaysHMN[OVERLAY_COUNT];

static EventOption LabOptions_OverlaysDefault[OVERLAY_COUNT] = {
    {
        .kind = OPTKIND_STRING,
        .value_num = OVERLAY_COLOUR_COUNT,
        .name = "Actionable",
        .values = LabValues_OverlayNames,
        .OnChange = Lab_ChangeOverlays,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = OVERLAY_COLOUR_COUNT,
        .name = "Hitstun",
        .values = LabValues_OverlayNames,
        .OnChange = Lab_ChangeOverlays,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = OVERLAY_COLOUR_COUNT,
        .name = "Invincible",
        .values = LabValues_OverlayNames,
        .OnChange = Lab_ChangeOverlays,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = OVERLAY_COLOUR_COUNT,
        .name = "Ledge Actionable",
        .values = LabValues_OverlayNames,
        .OnChange = Lab_ChangeOverlays,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = OVERLAY_COLOUR_COUNT,
        .name = "Missed L-Cancel",
        .values = LabValues_OverlayNames,
        .OnChange = Lab_ChangeOverlays,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = OVERLAY_COLOUR_COUNT,
        .name = "Can Fastfall",
        .values = LabValues_OverlayNames,
        .OnChange = Lab_ChangeOverlays,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = OVERLAY_COLOUR_COUNT,
        .name = "Autocancel",
        .values = LabValues_OverlayNames,
        .OnChange = Lab_ChangeOverlays,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = OVERLAY_COLOUR_COUNT,
        .name = "Crouch",
        .values = LabValues_OverlayNames,
        .OnChange = Lab_ChangeOverlays,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = OVERLAY_COLOUR_COUNT,
        .name = "Wait",
        .values = LabValues_OverlayNames,
        .OnChange = Lab_ChangeOverlays,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = OVERLAY_COLOUR_COUNT,
        .name = "Walk",
        .values = LabValues_OverlayNames,
        .OnChange = Lab_ChangeOverlays,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = OVERLAY_COLOUR_COUNT,
        .name = "Dash",
        .values = LabValues_OverlayNames,
        .OnChange = Lab_ChangeOverlays,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = OVERLAY_COLOUR_COUNT,
        .name = "Run",
        .values = LabValues_OverlayNames,
        .OnChange = Lab_ChangeOverlays,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = OVERLAY_COLOUR_COUNT,
        .name = "Jumps",
        .values = LabValues_OverlayNames,
        .OnChange = Lab_ChangeOverlays,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = OVERLAY_COLOUR_COUNT,
        .name = "Full Hop",
        .values = LabValues_OverlayNames,
        .OnChange = Lab_ChangeOverlays,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = OVERLAY_COLOUR_COUNT,
        .name = "Short Hop",
        .values = LabValues_OverlayNames,
        .OnChange = Lab_ChangeOverlays,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = OVERLAY_COLOUR_COUNT,
        .name = "IASA",
        .values = LabValues_OverlayNames,
        .OnChange = Lab_ChangeOverlays,
    },
    {
        .kind = OPTKIND_STRING,
        .value_num = OVERLAY_COLOUR_COUNT,
        .name = "Shield Stun",
        .values = LabValues_OverlayNames,
        .OnChange = Lab_ChangeOverlays,
    }

};

static EventMenu LabMenu_OverlaysHMN = {
    .name = "HMN Overlays",
    .option_num = sizeof(LabOptions_OverlaysHMN) / sizeof(EventOption),
    .options = LabOptions_OverlaysHMN,
};

static EventMenu LabMenu_OverlaysCPU = {
    .name = "CPU Overlays",
    .option_num = sizeof(LabOptions_OverlaysCPU) / sizeof(EventOption),
    .options = LabOptions_OverlaysCPU,
};

// SHORTCUTS #########################################################

static Shortcut Lab_Shortcuts[] = {
    {
        .button_mask = HSD_BUTTON_A,
        .option = &LabOptions_General[OPTGEN_FRAME],
    },
    {
        .button_mask = HSD_BUTTON_X,
        .option = &LabOptions_General[OPTGEN_MODEL],
    },
    {
        .button_mask = HSD_BUTTON_DPAD_LEFT,
        .option = &LabOptions_CPU[OPTCPU_TECHOPTIONS],
    },
    {
        .button_mask = HSD_BUTTON_DPAD_RIGHT,
        .option = &LabOptions_Record[OPTREC_SLOTMANAGEMENT],
    },
    {
        .button_mask = HSD_BUTTON_DPAD_UP,
        .option = &LabOptions_General[OPTGEN_OSDS],
    },
    {
        .button_mask = HSD_BUTTON_DPAD_DOWN,
        .option = &LabOptions_Main[OPTLAB_RECORD_OPTIONS],
    },
    {
        .button_mask = HSD_TRIGGER_Z,
        .option = &LabOptions_Record[OPTREC_RESAVE],
    },
};

static ShortcutList Lab_ShortcutList = {
    .count = countof(Lab_Shortcuts),
    .list = Lab_Shortcuts,
};

// State Name Lookup #########################################################

static const char *action_state_name_lookup[] = {
    "DeadDown",
    "DeadLeft",
    "DeadRight",
    "DeadUp",
    "DeadUpStar",
    "DeadUpStarIce",
    "Unused_0x6",
    "Unused_0x7",
    "DeadUpFallHitCamera",
    "DeadUpFallIce",
    "DeadUpFallHitCameraIce",
    "Rebirth",
    "Unused_0xC",
    "RebirthWait",
    "Wait",
    "WalkSlow",
    "WalkMiddle",
    "WalkFast",
    "Turn",
    "TurnRun",
    "Dash",
    "Run",
    "RunDirect",
    "RunBrake",
    "KneeBend",
    "JumpF",
    "JumpB",
    "JumpAerialF",
    "JumpAerialB",
    "Fall",
    "FallF",
    "FallB",
    "FallAerial",
    "FallAerialF",
    "FallAerialB",
    "FallSpecial",
    "FallSpecialF",
    "FallSpecialB",
    "DamageFall",
    "Squat",
    "SquatWait",
    "SquatRv",
    "Landing",
    "LandingFallSpecial",
    "Attack11",
    "Attack12",
    "Attack13",
    "Attack100Start",
    "Attack100Loop",
    "Attack100End",
    "AttackDash",
    "AttackS3Hi",
    "AttackS3HiS",
    "AttackS3S",
    "AttackS3LwS",
    "AttackS3Lw",
    "AttackHi3",
    "AttackLw3",
    "AttackS4Hi",
    "AttackS4HiS",
    "AttackS4S",
    "AttackS4LwS",
    "AttackS4Lw",
    "AttackHi4",
    "AttackLw4",
    "AttackAirN",
    "AttackAirF",
    "AttackAirB",
    "AttackAirHi",
    "AttackAirLw",
    "LandingAirN",
    "LandingAirF",
    "LandingAirB",
    "LandingAirHi",
    "LandingAirLw",
    "DamageHi1",
    "DamageHi2",
    "DamageHi3",
    "DamageN1",
    "DamageN2",
    "DamageN3",
    "DamageLw1",
    "DamageLw2",
    "DamageLw3",
    "DamageAir1",
    "DamageAir2",
    "DamageAir3",
    "DamageFlyHi",
    "DamageFlyN",
    "DamageFlyLw",
    "DamageFlyTop",
    "DamageFlyRoll",
    "LightGet",
    "HeavyGet",
    "LightThrowF",
    "LightThrowB",
    "LightThrowHi",
    "LightThrowLw",
    "LightThrowDash",
    "LightThrowDrop",
    "LightThrowAirF",
    "LightThrowAirB",
    "LightThrowAirHi",
    "LightThrowAirLw",
    "HeavyThrowF",
    "HeavyThrowB",
    "HeavyThrowHi",
    "HeavyThrowLw",
    "LightThrowF4",
    "LightThrowB4",
    "LightThrowHi4",
    "LightThrowLw4",
    "LightThrowAirF4",
    "LightThrowAirB4",
    "LightThrowAirHi4",
    "LightThrowAirLw4",
    "HeavyThrowF4",
    "HeavyThrowB4",
    "HeavyThrowHi4",
    "HeavyThrowLw4",
    "SwordSwing1",
    "SwordSwing3",
    "SwordSwing4",
    "SwordSwingDash",
    "BatSwing1",
    "BatSwing3",
    "BatSwing4",
    "BatSwingDash",
    "ParasolSwing1",
    "ParasolSwing3",
    "ParasolSwing4",
    "ParasolSwingDash",
    "HarisenSwing1",
    "HarisenSwing3",
    "HarisenSwing4",
    "HarisenSwingDash",
    "StarRodSwing1",
    "StarRodSwing3",
    "StarRodSwing4",
    "StarRodSwingDash",
    "LipStickSwing1",
    "LipStickSwing3",
    "LipStickSwing4",
    "LipStickSwingDash",
    "ItemParasolOpen",
    "ItemParasolFall",
    "ItemParasolFallSpecial",
    "ItemParasolDamageFall",
    "LGunShoot",
    "LGunShootAir",
    "LGunShootEmpty",
    "LGunShootAirEmpty",
    "FireFlowerShoot",
    "FireFlowerShootAir",
    "ItemScrew",
    "ItemScrewAir",
    "DamageScrew",
    "DamageScrewAir",
    "ItemScopeStart",
    "ItemScopeRapid",
    "ItemScopeFire",
    "ItemScopeEnd",
    "ItemScopeAirStart",
    "ItemScopeAirRapid",
    "ItemScopeAirFire",
    "ItemScopeAirEnd",
    "ItemScopeStartEmpty",
    "ItemScopeRapidEmpty",
    "ItemScopeFireEmpty",
    "ItemScopeEndEmpty",
    "ItemScopeAirStartEmpty",
    "ItemScopeAirRapidEmpty",
    "ItemScopeAirFireEmpty",
    "ItemScopeAirEndEmpty",
    "LiftWait",
    "LiftWalk1",
    "LiftWalk2",
    "LiftTurn",
    "GuardOn",
    "Guard",
    "GuardOff",
    "GuardSetOff",
    "GuardReflect",
    "DownBoundU",
    "DownWaitU",
    "DownDamageU",
    "DownStandU",
    "DownAttackU",
    "DownFowardU",
    "DownBackU",
    "DownSpotU",
    "DownBoundD",
    "DownWaitD",
    "DownDamageD",
    "DownStandD",
    "DownAttackD",
    "DownFowardD",
    "DownBackD",
    "DownSpotD",
    "Passive",
    "PassiveStandF",
    "PassiveStandB",
    "PassiveWall",
    "PassiveWallJump",
    "PassiveCeil",
    "ShieldBreakFly",
    "ShieldBreakFall",
    "ShieldBreakDownU",
    "ShieldBreakDownD",
    "ShieldBreakStandU",
    "ShieldBreakStandD",
    "FuraFura",
    "Catch",
    "CatchPull",
    "CatchDash",
    "CatchDashPull",
    "CatchWait",
    "CatchAttack",
    "CatchCut",
    "ThrowF",
    "ThrowB",
    "ThrowHi",
    "ThrowLw",
    "CapturePulledHi",
    "CaptureWaitHi",
    "CaptureDamageHi",
    "CapturePulledLw",
    "CaptureWaitLw",
    "CaptureDamageLw",
    "CaptureCut",
    "CaptureJump",
    "CaptureNeck",
    "CaptureFoot",
    "EscapeF",
    "EscapeB",
    "Escape",
    "EscapeAir",
    "ReboundStop",
    "Rebound",
    "ThrownF",
    "ThrownB",
    "ThrownHi",
    "ThrownLw",
    "ThrownLwWomen",
    "Pass",
    "Ottotto",
    "OttottoWait",
    "FlyReflectWall",
    "FlyReflectCeil",
    "StopWall",
    "StopCeil",
    "MissFoot",
    "CliffCatch",
    "CliffWait",
    "CliffClimbSlow",
    "CliffClimbQuick",
    "CliffAttackSlow",
    "CliffAttackQuick",
    "CliffEscapeSlow",
    "CliffEscapeQuick",
    "CliffJumpSlow1",
    "CliffJumpSlow2",
    "CliffJumpQuick1",
    "CliffJumpQuick2",
    "AppealR",
    "AppealL",
    "ShoulderedWait",
    "ShoulderedWalkSlow",
    "ShoulderedWalkMiddle",
    "ShoulderedWalkFast",
    "ShoulderedTurn",
    "ThrownFF",
    "ThrownFB",
    "ThrownFHi",
    "ThrownFLw",
    "CaptureCaptain",
    "CaptureYoshi",
    "YoshiEgg",
    "CaptureKoopa",
    "CaptureDamageKoopa",
    "CaptureWaitKoopa",
    "ThrownKoopaF",
    "ThrownKoopaB",
    "CaptureKoopaAir",
    "CaptureDamageKoopaAir",
    "CaptureWaitKoopaAir",
    "ThrownKoopaAirF",
    "ThrownKoopaAirB",
    "CaptureKirby",
    "CaptureWaitKirby",
    "ThrownKirbyStar",
    "ThrownCopyStar",
    "ThrownKirby",
    "BarrelWait",
    "Bury",
    "BuryWait",
    "BuryJump",
    "DamageSong",
    "DamageSongWait",
    "DamageSongRv",
    "DamageBind",
    "CaptureMewtwo",
    "CaptureMewtwoAir",
    "ThrownMewtwo",
    "ThrownMewtwoAir",
    "WarpStarJump",
    "WarpStarFall",
    "HammerWait",
    "HammerWalk",
    "HammerTurn",
    "HammerKneeBend",
    "HammerFall",
    "HammerJump",
    "HammerLanding",
    "KinokoGiantStart",
    "KinokoGiantStartAir",
    "KinokoGiantEnd",
    "KinokoGiantEndAir",
    "KinokoSmallStart",
    "KinokoSmallStartAir",
    "KinokoSmallEnd",
    "KinokoSmallEndAir",
    "Entry",
    "EntryStart",
    "EntryEnd",
    "DamageIce",
    "DamageIceJump",
    "CaptureMasterhand",
    "CapturedamageMasterhand",
    "CapturewaitMasterhand",
    "ThrownMasterhand",
    "CaptureKirbyYoshi",
    "KirbyYoshiEgg",
    "CaptureLeadead",
    "CaptureLikelike",
    "DownReflect",
    "CaptureCrazyhand",
    "CapturedamageCrazyhand",
    "CapturewaitCrazyhand",
    "ThrownCrazyhand",
    "BarrelCannonWait",
};
