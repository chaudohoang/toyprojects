# TCG Frame Colors

*Mod para Yu-Gi-Oh! Forbidden Memories Recompiled (hecho para la 0.3.0 y la 0.3.1-preview.1; Android en beta). Otros idiomas: `README.md` (English) · `LEIAME.md` (Português) · `LEAME.md` (Español) · `LIESMICH.md` (Deutsch) · `LEGGIMI.md` (Italiano) · `LISEZMOI.md` (Français).*

Marcos de las cartas con los colores del juego de cartas real, cada cosa con su propia opción:

- **monstruos de fusión morados**, como en el TCG (o todo resultado de fusión de este juego, si prefieres);
- **monstruos de ritual azules**, o sea, los 24 monstruos que invocan las cartas de ritual del juego;
- **monstruos de efecto naranjas**: los monstruos amarillos que tienen efecto en el TCG;
- **cartas de ritual verdes**, como las mágicas que son en el TCG (opcional);
- elección de color para los monstruos que encajan en dos colores (Yamadron, Blue-Eyes Ultimate Dragon, Gate Guardian);
- los mismos colores en las cartas pequeñas de la cuadrícula de la Library;
- **marcos HD** en azul, morado, naranja y verde, todos hechos del mismo marco de monstruo, y el dorso de la carta suavizado, para el pack Forbidden Memories HD (ver abajo).

Las cartas boca abajo siempre se ven iguales: los colores solo aparecen en la cara de la carta.

## Instalar
1. Descomprime el zip y copia la carpeta `tcg-frame-colors` a `Documentos\My Games\YFM Re-Decomp\mods\`. También puedes abrir esa carpeta desde el juego: **F10 > Game > Mods > Open mods folder**.
2. Si tenías el mod antiguo **Fusion frames** / **Card frames** (carpeta `fusion-frames`), bórralo. Los dos chocan.
3. Activa **TCG Frame Colors** en **F10 > Game > Mods** y pulsa **Apply changes**.

**Android (beta):** en el juego, **Game > Mods > Import mod...** y elige este zip; luego activa el mod y reinicia. Para tener los marcos HD en Android: crea las imágenes primero en el ordenador (ver abajo), luego comprime la carpeta `tcg-frame-colors` en zip, con la carpeta `textures`, e importa ese zip en el móvil.

Cada descarga trae los menús en su idioma. Para cambiarlo, renombra el archivo de otro idioma a `mod.json`, reemplazando el actual: `mod.en.json` inglés, `mod.pt-BR.json` portugués, `mod.es.json` español, `mod.de.json` alemán, `mod.it.json` italiano, `mod.fr.json` francés. El idioma solo cambia el menú del mod: las cartas se ven igual.

## Marcos HD (opcional, necesita el pack Forbidden Memories HD)
El pack HD tiene marco azul para las cartas de ritual, pero no un marco azul de monstruo, así que los monstruos de ritual necesitan uno hecho para ellos.

El script `make_hd_frames.py` lo crea. Recolorea el propio marco de monstruo del pack HD en azul, morado, naranja y verde, para que todos los colores tengan el mismo aspecto, y suaviza el dorso de la carta, en tu ordenador y a partir de tu copia del pack. Las imágenes no vienen con el mod porque salen del arte del pack HD.

1. Instala Python 3 y ejecuta `pip install pillow numpy`.
2. Con el pack HD en la misma carpeta `mods`, ejecuta `python make_hd_frames.py` dentro de `tcg-frame-colors`. Si el pack está en otro sitio, pasa su carpeta: `python make_hd_frames.py "ruta\de\assets-hd"`.
3. Reinicia el juego.

Sin esas imágenes el azul sigue funcionando: el marco del juego se pinta de azul por paleta, sin HD.

## Marco anime (opcional, necesita Recompiled 0.3.1 o más nuevo)
La opción **Marco anime en colores TCG** pone el marco estilo anime en la carta grande y en el campo, con los colores de este mod: fusiones moradas, rituales azules, monstruos de efecto naranjas y los Dioses Egipcios en sus colores. En la mano las cartas mantienen el marco pequeño del juego en el mismo color, como con el marco anime del propio pack HD. Con este mod activado, usa esta opción en lugar del **Anime card frame** del pack HD. Los marcos anime (carpeta `anime`) vienen del pack Forbidden Memories HD: marcos anime de d02d02 y Hræzlyr, pack HD de Unchiga y X@nder.

## Opciones
| Opción | Por defecto | Qué hace |
|---|---|---|
| Monstruos de fusión morados | activado | fusiones en morado |
| Qué monstruos de fusión | juego de cartas | `tcg_fusions.txt` (fusiones del TCG) o `fm_fusions.txt` (todo resultado de fusión del juego) |
| Resultados de fusión de los mods morados | desactivado | los monstruos que crean las fusiones de un mod (More Fusions, More Cards) pasan a morado en lugar del color que les dan las otras opciones; elige qué colores: amarillas, amarillas y naranjas, amarillas y azules, azules y naranjas, o todas (se mantiene la elección propia de una carta de More Cards) |
| Monstruos de ritual azules | activado | los monstruos de `rituals.txt` |
| Monstruos de efecto naranjas | activado | los monstruos amarillos que en el TCG son Monstruos de Efecto (`effects.txt`, 101 cartas) |
| Naranja de efecto sobre el morado de fusión | desactivado | un monstruo de efecto que también está en la lista de fusiones sale naranja en vez de morado (solo con "todo resultado de fusión") |
| Marco de Yamadron | azul | Yamadron es ritual aquí y también resultado de fusión del juego: elige azul o morado (tiene prioridad sobre las demás opciones de color) |
| Marco de Blue-Eyes Ultimate Dragon | azul | ritual aquí, Monstruo de Fusión en el TCG: elige azul o morado (tiene prioridad sobre las demás opciones de color) |
| Marco de Gate Guardian | azul | ritual aquí, Monstruo de Efecto en el TCG: elige azul o naranja (tiene prioridad sobre las demás opciones de color) |
| Azul HD | activado | azul con las imágenes HD, si las creaste |
| Morado HD | activado | el marco de monstruo HD en morado, si creaste las imágenes |
| Naranja HD | activado | el marco de monstruo HD en naranja, si creaste las imágenes |
| Verde HD limpio | activado | mágicas y equipos en la mano y en el campo con el mismo marco HD limpio, en verde, si creaste las imágenes |
| Reverso suavizado | activado | el reverso HD suavizado, en todas las cartas, si creaste las imágenes |
| Cartas de ritual verdes | desactivado | las cartas de ritual (mágicas) llevan el marco verde de las mágicas |
| Carta grande / Cartas de la mano y del campo / Cartas 3D del campo / Cuadrícula de la Library | activados | dónde se aplica |
| Marcos elegidos por mods de cartas | desactivado | un mod de cartas puede elegir el marco de algunos de sus monstruos (More Cards 1.4: Slifer, los monstruos de ritual, y naranja para los monstruos a los que da efectos); activado, esas cartas mantienen ese marco; desactivado, este mod las colorea (con los marcos HD: ejecuta `make_hd_frames.py` otra vez) |
| Morado de los mods de cartas: color de este mod | desactivado | con "Marcos elegidos por mods de cartas" activado, los monstruos que un mod de cartas dibuja morados (fusión) llevan el color de este mod; el resto mantiene el marco del mod de cartas |
| Marco anime en colores TCG | desactivado | el marco anime con los colores de este mod (Recompiled 0.3.1 o más nuevo; ver arriba) |

## Listas
Los `.txt` tienen un número de la Library por línea. Borra o añade líneas y vuelve a aplicar el mod. `tcg_fusions.txt` se hizo a mano, así que puede que alguna carta necesite corrección.

## More Cards
Con el mod **More Cards** (carpeta `more_cards`, o la antigua `newcards`), sus cartas nuevas también reciben los colores: las listas las guardan por su identidad (`more_cards:card-84:1`), y esas líneas no hacen nada sin ese mod. Cuarenta y siete de ellas (More Cards 1.4) caben en dos colores: Monstruos de Efecto en el TCG que More Cards convierte en resultados de fusión, y dos que invocan sus rituales (Valkyrion the Magna Warrior, Monstruo de Efecto, y Arcana Knight Joker, Monstruo de Fusión); cada una tiene su opción, **More Cards: <nombre>** (*Como en las otras opciones* o uno de sus dos colores: morado, naranja o azul), que tiene prioridad sobre las otras opciones de color.

## Notas
- La Library monta los colores de la cuadrícula al abrirse, así que los cambios se ven la próxima vez que la abras.
- Las opciones HD se aplican en la siguiente pantalla o duelo.
