#include "monster-effects.h"
#include "projected_attack_api.h"
#include "game/func_80027DF8.h"
#include "game/duel_side_state.h"
#include "game/ai_script_commands.h"
#include "game/duel_get_base_card_stat.h"
#include "game/text_encode_decimal_digits.h"
#include "game/duel_field_display_objects.h"
#include "game/text_box_lifecycle.h"
#include "game/text_staging.h"
#include "pc/cards/tables.h"
#include <stdint.h>

static const MemoriesModHost *forecast_host;
static void (*original_snapshot)(AiActiveCard *, s32);
static void (*original_combo)(void);
static void (*original_complete)(s32);
static s32 (*original_base_stat)(s32, s32);
static void (*original_digits)(s32, s32, u8 *);
static void (*original_selected)(DuelFieldDisplaySource *, s32);
static void *(*original_text_box)(s32, s32, s32, s32, s32, s32);
static int combo_scope, draw_attack, draw_defense, draw_digit, draw_active;
static int selected_index = -1;

int MonsterEffects_ProjectedAttackBonus(int id, int side)
{
    const MonsterEffectDefinition *const *registry;
    size_t n, i;
    if (side < 0 || side >= DUEL_SIDE_COUNT || !forecast_host ||
        !forecast_host->applied(forecast_host)) return 0;
    int aura = MonsterEffects_AttributeAuraBonus(id);
    registry = MonsterEffects_Registry(&n);
    for (i = 0; i < n; ++i)
        if (registry[i]->card_id == id && registry[i]->projected_attack_bonus &&
            MonsterEffects_Enabled(registry[i]->setting_key))
            return aura + registry[i]->projected_attack_bonus(side);
    return aura;
}

int MonsterEffects_ProjectedDefenseBonus(int id, int side)
{
    const MonsterEffectDefinition *const *registry;
    size_t n, i;
    if (side < 0 || side >= DUEL_SIDE_COUNT || !forecast_host ||
        !forecast_host->applied(forecast_host)) return 0;
    registry = MonsterEffects_Registry(&n);
    for (i = 0; i < n; ++i)
        if (registry[i]->card_id == id && registry[i]->projected_defense_bonus &&
            MonsterEffects_Enabled(registry[i]->setting_key))
            return registry[i]->projected_defense_bonus(side);
    return 0;
}

static int hand_side(const DuelCardRecord *card)
{
    uintptr_t offset, start = (uintptr_t)D_801A7AD8;
    if (!card || (uintptr_t)card < start) return -1;
    offset = (uintptr_t)card - start;
    if (offset >= sizeof(DuelCardRecord) * DUEL_CARD_RECORD_COUNT ||
        offset % sizeof(DuelCardRecord)) return -1;
    offset /= sizeof(DuelCardRecord);
    return offset % 15 < HAND_SIZE ? (int)offset / 15 : -1;
}

int MonsterEffects_ProjectedHandStats(const DuelCardRecord *card)
{
    DuelCardRecord copy;
    int side = hand_side(card), bonus, defense;
    if (side < 0 || !(card->flags & DUEL_CARD_FLAG_OCCUPIED))
        return Duel_CalcCardStats((DuelCardRecord *)card);
    bonus = MonsterEffects_ProjectedAttackBonus(card->card_id, side);
    defense = MonsterEffects_ProjectedDefenseBonus(card->card_id, side);
    if (!bonus && !defense) return Duel_CalcCardStats((DuelCardRecord *)card);
    copy = *card;
    /* Use a copy to preserve physical identity, modifiers, and native terrain.
     * Do not intercept CalcCardStats: that disables the native Fusion Helper. */
    copy.attack = MonsterEffects_ClampStat(copy.attack + bonus);
    copy.defense = MonsterEffects_ClampStat(copy.defense + defense);
    return Duel_CalcCardStats(&copy);
}

void MonsterEffects_BeginHandStatDraw(DisplayObject *object)
{
    draw_active = 0;
    draw_digit = 0;
    if (object && !object->field_67 && object->field_6A < DUEL_CARD_RECORD_COUNT) {
        DuelCardRecord *card = &D_801A7AD8[object->field_6A];
        int side = hand_side(card);
        if (side >= 0 && (card->flags & DUEL_CARD_FLAG_OCCUPIED) &&
            (MonsterEffects_ProjectedAttackBonus(card->card_id, side) ||
             MonsterEffects_ProjectedDefenseBonus(card->card_id, side))) {
            unsigned stats = (unsigned)MonsterEffects_ProjectedHandStats(card);
            draw_active = 1;
            draw_attack = (u16)stats; draw_defense = (u16)(stats >> 16);
        }
    }
}

void MonsterEffects_EndHandStatDraw(void) { draw_active = 0; }

static void projected_digits(s32 value, s32 digits, u8 *out)
{
    /* Card frame emits ATK then DEF. Ordinal/other text paths are not scoped. */
    if (draw_active) {
        if (draw_digit == 0) value = draw_attack;
        else if (draw_digit == 1) value = draw_defense;
        ++draw_digit;
    }
    original_digits(value, digits, out);
}

static void projected_selected(DuelFieldDisplaySource *source, s32 index)
{
    int saved = selected_index;
    selected_index = index;
    original_selected(source, index);
    selected_index = saved;
}

static void *projected_text_box(s32 index, s32 style, s32 x, s32 y, s32 w, s32 h)
{
    if (selected_index >= 0 && selected_index < DUEL_CARD_RECORD_COUNT) {
        DuelCardRecord *card = &D_801A7AD8[selected_index];
        int side = hand_side(card);
        if (side >= 0 && (card->flags & DUEL_CARD_FLAG_OCCUPIED) &&
            (MonsterEffects_ProjectedAttackBonus(card->card_id, side) ||
             MonsterEffects_ProjectedDefenseBonus(card->card_id, side))) {
            unsigned stats = (unsigned)MonsterEffects_ProjectedHandStats(card);
            D_801D5608[0].card_stats.attack = (u16)stats;
            D_801D5608[0].card_stats.defense = (u16)(stats >> 16);
        }
    }
    return original_text_box(index, style, x, y, w, h);
}

static int capped_stat(int value, int defense)
{
    int cap = Tables_StatCap(defense);
    return value < 0 ? 0 : value > cap ? cap : value;
}

static void projected_snapshot(AiActiveCard *out, s32 side)
{
    int i;
    original_snapshot(out, side);
    if (side < 0 || side >= DUEL_SIDE_COUNT) return;
    /* Native future-Deck enumeration does not know our consumed tombstones.
     * Preserve held slots, compact only the future tail, and preserve each
     * candidate's physical deck_index for either AI's materialization. */
    int held=0,read,write;
    for(i=0;i<HAND_SIZE;++i) if(D_800E9FF0[side].hand[i]>=0) ++held;
    write=10+held;
    for(read=write;read<55 && out[read].card_id;++read) {
        int key=out[read].deck_index;
        if(side && key<DECK_SIZE) key+=DECK_SIZE;
        if(key>=side*DECK_SIZE && key<(side+1)*DECK_SIZE &&
           (gDuel_aDeckCardRecords[key].flags_04&0x80)) continue;
        out[write++]=out[read];
    }
    for(i=write;i<=read && i<55;++i) out[i]=(AiActiveCard){0};
    /* Field entries already contain the real continuous bonus. Only future
     * plays (hand and native deck window) receive the prospective bonus. */
    for (i = 10; i < 55 && out[i].card_id; ++i) {
        out[i].attack = capped_stat(out[i].attack +
            MonsterEffects_ProjectedAttackBonus(out[i].card_id, side), 0);
        out[i].defense = capped_stat(out[i].defense +
            MonsterEffects_ProjectedDefenseBonus(out[i].card_id, side), 1);
    }
}

static s32 projected_base_stat(s32 id, s32 defense)
{
    int stat = original_base_stat(id, defense);
    return combo_scope ? capped_stat(stat + (defense ?
        MonsterEffects_ProjectedDefenseBonus(id, D_8009B1D5) :
        MonsterEffects_ProjectedAttackBonus(id, D_8009B1D5)), defense) : stat;
}

static void projected_combo(void)
{
    ++combo_scope;
    original_combo();
    --combo_scope;
}
static void projected_complete(s32 id)
{
    ++combo_scope;
    original_complete(id);
    --combo_scope;
}

int MonsterEffects_InstallProjectedStats(const MemoriesModHost *host)
{
    static const MonsterProjectedAttackApi api = {1, sizeof(api),
        MonsterEffects_ProjectedAttackBonus, MonsterEffects_ProjectedDefenseBonus};
    if (!host || !host->hook || !host->applied || !host->provide) return 0;
    forecast_host = host;
#define FORECAST_HOOK(fn, replacement, original) \
    if (!host->hook(host, (void *)fn, (void *)replacement, (void **)&original) || !original) return 0
    FORECAST_HOOK(func_80027DF8, projected_snapshot, original_snapshot);
    FORECAST_HOOK(AiScript_FindBestCombo, projected_combo, original_combo);
    FORECAST_HOOK(Ai_CompleteFusion, projected_complete, original_complete);
    FORECAST_HOOK(Duel_GetBaseCardStat, projected_base_stat, original_base_stat);
    FORECAST_HOOK(Text_EncodeDecimalDigits, projected_digits, original_digits);
    FORECAST_HOOK(func_80023144, projected_selected, original_selected);
    FORECAST_HOOK(TextBox_Create, projected_text_box, original_text_box);
#undef FORECAST_HOOK
    return host->provide(host, "projected-attack-v1", (void *)&api);
}
