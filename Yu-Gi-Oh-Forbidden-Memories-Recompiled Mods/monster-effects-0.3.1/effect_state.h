#ifndef MONSTER_EFFECT_STATE_H
#define MONSTER_EFFECT_STATE_H

/* One pointer-free buffer per mod is supported by the host. Keep the former
 * LP queue layout as the first member, and version the combined state. */
#define LIFE_DAMAGE_QUEUE_SIZE 64
typedef struct { int source_card, source_record, target_side, amount; } LifeDamageEntry;
typedef struct {
    LifeDamageEntry entries[LIFE_DAMAGE_QUEUE_SIZE];
    int count, stage, request_index, config, saved, shown, borrowed;
    union { int pause; unsigned saved_color; } phase_data;
} MonsterLifeDamageState;
typedef struct {
    int initialized, side, turns[2];
    int used_card[80];
} MonsterTurnUseState;
typedef struct {
    int resolved, attacker, defender, attacker_card, defender_card;
    int attacker_deck, defender_deck, result, attack_slot, attack_value;
    int display_borrowed, display_attack, display_bonus;
} MonsterDamageCalculationState;

#define MONSTER_DELAYED_DESTROY_COUNT 30
typedef struct {
    int source_card, target_deck, target_card, remaining, count_side;
    int start_side, start_turns[2];
} MonsterDelayedDestroyEntry;
typedef struct {
    MonsterDelayedDestroyEntry entries[MONSTER_DELAYED_DESTROY_COUNT];
    int end_seen, end_side, end_turns[2];
} MonsterDelayedDestroyState;
typedef struct {
    int initialized, side, turns[2];
    int attack_card[80], attacks[80];
    int battle_seen;
    int weather_granted[2], weather_turn[2];
} MonsterAttackRulesState;

typedef struct {
    int card[80], attack[80], defense[80];
    int tracking, slot, key, source_card, before_attack, before_defense;
} MonsterEquipRemovalState;
typedef struct { int card, turn, side, loaned; } MonsterAttackLockEntry;
typedef struct { int card, turn, side, stage; } MonsterTimedBaseStatsEntry;

typedef struct {
    MonsterLifeDamageState life;
    MonsterTurnUseState turn_uses;
    MonsterDamageCalculationState calculation;
    MonsterDelayedDestroyState delayed;
    int field_deck[80];
    MonsterAttackRulesState attacks;
    MonsterEquipRemovalState equipment;
    MonsterAttackLockEntry attack_locks[80];
    MonsterTimedBaseStatsEntry timed_base[80];
    int control_alias[30];
} MonsterEffectsState;
extern MonsterEffectsState gMonsterEffectsState;

#endif
