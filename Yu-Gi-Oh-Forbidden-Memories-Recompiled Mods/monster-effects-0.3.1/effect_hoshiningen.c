#include "monster-effects.h"
#include "game/duel_scene_state.h"
#include "game/display_object_work_slots.h"
#include "game/duel_effect_resource_record.h"
#include "pc/cards/cards.h"
static MonsterEffectStatContribution aura[DUEL_CARD_RECORD_COUNT];
static int sources(void)
{
    int slot, count = 0;
    for (slot = 0; slot < DUEL_CARD_RECORD_COUNT; ++slot)
        if (MonsterEffects_IsMonsterSlot(slot) && D_801A7AD8[slot].card_id == 492 &&
            MonsterEffects_IsFaceUpFieldSlot(slot)) ++count;
    return count;
}
static int per_source(int id)
{
    int attribute = Cards_Attribute(id);
    return attribute == 0 ? 500 : attribute == 1 ? -400 : 0;
}
int MonsterEffects_HoshiningenBonus(int id)
{
    return MonsterEffects_Enabled("hoshiningen") ? sources() * per_source(id) : 0;
}
static void apply(int slot, int count)
{
    DuelCardRecord *card = &D_801A7AD8[slot], copy = *card;
    copy.flags |= DUEL_CARD_FLAG_OCCUPIED;
    MonsterEffects_SetAttackContribution(&copy, &aura[slot],
        MonsterEffects_IsFaceUpFieldSlot(slot) ? count * per_source(card->card_id) : 0);
    card->attack = copy.attack;
}
static void hoshiningen_update(int enabled)
{
    int slot, count = enabled ? sources() : 0;
    for (slot = 0; slot < DUEL_CARD_RECORD_COUNT; ++slot) {
        if (!MonsterEffects_IsMonsterSlot(slot)) continue;
        if (!MonsterEffects_IsFieldSlotPresent(slot)) MonsterEffects_ForgetStatContribution(&aura[slot]);
        else apply(slot, count);
    }
    if ((gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) == 9)
        for (slot = 0; slot < 2; ++slot) {
            DisplayObject *object = D_800E9EF0[slot];
            if (object && MonsterEffects_IsMonsterSlot(object->field_6A) &&
                D_800EA0E8[slot].field_30 == D_801A7AD8[object->field_6A].card_id)
                D_800EA0E8[slot].field_32 = (u16)Duel_CalcCardStats(&D_801A7AD8[object->field_6A]);
        }
}
static void hoshiningen_rebuilt(int slot)
{
    MonsterEffects_ForgetStatContribution(&aura[slot]);
    if (MonsterEffects_IsFieldSlotPresent(slot))
        apply(slot, MonsterEffects_Enabled("hoshiningen") ? sources() : 0);
}
static int projected(int side) { (void)side; return per_source(492); }
const MonsterEffectDefinition g_effect_hoshiningen = {
    "hoshiningen", "492 Hoshiningen", 492, 0, 0, hoshiningen_update, projected, hoshiningen_rebuilt, 0
};
