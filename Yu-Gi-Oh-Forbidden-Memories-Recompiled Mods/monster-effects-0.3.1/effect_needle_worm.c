#include "monster-effects.h"
static void worm(MonsterEffectContext *c) {MonsterEffects_MillDeck(c->side^1,5);}
const MonsterEffectDefinition g_effect_needle_worm={"needle_worm","562 Needle Worm",562,MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_FLIP),worm,0};
