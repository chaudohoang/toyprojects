#include "monster-effects.h"
#include "game/duel_side_state.h"

static void swordsman(MonsterEffectContext *c)
{
    if (c && c->trigger == MONSTER_EFFECT_ON_AFTER_DAMAGE_CALC &&
        c->side == D_8009B1D5 && c->other_side != c->side && c->other_card_id > 0)
        MonsterEffects_ScheduleDelayedDestroy(399, c->other_slot, 5, -1);
}
const MonsterEffectDefinition g_effect_swordsman_from_a_foreign_land = {
    "swordsman_from_a_foreign_land", "399 Swordsman from a Foreign Land", 399,
    MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_AFTER_DAMAGE_CALC), swordsman, 0
};
