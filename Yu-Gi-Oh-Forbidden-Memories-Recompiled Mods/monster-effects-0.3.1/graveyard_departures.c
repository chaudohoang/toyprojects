#include "monster-effects.h"
#include "effect_state.h"
#include "game/duel_side_state.h"
#include "game/duel_scene_state.h"
#include <string.h>

void MonsterEffects_ClearGraveyardDepartures(void)
{
    memset(gMonsterEffectsState.field_deck, 0, sizeof(gMonsterEffectsState.field_deck));
}
/* Stable-field census, keyed by the PHYSICAL combined-deck record. Native
 * battles temporarily deactivate both monsters; fusion/ritual placement
 * also has intermediate records. Neither is a departure until it settles. */
void MonsterEffects_UpdateGraveyardDepartures(void)
{
    int current[COMBINED_DECK_SIZE] = {0}, held[COMBINED_DECK_SIZE] = {0};
    int slot, side, i, phase = gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK;
    if (phase == 1) { MonsterEffects_ClearGraveyardDepartures(); return; }
    if (phase != 4 && phase != 5 && phase != 10) return;
    for (slot = 0; slot < DUEL_CARD_RECORD_COUNT; ++slot) {
        int deck;
        if (!MonsterEffects_IsMonsterSlot(slot) ||
            !MonsterEffects_IsFieldSlotPresent(slot)) continue;
        deck = MonsterEffects_FieldPhysicalKey(&D_801A7AD8[slot]);
        if (deck >= 0) current[deck] =
            (D_801A7AD8[slot].card_id << 6) | (slot + 1);
    }
    for (side = 0; side < DUEL_SIDE_COUNT; ++side)
        for (i = 0; i < HAND_SIZE; ++i) {
            int deck = D_800E9FF0[side].hand[i];
            if (deck < 0) continue;
            if (side && deck < DECK_SIZE) deck += DECK_SIZE;
            if (deck >= side * DECK_SIZE && deck < (side + 1) * DECK_SIZE) held[deck] = 1;
        }
    for (i = 0; i < COMBINED_DECK_SIZE; ++i) {
        int before = gMonsterEffectsState.field_deck[i];
        gMonsterEffectsState.field_deck[i] = current[i];
        if (before && (before >> 6) != (current[i] >> 6) && !held[i]) {
            MonsterEffectContext context = {0};
            context.trigger = MONSTER_EFFECT_ON_FIELD_TO_GRAVEYARD;
            context.card_id = before >> 6;
            context.slot = (before & 63) - 1; context.side = i / DECK_SIZE; context.value = i;
            MonsterEffects_Dispatch(&context);
        }
    }
}
