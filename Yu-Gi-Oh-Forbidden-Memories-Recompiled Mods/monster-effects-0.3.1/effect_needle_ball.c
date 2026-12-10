#include "monster-effects.h"
static void needle_on_entry(MonsterEffectContext *context)
{
    if (context && MonsterEffects_IsMonsterSlot(context->slot))
        MonsterEffects_QueuePairedLifeDamage(490, context->slot, context->side, 2000, 1000);
}
const MonsterEffectDefinition g_effect_needle_ball = {
    "needle_ball", "490 Needle Ball", 490,
    MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_SUMMON), needle_on_entry, 0
};
