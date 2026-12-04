#include "Abilities/VelrathCombatGameplayAbility.h"

#include "Abilities/VELRATHGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "Combat/VelrathCombatClockSubsystem.h"
#include "Combat/VelrathCombatQueryComponent.h"
#include "Player/VelrathCharacter.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarHitQueryDebug(TEXT("velrath.Combat.HitQueryDebug"), 0, TEXT("Server Active query counters"), ECVF_Cheat);

namespace
{
bool IsKnownActionState(const FGameplayTag StateTag)
{
    return StateTag.MatchesTagExact(VelrathGameplayTags::State_Combat_LightAttack) ||
        StateTag.MatchesTagExact(VelrathGameplayTags::State_Combat_HeavyAttack) ||
        StateTag.MatchesTagExact(VelrathGameplayTags::State_Combat_Block) ||
        StateTag.MatchesTagExact(VelrathGameplayTags::State_Combat_Parry) ||
        StateTag.MatchesTagExact(VelrathGameplayTags::State_Combat_Dodge) ||
        StateTag.MatchesTagExact(VelrathGameplayTags::State_Combat_AbilityCast) ||
        StateTag.MatchesTagExact(VelrathGameplayTags::State_Combat_EchoCast);
}
}

bool FVelrathCombatTickWindow::IsValid() const
{
    return StartTick >= 0 && EndTick > StartTick;
}

bool FVelrathCombatTickWindow::Contains(const uint64 InLocalTick) const
{
    return IsValid() &&
        InLocalTick >= static_cast<uint64>(StartTick) &&
        InLocalTick < static_cast<uint64>(EndTick);
}

bool FVelrathCombatTimingDefinition::IsValid() const
{
    if (TotalTicks <= 0 || !ActiveWindow.IsValid() || ActiveWindow.EndTick > TotalTicks)
    {
        return false;
    }

    for (const FVelrathCombatCancelWindow& CancelWindow : CancelWindows)
    {
        if (!IsKnownActionState(CancelWindow.TargetActionState) ||
            !CancelWindow.Window.IsValid() ||
            CancelWindow.Window.EndTick > TotalTicks)
        {
            return false;
        }
    }

    return true;
}

EVelrathCombatActionPhase FVelrathCombatTimingDefinition::GetPhase(const uint64 InLocalTick) const
{
    if (!IsValid() || (!bSustained && InLocalTick >= static_cast<uint64>(TotalTicks)))
    {
        return EVelrathCombatActionPhase::End;
    }
    if (InLocalTick < static_cast<uint64>(ActiveWindow.StartTick))
    {
        return EVelrathCombatActionPhase::Startup;
    }
    if (bSustained || InLocalTick < static_cast<uint64>(ActiveWindow.EndTick))
    {
        return EVelrathCombatActionPhase::Active;
    }
    return EVelrathCombatActionPhase::Recovery;
}

bool FVelrathCombatTimingDefinition::AllowsCancel(
    const FGameplayTag TargetActionState,
    const uint64 InLocalTick) const
{
    if (!IsValid() || !TargetActionState.IsValid())
    {
        return false;
    }

    for (const FVelrathCombatCancelWindow& CancelWindow : CancelWindows)
    {
        if (CancelWindow.TargetActionState.MatchesTagExact(TargetActionState) &&
            CancelWindow.Window.Contains(InLocalTick))
        {
            return true;
        }
    }
    return false;
}

UVelrathCombatGameplayAbility::UVelrathCombatGameplayAbility()
{
    InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;

    // Living actions start from the canonical controllable baseline. Authored
    // action-to-action cancels are added only by their owning timed abilities.
    ActivationRequiredTags.AddTag(VelrathGameplayTags::State_Combat_Locomotion);
    ActivationBlockedTags.AddTag(VelrathGameplayTags::State_Control_Stagger);
    ActivationBlockedTags.AddTag(VelrathGameplayTags::State_Control_GuardBreak);
    ActivationBlockedTags.AddTag(VelrathGameplayTags::State_Life_Dead);
    ActivationBlockedTags.AddTag(VelrathGameplayTags::State_Life_Respawn);
}

void UVelrathCombatGameplayAbility::ConfigureCombatState(
    const FGameplayTag InCombatStateTag,
    const bool bInterruptibleByStagger,
    const bool bInterruptibleByGuardBreak, const bool bInterruptibleByFlinch)
{
    check(InCombatStateTag.IsValid());
    check(IsKnownActionState(InCombatStateTag));

    CombatStateTag = InCombatStateTag;
    bFlinchInterruptible = bInterruptibleByFlinch;

    ActivationOwnedTags.Reset();
    ActivationOwnedTags.AddTag(InCombatStateTag);

    FGameplayTagContainer AssetTags = GetAssetTags();
    if (bInterruptibleByStagger)
    {
        AssetTags.AddTag(VelrathGameplayTags::State_Control_Stagger);

    }
    if (bInterruptibleByGuardBreak)
    {
        AssetTags.AddTag(VelrathGameplayTags::State_Control_GuardBreak);
    }
    if (bInterruptibleByFlinch)
    {
        AssetTags.AddTag(VelrathGameplayTags::State_Control_Flinch);
        ActivationBlockedTags.AddTag(VelrathGameplayTags::State_Control_Flinch);
    }
    SetAssetTags(AssetTags);
}

void UVelrathCombatGameplayAbility::ConfigureCombatTiming(
    const FVelrathCombatTimingDefinition& InTimingDefinition)
{
    TimingDefinition = InTimingDefinition;
}

void UVelrathCombatGameplayAbility::ActivateAbility(
    const FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* ActorInfo,
    const FGameplayAbilityActivationInfo ActivationInfo,
    const FGameplayEventData* TriggerEventData)
{
    if (TimingDefinition.TotalTicks == 0 || ActorInfo == nullptr || !ActorInfo->IsNetAuthority())
    {
        return;
    }

    UWorld* World = ActorInfo->OwnerActor.IsValid() ? ActorInfo->OwnerActor->GetWorld() : nullptr;
    UVelrathCombatClockSubsystem* ClockSubsystem =
        World != nullptr ? World->GetSubsystem<UVelrathCombatClockSubsystem>() : nullptr;
    if (ClockSubsystem == nullptr || !ClockSubsystem->IsGameplayClockActive() || !TimingDefinition.IsValid() ||
        ClockSubsystem->GetCombatActorId(Cast<AVelrathCharacter>(GetAvatarActorFromActorInfo())) == 0)
    {
        PendingEndReason = EVelrathCombatActionEndReason::InvalidTiming;
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    const uint64 NewActionInstanceId = ClockSubsystem->AllocateActionInstanceId();
    if (NewActionInstanceId == 0 || !StartCombatTiming(ClockSubsystem->GetCurrentTick(), NewActionInstanceId))
    {
        PendingEndReason = EVelrathCombatActionEndReason::InvalidTiming;
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    BoundClockSubsystem = ClockSubsystem;
    ClockSubsystem->RegisterAction(this);
}

void UVelrathCombatGameplayAbility::EndAbility(
    const FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* ActorInfo,
    const FGameplayAbilityActivationInfo ActivationInfo,
    const bool bReplicateEndAbility,
    const bool bWasCancelled)
{
    if (PendingEndReason != EVelrathCombatActionEndReason::None)
    {
        LastEndReason = PendingEndReason;
    }
    else if (bWasCancelled)
    {
        LastEndReason = EVelrathCombatActionEndReason::Interrupted;
    }
    else
    {
        LastEndReason = EVelrathCombatActionEndReason::Completed;
    }

    StopCombatTiming();
    PendingEndReason = EVelrathCombatActionEndReason::None;
    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

bool UVelrathCombatGameplayAbility::IsCancelTransitionAllowed(
    const FGameplayTag TargetActionState) const
{
    return bCombatTimingActive &&
        CurrentActorInfo != nullptr &&
        CurrentActorInfo->IsNetAuthority() &&
        TimingDefinition.AllowsCancel(TargetActionState, LocalTick);
}

bool UVelrathCombatGameplayAbility::TryActivateCancelTransition(
    const FGameplayAbilitySpecHandle TargetAbilityHandle)
{
    UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponentFromActorInfo();
    FGameplayAbilitySpec* TargetSpec = AbilitySystem != nullptr
        ? AbilitySystem->FindAbilitySpecFromHandle(TargetAbilityHandle)
        : nullptr;
    const UVelrathCombatGameplayAbility* TargetAbility = TargetSpec != nullptr
        ? Cast<UVelrathCombatGameplayAbility>(TargetSpec->Ability)
        : nullptr;
    if (TargetAbility == nullptr || TargetSpec->IsActive() ||
        !IsCancelTransitionAllowed(TargetAbility->GetCombatStateTag()))
    {
        return false;
    }

    if (!TryEndForCancelTransition(TargetAbility->GetCombatStateTag())) return false;
    return AbilitySystem->TryActivateAbility(TargetAbilityHandle);
}

bool UVelrathCombatGameplayAbility::StartCombatTiming(
    const uint64 InStartTick,
    const uint64 InActionInstanceId)
{
    if (bCombatTimingActive || InActionInstanceId == 0 || !TimingDefinition.IsValid())
    {
        return false;
    }

    PreviousAttacker.Reset();
    PreviousTargets.Reset();
    QueryAction = {};
    HitQueryCount = 0;
    RegisteredHitTargets.Reset();
    ActionInstanceId = InActionInstanceId;
    StartTick = InStartTick;
    LocalTick = 0;
    LastProcessedTick = 0;
    bHasProcessedTick = false;
    bCombatTimingActive = true;
    LastEndReason = EVelrathCombatActionEndReason::None;
    CombatPhase = TimingDefinition.GetPhase(0);
    OnCombatPhaseChanged(EVelrathCombatActionPhase::End, CombatPhase, StartTick);
    // Query collection is separated from phase advancement by the clock snapshot barrier.
    LastProcessedTick = StartTick;
    bHasProcessedTick = true;
    return true;
}

void UVelrathCombatGameplayAbility::ProcessCombatTick(const uint64 TickIndex)
{
    if (!bCombatTimingActive || TickIndex < StartTick ||
        (bHasProcessedTick && TickIndex <= LastProcessedTick))
    {
        return;
    }

    LastProcessedTick = TickIndex;
    bHasProcessedTick = true;
    LocalTick = TickIndex - StartTick;

    const EVelrathCombatActionPhase NewPhase = TimingDefinition.GetPhase(LocalTick);
    if (NewPhase != CombatPhase)
    {
        const EVelrathCombatActionPhase PreviousPhase = CombatPhase;
        CombatPhase = NewPhase;
        OnCombatPhaseChanged(PreviousPhase, NewPhase, TickIndex);
    }

    if (NewPhase == EVelrathCombatActionPhase::End)
    {
        PendingEndReason = EVelrathCombatActionEndReason::Completed;
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
        return;
    }

    // All actions advance before the clock captures and queries this tick.
}

void UVelrathCombatGameplayAbility::StopCombatTiming()
{
    PreviousAttacker.Reset();
    PreviousTargets.Reset();
    RegisteredHitTargets.Reset();
    if (UVelrathCombatClockSubsystem* ClockSubsystem = BoundClockSubsystem.Get();
        ClockSubsystem != nullptr)
    {
        ClockSubsystem->UnregisterAction(this);
    }

    BoundClockSubsystem.Reset();
    bCombatTimingActive = false;
    bHasProcessedTick = false;
    CombatPhase = EVelrathCombatActionPhase::End;
}

EVelrathHitRegistrationResult UVelrathCombatGameplayAbility::TryRegisterHitTarget(
    const uint64 ExpectedActionInstanceId, AActor* Target)
{
    const AActor* Avatar = CurrentActorInfo != nullptr ? CurrentActorInfo->AvatarActor.Get() : nullptr;
    if (CurrentActorInfo == nullptr || !CurrentActorInfo->IsNetAuthority() ||
        !IsValid(Avatar) || !Avatar->HasAuthority() || !IsActive() ||
        !bCombatTimingActive || ActionInstanceId == 0 || ExpectedActionInstanceId != ActionInstanceId ||
        !IsValid(Target) || Target->IsActorBeingDestroyed() || Target == Avatar)
    {
        return EVelrathHitRegistrationResult::Rejected;
    }

    for (auto It = RegisteredHitTargets.CreateIterator(); It; ++It)
    {
        if (!It->IsValid())
        {
            It.RemoveCurrent();
        }
    }
    const TWeakObjectPtr<AActor> Identity(Target);
    if (RegisteredHitTargets.Contains(Identity))
    {
        return EVelrathHitRegistrationResult::Duplicate;
    }
    RegisteredHitTargets.Add(Identity);
    return EVelrathHitRegistrationResult::Accepted;
}

void UVelrathCombatGameplayAbility::OnCombatPhaseChanged(
    EVelrathCombatActionPhase PreviousPhase,
    EVelrathCombatActionPhase NewPhase,
    uint64 BoundaryTick)
{
#if !UE_BUILD_SHIPPING
    if (NewPhase == EVelrathCombatActionPhase::Active)
    {
        const auto* Character = Cast<AVelrathCharacter>(GetAvatarActorFromActorInfo());
        if (Character && Character->HasAuthority() && Character->GetCombatQuery())
        {
            Character->GetCombatQuery()->DebugDrawAttackPreview(AttackShape);
        }
    }
#endif
}

void UVelrathCombatGameplayAbility::CollectCombatHits(uint64 TickIndex, const FGuid& Epoch,
    const TArray<FVelrathCombatPawnSnapshot>& Snapshot, TArray<FVelrathPendingCombatHit>& Pending)
{
    using namespace VelrathCombatGeometry;
    auto* Character = Cast<AVelrathCharacter>(GetAvatarActorFromActorInfo());
    if (!bCombatTimingActive || !IsActive() || !Character || !Character->HasAuthority() ||
        !CurrentActorInfo || !CurrentActorInfo->IsNetAuthority() ||
        !TimingDefinition.ActiveWindow.Contains(LocalTick) || !AttackShape.IsValid()) return;
    const auto* Source = Snapshot.FindByPredicate([Character](const auto& S) { return S.Actor.Get() == Character; });
    auto* Query = Character->GetCombatQuery();
    if (!Source || !Query) { PreviousAttacker.Reset(); PreviousTargets.Reset(); return; }
    if (QueryAction.ActionId != ActionInstanceId || QueryEpoch != Epoch)
    {
        PreviousAttacker.Reset(); PreviousTargets.Reset(); QueryEpoch = Epoch;
        QueryAction = {}; QueryAction.ActionId = ActionInstanceId;
        QueryAction.StartTick = StartTick; QueryAction.Shape = AttackShape;
        QueryAction.FrozenYaw = Source->Yaw;
    }
    TArray<FVelrathGeometryCandidate> Candidates;
    TMap<TWeakObjectPtr<AActor>, FSample> CurrentTargets;
    for (const auto& Target : Snapshot)
    {
        if (Target.Actor == Source->Actor) continue;
        FVelrathGeometryCandidate Candidate;
        Candidate.Target = Target.Actor.Get(); Candidate.Current = Target.Geometry;
        if (const auto* Previous = PreviousTargets.Find(Target.Actor.Get())) Candidate.Previous = *Previous;
        CurrentTargets.Add(Target.Actor.Get(), Candidate.Current); Candidates.Add(Candidate);
    }
    TArray<FVelrathGeometryResult> Results;
    if (!Query->Evaluate(QueryAction, Source->Geometry, PreviousAttacker, Candidates, Results)) return;
    ++HitQueryCount;
    for (const auto& Result : Results)
    {
        if (!Result.bIntersects) continue;
        const auto* Target = Snapshot.FindByPredicate([&Result](const auto& S) { return S.Actor.Get() == Result.Target; });
        if (!Target) continue;
        FVelrathPendingCombatHit Contact;
        Contact.Ability = this;
        auto& Hit = Contact.Result;
        Hit.CombatTick = TickIndex; Hit.AttackerCombatId = Source->CombatActorId;
        Hit.ActionInstanceId = ActionInstanceId; Hit.TargetCombatId = Target->CombatActorId;
        Hit.ActionStartTick = StartTick; Hit.LocalTick = LocalTick;
        Hit.AttackType = CombatStateTag; Hit.AttackShape = AttackShape; Hit.FrozenYaw = QueryAction.FrozenYaw;
        Hit.Source = *Source; Hit.Target = *Target;
        Pending.Add(MoveTemp(Contact));
    }
    PreviousAttacker = Source->Geometry; PreviousTargets = MoveTemp(CurrentTargets);
#if !UE_BUILD_SHIPPING
    if (CVarHitQueryDebug.GetValueOnGameThread() != 0)
        UE_LOG(LogTemp, Display, TEXT("HitQuery action=%llu LocalTick=%llu queries=%d candidates=%d (registration deferred to batch)"),
            ActionInstanceId, LocalTick, HitQueryCount, Candidates.Num());
#endif
}

void UVelrathCombatGameplayAbility::OnCombatTickResolved(uint64 TickIndex, uint64 InLocalTick)
{
#if WITH_DEV_AUTOMATION_TESTS
    // Existing isolated geometry/timing fixtures have no gameplay clock. Production
    // always uses the shared snapshot/barriers in DispatchCombatTick.
    auto* Character = Cast<AVelrathCharacter>(GetAvatarActorFromActorInfo());
    if (!Character) return;
    TArray<FVelrathCombatPawnSnapshot> Snapshot;
    for (TActorIterator<AVelrathCharacter> It(Character->GetWorld()); It; ++It)
    {
        auto* Target = *It;
        if (!IsValid(Target) || Target->IsActorBeingDestroyed() || !Target->GetCombatQuery() ||
            Target->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Life_Dead)) continue;
        FVelrathCombatPawnSnapshot Entry; Entry.Actor = Target;
        Entry.Yaw = Target->GetActorRotation().Yaw;
        if (Target->GetCombatQuery()->CaptureSample(0, TickIndex, 0, false, Entry.Geometry)) Snapshot.Add(Entry);
    }
    TArray<FVelrathPendingCombatHit> Pending;
    CollectCombatHits(TickIndex, FGuid(), Snapshot, Pending);
    for (const auto& Contact : Pending) TryRegisterHitTarget(ActionInstanceId, Contact.Result.Target.Actor.Get());
#endif
}

bool UVelrathCombatGameplayAbility::StartCombatTimingForTest(
    const uint64 InStartTick,
    const uint64 InActionInstanceId)
{
    const bool bStarted = StartCombatTiming(InStartTick, InActionInstanceId);
    if (bStarted) OnCombatTickResolved(InStartTick, 0);
    return bStarted;
}

void UVelrathCombatGameplayAbility::ProcessCombatTickForTest(const uint64 TickIndex)
{
    const bool bNewTick = bCombatTimingActive && TickIndex >= StartTick && (!bHasProcessedTick || TickIndex > LastProcessedTick);
    ProcessCombatTick(TickIndex);
    if (bNewTick && bCombatTimingActive) OnCombatTickResolved(TickIndex, LocalTick);
}

bool UVelrathCombatGameplayAbility::TryEndForCancelTransition(FGameplayTag TargetActionState)
{
    if (!IsCancelTransitionAllowed(TargetActionState)) return false;
    PendingEndReason = EVelrathCombatActionEndReason::NormalCancel;
    EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
    return true;
}

bool UVelrathCombatGameplayAbility::CanActivateAbility(FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
    const FGameplayTagContainer* TargetTags, FGameplayTagContainer* RelevantTags) const
{
    // Existing Blueprint defaults can serialize an older ActivationBlockedTags container.
    if (bFlinchInterruptible && ActorInfo &&
        ActorInfo->AbilitySystemComponent.IsValid() && ActorInfo->AbilitySystemComponent->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_Flinch)) return false;
    return Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, RelevantTags);
}
