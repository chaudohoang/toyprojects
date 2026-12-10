#include "monster-effects.h"
#include "game/card_constants.h"
static int dragon(int slot, const DuelCardRecord *card, void *unused)
{ (void)slot; (void)unused; return MonsterEffects_IsFaceUpMonster(card) && MonsterEffects_CardType(card) == CARD_TYPE_DRAGON; }
static void seeker(MonsterEffectContext *c)
{
 int side=c->side, source=c->slot, target;
 if (c->trigger==MONSTER_EFFECT_ON_OTHER_NORMAL_SUMMON) {
  if(c->other_card_id!=500) return;
  side=c->other_side; source=c->other_slot;
 }
 target=MonsterEffects_FieldChooseRandom(side^1,MONSTER_EFFECT_ZONE_MONSTER,dragon,0);
 if(target>=0 && MonsterEffects_QueueDestroy(source,target) && c->trigger!=MONSTER_EFFECT_ON_FLIP)
  MonsterEffects_ShowActivationCard(500);
}
const MonsterEffectDefinition g_effect_dragon_seeker={
 "dragon_seeker","500 Dragon Seeker",500,
 MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_OTHER_NORMAL_SUMMON)|MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_FLIP),seeker,0
};
