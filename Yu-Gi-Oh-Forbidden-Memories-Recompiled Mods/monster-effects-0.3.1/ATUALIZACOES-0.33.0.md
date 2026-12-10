# Monster Effects 0.33.0 — Maha Vailo

For **YFM Recompiled v0.2.1-preview.1 / API 10**, build bb4c362f.
There are now 39 effects; optional AI Hard Mode helper 0.1.7.

**493 Maha Vailo:** Gains 500 ATK for each Equip Card equipped to this card.
Each compatible equipment applied adds 500 ATK on top of the equipment's
own bonus. Repeated equipment counts separately. This extra
does not increase DEF. Example: Book of Secret Arts puts Maha at 2550/1900;
two Books and Megamorph put it at 5050/3400. The bonus remains after battle.
There is no extra activation with a growing card, sound or marker.

In the hand, Maha without equipment stays at its normal value. With the Fusion
Helper enabled, the special row below it forecasts Maha with the available
compatible equipment and shows the order. The original Helper keeps showing
its usual calculation; the special row includes the effect's extra 500 ATK.
The previews are queries and do not equip or change physical cards.

The normal AI evaluates Maha with equipment, including with a two-card
budget. Hard Mode 0.1.7 queries the ATK and DEF bonuses separately through
Monster Effects' optional service. It stays off by default: enable it
in the Mods manager if you want its other planning improvements.
The effect and the normal AI's evaluation work without this helper.

Reused: native equipment modifiers, stat colors, card registry/E indicator,
queue planning and the existing preview row.
New reusable features: equipment calculation with independent ATK/DEF
and native limits (`equip_bonuses.c`), the optional `equip-bonuses-v1` contract
and a complementary equipment search for the normal AI (`equip_ai.c`). There was
no need to extend the mod's own state: it remains v6/2740 bytes.

Validation: controlled suites cover duplicates, Megamorph, asymmetric/no-bonus
equipment, incompatible attempts, limits, Fusions, original/special preview,
the normal AI's choice and the real Hard Mode adapter.
Prepared scenarios on the real executable applied two Books and Megamorph,
confirmed the three results and kept 5050/3400 after combat with both
AIs. Isolated profile, audio off; this does not certify LOAD or a complete
personal duel. The historical Mask/Trap Master limitations remain.

Reopen the game to load the installed update. ZIP only when requested.
