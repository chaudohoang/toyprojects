# Monster Effects 0.30.0 — v0.2.1-preview.1 / API 10

New effects: **393 Zone Eater** and **394 Steel Scorpion**. The mod contains
**25 effect cards**, with individual options, the Orange frame and E in the Chest.

- Zone Eater marks the monster it attacks: the target is destroyed in the End
  Phase of the **fifth following turn**, counting both duelists' turns.
- Steel Scorpion marks an attacker that **is not a Machine**: it is destroyed
  in the End Phase of **that attacker's second following turn**. The turns of
  Steel Scorpion's owner do not reduce this counter.

The turn of the attack does not count. The mark is applied after damage
calculation: direct attacks or attacks interrupted by a Trap do not mark.
A face-down Steel Scorpion can also mark when it is revealed by the attack. If
the source dies in battle, the mark stays on the surviving opponent.

Counters **Z5→Z0** and **S2→S0** appear above the marked card, on a dark
background. Destruction at zero reuses the native field removal animation,
including its sound and its handling of destruction effects. The End Phase
waits for the resolution before the turn changes. There is no new destruction
animation.

The mark follows the physical copy through moves/rebuilds and stays if it
becomes Set. It is removed when the target really leaves the field, including
by Fusion/return to the hand; recovering or placing another copy in the same
slot does not inherit the counter. Repeated attacks do not postpone the existing
deadline. Marks from both effects on the same target keep separate counters; one
destruction is enough. Disabling an effect clears its marks and cancels a
pending destruction that has not run yet. The source leaving does not cancel a
mark already applied.

## New and reused structures

- New `delayed_destruction.c`: scheduling by physical identity, turns of
  both sides or of one specific side, End Phase deduplication and handling of
  multiple marks/targets. It does not change the hand/Deck or query the RNG.
- New `delayed_counter.c`: counter and field-position projection using the
  camera matrix, without writing GTE registers or card records. The visual
  signature includes the projected position so it follows the camera.
- The existing queue was extended with `QueueGuardedDestroy`: it revalidates the
  effect's authorization before removing the card. The common queue keeps the
  target's identity and the same native presentation. A busy-queue query lets the
  presentation finish before the turn passes.
- The single registered state was extended to **version 4, 2100 bytes**, with no
  pointers. It keeps the earlier LP prefix, per-turn uses and damage calculation,
  adding deadlines and target identities. LOAD clears only the queue's transient
  control; it does not reset counters or repeat an End Phase already seen.

Reused: the after-damage-calculation trigger, Deck identity, combat presence
query, registry/options, the engine's turn counter and field destruction. No
battle hooks were added and the Fusion Helper was not replaced.

**Finding:** card object positions on the field are 3D coordinates, with
signed components; treating them as screen positions puts the notice at the
edge. The counter projects the field plane with the matrix `D_800FE148`, like
the native path `func_80015DFC`, without changing the shared GTE state. The
viewport comes from the native query and the overlay font uses 13-pixel units.

## Target, installation and limits

Current target: **YFM Recompiled v0.2.1-preview.1 / API 10, build bb4c362f**.
Update Monster Effects in the indicated game folder and restart. Hard Mode
**0.1.4** remains optional, separate and off by default. The new effects'
resolution serves both duelists and does not depend on using Hard Mode; it does
not include a new strategic planner for future tributes and destructions.

When updating, resume from the normal save. Earlier quick states have a
different format/signature; the LOAD limitation already recorded in 0.28.0 is
still pending. The new state keeps its data in a fixture, without certifying
every real LOAD. Shadow/Dragon remain silent; Princess keeps the LP animation.
No ZIP created. The old Trap Master/Mask review is still pending.

## Validation

Official build with **53 C sources** and **15 controlled suites** passed.
New tests cover two owners, exact dates, a repeated End Phase without a new
turn, Machines/attack direction/Set, destroyed source, copies/moves/replacement,
leaving/recovery, multiple marks, a full queue, disabling, untouched hand/Deck,
2000 idle updates, state round trip, a target already expired after LOAD and
the counter. The position test also checks that the query does not change the
camera matrix.

Scripts and captures are in `work/monster-effects-api10/runtime/delayed/`.
They use prepared cards and attack confirmation in QA copies/isolated profiles;
the script also advances turn ends, but drawing, native counting, calculation,
3D rebuild, End Phase and removal follow the executable. These are prepared
tests, not a complete natural personal duel. QA code is not installed.

On the official executable, Zone Eater with Hard Mode off marked Z5 and destroyed
the target after five subsequent End Phases (sides 1, 0, 1, 0, 1). Steel Scorpion
with Hard Mode on marked S2, the mark survived the source's death, and it
destroyed the attacker after two End Phases of side 0. Both used request 11
in phase 10 and ended with exit 0. A combat with Metalzoa confirmed the
Machine exclusion, also with exit 0.

Captures from the native renderer were checked: gold Z5 and pink/red S2
sit above their respective targets, on a dark background. The first capture
revealed the incorrect projection; it was fixed and both cases repeated.
Audio was off: the native destruction path was confirmed, without certifying
that it is audible. Final evidence is in `zone-hard0-1791493782085982200`,
`steel-hard1-1791493782086984600` and `machine-hard0-1791493315616747600`.
