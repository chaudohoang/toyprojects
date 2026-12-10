#include "monster-effects.h"
#include "game/card_constants.h"

#define WODAN_ID 235
#define WODAN_PLANT_BONUS 100

static MonsterEffectStatContribution wodan_bonus[DUEL_CARD_RECORD_COUNT];

static int face_up_plant_count(void)
{
    int side, slot, count = 0;
    for (side = 0; side < DUEL_SIDE_COUNT; ++side) {
        int row = side ? 20 : 5;
        for (slot = 0; slot < DUEL_FIELD_ROW_SIZE; ++slot) {
            DuelCardRecord *card = &D_801A7AD8[row + slot];
            if (MonsterEffects_IsFaceUpMonster(card) &&
                MonsterEffects_CardType(card) == CARD_TYPE_PLANT)
                ++count;
        }
    }
    return count;
}

static void wodan_update(int enabled)
{
    int side, slot;
    int plants = enabled ? face_up_plant_count() : 0;

    for (side = 0; side < DUEL_SIDE_COUNT; ++side) {
        int row = side ? 20 : 5;
        for (slot = 0; slot < DUEL_FIELD_ROW_SIZE; ++slot) {
            int index = row + slot;
            DuelCardRecord *card = &D_801A7AD8[index];
            MonsterEffectStatContribution *state = &wodan_bonus[index];
            int source_face_up;
            int desired;

            if (!(card->flags & DUEL_CARD_FLAG_OCCUPIED) ||
                card->card_id != WODAN_ID || !card->data) {
                MonsterEffects_ForgetStatContribution(state);
                continue;
            }

            source_face_up = MonsterEffects_IsFaceUpMonster(card);
            desired = enabled && source_face_up ?
                plants * WODAN_PLANT_BONUS : 0;
            MonsterEffects_SetAttackContribution(card, state, desired);
        }
    }
}

const MonsterEffectDefinition g_effect_wodan_the_resident_of_the_forest = {
    "wodan_the_resident_of_the_forest",
    "235 Wodan the Resident of the Forest",
    WODAN_ID,
    0,
    0,
    wodan_update
};
