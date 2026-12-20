#include "../MexTK/mex.h"
#include "events.h"

enum Action {
    Action_None,
    Action_Wait,
    Action_Jab1,
    Action_Jab2,
    Action_Jab3,
    Action_Hitlag,

    Action_Count
};

static GXColor action_colors[Action_Count] = {
    {40, 40, 40, 180},  // dark gray - none
    {80, 80, 80, 180},  // light gray - wait
    {90, 90, 255, 180}, // blue - jab
    {160, 160, 255, 180}, // blue - jab
    {210, 210, 255, 180}, // blue - jab
    {200, 120, 100, 180}, // red
};

static char *action_names[] = {
    "None",
    "Wait",
    "Jab 1",
    "Jab 2",
    "Jab 3",
    "Hitlag",
};

static u8 action_log[35];
typedef struct { u8 a, b; } Range;
static Range a_held_ranges[20];
static u32 action_log_cur = countof(action_log); // start with log disabled
static u32 a_held_range_cur = 0;
static GOBJ *barrel;

void Exit(GOBJ *menu) {
    stc_match->state = 3;
    Match_EndVS();
}

enum options_main {
    OPT_BARREL,
    OPT_EXIT,

    OPT_COUNT
};

static EventOption Options_Main[OPT_COUNT] = {
    {
        .kind = OPTKIND_INFO,
        .name = "Guide",
        .desc = {
            "To gentleman, release A during",
            "hitlag of either Jab 1 or Jab 2,",
            "then hold A for all of Jab 3.",
        },
    },
    {
        .kind = OPTKIND_FUNC,
        .name = "Exit",
        .desc = { "Return to the Event Select Screen." },
        .OnSelect = Exit,
    },
};

static EventMenu Menu_Main = {
    .name = "Gentleman Training",
    .option_num = countof(Options_Main),
    .options = Options_Main,
};

EventMenu *Event_Menu = &Menu_Main;

void GX(GOBJ *gobj, int pass) {
    // action log gx
    if (pass == 2) {
        Rect bar = event_vars->HUD_DrawActionLogBar(
            action_log,
            action_colors,
            countof(action_log)
        );
        
        Rect rects[countof(a_held_ranges)];
        GXColor rect_colours[countof(a_held_ranges)];
        for (u8 i = 0; i < a_held_range_cur; ++i) {
            float w = bar.w / (float)countof(action_log);
            
            Range r = a_held_ranges[i];
            float x0 = bar.x + w*(float)r.a;
            float x1 = bar.x + w*(float)r.b + w;
            const float height = 0.3f;
            rects[i] = (Rect) { .x = x0, .w = x1-x0, .y = bar.y - height, .h = height };

            enum {
                Red, Green
            };
            
            int color = Red;
            if (i < 2) {
                // jab1 / jab2
                if (action_log[r.b] == Action_Hitlag && action_log[r.b+1] == Action_Hitlag)
                    color = Green;
            }
            else if (i == 2) {
                if ((u32)r.b + 1 == action_log_cur)
                    color = Green;
            }
            
            static GXColor colors[2] = {
                {255, 120, 120, 255}, // red
                {40, 180, 30, 255}, // green
            };
            rect_colours[i] = colors[color];
        } 
        event_vars->HUD_DrawRects(rects, rect_colours, a_held_range_cur);

        // skip none and wait states
        event_vars->HUD_DrawActionLogKey(
            &action_names[2],
            &action_colors[2],
            countof(action_names) - 2
        );
    }
}

int Barrel_OnTakeDamage(GOBJ *_) {
    // GOBJ *ft = Fighter_GetGObj(0);
    // FighterData *ft_data = ft->userdata;
    // int state = ft_data->state_id;
    
    // if (ASID_FLOATATTACKN <= state && state <= ASID_FLOATATTACKD) {
    //     ItemData *data = barrel->userdata;
    //     Effect_SpawnSync(1063, barrel, &data->pos);
    // }
    return false;
}

void Barrel_OnDestroy(GOBJ *_) {} // TODO remove ?

void Event_Init(GOBJ *menu) {
    GOBJ *gobj = GObj_Create(0, 0, 0);
    GObj_AddGXLink(gobj, GX, 5, 0);
    
    // barrel
    SpawnItem spawn = {
        .it_kind = ITEM_BARREL,
        .facing_direction = 1,
        .is_raycast_below = 1,
    };
    barrel = Item_CreateItem2(&spawn);
}

void Event_Think(GOBJ *menu) {
    GOBJ *ft = Fighter_GetGObj(0);
    FighterData *ft_data = ft->userdata;

    // barrel ------------------------------------------------------------
    {
        // Some internal functions adjust these in think functions,
        // so we need to set it every frame.
        ItemData *data = barrel->userdata;
        data->it_func->OnTakeDamage = Barrel_OnTakeDamage;
        data->it_func->OnDestroy = Barrel_OnDestroy;
        data->can_hold = false;
    }
    
    // action log --------------------------------------------------------------
    {
        int state = ft_data->state_id;

        // determine current action
        int cur_action;
        bool reset = false;
        if (ft_data->flags.hitlag) {
            cur_action = Action_Hitlag;
        } else if (state == ASID_ATTACK11) {
            cur_action = Action_Jab1;
            if (ft_data->TM.state_frame == 1)
                reset = true;
        } else if (state == ASID_ATTACK12) {
            cur_action = Action_Jab2;
        } else if (state == ASID_ATTACK13) {
            cur_action = Action_Jab3;
        } else {
            cur_action = Action_Wait;
        }

        if (reset) {
            memset(action_log, Action_None, sizeof(action_log));
            action_log_cur = 0;
            a_held_range_cur = 0;
        }

        if (action_log_cur < countof(action_log)) {
            HSD_Pad *pad = PadGetEngine(ft_data->pad_index);
            if (pad->held & PAD_BUTTON_A) {
                if (action_log_cur == 0 || a_held_ranges[a_held_range_cur-1].b != action_log_cur-1) {
                    // new A press
                    a_held_ranges[a_held_range_cur++] = (Range){ action_log_cur, action_log_cur };
                }
                else {
                    // increment old A press
                    a_held_ranges[a_held_range_cur-1].b = action_log_cur;
                }
            }

            action_log[action_log_cur++] = cur_action;
        }
    }
}

