OPPONENTS AT THE TABLE (ADVERSÁRIOS À MESA) — v0.5.4
Author: jonasfelix92
Target game: YFM Re-Decomp v0.3.0 (API 12).

WINDOWS INSTALLATION
1. Close the game. Extract the mods/simon-at-table folder from this ZIP to
   user/mods/simon-at-table inside the game folder.
2. If you already use this mod, back up the old folder and replace it with the
   folder from the ZIP. Do not keep two copies of the same mod.
3. Open the game, enable Opponents at the Table in the Mods panel, apply and restart.

ANDROID ARM64 INSTALLATION
In the Mods panel, choose Import mod... and select this ZIP. Code mods
are imported disabled: enable Opponents at the Table and apply/restart.
The game automatically picks simon-at-table.aarch64.o on Android
and simon-at-table.x86_64-windows.o on 64-bit Windows.

The public name changed. The ID, the folder and the internal object name are still
simon-at-table, so the previous installation is updated and your settings
are kept. It is the same mod, now covering every opponent.

FEATURES
- Original dialogue sprites for all 39 opponent IDs.
- Character placed in the 3D environment, with depth and a CRT filter.
- Blinking of the eyes only; the mouth stays still during the blink.
- Expressions based on LP advantage when suitable original poses exist.
- Smooth entrance and gradual exit during battles/turn changes.
- Base with an opaque black shadow, no extra transparency.
- Fitted by the character's visible base, fixing Mai's gap.
- Duel Master K with Prince Yugi and the hair shadow down to the eyes.
- Yami Bakura transformed from the start; Jono 2 in his Egyptian outfit.

CHANGES SINCE 0.5.0
Fixed fitting with 3D Arena and Umi at 4x, anchoring by each character's
opaque area, full head shadow for Duel Master K, and a 64-bit Windows
object. Poses/blinks share a fixed base reference.
You do not need to install 3D Duel Arena to use Opponents at the Table;
that extra arena was used in testing and is not included.

Not every character has blinks or every expression. The original assets
are preserved; no new images were generated. Sprites and characters
belong to their respective authors/rights holders of the game.

VALIDATION
Built for Windows i386, Windows x64 and Android ARM64 with SDK v0.3.0.
i386/ARM64 imports checked by the SDK with no missing symbols. Windows x64
built without a specific exports list available to check imports.
Native 32-bit Windows tests covered battle, turn change and contact
with the board at 4x with Umi/3D Arena. Android on a device and Windows x64
at runtime are not validated yet. Does not include the game executable, disc, saves or personal settings.
The C sources/headers ship with the mod and can be built with the SDK.
