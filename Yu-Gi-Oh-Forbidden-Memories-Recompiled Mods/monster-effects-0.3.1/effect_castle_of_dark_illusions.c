#include "monster-effects.h"
#include "game/card_constants.h"
#include "game/duel_card_layout.h"
#include "game/duel_grid.h"

#define CASTLE_OF_DARK_ILLUSIONS_ID 83
#define CASTLE_BONUS 200
#define CASTLE_FOLLOWUP_TURNS 4

typedef struct {
    void *data;
    int active;
    int followup_turns;
} CastleInstance;

static CastleInstance castles[DUEL_CARD_RECORD_COUNT];

static int is_face_up_zombie(int index)
{
    DuelCardRecord *card = &D_801A7AD8[index];
    return MonsterEffects_IsFaceUpMonster(card) &&
           MonsterEffects_CardType(card) == CARD_TYPE_ZOMBIE;
}

static int castle_boost_zombies(int source)
{
    int side, i, boosted = 0;
    MonsterEffects_FieldActivation(source);
    for (side = 0; side < DUEL_SIDE_COUNT; ++side) {
        int row = side ? 20 : 5;
        for (i = 0; i < DUEL_FIELD_ROW_SIZE; ++i) {
            int index = row + i;
            DuelCardRecord *card = &D_801A7AD8[index];
            int modifier;
            if (!is_face_up_zombie(index))
                continue;
            modifier = MonsterEffects_ClampStat(card->stat_modifier +
                                                CASTLE_BONUS);
            card->stat_modifier = (s16)modifier;
            MonsterEffects_FieldActivation(index);
            MonsterEffects_QueueStatChange(index, CASTLE_BONUS);
            ++boosted;
        }
    }
    return boosted;
}

static void castle_scan_row(int row, int enabled)
{
    int i;
    for (i = 0; i < DUEL_FIELD_ROW_SIZE; ++i) {
        int index = row + i;
        DuelCardRecord *card = &D_801A7AD8[index];
        CastleInstance *instance = &castles[index];
        int castle = (card->flags & DUEL_CARD_FLAG_OCCUPIED) &&
            card->card_id == CASTLE_OF_DARK_ILLUSIONS_ID && card->data;
        int face_down = castle && (card->flags & DUEL_CARD_FLAG_FACE_DOWN);

        if (!castle || card->data != instance->data) {
            instance->active = 0;
            instance->followup_turns = 0;
        }
        if (face_down || !enabled) {
            instance->active = 0;
        } else if (!instance->active) {
            const MemoriesModHost *host = MonsterEffects_Host();
            /* The turn bonus is continuous while Castle is face-up. It does
             * not require the separate entry activation. */
            instance->active = 1;
            instance->followup_turns = 0;
            if (host && host->log)
                host->log(host, "Castle face-up in slot %d: turn bonus armed", index);
        }
        instance->data = castle ? card->data : 0;
    }
}

static void castle_update(int enabled)
{
    castle_scan_row(5, enabled);
    castle_scan_row(20, enabled);
}

static void castle_on_entry(MonsterEffectContext *context)
{
    DuelCardRecord *card;
    CastleInstance *instance;
    const MemoriesModHost *host;
    int affected;
    if (!context || context->card_id != CASTLE_OF_DARK_ILLUSIONS_ID ||
        !((context->slot >= 5 && context->slot < 10) ||
          (context->slot >= 20 && context->slot < 25)))
        return;
    card = &D_801A7AD8[context->slot];
    if (!MonsterEffects_IsFaceUpMonster(card) ||
        card->card_id != CASTLE_OF_DARK_ILLUSIONS_ID)
        return;
    instance = &castles[context->slot];
    instance->data = card->data;
    instance->active = 1;
    instance->followup_turns = 0;
    MonsterEffects_ShowActivationCard(CASTLE_OF_DARK_ILLUSIONS_ID);
    affected = castle_boost_zombies(context->slot);
    host = MonsterEffects_Host();
    if (host && host->log)
        host->log(host, "Castle face-up entry activated in slot %d: %d Zombies boosted",
                  context->slot, affected);
}

static void castle_turn_start(int side)
{
    int row, i;
    const MemoriesModHost *host = MonsterEffects_Host();
    if (side < 0 || side >= DUEL_SIDE_COUNT ||
        !MonsterEffects_Enabled("castle_of_dark_illusions"))
        return;
    row = side ? 20 : 5;
    for (i = 0; i < DUEL_FIELD_ROW_SIZE; ++i) {
        int index = row + i;
        CastleInstance *instance = &castles[index];
        DuelCardRecord *card = &D_801A7AD8[index];
        if (!instance->active ||
            instance->followup_turns >= CASTLE_FOLLOWUP_TURNS ||
            !(card->flags & DUEL_CARD_FLAG_OCCUPIED) ||
            (card->flags & DUEL_CARD_FLAG_FACE_DOWN) ||
            card->card_id != CASTLE_OF_DARK_ILLUSIONS_ID ||
            card->data != instance->data)
            continue;
        ++instance->followup_turns;
        {
            int affected = castle_boost_zombies(index);
            if (host && host->log)
                host->log(host,
                          "Castle turn %d/4 in slot %d: %d Zombies boosted",
                          instance->followup_turns, index, affected);
        }
    }
}

static void castle_handler(MonsterEffectContext *context)
{
    if (!context)
        return;
    if (context->trigger == MONSTER_EFFECT_ON_SUMMON)
        castle_on_entry(context);
    else if (context->trigger == MONSTER_EFFECT_ON_TURN_START)
        castle_turn_start(context->side);
}

const MonsterEffectDefinition g_effect_castle_of_dark_illusions = {
    "castle_of_dark_illusions",
    "083 Castle of Dark Illusions",
    CASTLE_OF_DARK_ILLUSIONS_ID,
    MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_SUMMON) |
        MONSTER_EFFECT_TRIGGER_BIT(MONSTER_EFFECT_ON_TURN_START),
    castle_handler,
    castle_update
};
