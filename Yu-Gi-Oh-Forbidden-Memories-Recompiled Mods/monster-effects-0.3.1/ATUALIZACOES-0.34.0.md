# Monster Effects 0.34.0

For **YFM Recompiled v0.2.1-preview.1 / API 10**, build bb4c362f.

The Chest gained an eighth **E** icon at the end of the ORDER bar. Use START/SELECT,
the same sorting commands, to select E: only cards with an effect implemented
in Monster Effects appear, in number order. Selecting another icon returns to
the full list. On the keyboard, use the keys configured for START/SELECT in
Controls.

The filter includes effects disabled in the options (gray E) and cards already
placed in the deck. The deck stays complete; copy limits, real quantities and
the add/remove card commands remain native. There is no new card in this
version: there are still 39 effects. AI Hard Mode is still optional, 0.1.7,
off by default, and is not needed to use the filter.

Structures: new module `card_list_effect_filter.c/.h`, with selection and drawing
of filtered pages without removing the physical records. Reuses
`MonsterEffects_CardEffectStatus`, the effect registry and the E drawing.
Future cards registered in the mod join the filter automatically.

Validation: 27 controlled suites passed, including the official sorting,
navigation and quantity-transfer sources; an empty list, fewer than eight
cards, paging, disabled effects, both lists and ID preservation.
On the native executable, with an isolated profile, we checked the screen, the
return to the 722 physical rows, removal from the deck and adding from the
filtered Chest, keeping the total of 192 cards in the scenario
(152+40 → 153+39 → 152+40). We also checked the filter with disabled effects.
This does not certify a complete personal session or LOAD of save states; the
old Mask/Trap Master review remains separate.
In the native scenario with a single card in the filter, navigation in the
enlarged view also stopped on that card. The safeguard uses the real limit
during the viewer, which walks the list directly and does not call the normal
selection query.

Reopen the game after installing. Public ZIP only when requested.
