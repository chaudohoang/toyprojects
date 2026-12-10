#include "monster-effects.h"
#include "game/duel_grid.h"
#include "game/duel_scene_state.h"

typedef struct {
    int active;
    int slot[2];
    int card_id[2];
    int resolved[2];
} MonsterPostBattleDestroyPair;

static MonsterPostBattleDestroyPair pending_pair;

static int same_pair(int first_slot, int first_card_id,
                     int second_slot, int second_card_id)
{
    return pending_pair.active &&
        ((pending_pair.slot[0] == first_slot &&
          pending_pair.card_id[0] == first_card_id &&
          pending_pair.slot[1] == second_slot &&
          pending_pair.card_id[1] == second_card_id) ||
         (pending_pair.slot[0] == second_slot &&
          pending_pair.card_id[0] == second_card_id &&
          pending_pair.slot[1] == first_slot &&
          pending_pair.card_id[1] == first_card_id));
}

int MonsterEffects_QueuePostBattleDestroyPair(int first_slot, int first_card_id,
                                              int second_slot, int second_card_id)
{
    if (!MonsterEffects_IsMonsterSlot(first_slot) ||
        !MonsterEffects_IsMonsterSlot(second_slot) ||
        first_slot == second_slot || first_card_id <= 0 || second_card_id <= 0)
        return 0;
    if (same_pair(first_slot, first_card_id, second_slot, second_card_id))
        return 1;
    if (pending_pair.active)
        return 0;
    pending_pair.active = 1;
    pending_pair.slot[0] = first_slot;
    pending_pair.card_id[0] = first_card_id;
    pending_pair.resolved[0] = 0;
    pending_pair.slot[1] = second_slot;
    pending_pair.card_id[1] = second_card_id;
    pending_pair.resolved[1] = 0;
    return 1;
}

void MonsterEffects_UpdatePostBattleActions(void)
{
    int i;
    int phase;
    if (!pending_pair.active)
        return;
    phase = gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK;
    if (phase == 9)
        return;
    if (phase != 4 && phase != 5 && phase != 10)
        return;
    for (i = 0; i < 2; ++i) {
        DuelCardRecord *card;
        if (pending_pair.resolved[i])
            continue;
        card = &D_801A7AD8[pending_pair.slot[i]];
        if (!(card->flags & DUEL_CARD_FLAG_OCCUPIED) ||
            card->card_id != pending_pair.card_id[i] || !card->data) {
            pending_pair.resolved[i] = 1;
            continue;
        }
        /* Use the existing native field-destruction queue. Passing the target
         * as its own source keeps this action valid even when its battle
         * opponent was already destroyed by normal combat. */
        if (MonsterEffects_QueueDestroy(pending_pair.slot[i],
                                        pending_pair.slot[i]))
            pending_pair.resolved[i] = 1;
    }
    if (pending_pair.resolved[0] && pending_pair.resolved[1])
        pending_pair.active = 0;
}

void MonsterEffects_ClearPostBattleActions(void)
{
    pending_pair.active = 0;
    pending_pair.resolved[0] = 0;
    pending_pair.resolved[1] = 0;
}
