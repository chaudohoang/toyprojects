# TCG Frame Colors

*Una mod per Yu-Gi-Oh! Forbidden Memories Recompiled (fatta per la 0.3.0 e la 0.3.1-preview.1; Android in beta). Altre lingue: `README.md` (English) · `LEIAME.md` (Português) · `LEAME.md` (Español) · `LIESMICH.md` (Deutsch) · `LEGGIMI.md` (Italiano) · `LISEZMOI.md` (Français).*

Cornici delle carte nei colori del vero gioco di carte, ognuno con la sua opzione:

- **mostri fusione viola**, come nel TCG (oppure ogni risultato di fusione di questo gioco, se preferisci);
- **mostri rituale blu**, cioè i 24 mostri evocati dalle carte rituale di questo gioco;
- **mostri con effetto arancioni**: i mostri gialli che hanno un effetto nel TCG;
- **carte rituale verdi**, come le magie che sono nel TCG (opzionale);
- una scelta di colore per i mostri che vanno bene in due colori (Yamadron, Blue-Eyes Ultimate Dragon, Gate Guardian);
- gli stessi colori sulle carte piccole della griglia della Biblioteca;
- **cornici HD** in blu, viola, arancione e verde, tutte fatte dalla stessa cornice dei mostri, e un dorso della carta ammorbidito, per il pacchetto HD di Forbidden Memories (vedi sotto).

Il gioco ha già sei colori di cornice in ogni schermata che mostra carte: mostro, magia (verde), trappola, rituale (blu) e due che non usa mai, viola e arancione. La mod fa puntare le carte a quei colori: viola per le fusioni, arancione per i mostri con effetto. Il blu riceve un settimo colore tutto suo, che la mod tiene in un punto libero della memoria video. I colori del gioco non vengono mai cambiati, così i pacchetti di texture continuano a riconoscerli.

## Installare
1. Copia la cartella `tcg-frame-colors` in `Documenti\My Games\YFM Re-Decomp\mods\`.
2. Se avevi la vecchia mod **Fusion frames** / **Card frames** (cartella `fusion-frames`), cancella quella cartella. Le due vanno in conflitto.
3. Attiva **TCG Frame Colors** in **F10 > Game > Mods**.

**Android (beta):** nel gioco, **Game > Mods > Import mod...** e scegli questo zip, poi attiva la mod e riavvia. Per avere le cornici HD su Android: crea prima le immagini su un computer (vedi sotto), poi comprimi la cartella `tcg-frame-colors` in uno zip, cartella `textures` compresa, e importa quello zip sul telefono.

Ogni download ha i menu nella sua lingua. Per cambiarla, rinomina il file di un'altra lingua in `mod.json`, sostituendo quello attuale: `mod.en.json` inglese, `mod.pt-BR.json` portoghese, `mod.es.json` spagnolo, `mod.de.json` tedesco, `mod.it.json` italiano, `mod.fr.json` francese. La lingua cambia solo il menu della mod: le carte restano uguali.

## Cornici HD (opzionali, serve il pacchetto HD di Forbidden Memories)
Il pacchetto HD ha una cornice blu per le carte rituale, ma non una cornice blu da mostro, quindi i mostri rituale ne hanno bisogno di una fatta per loro.

Lo script `make_hd_frames.py` la crea. Ricolora la cornice dei mostri del pacchetto HD stesso in blu, viola, arancione e verde, così tutti i colori hanno lo stesso aspetto, e ammorbidisce il dorso della carta, sul tuo computer e dalla tua copia del pacchetto. Le immagini non vengono distribuite con la mod, perché nascono dalla grafica del pacchetto HD.

1. Installa Python 3, poi esegui `pip install pillow numpy`.
2. Con il pacchetto HD nella stessa cartella `mods`, esegui `python make_hd_frames.py` dentro `tcg-frame-colors`. Se il pacchetto è altrove, passa la sua cartella: `python make_hd_frames.py "percorso\di\assets-hd"`.
3. Riavvia il gioco.

Senza quelle immagini il blu funziona lo stesso: la cornice del gioco diventa blu tramite palette, senza HD.

## Cornice anime (opzionale, serve Recompiled 0.3.1 o più recente)
L'opzione **Cornice anime nei colori TCG** mette la cornice in stile anime sulla carta grande e sul campo, nei colori di questo mod: fusioni viola, rituali blu, mostri con effetto arancioni e gli Dei Egizi nei loro colori. In mano le carte tengono la cornice piccola del gioco nello stesso colore, come con la cornice anime del pacchetto HD. Con questo mod attivo, usa questa opzione al posto di **Anime card frame** del pacchetto HD. Le cornici anime (cartella `anime`) vengono dal pacchetto Forbidden Memories HD: cornici anime di d02d02 e Hræzlyr, pacchetto HD di Unchiga e X@nder.

## Opzioni
| Opzione | Predefinito | Cosa fa |
|---|---|---|
| Mostri fusione viola | sì | fusioni viola |
| Quali mostri fusione | gioco di carte | `tcg_fusions.txt` (fusioni del TCG) o `fm_fusions.txt` (ogni risultato di fusione di questo gioco) |
| Risultati di fusione delle mod viola | no | i mostri creati dalle fusioni di una mod (More Fusions, More Cards) diventano viola al posto del colore delle altre opzioni; scegli quali colori: gialle, gialle e arancioni, gialle e blu, blu e arancioni, o tutte (la scelta propria di una carta di More Cards resta) |
| Mostri rituale blu | sì | i mostri in `rituals.txt` |
| Mostri con effetto arancioni | sì | i mostri gialli che nel TCG sono Mostri con Effetto (`effects.txt`, 101 carte) |
| Arancione effetto sopra viola fusione | no | un mostro con effetto che è anche nella lista delle fusioni diventa arancione invece che viola (solo con "Ogni risultato di fusione") |
| Cornice di Yamadron | blu | Yamadron qui è un rituale e anche un risultato di fusione di questo gioco: scegli blu o viola (prevale sulle altre opzioni di colore) |
| Cornice di Blue-Eyes Ultimate Dragon | blu | qui un rituale, nel TCG un Mostro Fusione: scegli blu o viola (prevale sulle altre opzioni di colore) |
| Cornice di Gate Guardian | blu | qui un rituale, nel TCG un Mostro con Effetto: scegli blu o arancione (prevale sulle altre opzioni di colore) |
| Blu HD | sì | blu dalle immagini HD, se le hai create |
| Viola HD | sì | la cornice HD dei mostri in viola, se hai creato le immagini |
| Arancione HD | sì | la cornice HD dei mostri in arancione, se hai creato le immagini |
| Verde HD | sì | carte magia ed equipaggiamento in mano e sul campo con la stessa cornice HD pulita, in verde, se hai creato le immagini |
| Dorso della carta ammorbidito | sì | il dorso HD ammorbidito, su ogni carta, se hai creato le immagini |
| Carte rituale verdi | no | le carte magia rituale ricevono la cornice verde delle magie |
| Carta grande / Carte in mano e sul campo / Carte 3D sul campo / Griglia della Biblioteca | sì | dove applicarla |
| Cornici scelte dai mod di carte | no | un mod di carte può scegliere la cornice di alcuni suoi mostri (More Cards 1.4: Slifer, i mostri rituali e arancione per i mostri a cui dà effetti); sì, quelle carte tengono quella cornice; no, questo mod le colora (con le cornici HD: esegui di nuovo `make_hd_frames.py`) |
| Viola dei mod di carte: colore di questo mod | no | con "Cornici scelte dai mod di carte" attivo, i mostri che un mod di carte disegna viola (fusione) prendono il colore di questo mod; il resto tiene la cornice del mod di carte |
| Cornice anime nei colori TCG | no | la cornice anime nei colori di questo mod (Recompiled 0.3.1 o più recente; vedi sopra) |

## Liste
I file `.txt` contengono un numero della Biblioteca per riga. Aggiungi o cancella righe, poi applica di nuovo la mod. `tcg_fusions.txt` è stato fatto a mano, quindi una carta o due potrebbero andare corrette.

## Note
- Le carte coperte non cambiano, perché il dorso è uguale in ogni colore.
- La Biblioteca imposta i colori della griglia quando si apre, quindi le modifiche si vedono alla prossima apertura.
- Le opzioni HD valgono dalla prossima schermata o duello.

## More Cards
Con la mod **More Cards** (cartella `more_cards`, o la vecchia `newcards`), anche le sue carte nuove ricevono i colori: le liste le tengono per identità (`more_cards:card-84:1`), e quelle righe non fanno nulla senza quella mod. Quarantasette di esse (More Cards 1.4) stanno in due colori: Mostri con Effetto nel TCG che More Cards rende risultati di fusione, e due evocati dai suoi rituali (Valkyrion the Magna Warrior, Mostro con Effetto, e Arcana Knight Joker, Mostro Fusione); ognuna ha la sua opzione, **More Cards: <nome>** (*Come nelle altre opzioni* o uno dei suoi due colori: viola, arancione o blu), che prevale sulle altre opzioni di colore.

## Ricompilare
Dalla cartella principale del repository: `python3 tools/pc/build_mod.py mods/tcg-frame-colors`.
