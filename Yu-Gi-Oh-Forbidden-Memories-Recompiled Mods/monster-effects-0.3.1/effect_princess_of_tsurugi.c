#include "monster-effects.h"
#include "game/card_constants.h"
#include "game/duel_side_state.h"
#include "game/duel_scene_hand_actions.h"
#include "game/duel_action_lock.h"
#include "game/ai.h"

extern u8 D_8009B174;
extern u8 D_800EAE88[];

static const MemoriesModHost *princess_host;
static void (*original_hand_actions)(void);

int MonsterEffects_CountSpellTraps(int side)
{
    int i, count = 0;
    if (side < 0 || side >= DUEL_SIDE_COUNT) return 0;
    for (i = side * 15 + 10; i < side * 15 + 15; ++i) {
        const DuelCardRecord *card = &D_801A7AD8[i];
        if ((card->flags & DUEL_CARD_FLAG_OCCUPIED) && card->card_id > 0 &&
            MonsterEffects_CardType(card) >= CARD_TYPE_MAGIC)
            ++count; /* Set cards count too; no hand, monster zones or terrain. */
    }
    return count;
}

static int princess_enabled(void)
{
    return princess_host && princess_host->applied(princess_host) &&
        MonsterEffects_Enabled("princess_of_tsurugi");
}

static void princess_event(MemoriesModEvent *event)
{
    int target, count;
    if (!event || event->type != MEMORIES_EVENT_MONSTER ||
        event->phase != MEMORIES_BEFORE || event->handled || event->a != 266 ||
        event->c != MEMORIES_MONSTER_SUMMON ||
        !MonsterEffects_IsMonsterSlot(event->b) || !princess_enabled()) return;
    target = (event->b / 15) ^ 1;
    count = MonsterEffects_CountSpellTraps(target);
    /* Replace only this card's native summon descriptors. No legacy summon
     * handler: the API 10 event already includes hand, fusion and ritual. */
    event->handled = 1;
    if (count && !MonsterEffects_QueueLifeDamage(266, event->b, target, 500 * count) &&
        princess_host->log)
        princess_host->log(princess_host, "Princess damage queue is full");
}

static void princess_hand_actions(void)
{
    int selected = D_800EAE88[0];
    if (MonsterEffects_LifeDamageBusy()) return;
    /* Common execution boundary AFTER either AI planner. Single Princess
     * with a target, or a monster with a prospective bonus, must enter face-up
     * for the value scored by the planner to become real. Player choices stay
     * under native control. */
    if (D_8009B174 == 2 && (D_8009B20C[0] & 0x800F) == 2 &&
        !D_800EAE88[1] && selected >= AI_SLOT_OWN_HAND_FIRST &&
        selected <= AI_SLOT_ROW_LAST(AI_SLOT_OWN_HAND_FIRST) &&
        ((gDuel_aActiveCards[selected].card_id == 266 && princess_enabled() &&
          MonsterEffects_CountSpellTraps(D_8009B1D5 ^ 1)) ||
         MonsterEffects_ProjectedAttackBonus(gDuel_aActiveCards[selected].card_id, D_8009B1D5) > 0))
        D_800EAE88[8] = 0;
    original_hand_actions();
}

static void wait_for_pending_damage(MemoriesModEvent *event)
{
    /* API 10's EFFECT update is BEFORE native monster/phase decisions.
     * Existing card effects finish normally; the request renderer is never
     * paused. No attempt to hook private native MonsterEffects_Update. */
    if (event && event->type == MEMORIES_EVENT_EFFECT && event->phase == MEMORIES_BEFORE &&
        event->c == 1 && !event->b && !event->handled && MonsterEffects_LifeDamageBusy()) {
        event->handled = 1;
        event->result = 1;
    }
}

int MonsterEffects_InstallPrincessEvents(const MemoriesModHost *host)
{
    if (!host || host->api < 10 || !host->applied || !host->subscribe || !host->hook)
        return 0;
    princess_host = host;
    return host->subscribe(host, MEMORIES_EVENT_MONSTER, 0, princess_event) &&
        host->subscribe(host, MEMORIES_EVENT_EFFECT, 0, wait_for_pending_damage) &&
        host->hook(host, (void *)DuelScene_UpdateHandActions, (void *)princess_hand_actions,
                    (void **)&original_hand_actions) && original_hand_actions;
}

const MonsterEffectDefinition g_effect_princess_of_tsurugi = {
    "princess_of_tsurugi", "Princess of Tsurugi", 266, 0, 0, 0
};
