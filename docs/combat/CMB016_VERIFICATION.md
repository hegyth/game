# CMB-016 - Stamina regeneration and spending hooks

Date: 2026-12-03. Status: DONE. Scope and acceptance criteria unchanged.

## Acceptance matrix

| Requirement | Result | Evidence |
| --- | --- | --- |
| STA-01 / startup maximum 100 | PASS | Accounting uses production startup asset, current/max 100/100 |
| STA-02 / 18/sec and 45-tick delay | PASS | Accounting checks no recovery N..N+44, +0.3 at N+45 and exactly +18 over 60 eligible ticks |
| Fractional accumulation and clamps | PASS | Integer tenths, one-tenth debit, zero/full/partial/max cases; non-tenth GAS write detected |
| Spending hooks / authority / replay | PASS | Full payment default, opt-in partial, multiple spends, rejected/zero requests, stale epoch/tick, duplicate request and repeated tick, late spending suppresses regen; client API rejected |
| Clock and lifecycle | PASS | 128/32 FPS-equivalent partitions and hitch/backlog yield identical 120 ticks / 75 eligible recoveries; repossession retains state, death freezes, retirement clears tracking, replacement starts fresh |
| Replication | PASS | Real listen server, two client worlds and NetDriver/UNetConnections; owner/remote debit, recovery and replacement convergence |
| Existing gameplay / GAS / Blueprint/PIE | PASS | Full 44/44 suite includes GAS lifecycle/replication, Clock, HitBatch, Block, Damage/Health, combat state and Blueprint/PIE load |

## Representation and API

One Stamina equals ten integer units; maximum comes from the existing TD-22 initialization effect (100 -> 1000). The AttributeSet synchronizes current/max exact backing units at authoritative GAS mutation boundaries. It does not rebuild an accumulator from replication each tick. Nonrepresentable values disable exact operations with a diagnostic until coherent values arrive. No new resource attribute or independent writer exists.

The existing Combat Clock exposes `CanSpendStamina` and `TrySpendStamina(Pawn, Epoch, Tick, RequestId, RequestedUnits, ActualUnits, bAllowPartial=false)`. All amounts are integer tenths. Negative amounts, zero request IDs, stale epochs/ticks, invalid destinations, uninitialized/dead/retired pawns and clients are rejected. Default full payment rejects insufficient balance unchanged; explicit partial payment drains min(available, requested), usable for future aggregate callers. This does not implement Block affordability policy.

Request IDs must be unique within a pawn/tick. IDs are claimed before callbacks even for failed affordability/zero requests, so retries use new IDs. Reentrant spending during application and replayed tick/request work are rejected. Zero actual debit does not start/refresh delay. Positive actual debit updates LastSpendTick, including multiple debits in a tick. GAS changes use server Instant additive effects bridging exact target units to the attribute. Authoritative external GAS decreases notify the same delay hook; unsupported precision is diagnosed.

Use `GetResourceSpendTick()`: while dispatching, spending is accepted only in the phase/pre-snapshot and post-seal resource barriers. Between ticks, accepted action spending belongs to the next emitted tick. Epoch is the current clock epoch. No new RPC exists. Same-pawn repossession preserves resource/delay and does not subscribe another loop. Unregistration and epoch reset clear request/delay tracking; replacement uses new pawn/ASC initialization.

## Ordering and exact boundaries

Phases/cancel/accepted spends -> `OnPreSnapshotSpending` (reserved future upkeep) -> shared snapshot -> hit collection/resolution/seal and frozen damage calculation -> `OnResourceSpending` -> damage application and Dead finalization -> regeneration -> batch/step observers. Resource spending cannot run from snapshot/observer callbacks. Future CMB-013 must consume the explicit barriers and add its own approved GuardBreak finalization, without altering saved trades.

After positive spend in N: no regeneration N..N+44; first eligible regeneration N+45, +3 units. Any new positive debit suppresses that tick and restarts the delay. Recovery clamps at max without banking excess. Only live initialized eligible pawns regenerate; Dead and retirement freeze/stop obsolete work, without refunds. Each emitted combat tick completes before the next, including catch-up. Tests use synthetic consumers, not production Block costs/upkeep.

## Validation performed

- `Scripts/Build.ps1 -Target Editor`: PASS, including new focused/network tests. Existing toolchain emits a nonpreferred MSVC warning; no toolchain change made.
- `Scripts/Test.ps1 -TestFilter VELRATH.Combat.Stamina`: 3/3 PASS, 1 with warnings, zero failed/notRun. Tests: Accounting, Catchup, and Network.AuthorityReplicationDelayAndReplacement.
- Focused report: `Saved/Automation/20261203T124238864Z-cbfd70b4dcd148dcb29c2283d9891123/index.json`.
- `Scripts/Test.ps1`: 44/44 PASS, 11 with warnings, zero failed/notRun. Includes all required GAS/Clock/HitBatch/Block/Damage/Health and Blueprint/PIE regressions; no redundant pre-change full suite was run.
- Full report: `Saved/Automation/20261203T124317637Z-ae90fa12046e4b3488dbffce80484486/index.json`.
- Multiplayer CQTest uses the production server clock, real listen server and two clients; no manual OnRep calls. It checks server debit/replay, client rejection, exact delay/recovery, owner/remote stable endpoints, repossession, death, retirement and replacement. The synchronous boundary portion advances the actual server clock explicitly; it is not a claim about real-time network arrival at every tick.
- Final `git diff --check` and `git status --short` are recorded in the task response.

## Files changed by this task

- `Source/VELRATH/Public/Attributes/VelrathAttributeSet.h`
- `Source/VELRATH/Private/Attributes/VelrathAttributeSet.cpp`
- `Source/VELRATH/Public/Combat/VelrathCombatClockSubsystem.h`
- `Source/VELRATH/Private/Combat/VelrathCombatClockSubsystem.cpp`
- `Source/VELRATH/Private/Tests/VelrathStaminaTest.cpp` (new)
- `Source/VELRATH/Private/Tests/VelrathStaminaNetworkTest.cpp` (new)
- `docs/TASKS.md`, `docs/ARCHITECTURE.md`, `docs/combat/COMBAT_SPEC.md`, `docs/combat/CMB013_READINESS.md`, this verification record.

## Remaining limits and task status

CMB-016 DONE. CMB-013 TODO, unblocked: CMB-012 and CMB-016 DONE, TD-06/07 APPROVED. TD-11 remains OPEN until CMB-014. CMB-013 is not started. Block upkeep/hit spending/GuardBreak, Parry, Dodge, Echo, animation/HUD and lag compensation were not implemented. No adverse-network profile, packaged Steam build, dedicated-server run or visual polish verification is claimed. The Launcher engine does not provide a Dedicated Server build. No binary Content assets were edited; prior working-tree changes were preserved. No commit/push performed.
