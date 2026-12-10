/* voice_over.c -- Voice-over (Long tieng), reconstructed from the author's
 * native voice-over.aarch64.o (MONKEYKING34479, v1.9.1) for the 0.3.x
 * "translated" Android core.
 *
 * What was reverse-engineered byte-for-byte from the shipped object:
 *   - the voice.pak (YVP1) reader + its stream cipher (load_blob / pak_decode);
 *   - the clip-name templates and the alias.txt redirection (play_file);
 *   - the text-box poller that turns dialog pages, choices and story-flag
 *     branches into clip names (frame_cb), with its 148 KB story-branch table
 *     embedded verbatim in voice_branch_table.c;
 *   - loudness levelling + soft limiter (voice_level) and music ducking.
 *
 * The per-machine "story-tower" gate the native build carried (a
 * host->find("story-tower:gate") magic/token check in play_file, an
 * Input_UpdatePads guard that drove the poller, and a "missing story-tower"
 * overlay) is removed: the poller now runs as mod->frame and playback is
 * unconditional, so the voices work standalone on the 0.3.1 core.
 *
 * The pak's cipher key is SHA-256 of a fixed block inside the object; that
 * digest collapses to one 64-bit constant, VOICE_KEY below, verified by
 * decoding 5344/5345 clips of the real 567 MB pak to valid RIFF/WAVE.  No
 * SHA-256 is needed at run time.
 */
#include "types.h"
#include "pc/mods/modapi.h"
#include "pc/mods/mod_types.h"
#include "game/text_box_lifecycle.h"   /* TextBox_Create, TextBox_CreateFlagged */
#include "pc/text/entry_layout.h"      /* TextEntries_Pool */
#include "game/campaign_flags.h"       /* Campaign_TestStoryFlag */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

/* ---- game data symbols referenced directly by the native build ---- */
extern unsigned char D_800EB0F8[];     /* the four duel text boxes, 100 bytes each */
extern signed char   gDialog_bChoice;  /* the option the player is on */

/* ---- the embedded story-branch table (voice_branch_table.c) ---- */
extern const unsigned char voice_branch_table[];
#define BRANCH_COUNT 4930
#define BRANCH_STRIDE 30
/* entry layout: {u16 textid@0, u16 page@2, u16 flag@4,
 *                char match_page[16]@6, char match_choice[8]@22} */

/* ---- the pak cipher (see header) ---- */
#define VOICE_KEY   0xf0ed2f80a0c8172fULL
#define VOICE_GAMMA 0x9e3779b97f4a7c15ULL

/* ================= global state ================= */
static const MemoriesModHost *host;

static void *orig_create;
static void *orig_flagged;

static void *spu_set;                  /* Spu_SetBusVolume(bus, volume) or NULL */
static void *spu_get;                  /* Spu_GetBusVolume(bus) or NULL */

static int   g_cur_sound = -1;         /* the handle of the voice now playing */
static int   g_last_text = -1;         /* last text id seen (debug HUD) */
static int   g_last_box;               /* its box */
static uint64_t g_show_time;           /* when, for the HUD timer */

/* per-text-box bookkeeping (box id 0..31; only 0..3 are tracked in full) */
static int  box_text[32];              /* text id in each box, -1 = none */
static int  box_timer[32];             /* page counter in each box, -1 = idle */
static int  box_state[4];              /* last frame's state nibble */
static int  box_ready[4];              /* last frame's "page ready" bit */
static char box_page[4][24];           /* story-branch suffix built up */
static char box_choice[4][12];         /* the choices taken: "c" + digits */
static int  box_choice_val[4];         /* gDialog_bChoice snapshot */

static unsigned char seen[0x200];      /* text ids 0..0xfff already logged */

/* music ducking */
static int      duck_saved;
static int      save_vol0, save_vol1, save_vol2;
static uint64_t duck_until;

/* the "alive" liaison token other mods can find (magic, version) */
static const unsigned alive_token[2] = { 0x7a63210eu, 5u };

/* voice.pak index, loaded once */
static int    pak_index_loaded;
static void  *pak_index;               /* array of {u64 hash, u32 off, u32 size} */
static unsigned pak_index_count;

/* alias.txt, loaded once */
static int    alias_loaded;
static unsigned alias_size;
static char  *alias_data;
static int    alias_hit;               /* the current play matched an alias line */

/* ================= the pak reader ================= */

/* splitmix64 finaliser */
static uint64_t sm_mix(uint64_t z)
{
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

/* decrypt a clip in place: keystream block k = splitmix64(key^hash + (k+1)*GAMMA) */
static void pak_decode(unsigned char *buf, unsigned size, uint64_t name_hash)
{
    uint64_t s = VOICE_KEY ^ name_hash;
    unsigned i, j;
    for (i = 0; i < size; i += 8) {
        uint64_t ks;
        unsigned char kb[8];
        s += VOICE_GAMMA;
        ks = sm_mix(s);
        for (j = 0; j < 8; j++) kb[j] = (unsigned char)(ks >> (8 * j));
        for (j = 0; j < 8 && i + j < size; j++) buf[i + j] ^= kb[j];
    }
}

/* FNV-1a 64 of the lowercased name (what the pak index is keyed by) */
static uint64_t fnv1a(const char *s)
{
    uint64_t h = 0xcbf29ce484222325ULL;
    unsigned char c;
    while ((c = (unsigned char)*s++) != 0) {
        if (c >= 'A' && c <= 'Z') c |= 0x20;
        h = (h ^ c) * 0x100000001b3ULL;
    }
    return h;
}

/* Load one named blob: try the pak (decrypted), else a loose file.
 * Returns malloc'd bytes and *out_size, or NULL. */
static void *load_blob(const char *name, int *out_size)
{
    const char *slash = strrchr(name, '/');
    const char *leaf = slash ? slash + 1 : name;
    uint64_t h;
    FILE *f;

    /* one-time index load */
    if (!pak_index_loaded) {
        pak_index_loaded = 1;
        f = host->open_asset(host, "voice/voice.pak");
        if (f) {
            unsigned hdr[2];
            if (fread(hdr, 1, 8, f) == 8 && memcmp(hdr, "YVP1", 4) == 0) {
                unsigned count = hdr[1];
                if (count - 1u <= 0x1869eu) {        /* count in [1, 100511] */
                    pak_index = malloc((size_t)count * 16);
                    if (pak_index) {
                        if (fread(pak_index, 16, count, f) == count)
                            pak_index_count = count;
                        else { free(pak_index); pak_index = NULL; }
                    }
                }
            }
            fclose(f);
        }
    }

    h = fnv1a(leaf);

    if (pak_index && pak_index_count) {
        /* lower_bound by hash */
        const unsigned char *idx = (const unsigned char *)pak_index;
        unsigned lo = 0, hi = pak_index_count;
        while (lo < hi) {
            unsigned mid = (lo + hi) >> 1;
            uint64_t eh;
            memcpy(&eh, idx + (size_t)mid * 16, 8);
            if (eh < h) lo = mid + 1; else hi = mid;
        }
        if (lo < pak_index_count) {
            const unsigned char *e = idx + (size_t)lo * 16;
            uint64_t eh; unsigned off, size;
            memcpy(&eh, e, 8);
            memcpy(&off, e + 8, 4);
            memcpy(&size, e + 12, 4);
            if (eh == h && size - 1u < 0x800000u) {
                f = host->open_asset(host, "voice/voice.pak");
                if (f) {
                    unsigned char *buf = malloc(size);
                    if (buf) {
                        if (fseek(f, (long)off, SEEK_SET) == 0 &&
                            fread(buf, 1, size, f) == size) {
                            fclose(f);
                            pak_decode(buf, size, h);
                            *out_size = (int)size;
                            return buf;
                        }
                        free(buf);
                    }
                    fclose(f);
                }
                return NULL;
            }
        }
    }

    /* loose file fallback, plain (no decode) */
    f = host->open_asset(host, name);
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    {
        long size = ftell(f);
        fseek(f, 0, SEEK_SET);
        if ((unsigned long)(size - 1) < 0x800000u) {
            unsigned char *buf = malloc((size_t)size);
            if (buf) {
                if (fread(buf, 1, (size_t)size, f) == (size_t)size) {
                    fclose(f);
                    *out_size = (int)size;
                    return buf;
                }
                free(buf);
            }
        }
    }
    fclose(f);
    return NULL;
}

/* ================= loudness levelling ================= */

/* RMS-normalise then soft-limit, exactly as the native build did:
 * scale = gain*32768/rms, clamped to [0.5, 12]; samples below |0.6| of the
 * scaled range stay linear, above it bend smoothly toward |0.99|. */
static void voice_level(short *pcm, unsigned n, float gain)
{
    double sumsq = 0.0;
    unsigned i;
    float scale;
    if (n == 0) return;
    for (i = 0; i < n; i++) { double v = pcm[i]; sumsq += v * v; }
    sumsq /= (double)n;
    if (sumsq < 1.0) return;                     /* silence: leave it */
    scale = (float)(gain * 32768.0 / __builtin_sqrt(sumsq));
    if (scale > 12.0f) scale = 12.0f;
    if (scale < 0.5f)  scale = 0.5f;
    for (i = 0; i < n; i++) {
        float x = (float)pcm[i];
        float lin = scale * x;                   /* scaled sample */
        float a = lin * (1.0f / 32768.0f);       /* ... in [-1,1]-ish */
        float mag = a < 0.0f ? -a : a;
        float out;
        if (mag <= 0.6f) {
            out = a;                             /* linear region */
        } else {
            float t = (mag - 0.6f) / 0.4f;
            float s = 1.0f - 1.0f / (1.0f + t + gain * t * t);
            float m = 0.6f + 0.4f * s;
            if (m > 0.99f) m = 0.99f;
            out = a < 0.0f ? -m : m;
        }
        {
            int v = (int)(out * 32640.0f);
            if (v > 32767) v = 32767;
            if (v < -32768) v = -32768;
            pcm[i] = (short)v;
        }
    }
}

/* ================= music ducking ================= */

static void duck_begin(long ms)
{
    uint64_t now;
    if (!spu_set || !spu_get) return;
    if (!host->setting(host, "duck_music", 1)) return;
    now = host->now_us(host);
    if (!duck_saved) {
        int (*get)(int) = (int (*)(int))spu_get;
        save_vol0 = get(0);
        save_vol1 = get(1);
        save_vol2 = get(2);
        duck_saved = 1;
    }
    {
        void (*set)(int, int) = (void (*)(int, int))spu_set;
        set(0, save_vol0 * 15 / 100);
        set(2, save_vol2 * 15 / 100);
        set(1, save_vol1 * 55 / 100);
    }
    duck_until = now + (uint64_t)ms * 1000 + 300000;   /* +300 ms tail */
}

static void duck_restore(void)
{
    void (*set)(int, int) = (void (*)(int, int))spu_set;
    duck_saved = 0;
    set(0, save_vol0);
    set(1, save_vol1);
    set(2, save_vol2);
}

/* ================= play one clip ================= */

/* Build the clip's bytes from `name`, parse the WAV, and start it.
 * Returns 1 if a voice was played. */
static int play_file(const char *name)
{
    const char *slash, *leaf;
    int size = 0;
    unsigned char *blob = NULL;

    if (!host) return 0;

    /* alias.txt redirection: a line "<leaf> <target>" plays voice/<target> */
    alias_hit = 0;
    slash = strrchr(name, '/');
    leaf = slash ? slash + 1 : name;

    if (!alias_loaded) {
        alias_loaded = 1;
        alias_data = load_blob("voice/alias.txt", (int *)&alias_size);
    }
    if (alias_data && alias_size >= 4 && strlen(leaf) <= 0x3c) {
        char key[96];
        int keylen;
        snprintf(key, sizeof key, "\n%s ", leaf);
        keylen = (int)strlen(key);
        if ((int)alias_size > keylen) {
            unsigned i;
            for (i = 0; (int)i + keylen <= (int)alias_size; i++) {
                if (alias_data[i] == '\n' &&
                    memcmp(alias_data + i, key, (size_t)keylen) == 0) {
                    /* target runs from here to the next CR/LF */
                    unsigned start = i + keylen, j = start;
                    char path[96];
                    alias_hit = 1;
                    while (j < alias_size && alias_data[j] != '\n' &&
                           alias_data[j] != '\r')
                        j++;
                    if (j > start && (j - start) <= 0x3c) {
                        unsigned len = j - start;
                        memcpy(path, "voice/", 6);
                        memcpy(path + 6, alias_data + start, len);
                        path[6 + len] = 0;
                        blob = load_blob(path, &size);
                    }
                    break;
                }
            }
        }
    }

    /* no alias line matched -> play the name as given */
    if (!blob && !alias_hit)
        blob = load_blob(name, &size);
    if (!blob) return 0;

    /* parse RIFF/WAVE: find fmt (PCM16 mono/stereo) and data */
    if (size < 0xc || memcmp(blob, "RIFF", 4) != 0 ||
        memcmp(blob + 8, "WAVE", 4) != 0 || size < 0x14) {
        free(blob);
        return 0;
    }
    {
        unsigned off = 12;
        int have_fmt = 0, channels = 0, rate = 0;
        unsigned data_off = 0, data_len = 0;
        while (off + 8 <= (unsigned)size) {
            unsigned clen;
            memcpy(&clen, blob + off + 4, 4);
            if (memcmp(blob + off, "fmt ", 4) == 0) {
                unsigned short fmt, bits, ch;
                if (clen < 0x10 || off + 0x18 > (unsigned)size) break;
                memcpy(&fmt, blob + off + 8, 2);
                memcpy(&ch, blob + off + 10, 2);
                memcpy(&rate, blob + off + 12, 4);
                memcpy(&bits, blob + off + 22, 2);
                if ((fmt != 0xfffe && fmt != 1) || bits != 16 ||
                    ch < 1 || ch > 2) {
                    host->log(host, "voice: %s is not PCM 16-bit mono/stereo",
                              name);
                    free(blob);
                    return 0;
                }
                channels = ch;
                have_fmt = 1;
            } else if (memcmp(blob + off, "data", 4) == 0) {
                if (!have_fmt) break;
                if (clen - 1u >= 0x800000u) break;
                if (off + 8 + clen > (unsigned)size) break;
                data_off = off + 8;
                data_len = clen;
                break;
            }
            off += 8 + clen + (clen & 1);           /* word-aligned chunks */
        }
        if (!have_fmt || !data_len) { free(blob); return 0; }

        /* levelling */
        if (host->setting(host, "voice_loud", 1)) {
            float gain;
            if (host->setting(host, "voice_extra", 0))
                gain = 0.4f;
            else
                gain = host->setting(host, "duck_music", 1) ? 0.3f : 0.24f;
            voice_level((short *)(blob + data_off), data_len >> 1, gain);
        }

        /* hand it to the sound engine */
        if (g_cur_sound >= 0) {
            host->sound_free(host, g_cur_sound);
            g_cur_sound = -1;
        }
        {
            unsigned frames = data_len / (unsigned)(channels * 2);
            int snd = host->sound_add(host, (const short *)(blob + data_off),
                                      frames, channels, (unsigned)rate);
            if (snd < 0) { free(blob); return 0; }
            g_cur_sound = snd;
            host->sound_play(host, snd, 255, 0);
            duck_begin((long)((uint64_t)frames * 1000 / (rate ? rate : 24000)));
        }
    }
    free(blob);
    return 1;
}

/* ================= debug log (voice/pages.log) ================= */
static void dbg(const char *fmt, int a, int b, int c)
{
    FILE *f;
    char line[120];
    int n;
    if (!host->setting(host, "debug_pages", 0)) return;
    f = host->open_data(host, "voice/pages.log", "ab");
    if (!f) f = host->open_data(host, "pages.log", "ab");
    if (!f) return;
    n = snprintf(line, sizeof line, fmt, a, b, c);
    fwrite(line, 1, (size_t)n, f);
    fclose(f);
}

/* ================= clip-name builders ================= */

/* A freshly-opened box with no page history: try the specific variants. */
static void play_first(int box, int text_id)
{
    char buf[64];
    snprintf(buf, sizeof buf, "voice/text-%d-i%d.wav", text_id, box);
    if (play_file(buf)) return;
    snprintf(buf, sizeof buf, "voice/text-%d-p0.wav", text_id);
    if (play_file(buf)) return;
    snprintf(buf, sizeof buf, "voice/text-%d.wav", text_id);
    play_file(buf);
}

/* ================= event hooks ================= */

/* A dialog box opened: remember it and (for stray boxes) voice it at once. */
static void on_text(int box, int text_id)
{
    if (text_id < 0) return;
    g_last_text = text_id;
    g_last_box = box;
    g_show_time = host->now_us(host);

    if (text_id <= 0xfff) {
        unsigned bit = 1u << (text_id & 7);
        if (!(seen[text_id >> 3] & bit)) {
            seen[text_id >> 3] |= bit;
            if (host->setting(host, "show_ids", 0)) {
                FILE *f = host->open_data(host, "voice/seen.txt", "ab");
                if (!f) f = host->open_data(host, "seen.txt", "ab");
                if (f) {
                    char b[40];
                    int n = snprintf(b, sizeof b, "text-%d\n", text_id);
                    fwrite(b, 1, (size_t)n, f);
                    fclose(f);
                }
            }
        }
    }

    dbg("create idx=%d id=%d\n", box, text_id, 0);

    if (box <= 0x1f) {
        box_text[box] = text_id;
        box_timer[box] = -1;
        if (box <= 3) {
            box_state[box] = 0;
            box_ready[box] = 0;
            box_page[box][0] = 0;
            box_choice[box][0] = 0;
        }
    } else {
        play_first(box, text_id);
    }
}

/* TextBox_Create / TextBox_CreateFlagged wrappers */
static void *hook_create(s32 index, s32 string_id, s32 x, s32 y, s32 w, s32 h)
{
    void *(*orig)(s32, s32, s32, s32, s32, s32) =
        (void *(*)(s32, s32, s32, s32, s32, s32))orig_create;
    void *r = orig(index, string_id, x, y, w, h);
    on_text(index, string_id);
    return r;
}

static void *hook_flagged(s32 index, s32 string_id, s32 x, s32 y, s32 w, s32 h,
                          s32 flags)
{
    void *(*orig)(s32, s32, s32, s32, s32, s32, s32) =
        (void *(*)(s32, s32, s32, s32, s32, s32, s32))orig_flagged;
    void *r = orig(index, string_id, x, y, w, h, flags);
    on_text(index, string_id);
    return r;
}

/* A monster was summoned face-up: voice its card line. */
static void on_monster(MemoriesModEvent *ev)
{
    if (ev->phase != MEMORIES_AFTER) return;
    if (ev->c != MEMORIES_MONSTER_SUMMON) return;
    if (host->setting(host, "voice_cards", 1)) {
        char buf[64];
        snprintf(buf, sizeof buf, "voice/card-%d.wav", ev->a);
        play_file(buf);
    }
}

/* ================= per-frame poller ================= */

/* find table rows matching (text,page,page_suffix,choice) and, when their
 * story flag is set, append "f<flag>" to the page suffix; up to three. */
static int branch_refine(int idx)
{
    int pass;
    for (pass = 0; pass < 3; pass++) {
        unsigned e;
        int appended = 0;
        for (e = 0; e < BRANCH_COUNT; e++) {
            const unsigned char *r = voice_branch_table + (size_t)e * BRANCH_STRIDE;
            unsigned short textid, page, flag;
            memcpy(&textid, r, 2);
            memcpy(&page, r + 2, 2);
            memcpy(&flag, r + 4, 2);
            if (textid != (unsigned short)box_text[idx]) continue;
            if (page != (unsigned short)box_timer[idx]) continue;
            if (strcmp((const char *)(r + 6), box_page[idx]) != 0) continue;
            if (strcmp((const char *)(r + 22), box_choice[idx]) != 0) continue;
            if (!Campaign_TestStoryFlag(flag)) continue;
            {
                int l = (int)strlen(box_page[idx]);
                int w = snprintf(box_page[idx] + l, (size_t)(24 - l), "f%d", flag);
                if (l + w < 24 && w > 0) { appended = 1; break; }
                box_page[idx][l] = 0;              /* did not fit: undo */
            }
        }
        if (!appended) break;
    }
    return 0;
}

static void frame_cb(void)
{
    int idx;

    /* lift the music duck once its time is up */
    if (duck_saved && host->now_us(host) > duck_until && duck_saved)
        duck_restore();

    for (idx = 0; idx < 4; idx++) {
        unsigned char *box = &D_800EB0F8[idx * 100];
        int state_byte = box[0x51];
        unsigned char *entry;
        int ready_byte;
        short page16;
        unsigned short cur;
        int st;
        {
            unsigned short eidx;
            memcpy(&eidx, box + 0x5c, 2);
            entry = (unsigned char *)TextEntries_Pool() + (unsigned)eidx * 28;
        }
        ready_byte = entry[0x11];
        memcpy(&page16, box + 0x34, 2);

        if (page16 < 0) {                          /* box live, 0x36 = text id */
            memcpy(&cur, box + 0x36, 2);
            if (box_text[idx] != cur) {
                box_timer[idx] = -1;
                dbg("resync idx=%d id=%d\n", idx, cur, 0);
                box_text[idx] = cur;
                box_state[idx] = 0;
                box_ready[idx] = 0;
                box_page[idx][0] = 0;
                box_choice[idx][0] = 0;
            }
        } else {                                   /* box going away */
            if (box_text[idx] >= 0) {
                box_text[idx] = -1;
                box_timer[idx] = -1;
                box_page[idx][0] = 0;
                box_choice[idx][0] = 0;
            }
        }

        st = state_byte & 0x1f;
        if (box_state[idx] != st)
            dbg("state idx=%d %d -> %d\n", idx, box_state[idx], st);

        if (box_text[idx] >= 0) {
            if (st == 1) {
                box_choice_val[idx] = gDialog_bChoice;   /* on the choice screen */
            } else if (box_state[idx] == 1) {
                /* just left a choice: append the option taken */
                int len = (int)strlen(box_choice[idx]);
                int opt;
                if (len == 0) { box_choice[idx][0] = 'c'; len = 1; }
                opt = box_choice_val[idx];
                if (len < 11) {
                    box_choice[idx][len] = (char)('0' | (opt & 7));
                    box_choice[idx][len + 1] = 0;
                }
                dbg("choice idx=%d option=%d\n", idx, opt, 0);
                box_timer[idx] = -1;
            }

            /* a page just finished displaying: voice it, once */
            if ((signed char)ready_byte < 0 && box_ready[idx] == 0) {
                dbg("page idx=%d n=%d\n", idx, box_timer[idx] + 1, 0);
                box_timer[idx]++;
                branch_refine(idx);
                if (box_page[idx][0] != 0) {
                    char buf[80];
                    snprintf(buf, sizeof buf, "voice/text-%d%s%s-p%d.wav",
                             box_text[idx], box_page[idx], box_choice[idx],
                             box_timer[idx]);
                    dbg("branch id=%d page=%d\n", box_text[idx], box_timer[idx], 0);
                    play_file(buf);
                } else if (box_timer[idx] != 0) {
                    char buf[80];
                    snprintf(buf, sizeof buf, "voice/text-%d%s-p%d.wav",
                             box_text[idx], box_choice[idx], box_timer[idx]);
                    play_file(buf);
                } else if (box_choice[idx][0] != 0) {
                    char buf[80];
                    snprintf(buf, sizeof buf, "voice/text-%d%s-p%d.wav",
                             box_text[idx], box_choice[idx], box_timer[idx]);
                    play_file(buf);
                } else {
                    play_first(idx, box_text[idx]);
                }
            }
        }

        box_ready[idx] = (ready_byte >> 7) & 1;
        box_state[idx] = st;
    }
}

/* ================= overlay (learn-mode HUD) ================= */

static void overlay(void)
{
    char buf[48];
    int w, h, scale, tw, x;
    if (!host) return;
    if (g_last_text < 0) return;
    if (!host->setting(host, "show_ids", 0)) return;
    if (host->now_us(host) - g_show_time > 0x39386ffULL) return;

    host->overlay_size(host, &w, &h, &scale);
    snprintf(buf, sizeof buf, "VOICE ID %d (box %d)", g_last_text, g_last_box);
    tw = host->text_width(host, buf, scale);
    x = w - tw - 12 * scale;
    host->fill(host, x, 4 * scale, tw + 8 * scale, 14 * scale, 0x000000, 190);
    host->draw_text(host, x + 4 * scale, 11 * scale, buf, 0xffe040, scale);
}

static unsigned overlay_signature(void)
{
    if (!host) return 0x5e57;
    if (g_last_text < 0 || !host->setting(host, "show_ids", 0)) return 0;
    if (host->now_us(host) - g_show_time > 0x39386ffULL) return 0;
    return (((unsigned)g_last_box & 3) << 16) + ((unsigned)g_last_text << 3) | 1;
}

/* ================= lifecycle ================= */

static void applied(int on)
{
    if (on) return;                     /* turned on: nothing to undo */
    if (duck_saved) duck_restore();
    if (g_cur_sound >= 0) {
        host->sound_free(host, g_cur_sound);
        g_cur_sound = -1;
    }
}

int MemoriesModInit(const MemoriesModHost *h, MemoriesMod *mod)
{
    host = h;
    mod->api = 12;
    mod->name = "Voice-over";
    mod->applied = applied;
    mod->frame = frame_cb;              /* native drove this off Input_UpdatePads */
    mod->overlay = overlay;
    mod->overlay_signature = overlay_signature;

    if (!host->hook(host, (void *)&TextBox_Create, (void *)hook_create,
                    &orig_create))
        return 0;
    if (!host->hook(host, (void *)&TextBox_CreateFlagged, (void *)hook_flagged,
                    &orig_flagged))
        return 0;

    spu_set = host->symbol(host, "Spu_SetBusVolume");
    spu_get = host->symbol(host, "Spu_GetBusVolume");
    if (!spu_set || !spu_get)
        host->log(host, "voice: no Spu_SetBusVolume, music ducking is off");

    host->subscribe(host, MEMORIES_EVENT_MONSTER, 0, on_monster);

    host->provide(host, "alive", (void *)alive_token);
    host->provide(host, "play", (void *)play_file);
    return 1;
}
