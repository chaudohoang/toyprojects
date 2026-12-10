# Monster Effects 0.30.1 — v0.2.1-preview.1 / API 10

Visual improvement for **393 Zone Eater** and **394 Steel Scorpion**:

- When a new mark is applied, the card that caused the effect appears and
  reuses the existing grow-and-fade transition. The presentation waits for
  combat and native requests to finish. If both effects activate together,
  the two cards appear in sequence.
- The counter was replaced by a **compact circle**, with a dark background and a
  central number: gold for Zone Eater, pink/red for Steel Scorpion. It sits
  above the target and follows the camera. The colored border shrinks like a
  timer: five steps for Zone, two for Steel. Two marks keep separate circles.
- Counter decreases, idling and LOAD do not repeat the activation. A repeated
  attack does not reset the deadline or re-present an existing mark.

Zone Eater marks when **it attacks**; Steel Scorpion marks the non-Machine
that **attacks it**. The deadlines are still five subsequent turns of both
sides and two subsequent turns of the attacker, respectively. The original
turn does not count. Destruction at zero keeps the native field animation.

## Structures and findings

Reused `MonsterEffects_ShowActivationCard`, with art from the source's ID:
it is still shown even if the source died in combat. Added a shared transient
control of pending presentations to the scheduler. It waits for presentations
in progress and pauses field decisions, preserving the engine's updates. It
does not create another registered buffer or hook; the state remains
**version 4 / 2100 bytes**. A presentation reset does not repeat notices.

**Finding:** calling the presentation twice in the same combat replaces
the first, because the current service has only one active transition. For
these effects, the activations must be deferred and serialized.

The circle uses the existing `fill` API, drawing horizontal strips with
integer arithmetic. It needs no new textures and does not change the GTE, hand
or Deck. Camera projection and viewport were reused. The central font adapts
to the resolution; at 1280×960, the circle is **65 pixels in diameter** with
text at scale 2. The first proposal of 105 pixels was reduced at the user's
request. The border fraction uses integer vectors, with no per-frame
trigonometry; the expired section turns gray, and at zero the whole colored
border disappears.

## Validation and usage

Official build: 53 C sources. The extended controlled test checks two
activations in the same combat, waiting for native requests and no repetition
while idle, counting, repeated attacks, LOAD and disabling. The circles were
visually checked in the native renderer, above targets on both sides.
15 suites passed; after shrinking the circle and adding the progressive
border, the specific suite passed again, including the border fractions.

Prepared combats on the executable: Zone with Hard Mode off and Steel with
Hard Mode on, both exit 0. Logs and captures confirm the correct art
growing/fading, full circles and fractions 1/5 and 1/2, deadlines and native
destruction request 11 in the End Phase. Final directories:
`runtime/delayed/zone-hard0-1791498912412485200` and
`runtime/delayed/steel-hard1-1791498912413996700`, in
`work/monster-effects-api10/`. The tests use QA profiles/copies, combat
preparation and turn ends; they do not certify a complete personal duel or a
real LOAD. Audio off, no proof it is audible. QA code is not installed.

Target **YFM Recompiled v0.2.1-preview.1 / API 10 / build bb4c362f**. Reopen
the game after updating and resume from the normal save. The optional Hard Mode
0.1.4 did not change. There are 25 cards. Shadow/Dragon remain silent. The LOAD
limitation and the old Trap Master/Mask review remain pending. No ZIP
generated; the 0.30.0 notes keep the details of the earlier rules and tests.
