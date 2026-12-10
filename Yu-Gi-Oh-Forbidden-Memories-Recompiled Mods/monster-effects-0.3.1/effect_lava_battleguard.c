#include "battleguard_count.h"
static MonsterCountedStats contribution_lava_battleguard;
static int projected_lava_battleguard(int side) {return 500*battleguard_count(side,12);}
static void update_lava_battleguard(int enabled)
{for(int slot=0;slot<30;++slot) if(MonsterEffects_IsMonsterSlot(slot)) {
 if(D_801A7AD8[slot].card_id!=554 || !MonsterEffects_IsFieldSlotPresent(slot)) counted_forget(&contribution_lava_battleguard,slot);
 else counted_apply(&contribution_lava_battleguard,slot,enabled?projected_lava_battleguard(slot/15):0,0);
}counted_refresh_battle(554);}
static void rebuilt_lava_battleguard(int slot)
{counted_forget(&contribution_lava_battleguard,slot);if(D_801A7AD8[slot].card_id==554 && MonsterEffects_IsFieldSlotPresent(slot))
 counted_apply(&contribution_lava_battleguard,slot,MonsterEffects_Enabled("lava_battleguard")?projected_lava_battleguard(slot/15):0,0);}
const MonsterEffectDefinition g_effect_lava_battleguard={"lava_battleguard","554 Lava Battleguard",554,0,0,update_lava_battleguard,projected_lava_battleguard,rebuilt_lava_battleguard,0};
