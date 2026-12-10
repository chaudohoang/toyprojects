#include "monster-effects.h"
#include "card_list_effect_filter.h"
#include "game/build_deck_transition_state.h"
#include "game/build_deck_active_card.h"
#include "game/card_list_sort.h"
#include "game/input.h"
#include "game/card_type_icon_table.h"
#include "game/sound.h"
#include "game/duel_effect_card_viewer_state.h"

/* Extra cards from another mod: list membership only.
 * Effects and per-card E markers remain owned by their original mods. */
int MonsterEffects_CardListEffectStatus(int card_id)
{
    switch (card_id) {
    case 16:
    case 723:
    case 724:
    case 725:
    case 726:
    case 727:
    case 728:
    case 729:
    case 733:
    case 734:
        return 2;
    default:
        return MonsterEffects_CardEffectStatus(card_id);
    }
}

/* UI-only: all physical Chest rows remain searchable by the native transfer
 * helpers. Never clear ownership flags or quantities to hide a card. */
#define EFFECT_SORT_CHOICE 7
#define EFFECT_SORT_MODE 10
static CardEntry ordered_rows[CARD_TABLE_ID_END];
static int matching_rows, sorting, explicit_sort_change;
static void (*native_sort)(CardList *);
static s32 (*native_input)(CardList *);
static s32 (*native_active)(CardList *);
static void (*native_slot_text)(CardList *, s32);
static void (*native_viewer)(void);

static int filtered(const CardList *list)
{
    return !sorting && gBuildDeck_pState &&
        list == &gBuildDeck_pState->lists[0] &&
        list->sort_choice == EFFECT_SORT_CHOICE &&
        list->sort_mode == EFFECT_SORT_MODE;
}

int MonsterEffects_FilterRowVisible(const CardList *list, int row)
{
    return !filtered(list) || (row >= 0 && row < matching_rows);
}

static void sort_effect_list(CardList *list)
{
    int i, n, kept = 0, next, was_filter, first, target, cursor, last_first;
    if (!gBuildDeck_pState || list != &gBuildDeck_pState->lists[0]) {
        native_sort(list); return;
    }
    was_filter = list->sort_choice == EFFECT_SORT_CHOICE;
    first = list->first;
    target = list->first_target;
    cursor = list->cursor;
    /* Shuffle and scrollbar bounds also read row_count. Restore the full
     * population before ANY native sort, including when leaving the filter. */
    n = list->sort_row_count;
    if (n < 1 || n >= CARD_TABLE_ID_END) { native_sort(list); return; }
    list->row_count = (s16)n;
    if (was_filter) list->sort_mode = 1;
    sorting = 1;
    native_sort(list);
    sorting = 0;
    if (!was_filter) return;
    for (i = 0; i < n; ++i)
        if (list->entries[i].flags &&
            MonsterEffects_CardListEffectStatus(list->entries[i].id))
            ordered_rows[kept++] = list->entries[i];
    next = kept;
    for (i = 0; i < n; ++i)
        if (!list->entries[i].flags ||
            !MonsterEffects_CardListEffectStatus(list->entries[i].id))
            ordered_rows[next++] = list->entries[i];
    for (i = 0; i < n; ++i) list->entries[i] = ordered_rows[i];
    matching_rows = kept;
    list->sort_mode = EFFECT_SORT_MODE;
    /* Native paging requires eight slots and a nonzero denominator. Padding
     * is masked only during presentation/selection, then immediately restored. */
    list->row_count = (s16)(kept < 8 ? 8 : kept);
    if (explicit_sort_change) {
        first = target = cursor = 0;
    } else {
        /* Native last-copy transfers trigger a re-sort. Preserve the Chest
         * viewport and cursor, clamping only when rows disappear. */
        last_first = list->row_count - 8;
        if (first > last_first) first = last_first;
        if (target > last_first) target = last_first;
        if (first < 0) first = 0;
        if (target < 0) target = 0;
        if (cursor < 0) cursor = 0;
        if (cursor > 7) cursor = 7;
        if (first + cursor >= kept)
            cursor = kept > first ? kept - first - 1 : 0;
    }
    list->first = (s16)first;
    list->first_target = (s16)target;
    list->cursor = (s8)cursor;
    if (list->cursor_box)
        list->cursor_box->field_30.h.field_32 = cursor * 22 + 0x2A;
    func_80031E04(list, 8);
}

static s32 effect_list_input(CardList *list)
{
    int result, choice;
    if (!gBuildDeck_pState || list != &gBuildDeck_pState->lists[0])
        return native_input(list);
    if (list->first == list->first_target &&
        !(gInput_wPad1Held & PAD_BUTTON_L1_R1_MASK) &&
        !(gInput_wPad1Repeat & (PAD_BUTTON_TRIGGER_MASK | PAD_DIRECTION_VERTICAL_MASK)) &&
        (gInput_wPad1Repeat & (PAD_BUTTON_SELECT | PAD_BUTTON_START))) {
        choice = list->sort_choice + ((gInput_wPad1Repeat & PAD_BUTTON_START) ? 1 : -1);
        if (choice > EFFECT_SORT_CHOICE) choice = 0;
        if (choice < 0) choice = EFFECT_SORT_CHOICE;
        list->sort_choice = (s8)choice;
        list->sort_mode = choice == EFFECT_SORT_CHOICE ? EFFECT_SORT_MODE :
            D_80090DD8[choice * 2 + 1] & 15;
        SD_SEPlayFull(0x2F);
        explicit_sort_change = 1;
        sort_effect_list(list);
        explicit_sort_change = 0;
        return 1;
    }
    /* Keep the original repeat/page behavior; only its thumb denominator is
     * a visible count. A sort called during this operation must still have
     * access to the full population. No native sort is called on this path. */
    if (filtered(list)) {
        s16 total = list->sort_row_count;
        list->sort_row_count = list->row_count;
        result = native_input(list);
        list->sort_row_count = total;
        return result;
    }
    return native_input(list);
}

static s32 effect_active_card(CardList *list)
{
    return MonsterEffects_FilterRowVisible(list, list->first + list->cursor) ?
        native_active(list) : 0;
}

static void effect_slot_text(CardList *list, s32 slot)
{
    int row = list->first + slot;
    if (!MonsterEffects_FilterRowVisible(list, row)) {
        CardEntry saved = list->entries[row];
        list->entries[row].id = 0;
        list->entries[row].flags = 0;
        native_slot_text(list, slot);
        list->entries[row] = saved;
    } else native_slot_text(list, slot);
}

static void effect_viewer(void)
{
    CardList *list;
    if (gBuildDeck_pState && gBuildDeck_pState->pane_index == 0 &&
        filtered(list = &gBuildDeck_pState->lists[0])) {
        s16 rows = list->row_count;
        /* PC CardBrowse reads raw flags, bypassing ActiveCardID. Give only
         * its viewer traversal the true count, so padded slots never browse
         * unrelated cards. The list's eight-slot paging is restored on return. */
        list->row_count = (s16)matching_rows;
        native_viewer();
        list->row_count = rows;
    } else native_viewer();
}

void MonsterEffects_DrawFilteredList(DisplayObject *object, GsOT *ot,
                                    void (*draw)(DisplayObject *, GsOT *))
{
    CardList *list;
    u8 saved[8];
    int i;
    if (!object || !gBuildDeck_pState || object->field_67 != 0 ||
        !filtered(&gBuildDeck_pState->lists[0])) { draw(object, ot); return; }
    list = &gBuildDeck_pState->lists[0];
    for (i = 0; i < 8; ++i) {
        CardEntry *entry = &list->entries[list->first + i];
        saved[i] = entry->flags;
        if (!MonsterEffects_FilterRowVisible(list, list->first + i)) entry->flags = 0;
    }
    draw(object, ot);
    for (i = 0; i < 8; ++i) list->entries[list->first + i].flags = saved[i];
}

int MonsterEffects_InstallCardListFilter(const MemoriesModHost *host)
{
    return host && host->hook &&
        host->hook(host, (void *)func_80032C48, (void *)sort_effect_list, (void **)&native_sort) && native_sort &&
        host->hook(host, (void *)BuildDeck_UpdateCardListInput, (void *)effect_list_input, (void **)&native_input) && native_input &&
        host->hook(host, (void *)BuildDeck_GetActiveCardID, (void *)effect_active_card, (void **)&native_active) && native_active &&
        host->hook(host, (void *)CardList_CreateSlotTextBox, (void *)effect_slot_text, (void **)&native_slot_text) && native_slot_text &&
        host->hook(host, (void *)DuelEffect_UpdateCardViewerState, (void *)effect_viewer, (void **)&native_viewer) && native_viewer;
}
