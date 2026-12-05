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
    virtual bool ClientUpdatePositionAfterServerUpdate() override;
    virtual void ClientHandleMoveResponse(const FCharacterMoveResponseDataContainer& Response) override;
    int32 ReceivedCorrectionsForTest = 0;
    int32 ReceivedSourceCorrectionsForTest = 0;
    bool HasSourceMappingForTest(uint16 ServerId, uint16 LocalId) const;
    FGuid GetLastEndedKnockbackForTest() const { return LastEndedKnockback; }
    int32 CountKnockbackSourcesForTest() const;
    FString PhysicalTerminationForTest = TEXT("ClockExpiry");
    double TerminationTravelForTest = 0.;
    FString ReplayScenarioForTest;
    FString AuthorityTerminationForTest = TEXT("Unknown");
    TArray<FString> MoveProvenanceForTest;
    float ReplayTimestampForTest = -1.f;
    int32 ActualStaleMovesForTest = 0;
    int32 ReplayViolationsForTest = 0;

    int32 InactiveSavedSourceReplaysForTest = 0;
    int32 SourceResurrectionsForTest = 0;
    int32 ReplayedCorrectionsForTest = 0;
    int32 ActiveKnockbackCorrectionsForTest = 0;
    void PerformKnockbackMovementForTest(float Delta) { PerformMovement(Delta); }
#endif
    bool StartAuthoritativeKnockback(const FVector& Direction);
    void StopAuthoritativeKnockback();
    bool IsKnockbackActive() const;
    virtual void UpdateBasedMovement(float DeltaSeconds) override;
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

    FGuid LastEndedKnockback;
    bool IsCanonicalBlockMovementActive() const;
    bool IsCanonicalAttackMovementActive() const;
    void SetSavedMoveAttackState(bool bNewAttackState);

    UPROPERTY(Replicated)
    float SlowMultiplier = 1.f;
    bool bUpdatingMovementBase = false;
    bool bHasSavedSlowState = false;
    float SavedSlowMultiplier = 1.f;

    bool bHasSavedBlockState = false;
    bool bSavedBlockState = false;
    uint8 bWantsToSprint : 1;
    uint8 bHasSavedMoveAttackState : 1;
    uint8 bSavedMoveAttackState : 1;
};
