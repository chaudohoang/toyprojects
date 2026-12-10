/* card-number-passwords.c -- reconstructed from the author's native .aarch64.o
 * for the 0.3.x translated core. No story-tower gate in this mod (it never had
 * one). It makes the Password screen accept the card's 8-digit id directly as
 * its password (Password_LookupCardID -> lookup_by_card_number) and runs a
 * shop flow with configurable StarChip prices (Password_UpdateShopScreen ->
 * update_shop), prices loaded from config.ini.
 */
#include "types.h"
#include "pc/mods/modapi.h"
#include "overlays/password/module_state.h"   /* gPassword_*, D_8016D4xx widgets (G32) */
#include "overlays/password/shop.h"           /* PasswordShopCard D_801A8000[], Password_* */
#include "pc/cards/cards.h"                    /* Cards_Valid */
#include "game/duel_effect_resource_setup.h"  /* func_80029164, D_8009B0F4 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* plain-integer game globals and helpers (not G32 pointers) */
extern u32 D_800EB12C;
extern u32 D_8009B134;
extern u8  D_8009B34D;
extern u8  D_8009B269;
extern u8  D_8009B26C;
extern u8  D_801D0000[];
extern u32 gLibrary_dwStarchips;
extern s32 D_801D5608[2];            /* [0]=price, [1]=id of the pending buy */
extern u16 gInput_wPad1Held, gInput_wPad1Pressed, gInput_wPad1Repeat;
void func_80039794(void);
void Duel_AwardCard(s32 id);
s32  Campaign_TestStoryFlag(s32 flag);
void Library_UpdateCardUsedFlag(s32 flag);
void SD_SEPlayFull(s32 id);
void SD_BGMFadeOut(void);
void Fade_WaitOut(void);

typedef struct { s32 id; s32 price; } PriceOverride;

static const MemoriesModHost *g_host;
static void *g_original_lookup;
static void *g_original_update;
static s32  g_stock_default = -1;        /* -1 keeps each stock card's own price */
static s32  g_added_default = 999999;
static s32  g_override_count;
static PriceOverride g_overrides[4096];

/* --- the entered 8 digits ARE the card id --- */
s32 lookup_by_card_number(void)
{
    s32 n = 0, i;
    for (i = 0; i < 8; i++)
        n = n * 10 + gPassword_abDigits[i];
    return Cards_Valid(n) ? n : 0;
}

static s32 price_for(s32 id)
{
    s32 i, orig;
    for (i = g_override_count; i >= 1; i--)
        if (g_overrides[i - 1].id == id)
            return g_overrides[i - 1].price;
    if (id > 722)
        return g_added_default;
    if (g_stock_default < 0) {
        orig = (s32)D_801A8000[id].price;
        return (orig < 0) ? g_added_default : orig;
    }
    return g_stock_default;
}

/* --- Password_UpdateShopScreen replacement --- */
void update_shop(void)
{
    u16 st;
    u8 *cursor;

    func_80039794();
    cursor = (u8 *)gPassword_pDigitCursorWidget;
    if (cursor[0x6c] & 0x40) return;                 /* cursor still sliding */
    if ((D_800EB12C & 0x2008) != 0x2000) return;

    st = D_8016D424;
    switch (st & 0x1f) {
    case 0: {   /* digit entry / navigation */
        if (gInput_wPad1Held & 0xa000) {             /* L1 / R1: move cursor */
            s32 i = gPassword_nDigitIndex;
            if (gInput_wPad1Held & 0x2000) {         /* right */
                if (++i >= 8) { gPassword_nDigitIndex = 7; return; }
                gPassword_nDigitIndex = i;
            } else {                                 /* left */
                if (--i > 0) { gPassword_nDigitIndex = i; }
                else { gPassword_nDigitIndex = 0; return; }
            }
            SD_SEPlayFull(47);
            cursor = (u8 *)gPassword_pDigitCursorWidget;
            Password_SetDigitCursorTarget(cursor);
            *(u16 *)(cursor + 0x60) = 8;
            cursor[0x6c] |= 0x40;
            return;
        }
        if (gInput_wPad1Repeat & 0x5000) {           /* up / down: change digit */
            u8 d = gPassword_abDigits[gPassword_nDigitIndex];
            u8 nd;
            if (gInput_wPad1Repeat & 0x1000)         /* down */
                nd = (d >= 9) ? 0 : (u8)(d + 1);
            else                                     /* up */
                nd = (d == 0) ? 9 : (u8)(d - 1);
            SD_SEPlayFull(7);
            gPassword_abDigits[gPassword_nDigitIndex] = nd;
            Password_RefreshDigitDisplay();
            return;
        }
        if (gInput_wPad1Pressed & 0x20) {            /* Circle: leave shop */
            SD_SEPlayFull(8);
            SD_BGMFadeOut();
            Fade_WaitOut();
            D_8009B26C = D_8009B269;
            return;
        }
        if (gInput_wPad1Pressed & 0x40) {            /* Cross: resolve the number */
            s32 id = lookup_by_card_number();
            D_8016D4DC = (u16)id;
            if (id == 0) { SD_SEPlayFull(9); return; }
            D_8016D424 = 1;
            SD_SEPlayFull(48);
        }
        return;
    }
    case 1:
        if (!(st & 0x8000)) {                        /* kick off the preview */
            D_8016D424 = st | 0x8000;
            func_80029164(0, D_8016D4DC);
            return;
        }
        if (st & 0x4000) {                           /* preview request done */
            u8 *pv = (u8 *)D_8016D4D8;
            pv[0x21] += 8;
            if (pv[0x21] & 0xff) return;
            *(u16 *)(pv + 8) &= ~0x4u;
            SD_SEPlayFull(12);
            D_8016D424 = 2;
            /* fall through into state 2 this frame */
            st = 2;
        } else {
            if (((D_8009B0F4 & 0x3fffff0 & 0xfe00003f) | D_8009B134) != 0) return;
            D_8016D424 = st | 0x4000;
            Password_RecreateCardPreview(D_8016D4DC);
            return;
        }
        /* FALLTHROUGH to case 2 */
    case 2: {
        s32 id = D_8016D4DC, price, owned;
        if (st & 0x8000) {                           /* confirmed: wait for dialog */
            st = D_8016D424;
            if (st & 0x4000) {
                D_8016D424 = st & ~0x4000u;
                if (D_8009B34D == 0) {               /* dialog answered yes -> award */
                    if (id <= 722) Library_UpdateCardUsedFlag(id | 0x400);
                    Duel_AwardCard(id);
                    D_8016D424 = 3;
                    return;
                }
            }
            D_8016D424 = 4;
            return;
        }
        price = price_for(id);
        D_8016D424 = D_8016D424 | 0x8000;
        D_801D5608[0] = price; D_801D5608[1] = id;
        owned = (id <= 722) ? Campaign_TestStoryFlag(id | 0x400) : 0;
        if (owned) { Password_CreateMessageBox(229, 128); return; }
        Password_CreateMessageBox((gLibrary_dwStarchips < (u32)price) ? 228 : 227, 0);
        D_8016D424 = D_8016D424 | 0x4000;
        return;
    }
    case 3: {   /* animate the StarChip deduction, then finish */
        u32 remaining;
        if (!(st & 0x8000)) {
            D_8016D424 = st | 0x8000;
            D_8016D438 = (u32)price_for(D_8016D4DC);
        }
        remaining = D_8016D438;
        if (remaining == 0) { D_8016D424 = 4; }
        else {
            u32 step = remaining >= 10000 ? 1000 : remaining >= 1000 ? 100
                     : remaining >= 100 ? 10 : 1;
            D_8016D438 = remaining - step;
            *(s32 *)(D_801D0000 + 0x7e0) -= (s32)step;
            if (D_8016D438 == 0) D_8016D424 = 4;
        }
        Password_RefreshStarchipDisplay();
        return;
    }
    case 4: {   /* slide the preview back out, then reset */
        u8 *pv = (u8 *)D_8016D4D8;
        if (!(st & 0x8000)) {
            D_8016D424 = st | 0x8000;
            *(u16 *)(pv + 8) |= 4;
        }
        pv[0x21] += 8;
        if (pv[0x21] & 0x80) {
            Password_CreateMessageBox(226, 0);
            D_8016D424 = 0;
        }
        return;
    }
    default:
        return;
    }
}

/* --- config.ini: [defaults] + per-id prices --- */
static void trim(char *s)
{
    char *p = s + strlen(s);
    while (p > s && (p[-1] == '\n' || p[-1] == '\r' || p[-1] == ' ' || p[-1] == '\t')) *--p = 0;
    while (*s == ' ' || *s == '\t') memmove(s, s + 1, strlen(s));
}

static void load_config(void)
{
    FILE *f = g_host->open_asset(g_host, "config.ini");
    char line[256];
    int in_cards = 0;
    if (!f) {
        g_host->log(g_host, "config.ini nao encontrado; usando valores padrao");
        return;
    }
    while (fgets(line, sizeof line, f)) {
        char *eq;
        trim(line);
        if (!line[0] || line[0] == '#' || line[0] == ';') continue;
        if (line[0] == '[') { in_cards = (strcmp(line, "[cards]") == 0); continue; }
        eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        trim(line); trim(eq + 1);
        if (!in_cards) {
            if (strcmp(line, "stock_cards_default") == 0) g_stock_default = (s32)strtol(eq + 1, 0, 10);
            else if (strcmp(line, "added_cards_default") == 0) g_added_default = (s32)strtol(eq + 1, 0, 10);
        } else if (g_override_count < (s32)(sizeof g_overrides / sizeof g_overrides[0])) {
            s32 id = (s32)strtol(line, 0, 10);
            s32 price = (s32)strtol(eq + 1, 0, 10);
            if (id > 0 && price >= 0 && price <= 999999) {
                g_overrides[g_override_count].id = id;
                g_overrides[g_override_count].price = price;
                g_override_count++;
            }
        }
    }
    fclose(f);
}

int MemoriesModInit(const MemoriesModHost *host, MemoriesMod *mod)
{
    g_host = host;
    mod->api = 4;
    mod->name = "Card Number Passwords";

    load_config();
    if (!host->hook(host, (void *)&Password_LookupCardID, (void *)lookup_by_card_number, &g_original_lookup))
        return 0;
    if (!host->hook(host, (void *)&Password_UpdateShopScreen, (void *)update_shop, &g_original_update))
        return 0;
    host->log(host, "passwords numericos ativos; %d precos especificos carregados", g_override_count);
    return 1;
}
