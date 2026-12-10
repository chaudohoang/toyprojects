#include "monster-effects.h"
#include "game/duel_side_state.h"

static void zone_eater(MonsterEffectContext *c)
{
    if (c && c->trigger == MONSTER_EFFECT_ON_AFTER_DAMAGE_CALC &&
        c->side == D_8009B1D5 && c->other_side != c->side && c->other_card_id > 0)
        MonsterEffects_ScheduleDelayedDestroy(393, c->other_slot, 5, -1);
}
const MonsterEffectDefinition g_effect_zone_eater = {
    "zone_eater", "393 Zone Eater", 393,
    MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_AFTER_DAMAGE_CALC), zone_eater, 0
};
