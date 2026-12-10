#include "monster-effects.h"
#include "game/duel_side_state.h"
#include "game/card_constants.h"
#include "game/rand_get_interval.h"
#include <stdint.h>

int MonsterEffects_IsMonsterSlot(int index)
{
    return (index >= 5 && index < 10) || (index >= 20 && index < 25);
}

int MonsterEffects_IsFaceUpMonster(const DuelCardRecord *card)
{
    return card && (card->flags & DUEL_CARD_FLAG_OCCUPIED) &&
           !(card->flags & DUEL_CARD_FLAG_FACE_DOWN) && card->card_id > 0;
}

int MonsterEffects_CardType(const DuelCardRecord *card)
{
    if (!card || card->card_id < 1)
        return -1;
    return (int)(((unsigned)gDuel_adwCardStats[card->card_id - 1] >>
                  CARD_STAT_TYPE_SHIFT) & CARD_STAT_TYPE_MASK);
}

int MonsterEffects_ClampStat(int value)
{
    if (value < 0)
        return 0;
    if (value > CARD_STAT_MAX)
        return CARD_STAT_MAX;
    return value;
}

int MonsterEffects_HandCompact(int side)
{
    DuelSideState *owner;
    int read_index, count = 0;
    if (side < 0 || side >= DUEL_SIDE_COUNT)
        return 0;
    owner = &D_800E9FF0[side];
    for (read_index = 0; read_index < HAND_SIZE; ++read_index)
        if (owner->hand[read_index] >= 0)
            owner->hand[count++] = owner->hand[read_index];
    while (count < HAND_SIZE)
        owner->hand[count++] = -1;
    return MonsterEffects_HandFindFreeSlot(side);
}

int MonsterEffects_HandFindFreeSlot(int side)
{
    int i;
    if (side < 0 || side >= DUEL_SIDE_COUNT)
        return -1;
    for (i = 0; i < HAND_SIZE; ++i)
        if (D_800E9FF0[side].hand[i] < 0)
            return i;
    return -1;
}

int MonsterEffects_HandAddDeckCard(int side, int local_deck_index)
{
    int slot;
    if (side < 0 || side >= DUEL_SIDE_COUNT ||
        local_deck_index < 0 || local_deck_index >= DECK_SIZE)
        return 0;
    slot = MonsterEffects_HandFindFreeSlot(side);
    if (slot < 0)
        return 0;
    D_800E9FF0[side].hand[slot] =
        (s8)(side * DECK_SIZE + local_deck_index);
    return 1;
}

int MonsterEffects_HandRemoveCardId(int side, int card_id)
{
    DuelSideState *owner;
    int i, j;
    if (side < 0 || side >= DUEL_SIDE_COUNT || card_id < 1)
        return 0;
    owner = &D_800E9FF0[side];
    for (i = 0; i < HAND_SIZE; ++i) {
        int index = owner->hand[i];
        if (index < 0)
            continue;
        if (side && index < DECK_SIZE)
            index += DECK_SIZE;
        if (index >= COMBINED_DECK_SIZE ||
            gDuel_aDeckCardRecords[index].id != card_id)
            continue;
        for (j = i; j < HAND_SIZE - 1; ++j)
            owner->hand[j] = owner->hand[j + 1];
        owner->hand[HAND_SIZE - 1] = -1;
        return 1;
    }
    return 0;
}

int MonsterEffects_HandDiscardRandom(int side)
{
    DuelSideState *owner;
    int i, j, count = 0, chosen = -1, discarded_index;
    if (side < 0 || side >= DUEL_SIDE_COUNT)
        return 0;
    owner = &D_800E9FF0[side];
    /* The five physical slots are the hand. CPU planning may inspect future
     * deck cards, but those cards have not been drawn and cannot be discarded. */
    for (i = 0; i < HAND_SIZE; ++i) {
        int index = owner->hand[i];
        if (index < 0)
            continue;
        if (side && index < DECK_SIZE)
            index += DECK_SIZE;
        if (index < 0 || index >= COMBINED_DECK_SIZE ||
            gDuel_aDeckCardRecords[index].id <= 0)
            continue;
        ++count;
        if (Rand_GetInterval(count) == 0)
            chosen = i;
    }
    if (chosen < 0)
        return 0;
    discarded_index = owner->hand[chosen];
    if (side && discarded_index < DECK_SIZE)
        discarded_index += DECK_SIZE;
    for (j = chosen; j < HAND_SIZE - 1; ++j)
        owner->hand[j] = owner->hand[j + 1];
    owner->hand[HAND_SIZE - 1] = -1;
    return gDuel_aDeckCardRecords[discarded_index].id;
}

int MonsterEffects_FieldDeckIndex(const DuelCardRecord *card, int side)
{
    uintptr_t data, start, offset;
    int combined_index;
    if (!card || !card->data || side < 0 || side >= DUEL_SIDE_COUNT)
        return -1;
    data = (uintptr_t)card->data;
    start = (uintptr_t)gDuel_aDeckCardRecords;
    if (data < start)
        return -1;
    offset = data - start;
    if (offset >= COMBINED_DECK_SIZE * sizeof(DuelDeckCardRecord) ||
        offset % sizeof(DuelDeckCardRecord))
        return -1;
    combined_index = (int)(offset / sizeof(DuelDeckCardRecord));
    if (combined_index / DECK_SIZE != side)
        return -1;
    return combined_index % DECK_SIZE;
}

int MonsterEffects_DeckChooseRandom(int side, int first_local_index,
                                    MonsterEffectsDeckPredicate predicate,
                                    void *userdata)
{
    int i, count = 0, chosen = -1;
    if (side < 0 || side >= DUEL_SIDE_COUNT || !predicate)
        return -1;
    if (first_local_index < 0)
        first_local_index = 0;
    for (i = first_local_index; i < DECK_SIZE; ++i) {
        DuelDeckCardRecord *card =
            &gDuel_aDeckCardRecords[side * DECK_SIZE + i];
        if (card->id <= 0 || !predicate(card->id, card, userdata))
            continue;
        ++count;
        if (Rand_GetInterval(count) == 0)
            chosen = i;
    }
    return chosen;
}

static int monster_effects_deck_card_is_in_hand(int side,
                                                int local_deck_index)
{
    int i;
    int combined_index = side * DECK_SIZE + local_deck_index;
    for (i = 0; i < HAND_SIZE; ++i) {
        int hand_index = D_800E9FF0[side].hand[i];
        if (hand_index < 0)
            continue;
        if (side && hand_index < DECK_SIZE)
            hand_index += DECK_SIZE;
        if (hand_index == combined_index)
            return 1;
    }
    return 0;
}

static int monster_effects_deck_card_is_on_field(int side,
                                                 int local_deck_index)
{
    int i;
    int first = 0;
    int end = DUEL_CARD_RECORD_COUNT;
    for (i = first; i < end; ++i) {
        DuelCardRecord *card = &D_801A7AD8[i];
        if (i % 15 >= 5 && MonsterEffects_IsFieldSlotPresent(i) &&
            MonsterEffects_FieldDeckIndex(card, side) == local_deck_index)
            return 1;
    }
    return 0;
}

int MonsterEffects_GraveyardChooseRandom(
    int side, MonsterEffectsDeckPredicate predicate, void *userdata)
{
    DuelSideState *owner;
    int i, limit, count = 0, chosen = -1;
    if (side < 0 || side >= DUEL_SIDE_COUNT || !predicate)
        return -1;
    owner = &D_800E9FF0[side];
    limit = owner->deck_draw_cursor;
    if (limit < 0)
        return -1;
    if (limit > DECK_SIZE)
        limit = DECK_SIZE;
    for (i = 0; i < DECK_SIZE; ++i) {
        DuelDeckCardRecord *card =
            &gDuel_aDeckCardRecords[side * DECK_SIZE + i];
        if (card->id <= 0 || (i >= limit && !(card->flags_04 & 0x80)) ||
            monster_effects_deck_card_is_in_hand(side, i) ||
            monster_effects_deck_card_is_on_field(side, i) ||
            !predicate(card->id, card, userdata))
            continue;
        ++count;
        if (Rand_GetInterval(count) == 0)
            chosen = i;
    }
    return chosen;
}

int MonsterEffects_GraveyardRecoverRandom(
    int side, MonsterEffectsDeckPredicate predicate, void *userdata)
{
    int chosen;
    if (MonsterEffects_HandFindFreeSlot(side) < 0)
        return 0;
    chosen = MonsterEffects_GraveyardChooseRandom(side, predicate, userdata);
    if (chosen < 0)
        return 0;
    return MonsterEffects_HandAddDeckCard(side, chosen);
}

/* Read-only census of physical Deck entries; never consumes RNG. Search
 * cards marked by Sangan are already used even beyond the draw cursor. */
int MonsterEffects_GraveyardCount(
    int side, MonsterEffectsDeckPredicate predicate, void *userdata)
{
    int i, count = 0, cursor;
    if (side < 0 || side >= DUEL_SIDE_COUNT || !predicate) return 0;
    cursor = D_800E9FF0[side].deck_draw_cursor;
    for (i = 0; i < DECK_SIZE; ++i) {
        const DuelDeckCardRecord *card = &gDuel_aDeckCardRecords[side * DECK_SIZE + i];
        if (card->id <= 0 || (i >= cursor && !(card->flags_04 & 0x80)) ||
            monster_effects_deck_card_is_in_hand(side, i) ||
            monster_effects_deck_card_is_on_field(side, i) ||
            !predicate(card->id, card, userdata)) continue;
        ++count;
    }
    return count;
}

int MonsterEffects_FieldChooseRandom(int side, int zone_mask,
                                     MonsterEffectsFieldPredicate predicate,
                                     void *userdata)
{
    int zone, slot, count = 0, chosen = -1;
    if (side < 0 || side >= DUEL_SIDE_COUNT || !predicate)
        return -1;
    for (zone = 0; zone < 2; ++zone) {
        int zone_flag = zone == 0 ? MONSTER_EFFECT_ZONE_MONSTER :
                                   MONSTER_EFFECT_ZONE_SPELL_TRAP;
        int row = side * DUEL_CARD_SIDE_RECORD_COUNT +
                  (zone == 0 ? DUEL_FIELD_ROW_SIZE :
                               DUEL_FIELD_ROW_SIZE * 2);
        if (!(zone_mask & zone_flag))
            continue;
        for (slot = 0; slot < DUEL_FIELD_ROW_SIZE; ++slot) {
            int index = row + slot;
            DuelCardRecord *card = &D_801A7AD8[index];
            if (!(card->flags & DUEL_CARD_FLAG_OCCUPIED) ||
                !predicate(index, card, userdata))
                continue;
            ++count;
            if (Rand_GetInterval(count) == 0)
                chosen = index;
        }
    }
    return chosen;
}

int MonsterEffects_SetStatContribution(DuelCardRecord *card,
                                       MonsterEffectStatContribution *state,
                                       int desired_bonus)
{
    int external, value, old_applied;
    if (!card || !state || !(card->flags & DUEL_CARD_FLAG_OCCUPIED))
        return 0;
    if (state->card_data != card->data) {
        state->card_data = card->data;
        state->applied = 0;
    }
    old_applied = state->applied;
    external = card->stat_modifier - old_applied;
    value = external + desired_bonus;
    if (value > CARD_STAT_MAX)
        value = CARD_STAT_MAX;
    if (value < -CARD_STAT_MAX)
        value = -CARD_STAT_MAX;
    card->stat_modifier = (s16)value;
    state->applied = value - external;
    return state->applied != old_applied;
}

int MonsterEffects_SetAttackContribution(DuelCardRecord *card,
                                         MonsterEffectStatContribution *state,
                                         int desired_bonus)
{
    int external, value, old_applied;
    if (!card || !state || !(card->flags & DUEL_CARD_FLAG_OCCUPIED))
        return 0;
    if (state->card_data != card->data) {
        state->card_data = card->data;
        state->applied = 0;
    }
    old_applied = state->applied;
    external = card->attack - old_applied;
    value = external + desired_bonus;
    if (value > CARD_STAT_MAX)
        value = CARD_STAT_MAX;
    if (value < -CARD_STAT_MAX)
        value = -CARD_STAT_MAX;
    card->attack = (s16)value;
    state->applied = value - external;
    return state->applied != old_applied;
}

void MonsterEffects_ForgetStatContribution(
    MonsterEffectStatContribution *state)
{
    if (!state)
        return;
    state->card_data = 0;
    state->applied = 0;
}

int MonsterEffects_SetDefenseContribution(DuelCardRecord *card,
                                          MonsterEffectStatContribution *state,
                                          int desired_bonus)
{
    int external, value, old_applied;
    if (!card || !state || !(card->flags & DUEL_CARD_FLAG_OCCUPIED)) return 0;
    if (state->card_data != card->data) {
        state->card_data = card->data; state->applied = 0;
    }
    old_applied = state->applied;
    external = card->defense - old_applied;
    value = external + desired_bonus;
    if (value > CARD_STAT_MAX) value = CARD_STAT_MAX;
    if (value < -CARD_STAT_MAX) value = -CARD_STAT_MAX;
    card->defense = (s16)value;
    state->applied = value - external;
    return state->applied != old_applied;
}
