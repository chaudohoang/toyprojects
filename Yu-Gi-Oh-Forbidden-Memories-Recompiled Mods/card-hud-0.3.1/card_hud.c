/* card_hud.c -- Card HUD, reconstructed from the author's native .aarch64.o
 * for the 0.3.x "translated" Android core. The per-machine story-tower gate
 * (Input_UpdatePads guard + story-tower:gate/present token checks) is removed;
 * the in-duel scene gate is kept so the HUD only draws on the field.
 *
 * Shows ATK/DEF under each field monster (both sides), coloured by how the
 * stat compares with the card's base (green up, red down, white/gold/blue
 * neutral) and by terrain. Positions come from the game's own projection of
 * each field card (func_80015DFC / func_80015EF4).
 */
#include "types.h"
#include "psyq/libgte.h"
#include "psyq/libgpu.h"
#include "psyq/libgs.h"
#include "game/duel_card.h"
#include "game/display_projection.h"
#include "game/duel_display.h"
#include "game/func_80015EF4.h"
#include "pc/mods/modapi.h"
#include <stdio.h>
#include <string.h>

/* ---- game symbols the native build referenced by address-name ---- */
extern DuelCardRecord D_801A7AD8[];          /* field card records (0x1C each) */
extern u8  D_8009B26C;                        /* duel sub-state (low 5 bits) */
extern u8  D_8009B26E;                        /* duel phase byte */
extern u8  D_800E9DB0[];                       /* +0xC: current field draw fn ptr */
extern u8  D_800F2848[];                       /* +0xE: projection screen distance */
extern u8  D_800F2C40[];                       /* +0x2A5F: field-visible flag */
extern MATRIX D_800FE148;                      /* field view matrix */
extern u16 gDuel_wSceneStateFlags;
extern s32 gDuel_adwCardStats[];
void func_80015DFC(DisplayProjectionTrackedObject *object);

#define NSLOT 30

static const MemoriesModHost *host;
static int (*orig_field)(void);
static void (*orig_move)(DisplayProjectionTrackedObject *);
static void (*orig_card)(void *, POLY_GT4 *, POLY_FT4 *, s32 *);

static int alive[NSLOT];
static int text_x[NSLOT];
static int text_y[NSLOT];

static int setting(const char *key, int fallback)
{
    return host->setting(host, key, fallback);
}

/* True only in the field-draw part of a running duel -- the same guard the
 * native frame()/overlay() used, minus the story-tower token. */
static int in_field_scene(void)
{
    unsigned f;
    if ((D_8009B26C & 0x1f) != 3) return 0;
    if (D_8009B26E != 0x81) return 0;
    f = gDuel_wSceneStateFlags & 0xf;
    if (f < 3 || f > 11) return 0;                       /* cmn/b.lo range */
    if (*(void **)(D_800E9DB0 + 0xc) != (void *)&Duel_DrawFieldCards) return 0;
    if (D_800F2C40[0x2a5f] == 0) return 0;
    return 1;
}

/* index of a field record in D_801A7AD8, or -1 */
static int slot_of(void *rec)
{
    long d = (char *)rec - (char *)D_801A7AD8;
    long i;
    if (d < 0 || d % (long)sizeof(DuelCardRecord)) return -1;
    i = d / (long)sizeof(DuelCardRecord);
    return (i >= 0 && i < NSLOT) ? (int)i : -1;
}

/* --- frame: drop the whole table when we leave the field --- */
static void frame(void)
{
    if (!in_field_scene())
        memset(alive, 0, sizeof alive);
}

/* --- func_80015DFC hook: the game projects each field card; keep the
 *     projected screen position (record's 0x08/0x0A) for its slot. --- */
static void move_hook(DisplayProjectionTrackedObject *obj)
{
    int i = slot_of(obj);
    orig_move(obj);
    if (i >= 0) {
        alive[i]  = 1;
        text_x[i] = (s16)obj->screen_x + 0x1a;
        text_y[i] = (s16)obj->screen_y + 0x3c;
    }
}

/* --- func_80015EF4 hook: refine the slot position to the card quad's
 *     on-screen centre (projected 4 corners of the field tile). --- */
static void card_hook(void *recordv, POLY_GT4 *prim, POLY_FT4 *sprite, s32 *color)
{
    DuelCardRecord *rec = (DuelCardRecord *)recordv;
    int i = slot_of(rec);
    void *object;

    if (i < 0) { orig_card(recordv, prim, sprite, color); return; }

    object = rec->object;
    orig_card(recordv, prim, sprite, color);
    if (!object) return;

    {
        int cx = *(u16 *)((char *)object + 0x30);   /* typed tile coords */
        int cz = *(u16 *)((char *)object + 0x34);
        int ex[4] = { cx - 0x1a, cx + 0x1a, cx - 0x1a, cx + 0x1a };
        int ez[4] = { cz + 0x1d, cz + 0x1d, cz - 0x1e, cz - 0x1e };
        int minx = 9999, maxx = -9999, maxy = -9999, ok = 0, k;

        SetGeomScreen(*(s16 *)(D_800F2848 + 0xe));
        SetGeomOffset(160, 108);
        GsSetLsMatrix(&D_800FE148);
        for (k = 0; k < 4; k++) {
            SVECTOR v; PSXLONG sxy, p, flag;
            v.vx = (short)ex[k]; v.vy = 0; v.vz = (short)ez[k]; v.pad = 0;
            if (RotTransPers(&v, &sxy, &p, &flag) >= 1) {
                int sx = (s16)(sxy & 0xffff);
                int sy = (s16)((sxy >> 16) & 0xffff);
                if (sx < minx) minx = sx;
                if (sx > maxx) maxx = sx;
                if (sy > maxy) maxy = sy;
                ok++;
            }
        }
        if (ok > 2) {
            alive[i]  = 1;
            text_x[i] = (minx + maxx) / 2;
            text_y[i] = maxy;
        }
    }
}

/* --- Duel_DrawFieldCards hook: a fresh field pass, so forget last pass. --- */
static int field_hook(void)
{
    memset(alive, 0, sizeof alive);
    return orig_field();
}

/* draw `text` centred on (cx) with a black outline, main colour rgb */
static void draw_outlined(int cx, int y, const char *text, u32 rgb, int scale)
{
    int w = host->text_width(host, text, scale);
    int x = cx - w / 2;
    int dx, dy;
    for (dy = -1; dy <= 1; dy++)
        for (dx = -1; dx <= 1; dx++)
            if (dx || dy)
                host->draw_text(host, x + dx, y + dy, text, 0x000000, scale);
    host->draw_text(host, x, y, text, rgb, scale);
}

/* colour for a stat given its live and base value, with a terrain tint */
static u32 stat_colour(int live, int base, int is_atk, int terrain)
{
    u32 c;
    if (live > base)        c = 0x66ff88;              /* boosted: green  */
    else if (live < base)   c = 0xff6a6a;              /* lowered: red    */
    else if (is_atk)        c = (live > 2999) ? 0xffe04a : 0xffffff; /* gold/white */
    else                    c = 0x7fd6ff;              /* def neutral: blue */
    if (terrain)            c = ((c >> 1) & 0x3f3f3f) | 0x404040; /* dim + tint */
    return c;
}

/* --- overlay: the actual HUD --- */
static void overlay(void)
{
    int w, h, scale, size, ox, oy, slot;

    if (!host) return;
    if (!host->find) return;
    if (!in_field_scene()) return;
    if (!setting("show_hud", 1)) return;

    host->overlay_size(host, &w, &h, &scale);
    if (w < 1 || h < 1 || scale < 4) return;

    size = setting("size", 0);
    ox   = setting("ox", 0);
    oy   = setting("oy", 0);
    (void)size;

    for (slot = 0; slot < NSLOT; slot++) {
        DuelCardRecord *rec;
        int id, type, atk, def, terrain, cx, cy;
        char a[12], d[12];

        if (!alive[slot]) continue;
        rec = &D_801A7AD8[slot];
        id = rec->card_id;
        if (id < 1) continue;
        type = (gDuel_adwCardStats[id - 1] >> 28) & 7;
        if (type > 4) continue;                         /* monsters only */

        {
            s32 packed = Duel_CalcCardStats(rec);
            atk = packed & 0xffff;
            def = (packed >> 16) & 0xffff;
        }
        terrain = (rec->flags & 0x1000) != 0;
        snprintf(a, sizeof a, "%d", atk);
        snprintf(d, sizeof d, "%d", def);

        cx = text_x[slot] + ox;
        cy = text_y[slot] + oy;
        /* ATK a touch left, DEF a touch right, both just under the card */
        draw_outlined(cx - 14, cy, a, stat_colour(atk, rec->attack, 1, terrain), scale);
        draw_outlined(cx + 14, cy, d, stat_colour(def, rec->defense, 0, terrain), scale);
    }
}

/* the host re-runs overlay() only when this changes; cheap content hash */
static unsigned overlay_signature(void)
{
    unsigned sig = 0;
    int i;
    if (!in_field_scene() || !setting("show_hud", 1))
        return 0;
    for (i = 0; i < NSLOT; i++)
        if (alive[i]) {
            int id = D_801A7AD8[i].card_id;
            sig = sig * 131 + (unsigned)(id + text_x[i] * 7 + text_y[i] * 13 + 1);
        }
    return sig ? sig : 1;
}

int MemoriesModInit(const MemoriesModHost *h, MemoriesMod *mod)
{
    host = h;
    mod->api  = 4;
    mod->name = "Card HUD";
    mod->frame = frame;
    mod->overlay = overlay;
    mod->overlay_signature = overlay_signature;

    if (!host->hook(host, (void *)&Duel_DrawFieldCards, (void *)field_hook, (void **)&orig_field))
        return 0;
    if (!host->hook(host, (void *)&func_80015DFC, (void *)move_hook, (void **)&orig_move))
        return 0;
    if (!host->hook(host, (void *)&func_80015EF4, (void *)card_hook, (void **)&orig_card))
        return 0;
    host->provide(host, "alive", alive);
    return 1;
}
