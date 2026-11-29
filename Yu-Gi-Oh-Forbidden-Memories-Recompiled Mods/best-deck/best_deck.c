/* Best Deck: inside the Build Deck screen, L2+R2 builds the 40-card deck,
 * from the cards the player owns, whose 5-card hands put down the strongest
 * monster on average, using the game's own CardRules_Fusion,
 * CardRules_Equip and Tables_EquipBoost (the Fusion helper's rules, so
 * card/table mods count).
 *
 * A sample is one opening hand of 5. Its score is the best play: a monster
 * alone, or a fusion chain of hand cards, plus equips left in the hand --
 * at most "max_cards" (2-5) cards in all, materials and equips alike (ties:
 * the play using fewer cards). Playing onto a monster already on the field
 * (v2.0's second turn) is not modelled: nobody waits for it, and leaving it
 * out halves the work.
 *
 * The search: simulated annealing over deck slots on 1500 samples, resampled
 * every 1.5 s so it cannot overfit one sample, ~12 ms a frame; the result is
 * scored on 20000 fresh samples against the old deck. The player confirms
 * with Cross (Circle cancels), and the deck is changed inside the screen with
 * the game's own add/remove calls, so the lists, counts and the save on exit
 * all follow. L1+R1 then puts the old deck back while the deck is untouched. */
#include "pc/mods/modapi.h"
#include "game/build_deck_transition_state.h"
#include "game/build_deck_card_counts.h"
#include "game/card_list_sort.h"
#include "game/build_deck_pane_input.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* ---- game / port names, bound by the loader ---- */
extern int gCard_nCount;                 /* cards this run, disc + mods */
extern int gDuel_adwCardStats[];         /* packed stats, [id - 1] */
extern volatile unsigned short gInput_wPad1Held, gInput_wPad1Pressed;
int Cards_Valid(int id);
int Cards_ExodiaPiece(int id);
int Cards_NameUtf8(int id, char *out, size_t size);
int CardRules_Fusion(int a, int b);
int CardRules_Equip(int equipment, int monster);
void Tables_EquipBoost(int equip, int monster, int *attack, int *defense);
void FusionHelper_GetViewport(int *x, int *y, int *w, int *h);

#define DECK 40
#define HAND 5
#define SAMPLE HAND        /* a sample is one opening hand of 5 */
#define N_HANDS 1500
#define FINAL_HANDS 20000
#define TYPE_EQUIP 23
#define FRAME_BUDGET_US 12000
#define RESAMPLE_US 1500000
#define GOOD_ATK 3000
#define CHEST_MAX 250       /* CARD_CHEST_QUANTITY_MAX: Build Deck's return does nothing past it */

#define PAD_L2 0x1
#define PAD_R2 0x2
#define PAD_L1 0x4
#define PAD_R1 0x8
#define PAD_TRIANGLE 0x10
#define PAD_CIRCLE 0x20
#define PAD_CROSS 0x40
#define PAD_SQUARE 0x80

static const MemoriesModHost *host;

/* ---- settings, read when a job starts ---- */
static int opt_cards = 5, opt_equips = 1, opt_seconds = 10, opt_keep = 0;
/* The three priorities of a hand's play: its ATK; reaching opt_target ATK
 * (worth opt_bonus more, so the deck reaches it in as many hands as it can);
 * and few cards (opt_penalty off for each card past the first). */
static int opt_target = 3000, opt_bonus = 1000, opt_penalty = 150;
static int atk_cap = 9999;

/* ---- tiny RNG (the game's own rand stays untouched) ---- */
static unsigned rng = 2463534242u;
static unsigned rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static double rnd01(void) { return (rnd() >> 8) * (1.0 / 16777216.0); }

/* ---- card helpers ---- */
static unsigned stats(int id) { return (unsigned)gDuel_adwCardStats[id - 1]; }
static int type_of(int id) { return (int)(stats(id) >> 26 & 31); }
static int is_monster(int id) { return id > 0 && type_of(id) < 20; }
static int attack_of(int id) { return (int)(stats(id) & 0x1FF) * 10; }

/* ---- cache of fusion / equip answers by card id ---- */
#define HBITS 18
#define HSIZE (1u << HBITS)
static unsigned *hkeys;
static short *hvals;
static unsigned hcount;

static int cached(unsigned key, int kind_equip, int a, int b)
{
    unsigned i = (key * 2654435761u) >> (32 - HBITS);
    int value;
    for (;;) {
        if (hkeys[i] == key) return hvals[i];
        if (!hkeys[i]) break;
        i = (i + 1) & (HSIZE - 1);
    }
    if (kind_equip) {
        int attack = 0, defense = 0;
        value = 0;
        if (CardRules_Equip(a, b)) {
            Tables_EquipBoost(a, b, &attack, &defense);
            value = attack;
        }
    } else {
        value = CardRules_Fusion(a, b);
    }
    if (hcount > HSIZE / 10 * 7) { /* a cache: start over rather than grow */
        memset(hkeys, 0, HSIZE * sizeof *hkeys);
        hcount = 0;
        i = (key * 2654435761u) >> (32 - HBITS);
    }
    while (hkeys[i]) i = (i + 1) & (HSIZE - 1);
    hkeys[i] = key;
    hvals[i] = (short)value;
    hcount++;
    return value;
}
static int fuse_ids(int a, int b) { return cached(0x40000000u | (unsigned)a << 15 | (unsigned)b, 0, a, b); }
static int equip_bonus(int e, int m) { return cached(0xC0000000u | (unsigned)e << 15 | (unsigned)m, 1, e, m); }

/* ---- the pool: every card owned, with how many copies a deck may hold ---- */
static int P;
static int *pool_id;
static short *pool_of;      /* card id -> pool index, -1 */
static unsigned char *avail, *cnt, *p_mon, *p_equip;
static short *fpp;          /* pool x pool fusion results, -1 not asked yet; NULL: use the cache */

static int fuse_pool(int i, int j)
{
    short *c;
    if (!fpp) return fuse_ids(pool_id[i], pool_id[j]);
    c = &fpp[i * P + j];
    if (*c < 0) *c = (short)CardRules_Fusion(pool_id[i], pool_id[j]);
    return *c;
}

/* ---- the best play of one hand ---- */
typedef struct { int value, id, used, cards, util; } Play;
static int e_pi[HAND], e_id[HAND], e_emask;
static Play e_best;

static int bits(int m) { int n = 0; while (m) { n += m & 1; m >>= 1; } return n; }

/* What a play of `cards` cards reaching `atk` is worth: the three priorities. */
static int utility(int atk, int cards)
{
    int u = atk - opt_penalty * (cards - 1);
    if (opt_target > 0 && atk >= opt_target) u += opt_bonus;
    return u;
}

/* Monster `m` made from the hand cards in `used`, with some of the equips
 * left in the hand that take it: biggest bonuses first, as many as are worth
 * their card (each one costs opt_penalty) and as the card limit allows.
 * Every card of the play counts towards opt_cards: materials and equips. */
static void consider(int m, int used)
{
    int free_ = e_emask & ~used, base = bits(used), room = opt_cards - base, bonus[HAND], slot[HAND], n = 0;
    int k, j, add = 0, eq = 0, v, u, best_u, best_v, best_eq, best_cards;
    if (!is_monster(m) || room < 0) return;
    if (free_ && room > 0)
        for (k = 0; k < HAND; k++)
            if (free_ >> k & 1) {
                int b = equip_bonus(e_id[k], m);
                if (b > 0) { bonus[n] = b; slot[n++] = k; }
            }
    for (j = 0; j < n; j++) {           /* biggest bonus first */
        int top = j;
        for (k = j + 1; k < n; k++) if (bonus[k] > bonus[top]) top = k;
        k = bonus[j]; bonus[j] = bonus[top]; bonus[top] = k;
        k = slot[j]; slot[j] = slot[top]; slot[top] = k;
    }
    v = attack_of(m);
    if (v > atk_cap) v = atk_cap;
    best_v = v; best_eq = 0; best_cards = base; best_u = utility(v, base);
    for (j = 0; j < n && j < room; j++) {  /* the best number of equips */
        add += bonus[j];
        eq |= 1 << slot[j];
        v = attack_of(m) + add;
        if (v > atk_cap) v = atk_cap;
        u = utility(v, base + j + 1);
        if (u > best_u || (u == best_u && v > best_v)) { best_u = u; best_v = v; best_eq = eq; best_cards = base + j + 1; }
    }
    if (!e_best.id || best_u > e_best.util || (best_u == e_best.util && best_v > e_best.value) ||
        (best_u == e_best.util && best_v == e_best.value && best_cards < e_best.cards)) {
        e_best.util = best_u; e_best.value = best_v; e_best.id = m;
        e_best.used = used | best_eq; e_best.cards = best_cards;
    }
}

/* `made` is what the hand cards in `used` (`depth` of them) fused into. A
 * chain whose step fails is the same as one starting after it, so only clean
 * chains are walked; a fusion is a new monster, so equips go on last. */
static void chain(int made, int used, int depth)
{
    int t;
    for (t = 0; t < HAND; t++) {
        int r;
        if ((used >> t & 1) || e_pi[t] < 0) continue;
        r = fuse_ids(made, e_id[t]);
        if (!r) continue;
        consider(r, used | 1 << t);
        if (depth + 1 < opt_cards) chain(r, used | 1 << t, depth + 1);
    }
}

static void set_hand(const short *hand)
{
    int k;
    e_emask = 0;
    for (k = 0; k < HAND; k++) {
        e_pi[k] = hand[k];
        e_id[k] = hand[k] >= 0 ? pool_id[hand[k]] : 0;
        if (hand[k] >= 0 && opt_equips && p_equip[hand[k]]) e_emask |= 1 << k;
    }
}

/* The hand set by set_hand: a monster alone, or a fusion chain of up to
 * opt_cards hand cards, then equips. */
static Play best_play(void)
{
    int i, j;
    memset(&e_best, 0, sizeof e_best);
    for (i = 0; i < HAND; i++)
        if (e_pi[i] >= 0 && p_mon[e_pi[i]]) consider(e_id[i], 1 << i);
    for (i = 0; i < HAND; i++) {
        if (e_pi[i] < 0) continue;
        for (j = 0; j < HAND; j++) {
            int r;
            if (j == i || e_pi[j] < 0) continue;
            r = fuse_pool(e_pi[i], e_pi[j]); /* the first step, from the dense table */
            if (!r) continue;
            consider(r, 1 << i | 1 << j);
            if (opt_cards > 2) chain(r, 1 << i | 1 << j, 2);
        }
    }
    return e_best;
}

/* ---- the deck being searched (pool indices, -1 empty) and the samples ---- */
static short deck[DECK], deck_old[DECK];
static unsigned char locked[DECK];
static int movable[DECK], n_movable;
static unsigned char hands[N_HANDS][SAMPLE];
static short slot_list[DECK][N_HANDS];
static int slot_n[DECK];
static int hv[N_HANDS], tmpv[N_HANDS];
static long long total;

typedef struct { int score, id, atk, cards; } Turns;

/* One opening hand (5 deck slots) with the deck as it is. */
static Turns eval_sample(const unsigned char *s)
{
    short hand[HAND];
    Turns out;
    Play p;
    int k;
    for (k = 0; k < HAND; k++) hand[k] = deck[s[k]];
    set_hand(hand);
    p = best_play();
    out.score = p.util;
    out.id = p.id;
    out.atk = p.value;
    out.cards = p.cards;
    return out;
}

static int eval_slots(const unsigned char *s) { return eval_sample(s).score; }

static void random_sample(unsigned char *s)
{
    int k, m;
    for (k = 0; k < SAMPLE; k++) {
        unsigned char v;
        do {
            v = (unsigned char)(rnd() % DECK);
            for (m = 0; m < k && s[m] != v; m++) {}
        } while (m < k);
        s[k] = v;
    }
}

static void resample(void)
{
    int h, k;
    memset(slot_n, 0, sizeof slot_n);
    total = 0;
    for (h = 0; h < N_HANDS; h++) {
        random_sample(hands[h]);
        for (k = 0; k < SAMPLE; k++) slot_list[hands[h][k]][slot_n[hands[h][k]]++] = (short)h;
        hv[h] = eval_slots(hands[h]);
        total += hv[h];
    }
}

/* ---- the job ---- */
enum { ST_IDLE, ST_RUN, ST_SHOW };
static int state;
static uint64_t t_start, t_end, t_resample, t_shown, seen_us;
static long iterations, accepted;
static double temp0 = 15.0, temp1 = 0.2;
static BuildDeckTransitionState *job_ws;      /* the Build Deck pane the job is for */
static unsigned short snapshot[DECK];         /* its deck when the job started */
static unsigned short proposal[DECK];         /* the deck found, waiting for Cross */
static int proposal_better;
static unsigned short undo_deck[DECK], undo_applied[DECK];
static int undo_ok;

#define LINES 16
static char lines[LINES][112];
static unsigned colors[LINES];
static int n_lines;
static unsigned view_version;

/* Page 2 of the result panel (Triangle): what leaves and what joins the
 * deck, two columns; row 0 is the title, row 1 the column heads. */
#define DIFF_ROWS 28
static char diff_a[DIFF_ROWS][80], diff_b[DIFF_ROWS][80];
static unsigned diff_ca[DIFF_ROWS], diff_cb[DIFF_ROWS];
static int n_diff, page;

static void say_clear(void) { n_lines = 0; n_diff = 0; page = 0; view_version++; }
static void say(unsigned rgb, const char *fmt, ...)
{
    va_list ap;
    if (n_lines >= LINES) return;
    va_start(ap, fmt);
    vsnprintf(lines[n_lines], sizeof lines[0], fmt, ap);
    va_end(ap);
    colors[n_lines++] = rgb;
    view_version++;
}

static void show(void)
{
    state = ST_SHOW;
    t_shown = host->now_us(host);
}

static void free_job(void)
{
    free(pool_id); free(pool_of); free(avail); free(cnt); free(p_mon); free(p_equip); free(fpp);
    free(hkeys); free(hvals);
    pool_id = NULL; pool_of = NULL; avail = cnt = p_mon = p_equip = NULL; fpp = NULL;
    hkeys = NULL; hvals = NULL; hcount = 0; P = 0;
}

static void fail(const char *a, const char *b)
{
    free_job();
    proposal_better = 0;
    say_clear();
    say(0xf0c060, "BEST DECK");
    say(0xe8867c, "%s", a);
    if (b) say(0xc4ccd2, "%s", b);
    say(0x8090a0, "(X or O to close)");
    show();
}

/* Vietnamese / Latin-1 letters to plain ASCII: draw_text is ASCII only, and
 * the translation mods give card names in UTF-8. */
static char fold(unsigned cp)
{
    static const char latin1[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
    if (cp < 0x80) return (char)cp;
    if (cp >= 0xC0 && cp <= 0xFF) return latin1[cp - 0xC0];
    switch (cp) {
    case 0x102: return 'A'; case 0x103: return 'a'; case 0x110: return 'D'; case 0x111: return 'd';
    case 0x128: return 'I'; case 0x129: return 'i'; case 0x168: return 'U'; case 0x169: return 'u';
    case 0x1A0: return 'O'; case 0x1A1: return 'o'; case 0x1AF: return 'U'; case 0x1B0: return 'u';
    }
    if (cp >= 0x1EA0 && cp <= 0x1EF9) {
        char base = cp <= 0x1EB7 ? 'A' : cp <= 0x1EC7 ? 'E' : cp <= 0x1ECB ? 'I' :
                    cp <= 0x1EE3 ? 'O' : cp <= 0x1EF1 ? 'U' : 'Y';
        return (cp & 1) ? (char)(base + 32) : base;
    }
    if (cp == 0x2019 || cp == 0x2018) return '\'';
    if (cp == 0x2013 || cp == 0x2014) return '-';
    return '?';
}

static void card_name(int id, char *out, int size)
{
    char raw[256];
    const unsigned char *s = (const unsigned char *)raw;
    int n = 0;
    raw[0] = 0;
    if (!Cards_NameUtf8(id, raw, sizeof raw) || !raw[0]) snprintf(raw, sizeof raw, "Card %d", id);
    while (*s && n < size - 1) {
        unsigned cp = *s++;
        if (cp >= 0xF0) { cp = (cp & 7) << 18 | (s[0] & 63u) << 12 | (s[1] & 63u) << 6 | (s[2] & 63u); s += 3; }
        else if (cp >= 0xE0) { cp = (cp & 15) << 12 | (s[0] & 63u) << 6 | (s[1] & 63u); s += 2; }
        else if (cp >= 0xC0) { cp = (cp & 31) << 6 | (s[0] & 63u); s += 1; }
        out[n++] = fold(cp);
    }
    out[n] = 0;
}

/* ---- the Build Deck workspace ---- */
static int ws_deck(const BuildDeckTransitionState *w, unsigned short *out)
{
    int k, n = 0;
    for (k = 0; k < DECK; k++) {
        const CardEntry *e = &w->lists[1].entries[k];
        out[k] = e->flags ? e->id : 0;
        n += out[k] != 0;
    }
    return n;
}

static int same_cards(const unsigned short *a, const unsigned short *b)
{
    unsigned short x[DECK], y[DECK];
    int i, j;
    memcpy(x, a, sizeof x);
    memcpy(y, b, sizeof y);
    for (i = 0; i < DECK; i++) {
        if (!x[i]) continue;
        for (j = 0; j < DECK && y[j] != x[i]; j++) {}
        if (j == DECK) return 0;
        y[j] = 0;
    }
    for (j = 0; j < DECK; j++) if (y[j]) return 0;
    return 1;
}

/* Swaps the pane's deck for `nd` as the player would by hand: every card out
 * of the deck back to the chest, then each new one in (Build Deck's own
 * remove and add sequences), so the lists, counts and the save on exit
 * follow. Refuses, changing nothing, when the chest lacks or cannot hold. */
static int apply_ws(BuildDeckTransitionState *w, const unsigned short *nd, char *err, size_t size)
{
    unsigned short cur[DECK];
    int i, j, guard, n = gCard_nCount;
    ws_deck(w, cur);
    for (i = 0; i < DECK; i++) {
        int id = cur[i] ? cur[i] : nd[i], delta = 0;
        if (!id || id > n) continue;
        for (j = 0; j < DECK; j++) delta += (cur[j] == id) - (nd[j] == id);
        if (w->chest_card_quantities[id] + delta < 0 || w->chest_card_quantities[id] + delta > CHEST_MAX) {
            char name[64];
            card_name(id, name, sizeof name);
            snprintf(err, size, w->chest_card_quantities[id] + delta < 0 ? "Not enough %s in the chest" : "Chest full: %s", name);
            return 0;
        }
    }
    for (guard = 0; guard < DECK; guard++) {
        int id = 0;
        for (j = 0; j < DECK; j++)
            if (w->lists[1].entries[j].flags && w->lists[1].entries[j].id) {
                id = w->lists[1].entries[j].id;
                w->lists[1].entries[j].flags = 0;
                break;
            }
        if (!id) break;
        func_80032C48(&w->lists[1]);
        func_8003201C(w);
        BuildDeck_ReturnCardToChest(w, id);
    }
    for (i = 0; i < DECK; i++) {
        if (!nd[i]) continue;
        BuildDeck_AddCard((s32)(intptr_t)w, nd[i]);
        BuildDeck_TakeCardFromChest(w, nd[i]);
    }
    func_8003201C(w);
    func_80032C48(&w->lists[0]);
    BuildDeck_RefreshCountDisplay(w);
    return 1;
}

static int by_strength(const void *a, const void *b)
{
    int x = *(const unsigned short *)a, y = *(const unsigned short *)b, sx, sy;
    if (!x || !y) return !x - !y;
    sx = is_monster(x) ? attack_of(x) : -1 - type_of(x);
    sy = is_monster(y) ? attack_of(y) : -1 - type_of(y);
    return sx != sy ? sy - sx : x - y;
}

/* Fills empty slots of `d` with the strongest monsters still free. */
static void fill_greedy(short *d, unsigned char *use)
{
    int s, i;
    for (s = 0; s < DECK; s++) {
        int best = -1;
        if (d[s] >= 0) continue;
        for (i = 0; i < P; i++)
            if (use[i] < avail[i] && p_mon[i] && (best < 0 || attack_of(pool_id[i]) > attack_of(pool_id[best]))) best = i;
        if (best < 0)
            for (i = 0; i < P; i++) if (use[i] < avail[i]) { best = i; break; }
        if (best < 0) return;
        d[s] = (short)best;
        use[best]++;
    }
}

static int keep_order(const void *a, const void *b)
{
    return (int)(*(const unsigned *)b >> 8) - (int)(*(const unsigned *)a >> 8);
}

static void start_job(BuildDeckTransitionState *w)
{
    int n = gCard_nCount, id, i, s, owned_total = 0, copies = 3;
    long sum_old, sum_greedy;
    short greedy[DECK];
    unsigned char *use, *in_deck;

    free_job();
    say_clear();
    opt_seconds = host->setting(host, "seconds", 10);
    if (opt_seconds < 2) opt_seconds = 2;
    if (opt_seconds > 120) opt_seconds = 120;
    /* every card of one play, materials and equips: 2 to 5 (a hand is 5) */
    opt_cards = host->setting(host, "max_cards", 5);
    if (opt_cards < 2) opt_cards = 2;
    if (opt_cards > HAND) opt_cards = HAND;
    opt_equips = host->setting(host, "equips", 1) != 0;
    opt_target = host->setting(host, "target_atk", 3000);
    opt_bonus = host->setting(host, "target_bonus", 1000);
    opt_penalty = host->setting(host, "card_penalty", 150);
    if (opt_target < 0) opt_target = 0;
    if (opt_bonus < 0) opt_bonus = 0;
    if (opt_penalty < 0) opt_penalty = 0;
    opt_keep = host->setting(host, "keep_spells", 0);
    if (host->api >= 8) {
        long l = host->limit(host, "attack");
        atk_cap = l > 0 ? (int)l : 9999;
        l = host->limit(host, "deck_copies");
        if (l > 0 && l < 100) copies = (int)l;
    }
    rng ^= (unsigned)host->now_us(host) | 1u;
    job_ws = w;
    ws_deck(w, snapshot);

    pool_id = malloc(sizeof *pool_id * (size_t)(n + 1));
    pool_of = malloc(sizeof *pool_of * (size_t)(n + 1));
    avail = calloc((size_t)n + 1, 1); cnt = calloc((size_t)n + 1, 1);
    p_mon = calloc((size_t)n + 1, 1); p_equip = calloc((size_t)n + 1, 1);
    hkeys = calloc(HSIZE, sizeof *hkeys); hvals = malloc(HSIZE * sizeof *hvals);
    in_deck = calloc((size_t)n + 1, 1);
    if (!pool_id || !pool_of || !avail || !cnt || !p_mon || !p_equip || !hkeys || !hvals || !in_deck) {
        free(in_deck);
        fail("Out of memory", NULL);
        return;
    }
    for (id = 0; id <= n; id++) pool_of[id] = -1;
    for (i = 0; i < DECK; i++) if (snapshot[i] && snapshot[i] <= n) in_deck[snapshot[i]]++;
    P = 0;
    for (id = 1; id <= n; id++) {
        int owned, lim;
        if (!Cards_Valid(id)) continue;
        owned = w->chest_card_quantities[id] + in_deck[id];
        if (!owned) continue;
        lim = Cards_ExodiaPiece(id) ? 1 : copies;
        if (owned < lim) lim = owned;
        if (in_deck[id] > lim) lim = in_deck[id]; /* never less than the deck already holds */
        pool_of[id] = (short)P;
        pool_id[P] = id;
        avail[P] = (unsigned char)lim;
        p_mon[P] = (unsigned char)is_monster(id);
        p_equip[P] = (unsigned char)(type_of(id) == TYPE_EQUIP);
        owned_total += lim;
        P++;
    }
    free(in_deck);
    if (owned_total < DECK) {
        fail("Not enough cards for a 40-card deck", "Get more cards into the chest and try again.");
        return;
    }
    if ((size_t)P * (size_t)P <= 2500000u) {
        fpp = malloc(sizeof *fpp * (size_t)P * (size_t)P);
        if (fpp) memset(fpp, 0xFF, sizeof *fpp * (size_t)P * (size_t)P);
    }

    for (s = 0; s < DECK; s++) {
        deck_old[s] = snapshot[s] && snapshot[s] <= n ? pool_of[snapshot[s]] : -1;
        deck[s] = deck_old[s];
        locked[s] = 0;
    }
    /* Keep the non-equip spells/traps the player asked to keep: most copies first. */
    if (opt_keep > 0) {
        unsigned order[DECK];
        int m = 0, kept = 0;
        for (s = 0; s < DECK; s++) {
            int c = 0, t;
            if (deck[s] < 0 || p_mon[deck[s]] || p_equip[deck[s]]) continue;
            for (t = 0; t < DECK; t++) c += deck[t] == deck[s];
            order[m++] = (unsigned)c << 8 | (unsigned)s;
        }
        qsort(order, (size_t)m, sizeof *order, keep_order);
        for (i = 0; i < m && kept < opt_keep; i++, kept++) locked[order[i] & 0xFF] = 1;
    }
    use = calloc((size_t)P, 1);
    if (!use) { fail("Het bo nho", NULL); return; }
    for (s = 0; s < DECK; s++) if (deck[s] >= 0) use[deck[s]]++;
    fill_greedy(deck, use);
    /* A second start: the locked cards, then the strongest monsters. */
    memset(use, 0, (size_t)P);
    for (s = 0; s < DECK; s++) {
        greedy[s] = locked[s] ? deck_old[s] : -1;
        if (greedy[s] >= 0) use[greedy[s]]++;
    }
    fill_greedy(greedy, use);
    free(use);

    resample();
    sum_old = (long)total;
    {
        short keep[DECK];
        memcpy(keep, deck, sizeof keep);
        memcpy(deck, greedy, sizeof deck);
        resample();
        sum_greedy = (long)total;
        if (sum_greedy <= sum_old) { memcpy(deck, keep, sizeof deck); resample(); }
    }
    memset(cnt, 0, (size_t)P);
    n_movable = 0;
    for (s = 0; s < DECK; s++) {
        if (deck[s] >= 0) cnt[deck[s]]++;
        if (!locked[s]) movable[n_movable++] = s;
    }
    iterations = accepted = 0;
    t_start = host->now_us(host);
    t_end = t_start + (uint64_t)opt_seconds * 1000000u;
    t_resample = t_start + RESAMPLE_US;
    state = ST_RUN;
    if (host->log_enabled(host))
        host->log(host, "best-deck: %d cards owned (%d distinct), %d movable slots, start %.0f",
                  owned_total, P, n_movable, (double)total / N_HANDS);
}

static void step(double temperature)
{
    int s, c = -1, old, tries, q;
    long sum = 0;
    if (!n_movable) return;
    s = movable[rnd() % (unsigned)n_movable];
    old = deck[s];
    for (tries = 0; tries < 40; tries++) {
        int t = (int)(rnd() % (unsigned)P);
        if (t != old && cnt[t] < avail[t]) { c = t; break; }
    }
    if (c < 0) return;
    deck[s] = (short)c;
    for (q = 0; q < slot_n[s]; q++) {
        int h = slot_list[s][q];
        tmpv[q] = eval_slots(hands[h]);
        sum += tmpv[q] - hv[h];
    }
    iterations++;
    {
        double d = (double)sum / N_HANDS;
        if (d >= 0 || (temperature > 0 && rnd01() < exp(d / temperature))) {
            if (old >= 0) cnt[old]--;
            cnt[c]++;
            for (q = 0; q < slot_n[s]; q++) hv[slot_list[s][q]] = tmpv[q];
            total += sum;
            accepted++;
            return;
        }
    }
    deck[s] = (short)old;
}

/* ---- what changes between two decks ---- */
typedef struct { int id, n; } Change;
static int strength(int id) { return is_monster(id) ? attack_of(id) : -1 - type_of(id); }
static int change_order(const void *a, const void *b)
{
    const Change *x = a, *y = b;
    int sx = strength(x->id), sy = strength(y->id);
    return sx != sy ? sy - sx : x->id - y->id;
}

/* Card by card, what `from` has more of (removed) and `to` has more of
 * (added), strongest first; returns the cards each side moves. */
static void deck_changes(const unsigned short *from, const unsigned short *to,
                         Change *removed, int *n_removed, int *cards_removed,
                         Change *added, int *n_added, int *cards_added)
{
    int i, j, seen_n = 0;
    unsigned short seen[2 * DECK];
    *n_removed = *n_added = *cards_removed = *cards_added = 0;
    for (i = 0; i < 2 * DECK; i++) {
        int id = i < DECK ? from[i] : to[i - DECK], a = 0, b = 0;
        if (!id) continue;
        for (j = 0; j < seen_n && seen[j] != id; j++) {}
        if (j < seen_n) continue;
        seen[seen_n++] = (unsigned short)id;
        for (j = 0; j < DECK; j++) { a += from[j] == id; b += to[j] == id; }
        if (a > b) { removed[*n_removed].id = id; removed[(*n_removed)++].n = a - b; *cards_removed += a - b; }
        if (b > a) { added[*n_added].id = id; added[(*n_added)++].n = b - a; *cards_added += b - a; }
    }
    qsort(removed, (size_t)*n_removed, sizeof *removed, change_order);
    qsort(added, (size_t)*n_added, sizeof *added, change_order);
}

static void change_text(char *out, size_t size, const Change *c, const char *sign)
{
    char name[40];
    card_name(c->id, name, 28);
    if (is_monster(c->id)) snprintf(out, size, "%s%dx %s  %d", sign, c->n, name, attack_of(c->id));
    else snprintf(out, size, "%s%dx %s  (spell/trap)", sign, c->n, name);
}

#define FOOTER_1 "X: apply    O: cancel    /\\ (Triangle): see what changes"
#define FOOTER_2 "/\\ (Triangle): back to the result    X: apply    O: cancel"

/* Page 2: snapshot -> proposal. */
static void build_diff(void)
{
    Change rem[DECK], add[DECK];
    int nr, na, cr, ca, i, rows, room = DIFF_ROWS - 3;
    deck_changes(snapshot, proposal, rem, &nr, &cr, add, &na, &ca);
    n_diff = 0;
    snprintf(diff_a[n_diff], sizeof diff_a[0], "Changes from your current deck: %d cards out, %d cards in", cr, ca);
    diff_b[n_diff][0] = 0; diff_ca[n_diff] = 0xf0c060; diff_cb[n_diff++] = 0;
    snprintf(diff_a[n_diff], sizeof diff_a[0], "OUT (%d)", cr);
    snprintf(diff_b[n_diff], sizeof diff_b[0], "IN (%d)", ca);
    diff_ca[n_diff] = 0xe8867c; diff_cb[n_diff++] = 0x8fd6a0;
    rows = nr > na ? nr : na;
    for (i = 0; i < rows && i < room; i++) {
        diff_a[n_diff][0] = diff_b[n_diff][0] = 0;
        if (i == room - 1 && rows > room) {
            snprintf(diff_a[n_diff], sizeof diff_a[0], "... and %d more (see last-change.txt)", rows - i);
        } else {
            if (i < nr) change_text(diff_a[n_diff], sizeof diff_a[0], &rem[i], "- ");
            if (i < na) change_text(diff_b[n_diff], sizeof diff_b[0], &add[i], "+ ");
        }
        diff_ca[n_diff] = 0xe0b0a8; diff_cb[n_diff++] = 0xb8e0c0;
    }
    snprintf(diff_a[n_diff], sizeof diff_a[0], FOOTER_2);
    diff_b[n_diff][0] = 0; diff_ca[n_diff] = 0x8fd6a0; diff_cb[n_diff++] = 0;
}

/* The mod SDK's stdio has fwrite but no fprintf. */
static void put(FILE *f, const char *fmt, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    fwrite(buf, 1, strlen(buf), f);
}

/* mod-data/best-deck/last-change.txt: the change and both decks in full. */
static void write_change_log(const unsigned short *from, const unsigned short *to)
{
    static const unsigned short none[DECK];
    Change rem[DECK], add[DECK];
    int nr, na, cr, ca, i, side;
    char text[96];
    FILE *f = host->open_data(host, "last-change.txt", "w");
    if (!f) return;
    deck_changes(from, to, rem, &nr, &cr, add, &na, &ca);
    put(f, "BEST DECK - last applied change\n\nOut, %d cards:\n", cr);
    for (i = 0; i < nr; i++) { change_text(text, sizeof text, &rem[i], "  - "); put(f, "%s\n", text); }
    put(f, "\nIn, %d cards:\n", ca);
    for (i = 0; i < na; i++) { change_text(text, sizeof text, &add[i], "  + "); put(f, "%s\n", text); }
    for (side = 0; side < 2; side++) {
        deck_changes(none, side ? to : from, rem, &nr, &cr, add, &na, &ca);
        put(f, "\n%s (%d cards):\n", side ? "New deck" : "Old deck", ca);
        for (i = 0; i < na; i++) { change_text(text, sizeof text, &add[i], "  "); put(f, "%s\n", text); }
    }
    fclose(f);
}

typedef struct { int id, count; long sum; } Tally; /* sum: the ATK it reached on the field, equips included */
static int by_count(const void *a, const void *b) { return ((const Tally *)b)->count - ((const Tally *)a)->count; }

static void tally_add(Tally *tally, int *n_tally, int id, int value)
{
    int k;
    if (!id) return;
    for (k = 0; k < *n_tally && tally[k].id != id; k++) {}
    if (k < *n_tally) { tally[k].count++; tally[k].sum += value; }
    else if (*n_tally < 64) { tally[*n_tally].id = id; tally[*n_tally].sum = value; tally[(*n_tally)++].count = 1; }
}

static void finish(void)
{
    static unsigned char smp[SAMPLE];
    short best[DECK];
    long long sum_new = 0, sum_old = 0, atk_new = 0, atk_old = 0, cards_new = 0, cards_old = 0;
    int good_new = 0, good_old = 0, i, k, n_tally = 0, plays = 0, s, mark = opt_target > 0 ? opt_target : GOOD_ATK;
    Tally tally[64];

    memcpy(best, deck, sizeof best);
    for (i = 0; i < FINAL_HANDS; i++) {
        Turns t;
        random_sample(smp);
        memcpy(deck, best, sizeof deck);
        t = eval_sample(smp);
        sum_new += t.score; atk_new += t.atk; cards_new += t.cards;
        good_new += t.atk >= mark;
        tally_add(tally, &n_tally, t.id, t.atk);
        plays++;
        memcpy(deck, deck_old, sizeof deck);
        t = eval_sample(smp);
        sum_old += t.score; atk_old += t.atk; cards_old += t.cards;
        good_old += t.atk >= mark;
    }
    memcpy(deck, best, sizeof deck);
    if (host->log_enabled(host))
        host->log(host, "best-deck: %ld tries, %ld kept; score %.1f -> %.1f, atk %.1f -> %.1f",
                  iterations, accepted, (double)sum_old / FINAL_HANDS, (double)sum_new / FINAL_HANDS,
                  (double)atk_old / FINAL_HANDS, (double)atk_new / FINAL_HANDS);

    for (s = 0; s < DECK; s++) proposal[s] = (unsigned short)(deck[s] >= 0 ? pool_id[deck[s]] : 0);
    qsort(proposal, DECK, sizeof *proposal, by_strength);
    proposal_better = sum_new > sum_old;
    say_clear();
    if (!proposal_better) {
        say(0xf0c060, "BEST DECK");
        say(0x8fd6a0, "Your current deck is already the best one found!");
        say(0xf2f6f8, "Avg ATK %d, hands >= %d: %d%%, avg %d.%d cards per combo", (int)(atk_old / FINAL_HANDS), mark,
            good_old * 100 / FINAL_HANDS, (int)(cards_old * 10 / FINAL_HANDS) / 10, (int)(cards_old * 10 / FINAL_HANDS) % 10);
        say(0x8090a0, "(X hoac O de dong)");
        free_job();
        show();
        return;
    }
    say(0xf0c060, "BEST DECK - new deck found");
    say(0xf2f6f8, "Score (ATK + target bonus - card penalty):  %d  ->  %d",
        (int)(sum_old / FINAL_HANDS), (int)(sum_new / FINAL_HANDS));
    say(0xc4ccd2, "  Avg best ATK per 5-card hand:  %d  ->  %d", (int)(atk_old / FINAL_HANDS), (int)(atk_new / FINAL_HANDS));
    say(0xc4ccd2, "  Hands reaching >= %d ATK:  %d%%  ->  %d%%", mark,
        good_old * 100 / FINAL_HANDS, good_new * 100 / FINAL_HANDS);
    say(0xc4ccd2, "  Avg cards per combo:  %d.%d  ->  %d.%d",
        (int)(cards_old * 10 / FINAL_HANDS) / 10, (int)(cards_old * 10 / FINAL_HANDS) % 10,
        (int)(cards_new * 10 / FINAL_HANDS) / 10, (int)(cards_new * 10 / FINAL_HANDS) % 10);
    qsort(tally, (size_t)n_tally, sizeof *tally, by_count);
    say(0xf0c060, "Top monsters (base ATK -> avg ATK reached, equips incl.):");
    for (k = 0; k < n_tally && k < 5; k++) {
        char name[40];
        card_name(tally[k].id, name, 30);
        say(0xc4ccd2, "  %-30s %4d -> %4d   %2d%%", name, attack_of(tally[k].id),
            (int)(tally[k].sum / tally[k].count), tally[k].count * 100 / plays);
    }
    {
        Change rem[DECK], add[DECK];
        int nr, na, cr, ca;
        deck_changes(snapshot, proposal, rem, &nr, &cr, add, &na, &ca);
        say(0xf2f6f8, "Changes: %d cards out, %d cards in", cr, ca);
    }
    say(0x8fd6a0, FOOTER_1);
    build_diff();
    free_job();
    show();
}

static void close_panel(void) { state = ST_IDLE; say_clear(); }

static void confirm(BuildDeckTransitionState *w)
{
    char err[128];
    unsigned short now[DECK];
    if (!proposal_better) { close_panel(); return; }
    ws_deck(w, now);
    if (w != job_ws || !same_cards(now, snapshot)) {
        fail("The deck changed while computing.", "Press L2+R2 again.");
        return;
    }
    if (!apply_ws(w, proposal, err, sizeof err)) {
        fail("Could not apply the new deck:", err);
        return;
    }
    write_change_log(snapshot, proposal);
    memcpy(undo_deck, snapshot, sizeof undo_deck);
    ws_deck(w, undo_applied);
    undo_ok = 1;
    close_panel();
}

static void undo(BuildDeckTransitionState *w)
{
    char err[128];
    unsigned short now[DECK];
    ws_deck(w, now);
    if (!same_cards(now, undo_applied)) { undo_ok = 0; return; }
    if (!apply_ws(w, undo_deck, err, sizeof err)) { fail("Could not undo:", err); return; }
    undo_ok = 0;
}

/* Called in place of the screen's two pane input handlers. Returns nonzero
 * when it took this frame's input. */
static int pane_input(BuildDeckTransitionState *w)
{
    unsigned held = gInput_wPad1Held, pressed = gInput_wPad1Pressed;
    uint64_t now = host->now_us(host);
    seen_us = now;
    if (state == ST_RUN) return 1;
    if (state == ST_SHOW) {
        if (now - t_shown > 300000) {
            if (pressed & (PAD_CROSS | PAD_SQUARE)) confirm(w);
            else if (pressed & PAD_CIRCLE) close_panel();
            else if ((pressed & PAD_TRIANGLE) && n_diff) { page = !page; view_version++; }
        }
        return 1;
    }
    if ((held & (PAD_L2 | PAD_R2)) == (PAD_L2 | PAD_R2) && (pressed & (PAD_L2 | PAD_R2))) {
        start_job(w);
        return 1;
    }
    if (undo_ok && (held & (PAD_L1 | PAD_R1)) == (PAD_L1 | PAD_R1) && (pressed & (PAD_L1 | PAD_R1))) {
        undo(w);
        return 1;
    }
    return 0;
}

static void *orig_chest, *orig_deck;
static void chest_input(BuildDeckTransitionState *w)
{
    if (!pane_input(w)) ((void (*)(BuildDeckTransitionState *))orig_chest)(w);
}
static void deck_input(BuildDeckTransitionState *w)
{
    if (!pane_input(w)) ((void (*)(BuildDeckTransitionState *))orig_deck)(w);
}

static void frame(void)
{
    uint64_t now = host->now_us(host);
    if (state != ST_RUN) return;
    {
        uint64_t stop = now + FRAME_BUDGET_US;
        double progress;
        if (now >= t_end) { finish(); return; }
        do {
            double p = (double)(now - t_start) / (double)(t_end - t_start);
            /* cool down over the first 80%, then only improvements */
            double temperature = p < 0.8 ? temp0 * pow(temp1 / temp0, p / 0.8) : 0;
            int k;
            if (now >= t_resample) { resample(); t_resample = now + RESAMPLE_US; }
            for (k = 0; k < 4; k++) step(temperature);
            now = host->now_us(host);
        } while (now < stop && now < t_end);
        progress = (double)(now - t_start) / (double)(t_end - t_start);
        say_clear();
        say(0xf0c060, "BEST DECK - building the best deck...");
        say(0xf2f6f8, "%3d%%   (%ld tries, %d different cards)", (int)(progress * 100 > 100 ? 100 : progress * 100),
            iterations, P);
        say(0xc4ccd2, "Current score: %d", (int)(total / N_HANDS));
        say(0x8090a0, "Target %d ATK (+%d), -%d per extra card, max %d cards%s", opt_target, opt_bonus,
            opt_penalty, opt_cards, opt_equips ? " (equips count)" : "");
    }
}

static int in_build_deck(void) { return seen_us && host->now_us(host) - seen_us < 200000; }

/* A box of rows in the middle of the window; a row with a second column
 * (page 2) has it lined up after the widest first column. */
static void panel_rows(int width, int height, int scale, int n, char (*a)[80], const unsigned *ca,
                       char (*b)[80], const unsigned *cb)
{
    (void)0;
    {
        int i, pad, line, w_a = 0, w_b = 0, w_wide = 0, gap, box_w, box_h, x, y, rule;
        for (i = 0; i < n; i++) {
            int wa = host->text_width(host, a[i], scale), wb = b && b[i][0] ? host->text_width(host, b[i], scale) : 0;
            if (b && b[i][0]) { if (wa > w_a) w_a = wa; if (wb > w_b) w_b = wb; }
            else if (wa > w_wide) w_wide = wa;
        }
        pad = 10 * scale;
        gap = 24 * scale;
        line = 18 * scale;
        if (n * line + 2 * pad > height) line = (height - 2 * pad) / (n ? n : 1);
        rule = scale;
        box_w = w_a + (w_b ? gap + w_b : 0);
        if (w_wide > box_w) box_w = w_wide;
        box_w += 2 * pad;
        box_h = n * line + 2 * pad;
        if (box_w > width) box_w = width;
        x = (width - box_w) / 2;
        y = (height - box_h) / 2;
        if (x < 0) x = 0;
        if (y < 0) y = 0;
        host->fill(host, x, y, box_w, box_h, 0x0b0f18, 230);
        host->fill(host, x, y, box_w, rule, 0xc8a040, 255);
        host->fill(host, x, y + box_h - rule, box_w, rule, 0xc8a040, 255);
        host->fill(host, x, y, rule, box_h, 0xc8a040, 255);
        host->fill(host, x + box_w - rule, y, rule, box_h, 0xc8a040, 255);
        for (i = 0; i < n; i++) {
            int cy = y + pad + i * line + line / 2;
            host->draw_text(host, x + pad, cy, a[i], ca[i], scale);
            if (b && b[i][0]) host->draw_text(host, x + pad + w_a + gap, cy, b[i], cb[i], scale);
        }
    }
}

static void panel(int width, int height, int scale)
{
    static char rows[LINES][80];
    int i;
    if (page && n_diff) { panel_rows(width, height, scale, n_diff, diff_a, diff_ca, diff_b, diff_cb); return; }
    for (i = 0; i < n_lines; i++) snprintf(rows[i], sizeof rows[i], "%s", lines[i]);
    panel_rows(width, height, scale, n_lines, rows, colors, NULL, NULL);
}

static void overlay(void)
{
    int width, height, scale;
    host->overlay_size(host, &width, &height, &scale);
    if (scale < 1) scale = 1;
    while (scale > 1 && width < 560 * scale) scale--;
    if (n_lines) { panel(width, height, scale); return; }
    if (in_build_deck()) {
        /* the hint, in the brick strip under the lists, right-aligned */
        char hint[80];
        int vx = 0, vy = 0, vw = 0, vh = 0, w, x, y, pad = 4 * scale;
        FusionHelper_GetViewport(&vx, &vy, &vw, &vh);
        if (vw <= 0 || vh <= 0) { vx = 0; vy = 0; vw = width; vh = height; }
        snprintf(hint, sizeof hint, undo_ok ? "L2+R2: BEST DECK    L1+R1: undo" : "L2+R2: BEST DECK");
        w = host->text_width(host, hint, scale) + 2 * pad;
        x = vx + vw - w - 8 * scale;
        y = vy + vh - 18 * scale;
        host->fill(host, x, y - 9 * scale, w, 18 * scale, 0x0b0f18, 190);
        host->draw_text(host, x + pad, y, hint, 0xf0c060, scale);
    }
}

static unsigned overlay_signature(void)
{
    if (n_lines) return view_version;
    if (in_build_deck()) return 0x80000000u | (unsigned)undo_ok;
    return 0;
}

static void applied(int on)
{
    if (!on) {
        free_job();
        state = ST_IDLE;
        undo_ok = 0;
        say_clear();
    }
}

static void reset(void)
{
    /* a save state was loaded: the screen we were working on is gone */
    applied(0);
    seen_us = 0;
}

int MemoriesModInit(const MemoriesModHost *from, MemoriesMod *mod)
{
    if (from->api < 4) return 0;
    host = from;
    mod->api = 4;
    mod->frame = frame;
    mod->applied = applied;
    mod->reset = reset;
    mod->overlay = overlay;
    mod->overlay_signature = overlay_signature;
    return host->hook(host, (void *)BuildDeck_UpdateChestPaneInput, (void *)chest_input, &orig_chest) &&
           host->hook(host, (void *)BuildDeck_UpdateDeckPaneInput, (void *)deck_input, &orig_deck);
}
