#include "monster-effects.h"
#include "game/duel_scene_state.h"
#include "game/screen_projection.h"
#include "game/model.h"
#include "pc/cards/fusion_helper.h"
#include "pc/platform/platform.h"
#include <stdio.h>

static int visible(void)
{
    int phase = gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK;
    return phase == 4 || phase == 5 || phase == 10;
}

static int clock_quadrant(int x, int y)
{
    return x >= 0 ? (y < 0 ? 0 : 1) : (y >= 0 ? 2 : 3);
}

static int countdown_arc(int x, int y, int remaining, int total)
{
    /* Clockwise from twelve o'clock. Fixed integer end vectors suffice for
     * the discrete fifths/halves; avoid floats and per-frame trig calls. */
    static const int fifths[4][2] = {{951,-309},{588,809},{-588,809},{-951,-309}};
    int ex, ey, quadrant, end_quadrant;
    if (remaining >= total) return 1;
    if (remaining <= 0) return 0;
    if (total == 2) { ex = 0; ey = 1000; }
    else { ex = fifths[remaining-1][0]; ey = fifths[remaining-1][1]; }
    quadrant = clock_quadrant(x,y); end_quadrant = clock_quadrant(ex,ey);
    return quadrant < end_quadrant ||
           (quadrant == end_quadrant && ex*y - ey*x <= 0);
}

int MonsterEffects_FieldCounterPosition(int slot, int *x, int *y)
{
    DisplayObject *object;
    int world_x, world_z, rx, ry, rz;
    if (!MonsterEffects_IsMonsterSlot(slot) || !x || !y ||
        !(D_801A7AD8[slot].flags & DUEL_CARD_FLAG_OCCUPIED) ||
        !D_801A7AD8[slot].object) return 0;
    object = (DisplayObject *)D_801A7AD8[slot].object;
    world_x = (s16)object->field_30.h.field_30;
    world_z = (s16)object->field_34.h.field_34;
    /* Same field-plane projection as func_80015DFC, read-only. Do not set
     * shared GTE matrices/offsets from an overlay callback. */
    rx = ((D_800FE148.m[0][0] * world_x + D_800FE148.m[0][2] * world_z) >> 12) + D_800FE148.t[0];
    ry = ((D_800FE148.m[1][0] * world_x + D_800FE148.m[1][2] * world_z) >> 12) + D_800FE148.t[1];
    rz = ((D_800FE148.m[2][0] * world_x + D_800FE148.m[2][2] * world_z) >> 12) + D_800FE148.t[2];
    if (rz < 2) return 0;
    *x = 160 + rx * MODEL_DEFAULT_PROJECTION / rz;
    *y = 108 + ry * MODEL_DEFAULT_PROJECTION / rz;
    return *x >= -53 && *x <= 373 && *y >= 0 && *y < 240;
}

void MonsterEffects_DrawDelayedCounters(void)
{
    const MemoriesModHost *host = MonsterEffects_Host();
    int w, h, scale, vw, vh, left, top, slot, logical_width;
    if (!visible() || !host || !host->overlay_size || !host->text_width ||
        !host->draw_text || !host->fill) return;
    host->overlay_size(host, &w, &h, &scale);
    FusionHelper_GetViewport(&left, &top, &vw, &vh);
    if (vw < 1 || vh < 1) return;
    logical_width = Platform_Widescreen() ? 426 : 320;
    /* Large central digit: menu glyphs are 13 pixels per scale unit. */
    scale = (vh / 40 + 12) / 13;
    if (scale < 1) scale = 1; if (scale > 6) scale = 6;
    for (slot = 0; slot < DUEL_CARD_RECORD_COUNT; ++slot) {
        DuelCardRecord *card = &D_801A7AD8[slot];
        int kind, rule, row = 0, sx, sy;
        if (!MonsterEffects_IsMonsterSlot(slot) ||
            !(card->flags & DUEL_CARD_FLAG_OCCUPIED) || !card->object) continue;
        if (!MonsterEffects_FieldCounterPosition(slot, &sx, &sy)) continue;
        for (rule=0; (kind=MonsterEffects_DelayedSource(rule)); ++rule) {
            int count = MonsterEffects_DelayedCounter(slot, kind), x, y, width;
            int radius, border, dy, span, inner_span, dx, start;
            unsigned color = MonsterEffects_DelayedColor(kind);
            char text[12];
            if (count < 0) continue;
            snprintf(text, sizeof(text), "%d", count);
            width = host->text_width(host, text, scale);
            radius = vh * 8 / 240;
            if (radius < 10 * scale) radius = 10 * scale;
            border = scale + 1;
            x = left + (sx + (logical_width - 320) / 2) * vw / logical_width;
            y = top + sy * vh / 240 - radius - vh * 9 / 240 - row * (2 * radius + scale);
            ++row;
            if (x < left + radius) x = left + radius;
            if (x + radius >= left + vw) x = left + vw - radius - 1;
            if (y < top + radius) y = top + radius;
            if (y + radius >= top + vh) y = top + vh - radius - 1;
            /* The API exposes filled rectangles. Rasterize a circular badge
             * with integer scanlines; no new assets, GTE writes or native requests. */
            span = 0;
            for (dy = -radius; dy <= radius; ++dy) {
                while ((span + 1) * (span + 1) + dy * dy <= radius * radius) ++span;
                while (span * span + dy * dy > radius * radius) --span;
                host->fill(host, x - span, y + dy, 2 * span + 1, 1, 0x49515Eu, 255);
                if (dy >= -(radius - border) && dy <= radius - border) {
                    inner_span = span;
                    while (inner_span * inner_span + dy * dy > (radius - border) * (radius - border)) --inner_span;
                    host->fill(host, x - inner_span, y + dy, 2 * inner_span + 1, 1, 0x111722u, 245);
                }
                start = -1;
                for (dx = -span; dx <= span + 1; ++dx) {
                    int active = dx <= span && dx*dx + dy*dy > (radius-border)*(radius-border) &&
                                 countdown_arc(dx,dy,count,MonsterEffects_DelayedSteps(kind));
                    if (active && start == -1) start = dx + span;
                    if (!active && start != -1) {
                        int first = start - span;
                        host->fill(host, x + first, y + dy, dx - first, 1, color, 255);
                        start = -1;
                    }
                }
            }
            host->draw_text(host, x - width / 2 + 1, y + 1, text, 0x000000u, scale);
            host->draw_text(host, x - width / 2, y, text, color, scale);
        }
    }
}

unsigned MonsterEffects_DelayedCounterSignature(void)
{
    unsigned hash = 2166136261u;
    int slot, kind, rule;
    if (!visible()) return 0;
    for (slot = 0; slot < DUEL_CARD_RECORD_COUNT; ++slot) {
        DuelCardRecord *card = &D_801A7AD8[slot];
        int sx, sy;
        if (!MonsterEffects_IsMonsterSlot(slot) ||
            !(card->flags & DUEL_CARD_FLAG_OCCUPIED) || !card->object) continue;
        if (!MonsterEffects_FieldCounterPosition(slot, &sx, &sy)) continue;
        for (rule=0; (kind=MonsterEffects_DelayedSource(rule)); ++rule) {
            int count = MonsterEffects_DelayedCounter(slot, kind);
            if (count < 0) continue;
            hash = (hash ^ (unsigned)(slot + kind * 32 + count * 1024)) * 16777619u;
            hash = (hash ^ (unsigned)sx) * 16777619u;
            hash = (hash ^ (unsigned)sy) * 16777619u;
        }
    }
    return hash;
}
