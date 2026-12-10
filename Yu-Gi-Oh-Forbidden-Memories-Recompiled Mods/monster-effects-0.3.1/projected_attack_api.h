#ifndef MONSTER_EFFECTS_PROJECTED_ATTACK_API_H
#define MONSTER_EFFECTS_PROJECTED_ATTACK_API_H
/* Optional API-4 service: current owner's GY/field, prospective face-up play.
 * Return only the effect bonus, before terrain/equipment/caps. Scalar ABI. */
#define MONSTER_PROJECTED_ATTACK_SERVICE "monster-effects:projected-attack-v1"
#include <stddef.h>
typedef struct {
    unsigned version, size;
    int (*bonus)(int card_id, int side);
    /* Optional tail, discovered by size. Older providers/clients keep ATK. */
    int (*defense_bonus)(int card_id, int side);
} MonsterProjectedAttackApi;
#define MONSTER_PROJECTED_ATTACK_API_V1_SIZE offsetof(MonsterProjectedAttackApi, defense_bonus)
#endif
