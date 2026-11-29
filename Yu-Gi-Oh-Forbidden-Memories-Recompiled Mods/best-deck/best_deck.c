/* Best Deck: builds the 40-card deck, from the cards the player owns, whose
 * random 5-card hands reach the highest ATK on average -- the best monster
 * the hand can put down, alone, fused from 2 or 3 monsters, plus the equip
 * spells left in the hand -- using the game's own CardRules_Fusion,
 * CardRules_Equip and Tables_EquipBoost (so card/table mods count).
 *
 * Flow: BEST DECK (a button of the title's second menu, mod.json) starts a
 * job; frame() spends ~12 ms a frame on a simulated-annealing search over
 * deck slots, scored on a sample of 5-card hands (resampled every so often
 * so the search cannot overfit one sample); the result is scored on 20000
 * fresh hands against the old deck and, if it is better, written into the
 * live save state (deck + chest) exactly as Build Deck's exit does. The old
 * deck goes to mod-data/best-deck/backup.bin for UNDO BEST DECK.
 *
 * Input is swallowed while the job runs and while the result is up, so the
 * menu cannot open Build Deck (whose exit would write its own copy back)
 * under it. */
#include "pc/mods/modapi.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* ---- game / port names, bound by the loader ---- */
extern int gCard_nCount;                 /* cards this run, disc + mods */
extern int gDuel_adwCardStats[];         /* packed stats, [id - 1] */
extern unsigned short gDuel_awPlayerDeck[]; /* the save's 40-card deck, head of the save state */
unsigned char *Cards_ChestSlot(void *state, int id);
int Cards_Valid(int id);
int Cards_ExodiaPiece(int id);
int Cards_NameUtf8(int id, char *out, size_t size);
int CardRules_Fusion(int a, int b);
int CardRules_Equip(int equipment, int monster);
void Tables_EquipBoost(int equip, int monster, int *attack, int *defense);

#define DECK 40
#define HAND 5
#define N_HANDS 1500
#define FINAL_HANDS 20000
#define TYPE_EQUIP 23
#define FRAME_BUDGET_US 12000
#define RESAMPLE_US 1500000
#define GOOD_ATK 3000

static const MemoriesModHost *host;

/* ---- settings, read when a job starts ---- */
static int opt_materials = 3, opt_equips = 1, opt_seconds = 8, opt_keep = 0;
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

/* ---- the deck being searched (pool indices, -1 empty) and the hand sample ---- */
static short deck[DECK], deck_old[DECK];
static unsigned char locked[DECK];
static int movable[DECK], n_movable;
static unsigned char hands[N_HANDS][HAND];
static short slot_list[DECK][N_HANDS];
static int slot_n[DECK];
static int hv[N_HANDS], tmpv[N_HANDS];
static long long total;

/* The best ATK one hand reaches: a monster alone, a fusion of two, or that
 * fused again with a third (opt_materials), then every equip left in the
 * hand that takes it. A fusion is a new monster, so equips go on last, as
 * the planner (Fusion_Step) has it. */
static int eval_slots(const unsigned char *h, int *best_id)
{
    int pi[HAND], id[HAND], i, j, k, emask = 0, best = 0, bid = 0;
    for (k = 0; k < HAND; k++) {
        pi[k] = deck[h[k]];
        id[k] = pi[k] >= 0 ? pool_id[pi[k]] : 0;
        if (pi[k] >= 0 && opt_equips && p_equip[pi[k]]) emask |= 1 << k;
    }
#define TRY(m, used) do {                                                   \
        int m_ = (m), free_ = emask & ~(used), v_;                          \
        if (is_monster(m_)) {                                               \
            v_ = attack_of(m_);                                             \
            if (free_) for (k = 0; k < HAND; k++)                           \
                if (free_ >> k & 1) v_ += equip_bonus(id[k], m_);           \
            if (v_ > atk_cap) v_ = atk_cap;                                 \
            if (v_ > best || !bid) { best = v_; bid = m_; }                 \
        }                                                                   \
    } while (0)
    for (i = 0; i < HAND; i++)
        if (pi[i] >= 0 && p_mon[pi[i]]) TRY(id[i], 1 << i);
    for (i = 0; i < HAND; i++) {
        if (pi[i] < 0) continue;
        for (j = 0; j < HAND; j++) {
            int r, t;
            if (j == i || pi[j] < 0) continue;
            r = fuse_pool(pi[i], pi[j]);
            if (!r) continue;
            TRY(r, 1 << i | 1 << j);
            if (opt_materials < 3) continue;
            for (t = 0; t < HAND; t++) {
                int r2;
                if (t == i || t == j || pi[t] < 0) continue;
                r2 = fuse_ids(r, id[t]);
                if (r2) TRY(r2, 1 << i | 1 << j | 1 << t);
            }
        }
    }
#undef TRY
    if (best_id) *best_id = bid;
    return best;
}

static void random_hand(unsigned char *h)
{
    int k, m;
    for (k = 0; k < HAND; k++) {
        unsigned char s;
        do {
            s = (unsigned char)(rnd() % DECK);
            for (m = 0; m < k && h[m] != s; m++) {}
        } while (m < k);
        h[k] = s;
    }
}

static void resample(void)
{
    int h, k;
    memset(slot_n, 0, sizeof slot_n);
    total = 0;
    for (h = 0; h < N_HANDS; h++) {
        random_hand(hands[h]);
        for (k = 0; k < HAND; k++) slot_list[hands[h][k]][slot_n[hands[h][k]]++] = (short)h;
        hv[h] = eval_slots(hands[h], NULL);
        total += hv[h];
    }
}

/* ---- the job ---- */
enum { ST_IDLE, ST_RUN, ST_SHOW };
static int state;
static volatile int swallow;            /* read from the input hook (VBlank) */
static volatile unsigned pad_seen;
static uint64_t t_start, t_end, t_resample, t_shown;
static long iterations, accepted;
static int released;
static double temp0 = 15.0, temp1 = 0.2;

#define LINES 14
static char lines[LINES][112];
static unsigned colors[LINES];
static int n_lines;
static unsigned view_version;

static void say_clear(void) { n_lines = 0; view_version++; }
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
    released = 0;
    swallow = 1;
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
    say_clear();
    say(0xf0c060, "BEST DECK");
    say(0xe8867c, "%s", a);
    if (b) say(0xc4ccd2, "%s", b);
    say(0x8090a0, "(bam phim bat ky de dong)");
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

/* Puts `nd` in the save as Build Deck's exit would: the cards that leave the
 * deck go back to the chest, the ones that join come out of it. Refuses,
 * changing nothing, when the chest has not got them or cannot hold them. */
static int apply_deck(const unsigned short *nd, char *err, size_t size)
{
    int n = gCard_nCount, i, cap = 250;
    short *delta = calloc((size_t)n + 1, sizeof *delta);
    if (!delta) { snprintf(err, size, "Het bo nho"); return 0; }
    if (host->api >= 8) {
        long l = host->limit(host, "chest");
        if (l > 0 && l <= 255) cap = (int)l;
    }
    for (i = 0; i < DECK; i++) {
        if (gDuel_awPlayerDeck[i] && gDuel_awPlayerDeck[i] <= n) delta[gDuel_awPlayerDeck[i]]++;
        if (nd[i] && nd[i] <= n) delta[nd[i]]--;
    }
    for (i = 1; i <= n; i++) {
        int v;
        if (!delta[i]) continue;
        v = *Cards_ChestSlot(gDuel_awPlayerDeck, i) + delta[i];
        if (v < 0 || v > cap) {
            char name[64];
            card_name(i, name, sizeof name);
            snprintf(err, size, v < 0 ? "Thieu la %s trong ruong" : "Ruong day: %s", name);
            free(delta);
            return 0;
        }
    }
    for (i = 1; i <= n; i++)
        if (delta[i]) *Cards_ChestSlot(gDuel_awPlayerDeck, i) = (unsigned char)(*Cards_ChestSlot(gDuel_awPlayerDeck, i) + delta[i]);
    for (i = 0; i < DECK; i++) gDuel_awPlayerDeck[i] = nd[i];
    free(delta);
    return 1;
}

static unsigned short snapshot[DECK];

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

static void start_job(void)
{
    int n = gCard_nCount, id, i, s, owned_total = 0, copies = 3;
    long sum_old, sum_greedy;
    short greedy[DECK];
    unsigned char *use;

    free_job();
    opt_seconds = host->setting(host, "seconds", 8);
    if (opt_seconds < 2) opt_seconds = 2;
    if (opt_seconds > 60) opt_seconds = 60;
    opt_materials = host->setting(host, "materials", 1) ? 3 : 2;
    opt_equips = host->setting(host, "equips", 1) != 0;
    opt_keep = host->setting(host, "keep_spells", 0);
    if (host->api >= 8) {
        long l = host->limit(host, "attack");
        atk_cap = l > 0 ? (int)l : 9999;
        l = host->limit(host, "deck_copies");
        if (l > 0 && l < 100) copies = (int)l;
    }
    rng ^= (unsigned)host->now_us(host) | 1u;

    pool_id = malloc(sizeof *pool_id * (size_t)(n + 1));
    pool_of = malloc(sizeof *pool_of * (size_t)(n + 1));
    avail = calloc((size_t)n + 1, 1); cnt = calloc((size_t)n + 1, 1);
    p_mon = calloc((size_t)n + 1, 1); p_equip = calloc((size_t)n + 1, 1);
    hkeys = calloc(HSIZE, sizeof *hkeys); hvals = malloc(HSIZE * sizeof *hvals);
    if (!pool_id || !pool_of || !avail || !cnt || !p_mon || !p_equip || !hkeys || !hvals) {
        fail("Het bo nho", NULL);
        return;
    }
    memcpy(snapshot, gDuel_awPlayerDeck, sizeof snapshot);
    for (id = 0; id <= n; id++) pool_of[id] = -1;
    {
        unsigned char *in_deck = calloc((size_t)n + 1, 1);
        if (!in_deck) { fail("Het bo nho", NULL); return; }
        for (i = 0; i < DECK; i++) if (snapshot[i] && snapshot[i] <= n) in_deck[snapshot[i]]++;
        P = 0;
        for (id = 1; id <= n; id++) {
            int owned, lim;
            if (!Cards_Valid(id)) continue;
            owned = *Cards_ChestSlot(gDuel_awPlayerDeck, id) + in_deck[id];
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
    }
    if (owned_total < DECK) {
        fail("Khong du 40 la de xep bo bai", "Hay co them bai trong ruong roi thu lai.");
        return;
    }
    if ((size_t)P * (size_t)P <= 2500000u) {
        fpp = malloc(sizeof *fpp * (size_t)P * (size_t)P);
        if (fpp) memset(fpp, 0xFF, sizeof *fpp * (size_t)P * (size_t)P);
    }

    /* The deck as it is, and the old deck kept for the comparison. */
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
    swallow = 1;
    pad_seen = 0;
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
        tmpv[q] = eval_slots(hands[h], NULL);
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

typedef struct { int id, count; } Tally;
static int by_count(const void *a, const void *b) { return ((const Tally *)b)->count - ((const Tally *)a)->count; }

static void finish(void)
{
    static unsigned char h[HAND];
    short best[DECK];
    unsigned short nd[DECK];
    long long sum_new = 0, sum_old = 0;
    int good_new = 0, good_old = 0, i, k, n_tally = 0, s;
    Tally tally[64];
    char err[128];
    FILE *f;

    memcpy(best, deck, sizeof best);
    for (i = 0; i < FINAL_HANDS; i++) {
        int v, bid;
        random_hand(h);
        memcpy(deck, best, sizeof deck);
        v = eval_slots(h, &bid);
        sum_new += v;
        good_new += v >= GOOD_ATK;
        for (k = 0; k < n_tally && tally[k].id != bid; k++) {}
        if (k < n_tally) tally[k].count++;
        else if (n_tally < 64) { tally[n_tally].id = bid; tally[n_tally++].count = 1; }
        memcpy(deck, deck_old, sizeof deck);
        v = eval_slots(h, NULL);
        sum_old += v;
        good_old += v >= GOOD_ATK;
    }
    memcpy(deck, best, sizeof deck);
    if (host->log_enabled(host))
        host->log(host, "best-deck: %ld tries, %ld kept; avg %.1f -> %.1f",
                  iterations, accepted, (double)sum_old / FINAL_HANDS, (double)sum_new / FINAL_HANDS);

    if (memcmp(snapshot, gDuel_awPlayerDeck, sizeof snapshot)) {
        fail("Bo bai vua bi doi trong luc tinh.", "Bam BEST DECK lan nua.");
        return;
    }
    say_clear();
    say(0xf0c060, "BEST DECK - bo bai fusion manh nhat");
    if (sum_new <= sum_old) {
        say(0x8fd6a0, "Bo bai hien tai da la tot nhat roi!");
        say(0xf2f6f8, "ATK manh nhat trung binh moi tay 5 la: %d",
            (int)(sum_old / FINAL_HANDS));
        say(0x8090a0, "(bam phim bat ky de dong)");
        free_job();
        state = ST_SHOW;
        t_shown = host->now_us(host);
        return;
    }
    for (s = 0; s < DECK; s++) nd[s] = (unsigned short)(deck[s] >= 0 ? pool_id[deck[s]] : 0);
    qsort(nd, DECK, sizeof *nd, by_strength);
    if (!apply_deck(nd, err, sizeof err)) {
        fail("Khong ap dung duoc bo bai moi:", err);
        return;
    }
    f = host->open_data(host, "backup.bin", "wb");
    if (f) {
        fwrite(snapshot, sizeof snapshot, 1, f);
        fwrite(nd, sizeof nd, 1, f);
        fclose(f);
    }
    say(0x8fd6a0, "Da ap dung bo bai moi!");
    say(0xf2f6f8, "ATK manh nhat trung binh / tay 5 la:  %d  ->  %d",
        (int)(sum_old / FINAL_HANDS), (int)(sum_new / FINAL_HANDS));
    say(0xf2f6f8, "Tay dat >= %d ATK:  %d%%  ->  %d%%", GOOD_ATK,
        good_old * 100 / FINAL_HANDS, good_new * 100 / FINAL_HANDS);
    qsort(tally, (size_t)n_tally, sizeof *tally, by_count);
    say(0xf0c060, "Chu luc hay ra nhat:");
    for (k = 0; k < n_tally && k < 5; k++) {
        char name[40];
        if (!tally[k].id) continue;
        card_name(tally[k].id, name, 30);
        say(0xc4ccd2, "  %-30s %4d ATK  %2d%%", name, attack_of(tally[k].id),
            tally[k].count * 100 / FINAL_HANDS);
    }
    say(0xf0c060, "Nho vao SAVE de luu. UNDO BEST DECK = quay lai bo cu.");
    say(0x8090a0, "(bam phim bat ky de dong)");
    free_job();
    show();
}

static void undo(void)
{
    unsigned short old[DECK], applied[DECK];
    char err[128];
    FILE *f = host->open_data(host, "backup.bin", "rb");
    int ok = f && fread(old, sizeof old, 1, f) == 1 && fread(applied, sizeof applied, 1, f) == 1;
    if (f) fclose(f);
    pad_seen = 0;
    if (!ok) { fail("Chua co bo bai cu de quay lai.", "Hay dung BEST DECK truoc."); return; }
    if (memcmp(applied, gDuel_awPlayerDeck, sizeof applied)) {
        fail("Bo bai da bi sua sau BEST DECK,", "nen khong quay lai tu dong duoc.");
        return;
    }
    if (!apply_deck(old, err, sizeof err)) { fail("Khong quay lai duoc:", err); return; }
    f = host->open_data(host, "backup.bin", "wb");
    if (f) fclose(f); /* the backup is used up */
    say_clear();
    say(0xf0c060, "BEST DECK");
    say(0x8fd6a0, "Da quay lai bo bai cu.");
    say(0xf0c060, "Nho vao SAVE de luu.");
    say(0x8090a0, "(bam phim bat ky de dong)");
    show();
}

static void frame(void)
{
    uint64_t now = host->now_us(host);
    if (state == ST_RUN) {
        uint64_t stop = now + FRAME_BUDGET_US;
        double progress;
        if (now >= t_end) { finish(); return; }
        do {
            double p = (double)(now - t_start) / (double)(t_end - t_start);
            /* cool down over the first 80%, then only improvements */
            double temperature = p < 0.8 ? temp0 * pow(temp1 / temp0, p / 0.8) : 0;
            int k;
            if (now >= t_resample) { resample(); t_resample = now + RESAMPLE_US; }
            for (k = 0; k < 8; k++) step(temperature);
            now = host->now_us(host);
        } while (now < stop && now < t_end);
        progress = (double)(now - t_start) / (double)(t_end - t_start);
        if ((iterations & 15) == 0 || n_lines == 0) {
            say_clear();
            say(0xf0c060, "BEST DECK - dang tinh bo bai tot nhat...");
            say(0xf2f6f8, "%3d%%   (%ld lan thu, %d loai bai)", (int)(progress * 100 > 100 ? 100 : progress * 100),
                iterations, P);
            say(0xc4ccd2, "ATK manh nhat trung binh / tay: %d", (int)(total / N_HANDS));
            say(0x8090a0, "Fusion toi da %d quai%s", opt_materials, opt_equips ? " + equip" : "");
        }
    } else if (state == ST_SHOW) {
        unsigned bits = pad_seen;
        pad_seen = 0;
        if (!bits) released = 1; /* the press that chose the button is over */
        else if (released && now - t_shown > 300000) { state = ST_IDLE; say_clear(); }
        if (state == ST_SHOW && now - t_shown > 30000000u) { state = ST_IDLE; say_clear(); }
    } else if (swallow) {
        /* closed: keep the closing press (and its release) away from the menu */
        unsigned bits = pad_seen;
        pad_seen = 0;
        if (!bits) swallow = 0;
    }
}

/* VBlank context: flags only. */
static void on_input(MemoriesModEvent *e)
{
    if (e->phase != MEMORIES_BEFORE || !swallow) return;
    if (e->a == 0) pad_seen |= (unsigned)e->b;
    e->b = 0;
}

static void on_menu(MemoriesModEvent *e)
{
    char best_name[80], undo_name[80];
    const char *name;
    if (e->phase != MEMORIES_BEFORE || state != ST_IDLE) return;
    name = host->menu_item(host, e->a);
    if (!name) return;
    snprintf(best_name, sizeof best_name, "%s:best", host->id);
    snprintf(undo_name, sizeof undo_name, "%s:undo", host->id);
    if (!strcmp(name, best_name)) {
        e->handled = 1;
        e->result = -1;
        say_clear();
        say(0xf0c060, "BEST DECK - dang chuan bi...");
        start_job();
    } else if (!strcmp(name, undo_name)) {
        e->handled = 1;
        e->result = -1;
        undo();
    }
}

static void overlay(void)
{
    int width, height, scale, i, pad, line, box_w = 0, box_h, x, y, rule;
    if (!n_lines) return;
    host->overlay_size(host, &width, &height, &scale);
    if (scale < 1) scale = 1;
    while (scale > 1 && width < 560 * scale) scale--;
    for (i = 0; i < n_lines; i++) {
        int w = host->text_width(host, lines[i], scale);
        if (w > box_w) box_w = w;
    }
    pad = 10 * scale;
    line = 18 * scale;
    rule = scale;
    box_w += 2 * pad;
    box_h = n_lines * line + 2 * pad;
    if (box_w > width) box_w = width;
    x = (width - box_w) / 2;
    y = (height - box_h) / 2;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    host->fill(host, x, y, box_w, box_h, 0x0b0f18, 225);
    host->fill(host, x, y, box_w, rule, 0xc8a040, 255);
    host->fill(host, x, y + box_h - rule, box_w, rule, 0xc8a040, 255);
    host->fill(host, x, y, rule, box_h, 0xc8a040, 255);
    host->fill(host, x + box_w - rule, y, rule, box_h, 0xc8a040, 255);
    for (i = 0; i < n_lines; i++)
        host->draw_text(host, x + pad, y + pad + i * line + line / 2, lines[i], colors[i], scale);
}

static unsigned overlay_signature(void) { return n_lines ? view_version : 0; }

static void applied(int on)
{
    if (!on) {
        free_job();
        state = ST_IDLE;
        swallow = 0;
        say_clear();
    }
}

static void reset(void)
{
    /* a save state was loaded: the deck we were working on is gone */
    applied(0);
}

int MemoriesModInit(const MemoriesModHost *from, MemoriesMod *mod)
{
    if (from->api < 9) return 0;
    host = from;
    mod->api = 9;
    mod->frame = frame;
    mod->applied = applied;
    mod->reset = reset;
    mod->overlay = overlay;
    mod->overlay_signature = overlay_signature;
    return host->subscribe(host, MEMORIES_EVENT_MENU, 0, on_menu) &&
           host->subscribe(host, MEMORIES_EVENT_INPUT, 100, on_input);
}
