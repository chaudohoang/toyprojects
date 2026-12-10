#ifndef MONSTER_BATTLE_ATTACK_API_H
#define MONSTER_BATTLE_ATTACK_API_H
#define MONSTER_BATTLE_ATTACK_NAME "battle-attack-v1"
#define MONSTER_BATTLE_ATTACK_SERVICE "monster-effects:battle-attack-v1"
typedef struct {
    unsigned version, size;
    int (*bonus)(int attacker_id, int defender_id);
} MonsterBattleAttackApi;
#endif
