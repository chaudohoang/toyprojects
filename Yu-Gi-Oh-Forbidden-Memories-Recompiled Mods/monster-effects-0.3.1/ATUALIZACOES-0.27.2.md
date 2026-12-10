# Monster Effects 0.27.2 — current version: v0.2.1-preview.1 / API 10

This update is for **YFM Recompiled v0.2.1-preview.1 (API 10)**, the current
version used in the project, build `bb4c362f`. Do not install on v0.2.0 or v0.1.4.

Shadow Ghoul now updates its power silently, without an activation sound,
circle or animated ATK gain/loss notice. It still gains 100 ATK for each
monster in its owner's Graveyard, including while face-down. The forecast
power appears in the hand, both AIs take it into account and the bonus remains
after battles. Confirming a summon also no longer temporarily counts the
material in transit as a monster in the Graveyard.

## New cards since public version 0.24.0

- **266 Princess of Tsurugi:** when it enters face-up, inflicts 500 damage
  for each Spell/Trap on the opposing field, including Set cards. Reuses the
  native LP recovery animation, with a red negative number.
- **269 Versago the Destroyer:** same effect as Beastking and Goddess. As the
  last monster in the queue, it substitutes for a material to make the
  strongest Fusion of the accumulated base; compatible equipment may follow.
  Earlier substitutes are real materials, including identical copies.
- **368 Shadow Ghoul:** +100 ATK for each monster in its own Graveyard, with
  continuous silent updates, hand forecast and evaluation by both AIs.

All 19 earlier and new effects are included. The E in the Chest/Deck
identifies implemented cards. The substitutes' special preview keeps the
Fusion Helper's normal hints and also suggests compatible equipment.

## Installation and the Hard Mode helper

Close the game, make a backup and copy **both folders** from the ZIP's `mods`
into the game's `mods`: `monster-effects` and `ai-hard-mode`, side by side.
Replace the previous files and reopen the game. Check the mod and its effects
under **Game > Mods > Monster Effects**.

The package includes an **adapted AI Hard Mode 0.1.3**. Hard Mode has its own
planning; the helper lets it consider the Fusion substitutes and Shadow
Ghoul's forecast ATK. It is optional and off by default: to use it, enable
**Game > Mods > AI Hard Mode** and keep the default hand-planning and
Fusion-search options on. The normal AI considers these plays without
enabling Hard Mode. Copying only `monster-effects` does not include the helper.

## Structures and reusable finding

No new presentation structure was created. Removed `ghoul_visual`, the
Shadow-only feedback control. Reused the independent ATK contribution, the
physical Graveyard count, the `record_rebuilt` callback, the hand stat
forecast and the optional services of both AIs.

The engine removes physical cards from the hand before placing them on the
field. In phase 4, state 6, that gap made the derived count look like a
discard, producing a false +100 that was removed later. A prepared run of
0.27.1 confirmed 500 → 600 → 500 when placing another monster. The census now
keeps the last stable value during confirmation, CPU planning, card use,
effects and rebuilds; it goes back to following the real Graveyard in stable
states.

## Validation

The official build and 12 controlled suites passed: silence on entry, reveal,
rebuild, own/opposing Graveyard, recovery and idling; the hand/field gap on
both sides; bonus, equipment/DEF, disabling, forecast and both AIs;
regressions for Princess, markers and substitutes.

Scripts on the official executable, with an isolated profile and prepared
cards/Graveyard, exercised summons, Set/reveal, attacks, destruction and
rebuilds after battles. Shadow kept 2100/2200/2300 depending on the Graveyard
and did not call the circle or ATK-notice queues. The 0.27.1 result that
fluctuated on entry was stable at 2100. QA sources and prepared profiles are
not shipped with the package.

These tests do not certify a complete personal duel or LOAD during effects.
The earlier Trap Master/Mask review remains pending. Princess's red native
renderer was validated in 0.27.1 and is unchanged; its damage rules also
passed the code tests again.
