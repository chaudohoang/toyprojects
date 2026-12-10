#include "monster-effects.h"
#include "effect_state.h"
#include "game/duel_side_state.h"
#include <string.h>

int MonsterEffects_UseOncePerTurn(int slot, int card_id)
{
    MonsterTurnUseState *state = &gMonsterEffectsState.turn_uses;
    int deck, side = D_8009B1D5;
    if (!MonsterEffects_IsMonsterSlot(slot) || side < 0 || side > 1 ||
        D_801A7AD8[slot].card_id != card_id) return 0;
    deck = MonsterEffects_FieldPhysicalKey(&D_801A7AD8[slot]);
    if (deck < 0 || deck >= 80) return 0;
    if (!state->initialized || state->side != side ||
        state->turns[0] != D_800E9FF0[0].rank.turns_taken ||
        state->turns[1] != D_800E9FF0[1].rank.turns_taken) {
        memset(state, 0, sizeof(*state));
        state->initialized = 1; state->side = side;
        state->turns[0] = D_800E9FF0[0].rank.turns_taken;
        state->turns[1] = D_800E9FF0[1].rank.turns_taken;
    }
    if (state->used_card[deck] == card_id) return 0;
    state->used_card[deck] = card_id;
    return 1;
}

void MonsterEffects_ClearTurnUses(void)
{
    memset(&gMonsterEffectsState.turn_uses, 0, sizeof(gMonsterEffectsState.turn_uses));
}
