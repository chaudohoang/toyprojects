# Current version: 0.37.1 (YFM Re-Decomp 0.3.0 / API 12)

Fixes a false field-to-GY event while confirming an Equip from the hand.
Immortal of Thunder no longer loses 5000 LP for its temporary native field
deactivation. The shared presence check keeps counted stats, delayed marks
and attack restrictions attached to the physical queued field target;
actual removal/return/fusion continue to use their existing rules.
Persistent state remains version 9. Restart to load the updated objects.

Author: **jonasfelix92**. See [ATUALIZACOES-0.37.0.md](ATUALIZACOES-0.37.0.md).
Adds Greenkappa, Morphing Jar, Little Chimera, Penguin Soldier, Bladefly,
Electric Lizard, Hourglass of Courage, Witch's Apprentice, Queen's Double,
Invader of the Throne and Mystical Sheep #1. Each has an independent setting
and the existing Chest effect marker/filter.

Morphing Jar draws up to five remaining Deck cards without declaring a loss
from this effect, using only physical hands. Optional Dual Play **0.5.9**
restores its temporarily hidden real cards first via a size-checked optional
tail of `dual-play:real-hand-v1`; old count consumers remain compatible.
Normal AI and our shared Hard Mode remain supported.

New reusable pieces: distinct field targets; physical identity independent
of controller; queued control exchange with original-owner return/GY;
per-card deadlines and original-stat stages; physical hand discard/refill.
Continuous auras are silent; attack restriction uses a red prohibition
symbol. Original-stat changes preserve equips and terrain.

Restart and start a new duel: persistent mod state is now version 9.
Both `monster-effects.o` (i386) and `monster-effects.aarch64.o` (Android ARM64)
are included. ARM64 build/import checks do not certify Android gameplay,
touch or visual presentation. Historical notes follow.

Hane-Hane: pending field actions pause new field decisions and wait for native battle reconstruction. Controlled regression and prepared native combat passed; the exact personal-duel failure remains unconfirmed.

Targets **YFM Recompiled v0.2.1-preview.1 / API 10**, build bb4c362f.
See [ATUALIZACOES-0.35.0.md](ATUALIZACOES-0.35.0.md): 11 new effects,
50 effect cards, silent counted stats, shared attribute forecasts, safe Deck
consumption and Weather Report's two-attack turn quota.
Optional AI Hard Mode 0.1.8 filters consumed future Deck cards. Dual Play 0.5.8
adds a read-only real-hand count for its category-filtered CPU second play.
The normal AI remains supported. Restart the game to load updated modules.
The Chest E marker/filter and the persistent-Swords fix from 0.34.1 remain.
Prepared native scenarios and controlled tests are separate from full duel
and LOAD certification; see the release notes and tests/installation report.
Historical notes below describe earlier versions.

# Monster Effects

One mod that collects the monster effects added to YFM Re-Decomp.

## Player settings

Open **Game > Mods > Monster Effects**. The master option enables or disables
all implemented monster effects. Every monster we add also receives its own
boolean option, enabled by default, so it can be disabled without turning off
the rest of the mod.

## Source organization

Each monster effect lives in its own `effect_<name>.c` file. The file exports a
`MonsterEffectDefinition`; `effects_registry.c` lists those definitions. The
same effect's `setting_key` is declared as a boolean option in `mod.json`.

The shared `MonsterEffectContext` provides common triggers such as summon,
flip, attack, battle result, destruction and turn start/end. As each effect is
implemented, only the game hooks required for that behavior are added to the
core mod.

## Implemented effects

- **012 Swamp Battleguard** — gains 500 ATK for each **554 Lava Battleguard**
  controlled by the same duelist. The bonus is calculated dynamically, affects
  ATK only, and is capped at the game's normal 9999 stat limit.
- **023 The Wicked Worm Beast** — a face-up copy returns to its owner's hand
  at the start of that duelist's end-of-turn switch. The hand stores the
  original deck index, so the next draw phase rebuilds its visual cards and
  fills only the remaining slots. With five cards already in hand, the monster
  remains on the field because the game's hand has a hard five-card limit.
- **040 Dragon Piper** — while a face-up copy is on either side of the field,
  all face-up Dragon-Type monsters on both sides are changed to Attack Position.
  The effect is checked continuously, including after a Dragon is flipped or
  summoned. Turning the setting off stops enforcement; it does not undo a
  position change that already happened.
- **083 Castle of Dark Illusions** — when it enters the field face-up, every
  face-up Zombie on either field gains +200 ATK/DEF immediately. A face-up
  Castle also gives the Zombies currently on the field another +200 at the
  start of each of its owner's next four turns. Applied bonuses stay with those
  monsters until they leave the field. Multiple Castles apply independently.
- **084 Reaper of the Cards** — when it enters the field face-up, chooses one
  random face-down Magic or Trap in the opponent's back row and destroys it.
  The source and chosen target
  receive the native field activation marker before destruction. Its large
  card uses the same expanding and fading activation presentation as Sangan
  and Kuriboh. Equip and Ritual cards are not eligible.
- **099 Pumpking the King of Ghosts** — gains +100 ATK/DEF while a face-up
  Castle of Dark Illusions is anywhere on the field. At the start of each of
  its owner's next four turns, it gains another +100 ATK/DEF. If no face-up
  Castle remains, every bonus contributed by Pumpking's own effect is removed
  and its four-turn counter resets.
- **235 Wodan the Resident of the Forest** — while face-up, gains +100 ATK for
  each face-up Plant-Type monster on either side of the field. The bonus is
  continuous and updates as Plants enter, leave, are revealed or are set
  face-down. It changes ATK only and preserves terrain and other modifiers.
- **256 Dimensional Warrior / D.D. Warrior** — after damage calculation when
  it battles another monster, both battling monsters are destroyed. Normal
  battle destruction resolves first; the shared post-battle action then
  destroys whichever member of the pair is still present on the field.
- **258 Beastking of the Swamps** — when it is the last monster added to a Fusion
  sequence, it substitutes for the monster material that gives the accumulated
  monster its weakest direct Fusion result. Strength is deterministic: printed
  lowest ATK first, then lowest printed DEF, then lower result ID and material ID. Earlier substitutes remain
  their real card identities, including mixed pairs and identical copies.
- **109 Goddess with the Third Eye** — shares Beastking's terminal substitution
  rule, with its own setting and Orange frame. Only the last monster activates; compatible equipment may follow.
- **102 Mask of Darkness** — on FLIP, chooses one random Trap in its owner's
  Graveyard and returns that physical Deck card to the hand if a slot is free.
  Its activation uses the shared expanding and fading large-card presentation.
  The same handler works for the player and the AI.
- **048 Sangan** — when destroyed in battle or by a card effect, searches the
  remaining deck for one random monster with printed ATK of 1500 or less and
  puts it in its owner's hand if a slot is available. That deck slot is marked
  as consumed so a later normal draw skips it. The effect does not fire for
  fusion material, tributes or other placement cleanup. When a monster is
  actually added to the hand, the game's large Sangan card appears and fades
  away.
- **058 Kuriboh** — when the attacking monster would deal battle damage to
  the defending duelist, one Kuriboh is discarded from that duelist's hand
  and the damage is reduced to zero. The battle still resolves normally, so
  a monster can still be destroyed. The game loads its own large Kuriboh card
  and displays it over the battle, then expands and dissolves it using the
  same two-copy transition as a spell card. This also works for the
  AI's hand.

The native card display uses a third effect resource slot, leaving the
attacker and defender art in their own slots. Loading waits until the game's
file transfer is idle. After the card is drawn for 30 frames, the game captures
it and uses the same two expanding, fading display objects as a spell card.

Field activations use the same effect request (0xC) that Stop Defense places
over field slots. The source and affected cards light up for Castle and Dragon
Piper; Swamp Battleguard lights up when its Lava bonus becomes active or grows.
Wicked Worm Beast lights up before returning to the hand. Its end-turn switch
waits until the marker finishes (at least 16 frames) so the light is visible
on the card. Markers are played one after another, as Stop Defense does.

When the returned card fills the last hand slot, the mod advances past the
empty draw phase. The original draw routine assumes at least one free slot
and otherwise underflows its vacancy counter.

Continuous effects are synchronized from the duel scene update and do not
hook `Duel_CalcCardStats`. Beastking uses a placement-context hook to detect
the last physical monster of the Fusion queue before its ordered
`MEMORIES_EVENT_FUSION` callback may apply the wildcard result. CPU planning is
handled by `Ai_CompleteFusion` and `AiScript_FindBestCombo` hooks. The latter
supplements native hand/field searches, including two-card hand queues the
native opcode skips, then updates the native result register and combo order.
Only last-monster options use the substitute; compatible equipment may follow,
while earlier monsters remain normal materials. Physical hand contents, script cursor consumption and exclusions are preserved.
The placement hook and Fusion subscriber exist only during actual placement
(scene phase 7). They are removed before hand selection (phase 4), so Monster
Effects does not obstruct the unmodified built-in Fusion Helper's normal
advice. A separate compact row below it shows the best queue whose last monster is
Beastking or Goddess, followed by compatible equipment when useful; its B1/B2 or G1/G2 badges sit over the artwork, separate
from native normal-order badges and printed statistics. Host text uses 13 pixels
per scale unit, and is capped at scale 3 (badges 2). This extra row obeys the
game's Fusion Helper switch and disappears without an enabled substitute in hand. Other mods with
unrelated gameplay rule callbacks retain the native helper's usual restrictions.

The shared flip tracker follows field-card identity through battle's temporary
record reconstruction and dispatches FLIP after the duel returns to a stable
field phase. The log records Castle's flip, initial boost, and each turn bonus.

The original flavor description of each implemented monster is replaced by
its effect text through the mod's card-data overrides.

## Shared effect runtime

Version 0.9.0 started the reusable runtime for future cards. Hand compaction,
adding/removing Deck cards, unbiased random Deck selection, field identity,
face-up/type checks and stat clamping now live in `effect_common.c`. Existing
cards call those primitives instead of maintaining separate copies of the
same bookkeeping. See `ARCHITECTURE.md` for the event-dispatch roadmap.

Version 0.10.0 adds reusable random field selection by side/zone/predicate and
a delayed field-destruction action. The action verifies card identity before
resolution and marks the removal as effect destruction for other effects.

Version 0.10.1 exposes the native large-card activation transition as a shared
presentation API. Delayed field actions can wait for that transition and the
field markers before resolving.

Version 0.11.0 adds removable stat contributions, multi-trigger registry
entries and generic turn-start dispatch. FLIP effects now receive the native
large-card activation presentation automatically from the dispatcher.

Version 0.12.0 adds a shared queue for the retail signed stat-change effect
(effect request 0xD). Castle, Pumpking and Swamp Battleguard use it for their
numeric changes. Field-card ATK and DEF digits are colored independently:
green above the printed value, red below it and their original color when
equal. The visual includes terrain and every active modifier in the comparison.

Version 0.12.1 fixes the stat-color packet hook's mixed calling convention.
Raw-attribute submissions are forwarded untouched; sprite fields are accessed
only while the card-frame renderer has explicitly opened its scoped context.

Version 0.12.2 identifies stat glyphs by their stable texture page and row,
uses full green/red modulation for clear contrast and records one diagnostic
line for modified-stat detection and one for successful glyph recoloring.

Version 0.12.3 keeps modified ATK/DEF colors when a card rotates to Defense
Position by disabling raw-texture rendering only for the eight stat glyphs.

Version 0.13.0 adds a reusable signed stat-change popup. Positive changes are
shown over the affected card as a rising green `+value`; negative changes keep
the retail penalty animation. Queued targets wait for the previous popup to
finish, so field-wide effects show the correct value on every affected card.

Version 0.13.1 detects field stat glyphs through their owning card coordinates
as well as the normal card-frame scope. This covers the alternate renderer used
after a card rotates to Defense Position.

Version 0.13.2 applies modified-stat colors to the projected POLY_FT4 packet
used by Defense Position. That renderer reads its prepared polygon color and
does not use the SpritePrim RGB used by upright cards.

Version 0.14.0 adds a reusable derived-Graveyard selector and recovery action.
A physical Deck card is treated as in the Graveyard after it has been drawn
and is present in neither hand nor field. Recovery moves that exact Deck index
back to the hand, so later draws cannot create a duplicate copy.

Version 0.14.1 adds a persistent FIFO queue for FLIP activations. The event is
captured when a face-down monster is revealed and resolves in the next safe
duel phase even if battle destroys that monster. Multiple FLIP activations
wait for the previous large-card presentation instead of replacing it.

Version 0.14.2 adds a reusable battle FLIP bridge. If native combat reveals
and destroys a set defender inside one update, the bridge captures the event
at the destruction boundary and resolves it after graveyard bookkeeping. This
allows Mask of Darkness to recover a Trap after being defeated in battle.

Version 0.14.3 strengthens that bridge with a per-battle face-down latch. The
latch remembers the defender's card ID before combat rebuilds its field record,
then queues FLIP from the remembered identity at destruction. It is cleared at
the end of each battle so it cannot leak into a later attack.

Version 0.15.0 targets game v0.1.4-preview.2 and uses the game's native Orange
card-frame override for every implemented effect monster. Future effect cards
reuse the same manifest field, without replacement textures or renderer hooks.

Version 0.15.1 fixes the reusable battle FLIP bridge. Native battle setup
temporarily clears a defender's occupied flag before phase 9 while preserving
its card id and face-down state. The bridge now snapshots that valid transient
record, so a set monster can resolve its FLIP effect after battle destroys it.
Version 0.18.6 separates reveal notifications from deferred FLIP resolution.
The battle bridge queues both revealed combatants before damage, notifying
observers immediately and resolving the revealed card's own FLIP at the next
safe phase. A scoped observer helper recognizes face-up combatants temporarily
deactivated by native presentation, without changing their occupied flags.
Per-battle deduplication prevents repeated notifications during animation.
This lets Puppeteer gain LP before that battle destroys it. Setting a monster
face-down and attacking with an already face-up monster do not trigger FLIP.
Validation: work/test_puppeteer_flip.py executes the actual tracker/handler
with a minimal host; the full mod build also passes. Live visual validation
remains required.
Version 0.18.7 fixes attacker reveal notifications when an attack trap resolves.
The shared battle reveal helper now accepts whether the defender was revealed:
an attack trap suppresses only the original defender's FLIP, not the attacker's.
The destruction fallback follows the same rule. Regression coverage includes
an attacker destroyed by a trap, an unrevealed defender, and no duplicate LP.
Build and isolated C regression tests pass; live gameplay remains unverified.
Version 0.18.8 serializes recovery presentation after combat. Native effects
share their animation workspace, so recovery waits for a stable phase and an
idle request pool, and retains native blocking behavior while playing. LP is
still credited immediately at the trigger. The reusable recovery queue keeps
the Red Medicine +500 variant. Isolated C scheduling and FLIP regression tests
and the full build pass; the final rendered animation needs live validation.
Version 0.18.9 adds a reusable battle recovery wait at the revealed-card
boundary (state 3 before initialization). Reveal events apply LP once, then
battle waits while native recovery requests render. Only after the entire
recovery queue completes may damage/destruction begin. Trap-interrupted
attacks use the same gate. Field markers now wait for any active native
request, preventing shared workspace overlap with recovery. Tests cover
multiple heals, waiting behind another effect, completion, reset, and FLIP
deduplication. Full build passes; live timing/visual verification is pending.
Version 0.19.0 adds 224 Trap Master with an individual toggle, Orange frame,
and effect description. Face-up entry selects a random Set card in the
opponent Spell/Trap zone, presents it, then destroys a Trap or returns any
other card face-down. Setting Trap Master does not activate this entry effect.
Reusable changes: queued reveal-and-destroy-by-type with target identity
validation; native type-0xB field destruction (same per-card call as Crush
Card) shared with Reaper; field activation markers support Spell/Trap slots.
work/test_trap_master.py checks reveal-before-destroy, non-Trap re-concealment,
stale targets, face-down source, face-up targets, and existing destruction.
Build and isolated C tests pass. In-game presentation remains unverified.
Version 0.19.1 changes Trap Master's reveal presentation to a field sequence:
move to the opposing Spell/Trap row, mark its five spaces in order, mark the
single preselected random target, reveal it in place for 60 frames, destroy
Traps using native field destruction and their Trap variant (3), or turn
other cards face-down. Wait for destruction, then restore the saved camera.
The reusable field-reveal camera owns only view coordinates: gameplay waits
while native effect requests continue updating, and no gameplay cursor/side
is changed. Reset/cancellation restores the view. The large-card reveal was
removed. Tests cover both camera sides, exact return, cancellation, field
resolution and stale targets. Build passes; rendered camera/fire still needs
in-game verification.
Version 0.19.2 fixes two stalls after Trap Master and Puppeteer presentations.
The scene now runs its normal effect/request update throughout a reveal;
only the phase-5 field-actions callback (where both AI script and player field
input advance) is held until camera return. Camera scan has bounded timing
instead of waiting indefinitely for a native marker, and an unexpected phase
change restores the camera and drops the pending action. During an attack
trap, Puppeteer's 500 LP is applied at reveal, but the recovery presentation
waits for the field so the trap's battle callback can finish. Isolated C tests
cover field action/camera completion, both sides, spell/trap outcome and FLIP
ordering; the full build passes. Live duel verification is still needed.
Version 0.19.3 moves Reaper of the Cards and Castle of Dark Illusions away
from FLIP for their initial effects. Their initial effects now trigger only
when the card enters the field face-up. Castle's separate four-turn continuous
scanner remains independent of that initial entry effect. Mask of Darkness
remains FLIP pending its future rule change.
Version 0.20.0 adds 235 Wodan the Resident of the Forest. Wodan continuously
gains 100 ATK for each face-up Plant-Type monster on either field while Wodan
itself is face-up. A reusable ATK-only contribution helper was added alongside
the existing ATK/DEF contribution helper, so continuous effects can change
base ATK without overwriting terrain, equips or other stat modifiers.
Version 0.21.0 adds 256 Dimensional Warrior (modern name: D.D. Warrior) and a
reusable after-damage-calculation trigger. It also adds a deferred post-battle
pair-destruction action that waits for the native battle scene to finish, then
uses the existing native field-destruction queue for any survivor. Self-target
field actions now enqueue only one activation marker instead of duplicating it.
Version 0.21.1 gives D.D. Warrior the shared large-card activation presentation
when its after-damage-calculation effect triggers. The existing slot-2 native
spell-style transition is reused; no new visual system is added, and the
deferred destruction naturally waits while that activation presentation is busy.

Version 0.22.0 adds 258 Beastking of the Swamps and a reusable ordered Fusion
substitute runtime. A substitute activates only when it is the true final card
of the whole placement queue; merely being the incoming material of an
intermediate Fusion step is not enough. Two registered substitutes do not
activate each other. The generic resolver searches every currently loaded
monster through the pure `CardRules_Fusion` path, so retail, table-mod and
added-card Fusion data participate without triggering gameplay events. It
chooses highest printed ATK, then DEF, then the lower result/material IDs for
deterministic ties. Player queue context comes from the placement hook; the CPU
gets the wildcard only as a terminal candidate in its Fusion search. The Fusion
event subscriber was initially gated only by the effect switch; its interference
with the stock helper is addressed by version 0.22.1 below.

Version 0.22.1 preserves the native Fusion Helper unchanged and adds separate
Beastking advice below its normal preview. The placement interception is now
scoped to scene phase 7, synchronized before and after the existing scene update
hook and after settings/state loads. Thus hand selection has neither our Fusion
subscriber nor our placement hook. The reusable pure `fusion_preview.c` planner
evaluates terminal effects separately from ordinary intermediate steps, including
when a selected prefix is extended. Terminal-only searches ensure the Beastking
row recommends a sequence that actually uses its special rule. Snapshot caching
and per-pass result memoization avoid re-scanning all monster material IDs every
draw. Controlled tests compile the original stock helper and check both previews,
queue ordering, ordinary-rule parity, cache reuse, toggles, both-side records and
viewport placement. Actual duel and visual layout validation remain pending.

Version 0.23.0 adds Goddess, allows mixed and identical substitute copies with
only the last activating, reduces preview text/badges, and supplements the
actual native AI opcode for two-card hand queues and field-root hand indexing.
Crash-30284 was traced to the portable ELF / native Windows struct-return ABI:
ELF card callbacks pop the hidden return pointer while Windows callers expect
to pop it themselves. The dump's EIP is preview_update.rules (data), and its
EBP points to preview_search immediately after a native Fusion_Step call.
New fusion_core.c/.h keep official MIT planner algorithms and card callbacks
inside the mod ABI. The unmodified native helper still computes its own advice.
A regression harness loads actual SDK-built ELF into a 32-bit Windows host:
the old preview and native callback paths crash with 0xc0000005; the local
core passes 100 repeated planning cycles. See LICENSE-fusion-core.txt.
Controlled tests also cover Goddess/mixed/identical copies, real AI opcode and
queue consumption, original helper parity, screenshot viewport sizing, hand
immutability, and existing Wodan/D.D. Warrior/Trap Master/presentation behavior.
These checks do not constitute a completed real-duel validation of v0.23.0.

Version 0.23.1 publishes the optional scalar fusion-substitute-v1 service for AI Hard Mode 0.1.1. The Hard Mode hand planner bypasses the native VM commands; it now scores special endpoints separately and only recurses through ordinary results. A per-decision terminal cache avoids repeated scans. Hard Mode remains optional; native FindBestCombo/CompleteFusion integration stays enabled without it. Captured live card/Fusion data reproduces Trap Master + Beastking: normal pairing fails, strongest substitution is Judge Man (33), 2200/1500. Both controlled AI paths now choose the ordered physical materials. Header rounding and independent badge sizing improve legibility at 1893x1435. Real-duel confirmation after reopening remains pending.

Version 0.24.0 updates "last" to mean the last physical MONSTER in the queue.
Trailing equipment no longer prevents substitution. The pure whole-queue
evaluator is shared by selected results, best special advice and route completion.
It rebuilds each physical queue before identifying the last monster, so adding
another monster never leaves an earlier wildcard result in place. Preview
ranking includes compatible trailing equipment, its configured bonuses, terrain
and caps. Labels and B/G markers refer to the activating monster, even when
the last physical card is equipment. Native Fusion Helper code is unchanged.
Both native AI and the optional AI Hard Mode 0.1.2 planner extend special
results only through equipment suffixes. Searches respect their existing
material limits, exclusions and bounded budgets. Controlled whole-queue,
native opcode, Hard Mode adapter and ELF/Windows ABI tests cover this change;
real-duel validation after reopening remains pending.

Version 0.35.2 changes all three terminal Fusion substitutes to the weakest valid direct result. The shared fusion-substitute-v1 service and equipment suffix rules are preserved. Historical strongest-result examples above describe older versions. Normal AI and Hard Mode can decline an unfavorable Fusion; they still choose favorable controlled substitutes. See ../weakest-fusion-examples.md for ten comparisons from the original disc table.

Version 0.35.3: Swords of Revealing Light and effect-phase face-down-to-face-up monster reveals now queue FLIP effects on either side. Resolution waits for the native card effect, reveal camera and activation visual to end. Battle reveals continue using the existing durable bridge.


Version 0.36.0 adds two optional Spell extensions. Dark Hole retains its original destruction and also removes Swords affecting either side. Harpie's Feather Duster retains its original back-row destruction, removes the opponent's Swords affecting its user, and removes equipment modifiers from the opponent's monsters. No Weather Report double attacks are granted by either Spell.

A physical-Deck-keyed equipment ledger records actual placement modifier changes, including asymmetric ATK/DEF, Maha Vailo and Reverse Trap during placement. Continuous monster and terrain bonuses and unrelated prior stat penalties remain intact. Equipment cards already consumed by native placement remain in the Graveyard; removal cancels their applied modifiers. The serialized mod state is version 8; use a new duel rather than relying on older mid-duel save states for equipment history. Controlled tests and isolated boot validation are separate from real-duel validation.

Both Spells also remove the shared active Field Spell: terrain becomes neutral, record terrain modifiers are cleared, and the native neutral texture bank/resource variant is reloaded. This removes both beneficial and adverse terrain bonuses. Field removal is independent of which player originally activated the Field Spell.

Version 0.36.1 supports the field-only 3D battle route in engine 0.3.0 (API 12). The battle wrapper captures physical combatants before nested resolution, carries FLIP events through skipped card/burn presentation, emits post-damage triggers when the field fight returns directly to phase 5, and runs destroyed-monster searches for the skipped destruction step. Normal cards/arena presentation remains supported. No replacement or disabling of the official 3D Monsters mod is required.

Author: jonasfelix92. Original community contributions and third-party licenses are preserved in the source and LICENSE.


Android ARM64 delivery (v0.3.0/API 12): the same folder includes monster-effects.o for Windows i386 and monster-effects.aarch64.o for Android. The unchanged library name lets the engine select its architecture. Built with the official SDK's guest-pointer ABI and ARM64 IR/store pass. ARM64 imports were checked against the actual export and libc tables in the official v0.3.0 Android APK. Verification: ../verify_android_exports.py and ../../compat-v0.3.0/android-export-verification.json.
Android device import, touch/readability and duel behavior remain untested. Windows scenarios are not Android runtime validation. Native AI integration does not require Hard Mode; optional companion code mods need their own ARM64 objects when distributed for Android.
