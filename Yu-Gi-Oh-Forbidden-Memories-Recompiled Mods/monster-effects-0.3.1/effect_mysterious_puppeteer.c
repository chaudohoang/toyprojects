#include "monster-effects.h"
#include "game/duel_side_state.h"

#define MYSTERIOUS_PUPPETEER_ID 166

static void mysterious_puppeteer_on_other_monster(MonsterEffectContext *context)
{
    int side, column;
    if (!context || context->other_card_id <= 0 ||
        !MonsterEffects_IsMonsterSlot(context->other_slot))
        return;
    for (side = 0; side < DUEL_SIDE_COUNT; ++side)
        for (column = 0; column < 5; ++column) {
            int slot = side * 15 + 5 + column;
            DuelCardRecord *card = &D_801A7AD8[slot];
            if (slot == context->other_slot ||
                !MonsterEffects_IsFaceUpEventObserver(slot) ||
                card->card_id != MYSTERIOUS_PUPPETEER_ID)
                continue;
            MonsterEffects_FieldActivation(slot);
            MonsterEffects_GainLife(side, 500);
        }
}

const MonsterEffectDefinition g_effect_mysterious_puppeteer = {
    "mysterious_puppeteer",
    "166 Mysterious Puppeteer",
    MYSTERIOUS_PUPPETEER_ID,
    MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_OTHER_NORMAL_SUMMON) |
    MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_OTHER_FLIP),
    mysterious_puppeteer_on_other_monster,
    0
};
