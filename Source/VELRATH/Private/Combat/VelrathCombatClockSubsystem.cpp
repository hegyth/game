#include "Combat/VelrathCombatClockSubsystem.h"

#include "Engine/World.h"
#include "Abilities/VelrathCombatGameplayAbility.h"
#include "Abilities/VELRATHGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "GameplayEffect.h"
#include "Abilities/VelrathGuardBreakEffect.h"
#include "Abilities/VelrathControlEffect.h"
#include "Attributes/VelrathAttributeSet.h"
#include "Combat/VelrathCombatQueryComponent.h"
#include "Player/VelrathCharacter.h"
#include "Player/VelrathCharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarHitBatchDebug(TEXT("velrath.Combat.HitBatchDebug"), 0,
    TEXT("Log sealed server hit batch keys"), ECVF_Cheat);
#include "Game/VelrathGameState.h"

void UVelrathCombatClockSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    ResetRuntimeState();
}

void UVelrathCombatClockSubsystem::Deinitialize()
{
    ResetRuntimeState();
    CombatStepDelegate.Clear();
    BatchSealedDelegate.Clear();
    PreSnapshotSpending.Clear(); ResourceSpending.Clear();
    Super::Deinitialize();
}

void UVelrathCombatClockSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    const auto Deferred = PendingRegistrations;
    ResetRuntimeState();

    if (InWorld.GetNetMode() != NM_Client)
    {
        ClockEpoch = FGuid::NewGuid();
        bGameplayClockActive = ClockEpoch.IsValid();
        for (const auto& Actor : Deferred) RegisterCombatActor(Actor.Get());
        PublishAnchor();
    }
}

void UVelrathCombatClockSubsystem::OnWorldEndPlay(UWorld& InWorld)
{
    ResetRuntimeState();
    Super::OnWorldEndPlay(InWorld);
}

void UVelrathCombatClockSubsystem::Tick(const float DeltaTime)
{
    Super::Tick(DeltaTime);
    if (!bGameplayClockActive)
    {
        return;
    }

    const FVelrathCombatClockAdvanceResult Result = Clock.Advance(
        static_cast<double>(DeltaTime),
        [this](const uint64 TickIndex)
        {
            DispatchCombatTick(TickIndex);
        });

    LastWorldTickStepCount = Result.StepsExecuted;
    bLastWorldTickHitStepLimit = Result.bHitStepLimit;

    const bool bPreviousOverrun = bOverrun;
    bOverrun = Result.bHasBacklog;
    ConsecutiveBacklogWorldTicks = bOverrun
        ? FMath::Min(ConsecutiveBacklogWorldTicks + 1ull, static_cast<uint64>(MAX_uint32))
        : 0;
    bSustainedBacklog = ConsecutiveBacklogWorldTicks >= SustainedBacklogWorldTicks;

    if (FMath::IsFinite(DeltaTime) && DeltaTime > 0.0f)
    {
        AnchorElapsedSeconds += static_cast<double>(DeltaTime);
    }

    if (bPreviousOverrun != bOverrun)
    {
        AnchorElapsedSeconds = 0.0;
        PublishAnchor();
    }
    else if (AnchorElapsedSeconds >= AnchorPeriodSeconds)
    {
        AnchorElapsedSeconds = FMath::Fmod(AnchorElapsedSeconds, AnchorPeriodSeconds);
        PublishAnchor();
    }
}

bool UVelrathCombatClockSubsystem::IsTickable() const
{
    return bGameplayClockActive && !IsTemplate();
}

TStatId UVelrathCombatClockSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UVelrathCombatClockSubsystem, STATGROUP_Tickables);
}

bool UVelrathCombatClockSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

uint64 UVelrathCombatClockSubsystem::AllocateActionInstanceId()
{
    if (!bGameplayClockActive || NextActionInstanceId == 0)
    {
        return 0;
    }

    return NextActionInstanceId++;
}

void UVelrathCombatClockSubsystem::ResetRuntimeState()
{

    const auto Controls = GuardBreaks;
    for (const auto& Pair : Controls) ClearGuardBreak(Pair.Key.Get());
    GuardBreaks.Reset();
    const auto OwnedControls = LivingControls;
    for (const auto& Pair : OwnedControls) CancelLivingControls(Pair.Key.Get(), 0);
    LivingControls.Reset();
    StaggerLedgers.Reset();
    ControlIntents.Reset();
    for (const auto& Pair : DeadControlBindings)
        if (auto* Pawn = Pair.Key.Get()) Pawn->GetAbilitySystemComponent()->RegisterGameplayTagEvent(
            VelrathGameplayTags::State_Life_Dead, EGameplayTagEventType::NewOrRemoved).Remove(Pair.Value);
    DeadControlBindings.Reset();
    Resources.Reset(); DispatchTick = 0; bSpendWindow = false;
    Clock.Reset();
    LastAppliedDamageTick = 0; bHasAppliedDamage = false;
    ClockEpoch.Invalidate();
    NextActionInstanceId = 1;
    NextCombatActorId = 1;
    CombatActors.Reset(); PendingRegistrations.Reset(); Actions.Reset();
    LastSealedBatch.Reset(); LastDamageBatch.Reset(); bDispatching = false;
    AnchorElapsedSeconds = 0.0;
    LastWorldTickStepCount = 0;
    ConsecutiveBacklogWorldTicks = 0;
    bLastWorldTickHitStepLimit = false;
    bSustainedBacklog = false;
    bOverrun = false;
    bGameplayClockActive = false;
}

void UVelrathCombatClockSubsystem::PublishAnchor()
{
    UWorld* World = GetWorld();
    AVelrathGameState* GameState = World != nullptr ? World->GetGameState<AVelrathGameState>() : nullptr;
    if (GameState != nullptr)
    {
        GameState->PublishCombatClockAnchor(ClockEpoch, Clock.GetCurrentTick());
    }
}

uint64 UVelrathCombatClockSubsystem::RegisterCombatActor(AVelrathCharacter* Actor)
{
    if (!IsValid(Actor) || !Actor->HasAuthority() || Actor->IsActorBeingDestroyed() ||
        Actor->GetWorld() != GetWorld() || GetWorld()->GetNetMode() == NM_Client) return 0;
    if (const auto* Existing = CombatActors.Find(Actor)) return *Existing;
    if (!bGameplayClockActive)
    {
        PendingRegistrations.AddUnique(Actor);
        return 0;
    }
    if (NextCombatActorId == 0)
    {
        UE_LOG(LogTemp, Error, TEXT("CombatActorId exhausted: registration rejected"));
        return 0;
    }
    const uint64 Id = NextCombatActorId++;
    CombatActors.Add(Actor, Id);
    if (auto* ASC = Actor->GetAbilitySystemComponent())
    {
        const TWeakObjectPtr<AVelrathCharacter> WeakPawn(Actor);
        DeadControlBindings.Add(Actor, ASC->RegisterGameplayTagEvent(VelrathGameplayTags::State_Life_Dead,
            EGameplayTagEventType::NewOrRemoved).AddWeakLambda(this, [this, WeakPawn](FGameplayTag, int32 Count) {
                if (Count > 0) CancelLivingControls(WeakPawn.Get(), GetFirstUnusedControlTick());
            }));
    }
    return Id;
}

void UVelrathCombatClockSubsystem::UnregisterCombatActor(AVelrathCharacter* Actor)
{
    FDelegateHandle DeadBinding;
    if (DeadControlBindings.RemoveAndCopyValue(Actor, DeadBinding) && IsValid(Actor))
        Actor->GetAbilitySystemComponent()->RegisterGameplayTagEvent(VelrathGameplayTags::State_Life_Dead,
            EGameplayTagEventType::NewOrRemoved).Remove(DeadBinding);
    CancelLivingControls(Actor, 0);
    StaggerLedgers.Remove(Actor);
    ControlIntents.RemoveAll([Actor](const auto& I) { return I.Source.Get() == Actor || I.Target.Get() == Actor; });
    ClearGuardBreak(Actor);
    Resources.Remove(Actor);
    CombatActors.Remove(Actor);
    PendingRegistrations.Remove(Actor);
}

uint64 UVelrathCombatClockSubsystem::GetCombatActorId(const AVelrathCharacter* Actor) const
{
    const auto* Id = CombatActors.Find(TWeakObjectPtr<AVelrathCharacter>(const_cast<AVelrathCharacter*>(Actor)));
    return Id ? *Id : 0;
}

void UVelrathCombatClockSubsystem::RegisterAction(UVelrathCombatGameplayAbility* Ability)
{
    if (bGameplayClockActive && IsValid(Ability) && Ability->IsActive() && Ability->IsCombatTimingActive() &&
        Ability->GetWorld() == GetWorld() &&
        GetCombatActorId(Cast<AVelrathCharacter>(Ability->GetAvatarActorFromActorInfo())) != 0)
        Actions.AddUnique(Ability);
}

void UVelrathCombatClockSubsystem::UnregisterAction(UVelrathCombatGameplayAbility* Ability)
{
    Actions.Remove(Ability);
}

void UVelrathCombatClockSubsystem::DispatchCombatTick(uint64 TickIndex)
{
    if (!bGameplayClockActive || bDispatching ||
        (LastSealedBatch && TickIndex <= LastSealedBatch->CombatTick)) return;
    TGuardValue<bool> DispatchGuard(bDispatching, true);
    ExpireLivingControls(TickIndex);
    const auto Controls = GuardBreaks;
    for (const auto& Pair : Controls)
        if (!IsResourcePawnEligible(Pair.Key.Get()) || TickIndex >= Pair.Value.EndTick)
            ClearGuardBreak(Pair.Key.Get());
    // Freeze membership before phase hooks. Reentrant registrations wait for the next tick.
    auto TickActions = Actions;
    TickActions.RemoveAll([](const auto& Action) { return !Action.IsValid(); });
    TickActions.Sort([this](const auto& A, const auto& B)
    {
        const uint64 AId = GetCombatActorId(Cast<AVelrathCharacter>(A->GetAvatarActorFromActorInfo()));
        const uint64 BId = GetCombatActorId(Cast<AVelrathCharacter>(B->GetAvatarActorFromActorInfo()));
        return AId != BId ? AId < BId : A->GetActionInstanceId() < B->GetActionInstanceId();
    });
    TArray<TPair<TWeakObjectPtr<AVelrathCharacter>, uint64>> TickActors;
    for (auto It = CombatActors.CreateIterator(); It; ++It)
    {
        if (!It.Key().IsValid()) It.RemoveCurrent();
        else TickActors.Emplace(It.Key(), It.Value());
    }
    TickActors.Sort([](const auto& A, const auto& B) { return A.Value < B.Value; });
    DispatchTick = TickIndex;
    bSpendWindow = true;
    for (const auto& Action : TickActions) if (Action.IsValid()) Action->ProcessCombatTick(TickIndex);
    for (const auto& Action : TickActions)
        if (Action.IsValid() && Action->IsActive() && Action->IsCombatTimingActive() &&
            Action->GetCombatStateTag() == VelrathGameplayTags::State_Combat_Block &&
            Action->GetCombatPhase() == EVelrathCombatActionPhase::Active)
        {
            auto* Pawn = Cast<AVelrathCharacter>(Action->GetAvatarActorFromActorInfo());
            int32 Actual = 0;
            if (TrySpendStamina(Pawn, ClockEpoch, TickIndex, MAX_uint64, 2, Actual, true) &&
                !CanSpendStamina(Pawn, 1)) EnterGuardBreak(Pawn, TickIndex);
        }
    PreSnapshotSpending.Broadcast(TickIndex);
    bSpendWindow = false;
    TArray<FVelrathCombatPawnSnapshot> Snapshot;
    for (const auto& Pair : TickActors)
    {
        auto* Actor = Pair.Key.Get();
        if (!IsValid(Actor) || Actor->IsActorBeingDestroyed() || GetCombatActorId(Actor) != Pair.Value || !Actor->GetCombatQuery()) continue;
        auto* ASC = Actor->GetAbilitySystemComponent();
        FVelrathCombatPawnSnapshot Entry;
        ASC->GetOwnedGameplayTags(Entry.Tags);
        if (Entry.Tags.HasTag(VelrathGameplayTags::State_Life_Dead) || Entry.Tags.HasTag(VelrathGameplayTags::State_Life_Respawn)) continue;
        Entry.Actor = Actor; Entry.CombatActorId = Pair.Value; Entry.Yaw = Actor->GetActorRotation().Yaw;
        Entry.Health = ASC->GetNumericAttribute(UVelrathAttributeSet::GetHealthAttribute());
        Entry.Stamina = ASC->GetNumericAttribute(UVelrathAttributeSet::GetStaminaAttribute());
        for (const auto& Action : TickActions)
            if (Action.IsValid() && Action->IsActive() && Action->GetAvatarActorFromActorInfo() == Actor &&
                Action->GetCombatStateTag() == VelrathGameplayTags::State_Combat_Block &&
                Action->IsCombatTimingActive() && Action->GetCombatPhase() == EVelrathCombatActionPhase::Active)
                Entry.bBlockReady = Entry.Tags.HasTagExact(VelrathGameplayTags::State_Combat_Block);
        if (Actor->GetCombatQuery()->CaptureSample(0, TickIndex, 0, false, Entry.Geometry)) Snapshot.Add(MoveTemp(Entry));
    }
    ControlSnapshotCenters.Reset();
    for (const auto& Entry : Snapshot) ControlSnapshotCenters.Add(Entry.CombatActorId, Entry.Geometry.Center);
    TArray<FVelrathPendingCombatHit> Pending;
    for (const auto& Action : TickActions)
        if (Action.IsValid()) Action->CollectCombatHits(TickIndex, ClockEpoch, Snapshot, Pending);
    // No contact is registered/resolved until every participating action has collected.
    auto Batch = MakeShared<FVelrathCombatHitBatch>();
    Batch->ClockEpoch = ClockEpoch; Batch->CombatTick = TickIndex;
    for (const auto& Contact : Pending)
        if (auto* Ability = Contact.Ability.Get(); Ability &&
            Ability->TryRegisterHitTarget(Contact.Result.ActionInstanceId, Contact.Result.Target.Actor.Get()) == EVelrathHitRegistrationResult::Accepted)
        {
            auto Hit = Contact.Result;
            Hit.bBlocked = VelrathCombatDamage::ResolveBlock(Hit);
            Batch->Hits.Add(MoveTemp(Hit));
        }
    Batch->Hits.Sort();
    LastSealedBatch = Batch;
    // Consume every copied contact before observers can cancel/destroy a participant.
    // Defensive outcomes are already sealed. Never infer defense from live tags.
    auto DamageBatch = MakeShared<FVelrathCombatDamageBatch>();
    DamageBatch->HitBatch = LastSealedBatch;
    for (int32 Index = 0; Index < Batch->Hits.Num(); ++Index)
    {
        int32 Damage = 0;
        if (ensureMsgf(VelrathCombatDamage::Calculate(Batch->Hits[Index].AttackType,
            Batch->Hits[Index].bBlocked ? VelrathCombatDamage::EGuard::Blocked : VelrathCombatDamage::EGuard::Unguarded, Damage), TEXT("Unsupported sealed attack type")))
        {
            int32 Base = 0;
            VelrathCombatDamage::Calculate(Batch->Hits[Index].AttackType, VelrathCombatDamage::EGuard::Unguarded, Base);
            DamageBatch->Results.Add({Index, Damage, Batch->Hits[Index].bBlocked ? ((Base * 20 + 50) / 100) * 10 : 0});
        }
    }
    LastDamageBatch = DamageBatch;
    bSpendWindow = true;
    ResourceSpending.Broadcast(TickIndex);
    bSpendWindow = false;
    ApplyDamageBatch(*DamageBatch);
    FinalizeControlIntents(TickIndex);
    for (const auto& Pair : TickActors)
        if (auto* Pawn = Pair.Key.Get(); Pawn && GetCombatActorId(Pawn) == Pair.Value)
            RegenerateStamina(Pawn, TickIndex);
#if !UE_BUILD_SHIPPING
    if (CVarHitBatchDebug.GetValueOnGameThread() != 0)
        for (const auto& Hit : Batch->Hits)
            UE_LOG(LogTemp, Display, TEXT("HitBatch epoch=%s tick=%llu attacker=%llu action=%llu target=%llu"),
                *ClockEpoch.ToString(), TickIndex, Hit.AttackerCombatId, Hit.ActionInstanceId, Hit.TargetCombatId);
#endif
    BatchSealedDelegate.Broadcast(*LastSealedBatch);
    // Existing observers see a completed transaction, never a partial collection.
    CombatStepDelegate.Broadcast(TickIndex);
}

void UVelrathCombatClockSubsystem::ApplyDamageBatch(const FVelrathCombatDamageBatch& Batch)
{
    if (!bGameplayClockActive || GetWorld()->GetNetMode() == NM_Client || !Batch.HitBatch ||
        Batch.HitBatch->ClockEpoch != ClockEpoch ||
        (bHasAppliedDamage && Batch.HitBatch->CombatTick <= LastAppliedDamageTick)) return;
    // Claim before GAS callbacks: reentrant or repeated consumption cannot apply twice.
    bHasAppliedDamage = true;
    LastAppliedDamageTick = Batch.HitBatch->CombatTick;
    // Aggregate sealed costs before any Health callback, one debit per target.
    TMap<TWeakObjectPtr<AVelrathCharacter>, int32> Costs;
    for (const auto& Result : Batch.Results)
        if (Result.BlockCostUnits > 0 && Batch.HitBatch->Hits.IsValidIndex(Result.HitIndex))
        {
            const auto& Hit = Batch.HitBatch->Hits[Result.HitIndex];
            if (GetCombatActorId(Hit.Target.Actor.Get()) == Hit.TargetCombatId)
            {
                auto& Cost = Costs.FindOrAdd(Hit.Target.Actor);
                Cost = static_cast<int32>(FMath::Min<int64>(MAX_int32, int64(Cost) + Result.BlockCostUnits));
            }
        }
    TArray<TWeakObjectPtr<AVelrathCharacter>> Exhausted;
    {
        TGuardValue<bool> SpendGuard(bSpendWindow, true);
        for (const auto& Pair : Costs)
        {
            int32 Actual = 0;
            if (TrySpendStamina(Pair.Key.Get(), ClockEpoch, Batch.HitBatch->CombatTick,
                MAX_uint64 - 1, Pair.Value, Actual, true) && !CanSpendStamina(Pair.Key.Get(), 1))
                Exhausted.Add(Pair.Key);
        }
    }
    TArray<TWeakObjectPtr<AVelrathCharacter>> Affected;
    for (const auto& Result : Batch.Results)
    {
        if (!Batch.HitBatch->Hits.IsValidIndex(Result.HitIndex) || Result.Damage <= 0) continue;
        const auto& Hit = Batch.HitBatch->Hits[Result.HitIndex];
        auto* Target = Hit.Target.Actor.Get();
        if (!IsValid(Target) || Target->IsActorBeingDestroyed() || !Target->HasAuthority() ||
            GetCombatActorId(Target) != Hit.TargetCombatId || Target->IsAbilitySystemRetired())
        {
            UE_LOG(LogTemp, Display, TEXT("Damage unavailable: tick=%llu hit=%d target=%llu"),
                Batch.HitBatch->CombatTick, Result.HitIndex, Hit.TargetCombatId);
            continue;
        }
        auto* ASC = Target->GetAbilitySystemComponent();
        if (!ASC || !ASC->AbilityActorInfo.IsValid()) continue;
        // Source may already be gone. Snapshot origin remains valid; never gate a trade on live source state.
        FGameplayEffectContextHandle Context(new FGameplayEffectContext());
        Context.AddInstigator(Hit.Source.Actor.Get(), Hit.Source.Actor.Get());
        Context.AddOrigin(Hit.Source.Geometry.Center);
        UGameplayEffect* Effect = NewObject<UGameplayEffect>(GetTransientPackage());
        Effect->DurationPolicy = EGameplayEffectDurationType::Instant;
        FGameplayModifierInfo Modifier;
        Modifier.Attribute = UVelrathAttributeSet::GetHealthAttribute();
        Modifier.ModifierOp = EGameplayModOp::Additive;
        Modifier.ModifierMagnitude = FScalableFloat(-static_cast<float>(Result.Damage));
        Effect->Modifiers.Add(Modifier);
        const FGameplayEffectSpec Spec(Effect, Context, 1.0f);
        const float HealthBefore = Target->GetVelrathAttributeSet()->GetHealth();
        ASC->ApplyGameplayEffectSpecToSelf(Spec);
        if (HealthBefore > 0.0f) Affected.AddUnique(Target);
    }
    // Death cancellation clears live action state only after every sealed result was applied.
    for (const auto& Weak : Affected)
        if (auto* Target = Weak.Get(); Target && !Target->IsAbilitySystemRetired() &&
            Target->GetVelrathAttributeSet()->GetHealth() <= 0.0f)
        {
            Target->EnterDeadState();
            ClearGuardBreak(Target);
        }
    for (const auto& Pawn : Exhausted) EnterGuardBreak(Pawn.Get(), Batch.HitBatch->CombatTick + 1);
}

uint64 UVelrathCombatClockSubsystem::GetResourceSpendTick() const
{
    const uint64 Completed = LastSealedBatch ? FMath::Max(Clock.GetCurrentTick(), LastSealedBatch->CombatTick) : Clock.GetCurrentTick();
    return bDispatching ? DispatchTick : (Completed < MAX_uint64 ? Completed + 1 : 0);
}

bool UVelrathCombatClockSubsystem::IsResourcePawnEligible(const AVelrathCharacter* Pawn) const
{
    if (!bGameplayClockActive || GetWorld()->GetNetMode() == NM_Client || !IsValid(Pawn) ||
        Pawn->GetWorld() != GetWorld() || !Pawn->HasAuthority() || Pawn->IsActorBeingDestroyed() ||
        Pawn->IsAbilitySystemRetired() || !Pawn->AreDefaultAttributesInitialized() || !GetCombatActorId(Pawn)) return false;
    const auto* ASC = Pawn->GetAbilitySystemComponent();
    return ASC && ASC->AbilityActorInfo.IsValid() &&
        !ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Life_Dead) &&
        !ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Life_Respawn);
}

bool UVelrathCombatClockSubsystem::CanSpendStamina(AVelrathCharacter* Pawn, int32 Units) const
{
    int32 Current = 0, Maximum = 0;
    return Units >= 0 && IsResourcePawnEligible(Pawn) &&
        Pawn->GetVelrathAttributeSet()->GetExactStamina(Current, Maximum) && Current >= Units;
}

bool UVelrathCombatClockSubsystem::TrySpendStamina(AVelrathCharacter* Pawn, const FGuid& Epoch,
    uint64 Tick, uint64 RequestId, int32 RequestedUnits, int32& ActualUnits, bool bAllowPartial)
{
    ActualUnits = 0;
    int32 Current = 0, Maximum = 0;
    if (Epoch != ClockEpoch || Tick == 0 || Tick != GetResourceSpendTick() || !RequestId || RequestedUnits < 0 ||
        (bDispatching && !bSpendWindow) || !IsResourcePawnEligible(Pawn) ||
        !Pawn->GetVelrathAttributeSet()->GetExactStamina(Current, Maximum)) return false;
    auto& State = Resources.FindOrAdd(Pawn);
    if (State.bApplying || Tick < State.RequestTick) return false;
    if (Tick > State.RequestTick) { State.Requests.Reset(); State.RequestTick = Tick; }
    if (State.Requests.Contains(RequestId)) return false;
    // Claim even failed/zero requests before callbacks. A retry needs a new request identity.
    State.Requests.Add(RequestId);
    if (!bAllowPartial && RequestedUnits > Current) return false;
    const int32 Debit = FMath::Min(Current, RequestedUnits);
    if (!Debit) return true;
    State.bApplying = true;
    const uint64 PreviousSpendTick = State.LastSpendTick;
    const bool bPreviouslySpent = State.bHasSpent;
    State.LastSpendTick = Tick; State.bHasSpent = true;
    const bool bApplied = ApplyStaminaUnits(Pawn, Current - Debit);
    if (auto* Remaining = Resources.Find(Pawn))
    {
        Remaining->bApplying = false;
        if (!bApplied) { Remaining->LastSpendTick = PreviousSpendTick; Remaining->bHasSpent = bPreviouslySpent; }
    }
    if (bApplied) ActualUnits = Debit;
    return bApplied;
}

void UVelrathCombatClockSubsystem::NotifyStaminaSpent(AVelrathCharacter* Pawn)
{
    if (!IsResourcePawnEligible(Pawn)) return;
    auto& State = Resources.FindOrAdd(Pawn);
    State.bHasSpent = true;
    State.LastSpendTick = GetResourceSpendTick();
}

bool UVelrathCombatClockSubsystem::GetLastStaminaSpendTick(AVelrathCharacter* Pawn, uint64& OutTick) const
{
    const auto* State = Resources.Find(Pawn);
    if (!State || !State->bHasSpent) return false;
    OutTick = State->LastSpendTick;
    return true;
}

bool UVelrathCombatClockSubsystem::ApplyStaminaUnits(AVelrathCharacter* Pawn, int32 TargetUnits)
{
    auto* ASC = Pawn->GetAbilitySystemComponent();
    UGameplayEffect* Effect = NewObject<UGameplayEffect>(GetTransientPackage());
    Effect->DurationPolicy = EGameplayEffectDurationType::Instant;
    auto& Modifier = Effect->Modifiers.AddDefaulted_GetRef();
    Modifier.Attribute = UVelrathAttributeSet::GetStaminaAttribute();
    Modifier.ModifierOp = EGameplayModOp::Additive;
    Modifier.ModifierMagnitude = FScalableFloat(static_cast<float>(TargetUnits) / 10.f - Pawn->GetVelrathAttributeSet()->GetStamina());
    const auto Handle = ASC->ApplyGameplayEffectToSelf(Effect, 1.f, ASC->MakeEffectContext());
    int32 Current = 0, Maximum = 0;
    return Handle.WasSuccessfullyApplied() && Pawn->GetVelrathAttributeSet()->GetExactStamina(Current, Maximum) && Current == TargetUnits;
}

void UVelrathCombatClockSubsystem::RegenerateStamina(AVelrathCharacter* Pawn, uint64 Tick)
{
    int32 Current = 0, Maximum = 0;
    if (!IsResourcePawnEligible(Pawn) || !Pawn->GetVelrathAttributeSet()->GetExactStamina(Current, Maximum)) return;
    const auto* State = Resources.Find(Pawn);
    if (State && (State->bApplying || (State->bHasSpent &&
        (Tick < State->LastSpendTick || Tick - State->LastSpendTick < 45)))) return;
    if (Current < Maximum) ApplyStaminaUnits(Pawn, Current + FMath::Min(3, Maximum - Current));
}

void UVelrathCombatClockSubsystem::ClearGuardBreak(AVelrathCharacter* Pawn)
{
    FGuardBreakState State;
    if (GuardBreaks.RemoveAndCopyValue(Pawn, State) && IsValid(Pawn))
        if (auto* ASC = Pawn->GetAbilitySystemComponent()) ASC->RemoveActiveGameplayEffect(State.Effect);
}

void UVelrathCombatClockSubsystem::EnterGuardBreak(AVelrathCharacter* Pawn, uint64 StartTick)
{
    if (!IsResourcePawnEligible(Pawn) || GuardBreaks.Contains(Pawn)) return;
    auto* ASC = Pawn->GetAbilitySystemComponent();
    const UGameplayEffect* Effect = GetDefault<UVelrathGuardBreakEffect>();
    FGameplayEffectSpec Spec(Effect, ASC->MakeEffectContext(), 1.f);
    Spec.DynamicGrantedTags.AddTag(VelrathGameplayTags::State_Control_GuardBreak);
    auto& State = GuardBreaks.Add(Pawn);
    State.EndTick = StartTick + 36;
    const auto Handle = ASC->ApplyGameplayEffectSpecToSelf(Spec);
    if (auto* Remaining = GuardBreaks.Find(Pawn)) Remaining->Effect = Handle;
    else { ASC->RemoveActiveGameplayEffect(Handle); return; }
    FGameplayTagContainer Filter(VelrathGameplayTags::State_Control_GuardBreak);
    ASC->CancelAbilities(&Filter);
}


bool UVelrathCombatClockSubsystem::QueueControlIntent(AVelrathCharacter* Source,
    AVelrathCharacter* Target, const FGuid& Epoch, uint64 Tick, uint64 ActionId, FGameplayTag Control, int32 StaggerBaseTicks)
{
    if (StaggerBaseTicks <= 0 || StaggerBaseTicks > 120 ||
        (Control != VelrathGameplayTags::State_Control_Stagger && StaggerBaseTicks != 18) ||
        !bGameplayClockActive || GetWorld()->GetNetMode() == NM_Client || Epoch != ClockEpoch ||
        !IsResourcePawnEligible(Source) || !IsResourcePawnEligible(Target) || !ActionId ||
        ActionId >= NextActionInstanceId || Tick != (bDispatching ? DispatchTick : GetCurrentTick() + 1) ||
        (LastSealedBatch && Tick <= LastSealedBatch->CombatTick) ||
        (Control != VelrathGameplayTags::State_Control_Flinch && Control != VelrathGameplayTags::State_Control_Stagger && Control != VelrathGameplayTags::Effect_Slow && Control != VelrathGameplayTags::Effect_Knockback)) return false;
    const uint64 SourceId = GetCombatActorId(Source), TargetId = GetCombatActorId(Target);
    for (const auto& I : ControlIntents)
        if (I.Tick == Tick && I.SourceId == SourceId && I.TargetId == TargetId && I.ActionId == ActionId && I.Tag == Control) return false;
    ControlIntents.Add({Source, Target, Tick, SourceId, TargetId, ActionId, Control, 0, StaggerBaseTicks});
    return true;
}

bool UVelrathCombatClockSubsystem::QueueRiftSlowIntent(AVelrathCharacter* Source,
    AVelrathCharacter* Target, const FGuid& Epoch, uint64 Tick, uint64 ApplicationId, uint64 EndTick)
{
    if (Tick == MAX_uint64 || EndTick < Tick + 1) return false;
    if (!QueueControlIntent(Source, Target, Epoch, Tick, ApplicationId, VelrathGameplayTags::Effect_Slow)) return false;
    ControlIntents.Last().SlowEndTick = EndTick;
    return true;
}

void UVelrathCombatClockSubsystem::RecomputeSlow(AVelrathCharacter* Pawn)
{
    float Multiplier = 1.f;
    if (const auto* Owned = LivingControls.Find(Pawn))
        for (const auto& C : *Owned)
            if (C.Tag == VelrathGameplayTags::Effect_Slow)
                Multiplier = FMath::Min(Multiplier, C.SlowMultiplier);
    Pawn->GetVelrathCharacterMovement()->SetAuthoritativeSlowMultiplier(Multiplier);
}

void UVelrathCombatClockSubsystem::CancelLivingControls(AVelrathCharacter* Pawn, uint64 FirstUnusedTick)
{
    TArray<FOwnedControl> Removed;
    LivingControls.RemoveAndCopyValue(Pawn, Removed);
    if (auto* Ledger = StaggerLedgers.Find(Pawn)) Ledger->DropReservations(FirstUnusedTick);
#if WITH_DEV_AUTOMATION_TESTS
    if (IsValid(Pawn) && Pawn->GetVelrathCharacterMovement()->IsKnockbackActive())
        Pawn->GetVelrathCharacterMovement()->PhysicalTerminationForTest = Pawn->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Life_Dead) ? TEXT("Death") : TEXT("Retirement");
#endif
    if (IsValid(Pawn)) Pawn->GetVelrathCharacterMovement()->StopAuthoritativeKnockback();
    if (IsValid(Pawn)) Pawn->GetVelrathCharacterMovement()->SetAuthoritativeSlowMultiplier(1.f);
    if (IsValid(Pawn))
        for (const auto& Control : Removed)
            Pawn->GetAbilitySystemComponent()->RemoveActiveGameplayEffect(Control.Effect);
}

void UVelrathCombatClockSubsystem::ExpireLivingControls(uint64 Tick)
{
    const auto Copy = LivingControls;
    for (const auto& Pair : Copy)
    {
        auto* Pawn = Pair.Key.Get();
        if (!IsResourcePawnEligible(Pawn)) { CancelLivingControls(Pawn, Tick); continue; }
        TArray<FActiveGameplayEffectHandle> Removed;
        if (auto* Owned = LivingControls.Find(Pair.Key))
            Owned->RemoveAll([&](const auto& C) { if (C.EndTick > Tick) return false; if (C.Tag == VelrathGameplayTags::Effect_Knockback) Pawn->GetVelrathCharacterMovement()->StopAuthoritativeKnockback(); Removed.Add(C.Effect); return true; });
        for (auto Handle : Removed) Pawn->GetAbilitySystemComponent()->RemoveActiveGameplayEffect(Handle);
        RecomputeSlow(Pawn);
    }
    for (auto& Pair : StaggerLedgers) Pair.Value.Age(Tick);
}

void UVelrathCombatClockSubsystem::FinalizeControlIntents(uint64 Tick)
{
    // Detach before GAS callbacks: reentrant submissions cannot reopen this group.
    auto Intents = MoveTemp(ControlIntents);
    ControlIntents.Reset();
    Intents.Sort([](const auto& A, const auto& B) {
        if (A.TargetId != B.TargetId) return A.TargetId < B.TargetId;
        if (A.SourceId != B.SourceId) return A.SourceId < B.SourceId;
        return A.ActionId < B.ActionId;
    });
    TSet<uint64> StaggerGroups, FlinchGroups, KnockbackGroups;
    for (const auto& I : Intents)
    {
        auto* Pawn = I.Target.Get();
        if (I.Tick != Tick || GetCombatActorId(Pawn) != I.TargetId || !IsResourcePawnEligible(Pawn)) continue;
        if (I.Tag == VelrathGameplayTags::Effect_Knockback)
        {
            if (KnockbackGroups.Contains(I.TargetId)) continue;
            const FVector* Source = ControlSnapshotCenters.Find(I.SourceId);
            const FVector* Target = ControlSnapshotCenters.Find(I.TargetId);
            if (!Source || !Target) continue;
            FVector Direction = *Target - *Source; Direction.Z = 0;
            if (Direction.ContainsNaN() || Direction.SizeSquared() <= UE_SMALL_NUMBER) continue;
            KnockbackGroups.Add(I.TargetId);
            auto& Owned = LivingControls.FindOrAdd(Pawn);
            if (Owned.ContainsByPredicate([](const auto& C) { return C.Tag == VelrathGameplayTags::Effect_Knockback; })) continue;
            if (Pawn->GetVelrathCharacterMovement()->StartAuthoritativeKnockback(Direction))
                Owned.Add({I.Tag, Tick + 13, {}, I.SourceId, I.ActionId});
            continue;
        }
        const bool bSlow = I.Tag == VelrathGameplayTags::Effect_Slow;
        const bool bStagger = I.Tag == VelrathGameplayTags::State_Control_Stagger;
        auto& Groups = bStagger ? StaggerGroups : FlinchGroups;
        if (!bSlow && Groups.Contains(I.TargetId)) continue;
        if (!bSlow) Groups.Add(I.TargetId);
        const uint64 Start = Tick + 1;
        int32 MaximumBase = I.StaggerBaseTicks;
        if (bStagger)
            for (const auto& Other : Intents)
                if (Other.Tick == Tick && Other.TargetId == I.TargetId && Other.Tag == I.Tag)
                    MaximumBase = FMath::Max(MaximumBase, Other.StaggerBaseTicks);
        const int32 Duration = bStagger ? StaggerLedgers.FindOrAdd(Pawn).Admit(Start, MaximumBase) : (bSlow ? 60 : 6);
        if (!Duration) continue;
        auto& Owned = LivingControls.FindOrAdd(Pawn);
        auto* Existing = Owned.FindByPredicate([&](const auto& C) { return C.Tag == I.Tag && (!bSlow || (C.SourceId == I.SourceId && C.ApplicationId == I.ActionId)); });
        const uint64 End = bSlow && I.SlowEndTick ? I.SlowEndTick : Start + Duration;
        if (bSlow && I.SlowEndTick == Start)
        {
            if (Existing && Existing->SlowMultiplier == .75f)
            {
                const auto Handle = Existing->Effect;
                Owned.RemoveAll([&](const auto& C) { return C.Effect == Handle; });
                Pawn->GetAbilitySystemComponent()->RemoveActiveGameplayEffect(Handle);
                RecomputeSlow(Pawn);
            }
            continue;
        }
        // A persistent application cannot switch between Generic and Rift profiles.
        const float Multiplier = I.SlowEndTick ? .75f : .70f;
        if (bSlow && Existing && Existing->SlowMultiplier != Multiplier) continue;
        if (Existing) { Existing->EndTick = FMath::Max(Existing->EndTick, End); continue; }
        // Reserve ownership before applying GAS callbacks.
        Owned.Add({I.Tag, End, {}, I.SourceId, I.ActionId, bSlow ? Multiplier : 1.f});
        auto* ASC = Pawn->GetAbilitySystemComponent();
        FGameplayEffectSpec Spec(GetDefault<UVelrathControlEffect>(), ASC->MakeEffectContext(), 1.f);
        Spec.DynamicGrantedTags.AddTag(I.Tag);
        const auto Handle = ASC->ApplyGameplayEffectSpecToSelf(Spec);
        auto* Current = LivingControls.Find(Pawn);
        auto* Entry = Current ? Current->FindByPredicate([&](const auto& C) { return C.Tag == I.Tag && (!bSlow || (C.SourceId == I.SourceId && C.ApplicationId == I.ActionId)); }) : nullptr;
        if (!Entry) { ASC->RemoveActiveGameplayEffect(Handle); continue; }
        Entry->Effect = Handle;
        if (bSlow) { RecomputeSlow(Pawn); continue; }
        FGameplayTagContainer Filter(I.Tag);
        ASC->CancelAbilities(&Filter);
        if (I.Tag == VelrathGameplayTags::State_Control_Flinch)
        {
            TArray<FGameplayAbilitySpecHandle> Cancel;
            for (const auto& AbilitySpec : ASC->GetActivatableAbilities())
                if (const auto* Ability = Cast<UVelrathCombatGameplayAbility>(AbilitySpec.Ability);
                    Ability && Ability->IsInterruptibleByFlinch() && AbilitySpec.IsActive()) Cancel.Add(AbilitySpec.Handle);
            for (auto AbilityHandle : Cancel) ASC->CancelAbilityHandle(AbilityHandle);
        }
    }
}

uint64 UVelrathCombatClockSubsystem::GetFirstUnusedControlTick() const
{
    if (bDispatching) return LastSealedBatch && LastSealedBatch->CombatTick == DispatchTick ? DispatchTick + 1 : DispatchTick;
    return GetCurrentTick() + 1;
}

void UVelrathCombatClockSubsystem::NotifyKnockbackTerminated(AVelrathCharacter* Pawn)
{
    if (!IsValid(Pawn) || !Pawn->HasAuthority()) return;
    if (auto* Owned = LivingControls.Find(Pawn))
        Owned->RemoveAll([](const auto& C) { return C.Tag == VelrathGameplayTags::Effect_Knockback; });
}

#if WITH_DEV_AUTOMATION_TESTS
bool UVelrathCombatClockSubsystem::HasKnockbackControlForTest(AVelrathCharacter* Pawn) const
{
    const auto* Owned = LivingControls.Find(Pawn);
    return Owned && Owned->ContainsByPredicate([](const auto& C) { return C.Tag == VelrathGameplayTags::Effect_Knockback; });
}
#endif
