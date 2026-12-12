/* Standalone Slippi NTSC 1.02 Hitbox Trails, Training Mode's Very Fast mode, or
 * with -DMODE=TM_TRAIL_INSTANT its Instant mode (the current frame only), and
 * either OR'd with TM_TRAIL_TRANSLUCENT for its translucent ones. -DBEHIND=1
 * draws behind the fighters and items, as Hitbox Trails Behind does.
 * No Training Mode exports. The trail history lives on the match heap, in a
 * GObj created once per match. It only reads game state and draws. */
#include "../../MexTK/mex.h"
#include "../../src/trails.h"

#define GObjCreate ((GOBJ *(*)(int, int, int))0x803901F0)
#define GObjAddProc ((void *(*)(GOBJ *, void *, int))0x8038FD54)
#define GObjAddGXLink ((void (*)(GOBJ *, void *, int, int))0x8039069C)
#define GObjAddUserData ((void (*)(GOBJ *, int, void *, void *))0x80390B68)
#define MemAlloc ((void *(*)(int))0x8037F1E4)
#define MemFree ((void *)0x8037F1B0)
#define SubcharGObj ((GOBJ *(*)(int, int))0x8003418C)
#define DrawCapsule ((void (*)(float, Vec3 *, Vec3 *, GXColor *, GXColor *))0x80008FC8)
#ifndef MODE
#define MODE TM_TRAIL_VERY_FAST
#endif
#ifndef BEHIND
#define BEHIND 0
#endif
/* Over everything from GX link 5 on pass 2, after the fighters. Behind, from
 * GX link 4 on pass 0: the match camera draws link 4 before the fighters'
 * link 5 and the items' link 6, as Training Mode's Hitbox Trails Behind
 * (Trails_GXBehind in src/trails_game.c). The capsule renderer depth tests,
 * so the stage still hides what's behind it and the fighters cover the rest. */
#define GX_LINK (BEHIND ? 4 : 5)
#define GX_PASS (BEHIND ? 0 : 2)

typedef char sample_size[(sizeof(TMTrailSample) == 40) ? 1 : -1];
static Playerblock *player(unsigned ply) { return (Playerblock *)(0x80453080 + ply * 0xE90); }

/* Training Mode's TMTrail_Add, except a new sample takes an empty slot, or
 * else the oldest one. Resimulated frames re-add their samples, so a ring
 * could overwrite visible history while discarded slots sit empty. */
static void add(TMTrailBank *bank, const Vec3 *a, const Vec3 *b, float size, uint32_t color, const void *source) {
    if (!(size > 0)) return;
    TMTrailSample *slot = 0;
    for (unsigned i = 0; i < TM_TRAIL_CAPACITY; ++i) {
        TMTrailSample *old = &bank->samples[i];
        if (!(old->size > 0)) { if (!slot || slot->size > 0) slot = old; continue; }
        /* A frozen hitbox stays current without stacking identical copies. */
        if (old->source == (uintptr_t)source && old->frame + 1 >= bank->frame &&
            old->size == size && old->color == color &&
            old->a.x == a->X && old->a.y == a->Y && old->a.z == a->Z &&
            old->b.x == b->X && old->b.y == b->Y && old->b.z == b->Z) {
            old->frame = bank->frame;
            return;
        }
        if (!slot || (slot->size > 0 && old->frame < slot->frame)) slot = old;
    }
    *slot = (TMTrailSample){{a->X, a->Y, a->Z}, {b->X, b->Y, b->Z}, size, color, bank->frame, (uintptr_t)source};
}

static void think(GOBJ *gobj) {
    TMTrailBank *bank = gobj->userdata;
    uint32_t frame = stc_match->time_frames;
    if (bank->has_frame && frame == bank->frame) return; /* Already sampled, e.g. paused. */
    /* A rollback resimulates frames already sampled: drop that discarded future. */
    for (unsigned i = 0; i < TM_TRAIL_CAPACITY; ++i)
        if (bank->samples[i].frame >= frame) bank->samples[i].size = 0;
    bank->frame = frame;
    bank->has_frame = 1;
    GOBJ *fighters[12];
    uint32_t colors[12];
    unsigned count = 0;
    for (int ply = 0; ply < 6; ++ply) {
        Playerblock *block = player(ply);
        uint32_t color = TMTrail_PlayerColor(block->color_accent, block->p_kind == 1);
        for (int sub = 0; sub < 2; ++sub) {
            GOBJ *ft = SubcharGObj(ply, sub);
            if (!ft) continue;
            FighterData *data = ft->userdata;
            fighters[count] = ft; colors[count++] = color;
            if (data->flags.dead) continue;
            for (unsigned i = 0; i < countof(data->hitbox); ++i) {
                ftHit *hit = &data->hitbox[i];
                if (hit->active) add(bank, &hit->pos_prev, &hit->pos, hit->size, TMTrail_DamageColor(color, hit->dmg), hit);
            }
        }
    }
    for (GOBJ *it = (*stc_gobj_lookup)[MATCHPLINK_ITEM]; it; it = it->next) {
        ItemData *item = it->userdata;
        uint32_t color = TMTrail_PlayerColor(4, 1);
        /* Match against live fighters; never dereference a stale owner. */
        for (unsigned i = 0; i < count; ++i)
            if (item->fighter_gobj == fighters[i]) { color = colors[i]; break; }
        for (unsigned i = 0; i < countof(item->hitbox); ++i) {
            itHit *hit = &item->hitbox[i];
            if (hit->active) add(bank, &hit->pos_prev, &hit->pos, hit->size, TMTrail_DamageColor(color, hit->dmg), hit);
        }
    }
}

static void draw(GOBJ *gobj, int pass) {
    TMTrailBank *bank = gobj->userdata;
    if (pass != GX_PASS || !bank->has_frame) return;
    /* History first, so the current hitboxes are drawn over it. */
    for (int current = 0; current < 2; ++current) {
        for (unsigned i = 0; i < TM_TRAIL_CAPACITY; ++i) {
            TMTrailSample *sample = &bank->samples[i];
            if (!(sample->size > 0) || sample->frame > bank->frame) continue;
            uint32_t age = bank->frame - sample->frame;
            if ((age == 0) != current) continue;
            unsigned alpha = TMTrail_Alpha(MODE, age);
            if (!alpha) continue;
            GXColor diffuse = {sample->color >> 24, sample->color >> 16, sample->color >> 8, alpha};
            GXColor ambient = {0, 0, 0, 0};
            Vec3 a = {sample->a.x, sample->a.y, sample->a.z};
            Vec3 b = {sample->b.x, sample->b.y, sample->b.z};
            DrawCapsule(sample->size, &a, &b, &diffuse, &ambient);
        }
    }
}

void gecko_match_start(void) {
    GOBJ *gobj = GObjCreate(0, 7, 0);
    if (!gobj) return;
    TMTrailBank *bank = MemAlloc(sizeof(*bank));
    if (!bank) return;
    TMTrail_Clear(bank);
    GObjAddUserData(gobj, 4, MemFree, bank);
    GObjAddProc(gobj, think, 22); /* After fighters and items, as in Training Mode. */
    GObjAddGXLink(gobj, draw, GX_LINK, 0);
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
