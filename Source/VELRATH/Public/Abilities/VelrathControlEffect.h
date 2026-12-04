#pragma once
#include "GameplayEffect.h"
#include "VelrathControlEffect.generated.h"

/** Owned infinite control; only the authoritative Combat Clock expires it. */
UCLASS()
class VELRATH_API UVelrathControlEffect : public UGameplayEffect
{
    GENERATED_BODY()
public:
    UVelrathControlEffect();
};
