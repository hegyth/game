# CMB-014 readiness: Parry agreement and Stagger foundation

Date: 2026-12-03. Documentation only; no C++ or Content implementation. TD-08/09/10/11/18 APPROVED; CMB-017 TODO (unblocked, not started); CMB-014 BLOCKED pending implemented/verified Stagger infrastructure. This agreement supersedes earlier proposals in this document. Historical 46/46 Automation PASS does not verify Parry.

## Current finalization update (2026-12-03)

This update supersedes earlier OPEN labels below for numeric values and Stagger admission/overlap. The user has confirmed max-base grouping, S-120<E<S admitted-extension-only history, DR then RoundHalfUp then longest-prefix all-window budget admission, future reservations, and independent Stagger calendar even during GuardBreak. Generic Stagger18 shares Parry history/budget. Parry base18, zero-damage success and single refund remain unchanged even when control is suppressed. GuardBreak36 is never shortened or removed by Stagger.

[Current CMB017 decision record](CMB017_READINESS.md#current-decision-record-2026-12-03-supersedes-historical-proposals-below) records approved values, checked twelve numerical cases, lifecycle/replication boundaries and the final F1/S1/K1/K2 effect semantics. TD-18 is APPROVED and full CMB-017 TODO, unblocked and not started. Future Dodge/control integration belongs to CMB-015/TD-13 and does not block CMB-017. Earlier OPEN/BLOCKED proposal tables below are historical where superseded.

CMB-014 remains BLOCKED by the missing implemented/verified Stagger/DR/budget foundation. TD-18 is not a new direct Parry dependency; it is now resolved for the preferred full CMB-017-first schedule. No new prerequisite task/scope split, no Parry implementation or runtime acceptance, and no DONE transition is made here.

## Evidence and compatibility

Reviewed AGENTS, TASKS, COMBAT_SPEC sections 5/7/9/10/11 and acceptance tables, ARCHITECTURE timing/batches/control integration, and the previous readiness analysis. Focused source evidence: BlockAbility GAS activation/release; CombatDamage's existing Block directional predicate; CombatClockSubsystem snapshot and resource application. No full-project audit or runtime execution.

CMB-007 deduplicates action instance plus target pawn lifetime across the entire attack. Thus all *unique* valid contacts may succeed without repeat Hurtbox/tick/refund exploits. TD-05 explicitly left Parry cardinality/refund undecided; this agreement supplies that policy without changing immutable order or outgoing trades. CMB-016 supplies full authoritative debit and exact tenths, clamp, LastSpendTick and refund accounting; use those APIs rather than a second resource store. GAS supplies action tags, activation keys and interruption, while server combat ticks determine final windows. No compatibility conflict was found in the contracts. Parry itself remains absent; compatibility is document/source analysis, not a runtime test.

Pure damage calculation already supports Parried -> 0 but runtime dispatch only resolves Block/Unguarded. Snapshot has no Parry action readiness/refund history. The positive-damage application path needs independent refund/control consumption even for 0 damage. GuardBreak exists; a Stagger/DR/budget foundation does not. These remain implementation work.

## APPROVED parameters and contact contract

| Item | Contract |
| --- | --- |
| TD-08 | Exact rational RoundHalfUp after DR and before budget clipping; 18 * 100/50/25% -> 18/9/5 ticks. TD-06/07 unchanged. |
| TD-10 | Full sector 120 degrees, half-angle 60; current authoritative defender yaw and defender-to-attacker horizontal combat-center vector from the same defensive snapshot. |
| Sector boundaries | Reuse existing Block numerical predicate: finite spatial/yaw inputs; horizontal offset squared > UE_SMALL_NUMBER; normalized forward dot >= 0.5 - 1e-9. Exact +/-60 accepted; clearly outside tolerance and rear rejected; coincident/near-degenerate centers rejected. Tolerance is numerical, not an added authored angle. |
| Geometry/authority | HitVolume/Hurtbox still establish contact. Server checks direction; animation, camera and local predictions cannot approve it. |
| Timing from activation A | Startup [A,A+2), Active [A+2,A+8), Recovery [A+8,A+26); end A+26. |
| Cooldown | [A,A+36); A+35 rejects, A+36 permits only an otherwise eligible fresh activation. No reset on success/interruption/end. |
| Resource | Full 18 prepaid (180 exact tenths), no partial payment; <18 rejects, =18 works with zero remainder. Prepaid zero neither cancels Parry nor triggers GuardBreak. |
| Contacts | Every eligible unique contact during all of Active may succeed, including multiple attackers and later Active ticks. No additional target cap. Success never consumes/extends Active or skips Recovery. |
| Refund | First sealed success authorizes one 12-Stamina refund per Parry activation; no later contact/tick/replay credit. Failed committed activation costs 18; successful activation's own net cost is 6 before external changes/clamping. |
| Damage/control | Success seals 0 damage before the formula, no Block cost and attacker Stagger intent; base 18 before DR/budget. Control clipping to 0 does not revoke success/refund. |

Refund uses original action/pawn identity, exact CMB-016 accounting and maximum clamp. Refund does not count as spending or reset regeneration delay; the positive activation debit does. Mark transaction consumption before callbacks. Cancellation or death alone never produces a refund; no old outcome redirects to a replacement pawn.

No approved decision contradicts this contract. TD-07 did not itself approve Stagger rounding: TD-08 now explicitly does. TD-10 deliberately selects the same envelope as Block rather than inferring approval from it.

## Lifecycle and deterministic integration recommendations

TD-11 prohibits direct Block -> Parry during Startup/Active: reject without ending Block, cost or cooldown. A separately completed Block release permits fresh eligible Locomotion activation without an extra delay or guaranteed intervening vulnerable tick. Release/activation delivery order is resolved on the server. No input buffer or automatic held-input retry is introduced.

No normal Parry cancel is authored; input release/success does not cancel. Recommend opting into existing Stagger/GuardBreak interruption. Rejected pre-commit activation starts neither debit nor cooldown; committed interruption does not roll them back. Death/retirement end active abilities and remove owned tasks/timing/tags. Respawn/replacement has an independent lifecycle and new epoch-scoped pawn identity; same-pawn reinitialization must not duplicate/reset cost, refund consumption or committed cooldown.

Capture action/readiness/refund state once at the defensive barrier. Retain ordered keys (CombatTick, AttackerCombatId, ActionInstanceId, TargetCombatId). Seal explicit per-contact outcomes, one refund transaction per action and grouped control outcomes before live mutation. Consume all saved outcomes before terminal cleanup with Dead priority. Pre-capture termination removes readiness; post-seal cancellation/death cannot erase another outgoing trade. Retired/unavailable destinations are skipped, never replaced. Resolve death eligibility for actual new control at finalization; do not charge history for control never installed. Detailed ledger reconciliation below needs agreement.

Reuse GAS prediction keys, correction and existing sparse clock/action anchors. Replicate server-owned GE/tags plus control identity/start/end transitions where presentation needs them. Clients may estimate presentation, never duration, refund or success. No per-tick RPC, second clock or rewind is introduced. Determinism means identical recorded authoritative inputs, not identical packet arrival or physics lockstep.

## Stagger / DR contract and proposed exact admission rules

Established requirements: rolling DR 120 ticks per target; base Parry Stagger 18; stages 100%, 50%, 25% -> 18/9/5 under APPROVED TD-08, then budget clipping. Same target/tick forms one DR event; simultaneous durations do not add. Count actual overlapping controlled intervals once. Damage/sealed hit outcomes remain unchanged by subsequent control.

The following exact operational rules are **PROPOSED**, requiring separate confirmation before implementation. TD-09 membership is approved; [CMB017_READINESS.md](CMB017_READINESS.md) consolidates and clarifies these proposals:

- Aggregate same-recipient/tick intents using greatest base duration, stable contact key for metadata ties; distinct recipients remain independent. Existing interval and a later admitted interval merge by union/max end, never additive duration.
- Hit-caused Stagger sealed in N installs at end N before observers/new activations and affects [N+1,N+1+D). D=0 installs nothing; expiry is excluded and processed before action phases. This preserves current-tick trades and avoids a callback activation gap, following GuardBreak's next-tick pattern.
- Stamp an admitted DR event at its first affected tick S. Prior starts E count iff S-120 < E < S; after aggregation, the current event selects the next tier. E=S-120 excluded, E=S-119 included. A group increments history once only if it adds actual controlled ticks; fully absorbed or budget-rejected intents do not increment. Whether denied attempts should instead advance DR is a separate balance choice requiring confirmation.
- Maintain union of actual history and scheduled admitted intervals. Admit the longest integer prefix starting at the proposed boundary such that **every affected** half-open rolling window [T,T+120) contains <=42 counted ticks. Check future occupancy as well as history; checking only installation time is insufficient. Never queue a rejected tail to start later.
- Reconcile planned ledgers with terminal outcomes: dead/retired recipients install no new control and consume no new event; early authoritative termination records only actual elapsed loss, removes unused scheduled tail, and cannot rewrite sealed damage/refund or earlier consumed events. Preserve history on ordinary expiry/cancel and same-pawn repossession; clear on retirement/epoch reset; replacement starts fresh. Decide this policy before coding to avoid phantom budget or cancel-to-reset exploits.

TD-09 now explicitly excludes GuardBreak; these operational proposals do not modify its full duration.

## TD-09 alternatives: B APPROVED; historical comparison

These are design assessments, not measured balance results.

| Variant | Balance and continuous-control risk | Deterministic boundaries | TD-06 compatibility |
| --- | --- | --- | --- |
| A: shared Stagger + GuardBreak budget | Strict 42/120 limits total counted control; 36 GuardBreak leaves at most 6 Stagger ticks in the same window. Repeated GuardBreak must be shortened/rejected when saturated, preventing unlimited counted chains. Future hard controls can share the same ceiling. | One interval union and longest-prefix admission; exact next-tick/upkeep start and half-open expiry. | Conflicts with guaranteed 36 ticks when capacity <36; requires separately reopening TD-06. Cannot adopt silently. |
| B: Stagger-only budget; GuardBreak excluded | Preserves current GuardBreak punish and caps Stagger chains. Does NOT guarantee total 42/120: disjoint GuardBreak 36 + Stagger 18 already gives 54. Repeated GuardBreak or mixed controls can exceed the cap and may sustain control if resource/activation conditions allow; no universal anti-chain guarantee. Future effects need explicit membership. | Union of Stagger intervals only; proposed overlap attribution does not subtract GuardBreak (still requires separate confirmation). GuardBreak keeps its own fixed boundaries. | Preserves approved full 36 ticks and exhaustion logic. Lowest implementation/policy risk. |
| C: shared accounting with GuardBreak exceptions | If GuardBreak may overflow, total cap ceases to be strict; repeated guaranteed exceptions still allow long chains. Immunity/lockout or suppressing repeated GuardBreak could bound chains but adds new balance rules. Priority alone cannot satisfy both guarantees. | Requires explicit overflow/debt, exception expiry and repeat-admission rules. Debt may suppress Stagger until occupancy ages out; no ambiguous negative budget. | Allow-full overflow preserves duration but changes cap meaning. Reject/shorten/immune GuardBreak reopens TD-06. More policy and boundary complexity. |

**APPROVED by user: B for the initial implementation**, with an explicitly named Stagger cap of 42/120 and GuardBreak outside it. This preserves TD-06 without pretending to solve all hard-control chains. Do not silently add GuardBreak DR, immunity, repeated-entry suppression or shorter duration. The Stagger-only budget excludes independently applied Flinch/Knockback/Slow; their values and any separate protections remain OPEN under TD-18. If a universal hard-control ceiling is required, choose A and explicitly revise TD-06 instead. C offers no free reconciliation.

TD-09 is **APPROVED for membership**: B, Stagger-only. Exact overlap attribution and event/history rules remain separate OPEN proposals, not reasons to label TD-09 OPEN. Stagger cannot bypass GuardBreak action blocking or modify its owned tag/deadline. Repeated GuardBreak protection and future effect contracts are not added by this approval.

## CMB-017 scope and minimum prerequisite acceptance

Exact TASKS scope: implement approved control effects, rolling window, DR and 42-tick cap after decisions resolve. Dependencies: CMB-002, CMB-001, TD-08, TD-09, TD-18. Acceptance: approved control types have deterministic integer durations; cap/DR pass boundary tests. Verification: rolling-window automation and server functional test. CMB-002/001 DONE and TD-08 APPROVED; TD-09 membership is APPROVED; generic values in TD-18 and operational Stagger proposals remain OPEN. CMB-017 remains BLOCKED, not implemented.

**Full CMB-017 can run before CMB-014** once TD-18 and operational Stagger policies resolve: it has no CMB-014 dependency, so no cycle or task-ID change is needed. Its control tests can submit authoritative test intents without a production Parry ability. Completing it includes every approved generic control effect/value, not just Stagger.

Alternative **proposed, not enacted** narrow Stagger prerequisite slice, with independent acceptance:

1. Server Stagger GE/tag delivery and selective GAS interruption, no client admission; hit-caused start/expiry and D=0 follow agreed integer boundaries. Standalone intent tests require no Parry.
2. Per-pawn rolling event history, exact 18/9/5 scaling, same-target/tick grouping, no additive stacking; shuffled intents yield identical sealed records. Test E=S-120/S-119 and fully absorbed/denied attempts under agreed policy.
3. Actual/scheduled interval union and 42/120 admission under approved membership; test 41+1, 42+0, partial clip, overlaps, window edges and future reservations. GuardBreak stays full 36 under B; tests must explicitly show this is not a universal control cap.
4. Immutable/idempotent batch application, zero-damage control consumption, preserved outgoing trades and terminal precedence; replay/reentrant callbacks cannot duplicate control/history. Expiry, early cancel, death, retirement, same-pawn reinitialization, replacement and catch-up have explicit ownership and ledger cleanup.
5. Deterministic server control anchors/GE tags replicate to owner and remote; actual listen-server/two-client tests prove correction, expiry and lifecycle isolation. Client cannot choose tier/duration. Editor build plus focused and full tests through Scripts/Build.ps1 and Scripts/Test.ps1 are required during implementation.

The remainder stays visibly under CMB-017: approved Flinch, generic Stagger values, non-Rift Slow, Knockback and their agreed ledger/DR membership, tests and functional coverage under TD-18/09. A slice does not mark CMB-017 DONE or waive any acceptance. No task split/dependency edit is enacted here.

Preferred authorized order: confirm operational rules and TD-18; complete full CMB-017 first; implement/verify foundation; then implement CMB-014 using it and validate DEF-03/04, STA-04 plus DMG-03/DEF-06 integration. Only then assess DONE. Infrastructure should precede Parry; flat 18 with DR deferred cannot satisfy CS 11.

## Remaining questions and readiness

| Item | Current state / next requirement |
| --- | --- |
| TD-08/10/11 | APPROVED; implementation tests still needed. |
| Contact/refund/prepaid Active contract | Recorded in CS 10; compatible with CMB-007, TD-05 and CMB-016. |
| TD-09 | APPROVED B; exact event/history/admission/lifecycle proposals remain separate OPEN gates. |
| TD-18 / full CMB-017 | OPEN generic values; CMB-017 BLOCKED. |
| Foundation ownership | Full CMB-017-first preferred and authorized; existing IDs/dependencies retained. Historical narrow split remains an unselected alternative. |
| CMB-014 | BLOCKED, not started; mandatory control decisions and infrastructure unresolved. |

Future Parry checks: ticks 0/1/2/7/8/25/26, cooldown 35/36, resource <18/=18 and zero residual, both sector edges/tolerance/degenerate centers/current yaw, multiple attackers and later success with one refund, unchanged CMB-007 reservations, shuffled/replayed batches, capped-zero Stagger with success/refund preserved, mutual/lethal trades, cancel/death/replacement, catch-up and real owner/remote replication. These are plans, not PASS evidence.

Documentation validation: git diff --check and git status only. No Editor build, Automation Suite, C++/Content edits, commit or push. Historical 46/46 suite and multiplayer results remain historical. Existing user work is preserved.


Current CMB-017 contract and readiness matrix: [CMB017_READINESS.md](CMB017_READINESS.md). Full CMB-017 completion removes the foundation gate for CMB-014; it does not implement Parry or establish its runtime acceptance. TD-18 generic values do not change approved Parry base 18. No CMB-014 implementation is started.


Final decision-analysis update (2026-12-03): CMB017 readiness now includes [twelve numerical examples](CMB017_READINESS.md#numerical-decision-examples-open-contract-arithmetic-not-runtime-tests), exact prefix/union semantics and the GuardBreak attribution comparison. TD-18 and those detailed rules remain OPEN proposals; TD-09 B remains APPROVED. Successful Parry and its one refund do not depend on admitted Stagger duration. Full CMB-017 completion should supply the entire control foundation; CMB-014 still owns Parry-specific snapshot/sealed-outcome/refund integration and acceptance. No extra standalone foundation task is introduced and CMB-014 remains BLOCKED.
