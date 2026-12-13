#include "events.h"
#include "stage_points.h"
#include "passing_common.h"

/* Passing Practice Co-op (Doubles page, T11): you and a second human on one team pass
 * the enemy CPU between you. It hangs in the air until one of you hits it, and
 * from then on each hit by the player who didn't touch it last is a pass for
 * the team and for that player, however many times the other hit it first.
 *
 * The volley is over when the enemy lands, catches the ledge (a fighter on the
 * ledge is airborne), goes 8 seconds untouched, falls 40 under the stage once
 * its hitstun is over, or, with Reset If Hitstun Ends on, can act in the air
 * again. A KO before then is a kill for whoever touched it last: one that comes
 * later, like a fall from under the stage after the volley is over, isn't.
 *
 * The VS character select picks the three fighters and their teams. Its CSS
 * (coop_passing_css.c) keeps the humans on one team and the CPU on another,
 * and TwoVsOne_PrepareMatch in events.c makes the match the same way. P1 and
 * P2 are the two humans in port order, and the menu and the HUD name them by
 * their ports. The enemy floats and escapes as in Passing Practice CPU Partner
 * (passing_common.h), and this event shares its Enemy Percent, Percent Mode,
 * Reset If Hitstun Ends and Distance. Friendly Fire is the match's own rule
 * (Match_CheckIfFriendlyFire reads it on every hit), which EventInit turns on
 * for every event. */

#define RESULT_FRAMES 45        // A finished volley's count stays up this long.
#define TOUCH_TIMEOUT (8 * 60)  // A volley nobody touches for this long is over.
#define FALL_LIMIT 40.f         // Out of hitstun this far under the stage, the volley is over.
#define EDGE_MARGIN 10.f        // Starting spots stay this far in from the ledges.
#define NEAR_SPOT 9.f           // Near a player: this far in front of them, toward the other.

void Exit(GOBJ *menu);

enum menu_options {
    OPT_PERCENT, OPT_MODE, OPT_HITSTUN, OPT_DISTANCE, // Passing Practice CPU Partner's saved rows.
    OPT_SIDE, OPT_P1_FACING, OPT_P2_FACING, OPT_SPOT, OPT_HEIGHT, OPT_FRIENDLY_FIRE, // This event's own.
    OPT_SAVED,
};
#define OWN_FIRST OPT_SIDE
// Each of Passing Practice CPU Partner's rows that this menu shows, by its preference ID.
static const u8 Passing_Rows[OWN_FIRST] = {TM_PASS_PERCENT, TM_PASS_MODE, TM_PASS_HITSTUN, TM_PASS_DISTANCE};

/* The menu and the HUD name the players by their ports: P1 and P2 until the
 * match has them. The digit is each label's last character, or its second for
 * the row names. */
static char Name_Side[] = "P1 Side", Name_P1_Facing[] = "P1 Facing", Name_P2_Facing[] = "P2 Facing";
static char Spot_Near1[] = "Near P1", Spot_Toward1[] = "Toward P1", Spot_Toward2[] = "Toward P2", Spot_Near2[] = "Near P2";
static const char *Values_Spot[] = {Spot_Near1, Spot_Toward1, "Middle", Spot_Toward2, Spot_Near2};
enum spot { SPOT_NEAR1, SPOT_TOWARD1, SPOT_MIDDLE, SPOT_TOWARD2, SPOT_NEAR2 };
static const char *Values_Height[] = {"Low", "Medium", "High", "Very High"};
static const float Heights[] = {14, 22, 32, 45}; // The enemy's body over the ground under it.

typedef char coop_saved_rows[(OPT_FRIENDLY_FIRE - OWN_FIRST + 1 == TM_COOP_PREF_COUNT &&
    OPT_SIDE - OWN_FIRST == TM_COOP_SIDE && OPT_P1_FACING - OWN_FIRST == TM_COOP_P1_FACING &&
    OPT_P2_FACING - OWN_FIRST == TM_COOP_P2_FACING && OPT_SPOT - OWN_FIRST == TM_COOP_SPOT &&
    OPT_HEIGHT - OWN_FIRST == TM_COOP_HEIGHT && OPT_FRIENDLY_FIRE - OWN_FIRST == TM_COOP_FRIENDLY_FIRE &&
    countof(Values_Side) == TM_COOP_SIDE_COUNT && countof(Values_Facing) == TM_COOP_FACING_COUNT &&
    countof(Values_Spot) == TM_COOP_SPOT_COUNT && SPOT_MIDDLE == TM_COOP_DEFAULT_SPOT &&
    countof(Values_Height) == TM_COOP_HEIGHT_COUNT && countof(Heights) == TM_COOP_HEIGHT_COUNT &&
    countof(Values_OnOff) == TM_COOP_FRIENDLY_FIRE_COUNT &&
    countof(Values_Percent) == TM_PASS_PERCENT_COUNT && countof(Values_Mode) == TM_PASS_MODE_COUNT &&
    countof(Values_OnOff) == TM_PASS_HITSTUN_COUNT && countof(Values_Distance) == TM_PASS_DISTANCE_COUNT) ? 1 : -1];
typedef char coop_friendly_fire_bit[__builtin_offsetof(Match, match) == 0x24C8 ? 1 : -1];
static void ChangeSetting(GOBJ *menu, int value);

static EventOption Options_Main[] = {
    {
        .kind = OPTKIND_STRING,
        .name = "Enemy Percent",
        .values = Values_Percent,
        .value_num = countof(Values_Percent),
        .val = TM_PASS_DEFAULT_PERCENT,
        .val_prev = TM_PASS_DEFAULT_PERCENT,
        .OnChange = ChangeSetting,
        .desc = {"The enemy's percent at the start of each volley.",
                 "Higher percents fly farther, and changing it",
                 "starts a new volley.",
                 "Shared with Passing Practice CPU Partner."},
    },
    {
        .kind = OPTKIND_STRING,
        .name = "Percent Mode",
        .values = Values_Mode,
        .value_num = countof(Values_Mode),
        .OnChange = ChangeSetting,
        .desc = {"Frozen %: every hit puts the enemy back at Enemy",
                 "Percent. Rising %: hits add up, so passes fly",
                 "farther and kills come. Each has its own Session",
                 "Best. Shared with Passing Practice CPU Partner."},
    },
    {
        .kind = OPTKIND_STRING,
        .name = "Reset If Hitstun Ends",
        .values = Values_OnOff,
        .value_num = countof(Values_OnOff),
        .OnChange = ChangeSetting,
        .desc = {"On: if the enemy's hitstun runs out before the",
                 "next hit, it jumps away and the volley is over,",
                 "as in a match. Off: it never acts.",
                 "Shared with Passing Practice CPU Partner."},
    },
    {
        .kind = OPTKIND_STRING,
        .name = "Distance",
        .values = Values_Distance,
        .value_num = countof(Values_Distance),
        .val = TM_PASS_DEFAULT_DISTANCE,
        .val_prev = TM_PASS_DEFAULT_DISTANCE,
        .OnChange = ChangeSetting,
        .desc = {"How far apart you two start: 20, 30, 42, 55 or",
                 "70 units. Final Destination is 171 wide.",
                 "Shared with Passing Practice CPU Partner."},
    },
    {
        .kind = OPTKIND_STRING,
        .name = Name_Side,
        .values = Values_Side,
        .value_num = countof(Values_Side),
        .OnChange = ChangeSetting,
        .desc = {"Which side the lower port starts on. The other",
                 "player takes the other side. Random picks again",
                 "each volley. D-Pad left/right on either controller",
                 "puts that player on that side and restarts."},
    },
    {
        .kind = OPTKIND_STRING,
        .name = Name_P1_Facing,
        .values = Values_Facing,
        .value_num = countof(Values_Facing),
        .OnChange = ChangeSetting,
        .desc = {"Whether the lower port starts facing the other",
                 "player, or facing away, as for a back air.",
                 "D-Pad down on their controller flips it and",
                 "restarts."},
    },
    {
        .kind = OPTKIND_STRING,
        .name = Name_P2_Facing,
        .values = Values_Facing,
        .value_num = countof(Values_Facing),
        .OnChange = ChangeSetting,
        .desc = {"Whether the higher port starts facing the other",
                 "player, or facing away, as for a back air.",
                 "D-Pad down on their controller flips it and",
                 "restarts."},
    },
    {
        .kind = OPTKIND_STRING,
        .name = "Enemy Spot",
        .values = Values_Spot,
        .value_num = countof(Values_Spot),
        .val = TM_COOP_DEFAULT_SPOT,
        .val_prev = TM_COOP_DEFAULT_SPOT,
        .OnChange = ChangeSetting,
        .desc = {"Where the enemy hangs until one of you hits it:",
                 "just in front of a player, partway to the",
                 "middle, or in the middle between you."},
    },
    {
        .kind = OPTKIND_STRING,
        .name = "Enemy Height",
        .values = Values_Height,
        .value_num = countof(Values_Height),
        .OnChange = ChangeSetting,
        .desc = {"How high the enemy hangs: 14, 22, 32 or 45 units",
                 "over the ground. Low is about a short hop",
                 "aerial's height."},
    },
    {
        .kind = OPTKIND_STRING,
        .name = "Friendly Fire",
        .values = Values_OnOff,
        .value_num = countof(Values_OnOff),
        .val = TM_COOP_DEFAULT_FRIENDLY_FIRE,
        .val_prev = TM_COOP_DEFAULT_FRIENDLY_FIRE,
        .OnChange = ChangeSetting,
        .desc = {"On: your attacks hit each other, as in a doubles",
                 "match. Off: they pass through each other."},
    },
    {
        .kind = OPTKIND_INFO,
        .name = "Help",
        .desc = {"The enemy hangs until one of you hits it. Passes",
                 "counts the hits that take it from your partner.",
                 "A KO is a kill for whoever touched it last.",
                 "Either D-Pad picks that player's side and facing."},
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
    .name = "Passing Practice Co-op (Beta)",
    .option_num = countof(Options_Main),
    .options = Options_Main,
};
EventMenu *Event_Menu = &Menu_Main;

static bool restart_pending;

static void SaveRow(int row) {
    if (row < OWN_FIRST) TM_SetSetting(TM_SETTING_PASSING, Passing_Rows[row], Options_Main[row].val);
    else TM_SetSetting(TM_SETTING_COOP_PASSING, row - OWN_FIRST, Options_Main[row].val);
}
static void LoadRow(int row) {
    int value = row < OWN_FIRST ? TM_GetSetting(TM_SETTING_PASSING, Passing_Rows[row])
                                : TM_GetSetting(TM_SETTING_COOP_PASSING, row - OWN_FIRST);
    Options_Main[row].val = Options_Main[row].val_prev = value;
}
static void ApplyFriendlyFire(void) { stc_match->match.unk2 = Options_Main[OPT_FRIENDLY_FIRE].val; }

// The menu is saved to the memory card as it changes. The menu runs paused,
// so the new volley starts on the next frame.
static void ChangeSetting(GOBJ *menu, int value) {
    for (int row = 0; row < OPT_SAVED; row++) SaveRow(row);
    ApplyFriendlyFire();
    restart_pending = true;
}
static void LoadSettings(void) {
    for (int row = 0; row < OPT_SAVED; row++) LoadRow(row);
}
static float BasePercent(void) { return Options_Main[OPT_PERCENT].val * 10; }

// Players ------------------------------------------------------------------

// The two humans' ports, in port order, and the enemy's; -1 when missing.
static int players[2] = {-1, -1}, enemy_ply = -1;
static bool roles_found;

static void LabelPorts(void) {
    for (int i = 0; i < 2; i++) {
        char digit = '1' + (players[i] >= 0 ? players[i] : i);
        char *row = i ? Name_P2_Facing : Name_P1_Facing;
        row[1] = digit;
        if (!i) Name_Side[1] = digit;
        char *near_label = i ? Spot_Near2 : Spot_Near1, *toward_label = i ? Spot_Toward2 : Spot_Toward1;
        near_label[sizeof(Spot_Near1) - 2] = toward_label[sizeof(Spot_Toward1) - 2] = digit;
    }
}

static void FindRoles(void) {
    roles_found = true;
    players[0] = players[1] = enemy_ply = -1;
    for (int i = 0; i < 6; i++) {
        Playerblock *player = Fighter_GetPlayerblock(i);
        if (!player->state || !Fighter_GetGObj(i)) continue;
        if (player->p_kind == PKIND_HMN) {
            if (players[0] < 0) players[0] = i;
            else if (players[1] < 0) players[1] = i;
        } else if (player->p_kind == PKIND_CPU && enemy_ply < 0) {
            enemy_ply = i;
        }
    }
    LabelPorts();
}
static bool RolesReady(void) { return players[0] >= 0 && players[1] >= 0 && enemy_ply >= 0; }
static int PlayerOf(int ply) { return ply == players[0] ? 0 : ply == players[1] ? 1 : -1; }

// Where everyone starts this volley.
static struct layout {
    Vec3 spot[2];    // Each player's ground spot.
    int line[2];
    int toward;      // From the second player toward the first: -1 or 1.
    int facing[2];   // Each player's: toward the other, or away.
    float floor;     // The main stage's lowest ground under you two.
    Vec2 enemy;      // Where the enemy's body hangs.
} layout;

static void ChooseLayout(void) {
    float left, right;
    GroundEdges(&left, &right);
    int side = Options_Main[OPT_SIDE].val;
    if (side == SIDE_RANDOM) side = HSD_Randi(2) ? SIDE_RIGHT : SIDE_LEFT;
    layout.toward = side == SIDE_RIGHT ? 1 : -1;
    float half = Distances[Options_Main[OPT_DISTANCE].val] * .5f;
    float mid = (left + right) * .5f;
    float room = (right - left) * .5f - EDGE_MARGIN;
    if (half > room) half = room > 1 ? room : 1;
    GroundPoint(mid + layout.toward * half, &layout.spot[0], &layout.line[0]);
    GroundPoint(mid - layout.toward * half, &layout.spot[1], &layout.line[1]);
    layout.facing[0] = Options_Main[OPT_P1_FACING].val == FACING_AWAY ? layout.toward : -layout.toward;
    layout.facing[1] = Options_Main[OPT_P2_FACING].val == FACING_AWAY ? -layout.toward : layout.toward;
    layout.floor = layout.spot[0].Y < layout.spot[1].Y ? layout.spot[0].Y : layout.spot[1].Y;

    // In front of a player, halfway from there to the middle, or the middle.
    float x0 = layout.spot[0].X, x1 = layout.spot[1].X, middle = (x0 + x1) * .5f;
    float reach = fabs(x1 - x0) * .5f;
    if (reach > NEAR_SPOT) reach = NEAR_SPOT;
    float dir = x1 >= x0 ? 1 : -1; // From the first player toward the second.
    float near0 = x0 + dir * reach, near1 = x1 - dir * reach, x;
    switch (Options_Main[OPT_SPOT].val) {
        case SPOT_NEAR1: x = near0; break;
        case SPOT_TOWARD1: x = (near0 + middle) * .5f; break;
        case SPOT_TOWARD2: x = (near1 + middle) * .5f; break;
        case SPOT_NEAR2: x = near1; break;
        default: x = middle; break;
    }
    Vec3 ground;
    int line;
    GroundPoint(x, &ground, &line);
    layout.enemy = (Vec2){x, ground.Y + Heights[Options_Main[OPT_HEIGHT].val]};
}

// The volley ---------------------------------------------------------------

enum phase {
    PHASE_SERVE,    // The enemy hangs until one of you hits it.
    PHASE_VOLLEY,   // The enemy is in play.
    PHASE_RESULT,   // Over: the count stays up, then a new volley.
};
static int phase = PHASE_SERVE, phase_timer;
static int frame; // Frames this event has run, for the escape's jump.

static struct volley {
    int passes;        // The team's passes this volley.
    int last;          // The player who touched the enemy last: 0, 1, or -1 for nobody.
    int since_touch;
    float enemy_pct;   // The enemy's percent last frame.
    bool new_best, killed;
} volley;

/* Session-only: this .dat reloads with each match, which clears them. The
 * best is kept per Percent Mode, as in Passing Practice CPU Partner; the kills and each
 * player's counts are for the whole session. */
static struct record { int best; bool played; } records[MODE_COUNT];
static struct tally { int passes, kills; } tally[2];
static int team_kills;

static void EndVolley(bool kill) {
    struct record *record = &records[Options_Main[OPT_MODE].val];
    volley.new_best = volley.passes > record->best || (!record->played && volley.passes > 0);
    if (volley.passes > record->best) record->best = volley.passes;
    record->played = true;
    volley.killed = kill && volley.last >= 0;
    if (volley.killed) {
        team_kills++;
        tally[volley.last].kills++;
    }
    if (volley.new_best) SFX_Play(303);
    phase = PHASE_RESULT;
    phase_timer = 0;
}

/* New damage on the enemy since last frame. The game sets the victim's
 * source_ply to whoever hit it (ftColl_8007861C). */
static void TrackHits(FighterData *enemy) {
    float percent = enemy->dmg.percent;
    if (percent > volley.enemy_pct) {
        int who = PlayerOf(enemy->dmg.source_ply);
        if (who >= 0 && phase != PHASE_RESULT) {
            if (volley.last >= 0 && volley.last != who) {
                volley.passes++;
                tally[who].passes++;
            }
            volley.last = who;
        }
        volley.since_touch = 0;
        if (phase == PHASE_SERVE) {
            phase = PHASE_VOLLEY;
            phase_timer = 0;
        }
        if (Options_Main[OPT_MODE].val == MODE_FROZEN) {
            percent = BasePercent();
            SetPercent(enemy_ply, percent);
        }
    }
    volley.enemy_pct = percent;
}

/* Reset If Hitstun Ends: it double jumps away from whichever of you is nearer. */
static void Escape(FighterData *enemy, FighterData *p1, FighterData *p2) {
    float from_p1 = enemy->phys.pos.X - p1->phys.pos.X, from_p2 = enemy->phys.pos.X - p2->phys.pos.X;
    escape.dir = Sign(fabs(from_p1) < fabs(from_p2) ? from_p1 : from_p2);
    escape.at = frame;
    EndVolley(false);
}

/* Only a grab takes the enemy out of its float without damage. A grab that
 * lets it go unhurt, onto the ground, the ledge or under the stage, starts
 * over. */
static bool ServeLost(FighterData *enemy) {
    if (Floating(enemy) || enemy->grab.attacker) return false;
    return enemy->phys.air_state == 0 || OnLedge(enemy) || enemy->phys.pos.Y < layout.floor - FALL_LIMIT;
}

// The HUD --------------------------------------------------------------------

/* Under the match timer, as in Passing Practice CPU Partner: the team's passes
 * this volley. At the bottom of the screen, smaller, on one row: the session's
 * best and the team's kills. Each player's counts are just under the stock
 * icons in their port's color: the lower port's on the left and the higher
 * port's on the right, as the controller ports are. A black outline of four,
 * then the colored text on top.
 *
 * The canvas is the 640 x 480 screen. Measured from a Dolphin screenshot, a
 * smaller row's letters run from about 20 to 36 below its y, the stock icons
 * end about 389 down, and the version watermark in the bottom right ends about
 * 463 down. So the corner rows start just under the stock icons and can cover
 * the top of the percents, 50 in from the sides like Eggs-ercise's corner
 * counters. The team's row starts just under the watermark, which it would
 * otherwise cross, and ends at the bottom edge. */
#define HUD_Y 70
#define TEAM_Y 443
#define CORNER_X 50
#define CORNER_Y 371
#define SMALL_SCALE .5625f
#define ROW_SUBTEXTS 5
#define ROW_FOREGROUND (ROW_SUBTEXTS - 1)
enum hud_row { ROW_PASSES, ROW_TEAM, ROW_COUNT };
static Text *hud_text, *team_text, *corner_text[2]; // The corners: the lower port's, then the higher's.
static int shown[ROW_COUNT + 2][3];     // The team's rows, then each corner's.
static GXColor Green = {0x50, 0xff, 0x50, 0xff};
static GXColor Port_Colors[4] = {
    {0xff, 0x50, 0x50, 0xff}, {0x5a, 0x8c, 0xff, 0xff}, {0xff, 0xe1, 0x41, 0xff}, {0x50, 0xdc, 0x50, 0xff},
};

// A text at x, y, lined up by align (0 left, 1 center, 2 right).
static Text *CreateText(int canvas, float x, float y, int align) {
    Text *text = Text_CreateText(2, canvas);
    if (!text) return 0;
    text->kerning = 1;
    text->align = align;
    text->trans = (Vec3){x, y, 0};
    text->viewport_scale.X = text->viewport_scale.Y = 1;
    text->scale.X = text->scale.Y = .8f;
    return text;
}
// A row y down the text: its outline, then its color on top.
static void AddRow(Text *text, float y, GXColor *color, float scale) {
    static const Vec2 offsets[ROW_SUBTEXTS] = {{-1, -1}, {1, -1}, {-1, 1}, {1, 1}, {0, 0}};
    for (int i = 0; i < ROW_SUBTEXTS; ++i) {
        int subtext = Text_AddSubtext(text, offsets[i].X, y + offsets[i].Y, "");
        Text_SetColor(text, subtext, i < ROW_FOREGROUND ? &Outline : color);
        if (scale != 1) Text_SetScale(text, subtext, scale, scale);
    }
}

static void CreateHUD(void) {
    for (int row = 0; row < ROW_COUNT + 2; ++row) shown[row][0] = shown[row][1] = shown[row][2] = -2;
    int canvas = Text_CreateCanvas(2, 0, 0, 0, 0, GXLINK_HUD, 81, 19);
    hud_text = CreateText(canvas, 320, HUD_Y, 1);
    team_text = CreateText(canvas, 320, TEAM_Y, 1);
    corner_text[0] = CreateText(canvas, CORNER_X, CORNER_Y, 0);
    corner_text[1] = CreateText(canvas, 640 - CORNER_X, CORNER_Y, 2);
    if (!hud_text || !team_text || !corner_text[0] || !corner_text[1]) {
        hud_text = 0;
        return;
    }
    AddRow(hud_text, 0, &White, 1);
    AddRow(team_text, 0, &White, SMALL_SCALE);
    for (int i = 0; i < 2; i++) AddRow(corner_text[i], 0, &White, SMALL_SCALE);
}

// Whether a row shows something else now; it's redrawn only then.
static bool RowChanged(int row, int a, int b, int c) {
    if (shown[row][0] == a && shown[row][1] == b && shown[row][2] == c) return false;
    shown[row][0] = a;
    shown[row][1] = b;
    shown[row][2] = c;
    return true;
}
#define SHOW_ROW(text, row, ...) \
    for (int i_ = 0; i_ < ROW_SUBTEXTS; ++i_) Text_SetText(text, (row) * ROW_SUBTEXTS + i_, __VA_ARGS__)

void Event_Update(void) {
    if (!hud_text) return;
    bool hidden = !roles_found || !RolesReady() ||
        ((MenuData *)event_vars->menu_gobj->userdata)->mode == MenuMode_Paused;
    hud_text->hidden = team_text->hidden = corner_text[0]->hidden = corner_text[1]->hidden = hidden;
    int mode = Options_Main[OPT_MODE].val;
    struct record *record = &records[mode];
    GXColor *color = phase != PHASE_RESULT ? &White : volley.new_best ? &Cyan : volley.killed ? &Green : &Red;
    Text_SetColor(hud_text, ROW_PASSES * ROW_SUBTEXTS + ROW_FOREGROUND, color);
    if (RowChanged(ROW_PASSES, volley.passes, 0, 0)) SHOW_ROW(hud_text, ROW_PASSES, "Passes: %d", volley.passes);
    // Session Best Frozen %: 5, with the mode named apart so its % isn't a format.
    if (RowChanged(ROW_TEAM, record->played ? record->best : -1, mode, team_kills)) {
        if (record->played)
            SHOW_ROW(team_text, 0, "Session Best %s: %d  Team Kills: %d", Values_Mode[mode], record->best,
                     team_kills);
        else SHOW_ROW(team_text, 0, "Session Best %s: --  Team Kills: %d", Values_Mode[mode], team_kills);
    }
    for (int i = 0; i < 2; i++) {
        int port = players[i] >= 0 ? players[i] : i;
        if (!RowChanged(ROW_COUNT + i, tally[i].passes, tally[i].kills, port)) continue;
        Text_SetColor(corner_text[i], ROW_FOREGROUND, &Port_Colors[port & 3]);
        SHOW_ROW(corner_text[i], 0, "P%d Passes: %d  Kills: %d", port + 1, tally[i].passes, tally[i].kills);
    }
}

static void DrawMissing(GOBJ *gobj, int pass) {
    if (pass != 2 || !roles_found || RolesReady()) return;
    static const char *labels[] = {"Second Player", "Enemy CPU"};
    const char *info[] = {players[1] >= 0 ? "Ready" : "Missing", enemy_ply >= 0 ? "Ready" : "Missing"};
    event_vars->HUD_DrawInfoPanel(labels, info, countof(labels));
}

// The event -------------------------------------------------------------------

static void SetRow(int row, int value) {
    Options_Main[row].val = Options_Main[row].val_prev = value;
    ChangeSetting(0, value);
}
/* Either player's D-pad: left and right put that player on that side, and
 * down flips that player's facing. From the pad, not ft->input, which a
 * restart rewinds. */
static void ReadDPad(void) {
    for (int i = 0; i < 2; i++) {
        int down = PadGetEngine(Data(players[i])->pad_index)->down;
        int side = down & HSD_BUTTON_DPAD_LEFT ? SIDE_LEFT : down & HSD_BUTTON_DPAD_RIGHT ? SIDE_RIGHT : -1;
        if (side >= 0) {
            // The row is the first player's side: the second player's is the other one.
            SetRow(OPT_SIDE, i == 0 ? side : side == SIDE_LEFT ? SIDE_RIGHT : SIDE_LEFT);
        } else if (down & HSD_BUTTON_DPAD_DOWN) {
            int row = i ? OPT_P2_FACING : OPT_P1_FACING;
            SetRow(row, Options_Main[row].val == FACING_AWAY ? FACING_TOWARD : FACING_AWAY);
        }
    }
}

static void Reset(void) {
    restart_pending = false;
    event_vars->Savestate_Load_v1(event_vars->savestate, Savestate_Silent);
    ChooseLayout();
    for (int i = 0; i < 2; i++) {
        PlacePlayer(players[i], layout.spot[i], layout.line[i], layout.facing[i]);
        SetPercent(players[i], 0);
    }
    BenchFollower(enemy_ply);
    SetPercent(enemy_ply, BasePercent());
    volley = (struct volley) { .last = -1, .enemy_pct = BasePercent() };
    escape = (struct escape) { 0 };
    phase = PHASE_SERVE;
    phase_timer = 0;
    /* Its hurtboxes are still wherever the savestate left them, and a move of
     * under 15 would pass for a pose in BodyOffset, so this frame takes a
     * standing body's; the serve's thinks follow its pose from the next. It
     * faces the first player, which makes no difference to where hits send it. */
    float standing = 8 * Data(enemy_ply)->scale.Y;
    FloatEnemy(enemy_ply, (Vec3){layout.enemy.X, layout.enemy.Y - standing, 0}, Sign(layout.spot[0].X - layout.enemy.X));
    ApplyFriendlyFire();
    Match_CorrectCamera();
    for (int i = 0; i < 2; i++) KeepDPadHeld(Data(players[i]));
}

/* The records need no clearing: this .dat is read again for every match,
 * statics and all. */
void Event_Init(GOBJ *gobj) {
    LoadSettings();
    LabelPorts();
    ApplyFriendlyFire();
    CreateHUD();
    GObj_AddGXLink(gobj, DrawMissing, GXLINK_HUD, 80);
}

void Event_Think(GOBJ *gobj) {
    if (Pause_CheckStatus(1) == 2) return;
    if (event_vars->game_timer == 1) {
        FindRoles();
        if (RolesReady()) {
            event_vars->Savestate_Save_v1(event_vars->savestate, Savestate_Silent);
            Reset();
        }
    }
    if (!RolesReady()) return;
    frame++;
    FighterData *p1 = Data(players[0]), *p2 = Data(players[1]), *enemy = Data(enemy_ply);
    ReadDPad();
    if (restart_pending) {
        Reset();
        return;
    }
    // Hold the floating enemy's body on its spot as its pose changes.
    if (phase == PHASE_SERVE && Floating(enemy)) MoveFloat(enemy_ply, layout.enemy);
    TrackHits(enemy);

    if (phase == PHASE_VOLLEY) {
        volley.since_touch++;
        if (enemy->flags.dead)
            EndVolley(true);
        else if (p1->flags.dead || p2->flags.dead || enemy->phys.air_state == 0 || OnLedge(enemy) ||
                 (!enemy->flags.hitstun && enemy->phys.pos.Y < layout.floor - FALL_LIMIT) ||
                 volley.since_touch > TOUCH_TIMEOUT)
            EndVolley(false);
        else if (Options_Main[OPT_HITSTUN].val && CanAct(enemy))
            Escape(enemy, p1, p2);
    } else if (phase == PHASE_RESULT) {
        if (++phase_timer >= RESULT_FRAMES) {
            Reset();
            return;
        }
    } else if (p1->flags.dead || p2->flags.dead || enemy->flags.dead || ServeLost(enemy)) {
        Reset();
        return;
    }
    EnemyInputs(enemy, frame);
}

void Exit(GOBJ *menu) {
    Memcard_SaveIfChanged();
    stc_match->state = 3;
    Match_EndVS();
}
