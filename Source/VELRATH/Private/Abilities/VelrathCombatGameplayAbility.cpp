#include "Abilities/VelrathCombatGameplayAbility.h"

#include "Abilities/VELRATHGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "Combat/VelrathCombatClockSubsystem.h"
#include "Engine/World.h"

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
    if (!IsValid() || InLocalTick >= static_cast<uint64>(TotalTicks))
    {
        return EVelrathCombatActionPhase::End;
    }
    if (InLocalTick < static_cast<uint64>(ActiveWindow.StartTick))
    {
        return EVelrathCombatActionPhase::Startup;
    }
    if (InLocalTick < static_cast<uint64>(ActiveWindow.EndTick))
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
    const bool bInterruptibleByGuardBreak)
{
    check(InCombatStateTag.IsValid());
    check(IsKnownActionState(InCombatStateTag));

    CombatStateTag = InCombatStateTag;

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
    if (ClockSubsystem == nullptr || !ClockSubsystem->IsGameplayClockActive() || !TimingDefinition.IsValid())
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
    CombatStepDelegateHandle = ClockSubsystem->OnCombatStep().AddUObject(
        this,
        &UVelrathCombatGameplayAbility::ProcessCombatTick);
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

    PendingEndReason = EVelrathCombatActionEndReason::NormalCancel;
    EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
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

    ActionInstanceId = InActionInstanceId;
    StartTick = InStartTick;
    LocalTick = 0;
    LastProcessedTick = 0;
    bHasProcessedTick = false;
    bCombatTimingActive = true;
    LastEndReason = EVelrathCombatActionEndReason::None;
    CombatPhase = TimingDefinition.GetPhase(0);
    OnCombatPhaseChanged(EVelrathCombatActionPhase::End, CombatPhase, StartTick);
    OnCombatTickResolved(StartTick, 0);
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

    OnCombatTickResolved(TickIndex, LocalTick);
}

void UVelrathCombatGameplayAbility::StopCombatTiming()
{
    if (UVelrathCombatClockSubsystem* ClockSubsystem = BoundClockSubsystem.Get();
        ClockSubsystem != nullptr && CombatStepDelegateHandle.IsValid())
    {
        ClockSubsystem->OnCombatStep().Remove(CombatStepDelegateHandle);
    }

    CombatStepDelegateHandle.Reset();
    BoundClockSubsystem.Reset();
    bCombatTimingActive = false;
    bHasProcessedTick = false;
    CombatPhase = EVelrathCombatActionPhase::End;
}

void UVelrathCombatGameplayAbility::OnCombatPhaseChanged(
    EVelrathCombatActionPhase PreviousPhase,
    EVelrathCombatActionPhase NewPhase,
    uint64 BoundaryTick)
{
}

void UVelrathCombatGameplayAbility::OnCombatTickResolved(uint64 TickIndex, uint64 InLocalTick)
{
}

bool UVelrathCombatGameplayAbility::StartCombatTimingForTest(
    const uint64 InStartTick,
    const uint64 InActionInstanceId)
{
    return StartCombatTiming(InStartTick, InActionInstanceId);
}

void UVelrathCombatGameplayAbility::ProcessCombatTickForTest(const uint64 TickIndex)
{
    ProcessCombatTick(TickIndex);
}
