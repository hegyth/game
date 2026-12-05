# Task74: delayed CMC responses across Dead/retirement/replacement (2026-12-05)

CMB-017 **IN PROGRESS**; CMB-014 **BLOCKED**; TD-18 **APPROVED**. This checkpoint supersedes Task73's NOT VERIFIED rows only for the precise schedules below. No gameplay fix was needed and no runtime contract, network protocol or architecture changed.

## Acceptance and delivery semantics

All four new CQTests use an actual listen server, two clients, NetDrivers/UNetConnections, authoritative clock admission, the existing packed-response gate, real source-bearing SavedMoves and GameMode RestartPlayerAtTransform/possession. The gate stores original received FCharacterMoveResponsePackedBits unchanged on the original owning Actor. Release goes through that Actor's reflected ClientMoveResponsePacked into native CMC ClientHandleMoveResponse, now instrumented in development builds. A held response is delayed at dispatch after native Actor/channel routing, not claimed to be a wire packet delivered later. No response is copied to another pawn, no source is fabricated, no PrepMoveFor/OnRep/replay function is invoked manually.

A one-time authority-only swept20cm lateral fixture disagreement ensures a genuine correction rather than only a good-move ACK. It does not change frozen force or travel. The controller/ASC/RMS are initialized normally. Strong diagnostic references preserve UObject memory for inspection, not Actor validity or ticking; they are released in AFTER_EACH before PIE world cleanup. The actual old client Actor still receives normal destruction/EndPlay and becomes invalid.

| Scenario | Result | Actual ordering / evidence |
| --- | --- | --- |
| A | PASS | Source-bearing SavedMoves, real source correction dispatch while active, native replay and mapping, then Dead -> retirement -> GameMode replacement |
| B | PASS | Dead/ClientEnd removes source, server old pawn Destroy/EndPlay retires it, genuine response dispatched on still-valid original client CMC before any new server pawn exists; then replacement |
| C | PASS for authoritative possession ordering | Dead/ClientEnd, server retirement, GameMode creates and possesses replacement, then genuine response dispatched on original client CMC during the normal delay before old client EndPlay. Subsequent owner possession/clean new CMC/GAS/movement asserted |
| D | PASS | Real correction dispatch after authoritative Dead termination and owner ClientEnd, before Actor destruction; native replay of3 source-bearing old SavedMoves,0 violations,0cm horizontal displacement in each stale move; retirement/replacement follows |
| Replay on an already destroyed old client CMC | NOT APPLICABLE to CMC replay | Actual old EndPlay is observed; OldValid=0 and OldCMCValidData=0 after new owner possession. Installed UE ClientUpdatePositionAfterServerUpdate exits immediately when HasValidData is false. No call on the destroyed Actor is used to manufacture a rejection |
| Wire-delayed RPC first arriving after old client channel destruction | NOT VERIFIED separately | The gate delays dispatch after channel receipt; these tests do not claim a native channel-drop experiment. Likewise C does not claim delayed dispatch after replacement possession has already replicated to the owner |

B/C intentionally exploit an ordinary network window: server retirement does not synchronously destroy the remote Actor. Old client HasValidData=1 at native response dispatch, so delivery is real and safe, not a call into destroyed memory. Server HasKnockbackControlForTest(old)=false and old/new source counts remain0. B/C have0 stale replays because normal client destruction precedes a later CMC replay tick; replay is not required for these two deliveries. D deliberately leaves the Actor alive through the native replay tick. After destruction no queued payload is forwarded. No impossibility of all delayed RPC schedules is claimed.

## Focused RMS lifecycle provenance

Final focused A-D report: Saved/Automation/20261205T083121106Z-2c27b9c8c5004238bcce019902c760ec/index.json; console cmb017-task74-verified-corrections.log.4/4 PASS with warnings. All old CombatActorIds=2, all replacements=4; old server pawn suffix_C_1, old owner suffix_C_0, replacement suffix_C_3. Full world-qualified paths and ApplicationIds are retained in the report.

| Case | ApplicationId | Server -> local ID | Selected response timestamp | Dead / retirement / possession tick |
| --- | --- | --- | --- | --- |
| A |9D8DBD134CE9B83486FB9C9BE42320EC|1 ->2|0.066667|120 /123 /123|
| B |746E8CD84F22503B4B05219D11876D9D|3 ->4|0.066667|118 /121 /121|
| C |55A81CB54412DB5A344125892C924E13|5 ->6|0.066667|118 /121 /121|
| D |EEDC9E94408F98E1DC009DBACD25B1F0|7 ->8|0.066667|118 /122 /122|

These IDs are native per-run allocations; equality between server/local IDs is not required. Mapping is asserted against RootMotionIDMappings, not inferred from final coordinates. NativeResponse logs target MovementComponent path, source-correction flag, original timestamp, completed ApplicationId and valid-data state. Record/Buffered/BeforePrep/Prepared/PostUpdate rows retain SavedMove provenance. D recorded source-bearing moves0.066667,0.083334,0.100000,0.116667; correction acknowledges0.066667, then replays the latter3. Prepared stages contain no live application; ActiveCount=0, NewSource=0 and each horizontal ReplayDisplacement=0. Client combat tick0 is not an authoritative timestamp. AuthorityTermination=Unknown in the generic replay row is not interpreted as a different reason: LifecycleDead and the server physical termination path establish Dead, and clock absence is asserted on the authoritative world.

At Dead, A authority/owner travel50.000092/62.500119cm; B37.500372/50.000394; C37.500076/50.000176; D37.500143/50.000170. These contemporaneous prediction phases differ by one move; every travel is within150cm and each active component has one source with the same ApplicationId. Retirement clears old clock ownership and RMS. Replacement has independent CombatActorId/ASC,0 sources, invalid LastEndedKnockback identity, no Dead tag, no old source-correction callback and working ordinary owner-driven movement. Server/source creation, owner installation, saved move, correction/mapping, replay, Dead cleanup, delayed delivery and new possession are thus evidenced across A-D. Reconnect and allocation reuse across a reconnect remain outside this proof.

## Falling XYZ during flight, not only after landing

New KnockbackFallingXYZ uses existing actual base loss and lower replicated landing platform. OnWorldPostActorTick samples each world separately. First mode-transition samples record capsule XYZ, actual mesh world XYZ, base, source count, movement timestamp and remote smoothing offset. Authority always replicates its native transform timestamp in this fixture to permit provenance matching; no production setting or smoothing mode is changed. Source force Z is asserted zero whenever a source is live. Finite capsule/mesh coordinates, actual Falling on each peer, Walking at the end and existing10cm final XYZ convergence are asserted.

Final focused report Saved/Automation/20261205T083205271Z-591fac543ab94c179b298c6af6a25b2a/index.json; console cmb017-task74-verified-falling.log:1/1 PASS with warnings.

| Phase (first local observation, not simultaneous samples) | Server capsule XYZ | Owner capsule XYZ | Remote capsule XYZ |
| --- | --- | --- | --- |
| Before base loss, Walking |(1000,0,502.15)|(1012.5,0,502.15)|(1000,0,502.15)|
| First Falling, no base |(1125,0,470.293)|(1125,0,470.293)|(1125,0,470.232)|
| First Walking after landing |(1150,0,92.15)|(1150,0,92.15)|(1150,0,92.14)|

Remote first-Falling actual mesh=(1119.186,0,380.212), smoothing offset=(-5.814,0,-0.019); first-landing mesh=(1150,0,2.715), smoothing offset=(0,0,0.575). Mesh includes the normal approximately-90cm base translation; its offset is not extra capsule travel or forced Knockback Z. Server listen-server mesh also has native smoothing and is logged separately from capsule position.

During actual Falling, server/owner positions are compared at matching native client move timestamps, not matching wall-clock callbacks:53 matches, maximum XYZ error0.000073cm. Remote received replicated movement is compared with server history at matching native transform timestamps:33 matches, maximum error0.004953cm. Both use the unchanged10cm bound. Raw contemporaneous capsule separations are separately measured: owner0.000073cm, remote0.286575cm in this run. Final positions converge at(1150,0,92.15), Walking, new base acquired,0 RMS.

The remote aligned number measures received replicated capsule trajectory, not a claim that smoothed mesh equals authority at the same instant. Actual mesh XYZ/smoothing observations are preserved; visual-quality acceptance under arbitrary lag/loss and a universal no-rubber-banding threshold are not inferred. No equal landed endpoints are used as flight evidence.

## Validation and scope

Editor build PASS: cmb017-task74-final-build.log. Focused A-D/mapping4/4 and Falling1/1 PASS on final C++ state, run sequentially. First diagnostic compile errors (TObjectPtr type inference) were fixed. Initial run reached A's gameplay assertions but failed PIE teardown because diagnostic strong references were not released; AFTER_EACH now resets them before world cleanup, subsequent focused runs complete normally. Diagnostic failures remain in their logs and are not passing evidence.

Final suite/load results are recorded below after completion. Changes are development-only telemetry, test gating and CQTests plus documentation. No production CMC/RMS fix, gameplay value, TD-18, respawn mechanism, engine/toolchain or binary asset changed. Architecture remains unchanged. Existing user edits and logs preserved; no files deleted, no commit/push/reset/rebase, no user Editor terminated and no concurrent PIE/network runners.

Mandatory criteria still open: real reconnect, full arbitration permutations, final audit of every CMB-017 acceptance criterion. Post-owner-possession/channel-drop and arbitrary latency/presentation schedules are not silently included in A-D's scoped proof. CMB-017 stays IN PROGRESS; CMB-014 stays BLOCKED.

---
# Task 73: lifecycle and base-loss verification continuation (2026-12-05)

CMB-017 **IN PROGRESS**; CMB-014 **BLOCKED**; TD-18 **APPROVED**.
This is partial Task73 acceptance. No runtime gameplay or architecture changed.

| Acceptance | Evidence / result |
| --- | --- |
| Listen server + two clients, owner RMS and actual SavedMove before retirement | PASS focused replacement run; source-bearing timestamp0.066667, one owner RMS |
| Dead, retirement, GameMode replacement, possession | PASS focused run; old CombatActorId2, new4; different pawn/ASC, old RMS/clock removed, new source count0 |
| Fresh termination identity and replacement voluntary movement / GAS | Assertions added; final suite result below |
| Delayed corrections A/B/C/D across replacement | NOT VERIFIED. Replacement test does not hold and deliver old-actor corrections. No engine-impossibility claim |
| Reconnect | NOT VERIFIED; no disconnect/reconnect scenario implemented. Same-pawn repossession is not reconnect |
| RMS mapping entire replacement/reconnect lifecycle | NOT VERIFIED; existing native mapping telemetry remains, no claim of end-to-end coverage |
| Stale replay after actual base loss | PASS focused:11 actual stale moves,0 violations; physical TravelCap150cm |
| Falling then Walking on lower landing surface | PASS focused: base loss during active RMS, native landing; final server/owner/remote (1150,20,92.15), mode Walking, PlatformFloor |
| XYZ after landing | PASS focused; owner deviation0.000006cm, remote0cm, unchanged10cm bound |
| XYZ while continuously falling | NOT VERIFIED. Original no-landing diagnostic failed10cm XYZ comparison (~28cm); settled landing does not resolve transient falling presentation |
| No repeated RMS after base reacquisition | PASS scoped landing endpoint:0 RMS after native reacquisition and stale replay |
| Full arbitration permutations | Remain incomplete, outside this continuation |

Replacement diagnostic failures are retained: first two attempts timed out waiting for source-bearing moves. Final fixture waits for client initialization and replicates a floating, gravity-free starting position before admission. This prevents initial ground collision from consuming Knockback before the owner can record it. No transforms are copied between worlds. Dead is entered through EnterDeadState; destruction retires the ASC; GameMode RestartPlayerAtTransform supplies ordinary spawning/possession.

Base-loss diagnostics: initial fixture continued falling during latent endpoint capture. Both frozen and current-authority XYZ comparisons failed. Added a lower replicated landing platform (top Z=0, below initial platform top410) and allowed1.5s instead of1s before final capture. Native floor/gravity code observes loss and reacquisition; no movement-mode restoration is fabricated. This adds settled landing coverage and preserves the transient falling limitation above. Assertions still require source-bearing post-ClientEnd replay and physical cap termination.

Reconnect infrastructure investigation: UE CQTest FBasePIENetworkComponent::SetWorlds assigns worlds to fixed ClientStates, and ConnectClientsToServer matches each connection by client local port. ThenClientJoins supports a new late PIE client; it does not itself reconnect a disconnected slot. A reconnect fixture still needs to retain old identity, perform ordinary engine disconnect/travel, await a new NetDriver/connection, remap the harness slot and verify server cleanup/new pawn/GAS/movement. This is unfinished harness work, not a proven Unreal limitation or an environment blocker. No replacement/reconnect correction sequence is declared impossible or PASS by inspection.

Validation evidence: cmb017-task73-final-build.log (Editor PASS), cmb017-task73-replacement3.log (focused1/1 PASS with warnings before added recovery assertions), cmb017-task73-loss4.log (focused1/1 PASS with warnings). Earlier failed logs are diagnostic only. Full suite and load results follow below.

---
# Task 72: moving bases and actual World Tick hitch (2026-12-05)

CMB-017 **IN PROGRESS**; CMB-014 **BLOCKED**; TD-18 remains APPROVED. No production gameplay, clock architecture, duration, cap, tolerances or assets changed. Existing user changes remain intact.

New native test-only platform supplies identical floor geometry on network replicas, replicated movement and native component identities. All network fixtures use a listen server, two clients, actual NetDrivers and connections. CMC detects floors and updates bases; fixtures never copy pawn/RMS state between worlds. Platforms move through ordinary Actor ticking; authoritative platform translation is subtracted from world displacement over the same measurement interval.

## Moving-base evidence matrix

These are scoped fixture results, not exhaustive acceptance across every surface, platform rotation or network schedule.

| Scenario | Physical network result | World / platform / own travel (cm) | Correction/replay evidence |
| --- | --- | --- | --- |
| A Stationary platform | PASS | 150 / 0 / 150 | Matching application and owner identity; ordinary fixture has zero replay |
| B Platform already translating before admission | PASS | 210.000151 / 60.000151 / 150 | Owner/remote converge; no stale replay claimed for this variant |
| C Platform starts translating during live RMS | PASS | 210.000210 / 60.000210 / 150 | Separate stale fixture: 11 actual post-ClientEnd moves, zero violations |
| D Transition between coplanar surfaces | PASS (same physical transition as E) | 150 / 0 / 150 | No separate network slope-seam coverage claimed |
| E Actual movement-base switch during live RMS | PASS | 150 / 0 / 150 | Native switch observed while active; separate stale fixture: 11 moves, zero violations |
| F Loss of movement base | PASS physical fixture | 150 / 0 / 150 | Native loss observed while active; falling remains native; post-loss stale replay NOT VERIFIED separately |
| Translating base plus blocking wall | PASS physical fixture | 51.494998 / 20.000070 / 31.494928 | Early collision termination, no retry; this variant has zero stale replay |

All rows run normal voluntary movement recovery. Cap applies to own travel, not platform translation. Current platform fixtures also assert a capsule blocking-overlap query is false at authority capture. Frozen force stays (750,0,0) across base changes; no vertical RMS force is introduced. Loss-of-base Z falls under gravity rather than a launch; final authority Z was129.967708cm in the focused loss run, while the supported switch stays502.149996cm.

Stationary and switch/loss focused endpoint deviations were0cm horizontally for owner and remote. Moving replay world/platform travel was210.000210/60.000210cm; moving plain run deviation0.000180cm for each client. Moving-wall endpoint owner/remote deviations0.000070/0.004998cm; peak contemporaneous cross-world deviation12.5cm includes reception lag. Full coordinates and maxima are retained in logs; these are not synchronized-time error estimates or a full XYZ presentation proof.

Replay fixture detail: based trajectories matched exactly, so the first gated moving test received only good-move ACKs and correctly FAILED with zero stale moves (`cmb017-task72-moving-replay.log`). The fixture now creates a swept, authority-only20cm lateral setup disagreement once, immediately after admission and before travel capture. This does not alter frozen force or source state. Native CMC creates/transports the real correction. The existing response-selection gate holds original response bits until ClientEnd, releases one genuine correction, waits for actual replay, then releases the remainder. No manual SavedMove/replay/adjustment invocation, fabricated source, transform copying between peers or extra RPC. Moving and switch replay then each observed11 stale SavedMoves with0 violations. Server source1/owner source2 and common ApplicationId are logged; native mapping rows accompany replay. Simulated proxies use movement replication and carry0 local RMS, as expected. Broader mapping retirement acceptance remains open.

## Actual game World Tick hitch

Focused fixture owns an isolated Game UWorld and its actual subsystem, initializes actors and BeginPlay, then issues one UWorld::Tick(LEVELTICK_All, requestedDelta). It does not call PerformMovement or CombatClock::Tick directly, or replace the hitch with normal ticks. Engine frame counter advances between isolated world frames because TickTaskManager visits each tick function once per engine frame. A controllerless physics-enabled Character supplies local physical movement; startup attributes are initialized through ordinary possession first. No user Editor is stopped.

| Requested / measured World Delta | First logical catch-up steps | Free-space physical displacement | Wall displacement |
| --- | --- | --- | --- |
| 100 / 100ms | 6 | 75.000001cm; source/entry still live | 73.962500cm; collision removes source/entry |
| 250 / 250ms | 8 | 150cm; cap removes source/entry | 73.962500cm; collision removes source/entry |
| 500 / 500ms | 8 | 150cm; cap removes source/entry | 73.962500cm; collision removes source/entry |

Eight is the existing maximum logical steps per World Tick, not a dropped-time policy. Subsequent ordinary world frames drain backlog and expire remaining ownership; focused assertions require no RMS/clock entry, no residual forced motion and restored ordinary movement. Free-space physical integration runs through CMC before subsystem catch-up in this world order; it can reach the150cm cap within the large physical update, which removes clock ownership early. This is native physical integration of the large World Delta, not a displacement issued by combat catch-up. At100ms the live source has75cm accumulated travel and later normal world frames finish/expire it.

Network hitch injects exactly one measured game World Delta using test-only WorldSettings time dilation in OnWorldTickStart (computed from that frame's incoming Delta), restoring it in OnWorldPostActorTick. Delegate handles are removed after the fixture. It does not stall the process, sleep, mutate transport packets, invoke CMC movement directly or claim an OS scheduling stall. NetDriver and real game World Tick remain active. Actual deltas100/250/500ms and catch-up6/8/8 were measured. In the baseline network fixtures each hitch frame physically advances about12.5000cm: incoming autonomous SavedMoves are processed through native net dispatch before logical catch-up, rather than integrating the entire server World Delta as autonomous travel. The clock then expires at its existing deadline; no physical catch-up lump is added. Source/entry cleanup and movement recovery are asserted at final capture.

Hitch stale fixtures retain80ms packet emulation and owner voluntary pre-motion. Their purpose is actual post-ClientEnd replay. The first combined run had4/6 success:250/500ms cases each had45 actual stale moves and0 replay violations but correctly failed an inherited *active*-source correction assertion (first correction arrived only after clock expiry). The new hitch-stale cases require actual ended-application replay and zero resurrection/violations; existing active-correction fixtures retain their original assertion. No tolerance changed and no stale replay requirement was removed.

## Validation and remaining acceptance

Validation runs are sequential, with no overlapping PIE/network runners. Earlier diagnostic failures are retained: double-initialized isolated World (corrected), dynamic generic platform fixture timed out awaiting base (replaced with native replicated platform defaults), zero-correction based replay, and the active-versus-stale hitch expectation described above. These failures are not passing evidence.

Final sequential verification:

| Check | Result | Evidence |
| --- | --- | --- |
| Editor build | PASS | cmb017-task72-final2-build.log |
| Focused moving base | 1/1 PASS, with warnings | cmb017-task72-verified-base-focused.log |
| Focused actual World Tick hitch | 1/1 PASS, six physical scenarios, with warnings | cmb017-task72-verified-hitch-focused.log |
| Network hitch, plain + actual stale replay | 6/6 PASS, with warnings | cmb017-task72-final2-hitch-network.log |
| Final full suite | 94/94 PASS:51 clean +43 with warnings;0 failed/notRun | cmb017-task72-verified-suite.log |
| Network Knockback in final suite | 27/27 PASS (actual listen-server/two-client worlds) | Same full report |
| Cap / collision / free-space stale regressions | 10 /6 /45 real stale moves;0 violations in each | Same full report |
| Moving base / base-switch stale replay | 11 /11 real stale moves;0 violations/resurrections | Same full report |
| Movement/GAS/Combat regressions | PASS within full suite | Same full report |
| Blueprint/PIE load after suite | OnePlayerPIE1/1 PASS, with warnings | cmb017-task72-verified-load.log |
| git diff --check | PASS | cmb017-task72-diffcheck.log |
| git status | Existing dirty tree retained, test header/logs added; no commit/push | cmb017-task72-status.log |

Final full report: Saved/Automation/20261205T064629993Z-6c072ff5ed864a3383b41b09e02bc9e2/index.json. Final Blueprint/PIE report: Saved/Automation/20261205T064915452Z-4198fa3964294518ad2f4d1c5f1b809c/index.json. Warnings are retained as warnings, not clean passes. The earlier84/84 suite and17/17 network run preceded the added hitch/replay fixtures and are superseded by this94-test report.

Final suite native mappings are19->20 for moving-base replay,7->8 for base-switch replay,9->10 for cap,41->42 for collision,29->30 for free-space. IDs vary across tests; the isolated1->2 evidence above is not a requirement to reset native allocation. Moving-base replay final world/platform/own travel=210.000180/60.000180/150cm, owner/remote horizontal endpoint deviations0.000180/0.000107cm. Base-switch replay=150/0/150cm, endpoint deviations0/0.000024cm. All show one distinct owner source ID for the application, maximum live owner count1 and proxy count0, with actual mapping telemetry and zero per-move violations.

Final dedicated hitch run:100ms stale52 moves,250ms stale45 moves,500ms stale45 moves, all zero replay violations/resurrections. Corresponding measured World Delta100/250/500ms, first catch-up6/8/8; server physical hitch-frame movement12.500033cm in each stale variant. The250/500ms stale runs show source/entry already absent after catch-up. Plain variants still have source/entry at their earlier injection point and remove them at their unchanged clock deadline. Lifetime phase at injection matters; a large World Delta alone does not determine remaining logical duration.

These green fixtures do not establish independently forced replay after base loss, every platform/collision combination, or complete XYZ presentation/mapping retirement. Those coverage limits remain NOT VERIFIED; no blanket claim that every Moving Base acceptance permutation is closed is made.

Mandatory criteria still not covered exhaustively: delayed correction after pawn replacement; reconnect; full arbitration permutations; full RMS mapping retirement/path lifecycle. Scope limits also remain visible: independently forced replay after base loss and complete XYZ remote presentation acceptance. Platform rotation is outside the tested translating-base fixtures. No green suite automatically closes those gates. CMB-017 stays IN PROGRESS and CMB-014 stays BLOCKED. No following gameplay task, commit or push.

Task72 changed files: Source/VELRATH/Private/Tests/VelrathCrowdControlTest.cpp; Source/VELRATH/Private/Tests/VelrathCrowdControlNetworkTest.cpp; new Source/VELRATH/Private/Tests/VelrathKnockbackTestPlatform.h; docs/TASKS.md; this report. All other dirty files predate this task. Architecture is unchanged because the approved runtime contract is unchanged.

---

# Task 71: CapStaleReplay response selection (2026-12-05)

CMB-017 **IN PROGRESS**; CMB-014 **BLOCKED**; TD-18 remains APPROVED. This checkpoint supersedes Task70's cap replay failure for the fixture described here. Existing user changes are preserved.

Root cause experimentally separated: `cmb017-task71-baseline.log` reproduces zero replay with real corrections already received (Ack=0, timestamps0.133334..0.283334). Thus correction generation and packet receipt are not missing. The old ClientEnd handler forwards the entire queue synchronously; successive corrections acknowledge the buffered history before the next CMC tick can replay it. Collision uses40ms emulation and voluntary pre-motion; its later arriving corrections leave six stale moves, whereas the no-lag cap fixture drains its available corrections at once. An ACK is not necessarily a good-move response: a correction also acknowledges moves through its timestamp. The cap baseline contained corrections, not just good-move ACKs.

Test-only change: decode only the UE5.7.4 packed response header (AckGoodMove bit, timestamp), retain original bits unchanged, and after actual ClientEnd dispatch the first genuine correction alone. Hold every subsequent response until native PostUpdate_Replay has observed a stale move; then release the remainder. No fixture position disagreement was needed. No manual PrepMoveFor/adjustment, synthetic SavedMoves, copied transforms/RMS, production RPC, gameplay or tolerance changes. This is controlled RPC processing after receipt, not wire packet reordering. The selected correction is checked experimentally against the buffered timestamps; if no correction arrives or no stale move replays, the existing assertions fail.

Final focused cap (`cmb017-task71-final-cap.log`): PASS. Authority ApplicationId A52729C24EF5B2B40861EAA8F4DAF7A5, server SourceId1, owner SourceId2; native MappingBeforeBatch confirms1->2. TravelCap removes at combat tick130, RMS time0.200001s, travel150.000000cm. Twelve owner source-bearing recorded moves have timestamps0.116667..0.300001 (the last records the move that reaches the cap). ClientEnd arrives at owner WorldTime1.060197, with16 buffered moves and last ack0.033333. Correction0.133334 is forwarded after ClientEnd. Next native batch retains10 moves, timestamps0.150000..0.300001. All10 are stale; zero replay violations/resurrections, live RMS count0 before preparation, after preparation, during OnMovementUpdated and after replay. Each replay displacement is0cm; absent-source travel0 is an absence sentinel, not historical accumulated travel. Authority accumulated150cm is recorded separately. ClockEntry=0 during every replay and server clock entry remains absent at final capture. Client combat tick0 is logged honestly, not presented as an authoritative timestamp mapping.

Additional telemetry logs source-bearing move creation, held response type/timestamp, ClientEnd buffer/ack, selected response, BeforePrep, Prepared, DuringReplay, PostUpdate_Replay and batch mappings. Original checks during physical MoveUpdatedComponentImpl remain. Production Knockback and its saved-source removal guard are unchanged.

Sequential verification (no simultaneous PIE/network runners):

| Check | Result | Console evidence |
| --- | --- | --- |
| Editor build | PASS | cmb017-task71-final-build.log |
| Focused CapStaleReplay | 1/1 PASS,10 stale moves,0 violations | cmb017-task71-final-cap.log |
| CollisionStaleReplay regression | 1/1 PASS,6 stale moves,0 violations | cmb017-task71-wall.log |
| Free-space stale regression | 1/1 PASS,45 stale moves,0 violations | cmb017-task71-free.log |
| Knockback multiplayer | 13/13 PASS (13 with warnings) | cmb017-task71-network.log |
| Full Scripts/Test.ps1 | 79/79 PASS (51 clean,28 with warnings),0 failed/notRun; CrowdControl33/33 | cmb017-task71-suite.log |
| Blueprint/PIE load after suite | DevEnvironment.OnePlayerPIE1/1 PASS (warning) | cmb017-task71-load.log |

Full report: Saved/Automation/20261205T060423915Z-08ec7dbeeae14749982cda683a5135e4/index.json. Separate Blueprint/PIE report: Saved/Automation/20261205T060616700Z-d3d68b3b26dc447fa789ad434616f7e6/index.json. These runs include actual listen-server/two-client worlds. Warnings are retained, not counted as clean successes. Earlier baseline FAIL and intermediate compile failure (private identity accessor, then fixed with a development-only getter) remain in diagnostic logs; they are not passing evidence.

Final git diff --check PASS; dirty tree retains10 pre-existing tracked modified paths, with Task71 changes confined to the seven files below. Added validation logs remain untracked alongside prior user logs. Git status recorded in cmb017-task71-status.log.

Remaining mandatory acceptance: network moving-base/base-switch; delayed correction after pawn replacement; reconnect; full arbitration permutations; actual World Tick hitch; full RMS mapping/replay/path acceptance. These remain unverified by this task, even with a green suite. No following task started, no binary asset edit, user Editor termination, commit or push.

Files changed by Task71: Private/Player/VelrathCharacter.cpp; Public/Player/VelrathCharacter.h; Private/Player/VelrathCharacterMovementComponent.cpp; Public/Player/VelrathCharacterMovementComponent.h; Private/Tests/VelrathCrowdControlNetworkTest.cpp (under Source/VELRATH); docs/TASKS.md and this report. Other pre-existing dirty files remain untouched.

---

# Task 70: controlled packed response delivery (2026-12-04)

CMB-017 **IN PROGRESS**; CMB-014 **BLOCKED**. Earlier checkpoints below are historical.

The approved CS11 distinguishes a 150cm upper bound from the normal 60Hz target. Logical lifetime [S,S+12) does not promise 0.2s of CMC integration when incoming autonomous movement is delayed. No speed, clock, duration, cap, prediction protocol or gameplay changes were made.

Timing reproduction (`cmb017-task70-test3.log`): net displacement115.001013cm, but source accumulated travel100.000329cm. Eight OnMovementUpdated samples at ticks137..144 have DeltaTime approximately0.01666671s, source time0.133334s. Clock removes the source at145. The approximately15cm difference is non-source movement before the source's physical updates; the fixture samples its start at admission, rather than at first RMS integration. Thus net displacement/750 is not RMS simulation time. The historical115.000488cm run lacks this instrumentation; its exact physical steps cannot be recovered retrospectively. The new reproduction explains the same approximately115cm symptom without pretending those runs are identical. No evidence of cap clipping or lost accumulated travel in these eight samples. Expiry prevents subsequent physical steps; no catch-up lump is permitted. Delay of server processing of autonomous moves is relevant independently of asynchronous owner confirmation. The new normal free-space timing control reaches150cm in twelve physical updates, source time0.200001s (`cmb017-task70-test1.log`). Cap termination is therefore reachable under the approved contract.

Development-only harness intercepts the existing ACharacter ClientMoveResponsePacked dispatch through ProcessEvent, retains received FCharacterMoveResponsePackedBits unchanged, then forwards the original payloads through native dispatch after authoritative ClientEnd has removed the source. It holds acknowledgements as well as corrections, preserving buffered moves. It neither edits SavedMoves/transforms nor invokes replay/adjustment implementations. UE5.7.4 packed send/receive and Character RPC implementations are nonvirtual; the reflected ProcessEvent dispatch is the narrow available interception point without an engine edit or new RPC. Queue belongs to the test pawn and is destroyed with its PIE world on failure; no global transport settings or production protocol are introduced. This is controlled RPC processing after network receipt, not a claim of wire-level packet reordering.

WallStaleReplay uses the gate with existing40ms emulation. CapStaleReplay uses the same gate without additional packet lag or voluntary pre-motion, so physical TravelCap is a real precondition rather than hoping it beats clock expiry under80ms lag. Clock-expired delayed-motion evidence remains separate above. The gated test requires actual post-end stale moves, zero replay violations/resurrections and received held responses; active-source replay is checked by the separate ForcedCorrection fixture. PrepMoveFor and PostUpdate_Replay checks remain, with an additional source check inside physical MoveUpdatedComponentImpl. Timing logs record source installation/removal, combat tick, source simulation time, movement DeltaTime, accumulated source travel and actual displacement. Physical reasons now use Collision/TravelCap/ClockExpiry; terminal control cleanup distinguishes Death/Retirement in development telemetry.

Installed UE source clarifies timing: ApplyRootMotionSource initializes authority StartTime from ServerData->CurrentClientTimeStamp; incoming client moves, rather than combat callbacks, drive physical simulation for an autonomous owner. Source GetTime is integrated simulation time, not elapsed World time. The new logs count OnMovementUpdated samples, not every PerformMovement invocation or substep; full entry/exit counts and a retrospective first/last partial-step proof for the historical run remain NOT VERIFIED. No actual World Tick hitch/catch-up was injected here.

Mapping remains native: recorded server1/local2 is legitimate and ApplicationId remains the matching identity. ConvertRootMotionServerIDsToLocalIDs removes mappings that are expired or no longer present in the acknowledged local source group when the next conversion runs; source removal alone does not assert immediate mapping-array deletion. This task does not claim exhaustive mapping retirement, reconnect or replacement validation. A queue of responses released together can acknowledge older moves before replay; acceptance still requires actual individual post-end stale moves, so empty coverage fails.

Verified focused results (`cmb017-task70-verified-test1..5.log`): normal timing PASS; wall stale replay PASS with6 actual post-ClientEnd moves/0 violations; cap stale replay FAIL; free-space stale replay PASS with45 moves/0 violations. Cap physically reaches150cm with source time0.200001s, but owner records0 CMC replay batches and0 stale moves. The failure is now replay generation/provenance, not failure to reach the cap. Holding responses cannot by itself create a correction that needs replay in an otherwise convergent trajectory. Releasing all responses together also allows later acknowledgements to consume the desired history. The cap run does not decode queued response timestamps/types, so which of these prevented replay is NOT experimentally separated. Minimum remaining test-only refinement: retain/identify a genuine correction timestamp preceding buffered active-source moves, release that response alone after ClientEnd and keep subsequent ACKs gated through the observed native replay; create a controlled server/owner position disagreement in fixture setup if no correction was generated. Do not manually manufacture a correction or alter SavedMove contents. This is unfinished harness work, not an engine impossibility.

Final verified CrowdControl report:32/33 PASS (17 clean+15 warnings),1 FAIL CapStaleReplay,0 notRun. Report Saved/Automation/20261204T112659972Z-16e8efa0b2fa4f6e927a7522a63c827b/index.json. The earlier task70-final diagnostic chain crashed in worldless KnockbackClock due to unchecked timing-only GetWorld; the verified build guards missing World/subsystem and completes that fixture. Earlier failure/crash logs are retained, not counted as final passing evidence.

Final Editor build PASS (`cmb017-task70-verified-build.log`). Tests ran strictly sequentially, including final full Scripts/Test.ps1: **78/79 PASS** (51 clean+27 warnings),1 FAIL CapStaleReplay,0 notRun; report Saved/Automation/20261204T112815588Z-87bdb0e399d74fbaabedb2d7264e73b7/index.json. Includes actual listen-server/two-client CQTests, OnePlayerPIE and Input OnePlayerPIE success. Full suite wall/free stale replay pass; cap remains FAIL. No rerun was used to seek a random PASS; rebuild/rechecks followed concrete telemetry fixes. git diff --check PASS; dirty tree recorded in cmb017-task70-status.log.

This task edits8 files: Public/Private Player/VelrathCharacter; Public/Private Player/VelrathCharacterMovementComponent; Private/Combat/VelrathCombatClockSubsystem; Private/Tests/VelrathCrowdControlNetworkTest (under Source/VELRATH), docs/TASKS.md and this report. Prior CrowdControlTest/HeavyAttackNetworkTest edits and all other user changes preserved. Architecture document unchanged because production contract is unchanged. No binary asset edit, user Editor termination, commit or push.

Scope limits: six stale collision moves with zero intermediate source violations prove this fixture's absence of live ended RMS, not complete displacement-path/mapping acceptance. Exact historical115.000488cm timing, per-PerformMovement call/substep accounting, event-aligned combat timestamps on clients (their clock stays0), mapping cleanup across all lifecycle transitions and every requested per-move clock-entry field remain unverified. Cap post-end replay remains the sole current suite failure and needs the response selection/release barrier described above. No broader CMB-017 acceptance is waived. Remaining required gates: network moving-base/base-switch, delayed replacement corrections, reconnect, full arbitration permutations, actual World Tick hitch, and full replay/mapping/path acceptance. No other CMB-017 work is closed automatically.

---

# CMB-017 individual replay investigation (2026-12-04)

**CMB-017 IN PROGRESS; CMB-014 BLOCKED.** This section supersedes earlier batch-level stale replay PASS claims. Work remains incomplete.

Original suite failure: `VELRATH.Combat.CrowdControl.Network.FVelrathControlNetworkTest.KnockbackWallStaleReplay`, assertion at original line241 (`InactiveSavedSourceReplaysForTest > StaleReplayStart`), cmb017-extension-suite-final.log. Seven correction batches/two active batches did not include a post-ClientEnd batch with buffered application identity. That assertion was correct to fail: convergence did not prove the required sequence.

New instrumentation observes actual FSavedMove PostUpdate_Replay calls, preserving original recorded ApplicationId/LocalID independently of mutable SavedRootMotion. It records scenario, client clock tick, move timestamp, before/after active state, after LocalID, authority reason supplied through the in-process test fixture (no RPC), active count, travel, replay displacement and source appearance. Client clock Tick=0 is not an authoritative timestamp; event-aligned combat tick mapping remains missing. Travel=0 when source is absent is an absence sentinel, not reconstructed historical travel. Source appearance before authoritative termination can be legitimate correction of local collision; only completed applications, identity mismatch and duplicates fail safety checks.

The first instrumented run (cmb017-current-focused.log; 17 passed/6 failed) exposed a separate implementation defect: native PrepMoveFor restores an already completed application from SavedRootMotion. Free-space stale fixture recorded45 individual post-end replay moves and43 safety violations, despite the old batch-end resurrection count being zero. Other latency fixtures also exposed this behavior. An example move advanced12.500033cm with the ended source active. This invalidates previous claims that zero batch-end resurrections proved replay safety.

Minimal runtime fix: retain the latest authoritative ClientEnd ApplicationId and mark that application's saved sources for removal/clean them before native PrepMoveFor. No root-motion copying, direct test invocation of replay, custom prediction, new RPC, cap/duration/tolerance or smoothing change. UE5.7.4 installed CharacterMovementComponent.cpp confirms native replay sequence PrepMoveFor -> MoveAutonomous -> PostUpdate_Replay; native AckMove removes acknowledged moves through the correction timestamp. The last-ended identity guard does not close delayed replacement/reconnect acceptance.

Collision fixture scheduling remains uncontrolled: outgoing PktLag delays movement acknowledgements, corrections and source RPCs together, while correction acknowledgement can discard active-source moves before ClientEnd arrives. ForceClientAdjustment requests a correction; it does not select or retain a particular unacknowledged timestamp. Thus this fixture cannot guarantee the requested collision/post-end replay ordering. No test has been skipped or weakened to report PASS. A minimal next supported fixture is separate listen-server/client instances using directional UE packet simulation (incoming/outgoing settings), staged receipt/record/termination barriers and capture of the correction acknowledgement timestamp. It must first prove a pre-end source-bearing move remains unacknowledged, then deliver correction and require its actual PostUpdate_Replay. This is proposed work, not verified evidence or proof that UE cannot support it.

Cap stale replay remains OPEN: the existing free-space scenario ends by ClockOrCap and cannot distinguish travel-cap termination from12-tick expiry. Physical150cm cap and collision boundaries remain covered by existing deterministic fixtures; they do not prove a cap-terminated network replay. Exact authoritative reason and source mapping table remain OPEN. Equality of application GUID and consistency of owner LocalID are checked, but do not prove CMC server-to-local mapping.

Network deviations: historical136.208/69.995cm and175.001cm peaks compare different simulation times and include reception/smoothing lag. The newly observed within-replay resurrection is real additional motion; those peaks cannot now be attributed solely to expected lag. Event-aligned start/reception/first motion/correction/replay/end/smoothing/convergence measurements remain necessary.

Remaining mandatory gates: collision and cap stale replay with guaranteed provenance; exact mapping; moving-base network/base-switch; delayed replacement corrections; reconnect; full arbitration; actual World Tick hitch; end-to-end replay mapping. No CMB-017 DONE claim.

Final validation: Editor build PASS (`cmb017-current-final-build.log`). Full `Scripts/Test.ps1`: **77/78 PASS (51 clean +26 with warnings),1 FAIL,0 notRun**; `cmb017-current-suite.log`, report `Saved/Automation/20261204T105202637Z-5a81dc6546304577941de498158c62c4/index.json`. CrowdControl subset in the final suite32/33 PASS; relevant physical collision/cap, real listen-server/two-client CQTests, Movement, GAS/Combat and OnePlayerPIE all pass except WallStaleReplay. Earlier focused run was diagnostic and RED; it is not final passing evidence.

Final free-space stale replay:18 correction batches/6 active,1 inactive buffered-source batch,45 individual stale moves,0 safety violations; active count stays0 after end and no source appearance. GUID B85AB6FB47B002773B9362992B41C5A4, owner LocalID18. Residual replay displacement0.333335cm in sample rows is ordinary move motion; absence of a live source does not constitute a complete path-bound proof. Server travel115.023cm; owner/remote peaks112.125/58.329cm. Final wall stale fixture:7 batches/2 active,0 individual stale moves,0 safety violations, server travel108.775cm, owner/remote peaks50.011/34.995cm and final convergence. Zero violations with zero stale moves cannot establish collision replay safety. No exact cap termination replay result available.

Only this turn's source edits: Private/Player/VelrathCharacterMovementComponent.cpp, Public/Player/VelrathCharacterMovementComponent.h, Private/Tests/VelrathCrowdControlNetworkTest.cpp; documentation: this file and docs/TASKS.md. Pre-existing CrowdControlTest.cpp and HeavyAttackNetworkTest.cpp edits preserved. Git remains dirty with7 tracked modified files and pre-existing plus5 new validation logs. `git diff --check` PASS (line-ending warnings only); no commit/push, binary asset change or user Editor termination.

---

# CMB-017 seam, moving base and network lifecycle continuation (2026-12-04)

**CMB-017 IN PROGRESS; CMB-014 BLOCKED.** This checkpoint supersedes conflicting rows below only for the fixtures explicitly described here. No full acceptance claim.

| Acceptance | Result / scope |
| --- | --- |
| Floor -> 20 degree slope -> floor boundary | PASS physical: both directions cross the seam during active Knockback, 150cm horizontal, grounded Walking, no endpoint capsule overlap, source removed |
| Stationary / translating movement base | PASS physical: actual CMC movement base acquired; stationary150cm; base moves60cm and character210cm, own travel150cm, unchangedZ and Walking |
| Base changes / network platform correction | OPEN: translating fixture does not prove rotating/base-switch/correction behavior |
| Collision correction and stale replay | New real listen-server/two-client fixtures, 40ms read-back emulation; original free-space stale replay retains80ms; final results below |
| Retirement / same-pawn repossession / GameMode restart | New network fixture uses actual UnPossess/Possess, Destroy and RestartPlayerAtTransform with fresh pawn/ASC; final results below. Not death-triggered automatic respawn or reconnect |
| Arbitration | Existing six distinct-source permutations retained; exact full contact-key ties and network permutations OPEN |
| Replay path / mapping | Batch-level post-ClientEnd provenance and zero final resurrection retained; per-saved-move intermediate path bounds and CMC server/local mapping table remain OPEN |
| World Tick hitch / initial penetration / reconnect | OPEN, no dedicated acceptance implementation or reconnect harness added |

Two runtime defects were reproduced and minimally fixed. UpdateBasedMovement invokes MoveUpdatedComponentImpl for external platform travel: previously a60cm platform translation left only105cm of own Knockback travel (165cm total). A scoped guard around native based movement excludes external displacement from the Knockback cap/obstacle logic, without changing CMC prediction. Second, an ascending walkable slope normal was treated as an opposing obstacle at a flat/slope seam: X-75 -> -1.806 instead of+75. Grounded walkable support no longer marks the source blocked. Final physical endpoints are -75/112.150 ->75/141.887 and the reverse, with full150cm horizontal motion. No gameplay speed, duration, network tolerance or smoothing changes.

Network deviation interpretation: historical same-wall-time peaks136.208/69.995 and175.001cm are not timestamp-aligned path errors. Outgoing80ms on each end delays delivery of authoritative start/correction (B), while remote replicated movement and smoothing lag authority (A/E). These are plausible contributors, not an experimentally isolated attribution of each peak. Existing batch-level instrumentation shows buffered application identity after ClientEnd and zero live source after replay; it does not exclude transient resurrection or incorrect motion within each replayed saved move (C/D). Exact source mapping and event-aligned trajectory sampling are still required; no transient acceptance threshold has been invented. Final convergence alone does not close this gate.

Files for this continuation: Private/Player/VelrathCharacterMovementComponent.cpp; Public/Player/VelrathCharacterMovementComponent.h; Private/Tests/VelrathCrowdControlTest.cpp; Private/Tests/VelrathCrowdControlNetworkTest.cpp (under Source/VELRATH), this report and docs/TASKS.md. Pre-existing edits including HeavyAttack helper changes preserved. No binary assets, toolchain updates, commits/pushes or user Editor termination.

Final Editor build PASS: Scripts/Build.ps1 -Target Editor, cmb017-extension-build-final3.log. Final full Scripts/Test.ps1: **77/78 PASS**, including26 with warnings; **1 FAIL**,0 notRun. Report Saved/Automation/20261204T104453488Z-c3819e14db6b4b92a06e633ecd30d57a/index.json; console cmb017-extension-suite-final.log. Includes focused new fixtures, real network CQTests, Movement/Combat regressions and Blueprint/OnePlayerPIE. The suite is RED, not the historical73/73 baseline.

Final fixture results: KnockbackFloorSlopeSeam PASS; KnockbackMovingBase PASS; KnockbackRetirementRespawn PASS (same-pawn UnPossess/Possess preserves source pointer; active retirement removes RMS and clock entry; GameMode creates different pawn/ASC; replacement appears on both clients without RMS). This does not inject old-pawn corrections across replacement and does not reconnect a connection; these remain missing tests, not an established engine/toolchain infrastructure blocker.

KnockbackWallCorrection PASS with outgoing40ms on all3 drivers:7 real owner CMC replays,2 active; ApplicationId equality, one distinct owner LocalID, sampled max active RMS server1/owner1/remote0, final0. Server X1008.128 ->1116.900,108.771cm travel; ticks134..145; collision and early clock-entry cleanup asserted. Owner/remote peak50.000/34.166cm, final0/0.000250cm. Source-ID conversion table and intra-replay counts remain uninstrumented.

**KnockbackWallStaleReplay FAIL** at outgoing40ms:7 owner replays,2 active, but0 post-ClientEnd replay batches with buffered application identity. The fixture therefore does not prove collision-terminated stale replay, despite final convergence. SourceResurrections=0 without provenance is insufficient. Earlier80ms version failed early clock-entry cleanup; it must not be counted as a collision acceptance PASS. Existing free-space80ms stale replay still observes9 post-end batches and0 final resurrections. Collision/cap-terminated multi-move replay, exact key arbitration and network base-switch remain mandatory open work.

Final git diff --check PASS (line-ending normalization warnings only); git status remains dirty, captured in cmb017-extension-status.log. No commit/push. CMB-017 IN PROGRESS; CMB-014 BLOCKED.

 Early runs deliberately exposed base-cap/seam defects and fixture errors; they are not passing evidence. Build3 failed on TObjectPtr auto deduction in the new test; final build uses an explicit controller pointer. Client readiness now tests replicated pawn availability, rather than a server-only initialization flag. Wall bound derives from the actual fixture wall and capsule radius.

---

# Knockback terrain / replay provenance checkpoint ? 2026-12-04

**CMB-017 IN PROGRESS; CMB-014 BLOCKED. Mandatory acceptance remains incomplete.**
This continuation adds tests and WITH_DEV_AUTOMATION_TESTS instrumentation only. Runtime movement/network contracts, 60Hz clock and acceptance tolerances are unchanged. Earlier checkpoint evidence is retained below.

## Mandatory acceptance matrix

| Criterion | Current result | Evidence / exact outstanding work |
| --- | --- | --- |
| Flinch / Stagger / Slow | Prior accepted coverage retained | Full suite rerun below; no mechanic changes |
| Frozen authoritative direction / 150cm cap / 12 ticks | PASS, scoped fixtures | Existing Clock/Physical/network fixtures and new grounded terrain cases |
| Forced correction during live RMS | PASS, scoped | Real listen server/two clients, 40ms outgoing delay; 9 actual CMC replays, 2 while active in focused control run |
| Stale saved-move replay after termination | PASS, scoped free-space probe; full gate OPEN | New KnockbackStaleReplay uses80ms outgoing delay and forces server adjustments through termination. Before Super replay, buffered SavedMoves contain exact ApplicationId received in ClientEnd, with no live source.9 such real replay batches;0 live-source resurrections after replay. Collision/cap-terminated stale replay and per-replayed-move intermediate path bounds remain unverified |
| RMS identity / duplication | PARTIAL | Server and owner ApplicationId equality asserted. Both current and pending live source arrays counted; sampled maximum server1 / owner1 / remote0, final0. One distinct owner LocalID per scenario. No assertion of server-to-local CMC mapping table or source count inside every replayed move; remote uses native replicated movement without local RMS |
| Packet loss / latency / combined / recovery | PASS for applied emulation and convergence; full gate OPEN | SetPacketSimulationSettings and read-back on all3 NetDrivers; reset before physical recovery. Transient deviation remains up to175.001cm; no tolerance increase or full-path acceptance claim |
| Physical hitch | PARTIAL, prior fixture retained | Single250ms PerformMovement is not one delayed World Tick with actual clock catch-up; that required fixture remains absent |
| Flat floor / uphill / downhill | PASS, physical only | New KnockbackTerrain: grounded walking, full150cm horizontal,20-degree slopes, Z follows geometry within0.1cm, RMS removal, no penetration and ordinary grounded movement recovery |
| Floor-to-slope transition | OPEN | Separate uninterrupted surfaces do not exercise seam traversal |
| Moving base / platform + correction | OPEN | No moving-base fixture implemented |
| Collision start / middle / cap boundary / StepUp | PASS, prior physical fixture | Existing gap0.1/75/150cm and active StepUp rejection |
| Multiple obstacles / corner | PASS, scoped physical fixtures | New KnockbackCorners: two sequential walls stopsX73.987; perpendicular corner stopsX=Y74.284. No slide/retry, no Z impulse, zero RMS, blocking capsule-overlap query false. Network corner correction and initial penetration recovery remain OPEN |
| Death / retirement / repossession | PASS, prior scoped fixtures | Existing Clock lifecycle; no new network lifecycle proof |
| Actual active-effect respawn / reconnect | OPEN | Actual GameMode respawn flow and delayed old-pawn corrections not exercised |
| Simultaneous arbitration | PASS, prior6 source-order permutations; full gate OPEN |3 distinct source keys, same result/duration; network permutations and contact-key ties absent |
| Coordinates / final convergence | PASS, scoped | Full server/owner/remote start/end coordinates and final deviations logged; final threshold stays10cm |
| Exact termination telemetry | PARTIAL | Collision vs ClockOrCap; clock expiry and cap are not separately instrumented |
| Full CMB-017 acceptance | NOT MET | Required World Tick hitch, terrain seam/base, lifecycle, replay path and network arbitration coverage above remains unfinished |
| CMB-014 | BLOCKED | Full CMB-017 prerequisite not complete; no Parry changes |

## Focused network measurements

All settings below are outgoing PktLag ms / PktLoss percent, actually applied to listen server and both clients. Packet loss is stochastic; discarded packet totals are not measured. Recovery resets all3 drivers to0/0 and checks ordinary owner movement reaches authority.

| Scenario | Lag/loss | CMC replays / active | Max owner / remote deviation cm | Final owner / remote deviation cm |
| --- | --- | --- | --- | --- |
| Baseline |0/0|0/0|12.500/12.500|0/0.000049|
| Forced correction |40/0|9/2|74.834/45.828|0.833336/0.165523|
| Latency |80/0|10/2|175.001/62.500|0/0.000184|
| Loss |0/10|0/0|12.500/25.000|0/0.000299|
| Combined |80/10|7/2|175.000/62.500|0/0.000256|
| Wall |0/0|0/0|12.500/12.500|0.000003/0.002500|
| Stale replay provenance |80/0|27/6|136.208/69.995|2.333421/1.002508|

First6 rows: cmb017-terrain-control.log,26/26 PASS (11 with warnings), report Saved/Automation/20261204T073651599Z-4481e0dcf0e64a84bbd7fc662e414f85/index.json. This run predates the final stale-provenance instrumentation. Last row: cmb017-replay-provenance.log,1/1 PASS, report Saved/Automation/20261204T073905558Z-056d137e7e6749568af0056e2674d7ad/index.json.

Provenance scenario: ServerStart(1008.125,0,500), ServerEnd(1123.126,0,500); OwnerStart(1008.125,0,500), OwnerEnd(1125.459,0,500); RemoteStart(1008.123,0,500), RemoteEnd(1122.123,0,500); ticks133..145; ClockOrCap termination. Application5B20399E4D296EE051EEA29D418A9070 matches server LocalID1 and owner LocalID2. Duration=-1 intentionally leaves expiry to Combat Clock. Nine replay batches after ClientEnd have saved source identity; zero active sources after those replays. Counts describe replay batches, not number of individual saved moves. No manual OnRep invocation or actor relocation substitutes for movement during measurement (initial fixture placement is explicit).

Physical terrain endpoints: flat(150,0,112.150); downhill(150,0,61.277); uphill(150,0,170.468). Respective starts Z112.150/115.872/115.872. Initial terrain test failed because expected pitch sign was reversed; corrected expectation follows Unreal's surface orientation, without a production fix or relaxed tolerance. A telemetry build initially failed due to a nonexistent RMS ServerID member and CQTest void assertion in a bool polling lambda; corrected to log actual LocalIDs and AddError in polling. Server mapping-table coverage is not claimed.

## Files and validation

This continuation changes Source/VELRATH/Public/Player/VelrathCharacterMovementComponent.h, Private/Player/VelrathCharacterMovementComponent.cpp (test-only instrumentation); Private/Tests/VelrathCrowdControlTest.cpp; Private/Tests/VelrathCrowdControlNetworkTest.cpp; docs/combat/CMB017_VERIFICATION.md; docs/TASKS.md. Existing HeavyAttack helper changes and prior user edits retained. ARCHITECTURE.md needs no update because runtime contract is unchanged. No binary asset edit, commit/push or forced user Editor termination.

Editor build PASS: Scripts/Build.ps1 -Target Editor, cmb017-replay-build-final.log. Final Scripts/Test.ps1: **73/73 PASS**,24 with warnings,0 failed/notRun. Report: Saved/Automation/20261204T073930703Z-b92941936346405ea74d00b09783dc24/index.json; console cmb017-final-suite.log. Includes GAS/Combat/Movement, real listen-server/two-client tests and Blueprint/OnePlayerPIE checks. New stale-provenance probe repeats9 post-ClientEnd replay batches with0 active-source resurrections. Warnings are retained in the automation report; this is not a warning-free run. git diff --check PASS (exit0); full status saved in cmb017-final-status.log. Working tree remains uncommitted with prior edits and validation logs. Mandatory uncovered acceptance is listed above and is not waived.

---

# Knockback stress checkpoint ? 2026-12-04

**CMB-017 IN PROGRESS; CMB-014 BLOCKED. Mandatory Knockback acceptance is incomplete.**
This checkpoint supersedes the older Knockback coverage statements below. Runtime movement rules and tolerances were not changed. Added test-only CMC replay counters, forced-correction/emulation CQTests, six arbitration permutations, physical long-update and collision-boundary tests. Existing user changes preserved.

## Current mandatory acceptance matrix

| Criterion | Status | Evidence / remaining work |
| --- | --- | --- |
| Flinch / Stagger / Slow | Prior accepted coverage retained | Historical matrix below; final regression results recorded below |
| Authoritative direction / 150cm cap / 12 logical ticks | PASS, basic fixtures | Existing Clock/Physical/network fixtures; no universal stress guarantee |
| Forced correction during live RMS | PASS, scoped | Real listen server + two clients; ForceClientAdjustment each active combat step, 40ms outgoing delay; actual CMC saved-move replay counter must increase during active Knockback |
| Stale saved-move replay after termination | OPEN / acceptance not met | No dedicated provenance/assertion for replay of a pre-termination saved move after termination. Ordinary convergence is insufficient |
| Packet loss / latency / combined | PASS for applied emulation and final convergence only | Actual UE FPacketSimulationSettings on all three NetDrivers, read-back assertions; full path safety remains OPEN |
| RMS identity / duplication | OPEN / acceptance not met | No exhaustive source count and application/local/server-ID telemetry through corrections; source observation/removal alone is insufficient |
| Physical hitch | PARTIAL | Single 250ms PerformMovement moves150cm, no Z launch, cleanup stops residual and ordinary movement resumes. This is not a delayed World Tick + Combat Clock catch-up test |
| Floor / slope / floor-to-slope | OPEN / acceptance not met | New physical/network tests use gravity-free falling; no terrain acceptance claimed |
| Moving base / platform + correction | OPEN / acceptance not met | No moving-base fixture implemented |
| Start / middle / cap-boundary wall collision | PASS, physical fixture | Wall gaps0.1/75/150cm -> X0/73.987/148.988; no crossing, RMS removed, no residual movement; StepUp explicitly rejected while active |
| Multiple obstacles / corner / penetration recovery | OPEN / acceptance not met | Single-axis wall cases do not prove these geometries |
| Death / retirement / repossession | PASS, existing scoped fixtures | Existing Clock test; not a network respawn/reconnect proof |
| Actual respawn while old pawn has active RMS / reconnect | OPEN / acceptance not met | Existing fresh pawn assertion does not exercise GameMode respawn flow or delayed old-pawn corrections |
| Simultaneous arbitration permutations | PASS, scoped | All6 permutations of3 distinct registered sources select minimum stable source key and frozen +X750; active direct replacement rejected, original deadline retained. Exhaustive contact-key field ties and network permutations remain OPEN |
| Multiplayer coordinates / final convergence | PASS, scoped | Real NetDrivers/connections; unchanged10cm final threshold. Large transient error remains an acceptance concern, not hidden by final convergence |
| Complete mandatory Knockback acceptance | NOT MET | Stale replay, identity telemetry, full World Tick hitch, terrain/base, corner geometry, actual respawn/reconnect and full network arbitration remain unfinished |
| CMB-014 | BLOCKED | Full CMB-017 prerequisite not complete; no Parry changes |

## Focused measurements

Final focused report: Saved/Automation/20261204T072234170Z-514f0e5ac26848c5859bc3ec402a9324/index.json: **24/24 PASS**,11 with warnings,0 failed/notRun.

All outgoing emulation is applied to listen-server and both client NetDrivers after setup, before authoritative intent. UE5.7.4 SetPacketSimulationSettings is used; driver PktLag/PktLoss values are asserted. Settings reset to zero on all three drivers before ordinary movement recovery. Packet loss is stochastic, one run per scenario; packet discard totals are not instrumented. No loss-coverage or reliability probability claim.

| Scenario | PktLag ms / PktLoss % per outgoing driver | Actual owner replay / during active RMS | Max server-owner / server-remote deviation cm | Server X start -> end |
| --- | --- | --- | --- | --- |
| Baseline | 0 /0 | 0 /0 | 12.504 /12.504 | 1000 ->1150 |
| Forced correction, moving owner | 40 /0 | 10 /2 | 75.102 /46.662 | 1008.125 ->1140.796 |
| Latency | 80 /0 | 9 /2 | 175.035 /62.500 | 1000 ->1100.001 |
| Packet loss | 0 /10 | 0 /0 | 12.500 /12.500 | 1000 ->1150 |
| Combined | 80 /10 | 9 /2 | 162.500 /150.000 | 1000 ->1100 |
| Wall | 0 /0 | 0 /0 | 12.500 /12.500 | 1000 ->1050.988 |

These are focused-run observations, not the later regression-run measurements. Exact server/owner/remote starts/ends and observed start/end ticks are retained in the report entries and cmb017-stress-focused-final.log. Every scenario asserts final2D deviation<=10cm, source removal and physical ordinary movement recovery. Forced scenario final owner deviation0.833cm; latency/combined focused owner endpoints match server to printed precision. Remote final convergence is asserted <=10cm; precise final deviation is not separately logged. Termination labels remain ClockOrCap vs Collision rather than an instrumented exact terminal reason. RMS duplication/unexpected renewed movement through stale replay is unverified. Transient errors up to175.035cm must not be described as full latency acceptance; tolerances were not increased.

## Validation and affected files

Editor build PASS: Scripts/Build.ps1 -Target Editor, cmb017-stress-build.log. Build initially exposed an existing Unity compilation collision: SpawnMovementTestFloor was defined in both MovementReplication and HeavyAttack test files. Renamed only the HeavyAttack helper and its two call sites to SpawnHeavyAttackTestFloor.

Initial forced-correction fixture with zero latency correctly failed its replay assertion (0 real replays); final40ms scenario produced pending saved moves and10 replays,2 while active. Initial full regression:69 tests,1 failure from that fixture. Do not treat that initial run as green.

Affected source: Public/Player/VelrathCharacterMovementComponent.h; Private/Player/VelrathCharacterMovementComponent.cpp (WITH_DEV_AUTOMATION_TESTS counters only); Private/Tests/VelrathCrowdControlTest.cpp; Private/Tests/VelrathCrowdControlNetworkTest.cpp; Private/Tests/VelrathHeavyAttackNetworkTest.cpp. Documentation: this report and docs/TASKS.md. No network/movement contract change, binary asset edit, commit/push or forced user Editor termination.

Final full regression: **70/70 PASS**,23 with warnings,0 failed/notRun. Scripts/Test.ps1 report: Saved/Automation/20261204T072330434Z-d6fa07243ca047dbb4398e9c1d981d39/index.json; console cmb017-stress-suite-final.log. Includes GAS/Combat/Movement, real listen-server/two-client CQTests, Blueprint startup content and OnePlayerPIE. Focused physical and arbitration tests also pass in this final build. git diff --check PASS; full dirty working-tree status in cmb017-stress-status.log. Existing staged user changes remain staged; this continuation is uncommitted. No acceptance criterion was waived.

---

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


## SavedMove scheduling investigation (2026-12-04, current continuation)

CMB-017 IN PROGRESS; CMB-014 BLOCKED. This continuation does not close replay acceptance.

Added development-only Prepared-stage assertions immediately after native PrepMoveFor, buffered immutable RecordedApplication/RecordedSourceId and LastAckedMove timestamp snapshots before each batch, native RootMotionIDMappings observation, and batch-end completed-application checks. Physical termination telemetry now distinguishes collision/cap at OnMovementUpdated, including actual travel. KnockbackCapStaleReplay requires physical cap termination and 150cm, rather than accepting clock expiry as cap evidence. Gameplay values and protocols are unchanged.

Original wall reproduction: cmb017-order-wall.log, report Saved/Automation/20261204T110747258Z-06144732c65d48668466364361e608fc/index.json. FAIL, 0 individual stale moves, 0 observed violations. Seven replay batches contain six buffered moves each. Ack timestamps advance 0.350010 through 0.450011. Buffered application-bearing moves include timestamps 0.450011, 0.466678 and 0.483344; later moves 0.500011 onward have no recorded application. Every observed batch has Ended=zero: the reliable ClientEnd has not been processed at replay time. Thus local collision removal is not proof of authoritative termination receipt. Earlier moves are acknowledged progressively; the harness does not preserve a correction for their timestamps until after ClientEnd. Provenance survives cleanup in RecordedApplication. Absence of stale replay remains FAIL.

Actual UE mapping observed in that real listen-server/two-client run: ServerID=1 maps to LocalID=2. Application matches the server GUID in the same log. Mapping was observed before several replay batches, not yet proven across every required correction/termination stage. Native engine source inspected: CharacterMovementComponent.cpp ClientUpdatePositionAfterServerUpdate calls PrepMoveFor, MoveAutonomous, PostUpdate_Replay for unacknowledged moves; ConvertRootMotionServerIDsToLocalIDs matches against acknowledged SavedRootMotion and maintains RootMotionIDMappings. AckMove retires acknowledged moves. ForceClientAdjustment requests a response to a subsequent client move; it does not reserve a timestamp or order that response relative to ClientEnd.

A diagnostic 0ms server/80ms client outgoing-delay experiment failed the early-collision requirement and was removed. Its log cmb017-order-asymmetric.log is retained. It is not a successful collision replay and is not included in acceptance.

Concrete minimal harness extension still needed: add a test-only scoped outgoing movement-response gate, using the native packed CMC response transport, that queues an actual server-generated correction for an application-bearing timestamp. Keep newer application-bearing moves unacknowledged, let ordinary reliable ClientEnd arrive, assert buffered identity and absent clock ownership, then release the original correction unchanged. Do not copy transforms/RMS or directly call replay/adjustment implementations. Capture response timestamp, delivery and ack events; assert ClientEnd-before-Prep and at least one recorded matching stale move. Gate must restore transport settings on failure/teardown. Apply the same sequence to actual physical cap termination; if clock wins, fail the scenario. Current coarse NetDriver emulation and ForceClientAdjustment alone provide no such event-order guarantee. This is unfinished harness work, not an engine impossibility or an environment blocker.

Focused final filter VELRATH.Combat.CrowdControl: 31 PASS (14 with warnings) / 2 FAIL / 0 notRun (report Saved/Automation/20261204T110934394Z-8bd06f870d0d4a4492b8090e11536954/index.json). FAILs are WallStaleReplay (zero post-end individual stale moves) and new CapStaleReplay (physical cap precondition fails: server travel115.000488cm, clock expiry). Cap post-termination stale count is not accepted/measured because the mandatory cap precondition aborts the case. Free-space KnockbackStaleReplay45 individual stale moves/0 violations, including Prepared-stage check. No RMS resurrection observed in those45 moves; this does not prove wall/cap safety. Editor build PASS: cmb017-order-build-final.log. Focused and full-suite processes overlapped on this host; timing-sensitive results carry that scheduling limitation. Neither was rerun to seek a random PASS.

Final full Scripts/Test.ps1: **77/79 PASS** (26 with warnings),2 FAIL,0 notRun. Report Saved/Automation/20261204T110934237Z-93be9d9ad15b485c8d144a6d9fd51477/index.json; log cmb017-order-suite.log. Same wall/cap FAILs. Movement, Combat, real network CQTests and OnePlayerPIE/Input/attribute PIE regressions passed. Required replay/mapping acceptance remains incomplete. git diff --check PASS (documentation line-ending warnings). Current continuation affected five files: Private/Player/VelrathCharacterMovementComponent.cpp, Public/Player/VelrathCharacterMovementComponent.h, Private/Tests/VelrathCrowdControlNetworkTest.cpp (under Source/VELRATH), docs/TASKS.md and this report. Other pre-existing changes preserved; full dirty status in cmb017-order-status.log. No commit/push or forced user Editor termination.

## Task73 measured hitch intervals

Final suite telemetry (cm); every row ends by ClockExpiry. Displacement12.5 is the server hitch-frame horizontal displacement between HitchBeforePosition and the next OnWorldTickStart observation, not total lifecycle travel. Total is separately measured from source-admission ServerStart to final ServerEnd. The stale variants start from a voluntarily moving owner and inject later in the lifecycle; totals are observations of those schedules, not guaranteed distances.

| World Delta | Catch-up | Plain hitch-frame / total | Stale hitch-frame / total |
| --- | --- | --- | --- |
|100ms|6|12.500022 /100.006945|12.500033 /52.500405|
|250ms|8|12.500027 /25.000054|12.500033 /29.562648|
|500ms|8|12.500022 /25.000054|12.500033 /22.718625|

ClockExpiry TerminationTravelForTest=0 is an unset physical-termination sentinel; it must not be interpreted as measured zero total movement. The Server measurement row supplies the total above; Stage=Remove records source travel separately. Isolated-world focused hitch integration remains75/150/150cm in the hitch frame. Thus12.5cm and focused75/150cm describe different integration paths/intervals. This telemetry does not establish a timestamp-aligned presentation guarantee, and no new minimum-distance assertion or approved duration/cap change is introduced.

## Task73 final sequential validation

- Editor build PASS: cmb017-task73-final-build.log.
- Full Scripts/Test.ps1:95/95 PASS (44 with warnings),0 failed/notRun. Report Saved/Automation/20261205T070958882Z-6b86766a39d34331b4004fa0f2f227a4/index.json; console cmb017-task73-suite.log. Includes focused lifecycle, movement/GAS/combat and28 network Knockback tests with actual listen server/two-client worlds.
- Replacement fresh-termination/GAS/ordinary-movement assertions PASS in full suite. Does not verify delayed old-pawn corrections or complete replacement XYZ convergence.
- Base-loss stale11; cap10; collision6; free-space45; hitch100/250/500ms52/45/45 actual stale moves, all0 violations. Base-loss native mapping5->6; cap11->12; free31->32; collision43->44. These are native local IDs, not an equality requirement. Full mapping through replacement/reconnect remains NOT VERIFIED.
- Full-suite base-loss endpoint: server/owner/remote (1150,20,92.15), Walking, PlatformFloor, own travel150cm, platform displacement0; owner XYZ deviation0, remote0.000002cm. Reacquired base and0 RMS do not prove every continuous-falling trajectory.
- Separate Blueprint/PIE OnePlayerPIE:1/1 PASS with warnings. Report Saved/Automation/20261205T071255651Z-7a9d8261483848fab18f8f58ec91653d/index.json; console cmb017-task73-load.log.
- git diff --check PASS (documentation line-ending warnings). Dirty status retained in cmb017-task73-status.log.

This continuation edits only Source/VELRATH/Private/Tests/VelrathCrowdControlNetworkTest.cpp, docs/TASKS.md and docs/combat/CMB017_VERIFICATION.md, and adds task73 validation logs. Other tracked/untracked changes predate this task. No assets, production prediction architecture, engine/toolchain or approved gameplay values changed. No files deleted; no commit/push/reset/rebase; no user Editor terminated. No overlapping PIE/network test runners.

Task73 is not fully completed: A/B/C/D delayed correction ordering, actual disconnect/reconnect, full mapping retirement/reuse across those paths and transient falling XYZ remain unfinished. These omissions are not claimed as environment blocks. Full arbitration permutations remain a separate mandatory incomplete criterion. CMB-017 IN PROGRESS; CMB-014 BLOCKED.

## Task74 final validation on final C++ state

| Check | Result | Evidence |
| --- | --- | --- |
| Editor build | PASS | cmb017-task74-verified-build.log |
| Focused A/B/C/D + native mapping |4/4 PASS,4 with warnings|cmb017-task74-verified-corrections.log; focused run preceded the final logging-only guard |
| Focused Falling XYZ |1/1 PASS with warnings|cmb017-task74-verified-falling.log |
| Full Scripts/Test.ps1 after final logging guard |100/100 PASS,49 with warnings,0 failed/notRun|cmb017-task74-verified-suite.log |
| CrowdControl in final suite |54/54 PASS|same final suite |
| Actual network Knockback in final suite |33/33 PASS|same final suite |
| Replacement/Movement/GAS/Combat regressions |PASS|same final suite |
| Cap / Collision / Free-space / Base-loss stale replay |10 /6 /45 /11 moves,0 violations each|same final suite |
| Blueprint/PIE load after suite |1/1 PASS with warnings|cmb017-task74-verified-load.log |
| git diff --check |PASS, documentation line-ending warnings only|cmb017-task74-diffcheck.log |
| git status |prior dirty tree retained, task74 logs added|cmb017-task74-status.log |

Final suite report: Saved/Automation/20261205T083628257Z-f9ae5b9182754108a069d76448f8ffd5/index.json. Separate Blueprint/PIE report: Saved/Automation/20261205T083938964Z-ffb65560138e4fd99453616a23b7bd22/index.json. The earlier full100/100 run is retained in cmb017-task74-suite.log; final guard limits NativeResponse string accumulation to enabled provenance scenarios and preserves all test counters/dispatch behavior. Required checks ran sequentially, with no overlapping PIE/network runners.

Final suite A/B/C/D mappings:31->32,33->34,35->36,37->38, all asserted via native RootMotionIDMappings. Their final old/new IDs remain2/4. D again has3 real stale moves,0 violations and0cm per-move forced horizontal displacement. Final suite Falling matches53 owner and29 remote samples: maximum aligned owner XYZ error0.000050cm and received replicated remote XYZ error0.004977cm. Raw contemporaneous owner/remote capsule separation maxima0.000050/12.503425cm reflect different native prediction/replication times; they are not reported as timestamp-aligned error or silently passed against a larger tolerance. The separately timestamp-aligned10cm assertions and final XYZ convergence pass. Actual mesh/smoothing phase samples remain in the report. This does not claim arbitrary-lag/loss visual quality or simultaneous mesh/authority coordinate equality.

Task74 affected files (all other dirty files predate this task):
- Source/VELRATH/Public/Player/VelrathCharacter.h
- Source/VELRATH/Private/Player/VelrathCharacter.cpp
- Source/VELRATH/Public/Player/VelrathCharacterMovementComponent.h
- Source/VELRATH/Private/Player/VelrathCharacterMovementComponent.cpp
- Source/VELRATH/Private/Tests/VelrathCrowdControlNetworkTest.cpp
- docs/TASKS.md
- docs/combat/CMB017_VERIFICATION.md

Added only task74 validation logs besides these edits. No architecture, gameplay values, binary assets or toolchain change. CMB-017 IN PROGRESS; CMB-014 BLOCKED. Real reconnect, full arbitration permutations and final mandatory acceptance audit remain incomplete. Delivery after authoritative replacement possession is verified; first wire receipt after old client channel destruction / dispatch after replacement possession has already replicated to owner remains NOT VERIFIED separately, with the gate's precise limits described above. No automatic closure of those limits.


## Task75 real disconnect/reconnect and closed-connection wire probe (2026-12-05)

CMB-017 remains IN PROGRESS; CMB-014 BLOCKED; TD-18 APPROVED. Gameplay values,
clock, production prediction and session/authentication contracts are unchanged.

Added three CQTests in VelrathCrowdControlNetworkTest.cpp: KnockbackRealDisconnect,
KnockbackRealReconnect and KnockbackClosedChannelWire. Each runs an actual listen
server and two client worlds with native IP connections. Editor-only dependencies
OnlineSubsystemUtils and Sockets allow the wire fixture to use the server UDP socket.

The disconnect precondition requires simultaneous active server/owner sources and a
real owner SavedMove containing the same ApplicationId. It closes the client connection,
not possession. Native control-channel close, server RemoveClientConnection, pawn
EndPlay/ASC retirement and ordinary disconnect travel are observed. Assertions require
closed old connection, absent old actor channel, invalid old owner CMC, zero retained
server RMS/clock ownership, destroyed old controller and a surviving open second client.
Server pawn/CMC/ASC references are retained only for cleanup inspection and released
before PIE teardown; the client pawn must not be pinned across native client travel.

Reconnect uses SetClientTravel to the actual bound server port from NetDriver (PIE uses
17777 here; World.URL.Port incorrectly remains7777). Native handshake/login/join creates
a new connection/controller/pawn and normal possession. Server/owner/remote must have
initialized ASC ActorInfo, zero RMS, no inherited termination identity or Dead tag; new
ASC differs from old ASC and new server clock ownership is absent. Native owner input
must move the new authority pawn at least30cm and converge on the remote within the
existing10cm tolerance. This is native network admission, not account/session restoration.
The final fixture subscribes to native GameMode PreLogin/PostLogin/Logout events,
asserting exactly one old logout and one new post-login on the server. Login completion
is evidenced by PostLogin and possession; there is no separate Login method override
or account identity continuity claim. Event hooks are removed before PIE teardown.

The wire test observes a genuine non-ack ClientMoveResponsePacked via SendRPCDel,
then retains one complete outgoing datagram via LowLevelSendDel, blocking its original
socket send. No RPC implementation or replay method is invoked manually. After cleanup
and reconnect, it requires the old client NetDriver to be invalid, the old actor channel
absent and the new client UDP endpoint port to differ. It sends the original bytes using
the original server socket SendTo and asserts the complete byte count. Subsequent owner
movement and remote convergence require no RMS resurrection. Gate delegates and retained
objects are cleaned on teardown, including assertion failure.

**Actor-channel wire result: NOT APPLICABLE for this disconnected connection.** The
original receiving endpoint has been destroyed before release; a packet addressed to
its old UDP port cannot dispatch to that destroyed channel/CMC or to the different new
endpoint. Successful socket SendTo proves submission, not receipt by a destroyed socket.
This does not prove a late packet's dispatch/rejection on a surviving connection after
pawn-only channel closure, nor arbitrary endpoint-port reuse. Those are outside the
measured closed-connection result and must not be silently represented as PASS. The
closure time is bounded by the native close log and the cleanup observation timestamp;
there is no instruction-level actor-channel destructor timestamp hook.

Final focused wire evidence: cmb017-task75-wire-final.log,1/1 PASS with warnings.
Old server/client connection IpConnection_2/0; old pawn suffix_1, CombatActorId2;
client ActorChannel_1; application B062949D42A36E6D74B249A32957EBA9;
server/local source1/2 (different local identities are expected); SavedMove/correction
0.066667. Active pre-close RMS1/clock entry1 at client world time0.850005.
Server cleanup observed at2.066829, RMS0/clock entry0. New connection IpConnection_5,
new pawn suffix_3, CombatActorId4; new owner possession/remote RMS0 at3.247488.
Full2120-bit datagram released at3.265756 after old endpoint destruction, followed by
native movement/remote convergence PASS. World times belong to their respective worlds.
Native SourceId mapping permutations beyond previous task74 are not newly audited here.

Development failures are preserved: initial filter matched no tests; a pinned client
pawn caused a world-leak crash; querying a GC-cleared old CMC caused a checked-cast
crash; retained server component references initially leaked at fixture teardown.
These were fixture defects fixed before the final wire run. An early reconnect used
the wrong port. An early wire probe used byte count as bit count; another incorrectly
reprocessed the datagram through the connectionless handler. Neither is accepted as
wire evidence. The final probe copies the full socket-level byte count and sends it
through the original UDP socket. No user Editor was terminated.


### Task75 final validation on final C++ state

- Editor build PASS: cmb017-task75-verified-build.log. One earlier link attempt overlapped
  the still-running network runner and failed because its DLL was in use; no process was
  killed. The final build ran after that runner exited.
- Focused real disconnect1/1 PASS, focused reconnect1/1 PASS, final full-datagram wire
  probe1/1 PASS (all with warnings). Wire semantic outcome is NOT APPLICABLE as above.
- Network CrowdControl39/39 PASS,39 with warnings,0 failed/notRun:
  cmb017-task75-network.log; report Saved/Automation/20261205T100928441Z-db5e49a100284f438d034fb591774aea/index.json.
  This run preceded the final native GameMode event instrumentation.
- Full Scripts/Test.ps1 on the final C++ state: **103/103 PASS**,52 with warnings,
  0 failed/notRun: cmb017-task75-suite.log;
  Saved/Automation/20261205T101229855Z-5e66af95c3874d19b89e8b03f258c7e9/index.json.
  Includes all three new tests,39 network CrowdControl tests (36 Knockback), A-D
  replacement, cap/collision/free-space stale replay, Movement/GAS/Combat and PIE regressions.
  D again observes3 actual stale moves and0 violations. No concurrent PIE/network runners.
- Separate Blueprint/PIE OnePlayerPIE after the suite:1/1 PASS with warnings,
  cmb017-task75-load.log;
  Saved/Automation/20261205T101615588Z-364e801a0a924152a5a58fd1cb8adf52/index.json.
- Final suite wire lifecycle: old server/client connections IpConnection_42/40,
  old/new CombatActorId2/4, new connection IpConnection_45, application
  D767B1AE4D6716A72E7A67AD5D67F36D, native server/local source13/14,
  SavedMove/response timestamp0.066667. Logout1.960872; cleanup2.041473;
  PreLogin3.141475; PostLogin3.158142; new possession observed3.216545;
  full2104-bit socket datagram release3.233212. Old channel absent, old client
  NetDriver invalid, new endpoint distinct, ordinary movement/remote convergence PASS.
- git diff --check PASS (line-ending normalization warnings only). Complete dirty status
  retained in cmb017-task75-status.log. Existing user changes remain intact.

Task75 changes four tracked files only: Source/VELRATH/Private/Tests/VelrathCrowdControlNetworkTest.cpp,
Source/VELRATH/VELRATH.Build.cs, docs/TASKS.md and docs/combat/CMB017_VERIFICATION.md.
Task75 logs are new untracked evidence. ARCHITECTURE.md is unchanged because no technical
contract changed. No assets, engine/toolchain or approved mechanics changed; no files
were deleted and no commit/push/reset/rebase was performed.

Remaining mandatory CMB-017 work: full arbitration permutations and final acceptance
audit. The distinct surviving-connection/pawn-only closed-channel wire case and arbitrary
endpoint reuse remain NOT VERIFIED; the closed-connection result must retain its scope.
CMB-017 IN PROGRESS; CMB-014 BLOCKED. No following task started.
