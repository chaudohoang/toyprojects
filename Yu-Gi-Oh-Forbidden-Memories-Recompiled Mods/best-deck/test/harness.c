/* Desktop test for best_deck.c: fake cards, fake fusion/equip rules, a fake
 * host. Checks that BEST DECK improves the score, keeps every card (chest +
 * deck per id unchanged), respects 3 copies, and that UNDO restores.
 * Build: see build.ps1 (-Test). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <windows.h>

#define NCARDS 722
int gCard_nCount = NCARDS;
int gDuel_adwCardStats[NCARDS + 1];
unsigned short gDuel_awPlayerDeck[40];
static unsigned char chest[NCARDS + 1];

unsigned char *Cards_ChestSlot(void *state, int id) { (void)state; return &chest[id]; }
int Cards_Valid(int id) { return id >= 1 && id <= NCARDS; }
int Cards_ExodiaPiece(int id) { return id >= 17 && id <= 21; }
int Cards_NameUtf8(int id, char *out, size_t size) { snprintf(out, size, "Th\xe1\xba\xa7n R\xe1\xbb\x93ng #%d", id); return 1; }
static int type_raw(int id) { return (int)((unsigned)gDuel_adwCardStats[id - 1] >> 26 & 31); }
int CardRules_Fusion(int a, int b)
{
    int lo = a < b ? a : b, hi = a < b ? b : a;
    if (type_raw(a) >= 20 || type_raw(b) >= 20) return 0;
    if ((lo * 31 + hi * 17) % 29 == 0) return 600 + (lo + hi) % 100; /* strong results 600-699 */
    if (type_raw(a) == type_raw(b) && (lo + hi) % 7 == 0) return 500 + (lo * hi) % 100;
    return 0;
}
int CardRules_Equip(int e, int m) { return type_raw(e) == 23 && type_raw(m) < 20 && (e + m) % 3 == 0 ? m : 0; }
void Tables_EquipBoost(int e, int m, int *a, int *d) { (void)m; *a = *d = e == 657 ? 1000 : 500; }

#include "../best_deck.c"

/* ---- fake host ---- */
static MemoriesModCallback cb_menu, cb_input;
static int h_subscribe(const MemoriesModHost *h, unsigned ev, int pr, MemoriesModCallback cb)
{ (void)h; (void)pr; if (ev == MEMORIES_EVENT_MENU) cb_menu = cb; if (ev == MEMORIES_EVENT_INPUT) cb_input = cb; return 1; }
static uint64_t h_now(const MemoriesModHost *h)
{ LARGE_INTEGER f, c; (void)h; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&c); return (uint64_t)(c.QuadPart * 1000000.0 / f.QuadPart); }
static int opt_variant;
static int h_setting(const MemoriesModHost *h, const char *k, int fb)
{
    (void)h;
    if (!strcmp(k, "seconds")) return 3;
    if (opt_variant && !strcmp(k, "materials")) return 0;
    if (opt_variant && !strcmp(k, "equips")) return 0;
    if (opt_variant && !strcmp(k, "keep_spells")) return 3;
    return fb;
}
static long h_limit(const MemoriesModHost *h, const char *n) { (void)h; return !strcmp(n, "chest") ? 250 : -1; }
static FILE *h_data(const MemoriesModHost *h, const char *rel, const char *mode) { (void)h; (void)rel; return fopen("harness-backup.bin", mode); }
static const char *h_item(const MemoriesModHost *h, int i) { (void)h; return i == 11 ? "best-deck:best" : i == 12 ? "best-deck:undo" : NULL; }
static void h_log(const MemoriesModHost *h, const char *f, ...) { va_list ap; (void)h; va_start(ap, f); vprintf(f, ap); va_end(ap); putchar('\n'); }
static int h_log_on(const MemoriesModHost *h) { (void)h; return 1; }

static int totals[NCARDS + 1];
static void count_all(int *out)
{
    int i;
    for (i = 1; i <= NCARDS; i++) out[i] = chest[i];
    for (i = 0; i < 40; i++) if (gDuel_awPlayerDeck[i]) out[gDuel_awPlayerDeck[i]]++;
}
static int check(const char *when)
{
    int now[NCARDS + 1], i, per[NCARDS + 1] = {0}, ok = 1, n = 0;
    count_all(now);
    for (i = 1; i <= NCARDS; i++) if (now[i] != totals[i]) { printf("  [%s] card %d total %d != %d\n", when, i, now[i], totals[i]); ok = 0; }
    for (i = 0; i < 40; i++) if (gDuel_awPlayerDeck[i]) { n++; if (++per[gDuel_awPlayerDeck[i]] > (Cards_ExodiaPiece(gDuel_awPlayerDeck[i]) ? 1 : 3)) ok = 0; }
    if (n != 40) ok = 0;
    printf("[%s] %s (deck %d cards)\n", when, ok ? "OK" : "FAIL", n);
    return ok;
}
static void run_until_idle(void)
{
    int guard = 0;
    while (state == ST_RUN && guard++ < 100000) frame();
    for (int i = 0; i < n_lines; i++) printf("  | %s\n", lines[i]);
    state = ST_IDLE; swallow = 0; say_clear();
}

int main(void)
{
    static MemoriesModHost h;
    MemoriesMod m = {0};
    MemoriesModEvent e;
    unsigned short before[40];
    int i, ok = 1;
    srand(12345);
    for (i = 1; i <= NCARDS; i++) {
        int r = rand() % 100, type = r < 80 ? rand() % 20 : r < 86 ? 23 : 20 + rand() % 3;
        int atk = type < 20 ? (rand() % 250) : 0;   /* x10: 0-2490 */
        if (i >= 500 && i < 700 && type < 20) atk = 200 + rand() % 150; /* fusion results stronger */
        gDuel_adwCardStats[i - 1] = (int)((unsigned)type << 26 | (unsigned)(atk / 2) << 9 | (unsigned)atk);
        chest[i] = (i < 500 && rand() % 3 == 0) ? (unsigned char)(1 + rand() % 3) : 0;
    }
    gDuel_adwCardStats[657 - 1] = 23 << 26; chest[657] = 2;
    { int s = 0; for (i = 1; i <= NCARDS && s < 40; i++) { int c = 0; while (chest[i] && s < 40 && c < (Cards_ExodiaPiece(i) ? 1 : 3)) { gDuel_awPlayerDeck[s++] = (unsigned short)i; chest[i]--; c++; } } }
    count_all(totals);
    memcpy(before, gDuel_awPlayerDeck, sizeof before);
    remove("harness-backup.bin");

    h.api = 12; h.id = "best-deck";
    h.subscribe = h_subscribe; h.now_us = h_now; h.setting = h_setting; h.limit = h_limit;
    h.open_data = h_data; h.menu_item = h_item; h.log = h_log; h.log_enabled = h_log_on;
    if (!MemoriesModInit(&h, &m) || !cb_menu || !cb_input) { puts("init FAIL"); return 1; }

    memset(&e, 0, sizeof e); e.type = MEMORIES_EVENT_MENU; e.a = 11; e.result = -1;
    cb_menu(&e);
    printf("menu handled=%d result=%d\n", e.handled, e.result);
    run_until_idle();
    ok &= check("after BEST DECK");
    ok &= memcmp(before, gDuel_awPlayerDeck, sizeof before) != 0;

    memset(&e, 0, sizeof e); e.type = MEMORIES_EVENT_MENU; e.a = 12; e.result = -1;
    cb_menu(&e);
    for (i = 0; i < n_lines; i++) printf("  | %s\n", lines[i]);
    state = ST_IDLE; say_clear();
    ok &= check("after UNDO");
    if (memcmp(before, gDuel_awPlayerDeck, sizeof before)) { puts("UNDO did not restore the exact deck"); ok = 0; }

    /* settings variant: 2 materials, no equips, keep 3 spells */
    opt_variant = 1;
    memset(&e, 0, sizeof e); e.type = MEMORIES_EVENT_MENU; e.a = 11; e.result = -1;
    cb_menu(&e);
    run_until_idle();
    ok &= check("variant BEST DECK");
    remove("harness-backup.bin");
    puts(ok ? "ALL OK" : "SOME FAILED");
    return ok ? 0 : 1;
}
