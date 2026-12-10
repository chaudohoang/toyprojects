#include "monster-effects.h"
#include "pc/cards/cards.h"
#include <stdio.h>

#define DISCARD_FEEDBACK_FRAMES 150

static int feedback_frames;
static unsigned feedback_signature;
static char feedback_text[160];

void MonsterEffects_ShowDiscardFeedback(int source_card_id, int discarded_card_id)
{
    char source_name[64], name[96];
    if (source_card_id <= 0)
        return;
    if (discarded_card_id <= 0)
        snprintf(name, sizeof(name), "no cards in hand");
    else if (!Cards_NameUtf8(discarded_card_id, name, sizeof(name)) || !name[0])
        snprintf(name, sizeof(name), "Card %03d", discarded_card_id);
    if (!Cards_NameUtf8(source_card_id, source_name, sizeof(source_name)) ||
        !source_name[0])
        snprintf(source_name, sizeof(source_name), "Card %03d", source_card_id);
    snprintf(feedback_text, sizeof(feedback_text),
             "%s: discarded %s", source_name, name);
    feedback_frames = DISCARD_FEEDBACK_FRAMES;
    ++feedback_signature;
}

void MonsterEffects_UpdateDiscardFeedback(void)
{
    if (feedback_frames > 0) {
        --feedback_frames;
        ++feedback_signature;
    }
}

void MonsterEffects_ClearDiscardFeedback(void)
{
    feedback_frames = 0;
    feedback_text[0] = 0;
    ++feedback_signature;
}

unsigned MonsterEffects_DiscardFeedbackSignature(void)
{
    return feedback_signature;
}

void MonsterEffects_DrawDiscardFeedback(void)
{
    const MemoriesModHost *host = MonsterEffects_Host();
    int width, height, scale, text_width, x, y, panel_height;
    if (!feedback_frames || !host || !host->overlay_size ||
        !host->draw_text || !host->text_width || !host->fill)
        return;
    host->overlay_size(host, &width, &height, &scale);
    if (scale < 1) scale = 1;
    text_width = host->text_width(host, feedback_text, scale);
    x = (width - text_width) / 2;
    if (x < 6 * scale) x = 6 * scale;
    panel_height = 24 * scale;
    y = height - 42 * scale;
    host->fill(host, x - 6 * scale, y - panel_height / 2,
               text_width + 12 * scale, panel_height, 0x080812, 200);
    host->draw_text(host, x, y, feedback_text, 0xFFFFFF, scale);
}
