#include "counted_stats.h"
extern u8 D_8009B174;
static MonsterCountedStats muka;
static int hand_count[2],hand_valid[2];
static int muka_count(int side)
{
 if(side<0 || side>=2) return 0;
 int phase=gDuel_wSceneStateFlags&15,step=D_8009B174&15;
 int busy=phase==6 || phase==7 || phase==8 || phase==9 || phase==11 ||
  (phase==4 && (step==2 || step==5 || step==6));
 if(!hand_valid[side] || !busy) {hand_count[side]=MonsterEffects_RealHandCount(side);hand_valid[side]=1;}
 return hand_count[side];
}
static int muka_projected(int side) {int count=muka_count(side);return 300*(count>0?count-1:0);}
static void muka_update(int enabled)
{
 for(int slot=0;slot<30;++slot) if(MonsterEffects_IsMonsterSlot(slot)) {
  if(D_801A7AD8[slot].card_id!=516 || !MonsterEffects_IsFieldSlotPresent(slot)) counted_forget(&muka,slot);
  else {int bonus=enabled?300*muka_count(slot/15):0;counted_apply(&muka,slot,bonus,bonus);}
 }
 if(!enabled)hand_valid[0]=hand_valid[1]=0;
 counted_refresh_battle(516);
}
static void muka_rebuilt(int slot)
{counted_forget(&muka,slot);if(D_801A7AD8[slot].card_id==516 && MonsterEffects_IsFieldSlotPresent(slot)) {
 int bonus=MonsterEffects_Enabled("muka_muka")?300*muka_count(slot/15):0;counted_apply(&muka,slot,bonus,bonus);}}
const MonsterEffectDefinition g_effect_muka_muka={"muka_muka","516 Muka Muka",516,0,0,muka_update,muka_projected,muka_rebuilt,muka_projected};
