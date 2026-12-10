#include "monster-effects.h"
#include "game/duel_card_layout.h"
#include "game/duel_grid.h"
#include "game/duel_scene_state.h"
#include "game/duel_side_state.h"
#include "game/duel_action_lock.h"
#include "game/display_object.h"
#include "game/display_object_work_slots.h"

typedef struct {
    void *data;
    int card_id;
    int seen_face_down;
    int pending_summon;
    int empty_frames;
} FieldCardHistory;

#define PENDING_FLIP_QUEUE_SIZE 16

typedef struct {
    int card_id;
    int side;
    int slot;
} PendingFlipEvent;

static FieldCardHistory history[DUEL_CARD_RECORD_COUNT];
static PendingFlipEvent pending_flips[PENDING_FLIP_QUEUE_SIZE];
static int pending_flip_head;
static int pending_flip_count;
static int battle_flip_card_id[DUEL_CARD_RECORD_COUNT];
static int battle_flip_queued[DUEL_CARD_RECORD_COUNT];
static int notifying_battle_flip;

/* Only during a reveal notification may the two temporarily deactivated
 * combatants count as present. Never make them occupied in game memory. */
int MonsterEffects_IsFaceUpEventObserver(int slot)
{
    int i;
    DuelCardRecord *card;
    if (!MonsterEffects_IsMonsterSlot(slot))
        return 0;
    card = &D_801A7AD8[slot];
    if (MonsterEffects_IsFaceUpMonster(card))
        return 1;
    if (!notifying_battle_flip || card->card_id <= 0 ||
        (card->flags & DUEL_CARD_FLAG_FACE_DOWN))
        return 0;
    for (i = 0; i < 2; ++i)
        if (D_800E9EF0[i] && D_800E9EF0[i]->field_6A == slot)
            return 1;
    return 0;
}

static int stable_phase(void)
{
    int phase = gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK;
    return phase == 4 || phase == 5 || phase == 10;
}

static void queue_flip(int card_id, int side, int slot)
{
    int tail;
    const MemoriesModHost *host;
    if (pending_flip_count >= PENDING_FLIP_QUEUE_SIZE) {
        host = MonsterEffects_Host();
        if (host && host->log)
            host->log(host, "FLIP queue full; card %d in slot %d was dropped",
                      card_id, slot);
        return;
    }
    tail = (pending_flip_head + pending_flip_count) %
           PENDING_FLIP_QUEUE_SIZE;
    pending_flips[tail].card_id = card_id;
    pending_flips[tail].side = side;
    pending_flips[tail].slot = slot;
    ++pending_flip_count;
    {
        MonsterEffectContext context = {0};
        context.trigger = MONSTER_EFFECT_ON_OTHER_FLIP;
        context.other_card_id = card_id;
        context.other_side = side;
        context.other_slot = slot;
        context.slot = -1;
        MonsterEffects_Dispatch(&context);
    }
}

void MonsterEffects_BeginBattleFlipTracking(void)
{
    int i;
    for (i = 0; i < DUEL_CARD_RECORD_COUNT; ++i) {
        battle_flip_card_id[i] = 0;
        battle_flip_queued[i] = 0;
    }
    notifying_battle_flip = 0;
}

void MonsterEffects_ObserveBattleFlipCard(int slot)
{
    FieldCardHistory *entry;
    DuelCardRecord *card;
    if (!MonsterEffects_IsMonsterSlot(slot))
        return;
    if (battle_flip_queued[slot])
        return;
    entry = &history[slot];
    card = &D_801A7AD8[slot];
    /* Field Actions deactivates both battle records before phase 9 starts.
     * Deactivation clears OCCUPIED but deliberately leaves card_id and the
     * face-down flag in place for DuelScene_UpdateBattle.  Requiring
     * OCCUPIED here therefore discarded every set defender before the
     * destruction bridge could remember it. */
    if (card->card_id <= 0)
        return;
    if ((card->flags & DUEL_CARD_FLAG_FACE_DOWN) || entry->seen_face_down) {
        battle_flip_card_id[slot] = card->card_id;
        {
            const MemoriesModHost *host = MonsterEffects_Host();
            if (host && host->log)
                host->log(host,
                          "battle FLIP observed card=%d slot=%d flags=%04x occupied=%d",
                          card->card_id, slot, (unsigned)card->flags,
                          !!(card->flags & DUEL_CARD_FLAG_OCCUPIED));
        }
    }
}

void MonsterEffects_QueueBattleFlip(int slot)
{
    FieldCardHistory *entry;
    const MemoriesModHost *host;
    int card_id;
    if (!MonsterEffects_IsMonsterSlot(slot))
        return;
    entry = &history[slot];
    card_id = battle_flip_card_id[slot];
    if (card_id <= 0)
        return;
    battle_flip_queued[slot] = 1;
    queue_flip(card_id, slot >= DUEL_CARD_SIDE_RECORD_COUNT, slot);
    battle_flip_card_id[slot] = 0;
    entry->seen_face_down = 0;
    entry->pending_summon = 0;
    host = MonsterEffects_Host();
    if (host && host->log)
        host->log(host, "battle FLIP bridged card=%d side=%d slot=%d",
                  card_id,
                  slot >= DUEL_CARD_SIDE_RECORD_COUNT, slot);
}

void MonsterEffects_EndBattleFlipTracking(void)
{
    MonsterEffects_BeginBattleFlipTracking();
}

void MonsterEffects_NotifyBattleReveals(int defender_revealed)
{
    int i;
    notifying_battle_flip = 1;
    for (i = 0; i < (defender_revealed ? 2 : 1); ++i)
        if (D_800E9EF0[i])
            MonsterEffects_QueueBattleFlip(D_800E9EF0[i]->field_6A);
    notifying_battle_flip = 0;
}

static void dispatch_pending_flip(void)
{
    PendingFlipEvent event;
    MonsterEffectContext context = {0};
    if (!stable_phase() || pending_flip_count <= 0 ||
        MonsterEffects_ActivationVisualBusy() || gDuel_wCardEffectFlags ||
        MonsterEffects_FieldRevealCameraBusy())
        return;
    event = pending_flips[pending_flip_head];
    pending_flip_head = (pending_flip_head + 1) % PENDING_FLIP_QUEUE_SIZE;
    --pending_flip_count;
    context.trigger = MONSTER_EFFECT_ON_FLIP;
    context.card_id = event.card_id;
    context.side = event.side;
    context.slot = event.slot;
    context.other_slot = -1;
    MonsterEffects_Dispatch(&context);
}

static void track_row(int row)
{
    int i;
    int phase = gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK;
    int stable = stable_phase();

    for (i = 0; i < DUEL_FIELD_ROW_SIZE; ++i) {
        int index = row + i;
        DuelCardRecord *card = &D_801A7AD8[index];
        FieldCardHistory *entry = &history[index];
        int occupied = (card->flags & DUEL_CARD_FLAG_OCCUPIED) &&
                       card->data && card->card_id > 0;
        int face_down;
        MonsterEffectContext context;

        if (!occupied) {
            /* Battle temporarily removes records while it rebuilds the
             * board. The separate FLIP queue keeps already observed events. */
            if (++entry->empty_frames > 600)
                MonsterEffects_ForgetFieldCard(index);
            continue;
        }
        entry->empty_frames = 0;
        face_down = (card->flags & DUEL_CARD_FLAG_FACE_DOWN) != 0;
        if (entry->data != card->data || entry->card_id != card->card_id) {
            entry->data = card->data;
            entry->card_id = card->card_id;
            entry->seen_face_down = face_down;
            entry->pending_summon = !face_down;
        } else if (face_down) {
            entry->seen_face_down = 1;
            entry->pending_summon = 0;
        } else if (entry->seen_face_down) {
            entry->seen_face_down = 0;
            entry->pending_summon = 0;
            /* Effect-phase reveals (including Swords) activate FLIP too.
             * Queue now; resolve after the native effect/camera ends.
             * Battle keeps its durable bridge, including dead defenders. */
            if (phase == 6 || (phase == 5 && (row == 20) == D_8009B1D5 &&
                !gDuel_wCardEffectFlags && !MonsterEffects_FieldRevealCameraBusy()))
                queue_flip(card->card_id, row == 20, index);
            if (card->card_id == 83) {
                const MemoriesModHost *host = MonsterEffects_Host();
                if (host && host->log)
                    host->log(host,
                              "Castle flip queued in slot %d, duel phase %d",
                              index, phase);
            }
        }

        if (!stable || face_down || !entry->pending_summon)
            continue;
        context.trigger = MONSTER_EFFECT_ON_SUMMON;
        context.card_id = card->card_id;
        context.side = row == 20;
        context.slot = index;
        context.other_card_id = 0;
        context.other_side = 0;
        context.other_slot = -1;
        context.value = 0;
        entry->pending_summon = 0;
        MonsterEffects_Dispatch(&context);
    }
}

void MonsterEffects_UpdateFlipTracker(void)
{
    track_row(5);
    track_row(20);
    dispatch_pending_flip();
}

void MonsterEffects_ForgetFieldCard(int index)
{
    FieldCardHistory *entry;
    if (index < 0 || index >= DUEL_CARD_RECORD_COUNT)
        return;
    entry = &history[index];
    entry->data = 0;
    entry->card_id = 0;
    entry->seen_face_down = 0;
    entry->pending_summon = 0;
    entry->empty_frames = 0;
}
void MonsterEffects_AdoptFieldCard(int slot)
{
 if(!MonsterEffects_IsMonsterSlot(slot))return;
 FieldCardHistory *entry=&history[slot];DuelCardRecord *card=&D_801A7AD8[slot];
 entry->card_id=card->card_id;entry->data=card->data;
 entry->seen_face_down=!!(card->flags&DUEL_CARD_FLAG_FACE_DOWN);
 entry->pending_summon=entry->empty_frames=0;
}

void MonsterEffects_ResetFlipTracker(void)
{
    int i;
    for (i = 0; i < DUEL_CARD_RECORD_COUNT; ++i)
        MonsterEffects_ForgetFieldCard(i);
    pending_flip_head = 0;
    pending_flip_count = 0;
    MonsterEffects_BeginBattleFlipTracking();
}

