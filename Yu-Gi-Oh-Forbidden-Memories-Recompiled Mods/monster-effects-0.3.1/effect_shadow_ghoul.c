#include "monster-effects.h"
#include "game/card_constants.h"
#include "game/duel_scene_state.h"
#include "game/duel_effect.h"
#include "game/duel_action_lock.h"

extern u8 D_8009B174;

static MonsterEffectStatContribution ghoul_bonus[DUEL_CARD_RECORD_COUNT];
static int graveyard_bonus[DUEL_SIDE_COUNT], census_valid[DUEL_SIDE_COUNT];

static int is_monster(int id, const DuelDeckCardRecord *card, void *context)
{
    unsigned type;
    (void)card; (void)context;
    type = ((unsigned)gDuel_adwCardStats[id - 1] >> CARD_STAT_TYPE_SHIFT) & CARD_STAT_TYPE_MASK;
    return type < CARD_TYPE_MAGIC;
}

static int census_busy(void)
{
    int phase = gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK;
    int state = D_8009B174 & 15;
    /* Hand confirmation/CPU planning removes physical cards before placement.
     * Card effects and field reconstruction also temporarily borrow records. */
    return phase == 6 || phase == 7 || phase == 8 || phase == 9 || phase == 11 ||
        (phase == 4 && (state == 2 || state == 5 || state == 6)) ||
        gDuel_wCardEffectFlags || gDuel_bEffectState ||
        MonsterEffects_ActivationVisualBusy() || MonsterEffects_FieldActivationBusy() ||
        MonsterEffects_LifeDamageBusy();
}

static int shadow_ghoul_projected_bonus(int side)
{
    if (side < 0 || side >= DUEL_SIDE_COUNT) return 0;
    if (!census_valid[side] || !census_busy()) {
        graveyard_bonus[side] = 100 * MonsterEffects_GraveyardCount(side, is_monster, 0);
        census_valid[side] = 1;
    }
    return graveyard_bonus[side];
}

static void shadow_ghoul_update(int enabled)
{
    int side, slot, busy = census_busy();
    for (side = 0; side < DUEL_SIDE_COUNT; ++side) {
        int bonus = enabled ? shadow_ghoul_projected_bonus(side) : 0;
        if (!enabled) census_valid[side] = 0;
        for (slot = side * 15 + 5; slot < side * 15 + 10; ++slot) {
            DuelCardRecord *card = &D_801A7AD8[slot];
            MonsterEffectStatContribution *state = &ghoul_bonus[slot];
            if (!(card->flags & DUEL_CARD_FLAG_OCCUPIED) || card->card_id != 368 || !card->data) {
                /* A battle/presentation can clear OCCUPIED temporarily. */
                if (enabled && busy && card->card_id == 368 && card->data) continue;
                MonsterEffects_ForgetStatContribution(state);
                continue;
            }
            /* Set monsters already own their bonus before native damage
             * snapshots. Continuous ATK updates never queue presentation. */
            MonsterEffects_SetAttackContribution(card, state, enabled ? bonus : 0);
        }
    }
}

static void shadow_ghoul_record_rebuilt(int slot)
{
    DuelCardRecord *card = &D_801A7AD8[slot];
    /* SetupCardRecord just wrote printed ATK. Its data pointer may be the
     * same, so pointer identity cannot tell us the previous bonus was erased.
     * Reapply the owned contribution to the newly written printed ATK. */
    MonsterEffects_ForgetStatContribution(&ghoul_bonus[slot]);
    /* The caller has not restored Set/position flags yet. Both positions
     * already own the bonus; neither needs a presentation. */
    if (card->card_id == 368 && card->data && MonsterEffects_Enabled("shadow_ghoul"))
        MonsterEffects_SetAttackContribution(card, &ghoul_bonus[slot],
            shadow_ghoul_projected_bonus(slot / DUEL_CARD_SIDE_RECORD_COUNT));
}

const MonsterEffectDefinition g_effect_shadow_ghoul = {
    "shadow_ghoul", "368 Shadow Ghoul", 368,
    0, 0, shadow_ghoul_update,
    shadow_ghoul_projected_bonus, shadow_ghoul_record_rebuilt
};
