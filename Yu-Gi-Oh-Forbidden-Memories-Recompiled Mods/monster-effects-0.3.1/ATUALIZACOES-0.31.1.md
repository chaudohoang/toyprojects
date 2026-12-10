# Monster Effects 0.31.1 — v0.2.1-preview.1 / API 10

- **235 Wodan:** the ATK bonus updates silently, in the same visual style as
  Machine King, Shadow Ghoul and Harpie's Pet Dragon. Removed the field
  marker, the animated ATK notice and the activation sound. The power
  remains visible. The rule for face-up Plants on both fields is preserved.
- **387 Mystic Lamp, 397 Leghul, 398 Ooguchi and 422 Jinzo #7:** removed the
  extra notice of the card growing after the direct attack. Selection,
  combat, damage and normal AI/Hard Mode decisions keep working.

## Structures and validation

No new reusable structure. Wodan keeps the existing independent ATK
contribution. Removed the direct attackers' post-damage visual callbacks,
their transient pending items and the field/end-of-turn locks that existed
to wait for that presentation. The eligibility/planner services are
preserved. The registered state remains v5 / 2420 bytes; 31 cards.

The official build and specific tests check Wodan's ATK, face-up/Set/removed
Plants, both owners, idling, disabling and preserved hand/Deck/equipment;
direct attacks, options, cancellation and both AIs.
Prepared runs in the engine check Wodan and direct attacks without requesting
the removed presentations. Audio output off; the absence of special sound
is verified by the removal of the calls and by monitoring the triggers.
This does not certify a complete personal duel or a real LOAD.

Reopen the game and use the normal save. The optional AI Hard Mode is still 0.1.5.
The earlier Trap Master/Mask review and the LOAD limitation remain pending.
No ZIP generated.
