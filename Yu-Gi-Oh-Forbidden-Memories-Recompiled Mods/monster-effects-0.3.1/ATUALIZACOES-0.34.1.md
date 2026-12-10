# Monster Effects 0.34.1

For **YFM Recompiled v0.2.1-preview.1 / API 10**, build bb4c362f.

Fixes the turn change that could get stuck after Swords of Revealing Light
when an effect notice was waiting for presentation. The music and
animations kept going, but the next turn did not start. The Swords keep
their native duration. The fix also covers the life and destruction queues
that used the same wait, with Hard Mode on or off.

New reusable structure: `native_request_busy.c`, with
`MonsterEffects_NativePresentationBusy`. It distinguishes the persistent Swords
from short presentations that must use the animation buffer in sequence.
Reuses the existing queues; no new save-state structure or AI service.
Still 39 cards and the optional AI Hard Mode 0.1.7 adapter.

Evidence: read-only diagnosis of the personal duel; controlled reproduction
on the real executable; 27 controlled suites passed. In the prepared native
scenarios, the turn advances while keeping the Swords and their counter, which
later expires normally. This does not certify a complete personal duel
or LOAD. Reopen the game to load the new code; installing the files
does not change the code already loaded in the open duel. ZIP only when requested.
