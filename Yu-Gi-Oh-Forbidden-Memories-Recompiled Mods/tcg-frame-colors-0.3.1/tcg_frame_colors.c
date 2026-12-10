#include "types.h"
#include "pc/mods/modapi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CARD_COUNT 722
#define CARD_TABLE_END 0x7FFF
extern int gCard_nCount;
#define CARD_TYPE_FIRST_SPELL 0x14

extern u32 gDuel_adwCardStats[];
extern u8 D_800EA0E8[];
extern u8 D_801A7AD8[];
extern u8 D_8009B26C;
extern u8 *func_800291E0(s32 index, s32 x, s32 y);
extern void func_80028B08(void *object, s32 arg1);
extern void func_80016784(void *object, s32 a1, s32 a2, s32 a3);
extern void func_80015EF4(void *record, void *prim, void *sprite, s32 *color);
extern void DisplayObject_SubmitPacket(void *sprite, void *packet, s32 ot, s32 mode, void *extra);
extern void func_8002BFCC(void);
extern void DisplayObject_RenderSpriteSheet(void *object, s32 ot, s32 depth);
extern u8 D_800EA1E8[];

#if (defined(__x86_64__) || defined(__aarch64__)) && !defined(MEMORIES_TRANSLATED)

typedef RECT Rect;
#else
typedef struct { s16 x, y, w, h; } Rect;
extern int LoadImage(Rect *rect, u32 *pixels);
extern int StoreImage(Rect *rect, u32 *pixels);
#endif

#define GUEST_PTR(at) ((u8 *)(uintptr_t)*(const u32 *)(at))
extern int DrawSync(int mode);

#define RESOURCE_RECORD_SIZE 0x40
#define RESOURCE_CARD_ID 0x30
#define CARD_RECORD_SIZE 0x1C
#define CARD_RECORD_ID 0x0C
#define CARD_RECORD_FLAGS 0x16
#define CARD_FLAG_FACE_DOWN 0x1000
#define OBJECT_FIELD_40 0x40
#define OBJECT_FIELD_42 0x42
#define OBJECT_FIELD_6A 0x6A
#define OBJECT_FIELD_68 0x68
#define OBJECT_FIELD_67 0x67
#define HOLDER_MODEL 0x00

enum { ROW_MONSTER, ROW_MAGIC, ROW_TRAP, ROW_RITUAL, ROW_PURPLE, ROW_ORANGE, ROWS };

enum { NORMAL = -1, PURPLE = ROW_PURPLE, ORANGE = ROW_ORANGE, GREEN = ROW_MAGIC, BLUE = 100 };
static const MemoriesModHost *host;
static int have_hd_blue = -1;

static int hd_blue(void)
{
    if (have_hd_blue < 0) {
        FILE *f = host->open_asset(host, "textures/blue-frame-c0.png");
        have_hd_blue = f != NULL;
        if (f) fclose(f);
    }
    return have_hd_blue && host->setting(host, "hd_blue", 1);
}
enum { KIND_MAGIC = 0x14, KIND_TRAP = 0x15, KIND_RITUAL = 0x16, KIND_EQUIP = 0x17 };

#define PALETTE_X 0x100
#define LARGE_FIRST_ROW 248
#define SMALL_FIRST_ROW 241

#define IS_SMALL_FACE_SPRITE(p) (((uintptr_t)(p) & 0x7FFFFFFFu) == 0x1F800320u)
#define SMALL_MONSTER_CXCY 0x00F10100u

#define MINI_ROW 247
#define MINI_MONSTER_X 0x160
#define MINI_MAGIC_X 0x170
#define MINI_RITUAL_X 0x190
#define LIBRARY_SELECTOR 0x54
#define LIBRARY_STRIDE 4

enum { MODE_DUEL = 3, MODE_LIBRARY = 4, MODE_BUILD_DECK = 7 };
#define CHECK_EVERY 6
#define BLUE_HUE 219

static void (*original_library)(void);
static u8 *(*original_large)(s32, s32, s32);
static void (*original_large_parts)(void *, s32);
static void (*original_small)(void *, s32, s32, s32);
static void (*original_field)(void *, void *, void *, s32 *);
static void (*original_submit)(void *, void *, s32, s32, void *);
static void (*original_sheet)(void *, s32, s32);

enum { LIST_FUSION, LIST_RITUAL, LIST_EFFECT, LISTS };
static u8 member[LISTS][CARD_TABLE_END];
static int loaded[LISTS];
static int fusion_file = -1;

static int card_by_identity(const char *identity)
{
    static const char *const ids[] = {"more_cards:", "my-mod:"};
    char other[128];
    int id, i;
    if (!host->card_id) return 0;
    if ((id = host->card_id(host, identity)) != 0) return id;
    for (i = 0; i < 2; i++) {
        size_t n = strlen(ids[i]);
        if (strncmp(identity, ids[i], n) == 0 && strlen(identity) - n + strlen(ids[1 - i]) < sizeof other) {
            snprintf(other, sizeof other, "%s%s", ids[1 - i], identity + n);
            return host->card_id(host, other);
        }
    }
    return 0;
}

static int live_count(void)
{
    int n = gCard_nCount;
    return n < CARD_COUNT ? CARD_COUNT : n >= CARD_TABLE_END ? CARD_TABLE_END - 1 : n;
}

static void load_list(int list, const char *name)
{
    char line[128];
    FILE *file;
    int count = 0;

    memset(member[list], 0, sizeof member[list]);
    loaded[list] = 1;
    file = host->open_asset(host, name);
    if (!file) {
        host->log(host, "tcg-frame-colors: %s is missing", name);
        return;
    }
    while (fgets(line, sizeof line, file)) {
        char *p = line, *end;
        long id;
        while (*p == ' ' || *p == '\t') p++;
        if (*p >= '0' && *p <= '9') id = strtol(p, NULL, 10);
        else {

            for (end = p; *end && *end != ' ' && *end != '\t' && *end != '#' && *end != '\r' && *end != '\n'; end++) {}
            if (end == p || *p == '#' || !memchr(p, ':', (size_t)(end - p))) continue;
            *end = 0;
            id = card_by_identity(p);
        }
        if (id >= 1 && id <= live_count() && !member[list][id]) { member[list][id] = 1; count++; }
    }
    fclose(file);
    if (host->log_enabled(host)) host->log(host, "tcg-frame-colors: %d cards from %s", count, name);
}

static int in_list(int list, int id)
{
    if (list == LIST_FUSION) {
        int which = host->setting(host, "list", 0) ? 1 : 0;
        if (which != fusion_file) {
            fusion_file = which;
            load_list(LIST_FUSION, which ? "fm_fusions.txt" : "tcg_fusions.txt");
        }
    } else if (!loaded[list]) {
        load_list(list, list == LIST_RITUAL ? "rituals.txt" : "effects.txt");
    }
    return id >= 1 && id <= live_count() && member[list][id];
}

static const struct { int id; const char *key; int first, second; } dual[] = {
    {357, "colour_yamadron", 0, 0},
    {380, "colour_blue_eyes_ultimate", 0, 0},
    {374, "colour_gate_guardian", 0, 1},
};

static const struct { const char *identity, *key; int first, second; } more_cards[] = {
    {"more_cards:card-19:1", "mc_card_19", PURPLE, ORANGE},
    {"more_cards:card-20:1", "mc_card_20", PURPLE, ORANGE},
    {"more_cards:card-53:1", "mc_card_53", PURPLE, ORANGE},
    {"more_cards:card-76:1", "mc_card_76", PURPLE, ORANGE},
    {"more_cards:card-93:1", "mc_card_93", PURPLE, ORANGE},
    {"more_cards:card-106:1", "mc_card_106", PURPLE, ORANGE},
    {"more_cards:card-113:1", "mc_card_113", PURPLE, ORANGE},
    {"more_cards:card-199:1", "mc_card_199", PURPLE, ORANGE},
    {"more_cards:card-201:1", "mc_card_201", PURPLE, ORANGE},
    {"more_cards:card-204:1", "mc_card_204", PURPLE, ORANGE},
    {"more_cards:card-216:1", "mc_card_216", PURPLE, ORANGE},
    {"more_cards:card-236:1", "mc_card_236", PURPLE, ORANGE},
    {"more_cards:card-238:1", "mc_card_238", PURPLE, ORANGE},
    {"more_cards:card-251:1", "mc_card_251", PURPLE, ORANGE},
    {"more_cards:card-252:1", "mc_card_252", PURPLE, ORANGE},
    {"more_cards:card-272:1", "mc_card_272", PURPLE, ORANGE},
    {"more_cards:card-5:1", "mc_card_5", PURPLE, ORANGE},
    {"more_cards:card-6:1", "mc_card_6", PURPLE, ORANGE},
    {"more_cards:card-7:1", "mc_card_7", PURPLE, ORANGE},
    {"more_cards:card-45:1", "mc_card_45", PURPLE, ORANGE},
    {"more_cards:card-88:1", "mc_card_88", PURPLE, ORANGE},
    {"more_cards:card-156:1", "mc_card_156", BLUE, ORANGE},
    {"more_cards:card-198:1", "mc_card_198", PURPLE, ORANGE},
    {"more_cards:card-300:1", "mc_card_300", BLUE, PURPLE},
    {"more_cards:card-330:1", "mc_card_330", PURPLE, ORANGE},
    {"more_cards:card-396:1", "mc_card_396", PURPLE, ORANGE},
    {"more_cards:card-406:1", "mc_card_406", PURPLE, ORANGE},
    {"more_cards:card-439:1", "mc_card_439", PURPLE, ORANGE},
    {"more_cards:card-442:1", "mc_card_442", PURPLE, ORANGE},
    {"more_cards:card-444:1", "mc_card_444", PURPLE, ORANGE},
    {"more_cards:card-447:1", "mc_card_447", PURPLE, ORANGE},
    {"more_cards:card-489:1", "mc_card_489", PURPLE, ORANGE},
    {"more_cards:card-509:1", "mc_card_509", PURPLE, ORANGE},
    {"more_cards:card-518:1", "mc_card_518", PURPLE, ORANGE},
    {"more_cards:card-527:1", "mc_card_527", PURPLE, ORANGE},
    {"more_cards:card-534:1", "mc_card_534", PURPLE, ORANGE},
    {"more_cards:card-535:1", "mc_card_535", PURPLE, ORANGE},
    {"more_cards:card-538:1", "mc_card_538", PURPLE, ORANGE},
    {"more_cards:card-539:1", "mc_card_539", PURPLE, ORANGE},
    {"more_cards:card-542:1", "mc_card_542", PURPLE, ORANGE},
    {"more_cards:card-544:1", "mc_card_544", PURPLE, ORANGE},
    {"more_cards:card-545:1", "mc_card_545", PURPLE, ORANGE},
    {"more_cards:card-546:1", "mc_card_546", PURPLE, ORANGE},
    {"more_cards:card-547:1", "mc_card_547", PURPLE, ORANGE},
    {"more_cards:card-554:1", "mc_card_554", PURPLE, ORANGE},
    {"more_cards:card-555:1", "mc_card_555", PURPLE, ORANGE},
    {"more_cards:card-557:1", "mc_card_557", PURPLE, ORANGE},
};
#define NO_PICK (-2)
#define MORE_CARDS ((int)(sizeof more_cards / sizeof more_cards[0]))
static int more_cards_id[MORE_CARDS], more_cards_looked;

static int more_cards_pick(int id)
{
    int i;
    if (!more_cards_looked) {
        more_cards_looked = 1;
        for (i = 0; i < MORE_CARDS; i++)
            more_cards_id[i] = card_by_identity(more_cards[i].identity);
    }
    for (i = 0; i < MORE_CARDS; i++)
        if (more_cards_id[i] && more_cards_id[i] == id) {
            int pick = host->setting(host, more_cards[i].key, 0);
            return pick == 1 ? more_cards[i].first : pick == 2 ? more_cards[i].second : NO_PICK;
        }
    return NO_PICK;
}

enum { GOD_NONE, GOD_SLIFER, GOD_OBELISK, GOD_RA, GODS };
static const char *const god_identity[GODS] = {NULL, "more_cards:card-297:1", "more_cards:card-298:1", "more_cards:card-299:1"};
static const int god_tint[GODS][3] = {
    {256, 256, 256},
    {300, 120, 110},
    {150, 190, 330},
    {300, 250, 120},
};
static int god_id[GODS], gods_looked;

static int god_of(int id)
{
    int g;
    if (id <= CARD_COUNT || !host->setting(host, "gods", 1)) return GOD_NONE;
    if (!gods_looked) {
        gods_looked = 1;
        for (g = 1; g < GODS; g++) god_id[g] = card_by_identity(god_identity[g]);
    }
    for (g = 1; g < GODS; g++) if (god_id[g] && god_id[g] == id) return g;
    return GOD_NONE;
}

static void tint(u8 *rgb, int god)
{
    int i;
    for (i = 0; i < 3; i++) {
        int v = rgb[i] * god_tint[god][i] / 256;
        rgb[i] = (u8)(v > 255 ? 255 : v);
    }
}

extern int Tables_Fusion(int a, int b, int *result);
static u8 mod_fusion[CARD_TABLE_END];
static int mod_fusions_found;

static int mod_fusion_result(int id)
{
    if (!mod_fusions_found) {
        int n = live_count(), a, b, result;
        mod_fusions_found = 1;
        memset(mod_fusion, 0, sizeof mod_fusion);
        for (a = 1; a <= n; a++)
            for (b = a; b <= n; b++)
                if (Tables_Fusion(a, b, &result) && result >= 1 && result < CARD_TABLE_END) mod_fusion[result] = 1;
        if (host->log_enabled(host)) {
            int count = 0;
            for (a = 1; a < CARD_TABLE_END; a++) count += mod_fusion[a];
            host->log(host, "tcg-frame-colors: %d fusion results in the mods' tables", count);
        }
    }
    return id >= 1 && id < CARD_TABLE_END && mod_fusion[id];
}

static int is_monster(int id)
{
    return id >= 1 && id <= live_count() && ((gDuel_adwCardStats[id - 1] >> 26) & 0x1F) < CARD_TYPE_FIRST_SPELL;
}

static int mod_frame(int row, int id)
{
    if (row == ROW_PURPLE && host->setting(host, "card_mod_purple", 0)) return 0;
    return host->setting(host, "card_mod_frames", 0) && row != ROW_MONSTER && row >= 0 && row < ROWS && is_monster(id);
}

static int own_row(int row, int id)
{
    if (row == ROW_MONSTER || row < 0 || row >= ROWS || !is_monster(id)) return row;
    return ROW_MONSTER;
}

static int list_colour(int id);
static int mod_fusion_colour(int id, int colour);

static int colour_of(int id)
{
    int i;
    if (id < 1 || id > live_count()) return NORMAL;
    if (((gDuel_adwCardStats[id - 1] >> 26) & 0x1F) >= CARD_TYPE_FIRST_SPELL) return NORMAL;
    switch (god_of(id)) {
    case GOD_SLIFER: return ORANGE;
    case GOD_OBELISK: return BLUE;
    case GOD_RA: return NORMAL;
    }
    for (i = 0; i < (int)(sizeof dual / sizeof dual[0]); i++) {
        if (dual[i].id != id) continue;

        if (host->setting(host, dual[i].key, 0) == 0) return BLUE;
        return dual[i].second ? ORANGE : PURPLE;
    }
    if (id > CARD_COUNT) {
        int pick = more_cards_pick(id);
        if (pick != NO_PICK) return pick;
    }
    return mod_fusion_colour(id, list_colour(id));
}

static int list_colour(int id)
{
    if (host->setting(host, "ritual_blue", 1) && in_list(LIST_RITUAL, id)) return BLUE;
    if (host->setting(host, "effect_orange", 1) && in_list(LIST_EFFECT, id)) {

        if (host->setting(host, "fusion_purple", 1) && in_list(LIST_FUSION, id) &&
            !host->setting(host, "effect_over_fusion", 0)) return PURPLE;
        return ORANGE;
    }
    if (host->setting(host, "fusion_purple", 1) && in_list(LIST_FUSION, id)) return PURPLE;
    return NORMAL;
}

static int mod_fusion_colour(int id, int colour)
{
    int mode = host->setting(host, "mod_fusions_purple", 0), take;
    if (!mode || colour == PURPLE || !mod_fusion_result(id)) return colour;
    switch (mode) {
    case 1: take = colour == NORMAL; break;
    case 2: take = colour == NORMAL || colour == ORANGE; break;
    case 3: take = colour == NORMAL || colour == BLUE; break;
    case 4: take = colour == BLUE || colour == ORANGE; break;
    default: take = 1; break;
    }
    return take ? PURPLE : colour;
}

typedef char *(*FrameStyleFn)(int);
typedef int (*IntFn)(int);
typedef int (*VoidIntFn)(void);
static FrameStyleFn frame_style_of;
static IntFn frame_override_of;
static VoidIntFn layout_active;
static u8 style_written[CARD_TABLE_END];
#define STYLE_LENGTH 32

static int anime_on(void)
{
    return frame_style_of && layout_active && host->setting(host, "full_bleed", 0) && layout_active();
}

static const char *anime_style(int id)
{
    int type = (gDuel_adwCardStats[id - 1] >> 26) & 0x1F;
    if (type >= CARD_TYPE_FIRST_SPELL)
        return type == KIND_RITUAL && !host->setting(host, "ritual_spell_green", 0) ? "ritual-blue" : NULL;
    if (host->setting(host, "card_mod_frames", 0) && frame_override_of && frame_override_of(id) > 0) {
        if (!(frame_override_of(id) == ROW_PURPLE && host->setting(host, "card_mod_purple", 0))) return NULL;
    }
    switch (god_of(id)) {
    case GOD_SLIFER: return "tcg-slifer";
    case GOD_OBELISK: return "tcg-obelisk";
    case GOD_RA: return "tcg-ra";
    }
    switch (colour_of(id)) {
    case PURPLE: return "purple";
    case BLUE: return "blue";
    case ORANGE: return "orange";
    }
    return "gold";
}

static void anime_styles(void)
{
    int n, id, on;
    if (!frame_style_of) return;
    n = gCard_nCount < CARD_TABLE_END ? gCard_nCount : CARD_TABLE_END - 1;
    on = anime_on();
    for (id = 1; id <= n; id++) {
        char *name = frame_style_of(id);
        const char *want;
        if (!name) continue;
        if (name[0] && !style_written[id]) continue;
        want = on ? anime_style(id) : NULL;
        if (want) {
            if (strcmp(name, want)) snprintf(name, STYLE_LENGTH, "%s", want);
            style_written[id] = 1;
        } else if (style_written[id]) {
            name[0] = 0;
            style_written[id] = 0;
        }
    }
}

static int redirect(int row, int id)
{
    switch (row) {
    case ROW_MONSTER:
        return colour_of(id);
    case ROW_RITUAL:
        return host->setting(host, "ritual_spell_green", 0) ? GREEN : NORMAL;
    }
    return NORMAL;
}

static const s16 blue_rows[] = {254, 240, 255, 253, 252, 251, 250, 249, 248};
#define BLUE_ROWS ((int)(sizeof blue_rows / sizeof blue_rows[0]))
#define MAX_REFUSED 64

static int game_palette(int x, int y)
{
    if (y >= 241 && y <= 247) return 1;
    return x < 0x200 && x + 256 > 0x100 && ((y >= 248 && y <= 253) || y == 255);
}
typedef struct {
    int first_row;
    int row, x;
    int refused[MAX_REFUSED][2], refused_count;
    u16 put[256];
    int ready;
    u32 tag0;
    u32 tags[256];
} BlueRow;
static BlueRow blue_large = {LARGE_FIRST_ROW, -1, PALETTE_X}, blue_small = {SMALL_FIRST_ROW, -1, PALETTE_X};
static int blue_screen = -1;

static int in_duel(void) { return (D_8009B26C & 0x1F) == MODE_DUEL; }

static int target_row(int to, int first_row)
{
    if (to != BLUE) return to;

    if (to == BLUE) return ROW_RITUAL;
    {
        BlueRow *b = first_row == LARGE_FIRST_ROW ? &blue_large : &blue_small;
        return b->row >= 0 ? b->row - first_row : ROW_RITUAL;
    }
}

static int target_x(int to)
{
    (void)to;
    return PALETTE_X;
}

static int small_from = -1, small_to = NORMAL, small_god, small_monster;

static void keep_blue(BlueRow *b, const BlueRow *other, int hd);
static void read_row_at(int x, int y, u16 *out);
extern u32 *TextureDump_Tags;
#define VRAM_WIDTH 1024

#define GOD_FRAMES 8
static struct { u8 *frame; int index; } god_frames[GOD_FRAMES];

static void remember_god_frame(u8 *frame, int index)
{
    int i, slot = -1, god = god_of(*(s16 *)(D_800EA0E8 + index * RESOURCE_RECORD_SIZE + RESOURCE_CARD_ID));
    for (i = 0; i < GOD_FRAMES; i++)
        if (god_frames[i].frame == frame) { god_frames[i].frame = NULL; if (slot < 0) slot = i; }
    if (!god) return;
    for (i = 0; slot < 0 && i < GOD_FRAMES; i++)
        if (!god_frames[i].frame ||
            GUEST_PTR(D_800EA0E8 + god_frames[i].index * RESOURCE_RECORD_SIZE) != god_frames[i].frame) slot = i;
    if (slot < 0) slot = 0;
    god_frames[slot].frame = frame;
    god_frames[slot].index = index;
}

static void forget_god_frame(const u8 *frame)
{
    int i;
    for (i = 0; i < GOD_FRAMES; i++)
        if (god_frames[i].frame == frame) god_frames[i].frame = NULL;
}

static int god_frame(const u8 *object)
{
    int i;
    for (i = 0; i < GOD_FRAMES; i++) {
        const u8 *record;
        if (god_frames[i].frame != object) continue;
        record = D_800EA0E8 + god_frames[i].index * RESOURCE_RECORD_SIZE;
        if (GUEST_PTR(record) != object) { god_frames[i].frame = NULL; return GOD_NONE; }
        return god_of(*(const s16 *)(record + RESOURCE_CARD_ID));
    }
    return GOD_NONE;
}

#define BLUE_FRAMES 8
static struct { u8 *frame; int index; } blue_frames[BLUE_FRAMES];
static int monster_shown;

static void remember_blue_frame(u8 *frame, int index, int blue)
{
    int i, slot = -1;
    for (i = 0; i < BLUE_FRAMES; i++)
        if (blue_frames[i].frame == frame) { blue_frames[i].frame = NULL; if (slot < 0) slot = i; }
    if (!blue) return;
    for (i = 0; slot < 0 && i < BLUE_FRAMES; i++)
        if (!blue_frames[i].frame ||
            GUEST_PTR(D_800EA0E8 + blue_frames[i].index * RESOURCE_RECORD_SIZE) != blue_frames[i].frame) slot = i;
    if (slot < 0) slot = 0;
    blue_frames[slot].frame = frame;
    blue_frames[slot].index = index;
}

static int blue_frame(const u8 *object)
{
    int i;
    for (i = 0; i < BLUE_FRAMES; i++) {
        if (blue_frames[i].frame != object) continue;
        if (GUEST_PTR(D_800EA0E8 + blue_frames[i].index * RESOURCE_RECORD_SIZE) != object) {
            blue_frames[i].frame = NULL;
            return 0;
        }
        return 1;
    }
    return 0;
}

#define OBJECT_VARIANT 0x69
#define VARIANT_BACK 2

static void sheet(void *object, s32 ot, s32 depth)
{
    u8 *o = object;
    if (anime_on()) {
        if (original_sheet) original_sheet(object, ot, depth);
        return;
    }
    int back = o[OBJECT_VARIANT] == VARIANT_BACK;
    int god = back ? 0 : god_frame(object);
    u8 *rgb = o + 0x0C, keep[3];
    if (blue_frame(object)) {
        if (back) {

            u16 row = *(u16 *)(o + OBJECT_FIELD_42);
            *(u16 *)(o + OBJECT_FIELD_42) = (u16)(LARGE_FIRST_ROW + ROW_MONSTER);
            if (original_sheet) original_sheet(object, ot, depth);
            *(u16 *)(o + OBJECT_FIELD_42) = row;
            return;
        }
        monster_shown = 1;
    }
    if (god && host->setting(host, "large", 1)) {
        memcpy(keep, rgb, 3);
        tint(rgb, god);
        if (original_sheet) original_sheet(object, ot, depth);
        memcpy(rgb, keep, 3);
        return;
    }
    if (original_sheet) original_sheet(object, ot, depth);
}

static u8 *large(s32 index, s32 x, s32 y)
{
    u8 *frame = original_large ? original_large(index, x, y) : NULL;
    int row, to;
    if (!frame || !host->setting(host, "large", 1) || anime_on()) return frame;
    row = *(u16 *)(frame + OBJECT_FIELD_42) - LARGE_FIRST_ROW;
    if (row < 0 || row >= ROWS) return frame;
    {
        s16 id = *(s16 *)(D_800EA0E8 + index * RESOURCE_RECORD_SIZE + RESOURCE_CARD_ID);
        int own;
        if (mod_frame(row, id)) {

            forget_god_frame(frame);
            remember_blue_frame(frame, index, row == ROW_RITUAL);
            return frame;
        }
        own = own_row(row, id);
        if (own != row) {
            row = own;
            *(u16 *)(frame + OBJECT_FIELD_42) = (u16)(LARGE_FIRST_ROW + row);
        }
        to = redirect(row, id);
    }
    if (row == ROW_MONSTER) remember_god_frame(frame, index);
    remember_blue_frame(frame, index, row == ROW_MONSTER && to == BLUE);

    if (to != NORMAL) {
        *(u16 *)(frame + OBJECT_FIELD_42) = (u16)(LARGE_FIRST_ROW + target_row(to, LARGE_FIRST_ROW));
        if (to == BLUE) {
            static int told;
            *(u16 *)(frame + OBJECT_FIELD_40) = (u16)target_x(to);
            if ((told < 4 || (!in_duel() && told < 40)) && host->log_enabled(host)) {
                u16 c[256] = {0};
                int i, n = 0;
                const u32 *t = TextureDump_Tags && blue_large.row >= 0 ? TextureDump_Tags + blue_large.row * VRAM_WIDTH + blue_large.x : NULL;
                told++;
                if (blue_large.row >= 0) {
                    read_row_at(blue_large.x, blue_large.row, c);
                    for (i = 0; i < 256; i++) if (c[i]) n++;
                }
                {
                    u16 o[256];
                    int on = 0;
                    const u32 *ot = TextureDump_Tags ? TextureDump_Tags + (LARGE_FIRST_ROW + ROW_ORANGE) * VRAM_WIDTH + PALETTE_X : NULL;
                    read_row_at(PALETTE_X, LARGE_FIRST_ROW + ROW_ORANGE, o);
                    for (i = 0; i < 256; i++) if (o[i]) on++;
                    host->log(host, "tcg-frame-colors:   orange row: %d colours, tag %u; blue first colours %04x %04x %04x, orange %04x %04x %04x",
                              on, ot ? (unsigned)ot[0] : 0u, c[0], c[1], c[2], o[0], o[1], o[2]);
                }
                host->log(host, "tcg-frame-colors: blue large card %d: CLUT (%d, %d), %d colours, tag %u, ready %d, mode %d",
                          *(s16 *)(D_800EA0E8 + index * RESOURCE_RECORD_SIZE + RESOURCE_CARD_ID), blue_large.x, blue_large.row,
                          n, t ? (unsigned)t[0] : 0u, blue_large.ready, D_8009B26C & 0x1F);
            }
        }
    }
    return frame;
}

static u32 ritual_tag, monster_tag;

static void pick_ritual_picture(void)
{
    u32 *tag;
    if (!TextureDump_Tags) return;
    tag = TextureDump_Tags + (LARGE_FIRST_ROW + ROW_RITUAL) * VRAM_WIDTH + PALETTE_X;
    if (!*tag) { monster_shown = 0; return; }
    if (*tag != monster_tag) {
        ritual_tag = *tag;
        monster_tag = ritual_tag + 2;
    }
    *tag = monster_shown && hd_blue() ? monster_tag : ritual_tag;
    monster_shown = 0;
}

static void large_parts(void *object, s32 arg1)
{
    u8 *frame = GUEST_PTR((u8 *)object + 0x54);
    if (anime_on()) {
        if (original_large_parts) original_large_parts(object, arg1);
        return;
    }
    {
        int index = ((u8 *)object)[0x67];
        s16 id = *(s16 *)(D_800EA0E8 + index * RESOURCE_RECORD_SIZE + RESOURCE_CARD_ID);
        if (((u8 *)object)[0x68] < CARD_TYPE_FIRST_SPELL && redirect(ROW_MONSTER, id) == BLUE) monster_shown = 1;
    }
    u16 x = frame ? *(u16 *)(frame + OBJECT_FIELD_40) : PALETTE_X;
    if (frame) *(u16 *)(frame + OBJECT_FIELD_40) = PALETTE_X;
    if (original_large_parts) original_large_parts(object, arg1);
    if (frame) *(u16 *)(frame + OBJECT_FIELD_40) = x;
}

static void submit(void *sprite, void *packet, s32 ot, s32 mode, void *extra)
{
    if ((small_to != NORMAL || small_god || small_monster) && IS_SMALL_FACE_SPRITE(sprite)) {
        u8 *k = sprite;

        u16 cy = *(u16 *)(k + 0x12);
        if (*(u16 *)(k + 0x0E) == 0x8000 && *(u32 *)(k + 0x08) == 0x003C0034 && *(u16 *)(k + 0x10) == PALETTE_X &&
            cy >= SMALL_FIRST_ROW && cy < SMALL_FIRST_ROW + ROWS &&
            (cy == SMALL_FIRST_ROW + small_from ||
             (small_monster && (!host->setting(host, "card_mod_frames", 0) ||
                                (cy == SMALL_FIRST_ROW + ROW_PURPLE && host->setting(host, "card_mod_purple", 0)))))) {
            if (small_to != NORMAL)
                *(u16 *)(k + 0x12) = (u16)(SMALL_FIRST_ROW + target_row(small_to, SMALL_FIRST_ROW));
            else if (small_monster)
                *(u16 *)(k + 0x12) = (u16)(SMALL_FIRST_ROW + ROW_MONSTER);
            if (small_god) tint(k + 0x14, small_god);
        }
    }
    if (original_submit) original_submit(sprite, packet, ot, mode, extra);
}

static int row_of_kind(int kind)
{
    if (kind < CARD_TYPE_FIRST_SPELL) return ROW_MONSTER;
    if (kind == KIND_MAGIC || kind == KIND_EQUIP) return ROW_MAGIC;
    if (kind == KIND_TRAP) return ROW_TRAP;
    if (kind == KIND_RITUAL) return ROW_RITUAL;
    return -1;
}

static void small(void *object, s32 a1, s32 a2, s32 a3)
{
    u8 *o = object;
    if (host->setting(host, "small", 1) && o[OBJECT_FIELD_67] == 0) {
        small_from = row_of_kind(o[OBJECT_FIELD_68]);
        {
            s16 id = *(s16 *)(D_801A7AD8 + o[OBJECT_FIELD_6A] * CARD_RECORD_SIZE + CARD_RECORD_ID);
            small_to = small_from < 0 ? NORMAL : redirect(small_from, id);
            small_god = small_from == ROW_MONSTER ? god_of(id) : GOD_NONE;
            small_monster = small_from == ROW_MONSTER;
        }
    }
    if (original_small) original_small(object, a1, a2, a3);
    small_to = NORMAL;
    small_god = GOD_NONE;
    small_monster = 0;
}

static void field(void *record, void *prim, void *sprite, s32 *color)
{
    u8 *object = GUEST_PTR((u8 *)record + HOLDER_MODEL);
    int to = NORMAL, row = -1, own = -1;

    if (object && host->setting(host, "field", 1) &&
        !(*(u16 *)((u8 *)record + CARD_RECORD_FLAGS) & CARD_FLAG_FACE_DOWN)) {
        row = *(u16 *)(object + OBJECT_FIELD_42);
        if (mod_frame(row, *(s16 *)((u8 *)record + CARD_RECORD_ID))) {
            if (original_field) original_field(record, prim, sprite, color);
            return;
        }
        own = own_row(row, *(s16 *)((u8 *)record + CARD_RECORD_ID));
        if (own >= 0 && own < ROWS) to = redirect(own, *(s16 *)((u8 *)record + CARD_RECORD_ID));
    }
    if (to != NORMAL || own != row || (row == ROW_MONSTER && god_of(*(s16 *)((u8 *)record + CARD_RECORD_ID)))) {
        int god = own == ROW_MONSTER ? god_of(*(s16 *)((u8 *)record + CARD_RECORD_ID)) : GOD_NONE;
        u8 keep[3];
        if (god) { memcpy(keep, object + 0x0C, 3); tint(object + 0x0C, god); }
        if (own != row) *(u16 *)(object + OBJECT_FIELD_42) = (u16)own;
        if (to != NORMAL) *(u16 *)(object + OBJECT_FIELD_42) = (u16)target_row(to, SMALL_FIRST_ROW);
        if (original_field) original_field(record, prim, sprite, color);
        *(u16 *)(object + OBJECT_FIELD_42) = (u16)row;
        if (god) memcpy(object + 0x0C, keep, 3);
        return;
    }
    if (original_field) original_field(record, prim, sprite, color);
}

static u16 blue_of(u16 c)
{
    int r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31;
    int max = r > g ? (r > b ? r : b) : (g > b ? g : b);
    int min = r < g ? (r < b ? r : b) : (g < b ? g : b);
    int chroma = max - min, hue, x, nr, ng, nb;
    if (!(c & 0x7FFF) || chroma < 2 || max != r && max != g) return c;

    if (max == r) hue = 60 * (g - b) / chroma;
    else hue = 120 + 60 * (b - r) / chroma;
    if (hue < 33 || hue > 80) return c;

    x = chroma * (60 - abs((BLUE_HUE % 120) - 60)) / 60;
    nr = min;
    ng = min + x;
    nb = min + chroma;
    return (u16)((c & 0x8000) | nr | (ng << 5) | (nb << 10));
}

static u16 purple_of(u16 c)
{
    int r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31, l = (r + g + b) / 3;
    int pr = l * 8 / 10 + 2, pg = l / 2, pb = l * 11 / 10 + 3;
    if (!(c & 0x7FFF)) return c;
    if (pr > 31) pr = 31;
    if (pb > 31) pb = 31;
    return (u16)((c & 0x8000) | pr | (pg << 5) | (pb << 10));
}

static u16 orange_of(u16 c)
{
    int r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31, l = (r + g + b) / 3;
    int pr = l * 12 / 10 + 3, pg = l * 3 / 4, pb = l * 3 / 10;
    if (!(c & 0x7FFF)) return c;
    if (pr > 31) pr = 31;
    return (u16)((c & 0x8000) | pr | (pg << 5) | (pb << 10));
}

static int channel_distance(u16 a, u16 b)
{
    int dr = (a & 31) - (b & 31), dg = ((a >> 5) & 31) - ((b >> 5) & 31), db = ((a >> 10) & 31) - ((b >> 10) & 31);
    return dr * dr + dg * dg + db * db;
}

static u16 rows[ROWS][256], want[256], seen[256];

extern u32 *TextureDump_Tags;
#define VRAM_WIDTH 1024
#if !(defined(__x86_64__) || defined(__aarch64__)) || defined(MEMORIES_TRANSLATED)
extern int MoveImage(Rect *rect, int x, int y);
#endif

static void read_row_at(int x, int y, u16 *out)
{
    Rect r = {0, 0, 256, 1};
    r.x = (s16)x;
    r.y = (s16)y;
    StoreImage(&r, (u32 *)out);
    DrawSync(0);
}

static int all_zero(const u16 *row)
{
    int i;
    for (i = 0; i < 256; i++) if (row[i]) return 0;
    return 1;
}

#define read_row(y, out) read_row_at(PALETTE_X, (y), (out))

static int untouched(int x, int y)
{
    const u32 *tag;
    int i;
    if (!TextureDump_Tags) return 1;
    tag = TextureDump_Tags + y * VRAM_WIDTH + x;
    for (i = 0; i < 256; i++) if (tag[i]) return 0;
    return 1;
}

static int was_refused(const BlueRow *b, int x, int y)
{
    int k;
    for (k = 0; k < b->refused_count; k++) if (b->refused[k][0] == x && b->refused[k][1] == y) return 1;
    return 0;
}

static u16 whole_row[VRAM_WIDTH];

static int find_row(BlueRow *b, const BlueRow *other)
{

    int pass, r, strict;
    for (strict = 1; strict >= 0; strict--)
    for (pass = 0; pass < 3; pass++) {
        if (b == &blue_small && pass != 2) continue;
        for (r = 0; r < BLUE_ROWS; r++) {
            int y = blue_rows[r], x;
            Rect whole = {0, 0, VRAM_WIDTH, 1};
            whole.y = y;
            StoreImage(&whole, (u32 *)whole_row);
            DrawSync(0);
            for (x = 0x100; x + 256 <= VRAM_WIDTH; x += 16) {
                int i, empty = 1;
                if (pass == 0 && x != 0x200 && x != 0x300) continue;
                if (pass == 1 && (x == 0x200 || x == 0x300 || x == PALETTE_X)) continue;
                if (pass == 2 && x != PALETTE_X) continue;
                if (game_palette(x, y) || was_refused(b, x, y)) continue;
                if (other->row == y && other->x < x + 256 && x < other->x + 256) continue;
                for (i = 0; i < 256 && empty; i++) empty = whole_row[x + i] == 0;
                if (!empty || (strict && !untouched(x, y))) continue;
                b->x = x;
                return y;
            }
        }
    }
    return -1;
}

static void refuse(BlueRow *b)
{
    b->ready = 0;
    if (b->refused_count < MAX_REFUSED) {
        b->refused[b->refused_count][0] = b->x;
        b->refused[b->refused_count][1] = b->row;
        b->refused_count++;
    }
    if (host->log_enabled(host)) host->log(host, "tcg-frame-colors: (%d, %d) is in use, looking again", b->x, b->row);
    b->row = -1;
}

static void keep_tags(BlueRow *b)
{
    u32 *tag;
    if (!b->ready || b->row < 0 || !TextureDump_Tags) return;
    tag = TextureDump_Tags + b->row * VRAM_WIDTH + b->x;
    if (memcmp(tag, b->tags, sizeof b->tags) == 0) return;

    read_row_at(b->x, b->row, seen);
    if (memcmp(seen, b->put, sizeof seen) == 0) memcpy(tag, b->tags, sizeof b->tags);
}

static void keep_blue(BlueRow *b, const BlueRow *other, int hd)
{
    Rect r = {PALETTE_X, 0, 256, ROWS};
    int i, empty = 1;

    r.y = (s16)b->first_row;
    StoreImage(&r, (u32 *)rows);
    DrawSync(0);
    for (i = 0; i < 256 && empty; i++) empty = !(rows[ROW_MONSTER][i] & 0x7FFF);
    if (empty) return;

    if (b->row >= 0) {
        read_row_at(b->x, b->row, seen);
        if (memcmp(seen, b->put, sizeof seen) != 0 && !all_zero(seen)) refuse(b);
    }
    if (b->row < 0) {
        b->row = find_row(b, other);
        if (b->row < 0) {
            static int told;
            if (!told && host->log_enabled(host)) {
                int r;
                told = 1;
                host->log(host, "tcg-frame-colors: no room for blue (rows %d+); what each row holds:", b->first_row);
                for (r = 0; r < BLUE_ROWS; r++) {
                    int y = blue_rows[r], x, colours = 0, tagged = 0;
                    Rect whole = {0, 0, VRAM_WIDTH, 1};
                    char map[65];
                    whole.y = y;
                    StoreImage(&whole, (u32 *)whole_row);
                    DrawSync(0);
                    for (x = 0; x < 64; x++) {
                        int i, c = 0, t = 0;
                        for (i = 0; i < 16; i++) {
                            if (whole_row[x * 16 + i]) c++;
                            if (TextureDump_Tags && TextureDump_Tags[y * VRAM_WIDTH + x * 16 + i]) t++;
                        }
                        map[x] = c && t ? 'B' : c ? 'C' : t ? 'T' : '.';
                        colours += c; tagged += t;
                    }
                    map[64] = 0;
                    host->log(host, "tcg-frame-colors: row %d %s (%d colours, %d tagged)", y, map, colours, tagged);
                }
            }
            return;
        }
        b->ready = 0;
        if (host->log_enabled(host)) host->log(host, "tcg-frame-colors: blue for rows %d+ at (%d, %d)", b->first_row, b->x, b->row);
    }

    if (hd && !all_zero(rows[ROW_ORANGE])) {

        const u32 *orange = TextureDump_Tags ? TextureDump_Tags + (b->first_row + ROW_ORANGE) * VRAM_WIDTH + PALETTE_X : NULL;
        int i;
        if (!b->ready || memcmp(rows[ROW_ORANGE], b->put, sizeof b->put) != 0) {
            Rect to = {0, 0, 256, 1};
            read_row_at(b->x, b->row, seen);
            if (memcmp(seen, rows[ROW_ORANGE], sizeof seen) != 0) {
                to.x = (s16)b->x;
                to.y = (s16)b->row;
                LoadImage(&to, (u32 *)rows[ROW_ORANGE]);
                DrawSync(0);
            }
            memcpy(b->put, rows[ROW_ORANGE], sizeof b->put);
        }
        if (orange && orange[0]) {
            for (i = 0; i < 256; i++) b->tags[i] = orange[i] ? orange[i] + 2 : 0;
            b->tag0 = b->tags[0];
            b->ready = 1;
            keep_tags(b);
        }
        return;
    }

    for (i = 0; i < 256; i++) {
        u16 c = rows[ROW_MONSTER][i];
        int frame = c != rows[ROW_RITUAL][i] || c != rows[ROW_PURPLE][i];
        want[i] = frame ? blue_of(c) : c;
    }
    read_row_at(b->x, b->row, seen);
    if (memcmp(seen, want, sizeof want) != 0) {
        Rect to = {0, 0, 256, 1};
        to.x = (s16)b->x;
        to.y = (s16)b->row;
        LoadImage(&to, (u32 *)want);
        DrawSync(0);
    }
    memcpy(b->put, want, sizeof want);
}

static void frame(void)
{
    static int tick, style_tick;
    int mode = D_8009B26C & 0x1F, hd = hd_blue();
    pick_ritual_picture();
    if (++style_tick >= 30) {
        style_tick = 0;
        anime_styles();
    }
    if (hd) {
        keep_tags(&blue_large);
        keep_tags(&blue_small);
    }
    if (++tick < CHECK_EVERY) return;
    tick = 0;

    if (mode != blue_screen) {
        blue_screen = mode;
        blue_large.refused_count = blue_small.refused_count = 0;
    }
    (void)hd;
}

#define SPARES 6
static void mini_slots(int *slots, int n)
{
    static const int spare[SPARES] = {0x1F0, 0x1E0, 0x1D0, 0x1C0, 0x1B0, 0x1A0};
    u16 row[256];
    Rect r = {PALETTE_X, MINI_ROW, 256, 1};
    int used[SPARES] = {0}, k, i, got = 0;
    StoreImage(&r, (u32 *)row);
    DrawSync(0);
    for (k = 0; k < SPARES && got < n; k++) {
        int at = spare[k] - PALETTE_X;
        for (i = 0; i < 16 && row[at + i] == 0; i++) {}
        if (i < 16) continue;
        slots[got++] = spare[k];
        used[k] = 1;
    }
    for (k = 0; k < SPARES && got < n; k++)
        if (!used[k]) { slots[got++] = spare[k]; used[k] = 1; }
}

static void mini_tint(const u16 *in, int god, u16 *out)
{
    int i, ch;
    for (i = 0; i < 16; i++) {
        u16 c = in[i], made = c & 0x8000;
        out[i] = c;
        if (!(c & 0x7FFF)) continue;
        for (ch = 0; ch < 3; ch++) {
            int v = ((c >> (5 * ch)) & 31) * god_tint[god][ch] / 256;
            made |= (u16)((v > 31 ? 31 : v) << (5 * ch));
        }
        out[i] = made ? made : c;
    }
}

static void mini_row(int x, u16 *colours, int load)
{
    Rect r = {0, MINI_ROW, 16, 1};
    r.x = (s16)x;
    if (load) LoadImage(&r, (u32 *)colours);
    else StoreImage(&r, (u32 *)colours);
    DrawSync(0);
}

static void mini_in(const u16 *mini, const u16 *monster_large, const u16 *other, u16 (*fallback)(u16), u16 *out)
{
    int i, j;
    for (i = 0; i < 16; i++) {
        int best = -1, best_distance = 0;
        out[i] = mini[i];
        if (!(mini[i] & 0x7FFF)) continue;
        for (j = 1; j < 256; j++) {
            int d;
            if (!(monster_large[j] & 0x7FFF)) continue;
            d = channel_distance(mini[i], monster_large[j]);
            if (best < 0 || d < best_distance) { best = j; best_distance = d; }
        }
        if (best >= 0 && (other[best] & 0x7FFF) && other[best] != monster_large[best])
            out[i] = (u16)((other[best] & 0x7FFF) | (mini[i] & 0x8000));
        else
            out[i] = fallback(mini[i]);
    }
}

static void library(void)
{
    u16 mini[16], out[16], orange_mini[16], blue_mini[16], god_mini[16];
    u16 monster_large[256], purple_large[256], orange_large[256];
    Rect r = {PALETTE_X, LARGE_FIRST_ROW + ROW_MONSTER, 256, 1};
    int slots[2 + GODS - 1], purple_x, orange_x, blue_x = MINI_RITUAL_X, id, g;

    if (original_library) original_library();
    if (!host->setting(host, "library", 1)) return;
    mini_slots(slots, host->setting(host, "gods", 1) ? 2 + GODS - 1 : 2);
    purple_x = slots[0];
    orange_x = slots[1];
    mini_row(MINI_MONSTER_X, mini, 0);
    StoreImage(&r, (u32 *)monster_large);
    r.y = LARGE_FIRST_ROW + ROW_PURPLE;
    StoreImage(&r, (u32 *)purple_large);
    r.y = LARGE_FIRST_ROW + ROW_ORANGE;
    StoreImage(&r, (u32 *)orange_large);
    DrawSync(0);

    mini_in(mini, monster_large, purple_large, purple_of, out);
    mini_row(purple_x, out, 1);
    mini_in(mini, monster_large, orange_large, orange_of, out);
    mini_row(orange_x, out, 1);
    memcpy(orange_mini, out, sizeof out);

    if (host->setting(host, "gods", 1)) {
        mini_row(blue_x, blue_mini, 0);
        for (g = 1; g < GODS; g++) {
            mini_tint(g == GOD_SLIFER ? orange_mini : g == GOD_OBELISK ? blue_mini : mini, g, god_mini);
            mini_row(slots[1 + g], god_mini, 1);
        }
    }

    for (id = 1; id <= live_count(); id++) {
        int kind = (gDuel_adwCardStats[id - 1] >> 26) & 0x1F, row = row_of_kind(kind), to, x = -1;
        if (row < 0) continue;
        s16 *selector = (s16 *)(D_800EA1E8 + id * LIBRARY_STRIDE + LIBRARY_SELECTOR);
        int given = -1;

        if (row == ROW_MONSTER && *selector > MINI_MONSTER_X && *selector < MINI_MONSTER_X + ROWS * 0x10 &&
            !((*selector - MINI_MONSTER_X) & 0xF)) {
            given = (*selector - MINI_MONSTER_X) / 0x10;
            if (mod_frame(given, id)) continue;
        }
        to = redirect(row, id);
        if (row == ROW_MONSTER && (g = god_of(id)) != GOD_NONE) x = slots[1 + g];
        else if (to == PURPLE) x = purple_x;
        else if (to == ORANGE) x = orange_x;
        else if (row == ROW_MONSTER && to == BLUE) x = blue_x;
        else if (to == GREEN) x = MINI_MAGIC_X;
        else if (given >= 0) x = MINI_MONSTER_X;
        if (x >= 0) *selector = (s16)x;
    }
    if (host->log_enabled(host))
        host->log(host, "tcg-frame-colors: Library purple at %d, orange at %d, blue at %d (row %d)", purple_x, orange_x, blue_x, MINI_ROW);
}

static void applied(int on)
{
    int i;
    if (!on) return;

    fusion_file = -1;
    have_hd_blue = -1;
    for (i = 0; i < LISTS; i++) loaded[i] = 0;
    more_cards_looked = 0;
    gods_looked = 0;
    mod_fusions_found = 0;
    anime_styles();
}

int MemoriesModInit(const MemoriesModHost *from, MemoriesMod *mod)
{
    if (from->api < 4) return 0;
    host = from;
    mod->api = 4;
    frame_style_of = (FrameStyleFn)host->symbol(host, "Cards_FrameStyle");
    frame_override_of = (IntFn)host->symbol(host, "Cards_FrameOverride");
    layout_active = (VoidIntFn)host->symbol(host, "CardLayout_Active");
    mod->applied = applied;
    mod->frame = frame;
    return host->hook(host, (void *)func_800291E0, (void *)large, (void **)&original_large) &&
           host->hook(host, (void *)func_80028B08, (void *)large_parts, (void **)&original_large_parts) &&
           host->hook(host, (void *)func_80016784, (void *)small, (void **)&original_small) &&
           host->hook(host, (void *)DisplayObject_SubmitPacket, (void *)submit, (void **)&original_submit) &&
           host->hook(host, (void *)func_80015EF4, (void *)field, (void **)&original_field) &&
           host->hook(host, (void *)func_8002BFCC, (void *)library, (void **)&original_library) &&
           host->hook(host, (void *)DisplayObject_RenderSpriteSheet, (void *)sheet, (void **)&original_sheet);
}
