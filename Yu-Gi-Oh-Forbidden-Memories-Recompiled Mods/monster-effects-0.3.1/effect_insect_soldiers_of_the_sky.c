#include "monster-effects.h"
#include "battle_attack_api.h"
#include "game/duel_battle_stats.h"
#include "game/duel_scene_state.h"
#include "game/duel_scene_field_actions.h"
#include "game/display_object_work_slots.h"
#include "game/duel_effect_resource_record.h"
#include "pc/cards/cards.h"
extern u8 D_8009B174;
static s32 (*original_stars)(DuelCardRecord *, DuelCardRecord *);
int MonsterEffects_InsectBattleBonus(int attacker, int defender)
{
    const MemoriesModHost *host = MonsterEffects_Host();
    return host && (!host->applied || host->applied(host)) &&
        attacker == 478 && defender > 0 && Cards_Attribute(defender) == 5 &&
        MonsterEffects_Enabled("insect_soldiers_of_the_sky") ? 1000 : 0;
}
static s32 insect_stars(DuelCardRecord *card, DuelCardRecord *opponent)
{
    int bonus = original_stars(card, opponent), phase = gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK;
    int step = D_8009B174 & 15;
    /* The same adjustment feeds native damage and the star boost's own
     * climbing number/animation. Only the current ATTACKER is eligible.
     * Never rewrite the physical card, or the global star matchup table. */
    if (phase == 9 && step >= 3 && step <= 5 && D_800E9EF0[0] && D_800E9EF0[1] &&
        card == &D_801A7AD8[D_800E9EF0[0]->field_6A] &&
        opponent == &D_801A7AD8[D_800E9EF0[1]->field_6A])
        bonus += MonsterEffects_InsectBattleBonus(card->card_id, opponent->card_id);
    return bonus;
}
void MonsterEffects_UpdateInsectBattle(void)
{
    DuelCardRecord *card, *opponent;
    int native, displayed;
    if ((gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) != 9 ||
        (D_8009B174 & 15) < 4 || !D_800E9EF0[0] || !D_800E9EF0[1]) return;
    card = &D_801A7AD8[D_800E9EF0[0]->field_6A];
    opponent = &D_801A7AD8[D_800E9EF0[1]->field_6A];
    if (!MonsterEffects_InsectBattleBonus(card->card_id, opponent->card_id) ||
        D_800EA0E8[0].field_30 != card->card_id) return;
    native = original_stars(card, opponent);
    displayed = D_800EA0E8[0].field_36;
    /* Retail star presentation writes the climb to ATK AND DEF. Retain
     * its original positive star DEF component, never the ATK-only effect. */
    D_800EA0E8[0].field_38 = (s16)(native > 0 ? (native < displayed ? native : displayed) : 0);
}
int MonsterEffects_InstallInsectBattle(const MemoriesModHost *host)
{
    static const MonsterBattleAttackApi api = {1, sizeof(api), MonsterEffects_InsectBattleBonus};
    return host && host->hook && host->provide &&
        host->hook(host, (void *)Duel_CalcGuardianStarBonus, (void *)insect_stars,
            (void **)&original_stars) && original_stars &&
        host->provide(host, MONSTER_BATTLE_ATTACK_NAME, (void *)&api);
}
const MonsterEffectDefinition g_effect_insect_soldiers_of_the_sky = {
    "insect_soldiers_of_the_sky", "478 Insect Soldiers of the Sky", 478, 0, 0, 0
};
