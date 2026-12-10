#include "monster-effects.h"
#include "game/duel_card_record_lifecycle.h"
#include "effect_state.h"

static u8 *(*original_setup_record)(s32, s32);

static u8 *monster_effects_setup_record(s32 encoded_index, s32 deck_index)
{
    int index = (encoded_index & 0x80) ?
        (encoded_index & 0x7F) + DUEL_CARD_SIDE_RECORD_COUNT : encoded_index;
    int alias = index>=0 && index<30 ? gMonsterEffectsState.control_alias[index] : 0;
    /* Native setup normally treats a small Deck key on side 1 as relative.
     * Its signed encoded-index form keeps the zone but bypasses that addition
     * for a controlled card physically owned by side 0. */
    if(alias && index>=15 && (alias&127)-1<40 && deck_index==(alias&127)-1)
        encoded_index=((index-15)|0x80)-0x10000;
    u8 *result = original_setup_record(encoded_index, deck_index);
    const MonsterEffectDefinition *const *registry;
    size_t count, i;
    if (!MonsterEffects_IsMonsterSlot(index)) return result;
    registry = MonsterEffects_Registry(&count);
    for (i = 0; i < count; ++i)
        if (registry[i]->record_rebuilt) registry[i]->record_rebuilt(index);
    return result;
}

int MonsterEffects_InstallRecordRebuildNotifications(const MemoriesModHost *host)
{
    return host && host->hook && host->hook(host, (void *)Duel_SetupCardRecord,
        (void *)monster_effects_setup_record, (void **)&original_setup_record) && original_setup_record;
}
