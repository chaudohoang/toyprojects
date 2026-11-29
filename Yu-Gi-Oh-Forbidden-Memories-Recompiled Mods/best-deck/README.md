# Best Deck (v2.4)

A code mod for **YFM Re-Decomp** (the PC port of Yu-Gi-Oh! Forbidden Memories). In the Build Deck
screen it builds the best 40-card deck from the cards you own, explains why, and lets you apply it,
look at the changes or undo them.

## Install

1. Unzip so that you get a `best-deck` folder (with `mod.json` and `best-deck.o` inside) in the
   game's `mods` folder — the one next to the game's executable, or the `mods` folder in your user
   directory.
2. Start the game, open **Game > Mods** and make sure **Best Deck** is enabled.

`best-deck.o` is the Windows/Linux object; `best-deck.x86_64-windows.o` and `best-deck.aarch64.o`
are for the 64-bit and Android builds. Needs mod API 4 or newer.

## Use

1. Open **BUILD DECK**. A hint `L2+R2: BEST DECK` appears in the bottom-right corner.
2. Press **L2 and R2 together**. It searches for 10 seconds (a progress panel shows).
3. The result panel shows, old deck → new deck:
   - the score (see below), the average best ATK per 5-card hand, the share of hands reaching the
     target ATK (3000 by default) and the average number of cards per combo;
   - the monsters it plays most, as **base ATK → average ATK reached** (equips included) — a
     low-ATK card in this list is there because it is the best play in those hands, usually thanks
     to equips;
   - how many cards go out and come in.
4. **Triangle**: page 2, *what changes* — cards **OUT** and **IN**, with copies and ATK. Handy after
   winning new cards: build again and see whether they made it into the deck.
5. **Cross** applies the new deck right in the screen; **Circle** cancels.
6. After applying, **L1+R1** puts your old deck back (while you have not edited the deck by hand).
7. Leave Build Deck as usual and **save your game** to keep the deck.

If your deck is already the best one found, it says so and changes nothing. Each time a deck is
applied, `mod-data/best-deck/last-change.txt` in your user directory records the change and both full
decks.

## How a deck is scored

The cards used are the ones you **own**: your chest plus your current deck, up to 3 copies of a card
(1 for Exodia pieces; or what another mod sets as `deck_copies`).

Each sample is an opening hand of 5 cards. Every way of playing it is tried: a monster alone, or a
fusion chain (each card fused onto what the ones before made), then the equip spells left in the hand
that the monster takes. One play uses at most **Max cards per combo** cards (2–5), fusion materials and
equips alike — with 4, *3 fused monsters + 1 equip* is allowed, *3 monsters + 2 equips* is not. A
monster put down alone is always allowed.

Each play is scored on three priorities:

> **score = ATK reached + bonus if ATK ≥ target − penalty × (cards − 1)**

1. **High ATK** — more ATK, more score.
2. **Easy to reach** — reaching the target ATK (3000) adds a bonus (+1000), so the deck reaches it in as
   many hands as possible instead of a few huge hands and many weak ones.
3. **Few cards** — each card past the first costs a penalty (150). A 2-card combo making 3000 beats a
   4-card combo making 3200. An equip is only added when it is worth its card, or when it reaches the
   target.

A hand's score is its best play's; a deck's score is the average over hands. Setting both bonus and
penalty to 0 gives the plain average best ATK.

The fusion and equip rules are **the game's own** (`CardRules_Fusion`, `CardRules_Equip`,
`Tables_EquipBoost` — the same as the built-in Fusion helper), so cards and fusion tables added by other
mods count. Not modelled: playing onto a monster already on the field, terrain, guardian stars, and
other spell/trap effects (use *Keep non-equip spells/traps* to keep cards like Raigeki in the deck).

The search is simulated annealing over the deck's slots on 1500 sample hands, resampled every 1.5 s so it
cannot overfit one sample; the result is scored again on 20000 fresh hands against your current deck.
Each run differs a little: a gain of about 1% is noise, and then keeping your deck (Circle) is just as good.

## Settings (Game > Mods > Best Deck)

| Setting | Default | |
|---|---|---|
| Search time (seconds) | 10 | 2–120; longer is usually slightly better and steadier |
| Max cards per combo | 5 | 2–5, materials and equips alike |
| Target ATK | 3000 | priority 2; 0 turns it off |
| Bonus for reaching the target | 1000 | bigger: the share of hands reaching the target matters more than raw ATK |
| Penalty per extra card | 150 | priority 3; bigger: shorter combos |
| Count equip spells | on | |
| Keep non-equip spells/traps | 0 | keep N spells/traps of your current deck (most copies first) |

## Build from source

Needs the game's source tree at the commit the game was built from, with llvm-mingw in its
`tmp/pc/llvm-mingw` (the one `tools/pc/fetch_tools.py` fetches), and Python.

```powershell
.\build.ps1 -GameSrc <game source> -Test -Install -GameDir <game folder>
```

`-Test` runs `test/harness.c`, built 32-bit like the game: fake cards and fusion rules, a fake Build Deck
screen whose add/remove calls behave like the game's, and a fake host. It checks that every hand's ATK and
score match a walk of every pick order through the game's own `Fusion_Step` (failed steps included), for
every card limit and random target/bonus/penalty, and the game's `Fusion_Plan` with no limit — 0 mismatches
in 30000 hands; that L2+R2 → search → Circle changes nothing; that Triangle switches pages; that Cross keeps
every card (chest + deck per card), 40 cards, at most 3 copies, and writes `last-change.txt`; and that
L1+R1 restores the old deck.

## How it works

- It hooks `BuildDeck_UpdateChestPaneInput` and `BuildDeck_UpdateDeckPaneInput`, the screen's two input
  handlers. While searching or showing the panel it keeps the screen's input, so nobody leaves mid-search.
- Every button of that screen already does something (L1/R1 jump pages, L2/R2 turn pages, Select/Start
  cycle the sort order), hence a two-button combo. Pressing L2 a moment before R2 may turn one page — harmless.
- Applying removes every card from the deck back to the chest, then adds each new one, with the same calls
  the game makes when you do it by hand (`BuildDeck_ReturnCardToChest`, `BuildDeck_AddCard`,
  `BuildDeck_TakeCardFromChest`, `func_80032C48` to sort and redraw, `func_8003201C` to count), so the
  lists, counts and the save on exit all follow.
- The overlay text is ASCII; card names from translation mods are folded to plain letters.
