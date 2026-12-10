#include "monster-effects.h"
#include "game/duel_side_state.h"

void MonsterEffects_GuardianDefense(MonsterEffectContext *context)
{
    if (!context || context->trigger != MONSTER_EFFECT_ON_DAMAGE_CALC ||
        !context->value || context->side == D_8009B1D5 ||
        context->other_side != D_8009B1D5 ||
        !MonsterEffects_IsMonsterSlot(context->slot) ||
        !MonsterEffects_IsMonsterSlot(context->other_slot) ||
        !MonsterEffects_UseOncePerTurn(context->slot, context->card_id)) return;
    if (MonsterEffects_SetDamageCalculationAttack(context->other_slot, 0)) {
        MonsterEffects_ShowActivationCard(context->card_id);
        MonsterEffects_FieldActivation(context->slot);
    }
}
