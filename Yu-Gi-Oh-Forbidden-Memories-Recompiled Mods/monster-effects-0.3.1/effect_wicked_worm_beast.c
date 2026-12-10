#include "monster-effects.h"
#include "game/duel_side_state.h"
#include "game/duel_deck_card.h"
#include "game/duel_card_record_lifecycle.h"
#include "game/card_constants.h"

#define WICKED_WORM_BEAST_ID 23

int MonsterEffects_WickedWormEndTurn(int side, int preview)
{
    int row, slot, returned = 0;

    if (side < 0 || side >= DUEL_SIDE_COUNT) return 0;
    row = side ? 20 : 5;
    int held[2]={0,0};
    for(int owner_side=0;owner_side<2;owner_side++) {
        if(!preview)MonsterEffects_HandCompact(owner_side);
        for(int i=0;i<5;i++)if(D_800E9FF0[owner_side].hand[i]>=0)held[owner_side]++;
    }
    for(slot=0;slot<5;slot++) {
        DuelCardRecord *card=&D_801A7AD8[row+slot];
        if(!(card->flags&DUEL_CARD_FLAG_OCCUPIED) || (card->flags&DUEL_CARD_FLAG_FACE_DOWN) ||
           card->card_id!=WICKED_WORM_BEAST_ID || !card->data)continue;
        int key=MonsterEffects_FieldPhysicalKey(card);
        if(key<0 || held[key/40]>=5 || gDuel_aDeckCardRecords[key].id!=WICKED_WORM_BEAST_ID)continue;
        if(preview)MonsterEffects_FieldActivation(row+slot);
        else {DuelCard_RemoveFromField(card);MonsterEffects_HandAddDeckCard(key/40,key%40);}
        held[key/40]++;returned++;
    }
    return returned;
}

const MonsterEffectDefinition g_effect_wicked_worm_beast = {
    "wicked_worm_beast",
    "023 The Wicked Worm Beast",
    WICKED_WORM_BEAST_ID,
    MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_TURN_END),
    0,
    0
};
