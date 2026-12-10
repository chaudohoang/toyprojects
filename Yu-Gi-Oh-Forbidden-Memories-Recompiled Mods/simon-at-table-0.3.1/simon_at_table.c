#include "opponent_native.inc"
#if 0 /* Archived canvas renderer; kept for historical comparison. */
#include "types.h"
#include "pc/mods/modapi.h"
#include "game/duel_scene_state.h"
#include "game/duel_side_state.h"
#include "game/view_state.h"
#include <stdio.h>
#include <stdlib.h>

/* Uses the public overlay's backing canvas. This internal layout is specific
 * to the tested preview; a supported image API would be preferable. */
typedef struct { unsigned *pixels; int stride, width, height, alpha; } Canvas;
extern unsigned char D_8009B26C, D_8009B26E;
extern signed char gDuel_bOpponentID;
extern u16 gDuel_wSceneStateFlags;
extern DuelSideState D_800E9FF0[2];
extern MATRIX D_800FE148;
extern void FusionHelper_GetViewport(int *x, int *y, int *w, int *h);
extern int Platform_Widescreen(void);

static const MemoriesModHost *host;
static Canvas **canvas_ptr;
static unsigned *faces[2];
#define FACE_W 192
#define FACE_H 168
static unsigned tick;
static int last_own = -1, last_enemy = -1, emotion, reaction_left;
static int was_duel;

/* A physical, upright portrait plane at the opponent's far edge of the
 * board. Coordinates are the same world units as duel_field_layout.c:
 * the farthest opponent row is at Z=+161, the tabletop at Y=0.
 * These settings are optional, allowing calibration without rebuilding. */
typedef struct { double x, y, iz, uiz, viz; } Projected;

static int clamp(int v, int lo, int hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

static int project(Projected *out, double x, double y, double z,
                   double u, double v, int vx, int vy, int vw, int vh) {
    const MATRIX *m = &D_800FE148;
    double cx = ((double)m->m[0][0] * x + (double)m->m[0][1] * y +
                 (double)m->m[0][2] * z) / 4096.0 + m->t[0];
    double cy = ((double)m->m[1][0] * x + (double)m->m[1][1] * y +
                 (double)m->m[1][2] * z) / 4096.0 + m->t[1];
    double cz = ((double)m->m[2][0] * x + (double)m->m[2][1] * y +
                 (double)m->m[2][2] * z) / 4096.0 + m->t[2];
    double focal = D_800F2848.projection;
    /* Do not stretch a near-clipped surface over the entire window. */
    if (cz < 12.0 || focal < 50.0 || focal > 2000.0) return 0;
    /* Native projection centres the picture on (160,108). Widescreen
       extends the visible horizontal range by 53 game pixels per side. */
    double picture_w = Platform_Widescreen() ? 426.0 : 320.0;
    double left = (picture_w - 320.0) * 0.5;
    out->x = vx + (160.0 + focal * cx / cz + left) * vw / picture_w;
    out->y = vy + (108.0 + focal * cy / cz) * vh / 240.0;
    out->iz = 1.0 / cz;
    out->uiz = u / cz;
    out->viz = v / cz;
    return 1;
}

static void paint_triangle(Canvas *canvas, const unsigned *src,
                           const Projected *a, const Projected *b,
                           const Projected *d, int vx, int vy, int vw, int vh,
                           int omit_shared_edge) {
    double area = (b->x - a->x) * (d->y - a->y) - (b->y - a->y) * (d->x - a->x);
    double left = a->x, right = a->x, top = a->y, bottom = a->y;
    if (area > -0.01 && area < 0.01) return;
    if (b->x < left) left = b->x; if (d->x < left) left = d->x;
    if (b->x > right) right = b->x; if (d->x > right) right = d->x;
    if (b->y < top) top = b->y; if (d->y < top) top = d->y;
    if (b->y > bottom) bottom = b->y; if (d->y > bottom) bottom = d->y;
    int x0 = clamp((int)left - 1, vx, vx + vw);
    int x1 = clamp((int)right + 2, vx, vx + vw);
    int y0 = clamp((int)top - 1, vy, vy + vh);
    int y1 = clamp((int)bottom + 2, vy, vy + vh);
    x0 = clamp(x0, 0, canvas->width); x1 = clamp(x1, 0, canvas->width);
    y0 = clamp(y0, 0, canvas->height); y1 = clamp(y1, 0, canvas->height);
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            double px = x + 0.5, py = y + 0.5;
            double wa = ((b->x - px) * (d->y - py) - (b->y - py) * (d->x - px)) / area;
            double wb = ((d->x - px) * (a->y - py) - (d->y - py) * (a->x - px)) / area;
            double wd = 1.0 - wa - wb;
            if (wa < -0.00001 || wb < -0.00001 || wd < -0.00001) continue;
            /* Both triangles include their boundaries. The second triangle
               must not blend the shared q0-q2 diagonal a second time. */
            if (omit_shared_edge && wd <= 0.00000001) continue;
            double iz = wa * a->iz + wb * b->iz + wd * d->iz;
            if (iz <= 0.0) continue;
            double u = (wa * a->uiz + wb * b->uiz + wd * d->uiz) / iz;
            double v = (wa * a->viz + wb * b->viz + wd * d->viz) / iz;
            if (u < 0.0 || u > 1.0 || v < 0.0 || v > 1.0) continue;
            int sx = clamp((int)(u * (FACE_W - 1) + 0.5), 0, FACE_W - 1);
            int sy = clamp((int)(v * (FACE_H - 1) + 0.5), 0, FACE_H - 1);
            unsigned p = src[sy * FACE_W + sx], alpha = p >> 24;
            unsigned red = p >> 16 & 255, green = p >> 8 & 255, blue = p & 255;
            if (!alpha) continue;
            /* Darken the last ~28% of the bust into black, and dissolve its
               very bottom; the original sprite keeps its transparent edges. */
            if (sy >= 120) {
                unsigned t = (unsigned)(sy - 120) * 255u / (FACE_H - 120);
                unsigned light = 255u - t * t / 255u;
                red = red * light / 255u;
                green = green * light / 255u;
                blue = blue * light / 255u;
                alpha = alpha * (255u - t * t * t / (255u * 255u)) / 255u;
                if (!alpha) continue;
            }
            unsigned *target = canvas->pixels + y * canvas->stride + x;
            unsigned bg = *target, under_a = (bg >> 24) * (255u - alpha) / 255u;
            unsigned out_a = alpha + under_a;
            if (!out_a) continue;
            unsigned out_r = (red * alpha + (bg >> 16 & 255) * under_a) / out_a;
            unsigned out_g = (green * alpha + (bg >> 8 & 255) * under_a) / out_a;
            unsigned out_b = (blue * alpha + (bg & 255) * under_a) / out_a;
            *target = out_a << 24 | out_r << 16 | out_g << 8 | out_b;
        }
    }
}

static void locate_canvas(void) {
    const unsigned char *fn;
    if (canvas_ptr || !host || !host->overlay_size) return;
    fn = (const unsigned char *)host->overlay_size;
    /* Same verified bridge used by Duelist Avatars HUD v1.0 (i386 Windows).
       Avoid dereferencing a speculative pointer if no opcode matches. */
    for (int i = 0; i < 64; i++) {
        if (fn[i] == 0x8b && (fn[i+1] & 0xc7) == 0x05) {
            unsigned address = *(const unsigned *)(fn + i + 2);
            if (address >= 0x10000u && address < 0xffff0000u) {
                canvas_ptr = (Canvas **)(uintptr_t)address;
                break;
            }
        } else if (fn[i] == 0xa1) {
            unsigned address = *(const unsigned *)(fn + i + 1);
            if (address >= 0x10000u && address < 0xffff0000u) {
                canvas_ptr = (Canvas **)(uintptr_t)address;
                break;
            }
        }
    }
}

static void load_faces(void) {
    static const char *paths[] = {
        "textures/simon-neutral.bin", "textures/simon-surprised.bin"
    };
    for (int i = 0; i < 2; i++) {
        FILE *f;
        if (faces[i]) continue;
        f = host->open_asset(host, paths[i]);
        if (!f) continue;
        faces[i] = (unsigned *)malloc(FACE_W * FACE_H * 4u);
        if (faces[i] && fread(faces[i], 4, FACE_W * FACE_H, f) != FACE_W * FACE_H) {
            free(faces[i]); faces[i] = NULL;
        }
        fclose(f);
    }
}

static int active(void) {
    int phase = gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK;
    return (D_8009B26C & 31) == 3 && D_8009B26E == 0x81 &&
           gDuel_bOpponentID == 1 && phase >= 3 && phase <= 11;
}

static void frame(void) {
    int own, enemy;
    tick++;
    if (!active()) { was_duel = 0; last_own = last_enemy = -1; reaction_left = 0; return; }
    own = D_800E9FF0[0].life_points.unsigned_value;
    enemy = D_800E9FF0[1].life_points.unsigned_value;
    if (!was_duel) { was_duel = 1; last_own = own; last_enemy = enemy; emotion = 0; }
    else if (last_enemy >= 0 && enemy < last_enemy) { emotion = 1; reaction_left = 150; }
    /* No verified happy or angry sprite: keep the original neutral pose. */
    else if (last_own >= 0 && own < last_own) { emotion = 0; reaction_left = 0; }
    if (reaction_left > 0) reaction_left--; else emotion = 0;
    last_own = own; last_enemy = enemy;
}

static void overlay(void) {
    Canvas *c;
    int w, h, scale, state, vx, vy, vw, vh;
    const unsigned *src;
    if (!active()) return;
    host->overlay_size(host, &w, &h, &scale);
    if (w < 320 || h < 240) return;
    if (!canvas_ptr || !*canvas_ptr) locate_canvas();
    c = canvas_ptr ? *canvas_ptr : NULL;
    if (!c || !c->pixels || c->width != w || c->height != h || c->stride < w) return;
    state = host->setting(host, "expression", -1);
    if (state < 0 || state > 1) state = emotion;
    src = faces[state] ? faces[state] : faces[0];
    if (!src) return;
    FusionHelper_GetViewport(&vx, &vy, &vw, &vh);
    if (vw <= 0 || vh <= 0 || vx >= w || vy >= h) return;
    int px = clamp(host->setting(host, "x", 0), -350, 350);
    int pz = clamp(host->setting(host, "z", 215), 165, 500);
    int pw = clamp(host->setting(host, "width", 176), 48, 320);
    int ph = clamp(host->setting(host, "height", 154), 42, 300);
    int bottom = clamp(host->setting(host, "bottom", -8), -150, 100);
    Projected q[4];
    /* The face is a world-space XY plane at a fixed Z. Its bottom is just
       behind the opponent's far row. No camera or screen-relative offset. */
    if (!project(&q[0], px-pw/2.0, bottom-ph, pz, 0, 0, vx, vy, vw, vh) ||
        !project(&q[1], px+pw/2.0, bottom-ph, pz, 1, 0, vx, vy, vw, vh) ||
        !project(&q[2], px+pw/2.0, bottom, pz, 1, 1, vx, vy, vw, vh) ||
        !project(&q[3], px-pw/2.0, bottom, pz, 0, 1, vx, vy, vw, vh)) return;
    /* Avoid showing the reverse side when the camera moves past Simon. */
    if (D_800F2848.view.vpz >= pz) return;
    paint_triangle(c, src, &q[0], &q[1], &q[2], vx, vy, vw, vh, 0);
    paint_triangle(c, src, &q[0], &q[2], &q[3], vx, vy, vw, vh, 1);
    /* The private pixel canvas does not track damage itself. A zero-alpha
       host fill reports the transformed area to the overlay compositor. */
    double l=q[0].x, r=q[0].x, t=q[0].y, b=q[0].y;
    for (int i=1; i<4; ++i) {
        if(q[i].x<l) l=q[i].x; if(q[i].x>r) r=q[i].x;
        if(q[i].y<t) t=q[i].y; if(q[i].y>b) b=q[i].y;
    }
    int x0=clamp((int)l-2, 0, w), x1=clamp((int)r+3, 0, w);
    int y0=clamp((int)t-2, 0, h), y1=clamp((int)b+3, 0, h);
    if(x1>x0 && y1>y0) host->fill(host, x0, y0, x1-x0, y1-y0, 0, 0);
}

static unsigned signature(void) {
    if (!active()) return 0;
    /* Force refresh while the game is animating behind a transparent portrait. */
    return ++tick;
}

int MemoriesModInit(const MemoriesModHost *h, MemoriesMod *mod) {
    host = h;
    mod->api = 4;
    mod->frame = frame;
    mod->overlay = overlay;
    mod->overlay_signature = signature;
    locate_canvas();
    load_faces();
    return 1;
}
#endif /* archived canvas renderer */
