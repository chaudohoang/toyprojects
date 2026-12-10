#include "monster-effects.h"
const MonsterEffectDefinition g_effect_kazejin = {
    "kazejin", "372 Kazejin", 372,
    MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_DAMAGE_CALC), MonsterEffects_GuardianDefense, 0
};
