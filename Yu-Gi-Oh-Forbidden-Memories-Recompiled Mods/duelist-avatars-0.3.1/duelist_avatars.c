#include "types.h"
#include "pc/mods/modapi.h"
#include "game/duel_scene_state.h"
#include "game/display_object.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AVATAR_SIZE 128
#define TALK_BLINK_FRAMES 13 /* ~0.22s por estado (@60 FPS): ritmo pausado, moderado y natural */
typedef struct MenuCanvas {
    uint32_t *pixels;
    int stride;
    int width, height;
    int alpha;
} MenuCanvas;

extern unsigned char D_8009B26C, D_8009B26E;
extern signed char gDuel_bOpponentID;
extern u16 gDuel_wSceneStateFlags;
extern DisplayObject *D_8009B21C;
extern u8 D_8009B1D5;

static const MemoriesModHost *g_host = NULL;
static MenuCanvas **s_overlay_canvas_ptr = NULL;

static uint32_t *s_player_avatar = NULL;
static uint32_t *s_opponent_avatar = NULL;
static int s_loaded_opponent_id = -1;

static void get_viewport(int win_w, int win_h, int *vx, int *vy, int *vw, int *vh)
{
    static void (*p_FusionHelper_GetViewport)(int*, int*, int*, int*) = (void*)-1;
    if (p_FusionHelper_GetViewport == (void*)-1) {
        p_FusionHelper_GetViewport = g_host && g_host->symbol ? (void(*)(int*,int*,int*,int*))g_host->symbol(g_host, "FusionHelper_GetViewport") : NULL;
    }
    if (p_FusionHelper_GetViewport) {
        p_FusionHelper_GetViewport(vx, vy, vw, vh);
        if (*vw > 0 && *vh > 0) return;
    }
    if (win_w * 3 > win_h * 4) {
        *vh = win_h;
        *vw = (win_h * 4) / 3;
        *vx = (win_w - *vw) / 2;
        *vy = 0;
    } else {
        *vw = win_w;
        *vh = (win_w * 3) / 4;
        *vx = 0;
        *vy = (win_h - *vh) / 2;
    }
}

static int is_widescreen(int vw, int vh)
{
    static int (*p_Platform_Widescreen)(void) = (void*)-1;
    if (p_Platform_Widescreen == (void*)-1) {
        p_Platform_Widescreen = (g_host && g_host->symbol) ? (int(*)(void))g_host->symbol(g_host, "Platform_Widescreen") : NULL;
    }
    if (p_Platform_Widescreen) {
        return p_Platform_Widescreen();
    }
    /* Fallback: 16:9 ratio is ~1.78, 4:3 ratio is ~1.33 */
    return (vw * 9 > vh * 14);
}

typedef struct AnimeVoiceState {
    int version;            /* 2 */
    int speaker;            /* 0 = Player, 1 = Opponent, -1 = None */
    int voice_frames_left;  /* Fotogramas restantes de la voz sonando */
    int cutin_active;       /* 1 si la cinematica anime esta activa */
    int player_character;   /* 0 = Yugi, 1 = Kaiba */
} AnimeVoiceState;

static const AnimeVoiceState *s_anime_voice = NULL;

static void check_anime_voice_binding(void)
{
    if (!s_anime_voice && g_host && g_host->find) {
        s_anime_voice = (const AnimeVoiceState *)g_host->find(g_host, "anime-duel-cutins:voice_state");
    }
}

/* Curva organica de habla natural (60 fotogramas = 1 segundo de cadencia vocal fluida):
 * Modula la intensidad imitando la articulacion de silabas reales (cortas, medias,
 * acentuadas con resonancia y micropausas de respiracion), eliminando el parpadeo
 * plano y robotico. */
static const uint8_t s_speech_curve[60] = {
    /* Silaba 1: inicio rapido y energico (~0.20s) */
    40, 140, 230, 255, 255, 250, 240, 210, 150, 90, 40, 20,
    /* Silaba 2: corta y dinamica (~0.18s) */
    30, 100, 200, 245, 250, 240, 210, 160, 90, 40, 20,
    /* Silaba 3: acento largo y sostenido con resonancia vocal (~0.35s) */
    30, 100, 200, 255, 255, 255, 255, 250, 245, 240, 230, 215, 195, 170, 140, 110, 75, 40, 20, 15, 20,
    /* Silaba 4: remate suave y micropausa respiratoria (~0.27s) */
    40, 90, 170, 235, 245, 220, 160, 90, 40, 15, 0, 0, 5, 10, 20, 30
};

static void find_canvas_pointer(void)
{
    if (s_overlay_canvas_ptr && *s_overlay_canvas_ptr) return;
    if (g_host && g_host->find) {
        MenuCanvas **shared = (MenuCanvas **)g_host->find(g_host, "anime-duel-cutins:overlay_canvas");
        if (shared && *shared) {
            s_overlay_canvas_ptr = shared;
            return;
        }
    }
    if (!g_host || !g_host->overlay_size) return;
    const uint8_t *fn = (const uint8_t *)g_host->overlay_size;
    for (int i = 0; i < 64; i++) {
        /* Windows / Clang / MSVC: MOV reg, [disp32] (8B 05/15/25/35...) */
        if (fn[i] == 0x8B && (fn[i+1] & 0xC7) == 0x05) {
            uintptr_t addr = *(const uintptr_t *)(fn + i + 2);
            if (addr >= 0x10000 && addr <= (uintptr_t)-0x10000) {
                s_overlay_canvas_ptr = (MenuCanvas **)addr;
                break;
            }
        }
        /* Linux / GCC i386 (ELF): MOV EAX, [moffs32] (A1 ...) */
        else if (fn[i] == 0xA1) {
            uintptr_t addr = *(const uintptr_t *)(fn + i + 1);
            if (addr >= 0x10000 && addr <= (uintptr_t)-0x10000) {
                s_overlay_canvas_ptr = (MenuCanvas **)addr;
                break;
            }
        }
    }
    if (s_overlay_canvas_ptr && g_host && g_host->provide) {
        g_host->provide(g_host, "overlay_canvas", s_overlay_canvas_ptr);
    }
}

static uint32_t *load_texture_file(const char *rel_path, size_t count)
{
    if (!g_host || !g_host->open_asset) return NULL;
    FILE *fp = g_host->open_asset(g_host, rel_path);
    if (!fp) {
        if (g_host->log) g_host->log(g_host, "[duelist-avatars] cannot open %s\n", rel_path);
        return NULL;
    }

    uint32_t *buf = (uint32_t *)malloc(count * sizeof(uint32_t));
    if (buf) {
        size_t n = fread(buf, sizeof(uint32_t), count, fp);
        if (n < count && g_host->log) {
            g_host->log(g_host, "[duelist-avatars] short read %s (%zu/%zu)\n", rel_path, n, count);
        }
    }
    fclose(fp);
    return buf;
}

static void ensure_opponent_loaded(int did)
{
    if (did == s_loaded_opponent_id && s_opponent_avatar) return;

    if (s_opponent_avatar) {
        free(s_opponent_avatar);
        s_opponent_avatar = NULL;
    }

    char path[128];
    snprintf(path, sizeof(path), "textures/avatars/avatar_%02d.bin", did);
    s_opponent_avatar = load_texture_file(path, (size_t)AVATAR_SIZE * (size_t)AVATAR_SIZE);
    s_loaded_opponent_id = did;
}

static int s_loaded_player_char = -1;

static void ensure_player_avatar_loaded(int char_id)
{
    if (char_id == s_loaded_player_char && s_player_avatar) return;

    if (s_player_avatar) {
        free(s_player_avatar);
        s_player_avatar = NULL;
    }

    char path[128];
    if (char_id == 1) {
        /* Seto Kaiba */
        snprintf(path, sizeof(path), "textures/avatars/avatar_17.bin");
    } else {
        /* Yami Yugi */
        snprintf(path, sizeof(path), "textures/avatars/avatar_00.bin");
    }
    s_player_avatar = load_texture_file(path, (size_t)AVATAR_SIZE * (size_t)AVATAR_SIZE);
    s_loaded_player_char = char_id;
}

static void blit_scaled(MenuCanvas *canvas, const uint32_t *src, int sw, int sh,
                        int dx, int dy, int dw, int dh, int brightness)
{
    if (!canvas || !canvas->pixels || !src || dw <= 0 || dh <= 0) return;
    if (brightness <= 0) return;
    if (brightness > 255) brightness = 255;

    for (int y = 0; y < dh; y++) {
        int py = dy + y;
        if (py < 0 || py >= canvas->height) continue;
        int sy = (y * sh) / dh;
        const uint32_t *src_row = src + (size_t)sy * sw;
        uint32_t *dst_row = canvas->pixels + (size_t)py * (size_t)canvas->stride;

        for (int x = 0; x < dw; x++) {
            int px = dx + x;
            if (px < 0 || px >= canvas->width) continue;
            int sx = (x * sw) / dw;
            uint32_t col = src_row[sx];

            unsigned a = (col >> 24) & 0xFF;
            if (a == 0) continue;

            unsigned sr = (col >> 16) & 0xFF;
            unsigned sg = (col >> 8) & 0xFF;
            unsigned sb = col & 0xFF;

            if (brightness < 255) {
                sr = (sr * (unsigned)brightness) / 255;
                sg = (sg * (unsigned)brightness) / 255;
                sb = (sb * (unsigned)brightness) / 255;
            }

            if (a == 255) {
                dst_row[px] = (0xFF << 24) | (sr << 16) | (sg << 8) | sb;
            } else {
                uint32_t under = dst_row[px];
                unsigned ur = (under >> 16) & 0xFF;
                unsigned ug = (under >> 8) & 0xFF;
                unsigned ub = under & 0xFF;
                unsigned inv = 255 - a;

                unsigned r = (sr * a + ur * inv + 127) / 255;
                unsigned g = (sg * a + ug * inv + 127) / 255;
                unsigned b = (sb * a + ub * inv + 127) / 255;
                dst_row[px] = (0xFF << 24) | (r << 16) | (g << 8) | b;
            }
        }
    }
}

static void draw_avatar_box(MenuCanvas *canvas, int x, int y, int w, int h,
                            uint32_t border_col, uint32_t bg_col,
                            const uint32_t *avatar, int brightness)
{
    if (!g_host || w <= 4 || h <= 4) return;

    int bw = (h >= 55) ? 2 : 1;

    /* Fill background */
    g_host->fill(g_host, x, y, w, h, bg_col, 255);

    /* Blit avatar image inside border with turn brightness */
    if (canvas && avatar) {
        blit_scaled(canvas, avatar, AVATAR_SIZE, AVATAR_SIZE,
                    x + bw, y + bw, w - 2 * bw, h - 2 * bw, brightness);
    }

    /* Draw clean border matching LP box */
    g_host->fill(g_host, x, y, w, bw, border_col, 255);                     /* top */
    g_host->fill(g_host, x, y + h - bw, w, bw, border_col, 255);             /* bottom */
    g_host->fill(g_host, x, y, bw, h, border_col, 255);                     /* left */
    g_host->fill(g_host, x + w - bw, y, bw, h, border_col, 255);             /* right */
}

static void adjust_lp_counter_position(int wide)
{
    if (!D_8009B21C) return;
    if ((D_8009B26C & 31) != 3 || D_8009B26E != 0x81) return;
    int phase = gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK;
    if (phase < 1 || phase > 11) return;

    if (!wide) {
        /* Standard 4:3 Aspect Ratio:
         * Native resting position is 280 (0x118).
         * Shift counter left to 258 so that the LP counter, numbers,
         * name banners, and right-docked avatars fit with a clean gap like widescreen. */
        if (D_8009B21C->position.h.field_28 >= 275 && D_8009B21C->position.h.field_28 <= 285) {
            D_8009B21C->position.h.field_28 = 258;
        }
        if (D_8009B21C->field_30.h.field_30 >= 275 && D_8009B21C->field_30.h.field_30 <= 285) {
            D_8009B21C->field_30.h.field_30 = 258;
        }
    } else {
        /* Widescreen 16:9 Aspect Ratio:
         * Restore native resting position (280) */
        if (D_8009B21C->position.h.field_28 == 258 || D_8009B21C->position.h.field_28 == 260) {
            D_8009B21C->position.h.field_28 = 280;
        }
        if (D_8009B21C->field_30.h.field_30 == 258 || D_8009B21C->field_30.h.field_30 == 260) {
            D_8009B21C->field_30.h.field_30 = 280;
        }
    }
}

static void my_overlay(void)
{
    int win_w = 0, win_h = 0, scale = 1;
    if (!g_host) return;

    check_anime_voice_binding();

    /* If full-screen anime cutin is active, hide HUD avatars to keep cinematic pristine */
    if (s_anime_voice && s_anime_voice->cutin_active) return;

    g_host->overlay_size(g_host, &win_w, &win_h, &scale);
    if (win_w <= 0 || win_h <= 0) return;

    /* Active duel verification */
    if ((D_8009B26C & 31) != 3 || D_8009B26E != 0x81) return;
    if (gDuel_bOpponentID < 0 || gDuel_bOpponentID >= 40) return;

    int phase = gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK;
    if (phase < 1 || phase > 11) return;
    if (!D_8009B21C) return;

    /* Get exact game picture viewport on the window canvas */
    int vx = 0, vy = 0, vw = 0, vh = 0;
    get_viewport(win_w, win_h, &vx, &vy, &vw, &vh);
    if (vw <= 0 || vh <= 0) {
        vx = 0; vy = 0; vw = win_w; vh = win_h;
    }

    int wide = is_widescreen(vw, vh);
    adjust_lp_counter_position(wide);

    /* Check if LP box is within valid display bounds (not slid off-screen) */
    int lp_ps1_x = (s16)D_8009B21C->field_30.h.field_30;
    int lp_ps1_y = (s16)D_8009B21C->field_30.h.field_32;
    if (lp_ps1_x < 100 || lp_ps1_x > 310 || lp_ps1_y < 10 || lp_ps1_y > 150) return;

    if (!s_overlay_canvas_ptr || !*s_overlay_canvas_ptr) {
        find_canvas_pointer();
    }
    MenuCanvas *canvas = s_overlay_canvas_ptr ? *s_overlay_canvas_ptr : NULL;

    /* Ensure textures are loaded */
    int p1_char = (s_anime_voice && s_anime_voice->version >= 2) ? s_anime_voice->player_character : 0;
    ensure_player_avatar_loaded(p1_char);
    ensure_opponent_loaded((int)gDuel_bOpponentID);

    /* Placement:
     * - In Widescreen (16:9), counter is at 280, and lp_ps1_x - 5 lands directly outside the right edge of the LP box.
     * - In Standard 4:3, counter is at 258, and lp_ps1_x + 35 docks the avatar with a subtle, clean gap
     *   (3 PS1 units, identical to widescreen) landing at X=293..310 (safely inside the 320 width).
     * - Opponent LP box top aligns at lp_ps1_y - 13.
     * - Player LP box top aligns at lp_ps1_y + 4.
     * - Box height in PS1 coordinates is 17 units.
     *
     * Strict 1:1 square aspect ratio is enforced (box_w == box_h).
     */
    int ps1_x = wide ? (lp_ps1_x - 5) : (lp_ps1_x + 35);
    int ps1_y_opp = lp_ps1_y - 13;
    int ps1_y_ply = lp_ps1_y + 4;
    int ps1_h = 17;

    int scr_x = vx + (ps1_x * vw) / 320;
    int scr_y_opp = vy + (ps1_y_opp * vh) / 240;
    int scr_y_ply = vy + (ps1_y_ply * vh) / 240;

    /* Compute screen height of the avatar box */
    int box_size = (vy + ((ps1_y_opp + ps1_h) * vh) / 240) - scr_y_opp;
    if (box_size < 16) box_size = 16;

    /* Force box width to exactly match box height for a true 1:1 square */
    int box_w = box_size;
    int box_h = box_size;

    /* Clamp to window right edge so it never clips out of canvas */
    if (scr_x + box_w > win_w - 2) {
        scr_x = win_w - box_w - 2;
    }

    /* Turn lighting & Voice Reactivity:
     * D_8009B1D5 == 0 -> Player's turn (Player bright, Opponent dimmed)
     * D_8009B1D5 != 0 -> Opponent's turn (Opponent bright, Player dimmed)
     */
    int opp_active = (D_8009B1D5 != 0);
    int ply_active = (D_8009B1D5 == 0);

    int is_opp_speaking = (s_anime_voice && s_anime_voice->voice_frames_left > 0 && s_anime_voice->speaker == 1);
    int is_ply_speaking = (s_anime_voice && s_anime_voice->voice_frames_left > 0 && s_anime_voice->speaker == 0);

    /* 1. Opponent Avatar Box (Top - Blue) */
    uint32_t opp_border = opp_active ? 0xFFFFFF : 0x606060;
    uint32_t opp_bg = opp_active ? 0x0E2266 : 0x071133;
    int opp_bright = opp_active ? 255 : 140;

    if (is_opp_speaking) {
        int speech_val = (int)s_speech_curve[s_anime_voice->voice_frames_left % 60];
        opp_bright = 140 + (115 * speech_val) / 255;

        /* Borde dinamico que brilla segun la fuerza vocal */
        int border_gray = 0x60 + (0x9F * speech_val) / 255;
        opp_border = (border_gray << 16) | (border_gray << 8) | border_gray;

        /* Fondo azul que respira con la voz */
        int r = 0x07 + (0x07 * speech_val) / 255;
        int g = 0x11 + (0x11 * speech_val) / 255;
        int b = 0x33 + (0x33 * speech_val) / 255;
        opp_bg = (r << 16) | (g << 8) | b;
    }

    draw_avatar_box(canvas, scr_x, scr_y_opp, box_w, box_h,
                    opp_border, opp_bg, s_opponent_avatar, opp_bright);

    /* 2. Player Avatar Box (Bottom - Red / Prince Yugi) */
    uint32_t ply_border = ply_active ? 0xFFFFFF : 0x606060;
    uint32_t ply_bg = ply_active ? 0x8C141E : 0x460A0F;
    int ply_bright = ply_active ? 255 : 140;

    if (is_ply_speaking) {
        int speech_val = (int)s_speech_curve[s_anime_voice->voice_frames_left % 60];
        ply_bright = 140 + (115 * speech_val) / 255;

        /* Borde dinamico que brilla segun la fuerza vocal */
        int border_gray = 0x60 + (0x9F * speech_val) / 255;
        ply_border = (border_gray << 16) | (border_gray << 8) | border_gray;

        /* Fondo carmesi que respira con la voz */
        int r = 0x46 + (0x46 * speech_val) / 255;
        int g = 0x0A + (0x0A * speech_val) / 255;
        int b = 0x0F + (0x0F * speech_val) / 255;
        ply_bg = (r << 16) | (g << 8) | b;
    }

    draw_avatar_box(canvas, scr_x, scr_y_ply, box_w, box_h,
                    ply_border, ply_bg, s_player_avatar, ply_bright);
}

static unsigned my_overlay_signature(void)
{
    check_anime_voice_binding();

    /* Update signature when in active duel so overlay re-renders on turn, voice, or position changes */
    if ((D_8009B26C & 31) == 3 && D_8009B26E == 0x81 && gDuel_bOpponentID >= 0) {
        int phase = gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK;
        if (phase >= 1 && phase <= 11 && D_8009B21C) {
            int win_w = 0, win_h = 0, scale = 1;
            int vx = 0, vy = 0, vw = 0, vh = 0;
            if (g_host && g_host->overlay_size) {
                g_host->overlay_size(g_host, &win_w, &win_h, &scale);
            }
            get_viewport(win_w, win_h, &vx, &vy, &vw, &vh);
            int wide = is_widescreen(vw, vh);
            adjust_lp_counter_position(wide);

            unsigned pos = (unsigned)D_8009B21C->field_30.h.field_30
                         | ((unsigned)D_8009B21C->field_30.h.field_32 << 10);
            int p1_char = (s_anime_voice && s_anime_voice->version >= 2) ? s_anime_voice->player_character : 0;
            unsigned sig = pos
                         | ((unsigned)gDuel_bOpponentID << 20)
                         | ((unsigned)D_8009B1D5 << 28)
                         | ((unsigned)p1_char << 16)
                         | ((unsigned)(wide != 0) << 27)
                         | 1;

            if (s_anime_voice) {
                if (s_anime_voice->voice_frames_left > 0) {
                    /* Change signature continuously while voice audio is speaking so it animates smoothly */
                    sig ^= ((unsigned)s_anime_voice->voice_frames_left << 12);
                }
                if (s_anime_voice->cutin_active) {
                    sig ^= 0x40000000;
                }
            }
            return sig;
        }
    }
    return 0;
}

static void my_frame(void)
{
    int win_w = 0, win_h = 0, scale = 1;
    if (g_host && g_host->overlay_size) {
        g_host->overlay_size(g_host, &win_w, &win_h, &scale);
    }
    int vx = 0, vy = 0, vw = 0, vh = 0;
    get_viewport(win_w, win_h, &vx, &vy, &vw, &vh);
    int wide = is_widescreen(vw, vh);

    adjust_lp_counter_position(wide);
}

int MemoriesModInit(const MemoriesModHost *host, MemoriesMod *mod)
{
    g_host = host;
    mod->api = MEMORIES_MOD_API;
    mod->name = "Duelist Avatars HUD";
    mod->frame = my_frame;
    mod->overlay = my_overlay;
    mod->overlay_signature = my_overlay_signature;

    find_canvas_pointer();
    return 1;
}
