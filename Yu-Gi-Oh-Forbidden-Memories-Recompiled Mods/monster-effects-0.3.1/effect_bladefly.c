#include "monster-effects.h"
#include "game/duel_scene_state.h"
#include "game/display_object_work_slots.h"
#include "game/duel_effect_resource_record.h"
#include "pc/cards/cards.h"
static MonsterEffectStatContribution bladefly_aura[DUEL_CARD_RECORD_COUNT];
static int bladefly_sources(void)
{
    int slot, count = 0;
    for (slot = 0; slot < DUEL_CARD_RECORD_COUNT; ++slot)
        if (MonsterEffects_IsMonsterSlot(slot) && D_801A7AD8[slot].card_id == 609 &&
            MonsterEffects_IsFaceUpFieldSlot(slot)) ++count;
    return count;
}
static int bladefly_per_source(int id)
{
    int attribute = Cards_Attribute(id);
    return attribute == 5 ? 500 : attribute == 2 ? -400 : 0;
}
int MonsterEffects_BladeflyBonus(int id)
{
    return MonsterEffects_Enabled("bladefly") ? bladefly_sources() * bladefly_per_source(id) : 0;
}
static void bladefly_apply(int slot, int count)
{
    DuelCardRecord *card = &D_801A7AD8[slot], copy = *card;
    copy.flags |= DUEL_CARD_FLAG_OCCUPIED;
    MonsterEffects_SetAttackContribution(&copy, &bladefly_aura[slot],
        MonsterEffects_IsFaceUpFieldSlot(slot) ? count * bladefly_per_source(card->card_id) : 0);
    card->attack = copy.attack;
}
static void bladefly_update(int enabled)
{
    int slot, count = enabled ? bladefly_sources() : 0;
    for (slot = 0; slot < DUEL_CARD_RECORD_COUNT; ++slot) {
        if (!MonsterEffects_IsMonsterSlot(slot)) continue;
        if (!MonsterEffects_IsFieldSlotPresent(slot)) MonsterEffects_ForgetStatContribution(&bladefly_aura[slot]);
        else bladefly_apply(slot, count);
    }
    if ((gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) == 9)
        for (slot = 0; slot < 2; ++slot) {
            DisplayObject *object = D_800E9EF0[slot];
            if (object && MonsterEffects_IsMonsterSlot(object->field_6A) &&
                D_800EA0E8[slot].field_30 == D_801A7AD8[object->field_6A].card_id)
                D_800EA0E8[slot].field_32 = (u16)Duel_CalcCardStats(&D_801A7AD8[object->field_6A]);
        }
}
static void bladefly_rebuilt(int slot)
{
    MonsterEffects_ForgetStatContribution(&bladefly_aura[slot]);
    if (MonsterEffects_IsFieldSlotPresent(slot))
        bladefly_apply(slot, MonsterEffects_Enabled("bladefly") ? bladefly_sources() : 0);
}
static int bladefly_projected(int side) { (void)side; return bladefly_per_source(609); }
const MonsterEffectDefinition g_effect_bladefly = {
    "bladefly", "609 Bladefly", 609, 0, 0, bladefly_update, bladefly_projected, bladefly_rebuilt, 0
};
