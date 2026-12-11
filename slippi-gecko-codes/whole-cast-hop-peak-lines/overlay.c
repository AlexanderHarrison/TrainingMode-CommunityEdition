/* Standalone Slippi NTSC 1.02 Hop Peak Lines for the whole cast: Grabs-ercise's
 * Hop Peak Lines (its Jump Lines submenu), in its default colors. On the six
 * legal stages, for each fighter that's yours (online, the local player's;
 * offline, every human's), it draws two dashed lines over the main floor and
 * each platform: orange at the top of the character at a short hop's peak, in
 * short dashes close together, and teal at a full hop's, in long dashes far
 * apart. For Fox and Falco they're where the highest laser each
 * hop can shoot flies, as in the events. Like the events, each is darker over the main
 * floor and lighter over the top platform (src/laser_lines.h's ShadedColor).
 * Fighters, items and anything else solid in front of the plane they move in
 * draw over the lines, as they do over the Up-B Overlay's gap fill.
 * The main floor's and top platform's lines run from blast zone to blast zone,
 * and a side platform's from its side's blast zone to the middle, from its
 * live collision line, as the Fox and Falco Hop Peak Lines codes draw them.
 * Above them all, a light red dotted line from blast zone to blast zone at the
 * highest double jump: from a full hop's apex off the highest floor there is
 * now (the top platform, Stadium's side ones, or the main floor), as
 * src/jump_lines.h's JumpLines_DrawHops draws it, in the Double Jump Lines
 * default, red, lightened as over the top platform. Kirby and Jigglypuff get
 * five, one for each of their jumps in the air, each from the last one's
 * apex, the first densely dotted and the rest in groups of 2 to 5.
 * The dashes and dots are src/peak_dashes.h's, as in the events.
 * tables.h, which scripts/whole_cast_hop_peak_lines.py writes from the ISO,
 * has the heights and the stages. No Training Mode exports; it only reads
 * game state and draws. */
#include "../../MexTK/mex.h"
#include "tables.h"
#include "../../src/peak_dashes.h"

#define GObjCreate ((GOBJ *(*)(int, int, int))0x803901F0)
#define GObjAddGXLink ((void (*)(GOBJ *, void *, int, int))0x8039069C)
#define PlayerGObj ((GOBJ *(*)(int))0x80034110)     /* Player_GetEntity: the port's active fighter */
#define SlotType ((int (*)(int))0x8003241C)          /* PlayerBlock_LoadSlotType: 0 human, 1 CPU */
#define StageID ((int (*)(void))0x80225194)          /* Stage_GetExternalID */
#define BlastzoneLeft ((float (*)(void))0x80224B50)  /* Stage_GetBlastzoneLeft */
#define BlastzoneRight ((float (*)(void))0x80224B38) /* Stage_GetBlastzoneRight */
#define LineEnabled ((int (*)(int))0x80054ED8)       /* GrColl_CheckIfLineEnabled: on, and not hidden */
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
#define FLOORS (1 + PLATFORMS)
#define LINE_WIDTH 12 /* 2 pixels, in sixths: laser_lines.h's PEAK_LINE_WIDTH */
#define ALPHA 230     /* and PEAK_ALPHA */
#define SUNK 1.f      /* and SUNK_PLATFORM: a platform closer than this to the main floor is sunk */
enum { SHADE_DARK, SHADE_BASE, SHADE_LIGHT };

/* The short hop's, the full hop's and the double jump's colors, the events'
 * defaults: Orange, Teal and Red (laser_lines.h's LineColors). */
enum { COLOR_SHORT_HOP, COLOR_FULL_HOP, COLOR_DOUBLE_JUMP };
static const unsigned char line_rgb[3][3] = {{255, 150, 40}, {0, 180, 160}, {255, 70, 70}};

/* Online (Slippi's in-game scene, major 8 minor 2, with its buffer), only the
 * local player's port; otherwise a human's, not a CPU's. */
static int yours(int port) {
    unsigned scene = SCENE;
    unsigned char *online = ONLINE_DATA;
    if (scene >> 24 == 8 && (scene & 0xFF) == 2 && online) return online[0] == port;
    return SlotType(port) == 0;
}

/* laser_lines.h's ShadedColor, as RGBA: 3/5 of each channel over the main
 * floor, halfway to white over the top platform, at alpha 230, premultiplied. */
static unsigned shaded(int color, int shade) {
    unsigned rgba = ALPHA;
    for (int i = 0; i < 3; ++i) {
        int v = line_rgb[color][i];
        v = shade == SHADE_DARK ? v * 3 / 5 : shade == SHADE_LIGHT ? v + (255 - v) / 2 : v;
        rgba |= (unsigned)(v * ALPHA / 255) << (24 - 8 * i);
    }
    return rgba;
}

/* Each floor: from left to right x at its height, and its shade. */
typedef struct Floor { float left, right, y; int shade; } Floor;

/* The main floor at the middle, across (dark), then each of the stage's
 * platforms whose line the game has on (Stadium turns its own off while it's
 * transformed), from where its ends are now, so Fountain's follow its side
 * platforms. One across the middle is the top platform (light, across); one
 * on a side (base) goes from that side's blast zone to the middle; and one
 * sunk into the stage (a hidden Fountain platform) has none. */
static int floors(const HopStage *stage, Floor *out) {
    float left = BlastzoneLeft(), right = BlastzoneRight();
    int count = 0;
    out[count++] = (Floor){left, right, stage->main, SHADE_DARK};
    for (int i = 0; i < PLATFORMS; ++i) {
        int id = stage->lines[i];
        if (id == NO_LINE || !LineEnabled(id)) continue;
        CollLine *lines = *stc_collline;
        CollVert *verts = *stc_collvert;
        if (!lines || !verts || !lines[id].desc) continue;
        Vec2 a = verts[lines[id].desc->vert_prev].pos_curr, b = verts[lines[id].desc->vert_next].pos_curr;
        float y = (a.Y + b.Y) * .5f;
        if (y < stage->main + SUNK) continue;
        if (a.X < 0 && b.X < 0)
            out[count++] = (Floor){left, 0, y, SHADE_BASE};
        else if (a.X > 0 && b.X > 0)
            out[count++] = (Floor){0, right, y, SHADE_BASE};
        else
            out[count++] = (Floor){left, right, y, SHADE_LIGHT};
    }
    return count;
}

/* Training Mode's stage overlay begin for lines, depth tested without writing
 * depth, as the Up-B Overlay's gap fill is: fighters, items and the stage's
 * front hide them, and the background behind doesn't. */
static void begin(int count) {
    Mtx mtx;
    ClearVtxDesc();
    SetCurrentMtx(0);
    CObjViewingMtx(CObjCurrent(), mtx);
    LoadPosMtxImm(mtx, 0);
    SetLineWidth(LINE_WIDTH, 5);
    SetupRenderMode(0x68000002);
    SetZMode(GX_ENABLE, GX_LEQUAL, GX_DISABLE);
    SetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    SetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    SetVtxDesc(GX_VA_POS, GX_DIRECT);
    SetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    SetCullMode(0);
    Begin(GX_LINES, GX_VTXFMT0, count);
}

static void vertex(float x, float y, unsigned rgba) {
    gx_pipe->d.F32 = x;
    gx_pipe->d.F32 = y;
    gx_pipe->d.F32 = 0;
    gx_pipe->d.U8 = rgba >> 24;
    gx_pipe->d.U8 = rgba >> 16;
    gx_pipe->d.U8 = rgba >> 8;
    gx_pipe->d.U8 = rgba;
}

/* The kind's highest jumps' lines above the floor, and how many: everyone's
 * double jump from a full hop's apex, and Kirby's and Jigglypuff's five jumps
 * in the air, one after another (src/jump_lines.h's JumpLines.highest). */
static const float *highest(int kind, int *count) {
    if (kind == FTKIND_KIRBY || kind == FTKIND_JIGGLYPUFF) {
        *count = MULTI_JUMPS;
        return multi_heights[kind == FTKIND_JIGGLYPUFF];
    }
    *count = 1;
    return &hop_heights[kind][2];
}

/* Each character that's yours, once, in port order (two humans on the same
 * character share its lines), then on a legal stage each one's two dashed
 * lines over each floor, then each one's dotted highest jumps over the
 * highest floor (the main floor's line runs blast zone to blast zone), each
 * in its jump's dots (PeakDots), in one GX_LINES batch. Every frame, so
 * Zelda's and Sheik's swap when they transform. */
static void draw(GOBJ *gobj, int pass) {
    if (pass != 2) return; /* The match camera draws three passes: the lines once. */
    int kinds[PORTS], count = 0;
    for (int port = 0; port < PORTS; ++port) {
        GOBJ *fighter = PlayerGObj(port);
        if (!fighter || !fighter->userdata) continue; /* none, or still being set up */
        int kind = ((FighterData *)fighter->userdata)->kind, seen = 0;
        if ((unsigned)kind >= HOP_KINDS || !yours(port)) continue;
        for (int i = 0; i < count; ++i) seen |= kinds[i] == kind;
        if (!seen) kinds[count++] = kind;
    }
    if (!count) return;
    int id = StageID();
    unsigned at = 0;
    while (at < countof(hop_stages) && hop_stages[at].id != id) ++at;
    if (at == countof(hop_stages)) return; /* Not a legal stage: the platform lines aren't known. */
    Floor list[FLOORS];
    int n = floors(&hop_stages[at], list), vertices = 0;
    float left = list[0].left, right = list[0].right, top = list[0].y;
    const PeakPattern *patterns[2] = {&PeakShortHop, &PeakFullHop};
    for (int f = 0; f < n; ++f) {
        for (int hop = 0; hop < 2; ++hop) vertices += count * PeakDashes(list[f].left, list[f].right, 0, patterns[hop], 0, 0);
        if (list[f].y > top) top = list[f].y;
    }
    for (int k = 0, jumps; k < count; ++k) {
        highest(kinds[k], &jumps);
        for (int jump = 0; jump < jumps; ++jump) vertices += PeakDashes(left, right, 0, &PeakDots[jump], 0, 0);
    }
    begin(vertices);
    for (int f = 0; f < n; ++f) {
        unsigned colors[2] = {shaded(COLOR_SHORT_HOP, list[f].shade), shaded(COLOR_FULL_HOP, list[f].shade)};
        for (int k = 0; k < count; ++k)
            for (int hop = 0; hop < 2; ++hop)
                PeakDashes(list[f].left, list[f].right, list[f].y + hop_heights[kinds[k]][hop], patterns[hop], colors[hop],
                           vertex);
    }
    unsigned light_red = shaded(COLOR_DOUBLE_JUMP, SHADE_LIGHT);
    for (int k = 0, jumps; k < count; ++k) {
        const float *lines = highest(kinds[k], &jumps);
        for (int jump = 0; jump < jumps; ++jump)
            PeakDashes(left, right, top + lines[jump], &PeakDots[jump], light_red, vertex);
    }
}

void gecko_match_start(void) {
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
