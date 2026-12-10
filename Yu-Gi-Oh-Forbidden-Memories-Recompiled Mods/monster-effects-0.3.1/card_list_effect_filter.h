#ifndef MONSTER_EFFECTS_CARD_LIST_EFFECT_FILTER_H
#define MONSTER_EFFECTS_CARD_LIST_EFFECT_FILTER_H
#include "pc/mods/modapi.h"
#include "game/card_list_text_boxes.h"
#include "game/display_object.h"
#include "psyq/libgte.h"
#include "psyq/libgpu.h"
#include "psyq/libgs.h"
int MonsterEffects_CardListEffectStatus(int card_id);
int MonsterEffects_FilterRowVisible(const CardList *list, int row);
void MonsterEffects_DrawFilteredList(DisplayObject *object, GsOT *ot,
                                    void (*draw)(DisplayObject *, GsOT *));
int MonsterEffects_InstallCardListFilter(const MemoriesModHost *host);
#endif
