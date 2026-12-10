#include "monster-effects.h"
#include "effect_state.h"
#include "game/duel_side_state.h"
#include "game/duel_scene_state.h"
#include "game/card_constants.h"
#include <string.h>
static void lizard_battle(MonsterEffectContext *c)
{
 if(c->side==D_8009B1D5 || c->other_side!=D_8009B1D5 ||
    !MonsterEffects_IsMonsterSlot(c->other_slot) || c->other_card_id<=0 ||
    MonsterEffects_CardType(&D_801A7AD8[c->other_slot])==CARD_TYPE_ZOMBIE)return;
 int key=MonsterEffects_FieldPhysicalKey(&D_801A7AD8[c->other_slot]);if(key<0)return;
 MonsterAttackLockEntry *entry=&gMonsterEffectsState.attack_locks[key];
 if(entry->card==c->other_card_id)return;
 *entry=(MonsterAttackLockEntry){c->other_card_id,(D_800E9FF0[c->other_side].rank.turns_taken+1)&255,c->other_side,0};
 MonsterEffects_ShowActivationCard(610);
}
void MonsterEffects_UpdateAttackLocks(void)
{
 int phase=gDuel_wSceneStateFlags&15;
 if(phase==1){memset(gMonsterEffectsState.attack_locks,0,sizeof(gMonsterEffectsState.attack_locks));memset(gMonsterEffectsState.timed_base,0,sizeof(gMonsterEffectsState.timed_base));memset(gMonsterEffectsState.control_alias,0,sizeof(gMonsterEffectsState.control_alias));return;}
 if(phase!=4 && phase!=5 && phase!=10)return;
 unsigned char present[80]={0};
 for(int slot=0;slot<30;slot++) {
  DuelCardRecord *card=&D_801A7AD8[slot];
  if(!MonsterEffects_IsMonsterSlot(slot) || !MonsterEffects_IsFieldSlotPresent(slot))continue;
  int key=MonsterEffects_FieldPhysicalKey(card);if(key<0)continue;present[key]=1;
  MonsterAttackLockEntry *entry=&gMonsterEffectsState.attack_locks[key];
  if(entry->card!=card->card_id || !MonsterEffects_Enabled("electric_lizard") ||
    (phase==10 && D_8009B1D5==entry->side && D_800E9FF0[entry->side].rank.turns_taken==entry->turn)) {
   if(entry->loaned)card->flags&=~DUEL_CARD_FLAG_USED_THIS_TURN;
   memset(entry,0,sizeof(*entry));continue;
  }
  if(entry->card && D_8009B1D5==entry->side && D_800E9FF0[entry->side].rank.turns_taken==entry->turn &&
     !(card->flags&DUEL_CARD_FLAG_USED_THIS_TURN)) {
   card->flags|=DUEL_CARD_FLAG_USED_THIS_TURN;entry->loaned=1;
  }
 }
 for(int key=0;key<80;key++)if(!present[key])memset(&gMonsterEffectsState.attack_locks[key],0,sizeof(gMonsterEffectsState.attack_locks[key]));
}
void MonsterEffects_ForgetNewCardState(int slot)
{
 if(slot<0 || slot>=30)return;
 int key=MonsterEffects_FieldPhysicalKey(&D_801A7AD8[slot]);
 if(key>=0){memset(&gMonsterEffectsState.attack_locks[key],0,sizeof(gMonsterEffectsState.attack_locks[key]));memset(&gMonsterEffectsState.timed_base[key],0,sizeof(gMonsterEffectsState.timed_base[key]));}
 gMonsterEffectsState.control_alias[slot]=0;
}
const MonsterEffectDefinition g_effect_electric_lizard={"electric_lizard","610 Electric Lizard",610,MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_AFTER_DAMAGE_CALC),lizard_battle,0};
