#ifndef TM_PEAK_DASHES_H
#define TM_PEAK_DASHES_H
/* Hop Peak Lines are dashed (T11), so these heights in the air read apart from
 * Threat Range Lines, which are solid on the floors. Each dash is PEAK_DASH
 * long and starts at a multiple of PEAK_DASH_EVERY in x, cut to the line, so
 * the dashes line up from floor to floor and stay put as the camera moves.
 * Shared by src/laser_lines.h and the Whole Cast Hop Peak Lines Gecko code;
 * the Fox and Falco Hop Peak Lines codes (hop-peak-lines.inc) do the same in
 * assembly. It includes nothing, since the Gecko code is freestanding. */
#define PEAK_DASH 4.f
#define PEAK_DASH_EVERY 6.f

/* The dashes of the line from left to right at y, each one's two ends to
 * vertex(x, y, rgba) if there is one, left first. Returns how many vertices. */
static inline int PeakDashes(float left, float right, float y, unsigned rgba,
                             void (*vertex)(float x, float y, unsigned rgba)) {
    int k = (int)(left / PEAK_DASH_EVERY), count = 0;
    if (k * PEAK_DASH_EVERY > left) --k; /* The multiple at or before left. */
    for (float x = k * PEAK_DASH_EVERY; x < right; x += PEAK_DASH_EVERY) {
        float s = x < left ? left : x, e = x + PEAK_DASH > right ? right : x + PEAK_DASH;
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
