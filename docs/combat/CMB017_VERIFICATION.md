# Current CMB-017 acceptance checkpoint ? 2026-12-04

**CMB-017 IN PROGRESS; CMB-014 BLOCKED.** This checkpoint supersedes conflicting absence statements in the historical records below. No Knockback implementation changes in this continuation.

| Acceptance | Result | Current evidence / limits |
| --- | --- | --- |
| Generic Slow 0.70 / 60 ticks | PASS | SlowLifecycle: independent expiry and same-source max-end refresh; TD-03 Sprint/Attack/Block composition |
| Rift Slow strongest-wins fallback | PASS | RiftFallback and real two-client SlowAuthorityReplicationAndExpiry: 0.70 -> 0.75 -> 1.00; independent membership deadline, leave removal, death and repossession |
| Moving Slow owner / remote correction | PASS, basic scenario | Actual owner input across generic expiry; standard CMC convergence within 10cm after both expiries. No packet-loss or forced stale-replay stress claimed |
| Flinch exact6 / refresh / action restriction | PASS | BoundariesAndRetirement; GASLifecycle; OverlapActionsAndReplacement checks cancellation cannot remove control, actual physical ordinary movement, max-end expiry10, death and replacement action admission |
| Flinch network interruption / authority | PASS | FlinchApplicationInterruption: actual active server ability, replicated action removal and control on owner/remote, inactive spec, blocked CanActivateAbility, client intent rejection, expiry |
| Stagger DR18/9/5 / strict120 boundary | PASS | StaggerDR and CatchupIntervalsAndActions; runtime action denial follows final intervals |
| Simultaneous maximum base / single event | PASS | BoundariesAndRetirement submits6/18/6 in one tick; one owned interval18, no duration addition. Server groups maximum base before one ledger admission |
| Partial admission / suppression / overlap / future reservations /42 in every120 | PASS | StaggerBudget independently enumerates every window of accumulated admitted intervals; StaggerDR verifies absorbed prefix adds no event |
| Independent GuardBreak / Stagger / Flinch | PASS | OverlapActionsAndReplacement installs real GuardBreak through blocked damage exhaustion; checks its full deadline, denies actual Block activation during overlap and after GuardBreak while remaining Stagger lives |
| Stagger cleanup / repossession / replacement | PASS | GASLifecycle; BoundariesAndRetirement; OverlapActionsAndReplacement: independent deadlines, retirement, Dead-first cleanup and fresh pawn identity/action admission |
| Catch-up / sealed result preservation | PASS, scoped | CatchupIntervalsAndActions compares40 logical steps in1- and8-step world updates, runtime DR intervals and action admission. GASLifecycle retains sealed batch; overlap retains blocked hit result |
| Stagger network interruption / authority | PASS | StaggerApplicationInterruption uses real listen server/two clients and active ability spec, not tags alone |
| Damage / Health / GuardBreak / Movement regressions | PASS | Final full suite63/63; relevant GAS/Combat/Movement and network tests included |
| Editor build | PASS | Scripts/Build.ps1 -Target Editor; cmb017-acceptance-build.log |
| Full automation / Blueprint / PIE | PASS | Final suite63/63,19 with warnings,0 failed/notRun; startup content and OnePlayerPIE included |
| Knockback full acceptance | FAIL | Mandatory stress/collision criteria below remain open; previous basic network measurements remain historical evidence |
| CMB-014 | BLOCKED | No Parry implementation or status change authorized |

Implementation: each owned Slow source stores its multiplier. Every expiry recomputes the minimum over remaining sources, default1.0; CMC applies the result once after TD-03 modifiers through the existing canonical replication/SavedMove path. Generic intent remains0.70/60. QueueRiftSlowIntent accepts an authoritative membership producer's absolute end tick at0.75 through the same epoch/source/application/tick identity, open-step validation and post-seal path. EndTick=Tick+1 removes only that Rift source after sealing. Refresh retains max expiry, and an active persistent identity cannot switch profiles. There is no Rift ability, Echo or field implementation and no generic60-tick deadline imposed on Rift. All multipliers are fixed valid constants; minimum is traversal-order independent.

QueueControlIntent keeps generic Stagger default18 and accepts a server-authored base in1..120 for grouping. All requests in the sealed target/tick group contribute their maximum base before exactly one DR/budget admission. Non-Stagger calls cannot supply a different base. This does not change18/9/5 or the approved ledger semantics.

Network action fixtures grant a server-only test ability configured with Block state and Flinch/Stagger/GuardBreak interruption. Its activation, active spec, cancellation and admission are exercised through real GAS. Native Block's authored Flinch opt-in and admission are checked separately in runtime tests.

Changed in this continuation: Combat/VelrathCombatClockSubsystem.h/.cpp; Tests/VelrathCrowdControlTest.cpp, VelrathCrowdControlNetworkTest.cpp, VelrathTestGameplayAbilities.h/.cpp; docs/TASKS.md, docs/ARCHITECTURE.md and this report. Existing dirty files and binary assets preserved. No commit/push or forced user Editor termination.

Remaining Knockback gates: packet loss and delayed/stale replay; forced corrections and source duplication; physical hitch/catch-up; floor/slope/moving bases and collision edge cases; active-Knockback actual respawn flow; exhaustive arbitration permutations; an approved transient divergence criterion. Existing final correction <=10cm and transient approximately12.5cm do not close these gates.

Final validation for this continuation:

- Editor build PASS: Scripts/Build.ps1 -Target Editor; cmb017-acceptance-build.log.
- Focused crowd-control suite17/17 PASS,7 with warnings: Saved/Automation/20261204T061403053Z-a2bca75424124bc49c5273090d43f3df/index.json. The final overlap additions are covered by the final suite.
- Corrected final overlap fixture1/1 PASS: Saved/Automation/20261204T061703114Z-5e5ab6ace2594012bb5708c69e12717a/index.json. Restore Stamina after GuardBreak to isolate Stagger admission from resource eligibility.
- Final Scripts/Test.ps1: **63/63 PASS,19 with warnings,0 failed/notRun**. Report: Saved/Automation/20261204T061729133Z-5071b0d7fe574d08ad5d68f265415a39/index.json; console: cmb017-acceptance-suite.log. All17 crowd-control tests and all7 control CQTests pass in this final build. Includes GAS/Combat/Movement/Damage/Health/GuardBreak and Blueprint startup/PIE load checks.
- Basic moving Slow focused measurement: owner X1404.298, remote X1404.297, server X1401.631, all Z500; final differences approximately2.67cm. This is one controlled no-gravity fixture, not latency/loss stress evidence.
- Initial new-fixture failures (native class lookup, expiry expectation and depleted resource prerequisite) were corrected. The first moving fixture depended on uncontrolled map/falling conditions; final network fixture uses controlled placement/gravity before measurement. No production movement fix or relaxed10cm tolerance was used.
- git diff --check PASS (existing LF/CRLF normalization warnings only). Working tree remains dirty with prior user changes, this continuation's source/docs changes and validation logs; full status saved in cmb017-acceptance-status.log. No commit/push, binary asset edit or user Editor termination.

---

# CMB-017 verification ? partial implementation

2026-12-03. **IN PROGRESS, not DONE. CMB-014 remains BLOCKED.** TD-18 and other approved decisions are unchanged. This is a partial implementation record, not a scope reduction or completion claim.

## Acceptance matrix

| Criterion | Result | Evidence / outstanding work |
| --- | --- | --- |
| Editor build | PASS | Scripts/Build.ps1 -Target Editor |
| Stagger DR 18/9/5; strict event window | PASS | CrowdControl.StaggerDR: E=S-119 included, E=S-120 excluded, absorbed prefix creates no event |
| Union occupancy, future reservations, 42/120 | PASS | CrowdControl.StaggerBudget: partial admission, suppression, future reservations, reservation removal; exhaustive windows over a 399-start reachable sequence |
| Flinch max-end refresh, normal movement speed | PASS | GASLifecycle verifies refresh at tick3 to end10 and unchanged GetMaxSpeed |
| Independent Stagger expiration and Health | PASS | GASLifecycle: Stagger [5,23), Flinch removal does not remove Stagger, Health unchanged |
| Owned GAS effects, duplicate intent rejection, Dead cleanup | PASS | GASLifecycle plus clock-owned handles; Dead delegate removes living controls |
| Complete Flinch acceptance | FAIL | Exact unrefreshed6, actual active-ability interruption, GuardBreak overlap and real network tests still need dedicated cases |
| Complete Stagger acceptance | FAIL | Runtime GuardBreak overlap, repossession/respawn, catch-up, shuffled simultaneous producers and network lifecycle need dedicated cases |
| Non-Rift Slow | FAIL | Generic 60-tick source refresh, independent expiry, TD-03 composition, cleanup and tag/magnitude replication implemented and tested; Rift fallback and actual movement correction remain missing |
| Knockback / collision / movement correction | FAIL | Not implemented |
| CMB-017 listen server + two clients CQTest | FAIL | SlowAuthorityReplicationAndExpiry passes with real connections; Flinch/Stagger/Knockback and physical correction acceptance remain missing |
| Full regression suite | PASS | 49/49, 12 with warnings, zero failed/notRun; existing network/Blueprint/PIE tests included |
| Final diff/status | PASS | git diff --check exit0 (line-ending warning only); working tree dirty, pre-existing changes preserved |

## Implementation

Combat Clock queues server-only, epoch/tick/action/recipient-identified Flinch/Stagger intents. Requests enter the currently open step (or the next step outside dispatch), reject duplicates and sealed ticks, and install after damage/death finalization before observers. The initial API admits the fixed generic profiles only; arbitrary base-duration/source profiles are not exposed. Same-recipient/category/tick requests group once. Effects begin at N+1, block immediately after sealing, expire before action phases, and refresh via maximum end rather than addition. Existing damage records are not modified.

FVelrathStaggerLedger stores a union of occupied integer ticks including future reservations. Admission tests all affected integer windows and returns the greatest fitting prefix after rational RoundHalfUp DR. Only newly occupied ticks create an event. Old events/occupancy age out; death drops unused reservations while retirement clears the ledger. GuardBreak has a separate existing owner/calendar and is not included in this budget.

Native Flinch tag and a clock-owned infinite control GameplayEffect carry living restrictions through GAS. Existing LightAttack/HeavyAttack/Block explicitly opt into Flinch. Other authored abilities default to no Flinch interruption. Runtime activation uses that authored flag, including existing serialized ability defaults. Clock registrations bind Dead transitions and own idempotent cleanup; unregister/reset removes subscriptions and control state. Same-pawn existing registration retains state.

No new runtime module, movement protocol, RPC, binary asset edit, Parry, Dodge or animation was added. Slow and Knockback remain absent; CharacterMovement prediction/correction for these effects is therefore not verified. GAS tag replication is inherited behavior, not new network acceptance evidence.

## Focused evidence

Scripts/Test.ps1 -TestFilter VELRATH.Combat.CrowdControl: **3/3 PASS**, one with warnings, zero failed/notRun.
Report: Saved/Automation/20261203T140716012Z-a1ed0d9e9dd24f43a275ef616d691d4c/index.json.

The GAS fixture runs in an isolated editor world. It directly checks CanActivateAbility; TryActivateAbility may acknowledge request forwarding in this fixture and is not proof of actual activation/interruption. No multiplayer assertion is inferred from it.

## Files changed for this task

- Source/VELRATH/Public/Combat/VelrathStaggerLedger.h (new)
- Source/VELRATH/Public/Abilities/VelrathControlEffect.h (new)
- Source/VELRATH/Private/Abilities/VelrathControlEffect.cpp (new)
- Source/VELRATH/Private/Tests/VelrathCrowdControlTest.cpp (new)
- Source/VELRATH/Public/Combat/VelrathCombatClockSubsystem.h
- Source/VELRATH/Private/Combat/VelrathCombatClockSubsystem.cpp
- Source/VELRATH/Public/Abilities/VELRATHGameplayTags.h
- Source/VELRATH/Private/Abilities/VELRATHGameplayTags.cpp
- Source/VELRATH/Public/Abilities/VelrathCombatGameplayAbility.h
- Source/VELRATH/Private/Abilities/VelrathCombatGameplayAbility.cpp
- Source/VELRATH/Private/Abilities/VelrathLightAttackAbility.cpp
- Source/VELRATH/Private/Abilities/VelrathHeavyAttackAbility.cpp
- Source/VELRATH/Private/Abilities/VelrathBlockAbility.cpp
- docs/TASKS.md; docs/combat/CMB017_READINESS.md; this report

The working tree already contained extensive changes, including untracked combat files and a modified startup uasset. Those changes were preserved. No commit/push/reset/rebase or forced Editor termination was performed.

## Final regression evidence

Scripts/Test.ps1: **49/49 PASS**, 12 with warnings, zero failed/notRun.
Report: Saved/Automation/20261203T140740363Z-46a769c2207c4f7bbcbeaf609f00d486/index.json.
This includes the existing CQTest network scenarios and Blueprint/PIE checks. It does not supply the missing CMB-017 control-specific owner/remote, correction, collision or respawn scenarios.

Final Editor build passed. git diff --check passed (Git emitted a CRLF/LF normalization warning for TASKS only). git status remains dirty with existing user changes and the files listed above. Task logs are in Saved/Automation/CMB017-20261203/. No Slow/Knockback test was run because neither implementation nor its test exists. These are unfinished work, not an external environment blocker.

Full CMB-017 acceptance is not met. CMB-014 is still BLOCKED by the unverified complete Stagger foundation; no Parry work started.


## Continuation evidence (2026-12-03)

CMB-017 remains **IN PROGRESS**; CMB-014 remains **BLOCKED**. The requested full completion has not been achieved. Missing implementation/tests below are unfinished work, not external blockers. Earlier absence statements describe the previous baseline.

Generic Slow now enters QueueControlIntent with Effect.Slow through the same authoritative open-tick/post-seal/death path. Identity is epoch (clock lifetime), source CombatActorId and persistent ActionId, separately per recipient. Same-source refresh uses max(end,S+60). Distinct sources own independent GAS handles/deadlines; all generic profiles are0.70, applied once regardless of source count. Expiry recomputes from remaining sources. Slow does not cancel abilities. Death, retirement and epoch cleanup remove owned effects and restore multiplier1 without altering GuardBreak. Same-pawn registration preserves deadlines.

CharacterMovement replicates the canonical Slow multiplier. GetMaxSpeed applies it after existing TD-03 state selection. Saved moves record the multiplier, reject combining across its changes, and restore it during autonomous replay; authority reads canonical state. No new RPC or prediction protocol. This is implementation evidence, not proof of correction convergence under movement or latency. Rift0.75 membership/fallback is not implemented; no full strongest-wins acceptance is claimed.

| Current acceptance | Result | Evidence / remaining work |
| --- | --- | --- |
| Editor build | PASS | Scripts/Build.ps1 -Target Editor |
| Focused suite | PASS | 6/6, one with warnings, zero failed/notRun |
| Flinch exact unrefreshed6, max-end refresh | PASS | BoundariesAndRetirement; GASLifecycle |
| Stagger simultaneous grouping and repossession | PASS | Three same-tick requests produce one owned18-tick interval ending27; repossession preserves deadline |
| Retirement cleanup | PASS | BoundariesAndRetirement checks owned Stagger removed |
| Slow refresh / independent60-tick expiry | PASS | SlowLifecycle: A refreshed at11 expires72; B at21 expires82; A expiry leaves one tag |
| Slow TD-03 composition | PASS | Walk, Sprint, Attack and Block; current held Sprint after expiry |
| Slow death / repossession | PASS | Immediate owned cleanup and deadline preservation |
| Slow real network authority and replication | PASS | Listen server, two clients, NetDriver and two UNetConnections; owner/remote receive tag and magnitude then expiry; client intent/setter cannot author authority |
| Full Flinch/Stagger acceptance | FAIL | Actual compatible-ability interruption, GuardBreak overlap, replacement respawn, catch-up and control-specific network coverage still incomplete |
| Full Slow acceptance | FAIL | Rift strongest-wins fallback, backward composition and actual moving-owner correction/replay scenarios remain missing |
| Knockback | FAIL | Still absent, including collision stop, snapshot arbitration, cap, RMS lifecycle and correction |
| Full four-effect CQTest | FAIL | Only Slow-specific replication added; no all-four-effects acceptance |

Focused report: Saved/Automation/20261203T142401192Z-5698bd32bd704549bbfa510bdf8edffa/index.json.

Continuation files: Combat/VelrathCombatClockSubsystem.h/.cpp; Player/VelrathCharacterMovementComponent.h/.cpp; Tests/VelrathCrowdControlTest.cpp; new Tests/VelrathCrowdControlNetworkTest.cpp; docs/TASKS.md; this report. Source paths are under Source/VELRATH/Public or Private as appropriate. Existing user changes, including binary assets, were preserved. No commit/push or forced Editor termination.

Final continuation regression: Scripts/Test.ps1 **52/52 PASS**, 13 with warnings, zero failed/notRun. Report: Saved/Automation/20261203T142422141Z-63d4768c223643eb9a4c28036fef9d8a/index.json. Includes existing GAS/CombatState, movement, Block/GuardBreak, HitBatch/Damage/Health/Stamina and Blueprint/PIE tests. Their success does not close missing CMB-017 scenarios. Final git diff --check passes with a TASKS line-ending normalization warning; working tree remains dirty with pre-existing changes. Build/focused/suite console logs: Saved/Automation/CMB017-continuation/. No environment block prevented testing; remaining FAIL rows are unfinished work.


## Knockback checkpoint (2026-12-04) ? IN PROGRESS

Partial server RMS implementation only. CMB-017 remains IN PROGRESS; CMB-014 BLOCKED.
No TD, sealed HitBatch or DamageResults changes; no new gameplay/prediction protocol.

| Knockback acceptance | Result | Evidence / remaining work |
| --- | --- | --- |
| Editor build | PASS | Scripts/Build.ps1 -Target Editor; cmb017-build-final.log |
| Focused suite | PASS | 7/7, one with warnings, zero failed/notRun; cmb017-focused.log |
| Authority guard | IMPLEMENTED / unverified negative client case | Existing QueueControlIntent guard and authority-only RMS starter; no new network case |
| Frozen snapshot, stable arbitration | IMPLEMENTED / unverified | Shared tick snapshot centers; lowest source/action key; invalid offsets rejected; shuffled requests need tests |
| Twelve logical ticks, expiry boundary, no active refresh | PASS | KnockbackClock checks active ticks2..13 and expiry14 despite request4 |
| 150cm cap / horizontal-only movement | PARTIAL | Actual swept component coordinates capped at150, unchanged Z; full RMS-integrated free-space trajectory not tested |
| Blocking collision, no penetration, floor support, movement recovery | FAIL | Sweep/clamp, opposing-normal stop and disabled StepUp implemented; no actual wall/floor trajectory test |
| Death / retirement / replacement / repossession | PARTIAL | Retirement source removal tested; other Knockback-specific runtime cases missing |
| Catch-up / duplicate tick | FAIL | No physical movement in clock steps by construction; runtime hitch/replay cases missing |
| Owner/remote correction, authority denial | FAIL | No Knockback CQTest added/run; no server/owner/remote coordinates available |
| GAS overlaps and Sprint/Block/Slow movement regressions | INCOMPLETE | Existing suite run separately; Knockback-specific overlaps require tests |

Mechanism: ConstantForce RMS Override at750cm/s, IgnoreZAccumulate, no wall-time expiry;
Clock removes it at N+13. Direction uses normalized horizontal source-to-recipient shared
snapshot centers, never camera/live position fallback. StepUp is disabled while active.
Swept displacement is capped to remaining travel. Opposing horizontal blocking normal prevents
further horizontal displacement until OnMovementUpdated removes the source. Horizontal residual
velocity is cleared; vertical velocity is preserved. No new action lock or cancellation.

Known implementation gaps: local RMS handle, accumulated travel and blocked state are not
saved/restored/reconciled on owner replay; owner has no equivalent cap/stop integration.
Clock's ownership entry is retained after physical collision until original expiry, so requests
before that expiry remain suppressed. These are unfinished implementation work, not tolerance
issues or environment blockers. Collision/correction acceptance remains FAIL.

Focused report: Saved/Automation/20261204T054517147Z-7f2ec7f0b7ab4fc88898e81b7c28b706/index.json.
Files touched: Public/Private Player/VelrathCharacterMovementComponent, Combat/VelrathCombatClockSubsystem,
Abilities/VELRATHGameplayTags; Private/Tests/VelrathCrowdControlTest.cpp; docs/TASKS.md,
docs/ARCHITECTURE.md and this report. Source paths are under Source/VELRATH.
Existing extensive working-tree changes and binary assets preserved. No commit/push performed.
Remaining broader CMB-017 criteria: Rift strongest-wins fallback and complete Flinch/Stagger acceptance.

Final regression: Scripts/Test.ps1 passed 53/53 (13 with warnings), zero failed/notRun. Report: Saved/Automation/20261204T054619708Z-849b083e1f16424ebf1773f2fae9cc89/index.json. Includes existing movement, GAS, Blueprint/PIE and Slow network cases; does not verify Knockback network correction/collision. Final git diff --check exit0 (line-ending warnings); git status remains dirty with prior user changes, the listed source/docs edits and four new root-level cmb017-*.log validation logs. Final Editor build passed after StepUp override. The focused run preceded that override; full suite53/53 includes it.


## Knockback network integration continuation (2026-12-04)

**CMB-017 IN PROGRESS; CMB-014 BLOCKED.** Earlier checkpoints remain historical. This is not
full CMB-017 acceptance. No binary assets, engine/toolchain, sealed results, Dodge, Parry or Echo
were changed by this continuation. Pre-existing working-tree changes were preserved.

### Root cause and corrected contract

The server ConstantForce RMS was replicated/corrected independently of component-local handle,
travel and blocked flags. SavedMove restored RMS without those fields, so owner replay could not
reproduce cap/termination. A second issue was clock ownership surviving physical termination.
Engine inspection found a third: ClientAdjustRootMotionSourcePosition maps against the acknowledged
local SavedRootMotion and culls unmatched server sources. Thus correction alone did not create an
owner source; final position convergence was previously possible through position corrections only.

New FVelrathKnockbackSource keeps unique server ApplicationId, travel and blocking state inside the
native RMS lifecycle. Clone creates independent state; NetSerialize and UpdateStateFrom transport
it; matching includes application identity. The component resolves active/pending current sources,
ignores removal-marked predecessors and forbids combining source-bearing moves.750cm/s horizontal
Override/IgnoreZAccumulate, infinite wall-time duration with12-tick clock expiry, frozen direction,
no active extension and swept150cm cap are retained.

Sparse reliable ClientConfirmKnockback/ClientEndKnockback RPCs establish/remove only the confirmed
owner mirror, with matching application identity; standard CMC owns movement, source ID conversion,
correction and replay. No client-authoritative start or per-tick combat RPC. Simulated proxies use
standard replicated movement. Collision/cap cleanup now immediately removes the clock Knockback
entry through NotifyKnockbackTerminated, preserving other controls and vertical velocity.

### Focused verification

Editor build: PASS (Scripts/Build.ps1 -Target Editor; cmb017-network-build.log).
Focused: **12/12 PASS**,5 with warnings,0 failed/notRun. Command:
Scripts/Test.ps1 -TestFilter VELRATH.Combat.CrowdControl.
Report: Saved/Automation/20261204T060153285Z-7e6a5d345d4e4231944be38a5b702d1e/index.json.

KnockbackPhysical initializes CMC in an isolated editor world and calls its real PerformMovement
path: twelve1/60s updates reach150cm, no forced Z, direction remains frozen across yaw changes,
source removed at cap, ordinary movement resumes; a registered blocking box clips movement,
removes RMS and leaves no initial penetration. KnockbackClock checks12-tick expiry/no refresh, retirement, immediate death cleanup, a fresh
replacement with no source, same-source identity across repossession, no physical catch-up travel,
and the lower actor-key winner when the higher-key request was submitted first. Its direct swept-cap assertion alone is not counted as physical RMS evidence.

Four CQTests use a real listen server, two clients, NetDriver and UNetConnections. All explicitly
observe the owner's confirmed source, require no source at the end, and exercise ordinary owner
movement after termination. The wall case additionally asserts that the clock entry has already
been removed before the original12-tick deadline. A moving-owner prephase supplies actual input
before the authoritative intent. No transform copying or direct OnRep calls emulate replication;
authority-only placement and local blocking boxes are fixture setup before measurement.

Latest focused measurements below are cm; all Y=0, server/end Z=500. Client starting Z can differ
because of pre-fixture gravity; full XYZ is recorded in cmb017-network-focused.log.

| Scenario | Server X start/end | Owner X start/end | Remote X start/end | HorizontalTravel | Max server/owner | Max server/remote | StartTick / end observed at combat step |
| --- | --- | --- | --- | --- | --- | --- | --- |
| A free |1000 /1150|1000 /1150|1000 /1150|150|12.500|12.500|120 /131|
| B wall |1000 /1050.987|1000 /1050.987|1000 /1050.990|50.987|12.500|12.500|120 /124|
| C moving owner |1008.125 /1158.125|1008.125 /1158.125|1008.123 /1158.130|150|12.500|12.505|133 /144|
| D termination/recovery |1000 /1150|1000 /1150|1000 /1150|150|12.500|12.500|119 /130|

B terminates by collision. A/C/D reach the cap; the raw logger conservatively labels these
ClockOrCap because it does not instrument the exact expiry-versus-cap call site. End ticks are
first combat-step observations of removal, not a physical subframe timestamp. ClientStarts are
sampled at server admission; Max deviations are sampled each UntilClients evaluation until that
client finishes, not continuously at every physics substep. Final convergence uses the existing
MovementReplication PositionTolerance10cm. No approved transient-deviation threshold was found;
values above10cm during travel are reported, not declared acceptable by inventing a larger limit.

### Remaining acceptance

| Criterion | Result / limit |
| --- | --- |
| Physical free trajectory, frozen direction, cap, wall, no penetration, source cleanup/recovery | PASS in focused gravity-free fixture |
| Listen server/owner/remote A-D and final10cm convergence | PASS in local PIE without injected lag/loss |
| Wall closes clock entry before original deadline | PASS in latest focused run; ownership queried before original deadline |
| Full correction/no rubber-banding acceptance | FAIL: transient threshold is not approved; no forced-correction, packet-loss, delayed stale-replay or source-duplication-count stress cases |
| Complete15-case Knockback coverage | FAIL: death, retirement, fresh replacement, repossession, reverse-order arbitration and clock-only catch-up have focused assertions; actual respawn flow under active Knockback, exhaustive arbitration permutations, physical hitch, floor/slope/moving-base and stale replay stress remain missing |
| Exact termination telemetry | PARTIAL: source removal observed at combat-step resolution, cap versus clock logger remains conservative |
| Broader CMB-017 | FAIL: Rift strongest-wins fallback and complete Flinch/Stagger acceptance remain outstanding |

These are unfinished implementation/verification criteria, not environment blockers. No tolerance
was increased. The current network integration must not be described as fully accepted.

Continuation files: new Public/Player/VelrathKnockbackSource.h; Public/Private Player/
VelrathCharacterMovementComponent; Public/Private Combat/VelrathCombatClockSubsystem;
Private/Tests/VelrathCrowdControlTest.cpp and VelrathCrowdControlNetworkTest.cpp (all under
Source/VELRATH); docs/ARCHITECTURE.md, docs/TASKS.md and this report. New validation logs:
cmb017-network-build.log, cmb017-network-focused.log, cmb017-network-suite.log.


Suggested additional network acceptance (proposal only, not an approved tolerance): use a
latency/interpolation-aware comparison of timestamp-aligned trajectories, retain the existing10cm
final convergence check, and add forced correction plus delayed-start/stop/loss scenarios with
source-count and post-termination replay assertions. Current same-wall-clock maximum separation
includes normal replication/interpolation delay and cannot establish a no-rubber-banding guarantee.


### Final validation for this continuation

Final Editor build PASS. Final focused12/12 PASS (5 with warnings),0 failed/notRun, includes the
additional lifecycle/arbitration assertions. Final Scripts/Test.ps1: **58/58 PASS**,17 with warnings,
0 failed/notRun. Report:
Saved/Automation/20261204T060236308Z-ff72191f92dd498da8891c4b770564f8/index.json.
This includes existing GAS/Movement/Sprint/Block/Slow, GuardBreak, Health/Death/respawn, deterministic
HitBatch and Blueprint/PIE automation coverage; passing generic regressions does not fill the
specific missing acceptance cases listed above. No required command was blocked by the environment.

git diff --check PASS (only CRLF-to-LF normalization warnings for ARCHITECTURE/TASKS).
git status --short:77 entries, including extensive pre-existing modified/untracked files and the
pre-existing modified startup uasset. This continuation adds the source header and three validation
logs and edits the ten task files listed above. No files deleted; no commit/push/reset/rebase;
no user Editor termination. CMB-017 remains IN PROGRESS, CMB-014 BLOCKED.
