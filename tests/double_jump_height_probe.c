/* The events' Double Jump Height, for tests/test_double_jump_height_gecko.py to
 * hold the Gecko code to: src/jump_lines.h's own measuring, tracking and ready
 * rules, run on the same FighterData the test gives the code. TestStep is
 * Grabs-ercise's TrackLines (measure, then track, after the fighters move), and
 * TestLines is JumpLines_DrawDoubleJump's choice of heights, dots and shades,
 * without the drawing. */
#include "../src/jump_lines.h"

static JumpLines lines;

void TestReset(void) { JumpLines_Reset(&lines); }

void TestStep(FighterData *ft) {
    JumpLines_Measure(&lines, ft);
    JumpLines_Track(&lines, ft);
}

/* How many lines show, 0 to 2, in the order JumpLines_DrawDoubleJump draws
 * them: each one's height in ys, which jump's dots (PeakDots) it's in in jumps
 * and its shade in shades. */
int TestLines(FighterData *ft, float *ys, int *jumps, int *shades) {
    int count = 0;
    if (lines.frozen) {
        ys[count] = lines.held;
        jumps[count] = lines.held_jump;
        shades[count++] = SHADE_DARK;
    }
    if (JumpLines_Ready(ft)) {
        ys[count] = JumpLines_DoubleJumpLine(&lines, ft);
        jumps[count] = JumpLines_NextJump(ft);
        shades[count++] = SHADE_BASE;
    }
    return count;
}
