#include "monster-effects.h"
#include "effect_state.h"
#include "game/duel_scene_state.h"
#include "pc/cards/fusion_helper.h"
#include "pc/platform/platform.h"
void MonsterEffects_DrawAttackLocks(void)
{
 const MemoriesModHost *host=MonsterEffects_Host();int phase=gDuel_wSceneStateFlags&15;
 if(!host || !host->fill || (phase!=4 && phase!=5 && phase!=10))return;
 int left,top,vw,vh;FusionHelper_GetViewport(&left,&top,&vw,&vh);if(vw<1 || vh<1)return;
 int logical=Platform_Widescreen()?426:320,r=vh*8/240,border=vh*2/240;
 if(r<7)r=7;if(border<2)border=2;
 for(int slot=0;slot<30;slot++) {
  if(!MonsterEffects_IsMonsterSlot(slot))continue;
  int key=MonsterEffects_FieldPhysicalKey(&D_801A7AD8[slot]),sx,sy;
  if(key<0 || gMonsterEffectsState.attack_locks[key].card!=D_801A7AD8[slot].card_id ||
     !gMonsterEffectsState.attack_locks[key].card || !MonsterEffects_FieldCounterPosition(slot,&sx,&sy))continue;
  int x=left+(sx+(logical-320)/2)*vw/logical,y=top+sy*vh/240-2*r;
  if(x<left+r)x=left+r;if(x>left+vw-r)x=left+vw-r;
  if(y<top+r)y=top+r;if(y>top+vh-r)y=top+vh-r;
  for(int dy=-r;dy<=r;dy++)for(int dx=-r;dx<=r;dx++) {
   int squared=dx*dx+dy*dy;if(squared>r*r)continue;
   int diagonal=dx+dy;if(diagonal<0)diagonal=-diagonal;
   unsigned color=squared>=(r-border)*(r-border) || diagonal<=border ? 0xFF4444u:0x151515u;
   host->fill(host,x+dx,y+dy,1,1,color,255);
  }
 }
}
unsigned MonsterEffects_AttackLockSignature(void)
{
 unsigned value=2166136261u;
 for(int slot=0;slot<30;slot++)if(MonsterEffects_IsMonsterSlot(slot)) {
  int key=MonsterEffects_FieldPhysicalKey(&D_801A7AD8[slot]);
  if(key>=0 && gMonsterEffectsState.attack_locks[key].card==D_801A7AD8[slot].card_id &&
     gMonsterEffectsState.attack_locks[key].card)value=(value^(unsigned)(slot+1))*16777619u;
 }
 return value;
}

