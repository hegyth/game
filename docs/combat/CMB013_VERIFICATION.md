# CMB-013 ? Block Stamina and GuardBreak

Date: 2026-12-03. Status: DONE. Scope and approved TD-06/07 unchanged.

## Implementation

The existing authoritative Combat Clock charges 2 integer tenths once per Active Block tick, starting at local tick 3, after phase transitions and before defensive capture. Startup 0?2 is free. Catch-up follows every emitted tick; no world timer was added. Partial upkeep explicitly uses CMB-016 TrySpendStamina. Zero after upkeep ends Block and installs GuardBreak before capture, with expiry N+36.

ResolveBlock now accepts any positive snapshot Stamina. Damage results seal each qualifying contact's RoundHalfUp(BaseDamage * 20 / 100) cost in tenths: Light 230 and Heavy 360. Unblocked costs are zero. ApplyDamageBatch claims the epoch/tick before callbacks, sums sealed costs per destination, performs one partial debit per target through CMB-016, then applies all saved Health results. Attacker loss cannot erase a contact. Death finalizes first; surviving exhausted targets receive GuardBreak immediately after the batch, expiring at N+37. No sealed mitigation is recomputed from live resources. Exact equality and insufficiency both exhaust.

GuardBreak uses a stable native Infinite Gameplay Effect definition with the existing control tag and cancellation filter. The clock removes its owned handle at the excluded endpoint before phases. Native definition is required for owner GE replication; a transient definition failed the first network test and was replaced. Tracking is installed before GAS callbacks and removed on death, retirement/unregistration and epoch reset. Same-pawn repossession retains it. Existing input is bound to Started/Completed and does not retry held Q. Block activation now requires positive Stamina; the Block-to-Parry gate and TD-11 remain unchanged.

CMB-016 remains the sole resource writer: positive actual spending refreshes LastSpendTick; no regeneration N..N+44, +3 tenths first eligible N+45. GuardBreak adds no separate recovery rule. Damage remains 115/180 normal and 35/54 blocked. Sprint/movement use existing GAS tags and prediction.

## Files affected by CMB-013

- Source/VELRATH/Private/Abilities/VelrathBlockAbility.cpp
- Source/VELRATH/Public/Abilities/VelrathGuardBreakEffect.h (new)
- Source/VELRATH/Private/Abilities/VelrathGuardBreakEffect.cpp (new)
- Source/VELRATH/Public/Combat/VelrathCombatClockSubsystem.h
- Source/VELRATH/Private/Combat/VelrathCombatClockSubsystem.cpp
- Source/VELRATH/Public/Combat/VelrathCombatDamage.h
- Source/VELRATH/Private/Combat/VelrathCombatDamage.cpp
- Source/VELRATH/Private/Tests/VelrathBlockTest.cpp
- Source/VELRATH/Private/Tests/VelrathBlockNetworkTest.cpp
- docs/combat/CMB013_VERIFICATION.md; narrow task/readiness/architecture status updates.

Pre-existing tracked and untracked changes, including binary Content, were preserved. No binary assets edited by this task, no commit/push, no engine/toolchain update, no user Editor terminated.

## Acceptance matrix

| Requirement | Result | Evidence |
| --- | --- | --- |
| STA-03 / startup and upkeep | PASS | StaminaBoundaries: startup 0?2 free, local 3 costs 2 tenths, 60 Active ticks cost exactly 120 tenths; real clock hitch/backlog drains every emitted tick |
| STA-06 / sealed costs | PASS | SharedSnapshot checks production Light 230 / Heavy 360 tenths and zero unblocked cost; both contacts retain mitigation with only 0.1 snapshot Stamina |
| Aggregation / equality / partial / replay | PASS | StaminaBoundaries checks 590-unit aggregate equality, reversed result order, partial drain, replay without another damage/debit; shared two-source snapshot and network simultaneous scenario |
| DEF-07 / upkeep exhaustion | PASS | Zero after upkeep ends Block, control present at ticks 64..99, absent 100; no repeat upkeep after cancellation |
| DEF-07 / hit exhaustion | PASS | Hit at 110 gives control at every tick 111..146, absent 147; lethal blocked partial batch grants Dead and no GuardBreak |
| Regeneration integration | PASS | No recovery before spend+45, +3 tenths at that endpoint; existing Stamina accounting/network regressions cover actual spend delay and authority |
| Lifecycle / GAS / movement | PASS | Existing cancellation filters and state tags; focused/network release, interruption, held Q, fresh press, death/replacement; full suite includes repossession, retirement, Stamina lifecycle and Sprint/prediction |
| Listen server + two clients | PASS | HeldInputDamageReplicationAndCleanup and SimultaneousExhaustionReplication use actual PIE worlds, NetDriver and connections; real owner Q, live authoritative contacts, normal GAS replication; no manual OnRep |
| Damage / trades / HitBatch | PASS | 35/54 blocked and 115/180 normal retained; complete regression suite includes HitBatch/Health/attacks/GAS/Movement |
| Editor build | PASS | Scripts/Build.ps1 -Target Editor succeeded; existing nonpreferred MSVC warning only |
| Final full suite | PASS | Scripts/Test.ps1: 46/46, 12 with warnings, zero failed/notRun |

## Validation and limits

Focused: Scripts/Test.ps1 -TestFilter VELRATH.Combat.Block: **6/6 PASS**, 2 with warnings, zero failed/notRun. Report: Saved/Automation/20261203T130312133Z-a4a52078e3a344c599fcee49175f7981/index.json.

Earlier full regression after implementation and before adding the second network case: **45/45 PASS**, 11 with warnings, zero failed/notRun. Report: Saved/Automation/20261203T125807841Z-9b798966cd0043ffa08c81f055bd9ffb/index.json. Final full result will supersede this count.

Blueprint/PIE loading is covered by production Blueprint pawns/startup assets and actual listen-server/two-client sessions in the suite. This is not a visual rendering review (NullRHI). The simultaneous network case injects deterministic ability start ticks into test subclasses using production geometry and the actual server clock; it dispatches the actual next combat tick and observes real replication. It does not claim network arrival at each exact combat boundary. Tick-by-tick interval proofs run synchronously in focused tests. No adverse-network profile, packaged Steam build, Dedicated Server or visual polish verification is claimed. Launcher Dedicated Server support remains unavailable. No CMB-014/Parry/Dodge/Echo/HUD/animation/lag-compensation implementation was added.

Final full suite: **46/46 PASS**, 12 with warnings, zero failed/notRun. Report: Saved/Automation/20261203T130343687Z-77f5a6f5da5441b9867284e7929440d0/index.json. Includes the final hitch test and both Block CQTest methods. git diff --check passed (existing line-ending warnings only). Working tree retains the pre-existing modified/untracked files; this task adds the native GuardBreak effect pair and this report. Build/focused/full logs are retained under Saved/Automation/CMB013-20261203-final/.
