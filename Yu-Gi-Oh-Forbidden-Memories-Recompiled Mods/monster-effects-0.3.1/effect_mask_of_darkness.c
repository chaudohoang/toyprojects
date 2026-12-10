#include "monster-effects.h"
#include "game/card_constants.h"
static void mask_on_flip(MonsterEffectContext *context)
{
    if (context && context->card_id == 102 && MonsterEffects_IsMonsterSlot(context->slot))
        MonsterEffects_RecoverSpellTrap(context->side, CARD_TYPE_TRAP);
}
const MonsterEffectDefinition g_effect_mask_of_darkness = {
    "mask_of_darkness", "102 Mask of Darkness", 102,
    MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_FLIP), mask_on_flip, 0
};
