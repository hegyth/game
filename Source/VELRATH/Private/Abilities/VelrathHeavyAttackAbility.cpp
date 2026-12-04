#include "Abilities/VelrathHeavyAttackAbility.h"

#include "Abilities/VELRATHGameplayTags.h"

UVelrathHeavyAttackAbility::UVelrathHeavyAttackAbility()
{
    AttackShape = {300.0, 35.0};
    InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;

    ConfigureCombatState(VelrathGameplayTags::State_Combat_HeavyAttack, true, true, true);

    FGameplayTagContainer AssetTags = GetAssetTags();
    AssetTags.AddTag(VelrathGameplayTags::Ability_Attack_Heavy);
    AssetTags.AddTag(VelrathGameplayTags::Input_Ability_Attack_Heavy);
    SetAssetTags(AssetTags);

    FVelrathCombatTimingDefinition Timing;
    Timing.ActiveWindow = {22, 31};
    Timing.TotalTicks = 60;
    Timing.CancelWindows = {
        {VelrathGameplayTags::State_Combat_Dodge, {50, 60}},
        {VelrathGameplayTags::State_Combat_Block, {54, 60}},
    };
    ConfigureCombatTiming(Timing);
}
