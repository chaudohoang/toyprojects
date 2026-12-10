#include "monster-effects.h"
#include "fusion_substitute_api.h"
#include "game/card_constants.h"
#include "game/ai.h"
#include "game/duel_get_base_card_stat.h"
#define D_8009B1B9_AS_SIGNED
#include "game/duel_scene_card_placement.h"
#undef D_8009B1B9_AS_SIGNED
#include "game/display_object_work_slots.h"
#include "game/duel_scene_state.h"
#include "game/ai_script_commands.h"
#include <string.h>
#include "pc/cards/cards.h"
#include "pc/cards/rules.h"
#include "pc/cards/tables.h"

/* Ordered Fusion substitutes are deliberately data-driven. A future monster
 * with the same rule only needs another row here. Only the actual last
 * monster substitutes; trailing equips do not change earlier identities. */
typedef struct {
    int card_id;
    const char *setting_key;
    const char *label, *marker;
} MonsterEffectsFusionSubstituteRule;

static const MonsterEffectsFusionSubstituteRule g_fusion_substitutes[] = {
    {258, "beastking_of_the_swamps", "Beastking: ", "B"},
    {109, "goddess_with_the_third_eye", "Goddess: ", "G"},
    {269, "versago_the_destroyer", "Versago: ", "V"},
    {642, "mystical_sheep_1", "Sheep: ", "S"}
};

enum {
    FUSION_PLACEMENT_NONE = 0,
    FUSION_PLACEMENT_INTERMEDIATE = 1,
    FUSION_PLACEMENT_LAST = 2
};

extern u8 D_8009B174;

static const MemoriesModHost *g_fusion_host;
static int g_fusion_event_token;
static int g_settings_event_token;
static int g_placement_hook_token;
static int g_runtime_applied;
static int g_placement_fusion_context;
static void (*g_original_update_card_placement)(void);
static void (*g_original_ai_complete_fusion)(s32 card_id);
static void (*g_original_ai_find_best_combo)(void);

static const MonsterEffectsFusionSubstituteRule *fusion_substitute_rule(int card_id)
{
    size_t i;
    for (i = 0; i < sizeof(g_fusion_substitutes) / sizeof(g_fusion_substitutes[0]); ++i) {
        if (g_fusion_substitutes[i].card_id == card_id)
            return &g_fusion_substitutes[i];
    }
    return 0;
}

int MonsterEffects_IsFusionSubstitute(int card_id)
{
    return fusion_substitute_rule(card_id) != 0;
}

int MonsterEffects_IsFusionSubstituteEnabled(int card_id)
{
    const MonsterEffectsFusionSubstituteRule *rule = fusion_substitute_rule(card_id);
    return g_runtime_applied && rule && MonsterEffects_Enabled(rule->setting_key);
}

unsigned MonsterEffects_FusionSubstituteEnabledMask(void)
{
    size_t i;
    unsigned mask = 0;
    for (i = 0; i < sizeof(g_fusion_substitutes) / sizeof(g_fusion_substitutes[0]); ++i)
        if (MonsterEffects_IsFusionSubstituteEnabled(g_fusion_substitutes[i].card_id))
            mask |= 1u << i;
    return mask;
}

const char *MonsterEffects_FusionSubstituteLabel(int card_id)
{
    const MonsterEffectsFusionSubstituteRule *rule = fusion_substitute_rule(card_id);
    return rule ? rule->label : "Substitute: ";
}

const char *MonsterEffects_FusionSubstituteMarker(int card_id)
{
    const MonsterEffectsFusionSubstituteRule *rule = fusion_substitute_rule(card_id);
    return rule ? rule->marker : "S";
}

int MonsterEffects_FusionPreviewBridgeActive(void)
{
    return g_runtime_applied;
}

static int printed_attack(int card_id)
{
    return (gDuel_adwCardStats[card_id - 1] & CARD_STAT_VALUE_MASK) * CARD_STAT_SCALE;
}

static int printed_defense(int card_id)
{
    return ((gDuel_adwCardStats[card_id - 1] >> CARD_STAT_DEFENSE_SHIFT) &
            CARD_STAT_VALUE_MASK) * CARD_STAT_SCALE;
}

static int better_fusion_result(int result, int material, int best_result, int best_material)
{
    int value;
    int best_value;

    if (!best_result)
        return 1;
    value = printed_attack(result);
    best_value = printed_attack(best_result);
    if (value != best_value)
        return value < best_value;
    value = printed_defense(result);
    best_value = printed_defense(best_result);
    if (value != best_value)
        return value < best_value;
    if (result != best_result)
        return result < best_result;
    return material < best_material;
}

int MonsterEffects_BestFusionSubstituteResult(int base_card_id,
                                               int substitute_card_id,
                                               int *material_out)
{
    int candidate;
    int best_result = 0;
    int best_material = 0;

    if (material_out)
        *material_out = 0;
    if (!Cards_Valid(base_card_id) || !Cards_Valid(substitute_card_id) ||
        Cards_Type(base_card_id) >= CARD_TYPE_MAGIC ||
        Cards_Type(substitute_card_id) >= CARD_TYPE_MAGIC)
        return 0;

    for (candidate = 1; candidate <= gCard_nCount; ++candidate) {
        int result;
        if (!Cards_Valid(candidate) || Cards_Type(candidate) >= CARD_TYPE_MAGIC)
            continue;
        result = CardRules_Fusion(base_card_id, candidate);
        if (!Cards_Valid(result) || Cards_Type(result) >= CARD_TYPE_MAGIC)
            continue;
        if (better_fusion_result(result, candidate, best_result, best_material)) {
            best_result = result;
            best_material = candidate;
        }
    }

    if (material_out)
        *material_out = best_material;
    return best_result;
}

int MonsterEffects_ResolveFusionSubstitute(int first_card_id, int last_card_id,
                                           int *result_out, int *material_out)
{
    const MonsterEffectsFusionSubstituteRule *last_rule =
        fusion_substitute_rule(last_card_id);
    int result;

    if (result_out)
        *result_out = 0;
    if (material_out)
        *material_out = 0;
    if (!last_rule || !MonsterEffects_Enabled(last_rule->setting_key))
        return 0;

    result = MonsterEffects_BestFusionSubstituteResult(first_card_id,
                                                        last_card_id,
                                                        material_out);
    if (!result)
        return 0;
    if (result_out)
        *result_out = result;
    return 1;
}

/* Optional pure planning service for other mods, notably AI Hard Mode. */
static int shared_terminal_query(int base, int last)
{
    int result = 0;
    if (!MonsterEffects_IsFusionSubstituteEnabled(last)) return 0;
    MonsterEffects_ResolveFusionSubstitute(base, last, &result, 0);
    return result;
}

static const MonsterFusionSubstituteApi g_substitute_api = {
    1, sizeof(MonsterFusionSubstituteApi), shared_terminal_query
};

/* Card placement resolves a selected combo from slot 1 upward. D_8009B1B9 is
 * incremented immediately before the current material is read, so its next
 * value identifies the material whose Fusion check will occur in this update.
 * Later objects' field_68 is the native physical card type, also used by
 * placement to distinguish monsters from spells. Do not inspect used slots. */
static int placement_fusion_context(void)
{
    int next;

    if ((D_8009B174 & 0xF) != 3 || (D_8009B174 & 0x80))
        return FUSION_PLACEMENT_NONE;
    next = (int)D_8009B1B9 + 1;
    if (next < 1 || next > 5 || !D_800E9EF0[next])
        return FUSION_PLACEMENT_NONE;
    for (++next; next <= 5 && D_800E9EF0[next]; ++next)
        if (D_800E9EF0[next]->field_68 < CARD_TYPE_MAGIC)
            return FUSION_PLACEMENT_INTERMEDIATE;
    return FUSION_PLACEMENT_LAST;
}

static void monster_effects_update_card_placement(void)
{
    int previous = g_placement_fusion_context;

    g_placement_fusion_context = placement_fusion_context();
    g_original_update_card_placement();
    g_placement_fusion_context = previous;
}

static void fusion_event(MemoriesModEvent *event)
{
    int result;

    if (!event || event->phase != MEMORIES_BEFORE || event->handled)
        return;
    if (g_placement_fusion_context != FUSION_PLACEMENT_LAST)
        return;
    if (!MonsterEffects_ResolveFusionSubstitute(event->a, event->b,
                                                &result, 0))
        return;

    event->result = result;
    event->handled = 1;
}

/* The retail CPU search treats every successful step as both a possible end
 * point and a possible intermediate point. A Fusion substitute has different
 * rules for those two meanings, so add its wildcard result only as a terminal
 * option. The original search still runs afterward and therefore still tests
 * the same physical Beastking normally when it is used before another card. */
static void ai_record_terminal_result(int result, int index, int modifier)
{
    int stat;
    int depth = gAiScript_State.fusion_depth;
    int j;

    if (depth >= gAiScript_State.fusion_limit ||
        depth >= AI_SCRIPT_COMBO_CARD_COUNT - 1)
        return;

    gAiScript_State.fusion_path[depth] = (u8)index;

    stat = Duel_GetBaseCardStat(result, 0) + modifier;
    if (stat < 0) stat = 0;
    if (stat > Tables_StatCap(0)) stat = Tables_StatCap(0);
    if (stat > gAiScript_State.fusion_best_stat ||
        (stat == gAiScript_State.fusion_best_stat &&
         depth < gAiScript_State.fusion_best_depth)) {
        gAiScript_State.fusion_best_stat = (u16)stat;
        gAiScript_State.fusion_best_depth = (u8)depth;
        for (j = 0; j <= depth; ++j)
            gAiScript_State.combo_cards[j] = gAiScript_State.fusion_path[j];
        gAiScript_State.combo_cards[j] = 0;
    }

    stat = Duel_GetBaseCardStat(result, 1) + modifier;
    if (stat < 0) stat = 0;
    if (stat > Tables_StatCap(1)) stat = Tables_StatCap(1);
    if (stat > gAiScript_State.fusion_best_stat ||
        (stat == gAiScript_State.fusion_best_stat &&
         depth < gAiScript_State.fusion_best_depth)) {
        gAiScript_State.fusion_best_stat = (u16)stat;
        gAiScript_State.fusion_best_depth = (u8)depth;
        for (j = 0; j <= depth; ++j)
            gAiScript_State.combo_cards[j] = gAiScript_State.fusion_path[j];
        gAiScript_State.combo_cards[j] = 0;
    }
}

/* A substituted result may extend only through compatible equipment. This
 * separate suffix search can never feed a wildcard into another monster. */
static void ai_search_equipment_tail(int result, unsigned used, int depth, int modifier)
{
    int i, count = gAiScript_State.fusion_count;
    if (count > HAND_SIZE) count = HAND_SIZE;
    if (depth >= gAiScript_State.fusion_limit || depth >= AI_SCRIPT_COMBO_CARD_COUNT - 1) return;
    for (i = 0; i < count; ++i) {
        int index = i + AI_SLOT_OWN_HAND_FIRST;
        int equip = gDuel_aActiveCards[index].card_id;
        int next, room;
        if ((used & (1u << i)) || !Cards_Valid(equip) || Cards_Type(equip) != CARD_TYPE_EQUIP ||
            Ai_IsCardInSets(gAiScript_State.fusion_set, index) ||
            CardRules_Fusion(result, equip) || !CardRules_Equip(equip, result)) continue;
        next = modifier + Tables_EquipBonus(equip, result, equip == 657 ? 1000 : 500);
        room = 2 * Tables_StatCapEither();
        if (room > TABLES_LIMIT_STAT_MAX) room = TABLES_LIMIT_STAT_MAX;
        if (next > room) next = room;
        if (next < -room) next = -room;
        gAiScript_State.fusion_depth = (u8)depth;
        ai_record_terminal_result(result, index, next);
        ai_search_equipment_tail(result, used | (1u << i), depth + 1, next);
    }
}

static void ai_consider_terminal_substitutes(s32 base_card_id)
{
    int i, count = gAiScript_State.fusion_count;
    unsigned used = 0;
    u8 saved_depth = gAiScript_State.fusion_depth;
    u8 saved_path[sizeof(gAiScript_State.fusion_path)];

    if (!MonsterEffects_Enabled(0))
        return;
    if (count > HAND_SIZE) count = HAND_SIZE;
    memcpy(saved_path, gAiScript_State.fusion_path, sizeof(saved_path));
    for (i = 0; i < count; ++i) if (gAiScript_State.fusion_used[i]) used |= 1u << i;
    for (i = 0; i < count; ++i) {
        int index;
        int card_id;
        int result;

        if (gAiScript_State.fusion_used[i])
            continue;
        index = i + AI_SLOT_OWN_HAND_FIRST;
        card_id = gDuel_aActiveCards[index].card_id;
        if (!fusion_substitute_rule(card_id))
            continue;
        if (Ai_IsCardInSets(gAiScript_State.fusion_set, index))
            continue;
        if (!MonsterEffects_ResolveFusionSubstitute(base_card_id, card_id,
                                                    &result, 0))
            continue;
        gAiScript_State.fusion_depth = saved_depth;
        ai_record_terminal_result(result, index, 0);
        ai_search_equipment_tail(result, used | (1u << i), saved_depth + 1, 0);
    }
    gAiScript_State.fusion_depth = saved_depth;
    memcpy(gAiScript_State.fusion_path, saved_path, sizeof(saved_path));
}

static void monster_effects_ai_complete_fusion(s32 card_id)
{
    ai_consider_terminal_substitutes(card_id);
    g_original_ai_complete_fusion(card_id);
}

/* FindBestCombo skips all hand-root recursion for limits below three, even
 * though a physical hand card plus Beastking is a legal two-card queue. Its
 * field-root recursion also marks fusion_used[field_slot] as if that field
 * card consumed the corresponding hand slot. Supplement the completed search
 * with correctly indexed, terminal-only substitute routes, then update the
 * opcode's result classification so the script actually executes the combo. */
static void ai_search_substitute_ends(int base_card_id, unsigned used, int depth)
{
    int i;
    int count = gAiScript_State.fusion_count;
    if (count > HAND_SIZE) count = HAND_SIZE;
    if (depth >= gAiScript_State.fusion_limit ||
        depth >= AI_SCRIPT_COMBO_CARD_COUNT - 1) return;
    for (i = 0; i < count; ++i) {
        int index = i + AI_SLOT_OWN_HAND_FIRST;
        int incoming = gDuel_aActiveCards[index].card_id;
        int result;
        if ((used & (1u << i)) || !Cards_Valid(incoming) ||
            Ai_IsCardInSets(gAiScript_State.fusion_set, index)) continue;
        gAiScript_State.fusion_depth = (u8)depth;
        if (MonsterEffects_ResolveFusionSubstitute(base_card_id, incoming, &result, 0)) {
            ai_record_terminal_result(result, index, 0);
            ai_search_equipment_tail(result, used | (1u << i), depth + 1, 0);
            gAiScript_State.fusion_depth = (u8)depth;
        }
        /* Only the ordinary result may continue to another material. */
        result = CardRules_Fusion(base_card_id, incoming);
        if (Cards_Valid(result) && Cards_Type(result) < CARD_TYPE_MAGIC) {
            gAiScript_State.fusion_path[depth] = (u8)index;
            ai_search_substitute_ends(result, used | (1u << i), depth + 1);
        }
    }
}

static void ai_supplement_substitute_combos(void)
{
    int i, has_substitute = 0;
    int count = gAiScript_State.fusion_count;
    u8 saved_depth = gAiScript_State.fusion_depth;
    u8 saved_path[sizeof(gAiScript_State.fusion_path)];
    if (!MonsterEffects_Enabled(0) || gAiScript_State.fusion_limit < 2) return;
    if (count > HAND_SIZE) count = HAND_SIZE;
    for (i = 0; i < count; ++i) {
        int index = i + AI_SLOT_OWN_HAND_FIRST;
        const MonsterEffectsFusionSubstituteRule *rule =
            fusion_substitute_rule(gDuel_aActiveCards[index].card_id);
        if (rule && MonsterEffects_Enabled(rule->setting_key) &&
            !Ai_IsCardInSets(gAiScript_State.fusion_set, index)) has_substitute = 1;
    }
    if (!has_substitute) return;
    memcpy(saved_path, gAiScript_State.fusion_path, sizeof(saved_path));
    for (i = 0; i < DUEL_FIELD_ROW_SIZE; ++i) {
        int index = i + AI_SLOT_OWN_MONSTER_FIRST;
        int base = gDuel_aActiveCards[index].card_id;
        if (!Cards_Valid(base) || Cards_Type(base) >= CARD_TYPE_MAGIC ||
            Ai_IsCardInSets(gAiScript_State.fusion_set, index)) continue;
        gAiScript_State.fusion_path[0] = (u8)index;
        ai_search_substitute_ends(base, 0, 1);
    }
    for (i = 0; i < count; ++i) {
        int index = i + AI_SLOT_OWN_HAND_FIRST;
        int base = gDuel_aActiveCards[index].card_id;
        if (!Cards_Valid(base) || Cards_Type(base) >= CARD_TYPE_MAGIC ||
            Ai_IsCardInSets(gAiScript_State.fusion_set, index)) continue;
        gAiScript_State.fusion_path[0] = (u8)index;
        ai_search_substitute_ends(base, 1u << i, 1);
    }
    gAiScript_State.fusion_depth = saved_depth;
    memcpy(gAiScript_State.fusion_path, saved_path, sizeof(saved_path));
}

static void monster_effects_ai_find_best_combo(void)
{
    int dest = -1;
    u16 before_stat;
    u8 before_combo[AI_SCRIPT_COMBO_CARD_COUNT];
    /* Capture the result register without advancing or modifying the VM. */
    if (gAiScript_State.script_cursor) dest = gAiScript_State.script_cursor[2];
    g_original_ai_find_best_combo();
    if (dest < 0 || dest >= AI_SCRIPT_MEMORY_COUNT) return;
    before_stat = gAiScript_State.fusion_best_stat;
    memcpy(before_combo, gAiScript_State.combo_cards, sizeof(before_combo));
    ai_supplement_substitute_combos();
    if (before_stat == gAiScript_State.fusion_best_stat &&
        !memcmp(before_combo, gAiScript_State.combo_cards, sizeof(before_combo))) return;
    if (!gAiScript_State.combo_cards[0]) gAiScript_aMemory[dest] = 3;
    else if (gAiScript_State.combo_cards[0] >= AI_SLOT_OWN_SPELL_FIRST)
        gAiScript_aMemory[dest] = 0;
    else gAiScript_aMemory[dest] = gAiScript_State.combo_cards[1] ? 1 : 2;
}

static int fusion_substitute_enabled(void)
{
    size_t i;
    if (!g_runtime_applied)
        return 0;
    for (i = 0; i < sizeof(g_fusion_substitutes) / sizeof(g_fusion_substitutes[0]); ++i) {
        if (MonsterEffects_Enabled(g_fusion_substitutes[i].setting_key))
            return 1;
    }
    return 0;
}

int MonsterEffects_FusionSubstitutesEnabled(void)
{
    return fusion_substitute_enabled();
}

int MonsterEffects_SyncFusionSubstituteEvents(void)
{
    int enabled;

    if (!g_fusion_host || !g_fusion_host->subscribe || !g_fusion_host->unsubscribe ||
        !g_fusion_host->hook || !g_fusion_host->unhook)
        return 0;
    /* The stock helper only runs in phase 4 (hand selection). Our gameplay
     * interception exists only in phase 7 (card placement), so its custom-code
     * guard sees the original rules unchanged throughout hand selection. */
    enabled = fusion_substitute_enabled() &&
        (gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) == 7;
    if (enabled && !g_placement_hook_token) {
        g_placement_hook_token = g_fusion_host->hook(g_fusion_host,
            (void *)DuelScene_UpdateCardPlacement,
            (void *)monster_effects_update_card_placement,
            (void **)&g_original_update_card_placement);
        if (!g_placement_hook_token) return 0;
    }
    if (enabled && !g_fusion_event_token) {
        g_fusion_event_token = g_fusion_host->subscribe(
            g_fusion_host, MEMORIES_EVENT_FUSION, 0, fusion_event);
        if (!g_fusion_event_token) {
            g_fusion_host->unhook(g_fusion_host, g_placement_hook_token);
            g_placement_hook_token = 0;
            return 0;
        }
    } else if (!enabled && g_fusion_event_token) {
        g_fusion_host->unsubscribe(g_fusion_host, g_fusion_event_token);
        g_fusion_event_token = 0;
    }
    if (!enabled && g_placement_hook_token) {
        g_fusion_host->unhook(g_fusion_host, g_placement_hook_token);
        g_placement_hook_token = 0;
    }
    return 1;
}

static void settings_event(MemoriesModEvent *event)
{
    if (event && event->phase == MEMORIES_AFTER) {
        MonsterEffects_InvalidateFusionPreview();
        MonsterEffects_SyncFusionSubstituteEvents();
    }
}

int MonsterEffects_InstallFusionSubstituteEvents(const MemoriesModHost *host)
{
    if (!host || !host->subscribe || !host->unsubscribe || !host->hook || !host->unhook)
        return 0;
    if (!host->provide || !host->provide(host, "fusion-substitute-v1",
                                         (void *)&g_substitute_api)) return 0;
    g_fusion_host = host;
    g_runtime_applied = host->applied ? host->applied(host) : 1;

    if (!host->hook(host,
                    (void *)Ai_CompleteFusion,
                    (void *)monster_effects_ai_complete_fusion,
                    (void **)&g_original_ai_complete_fusion))
        return 0;
    if (!host->hook(host, (void *)AiScript_FindBestCombo,
                    (void *)monster_effects_ai_find_best_combo,
                    (void **)&g_original_ai_find_best_combo))
        return 0;

    g_settings_event_token = host->subscribe(host, MEMORIES_EVENT_SETTINGS, 0,
                                             settings_event);
    if (!g_settings_event_token)
        return 0;
    if (!host->subscribe(host, MEMORIES_EVENT_LOAD, 0, settings_event))
        return 0;
    return MonsterEffects_SyncFusionSubstituteEvents();
}

void MonsterEffects_SetFusionSubstituteEventsApplied(int on)
{
    g_runtime_applied = on != 0;
    MonsterEffects_InvalidateFusionPreview();
    MonsterEffects_SyncFusionSubstituteEvents();
}
