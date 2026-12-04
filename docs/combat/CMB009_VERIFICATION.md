# CMB-009 verification - 2026-12-03

Status: DONE. TD-05 unchanged. No commit/push; prior worktree changes preserved.

## Purpose and dependency audit

Implement same-tick server contact batches and deterministic ordered results (HIT-05/06), without damage calculation or Health/death application. CMB-008 DONE and TD-05 APPROVED satisfy all mandatory dependencies. Initial audit found existing timing, GAS lifecycle, geometry/history and CMB-007 reservation APIs; pawn ordering identities, all-action barriers, shared snapshot and immutable batch output were missing.

## Acceptance matrix

| Requirement | Result | Evidence |
| --- | --- | --- |
| Server-only actor ID and batch creation | PASS | Extended real Heavy owner-input CQTest rejects client registration, dispatch and Tick; client last batch remains absent |
| Nonzero unique uint64 ID; overflow | PASS | HitBatch.CatchUpAndIdentity, final uint64 value allocated once; subsequent registration fails closed |
| Repossession/repeated registration preserves ID | PASS | HitBatch.SnapshotTradesAndOrder |
| Replacement gets fresh ID; cleanup/world end | PASS | Both focused tests; weak mapping removal, expired snapshot reference, epoch shutdown clears registry/batch |
| All phases updated before shared snapshot; HIT-05 | PASS | Clock dispatch barriers; every result copies source/target geometry at tick 112 and captured GAS state |
| Light/Light and Light/Heavy mutual contacts | PASS | SnapshotTradesAndOrder, 8 callback-order seeds for each mode, exact five-key sequence |
| Several attackers/one target; one attack/several targets | PASS | Same test asserts all five concrete source/action/target keys |
| Multiple components and repeated contacts | PASS | Extra capsule plus next Active tick with empty batch; existing Dedup regression |
| HIT-06 full ordering, shuffled callbacks, repeatability | PASS | Exact keys identical across eight seeded registrations per mode; no pointer/container key |
| Separate completed catch-up transactions | PASS | CatchUpAndIdentity observes ticks 1..15, eight-step first-call cap, exact hit at tick 12 and dedup at 13 |
| Late/duplicate tick cannot reopen batch | PASS | Dispatch 112 twice then stale 110 preserves identical sealed object |
| Cancel/interrupt/death, destroy and replacement safety | PASS | Copied sealed trades survive EnterDeadState/cancellation/destruction; later tick excludes ended actions; existing timing/Light/Heavy/Dedup lifecycle regressions |
| No Damage/Health mutation | PASS | Copied Health equals live value; production CQTest retains Health/Stamina checks; no effect application added |
| Exact Light/Heavy windows preserved | PASS | Existing ActiveQueries, Timing, Light/Heavy unit and production lifecycle CQTests |
| GAS/network/movement and Blueprint/PIE regressions | PASS | Final full suite 34/34 |

## Implementation contract

The existing Combat Clock subsystem registers authoritative Characters from BeginPlay, before combat eligibility. Early registration waits for epoch creation in registration-event order. Its weak registry allocates monotonically from one, never recycles, and rejects overflow. Same-pawn registration is idempotent; respawn/new pawn gets a fresh ID. Character retirement unregisters it; world end resets registry and latest batch. IDs and results are not replicated.

Production timed abilities register/unregister with this clock instead of individually running combined phase/query callbacks. Each tick freezes action/pawn membership, sorts phase traversal by actor/action ID, advances all phases, captures eligible geometry/facing/tags/Health/Stamina once, gathers every geometry-confirmed contact, applies existing per-action reservations only after complete collection, and seals sorted hits. No implemented defensive ability exists, so admitted hits are currently unguarded. Future defense rules must use the copied snapshot, not mutable GAS state. The original geometry/history, heading freeze, Active windows and GAS EndAbility cleanup remain in use. Existing isolated timing/geometry test helpers retain explicit tick-zero/query observation; production uses the shared dispatch path.

`GetLastSealedBatch()` returns `TSharedPtr<const FVelrathCombatHitBatch>`; `OnBatchSealed` receives a const batch. The batch owns epoch, tick and ordered hit values; each hit copies numeric identity key, action start/local tick, attack tag/shape/frozen heading and both pawn snapshots. Pawn references are weak. No mutable ability reference is retained in sealed results. Consumers may retain a const batch across later ticks, cancellation or destruction; unavailable references never map to a replacement pawn. The clock retains only the latest batch, not unbounded history. `velrath.Combat.HitBatchDebug` defaults off and logs ordered keys when enabled.

Within one epoch the strict numeric key is `(CombatTick, AttackerCombatId, ActionInstanceId, TargetCombatId)`. IDs distinguish pawn lifetimes and actions; the existing CMB-007 reservation excludes equal action/target contacts. Therefore distinct admitted results differ in a key field, giving a total order without another tie-breaker. Epoch namespaces never mix. Repeatability assumes identical authoritative registration/activation and sampled inputs, not identical live network arrival or physics across separate sessions.

## Verification

- `Scripts/Build.ps1 -Target Editor`: PASS, final runtime/test source build in `Saved/Automation/CMB009/build-compat.log`.
- `Scripts/Test.ps1 -TestFilter VELRATH.Combat.HitBatch`: 2/2 PASS, 1 with warnings; report `Saved/Automation/20261203T055256249Z-ece5ca35278f4b03ad3209c2bf73d3e8/index.json`.
- `Scripts/Test.ps1 -TestFilter VELRATH.Combat`: 21/21 PASS, 6 with warnings; report `Saved/Automation/20261203T055423881Z-16efe33290a047b0bf913bc567ef3c69/index.json`. Includes focused tests after the final helper compatibility fix.
- Full `Scripts/Test.ps1`: 34/34 PASS, 8 with warnings, zero failed/notRun; report `Saved/Automation/20261203T055459548Z-a31c972a2d754e30a597fbf222f5fd90/index.json`.
- Actual listen-server plus two independent client PIE worlds with real NetDriver/connections: Heavy owning-input activation produces one sealed witness result at `StartTick+22`, with exact actor/action/target identity. Both clients cannot register an authoritative actor or create a batch. Existing owner/remote tags, attributes, movement and duplicate-input checks pass. No manual replication copying or OnRep invocation.
- Full suite includes GAS replication/respawn, network movement and Blueprint/PIE load. Content assets were not changed by CMB-009.
- `git diff --check`: PASS. Working-tree status recorded below.

Earlier runs found a missing Initialize in the new manually constructed subsystem fixture, an incorrect expected contact count caused by overlapping capsule geometry near the sector origin, and the isolated timing fixture's missing tick-zero observation after phase/query separation. These were corrected; the final build/Combat/full runs above pass. No user Editor was forcibly terminated.

## Files changed for CMB-009

- Source/VELRATH/Public/Combat/VelrathCombatHitBatch.h (new)
- Source/VELRATH/{Public,Private}/Combat/VelrathCombatClockSubsystem.{h,cpp}
- Source/VELRATH/{Public,Private}/Abilities/VelrathCombatGameplayAbility.{h,cpp}
- Source/VELRATH/{Public,Private}/Player/VelrathCharacter.{h,cpp}
- Source/VELRATH/Private/Tests/VelrathHitBatchTest.cpp (new)
- Source/VELRATH/Private/Tests/VelrathHeavyAttackNetworkTest.cpp (extended pre-existing untracked file)
- docs/ARCHITECTURE.md, docs/TASKS.md, this report

## Limitations

Damage arithmetic, effects/Health/death consumption and defensive abilities remain future tasks; trades are verified as immutable confirmed records and existing terminal lifecycle events, not actual lethal damage. No result replication, packaged multi-process test, rendered combat visual check or performance soak is claimed. Catch-up uses observed transforms under TD-04, not historical reconstructed movement. Stable IDs are server event-history inputs, not player account identifiers or cross-session deterministic physics guarantees. Open defense/resource decisions retain their existing gates. Existing warnings remain visible in automation reports.

## Git status after this task

The following includes prior user work as well as CMB-009 changes. No commit, push, reset or rebase.

```text
 M Content/Abilities/DA_VelrathSharedStartup.uasset
 M Source/VELRATH/Private/Abilities/VelrathCombatGameplayAbility.cpp
 M Source/VELRATH/Private/Abilities/VelrathLightAttackAbility.cpp
 M Source/VELRATH/Private/Combat/VelrathCombatClockSubsystem.cpp
 M Source/VELRATH/Private/Player/VelrathCharacter.cpp
 M Source/VELRATH/Private/Player/VelrathCharacterMovementComponent.cpp
 M Source/VELRATH/Private/Tests/VelrathAbilitySetTest.cpp
 M Source/VELRATH/Private/Tests/VelrathGasReplicationNetworkTest.cpp
 M Source/VELRATH/Private/Tests/VelrathInputTest.cpp
 M Source/VELRATH/Private/Tests/VelrathLightAttackTest.cpp
 M Source/VELRATH/Private/Tests/VelrathMovementReplicationNetworkTest.cpp
 M Source/VELRATH/Private/Tests/VelrathTestGameplayAbilities.cpp
 M Source/VELRATH/Public/Abilities/VelrathCombatGameplayAbility.h
 M Source/VELRATH/Public/Combat/VelrathCombatClockSubsystem.h
 M Source/VELRATH/Public/Player/VelrathCharacter.h
 M docs/ARCHITECTURE.md
 M docs/TASKS.md
 M docs/combat/COMBAT_SPEC.md
?? Scripts/ConfigureHeavyAttack.py
?? Source/VELRATH/Private/Abilities/VelrathHeavyAttackAbility.cpp
?? Source/VELRATH/Private/Combat/VelrathCombatGeometry.cpp
?? Source/VELRATH/Private/Combat/VelrathCombatQueryComponent.cpp
?? Source/VELRATH/Private/Tests/VelrathActiveQueriesTest.cpp
?? Source/VELRATH/Private/Tests/VelrathCombatGeometryTest.cpp
?? Source/VELRATH/Private/Tests/VelrathHeavyAttackNetworkTest.cpp
?? Source/VELRATH/Private/Tests/VelrathHeavyAttackTest.cpp
?? Source/VELRATH/Private/Tests/VelrathHitBatchTest.cpp
?? Source/VELRATH/Private/Tests/VelrathHitDeduplicationTest.cpp
?? Source/VELRATH/Public/Abilities/VelrathHeavyAttackAbility.h
?? Source/VELRATH/Public/Combat/VelrathCombatGeometry.h
?? Source/VELRATH/Public/Combat/VelrathCombatHitBatch.h
?? Source/VELRATH/Public/Combat/VelrathCombatQueryComponent.h
?? docs/combat/CMB006_VERIFICATION.md
?? docs/combat/CMB007_VERIFICATION.md
?? docs/combat/CMB008_VERIFICATION.md
?? docs/combat/CMB009_VERIFICATION.md
```
