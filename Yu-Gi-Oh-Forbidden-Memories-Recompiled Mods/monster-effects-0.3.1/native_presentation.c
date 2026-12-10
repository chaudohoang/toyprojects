#include "monster-effects.h"
#include "game/duel_effect_request.h"
#include "game/duel_effect_allocate_request.h"
#include "game/sound.h"

/* Short native presentations share a work buffer, even different pool slots.
 * CreateRequest publishes ACTIVE as well as the per-request blocking flag:
 * DuelScene_Update tests both before dispatching the gameplay callback. */
DuelEffectRequest *MonsterEffects_TryNativePresentation(int id, int blocking)
{
    DuelEffectRequest *request;
    if (MonsterEffects_ActivationVisualBusy() || MonsterEffects_NativePresentationBusy())
        return 0;
    request = DuelEffect_CreateRequest(id);
    if (request && !blocking)
        request->flags |= DUEL_EFFECT_REQUEST_FLAG_NONBLOCKING;
    return request;
}

/* Both Puppeteer's recovery and Princess's damage use the game's SAME
 * request/renderer. Variants 0..4 heal; 5..9 are its negative variants. */
DuelEffectRequest *MonsterEffects_TryLifePresentation(int variant)
{
    DuelEffectRequest *request;
    if (variant < 0 || variant >= 10) return 0;
    request = MonsterEffects_TryNativePresentation(5, 1);
    if (!request) return 0;
    request->field_00 = 0xA0;
    request->field_02 = 0x78;
    request->field_1A = (s16)variant;
    SD_SEPlayFull(variant < 5 ? 0x14 : 0x1C);
    return request;
}
