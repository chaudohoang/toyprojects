#include "monster-effects.h"
#include "game/duel_scene_state.h"
#include "game/display_object_work_slots.h"
#include "game/duel_effect_resource_record.h"
#include "pc/cards/cards.h"
static MonsterEffectStatContribution milus_radiant_aura[DUEL_CARD_RECORD_COUNT];
static int milus_radiant_sources(void)
{
    int slot, count = 0;
    for (slot = 0; slot < DUEL_CARD_RECORD_COUNT; ++slot)
        if (MonsterEffects_IsMonsterSlot(slot) && D_801A7AD8[slot].card_id == 527 &&
            MonsterEffects_IsFaceUpFieldSlot(slot)) ++count;
    return count;
}
static int milus_radiant_per_source(int id)
{
    int attribute = Cards_Attribute(id);
    return attribute == 2 ? 500 : attribute == 5 ? -400 : 0;
}
int MonsterEffects_MilusRadiantBonus(int id)
{
    return MonsterEffects_Enabled("milus_radiant") ? milus_radiant_sources() * milus_radiant_per_source(id) : 0;
}
static void milus_radiant_apply(int slot, int count)
{
    DuelCardRecord *card = &D_801A7AD8[slot], copy = *card;
    copy.flags |= DUEL_CARD_FLAG_OCCUPIED;
    MonsterEffects_SetAttackContribution(&copy, &milus_radiant_aura[slot],
        MonsterEffects_IsFaceUpFieldSlot(slot) ? count * milus_radiant_per_source(card->card_id) : 0);
    card->attack = copy.attack;
}
static void milus_radiant_update(int enabled)
{
    int slot, count = enabled ? milus_radiant_sources() : 0;
    for (slot = 0; slot < DUEL_CARD_RECORD_COUNT; ++slot) {
        if (!MonsterEffects_IsMonsterSlot(slot)) continue;
        if (!MonsterEffects_IsFieldSlotPresent(slot)) MonsterEffects_ForgetStatContribution(&milus_radiant_aura[slot]);
        else milus_radiant_apply(slot, count);
    }
    if ((gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) == 9)
        for (slot = 0; slot < 2; ++slot) {
            DisplayObject *object = D_800E9EF0[slot];
            if (object && MonsterEffects_IsMonsterSlot(object->field_6A) &&
                D_800EA0E8[slot].field_30 == D_801A7AD8[object->field_6A].card_id)
                D_800EA0E8[slot].field_32 = (u16)Duel_CalcCardStats(&D_801A7AD8[object->field_6A]);
        }
}
static void milus_radiant_rebuilt(int slot)
{
    MonsterEffects_ForgetStatContribution(&milus_radiant_aura[slot]);
    if (MonsterEffects_IsFieldSlotPresent(slot))
        milus_radiant_apply(slot, MonsterEffects_Enabled("milus_radiant") ? milus_radiant_sources() : 0);
}
static int milus_radiant_projected(int side) { (void)side; return milus_radiant_per_source(527); }
const MonsterEffectDefinition g_effect_milus_radiant = {
    "milus_radiant", "527 Milus Radiant", 527, 0, 0, milus_radiant_update, milus_radiant_projected, milus_radiant_rebuilt, 0
};
