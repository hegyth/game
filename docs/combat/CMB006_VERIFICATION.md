# CMB-006 implementation and verification ? 2026-12-02

Status: DONE. User-confirmed visual Debug Draw acceptance in ordinary Unreal Editor PIE recorded on 2026-12-02 closes the remaining gate, together with the prior automated evidence below. TD-01/02/03/04/22 are unchanged. No CMB-007/008 resolution, damage, montage, rewind or network protocol was added.

## Acceptance matrix

| Requirement | Result | Evidence / limit |
| --- | --- | --- |
| Separate combat hurtbox, distinct collision role | PASS | Native root-attached capsule; Geometry test and actual movement CQTest spawn/respawn lookup checks |
| Full-capsule sector intersection | PASS | Geometry test checks actual distances and contacts for both production attack definitions |
| Continuous relative translation | PASS | Convex distance minimization; crossing paths with endpoints outside, moving-attacker relative path, outside-path rejection |
| Multiple targets / self exclusion | PASS | Explicit batch returns both target intersections and excludes owner |
| Server query entry | PASS | Evaluate rejects non-authority; real network lookup checks authority on server and rejection on clients |
| Collision / movement | PASS | QueryOnly/Pawn, ignore-all channels, no overlaps/navigation; movement capsule unchanged; network movement regression passes |
| Shape validation / discontinuity | PASS | Invalid scale capture rejected; epoch, lifetime, teleport, shape and nonconsecutive ticks invalidate sweep |
| Light/Heavy / clock / timing / GAS regressions | PASS | Full suite 30/30 |
| Blueprint / PIE load | PASS | DevEnvironment.OnePlayerPIE, Input.OnePlayerPIE and CQTest worlds; NullRHI execution |
| Debug enabled/disabled identical results | PASS | Geometry test compares count and distance with toggle on/off |
| Visual debug readability in rendered PIE | PASS (user-confirmed) | User confirmed visible hurtbox capsule, correct Light/Heavy geometry and snapshots during attacks in ordinary Editor PIE; no errors observed. Multiplayer configuration was not specified; no new multi-instance claim |
| Live first/last Active sampling, heading capture, cancel/epoch cache cleanup | Deferred to CMB-008 | Explicit TD-04 implementation boundary; no automatic query scheduling or sample cache exists here. Existing ability timing tests pass, but do not validate live geometry scheduling |

## Geometry and ownership

`VelrathCombatGeometry` owns combat radius 38 cm, half-height 90 cm, sector half-height 90 cm and one linear contact tolerance 0.01 cm. Character owns a separate combat capsule attached at the root center, plus `UVelrathCombatQueryComponent`. The component has no timer, tick subscription, replication or ability ownership. Capsule collision is QueryOnly/Pawn, all responses Ignore, GenerateOverlapEvents false and navigation disabled; CharacterMovement still uses the original movement capsule.

Light and Heavy constructors each own their range/half-angle once (240 cm / 45 degrees and 300 cm / 35 degrees). The base ability exposes its definition; a plain action record carries a frozen yaw, existing action identity/StartTick, revision and copied shape for future integration. The future caller must validate/snapshot definitions and capture yaw on first eligible Active tick. No new attack-ID allocator is present.

The static helper projects center XY onto the closed sector: inside the angular wedge, radial distance to the disk; otherwise minimum distance to either finite radial edge. Vertical separation is between the capsule axis interval and the sector height interval. The sum of squared XY and Z separation is compared with `(radius + 0.01)^2`, preserving rounded corner rejection. Double precision is used throughout.

The sweep minimizes this convex squared distance over the entire relative-center segment. Ternary interval contraction (128 iterations, subject to double precision) locates the global convex minimum, also comparing both endpoints. This is numerical convex optimization, not temporal collision sampling; both-attacker-and-target translation reduces to the same relative segment. The axis remains upright and dimensions/heading fixed. No movement history is reconstructed. The API accepts a previous sample only when epoch, tick adjacency, pawn identity, revision and dimensions agree and the current sample is not a discontinuity. A first/new/discontinuous sample uses only instantaneous geometry. Teleport flags and invalidation are the future caller's responsibility.

`CaptureSample` reads authoritative capsule transforms, world time and pawn lifetime identity and rejects unsupported scale/tilt. `Evaluate` consumes an explicit immutable batch of sample values and excludes owner and non-VELRATH actors. It returns geometry diagnostics for accepted and rejected candidates; it does not enumerate targets, decide alive eligibility, deduplicate attack hits, mutate health or resolve hits. No client RPC or per-tick replication was added. Inputs must be captured together by future integration; the API does not prove a caller's supplied records are historical observations.

## Server debug draw

In a rendered listen-server PIE session, use the **server viewport** console: `velrath.Combat.GeometryDebug 1`; disable with `velrath.Combat.GeometryDebug 0`. Draw output is authority-only, default off and disabled in Shipping. Explicit Evaluate calls draw cyan capsule/axis and sector boundaries at both heights, radial sides, frozen-forward arrow, previous/current relative centers and sweep line, green accepted/red rejected contacts and epoch/tick/action/interval/range/angle/distance labels. Primitives expire after 0.12 seconds and are never replicated.

Manual Light/Heavy attacks now draw a diagnostic snapshot once on transition to Active, gated by the same cvar and server authority (non-Shipping only). It uses the actual hurtbox transform and the production ability shape, with yaw captured at that transition. The existing sector drawing is shared with Evaluate. The snapshot lasts 3 seconds, stays at its captured world position/yaw, and is labelled DIAGNOSTIC SNAPSHOT. No Evaluate call, target enumeration, hit processing, history, tick subscription, or gameplay state is added. This preview does not validate CMB-008 live sampling or heading lifecycle.

### Rendered manual acceptance - PASS (user confirmation, 2026-12-02)

The user manually checked CMB-006 in ordinary Unreal Editor PIE and confirmed:

- The debug hurtbox capsule is visible.
- Light and Heavy Attack geometry displays correctly.
- Geometry snapshots appear during attacks.
- Visualization works in ordinary PIE.
- No errors were found during the manual check.

This confirms the rendered Debug Draw acceptance required by CMB-006. The agent did not perform this visual inspection. The user did not separately report numeric measurement, toggle-off behavior, frozen-snapshot movement checks or a listen-server/client configuration; those checklist details are not claimed as individually executed. Numeric geometry and toggle result invariance retain their prior automated evidence. Live sampling and heading lifecycle remain CMB-008 scope.

The following checklist is retained for repeat verification:


1. Open the project in normal UnrealEditor (no `-NullRHI`), using the existing playable map/input setup. After rebuilding C++, reopen the Editor to load the new module.
2. In Play dropdown / multiplayer options select **Play As Listen Server**, **Number of Players = 2**, **New Editor Window (PIE)**. Use the server window, not the client window; debug primitives are not replicated. A second player is optional for the snapshot itself.
3. Focus the server game window, open console with `~` / backtick (switch keyboard layout to English if needed), enter `velrath.Combat.GeometryDebug 1`, close console.
4. Stand still on an open flat area. Press **Left Mouse Button** for Light. After startup, observe a cyan hurtbox capsule and cyan sector, with a yellow forward arrow and dimensions label for 3 seconds. Wait for it to disappear, then press **Right Mouse Button** for Heavy.
5. Confirm hurtbox radius **38 cm**, half-height **90 cm** (total height 180 cm); Light range **240 cm**, half-angle **45 degrees** (full opening 90); Heavy range **300 cm**, half-angle **35 degrees** (full opening 70). Sector vertical bounds are +/-90 cm from the captured hurtbox center; its origin coincides with that center and points along actor forward at Active entry.
6. Repeat and turn/move after the snapshot appears: the yellow arrow and sector must keep their captured world yaw/position. This intentional 3-second static preview is not a live attack volume. Stand still for alignment inspection; camera look alone need not rotate the character.
7. Disable with `velrath.Combat.GeometryDebug 0`; existing snapshots expire within 3 seconds of game time. Attack again: no new debug primitives, normal attack activation/slowdown persists. Default is 0 in a fresh process; cvar can persist between PIE sessions in one Editor process.

The user confirmation above closes CMB-006 visual acceptance. The repeat-verification checklist does not add acceptance criteria to docs/TASKS.md. Attack animations remain out of scope.

## Latest diagnostic integration validation

- `Scripts/Build.ps1 -Target Editor`: PASS after user closed Editor (initial link attempt was blocked by the open Editor DLL). Existing nonpreferred compiler warning remains.
- `Scripts/Test.ps1 -TestFilter VELRATH.Combat`: PASS, 17/17 (5 with warnings), zero failed/not run. Includes geometry, Light/Heavy and network tests with actual PIE instances under NullRHI; no rendered verification. Report: `Saved/Automation/20261202T141831568Z-7508f0cebcd14315a3a50b8cdc3ba68a/index.json`. Full suite not repeated.
- Diagnostic integration affects `Private/Abilities/VelrathCombatGameplayAbility.cpp`, `Public/Combat/VelrathCombatQueryComponent.h`, `Private/Combat/VelrathCombatQueryComponent.cpp` under `Source/VELRATH`, and this report. Gameplay geometry is unchanged.
- `git diff --check`: PASS.
- Subsequent user verification confirms rendered Debug Draw in ordinary PIE (above); the manual multiplayer configuration was not specified.

## Prior geometry validation (before diagnostic integration)

- `Scripts/Build.ps1 -Target Editor`: PASS. Installed compiler warning about nonpreferred MSVC 14.52 retained; no toolchain changes.
- `Scripts/Test.ps1 -TestFilter VELRATH.Combat.Geometry`: 1/1 PASS, one warning-bearing test (GAS GameplayCueNotifyPaths fallback).
- `Scripts/Test.ps1`: 30/30 PASS, seven warning-bearing tests, zero failed/not run. Includes Light/Heavy, clock/timing, GAS, movement, actual CQTest listen server with owning and remote clients, pawn replacement, and Blueprint/PIE load. This is local PIE, without latency/loss or packaged-build claims.
- Focused report: `Saved/Automation/20261202T140517322Z-295fb4d12fba4f89939c282a1d70a31f/index.json`.
- Full report: `Saved/Automation/20261202T140611876Z-652244ea6d0c4e99ae2f9549db7233f5/index.json`.
- Logs: `Saved/Automation/CMB006/geometry-test.log` and `full-test.log`.
- `git diff --check`: PASS (line-ending normalization notice only).

## Files affected and worktree

New: Public/Private Combat `VelrathCombatGeometry` and `VelrathCombatQueryComponent`; `Private/Tests/VelrathCombatGeometryTest.cpp`; this report.

Modified for this task: Character header/implementation; base combat ability header; Light/Heavy constructors; movement network test; `docs/ARCHITECTURE.md`; `docs/TASKS.md`. Paths under `Source/VELRATH` unless stated otherwise. The Heavy constructor was already an untracked file from CMB-005; only its geometry definition was added here.

Existing unrelated dirty content/startup/movement/GAS/input/test/spec files were preserved. `git status --short` contains these previous changes plus the files above; no commit/push/reset/rebase was performed and no binary assets were edited by CMB-006.

Remaining: no outstanding CMB-006 acceptance blockers. CMB-007 is unblocked, remains TODO and was not started; CMB-008 still awaits CMB-007 and owns sampling/action integration and lifecycle security scenarios. This closure changes only docs/TASKS.md and this report; no C++, Content assets, build or automation reruns. World occlusion remains excluded by TD-04, so geometry can intersect through walls. Dedicated Server builds remain unavailable with the Launcher engine.
