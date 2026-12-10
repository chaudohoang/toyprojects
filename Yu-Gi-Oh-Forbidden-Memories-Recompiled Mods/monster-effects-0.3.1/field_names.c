#define D_8009B178_AS_SIDE_ARRAY
#include "monster-effects.h"
#include "game/duel_scene_state.h"
#include "game/duel_card_staging.h"
#include "game/duel_side_state.h"
#include "game/duel_scene_field_actions.h"
#include "game/display_object_work_slots.h"
#include "game/duel_trap_resolution.h"
#include "pc/cards/cards.h"

extern u8 D_8009B174;

static int battle_member(int slot)
{
    int i;
    if ((gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK) != 9 ||
        !MonsterEffects_IsMonsterSlot(slot)) return -1;
    for (i = 0; i < 2; ++i)
        if (D_800E9EF0[i] && D_800E9EF0[i]->field_6A == slot) return i;
    return -1;
}

int MonsterEffects_IsFieldSlotPresent(int slot)
{
    DuelCardRecord *card;
    int member, step;
    if (slot < 0 || slot >= DUEL_CARD_RECORD_COUNT || slot % 15 < 5) return 0;
    card = &D_801A7AD8[slot];
    if (card->card_id <= 0 || !card->data) return 0;
    if (card->flags & DUEL_CARD_FLAG_OCCUPIED) return 1;
    /* Confirming a hand play deactivates its field material before phase 7.
     * Phase 4/substep 6 closes the cursor with the physical card still in
     * the placement queue. Equip/fusion animation does not send it to GY. */
    int phase=gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK;
    if ((phase==4 && (D_8009B174&15)==6) ||
        (phase==7 && (D_8009B174&15)<=4)) {
        DisplayObject *queued=D_800E9EF0[0];
        int key=MonsterEffects_FieldPhysicalKey(card);
        if (queued && queued->field_6A==slot && key>=0 &&
            (queued->field_6B==key || (key>=40 && queued->field_6B==key%40))) return 1;
    }
    member = battle_member(slot);
    if (member < 0) return 0;
    step = D_8009B174 & 15;
    /* After destruction the losing display is released but the old ID/data
     * may still be in the temporarily deactivated field record. */
    return step < 10 || D_800E9EF0[member + 2] != 0;
}

int MonsterEffects_IsFaceUpFieldSlot(int slot)
{
    int member;
    if (!MonsterEffects_IsFieldSlotPresent(slot)) return 0;
    member = battle_member(slot);
    if (member >= 0) {
        /* State 3 follows the native reveal. An attack trap never reveals
         * the original defender. Saved flags cover the earlier stages. */
        if ((D_8009B174 & 15) >= 3 && (member == 0 || !D_8009B22A)) return 1;
        return !(D_8009B178[member] & DUEL_CARD_FLAG_FACE_DOWN);
    }
    return !(D_801A7AD8[slot].flags & DUEL_CARD_FLAG_FACE_DOWN);
}

static unsigned next_character(const unsigned char **text)
{
    const unsigned char *p = *text;
    unsigned c = *p++;
    if (c >= 0xC2 && c < 0xE0 && p[0] && (p[0] & 0xC0) == 0x80) {
        c = (c & 31) << 6 | (*p++ & 63);
    } else if (c >= 0xE0 && c < 0xF0 && p[0] && p[1] &&
               (p[0] & 0xC0) == 0x80 && (p[1] & 0xC0) == 0x80) {
        c = (c & 15) << 12 | (p[0] & 63) << 6 | (p[1] & 63); p += 2;
    }
    *text = p;
    if (c >= 0xFF01 && c <= 0xFF5E) c -= 0xFEE0;
    if (c == 0x3000) c = ' ';
    if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return c;
}

int MonsterEffects_CardNameContains(int id, const char *pattern)
{
    char utf8[256], folded[256];
    const unsigned char *p;
    int n = 0, i;
    if (!pattern || !pattern[0] || !Cards_NameUtf8(id, utf8, sizeof(utf8))) return 0;
    p = (const unsigned char *)utf8;
    while (*p && n < (int)sizeof(folded) - 1) {
        unsigned c = next_character(&p);
        folded[n++] = c < 128 ? (char)c : '?';
    }
    folded[n] = 0;
    for (i = 0; i < n; ++i) {
        int j = 0;
        while (pattern[j] && i + j < n) {
            unsigned c = (unsigned char)pattern[j];
            if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
            if ((unsigned char)folded[i + j] != c) break;
            ++j;
        }
        if (!pattern[j]) return 1;
    }
    return 0;
}
