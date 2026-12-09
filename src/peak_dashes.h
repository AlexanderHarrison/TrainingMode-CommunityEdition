#ifndef TM_PEAK_DASHES_H
#define TM_PEAK_DASHES_H
/* Lines in the air are broken up (T11), so they read apart from Threat Range
 * Lines, which are solid on the floors: Hop Peak Lines are dashed, the short
 * hop's short and close together and the full hop's long and far apart, and
 * Double Jump Height's line is densely dotted. Each dash starts at a multiple
 * of its pattern's every in x, cut to the line, so the dashes line up from
 * floor to floor and stay put as the camera moves. Shared by src/laser_lines.h,
 * src/jump_lines.h and the Whole Cast Hop Peak Lines Gecko code; the Fox and
 * Falco Hop Peak Lines codes (hop-peak-lines.inc) and the Double Jump Height
 * code (double-jump-height.inc) do the same in assembly. It includes nothing,
 * since the Gecko code is freestanding. */
typedef struct PeakPattern {
    float dash, every; /* Each dash's length, and how far apart they start. */
} PeakPattern;
#define PEAK_SH_DASH 3.f
#define PEAK_SH_EVERY 5.f
#define PEAK_FH_DASH 6.f
#define PEAK_FH_EVERY 12.f
#define PEAK_DOT .5f
#define PEAK_DOT_EVERY 1.5f
static const PeakPattern PeakShortHop = {PEAK_SH_DASH, PEAK_SH_EVERY};
static const PeakPattern PeakFullHop = {PEAK_FH_DASH, PEAK_FH_EVERY};
static const PeakPattern PeakDots = {PEAK_DOT, PEAK_DOT_EVERY};

/* The dashes of the line from left to right at y, in pattern p, each one's two
 * ends to vertex(x, y, rgba) if there is one, left first. Returns how many
 * vertices. */
static inline int PeakDashes(float left, float right, float y, const PeakPattern *p, unsigned rgba,
                             void (*vertex)(float x, float y, unsigned rgba)) {
    int k = (int)(left / p->every), count = 0;
    if (k * p->every > left) --k; /* The multiple at or before left. */
    for (float x = k * p->every; x < right; x += p->every) {
        float s = x < left ? left : x, e = x + p->dash > right ? right : x + p->dash;
        if (s >= e) continue;
        if (vertex) {
            vertex(s, y, rgba);
            vertex(e, y, rgba);
        }
        count += 2;
    }
    return count;
}

#endif
