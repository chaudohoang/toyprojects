/* Adapted from the MIT-licensed pc/cards/fusion.c. Evaluate each complete
 * physical queue: its last MONSTER may substitute, then ordinary equipment
 * follows. Re-evaluation prevents wildcard results leaking into later monsters.
 * At most five physical cards: exhaustive advice stays strictly bounded. */
#include "fusion_preview.h"
#include "fusion_core.h"
#include <string.h>

static int preview_better(const FusionLine *a, const FusionLine *b, int defense)
{
    int av, bv;
    if (!b->count) return 1;
    av = defense ? MonsterFusionCore_Defense(a->card) : MonsterFusionCore_Attack(a->card);
    bv = defense ? MonsterFusionCore_Defense(b->card) : MonsterFusionCore_Attack(b->card);
    if (av != bv) return av > bv;
    if (a->count != b->count) return a->count < b->count;
    av = defense ? MonsterFusionCore_Attack(a->card) : MonsterFusionCore_Defense(a->card);
    bv = defense ? MonsterFusionCore_Attack(b->card) : MonsterFusionCore_Defense(b->card);
    return av > bv;
}

/* Shared whole-queue evaluator for selected results, advice and completion.
 * Used slots are physical identities; no hand records or RNG are modified. */
static int preview_evaluate(const FusionRules *rules, MonsterFusionTerminalRule terminal,
    const FusionCard *hand, const int *order, int count, FusionLine *line,
    unsigned *used, int *fused, int *special)
{
    int i, last_monster = -1;
    memset(line, 0, sizeof(*line));
    *used = 0; *fused = 0; *special = 0;
    if (count < 0 || count > FUSION_HAND || (count && !order)) return 0;
    for (i = 0; i < count; ++i) {
        int slot = order[i];
        if (slot < 0 || slot >= FUSION_HAND || (*used & (1u << slot)) || !hand[slot].id)
            return 0;
        *used |= 1u << slot;
        if (hand[slot].type < 20) last_monster = i;
    }
    for (i = 0; i < count; ++i) {
        int slot = order[i], result = 0;
        line->slots[line->count++] = slot;
        if (!i) { line->card = hand[slot]; continue; }
        if (i == last_monster && terminal)
            result = terminal(hand, order, count, line->card.id, hand[slot].id);
        if (result) {
            line->card = rules->card(result);
            *fused = line->card.id != 0;
            *special = *fused;
        } else *fused = MonsterFusionCore_Step(rules, line->card, hand[slot], &line->card);
        if (!*fused) line->failed |= 1 << i;
    }
    return 1;
}

static int preview_same(FusionCard a, FusionCard b)
{
    return a.id == b.id && MonsterFusionCore_Attack(a) == MonsterFusionCore_Attack(b) &&
        MonsterFusionCore_Defense(a) == MonsterFusionCore_Defense(b);
}

static void preview_search(const FusionRules *rules, MonsterFusionTerminalRule terminal,
    const FusionCard *hand, int *order, int count, unsigned used, int defense,
    int terminal_only, const FusionCard *target, FusionLine *best)
{
    int slot;
    if (count == FUSION_HAND) return;
    if (target && best->count && count + 1 >= best->count) return;
    for (slot = 0; slot < FUSION_HAND; ++slot) {
        FusionLine line;
        unsigned line_used;
        int fused, special;
        if ((used & (1u << slot)) || !hand[slot].id) continue;
        order[count] = slot;
        if (!preview_evaluate(rules, terminal, hand, order, count + 1,
                              &line, &line_used, &fused, &special)) continue;
        if (line.count >= 2 && fused && line.card.type < 20 && (!terminal_only || special)) {
            if (target) {
                if (!line.failed && preview_same(line.card, *target) &&
                    (!best->count || line.count < best->count)) *best = line;
            } else if (preview_better(&line, best, defense)) *best = line;
        }
        /* Never recurse from the resulting card. A later physical monster
         * changes wildcard eligibility of earlier ones in this queue. */
        preview_search(rules, terminal, hand, order, count + 1, line_used,
                       defense, terminal_only, target, best);
    }
}

static void preview_plan(const FusionRules *rules, MonsterFusionTerminalRule terminal,
    const FusionCard hand[FUSION_HAND], const int *prefix, int count,
    int defense, int terminal_only, FusionLine *selected, FusionLine *best)
{
    int order[FUSION_HAND], fused, special, i;
    unsigned used;
    memset(best, 0, sizeof(*best));
    if (!preview_evaluate(rules, terminal, hand, prefix, count, selected, &used, &fused, &special)) {
        memset(selected, 0, sizeof(*selected));
        return;
    }
    if (count >= 2 && fused && selected->card.type < 20 && (!terminal_only || special)) *best = *selected;
    for (i = 0; i < count; ++i) order[i] = prefix[i];
    preview_search(rules, terminal, hand, order, count, used, defense, terminal_only, 0, best);
}

void MonsterFusion_Plan(const FusionRules *rules, MonsterFusionTerminalRule terminal,
    const FusionCard hand[FUSION_HAND], const int *prefix, int count,
    int defense, FusionLine *selected, FusionLine *best)
{ preview_plan(rules, terminal, hand, prefix, count, defense, 0, selected, best); }

void MonsterFusion_PlanTerminal(const FusionRules *rules, MonsterFusionTerminalRule terminal,
    const FusionCard hand[FUSION_HAND], const int *prefix, int count,
    int defense, FusionLine *selected, FusionLine *best)
{ preview_plan(rules, terminal, hand, prefix, count, defense, 1, selected, best); }

static int preview_toward_plan(const FusionRules *rules, MonsterFusionTerminalRule terminal,
    const FusionCard hand[FUSION_HAND], const int *prefix, int count,
    FusionCard target, int terminal_only, FusionLine *route)
{
    FusionLine line;
    int order[FUSION_HAND], fused, special, i;
    unsigned used;
    memset(route, 0, sizeof(*route));
    if (!target.id || !preview_evaluate(rules, terminal, hand, prefix, count,
                                       &line, &used, &fused, &special)) return 0;
    if (!line.failed && count >= 2 && fused && preview_same(line.card, target) &&
        (!terminal_only || special)) { *route = line; return 2; }
    for (i = 0; i < count; ++i) order[i] = prefix[i];
    preview_search(rules, terminal, hand, order, count, used, 0, terminal_only, &target, route);
    return route->count ? 1 : 0;
}

int MonsterFusion_Toward(const FusionRules *rules, MonsterFusionTerminalRule terminal,
    const FusionCard hand[FUSION_HAND], const int *prefix, int count,
    FusionCard target, FusionLine *route)
{ return preview_toward_plan(rules, terminal, hand, prefix, count, target, 0, route); }

int MonsterFusion_TowardTerminal(const FusionRules *rules, MonsterFusionTerminalRule terminal,
    const FusionCard hand[FUSION_HAND], const int *prefix, int count,
    FusionCard target, FusionLine *route)
{ return preview_toward_plan(rules, terminal, hand, prefix, count, target, 1, route); }
