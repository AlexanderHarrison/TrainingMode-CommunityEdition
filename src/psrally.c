#include "../MexTK/mex.h"
#include "events.h"
#include "powershield_readouts.h"
#include "stage_points.h"
#include "fighter_swap.h"
#include "jump_lines.h"
#include "powershield_bubble.h"

/* Powershield Powershielded Laser (docs/POWERSHIELD-RALLY.md): you
 * (Falco) and the CPU (Marth by default) stand across Final Destination. The
 * CPU powershields every laser you shoot, which sends it back, and you
 * powershield it back to it. Powershield Training's two OSDs and recovery
 * cue (powershield_readouts.h) and its Powershield Bubble
 * (powershield_bubble.h) follow you. */

/* FD's spawns: the left side's fighter at -60, the right side's at +60. */
#define START_X 60.f
/* The CPU presses on the first frame its reflect bubble would meet a laser
 * less than PRESS_AT frames from now: the laser's path for this frame
 * reaches the bubble's edge, so Melee reflects it this frame, the first of
 * the two the reflector lasts, before the shield bubble around it can take
 * the hit. Half a frame either side of the prediction still reflects. */
#define PRESS_AT .5f
/* Thinks that keep the CPU's R held: through both reflect frames, then it
 * lets go so it's standing again as soon as it can be. */
#define HOLD_THINKS 2
/* A learned bubble offset past this is a bad sample, not the pose. */
#define LEARN_LIMIT 6.f
/* Melee's L/R-held bit, set beside the button. */
#define PAD_LR_ANY 0x80000000u
/* An item hitbox's state (itHit.active, it_8027137C): 1 is new, placed at
 * its next update, 2 placed once, 3 sweeping from where it was. 4 holds
 * still, and 0 is off. */
enum { HIT_NEW = 1, HIT_SWEEP = 3 };

enum { OPT_CHARACTERS, OPT_SIDE, OPT_OSDS, OPT_STRICT, OPT_SUPPRESS, OPT_CUE, OPT_BUBBLE, OPT_HELP, OPT_EXIT };
enum { SIDE_LEFT, SIDE_RIGHT };

typedef struct RallyData {
    EventDesc *desc;
    PSReadouts readouts;
    int placed;      /* Both fighters have been put on their spots. */
    int hold;        /* Thinks left holding the CPU's R. */
    int learn;       /* A press last think: read where its reflector was. */
    Vec2 press_base; /* The bubble's base (below) at that press. */
    Vec2 offset;     /* Reflector minus base, x toward the CPU's facing. */
} RallyData;
typedef char rally_data_fits[(sizeof(RallyData) <= EVENT_DATASIZE) ? 1 : -1];

static void Exit(GOBJ *menu);
static void ChangeSide(GOBJ *menu, int value);
static void ChangeCue(GOBJ *menu, int value);
static void ChangeStrict(GOBJ *menu, int value);
static void ChangeBubble(GOBJ *menu, int value);
static void Detach(void);
static int restarting;

static const u8 player_kinds[] = { CKIND_FALCO };
/* Everyone but Ice Climbers (Nana acts on her own) and Yoshi (his shield and
 * its reflector are his own), in FighterSwap_Kinds' order. */
static const u8 cpu_kinds[] = {
    CKIND_FOX, CKIND_MARTH, CKIND_JIGGLYPUFF, CKIND_FALCO, CKIND_PEACH, CKIND_SHEIK,
    CKIND_FALCON, CKIND_LUIGI, CKIND_PIKACHU, CKIND_SAMUS, CKIND_DK, CKIND_DRMARIO,
    CKIND_GANONDORF, CKIND_GAW, CKIND_LINK, CKIND_YOUNGLINK, CKIND_MARIO, CKIND_ROY,
    CKIND_NESS, CKIND_MEWTWO, CKIND_ZELDA, CKIND_PICHU, CKIND_KIRBY, CKIND_BOWSER,
};
static const char *side_names[] = { "Left", "Right" };

static EventOption help_options[] = {
    {.kind = OPTKIND_INFO, .name = "The Rally",
     .desc = {"Shoot a laser and the CPU powershields it back.",
              "Powershield it to send it back to the CPU, which",
              "powershields it again. Each reflection halves its",
              "damage and slows it, until it runs out of time."}},
    {.kind = OPTKIND_INFO, .name = "Read the OSDs",
     .desc = {"Act out of Laser and Powershield read the same as",
              "in Powershield Training; its Help explains both.",
              "They follow you, not the CPU."}},
    {.kind = OPTKIND_INFO, .name = "The CPU's Limits",
     .desc = {"The CPU powershields only from standing, so a laser",
              "that arrives while it lets go of its last shield",
              "gets through. Space your lasers out to rally."}},
};
static EventMenu help_menu = {.name = "Help", .option_num = countof(help_options), .options = help_options};

static EventMenu Menu_Characters = {
    .name = "Change Characters",
    .option_num = countof(FighterSwap_Options),
    .options = FighterSwap_Options,
    .row_hooks = &FighterSwap_RowHooks,
};

static EventOption Options_Main[] = {
    {.kind = OPTKIND_MENU, .name = "Change Characters", .menu = &Menu_Characters,
     .desc = {"Change your costume or the CPU: anyone but Ice", "Climbers or Yoshi. Restarts the match."}},
    {.kind = OPTKIND_STRING, .name = "Your Side", .value_num = countof(side_names), .values = side_names,
     .OnChange = ChangeSide,
     .desc = {"Which side of the stage you start on. The CPU starts", "on the other, and both go back to their spots.",
              "D-Pad left/right picks a side."}},
    {.kind = OPTKIND_TOGGLE, .name = "Event OSDs", .val = 1,
     .desc = {"Show Act out of Laser and Powershield side by side.",
              "Powershield (s): the number in parentheses counts",
              "from when regular shieldstun would have ended."}},
    {.kind = OPTKIND_TOGGLE, .name = "Strict Powershield OSD", .OnChange = ChangeStrict,
     .desc = {"Off: after a powershield, Act out of Laser's color",
              "follows (s), Lavender before regular shieldstun ends.",
              "On: its color counts from the powershield instead.",
              "Saved, and shared with Powershield Training."}},
    {.kind = OPTKIND_TOGGLE, .name = "Suppress Global OSDs",
     .desc = {"Hide global OSDs during this event only.", "Keeps the event's two OSDs independent."}},
    {.kind = OPTKIND_TOGGLE, .name = "Laser Recovery Cue", .val = 1, .OnChange = ChangeCue,
     .desc = {"Yellow for the final two hitstun / shieldstun frames.", "Green on recovery, including reflected lasers.",
              "Independent of global cues."}},
    /* Powershield Training's row: LineColorText's values (DrawBubble). */
    {.kind = OPTKIND_STRING, .name = "Powershield Bubble", .value_num = TM_TARGETS_LOW_LINE_COUNT,
     .values = LineColorText, .OnChange = ChangeBubble,
     .desc = {"Off, or a color for a dotted circle where a powershield",
              "would reflect if you pressed now, then the real one",
              "on its two frames. Defaults Gray.",
              "Saved, and shared with Powershield Training."}},
    {.kind = OPTKIND_MENU, .name = "Help", .menu = &help_menu,
     .desc = {"How the rally works and what the CPU can't do."}},
    {.kind = OPTKIND_FUNC, .name = "Exit", .OnSelect = Exit,
     .desc = {"Return to the Event Selection Screen."}},
};
static EventMenu Menu_Main = {
    .name = "Powershield Powershielded Laser",
    .option_num = countof(Options_Main),
    .options = Options_Main,
    .on_exit = Exit,
};
EventMenu *Event_Menu = &Menu_Main;

static RallyData *Data(void) { return event_vars->event_gobj->userdata; }

/* The shared powershield observer's calls, to the readouts. */
static void ClearTiming(void) { PSReadouts_Clear(&Data()->readouts, Options_Main[OPT_CUE].val); }
static void LaserContact(FighterData *ft, int kind, int frame, int reason, int damage) {
    PSReadouts_Contact(&Data()->readouts, ft, kind, frame, reason, damage, Options_Main[OPT_CUE].val);
}
static void LaserTiming(FighterData *ft, int phase, int next) {
    PSReadouts_Timing(&Data()->readouts, ft, phase, next, Options_Main[OPT_CUE].val);
}

/* Where the CPU's reflect bubble would be if it pressed now, and its radius.
 * The reflector is on the shield bone, whose translation the shield zeroes,
 * so it sits at that bone's parent (the body: standing, the bone itself is
 * down at the feet). Its radius is the reflector's size (PlCo's 0.75) times
 * the bone's scale: the shield's full size (a digital press at full shield
 * health) times the parent's scale (the model's). The pose the shield takes
 * shifts the body a little; offset, learned from the CPU's last reflector,
 * takes that out. */
static int ReflectBubble(FighterData *cpu, Vec2 *base, Vec2 *center, float *radius) {
    JOBJ *bone = PSBubble_ShieldBone(cpu);
    if (!bone) return 0;
    JOBJ *body = bone->parent ? bone->parent : bone;
    Vec3 at;
    JOBJ_GetWorldPosition(body, 0, &at);
    float scale = PSBubble_JointScale(body);
    RallyData *data = Data();
    *base = (Vec2){at.X, at.Y};
    *center = (Vec2){at.X + data->offset.X * cpu->facing_direction, at.Y + data->offset.Y};
    *radius = (*stc_ftcommon)->x2a8 * scale * cpu->attr.initial_shield_size;
    return 1;
}

/* Frames from this think until a reflectable shot that isn't the CPU's own
 * first touches a bubble of radius around center, or a large number for none.
 * The think (priority 3) runs after the shot's animation proc (1), which sets
 * its velocity, even on the frame it's fired: a fighter's animation proc
 * fires it, and its procs run that frame. Then its physics (4) moves it that
 * velocity, its hitbox update (11) places its hitboxes on it and the hit
 * check (13) follows. A placed hitbox (states 2 and 3) is where last frame
 * left it, and this frame's check sweeps it one velocity on (pos_prev to
 * pos), so frame k from now covers t in [k, k+1]. One not placed yet (state
 * 1, fired this frame) still holds an old shot's spots, and this frame's
 * check is the lone spot the physics moves the shot to: 0 if that touches,
 * and otherwise its path counts on from there, a frame later. So a laser
 * fired up close, or from on top of the CPU, is seen before it can hit. A
 * shot in hitlag doesn't move this frame, and is skipped. */
static float NextTouch(GOBJ *cpu_gobj, Vec2 center, float radius) {
    float best = 1e9f;
    for (GOBJ *item = (*stc_gobj_lookup)[MATCHPLINK_ITEM]; item; item = item->next) {
        ItemData *it = item->userdata;
        if (!it || it->fighter_gobj == cpu_gobj || it->is_hitlag) continue;
        float vx = it->self_vel.X, vy = it->self_vel.Y, speed2 = vx * vx + vy * vy;
        if (speed2 < .0001f) continue;
        for (unsigned i = 0; i < countof(it->hitbox); ++i) {
            itHit *hit = &it->hitbox[i];
            if (hit->active < HIT_NEW || hit->active > HIT_SWEEP || !hit->can_reflect) continue;
            int fresh = hit->active == HIT_NEW;
            Vec2 from = fresh ? (Vec2){it->pos.X + vx, it->pos.Y + vy} : (Vec2){hit->pos.X, hit->pos.Y};
            float reach = radius + (hit->x432 ? hit->size : hit->size * it->scale);
            float dx = from.X - center.X, dy = from.Y - center.Y;
            float toward = dx * vx + dy * vy, outside = dx * dx + dy * dy - reach * reach;
            float t = 0;
            if (outside > 0) {
                if (toward >= 0) continue;
                float disc = toward * toward - speed2 * outside;
                if (disc < 0) continue;
                t = (fresh ? 1 : 0) + (-toward - sqrtf(disc)) / speed2;
            }
            if (t < best) best = t;
        }
    }
    return best;
}

/* Powershield Bubble (Powershield Training's, powershield_bubble.h): a dotted
 * circle around your reflector, where it would be if you pressed now and then
 * the live one, in the row's color, behind you and your shield
 * (PS_BUBBLE_GX_LINK, as powershield.c's DrawBubble). */
static void DrawBubble(GOBJ *gobj, int pass) {
    int value = Options_Main[OPT_BUBBLE].val;
    GOBJ *you = Fighter_GetGObj(0);
    Vec3 at;
    float radius;
    if (pass != PS_BUBBLE_GX_PASS || value <= 0 || value >= TM_TARGETS_LOW_LINE_COUNT || !you ||
        !PSBubble_Circle(you->userdata, &at, &radius)) return;
    int dots = PSBubble_Dots(radius);
    event_vars->GFX_Start(dots * 2, (GFX_Params){.shape = GX_LINES, .size = PEAK_LINE_WIDTH, .no_depth = true});
    PSBubble_Emit(at, radius, dots, ShadedColor(value - 1, SHADE_BASE));
}

/* R for the CPU, as the game would read a digital press with no analog:
 * the raw input for next frame's decode and this frame's processed input.
 * A fresh press also starts the trigger timers the powershield checks and
 * runs Wait's IASA, which enters GuardReflect now. */
static void HoldR(FighterData *cpu, int fresh) {
    cpu->cpu.held = PAD_TRIGGER_R;
    unsigned processed = PAD_TRIGGER_R | PAD_LR_ANY;
    cpu->input.down = fresh ? processed & ~cpu->input.held : 0;
    cpu->input.held = processed;
    if (!fresh) return;
    cpu->input.timer_trigger_analog = cpu->input.timer_trigger_digital = 0;
    if (cpu->cb.IASA) cpu->cb.IASA(cpu->fighter);
}

/* The CPU's reflector from its last press, if that frame's hit check placed
 * it: how far it sat from the base the press aimed by. */
static void Learn(RallyData *data, FighterData *cpu) {
    if (!data->learn) return;
    data->learn = 0;
    if (cpu->state_id != ASID_GUARDREFLECT || !cpu->reflect_bubble.is_checked) return;
    float dx = (cpu->reflect_bubble.pos.X - data->press_base.X) * cpu->facing_direction;
    float dy = cpu->reflect_bubble.pos.Y - data->press_base.Y;
    if (fabs(dx) < LEARN_LIMIT && fabs(dy) < LEARN_LIMIT) data->offset = (Vec2){dx, dy};
}

static void ThinkCPU(RallyData *data, GOBJ *cpu_gobj) {
    FighterData *cpu = cpu_gobj->userdata;
    Fighter_ZeroCPUInputs(cpu);
    cpu->cpu.ai = 15;
    cpu->flags.no_reaction_always = 1;
    cpu->flags.nudge_disable = 1;
    cpu->grab.vuln = 0x1FF;
    cpu->shield.health = 60;
    if (cpu->flags.dead || cpu->flags.sleep) { data->hold = data->learn = 0; return; }
    Learn(data, cpu);
    if (data->hold > 0) {
        if (--data->hold > 0) HoldR(cpu, 0);
        return;
    }
    if (cpu->state_id != ASID_WAIT || cpu->flags.hitlag || cpu->flags.freeze || cpu->dmg.hitlag_frames > 0) return;
    Vec2 base, center;
    float radius;
    if (!ReflectBubble(cpu, &base, &center, &radius) || NextTouch(cpu_gobj, center, radius) >= PRESS_AT) return;
    HoldR(cpu, 1);
    data->hold = HOLD_THINKS;
    data->learn = cpu->state_id == ASID_GUARDREFLECT;
    data->press_base = base;
}

static void Place(GOBJ *fighter, float x, int facing) {
    FighterData *ft = fighter->userdata;
    Vec3 ground;
    int line;
    GroundPoint(x, &ground, &line);
    /* Rebirth also clears a KO. */
    Fighter_EnterSleep(fighter, 0);
    Fighter_EnterRebirth(fighter);
    GroundAt(fighter, ground, line);
    ft->facing_direction = ft->facing_direction_prev = facing;
    Fighter_EnterWait(fighter);
    Fighter_UpdateCameraBox(fighter);
    CmSubject *subject = ft->camera_subject;
    subject->boundtop_curr = subject->boundtop_proj;
    subject->boundbottom_curr = subject->boundbottom_proj;
    subject->boundleft_curr = subject->boundleft_proj;
    subject->boundright_curr = subject->boundright_proj;
}
/* You on Your Side facing in, the CPU across from you facing you. */
static void PlaceFighters(void) {
    RallyData *data = Data();
    float left, right;
    GroundEdges(&left, &right);
    float you = Options_Main[OPT_SIDE].val == SIDE_RIGHT ? START_X * (right / FD_EDGE) : -START_X * (-left / FD_EDGE);
    float cpu = you < 0 ? START_X * (right / FD_EDGE) : -START_X * (-left / FD_EDGE);
    Place(Fighter_GetGObj(0), you, you < 0 ? 1 : -1);
    Place(Fighter_GetGObj(1), cpu, cpu < 0 ? 1 : -1);
    Match_CorrectCamera();
    data->placed = 1;
    data->hold = data->learn = 0;
    ClearTiming();
}

void Event_Init(GOBJ *event) {
    RallyData *data = event->userdata;
    EventDesc *desc = data->desc;
    memset(data, 0, sizeof(*data));
    data->desc = desc;
    restarting = 0;
    Options_Main[OPT_STRICT].val = Options_Main[OPT_STRICT].val_prev = PSReadouts_Strict();
    unsigned bubble = TM_GetSetting(TM_SETTING_POWERSHIELD, TM_PS_BUBBLE);
    Options_Main[OPT_BUBBLE].val = Options_Main[OPT_BUBBLE].val_prev = bubble < TM_TARGETS_LOW_LINE_COUNT ? bubble : TM_PS_BUBBLE_DEFAULT;
    Menu_Main.cursor = Menu_Main.scroll = help_menu.cursor = help_menu.scroll = 0;
    Menu_Characters.cursor = Menu_Characters.scroll = 0;
    FighterSwap_Restrict(0, player_kinds, countof(player_kinds));
    FighterSwap_Restrict(1, cpu_kinds, countof(cpu_kinds));
    FighterSwap_Init();
    FighterSwap_Options[0].desc[2] = "Falco only. X/Y: costume color. A: restart the match.";
    FighterSwap_Options[1].desc[2] = "Left/Right: character. X/Y: costume color. A: restart the match.";
    event_vars->set_osd_suppression(&Options_Main[OPT_SUPPRESS].val);
    event_vars->set_powershield_observer(LaserContact, LaserTiming, ClearTiming);
    ClearTiming();
    PSReadouts_Create(&data->readouts, "Act out of Laser");
    GObj_AddGXLink(GObj_Create(0, 7, 0), DrawBubble, PS_BUBBLE_GX_LINK, 255);
}
void Event_Think(GOBJ *event) {
    if (restarting || Pause_CheckStatus(1) == 2) return;
    RallyData *data = event->userdata;
    GOBJ *human = Fighter_GetGObj(0), *cpu = Fighter_GetGObj(1);
    if (!human || !cpu) return;
    FighterData *hmn = human->userdata, *ft = cpu->userdata;
    if (!data->placed || hmn->flags.dead || ft->flags.dead) PlaceFighters();
    /* D-pad left or right puts you on that side, as Your Side does, and
     * both go back to their spots even if it's the side you're on. */
    int down = hmn->input.down;
    if (down & (HSD_BUTTON_DPAD_LEFT | HSD_BUTTON_DPAD_RIGHT)) {
        Options_Main[OPT_SIDE].val = Options_Main[OPT_SIDE].val_prev =
            down & HSD_BUTTON_DPAD_LEFT ? SIDE_LEFT : SIDE_RIGHT;
        PlaceFighters();
    }
    hmn->shield.health = 60;
    ThinkCPU(data, cpu);
}
void Event_Update(void) {
    int paused = ((MenuData *)event_vars->menu_gobj->userdata)->mode == MenuMode_Paused;
    PSReadouts_Update(&Data()->readouts, paused || !Options_Main[OPT_OSDS].val, 0, Options_Main[OPT_STRICT].val);
}
static void ChangeSide(GOBJ *menu, int value) { if (Data()->placed) PlaceFighters(); }
static void ChangeCue(GOBJ *menu, int value) { PSReadouts_ApplyCue(&Data()->readouts, value); }
/* Strict Powershield OSD, saved in the global flags word and shared with Powershield Training. */
static void ChangeStrict(GOBJ *menu, int value) { PSReadouts_SetStrict(value); }
/* Powershield Bubble, Powershield Training's saved row, so it's shared. */
static void ChangeBubble(GOBJ *menu, int value) { TM_SetSetting(TM_SETTING_POWERSHIELD, TM_PS_BUBBLE, value); }

/* Restarting for other fighters: let go of what Exit lets go of. */
static void Detach(void) {
    restarting = 1;
    event_vars->set_powershield_observer(0, 0, 0);
    event_vars->set_osd_suppression(0);
    GOBJ *player = Fighter_GetGObj(0);
    if (player) event_vars->set_timing_overlay(player, 0);
}
static void FighterSwap_BeforeRestart(void) { Detach(); }
static void Exit(GOBJ *menu) {
    Detach();
    Memcard_SaveIfChanged();
    stc_match->state = 3;
    Match_EndVS();
}
