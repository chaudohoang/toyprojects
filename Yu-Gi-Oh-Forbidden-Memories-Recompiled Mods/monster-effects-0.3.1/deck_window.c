#include "monster-effects.h"
#include "game/duel_side_state.h"
#include "game/ai.h"
#include "game/func_8001B938.h"
extern u8 D_800EAE88[];
static void (*original_deck_swap)(void);
static void deck_swap(void)
{
 int side=D_8009B1D5, selected[HAND_SIZE],future[HAND_SIZE];
 if(side<0 || side>=2) {original_deck_swap();return;}
 for(int i=0;i<HAND_SIZE;++i) {
  int slot=D_800EAE88[i];selected[i]=slot;
  future[i]=slot>=16 && slot<56 ? gDuel_aActiveCards[slot].deck_index : -1;
 }
 original_deck_swap();
 for(int i=0;i<HAND_SIZE;++i) {
  int key=future[i],slot=D_800EAE88[i];
  if(selected[i]>=16 && slot>=11 && slot<16 &&
     key>=side*40 && key<(side+1)*40)
   gDuel_aDeckCardRecords[key].flags_04&=~0x80;
 }
 /* A searched hand slot can lie beyond the draw cursor. Its replacement is
  * still held and must remain excluded from draw/future enumeration. */
 for(int i=0;i<HAND_SIZE;++i) {
  int key=D_800E9FF0[side].hand[i];
  if(side && key>=0 && key<40)key+=40;
  if(key>=side*40 && key<(side+1)*40 && key-side*40>=D_800E9FF0[side].deck_draw_cursor)
   gDuel_aDeckCardRecords[key].flags_04|=0x80;
 }
}
int MonsterEffects_InstallDeckWindow(const MemoriesModHost *host)
{
 return host && host->hook && host->hook(host,(void *)func_8001BAF0,(void *)deck_swap,(void **)&original_deck_swap) && original_deck_swap;
}
