/* Standalone Slippi NTSC 1.02 Threat Range Lines: Training Mode's Threat Lines
 * (You), with -DOPPONENTS its Threat Lines (Opps), or with -DALL both.
 * For each fighter that's yours (online, the local player's; offline, every
 * human's), or every other fighter, or every fighter, it draws colored lines
 * on the floors around it, as far as its dash (orange), and its short hop
 * (cyan) and full hop (magenta) out of a dash, reach on each, and below a
 * platform it stands on its drop through it (green); in a run, its short hop
 * (cyan), double jump (magenta) and wavedash (teal) out of the run. Each is
 * drawn over a black outline, so it shows on any stage.
 * src/threat_lines.h, which Training Mode draws them with, has the flights and
 * places them: where the fighter stands, held in the air, through landing lag
 * and while it dashes, following it in a run, and hidden in knockback and
 * teching until it's on the ground again.
 * No Training Mode exports; it only reads game state and draws. */
#include "../../MexTK/mex.h"
#define GrColl_CheckIfLineEnabled ((int (*)(int))0x80054ED8) /* threat_lines.h's floor lines (Line_CheckIfEnabled) */
#include "../../src/threat_lines.h"

#define GObjCreate ((GOBJ *(*)(int, int, int))0x803901F0)
#define GObjAddGXLink ((void (*)(GOBJ *, void *, int, int))0x8039069C)
#define SubcharGObj ((GOBJ *(*)(int, int))0x8003418C) /* Fighter_GetSubcharGObj: 0 is the main fighter, not Nana */
#define SlotType ((int (*)(int))0x8003241C)           /* PlayerBlock_LoadSlotType: 0 human, 1 CPU */
#define ClearVtxDesc ((void (*)(void))0x8036C244)
#define SetCurrentMtx ((void (*)(int))0x80341510)
#define CObjCurrent ((void *(*)(void))0x8036A288)
#define CObjViewingMtx ((void (*)(void *, Mtx))0x803695F0)
#define LoadPosMtxImm ((void (*)(Mtx, int))0x80341494)
#define SetLineWidth ((void (*)(int, int))0x80361A74)
#define SetupRenderMode ((void (*)(int))0x8036199C)
#define SetZMode ((void (*)(int, int, int))0x80361BB8)
#define SetVtxAttrFmt ((void (*)(int, int, int, int, int))0x8033C414)
#define SetVtxDesc ((void (*)(int, int))0x8033BF00)
#define SetCullMode ((void (*)(int))0x80361AD8)
#define Begin ((void (*)(int, int, int))0x8033D0DC)

#define SCENE (*(volatile unsigned *)0x80479D30) /* major, pending, previous, minor */
#define ONLINE_DATA R13_PTR(-0x49E4)           /* Slippi's online data buffer: its first byte is the local port */

/* Each port's lines: where they are, and whose. */
static ThreatAnchor anchors[6];

#ifdef ALL
static int shown(int port) { return 1; }
#else
/* Online (Slippi's in-game scene, major 8 minor 2, with its buffer), only the
 * local player's port; otherwise a human's, not a CPU's. */
static int yours(int port) {
    unsigned scene = SCENE;
    unsigned char *online = ONLINE_DATA;
    if (scene >> 24 == 8 && (scene & 0xFF) == 2 && online) return online[0] == port;
    return SlotType(port) == 0;
}
#ifdef OPPONENTS
static int shown(int port) { return !yours(port); }
#else
static int shown(int port) { return yours(port); }
#endif
#endif

/* Training Mode's stage overlay begin for lines width wide, with depth
 * testing off so nothing hides them. */
static void begin(int count, int width) {
    Mtx mtx;
    ClearVtxDesc();
    SetCurrentMtx(0);
    CObjViewingMtx(CObjCurrent(), mtx);
    LoadPosMtxImm(mtx, 0);
    SetLineWidth(width, 5);
    SetupRenderMode(0x68000002);
    SetZMode(GX_DISABLE, GX_ALWAYS, GX_DISABLE);
    SetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    SetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    SetVtxDesc(GX_VA_POS, GX_DIRECT);
    SetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    SetCullMode(0);
    Begin(GX_LINES, GX_VTXFMT0, count);
}

static void vertex(float x, float y, GXColor color) {
    gx_pipe->d.F32 = x;
    gx_pipe->d.F32 = y;
    gx_pipe->d.F32 = 0;
    gx_pipe->d.U8 = color.r;
    gx_pipe->d.U8 = color.g;
    gx_pipe->d.U8 = color.b;
    gx_pipe->d.U8 = color.a;
}

/* Each port's main fighter's lines, their outline's GX_LINES batch and then
 * theirs, as Training Mode's ThreatLines_Draw. A port that isn't drawn forgets its lines. There's
 * no savestate serial outside Training Mode. The plan is on the stack: a
 * static one's zeros would be part of the code. */
static void draw(GOBJ *gobj, int pass) {
    if (pass != 2) return; /* The match camera draws three passes: the lines once. */
    ThreatPlan plan;
    for (int port = 0; port < 6; ++port) {
        ThreatAnchor *a = &anchors[port];
        GOBJ *fighter = SubcharGObj(port, 0);
        if (!fighter || !fighter->userdata || !shown(port)) {
            ThreatLines_Clear(a);
            continue;
        }
        if (!ThreatLines_Track(a, fighter, 0)) continue;
        ThreatLines_Plan(a, fighter->userdata, &plan);
        int count = ThreatLines_Emit(a, &plan, 0, ThreatColors, 0);
        if (!count) continue; /* Nothing on any floor, like on a stage with none in reach. */
        begin(count, THREAT_OUTLINE_WIDTH);
        ThreatLines_Emit(a, &plan, vertex, ThreatColors, 1);
        begin(count, THREAT_LINE_WIDTH);
        ThreatLines_Emit(a, &plan, vertex, ThreatColors, 0);
    }
}

void gecko_match_start(void) {
    for (int port = 0; port < 6; ++port) ThreatLines_Clear(&anchors[port]);
    GOBJ *gobj = GObjCreate(0, 7, 0);
    if (gobj) GObjAddGXLink(gobj, draw, 5, 0);
}

/* Freestanding GCC may emit these for structure copies. */
void memcpy(void *to, const void *from, int size) {
    unsigned char *d = to; const unsigned char *s = from;
    while (size--) *d++ = *s++;
}
void memset(void *to, int value, int size) {
    unsigned char *d = to;
    while (size--) *d++ = value;
}
