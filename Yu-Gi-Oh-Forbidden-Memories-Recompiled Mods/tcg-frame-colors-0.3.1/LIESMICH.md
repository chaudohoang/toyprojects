# TCG Frame Colors

*Ein Mod für Yu-Gi-Oh! Forbidden Memories Recompiled (gemacht für 0.3.0 und 0.3.1-preview.1; Android als Beta). Andere Sprachen: `README.md` (English) · `LEIAME.md` (Português) · `LEAME.md` (Español) · `LIESMICH.md` (Deutsch) · `LEGGIMI.md` (Italiano) · `LISEZMOI.md` (Français).*

Kartenrahmen in den Farben des echten Kartenspiels, jede mit eigener Option:

- **Fusionsmonster lila**, wie im TCG (oder jedes Fusionsergebnis dieses Spiels, wenn du willst);
- **Ritualmonster blau**, also die 24 Monster, die die Ritualkarten dieses Spiels beschwören;
- **Effektmonster orange**: die gelben Monster, die im TCG einen Effekt haben;
- **Ritualkarten grün**, wie die Zauber, die sie im TCG sind (optional);
- eine Farbwahl für die Monster, die zu zwei Farben passen (Yamadron, Blue-Eyes Ultimate Dragon, Gate Guardian);
- dieselben Farben auf den kleinen Karten im Raster der Bibliothek;
- **HD-Rahmen** in Blau, Lila, Orange und Grün, alle aus demselben Monsterrahmen, und eine geglättete Kartenrückseite, für das Forbidden Memories HD-Paket (siehe unten).

Das Spiel hat auf jedem Bildschirm, der Karten zeigt, schon sechs Rahmenfarben: Monster, Zauber (grün), Falle, Ritual (blau) und zwei, die es nie benutzt, Lila und Orange. Der Mod lässt die Karten auf diese Farben zeigen: Lila für Fusionen, Orange für Effektmonster. Blau bekommt eine siebte, eigene Farbe, die der Mod an einer freien Stelle im Videospeicher hält. Die Farben des Spiels selbst werden nie geändert, damit Texturpakete sie weiter erkennen.

## Installieren
1. Kopiere den Ordner `tcg-frame-colors` nach `Dokumente\My Games\YFM Re-Decomp\mods\`.
2. Wenn du den älteren Mod **Fusion frames** / **Card frames** (Ordner `fusion-frames`) hattest, lösche diesen Ordner. Die beiden vertragen sich nicht.
3. Schalte **TCG Frame Colors** unter **F10 > Game > Mods** ein.

**Android (Beta):** im Spiel **Game > Mods > Import mod...** und diese Zip wählen, dann den Mod einschalten und neu starten. Für die HD-Rahmen auf Android: erstelle die Bilder zuerst am Computer (siehe unten), packe dann den Ordner `tcg-frame-colors` samt `textures` in eine Zip und importiere diese Zip auf dem Handy.

Jeder Download hat die Menüs in seiner Sprache. Zum Wechseln benenne die Datei einer anderen Sprache in `mod.json` um und ersetze die aktuelle: `mod.en.json` Englisch, `mod.pt-BR.json` Portugiesisch, `mod.es.json` Spanisch, `mod.de.json` Deutsch, `mod.it.json` Italienisch, `mod.fr.json` Französisch. Die Sprache ändert nur das Menü des Mods: die Karten sehen gleich aus.

## HD-Rahmen (optional, braucht das Forbidden Memories HD-Paket)
Das HD-Paket hat einen blauen Rahmen für Ritualkarten, aber keinen blauen Monsterrahmen, also brauchen Ritualmonster einen eigenen.

Das Skript `make_hd_frames.py` erstellt ihn. Es färbt den Monsterrahmen des HD-Pakets selbst in Blau, Lila, Orange und Grün um, damit alle Farben gleich aussehen, und glättet die Kartenrückseite, auf deinem Computer und aus deiner Kopie des Pakets. Die Bilder werden nicht mit dem Mod verteilt, weil sie aus der Grafik des HD-Pakets entstehen.

1. Installiere Python 3 und führe dann `pip install pillow numpy` aus.
2. Mit dem HD-Paket im selben Ordner `mods` führe `python make_hd_frames.py` im Ordner `tcg-frame-colors` aus. Liegt das Paket woanders, gib seinen Ordner an: `python make_hd_frames.py "Pfad\zu\assets-hd"`.
3. Starte das Spiel neu.

Ohne diese Bilder funktioniert Blau trotzdem: der Rahmen des Spiels wird per Palette blau gefärbt, ohne HD.

## Anime-Rahmen (optional, braucht Recompiled 0.3.1 oder neuer)
Die Option **Anime-Rahmen in TCG-Farben** gibt der großen Karte und den Karten auf dem Feld den Rahmen im Anime-Stil, in den Farben dieses Mods: Fusionen lila, Rituale blau, Effektmonster orange und die Ägyptischen Götter in ihren eigenen Farben. Auf der Hand behalten die Karten den kleinen Rahmen des Spiels in derselben Farbe, wie beim Anime-Rahmen des HD-Pakets selbst. Mit diesem Mod an nutze diese Option statt **Anime card frame** des HD-Pakets. Die Anime-Rahmen (Ordner `anime`) stammen aus dem Forbidden Memories HD-Paket: Anime-Rahmen von d02d02 und Hræzlyr, HD-Paket von Unchiga und X@nder.

## Optionen
| Option | Standard | Was sie macht |
|---|---|---|
| Fusionsmonster lila | an | Fusionen lila |
| Welche Fusionsmonster | Kartenspiel | `tcg_fusions.txt` (Fusionen des TCG) oder `fm_fusions.txt` (jedes Fusionsergebnis dieses Spiels) |
| Fusionsergebnisse von Mods lila | aus | Monster, die die Fusionen eines Mods ergeben (More Fusions, More Cards), werden lila statt in der Farbe der anderen Optionen; wähle welche Farben: gelbe, gelbe und orange, gelbe und blaue, blaue und orange oder alle (die eigene Wahl einer More-Cards-Karte bleibt) |
| Ritualmonster blau | an | die Monster in `rituals.txt` |
| Effektmonster orange | an | die gelben Monster, die im TCG Effektmonster sind (`effects.txt`, 101 Karten) |
| Effekt-Orange vor Fusions-Lila | aus | ein Effektmonster, das auch auf der Fusionsliste steht, wird orange statt lila (nur mit „Jedes Fusionsergebnis“) |
| Rahmen von Yamadron | blau | Yamadron ist hier ein Ritual und auch ein Fusionsergebnis dieses Spiels: wähle Blau oder Lila (hat Vorrang vor den anderen Farboptionen) |
| Rahmen von Blue-Eyes Ultimate Dragon | blau | hier ein Ritual, im TCG ein Fusionsmonster: wähle Blau oder Lila (hat Vorrang vor den anderen Farboptionen) |
| Rahmen von Gate Guardian | blau | hier ein Ritual, im TCG ein Effektmonster: wähle Blau oder Orange (hat Vorrang vor den anderen Farboptionen) |
| HD-Blau | an | Blau aus den HD-Bildern, wenn du sie erstellt hast |
| HD-Lila | an | der HD-Monsterrahmen in Lila, wenn du die Bilder erstellt hast |
| HD-Orange | an | der HD-Monsterrahmen in Orange, wenn du die Bilder erstellt hast |
| HD-Grün | an | Zauber- und Ausrüstungskarten auf der Hand und auf dem Feld mit demselben sauberen HD-Rahmen, in Grün, wenn du die Bilder erstellt hast |
| Geglättete Kartenrückseite | an | die geglättete HD-Kartenrückseite, auf jeder Karte, wenn du die Bilder erstellt hast |
| Ritualkarten grün | aus | die Ritualzauberkarten bekommen den grünen Zauberrahmen |
| Große Karte / Hand- und Feldkarten / 3D-Feldkarten / Bibliotheksraster | an | wo es gilt |
| Von Kartenmods gewählte Rahmen | aus | ein Kartenmod kann den Rahmen einiger seiner Monster wählen (More Cards 1.4: Slifer, die Ritualmonster und Orange für Monster, denen er Effekte gibt); an: diese Karten behalten diesen Rahmen; aus: dieser Mod färbt sie (mit den HD-Rahmen: `make_hd_frames.py` erneut ausführen) |
| Lila der Kartenmods: Farbe dieses Mods | aus | mit "Von Kartenmods gewählte Rahmen" an bekommen Monster, die ein Kartenmod lila (Fusion) zeichnet, die Farbe dieses Mods; der Rest behält den Rahmen des Kartenmods |
| Anime-Rahmen in TCG-Farben | aus | der Anime-Rahmen in den Farben dieses Mods (Recompiled 0.3.1 oder neuer; siehe oben) |

## Listen
Die `.txt`-Dateien enthalten eine Bibliotheksnummer pro Zeile. Füge Zeilen hinzu oder lösche sie und wende den Mod dann erneut an. `tcg_fusions.txt` wurde von Hand erstellt, eine oder zwei Karten müssen vielleicht korrigiert werden.

## Hinweise
- Verdeckte Karten ändern sich nicht, weil die Kartenrückseite in jeder Farbe gleich ist.
- Die Bibliothek setzt die Farben ihres Rasters beim Öffnen, Änderungen erscheinen also beim nächsten Öffnen.
- Die HD-Optionen wirken ab dem nächsten Bildschirm oder Duell.

## More Cards
Mit dem Mod **More Cards** (Ordner `more_cards` oder der ältere `newcards`) bekommen auch seine neuen Karten die Farben: die Listen führen sie über ihre Identität (`more_cards:card-84:1`), und diese Zeilen tun ohne den Mod nichts. Siebenundvierzig davon (More Cards 1.4) passen zu zwei Farben: Effektmonster im TCG, die More Cards zu Fusionsergebnissen macht, und zwei, die seine Rituale beschwören (Valkyrion the Magna Warrior, ein Effektmonster, und Arcana Knight Joker, ein Fusionsmonster); jede hat ihre eigene Option, **More Cards: <Name>** (*Wie die anderen Optionen* oder eine ihrer zwei Farben: Lila, Orange oder Blau), die Vorrang vor den anderen Farboptionen hat.

## Neu bauen
Vom Hauptordner des Repositorys: `python3 tools/pc/build_mod.py mods/tcg-frame-colors`.
