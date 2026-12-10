#include "monster-effects.h"
#include "game/card_constants.h"
#include "game/func_80016784.h"
#include "game/display_object_packet_submit.h"

#define STAT_COLOR_GREEN 0x0000FF00u
#define STAT_COLOR_RED   0x000000FFu
#define SPRITE_RAW_TEXTURE_ATTRIBUTE 0x40u

static void (*original_card_frame_draw)(DisplayObject *, s32, s32, s32);
static void (*original_submit_packet)(SpritePrim *, u8 *, s32, s32, u8 *);
static int stat_digits_active;
static int stat_digit_index;
static u32 attack_color;
static u32 defense_color;
static int logged_modified_card;
static int logged_colored_digit;

static u32 monster_effects_stat_color_for_card(DuelCardRecord *card,
                                                int defense)
{
    unsigned printed;
    int base;
    int current;
    if (!card || !(card->flags & DUEL_CARD_FLAG_OCCUPIED) ||
        card->card_id <= 0 || MonsterEffects_CardType(card) >= CARD_TYPE_MAGIC)
        return 0;
    printed = (unsigned)gDuel_adwCardStats[card->card_id - 1];
    base = defense ?
        (int)((printed >> CARD_STAT_DEFENSE_SHIFT) & CARD_STAT_VALUE_MASK) *
            CARD_STAT_SCALE :
        (int)(printed & CARD_STAT_VALUE_MASK) * CARD_STAT_SCALE;
    current = MonsterEffects_ProjectedHandStats(card);
    current = defense ? (u16)(current >> 16) : (u16)current;
    return current > base ? STAT_COLOR_GREEN :
           current < base ? STAT_COLOR_RED : 0;
}

/* Defense-position field cards are rendered through an alternate caller that
 * can bypass the func_80016784 hook. The digit sprite still carries the
 * original, unrotated card-local coordinates, so associate it with the live
 * field object and derive whether it is the ATK or DEF row. */
static u32 monster_effects_field_digit_color(SpritePrim *sprite)
{
    int i;
    if (!sprite || sprite->tpage != 0x1E || sprite->uv.b.hi != 0x58 ||
        sprite->extent.wh.w.word != 8 || sprite->extent.wh.h != 8)
        return 0;
    for (i = 0; i < DUEL_CARD_RECORD_COUNT; ++i) {
        DuelCardRecord *card = &D_801A7AD8[i];
        DisplayObject *object;
        int dx, dy;
        if (!(card->flags & DUEL_CARD_FLAG_OCCUPIED) || !card->object)
            continue;
        object = (DisplayObject *)card->object;
        dx = sprite->xy.h.x - object->field_30.h.field_30;
        dy = sprite->xy.h.y - object->field_30.h.field_32;
        if (dx >= 0xE && dx <= 0x26 && (dx & 7) == 6 &&
            (dy == 0 || dy == 8))
            return monster_effects_stat_color_for_card(card, dy == 8);
    }
    return 0;
}

static void monster_effects_submit_packet(SpritePrim *sprite, u8 *packet,
                                          s32 ot, s32 mode, u8 *extra)
{
    u32 saved;
    u32 saved_attribute;
    u32 saved_packet_color = 0;
    u32 color = 0;
    unsigned dispatch;
    int projected_color = 0;
    /* DisplayObject_SubmitPacket has a second caller ABI where its first
     * argument is a raw attribute word. Only the card-frame wrapper below
     * guarantees the SpritePrim ABI, so never dereference it outside that
     * tightly scoped call. */
    dispatch = (u32)mode >> 16;
    if (!stat_digits_active && (dispatch == 4 || dispatch == 5)) {
        original_submit_packet(sprite, packet, ot, mode, extra);
        return;
    }
    if (!sprite) {
        original_submit_packet(sprite, packet, ot, mode, extra);
        return;
    }
    saved = sprite->rgb;
    saved_attribute = sprite->attribute;
    if (stat_digits_active && stat_digit_index < 8 && sprite->tpage == 0x1E &&
        sprite->uv.b.hi == 0x58) {
        color = (stat_digit_index++ & 1) ? defense_color : attack_color;
    } else if (!stat_digits_active && MonsterEffects_Enabled("colored_stats")) {
        color = monster_effects_field_digit_color(sprite);
    }
    if (color) {
        sprite->rgb = (saved & 0xFF000000u) | color;
        sprite->attribute = saved_attribute & ~SPRITE_RAW_TEXTURE_ATTRIBUTE;
        /* Defense-position cards enable the projected-quad path. That path
         * takes RGB from the already prepared POLY_FT4 packet rather than
         * from SpritePrim, so tint both inputs. The packet starts with its
         * tag word; r0/g0/b0/code are the following word. */
        if (packet && dispatch != 0 && dispatch != 1 && dispatch != 2 &&
            dispatch != 3 && dispatch != 4 && dispatch != 5) {
            u32 *packet_color = (u32 *)(packet + 4);
            saved_packet_color = *packet_color;
            *packet_color = (saved_packet_color & 0xFF000000u) | color;
            projected_color = 1;
        }
        if (!logged_colored_digit) {
            const MemoriesModHost *host = MonsterEffects_Host();
            if (host && host->log)
                host->log(host, "colored stat digit packet detected");
            logged_colored_digit = 1;
        }
    }
    original_submit_packet(sprite, packet, ot, mode, extra);
    if (projected_color)
        *(u32 *)(packet + 4) = saved_packet_color;
    sprite->rgb = saved;
    sprite->attribute = saved_attribute;
}

static void monster_effects_card_frame_draw(DisplayObject *object, s32 arg1,
                                            s32 arg2, s32 arg3)
{
    stat_digits_active = 0;
    attack_color = 0;
    defense_color = 0;
    if (object && MonsterEffects_Enabled("colored_stats") &&
        object->field_6A < DUEL_CARD_RECORD_COUNT) {
        DuelCardRecord *card = &D_801A7AD8[object->field_6A];
        if ((card->flags & DUEL_CARD_FLAG_OCCUPIED) && card->card_id > 0 &&
            MonsterEffects_CardType(card) < CARD_TYPE_MAGIC) {
            unsigned printed = (unsigned)gDuel_adwCardStats[card->card_id - 1];
            int base_attack = (printed & CARD_STAT_VALUE_MASK) * CARD_STAT_SCALE;
            int base_defense = ((printed >> CARD_STAT_DEFENSE_SHIFT) &
                                CARD_STAT_VALUE_MASK) * CARD_STAT_SCALE;
            int current = MonsterEffects_ProjectedHandStats(card);
            int current_attack = (u16)current;
            int current_defense = (u16)(current >> 16);
            attack_color = current_attack > base_attack ? STAT_COLOR_GREEN :
                           current_attack < base_attack ? STAT_COLOR_RED : 0;
            defense_color = current_defense > base_defense ? STAT_COLOR_GREEN :
                            current_defense < base_defense ? STAT_COLOR_RED : 0;
            stat_digits_active = attack_color || defense_color;
            stat_digit_index = 0;
            if (stat_digits_active && !logged_modified_card) {
                const MemoriesModHost *host = MonsterEffects_Host();
                if (host && host->log)
                    host->log(host,
                              "modified stats detected for card %d: %d/%d -> %d/%d",
                              card->card_id, base_attack, base_defense,
                              current_attack, current_defense);
                logged_modified_card = 1;
            }
        }
    }
    MonsterEffects_BeginHandStatDraw(object);
    original_card_frame_draw(object, arg1, arg2, arg3);
    MonsterEffects_EndHandStatDraw();
    stat_digits_active = 0;
}

int MonsterEffects_InstallStatColorHooks(const MemoriesModHost *host)
{
    if (!host || !host->hook)
        return 0;
    logged_modified_card = 0;
    logged_colored_digit = 0;
    if (!host->hook(host, (void *)DisplayObject_SubmitPacket,
                    (void *)monster_effects_submit_packet,
                    (void **)&original_submit_packet) ||
        !original_submit_packet)
        return 0;
    if (!host->hook(host, (void *)func_80016784,
                    (void *)monster_effects_card_frame_draw,
                    (void **)&original_card_frame_draw) ||
        !original_card_frame_draw)
        return 0;
    return 1;
}
