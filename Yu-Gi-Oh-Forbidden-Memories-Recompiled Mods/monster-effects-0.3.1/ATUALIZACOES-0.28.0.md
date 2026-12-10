# Monster Effects 0.28.0 — v0.2.1-preview.1 / API 10

New effects for **371 Sanga of the Thunder**, **372 Kazejin** and **373 Suijin**.
Each copy can activate once per turn when it is attacked on the opponent's turn:
the attacker's ATK becomes zero only for damage calculation. The card must be
**face-up before the attack**. Being revealed by that attack does not
activate it or spend the use. The effect works in Attack or Defense Position.

The result follows the normal battle rules. In Defense, for example, the
attacker with zero ATK takes the difference as damage, but is not destroyed
for losing to DEF. Outside that calculation, its ATK, DEF, equipment and terrain
remain normal. The combat panel shows zero while presenting that result;
the card's real stats are not modified.

The three cards have individual settings, the Orange frame, a new description
and the E in the Chest/Deck list, through the common registry. The activation
reuses the existing large card and circle. The same resolution path serves both
duelists and does not depend on enabling Hard Mode.

## New and reused structures

- `damage_calculation.c`: internal trigger in the real calculation for the
  defender, scalar ATK substitution restricted to that call, and preservation of
  the result for the 3D animation replay. It does not change physical cards or
  intercept CalcCardStats/GetTerrainBoost. AI queries outside combat remain normal.
- `turn_uses.c`: uses per physical card and turn, distinguishing owner and
  copies. A turn change and the start of another duel renew the uses. Moving the
  same physical record between slots does not grant another activation that turn.
- `guardian_defense.c`: rule shared by the three cards, each with its own
  registry file and setting key.
- `effect_state.c/.h`: a single pointer-free state combines the LP damage queue,
  per-turn uses and combat result. Princess's queue keeps its earlier internal
  format and is part of the new registered state, version 3.

Reused: registry/settings, physical Deck identification, stat limits, card
presentation, circle and the original comparison routine.

## Findings

The engine temporarily leaves the combat record without OCCUPIED and may reveal
the defender before the calculation. The face-up-before-the-attack requirement
uses the flags saved by the engine itself, not the visible state after the reveal.

The effective attack calculation also adds the guardian star advantage: zeroing
only the printed ATK can leave +500. The substitution happens after the original
routine, guaranteeing zero with terrain/equipment/stars too.

The 3D animation rebuilds the cards and recalculates the result. It needs the
already-resolved result, without spending another use or going back to the
original ATK to decide which model is destroyed. That result is kept in the
registered state.

The host keeps **one state buffer per mod**; a second registration call
replaces the first. That is why the new data was combined with the LP queue.
Old quick states from 0.27.x have a different format/signature and are rejected
by the engine; when updating, resume from the game's normal save. Quick states
made with this version use the new format. This does not modify normal saves.

## Target and installation

For the project's current version: **YFM Recompiled v0.2.1-preview.1 (API 10)**,
build `bb4c362f`. This version contains 22 effect cards. Close the game,
replace `mods/monster-effects` and reopen. AI Hard Mode 0.1.3 remains optional;
if you use it, keep the adapted version installed in `mods/ai-hard-mode`.

## Validation

Controlled tests exercise the engine arithmetic, the three cards and both
owners, Attack/Defense, terrain/equipment/stars, repeated use and copies,
Set/reveal, Traps, direct attacks, AI queries, settings, preservation of stats
and a round trip of the registered state. The Princess regression also checks
the damage queue inside the new buffer.

All 13 controlled suites passed. Scripts with prepared cards on the official
executable ended with exit 0: Sanga with the normal AI, Kazejin with Hard Mode,
a Set Sanga without activation, and the opponent's Suijin. Blue-Eyes kept 3000
ATK in the physical record; the activated calculations returned
-2600/-2400/-2500, respectively. Suijin also repeated -2500 in the 3D branch,
without another use. The attacker's panel showed zero ATK, keeping DEF. In the
Suijin scenario, the diagnostic explicitly prepares the player's attack
confirmation, and the resolution is native. Logs are in
`work/monster-effects-api10/runtime/guardian-damage`; no QA copy is installed or
distributed. This does not certify the AI planning ahead for this defense or a
complete natural duel.

Saving/loading during Sanga's prepared combat passed in the same session and
after a restart, continuing 1000 VBlanks with exit 0. The SAVE immediately after
LOAD confirmed identical uses/results, with one
copy used and the comparison resolved. However, the recorder's automatic
checkpoints at another point failed to load after a restart,
with access violation 0xc0000005. Comparison with production objects reproduced
the failure on both the earlier 0.27.2 and 0.28.0; it is not exclusive to the new
effects. The cause has not been determined yet and LOAD is not fully validated.
Evidence is in `work/monster-effects-api10/runtime/state-load`. Prefer the game's
normal save when updating. Validation in the personal duel and the earlier
Trap Master/Mask review remain pending.
