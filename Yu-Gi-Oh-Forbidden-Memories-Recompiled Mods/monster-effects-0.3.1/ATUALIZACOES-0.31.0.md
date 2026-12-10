# Monster Effects 0.31.0 — v0.2.1-preview.1 / API 10

Six new cards, a total of **31 effects**:

- **387 Mystic Lamp, 397 Leghul, 398 Ooguchi and 422 Jinzo #7:** can attack
  an empty opposing monster zone and inflict direct damage, even with
  other monsters on the opponent's field. If all five zones are occupied, this
  option does not exist. Normal attacks remain available. Select the card
  to attack and confirm on an empty zone of the opposing field.
- **399 Swordsman from a Foreign Land:** marks the monster it attacked after
  damage calculation; destroys it in the fifth following End Phase, counting both
  duelists and excluding the turn of the attack. Reuses Zone Eater's compact
  timer, with a blue border that shrinks. The source grows/fades when creating
  the mark; the target disappears through native destruction at the deadline.
- **407 Machine King:** gains 100 ATK for each face-up Machine on both fields,
  including itself when face-up. The hand shows the power forecast for
  entering face-up, including that own +100. Silent update, like
  Shadow Ghoul/Harpie's Pet Dragon, with DEF/equipment preserved.

AI Hard Mode **0.1.5** comes with the local installation as a separate folder.
It now plans these cards' direct attacks into truly empty zones.
It also receives Machine King's forecast through the existing service. Hard
Mode remains optional and off by default; the normal AI considers the
effects without it. Copying only `monster-effects` does not copy `ai-hard-mode`.

## Structures and findings

Reused: registry/options/frames, post-damage, physical field presence,
independent ATK contribution, record rebuild, hand/AI forecast, destruction
queue, card presentation and timer. The shared rule table replaces indexes
that depended on the consecutive IDs 393/394; it allows another source without
duplicating deadline, drawing and presentation.
Capacity rises to 30 marks; the registered state moves to **v5 / 2420 bytes**.

The new `direct_attack.c` uses the existing field selection hook to
reproduce the native direct-attack confirmation: only the attacker temporarily
leaves the field for combat and the defending object is null.
It does not turn opposing monsters into empty spaces. Damage, equipment,
attack limits and rebuilds follow the engine. There is a new hook on
`AiScript_Run` to complement the normal AI's final decision. It does not replace
spell actions, position changes or a VM that is still busy.

New optional scalar queries in `direct_attack_api.h`:
`monster-effects:direct-attacks-v1` reports eligibility and
`ai-hard-mode:direct-planner-v1` reports whether Hard Mode attack planning
is active. They prevent the normal complement from overwriting its plan.
`provide` takes a local name; `find` requires `mod-id:name`. A query without
that prefix looked valid in the fixture but failed in the engine; it was fixed
and repeated on the executable. The queries use version/size and do not reveal
the identity/stats of hidden cards. They do not pass structs by value between
ELF and Windows. Missing/disabled services have a fallback.

The native catalog confirmed **Mystic Lamp = 387**; 396 is Ocubeam. The effects
use identity, without depending on the language. This mod's descriptions are in
English. Machine King's forecast represents a face-up entry on the current field;
it is not a full simulation of Machines consumed by every future Fusion.

## Validation and limits

Official builds: 60 C sources for Monster Effects and two for the adapter.
**18 controlled suites passed**. They check both AIs, services, empty/occupied
zones, Swords/USED/cancellation, untouched hand/Deck, bonuses and equipment, five
End Phases, physical identity and rebuilt records.

Prepared scenarios on executable bb4c362f confirm direct damage from each
of the four cards while keeping the other monster, normal AI/Hard Mode
decisions, Machine King's stats in combat/rebuild, and Swordsman's
timer/destruction. Captures confirm the card growing and the blue border full/1/5.
Evidence and results are in `work/monster-effects-api10/tests/` and
`runtime/direct`, `runtime/machine-king`, `runtime/delayed`. QA code uses
isolated profiles/copies and must not be installed.

These scenarios do not certify a complete personal duel, every attack trap
or a real LOAD. Audio off. The earlier Trap Master/Mask review and the LOAD
limitation remain pending. Reopen the game and resume from the normal save
after updating. No ZIP was generated.
