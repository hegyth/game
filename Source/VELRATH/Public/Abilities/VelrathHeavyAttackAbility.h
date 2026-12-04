#pragma once

#include "Abilities/VelrathCombatGameplayAbility.h"
#include "VelrathHeavyAttackAbility.generated.h"

/** Server-authoritative zero-cost Heavy Attack action for CMB-005. */
UCLASS()
class VELRATH_API UVelrathHeavyAttackAbility final : public UVelrathCombatGameplayAbility
{
    GENERATED_BODY()

public:
    UVelrathHeavyAttackAbility();
};
