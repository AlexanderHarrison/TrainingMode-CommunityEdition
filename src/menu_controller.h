#ifndef TM_MENU_CONTROLLER_H
#define TM_MENU_CONTROLLER_H

/* Portable cursor rules shared by both event menus and their tests.
 * Index -1 is the tab/page selector. Values change one step, or
 * MENU_NUMBER_STEP on a number row with the C-stick or D-pad. */

/* HSD's master pad reports the C-stick as direction bits too (the decomp's
 * HSD_PadADConvert), so it presses and repeats like the control stick. */
#define HSD_BUTTON_CSTICK_LEFT 0x400000
#define HSD_BUTTON_CSTICK_RIGHT 0x800000
#define MENU_NUMBER_STEP 10

static inline int MenuController_Move(int index, int count, int selector, int direction)
{
    int first = selector ? -1 : 0;
    int span = count - first;
    if (span <= 0) return first;
    if (index < first || index >= count) index = first;
    return first + (index - first + (direction < 0 ? span - 1 : 1)) % span;
}

/* Moves value by step, stopping at the ends of minimum..minimum + count - 1. */
static inline int MenuController_Step(int value, int minimum, int count, int step)
{
    if (count <= 0) return minimum;
    int maximum = minimum + count - 1;
    value += step;
    return value < minimum ? minimum : value > maximum ? maximum : value;
}

/* C-stick or D-pad left/right on a number (OPTKIND_INT) row: -10, +10 or 0.
 * The control stick still steps by 1. */
static inline int MenuController_NumberStep(int buttons)
{
    return buttons & (HSD_BUTTON_CSTICK_LEFT | HSD_BUTTON_DPAD_LEFT) ? -MENU_NUMBER_STEP
        : buttons & (HSD_BUTTON_CSTICK_RIGHT | HSD_BUTTON_DPAD_RIGHT) ? MENU_NUMBER_STEP : 0;
}

static inline int MenuController_Scroll(int first, int index, int count, int visible)
{
    int maximum = count > visible ? count - visible : 0;
    if (index >= 0) {
        if (index < first) first = index;
        if (index >= first + visible) first = index - visible + 1;
    }
    if (first < 0) first = 0;
    return first > maximum ? maximum : first;
}

#endif
