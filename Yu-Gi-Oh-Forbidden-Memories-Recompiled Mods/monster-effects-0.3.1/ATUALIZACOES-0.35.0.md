# Monster Effects 0.35.0

For **YFM Recompiled v0.2.1-preview.1 / API 10**, build bb4c362f.

11 new effects, for a total of 50 cards:

- **500 Dragon Seeker:** destroys a random face-up Dragon of the opponent when it is Normal Summoned face-up or flipped face-up, including by an attack. Fusions and rituals do not count as a normal entry.
- **501 Man-Eater Bug:** FLIP destroys a random opposing monster, including a face-down one.
- **516 Muka Muka:** +300 ATK/DEF for each real card in the hand. Silent bonus, including while face-down, with a hand forecast for entering the field and read by the AI.
- **524 Star Boy / 527 Milus Radiant:** WATER/FIRE and EARTH/WIND auras, respectively; face-up monsters only, on both fields. No repeated sound or animation.
- **541 Hane-Hane:** FLIP returns a random opposing monster to its owner's hand. If the hand is full, sends it to the Graveyard; this is not treated as destruction.
- **551 Dark Elf:** loses 1000 LP on each confirmed attack, with the native red negative life animation. The cost can cause a loss before combat.
- **554 Lava Battleguard:** +500 ATK for each Swamp Battleguard you control. The calculation for both Battleguards preserves equipment and other auras.
- **562 Needle Worm:** FLIP sends up to five cards from the top of the opponent's Deck to the Graveyard, without duplicating searched cards or touching the hand.
- **574 Witch of the Black Forest:** when destroyed, searches the Deck for a random monster with printed DEF of 1500 or less, if there is room in the hand.
- **583 Weather Report:** FLIP removes the opponent's Swords affecting your side. If something was removed, your monsters can attack twice in the current turn, or in your next turn when activated on the opponent's turn. It never allows a third attack.

All of them get the **E** marker, the Chest filter and individual options.
The rules use the game's IDs and attributes, regardless of language.

**Companions:** AI Hard Mode **0.1.8**, optional, is still off by default;
it filters cards consumed from the Deck. Dual Play **0.5.8** adds the real-hand
query that includes cards temporarily hidden in the AI's second play.
Without Dual Play, Monster Effects uses the normal five physical slots. If you use
Dual Play, update it together for this Muka Muka integration.

**New reusable structures:** `deck_actions.c` (real hand, Deck search and
discard), `deck_window.c` (AI card swaps), `counted_stats.h` and
`battleguard_count.h` (own bonuses that preserve other changes),
`attribute_aura.c` (aura forecasts), `attack_rules.c` (attacks and per-turn
grants) and the scalar service `dual-play:real-hand-v1`. The activation,
destruction, return and native LP-change queues were reused.

Validation: controlled logic tests and prepared scenarios on the real
executable, with isolated profiles. They include FLIP through combat, stat
rebuild, a full hand, the red cost, losing to the cost and two attacks after a
real turn change. The report in `tests` separates each case and the AI modes.
This does not certify a complete personal duel or LOAD. Muka Muka's forecast
accounts for its own departure from the hand; it does not yet simulate every
future hand change in Fusion chains and other cards' effects.

Reopen the game and start a duel to load the new modules. The mod state moved
from v6 to **v7 / 3416 bytes**; LOAD between these versions was not
validated. Public ZIP only when requested.
