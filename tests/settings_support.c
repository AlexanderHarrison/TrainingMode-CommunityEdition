/* Freestanding memory routines and observability for the PowerPC test image. */
#include "../src/events.h"
#include "../src/ledgedash_logic.h"
#include "../src/osd_context.h"
#include "../src/osd_layout.h"
#include <stddef.h>

/* The freestanding service fixture has no active native Under Fire event.
 * Its production implementation is exercised via the relocated shared DAT. */
void UnderFire_Timing(FighterData *fighter, int phase, int next) { }

void memcpy(void *dst, const void *src, int size) {
    unsigned char *d = dst;
    const unsigned char *s = src;
    while (size--) *d++ = *s++;
}
void memset(void *dst, int value, int size) {
    unsigned char *d = dst;
    while (size--) *d++ = value;
}
int strcpy(const char *target, const char *in) { char *out=(char *)target; while ((*out++ = *in++)); return (int)(uintptr_t)target; }
int strlen(const char *in) { int count=0; while(in[count])++count; return count; }
/* Freestanding integer formatting. Native font conversion is executed from
 * the input DOL with the actual assembled converter hook under Unicorn. */
int sprintf(char *out, const char *format, ...) {
    va_list args; va_start(args, format);
    char *start = out;
    while (*format) {
        if (format[0] == '%' && format[1] == 'd') {
            int value = va_arg(args, int); unsigned number;
            if (value < 0) { *out++ = '-'; number = -(unsigned)value; } else number = value;
            char digits[12]; unsigned count = 0;
            do { digits[count++] = '0' + number % 10; number /= 10; } while (number);
            while (count) *out++ = digits[--count];
            format += 2;
        } else if (format[0] == '%' && format[1] == 's') {
            const char *text = va_arg(args, const char *);
            while (*text) *out++ = *text++;
            format += 2;
        } else *out++ = *format++;
    }
    *out = 0; va_end(args); return out - start;
}
int TestDirty(void) { return stc_memcard_state->memcard_changed; }
/* events.c's map: only the seven events that save a high score have a slot. */
unsigned Events_ScoreIndex(unsigned page, unsigned event) {
    if (page == 0) return event < 5 && event != 3 ? event : UINT32_MAX;
    if (page == 1) return event == 5 || event == 8 || event == 10 ? 5 + event : UINT32_MAX;
    return UINT32_MAX;
}
unsigned Events_HomeEvent(unsigned page, unsigned event) { (void)page; return event; } /* No All Events here. */
/* events.c's color slots are a fixed list; here each page's events take 16
 * slots in turn, and the fifth page, All Events, has none. */
int Events_ColorSlot(unsigned page, unsigned event) { return page < 4 && event < 16 ? (int)(page * 16 + event) : -1; }
/* The real colors come from events.c's descriptors (tests/test_all_events.py). */
uint32_t Events_NameColor(unsigned page, unsigned event) { (void)page; (void)event; return 0; }
unsigned test_character_steps; /* Each hook call's step + 1, a nibble each. */
void TestEventCharacters(unsigned step) {
    test_character_steps = test_character_steps << 4 | (step + 1);
    if (step != TM_CHARACTERS_OPEN) Settings_Characters(step, -1, -1, 1, 0);
}
int TestTextCopyFormat(char *out, int limit, const char *format, void *args) {
    /* Native SetText fixture inputs are already formatted, as in the timing
     * builder. Keep native conversion, buffer shifting and setters real. */
    char *start = out;
    while (*format) *out++ = *format++;
    *out = 0;
    return out - start;
}
void TestClearDirty(void) { stc_memcard_state->memcard_changed = 0; }
int TestTimingArgument(int tag, int queue, int color, const char *format, ...) {
    va_list args;
    va_start(args, format);
    int result = OSD_ReadMessageTimingArgument(args, tag);
    va_end(args);
    return result;
}

static Text style_text;
static MsgData style_message;
static GOBJ style_object;
static uint32_t style_colors[8];
static float style_scales[8][2], style_positions[8][2];
static char style_strings[8][112];
static struct { Text text; char body[9][128]; float pos[9][2], scale[9][2]; int live, count; } layout_texts[32];
static struct { GOBJ object; JOBJ joint; MsgData message; Text text; int live; } layout_results[32];
static unsigned layout_freed, layout_recent;
static int layout_pause;
static int layout_text_index(Text *text) {
    for (unsigned i = 0; i < countof(layout_texts); ++i) if (&layout_texts[i].text == text) return i;
    return -1;
}
static int style_count, wait_frame, wait_tag;
static unsigned stick_draws;
static float stick_x, stick_y;
static Vec2 stick_direction;
void OSD_DrawStickDiagram(Text *text, float x, float y, Vec2 direction) {
    ++stick_draws; stick_x = x; stick_y = y; stick_direction = direction;
}
void TestStyleStick(unsigned lines, unsigned owned) {
    style_message.stick_angle = 1; style_message.line_count = lines;
    style_message.layout_owned = owned;
    style_message.stick_direction = (Vec2){-1.f, -.3f};
    stick_draws = 0;
}
unsigned TestStickDraws(void) { return stick_draws; }
int TestStickPosition(unsigned axis) { return axis ? stick_y : stick_x; }
int TestStickDirection(unsigned axis) { return (axis ? stick_direction.Y : stick_direction.X) * 1000; }
int TestStickTip(int x, int y, unsigned axis) {
    float tx, ty; OSD_StickTip(x, y, &tx, &ty);
    return (axis ? ty : tx) * 10000;
}
static const char *wait_label;
static GOBJ wait_object;
static int wave_frame, wave_hop;
static int retire_queue = -1, retire_id = -1;
void Message_Retire(int queue, int settings_id) { retire_queue = queue; retire_id = settings_id; }
int TestRetired(void) { return retire_queue < 0 ? -1 : retire_queue * 64 + retire_id; }
int TestStyleBlank(void) { return style_message.timing_blank; }
GOBJ *Message_Display(int tag, int queue, int color, char *format, ...) {
    va_list args; va_start(args, format);
    unsigned id = OSD_MessageSettings(tag);
    OSDContext_Result(queue, id);
    if (OSD_MessagePointerFirst(tag)) {
        wait_label = va_arg(args, const char *); wait_frame = va_arg(args, int);
    } else {
        wait_frame = va_arg(args, int);
        wait_label = id == 16 ? va_arg(args, const char *) : "Jump Out Of Shine";
        if (id == 0) {
            wave_frame = wait_frame;
            (void)va_arg(args, double);
            (void)va_arg(args, const char *);
            wave_hop = va_arg(args, int);
        } else if (id == 8 && OSD_MessageKind(tag) == 64) {
            wave_frame = wait_frame;
            (void)va_arg(args, const char *);
            wave_hop = va_arg(args, int);
        }
    }
    va_end(args); wait_tag = tag;
    style_message = (MsgData){.text = &style_text, .settings_id = id, .timing_frame = wait_frame,
        .timing_subtext = OSD_MessageLine(tag), .timing_best = OSD_MessageBestFrame(tag),
        .timing_prefix = -1, .queue_num = queue};
    wait_object.userdata = &style_message;
    style_count = id == 0 ? 3 : 2;
    return &wait_object;
}
int TestWaveFrame(void) { return wave_frame; }
int TestWaveHop(void) { return wave_hop; }
void TestShineBefore(unsigned slot) { OSD_ShineBeforeIASA(Fighter_GetSubcharGObj(slot/2,slot&1)); }
void TestShineAfter(unsigned slot) { OSD_ShineAfterIASA(Fighter_GetSubcharGObj(slot/2,slot&1)); }
void TestStyleTurn(int first_turn, int second_turn) { style_message.timing_turn = first_turn; style_message.timing_second_turn = second_turn; }
int TestStyleEncoded(void) { return style_message.timing_encoded; }

int TestWaitFrame(void) { return wait_frame; }
unsigned TestWaitLabelChar(unsigned i) { return wait_label ? wait_label[i] : 0; }
void TestWaitClear(void) { wait_frame = wait_tag = 0; wait_label = 0; retire_queue = retire_id = -1; }
void TestWaitDisplay(unsigned slot) { OSD_ActOutWait(Fighter_GetSubcharGObj(slot / 2, slot & 1)); }
int TestWaitTag(void) { return wait_tag; }
void TestContextStep(TMOSDContext *context, unsigned frame, int *sample) {
    TMOSDContext_Step(context, frame, sample[0],sample[1],sample[2],sample[3],sample[4],sample[5],sample[6],sample[7]);
}
void TestContextTick(unsigned slot, unsigned frame) {
    stc_match->time_frames = frame; OSDContext_Tick(Fighter_GetSubcharGObj(slot / 2, slot & 1)->userdata);
}
static unsigned backgrounds;
static Text editor_left, editor_right;
static uint8_t editor_data[0x50];
static const char *editor_choices[29];
static const char *editor_labels[29];
static JOBJ editor_roots[2], editor_joints[29];
static uint32_t editor_colors[29];
static float editor_scales[29][2];
static int editor_row(Text *text, int subtext) {
    if (subtext < 1) return -1;
    if (text == &editor_left && subtext <= 15) return subtext - 1;
    if (text == &editor_right && subtext <= 14) return subtext + 14;
    return -1;
}
void Text_SetText(Text *text, int subtext, const char *format, ...) {
    int layout_index = layout_text_index(text);
    if (layout_index >= 0 && (unsigned)subtext < 9) {
        va_list args; va_start(args, format);
        char *out = layout_texts[layout_index].body[subtext];
        while (*format) {
            if (format[0] == '%' && format[1] == 's') {
                const char *in = va_arg(args, const char *); while (*in) *out++ = *in++; format += 2;
            } else if (format[0] == '%' && format[1] == 'd') {
                out += sprintf(out, "%d", va_arg(args, int)); format += 2;
            } else *out++ = *format++;
        }
        *out = 0; va_end(args); return;
    }
    int row = editor_row(text, subtext);
    if (text == &style_text && (unsigned)subtext < 8) {
        /* Capture format and integer args without depending on a host libc. */
        unsigned i = 0; while (format[i] && i < 111) { style_strings[subtext][i] = format[i]; ++i; }
        style_strings[subtext][i] = 0;
    }
    if (row < 0) return;
    if (!format[0]) { editor_choices[row] = ""; editor_labels[row] = ""; return; }
    va_list args;
    va_start(args, format);
    editor_labels[row] = va_arg(args, const char *);
    editor_choices[row] = va_arg(args, const char *);
    va_end(args);
}
void Text_SetScale(Text *text, int subtext, float x, float y) {
    int i=layout_text_index(text); if(i>=0 && (unsigned)subtext<9){layout_texts[i].scale[subtext][0]=x;layout_texts[i].scale[subtext][1]=y;}
    if (text == &style_text && (unsigned)subtext < 8) { style_scales[subtext][0] = x; style_scales[subtext][1] = y; }
    int row = editor_row(text, subtext);
    if (row >= 0) { editor_scales[row][0] = x; editor_scales[row][1] = y; }
}
void Text_SetPosition(Text *text, int subtext, float x, float y) {
    int i=layout_text_index(text); if(i>=0 && (unsigned)subtext<9){layout_texts[i].pos[subtext][0]=x;layout_texts[i].pos[subtext][1]=y;}
    if (text == &style_text && (unsigned)subtext < 8) { style_positions[subtext][0] = x; style_positions[subtext][1] = y; }
}
int Text_AddSubtext(Text *text, float x, float y, char *format, ...) {
    int i = layout_text_index(text);
    int subtext = i >= 0 ? layout_texts[i].count++ : style_count++;
    Text_SetPosition(text, subtext, x, y); Text_SetText(text, subtext, format);
    return subtext;
}
void TestStyleFormat(unsigned hitlag, int inline_layout, int y) {
    style_message.timing_hitlag = hitlag; OSD_FormatTiming(&style_message, inline_layout, y);
}
void TestStyleKind(int kind) { style_message.kind = kind; }
unsigned TestStyleStringChar(unsigned line, unsigned index) { return style_strings[line][index]; }
int TestStyleScale100(unsigned line) { return style_scales[line][0] * 100 + 0.5f; }
int TestStylePrefix(void) { return style_message.timing_prefix; }
int TestStyleTimingLine(void) { return style_message.timing_subtext; }
int TestStyleX(unsigned line) { return style_positions[line][0]; }
int TestStyleY(unsigned line) { return style_positions[line][1]; }
void Text_SetColor(Text *text, int subtext, GXColor *color) {
    int row = editor_row(text, subtext);
    if (row >= 0)
        editor_colors[row] = ((uint32_t)color->r << 24) | ((uint32_t)color->g << 16) |
                             ((uint32_t)color->b << 8) | color->a;
    if ((unsigned)subtext < 8)
        style_colors[subtext] = ((uint32_t)color->r << 24) | ((uint32_t)color->g << 16) |
                                ((uint32_t)color->b << 8) | color->a;
}
static void TestShieldNativeDraw(GOBJ *gobj, int pass);
void GXLink_Common(GOBJ *gobj, int pass) { backgrounds++; TestShieldNativeDraw(gobj, pass); }
void TestStyleInit(int id, int frame, int line, int best) {
    memset(&style_text, 0, sizeof(style_text));
    memset(&style_message, 0, sizeof(style_message));
    memset(style_colors, 0, sizeof(style_colors));
    memset(style_scales, 0, sizeof(style_scales)); memset(style_strings, 0, sizeof(style_strings));
    style_count = 3; style_message.timing_prefix = -1;
    backgrounds = 0;
    style_message.text = &style_text;
    style_message.settings_id = id;
    style_message.timing_frame = frame;
    style_message.timing_subtext = line;
    style_message.timing_best = best;
    style_object.userdata = &style_message;
}
void TestStyleCallerColor(int subtext, uint32_t color) { style_colors[subtext] = color; }
void TestStyleQueue(int queue) { style_message.queue_num = queue; }
void TestStyleDraw(void) { OSD_MessageGX(&style_object, 2); }
uint32_t TestStyleColor(int subtext) { return style_colors[subtext]; }
uint32_t TestStyleResultColor(void) { return OSD_ResultColor(&style_message); }
int TestStyleHidden(void) { return style_text.hidden; }
unsigned TestStyleBackgrounds(void) { return backgrounds; }
void TestEditorInit(void) {
    memset(editor_data, 0, sizeof(editor_data));
    memset(editor_choices, 0, sizeof(editor_choices));
    memset(editor_joints, 0, sizeof(editor_joints));
    memset(editor_roots, 0, sizeof(editor_roots));
    editor_roots[0].child = &editor_joints[0];
    editor_roots[1].child = &editor_joints[15];
    for (int i = 0; i < 28; ++i)
        if (i != 14) editor_joints[i].sibling = &editor_joints[i + 1];
    *(JOBJ **)(editor_data + 0x2C) = &editor_roots[0];
    *(JOBJ **)(editor_data + 0x34) = &editor_roots[1];
    *(Text **)(editor_data + 0x40) = &editor_left;
    *(Text **)(editor_data + 0x44) = &editor_right;
    OSD_EditorInit(editor_data);
}
int TestEditorInput(unsigned buttons, unsigned row) {
    *(volatile uint16_t *)0x804A04F2 = row; /* Native input always applies to the cursor row. */
    return OSD_EditorInput(editor_data, buttons, row);
}
/* Native "entry finished" pass after a page switch: Texts are recreated, then init. */
void TestEditorReload(void) {
    /* Native end-of-entry clears HIDDEN on both columns; the next input re-hides gaps. */
    for (unsigned i = 0; i < 29; ++i) editor_joints[i].flags &= ~JOBJ_HIDDEN;
    *(Text **)(editor_data + 0x40) = &editor_left;
    *(Text **)(editor_data + 0x44) = &editor_right;
    OSD_EditorInit(editor_data);
}
unsigned TestEditorByte(unsigned offset) { return editor_data[offset]; }
unsigned TestEditorTextPtr(unsigned column) { return *(uint32_t *)(editor_data + 0x40 + column * 4); }
unsigned TestEditorCache(unsigned row) { return editor_data[row + 2]; }
void TestEditorAnimate(unsigned row) { editor_data[row + 2] = *(volatile uint8_t *)0x804A04F4; }
unsigned TestEditorChoiceChar(unsigned row, unsigned offset) { return editor_choices[row][offset]; }
uint32_t TestEditorColor(unsigned row) { return editor_colors[row]; }
unsigned TestEditorLabelChar(unsigned row, unsigned offset) { return editor_labels[row][offset]; }
unsigned TestEditorHidden(unsigned row) { return !!(editor_joints[row].flags & JOBJ_HIDDEN); }
/* A row's text scale in hundredths, axis 0 x / 1 y. */
int TestEditorScale100(unsigned row, unsigned axis) { return (int)(editor_scales[row][axis & 1] * 100.0f + 0.5f); }

static GOBJ cue_manager, cue_objects[12];
static FighterData cue_data[12];
static ftCommonData cue_common;
static Playerblock cue_players[6];
static int cue_active[12];
static float cue_lengths[12];
static void (*cue_early)(GOBJ *), (*cue_input)(GOBJ *), (*cue_late)(GOBJ *);
static void (*trail_think)(GOBJ *), (*trail_draw)(GOBJ *, int), (*trail_behind)(GOBJ *, int);
static int trail_behind_link = -1; /* Hitbox Trails Behind's GX link and priority. */
static int trail_behind_priority = -1;
static int trail_spheres;
static unsigned trail_alpha; /* The last trail capsule's alpha. */
static GOBJ *trail_lookup[64];
static GOBJ shield_objects[4];
static Effect shield_effects[4];
static JOBJ shield_joints[4][8];
static DOBJ shield_dobjs[4][7];
static MOBJ shield_mobjs[4][7];
static TOBJ shield_tobjs[4][7][2];
static struct _HSD_TObjTev shield_tevs[4][7][2];
static u32 shield_draw_colors[4][7][2][2];
static unsigned shield_draw_count[4];
static void TestShieldNativeDraw(GOBJ *object, int pass) {
    unsigned which = object - shield_objects;
    if (which >= 4) return;
    ++shield_draw_count[which];
    for (unsigned node = 0; node < 7; ++node)
        for (unsigned texture = 0; texture < 2; ++texture) {
            struct _HSD_TObjTev *tev = shield_tobjs[which][node][texture].tev;
            shield_draw_colors[which][node][texture][0] = tev ? *(u32 *)&tev->constant : 0;
            shield_draw_colors[which][node][texture][1] = tev ? *(u32 *)&tev->tev0 : 0;
        }
}
void TestShieldInit(unsigned which, unsigned owner, int shield) {
    GOBJ *object = &shield_objects[which];
    object->next = trail_lookup[MATCHPLINK_EFFECT1];
    trail_lookup[MATCHPLINK_EFFECT1] = object;
    object->gx_cb = GXLink_Common;
    object->userdata = &shield_effects[which];
    object->hsd_object = &shield_joints[which][0];
    shield_effects[which].gobj = object;
    shield_effects[which].parent = &cue_objects[owner];
    shield_effects[which].callback = (void *)(shield ? 0x8005FAB8 : 0x8005FCD8);
    shield_joints[which][0].child = &shield_joints[which][1];
    for (unsigned node = 0; node < 7; ++node) {
        shield_joints[which][node+1].dobj = &shield_dobjs[which][node];
        if (node < 6) shield_joints[which][node+1].sibling = &shield_joints[which][node+2];
        shield_dobjs[which][node].mobj = &shield_mobjs[which][node];
        shield_mobjs[which][node].tobj = &shield_tobjs[which][node][0];
        shield_tobjs[which][node][0].next = &shield_tobjs[which][node][1];
        for (unsigned texture = 0; texture < 2; ++texture) {
            shield_tobjs[which][node][texture].tev = &shield_tevs[which][node][texture];
            shield_tevs[which][node][texture].constant = (GXColor){255,255,255,90+node};
            shield_tevs[which][node][texture].tev0 = (GXColor){255,80,80,40+texture};
        }
    }
}
void TestShieldSharedMaterial(unsigned which) {
    shield_tobjs[which][1][0].tev = shield_tobjs[which][0][0].tev;
}
void TestShieldMissingMaterial(unsigned which) {
    shield_dobjs[which][1].mobj = 0;
    shield_tobjs[which][2][0].tev = 0;
}
uintptr_t TestShieldMaterials(unsigned which) { return (uintptr_t)&shield_tevs[which]; }
void TestShieldDraw(unsigned which) { shield_objects[which].gx_cb(&shield_objects[which],2); }
u32 TestShieldColor(unsigned which, unsigned node, unsigned texture, unsigned reg) {
    return shield_draw_colors[which][node][texture][reg];
}
unsigned TestShieldWrapped(unsigned which) { return shield_objects[which].gx_cb != GXLink_Common; }
unsigned TestShieldDrawCount(unsigned which) { return shield_draw_count[which]; }
static uint32_t cue_draw_colors[12];
static unsigned cue_draw_flags[12];
static unsigned cue_draw_count[12];
GOBJ *GObj_Create(int entity_class, int p_link, int p_priority) { return &cue_manager; }
GOBJProc *GObj_AddProc(GOBJ *gobj, void *callback, int priority) {
    if (priority == 0) cue_early = callback;
    if (priority == 3) cue_input = callback;
    if (priority == 23) cue_late = callback;
    if (priority == 22) trail_think = callback;
    return 0;
}
void GObj_AddGXLink(GOBJ *gobj, void *callback, int link, int priority) {
    if (link == 5) trail_draw = callback;
    if (link == 4) { trail_behind = callback; trail_behind_link = link; trail_behind_priority = priority; }
}
void Develop_DrawSphere(float size, Vec3 *a, Vec3 *b, GXColor *diffuse, GXColor *ambient) { ++trail_spheres; trail_alpha = diffuse->a; }
/* Native: Playerblock.gobj[isTransformed[sub]]. Zelda/Sheik swap the indexes. */
GOBJ *Fighter_GetSubcharGObj(int ply, int sub) {
    unsigned slot = ply >= 0 && ply < 6 && sub >= 0 && sub < 2 ? ply * 2 + cue_players[ply].isTransformed[sub] : 12;
    return slot < 12 && cue_active[slot] ? &cue_objects[slot] : 0;
}
Playerblock *Fighter_GetPlayerblock(int ply) { return ply >= 0 && ply < 6 ? &cue_players[ply] : 0; }
int Fighter_GetIntangibleFrames(GOBJ *gobj) {
    FighterData *data = gobj->userdata;
    int status = (*(u8 *)((u8 *)data + 0x221D) & 2) ? 1 : 0;
    if (data->hurt.kind_script > status) status = data->hurt.kind_script;
    if (data->hurt.kind_game > status) status = data->hurt.kind_game;
    return status;
}
float Fighter_GetCurrentAnimLength(GOBJ *gobj) { return cue_lengths[gobj - cue_objects]; }
static void TestCueNativeDraw(GOBJ *gobj, int pass) {
    unsigned slot = gobj - cue_objects;
    cue_draw_count[slot]++;
    FighterData *data = gobj->userdata;
    /* Execute the actual native chooser (installed by the PPC test machine),
     * rather than assuming the slot that the adapter is supposed to select. */
    ColorOverlay *selected = ((ColorOverlay *(*)(FighterData *))0x800C0658)(data);
    GXColor color = selected->hex;
    cue_draw_colors[slot] = ((u32)color.r << 24) | ((u32)color.g << 16) | ((u32)color.b << 8) | color.a;
    cue_draw_flags[slot] = (data->color[0].color_enable << 2) | (data->color[1].color_enable << 1) | data->color[2].color_enable;
}
void TestCueInit(void) {
    ActionCues_SceneChange();
    memset(cue_data, 0, sizeof(cue_data));
    memset(cue_objects, 0, sizeof(cue_objects));
    memset(cue_active, 0, sizeof(cue_active));
    memset(cue_draw_count, 0, sizeof(cue_draw_count));
    memset(cue_players, 0, sizeof(cue_players));
    memset(trail_lookup, 0, sizeof(trail_lookup));
    *stc_gobj_lookup = trail_lookup;
    memset(shield_objects, 0, sizeof(shield_objects));
    memset(shield_effects, 0, sizeof(shield_effects));
    memset(shield_joints, 0, sizeof(shield_joints));
    memset(shield_dobjs, 0, sizeof(shield_dobjs));
    memset(shield_mobjs, 0, sizeof(shield_mobjs));
    memset(shield_tobjs, 0, sizeof(shield_tobjs));
    memset(shield_tevs, 0, sizeof(shield_tevs));
    memset(shield_draw_count, 0, sizeof(shield_draw_count));
    *stc_ftcommon = &cue_common;
    cue_common.lcancel_input_window = 7; cue_common.x260 = 60;
    cue_common.x3b8 = 30; /* CaptureJump's first actionable frame count. */
    for (unsigned slot = 0; slot < 12; ++slot) {
        cue_objects[slot].userdata = &cue_data[slot];
        cue_objects[slot].gx_cb = TestCueNativeDraw;
        cue_data[slot].ply = slot / 2; cue_data[slot].flags.ms = slot & 1;
        cue_data[slot].state_id = ASID_WAIT;
        cue_data[slot].state.rate = 1;
        cue_lengths[slot] = 40;
        cue_players[slot / 2].gobj[slot & 1] = &cue_objects[slot];
        cue_players[slot / 2].isTransformed[slot & 1] = slot & 1;
    }
    stc_match->time_frames = 0;
    ActionCues_MatchStart();
}
uintptr_t TestCueData(unsigned slot) { return (uintptr_t)&cue_data[slot]; }
static const TMTrailAPI test_trail_api = {Trails_Configure, Trails_Clear, Trails_SetOverride};
static const TMSettingsAPI test_trail_settings = {Settings_Get, Settings_Set, Settings_Status};
static EventVars test_trail_vars;
static void TestTrailTangibility(const s16 *option) {}
static const void *TestTrailCarryTake(u32 tag, u32 size) { return 0; } /* No Change Stage restart. */
void TestTrailInit(void) {
    TestCueInit();
    *stc_gobj_lookup = trail_lookup;
    memset(trail_lookup,0,sizeof(trail_lookup));
    Trails_SceneChange(); Trails_MatchStart();
    test_trail_vars.trails=&test_trail_api;
    test_trail_vars.settings=&test_trail_settings;
    test_trail_vars.set_tangibility_overlay=TestTrailTangibility;
    test_trail_vars.carry_take=TestTrailCarryTake;
    *event_vars_ptr_loc=&test_trail_vars;
}
void TestTrailHit(int active) {
    cue_active[0]=1;
    cue_data[0].hitbox[0].active=active;
    cue_data[0].hitbox[0].size=2;
    cue_data[0].hitbox[0].dmg=8;
}
void TestTrailTick(unsigned frame) { stc_match->time_frames=frame; trail_think(&cue_manager); }
int TestTrailDraw(void) { trail_spheres=0; trail_draw(&cue_manager,2); return trail_spheres; }
/* Spheres the normal link (5) or Behind's (4) draws on one pass, as the match camera calls them. */
int TestTrailDrawLink(int behind, int pass) {
    trail_spheres=0;
    void (*draw)(GOBJ *, int) = behind ? trail_behind : trail_draw;
    if (draw) draw(&cue_manager,pass);
    return trail_spheres;
}
int TestTrailBehindLink(void) { return trail_behind_link * 1000 + trail_behind_priority; }
int TestTrailAlpha(void) { return trail_alpha; }
uintptr_t TestCueObject(unsigned slot) { return (uintptr_t)&cue_objects[slot]; }
void TestCueState(unsigned slot, int state, int frame, int end, int rate100) {
    cue_active[slot] = 1;
    cue_data[slot].state_id = state;
    cue_data[slot].state.frame = frame;
    cue_data[slot].state.rate = rate100 / 100.0f;
    cue_lengths[slot] = end;
}
void TestCueLanding(unsigned slot, int lag, int allow_interrupt) {
    cue_data[slot].attr.normal_landing_lag = lag;
    cue_data[slot].state_var.state_var1 = allow_interrupt;
}
/* A state's frame count in state_var1, a float there (CaptureJump's). */
void TestCueHeld(unsigned slot, int frames) {
    float held = frames;
    memcpy(&cue_data[slot].state_var.state_var1, &held, sizeof(held));
}
void TestCueFrozen(unsigned slot, int frozen) { cue_data[slot].flags.hitlag = frozen; cue_data[slot].flags.freeze = frozen; }
void TestCueIASA(unsigned slot, int ready) { cue_data[slot].flags.past_iasa = ready; }
void TestCueKind(unsigned slot, int kind) { cue_data[slot].kind = kind; }
/* Full Charge B Moves: a charge character's special attributes, a buffer the
 * test fills at the game's offsets, Kirby's copy ability (fighter var 0xC),
 * and an animation callback that counts its calls and the state's first
 * variable (the held count) when it runs. */
static u8 cue_special[12][0x400];
static int cue_anim_calls[12], cue_anim_count[12];
static void TestCueAnim(GOBJ *gobj) {
    unsigned slot = gobj - cue_objects;
    ++cue_anim_calls[slot];
    cue_anim_count[slot] = *(s32 *)((u8 *)gobj->userdata + 0x2340);
}
uintptr_t TestCueCharger(unsigned slot, int kind, int copy) {
    FighterData *data = &cue_data[slot];
    data->kind = kind;
    if (kind == FTKIND_KIRBY) *(s32 *)((u8 *)data + 0x222C + 0xC) = copy;
    memset(cue_special[slot], 0, sizeof(cue_special[slot]));
    data->special_attributes = cue_special[slot];
    data->cb.Anim = TestCueAnim;
    cue_anim_calls[slot] = cue_anim_count[slot] = 0;
    return (uintptr_t)cue_special[slot];
}
int TestCueAnimCalls(unsigned slot) { return cue_anim_calls[slot]; }
int TestCueAnimCount(unsigned slot) { return cue_anim_count[slot]; }
/* A charging projectile in the item list: its kind, and its max charge (its
 * special attribute 0x4, param_ext[1]). Returns the charge's address. */
static GOBJ charge_items[4];
static ItemData charge_item_data[4];
static itData charge_item_desc[4];
static float charge_item_params[4][2];
uintptr_t TestChargeItem(unsigned which, int kind, int max100) {
    GOBJ *object = &charge_items[which];
    ItemData *item = &charge_item_data[which];
    object->userdata = item;
    object->next = trail_lookup[MATCHPLINK_ITEM];
    trail_lookup[MATCHPLINK_ITEM] = object;
    item->kind = kind;
    item->itData = &charge_item_desc[which];
    charge_item_desc[which].param_ext = charge_item_params[which];
    charge_item_params[which][1] = max100 / 100.0f;
    return (uintptr_t)&item->item_var.var2;
}
/* Vanilla NTSC 1.02 Fox or Falco: the jump, drift, side-B and ledge-grab
 * numbers scripts/sweetspot_dj_platforms.py reads from the ISO. */
static float cue_spacie_special[0x44 / sizeof(float)];
void TestCueSpacie(unsigned slot, int falco) {
    FighterData *fp = &cue_data[slot];
    fp->kind = falco ? FTKIND_FALCO : FTKIND_FOX;
    fp->attr.jump_v_initial_velocity = falco ? 4.1f : 3.68f;
    fp->attr.air_jump_v_multiplier = falco ? .94f : 1.2f;
    fp->attr.air_jump_h_multiplier = falco ? .94f : .9f;
    fp->attr.gravity = falco ? .17f : .23f;
    fp->attr.aerial_drift_stick_mult = falco ? .05f : .06f;
    fp->attr.aerial_drift_base = .02f;
    fp->attr.aerial_drift_max = .83f;
    fp->attr.aerial_friction = .02f;
    fp->attr.horizontal_air_mobility_constant = falco ? 4 : 3;
    fp->attr.model_scaling = falco ? 1.1f : .96f;
    fp->scale.Y = 1;
    cue_spacie_special[0x3C / sizeof(float)] = 2;    /* Aerial side-B end speed */
    cue_spacie_special[0x40 / sizeof(float)] = .07f; /* and its decay. */
    fp->special_attributes = cue_spacie_special;
    fp->coll_data.cliffgrab_y_offset = 13;
    fp->coll_data.cliffgrab_height = 9;
}
void TestEventGFX(uintptr_t start) { test_trail_vars.GFX_Start = (void *)start; }
void TestCueInstance(unsigned slot, unsigned instance) { cue_data[slot].atk_instance = instance; }
void TestCueTimers(unsigned slot, int state_frame, int iasa_frames) {
    cue_data[slot].TM.state_frame = state_frame; cue_data[slot].TM.iasa_frames = iasa_frames;
}
void TestCueSpawn(unsigned slot, int spawn, int dead) {
    cue_data[slot].spawn_num = spawn; cue_data[slot].flags.dead = dead;
}
void TestCueInputTimer(unsigned slot, int timer) { cue_data[slot].input.timer_trigger_any_ignore_hitlag = timer; }
void TestCueHitstun(unsigned slot, int hitstun) { cue_data[slot].flags.hitstun = hitstun; }
void TestCuePrevious(unsigned slot, int state) { cue_data[slot].TM.state_prev[0] = state; }
unsigned TestCueDrawCount(unsigned slot) { return cue_draw_count[slot]; }
int TestCueWrapped(unsigned slot) { return cue_objects[slot].gx_cb != TestCueNativeDraw; }
void TestCueLocal(unsigned slot, unsigned rgba) {
    GXColor color = {rgba >> 24, rgba >> 16, rgba >> 8, rgba};
    ActionCues_SetLocalOverlay(&cue_objects[slot], rgba ? &color : 0);
}
void TestCueProtection(unsigned slot, int script, int game, int armor100) {
    cue_data[slot].hurt.kind_script = script; cue_data[slot].hurt.kind_game = game;
    cue_data[slot].dmg.armor = armor100 / 100.0f;
}
void TestCueCapsules(unsigned slot, int num, int state) {
    cue_data[slot].hurt_num = num;
    for (unsigned i = 0; i < countof(cue_data[slot].hurtbox); ++i) cue_data[slot].hurtbox[i].state = state;
}
void TestCueCapsule(unsigned slot, unsigned index, int state) { cue_data[slot].hurtbox[index].state = state; }
void TestCueBone(unsigned slot, unsigned index, int bone) { cue_data[slot].hurtbox[index].bone_index = bone; }
/* The protection the engine counts down: the ledge and respawn timers, the
 * 0x2221 0x80 hold, and starman (star < 0: none; 0: no timer; n: n frames). */
void TestCueEngine(unsigned slot, int ledge, int respawn, int held, int star) {
    FighterData *data = &cue_data[slot];
    u8 *raw = (u8 *)data;
    data->hurt.intang_frames.ledge = ledge; data->hurt.intang_frames.respawn = respawn;
    raw[0x2221] = held ? raw[0x2221] | 0x80 : raw[0x2221] & ~0x80;
    raw[0x221D] = star >= 0 ? raw[0x221D] | 2 : raw[0x221D] & ~2;
    data->x2004 = star > 0 ? star : 0;
}
int TestCueProtectionLeft(unsigned slot) { return ActionCues_ProtectionLeft(&cue_objects[slot]); }
void TestCuePlayer(unsigned ply, int accent, int cpu) {
    cue_players[ply].color_accent = accent; cue_players[ply].p_kind = cpu;
}
/* Native Zelda/Sheik transform (0x8007EFE0): swap the active index and the ms bits. */
void TestCueTransform(unsigned ply) {
    Playerblock *player = &cue_players[ply];
    u8 index = player->isTransformed[0];
    player->isTransformed[0] = player->isTransformed[1]; player->isTransformed[1] = index;
    for (unsigned sub = 0; sub < 2; ++sub) cue_data[ply * 2 + sub].flags.ms ^= 1;
}
void TestCueTeam(unsigned ply, int team, int present) {
    cue_players[ply].team = team; cue_players[ply].state = present ? 2 : 0;
}
void TestCueMissed(unsigned slot, int timer) {
    cue_data[slot].input.timer_trigger_any_ignore_hitlag = timer;
    ActionCues_LCancel(&cue_objects[slot]);
}
void TestCueTick(unsigned frame) {
    stc_match->time_frames = frame;
    cue_early(&cue_manager);
    cue_input(&cue_manager);
    cue_late(&cue_manager);
}
/* One of the cue manager's procs by its priority: 0, 3 (before the fighters'
 * input callbacks) or 23. */
void TestCueProc(int priority) {
    void (*proc)(GOBJ *) = priority == 0 ? cue_early : priority == 3 ? cue_input : cue_late;
    proc(&cue_manager);
}
void TestCueDraw(unsigned slot) { cue_objects[slot].gx_cb(&cue_objects[slot], 2); }
uint32_t TestCueDrawColor(unsigned slot) { return cue_draw_colors[slot]; }
unsigned TestCueDrawFlags(unsigned slot) { return cue_draw_flags[slot]; }
int TestCueRemaining(int frame100, int rate100, int boundary100) {
    return TMCue_Remaining(frame100 / 100.0f, rate100 / 100.0f, boundary100 / 100.0f);
}
int TestCueScriptIASA(TMCueScript *script, int rate100) {
    return TMCue_ScriptIASA(script, rate100 / 100.0f);
}
void TestCueScript(unsigned slot, const uint32_t *script, int timer100, int frame100) {
    cue_data[slot].script.script_current = (int *)script;
    cue_data[slot].script.script_event_timer = timer100 / 100.0f;
    cue_data[slot].script.script_frame_timer = frame100 / 100.0f;
}
int TestLdshSurface(LdshSurface *surface, int desired100, int ledge100, int platform, float *result) {
    return LdshSurface_Target(surface, desired100 / 100.f, ledge100 / 100.f, platform, &result[0], &result[1]);
}

Text *Text_CreateText(int sis, int canvas) {
    for (unsigned i = 0; i < countof(layout_texts); ++i) if (!layout_texts[i].live) {
        memset(&layout_texts[i], 0, sizeof(layout_texts[i])); layout_texts[i].live = 1;
        return &layout_texts[i].text;
    }
    return 0;
}
void Text_Destroy(Text *text) { int i = layout_text_index(text); if (i >= 0) layout_texts[i].live = 0; }
void JOBJ_SetMtxDirtySub(JOBJ *joint) {}
/* Editor rows expose a checkbox child (index 2) whose requested frame is recorded. */
static JOBJ editor_boxes[29];
static float editor_box_frames[29];
static int editor_box_index(JOBJ *box) {
    for (unsigned i = 0; i < 29; ++i) if (box == &editor_boxes[i]) return i;
    return -1;
}
void JOBJ_GetChild(JOBJ *joint, JOBJ **out, int index, ...) {
    *out = 0;
    for (unsigned i = 0; i < 29; ++i)
        if (joint == &editor_joints[i] && index == 2) *out = &editor_boxes[i];
}
void JOBJ_ReqAnimAll(JOBJ *joint, float frame) {
    int i = editor_box_index(joint);
    if (i >= 0) editor_box_frames[i] = frame;
}
void JOBJ_AnimAll(JOBJ *joint) {}
int TestEditorBoxFrame(unsigned row) { return row < 29 ? (int)editor_box_frames[row] : -1; }
unsigned TestEditorBoxHidden(unsigned row) { return row < 29 && !!(editor_boxes[row].flags & JOBJ_HIDDEN); }
void Message_FreeObject(GOBJ *object) {
    ++layout_freed;
    MsgData *msg = object->userdata;
    if (msg->layout_footer) Text_Destroy(msg->layout_footer);
    if (msg->layout_timing) Text_Destroy(msg->layout_timing);
    for (unsigned i = 0; i < countof(layout_results); ++i) if (&layout_results[i].object == object) layout_results[i].live = 0;
}
void Message_Add(GOBJ *object, int queue) { if (!Message_LayoutAdd(object, queue)) ++layout_recent; }
static COBJ layout_camera;
void TestLayoutInit(void) {
    memset(layout_results, 0, sizeof(layout_results)); memset(layout_texts, 0, sizeof(layout_texts));
    layout_freed = layout_recent = 0;
    layout_pause = 0;
    memset(&layout_camera, 0, sizeof(layout_camera)); layout_camera.scissor_bottom = MSG_CLIPBOTTOM;
    Message_LayoutInit(0, &layout_camera);
}
unsigned TestLayoutClip(void) { return layout_camera.scissor_bottom; }
int Pause_CheckStatus(int kind) { return layout_pause; }
void TestLayoutPause(int value) { layout_pause = value; }
GOBJ *TestLayoutEmit(int queue, int id, int frame, int kind) {
    for (unsigned i = 0; i < countof(layout_results); ++i) if (!layout_results[i].live) {
        memset(&layout_results[i], 0, sizeof(layout_results[i])); layout_results[i].live = 1;
        GOBJ *object = &layout_results[i].object;
        object->userdata = &layout_results[i].message; object->hsd_object = &layout_results[i].joint;
        MsgData *msg = object->userdata;
        *msg = (MsgData){.text = &layout_results[i].text, .settings_id = id, .queue_num = queue,
            .timing_frame = frame, .timing_best = 1, .kind = kind, .line_count = 3,
            .layout_key = -1, .native_frame = stc_match->time_frames, .lifetime = MSG_LIFETIME};
        Message_Add(object, queue); return object;
    }
    return 0;
}
void TestLayoutTick(unsigned frame) { stc_match->time_frames = frame; Message_LayoutUpdate(); }
void TestLayoutStick(GOBJ *object) {
    MsgData *msg = object->userdata;
    msg->stick_angle = 1; msg->stick_direction = (Vec2){-1.f, -.3f}; stick_draws = 0;
}
int TestLayoutVisible(GOBJ *object) { return Message_LayoutVisible(object->userdata); }
int TestLayoutAge(GOBJ *object) { return ((MsgData *)object->userdata)->alive_timer; }
int TestLayoutX100(GOBJ *object) { return ((MsgData *)object->userdata)->text->trans.X * 100; }
int TestLayoutY100(GOBJ *object) { return ((MsgData *)object->userdata)->text->trans.Y * 100; }
unsigned TestLayoutFreed(void) { return layout_freed; }
unsigned TestLayoutRecent(void) { return layout_recent; }
unsigned TestLayoutCPUTags(void) {
    unsigned count=0;
    for(unsigned i=0;i<countof(layout_texts);++i) {
        const char *body=layout_texts[i].body[0];
        count+=layout_texts[i].live && !layout_texts[i].text.hidden &&
            body[0]=='C' && body[1]=='P' && body[2]=='U' && !body[3];
    }
    return count;
}
unsigned TestLayoutLiveText(void) { unsigned count=0; for(unsigned i=0;i<countof(layout_texts);++i) count+=layout_texts[i].live; return count; }
/* Live "--" placeholders, Fixed Grid (row 1) or Practice Panel (row 2). */
unsigned TestLayoutPlaceholders(void) {
    unsigned count=0;
    for(unsigned i=0;i<countof(layout_texts);++i) {
        const char *grid=layout_texts[i].body[1], *panel=layout_texts[i].body[2];
        count+=layout_texts[i].live && ((grid[0]=='-' && grid[1]=='-' && !grid[2]) || (panel[0]=='-' && panel[1]=='-' && !panel[2]));
    }
    return count;
}
/* The page label: the live Text whose first row mentions "L/R". */
static int layout_page_text(void) {
    for(unsigned i=0;i<countof(layout_texts);++i) {
        const char *body=layout_texts[i].body[0];
        for(unsigned c=0;layout_texts[i].live && body[c] && body[c+1] && body[c+2];++c)
            if(body[c]=='L' && body[c+1]=='/' && body[c+2]=='R') return i;
    }
    return -1;
}
unsigned TestLayoutPageChar(unsigned index) { int i=layout_page_text(); return i<0 ? 0 : (unsigned char)layout_texts[i].body[0][index]; }
int TestLayoutPageHidden(void) { int i=layout_page_text(); return i<0 ? -1 : layout_texts[i].text.hidden; }
unsigned TestLayoutFooterChar(GOBJ *object, unsigned index) {
    int i = layout_text_index(((MsgData *)object->userdata)->layout_footer);
    if(i<0)return 0;
    if(layout_texts[i].count==1)return (unsigned char)layout_texts[i].body[0][index];
    unsigned rows[]={7,4,5,6,2};
    for(unsigned r=0;r<5;++r){
        const char *body=layout_texts[i].body[rows[r]]; unsigned len=strlen(body);
        if(index<len)return (unsigned char)body[index];
        index-=len;
    }
    i=layout_text_index(((MsgData *)object->userdata)->layout_timing);
    if(i>=0 && index<(unsigned)strlen(layout_texts[i].body[0]))return (unsigned char)layout_texts[i].body[0][index];
    return 0;
}
unsigned TestLayoutTimingChar(GOBJ *object,unsigned index){
    int i=layout_text_index(((MsgData *)object->userdata)->layout_timing);
    return i>=0 ? (unsigned char)layout_texts[i].body[0][index] : 0;
}
int TestLayoutTimingScale(GOBJ *object){
    int i=layout_text_index(((MsgData *)object->userdata)->layout_timing);
    return i>=0 ? layout_texts[i].scale[0][0]*100 : 0;
}
void TestLayoutPrefix(GOBJ *object,unsigned hitlag,int turn){
    MsgData *msg=object->userdata;msg->timing_hitlag=hitlag;msg->timing_turn=turn;
}
unsigned TestLayoutFooterRowChar(GOBJ *object,unsigned row,unsigned index) {
    int i=layout_text_index(((MsgData *)object->userdata)->layout_footer);
    return i>=0 && row<9 ? (unsigned char)layout_texts[i].body[row][index] : 0;
}
void TestStyleFailed(int fail) { style_message.timing_failed=fail; }
void TestLayoutBlank(GOBJ *object) { ((MsgData *)object->userdata)->timing_blank = 1; }
void TestLayoutFailed(GOBJ *object, int failed) { ((MsgData *)object->userdata)->timing_failed = failed; }
int TestLayoutFooterMetric(GOBJ *object,unsigned row,unsigned metric){
    int i=layout_text_index(((MsgData *)object->userdata)->layout_footer);
    return i<0 || row>=9 ? 0 : (metric<2 ? layout_texts[i].pos[row][metric] : layout_texts[i].scale[row][metric-2]*100+.5f);
}
void TestLayoutSpawn(unsigned slot, int spawn) { cue_data[slot].spawn_num = spawn; }
void TestLayoutHistory(TMOSDHistory *history, int kind, int frame, int turn, unsigned native_frame) {
    TMOSD_HistoryPush(history, kind, frame, OSD_TimingColor(frame), turn, native_frame);
}
int TestLayoutCell(TMOSDMap *map, int key, unsigned mode, unsigned member) {
    TMOSDCell cell = TMOSD_Cell(map, key, mode);
    return member == 0 ? cell.page : member == 1 ? cell.cell : member == 2 ? cell.x * 100 : cell.y * 100;
}
