#include "monster-effects.h"
#include "effect_state.h"
#include "game/duel_scene_state.h"
#include "game/duel_action_lock.h"
#include "game/duel_side_state.h"
#define DUEL_TERRAIN_SCALAR_IN_DATA
#include "game/duel_terrain_boost.h"
#include "game/duel_init_scene.h"
#include "game/duel_package.h"
#include "game/file_transfer.h"
#include "game/display_object_config.h"
#include "game/display_object_work_slots.h"
#include <string.h>
extern u8 D_8009B174;
extern u16 D_8009B210, D_8009B150;
#define equipment gMonsterEffectsState.equipment

static void remove_field_spell(void)
{
 if(!gDuel_bTerrain)return;
 gDuel_bTerrain=0;
 for(int slot=0;slot<DUEL_CARD_RECORD_COUNT;slot++)
  D_801A7AD8[slot].terrain_modifier=0;
 /* Same neutral texture bank and resource-variant route as native Terrain.
  * The Spell has finished, so its transfer/presentation resources are free. */
 File_RequestAsyncTransfer(0,0,DUEL_TERRAIN_EFFECT_DATA_FIRST_SECTOR,
     DUEL_TERRAIN_EFFECT_DATA_SECTOR_COUNT,0,0,0x1000280);
 File_WaitForTransfers();
 if(D_8009B214)DisplayObject_SetResourceVariant((DisplayObjectConfig *)D_8009B214,0);
}

/* Observe the entire successful equipment placement, including Reverse Trap.
 * Physical Deck keys survive record rebuilds; no hand-window indices here. */
void MonsterEffects_UpdateEquipRemoval(void)
{
 int phase=gDuel_wSceneStateFlags&15, step=D_8009B174&15;
 if(phase==1) {memset(&equipment,0,sizeof(equipment));return;}
 if(equipment.tracking && (phase!=7 || step!=4)) {
  DuelCardRecord *card=&D_801A7AD8[equipment.slot];
  int key=equipment.key;
  if(card->card_id==equipment.source_card &&
     MonsterEffects_FieldPhysicalKey(card)==key) {
   if(equipment.card[key]!=card->card_id) equipment.attack[key]=equipment.defense[key]=0;
   equipment.card[key]=card->card_id;
   equipment.attack[key]+=card->stat_modifier-equipment.before_attack;
   equipment.defense[key]+=card->stat_modifier+card->defense_modifier-equipment.before_defense;
  }
  equipment.tracking=0;
 }
 if(!equipment.tracking && phase==7 && step==4 && (D_8009B210&15)==2 &&
    !(D_8009B210&0x80) && D_8009B150 && !(D_8009B150&0x8000) && D_800E9EF0[0]) {
  int slot=D_800E9EF0[0]->field_6A;
  if(slot<0 || slot>=30)return;
  DuelCardRecord *card=&D_801A7AD8[slot];int key=MonsterEffects_FieldPhysicalKey(card);
  if(key<0)return;
  equipment.tracking=1;equipment.slot=slot;equipment.key=key;
  equipment.source_card=card->card_id;equipment.before_attack=card->stat_modifier;
  equipment.before_defense=card->stat_modifier+card->defense_modifier;
 }
}
void MonsterEffects_ForgetEquipRemoval(int slot)
{
 if(!MonsterEffects_IsMonsterSlot(slot))return;
 int key=MonsterEffects_FieldPhysicalKey(&D_801A7AD8[slot]);
 if(key<0)return;
 
 equipment.card[key]=equipment.attack[key]=equipment.defense[key]=0;
 if(equipment.tracking && equipment.key==key)equipment.tracking=0;
}
int MonsterEffects_RemoveEquipment(int side)
{
 int removed=0;if(side<0 || side>1)return 0;
 for(int slot=side*15+5;slot<side*15+10;slot++) {
  DuelCardRecord *card=&D_801A7AD8[slot];
  if(!(card->flags&DUEL_CARD_FLAG_OCCUPIED))continue;
  int key=MonsterEffects_FieldPhysicalKey(card);if(key<0)continue;
  if(equipment.card[key]!=card->card_id)continue;
  card->stat_modifier-=equipment.attack[key];
  card->defense_modifier-=equipment.defense[key]-equipment.attack[key];
  equipment.card[key]=equipment.attack[key]=equipment.defense[key]=0;removed++;
 }
 return removed;
}
static void spell_extension_event(MemoriesModEvent *event)
{
 /* AFTER a native update actually completes, never at mere activation or
  * cancellation. Native spell destruction and presentation remain intact. */
 if(!event || event->type!=MEMORIES_EVENT_EFFECT || event->phase!=MEMORIES_AFTER ||
    event->c!=1 || !event->b || event->handled || gDuel_wCardEffectFlags || !MonsterEffects_Enabled(0))return;
 if(event->a==336 && MonsterEffects_Enabled("dark_hole_swords")) {
  MonsterEffects_RemoveSwords(0);MonsterEffects_RemoveSwords(1);
  remove_field_spell();
 } else if(event->a==672 && MonsterEffects_Enabled("feather_duster_equipment")) {
  int target=D_8009B1D5^1;
  /* Swords objects are keyed by the affected side, not their caster. */
  MonsterEffects_RemoveSwords(D_8009B1D5);MonsterEffects_RemoveEquipment(target);
  remove_field_spell();
 }
}
int MonsterEffects_InstallSpellExtensions(const MemoriesModHost *host)
{
 return host && host->subscribe && host->subscribe(host,MEMORIES_EVENT_EFFECT,10,spell_extension_event);
}



