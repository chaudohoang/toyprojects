#define D_8009B178_AS_SIDE_ARRAY
#include "monster-effects.h"
#include "effect_state.h"
#include "game/duel_battle_stats.h"
#include "game/duel_card_staging.h"
#include "game/duel_scene_field_actions.h"
#include "game/duel_side_state.h"
#include "game/duel_scene_state.h"
#include "game/display_object_work_slots.h"
#include "game/duel_effect_resource_record.h"
#include "game/duel_trap_resolution.h"
#include "pc/cards/tables.h"
#include <string.h>

extern u8 D_8009B174;
static s32 (*original_compare)(DisplayObject *, DisplayObject *);
static s32 (*original_attack)(DuelCardRecord *, DuelCardRecord *);
static int battle_scope, calculation_scope, override_slot = -1, override_value;

static int matches(DisplayObject *left, DisplayObject *right)
{
    MonsterDamageCalculationState *s = &gMonsterEffectsState.calculation;
    return s->resolved && left && right && left == D_800E9EF0[0] && right == D_800E9EF0[1] &&
        left->field_6A == s->attacker && right->field_6A == s->defender &&
        D_801A7AD8[s->attacker].card_id == s->attacker_card &&
        D_801A7AD8[s->defender].card_id == s->defender_card &&
        MonsterEffects_FieldPhysicalKey(&D_801A7AD8[s->attacker]) == s->attacker_deck &&
        MonsterEffects_FieldPhysicalKey(&D_801A7AD8[s->defender]) == s->defender_deck;
}

static s32 damage_attack(DuelCardRecord *card, DuelCardRecord *opponent)
{
    s32 value = original_attack(card, opponent);
    if ((gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) != 9 && card && opponent &&
        !(card->flags & DUEL_CARD_FLAG_DEFENSE_POSITION) &&
        !(opponent->flags & DUEL_CARD_FLAG_FACE_DOWN))
    {
        value += MonsterEffects_InsectBattleBonus(card->card_id, opponent->card_id);
        if (value > Tables_StatCap(0)) value = Tables_StatCap(0);
    }
    if (calculation_scope && override_slot >= 0 && card == &D_801A7AD8[override_slot])
        return override_value;
    return value;
}

int MonsterEffects_SetDamageCalculationAttack(int slot, int value)
{
    if (!calculation_scope || !MonsterEffects_IsMonsterSlot(slot) || value < 0) return 0;
    override_slot = slot; override_value = MonsterEffects_ClampStat(value);
    return 1;
}

static s32 damage_compare(DisplayObject *left, DisplayObject *right)
{
    MonsterDamageCalculationState *s = &gMonsterEffectsState.calculation;
    int phase = gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK;
    int step = D_8009B174 & 15;
    int attacker, defender;
    s32 result;
    /* The 3D path reconstructs both cards then asks again. Its model outcome
     * must replay the completed exchange, not spend another once-per-turn use. */
    if (phase == 9 && step == 5 && matches(left, right)) return s->result;
    if (!battle_scope || phase != 9 || step != 4 || D_8009B22A ||
        !left || !right || left != D_800E9EF0[0] || right != D_800E9EF0[1])
        return original_compare(left, right);
    if (matches(left, right)) return s->result;
    attacker = left->field_6A; defender = right->field_6A;
    if (!MonsterEffects_IsMonsterSlot(attacker) || !MonsterEffects_IsMonsterSlot(defender) ||
        attacker / 15 != D_8009B1D5 || defender / 15 == D_8009B1D5)
        return original_compare(left, right);
    calculation_scope = 1; override_slot = -1;
    {
        MonsterEffectContext context = {0};
        context.trigger = MONSTER_EFFECT_ON_DAMAGE_CALC;
        context.card_id = D_801A7AD8[defender].card_id;
        context.side = defender / 15; context.slot = defender;
        context.other_card_id = D_801A7AD8[attacker].card_id;
        context.other_side = attacker / 15; context.other_slot = attacker;
        /* Saved flags predate the native reveal and temporary deactivation. */
        context.value = !(D_8009B178[1] & DUEL_CARD_FLAG_FACE_DOWN);
        MonsterEffects_Dispatch(&context);
    }
    result = original_compare(left, right);
    calculation_scope = 0;
    if (override_slot >= 0) {
        s->resolved = 1; s->attacker = attacker; s->defender = defender;
        s->attacker_card = D_801A7AD8[attacker].card_id;
        s->defender_card = D_801A7AD8[defender].card_id;
        s->attacker_deck = MonsterEffects_FieldPhysicalKey(&D_801A7AD8[attacker]);
        s->defender_deck = MonsterEffects_FieldPhysicalKey(&D_801A7AD8[defender]);
        s->result = result; s->attack_slot = override_slot; s->attack_value = override_value;
        if (override_slot == attacker) {
            s->display_borrowed = 1;
            s->display_attack = D_800EA0E8[0].field_32;
            s->display_bonus = D_800EA0E8[0].field_36;
        }
    }
    override_slot = -1;
    return result;
}

void MonsterEffects_BeginDamageCalculation(int active)
{
    battle_scope = active;
}

void MonsterEffects_EndDamageCalculation(void)
{
    battle_scope = calculation_scope = 0; override_slot = -1;
}

void MonsterEffects_ClearDamageCalculation(void)
{
    MonsterDamageCalculationState *s = &gMonsterEffectsState.calculation;
    if (s->display_borrowed && D_800EA0E8[0].field_30 == s->attacker_card) {
        if (D_800EA0E8[0].field_32 == s->attack_value) D_800EA0E8[0].field_32 = s->display_attack;
        if (D_800EA0E8[0].field_36 == 0) D_800EA0E8[0].field_36 = s->display_bonus;
    }
    memset(s, 0, sizeof(*s)); MonsterEffects_EndDamageCalculation();
}

void MonsterEffects_UpdateDamageCalculation(void)
{
    MonsterDamageCalculationState *s = &gMonsterEffectsState.calculation;
    if ((gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) != 9) {
        MonsterEffects_ClearDamageCalculation(); return;
    }
    if (s->display_borrowed && D_800EA0E8[0].field_30 == s->attacker_card) {
        /* Display-only loan: the card's ATK, DEF, equips and terrain never
         * change. Native star presentation must not add +500 back to zero. */
        D_800EA0E8[0].field_32 = (s16)s->attack_value;
        D_800EA0E8[0].field_36 = 0;
    }
}

int MonsterEffects_InstallDamageCalculation(const MemoriesModHost *host)
{
    return host && host->hook &&
        host->hook(host, (void *)func_8001EFD4, (void *)damage_compare, (void **)&original_compare) && original_compare &&
        host->hook(host, (void *)Duel_CalcBattleAttack, (void *)damage_attack, (void **)&original_attack) && original_attack;
}
