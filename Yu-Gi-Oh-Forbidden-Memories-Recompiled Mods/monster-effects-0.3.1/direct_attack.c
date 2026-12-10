#include "monster-effects.h"
#include "direct_attack_api.h"
#include "game/duel_scene_state.h"
#include "game/duel_scene_field_actions.h"
#include "game/duel_side_state.h"
#include "game/duel_selection_layout.h"
#include "game/duel_cursor_status.h"
#include "game/func_8001D5B4.h"
#include "game/duel_card_can_act_this_turn.h"
#include "game/duel_card_record_lifecycle.h"
#include "game/duel_field_display_objects.h"
#include "game/display_object_work_slots.h"
#include "game/display_object_helpers.h"
#include "game/duel_action_lock.h"
#include "game/duel_check_quit_input.h"
#include "game/duel_calc_guardian_star_matchup.h"
#include "game/input.h"
#include "game/sound.h"
#include "game/ai.h"
#define DUEL_PACKAGE_STAGE_RAW_ARENAS
#include "game/duel_load_package_stage.h"
#include <string.h>

extern u8 D_8009B174;
extern u8 D_800EAE88[];
static s32 (*original_ai_run)(void);

int MonsterEffects_DirectAttackEnabled(int id)
{
    const MemoriesModHost *host = MonsterEffects_Host();
    const char *key = id==387 ? "mystic_lamp" : id==397 ? "leghul" :
                      id==398 ? "ooguchi" : id==422 ? "jinzo_7" :
                      id==488 ? "rainbow_flower" : id==635 ? "queens_double" : 0;
    return key && host && (!host->applied || host->applied(host)) && MonsterEffects_Enabled(key);
}

static int grid_slot(int side, int row, int column)
{
    int slot;
    if (side<0 || side>1 || row<0 || row>3 || column<0 || column>4) return -1;
    slot=D_800907D8[side*20+row*5+column];
    return slot>=0 && slot<DUEL_CARD_RECORD_COUNT ? slot : -1;
}

int MonsterEffects_CanAttackEmpty(int attacker, int target)
{
    DuelCardRecord *card;
    int side=D_8009B1D5;
    if (side<0 || side>1 || !MonsterEffects_IsMonsterSlot(attacker) ||
        !MonsterEffects_IsMonsterSlot(target) || attacker/15!=side || target/15==side ||
        (D_801A7AD8[target].flags & DUEL_CARD_FLAG_OCCUPIED) ||
        D_800E9FF0[side].swords_turns_remaining || (D_8009B16C & 0x1000)) return 0;
    card=&D_801A7AD8[attacker];
    return card->object && DuelCard_CanActThisTurn(card) &&
           !(card->flags & DUEL_CARD_FLAG_DEFENSE_POSITION) &&
           MonsterEffects_DirectAttackEnabled(card->card_id);
}

int MonsterEffects_TryDirectAttackSelection(void)
{
    DuelSelectionSide *side;
    DuelSelectionRecord *source_cursor, *target_cursor;
    DuelCardRecord *card;
    DisplayObject *object;
    int attacker, target, step=D_8009B174&15, i;
    if ((gDuel_wSceneStateFlags & DUEL_SCENE_PHASE_MASK)!=5 ||
        !(gDuel_wSceneStateFlags & DUEL_SCENE_FLAG_INITIALIZED) ||
        D_8009B1D5>1 || (step!=5 && step!=6) || (D_8009B174&0x40)) return 0;
    side=&((DuelSelectionSide *)D_800E9F10)[D_8009B1D5];
    source_cursor=&side->records[2]; target_cursor=&side->records[3];
    if (source_cursor->row!=2) return 0;
    attacker=grid_slot(D_8009B1D5,2,source_cursor->col);
    if (step==5) {
        if (!(D_8009B174&0x80) || D_8009B1D7!=1) return 0;
        target=grid_slot(D_8009B1D5,1,D_8009B1D6);
    } else {
        if (target_cursor->row!=1 || !(gInput_wPad1Pressed&0xC0) ||
            (gInput_wPad1Pressed&0x20)) return 0;
        target=grid_slot(D_8009B1D5,1,target_cursor->col);
    }
    if (!MonsterEffects_CanAttackEmpty(attacker,target)) return 0;
    /* Native cursor movement/readiness still runs exactly once. Returning 1
     * consumes only this special selection, not other field actions. */
    if (step==5 ? func_8001D5B4((DuelFieldCursor *)target_cursor) :
                  func_80024060((DuelCursorStatus *)target_cursor)) return 1;
    target=grid_slot(D_8009B1D5,1,target_cursor->col);
    if (target_cursor->row!=1 || !MonsterEffects_CanAttackEmpty(attacker,target)) return 1;
    card=&D_801A7AD8[attacker];
    object=(DisplayObject *)func_80017F04(card,card->attack,card->defense);
    if (!object) return 1;
    /* Same commit as the native empty-board branch: only the chosen source
     * is deactivated for battle. No enemy/hand/deck record is disguised. */
    for (i=0;i<7;++i) D_800E9EF0[i]=0;
    D_8009B178=card->flags; D_8009B170=(u16)card->stat_modifier;
    gDuel_awSavedDefenseModifier[0]=card->defense_modifier;
    DisplayObject_SetDepthOffset(object,-10); D_800E9EF0[0]=object;
    D_8009B229=step==6 && (gInput_wPad1Pressed&0x80) ? 1 : 0;
    SD_SEPlayFull(7);
    if (MonsterEffects_Host()->log)
        MonsterEffects_Host()->log(MonsterEffects_Host(),"direct attack card=%d source=%d empty=%d side=%d",card->card_id,attacker,target,D_8009B1D5);
    DuelCard_DeactivateRecord(card); gDuel_wSceneStateFlags=9;
    return 1;
}

static int battle_damage(int attacker, int target)
{
    AiActiveCard *a, *e;
    int damage;
    if (attacker<1 || attacker>5) return 0;
    a=&gDuel_aActiveCards[attacker];
    if (target<56 || target>60) return 0;
    e=&gDuel_aActiveCards[target];
    if (!e->card_id) return a->attack;
    /* Do not inspect hidden stats to judge whether a direct attack is better. */
    if (e->flags&(DUEL_CARD_FLAG_FACE_DOWN|DUEL_CARD_FLAG_DEFENSE_POSITION)) return 0;
    damage=a->attack+Duel_CalcGuardianStarMatchup(a->guardian_star,e->guardian_star)-e->attack;
    return damage>0 ? damage : 0;
}

static s32 direct_ai_run(void)
{
    const MemoriesModHost *host=MonsterEffects_Host();
    const MonsterDirectPlannerApi *planner;
    int result=original_ai_run(), i, empty=-1, chosen=0, damage=0;
    if (!result || (result!=2 && result!=3) || gAiScript_State.script_base!=D_801A9800 ||
        D_8009B1D5>1 || D_800E9FF0[D_8009B1D5].swords_turns_remaining ||
        (D_8009B16C&0x1000)) return result;
    /* Hard Mode owns its richer attack search; absence/disabled planner uses
     * this conservative retail supplement regardless of loading order. */
    planner=host && host->find ? host->find(host,MONSTER_DIRECT_PLANNER_SERVICE) : 0;
    if (planner && planner->version==1 && planner->size>=sizeof(*planner) &&
        planner->active && planner->active()) return result;
    for (i=56;i<=60;++i) if (!gDuel_aActiveCards[i].card_id) {empty=i;break;}
    if (empty<0) return result;
    for (i=1;i<=5;++i) {
        AiActiveCard *a=&gDuel_aActiveCards[i];
        if (!(a->flags&DUEL_CARD_FLAG_USED_THIS_TURN) &&
            MonsterEffects_DirectAttackEnabled(a->card_id) && a->attack>damage) {
            damage=a->attack; chosen=i;
        }
    }
    if (!chosen || (result==2 && damage<=battle_damage(D_800EAE88[9],D_800EAE88[10]))) return result;
    memset(D_800EAE88,0,12); D_800EAE88[9]=(u8)chosen; D_800EAE88[10]=(u8)empty;
    if (host && host->log) host->log(host,"native AI direct attack card=%d target=%d damage=%d",gDuel_aActiveCards[chosen].card_id,empty,damage);
    return 2;
}

int MonsterEffects_InstallDirectAttacks(const MemoriesModHost *host)
{
    static const MonsterDirectAttackApi api={1,sizeof(MonsterDirectAttackApi),MonsterEffects_DirectAttackEnabled};
    return host && host->provide && host->hook &&
        host->provide(host,MONSTER_DIRECT_ATTACK_NAME,(void *)&api) &&
        host->hook(host,(void *)AiScript_Run,(void *)direct_ai_run,(void **)&original_ai_run) && original_ai_run;
}
