#include "monster-effects.h"
#include "game/duel_scene_state.h"
#include "game/display_object_work_slots.h"
#include "game/duel_effect_resource_record.h"
#include "pc/cards/cards.h"
static MonsterEffectStatContribution witchs_apprentice_aura[DUEL_CARD_RECORD_COUNT];
static int witchs_apprentice_sources(void)
{
    int slot, count = 0;
    for (slot = 0; slot < DUEL_CARD_RECORD_COUNT; ++slot)
        if (MonsterEffects_IsMonsterSlot(slot) && D_801A7AD8[slot].card_id == 628 &&
            MonsterEffects_IsFaceUpFieldSlot(slot)) ++count;
    return count;
}
static int witchs_apprentice_per_source(int id)
{
    int attribute = Cards_Attribute(id);
    return attribute == 1 ? 500 : attribute == 0 ? -400 : 0;
}
int MonsterEffects_WitchsApprenticeBonus(int id)
{
    return MonsterEffects_Enabled("witchs_apprentice") ? witchs_apprentice_sources() * witchs_apprentice_per_source(id) : 0;
}
static void witchs_apprentice_apply(int slot, int count)
{
    DuelCardRecord *card = &D_801A7AD8[slot], copy = *card;
    copy.flags |= DUEL_CARD_FLAG_OCCUPIED;
    MonsterEffects_SetAttackContribution(&copy, &witchs_apprentice_aura[slot],
        MonsterEffects_IsFaceUpFieldSlot(slot) ? count * witchs_apprentice_per_source(card->card_id) : 0);
    card->attack = copy.attack;
}
static void witchs_apprentice_update(int enabled)
{
    int slot, count = enabled ? witchs_apprentice_sources() : 0;
    for (slot = 0; slot < DUEL_CARD_RECORD_COUNT; ++slot) {
        if (!MonsterEffects_IsMonsterSlot(slot)) continue;
        if (!MonsterEffects_IsFieldSlotPresent(slot)) MonsterEffects_ForgetStatContribution(&witchs_apprentice_aura[slot]);
        else witchs_apprentice_apply(slot, count);
    }
    if ((gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) == 9)
        for (slot = 0; slot < 2; ++slot) {
            DisplayObject *object = D_800E9EF0[slot];
            if (object && MonsterEffects_IsMonsterSlot(object->field_6A) &&
                D_800EA0E8[slot].field_30 == D_801A7AD8[object->field_6A].card_id)
                D_800EA0E8[slot].field_32 = (u16)Duel_CalcCardStats(&D_801A7AD8[object->field_6A]);
        }
}
static void witchs_apprentice_rebuilt(int slot)
{
    MonsterEffects_ForgetStatContribution(&witchs_apprentice_aura[slot]);
    if (MonsterEffects_IsFieldSlotPresent(slot))
        witchs_apprentice_apply(slot, MonsterEffects_Enabled("witchs_apprentice") ? witchs_apprentice_sources() : 0);
}
static int witchs_apprentice_projected(int side) { (void)side; return witchs_apprentice_per_source(628); }
const MonsterEffectDefinition g_effect_witchs_apprentice = {
    "witchs_apprentice", "628 Witch's Apprentice", 628, 0, 0, witchs_apprentice_update, witchs_apprentice_projected, witchs_apprentice_rebuilt, 0
};
