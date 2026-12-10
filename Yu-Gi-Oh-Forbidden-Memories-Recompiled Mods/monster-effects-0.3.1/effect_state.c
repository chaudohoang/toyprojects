#include "monster-effects.h"
#include "effect_state.h"
#include <string.h>

MonsterEffectsState gMonsterEffectsState;

void MonsterEffects_NormalizeContinuousAfterLoad(void (*normalize)(void))
{
    /* Disable/re-enable normalizes accumulated presentation contributions,
     * but Hourglass's phase/deadline is restored gameplay state, not a delta. */
    MonsterTimedBaseStatsEntry saved[80];
    memcpy(saved,gMonsterEffectsState.timed_base,sizeof(saved));
    normalize();
    memcpy(gMonsterEffectsState.timed_base,saved,sizeof(saved));
}

int MonsterEffects_RegisterState(const MemoriesModHost *host)
{
    return host && host->register_state &&
        host->register_state(host, &gMonsterEffectsState, sizeof(gMonsterEffectsState), 9);
}
