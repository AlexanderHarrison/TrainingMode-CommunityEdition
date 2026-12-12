#include "events.h"
#include "jump_lines.h"
#include "upb_guides.h"

/* Global Hop Peak Lines (You) and Up-B Overlay (You): Target Practice's and
 * Grabs-ercise's Hop Peak Lines (jump_lines.h) and Edgeguard's Player Up-B
 * Overlay (upb_guides.h), for every human player's fighter, in any match on
 * the six legal stages. "You" is Threat Lines (You)'s rule: each port the game
 * says is human (Fighter_GetSlotType 0), so in a VS match with two humans both
 * get theirs, as each human gets their own OSDs. Each port's active fighter
 * (Fighter_GetGObj follows Zelda and Sheik as they transform; never Nana).
 *
 * They're lines and marks off the character, so they draw behind the fighters
 * and items, as the events' Hop Peak Lines do: from a GObj of their own on
 * LINES_GX_LINK's LINES_GX_PASS (laser_lines.h), made at each match start
 * beside the stage overlays' (PlayerOverlays_MatchStart).
 *
 * An event that draws one of them itself (EventDesc's own_hop_lines,
 * own_upb_overlay) is left alone: Target Practice and Grabs-ercise draw their
 * Hop Peak Lines while their row or Hop Peak Lines (You) is On, Edgeguard its
 * Player Up-B Overlay while its row or Up-B Overlay (You) is, and Up-B
 * Sweetspot keeps only its own guides. */

#define PORTS 6
static JumpLines hop_lines[PORTS]; /* By port: the heights for its fighter's kind. */
static GOBJ *drawer;

/* Whether the event being played draws this overlay itself. event_desc stays
 * the last event's after leaving it, so only an event's match counts. */
static bool EventDraws(bool hops) {
    EventDesc *desc = event_vars->event_desc;
    if (Scene_GetCurrentMajor() != MJRKIND_EVENT || !desc) return false;
    return hops ? desc->own_hop_lines : desc->own_upb_overlay;
}

/* Port ply's fighter, if a human player's and set up. */
static FighterData *Yours(int ply) {
    if (Fighter_GetSlotType(ply) != 0) return 0;
    GOBJ *fighter = Fighter_GetGObj(ply);
    return fighter ? fighter->userdata : 0;
}

/* Both ledges of a legal stage, as Edgeguard and the Up-B Overlay Gecko codes
 * find them: the game walks each line to the end of the floor and returns the
 * live ledge. False on any other stage. */
static bool LegalLedges(Vec2 ledges[2]) {
    static const struct { u8 stage, left, right; } lines[] = {
        { GRKINDEXT_IZUMI, 0x03, 0x07 }, { GRKINDEXT_PSTAD, 0x33, 0x36 }, { GRKINDEXT_STORY, 0x02, 0x06 },
        { GRKINDEXT_OLDPU, 0x03, 0x05 }, { GRKINDEXT_BATTLE, 0x00, 0x05 }, { GRKINDEXT_FD, 0x00, 0x02 },
    };
    int stage = Stage_GetExternalID();
    for (unsigned i = 0; i < countof(lines); ++i) {
        if (lines[i].stage != stage) continue;
        Vec3 pos;
        Stage_GetLeftOfLineCoordinates(lines[i].left, &pos);
        ledges[0] = (Vec2) { pos.X, pos.Y };
        Stage_GetRightOfLineCoordinates(lines[i].right, &pos);
        ledges[1] = (Vec2) { pos.X, pos.Y };
        return true;
    }
    return false;
}

/* Each human player's Hop Peak Lines, as the events draw them (JumpLines_DrawHops),
 * in the global line colors: the hop lines over each floor and the highest
 * double jump's dots. Once per character, as the Whole Cast Gecko code draws
 * them: two humans playing one character share the same lines. A port measures
 * its fighter again only when its kind changes (Zelda and Sheik). */
static void DrawHopLines(void) {
    int sh = Settings_Get(TM_SETTING_LINE_COLOR, TM_LINE_SHORT_HOP);
    int fh = Settings_Get(TM_SETTING_LINE_COLOR, TM_LINE_FULL_HOP);
    int dj = Settings_Get(TM_SETTING_LINE_COLOR, TM_LINE_DOUBLE_JUMP);
    u32 drawn = 0;
    for (int ply = 0; ply < PORTS; ++ply) {
        FighterData *ft = Yours(ply);
        if (!ft || !JumpLines_Cast(ft) || drawn & (1u << ft->kind)) continue;
        drawn |= 1u << ft->kind;
        JumpLines_Measure(&hop_lines[ply], ft);
        JumpLines_DrawHops(&hop_lines[ply], sh, fh, dj);
    }
}

/* Each human player's up-B guide at both ledges, in Edgeguard's Player Up-B
 * Overlay's blue (UpB_DrawOverlay): nothing for a fighter with no guide. */
static void DrawUpBOverlays(void) {
    Vec2 ledges[2];
    if (!LegalLedges(ledges)) return;
    for (int ply = 0; ply < PORTS; ++ply) {
        FighterData *ft = Yours(ply);
        if (!ft) continue;
        for (int side = 0; side < 2; ++side)
            UpB_DrawOverlay(ft, ledges[side], side * 2 - 1, &UpB_Colors);
    }
}

static void PlayerOverlays_GX(GOBJ *gobj, int pass) {
    if (pass != LINES_GX_PASS) return;
    if (Settings_Get(TM_SETTING_FLAG, TM_FLAG_HOP_LINES_YOU) && LegalStage() && !EventDraws(true))
        DrawHopLines();
    if (Settings_Get(TM_SETTING_FLAG, TM_FLAG_UPB_OVERLAY_YOU) && !EventDraws(false))
        DrawUpBOverlays();
}
void PlayerOverlays_SceneChange(void) {
    drawer = 0; /* Native scene cleanup owns the old GObj. */
}
void PlayerOverlays_MatchStart(void) {
    if (drawer) return;
    for (int ply = 0; ply < PORTS; ++ply) JumpLines_Reset(&hop_lines[ply]);
    drawer = GObj_Create(0, 7, 0);
    if (drawer) GObj_AddGXLink(drawer, PlayerOverlays_GX, LINES_GX_LINK, 0);
}
