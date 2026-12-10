#include "monster-effects.h"
#include "game/card_constants.h"
static void trap_master_on_entry(MonsterEffectContext *context)
{
    MonsterEffects_RevealBackrowType(context, CARD_TYPE_TRAP);
}
const MonsterEffectDefinition g_effect_trap_master = {
    "trap_master", "224 Trap Master", 224,
    MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_SUMMON), trap_master_on_entry, 0
};
