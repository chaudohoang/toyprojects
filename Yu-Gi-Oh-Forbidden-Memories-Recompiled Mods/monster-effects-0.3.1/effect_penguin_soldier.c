#include "monster-effects.h"
static void penguin_flip(MonsterEffectContext *c)
{
 int targets[2],count=MonsterEffects_ChooseFieldTargets(c->side,MONSTER_EFFECT_ZONE_MONSTER,2,1,0,targets);
 for(int i=0;i<count;i++)MonsterEffects_QueueReturn(c->slot,targets[i]);
}
const MonsterEffectDefinition g_effect_penguin_soldier={"penguin_soldier","602 Penguin Soldier",602,MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_FLIP),penguin_flip,0};
