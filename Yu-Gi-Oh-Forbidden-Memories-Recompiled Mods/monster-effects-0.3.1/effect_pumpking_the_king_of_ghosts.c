#include "monster-effects.h"
#include "game/card_constants.h"
#include "game/duel_card_layout.h"
#include "game/duel_grid.h"

#define PUMPKING_ID 99
#define CASTLE_ID 83
#define PUMPKING_CONTINUOUS_BONUS 100
#define PUMPKING_PHASE_BONUS 100
#define PUMPKING_PHASE_LIMIT 4

typedef struct {
    MonsterEffectStatContribution contribution;
    int phase_count;
    int castle_active;
} PumpkingInstance;

static PumpkingInstance pumpkings[DUEL_CARD_RECORD_COUNT];

static int find_face_up_castle(void)
{
    int side, slot;
    for (side = 0; side < DUEL_SIDE_COUNT; ++side) {
        int row = side ? 20 : 5;
        for (slot = 0; slot < DUEL_FIELD_ROW_SIZE; ++slot) {
            int index = row + slot;
            DuelCardRecord *card = &D_801A7AD8[index];
            if (MonsterEffects_IsFaceUpMonster(card) &&
                card->card_id == CASTLE_ID)
                return index;
        }
    }
    return -1;
}

static void pumpking_update(int enabled)
{
    int side, slot;
    int castle_index = enabled ? find_face_up_castle() : -1;
    for (side = 0; side < DUEL_SIDE_COUNT; ++side) {
        int row = side ? 20 : 5;
        for (slot = 0; slot < DUEL_FIELD_ROW_SIZE; ++slot) {
            int index = row + slot;
            DuelCardRecord *card = &D_801A7AD8[index];
            PumpkingInstance *instance = &pumpkings[index];
            int desired = 0;
            int old_applied = instance->contribution.applied;
            int delta;

            if (!(card->flags & DUEL_CARD_FLAG_OCCUPIED) ||
                card->card_id != PUMPKING_ID || !card->data) {
                MonsterEffects_ForgetStatContribution(&instance->contribution);
                instance->phase_count = 0;
                instance->castle_active = 0;
                continue;
            }
            if (instance->contribution.card_data != card->data) {
                MonsterEffects_ForgetStatContribution(&instance->contribution);
                instance->phase_count = 0;
                instance->castle_active = 0;
            }
            if (castle_index >= 0) {
                instance->castle_active = 1;
                desired = PUMPKING_CONTINUOUS_BONUS +
                    instance->phase_count * PUMPKING_PHASE_BONUS;
            } else {
                instance->phase_count = 0;
                instance->castle_active = 0;
            }
            if (MonsterEffects_SetStatContribution(card,
                                                    &instance->contribution,
                                                    desired)) {
                delta = instance->contribution.applied - old_applied;
                if (castle_index >= 0)
                    MonsterEffects_FieldActivation(castle_index);
                MonsterEffects_FieldActivation(index);
                MonsterEffects_QueueStatChange(index, delta);
            }
        }
    }
}

static void pumpking_on_turn_start(MonsterEffectContext *context)
{
    int row, slot;
    if (!context || context->trigger != MONSTER_EFFECT_ON_TURN_START ||
        context->side < 0 || context->side >= DUEL_SIDE_COUNT)
        return;
    if (find_face_up_castle() < 0) {
        pumpking_update(1);
        return;
    }
    row = context->side ? 20 : 5;
    for (slot = 0; slot < DUEL_FIELD_ROW_SIZE; ++slot) {
        int index = row + slot;
        DuelCardRecord *card = &D_801A7AD8[index];
        PumpkingInstance *instance = &pumpkings[index];
        if (!MonsterEffects_IsFaceUpMonster(card) ||
            card->card_id != PUMPKING_ID)
            continue;
        if (instance->contribution.card_data != card->data) {
            MonsterEffects_ForgetStatContribution(&instance->contribution);
            instance->phase_count = 0;
        }
        if (instance->phase_count < PUMPKING_PHASE_LIMIT)
            ++instance->phase_count;
    }
    pumpking_update(1);
}

const MonsterEffectDefinition g_effect_pumpking_the_king_of_ghosts = {
    "pumpking_the_king_of_ghosts",
    "099 Pumpking the King of Ghosts",
    PUMPKING_ID,
    MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_TURN_START),
    pumpking_on_turn_start,
    pumpking_update
};
