#include "monster-effects.h"
static int invader_target(int slot,const DuelCardRecord *card,void *unused)
{(void)slot;(void)unused;return card->data && card->card_id>0;}
static void invader_flip(MonsterEffectContext *c)
{
 int target=MonsterEffects_FieldChooseRandom(c->side^1,MONSTER_EFFECT_ZONE_MONSTER,invader_target,0);
 if(target>=0)MonsterEffects_QueueControlExchange(c->slot,target);
}
const MonsterEffectDefinition g_effect_invader_of_the_throne={"invader_of_the_throne","641 Invader of the Throne",641,MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_FLIP),invader_flip,0};
