#include "monster-effects.h"

#define WHITE_MAGICAL_HAT_ID 114

static void white_magical_hat_on_battle_damage(MonsterEffectContext *context)
{
    const MemoriesModHost *host;
    int discarded_card_id;
    if (!context || context->card_id != WHITE_MAGICAL_HAT_ID ||
        context->value <= 0 || context->other_side != (context->side ^ 1))
        return;
    discarded_card_id = MonsterEffects_HandDiscardRandom(context->other_side);
    MonsterEffects_FieldActivation(context->slot);
    if (discarded_card_id > 0)
        MonsterEffects_ShowDestroyedCard(discarded_card_id);
    MonsterEffects_ShowDiscardFeedback(WHITE_MAGICAL_HAT_ID,
                                       discarded_card_id);
    host = MonsterEffects_Host();
    if (host && host->log)
        host->log(host, "White Magical Hat dealt %d battle damage; side %d discarded card %d (0 means empty hand)",
                  context->value, context->other_side, discarded_card_id);
}

const MonsterEffectDefinition g_effect_white_magical_hat = {
    "white_magical_hat",
    "114 White Magical Hat",
    WHITE_MAGICAL_HAT_ID,
    MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_BATTLE_DAMAGE),
    white_magical_hat_on_battle_damage,
    0
};
