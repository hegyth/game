# CMB-017 readiness: Stagger, DR and Stagger-only budget

Date: 2026-12-03. Implementation update: **CMB-017 IN PROGRESS**, partial Flinch/Stagger only; see [verification](CMB017_VERIFICATION.md). Earlier documentation-only/not-started statements below are historical. CMB-014 remains BLOCKED.

Historical readiness baseline: Documentation finalization only. TD-09 APPROVED B; TD-18 APPROVED. CMB-017 TODO (unblocked, not started); CMB-014 BLOCKED pending implemented/verified Stagger infrastructure. No implementation or runtime verification is claimed. The current record supersedes historical proposals below.

## Current decision record (2026-12-03; supersedes historical proposals below)

Documentation only. **TD-18 APPROVED; CMB-017 TODO; CMB-014 BLOCKED.** The current user instruction authorizes finalizing the compatible minimal effect contracts below. All F1/S1/K1/K2 choices are resolved; Dodge integration belongs to CMB-015/TD-13. No implementation has started. Earlier OPEN/BLOCKED labels in the historical preparation are superseded.

### Confirmed values and compatibility

| Effect | Selected initial profile | Confirmed restriction |
| --- | --- | --- |
| Flinch | 6 combat ticks | Action interruption/restriction through Combat State; ordinary movement remains available. |
| Generic Stagger | Base 18 ticks; DR 100/50/25% gives 18/9/5 | Shares Parry Stagger history and budget, not a separate source budget. |
| Non-Rift Slow | 60 ticks, movement multiplier 0.70 | Strongest-wins across Slow effects; Rift-specific 25% and field lifecycle unchanged. |
| Knockback | Horizontal 150 cm target over 12 ticks | Server-authoritative, collision-limited; no nondeterministic physics impulse deciding combat. |

These are selected starting values, not playtested balance. They fill previously pending values without changing attacks, Parry18, GuardBreak36 or Rift. TD-18 is APPROVED for these numbers and the final effect semantics below.

### Confirmed Stagger admission / DR / budget

Group all valid requests for one recipient and originating combat tick, choose maximum base duration, then apply one tier. Prior admitted starts E count iff S-120 < E < S. Apply DR before exact rational RoundHalfUp, then budget clipping. Use the existing tick cutoff and stable identity/deduplication; never reopen sealed groups. Metadata tie-breaking cannot change duration or admission.

Let U be the union of historical occupied Stagger ticks and future admitted reservations. Require count(U intersect [T,T+120)) <=42 for every integer T. For candidate [S,S+D), admit the greatest integer prefix d in [0,D] preserving that invariant in all affected windows. A finite check covers T in [S-119,S+D). Include future reservations. Merge by union/max end; never sum durations, shorten existing control, append at the old end or queue the rejected tail.

Record one event at S only if [S,S+d) adds at least one new tick to U. A wholly absorbed prefix may have d>0 but creates no event or refresh. Suppressed/duplicate/terminal-rejected requests add none. Consume transaction identities even on suppression. Successful Parry and its single refund survive zero capacity. Sealed combat results are immutable.

Stagger has its own calendar even during GuardBreak: every admitted Stagger tick counts once, GuardBreak-only ticks count zero. Neither pauses the other; action restrictions combine without additive duration. GuardBreak has priority and its own owned effect/deadline cannot be removed by Stagger. After GuardBreak expiry, remaining Stagger continues until its own expiry. TD-06 full36 and TD-09 Stagger-only42/120 are preserved. This does not cap all hard control or add GuardBreak immunity/DR.

### Technical integration contract for implementation

Hit-caused control from N installs after all sealed consequences and Dead finalization, before observers/input, with first affected tick S=N+1. Immediate blocking during finalization prevents a reentrant activation gap, without rewriting tick-N trades. Intervals are half-open; remove all due owned controls before phases at expiry. Generic non-hit sources must enter this same recorded tick-intent path; no additional immediate pre-snapshot delivery path is approved.

The existing Combat Clock owns grouping, integer timing, DR events and occupancy/reservations; the Character-owned ASC owns GE handles/tags and configured selective interruption. Ordinary action cancellation cannot remove control. Generic Stagger interrupts only abilities configured for its control tag; no blanket AbilityCast/EchoCast interruption policy is added. Do not introduce a second combat state machine.

Dead wins after sealed consumption. No new control/event installs on a finalized Dead recipient. Death at end N keeps actual previous Stagger occupancy through N and drops reservations from N+1; removal before step N keeps only ticks <N. Remove owned generic effects and forced movement, preserving historical events/occupancy until aging/retirement. Retirement/epoch reset clears ledgers and invalidates old intents; replacement respawn has fresh pawn identity/ASC/history. ActorInfo refresh and same-pawn repossession preserve deadlines/history and cannot duplicate effects. UnPossessed alone is not retirement. Same-pawn respawn is outside the established replacement-respawn contract and must not silently reset history. No cleanse mechanic is introduced.

Across different effect categories, maintain separate owned lifetimes; Stagger/GuardBreak restrictions remain effective despite Flinch expiry or Slow changes. Slow never grants action eligibility. Dead removes living controls rather than allowing cleanup to restore Locomotion. Flinch/Knockback interactions are fixed by the final effect semantics below.

Server GAS tags communicate state to owner/remote. Mixed ASC replication does not promise full GE specs to remote clients: supply sparse epoch/pawn/control identity, revision and start/end anchors when presentation needs them. Publish transitions/extensions/removal, restore current state on relevance/join, reject stale revisions. Client estimates are cosmetic; server ticks decide expiry/admission. CharacterMovement owns physical displacement, prediction/replay and server correction; no new movement protocol or per-tick control RPC. Catch-up emits every logical step but does not substep or rewind physical movement. Therefore 150 cm is an unobstructed target, not a guaranteed distance through collisions or a claim of identical physical paths during hitches.

### Final TD-18 effect semantics (APPROVED, 2026-12-03)

The current user instruction authorizes selecting the compatible minimal readiness recommendations and closing TD-18. This section supersedes earlier F1/S1/K1/K2 OPEN recommendations. Initial values are approved implementation/test baselines, not playtested balance.

**Flinch:** use a server-owned GAS control effect for [S,S+6). Interrupt only actions explicitly configured as compatible with Flinch; block their activation while the tag is active. Generic AbilityCast/EchoCast interruption remains subject to their own authored policy. Ordinary locomotion remains available. Reapplication uses max(CurrentEndTick,S+6), never duration addition, with duplicate transaction rejection. Flinch runs on its own calendar under Stagger/GuardBreak; action-restriction priority is GuardBreak > Stagger > Flinch. Expiring one effect removes only its owned restriction. Flinch never consumes or advances Stagger DR/budget. No extra refresh immunity is introduced; repeated valid refreshes can sustain action denial outside the Stagger-only cap.

**Slow:** identify a source by epoch, source actor lifetime and persistent effect/application-instance identity (a refresh is not a new identity). Each distinct source keeps its own deadline; same-source generic refresh uses max(CurrentEndTick,S+60), with magnitude0.70. Independent sources coexist, never multiply each other. Effective Slow is the minimum active valid multiplier, default1.0; accepted multipliers are finite and in (0,1]. Compute FinalSpeed=ServerClamp(BaseSpeed * DirectionalMultiplier * CombatMultiplier * EffectiveSlow). TD-03 base selection, exclusive Attack/Block multiplier and held Sprint intent are unchanged. Slow itself does not interrupt actions or add action locks. Expiry/removal recomputes from remaining live sources/states, never restores a cached speed. Rift participates at its authored0.75 while its field authorizes membership; field leave/end removes only that source. No generic60-tick refresh is imposed on Rift, no Rift stacking or field lifecycle change. Stronger generic0.70 wins over Rift0.75; expiry falls back to0.75 if still in the field.

**Knockback selection:** target150 cm horizontal over [S,S+12), nominal750 cm/s. Capture source and recipient centers in the shared authoritative snapshot of originating tick N; S=N+1 follows the established post-seal/death path. Freeze normalized horizontal source-to-recipient direction; reject nonfinite/near-zero horizontal offset (squared length <= UE_SMALL_NUMBER), without camera/live-position fallback. Standalone intents carry the same server-recorded snapshot and stable identities, not client positions. Filter invalid/duplicate requests, then choose the lowest CMB-009/TD-05 contact key per recipient/tick. A non-contact source uses the equivalent epoch/tick/source CombatActorId/action-instance/recipient key; the server allocates action identity before collection, never by callback enumeration. All profiles are150/12, so no strength arbitration is needed. Losing requests are consumed and cannot replay later. If an admitted Knockback is active at S, ignore new requests: no restart, extension, addition, vector averaging or queued tail. Expiry before phases allows a fresh request whose S is the old end.

**Knockback movement/interruption:** CharacterMovement performs a swept, code-driven horizontal override using its existing Root Motion Source/network movement support; no physics impulse, direct teleport or independent movement protocol. Override voluntary horizontal translation only while active, preserve normal vertical/floor/gravity handling, add no vertical launch. The fixed path is at most150 cm of Knockback-generated horizontal travel, not total motion from moving bases or vertical falling. Slow and TD-03 speed factors constrain voluntary movement, not forced750 cm/s. A blocking obstacle along the horizontal sweep clips travel and ends Knockback at first contact; do not slide or step over that obstacle to recover the requested distance. Normal floor support is not such an obstacle; penetration recovery may resolve overlap but must not force travel through geometry. No remaining-distance retry. Maintain direction without homing. At expiry/collision/cancellation remove the owned movement source and its horizontal residual velocity, preserving vertical velocity; normal movement resumes only as other control states permit.

Knockback alone adds no action lock or ability cancellation. Flinch/Stagger/GuardBreak keep their independent action restrictions and do not cancel Knockback; forced horizontal displacement continues under them. Ordinary action cancellation cannot remove it. Dead/retirement end it immediately; same-pawn ActorInfo refresh/repossession neither resets its deadline/travel cap nor reapplies the source. Replacement respawn inherits none. Every cleanup is owned/idempotent and cannot remove GuardBreak or another effect's source. These choices do not rewrite sealed results.

**Clock and network integration:** the Combat Clock is authoritative for the12-tick lifetime. CharacterMovement integrates physical travel only during movement updates while the source is live; do not issue12.5-cm teleports from combat steps or replay missed physical travel during catch-up. Unobstructed normal60-Hz advancement targets150 cm; hitches, collision or terminal cleanup may shorten travel. Bound forced travel to150 cm and never let a wall-time root-motion duration extend the combat deadline. Runtime Root Motion Source identity/handle, server-selected direction, lifetime/removal revisions and accumulated travel must reconcile through CharacterMovement's saved-move/root-motion correction path. Owner mirrors only authoritative confirmed sources; replay cannot create a new gameplay transaction. Simulated proxies use the existing movement replication path. Sparse GAS/control anchors alone are insufficient to implement physical movement. Do not combine saved moves across relevant Slow/forced-source transitions; replay must use the recorded state and authority must validate against canonical state. Actual correction, collision and hitch behavior remain mandatory implementation tests.

**Dodge boundary:** CMB-017 accepts only already-authorized control intents, not raw hit eligibility. Future CMB-015/TD-13 owns Dodge-versus-control delivery (including standalone sources), forced-motion priority and any interruption interaction. Before Dodge is granted in production, its integration tests must filter/reject ineligible intents before grouping/admission and establish arbitration through the same CharacterMovement path. Existing Dodge [4,13) invulnerability, timing/cancel windows and400-cm maximum remain unchanged; no bypass or new iframe/cancel rule is approved here. This is a future integration gate for CMB-015, not a prerequisite or omitted generic-effect acceptance for CMB-017.

**Lifecycle/overlap/replication:** retain the established post-seal Dead-first finalization, half-open expiry before phases, original pawn identities, independent owned lifetimes and sparse revisioned control anchors. Dead removes Flinch, Slow and Knockback plus future Stagger reservations; elapsed Stagger history survives until aging/retirement. Retirement clears runtime state; new pawn identity starts fresh; same-pawn repossession retains active deadlines/history. GuardBreak36 stays independent and cannot be removed or bypassed by any cleanup. No new universal hard-control cap, cleanse or cast interruption rule is introduced.

### Numerical review results

All twelve historical table scenarios below were checked against the confirmed Stagger rules. An independent exhaustive integer-window calculation checked 16 admissions (including both DR boundary trials, three aging trials, saturation and the reachable partial witness). All reported intervals, new-tick counts and B columns agree; no arithmetic corrections were needed. Separate checks confirm E100 included atS219/excluded atS220, exact18/9/5, death end108 retaining9 ticks, and tick-by-tick versus 8/8/8/6-step catch-up equivalence for row12. Same-tick max aggregation and set union are order-independent; fixed cutoff/identities are required for that conclusion. No callbacks, GAS, CharacterMovement or multiplayer were executed by this mathematical check.

### CMB-017 readiness matrix

| Gate | Decision readiness | Implementation/verification remaining |
| --- | --- | --- |
| CMB-001/002 | DONE | Reuse existing Clock/GAS ownership. |
| TD-08/09 | APPROVED, unchanged | DR/rounding/budget boundary regressions. |
| TD-18 F1/S1/K1/K2 | APPROVED; no mandatory design blocker | Implement all four generic profiles, refresh/overlap, movement and lifecycle. |
| Stagger admission/history/calendar | Confirmed, unchanged | Rolling-window/reservation/replay/catch-up tests. |
| CharacterMovement compatibility | Supported integration path identified, not runtime verified | Root-motion source reconciliation, collision, cap, expiry, Slow replay, owner/remote correction. |
| Dodge | Deferred to CMB-015/TD-13 | Eligibility/priority integration before production Dodge; no new CMB-017 dependency. |
| CMB-017 | TODO, unblocked, not started | Editor build, relevant/full automation through Scripts and actual listen-server owner/remote functional tests after implementation; all original acceptance retained. |
| CMB-014 | BLOCKED | Implement/verify Stagger foundation first, then separate Parry/refund acceptance. |

No mandatory architectural blocker remains for CMB-017. Approval is not implementation or DONE. The prior twelve-case math review and historical46/46 are retained without rerunning; this task runs only documentation checks.

CharacterMovement compatibility evidence: installed UE5.7.4 Build.version; local CharacterMovementComponent.h exposes ApplyRootMotionSource/RemoveRootMotionSourceByID and FSavedMove_Character::SavedRootMotion; RootMotionSource.h defines Override, IgnoreZAccumulate and finish-velocity settings. Existing Velrath movement already uses FSavedMove_Character and standard client prediction for Sprint/Attack/Block; it does not yet implement Slow or Knockback. The proposed path fits these extension points; stop-on-block and clock-owned expiry require explicit integration, not an assumption that default root motion supplies every selected policy. Epic's [networked movement documentation](https://dev.epicgames.com/documentation/en-us/unreal-engine/understanding-networked-movement-in-the-character-movement-component-for-unreal-engine) explains root-motion-source networking; local5.7.4 headers confirm availability for this project.

## Historical preparation (superseded where the current record above differs)

## Exact scope and status

TASKS CMB-017: implement approved control effects, rolling window, DR and 42-tick cap after decisions resolve. Declared dependencies: CMB-002, CMB-001, TD-08, TD-09, TD-18. Acceptance: approved control types have deterministic integer durations; cap and DR pass boundary tests. Verification: rolling-window automation tests and server functional test. Full completion includes approved generic Flinch, Stagger, non-Rift Slow and Knockback contracts, not only the Parry prerequisite.

Full CMB-017 before CMB-014 is the preferred authorized order. There is no dependency on CMB-014 and no cycle; tests can submit server control intents without production Parry. No task IDs, dependencies or scope split are changed. TD-18 and operational policies below still block implementation readiness, so CMB-017 does not become TODO.

Evidence reviewed: AGENTS, TASKS exact CMB-017/TD-18 rows, COMBAT_SPEC sections 5/7/10/11/19, ARCHITECTURE current clock/ASC/GuardBreak contracts, and CMB014 readiness. This is contract consistency analysis, not a new source audit or execution. Historical 46/46 PASS remains historical.

## APPROVED rules and compatibility

- TD-09 B: 42 counted ticks per rolling 120 ticks applies only to Stagger. GuardBreak does not spend the Stagger budget; independently applied Flinch/Slow/Knockback are outside this budget. A future membership change needs explicit approval.
- TD-06 remains intact: GuardBreak lasts 36 ticks; upkeep exhaustion [N,N+36), hit exhaustion [N+1,N+37), subject to existing Dead precedence. No new GuardBreak DR, immunity, repeat-exhaustion suppression or resource rule is approved.
- Parry base Stagger 18, DR window 120; tiers 100%, 50%, 25%. TD-08 exact rational RoundHalfUp gives 18/9/5 before integer budget clipping. The user's base-18 requirement is preserved; generic-source applicability is discussed under TD-18, not silently generalized.
- Same-recipient/same-combat-tick Stagger intents form one DR event; simultaneous durations do not add. Actual overlapping Stagger intervals count once. Damage and sealed hit/resource results remain immutable despite later control.
- Existing GAS Combat States represent control. Stagger application/cleanup must not remove GuardBreak's owned effect/tag, shorten its deadline or enable actions during GuardBreak. Action eligibility stays blocked until all applicable control/life restrictions clear.

No contradiction was found with TD-05 sealed trades, TD-06 guaranteed duration, TD-07 resource arithmetic, TD-08 rounding, TD-10 sector or TD-11 transitions. B deliberately removes the former common-budget conflict: it is NOT a universal 42/120 limit. GuardBreak 36 followed by Stagger 18 can yield 54 hard-control ticks. Repeated GuardBreak/mixed control may exceed the Stagger cap; no universal anti-chain protection is promised.

## OPEN proposal: admission, history and tick boundaries

Every rule in this section is a technical proposal requiring confirmation, not automatic approval under TD-09.

1. Scope all ledgers by clock epoch and original recipient pawn lifetime/CombatActorId. Accept only server-generated valid intents; reject invalid duration/identity, duplicates, retired or terminal recipients. A client cannot supply an authoritative tier, deadline or budget.
2. Group intents by recipient and combat tick before admission. For different base durations use maximum base duration, then apply one tier/rounding; stable contact key breaks metadata ties only. Current Parry intents all use 18. Different targets have independent history.
3. For hit-caused control in tick N, install after sealed consequences and Dead finalization, before observers/input; first affected tick S=N+1. A D-tick interval is [S,S+D); D=0 installs nothing. Immediate tag blocking after finalization prevents a callback activation gap, while current-tick sealed trades are preserved. No pre-snapshot generic Stagger delivery path is assumed; if one is needed, its start policy requires explicit design.
4. Stamp DR events at S. Count prior admitted event starts E with S-120 < E < S. Thus E=S-120 is excluded, E=S-119 is included. Zero prior events -> 100%; one -> 50%; two or more -> 25%. One aggregated current event advances history once, and only if it adds at least one actual scheduled Stagger tick. Duplicate, fully absorbed, capped-zero or terminal-rejected attempts do not advance history. Alternative: count every valid attempt, including denied attempts; this weakens later control and is a distinct balance choice. Recommend admitted-extension-only to avoid consuming DR without added control.
5. Candidate interval is [S,S+D) measured from the new event start, NOT D appended after the previous end. Merge by union/max end. Example: existing [100,118), candidate [110,119) adds one tick and one event; candidate [110,115) adds none and no event. A later event can extend but never shorten existing admitted control. No duration addition or queued tail.
6. If budget admits zero new ticks, record a suppressed/no-extension control outcome; install no extra effect and do not increment history. Existing Stagger continues unchanged. Successful Parry/hit and its single refund remain successful even if its Stagger consequence is suppressed. A partial admission uses its admitted integer duration; never round upward after clipping.

The prior-event endpoint convention is explicitly proposed. Tick occupancy uses half-open windows below; event counting and occupancy are separate data and must not be conflated.

## OPEN proposal: exact budget and GuardBreak overlaps

Let U be the union of actual historical Stagger-controlled integer ticks and already admitted scheduled Stagger ticks. GuardBreak-only ticks are absent from U. For every integer T require:

`count(U intersect [T,T+120)) <= 42`.

For candidate [S,S+D), choose the largest integer d in [0,D] such that adding [S,S+d) preserves the invariant for every window intersecting new occupancy. Include existing scheduled future occupancy, not just elapsed history. Existing admitted control is never evicted to favor a new source. If a valid prefix exists, install that prefix immediately; otherwise admit zero. Do not silently wait for capacity to free up. Check only windows whose occupancy changes, using interval endpoints or bounded tick occupancy rather than unspecified float-time sampling.

Examples (proposed acceptance): 41 occupied ticks plus one new in the same constrained window -> 42; 42 plus one -> clipped to zero; overlap adds no duplicate occupancy. [100,118) plus [110,119) occupies 19 ticks, not 27. For fixed window [100,220), tick 100 counts and tick 220 does not; a different rolling window can still constrain 220, so one-window checks are insufficient. Retain historical occupancy whenever any future affected rolling window can intersect it.

**GuardBreak overlap attribution remains OPEN despite approved membership.** Recommend independent Stagger attribution: a tick with an active admitted Stagger interval counts once toward Stagger budget even if GuardBreak also blocks that tick; GuardBreak alone never spends it. Stagger and GuardBreak deadlines continue independently. This matches the earlier B proposal and avoids making Stagger free during GuardBreak or deferring it into a new chain. Alternative: count only marginal extra control beyond GuardBreak; that can allow longer Stagger tails and needs a different reservation algorithm. Do not adopt that alternative implicitly.

Do not pause Stagger during GuardBreak, cancel GuardBreak to replace it, or reset DR on GuardBreak entry/exit. Under the recommended overlap proposal, expiring either owned GE removes only that effect. If GuardBreak remains, no Locomotion/action activation; if only Stagger remains, its control persists. If both expire together, process both removals before evaluating action eligibility. Continued Block holding still requires the existing fresh press after GuardBreak. Stagger interruption of Block must not invent an exhaustion GuardBreak or change already sealed Block spending.

## OPEN proposal: expiry, cancellation and terminal lifecycle

- Natural expiry is excluded and processed before action phases/snapshot. Use a server-owned Infinite GE plus existing clock expiry pattern or an equivalent tick-authoritative owned GE; wall-time GAS duration cannot decide gameplay expiry. Use existing selective interruption filters, not blanket cancellation of unrelated abilities.
- Ordinary action cancel does not cancel control. If an explicitly authorized early control removal occurs, retain actual elapsed Stagger occupancy and admitted DR events, remove only unused scheduled occupancy. Do not offer a new cleanse/cancel mechanic through this technical contract. Replay must not reinstall a removed transaction.
- Dead takes priority after all sealed batch results. Install no new Stagger/history event for a recipient finalized Dead. Remove active owned controls and future reservations; retain past event/occupancy records while that pawn lifetime remains registered. Death alone does not reset same-pawn history. This prevents a retained/reinitialized pawn gaining a free budget reset.
- Retirement/unregistration/epoch reset clears owned effects, future reservations and ledgers. Replacement/respawn receives independent state and identity; no old intent can target it. Same-pawn ActorInfo refresh/repossession retains history/deadlines and cannot duplicate effects. If future respawn reuses a pawn instead of replacement, history-reset behavior requires an explicit lifecycle decision; do not infer it from TD-09.
- Seal the planned control outcome with stable transaction identity before callbacks; record terminal suppression separately if finalization makes installation impossible. Never mutate the published hit/damage result. History counts installed admitted events, not abandoned plans. Reentrant callbacks cannot activate actions or consume a transaction twice during finalization.

These policies clarify previously underspecified death/history behavior; they are not claims about implemented Stagger.

## TD-18 OPEN: values and effect contracts

Exact TASKS question: "What are durations/strengths for Flinch, generic Stagger, non-Rift Slow, and Knockback?" COMBAT_SPEC 11/19 leaves those values pending except where a specific effect already has a value. TD-18 is not a Parry sector, budget-membership or network-prediction decision. It remains OPEN.

Alternatives:

| Approach | Consequences |
| --- | --- |
| One fixed initial profile per effect | Small deterministic validation surface; simplest balance baseline and recommended initial package. |
| Per-source/archetype authored profiles | Also compatible with server authority if validated; requires every supported value, stacking and delivery rule to be approved, more tests. |
| Only implement known Parry Stagger now | Uses existing 18 but does not complete full CMB-017; requires an explicit scope split. Not the preferred full-first schedule. |

**Candidate fixed-value package for discussion only, not balance-tested or APPROVED:**

| Effect | Proposed initial value | Proposed semantics / outstanding choice |
| --- | --- | --- |
| Generic Stagger | 18 base ticks | Reuse Parry scale/rounding/admission/budget; explicitly approve applicability to generic sources. |
| Flinch | 6 ticks | Brief server control; define whether action-only interruption or movement lock is desired. Recommend action interruption/blocking with movement retained, no Stagger event. Its repeat/refresh immunity remains a necessary design choice. |
| Non-Rift Slow | 60 ticks, speed multiplier 0.70 | Movement-only, no action interruption; strongest Slow wins, no multiplicative stacking. Requires approval of speed-composition order and reapplication refresh semantics. Do not change separately authored Rift values. |
| Knockback | 150 cm horizontal target displacement over 12 ticks | Server-selected horizontal source-to-recipient direction, no vertical launch; collision clips travel, no penetration. Movement override priority, invalid/coincident direction policy and action lock/interruption during travel require explicit approval. It is not instantaneous teleport or guaranteed distance through obstacles. |

These candidate numbers are new suggestions, not facts inferred from server authority. Authority alone cannot select balanced values. Recommend fixed profiles, server validation and deterministic tick lifetime; use GAS/tag contracts for control and CharacterMovement-supported server movement for Knockback/Slow. Avoid client-authored final displacement or physics impulses as authoritative duration. For each profile the approval must also settle reapplication/stacking, action/movement restrictions, interaction with existing movement modifiers, delivery immunity (including Dodge) and overlapping controls. If Flinch/Knockback introduce separate hard-control chains, TD-09 does not supply their protection: they stay outside the Stagger budget unless membership is explicitly revised.

CMB-017 needs the approved full package and semantics before full acceptance. CMB-014 needs only its already specified 18-tick attacker Stagger foundation; TD-18 generic numbers are not a new direct Parry dependency, but they gate the preferred full CMB-017-first schedule. Generic base approval must not alter Parry's fixed 18. No pending generic effect can be silently omitted to mark CMB-017 DONE.

## Proposed architecture and acceptance

The existing server Combat Clock owns intent grouping, epoch/pawn ledger, scaling/admission and ordered finalization. ASC remains canonical for GE/tags and configured interruption. Publish immutable control records with source/recipient identity, originating tick, base/tier/rounded/admitted durations, start/end and suppression reason; establish replay guards before GAS callbacks. Do not introduce a second combat state machine or resource system.

Future Parry submits sealed attacker Stagger intents through this same path, even when Health damage is zero. CMB-017's standalone tests exercise that delivery contract without implementing Parry. CMB-014 later owns contact eligibility, sector, cost/cooldown and one refund per action. Block and GuardBreak retain exact CMB-013/016 spending, exhaustion and fresh-input behavior.

Replication: server-applied GAS tags reach owner/remote. Do not assume remote clients receive full effect specs in Mixed ASC mode; where UI/presentation needs duration, use sparse authoritative epoch/recipient/control identity, revision and start/end anchors, updated on extension/removal. Relevance/join-in-progress must restore current control; stale epoch/revision data cannot resurrect it. No client-ledger prediction is authoritative, no per-tick RPC/replication is required. Actual server expiry controls action eligibility.

| Gate / acceptance | Current status | Requirement before readiness/completion |
| --- | --- | --- |
| CMB-001/002 | DONE | Reuse clock and GAS state contract. |
| TD-08 | APPROVED | Exact 18/9/5 before clipping. |
| TD-09 | APPROVED B | Preserve independent 36-tick GuardBreak and no bypass. |
| DR admission/endpoints/extension | OPEN proposal | Confirm admitted-extension-only, event window and start boundary. |
| Budget/overlap/lifecycle | OPEN proposal | Confirm longest-prefix union, GuardBreak attribution and retained death history. |
| TD-18 | OPEN | Approve all four value/effect contracts; candidate package is not authorization. |
| Full CMB-017 | BLOCKED, not started | Close OPEN gates before TODO; then implement and verify all approved effects. |
| CMB-014 | BLOCKED, not started | Foundation first, then its own implementation and acceptance. |

Future validation after C++ implementation: Scripts/Build.ps1 Editor build; Scripts/Test.ps1 focused/full checks and actual listen-server owner/remote functional tests. Cover first/second/later tiers, half ties, E=S-120/S-119, 41+1/42+0, partial/zero budget, future reservations, overlaps/extension, simultaneous shuffled intents, replay/reentrancy, catch-up, zero-damage consequence delivery, lethal trades, expiry/early removal, death/retirement/replacement, Block costs/fresh input, GuardBreak surviving Stagger expiry and vice versa, both expiring together, correction/relevance/join-in-progress. Generic-effect tests must cover all approved TD-18 values and semantics. No multiplayer PASS is claimed until multiple instances actually run.

When CMB-017 is DONE under this full contract, the Stagger-foundation gate for CMB-014 is removed. Recheck readiness then implement Parry separately; CMB-017 DONE neither supplies Parry success/refund behavior nor marks DEF-03/04/STA-04/DMG-03/DEF-06 passed.

Documentation validation only: git diff --check and git status. No C++/Content edits, build, Automation Suite, commit or push.


## Final decision proposal: TD-18 review by mechanic (not approved)

This review prepares a decision; TD-18 and all new admission/overlap/budget/lifecycle rules remain OPEN until separate confirmation. Candidate numbers below come from the existing readiness package, not newly inferred specification values. Competitive consequences are design assessments, not measured balance results.

| Mechanic / purpose | Already specified | Readiness numeric candidate | Alternatives and competitive PvP consequences | GAS / Clock / CharacterMovement | Full CMB-017 necessity |
| --- | --- | --- | --- | --- | --- |
| Flinch: brief interruption feedback/punish | Category only; no approved duration/strength or action/movement semantics | 6 ticks (100 ms), action interruption/blocking while movement remains | Presentation-only flinch avoids action chains but changes gameplay semantics; movement-lock flinch is stronger; per-source values add tuning/test surface. Repeat refresh can chain action denial outside Stagger budget; protection/reapplication needs explicit approval. | GAS effect/tag and permitted interruption; Clock expiry; CharacterMovement must retain movement under proposed action-only Flinch. New tag/movement interaction cannot be assumed implemented. | Yes: full control-effect acceptance includes Flinch. |
| Generic Stagger: source-independent hard-control punish | Parry-specific base 18; 120-tick DR and 18/9/5 rounding; no blanket approval for all generic sources | Uniform base 18 ticks (300 ms), shared Stagger DR/budget | Source-specific bases change punish/recovery matchups; use uniform 18 initially to keep one readable baseline. Different bases need approved content, exact rounding and max-base aggregation. | Server GAS State.Control.Stagger and selective interruption; Clock ledger/expiry; CharacterMovement honors the existing Stagger control policy without a second movement authority. | Yes; Parry base alone does not close generic-value TD-18. |
| Non-Rift Slow: mobility/spacing pressure | Generic category only. Rift separately has enemy Slow 25%, no same-type stacking, field radius 220 cm and field-driven lifetime; these are not generic defaults | 60 ticks (1 s), speed multiplier 0.70 (30% reduction), movement-only | Reuse Rift's 25% would reduce tuning diversity but is a new generic choice; per-source profiles permit varied spacing tools. Strongest-wins avoids multiplicative slow traps; refresh policy and composition with Block/backward/Sprint must be approved. No action lock proposed. | Server GAS magnitude/tag, Clock expiry; CharacterMovement speed calculation and reconciliation. Shared server movement formula must compose modifiers consistently. | Generic effect yes. Rift application/field lifetime stays in Echo task scope; do not implement Echo as part of CMB-017. |
| Knockback: forced displacement/spacing reset | Category only; no approved duration, distance or strength | Horizontal target 150 cm over 12 ticks (200 ms), collision-clipped, no vertical launch | Impulse/physics offers reactive motion but weaker reproducibility; displacement profile gives bounded intent but terrain changes actual travel. Candidate can disrupt positioning and generate chains outside Stagger budget if action lock is added. Direction, speed curve, interruptions and priority require approval. | GAS authorizes effect/locks; Clock bounds lifetime; server CharacterMovement executes collision-aware movement and client correction. Do not equate tick determinism with identical physics paths. | Generic displacement yes. Archetype-specific delivery/animations are separate tasks. |

Recommendation remains one fixed profile per mechanic with server-owned values. Numeric approval alone is insufficient: settle reapplication, stacking, movement/action restrictions, delivery immunity, modifier composition and Knockback collision/direction/override rules. Do not silently add Flinch or Knockback to the Stagger budget to solve their chain risk.

**Isolation without scope change:** Rift Field's already specified 25% Slow, Echo field lifecycle and archetype-specific sources/presentation are outside generic CMB-017 implementation. They can stay in their existing tasks. None of the four TD-18 generic effect/value contracts can be removed from full CMB-017 while claiming unchanged scope or satisfied mandatory TD-18. A Stagger-only implementation would need an explicitly approved split, which is not selected. No automatic TD-18 approval or task dependency waiver is justified.

## Final recommended admission and budget algorithm (OPEN)

1. Collect all valid server requests using the existing authoritative tick membership cutoff. Requests arriving after cutoff belong to the next eligible tick; never retroactively insert them into an already sealed group. Group by (epoch, recipient pawn lifetime, originating combat tick), not source enumeration order. Reject duplicate request identities before aggregation; retain a consumed group identity even when no extension is admitted so replay cannot re-evaluate it under a later budget.
2. Select maximum approved base duration within the group; stable TD-05 contact/source identity resolves metadata ties. Count historical admitted event starts in S-120 < E < S. Apply that tier once, exact RoundHalfUp once, then budget. One group produces at most one installed event, not an unconditional event for a fully suppressed group.
3. All hit-caused requests in N have the common proposed start S=N+1. Define U as union of actual historical and existing reserved Stagger ticks. Candidate C=[S,S+D). For each integer d from 0 to D define V(d)=U union [S,S+d). Choose the greatest d satisfying count(V(d) intersect [T,T+120)) <=42 for every integer T. The predicate is monotonic in d, so enumeration or monotonic search has a unique result; stable source order cannot change it.
4. Exact finite check: only windows intersecting C can change, so test integer T in [S-119,S+D) (or a mathematically equivalent interval-endpoint algorithm). Windows outside that range remain valid by the prior ledger invariant. This accounts for future reservations. No sum of raw durations, one-window capacity subtraction or float-time rounding is equivalent. Detect an invalid pre-existing ledger rather than silently deleting old reservations to admit new work.
5. Compute new occupancy A=[S,S+d) minus U. If A is empty, do not install/refresh control or append a DR event; publish no-extension/suppression. d can be nonzero when the entire prefix overlaps, so testing d>0 alone is incorrect. Otherwise reserve the union and one event at S, update end to max(existing end,S+d), and apply once with replay guards before callbacks. Never append D at the old end, replace an existing longer interval with a shorter one, or queue the rejected tail.
6. Terminal outcome may prevent installing the planned control. Record application suppression separately from immutable hit/damage records; no event is admitted for a new effect that never installs. Existing control history remains under the proposed lifecycle policy. No callback may alter another group's admission or open an action gap mid-finalization.

**Determinism conclusion:** after group formation, scaling and interval union are independent of request enumeration; there is one budget decision per recipient/tick. Separate targets do not share capacity. Duplicate/reentrant delivery cannot create a later second group result. This is deterministic for the same authoritative ledger and recorded requests. It does not erase differences in packet arrival before/after the cutoff.

## GuardBreak overlap: comparison and recommendation (OPEN attribution)

| Policy | Overlap accounting / example | Consequences |
| --- | --- | --- |
| Independent calendar Stagger interval (recommended) | GB [100,136), Stagger [100,118): Stagger budget 0 ->18, union of total hard control is 36, not 54 | Pays for admitted Stagger even though those ticks add no marginal action denial. Simpler invariant, no free Stagger tier/reservation during GB, no paused tail. Distinguishes Stagger attribution from universal marginal loss of control. |
| Only marginal extra loss beyond GuardBreak | Same example: counted Stagger budget stays 0; a tail beyond GB would spend budget | Saves capacity for later Stagger, stronger combined control chains. Must define whether fully overlapped control creates an event, how new GB changes reservations/credits, and how early removal changes marginal occupancy. More policy/history dependencies and risk of free tier advancement. |

Recommend independent attribution as in the earlier B proposal. Every admitted Stagger tick counts once even with GuardBreak; GuardBreak alone never spends it. This overlap rule still needs separate confirmation. Both effects run on their own calendar intervals. GuardBreak has priority for action blocking/presentation; this is not destructive state replacement. Stagger expiry removes only Stagger; GuardBreak expiry removes only GuardBreak; action eligibility is checked after all due removals, never based solely on the most recent effect to expire.

Death must not rewrite sealed results. Proposed precise cleanup: if death finalizes at end N, retain actual occupancy through N for previously active Stagger, remove reservations from N+1 onward and admit no new hit-caused Stagger at N+1 for that dead recipient. If terminal removal occurs before step N, count only elapsed ticks <N. Retain admitted event history on the same registered lifetime, even after early termination, until natural aging or retirement. Repossession on the same living pawn retains both ledgers. Retirement clears runtime state; a replacement respawn has fresh identity/history. Same-pawn respawn semantics remain a separate future lifecycle decision, not an inferred reset.

## Numerical decision examples (OPEN-contract arithmetic, not runtime tests)

All intervals are half-open integer ticks at 60 Hz. S is first affected tick; hit-caused request tick is N=S-1. Tier is selected from prior admitted events before adding the current group. Except rows explicitly continuing a sequence, examples are independent copies of the input ledger.

Budget column B is the **maximum occupancy among all windows touched by the full candidate**: max over T in [S-119,S+D) of count(U intersect [T,T+120)), before/after admission. It is not raw lifetime duration or occupancy only at installation time. This definition explains rows where old occupancy has aged out of some windows. Event timestamps and controlled-tick intervals must be stored separately.

| # / scenario and input | Tier / rounded D | B before -> after | Admitted interval / new ticks / history | Final GAS state / expiry |
| --- | --- | --- | --- | --- |
| 1 First: empty ledger; S=100, request N=99 | 100% /18 | 0 ->18 | [100,118), +18, event100 | Stagger through117; expires before phases118, then Locomotion if no other blocker. |
| 2 Second 10 ticks later: U=[100,118), events{100}; S=110 | 50% /9 | 18 ->19 | [110,119), only +1; event110; union[100,119) | Stagger until119, not127. |
| 3 Third 20 ticks after first: continue row2, S=120, events{100,110} | 25% /5 | 19 ->24 | [120,125), +5, event120; gap[119,120) stays free | Stagger until125; no retroactive fill of gap. |
| 4 Three simultaneous requests: empty ledger; all N=99/S=100, base18 each | One 100% /18 | 0 ->18 | One [100,118), +18 and one event100, regardless of enumeration | One Stagger ownership interval, not 54 ticks or three tiers. |
| 5 Extension: U=[100,118), events{100}; S=115 | 50% /9 | 18 ->24 | [115,124), +6; event115; union[100,124) | Existing Stagger extends to124, not127 or136. |
| 6 Fully absorbed: U=[100,119), events{100,110}; S=112 | 25% /5 | 19 ->19 | Candidate[112,117) adds0; no new install/event, existing interval unchanged | Stagger remains until119. Successful Parry refund unaffected. |
| 7 Reach cap: events100/118/127/132 previously admitted consecutive intervals [100,118),[118,127),[127,132),[132,137); S=137 | 25% /5 | 37 ->42 | [137,142), +5, event137; union[100,142) | Stagger until142. At S=142 next 25%/5 has B42->42, d=0; suppressed, no event. |
| 8 DR boundary, independent trials: U=[100,118), events{100}; S=219 then separately S=220 | At219:50%/9; at220:100%/18 | At219:18->19; at220:17->18 | [219,228), +9 at219; separately [220,238), +18 at220. Event100 included at219, excluded at220 | New Stagger until228 or238. These are separate trials; do not insert event219 into the220 trial. |
| 9 Budget aging: saturated row7 ledger [100,142), events100/118/127/132/137; independent trials S=219,220,261 | 219:25%/5; 220:25%/5; 261:100%/18 | 219:42->42; 220:41->42; 261:0->18 | At219 none; at220 [220,225), +5; at261 [261,279), +18. Each trial starts from the same old ledger | At219 Locomotion if otherwise eligible; at220/261 Stagger to225/279. At261 last old tick141 cannot share a120 window with261. |
| 10 Simultaneous GB/Stagger: N=99 hit GuardBreak gives[100,136); empty Stagger ledger and S=100 | 100% /18 | 0 ->18 (GB excluded) | Stagger[100,118), +18, event100 | Both control tags; GuardBreak priority. Stagger expires118, actions still blocked until136. If Stagger instead outlives GB, it remains blocking after136. |
| 11 Death/retirement/respawn: row1 Stagger, death finalizes end108 | Original100%/18; no new tier | For W=[100,220): reservation18 -> actual9 ([100,109)); after retirement ledger empty | Drop[109,118), retain event100 on old lifetime. A new replacement atS=120 starts100%/18, B0->18, [120,138) | Dead on old pawn; no Locomotion gap. Retired old state gone; new pawn Stagger until138 if it receives this new request. Old sealed requests never transfer. |
| 12 Catch-up: emitted hit requests N=99/109/119 from rows1/2/3 are queued in correct tick membership; hitch drains steps99..128 | 100/50/25%, D18/9/5 | 0->18,18->19,19->24 at respective admissions | Same intervals/events as rows1/2/3; expire119 before S120, then125 | Stagger phases exactly as individual steps; Locomotion at128 if unblocked. Eight-step per World Tick cap may require several World Ticks; backlog is retained, no skipped combat ticks. |

Boundary witnesses: row8 at S219 window[100,220) contains old18 + tick219 =19; at S220 affected windows can contain at most18 after adding[220,238), even though old tail still exists. Row9 S219 window[100,220) already contains42, so tick219 fails. At S220 window[101,221) contains old41 + new tick220 =42; shifting that window trades old occupancy for new ticks and permits the five-tick prefix. Expiring event100 from DR does not erase its later occupied ticks from budget.

Additional partial-clip witness with a reachable ledger: start with row7's first four events at100/118/127/132, U=[100,137), occupancy37. An event atS136 has25%/5, candidate[136,141), adds4, yielding U=[100,141), occupancy41. AtS141,25%/5 candidate[141,146) admits only d=1, interval[141,142); occupancy41->42. The rejected four-tick tail is not queued. The event at141 is recorded once because it adds one tick.

## Remaining confirmation and final readiness

Confirm the fixed TD-18 profiles and missing effect semantics; admitted-extension-only DR with exact endpoints; S=N+1 delivery; max-base grouping and cutoff; union/max-end extension; all-window longest-prefix admission; independent GuardBreak overlap attribution; retained same-pawn death history and exact early-removal ownership. None is automatically APPROVED by this document. The numerical examples validate the internal arithmetic of the proposal, not balance, engine behavior or replication.

| Readiness gate | Final status | Blocked acceptance / next step |
| --- | --- | --- |
| TD-09 membership | APPROVED B | No change; GB36 independent, no action bypass. |
| TD-18 | OPEN | All four generic control profiles/semantics must be confirmed. |
| New DR/admission/overlap/budget/lifecycle | OPEN proposals | Confirm exact contract above; same-tick order, boundaries and suppression acceptance remain blocked. |
| CMB-017 | BLOCKED | Full generic effects, DR/cap boundary and server functional acceptance cannot pass before approval and implementation. |
| CMB-014 | BLOCKED | Foundation absent; later DEF-03/04, STA-04 and DMG-03/DEF-06 integration still require Parry implementation. |

Once decisions are approved, full CMB-017 can be implemented before CMB-014 without another prerequisite task or scope split. It must include the generic GAS/movement/replication infrastructure above, not defer that work silently. No additional standalone Stagger foundation should then be required before CMB-014; its normal snapshot/sealed-Parry/refund integration is still CMB-014 work. Approval alone never marks either implementation DONE.
