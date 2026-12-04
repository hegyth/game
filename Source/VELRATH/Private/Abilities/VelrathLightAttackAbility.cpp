#include "Abilities/VelrathLightAttackAbility.h"

#include "Abilities/VELRATHGameplayTags.h"

UVelrathLightAttackAbility::UVelrathLightAttackAbility()
{
    AttackShape = {240.0, 45.0};
    InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;

    ConfigureCombatState(VelrathGameplayTags::State_Combat_LightAttack, true, true, true);

    FGameplayTagContainer AssetTags = GetAssetTags();
    AssetTags.AddTag(VelrathGameplayTags::Ability_Attack_Light);
    AssetTags.AddTag(VelrathGameplayTags::Input_Ability_Attack_Light);
    SetAssetTags(AssetTags);

    FVelrathCombatTimingDefinition Timing;
    Timing.ActiveWindow = {12, 19};
    Timing.TotalTicks = 36;
    Timing.CancelWindows = {
        {VelrathGameplayTags::State_Combat_Dodge, {27, 36}},
        {VelrathGameplayTags::State_Combat_Block, {29, 36}},
    };
    ConfigureCombatTiming(Timing);
}
