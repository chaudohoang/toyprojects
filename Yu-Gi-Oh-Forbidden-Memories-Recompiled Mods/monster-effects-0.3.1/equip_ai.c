#include "monster-effects.h"
#include "fusion_core.h"
#include "game/ai.h"
#include "game/ai_constants.h"
#include "game/ai_script_commands.h"
#include "game/card_constants.h"
#include "pc/cards/cards.h"
#include "pc/cards/rules.h"
#include "pc/cards/tables.h"
#include <string.h>

static void (*original_equip_combo)(void);
static u8 equip_path[AI_SCRIPT_COMBO_CARD_COUNT];
static const FusionRules equip_rules = {0, 0, 0, 0, MonsterEffects_EquipBonuses};

/* Stock recursion evaluates an equip result by printed stats alone. Add a
 * bounded, pure suffix search for Maha without replacing other native plays.
 * Field and hand roots use the already projected snapshot and physical slots. */
static void search_equips(FusionCard card, unsigned used, int count)
{
    int i, limit = gAiScript_State.fusion_count;
    if (limit > HAND_SIZE) limit = HAND_SIZE;
    if (count >= gAiScript_State.fusion_limit || count >= AI_SCRIPT_COMBO_CARD_COUNT - 1)
        return;
    for (i = 0; i < limit; ++i) {
        int slot = AI_SLOT_OWN_HAND_FIRST + i;
        int id = gDuel_aActiveCards[slot].card_id, attack, defense, score;
        FusionCard next = card;
        if ((used & (1u << i)) || !Cards_Valid(id) || Cards_Type(id) != CARD_TYPE_EQUIP ||
            Ai_IsCardInSets(gAiScript_State.fusion_set, slot) ||
            CardRules_Fusion(card.id, id) || !CardRules_Equip(id, card.id)) continue;
        equip_rules.bonuses(id, card.id, card.modifier, card.defense_modifier, &attack, &defense);
        next.modifier += attack;
        next.defense_modifier += defense - attack;
        equip_path[count] = (u8)slot;
        attack = MonsterFusionCore_Attack(next); defense = MonsterFusionCore_Defense(next);
        score = attack > defense ? attack : defense;
        if (score > gAiScript_State.fusion_best_stat ||
            (score == gAiScript_State.fusion_best_stat && count < gAiScript_State.fusion_best_depth)) {
            gAiScript_State.fusion_best_stat = (u16)score;
            gAiScript_State.fusion_best_depth = (u8)count;
            memcpy(gAiScript_State.combo_cards, equip_path, count + 1);
            gAiScript_State.combo_cards[count + 1] = 0;
        }
        search_equips(next, used | (1u << i), count + 1);
    }
}

static void equip_combo(void)
{
    int i, dest = gAiScript_State.script_cursor ? gAiScript_State.script_cursor[2] : -1;
    original_equip_combo();
    if (!MonsterEffects_Enabled("maha_vailo") || dest < 0 || dest >= AI_SCRIPT_MEMORY_COUNT)
        return;
    MonsterFusionCore_SetCaps(Tables_StatCap(0), Tables_StatCap(1));
    for (i = 1; i < AI_SLOT_OWN_HAND_FIRST + HAND_SIZE; ++i) {
        AiActiveCard *a = &gDuel_aActiveCards[i];
        if ((i > DUEL_FIELD_ROW_SIZE && i < AI_SLOT_OWN_HAND_FIRST) || a->card_id != 493 ||
            (i >= AI_SLOT_OWN_HAND_FIRST + gAiScript_State.fusion_count) ||
            Ai_IsCardInSets(gAiScript_State.fusion_set, i)) continue;
        FusionCard card = {.id=a->card_id, .type=CARD_TYPE_SPELLCASTER,
            .attack=a->attack, .defense=a->defense};
        equip_path[0] = (u8)i;
        search_equips(card, i >= AI_SLOT_OWN_HAND_FIRST ? 1u << (i - AI_SLOT_OWN_HAND_FIRST) : 0, 1);
    }
    if (!gAiScript_State.combo_cards[0]) gAiScript_aMemory[dest] = 3;
    else if (gAiScript_State.combo_cards[0] >= AI_SLOT_OWN_HAND_FIRST) gAiScript_aMemory[dest] = 0;
    else gAiScript_aMemory[dest] = gAiScript_State.combo_cards[1] ? 1 : 2;
}

int MonsterEffects_InstallEquipAi(const MemoriesModHost *host)
{
    return host && host->hook && host->hook(host, (void *)AiScript_FindBestCombo,
        (void *)equip_combo, (void **)&original_equip_combo) && original_equip_combo;
}
