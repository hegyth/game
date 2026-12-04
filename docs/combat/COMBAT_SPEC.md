# VELRATH - Combat Specification

Status: approved initial MVP implementation baseline. The values in this document are authoritative starting values for implementation and automated tests, but they are not final or validated by playtesting. Balance changes require an explicit design decision and an update to this document.

## 1. Overview

This document is the shared technical and game-design contract for VELRATH combat. It translates `GAME_VISION.md` and `ARCHITECTURE.md` into deterministic rules for Unreal Engine 5.7.4, C++, Gameplay Ability System (GAS), and server-authoritative multiplayer.

Source alignment:

- `GAME_VISION.md` remains the authority for product direction and non-goals.
- `ARCHITECTURE.md` remains the authority for ownership, subsystem boundaries, and Character-owned ASC.
- This document supplies the initial numerical combat and Echo baseline that those documents previously left open.
- Exact archetype-specific abilities remain Pending Design Approval.

Current code has a replicated Character-owned ASC in `Mixed` replication mode, initialized on the server in `PossessedBy` and on the owning client in `OnRep_PlayerState`. `UVelrathAttributeSet` owns the four replicated attributes, and GAS-006 implements TD-22 through the shared startup Primary Data Asset and one server-applied Instant Gameplay Effect with no playable C++ fallback magnitudes.

## 2. Design Goals

- Combat is readable, deterministic, and offers clear counterplay.
- The server is authoritative for damage, resources, cooldowns, control effects, state transitions, and Echoes.
- The owning client may predict supported actions, but prediction never determines the final result.
- The same combat foundation is shared by Vanguard, Reaver, and Weaver.
- No pay-to-win power is permitted.
- MVP critical chance is `0%`; there is no random critical damage.
- Gameplay rules use GAS rather than a competing state, cooldown, resource, or effect framework.
- Initial values are tuning hypotheses to validate through playtests, not claims of final balance.

## 3. Time Model

### Simulation contract

- Target combat simulation frequency: `60 Hz`.
- One simulation tick represents `1/60` second, approximately `16.6667 ms`.
- All combat windows and durations are integer simulation ticks.
- All intervals use half-open notation `[start, end)`: the start tick is included and the end tick is excluded.
- Tick `0` is the activation tick of the action unless a section states otherwise.
- Server simulation tick indices are authoritative. Client prediction uses the same authored tick windows and is corrected by the server.

TD-01 approves a hybrid scheduler for this contract. One server-world logical combat clock is driven once per Unreal World Tick by the world's gameplay `DeltaSeconds`. It retains elapsed time in a double-precision accumulator and emits zero or more fixed `1/60`-second combat steps; an Actor/Component tick interval or Unreal timer is not treated as an exact `60 Hz` clock. Each emitted step increments one monotonic `uint64` tick before processing that tick. Step extraction preserves a normalized sub-step remainder and must pass long-run drift tests rather than depending on exact floating-point equality at a boundary.

At most eight combat steps may run in one Unreal World Tick. Any additional accumulated time remains pending for later World Ticks: the scheduler does not discard ticks, enlarge the step, or jump window boundaries after a hitch. A server that persistently cannot drain the backlog is outside competitive performance acceptance and must expose overrun telemetry; it must not silently shorten or skip Startup, Active, Recovery, Parry, Dodge, or Echo windows.

An authoritative action stores the server `StartTick` accepted by GAS, and its local action tick is `CurrentTick - StartTick`. Catch-up steps advance discrete combat state and may repeat queries against the authoritative world transform currently available, but they do not substep or rewind Character Movement or Unreal physics. GAS owns ability/effect lifecycle, Character Movement owns physical movement and correction, and montages visualize/reconcile to the combat state rather than authorizing it.

TD-02 approves a hybrid network-time mapping. The authoritative clock epoch begins at `CurrentTick = 0` when the server gameplay world's clock initializes at world begin play. Respawn retains the epoch and tick sequence; world teardown/travel creates a new epoch. `AVelrathGameState` pairs sampled authoritative ticks with `AGameStateBase::GetServerWorldTimeSeconds()` in a replicated anchor containing epoch, sequence, tick, and sampled server time. The anchor updates at `10 Hz` under normal operation and requests an immediate update at epoch creation and combat-clock overrun begin/end. No per-combat-tick RPC or property update is permitted.

Clients estimate presentation time from the newest valid pair as `AnchorTick + floor(max(0, EstimatedServerTime - AnchorServerTime) * 60)`, capped at 30 unconfirmed ticks beyond the anchor. The estimate rebases on each newer anchor and holds/falls back after the 500 ms extrapolation horizon. It is expected to correct after server hitch/backlog because authoritative `CurrentTick` is not defined as `floor(ServerWorldTime * 60)`. Replicated action/feature state carries authoritative instance, revision, start, phase/state-change, and optional end anchors; that state overrides any estimate. Client time remains presentation/prediction input only and cannot authorize any combat result.

### Determinism rules

- Authored durations are stored and compared as integer ticks, not accumulated floating-point seconds.
- Fractional per-second resource rates may accumulate with sufficient precision, but authoritative window boundaries remain integer ticks.
- A transition scheduled for tick `N` is visible to authoritative resolution for tick `N` according to the ordered resolution rules in this document.
- Wall-clock conversions are informational only; tick values are the source of truth.

## 4. Movement

### Initial parameters

| Parameter | Design value | Unreal value |
| --- | ---: | ---: |
| Walk speed | 5.2 m/s | 520 cm/s |
| Sprint speed | 6.6 m/s | 660 cm/s |
| Ground acceleration | 30 m/s^2 | 3000 cm/s^2 |
| Ground deceleration | 36 m/s^2 | 3600 cm/s^2 |
| Backward movement multiplier | 0.85 | 0.85 |
| Movement speed while attacking | 0.45 | 0.45 multiplier |
| Movement speed while blocking | 0.60 | 0.60 multiplier |
| Character collision radius | 0.38 m | 38 cm capsule radius |
| Character collision height | 1.8 m | 90 cm capsule half-height |
| Target dodge distance | 4.0 m | 400 cm |

Use `ACharacter` and `UCharacterMovementComponent` for locomotion, acceleration, deceleration, prediction, and correction. Do not introduce a custom movement protocol.

Movement restrictions are driven by authoritative/predicted combat state. TD-03 approves the following movement-speed rules:

1. In Normal/Locomotion, use Walk `520 cm/s`, or Sprint `660 cm/s` while Sprint intent is held and the current state permits Sprint.
2. During Attack or Block, Sprint is prohibited. Use the Walk base `520 cm/s` regardless of Sprint intent.
3. Apply exactly one directional multiplier: `1.0` for forward/sideways movement or `0.85` for backward movement.
4. Apply exactly one combat-state multiplier: Normal `1.0`, Attack `0.45`, or Block `0.60`. Attack and Block are mutually exclusive canonical combat states, so their multipliers never stack.
5. The server computes and clamps the final allowed speed:

```text
FinalSpeed = ServerClamp(BaseSpeed × DirectionalMultiplier × CombatMultiplier)
```

6. Entering Attack or Block suppresses Sprint speed without clearing held Sprint intent. On exit, Sprint resumes when its intent is still held and the resulting state permits Sprint; otherwise movement uses Walk.

Expected speeds for the approved inputs are:

| Combat state | Sprint intent | Base speed | Direction | Directional multiplier | Combat multiplier | Expected final speed |
| --- | --- | ---: | --- | ---: | ---: | ---: |
| Normal | Not held | Walk `520` | Forward/sideways | `1.0` | `1.0` | `520 cm/s` |
| Normal | Not held | Walk `520` | Backward | `0.85` | `1.0` | `442 cm/s` |
| Normal | Held and allowed | Sprint `660` | Forward/sideways | `1.0` | `1.0` | `660 cm/s` |
| Normal | Held and allowed | Sprint `660` | Backward | `0.85` | `1.0` | `561 cm/s` |
| Attack | Either | Walk `520` | Forward/sideways | `1.0` | `0.45` | `234 cm/s` |
| Attack | Either | Walk `520` | Backward | `0.85` | `0.45` | `198.9 cm/s` |
| Block | Either | Walk `520` | Forward/sideways | `1.0` | `0.60` | `312 cm/s` |
| Block | Either | Walk `520` | Backward | `0.85` | `0.60` | `265.2 cm/s` |

The owning client may predict these factors only from movement intent and predicted combat state available to Character Movement replay. The server remains authoritative and corrects invalid combinations through the standard Character Movement path. No additional movement mechanics are defined by this specification.

## 5. Combat State Machine

GAS gameplay tags are the canonical combat-state representation. The proposed tag names below define semantic contracts; they do not require a second state-machine framework.

| State | Gameplay Tag | Purpose and entry | Exit and allowed transitions | Authority |
| --- | --- | --- | --- | --- |
| Locomotion | `State.Combat.Locomotion` | Default living, controllable state after possession, action completion, or recovery. | May enter LightAttack, HeavyAttack, Block, Parry, Dodge, AbilityCast, or EchoCast when GAS requirements pass. Server control effects or death may override it. | Server final; client predicts normal input-driven transitions. |
| LightAttack | `State.Combat.LightAttack` | Entered by successful Light Attack ability activation. | Returns to Locomotion at tick 36; may cancel to Dodge from tick 27 or Block from tick 29; may be overridden by authoritative control or death. | Server validates activation, hits, and exit; owner may predict. |
| HeavyAttack | `State.Combat.HeavyAttack` | Entered by successful Heavy Attack ability activation. | Returns to Locomotion at tick 60; may cancel to Dodge from tick 50 or Block from tick 54; may be overridden by authoritative control or death. | Server validates activation, hits, and exit; owner may predict. |
| Block | `State.Combat.Block` | Entered by Block ability activation when requirements pass. Protection begins after the 3-tick startup. | Returns to Locomotion on release/cancel; enters GuardBreak when authoritative Stamina exhaustion triggers it; may be overridden by control or death. Direct Block-to-Parry is prohibited by APPROVED TD-11; separate completion then eligible Locomotion activation remains possible. | Server resolves protection and Stamina; owner may predict pose/startup. |
| Parry | `State.Combat.Parry` | Entered by Parry ability activation after cost/cooldown checks. | Returns to Locomotion at tick 26; no normal cancel window is approved; may be overridden by authoritative control or death. | Server determines active-window success, refund, and attacker Stagger. |
| Dodge | `State.Combat.Dodge` | Entered by Dodge ability activation after cost/cooldown checks. | Returns to Locomotion at tick 24; no additional cancel window is approved; may be overridden outside invulnerability by authoritative control or death. | Server validates cost and final movement/result; owner may predict supported movement. |
| AbilityCast | `State.Combat.AbilityCast` | Generic state for an approved non-Echo archetype ability that requires a cast window. | Ability-specific completion and interruption rules are Pending Design Approval. Death and applicable control are authoritative overrides. | Server final; prediction policy is ability-specific. |
| EchoCast | `State.Combat.EchoCast` | Entered by Echo creation ability after activation and placement requirements pass. | Character returns to Locomotion after the 18-tick cast; the Echo entity then owns Formation and Active lifecycle. Exact cast interruption rules are Pending Design Approval. | Server validates placement/spawn; owner may predict preview and cast presentation. |
| Stagger | `State.Control.Stagger` | Applied by an authoritative control Gameplay Effect, including successful Parry against the attacker. | Returns to Locomotion when the server-calculated duration ends, unless another higher-priority state applies. | Server only for final application/duration. |
| GuardBreak | `State.Control.GuardBreak` | Applied when blocking Stamina is exhausted. | Ends its owned control after 36 ticks unless Dead overrides it; Locomotion is eligible only after all other blocking controls/life states clear. | Server only. |
| Dead | `State.Life.Dead` | Entered when authoritative HP reaches the death threshold. | Cancels combat abilities and remains until GameMode begins respawn. | Server only for final transition. |
| Respawn | `State.Life.Respawn` | Represents the server-controlled replacement of the dead Character. | Ends when the new Character is spawned, possessed, initialized, and enters Locomotion. | Server only. Exact representation across old/new Character lifetime is an open technical decision. |

### Transition and cancellation rules

1. GAS activation requirements and blocked/required tags decide whether an action may start.
2. Explicit authored cancel windows decide normal action-to-action cancellation.
3. Light and Heavy attacks only gain the specified Dodge and Block cancels; no other normal cancels are implied.
4. Authoritative Dead overrides all living states and cancels active combat abilities.
5. Authoritative Stagger and GuardBreak cancel abilities that declare themselves interruptible by those control tags.
6. An ability owns its montage/task cancellation and removes its state tags during deterministic cleanup.
7. Re-initializing ASC Actor Info must not grant abilities or duplicate state.
8. Direct Block-to-Parry is prohibited by APPROVED TD-11. Input buffering and generic AbilityCast cancellation remain unapproved.

## 6. Attack System

Light and Heavy attacks are Gameplay Abilities. Their tick phases, hit windows, state tags, cancellation, montage playback, and server hit requests are controlled through GAS and standard Unreal animation integration.

### Light Attack

| Phase/property | Value |
| --- | ---: |
| Startup | `[0, 12)` |
| Active | `[12, 19)` |
| Recovery | `[19, 36)` |
| Total | 36 ticks |
| Base damage | 115 |
| Range | 240 cm |
| Half-angle | 45 degrees |
| Stamina cost | 0 |
| Dodge cancel | `[27, 36)` |
| Block cancel | `[29, 36)` |

### Heavy Attack

| Phase/property | Value |
| --- | ---: |
| Startup | `[0, 22)` |
| Active | `[22, 31)` |
| Recovery | `[31, 60)` |
| Total | 60 ticks |
| Base damage | 180 |
| Range | 300 cm |
| Half-angle | 35 degrees |
| Stamina cost | 0 |
| Dodge cancel | `[50, 60)` |
| Block cancel | `[54, 60)` |

Only the Active interval can produce new attack hit candidates. Attack movement uses the `0.45` movement multiplier. The server owns AttackInstanceId creation and authoritative hit resolution. Client prediction may start the ability and presentation but does not confirm hits or damage.

## 7. Hit Detection

### Collision concepts

- **Collision Capsule:** the Character Movement capsule (`38 cm` radius, `90 cm` half-height) used for world movement and broad actor collision. It is not automatically the final combat hurtbox.
- **Hurtbox:** server-queryable target geometry representing valid damageable space. TD-04 approves one separate upright combat capsule; skeletal segmentation is outside the MVP.
- **HitVolume:** the closed, vertically extruded sector specified by TD-04 below, tested against the full target capsule, with relative translational sweeps between consecutive Active samples.

### Authoritative process

1. The server clock assigns the existing nonzero `uint64` `ActionInstanceId` (also called `AttackInstanceId`), unique across its world epoch (TD-05).
2. During the Active interval, the server performs the approved trace/sweep against authoritative world state.
3. Candidate targets must be valid and alive, and their hurtbox must intersect the TD-04 volume. Range and angle constrain the volume, not the target center.
4. Direction is the authoritative Character yaw captured at entry to Active (TD-04). Capsule/sector intersection decides acceptance; a center-only angular test is insufficient.
5. The server keeps a per-attack set of targets already resolved. A target can be resolved at most once for one `AttackInstanceId`, even if multiple sweeps or hurtboxes find it.
6. Client-local hit detection may drive provisional cosmetics but is never the source of truth.

### TD-04 approved geometry and sampling contract

Status: **APPROVED** for the first PvP prototype; documentation only. CMB-006 implements representation, geometry helpers and debug visualization; CMB-007 owns attack identity/deduplication; CMB-008 owns live candidate queries. No hit detection, damage or rewind is implemented by this decision.

#### Requirement audit and choice

Previously approved: movement capsule radius/half-height `38/90 cm`; Light `240 cm`, `45 degrees`, Active `[12,19)`; Heavy `300 cm`, `35 degrees`, Active `[22,31)`; 60 Hz integer Combat Clock; server authority; one resolution per attack/target. Previously open: combat dimensions/offset, vertical extent, range reference, boundary semantics, direction sampling, temporal coverage and collision filtering. The following choices resolve those gaps without changing attack balance tables.

| Hurtbox option | Accuracy | CPU | Network stability / animation | Maintenance / future lag compensation | MVP cost |
| --- | --- | --- | --- | --- | --- |
| A. Movement capsule | Coarse body coverage; couples combat to navigation changes. | Lowest; reuse one shape. | Stable root transform; no pose dependency. | Simple history, but movement tuning changes hit geometry. | Lowest. |
| B. Separate combat capsule (chosen) | Same initial coverage, independently tunable later. | One extra query-only component; one analytic shape per target. | Stable server root transform; independent of mesh pose and animation tick policy. | Small center/radius/half-height history; clear collision ownership. | Low. |
| C. Bone-attached volumes | Better limb silhouette if poses agree. | Multiple transforms/shapes and server pose evaluation. | Depends on pose timing; more history and reconciliation data. | Skeleton/content coupling and per-bone historical poses. | High; defer until evidence requires it. |

B fits Character composition and GAS ownership. Start at the known movement envelope rather than inventing a smaller damageable body before playtesting: combat radius `38 cm`, half-height `90 cm`, local offset `(0,0,0)`, upright world Z, unit Character scale. Half-height includes hemispheres; axis endpoints are center +/- `52 cm` Z. No bone/socket attachment. Separate dimensions prevent future movement tuning silently changing combat. Invalid/nonfinite dimensions, half-height below radius, nonunit scale or tilted combat capsule fail validation; future size variants must supply valid explicit dimensions, not silently scale these defaults.

| HitVolume option | Boundary accuracy | Cost / repeatability with identical server inputs | Debug / clock / history |
| --- | --- | --- | --- |
| A. Center distance + angle | Misses intersecting capsule edges; cannot describe vertical contact. | Cheapest arithmetic, repeatable. | Easy to draw and tick; center history only is insufficient for full bodies. |
| B. Extruded geometric sector + capsule (chosen) | Defines curved, side and vertical boundaries including rounded capsule caps. | Small convex distance problem per broadphase candidate; repeatable with fixed inputs/tolerance, no cross-platform bitwise guarantee. | Draw exact volume and sweep endpoints; pure sample data fits clock and future history. |
| C. Sphere/capsule sweeps along an arc | Approximation depends on spacing/radius; holes or excess coverage at edges. | Several scene queries per attack; query ordering and physics tolerances need filtering. | Drawable, but requires extra arc subdivision and historical reconstruction. |

B avoids weapon physics and montage sockets. The entire sector is available at each Active sample, rather than a blade traveling along a visual arc. Fixed heading during Active makes inter-sample coverage a translational convex sweep; tracking yaw would require a rotational sweep and extra tuning. Heading is captured at Active entry, allowing startup turning. This is a new MVP attack-direction rule, not a Character rotation lock: movement and visual facing continue normally. Revisit only through a design change after playtesting.

#### Exact spatial contract

Use centimeters and authoritative world-space centers. Convert target geometry into an attack frame with origin at the attacker's combat capsule center, +X at captured yaw, +Y horizontal right, +Z world up. Pitch, roll, camera aim, mesh transform and montage do not participate. Capture horizontal forward from server Character yaw at the first Active tick; retain it until that action ends.

The attack volume is `V = S(R,a) x [-90,90]`, with no forward or vertical offset. `S` is the closed disk sector `x*x+y*y <= R*R` and `x >= 0`, `abs(y) <= x*tan(a)`. Light uses `R=240, a=45 degrees`; Heavy uses `R=300, a=35 degrees`. The sector vertex is included. Range measures from attacker center to the sector's outer arc, not from either capsule surface. Half-angle measures from captured forward to either radial edge. Height is `180 cm` for both attacks, centered on the current attacker center; no ground projection.

A target is a capsule: vertical axis segment `L` of half-length `h-r`, dilated by a radius-`r` sphere. Accept geometry iff `distance(L,V) <= r + epsilon`, with one linear numerical tolerance `epsilon=0.01 cm`. Tangency is accepted at arc, side, top/bottom and combined corners; points beyond that tolerance are rejected. Use double-precision geometry calculations and squared distances consistently. Do not separately inflate range and angle or combine independent XY/Z overlap tests: those produce false corner contacts. Equivalently minimize point-to-sector squared distance plus point-to-height-interval squared distance over the axis segment. For an upright capsule this separates into `distance(centerXY,S)^2 + distance(axisZInterval,[-90,90])^2 <= (r+epsilon)^2`.

Thus a level default target directly forward may have its center at `R+38 cm` and touch the arc. A center just outside the half-angle can still intersect a radial edge. HIT-01/02 refer to the nearest intersecting hurtbox space, not a hard center cutoff. Enlarging target radius never enlarges the authored sector itself. Larger test capsules use the same equation. Vertical rejection uses rounded caps, including simultaneous horizontal/vertical separation.

#### Temporal sampling and moving geometry

1. Evaluate exactly local ticks Light `12,13,14,15,16,17,18` and Heavy `22..30`. First Active tick performs an instantaneous test and seeds previous centers; never bridge Startup into Active. No evaluation at local `19` or `31`, or after cancel/interruption/end. Clear cached samples on end, destruction or epoch change.
2. On each later consecutive Active tick, also test the interval from the preceding Active sample to the current sample. Use the same frozen heading and dimensions and linearly interpolate relative center `q(u) = targetCenter(u)-attackerCenter(u)`, `u in [0,1]`. Both endpoint centers come from authoritative samples, not client-reported hits or animation. A hit exists iff the minimum distance between the swept target axis and `V` is at most `r+epsilon`. The swept axis is the convex hull of its previous/current endpoint segments (a parallelogram, possibly degenerate); use a convex distance/intersection helper, not a handful of point samples. Broadphase must cover this entire path, including a target outside the sector at both endpoints.
3. This closes translational gaps between consecutive Active samples without arbitrarily inflating the sector. The final tested endpoint is tick `18`/`30`; no extrapolated sweep to the excluded Active end, and no sub-tick guarantee beyond that endpoint. A newly observed/spawned target has an instantaneous test only until two consecutive valid samples exist. Keep previous centers for all eligible targets, not only those overlapping at an endpoint. Teleport/respawn/shape change invalidates that target's previous sample; attacker teleport invalidates the action's previous centers. No sweep through teleport paths.
4. Capture one immutable set of authoritative transforms at each clock callback before evaluating attack candidates. Catch-up callbacks may see identical transforms: do not infer missing movement, resimulate physics or label these samples historical 60 Hz movement. Linear interpolation is a defined geometry approximation between observed samples, not knowledge of the actual movement trajectory during a hitch. Clock backlog rules remain unchanged.
5. All intersecting eligible targets are returned; there is no nearest-target cap or first-overlap early exit. Ignore attacker and its owned query components. Alive/target eligibility belongs to the authoritative integration. Return geometry candidates only; CMB-007 deduplicates by existing action identity plus target pawn lifetime, and CMB-008 forwards accepted candidates. Container/physics overlap ordering must not decide winners; same-tick hit resolution remains TD-05/CMB-009.
6. Montage play rate, missing montage, notifies, sockets, render FPS and client collision callbacks never authorize a query. Client presentation may predict a swing/trail or provisional contact cue, subject to reconciliation; it cannot confirm damage, defense success, death or resource changes. Current Light/Heavy remain ServerOnly abilities.

#### Collision, ownership and future history

| Role | Collision Enabled / Object Type | Responses and interaction |
| --- | --- | --- |
| Movement capsule | Existing QueryAndPhysics / Pawn | Preserve existing Pawn/world blocking and movement responses; never use its overlap as hit confirmation. |
| Combat capsule | QueryOnly / Pawn | Ignore all channels; GenerateOverlapEvents false; no physical blocking of Characters or world. Registered explicit combat components are authoritative geometry inputs. |
| HitVolume | Analytic query, no physical component / no Object Type | Enumerate registered combat capsules or conservative bounds including previous/current positions; filter self and noncombat Pawn components, then run exact geometry. Object-type overlap may be a broadphase only; ignore-all trace responses must not be used as a trace-hit filter. |
| World geometry | Existing profiles / WorldStatic or WorldDynamic | Preserve movement blocking. World shapes are never damageable capsule candidates. |

No new collision channel or Config change is required. The MVP sector does not stop at world occluders: geometry alone can select a target through a thin wall within reach. This explicit prototype limitation avoids silently inventing a weapon/line-of-sight rule; wall rejection requires a separate design change before claiming production-ready melee.

Planned `UVelrathCombatQueryComponent` on Character owns server-only sampling/query coordination, previous-sample records and PIE debug output; it consumes the existing clock and GAS action context, not a new timer or ability system. It exposes pure geometry helpers under Combat. GAS owns activation, phase and cancellation; the clock owns ticks only. Query integration in CMB-008 must not depend on delegate subscription order for Active entry: derive eligibility from action StartTick/windows and initialize heading on its first eligible tick. CMB-006 creates representation/helpers only.

One shared combat geometry definition owns capsule dimensions/offset and attack height; each Light/Heavy ability definition owns its range/half-angle once. Snapshot validated definitions into action context; do not duplicate values in startup data, Blueprint and query component. CMB-006 chooses concrete C++ schema within these ownership rules; no asset is authored here.

Keep sample inputs as plain values: clock epoch/tick, actual sample world time, pawn lifetime identity, center, upright axis, radius/half-height, discontinuity marker and geometry revision. Action context adds existing action instance ID/StartTick, first-Active heading, range, half-angle, height and definition revision. These define future historical reconstruction inputs; storing a rewind buffer, accepting client timestamps, retention length and latency validation remain NET-007/TD-20. Do not add a second attack-ID allocator.

#### Server debug draw contract

Future CMB-006 PIE visualization is authority-only, default off, controlled by a development toggle, compiled out or disabled in Shipping. Draw cyan target capsules/axes; both sector height planes, outer arcs and radial edges; a forward arrow; previous/current centers and swept axes; green accepted and red rejected candidates. Label clock epoch/tick, action ID, sample interval, range/angle and geometric distance result. Use short lifetime/explicit cleanup; never replicate debug primitives or use draw output as query input. Listen-server viewport shows server results; client views require a separate future diagnostic facility. Drawing on/off must produce identical candidate values. This task specifies but does not implement the toggle or draw.

#### CMB-006 planned verification (not implemented)

| Case | Expected check |
| --- | --- |
| Range inside/outside/boundary | Both attacks: level forward center at `R+r`, `R+r+0.005`, `R+r+0.02 cm` accepts, accepts, rejects; also test well inside/outside. |
| Angle inside/outside/boundary | Point-sized oracle on radial edge and capsule tangent to edge; offset outward by more than `epsilon` rejects when other constraints pass. Include arc/side corner cases. |
| Forward/side/back | Forward intersects; far sideways/back rejects; a capsule covering the vertex may intersect even with its center behind. |
| Target sizes | Test valid `(r,h)` pairs `(20,60)`, `(38,90)`, `(60,120)`; invalid dimensions/scale fail validation. |
| Height | Default target centered forward inside sector: center Z difference `180 cm` is tangent; `180.02` rejects. Combined XY/Z corner tests reject independent-overlap false positives. |
| Multiple/self | Return every distinct geometric target; exclude owner and duplicate movement/mesh components. Resolution dedup is tested later in CMB-007. |
| Movement/gaps | Stationary attacker, stationary target, both moving and crossing with both endpoints outside; swept-axis result matches an independent geometry oracle. Teleports do not bridge. |
| Active boundaries | First sample has no Startup sweep; last is `18`/`30`; no `19`/`31` query, cancellation clears history. Repeated-transform catch-up stays valid. |
| Direction/coordinates | Startup turn affects captured heading; Active turn does not; translation moves origin; rotated/translated world fixtures produce equivalent results. |
| Authority/montage | Client query entry rejected; no montage and changed montage rate give identical geometry; debug on/off gives identical values. |
| Profiles | Movement unchanged; combat QueryOnly/Pawn, ignore-all, no events/blocking; self/noncombat components rejected without new channels. |
| Repeatability/history input | Identical sample records yield identical candidate sets; changed epoch/pawn/discontinuity cannot reuse stale records. |

CMB-006 should validate pure helpers and representation plus server debug draw in PIE. Live sampling, Active-window integration and server/owner/remote security scenarios in this plan are acceptance obligations for CMB-008 after CMB-007, not a reason to implement those tasks inside CMB-006. Use Scripts/Build.ps1 and Scripts/Test.ps1 after implementation; real multiple game instances are required for multiplayer claims. None of these tests has been added or run by TD-04.

### Same-tick resolution

Status: **APPROVED** (2026-12-03), documentation only. CMB-009 implements this contract; CMB-010 calculates damage; CMB-011 applies damage, Health and death. No defense ability or new balance rule is approved here.

#### Identity and ordering

The existing server-world Combat Clock subsystem owns a separate monotonic `uint64` CombatActorId allocator and a weak Actor registry. The server registers each combat Character once during its authoritative BeginPlay, before combat activation/query eligibility; registration before clock epoch creation is deferred in registration-event order until that epoch is ready. Allocation follows authoritative spawn/registration events, never a lazy query-time Actor/container enumeration. Registration is idempotent for the same live pawn. Zero is invalid; IDs start at one, never wrap and are never reused within an epoch. Exhaustion fails registration closed with a diagnostic. An unregistered pawn cannot attack or enter a batch as a target.

CombatActorId identifies a pawn lifetime, not a player/account/controller. Repossession of the same pawn retains it. Respawn/replacement and a new pawn after reconnect receive fresh IDs; reconnect to a surviving pawn retains that pawn's ID. EndPlay/destruction unregisters its weak mapping and invalidates pending live references without returning the number to a free list. World teardown clears registry, samples and batches; a new clock epoch may restart counters. The complete identity is `(ClockEpoch, CombatActorId)`; batches from different epochs never mix. This allocator/registry belongs to the existing clock subsystem, with a Character registration hook; no new component, module or clock is needed.

CombatActorId is server-only for CMB-009. Clients do not sort authoritative hits, so no additional replication or hit-confirmation RPC is needed. Normal Actor/GAS replication remains responsible for observations. Server logs/test fixtures record these IDs; future replicated result presentation, if needed, must carry the identity in its own approved payload. UObject pointers, weak-object indices/serials, Actor names, NetGUID allocation and container order are not sorting keys. CMB-007's existing weak Actor identity remains the lifetime-safe dedup membership key; it is not replaced by a second dedup set.

Reuse the actual existing `ActionInstanceId`: nonzero `uint64`, monotonically allocated by the server clock across the world epoch, with fail-closed exhaustion. `AttackInstanceId` is the same identifier, not a second counter. Earlier TD-02 descriptions of a per-Actor `uint32` represent the original minimum proposal; this contract records the implemented, stronger world-epoch `uint64` uniqueness and supersedes those width/allocation descriptions without changing runtime code.

Within one epoch, sort lexicographically ascending by the complete numeric key:

`(CombatTick:uint64, AttackerCombatId:uint64, ActionInstanceId:uint64, TargetCombatId:uint64)`.

No additional tie-breaker is needed for current Light/Heavy: actor IDs distinguish pawn lifetimes, an action ID distinguishes activations, and CMB-007 admits at most one contact per action/target across the entire action. Equal keys are duplicate representations of the same contact and must collapse before output, never preserve an arbitrary first component/iteration winner. Current geometry produces one canonical capsule result per target; diagnostic payload must also be canonical, not selected from a container's first entry. Multiple hurtboxes cannot produce additional results. Future multi-hit or segmented geometry needs a separately approved identity contract.

Thus any two distinct admitted results differ in at least one key field, giving a strict total order. Epoch is a batch namespace, not a randomly ordered GUID tie-breaker. Deterministic replay means identical authoritative registration/spawn and activation events, assigned IDs, ticks, transforms, discontinuities and defensive inputs. Fixtures record/reproduce those inputs and shuffle enumeration/submission order. Independent live sessions with different spawn/input arrival order are different inputs; this is not cross-platform deterministic physics or network-arrival determinism.

#### One combat tick: barriers on the existing clock

Each emitted authoritative tick `N` completes the following stages before `N+1` begins. Run on the server game thread; no asynchronous batch may spill into the next tick.

1. **Phases.** Freeze the participating action set and update all its GAS-owned local ticks/phases and authored end/cancel/interrupt gates for `N`. Traverse participating actions by `(AttackerCombatId, ActionInstanceId)` so phase-hook side effects cannot depend on delegate/container order. Complete pre-batch lifecycle changes before capture. The membership cutoff is the start of this tick's processing; reentrant activation/registration requests after that cutoff become eligible at the next emitted tick, retaining their actual StartTick and normal local-tick calculation. Never add a new action to a partially processed batch. No hit-dependent effects are applied here.
2. **Snapshot.** After the approved pre-snapshot upkeep barrier below, capture one immutable per-tick view of all eligible combat pawns and actions after phase transitions: IDs, weak lifetime references, alive/retirement eligibility, action identity/phase, authoritative hurtbox transforms/dimensions/discontinuities, and GAS defensive state needed by implemented rules. Future defense integrations capture relevant tags, action windows, facing and resource inputs here; absent/unimplemented defenses provide no invented behavior. Health/liveness eligibility is the pre-hit value. Capture all pawns once so every attack sees identical geometry and defensive inputs for `N`.
3. **Candidates.** Gather all Active attack candidates from that view, including every eligible target needed for continuous relative sampling. Keep TD-04 heading capture, full-capsule sector geometry, per-action history and discontinuity guards. Do not query clients or apply combat consequences during collection.
4. **Geometry and deduplication.** Validate exact Active eligibility and geometry from captured data, then reserve each valid action/target through the existing CMB-007 registration path once. Duplicate representations and later Active contacts produce no further resolution. A geometrically confirmed contact consumes the reservation even if a future defense rejects its damage; an attack cannot retry the same target after its defense ends. No reservation is made for invalid geometry.
5. **Snapshot resolution.** Evaluate each unique contact exclusively against the same captured defensive state, recording an outcome without mutating GAS, resources, Health or other candidates. Preserve the existing priority Invulnerability, Parry, Block, other mitigation, normal hit as future rules become implemented. This does not resolve open defense/resource decisions or implement those systems.
6. **Sort.** Sort the resulting records by the full key above. Sort rejection diagnostics by that key as well, rather than logging enumeration order as authoritative order.
7. **Seal.** Publish one immutable ordered result batch for `(Epoch,N)`, at most once. Records copy key, action type/authored attack inputs, outcome, snapshot inputs/context needed by future damage and weak lifetime references. They do not retain mutable ability state or require an active ability to reconstruct the accepted contact. CMB-009 does not apply damage/effects, mutate Health or enter Dead. Empty batches are valid. Reject late/stale submissions to a sealed tick; never reopen it or move its contacts to a different tick.

Future CMB-010/011 consumers calculate every accepted result from the sealed batch before hit-caused cancellation/death can suppress another result in that batch. Ordered effect application must not re-test the attacker's live ability/alive state and erase a saved trade. Finalize hit-caused death/control cleanup after all of that tick's applicable results have been consumed, before the next tick's snapshot. Future systems with stateful resource interactions must explicitly integrate with these stages under their own approved rules; TD-05 does not decide insufficient Block Stamina or Parry cardinality/refund policies.

CMB-008 currently interleaves phase update, per-ability transform capture, query and registration in each ability's clock callback. CMB-009 must minimally split phase advancement from query submission and add shared capture/resolve/seal barriers driven by the existing clock, rather than relying on multicast delegate invocation order. GAS still owns activation, tags, EndAbility and reservation cleanup; the clock coordinates stages only. Reuse geometry helpers, query component, history and existing per-action deduplication. Preserve Light `[12,19)`, Heavy `[22,31)` and every existing cancel/timing boundary. No timer, animation authority, movement protocol or client combat RPC is introduced.

#### Approved resource integration (TD-06/07; CMB-016 then CMB-013)

The complete authoritative ordering is: expire due control / lifecycle -> phases, release/cancel and accepted action spending -> Active Block upkeep -> shared defensive snapshot -> candidates / geometry / dedup / hit resolution / sorting / sealing -> freeze all damage and resource results -> apply all damage and resource spending -> finalize Dead, then surviving GuardBreak -> eligible regeneration -> external observers.

Accepted input cannot interleave with snapshot/application; retain the existing action membership cutoff. Pre-snapshot upkeep exhaustion removes Block protection for N. Post-batch regeneration cannot rescue a failed activation or revise N's snapshot. Sealed results never re-read live Stamina/ability state to revise defense or cost. Apply resource transactions once with pawn-lifetime/epoch/tick replay protection established before callbacks. Finish every stage for N before N+1, including catch-up. CMB-016 owns shared precision, spending notifications, delay, regeneration and lifecycle integration; CMB-013 owns Block upkeep, hit aggregation, exhaustion and GuardBreak. Neither task's scope or acceptance criteria changes.

#### Boundary behavior

| Case | Required behavior |
| --- | --- |
| Light vs Light; Light vs Heavy | If both are Active and geometry-valid at `N`, resolve both against the same snapshot. Attack type gives no extra priority. |
| Several attacks against one target | Keep one unique result for each action/target. Earlier sorted results cannot alter this tick's defensive snapshot. |
| One action against several targets | Keep all eligible targets, ordered by TargetCombatId within the action; no target cap. |
| Mutual potentially lethal hits | Keep both accepted records regardless of hypothetical lethality. Future damage/Health systems consume both; sorting cannot grant first-hit survival. No damage/death is implemented by TD-05/CMB-009. |
| Cancel/interrupt/death | A lifecycle change completed before snapshot excludes the ended action/dead target. Hit-caused changes during future consumption cannot remove already sealed records and affect later ticks. EndAbility still clears action history/reservations; the sealed copied record survives it. |
| Destroy/respawn | Before snapshot, exclude destroying/unregistered pawns. A sealed record remains immutable for diagnostics; consumers skip an unavailable destination with an explicit unavailable outcome, never retarget a replacement. A vanished source must not invalidate other live targets' accepted results; future GAS effect context must retain sufficient source inputs. Respawn gets a new ID and fresh ASC/action state. |
| Repeated contact | Existing action/target reservation rejects it, including later Active ticks. New activation or new target pawn lifetime is independent. |
| Catch-up | Finish capture, resolution, seal and any future consumption for `N` before `N+1`. No pooling across ticks. Preserve eight-step limit/backlog and contiguous indices. Repeated world transforms are samples, not reconstructed historical movement. |
| Replay | Identical recorded inputs/ID assignment produce identical ordered keys and outcomes despite shuffled Actor/candidate containers or memory addresses. Different event histories are not asserted equivalent. |

CMB-009 acceptance must exercise HIT-05 and HIT-06 with seeded shuffled submissions and explicit ordered logs, both attack types, multiple targets/attackers, duplicate contacts, cancellation/lifetime cutoffs, stale submissions and multi-tick catch-up. Assert sealed mutual records survive a simulated downstream terminal outcome without implementing damage or calling OnRep manually. Real network checks are required for new networking claims; documentation approval adds no runtime/test pass claim.

## 8. Damage Calculation

### Base values

| Parameter | Value |
| --- | ---: |
| Maximum HP | 1000 |
| Light base damage | 115 |
| Heavy base damage | 180 |
| Block damage reduction | 70% |
| Parry damage | 0 |
| Critical chance | 0% |

### Formula

```text
Damage = RoundHalfUp(
    BaseDamage
    x AttackModifier
    x DefenseModifier
    x StateModifier
    x GuardModifier)
```

For the MVP:

- `AttackModifier = 1.0`.
- `DefenseModifier = 1.0`.
- `StateModifier = 1.0`.
- `GuardModifier = 0.30` for a successful Block.
- `GuardModifier = 1.0` without Block.
- A successful Parry cancels damage before the normal formula is applied.

Expected examples:

| Case | Result |
| --- | ---: |
| Light, unguarded | 115 |
| Heavy, unguarded | 180 |
| Light, successful Block | 35 |
| Heavy, successful Block | 54 |
| Successful Parry | 0 |

The server performs the formula and `RoundHalfUp`. Damage is applied through a server-created GAS Gameplay Effect Spec with authoritative effect context. Client-provided final damage values are ignored. HP is clamped to its approved range; reaching the death threshold produces the authoritative Dead transition.

## 9. Attributes and Resources

### Initial shared attributes

All three MVP archetypes begin with:

- Health/Maximum Health: `1000/1000`.
- Stamina/Maximum Stamina: `100/100`.

`UVelrathAttributeSet` owns the replicated current and maximum values. Under TD-22, one Instant Gameplay Effect is the sole runtime implementation source for all four starting magnitudes. The shared startup Data Asset references that effect without repeating the numbers. The server applies it once to each new Character after Actor Info initialization, maxima before current values; clients only observe replication. Repossession of the same Character never reapplies it, while respawn initializes the new Character/ASC/AttributeSet once.

### Stamina rules

| Rule | Value |
| --- | ---: |
| Maximum | 100 |
| Regeneration | 18 per second (`0.3` per 60 Hz tick) |
| Regeneration delay after spending | 45 ticks |
| Dodge cost | 28 |
| Parry initial cost | 18 |
| Successful Parry refund | 12 |
| Successful Parry net cost | 6 |
| Block upkeep | 12 per second (`0.2` per 60 Hz tick) |
| Block-hit cost | 20% of incoming base damage |

TD-06/TD-07 and the shared CMB-016 boundary contract are **APPROVED** (2026-12-03). CMB-016 implements shared regeneration/spending hooks; Block-specific upkeep, hit costs and exhaustion remain future CMB-013. See [CMB016_VERIFICATION.md](CMB016_VERIFICATION.md).

The last positive actual debit in tick N sets LastSpendTick=N, including partial drains and upkeep. Zero-cost/rejected requests do not refresh it; regeneration/refunds do not refresh it. No regeneration occurs in N..N+44; the first eligible recovery is N+45, provided no positive spending occurs in that tick. Spending always suppresses same-tick regeneration. Regenerate only live initialized pawns after batch finalization; no additional state-wide ban is imposed for Startup, Blocking or GuardBreak.

Use deterministic integer tenths of Stamina: maximum 1000 units, upkeep -2 units/tick, regeneration +3 units/tick, Light/Heavy Block costs 230/360 units. Sixty eligible regeneration ticks restore exactly 18 Stamina; sixty Active upkeep ticks consume exactly 12. Never round 0.2/0.3 to whole Stamina per tick or rebuild exact accounting from replicated float roundoff. Clamp in exact units and discard excess at maximum. GAS remains the canonical attribute/effect interface, with server Instant GE deltas and coherent exact backing accounting, not an independently writable resource. Validate representability at authoritative boundaries; unsupported writes must be detected and future magnitudes outside tenths require an explicit extension.

Cancel and death do not refund spending. Same-pawn repossession preserves resource/delay state. Respawn/replacement creates a fresh resource lifecycle initialized once through TD-22; old remainder, delay and control deadlines must not transfer. Retired/unavailable destinations are skipped explicitly, never redirected to replacement pawns.

Parry ordering is mandatory:

1. Commit and spend `18` Stamina at authoritative activation.
2. If the server confirms success during `[2, 8)`, apply a `12` Stamina refund.
3. A success therefore costs `6` net; a failure costs the original `18`.

This can be represented by an activation cost Gameplay Effect and a server-only success refund Gameplay Effect. `UVelrathAttributeSet` can represent the resource changes; the ability/effects that execute this sequence remain future combat tasks.

TD-07: each successful Block contact costs `RoundHalfUp(BaseDamage * 0.20)`, rounded once from incoming base damage, never reduced HP damage. Light costs 23 Stamina and Heavy 36. For nonnegative integer B, use exact widened/checked arithmetic equivalent to floor((B+2)/5); rational inputs round the exact rational result (117.5 -> 23.5 -> 24). This does not approve fractional damage content or TD-08 control rounding. TD-06 aggregation/exhaustion follows section 10.

## 10. Defensive Mechanics

### Ordered defensive resolution

For each authoritative hit candidate, resolve exactly in this order:

1. Invulnerability.
2. Parry.
3. Block.
4. Other approved mitigation.
5. Normal damage.

Once a higher-priority stage fully rejects the hit, lower stages do not apply.

### Block

| Property | Value |
| --- | ---: |
| Startup | 3 ticks (`[0, 3)`) |
| Defensive sector | 120 degrees total |
| Damage reduction | 70% |
| GuardBreak on Stamina exhaustion | 36 ticks |
| Upkeep | 12 Stamina/sec |
| Hit cost | 20% incoming base damage |

After startup, the attacker must be inside the defender's forward 120-degree sector for Block to succeed. This is inclusive +/-60 degrees in the horizontal plane, following the defender's current actor yaw captured in the shared combat-tick snapshot, rather than a yaw frozen at activation. Coincident horizontal centers have no incoming direction and do not qualify. CMB-012 completed basic protection for sufficient-Stamina cases without spending. The approved TD-06/07 resource contract below is implemented by future CMB-013, after CMB-016; this does not change CMB-012 acceptance. Direct Block-to-Parry is prohibited by APPROVED TD-11; the basic Block scope is unchanged. The server evaluates direction and Stamina under the following approved TD-06 contract.

- Activation requires Stamina > 0, with no entry cost. Charge upkeep only in sustained Active Blocking, first at local tick 3, after phase/release/cancel processing and before snapshot. No startup or already-ended tick charge. Spend at most the available remainder. Upkeep exhaustion (including equality) ends Block and applies GuardBreak before capture; Block provides no protection in that snapshot. Active Block already at zero also exhausts before capture.
- Let S be Stamina in the shared post-upkeep defensive snapshot. If S > 0, every otherwise valid Block contact keeps 70% mitigation, even if its cost exceeds S. S=0 gives no Block protection. Geometry/readiness and higher-priority defenses still apply.
- Let C be the exact sum of rounded costs of unique successful Block contacts. Seal per-contact defense/cost and a per-target resource outcome from that snapshot. Spend min(S,C) once, leaving max(0,S-C). C>0 and C>=S exhausts, including equality. No sequential affordability checks or attacker-order allocation; rear hits and higher-priority defense rejections add no Block cost. For S=30 and Light+Heavy, both remain blocked (35/54 damage), C=59, actual spend=30 and one exhaustion occurs, regardless of enumeration order.
- Hit exhaustion is pending until all sealed damage/resource results have been applied. Preserve outgoing trades and recorded costs even for lethal batches; finalize Dead first, then GuardBreak only for survivors. Cancellation after sealing cannot erase saved damage/cost. Resource callbacks cannot run terminal cleanup mid-batch.
- Hit exhaustion in N installs control at the end of N, before observers/new activations, with 36 full affected ticks [N+1,N+37), expiry N+37. Upkeep exhaustion in N affects [N,N+36), expiry N+36. Remove the owned GAS control effect before phases/activation and snapshot at expiry; use combat ticks, never wall-time duration. No input gap exists after hit finalization; no duplicate entry/refresh from the same batch. This sets no new stacking/DR/control-budget policy.
- After GuardBreak, continued holding Q must not automatically reactivate Block: a fresh press is required.

### Parry

| Phase/property | Value |
| --- | ---: |
| Startup | `[0, 2)` |
| Active | `[2, 8)` |
| Recovery | `[8, 26)` |
| Total | 26 ticks |
| Initial cost | 18 Stamina |
| Success refund | 12 Stamina |
| Success damage received | 0 |
| Attacker Stagger on success | 18 ticks |
| Cooldown | 36 ticks from activation |

The server determines whether the incoming attack intersects the Active interval. A successful Parry prevents normal damage, refunds Stamina, and applies authoritative Stagger to the attacker. TD-10 is APPROVED (2026-12-03): a 120-degree horizontal sector, inclusive +/-60 degrees, uses current server-authoritative defender yaw and the horizontal defender-to-attacker center vector from the same defensive snapshot. Direction is independent of animation, client camera and prediction. Reuse existing Block numerical rules: finite inputs, horizontal squared offset > UE_SMALL_NUMBER, normalized dot >= 0.5 - 1e-9. Exact +/-60 qualifies; clearly outside the tolerance and rear fail; coincident/near-degenerate centers fail. This explicitly approves the sector rather than inheriting Block approval. HitVolume/Hurtbox and deterministic batch stay unchanged.

### TD-11 approved Block-to-Parry contract (2026-12-03)

Variant A is APPROVED by explicit user instruction. Parry requests during Block Startup or sustained Active Blocking are rejected without ending Block, spending Parry Stamina or starting Parry cooldown. After a separate Block completion/release, a fresh Parry activation may enter from canonical Locomotion if all ordinary GAS cost, cooldown, action, GuardBreak, Stagger, Dead and Respawn restrictions pass. No direct action cancel, input buffer or extra release delay is introduced.

Release and a subsequent Parry activation may both be accepted before the same defensive snapshot. Existing input/phase processing does not guarantee a full vulnerable combat tick between them. The snapshot captures the resulting action/readiness, never overlapping retained Block protection and Parry startup. A mandatory intervening tick would require a separate decision. Existing sealed Block costs and GuardBreak outcomes cannot be undone by release or a later activation.

### Parry contacts, refund and lifecycle contract (2026-12-03)

All unique valid contacts throughout Active [2,8) may succeed, including multiple attackers in one tick and new attacks in later Active ticks. Success does not consume, shorten or extend Active, skip Recovery or restart cooldown. CMB-007 still reserves each attack instance/target pawn lifetime once across its entire attack, not once per tick or per Parry; multiple Hurtboxes, repeated queries and replay cannot duplicate a result. TD-05 ordering and sealed outgoing trades remain binding.

Commit full 18 Stamina (180 exact tenths) once; less than 18 rejects, exactly 18 is sufficient. Zero after prepaid activation neither removes protection nor causes GuardBreak; Block exhaustion is separate. The first sealed success triggers at most one 12-Stamina (120-tenths) refund per Parry activation; every later success has no further refund. Mark consumption before callbacks and retain it across replay/ability cleanup until sealed transactions are consumed. Use CMB-016 exact accounting, maximum clamp and original pawn destination. Refund is not spending and does not refresh LastSpendTick; the activation debit does. Net 6 describes this activation's 18 debit/12 credit without intervening resource changes or clamp loss; it is not a promise about total attribute difference in a concurrent batch. Cancellation/failure itself grants no refund.

With authoritative start A: Startup [A,A+2), Active [A+2,A+8), Recovery [A+8,A+26); natural end at A+26. Cooldown [A,A+36) survives success, normal completion and interruption. A+35 rejects; A+36 permits a fresh activation only if ordinary state/resource checks pass. No normal cancel window, success cancel, release cancel, held-input retry or buffering is added. Direct Block-to-Parry remains prohibited by TD-11; completed release then eligible fresh activation has no extra delay. GAS owns tags, effects and cancellation; combat ticks own final readiness/cooldown expiry, not a wall-time timer.

Lifecycle recommendation for implementation: opt into Stagger/GuardBreak interruption; death/retirement end active abilities. Pre-snapshot termination removes readiness; post-seal cancellation never rewrites saved results. Consume sealed consequences before death/control finalization, Dead first; never redirect old results to replacement. Same-pawn reinitialization retains committed cooldown/history; retirement cleans owned handles/tasks/timing and replacement starts an independent lifecycle. Current Stagger admission/lifecycle boundaries are recorded in readiness; remaining generic effect choices are explicitly separated from them.

### Remaining Parry gates

TD-08/10 and the contact/refund/prepaid contract above are settled. TD-09 membership is now APPROVED (Stagger only). CMB-014 remains BLOCKED by missing Stagger/DR/budget infrastructure; TD-18 and generic effect semantics are now approved in CMB017 readiness. Readiness records the approved control timing/history/lifecycle contract and remaining implementation acceptance. Full CMB-017 is not a declared prerequisite; a narrow prerequisite extraction requires an explicit scope agreement. No flat-Stagger waiver or task dependency change is made.

### Dodge

| Phase/property | Value |
| --- | ---: |
| Startup | `[0, 4)` |
| Invulnerability | `[4, 13)` |
| Recovery | `[13, 24)` |
| Total | 24 ticks |
| Cost | 28 Stamina |
| Cooldown | 36 ticks from activation |
| Maximum distance | 400 cm |

The server owns final invulnerability and movement validity. The owning client may predict a GAS Dodge and supported Character Movement/root motion, then accept correction. Exact displacement profile and root-motion implementation are open technical decisions; the maximum distance remains `400 cm`.

## 11. Crowd Control

Approved control categories:

- Flinch.
- Stagger.
- GuardBreak.
- Slow.
- Knockback.

Control is applied through server-authoritative Gameplay Effects and gameplay tags. Selected initial profiles (2026-12-03): Flinch6 ticks with ordinary movement retained; generic Stagger18 base ticks sharing Parry DR/budget; non-Rift Slow60 ticks at movement multiplier0.70, strongest-wins; horizontal Knockback150 cm over12 ticks, server-authoritative and collision-limited. Rift-specific values/lifecycle are unchanged. TD-18 is APPROVED for the final effect semantics below; values are implementation baselines, not playtested.

### Stagger diminishing returns

Within a rolling `120`-tick window per target:

- First Stagger: `100%` duration.
- Second Stagger: `50%` duration.
- Third and subsequent Staggers: `25%` duration.

The maximum counted Stagger loss of control is `42` ticks within a rolling `120`-tick window (APPROVED TD-09, variant B). This is not a universal bound on all hard control.

TD-08 is APPROVED (2026-12-03): apply exact rational RoundHalfUp after DR, then clip to the integer budget. Base 18 produces 18, 9, 5 ticks (4.5 -> 5); never round a clipped duration back above capacity. This changes neither TD-06 GuardBreak nor TD-07 resource arithmetic.

The server tracks per-target DR and counted control intervals. Same-target Stagger intents in one combat tick form one DR event; simultaneous durations do not add. Count overlapping actual controlled intervals once. Damage and sealed hit outcomes remain unchanged by subsequent Stagger. The budget is applied after scaling/rounding; it may shorten or suppress control without undoing a successful Parry or refund.

### TD-09 APPROVED: Stagger-only budget (2026-12-03)

The user selected B: 42 ticks per rolling 120 ticks counts only Stagger. GuardBreak does not spend this budget and retains guaranteed 36 combat ticks under TD-06: upkeep [N,N+36), hit [N+1,N+37). Flinch, Slow and Knockback do not independently enter this Stagger-only budget; changing membership requires another explicit decision. TD-18 profiles/refresh semantics below apply; no separate immunity or universal control cap is introduced.

Stagger and GuardBreak use existing GAS control states. Stagger application/expiry/removal must never remove another effect's GuardBreak tag/handle, shorten its deadline or enable actions while GuardBreak remains. Locomotion/action eligibility requires all blocking control/life states to have cleared. Subsequent control cannot alter sealed hit/damage/resource results. This preserves TD-05/06/07/08/10/11; it adds no GuardBreak DR, immunity or repeat-exhaustion suppression. Mixed or repeated GuardBreak may exceed 42 total hard-control ticks; that limit is deliberately Stagger-only.

### Confirmed operational rules and TD-18 approval (2026-12-03)

The current [CMB017 decision record](CMB017_READINESS.md#current-decision-record-2026-12-03-supersedes-historical-proposals-below) supersedes previous OPEN admission/overlap proposals. For recipient/tick grouping select maximum base, count admitted starts S-120 < E < S, apply DR then RoundHalfUp then budget. Candidate [S,S+D) merges by union/max end. Admit the longest integer prefix preserving at most42 occupied Stagger ticks in every rolling [T,T+120), including future reservations. Record an event only when at least one new Stagger tick is added; absorbed/suppressed effects add none. Suppression never revokes Parry success/refund or changes sealed results.

Stagger ticks count independently even under GuardBreak. GuardBreak-only ticks never spend budget; both owned deadlines continue without pause, addition or destructive replacement. GuardBreak retains priority and36 ticks. Remaining Stagger blocks after GuardBreak ends. No universal control cap or GuardBreak protection is added.

Use post-seal/death finalization with hit-caused S=N+1, expiry before phases, selective configured GAS interruption and idempotent owned cleanup. Dead rejects new control; retain elapsed occupancy/history on the registered old lifetime and drop future reservations. Retirement clears state; replacement is fresh; same-pawn repossession preserves state. See the current readiness record for exact lifecycle/replication boundaries and twelve checked numerical scenarios. These are documentation/math checks, not runtime evidence.

### Final TD-18 effect semantics (APPROVED, 2026-12-03)

The current user instruction authorizes selecting the compatible minimal readiness recommendations and closing TD-18. This section supersedes earlier F1/S1/K1/K2 OPEN recommendations. Initial values are approved implementation/test baselines, not playtested balance.

**Flinch:** use a server-owned GAS control effect for [S,S+6). Interrupt only actions explicitly configured as compatible with Flinch; block their activation while the tag is active. Generic AbilityCast/EchoCast interruption remains subject to their own authored policy. Ordinary locomotion remains available. Reapplication uses max(CurrentEndTick,S+6), never duration addition, with duplicate transaction rejection. Flinch runs on its own calendar under Stagger/GuardBreak; action-restriction priority is GuardBreak > Stagger > Flinch. Expiring one effect removes only its owned restriction. Flinch never consumes or advances Stagger DR/budget. No extra refresh immunity is introduced; repeated valid refreshes can sustain action denial outside the Stagger-only cap.

**Slow:** identify a source by epoch, source actor lifetime and persistent effect/application-instance identity (a refresh is not a new identity). Each distinct source keeps its own deadline; same-source generic refresh uses max(CurrentEndTick,S+60), with magnitude0.70. Independent sources coexist, never multiply each other. Effective Slow is the minimum active valid multiplier, default1.0; accepted multipliers are finite and in (0,1]. Compute FinalSpeed=ServerClamp(BaseSpeed * DirectionalMultiplier * CombatMultiplier * EffectiveSlow). TD-03 base selection, exclusive Attack/Block multiplier and held Sprint intent are unchanged. Slow itself does not interrupt actions or add action locks. Expiry/removal recomputes from remaining live sources/states, never restores a cached speed. Rift participates at its authored0.75 while its field authorizes membership; field leave/end removes only that source. No generic60-tick refresh is imposed on Rift, no Rift stacking or field lifecycle change. Stronger generic0.70 wins over Rift0.75; expiry falls back to0.75 if still in the field.

**Knockback selection:** target150 cm horizontal over [S,S+12), nominal750 cm/s. Capture source and recipient centers in the shared authoritative snapshot of originating tick N; S=N+1 follows the established post-seal/death path. Freeze normalized horizontal source-to-recipient direction; reject nonfinite/near-zero horizontal offset (squared length <= UE_SMALL_NUMBER), without camera/live-position fallback. Standalone intents carry the same server-recorded snapshot and stable identities, not client positions. Filter invalid/duplicate requests, then choose the lowest CMB-009/TD-05 contact key per recipient/tick. A non-contact source uses the equivalent epoch/tick/source CombatActorId/action-instance/recipient key; the server allocates action identity before collection, never by callback enumeration. All profiles are150/12, so no strength arbitration is needed. Losing requests are consumed and cannot replay later. If an admitted Knockback is active at S, ignore new requests: no restart, extension, addition, vector averaging or queued tail. Expiry before phases allows a fresh request whose S is the old end.

**Knockback movement/interruption:** CharacterMovement performs a swept, code-driven horizontal override using its existing Root Motion Source/network movement support; no physics impulse, direct teleport or independent movement protocol. Override voluntary horizontal translation only while active, preserve normal vertical/floor/gravity handling, add no vertical launch. The fixed path is at most150 cm of Knockback-generated horizontal travel, not total motion from moving bases or vertical falling. Slow and TD-03 speed factors constrain voluntary movement, not forced750 cm/s. A blocking obstacle along the horizontal sweep clips travel and ends Knockback at first contact; do not slide or step over that obstacle to recover the requested distance. Normal floor support is not such an obstacle; penetration recovery may resolve overlap but must not force travel through geometry. No remaining-distance retry. Maintain direction without homing. At expiry/collision/cancellation remove the owned movement source and its horizontal residual velocity, preserving vertical velocity; normal movement resumes only as other control states permit.

Knockback alone adds no action lock or ability cancellation. Flinch/Stagger/GuardBreak keep their independent action restrictions and do not cancel Knockback; forced horizontal displacement continues under them. Ordinary action cancellation cannot remove it. Dead/retirement end it immediately; same-pawn ActorInfo refresh/repossession neither resets its deadline/travel cap nor reapplies the source. Replacement respawn inherits none. Every cleanup is owned/idempotent and cannot remove GuardBreak or another effect's source. These choices do not rewrite sealed results.

**Clock and network integration:** the Combat Clock is authoritative for the12-tick lifetime. CharacterMovement integrates physical travel only during movement updates while the source is live; do not issue12.5-cm teleports from combat steps or replay missed physical travel during catch-up. Unobstructed normal60-Hz advancement targets150 cm; hitches, collision or terminal cleanup may shorten travel. Bound forced travel to150 cm and never let a wall-time root-motion duration extend the combat deadline. Runtime Root Motion Source identity/handle, server-selected direction, lifetime/removal revisions and accumulated travel must reconcile through CharacterMovement's saved-move/root-motion correction path. Owner mirrors only authoritative confirmed sources; replay cannot create a new gameplay transaction. Simulated proxies use the existing movement replication path. Sparse GAS/control anchors alone are insufficient to implement physical movement. Do not combine saved moves across relevant Slow/forced-source transitions; replay must use the recorded state and authority must validate against canonical state. Actual correction, collision and hitch behavior remain mandatory implementation tests.

**Dodge boundary:** CMB-017 accepts only already-authorized control intents, not raw hit eligibility. Future CMB-015/TD-13 owns Dodge-versus-control delivery (including standalone sources), forced-motion priority and any interruption interaction. Before Dodge is granted in production, its integration tests must filter/reject ineligible intents before grouping/admission and establish arbitration through the same CharacterMovement path. Existing Dodge [4,13) invulnerability, timing/cancel windows and400-cm maximum remain unchanged; no bypass or new iframe/cancel rule is approved here. This is a future integration gate for CMB-015, not a prerequisite or omitted generic-effect acceptance for CMB-017.

**Lifecycle/overlap/replication:** retain the established post-seal Dead-first finalization, half-open expiry before phases, original pawn identities, independent owned lifetimes and sparse revisioned control anchors. Dead removes Flinch, Slow and Knockback plus future Stagger reservations; elapsed Stagger history survives until aging/retirement. Retirement clears runtime state; new pawn identity starts fresh; same-pawn repossession retains active deadlines/history. GuardBreak36 stays independent and cannot be removed or bypassed by any cleanup. No new universal hard-control cap, cleanse or cast interruption rule is introduced.

TD-18 is APPROVED. CMB-017 is TODO, unblocked and not started; CMB-014 remains BLOCKED until Stagger infrastructure is implemented and verified. Existing dependencies, full generic-effect scope and runtime acceptance are unchanged.

## 12. Resonance / Echo

Echo creation is a Character ASC Gameplay Ability. Placement preview may be client-predicted, but the server validates and spawns the authoritative replicated Echo actor.

### MVP parameters

| Property | Value |
| --- | ---: |
| Active Echoes per player | 1 |
| Maximum Echoes in 3v3 | 6 |
| Cast | 18 ticks |
| Formation | 24 ticks |
| Active lifetime | 180 ticks |
| Cooldown after expiration/destruction | 720 ticks |
| Maximum placement distance | 400 cm |
| Removal delay after owner death | 12 ticks |

### Lifecycle

```text
Cast -> Forming -> Active -> Expired/Destroyed -> Cooldown
```

- **Cast:** Character is in EchoCast for 18 ticks. Completion sends the server-approved spawn into Forming.
- **Forming:** the replicated Echo exists for 24 ticks but its Rift Field is not Active.
- **Active:** Rift Field is active for 180 ticks unless the Echo is destroyed earlier.
- **Expired/Destroyed:** the server ends effects, schedules actor cleanup, and begins the 720-tick cooldown.
- **Cooldown:** server-authoritative reactivation block lasting 720 ticks from expiration/destruction.
- **Owner death:** the server removes the Echo after 12 ticks. The point at which the cooldown is stored across Character respawn is unresolved because the MVP ASC is Character-owned and recreated.

### Rift Field

| Property | Value |
| --- | ---: |
| Radius | 220 cm |
| Enemy Slow | 25% |
| Allies | Unaffected |
| Same-type Slow stacking | Does not stack |
| Damage | 0 |
| Disrupt duration | 30 ticks |
| Disrupt distance | Within 150 cm |
| Disrupt interruption | Damage or control |

The server applies the non-stacking Slow through GAS to enemy targets inside the authoritative field. Rift Field deals no damage. A completed valid Disrupt ends the Echo through the server; exact team eligibility and interaction ownership are Pending Design Approval.

### Placement validation

At minimum, the server verifies:

- requester owns the ASC/ability activation;
- requester is in an allowed living/action state;
- Echo ability is granted and not on cooldown;
- no existing Forming/Active Echo already uses the player's one-Echo allowance;
- total authoritative Echo count does not exceed six;
- requested point is within 400 cm using server transform;
- placement does not overlap server-blocking geometry in a way forbidden by the final placement rule;
- submitted target data is finite, current, and valid for the server world.

Surface, line-of-sight, navigation, vertical offset, and slope rules are not approved and must not be invented during implementation.

### Replication

- Replicate actor identity, transform, owner/team identity, lifecycle state, and authoritative lifecycle timing needed by clients.
- Do not replicate a per-frame timer; clients derive presentation from replicated state/tick anchors and accept correction.
- Rift Field effects originate on the server through GAS.
- Gameplay Cues and replicated state drive formation, active, disruption, expiration, and destruction presentation.
- Use standard Unreal relevancy/dormancy after profiling; do not add a custom protocol.

## 13. Archetypes

MVP archetypes:

- Vanguard.
- Reaver.
- Weaver.

All three share:

- `1000` maximum HP.
- `100` maximum Stamina.
- the same foundational movement, Light Attack, Heavy Attack, Block, Parry, and Dodge rules in this document.

Archetype-specific abilities are separate configurable Gameplay Abilities referenced by archetype/startup data. Their exact mechanics, timings, costs, cooldowns, and effects are **Pending Design Approval** and must not be inferred from archetype names.

## 14. Animation Integration

- Gameplay Ability tick phases are the authority contract; montages present those phases.
- Ability tasks control montage start, completion, interruption, and cancellation.
- Animation notifies/events identify authored windows and presentation events but do not independently authorize hits, damage, invulnerability, or resource changes.
- Server hit validation uses the authoritative simulation phase even if a client montage is ahead or behind.
- Predicted montages must reconcile with server rejection/cancellation through standard GAS behavior.
- Light and Heavy movement multipliers apply for their action duration; Block uses its blocking multiplier while active.
- Dodge should use standard Character Movement/root-motion support compatible with prediction. The displacement curve is not specified.
- Montage frame rate, section boundaries, and authored notify placement must be validated against the 60 Hz tick contract. Montage time and notifies may request or present transitions, but the authoritative action-local tick decides every gameplay boundary. Predicted/remote montage alignment uses the approved TD-02 action and clock anchors and accepts correction.

## 15. Multiplayer Requirements

- Use the server as the authority for action validity, state transitions, hit validation, defensive resolution, damage, HP, Stamina, cooldowns, crowd control, Echo placement, Echo effects, and death.
- Use `UCharacterMovementComponent` prediction/correction for locomotion and supported Dodge movement.
- Use GAS prediction keys and prediction policies for responsive abilities where safe.
- Replicate ASC abilities/effects/tags according to GAS and replicate approved AttributeSet values with RepNotify.
- Apply initial attributes only on the server after Actor Info initialization; owning and remote clients must obtain them only through replication.
- Use GameState server-time synchronization plus sparse TD-02 clock/action anchors for presentation; never replicate or RPC every combat tick.
- Treat clock/action replication as latest-state snapshots with epoch, instance, and revision ordering. Late join must reconstruct current state without replaying an earlier multicast.
- Replicate Echoes as standard Unreal Actors and use Gameplay Cues for cosmetics.
- Never accept client-local hit or final damage as authoritative.
- Test under artificial latency, jitter, and packet loss before claiming multiplayer readiness.
- Treat lag compensation/rewind as a separate technical design task after measurements. No custom UDP protocol is approved.
- Current Launcher UE 5.7.4 supports PIE/listen-server testing but cannot build the existing Dedicated Server target. Do not run that target.

Multiplayer verification requires a listen server plus at least one separate client instance. A single Editor process without multiple game instances is not proof of replication behavior.

## 16. Balance Principles

- Values in this specification are initial MVP values and must be implemented exactly before comparative tuning.
- They are not described as final, fair, or playtest-proven.
- Balance changes require recorded rationale, affected acceptance-test updates, and specification changes in the same task.
- No random critical damage in MVP.
- No pay-to-win modifiers, paid statistical advantages, or client-selectable authoritative values.
- Prefer readable windows and explicit counters over hidden exceptions.
- Shared archetype baseline values remain equal until an approved archetype specification changes them.
- Do not duplicate authoritative values across unrelated C++, Blueprint, Data Assets, and documentation. Runtime data location must be selected during implementation while this document remains the design contract.

## 17. Debugging and Telemetry

Development diagnostics should make server decisions reproducible without becoming gameplay dependencies.

Record or expose on demand:

- authoritative simulation tick and action phase;
- attacker, target, and `AttackInstanceId`;
- hit candidate source and rejection reason;
- defensive result: Invulnerable, Parry, Block, other mitigation, or normal;
- base damage, modifiers, rounding result, and applied damage;
- HP and Stamina before/after authoritative effects;
- state/tag transitions and cancellation reason;
- crowd-control window/count/budget decisions;
- Echo owner, lifecycle state, placement rejection reason, active count, and destruction reason;
- prediction rejection/correction and relevant network conditions.

Use scoped logging categories, Unreal Insights/trace events, Visual Logger, and debug draw where appropriate. Debug visualization is non-authoritative, disabled for Shipping, and must not expose hidden competitive information to normal clients.

## 18. Acceptance Criteria

Each row is a binary PASS/FAIL condition. Criteria blocked by an open technical decision cannot pass until that decision is approved and the criterion is made executable.

### Combat time

| ID | PASS condition |
| --- | --- |
| TIME-01 | Equal total gameplay `DeltaSeconds` supplied as `60 x 1/60`, `30 x 1/30`, `20 x 1/20`, or `120 x 1/120` produces the same authoritative tick count after backlog drains. |
| TIME-02 | One World Tick executes no more than eight combat steps; excess time remains accumulated and later steps are contiguous with no duplicate or skipped tick index. |
| TIME-03 | A hitch followed by recovery preserves every scheduled transition and half-open window boundary; no variable-size combat step is introduced. |
| TIME-04 | For an action with authoritative `StartTick`, local tick is exactly `CurrentTick - StartTick`, `[start, end)` includes `start`, excludes `end`, and a transition at tick `N` is visible to resolution at tick `N`. |
| TIME-05 | Paused/zero gameplay delta advances no combat tick, and render FPS or replication cadence cannot directly change the authoritative tick sequence. |
| TIME-06 | A long deterministic run using varied delta partitions produces the expected tick count and a normalized remainder without cumulative boundary drift. |

### Movement

| ID | PASS condition |
| --- | --- |
| MOV-01 | Authoritative locomotion configuration reports walk `520 cm/s`, sprint `660 cm/s`, acceleration `3000 cm/s^2`, and deceleration `3600 cm/s^2`. |
| MOV-02 | Character capsule reports radius `38 cm` and half-height `90 cm`. |
| MOV-03 | Server uses `FinalSpeed = ServerClamp(BaseSpeed × DirectionalMultiplier × CombatMultiplier)`; Attack and Block force the Walk base and ignore Sprint intent for current speed; all Normal, Attack, Block, forward/sideways, and backward cases match the Section 4 expected-speed table; held Sprint resumes on exit only when the resulting state permits it. |
| MOV-04 | Authoritative Dodge displacement never exceeds `400 cm`. |

### Attack timing

| ID | PASS condition |
| --- | --- |
| ATK-01 | Light produces no hit candidates outside `[12, 19)` and uses total `[0, 36)`. |
| ATK-02 | Heavy produces no hit candidates outside `[22, 31)` and uses total `[0, 60)`. |
| ATK-03 | Light rejects Dodge cancel before tick 27 and Block cancel before tick 29; both are accepted at their start tick when other requirements pass. |
| ATK-04 | Heavy rejects Dodge cancel before tick 50 and Block cancel before tick 54; both are accepted at their start tick when other requirements pass. |
| ATK-05 | Light and Heavy commit `0` Stamina cost. |

### Hit Detection

| ID | PASS condition |
| --- | --- |
| HIT-01 | Server rejects Light hurtboxes disjoint from the TD-04 `240 cm`, `45-degree` sector extrusion, including its boundary tolerance. |
| HIT-02 | Server rejects Heavy hurtboxes disjoint from the TD-04 `300 cm`, `35-degree` sector extrusion, including its boundary tolerance. |
| HIT-03 | One `AttackInstanceId` applies at most one hit to the same target despite repeated sweeps/hurtboxes. |
| HIT-04 | Client-only hit reports cannot apply HP, Stamina, control, score, or Echo changes. |
| HIT-05 | Two valid mutual same-tick hits both resolve from the same defensive-state snapshot. |
| HIT-06 | Same-tick candidate processing produces the same ordered result across repeated identical server runs. |

### Damage

| ID | PASS condition |
| --- | --- |
| DMG-01 | Unguarded Light applies exactly `115` damage and unguarded Heavy exactly `180`. |
| DMG-02 | Successful Block applies exactly `35` Light damage and `54` Heavy damage. |
| DMG-03 | Successful Parry applies `0` damage before the normal formula. |
| DMG-04 | Server uses `RoundHalfUp`; client-supplied final damage cannot alter the result. |
| DMG-05 | Critical chance is `0%` and repeated identical hits do not produce random critical results. |

### Block, Parry, and Dodge

| ID | PASS condition |
| --- | --- |
| DEF-01 | Block protection is unavailable in `[0, 3)` and available from tick 3 when direction and Stamina requirements pass. |
| DEF-02 | Block rejects attackers outside the authoritative 120-degree defensive sector. |
| DEF-03 | Parry succeeds only in `[2, 8)`, has total `[0, 26)`, and starts a 36-tick cooldown at activation. |
| DEF-04 | Successful Parry applies an 18-tick base Stagger to the attacker before diminishing returns. |
| DEF-05 | Dodge is invulnerable only in `[4, 13)`, has total `[0, 24)`, costs 28, and starts a 36-tick cooldown at activation. |
| DEF-06 | Resolution order is Invulnerability, Parry, Block, other mitigation, then normal damage. |
| DEF-07 | Stamina exhaustion while blocking applies GuardBreak for 36 ticks. |

### Stamina

| ID | PASS condition |
| --- | --- |
| STA-01 | Maximum Stamina is exactly `100`. |
| STA-02 | After spending, regeneration is zero for 45 ticks and resumes at the approved 18/sec rate when the delay ends. |
| STA-03 | Block upkeep consumes 12/sec without losing fractional accumulation. |
| STA-04 | A failed Parry consumes exactly 18; a server-confirmed successful Parry spends 18 then refunds 12 for net 6. |
| STA-05 | Dodge activation fails without 28 available Stamina and consumes exactly 28 on successful commit. |
| STA-06 | Block-hit Stamina cost is computed from 20% of incoming base damage using the approved resource rounding rule. |

### Attribute initialization

| ID | PASS condition |
| --- | --- |
| ATTR-01 | Validated startup content has exactly one Instant initialization effect with `Override` modifiers for MaxHealth, Health, MaxStamina, and Stamina, producing `1000/1000` and `100/100`; no runtime C++/Blueprint/Data Asset magnitude duplicates those values. |
| ATTR-02 | A new authoritative Character applies the initialization effect exactly once after valid Actor Info initialization and owns exactly one `UVelrathAttributeSet`. |
| ATTR-03 | Repossession/repeated Actor Info initialization of the same Character preserves changed current and maximum values and does not apply the initialization effect again. |
| ATTR-04 | Respawn/pawn replacement creates a different Character, ASC, and AttributeSet and runs one fresh initialization that converges on server, owning client, and remote client. |
| ATTR-05 | No client path applies the initialization effect or supplies initial magnitudes; an unauthorized client mutation cannot change server or remote values. |
| ATTR-06 | Missing or invalid startup data/effect fails validation and startup without fallback constants, partial success, or a completed initialization guard. |

### Resonance / Echo

| ID | PASS condition |
| --- | --- |
| ECHO-01 | Server rejects placement beyond `400 cm`, a second player-owned Echo, or a seventh total Echo in a 3v3 match. |
| ECHO-02 | Echo follows 18-tick Cast, 24-tick Formation, and 180-tick Active lifetime before expiration when not destroyed. |
| ECHO-03 | Expiration/destruction begins a 720-tick authoritative cooldown. |
| ECHO-04 | Owner death causes server removal after exactly 12 ticks. |
| ECHO-05 | Active Rift Field radius is `220 cm`, applies one non-stacking 25% Slow to enemies, affects no allies, and deals zero damage. |
| ECHO-06 | Valid Disrupt requires 30 uninterrupted ticks within 150 cm; authoritative damage or control interrupts it. |
| ECHO-07 | Remote clients observe the same authoritative Echo transform and lifecycle order without receiving per-frame authoritative timer replication. |

### State transitions

| ID | PASS condition |
| --- | --- |
| STATE-01 | Every approved action enters and removes its canonical gameplay tag exactly once per activation. |
| STATE-02 | Normal cancels are rejected outside authored cancel windows. |
| STATE-03 | Dead cancels active combat abilities and prevents new living actions. |
| STATE-04 | Respawn creates a new Character/ASC combat state and grants startup abilities exactly once. |
| STATE-05 | Authoritative Stagger and GuardBreak interrupt only abilities configured for their control tags. |

### Multiplayer and automation

| ID | PASS condition |
| --- | --- |
| NET-01 | In listen-server PIE with at least one separate client, server, owner, and remote observer converge on HP, Stamina, state tags, and Echo lifecycle. |
| NET-02 | A client cannot cause damage, resource, cooldown, control, or Echo changes without server validation. |
| NET-03 | Character Movement and predicted GAS actions correct rejected client prediction without leaving stale tags/effects. |
| NET-04 | Tests run under recorded latency/jitter/packet-loss conditions before multiplayer readiness is claimed. |
| TEST-01 | Editor target builds successfully after combat C++ changes. |
| TEST-02 | Relevant automation filter executes at least one test and reports `failed = 0` and `notRun = 0`. |
| TEST-03 | Missing, invalid, stale, or zero-test Automation reports fail the test command. |
| TEST-04 | No Dedicated Server build is required or attempted with the current Launcher engine. |

## 19. Open Technical Questions

The following items are unresolved. Implementations must not silently choose gameplay behavior for them. TD-01, TD-02, TD-03, TD-04, TD-05, and TD-22 are approved in their owning sections/documents, so their original item numbers are omitted:

6. **RESOLVED TD-06:** positive snapshot Stamina retains mitigation; aggregate spending/exhaustion and exact GuardBreak intervals are approved in sections 7/10.
7. **RESOLVED TD-07:** RoundHalfUp(BaseDamage * 0.20); exact tenths accounting is approved in section 9.
8. **RESOLVED TD-08:** exact rational RoundHalfUp after DR, before budget; 18/9/5 ticks.
9. **RESOLVED TD-09 membership:** variant B, Stagger only; GuardBreak excluded with full 36 ticks preserved. Admission/history/independent calendar overlap are now confirmed in CMB017 readiness.
10. **RESOLVED TD-10:** current authoritative snapshot yaw, horizontal center direction, inclusive 120-degree sector; numerical boundaries in section 10.
11. Resolved by APPROVED TD-11: direct Block-to-Parry is prohibited; separate release and eligible activation add no mandatory delay.
12. What are AbilityCast and EchoCast interruption rules?
13. What is the exact Dodge displacement/root-motion curve within the 400 cm maximum? CMB-015/TD-13 also owns future Dodge/control eligibility and forced-motion arbitration, preserving approved invulnerability/timing; this does not block CMB-017.
14. Which Echo surfaces, slope, vertical offset, line-of-sight, and navigation constraints are valid?
15. Which players may Disrupt an Echo, and what authoritative state does successful Disrupt apply beyond destruction?
16. Must the 720-tick Echo cooldown survive owner death/respawn? If yes, where is it stored while ASC remains Character-owned?
17. Which Echo lifecycle states and transition anchors must its replicated snapshot expose through the approved TD-02 mapping?
18. **RESOLVED TD-18:** Flinch6, generic Stagger18 (DR18/9/5), non-Rift Slow60 at0.70, Knockback150 cm/12 ticks and final refresh/overlap/movement/lifecycle contracts in section11. Future Dodge/control integration is deferred to CMB-015/TD-13 without altering Dodge windows.
19. What archetype-specific Gameplay Abilities and values are approved for Vanguard, Reaver, and Weaver?
20. What measured latency threshold and attack types justify a separate lag-compensation/rewind design?
21. How is the Respawn state represented across destruction of the old Character and initialization of the new Character?
