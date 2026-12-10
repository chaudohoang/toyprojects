#include "monster-effects.h"
#include "effect_state.h"
#include "game/duel_side_state.h"
#include "game/duel_scene_state.h"
#include "game/duel_effect_request.h"
#include <string.h>

/* Presentation queues are transient; deadlines and physical identities are
 * in the single registered, pointer-free gameplay buffer. */
static unsigned queued;
static unsigned pending_visuals;
static int showing_visual;

static const struct {int id, steps; unsigned color; const char *key;} rules[] = {
    {393,5,0xFFD56Au,"zone_eater"},
    {394,2,0xFF8585u,"steel_scorpion"},
    {399,5,0x80D4FFu,"swordsman_from_a_foreign_land"}
};
int MonsterEffects_DelayedSource(int index)
{
    return index >= 0 && index < (int)(sizeof(rules)/sizeof(rules[0])) ? rules[index].id : 0;
}
static int rule_index(int source)
{
    int i;
    for (i=0; MonsterEffects_DelayedSource(i); ++i) if (rules[i].id == source) return i;
    return -1;
}
int MonsterEffects_DelayedSteps(int source)
{
    int i=rule_index(source); return i < 0 ? 0 : rules[i].steps;
}
unsigned MonsterEffects_DelayedColor(int source)
{
    int i=rule_index(source); return i < 0 ? 0 : rules[i].color;
}

static int effect_enabled(int id)
{
    int i=rule_index(id); return i >= 0 && MonsterEffects_Enabled(rules[i].key);
}

static int physical_deck(int slot)
{
    if (!MonsterEffects_IsMonsterSlot(slot)) return -1;
    return MonsterEffects_FieldPhysicalKey(&D_801A7AD8[slot]);
}

static int target_slot(const MonsterDelayedDestroyEntry *e)
{
    int slot;
    for (slot = 0; slot < DUEL_CARD_RECORD_COUNT; ++slot)
        if (MonsterEffects_IsMonsterSlot(slot) &&
            MonsterEffects_IsFieldSlotPresent(slot) &&
            D_801A7AD8[slot].card_id == e->target_card &&
            physical_deck(slot) == e->target_deck) return slot;
    return -1;
}

static void forget(int i)
{
    memset(&gMonsterEffectsState.delayed.entries[i], 0,
           sizeof(gMonsterEffectsState.delayed.entries[i]));
    queued &= ~(1u << i);
}

int MonsterEffects_ScheduleDelayedDestroy(int source, int slot, int turns, int count_side)
{
    MonsterDelayedDestroyState *s = &gMonsterEffectsState.delayed;
    int i, free = -1, deck = physical_deck(slot);
    if (!effect_enabled(source) || deck < 0 || turns < 1 || count_side < -1 ||
        count_side > 1 || !MonsterEffects_IsFieldSlotPresent(slot)) return 0;
    for (i = 0; i < MONSTER_DELAYED_DESTROY_COUNT; ++i) {
        MonsterDelayedDestroyEntry *e = &s->entries[i];
        if (!e->source_card) { if (free < 0) free = i; continue; }
        /* Repeated attacks never postpone an existing earlier deadline.
         * The two effects retain independent counters when both apply. */
        if (e->source_card == source && e->target_deck == deck &&
            e->target_card == D_801A7AD8[slot].card_id) return 1;
    }
    if (free < 0) return 0;
    s->entries[free] = (MonsterDelayedDestroyEntry){
        source, deck, D_801A7AD8[slot].card_id, turns, count_side,
        D_8009B1D5, {D_800E9FF0[0].rank.turns_taken, D_800E9FF0[1].rank.turns_taken}};
    queued &= ~(1u << free);
    pending_visuals |= 1u << rule_index(source);
    if (MonsterEffects_Host() && MonsterEffects_Host()->log)
        MonsterEffects_Host()->log(MonsterEffects_Host(),
            "delayed destruction source=%d target=%d deck=%d count=%d side=%d", source,
            D_801A7AD8[slot].card_id, deck, turns, count_side);
    return 1;
}

static int due_guard(int slot)
{
    int i;
    for (i = 0; i < MONSTER_DELAYED_DESTROY_COUNT; ++i) {
        MonsterDelayedDestroyEntry *e = &gMonsterEffectsState.delayed.entries[i];
        if (e->source_card && e->remaining == 0 && effect_enabled(e->source_card) &&
            target_slot(e) == slot) return 1;
    }
    return 0;
}

int MonsterEffects_DelayedActivationBusy(void)
{
    return pending_visuals || (showing_visual && MonsterEffects_ActivationVisualBusy());
}

static void update_activation(void)
{
    int source, i, rule;
    if (!MonsterEffects_ActivationVisualBusy()) showing_visual = 0;
    /* Queue the existing large-card transition after battle reconstruction.
     * Both effects can activate together; never replace a visual in progress. */
    for (rule=0; (source=MonsterEffects_DelayedSource(rule)); ++rule) {
        unsigned bit = 1u << rule;
        if (!(pending_visuals & bit)) continue;
        for (i = 0; i < MONSTER_DELAYED_DESTROY_COUNT; ++i)
            if (gMonsterEffectsState.delayed.entries[i].source_card == source) break;
        if (!effect_enabled(source) || i == MONSTER_DELAYED_DESTROY_COUNT)
            pending_visuals &= ~bit;
    }
    if (!pending_visuals || MonsterEffects_ActivationVisualBusy() ||
        MonsterEffects_FieldActivationBusy() || MonsterEffects_FieldActionsBusy() ||
        MonsterEffects_LifeDamageBusy()) return;
    if (MonsterEffects_NativePresentationBusy()) return;
    for (rule=0; !(pending_visuals & (1u << rule)); ++rule) {}
    source = MonsterEffects_DelayedSource(rule);
    pending_visuals &= ~(1u << rule);
    showing_visual = 1;
    MonsterEffects_ShowActivationCard(source);
}

void MonsterEffects_UpdateDelayedDestruction(void)
{
    int i, j, slot, phase = gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK;
    if (phase != 4 && phase != 5 && phase != 10) return;
    for (i = 0; i < MONSTER_DELAYED_DESTROY_COUNT; ++i) {
        MonsterDelayedDestroyEntry *e = &gMonsterEffectsState.delayed.entries[i];
        if (!e->source_card) continue;
        slot = target_slot(e);
        if (!effect_enabled(e->source_card) || slot < 0) { forget(i); continue; }
        if (e->remaining > 0 || (queued & (1u << i))) continue;
        if (MonsterEffects_QueueGuardedDestroy(slot, slot, due_guard)) {
            /* One native destruction for a target with two due timers. */
            for (j = 0; j < MONSTER_DELAYED_DESTROY_COUNT; ++j) {
                MonsterDelayedDestroyEntry *other = &gMonsterEffectsState.delayed.entries[j];
                if (other->source_card && other->remaining == 0 &&
                    other->target_deck == e->target_deck && other->target_card == e->target_card)
                    queued |= 1u << j;
            }
        }
    }
    update_activation();
}

int MonsterEffects_DelayedEndTurn(int side)
{
    MonsterDelayedDestroyState *s = &gMonsterEffectsState.delayed;
    int i, now[2] = {D_800E9FF0[0].rank.turns_taken, D_800E9FF0[1].rank.turns_taken};
    if (side < 0 || side > 1) return 0;
    MonsterEffects_UpdateDelayedDestruction();
    if (!s->end_seen || s->end_side != side || s->end_turns[0] != now[0] || s->end_turns[1] != now[1]) {
        s->end_seen = 1; s->end_side = side; s->end_turns[0] = now[0]; s->end_turns[1] = now[1];
        for (i = 0; i < MONSTER_DELAYED_DESTROY_COUNT; ++i) {
            MonsterDelayedDestroyEntry *e = &s->entries[i];
            if (!e->source_card || !effect_enabled(e->source_card) || e->remaining <= 0 ||
                (e->count_side >= 0 && e->count_side != side)) continue;
            /* "After the attack": never count the turn in which it was marked. */
            if (e->start_side == side && e->start_turns[0] == now[0] && e->start_turns[1] == now[1]) continue;
            --e->remaining;
            if (MonsterEffects_Host() && MonsterEffects_Host()->log)
                MonsterEffects_Host()->log(MonsterEffects_Host(), "delayed countdown source=%d deck=%d remaining=%d endSide=%d", e->source_card, e->target_deck, e->remaining, side);
        }
    }
    MonsterEffects_UpdateDelayedDestruction();
    for (i = 0; i < MONSTER_DELAYED_DESTROY_COUNT; ++i) {
        MonsterDelayedDestroyEntry *e = &s->entries[i];
        if (e->source_card && !e->remaining && effect_enabled(e->source_card) && target_slot(e) >= 0) return 1;
    }
    /* Stay in End Phase until native requests/activation markers finish,
     * including effect-destruction triggers such as Sangan. */
    return MonsterEffects_FieldActionsBusy() || MonsterEffects_DelayedActivationBusy();
}

void MonsterEffects_ForgetDelayedFieldCard(int slot)
{
    int i, deck = physical_deck(slot);
    if (deck < 0) return;
    for (i = 0; i < MONSTER_DELAYED_DESTROY_COUNT; ++i)
        if (gMonsterEffectsState.delayed.entries[i].source_card &&
            gMonsterEffectsState.delayed.entries[i].target_deck == deck) forget(i);
}

void MonsterEffects_ClearDelayedDestruction(void)
{
    memset(&gMonsterEffectsState.delayed, 0, sizeof(gMonsterEffectsState.delayed));
    MonsterEffects_ResetDelayedPresentation();
}
void MonsterEffects_ResetDelayedPresentation(void)
{
    queued = 0; pending_visuals = 0; showing_visual = 0;
}

int MonsterEffects_DelayedCounter(int slot, int source)
{
    int i;
    if (!effect_enabled(source)) return -1;
    for (i = 0; i < MONSTER_DELAYED_DESTROY_COUNT; ++i) {
        MonsterDelayedDestroyEntry *e = &gMonsterEffectsState.delayed.entries[i];
        if (e->source_card == source && target_slot(e) == slot) return e->remaining;
    }
    return -1;
}
