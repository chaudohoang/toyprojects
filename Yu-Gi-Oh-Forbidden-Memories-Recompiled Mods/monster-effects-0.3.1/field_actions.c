#include "monster-effects.h"
#include "game/card_constants.h"
#include "game/duel_action_lock.h"
#include "game/duel_card_record_lifecycle.h"
#include "game/duel_apply_card_object_flags.h"
#include "game/duel_effect_request.h"
#include "game/display_object.h"
#include "game/duel_card_object_helpers.h"
#include "game/sound.h"
#include "game/duel_scene_state.h"
extern u16 D_8009B162;

#define FIELD_ACTION_QUEUE_SIZE 8
#define FIELD_ACTION_MIN_HOLD 16
#define FIELD_ACTION_MAX_HOLD 90

typedef struct {
    int active;
    int source_index;
    int target_index;
    int target_card_id;
    void *target_data;
    int source_card;
    void *source_data;
    int markers_started;
    int timer;
    int reveal;
    int destroy_type;
    int camera_started;
    DuelEffectRequest *destruction;
    int (*guard)(int);
} MonsterFieldAction;

static MonsterFieldAction actions[FIELD_ACTION_QUEUE_SIZE];

static int queue_action(int source_index, int target_index, int reveal, int destroy_type)
{
    int i;
    DuelCardRecord *target;
    if (source_index < 0 || source_index >= DUEL_CARD_RECORD_COUNT ||
        target_index < 0 || target_index >= DUEL_CARD_RECORD_COUNT)
        return 0;
    target = &D_801A7AD8[target_index];
    if (!(target->flags & DUEL_CARD_FLAG_OCCUPIED) || !target->data)
        return 0;
    for (i = 0; i < FIELD_ACTION_QUEUE_SIZE; ++i) {
        MonsterFieldAction *action = &actions[i];
        if (action->active)
            continue;
        action->active = 1;
        action->source_index = source_index;
        action->target_index = target_index;
        action->target_card_id = target->card_id;
        action->target_data = target->data;
        action->source_card = D_801A7AD8[source_index].card_id;
        action->source_data = D_801A7AD8[source_index].data;
        action->markers_started = 0;
        action->timer = 0;
        action->reveal = reveal;
        action->destroy_type = destroy_type;
        action->camera_started = 0;
        action->destruction = 0;
        action->guard = 0;
        return 1;
    }
    return 0;
}

int MonsterEffects_QueueReturn(int source_index, int target_index)
{ return queue_action(source_index,target_index,0,-2); }
int MonsterEffects_QueueControlExchange(int source, int target)
{
 if(!MonsterEffects_IsMonsterSlot(source) || !MonsterEffects_IsMonsterSlot(target) ||
    source/15==target/15 || !(D_801A7AD8[source].flags&DUEL_CARD_FLAG_OCCUPIED))return 0;
 return queue_action(source,target,0,-3);
}

int MonsterEffects_QueueDestroy(int source_index, int target_index)
{
    return queue_action(source_index, target_index, 0, -1);
}

int MonsterEffects_QueueGuardedDestroy(int source_index, int target_index,
                                      int (*guard)(int))
{
    int i;
    for (i = 0; i < FIELD_ACTION_QUEUE_SIZE; ++i)
        if (!actions[i].active) {
            if (!queue_action(source_index, target_index, 0, -1)) return 0;
            actions[i].guard = guard;
            return 1;
        }
    return 0;
}

int MonsterEffects_QueueRevealAndDestroyType(int source_index, int target_index,
                                            int destroy_type)
{
    return queue_action(source_index, target_index, 1, destroy_type);
}

/* Native per-card destruction used by monster-removal spells (Crush Card).
 * Read the card's position/variant before RemoveFromField releases its object. */
static DuelEffectRequest *start_field_destruction(DuelCardRecord *target)
{
    DisplayObject *object = (DisplayObject *)target->object;
    DuelEffectRequest *request;
    if (!object)
        return 0;
    request = MonsterEffects_TryNativePresentation(0xB, 1);
    if (!request)
        return 0;
    request->field_00 = object->field_30.h.field_30;
    request->field_02 = object->field_30.h.field_32;
    request->field_04 = *(u16 *)&object->field_34;
    request->field_1A = Duel_GetCardEffectVariant((CardObject *)object);
    SD_SEPlayFull(0x1F);
    return request;
}

void MonsterEffects_UpdateFieldActions(void)
{
    int i;
    /* Battle owns both records until it reconstructs the survivors. Neither
     * cancel a temporarily inactive target nor remove it during that rebuild. */
    if ((gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) == 9)
        return;
    for (i = 0; i < FIELD_ACTION_QUEUE_SIZE; ++i) {
        MonsterFieldAction *action = &actions[i];
        DuelCardRecord *target;
        u16 previous_effect_flags;
        if (!action->active)
            continue;
        if (action->markers_started == 2) {
            if (action->destruction &&
                (action->destruction->flags & DUEL_EFFECT_REQUEST_FLAG_ACTIVE))
                continue;
            MonsterEffects_ReturnFieldRevealCamera();
            action->active = 0;
            continue;
        }
        if (action->reveal && !action->camera_started) {
            if ((gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) != 5 ||
                D_8009B162 || MonsterEffects_ActivationVisualBusy() ||
                MonsterEffects_FieldActivationBusy())
                continue;
            if (!MonsterEffects_StartFieldRevealCamera(action->source_index,
                                                       action->target_index))
                continue;
            action->camera_started = 1;
        }
        if (action->reveal && !MonsterEffects_FieldRevealCameraReady())
            continue;
        target = &D_801A7AD8[action->target_index];
        if (!(target->flags & DUEL_CARD_FLAG_OCCUPIED) ||
            target->card_id != action->target_card_id ||
            target->data != action->target_data ||
            (action->guard && !action->guard(action->target_index))) {
            if (action->camera_started) MonsterEffects_ReturnFieldRevealCamera();
            action->active = 0;
            continue;
        }
        if (!action->markers_started) {
            if (MonsterEffects_ActivationVisualBusy())
                continue;
            if (action->reveal) {
                target->flags &= ~DUEL_CARD_FLAG_FACE_DOWN;
                if (target->object)
                    Duel_ApplyCardObjectFlags((DuelCardDisplayObject *)target->object);
                /* Reveal in place, keeping the opponent row on screen. */
            }
            MonsterEffects_FieldActivation(action->source_index);
            if (action->target_index != action->source_index)
                MonsterEffects_FieldActivation(action->target_index);
            action->markers_started = 1;
            action->timer = 0;
            continue;
        }
        if (MonsterEffects_ActivationVisualBusy())
            continue;
        ++action->timer;
        if (action->timer < (action->reveal ? 60 : FIELD_ACTION_MIN_HOLD) ||
            (action->timer < FIELD_ACTION_MAX_HOLD &&
             MonsterEffects_FieldActivationBusy()))
            continue;
        target = &D_801A7AD8[action->target_index];
        if ((target->flags & DUEL_CARD_FLAG_OCCUPIED) &&
            target->card_id == action->target_card_id &&
            target->data == action->target_data) {
            if (action->reveal &&
                !(action->destroy_type == CARD_TYPE_MAGIC ?
                    MonsterEffects_IsSpellType(MonsterEffects_CardType(target)) :
                    MonsterEffects_CardType(target) == action->destroy_type)) {
                target->flags |= DUEL_CARD_FLAG_FACE_DOWN;
                if (target->object)
                    Duel_ApplyCardObjectFlags((DuelCardDisplayObject *)target->object);
                MonsterEffects_ReturnFieldRevealCamera();
                action->active = 0;
                continue;
            }
            if (action->destroy_type == -3) {
                DuelCardRecord *source=&D_801A7AD8[action->source_index];
                if(source->card_id==action->source_card && source->data==action->source_data &&
                   (source->flags&DUEL_CARD_FLAG_OCCUPIED))
                    MonsterEffects_ExchangeControl(action->source_index,action->target_index);
                action->active=0;
                continue;
            }
            if (action->destroy_type == -2) {
                int key=MonsterEffects_FieldPhysicalKey(target);
                if(key<0) { action->active=0; continue; }
                int side=key/40,local=key%40;
                int free=MonsterEffects_HandFindFreeSlot(side);
                if(free<0) {
                    action->destruction=start_field_destruction(target);
                    if(!action->destruction) continue;
                }
                /* Returning or sending is not destruction. Do not activate
                 * Sangan/Witch. Immortal still sees an actual GY departure. */
                previous_effect_flags=gDuel_wCardEffectFlags;
                gDuel_wCardEffectFlags &= ~DUEL_CARD_EFFECT_FLAG_ACTIVE;
                DuelCard_RemoveFromField(target);
                gDuel_wCardEffectFlags=previous_effect_flags;
                if(free>=0) MonsterEffects_HandAddDeckCard(side,local);
                action->active=0;
                continue;
            }
            action->destruction = start_field_destruction(target);
            if (!action->destruction)
                continue;
            previous_effect_flags = gDuel_wCardEffectFlags;
            gDuel_wCardEffectFlags |= DUEL_CARD_EFFECT_FLAG_ACTIVE;
            DuelCard_RemoveFromField(target);
            gDuel_wCardEffectFlags = previous_effect_flags;
        }
        if (action->camera_started)
            action->markers_started = 2;
        else
            action->active = 0;
    }
}

void MonsterEffects_ClearFieldActions(void)
{
    int i;
    MonsterEffects_ClearFieldRevealCamera();
    for (i = 0; i < FIELD_ACTION_QUEUE_SIZE; ++i)
        actions[i].active = 0;
}

int MonsterEffects_FieldActionsBusy(void)
{
    int i;
    for (i = 0; i < FIELD_ACTION_QUEUE_SIZE; ++i)
        if (actions[i].active) return 1;
    for (i = 0; i < DUEL_EFFECT_REQUEST_COUNT; ++i)
        if ((D_800EAD88[i].flags & DUEL_EFFECT_REQUEST_FLAG_ACTIVE) &&
            D_800EAD88[i].id == 0xB) return 1;
    return 0;
}
