#pragma once
#include "Abilities/VelrathCombatGameplayAbility.h"
#include "VelrathBlockAbility.generated.h"

/** Predicted input lifetime; only the server clock authorizes protection. */
UCLASS()
class VELRATH_API UVelrathBlockAbility final : public UVelrathCombatGameplayAbility
{
    GENERATED_BODY()
public:
    UVelrathBlockAbility();
    virtual bool CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
        const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
        FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
    virtual void ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
        FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
private:
    UFUNCTION()
    void OnReleased(float HeldSeconds);
};
