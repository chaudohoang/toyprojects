#include "monster-effects.h"
#include "effect_state.h"
#include "counted_stats.h"
#include "game/duel_side_state.h"
#include "game/card_constants.h"
static int hourglass_printed(int defense)
{return (((unsigned)gDuel_adwCardStats[615]>>(defense?CARD_STAT_DEFENSE_SHIFT:0))&CARD_STAT_VALUE_MASK)*CARD_STAT_SCALE;}
static void hourglass_event(MonsterEffectContext *c)
{
 if(!MonsterEffects_IsMonsterSlot(c->slot) || !MonsterEffects_IsFaceUpFieldSlot(c->slot))return;
 int key=MonsterEffects_FieldPhysicalKey(&D_801A7AD8[c->slot]);if(key<0)return;
 gMonsterEffectsState.timed_base[key]=(MonsterTimedBaseStatsEntry){616,(D_800E9FF0[c->side].rank.turns_taken+1)&255,c->side,1};
}
static void hourglass_apply(int slot,int enabled)
{
 DuelCardRecord *card=&D_801A7AD8[slot];
 if(card->card_id!=616 || !MonsterEffects_IsFieldSlotPresent(slot))return;
 int key=MonsterEffects_FieldPhysicalKey(card);if(key<0)return;
 MonsterTimedBaseStatsEntry *entry=&gMonsterEffectsState.timed_base[key];
 if(entry->card!=616 || !enabled)entry->stage=0;
 if(enabled && entry->stage==1 && (gDuel_wSceneStateFlags&15)==10 &&
    D_8009B1D5==entry->side && D_800E9FF0[entry->side].rank.turns_taken==entry->turn)entry->stage=2;
 int a=hourglass_printed(0),d=hourglass_printed(1);
 if(entry->stage==1){a/=2;d/=2;}else if(entry->stage==2){a*=2;d*=2;}
 /* This card alone changes its ORIGINAL stats. Equips/penalties/terrain are
  * native modifiers; independent attribute auras are retained explicitly. */
 if(MonsterEffects_IsFaceUpFieldSlot(slot))a+=MonsterEffects_AttributeAuraBonus(616);
 card->attack=MonsterEffects_ClampStat(a);card->defense=MonsterEffects_ClampStat(d);
}
static void hourglass_update(int enabled)
{for(int slot=0;slot<30;slot++)if(MonsterEffects_IsMonsterSlot(slot))hourglass_apply(slot,enabled);counted_refresh_battle(616);}
static void hourglass_rebuilt(int slot){hourglass_apply(slot,MonsterEffects_Enabled("hourglass_of_courage"));}
static int hourglass_project_attack(int side){(void)side;return hourglass_printed(0)/2-hourglass_printed(0);}
static int hourglass_project_defense(int side){(void)side;return hourglass_printed(1)/2-hourglass_printed(1);}
const MonsterEffectDefinition g_effect_hourglass_of_courage={
 "hourglass_of_courage","616 Hourglass of Courage",616,
 MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_SUMMON)|MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_FLIP),
 hourglass_event,hourglass_update,hourglass_project_attack,hourglass_rebuilt,hourglass_project_defense};
