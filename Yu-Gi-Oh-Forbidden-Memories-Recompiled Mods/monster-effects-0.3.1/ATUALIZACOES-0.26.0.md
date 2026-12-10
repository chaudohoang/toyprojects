# Monster Effects 0.26.0 — v0.2.1-preview.1 / API 10

- **368 Shadow Ghoul:** while face-up, gains 100 ATK for each monster in its owner's Graveyard. Continuous bonus: recovered cards stop counting; Spells/Traps, the hand, the field and unused Deck cards do not count. DEF stays the same. The individual option, Orange frame, description and E in the Chest/Deck come from the common registry, which now has 19 cards.
- **266 Princess of Tsurugi:** reuses the native LP recovery animation in its negative variant. Shows the total value with a minus sign, after the card/circle and before the LP reduction. When the native table is not recognized, it shows the value in red for 60 updates before applying the damage; it no longer silently omits the number.

New reusable piece: `MonsterEffects_GraveyardCount`, an RNG-free query per physical card, including monsters searched by Sangan beyond the draw cursor that have already left the hand/field. Shadow reuses the independent ATK contribution, attribute presentation and common registry. Princess reuses request 5, variant 6 (negative Red Medicine), the serialized damage queue and the host overlay.

The recovery number is an **s32** in a **0x24**-byte entry, unlike the s16/0x1E of the old damage. The positive +500 variant is not changed. The borrowed negative value is restored only if it is still ours. The queue's registered state moves to version 2 because of this contract change; resuming old states during the previous version's damage is not a validated compatibility.

Installation: close the game, make a backup, copy `mods/monster-effects` and `mods/ai-hard-mode` from the ZIP into the game's `mods` and reopen it. Hard Mode 0.1.2 is separate and optional; it stays off by default. This version requires v0.2.1-preview.1 / API 10.

Controlled tests check both sides, Graveyard updates, recovery, searched cards, equipment/DEF, face-down/deactivation, negative numbers from 500–2500, restoration, and the fallback wait before LP changes. A window capture with injection only in the diagnostic mod verifies the text -1500 in the software renderer; it does not represent a real summon or the full native animation.

Full validation in real duels, LOAD during the real animation and other renderers is still pending. The earlier Trap Master/Mask review remains open. Earlier updates are in `ATUALIZACOES-0.25.0.md`.
