#include "monster-effects.h"
#include "effect_state.h"
#include "game/duel_side_state.h"
#include "game/duel_scene_state.h"
#include "game/sound.h"
#include "game/duel_card_effects.h"
#include "game/duel_action_lock.h"
#include "game/card_constants.h"
#include <stdint.h>
#include <string.h>
/* This overlay header transitively includes the old PsyQ string prototypes.
 * The mod already uses the SDK's freestanding libc declarations. */
#ifndef _STRING_H
#define _STRING_H
#define MONSTER_EFFECTS_RESTORE_PSYQ_STRING_GUARD
#endif
#include "overlays/duel_effects/effect_5.h"
#ifdef MONSTER_EFFECTS_RESTORE_PSYQ_STRING_GUARD
#undef _STRING_H
#undef MONSTER_EFFECTS_RESTORE_PSYQ_STRING_GUARD
#endif

/* Reuse the recovery animation's negative variant (Bad Reaction).
 * Keep a pointer-free queue: a loaded state resumes its pending LP change,
 * even when it was saved during the splash. */
#ifndef MONSTER_EFFECTS_DAMAGE_NUMBER
#define MONSTER_EFFECTS_DAMAGE_NUMBER(config) \
    ((unsigned char *)&D_8015B450[config].number)
#endif

#define damage gMonsterEffectsState.life
typedef char LifeDamage_state_v2_size_preserved[
    sizeof(damage) == LIFE_DAMAGE_QUEUE_SIZE * 16 + 8 * 4 ? 1 : -1];

extern u8 gDuel_abDirectDamageUnits[DUEL_LIFE_POINT_EFFECT_COUNT];

static int number_read(void)
{
    int value;
    memcpy(&value, MONSTER_EFFECTS_DAMAGE_NUMBER(damage.config), sizeof(value));
    return value;
}

static void number_write(int value)
{
    memcpy(MONSTER_EFFECTS_DAMAGE_NUMBER(damage.config), &value, sizeof(value));
}

static void restore_number(void)
{
    u8 *color = D_8015B450[damage.config].number_color;
    if ((damage.borrowed & 1) && number_read() == damage.shown)
        number_write(damage.saved);
    if ((damage.borrowed & 2) && color[0] == 255 && color[1] == 64 && color[2] == 64) {
        unsigned saved = damage.phase_data.saved_color;
        color[0] = (u8)saved; color[1] = (u8)(saved >> 8); color[2] = (u8)(saved >> 16);
    }
    damage.borrowed = 0;
}

void MonsterEffects_ClearLifeDamage(void)
{
    restore_number();
    memset(&damage, 0, sizeof(damage));
}

void MonsterEffects_ResetLifeDamagePresentation(void)
{
    /* Source art is transient and is closed by the mod's reset callback.
     * A native splash is in guest RAM: keep its index and pending damage. */
    if (damage.stage == 1) damage.stage = 0;
}

int MonsterEffects_QueueLifeDamage(int source_card, int source_record,
                                  int target_side, int amount)
{
    LifeDamageEntry *entry;
    if (source_card <= 0 || !MonsterEffects_IsMonsterSlot(source_record) ||
        target_side < 0 || target_side >= DUEL_SIDE_COUNT ||
        amount <= 0 || amount > 32760 || amount % DUEL_DIRECT_DAMAGE_SCALE ||
        damage.count >= LIFE_DAMAGE_QUEUE_SIZE)
        return 0;
    entry = &damage.entries[damage.count++];
    entry->source_card = source_card;
    entry->source_record = source_record;
    entry->target_side = target_side;
    entry->amount = amount;
    return 1;
}

int MonsterEffects_LifeDamageBusy(void)
{
    return damage.count > 0;
}

static int requests_busy(void)
{
    return MonsterEffects_NativePresentationBusy();
}

static void apply_damage(void)
{
    const LifeDamageEntry *entry = &damage.entries[0];
    u16 flags = gDuel_wCardEffectFlags;
    s16 effect = gDuel_wEffectCardID, trap = D_8009B22A;
    u8 turn = D_8009B1D5, units = gDuel_abDirectDamageUnits[0];
    /* Mods_DamageLife is private in API 10. Invoke the exported retail
     * handler's final LP step, which emits its effect-damage event and
     * clamps LP. The native recovery splash already ran: no second animation or
     * Goblin Fan trap selection. Borrowed context exists only during this
     * synchronous call, never across frames or a save. 255 units = 2550 LP. */
    gDuel_wEffectCardID = DUEL_DIRECT_DAMAGE_FIRST_CARD_ID;
    gDuel_wCardEffectFlags = 0x80; /* already initialized, before direct LP step */
    D_8009B22A = 0;
    D_8009B1D5 = (u8)(entry->target_side ^ 1);
    int remaining = entry->amount;
    while (remaining > 0) {
        int chunk = remaining > 2550 ? 2550 : remaining;
        gDuel_wCardEffectFlags = 0x80;
        gDuel_abDirectDamageUnits[0] = (u8)(chunk / DUEL_DIRECT_DAMAGE_SCALE);
        DuelEffect_ApplyDirectDamage();
        remaining -= chunk;
    }
    gDuel_abDirectDamageUnits[0] = units;
    D_8009B1D5 = turn;
    D_8009B22A = trap;
    gDuel_wEffectCardID = effect;
    gDuel_wCardEffectFlags = flags;
}

int MonsterEffects_QueuePairedLifeDamage(int card, int slot, int side, int own, int opponent)
{
    int count = damage.count;
    if (count > LIFE_DAMAGE_QUEUE_SIZE - 2 ||
        !MonsterEffects_QueueLifeDamage(card, slot, side, own)) return 0;
    if (!MonsterEffects_QueueLifeDamage(card, slot, side ^ 1, opponent)) {
        damage.count = count; return 0;
    }
    /* Negative record encoding means the SAME activation already appeared.
     * QueueLifeDamage validates the physical record before this encoding. */
    damage.entries[count + 1].source_record = -slot - 1;
    return 1;
}

static void finish_entry(void)
{
    --damage.count;
    memmove(damage.entries, damage.entries + 1,
            (size_t)damage.count * sizeof(damage.entries[0]));
    damage.stage = 0;
}

void MonsterEffects_UpdateLifeDamage(void)
{
    DuelEffectRequest *request;
    int phase = gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK;
    if (!damage.count) return;
    if (phase != 4 && phase != 5 && phase != 10 &&
        !(phase == 9 && (!(gDuel_wSceneStateFlags & DUEL_SCENE_FLAG_INITIALIZED) ||
            (D_8009B174 & 15) <= 1) && damage.entries[0].source_card == 551)) return;
    if (gDuel_wCardEffectFlags) return;
    if (damage.stage == 0) {
        if (MonsterEffects_ActivationVisualBusy() || requests_busy()) return;
        if (damage.entries[0].source_record >= 0) {
            MonsterEffects_ShowActivationCard(damage.entries[0].source_card);
            /* A departed source has no field object to animate. */
            if (D_801A7AD8[damage.entries[0].source_record].card_id == damage.entries[0].source_card)
                MonsterEffects_FieldActivation(damage.entries[0].source_record);
        }
        damage.stage = 1;
        return;
    }
    if (damage.stage == 1) {
        if (MonsterEffects_ActivationVisualBusy() ||
            MonsterEffects_FieldActivationBusy() || requests_busy()) return;
        /* Variant 6 is the negative Red Medicine (+500 is variant 1).
         * Its retail config still stores positive 500. Supply the signed
         * amount ourselves; do not reject the actual bank as a mismatch.
         * Borrow only its s32 number: positive recovery remains unchanged. */
        damage.config = 6;
        damage.saved = number_read();
        /* Use the exported table the recompiled renderer actually reads.
         * Borrow only the signed number; native
         * particles, colours, timing and all positive variants stay intact. */
        request = MonsterEffects_TryLifePresentation(6);
        if (!request) return;
        damage.request_index = (int)(request - D_800EAD88);
        damage.shown = -damage.entries[0].amount;
        u8 *color = D_8015B450[damage.config].number_color;
        damage.phase_data.saved_color = color[0] | (unsigned)color[1] << 8 | (unsigned)color[2] << 16;
        damage.borrowed = 3;
        number_write(damage.shown);
        color[0] = 255; color[1] = 64; color[2] = 64;
        damage.stage = 2;
        return;
    }
    if (damage.stage == 2) {
        if (damage.request_index >= 0 && damage.request_index < DUEL_EFFECT_REQUEST_COUNT &&
            (D_800EAD88[damage.request_index].flags & DUEL_EFFECT_REQUEST_FLAG_ACTIVE)) return;
        restore_number();
        apply_damage();
        damage.phase_data.pause = 24;
        damage.stage = 3;
        return;
    }
    /* A previous-version state saved during the removed overlay restarts
     * presentation using the native request, without losing pending damage. */
    if (damage.stage == 4) damage.stage = 1;
    if (damage.stage == 3 && --damage.phase_data.pause <= 0) finish_entry();
}

/* Retained internal entry points for callers/state-version compatibility.
 * Life changes have no custom overlay: request 5 draws the full animation. */
void MonsterEffects_DrawLifeDamageOverlay(void)
{
}

unsigned MonsterEffects_LifeDamageOverlaySignature(void)
{
    return 0;
}
