# Monster Effects 0.27.1 — v0.2.1-preview.1 / API 10

Shadow Ghoul keeps its bonus after attacking or defending, including when it
destroys the other monster. The engine recreates the survivor's record with the
printed ATK during battle; the new notification reapplies the contribution
before handing that record back to the engine. It is not a new activation.

It also receives the bonus while Set. The count keeps following its owner's
Graveyard, but the visual notice waits for the reveal. This way, the battle
calculation already finds the increased ATK. The hand forecast and the
evaluation by both AIs keep working, without physically changing hand cards.

Princess reuses the same native LP recovery animation, showing the damage with
a minus sign and a red number. Positive recovery stays green. The separate
damage text was removed. The negative variant's number and color are borrowed
during the presentation and restored afterwards, if they are still the
borrowed values; particles and movement remain the originals.

**New/reused structures:** `record_rebuild.c` and the optional
`record_rebuilt` callback in the effect registry. Shadow reuses the Graveyard
count, the independent ATK contribution and the feedback control.
`MonsterEffects_TryLifePresentation` becomes the common helper for recovery
and damage; it uses request 5 and `DuelEffect5Config` exported by the SDK. The
damage buffer keeps size/version 2: a named union stores the color during the
animation or the counter during the pause, phases that do not overlap. The
extra borrow bit distinguishes old states that only stored the number.

**Findings:** a stable physical identity does not mean intact stats.
`Duel_SetupCardRecord` can erase a contribution while keeping the same pointer.
In the native table, variant 6 also stores a positive `500`: the earlier
requirement to find `-500` wrongly triggered the fallback. The exported table
and the earlier address match in this build; the failure was the value check.
The request's `field_1A` field is replaced with `-1` after initialization:
diagnostics must read the variant from the workspace to identify the animation.

**Validation:** twelve controlled suites passed, covering rebuilds with the
same identity, both sides, Set/reveal, no repetition while idle,
equipment/DEF, disabling, forecast/AI and earlier regressions. Isolated tests
on the official executable, build `bb4c362f`, prepared cards/Graveyard to
exercise real engine battles: 0.27.0 rebuilt survivors with 1600; the fix kept
2100 or 2300, depending on the Graveyard. They included Set/reveal, defense and
the player's attack destroying the opponent, with ATK preserved.

The native renderer showed a green `+500` and a red `-1500`. The full case
ended with LP 8500/6500 and restored the presentation table. The damage was
queued by a diagnostic; Princess's count/activation with 0–5 opposing cards
was verified in the controlled code tests. These native cases use QA sources
only in isolated profiles, without including them in the package. They do not
certify every card, audible sound, LOAD in a duel or the earlier Trap
Master/Mask review.

Install into the same requested preview folder, with a backup of 0.27.0. Close
and reopen the game to load the new object. The full ZIP includes Monster
Effects 0.27.1 and the separate AI Hard Mode 0.1.3 folder, optional and off by
default.
