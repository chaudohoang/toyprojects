#include "monster-effects.h"
#include "game/card_constants.h"
#include "game/duel_scene_state.h"
#include "game/display_object_work_slots.h"
#include "game/duel_effect_resource_record.h"

static MonsterEffectStatContribution king_attack[DUEL_CARD_RECORD_COUNT];

int MonsterEffects_CountFaceUpType(int type)
{
    int slot, count = 0;
    for (slot = 0; slot < DUEL_CARD_RECORD_COUNT; ++slot)
        if (MonsterEffects_IsMonsterSlot(slot) && MonsterEffects_IsFaceUpFieldSlot(slot) &&
            MonsterEffects_CardType(&D_801A7AD8[slot]) == type) ++count;
    return count;
}

static int king_projected(int side)
{
    DuelCardRecord self = {.card_id=407};
    if (side < 0 || side >= DUEL_SIDE_COUNT) return 0;
    return 100 * (MonsterEffects_CountFaceUpType(CARD_TYPE_MACHINE) +
                  (MonsterEffects_CardType(&self) == CARD_TYPE_MACHINE));
}

static void king_apply(int slot, int bonus)
{
    DuelCardRecord *card = &D_801A7AD8[slot], staged = *card;
    staged.flags |= DUEL_CARD_FLAG_OCCUPIED;
    MonsterEffects_SetAttackContribution(&staged, &king_attack[slot], bonus);
    card->attack = staged.attack;
}

static void king_update(int enabled)
{
    int slot, bonus = enabled ? 100 * MonsterEffects_CountFaceUpType(CARD_TYPE_MACHINE) : 0;
    for (slot = 0; slot < DUEL_CARD_RECORD_COUNT; ++slot) {
        if (!MonsterEffects_IsMonsterSlot(slot)) continue;
        if (D_801A7AD8[slot].card_id != 407 || !MonsterEffects_IsFieldSlotPresent(slot))
            MonsterEffects_ForgetStatContribution(&king_attack[slot]);
        else king_apply(slot, bonus);
    }
    if ((gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) == 9)
        for (slot = 0; slot < 2; ++slot) {
            DisplayObject *object = D_800E9EF0[slot];
            if (object && MonsterEffects_IsMonsterSlot(object->field_6A) &&
                D_801A7AD8[object->field_6A].card_id == 407 && D_800EA0E8[slot].field_30 == 407) {
                int stats = Duel_CalcCardStats(&D_801A7AD8[object->field_6A]);
                D_800EA0E8[slot].field_32 = (u16)stats;
            }
        }
}

static void king_rebuilt(int slot)
{
    MonsterEffects_ForgetStatContribution(&king_attack[slot]);
    if (D_801A7AD8[slot].card_id == 407 && D_801A7AD8[slot].data &&
        MonsterEffects_Enabled("machine_king"))
        king_apply(slot, 100 * MonsterEffects_CountFaceUpType(CARD_TYPE_MACHINE));
}

const MonsterEffectDefinition g_effect_machine_king = {
    "machine_king", "407 Machine King", 407, 0, 0, king_update, king_projected, king_rebuilt, 0
};
