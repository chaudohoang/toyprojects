#include "monster-effects.h"
#include "game/duel_side_state.h"
#include "game/duel_scene_state.h"
#include <stddef.h>
int MonsterEffects_DiscardAndDrawHands(void)
{
 typedef struct {unsigned version,size;int (*count)(int);int (*restore)(int);} HandApi;
 const MemoriesModHost *host=MonsterEffects_Host();
 const HandApi *api=host && host->find?host->find(host,"dual-play:real-hand-v1"):0;
 int drawn[2]={0,0};
 /* Restore only genuinely drawn cards hidden by category selection. The
  * native/Hard Mode future-deck window is never a physical hand. */
 if(api && api->version==1 && api->size>=sizeof(*api) && api->restore)
  for(int side=0;side<2;side++)api->restore(side);
 for(int side=0;side<2;side++) {
  unsigned long long seen=0;
  for(int i=0;i<5;i++) {
   int key=D_800E9FF0[side].hand[i];
   if(side && key>=0 && key<40)key+=40;
   if(key>=side*40 && key<side*40+40 && gDuel_aDeckCardRecords[key].id>0 && !(seen&(1ULL<<(key%40)))) {
    seen|=1ULL<<(key%40);gDuel_aDeckCardRecords[key].flags_04|=0x80;
   }
   D_800E9FF0[side].hand[i]=-1;
  }
 }
 for(int side=0;side<2;side++) {
  DuelSideState *owner=&D_800E9FF0[side];
  while(owner->deck_draw_cursor>=0 && owner->deck_draw_cursor<40 && drawn[side]<5) {
   int local=owner->deck_draw_cursor++,key=side*40+local,on_field=0;
   if(gDuel_aDeckCardRecords[key].id<=0 || gDuel_aDeckCardRecords[key].flags_04&0x80)continue;
   for(int slot=0;slot<30;slot++)
    if((D_801A7AD8[slot].flags&DUEL_CARD_FLAG_OCCUPIED) && MonsterEffects_FieldPhysicalKey(&D_801A7AD8[slot])==key)on_field=1;
   if(on_field)continue;
   MonsterEffects_HandAddDeckCard(side,local);drawn[side]++;
  }
 }
 return drawn[0]+drawn[1];
}
