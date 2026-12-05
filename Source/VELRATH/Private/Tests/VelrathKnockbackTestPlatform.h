#pragma once
#include "GameFramework/Actor.h"
#include "Components/BoxComponent.h"
#include "VelrathKnockbackTestPlatform.generated.h"

// Native fixture geometry exists identically on every network replica.
UCLASS(NotBlueprintable)
class AVelrathKnockbackTestPlatform : public AActor
{
    GENERATED_BODY()
public:
    FVector FixtureVelocity=FVector::ZeroVector;
    AVelrathKnockbackTestPlatform()
    {
        bReplicates=true;
        PrimaryActorTick.bCanEverTick=true;
        SetReplicateMovement(true);
        auto* Box=CreateDefaultSubobject<UBoxComponent>(TEXT("PlatformFloor"));
        SetRootComponent(Box);
        Box->SetMobility(EComponentMobility::Movable);
        Box->SetBoxExtent(FVector(1000,1000,20));
        Box->SetCollisionProfileName(TEXT("BlockAll"));
    }
    virtual void Tick(float DeltaSeconds) override
    {
        Super::Tick(DeltaSeconds);
        if (HasAuthority()) AddActorWorldOffset(FixtureVelocity*DeltaSeconds);
    }
};
