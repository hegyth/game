# CMB-012 verification (2026-12-03)

Status: DONE for the approved basic Block scope. TD-11 remains OPEN until CMB-014. Direct Block-to-Parry is prohibited and unsupported. The user's explicit approval removes the former partial gate for CMB-012; TD-06/07 apply to CMB-013 and do not gate basic activation/sector. No OPEN design decision is resolved by this implementation.

## Implementation

Production `UVelrathBlockAbility` is granted alongside existing Light/Heavy via the shared startup asset, saved through Unreal Editor Python (`Scripts/ConfigureBlock.py`, preserving existing grants). Q Started/Completed/Canceled still use existing Enhanced Input routing. LocalPredicted GAS owns input lifetime and predicted owner pose/state; server Combat Clock alone owns defensive timing. `WaitInputRelease(true)` handles held input, early release and replicated generic InputReleased under the instance activation prediction key, with no Block RPC. Cancel/control/death and retirement destroy the GAS task and unregister timing; replacement has a fresh ASC and no inherited Block.

The canonical Block state spans startup and sustained hold. Protection additionally requires the active server action phase: local ticks 0,1,2 are Startup, tick 3 enters Active before snapshot capture. Sustained timing does not end at a fabricated finite duration. Block has no attack HitVolume, no cost/upkeep/GuardBreak implementation and no Parry transition. Production attack-to-Block checks the existing Light [29,36) and Heavy [54,60) windows, ends the attack with NormalCancel and starts a fresh three-tick Block startup. Incompatible actions remain rejected; early client prediction is corrected by GAS.

Sector: inclusive horizontal +/-60 degrees (120 total), current authoritative defender actor yaw captured each tick, pointing toward the attacker's snapshot center. Yaw follows turning rather than freezing at activation. Dot threshold is 0.5 with 1e-9 numerical tolerance. Coincident horizontal centers have no valid incoming direction. No Hurtbox/HitVolume geometry changed.

After every action phase advances, the shared pawn snapshot records tags, Stamina, geometry/yaw and Block readiness. Eligibility in this scope requires sufficient Stamina for the fixed incoming hit (Light 23, Heavy 36); it spends nothing. Exhaustion-hit semantics, upkeep, resource rounding and GuardBreak remain CMB-013. Per-contact `bBlocked` is sealed before pure CMB-010 calculation; CMB-011 consumes the calculated results through existing Instant Gameplay Effects. Live rotation/state changes cannot rewrite the saved result, and existing ordered simultaneous trades remain intact.

Movement uses Walk 520 * Block 0.60: forward/sideways 312 cm/s; backward adds 0.85 for 265.2 cm/s. Sprint intent remains held and resumes when the resulting state permits it. SavedMove captures/replays Block and prevents combining across transitions. Authority reads GAS state, never a client Block flag.

## Acceptance matrix

| Criterion | Result | Evidence |
| --- | --- | --- |
| Q mapping and press/release | PASS | Existing Input.Assets Q binding; Block.Network executes actual owning Enhanced Input Started/Completed bindings. |
| Exact Startup [0,3), sustained protection from 3 | PASS | Block.Boundaries; Block.SharedSnapshot dispatches hits at local ticks 2 and 3. |
| Sector front/side/back and angular boundaries | PASS | Block.Boundaries covers 0, +/-60, 59.999, +/-60.001, 90, 180 and rotated defender. |
| Light 35 / Heavy 54; ordinary 115/180 | PASS | Pure boundaries, SharedSnapshot actual clock/effect/Health integration, network cumulative Health 1000 -> 965 -> 911. |
| Multiple attacks share one snapshot; immutable outcomes | PASS | SharedSnapshot two concurrent attackers, exact tick2/tick3 results, live yaw mutation; HitBatch snapshot/trade regression. |
| Movement 0.60, backward modifier, Sprint preservation/restoration | PASS | Block.Movement; server and owner max-speed assertions in Block.Network; complete Movement regression. |
| Release, early release, interrupt, death, retirement and replacement | PASS | Block.Network quick same-frame press/release, server cancellation, death and real destroy/replace with fresh living state; GAS lifecycle regression. |
| Server authority, owner/remote replication, rejected prediction | PASS | Listen server + two client game instances; early Heavy-to-Block rejected by server and converges without stale Block; exact Health replication. |
| No Block-to-Parry; Light/Heavy cancel rules | PASS | No Block cancel windows; Boundaries denies Parry; existing production attack lifecycle/cancel-gate and Timing regressions pass. |
| GAS / Movement / attacks / HitBatch / Damage / Health regressions | PASS | Complete final 41-test suite, zero failures/notRun. |
| Blueprint/PIE load | PASS | DevEnvironment.OnePlayerPIE, Input.OnePlayerPIE and GAS.Attributes.PIE.Lifecycle pass in final suite. |
| Editor build | PASS | Scripts/Build.ps1 -Target Editor, final Result: Succeeded. |
| git diff --check | PASS | No whitespace errors; Git emits existing line-ending normalization notices. |

## Runs and reports

- Focused `Scripts/Test.ps1 -TestFilter VELRATH.Combat.Block`: 4/4 PASS, 1 with warnings, zero failed/notRun. Report: `Saved/Automation/20261203T120403786Z-a95e125c58d84390926f29eaf250aa8e/index.json`. This focused run includes early prediction rejection; the final suite below covers the final code including NormalCancel cleanup.
- Final Editor build: PASS. Log: `Saved/Automation/CMB012/CMB012-build.log`.
- Final full `Scripts/Test.ps1`: 41/41 PASS (31 clean, 10 with warnings), failed=0, notRun=0. Report: `Saved/Automation/20261203T120525956Z-be07fa1c27fd44f4ad690b2a3a048282/index.json`. All four focused Block cases pass on the final code in this report.
- Logs: `Saved/Automation/CMB012/CMB012-focused.log`, `CMB012-suite.log`, `CMB012-content.log`.
- Initial development failures were corrected: relative Editor Python path, startup asset save overlapping a test process, network input readiness, and old Input.OnePlayerPIE simultaneously pressing Light/Block while assuming Block had no production ability. The final input regression isolates Light activation; Block has its dedicated owning-input network case.
- Network warnings include existing temporary PIE level NetGUID/WorldSettings warnings. The suite passes with warnings, not warning-free.

## Files affected by CMB-012

- New: `Source/VELRATH/Public/Abilities/VelrathBlockAbility.h`, `Private/Abilities/VelrathBlockAbility.cpp`.
- Ability timing/cancel contract: `Source/VELRATH/Public/Abilities/VelrathCombatGameplayAbility.h`, `Private/Abilities/VelrathCombatGameplayAbility.cpp`.
- Input and movement: `Source/VELRATH/Private/Player/VelrathCharacter.cpp`, `Private/Player/VelrathCharacterMovementComponent.cpp`, `Public/Player/VelrathCharacterMovementComponent.h`.
- Snapshot/damage: `Source/VELRATH/Public/Combat/VelrathCombatHitBatch.h`, `Public/Combat/VelrathCombatDamage.h`, `Private/Combat/VelrathCombatDamage.cpp`, `Private/Combat/VelrathCombatClockSubsystem.cpp`.
- Content: `Content/Abilities/DA_VelrathSharedStartup.uasset`, `Scripts/ConfigureBlock.py` (Editor-side save only).
- Tests: new `Private/Tests/VelrathBlockTest.cpp`, `VelrathBlockNetworkTest.cpp`; updated `VelrathTestGameplayAbilities.h/.cpp`, `VelrathAbilitySetTest.cpp`, `VelrathGasReplicationNetworkTest.cpp`, `VelrathInputTest.cpp`, `VelrathLightAttackTest.cpp`, `VelrathHeavyAttackTest.cpp` under `Source/VELRATH`.
- Docs: `docs/TASKS.md`, `docs/ARCHITECTURE.md`, `docs/combat/COMBAT_SPEC.md`, this file.

## Limits and Git

No animation/visual-pose review was performed; Block animations are absent and outside scope. PIE load is automated with NullRHI, not a rendered presentation review. Block network checks validate speed selection and GAS rejection/correction; adverse latency/jitter/loss and measured Block locomotion under those conditions were not run, so no release-level multiplayer-readiness claim is made. Dedicated Server was neither required nor attempted. CMB-013 Stamina spending/upkeep/exhaustion/GuardBreak and CMB-014 Parry remain unimplemented; TD-11 remains OPEN. No unrelated future task was started.

The working tree was already dirty before this task, with prior CMB changes including modified and untracked source/docs and the startup binary asset. These were preserved. Final status remains dirty by design; no commit, push, reset or rebase was performed. Exact final `git status --short` is retained in `Saved/Automation/CMB012/git-status.txt`.
