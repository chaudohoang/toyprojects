#include "monster-effects.h"
#include "game/rand_get_interval.h"
int MonsterEffects_ChooseFieldTargets(int side,int zones,int maximum,int enemy_first,
    MonsterEffectsFieldPredicate predicate,int *targets)
{
 unsigned chosen=0;int count=0;
 if(side<0 || side>1 || !targets || maximum<1)return 0;
 if(maximum>2)maximum=2;
 for(int pass=0;pass<(enemy_first?2:1) && count<maximum;pass++)
  while(count<maximum) {
   int selected=-1,seen=0;
   for(int slot=0;slot<30;slot++) {
    int row=slot%15;DuelCardRecord *card=&D_801A7AD8[slot];
    if(chosen&(1u<<slot) || !(card->flags&DUEL_CARD_FLAG_OCCUPIED) || card->card_id<=0 || !card->data)continue;
    if(enemy_first && slot/15!=(pass?side:side^1))continue;
    if(!((zones&MONSTER_EFFECT_ZONE_MONSTER && row>=5 && row<10) ||
         (zones&MONSTER_EFFECT_ZONE_SPELL_TRAP && row>=10 && row<15)))continue;
    if(predicate && !predicate(slot,card,0))continue;
    if(!Rand_GetInterval(++seen))selected=slot;
   }
   if(selected<0)break;
   targets[count++]=selected;chosen|=1u<<selected;
  }
 return count;
}
