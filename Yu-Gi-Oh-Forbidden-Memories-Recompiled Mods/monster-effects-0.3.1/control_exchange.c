#include "monster-effects.h"
#include "effect_state.h"
#include "game/duel_card_record_lifecycle.h"
#include "game/duel_apply_card_object_flags.h"
#include "game/duel_side_state.h"
int MonsterEffects_ExchangeControl(int source,int target)
{
 if(!MonsterEffects_IsMonsterSlot(source) || !MonsterEffects_IsMonsterSlot(target) || source/15==target/15)return 0;
 DuelCardRecord a=D_801A7AD8[source],b=D_801A7AD8[target];
 int keys[2]={MonsterEffects_FieldPhysicalKey(&a),MonsterEffects_FieldPhysicalKey(&b)};
 if(!(a.flags&DUEL_CARD_FLAG_OCCUPIED) || !(b.flags&DUEL_CARD_FLAG_OCCUPIED) || keys[0]<0 || keys[1]<0 || keys[0]==keys[1])return 0;
 /* Deactivate presentation only: this is neither destruction nor a GY move.
  * No Deck entries, draw cursor, hands or equipment ledger are exchanged. */
 DuelCard_DeactivateRecord(&D_801A7AD8[source]);DuelCard_DeactivateRecord(&D_801A7AD8[target]);
 int slots[2]={source,target};DuelCardRecord old[2]={b,a};
 for(int i=0;i<2;i++) {
  int slot=slots[i],key=keys[i^1];
  gMonsterEffectsState.control_alias[slot]=(old[i].card_id<<7)|(key+1);
  func_80024D34(slot,key);
  DuelCardRecord *card=&D_801A7AD8[slot];
  card->flags=old[i].flags|DUEL_CARD_FLAG_OCCUPIED;
  card->stat_modifier=old[i].stat_modifier;card->defense_modifier=old[i].defense_modifier;
  MonsterAttackLockEntry *lock=&gMonsterEffectsState.attack_locks[key];
  if(lock->card==card->card_id && lock->side!=slot/15) {
   lock->side=slot/15;
   lock->turn=(D_800E9FF0[lock->side].rank.turns_taken+(D_8009B1D5!=lock->side))&255;
  }
  if(card->object)Duel_ApplyCardObjectFlags((DuelCardDisplayObject *)card->object);
  MonsterEffects_AdoptFieldCard(slot);
 }
 return 1;
}
