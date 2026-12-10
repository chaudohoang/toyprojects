#include "monster-effects.h"
#include "game/card_constants.h"
static void faith_on_flip(MonsterEffectContext *context)
{
    if (context && context->card_id == 428 && MonsterEffects_IsMonsterSlot(context->slot))
        MonsterEffects_RecoverSpellTrap(context->side, CARD_TYPE_MAGIC);
}
const MonsterEffectDefinition g_effect_magician_of_faith = {
    "magician_of_faith", "428 Magician of Faith", 428,
    MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_FLIP), faith_on_flip, 0
};
