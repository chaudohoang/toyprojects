#include "monster-effects.h"
#include "game/duel_scene_state.h"
#include "game/display_object_work_slots.h"
#include "game/duel_effect_resource_record.h"
#include "pc/cards/cards.h"

static MonsterEffectStatContribution pet_attack[DUEL_CARD_RECORD_COUNT];
static MonsterEffectStatContribution pet_defense[DUEL_CARD_RECORD_COUNT];

static int harpie_lady(int id)
{
    /* Canonical retail identities survive a language pack. Explicitly named
     * replacements and extra cards obey their own decoded names. */
    if (!Cards_NameText(id) && (Cards_BaseId(id) == 62 || Cards_BaseId(id) == 63)) return 1;
    return MonsterEffects_CardNameContains(id, "Harpie Lady");
}

static int pet_projected_bonus(int side)
{
    int slot, count = 0;
    if (side < 0 || side >= DUEL_SIDE_COUNT) return 0;
    for (slot = 0; slot < DUEL_CARD_RECORD_COUNT; ++slot)
        if (MonsterEffects_IsFaceUpFieldSlot(slot) && harpie_lady(D_801A7AD8[slot].card_id)) ++count;
    return count * 300;
}

static void pet_apply(int slot, int bonus)
{
    DuelCardRecord *card = &D_801A7AD8[slot], staged = *card;
    /* A native combatant is present despite temporary deactivation. Apply
     * via a copy so no OCCUPIED/Set/position/identity flags are borrowed. */
    staged.flags |= DUEL_CARD_FLAG_OCCUPIED;
    MonsterEffects_SetAttackContribution(&staged, &pet_attack[slot], bonus);
    MonsterEffects_SetDefenseContribution(&staged, &pet_defense[slot], bonus);
    card->attack = staged.attack; card->defense = staged.defense;
}

static void pet_update(int enabled)
{
    int slot, bonus = enabled ? pet_projected_bonus(0) : 0;
    for (slot = 0; slot < DUEL_CARD_RECORD_COUNT; ++slot) {
        if (!MonsterEffects_IsMonsterSlot(slot)) continue;
        if (D_801A7AD8[slot].card_id != 386 || !MonsterEffects_IsFieldSlotPresent(slot)) {
            MonsterEffects_ForgetStatContribution(&pet_attack[slot]);
            MonsterEffects_ForgetStatContribution(&pet_defense[slot]);
            continue;
        }
        pet_apply(slot, bonus);
    }
    /* The expanded battle panels were filled before a Set Harpie's reveal.
     * Refresh only this card's base panel; guardian-star fields stay native. */
    if ((gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) == 9) {
        for (slot = 0; slot < 2; ++slot) {
            DisplayObject *object = D_800E9EF0[slot];
            if (object && MonsterEffects_IsMonsterSlot(object->field_6A) &&
                D_801A7AD8[object->field_6A].card_id == 386 && D_800EA0E8[slot].field_30 == 386) {
                int stats = Duel_CalcCardStats(&D_801A7AD8[object->field_6A]);
                D_800EA0E8[slot].field_32 = (u16)stats;
                D_800EA0E8[slot].field_34 = (u16)((unsigned)stats >> 16);
            }
        }
    }
}

static void pet_record_rebuilt(int slot)
{
    MonsterEffects_ForgetStatContribution(&pet_attack[slot]);
    MonsterEffects_ForgetStatContribution(&pet_defense[slot]);
    if (D_801A7AD8[slot].card_id == 386 && D_801A7AD8[slot].data &&
        MonsterEffects_Enabled("harpies_pet_dragon")) pet_apply(slot, pet_projected_bonus(slot / 15));
}

const MonsterEffectDefinition g_effect_harpies_pet_dragon = {
    "harpies_pet_dragon", "386 Harpie's Pet Dragon", 386,
    0, 0, pet_update, pet_projected_bonus, pet_record_rebuilt, pet_projected_bonus
};
