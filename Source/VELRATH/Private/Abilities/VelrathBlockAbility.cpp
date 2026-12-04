#include "Abilities/VelrathBlockAbility.h"
#include "Abilities/VELRATHGameplayTags.h"
#include "Abilities/Tasks/AbilityTask_WaitInputRelease.h"
#include "AbilitySystemComponent.h"
#include "Attributes/VelrathAttributeSet.h"

UVelrathBlockAbility::UVelrathBlockAbility()
{
    AttackShape = {0, 0};
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
    ActivationRequiredTags.Reset();
    for (auto Tag : TArray<FGameplayTag>{VelrathGameplayTags::State_Combat_Block, VelrathGameplayTags::State_Combat_Parry,
        VelrathGameplayTags::State_Combat_Dodge, VelrathGameplayTags::State_Combat_AbilityCast,
        VelrathGameplayTags::State_Combat_EchoCast}) ActivationBlockedTags.AddTag(Tag);
    ConfigureCombatState(VelrathGameplayTags::State_Combat_Block, true, true, true);
    auto Tags = GetAssetTags();
    Tags.AddTag(VelrathGameplayTags::Ability_Block);
    Tags.AddTag(VelrathGameplayTags::Input_Ability_Block);
    SetAssetTags(Tags);
    FVelrathCombatTimingDefinition Timing;
    Timing.ActiveWindow = {3, MAX_int32};
    Timing.TotalTicks = MAX_int32;
    Timing.bSustained = true;
    ConfigureCombatTiming(Timing);
}

void UVelrathBlockAbility::ActivateAbility(FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* ActorInfo, FGameplayAbilityActivationInfo ActivationInfo,
    const FGameplayEventData* TriggerEventData)
{
    if (ActorInfo && ActorInfo->IsNetAuthority())
    {
        auto* ASC = ActorInfo->AbilitySystemComponent.Get();
        TArray<FGameplayAbilitySpecHandle> Cancels;
        for (const auto& Spec : ASC->GetActivatableAbilities())
            if (Spec.IsActive() && Spec.Handle != Handle)
                if (const auto* Action = Cast<UVelrathCombatGameplayAbility>(Spec.GetPrimaryInstance());
                    Action && Action->IsCancelTransitionAllowed(VelrathGameplayTags::State_Combat_Block))
                    Cancels.Add(Spec.Handle);
        for (auto Cancel : Cancels)
            if (auto* Spec=ASC->FindAbilitySpecFromHandle(Cancel))
                if (auto* Action=Cast<UVelrathCombatGameplayAbility>(Spec->GetPrimaryInstance()))
                    Action->TryEndForCancelTransition(VelrathGameplayTags::State_Combat_Block);
    }
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
    if (!IsActive()) return;
    auto* Release = UAbilityTask_WaitInputRelease::WaitInputRelease(this, true);
    Release->OnRelease.AddDynamic(this, &ThisClass::OnReleased);
    Release->ReadyForActivation();
}

void UVelrathBlockAbility::OnReleased(float HeldSeconds)
{
    EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

bool UVelrathBlockAbility::CanActivateAbility(FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
    const FGameplayTagContainer* TargetTags, FGameplayTagContainer* RelevantTags) const
{
    if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, RelevantTags)) return false;
    auto* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
    if (!ASC || ASC->GetNumericAttribute(UVelrathAttributeSet::GetStaminaAttribute()) <= 0.f) return false;
    if (ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Locomotion)) return true;
    for (const auto& Spec : ASC->GetActivatableAbilities())
        if (Spec.IsActive())
            if (const auto* Action = Cast<UVelrathCombatGameplayAbility>(Spec.GetPrimaryInstance()); Action &&
                (Action->GetCombatStateTag() == VelrathGameplayTags::State_Combat_LightAttack ||
                 Action->GetCombatStateTag() == VelrathGameplayTags::State_Combat_HeavyAttack))
                return !ActorInfo->IsNetAuthority() || Action->IsCancelTransitionAllowed(VelrathGameplayTags::State_Combat_Block);
    // ServerOnly attacks have no active owner instance. The server validates their exact window.
    return !ActorInfo->IsNetAuthority() &&
        (ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_LightAttack) ||
         ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_HeavyAttack));
}
