#include "monster-effects.h"
#include "game/duel_effect_request.h"
#include "game/display_object.h"
#include "game/sound.h"
#include <stdio.h>

#define STAT_CHANGE_QUEUE_SIZE 32
#define STAT_CHANGE_INTERVAL 16

typedef struct {
    int active;
    int record_index;
    int card_id;
    void *card_data;
    int amount;
} StatChangeEntry;

static StatChangeEntry entries[STAT_CHANGE_QUEUE_SIZE];
static int cooldown;
static int popup_amount;
static int popup_x;
static int popup_y;
static int popup_frames;
static unsigned popup_signature;

#define STAT_POPUP_FRAMES 42

static int scale_coordinate(int value, int source, int target, int offset)
{
    return offset + value * target / source;
}

void MonsterEffects_DrawStatChangeOverlay(void)
{
    const MemoriesModHost *host = MonsterEffects_Host();
    int width, height, viewport_width, viewport_height, left, top;
    int x, y, text_scale, brightness;
    char text[16];
    MonsterEffects_DrawDiscardFeedback();
    if (!popup_frames || !host || !host->overlay_size || !host->draw_text)
        return;
    host->overlay_size(host, &width, &height, &text_scale);
    viewport_width = width;
    viewport_height = width * 3 / 4;
    if (viewport_height > height) {
        viewport_height = height;
        viewport_width = height * 4 / 3;
    }
    left = (width - viewport_width) / 2;
    top = (height - viewport_height) / 2;
    x = scale_coordinate(popup_x, 320, viewport_width, left);
    y = scale_coordinate(popup_y - (STAT_POPUP_FRAMES - popup_frames) / 2,
                         240, viewport_height, top);
    if (text_scale < 1)
        text_scale = 1;
    brightness = popup_frames * 255 / STAT_POPUP_FRAMES;
    snprintf(text, sizeof(text), "+%d", popup_amount);
    host->draw_text(host, x + text_scale, y + text_scale, text,
                    0x000000, text_scale);
    host->draw_text(host, x, y, text,
                    (unsigned)brightness << 8, text_scale);
}

unsigned MonsterEffects_StatChangeOverlaySignature(void)
{
    return popup_signature ^ (MonsterEffects_DiscardFeedbackSignature() * 16777619u);
}

int MonsterEffects_QueueStatChange(int record_index, int amount)
{
    DuelCardRecord *card;
    int i;
    if (record_index < 0 || record_index >= DUEL_CARD_RECORD_COUNT ||
        amount == 0)
        return 0;
    card = &D_801A7AD8[record_index];
    if (!(card->flags & DUEL_CARD_FLAG_OCCUPIED) || !card->data ||
        !card->object)
        return 0;
    for (i = 0; i < STAT_CHANGE_QUEUE_SIZE; ++i) {
        if (entries[i].active)
            continue;
        entries[i].active = 1;
        entries[i].record_index = record_index;
        entries[i].card_id = card->card_id;
        entries[i].card_data = card->data;
        entries[i].amount = amount;
        return 1;
    }
    return 0;
}

void MonsterEffects_UpdateStatChanges(void)
{
    int i;
    if (popup_frames > 0) {
        --popup_frames;
        ++popup_signature;
        if (popup_frames > 0)
            return;
    }
    if (MonsterEffects_ActivationVisualBusy())
        return;
    if (cooldown > 0) {
        --cooldown;
        return;
    }
    for (i = 0; i < STAT_CHANGE_QUEUE_SIZE; ++i) {
        StatChangeEntry *entry = &entries[i];
        DuelCardRecord *card;
        DisplayObject *object;
        DuelEffectRequest *request;
        if (!entry->active)
            continue;
        card = &D_801A7AD8[entry->record_index];
        if (!(card->flags & DUEL_CARD_FLAG_OCCUPIED) ||
            card->card_id != entry->card_id || card->data != entry->card_data ||
            !card->object) {
            entry->active = 0;
            continue;
        }
        object = (DisplayObject *)card->object;
        if (entry->amount > 0) {
            popup_amount = entry->amount;
            popup_x = object->field_30.h.field_30;
            popup_y = object->field_30.h.field_32;
            popup_frames = STAT_POPUP_FRAMES;
            ++popup_signature;
            SD_SEPlayFull(0x21);
            entry->active = 0;
            cooldown = STAT_CHANGE_INTERVAL;
            return;
        }
        request = DuelEffect_CreateRequest(0xD);
        if (!request)
            return;
        request->field_00 = object->field_30.h.field_30;
        request->field_02 = object->field_30.h.field_32;
        request->field_04 = object->field_34.h.field_34;
        request->field_12 = (s16)entry->amount;
        SD_SEPlayFull(0x21);
        entry->active = 0;
        cooldown = STAT_CHANGE_INTERVAL;
        return;
    }
}

void MonsterEffects_ClearStatChanges(void)
{
    int i;
    for (i = 0; i < STAT_CHANGE_QUEUE_SIZE; ++i)
        entries[i].active = 0;
    cooldown = 0;
    popup_frames = 0;
    ++popup_signature;
}
