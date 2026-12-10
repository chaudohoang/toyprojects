#include "monster-effects.h"

#define DIMENSIONAL_WARRIOR_ID 256

static void dimensional_warrior_after_damage(MonsterEffectContext *context)
{
    if (!context || context->trigger != MONSTER_EFFECT_ON_AFTER_DAMAGE_CALC ||
        context->card_id != DIMENSIONAL_WARRIOR_ID ||
        context->other_card_id <= 0 || context->other_slot < 0)
        return;
    MonsterEffects_ShowActivationCard(DIMENSIONAL_WARRIOR_ID);
    MonsterEffects_QueuePostBattleDestroyPair(context->slot, context->card_id,
                                              context->other_slot,
                                              context->other_card_id);
}

const MonsterEffectDefinition g_effect_dimensional_warrior = {
    "dimensional_warrior",
    "256 D.D. Warrior",
    DIMENSIONAL_WARRIOR_ID,
    MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_AFTER_DAMAGE_CALC),
    dimensional_warrior_after_damage,
    0
};
