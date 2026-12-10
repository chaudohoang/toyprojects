#include "monster-effects.h"
#include "game/duel_scene_state.h"
#include "game/display_object_work_slots.h"
#include "game/duel_effect_resource_record.h"
#include "pc/cards/cards.h"
static MonsterEffectStatContribution star_boy_aura[DUEL_CARD_RECORD_COUNT];
static int star_boy_sources(void)
{
    int slot, count = 0;
    for (slot = 0; slot < DUEL_CARD_RECORD_COUNT; ++slot)
        if (MonsterEffects_IsMonsterSlot(slot) && D_801A7AD8[slot].card_id == 524 &&
            MonsterEffects_IsFaceUpFieldSlot(slot)) ++count;
    return count;
}
static int star_boy_per_source(int id)
{
    int attribute = Cards_Attribute(id);
    return attribute == 3 ? 500 : attribute == 4 ? -400 : 0;
}
int MonsterEffects_StarBoyBonus(int id)
{
    return MonsterEffects_Enabled("star_boy") ? star_boy_sources() * star_boy_per_source(id) : 0;
}
static void star_boy_apply(int slot, int count)
{
    DuelCardRecord *card = &D_801A7AD8[slot], copy = *card;
    copy.flags |= DUEL_CARD_FLAG_OCCUPIED;
    MonsterEffects_SetAttackContribution(&copy, &star_boy_aura[slot],
        MonsterEffects_IsFaceUpFieldSlot(slot) ? count * star_boy_per_source(card->card_id) : 0);
    card->attack = copy.attack;
}
static void star_boy_update(int enabled)
{
    int slot, count = enabled ? star_boy_sources() : 0;
    for (slot = 0; slot < DUEL_CARD_RECORD_COUNT; ++slot) {
        if (!MonsterEffects_IsMonsterSlot(slot)) continue;
        if (!MonsterEffects_IsFieldSlotPresent(slot)) MonsterEffects_ForgetStatContribution(&star_boy_aura[slot]);
        else star_boy_apply(slot, count);
    }
    if ((gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) == 9)
        for (slot = 0; slot < 2; ++slot) {
            DisplayObject *object = D_800E9EF0[slot];
            if (object && MonsterEffects_IsMonsterSlot(object->field_6A) &&
                D_800EA0E8[slot].field_30 == D_801A7AD8[object->field_6A].card_id)
                D_800EA0E8[slot].field_32 = (u16)Duel_CalcCardStats(&D_801A7AD8[object->field_6A]);
        }
}
static void star_boy_rebuilt(int slot)
{
    MonsterEffects_ForgetStatContribution(&star_boy_aura[slot]);
    if (MonsterEffects_IsFieldSlotPresent(slot))
        star_boy_apply(slot, MonsterEffects_Enabled("star_boy") ? star_boy_sources() : 0);
}
static int star_boy_projected(int side) { (void)side; return star_boy_per_source(524); }
const MonsterEffectDefinition g_effect_star_boy = {
    "star_boy", "524 Star Boy", 524, 0, 0, star_boy_update, star_boy_projected, star_boy_rebuilt, 0
};
