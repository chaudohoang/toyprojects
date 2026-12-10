#ifndef MONSTER_COUNTED_STATS_H
#define MONSTER_COUNTED_STATS_H
#include "monster-effects.h"
#include "game/duel_scene_state.h"
#include "game/display_object_work_slots.h"
#include "game/duel_effect_resource_record.h"
typedef struct {MonsterEffectStatContribution attack[30],defense[30];} MonsterCountedStats;
static void counted_apply(MonsterCountedStats *state,int slot,int attack,int defense)
{
 DuelCardRecord copy=D_801A7AD8[slot]; copy.flags|=DUEL_CARD_FLAG_OCCUPIED;
 MonsterEffects_SetAttackContribution(&copy,&state->attack[slot],attack);
 MonsterEffects_SetDefenseContribution(&copy,&state->defense[slot],defense);
 D_801A7AD8[slot].attack=copy.attack; D_801A7AD8[slot].defense=copy.defense;
}
static void counted_refresh_battle(int id)
{
 if((gDuel_wSceneStateFlags&DUEL_SCENE_PHASE_MASK)!=9) return;
 for(int i=0;i<2;++i) if(D_800E9EF0[i]) {
  int slot=D_800E9EF0[i]->field_6A;
  if(MonsterEffects_IsMonsterSlot(slot) && D_801A7AD8[slot].card_id==id && D_800EA0E8[i].field_30==id) {
   unsigned stats=Duel_CalcCardStats(&D_801A7AD8[slot]);
   D_800EA0E8[i].field_32=(u16)stats; D_800EA0E8[i].field_34=(u16)(stats>>16);
  }
 }
}
static void counted_forget(MonsterCountedStats *state,int slot)
{MonsterEffects_ForgetStatContribution(&state->attack[slot]);MonsterEffects_ForgetStatContribution(&state->defense[slot]);}
#endif
