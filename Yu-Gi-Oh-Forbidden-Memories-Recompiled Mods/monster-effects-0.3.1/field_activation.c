#include "monster-effects.h"
#include "game/duel_grid.h"
#include "game/duel_effect_request.h"
#include "game/duel_effect_allocate_request.h"

#define FIELD_ACTIVATION_QUEUE_SIZE 64

typedef struct {
    s16 x;
    s16 y;
} FieldActivationPosition;

static FieldActivationPosition pending[FIELD_ACTIVATION_QUEUE_SIZE];
static int pending_head;
static int pending_count;

void MonsterEffects_FieldActivation(int record_index)
{
    int side, grid;
    FieldActivationPosition *position;

    if (record_index >= 5 && record_index < 15)
        side = 0;
    else if (record_index >= 20 && record_index < 30)
        side = 1;
    else
        return;

    /* The field grid reverses one side's order. Look up the card's actual
     * position just as the Stop Defense handler does. */
    for (grid = 0; grid < DUEL_FIELD_SIDE_GRID_SLOT_COUNT; ++grid) {
        if (D_800907D8[side * DUEL_FIELD_SIDE_GRID_SLOT_COUNT + grid] ==
            record_index)
            break;
    }
    if (grid == DUEL_FIELD_SIDE_GRID_SLOT_COUNT ||
        pending_count == FIELD_ACTIVATION_QUEUE_SIZE)
        return;
    position = &pending[(pending_head + pending_count) % FIELD_ACTIVATION_QUEUE_SIZE];
    position->x = D_80090800[side][grid].x;
    position->y = D_80090800[side][grid].y;
    ++pending_count;
}

void MonsterEffects_UpdateFieldActivations(void)
{
    DuelEffectRequest *request;
    FieldActivationPosition *position;
    if (!pending_count)
        return;
    /* Stop Defense runs one marker at a time. Requests share a work buffer,
     * so starting several markers in the same update can corrupt the art. */
    request = MonsterEffects_TryNativePresentation(0xC, 0);
    if (!request)
        return;
    position = &pending[pending_head];
    request->field_00 = position->x;
    request->field_02 = 0;
    request->field_04 = position->y;
    request->flags |= DUEL_EFFECT_REQUEST_FLAG_NONBLOCKING;
    pending_head = (pending_head + 1) % FIELD_ACTIVATION_QUEUE_SIZE;
    --pending_count;
}

int MonsterEffects_FieldActivationBusy(void)
{
    int i;
    if (pending_count)
        return 1;
    for (i = 0; i < DUEL_EFFECT_REQUEST_COUNT; ++i)
        if ((D_800EAD88[i].flags & DUEL_EFFECT_REQUEST_FLAG_ACTIVE) &&
            D_800EAD88[i].id == 0xC)
            return 1;
    return 0;
}

void MonsterEffects_ClearFieldActivations(void)
{
    pending_head = 0;
    pending_count = 0;
}
