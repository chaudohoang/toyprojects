#ifndef MONSTER_EFFECTS_FUSION_SUBSTITUTE_API_H
#define MONSTER_EFFECTS_FUSION_SUBSTITUTE_API_H
/* API-4 provide/find service. Scalar/pointer arguments only: safe across
 * portable mod ABIs. Pure query; zero means no enabled terminal replacement.
 * Earlier physical monsters use normal rules; compatible equips may follow.
 * No state/RNG mutation.
 * Service remains registered while disabled; resolver checks live lifecycle. */
#define MONSTER_FUSION_SUBSTITUTE_SERVICE "monster-effects:fusion-substitute-v1"
typedef struct {
    unsigned version, size;
    int (*resolve_terminal)(int accumulated_id, int last_material_id);
} MonsterFusionSubstituteApi;
#endif
