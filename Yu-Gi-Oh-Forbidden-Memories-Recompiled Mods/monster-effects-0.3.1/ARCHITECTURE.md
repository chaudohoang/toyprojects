# Monster Effects architecture

Card files describe rules. Shared modules own game bookkeeping.

## 0.32.0: Spell actions, physical departures and conditional battle bonuses

`spell_actions.c` shares Spell category matching (Magic/Equip/Ritual), safe
GY recovery and Set-backrow selection between Faith/Mask and Ninja/Trap Master.
The reveal queue still picks a Set card without consulting its hidden type;
it decides whether to destroy only after the existing camera reveal.

`graveyard_departures.c` holds the last stable field census by physical combined
Deck entry in `field_deck[80]`. Each int packs card ID above bit 5 and slot+1
below it. Comparing IDs catches a fusion result replacing the same field/deck
record; changing only slots does not trigger. Actual hand membership excludes
returns; phases 7/8/9 do not interpret temporary deactivation as a departure.
The shared buffer is v6/2740 bytes; real LOAD remains unvalidated.

LP damage accepts totals up to 32760 in units of ten. Presentation stays one
request per amount, while application chunks <=2550 through the exported
retail final handler, restoring borrowed context synchronously. Consequently
other damage observers see two events for 5000, not one aggregate event.
Paired losses reserve both entries or neither, and encode the second source
record negatively to skip a duplicate activation. Positive recovery credits
LP immediately and lends request 5's variant-1 number for the actual gain.

Insect scopes an extra star adjustment to the current attacking pair in
battle steps 3..5. Native request 14 animates the climb; the post-scene callback
removes the ATK-only part from display DEF (`field_38`), retaining the original
positive star component. Physical stats/equips never change. The existing
damage-calculation zero override wins over this bonus. Normal AI attack
comparisons score only revealed targets; Hard Mode uses the optional scalar
`battle-attack-v1` service after enemy redaction. No aggregate ABI crossing.

Hoshiningen composes raw-ATK contributions on all face-up field monsters,
refreshes after native rebuilds, and adds the current aura to the existing
prospective stat service for every monster. Its own prospective +500 is added
only for a future play. No global CalcCardStats hook or Fusion Helper changes.


## 0.30.1: source transitions and circular counters

New marks queue transient source bits in the existing delayed module. Stable
field/End Phase updates reconcile targets and options, wait for native requests
and other presentations, then invoke the existing large-card transition one at
a time. Both sources in one battle cannot overwrite each other's transition.
Field decisions wait while these presentations are pending/active; the engine's
request/scene updates continue. Reset drops presentation bits without replaying
registered marks; no gameplay state format or additional hook was introduced.

Counters reuse read-only camera projection and viewport. A central digit
is surrounded by compact circular scanlines drawn with the existing fill API.
The colored rim follows remaining fifths/halves using integer end vectors and
clockwise quadrant/cross-product checks. Expired segments become gray.
No textures or GTE state changes are needed. Zone is gold; Steel is pink/red.

## 0.30.0: physical targets, delayed End Phase and projected counters

`delayed_destruction.c` stores physical global deck index plus current card ID,
deadline and origin turn stamps in the registered v4 buffer (2100 bytes).
Twenty entries cover two different marks on each of ten field monsters. Same-rule
repeated attacks retain the earlier deadline. End Phase is processed once per
side/rank-turn stamp, excluding the originating turn. The existing turn-switch
wrapper waits for due targets and the native destruction queue before swapping.
The ordinary post-damage event already emits both combatants, allowing direction
checks without new battle hooks, including revealed Set Steel and source death.

`QueueGuardedDestroy` extends the existing presentation queue with an optional
transient predicate. Target identity and effect validity are checked before
destruction, allowing cancellation. Source disappearance does not cancel a mark.
Removal clears marks before the underlying field record is released; temporary
battle deactivation and reconstruction preserve them. LOAD preserves registered
deadlines/stamps and clears only transient queued bits, so due targets can requeue.

`delayed_counter.c` projects signed world x/z on the field plane through the
cached native camera matrix; it never modifies GTE state. An overlay uses the
native viewport and menu font units, with cache signatures including projected
position. These world coordinates cannot be treated as unprojected screen x/y.
The current AI planners resolve the effects normally but gain no new strategic
future-destruction model. Existing LOAD limitations remain; see release notes.

## 0.29.0: silent name-based ATK/DEF and forecasts

`field_names.c` queries field presence/face-up status, retaining temporarily
deactivated combatants until their display is removed, and normalizes full-width
Latin names for ASCII substring matching. Canonical Harpie Lady/Sisters IDs
survive game language packs; explicit mod names follow their own matching rule.
`SetDefenseContribution` mirrors owned base-ATK contributions. Pet's rebuild
callback applies both base stats before the caller restores equipment modifiers.
Its continuous update refreshes battle base panels after a Set Harpie's reveal,
without borrowing flags or guardian-star values. No presentation calls.

Projected stats now include an optional DEF callback appended to definitions
and to the scalar `projected-attack-v1` service. The version and old prefix
remain intact; Hard Mode 0.1.4 checks size before reading the tail. Hand rendering
and selected text use copies. Native future-card snapshots and scoped combo
queries include both stats, without reprojecting actual field cards or hooking
CalcCardStats/GetTerrainBoost. Forecasts use the current field, not a complete
simulation of Harpies consumed by future fusion materials. See release notes
for controlled/native evidence and remaining LOAD/personal-duel limitations.

## 0.28.0: scoped battle ATK and once-per-turn defense

`damage_calculation.c` hooks comparison and battle ATK, scoped by the existing
battle wrapper only across the actual state-3 resolution. Native code advances
to state 4 before invoking comparison. The defender receives DAMAGE_CALC with
saved pre-attack visibility; temporary OCCUPIED removal and later Set reveal
must not change eligibility. A scalar override replaces final ATK after terrain,
equipment and guardian stars, without changing any card record. Only the battle
display borrows zero. Native 3D state 5 replays the resolved comparison, matched
to both physical cards, because it reconstructs records and compares again.

`turn_uses.c` maps the local deck index plus owner to 80 physical entries. Turn
changes clear uses; counter/active-side stamps also handle resumed states. The
same physical copy moving slots retains its use. `guardian_defense.c` supplies
one rule to three individual effect registrations. `effect_state.c/.h` register
one pointer-free v3 buffer containing the unchanged LP-queue prefix, turn uses
and resolved exchange. Registering a second buffer would replace the first in
the host. LOAD resets only transient calculation scope, preserving restored uses
and replay result. Older quick states fail the host's version/signature checks.
Native prepared Sanga save/load resumed in the same session and across a restart.
Recorder checkpoints at a different point crashed across restart with both the
previous production 0.27.2 and 0.28.0. The root cause is unresolved; this state
design and the successful case do not certify every LOAD path. See release notes.

## 0.27.2: silent continuous Shadow ATK

Shadow no longer calls field activation or stat-change queues. Its visual latch
was removed, so entry, reveal, reconstruction and actual GY changes are silent.
Shared ATK contributions, the record-rebuilt callback, projected hand stats and
both AI integrations remain in use. No new reusable presentation structure.

The physical-card census now holds its last stable value across phase-4 states
2 (CPU), 5 (card use) and 6 (confirmed monster play), as well as card effects,
placement, battle and field reconstruction. Native hand confirmation removes
cards before placing them, so this interval cannot mean a completed discard.
Stable field phases reconcile the real GY again. A prepared native 0.27.1 run
reproduced false 500 -> 600 -> 500 during placement; controlled regressions
cover both owners and preserve genuine completed GY changes.

## 0.27.1: native record reconstruction and shared LP presentation

Historical Shadow feedback policy below is superseded by 0.27.2; LP behavior
continues to use the common native recovery/damage presentation.

`record_rebuild.c` chains `Duel_SetupCardRecord` and dispatches the optional
registry `record_rebuilt(index)` callback only for field monster slots, decoding
both CPU index formats. Native battle cleanup rewrites printed ATK with the
same physical data pointer. Shadow clears only its contribution bookkeeping and
reapplies silently before returning; the caller then restores flags/modifiers.
Feedback runs in the ordinary post-pass, after Set/position flags are final.
Set Shadow already owns its ATK bonus; only its feedback waits for face-up.
Neither record creation nor repeated cleanup announces a second activation.

`MonsterEffects_TryLifePresentation` supplies request 5 to recovery and damage.
Damage uses native variant 6 with a signed number and red number colour in the
exported `DuelEffect5Config`, restoring both only while they match the loan.
Positive variant 1 remains green. The custom LP text overlay is retired.
Retail variant 6 stores POSITIVE 500; the former -500 validation was incorrect.
The SDK symbol resolves to the same address formerly used in this build.
The named phase-data union retains the registered state-v2 layout: saved colour
during request 5, pause timer afterwards. Borrow bit 2 is absent in old states.
Initial setup and battle cleanup simulations, actual prepared native battles,
and native signed/red number captures passed. Native LOAD/other effects/audio
remain outside this validation. See ATUALIZACOES-0.27.1.md.

## 0.25.0 / v0.2.1-preview.1 / API 10

### Historical damage presentation in 0.26.0 (superseded by 0.27.1)

Princess now uses recovery request 5, negative variant 6, with an s32 number
at `0x8015B4BC + 6 * 0x24 + 0x1C`. This reuses the explicit signed bouncing
number presentation without changing positive recovery. An unrecognized bank
uses the existing host overlay for 60 updates before LP is applied; its stage
and timer are part of the registered queue (state version 2). The old request
6 / s16 description below is historical.

`MonsterEffects_GraveyardCount` is a read-only physical-card census, excludes
hand/field/undrawn cards and includes Sangan-searched cards beyond the cursor.
Shadow Ghoul reuses the existing independent ATK contribution and stat visuals,
so its recomputed bonus preserves equipment and DEF. Its entry in the common
registry automatically participates in continuous updates and list E markers.

- `life_damage.c` is a reusable pointer-free, registered FIFO for variable
  effect damage (multiples of 10, up to 2550). It serializes source art, field
  activation and native damage requests before applying LP through the final
  stage of `DuelEffect_ApplyDirectDamage`. Borrowed native context is restored
  synchronously; borrowed retail splash numbers are restored only if unchanged.
  An EFFECT BEFORE subscriber delays decisions without stopping requests.
  LOAD preserves accepted damage and resumes the transient source presentation.
- Princess consumes only API-10 MONSTER SUMMON events. Its generic backrow
  counter includes Set Magic/Trap/Ritual/Equip and snapshots amount/target.
  The shared hand-action execution boundary lets either CPU planner play its
  individual Princess face-up when it can damage opposing backrow.
- Versago reuses the substitute registry and all existing resolution/planning
  paths. That registry now supplies preview labels, B/G/V markers and the
  enabled mask used to invalidate cached advice.
- `MonsterEffects_CardEffectStatus` queries the common effect registry for
  implemented/enabled status. `card_list_effect_marker.c` uses only the actual
  Chest/Deck draw callback and never writes collection or name data. Its E is
  aligned with card IDs, outside names and New!, and uses native graphics.
  Packets are prepended: submit badges before original rows to draw them last.

The official SDK build, controlled fixtures and actual list captures verify
these separate layers. Full duels with Princess/Versago and LOAD during the
real damage animation remain unverified. See `ATUALIZACOES-0.25.0.md` and the
workspace's root observations for version-specific exports and ABI limits.

## Existing reusable layers

- `flip_tracker.c`: detects summon and FLIP transitions. FLIP activations enter
  a persistent FIFO queue as soon as the card is revealed, so they still
  resolve after battle destroys the source. The queue waits for a stable duel
  phase and serializes the shared large-card presentation. Its reusable battle
  bridge keeps a per-battle latch for set participants, then captures the
  defender at the destruction boundary even when native combat replaces its
  field record before removing it.
- `effect_common.c`: field queries, stat clamping, hand operations and unbiased
  random selection from the remaining Deck, derived Graveyard or field zones.
  The Graveyard view uses each physical Deck card's unique index: a drawn card
  absent from both hand and field is in the Graveyard. Recovery therefore
  cannot duplicate a card and needs no permanent side table.
- `field_activation.c`: queues the native field activation marker.
- `field_actions.c`: delays field actions until their source/target markers
  finish, validates target identity and performs effect destruction.
- `stat_change_visual.c`: queues signed changes over affected field cards
  without exhausting the game's request pool. Penalties use the retail
  number effect; bonuses use the shared rising green `+value` overlay because
  the retail effect always presents that number as a reduction.
- `stat_colors.c`: colors only the ATK/DEF digit submissions while each field
  card is drawn, based on effective versus printed values. It temporarily
  enables RGB modulation for those glyphs so rotated Defense Position cards
  retain the same colors. An orientation-independent fallback associates a
  stat glyph with the live field object's coordinates when the rotated-card
  renderer bypasses the normal card-frame hook. Projected Defense Position
  glyphs tint both SpritePrim and the prepared POLY_FT4 color because that
  rendering path consumes the polygon color.
- `monster-effects.c`: owns game hooks and the native large-card activation
  visual. Effects call `MonsterEffects_ShowActivationCard` instead of
  implementing their own presentation.
- `effects_registry.c`: lists every configurable card effect.
- Registry entries use trigger masks, so one card can share one handler across
  FLIP, turn and other events without duplicate registrations.
- The dispatcher routes card-bound events by card id before invoking handlers
  or starting the automatic FLIP presentation.
- Stat contributions track only the bonus owned by one effect, allowing that
  bonus to be removed or reset without erasing modifiers from other cards.

## Rule for new cards

An effect file must not manipulate hand layout, combined Deck indices, random
selection, field-slot ranges or stat limits directly when a shared helper can
perform that operation. If a new mechanic will be used by more than one card,
add it to the shared runtime first and keep the card file declarative.

## Next runtime refactor

The hook layer still calls Sangan, Kuriboh, Wicked Worm Beast and Castle by
name. Before adding more cards with those triggers, replace those direct calls
with generic events:

- `ON_DESTROYED`, including destruction reason and previous owner/slot;
- `ON_BATTLE_DAMAGE`, allowing an effect to replace or reduce damage;
- `ON_TURN_START` and `ON_TURN_END`;
- `ON_LEAVES_FIELD` and `ON_RETURNS_TO_HAND`;
- one activation queue for card visual, field markers and delayed resolution.

Each registry entry should carry its card id, trigger mask, timing/priority and
handler. The dispatcher can then select only relevant effects and resolve them
in a stable order. This will let multiple effects react to the same event
without adding another card-specific branch to `monster-effects.c`.

## Planned reusable actions and selectors

- selectors: owner/opponent, face-up/down, monster type, ATK range, field/hand/
  Deck and random matching card;
- actions: draw/search, discard, destroy, return to hand, change position,
  add temporary/permanent stats and prevent battle damage;
- conditions: hand capacity, source still face-up, once per turn, duration and
  destruction reason;
- presentation: show source card, mark source/targets, wait for animation and
  then resolve the action.

This keeps future card implementations small and makes shared mechanics easier
to test without changing unrelated effects.

## Ordered Fusion substitutes

`fusion_substitute.c` owns a reusable ordered-material rule table. The player
rule is gated by a `DuelScene_UpdateCardPlacement` hook that distinguishes the
last physical monster in the Fusion queue from an earlier monster.
The native queued DisplayObject.field_68 type permits trailing non-monsters.
Only when placement reaches that last monster may the `MEMORIES_EVENT_FUSION`
subscriber replace the incoming registered substitute. Earlier copies remain
ordinary materials, even when both registered IDs match. The registry contains
258 Beastking and 109 Goddess with independent settings. The pure
resolver scans all live monster IDs with `CardRules_Fusion`, then ranks valid
monster results by printed ATK, printed DEF, result ID and material ID.

CPU Fusion search uses `Ai_CompleteFusion` and `AiScript_FindBestCombo` hooks.
The latter supplements the actual native opcode after its normal pass, with
physical hand masks independent of field slot indices. It respects the search
budget, exclusion sets and combo terminator space, restores temporary depth/path,
and updates the result register when a substitute path wins. It catches native
limits below three that skip hand-root recursion and the field-root same-index
hand exclusion. Native scripts and hand records are never rewritten.
The recursive hook adds
the substitute wildcard result as a last-monster option, with a separate
compatible-equipment suffix search, then runs the original
AI search unchanged so the physical substitute card can still be considered as
an ordinary intermediate material where normal Fusion rules allow it.

The placement hook and Fusion subscriber are registered only in scene phase 7
while a substitute rule is enabled. The existing `DuelScene_Update` wrapper
synchronizes them before and after the scene callback; settings/load callbacks
also synchronize them. Leaving placement removes both, including after a state
load. The stock helper's phase-4 custom-rule checks therefore see neither our
subscriber nor our placement hook. No stock helper, native executable, global
helper setting, or physical hand record is patched for previews.

`fusion_preview.c` / `fusion_preview.h` provide a reusable pure planner with a
last-monster callback. A shared whole-queue evaluator identifies that monster
before resolving the entire physical order. Local `MonsterFusionCore_Step`
handles ordinary steps and equips after substitution. Each candidate queue is
rebuilt, preventing any wildcard from feeding a later physical monster.
The terminal-filtered plan/toward functions select only routes actually using the
special rule, even if an ordinary route would be stronger or shorter.

`fusion_helper_bridge.c` reads the same real hand records and selection order as
the official helper. It draws a compact Beastking/Goddess row below the native
normal preview through API-4 overlays. Its label and B/G badge prefix use the
actual advised/selected last monster, even with equipment at the end. Text uses the host's 13-pixel scale unit,
matches native helper box geometry, and caps scale at 3 (badges 2). Badges sit
over artwork rather than ATK/DEF. Independent enabled states are snapshot inputs. It reuses `CardRules_Fusion`, `CardRules_Equip`, live
terrain, equip bonuses, stat caps and the gameplay substitute resolver. A
pointer-free input snapshot caches plans; material results are memoized only
within one rebuild. Settings/load events invalidate the snapshot. New hand,
selection, terrain, card count and limit values also invalidate it. The native
helper's safeguards for other mods remain in place, and arbitrary foreign
gameplay callbacks are never speculatively dispatched by this planner.


## Portable preview ABI

`fusion_core.c/.h` preserve the official MIT pure Fusion algorithm locally.
No FusionRules callbacks cross from ELF mod code into native Windows planners.
The ELF i386 card callback returns its aggregate with `ret $4`; Windows i386
callers clean that hidden argument themselves. A native Fusion_Step/Fusion_Plan
invoking an ELF callback corrupts the stack. Crash-30284 and the isolated actual
SDK ELF / Windows-host regression reproduce this failure; identical-compiler
source tests alone did not expose it. Calls to card tables/terrain remain scalar.
Core caps are local too, so special advice cannot change the native helper's caps.
When updating the official algorithm, keep parity tests and both ABI regressions.

## Optional AI Hard Mode planning service

`fusion_substitute_api.h` defines the versioned API-4 service
`monster-effects:fusion-substitute-v1`, published with host->provide. Consumers
find it at decision time, so neither initialization order nor a mandatory
dependency is needed. It returns a scalar result ID for a pure terminal-only
last-monster query and checks the live applied/master/individual settings on every query.
No guest pointers, state writes, RNG or aggregate returns cross mod boundaries.
The service stays registered when the provider is disabled, but then answers 0.

The local AI Hard Mode adapter obtains this service with host->find and passes
it as HmRules.terminal_fusion. Fusion search scores the special endpoint with
its original tactical policy, material cost, terrain and guardian stars. Only
the ordinary combination may feed general recursion. Wildcard results may
feed only the separate equipment suffix search, never another monster.
HmRules.equip_bonus reads the actual configured equipment bonus through the
adapter, while portable fixtures without it retain the previous fallback. Pending selections retain the
real hand/deck slots. A 128-entry result cache is cleared at each Run decision,
including after loads/settings changes; no cache is persisted in saved state.
The original AI path retains the existing FindBestCombo/CompleteFusion hooks.

At a 1893x1435 viewport, header scale now rounds upward from 34/13 to 3, and
badge scale independently follows the native badge font (2). It previously
used 2 for the header and 1 for the badges, explaining the tiny user screenshot.

## Prospective ATK without disabling the native Fusion Helper (0.27.0)

An optional registry callback supplies a prospective face-up ATK bonus by owner.
`projected_stats.c` exposes it as `monster-effects:projected-attack-v1`, a scalar
provide/find API. The provider checks applied/master/individual settings.
Hand drawing uses a local record copy and a tightly scoped first decimal encode
(ATK, then unmodified DEF). Selected-card text stages its projected ATK immediately
before creating the native text box. Physical hand/deck state is unchanged.
Stat colors use the same projection. No hook is placed on CalcCardStats or
GetTerrainBoost: both are explicitly guarded by the native Fusion Helper.

Native AI snapshots add the bonus only to prospective hand/deck entries, leaving
field snapshots alone. Combo/recursive scopes project GetBaseCardStat only inside
AI searches, so real card initialization stays printed. These wrappers chain after
the substitute wrappers. Hard Mode 0.1.3 projects its own metadata for hand/fusion
results and hand preservation, while field/enemy snapshots use real stats.
The common CPU execution boundary selects face-up for a single projected monster.

Shadow uses a census cached across transient battle/placement/presentation phases
and an independent physical-identity/semantic-bonus feedback latch. Rebuilding a
contribution is not a new activation. Neither cache nor latch replaces the shared
ATK contribution or queue. Idle and transient-rebuild regressions pass; exact
root cause in the user's running duel and LOAD during these effects remain unverified.


## Direct attacks and reusable delayed rules (0.31.0)

`direct_attack.c` reuses the field hook to intercept only a confirmed genuine
empty opposing Monster Zone for 387/397/398/422. Native cursor readiness is
run once. The commit saves flags/stat/DEF modifiers and stages only the source
with a null defender. Native battle owns damage, traps and cleanup; no hidden
opponent or hand record is changed to counterfeit an empty board.

An AiScript_Run hook supplements only final normal field attacks/end decisions.
The optional scalar `monster-effects:direct-attacks-v1` service lets the Hard
Mode planner enumerate actual empty slots; `ai-hard-mode:direct-planner-v1`
lets the normal supplement yield to an active Hard planner, independent of
load order. Provider local keys and consumer qualified keys are distinct.
As of 0.31.1, direct attackers have no post-damage visual handler. Its transient
pending state and field/turn wait gates were removed together. Native attack
selection, damage and scalar AI services remain. Wodan also uses only its
ATK contribution; field markers/stat-change feedback are no longer queued.

Swordsman uses the shared delayed rule table for ID/steps/color/setting and
stable visual bits. 30 marks cover three sources and ten physical targets;
registered gameplay state is v5, 2420 bytes. Presentation stays outside the
saved state. Machine King uses face-up type census and independent ATK
contributions, existing rebuilt/forecast callbacks and no visual activation.
Its prospective face-up entry includes self; physical hand records stay printed.

## Equipment effects (0.33.0, API 10)

The host's PC Tables functions are exported for calls but lack patchable game
function entries in build bb4c362f. Hooking Tables_EquipBonuses is rejected at
mod init; a successful build alone cannot validate that approach.
CompleteEquip observes the final native equip climb edge around SceneUpdate,
then stores Maha's +500 as stat_modifier +500 / defense_modifier -500. It also
updates native displayed stats and Reverse Trap bookkeeping. It neither hooks
placement nor broadcasts an EQUIP event, so the native helper remains active.
No equip-count state is needed; each successful operation contributes once.

Pure EquipBonuses mirrors native signed modifier limits and independent DEF.
The local fusion core now uses FusionRules.bonuses and defense_modifier already
present in the API10 SDK. The optional scalar/pointer-output equip-bonuses-v1
service avoids crossing ABI with a struct return. Hard Mode uses it for all
equipment scoring paths. Native AI gets a bounded physical-slot suffix search
for Maha. An existing separate overlay predicts Maha equips below the original
helper, whose habitual numbers remain untouched. Both previews are read-only.
Gameplay state remains v6/2740 bytes. Actual native equipment/battle verified;
mid-effect LOAD and prior save-state migration remain unvalidated.

## Chest effect filter (0.34.0, API 10)

`card_list_effect_filter.c/.h` adds an eighth Chest-only ORDER choice, E,
with custom mode 10. The original sort gets mode 1 and the full population,
then a stable partition moves registered, available effect rows to the front.
No physical row, ownership flag, quantity, or Deck entry is discarded.
Normal Deck sorting and seven choices remain native. The shared effect-status
lookup includes disabled definitions, so no separate card-ID table is needed.

`row_count` bounds the filtered page; `sort_row_count` keeps every physical
row for sorting and transfers. Navigation temporarily uses the visible
denominator. Native menus always build eight slots, including an empty list:
masked padding is restored immediately after text creation/drawing, and active
selection rejects padded rows. Future browser views may reuse FilterRowVisible
and DrawFilteredList. This UI workspace is not registered gameplay state.
The eighth E uses a 16-pixel slot after the seven native 18-pixel icon steps.
Square is still native confirmation; no new input binding or AI service.
PC CardBrowse traverses raw rows without ActiveCardID. A game-function hook on
DuelEffect_UpdateCardViewerState temporarily gives that traversal the true
matching count, restoring the list's eight-slot bound on return. The fixture
uses the exact official cursor traversal; native single-card browsing was
also verified. The PC CardBrowse function itself is not patched.

27 fixture suites and isolated native rendering/restore/transfer/disabled
scenarios passed. Installed full boots test normal and optional Hard mode.
No full personal session or LOAD certification is implied.

## Persistent Swords and presentation serialization (0.34.1, API 10)

`native_request_busy.c` centralizes short presentation workspace ownership.
ACTIVE is lifetime, not exclusivity: Swords id 0x15, initialized and NONBLOCKING,
persists across turns and its renderer ignores request->buffer, using separate
D_80010000+0x2800/+0x2880 storage. All other active requests still block,
including id 0x12 initial Swords and NONBLOCKING short markers. This explicit
exception is scoped to API10/bb4c362f; do not ignore NONBLOCKING generically.

Marker, recovery, damage, destruction and delayed activation queues share the
gate. Owned request completion checks remain unchanged. No gameplay state or
AI protocol changes. The live duel showed phase10/side1, timer0, pending_count1
and sole native request id21/flagsE0/count2; native blocking status was zero.
Old code reproduced that circular wait; fixed native scenarios advance while
Swords remains active and later expire through the original turn coordinator.

## Counted effects and Deck/attack boundaries (0.35.0, API 10)

`counted_stats.h` holds independent owned ATK and DEF contributions and refreshes
the real battle stat panels. Muka and both Battleguards use it; native record
rebuilds reset/reapply the contribution rather than overwriting external boosts.
Muka freezes its census during native hand commitment/placement reconstruction,
and projects real hand size minus its own play. Complex future hand changes
in fusion/effect sequences remain outside the forecast contract.

`deck_actions.c` adds validated, deduplicated real-hand counting, optionally
using the scalar Dual Play 0.5.8 service; search thresholds share a printed
ATK/DEF predicate. Milling advances the actual cursor and uses the existing
flags_04 high-bit tombstone. GY recovery now includes consumed slots beyond
the cursor. Held/field cards are excluded. Native future snapshots compact
only the unheld tail; physical deck_index stays intact. `deck_window.c`
normalizes high bits after the native/Hard/Dual Play materialization chain.
A swapped held card returned to Deck is live, while a new held card in an
undrawn searched slot remains excluded from future draws. Hard 0.1.8 counts
only eligible future records and rejects stale consumed selections.

`attack_rules.c` appends a pointer-free physical-card attack ledger and
per-owner grant turn to state v7/3416 bytes. Committed attacks include direct
and trap-interrupted attempts. Dark Elf reserves one native red LP loss before
Battle initializes; zero LP enters the retail conclusion without striking.
Weather expires Swords via the retail negative field_1A, with the affected
side's pointer/counter. USED flags reopen once after attack one, remain set
after attack two, and retain counts for attacks before the grant. Next-turn
grants survive the phase-10 side switch before phase-2 counter increment;
expiration uses modular elapsed owner turns, including 255-to-0 wrap.

The generic FLIP bridge excludes spell/camera reveals; native battle reveals
have their durable queue, including a destroyed defender. Return actions
revalidate physical identity/capacity at resolution and suppress destruction
triggers on both a successful return and the user-defined full-hand GY send.
The stable departure census still detects an actual GY send for Immortal.

Prepared native and controlled verification is recorded separately. Full
personal-duel and LOAD migration remain unvalidated. ZIP is not generated.
