#include "monster-effects.h"
#include "game/func_80031874.h"
#include "game/build_deck_transition_state.h"
#include "game/graphics_frame.h"
#include "card_list_effect_filter.h"

static void (*original_list_draw)(DisplayObject *object, GsOT *ot);

/* Shared registry lookup, useful to other card browsers. 1 means this mod
 * implements the card but its setting is off; 2 means its effect is enabled. */
int MonsterEffects_CardEffectStatus(int card_id)
{
    size_t i, count;
    const MonsterEffectDefinition *const *effects = MonsterEffects_Registry(&count);
    for (i = 0; i < count; ++i)
        if (effects[i] && effects[i]->card_id == card_id)
            return MonsterEffects_Enabled(effects[i]->setting_key) ? 2 : 1;
    return 0;
}

static void box(GsOT *ot, unsigned attribute, int x, int y,
                int w, int h, unsigned colour)
{
    GsBOXF fill = {0};
    fill.attribute = attribute;
    fill.x = (s16)x; fill.y = (s16)y;
    fill.w = (u16)w; fill.h = (u16)h;
    fill.r = (u8)(colour >> 16);
    fill.g = (u8)(colour >> 8);
    fill.b = (u8)colour;
    GsSortBoxFill(&fill, ot, 0);
}

static void draw_effect_markers(DisplayObject *object, GsOT *ot)
{
    CardList *list;
    int i, x, status;
    unsigned colour;
    if (!object || !ot || !gBuildDeck_pState || object->field_67 > 1 ||
        !MonsterEffects_Host()->setting(MonsterEffects_Host(), "mark_effect_cards", 1)) return;
    list = &gBuildDeck_pState->lists[object->field_67];
    if (list->first < 0 || list->first >= CARD_TABLE_ID_END) return;
    /* Chest: five columns between the 24-pixel card ID and the name pane.
     * Deck: unused margin before the row ordinal. Keep both away from names. */
    x = object->field_30.h.field_30 - gGraphics_sViewportX +
        (object->field_67 == 0 ? 29 : 6);
    for (i = 0; i < 8 && list->first + i < CARD_TABLE_ID_END; ++i) {
        const CardEntry *entry = &list->entries[list->first + i];
        int y = 0x2B + i * 0x16;
        if (!MonsterEffects_FilterRowVisible(list, list->first + i) ||
            !entry->flags || !(status = MonsterEffects_CardEffectStatus(entry->id))) continue;
        colour = status == 2 && !(entry->flags & 0x80) ? 0xF3CD60u : 0x808890u;
        /* Five by seven pixels, aligned with the native card ID, follows
         * viewport scaling and pane slide, leaving ID/New!/ATK/DEF intact.
         * Draw foreground first: ordering-table packets are prepended. */
        box(ot, object->attribute, x, y, 1, 7, colour);
        box(ot, object->attribute, x + 1, y, 4, 1, colour);
        box(ot, object->attribute, x + 1, y + 3, 3, 1, colour);
        box(ot, object->attribute, x + 1, y + 6, 4, 1, colour);
        box(ot, object->attribute, x - 1, y - 1, 7, 9, 0x090E22u);
    }
}

static void draw_list_with_effect_markers(DisplayObject *object, GsOT *ot)
{
    /* Packets are prepended: submit the badge before the native row so it
     * is drawn after the row's text. */
    draw_effect_markers(object, ot);
    if (object && ot && gBuildDeck_pState && object->field_67 == 0) {
        int x = object->field_30.h.field_30 - gGraphics_sViewportX + 265;
        int y = object->field_30.h.field_32 - gGraphics_sViewportY + 18;
        unsigned colour = gBuildDeck_pState->lists[0].sort_choice == 7 ? 0xF3CD60u : 0x707078u;
        /* Eighth 16-pixel ORDER slot: native icons step by 18 pixels. */
        box(ot, object->attribute, x, y, 2, 10, colour);
        box(ot, object->attribute, x + 2, y, 6, 2, colour);
        box(ot, object->attribute, x + 2, y + 4, 5, 2, colour);
        box(ot, object->attribute, x + 2, y + 8, 6, 2, colour);
        box(ot, object->attribute, x - 3, y - 3, 14, 16, 0x090E22u);
    }
    MonsterEffects_DrawFilteredList(object, ot, original_list_draw);
}

int MonsterEffects_InstallCardListMarkers(const MemoriesModHost *host)
{
    return host && host->hook &&
        host->hook(host, (void *)func_80031874, (void *)draw_list_with_effect_markers,
                    (void **)&original_list_draw) && original_list_draw;
}
