#include "monster-effects.h"
#include "game/duel_side_state.h"
#include "game/card_constants.h"

static void steel_scorpion(MonsterEffectContext *c)
{
    if (c && c->trigger == MONSTER_EFFECT_ON_AFTER_DAMAGE_CALC &&
        c->side != D_8009B1D5 && c->other_side == D_8009B1D5 &&
        MonsterEffects_IsMonsterSlot(c->other_slot) && c->other_card_id > 0 &&
        MonsterEffects_CardType(&D_801A7AD8[c->other_slot]) >= 0 &&
        MonsterEffects_CardType(&D_801A7AD8[c->other_slot]) < CARD_TYPE_MAGIC &&
        MonsterEffects_CardType(&D_801A7AD8[c->other_slot]) != CARD_TYPE_MACHINE)
        MonsterEffects_ScheduleDelayedDestroy(394, c->other_slot, 2, c->other_side);
}
const MonsterEffectDefinition g_effect_steel_scorpion = {
    "steel_scorpion", "394 Steel Scorpion", 394,
    MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_AFTER_DAMAGE_CALC), steel_scorpion, 0
};
