#include "edgeguard.h"
#include "recovery.c"

// how far inland the cpu starts, and the hmn with Player Position on Close
#define DISTANCE_FROM_LEDGE 15
// how far inland the hmn starts with Player Position on At Ledge
#define AT_LEDGE_DISTANCE 5

// how far off the ledge a launch starts when it can't start on the stage
#define LAUNCH_OFF_LEDGE 2

// how many frames it takes to reset after the cpu dies or successfully recovers
#define RESET_DELAY 30

static int reset_timer = -1;
static int edgeguard_timer = 0;
static u32 saved_recovery = 0;
EventMenu *Event_Menu = &Menu_Main;

// Saved settings ---------------------------------------

/* Saved field for each Custom Knockback row, in row order. */
static const u8 CustomKnockback_Prefs[OPT_CUSTOMKB_COUNT] = {
    TM_EG_KB_MIN, TM_EG_KB_MAX, TM_EG_ANGLE_MIN, TM_EG_ANGLE_MAX,
    TM_EG_CPU_PERCENT_MIN, TM_EG_CPU_PERCENT_MAX,
};

/* The saved value of each Side row, in row order. */
static const u8 Side_Saved[EG_SIDE_COUNT] = {
    [EG_SIDE_LEFT] = TM_EG_SIDE_LEFT,
    [EG_SIDE_RIGHT] = TM_EG_SIDE_RIGHT,
    [EG_SIDE_RANDOM] = TM_EG_SIDE_RANDOM,
};

static int RecoveryPref(EventMenu *menu) {
    if (menu == &RecMenu_Fox) return TM_EG_RECOVERY_FOX;
    if (menu == &RecMenu_Falco) return TM_EG_RECOVERY_FALCO;
    if (menu == &RecMenu_Sheik) return TM_EG_RECOVERY_SHEIK;
    if (menu == &RecMenu_Falcon) return TM_EG_RECOVERY_FALCON;
    if (menu == &RecMenu_Marth) return TM_EG_RECOVERY_MARTH;
    if (menu == &RecMenu_Yoshi) return TM_EG_RECOVERY_YOSHI;
    if (menu == &RecMenu_Peach) return TM_EG_RECOVERY_PEACH;
    if (menu == &RecMenu_Luigi) return TM_EG_RECOVERY_LUIGI;
    if (menu == &RecMenu_DrMario) return TM_EG_RECOVERY_DRMARIO;
    if (menu == &RecMenu_IceClimbers) return TM_EG_RECOVERY_ICECLIMBERS;
    if (menu == &RecMenu_Puff) return TM_EG_RECOVERY_PUFF;
    if (menu == &RecMenu_Samus) return TM_EG_RECOVERY_SAMUS;
    return -1;
}

/* Fox's and Falco's first mask keeps the six bits it had before the side-B
 * rows: bit N there is row SpacieSavedRows[N], so the old Illusion bit is now
 * Instant. Their other side-B rows are a second mask, in row order, and Firefox
 * To Ledge, a row added later, has a bit of its own. */
static const u8 SpacieSavedRows[] = {
    OPT_SPACIES_FF_LOW, OPT_SPACIES_FF_MID, OPT_SPACIES_FF_HIGH, OPT_SPACIES_JUMP,
    OPT_SPACIES_SIDEB_INSTANT, OPT_SPACIES_FASTFALL,
};
#define SPACIE_SIDEB_FIRST OPT_SPACIES_SIDEB_SWEETSPOT
typedef char edgeguard_spacie_masks[(countof(SpacieSavedRows) + 1 == SPACIE_SIDEB_FIRST &&
    OPT_SPACIES_COUNT - SPACIE_SIDEB_FIRST == 5) ? 1 : -1];

/* Luigi's first mask keeps its five bits, Fast Mashing still bit 4. The rows
 * added above that row are a second mask, in row order. */
#define LUIGI_ROWS2_FIRST OPT_LUIGI_UPB_SWEETSPOT
typedef char edgeguard_luigi_masks[(OPT_LUIGI_FAST_MASH == LUIGI_ROWS2_FIRST + 2 &&
    OPT_LUIGI_COUNT == OPT_LUIGI_FAST_MASH + 1) ? 1 : -1];

static int RecoveryPrefSideB(EventMenu *menu) {
    if (menu == &RecMenu_Fox) return TM_EG_RECOVERY_FOX_SIDEB;
    if (menu == &RecMenu_Falco) return TM_EG_RECOVERY_FALCO_SIDEB;
    return -1;
}

static int RecoveryPrefUpB(EventMenu *menu) {
    return menu == &RecMenu_Fox ? TM_EG_RECOVERY_FOX_UPB : TM_EG_RECOVERY_FALCO_UPB;
}

/* The saved rows of a recovery menu: bit N is row N. */
static u32 LoadRecoveryRows(EventMenu *menu, int pref) {
    u32 mask = TM_GetSetting(TM_SETTING_EDGEGUARD, pref);
    if (menu == &RecMenu_Luigi)
        return (mask & 0xF) | (((mask >> 4) & 1) << OPT_LUIGI_FAST_MASH)
            | (TM_GetSetting(TM_SETTING_EDGEGUARD, TM_EG_RECOVERY_LUIGI2) << LUIGI_ROWS2_FIRST);
    int sideb = RecoveryPrefSideB(menu);
    if (sideb < 0)
        return mask;
    u32 rows = TM_GetSetting(TM_SETTING_EDGEGUARD, sideb) << SPACIE_SIDEB_FIRST;
    rows |= TM_GetSetting(TM_SETTING_EDGEGUARD, RecoveryPrefUpB(menu)) << OPT_SPACIES_FF_LEDGE;
    for (u32 bit = 0; bit < countof(SpacieSavedRows); ++bit)
        rows |= ((mask >> bit) & 1) << SpacieSavedRows[bit];
    return rows;
}

static void SaveRecoveryRows(EventMenu *menu, int pref, u32 rows) {
    int sideb = RecoveryPrefSideB(menu);
    if (menu == &RecMenu_Luigi) {
        TM_SetSetting(TM_SETTING_EDGEGUARD, TM_EG_RECOVERY_LUIGI2, (rows >> LUIGI_ROWS2_FIRST) & 3);
        rows = (rows & 0xF) | (((rows >> OPT_LUIGI_FAST_MASH) & 1) << 4);
    } else if (sideb >= 0) {
        TM_SetSetting(TM_SETTING_EDGEGUARD, sideb, rows >> SPACIE_SIDEB_FIRST);
        TM_SetSetting(TM_SETTING_EDGEGUARD, RecoveryPrefUpB(menu), (rows >> OPT_SPACIES_FF_LEDGE) & 1);
        u32 mask = 0;
        for (u32 bit = 0; bit < countof(SpacieSavedRows); ++bit)
            mask |= ((rows >> SpacieSavedRows[bit]) & 1) << bit;
        rows = mask;
    }
    TM_SetSetting(TM_SETTING_EDGEGUARD, pref, rows);
}

/* Height shares the field of the Hit Strength it replaced. Distance is stored
 * plus 1, so 0 is a save from before these rows, which only has Hit Strength:
 * each of its choices becomes the nearest spot. */
static void LoadKnockback(void) {
    static const u8 from_hit_strength[TM_EG_KB_HEIGHT_COUNT][2] = {
        { KB_HEIGHT_LOW, KB_DISTANCE_CLOSE },      // Weak
        { KB_HEIGHT_LOW, KB_DISTANCE_NEAR },       // Normal
        { KB_HEIGHT_HIGH, KB_DISTANCE_MEDIUM },    // Hard
        { KB_HEIGHT_VERY_LOW, KB_DISTANCE_FAR },   // Shallow
        { KB_HEIGHT_CUSTOM, KB_DISTANCE_NEAR },    // Custom
    };
    int height = TM_GetSetting(TM_SETTING_EDGEGUARD, TM_EG_KB_HEIGHT);
    int distance = TM_GetSetting(TM_SETTING_EDGEGUARD, TM_EG_KB_DISTANCE);
    if (distance == 0) {
        distance = from_hit_strength[height][1] + 1;
        height = from_hit_strength[height][0];
    }
    Options_Main[OPT_MAIN_KB_HEIGHT].val = height;
    Options_Main[OPT_MAIN_KB_DISTANCE].val = distance - 1;
    Options_Main[OPT_MAIN_KB_DISTANCE].disable = height == KB_HEIGHT_CUSTOM;
}

static void SaveSettings(void) {
    TM_SetSetting(TM_SETTING_EDGEGUARD, TM_EG_SIDE, Side_Saved[Options_Main[OPT_MAIN_SIDE].val]);
    TM_SetSetting(TM_SETTING_EDGEGUARD, TM_EG_PLAYER_PERCENT, Options_Main[OPT_MAIN_PERCENT].val);
    TM_SetSetting(TM_SETTING_EDGEGUARD, TM_EG_PLAYER_POSITION, Options_Main[OPT_MAIN_POSITION].val);
    TM_SetSetting(TM_SETTING_EDGEGUARD, TM_EG_KB_HEIGHT, Options_Main[OPT_MAIN_KB_HEIGHT].val);
    TM_SetSetting(TM_SETTING_EDGEGUARD, TM_EG_KB_DISTANCE, Options_Main[OPT_MAIN_KB_DISTANCE].val + 1);
    for (int i = 0; i < OPT_CUSTOMKB_COUNT; ++i)
        TM_SetSetting(TM_SETTING_EDGEGUARD, CustomKnockback_Prefs[i], Options_CustomKnockback[i].val);
}

static void LoadSettings(EventMenu *recovery_menu) {
    int side = TM_GetSetting(TM_SETTING_EDGEGUARD, TM_EG_SIDE);
    for (int row = 0; row < EG_SIDE_COUNT; ++row)
        if (Side_Saved[row] == side)
            Options_Main[OPT_MAIN_SIDE].val = row;
    Options_Main[OPT_MAIN_PERCENT].val = TM_GetSetting(TM_SETTING_EDGEGUARD, TM_EG_PLAYER_PERCENT);
    Options_Main[OPT_MAIN_POSITION].val = TM_GetSetting(TM_SETTING_EDGEGUARD, TM_EG_PLAYER_POSITION);
    LoadKnockback();
    for (int i = 0; i < OPT_CUSTOMKB_COUNT; ++i)
        Options_CustomKnockback[i].val = TM_GetSetting(TM_SETTING_EDGEGUARD, CustomKnockback_Prefs[i]);
    Options_Main[OPT_MAIN_BLAST_ZONES].val = Options_Main[OPT_MAIN_BLAST_ZONES].val_prev =
        !!TM_GetSetting(TM_SETTING_FLAG, TM_FLAG_BLAST_ZONES);
    Options_Main[OPT_MAIN_CAMERA].val = Options_Main[OPT_MAIN_CAMERA].val_prev =
        TM_GetSetting(TM_SETTING_EDGEGUARD, TM_EG_CAMERA);
    Options_Main[OPT_MAIN_UPB_PLAYER].val = Options_Main[OPT_MAIN_UPB_PLAYER].val_prev =
        TM_GetSetting(TM_SETTING_EDGEGUARD, TM_EG_UPB_OVERLAY_PLAYER);
    Options_Main[OPT_MAIN_UPB_CPU].val = Options_Main[OPT_MAIN_UPB_CPU].val_prev =
        TM_GetSetting(TM_SETTING_EDGEGUARD, TM_EG_UPB_OVERLAY_CPU);

    int pref = RecoveryPref(recovery_menu);
    if (pref < 0)
        return;
    u32 rows = LoadRecoveryRows(recovery_menu, pref);
    for (int opt = 0; opt < recovery_menu->option_num; ++opt)
        recovery_menu->options[opt].val = (rows >> opt) & 1;
}

/* The recovery toggles are shared with the Lab, so they have no OnChange.
 * Save them whenever the CPU's flags change instead. */
static void SaveRecovery(GOBJ *cpu, u32 opt_flags) {
    if (opt_flags == saved_recovery)
        return;
    saved_recovery = opt_flags;
    FighterData *cpu_data = cpu->userdata;
    EventMenu *menu = RecoveryMenus[cpu_data->kind];
    int pref = RecoveryPref(menu);
    if (pref >= 0)
        SaveRecoveryRows(menu, pref, opt_flags);
}

/* Toggles changed in the pause menu before any Think frame. */
static void FlushRecovery(void) {
    GOBJ *cpu = Fighter_GetGObj(1);
    SaveRecovery(cpu, RecoveryMenuOptFlags(cpu));
}

// Event ------------------------------------------------

static void UpdatePosition(GOBJ *fighter) {
    FighterData *data = fighter->userdata;

    Vec3 pos = data->phys.pos;
    data->coll_data.topN_Curr = pos;
    data->coll_data.topN_CurrCorrect = pos;
    data->coll_data.topN_Prev = pos;
    data->coll_data.topN_Proj = pos;
    data->coll_data.coll_test = *stc_colltest;
}

static void UpdateCameraBox(GOBJ *fighter) {
    Fighter_UpdateCameraBox(fighter);

    FighterData *data = fighter->userdata;
    CmSubject *subject = data->camera_subject;
    subject->boundleft_curr = subject->boundleft_proj;
    subject->boundright_curr = subject->boundright_proj;

    Match_CorrectCamera();
}

static bool IsGroundActionable(GOBJ *fighter) {
    FighterData *data = fighter->userdata;

    // ensure grounded
    if (data->phys.air_state == 1)
        return false;

    int state = data->state_id;

    if (InHitstunAnim(state) && HitstunEnded(fighter))
        return true;

    if (state == ASID_LANDING && data->state.frame >= data->attr.normal_landing_lag)
        return true;
        
    return state == ASID_WAIT
        || state == ASID_WALKSLOW
        || state == ASID_WALKMIDDLE
        || state == ASID_WALKFAST
        || state == ASID_RUN
        || state == ASID_SQUATWAIT
        || state == ASID_OTTOTTOWAIT
        || state == ASID_GUARD;
}

static void Exit(GOBJ *menu) {
    FlushRecovery();
    Memcard_SaveIfChanged();
    stc_match->state = 3;
    Match_EndVS();
}

static void Reset_Subchar(GOBJ *sub, GOBJ *main) {
    // Every subchar has a force that attracts them to the main char's position a few frames ago.
    // When the main character teleports during a reset,
    // we need to reset the past position data of the subchar so that 
    // they aren't attracted to the main char's previous position across the stage.

    FighterData *main_data = main->userdata;
    FighterData *sub_data = sub->userdata;
    Vec3 pos = main_data->phys.pos;
    float facing = main_data->facing_direction;
    for (u32 i = 0; i < countof(sub_data->cpu.leader_log); ++i) {
        CPULeaderLog *log = &sub_data->cpu.leader_log[i];
        log->pos = pos;
        log->facing_direction = facing;
    }
}

/* How far inland the hmn starts. Halfway and Mid Stage scale with the stage:
 * half of, and all of, the distance from this ledge to the stage's center. */
static float PlayerDistance(int side_idx) {
    int position = Options_Main[OPT_MAIN_POSITION].val;
    if (position == TM_EG_POSITION_AT_LEDGE)
        return AT_LEDGE_DISTANCE;
    if (position != TM_EG_POSITION_HALFWAY && position != TM_EG_POSITION_MID_STAGE)
        return DISTANCE_FROM_LEDGE;
    float center = (ledge_positions[0].X + ledge_positions[1].X) * 0.5f;
    float distance = fabs(ledge_positions[side_idx].X - center);
    if (position == TM_EG_POSITION_HALFWAY)
        distance *= 0.5f;
    return distance > DISTANCE_FROM_LEDGE ? distance : DISTANCE_FROM_LEDGE;
}

/* The bair starts 5 units above the ground, or above y = 0 like before when
 * the ground is lower. Mid stage can be higher than the ledges on some stages. */
static float PlayerHeight(float x, int side_idx) {
    Vec3 ground, slope;
    int line, kind;
    float y = ledge_positions[side_idx].Y;
    if (GrColl_RaycastGround(&ground, &line, &kind, &slope, -1, -1, -1, 0, x, y + 10, x, y - 20, 0)
        && ground.Y > 0.f)
        return ground.Y + 5.f;
    return 5.f;
}

static void Reset_HMN(GOBJ *hmn, int side_idx, int dmg, float distance) {
    FighterData *hmn_data = hmn->userdata;

    int side = side_idx * 2 - 1;
    hmn_data->facing_direction = -side;
    float ledge_x = ledge_positions[side_idx].X - distance * side;

    // set phys
    hmn_data->phys.kb_vel.X = 0.f;
    hmn_data->phys.kb_vel.Y = 0.f;
    hmn_data->phys.self_vel.X = 0.f;
    hmn_data->phys.self_vel.Y = 0.f;
    hmn_data->phys.pos.X = ledge_x;
    hmn_data->phys.pos.Y = PlayerHeight(ledge_x, side_idx);
    UpdatePosition(hmn);
    
    hmn_data->jump.jumps_used = 1;
    
    // set hmn action state
    Fighter_EnterAerial(hmn, ASID_ATTACKAIRB);
    Fighter_ApplyAnimation(hmn, 7, 1, 0);
    hmn_data->state.frame = 7;
    hmn_data->script.script_event_timer = 0;
    Fighter_SubactionFastForward(hmn);

    Fighter_UpdateStateFrameInfo(hmn);
    Fighter_HitboxDisableAll(hmn);
    hmn_data->script.script_current = 0;
    
    // fix camera
    UpdateCameraBox(hmn);

    // give hitlag
    hmn_data->dmg.hitlag_frames = 7;
    hmn_data->flags.hitlag = 1;
    hmn_data->flags.hitlag_unk = 1;
    
    // percent
    hmn_data->dmg.percent = dmg;
    Fighter_SetHUDDamage(hmn_data->ply, dmg);
}

static void Reset_CPU(GOBJ *cpu, int side_idx, int dmg, float kb_mag, float kb_angle, float distance) {
    FighterData *cpu_data = cpu->userdata;
    // Nana keeps the game's own AI, which follows Popo's inputs.
    if (!cpu_data->flags.ms)
        cpu_data->cpu.ai = 15;

    int side = side_idx * 2 - 1;
    cpu_data->facing_direction = -side;
    float ledge_x = ledge_positions[side_idx].X - distance * side;
    
    // set phys
    cpu_data->phys.kb_vel.X = 0.f;
    cpu_data->phys.kb_vel.Y = 0.f;
    cpu_data->phys.self_vel.X = 0.f;
    cpu_data->phys.self_vel.Y = 0.f;
    cpu_data->phys.pos.X = ledge_x;
    cpu_data->phys.pos.Y = 0.f;
    UpdatePosition(cpu);
    
    cpu_data->jump.jumps_used = 1;
    
    // set cpu action state
    int state = kb_mag > 130.f ? ASID_DAMAGEFLYHI : ASID_DAMAGEFLYN;
    Fighter_EnterFall(cpu);
    ActionStateChange(0, 1, 0, cpu, state, 0x40, 0);
    Fighter_UpdateStateFrameInfo(cpu);
    
    // fix camera
    UpdateCameraBox(cpu);
    
    // give cpu knockback
    float angle_rad = kb_angle * M_1DEGREE;

    float vel = kb_mag * (*stc_ftcommon)->force_applied_to_kb_mag_multiplier;
    float vel_x = cos(angle_rad) * vel * (float)side;
    float vel_y = sin(angle_rad) * vel;
    cpu_data->phys.kb_vel.X = vel_x;
    cpu_data->phys.kb_vel.Y = vel_y;

    float kb_frames = (float)(int)((*stc_ftcommon)->x154 * kb_mag);
    memcpy(&cpu_data->state_var.state_var1, &kb_frames, sizeof(float));
    cpu_data->flags.hitstun = 1;
    Fighter_EnableCollUpdate(cpu_data);

    // give hitlag
    cpu_data->dmg.hitlag_frames = 7;
    cpu_data->flags.hitlag = 1;
    cpu_data->flags.hitlag_unk = 1;

    // The savestate brings back whatever the flag was on the first frame.
    Recovery_RefreshCyclone(cpu_data);

    // percent
    cpu_data->dmg.percent = dmg;
    Fighter_SetHUDDamage(cpu_data->ply, dmg);
}

/* The knockback and angle that end this CPU's hitstun (x, y) from where it's
 * launched. Hitstun lasts floor(0.4 * knockback) frames. Every frame the
 * knockback speed, 0.03 * knockback less 0.051 a frame, carries the CPU along
 * the angle and it falls by its own speed (Fighter_procUpdate), so each length
 * of hitstun has one knockback that covers the distance. The right length is
 * the first that knockback doesn't outlast. */
static void SolveLaunch(FighterData *ft, float x, float y, float *mag, float *angle) {
    float speed = (*stc_ftcommon)->force_applied_to_kb_mag_multiplier;
    float rate = (*stc_ftcommon)->x154;
    float decay = (*stc_ftcommon)->kb_frameDecay;
    float fall = 0.f, fall_speed = 0.f;
    for (int frames = 1; frames < 300; ++frames) {
        fall_speed = fmin(fall_speed + ft->attr.gravity, ft->attr.terminal_velocity);
        fall += fall_speed;
        float rise = y + fall;
        float distance = sqrtf(x * x + rise * rise);
        *mag = (distance / frames + decay * (frames + 1) * 0.5f) / speed;
        *angle = atan2(rise, x) / M_1DEGREE;
        if ((int)(rate * *mag) <= frames) {
            *mag = fmax(*mag, (frames + 0.01f) / rate); // exactly `frames` of hitstun
            return;
        }
    }
}

/* Whether a launch from `inland` of the ledge stays off the stage. Landing in
 * hitstun would be a knockdown, not a recovery. */
static bool LaunchClearsStage(FighterData *ft, float inland, float mag, float angle) {
    float speed = mag * (*stc_ftcommon)->force_applied_to_kb_mag_multiplier;
    float cos_angle = cos(angle * M_1DEGREE), sin_angle = sin(angle * M_1DEGREE);
    float out = -inland, height = 0.f, fall_speed = 0.f;
    while (out < 0.f) {
        speed -= (*stc_ftcommon)->kb_frameDecay;
        if (speed <= 0.f)
            return false;
        fall_speed = fmin(fall_speed + ft->attr.gravity, ft->attr.terminal_velocity);
        out += speed * cos_angle;
        height += speed * sin_angle - fall_speed;
        if (height < 1.f)
            return false;
    }
    return true;
}

/* This attempt's knockback and angle, from `distance` inland of the ledge or,
 * if that launch would touch the stage, from just off it. Floaty CPUs need that
 * to end low: they fall too little in hitstun for an upward launch to get
 * there. Returns the CPU's percent. */
static int ChooseLaunch(FighterData *ft, int side_idx, float *distance, float *mag, float *angle) {
    int height = Options_Main[OPT_MAIN_KB_HEIGHT].val;
    if (height == KB_HEIGHT_CUSTOM) {
        EventOption *custom = Options_CustomKnockback;
        int mag_min = custom[OPT_CUSTOMKB_MAGMIN].val, mag_max = custom[OPT_CUSTOMKB_MAGMAX].val;
        int ang_min = custom[OPT_CUSTOMKB_ANGMIN].val, ang_max = custom[OPT_CUSTOMKB_ANGMAX].val;
        int dmg_min = custom[OPT_CUSTOMKB_DMGMIN].val, dmg_max = custom[OPT_CUSTOMKB_DMGMAX].val;
        *mag = mag_min + (mag_max - mag_min) * HSD_Randf();
        *angle = ang_min + (ang_max - ang_min) * HSD_Randf();
        return dmg_min + HSD_Randi(dmg_max - dmg_min);
    }
    if (height == KB_HEIGHT_RANDOM)
        height = KB_HEIGHT_VERY_HIGH + HSD_Randi(KB_HEIGHT_CUSTOM - KB_HEIGHT_VERY_HIGH);
    int spot = Options_Main[OPT_MAIN_KB_DISTANCE].val;
    if (spot == KB_DISTANCE_RANDOM)
        spot = KB_DISTANCE_CLOSE + HSD_Randi(KB_DISTANCE_COUNT - KB_DISTANCE_CLOSE);

    KBRange ups = Knockback_Heights[height], outs = Knockback_Distances[spot];
    float up = ups.min + (ups.max - ups.min) * HSD_Randf();
    float out = outs.min + (outs.max - outs.min) * HSD_Randf();
    float y = ledge_positions[side_idx].Y + up; // launches start at y = 0
    SolveLaunch(ft, out + *distance, y, mag, angle);
    if (!LaunchClearsStage(ft, *distance, *mag, *angle)) {
        *distance = -LAUNCH_OFF_LEDGE;
        SolveLaunch(ft, out + *distance, y, mag, angle);
    }
    return KB_PERCENT_MIN + HSD_Randi(KB_PERCENT_MAX - KB_PERCENT_MIN);
}

/* This attempt's ledge index: Left and Right are rows 0 and 1. */
static int ChooseSide(void) {
    int side = Options_Main[OPT_MAIN_SIDE].val;
    return side == EG_SIDE_RANDOM ? HSD_Randi(2) : side;
}

static void Reset(void) {
    event_vars->Savestate_Load_v1(event_vars->savestate, Savestate_Silent);
    edgeguard_timer = 0;

    for (int ply = 0; ply < 2; ++ply) {
        MatchHUDElement *hud = &stc_matchhud->element_data[ply];
        if (hud->is_removed == 1)
            Match_CreateHUD(ply);
    }

    // 0 is the left ledge: the fighters start inland of it and the cpu is
    // launched leftward. 1 is the right.
    int side_idx = ChooseSide();
    int hmn_dmg = Options_Main[OPT_MAIN_PERCENT].val;

    // The cpu keeps its usual launch spot, unless the hmn starts closer to the
    // ledge: then the cpu is launched from the hmn's spot, so the bair still
    // sends it out from in front of the hmn.
    float hmn_distance = PlayerDistance(side_idx);
    float cpu_distance = hmn_distance < DISTANCE_FROM_LEDGE ? hmn_distance : DISTANCE_FROM_LEDGE;

    GOBJ *hmn = Fighter_GetSubcharGObj(0, 0);
    GOBJ *cpu = Fighter_GetSubcharGObj(1, 0);
    float kb_mag, kb_angle;
    int cpu_dmg = ChooseLaunch(cpu->userdata, side_idx, &cpu_distance, &kb_mag, &kb_angle);
    Reset_HMN(hmn, side_idx, hmn_dmg, hmn_distance);
    Reset_CPU(cpu, side_idx, cpu_dmg, kb_mag, kb_angle, cpu_distance);
    
    GOBJ *hmn_sub = Fighter_GetSubcharGObj(0, 1);
    GOBJ *cpu_sub = Fighter_GetSubcharGObj(1, 1);
    FighterData *hmn_data = hmn->userdata;
    FighterData *cpu_data = cpu->userdata;
    if (hmn_sub && hmn_data->flags.has_follower) {
        Reset_HMN(hmn_sub, side_idx, hmn_dmg, hmn_distance);
        Reset_Subchar(hmn_sub, hmn);
    }
    if (cpu_sub && cpu_data->flags.has_follower) {
        Reset_CPU(cpu_sub, side_idx, cpu_dmg, kb_mag, kb_angle, cpu_distance);
        Reset_Subchar(cpu_sub, cpu);
    }
}

static void ChangePlayerPercent(GOBJ *menu_gobj, int dmg) {
    GOBJ *hmn = Fighter_GetGObj(0);
    FighterData *hmn_data = hmn->userdata;

    hmn_data->dmg.percent = dmg;
    Fighter_SetHUDDamage(hmn_data->ply, dmg);
    SaveSettings();
}

static void ChangeSide(GOBJ *menu_gobj, int value) {
    SaveSettings();
}

static void ChangePlayerPosition(GOBJ *menu_gobj, int value) {
    SaveSettings();
}

static void ChangeKnockbackHeight(GOBJ *menu_gobj, int value) {
    Options_Main[OPT_MAIN_KB_DISTANCE].disable = value == KB_HEIGHT_CUSTOM;
    SaveSettings();
}

static void ChangeKnockbackDistance(GOBJ *menu_gobj, int value) {
    SaveSettings();
}

static void ChangeBlastZones(GOBJ *menu_gobj, int value) {
    TM_SetSetting(TM_SETTING_FLAG, TM_FLAG_BLAST_ZONES, value);
}

static void ChangeCamera(GOBJ *menu_gobj, int value) {
    TM_SetSetting(TM_SETTING_EDGEGUARD, TM_EG_CAMERA, value);
    ZoomCamera_Apply(ZOOM_CAMERA_HALF_ZOOM(value));
}

static void ChangePlayerUpBOverlay(GOBJ *menu_gobj, int value) {
    TM_SetSetting(TM_SETTING_EDGEGUARD, TM_EG_UPB_OVERLAY_PLAYER, value);
}

static void ChangeCPUUpBOverlay(GOBJ *menu_gobj, int value) {
    TM_SetSetting(TM_SETTING_EDGEGUARD, TM_EG_UPB_OVERLAY_CPU, value);
}

// Up-B Overlays ----------------------------------------

/* The CPU's guide is orange, so it reads apart from yours where the two
 * overlap: the Change Characters Orange, a dim shade of it the way DimBlue is
 * of Blue, and a pale one for its X and marks. Its gap fill is the same faint
 * red as yours. */
static const UpBColors CPU_UpBColors = {
    { 0xff, 0x96, 0x32, 0xff }, { 0x94, 0x57, 0x1d, 0xff }, { 0xff, 0xd8, 0xb0, 0xff }, GAP_FILL_COLOR,
};

/* A fighter's up-B guide at both ledges, the way the Slippi Up-B Overlay codes
 * draw it (UpB_DrawOverlay). Nothing for a fighter with no guide. */
static void DrawUpBOverlay(GOBJ *fighter, const UpBColors *colors) {
    if (!fighter)
        return;
    FighterData *ft = fighter->userdata;
    for (int side = 0; side < 2; ++side)
        UpB_DrawOverlay(ft, ledge_positions[side], side * 2 - 1, colors);
}

/* The Player and CPU Up-B Overlays, in world space with the match camera, the
 * CPU's first so yours draws over it. Shown behind the pause menu too. Yours
 * also shows while the global Up-B Overlay (You) is On, which leaves this
 * event to draw it (EventDesc's own_upb_overlay). */
static void Draw_UpBOverlays(GOBJ *gobj, int pass) {
    if (pass != 2)
        return;
    bool player = Options_Main[OPT_MAIN_UPB_PLAYER].val || TM_GetSetting(TM_SETTING_FLAG, TM_FLAG_UPB_OVERLAY_YOU);
    bool cpu = Options_Main[OPT_MAIN_UPB_CPU].val;
    if (!player && !cpu)
        return;
    COBJ *cur_cam = COBJ_GetCurrent();
    CObj_SetCurrent(*stc_matchcam_cobj);
    if (cpu)
        DrawUpBOverlay(Fighter_GetGObj(1), &CPU_UpBColors);
    if (player)
        DrawUpBOverlay(Fighter_GetGObj(0), &UpB_Colors);
    CObj_SetCurrent(cur_cam);
}

/* Each overlay row is greyed out when its fighter has no guide. The characters
 * are set for the match: Change Characters restarts it. */
static void DisableUpBOverlays(FighterData *hmn_data, FighterData *cpu_data) {
    Options_Main[OPT_MAIN_UPB_PLAYER].disable = !UpB_HasGuide(hmn_data);
    Options_Main[OPT_MAIN_UPB_CPU].disable = !UpB_HasGuide(cpu_data);
}

static void WriteCustomKBValues(void) {
    Options_Main[OPT_MAIN_KB_HEIGHT].val = KB_HEIGHT_CUSTOM;
    Options_Main[OPT_MAIN_KB_DISTANCE].disable = 1;
    SaveSettings();
}

static void ChangeCustomKB_MagMin(GOBJ *menu_gobj, int value) {
    s16 *min = &Options_CustomKnockback[OPT_CUSTOMKB_MAGMIN].val;
    s16 *max = &Options_CustomKnockback[OPT_CUSTOMKB_MAGMAX].val;
    if (*min > *max) *max = *min;
    WriteCustomKBValues();
}
static void ChangeCustomKB_MagMax(GOBJ *menu_gobj, int value) {
    s16 *min = &Options_CustomKnockback[OPT_CUSTOMKB_MAGMIN].val;
    s16 *max = &Options_CustomKnockback[OPT_CUSTOMKB_MAGMAX].val;
    if (*min > *max) *min = *max;
    WriteCustomKBValues();
}
static void ChangeCustomKB_AngMin(GOBJ *menu_gobj, int value) {
    s16 *min = &Options_CustomKnockback[OPT_CUSTOMKB_ANGMIN].val;
    s16 *max = &Options_CustomKnockback[OPT_CUSTOMKB_ANGMAX].val;
    if (*min > *max) *max = *min;
    WriteCustomKBValues();
}
static void ChangeCustomKB_AngMax(GOBJ *menu_gobj, int value) {
    s16 *min = &Options_CustomKnockback[OPT_CUSTOMKB_ANGMIN].val;
    s16 *max = &Options_CustomKnockback[OPT_CUSTOMKB_ANGMAX].val;
    if (*min > *max) *min = *max;
    WriteCustomKBValues();
}
static void ChangeCustomKB_DmgMin(GOBJ *menu_gobj, int value) {
    s16 *min = &Options_CustomKnockback[OPT_CUSTOMKB_DMGMIN].val;
    s16 *max = &Options_CustomKnockback[OPT_CUSTOMKB_DMGMAX].val;
    if (*min > *max) *max = *min;
    WriteCustomKBValues();
}
static void ChangeCustomKB_DmgMax(GOBJ *menu_gobj, int value) {
    s16 *min = &Options_CustomKnockback[OPT_CUSTOMKB_DMGMIN].val;
    s16 *max = &Options_CustomKnockback[OPT_CUSTOMKB_DMGMAX].val;
    if (*min > *max) *min = *max;
    WriteCustomKBValues();
}

void Event_Init(GOBJ *gobj) {
    GOBJ *hmn = Fighter_GetGObj(0);
    GOBJ *cpu = Fighter_GetGObj(1);
    FighterData *hmn_data = hmn->userdata;
    FighterData *cpu_data = cpu->userdata;
    
    // change team - homing missiles don't move towards characters on same team
    hmn_data->team = 0;
    cpu_data->team = 1;

    EventMenu *recovery_menu = RecoveryMenus[cpu_data->kind];
    if (recovery_menu == 0)
        assert("unimplemented character in edgeguard training");
    Options_Main[OPT_MAIN_RECOVERY].menu = recovery_menu;
    LoadSettings(recovery_menu);
    DisableUpBOverlays(hmn_data, cpu_data);
    saved_recovery = RecoveryMenuOptFlags(cpu);

    FighterSwap_Restrict(1, Edgeguard_CPUKinds, countof(Edgeguard_CPUKinds));
    FighterSwap_Init();
    StageSwap_Init();

    GetLedgePositions(ledge_positions);

    // Fighters fall far below the stage here, so Zoomed Out also keeps the
    // bottom blast zone in view, and Half Zoomed Out halfway down to it. The
    // GObj's cleanup restores the stage's camera when the match ends.
    ZoomCamera_Init(ZOOM_CAMERA_HALF_ZOOM(Options_Main[OPT_MAIN_CAMERA].val), 1);
    GOBJ *camera_gobj = GObj_Create(0, 0, 0);
    GObj_AddUserData(camera_gobj, 0, ZoomCamera_Restore, &ZoomCamera_Normal);
    // After the stage and fighters, as Up-B Sweetspot draws its guides.
    GObj_AddGXLink(camera_gobj, Draw_UpBOverlays, MATCHGX_EFFECT, 255);
}

/* D-pad left/right picks that ledge, like the Side row, and restarts. Pressing
 * the side already chosen only restarts, as D-pad left always has. */
static void ReadDPad(int down) {
    int side = down & HSD_BUTTON_DPAD_LEFT ? EG_SIDE_LEFT
        : down & HSD_BUTTON_DPAD_RIGHT ? EG_SIDE_RIGHT : -1;
    if (side < 0)
        return;
    Options_Main[OPT_MAIN_SIDE].val = Options_Main[OPT_MAIN_SIDE].val_prev = side;
    SaveSettings();
    reset_timer = 0;
}

/* The restart saves the card. */
static void FighterSwap_BeforeRestart(void) { FlushRecovery(); }
static void StageSwap_BeforeRestart(void) { FlushRecovery(); }

void Event_Think(GOBJ *menu) {
    // For some reason, Savestate_Save crashes in Event_Init.
    // So we need to init on first think frame.
    if (event_vars->game_timer == 1) {
        event_vars->Savestate_Save_v1(event_vars->savestate, Savestate_Silent);
        Reset();
    }
    
    GOBJ *hmn = Fighter_GetGObj(0);
    GOBJ *cpu = Fighter_GetGObj(1);
    FighterData *hmn_data = hmn->userdata;
    FighterData *cpu_data = cpu->userdata;

    if (reset_timer > 0) 
        reset_timer--;

    if (reset_timer == 0) {
        reset_timer = -1;
        Reset();
    }
    
    if (edgeguard_timer < 10) {
        // Ensure the player L-cancels the initial bair.
        //
        // We can't set this in reset because most characters need to L-Cancel later than the reset frame.
        // Not really a good solution other than a timer.
        hmn_data->flags.is_fastfall = 1;
        hmn_data->input.timer_trigger_any_ignore_hitlag = 0;
    }
    edgeguard_timer++;
    
    Vec2 cpu_pos = { cpu_data->phys.pos.X, cpu_data->phys.pos.Y };
    ZoomCamera_Follow((hmn_data->phys.pos.X + cpu_pos.X) * 0.5f);
    
    if (
        reset_timer == -1
        && (
            cpu_data->flags.dead
            || hmn_data->flags.dead
            || cpu_data->state_id == ASID_CLIFFCATCH
            || cpu_data->state_id == ASID_DOWNWAITU
            || cpu_data->state_id == ASID_DOWNWAITD
            || IsGroundActionable(cpu)
            
            // if the CPU is actionable high above the stage, just reset early.
            || (cpu_pos.Y > 100.f 
                && fabs(cpu_pos.X) < ledge_positions[1].X 
                && IsAirActionable(cpu))
        )
    ) {
        reset_timer = RESET_DELAY;
    }
    
    ReadDPad(PadGetMaster(hmn_data->pad_index)->down);

    u32 opt_flags = RecoveryMenuOptFlags(cpu);
    SaveRecovery(cpu, opt_flags);
    Recovery_Think(cpu, opt_flags);
}
