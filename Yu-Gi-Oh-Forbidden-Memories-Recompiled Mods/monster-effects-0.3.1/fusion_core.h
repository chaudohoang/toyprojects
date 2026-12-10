#ifndef MONSTER_EFFECTS_FUSION_CORE_H
#define MONSTER_EFFECTS_FUSION_CORE_H
#include "pc/cards/fusion.h"
int MonsterFusionCore_Step(const FusionRules *, FusionCard first, FusionCard second, FusionCard *out);
int MonsterFusionCore_Attack(FusionCard card);
int MonsterFusionCore_Defense(FusionCard card);
/* The caps MonsterFusionCore_Attack and MonsterFusionCore_Defense clamp to (9999 each until set):
 * the duel's, which a mod's "limits" may move (tables.h). */
void MonsterFusionCore_SetCaps(int attack, int defense);
/* Invalid/duplicate picks fail closed. Best ends in a successful combination;
 * ties consume fewer cards, then use the other stat, then leftmost order. */
void MonsterFusionCore_Plan(const FusionRules *, const FusionCard hand[FUSION_HAND],
                 const int *prefix, int count, int defense, FusionLine *selected, FusionLine *best);
/* Whether the picks so far head cleanly (no failed step) for `target`, as
 * MonsterFusionCore_Plan's best: 2 when they make it now, 1 when more picks can (the
 * shortest such line in *route), 0 when they cannot. */
int MonsterFusionCore_Toward(const FusionRules *, const FusionCard hand[FUSION_HAND],
                  const int *prefix, int count, FusionCard target, FusionLine *route);
#endif
