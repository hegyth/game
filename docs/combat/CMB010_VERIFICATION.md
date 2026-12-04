# CMB-010 verification - 2026-12-03

Status: DONE for the calculation-only scope explicitly requested in this task. No CMB-011 application, Health/death changes, defense eligibility, new RPC, replicated container, runtime module or binary asset changes.

## Purpose and dependency audit

Calculate authoritative deterministic damage for each CMB-009 sealed Light/Heavy contact and expose an immutable result to the next stage. GAS-003, CMB-008 and the actual sealed-batch prerequisite CMB-009 are complete. TD-01/02/03/04/05/22 are unchanged. TD-06/07 concern Block exhaustion/resource rounding and TD-10 concerns Parry direction; none is needed to calculate currently admitted unguarded contacts. No mandatory unresolved TD blocks this scope.

Initial audit: immutable hit snapshots, stable sorted contact keys, deduplication and server-only dispatch were IMPLEMENTED; damage arithmetic, damage batch and damage tests were MISSING; no current-scope criterion was BLOCKED. The user explicitly permits a pure calculation function. This supersedes the older TASKS row's prescribed execution-calculation implementation/effect-spec test for this calculation-only task. There is no effect spec in this implementation to test; actual GAS spec/context creation and application remain CMB-011. Architecture section 5 already makes execution calculations conditional on formula needs.

## Approved arithmetic

`Damage = RoundHalfUp(BaseDamage * AttackModifier * DefenseModifier * StateModifier * GuardModifier)`.

Base Light=115, Heavy=180; Attack/Defense/State=1. Guard=1 unguarded, 0.30 after successful Block; successful Parry returns zero before normal arithmetic. Fixed rational integer arithmetic implements the approved domain exactly: Block uses `(Base * 30 + 50) / 100`. Thus Light=115, Heavy=180, blocked Light=35 (34.5 rounded up), blocked Heavy=54, Parry=0. No randomness or critical branch. Intermediate values are bounded by these constants and fit int32. Unknown attack tags/guard enum values fail with a cleared output.

The specification defines no separate Damage clamp, configurable modifier range or maximum-damage rule. No arbitrary cap or clamp to target Health is introduced. Health clamping belongs to CMB-011. The helper accepts only the approved fixed modifier domain; it is not a general-purpose floating-point modifier calculator.

## Architecture and result contract

`VelrathCombatDamage::Calculate` is pure arithmetic. Only the authoritative clock dispatch creates gameplay damage batches. Immediately after hit sealing, before external sealed-batch and combat-step observers, it calculates every ordered contact once. The existing dispatch guards prevent repeated/stale ticks and client dispatch. Each catch-up tick produces its own result, including empty batches. No live Actor, ASC, Health, Stamina or tag lookup occurs in arithmetic. Current CMB-009 contacts explicitly represent unguarded hits; copied defensive tags do not establish Block/Parry success. The guard enum models already-resolved arithmetic outcomes only, without implementing future defense mechanics.

`TSharedPtr<const FVelrathCombatDamageBatch>` contains `HitBatch` (the original `TSharedPtr<const FVelrathCombatHitBatch>`) and ordered `Results { HitIndex, Damage }`. Epoch/tick live on HitBatch; attacker ID, target ID, action ID, attack type and copied snapshots are obtained from `HitBatch->Hits[HitIndex]`. This preserves exact contact identity without duplicating metadata. `GetLastDamageBatch()` is already populated when `OnBatchSealed` runs; consumers retain that const shared pointer for older batches. World reset drops the subsystem's handle. No Actor ownership or retargeting is introduced.

Both sides of simultaneous trades are calculated before any downstream observer can cancel or destroy a participant. Damage never depends on earlier damage, hypothetical lethality or target remaining Health. CMB-011 must retain both results and explicitly handle unavailable destinations according to TD-05.

## Acceptance matrix

| Criterion | Result | Evidence |
| --- | --- | --- |
| DMG-01 exact Light/Heavy | PASS | Damage.Arithmetic, seeded HitBatch trades, real Heavy owner-input network test |
| DMG-02 Block arithmetic | PASS | 35/54 exact results; no Block eligibility implementation |
| DMG-03 Parry arithmetic | PASS | zero for both attacks; no Parry eligibility implementation |
| DMG-04 RoundHalfUp/server authority | PASS | exact 34.5 -> 35; network client has no damage batch and cannot dispatch |
| DMG-05 no random criticals | PASS | 100 repetitions of every approved arithmetic case |
| Immutable identity/order and multiple targets | PASS | HitBatch.SnapshotTradesAndOrder asserts all five indices/values for 8 seeds each of Light/Light and Light/Heavy |
| Dedup/cancel/destroy/respawn | PASS | next Active tick has zero damage; retained original damage survives lifecycle changes and replacement ID |
| Separate catch-up batches | PASS | HitBatch.CatchUpAndIdentity asserts each damage batch references its exact tick's hit batch and exact Light damage |
| Health/MaxHealth unchanged | PASS | snapshot Health and before/after MaxHealth assertions; network witness Health unchanged |
| No damage application effects | PASS | no GE creation/application path in new runtime code; active effect counts unchanged in integration test |
| CMB-007/008/009, GAS and network regression | PASS | full 35/35 suite |
| Additional damage clamp | N/A | no such rule approved in COMBAT_SPEC section 8 |
| Effect-spec test | N/A | explicitly selected pure-function scope; no CMB-011 spec/application implemented |

Active-effect counts alone do not detect Instant effects; the absence of an application path is also verified by code inspection and unchanged attributes.

## Validation

- `Scripts/Build.ps1 -Target Editor`: PASS, including rebuild after added MaxHealth/effect-count/catch-up assertions.
- `Scripts/Test.ps1`: final run 35 succeeded, 8 with warnings, 0 failed, 0 notRun. Report: `Saved/Automation/20261203T060854627Z-b044a7969b3e45f4844248545aeaf72d/index.json`.
- Focused criteria within that final suite: Damage.Arithmetic 1/1; HitBatch 2/2; HeavyAttack network 2/2. Light/Heavy, Geometry, ActiveQueries, Dedup, GAS, combat-state, movement and module tests also pass.
- Actual listen-server/two-client CQTest ran in the suite, including owning Heavy input, exact server damage 180, unchanged witness Health and absent client damage batch. GAS attribute/respawn and combat-state network regressions pass.
- One-player PIE, startup content/Blueprint loading and input PIE tests pass in the same suite. No manual visual playtest or standalone packaged process test was performed.
- `git diff --check`: PASS. Working tree already contained substantial tracked/untracked CMB-006..009 work; it is preserved. No commit/push/reset/rebase.

## Files changed by this task

- New `Public/Combat/VelrathCombatDamage.h`, `Private/Combat/VelrathCombatDamage.cpp`, `Private/Tests/VelrathDamageTest.cpp` under `Source/VELRATH/`.
- Extended `Public/Combat/VelrathCombatClockSubsystem.h`, `Private/Combat/VelrathCombatClockSubsystem.cpp`, `Private/Tests/VelrathHitBatchTest.cpp`, `Private/Tests/VelrathHeavyAttackNetworkTest.cpp`.
- Updated `docs/TASKS.md`, `docs/ARCHITECTURE.md`; added this report.

## Remaining limitations

No CMB-011 GAS spec/context creation, damage application, Health/death processing or destination-unavailable outcome yet. No runtime Block/Parry/Dodge, GuardBreak, Echo, rewind, montage or HUD. Current production contacts are unguarded. The arithmetic helper is callable as ordinary C++, including client-side arithmetic; such calls cannot create authoritative results or mutate attributes. Repeatability covers approved inputs and server ordering, not cross-machine physics determinism. Existing prototype geometry/wall-occlusion limitations remain unchanged.
