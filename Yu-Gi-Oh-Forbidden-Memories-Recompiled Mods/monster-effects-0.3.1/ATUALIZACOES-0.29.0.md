# Monster Effects 0.29.0 — v0.2.1-preview.1 / API 10

New effect for **386 Harpie's Pet Dragon**:

> Gains 300 ATK/DEF for each face-up card on the field with "Harpie Lady" in its name.

Counts face-up cards on both fields. **Harpie Lady Sisters is one card**,
so it grants +300 ATK/+300 DEF. Face-down cards do not count; when a
Harpie is revealed during combat, it starts counting before damage calculation.
The bonus follows the Harpies entering, leaving and changing visibility.
Like Shadow Ghoul, the Dragon keeps its bonus while Set and through combat
rebuilds. The hand shows the forecast ATK **and DEF** based on the current
field, preserving the normal terrain and modifier calculation.

Silent update: no activation card, sound, circle or stat popup. The common
registry provides the individual option, Orange frame and E in the
Chest/Deck list. The mod now contains **23 effect cards**.

## Languages

The original Harpie Lady/Sisters (IDs 62/63) are recognized by their original
identity, including copies that keep that identity, regardless of the language
selected in the game. The official code distinguishes texts translated by
`Text_Resolve` from names explicitly replaced by another mod in
`Cards_NameText`. The translation does not need to contain the English words.

For extra cards or names explicitly replaced by another mod, the rule
checks the card's own name: it looks for "Harpie Lady", case-insensitively
and normalizing full-width Latin characters. **There is no automatic
translation or universal recognition of translated custom names.** This
mod's descriptions remain in English. The ID-based logic was tested with
simulated translated names; not every language pack was tested in the
executable.

## New and reused structures

- New `field_names.c`: reusable query for presence/visibility of cards on the
  field and ASCII name search in UTF-8. Distinguishes temporary deactivation in
  combat from real removal, without changing physical flags, hand or Deck.
- New `MonsterEffects_SetDefenseContribution`: an own contribution on base DEF,
  parallel to the existing ATK mechanism. Disabling the effect removes only
  its own bonus, preserving terrain and equipment.
- The shared forecast was extended to DEF: hand numbers, the selected card's
  text and future normal-AI queries. Physical records remain untouched; field
  cards do not receive the forecast a second time.
- AI Hard Mode **0.1.4**: optional scalar DEF callback at the end of the
  `projected-attack-v1` service. Old prefix and version 1 preserved; the
  provider's size determines whether the new callback exists. Old ATK providers
  are still accepted, with no reads past their size.

Reused: registry/options, ATK contributions, the rebuild callback, native stat
calculation, caps and Shadow's forecast. No animation structure was created.
The name-based count cannot be expressed by the fixed type/attribute filter of
the engine's effects JSON, so it uses the common rule in C.

**Finding:** applying own DEF in `defense_modifier` would be undone by the
native restoration after rebuilding the cards. Own ATK and DEF are applied
to the base stats before the caller restores its modifiers. The combat panel
must be refreshed after a Set Harpie is revealed, keeping the guardian star
bonus fields.

## Installation and limits

Target: the project's current game **v0.2.1-preview.1, API 10, build bb4c362f**.
Update `mods/monster-effects` and, if you use Hard Mode, `mods/ai-hard-mode`.
The folders are separate; copying only Monster Effects does not include the
adapter. Hard Mode remains optional and off by default. Restart the game to
load the new objects. Prefer the normal save when updating: the earlier LOAD
limitation was not solved by this card.

Both AIs query the forecast ATK/DEF bonus. The forecast considers the
**current field**; it does not fully simulate removing Harpies used as
materials in a future play. It does not certify the best strategy in every
combination. The original Fusion Helper is still preserved.

## Validation

Official build: 49 C sources in Monster Effects and 2 in Hard Mode.
All **14 controlled suites** passed, including the earlier effects.
New tests cover two owners/fields, face-up/Set cards, Sisters as one
card, copies, translated names and UTF-8, idle without accumulation, limits,
equipment, rebuilds, disabling and preservation of the hand/Deck. The forecast
tests cover hand ATK/DEF, text and metadata; the normal AI's real command
prefers 3100 DEF over 3000. Hard Mode accepts new, old, disabled and missing
providers.

`check_harpies_runtime.py` uses prepared cards and attack confirmation in
QA copies/isolated profiles; comparison, 3D animation and removal follow the
official executable. Two scenarios ended with exit 0: face-up Harpie Lady +
normal AI, Set Sisters + Hard Mode. Both calculated and rebuilt the Dragon with
**2300 ATK/2800 DEF**; the second only added +300 after the reveal. The Harpie
leaving removed the bonus. The native hand renderer showed 2300/2800 in the
face-up scenario and did not anticipate bonuses from Set sources. No field
activation/popup request from the Dragon appeared. Audio output was off in the
script; the absence of sound also follows from the rule having no presentation
calls.

Logs and checks are in `work/monster-effects-api10/runtime/harpies/`.
The Set script's first assertion wrongly required a visible bonus in the hand
even without a face-up Harpie; it was corrected to require its absence, with the
original logs preserved. The rule was not changed to satisfy the test.
This is not a complete natural personal duel, nor validation of every LOAD.
The old Trap Master/Mask review is still pending. QA code is not installed.
No ZIP created; publishing only when requested.
