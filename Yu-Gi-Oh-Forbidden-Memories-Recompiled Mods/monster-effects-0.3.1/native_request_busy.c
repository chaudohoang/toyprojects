#include "monster-effects.h"

/* ACTIVE is a lifetime flag, not exclusive ownership of animation workspace.
 * In API 10 / bb4c362f, persistent Swords (0x15) ignores request->buffer and
 * uses D_80010000+0x2800/+0x2880 (effect_21.c). Keep every other request,
 * including short NONBLOCKING markers, serialized. Do not generalize this
 * exception to all NONBLOCKING effects or to Swords' initial request 0x12. */
int MonsterEffects_NativePresentationBusy(void)
{
    int i;
    for (i = 0; i < DUEL_EFFECT_REQUEST_COUNT; ++i) {
        const DuelEffectRequest *request = &D_800EAD88[i];
        if (!(request->flags & DUEL_EFFECT_REQUEST_FLAG_ACTIVE)) continue;
        if (request->id == 0x15 &&
            (request->flags & DUEL_EFFECT_REQUEST_FLAG_NONBLOCKING) &&
            (request->flags & DUEL_EFFECT_REQUEST_FLAG_INITIALIZED)) continue;
        return 1;
    }
    return 0;
}
