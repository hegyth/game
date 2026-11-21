#pragma once

#include "Abilities/VelrathCombatGameplayAbility.h"
#include "VelrathLightAttackAbility.generated.h"

/** Server-authoritative zero-cost Light Attack action for CMB-004. */
UCLASS()
class VELRATH_API UVelrathLightAttackAbility final : public UVelrathCombatGameplayAbility
{
    GENERATED_BODY()

public:
    UVelrathLightAttackAbility();
};
