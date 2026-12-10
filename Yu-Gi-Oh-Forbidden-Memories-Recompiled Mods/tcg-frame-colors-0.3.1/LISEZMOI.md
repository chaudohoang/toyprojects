# TCG Frame Colors

*Un mod pour Yu-Gi-Oh! Forbidden Memories Recompiled (fait pour la 0.3.0 et la 0.3.1-preview.1 ; Android en bêta). Autres langues : `README.md` (English) · `LEIAME.md` (Português) · `LEAME.md` (Español) · `LIESMICH.md` (Deutsch) · `LEGGIMI.md` (Italiano) · `LISEZMOI.md` (Français).*

Les cadres des cartes aux couleurs du vrai jeu de cartes, chacune avec son option :

- **monstres de fusion violets**, comme dans le TCG (ou tous les résultats de fusion de ce jeu, si tu préfères) ;
- **monstres rituels bleus**, c'est-à-dire les 24 monstres invoqués par les cartes rituelles de ce jeu ;
- **monstres à effet orange** : les monstres jaunes qui ont un effet dans le TCG ;
- **cartes rituelles vertes**, comme les magies qu'elles sont dans le TCG (en option) ;
- un choix de couleur pour les monstres qui vont dans deux couleurs (Yamadron, Blue-Eyes Ultimate Dragon, Gate Guardian) ;
- les mêmes couleurs sur les petites cartes de la grille de la Bibliothèque ;
- des **cadres HD** en bleu, violet, orange et vert, tous faits du même cadre de monstre, et un dos de carte adouci, pour le pack HD de Forbidden Memories (voir plus bas).

Le jeu a déjà six couleurs de cadre sur chaque écran qui affiche des cartes : monstre, magie (vert), piège, rituel (bleu) et deux qu'il n'utilise jamais, violet et orange. Le mod fait pointer les cartes vers ces couleurs : violet pour les fusions, orange pour les monstres à effet. Le bleu reçoit une septième couleur à lui, que le mod garde dans un endroit libre de la mémoire vidéo. Les couleurs du jeu ne sont jamais changées, pour que les packs de textures les reconnaissent toujours.

## Installer
1. Copie le dossier `tcg-frame-colors` dans `Documents\My Games\YFM Re-Decomp\mods\`.
2. Si tu avais l'ancien mod **Fusion frames** / **Card frames** (dossier `fusion-frames`), supprime ce dossier. Les deux sont en conflit.
3. Active **TCG Frame Colors** dans **F10 > Game > Mods**.

**Android (bêta) :** dans le jeu, **Game > Mods > Import mod...** et choisis ce zip, puis active le mod et redémarre. Pour avoir les cadres HD sur Android : crée d'abord les images sur un ordinateur (voir plus bas), puis compresse le dossier `tcg-frame-colors` en zip, dossier `textures` compris, et importe ce zip sur le téléphone.

Chaque téléchargement a ses menus dans sa langue. Pour en changer, renomme le fichier d'une autre langue en `mod.json`, en remplaçant l'actuel : `mod.en.json` anglais, `mod.pt-BR.json` portugais, `mod.es.json` espagnol, `mod.de.json` allemand, `mod.it.json` italien, `mod.fr.json` français. La langue ne change que le menu du mod : les cartes restent pareilles.

## Cadres HD (en option, il faut le pack HD de Forbidden Memories)
Le pack HD a un cadre bleu pour les cartes rituelles, mais pas de cadre de monstre bleu, donc les monstres rituels ont besoin d'un cadre fait pour eux.

Le script `make_hd_frames.py` le crée. Il recolore le cadre de monstre du pack HD lui-même en bleu, violet, orange et vert, pour que toutes les couleurs aient le même aspect, et adoucit le dos de carte, sur ton ordinateur et à partir de ta copie du pack. Les images ne sont pas fournies avec le mod, parce qu'elles viennent des graphismes du pack HD.

1. Installe Python 3, puis lance `pip install pillow numpy`.
2. Avec le pack HD dans le même dossier `mods`, lance `python make_hd_frames.py` dans `tcg-frame-colors`. Si le pack est ailleurs, donne son dossier : `python make_hd_frames.py "chemin\vers\assets-hd"`.
3. Redémarre le jeu.

Sans ces images, le bleu marche quand même : le cadre du jeu passe en bleu par la palette, sans HD.

## Cadre anime (en option, il faut Recompiled 0.3.1 ou plus récent)
L'option **Cadre anime aux couleurs TCG** met le cadre style anime sur la grande carte et sur le terrain, aux couleurs de ce mod : fusions violettes, rituels bleus, monstres à effet orange et les Dieux Égyptiens dans leurs couleurs. En main, les cartes gardent le petit cadre du jeu dans la même couleur, comme avec le cadre anime du pack HD lui-même. Avec ce mod activé, utilisez cette option à la place de **Anime card frame** du pack HD. Les cadres anime (dossier `anime`) viennent du pack Forbidden Memories HD : cadres anime de d02d02 et Hræzlyr, pack HD de Unchiga et X@nder.

## Options
| Option | Par défaut | Ce qu'elle fait |
|---|---|---|
| Monstres de fusion violets | oui | fusions en violet |
| Quels monstres de fusion | jeu de cartes | `tcg_fusions.txt` (fusions du TCG) ou `fm_fusions.txt` (tous les résultats de fusion de ce jeu) |
| Résultats de fusion des mods en violet | non | les monstres que créent les fusions d'un mod (More Fusions, More Cards) passent au violet au lieu de la couleur des autres options ; choisis quelles couleurs : jaunes, jaunes et oranges, jaunes et bleues, bleues et oranges, ou toutes (le choix propre d'une carte de More Cards est gardé) |
| Monstres rituels bleus | oui | les monstres de `rituals.txt` |
| Monstres à effet orange | oui | les monstres jaunes qui sont des Monstres à Effet dans le TCG (`effects.txt`, 101 cartes) |
| Orange d'effet avant violet de fusion | non | un monstre à effet aussi dans la liste des fusions est orange au lieu de violet (seulement avec « Tous les résultats de fusion ») |
| Cadre de Yamadron | bleu | Yamadron est ici un rituel et aussi un résultat de fusion de ce jeu : choisis bleu ou violet (passe avant les autres options de couleur) |
| Cadre de Blue-Eyes Ultimate Dragon | bleu | ici un rituel, dans le TCG un Monstre de Fusion : choisis bleu ou violet (passe avant les autres options de couleur) |
| Cadre de Gate Guardian | bleu | ici un rituel, dans le TCG un Monstre à Effet : choisis bleu ou orange (passe avant les autres options de couleur) |
| Bleu HD | oui | le bleu des images HD, si tu les as créées |
| Violet HD | oui | le cadre de monstre HD en violet, si tu as créé les images |
| Orange HD | oui | le cadre de monstre HD en orange, si tu as créé les images |
| Vert HD | oui | cartes magie et équipement dans la main et sur le terrain avec le même cadre HD propre, en vert, si tu as créé les images |
| Dos de carte adouci | oui | le dos de carte HD adouci, sur chaque carte, si tu as créé les images |
| Cartes rituelles vertes | non | les cartes magie rituelles reçoivent le cadre vert des magies |
| Grande carte / Cartes en main et sur le terrain / Cartes 3D sur le terrain / Grille de la Bibliothèque | oui | où l'appliquer |
| Cadres choisis par les mods de cartes | non | un mod de cartes peut choisir le cadre de certains de ses monstres (More Cards 1.4 : Slifer, les monstres rituels, et orange pour les monstres auxquels il donne des effets) ; oui, ces cartes gardent ce cadre ; non, ce mod les colore (avec les cadres HD : relance `make_hd_frames.py`) |
| Violet des mods de cartes : couleur de ce mod | non | avec « Cadres choisis par les mods de cartes » activé, les monstres qu'un mod de cartes dessine en violet (fusion) prennent la couleur de ce mod ; le reste garde le cadre du mod de cartes |
| Cadre anime aux couleurs TCG | non | le cadre anime aux couleurs de ce mod (Recompiled 0.3.1 ou plus récent ; voir plus haut) |

## Listes
Les fichiers `.txt` contiennent un numéro de la Bibliothèque par ligne. Ajoute ou supprime des lignes, puis applique le mod à nouveau. `tcg_fusions.txt` a été fait à la main, donc une carte ou deux peuvent être à corriger.

## Notes
- Les cartes face cachée ne changent pas, parce que le dos est le même dans toutes les couleurs.
- La Bibliothèque fixe les couleurs de sa grille à l'ouverture, donc les changements apparaissent à la prochaine ouverture.
- Les options HD prennent effet à l'écran ou au duel suivant.

## More Cards
Avec le mod **More Cards** (dossier `more_cards`, ou l’ancien `newcards`), ses nouvelles cartes reçoivent aussi les couleurs : les listes les gardent par identité (`more_cards:card-84:1`), et ces lignes ne font rien sans ce mod. Quarante-sept d’entre elles (More Cards 1.4) vont avec deux couleurs : des Monstres à Effet dans le TCG dont More Cards fait des résultats de fusion, et deux que ses rituels invoquent (Valkyrion the Magna Warrior, Monstre à Effet, et Arcana Knight Joker, Monstre de Fusion) ; chacune a son option, **More Cards : <nom>** (*Comme les autres options* ou l’une de ses deux couleurs : violet, orange ou bleu), qui passe avant les autres options de couleur.

## Recompiler
Depuis la racine du dépôt : `python3 tools/pc/build_mod.py mods/tcg-frame-colors`.
