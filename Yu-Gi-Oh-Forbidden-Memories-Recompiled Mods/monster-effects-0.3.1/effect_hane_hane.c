#include "monster-effects.h"
static int target_hane_hane(int slot,const DuelCardRecord *card,void *unused)
{(void)slot;(void)unused;return card->data && card->card_id>0;}
static void flip_hane_hane(MonsterEffectContext *c)
{int target=MonsterEffects_FieldChooseRandom(c->side^1,MONSTER_EFFECT_ZONE_MONSTER,target_hane_hane,0);
 if(target>=0) MonsterEffects_QueueReturn(c->slot,target);}
const MonsterEffectDefinition g_effect_hane_hane={"hane_hane","541 Hane-Hane",541,MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_FLIP),flip_hane_hane,0};
