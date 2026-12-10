#include "monster-effects.h"
#include "game/card_constants.h"
static void armed_ninja_on_entry(MonsterEffectContext *context)
{
    MonsterEffects_RevealBackrowType(context, CARD_TYPE_MAGIC);
}
const MonsterEffectDefinition g_effect_armed_ninja = {
    "armed_ninja", "469 Armed Ninja", 469,
    MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_SUMMON), armed_ninja_on_entry, 0
};
