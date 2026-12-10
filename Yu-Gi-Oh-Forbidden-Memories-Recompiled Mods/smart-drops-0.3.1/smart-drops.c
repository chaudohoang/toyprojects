#include "pc/mods/modapi.h"
#include "pc/cards/cards.h"
#include "pc/cards/drops.h"
#include "pc/cards/tables.h"
#include "pc/rng.h"
#include "game/card_constants.h"
#include "game/duel_rewards.h"
#include "game/duel_result_display.h"
#include "game/duel_effect.h"
#include "game/text_staging.h"
#include "game/save_data.h"
#include <stdint.h>
#include <stdio.h>

/* Smart Drops 1.1.1 / jonasfelix92. Targets v0.3.0 API12 on all three ABIs.
 * CardDrops_Roll is port code: intercept its guest reward-slot selector. */
typedef struct {
    int missed;
    int credited;
} RewardState;

static const MemoriesModHost *host;
static RewardState reward;
static void (*original_rank)(void);
static void (*original_award)(int);
static void (*original_show)(int);

static void begin_result(void)
{
    reward.missed = 0;
    reward.credited = 0;
    original_rank();
}

static int copies(int card)
{
    int count = *Cards_ChestSlot(gDuel_awPlayerDeck, card);
    for (int i = 0; i < DECK_SIZE; ++i)
        count += gDuel_awPlayerDeck[i] == card;
    for (int i = 0; i < gCardDrops.count; ++i)
        count += gCardDrops.cards[i] == card;
    return count;
}

/* Roll one eligible card from exactly one of the game's three drop tables.
 * Returns 0 when every weighted card in that table is already at the
 * three-copy limit. The caller decides whether to try a lower-rank table. */
static int choose_from_pool(int pool)
{
    const unsigned short *edited;
    const unsigned short *retail;
    unsigned total = 0, pick;
    int count, id;

    if (pool < 0 || pool > 2) return 0;
    retail = gDuel_awSaPowCardDrops[pool].weights;
    edited = Tables_Pool(TABLES_POOL_POW + pool, retail);
    count = edited ? gCard_nCount : CARD_COUNT;
    for (id = 1; id <= count; ++id) {
        unsigned weight = edited ? edited[id] : retail[id - 1];
        if (weight && copies(id) < DECK_CARD_COPY_LIMIT) total += weight;
    }
    if (!total) return 0;

    /* Each slot stays in this duelist's/rank's weighted drop table. */
    pick = (unsigned)Memories_Rand() % total;
    for (id = 1; id <= count; ++id) {
        unsigned weight = edited ? edited[id] : retail[id - 1];
        if (!weight || copies(id) >= DECK_CARD_COPY_LIMIT) continue;
        if (pick < weight) {
            int card = id <= CARD_COUNT ? Cards_PickVariant(id, CARDS_USE_DROP) : id;
            /* A card-variant mod may replace the base with another id. */
            if (copies(card) < DECK_CARD_COPY_LIMIT) return card;
            /* Never award a fourth copy, even for variants. */
            return 0;
        }
        pick -= weight;
    }
    return 0;
}

static int choose_drop(int pool)
{
    int card;

    /* Retail pools are:
     *   0 = S/A POW
     *   1 = B/C/D
     *   2 = S/A TEC
     * If a high-rank pool is exhausted, prefer a still-missing card from the
     * same duelist's lower B/C/D pool before converting the reward to chips. */
    card = choose_from_pool(pool);
    if (card) return card;

    if (pool != 1) {
        card = choose_from_pool(1);
        if (card) return card;
    }

    ++reward.missed;
    return 0;
}

static void award_card(int card)
{
    /* All extra drops and the SPOILS card arrive here; count the chips once,
     * including when the SPOILS card is zero because the pool is exhausted. */
    if (reward.missed && !reward.credited) {
        SaveDataState *save = (SaveDataState *)gDuel_awPlayerDeck;
        unsigned bonus = (unsigned)reward.missed * 5u;
        reward.credited = 1;
        if (save->starchips >= 999999u - bonus) save->starchips = 999999u;
        else save->starchips += bonus;
    }
    original_award(card);
}

static void show_page(int page)
{
    /* CardDrops_Roll deals the extra cards first. Keep one for the game's
     * SPOILS page if the pool ran out before its final roll. */
    if (page == 0 && D_8009B1E8 && D_8009B1E8->dropped_card_id == 0 &&
        gCardDrops.count > 0) {
        int card = gCardDrops.cards[--gCardDrops.count];
        D_8009B1E8->dropped_card_id = (s16)card;
        gDuel_wSelectedCardID = (s16)card;
        D_801D56A8[0] = card;
    }
    original_show(page);
}

static void draw_bonus(void)
{
    int width, height, scale, box_width, x, y;
    char message[72];
    if (!reward.missed || reward.credited) return;
    host->overlay_size(host, &width, &height, &scale);
    if (width < 200 || height < 120) return;
    snprintf(message, sizeof(message), "%d drop%s converted: +%d StarChips",
             reward.missed, reward.missed == 1 ? "" : "s", reward.missed * 5);
    box_width = host->text_width(host, message, scale) + 20 * scale;
    x = (width - box_width) / 2;
    y = 35 * scale;
    host->fill(host, x, y, box_width, 28 * scale, 0x101018u, 225);
    host->draw_text(host, x + 10 * scale, y + 14 * scale, message, 0xFFD778u, scale);
}

int MemoriesModInit(const MemoriesModHost *from, MemoriesMod *mod)
{
    void *rank, *select, *award, *show;
    if (!from || from->api < 4 || !from->symbol || !from->hook || !from->register_state ||
        !from->overlay_size || !from->fill || !from->draw_text || !from->text_width) return 0;
    host = from;
    rank = host->symbol(host, "Duel_CalcRankScore");
    select = host->symbol(host, "Duel_SelectCardDrop");
    award = host->symbol(host, "Duel_AwardCard");
    show = host->symbol(host, "Duel_ShowResultPage");
    if (!rank || !select || !award || !show) return 0;
    if (!host->hook(host, rank, (void *)begin_result, (void **)&original_rank)) return 0;
    if (!host->hook(host, select, (void *)choose_drop, 0)) return 0;
    if (!host->hook(host, award, (void *)award_card, (void **)&original_award)) return 0;
    if (!host->hook(host, show, (void *)show_page, (void **)&original_show)) return 0;
    if (!host->register_state(host, &reward, sizeof(reward), 1u)) return 0;
    mod->api = MEMORIES_MOD_API;
    mod->name = "Smart Drops + StarChips";
    mod->overlay = draw_bonus;
    return 1;
}

