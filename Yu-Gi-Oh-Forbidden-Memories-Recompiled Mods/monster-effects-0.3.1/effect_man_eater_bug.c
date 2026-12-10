#include "monster-effects.h"
static int target_man_eater_bug(int slot,const DuelCardRecord *card,void *unused)
{(void)slot;(void)unused;return card->data && card->card_id>0;}
static void flip_man_eater_bug(MonsterEffectContext *c)
{int target=MonsterEffects_FieldChooseRandom(c->side^1,MONSTER_EFFECT_ZONE_MONSTER,target_man_eater_bug,0);
 if(target>=0) MonsterEffects_QueueDestroy(c->slot,target);}
const MonsterEffectDefinition g_effect_man_eater_bug={"man_eater_bug","501 Man-Eater Bug",501,MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_FLIP),flip_man_eater_bug,0};
