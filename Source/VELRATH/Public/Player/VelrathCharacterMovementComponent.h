#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "VelrathCharacterMovementComponent.generated.h"

UCLASS()
class VELRATH_API UVelrathCharacterMovementComponent : public UCharacterMovementComponent
{
    GENERATED_BODY()

public:
    UVelrathCharacterMovementComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    void SetAuthoritativeSlowMultiplier(float Multiplier);
    float GetSlowMultiplier() const { return SlowMultiplier; }

#if WITH_DEV_AUTOMATION_TESTS
    void PerformKnockbackMovementForTest(float Delta) { PerformMovement(Delta); }
#endif
    bool StartAuthoritativeKnockback(const FVector& Direction);
    void StopAuthoritativeKnockback();
    bool IsKnockbackActive() const;
    virtual bool StepUp(const FVector& GravDir, const FVector& Delta, const FHitResult& Hit, FStepDownResult* OutStepDownResult = nullptr) override;
    virtual void OnMovementUpdated(float DeltaSeconds, const FVector& OldLocation, const FVector& OldVelocity) override;
    virtual bool MoveUpdatedComponentImpl(const FVector& Delta, const FQuat& NewRotation,
        bool bSweep, FHitResult* OutHit = nullptr, ETeleportType Teleport = ETeleportType::None) override;

    void SetWantsToSprint(bool bNewWantsToSprint);
    bool WantsToSprint() const { return bWantsToSprint; }

    virtual float GetMaxSpeed() const override;
    virtual void UpdateFromCompressedFlags(uint8 Flags) override;
    virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;

    bool IsBlockMovementActive() const;
    float CalculateBlockMaxSpeed(bool bMovingBackward) const;
    bool IsAttackMovementActive() const;
    bool IsMovingBackwardForSpeed() const;
    float CalculateAttackMaxSpeed(bool bMovingBackward) const;

private:
    UFUNCTION(Client, Reliable)
    void ClientConfirmKnockback(FGuid ApplicationId, FVector Force);
    UFUNCTION(Client, Reliable)
    void ClientEndKnockback(FGuid ApplicationId);
    friend class FSavedMove_Velrath;
    TSharedPtr<struct FVelrathKnockbackSource> GetKnockbackSource() const;

    bool IsCanonicalBlockMovementActive() const;
    bool IsCanonicalAttackMovementActive() const;
    void SetSavedMoveAttackState(bool bNewAttackState);

    UPROPERTY(Replicated)
    float SlowMultiplier = 1.f;
    bool bHasSavedSlowState = false;
    float SavedSlowMultiplier = 1.f;

    bool bHasSavedBlockState = false;
    bool bSavedBlockState = false;
    uint8 bWantsToSprint : 1;
    uint8 bHasSavedMoveAttackState : 1;
    uint8 bSavedMoveAttackState : 1;
};
