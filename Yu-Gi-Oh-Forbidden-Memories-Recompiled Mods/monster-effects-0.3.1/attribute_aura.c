#include "monster-effects.h"
#include "pc/cards/cards.h"
int MonsterEffects_AttributeAuraBonus(int id)
{
 const int ids[]={492,524,527,598,609,628}, positive[]={0,3,2,4,5,1}, negative[]={1,4,5,3,2,0};
 const char *keys[]={"hoshiningen","star_boy","milus_radiant","little_chimera","bladefly","witchs_apprentice"};
 int attr=Cards_Attribute(id),total=0;
 for(int rule=0;rule<6;++rule) {
  int per=attr==positive[rule]?500:attr==negative[rule]?-400:0;
  if(!per || !MonsterEffects_Enabled(keys[rule])) continue;
  for(int slot=0;slot<DUEL_CARD_RECORD_COUNT;++slot)
   if(MonsterEffects_IsMonsterSlot(slot) && D_801A7AD8[slot].card_id==ids[rule] && MonsterEffects_IsFaceUpFieldSlot(slot)) total+=per;
 }
 return total;
}
