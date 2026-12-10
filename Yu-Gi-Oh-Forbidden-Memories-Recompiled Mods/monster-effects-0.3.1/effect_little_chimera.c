#include "monster-effects.h"
#include "game/duel_scene_state.h"
#include "game/display_object_work_slots.h"
#include "game/duel_effect_resource_record.h"
#include "pc/cards/cards.h"
static MonsterEffectStatContribution little_chimera_aura[DUEL_CARD_RECORD_COUNT];
static int little_chimera_sources(void)
{
    int slot, count = 0;
    for (slot = 0; slot < DUEL_CARD_RECORD_COUNT; ++slot)
        if (MonsterEffects_IsMonsterSlot(slot) && D_801A7AD8[slot].card_id == 598 &&
            MonsterEffects_IsFaceUpFieldSlot(slot)) ++count;
    return count;
}
static int little_chimera_per_source(int id)
{
    int attribute = Cards_Attribute(id);
    return attribute == 4 ? 500 : attribute == 3 ? -400 : 0;
}
int MonsterEffects_LittleChimeraBonus(int id)
{
    return MonsterEffects_Enabled("little_chimera") ? little_chimera_sources() * little_chimera_per_source(id) : 0;
}
static void little_chimera_apply(int slot, int count)
{
    DuelCardRecord *card = &D_801A7AD8[slot], copy = *card;
    copy.flags |= DUEL_CARD_FLAG_OCCUPIED;
    MonsterEffects_SetAttackContribution(&copy, &little_chimera_aura[slot],
        MonsterEffects_IsFaceUpFieldSlot(slot) ? count * little_chimera_per_source(card->card_id) : 0);
    card->attack = copy.attack;
}
static void little_chimera_update(int enabled)
{
    int slot, count = enabled ? little_chimera_sources() : 0;
    for (slot = 0; slot < DUEL_CARD_RECORD_COUNT; ++slot) {
        if (!MonsterEffects_IsMonsterSlot(slot)) continue;
        if (!MonsterEffects_IsFieldSlotPresent(slot)) MonsterEffects_ForgetStatContribution(&little_chimera_aura[slot]);
        else little_chimera_apply(slot, count);
    }
    if ((gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) == 9)
        for (slot = 0; slot < 2; ++slot) {
            DisplayObject *object = D_800E9EF0[slot];
            if (object && MonsterEffects_IsMonsterSlot(object->field_6A) &&
                D_800EA0E8[slot].field_30 == D_801A7AD8[object->field_6A].card_id)
                D_800EA0E8[slot].field_32 = (u16)Duel_CalcCardStats(&D_801A7AD8[object->field_6A]);
        }
}
static void little_chimera_rebuilt(int slot)
{
    MonsterEffects_ForgetStatContribution(&little_chimera_aura[slot]);
    if (MonsterEffects_IsFieldSlotPresent(slot))
        little_chimera_apply(slot, MonsterEffects_Enabled("little_chimera") ? little_chimera_sources() : 0);
}
static int little_chimera_projected(int side) { (void)side; return little_chimera_per_source(598); }
const MonsterEffectDefinition g_effect_little_chimera = {
    "little_chimera", "598 Little Chimera", 598, 0, 0, little_chimera_update, little_chimera_projected, little_chimera_rebuilt, 0
};
