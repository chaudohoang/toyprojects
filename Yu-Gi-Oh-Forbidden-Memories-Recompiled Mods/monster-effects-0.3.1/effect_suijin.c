#include "monster-effects.h"
const MonsterEffectDefinition g_effect_suijin = {
    "suijin", "373 Suijin", 373,
    MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_DAMAGE_CALC), MonsterEffects_GuardianDefense, 0
};
