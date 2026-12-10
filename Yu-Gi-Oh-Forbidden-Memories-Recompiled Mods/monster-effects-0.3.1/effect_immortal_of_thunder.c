#include "monster-effects.h"
static void immortal_event(MonsterEffectContext *context)
{
    if (!context || !MonsterEffects_IsMonsterSlot(context->slot)) return;
    if (context->trigger == MONSTER_EFFECT_ON_FLIP)
        MonsterEffects_GainLife(context->side, 3000);
    else if (context->trigger == MONSTER_EFFECT_ON_FIELD_TO_GRAVEYARD)
        MonsterEffects_QueueLifeDamage(462, context->slot, context->side, 5000);
}
const MonsterEffectDefinition g_effect_immortal_of_thunder = {
    "immortal_of_thunder", "462 The Immortal of Thunder", 462,
    MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_FLIP) |
    MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_FIELD_TO_GRAVEYARD), immortal_event, 0
};
