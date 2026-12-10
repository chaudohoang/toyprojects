#include "monster-effects.h"
#include "game/duel_side_state.h"
#include "game/card_constants.h"
/* A consumed undrawn record retains its physical identity. Native draw skips
 * this same persisted bit for both searches and milling. Never shuffle it. */
static int held_or_field(int side,int local)
{
 int i, combined=side*DECK_SIZE+local;
 for(i=0;i<HAND_SIZE;++i) {
  int key=D_800E9FF0[side].hand[i];
  if(side && key>=0 && key<DECK_SIZE) key+=DECK_SIZE;
  if(key==combined) return 1;
 }
 for(i=0;i<30;++i)
  if(i%15>=5 && (D_801A7AD8[i].flags&DUEL_CARD_FLAG_OCCUPIED) && MonsterEffects_FieldDeckIndex(&D_801A7AD8[i],side)==local) return 1;
 return 0;
}
int MonsterEffects_RealHandCount(int side)
{
 const MemoriesModHost *host=MonsterEffects_Host();
 typedef struct {unsigned version,size;int (*count)(int side);} RealHandApi;
 const RealHandApi *api=host && host->find?host->find(host,"dual-play:real-hand-v1"):0;
 if(side>=0 && side<2 && api && api->version==1 && api->size>=sizeof(*api) && api->count) {
  int count=api->count(side);if(count>=0 && count<=HAND_SIZE)return count;
 }
 unsigned long long seen=0; int i,count=0;
 if(side<0 || side>=2) return 0;
 for(i=0;i<HAND_SIZE;++i) {
  int key=D_800E9FF0[side].hand[i];
  if(side && key>=0 && key<DECK_SIZE) key+=DECK_SIZE;
  key-=side*DECK_SIZE;
  if(key<0 || key>=DECK_SIZE || gDuel_aDeckCardRecords[side*DECK_SIZE+key].id<=0 || (seen & (1ULL<<key))) continue;
  seen|=1ULL<<key; ++count;
 }
 return count;
}
static int searchable(int id,const DuelDeckCardRecord *card,void *userdata)
{
 int defense=*(int *)userdata;
 int combined=(int)(card-gDuel_aDeckCardRecords);
 if(combined<0 || combined>=COMBINED_DECK_SIZE || held_or_field(combined/DECK_SIZE,combined%DECK_SIZE)) return 0;
 unsigned stats=(unsigned)gDuel_adwCardStats[id-1];
 return !(card->flags_04&0x80) && ((stats>>CARD_STAT_TYPE_SHIFT)&CARD_STAT_TYPE_MASK)<CARD_TYPE_MAGIC &&
  ((stats>>(defense ? CARD_STAT_DEFENSE_SHIFT : 0))&CARD_STAT_VALUE_MASK)*CARD_STAT_SCALE<=1500;
}
int MonsterEffects_DeckSearch(int side,int defense)
{
 int chosen,first;
 if(side<0 || side>=2 || MonsterEffects_HandFindFreeSlot(side)<0) return 0;
 first=D_800E9FF0[side].deck_draw_cursor;
 if(first<0 || first>=DECK_SIZE) return 0;
 chosen=MonsterEffects_DeckChooseRandom(side,first,searchable,&defense);
 if(chosen<0 || !MonsterEffects_HandAddDeckCard(side,chosen)) return 0;
 gDuel_aDeckCardRecords[side*DECK_SIZE+chosen].flags_04|=0x80;
 return 1;
}
int MonsterEffects_DestroyedSearch(int card_id,int side)
{
 if(card_id==48 && MonsterEffects_Enabled("sangan")) return MonsterEffects_DeckSearch(side,0);
 if(card_id==574 && MonsterEffects_Enabled("witch_of_the_black_forest")) return MonsterEffects_DeckSearch(side,1);
 return 0;
}
int MonsterEffects_MillDeck(int side,int amount)
{
 int sent=0; DuelSideState *owner;
 if(side<0 || side>=2 || amount<=0) return 0;
 owner=&D_800E9FF0[side];
 if(owner->deck_draw_cursor<0) return 0;
 while(owner->deck_draw_cursor<DECK_SIZE && sent<amount) {
  int local=owner->deck_draw_cursor++, key=side*DECK_SIZE+local;
  if(gDuel_aDeckCardRecords[key].id<=0 || (gDuel_aDeckCardRecords[key].flags_04&0x80) || held_or_field(side,local)) continue;
  gDuel_aDeckCardRecords[key].flags_04|=0x80; ++sent;
 }
 return sent;
}
