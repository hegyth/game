# CMB-013 readiness and approved decisions

Date: 2026-12-03. Current status: CMB-013 DONE. See [CMB013_VERIFICATION.md](CMB013_VERIFICATION.md) for implementation and final 46/46 validation. The readiness/proposal sections below preserve the pre-implementation record; TODO/not-started wording below is historical.

## Current approval and readiness

The user approved the proposed Stamina/exhaustion/GuardBreak architecture on 2026-12-03. TD-06 and TD-07 are **APPROVED**. The normative final contracts are in COMBAT_SPEC sections 7/9/10 and the integration contract in ARCHITECTURE. No approved numeric conflict was found: 60 Hz, maximum 100, regeneration 18/sec (+3 tenths/tick), delay 45 ticks, upkeep 12/sec (-2 tenths/tick), Block costs RoundHalfUp(BaseDamage * 0.20) = 23/36, GuardBreak 36 ticks.

Last positive actual spending in N sets LastSpendTick; no regeneration N..N+44, first eligible N+45 without same-tick spending. Ordering: control expiry/lifecycle -> phases/cancel/accepted spending -> Active upkeep -> shared snapshot -> resolve/sort/seal -> damage/resource spending -> Dead/surviving GuardBreak -> regeneration -> observers. Fixed-point tenths retain fractions through GAS integration and clamps.

Block requires positive Stamina. Upkeep starts at local tick 3; exhaustion before snapshot removes protection. Positive snapshot Stamina retains mitigation for all otherwise valid contacts; costs sum independently of attacker order, drain at most the remainder, and equality exhausts. Hit exhaustion finalizes after the batch, Dead first: hit in N controls [N+1,N+37); upkeep in N controls [N,N+36). Control is installed immediately at the applicable barrier and expires before phases/activation at the excluded endpoint. Continued Q requires a fresh press after GuardBreak. Cancel/death refund nothing; respawn starts a new resource lifecycle.

| Gate / task | Final status | Consequence |
| --- | --- | --- |
| CMB-012 | DONE | Foundation satisfied; acceptance unchanged |
| TD-06 / TD-07 | APPROVED | Decision gates satisfied |
| CMB-016 | DONE | Shared regeneration/spending hooks verified; see [CMB016_VERIFICATION.md](CMB016_VERIFICATION.md) |
| CMB-013 | TODO, unblocked | CMB-012/016 DONE and TD-06/07 APPROVED; implementation not started |
| TD-11 | OPEN until CMB-014 | No direct Block-to-Parry change |

CMB-016 has implemented and verified shared regeneration/spending hooks; CMB-013 later implements Block-specific consumers. Scope and acceptance criteria remain unchanged. The earlier approval task was documentation-only. CMB-016 now passed Editor build, focused 3/3 and full 44/44 (including real listen-server/two-client verification). Block-specific upkeep, costs and exhaustion remain unimplemented/unverified until CMB-013; historical 41/41 is not a new result.

## Historical proposal (superseded by approval above)

Everything below preserves the earlier review record verbatim. References below to OPEN, pending agreement, NOT APPROVED, recommendations, proposed alternatives and previous-task validation describe the pre-approval state only; they are not current statuses or alternatives to the final normative contracts above.

## Task and mandatory gates

TASKS defines CMB-013 as **Block Stamina and GuardBreak**: upkeep,
block-hit cost, insufficient-resource outcome, and 36-tick GuardBreak.
Acceptance is STA-03, STA-06 and DEF-07, with approved rounding/outcome;
verification requires tick-rate resource tests and a server functional test.

| Dependency | Current status | Readiness |
| --- | --- | --- |
| CMB-012 | DONE | PASS: activation/sector foundation exists |
| CMB-016 | TODO | BLOCKED: regeneration and reusable spending hooks missing |
| TD-06 | OPEN | BLOCKED: insufficient-resource hit outcome not approved |
| TD-07 | OPEN | BLOCKED: resource rounding not approved |

Approval of TD-06/07 alone does not satisfy CMB-016. Do not silently fold
regeneration into CMB-013 or mark CMB-016 complete from attribute support alone.

## Approved baseline

- Server Combat Clock: 60 Hz, contiguous integer ticks, eight-step bounded
  catch-up, half-open windows. GAS owns actions/effects and Character Movement
  owns movement/correction.
- Character-owned ASC and one AttributeSet: replicated Health/MaxHealth and
  Stamina/MaxStamina, clamps, standard RepNotify; initial 1000/1000 HP and
  100/100 Stamina through the TD-22 startup effect once per new pawn.
- Block startup [0,3), Active from 3, current-yaw inclusive +/-60 degrees;
  coincident horizontal centers do not qualify. Release/cancel ends Block.
- Block damage is RoundHalfUp(BaseDamage * 0.30): Light 35, Heavy 54;
  normal damage is 115/180. Attack costs remain zero.
- Upkeep 12/sec = 0.2/tick, without per-tick integer rounding. Hit cost is
  20% of incoming **base** damage, not reduced HP damage. Current costs are
  exactly 23/36; their integrality does not resolve TD-07 for fractional inputs.
- Exhaustion causes 36-tick GuardBreak. Regeneration is 18/sec = 0.3/tick,
  delayed 45 ticks by spending; CMB-016 owns its implementation.
- Block movement is Walk * 0.60 * directional factor. Sprint intent survives
  suppression and resumes only when the resulting state permits it.
- Shared defensive snapshot, immutable ordered HitBatch, pure damage calculation
  and server-created Instant damage GE already preserve simultaneous trades.

## Questions requiring explicit agreement

All recommendations below require confirmation; they are not defaults for coding.

| Question | Recommended decision | PvP, determinism and authority rationale | Future impact |
| --- | --- | --- | --- |
| TD-06: when 0 < available Stamina < hit cost, does this hit retain Block reduction? | Retain Block reduction for this hit, drain the remainder to zero, then GuardBreak. At zero before resolution, grant no protection. Exact equality also exhausts and GuardBreaks. | Gives a readable final defensive contact and a fixed punish window. Server alone resolves the captured resource; no client resource claim. This increases the value of a nearly empty guard and needs playtesting. | CMB-018 and NET tests need insufficient/equal/zero cases; future attacks inherit the rule. Alternative is full damage on insufficient Stamina, with a sharper resource threshold. |
| TD-07: what rounding applies to fractional block-hit costs? | Cost = floor(BaseDamage * 20 / 100 + 0.5) for nonnegative base damage, using exact rational arithmetic where representable. Round once per hit, never upkeep/regeneration per tick. | Matches damage RoundHalfUp, prevents platform float boundary differences; server computes costs. | Future base damage requires fractional/tie tests. This does not approve TD-08 Stagger rounding. |
| How do simultaneous hits share Stamina? | Resolve every contact against the same captured resource, retain each qualifying Block, aggregate their costs per target, clamp final Stamina to zero, and cause at most one GuardBreak. No sequential depletion between same-tick contacts. | Preserves TD-05 snapshot invariance and prevents actor ID/order from deciding which attacker bypasses guard. Allows multiple final blocked hits within one 1/60-second snapshot; this tradeoff requires explicit acceptance. | CMB-018 multi-attacker cases and future Parry priority integration must retain this contract. No Parry/refund cardinality is decided here. |
| When is upkeep charged, including startup, release and snapshot order? | Charge 0.2 only on participating Active Block ticks, first at local tick 3, after phase/release transitions and before snapshot. No startup or already-ended tick charge. If upkeep reaches zero, end Block and enter GuardBreak before snapshot, so that tick has no protection. | Exact boundaries, no delegate-order dependency; upkeep exhaustion is visible identically to all attackers. Active-only charging is a proposal, not specified today. | CMB-016 must coordinate resource processing with phase/snapshot barriers; catch-up must charge once per emitted tick. |
| What permits Block activation at empty Stamina, and does holding restart it? | Require positive Stamina at authoritative activation; no new entry cost. Reject zero; after GuardBreak require a fresh press rather than auto-restarting held Block. | Prevents free zero-resource protection and implicit input buffering. Keeps standard GAS rejection/correction. | Owner prediction tests need stale-positive/authoritative-zero rejection; no new Block-to-Parry rule. |
| What exact spending/delay boundary is shared with CMB-016? | Every actual positive spend (including partial drain/upkeep) refreshes last-spend tick N; no regeneration at N through N+44, first eligible at N+45 if no new spend. Spending wins over regeneration on that tick. Do not add a separate regeneration ban by state. | One integer boundary and one spending API prevent frame-dependent recovery and duplicated regen logic. Server alone mutates attributes. | Confirm in CMB-016 before implementation; future Dodge/Parry spending uses the same hook, refunds need their own documented semantics. |
| How are GuardBreak timing and same-tick consequences finalized? | GAS effect grants existing GuardBreak tag; existing cancellation filters end Block. Clock removes the owned effect at G+36, never by wall-time expiry: active [G,G+36). Hit-caused entry is finalized after all sealed damage/resource results, with Dead taking precedence; its full-tick interval starts at G=N+1 (see the precise timeline below). Upkeep-caused entry occurs before snapshot. One entry per target/tick, no refresh from that batch. | Exact control interval even during backlog, no erased trade, no transient living action after death; server owns effect and deadline. | CMB-017 later defines stacking/control budget under OPEN TD-09. Do not decide cap membership, DR or generic movement locks in CMB-013. |

The timing/aggregation rows are necessary clarifications for TD-06 integration,
not newly approved technical decisions. No generic crowd-control framework,
Parry, Block-to-Parry or CMB-014 work is authorized by this proposal.

## Existing implementation and required integration

Relevant source inspection confirms:

- `VelrathBlockAbility.cpp`: LocalPredicted hold/release via WaitInputRelease,
  sustained timing and attack cancel integration; no resource spending/upkeep.
- `VelrathAttributeSet.cpp`: existing Stamina replication and clamps are usable;
  there is no need for a second resource attribute or client authority.
- `VelrathCombatDamage.cpp`: ResolveBlock currently requires snapshot Stamina
  >= base * 0.2 without spending. Under the proposed TD-06 it must distinguish
  positive insufficient Stamina from zero while retaining geometry/readiness.
  Pure HP arithmetic and 35/54/115/180 remain unchanged.
- `VelrathCombatClockSubsystem.cpp`: all phases advance, pawns are captured once,
  contacts resolve, sort and seal, then all damage is calculated/applied before
  death cleanup. Resource integration must occur at explicit barriers, not in
  arbitrary CombatStep observers. Never mutate the published const batches.
- `VelrathCombatHitBatch.h`: snapshot already captures Stamina, tags, yaw and
  readiness; hit currently seals bBlocked only. Seal the approved resource cost
  and exhaustion intent or an immutable associated resource result before
  application; do not reconstruct costs from live action/ASC state afterward.
- `VelrathCombatGameplayAbility.cpp` and Character tag handling already reject
  action activation during GuardBreak and support selective cancellation and
  Locomotion restoration. Production exhaustion-triggered effect/deadline is
  still missing. Do not interpret these hooks as implemented GuardBreak.

Use CMB-016's reusable authoritative spend/delay hooks and GAS Instant resource
effects. Preserve fractional accumulation independently of float replication
roundoff; no integer truncation per tick. Apply each tick's resource transaction
once, with epoch/tick replay protection before callbacks, as damage already does.
Reject retired/unavailable targets and never retarget a replacement pawn.
Cleanup must remove owned control/resource tracking on retirement and epoch end;
same-pawn repossession must not reset resources, replacement starts fresh.

This retains CMB-001 clock/catch-up, CMB-002/003 states/windows, CMB-004/005 attack
timings/costs, CMB-006/007 geometry/dedup, CMB-008 Active scheduling,
CMB-009 snapshot/trades, CMB-010 arithmetic, CMB-011 damage/death and
CMB-012 Block startup/sector/movement/Sprint/input contracts.

## Acceptance matrix and deferred validation

PASS below means source/document readiness only, not a new runtime test pass.

| Criterion | Status | Evidence / required verification |
| --- | --- | --- |
| CMB-012 prerequisite | PASS | DONE record and relevant Block/snapshot/damage source inspected |
| CMB-016 prerequisite | BLOCKED | TODO; spending/delay/precise regeneration not implemented |
| TD-06 / TD-07 approval | BLOCKED | Both OPEN in TASKS |
| STA-03 upkeep 12/sec | BLOCKED | No production upkeep; test 60 Active ticks = 12, startup/release boundaries and catch-up |
| STA-06 hit cost | BLOCKED | No spending and no approved fractional rounding; test 23/36 and synthetic fractional ties |
| DEF-07 36-tick GuardBreak | BLOCKED | No production exhaustion effect/deadline; test zero/equality/insufficient, G+35/G+36 |
| Snapshot/trade compatibility | PASS | Integration points exist; future runtime resource/trade regression still required |
| Authority/replication/lifecycle/prediction | BLOCKED | Future server, owner and remote observations; invalid client mutation, stale prediction correction, cancel/death/replacement cleanup |

After decisions and CMB-016 are complete, implementation must run Editor build,
focused boundary/resource/Block/Health/trade/lifecycle tests, listen-server
CQTest with two independent clients, full Scripts/Test.ps1, git diff --check and
git status. Include shuffled simultaneous-hit order, exactly-once consumption,
fractional accumulation and multiplayer Stamina convergence. No new tests or
builds were run for this documentation-only readiness task; historical 41/41
and multiplayer PASS from CMB-012 are baseline evidence, not rerun results.

## Concrete documentation changes after approval

1. TASKS: set TD-06/07 to APPROVED only after explicit confirmation and copy the
   confirmed rules into their owning spec. Keep CMB-013 BLOCKED until CMB-016
   is actually DONE; do not change unrelated TD or CMB-014.
2. COMBAT_SPEC sections 7/9/10: replace the open exhaustion/rounding passages
   with the confirmed table rules, including snapshot aggregation, upkeep and
   spending boundaries, exact equality/zero and GuardBreak interval.
3. ARCHITECTURE section 5 / Block notes: document the resource barrier before
   snapshot, immutable resource outcomes and once-only application/finalization;
   retain Character ASC, GAS and clock ownership.
4. Add focused acceptance cases to the eventual implementation verification
   record; no PASS claim until actual execution.

The reviewable proposed rule text is the recommendation column above. Pending
confirmation, the owning specification and all TD statuses remain unchanged.


## Consolidated proposal for review (2026-12-03, NOT APPROVED)

This section makes the earlier recommendations precise. In particular it defines
G for hit exhaustion; do not interpret post-batch entry as 36 complete ticks
starting before that batch. No implementation or normative spec change is made.

### Requirement audit

| Requirement | Already approved | Still requires agreement |
| --- | --- | --- |
| STA-03 | Upkeep 12/sec with fractional accumulation | Active-only charge, first/last tick, pre-snapshot exhaustion |
| STA-06 / TD-07 | 20% of incoming base damage; Light 23 / Heavy 36 | RoundHalfUp for fractional costs, not HP damage as input |
| DEF-07 / TD-06 | Exhaustion while blocking causes 36-tick GuardBreak | Insufficient/equal/zero cases, simultaneous aggregate, entry boundary |
| CMB-016 / STA-01/02 | Max 100, regeneration 18/sec, delay 45 ticks; authoritative reusable spending hooks | Exact delay endpoint, spending versus regeneration barrier, numerical representation and lifecycle |
| CMB-013 | Upkeep, hit costs, insufficient-resource outcome, GuardBreak; requires CMB-012/016 and TD-06/07 | All proposed Block policies below |

The 60 Hz clock, Startup [0,3), inclusive sector +/-60 degrees, current-yaw
snapshot, damage 35/54, zero attack costs and simultaneous lethal trades remain
unchanged. TD-11 remains OPEN for CMB-014; no direct Block-to-Parry is added.
TD-08/09/18 control/rounding decisions are outside this proposal.

### Proposed TD-06 contract

Let S be the target's Stamina in the shared defensive snapshot AFTER this tick's
upkeep; let C be the sum of rounded costs of unique successful Block contacts.
Other defensive priorities and sector/startup checks still apply first.

- S > 0: every otherwise qualifying Block contact keeps its existing mitigation,
  including a hit costing more than S. No sequential affordability checks.
- Spend min(S,C) once per target, with final Stamina max(0,S-C). C >= S with
  C > 0 exhausts, including equality. A positive remainder does not exhaust.
- S = 0 provides no Block mitigation. Active Block at zero is exhausted before
  capture, even if zero came from an earlier authoritative resource operation.
- Aggregate over successful Block contacts only. A rear hit, an invulnerability
  rejection or a higher-priority defense does not produce a Block cost.
- Seal per-contact defense/cost and a per-target resource outcome derived from
  the same snapshot. Neither damage calculation nor Health application reads
  live Stamina to revise a sealed outcome. Sorting remains TD-05's existing key.
- Hit exhaustion is a pending consequence until ALL current batch damage and
  resource applications complete. End Block/apply the owned GuardBreak state
  at that finalization barrier, before external observers or new activations.
  Dead takes precedence; do not add GuardBreak to a target killed by this batch.
  Do not remove any saved outgoing trade because its attacker exhausted or died.

For hit exhaustion in tick N, control is installed at the end of N with expiry
N+37; the 36 full affected resolution ticks are [N+1,N+37). There is no input
window between finalization and N+1. This is the recommended interpretation,
requiring confirmation. Alternative: count the already-resolved N as the first
of [N,N+36), leaving only 35 subsequent full ticks; rejected because it hides a
shortened punish window. For upkeep exhaustion BEFORE capture at tick N, the
36 affected ticks are [N,N+36). Remove the owned effect before phases/activation
and snapshot at its expiry tick; no wall-time GAS duration decides the boundary.
No new stacking, refresh, control budget or diminishing-return policy is set.

Example: after upkeep S=30, simultaneous Light+Heavy gives C=23+36=59.
Both hits deal blocked damage (35 and 54), total spend is 30, and only one
GuardBreak is scheduled. Reversing attacker enumeration or stable IDs changes
neither HP nor Stamina nor the deadline. The full nominal cost is retained for
diagnostics; do not allocate the available 30 to individual attackers as a
priority/refund rule. With S=59 the same two hits also exhaust. With S>59 they
do not. With S=0 neither is blocked. These are post-upkeep values.

### Proposed TD-07 precision contract

Cost per successful Block contact = RoundHalfUp(BaseDamage * 20 / 100), once.
For nonnegative integer base B this is floor((B+2)/5), using checked/widened
integer arithmetic; for rational data compute the exact rational result before
rounding. Light=23, Heavy=36. A synthetic base 117.5 gives cost 23.5 -> 24;
base 117 gives 23.4 -> 23. No float epsilon or per-tick integer rounding.
This does not approve fractional base-damage content or TD-08 Stagger rounding.

Recommend exact integer tenths of Stamina for the currently approved resource
magnitudes: upkeep consumes 2 units/tick, regeneration adds 3, Max=1000,
Light/Heavy cost=230/360 units. This scale is a representation, not a balance
parameter or a new replicated attribute. All current costs/refunds are exactly
representable. Clamp in exact units; at Max discard excess, never bank it for a
later spend. Validate representability at authoritative resource boundaries;
future magnitudes not expressible in tenths require an explicit extension, not
silent quantization. Do not recover the accumulator each tick by rounding the
replicated float. GAS remains the canonical attribute/effect interface: apply
server Instant GE deltas and keep its backing exact calculation/remainder
coherent with accepted mutations, initialization and clamps. This is not a
second independently writable resource system. Unsupported external writes
must be detected rather than silently destroying fractional precision.

Alternative: exact rational remainders for rates; valid but more complex for
this approved magnitude set. Repeated float addition or rounding 0.2/0.3 to an
integer every tick is rejected. CMB-016 must establish the exact integration
with GAS before CMB-013 consumes it. Verify 60 upkeep ticks consume exactly 12,
60 eligible regen ticks recover 18, long runs/mixed transactions, clamping,
catch-up partitioning and server/client convergence within attribute transport
precision; clients do not drive accounting.

### Nine boundary decisions (all recommendations pending confirmation)

| Question | Alternatives | Recommendation and reason | CMB-016 / CMB-013 consequence |
| --- | --- | --- | --- |
| 1. Startup upkeep | Charge from activation; charge only Active | Active only, first charge at local tick 3; release/cancel processed before upkeep pays nothing that tick. Startup has no protection, so no upkeep. | 016 exposes tick spend hook; 013 owns phase predicate and exact first/last charge. |
| 2. Activation at zero | Allow startup at zero; require S>0; require full first upkeep | Require authoritative S>0, no new entry cost. Positive but <0.2 may enter Startup and exhaust on first Active charge. Reject zero and correct prediction. | 016 provides exact read; 013 gates activation. Fresh press after GuardBreak, no held-input auto-restart. |
| 3. Upkeep without hit | Release Block only; GuardBreak now; defer until a hit | Spend min(S,0.2); reaching zero ends Block and applies GuardBreak before snapshot, even with no hit. Matches DEF-07. | 016 reports actual spend/zero result; 013 handles state and [N,N+36). |
| 4. Exhaustion boundaries | Strict insufficiency only; include equality; count consumed tick in duration | Include equality, distinguish pre-capture upkeep from post-batch hit exhaustion with intervals above. No double entry/refresh from the same batch. | 016 exposes exact comparisons; 013 owns pending exhaustion and deadline. |
| 5. Spending delay | Reset on request; reset on actual debit; restart on Block exit | Only positive actual debit refreshes N. Zero cost/rejected spend does not. No regen N..N+44; first eligible N+45. Regen/refund does not itself refresh; no artificial delay on release. | 016 owns last-spend tick and spending-wins semantics; 013 routes upkeep/partial/aggregate drains through it. |
| 6. Tick order | Regen before capture; interleaved callbacks; fixed barriers with regen last | Phases/release -> spending/upkeep -> snapshot -> resolve/seal -> calculate/apply -> death/control finalize -> eligible regen -> observers. Regen cannot rescue Block within the same snapshot. | 016 establishes pre/post barriers and late-spend suppression; 013 plugs in without callback-order dependence. |
| 7. Two unaffordable hits | First affordable hit wins; prorate mitigation; aggregate | Both qualify against positive S, both keep mitigation, aggregate costs, clamp once, one exhaustion. This accepts the value of multiple final blocks within 1/60 sec. | 016 supports one aggregate partial debit; 013 derives it from sealed contacts. |
| 8. Attacker ordering | Sequential live reads; snapshot-only results | Shared immutable S and defenses plus commutative exact cost sum. Stable TD-05 ordering remains for records/application, never allocation priority. | 016 transaction identity prevents duplicate spend; 013 must pass shuffled-order trade/resource regressions. |
| 9. Cancel/death/respawn | Refund on cancel; carry old timers to replacement; preserve pawn lifetime | Cancel before snapshot excludes action/upkeep; cancel after seal cannot erase saved damage/cost. No refund/reset on cancel. Dead wins after all damage; no regen or new GuardBreak while Dead. Stop obsolete work on retirement; replacement initializes once at 100 and clears old remainder/delay/deadline. Same-pawn repossession retains resource/delay/control. | 016 guards life/epoch/tick and freezes dead regeneration; 013 removes owned Block/GuardBreak tracking on retirement. No new respawn policy. |

Detailed tick order: first expire due control and process authoritative lifecycle,
phase/cancel and accepted action spends; then charge Active upkeep; then capture
all defensive state once. Collect, deduplicate, resolve, sort and seal all hits;
freeze derived damage and resource results before any application. Apply all
Health results through existing GAS damage flow and each live target's resource
transaction exactly once; resource callbacks must not initiate terminal cleanup
mid-batch. Finalize Dead first and surviving pending GuardBreak second. Perform
regeneration last for live, initialized pawns only if no positive spend occurred
in this tick and delay has elapsed, then publish observers. Accepted input cannot
interleave with capture/application. Pre-capture failed activation remains
failed even if post-batch regeneration makes Stamina positive. No additional
state-wide regeneration ban is proposed for Startup, Blocking or GuardBreak;
positive upkeep already suppresses it, and GuardBreak itself is not a spend.

For death with a valid sealed Block contact, consume that recorded resource cost
before Dead finalization; do not refund because the same batch was lethal.
Unavailable/retired destination records are skipped explicitly, never redirected
to the new pawn. Missing attackers do not invalidate sealed damage or Block cost.

### CMB-016 readiness and implementation order

Declared dependencies are **GAS-004 and CMB-001 only**, both DONE. There is no
cycle: CMB-013 depends on CMB-016, never the reverse. TD-06/07 gate Block policy,
not the generic regeneration task. CMB-016 can be implemented independently of
approval of insufficient-hit mitigation and hit-cost rounding. It still needs
agreement on its shared boundary contract (delay endpoint, positive-debit
notification, spending-before-regen barriers, precision, dead/lifetime cleanup).
It must not implement upkeep, Block affordability, contact aggregation or
GuardBreak merely to provide spending hooks; synthetic consumers can validate
the hooks. Conversely CMB-013 cannot call raw attribute support 'CMB-016 DONE'.

Minimal safe order:

1. Explicitly approve shared CMB-016 semantics and proposed TD-06/07 plus Block
   boundary policies. Record approved text in the owning spec/architecture and
   update TD statuses only after that agreement. It is also possible to approve
   the CMB-016 subset first while leaving TD-06/07 OPEN.
2. Implement CMB-016 only: precise regeneration, 45-tick delay, full-cost and
   actual-debit notifications/partial-spend capability for future consumers,
   once-only server GAS integration, replication and lifecycle. Run Editor
   build and relevant resource/PIE tests then; mark DONE only with evidence.
3. Implement CMB-013 only after CMB-016 DONE and all Block decisions approved:
   Active upkeep, sealed aggregate costs, exhaustion finalization and deadlines.
   Verify STA-03/06, DEF-07, damage/trades, permutation, catch-up, death and
   listen-server/owner/remote behavior; then required regression checks.

TASKS needs a readiness reference/clarification only, not a dependency reversal
or expansion of scope. CMB-016 stays TODO; CMB-013 stays BLOCKED; TD-06/07 and
TD-11 stay OPEN. Implementation is not authorized by this document.

### Explicit approval checklist

User agreement is needed for: (A) last-hit mitigation including equality/zero
and simultaneous aggregation; (B) per-hit RoundHalfUp; (C) Active-only upkeep,
positive activation gate and no held-input restart; (D) upkeep-before-snapshot
GuardBreak and post-batch hit entry with 36 full ticks from N+1; (E) actual-debit
delay N..N+44 / first regen N+45, spending wins, regen after batch; (F) exact
fractional accounting proposal and no extra regen ban except Dead; (G) cancel,
death, repossession and replacement behavior above. Existing numerical balance
values do not need reapproval. No recommendation in A-G is silently normative.

### Validation of this documentation revision

Only this readiness file and the narrow TASKS clarification were edited.
COMBAT_SPEC, ARCHITECTURE, C++ and Content were not changed by this task.
Editor build and Automation Suite were deliberately not run, as requested;
41/41 is historical evidence only. Runtime, numerical implementation and
multiplayer compatibility remain unverified proposals pending implementation.
Git whitespace check and working-tree status are recorded in the task response.
