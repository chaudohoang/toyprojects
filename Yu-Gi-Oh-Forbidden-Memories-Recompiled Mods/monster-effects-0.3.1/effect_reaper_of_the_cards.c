#include "monster-effects.h"
#include "game/card_constants.h"

#define REAPER_OF_THE_CARDS_ID 84

static int reaper_target(int record_index, const DuelCardRecord *card,
                         void *userdata)
{
    int type;
    (void)record_index;
    (void)userdata;
    if (!(card->flags & DUEL_CARD_FLAG_FACE_DOWN))
        return 0;
    type = MonsterEffects_CardType(card);
    return type == CARD_TYPE_MAGIC || type == CARD_TYPE_TRAP;
}

static void reaper_on_entry(MonsterEffectContext *context)
{
    int target;
    if (!context || context->card_id != REAPER_OF_THE_CARDS_ID ||
        !MonsterEffects_IsMonsterSlot(context->slot) ||
        !MonsterEffects_IsFaceUpMonster(&D_801A7AD8[context->slot]))
        return;
    target = MonsterEffects_FieldChooseRandom(
        context->side ^ 1, MONSTER_EFFECT_ZONE_SPELL_TRAP,
        reaper_target, 0);
    if (target >= 0) {
        MonsterEffects_ShowActivationCard(REAPER_OF_THE_CARDS_ID);
        MonsterEffects_QueueDestroy(context->slot, target);
    }
}

const MonsterEffectDefinition g_effect_reaper_of_the_cards = {
    "reaper_of_the_cards",
    "084 Reaper of the Cards",
    REAPER_OF_THE_CARDS_ID,
    MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_SUMMON),
    reaper_on_entry,
    0
};
