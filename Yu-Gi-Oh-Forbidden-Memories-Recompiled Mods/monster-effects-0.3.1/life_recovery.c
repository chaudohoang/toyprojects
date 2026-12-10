#include "monster-effects.h"
#include "game/duel_side_state.h"
#include "game/duel_effect_request.h"
#include "game/duel_effect_allocate_request.h"
#include "game/sound.h"
#include "game/duel_scene_state.h"

#define LIFE_VISUAL_QUEUE_LIMIT 32
#include <string.h>
#ifndef _STRING_H
#define _STRING_H
#define RESTORE_STRING_GUARD
#endif
#include "overlays/duel_effects/effect_5.h"
#ifdef RESTORE_STRING_GUARD
#undef _STRING_H
#endif

static int pending_visuals, pending_amounts[LIFE_VISUAL_QUEUE_LIMIT];
static int saved_number, shown_number, number_borrowed;
static DuelEffectRequest *active_visual;

int MonsterEffects_GainLife(int side, int amount)
{
    DuelSideState *owner;
    int current, gained;
    if (side < 0 || side >= DUEL_SIDE_COUNT || amount <= 0)
        return 0;
    owner = &D_800E9FF0[side];
    current = owner->life_points.unsigned_value;
    /* Monster effects can raise LP above the duel's starting cap. The game's
     * LP fields are signed 16-bit in several battle and HUD paths. */
    gained = 32767 - current;
    if (gained > amount) gained = amount;
    if (gained <= 0)
        return 0;
    owner->life_points.unsigned_value = (u16)(current + gained);
    /* Request 5 is the game's recovery animation. Index 1 is Red Medicine's
     * +500 display; LP has already been updated here, so only request art. */
    if (pending_visuals < LIFE_VISUAL_QUEUE_LIMIT)
        pending_amounts[pending_visuals++] = gained;
    return gained;
}

static void update_life_recovery_visuals(int battle_reveal)
{
    DuelEffectRequest *request;
    int phase = gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK;
    if (active_visual) {
        if (active_visual->flags & DUEL_EFFECT_REQUEST_FLAG_ACTIVE)
            return;
        if (number_borrowed && D_8015B450[1].number == shown_number)
            D_8015B450[1].number = saved_number;
        number_borrowed = 0;
        active_visual = 0;
    }
    /* Native requests share D_80010000 + 0x3800. Recovery must not run
     * alongside battle damage/destruction or another native effect. LP is
     * already credited; only its presentation waits for a stable field. */
    if (pending_visuals <= 0 || (!battle_reveal && phase != 4 && phase != 5 && phase != 10) ||
        MonsterEffects_ActivationVisualBusy())
        return;
    request = MonsterEffects_TryLifePresentation(1);
    if (!request)
        return;
    /* Keep native blocking behavior so a new battle cannot overwrite the
     * shared animation workspace before recovery finishes. */
    active_visual = request;
    saved_number = D_8015B450[1].number;
    shown_number = pending_amounts[0];
    number_borrowed = 1;
    D_8015B450[1].number = shown_number;
    --pending_visuals;
    memmove(pending_amounts, pending_amounts + 1, pending_visuals * sizeof(int));
}

void MonsterEffects_UpdateLifeRecoveryVisuals(void)
{
    update_life_recovery_visuals(0);
}

/* Called only at the revealed-card boundary, before native damage begins.
 * Returning true holds the battle callback, not the effect renderer. */
int MonsterEffects_WaitForBattleRecovery(void)
{
    update_life_recovery_visuals(1);
    return pending_visuals > 0 ||
        (active_visual && (active_visual->flags & DUEL_EFFECT_REQUEST_FLAG_ACTIVE));
}

void MonsterEffects_ClearLifeRecoveryVisuals(void)
{
    if (number_borrowed && D_8015B450[1].number == shown_number)
        D_8015B450[1].number = saved_number;
    number_borrowed = 0;
    pending_visuals = 0;
    active_visual = 0;
}
