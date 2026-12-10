#include "monster-effects.h"
#include "game/duel_side_state.h"
#include "game/duel_deck_card.h"
#include "game/card_constants.h"

#define SANGAN_ID 48
#define SANGAN_MAX_ATTACK 1500
/* gDuel_aDeckCardRecords.flags_04 is copied from the initial deck but is
 * otherwise unused by the duel. Its high bit persists in save states. */
#define SANGAN_SEARCHED_CARD 0x80

int MonsterEffects_SanganDestroyed(int side)
{
    return MonsterEffects_DeckSearch(side, 0);
}

void MonsterEffects_SanganSkipSearchedDraws(int side)
{
    DuelSideState *owner;
    if (side < 0 || side >= DUEL_SIDE_COUNT)
        return;
    owner = &D_800E9FF0[side];
    while (owner->deck_draw_cursor >= 0 && owner->deck_draw_cursor < DECK_SIZE &&
           (gDuel_aDeckCardRecords[side * DECK_SIZE + owner->deck_draw_cursor].flags_04 &
            SANGAN_SEARCHED_CARD))
        ++owner->deck_draw_cursor;
}

const MonsterEffectDefinition g_effect_sangan = {
    "sangan",
    "048 Sangan",
    SANGAN_ID,
    MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_DESTROYED),
    0,
    0
};
