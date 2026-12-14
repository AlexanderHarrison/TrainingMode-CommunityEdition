/* Standalone Slippi NTSC 1.02 Powershield Bubble: Powershield Training's
 * Powershield Bubble, in gray. For each fighter that's yours (online, the
 * local player's; offline, every human's), a dotted circle around where a
 * powershield would reflect if you pressed now, shrinking as your shield
 * does, then around the real reflector on its two frames, behind your
 * character and your shield. src/powershield_bubble.h works it out from the
 * live fighter, as the events do. No Training Mode exports; it only reads
 * game state and draws. */
#include "../../MexTK/mex.h"
/* powershield_bubble.h's natives, by address. */
#define JOBJ_GetWorldPosition ((int (*)(JOBJ *, Vec3 *, Vec3 *))0x8000B1CC) /* lb_8000B1CC */
#define sqrtf ((float (*)(float))0x8000D5BC)
#define sin ((float (*)(float))0x803263D4)
#define cos ((float (*)(float))0x80326240)
#include "../../src/powershield_bubble.h"

#define GObjCreate ((GOBJ *(*)(int, int, int))0x803901F0)
#define GObjAddGXLink ((void (*)(GOBJ *, void *, int, int))0x8039069C)
#define PlayerGObj ((GOBJ *(*)(int))0x80034110)    /* Player_GetEntity: the port's active fighter */
#define SlotType ((int (*)(int))0x8003241C)         /* PlayerBlock_LoadSlotType: 0 human, 1 CPU */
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
#define PORTS 6
#define LINE_WIDTH 12 /* 2 pixels, in sixths: laser_lines.h's PEAK_LINE_WIDTH */
/* Gray (line color 12, 160 160 160) in its base shade, as the events'
 * ShadedColor gives it: alpha 230, premultiplied (160 * 230 / 255). */
static const GXColor gray = {144, 144, 144, 230};

/* Online (Slippi's in-game scene, major 8 minor 2, with its buffer), only the
 * local player's port; otherwise a human's, not a CPU's. */
static int yours(int port) {
    unsigned scene = SCENE;
    unsigned char *online = ONLINE_DATA;
    if (scene >> 24 == 8 && (scene & 0xFF) == 2 && online) return online[0] == port;
    return SlotType(port) == 0;
}

/* Tyro's GFX_Start for lines, with depth testing off so the stage never hides
 * them. */
static void begin(int count) {
    Mtx mtx;
    ClearVtxDesc();
    SetCurrentMtx(0);
    CObjViewingMtx(CObjCurrent(), mtx);
    LoadPosMtxImm(mtx, 0);
    SetLineWidth(LINE_WIDTH, 5);
    SetupRenderMode(0x68000002);
    SetZMode(GX_DISABLE, GX_ALWAYS, GX_DISABLE);
    SetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    SetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    SetVtxDesc(GX_VA_POS, GX_DIRECT);
    SetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    SetCullMode(0);
    Begin(GX_LINES, GX_VTXFMT0, count);
}

/* On PS_BUBBLE_GX_LINK's PS_BUBBLE_GX_PASS only, so the fighters and the
 * shield draw over it. */
static void draw(GOBJ *gobj, int pass) {
    if (pass != PS_BUBBLE_GX_PASS) return;
    for (int port = 0; port < PORTS; ++port) {
        GOBJ *fighter = PlayerGObj(port);
        Vec3 at;
        float radius;
        if (!fighter || !yours(port) || !PSBubble_Circle(fighter->userdata, &at, &radius)) continue;
        int dots = PSBubble_Dots(radius);
        begin(dots * 2);
        PSBubble_Emit(at, radius, dots, gray);
    }
}

void gecko_match_start(void) {
    GOBJ *gobj = GObjCreate(0, 7, 0);
    if (gobj) GObjAddGXLink(gobj, draw, PS_BUBBLE_GX_LINK, 255);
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
