# Monster Effects 0.25.0 — v0.2.1-preview.1 / API 10

- **266 Princess of Tsurugi:** when it enters face-up, inflicts 500 damage to the opponent for each Spell/Trap on their field, including Set cards. The card grows on screen, the field shows the activation and the damage uses the native presentation. It is not FLIP; a face-down entry does not activate it. Zero cards means zero damage.
- **269 Versago the Destroyer:** same effect as Beastking and Goddess. Only the last physical monster substitutes for a material to make the strongest Fusion. Equipment may follow. Earlier substitutes, including identical copies, are real materials. The preview uses Versago/V; the normal AI and Hard Mode with the adapter use the shared registry.
- **Chest / Deck:** a gold E identifies a card whose effect is enabled; a gray E identifies a card whose effect is disabled or a row dimmed by quantity. The list includes all 18 implemented cards and follows new registry entries. The “Mark effect cards in Chest / Deck” option hides the markers.

## Installation

Use only on v0.2.1-preview.1 / API 10. Close the game and copy both folders from the package's `mods` into the game's `mods`, keeping a copy of the previous version. Reopen: cards and descriptions require a restart.

`monster-effects` contains the mod. `ai-hard-mode` separately contains the 0.1.2 adapter. Downloading only the Monster Effects folder does not include the adapter. Hard Mode remains optional and is not enabled by the installation: the normal AI recognizes the effects on its own. If the player enables Hard Mode, use the included adapter; the official Hard Mode 0.1.0 does not plan these substitutions.

## Structures and checks

New: effect-damage queue `life_damage.c`, with serialized presentation and pointer-free state; the `MonsterEffects_CardEffectStatus` query and E rendering in `card_list_effect_marker.c`.

Reused: the API 10 SUMMON event; the growing card art, field circle and safe request start; the native damage handler to emit DAMAGE and clamp LP; the substitute registry, portable core, preview and optional scalar AI service. The registry now also provides the label, marker and option mask for the cache.

The official preview build, eight controlled suites and the real game startup with Hard Mode on and off all passed. The controlled tests check both sides, 0–5 cards, animations with stubs, lethal damage/cancellation, queue/LOAD, identical/mixed copies, equipment, cache, a list with no changes to the collection, and both AI paths.

The marker was also checked in real rendering: gold/gray beside the ID in the Chest, without covering the name/New!, and Versago in the Deck after scrolling.

Full validation of the new cards in real duels, of LOAD during their real animation and of every mod combination is still pending. This update does not close the old Trap Master/Mask review. Equipment with asymmetric ATK/DEF bonuses remains an earlier limitation of the custom planners.
