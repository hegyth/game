# CMB-008 verification — 2026-12-02

Status: DONE. No commit/push. Existing worktree changes from earlier tasks were preserved.

## Acceptance matrix

Initial audit: timing, geometry, authority guards and CMB-007 identity were ALREADY IMPLEMENTED;
Active integration, discovery/history, counters and integrated tests were MISSING;
no unresolved technical decision BLOCKED this task. TD-05 resolution is outside scope.

| Requirement | Result | Evidence |
| --- | --- | --- |
| No query before ActiveStart; exact start; final Active tick; excluded end; Recovery (1–5) | PASS | ActiveQueries.Integration tests both windows and query totals 7/9 |
| Inside sector, outside range, outside angle, multiple targets (6–9) | PASS | ActiveQueries.Integration; existing geometry boundary/oracle suite |
| Repeated target, new action instance (10–11) | PASS | Integration repeated activations; HitDeduplication.Lifecycle |
| Moving attacker, moving target, continuous crossing (12–14) | PASS | Integration: attacker moves past target; target crosses sector with endpoints outside |
| Cancel, interrupt, Dead stop queries (15–17) | PASS | Integration explicitly advances ticks after termination; Heavy production CQTest |
| Replacement Character (18) | PASS | Integration destroys/replaces pawn between Light/Heavy; existing dedup respawn test |
| Server only (19) | PASS | Real owner-input Heavy CQTest; owner/remote registration rejection; geometry authority regression |
| No damage/Health mutation (20) | PASS | CQTest checks geometry witness attributes; no gameplay effect or attribute writes added |
| Light/Heavy timing; no duplicate boundary events (21–22) | PASS | Integration suppresses repeated tick; existing timing/Light/Heavy regression tests |
| Owner input results in server geometry contact/dedup | PASS | Extended Heavy OwningInputActivatesOneAuthoritativeHeavyAttack CQTest |
| Owner/remote state, movement/GAS replication, unchanged resources | PASS | Existing network suite plus extended production Heavy geometry checks |
| Default-off diagnostics | PASS | velrath.Combat.HitQueryDebug=0; existing GeometryDebug draw reused |

## Contracts

Discovery enumerates server AVelrathCharacter actors in the same world, excludes self,
destroying actors and Dead targets, and captures only the dedicated combat hurtbox
through its query component. It does not use movement collision or endpoint overlap
as a broadphase, so crossing targets outside both endpoints remain candidates.
All eligible targets are sampled before evaluation, including previously hit targets.
There is no target cap, team filter, collision channel, montage dependency or hit RPC.
Enumeration is intentionally simple for 3v3; its cost grows with world Character count.

GAS timing updates the phase before resolution. Only half-open Active windows invoke
queries: Light 12..18; Heavy 22..30. The first eligible sample snapshots attack shape
and server yaw and tests instantaneous contact, without a Startup sweep. Later samples
reuse CMB-006 continuous relative translation; turning does not rotate the attack.
Repeated catch-up transforms are observed samples, not reconstructed historical movement.

The full clock GUID is retained in the action context and invalidates caches on change.
Sample tick adjacency, pawn identity, dimensions and transform revision guard sweep reuse.
Successful non-test TeleportTo increments the Character transform revision, preventing
teleport bridging. Invalid attacker samples clear history; newly discovered targets
start without previous samples. EndAbility clears target samples and CMB-007 reservations
and unregisters the clock callback for completion, cancellation, interruption and death.

Every intersecting result calls TryRegisterHitTarget with the existing ActionInstanceId.
Actor weak identity and its UObject serial remain the dedup contract. No set is replicated.
Counters report action ID, local tick, query count, candidates and accepted/duplicate/rejected
contacts. They perform no gameplay mutation and logging/drawing is disabled in Shipping.

## Files changed for this task

- Source/VELRATH/{Public,Private}/Abilities/VelrathCombatGameplayAbility.{h,cpp}
- Source/VELRATH/{Public,Private}/Player/VelrathCharacter.{h,cpp}
- Source/VELRATH/{Public,Private}/Combat/VelrathCombatQueryComponent.{h,cpp}
- Source/VELRATH/Private/Tests/VelrathTestGameplayAbilities.cpp
- Source/VELRATH/Private/Tests/VelrathActiveQueriesTest.cpp (new)
- Source/VELRATH/Private/Tests/VelrathHeavyAttackNetworkTest.cpp (extended pre-existing untracked file)
- docs/TASKS.md and this report

## Validation

- Scripts/Build.ps1 -Target Editor: PASS after final C++ changes.
- Scripts/Test.ps1 -TestFilter VELRATH.Combat.ActiveQueries: PASS, 1/1;
  the expanded final version also passes in the full suite.
- Final Scripts/Test.ps1: 32 succeeded, 8 with warnings, 0 failed, 0 not run.
- Report: Saved/Automation/20261202T143944528Z-0220fe4644a7498ea87ebfc4175e9cd7/index.json.
- Includes real IpNetDriver/UNetConnection listen server plus owning and remote client
  PIE worlds; Heavy owner-input and production lifecycle CQTests both PASS.
- Full suite includes Light/Heavy, geometry/dedup, clock/state/timing, GAS,
  movement replication and Blueprint/PIE loading.
- git diff --check: PASS. Worktree is dirty with earlier tracked/untracked work plus
  the listed changes; no commit, push, reset or rebase.

## Limits and unverified behavior

No rendered manual PIE inspection of the new counters/drawing was performed: tests use
NullRHI. Existing CMB-006 visual approval is separate evidence. Network warnings about
transient PIE level NetGUID support remain in successful reports (8 tests with warnings).
Dedicated Server builds remain unavailable with the Launcher engine.
World occlusion, damage, defenses, hit result replication and rewind remain outside scope.
TeleportTo is the supported teleport discontinuity path; future code that directly warps
transforms through other APIs must also invalidate combat sample history.
