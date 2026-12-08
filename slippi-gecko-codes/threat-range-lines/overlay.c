/* Standalone Slippi NTSC 1.02 Threat Range Lines: Training Mode's Threat Lines
 * (You), or with -DALL its Threat Lines (All). For each fighter that's yours
 * (online, the local player's; offline, every human's), or with ALL every
 * fighter, it draws colored lines at its feet, as far each way as its dash
 * (yellow), and its short hop (blue back, cyan forward) and full hop (red back,
 * magenta forward) out of a dash, go. src/threat_lines.h, which Training Mode
 * draws them with, has the distances and places them: on the ground at the
 * fighter's feet, and in the air where it left the ground, on the floor under
 * it, until it lands and is actionable again; a dash holds them where it
 * started, eating the front half as it goes, and a run hides the back half.
 * No Training Mode exports; it only reads game state and draws. */
#include "../../MexTK/mex.h"
#define GrColl_RaycastGround ((int (*)(Vec3 *, int *, int *, Vec3 *, int, int, int, void *, float, float, float, \
                                       float, float))0x8004F008) /* threat_lines.h's floor under a fighter */
#include "../../src/threat_lines.h"

#define GObjCreate ((GOBJ *(*)(int, int, int))0x803901F0)
#define GObjAddGXLink ((void (*)(GOBJ *, void *, int, int))0x8039069C)
#define SubcharGObj ((GOBJ *(*)(int, int))0x8003418C) /* Fighter_GetSubcharGObj: 0 is the main fighter, not Nana */
#define SlotType ((int (*)(int))0x8003241C)           /* PlayerBlock_LoadSlotType: 0 human, 1 CPU */
#define BlastzoneBottom ((float (*)(void))0x80224B80) /* Stage_GetBlastzoneBottom */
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
static int shown(int port) {
    unsigned scene = SCENE;
    unsigned char *online = ONLINE_DATA;
    if (scene >> 24 == 8 && (scene & 0xFF) == 2 && online) return online[0] == port;
    return SlotType(port) == 0;
}
#endif

/* Training Mode's stage overlay begin for lines, with depth testing off so
 * nothing hides them. */
static void begin(int count) {
    Mtx mtx;
    ClearVtxDesc();
    SetCurrentMtx(0);
    CObjViewingMtx(CObjCurrent(), mtx);
    LoadPosMtxImm(mtx, 0);
    SetLineWidth(THREAT_LINE_WIDTH, 5);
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

/* Each port's main fighter's lines, one GX_LINES batch each, as Training
 * Mode's ThreatLines_Draw. A port that isn't drawn forgets its lines. There's
 * no savestate serial outside Training Mode. */
static void draw(GOBJ *gobj, int pass) {
    if (pass != 2) return; /* The match camera draws three passes: the lines once. */
    float bottom = BlastzoneBottom();
    for (int port = 0; port < 6; ++port) {
        ThreatAnchor *a = &anchors[port];
        GOBJ *fighter = SubcharGObj(port, 0);
        if (!fighter || !fighter->userdata || !shown(port)) {
            ThreatLines_Clear(a);
            continue;
        }
        if (!ThreatLines_Track(a, fighter, 0, bottom)) continue;
        int kind = ((FighterData *)fighter->userdata)->kind, count = ThreatLines_Emit(a, kind, 0);
        if (!count) continue; /* A run past every line's front half. */
        begin(count);
        ThreatLines_Emit(a, kind, vertex);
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
