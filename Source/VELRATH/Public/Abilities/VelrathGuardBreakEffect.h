#pragma once
#include "GameplayEffect.h"
#include "VelrathGuardBreakEffect.generated.h"

/** Stable native definition for replicated, combat-clock-owned GuardBreak. */
UCLASS()
class VELRATH_API UVelrathGuardBreakEffect : public UGameplayEffect
{
    GENERATED_BODY()
public:
    UVelrathGuardBreakEffect();
};
