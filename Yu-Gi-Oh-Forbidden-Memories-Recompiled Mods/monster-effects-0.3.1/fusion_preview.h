#ifndef MONSTER_EFFECTS_FUSION_PREVIEW_H
#define MONSTER_EFFECTS_FUSION_PREVIEW_H

#include "pc/cards/fusion.h"

/* A pure last-monster rule. Ordinary earlier monsters use FusionRules;
 * trailing equipment uses the resulting monster. The complete physical order
 * is available; last_id refers to the last physical monster, not equipment. */
typedef int (*MonsterFusionTerminalRule)(const FusionCard *hand,
    const int *slots, int count, int accumulated_id, int last_id);

void MonsterFusion_Plan(const FusionRules *, MonsterFusionTerminalRule,
    const FusionCard hand[FUSION_HAND], const int *prefix, int count,
    int defense, FusionLine *selected, FusionLine *best);
int MonsterFusion_Toward(const FusionRules *, MonsterFusionTerminalRule,
    const FusionCard hand[FUSION_HAND], const int *prefix, int count,
    FusionCard target, FusionLine *route);
/* Advice restricted to queues using the special rule, including equip tails. */
void MonsterFusion_PlanTerminal(const FusionRules *, MonsterFusionTerminalRule,
    const FusionCard hand[FUSION_HAND], const int *prefix, int count,
    int defense, FusionLine *selected, FusionLine *best);
int MonsterFusion_TowardTerminal(const FusionRules *, MonsterFusionTerminalRule,
    const FusionCard hand[FUSION_HAND], const int *prefix, int count,
    FusionCard target, FusionLine *route);

#endif
