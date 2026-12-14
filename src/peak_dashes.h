#ifndef TM_PEAK_DASHES_H
#define TM_PEAK_DASHES_H
/* Lines in the air are broken up (T11), so they read apart from Threat Range
 * Lines, which are solid on the floors: Hop Peak Lines are dashed, the short
 * hop's short and close together and the full hop's long and far apart, and
 * Double Jump Height's line is densely dotted. (The events' lowest laser
 * and missile lines are dash-dotted, by laser_lines.h's LowDashDots.) Each dash (or group of them)
 * starts at a multiple of its pattern's every in x, cut to the line, so the
 * dashes line up from floor to floor and stay put as the camera moves. Shared
 * by src/laser_lines.h, src/jump_lines.h and the Whole Cast Hop Peak Lines
 * Gecko code; the Hop Peak Lines codes (hop-peak-lines.inc) and the Double
 * Jump Height code (double-jump-height.inc) do the same in assembly. It includes nothing, since the Gecko code is freestanding. */
typedef struct PeakPattern {
    float dash, every; /* Each dash's length, and how far apart they (or their groups) start. */
    int group;         /* How many dashes from each multiple of every, */
    float apart;       /* and how far apart those start. */
} PeakPattern;
#define PEAK_SH_DASH 3.f
#define PEAK_SH_EVERY 5.f
#define PEAK_FH_DASH 6.f
#define PEAK_FH_EVERY 12.f
#define PEAK_DOT .5f
#define PEAK_DOT_EVERY 1.5f
static const PeakPattern PeakShortHop = {PEAK_SH_DASH, PEAK_SH_EVERY, 1, 0};
static const PeakPattern PeakFullHop = {PEAK_FH_DASH, PEAK_FH_EVERY, 1, 0};
/* The jumps in the air's dots, by which jump it is: the first (everyone's
 * double jump) densely dotted, and Kirby's and Jigglypuff's next four sparser,
 * in groups of 2 to 5 dots PEAK_DOT_EVERY apart, every 6, 10, 15 and 20, so
 * the gap after each group is about twice its width, as a lone dot's is. Each
 * every divides 60 and JUMP_LINES_DOTS_REACH's 1200, which the Double Jump
 * Height code steps by to its first dot. */
#define PEAK_JUMPS 5
static const PeakPattern PeakDots[PEAK_JUMPS] = {
    {PEAK_DOT, PEAK_DOT_EVERY, 1, 0},
    {PEAK_DOT, 6.f, 2, PEAK_DOT_EVERY},
    {PEAK_DOT, 10.f, 3, PEAK_DOT_EVERY},
    {PEAK_DOT, 15.f, 4, PEAK_DOT_EVERY},
    {PEAK_DOT, 20.f, 5, PEAK_DOT_EVERY},
};

/* One dash `dash` long from x, cut to the line from left to right at y: its
 * two ends to vertex(x, y, rgba) if there is one, left first. Returns how many
 * vertices. */
static inline int PeakDash(float x, float dash, float left, float right, float y, unsigned rgba,
                           void (*vertex)(float x, float y, unsigned rgba)) {
    float s = x < left ? left : x, e = x + dash > right ? right : x + dash;
    if (s >= e) return 0;
    if (vertex) {
        vertex(s, y, rgba);
        vertex(e, y, rgba);
    }
    return 2;
}
/* The dashes of the line from left to right at y, in pattern p, each one's two
 * ends to vertex(x, y, rgba) if there is one, left first. Returns how many
 * vertices. A group ends before the next one starts, so none from before the
 * multiple at or before left reach the line. Lone dashes, nearly every line's,
 * get a loop of their own, without a group's counting. */
static inline int PeakDashes(float left, float right, float y, const PeakPattern *p, unsigned rgba,
                             void (*vertex)(float x, float y, unsigned rgba)) {
    const float dash = p->dash, every = p->every, apart = p->apart;
    const int group = p->group;
    int k = (int)(left / every), count = 0;
    if (k * every > left) --k; /* The multiple at or before left. */
    if (group == 1) {
        for (float x = k * every; x < right; x += every) count += PeakDash(x, dash, left, right, y, rgba, vertex);
    } else {
        for (float x = k * every; x < right; x += every) {
            float d = x;
            for (int i = 0; i < group; ++i, d += apart) count += PeakDash(d, dash, left, right, y, rgba, vertex);
        }
    }
    return count;
}

#endif
