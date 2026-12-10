#include "monster-effects.h"
#include "effect_state.h"
#include "game/duel_side_state.h"
#include "game/duel_scene_state.h"
#include "game/display_object_work_slots.h"
#include "game/duel_apply_card_object_flags.h"
#include <string.h>
#include <stdint.h>
#define ledger gMonsterEffectsState.attacks
void MonsterEffects_ClearAttackRules(void) {memset(&ledger,0,sizeof(ledger));}
static void sync_turn(void)
{
 int side=D_8009B1D5, a=D_800E9FF0[0].rank.turns_taken,b=D_800E9FF0[1].rank.turns_taken;
 if(!ledger.initialized || ledger.side!=side || ledger.turns[0]!=a || ledger.turns[1]!=b) {
  memset(ledger.attack_card,0,sizeof(ledger.attack_card));
  memset(ledger.attacks,0,sizeof(ledger.attacks));ledger.battle_seen=0;
  ledger.initialized=1;ledger.side=side;ledger.turns[0]=a;ledger.turns[1]=b;
  for(int s=0;s<2;++s) {
   int elapsed=(ledger.turns[s]-ledger.weather_turn[s])&255;
   /* Native turn switch selects the new side BEFORE phase 2 increments its
    * owner counter. A next-turn grant is still in the future in that gap. */
   if(ledger.weather_granted[s] && s==side && elapsed>0 && elapsed<128)
    ledger.weather_granted[s]=0;
  }
 }
}
int MonsterEffects_RemoveSwords(int side)
{
 if(side<0 || side>=2 || !D_800E9FF0[side].swords_turns_remaining) return 0;
 DuelEffectRequest *request=(void *)gDuel_apSwordsEffectObjects[side];
 uintptr_t ptr=(uintptr_t)request,start=(uintptr_t)D_800EAD88;
 if(ptr>=start && ptr<start+sizeof(D_800EAD88) && (ptr-start)%sizeof(*request)==0 &&
    request->id==0x15 && (request->flags&DUEL_EFFECT_REQUEST_FLAG_ACTIVE))
  request->field_1A=-3-side; /* Retail expiration; renderer fades naturally. */
 gDuel_apSwordsEffectObjects[side]=0;
 D_800E9FF0[side].swords_turns_remaining=0;
 return 1;
}
int MonsterEffects_WeatherReport(int side)
{
 if (!MonsterEffects_RemoveSwords(side)) return 0;
 sync_turn();
 ledger.weather_granted[side]=1;
 ledger.weather_turn[side]=(D_800E9FF0[side].rank.turns_taken+(side!=D_8009B1D5))&255;
 return 1;
}
void MonsterEffects_UpdateAttackRules(void)
{
 int phase=gDuel_wSceneStateFlags&DUEL_SCENE_PHASE_MASK;
 if(phase==1) {MonsterEffects_ClearAttackRules();return;}
 if(D_8009B1D5>1) return;
 sync_turn();
 if(phase!=9) ledger.battle_seen=0;
 if(phase==9 && !ledger.battle_seen && D_800E9EF0[0]) {
  int slot=D_800E9EF0[0]->field_6A;
  if(!MonsterEffects_IsMonsterSlot(slot) || slot/15!=D_8009B1D5) return;
  DuelCardRecord *card=&D_801A7AD8[slot];
  int key=MonsterEffects_FieldPhysicalKey(card);
  if(key<0) return;
  if(card->card_id==551 && MonsterEffects_Enabled("dark_elf") &&
     !MonsterEffects_QueueLifeDamage(551,slot,slot/15,1000)) return;
  if(ledger.attack_card[key]!=card->card_id) {ledger.attack_card[key]=card->card_id;ledger.attacks[key]=0;}
  if(ledger.attacks[key]<2) ++ledger.attacks[key];
  ledger.battle_seen=1;
 }
 if(phase!=4 && phase!=5) return;
 int side=D_8009B1D5;
 if(!MonsterEffects_Enabled("weather_report") || !ledger.weather_granted[side] ||
    ledger.weather_turn[side]!=D_800E9FF0[side].rank.turns_taken) return;
 for(int slot=side*15+5;slot<side*15+10;++slot) {
  DuelCardRecord *card=&D_801A7AD8[slot];
  if(!(card->flags&DUEL_CARD_FLAG_OCCUPIED)) continue;
  int key=MonsterEffects_FieldPhysicalKey(card);
  if(key<0 || ledger.attack_card[key]!=card->card_id) continue;
  unsigned before=card->flags;
  if(ledger.attacks[key]==1) card->flags&=~DUEL_CARD_FLAG_USED_THIS_TURN;
  else if(ledger.attacks[key]>=2) card->flags|=DUEL_CARD_FLAG_USED_THIS_TURN;
  if(before!=card->flags && card->object) Duel_ApplyCardObjectFlags((DuelCardDisplayObject *)card->object);
 }
}
