/* story_tower.c -- "Story Tower" (MONKEYKING34479), rebuilt for the standalone
 * 0.3.1 translated core.
 *
 * Reconstructed from the author's native story-tower.aarch64.o (built with -g).
 * The 173 KB of story / dialogue / reaction text, its pointer tables and the
 * mod's own bitmap font are reproduced byte-for-byte in story_data.c; this file
 * reconstructs the code, translated faithfully from the disassembly.
 *
 * The original locks to one PC with a SHA-256 keypad gate (mid_init /
 * mods_missing / seal_ok / tk_sha256 / tk_block / mark_* plus the keypad UI in
 * overlay and pads_hook). For the standalone pack the gate is forced OPEN:
 * `unlocked` is set at init and the "story-tower:gate" block is pre-filled with
 * the valid magic/token, so the keypad branch never runs and those gate-only
 * functions are dropped. What remains: the author credit banner (overlay), the
 * before-duel story pacing + voice-over, and the in-duel reaction voices.
 */
#include "types.h"
#include "pc/mods/modapi.h"     /* pulls in the SDK <stdio.h> (FILE, snprintf) */
#include <string.h>             /* strlen */
#include "story_data.h"

/* ---- game symbols (resolved by the translated loader) ---- */
extern unsigned short gInput_wPad1Pressed, gInput_wPad1Held, gInput_wPad1Repeat;
extern unsigned short gInput_wPad2Pressed, gInput_wPad2Held, gInput_wPad2Repeat;
extern unsigned char  gFreeDuel_bScreenFlags;
extern signed char    gFreeDuel_bCursorRow, gFreeDuel_bCursorColumn;
extern unsigned short gDuel_awPlayerDeck[40];
extern unsigned char  D_801A7AD8[];     /* duel card-record table (28 bytes each) */
extern void FreeDuel_UpdateScreen(void);
extern void Input_UpdatePads(void);
extern int  Duelists_AtCell(int cell);
extern int  Duelists_Available(int id);
extern int  Duel_CalcCardStats(void *record);

/* ===================================================================== */
/* All of .bss as one block so every field is at the offset the original    */
/* used; .data globals are reproduced separately.                           */
/* ===================================================================== */
static unsigned char g_st[0x430];
#define B8(o)   (*(unsigned char  *)(g_st + (o)))
#define I32(o)  (*(int            *)(g_st + (o)))
#define U64(o)  (*(unsigned long long *)(g_st + (o)))
#define PTR(o)  (*(void          **)(g_st + (o)))
#define HOST    ((const MemoriesModHost *)PTR(0x0))

static unsigned g_present[2] = { 0x70726573u, 0x656e7421u };  /* provided "present" */
static unsigned g_rng = 0x92d68ca2u;     /* xorshift32 state (.data+8) */
static int g_cid  = -1;                  /* current story index    (.data+0xc) */
static int g_tag  = -1;                  /* dialogue line          (.data+0x10) */
static int g_sid  = -1;                  /* story/floor id         (.data+0x14) */
static int g_life[2] = { 8000, 8000 };   /* tracked life           (.data+0x18) */

static unsigned char *RD(unsigned off) { return st_rd() + off; }
static const char *S(unsigned off) { return (const char *)(st_str() + off); }

static void orig_pads(void)   { void (*f)(void) = (void (*)(void))PTR(0x10); if (f) f(); }
static void orig_update(void) { void (*f)(void) = (void (*)(void))PTR(0x18); if (f) f(); }

static unsigned xorshift(void)
{
    unsigned x = g_rng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    g_rng = x;
    return x;
}

/* ===================================================================== */
/* Bitmap font (kCode = codepoint->glyph, kAdv = advance, kRows = 21 u16    */
/* rows per 16px glyph). draw via host->fill, one run of set bits at a time. */
/* ===================================================================== */
static unsigned decode_utf8(const unsigned char **ps)
{
    const unsigned char *p = *ps;
    unsigned c = p[0], cp;
    if (c >= 0xf0 && (p[1] & 0xc0) == 0x80) {
        cp = ((c & 7) << 18) | ((p[1] & 0x3f) << 12) | ((p[2] & 0x3f) << 6) | (p[3] & 0x3f);
        *ps += 4;
    } else if (c >= 0xe0 && (p[1] & 0xc0) == 0x80) {
        cp = ((c & 0xf) << 12) | ((p[1] & 0x3f) << 6) | (p[2] & 0x3f);
        *ps += 3;
    } else if (c >= 0xc0 && (p[1] & 0xc0) == 0x80) {
        cp = ((c & 0x1f) << 6) | (p[1] & 0x3f);
        *ps += 2;
    } else {
        cp = c;
        *ps += 1;
    }
    return cp;
}

static int glyph_idx(unsigned cp)
{
    const unsigned short *kCode = (const unsigned short *)RD(RDOFF_kCode);
    int i;
    for (i = 0; i < 0x95; i++)
        if (kCode[i] == cp) return i;
    return 16;     /* fallback glyph */
}

/* integer-scaled draw: num/den pixels per font unit */
static void draw_str_f(int x, int y, const char *s, unsigned rgb, int num, int den)
{
    const unsigned char *p = (const unsigned char *)s;
    const unsigned char *kAdv  = (const unsigned char *)RD(RDOFF_kAdv);
    const unsigned short *kRows = (const unsigned short *)RD(RDOFF_kRows);
    const MemoriesModHost *h = HOST;
    if (!*p) return;
    while (*p) {
        unsigned cp = decode_utf8(&p);
        int g = glyph_idx(cp);
        const unsigned short *rows = kRows + g * 21;
        int r;
        for (r = 0; r < 21; r++) {
            unsigned bits = rows[r];
            int b = 0;
            while (b < 16) {
                if (bits & (1u << b)) {
                    int e = b;
                    while (e < 16 && (bits & (1u << e))) e++;
                    {
                        int x0 = num * b / den + x, x1 = num * e / den + x;
                        int y0 = num * r / den + y, y1 = num * (r + 1) / den + y;
                        if (x1 <= x0) x1 = x0 + 1;
                        if (y1 <= y0) y1 = y0 + 1;
                        h->fill(h, x0, y0, x1 - x0, y1 - y0, rgb, 255);
                    }
                    b = e;
                } else b++;
            }
        }
        x += num * kAdv[g] / den;
    }
}

/* whole-pixel draw: `cell` pixels per font unit */
static void draw_str(int x, int y, const char *s, unsigned rgb, int cell)
{
    draw_str_f(x, y, s, rgb, cell, 1);
}

static int text_w_f(const char *s, int num, int den)
{
    const unsigned char *p = (const unsigned char *)s;
    const unsigned char *kAdv = (const unsigned char *)RD(RDOFF_kAdv);
    int total = 0;
    while (*p) {
        unsigned cp = decode_utf8(&p);
        total += num * kAdv[glyph_idx(cp)] / den;
    }
    return total;
}

/* ===================================================================== */
/* Voice-over bridge                                                        */
/* ===================================================================== */
static void speak(const char *tag)
{
    const MemoriesModHost *h = HOST;
    void (*play)(const char *);
    char buf[96];
    if (!h->setting(h, S(0x1e514), 1))                      /* "voice_lines" */
        return;
    play = (void (*)(const char *))h->find(h, S(0xa4f2));   /* "voice-over:play" */
    if (!play)
        return;
    snprintf(buf, 96, S(0x13ed), tag);                      /* "voice/st-%s.wav" */
    play(buf);
}

/* pick a line from a pool; build its voice tag into `tagbuf`; returns the line.
 * key: per-pool counter index; idbuf: tag prefix; flag: dialogue variant. */
static const char *pick(int key, const char *const *pool, int count,
                        char *tagbuf, const char *idbuf, int flag)
{
    int *ctr = &I32(0x21c);
    int cur = ctr[key];
    int base = g_sid < 0 ? 0 : g_sid;
    int idx = (int)((unsigned)((cur - base) + base * 8 + (g_rng >> 8)) % (unsigned)count);
    ctr[key] = cur + 1;
    if (flag) {
        char ch = 'm';
        if (g_sid >= 0) {
            const unsigned char *e = RD(RDOFF_kDlg) + g_sid * 0x50;
            ch = e[8] == 'f' ? 'f' : 'm';
        } else {
            int tier = I32(0x1b8);
            if (tier >= 1) {
                const unsigned char *e = RD(RDOFF_kG) + tier * 0x50;
                ch = e[8] == 'f' ? 'f' : 'm';
            }
        }
        snprintf(tagbuf, 40, S(0x24c0e), idbuf, idx, ch);   /* "x%s-%d-%c" */
    } else {
        snprintf(tagbuf, 40, S(0xb872), idbuf, idx);        /* "x%s-%d" */
    }
    return pool[idx];
}

/* speak one reaction line (and record it so a replay is suppressed) */
static void show1(int chan, const char *line, const char *tag)
{
    const MemoriesModHost *h = HOST;
    B8(0x28) = (unsigned char)chan;         /* Mark.chan   (bss+0x20+8) */
    PTR(0x30) = (void *)line;               /* Mark.line   (bss+0x20+0x10) */
    snprintf((char *)(g_st + 0x50), 40, S(0x11d21), tag);  /* Mark.tag "%s" (0x20+0x30) */
    I32(0xf8) = (int)strlen(line) * 45 + 1800;             /* Mark.dur (0x20+0xd8) */
    U64(0xf0) = h->now_us(h);                              /* Mark.start (0x20+0xd0) */
    I32(0x1cc) = ++I32(0x24);                              /* spoken_serial = ++Mark.serial */
    I32(0x1d0) = 0;
    I32(0x20) = 1;                                         /* Mark.active */
    speak(tag);
}

/* the opponent speaks a scripted line from kOpp[sex][react] */
static void say_opp(int react)
{
    int tier = I32(0x1b8);
    int sex  = ((unsigned)(tier - 1) < 0x27 && g_sid < 0)
             ? ((const unsigned char *)RD(RDOFF_kArch))[tier] : 3;
    const unsigned char *e = RD(RDOFF_kOpp) + sex * 0xd8 + react * 0x18;
    const char *const *pool = (const char *const *)(*(void **)e);
    int count = *(int *)(e + 8);
    const char *idbuf = (const char *)(*(void **)(e + 0x10));
    int *ctr = &I32(0x28c);
    int cur = ctr[react];
    int base = g_sid < 0 ? 0 : g_sid;
    int idx = (int)((unsigned)((cur - base) + base * 8 + (g_rng >> 8)) % (unsigned)count);
    char tag[40];
    char ch = 'm';
    ctr[react] = cur + 1;
    if (g_sid >= 0) {
        const unsigned char *d = RD(RDOFF_kDlg) + g_sid * 0x50;
        ch = d[8] == 'f' ? 'f' : 'm';
    } else if (tier >= 1) {
        const unsigned char *d = RD(RDOFF_kG) + tier * 0x50;
        ch = d[8] == 'f' ? 'f' : 'm';
    }
    snprintf(tag, 40, S(0x24c0e), idbuf, idx, ch);     /* "x%s-%d-%c" */
    show1(0x4f, pool[idx], tag);
}

/* a multi-line reaction run (win/lose + chatter): set up the display lines and
 * speak the first one through voice-over. */
static void show_run(const char *const *ent, int n, const char *idbuf, int sel)
{
    const MemoriesModHost *h = HOST;
    char tag[40];
    const char *line0 = ent[0];
    (void)n;
    B8(0x28) = *(const unsigned char *)line0;
    PTR(0x30) = (void *)(line0 + 1);
    snprintf((char *)(g_st + 0x50), 40, S(0x2380a), idbuf, sel, 0);  /* "%s%02d-%d" */
    I32(0xf8) = (int)strlen(line0 + 1) * 55 + 2200;
    U64(0xf0) = h->now_us(h);
    I32(0x24) = sel;
    I32(0x1cc) = ++I32(0x24);
    I32(0x1d0) = 0;
    snprintf(tag, 40, S(0x2380a), idbuf, sel, 0);
    speak(tag);
}

/* play a picked reaction line from a pool (raw .rodata offset) */
static void react_line(int chan, int key, unsigned pool_off, int count,
                       unsigned idbuf_off, int flag)
{
    char tag[40];
    const char *line = pick(key, (const char *const *)RD(pool_off), count,
                            tag, S(idbuf_off), flag);
    show1(chan, line, tag);
}

/* the win/lose / chatter run, driven off a story table entry */
static void win_lose_run(int who)
{
    const char *const *ent;
    unsigned fmt;
    if (g_sid >= 0) {
        ent = (const char *const *)(RD(RDOFF_kDlg) + g_sid * 0x50 + (who ? 0x30 : 0x40));
        fmt = who ? 0x25266 : 0xf615;
    } else {
        int tier = I32(0x1b8);
        if (tier < 1) return;
        ent = (const char *const *)(RD(RDOFF_kG) + tier * 0x50 + (who ? 0x30 : 0x40));
        fmt = who ? 0x2bc0 : 0x212eb;
    }
    show_run(ent, 2, S(fmt), who);
}

/* ===================================================================== */
/* Event handlers                                                           */
/* ===================================================================== */
static int react_gate(void)
{
    const MemoriesModHost *h = HOST;
    unsigned long long now = h->now_us(h);
    if (B8(0x1e0)) return 0;                              /* ended */
    if (!h->setting(h, S(0x49d7), 1)) return 0;           /* "show_reactions" */
    if (I32(0x1e4) > 0x17) return 0;                      /* react_n cap */
    if (now - U64(0x210) < 0x5b8d80ULL) return 0;         /* 6s debounce */
    U64(0x210) = now;
    I32(0x1e4)++;
    return 1;
}

static void on_monster(MemoriesModEvent *e)
{
    int id, power;
    unsigned r;
    if (e->phase != 1 || e->c != 0)                      /* AFTER + SUMMON */
        return;
    id = e->b;
    if ((unsigned)id > 0x1d)
        return;
    power = Duel_CalcCardStats(D_801A7AD8 + id * 28) & 0xffff;
    if ((unsigned)(power - 0x4b1) < 0x31f)               /* mid-range: ignore */
        return;
    if (!react_gate())
        return;
    r = xorshift();
    if (id > 0xe) {
        if (power >= 0x7d0)
            (r & 1) ? react_line(0x59, 4, 0x9c60, 0x1e, 0x1404, 0) : say_opp(6);
        else
            react_line(0x59, 6, 0x9d50, 0x10, 0x14a1b, 0);
    } else {
        if (power >= 0x7d0)
            (r & 1) ? react_line(0x59, 0, 0x9b00, 0x1c, 0x28c9, 0) : say_opp(5);
        else
            (r & 1) ? react_line(0x59, 2, 0x9be0, 0x10, 0x13fd, 0) : say_opp(7);
    }
}

static void on_damage(MemoriesModEvent *e)
{
    int who, life, idx, prev, tier, slot;
    if (e->phase != 1)
        return;
    who  = e->a;                                         /* 0 = player, else opp */
    life = e->result;                                    /* new life total (event.result) */
    idx  = who != 0;
    prev = g_life[idx];
    g_life[idx] = life;

    if (life < 1) {                                      /* duel over: win/lose line */
        if (B8(0x1e0)) return;
        B8(0x1e0) = 1;
        win_lose_run(who);
        return;
    }

    B8(0x1e0) = 0;
    if (life >= 0x1195) I32(0x1d8 + idx * 4) = 0;        /* reset lowt on a heal above ~4500 */
    /* damage tier from the new life total */
    if (life < 0x321)        tier = 3;
    else if (life < 0x7d1)   tier = 2;
    else if (life < 0xfa1)   tier = 1;
    else                     tier = 0;

    slot = I32(0x1d8 + idx * 4);                         /* lowt[idx] */
    if (tier > slot) {                                   /* a bigger hit than before */
        unsigned r;
        I32(0x1d8 + idx * 4) = tier;
        U64(0x210) = 0;
        if (!react_gate())
            return;
        if (who == 0) {
            if (tier == 1)      react_line(0x59, 0x15, 0xb340, 0x18, 0x1e938, 0);
            else if (tier == 2) { r = xorshift();
                (r & 1) ? react_line(0x59, 0xd, 0xb400, 0x12, 0x25260, 0)
                        : react_line(0x4f, 0xe, 0xb490, 0x13, 0x7edc, 1); }
            else { r = xorshift();
                (r & 1) ? react_line(0x59, 0x17, 0xb528, 0x24, 0x1aa1e, 0) : say_opp(4); }
        } else {
            if (tier == 1)      say_opp(2);
            else if (tier == 2) { r = xorshift();
                (r & 1) ? say_opp(8) : react_line(0x59, 0xc, 0x9d50, 0x10, 0x14a1b, 0); }
            else { r = xorshift();
                (r & 1) ? say_opp(3) : react_line(0x59, 0x19, 0xb290, 0x16, 0x26961, 0); }
        }
        return;
    }
    if (prev > life) {                                   /* continued drop: occasional chatter */
        unsigned r;
        if ((xorshift() % 100) > 0x59) return;
        if (!react_gate()) return;
        r = xorshift();
        if (who == 0)
            (r & 1) ? react_line(0x59, 0x13, 0xb6f8, 0x24, 0x28ddc, 0) : say_opp(0);
        else
            (r & 1) ? say_opp(1) : react_line(0x59, 0x11, 0xb5d8, 0x24, 0x1aa25, 0);
    }
}

/* ===================================================================== */
/* FreeDuel_UpdateScreen hook: before-duel story + 4-line dialogue pacing.   */
/* ===================================================================== */
static void update_screen(void)
{
    const MemoriesModHost *h = HOST;
    unsigned short pressed = gInput_wPad1Pressed;

    if (!h->applied(h) || !h->setting(h, S(0x533c), 1)) {   /* "show_story" */
        g_cid = -1;
        orig_update();
        return;
    }

    if (g_cid >= 0) {                                       /* a story is showing */
        int thresh = (g_tag < 0) ? 12 : 6;
        if (++I32(0x110) < thresh) { orig_update(); return; }   /* age */
        if (pressed & 0x20) { g_cid = -1; g_tag = -1; orig_update(); return; }
        if (!(pressed & 0xc0)) { orig_update(); return; }
        /* advance: show_dialogue off, or past the 4 lines -> finish */
        if (g_tag >= 3 || !h->setting(h, S(0x1e2c8), 1)) {   /* "show_dialogue" */
            g_sid = g_cid; g_cid = -1; g_tag = -1;
            I32(0x2c8) = 100;                                /* post-story hold */
            I32(0x20) = 0;                                   /* clear Mark */
            orig_update();
            return;
        }
        {
            char buf[24];
            g_tag++;
            I32(0x110) = 0;
            snprintf(buf, 24, S(0x25336), g_cid, g_tag);     /* "p%02d-%d" */
            speak(buf);
        }
        orig_update();
        return;
    }

    /* no story showing: detect a confirmed opponent and open one */
    if (!(pressed & 0xc0)) goto tick;
    if ((gFreeDuel_bScreenFlags & 0x60) || (pressed & 0x20) || gInput_wPad1Held >= 0x1000)
        goto tick;
    {
        int cell = gFreeDuel_bCursorRow * 5 + gFreeDuel_bCursorColumn;
        int id = Duelists_AtCell(cell);
        int i, found;
        if (id < 1) goto tick;

        if (!(B8(0x108) & 1)) {                              /* resolve kStory ids once */
            const unsigned char *kStory = RD(RDOFF_kStory);
            int si;
            for (si = 0; si < 88; si++) {
                char nb[96];
                const char *idp = (const char *)((const void *const *)(kStory + si * 0x18))[0];
                int rid = 0;
                snprintf(nb, 96, S(0x1be58), idp);          /* "yfm-tower:%s" */
                rid = h->duelist_id(h, nb);
                if (rid <= 0) {
                    snprintf(nb, 96, S(0x1be2f), idp);      /* "yfm-tower-test:%s" */
                    rid = h->duelist_id(h, nb);
                }
                I32(0x2cc + si * 4) = rid;
            }
            B8(0x108) = 1;
        }
        found = -1;
        for (i = 0; i < 88; i++)
            if (I32(0x2cc + i * 4) == id) { found = i; break; }
        if (found < 0) goto tick;
        if (!Duelists_Available(id)) goto tick;
        for (i = 0; i < 40; i++)
            if (gDuel_awPlayerDeck[i] == 0) goto tick;      /* deck not full */
        g_cid = found;
        g_tag = -1;
        I32(0x110) = 0;
        orig_update();
        return;
    }

tick:
    {
        int t = I32(0x2c8) - 1;
        if (t < 0) g_sid = -1;
        else I32(0x2c8) = t;
    }
    orig_update();
}

/* Input_UpdatePads hook: passthrough once unlocked (keypad path dropped). */
static void pads_hook(void)
{
    orig_pads();
}

/* ===================================================================== */
/* Overlay: the always-on author credit banner.                             */
/* ===================================================================== */
static unsigned g_sig;

static void overlay(void)
{
    const MemoriesModHost *h = HOST;
    void (*getvp)(int *, int *, int *, int *);
    int w = 0, hh = 0, scale = 1;
    int vx = 0, vy = 0, vw = 0, vh = 0;
    int s, fs, limit, maxw, i;
    int bx, by, iconpx, lineh, textx;
    const unsigned *icon = (const unsigned *)RD(RDOFF_s_credit_icon);  /* 64x64 RGBA */
    static const unsigned soff[6] = { 0x23e87, 0x1be65, 0x2db2, 0x1fffd, 0xce57, 0x6a58 };
    static const unsigned col[6]  = { 0x00ffd54au, 0x00ff9f43u, 0x007fdbffu,
                                      0x00ffffffu, 0x00ffffffu, 0x005cff7au };

    if (!(B8(0x10c) & 1)) return;                           /* unlocked only */
    h->overlay_size(h, &w, &hh, &scale);
    if (scale < 1) scale = 1;
    if (w < 1 || hh < 1) return;
    s = scale;

    getvp = (void (*)(int *, int *, int *, int *))h->symbol(h, S(0x53a2)); /* FusionHelper_GetViewport */
    if (getvp) getvp(&vx, &vy, &vw, &vh);
    if (vw < 1 || vh < 1) { vx = 0; vy = 0; vw = w; vh = hh; }

    /* auto-fit the font so the widest credit line + margins stays within ~26%
     * of the viewport width (matching the original). */
    limit = vw * 26 / 100;
    for (fs = s * 8; fs >= 4; fs--) {
        maxw = 0;
        for (i = 0; i < 6; i++) {
            int tw = text_w_f(S(soff[i]), fs, 12);
            if (tw > maxw) maxw = tw;
        }
        if (maxw + s * 110 <= limit) break;
    }
    if (fs < 4) fs = 4;
    maxw = 0;
    for (i = 0; i < 6; i++) {
        int tw = text_w_f(S(soff[i]), fs, 12);
        if (tw > maxw) maxw = tw;
    }

    lineh   = fs * 21 / 12 + s * 2;      /* glyph is 21 rows tall */
    iconpx  = lineh * 6;                 /* square author icon, as tall as the text */
    bx      = vx + 4 * s;
    by      = vy + 4 * s;
    textx   = bx + iconpx + 6 * s;

    h->fill(h, bx - 2 * s, by - 2 * s, iconpx + maxw + 14 * s, iconpx + 4 * s, 0, 170);

    /* the author icon: one fill per run of same-colour opaque pixels */
    {
        int py, px;
        int cell = iconpx / 64; if (cell < 1) cell = 1;
        for (py = 0; py < 64; py++) {
            for (px = 0; px < 64; ) {
                unsigned p = icon[py * 64 + px];
                unsigned a = p >> 24;
                if (!a) { px++; continue; }
                {
                    int e = px;
                    while (e < 64 && icon[py * 64 + e] == p) e++;
                    h->fill(h, bx + px * cell, by + py * cell,
                            (e - px) * cell, cell, p & 0xffffff, a);
                    px = e;
                }
            }
        }
    }

    for (i = 0; i < 6; i++)
        draw_str_f(textx, by + lineh * i, S(soff[i]), col[i], fs, 12);
}

static unsigned overlay_signature(void)
{
    if (!(B8(0x10c) & 1)) return 0;
    return ++g_sig;
}

/* ===================================================================== */
/* Lifecycle                                                                */
/* ===================================================================== */
static void applied(int on)
{
    if (!on) { g_cid = -1; g_tag = -1; I32(0x20) = 0; }
    B8(0x108) = 0;      /* re-resolve story ids */
}

static void reset(void)
{
    g_cid = -1; I32(0x20) = 0; g_sid = -1; g_tag = -1; B8(0x108) = 0;
}

int MemoriesModInit(const MemoriesModHost *host, MemoriesMod *mod)
{
    if (host->api < 12)
        return 0;
    PTR(0x0) = (void *)host;                 /* g_host */
    /* pre-fill the gate block with the valid magic/token: always "unlocked" */
    I32(0x8) = (int)0x727f87d9;
    I32(0xc) = (int)0x2825efb7;
    B8(0x10c) = 1;                           /* unlocked */

    mod->api = 12;
    mod->applied = applied;
    mod->reset = reset;
    mod->overlay = overlay;
    mod->overlay_signature = overlay_signature;

    host->provide(host, S(0x1be41), &g_st[0x8]);   /* "gate"    -> s_gate */
    host->provide(host, S(0x3f52), g_present);      /* "present" */
    g_rng ^= (unsigned)host->now_us(host);
    if (!g_rng) g_rng = 0x92d68ca2u;

    if (host->subscribe) {
        host->subscribe(host, 15 /* MEMORIES_EVENT_MONSTER */, 0, (MemoriesModCallback)on_monster);
        host->subscribe(host, 1  /* MEMORIES_EVENT_DAMAGE  */, 0, (MemoriesModCallback)on_damage);
    }
    if (host->hook) {
        host->hook(host, (void *)Input_UpdatePads, (void *)pads_hook, (void **)&g_st[0x10]);
        host->hook(host, (void *)FreeDuel_UpdateScreen, (void *)update_screen, (void **)&g_st[0x18]);
    }
    return 1;
}
