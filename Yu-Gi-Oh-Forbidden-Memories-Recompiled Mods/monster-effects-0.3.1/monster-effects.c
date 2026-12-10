#include "monster-effects.h"
#include "game/duel_scene_update.h"
#include "game/duel_scene_turn_switch.h"
#include "game/duel_scene_state.h"
#include "game/duel_side_state.h"
#include "game/duel_draw_resolution.h"
#include "game/duel_hand.h"
#include "game/duel_card_record_lifecycle.h"
#include "game/duel_scene_battle.h"
#include "game/duel_scene_field_actions.h"
#include "game/duel_scene_callbacks.h"
#include "game/display_object_work_slots.h"
#include "game/display_object.h"
#include "game/duel_action_lock.h"
#include "game/card_constants.h"
#include "game/duel_effect_resource_record.h"
#include "game/duel_effect_resource_setup.h"
#include "game/duel_effect_request.h"
#include "game/duel_effect_allocate_request.h"
#include "game/func_800291E0.h"
#include "game/func_80029574.h"
#include "game/file_transfer.h"
#include "game/func_8001944C.h"
#include "game/duel_create_card_effect_overlay.h"
#include "game/display_object_core.h"
#include "game/display_object_helpers.h"
#include "game/sound.h"
#include "psyq/libgs.h"

extern u8 D_8009B174;
extern s8 D_8009B1B9;
extern s8 D_8009B218;

static const MemoriesModHost *g_host;
static void (*g_original_duel_scene_update)(void);
static int g_scene_update_hook;
static void (*g_original_turn_switch)(void);
static void (*g_original_draw_resolution)(void);
static void (*g_original_battle)(void);
static void (*g_original_field_actions)(void);
static void (*g_original_card_entry)(void);
static void (*g_original_remove_from_field)(DuelCardRecord *);
static int g_effect_visual_card;
static int g_native_visual_state;
static int g_native_visual_mode;
static int g_native_card_hold;
static DuelEffectRequest *g_native_fire_request;
static DisplayObject *g_native_overlay_add;
static DisplayObject *g_native_overlay_sub;
static int g_wicked_worm_visual_hold;
static int g_battle_flip_tracking;
static int g_normal_summon_pending;
static int g_normal_summon_side;
static int g_normal_summon_target;
static int g_normal_summon_target_was_empty;
static int g_normal_summon_fusions_before;

static void monster_effects_capture_normal_summon(void)
{
    g_normal_summon_pending = 1;
    g_normal_summon_side = D_8009B1D5;
    g_normal_summon_target = D_8009B19C;
    g_normal_summon_target_was_empty =
        MonsterEffects_IsMonsterSlot(g_normal_summon_target) &&
        !(D_801A7AD8[g_normal_summon_target].flags & DUEL_CARD_FLAG_OCCUPIED);
    g_normal_summon_fusions_before = D_8009B1C8->rank.fusions_initiated;
}

static void monster_effects_close_native_card(void)
{
    if (g_native_visual_state == 3 || g_native_visual_state == 5)
        func_80029528(2);
    if (g_native_visual_state == 4) {
        DisplayObject_ReleaseIfPresent(g_native_overlay_add);
        DisplayObject_ReleaseIfPresent(g_native_overlay_sub);
    }
    g_native_overlay_add = 0;
    g_native_overlay_sub = 0;
    g_native_visual_state = 0;
    g_native_visual_mode = 0;
    g_native_card_hold = 0;
    g_native_fire_request = 0;
}

void MonsterEffects_ShowActivationCard(int card_id)
{
    monster_effects_close_native_card();
    g_native_visual_mode = 0;
    g_effect_visual_card = card_id;
    /* Queue until the game's own transfer is idle. Battle destruction can
     * still be streaming models when Sangan or Kuriboh activates. */
    g_native_visual_state = 1;
    if (g_host && g_host->log)
        g_host->log(g_host, "card %d visual queued for native spell transition", card_id);
}

void MonsterEffects_ShowDestroyedCard(int card_id)
{
    if (card_id <= 0)
        return;
    monster_effects_close_native_card();
    g_native_visual_mode = 1;
    g_effect_visual_card = card_id;
    g_native_visual_state = 1;
    if (g_host && g_host->log)
        g_host->log(g_host, "card %d queued for native battle destruction fire", card_id);
}

int MonsterEffects_ActivationVisualBusy(void)
{
    return g_native_visual_state != 0;
}

const MemoriesModHost *MonsterEffects_Host(void)
{
    return g_host;
}

int MonsterEffects_Enabled(const char *setting_key)
{
    if (!g_host || !g_host->setting)
        return 0;
    if (!g_host->setting(g_host, "all_effects", 1))
        return 0;
    return !setting_key || g_host->setting(g_host, setting_key, 1) != 0;
}

void MonsterEffects_Dispatch(MonsterEffectContext *context)
{
    const MonsterEffectDefinition *const *effects;
    size_t count = 0;
    size_t i;
    int activation_visual_shown = 0;

    if (!context || !MonsterEffects_Enabled(0))
        return;

    effects = MonsterEffects_Registry(&count);
    for (i = 0; i < count; ++i) {
        const MonsterEffectDefinition *effect = effects[i];
        if (!effect || !effect->handler)
            continue;
        if (context->card_id > 0 && effect->card_id != context->card_id)
            continue;
        if (!(effect->trigger_mask &
              MONSTER_EFFECT_TRIGGER_BIT(context->trigger)))
            continue;
        if (!MonsterEffects_Enabled(effect->setting_key))
            continue;
        if (context->trigger == MONSTER_EFFECT_ON_FLIP &&
            !activation_visual_shown) {
            MonsterEffects_ShowActivationCard(context->card_id);
            activation_visual_shown = 1;
        }
        effect->handler(context);
    }
}

static void monster_effects_update_continuous(void)
{
    const MonsterEffectDefinition *const *effects;
    size_t count = 0;
    size_t i;

    effects = MonsterEffects_Registry(&count);
    for (i = 0; i < count; ++i) {
        const MonsterEffectDefinition *effect = effects[i];
        int enabled;

        if (!effect || !effect->update_handler)
            continue;
        enabled = MonsterEffects_Enabled(effect->setting_key);
        effect->update_handler(enabled);
    }
}

static void monster_effects_clear_continuous(void)
{
    const MonsterEffectDefinition *const *effects;
    size_t count = 0;
    size_t i;

    effects = MonsterEffects_Registry(&count);
    for (i = 0; i < count; ++i) {
        const MonsterEffectDefinition *effect = effects[i];
        if (effect && effect->update_handler)
            effect->update_handler(0);
    }
}

static void monster_effects_applied(int on)
{
    MonsterEffects_SetFusionSubstituteEventsApplied(on);
    if (on)
        monster_effects_update_continuous();
    else {
        MonsterEffects_EndDamageCalculation();
        MonsterEffects_ClearDelayedDestruction();
        g_wicked_worm_visual_hold = 0;
        monster_effects_close_native_card();
        MonsterEffects_ClearFieldActivations();
        MonsterEffects_ClearFieldActions();
        MonsterEffects_ClearPostBattleActions();
        MonsterEffects_ClearStatChanges();
        MonsterEffects_ClearDiscardFeedback();
        MonsterEffects_ClearLifeRecoveryVisuals();
        MonsterEffects_ClearLifeDamage();
        MonsterEffects_ClearGraveyardDepartures();
        MonsterEffects_ResetFlipTracker();
        g_battle_flip_tracking = 0;
        g_normal_summon_pending = 0;
        monster_effects_clear_continuous();
    }
}

static void monster_effects_reset(void)
{
    /* Usage and the completed exchange were restored in the registered
     * pointer-free state. Only the synchronous calculation scope is transient. */
    MonsterEffects_EndDamageCalculation();
    MonsterEffects_ResetDelayedPresentation();
    /* A loaded save state can contain a value written by a previous frame.
     * Normalize continuous effects before the next scene update reapplies
     * whatever is currently enabled. */
    MonsterEffects_NormalizeContinuousAfterLoad(monster_effects_clear_continuous);
    monster_effects_close_native_card();
    MonsterEffects_ClearFieldActivations();
    MonsterEffects_ClearFieldActions();
    MonsterEffects_ClearPostBattleActions();
    MonsterEffects_ClearStatChanges();
    MonsterEffects_ClearDiscardFeedback();
    MonsterEffects_ClearLifeRecoveryVisuals();
    MonsterEffects_ResetLifeDamagePresentation();
    MonsterEffects_ResetFlipTracker();
    g_wicked_worm_visual_hold = 0;
    /* A restored board is not a set of new summons. Seed the transient
     * history from surviving restored physical records before the next tick. */
    for (int slot=0;slot<DUEL_CARD_RECORD_COUNT;slot++)
        if (MonsterEffects_IsFieldSlotPresent(slot)) MonsterEffects_AdoptFieldCard(slot);
    g_effect_visual_card = 0;
    g_battle_flip_tracking = 0;
    g_normal_summon_pending = 0;
}

static void monster_effects_update_visual(void)
{
    if (g_native_visual_state == 1) {
        DuelEffectResourceRecord *card;
        /* Battle destruction uses the same readback texture and effect
         * resources. Let its own animation finish before showing the discard. */
        if (g_native_visual_mode &&
            (gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) == 9)
            return;
        if ((D_8009B0F4_abs & FILE_TRANSFER_REQUEST_BLOCKED_MASK) |
            D_8009B134_abs)
            return;
        /* The battle owns resource slots 0 and 1. Slot 2 has its own VRAM
         * source region; the burn still uses the game's captured page. */
        card = &D_800EA0E8[2];
        DuelEffect_ClearResourceObjectPointers(2);
        card->src_x = 128;
        card->src_y = 256;
        card->field_2C = 0;
        card->field_2E = 253;
        if (!func_80029164(2, g_effect_visual_card))
            return;
        g_native_visual_state = 2;
        return;
    }
    if (g_native_visual_state == 2) {
        DisplayObject *object;
        if ((D_8009B0F4_abs & FILE_TRANSFER_REQUEST_BLOCKED_MASK) |
            D_8009B134_abs)
            return;
        object = (DisplayObject *)func_800291E0(2, -1, -1);
        if (!object) {
            monster_effects_close_native_card();
            return;
        }
        object->field_30.h.field_30 = 0x5A;
        object->field_30.h.field_32 = 0x16;
        object->field_20.b.field_21 = 0;
        g_native_card_hold = 30;
        g_native_visual_state = 3;
        if (g_host && g_host->log)
            g_host->log(g_host, "card %d visual loaded", g_effect_visual_card);
        return;
    }
    if (g_native_visual_state == 3) {
        DisplayObject *card;
        int i;
        if (--g_native_card_hold > 0)
            return;
        card = D_800EA0E8[2].object_00;
        if (!card) {
            monster_effects_close_native_card();
            return;
        }
        if (g_native_visual_mode) {
            DuelEffectRequest *request;
            for (i = 0; i < DUEL_EFFECT_REQUEST_COUNT; ++i)
                if ((D_800EAD88[i].flags & DUEL_EFFECT_REQUEST_FLAG_ACTIVE) &&
                    D_800EAD88[i].id == 3)
                    return;
            request = (DuelEffectRequest *)DuelEffect_AllocateRequest(3);
            if (!request)
                return;
            /* Exactly the same capture, fire request and sound as the
             * battle's destruction state, but use our own card in slot 2. */
            func_8001944C(card);
            SD_SEPlayFull(0x1B);
            request->field_00 = card->field_30.h.field_30 + 0x46;
            request->field_02 = card->field_30.h.field_32 + 0x62;
            request->flags |= DUEL_EFFECT_REQUEST_FLAG_NONBLOCKING;
            g_native_fire_request = request;
            g_native_card_hold = 2;
            g_native_visual_state = 5;
            if (g_host && g_host->log)
                g_host->log(g_host, "card %d native battle fire started", g_effect_visual_card);
            return;
        }
        /* Same capture, texture page, blend modes and object types as
         * DuelScene_UpdateCardUse's magic-card burn. */
        func_8001944C(card);
        g_native_overlay_add =
            Duel_CreateCardEffectOverlay((DisplayObjectConfigView *)card);
        g_native_overlay_sub =
            Duel_CreateCardEffectOverlay((DisplayObjectConfigView *)card);
        if (!g_native_overlay_add || !g_native_overlay_sub) {
            DisplayObject_ReleaseIfPresent(g_native_overlay_add);
            DisplayObject_ReleaseIfPresent(g_native_overlay_sub);
            g_native_overlay_add = 0;
            g_native_overlay_sub = 0;
            monster_effects_close_native_card();
            return;
        }
        g_native_overlay_add->attribute =
            (g_native_overlay_add->attribute | GsALON | GsAONE) & ~GsROTOFF;
        DisplayObject_SetDepthOffset(g_native_overlay_sub, -1);
        g_native_overlay_sub->attribute =
            (g_native_overlay_sub->attribute | GsALON | GsATWO) & ~GsROTOFF;
        func_80029528(2);
        g_native_visual_state = 4;
        if (g_host && g_host->log)
            g_host->log(g_host, "card %d native spell transition started", g_effect_visual_card);
        return;
    }
    if (g_native_visual_state == 4) {
        int value = g_native_overlay_add->field_44.h.field_44 + 0x80;
        int brightness = (int)(g_native_overlay_add->field_0C & 0xFF) - 4;
        unsigned rgb;
        if (brightness < 0) brightness = 0;
        g_native_overlay_add->field_44.h.field_44 = value;
        g_native_overlay_add->field_44.h.field_46 = value;
        g_native_overlay_sub->field_44.h.field_44 = value;
        g_native_overlay_sub->field_44.h.field_46 = value;
        rgb = (unsigned)brightness * 0x010101u;
        g_native_overlay_add->field_0C = rgb;
        g_native_overlay_sub->field_0C = rgb;
        if (brightness == 0)
            monster_effects_close_native_card();
    }
    if (g_native_visual_state == 5) {
        if (--g_native_card_hold > 0)
            return;
        func_80029528(2);
        g_native_visual_state = 6;
    }
    if (g_native_visual_state == 6 &&
        (!g_native_fire_request ||
         !(g_native_fire_request->flags & DUEL_EFFECT_REQUEST_FLAG_ACTIVE)))
        monster_effects_close_native_card();
}

static void monster_effects_duel_scene_update(void)
{
    MonsterEffects_SyncFusionSubstituteEvents();
    /* Run on both sides of the game's per-frame scene step. The pre-pass
     * removes/recomputes stale continuous bonuses before gameplay reads the
     * records; the post-pass catches a card placed or removed by this frame. */
    if ((gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) == 7 &&
        !(gDuel_wSceneStateFlags & DUEL_SCENE_FLAG_INITIALIZED))
        monster_effects_capture_normal_summon();
    MonsterEffects_UpdateEquipRemoval();
    MonsterEffects_UpdateFlipTracker();
    MonsterEffects_UpdateAttackRules();
    MonsterEffects_UpdateAttackLocks();
    monster_effects_update_continuous();
    if (MonsterEffects_FieldRevealCameraBusy() &&
        (gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) != 5)
        MonsterEffects_ClearFieldActions();
    if ((gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) == 1) {
        MonsterEffects_ClearTurnUses();
        MonsterEffects_ClearDamageCalculation();
        MonsterEffects_ClearDelayedDestruction();
    }
    MonsterEffects_UpdateGraveyardDepartures();
    extern u16 D_8009B210;
    int equip_phase = gDuel_wSceneStateFlags & 15;
    int equip_step = D_8009B174 & 15, equip_climb = D_8009B210;
    g_original_duel_scene_update();
    MonsterEffects_CompleteEquip(equip_phase, equip_step, equip_climb);
    MonsterEffects_UpdateGraveyardDepartures();
    MonsterEffects_SyncFusionSubstituteEvents();
    if ((gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) != 7 &&
        (gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) != 8)
        g_normal_summon_pending = 0;
    MonsterEffects_UpdateEquipRemoval();
    MonsterEffects_UpdateFlipTracker();
    monster_effects_update_continuous();
    MonsterEffects_UpdateDamageCalculation();
    MonsterEffects_UpdateAttackRules();
    MonsterEffects_UpdateAttackLocks();
    MonsterEffects_UpdateInsectBattle();
    monster_effects_update_visual();
    MonsterEffects_UpdateFieldRevealCamera();
    MonsterEffects_UpdatePostBattleActions();
    MonsterEffects_UpdateDelayedDestruction();
    MonsterEffects_UpdateFieldActions();
    MonsterEffects_UpdateStatChanges();
    MonsterEffects_UpdateDiscardFeedback();
    MonsterEffects_UpdateFieldActivations();
    MonsterEffects_UpdateLifeRecoveryVisuals();
    MonsterEffects_UpdateLifeDamage();
}

/* Pause only field decisions, including AiScript_Run and player input. The
 * scene still updates requests and other card effects every frame. */
static void monster_effects_field_actions(void)
{
    if (!MonsterEffects_FieldActionsBusy() &&
        !MonsterEffects_FieldRevealCameraBusy() && !MonsterEffects_LifeDamageBusy() &&
        !MonsterEffects_DelayedActivationBusy() &&
        !MonsterEffects_TryDirectAttackSelection()) g_original_field_actions();
}

static void monster_effects_card_entry(void)
{
    int normal_entry = (gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) == 8 &&
                       g_normal_summon_pending && D_8009B218 &&
                       g_normal_summon_side == D_8009B1D5;
    int side = D_8009B1D5;
    g_original_card_entry();
    if (normal_entry &&
        (gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) == 5 &&
        MonsterEffects_IsMonsterSlot(D_8009B19C) &&
        D_8009B19C / 15 == side &&
        D_8009B19C == g_normal_summon_target &&
        g_normal_summon_target_was_empty &&
        D_8009B1C8->rank.fusions_initiated == g_normal_summon_fusions_before) {
        DuelCardRecord *card = &D_801A7AD8[D_8009B19C];
        MonsterEffectContext context = {0};
        /* Native placement marks cards that came through the hand path.
         * Empty target and unchanged fusion count exclude equips on an
         * existing monster, battle returns, and fusion results. */
        g_normal_summon_pending = 0;
        if (!MonsterEffects_IsFaceUpMonster(card) ||
            MonsterEffects_CardType(card) >= CARD_TYPE_MAGIC)
            return;
        context.trigger = MONSTER_EFFECT_ON_OTHER_NORMAL_SUMMON;
        context.card_id = 0;
        context.side = side;
        context.slot = -1;
        context.other_card_id = card->card_id;
        context.other_side = side;
        context.other_slot = D_8009B19C;
        MonsterEffects_Dispatch(&context);
    }
    if ((gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) != 8)
        g_normal_summon_pending = 0;
}

static void monster_effects_turn_switch(void)
{
    if (MonsterEffects_LifeDamageBusy()) return;
    int previous_side = D_8009B1D5;
    if (MonsterEffects_DelayedEndTurn(previous_side) ||
        MonsterEffects_FieldActivationBusy() || MonsterEffects_ActivationVisualBusy()) return;
    /* Phase 10 starts after the player's field actions and battles. On its
     * first frame the old side is still active; the draw phase comes later. */
    if (!(gDuel_wSceneStateFlags & DUEL_SCENE_FLAG_INITIALIZED) &&
        MonsterEffects_Enabled("wicked_worm_beast")) {
        if (!g_wicked_worm_visual_hold) {
            if (MonsterEffects_WickedWormEndTurn(previous_side, 1)) {
                g_wicked_worm_visual_hold = 1;
                return;
            }
        } else {
            if (g_wicked_worm_visual_hold < 16 ||
                (g_wicked_worm_visual_hold < 90 &&
                 MonsterEffects_FieldActivationBusy())) {
                ++g_wicked_worm_visual_hold;
                return;
            }
            MonsterEffects_WickedWormEndTurn(previous_side, 0);
            g_wicked_worm_visual_hold = 0;
        }
    } else {
        g_wicked_worm_visual_hold = 0;
    }
    g_original_turn_switch();
    if (previous_side != D_8009B1D5) {
        MonsterEffects_ClearTurnUses();
        g_normal_summon_pending = 0;
        MonsterEffectContext context = {0};
        if (g_host && g_host->log)
            g_host->log(g_host, "turn switched to side %d", D_8009B1D5);
        context.trigger = MONSTER_EFFECT_ON_TURN_START;
        context.side = D_8009B1D5;
        context.slot = -1;
        context.other_slot = -1;
        MonsterEffects_Dispatch(&context);
    }
}

static void monster_effects_draw_resolution(void)
{
    /* Sangan's searched deck slot is already in the hand. Advance across
     * those slots before the retail draw routine reads the next card. */
    MonsterEffects_SanganSkipSearchedDraws(D_8009B1D5);
    /* The retail routine decrements the vacancy count before drawing. A
     * returned monster can make it zero, which otherwise wraps to 255 and
     * makes the routine draw past all five hand slots until deck-out. */
    if (D_8009B1EC == 0 && !(gDuel_wSceneStateFlags & 0x4000)) {
        gDuel_wSceneStateFlags = Duel_HasAllExodiaPieces() ? 0xE : 4;
        return;
    }
    g_original_draw_resolution();
}

static void monster_effects_battle(void)
{
    MonsterEffects_UpdateAttackRules();
    MonsterEffects_UpdateAttackLocks();
    if (MonsterEffects_LifeDamageBusy() &&
        (!(gDuel_wSceneStateFlags & DUEL_SCENE_FLAG_INITIALIZED) || (D_8009B174 & 15) <= 1))
        return;
    /* Dark Elf can lose the duel before the battle starts. Reuse the native
     * field-entry conclusion instead of allowing the dead side to strike. */
    if (!(gDuel_wSceneStateFlags & DUEL_SCENE_FLAG_INITIALIZED) &&
        (!D_800E9FF0[0].life_points.unsigned_value || !D_800E9FF0[1].life_points.unsigned_value)) {
        gDuel_bWinnerSide = !D_800E9FF0[D_8009B1D5].life_points.unsigned_value ? D_8009B1D5 ^ 1 : D_8009B1D5;
        D_800E9FF0[gDuel_bWinnerSide].rank.result_adjustment = 2;
        gDuel_wSceneStateFlags = 12;
        return;
    }
    /* API12 field-only 3D fights call step 3 inside a step-2 callback. */
    int damage_step = (D_8009B174 & 0xF) == 3 || (D_8009B174 & 0xF) == 2;
    int battle_state_before = D_8009B174 & 0xF;
    int attacker = D_8009B1D5;
    int defender = attacker ^ 1;
    u16 life_before = D_800E9FF0[defender].life_points.unsigned_value;
    int attacker_slot = -1;
    int attacker_card_id = 0;
    int defender_slot = -1;
    int defender_card_id = 0;
    int battle_object;
    if (damage_step && D_800E9EF0[0]) {
        attacker_slot = D_800E9EF0[0]->field_6A;
        if (attacker_slot >= 0 && attacker_slot < 30 &&
            MonsterEffects_IsMonsterSlot(attacker_slot) &&
            attacker_slot / 15 == attacker &&
            /* Battle presentation deactivates the field record before state 3.
             * The card id and battle object's slot remain valid until cleanup. */
            D_801A7AD8[attacker_slot].card_id > 0)
            attacker_card_id = D_801A7AD8[attacker_slot].card_id;
    }
    if (damage_step && D_800E9EF0[1]) {
        defender_slot = D_800E9EF0[1]->field_6A;
        if (defender_slot >= 0 && defender_slot < 30 &&
            MonsterEffects_IsMonsterSlot(defender_slot) &&
            defender_slot / 15 == defender &&
            D_801A7AD8[defender_slot].card_id > 0)
            defender_card_id = D_801A7AD8[defender_slot].card_id;
    }
    if (!g_battle_flip_tracking) {
        if (!(gDuel_wSceneStateFlags & DUEL_SCENE_FLAG_INITIALIZED))
            MonsterEffects_ClearDamageCalculation();
        MonsterEffects_BeginBattleFlipTracking();
        g_battle_flip_tracking = 1;
    }
    for (battle_object = 0; battle_object < 2; ++battle_object)
        if (D_800E9EF0[battle_object])
            MonsterEffects_ObserveBattleFlipCard(
                D_800E9EF0[battle_object]->field_6A);
    /* State 3 follows the card reveal, before damage/destruction. A trap
     * replacement (D_8009B22A) does not reveal the original defender. */
    if (battle_state_before == 3) {
        MonsterEffects_NotifyBattleReveals(D_8009B22A == 0);
        /* Reveal notifications are deduplicated by the battle tracker.
         * Keep state 3 uninitialized until every queued recovery has played. */
        /* Attack traps own the battle presentation. Their resolution needs
         * the native battle callback, so play recovery on the field later. */
        if (D_8009B22A == 0 && MonsterEffects_WaitForBattleRecovery())
            return;
        life_before = D_800E9FF0[defender].life_points.unsigned_value;
    }
    /* State 10 is the destruction animation. D_8009B1B9 selects its losing
     * card; state 11 is too late because the battle code has already removed
     * the corresponding model and can rebuild the field record. */
    if ((D_8009B174 & 0xF) == 10 && !(D_8009B174 & 0x80) &&
        MonsterEffects_Enabled(0)) {
        int i = D_8009B1B9;
        if (i >= 0 && i < 2 && D_800E9EF0[i]) {
            int slot = D_800E9EF0[i]->field_6A;
            /* Capture a set defender's FLIP before native battle cleanup can
             * remove its field record in this same update. The queue resolves
             * later, after destruction and graveyard bookkeeping complete. */
            if (i == 0 || D_8009B22A == 0)
                MonsterEffects_QueueBattleFlip(slot);
            if (MonsterEffects_IsMonsterSlot(slot) &&
                MonsterEffects_DestroyedSearch(D_801A7AD8[slot].card_id,MonsterEffects_FieldPhysicalKey(&D_801A7AD8[slot])<0?slot/15:MonsterEffects_FieldPhysicalKey(&D_801A7AD8[slot])/40))
                MonsterEffects_ShowActivationCard(D_801A7AD8[slot].card_id);
        }
    }
    MonsterEffects_BeginDamageCalculation(damage_step);
    g_original_battle();
    MonsterEffects_EndDamageCalculation();
    /* The retail state-3 routine performs damage calculation only when its
     * fade has completed, then advances to state 4. Attack traps advance to
     * destruction instead and therefore do not emit this trigger. */
    int field_battle_completed = battle_state_before == 2 &&
        (gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) == 5;
    if (((battle_state_before == 3 && (D_8009B174 & 0xF) == 4) || field_battle_completed) &&
        D_8009B22A == 0 && attacker_card_id > 0) {
        MonsterEffectContext context = {0};
        context.trigger = MONSTER_EFFECT_ON_AFTER_DAMAGE_CALC;
        context.card_id = attacker_card_id;
        context.side = attacker;
        context.slot = attacker_slot;
        context.other_card_id = defender_card_id;
        context.other_side = defender;
        context.other_slot = defender_slot;
        MonsterEffects_Dispatch(&context);

        if (defender_card_id > 0) {
            context.card_id = defender_card_id;
            context.side = defender;
            context.slot = defender_slot;
            context.other_card_id = attacker_card_id;
            context.other_side = attacker;
            context.other_slot = attacker_slot;
            MonsterEffects_Dispatch(&context);
        }
    }
    for (battle_object = 0; battle_object < 2; ++battle_object)
        if (D_800E9EF0[battle_object])
            MonsterEffects_ObserveBattleFlipCard(
                D_800E9EF0[battle_object]->field_6A);
    if ((gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) != 9) {
        if (field_battle_completed && D_8009B22A == 0) {
            /* The 3D module releases both objects and skips burn step 10.
             * Captured physical slots and the durable FLIP ids outlive them. */
            if (attacker_slot >= 0) MonsterEffects_QueueBattleFlip(attacker_slot);
            if (defender_slot >= 0) MonsterEffects_QueueBattleFlip(defender_slot);
            extern s8 D_8009B1B0[];
            int slots[2] = {attacker_slot, defender_slot};
            int ids[2] = {attacker_card_id, defender_card_id};
            for (int i = 0; i < 2; ++i)
                if (slots[i] >= 0 && ids[i] > 0 && D_8009B1B0[i] < 0 &&
                    MonsterEffects_DestroyedSearch(ids[i], MonsterEffects_FieldPhysicalKey(&D_801A7AD8[slots[i]])<0?slots[i]/15:MonsterEffects_FieldPhysicalKey(&D_801A7AD8[slots[i]])/40))
                    MonsterEffects_ShowActivationCard(ids[i]);
        }
        MonsterEffects_EndBattleFlipTracking();
        g_battle_flip_tracking = 0;
    }
    if (damage_step && MonsterEffects_Enabled("kuriboh") &&
        D_800E9FF0[defender].life_points.unsigned_value < life_before &&
        MonsterEffects_KuribohDiscard(defender)) {
        D_800E9FF0[defender].life_points.unsigned_value = life_before;
        D_8009B1A4[1] = 0;
        MonsterEffects_ShowActivationCard(58);
    }
    if (damage_step && attacker_card_id > 0 &&
        D_800E9FF0[defender].life_points.unsigned_value < life_before) {
        MonsterEffectContext context = {0};
        context.trigger = MONSTER_EFFECT_ON_BATTLE_DAMAGE;
        context.card_id = attacker_card_id;
        context.side = attacker;
        context.slot = attacker_slot;
        context.other_side = defender;
        context.other_slot = D_800E9EF0[1] ? D_800E9EF0[1]->field_6A : -1;
        context.value = life_before -
            D_800E9FF0[defender].life_points.unsigned_value;
        MonsterEffects_Dispatch(&context);
    }
}

static void monster_effects_remove_from_field(DuelCardRecord *card)
{
    int slot = (int)(card - D_801A7AD8);
    int destroyed = (gDuel_wCardEffectFlags & DUEL_CARD_EFFECT_FLAG_ACTIVE) &&
        ((slot >= 5 && slot < 10) || (slot >= 20 && slot < 25)) &&
        (card->flags & DUEL_CARD_FLAG_OCCUPIED);
    int destroyed_card = card->card_id;
    int physical_key=MonsterEffects_FieldPhysicalKey(card);
    MonsterEffects_ForgetEquipRemoval(slot);
    MonsterEffects_ForgetNewCardState(slot);
    MonsterEffects_ForgetDelayedFieldCard(slot);
    g_original_remove_from_field(card);
    MonsterEffects_ForgetFieldCard(slot);
    /* Only an active card effect counts here. Placement, fusion and tribute
     * cleanup also call RemoveFromField but must not activate Sangan. */
    if (destroyed && MonsterEffects_DestroyedSearch(destroyed_card,physical_key<0?slot/15:physical_key/40))
        MonsterEffects_ShowActivationCard(destroyed_card);
}

static void monster_effects_overlay(void)
{
    MonsterEffects_DrawFusionPreview();
    MonsterEffects_DrawStatChangeOverlay();
    MonsterEffects_DrawLifeDamageOverlay();
    MonsterEffects_DrawDelayedCounters();
    MonsterEffects_DrawAttackLocks();
}

static unsigned monster_effects_overlay_signature(void)
{
    return MonsterEffects_AttackLockSignature() ^ MonsterEffects_DelayedCounterSignature() * 2166136261u ^
        MonsterEffects_LifeDamageOverlaySignature() * 16777619u ^
        MonsterEffects_StatChangeOverlaySignature() ^
        MonsterEffects_FusionPreviewSignature() * 16777619u;
}

int MemoriesModInit(const MemoriesModHost *host, MemoriesMod *mod)
{
    if (!host || !mod || host->api < 10 || !host->setting || !host->hook)
        return 0;

    g_host = host;
    g_scene_update_hook = host->hook(host, (void *)DuelScene_Update,
                                    (void *)monster_effects_duel_scene_update,
                                    (void **)&g_original_duel_scene_update);
    if (!g_scene_update_hook || !g_original_duel_scene_update) {
        g_host = 0;
        return 0;
    }
    if (!host->hook(host, (void *)DuelScene_UpdateTurnSwitch,
                    (void *)monster_effects_turn_switch,
                    (void **)&g_original_turn_switch)) {
        g_host = 0;
        return 0;
    }
    if (!host->hook(host, (void *)DuelScene_UpdateDrawResolution,
                    (void *)monster_effects_draw_resolution,
                    (void **)&g_original_draw_resolution)) {
        g_host = 0;
        return 0;
    }
    if (!host->hook(host, (void *)DuelScene_UpdateFieldActions,
                    (void *)monster_effects_field_actions,
                    (void **)&g_original_field_actions)) {
        g_host = 0;
        return 0;
    }
    if (!host->hook(host, (void *)DuelScene_UpdateBattle,
                    (void *)monster_effects_battle,
                    (void **)&g_original_battle)) {
        g_host = 0;
        return 0;
    }
    if (!host->hook(host, (void *)func_8001B170,
                    (void *)monster_effects_card_entry,
                    (void **)&g_original_card_entry)) {
        g_host = 0;
        return 0;
    }
    if (!host->hook(host, (void *)DuelCard_RemoveFromField,
                    (void *)monster_effects_remove_from_field,
                    (void **)&g_original_remove_from_field)) {
        g_host = 0;
        return 0;
    }
    if (!MonsterEffects_InstallStatColorHooks(host)) {
        g_host = 0;
        return 0;
    }
    if (!MonsterEffects_InstallFusionSubstituteEvents(host)) {
        g_host = 0;
        return 0;
    }

    if (!MonsterEffects_InstallRecordRebuildNotifications(host) ||
        !MonsterEffects_InstallEquipBonuses(host) ||
        !MonsterEffects_InstallEquipAi(host) ||
        !MonsterEffects_InstallProjectedStats(host) ||
        !MonsterEffects_InstallDeckWindow(host) ||
        !MonsterEffects_InstallPrincessEvents(host) ||
        !MonsterEffects_InstallSpellExtensions(host) ||
        !MonsterEffects_InstallCardListMarkers(host) ||
        !MonsterEffects_InstallCardListFilter(host) ||
        !MonsterEffects_InstallDamageCalculation(host) ||
        !MonsterEffects_InstallInsectBattle(host) ||
        !MonsterEffects_InstallDirectAttacks(host) ||
        !MonsterEffects_RegisterState(host)) {
        g_host = 0;
        return 0;
    }

    mod->api = MEMORIES_MOD_API;
    mod->name = "Monster Effects";
    mod->applied = monster_effects_applied;
    mod->reset = monster_effects_reset;
    mod->overlay = monster_effects_overlay;
    mod->overlay_signature = monster_effects_overlay_signature;
    return 1;
}


