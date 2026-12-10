#include "monster-effects.h"
#define KURIBOH_ID 58

/* Hand entries are indices in the combined 80-card deck. Return the first
 * Kuriboh; drawing and the next hand setup compact the remaining entries. */
int MonsterEffects_KuribohDiscard(int side)
{
    return MonsterEffects_HandRemoveCardId(side, KURIBOH_ID);
}

const MonsterEffectDefinition g_effect_kuriboh = {
    "kuriboh",
    "058 Kuriboh",
    KURIBOH_ID,
    MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_ATTACK),
    0,
    0
};
