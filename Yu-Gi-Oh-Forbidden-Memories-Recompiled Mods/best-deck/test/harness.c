/* Desktop test for best_deck.c (build 32-bit, as the game: build.ps1 -Test).
 * Fake cards, fake fusion/equip rules, a fake Build Deck workspace whose
 * add/remove calls behave as the game's, and a fake host. Checks:
 *  - every turn's score against the game's own planner (src/pc/cards/fusion.c:
 *    Fusion_Plan for the hand, a Fusion_Step walk for chains onto a field
 *    monster that carries equips);
 *  - L2+R2 -> search -> Cross applies inside the screen: per-card totals
 *    (chest + deck) unchanged, 40 cards, <= 3 copies, score improves;
 *  - L1+R1 puts the old deck back; Circle cancels; settings variants. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#define NCARDS 722
int gCard_nCount = NCARDS;
int gDuel_adwCardStats[NCARDS + 1];
volatile unsigned short gInput_wPad1Held, gInput_wPad1Pressed;

int Cards_Valid(int id) { return id >= 1 && id <= NCARDS; }
int Cards_ExodiaPiece(int id) { return id >= 17 && id <= 21; }
int Cards_NameUtf8(int id, char *out, size_t size) { snprintf(out, size, "Th\xe1\xba\xa7n R\xe1\xbb\x93ng #%d", id); return 1; }
static int type_raw(int id) { return (int)((unsigned)gDuel_adwCardStats[id - 1] >> 26 & 31); }
/* Results are always monsters, as on the disc: a fusion that made a spell
 * would let the planner equip the result onto the next card, which no real
 * table does (and the mod does not model). */
int CardRules_Fusion(int a, int b)
{
    int lo = a < b ? a : b, hi = a < b ? b : a, r = 0;
    if (type_raw(a) >= 20 || type_raw(b) >= 20) return 0;
    if ((lo * 31 + hi * 17) % 29 == 0) r = 600 + (lo + hi) % 100; /* strong results 600-699 */
    else if (type_raw(a) == type_raw(b) && (lo + hi) % 7 == 0) r = 500 + (lo * hi) % 100;
    return r && type_raw(r) < 20 ? r : 0;
}
int CardRules_Equip(int e, int m) { return type_raw(e) == 23 && type_raw(m) < 20 && (e + m) % 3 == 0 ? m : 0; }
void Tables_EquipBoost(int e, int m, int *a, int *d) { (void)m; *a = *d = e == 657 ? 1000 : 500; }
void FusionHelper_GetViewport(int *x, int *y, int *w, int *h) { *x = *y = 0; *w = 640; *h = 480; }

#include "../best_deck.c"
#include "pc/cards/fusion.h"

/* ---- the Build Deck calls, as the game does them (minus sorting/drawing) ---- */
void BuildDeck_UpdateChestPaneInput(BuildDeckTransitionState *s) { (void)s; }
void BuildDeck_UpdateDeckPaneInput(BuildDeckTransitionState *s) { (void)s; }
void func_80032C48(CardList *list) { (void)list; }
void func_8003201C(BuildDeckTransitionState *s)
{
    int k;
    memset(s->deck_card_quantities, 0, sizeof s->deck_card_quantities);
    s->deck_total = 0;
    for (k = 0; k < DECK_SIZE; k++)
        if (s->lists[1].entries[k].flags) { s->deck_card_quantities[s->lists[1].entries[k].id]++; s->deck_total++; }
}
void BuildDeck_ReturnCardToChest(BuildDeckTransitionState *s, s32 id)
{
    if (s->chest_card_quantities[id] != CARD_CHEST_QUANTITY_MAX) { s->chest_card_quantities[id]++; s->chest_total++; }
}
void BuildDeck_TakeCardFromChest(BuildDeckTransitionState *s, s32 id)
{
    if (s->chest_card_quantities[id]) { s->chest_card_quantities[id]--; s->chest_total--; }
}
void BuildDeck_AddCard(s32 base, s32 id)
{
    BuildDeckTransitionState *s = (BuildDeckTransitionState *)(intptr_t)base;
    int k;
    for (k = 0; k < DECK_SIZE; k++)
        if (!s->lists[1].entries[k].flags) {
            s->lists[1].entries[k].flags = 1;
            s->lists[1].entries[k].id = (u16)id;
            func_8003201C(s);
            return;
        }
}
void BuildDeck_RefreshCountDisplay(BuildDeckTransitionState *s) { (void)s; }

static BuildDeckTransitionState ws;

/* ---- the reference: the game's own planner on the same fake rules ---- */
static FusionCard ref_card(int id)
{
    FusionCard c = {0};
    if (!Cards_Valid(id)) return c;
    c.id = id; c.type = type_raw(id); c.attack = attack_of(id);
    c.defense = (int)((unsigned)gDuel_adwCardStats[id - 1] >> 9 & 0x1FF) * 10;
    return c;
}
static void ref_bonuses(int e, int m, int mod, int dmod, int *a, int *d) { (void)mod; (void)dmod; Tables_EquipBoost(e, m, a, d); }
static const FusionRules rules = {ref_card, CardRules_Fusion, CardRules_Equip, NULL, ref_bonuses};

/* Every pick order of hand cards, as placement plays them through the
 * game's Fusion_Step (failed steps, equips and all), at most `cap` cards.
 * Tracks the best ATK of a play of 2+ cards whose last step worked, and the
 * best utility (the mod's three priorities) of such a play. A failed step
 * spends a card for nothing, so it never wins the utility either. */
static void ref_seq(const FusionCard *hand, FusionCard line, int count, unsigned used, int cap, int *best, int *best_u)
{
    int slot;
    if (count == cap) return;
    for (slot = 0; slot < FUSION_HAND; slot++) {
        FusionCard next;
        int fused;
        if ((used >> slot & 1) || !hand[slot].id) continue;
        fused = Fusion_Step(&rules, line, hand[slot], &next);
        if (fused && next.type < 20) {
            int atk = Fusion_Attack(next), u = utility(atk, count + 1);
            if (atk > *best) *best = atk;
            if (u > *best_u) *best_u = u;
        }
        ref_seq(hand, next, count + 1, used | 1u << slot, cap, best, best_u);
    }
}

static int cross_check(int n)
{
    static const int targets[] = {0, 2000, 2500, 3000, 3500}, bonuses[] = {0, 500, 1000, 3000},
                     penalties[] = {0, 100, 150, 500};
    int i, k, bad = 0, bad_u = 0, long_lines = 0, plan_bad = 0;
    for (i = 0; i < n; i++) {
        short hand[HAND];
        FusionCard fh[FUSION_HAND];
        FusionLine sel, best;
        int ref = 0, ref_u = -1000000, single = 0, cap = 2 + (int)(rnd() % 4), plan;
        Play mine;
        opt_target = targets[rnd() % 5];
        opt_bonus = bonuses[rnd() % 4];
        opt_penalty = penalties[rnd() % 4];
        for (k = 0; k < HAND; k++) {
            hand[k] = deck[rnd() % DECK];   /* one slot twice stands for two copies */
            fh[k] = ref_card(hand[k] >= 0 ? pool_id[hand[k]] : 0);
            if (fh[k].type < 20) {          /* a monster alone */
                if (fh[k].attack > single) single = fh[k].attack;
                if (utility(fh[k].attack, 1) > ref_u) ref_u = utility(fh[k].attack, 1);
            }
        }
        ref = single;
        for (k = 0; k < HAND; k++)
            if (fh[k].id) ref_seq(fh, fh[k], 1, 1u << k, cap, &ref, &ref_u);
        if (ref_u == -1000000) ref_u = 0;   /* no monster at all */
        if (cap == HAND) {                  /* with no cap the walk must agree with Fusion_Plan itself */
            Fusion_Plan(&rules, fh, NULL, 0, 0, &sel, &best);
            plan = best.count && Fusion_Attack(best.card) > single ? Fusion_Attack(best.card) : single;
            if (plan != ref) plan_bad++;
            if (best.count >= 4) long_lines++;
        }
        opt_cards = cap;
        set_hand(hand);
        mine = best_play();
        if (mine.util != ref_u && bad_u++ < 3) {
            printf("  utility mismatch: cap %d X %d +%d -%d: mine %d (atk %d, %d cards), reference %d\n",
                   cap, opt_target, opt_bonus, opt_penalty, mine.util, mine.value, mine.cards, ref_u);
            for (k = 0; k < HAND; k++) printf("     hand %d: id %d type %d atk %d\n", k, fh[k].id, fh[k].type, fh[k].attack);
        }
        /* the plain best ATK, with the priorities off */
        opt_target = opt_bonus = opt_penalty = 0;
        set_hand(hand);
        mine = best_play();
        if (mine.value != ref && bad++ < 3) printf("  ATK mismatch: cap %d, mine %d, planner %d\n", cap, mine.value, ref);
    }
    opt_cards = HAND;
    opt_target = 3000; opt_bonus = 1000; opt_penalty = 150;
    printf("[cross-check vs game planner] %d hands (caps 2-5, random X/bonus/penalty): %d ATK mismatches, "
           "%d utility mismatches, walk vs Fusion_Plan %d, %d best lines of 4-5 cards\n",
           n, bad, bad_u, plan_bad, long_lines);
    return bad == 0 && bad_u == 0 && plan_bad == 0;
}

/* ---- fake host ---- */
static void *repl_chest, *repl_deck;
static int h_hook(const MemoriesModHost *h, void *fn, void *rep, void **orig)
{
    (void)h;
    *orig = fn;
    if (fn == (void *)BuildDeck_UpdateChestPaneInput) repl_chest = rep;
    if (fn == (void *)BuildDeck_UpdateDeckPaneInput) repl_deck = rep;
    return 1;
}
static uint64_t h_now(const MemoriesModHost *h)
{ LARGE_INTEGER f, c; (void)h; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&c); return (uint64_t)(c.QuadPart * 1000000.0 / f.QuadPart); }
static int variant;
static int h_setting(const MemoriesModHost *h, const char *k, int fb)
{
    (void)h;
    if (!strcmp(k, "seconds")) return 4;
    if (variant && !strcmp(k, "max_cards")) return 3;
    if (variant && !strcmp(k, "equips")) return 0;
    if (variant && !strcmp(k, "keep_spells")) return 3;
    return fb;
}
static long h_limit(const MemoriesModHost *h, const char *n) { (void)h; (void)n; return -1; }
static void h_log(const MemoriesModHost *h, const char *f, ...) { va_list ap; (void)h; va_start(ap, f); vprintf(f, ap); va_end(ap); putchar('\n'); }
static int h_log_on(const MemoriesModHost *h) { (void)h; return 1; }
static FILE *h_data(const MemoriesModHost *h, const char *rel, const char *mode) { (void)h; return fopen(rel, mode); }

static int totals[NCARDS + 1];
static void count_all(int *out)
{
    int i;
    for (i = 1; i <= NCARDS; i++) out[i] = ws.chest_card_quantities[i];
    for (i = 0; i < DECK_SIZE; i++) if (ws.lists[1].entries[i].flags) out[ws.lists[1].entries[i].id]++;
}
static int check(const char *when)
{
    int now[NCARDS + 1], i, per[NCARDS + 1] = {0}, ok = 1, n = 0;
    count_all(now);
    for (i = 1; i <= NCARDS; i++) if (now[i] != totals[i]) { if (ok) printf("  card %d total %d != %d\n", i, now[i], totals[i]); ok = 0; }
    for (i = 0; i < DECK_SIZE; i++)
        if (ws.lists[1].entries[i].flags) {
            int id = ws.lists[1].entries[i].id;
            n++;
            if (++per[id] > (Cards_ExodiaPiece(id) ? 1 : 3)) ok = 0;
        }
    if (n != 40) ok = 0;
    printf("[%s] %s (deck %d cards)\n", when, ok ? "OK" : "FAIL", n);
    return ok;
}
static void press(unsigned held, unsigned pressed, int deck_pane)
{
    gInput_wPad1Held = (unsigned short)held;
    gInput_wPad1Pressed = (unsigned short)pressed;
    ((void (*)(BuildDeckTransitionState *))(deck_pane ? repl_deck : repl_chest))(&ws);
    gInput_wPad1Held = gInput_wPad1Pressed = 0;
}
static void run_job(void)
{
    int guard = 0, i;
    press(PAD_L2 | PAD_R2, PAD_R2, 0);
    while (state == ST_RUN && guard++ < 1000000) { frame(); press(0, 0, 0); }
    for (i = 0; i < n_lines; i++) printf("  | %s\n", lines[i]);
    Sleep(350); /* the panel ignores presses for its first 0.3 s */
    if (n_diff) {
        press(0, PAD_TRIANGLE, 0);  /* page 2: what changes */
        if (page != 1) puts("  [Triangle] FAIL: no page 2");
        for (i = 0; i < n_diff; i++) printf("  2| %-58s %s\n", diff_a[i], diff_b[i]);
        press(0, PAD_TRIANGLE, 0);
        if (page != 0) puts("  [Triangle] FAIL: did not go back");
    }
}

int main(void)
{
    static MemoriesModHost h;
    MemoriesMod m = {0};
    unsigned short before[DECK], after[DECK];
    int i, ok = 1, s = 0;
    srand(12345);
    for (i = 1; i <= NCARDS; i++) {
        int r = rand() % 100, type = r < 80 ? rand() % 20 : r < 86 ? 23 : 20 + rand() % 3;
        int atk = type < 20 ? (rand() % 250) : 0;   /* x10: 0-2490 */
        if (i >= 500 && i < 700 && type < 20) atk = 200 + rand() % 150; /* fusion results stronger */
        gDuel_adwCardStats[i - 1] = (int)((unsigned)type << 26 | (unsigned)(atk / 2) << 9 | (unsigned)atk);
        ws.chest_card_quantities[i] = (i < 500 && rand() % 3 == 0) ? (u8)(1 + rand() % 3) : 0;
    }
    gDuel_adwCardStats[657 - 1] = 23 << 26; ws.chest_card_quantities[657] = 2;
    for (i = 1; i <= NCARDS && s < 40; i++) {
        int c = 0;
        while (ws.chest_card_quantities[i] && s < 40 && c < (Cards_ExodiaPiece(i) ? 1 : 3)) {
            ws.lists[1].entries[s].flags = 1; ws.lists[1].entries[s++].id = (u16)i;
            ws.chest_card_quantities[i]--; c++;
        }
    }
    func_8003201C(&ws);
    count_all(totals);
    ws_deck(&ws, before);

    h.api = 12; h.id = "best-deck";
    h.hook = h_hook; h.now_us = h_now; h.setting = h_setting; h.limit = h_limit; h.log = h_log; h.log_enabled = h_log_on; h.open_data = h_data;
    if (!MemoriesModInit(&h, &m) || !repl_chest || !repl_deck) { puts("init FAIL"); return 1; }

    start_job(&ws);              /* sets up the pool and a deck; check the turn scoring before searching */
    ok &= cross_check(30000);
    applied(0);

    run_job();
    press(0, PAD_CIRCLE, 0);     /* cancel: nothing may change */
    ws_deck(&ws, after);
    if (!same_cards(before, after) || state != ST_IDLE) { puts("[Circle] FAIL: deck changed or panel open"); ok = 0; }
    else puts("[Circle cancels] OK");

    run_job();
    press(0, PAD_CROSS, 1);      /* apply, from the deck pane this time */
    ok &= check("after Cross");
    ws_deck(&ws, after);
    if (same_cards(before, after)) { puts("  deck did not change"); ok = 0; }
    if (!undo_ok) { puts("  undo not offered"); ok = 0; }
    {
        Change rem[DECK], add[DECK];
        int nr, na, cr, ca, found = 0;
        char line[128], want[64];
        FILE *f = fopen("last-change.txt", "r");
        deck_changes(before, after, rem, &nr, &cr, add, &na, &ca);
        snprintf(want, sizeof want, "Them vao %d la:", ca);
        while (f && fgets(line, sizeof line, f)) found |= strstr(line, want) != NULL;
        if (f) fclose(f);
        printf("[last-change.txt] %s (bo ra %d, them %d)\n", found ? "OK" : "FAIL", cr, ca);
        ok &= found && cr == ca && cr > 0;
    }

    press(PAD_L1 | PAD_R1, PAD_R1, 0);
    ok &= check("after L1+R1 undo");
    ws_deck(&ws, after);
    if (!same_cards(before, after)) { puts("  undo did not restore the deck"); ok = 0; }

    variant = 1;                 /* 3 cards a play, no equips, keep 3 spells */
    run_job();
    press(0, PAD_SQUARE, 0);
    ok &= check("variant");

    puts(ok ? "ALL OK" : "SOME FAILED");
    return ok ? 0 : 1;
}
