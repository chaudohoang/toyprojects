# Smart Drops + StarChips 1.1.1

Author: jonasfelix92. Update for YFM Re-Decomp v0.3.0 / API 12.
Keeps this project's historical implementation, whose manifest used the generic label Community mod.

Limits rewards to three copies, counting Deck, chest and drops already reserved.
Keeps the opponent's weighted tables: an exhausted S/A POW or TEC pool tries B/C/D.
Each drop with no eligible card becomes five StarChips, credited once per result;
the bonus's own cap stays at 999999. Does not change the normal rank prize.
Declarative changes to the drop tables are still taken into account.

Android: Mods > Import mod... > choose the ZIP. Check it shows version 1.1.1, enable/apply
and fully close/reopen the game. Avoid another copy with the same smart-drops ID.
Windows: replace the smart-drops folder in the current profile and restart.
This project's current destination:
C:\Users\jonas\OneDrive\Documentos\ChatGPT\MODs YGO FM\yfm-redecomp-v0.3.0\user\mods\smart-drops

Includes i386, x86_64-windows and aarch64 objects and C source.
Builds and i386/Android imports checked; controlled tests of the real helpers
on Windows 32/64 passed, including the 4-byte guest cell and result 0x40.
Loading in the Windows 32 engine confirmed in an isolated profile up to frame 1000.
No full duel/reward was run in the engine and no test was done on an Android device.
Windows 64 built and architecture checked, with no specific exports list/runtime.
Do not enable another implementation that replaces drop selection at the same time.
Saves and personal settings are not part of this package.
