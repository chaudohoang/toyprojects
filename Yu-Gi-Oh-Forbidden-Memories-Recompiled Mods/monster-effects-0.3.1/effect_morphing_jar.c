#include "monster-effects.h"
static void jar_flip(MonsterEffectContext *c){(void)c;MonsterEffects_DiscardAndDrawHands();}
const MonsterEffectDefinition g_effect_morphing_jar={"morphing_jar","591 Morphing Jar",591,MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_FLIP),jar_flip,0};
