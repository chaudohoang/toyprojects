# Monster Effects 0.32.0 — October 9, 2026

For **YFM Recompiled v0.2.1-preview.1 / API 10**, build bb4c362f.
There are 38 effects. The optional AI Hard Mode helper was updated to 0.1.6.

| Card | Effect |
| --- | --- |
| 428 Magician of Faith | FLIP: recovers 1 random Spell from your Graveyard to your hand, if there is room. |
| 462 The Immortal of Thunder | FLIP: gain 3000 LP. When it leaves the field for the Graveyard, lose 5000 LP; this also applies if it was face-down and did not activate its FLIP. |
| 469 Armed Ninja | When it enters face-up, reveals 1 random face-down card in the opponent's Spell/Trap row. Destroys a Spell; returns a Trap to face-down position. |
| 478 Insect Soldiers of the Sky | When attacking a WIND monster, gains 1000 ATK during that combat only. Reuses the Guardian Star animation and rising number; the extra bonus does not increase DEF. |
| 488 Rainbow Flower | Can attack an empty monster zone to hit LP directly, without the extra notice of the card growing. |
| 490 Needle Ball | When it enters face-up, its owner loses 2000 LP and the opponent loses 1000 LP. One source activation, two red native damage values. |
| 492 Hoshiningen | While face-up, each face-up LIGHT monster on both fields gains 500 ATK and each face-up DARK monster loses 400 ATK. Includes the source itself, stacks with other copies and updates the hand forecast. Silent aura. |

Spell includes Magic, Equip and Ritual. Magician keeps Mask's FLIP rule;
Armed Ninja keeps Trap Master's face-up entry rule. Nothing recovers
cards still in the Deck, duplicates a physical card or overflows the hand.

Positive LP uses the native green recovery. Losses use the same animation
in the red negative variant. The Immortal shows -5000 once, even though the
native applier needs two internal calls for that total.

Hard Mode remains optional and off by default. Rainbow's direct attack also
works with the normal AI. The helper queries Insect's battle bonus through an
optional service, without reading stats of face-down enemy cards.
Installing the helper does not enable it; it can be enabled in the Mods manager.

Reused structures: safe Graveyard recovery, reveal with camera and native
destruction, direct attack, ATK contributions, record rebuild and stat
forecast for the hand/AI.
New structures: a field-departure observer per physical card and the scalar
service `battle-attack-v1` for conditional attack bonuses. Common Spell/Trap
helpers and a two-damage queue share code with the older cards.

Validation: 22 controlled suites passed; prepared scenarios on the real
executable covered the seven cards, including Rainbow with both AIs, +3000/-5000,
Needle's two damage values, Spell recovery after FLIP, reveal/destruction,
aura/removal and the battle animation with temporary ATK. Isolated profile, audio
off. Prepared scenarios do not certify a complete personal duel, all of the AI's
strategic planning or a real LOAD. The old Trap Master/Mask review keeps these
limits.

The registered state moved from v5/2420 to v6/2740 bytes. Migration of save
states from earlier versions was not validated. Reopen the game and start from
a normal save to evaluate the installed update. ZIP only when requested.
