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
    {250, 120, 30, 180}, // red
};

static char *action_names[] = {
    "None",
    "Wait",
    "Jab 1",
    "Jab 2",
    "Jab 3",
    "Hitlag",
};

static u8 action_log[64] = {0};
typedef struct { u8 a, b; u16 release_state; } APress;
static APress a_presses[30];
static u32 action_log_cur = countof(action_log); // start with log disabled
static u32 a_press_cur = 0;
static GOBJ *barrel;

void Exit(GOBJ *menu) {
    stc_match->state = 3;
    Match_EndVS();
}

enum options_main {
    OPT_GUIDE,
    OPT_GUIDE2,
    OPT_OVERLAY,
    OPT_EXIT,

    OPT_COUNT
};

static EventOption Options_Main[OPT_COUNT] = {
    {
        .kind = OPTKIND_INFO,
        .name = "READ: Guide",
        .desc = {
            "To gentleman, release A during hitlag of either",
            "Jab 1 or Jab 2, then hold A for all of Jab 3.",
            "Aim to release in hitlag for both Jab 1 and 2.",
        },
    },
    {
        .kind = OPTKIND_INFO,
        .name = "Other Methods",
        .desc = {
            "There are other (worse) methods to gentleman:",
            "1. Wait for Jab 1 or 2 to end before continuing.",
            "That method is slow but doesn't require hitting.",
            "2. Release A in Jab3 hitlag instead of holding A.",
        },
    },
    {
        .kind = OPTKIND_TOGGLE,
        .val = true,
        .name = "Late Jab Overlay",
        .desc = {
            "Become green when you can act out of Jabs.",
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
            countof(action_log),
            0.6f
        );

        Rect rects[countof(a_presses)];
        GXColor rect_colours[countof(a_presses)];
        for (u8 i = 0; i < a_press_cur; ++i) {
            float w = bar.w / (float)countof(action_log);

            APress r = a_presses[i];
            float x0 = bar.x + w*(float)r.a;
            float x1 = bar.x + w*(float)r.b;

            if (x0 > bar.x + bar.w) continue;
            if (x1 > bar.x + bar.w) x1 = bar.x + bar.w;

            const float height = 0.3f;
            rects[i] = (Rect) { .x = x0, .w = x1-x0, .y = bar.y - height, .h = height };

            enum {
                Red, Green
            };
            
            int color = Red;
            if (i < 3) {
                // jab1/jab2/jab3 released during hitlag
                if (action_log[r.b] == Action_Hitlag && action_log[r.b-1] == Action_Hitlag)
                    color = Green;
            }
            if (i == 2) {
                // jab3 held til end
                if (r.release_state < ASID_ATTACK13 || ASID_ATTACK100START < r.release_state)
                    color = Green;
            }

            static GXColor colors[2] = {
                {255, 120, 120, 255}, // red
                {40, 180, 30, 255}, // green
            };
            rect_colours[i] = colors[color];
        } 
        event_vars->HUD_DrawRects(rects, rect_colours, a_press_cur);

        // skip none and wait states
        event_vars->HUD_DrawActionLogKey(
            &action_names[2],
            &action_colors[2],
            countof(action_names) - 2
        );
    }
}

int Barrel_OnTakeDamage(GOBJ *_) {
    return false;
}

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

    // overlays --------------------------------------------------------------

    memset(&ft_data->color[1], 0, sizeof(ColorOverlay));
    memset(&ft_data->color[0], 0, sizeof(ColorOverlay));
    if (Options_Main[OPT_OVERLAY].val) {
        int state = ft_data->state_id;
        int state_frame = ft_data->state.frame;
        
        bool overlay = false;
        overlay |= state == ASID_ATTACK11 && state_frame > 8;
        overlay |= state == ASID_ATTACK12 && state_frame > 8;
        overlay |= state == ASID_ATTACK13 && state_frame > 22;
    
        if (overlay) {
            ft_data->color[1].hex = (GXColor){100, 240, 100, 180};
            ft_data->color[1].color_enable = 1;
        }
    }

    // barrel ------------------------------------------------------------
    {
        // Some internal functions adjust these in think functions,
        // so we need to set it every frame.
        ItemData *data = barrel->userdata;
        data->it_func->OnTakeDamage = Barrel_OnTakeDamage;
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
            if (ft_data->TM.state_frame == 0)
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
            memset(a_presses, 0, sizeof(a_presses));
            action_log_cur = 0;
            a_press_cur = 0;
        }

        if (a_press_cur < countof(a_presses)) {
            HSD_Pad *pad = PadGetEngine(ft_data->pad_index);
            if (pad->down & PAD_BUTTON_A) {
                a_presses[a_press_cur++].a = action_log_cur;
            }
            if (pad->held & PAD_BUTTON_A) {
                a_presses[a_press_cur-1].b = action_log_cur;
            }
            else if (pad->heldPrev & PAD_BUTTON_A) {
                a_presses[a_press_cur-1].b = action_log_cur;
                a_presses[a_press_cur-1].release_state = state;
            }
        }

        if (action_log_cur < countof(action_log))
            action_log[action_log_cur] = cur_action;

        action_log_cur++;
    }
}

