#include "monster-effects.h"
#include "game/card_constants.h"
#include "pc/cards/tables.h"
#include "equip_bonuses_api.h"

static void equip_boost(int equipment, int monster, int *attack, int *defense)
{
    Tables_EquipBoost(equipment, monster, attack, defense);
    *attack += MonsterEffects_EquipAttackBonus(monster);
}

int MonsterEffects_InstallEquipBonuses(const MemoriesModHost *host)
{
    static const MonsterEquipBonusesApi api = {1, sizeof(api), equip_boost};
    return host && host->provide && host->provide(host, "equip-bonuses-v1", (void *)&api);
}

/* Mirrors native placement's signed modifier limits for pure queue forecasts.
 * ATK and DEF are independent; defense_modifier stores DEF minus ATK. */
void MonsterEffects_EquipBonuses(int equipment, int monster, int modifier,
    int defense_modifier, int *attack, int *defense)
{
    int value, guard, had, room = 2 * Tables_StatCapEither();
    equip_boost(equipment, monster, &value, &guard);
    if (room > TABLES_LIMIT_STAT_MAX) room = TABLES_LIMIT_STAT_MAX;
    if (modifier + value > room) value = room - modifier;
    if (modifier + value < -room) value = -room - modifier;
    had = modifier + defense_modifier;
    if (had + guard > room) guard = room - had;
    if (had + guard < -room) guard = -room - had;
    if (defense_modifier + guard - value > TABLES_LIMIT_STAT_MAX)
        guard = TABLES_LIMIT_STAT_MAX - defense_modifier + value;
    if (defense_modifier + guard - value < -TABLES_LIMIT_STAT_MAX)
        guard = -TABLES_LIMIT_STAT_MAX - defense_modifier + value;
    *attack = value;
    *defense = guard;
}
