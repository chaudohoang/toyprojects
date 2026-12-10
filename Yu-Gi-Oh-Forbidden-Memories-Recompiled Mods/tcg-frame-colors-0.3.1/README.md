# TCG Frame Colors

*A mod for Yu-Gi-Oh! Forbidden Memories Recompiled (made for 0.3.0 and 0.3.1-preview.1; Android in beta). Other languages: `README.md` (English) · `LEIAME.md` (Português) · `LEAME.md` (Español) · `LIESMICH.md` (Deutsch) · `LEGGIMI.md` (Italiano) · `LISEZMOI.md` (Français).*

Card frames in the real card game's colours, each an option of its own:

- **fusion monsters purple**, as in the TCG (or every fusion result of this game, if you prefer);
- **ritual monsters blue**, meaning the 24 monsters this game's ritual cards summon;
- **effect monsters orange**: the yellow monsters that have an effect in the TCG;
- **ritual cards green**, like the spells they are in the TCG (optional);
- a colour choice for the monsters that fit two colours (Yamadron, Blue-Eyes Ultimate Dragon, Gate Guardian);
- the same colours on the Library grid's small cards;
- **HD frames** in blue, purple, orange and green, all made from the same monster frame, and a smoothed card back, for the Forbidden Memories HD pack (see below).

The game already has six frame colours on every screen that draws cards: monster, magic (green), trap, ritual (blue), and two it never uses, purple and orange. The mod points cards at those colours: purple for fusions, orange for effect monsters. Blue gets a seventh colour of its own, which the mod keeps in a free spot of video memory. The game's own colours are never changed, so texture packs keep recognising them.

## Install
1. Copy the `tcg-frame-colors` folder into `Documents\My Games\YFM Re-Decomp\mods\`.
2. If you had the older **Fusion frames** / **Card frames** mod (folder `fusion-frames`), delete that folder. The two conflict.
3. Turn on **TCG Frame Colors** in **F10 > Game > Mods**.

**Android (beta):** in the game, **Game > Mods > Import mod...** and pick this zip, then turn the mod on and restart. For the HD frames on Android: make them on a computer first (below), then zip the `tcg-frame-colors` folder, `textures` included, and import that zip on the phone.

Each download has its menus in its own language. To change it, rename another language's file to `mod.json`, replacing the current one: `mod.en.json` English, `mod.pt-BR.json` Portuguese, `mod.es.json` Spanish, `mod.de.json` German, `mod.it.json` Italian, `mod.fr.json` French. The language only changes the mod's menu: the cards look the same.

## HD frames (optional, needs the Forbidden Memories HD pack)
The HD pack has a blue frame for ritual cards, but not a blue monster frame, so ritual monsters need one made for them.

The script `make_hd_frames.py` makes it. It recolours the HD pack's own monster frame into blue, purple, orange and green, so every colour has the same look, and smooths the card back, on your computer and from your copy of the pack. The pictures don't ship with the mod, because they come from the HD pack's art.

1. Install Python 3, then run `pip install pillow numpy`.
2. With the HD pack in the same `mods` folder, run `python make_hd_frames.py` inside `tcg-frame-colors`. If the pack is somewhere else, pass its folder: `python make_hd_frames.py "path\to\assets-hd"`.
3. Restart the game.

Without those pictures, blue still works: the game's frame is turned blue by palette, without HD.

## Anime frame (optional, needs Recompiled 0.3.1 or newer)
The option **Anime frame in TCG colours** puts the anime-style frame on the large card and on the field, in this mod's colours: fusions purple, rituals blue, effect monsters orange and the Egyptian Gods in their own colours. In the hand the cards keep the game's small frame in the same colour, as with the HD pack's own anime frame. With this mod on, use this option instead of the HD pack's **Anime card frame**. The anime frames (folder `anime`) come from the Forbidden Memories HD pack: anime frames by d02d02 and Hræzlyr, HD pack by Unchiga and X@nder.

## Options
| Option | Default | What it does |
|---|---|---|
| Fusion monsters purple | on | fusions purple |
| Which fusion monsters | card game | `tcg_fusions.txt` (fusions of the TCG) or `fm_fusions.txt` (every fusion result of this game) |
| Fusion results of mods purple | off | the monsters a mod's fusions make (More Fusions, More Cards) turn purple instead of the colour the other options give them; pick which colours: yellow, yellow and orange, yellow and blue, blue and orange, or all (a More Cards card's own pick is kept) |
| Ritual monsters blue | on | the monsters in `rituals.txt` |
| Effect monsters orange | on | the yellow monsters that are Effect Monsters in the TCG (`effects.txt`, 101 cards) |
| Effect orange over fusion purple | off | an effect monster also on the fusion list is orange instead of purple (only with "every fusion result") |
| Yamadron frame | blue | Yamadron is a ritual here and also a fusion result of this game: pick blue or purple (wins over the other colour options) |
| Blue-Eyes Ultimate Dragon frame | blue | a ritual here, a Fusion Monster in the TCG: pick blue or purple (wins over the other colour options) |
| Gate Guardian frame | blue | a ritual here, an Effect Monster in the TCG: pick blue or orange (wins over the other colour options) |
| HD blue | on | blue from the HD pictures, if you made them |
| HD purple | on | the HD monster frame in purple, if you made the pictures |
| HD orange | on | the HD monster frame in orange, if you made the pictures |
| HD green | on | magic and equip cards in the hand and on the field with the same clean HD frame, in green, if you made the pictures |
| Smoothed card back | on | the smoothed HD card back, on every card, if you made the pictures |
| Ritual cards green | off | the ritual spell cards get the green magic frame |
| Large card / Hand and field cards / 3D field cards / Library grid | on | where to apply |
| Frames chosen by card mods | off | a card mod can choose the frame of some of its monsters (More Cards 1.4: Slifer, the ritual monsters, and orange for the monsters it gives effects); on, those cards keep that frame; off, this mod colours them (with the HD frames: run `make_hd_frames.py` again) |
| Purple of card mods: this mod's colour | off | with "Frames chosen by card mods" on, the monsters a card mod draws purple (fusion) get this mod's colour; the rest keeps the card mod's frame |
| Anime frame in TCG colours | off | the anime frame in this mod's colours (Recompiled 0.3.1 or newer; see above) |

## Lists
The `.txt` files hold one Library number per line. Add or delete lines, then apply the mod again. `tcg_fusions.txt` was made by hand, so a card or two may need fixing.

## Notes
- Face-down cards don't change, because the card back is the same in every colour.
- The Library sets its grid colours when it opens, so changes show the next time you open it.
- The HD options take effect on the next screen or duel.

## More Cards
With the **More Cards** mod (folder `more_cards`, or the older `newcards`), its new cards get the colours too: the lists hold them by identity (`more_cards:card-84:1`), and those lines do nothing without that mod. Forty-seven of them (More Cards 1.4) fit two colours: Effect Monsters in the TCG that More Cards makes fusion results, and two its rituals summon (Valkyrion the Magna Warrior, an Effect Monster, and Arcana Knight Joker, a Fusion Monster); each has its own option, **More Cards: <name>** (*Like the other options* or one of its two colours: purple, orange or blue), which wins over the other colour options.

## Rebuild
From the repository root: `python3 tools/pc/build_mod.py mods/tcg-frame-colors`.
