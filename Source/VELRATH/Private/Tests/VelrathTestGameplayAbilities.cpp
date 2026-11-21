#include "Tests/VelrathTestGameplayAbilities.h"

#include "Abilities/VELRATHGameplayTags.h"

UVelrathCombatStateTestAbility::UVelrathCombatStateTestAbility()
{
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
}

void UVelrathCombatStateTestAbility::ActivateAbility(
    const FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* ActorInfo,
    const FGameplayAbilityActivationInfo ActivationInfo,
    const FGameplayEventData* TriggerEventData)
{
    // GAS has already applied ActivationOwnedTags in PreActivate. Staying active
    // lets focused tests exercise cancellation and deterministic cleanup.
}

UVelrathLightStateTestAbility::UVelrathLightStateTestAbility()
{
    ConfigureCombatState(VelrathGameplayTags::State_Combat_LightAttack, true, true);
    FGameplayTagContainer AssetTags = GetAssetTags();
    AssetTags.AddTag(VelrathGameplayTags::Input_Ability_Attack_Light);
    SetAssetTags(AssetTags);
}

UVelrathHeavyStateTestAbility::UVelrathHeavyStateTestAbility()
{
    ConfigureCombatState(VelrathGameplayTags::State_Combat_HeavyAttack, false, true);
}

UVelrathBlockStateTestAbility::UVelrathBlockStateTestAbility()
{
    ConfigureCombatState(VelrathGameplayTags::State_Combat_Block, true, false);
}

UVelrathParryStateTestAbility::UVelrathParryStateTestAbility()
{
    ConfigureCombatState(VelrathGameplayTags::State_Combat_Parry, false, false);
}

UVelrathDodgeStateTestAbility::UVelrathDodgeStateTestAbility()
{
    ConfigureCombatState(VelrathGameplayTags::State_Combat_Dodge, true, true);
}

UVelrathAbilityCastStateTestAbility::UVelrathAbilityCastStateTestAbility()
{
    ConfigureCombatState(VelrathGameplayTags::State_Combat_AbilityCast, false, false);
}

UVelrathEchoCastStateTestAbility::UVelrathEchoCastStateTestAbility()
{
    ConfigureCombatState(VelrathGameplayTags::State_Combat_EchoCast, false, false);
}

namespace
{
FVelrathCombatTimingDefinition MakeLightTiming()
{
    FVelrathCombatTimingDefinition Timing;
    Timing.ActiveWindow = {12, 19};
    Timing.TotalTicks = 36;
    Timing.CancelWindows = {
        {VelrathGameplayTags::State_Combat_Dodge, {27, 36}},
        {VelrathGameplayTags::State_Combat_Block, {29, 36}},
    };
    return Timing;
}

FVelrathCombatTimingDefinition MakeHeavyTiming()
{
    FVelrathCombatTimingDefinition Timing;
    Timing.ActiveWindow = {22, 31};
    Timing.TotalTicks = 60;
    Timing.CancelWindows = {
        {VelrathGameplayTags::State_Combat_Dodge, {50, 60}},
        {VelrathGameplayTags::State_Combat_Block, {54, 60}},
    };
    return Timing;
}
}

UVelrathTimedLightTestAbility::UVelrathTimedLightTestAbility()
{
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
    ConfigureCombatState(VelrathGameplayTags::State_Combat_LightAttack, true, true);
    ConfigureCombatTiming(MakeLightTiming());
}

void UVelrathTimedLightTestAbility::ActivateAbility(
    FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* ActorInfo,
    FGameplayAbilityActivationInfo ActivationInfo,
    const FGameplayEventData* TriggerEventData)
{
    // Deterministic tests inject exact authoritative tick indices.
}

void UVelrathTimedLightTestAbility::OnCombatPhaseChanged(
    EVelrathCombatActionPhase PreviousPhase,
    const EVelrathCombatActionPhase NewPhase,
    const uint64 BoundaryTick)
{
    ObservedPhases.Add(NewPhase);
    ObservedBoundaryTicks.Add(BoundaryTick);
}

void UVelrathTimedLightTestAbility::OnCombatTickResolved(
    const uint64 TickIndex,
    uint64 InLocalTick)
{
    ResolvedTicks.Add(TickIndex);
}

UVelrathTimedHeavyTestAbility::UVelrathTimedHeavyTestAbility()
{
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
    ConfigureCombatState(VelrathGameplayTags::State_Combat_HeavyAttack, false, true);
    ConfigureCombatTiming(MakeHeavyTiming());
}

void UVelrathTimedHeavyTestAbility::ActivateAbility(
    FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* ActorInfo,
    FGameplayAbilityActivationInfo ActivationInfo,
    const FGameplayEventData* TriggerEventData)
{
    // Deterministic tests inject exact authoritative tick indices.
}
