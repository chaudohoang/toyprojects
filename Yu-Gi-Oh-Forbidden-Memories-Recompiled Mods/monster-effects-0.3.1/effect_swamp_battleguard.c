#include "battleguard_count.h"
static MonsterCountedStats contribution_swamp_battleguard;
static int projected_swamp_battleguard(int side) {return 500*battleguard_count(side,554);}
static void update_swamp_battleguard(int enabled)
{for(int slot=0;slot<30;++slot) if(MonsterEffects_IsMonsterSlot(slot)) {
 if(D_801A7AD8[slot].card_id!=12 || !MonsterEffects_IsFieldSlotPresent(slot)) counted_forget(&contribution_swamp_battleguard,slot);
 else counted_apply(&contribution_swamp_battleguard,slot,enabled?projected_swamp_battleguard(slot/15):0,0);
}counted_refresh_battle(12);}
static void rebuilt_swamp_battleguard(int slot)
{counted_forget(&contribution_swamp_battleguard,slot);if(D_801A7AD8[slot].card_id==12 && MonsterEffects_IsFieldSlotPresent(slot))
 counted_apply(&contribution_swamp_battleguard,slot,MonsterEffects_Enabled("swamp_battleguard")?projected_swamp_battleguard(slot/15):0,0);}
const MonsterEffectDefinition g_effect_swamp_battleguard={"swamp_battleguard","012 Swamp Battleguard",12,0,0,update_swamp_battleguard,projected_swamp_battleguard,rebuilt_swamp_battleguard,0};
