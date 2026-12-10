#ifndef MONSTER_DIRECT_ATTACK_API_H
#define MONSTER_DIRECT_ATTACK_API_H
#include <stdint.h>
#define MONSTER_DIRECT_ATTACK_NAME "direct-attacks-v1"
#define MONSTER_DIRECT_PLANNER_NAME "direct-planner-v1"
#define MONSTER_DIRECT_ATTACK_SERVICE "monster-effects:" MONSTER_DIRECT_ATTACK_NAME
#define MONSTER_DIRECT_PLANNER_SERVICE "ai-hard-mode:" MONSTER_DIRECT_PLANNER_NAME
typedef struct {uint32_t version, size; int (*enabled)(int card_id);} MonsterDirectAttackApi;
typedef struct {uint32_t version, size; int (*active)(void);} MonsterDirectPlannerApi;
#endif
