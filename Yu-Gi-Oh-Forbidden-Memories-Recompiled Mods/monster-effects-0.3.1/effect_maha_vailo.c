#include "monster-effects.h"
#include "game/card_constants.h"
#include "game/duel_scene_state.h"
#include "game/duel_scene_card_placement.h"
#include "game/display_object_work_slots.h"
#include "game/duel_effect_resource_record.h"
#include "pc/cards/tables.h"
extern u8 D_8009B174;
extern u16 D_8009B210;
extern u16 D_8009B150;
extern s16 D_8009B154, gDuel_wEquipDefenseExtra;

int MonsterEffects_EquipAttackBonus(int monster)
{
    return monster == 493 && MonsterEffects_Enabled("maha_vailo") ? 500 : 0;
}

/* Observe the successful native climb's final edge. Native modifiers retain
 * the extra through battle/rebuild/save; failed steps and previews skip it. */
void MonsterEffects_CompleteEquip(int phase, int step, int climb)
{
    int slot, extra, room, stats;
    DuelCardRecord *card;
    if (phase != 7 || step != 4 || (climb & 15) != 2 ||
        (gDuel_wSceneStateFlags & 15) != 7 || (D_8009B174 & 15) != 4 ||
        (D_8009B210 & 15) != 2 || (D_8009B210 & 0x40) ||
        ((climb & 0x80) && !(climb & 0x40)) ||
        !D_8009B150 || (D_8009B150 & 0x8000) || !D_800E9EF0[0]) return;
    slot = D_800E9EF0[0]->field_6A;
    if (slot < 0 || slot >= DUEL_CARD_RECORD_COUNT) return;
    card = &D_801A7AD8[slot];
    extra = MonsterEffects_EquipAttackBonus(card->card_id);
    room = 2 * Tables_StatCapEither();
    if (room > TABLES_LIMIT_STAT_MAX) room = TABLES_LIMIT_STAT_MAX;
    if (card->stat_modifier + extra > room) extra = room - card->stat_modifier;
    if (card->defense_modifier - extra < -TABLES_LIMIT_STAT_MAX)
        extra = card->defense_modifier + TABLES_LIMIT_STAT_MAX;
    if (extra <= 0) return;
    card->stat_modifier += extra;
    card->defense_modifier -= extra;
    D_8009B154 += extra;
    gDuel_wEquipDefenseExtra -= extra;
    stats = Duel_CalcCardStats(card);
    D_800EA0E8[0].field_32 = (u16)stats;
    D_800EA0E8[0].field_34 = (u16)((unsigned)stats >> 16);
}

const MonsterEffectDefinition g_effect_maha_vailo = {
    "maha_vailo", "493 Maha Vailo", 493, 0, 0, 0, 0, 0, 0
};
