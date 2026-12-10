#include "monster-effects.h"
#include "game/card_constants.h"
#include "game/display_object.h"
#include "game/func_80019BA0.h"

#define DRAGON_PIPER_ID 40

static int dragon_piper_on_field(void)
{
    int side, slot;
    for (side = 0; side < 2; ++side)
        for (slot = 0; slot < 5; ++slot) {
            const DuelCardRecord *card = &D_801A7AD8[5 + side * 15 + slot];
            if (MonsterEffects_IsFaceUpMonster(card) &&
                card->card_id == DRAGON_PIPER_ID)
                return 1;
        }
    return 0;
}

static void dragon_piper_update(int enabled)
{
    int side, slot, changed = 0;
    if (!enabled || !dragon_piper_on_field())
        return;

    for (side = 0; side < 2; ++side)
        for (slot = 0; slot < 5; ++slot) {
            DuelCardRecord *card = &D_801A7AD8[5 + side * 15 + slot];
            unsigned type;
            if (!MonsterEffects_IsFaceUpMonster(card) ||
                !(card->flags & DUEL_CARD_FLAG_DEFENSE_POSITION) ||
                !card->object)
                continue;
            type = (unsigned)MonsterEffects_CardType(card);
            if (type != CARD_TYPE_DRAGON)
                continue;
            MonsterEffects_FieldActivation(5 + side * 15 + slot);
            changed = 1;
            func_80019BA0((DisplayObject *)card->object, 0xC0, 0, 6);
            card->flags &= ~DUEL_CARD_FLAG_DEFENSE_POSITION;
        }
    if (changed)
        for (side = 0; side < 2; ++side)
            for (slot = 0; slot < 5; ++slot) {
                int index = 5 + side * 15 + slot;
                DuelCardRecord *card = &D_801A7AD8[index];
                if (MonsterEffects_IsFaceUpMonster(card) &&
                    card->card_id == DRAGON_PIPER_ID)
                    MonsterEffects_FieldActivation(index);
            }
}

const MonsterEffectDefinition g_effect_dragon_piper = {
    "dragon_piper",
    "040 Dragon Piper",
    DRAGON_PIPER_ID,
    MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_SUMMON),
    0,
    dragon_piper_update
};
