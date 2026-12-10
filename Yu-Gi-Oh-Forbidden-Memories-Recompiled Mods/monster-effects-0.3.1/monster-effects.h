#ifndef MONSTER_EFFECTS_H
#define MONSTER_EFFECTS_H

#include "pc/mods/modapi.h"
#include "game/duel_card.h"
#include "game/duel_deck_card.h"
#include "game/display_object.h"
#include <stddef.h>
int MonsterEffects_FieldDeckIndex(const DuelCardRecord *card, int side);
/* A card's physical Deck owner survives a change of controller. */
static inline int MonsterEffects_FieldPhysicalKey(const DuelCardRecord *card)
{
    int local = MonsterEffects_FieldDeckIndex(card, 0);
    if (local >= 0) return local;
    local = MonsterEffects_FieldDeckIndex(card, 1);
    return local < 0 ? -1 : 40 + local;
}
int MonsterEffects_ChooseFieldTargets(int side, int zones, int maximum, int enemy_first,
    int (*predicate)(int, const DuelCardRecord *, void *), int *targets);
int MonsterEffects_ExchangeControl(int source, int target);
int MonsterEffects_QueueControlExchange(int source, int target);
void MonsterEffects_AdoptFieldCard(int slot);
void MonsterEffects_ForgetNewCardState(int slot);
void MonsterEffects_DrawAttackLocks(void);
unsigned MonsterEffects_AttackLockSignature(void);
void MonsterEffects_UpdateAttackLocks(void);
int MonsterEffects_DiscardAndDrawHands(void);
int MonsterEffects_RemoveSwords(int side);
void MonsterEffects_UpdateEquipRemoval(void);
void MonsterEffects_ForgetEquipRemoval(int slot);
int MonsterEffects_RemoveEquipment(int side);
int MonsterEffects_InstallSpellExtensions(const MemoriesModHost *host);

/* Generic trigger names used by the effect files. We will wire only the
 * triggers an implemented monster actually needs. This keeps each monster's
 * logic independent from the game's low-level hooks. */
typedef enum {
    MONSTER_EFFECT_ON_SUMMON = 0,
    MONSTER_EFFECT_ON_FLIP,
    MONSTER_EFFECT_ON_ATTACK,
    MONSTER_EFFECT_ON_BATTLE_WIN,
    MONSTER_EFFECT_ON_BATTLE_LOSS,
    MONSTER_EFFECT_ON_DESTROYED,
    MONSTER_EFFECT_ON_TURN_START,
    MONSTER_EFFECT_ON_TURN_END,
    MONSTER_EFFECT_ON_AFTER_DAMAGE_CALC,
    MONSTER_EFFECT_ON_BATTLE_DAMAGE,
    MONSTER_EFFECT_ON_OTHER_NORMAL_SUMMON,
    MONSTER_EFFECT_ON_OTHER_FLIP,
    MONSTER_EFFECT_ON_DAMAGE_CALC,
    MONSTER_EFFECT_ON_FIELD_TO_GRAVEYARD,
    MONSTER_EFFECT_TRIGGER_COUNT
} MonsterEffectTrigger;

typedef struct {
    MonsterEffectTrigger trigger;
    int card_id;
    int side;
    int slot;
    int other_card_id;
    int other_side;
    int other_slot;
    int value;
} MonsterEffectContext;

typedef void (*MonsterEffectHandler)(MonsterEffectContext *context);
typedef void (*MonsterEffectUpdateHandler)(int enabled);
typedef int (*MonsterEffectsDeckPredicate)(int card_id,
                                           const DuelDeckCardRecord *card,
                                           void *userdata);
typedef int (*MonsterEffectsFieldPredicate)(int record_index,
                                            const DuelCardRecord *card,
                                            void *userdata);

#define MONSTER_EFFECT_ZONE_MONSTER 0x01
#define MONSTER_EFFECT_ZONE_SPELL_TRAP 0x02

typedef struct {
    const char *setting_key;
    const char *card_name;
    int card_id;
    unsigned trigger_mask;
    MonsterEffectHandler handler;
    MonsterEffectUpdateHandler update_handler;
    /* Pure prospective bonus for a face-up play; no field/hand writes. */
    int (*projected_attack_bonus)(int side);
    /* Native SetupCardRecord rewrites stats even for the same physical card. */
    void (*record_rebuilt)(int record_index);
    int (*projected_defense_bonus)(int side);
} MonsterEffectDefinition;

#define MONSTER_EFFECT_TRIGGER_BIT(trigger) (1u << (unsigned)(trigger))

typedef struct {
    void *card_data;
    int applied;
} MonsterEffectStatContribution;

/* Registry implemented in effects_registry.c. Add one entry there whenever a
 * new effect file is added. */
const MonsterEffectDefinition *const *MonsterEffects_Registry(size_t *count);

int MonsterEffects_RealHandCount(int side);
int MonsterEffects_InstallDeckWindow(const MemoriesModHost *host);
int MonsterEffects_DeckSearch(int side, int defense);
int MonsterEffects_MillDeck(int side, int amount);
int MonsterEffects_DestroyedSearch(int card_id, int side);
int MonsterEffects_QueueReturn(int source, int target);
int MonsterEffects_AttributeAuraBonus(int card_id);
void MonsterEffects_UpdateAttackRules(void);
void MonsterEffects_ClearAttackRules(void);
int MonsterEffects_WeatherReport(int side);
/* Helpers shared by every effect file. */
const MemoriesModHost *MonsterEffects_Host(void);
int MonsterEffects_EquipAttackBonus(int monster);
void MonsterEffects_CompleteEquip(int phase, int step, int climb);
int MonsterEffects_InstallEquipBonuses(const MemoriesModHost *host);
int MonsterEffects_InstallEquipAi(const MemoriesModHost *host);
void MonsterEffects_EquipBonuses(int equipment, int monster, int modifier,
    int defense_modifier, int *attack, int *defense);
int MonsterEffects_Enabled(const char *setting_key);
int MonsterEffects_CardEffectStatus(int card_id);
int MonsterEffects_InstallCardListMarkers(const MemoriesModHost *host);
void MonsterEffects_Dispatch(MonsterEffectContext *context);
void MonsterEffects_NormalizeContinuousAfterLoad(void (*normalize)(void));
int MonsterEffects_WickedWormEndTurn(int side, int preview);
void MonsterEffects_UpdateFlipTracker(void);
void MonsterEffects_BeginBattleFlipTracking(void);
void MonsterEffects_ObserveBattleFlipCard(int slot);
void MonsterEffects_QueueBattleFlip(int slot);
void MonsterEffects_EndBattleFlipTracking(void);
void MonsterEffects_NotifyBattleReveals(int defender_revealed);
int MonsterEffects_IsFaceUpEventObserver(int slot);
void MonsterEffects_ForgetFieldCard(int index);
void MonsterEffects_ResetFlipTracker(void);
void MonsterEffects_FieldActivation(int record_index);
void MonsterEffects_UpdateFieldActivations(void);
int MonsterEffects_FieldActivationBusy(void);
void MonsterEffects_ClearFieldActivations(void);
int MonsterEffects_SanganDestroyed(int side);
void MonsterEffects_SanganSkipSearchedDraws(int side);
int MonsterEffects_KuribohDiscard(int side);

/* Reusable gameplay primitives. Effect files should express card rules with
 * these helpers instead of duplicating hand, deck and field bookkeeping. */
int MonsterEffects_IsMonsterSlot(int index);
int MonsterEffects_IsFaceUpMonster(const DuelCardRecord *card);
int MonsterEffects_IsFieldSlotPresent(int index);
int MonsterEffects_IsFaceUpFieldSlot(int index);
int MonsterEffects_CardNameContains(int card_id, const char *name);
int MonsterEffects_CardType(const DuelCardRecord *card);
int MonsterEffects_CountFaceUpType(int type);
int MonsterEffects_DirectAttackEnabled(int card_id);
int MonsterEffects_CanAttackEmpty(int attacker, int target);
int MonsterEffects_TryDirectAttackSelection(void);
int MonsterEffects_InstallDirectAttacks(const MemoriesModHost *host);
int MonsterEffects_ClampStat(int value);
int MonsterEffects_HandCompact(int side);
int MonsterEffects_HandFindFreeSlot(int side);
int MonsterEffects_HandAddDeckCard(int side, int local_deck_index);
int MonsterEffects_HandRemoveCardId(int side, int card_id);
int MonsterEffects_HandDiscardRandom(int side);
void MonsterEffects_ShowDiscardFeedback(int source_card_id, int discarded_card_id);
void MonsterEffects_UpdateDiscardFeedback(void);
void MonsterEffects_DrawDiscardFeedback(void);
unsigned MonsterEffects_DiscardFeedbackSignature(void);
void MonsterEffects_ClearDiscardFeedback(void);
int MonsterEffects_GainLife(int side, int amount);
int MonsterEffects_IsSpellType(int type);
int MonsterEffects_RecoverSpellTrap(int side, int type);
void MonsterEffects_RevealBackrowType(MonsterEffectContext *context, int type);
void MonsterEffects_UpdateGraveyardDepartures(void);
void MonsterEffects_ClearGraveyardDepartures(void);
int MonsterEffects_QueuePairedLifeDamage(int card, int slot, int side, int own, int opponent);
int MonsterEffects_HoshiningenBonus(int card_id);
int MonsterEffects_InsectBattleBonus(int attacker_id, int defender_id);
int MonsterEffects_InstallInsectBattle(const MemoriesModHost *host);
void MonsterEffects_UpdateInsectBattle(void);
int MonsterEffects_CountSpellTraps(int side);
int MonsterEffects_InstallPrincessEvents(const MemoriesModHost *host);
int MonsterEffects_QueueLifeDamage(int source_card, int source_record,
                                  int target_side, int amount);
int MonsterEffects_LifeDamageBusy(void);
void MonsterEffects_UpdateLifeDamage(void);
void MonsterEffects_DrawLifeDamageOverlay(void);
unsigned MonsterEffects_LifeDamageOverlaySignature(void);
void MonsterEffects_ClearLifeDamage(void);
void MonsterEffects_ResetLifeDamagePresentation(void);
int MonsterEffects_RegisterState(const MemoriesModHost *host);
int MonsterEffects_UseOncePerTurn(int slot, int card_id);
void MonsterEffects_ClearTurnUses(void);
void MonsterEffects_GuardianDefense(MonsterEffectContext *context);
int MonsterEffects_InstallDamageCalculation(const MemoriesModHost *host);
void MonsterEffects_BeginDamageCalculation(int active);
void MonsterEffects_EndDamageCalculation(void);
void MonsterEffects_ClearDamageCalculation(void);
void MonsterEffects_UpdateDamageCalculation(void);
int MonsterEffects_SetDamageCalculationAttack(int slot, int value);
void MonsterEffects_UpdateLifeRecoveryVisuals(void);
int MonsterEffects_WaitForBattleRecovery(void);
void MonsterEffects_ClearLifeRecoveryVisuals(void);
#include "game/duel_effect_request.h"
DuelEffectRequest *MonsterEffects_TryNativePresentation(int id, int blocking);
int MonsterEffects_NativePresentationBusy(void);
DuelEffectRequest *MonsterEffects_TryLifePresentation(int variant);
int MonsterEffects_FieldDeckIndex(const DuelCardRecord *card, int side);
int MonsterEffects_DeckChooseRandom(int side, int first_local_index,
                                    MonsterEffectsDeckPredicate predicate,
                                    void *userdata);
int MonsterEffects_GraveyardChooseRandom(
    int side, MonsterEffectsDeckPredicate predicate, void *userdata);
int MonsterEffects_GraveyardCount(
    int side, MonsterEffectsDeckPredicate predicate, void *userdata);
int MonsterEffects_GraveyardRecoverRandom(
    int side, MonsterEffectsDeckPredicate predicate, void *userdata);
int MonsterEffects_FieldChooseRandom(int side, int zone_mask,
                                     MonsterEffectsFieldPredicate predicate,
                                     void *userdata);
int MonsterEffects_QueueDestroy(int source_index, int target_index);
int MonsterEffects_QueueGuardedDestroy(int source_index, int target_index,
                                      int (*guard)(int target_index));
int MonsterEffects_ScheduleDelayedDestroy(int source_card, int target_index,
                                         int turns, int count_side);
int MonsterEffects_DelayedEndTurn(int side);
void MonsterEffects_UpdateDelayedDestruction(void);
void MonsterEffects_ClearDelayedDestruction(void);
void MonsterEffects_ResetDelayedPresentation(void);
int MonsterEffects_DelayedActivationBusy(void);
void MonsterEffects_ForgetDelayedFieldCard(int index);
int MonsterEffects_DelayedCounter(int index, int source_card);
int MonsterEffects_DelayedSource(int rule_index);
int MonsterEffects_DelayedSteps(int source_card);
unsigned MonsterEffects_DelayedColor(int source_card);
void MonsterEffects_DrawDelayedCounters(void);
int MonsterEffects_FieldCounterPosition(int index, int *x, int *y);
unsigned MonsterEffects_DelayedCounterSignature(void);
int MonsterEffects_QueueRevealAndDestroyType(int source_index, int target_index,
                                            int destroy_type);
int MonsterEffects_QueuePostBattleDestroyPair(int first_slot, int first_card_id,
                                              int second_slot, int second_card_id);
/* Ordered Fusion-substitute runtime. The pure resolver is also useful to
 * future substitute-material cards and deterministic tests. */
int MonsterEffects_BestFusionSubstituteResult(int base_card_id,
                                               int substitute_card_id,
                                               int *material_out);
int MonsterEffects_ResolveFusionSubstitute(int first_card_id, int last_card_id,
                                           int *result_out, int *material_out);
int MonsterEffects_InstallFusionSubstituteEvents(const MemoriesModHost *host);
int MonsterEffects_SyncFusionSubstituteEvents(void);
void MonsterEffects_SetFusionSubstituteEventsApplied(int on);
int MonsterEffects_IsFusionSubstitute(int card_id);
int MonsterEffects_IsFusionSubstituteEnabled(int card_id);
int MonsterEffects_FusionSubstitutesEnabled(void);
unsigned MonsterEffects_FusionSubstituteEnabledMask(void);
const char *MonsterEffects_FusionSubstituteLabel(int card_id);
const char *MonsterEffects_FusionSubstituteMarker(int card_id);
int MonsterEffects_FusionPreviewBridgeActive(void);
void MonsterEffects_InvalidateFusionPreview(void);
void MonsterEffects_DrawFusionPreview(void);
unsigned MonsterEffects_FusionPreviewSignature(void);
void MonsterEffects_UpdatePostBattleActions(void);
void MonsterEffects_ClearPostBattleActions(void);
void MonsterEffects_UpdateFieldActions(void);
int MonsterEffects_FieldActionsBusy(void);
void MonsterEffects_ClearFieldActions(void);
int MonsterEffects_StartFieldRevealCamera(int source, int target);
int MonsterEffects_FieldRevealCameraBusy(void);
int MonsterEffects_FieldRevealCameraReady(void);
void MonsterEffects_ReturnFieldRevealCamera(void);
void MonsterEffects_UpdateFieldRevealCamera(void);
void MonsterEffects_ClearFieldRevealCamera(void);
void MonsterEffects_ShowActivationCard(int card_id);
void MonsterEffects_ShowDestroyedCard(int card_id);
int MonsterEffects_ActivationVisualBusy(void);
int MonsterEffects_SetStatContribution(DuelCardRecord *card,
                                       MonsterEffectStatContribution *state,
                                       int desired_bonus);
int MonsterEffects_SetAttackContribution(DuelCardRecord *card,
                                         MonsterEffectStatContribution *state,
                                         int desired_bonus);
int MonsterEffects_SetDefenseContribution(DuelCardRecord *card,
                                          MonsterEffectStatContribution *state,
                                          int desired_bonus);
void MonsterEffects_ForgetStatContribution(
    MonsterEffectStatContribution *state);
int MonsterEffects_QueueStatChange(int record_index, int amount);
void MonsterEffects_UpdateStatChanges(void);
void MonsterEffects_ClearStatChanges(void);
void MonsterEffects_DrawStatChangeOverlay(void);
unsigned MonsterEffects_StatChangeOverlaySignature(void);
int MonsterEffects_InstallCardListFilter(const MemoriesModHost *host);
int MonsterEffects_InstallStatColorHooks(const MemoriesModHost *host);
int MonsterEffects_ProjectedAttackBonus(int card_id, int side);
int MonsterEffects_ProjectedDefenseBonus(int card_id, int side);
int MonsterEffects_ProjectedHandStats(const DuelCardRecord *card);
void MonsterEffects_BeginHandStatDraw(DisplayObject *object);
void MonsterEffects_EndHandStatDraw(void);
int MonsterEffects_InstallProjectedStats(const MemoriesModHost *host);
int MonsterEffects_InstallRecordRebuildNotifications(const MemoriesModHost *host);

#endif
