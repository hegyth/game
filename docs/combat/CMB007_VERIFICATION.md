# CMB-007 verification — 2026-12-02

Scope: server hit registration reservation only. No live queries, damage, effects, geometry or sampling changes. CMB-008 remains TODO and is now unblocked by CMB-007.

## Contract

`UVelrathCombatGameplayAbility::TryRegisterHitTarget(ExpectedActionInstanceId, Target)` returns `Accepted`, `Duplicate` or `Rejected`. Callers in CMB-008 must first validate the Active interval, target eligibility and geometry. Registration itself does not query the world or apply a hit.

The existing server-world Combat Clock allocates nonzero monotonic ActionInstanceIds. AttackInstanceId uses that existing identity. The key is the current ability activation's ActionInstanceId plus target Actor identity (`TWeakObjectPtr<AActor>`, including UObject serial number). Hurtbox components must submit their owning combat Actor, so several hurtboxes share one target identity. This does not define TD-05 ordering identifiers.

Storage is a nonreplicated set inside the per-Actor ability instance, scoped to its current action. Light and Heavy have separate instances. Expected-ID checking rejects delayed calls from a previous action. Authority, valid avatar, active ability/timing and valid non-self target are required. No hit RPC or runtime component was added.

The set resets at successful timing start and in `StopCombatTiming`, called by `EndAbility` for completion, cancellation and interruption. Existing Character Dead/retirement GAS cancellation uses the same path. Respawn owns a new ASC and ability instances. Weak keys do not retain Actors; invalid keys are pruned on subsequent valid registrations, and all keys are cleared on end. There is no global attack history.

## Acceptance matrix

| Requirement | Result | Evidence |
| --- | --- | --- |
| First registration Accepted; repeat Duplicate | PASS | HitDeduplication.Lifecycle checks real target and action keys |
| Repeated Active ticks and multiple hurtboxes | PASS | Ticks 12/13; two capsule components submit the same owner |
| Different targets independent | PASS | Two Actors accepted in the same action |
| New ID accepts same target; Light/Heavy independent | PASS | Reused ability and separate Heavy instance |
| Null, self, destroyed target and stale ID rejected | PASS | Negative registration tests and weak-key pruning |
| Uninitialized ability safely rejected | PASS | Focused regression assertion and remote-client probe |
| Completion, normal cancel, explicit cancel, Stagger interrupt | PASS | Real timing/GAS lifecycle; count zero and ended registration rejected |
| Dead, retirement and respawn cleanup | PASS | EnterDeadState, Destroy, replacement Character and fresh registration |
| Bounded lifetime and no strong target retention | PASS | Reset/pruning checks across action reuse; weak set scoped to current action |
| Server authority, owner/remote rejection | PASS | Extended Heavy listen-server CQTest with actual server and two client PIE worlds |

## Validation

- `Scripts/Build.ps1 -Target Editor`: PASS.
- `Scripts/Test.ps1 -TestFilter VELRATH.Combat.HitDeduplication`: PASS (1 test).
- Full `Scripts/Test.ps1`: 31/31 PASS, 7 with warnings, 0 failed, 0 not run. Includes Light/Heavy, Combat Clock/timing, GAS, movement, Blueprint/PIE and network CQTest.
- Full report: `Saved/Automation/20261202T143138179Z-3fac34b24243468482e3571afac45443/index.json`.
- `git diff --check`: PASS; Git reports line-ending conversion warnings in existing worktree files.

The first full run caught an ensure when an uninitialized ability accessed Actor Info before checking it. The guard was corrected; the subsequent full run passed. A final focused regression assertion was added for this case and validated separately; runtime code was unchanged after the passing full run.

This verifies multiple PIE worlds with actual networking, not separate packaged processes, rendered visuals, live Active queries or damage. No memory profiler soak was run; bounded-state evidence is lifecycle tests and ownership/pruning implementation. CMB-008 and later resolution security remain future work.

## Files and worktree

Task changes: `VelrathCombatGameplayAbility.h/.cpp`, `VelrathHitDeduplicationTest.cpp`, `VelrathHeavyAttackNetworkTest.cpp`, `docs/TASKS.md`, and this report. Existing dirty files and binary assets were preserved. Build/test logs are retained under `Saved/Automation/CMB007/`. No commit or push.
