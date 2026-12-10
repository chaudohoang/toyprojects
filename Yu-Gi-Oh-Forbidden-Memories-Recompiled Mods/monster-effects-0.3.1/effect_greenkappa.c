#include "monster-effects.h"
static int green_set(int slot,const DuelCardRecord *card,void *unused)
{(void)slot;(void)unused;return (card->flags&DUEL_CARD_FLAG_FACE_DOWN)!=0;}
static void green_entry(MonsterEffectContext *c)
{
 int targets[2];
 if(MonsterEffects_ChooseFieldTargets(c->side,MONSTER_EFFECT_ZONE_SPELL_TRAP,2,0,green_set,targets)!=2)return;
 MonsterEffects_ShowActivationCard(586);
 for(int i=0;i<2;i++)MonsterEffects_QueueDestroy(c->slot,targets[i]);
}
const MonsterEffectDefinition g_effect_greenkappa={"greenkappa","586 Greenkappa",586,MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_SUMMON),green_entry,0};
