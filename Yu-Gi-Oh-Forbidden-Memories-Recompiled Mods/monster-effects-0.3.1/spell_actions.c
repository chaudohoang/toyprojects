#include "monster-effects.h"
#include "game/card_constants.h"

int MonsterEffects_IsSpellType(int type)
{
    return type == CARD_TYPE_MAGIC || type == CARD_TYPE_EQUIP || type == CARD_TYPE_RITUAL;
}
static int recovery_type(int id, const DuelDeckCardRecord *card, void *userdata)
{
    DuelCardRecord record = {.card_id=id};
    int type = MonsterEffects_CardType(&record);
    (void)card;
    return *(int *)userdata == CARD_TYPE_TRAP ? type == CARD_TYPE_TRAP : MonsterEffects_IsSpellType(type);
}
int MonsterEffects_RecoverSpellTrap(int side, int type)
{
    return MonsterEffects_GraveyardRecoverRandom(side, recovery_type, &type);
}
static int set_backrow(int index, const DuelCardRecord *card, void *userdata)
{
    (void)index; (void)userdata;
    return (card->flags & DUEL_CARD_FLAG_FACE_DOWN) != 0;
}
void MonsterEffects_RevealBackrowType(MonsterEffectContext *context, int type)
{
    int target;
    if (!context || !MonsterEffects_IsMonsterSlot(context->slot) ||
        !MonsterEffects_IsFaceUpMonster(&D_801A7AD8[context->slot])) return;
    target = MonsterEffects_FieldChooseRandom(context->side ^ 1,
        MONSTER_EFFECT_ZONE_SPELL_TRAP, set_backrow, 0);
    if (target >= 0) MonsterEffects_QueueRevealAndDestroyType(context->slot, target, type);
}
