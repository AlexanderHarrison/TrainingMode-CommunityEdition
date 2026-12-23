#include "lab.h"
#include "recovery.c"

#include <stddef.h>

// Static Variables
static DIDraw didraws[6];
static SDIDraw sdidraws[6];
static GOBJ *infodisp_gobj_hmn;
static GOBJ *infodisp_gobj_cpu;
static RecData_v2 rec_data;
static SavestateHeader *rec_state;
static u8 export_status;
static Arch_LabData *stc_lab_data;
static char *tm_filename = "TMREC_%02d%02d%04d_%02d%02d%02d";
static char stc_save_name[32] = "TM Input Recording";
static u8 stc_hmn_controller;             // making this static so importing recording doesnt overwrite
static u8 stc_cpu_controller;             // making this static so importing recording doesnt overwrite
static u8 stc_null_controller;            // making this static so importing recording doesnt overwrite

static int stc_overlays_running[4] = { -1, -1, -1, -1 };

// Aitch: not really a better way to do this that I can think of.
// Feel free to change if you find a way to implement playback takeover without a global.
static int stc_playback_cancelled_hmn = false;
static int stc_playback_cancelled_cpu = false;

static int stc_recording_target_frame = -1;

// Computed on random slot counter action start.
static int stc_rndm_counter_slot = -1;

static u8 stc_tdi_val_num;                // number of custom tdi values set
static CustomTDI stc_tdi_vals[TDI_HITNUM]; // contains the custom tdi values
static u8 stc_custom_osd_state_num = 0;
static int stc_custom_osd_states[OPTCUSTOMOSD_MAX_ADDED]; // contains the custom osd action states

// Static Export Variables
static u32 stc_transfer_buf_size;
static u8 *stc_transfer_buf;
static MemcardSave memcard_save;
static int save_pre_tick;
static char *slots_names[] = {"A", "B"};

// timer variables
static int lockout_timer = 0;
static const int LOCKOUT_DURATION = 30;

// Aitch: It is unfortunately very difficult to detect if a powershield occurred this frame.
// The method I chose is to shield when a projectile is close by, force a powershield for n frames,
// then perform a counter action after that window.
// This timer counts down those n frames.
static int stc_powershield_timer = -1;

static float cpu_locked_percent = 0;
static float hmn_locked_percent = 0;

// We need to know if an lcancel was hit for the overlays.
// There is no flag in the game that stores the lcancel state,
// so we calculate it on the first frame of landing and store it here. 
static bool did_player_miss_lcancel[2] = {false, false};

// Aitch: Because we record and restore the RNG seed each playback frame for playback consistency,
// we can't use the built-in HSD_Rand* function in the lab. So we use our own!
static u32 stc_lab_rng_seed;
static u32 Lab_Rand(void) {
    stc_lab_rng_seed = stc_lab_rng_seed * 214013 + 2531011;
    return stc_lab_rng_seed >> 0x10;
}
static f32 Lab_Randf(void) { return (f32)Lab_Rand() / (1 << 16u); }
static int Lab_Randi(int max_val) { return max_val * Lab_Rand() / (1 << 16u); }

// Menu Callbacks

RecInputData_v1 *Lab_GetAlteringRecording(void) {
    int ply = LabOptions_SlotManagement[OPTSLOT_PLAYER].val;
    int slot = LabOptions_SlotManagement[OPTSLOT_SRC].val;
    RecInputData_v1 **rec_list = ply == PLAYER_HMN ? rec_data.hmn_inputs : rec_data.cpu_inputs;
    return rec_list[slot];
}

RecInputs *Lab_GetAlteringInputs(void) {
    RecInputData_v1 *rec = Lab_GetAlteringRecording();
    int frame_idx = LabOptions_AlterInputs[OPTINPUT_FRAME].val - 1;
    return &rec->inputs[frame_idx];
}

void Lab_ChangeAlterInputsFrame(GOBJ *menu_gobj, int value) {
    RecInputData_v1 *rec = Lab_GetAlteringRecording();
    int frame = LabOptions_AlterInputs[OPTINPUT_FRAME].val;
    if (rec->num < frame)
        rec->num = frame;

    RecInputs *inputs = Lab_GetAlteringInputs();
    LabOptions_AlterInputs[OPTINPUT_LSTICK_X].val = inputs->stickX;
    LabOptions_AlterInputs[OPTINPUT_LSTICK_Y].val = inputs->stickY;
    LabOptions_AlterInputs[OPTINPUT_CSTICK_X].val = inputs->substickX;
    LabOptions_AlterInputs[OPTINPUT_CSTICK_Y].val = inputs->substickY;
    LabOptions_AlterInputs[OPTINPUT_TRIGGER].val  = inputs->trigger;
    LabOptions_AlterInputs[OPTINPUT_A].val        = inputs->btn_a;
    LabOptions_AlterInputs[OPTINPUT_B].val        = inputs->btn_b;
    LabOptions_AlterInputs[OPTINPUT_X].val        = inputs->btn_x;
    LabOptions_AlterInputs[OPTINPUT_Y].val        = inputs->btn_y;
    LabOptions_AlterInputs[OPTINPUT_L].val        = inputs->btn_L;
    LabOptions_AlterInputs[OPTINPUT_R].val        = inputs->btn_R;
    LabOptions_AlterInputs[OPTINPUT_Z].val        = inputs->btn_Z;
}

void Lab_ChangeInputs(GOBJ *menu_gobj, int value) {
    RecInputs *inputs = Lab_GetAlteringInputs();
    inputs->stickX    = LabOptions_AlterInputs[OPTINPUT_LSTICK_X].val;
    inputs->stickY    = LabOptions_AlterInputs[OPTINPUT_LSTICK_Y].val;
    inputs->substickX = LabOptions_AlterInputs[OPTINPUT_CSTICK_X].val;
    inputs->substickY = LabOptions_AlterInputs[OPTINPUT_CSTICK_Y].val;
    inputs->trigger   = LabOptions_AlterInputs[OPTINPUT_TRIGGER].val;
    inputs->btn_a     = LabOptions_AlterInputs[OPTINPUT_A].val;
    inputs->btn_b     = LabOptions_AlterInputs[OPTINPUT_B].val;
    inputs->btn_x     = LabOptions_AlterInputs[OPTINPUT_X].val;
    inputs->btn_y     = LabOptions_AlterInputs[OPTINPUT_Y].val;
    inputs->btn_L     = LabOptions_AlterInputs[OPTINPUT_L].val;
    inputs->btn_R     = LabOptions_AlterInputs[OPTINPUT_R].val;
    inputs->btn_Z     = LabOptions_AlterInputs[OPTINPUT_Z].val;
}

void Lab_ChangeAdvCounterHitNumber(GOBJ *menu_gobj, int value) {
    // copy current hit number to all options 
    for (int i = 0; i < ADV_COUNTER_COUNT; ++i)
        LabOptions_AdvCounter[i][OPTCTR_HITNUM].val = value;
    LabMenu_AdvCounter.options = LabOptions_AdvCounter[value - 1];
}

void Lab_ChangeAdvCounterLogic(GOBJ *menu_gobj, int value) {
    int disable = value != CTRLOGIC_CUSTOM;
    EventOption *options = LabMenu_AdvCounter.options;
    for (int i = OPTCTR_CTRGRND; i < OPTCTR_COUNT; ++i)
        options[i].disable = disable;
}

int ActionLog_CurrentPage(void) {
    // the menu always points to the current page,
    // so we can do some pointer arithmetic to find the idx.
    EventOption *page = LabMenu_ActionLog.options;
    EventOption *base = LabOptions_ActionLog[0];
    return (page - base) / countof(LabOptions_ActionLog_Default);
}

bool ActionLog_IsShowing(void) {
    // only show if a state has been selected
    bool draw_action_log = false;
    for (int i = 0; i < ACTION_LOG_MAX; ++i) 
        draw_action_log |= LabOptions_ActionLog[i][OPTACTIONLOG_STATE].val != 0;
    return draw_action_log;
}

void Lab_ChangeActionNumber(GOBJ *menu_gobj, int value) {
    for (int i = 0; i < ACTION_LOG_MAX; ++i)
        LabOptions_ActionLog[i][OPTACTIONLOG_NUMBER].val = LabOptions_ActionLog[i][OPTACTIONLOG_NUMBER].val_prev;
    LabMenu_ActionLog.options = LabOptions_ActionLog[value - 1];
}

void Lab_RemoveActionLogState(GOBJ *menu_gobj) {
    int action_idx = ActionLog_CurrentPage();
    action_log_state_name_buffers[action_idx][0] = 0;
    EventOption *opt = &LabOptions_ActionLog[action_idx][OPTACTIONLOG_STATE];
    opt->val = 0;
    opt->value_string = 0;
    opt->name = LabOptions_ActionLog_Default[OPTACTIONLOG_STATE].name;
    opt->OnSelect = LabOptions_ActionLog_Default[OPTACTIONLOG_STATE].OnSelect;
}

void Lab_SetActionLogState(GOBJ *menu_gobj) {
    GOBJ *hmn = Fighter_GetGObj(0);
    FighterData *hmn_data = hmn->userdata;

    int action_idx = ActionLog_CurrentPage();

    char *buffer = action_log_state_name_buffers[action_idx];
    GetCurrentStateName(hmn, buffer);

    EventOption *opt = &LabOptions_ActionLog[action_idx][OPTACTIONLOG_STATE];
    opt->val = hmn_data->state_id;
    opt->value_string = buffer;
    opt->name = "Remove State";
    opt->OnSelect = Lab_RemoveActionLogState;
}

void Lab_AddCustomOSD(GOBJ *menu_gobj) {
    int row = OPTCUSTOMOSD_FIRST_CUSTOM + stc_custom_osd_state_num;
    if (row == OPTCUSTOMOSD_MAX_COUNT) {
        SFX_PlayCommon(3);
        return;
    }

    char state_buf[64];
    GOBJ *hmn = Fighter_GetGObj(0);
    FighterData *hmn_data = hmn->userdata;
    stc_custom_osd_states[stc_custom_osd_state_num++] = hmn_data->state_id;
    GetCurrentStateName(hmn, state_buf);

    char *row_text = HSD_MemAlloc(128);
    sprintf(row_text, "Remove OSD: %s", state_buf);

    LabOptions_CustomOSDs[row]= (EventOption) {
        .kind = OPTKIND_FUNC,
        .name = row_text,
        .desc = {"Remove this Custom OSD."},
        .OnSelect = Lab_RemoveCustomOSD,
    };
}

void Lab_RemoveCustomOSD(GOBJ *menu_gobj) {
    int remove_idx = LabMenu_CustomOSDs.cursor;
    int osd_idx = remove_idx - OPTCUSTOMOSD_FIRST_CUSTOM;
    HSD_Free(LabOptions_CustomOSDs[remove_idx].name);
    int move_count = OPTCUSTOMOSD_MAX_COUNT - remove_idx - 1;
    memmove(&LabOptions_CustomOSDs[remove_idx], &LabOptions_CustomOSDs[remove_idx+1], move_count * sizeof(EventOption));
    memmove(&stc_custom_osd_states[osd_idx], &stc_custom_osd_states[osd_idx+1], move_count * sizeof(*stc_custom_osd_states));
    LabOptions_CustomOSDs[OPTCUSTOMOSD_MAX_COUNT-1] = (EventOption) { .name = 0, .disable = true };
    stc_custom_osd_state_num--;
    if (LabMenu_CustomOSDs.cursor - OPTCUSTOMOSD_FIRST_CUSTOM >= stc_custom_osd_state_num)
        LabMenu_CustomOSDs.cursor = OPTCUSTOMOSD_FIRST_CUSTOM + stc_custom_osd_state_num - 1;

    SFX_PlayCommon(0);
}

void Lab_CustomOSDsThink(void) {
    GOBJ *hmn = Fighter_GetGObj(0);
    FighterData *hmn_data = hmn->userdata;

    for (int i = 0; i < stc_custom_osd_state_num; ++i) {
        int state_id = stc_custom_osd_states[i];

        if (hmn_data->state_id == state_id) {
            char state_buf[128];
            GetCurrentStateName(hmn, state_buf);

            event_vars->Message_Display(
                15, hmn_data->ply, 0, 
                "%s:\n%i Frames", state_buf, hmn_data->TM.state_frame
            );

            break;
        }
    }
}

void Lab_ChangeStadiumTransformation(GOBJ *menu_gobj, int value) {
    // Transformation decision making is entirely located in one HUGE function (PokemonStadium_TransformationDecide),
    // so instead of just having a simple "SetTransformation(Fire)" function call,
    // we need to directly set the timers and overwrite the randomness call to set the transformation.
    // Incredibly hacky, but no better way I can think of.

    if (value == 0) return; // TODO

    GOBJ *gobj = Stage_GetMapGObj(2);

    u8 *tform_data = gobj->userdata;
    *(u32*)(tform_data + 0xD8) = -1; // set transformation timer

    s32 *timers = *TRANSFORMATION_TIMER_PTR;
    timers[2] = 0x1000001; // max transformation length
    timers[3] = 0x1000000; // default transformation length
    timers[4] = 0;         // screen flash length

    // We overwrite the HSD_Randi call in Event_Init before PokemonStadium_TransformationDecide is run
    // to prevent dolphin from jitting before we run the modified asm. It's overwritten to instead read
    // from the global address modified here.
    int transformation_id = value - 1;
    *TRANSFORMATION_ID_PTR = transformation_id;
}

void Lab_ChangeInputDisplay(GOBJ *menu_gobj, int value) {
    stc_memcard->TM_LabCPUInputDisplay = value;
}

void Lab_ChangeDPadOption(GOBJ *menu_gobj, int value) {
    u8 u = LabOptions_Controls[OPTCTRL_DPAD_UP].val;
    u8 d = LabOptions_Controls[OPTCTRL_DPAD_DOWN].val;
    u8 l = LabOptions_Controls[OPTCTRL_DPAD_LEFT].val;
    u8 r = LabOptions_Controls[OPTCTRL_DPAD_RIGHT].val;
    stc_memcard->TM_LabDPadUD = u | (d << 4);
    stc_memcard->TM_LabDPadLR = l | (r << 4);
}

void Lab_ChangeOverlays(GOBJ *menu_gobj, int value) {
    Memcard *memcard = stc_memcard;

    memset(&memcard->TM_LabSavedOverlays_HMN, 0, sizeof(memcard->TM_LabSavedOverlays_HMN));
    memset(&memcard->TM_LabSavedOverlays_CPU, 0, sizeof(memcard->TM_LabSavedOverlays_CPU));

    int overlay_save_count = sizeof(memcard->TM_LabSavedOverlays_HMN) / sizeof(OverlaySave);
    int overlay_save_idx_hmn = 0;
    int overlay_save_idx_cpu = 0;
    for (u8 group = 0; group < OVERLAY_COUNT; ++group) {
        u8 overlay_hmn = LabOptions_OverlaysHMN[group].val;
        u8 overlay_cpu = LabOptions_OverlaysCPU[group].val;

        if (overlay_hmn != 0 && overlay_save_idx_hmn < overlay_save_count) {
            memcard->TM_LabSavedOverlays_HMN[overlay_save_idx_hmn] = (OverlaySave) { group, overlay_hmn };
            overlay_save_idx_hmn += 1;
        }

        if (overlay_cpu != 0 && overlay_save_idx_cpu < overlay_save_count) {
            memcard->TM_LabSavedOverlays_CPU[overlay_save_idx_cpu] = (OverlaySave) { group, overlay_cpu };
            overlay_save_idx_cpu += 1;
        }
    }
}

void Lab_ChangeOSDs(GOBJ *menu_gobj, int value) {
    u32 enabled_osds = 0;
    for (int i = 0; i < LabMenu_OSDs.option_num; i++)
        enabled_osds |= (u32)LabOptions_OSDs[i].val << LabOSD_ID[i];
    stc_memcard->TM_OSDEnabled = enabled_osds;

    stc_memcard_state->memcard_changed = true;
    Memcard_SaveIfChanged();
}

void Lab_ChangePlayerPercent(GOBJ *menu_gobj, int value)
{
    GOBJ *fighter = Fighter_GetGObj(0);
    FighterData *fighter_data = fighter->userdata;

    fighter_data->dmg.percent = value;
    if (LabOptions_General[OPTGEN_HMNPCNTLOCK].val)
        hmn_locked_percent = fighter_data->dmg.percent;

    Fighter_SetHUDDamage(0, value);
}
void Lab_ChangePlayerLockPercent(GOBJ *menu_gobj, int value)
{
    GOBJ *fighter = Fighter_GetGObj(0);
    FighterData *fighter_data = fighter->userdata;

    if (value)
        hmn_locked_percent = fighter_data->dmg.percent;
}

// CHARACTER RNG CHANGE CALLBACKS --------------------------------------------------------

void Lab_ChangeCharacterRng_Turnip(GOBJ *menu_gobj, int value) {
    event_vars->rng->peach_item = value;
}
void Lab_ChangeCharacterRng_PeachFSmash(GOBJ *menu_gobj, int value) {
    event_vars->rng->peach_fsmash = value;
}

void Lab_ChangeCharacterRng_Misfire(GOBJ *menu_gobj, int value) {
    event_vars->rng->luigi_misfire = value;
}

void Lab_ChangeCharacterRng_Hammer(GOBJ *menu_gobj, int value) {
    event_vars->rng->gnw_hammer = value;
}

void Lab_ChangeCharacterRng_NanaThrow(GOBJ *menu_gobj, int value) {
    event_vars->rng->nana_throw = value;
}

void Lab_ChangeCharacterRng_NanaPummelEnable(GOBJ *menu_gobj, int value) {
    event_vars->rng->nana_pummel_enable = value;

    GOBJ *hmn = Fighter_GetGObj(0);
    FighterData *hmn_data = hmn->userdata;
    CharacterRngOptions hmn_rng = character_rng_options[hmn_data->kind];
    int icies_offset = hmn_rng.options == LabOptions_CharacterRngIcies ? 0 : hmn_rng.len;
    EventOption *options = &LabMenu_CharacterRng.options[icies_offset];

    options[OPTCHARRNG_ICIES_NANA_PUMMEL_MIN].disable = !value;
    options[OPTCHARRNG_ICIES_NANA_PUMMEL_MAX].disable = !value;

    if (value) {
        event_vars->rng->nana_pummel_min =
            options[OPTCHARRNG_ICIES_NANA_PUMMEL_MIN].val;
        event_vars->rng->nana_pummel_max =
            options[OPTCHARRNG_ICIES_NANA_PUMMEL_MAX].val;
    }
}

void Lab_ChangeCharacterRng_NanaPummelMin(GOBJ *menu_gobj, int value) {
    event_vars->rng->nana_pummel_min = value;

    GOBJ *hmn = Fighter_GetGObj(0);
    FighterData *hmn_data = hmn->userdata;
    CharacterRngOptions hmn_rng = character_rng_options[hmn_data->kind];
    int icies_offset = hmn_rng.options == LabOptions_CharacterRngIcies ? 0 : hmn_rng.len;
    EventOption *options = &LabMenu_CharacterRng.options[icies_offset];

    if (value > event_vars->rng->nana_pummel_max) {
        event_vars->rng->nana_pummel_max = value;
        options[OPTCHARRNG_ICIES_NANA_PUMMEL_MAX].val = value;
    }
}

void Lab_ChangeCharacterRng_NanaPummelMax(GOBJ *menu_gobj, int value) {
    event_vars->rng->nana_pummel_max = value;

    GOBJ *hmn = Fighter_GetGObj(0);
    FighterData *hmn_data = hmn->userdata;
    CharacterRngOptions hmn_rng = character_rng_options[hmn_data->kind];
    int icies_offset = hmn_rng.options == LabOptions_CharacterRngIcies ? 0 : hmn_rng.len;
    EventOption *options = &LabMenu_CharacterRng.options[icies_offset];

    if (value < event_vars->rng->nana_pummel_min) {
        event_vars->rng->nana_pummel_min = value;
        options[OPTCHARRNG_ICIES_NANA_PUMMEL_MIN].val = value;
    }
}

// --------------------------------------------------------

void Lab_StartMoveCPU(GOBJ *menu_gobj) {
    LabOptions_CPU[OPTCPU_SET_POS] = LabOptions_CPU_FinishMoveCPU;

    GOBJ *hmn = Fighter_GetGObj(0);
    GOBJ *cpu = Fighter_GetGObj(1);
    FighterData *cpu_data = cpu->userdata;
    FighterData *hmn_data = hmn->userdata;

    cpu_data->cpu.ai = 15;
    hmn_data->pad_index = stc_null_controller;
}

void Lab_FinishMoveCPU(GOBJ *menu_gobj) {
    LabOptions_CPU[OPTCPU_SET_POS] = LabOptions_CPU_MoveCPU;

    GOBJ *hmn = Fighter_GetGObj(0);
    FighterData *hmn_data = hmn->userdata;

    hmn_data->pad_index = stc_hmn_controller;
}

void Lab_FreezeCPU(GOBJ *menu_gobj) {
    GOBJ *cpu = Fighter_GetGObj(1);
    FrameSpeedChange(cpu, 0.f);
}

void Lab_ChangeFrameAdvanceButton(GOBJ *menu_gobj, int value) {
    stc_memcard->TM_LabFrameAdvanceButton &= 0xF0;
    stc_memcard->TM_LabFrameAdvanceButton |= (u8)value;
}

void Lab_ChangeFrameDecrementButton(GOBJ *menu_gobj, int value) {
    stc_memcard->TM_LabFrameAdvanceButton &= 0x0F;
    stc_memcard->TM_LabFrameAdvanceButton |= (u8)value << 4;
}

void Lab_ChangeCPUPercent(GOBJ *menu_gobj, int value)
{
    GOBJ *fighter = Fighter_GetGObj(1);
    FighterData *fighter_data = fighter->userdata;

    fighter_data->dmg.percent = value;
    Fighter_SetHUDDamage(1, value);

    if (LabOptions_CPU[OPTCPU_LOCKPCNT].val)
        cpu_locked_percent = fighter_data->dmg.percent;
}
void Lab_ChangeCPULockPercent(GOBJ *menu_gobj, int value)
{
        
    GOBJ *fighter = Fighter_GetGObj(1);
    FighterData *fighter_data = fighter->userdata;

    if (value)
        cpu_locked_percent = fighter_data->dmg.percent;
}
void Lab_ChangeTech(GOBJ *menu_gobj, int value)
{
    LabOptions_Tech[OPTTECH_TECHINPLACECHANCE].disable = value == 0 ? 0 : 1;
    LabOptions_Tech[OPTTECH_TECHAWAYCHANCE].disable = value == 0 ? 0 : 1;
    LabOptions_Tech[OPTTECH_TECHTOWARDCHANCE].disable = value == 0 ? 0 : 1;
    LabOptions_Tech[OPTTECH_MISSTECHCHANCE].disable = value == 0 ? 0 : 1;
}
void Lab_ChangeGetup(GOBJ *menu_gobj, int value)
{
    LabOptions_Tech[OPTTECH_GETUPSTANDCHANCE].disable = value == 0 ? 0 : 1;
    LabOptions_Tech[OPTTECH_GETUPAWAYCHANCE].disable = value == 0 ? 0 : 1;
    LabOptions_Tech[OPTTECH_GETUPTOWARDCHANCE].disable = value == 0 ? 0 : 1;
    LabOptions_Tech[OPTTECH_GETUPATTACKCHANCE].disable = value == 0 ? 0 : 1;
}

static int MenuLookup_TechOption[4] = {
    OPTTECH_TECHINPLACECHANCE,
    OPTTECH_TECHAWAYCHANCE,
    OPTTECH_TECHTOWARDCHANCE,
    OPTTECH_MISSTECHCHANCE,
};

static int MenuLookup_GetupOption[4] = {
    OPTTECH_GETUPSTANDCHANCE,
    OPTTECH_GETUPAWAYCHANCE,
    OPTTECH_GETUPTOWARDCHANCE,
    OPTTECH_GETUPATTACKCHANCE,
};

static void ReboundTechChances(EventOption tech_menu[4], int menu_lookup[], int slot_idx_changed) {
    s16 *chances[4];
    int enabled_slots = 0;

    for (int i = 0; i < 4; i++) {
        int tech_menu_idx = menu_lookup[i];
        chances[enabled_slots] = &tech_menu[tech_menu_idx].val;
        enabled_slots++;
    }

    ReboundChances(chances, 4, slot_idx_changed);
}

void Lab_ChangeTechInPlaceChance (GOBJ *menu_gobj, int _new_val) { ReboundTechChances(LabOptions_Tech, MenuLookup_TechOption, 0); }
void Lab_ChangeTechAwayChance    (GOBJ *menu_gobj, int _new_val) { ReboundTechChances(LabOptions_Tech, MenuLookup_TechOption, 1); }
void Lab_ChangeTechTowardChance  (GOBJ *menu_gobj, int _new_val) { ReboundTechChances(LabOptions_Tech, MenuLookup_TechOption, 2); }
void Lab_ChangeMissTechChance    (GOBJ *menu_gobj, int _new_val) { ReboundTechChances(LabOptions_Tech, MenuLookup_TechOption, 3); }

void Lab_ChangeStandChance       (GOBJ *menu_gobj, int _new_val) { ReboundTechChances(LabOptions_Tech, MenuLookup_GetupOption, 0); }
void Lab_ChangeRollAwayChance    (GOBJ *menu_gobj, int _new_val) { ReboundTechChances(LabOptions_Tech, MenuLookup_GetupOption, 1); }
void Lab_ChangeRollTowardChance  (GOBJ *menu_gobj, int _new_val) { ReboundTechChances(LabOptions_Tech, MenuLookup_GetupOption, 2); }
void Lab_ChangeGetupAttackChance (GOBJ *menu_gobj, int _new_val) { ReboundTechChances(LabOptions_Tech, MenuLookup_GetupOption, 3); }

static int EnabledSlotChances(EventOption slot_menu[REC_SLOTS], s16 *chances[REC_SLOTS]) {
    int enabled_slots = 0;
    for (int i = 0; i < REC_SLOTS; i++) {
        int slot_menu_idx = OPTSLOTCHANCE_1 + i;

        if (!slot_menu[slot_menu_idx].disable) {
            chances[enabled_slots] = &slot_menu[slot_menu_idx].val;
            enabled_slots++;
        }
    }

    return enabled_slots;
}

static void ReboundSlotChances(EventOption slot_menu[REC_SLOTS], int slot_idx_changed) {
    s16 *chances[REC_SLOTS];
    int chance_count = EnabledSlotChances(slot_menu, chances);
    ReboundChances(chances, chance_count, slot_idx_changed);
}

void Lab_ChangeSlot1ChanceHMN (GOBJ *menu_gobj, int _new_val) { ReboundSlotChances(LabOptions_SlotChancesHMN, 0); }
void Lab_ChangeSlot2ChanceHMN (GOBJ *menu_gobj, int _new_val) { ReboundSlotChances(LabOptions_SlotChancesHMN, 1); }
void Lab_ChangeSlot3ChanceHMN (GOBJ *menu_gobj, int _new_val) { ReboundSlotChances(LabOptions_SlotChancesHMN, 2); }
void Lab_ChangeSlot4ChanceHMN (GOBJ *menu_gobj, int _new_val) { ReboundSlotChances(LabOptions_SlotChancesHMN, 3); }
void Lab_ChangeSlot5ChanceHMN (GOBJ *menu_gobj, int _new_val) { ReboundSlotChances(LabOptions_SlotChancesHMN, 4); }
void Lab_ChangeSlot6ChanceHMN (GOBJ *menu_gobj, int _new_val) { ReboundSlotChances(LabOptions_SlotChancesHMN, 5); }
void Lab_ChangeSlot7ChanceHMN (GOBJ *menu_gobj, int _new_val) { ReboundSlotChances(LabOptions_SlotChancesHMN, 6); }
void Lab_ChangeSlot8ChanceHMN (GOBJ *menu_gobj, int _new_val) { ReboundSlotChances(LabOptions_SlotChancesHMN, 7); }
void Lab_ChangeSlot9ChanceHMN (GOBJ *menu_gobj, int _new_val) { ReboundSlotChances(LabOptions_SlotChancesHMN, 8); }
void Lab_ChangeSlot10ChanceHMN (GOBJ *menu_gobj, int _new_val) { ReboundSlotChances(LabOptions_SlotChancesHMN, 9); }

void Lab_ChangeSlot1ChanceCPU (GOBJ *menu_gobj, int _new_val) { ReboundSlotChances(LabOptions_SlotChancesCPU, 0); }
void Lab_ChangeSlot2ChanceCPU (GOBJ *menu_gobj, int _new_val) { ReboundSlotChances(LabOptions_SlotChancesCPU, 1); }
void Lab_ChangeSlot3ChanceCPU (GOBJ *menu_gobj, int _new_val) { ReboundSlotChances(LabOptions_SlotChancesCPU, 2); }
void Lab_ChangeSlot4ChanceCPU (GOBJ *menu_gobj, int _new_val) { ReboundSlotChances(LabOptions_SlotChancesCPU, 3); }
void Lab_ChangeSlot5ChanceCPU (GOBJ *menu_gobj, int _new_val) { ReboundSlotChances(LabOptions_SlotChancesCPU, 4); }
void Lab_ChangeSlot6ChanceCPU (GOBJ *menu_gobj, int _new_val) { ReboundSlotChances(LabOptions_SlotChancesCPU, 5); }
void Lab_ChangeSlot7ChanceCPU (GOBJ *menu_gobj, int _new_val) { ReboundSlotChances(LabOptions_SlotChancesCPU, 6); }
void Lab_ChangeSlot8ChanceCPU (GOBJ *menu_gobj, int _new_val) { ReboundSlotChances(LabOptions_SlotChancesCPU, 7); }
void Lab_ChangeSlot9ChanceCPU (GOBJ *menu_gobj, int _new_val) { ReboundSlotChances(LabOptions_SlotChancesCPU, 8); }
void Lab_ChangeSlot10ChanceCPU (GOBJ *menu_gobj, int _new_val) { ReboundSlotChances(LabOptions_SlotChancesCPU, 9); }

void Lab_ChangeCPUIntang(GOBJ *menu_gobj, int value)
{
    GOBJ *fighter = Fighter_GetGObj(1);
    FighterData *fighter_data = fighter->userdata;

    if (value == 0)
        Fighter_ColAnim_Remove(fighter_data, INTANG_COLANIM);
    else
        Fighter_ColAnim_Apply(fighter_data, INTANG_COLANIM, 0);
}

void Lab_ChangeDisplayPreset(GOBJ *menu_gobj, int value) {
    DisplayPreset p = LabValues_DisplayPresetFlags[value];
    EventOption *opt = LabOptions_Display;
    opt[OPTDISP_HUD].val = p.hud;
    opt[OPTDISP_HITBOXES].val = p.hitboxes;
    opt[OPTDISP_CHAR_MODEL].val = p.models;
    opt[OPTDISP_ENV].val = p.env;
    opt[OPTDISP_STAGE_MODEL].val = p.stage;
    opt[OPTDISP_EFFECTS].val = p.effects;
    opt[OPTDISP_ITEMGRAB].val = p.item_grab;
    Lab_ChangeDisplay(menu_gobj, 0);
}

void Lab_ChangeDisplay(GOBJ *menu_gobj, int unused) {
    EventOption *opt = LabOptions_Display;

    // hud
    bool show_hud = opt[OPTDISP_HUD].val;
    bool *hide_hud_ptr = (bool *)(R13 + -0x4948);
    *hide_hud_ptr = !show_hud;
    event_vars->watermark->hidden = !show_hud;

    // char hitboxes, model, item grab
    int show_hitboxes = opt[OPTDISP_HITBOXES].val;
    int show_char_model = opt[OPTDISP_CHAR_MODEL].val;
    int show_item_grab = opt[OPTDISP_ITEMGRAB].val;

    GOBJ *hmn = Fighter_GetGObj(0);
    GOBJ *cpu = Fighter_GetGObj(1);
    FighterData *hmn_data = hmn->userdata;
    FighterData *cpu_data = cpu->userdata;

    hmn_data->show_hit = (show_hitboxes & 1) != 0;
    hmn_data->show_model = (show_char_model & 1) != 0;
    hmn_data->show_item_pickup = (show_item_grab & 1) != 0;
    cpu_data->show_hit = (show_hitboxes & 2) != 0;
    cpu_data->show_model = (show_char_model & 2) != 0;
    cpu_data->show_item_pickup = (show_item_grab & 2) != 0;

    // env
    bool show_env = opt[OPTDISP_ENV].val;
    stc_matchcam->show_coll = show_env;

    // stage model
    int show_stage_model = opt[OPTDISP_STAGE_MODEL].val;
    stc_matchcam->hide_stage = (show_stage_model & 1) == 0;

    // effects
    bool show_effects = opt[OPTDISP_EFFECTS].val;
    stc_matchcam->hide_effects = !show_effects;
}

void Lab_ChangeCamMode(GOBJ *menu_gobj, int value)
{
    // normal cam
    if (value == 0)
    {
        Match_SetNormalCamera();
    }
    // zoom cam
    else if (value == 1)
    {
        Match_SetFreeCamera(0, 3);
        stc_matchcam->freecam_fov.X = 140;
        stc_matchcam->freecam_rotate.Y = 10;
    }
    // fixed
    else if (value == 2)
    {
        Match_SetFixedCamera();
    }
    // advanced or static
    else if (value == 3 || value == 4)
    {
        Match_SetDevelopCamera();
    }
    Match_CorrectCamera();
}

static void Lab_ChangeInfoPreset(EventOption options[], int preset_id)
{
    int *preset = LabValues_InfoPresetStates[preset_id];

    for (int i = 0; i < OPTINF_ROW_COUNT; ++i)
        options[OPTINF_ROW1 + i].val = preset[i];
}

void Lab_ChangeInfoPresetHMN(GOBJ *menu_gobj, int preset_id)
{
    Lab_ChangeInfoPreset(LabOptions_InfoDisplayHMN, preset_id);
}

void Lab_ChangeInfoPresetCPU(GOBJ *menu_gobj, int preset_id)
{
    Lab_ChangeInfoPreset(LabOptions_InfoDisplayCPU, preset_id);
}

void Lab_Exit(GOBJ *menu)
{
    // reset rng
    memset(event_vars->rng, 0, sizeof(*event_vars->rng));

    // end game
    stc_match->state = 3;

    // cleanup
    Match_EndVS();
}

// Event Functions
GOBJ *InfoDisplay_Init(int ply)
{
    // Create Info Display GOBJ
    GOBJ *idGOBJ = GObj_Create(0, 0, 0);
    InfoDisplayData *idData = calloc(sizeof(InfoDisplayData));
    GObj_AddUserData(idGOBJ, 4, HSD_Free, idData);
    // Load jobj
    evMenu *menuAssets = event_vars->menu_assets;
    JOBJ *menu = JOBJ_LoadJoint(menuAssets->popup);
    idData->menuModel = menu;
    // Add to gobj
    GObj_AddObject(idGOBJ, 3, menu);
    // Add gxlink
    GObj_AddGXLink(idGOBJ, GXLink_Common, GXLINK_INFDISP, GXPRI_INFDISP);
    // Save pointers to corners
    JOBJ *corners[4];
    JOBJ_GetChild(menu, corners, 2, 3, 4, 5, -1);
    idData->botLeftEdge = corners[0];
    idData->botRightEdge = corners[1];

    menu->trans.X = INFDISP_X;
    menu->trans.Y = INFDISP_Y;
    corners[0]->trans.X = 0;
    corners[1]->trans.X = INFDISP_WIDTH;
    corners[2]->trans.X = 0;
    corners[3]->trans.X = INFDISP_WIDTH;
    corners[0]->trans.Y = 0;
    corners[1]->trans.Y = 0;
    corners[2]->trans.Y = 0;
    corners[3]->trans.Y = 0;

    //JOBJ_SetFlags(menu, JOBJ_HIDDEN);
    menu->dobj->next->mobj->mat->alpha = 0.6;

    // Create text object
    int canvas_index = Text_CreateCanvas(2, idGOBJ, 14, 15, 0, GXLINK_INFDISPTEXT, GXPRI_INFDISPTEXT, 19);
    Text *text = Text_CreateText(2, canvas_index);
    text->kerning = 1;
    text->use_aspect = 1;
    text->aspect.X = 545;

    // Create subtexts for each row
    for (int i = 0; i < 8; i++)
    {
        Text_AddSubtext(text, 0, (INFDISPTEXT_YOFFSET * i), " ");
    }
    idData->text = text;

    // adjust size based on the console / settings
    //if ((OSGetConsoleType() == OS_CONSOLE_DEVHW3) || (stc_HSD_VI->is_prog == 1)) // 480p / dolphin uses medium by default
    //    LabOptions_InfoDisplay[OPT_SCALE].val = 1;
    //else // 480i on wii uses large (shitty composite!)
    //    LabOptions_InfoDisplay[OPT_SCALE].val = 2;

    GXColor shield_color = (*stc_shieldcolors)[ply];
    shield_color.a = 255;
    GXColor *border_color = &menu->dobj->mobj->mat->diffuse;
    *border_color = shield_color;

    return idGOBJ;
}

// Returns length of string, including null terminator.
static int GetCurrentStateName(GOBJ *ft, char *buf) {
    FighterData *ft_data = ft->userdata;
    
    // normal state names
    // This needs to be a manual lookup table because some common states use the same animation (KneeBend & Landing),
    // causing them to both return the name of the common animation ("Landing").
    if (0 <= ft_data->state_id && ft_data->state_id < (int)countof(action_state_name_lookup)) {
        const char *name = action_state_name_lookup[ft_data->state_id];
        int len = strlen(name) + 1;
        memcpy(buf, name, len);
        return len;
    }

    if (ft_data->action_id == -1) {
        memcpy(buf, "Unknown", 8);
        return 8;
    }
    
    FtAction *action = Fighter_GetFtAction(ft_data, ft_data->action_id);
    // extract state name from symbol
    char *symbol = action->anim_symbol;

    // extract from the opponent ft actions if there is no symbol in the ft action
    // (e.g. getting Yoshi's Neutral-B, Mewtwo's Side-B, Bowser's Side-B, etc.)
    if (symbol == NULL) {
        // loop through all humans
        for (int i = 0; i < 6; i++) {
            if (i == ft_data->ply) { continue; }

            GOBJ *other_ft = Fighter_GetGObj(i);
            if (other_ft == 0) { continue; }

            FighterData *other_ft_data = other_ft->userdata;
            action = Fighter_GetFtAction(other_ft_data, ft_data->action_id);
            symbol = action->anim_symbol;
            if (symbol != NULL) { break; }
        }
    }

    if (symbol == NULL) {
        memcpy(buf, "Unknown", 8);
        return 8;
    }

    int start = 0;
    int len = 0;
    for (int i = 0; i < 50; i++) {
        if (strncmp(symbol + i, "N_", 2) == 0) {
            start = i + 2;
            break;
        }
    }
    for (int i = start + 1; i < 50; i++) {
        if (symbol[i] == '_') {
            len = i - start;
            break;
        }
    }

    if (start == 0 || len == 0) return 0;
    memcpy(buf, symbol + start, len);
    buf[len] = '\0';

    return len + 1;
}

void InfoDisplay_Update(GOBJ *menu_gobj, EventOption menu[], GOBJ *fighter, GOBJ *below)
{
    InfoDisplayData *idData = menu_gobj->userdata;
    Text *text = idData->text;
    if (Pause_CheckStatus(1) != 2)
    {
        // get the last row enabled
        int rowsEnabled = 8;
        while (rowsEnabled > 0)
        {
            if (menu[rowsEnabled - 1 + OPTINF_ROW1].val != 0)
                break;
            rowsEnabled--;
        }

        // scale window Y based on rows enabled
        JOBJ *leftCorner = idData->botLeftEdge;
        JOBJ *rightCorner = idData->botRightEdge;
        float yPos = (rowsEnabled * INFDISP_BOTYOFFSET) + INFDISP_BOTY;
        leftCorner->trans.Y = yPos;
        rightCorner->trans.Y = yPos;
        JOBJ_SetMtxDirtySub(idData->menuModel);

        // if a row is enabled, display
        if (rowsEnabled != 0)
        {
            // show model and text
            JOBJ_ClearFlags(idData->menuModel, JOBJ_HIDDEN);
            idData->text->hidden = 0;

            // update info display strings
            FighterData *fighter_data = fighter->userdata;

            for (int i = 0; i < 8; i++)
            {
                int value = menu[i + OPTINF_ROW1].val;

                // hide text if set to 0 or fighter DNE
                if (menu[i + OPTINF_ROW1].val == 0) {
                    Text_SetText(text, i, "");
                    continue;
                }

                // display info
                switch (value)
                {
                case (INFDISP_POS):
                {
                    Text_SetText(text, i, "Pos: (%+.3f , %+.3f)", fighter_data->phys.pos.X, fighter_data->phys.pos.Y);
                    break;
                }
                case (INFDISP_STATE):
                {
                    char buf[64];
                    GetCurrentStateName(fighter, buf);
                    Text_SetText(text, i, "State: %s", buf);
                    break;
                }
                case (INFDISP_FRAME):
                {
                    Figatree *animStruct = fighter_data->figatree_curr;
                    int frameCurr = 0;
                    int frameTotal = 0;

                    // if exists
                    if (animStruct != 0)
                    {
                        // determine how many frames shield stun is
                        float animFrameTotal = animStruct->frame_num;
                        float animFrameCurr = fighter_data->state.frame;
                        float animSpeed = fighter_data->state.rate;
                        frameTotal = (int)(animFrameTotal / animSpeed + 0.5f);
                        frameCurr = (int)(animFrameCurr / animSpeed + 0.5f);
                    }

                    Text_SetText(text, i, "State Frame: %d/%d", frameCurr, frameTotal);
                    break;
                }
                case (INFDISP_SELFVEL):
                {
                    Text_SetText(text, i, "SelfVel: (%+.3f , %+.3f)", fighter_data->phys.self_vel.X, fighter_data->phys.self_vel.Y);
                    break;
                }
                case (INFDISP_KBVEL):
                {
                    Text_SetText(text, i, "KBVel: (%+.3f , %+.3f)", fighter_data->phys.kb_vel.X, fighter_data->phys.kb_vel.Y);
                    break;
                }
                case (INFDISP_TOTALVEL):
                {
                    Text_SetText(text, i, "TotalVel: (%+.3f , %+.3f)", fighter_data->phys.self_vel.X + fighter_data->phys.kb_vel.X, fighter_data->phys.self_vel.Y + fighter_data->phys.kb_vel.Y);
                    break;
                }
                case (INFDISP_ENGLSTICK):
                {
                    Text_SetText(text, i, "LStick:      (%+.4f , %+.4f)", fighter_data->input.lstick.X, fighter_data->input.lstick.Y);
                    break;
                }
                case (INFDISP_SYSLSTICK):
                {
                    HSD_Pad *pad = PadGetMaster(fighter_data->pad_index);
                    Text_SetText(text, i, "LStick Sys: (%+.4f , %+.4f)", pad->fstickX, pad->fstickY);
                    break;
                }
                case (INFDISP_ENGCSTICK):
                {
                    Text_SetText(text, i, "CStick:     (%+.4f , %+.4f)", fighter_data->input.cstick.X, fighter_data->input.cstick.Y);
                    break;
                }
                case (INFDISP_SYSCSTICK):
                {
                    HSD_Pad *pad = PadGetMaster(fighter_data->pad_index);
                    Text_SetText(text, i, "CStick Sys: (%+.4f , %+.4f)", pad->fsubstickX, pad->fsubstickY);
                    break;
                }
                case (INFDISP_ENGTRIGGER):
                {
                    Text_SetText(text, i, "Trigger:     (%+.3f)", fighter_data->input.trigger);
                    break;
                }
                case (INFDISP_SYSTRIGGER):
                {
                    HSD_Pad *pad = PadGetMaster(fighter_data->pad_index);
                    Text_SetText(text, i, "Trigger Sys: (%+.3f , %+.3f)", pad->ftriggerLeft, pad->ftriggerRight);
                    break;
                }
                case (INFDISP_LEDGECOOLDOWN):
                {
                    Text_SetText(text, i, "Ledgegrab Timer: %d", fighter_data->ledge_cooldown);
                    break;
                }
                case (INFDISP_INTANGREMAIN):
                {
                    int intang = fighter_data->hurt.intang_frames.respawn;
                    if (fighter_data->hurt.intang_frames.ledge > fighter_data->hurt.intang_frames.respawn)
                        intang = fighter_data->hurt.intang_frames.ledge;

                    Text_SetText(text, i, "Intangibility Timer: %d", intang);
                    break;
                }
                case (INFDISP_HITSTOP):
                {
                    Text_SetText(text, i, "Hitlag: %.0f", fighter_data->dmg.hitlag_frames);
                    break;
                }
                case (INFDISP_HITSTUN):
                {
                    // get hitstun
                    float hitstun = 0;
                    if (fighter_data->flags.hitstun == 1)
                        memcpy(&hitstun, &fighter_data->state_var.state_var1, sizeof(float));

                    Text_SetText(text, i, "Hitstun: %.0f", hitstun);
                    break;
                }
                case (INFDISP_SHIELDHEALTH):
                {
                    Text_SetText(text, i, "Shield Health: %.3f", fighter_data->shield.health);
                    break;
                }
                case (INFDISP_SHIELDSTUN):
                {
                    int stunTotal = 0;
                    int stunLeft = 0;

                    // check if taking shield stun
                    if (fighter_data->state_id == ASID_GUARDSETOFF)
                    {
                        // determine how many frames shield stun is
                        float frameTotal = JOBJ_GetJointAnimFrameTotal(fighter->hsd_object);
                        float frameCurr = fighter_data->state.frame;
                        float animSpeed = fighter_data->state.rate;
                        stunTotal = (frameTotal / animSpeed);
                        stunLeft = stunTotal - (frameCurr / animSpeed);
                        // 0 index
                        stunTotal++;
                        stunLeft++;
                    }

                    Text_SetText(text, i, "Shield Stun: %d/%d", stunLeft, stunTotal);
                    break;
                }
                case (INFDISP_GRIP):
                {
                    float grip = 0;
                    if (fighter_data->grab.victim != 0)
                    {
                        GOBJ *victim = fighter_data->grab.victim;
                        FighterData *victim_data = victim->userdata;
                        grip = victim_data->grab.grab_timer;
                    }

                    Text_SetText(text, i, "Grip Strength: %.0f", grip);
                    break;
                }
                case (INFDISP_ECBLOCK):
                {
                    Text_SetText(text, i, "ECB Lock: %d", fighter_data->ecb_bot_lock_frames);
                    break;
                }
                case (INFDISP_ECBBOT):
                {
                    Text_SetText(text, i, "ECB Bottom: %.3f", fighter_data->coll_data.ecbCurr_bot.Y);
                    break;
                }
                case (INFDISP_JUMPS):
                {
                    Text_SetText(text, i, "Jumps: %d/%d", fighter_data->jump.jumps_used, fighter_data->attr.max_jumps);
                    break;
                }
                case (INFDISP_WALLJUMPS):
                {
                    Text_SetText(text, i, "Walljumps: %d", fighter_data->jump.walljumps_used);
                    break;
                }
                case (INFDISP_CANWALLJUMP):
                {
                    // no boolean specifier in c
                    const char *str;
                    if (CanWalljump(fighter))
                        str = "Can Walljump: true";
                    else
                        str = "Can Walljump: false";
                    Text_SetText(text, i, str);
                    break;
                }
                case (INFDISP_JAB):
                {
                    Text_SetText(text, i, "Jab Counter: IDK");
                    break;
                }
                case (INFDISP_LINE):
                {
                    CollData *colldata = &fighter_data->coll_data;
                    int ground = -1;
                    int ceil = -1;
                    int left = -1;
                    int right = -1;

                    if ((colldata->envFlags & ECB_GROUND) != 0)
                        ground = colldata->ground_index;
                    if ((colldata->envFlags & ECB_CEIL) != 0)
                        ceil = colldata->ceil_index;
                    if ((colldata->envFlags & ECB_WALLLEFT) != 0)
                        left = colldata->leftwall_index;
                    if ((colldata->envFlags & ECB_WALLRIGHT) != 0)
                        right = colldata->rightwall_index;

                    Text_SetText(text, i, "Lines: G:%d, C:%d, L:%d, R:%d,", ground, ceil, left, right);
                    break;
                }
                case (INFDISP_BLASTLR):
                {
                    Stage *stage = stc_stage;
                    Text_SetText(text, i, "Blastzone L/R: (%+.3f,%+.3f)", stage->blastzoneLeft, stage->blastzoneRight);
                    break;
                }
                case (INFDISP_BLASTUD):
                {
                    Stage *stage = stc_stage;
                    Text_SetText(text, i, "Blastzone U/D: (%.2f,%.2f)", stage->blastzoneTop, stage->blastzoneBottom);
                    break;
                }
                case (INFDISP_STALEMOVES):
                {
                    Playerblock *pb = Fighter_GetPlayerblock(fighter_data->ply);
                    // OSReport("%p\n", Fighter_GetStaleMoveTable(fighter_data->ply));
                    
                    s16 staled[10] = {0};
                    int st_i = 0;
                    for (int i = pb->stale_moves.cur; i < 10; ++i)
                        staled[st_i++] = pb->stale_moves.queue[i].attack_id;
                    for (int i = 0; i < pb->stale_moves.cur; ++i)
                        staled[st_i++] = pb->stale_moves.queue[i].attack_id;

                    Text_SetText(text, i, "Stale: %i %i %i %i %i %i %i %i %i %i",
                        staled[0], staled[1], staled[2], staled[3], staled[4],
                        staled[5], staled[6], staled[7], staled[8], staled[9]
                    );
                    break;
                }
                }
            }

            if (below != NULL) {
                InfoDisplayData *belowData = below->userdata;
                float y_above = belowData->menuModel->trans.Y + belowData->botLeftEdge->trans.Y*belowData->menuModel->scale.X;
                float new_y = y_above + INFDISP_BOTYOFFSET*3;
                idData->menuModel->trans.Y = new_y;
            }

            float scale = LabValues_InfoSizes[menu[OPTINF_SIZE].val];
            idData->menuModel->scale.Y = scale * INFDISP_SCALE;
            idData->menuModel->scale.X = scale * INFDISP_SCALE;
            idData->text->viewport_scale.X = scale * INFDISPTEXT_SCALE;
            idData->text->viewport_scale.Y = scale * INFDISPTEXT_SCALE;
            idData->text->trans.X =  idData->menuModel->trans.X + scale * INFDISPTEXT_X;
            idData->text->trans.Y = -idData->menuModel->trans.Y + scale * INFDISPTEXT_Y;

            JOBJ_SetMtxDirtySub(idData->menuModel);
        }
        else
        {
            // hide model and text
            JOBJ_SetFlags(idData->menuModel, JOBJ_HIDDEN);
            idData->text->hidden = 1;
        }
    }
    else
    {
        // hide model and text
        JOBJ_SetFlags(idData->menuModel, JOBJ_HIDDEN);
        idData->text->hidden = 1;
    }
}
int Fighter_GetOpponentDir(FighterData *from, FighterData *to)
{
    return (from->phys.pos.X <= to->phys.pos.X) ? 1 : -1;
}

static int IsHitlagVictim(GOBJ *character) {
    FighterData *data = character->userdata;
    int state = data->state_id;
    return data->flags.hitlag && (InHitstunAnim(state) || state == ASID_GUARDSETOFF);
}

static int InShieldStun(int state) {
    return state == ASID_GUARDSETOFF;
} 

static int in_tumble_anim(int state) {
    return state == ASID_DAMAGEFALL || (ASID_DAMAGEFLYHI <= state && state <= ASID_DAMAGEFLYROLL);
}

static int CheckIASA(FighterData *data) {
    // The spotdodge state is weird - its subaction list contains an IASA event which sets the IASA bit,
    // but the initial state entry function does not clear the flag.
    // This causes it to not function - the player can't cancel it,
    // but it causes us to think they can if it is performed after a state that clears the iasa bit (e.g. landing with an aerial).
    if (data->state_id == ASID_ESCAPE)
        return false;

    // For some reason, the iasa flag isn't reset when the state changes, only when a new action that has iasa starts.
    // So we need to do some bs tracking to figure out if the character is in iasa.
    return data->TM.iasa_frames && data->TM.iasa_frames <= data->TM.state_frame;
}

static int CheckOverlay(GOBJ *character, OverlayGroup overlay)
{
    FighterData *data = character->userdata;
    int state = data->state_id;
    int in_air = data->phys.air_state;
    int kind = data->kind;

    switch (overlay)
    {
        case (OVERLAY_ACTIONABLE):
        {
            if (InHitstunAnim(state) && HitstunEnded(character))
                return true;

            if (state == ASID_LANDING && data->state.frame >= data->attr.normal_landing_lag)
                return true;

            if (CheckIASA(data)) return true;

            if (state == ASID_CLIFFWAIT && data->TM.state_frame > 1) return true;

            if (ASID_WAIT <= state && state <= ASID_WALKFAST) return true;
            if (ASID_GUARD <= state && state <= ASID_GUARDREFLECT) return true;
            if (ASID_JUMPF <= state && state <= ASID_FALLAERIALB) return true;

            return state == ASID_TURN
                || state == ASID_PASS
                || state == ASID_CATCHWAIT
                || state == ASID_SQUATWAIT
                || state == ASID_OTTOTTOWAIT;
        }

        case (OVERLAY_HITSTUN):
            return InHitstunAnim(state) && !HitstunEnded(character);

        case (OVERLAY_LEDGE_ACTIONABLE):
            return state == ASID_CLIFFWAIT && data->TM.state_frame > 1;

        case (OVERLAY_MISSED_LCANCEL):
        {
            if (state < ASID_LANDINGAIRN || ASID_LANDINGAIRLW < state)
                return false;

            if (data->TM.state_frame == 0) {
                did_player_miss_lcancel[data->ply] = data->input.timer_trigger_any_ignore_hitlag >= 7;
            }
            return did_player_miss_lcancel[data->ply];
        }

        case (OVERLAY_CAN_FASTFALL):
        {
            if (!in_air)
                return false;

            if (InHitstunAnim(state) && !HitstunEnded(character))
                return false;

            if ((state < ASID_JUMPF || state > ASID_DAMAGEFALL)
                    && (state < ASID_DAMAGEHI1 || state > ASID_DAMAGEFLYROLL)
                    && (state < ASID_ATTACKAIRN || state > ASID_ATTACKAIRLW)
                    && state != ASID_PASS)
                return false;

            // peach, yoshi, ness, mewtwo cannot fastfall in dj animation for whatever reason.
            if ((kind == FTKIND_PEACH || kind == FTKIND_YOSHI || kind == FTKIND_NESS || kind == FTKIND_MEWTWO)
                    && (state == ASID_JUMPAERIALF || state == ASID_JUMPAERIALB))
                return false;

            if (data->flags.is_fastfall) 
                return false;

            // We can only fastfall on second frame with negative velocity.
            // This check prunes the first frame.
            if (data->phys.pos_delta.Y >= 0.0)
                return false;

            return data->phys.self_vel.Y < 0.0f;
        }

        case (OVERLAY_INVINCIBLE):
        {
            return data->hurt.kind_script != 0 || data->hurt.kind_game != 0;
        }

        case (OVERLAY_AUTOCANCEL):
        {
            if (state < ASID_ATTACKAIRN || ASID_ATTACKAIRLW < state)
                return false;

            return data->ftcmd_var.flag0 == 0;
        }

        case (OVERLAY_CROUCH):
            return state >= ASID_SQUAT && state <= ASID_SQUATRV;

        case (OVERLAY_WAIT):
            return CheckIASA(data)
                || state == ASID_WAIT
                || state == ASID_CATCHWAIT
                || state == ASID_SQUATWAIT;

        case (OVERLAY_WALK):
            return state == ASID_WALKSLOW
                || state == ASID_WALKMIDDLE
                || state == ASID_WALKFAST;

        case (OVERLAY_DASH): return state == ASID_DASH;
        case (OVERLAY_RUN): return state == ASID_RUN;

        case (OVERLAY_JUMPS_USED):
            return data->jump.jumps_used > 1;

        case (OVERLAY_FULLHOP):
        {
            if (state != ASID_JUMPF && state != ASID_JUMPB)
                return false;

            return data->state_var.state_var1 == 0;
        }

        case (OVERLAY_SHORTHOP):
        {
            if (state != ASID_JUMPF && state != ASID_JUMPB)
                return false;

            return data->state_var.state_var1 == 1;
        }

        case (OVERLAY_IASA):
            return CheckIASA(data);

        case (OVERLAY_SHIELD_STUN):
            return InShieldStun(state);
        default:
            assert("unhandled overlay");
    }

    char * err = HSD_MemAlloc(64);
    sprintf(err, "unhandled overlay idx %i", overlay);
    assert(err);
    return false;
}

// returns true if the cpu should counter in this asid state
int CPUAction_CheckASID(GOBJ *cpu, int asid_kind)
{
    FighterData *cpu_data = cpu->userdata;
    int cpu_state = cpu_data->state_id;
    int in_air = cpu_data->phys.air_state;

    switch (asid_kind)
    {
        // check custom ASID groups
        case (ASID_ANY): return true;
        case (ASID_DAMAGEAIR):
            return in_air
                && (InHitstunAnim(cpu_state) || cpu_state == ASID_DAMAGEFALL)
                && HitstunEnded(cpu);

        case (ASID_ACTIONABLE):
        {
            if (in_air)
                goto ACTIONABLEAIR;
            else
                goto ACTIONABLEGROUND;
        }

        case (ASID_ACTIONABLEAIR):
        ACTIONABLEAIR:
        {
            if (!in_air)
                return false;

            if (InHitstunAnim(cpu_state) && HitstunEnded(cpu))
                return true;

            return cpu_state == ASID_JUMPF 
                || cpu_state == ASID_JUMPB
                || cpu_state == ASID_JUMPAERIALF
                || cpu_state == ASID_JUMPAERIALB
                || cpu_state == ASID_FALL
                || cpu_state == ASID_FALLAERIALF
                || cpu_state == ASID_FALLAERIALB
                || cpu_state == ASID_DAMAGEFALL;
        }

        case (ASID_ACTIONABLEGROUND):
        ACTIONABLEGROUND:
        {
            if (in_air)
                return false;

            if (InHitstunAnim(cpu_state) && HitstunEnded(cpu))
                return true;

            if (cpu_state == ASID_LANDING && cpu_data->state.frame >= cpu_data->attr.normal_landing_lag)
                return true;

            return cpu_state == ASID_WAIT
                || cpu_state == ASID_WALKSLOW
                || cpu_state == ASID_WALKMIDDLE
                || cpu_state == ASID_WALKFAST
                || cpu_state == ASID_RUN
                || cpu_state == ASID_SQUATWAIT
                || cpu_state == ASID_OTTOTTOWAIT
                || cpu_state == ASID_GUARD
                || cpu_state == ASID_GUARDREFLECT;
        }

        case (ASID_ACTIONABLESHIELD):
        {
            return cpu_state == ASID_GUARD
                || cpu_state == ASID_GUARDREFLECT;
        }

        // check normal action states
        default: return cpu_state == asid_kind;
    }
}

int IsThrown(GOBJ *fighter) {
    FighterData *data = fighter->userdata;

    int state = data->state_id;

    GOBJ *attacker = data->grab.attacker;
    if (attacker) {
        FighterData *attacker_data = attacker->userdata;
        int attacker_kind = attacker_data->kind;

        // hardcode DK cargo throw
        if (attacker_kind == FTKIND_DK && (state == ASID_THROWNF || state == ASID_THROWNFF)) return 0;
    }

    return (ASID_THROWNF <= state && state <= ASID_THROWNLW)
        || (ASID_THROWNFF <= state && state <= ASID_THROWNFLW)
        || state == ASID_CAPTURECAPTAIN
        || state == ASID_THROWNKOOPAF
        || state == ASID_THROWNKOOPAB
        || state == ASID_THROWNKOOPAAIRF
        || state == ASID_THROWNKOOPAAIRB;
}

int CPU_IsGrabbed(GOBJ *cpu, GOBJ *hmn)
{
    FighterData *cpu_data = cpu->userdata;
    FighterData *hmn_data = hmn->userdata;

    int cpu_state = cpu_data->state_id;
    int hmn_kind = hmn_data->kind;

    return (ASID_CAPTUREPULLEDHI <= cpu_state && cpu_state <= ASID_CAPTURECUT)
        || cpu_state == ASID_CAPTUREWAITKOOPA
        || cpu_state == ASID_CAPTUREWAITKOOPAAIR
        || cpu_state == ASID_CAPTUREWAITKIRBY
        || cpu_state == ASID_DAMAGEICE
        || cpu_state == ASID_CAPTUREMASTERHAND
        || cpu_state == ASID_YOSHIEGG
        || cpu_state == ASID_CAPTUREKIRBYYOSHI
        || cpu_state == ASID_KIRBYYOSHIEGG
        || cpu_state == ASID_CAPTURELEADEAD
        || cpu_state == ASID_CAPTURELIKELIKE
        || cpu_state == ASID_CAPTUREWAITCRAZYHAND
        // hardcode DK cargo throw
        || (ASID_SHOULDEREDWAIT <= cpu_state && cpu_state <= ASID_SHOULDEREDTURN)
        || (hmn_kind == 3 && (cpu_state == ASID_THROWNF || cpu_state == ASID_THROWNFF));

    return 0;
}

int Lab_CPUPerformAction(GOBJ *cpu, int action_id, GOBJ *hmn)
{
    LabData *eventData = event_vars->event_gobj->userdata;

    // pre-set flag in case of early return.
    eventData->cpu_countering_no_interrupt = false;

    FighterData *cpu_data = cpu->userdata;
    FighterData *hmn_data = hmn->userdata;

    // get CPU action
    int action_done = 0;
    CPUAction *action_list = Lab_CPUActions[action_id];

    // clear inputs
    Fighter_ZeroCPUInputs(cpu_data);
    if (action_list == 0) return true;

    if (action_list[0].random) {
        if (stc_rndm_counter_slot == -1) {
            // get action list for counter type
            u8 *actions;
            int action_count;
        
            if (eventData->cpu_hitkind == HITKIND_SHIELD) {
                actions = CPUCounterActionsShieldRandom;
                action_count = countof(CPUCounterActionsShieldRandom);
            } else if (eventData->cpu_groundstate == 0) {
                actions = CPUCounterActionsGroundRandom;
                action_count = countof(CPUCounterActionsGroundRandom);
            } else {
                actions = CPUCounterActionsAirRandom;
                action_count = countof(CPUCounterActionsAirRandom);
            }
            
            // choose random normal counter action in action list 
            for (;;) {
                action_id = actions[Lab_Randi(action_count)];
                if (CPUACT_NORMAL_START <= action_id && action_id < CPUACT_NORMAL_END)
                    break;
            }

            stc_rndm_counter_slot = action_id;
        }
        
        action_id = stc_rndm_counter_slot;
        action_list = Lab_CPUActions[action_id];
    }

    if (action_list[0].randomAdv) {
        if (stc_rndm_counter_slot == -1) {
            int hittype_menu_idx;
            u8 *actions;
            if (eventData->cpu_hitkind == HITKIND_SHIELD) {
                actions = CPUCounterActionsShield;
                hittype_menu_idx = OPTCTR_CTRSHIELD;
            } else if (eventData->cpu_groundstate == 0) {
                actions = CPUCounterActionsGround;
                hittype_menu_idx = OPTCTR_CTRGRND;
            } else {
                actions = CPUCounterActionsAir;
                hittype_menu_idx = OPTCTR_CTRAIR;
            };
            
            // gather custom counter actions
            u8 custom_action_ids[ADV_COUNTER_COUNT];
            int custom_action_ids_count = 0;
            for (int i = 0; i < ADV_COUNTER_COUNT; ++i) {
                EventOption *custom_action_menu = LabOptions_AdvCounter[i];
                
                if (custom_action_menu[OPTCTR_LOGIC].val != CTRLOGIC_CUSTOM)
                    continue;

                u8 custom_id = actions[custom_action_menu[hittype_menu_idx].val];
                custom_action_ids[custom_action_ids_count++] = custom_id;
            }
            
            if (custom_action_ids_count == 0)
                return true;
    
            action_id = custom_action_ids[Lab_Randi(custom_action_ids_count)];
            stc_rndm_counter_slot = action_id;
        }

        action_id = stc_rndm_counter_slot;
        action_list = Lab_CPUActions[action_id];
    }
    
    int recSlot = action_list[0].recSlot;
    if (recSlot != 0) {
        eventData->cpu_countering_no_interrupt = true;

        int frame = eventData->counter_slot_frame;
        if (frame == 0 && !CPUAction_CheckASID(cpu, ASID_ACTIONABLE)) return false; // wait until actionable

        int rec_idx;
        if (recSlot == RECSLOT_RANDOM) {
            if (stc_rndm_counter_slot == -1)
                stc_rndm_counter_slot = Record_GetRandomSlot(rec_data.cpu_inputs, LabOptions_SlotChancesCPU);
            rec_idx = stc_rndm_counter_slot;
        } else {
            rec_idx = recSlot-1;
        }
        RecInputData_v1 *data = rec_data.cpu_inputs[rec_idx];

        if (data->start_frame < 0 || frame >= data->num) {
            stc_rndm_counter_slot = -1;
            eventData->counter_slot_frame = 0;
            return true;
        }

        // cpu inputs have a different range than normal inputs, so we need to convert them.
        // This will be slightly lossy, but there's not much we can do.
        RecInputs *inputs = &data->inputs[frame];
        cpu_data->cpu.lstickX = (s8)((float)inputs->stickX * 1.5875f);
        cpu_data->cpu.lstickY = (s8)((float)inputs->stickY * 1.5875f);
        cpu_data->cpu.cstickX = (s8)((float)inputs->substickX * 1.5875f);
        cpu_data->cpu.cstickY = (s8)((float)inputs->substickY * 1.5875f);
        cpu_data->cpu.ltrigger = (u8)((float)inputs->trigger / 140.f * 255.f);
        cpu_data->cpu.held = Record_RearrangeButtons(inputs);

        // If countering from shield, stub in a f1 shield input for convenience.
        // This allows you to record from a non-shielding position / without stubbing in 1f of shield yourself.
        if (eventData->cpu_hitkind == HITKIND_SHIELD && frame == 0)
            cpu_data->cpu.held |= PAD_TRIGGER_R;

        eventData->counter_slot_frame = frame + 1;
        return false;
    }

    s16 cpu_frame = cpu_data->state.frame;
    if (cpu_frame == -1)
        cpu_frame = 0;

    // perform command
    // loop through all inputs
    for (int action_i = 0; ; action_i++)
    {
        CPUAction *action_input = &action_list[action_i];
        if (action_input->state == 0xFFFF)
            break;

        if (!CPUAction_CheckASID(cpu, action_input->state))
            continue;

        if (action_input->custom_check && !action_input->custom_check(cpu))
            continue;

        // check if im on the right frame
        if (cpu_frame < action_input->frameLow)
            continue;

        // stick direction
        int dir = 1;
        switch (action_input->stickDir) {
        case STCKDIR_NONE:
            break;
        case STCKDIR_TOWARD:
            dir = Fighter_GetOpponentDir(cpu_data, hmn_data);
            break;
        case STCKDIR_AWAY:
            dir = -Fighter_GetOpponentDir(cpu_data, hmn_data);
            break;
        case STCKDIR_FRONT:
            dir = cpu_data->facing_direction;
            break;
        case STCKDIR_BACK:
            dir = -cpu_data->facing_direction;
            break;
        case STICKDIR_RDM:
            dir = Lab_Randi(2) ? -1 : 1;
            break;
        default:
            assert("Invalid stick dir");
        }

        // perform this action
        cpu_data->cpu.held = action_input->input;
        cpu_data->cpu.lstickX = dir * action_input->stickX;
        cpu_data->cpu.lstickY = action_input->stickY;
        cpu_data->cpu.cstickX = dir * action_input->cstickX;
        cpu_data->cpu.cstickY = action_input->cstickY;

        // check if this was the last action
        if (action_input->isLast == 1)
            action_done = 1;

        break;
    }
    
    if (action_done)
        stc_rndm_counter_slot = -1;

    return action_done;
}

void CPUResetVars(void) {
    LabData *eventData = event_vars->event_gobj->userdata;

    // reset CPU think variables
    eventData->cpu_state = CPUSTATE_START;
    eventData->cpu_hitshield = 0;
    eventData->cpu_hitnum = 0;
    eventData->cpu_countertimer = 0;
    eventData->cpu_lasthit = -1;
    eventData->cpu_lastshieldstun = -1;
    eventData->cpu_hitkind = -1;
    eventData->cpu_isactionable = 0;
    eventData->cpu_sdinum = 0;
    eventData->cpu_miss_tech_wait_timer = 0;

    eventData->counter_slot_frame = 0;
    stc_rndm_counter_slot = -1;
    stc_powershield_timer = -1;
}

void CPUOnHit(void) {
    LabData *eventData = event_vars->event_gobj->userdata;
    GOBJ *hmn = Fighter_GetGObj(0);
    GOBJ *cpu = Fighter_GetGObj(1);
    FighterData *hmn_data = hmn->userdata;
    FighterData *cpu_data = cpu->userdata;

    DIDraw_Reset(cpu_data->ply);

    eventData->cpu_isactionable = 0;
    eventData->cpu_countertimer = 0;
    eventData->cpu_hitnum++;
    
    // if set during TDI calc, SDI and ASDI will override and follow suit
    CustomTDI *custom_di = NULL;

    // decide TDI direction ------------------------------------
    
    float hit_angle; // knockback angle, ignoring direction.
    float dir; // x direction from cpu to attacker to DI based on.
    if (IsThrown(cpu))
    {
        FighterData *attacker_data = cpu_data->grab.attacker->userdata;

        float reverse_min_angle = 95.0f * M_1DEGREE;

        hit_angle = (float)attacker_data->throw_hitbox[0].angle * M_1DEGREE;

        if (attacker_data->state_id != ASID_THROWB) {
            if (hit_angle < reverse_min_angle) {
                // Most throws
                dir = -attacker_data->facing_direction;
            } else {
                // Is a "reverse" throw (e.x. marth dthrow)
                dir = attacker_data->facing_direction;
                hit_angle = M_PI - hit_angle;
            }
        } else {
            // Bthrow is special - we can't use attacker direction cuz it's different between throws,
            // e.x. peach doesn't turn around, but fox does. So we need to use cpu direction.
            // We assume that bthrows will always be a "reverse" throw.

            dir = cpu_data->facing_direction;
            if (hit_angle > reverse_min_angle)
                hit_angle = M_PI - hit_angle;
        }
    }
    else
    {
        hit_angle = Fighter_GetKnockbackAngle(cpu_data);
        dir = Fighter_GetOpponentDir(cpu_data, hmn_data);
    }

    float kb_angle; // actual knockback angle.
    if (dir < 0)
        kb_angle = hit_angle;
    else
        kb_angle = M_PI - hit_angle;

    // modulus angle
    float M_PI2 = M_PI*2;
    while (kb_angle < 0) kb_angle += M_PI2;
    while (kb_angle >= M_PI2) kb_angle -= M_PI2;

    // calc TDI vals
    int tdi_kind = LabOptions_CPU[OPTCPU_TDI].val;
    switch (tdi_kind)
    {
        case (CPUTDI_RANDOM):
        TDI_RANDOM:
        {
            switch (Lab_Randi(3)) {
                case 0: goto TDI_IN;
                case 1: goto TDI_OUT;
                case 2: goto TDI_NONE;
                default: goto TDI_IN; // just here to prevent warning
            }
        }

        case (CPUTDI_IN):
        TDI_IN:
        {
            float tdi_angle;
            if (kb_angle <= M_PI)
                tdi_angle = kb_angle - M_PI * 0.5 * dir;
            else
                tdi_angle = kb_angle + M_PI * 0.5 * dir;

            eventData->cpu_tdi_lstick_x = cos(tdi_angle) * 127;
            eventData->cpu_tdi_lstick_y = sin(tdi_angle) * 127;

            break;
        }

        case (CPUTDI_OUT):
        TDI_OUT:
        {
            float tdi_angle;
            if (kb_angle <= M_PI)
                tdi_angle = kb_angle + M_PI * 0.5 * dir;
            else
                tdi_angle = kb_angle - M_PI * 0.5 * dir;

            eventData->cpu_tdi_lstick_x = cos(tdi_angle) * 127;
            eventData->cpu_tdi_lstick_y = sin(tdi_angle) * 127;

            break;
        }
        case (CPUTDI_NATURAL):
        {
            struct DI { s8 x; s8 y; };
            static const struct DI di_options[] = {
                // upper half TDI angles
                {-127, 0},
                {127, 0},
                {-89, 89},
                {89, 89},
                {0, 127},
                
                // downwards TDI angles - only apply during combos to avoid floorhugging
                {89, -89},
                {-89, -89},
                {0, -127},
            };
            
            int di_num = eventData->cpu_hitnum > 1 ? 8 : 5;
            struct DI di = di_options[Lab_Randi(di_num)];
            
            eventData->cpu_tdi_lstick_x = di.x;
            eventData->cpu_tdi_lstick_y = di.y;
            break;
        }
        case (CPUTDI_CUSTOM):
        {
            int hit_idx = eventData->cpu_hitnum - 1;

            // ensure we have a DI input for this hitnum
            if (hit_idx < stc_tdi_val_num)
            {
                custom_di = &stc_tdi_vals[hit_idx];
                break;
            } else {
                goto TDI_RANDOM;
            }
        }
        case (CPUTDI_RANDOM_CUSTOM):
        {
            custom_di = &stc_tdi_vals[Lab_Randi(stc_tdi_val_num)];
            break;
        }
        case (CPUTDI_NONE):
        TDI_NONE:
        {
            eventData->cpu_tdi_lstick_x = 0;
            eventData->cpu_tdi_lstick_y = 0;
            break;
        }
    }
    
    // decide ASDI direction ----------------------------------------
    
    if (custom_di) {
        int dir_factor = CustomTDI_DirectionFactor(cpu, hmn, custom_di);
        eventData->cpu_tdi_lstick_x = (int)(custom_di->lstickX * 127.f) * dir_factor;
        eventData->cpu_tdi_lstick_y = (int)(custom_di->lstickY * 127.f);
        eventData->cpu_asdi_cstick_x = (int)(custom_di->cstickX * 127.f) * dir_factor;
        eventData->cpu_asdi_cstick_y = (int)(custom_di->cstickY * 127.f);
    } else {
        int asdi_kind = LabOptions_CPU[OPTCPU_ASDI].val;
        switch (asdi_kind)
        {
            case (ASDI_AUTO):
            {
                // follow TDI
                eventData->cpu_asdi_cstick_x = 0;
                eventData->cpu_asdi_cstick_y = 0;
                break;
            }
            case (ASDI_AWAY):
            {
                eventData->cpu_asdi_cstick_x = -127 * Fighter_GetOpponentDir(cpu_data, hmn_data);
                eventData->cpu_asdi_cstick_y = 0;
                break;
            }
            case (ASDI_TOWARD):
            {
                eventData->cpu_asdi_cstick_x = 127 * Fighter_GetOpponentDir(cpu_data, hmn_data);
                eventData->cpu_asdi_cstick_y = 0;
                break;
            }
            case (ASDI_LEFT):
            {
                eventData->cpu_asdi_cstick_x = -127;
                eventData->cpu_asdi_cstick_y = 0;
                break;
            }
            case (ASDI_RIGHT):
            {
                eventData->cpu_asdi_cstick_x = 127;
                eventData->cpu_asdi_cstick_y = 0;
                break;
            }
            case (ASDI_UP):
            {
                eventData->cpu_asdi_cstick_x = 0;
                eventData->cpu_asdi_cstick_y = 127;
                break;
            }
            case (ASDI_DOWN):
            {
                eventData->cpu_asdi_cstick_x = 0;
                eventData->cpu_asdi_cstick_y = -127;
                break;
            }
        }
    }
    
    // decide SDI direction ------------------------------------
    
    if (custom_di) goto SDI_AUTO;

    int sdi_kind = LabOptions_CPU[OPTCPU_SDIDIR].val;
    switch (sdi_kind) {
        case (SDIDIR_AUTO):
        SDI_AUTO:
        {
            eventData->cpu_sdi_lstick_x = eventData->cpu_tdi_lstick_x;
            eventData->cpu_sdi_lstick_y = eventData->cpu_tdi_lstick_y;
            break;
        }
        case (SDIDIR_RANDOM):
        {
            // when grounded, only left right
            if (cpu_data->phys.air_state == 0)
            {
                eventData->cpu_sdi_lstick_x = Lab_Randi(2) ? -127 : 127;
                eventData->cpu_sdi_lstick_y = 0;
            }
            // when airborne, any direction
            else
            {
                float angle = Lab_Randf() * (2.f * M_PI);
                eventData->cpu_sdi_lstick_x = cos(angle) * 127.f;
                eventData->cpu_sdi_lstick_y = sin(angle) * 127.f;
            }
            break;
        }
        case (SDIDIR_AWAY):
        {
            eventData->cpu_sdi_lstick_x = -127 * Fighter_GetOpponentDir(cpu_data, hmn_data);
            eventData->cpu_sdi_lstick_y = 0;
            break;
        }
        case (SDIDIR_TOWARD):
        {
            eventData->cpu_sdi_lstick_x = 127 * Fighter_GetOpponentDir(cpu_data, hmn_data);
            eventData->cpu_sdi_lstick_y = 0;
            break;
        }
        case (SDIDIR_LEFT):
        {
            eventData->cpu_sdi_lstick_x = -127;
            eventData->cpu_sdi_lstick_y = 0;
            break;
        }
        case (SDIDIR_RIGHT):
        {
            eventData->cpu_sdi_lstick_x = 127;
            eventData->cpu_sdi_lstick_y = 0;
            break;
        }
        case (SDIDIR_UP):
        {
            eventData->cpu_sdi_lstick_x = 0;
            eventData->cpu_sdi_lstick_y = 127;
            break;
        }
        case (SDIDIR_DOWN):
        {
            eventData->cpu_sdi_lstick_x = 0;
            eventData->cpu_sdi_lstick_y = -127;
            break;
        }
    }
}

void CPUThink(GOBJ *event, GOBJ *hmn, GOBJ *cpu)
{
    // get gobjs data
    LabData *eventData = event->userdata;
    FighterData *hmn_data = hmn->userdata;
    FighterData *cpu_data = cpu->userdata;
    GOBJ **gobj_lookup = (*stc_gobj_lookup);
    int cpu_state = cpu_data->state_id;
    eventData->cpu_countering = false;

    // noact
    cpu_data->cpu.ai = 15;

    // Check for grab release
    int last_state = cpu_data->TM.state_prev[0];
    bool exited_capture_cut = last_state == ASID_CAPTURECUT && cpu_state != ASID_CAPTURECUT;
    bool exited_capture_jump = last_state == ASID_CAPTUREJUMP && cpu_state != ASID_CAPTUREJUMP;
    if((exited_capture_cut || exited_capture_jump) && cpu_data->TM.state_frame == 1)
    {
        eventData->cpu_hitnum++;
        eventData->cpu_state = CPUSTATE_COUNTER;
        goto CPULOGIC_COUNTER;
    }

    // if first throw frame, run hit logic
    int is_thrown = IsThrown(cpu);
    if (is_thrown && !eventData->cpu_isthrown)
        CPUOnHit();
    eventData->cpu_isthrown = is_thrown;

    // ALWAYS CHECK FOR X AND OVERRIDE STATE

    // Simulate tech lockouts
    if (ASID_PASSIVE <= cpu_state && cpu_state <= ASID_PASSIVESTANDB && cpu_data->TM.state_frame == 1) {
        int lockout;
        int lockout_type = LabOptions_Tech[OPTTECH_LOCKOUT].val;

        if (lockout_type == TECHLOCKOUT_EARLIEST) {
            // If we have passed the lockout window (cpu_tech_lockout <= 0),
            // We can say the CPU could have teched right after the lockout ended.
            lockout = 40 + eventData->cpu_tech_lockout;
            if (lockout < 20) lockout = 20;
            if (lockout > 40) lockout = 40;
        } else {
            lockout = 40;
        }

        eventData->cpu_tech_lockout = lockout;
    }

    // check if damaged
    if (cpu_data->flags.hitstun == 1)
    {
        eventData->cpu_hitkind = HITKIND_DAMAGE;
        // go to SDI state
        eventData->cpu_state = CPUSTATE_SDI;
        Fighter_ZeroCPUInputs(cpu_data);
    }
    // check if being held in a grab
    if (CPU_IsGrabbed(cpu, hmn) == 1)
    {
        eventData->cpu_state = CPUSTATE_GRABBED;
    }
    // check if being thrown
    if (is_thrown == 1)
    {
        eventData->cpu_state = CPUSTATE_TDI;
    }
    // check for shield hit
    if (cpu_state == ASID_GUARDSETOFF || (cpu_data->kind == FTKIND_YOSHI && cpu_state == 344))
    {
        // check if new shield hit
        if (eventData->cpu_lastshieldstun != cpu_data->atk_instance)
        {
            eventData->cpu_lastshieldstun = cpu_data->atk_instance;
            CPUOnHit();
        }

        // Keep holding shield during hitstop/hitlag. Prevents nana from dropping shield.
        Fighter_ZeroCPUInputs(cpu_data);
        cpu_data->cpu.held |= PAD_TRIGGER_R;
        cpu_data->input.held |= PAD_TRIGGER_R;
        cpu_data->input.trigger = 1.0f;
        cpu_data->cpu.ai = 15; // Ensure AI doesn't override this input

        eventData->cpu_hitkind = HITKIND_SHIELD;
        eventData->cpu_state = CPUSTATE_COUNTER;
    }
    // check for missed tech
    if ((cpu_state == ASID_DOWNBOUNDD) || (cpu_state == ASID_DOWNBOUNDU) || (cpu_state == ASID_DOWNWAITU) || (cpu_state == ASID_DOWNWAITD) || (cpu_state == ASID_PASSIVE) || (cpu_state == ASID_PASSIVESTANDB) || (cpu_state == ASID_PASSIVESTANDF))
        eventData->cpu_state = CPUSTATE_GETUP;
    // check for cliffgrab
    if (cpu_state == ASID_CLIFFWAIT)
        eventData->cpu_state = CPUSTATE_RECOVER;
    // check if dead
    if (cpu_data->flags.dead)
        goto CPUSTATE_ENTERSTART;

    // run CPU state logic
    switch (eventData->cpu_state)
    {
    // Initial State, hasn't been hit yet
    case (CPUSTATE_START):
    CPULOGIC_START:
    {
        // if in the air somehow, enter recovery
        if (cpu_data->phys.air_state == 1)
        {
            eventData->cpu_state = CPUSTATE_RECOVER;
            goto CPULOGIC_RECOVER;
        }

    CPULOGIC_START_NO_RECOVERY:
        // clear held inputs
        Fighter_ZeroCPUInputs(cpu_data);

        // perform default behavior
        int behavior = LabOptions_CPU[OPTCPU_BEHAVE].val;
        switch (behavior)
        {
        case (CPUBEHAVE_STAND):
        {
            break;
        }
        case (CPUBEHAVE_SHIELD):
        {
            // hold R
            cpu_data->cpu.held |= PAD_TRIGGER_R;
            cpu_data->input.held |= PAD_TRIGGER_R;
            cpu_data->input.trigger = 1.0f;
            cpu_data->cpu.ai = 15; // Ensure AI doesn't override this input

            // input shield angle if appropriate
            u16 shield_ang = LabOptions_CPU[OPTCPU_SHIELDDIR].val;
            // if you do not check action state before inputting a shield angle, it can cause slight
            // bugs with OOS options, like trying to input shield angle while doing a grounded up-b OOS.
            if (shield_ang != CPUSHIELDANG_NONE && (CPUAction_CheckASID(cpu, ASID_ACTIONABLEGROUND) || CPUAction_CheckASID(cpu, ASID_GUARD))) {
                s8 stickX = 0;
                s8 stickY = 0;
                if (shield_ang == CPUSHIELDANG_TOWARD || shield_ang == CPUSHIELDANG_AWAY) {
                    int dir = (int)Fighter_GetOpponentDir(cpu_data, hmn_data);
                    stickX = 127 * (dir * (shield_ang == CPUSHIELDANG_AWAY ? -1 : 1));
                } else {
                    stickY = 127 * (shield_ang == CPUSHIELDANG_DOWN ? -1 : 1);
                }
                // overwrite the last-frame stick inputs, so 
                // rolls/jumps/spotdodges arent triggered by the shield tilt input.
                cpu_data->input.lstick.X = stickX;
                cpu_data->input.lstick.Y = stickY;
                cpu_data->cpu.lstickX = stickX;
                cpu_data->cpu.lstickY = stickY;
            }
            break;
        }

        case (CPUBEHAVE_CROUCH):
        {
            // hold down
            cpu_data->cpu.lstickY = -127;
            break;
        }

        case (CPUBEHAVE_JUMP):
        {
            // run jump command
            Lab_CPUPerformAction(cpu, CPUACT_SHORTHOP, hmn);
            break;
        }

        case (CPUBEHAVE_POWERSHIELD):
        {
            Vec3 shield_pos = cpu_data->coll_data.topN_Curr;
            shield_pos.X += cpu_data->coll_data.ecbCurr_top.X;
            shield_pos.Y += cpu_data->coll_data.ecbCurr_left.Y;
            float shield_size = cpu_data->attr.initial_shield_size;

            bool shield = false;
            for (GOBJ *item = (*stc_gobj_lookup)[MATCHPLINK_ITEM]; item; item = item->next) {
                ItemData *item_data = item->userdata;
                for (u32 i = 0; i < countof(item_data->hitbox); ++i) {
                    itHit *hit = &item_data->hitbox[i];
                    if (!hit->active) continue;
                    Vec3 pos = item_data->pos;
                    pos.X += item_data->self_vel.X;
                    pos.Y += item_data->self_vel.Y;
                    pos.Z += item_data->self_vel.Z;
                    pos.X += hit->offset.X;
                    pos.Y += hit->offset.Y;
                    pos.Z += hit->offset.Z;

                    Vec3 to_shield = { pos.X - shield_pos.X, pos.Y - shield_pos.Y, pos.Z - shield_pos.Z };
                    to_shield.X *= to_shield.X;
                    to_shield.Y *= to_shield.Y;
                    to_shield.Z *= to_shield.Z;
                    float dist_to_shield_sq = to_shield.X + to_shield.Y + to_shield.Z;
                    float min_dist_to_shield_sq = shield_size + hit->size;
                    min_dist_to_shield_sq *= min_dist_to_shield_sq;

                    shield |= dist_to_shield_sq <= min_dist_to_shield_sq;
                }
            }

            if (shield)
                stc_powershield_timer = 1;

            if (stc_powershield_timer > 0) {
                stc_powershield_timer--;
                if (!eventData->cpu_countering) {
                    cpu_data->cpu.held |= PAD_TRIGGER_R;
                    cpu_data->flags.reflect_enable = 1;
                    cpu_data->reflect_bubble.size_mult = cpu_data->shield_bubble.size_mult;
                }
            } else if (stc_powershield_timer == 0) {
                stc_powershield_timer = -1;
                eventData->cpu_hitnum++;
                eventData->cpu_state = CPUSTATE_COUNTER;
                eventData->cpu_hitkind = HITKIND_SHIELD;
                goto CPULOGIC_COUNTER;
            }

            break;
        }
        }

        break;
    }

    case (CPUSTATE_GRABBED):
    {
        // if no longer being grabbed, exit
        if (CPU_IsGrabbed(cpu, hmn) == 0)
        {
            eventData->cpu_state = CPUSTATE_RECOVER;
            goto CPULOGIC_RECOVER;
        }

        int mash = LabOptions_CPU[OPTCPU_MASH].val;
        if (mash == CPUMASH_NONE) {
            Fighter_ZeroCPUInputs(cpu_data);
        }
        else if ((mash == CPUMASH_MED && Lab_Randi(100) <= CPUMASHRNG_MED)
                || (mash == CPUMASH_HIGH && Lab_Randi(100) <= CPUMASHRNG_HIGH)
                || mash == CPUMASH_PERFECT)
        {
            // remove last frame inputs
            cpu_data->input.held = 0;
            cpu_data->input.lstick.X = 0;
            cpu_data->input.lstick.Y = 0;

            // input
            cpu_data->cpu.held = PAD_BUTTON_A;
            cpu_data->cpu.lstickX = 127;
        }

        if (LabOptions_CPU[OPTCPU_GRABRELEASE].val == CPUGRABRELEASE_AIRBORN)
        {
            cpu_data->cpu.held |= HSD_BUTTON_X;
        }

        break;
    }

    case (CPUSTATE_SDI):
    CPULOGIC_SDI:
    {
        // update move instance
        if (eventData->cpu_lasthit != cpu_data->dmg.atk_instance_hurtby) {
            eventData->cpu_lasthit = cpu_data->dmg.atk_instance_hurtby;

            if (cpu_data->flags.hitlag && !eventData->cpu_isthrown)
                CPUOnHit();
        }

        // if no more hitlag, enter tech state
        if (cpu_data->flags.hitlag == 0)
        {
            eventData->cpu_sdinum = 0; // Done SDIing, reset
            eventData->cpu_state = CPUSTATE_TECH;
            goto CPULOGIC_TECH;
        }

        // if hit during a techable animation, enter tech lockout.
        if (in_tumble_anim(cpu_data->TM.state_prev[0])) {
            int trap_type = LabOptions_Tech[OPTTECH_TRAP].val;
            if (trap_type == TECHTRAP_EARLIEST)
                eventData->cpu_tech_lockout = 20;
            else if (trap_type == TECHTRAP_LATEST)
                eventData->cpu_tech_lockout = 40;
        }

        // if final frame of hitlag, enter TDI state
        if (cpu_data->dmg.hitlag_frames == 1)
        {
            eventData->cpu_sdinum = 0; // Done SDIing, reset
            eventData->cpu_state = CPUSTATE_TDI;
            goto CPULOGIC_TDI;
        }

        // perform SDI behavior
        // This will start SDI f2 half of the time. Is there a better method?
        if ((event_vars->game_timer & 1) && eventData->cpu_sdinum < LabOptions_CPU[OPTCPU_SDINUM].val) {
            eventData->cpu_sdinum++;
            cpu_data->cpu.lstickX = eventData->cpu_sdi_lstick_x;
            cpu_data->cpu.lstickY = eventData->cpu_sdi_lstick_y;
        } else {
            cpu_data->cpu.lstickX = 0;
            cpu_data->cpu.lstickY = 0;
        }
        
        // setting cpu_data->input.lstick here prevents SDI from coming out. No idea why.

        break;
    }

    case (CPUSTATE_TDI):
    CPULOGIC_TDI:
    {
        // if no more hitlag and not being thrown, enter tech state. this might never be hit, just being safe
        if ((cpu_data->flags.hitlag == 0) && (is_thrown == 0))
        {
            eventData->cpu_state = CPUSTATE_TECH;
            goto CPULOGIC_TECH;
        }

        // if in shield, no need to TDI
        if ((cpu_data->state_id >= ASID_GUARDON) && (cpu_data->state_id <= ASID_GUARDREFLECT))
            break;

        if (cpu_data->dmg.hitlag_frames > 1)
            goto CPULOGIC_SDI;

        cpu_data->cpu.lstickX = eventData->cpu_tdi_lstick_x;
        cpu_data->cpu.lstickY = eventData->cpu_tdi_lstick_y;
        cpu_data->cpu.cstickX = eventData->cpu_asdi_cstick_x;
        cpu_data->cpu.cstickY = eventData->cpu_asdi_cstick_y;

        // NOT setting cpu_data->input.lstick here causes SDI to come out. No idea why.
        cpu_data->input.lstick.X = (float)cpu_data->cpu.lstickX / 127.f;
        cpu_data->input.lstick.Y = (float)cpu_data->cpu.lstickY / 127.f;
        cpu_data->input.cstick.X = (float)cpu_data->cpu.cstickX / 127.f;
        cpu_data->input.cstick.Y = (float)cpu_data->cpu.cstickY / 127.f;

        // spoof slow tilt input to prevent SDI
        cpu_data->input.timer_lstick_tilt_x = 5;
        cpu_data->input.timer_lstick_tilt_y = 5;

        break;
    }

    case (CPUSTATE_NONE):
    CPULOGIC_NONE:
    {
        int state = cpu_data->state_id;
        if ((ASID_DAMAGEFLYHI <= state && state <= ASID_DAMAGEFLYROLL) || state == ASID_DAMAGEFALL)
            goto CPULOGIC_FORCE_TECH;
        else
            goto CPUSTATE_ENTERSTART;
    }

    case (CPUSTATE_TECH):
    CPULOGIC_TECH:
    {
        // if no more hitstun, go to counter
        if (cpu_data->flags.hitstun == 0)
        {
            // also reset stick timer (messes with airdodge wiggle)
            cpu_data->input.lstick.X = 0;
            cpu_data->input.timer_lstick_tilt_x = 254;
            eventData->cpu_state = CPUSTATE_COUNTER;
            goto CPULOGIC_COUNTER;
        }

        CPULOGIC_FORCE_TECH:

        // Nick: idk the purpose of these lines of code, but I'm keeping them
        // since the original logic by UP had them.
        cpu_data->input.since_rapid_lr = -1;
        cpu_data->input.timer_lstick_smash_x = -1;

        // disallow techs if we're in lockout
        if (eventData->cpu_tech_lockout > 0) {
            cpu_data->input.timer_LR = -1;
            cpu_data->cpu.lstickX = 0;
            break;
        }

        // perform tech behavior
        int tech = LabOptions_Tech[OPTTECH_TECH].val;
        if (tech == CPUTECH_RANDOM) {
            float roll = Lab_Randf() * 100.0f;
            float tip_chance = LabOptions_Tech[OPTTECH_TECHINPLACECHANCE].val;
            float away_chance = LabOptions_Tech[OPTTECH_TECHAWAYCHANCE].val;
            float toward_chance = LabOptions_Tech[OPTTECH_TECHTOWARDCHANCE].val;

            if (roll < tip_chance)
                tech = CPUTECH_NEUTRAL;
            else if (roll < tip_chance + away_chance)
                tech = CPUTECH_AWAY;
            else if (roll < tip_chance + away_chance + toward_chance)
                tech = CPUTECH_TOWARDS;
            else
                tech = CPUTECH_NONE;
        }

        s8 stick_x = 0;
        s8 since_press = 0;
        switch (tech) {
        case (CPUTECH_NEUTRAL):
            break;
        case (CPUTECH_AWAY):
            stick_x = 40 * -Fighter_GetOpponentDir(cpu_data, hmn_data);
            break;
        case (CPUTECH_TOWARDS):
            stick_x = 40 * Fighter_GetOpponentDir(cpu_data, hmn_data);
            break;
        case (CPUTECH_NONE):
            since_press = -1;
            break;
        }

        // input tech
        cpu_data->input.timer_LR = since_press;
        cpu_data->cpu.lstickX = stick_x;
        break;
    }

    case (CPUSTATE_GETUP):
    {
        // if cpu is not in a down state, enter COUNTER
        if (cpu_data->state_id < ASID_DOWNBOUNDU || cpu_data->state_id > ASID_DOWNSPOTD)
        {
            eventData->cpu_state = CPUSTATE_COUNTER;
            goto CPULOGIC_COUNTER;
            break;
        }
        // if cpu is in non-wait down state, do nothing
        else if (cpu_data->state_id != ASID_DOWNWAITD && cpu_data->state_id != ASID_DOWNWAITU)
        {
            break;
        }

        // check to wait in miss tech
        if (eventData->cpu_miss_tech_wait_timer) {
            eventData->cpu_miss_tech_wait_timer--;
            break;
        } else {
            int wait_chance = LabOptions_Tech[OPTTECH_GETUPWAITCHANCE].val;
            if (Lab_Randi(100) < wait_chance) {
                eventData->cpu_miss_tech_wait_timer = 15;
                break;
            }
        }

        int getup = LabOptions_Tech[OPTTECH_GETUP].val;
        if (getup == CPUGETUP_RANDOM) {
            float roll = Lab_Randf() * 100.0f;
            float stand_chance = LabOptions_Tech[OPTTECH_GETUPSTANDCHANCE].val;
            float away_chance = LabOptions_Tech[OPTTECH_GETUPAWAYCHANCE].val;
            float toward_chance = LabOptions_Tech[OPTTECH_GETUPTOWARDCHANCE].val;

            if (roll < stand_chance)
                getup = CPUGETUP_STAND;
            else if (roll < stand_chance + away_chance)
                getup = CPUGETUP_AWAY;
            else if (roll < stand_chance + away_chance + toward_chance)
                getup = CPUGETUP_TOWARD;
            else
                getup = CPUGETUP_ATTACK;
        }

        // Execute the getup action
        switch (getup) {
        case CPUGETUP_STAND:
            cpu_data->cpu.lstickY = 127;
            break;
        case CPUGETUP_TOWARD:
            cpu_data->cpu.lstickX = 127 * Fighter_GetOpponentDir(cpu_data, hmn_data);
            break;
        case CPUGETUP_AWAY:
            cpu_data->cpu.lstickX = -127 * Fighter_GetOpponentDir(cpu_data, hmn_data);
            break;
        case CPUGETUP_ATTACK:
            cpu_data->cpu.held = PAD_BUTTON_A;
            break;
        }

        break;
    }

    case (CPUSTATE_COUNTER):
    CPULOGIC_COUNTER:
    {
        int actionable_this_frame = CPUAction_CheckASID(cpu, ASID_ACTIONABLE);

        // check if the CPU has been actionable yet
        if (eventData->cpu_isactionable == 0)
        {
            if (!actionable_this_frame) break;

            eventData->cpu_isactionable = 1;                       // set actionable flag to begin running code
            eventData->cpu_groundstate = cpu_data->phys.air_state; // remember initial ground state
        }

        // If started in the air, didnt finish action, but now grounded, perform ground action.
        // We don't do this for the ground->air transition because some grounded counter actions
        // put the CPU in the air. E.x. wavedash, aerial.
        if (
            eventData->cpu_countering_no_interrupt == 0
            && eventData->cpu_groundstate == 1
            && cpu_data->phys.air_state == 0
        ) {
            eventData->cpu_groundstate = 0;
        }
        
        if (
            eventData->cpu_hitkind != HITKIND_DAMAGE
            && eventData->cpu_hitkind != HITKIND_SHIELD 

            // Additional check for countering on grab release
            && last_state != ASID_CAPTURECUT 
            && last_state != ASID_CAPTUREJUMP
        ) {
            // wasnt hit, fell or something idk. enter start again
            goto CPUSTATE_ENTERSTART;
        }

        CounterInfo info = GetCounterInfo();
        if (info.disable)
            // We want to continue CPU behaviour when using counter delay,
            // so we skip the recovery entry in the case that the CPU is waiting in the air.
            goto CPULOGIC_START_NO_RECOVERY;

        // run counter logic
        if (info.action_id == 0) {
            eventData->cpu_state = CPUSTATE_NONE;
            goto CPULOGIC_NONE;
        } else {
            eventData->cpu_countering = true;
            if (Lab_CPUPerformAction(cpu, info.action_id, hmn)) {
                CPUAction *action = Lab_CPUActions[info.action_id];
                if (action->noActAfter) {
                    eventData->cpu_state = CPUSTATE_NONE;
                    goto CPULOGIC_NONE;
                } else {
                    eventData->cpu_state = CPUSTATE_RECOVER;
                }
            }
        }

        break;
    }

    case (CPUSTATE_RECOVER):
    CPULOGIC_RECOVER:
    {
        // if onstage, go back to start
        if (cpu_data->phys.air_state == 0)
        {

        CPUSTATE_ENTERSTART:
            // clear inputs

            // go to start
            CPUResetVars();
            goto CPULOGIC_START;
        }
        
        u32 opt_flags = RecoveryMenuOptFlags(cpu);
        Recovery_Think(cpu, opt_flags);

        break;
    }
    }

    // We need to reset the counter whenever the CPU is inactionable.
    // Otherwise, if the cpu is actionable in the air before landing,
    // then the countertimer value will increment even during tech options.
    if (CPUAction_CheckASID(cpu, ASID_ACTIONABLE) || eventData->cpu_countering) {
        eventData->cpu_countertimer++;
    } else {
        eventData->cpu_countertimer = 0;
    }

    // update cpu_hitshield
    if (eventData->cpu_hitshield == 0)
    {
        GOBJ *fighter = gobj_lookup[MATCHPLINK_FIGHTER];
        while (fighter != 0)
        {
            FighterData *fighter_data = fighter->userdata;

            // check if in guard off
            if (fighter_data->state_id == ASID_GUARDSETOFF)
            {
                eventData->cpu_hitshield = 1;
                break;
            }

            fighter = fighter->next;
        }
    }
}
int Update_CheckPause()
{
    HSD_Update *update = stc_hsd_update;
    int isChange = 0;

    // get their pad
    int controller = Fighter_GetControllerPort(stc_hmn_controller);
    HSD_Pad *pad = PadGetMaster(controller);

    // if event menu not showing, develop mode + pause input, toggle frame advance
    if ((Pause_CheckStatus(1) != 2) && (*stc_dblevel >= 3) && (pad->down & HSD_BUTTON_START))
    {
        LabOptions_General[OPTGEN_FRAME].val ^= 1;
        isChange = 1;
    }

    // menu paused
    else if (LabOptions_General[OPTGEN_FRAME].val == 1)
    {
        // check if unpaused
        if (update->pause_kind != PAUSEKIND_SYS)
        {
            // pause
            isChange = 1;
        }
    }

    // menu unpaused
    else
    {
        if (LabOptions_Record[OPTREC_STARTPAUSED].val && Record_GetCurrFrame() == 0)
        {
            HSD_Pad *pad = PadGetMaster(stc_hmn_controller);
            
            int input = false;
            int buttons = PAD_TRIGGER_Z | PAD_TRIGGER_L | PAD_TRIGGER_R
                | PAD_BUTTON_A | PAD_BUTTON_B | PAD_BUTTON_X | PAD_BUTTON_Y;  
            input |= (pad->held & buttons) != 0; 
            input |= fabs(pad->fstickX) >= STICK_DEADZONE; 
            input |= fabs(pad->fstickY) >= STICK_DEADZONE; 
            input |= fabs(pad->fsubstickX) >= STICK_DEADZONE; 
            input |= fabs(pad->fsubstickY) >= STICK_DEADZONE; 
            input |= pad->triggerLeft >= ANALOG_TRIGGER_THRESHOLD;
            input |= pad->triggerRight >= ANALOG_TRIGGER_THRESHOLD;
            
            if (update->pause_kind == PAUSEKIND_SYS) {
                isChange = input;
            } else {
                isChange = !input;
            }
        } else if (update->pause_kind == PAUSEKIND_SYS) {
            isChange = 1;
        }
    }

    return isChange;
}
int Update_CheckAdvance()
{
    HSD_Update *update = stc_hsd_update;
    int isAdvance = 0;

    int controller = Fighter_GetControllerPort(0);

    // get their pad
    HSD_Pad *pad = PadGetMaster(controller);
    HSD_Pad *engine_pad = PadGetEngine(controller);

    // get their advance input
    int advance_btn = LabValues_FrameAdvButtonMask[LabOptions_Controls[OPTCTRL_FRAME_ADVANCE].val];
    int decrement_btn = LabValues_FrameDecButtonMask[LabOptions_Controls[OPTCTRL_FRAME_DECREMENT].val];
    
    if (stc_recording_target_frame >= 0)
        return 1;

    if (Pause_CheckStatus(1) == 2)
        return 0;

    static int timer = 0;
    static int timer_dec = 0;

    if (LabOptions_General[OPTGEN_FRAME].val) {
        if (pad->held & advance_btn)
        {
            timer++;
    
            // advance if first press or holding more than 10 frames
            if (timer == 1 || timer > 30)
            {
                isAdvance = 1;
    
                // remove button input
                pad->down &= ~advance_btn;
                pad->held &= ~advance_btn;
                engine_pad->down &= ~advance_btn;
                engine_pad->held &= ~advance_btn;
    
                // if using L, remove analog press too
                if (advance_btn == HSD_TRIGGER_L)
                {
                    pad->triggerLeft = 0;
                    pad->ftriggerLeft = 0;
                    engine_pad->triggerLeft = 0;
                    engine_pad->ftriggerLeft = 0;
                }
                else if (advance_btn == HSD_TRIGGER_R)
                {
                    pad->triggerRight = 0;
                    pad->ftriggerRight = 0;
                    engine_pad->triggerRight = 0;
                    engine_pad->ftriggerRight = 0;
                }
            }
        } else {
            timer = 0;
            update->advance = 0;
        }

        if (pad->held & decrement_btn)
        {
            timer_dec++;

            int curr_frame = Record_GetCurrFrame();
            if (rec_state->is_initialized == 1 && (timer_dec == 1 || timer_dec > 30)) {
                Record_Restart(rec_state, Savestate_Silent);
                if (curr_frame > 0) {
                    stc_recording_target_frame = curr_frame - 1;
                    event_vars->flags |= EventVarsFlag_ForceGameLoop;
                    return 1;
                }
            }
        }
        else {
            timer_dec = 0;
        }
    }
    else
    {
        update->advance = 0;
        timer = 0;
        timer_dec = 0;
    }

    return isAdvance;
}
void DIDraw_Init(void)
{
    // Create DIDraw GOBJ
    GOBJ *didraw_gobj = GObj_Create(0, 0, 0);
    // Add gxlink
    GObj_AddGXLink(didraw_gobj, DIDraw_GX, 6, 0);
    // init didraw pointers
    for (int i = 0; i < 6; i++)
    {
        // for each subchar
        for (int j = 0; j < 2; j++)
        {
            didraws[i].num[j] = 0;
            didraws[i].vertices[j] = 0;

            sdidraws[i].num[j] = 0;
            sdidraws[i].cap[j] = 0;
            sdidraws[i].vertices[j] = 0;
        }
    }
}
void DIDraw_Update(void)
{
    static ECBSize ecb_size_def = {
        .topY = 9,
        .botY = 2.5,
        .left = {-3.3, 5.7},
        .right = {3.3, 5.7},
    };
    
    // if enabled and pause menu isnt shown, update di draw
    if ((LabOptions_General[OPTGEN_DI].val == 1)) //  && (Pause_CheckStatus(1) != 2)
    {
        for (int i = 0; i < 4; ++i) {
            GOBJ *fighter = Fighter_GetGObj(i);
            if (fighter == 0) continue;

            FighterData *fighter_data = fighter->userdata;
            int ply = fighter_data->ply;
            
            // SDI DISPLAY ---------------------------------------------------
            
            SDIDraw *sdidraw = &sdidraws[ply];

            if (IsHitlagVictim(fighter))
            { 
                int hitlag_left = fighter_data->dmg.hitlag_frames;
                int hitlag_passed = sdidraw->num[ply];
                int total_hitlag = hitlag_left + hitlag_passed;

                // realloc if undersized.
                if (total_hitlag > sdidraw->cap[ply]) {
                    Vec2 *vertices = calloc(sizeof(Vec2) * total_hitlag);
                    if (sdidraw->vertices[ply]) {
                        memcpy(vertices, sdidraw->vertices[ply], sdidraw->num[ply] * sizeof(Vec2));
                        HSD_Free(sdidraw->vertices[ply]);
                    }
                    sdidraw->vertices[ply] = vertices;
                    sdidraw->cap[ply] = total_hitlag;
                }
                
                sdidraw->vertices[ply][hitlag_passed] = (Vec2) {
                    .X = fighter_data->phys.pos.X,
                    .Y = fighter_data->phys.pos.Y,
                };
                
                // only actually draw if there was SDI
                if (
                    hitlag_passed == 0
                    || sdidraw->vertices[ply][hitlag_passed].X != sdidraw->vertices[ply][hitlag_passed-1].X
                    || sdidraw->vertices[ply][hitlag_passed].Y != sdidraw->vertices[ply][hitlag_passed-1].Y
                ) {
                    sdidraw->num[ply]++;
                }
            }
            else if (fighter_data->flags.hitstun == 0)
            {
                // don't show after histun ends
                sdidraw->num[ply] = 0;
            }
            
            // DI DISPLAY ---------------------------------------------------
            
            DIDraw *didraw = &didraws[ply];

            // if in hitlag and hitstun simulate and update trajectory
            if (fighter_data->flags.hitstun == 1)
            {
                // free old
                if (didraw->vertices[ply] != 0)
                {
                    HSD_Free(didraw->vertices[ply]);
                    didraw->num[ply] = 0;
                    didraw->vertices[ply] = 0;
                }

                // get player's inputs
                float lstickX;
                float lstickY;
                float cstickX;
                float cstickY;
                // for HMN players
                if (Fighter_GetSlotType(fighter_data->ply) == 0)
                {
                    HSD_Pad *pad;
                    if (Pause_CheckStatus(0) == 1) // if frame advance enabled, use master inputs
                        pad = PadGetMaster(fighter_data->pad_index);
                    else
                        pad = PadGetEngine(fighter_data->pad_index);
                    lstickX = pad->fstickX;
                    lstickY = pad->fstickY;
                    cstickX = pad->fsubstickX;
                    cstickY = pad->fsubstickY;
                }
                // for CPUs
                else
                {
                    lstickX = fighter_data->input.lstick.X;
                    lstickY = fighter_data->input.lstick.Y;
                    cstickX = fighter_data->input.cstick.X;
                    cstickY = fighter_data->input.cstick.Y;
                }

                // get kb vector
                Vec3 kb = fighter_data->phys.kb_vel;
                float kb_angle = atan2(kb.Y, kb.X);
                // init ASDI vector
                Vec3 asdi = {0, 0, 0};
                Vec3 asdi_orig = {0, 0, 0};
                // get fighter constants
                ftCommonData *ft_common = *stc_ftcommon;

                if (fighter_data->flags.hitlag) {
                    // Calculate ASDI
                    float asdi_mag = squaref(ft_common->asdi_mag);
                    float asdi_units = ft_common->asdi_units;
                    // CStick has priority, check if mag > 0.7
                    if (squaref(cstickX) + squaref(cstickY) >= asdi_mag)
                    {
                        asdi.X = cstickX * asdi_units;
                        asdi.Y = cstickY * asdi_units;
                    }
                    // now check if lstick mag > 0.7
                    else if (squaref(lstickX) + squaref(lstickY) >= asdi_mag)
                    {
                        asdi.X = lstickX * asdi_units;
                        asdi.Y = lstickY * asdi_units;
                    }
                    // Remember original ASDI
                    asdi_orig = asdi;

                    // Calculate TDI
                    if ((lstickX != 0) || (lstickY != 0)) // exclude input vector 0,0
                    {
                        // kb vector must exceed 0.00001
                        float kb_mult = (kb.Y * kb.Y) + (kb.X * kb.X);
                        if (kb_mult >= 0.00001)
                        {

                            // get values
                            float tdi_input = squaref((-1 * kb.X * lstickY) + (lstickX * kb.Y)) / kb_mult;
                            float max_angle = ft_common->tdi_maxAngle * M_1DEGREE;
                            float kb_mag = sqrtf(kb_mult);

                            // check to negate
                            Vec3 inputs = {lstickX, lstickY, 0};
                            Vec3 result;
                            VECCrossProduct(&kb, &inputs, &result);
                            if (result.Z < 0)
                                tdi_input *= -1;

                            // apply TDI
                            kb_angle = (max_angle * tdi_input) + kb_angle;

                            // New X KB
                            kb.X = cos(kb_angle) * kb_mag;
                            // New Y KB
                            kb.Y = sin(kb_angle) * kb_mag;
                        }
                    }
                }

                //simulation variables
                int air_state = fighter_data->phys.air_state;
                float y_vel = fighter_data->phys.self_vel.Y;
                Vec3 pos = fighter_data->phys.pos;
                float decay = ft_common->kb_frameDecay;
                float hitstun_frames;
                memcpy(&hitstun_frames, &fighter_data->state_var.state_var1, sizeof(float));
                int vertices_num = 0;    // used to track how many vertices will be needed
                int override_frames = 0; // used as an alternate countdown
                DIDrawCalculate *DICollData = calloc(sizeof(DIDrawCalculate) * hitstun_frames);
                CollData ecb;
                ECBSize ecb_size;

                // init ecb struct
                Coll_InitECB(&ecb);
                if (fighter_data->phys.air_state == 0) // copy ecb struct if grounded
                {
                    memcpy(&ecb.envFlags, &fighter_data->coll_data.envFlags, 0x28);
                }

                // simulate each frame of knockback
                for (int i = 0; i < hitstun_frames; i++)
                {

                    // update bone positions.  If loop count < noECBUpdate-remaining hitlag fraes, use current ECB bottom Y offset
                    if (vertices_num < (fighter_data->ecb_bot_lock_frames - fighter_data->dmg.hitlag_frames))
                    {

                        ecb_size.topY = fighter_data->coll_data.ecbCurr_top.Y;
                        ecb_size.botY = fighter_data->coll_data.ecbCurr_bot.Y;
                        ecb_size.left = fighter_data->coll_data.ecbCurr_left;
                        ecb_size.right = fighter_data->coll_data.ecbCurr_right;

                        // if grounded, ECB bottom is 0
                        if (air_state == 0)
                        {
                            ecb_size.botY = 0;
                        }
                    }
                    else
                    {
                        // use default ecb size
                        memcpy(&ecb_size, &ecb_size_def, sizeof(ECBSize));
                    }
                    // update ecb topN position
                    ecb.topN_Curr = pos;
                    ecb.topN_CurrCorrect = pos;

                    // apply ASDI
                    pos.X += asdi.X;
                    if (air_state != 0) // only apply Y asdi in the air
                    {
                        pos.Y += asdi.Y;
                    }
                    asdi.X = 0; // zero out ASDI
                    asdi.Y = 0; // zero out ASDI

                    // update y_vel
                    y_vel -= fighter_data->attr.gravity;
                    float terminal_velocity = fighter_data->attr.terminal_velocity * -1;
                    if (y_vel < terminal_velocity)
                        y_vel = terminal_velocity;
                    // decay KB vector
                    float angle = atan2(kb.Y, kb.X);
                    kb.X = kb.X - (cos(angle) * decay);
                    kb.Y = kb.Y - (sin(angle) * decay);

                    // add knockback
                    VECAdd(&pos, &kb, &pos);
                    // apply y_vel
                    pos.Y += y_vel;

                    // ecb prev = ecb curr
                    ecb.topN_Prev = ecb.topN_Curr;
                    // ecb curr = new position
                    ecb.topN_Curr = pos;

                    // only run X collision checks because theyre expensive
                    if (vertices_num >= DI_MaxColl)
                    {
                        DICollData[i].envFlags = 0; // spoof as not touching
                        pos = ecb.topN_Curr;        // position = projected
                    }

                    // update collision
                    else
                    {
                        // ground coll
                        if (air_state == 0)
                        {
                            int result = ECB_CollGround_PassLedge(&ecb, &ecb_size);
                            if (result == 0)
                            {
                                air_state = 1;
                            }
                        }
                        // air coll
                        else
                        {
                            ECB_CollAir(&ecb, &ecb_size);
                        }

                        // get corrected position
                        pos = ecb.topN_Curr;

                        // increment collision ID
                        ecb.coll_test += 1;

                        // perform stage collision code
                        if ((ecb.envFlags & ECB_GROUND) != 0)
                        {
                            // check if air->ground just occurred
                            if (air_state == 1)
                            {
                                // set grounded
                                air_state = 0;

                                // check if over max horizontal velocity
                                if (kb.X > ft_common->kb_maxVelX)
                                    kb.X = ft_common->kb_maxVelX;
                                if (kb.X < -ft_common->kb_maxVelX)
                                    kb.X = -ft_common->kb_maxVelX;

                                // adjust KB direction from slope
                                kb.X *= ecb.ground_slope.Y;
                                kb.Y *= ecb.ground_slope.X;

                                // zero out y_vel
                                y_vel = 0;

                                // zero out Y KB
                                kb.Y = 0;
                            }
                        }
                        else if ((ecb.envFlags & ECB_CEIL) != 0)
                        {
                            // only run this code when in the air
                            if (air_state == 1)
                            {
                                // combine KB and Gravity
                                Vec3 kb_temp = kb;
                                Vec3 vel_temp = {0, y_vel, 0};
                                VECAdd(&vel_temp, &kb_temp, &vel_temp);

                                // apply slope
                                VECMultAndAdd(&vel_temp, &ecb.ceil_slope);

                                // decay kb
                                kb.X = vel_temp.X * ft_common->kb_bounceDecay;
                                kb.Y = vel_temp.Y * ft_common->kb_bounceDecay;
                            }
                        }
                        else if ((ecb.envFlags & (ECB_WALLLEFT | ECB_WALLRIGHT)) != 0)
                        {
                            // only run this code when in the air
                            if (air_state == 1)
                            {

                                // get slope
                                Vec3 *slope;
                                if ((ecb.envFlags & ECB_WALLLEFT) != 0)
                                {
                                    slope = &ecb.leftwall_slope;
                                }
                                else
                                {
                                    slope = &ecb.rightwall_slope;
                                }

                                // combine KB and Gravity
                                Vec3 kb_temp = kb;
                                Vec3 vel_temp = {0, y_vel, 0};
                                VECAdd(&vel_temp, &kb_temp, &vel_temp);

                                // apply slope
                                VECMultAndAdd(&vel_temp, slope);

                                // decay kb
                                kb.X = vel_temp.X * ft_common->kb_bounceDecay;
                                kb.Y = vel_temp.Y * ft_common->kb_bounceDecay;

                                // zero y_vel
                                y_vel = 0;
                            }
                        }

                        // check for slide off
                        if (((ecb.envFlags & ECB_GROUND) == 0) && ((ecb.envFlags_prev & ECB_GROUND) != 0)) // not touching ground this frame, was touching last frame
                        {
                            if (override_frames == 0)
                                override_frames = 5; // terminate in 5 frames
                        }
                    }

                    // save this position
                    DICollData[i].pos.X = pos.X;
                    DICollData[i].pos.Y = pos.Y;
                    DICollData[i].kb_Y = kb.Y;
                    DICollData[i].ECBLeftY = ecb_size.left.Y;
                    DICollData[i].ECBTopY = ecb_size.topY;

                    // inc vertices count
                    vertices_num++;

                    // if override frames are set, decrement and exit
                    if (override_frames > 0)
                    {
                        override_frames--;
                        if (override_frames == 0)
                            break;
                    }
                }

                // alloc draw struct
                didraw->num[ply] = vertices_num + 2; // +2 for ASDI vertices
                // alloc vertices
                didraw->vertices[ply] = calloc(sizeof(Vec2) * (vertices_num + 2));

                // save ASDI first
                didraw->vertices[ply][0].X = fighter_data->coll_data.topN_Curr.X;
                didraw->vertices[ply][0].Y = fighter_data->coll_data.topN_Curr.Y + fighter_data->coll_data.ecbCurr_left.Y;
                didraw->vertices[ply][1].X = fighter_data->coll_data.topN_Curr.X + asdi_orig.X;
                didraw->vertices[ply][1].Y = fighter_data->coll_data.topN_Curr.Y + fighter_data->coll_data.ecbCurr_left.Y + asdi_orig.Y;

                // save this info to the draw struct
                for (int i = 0; i < vertices_num; i++)
                {
                    didraw->vertices[ply][i + 2].X = DICollData[i].pos.X;
                    didraw->vertices[ply][i + 2].Y = DICollData[i].pos.Y + ((DICollData[i].ECBLeftY + DICollData[i].ECBTopY) / 2);
                }

                // free the collision info
                HSD_Free(DICollData);
            }
            // if not in hitstun, zero out didraw
            else if (fighter_data->flags.hitstun == 0)
            {
                if (didraw->vertices[ply] != 0)
                {
                    HSD_Free(didraw->vertices[ply]);
                    didraw->num[ply] = 0;
                    didraw->vertices[ply] = 0;
                }
            }
        }
    }

    // is off, remove all di draw
    else
    {
        for (int i = 0; i < 6; i++)
            DIDraw_Reset(i);
    }
}

void DIDraw_Reset(int ply)
{
    DIDraw *didraw = &didraws[ply];
    SDIDraw *sdidraw = &sdidraws[ply];

    // all subchars
    for (int i = 0; i < 2; i++)
    {
        if (didraw->vertices[i] != 0)
        {
            HSD_Free(didraw->vertices[i]);
            didraw->num[i] = 0;
            didraw->vertices[i] = 0;
        }

        sdidraw->num[i] = 0;
    }
}

void DIDraw_GX(void)
{
    // if toggle enabled
    if (LabOptions_General[OPTGEN_DI].val == 1)
    {
        // draw each
        for (int i = 0; i < 6; i++)
        {
            // for each subchar
            for (int j = 0; j < 2; j++)
            {
                // SDI DISPLAY -------------------------------------------
                
                SDIDraw *sdidraw = &sdidraws[i];

                // if it exists
                if (sdidraw->num[j] > 1) {
                    int vertex_num = sdidraw->num[j];
                    Vec2 *vertices = sdidraw->vertices[j];

                    GFX_Params params = { .shape = GX_LINESTRIP, .size = 31 };
                    event_vars->GFX_Start(vertex_num + vertex_num - 2, params);

                    // draw each
                    for (int k = 1;;)
                    {
                        GXColor yellow = { 0xff, 0xff, 0x00, 0xff };
                        GXColor orange = { 0xff, 0xa5, 0x00, 0xff };

                        // alternate yellow/orange so it's easier to see individual inputs
                        GFX_AddVtx(vertices[k-1].X, vertices[k-1].Y, 0, yellow);
                        GFX_AddVtx(vertices[k].X, vertices[k].Y, 0, yellow);
                        if (++k >= vertex_num) break;

                        GFX_AddVtx(vertices[k-1].X, vertices[k-1].Y, 0, orange);
                        GFX_AddVtx(vertices[k].X, vertices[k].Y, 0, orange);
                        if (++k >= vertex_num) break;
                    }
                }

                // DI DISPLAY --------------------------------------------
                
                DIDraw *didraw = &didraws[i];
                
                // if it exists
                if (didraw->num[j] != 0)
                {
                    int vertex_num = didraw->num[j];
                    Vec2 *vertices = didraw->vertices[j];

                    GFX_Params params = { .shape = GX_LINESTRIP, .size = 31 };
                    event_vars->GFX_Start(vertex_num, params);

                    // draw each
                    for (int k = 0; k < vertex_num; k++)
                        GFX_AddVtx(vertices[k].X, vertices[k].Y, 0, (GXColor) { 0x00, 0x8a, 0xff, 0xff });
                }
            }
        }
    }
}

int CustomTDI_DirectionFactor(GOBJ *cpu, GOBJ *hmn, CustomTDI *di) {
    FighterData *hmn_data = hmn->userdata;
    FighterData *cpu_data = cpu->userdata;

    float diff = cpu_data->phys.pos.X - hmn_data->phys.pos.X;
    int cur_direction;
    if (diff > 3.f) {
        cur_direction = 1;
    } else if (diff < -3.f) {
        cur_direction = 0;
    } else {
        cur_direction = hmn_data->facing_direction > 0.f;
    }

    int di_direction = (di->reversing && di->direction != cur_direction) ? -1 : 1;
    return di_direction;
}

void Lab_SelectCustomTDI(GOBJ *menu_gobj)
{
    MenuData *menu_data = menu_gobj->userdata;
    evMenu *menuAssets = event_vars->menu_assets;

    // create bg gobj
    GOBJ *tdi_gobj = GObj_Create(0, 0, 0);
    TDIData *userdata = calloc(sizeof(TDIData));
    GObj_AddUserData(tdi_gobj, 4, HSD_Free, userdata);

    // load menu joint
    JOBJ *tdi_joint = JOBJ_LoadJoint(menuAssets->menu);
    GObj_AddObject(tdi_gobj, 3, tdi_joint);                                     // add to gobj
    GObj_AddGXLink(tdi_gobj, GXLink_Common, GXLINK_MENUMODEL, GXPRI_MENUMODEL); // add gx link
    menu_data->custom_gobj_think = CustomTDI_Update;                            // set callback

    // load current stick joints
    JOBJ *stick_joint = JOBJ_LoadJoint(stc_lab_data->stick);
    stick_joint->scale = (Vec3) {2, 2, 1};
    stick_joint->trans = (Vec3) {-6, -6, 0};
    userdata->stick_curr[0] = stick_joint;
    JOBJ_AddChild(tdi_gobj->hsd_object, stick_joint);
    // current c stick
    stick_joint = JOBJ_LoadJoint(stc_lab_data->cstick);
    stick_joint->scale = (Vec3) {2, 2, 1};
    stick_joint->trans = (Vec3) {6, -6, 0};
    userdata->stick_curr[1] = stick_joint;
    JOBJ_AddChild(tdi_gobj->hsd_object, stick_joint);

    // create stick curr text
    Text *text_curr = Text_CreateText(2, menu_data->canvas_menu);
    userdata->text_curr = text_curr;
    text_curr->kerning = 1;
    // scale canvas
    text_curr->viewport_scale.X = MENU_CANVASSCALE;
    text_curr->viewport_scale.Y = MENU_CANVASSCALE;
    // create hit num
    Text_AddSubtext(text_curr, -50, 185, " ");
    // create lstick coords
    for (int i = 0; i < 2; i++)
    {
        Text_AddSubtext(text_curr, -400, (80 + i * 40), " ");
    }
    // create cstick coords
    for (int i = 0; i < 2; i++)
    {
        Text_AddSubtext(text_curr, 250, (80 + i * 40), " ");
    }

    // create prev sticks
    for (int i = 0; i < TDI_DISPNUM; i++)
    {
        // left stick
        JOBJ *prevstick_joint = JOBJ_LoadJoint(stc_lab_data->stick);
        prevstick_joint->rot.X = 0.4;
        prevstick_joint->trans.X = -22 + (i * (55 / TDI_DISPNUM));
        prevstick_joint->trans.Y = 10;
        JOBJ_SetFlags(prevstick_joint, JOBJ_HIDDEN);
        userdata->stick_prev[i][0] = prevstick_joint;
        JOBJ_AddChild(tdi_gobj->hsd_object, prevstick_joint);

        // cstick
        prevstick_joint = JOBJ_LoadJoint(stc_lab_data->cstick);
        prevstick_joint->rot.X = 0.4;
        prevstick_joint->trans.X = -18 + (i * (55 / TDI_DISPNUM));
        prevstick_joint->trans.Y = 8;
        JOBJ_SetFlags(prevstick_joint, JOBJ_HIDDEN);
        userdata->stick_prev[i][1] = prevstick_joint;
        JOBJ_AddChild(tdi_gobj->hsd_object, prevstick_joint);

        // create text
        Text_AddSubtext(text_curr, (-460 + (i * ((55 * 19.6) / TDI_DISPNUM))), -100, " ");
    }

    // create description text
    Text_AddSubtext(text_curr, -460, 240, "Input TDI angles for the CPU to use.");
    Text_AddSubtext(text_curr, -460, 285, "A = Save Input  X = Delete Input  B = Return");
    Text_AddSubtext(text_curr, -460, 320, "Z = Reversible");

    // set pointers to custom gobj
    menu_data->custom_gobj = tdi_gobj;
    menu_data->custom_gobj_destroy = CustomTDI_Destroy;
}
int CustomTDI_Update(GOBJ *gobj)
{
    // get data
    TDIData *tdi_data = gobj->userdata;
    MenuData *menu_data = event_vars->menu_gobj->userdata;

    // get pausing players inputs
    HSD_Pad *pad = PadGetMaster(menu_data->controller_index);
    int inputs = pad->down;

    // if press A, save stick
    if ((inputs & HSD_BUTTON_A) && stc_tdi_val_num < TDI_HITNUM) {
        GOBJ *hmn = Fighter_GetGObj(0);
        GOBJ *cpu = Fighter_GetGObj(1);
        FighterData *hmn_data = hmn->userdata;
        FighterData *cpu_data = cpu->userdata;
        int direction = cpu_data->phys.pos.X < hmn_data->phys.pos.X ? 0 : 1;

        stc_tdi_vals[stc_tdi_val_num++] = (CustomTDI) {
            .lstickX = pad->fstickX,
            .lstickY = pad->fstickY,
            .cstickX = pad->fsubstickX,
            .cstickY = pad->fsubstickY,
            .reversing = false,
            .direction = direction,
        };
        SFX_PlayCommon(1);
    }

    if ((inputs & HSD_TRIGGER_Z) != 0 && stc_tdi_val_num > 0) {
        stc_tdi_vals[stc_tdi_val_num-1].reversing ^= 1;
        SFX_PlayCommon(1);
    }

    // if press X, go back a hit
    if ((inputs & HSD_BUTTON_X) && stc_tdi_val_num > 0) {
        stc_tdi_val_num--;
        SFX_PlayCommon(0);
    }

    // if press B, exit
    if (inputs & HSD_BUTTON_B)
    {
        CustomTDI_Destroy(gobj);
        return 1;
    }

    // update curr lstick
    JOBJ *stick_curr = tdi_data->stick_curr[0];
    stick_curr->rot.Y = pad->fstickX * 0.75;
    stick_curr->rot.X = pad->fstickY * 0.75 * -1;
    // update curr cstick
    stick_curr = tdi_data->stick_curr[1];
    stick_curr->rot.Y = pad->fsubstickX * 0.75;
    stick_curr->rot.X = pad->fsubstickY * 0.75 * -1;

    // Update curr stick coordinates
    Text *text_curr = tdi_data->text_curr;
    Text_SetText(text_curr, 0, "TDI: %d", stc_tdi_val_num + 1);
    Text_SetText(text_curr, 1, "X: %+.4f", pad->fstickX);
    Text_SetText(text_curr, 2, "Y: %+.4f", pad->fstickY);
    Text_SetText(text_curr, 3, "X: %+.4f", pad->fsubstickX);
    Text_SetText(text_curr, 4, "Y: %+.4f", pad->fsubstickY);

    // display previous sticks
    for (int i = 0; i < TDI_DISPNUM; i++)
    {
        JOBJ *lstick_prev = tdi_data->stick_prev[i][0];
        JOBJ *cstick_prev = tdi_data->stick_prev[i][1];
        int this_hit = i;
        if (stc_tdi_val_num > TDI_DISPNUM)
            this_hit = (stc_tdi_val_num - TDI_DISPNUM + i);

        // show stick
        if (i < stc_tdi_val_num)
        {
            // remove hidden flag
            JOBJ_ClearFlags(lstick_prev, JOBJ_HIDDEN);
            JOBJ_ClearFlags(cstick_prev, JOBJ_HIDDEN);

            // update rotation
            CustomTDI di = stc_tdi_vals[this_hit];
            lstick_prev->rot.Y = di.lstickX * 0.75;
            lstick_prev->rot.X = di.lstickY * -0.75;
            cstick_prev->rot.Y = di.cstickX * 0.75;
            cstick_prev->rot.X = di.cstickY * -0.75;

            // update text
            const char *str = di.reversing ? "TDI %d R" : "TDI %d";
            Text_SetText(text_curr, i + 5, str, this_hit + 1);
        }
        // hide stick
        else
        {
            // set hidden flag
            JOBJ_SetFlags(lstick_prev, JOBJ_HIDDEN);
            JOBJ_SetFlags(cstick_prev, JOBJ_HIDDEN);

            Text_SetText(text_curr, i + 5, " ");
        }
    }

    // update jobj
    JOBJ_SetMtxDirtySub(gobj->hsd_object);
    
    return 1;
}
void CustomTDI_Destroy(GOBJ *gobj)
{
    // get data
    TDIData *tdi_data = gobj->userdata;
    MenuData *menu_data = event_vars->menu_gobj->userdata;

    // set TDI to custom
    if (stc_tdi_val_num > 0) {
        int prev = LabOptions_CPU[OPTCPU_TDI].val;
        if (prev != CPUTDI_CUSTOM && prev != CPUTDI_RANDOM_CUSTOM)
            LabOptions_CPU[OPTCPU_TDI].val = CPUTDI_CUSTOM;
    }

    // free text
    Text_Destroy(tdi_data->text_curr);

    // destroy
    GObj_Destroy(gobj);

    // show menu
    menu_data->custom_gobj = 0;
    menu_data->custom_gobj_think = 0;
    menu_data->custom_gobj_destroy = 0;

    // play sfx
    SFX_PlayCommon(0);
}

static DOBJ *JOBJ_GetDObjChild(JOBJ *joint, int dobj_index)
{

    int count = 0;
    DOBJ *dobj = joint->dobj;

    while (count < dobj_index)
    {
        if (dobj->next == 0)
            assert("dobj not found!");

        else
            dobj = dobj->next;

        count++;
    }

    return dobj;
}

void Inputs_Think(GOBJ *gobj)
{
    Controller *controllers = gobj->userdata;
    bool show[4] = {false};

    if (Pause_CheckStatus(1) != 2) {
        switch (LabOptions_General[OPTGEN_INPUT].val) {
        case INPUTDISPLAY_OFF:
            break;
        case INPUTDISPLAY_HMN:
            show[0] = true;
            break;
        case INPUTDISPLAY_CPU:
            show[1] = true;
            break;
        case INPUTDISPLAY_HMN_AND_CPU:
            show[0] = true;
            show[1] = true;
            break;
        }
    }

    // update controllers
    for (int i = 0; i < 4; i++)
    {
        Controller *controller = &controllers[i];
        JOBJ *controller_jobj = controller->jobj;

        if (controller_jobj == NULL) continue;
        if (!show[i]) {
            // Aitch: I would LOVE to set the hidden flag instead of abusing the Z axis.
            // But for some reason it doesn't work! Lmk if you have a better idea.

            controller_jobj->trans.Z = -99999.0;
            //JOBJ_SetFlags(controller_jobj, JOBJ_HIDDEN);

            JOBJ_SetMtxDirtySub(controller_jobj);
            continue;
        }

        controller_jobj->trans.Z = 0.0;

        // get port and controller data
        GOBJ *fighter = Fighter_GetGObj(i);
        FighterData *ft_data = fighter->userdata;
        HSD_Pad *pad = PadGetEngine(ft_data->pad_index);

        float stickX, stickY, substickX, substickY, triggerR, triggerL;
        int held;

        if (Fighter_GetSlotType(ft_data->ply) == 0) {
            // show controller inputs
            stickX = pad->fstickX;
            stickY = pad->fstickY;
            substickX = pad->fsubstickX;
            substickY = pad->fsubstickY;
            triggerR = pad->ftriggerRight;
            triggerL = pad->ftriggerLeft;
            held = pad->held;
        } else {
            // show CPU inputs
            stickX = (float)ft_data->cpu.lstickX / 127.f;
            stickY = (float)ft_data->cpu.lstickY / 127.f;
            substickX = (float)ft_data->cpu.cstickX / 127.f;
            substickY = (float)ft_data->cpu.cstickY / 127.f;
            triggerR = (float)pad->ftriggerRight / 255.f;
            triggerL = (float)pad->ftriggerLeft / 255.f;
            held = ft_data->cpu.held;
        }

        // move lstick
        JOBJ *lstick_joint;
        JOBJ_GetChild(controller_jobj, &lstick_joint, 10, -1);
        lstick_joint->trans.X = stickX * 2.3;
        lstick_joint->trans.Y = stickY * 2.3;

        // move lstick
        JOBJ *rstick_joint;
        JOBJ_GetChild(controller_jobj, &rstick_joint, 8, -1);
        rstick_joint->trans.X = substickX * 2.3;
        rstick_joint->trans.Y = substickY * 2.3;

        // move ltrigger
        JOBJ *ltrig_joint;
        JOBJ_GetChild(controller_jobj, &ltrig_joint, button_lookup[BTN_L].jobj, -1);
        ltrig_joint->trans.X = triggerL * 0.5 + controller->ltrig_origin.X;
        ltrig_joint->trans.Z = triggerL * 1.5 + controller->ltrig_origin.Y;

        // move rtrigger
        JOBJ *rtrig_joint;
        JOBJ_GetChild(controller_jobj, &rtrig_joint, button_lookup[BTN_R].jobj, -1);
        rtrig_joint->trans.X = triggerR * -0.5 + controller->rtrig_origin.X;
        rtrig_joint->trans.Z = triggerR *  1.5 + controller->rtrig_origin.Y;

        // update button colors
        for (int i = 0; i < BTN_NUM; i++)
        {
            // Get buttons jobj and dobj from the lookup table
            JOBJ *button_jobj;
            JOBJ_GetChild(controller_jobj, &button_jobj, button_lookup[i].jobj, -1);
            DOBJ *button_dobj = JOBJ_GetDObjChild(button_jobj, button_lookup[i].dobj);

            // check if button is pressed
            if (held & button_bits[i])
            {
                // make white i guess for now
                GXColor color_pressed = INPUT_COLOR_PRESSED;
                button_dobj->mobj->mat->diffuse = color_pressed;
            }
            // not pressed, make the default color
            else
            {
                GXColor *color_released = &button_colors[i];
                button_dobj->mobj->mat->diffuse = *color_released;
            }
        }

        JOBJ_SetMtxDirtySub(controller_jobj);
    }
}

void Inputs_Init()
{
    // Create Input Display GOBJ
    GOBJ *input_gobj = GObj_Create(0, 0, 0);
    Controller *controllers = calloc(sizeof(Controller) * 4);
    GObj_AddUserData(input_gobj, 4, HSD_Free, controllers);
    GObj_AddProc(input_gobj, Inputs_Think, 4);

    // alloc a dummy root jobj
    JOBJDesc *root_desc = calloc(sizeof(JOBJDesc));
    root_desc->flags = JOBJ_ROOT_XLU | JOBJ_ROOT_TEXEDGE;
    root_desc->scale.X = 1;
    root_desc->scale.Y = 1;
    root_desc->scale.Z = 1;
    JOBJ *root = JOBJ_LoadJoint(root_desc);

    static Vec2 stc_pos[4] = {
        {13, 20},
        {23, 20},
        {13, 10},
        {23, 10},
    };

    int controller_count = 0;
    for (int i = 0; i < 4; i++)
    {
        int slot = Fighter_GetSlotType(i);
        if (slot != 0 && slot != 1)
            continue;

        Vec2 pos = stc_pos[controller_count++];

        Controller *controller = &controllers[i];

        // create jobj
        JOBJ *controller_jobj = JOBJ_LoadJoint(stc_lab_data->controller);
        controller->jobj = controller_jobj;
        controller_jobj->trans.X = pos.X;
        controller_jobj->trans.Y = pos.Y;
        JOBJ_AddChild(root, controller_jobj);

        // save trigger origins
        JOBJ *ltrig_jobj, *rtrig_jobj;
        JOBJ_GetChild(controller_jobj, &ltrig_jobj, button_lookup[BTN_L].jobj, -1);
        JOBJ_GetChild(controller_jobj, &rtrig_jobj, button_lookup[BTN_R].jobj, -1);
        controller->ltrig_origin.X = ltrig_jobj->trans.X;
        controller->ltrig_origin.Y = ltrig_jobj->trans.Z;
        controller->rtrig_origin.X = rtrig_jobj->trans.X;
        controller->rtrig_origin.Y = rtrig_jobj->trans.Z;
    }

    GObj_AddObject(input_gobj, 3, root);                              // add to gobj
    GObj_AddGXLink(input_gobj, GXLink_Common, INPUT_GXLINK, INPUT_GXPRI); // add gx link
}

void Record_CopySlot(GOBJ *menu_gobj) {
    int player = LabOptions_SlotManagement[OPTSLOT_PLAYER].val;
    int copy_slot = LabOptions_SlotManagement[OPTSLOT_SRC].val;
    int target_slot = LabOptions_SlotManagement[OPTSLOT_DST].val;
    if (copy_slot == target_slot) return;

    RecInputData_v1 **data;
    EventOption *chances;
    if (player == PLAYER_HMN) {
        data = rec_data.hmn_inputs;
        chances = LabOptions_SlotChancesHMN;
    } else {
        data = rec_data.cpu_inputs;
        chances = LabOptions_SlotChancesCPU;
    }

    chances[target_slot].disable = chances[copy_slot].disable;
    chances[target_slot].val = chances[copy_slot].val;
    memcpy(data[target_slot], data[copy_slot], sizeof(RecInputData_v1));

    s16 *values[REC_SLOTS];
    int value_count = EnabledSlotChances(chances, values);
    DistributeChances(values, value_count);
}

void Record_DeleteSlot(GOBJ *menu_gobj) {
    int player = LabOptions_SlotManagement[OPTSLOT_PLAYER].val;
    int delete_slot = LabOptions_SlotManagement[OPTSLOT_SRC].val;

    RecInputData_v1 **data;
    EventOption *chances;
    if (player == PLAYER_HMN) {
        data = rec_data.hmn_inputs;
        chances = LabOptions_SlotChancesHMN;
    } else {
        data = rec_data.cpu_inputs;
        chances = LabOptions_SlotChancesCPU;
    }
    chances[delete_slot].disable = 1;
    ReboundSlotChances(chances, delete_slot);
    data[delete_slot]->start_frame = -1;
    data[delete_slot]->num = 0;
}

void InitInputSlot(RecInputData_v1 **data) {
    *data = calloc(sizeof(RecInputData_v1));
    (*data)->start_frame = -1;
    (*data)->num = 0;
}

// Recording Functions
GOBJ *Record_Init()
{
    // Create GOBJ
    GOBJ *rec_gobj = GObj_Create(0, 7, 0);
    // Add per frame process
    GObj_AddProc(rec_gobj, Record_UpdateRNGSeed, 0);
    GObj_AddProc(rec_gobj, Record_Think, 3);

    evMenu *menuAssets = event_vars->menu_assets;
    JOBJ *playback = JOBJ_LoadJoint(menuAssets->playback);

    // save seek jobj
    JOBJ *seek;
    JOBJ_GetChild(playback, &seek, REC_SEEKJOINT, -1);
    rec_data.seek_jobj = seek;

    rec_data.restore_timer = 0;

    // save left and right seek bounds
    JOBJ *seek_bound[2];
    JOBJ_GetChild(playback, seek_bound, REC_LEFTBOUNDJOINT, REC_RIGHTBOUNDJOINT, -1);
    Vec3 seek_bound_pos;
    JOBJ_GetWorldPosition(seek_bound[0], 0, &seek_bound_pos);
    rec_data.seek_left = seek_bound_pos.X;
    JOBJ_GetWorldPosition(seek_bound[1], 0, &seek_bound_pos);
    rec_data.seek_right = seek_bound_pos.X;

    // Add to gobj
    GObj_AddObject(rec_gobj, 3, playback);
    // Add gxlink
    GObj_AddGXLink(rec_gobj, Record_GX, REC_GXLINK, GXPRI_RECJOINT);

    // Create text
    int canvas_index = Text_CreateCanvas(2, rec_gobj, 14, 15, 0, REC_GXLINK, GXPRI_RECTEXT, 19);
    Text *text = Text_CreateText(2, canvas_index);
    text->align = 1;
    text->kerning = 1;
    text->viewport_scale.X = REC_TEXTSCALE;
    text->viewport_scale.Y = REC_TEXTSCALE;

    // Get text positions
    JOBJ *text_joint[2];
    JOBJ_GetChild(playback, text_joint, REC_LEFTTEXTJOINT, REC_RIGHTTEXTJOINT, -1);
    Vec3 text_left, text_right;
    JOBJ_GetWorldPosition(text_joint[0], 0, &text_left);
    JOBJ_GetWorldPosition(text_joint[1], 0, &text_right);

    // Create subtexts for each side
    Text_AddSubtext(text, (text_left.X * 25), -(text_left.Y * 25), " ");
    Text_AddSubtext(text, (text_right.X * 25), -(text_right.Y) * 25, " ");
    rec_data.text = text;

    // alloc rec_state
    rec_state = calloc(sizeof(Savestate_v2));
    // set as not exist
    rec_state->is_initialized = 0;

    // disable menu options
    for (u32 i = 0; i < countof(LabOptions_Record); i++)
    {
        if (i != OPTREC_SAVE_LOAD)
            LabOptions_Record[i].disable = 1;
    }

    // allocate input arrays
    for (int i = 0; i < REC_SLOTS; i++)
    {
        InitInputSlot(&rec_data.hmn_inputs[i]);
        InitInputSlot(&rec_data.cpu_inputs[i]);
    }
    InitInputSlot(&rec_data.hmn_rerecord_inputs);
    InitInputSlot(&rec_data.cpu_rerecord_inputs);

    rec_data.rng_seed_recording = calloc(REC_LENGTH * sizeof(*rec_data.rng_seed_recording));
    rec_data.rng_seed_recording_num = 0;

    // init memcard stuff
    Memcard_InitWorkArea();
    Memcard_InitSnapshotList(HSD_MemAlloc(2112), HSD_MemAlloc(256064));

    return rec_gobj;
}
void Record_GX(GOBJ *gobj, int pass)
{
    bool hidden = *(u8*)(R13 + -0x4948);
    hidden |= LabOptions_Record[OPTREC_CPUMODE].val == 0 && LabOptions_Record[OPTREC_HMNMODE].val == 0;
    rec_data.text->hidden = hidden;
    if (hidden)
        return;

    // update UI position
    // the reason im doing this here is because i want it to update in the menu
    if (pass == 0)
    {
        JOBJ *seek = rec_data.seek_jobj;
        Text *text = rec_data.text;

        // get curr frame (the current position in the recording)
        int curr_frame = Record_GetCurrFrame();
        int end_frame = Record_GetEndFrame();

        int cpu_mode = LabOptions_Record[OPTREC_CPUMODE].val;
        int hmn_mode = LabOptions_Record[OPTREC_HMNMODE].val;
        
        // hide seek bar during recording
        if (cpu_mode == RECMODE_CPU_RECORD || hmn_mode == RECMODE_HMN_RECORD)
        {
            JOBJ_SetFlags(seek, JOBJ_HIDDEN);

            // correct record frame
            if (curr_frame >= REC_LENGTH)
                curr_frame = REC_LENGTH;

            // update seek bar frames
            Text_SetText(text, 0, "%d", curr_frame + 1);
            Text_SetText(text, 1, " ");

            // update color
            GXColor text_color;
            if (curr_frame == REC_LENGTH)
            {
                text_color.r = 255;
                text_color.g = 57;
                text_color.b = 62;
            }
            else if (((float)curr_frame / (float)REC_LENGTH) >= 0.75)
            {
                text_color.r = 255;
                text_color.g = 124;
                text_color.b = 36;
            }
            else
            {
                text_color.r = 255;
                text_color.g = 255;
                text_color.b = 255;
            }
            Text_SetColor(text, 0, &text_color);
        }
        // during playback
        else
        {
            JOBJ_ClearFlags(seek, JOBJ_HIDDEN);

            // if playing back with no recording, adjust both numbers
            int local_frame_seek = curr_frame + 1;
            if (curr_frame >= end_frame)
            {
                local_frame_seek = curr_frame + 1;
                end_frame = curr_frame + 1;
            }

            // update seek bar position
            float range = rec_data.seek_right - rec_data.seek_left;
            float curr_pos;
            curr_pos = (float)local_frame_seek / (float)end_frame;
            seek->trans.X = rec_data.seek_left + (curr_pos * range);
            JOBJ_ClearFlagsAll(seek, JOBJ_HIDDEN);
            JOBJ_SetMtxDirtySub(seek);

            // update seek bar frames
            Text_SetText(text, 0, "%d", local_frame_seek);
            Text_SetText(text, 1, "%d", end_frame);

            // if random playback, hide frame count and bar
            if ((LabOptions_Record[OPTREC_CPUSLOT].val == 0) || (LabOptions_Record[OPTREC_HMNSLOT].val == 0))
            {
                Text_SetText(text, 1, "?");          // hide count
                JOBJ_SetFlagsAll(seek, JOBJ_HIDDEN); // hide bar
            }

            // update color
            GXColor text_color;
            text_color.r = 255;
            text_color.g = 255;
            text_color.b = 255;
            Text_SetColor(text, 0, &text_color);
        }
    }

    GXLink_Common(gobj, pass);
}

/*
Aitch: It's a bit tricky to maintain consistent RNG.
I wanted each recording to have the same outcome each time through internal game RNG.
But we can't record the rng for each cpu/hmn slot independently.
Should I record one for each cpu slot? For each hmn slot? For each combination?
Hard to say. For now, just record rng from the last recording and use that for every playback.
This does mean that recording one slot might fail during playback after recording a different slots.
But in that case, you usually are mix and matching slots anyways so rng doesn't matter too much.
The case where you only have one single recording slot is the most important to have consistent.
This method also allows rwing exports to easily send the rng seeds for playback, removing randomness desyncs.
*/
void Record_UpdateRNGSeed(GOBJ *rec_gobj) {
    int curr_frame = Record_GetCurrFrame();
    if (Record_HMN_IsRecording() || Record_CPU_IsRecording()) {
        // record seed
        if (curr_frame < REC_LENGTH) {
            rec_data.rng_seed_recording[curr_frame] = *stc_rng_seed;
            if (curr_frame >= rec_data.rng_seed_recording_num)
                rec_data.rng_seed_recording_num = curr_frame + 1;
        }
    } else if (Record_HMN_IsPlayback() || Record_CPU_IsPlayback()) {
        // replay seed
        if (curr_frame < rec_data.rng_seed_recording_num)
            *stc_rng_seed = rec_data.rng_seed_recording[curr_frame];
    }
}

void Record_Think(GOBJ *rec_gobj)
{
    if (rec_state->is_initialized != 1) return;

    GOBJ *cpu = Fighter_GetGObj(1);
    FighterData *cpu_data = cpu->userdata;

    int hmn_slot = Record_GetSlot(0);
    int cpu_slot = Record_GetSlot(1);
    int curr_frame = Record_GetCurrFrame();

    RecInputData_v1 *hmn_inputs = rec_data.hmn_inputs[hmn_slot];
    RecInputData_v1 *cpu_inputs = rec_data.cpu_inputs[cpu_slot];
    int hmn_mode = LabOptions_Record[OPTREC_HMNMODE].val;
    int cpu_mode = LabOptions_Record[OPTREC_CPUMODE].val;
    
    // get longest recording
    int input_num = 0;
    if (hmn_mode == RECMODE_HMN_PLAYBACK && hmn_inputs->num > input_num) input_num = hmn_inputs->num;
    if (cpu_mode == RECMODE_CPU_PLAYBACK && cpu_inputs->num > input_num) input_num = cpu_inputs->num;

    // update inputs ---------------------------------------

    int adjusted_hmn_mode = hmn_mode;
    if (adjusted_hmn_mode > 0) // adjust hmn_mode to match cpu_mode
        adjusted_hmn_mode++;

    Record_Update(0, hmn_inputs, rec_data.hmn_rerecord_inputs, adjusted_hmn_mode);
    Record_Update(1, cpu_inputs, rec_data.cpu_rerecord_inputs, cpu_mode);

    // loop inputs check ------------------------------

    int loop_mode = LabOptions_Record[OPTREC_LOOP].val;
    int modes_allow_loop = !Record_HMN_IsRecording()
        && !Record_CPU_IsRecording()
        && cpu_mode != RECMODE_CPU_CONTROL;
    int has_inputs = input_num != 0;
    int past_last_input = curr_frame >= input_num;
    if (loop_mode & modes_allow_loop & has_inputs & past_last_input)
    {
        event_vars->game_timer = rec_state->frame;

        // reroll
        if (LabOptions_Record[OPTREC_HMNSLOT].val == 0)
            rec_data.hmn_rndm_slot = Record_GetRandomSlot(rec_data.hmn_inputs, LabOptions_SlotChancesHMN);
        if (LabOptions_Record[OPTREC_CPUSLOT].val == 0)
            rec_data.cpu_rndm_slot = Record_GetRandomSlot(rec_data.cpu_inputs, LabOptions_SlotChancesCPU);
    }

    // autorestore check -----------------------------------

    if (modes_allow_loop) {
        int autorestore_mode = LabOptions_Record[OPTREC_AUTORESTORE].val;
        int restore = false;
        LabData *event_data = event_vars->event_gobj->userdata;
        switch (autorestore_mode)
        {
            case (AUTORESTORE_NONE):
                break;
            case (AUTORESTORE_PLAYBACK_END):
            {
                restore = past_last_input & has_inputs;
                break;
            }
            case (AUTORESTORE_COUNTER):
            {
                int state = cpu_data->state_id;
                restore = event_data->cpu_countering
                    || (ASID_DEADDOWN <= state && state <= ASID_DEADUPFALLHITCAMERAICE)
                    // Aitch: temporary hack to reset before we add Counter Action (Ledge) options.
                    || state == ASID_CLIFFWAIT;
                break;
            }
        }

        // start restore timer on restore, and increment it if it has already started
        if (restore || rec_data.restore_timer > 0)
            rec_data.restore_timer++;

        if (rec_data.restore_timer >= AUTORESTORE_DELAY)
            Record_LoadSavestate(rec_state);
    }

    if (curr_frame >= stc_recording_target_frame) {
        event_vars->flags &= ~EventVarsFlag_ForceGameLoop;
        stc_recording_target_frame = -1;
    }
}

int Record_RearrangeButtons(RecInputs *inputs) {
    int held = 0;
    held |= inputs->btn_a << 8;
    held |= inputs->btn_b << 9;
    held |= inputs->btn_x << 10;
    held |= inputs->btn_y << 11;
    held |= inputs->btn_L << 6;
    held |= inputs->btn_R << 5;
    held |= inputs->btn_Z << 4;
    held |= inputs->btn_dpadup << 3;
    return held;
}

void Record_SetInputs(GOBJ *fighter, RecInputs *inputs, bool mirror) {
    FighterData *fighter_data = fighter->userdata;
    HSD_Pad *pad = PadGetEngine(fighter_data->pad_index);

    // read inputs
    pad->held = Record_RearrangeButtons(inputs);

    // stick signed bytes
    pad->stickX = inputs->stickX * (mirror ? -1 : 1);
    pad->stickY = inputs->stickY;
    pad->substickX = inputs->substickX * (mirror ? -1 : 1);
    pad->substickY = inputs->substickY;

    // stick floats
    pad->fstickX = ((float)inputs->stickX / 80) * (mirror ? -1 : 1);
    pad->fstickY = ((float)inputs->stickY / 80);
    pad->fsubstickX = ((float)inputs->substickX / 80) * (mirror ? -1 : 1);
    pad->fsubstickY = ((float)inputs->substickY / 80);

    // trigger byte
    pad->triggerRight = inputs->trigger;
    pad->triggerLeft = 0;

    // trigger float
    pad->ftriggerRight = ((float)inputs->trigger / 140);
    pad->ftriggerLeft = 0;
    
    // Aitch: Set the raw pad inputs as well.
    // Some UCF corrections (e.g. SDI) are based on the raw pad data.
    // Since we overwrite the pad inputs, we also need to overwrite the raw inputs.
    // Otherwise, the UCF corrections will not be triggered.
    // It would be nice to simply overwrite the raw inputs with recording inputs,
    // and let the game copy it over to the pads we wrote above and internal UCF pads,
    // but alas TM has too much cruft for this to be feasible.
    PADStatus *stat = PadGetRaw(fighter_data->pad_index);
    stat->button = pad->held;
    stat->stickX = pad->stickX;
    stat->stickY = pad->stickY;
    stat->substickX = pad->substickX;
    stat->substickY = pad->substickY;
    stat->triggerRight = pad->triggerRight;
    stat->triggerLeft = 0;
    stat->analogA = 0;
    stat->analogB = 0;
}

static void Record_ClampPad(s8 *store_x, s8 *store_y, s8 prev_raw_x, s8 prev_raw_y) {
    if (-6 <= prev_raw_y && prev_raw_y <= 6) {
        if (prev_raw_x <= -80) {
            *store_x = -80;
            *store_y = 0;
        }
        if (prev_raw_x >= 80) {
            *store_x = 80;
            *store_y = 0;
        }
    }
    else if (-6 <= prev_raw_x && prev_raw_x <= 6) {
        if (prev_raw_y <= -80) {
            *store_x = 0;
            *store_y = -80;
        }
        if (prev_raw_y >= 80) {
            *store_x = 0;
            *store_y = 80;
        }
    }
}

// assumes rec_mode_cpu
void Record_Update(int ply, RecInputData_v1 *input_data, RecInputData_v1 *rerecord_input_data, int rec_mode)
{
    GOBJ *fighter = Fighter_GetGObj(ply);
    FighterData *fighter_data = fighter->userdata;

    // get curr frame (the time since saving positions)
    int curr_frame = (event_vars->game_timer - rec_state->frame);

    // get the frame the recording starts on. i actually hate this code and need to change how this works
    int rec_start;
    if (input_data->start_frame == -1) // case 1: recording didnt start, use current frame
    {
        rec_start = curr_frame - 1;
    }
    else // case 2: recording has started, use the frame saved
    {
        rec_start = input_data->start_frame - rec_state->frame;
    }

    // Get HSD Pad
    HSD_Pad *pad = PadGetEngine(fighter_data->pad_index);

    // ensure we haven't taken over playback or set the cpu to counter
    bool cancelled = (ply == 0 && stc_playback_cancelled_hmn)
        || (ply == 1 && stc_playback_cancelled_cpu);
        
    // if the current frame before the recording ends
    if ((curr_frame) < (rec_start + REC_LENGTH))
    {
        switch (rec_mode)
        {
        case (RECMODE_CPU_OFF):
        case (RECMODE_CPU_CONTROL):
            break;
        case (RECMODE_CPU_RECORD):
        RECMODE_RECORD:
        {
            // recording has started BUT the player has jumped back behind it, move the start frame back
            if ((input_data->start_frame == -1) || (curr_frame < rec_start))
            {
                input_data->start_frame = (event_vars->game_timer - 1);
                rec_start = curr_frame - 1;
            }

            // store inputs
            int held = pad->held;
            RecInputs *inputs = &input_data->inputs[curr_frame - 1];
            inputs->btn_a = !!((held)&HSD_BUTTON_A);
            inputs->btn_b = !!((held)&HSD_BUTTON_B);
            inputs->btn_x = !!((held)&HSD_BUTTON_X);
            inputs->btn_y = !!((held)&HSD_BUTTON_Y);
            inputs->btn_L = !!((held)&HSD_TRIGGER_L);
            inputs->btn_R = !!((held)&HSD_TRIGGER_R);
            inputs->btn_Z = !!((held)&HSD_TRIGGER_Z);
            inputs->btn_dpadup = !!((held)&HSD_BUTTON_DPAD_UP);

            inputs->stickX = pad->stickX;
            inputs->stickY = pad->stickY;
            inputs->substickX = pad->substickX;
            inputs->substickY = pad->substickY;

            /*
                Aitch: The ucf 1.0 cardinal fix is not applied during playback, even when we set the raw pads.
                The fix injects inside of Fighter_Spaghetti_8006AD10.
                It checks the fighter's raw pad and if it's near the cardinal, then it places the fighter's stick value on the cardinal.
                It doesn't adjust the raw pads, or the engine pads, or the master pads. It reads the raw pad and set the stick vals in FighterData.
                Since we use the engine pad in recordings to save and load inputs, the ucf code doesn't read our written inputs and we don't read their written inputs.

                So we need to adjust the recorded inputs either during recording or during playback,
                but adjusting during playback doesn't work because we don't have access to the raw pads that we need to run the fix.
                So we do it here before storing the inputs.

                I'm not sure exactly why this doesn't work when we write the raw pad during playback like the other UCF codes,
                but I've been trying to fix this issue for 6 hours and I don't have the strength to question it.
            */
            PadLibData *p = stc_padlibdata;
            u8 index = (p->qread + p->qnum - 1) % p->qnum;
            PADStatus *prev_raw_pad = &p->queue[index].stat[fighter_data->pad_index];
            Record_ClampPad(&inputs->stickX, &inputs->stickY, prev_raw_pad->stickX, prev_raw_pad->stickY);
            Record_ClampPad(&inputs->substickX, &inputs->substickY, prev_raw_pad->substickX, prev_raw_pad->substickY);

            // trigger - find the one pressed down more
            u8 trigger = pad->triggerLeft;
            if (pad->triggerRight > trigger)
                trigger = pad->triggerRight;
            inputs->trigger = trigger;

            // update input_num
            input_data->num = (curr_frame - rec_start);

            break;
        }
        case (RECMODE_CPU_PLAYBACK):
        RECMODE_PLAYBACK:
        {
            if (cancelled)
                return;
            // ensure we have an input for this frame
            if (curr_frame < rec_start || (curr_frame - rec_start) > (input_data->num))
                return;

            RecInputs *inputs = &input_data->inputs[curr_frame - 1];
            Record_SetInputs(fighter, inputs, event_vars->loaded_mirrored);
            break;
        }
        case (RECMODE_CPU_RERECORD):
            // use rerecord inputs instead
            rerecord_input_data->inputs[curr_frame - 1] = input_data->inputs[curr_frame - 1];
            input_data = rerecord_input_data;
            
            if (cancelled)
                goto RECMODE_RECORD;
            else
                goto RECMODE_PLAYBACK;
        }
    }
}

bool Record_HMN_IsRecording(void)
{
    int mode = LabOptions_Record[OPTREC_HMNMODE].val;
    return mode == RECMODE_HMN_RECORD || mode == RECMODE_HMN_RERECORD;
}
bool Record_CPU_IsRecording(void)
{
    int mode = LabOptions_Record[OPTREC_CPUMODE].val;
    return mode == RECMODE_CPU_RECORD || mode == RECMODE_CPU_RERECORD;
}
bool Record_HMN_IsPlayback(void)
{
    return LabOptions_Record[OPTREC_HMNMODE].val == RECMODE_HMN_PLAYBACK;
}
bool Record_CPU_IsPlayback(void)
{
    return LabOptions_Record[OPTREC_CPUMODE].val == RECMODE_CPU_PLAYBACK;
}
bool Record_HMN_IsRandomSlot(void)
{
    return LabOptions_Record[OPTREC_HMNSLOT].val == 0;
}
bool Record_CPU_IsRandomSlot(void)
{
    return LabOptions_Record[OPTREC_CPUSLOT].val == 0;
}

void Record_InitState(GOBJ *menu_gobj)
{
    stc_playback_cancelled_hmn = false;
    stc_playback_cancelled_cpu = false;
    if (event_vars->Savestate_Save((Savestate_v2*)rec_state, 0)) {
        Record_OnSuccessfulSave(1);
    }
}

// returns time_diff
int Record_RemakeState(void)
{
    stc_playback_cancelled_hmn = false;
    stc_playback_cancelled_cpu = false;
    int prev_frame = rec_state->frame;
    if (event_vars->Savestate_Save((Savestate_v2*)rec_state, 0)) {
        Record_OnSuccessfulSave(0);
    }
    int new_frame = rec_state->frame;
    int time_diff = new_frame - prev_frame;
    
    // If we re-save during mirroring, then we NEED to show the new savestate as unmirrored.
    // That's just how savestates work. So to use old, unmirrored inputs, we need to reverse them in place.
    if (event_vars->loaded_mirrored) {
        // need to disable mirroring, as the new savestate is inherently unmirrored.
        event_vars->loaded_mirrored = false;
        
        LabOptions_Record[OPTREC_MIRRORED_PLAYBACK].val = OPTMIRROR_OFF;
        LabOptions_Record[OPTREC_HMNMODE].disable = 0;
        LabOptions_Record[OPTREC_CPUMODE].disable = 0;
        
        for (int ply = 0; ply < 2; ++ply) {
            for (int slot = 0; slot < REC_SLOTS; ++slot) {
                RecInputData_v1 *input_data;
                if (ply == 0)
                    input_data = rec_data.hmn_inputs[slot];
                else
                    input_data = rec_data.cpu_inputs[slot];

                int input_num = input_data->num;
                for (int input = 0; input <= input_num; ++input) {
                    RecInputs *inputs = &input_data->inputs[input];
                    inputs->stickX *= -1;
                    inputs->substickX *= -1;
                }
            }
        }
    }
    
    return time_diff;
}

void Record_ResaveState(GOBJ *menu_gobj)
{
    int time_diff = Record_RemakeState();
    
    // change start frame
    for (int ply = 0; ply < 2; ++ply) {
        for (int slot = 0; slot < REC_SLOTS; ++slot) {
            RecInputData_v1 *input_data;
            if (ply == 0)
                input_data = rec_data.hmn_inputs[slot];
            else
                input_data = rec_data.cpu_inputs[slot];

            if (input_data->start_frame != -1)
                input_data->start_frame += time_diff;
        }
    }
}

void Record_PruneState(GOBJ *menu_gobj)
{
    int time_diff = Record_RemakeState();
    
    // change start frame
    for (int ply = 0; ply < 2; ++ply) {
        for (int slot = 0; slot < REC_SLOTS; ++slot) {
            RecInputData_v1 *input_data;
            if (ply == 0)
                input_data = rec_data.hmn_inputs[slot];
            else
                input_data = rec_data.cpu_inputs[slot];

            if (input_data->start_frame != -1) {
                if (input_data->num > time_diff) {
                    input_data->num -= time_diff;
                    memmove(
                        &input_data->inputs[0],
                        &input_data->inputs[time_diff],
                        input_data->num * sizeof(RecInputs)
                    );
                    input_data->start_frame += time_diff;
                } else {
                    input_data->num = 0;
                }
            }
        }
    }
}
void Record_DeleteState(GOBJ *menu_gobj)
{
    rec_state->is_initialized = 0;

    stc_playback_cancelled_hmn = false;
    stc_playback_cancelled_cpu = false;
    for (u32 i = 0; i < countof(LabOptions_Record); i++)
    {
        if (i == OPTREC_SAVE_LOAD) {
            LabOptions_Record[i] = Record_Save;
            LabOptions_Record[i].disable = 0;
        } else {
            LabOptions_Record[i].val = (i == OPTREC_HMNSLOT || i == OPTREC_CPUSLOT) ? 1 : 0;
            LabOptions_Record[i].disable = 1;
        }
    }

    for (int i = 0; i < REC_SLOTS; ++i) {
        LabOptions_SlotChancesHMN[i].val = 0;
        LabOptions_SlotChancesCPU[i].val = 0;
        LabOptions_SlotChancesHMN[i].disable = 1;
        LabOptions_SlotChancesCPU[i].disable = 1;

        rec_data.hmn_inputs[i]->start_frame = -1;
        rec_data.hmn_inputs[i]->num = 0;
        rec_data.cpu_inputs[i]->start_frame = -1;
        rec_data.cpu_inputs[i]->num = 0;
    }

    LabMenu_Record.scroll = 0;
    LabMenu_Record.cursor = 0;
}
void Record_RestoreState(GOBJ *menu_gobj)
{
    Record_LoadSavestate(rec_state);
}
void Record_ChangeHMNSlot(GOBJ *menu_gobj, int value)
{
    // upon changing to random
    if (value == 0)
    {
        if (Record_HMN_IsRecording())
            LabOptions_Record[OPTREC_HMNSLOT].val = 1;
        else
            rec_data.hmn_rndm_slot = Record_GetRandomSlot(rec_data.hmn_inputs, LabOptions_SlotChancesHMN);
    }
    
    // copy back rerecorded slot
    if (LabOptions_Record[OPTREC_HMNMODE].val == RECMODE_HMN_RERECORD)
    {
        int prev_slot = LabOptions_Record[OPTREC_HMNSLOT].val_prev;
        if (prev_slot != 0)
            memcpy(rec_data.hmn_inputs[prev_slot - 1], rec_data.hmn_rerecord_inputs, sizeof(RecInputData_v1));

        memcpy(rec_data.hmn_rerecord_inputs, rec_data.hmn_inputs[Record_GetSlot(0)], sizeof(RecInputData_v1));
    }

    // reload save
    Record_LoadSavestate(rec_state);
}
void Record_ChangeCPUSlot(GOBJ *menu_gobj, int value)
{
    // upon changing to random
    if (value == 0)
    {
        if (Record_CPU_IsRecording())
            LabOptions_Record[OPTREC_CPUSLOT].val = 1;
        else
            rec_data.cpu_rndm_slot = Record_GetRandomSlot(rec_data.cpu_inputs, LabOptions_SlotChancesCPU);
    }
    
    // copy back rerecorded slot
    if (LabOptions_Record[OPTREC_CPUMODE].val == RECMODE_CPU_RERECORD)
    {
        int prev_slot = LabOptions_Record[OPTREC_CPUSLOT].val_prev;
        if (prev_slot != 0)
            memcpy(rec_data.cpu_inputs[prev_slot - 1], rec_data.cpu_rerecord_inputs, sizeof(RecInputData_v1));

        memcpy(rec_data.cpu_rerecord_inputs, rec_data.cpu_inputs[Record_GetSlot(1)], sizeof(RecInputData_v1));
    }

    // reload save
    Record_LoadSavestate(rec_state);
}

void Record_ChangeMode_Common(void)
{
    bool hmn_recording = Record_HMN_IsRecording();
    bool cpu_recording = Record_CPU_IsRecording();

    // ensure not recording to random slot
    if (hmn_recording && Record_HMN_IsRandomSlot())
        LabOptions_Record[OPTREC_HMNSLOT].val = 1;
    if (cpu_recording && Record_CPU_IsRandomSlot())
        LabOptions_Record[OPTREC_CPUSLOT].val = 1;

    // disable some options if recording
    if (hmn_recording || cpu_recording) {
        LabOptions_Record[OPTREC_LOOP].val = 0;
        LabOptions_Record[OPTREC_LOOP].disable = 1;
        LabOptions_Record[OPTREC_AUTORESTORE].val = AUTORESTORE_NONE;
        LabOptions_Record[OPTREC_AUTORESTORE].disable = 1;
    } else {
        LabOptions_Record[OPTREC_LOOP].disable = 0;
        LabOptions_Record[OPTREC_AUTORESTORE].disable = 0;
    }

    // Mirrored Playback is only available in playback and not in recording
    bool can_mirror = (Record_CPU_IsPlayback() || Record_CPU_IsPlayback()) && !(hmn_recording || cpu_recording);
    LabOptions_Record[OPTREC_MIRRORED_PLAYBACK].disable = !can_mirror;
}
void Record_ChangeHMNMode(GOBJ *menu_gobj, int value)
{
    // copy rerecorded slot
    if (LabOptions_Record[OPTREC_HMNMODE].val == RECMODE_HMN_RERECORD)
        memcpy(rec_data.hmn_rerecord_inputs, rec_data.hmn_inputs[Record_GetSlot(0)], sizeof(RecInputData_v1));
    
    // copy back rerecorded slot
    if (LabOptions_Record[OPTREC_HMNMODE].val_prev == RECMODE_HMN_RERECORD)
        memcpy(rec_data.hmn_inputs[Record_GetSlot(0)], rec_data.hmn_rerecord_inputs, sizeof(RecInputData_v1));
    
    if (value == RECMODE_HMN_PLAYBACK || value == RECMODE_HMN_RERECORD)
        Record_LoadSavestate(rec_state);
    Record_ChangeMode_Common();
}
void Record_ChangeCPUMode(GOBJ *menu_gobj, int value)
{
    // copy rerecorded slot
    if (LabOptions_Record[OPTREC_CPUMODE].val == RECMODE_CPU_RERECORD)
        memcpy(rec_data.cpu_rerecord_inputs, rec_data.cpu_inputs[Record_GetSlot(1)], sizeof(RecInputData_v1));
    
    // copy back rerecorded slot
    if (LabOptions_Record[OPTREC_CPUMODE].val_prev == RECMODE_CPU_RERECORD)
        memcpy(rec_data.cpu_inputs[Record_GetSlot(1)], rec_data.cpu_rerecord_inputs, sizeof(RecInputData_v1));
    
    if (value == RECMODE_CPU_PLAYBACK || value == RECMODE_CPU_RERECORD)
        Record_LoadSavestate(rec_state);
    Record_ChangeMode_Common();
}
void Record_ChangeMirroredPlayback(GOBJ *menu_gobj, int value)
{
    // Cannot change HMN/CPU Mode while mirrored playback is on.
    if (value != OPTMIRROR_OFF)
    {
        LabOptions_Record[OPTREC_HMNMODE].disable = 1;
        LabOptions_Record[OPTREC_CPUMODE].disable = 1;
    }
    else
    {
        LabOptions_Record[OPTREC_HMNMODE].disable = 0;
        LabOptions_Record[OPTREC_CPUMODE].disable = 0;
    }

    Record_LoadSavestate(rec_state);
}
int Record_GetRandomSlot(RecInputData_v1 **input_data, EventOption slot_menu[])
{
    s16 *chances[REC_SLOTS];
    int chance_count = EnabledSlotChances(slot_menu, chances);
    if (chance_count == 0) return 0;

    int slots[REC_SLOTS];
    int slot_num = 0;
    for (int i = 0; i < REC_SLOTS; ++i) {
        if (!slot_menu[i].disable)
            slots[slot_num++] = i;
    }

    int rand = Lab_Randi(100);

    for (int i = 0; i < chance_count; ++i) {
        int chance = (int)*chances[i];
        if (rand < chance)
            return slots[i];
        rand -= chance;
    }

    return 0;
}
int Record_GetSlot(int ply) {
    int slot;
    int random_slot;

    if (ply == 0) {
        slot = LabOptions_Record[OPTREC_HMNSLOT].val;
        random_slot = rec_data.hmn_rndm_slot;
    } else {
        slot = LabOptions_Record[OPTREC_CPUSLOT].val;
        random_slot = rec_data.cpu_rndm_slot;
    }

    if (slot == 0)
        slot = random_slot;
    else
        slot--;

    return slot;
}
int Record_PastLastInput(int ply)
{
    int slot = Record_GetSlot(ply);
    int curr_frame = Record_GetCurrFrame();
    RecInputData_v1 *inputs;
    if (ply == 0)
        inputs = rec_data.hmn_inputs[slot];
    else
        inputs = rec_data.cpu_inputs[slot];

    return curr_frame > inputs->num;
}
int Record_GetCurrFrame(void)
{
    return (event_vars->game_timer - 1) - rec_state->frame;
}
int Record_GetEndFrame(void)
{
    int hmn_slot = Record_GetSlot(0);
    int cpu_slot = Record_GetSlot(1);
    int curr_frame = Record_GetCurrFrame();

    RecInputData_v1 *hmn_inputs = rec_data.hmn_inputs[hmn_slot];
    RecInputData_v1 *cpu_inputs = rec_data.cpu_inputs[cpu_slot];

    // get what frame the longest recording ends on (savestate frame + recording start frame + recording time)
    int hmn_end_frame = 0;
    int cpu_end_frame = 0;
    if (hmn_inputs->start_frame != -1) // ensure a recording exists
        hmn_end_frame = (hmn_inputs->start_frame + hmn_inputs->num);
    if (cpu_inputs->start_frame != -1) // ensure a recording exists
        cpu_end_frame = (cpu_inputs->start_frame + cpu_inputs->num);

    // find the larger recording
    RecInputData_v1 *input_data = hmn_inputs;
    if (cpu_end_frame > hmn_end_frame)
        input_data = cpu_inputs;

    // get the frame the recording starts on. i actually hate this code and need to change how this works
    int rec_start;
    if (input_data->start_frame == -1) // case 1: recording didnt start, use current frame
        rec_start = curr_frame - 1;
    else // case 2: recording has started, use the frame saved
        rec_start = input_data->start_frame - rec_state->frame;

    // get end frame
    int end_frame = rec_start + input_data->num;

    return end_frame;
}
void Record_OnSuccessfulSave(int deleteRecordings)
{
    LabOptions_Record[OPTREC_SAVE_LOAD] = Record_Load;

    // enable other options
    for (u32 i = 0; i < countof(LabOptions_Record); i++)
    {
        if (i == OPTREC_MIRRORED_PLAYBACK ||
            (i == OPTREC_HMNMODE && LabOptions_Record[OPTREC_MIRRORED_PLAYBACK].val == 1) ||
            (i == OPTREC_CPUMODE && LabOptions_Record[OPTREC_MIRRORED_PLAYBACK].val == 1))
          continue;

        LabOptions_Record[i].disable = 0;
    }

    if (deleteRecordings) {
        // clear slots
        for (int i = 0; i < REC_SLOTS; i++)
        {
            // clear data
            memset(rec_data.hmn_inputs[i], 0, sizeof(RecInputData_v1));
            memset(rec_data.cpu_inputs[i], 0, sizeof(RecInputData_v1));

            // init frame this recording starts on
            rec_data.hmn_inputs[i]->start_frame = -1;
            rec_data.cpu_inputs[i]->start_frame = -1;
        }

        // init settings
        LabOptions_Record[OPTREC_HMNMODE].val = RECMODE_HMN_OFF;
        LabOptions_Record[OPTREC_HMNSLOT].val = 1; // set hmn to slot 1
        LabOptions_Record[OPTREC_CPUMODE].val = RECMODE_CPU_OFF;
        LabOptions_Record[OPTREC_CPUSLOT].val = 1; // set cpu to slot 1
        LabOptions_Record[OPTREC_MIRRORED_PLAYBACK].val = OPTMIRROR_OFF;
        LabOptions_Record[OPTREC_MIRRORED_PLAYBACK].disable = 1;
    }

    // also save to personal savestate
    
    event_vars->Savestate_Save(event_vars->savestate, 0);
    event_vars->savestate_saved_while_mirrored = event_vars->loaded_mirrored;
}
void Memcard_Wait()
{

    while (stc_memcard_work->is_done == 0)
    {
        blr2();
    }
}

void Record_ApplyRecording(u8 *recbuf) {
    ParsedExportData_v2 ed = ExportData_Import(recbuf);

    for (u32 event_idx = 0; event_idx < ed.event_count; ++event_idx) {
        u32 event = ed.events[event_idx];
        u32 event_offset = ed.event_offsets[event_idx];
        OSReport("apply event %u\n", event);
        ExportData_ApplyEvent(ed.event_data_stream + event_offset, event);
    }

    ExportData_Free(&ed);
}

void Record_FileLoad(int entrynum) {
    DVDFileInfo info;
    if (!DVDFastOpen(entrynum, &info)) {
        OSReport("failed to open recording file!\n");
        return;
    }
    int size = info.length;
    DVDClose(&info);

    u8 *buf = HSD_MemAlloc(size);
    int ret = File_ReadSync(entrynum, 0, buf, size, 0x21, 1);
    if (ret != 0) {
        Record_ApplyRecording(buf);
    }
    HSD_Free(buf);
}

void Record_MemcardLoad(int slot, int file_no)
{
    // search card for this save file
    u8 file_found = 0;
    char filename[32];
    int file_size;
    s32 memSize, sectorSize;
    if (CARDProbeEx(slot, &memSize, &sectorSize) == CARD_RESULT_READY)
    {
        // mount card
        stc_memcard_work->is_done = 0;
        if (CARDMountAsync(slot, stc_memcard_work->work_area, 0, Memcard_RemovedCallback) == CARD_RESULT_READY)
        {
            // check card
            Memcard_Wait();
            stc_memcard_work->is_done = 0;
            if (CARDCheckAsync(slot, Memcard_RemovedCallback) == CARD_RESULT_READY)
            {
                Memcard_Wait();

                CARDStat card_stat;
                if (CARDGetStatus(slot, file_no, &card_stat) == CARD_RESULT_READY)
                {
                    // check company code
                    if (strncmp(os_info->company, card_stat.company, sizeof(os_info->company)) == 0)
                    {
                        // check game name
                        if (strncmp(os_info->gameName, card_stat.gameName, sizeof(os_info->gameName)) == 0)
                        {
                            // check file name
                            if (strncmp("TMREC", card_stat.fileName, 5) == 0)
                            {
                                file_found = 1;
                                memcpy(filename, card_stat.fileName, sizeof(filename)); // copy filename to load after this
                                file_size = card_stat.length;
                            }
                        }
                    }
                }
            }

            CARDUnmount(slot);
            stc_memcard_work->is_done = 0;
        }
    }

    // if found, load it
    if (file_found == 1)
    {

        // setup load
        memcard_save.data = HSD_MemAlloc(file_size);
        memcard_save.x4 = 3;
        memcard_save.size = file_size;
        memcard_save.xc = -1;
        Memcard_ReqSaveLoad(slot, filename, &memcard_save, stc_memcard_info->file_name, 0, 0, 0);

        // wait to load
        int memcard_status = Memcard_CheckStatus();
        while (memcard_status == 11)
        {
            memcard_status = Memcard_CheckStatus();
        }

        // if file loaded successfully
        if (memcard_status == 0) {
            Record_ApplyRecording(memcard_save.data);
        }

        HSD_Free(memcard_save.data);
    }
}

void Record_RerollSlotRNG(void) {
    if (Record_HMN_IsPlayback() && Record_HMN_IsRandomSlot())
        rec_data.hmn_rndm_slot = Record_GetRandomSlot(rec_data.hmn_inputs, LabOptions_SlotChancesHMN);

    if (Record_CPU_IsPlayback() && Record_CPU_IsRandomSlot())
        rec_data.cpu_rndm_slot = Record_GetRandomSlot(rec_data.cpu_inputs, LabOptions_SlotChancesCPU);

    int plys[2] = {0, 1};
    int chances[2] = {
        LabOptions_SlotChancesHMN[OPTSLOTCHANCE_PERCENT].val,
        LabOptions_SlotChancesCPU[OPTSLOTCHANCE_PERCENT].val,
    };

    for (int i = 0; i < 2; ++i) {
        int chance = chances[i];
        if (!chance) continue;

        int ply = plys[i];
        GOBJ *fighter = Fighter_GetGObj(ply);
        FighterData *fighter_data = fighter->userdata;
        int percent = fighter_data->dmg.percent;
        
        int change = Lab_Randi(chance+1);
        percent += change;
        if (percent > 999) percent = 999;
        fighter_data->dmg.percent = percent;

        Fighter_SetHUDDamage(ply, percent);
    }
}

void Record_Restart(SavestateHeader *savestate, int flags) {
    if (!savestate->is_initialized) return;

    int mirror = LabOptions_Record[OPTREC_MIRRORED_PLAYBACK].val;
    if (mirror == OPTMIRROR_RANDOM)
        mirror = Lab_Randi(2);

    // if a non-major savestate is saved while mirrored, we need to unmirror again.
    if (savestate != rec_state)
        mirror = mirror != event_vars->savestate_saved_while_mirrored;
    event_vars->loaded_mirrored = mirror;

    event_vars->game_timer = rec_state->frame;
    rec_data.restore_timer = 0;

    action_log_cur = countof(action_log); // disable action log

    CPUResetVars();

    hitbox_trail_i = 0;
    memset(hitbox_trails, 0, sizeof(hitbox_trails));

    stc_playback_cancelled_hmn = false;
    stc_playback_cancelled_cpu = false;
    
    if (mirror) flags |= Savestate_Mirror;
    event_vars->Savestate_Load(savestate, flags);
}

void Record_LoadSavestate(SavestateHeader *savestate) {
    if (event_vars->game_timer != savestate->frame)
        Record_Restart(savestate, 0);
    Record_RerollSlotRNG();
}

void Savestates_Update()
{

    /*
    So i have code to do this in events.c that runs based a variable in
    the EventDesc, but i need to execute code directly after loading state
    so im just gonna do this here...
    */

    static int save_timer[4] = {0}; // Array to track save timer for each fighter
    const int SAVE_THRESHOLD = 10;
    // not when pause menu is showing
    if (Pause_CheckStatus(1) != 2)
    {
        if (lockout_timer > 0)
        {
            lockout_timer--;
        }
        else
        {
            int savestate_mask = 0;
            int loadstate_mask = 0;
            
            {
                int dpad_r = LabOptions_Controls[OPTCTRL_DPAD_RIGHT].val;
                int dpad_l = LabOptions_Controls[OPTCTRL_DPAD_LEFT].val;
                if (dpad_r == DPAD_R_SAVE_STATE) savestate_mask = HSD_BUTTON_DPAD_RIGHT;
                if (dpad_l == DPAD_L_LOAD_STATE) loadstate_mask = HSD_BUTTON_DPAD_LEFT;
            }

            // loop through all controller ports
            for (int port = 0; port < 4; port++)
            {
                HSD_Pad *pad = PadGetMaster(port);
                if (pad == NULL) continue; // Skip if no controller in this port

                // Save state (D-pad right)
                if (pad->held & savestate_mask)
                {
                    save_timer[port]++;
                    if (save_timer[port] == SAVE_THRESHOLD)
                    {
                        // save state
                        event_vars->Savestate_Save(event_vars->savestate, 0);
                        event_vars->savestate_saved_while_mirrored = event_vars->loaded_mirrored;
                        save_timer[port] = 0; // Reset timer after saving
                        lockout_timer = LOCKOUT_DURATION;
                    }
                }
                else
                {
                    save_timer[port] = 0; // Reset timer if button is released
                }

                // Load state (D-pad left)
                if (pad->down & loadstate_mask)
                {
                    // load state
                    Record_LoadSavestate(&event_vars->savestate->header);
                    stc_playback_cancelled_hmn = false;
                    stc_playback_cancelled_cpu = false;

                    // re-roll random slot
                    if (LabOptions_Record[OPTREC_HMNSLOT].val == 0)
                    {
                        rec_data.hmn_rndm_slot = Record_GetRandomSlot(rec_data.hmn_inputs, LabOptions_SlotChancesHMN);
                    }
                    if (LabOptions_Record[OPTREC_CPUSLOT].val == 0)
                    {
                        rec_data.cpu_rndm_slot = Record_GetRandomSlot(rec_data.cpu_inputs, LabOptions_SlotChancesCPU);
                    }
                }
            }
        }
    }
}

// Export functions
static char *keyboard_rows[2][4] = {
    {"1234567890", "qwertyuiop", "asdfghjkl-", "zxcvbnm,./"},
    {"!   %^  ()", "QWERTYUIOP", "ASDFGHJKL:", "ZXCVBNM<>?"}
};
int RowPixelToBlockPixel(int pixel_x, int pixel_y, int width, int height)
{

    // get block width and height
    int block_width = divide_roundup(width, 4);

    // get block num
    int block_num = ((pixel_y / 4) * block_width) + (pixel_x / 4);

    // get pixels x and y within this block
    int block_pos_x = pixel_x % 4;
    int block_pos_y = pixel_y % 4;

    // get block pixel index
    int block_pixel = (block_num * 16) + (block_pos_y * 4) + block_pos_x;

    return block_pixel;
}
void ImageScale(RGB565 *out_img, RGB565 *in_img, int OutWidth, int OutHeight, int InWidth, int InHeight)
{

    int x_ratio = (InWidth / OutWidth);
    int y_ratio = (InHeight / OutHeight);
    int px, py;
    int in_pixel, out_pixel;

    for (int y = 0; y < (OutHeight); y++)
    {
        for (int x = 0; x < (OutWidth); x++)
        {
            px = x * x_ratio;
            py = y * y_ratio;
            in_pixel = RowPixelToBlockPixel(x, y, OutWidth, OutHeight);
            out_pixel = RowPixelToBlockPixel(px, py, InWidth, InHeight);
            out_img[in_pixel] = in_img[out_pixel];
        }
    }
}

static void OptionSetEnabled(int i, bool enabled) {
    LabOptions_Export[i].val = enabled;
    LabOptions_Export[i].disable = !enabled;
}

void Export_MenuOpen(GOBJ *menu) {
    OptionSetEnabled(OPTEXP_RECORDING, rec_state->is_initialized);
    OptionSetEnabled(OPTEXP_SETTINGS_RECORDING, rec_state->is_initialized);
    OptionSetEnabled(OPTEXP_SETTINGS_ACTION_LOG, ActionLog_IsShowing());
    OptionSetEnabled(OPTEXP_SETTINGS_CUSTOM_OSDS, stc_custom_osd_state_num != 0);

    bool has_overlays = false;
    for (int i = 0; i < OVERLAY_COUNT; ++i) {
        has_overlays |= LabOptions_OverlaysHMN[i].val != 0;
        has_overlays |= LabOptions_OverlaysCPU[i].val != 0;
    }
    OptionSetEnabled(OPTEXP_SETTINGS_OVERLAYS, has_overlays);
    
    bool has_info_display = false;
    for (int i = 0; i < OPTINF_ROW_COUNT; ++i) {
        has_info_display |= LabOptions_InfoDisplayHMN[OPTINF_ROW1 + i].val != 0;
        has_info_display |= LabOptions_InfoDisplayCPU[OPTINF_ROW1 + i].val != 0;
    }
    OptionSetEnabled(OPTEXP_SETTINGS_INFO_DISPLAY, has_info_display);
}

static void Export_ApplySetting(EventOption *opt, s16 value) {
    s16 value_num = opt->kind == OPTKIND_TOGGLE ? 2 : opt->value_num;
    s16 value_min = opt->value_min;
    s16 value_max = value_min + value_num - 1;
    if (value < value_min || value_max < value) return;
    opt->val = value;
    if (opt->OnChange) opt->OnChange(event_vars->menu_gobj, opt->val);
}

static u32 Export_Min(u32 val, u32 max, bool *err) {
    if (val > max) {
        val = max;
        *err = true;
    }
    return val;
}

bool ExportData_ApplyEvent(void *data, u32 event) {
    bool err = false;

    #define fallthrough __attribute__((fallthrough));
    switch (event) {
        case RecEvent_Null: break;
        case RecEvent_MatchInit: break; // saved, but not actually used in v1!

        case RecEvent_Savestate_v1: {
            RecEventData_Savestate_v1 *state = data;
            memcpy(rec_state, state, sizeof(Savestate_v1));
            Record_LoadSavestate(rec_state);
            Record_OnSuccessfulSave(false);
        } break;

        case RecEvent_Savestate_v2: {
            RecEventData_Savestate_v2 *state = data;
            memcpy(rec_state, state, sizeof(Savestate_v2));
            Record_LoadSavestate(rec_state);
            Record_OnSuccessfulSave(false);
        } break;

        case RecEvent_RecordingSlot_v1: {
            static int slot_idx = 0;
            RecEventData_RecordingSlot_v1 *slot = data;
            if (slot_idx < 6) {
                memcpy(rec_data.hmn_inputs[slot_idx], &slot->rec_input_data, sizeof(RecInputData_v1));
            } else if (slot_idx < 12) {
                memcpy(rec_data.cpu_inputs[slot_idx-6], &slot->rec_input_data, sizeof(RecInputData_v1));
            } else {
                return true;
            }
            slot_idx++;
        } break;
        
        case RecEvent_RecordingSlot_v2: {
            RecEventData_RecordingSlot_v2 *src = data;

            RecInputData_v1 **slots;
            if (src->ply == 0) slots = rec_data.hmn_inputs;
            else if (src->ply == 1) slots = rec_data.cpu_inputs;
            else return true; 

            if (src->slot_idx >= REC_SLOTS) return true;
            RecInputData_v1 *slot = slots[src->slot_idx];
            slot->start_frame = src->start_frame;
            u32 input_count = Export_Min(src->input_count, REC_LENGTH, &err);
            slot->num = input_count;
            memcpy(slot->inputs, src->inputs, sizeof(RecInputs)*input_count);
        } break;

        case RecEvent_RNGSeedRecording: {
            RecEventData_RNGSeedRecording *src = data;
            u32 count = Export_Min(src->count, REC_LENGTH, &err);
            rec_data.rng_seed_recording_num = count;
            memcpy(rec_data.rng_seed_recording, src->seeds, sizeof(u32)*count);
        } break;

        case RecEvent_MenuSettings_Record_v2: {
            RecEventData_MenuSettings_Record_v2 *src = data;
            Export_ApplySetting(&LabOptions_Record[OPTREC_MIRRORED_PLAYBACK], src->mirror);
            Export_ApplySetting(&LabOptions_Record[OPTREC_PLAYBACK_COUNTER], src->cpu_counter);
            Export_ApplySetting(&LabOptions_Record[OPTREC_STARTPAUSED], src->start_paused);
            Export_ApplySetting(&LabOptions_SlotChancesHMN[OPTSLOTCHANCE_PERCENT], src->hmn_random_percent);
            Export_ApplySetting(&LabOptions_SlotChancesCPU[OPTSLOTCHANCE_PERCENT], src->cpu_random_percent);

            u32 count = Export_Min(countof(src->hmn_slot_chances), REC_SLOTS, &err);
            for (u32 i = 0; i < count; ++i) {
                Export_ApplySetting(&LabOptions_SlotChancesHMN[OPTSLOTCHANCE_1 + i], src->hmn_slot_chances[i]);
                Export_ApplySetting(&LabOptions_SlotChancesCPU[OPTSLOTCHANCE_1 + i], src->cpu_slot_chances[i]);
            }
        } fallthrough; // apply v1 afterwards

        case RecEvent_MenuSettings_Record_v1: {
            RecEventData_MenuSettings_Record_v1 *src = data;
            Export_ApplySetting(&LabOptions_Record[OPTREC_HMNMODE], src->hmn_mode);
            Export_ApplySetting(&LabOptions_Record[OPTREC_HMNSLOT], src->hmn_slot);
            Export_ApplySetting(&LabOptions_Record[OPTREC_CPUMODE], src->cpu_mode);
            Export_ApplySetting(&LabOptions_Record[OPTREC_CPUSLOT], src->cpu_slot);
            Export_ApplySetting(&LabOptions_Record[OPTREC_LOOP], src->loop_inputs);
            Export_ApplySetting(&LabOptions_Record[OPTREC_AUTORESTORE], src->auto_restore);
        } break;
        
        case RecEvent_MenuSettings_BehaviorOptions: {
            RecEventData_MenuSettings_BehaviorOptions *src = data;
            Export_ApplySetting(&LabOptions_CPU[OPTCPU_BEHAVE], src->behavior);
            Export_ApplySetting(&LabOptions_CPU[OPTCPU_SHIELDDIR], src->shield_angle);
            Export_ApplySetting(&LabOptions_CPU[OPTCPU_MASH], src->mash);
            Export_ApplySetting(&LabOptions_CPU[OPTCPU_SHIELD], src->inf_shield);
            Export_ApplySetting(&LabOptions_CPU[OPTCPU_SHIELDHEALTH], src->inf_shield_health);
            Export_ApplySetting(&LabOptions_CPU[OPTCPU_SHIELDDIR], src->shield_dir);
            Export_ApplySetting(&LabOptions_CPU[OPTCPU_INTANG], src->intang);
            Export_ApplySetting(&LabOptions_CPU[OPTCPU_GRABRELEASE], src->grab_release);
            Export_ApplySetting(&LabOptions_CPU[OPTCPU_CTRAIR], src->counter_air);
            Export_ApplySetting(&LabOptions_CPU[OPTCPU_CTRGRND], src->counter_ground);
            Export_ApplySetting(&LabOptions_CPU[OPTCPU_CTRSHIELD], src->counter_shield);
            Export_ApplySetting(&LabOptions_CPU[OPTCPU_CTRFRAMES], src->counter_delay);

            u32 count = Export_Min(countof(src->counter_advanced), ADV_COUNTER_COUNT, &err);
            for (u32 i = 0; i < count; ++i) {
                EventOption *adv_dst = LabOptions_AdvCounter[i];
                AdvancedCounterAction *adv_src = &src->counter_advanced[i];
                Export_ApplySetting(&adv_dst[OPTCTR_LOGIC], adv_src->counter_logic);
                Export_ApplySetting(&adv_dst[OPTCTR_CTRAIR], adv_src->counter_air);
                Export_ApplySetting(&adv_dst[OPTCTR_CTRGRND], adv_src->counter_ground);
                Export_ApplySetting(&adv_dst[OPTCTR_CTRSHIELD], adv_src->counter_shield);
                Export_ApplySetting(&adv_dst[OPTCTR_DELAYAIR], adv_src->counter_delay_air);
                Export_ApplySetting(&adv_dst[OPTCTR_DELAYGRND], adv_src->counter_delay_ground);
                Export_ApplySetting(&adv_dst[OPTCTR_DELAYSHIELD], adv_src->counter_delay_shield);
            }
        } break;

        case RecEvent_MenuSettings_DIOptions: {
            RecEventData_MenuSettings_DIOptions *src = data;
            Export_ApplySetting(&LabOptions_CPU[OPTCPU_TDI], src->tdi_direction);
            Export_ApplySetting(&LabOptions_CPU[OPTCPU_SDINUM], src->sdi_count);
            Export_ApplySetting(&LabOptions_CPU[OPTCPU_SDIDIR], src->sdi_direction);
            Export_ApplySetting(&LabOptions_CPU[OPTCPU_ASDI], src->asdi_direction);
            
            for (u32 i = 0; i < countof(src->custom_tdi); ++i)
                stc_tdi_vals[i] = src->custom_tdi[i];
            stc_tdi_val_num = src->custom_tdi_count;
        } break;

        case RecEvent_MenuSettings_TechOptions: {
            RecEventData_MenuSettings_TechOptions *src = data;
            Export_ApplySetting(&LabOptions_Tech[OPTTECH_TECH], src->tech_direction);
            Export_ApplySetting(&LabOptions_Tech[OPTTECH_GETUP], src->getup_direction);
            Export_ApplySetting(&LabOptions_Tech[OPTTECH_INVISIBLE], src->invisibility);
            Export_ApplySetting(&LabOptions_Tech[OPTTECH_INVISIBLE_DELAY], src->invisibility_delay);
            Export_ApplySetting(&LabOptions_Tech[OPTTECH_SOUND], src->tech_sound);
            Export_ApplySetting(&LabOptions_Tech[OPTTECH_TRAP], src->simulate_tech_trap);
            Export_ApplySetting(&LabOptions_Tech[OPTTECH_LOCKOUT], src->tech_lockout);
            Export_ApplySetting(&LabOptions_Tech[OPTTECH_TECHINPLACECHANCE], src->chance_tech_in_place);
            Export_ApplySetting(&LabOptions_Tech[OPTTECH_TECHAWAYCHANCE], src->chance_tech_away);
            Export_ApplySetting(&LabOptions_Tech[OPTTECH_TECHTOWARDCHANCE], src->chance_tech_toward);
            Export_ApplySetting(&LabOptions_Tech[OPTTECH_MISSTECHCHANCE], src->chance_tech_miss);
            Export_ApplySetting(&LabOptions_Tech[OPTTECH_GETUPWAITCHANCE], src->chance_miss_wait);
            Export_ApplySetting(&LabOptions_Tech[OPTTECH_GETUPSTANDCHANCE], src->chance_miss_getup_in_place);
            Export_ApplySetting(&LabOptions_Tech[OPTTECH_GETUPAWAYCHANCE], src->chance_miss_getup_away);
            Export_ApplySetting(&LabOptions_Tech[OPTTECH_GETUPTOWARDCHANCE], src->chance_miss_getup_toward);
            Export_ApplySetting(&LabOptions_Tech[OPTTECH_GETUPATTACKCHANCE], src->chance_miss_getup_attack);
        } break;
        
        case RecEvent_MenuSettings_InfoDisplay: {
            RecEventData_MenuSettings_InfoDisplay *src = data;
            
            static EventOption *info_dst[2] = { LabOptions_InfoDisplayHMN, LabOptions_InfoDisplayCPU };
            for (u32 ply = 0; ply < 2; ++ply) {
                u32 count = Export_Min(countof(src->info[ply]), OPTINF_ROW_COUNT, &err);
                EventOption *dst = info_dst[ply];
                for (u32 i = 0; i < count; ++i)
                    Export_ApplySetting(&dst[OPTINF_ROW1 + i], src->info[ply][i]);
            }
        } break;

        case RecEvent_MenuSettings_ActionLog: {
            RecEventData_MenuSettings_ActionLog *src = data;
            u32 count = Export_Min(countof(src->actions), OPTCUSTOMOSD_MAX_ADDED, &err);
            for (u32 i = 0; i < count; ++i) {
                ActionLogAction *action_src = &src->actions[i];
                EventOption *action_dst = LabOptions_ActionLog[i];
                Export_ApplySetting(&action_dst[OPTACTIONLOG_ACTION], action_src->behavior);
                Export_ApplySetting(&action_dst[OPTACTIONLOG_STATE], action_src->state);
                Export_ApplySetting(&action_dst[OPTACTIONLOG_FRAME], action_src->min_state_frame);
                Export_ApplySetting(&action_dst[OPTACTIONLOG_LSTICK_X], action_src->min_lstick_x);
                Export_ApplySetting(&action_dst[OPTACTIONLOG_LSTICK_Y], action_src->min_lstick_y);
            }
        } break;

        case RecEvent_MenuSettings_CustomOSDs: {
            RecEventData_MenuSettings_CustomOSDs *src = data;
            u32 count = Export_Min(countof(src->states), OPTCUSTOMOSD_MAX_ADDED, &err); 
            stc_custom_osd_state_num = 0;
            for (u32 i = 0; i < count; ++i) {
                if (src->states[i] < 0) break;
                stc_custom_osd_states[i] = src->states[i];
                stc_custom_osd_state_num++;
            }
        } break;

        case RecEvent_MenuSettings_Overlays: {
            RecEventData_MenuSettings_Overlays *src_array = data;

            static EventOption *overlays_dst[2] = { LabOptions_OverlaysHMN, LabOptions_OverlaysCPU };
            for (u32 i = 0; i < 2; ++i) {
                EventOption *dst = overlays_dst[i];
                MenuSettings_Overlays_PerPly *src = &src_array->overlays[i];

                Export_ApplySetting(&dst[OVERLAY_ACTIONABLE], src->actionable);
                Export_ApplySetting(&dst[OVERLAY_HITSTUN], src->hitstun);
                Export_ApplySetting(&dst[OVERLAY_INVINCIBLE], src->invincible);
                Export_ApplySetting(&dst[OVERLAY_LEDGE_ACTIONABLE], src->ledge_actionable);
                Export_ApplySetting(&dst[OVERLAY_MISSED_LCANCEL], src->missed_lcancel);
                Export_ApplySetting(&dst[OVERLAY_CAN_FASTFALL], src->can_fastfall);
                Export_ApplySetting(&dst[OVERLAY_AUTOCANCEL], src->autocancel);
                Export_ApplySetting(&dst[OVERLAY_CROUCH], src->crouch);
                Export_ApplySetting(&dst[OVERLAY_WAIT], src->wait);
                Export_ApplySetting(&dst[OVERLAY_WALK], src->walk);
                Export_ApplySetting(&dst[OVERLAY_DASH], src->dash);
                Export_ApplySetting(&dst[OVERLAY_RUN], src->run);
                Export_ApplySetting(&dst[OVERLAY_JUMPS_USED], src->jumps_used);
                Export_ApplySetting(&dst[OVERLAY_FULLHOP], src->fullhop);
                Export_ApplySetting(&dst[OVERLAY_SHORTHOP], src->shorthop);
                Export_ApplySetting(&dst[OVERLAY_IASA], src->iasa);
                Export_ApplySetting(&dst[OVERLAY_SHIELD_STUN], src->shield_stun);
            }
        } break;
    
        case RecEvent_MenuSettings_RNGControl: {
            RecEventData_MenuSettings_RNGControl *src = data;
            event_vars->rng->peach_item = Export_Min(src->peach_item, RNG_SETTING_COUNT_PEACH_ITEM, &err);
            event_vars->rng->peach_fsmash = Export_Min(src->peach_fsmash, RNG_SETTING_COUNT_PEACH_FSMASH, &err);
            event_vars->rng->luigi_misfire = Export_Min(src->luigi_misfire, RNG_SETTING_COUNT_LUIGI_MISFIRE, &err);
            event_vars->rng->gnw_hammer = Export_Min(src->gnw_hammer, RNG_SETTING_COUNT_GNW_HAMMER, &err);
            event_vars->rng->nana_throw = Export_Min(src->nana_throw, RNG_SETTING_COUNT_NANA_THROW, &err);
        } break;

        case RecEvent_MenuSettings_DisplayOptions: {
            RecEventData_MenuSettings_DisplayOptions *src = data;
            Export_ApplySetting(&LabOptions_Display[OPTDISP_HUD], src->hud);
            Export_ApplySetting(&LabOptions_Display[OPTDISP_HITBOXES], src->hitboxes);
            Export_ApplySetting(&LabOptions_Display[OPTDISP_CHAR_MODEL], src->char_models);
            Export_ApplySetting(&LabOptions_Display[OPTDISP_ENV], src->env_collision);
            Export_ApplySetting(&LabOptions_Display[OPTDISP_STAGE_MODEL], src->stage_model);
            Export_ApplySetting(&LabOptions_Display[OPTDISP_EFFECTS], src->effects);
            Export_ApplySetting(&LabOptions_Display[OPTDISP_ITEMGRAB], src->item_grab_sizes);
        } break;

        default: {
            err = true;
            break;
        }
    }
    
    return err;
}

static void Export_CopyMenuSettings_Overlays(MenuSettings_Overlays_PerPly *dst, EventOption *options) {
    dst->actionable = options[OVERLAY_ACTIONABLE].val;
    dst->hitstun = options[OVERLAY_HITSTUN].val;
    dst->invincible = options[OVERLAY_INVINCIBLE].val;
    dst->ledge_actionable = options[OVERLAY_LEDGE_ACTIONABLE].val;
    dst->missed_lcancel = options[OVERLAY_MISSED_LCANCEL].val;
    dst->can_fastfall = options[OVERLAY_CAN_FASTFALL].val;
    dst->autocancel = options[OVERLAY_AUTOCANCEL].val;
    dst->crouch = options[OVERLAY_CROUCH].val;
    dst->wait = options[OVERLAY_WAIT].val;
    dst->walk = options[OVERLAY_WALK].val;
    dst->dash = options[OVERLAY_DASH].val;
    dst->run = options[OVERLAY_RUN].val;
    dst->jumps_used = options[OVERLAY_JUMPS_USED].val;
    dst->fullhop = options[OVERLAY_FULLHOP].val;
    dst->shorthop = options[OVERLAY_SHORTHOP].val;
    dst->iasa = options[OVERLAY_IASA].val;
    dst->shield_stun = options[OVERLAY_SHIELD_STUN].val;
}

static inline void StreamAppend(u8** dst, void *src, size_t size) {
    memcpy(*dst, src, size);
    *dst += size;
}

#define assert_event(name) if (events[event_write_i] != name) assert("bad " #name)

static void Export_CreateExportFile(void)
{
    #define EXPORT_MAX_EVENTS 64
    
    u32 events[EXPORT_MAX_EVENTS];
    u32 event_offsets[EXPORT_MAX_EVENTS];
    u32 event_count = 0;
    
    // find events to be saved --------------------------------------
    
    if (!rec_state->is_initialized) LabOptions_Export[OPTEXP_RECORDING].val = false;

    if (LabOptions_Export[OPTEXP_RECORDING].val) {
        if (rec_state->version_major <= 1) {
            events[event_count++] = RecEvent_Savestate_v1;
        } else if (rec_state->version_major == 2) {
            events[event_count++] = RecEvent_Savestate_v2;
        } else {
            assert("invalid savestate version!");
        }

        for (u32 i = 0; i < REC_SLOTS; ++i)
            if (rec_data.hmn_inputs[i]->start_frame >= 0) events[event_count++] = RecEvent_RecordingSlot_v2;
        for (u32 i = 0; i < REC_SLOTS; ++i)
            if (rec_data.cpu_inputs[i]->start_frame >= 0) events[event_count++] = RecEvent_RecordingSlot_v2;
    }
    
    if (LabOptions_Export[OPTEXP_SETTINGS_RECORDING].val)       events[event_count++] = RecEvent_MenuSettings_Record_v2;
    if (LabOptions_Export[OPTEXP_SETTINGS_BEHAVIOR].val)        events[event_count++] = RecEvent_MenuSettings_BehaviorOptions;
    if (LabOptions_Export[OPTEXP_SETTINGS_DI].val)              events[event_count++] = RecEvent_MenuSettings_DIOptions;
    if (LabOptions_Export[OPTEXP_SETTINGS_TECH].val)            events[event_count++] = RecEvent_MenuSettings_TechOptions;
    if (LabOptions_Export[OPTEXP_SETTINGS_CHARACTER_RNG].val)   events[event_count++] = RecEvent_MenuSettings_RNGControl;
    if (LabOptions_Export[OPTEXP_SETTINGS_ACTION_LOG].val)      events[event_count++] = RecEvent_MenuSettings_ActionLog;
    if (LabOptions_Export[OPTEXP_SETTINGS_CUSTOM_OSDS].val)     events[event_count++] = RecEvent_MenuSettings_CustomOSDs;
    if (LabOptions_Export[OPTEXP_SETTINGS_INFO_DISPLAY].val)    events[event_count++] = RecEvent_MenuSettings_InfoDisplay;
    if (LabOptions_Export[OPTEXP_SETTINGS_OVERLAYS].val)        events[event_count++] = RecEvent_MenuSettings_Overlays;
    if (LabOptions_Export[OPTEXP_SETTINGS_DISPLAY].val)         events[event_count++] = RecEvent_MenuSettings_DisplayOptions;

    // alloc event buffer --------------------------------------

    u32 eventbuf_size = 0;
    for (u32 i = 0; i < event_count; ++i) {
        event_offsets[i] = eventbuf_size;
        eventbuf_size += rec_event_data_sizes[events[i]];
    }
    u8 *eventbuf = HSD_MemAlloc(eventbuf_size + 32);
    memset(eventbuf, 0, eventbuf_size + 32);

    // write events --------------------------------------

    u32 event_write_i = 0;

    if (LabOptions_Export[OPTEXP_RECORDING].val) {
        if (rec_state->version_major <= 1) {
            RecEventData_Savestate_v1 *dst = (void*)&eventbuf[event_offsets[event_write_i++]];
            memcpy(dst, rec_state, sizeof(RecEventData_Savestate_v1));
        } else if (rec_state->version_major == 2) {
            RecEventData_Savestate_v2 *dst = (void*)&eventbuf[event_offsets[event_write_i++]];
            memcpy(dst, rec_state, sizeof(RecEventData_Savestate_v2));
        }

        for (u32 i = 0; i < REC_SLOTS; ++i) {
            if (rec_data.hmn_inputs[i]->start_frame >= 0) {
                assert_event(RecEvent_RecordingSlot_v2);
                RecEventData_RecordingSlot_v2 *dst = (void*)&eventbuf[event_offsets[event_write_i++]];
                dst->ply = 0;
                dst->slot_idx = i;
                dst->input_count = (u16)rec_data.hmn_inputs[i]->num;
                dst->start_frame = rec_data.hmn_inputs[i]->start_frame;
                memcpy(dst->inputs, rec_data.hmn_inputs[i]->inputs, sizeof(dst->inputs));
            }
        }
        for (u32 i = 0; i < REC_SLOTS; ++i) {
            if (rec_data.cpu_inputs[i]->start_frame >= 0) {
                assert_event(RecEvent_RecordingSlot_v2);
                RecEventData_RecordingSlot_v2 *dst = (void*)&eventbuf[event_offsets[event_write_i++]];
                dst->ply = 1;
                dst->slot_idx = i;
                dst->input_count = (u16)rec_data.cpu_inputs[i]->num;
                dst->start_frame = rec_data.cpu_inputs[i]->start_frame;
                memcpy(dst->inputs, rec_data.cpu_inputs[i]->inputs, sizeof(dst->inputs));
            }
        }
    }

    if (LabOptions_Export[OPTEXP_SETTINGS_RECORDING].val) {
        assert_event(RecEvent_MenuSettings_Record_v2);
        RecEventData_MenuSettings_Record_v2 *dst = (void*)&eventbuf[event_offsets[event_write_i++]];
        dst->v1.hmn_mode = LabOptions_Record[OPTREC_HMNMODE].val;
        dst->v1.hmn_slot = LabOptions_Record[OPTREC_HMNSLOT].val;
        dst->v1.cpu_mode = LabOptions_Record[OPTREC_CPUMODE].val;
        dst->v1.cpu_slot = LabOptions_Record[OPTREC_CPUSLOT].val;
        dst->v1.loop_inputs = LabOptions_Record[OPTREC_LOOP].val;
        dst->v1.auto_restore = LabOptions_Record[OPTREC_AUTORESTORE].val;
        dst->mirror = LabOptions_Record[OPTREC_MIRRORED_PLAYBACK].val;
        dst->cpu_counter = LabOptions_Record[OPTREC_PLAYBACK_COUNTER].val;
        dst->start_paused = LabOptions_Record[OPTREC_STARTPAUSED].val;
        dst->hmn_random_percent = LabOptions_SlotChancesHMN[OPTSLOTCHANCE_PERCENT].val;
        dst->cpu_random_percent = LabOptions_SlotChancesCPU[OPTSLOTCHANCE_PERCENT].val;
        
        if (REC_SLOTS > countof(dst->hmn_slot_chances)) assert("not enough rec slots!");
        for (u32 i = 0; i < REC_SLOTS; ++i) {
            dst->hmn_slot_chances[i] = LabOptions_SlotChancesHMN[OPTSLOTCHANCE_1 + i].val;
            dst->cpu_slot_chances[i] = LabOptions_SlotChancesCPU[OPTSLOTCHANCE_1 + i].val;
        }
    }

    if (LabOptions_Export[OPTEXP_SETTINGS_BEHAVIOR].val) {
        assert_event(RecEvent_MenuSettings_BehaviorOptions);
        RecEventData_MenuSettings_BehaviorOptions *dst = (void*)&eventbuf[event_offsets[event_write_i++]];
        dst->behavior = LabOptions_CPU[OPTCPU_BEHAVE].val;
        dst->shield_angle = LabOptions_CPU[OPTCPU_SHIELDDIR].val;
        dst->mash = LabOptions_CPU[OPTCPU_MASH].val;
        dst->inf_shield = LabOptions_CPU[OPTCPU_SHIELD].val;
        dst->inf_shield_health = LabOptions_CPU[OPTCPU_SHIELDHEALTH].val;
        dst->shield_dir = LabOptions_CPU[OPTCPU_SHIELDDIR].val;
        dst->intang = LabOptions_CPU[OPTCPU_INTANG].val;
        dst->grab_release = LabOptions_CPU[OPTCPU_GRABRELEASE].val;
        dst->counter_air = LabOptions_CPU[OPTCPU_CTRAIR].val;
        dst->counter_ground = LabOptions_CPU[OPTCPU_CTRGRND].val;
        dst->counter_shield = LabOptions_CPU[OPTCPU_CTRSHIELD].val;
        dst->counter_delay = LabOptions_CPU[OPTCPU_CTRFRAMES].val;

        if (ADV_COUNTER_COUNT > countof(dst->counter_advanced)) assert("not enough counter slots!");
        for (u32 i = 0; i < ADV_COUNTER_COUNT; ++i) {
            AdvancedCounterAction *adv_dst = &dst->counter_advanced[i];
            EventOption *adv_src = LabOptions_AdvCounter[i];
            adv_dst->counter_logic = adv_src[OPTCTR_LOGIC].val; 
            adv_dst->counter_air = adv_src[OPTCTR_CTRAIR].val; 
            adv_dst->counter_ground = adv_src[OPTCTR_CTRGRND].val; 
            adv_dst->counter_shield = adv_src[OPTCTR_CTRSHIELD].val; 
            adv_dst->counter_delay_air = adv_src[OPTCTR_DELAYAIR].val; 
            adv_dst->counter_delay_ground = adv_src[OPTCTR_DELAYGRND].val; 
            adv_dst->counter_delay_shield = adv_src[OPTCTR_DELAYSHIELD].val; 
        }
    }

    if (LabOptions_Export[OPTEXP_SETTINGS_DI].val) {
        assert_event(RecEvent_MenuSettings_DIOptions);
        RecEventData_MenuSettings_DIOptions *dst = (void*)&eventbuf[event_offsets[event_write_i++]];
        dst->tdi_direction = LabOptions_CPU[OPTCPU_TDI].val;
        dst->sdi_count = LabOptions_CPU[OPTCPU_SDINUM].val;
        dst->sdi_direction = LabOptions_CPU[OPTCPU_SDIDIR].val;
        dst->asdi_direction = LabOptions_CPU[OPTCPU_ASDI].val;
        
        if (stc_tdi_val_num > countof(dst->custom_tdi)) assert("not enough custom tdi slots!");
        dst->custom_tdi_count = stc_tdi_val_num;
        for (u32 i = 0; i < TDI_HITNUM; ++i)
            dst->custom_tdi[i] = stc_tdi_vals[i];
    }

    if (LabOptions_Export[OPTEXP_SETTINGS_TECH].val) {
        assert_event(RecEvent_MenuSettings_TechOptions);
        RecEventData_MenuSettings_TechOptions *dst = (void*)&eventbuf[event_offsets[event_write_i++]];
        dst->tech_direction = LabOptions_Tech[OPTTECH_TECH].val;
        dst->getup_direction = LabOptions_Tech[OPTTECH_GETUP].val;
        dst->invisibility = LabOptions_Tech[OPTTECH_INVISIBLE].val;
        dst->invisibility_delay = LabOptions_Tech[OPTTECH_INVISIBLE_DELAY].val;
        dst->tech_sound = LabOptions_Tech[OPTTECH_SOUND].val;
        dst->simulate_tech_trap = LabOptions_Tech[OPTTECH_TRAP].val;
        dst->tech_lockout = LabOptions_Tech[OPTTECH_LOCKOUT].val;
        dst->chance_tech_in_place = LabOptions_Tech[OPTTECH_TECHINPLACECHANCE].val;
        dst->chance_tech_away = LabOptions_Tech[OPTTECH_TECHAWAYCHANCE].val;
        dst->chance_tech_toward = LabOptions_Tech[OPTTECH_TECHTOWARDCHANCE].val;
        dst->chance_tech_miss = LabOptions_Tech[OPTTECH_MISSTECHCHANCE].val;
        dst->chance_miss_wait = LabOptions_Tech[OPTTECH_GETUPWAITCHANCE].val;
        dst->chance_miss_getup_in_place = LabOptions_Tech[OPTTECH_GETUPSTANDCHANCE].val;
        dst->chance_miss_getup_away = LabOptions_Tech[OPTTECH_GETUPAWAYCHANCE].val;
        dst->chance_miss_getup_toward = LabOptions_Tech[OPTTECH_GETUPTOWARDCHANCE].val;
        dst->chance_miss_getup_attack = LabOptions_Tech[OPTTECH_GETUPATTACKCHANCE].val;
    }

    if (LabOptions_Export[OPTEXP_SETTINGS_CHARACTER_RNG].val) {
        assert_event(RecEvent_MenuSettings_RNGControl);
        RecEventData_MenuSettings_RNGControl *dst = (void*)&eventbuf[event_offsets[event_write_i++]];
        dst->peach_item = event_vars->rng->peach_item;
        dst->peach_fsmash = event_vars->rng->peach_fsmash;
        dst->luigi_misfire = event_vars->rng->luigi_misfire;
        dst->gnw_hammer = event_vars->rng->gnw_hammer;
        dst->nana_throw = event_vars->rng->nana_throw;
    }

    if (LabOptions_Export[OPTEXP_SETTINGS_ACTION_LOG].val) {
        assert_event(RecEvent_MenuSettings_ActionLog);
        RecEventData_MenuSettings_ActionLog *dst = (void*)&eventbuf[event_offsets[event_write_i++]];
        if (ACTION_LOG_MAX > countof(dst->actions)) assert("not enough action log slots!");
        for (u32 i = 0; i < ACTION_LOG_MAX; ++i) {
            ActionLogAction *action_dst = &dst->actions[i];
            EventOption *action_src = LabOptions_ActionLog[i];
            action_dst->behavior = action_src[OPTACTIONLOG_ACTION].val;
            action_dst->state = action_src[OPTACTIONLOG_STATE].val;
            action_dst->min_state_frame = action_src[OPTACTIONLOG_FRAME].val;
            action_dst->min_lstick_x = action_src[OPTACTIONLOG_LSTICK_X].val;
            action_dst->min_lstick_y = action_src[OPTACTIONLOG_LSTICK_Y].val;
        }
    }

    if (LabOptions_Export[OPTEXP_SETTINGS_CUSTOM_OSDS].val) {
        assert_event(RecEvent_MenuSettings_CustomOSDs);
        RecEventData_MenuSettings_CustomOSDs *dst = (void*)&eventbuf[event_offsets[event_write_i++]];
        if (OPTCUSTOMOSD_MAX_ADDED > countof(dst->states)) assert("not enough custom OSD slots!");
        for (u32 i = 0; i < stc_custom_osd_state_num; ++i)
            dst->states[i] = stc_custom_osd_states[i];
        for (u32 i = stc_custom_osd_state_num; i < OPTCUSTOMOSD_MAX_ADDED; ++i)
            dst->states[i] = -1;
    }

    if (LabOptions_Export[OPTEXP_SETTINGS_INFO_DISPLAY].val) {
        assert_event(RecEvent_MenuSettings_InfoDisplay);
        RecEventData_MenuSettings_InfoDisplay *dst = (void*)&eventbuf[event_offsets[event_write_i++]];
        if (OPTINF_ROW_COUNT > countof(dst->info[0])) assert("not enough info display slots!");
        for (u32 i = 0; i < OPTINF_ROW_COUNT; ++i) {
            dst->info[0][i] = LabOptions_InfoDisplayHMN[OPTINF_ROW1 + i].val;
            dst->info[1][i] = LabOptions_InfoDisplayCPU[OPTINF_ROW1 + i].val;
        }
    }

    if (LabOptions_Export[OPTEXP_SETTINGS_OVERLAYS].val) {
        assert_event(RecEvent_MenuSettings_Overlays);
        RecEventData_MenuSettings_Overlays *dst = (void*)&eventbuf[event_offsets[event_write_i++]];
        Export_CopyMenuSettings_Overlays(&dst->overlays[0], LabOptions_OverlaysHMN);
        Export_CopyMenuSettings_Overlays(&dst->overlays[1], LabOptions_OverlaysCPU);
    }

    if (LabOptions_Export[OPTEXP_SETTINGS_DISPLAY].val) {
        assert_event(RecEvent_MenuSettings_DisplayOptions);
        RecEventData_MenuSettings_DisplayOptions *dst = (void*)&eventbuf[event_offsets[event_write_i++]];
        dst->hud = LabOptions_Display[OPTDISP_HUD].val;
        dst->hitboxes = LabOptions_Display[OPTDISP_HITBOXES].val;
        dst->char_models = LabOptions_Display[OPTDISP_CHAR_MODEL].val;
        dst->env_collision = LabOptions_Display[OPTDISP_ENV].val;
        dst->stage_model = LabOptions_Display[OPTDISP_STAGE_MODEL].val;
        dst->effects = LabOptions_Display[OPTDISP_EFFECTS].val;
        dst->item_grab_sizes = LabOptions_Display[OPTDISP_ITEMGRAB].val;
    }

    // alloc transfer buffer --------------------------------------

    u32 buf_noncompressed_size = sizeof(ExportMetadata) + 8 + countof(events)*sizeof(u32)*2;

    ExportData_v2 *buf = HSD_MemAlloc(buf_noncompressed_size + eventbuf_size); // overalloc, just in case
    memset(&buf->metadata, 0, sizeof(buf->metadata));

    // write export header --------------------------------------

    buf->event_count = event_count;
    buf->decompressed_event_data_stream_size = eventbuf_size;

    OSCalendarTime td;
    OSTicksToCalendarTime(OSGetTime(), &td);
    buf->metadata.version = 2;
    buf->metadata.image_width = RESIZE_WIDTH;
    buf->metadata.image_height = RESIZE_HEIGHT;
    buf->metadata.image_fmt = 4;
    buf->metadata.enable_hazards = !event_vars->event_desc->disable_hazards;
    buf->metadata.hmn = Fighter_GetExternalID(0);
    buf->metadata.hmn_costume = Fighter_GetCostumeID(0);
    buf->metadata.cpu = Fighter_GetExternalID(1);
    buf->metadata.cpu_costume = Fighter_GetCostumeID(1);
    buf->metadata.stage_external = Stage_GetExternalID();
    buf->metadata.stage_internal = Stage_ExternalToInternal(buf->metadata.stage_external);
    buf->metadata.month = td.mon + 1;
    buf->metadata.day = td.mday;
    buf->metadata.year = td.year;
    buf->metadata.hour = td.hour;
    buf->metadata.minute = td.min;
    buf->metadata.second = td.sec;

    // write events lists --------------------------------------

    u8 *stream = buf->stream;
    StreamAppend(&stream, events, event_count * sizeof(*events));
    StreamAppend(&stream, event_offsets, event_count * sizeof(*event_offsets));
    
    // write compressed events ---------------------------------

    stream += ExportData_Compress(stream, eventbuf, eventbuf_size);

    // we're done with the uncompressed event stream, so free it
    HSD_Free(eventbuf);

    // Transfer to memcard! ---------------------------------

    stc_transfer_buf = (u8*)buf;
    stc_transfer_buf_size = (u32)(stream - (u8*)buf);
}

void Export_StartExport(GOBJ *menu_gobj)
{
    MenuData *menu_data = menu_gobj->userdata;

    // create gobj
    GOBJ *export_gobj = GObj_Create(0, 0, 0);
    ExportData_v1 *export_data = calloc(sizeof(ExportData_v1));
    GObj_AddUserData(export_gobj, 4, HSD_Free, export_data);

    // load menu joint
    JOBJ *export_joint = JOBJ_LoadJoint(stc_lab_data->export_menu);
    GObj_AddObject(export_gobj, 3, export_joint);                                  // add to gobj
    GObj_AddGXLink(export_gobj, GXLink_Common, GXLINK_MENUMODEL, GXPRI_MENUMODEL); // add gx link
    menu_data->custom_gobj_think = Export_Think;                                   // set callback

    // save jobj pointers
    JOBJ_GetChild(export_joint, &export_data->memcard_jobj[0], EXP_MEMCARDAJOBJ, -1);
    JOBJ_GetChild(export_joint, &export_data->memcard_jobj[1], EXP_MEMCARDBJOBJ, -1);
    JOBJ_GetChild(export_joint, &export_data->screenshot_jobj, EXP_SCREENSHOTJOBJ, -1);
    JOBJ_GetChild(export_joint, &export_data->textbox_jobj, EXP_TEXTBOXJOBJ, -1);

    // hide all
    JOBJ_SetFlags(export_data->memcard_jobj[0], JOBJ_HIDDEN);
    JOBJ_SetFlags(export_data->memcard_jobj[1], JOBJ_HIDDEN);
    JOBJ_SetFlags(export_data->screenshot_jobj, JOBJ_HIDDEN);
    JOBJ_SetFlags(export_data->textbox_jobj, JOBJ_HIDDEN);

    export_data->filename_buffer = calloc(32 + 2); // +2 for terminator and cursor
    Export_SelCardInit(export_gobj);

    menu_data->custom_gobj = export_gobj;            // set custom gobj
    menu_data->custom_gobj_think = Export_Think;     // set think function
    menu_data->custom_gobj_destroy = Export_Destroy; // set destroy function

    Export_CreateExportFile();
}

int Export_Think(GOBJ *export_gobj)
{
    ExportData_v1 *export_data = export_gobj->userdata;
    int can_unpause = 0;

    switch (export_data->menu_index)
    {
    case (EXMENU_SELCARD):
    {
        can_unpause = Export_SelCardThink(export_gobj);
        break;
    }
    case (EXMENU_NAME):
    {
        can_unpause = Export_EnterNameThink(export_gobj);
        break;
    }
    case (EXMENU_CONFIRM):
    {
        can_unpause = Export_ConfirmThink(export_gobj);
        break;
    }
    }

    return can_unpause;
}
void Export_Destroy(GOBJ *export_gobj)
{
    ExportData_v1 *export_data = export_gobj->userdata;
    MenuData *menu_data = event_vars->menu_gobj->userdata;

    switch (export_data->menu_index)
    {
    case (EXMENU_SELCARD):
    {
        Export_SelCardExit(export_gobj);
        break;
    }
    case (EXMENU_NAME):
    {
        Export_EnterNameExit(export_gobj);
        break;
    }
    }

    // free buffer allocs
    HSD_Free(stc_transfer_buf);
    HSD_Free(export_data->filename_buffer);

    // destroy gobj
    GObj_Destroy(export_gobj);

    // show menu
    menu_data->custom_gobj = 0;
    menu_data->custom_gobj_think = 0;
    menu_data->custom_gobj_destroy = 0;
}
void Export_SelCardInit(GOBJ *export_gobj)
{
    ExportData_v1 *export_data = export_gobj->userdata;
    MenuData *menu_data = event_vars->menu_gobj->userdata;

    // show menu jobjs
    JOBJ_ClearFlags(export_data->memcard_jobj[0], JOBJ_HIDDEN);
    JOBJ_ClearFlags(export_data->memcard_jobj[1], JOBJ_HIDDEN);

    // create text
    Text *text_misc = Text_CreateText(2, menu_data->canvas_menu);
    export_data->text_misc = text_misc;
    text_misc->align = 1;
    text_misc->kerning = 1;
    // scale canvas
    text_misc->viewport_scale.X = MENU_CANVASSCALE;
    text_misc->viewport_scale.Y = MENU_CANVASSCALE;

    // create title text
    Text *text_title = Text_CreateText(2, menu_data->canvas_menu);
    export_data->text_title = text_title;
    text_title->kerning = 1;
    // scale canvas
    text_title->trans.X = -23;
    text_title->trans.Y = -18;
    text_title->viewport_scale.X = MENU_CANVASSCALE * 2;
    text_title->viewport_scale.Y = MENU_CANVASSCALE * 2;

    // create desc text
    Text *text_desc = Text_CreateText(2, menu_data->canvas_menu);
    export_data->text_desc = text_desc;
    text_desc->kerning = 1;
    // scale canvas
    text_desc->trans.X = -23;
    text_desc->trans.Y = 12;
    text_desc->viewport_scale.X = MENU_CANVASSCALE;
    text_desc->viewport_scale.Y = MENU_CANVASSCALE;

    Text_AddSubtext(text_title, 0, 0, "Select a Memory Card"); // add title
    Text_AddSubtext(text_desc, 0, 0, "");                      // add description

    // add dummy text
    Text_AddSubtext(text_misc, -165, 67, "Slot A");
    Text_AddSubtext(text_misc, 165, 67, "Slot B");

    // init memcard inserted status
    for (int i = 0; i < 2; i++)
    {
        export_data->is_inserted[i] = 0;
    }

    // init cursor
    export_data->menu_index = EXMENU_SELCARD;
    export_data->slot = 0;
}
int Export_SelCardThink(GOBJ *export_gobj)
{

    ExportData_v1 *export_data = export_gobj->userdata;

    int req_blocks = (divide_roundup(stc_transfer_buf_size, 8192) + 1);

    // get pausing players inputs
    HSD_Pad *pad = PadGetMaster(stc_hmn_controller);
    int inputs = pad->down;

    // update memcard info
    for (int i = 1; i >= 0; i--)
    {
        // probe slot
        u8 is_inserted;

        s32 memSize, sectorSize;
        if (CARDProbeEx(i, &memSize, &sectorSize) == CARD_RESULT_READY)
        {
            // if it was just inserted, get info
            if (export_data->is_inserted[i] == 0)
            {

                // mount card
                stc_memcard_work->is_done = 0;
                if (CARDMountAsync(i, stc_memcard_work->work_area, 0, Memcard_RemovedCallback) == CARD_RESULT_READY)
                {
                    // check card
                    Memcard_Wait();
                    stc_memcard_work->is_done = 0;
                    if (CARDCheckAsync(i, Memcard_RemovedCallback) == CARD_RESULT_READY)
                    {
                        Memcard_Wait();

                        // if we get this far, a valid memcard is inserted
                        is_inserted = 1;
                        SFX_PlayCommon(2);
                        //export_data->slot = i;  // move cursor to this

                        // get free blocks
                        s32 byteNotUsed, filesNotUsed;
                        if (CARDFreeBlocks(i, &byteNotUsed, &filesNotUsed) == CARD_RESULT_READY)
                        {
                            export_data->free_blocks[i] = (byteNotUsed / 8192);
                            export_data->free_files[i] = filesNotUsed;
                        }
                    }
                    else
                        is_inserted = 0;

                    CARDUnmount(i);
                    stc_memcard_work->is_done = 0;
                }
                else
                    is_inserted = 0;
            }
            else
                is_inserted = 1;
        }
        else
            is_inserted = 0;

        export_data->is_inserted[i] = is_inserted;
    }

    if ((inputs & HSD_BUTTON_LEFT) || (inputs & HSD_BUTTON_DPAD_LEFT))
    {
        if (export_data->slot > 0)
        {
            export_data->slot--;
            SFX_PlayCommon(2);
        }
    }

    if ((inputs & HSD_BUTTON_RIGHT) || (inputs & HSD_BUTTON_DPAD_RIGHT))
    {
        if (export_data->slot < 1)
        {
            export_data->slot++;
            SFX_PlayCommon(2);
        }
    }

    int cursor = export_data->slot;
    if ((inputs & HSD_BUTTON_A) || (inputs & HSD_BUTTON_START))
    {
        // ensure it can be saved
        if ((export_data->is_inserted[cursor] == 1) && (export_data->free_files[cursor] >= 1) && (export_data->free_blocks[cursor] >= req_blocks))
        {
            // can save move to next screen
            Export_SelCardExit(export_gobj);

            // init next menu
            Export_EnterNameInit(export_gobj);

            SFX_PlayCommon(1);

            return 0;
        }

        else
            SFX_PlayCommon(3);
    }
    else if (inputs & HSD_BUTTON_B)
    {
        Export_Destroy(export_gobj);

        // play sfx
        SFX_PlayCommon(0);

        return 0;
    }

    // update selection
    Text *text = export_data->text_misc;
    for (int i = 0; i < 2; i++)
    {
        static GXColor white = {255, 255, 255, 255};
        static GXColor yellow = {201, 178, 0, 255};
        GXColor *color;

        // highlight cursor only
        if (export_data->slot == i)
            color = &yellow;
        else
            color = &white;

        Text_SetColor(text, i, color);
    }

    // update description
    Text *text_desc = export_data->text_desc;
    if (export_data->is_inserted[cursor] == 0)
    {
        Text_SetText(text_desc, 0, "No device is inserted in Slot %s.", slots_names[cursor]);
    }
    else if (export_data->free_files[cursor] < 1)
    {
        Text_SetText(text_desc, 0, "The memory card in Slot %s does not \nhave enough free files. 1 free file is \nrequired to save.", slots_names[cursor]);
    }
    else if (export_data->free_blocks[cursor] < req_blocks)
    {
        Text_SetText(text_desc, 0, "The memory card in Slot %s does not \nhave enough free blocks. %d blocks is \nrequired to save.", slots_names[cursor], req_blocks);
    }
    else
    {
        Text_SetText(text_desc, 0, "Slot %s: %d free blocks. %d blocks will be used.", slots_names[cursor], export_data->free_blocks[cursor], req_blocks);
    }
    return 1;
}
void Export_SelCardExit(GOBJ *export_gobj)
{
    ExportData_v1 *export_data = export_gobj->userdata;

    // hide menu jobjs
    JOBJ_SetFlags(export_data->memcard_jobj[0], JOBJ_HIDDEN);
    JOBJ_SetFlags(export_data->memcard_jobj[1], JOBJ_HIDDEN);

    Text_Destroy(export_data->text_title);
    Text_Destroy(export_data->text_desc);
    Text_Destroy(export_data->text_misc);
}
void Export_EnterNameInit(GOBJ *export_gobj)
{
    ExportData_v1 *export_data = export_gobj->userdata;
    MenuData *menu_data = event_vars->menu_gobj->userdata;

    // show menu jobjs
    JOBJ_ClearFlags(export_data->screenshot_jobj, JOBJ_HIDDEN);
    JOBJ_ClearFlags(export_data->textbox_jobj, JOBJ_HIDDEN);

    // create keyboard text
    Text *text_keyboard = Text_CreateText(2, menu_data->canvas_menu);
    export_data->text_keyboard = text_keyboard;
    text_keyboard->align = 1;
    text_keyboard->kerning = 1;
    // scale canvas
    text_keyboard->trans.X = EXP_KEYBOARD_X;
    text_keyboard->trans.Y = EXP_KEYBOARD_Y;
    text_keyboard->viewport_scale.X = MENU_CANVASSCALE * EXP_KEYBOARD_SIZE;
    text_keyboard->viewport_scale.Y = MENU_CANVASSCALE * EXP_KEYBOARD_SIZE;
    // init keyboard
    for (int i = 0; i < 4; i++)
    {
        // iterate through columns
        for (int j = 0; j < 10; j++)
        {
            Text_AddSubtext(text_keyboard, (-(9.0 / 2.0) * 60) + (j * 60), -80 + (i * 60), "");
        }
    }
    export_data->key_cursor[0] = 0;
    export_data->key_cursor[1] = 0;
    export_data->caps_lock = 0;
    Export_EnterNameUpdateKeyboard(export_gobj);

    // create file details
    ExportHeader_v1 *header = (ExportHeader_v1 *)stc_transfer_buf;
    char *stage_name = stage_names[header->metadata.stage_internal];
    char *hmn_name = Fighter_GetName(header->metadata.hmn);
    char *cpu_name = Fighter_GetName(header->metadata.cpu);
    Text *text_filedetails = Text_CreateText(2, menu_data->canvas_menu);
    export_data->text_filedetails = text_filedetails;
    text_filedetails->kerning = 1;
    // scale canvas
    text_filedetails->trans.X = EXP_FILEDETAILS_X;
    text_filedetails->trans.Y = EXP_FILEDETAILS_Y;
    text_filedetails->viewport_scale.X = MENU_CANVASSCALE * EXP_FILEDETAILS_SIZE;
    text_filedetails->viewport_scale.Y = MENU_CANVASSCALE * EXP_FILEDETAILS_SIZE;

    Text_AddSubtext(text_filedetails, 0, 0, "Stage: %s\nHMN: %s\nCPU: %s\n\nSlot %s", stage_name, hmn_name, cpu_name, slots_names[export_data->slot]); // add title

    // create title text
    Text *text_title = Text_CreateText(2, menu_data->canvas_menu);
    export_data->text_title = text_title;
    text_title->kerning = 1;
    // scale canvas
    text_title->trans.X = -23;
    text_title->trans.Y = -18;
    text_title->viewport_scale.X = MENU_CANVASSCALE * 2;
    text_title->viewport_scale.Y = MENU_CANVASSCALE * 2;
    Text_AddSubtext(text_title, 0, 0, "Enter File Name");

    // create desc text
    Text *text_desc = Text_CreateText(2, menu_data->canvas_menu);
    export_data->text_desc = text_desc;
    text_desc->kerning = 1;
    // scale canvas
    text_desc->trans.X = -23;
    text_desc->trans.Y = 12;
    text_desc->viewport_scale.X = MENU_CANVASSCALE;
    text_desc->viewport_scale.Y = MENU_CANVASSCALE;
    Text_AddSubtext(text_desc, 0, 0, "      A: Select  B: Backspace  Y: Caps");
    Text_AddSubtext(text_desc, 0, 40, "           X: Space  Start: Confirm");

    // create filename
    Text *text_filename = Text_CreateText(2, menu_data->canvas_menu);
    export_data->text_filename = text_filename;
    text_filename->kerning = 1;
    text_filename->use_aspect = 1;
    GXColor filename_color = {225, 225, 225, 255};
    text_filename->color = filename_color;
    // scale canvas
    text_filename->trans.X = EXP_FILENAME_X;
    text_filename->trans.Y = EXP_FILENAME_Y;
    text_filename->aspect.X = EXP_FILENAME_ASPECTX;
    text_filename->aspect.Y = EXP_FILENAME_ASPECTY;
    text_filename->viewport_scale.X = MENU_CANVASSCALE * EXP_FILENAME_SIZE;
    text_filename->viewport_scale.Y = MENU_CANVASSCALE * EXP_FILENAME_SIZE;
    // init filename buffer
    export_data->filename_buffer[0] = '_';
    export_data->filename_buffer[1] = '\0';
    Text_AddSubtext(text_filename, 0, 0, export_data->filename_buffer); // add title

    // init menu variables
    export_data->menu_index = EXMENU_NAME;
    export_data->filename_cursor = 0;
}
int Export_EnterNameThink(GOBJ *export_gobj)
{

    ExportData_v1 *export_data = export_gobj->userdata;

    // get pausing players inputs
    HSD_Pad *pad = PadGetMaster(stc_hmn_controller);
    int inputs = pad->repeat;
    int input_down = pad->down;
    u8 *cursor = export_data->key_cursor;
    int update_keyboard = 0;
    int update_filename = 0;
    char *filename_buffer = export_data->filename_buffer;

    // first ensure memcard is still inserted
    s32 memSize, sectorSize;
    if (CARDProbeEx(export_data->slot, &memSize, &sectorSize) != CARD_RESULT_READY)
        goto EXIT;

    // if left
    if ((inputs & HSD_BUTTON_LEFT) || (inputs & HSD_BUTTON_DPAD_LEFT))
    {
        if (cursor[0] > 0)
        {
            cursor[0]--;
        }
        else
        {
            cursor[0] = (10 - 1);
        }
        update_keyboard = 1;
    }
    // if right
    else if ((inputs & HSD_BUTTON_RIGHT) || (inputs & HSD_BUTTON_DPAD_RIGHT))
    {
        if (cursor[0] < (10 - 1))
        {
            cursor[0]++;
        }
        else
        {
            cursor[0] = 0;
        }
        update_keyboard = 1;
    }
    // if up
    else if ((inputs & HSD_BUTTON_UP) || (inputs & HSD_BUTTON_DPAD_UP))
    {
        if (cursor[1] > 0)
        {
            cursor[1]--;
        }
        else
        {
            cursor[1] = (4 - 1);
        }
        update_keyboard = 1;
    }
    // if down
    else if ((inputs & HSD_BUTTON_DOWN) || (inputs & HSD_BUTTON_DPAD_DOWN))
    {
        if (cursor[1] < 4 - 1)
        {
            cursor[1]++;
        }
        else
        {
            cursor[1] = 0;
        }
        update_keyboard = 1;
    }
    // if A
    else if ((inputs & HSD_BUTTON_A))
    {

        // check if any remaining characters
        if (export_data->filename_cursor < 32)
        {

            // get correct set of letters
            char **keyboard_letters = keyboard_rows[export_data->caps_lock];

            // add character to buffer
            filename_buffer[export_data->filename_cursor] = keyboard_letters[cursor[1]][cursor[0]];

            // add cursor and terminator
            filename_buffer[export_data->filename_cursor + 1] = '_';
            filename_buffer[export_data->filename_cursor + 2] = '\0';

            // inc cursor
            export_data->filename_cursor++;

            // update filename
            update_filename = 1;

            // remove caps lock
            export_data->caps_lock = 0;
            update_keyboard = 1;

            SFX_PlayCommon(1);
        }
        else
        {
            SFX_PlayCommon(3);
        }
    }
    else if (inputs & HSD_BUTTON_B)
    {

        // check if can delete
        if (export_data->filename_cursor > 0)
        {
            // dec cursor
            export_data->filename_cursor--;

            // add cursor and terminator
            filename_buffer[export_data->filename_cursor] = '_';
            filename_buffer[export_data->filename_cursor + 1] = '\0';

            // update filename
            update_filename = 1;

            SFX_PlayCommon(0);
        }

        // exit here
        else if (input_down & HSD_BUTTON_B)
        {
        EXIT:
            Export_EnterNameExit(export_gobj);
            Export_SelCardInit(export_gobj);
            SFX_PlayCommon(0);
            return 0;
        }
    }
    if (inputs & HSD_BUTTON_Y)
    {
        export_data->caps_lock ^= 1;
        update_keyboard = 1;

        SFX_PlayCommon(1);
    }
    if (inputs & HSD_BUTTON_X)
    {

        // check if any remaining characters
        if (export_data->filename_cursor < 32)
        {
            // add character to buffer
            filename_buffer[export_data->filename_cursor] = ' ';

            // add cursor and terminator
            filename_buffer[export_data->filename_cursor + 1] = '_';
            filename_buffer[export_data->filename_cursor + 2] = '\0';

            // inc cursor
            export_data->filename_cursor++;

            // update filename
            update_filename = 1;

            SFX_PlayCommon(1);
        }
        else
        {
            TMLOG("max characters!\n");
        }
    }
    if (inputs & HSD_BUTTON_START)
    {
        // at least 1 character
        if (export_data->filename_cursor > 0)
        {
            Export_ConfirmInit(export_gobj);

            // play sfx
            SFX_PlayCommon(1);
        }
        else
        {
            SFX_PlayCommon(3);
        }

        return 0;
    }

    // update keyboard
    if (update_keyboard == 1)
    {
        Export_EnterNameUpdateKeyboard(export_gobj);
        SFX_PlayCommon(2);
    }

    // update filename if changed
    if (update_filename == 1)
    {
        Text_SetText(export_data->text_filename, 0, filename_buffer);
    }

    return 0;
}
void Export_EnterNameExit(GOBJ *export_gobj)
{
    ExportData_v1 *export_data = export_gobj->userdata;

    // hide menu jobjs
    JOBJ_SetFlags(export_data->screenshot_jobj, JOBJ_HIDDEN);
    JOBJ_SetFlags(export_data->textbox_jobj, JOBJ_HIDDEN);

    Text_Destroy(export_data->text_title);
    Text_Destroy(export_data->text_desc);
    Text_Destroy(export_data->text_keyboard);
    Text_Destroy(export_data->text_filename);
    Text_Destroy(export_data->text_filedetails);
}
void Export_ConfirmInit(GOBJ *export_gobj)
{
    ExportData_v1 *export_data = export_gobj->userdata;
    MenuData *menu_data = event_vars->menu_gobj->userdata;

    // create gobj
    GOBJ *confirm_gobj = GObj_Create(0, 0, 0);
    export_data->confirm_gobj = confirm_gobj;

    // load menu joint
    JOBJ *confirm_jobj = JOBJ_LoadJoint(stc_lab_data->export_popup);
    GObj_AddObject(confirm_gobj, 3, confirm_jobj);                                   // add to gobj
    GObj_AddGXLink(confirm_gobj, GXLink_Common, GXLINK_MENUMODEL, GXPRI_POPUPMODEL); // add gx link

    // create text
    Text *confirm_text = Text_CreateText(2, menu_data->canvas_popup);
    export_data->confirm_text = confirm_text;
    confirm_text->align = 1;
    confirm_text->kerning = 1;
    // scale canvas
    confirm_text->viewport_scale.X = MENU_CANVASSCALE;
    confirm_text->viewport_scale.Y = MENU_CANVASSCALE;
    Text_AddSubtext(confirm_text, 0, -40, "Save File to Slot %s?", slots_names[export_data->slot]);
    int yes_subtext = Text_AddSubtext(confirm_text, -60, 20, "Yes");
    GXColor yellow = {201, 178, 0, 255};
    Text_SetColor(confirm_text, yes_subtext, &yellow);
    Text_AddSubtext(confirm_text, 60, 20, "No");

    export_data->menu_index = EXMENU_CONFIRM;
    export_data->confirm_state = EXPOP_CONFIRM;
    export_data->confirm_cursor = 0;
}
int Export_ConfirmThink(GOBJ *export_gobj)
{
    ExportData_v1 *export_data = export_gobj->userdata;

    // get pausing players inputs
    HSD_Pad *pad = PadGetMaster(stc_hmn_controller);
    int inputs = pad->down;

    // if unplugged exit
    s32 memSize, sectorSize;
    if (CARDProbeEx(export_data->slot, &memSize, &sectorSize) != CARD_RESULT_READY)
    {
        Export_ConfirmExit(export_gobj);
        Export_EnterNameExit(export_gobj);

        // play sfx
        SFX_PlayCommon(0);
    }

    switch (export_data->confirm_state)
    {
    case (EXPOP_CONFIRM):
    {

        int update_cursor = 0;

        if ((inputs & HSD_BUTTON_LEFT) || (inputs & HSD_BUTTON_DPAD_LEFT))
        {
            if (export_data->confirm_cursor > 0)
            {
                export_data->confirm_cursor--;
                update_cursor = 1;
            }
        }
        else if ((inputs & HSD_BUTTON_RIGHT) || (inputs & HSD_BUTTON_DPAD_RIGHT))
        {
            if (export_data->confirm_cursor < 1)
            {
                export_data->confirm_cursor++;
                update_cursor = 1;
            }
        }
        else if (inputs & HSD_BUTTON_B)
        {
            Export_ConfirmExit(export_gobj);

            // play sfx
            SFX_PlayCommon(0);

            return 0;
        }
        else if ((inputs & HSD_BUTTON_A) || (inputs & HSD_BUTTON_START))
        {

            // begin save
            if (export_data->confirm_cursor == 0)
            {

                MenuData *menu_data = event_vars->menu_gobj->userdata;

                // free current text
                Text_Destroy(export_data->confirm_text);

                // create text
                Text *confirm_text = Text_CreateText(2, menu_data->canvas_popup);
                export_data->confirm_text = confirm_text;
                confirm_text->align = 1;
                confirm_text->kerning = 1;
                // scale canvas
                confirm_text->viewport_scale.X = MENU_CANVASSCALE;
                confirm_text->viewport_scale.Y = MENU_CANVASSCALE;
                Text_AddSubtext(confirm_text, 0, -20, "");

                export_data->confirm_state = EXPOP_SAVE;

                export_status = EXSTAT_REQSAVE;

                // play sfx
                SFX_PlayCommon(1);

                return 0;
            }
            // go back to keyboard menu
            else
            {
                Export_ConfirmExit(export_gobj);

                // play sfx
                SFX_PlayCommon(0);

                return 0;
            }
        }

        if (update_cursor == 1)
        {
            for (int i = 0; i < 2; i++)
            {
                static GXColor white = {255, 255, 255, 255};
                static GXColor yellow = {201, 178, 0, 255};
                GXColor *color;

                // highlight cursor only
                if (export_data->confirm_cursor == i)
                    color = &yellow;
                else
                    color = &white;

                Text_SetColor(export_data->confirm_text, i + 1, color);
            }

            SFX_PlayCommon(2);
        }
        break;
    }
    case (EXPOP_SAVE):
    {
        // wait for save to finish
        if (Export_Process(export_gobj) == 1)
        {
            Export_ConfirmExit(export_gobj);
            Export_Destroy(export_gobj);

            // play sfx
            SFX_PlayCommon(1);

            return 0;
        }
        break;
    }
    }
    return 0;
}
void Export_ConfirmExit(GOBJ *export_gobj)
{
    ExportData_v1 *export_data = export_gobj->userdata;

    GObj_Destroy(export_data->confirm_gobj);
    Text_Destroy(export_data->confirm_text);

    export_data->menu_index = EXMENU_NAME;
}
void Export_EnterNameUpdateKeyboard(GOBJ *export_gobj)
{
    ExportData_v1 *export_data = export_gobj->userdata;
    Text *text_keyboard = export_data->text_keyboard;
    u8 *cursor = export_data->key_cursor;

    // get correct set of letters
    char **keyboard_letters = keyboard_rows[export_data->caps_lock];

    // iterate through rows
    for (int i = 0; i < 4; i++)
    {
        // iterate through columns
        for (int j = 0; j < 10; j++)
        {

            int this_subtext = (i * 10) + j;

            // update letter text
            char letter[2];
            letter[0] = keyboard_letters[i][j];
            letter[1] = '\0';
            Text_SetText(text_keyboard, this_subtext, letter);

            // update letter color
            static GXColor white = {255, 255, 255, 255};
            static GXColor yellow = {201, 178, 0, 255};
            GXColor *color;
            // check for cursor
            if ((cursor[0] == j) && (cursor[1] == i))
                color = &yellow;
            else
                color = &white;
            Text_SetColor(text_keyboard, this_subtext, color);
        }
    }
}
int Export_Process(GOBJ *export_gobj)
{

    ExportData_v1 *export_data = export_gobj->userdata;
    Text *text = export_data->confirm_text;

    int finished = 0;

    switch (export_status)
    {
    case (EXSTAT_REQSAVE):
    {
        int slot = export_data->slot;

        save_pre_tick = OSGetTick();

        // create filename string
        ExportHeader_v1 *header = (ExportHeader_v1 *)stc_transfer_buf;
        char filename[32];
        sprintf(filename, tm_filename, header->metadata.month, header->metadata.day, header->metadata.year, header->metadata.hour, header->metadata.minute, header->metadata.second); // generate filename based on date, time, fighters, and stage

        // save file name to metadata
        memcpy(&header->metadata.filename, export_data->filename_buffer, export_data->filename_cursor);

        // check if file exists and delete it
        s32 memSize, sectorSize;
        if (CARDProbeEx(slot, &memSize, &sectorSize) == CARD_RESULT_READY)
        {
            // mount card
            stc_memcard_work->is_done = 0;
            if (CARDMountAsync(slot, stc_memcard_work->work_area, 0, Memcard_RemovedCallback) == CARD_RESULT_READY)
            {
                // check card
                Memcard_Wait();
                stc_memcard_work->is_done = 0;
                if (CARDCheckAsync(slot, Memcard_RemovedCallback) == CARD_RESULT_READY)
                {
                    Memcard_Wait();
                    // get free blocks
                    s32 byteNotUsed, filesNotUsed;
                    if (CARDFreeBlocks(slot, &byteNotUsed, &filesNotUsed) == CARD_RESULT_READY)
                    {
                        // search for file with this name
                        for (int i = 0; i < CARD_MAX_FILE; i++)
                        {
                            CARDStat card_stat;

                            if (CARDGetStatus(slot, i, &card_stat) == CARD_RESULT_READY)
                            {
                                // check company code
                                if (strncmp(os_info->company, card_stat.company, sizeof(os_info->company)) == 0)
                                {
                                    // check game name
                                    if (strncmp(os_info->gameName, card_stat.gameName, sizeof(os_info->gameName)) == 0)
                                    {
                                        // check file name
                                        if (strncmp(filename, card_stat.fileName, sizeof(filename)) == 0)
                                        {
                                            // delete
                                            CARDDeleteAsync(slot, filename, Memcard_RemovedCallback);
                                            stc_memcard_work->is_done = 0;
                                            Memcard_Wait();
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                CARDUnmount(slot);
                stc_memcard_work->is_done = 0;
            }
        }
        
        // setup save
        memcpy(stc_memcard_info->file_name, &stc_save_name, sizeof(stc_save_name));
        memset(stc_memcard_info->file_desc, '\0', 32);                                                   // fill with spaces
        memcpy(stc_memcard_info->file_desc, export_data->filename_buffer, export_data->filename_cursor); // copy inputted name
        memcard_save.data = stc_transfer_buf;
        memcard_save.x4 = 3;
        memcard_save.size = stc_transfer_buf_size;
        memcard_save.xc = -1;
        Memcard_ReqSaveCreate(slot, filename, &memcard_save, stc_memcard_unk, stc_memcard_info->file_name, stc_lab_data->save_banner, stc_lab_data->save_icon, 0);

        // change status
        export_status = EXSTAT_SAVEWAIT;

        break;
    }
    case (EXSTAT_SAVEWAIT):
    {
        // wait to finish writing
        if (Memcard_CheckStatus() != 11)
        {
            // change state
            export_status = EXSTAT_DONE;
        }
        else
        {
            if (*stc_memcard_write_status == 6)
            {
                Text_SetText(text, 0, "Writing Data...");
            }
            else
            {
                Text_SetText(text, 0, "Creating File");
            }
        }

        break;
    }
    case (EXSTAT_DONE):
    {
        export_status = EXSTAT_NONE;
        finished = 1;

        Text_Destroy(text);
        break;
    }
    }

    return finished;
}

static void UpdateOverlays(GOBJ *character, EventOption *overlays) {
    FighterData *data = character->userdata;

    int *overlay_running = &stc_overlays_running[data->ply];

    for (OverlayGroup i = 0; i < OVERLAY_COUNT; i++)
    {
        // overlays go from general to specific, so we iterate in reverse
        // to use the most specific overlay possibe.
        int j = OVERLAY_COUNT - i - 1;

        int color_idx = overlays[j].val;
        if (color_idx == 0) continue;

        if (CheckOverlay(character, j))
        {
            Overlay ov = LabValues_OverlayColours[color_idx];

            if (ov.occur_once && *overlay_running == j)
                return;

            memset(&data->color[1], 0, sizeof(ColorOverlay));
            memset(&data->color[0], 0, sizeof(ColorOverlay));

            // Changes the alpha of the double jump overlay based on the number of jump used
            if (j == OVERLAY_JUMPS_USED){
                float max_jumps = (float)data->attr.max_jumps;
                float jumps_used = (float)data->jump.jumps_used;
                float alpha_factor = 1.0 - (max_jumps - jumps_used) / max_jumps;
                ov.color.a *= alpha_factor;
            }

            *overlay_running = j;
            data->color[1].hex = ov.color;
            data->color[1].color_enable = 1;
            data->flags.invisible = ov.invisible;

            if (ov.show_collision)
                data->show_hit = 1;

            if (ov.play_sound)
                SFX_PlayCommon(2);

            return;
        }
    }

    if (*overlay_running != -1) {
        memset(&data->color[1], 0, sizeof(ColorOverlay));
        memset(&data->color[0], 0, sizeof(ColorOverlay));
        data->flags.invisible = 0;
        data->show_hit = LabOptions_Display[OPTDISP_HITBOXES].val;
        *overlay_running = -1;
    }
}

static void Stage_SetFODPlatformHeight(int side) {
    int option_idx = side == 0 ? OPTSTAGE_FOD_PLAT_HEIGHT_LEFT : OPTSTAGE_FOD_PLAT_HEIGHT_RIGHT;
    int idx = LabOptions_Stage_FOD[option_idx].val;
    if (idx == 0) return; // random default
    float height = LabValues_FODPlatformHeights[idx];

    GOBJ *platform_gobj = Stage_GetMapGObj(4);
    if (side == 0)
        platform_gobj = platform_gobj->previous;

    GOBJ *stage_gobj = Stage_GetMapGObj(3);
    JOBJ *stage_jobj = stage_gobj->hsd_object;
    JOBJ *plat_jobj = stage_jobj->child->child;
    if (side != 0)
        plat_jobj = plat_jobj->sibling;

    struct FODData { u16 mode, timer; } *data = (void*)((u8*)platform_gobj->userdata + 0xC4);

    data->mode = 1;
    data->timer = 0xFF;

    plat_jobj->trans.Y = height;
    JOBJ_SetMtxDirtySub(plat_jobj);
}

static void Stage_Think(void) {
    GrExternal stage_kind = Stage_GetExternalID();
    if (stage_kind == GRKINDEXT_IZUMI) {
        Stage_SetFODPlatformHeight(0);
        Stage_SetFODPlatformHeight(1);
    }
}

// Think Function that runs after the stage and character's think functions.
// Needed to prevent data from overwritten by the native think functions.
void Event_PostThink(GOBJ *gobj)
{
    GOBJ *hmn = Fighter_GetGObj(0);
    GOBJ *cpu = Fighter_GetGObj(1);

    UpdateOverlays(hmn, LabOptions_OverlaysHMN);
    UpdateOverlays(cpu, LabOptions_OverlaysCPU);

    ActionLog_Think();
    HitboxTrails_Think();
    Stage_Think();
}

// Init Function
void Event_Init(GOBJ *gobj)
{
    GOBJ *hmn = Fighter_GetGObj(0);
    FighterData *hmn_data = hmn->userdata;
    GOBJ *cpu = Fighter_GetGObj(1);
    FighterData *cpu_data = cpu->userdata;
    GObj_AddProc(gobj, Event_PostThink, 20);
    GObj_AddGXLink(gobj, HitboxTrails_GX, 5, 0);

    // init savestate struct
    event_vars->savestate = calloc(sizeof(Savestate_v2));

    // Init runtime options...
    
    // recovery options
    EventMenu *recovery_menu = RecoveryMenus[cpu_data->kind];
    LabOptions_CPU[OPTCPU_RECOVERY].menu = recovery_menu;
    LabOptions_CPU[OPTCPU_RECOVERY].disable = recovery_menu == 0;
    
    // enable all recovery options
    if (recovery_menu) {
        for (int i = 0; i < recovery_menu->option_num; ++i)
            recovery_menu->options[i].val = 1;
    }
    
    // advanced counter options
    for (int i = 0; i < ADV_COUNTER_COUNT; ++i) {
        memcpy(
            LabOptions_AdvCounter[i],
            LabOptions_AdvCounter_Default,
            sizeof(LabOptions_AdvCounter_Default)
        );
    }
    
    // action log
    for (int i = 0; i < ACTION_LOG_MAX; ++i) {
        memcpy(
            LabOptions_ActionLog[i],
            LabOptions_ActionLog_Default,
            sizeof(LabOptions_ActionLog_Default)
        );
        LabOptions_ActionLog[i][OPTACTIONLOG_NUMBER].val = i + 1;
        LabOptions_ActionLog[i][OPTACTIONLOG_NUMBER].val_prev = i + 1;
        LabOptions_ActionLog[i][OPTACTIONLOG_ACTION].val = i;
        LabOptions_ActionLog[i][OPTACTIONLOG_ACTION].val_prev = i;
    }
    // init action log display gobj
    GOBJ *action_log_gobj = GObj_Create(0, 0, 0);
    GObj_AddGXLink(action_log_gobj, ActionLog_GX, 5, 0);
    
    // overlays
    memcpy(LabOptions_OverlaysHMN, LabOptions_OverlaysDefault, sizeof(LabOptions_OverlaysDefault));
    memcpy(LabOptions_OverlaysCPU, LabOptions_OverlaysDefault, sizeof(LabOptions_OverlaysDefault));

    // info display
    memcpy(LabOptions_InfoDisplayHMN, LabOptions_InfoDisplayDefault, sizeof(LabOptions_InfoDisplayDefault));
    memcpy(LabOptions_InfoDisplayCPU, LabOptions_InfoDisplayDefault, sizeof(LabOptions_InfoDisplayDefault));
    LabOptions_InfoDisplayHMN[OPTINF_PRESET].OnChange = Lab_ChangeInfoPresetHMN;
    LabOptions_InfoDisplayCPU[OPTINF_PRESET].OnChange = Lab_ChangeInfoPresetCPU;

    // saved options
    Memcard *memcard = stc_memcard;

    // load input display option, resetting if invalid
    if (memcard->TM_LabCPUInputDisplay < LabOptions_General[OPTGEN_INPUT].value_num)
        LabOptions_General[OPTGEN_INPUT].val = memcard->TM_LabCPUInputDisplay;
    else
        memcard->TM_LabCPUInputDisplay = LabOptions_General[OPTGEN_INPUT].val;

    // load frame advance option, resetting if invalid
    u8 advance_btn = memcard->TM_LabFrameAdvanceButton & 0xF;
    u8 decrement_btn = memcard->TM_LabFrameAdvanceButton >> 4;
    
    if (advance_btn < LabOptions_Controls[OPTCTRL_FRAME_ADVANCE].value_num) {
        LabOptions_Controls[OPTCTRL_FRAME_ADVANCE].val = advance_btn;
    } else {
        memcard->TM_LabFrameAdvanceButton &= 0xF0;
        memcard->TM_LabFrameAdvanceButton |= LabOptions_Controls[OPTCTRL_FRAME_ADVANCE].val;
    }

    // load frame decrement option, resetting if invalid
    if (decrement_btn < LabOptions_Controls[OPTCTRL_FRAME_DECREMENT].value_num) {
        LabOptions_Controls[OPTCTRL_FRAME_DECREMENT].val = decrement_btn;
    } else {
        memcard->TM_LabFrameAdvanceButton &= 0x0F;
        memcard->TM_LabFrameAdvanceButton |= LabOptions_Controls[OPTCTRL_FRAME_DECREMENT].val << 4;
    }

    u8 dpad_u = memcard->TM_LabDPadUD & 0xF;
    u8 dpad_d = memcard->TM_LabDPadUD >> 4;

    // load dpad up option, resetting if invalid
    if (dpad_u < LabOptions_Controls[OPTCTRL_DPAD_UP].value_num) {
        LabOptions_Controls[OPTCTRL_DPAD_UP].val = dpad_u;
    } else {
        memcard->TM_LabDPadUD &= 0xF0;
        memcard->TM_LabDPadUD |= LabOptions_Controls[OPTCTRL_DPAD_UP].val;
    }

    // load dpad down option, resetting if invalid
    if (dpad_d < LabOptions_Controls[OPTCTRL_DPAD_DOWN].value_num) {
        LabOptions_Controls[OPTCTRL_DPAD_DOWN].val = dpad_d;
    } else {
        memcard->TM_LabDPadUD &= 0x0F;
        memcard->TM_LabDPadUD |= LabOptions_Controls[OPTCTRL_DPAD_DOWN].val << 4;
    }

    u8 dpad_l = memcard->TM_LabDPadLR & 0xF;
    u8 dpad_r = memcard->TM_LabDPadLR >> 4;

    // load dpad left option, resetting if invalid
    if (dpad_l < LabOptions_Controls[OPTCTRL_DPAD_LEFT].value_num) {
        LabOptions_Controls[OPTCTRL_DPAD_LEFT].val = dpad_l;
    } else {
        memcard->TM_LabDPadLR &= 0xF0;
        memcard->TM_LabDPadLR |= LabOptions_Controls[OPTCTRL_DPAD_LEFT].val;
    }

    // load dpad right option, resetting if invalid
    if (dpad_r < LabOptions_Controls[OPTCTRL_DPAD_RIGHT].value_num) {
        LabOptions_Controls[OPTCTRL_DPAD_RIGHT].val = dpad_r;
    } else {
        memcard->TM_LabDPadLR &= 0x0F;
        memcard->TM_LabDPadLR |= LabOptions_Controls[OPTCTRL_DPAD_RIGHT].val << 4;
    }

    // load overlays, resetting if invalid
    int overlay_save_count = sizeof(memcard->TM_LabSavedOverlays_HMN) / sizeof(OverlaySave);
    for (int i = 0; i < overlay_save_count; ++i) {
        OverlaySave save_hmn = memcard->TM_LabSavedOverlays_HMN[i];
        if (save_hmn.overlay != 0) {
            // ensure valid
            if (
                save_hmn.group < countof(LabOptions_OverlaysHMN)
                && save_hmn.overlay < countof(LabValues_OverlayColours)
            ) {
                LabOptions_OverlaysHMN[save_hmn.group].val = save_hmn.overlay;
            } else {
                memcard->TM_LabSavedOverlays_HMN[i] = (OverlaySave){0};
            }
        }

        OverlaySave save_cpu = memcard->TM_LabSavedOverlays_CPU[i];
        if (save_cpu.overlay != 0) {
            // ensure valid
            if (
                save_cpu.group < countof(LabOptions_OverlaysCPU)
                && save_cpu.overlay < countof(LabValues_OverlayColours)
            ) {
                LabOptions_OverlaysCPU[save_cpu.group].val = save_cpu.overlay;
            } else {
                memcard->TM_LabSavedOverlays_CPU[i] = (OverlaySave){0};
            }
        }
    }

    u32 enabled_osds = memcard->TM_OSDEnabled;
    for (int i = 0; i < LabMenu_OSDs.option_num; i++)
        LabOptions_OSDs[i].val = (enabled_osds >> LabOSD_ID[i]) & 1;

    // character rng options
    {
        CharacterRngOptions hmn_rng_data = character_rng_options[hmn_data->kind];
        CharacterRngOptions cpu_rng_data = character_rng_options[cpu_data->kind];
        if (hmn_rng_data.len != 0 || cpu_rng_data.len != 0) {
            LabOptions_Main[OPTLAB_CHAR_RNG].disable = 0;
            u8 current_option = 0;
            for (int i = 0; i < hmn_rng_data.len; ++i) {
                if (current_option == OPTCHARRNG_MAXCOUNT)
                    assert("too many character rng options");
                LabMenu_CharacterRng.options[current_option++] = hmn_rng_data.options[i];
            }
            // only if cpu is different from hmn
            if (hmn_rng_data.options != cpu_rng_data.options) {
                for (int i = 0; i < cpu_rng_data.len; ++i) {
                    if (current_option == OPTCHARRNG_MAXCOUNT)
                        assert("too many character rng options");
                    LabMenu_CharacterRng.options[current_option++] = cpu_rng_data.options[i];
                }
            }
            LabMenu_CharacterRng.option_num = current_option;
        }
    }

    // stage options
    EventMenu *stage_menu = stage_menus[Stage_GetExternalID()];
    if (stage_menu != NULL) {
        LabOptions_Main[OPTLAB_STAGE].disable = 0;
        LabOptions_Main[OPTLAB_STAGE].menu = stage_menu;
    }

    // Aitch: replace HSD_Randi call in stadium transformation code with lwz r3, TRANSFORMATION_ID_PTR
    // No way around this hack really, we can't fake the transformation well because loading is done immediately after
    // the randi call, so we would have to decompile the entire 50k asm line function and reverse engineer the state machine.
    // Directly overwriting the asm is the best call for now imo.
    // This needs to be done here in init, as dolphin will jit the function when it runs and overwriting won't do anything.
    *(u32*)(0x801d463c) = 0x806d3778;

    event_vars->savestate_saved_while_mirrored = false;
    event_vars->loaded_mirrored = false;

    // get this events assets
    stc_lab_data = Archive_GetPublicAddress(event_vars->event_archive, "lab");

    // Init Info Display
    infodisp_gobj_hmn = InfoDisplay_Init(0);
    infodisp_gobj_cpu = InfoDisplay_Init(1);

    // update to show/hide
    InfoDisplay_Update(infodisp_gobj_hmn, LabOptions_InfoDisplayHMN, Fighter_GetGObj(0), NULL);
    InfoDisplay_Update(infodisp_gobj_cpu, LabOptions_InfoDisplayCPU, Fighter_GetGObj(1), infodisp_gobj_hmn);

    // Init DIDraw
    DIDraw_Init();

    // Init Recording
    Record_Init();

    // Init Input Display
    Inputs_Init();

    // store hsd_update functions
    HSD_Update *hsd_update = stc_hsd_update;
    hsd_update->checkPause = Update_CheckPause;
    hsd_update->checkAdvance = Update_CheckAdvance;

    // determine controllers
    stc_hmn_controller = Fighter_GetControllerPort(hmn_data->ply);
    stc_cpu_controller = (stc_hmn_controller+1) % 4;
    stc_null_controller = (stc_cpu_controller+1) % 4;

    // set CPU AI to no_act 15
    cpu_data->cpu.ai = 15;

    // change team - homing missiles don't move towards characters on same team
    hmn_data->team = 0;
    cpu_data->team = 1;

    // check to immediately load recording
    if (*onload_fileno != -1) {
        if (*onload_slot == -1) {
            Record_FileLoad(*onload_fileno);
        } else {
            Record_MemcardLoad(*onload_slot, *onload_fileno);
        }

        LabOptions_Record[OPTREC_SAVE_LOAD] = Record_Load;

        // When we load rwing savestates, we don't want infinite shields by default. This would cause desyncs galore.
        LabOptions_CPU[OPTCPU_SHIELD].val = CPUINFSHIELD_OFF;
    }

    // Aitch: VERY nice for debugging. Please don't remove.
    TMLOG("HMN: %x\tCPU: %x\n", (u32)hmn_data, (u32)cpu_data);
}

// Update Function
void Event_Update(void)
{
    if (Pause_CheckStatus(1) != 2) {
        float speed = LabOptions_GameSpeeds[LabOptions_General[OPTGEN_SPEED].val];
        HSD_SetSpeedEasy(speed);
    } else {
        HSD_SetSpeedEasy(1.0);
    }

    // Toggle frame advance
    HSD_Pad *pad = PadGetMaster(stc_hmn_controller);
    int frame_advance_mask = 0;
    if (LabOptions_Controls[OPTCTRL_DPAD_DOWN].val == DPAD_D_FRAME_ADVANCE)
        frame_advance_mask = HSD_BUTTON_DPAD_DOWN;
    if (pad->down & frame_advance_mask)
        LabOptions_General[OPTGEN_FRAME].val ^= 1;

    // update DI draw
    DIDraw_Update();

    // update info display
    InfoDisplay_Update(infodisp_gobj_hmn, LabOptions_InfoDisplayHMN, Fighter_GetGObj(0), NULL);
    InfoDisplay_Update(infodisp_gobj_cpu, LabOptions_InfoDisplayCPU, Fighter_GetGObj(1), infodisp_gobj_hmn);

    // Check for savestates
    Savestates_Update();
}

void Event_Think_LabState_Normal(GOBJ *event) {
    // Aitch: TODO - is there a good reason why we need both Record_Think and this function?
    // There could be a priority issue, where we need to call Record_Think after the cpu inputs are decided for whatever reason.
    // I think it makes sense to fold the two into a single function, if possible.
    // Or, call Record_Think from this function rather than it being a callback.

    LabData *eventData = event->userdata;
    GOBJ *hmn = Fighter_GetGObj(0);
    FighterData *hmn_data = hmn->userdata;
    GOBJ *cpu = Fighter_GetGObj(1);
    FighterData *cpu_data = cpu->userdata;
    HSD_Pad *pad = PadGetEngine(hmn_data->pad_index);

    static int move_timer = 0;
    const int MOVE_THRESHOLD = 10;
    // Move CPU
    if (lockout_timer > 0)
    {
        lockout_timer--;
    }
    else
    {
        int place_cpu_mask = 0;
        if (LabOptions_Controls[OPTCTRL_DPAD_DOWN].val == DPAD_D_PLACE_CPU)
            place_cpu_mask = HSD_BUTTON_DPAD_DOWN;
    
        if (pad->held & place_cpu_mask)
        {
            move_timer++;
            if (move_timer == MOVE_THRESHOLD)
            {
                // handle timer logic
                move_timer = 0;
                lockout_timer = LOCKOUT_DURATION;

                // ensure CPU is not dead
                if (cpu_data->flags.dead == 0)
                {
                    // ensure player is grounded
                    int isGround = 0;
                    if (hmn_data->phys.air_state == 0)
                    {

                        // check for ground in front of player
                        Vec3 coll_pos;
                        int line_index;
                        int line_kind;
                        Vec3 line_unk;
                        float fromX = (hmn_data->phys.pos.X) + (hmn_data->facing_direction * 16);
                        float toX = fromX;
                        float fromY = (hmn_data->phys.pos.Y + 5);
                        float toY = fromY - 10;
                        isGround = GrColl_RaycastGround(&coll_pos, &line_index, &line_kind, &line_unk, -1, -1, -1, 0, fromX, fromY, toX, toY, 0);
                        if (isGround == 1)
                        {

                            // do this for every subfighter (thanks for complicated code ice climbers)
                            int is_moved = 0;
                            for (int i = 0; i < 2; i++)
                            {
                                GOBJ *this_fighter = Fighter_GetSubcharGObj(cpu_data->ply, i);

                                if (this_fighter != 0)
                                {

                                    FighterData *this_fighter_data = this_fighter->userdata;

                                    if ((this_fighter_data->flags.sleep == 0) && (this_fighter_data->flags.dead == 0))
                                    {

                                        is_moved = 1;

                                        // place CPU here
                                        this_fighter_data->phys.pos = coll_pos;
                                        this_fighter_data->coll_data.ground_index = line_index;

                                        // facing player
                                        this_fighter_data->facing_direction = hmn_data->facing_direction * -1;

                                        // set grounded
                                        this_fighter_data->phys.air_state = 0;
                                        //Fighter_SetGrounded(this_fighter);

                                        // kill velocity
                                        Fighter_KillAllVelocity(this_fighter);

                                        // enter wait
                                        Fighter_EnterWait(this_fighter);

                                        // update ECB
                                        this_fighter_data->coll_data.topN_Curr = this_fighter_data->phys.pos; // move current ECB location to new position
                                        Coll_ECBCurrToPrev(&this_fighter_data->coll_data);
                                        this_fighter_data->cb.Coll(this_fighter);

                                        // update camera box
                                        Fighter_UpdateCameraBox(this_fighter);
                                        this_fighter_data->camera_subject->boundleft_curr = this_fighter_data->camera_subject->boundleft_proj;
                                        this_fighter_data->camera_subject->boundright_curr = this_fighter_data->camera_subject->boundright_proj;

                                        // init CPU logic (for nana's popo position history...)
                                        int cpu_kind = Fighter_GetCPUKind(this_fighter_data->ply);
                                        int cpu_level = Fighter_GetCPULevel(this_fighter_data->ply);
                                        Fighter_CPUInitialize(this_fighter_data, cpu_kind, cpu_level, 0);

                                        // place subfighter in the Z axis
                                        if (this_fighter_data->flags.ms == 1)
                                        {
                                            ftCommonData *ft_common = *stc_ftcommon;
                                            this_fighter_data->phys.pos.Z = ft_common->ms_zjostle_max * -1;
                                        }
                                    }
                                }
                            }

                            if (is_moved == 1)
                            {
                                CPUResetVars();
                            }
                        }
                    }

                    // play SFX
                    if (isGround == 0)
                    {
                        SFX_PlayCommon(3);
                    }
                    else
                    {
                        SFX_Play(221);
                    }
                }
            }
        }
        else
        {
            move_timer = 0;
        }
    }

    int hmn_mode = LabOptions_Record[OPTREC_HMNMODE].val;
    int cpu_mode = LabOptions_Record[OPTREC_CPUMODE].val;

    int cpu_control = false;
    
    HSD_Pad *hmn_pad = PadGetMaster(stc_hmn_controller);
    int sticks = fabs(hmn_pad->fstickX) >= STICK_DEADZONE
        || fabs(hmn_pad->fstickY) >= STICK_DEADZONE
        || fabs(hmn_pad->fsubstickX) >= STICK_DEADZONE
        || fabs(hmn_pad->fsubstickY) >= STICK_DEADZONE;
    int triggers = hmn_pad->ftriggerLeft >= TRIGGER_DEADZONE
        || hmn_pad->ftriggerRight >= TRIGGER_DEADZONE;
    int buttons = hmn_pad->held & (HSD_BUTTON_A | HSD_BUTTON_B | HSD_BUTTON_X | HSD_BUTTON_Y | 
            HSD_BUTTON_DPAD_UP | HSD_TRIGGER_L | HSD_TRIGGER_R | HSD_TRIGGER_Z);
    bool takeover_input = (buttons | triggers | sticks) != 0;
    
    bool fastforwarding = stc_recording_target_frame >= 0;

    int takeover_target;
    if (hmn_mode == RECMODE_HMN_RERECORD)
        takeover_target = TAKEOVER_HMN;
    else if (cpu_mode == RECMODE_CPU_RERECORD)
        takeover_target = TAKEOVER_CPU;
    else
        takeover_target = LabOptions_Record[OPTREC_TAKEOVER].val;

    switch (cpu_mode)
    {
    case (RECMODE_CPU_OFF):
    {
        Fighter_SetSlotType(cpu_data->ply, 1);
        cpu_data->pad_index = stc_cpu_controller;
        CPUThink(event, hmn, cpu);

        break;
    }
    case (RECMODE_CPU_PLAYBACK):
    {
        if (takeover_input && !fastforwarding && takeover_target == TAKEOVER_CPU)
            stc_playback_cancelled_cpu = true;
        
        if (takeover_target != TAKEOVER_CPU && !stc_playback_cancelled_cpu) {
            switch (LabOptions_Record[OPTREC_PLAYBACK_COUNTER].val) {
            case PLAYBACKCOUNTER_OFF:
                break;
            case PLAYBACKCOUNTER_ENDS:
                stc_playback_cancelled_cpu |= Record_PastLastInput(1);
                break;
            case PLAYBACKCOUNTER_ON_HIT_CPU:
                if (
                    (IsHitlagVictim(cpu) && eventData->cpu_lasthit != cpu_data->dmg.atk_instance_hurtby)
                    || CPU_IsGrabbed(cpu, hmn)
                ) {
                    eventData->cpu_countertimer = 0;
                    eventData->cpu_hitnum++;
                    eventData->cpu_lasthit = cpu_data->dmg.atk_instance_hurtby;
                    eventData->cpu_hitkind = HITKIND_DAMAGE;
                }
                
                if (eventData->cpu_hitnum != 0) {
                    CounterInfo info = GetCounterInfo();
                    if (!info.disable) {
                        stc_playback_cancelled_cpu = true;
                        eventData->cpu_state = CPUSTATE_COUNTER;
                    } else if (!InHitstunAnim(cpu_data->state_id) || HitstunEnded(cpu)) {
                        eventData->cpu_countertimer++;
                    }
                }
                
                break;
            case PLAYBACKCOUNTER_ON_HIT_HMN:
                stc_playback_cancelled_cpu |= IsHitlagVictim(hmn);
                break;
            case PLAYBACKCOUNTER_ON_HIT_EITHER:
                stc_playback_cancelled_cpu |= IsHitlagVictim(cpu) || IsHitlagVictim(hmn);
                break;
            }
        }
        
        if (!stc_playback_cancelled_cpu) {
            Fighter_SetSlotType(cpu_data->ply, 0);
            cpu_data->pad_index = stc_cpu_controller;
        } else if (takeover_target == TAKEOVER_CPU) {
            Fighter_SetSlotType(cpu_data->ply, 0);
            cpu_data->pad_index = stc_hmn_controller;
            cpu_control = true;
        } else {
            Fighter_SetSlotType(cpu_data->ply, 1);
            cpu_data->pad_index = stc_cpu_controller;
            CPUThink(event, hmn, cpu);
        }

        break;
    }
    case (RECMODE_CPU_CONTROL):
    case (RECMODE_CPU_RECORD):
    {
        cpu_control = true;

        Fighter_SetSlotType(cpu_data->ply, 0);
        cpu_data->pad_index = stc_hmn_controller;

        break;
    }
    case (RECMODE_CPU_RERECORD):
    {
        cpu_control = true;
        
        Fighter_SetSlotType(cpu_data->ply, 0);
        cpu_data->pad_index = stc_hmn_controller;

        if (takeover_input && takeover_target == TAKEOVER_CPU)
            stc_playback_cancelled_cpu = true;
        
        break;
    }
    }

    if (!cpu_control) {
        if ((hmn_mode == RECMODE_HMN_PLAYBACK || hmn_mode == RECMODE_HMN_RERECORD)
            && (Record_PastLastInput(0) || (takeover_input && takeover_target == TAKEOVER_HMN))
            && !fastforwarding
        ) {
            stc_playback_cancelled_hmn = true;
        }

        if (stc_playback_cancelled_hmn || hmn_mode != RECMODE_HMN_PLAYBACK)
            hmn_data->pad_index = stc_hmn_controller;
        else
            hmn_data->pad_index = stc_null_controller;
    } else {
        hmn_data->pad_index = stc_null_controller;
    }

    for (int i = 0; i < REC_SLOTS; i++) {
        int slot_menu_idx = OPTSLOTCHANCE_1 + i;

        // if slot newly created

        if (rec_data.hmn_inputs[i]->num != 0 && LabOptions_SlotChancesHMN[slot_menu_idx].disable) {
            s16 *chances[REC_SLOTS];
            int chance_count = EnabledSlotChances(LabOptions_SlotChancesHMN, chances);

            LabOptions_SlotChancesHMN[slot_menu_idx].disable = 0;
            if (chance_count) {
                LabOptions_SlotChancesHMN[slot_menu_idx].val = 100 / chance_count;
                chances[chance_count++] = &LabOptions_SlotChancesHMN[slot_menu_idx].val;
                DistributeChances(chances, chance_count);
            } else {
                LabOptions_SlotChancesHMN[slot_menu_idx].val = 100;
            }
        }

        if (rec_data.cpu_inputs[i]->num != 0 && LabOptions_SlotChancesCPU[slot_menu_idx].disable) {
            s16 *chances[REC_SLOTS];
            int chance_count = EnabledSlotChances(LabOptions_SlotChancesCPU, chances);

            LabOptions_SlotChancesCPU[slot_menu_idx].disable = 0;
            if (chance_count) {
                LabOptions_SlotChancesCPU[slot_menu_idx].val = 100 / chance_count;
                chances[chance_count++] = &LabOptions_SlotChancesCPU[slot_menu_idx].val;
                DistributeChances(chances, chance_count);
            } else {
                LabOptions_SlotChancesCPU[slot_menu_idx].val = 100;
            }
        }
    }
}

// Think Function
void Event_Think(GOBJ *event)
{
    // Save a minor state at event start, so people can reset if they SD.
    // This cannot be done in Event_Init, so we do it here.
    if (!event_vars->savestate->header.is_initialized) {
        event_vars->Savestate_Save(event_vars->savestate, Savestate_Silent);
        event_vars->savestate_saved_while_mirrored = event_vars->loaded_mirrored;
    }

    if (ActionLog_IsShowing())
        Match_HideTimer();
    else
        Match_ShowTimer();
    
    LabData *eventData = event->userdata;

    Lab_CustomOSDsThink();

    // get fighter data
    GOBJ *hmn = Fighter_GetGObj(0);
    FighterData *hmn_data = hmn->userdata;
    GOBJ *cpu = Fighter_GetGObj(1);
    FighterData *cpu_data = cpu->userdata;
    HSD_Pad *pad = PadGetEngine(hmn_data->pad_index);

    // We allow negative values to track how long we have not been in lockout for.
    // If the CPU is in hitlag, do not finish the lockout. This prevents insta techs
    // when the tech windows is the 1f between hitlag and knockdown.
    if (cpu_data->flags.hitlag == 0 || eventData->cpu_tech_lockout > 2)
        eventData->cpu_tech_lockout--;

    // Disable the D-pad up button according to the OPTGEN_TAUNT value
    if (LabOptions_Controls[OPTCTRL_DPAD_UP].val == DPAD_U_DISABLED)
    {
        pad->held &= ~PAD_BUTTON_DPAD_UP;
    }

    // lock percent if enabled
    if (LabOptions_CPU[OPTCPU_LOCKPCNT].val)
    {
        cpu_data->dmg.percent = cpu_locked_percent;
        Fighter_SetHUDDamage(1, cpu_locked_percent);
    }

    if (LabOptions_General[OPTGEN_HMNPCNTLOCK].val)
    {
        hmn_data->dmg.percent = hmn_locked_percent;
        Fighter_SetHUDDamage(0, hmn_locked_percent);
    }        

    // update menu's percent
    LabOptions_General[OPTGEN_HMNPCNT].val = hmn_data->dmg.percent;
    LabOptions_CPU[OPTCPU_PCNT].val = cpu_data->dmg.percent;
    
    // reset stale moves
    if (LabOptions_General[OPTGEN_STALE].val == 0)
    {
        for (int i = 0; i < 6; i++)
        {
            // check if fighter exists
            GOBJ *fighter = Fighter_GetGObj(i);
            if (fighter != 0)
            {
                // reset stale move table
                int *staleMoveTable = Fighter_GetStaleMoveTable(i);
                memset(staleMoveTable, 0, 0x2C);
            }
        }
    }

    // apply intangibility
    if (LabOptions_CPU[OPTCPU_INTANG].val == 1)
    {
        cpu_data->flags.no_reaction_always = 1;
        cpu_data->flags.nudge_disable = 1;
        cpu_data->grab.vuln = 0x1FF;
        cpu_data->dmg.percent = 0;
        Fighter_SetHUDDamage(cpu_data->ply, 0);

        // if new state, apply colanim
        if (cpu_data->TM.state_frame <= 1)
        {
            Fighter_ColAnim_Apply(cpu_data, INTANG_COLANIM, 0);
        }
    }
    else
    {
        cpu_data->flags.no_reaction_always = 0;
        cpu_data->flags.nudge_disable = 0;
    }

    // apply invisibility
    if (IsTechAnim(cpu_data->state_id)) {
        // get distinguishable frame from lookup table
        u32 char_id = cpu_data->kind;
        if (char_id >= countof(tech_frame_distinguishable))
            assert("invalid character kind causing read out of bounds");

        int frame_distinguishable = tech_frame_distinguishable[char_id];

        // apply if tech anim is after distinguishable frame and invulnerable
        if (frame_distinguishable != -1) {
            // state frame is 0-indexed but frame distinguishable is 1-indexed, so add 1
            int state_frame = cpu_data->TM.state_frame + 1;

            int invisible = LabOptions_Tech[OPTTECH_INVISIBLE].val;
            if (invisible) {
                int delay = LabOptions_Tech[OPTTECH_INVISIBLE_DELAY].val;
                int after = state_frame > frame_distinguishable + delay;
                cpu_data->flags.invisible = after && state_frame < 20;
            }

            int sound = LabOptions_Tech[OPTTECH_SOUND].val;
            if (sound && state_frame == frame_distinguishable)
                SFX_Play(287); // 249 also ok
        }
    }

    // update shield deterioration
    int inf_shield = 0;
    switch (LabOptions_CPU[OPTCPU_SHIELD].val)
    {
        case CPUINFSHIELD_OFF:
            break;
        case CPUINFSHIELD_UNTIL_HIT:
            inf_shield = eventData->cpu_hitshield == 0;
            break;
        case CPUINFSHIELD_ON:
            inf_shield = 1;
            break;
    }

    if (inf_shield)
    {
        int health = LabOptions_CPU[OPTCPU_SHIELDHEALTH].val;
        for (int i = 0; i < 6; i++)
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                GOBJ *fighter = Fighter_GetSubcharGObj(i, ch);
                if (fighter == 0) continue;
                FighterData *data = fighter->userdata;
                data->shield.health = health;
            }
        }
    }
    
    if (LabOptions_CPU[OPTCPU_SET_POS].OnSelect == Lab_FinishMoveCPU) {
        // set CPU position

        if (cpu_data->phys.air_state == 0) // if is grounded
            Fighter_EnterFall(cpu);

        Fighter_KillAllVelocity(cpu);
        cpu_data->phys.pos.Y += cpu_data->attr.gravity; // remove small initial gravity delta

        HSD_Pad *pad = PadGetMaster(stc_hmn_controller);
        cpu_data->phys.pos.X += pad->fstickX * 1.5;
        cpu_data->phys.pos.Y += pad->fstickY * 1.5;
    } else if (LabOptions_CPU[OPTCPU_CTRL_BY].val != CTRLBY_NONE) {
        // cpu controlled by another port

        int port = LabOptions_CPU[OPTCPU_CTRL_BY].val - CTRLBY_PORT_1;
        Fighter_SetSlotType(cpu_data->ply, 0);
        cpu_data->pad_index = port;
    } else {
        // normal cpu

        Event_Think_LabState_Normal(event);
    }
}

void ActionLog_Think(void) {
    GOBJ *hmn = Fighter_GetGObj(0);
    FighterData *hmn_data = hmn->userdata;

    u8 action_idx = 0;
    bool start = false;
    HSD_Pad *pad = PadGetEngine(hmn_data->pad_index);
    for (u8 i = 0; i < ACTION_LOG_MAX; ++i) {
        int state_id = LabOptions_ActionLog[i][OPTACTIONLOG_STATE].val;
        int state_frame = LabOptions_ActionLog[i][OPTACTIONLOG_FRAME].val;
        int lstick_x = LabOptions_ActionLog[i][OPTACTIONLOG_LSTICK_X].val;
        int lstick_y = LabOptions_ActionLog[i][OPTACTIONLOG_LSTICK_Y].val;
        int ff = LabOptions_ActionLog[i][OPTACTIONLOG_FASTFALL].val;
        int iasa = LabOptions_ActionLog[i][OPTACTIONLOG_IASA].val;

        if (
            hmn_data->state_id == state_id
            && hmn_data->TM.state_frame >= state_frame
            && (
                (lstick_x <= 0 && pad->stickX <= lstick_x)
                || (lstick_x >= 0 && pad->stickX >= lstick_x)
            )
            && (
                (lstick_y <= 0 && pad->stickY <= lstick_y)
                || (lstick_y >= 0 && pad->stickY >= lstick_y)
            )
            && (!ff || hmn_data->flags.is_fastfall)
            && (!iasa || CheckIASA(hmn_data))
        ) {
            action_idx = LabOptions_ActionLog[i][OPTACTIONLOG_ACTION].val;
            start = action_idx == 0; // the special 0 action resets log
        }
    }
    if (start) {
        action_log_cur = 0;
        memset(action_log, 0, sizeof(action_log));
    } else if (action_log_cur < countof(action_log)) {
        action_log[action_log_cur++] = action_idx;
    }
}

void ActionLog_GX(GOBJ *gobj, int pass) {
    if (pass == 2 && ActionLog_IsShowing()) {
        char *key_names[ACTION_LOG_MAX];
        GXColor key_colours[ACTION_LOG_MAX];

        int key_count = 0;
        for (int i = 0; i < ACTION_LOG_MAX; ++i) {
            EventOption *page = LabOptions_ActionLog[i];
            if (page[OPTACTIONLOG_STATE].val && page[OPTACTIONLOG_ACTION].val) {
                key_names[key_count] = action_log_state_name_buffers[i];
                key_colours[key_count] = action_colors[page[OPTACTIONLOG_ACTION].val];
                key_count++;
            }
        }

        event_vars->HUD_DrawActionLogBar(action_log, action_colors, countof(action_log), 1.f);
        event_vars->HUD_DrawActionLogKey(key_names, key_colours, key_count);
    }
}

static HitboxTrail *HitboxTrails_Add(void) {
    HitboxTrail *trail = &hitbox_trails[hitbox_trail_i];
    hitbox_trail_i = (hitbox_trail_i + 1) % countof(hitbox_trails);
    return trail;
}

static GXColor HitboxTrails_Color(int dmg) {
    u8 r = 255;
    u8 g = 128 - (u8)(dmg * 10) / 2;
    u8 b = g;
    return (GXColor) { r, g, b, 200 };
}

void HitboxTrails_Think(void) {
    if (!LabOptions_HitboxTrails[OPTHITBOXTRAILS_ENABLED].val)
        return;

    for (int ply = 0; ply < 4; ++ply) {
        GOBJ *ft = Fighter_GetGObj(ply);
        if (!ft) continue;

        FighterData *ft_data = ft->userdata;
        for (u32 hit_i = 0; hit_i < countof(ft_data->hitbox); ++hit_i) {
            ftHit *hit = &ft_data->hitbox[hit_i];
            if (!hit->active) continue;
            
            GXColor color = HitboxTrails_Color(hit->dmg);

            int overlay_idx = stc_overlays_running[ply];
            if (overlay_idx >= 0) {
                if (ply == 0)
                    color = LabValues_OverlayColours[LabOptions_OverlaysHMN[overlay_idx].val].color;
                else if (ply == 1)
                    color = LabValues_OverlayColours[LabOptions_OverlaysCPU[overlay_idx].val].color;
            }

            *HitboxTrails_Add() = (HitboxTrail) {
                .a = hit->pos_prev,
                .b = hit->pos,
                .size = hit->size,
                .color = color,
                .frame_created = event_vars->game_timer,
            };
        }
    }

    for (GOBJ *gobj = (*stc_gobj_lookup)[MATCHPLINK_ITEM]; gobj; gobj = gobj->next) {
        ItemData *item = gobj->userdata;

        for (u32 hit_i = 0; hit_i < countof(item->hitbox); ++hit_i) {
            itHit *hit = &item->hitbox[hit_i];
            if (!hit->active) continue;

            *HitboxTrails_Add() = (HitboxTrail) {
                .a = hit->pos_prev,
                .b = hit->pos,
                .size = hit->size,
                .color = HitboxTrails_Color(hit->dmg),
                .frame_created = event_vars->game_timer,
            };
        }
    }
}

void HitboxTrails_GX(GOBJ *gobj, int pass) {
    if (!LabOptions_HitboxTrails[OPTHITBOXTRAILS_ENABLED].val)
        return;

    int decay_const = LabValues_HitboxTrailDecayConst[LabOptions_HitboxTrails[OPTHITBOXTRAILS_DECAY].val];
    int decay_factor = LabValues_HitboxTrailDecayFactor[LabOptions_HitboxTrails[OPTHITBOXTRAILS_DECAY].val];

    if (pass == 2) {
        int game_timer = event_vars->game_timer;

        for (u32 i = 0; i < countof(hitbox_trails); ++i) {
            HitboxTrail *hit = &hitbox_trails[i];
            if (hit->size == 0) continue;
            if (hit->frame_created > event_vars->game_timer) continue;

            static GXColor hit_ambient = {0, 0, 0, 0};
            GXColor hit_diffuse = hit->color;

            int elapsed = game_timer - hit->frame_created;
            int fade = (elapsed - decay_const) * decay_factor;
            if (fade < 0) fade = 0;
            if (fade >= hit_diffuse.a) continue;
            hit_diffuse.a -= fade;

            Develop_DrawSphere(hit->size, &hit->a, &hit->b, &hit_diffuse, &hit_ambient);
        }
    }
}

CounterInfo GetCounterInfo(void) {
    LabData *eventData = event_vars->event_gobj->userdata;
    CounterInfo info = {0};
    
    // determine counter logic
    EventOption *adv_options = NULL;
    int logic = CTRLOGIC_DEFAULT;
    
    int hitidx = eventData->cpu_hitnum - 1;
    if (hitidx < 0) {
        hitidx = 0;
        OSReport("cpu_hitnum not incremented!\n");
    }
    
    if (hitidx < ADV_COUNTER_COUNT) {
        adv_options = LabOptions_AdvCounter[hitidx];
        logic = adv_options[OPTCTR_LOGIC].val;
    }
    
    // get default action
    info.counter_delay = LabOptions_CPU[OPTCPU_CTRFRAMES].val;
    if (eventData->cpu_hitkind == HITKIND_SHIELD) {
        int ctr = LabOptions_CPU[OPTCPU_CTRSHIELD].val;
        info.action_id = CPUCounterActionsShield[ctr];
    } else if (eventData->cpu_groundstate == 0) {
        int ctr = LabOptions_CPU[OPTCPU_CTRGRND].val;
        info.action_id = CPUCounterActionsGround[ctr];
    } else {
        int ctr = LabOptions_CPU[OPTCPU_CTRAIR].val;
        info.action_id = CPUCounterActionsAir[ctr];
    }
    
    // find action and delay for this hit
    if (info.action_id == CPUACT_RANDOMADV) {
        // ignore custom logic
    } else if (logic == CTRLOGIC_DEFAULT) {
        // do nothing, use default action
    } else if (logic == CTRLOGIC_DISABLED) {
        info.disable = 1;
    } else if (logic == CTRLOGIC_CUSTOM) {
        if (eventData->cpu_hitkind == HITKIND_SHIELD) {
            info.counter_delay = adv_options[OPTCTR_DELAYSHIELD].val;
            int ctr = adv_options[OPTCTR_CTRSHIELD].val;
            info.action_id = CPUCounterActionsShield[ctr];
        } else if (eventData->cpu_groundstate == 0) {
            info.counter_delay = adv_options[OPTCTR_DELAYGRND].val;
            int ctr = adv_options[OPTCTR_CTRGRND].val;
            info.action_id = CPUCounterActionsGround[ctr];
        } else {
            info.counter_delay = adv_options[OPTCTR_DELAYAIR].val;
            int ctr = adv_options[OPTCTR_CTRAIR].val;
            info.action_id = CPUCounterActionsAir[ctr];
        }
    } else {
        assert("invalid counter logic");
    }
    
    if (eventData->cpu_countertimer < info.counter_delay)
        info.disable = 1;

    return info;
}

// Initial Menu
EventMenu *Event_Menu = &LabMenu_Main;

// helper fns ######################################################

static int IsTechAnim(int state) {
    return state == ASID_PASSIVE || state == ASID_PASSIVESTANDF || state == ASID_PASSIVESTANDB;
}

// Clean up percentages so the total is 100, evenly distributing the change.
static void DistributeChances(s16 *chances[], unsigned int chance_count) {
    if (chance_count == 0) return;

    int sum = 0;
    for (u32 t = 0; t < chance_count; ++t)
        sum += *chances[t];

    int delta = 100 - sum;
    int change;
    if (sum > 100) { change = -1; } else { change = 1; }

    // Aitch: We could always start on the first chance, but when adding a new slot we should distribute starting
    // on the largest (if decreasing) or smallest (if increasing) option.
    // This fixes percents when rounding: for example, three options will have chances 33, 33, and 34.
    // When we add a new event to this, if we always start on the first option,
    // then the resulting percents will be 24, 25, 25, 26.
    // When we start on the largest/smallest option then they will all be 25 as expected.
    int option = 0;
    int min = 999;
    for (u32 t = 0; t < chance_count; ++t) {
        int check = (int)*chances[t] * change;
        if (check < min) {
            min = check;
            option = t;
        }
    }

    // Keep adding/removing from next option until all needed change to revert to 100% is applied.
    // Algorithm is pretty garbage, but it should be quick enough.
    while (delta)
    {
        s16 *opt_val = chances[option];
        int prev_chance = (int)*opt_val;
        int new_chance = prev_chance + change;

        if (0 <= new_chance && new_chance <= 100) {
            *opt_val = new_chance;
            delta -= change;
        }

        option = (option + 1) % chance_count;
    }
}

// Clean up percentages so the total is always 100.
// The next percentage is modified.
static void ReboundChances(s16 *chances[], unsigned int chance_count, int just_changed_option) {
    if (chance_count == 0) return;

    int sum = 0;
    for (u32 t = 0; t < chance_count; ++t)
        sum += *chances[t];

    int delta = 100 - sum;
    // keep adding/removing from next option chance until all needed change to revert to 100% is applied
    while (delta)
    {
        int rebound_option = (just_changed_option + 1) % chance_count;

        s16 *opt_val = chances[rebound_option];
        int prev_chance = (int)*opt_val;

        int new_chance = prev_chance + delta;
        if (new_chance < 0) {
            *opt_val = 0;
            delta = new_chance;
        } else if (new_chance > 100) {
            *opt_val = 100;
            delta = new_chance - 100;
        } else {
            *opt_val = (u16)new_chance;
            delta = 0;
        }

        just_changed_option = rebound_option;
    }
}

// adapted from decomp github.com/doldecomp/melee/blob/7f0e2ddb83fa974b64b05d0a7e5b374cf12c0541/src/melee/ft/ftwalljump.c
static bool CanWalljump(GOBJ* fighter) {
    FighterData *fighter_data = fighter->userdata;
    CollData* coll_data = &fighter_data->coll_data;

    return fighter_data->flags.can_walljump && (coll_data->envFlags & ((1u << 11) | (1u << 5))) != 0;
}

static bool CheckHasJump(GOBJ *g) {
    FighterData *data = g->userdata;
    int max_jumps = data->attr.max_jumps;
    int jumps_used = data->jump.jumps_used;

    return jumps_used < max_jumps;
}
