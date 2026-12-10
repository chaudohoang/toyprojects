/* API-4 special preview below the stock v0.2.0 helper. No native executable
 * patching, gameplay event dispatch, RNG, or writes to hand/game records. */
#include "monster-effects.h"
#include "fusion_preview.h"
#include "fusion_core.h"
#include "pc/cards/cards.h"
#include "pc/cards/rules.h"
#include "pc/cards/tables.h"
#include "pc/cards/fusion_helper.h"
#include "pc/platform/settings.h"
#include "pc/platform/platform.h"
#include "game/duel_hand.h"
#include "game/duel_scene_state.h"
#include "game/duel_scene_card_placement.h"
#include "game/duel_terrain_boost.h"
#include "game/display_object.h"
#include "game/duel_effect.h"
#include "game/duel_action_lock.h"
#include "game/duel_check_quit_input.h"
#define D_8009B360_AS_SIDE_ARRAY
#include "game/duel_side_state.h"
#include <stdio.h>
#include <string.h>

extern unsigned char D_8009B26C, D_8009B26E, D_8009B174;

typedef struct {
    FusionCard hand[FUSION_HAND];
    int prefix[FUSION_HAND], picked, card_count, caps[2], terrain[20];
    int substitutes_enabled, equip_preview;
    unsigned generation;
} PreviewInput;

static PreviewInput input_cache;
static int cache_valid, visible, status;
static FusionLine target, current, route;
static char target_name[256], current_name[256];
static int card_x[FUSION_HAND], card_y[FUSION_HAND];
static unsigned preview_generation;
static int native_preview_rows;
/* Memoize only within one planning pass. Settings/load invalidation and a
 * fresh hand rebuild cannot reuse a result from old card or Fusion tables. */
static struct { int base, last, result; } terminal_cache[512];
static int terminal_cache_count;

void MonsterEffects_InvalidateFusionPreview(void)
{
    ++preview_generation;
    cache_valid = 0;
}

static FusionCard preview_card(int id)
{
    FusionCard result = {0};
    unsigned stats;
    if (!Cards_Valid(id)) return result;
    stats = (unsigned)gDuel_adwCardStats[id - 1];
    result.id = id;
    result.type = (int)(stats >> CARD_STAT_TYPE_SHIFT & CARD_STAT_TYPE_MASK);
    result.attack = (int)(stats & CARD_STAT_VALUE_MASK) * CARD_STAT_SCALE;
    result.defense = (int)(stats >> CARD_STAT_DEFENSE_SHIFT & CARD_STAT_VALUE_MASK) * CARD_STAT_SCALE;
    result.terrain = Duel_GetTerrainBoost(result.type);
    return result;
}

static int preview_bonus(int equipment, int monster, int modifier)
{
    int value = Tables_EquipBonus(equipment, monster, equipment == 657 ? 1000 : 500);
    int room = 2 * Tables_StatCapEither();
    if (room > TABLES_LIMIT_STAT_MAX) room = TABLES_LIMIT_STAT_MAX;
    if (modifier + value > room) value = room - modifier;
    if (modifier + value < -room) value = -room - modifier;
    return value;
}

static int preview_terminal(const FusionCard *hand, const int *slots, int count,
    int accumulated_id, int last_id)
{
    int i, result = 0;
    (void)hand; (void)slots; (void)count;
    if (!MonsterEffects_IsFusionSubstitute(last_id)) return 0;
    for (i = 0; i < terminal_cache_count; ++i)
        if (terminal_cache[i].base == accumulated_id && terminal_cache[i].last == last_id)
            return terminal_cache[i].result;
    MonsterEffects_ResolveFusionSubstitute(accumulated_id, last_id, &result, 0);
    if (terminal_cache_count < 512) {
        terminal_cache[terminal_cache_count].base = accumulated_id;
        terminal_cache[terminal_cache_count].last = last_id;
        terminal_cache[terminal_cache_count++].result = result;
    }
    return result;
}

static void preview_name(int id, char out[256])
{
    out[0] = 0;
    if (Cards_Valid(id) && Cards_NameUtf8(id, out, 256) && out[0]) return;
    if (Cards_Valid(id)) snprintf(out, 256, "Card %d", id);
}

static void preview_update(void)
{
    static const FusionRules rules = {preview_card, CardRules_Fusion, CardRules_Equip, preview_bonus,
        MonsterEffects_EquipBonuses};
    PreviewInput input = {0};
    int slot, count = 0, has_substitute = 0, has_maha = 0, side = D_8009B1D5;
    visible = 0;
    if (!MonsterEffects_FusionPreviewBridgeActive() ||
        !Settings_Get(SET_FUSION_HELPER) ||
        (D_8009B26C & 31) != 3 || D_8009B26E != 0x81 ||
        (gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) != 4 ||
        (D_8009B174 & 15) != 1 || side < 0 || side > 1 || D_8009B360[side] >= 0 ||
        gDuel_bEffectState || gDuel_wCardEffectFlags || gDuel_bQuitDialogState) return;
    for (slot = 0; slot < FUSION_HAND; ++slot) input.prefix[slot] = -1;
    for (slot = 0; slot < FUSION_HAND; ++slot) {
        const DuelHandSlot *pick = &D_800EA030[slot];
        const DisplayObject *object = (const DisplayObject *)pick->object;
        const DuelCardRecord *record;
        int index;
        if (!object) continue;
        index = object->field_6A;
        if (index < 0 || index >= DUEL_CARD_RECORD_COUNT) return;
        record = &D_801A7AD8[index];
        if (!Cards_Valid(record->card_id) || !(record->flags & DUEL_CARD_FLAG_OCCUPIED)) return;
        input.hand[slot] = (FusionCard){record->card_id, Cards_Type(record->card_id),
            record->attack, record->defense, record->stat_modifier, record->terrain_modifier,
            record->defense_modifier};
        card_x[slot] = (short)object->field_30.h.field_30;
        card_y[slot] = (short)object->field_30.h.field_32;
        ++count;
        if (MonsterEffects_IsFusionSubstituteEnabled(record->card_id)) has_substitute = 1;
        if (record->card_id == 493 && MonsterEffects_Enabled("maha_vailo")) has_maha = 1;
        if (pick->child) {
            int order = pick->active_09;
            if (order < 1 || order > FUSION_HAND || input.prefix[order - 1] >= 0) return;
            input.prefix[order - 1] = slot;
            ++input.picked;
        }
    }
    if (!count || (!has_substitute && !has_maha)) return;
    input.equip_preview = !has_substitute && has_maha;
    for (slot = 0; slot < input.picked; ++slot) if (input.prefix[slot] < 0) return;
    input.card_count = gCard_nCount;
    input.caps[0] = Tables_StatCap(0); input.caps[1] = Tables_StatCap(1);
    for (slot = 0; slot < 20; ++slot) input.terrain[slot] = Duel_GetTerrainBoost(slot);
    input.substitutes_enabled = (int)MonsterEffects_FusionSubstituteEnabledMask();
    input.generation = preview_generation;
    visible = 1;
    if (cache_valid && !memcmp(&input, &input_cache, sizeof(input))) return;
    input_cache = input; cache_valid = 1;
    terminal_cache_count = 0;
    MonsterFusionCore_SetCaps(input.caps[0], input.caps[1]);
    {
        FusionLine none, ahead, native_best;
        MonsterFusionCore_Plan(&rules, input.hand, 0, 0, 0, &none, &native_best);
        native_preview_rows = native_best.count && input.picked >= 2 ? 2 : 1;
        if (input.equip_preview) {
            FusionCard equipment_hand[FUSION_HAND];
            memcpy(equipment_hand, input.hand, sizeof(equipment_hand));
            for (slot = 0; slot < FUSION_HAND; ++slot)
                if (equipment_hand[slot].id != 493 && equipment_hand[slot].type != CARD_TYPE_EQUIP)
                    equipment_hand[slot] = (FusionCard){0};
            MonsterFusionCore_Plan(&rules, equipment_hand, 0, 0, 0, &none, &target);
            if (!target.count || target.card.id != 493) { visible = 0; cache_valid = 0; return; }
        }
        else MonsterFusion_PlanTerminal(&rules, preview_terminal, input.hand, 0, 0, 0, &none, &target);
        MonsterFusion_Plan(&rules, preview_terminal, input.hand, input.prefix,
            input.picked, 0, &current, &ahead);
    }
    status = input.equip_preview ? MonsterFusionCore_Toward(&rules, input.hand,
        input.prefix, input.picked, target.card, &route) :
        MonsterFusion_TowardTerminal(&rules, preview_terminal, input.hand,
        input.prefix, input.picked, target.card, &route);
    preview_name(target.card.id, target_name);
    preview_name(current.card.id, current_name);
}

unsigned MonsterEffects_FusionPreviewSignature(void)
{
    unsigned hash = 2166136261u;
    const unsigned char *bytes;
    size_t i;
    int x, y, w, h;
    preview_update();
    if (!visible) return 0;
    bytes = (const unsigned char *)&input_cache;
    for (i = 0; i < sizeof(input_cache); ++i) hash = (hash ^ bytes[i]) * 16777619u;
    for (i = 0; i < FUSION_HAND; ++i) {
        hash = (hash ^ (unsigned)card_x[i]) * 16777619u;
        hash = (hash ^ (unsigned)card_y[i]) * 16777619u;
    }
    FusionHelper_GetViewport(&x, &y, &w, &h);
    return hash ^ (unsigned)x ^ (unsigned)y * 31u ^ (unsigned)w * 97u ^
        (unsigned)h * 101u ^ (unsigned)Platform_Widescreen();
}

static void preview_describe(char *out, size_t size, const char *label,
    const char *name, FusionCard card)
{
    if (card.type >= 20) snprintf(out, size, "%s%s  Spell / trap", label, name);
    else snprintf(out, size, "%s%s  ATK %d  DEF %d", label, name,
        MonsterFusionCore_Attack(card), MonsterFusionCore_Defense(card));
}

/* Fit UTF-8 labels without truncating a character in the middle. */
static void preview_fit(const MemoriesModHost *host, char *text, int width, int scale)
{
    size_t length = strlen(text);
    while (length && host->text_width(host, text, scale) > width) {
        --length;
        while (length && ((unsigned char)text[length] & 0xC0) == 0x80) --length;
        text[length] = 0;
    }
}

void MonsterEffects_DrawFusionPreview(void)
{
    const MemoriesModHost *host = MonsterEffects_Host();
    int vx, vy, vw, vh, width, height, scale, band, rows, i, pad, logical_width;
    int margin, gap, native_font, native_height, badge_scale, card_top, card_left;
    char lines[2][512];
    const char *label = "Substitute: ";
    const char *marker = "S";
    unsigned colour = 0xd6b4f5u;
    preview_update();
    if (!visible || !host || !host->overlay_size || !host->draw_text ||
        !host->fill || !host->text_width) return;
    host->overlay_size(host, &width, &height, &scale);
    FusionHelper_GetViewport(&vx, &vy, &vw, &vh);
    if (vw <= 0 || vh <= 0 || width <= 0 || height <= 0) return;
    logical_width = Platform_Widescreen() ? 426 : 320;
    margin = vh / 240 > 1 ? vh / 240 : 1;
    gap = vh * 24 / 240 - 2 * margin;
    native_font = vh / 42 < 8 ? 8 : vh / 42 > 40 ? 40 : vh / 42;
    if (native_font > gap * 4 / (native_preview_rows * 5 + 2))
        native_font = gap * 4 / (native_preview_rows * 5 + 2);
    if (native_font < 8) native_font = 8;
    native_height = native_preview_rows * (native_font + native_font / 4) + native_font / 2;
    rows = 1;
    /* Host menu text is 13 pixels per scale unit, not the stock helper's
     * pixel-sized font. Match that font instead of scaling to a 24-line band. */
    /* Round upward: at 1435 lines, 34/13 rounded down made the special row
     * noticeably smaller than the stock helper. Never use its menu UI scale. */
    scale = (native_font + 12) / 13;
    if (scale < 1) scale = 1;
    if (scale > 3) scale = 3;
    /* Match the stock badge font independently of the header. Halving the
     * header scale made B1/G1 almost invisible at the user's window size. */
    badge_scale = vh / 60;
    if (badge_scale < 8) badge_scale = 8;
    if (badge_scale > 24) badge_scale = 24;
    badge_scale = (badge_scale + 12) / 13;
    pad = 2 * scale;
    band = 17 * scale;
    card_top = vy;
    card_left = vx;
    /* Align with the original helper's FIELD-left margin, directly beneath
     * its actual one/two-row box rather than a whole 24-line reserved band. */
    vy += margin + (gap - native_height) / 2 + native_height + margin;
    width = vx + vw - margin;
    vx += vw / 2 + (13 - 160) * vw / logical_width;
    width -= vx;
    if (target.count) {
        const FusionLine *shown = route.count ? &route : &target;
        int last = 0;
        for (i = shown->count - 1; i >= 0; --i)
            if (input_cache.hand[shown->slots[i]].type < CARD_TYPE_MAGIC) {
                last = input_cache.hand[shown->slots[i]].id;
                break;
            }
        label = input_cache.equip_preview ? "Maha Vailo: " : MonsterEffects_FusionSubstituteLabel(last);
        marker = input_cache.equip_preview ? "M" : MonsterEffects_FusionSubstituteMarker(last);
    }
    if (target.count) preview_describe(lines[0], sizeof(lines[0]), label, target_name, target.card);
    else snprintf(lines[0], sizeof(lines[0]), "Substitute: no fusion available");
    if (input_cache.picked >= 2) {
        colour = status == 2 ? 0x8fd6a0u : 0xe8867cu;
    } else if (input_cache.picked && !status) colour = 0xe8867cu;
    while (scale > 1 && host->text_width(host, lines[0], scale) > width - 2 * pad) {
        --scale;
        pad = 2 * scale;
        band = 17 * scale;
    }
    if (target.count && host->text_width(host, lines[0], scale) > width - 2 * pad) {
        char short_name[256];
        size_t length;
        memcpy(short_name, target_name, sizeof(short_name));
        length = strlen(short_name);
        /* Preserve ATK/DEF at the right when a long translated name needs
         * shortening. Reduce the name, not the useful numerical outcome. */
        while (length && host->text_width(host, lines[0], scale) > width - 2 * pad) {
            --length;
            while (length && ((unsigned char)short_name[length] & 0xC0) == 0x80) --length;
            short_name[length] = 0;
            preview_describe(lines[0], sizeof(lines[0]), label, short_name, target.card);
        }
    }
    preview_fit(host, lines[0], width - 2 * pad, scale);
    host->fill(host, vx, vy, host->text_width(host, lines[0], scale) + 2 * pad,
        band, 0x0b0f18u, 180);
    for (i = 0; i < rows; ++i) {
        preview_fit(host, lines[i], width - 2 * pad, scale);
        host->draw_text(host, vx + pad, vy + band * (2 * i + 1) / (2 * rows),
            lines[i], i ? 0xc4ccd2u : colour, scale);
    }
    if (status == 1) for (i = input_cache.picked; i < route.count; ++i) {
        char number[8];
        int slot = route.slots[i], size = 18 * badge_scale;
        int bx, by;
        bx = card_left + vw / 2 + (card_x[slot] + 47 - 3 - 160) * vw / logical_width - size;
        by = card_top + (card_y[slot] + 20) * vh / 240;
        snprintf(number, sizeof(number), "%s%d", marker, i + 1);
        host->fill(host, bx, by, size, size, 0x0b0f18u, 190);
        host->draw_text(host, bx + (size - host->text_width(host, number, badge_scale)) / 2,
            by + size / 2, number, 0xf2f6f8u, badge_scale);
    }
}
