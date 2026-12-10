#include "monster-effects.h"

/* The Fusion rule itself is handled by fusion_substitute.c because it must run
 * from the game's ordered Fusion event, including speculative AI checks. The
 * registry entry keeps the one-card-per-file organization and setting metadata
 * consistent with every other implemented monster. */
const MonsterEffectDefinition g_effect_beastking_of_the_swamps = {
    "beastking_of_the_swamps",
    "Beastking of the Swamps",
    258,
    0,
    0,
    0
};
