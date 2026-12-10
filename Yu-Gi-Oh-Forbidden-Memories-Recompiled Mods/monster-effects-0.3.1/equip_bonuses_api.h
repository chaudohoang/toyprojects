#ifndef MONSTER_EQUIP_BONUSES_API_H
#define MONSTER_EQUIP_BONUSES_API_H
#define MONSTER_EQUIP_BONUSES_SERVICE "monster-effects:equip-bonuses-v1"
typedef struct {
    unsigned version, size;
    void (*bonuses)(int equipment, int monster, int *attack, int *defense);
} MonsterEquipBonusesApi;
#endif
