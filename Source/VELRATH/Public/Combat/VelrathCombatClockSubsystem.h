#pragma once

#include "CoreMinimal.h"
#include "ActiveGameplayEffectHandle.h"
#include "Combat/VelrathCombatClock.h"
#include "Combat/VelrathStaggerLedger.h"
#include "Combat/VelrathCombatHitBatch.h"
#include "Combat/VelrathCombatDamage.h"
#include "Subsystems/WorldSubsystem.h"
#include "VelrathCombatClockSubsystem.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FVelrathCombatStepDelegate, uint64);

DECLARE_MULTICAST_DELEGATE_OneParam(FVelrathCombatBatchDelegate, const FVelrathCombatHitBatch&);

UCLASS()
class VELRATH_API UVelrathCombatClockSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void OnWorldEndPlay(UWorld& InWorld) override;
    virtual void Tick(float DeltaTime) override;
    virtual bool IsTickable() const override;
    virtual TStatId GetStatId() const override;

    uint64 GetCurrentTick() const { return Clock.GetCurrentTick(); }
    double GetAccumulatedBacklogSeconds() const { return Clock.GetAccumulatedBacklogSeconds(); }
    uint32 GetLastWorldTickStepCount() const { return LastWorldTickStepCount; }
    bool DidLastWorldTickHitStepLimit() const { return bLastWorldTickHitStepLimit; }
    bool HasSustainedBacklog() const { return bSustainedBacklog; }
    bool IsOverrun() const { return bOverrun; }
    bool IsGameplayClockActive() const { return bGameplayClockActive; }
    const FGuid& GetClockEpoch() const { return ClockEpoch; }
    FVelrathCombatStepDelegate& OnCombatStep() { return CombatStepDelegate; }
    // Request IDs are unique per pawn/tick. Explicit epoch/tick rejects stale/replayed work.
    uint64 GetResourceSpendTick() const;
    bool CanSpendStamina(AVelrathCharacter* Pawn, int32 Units) const;
    bool TrySpendStamina(AVelrathCharacter* Pawn, const FGuid& Epoch, uint64 Tick,
        uint64 RequestId, int32 RequestedUnits, int32& ActualUnits, bool bAllowPartial = false);
    void NotifyStaminaSpent(AVelrathCharacter* Pawn);
    bool GetLastStaminaSpendTick(AVelrathCharacter* Pawn, uint64& OutTick) const;
    FVelrathCombatStepDelegate& OnPreSnapshotSpending() { return PreSnapshotSpending; }
    FVelrathCombatStepDelegate& OnResourceSpending() { return ResourceSpending; }
    // Server-recorded intent. Tick must still be open; identity allocated before collection.
    bool QueueControlIntent(AVelrathCharacter* Source, AVelrathCharacter* Target,
        const FGuid& Epoch, uint64 Tick, uint64 ActionId, FGameplayTag Control, int32 StaggerBaseTicks = 18);
    // Membership producer supplies its own absolute deadline; no generic 60-tick refresh.
    // EndTick == Tick+1 removes only this Rift membership after sealing.
    bool QueueRiftSlowIntent(AVelrathCharacter* Source, AVelrathCharacter* Target,
        const FGuid& Epoch, uint64 Tick, uint64 ApplicationId, uint64 EndTick);
    uint64 GetFirstUnusedControlTick() const;
    void NotifyKnockbackTerminated(AVelrathCharacter* Pawn);
    void CancelLivingControls(AVelrathCharacter* Pawn, uint64 FirstUnusedTick);
    uint64 AllocateActionInstanceId();
    uint64 RegisterCombatActor(AVelrathCharacter* Actor);
    void UnregisterCombatActor(AVelrathCharacter* Actor);
    uint64 GetCombatActorId(const AVelrathCharacter* Actor) const;
    void RegisterAction(UVelrathCombatGameplayAbility* Ability);
    void UnregisterAction(UVelrathCombatGameplayAbility* Ability);
    TSharedPtr<const FVelrathCombatHitBatch> GetLastSealedBatch() const { return LastSealedBatch; }
    TSharedPtr<const FVelrathCombatDamageBatch> GetLastDamageBatch() const { return LastDamageBatch; }
    FVelrathCombatBatchDelegate& OnBatchSealed() { return BatchSealedDelegate; }
#if WITH_DEV_AUTOMATION_TESTS
    bool HasKnockbackControlForTest(AVelrathCharacter* Pawn) const;
    void ApplyDamageBatchForTest(const FVelrathCombatDamageBatch& Batch) { ApplyDamageBatch(Batch); }
    void DispatchCombatTickForTest(uint64 Tick) { DispatchCombatTick(Tick); }
    void SetNextCombatActorIdForTest(uint64 Id) { NextCombatActorId = Id; }
#endif

protected:
    virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;

private:
    struct FControlIntent
    {
        TWeakObjectPtr<AVelrathCharacter> Source, Target;
        uint64 Tick = 0, SourceId = 0, TargetId = 0, ActionId = 0;
        FGameplayTag Tag;
        uint64 SlowEndTick = 0;
        int32 StaggerBaseTicks = 18;
    };
    struct FOwnedControl
    {
        FGameplayTag Tag;
        uint64 EndTick = 0;
        FActiveGameplayEffectHandle Effect;
        uint64 SourceId = 0, ApplicationId = 0;
        float SlowMultiplier = 1.f;
    };
    TMap<TWeakObjectPtr<AVelrathCharacter>, FDelegateHandle> DeadControlBindings;
    TMap<uint64, FVector> ControlSnapshotCenters;
    TArray<FControlIntent> ControlIntents;
    TMap<TWeakObjectPtr<AVelrathCharacter>, TArray<FOwnedControl>> LivingControls;
    TMap<TWeakObjectPtr<AVelrathCharacter>, FVelrathStaggerLedger> StaggerLedgers;
    void RecomputeSlow(AVelrathCharacter* Pawn);
    void ExpireLivingControls(uint64 Tick);
    void FinalizeControlIntents(uint64 Tick);
    struct FGuardBreakState
    {
        FActiveGameplayEffectHandle Effect;
        uint64 EndTick = 0;
    };
    TMap<TWeakObjectPtr<AVelrathCharacter>, FGuardBreakState> GuardBreaks;
    void ClearGuardBreak(AVelrathCharacter* Pawn);
    void EnterGuardBreak(AVelrathCharacter* Pawn, uint64 StartTick);
    struct FResourceState
    {
        uint64 LastSpendTick = 0;
        uint64 RequestTick = 0;
        bool bHasSpent = false;
        bool bApplying = false;
        TSet<uint64> Requests;
    };
    bool IsResourcePawnEligible(const AVelrathCharacter* Pawn) const;
    bool ApplyStaminaUnits(AVelrathCharacter* Pawn, int32 TargetUnits);
    void RegenerateStamina(AVelrathCharacter* Pawn, uint64 Tick);
    TMap<TWeakObjectPtr<AVelrathCharacter>, FResourceState> Resources;
    FVelrathCombatStepDelegate PreSnapshotSpending;
    FVelrathCombatStepDelegate ResourceSpending;
    uint64 DispatchTick = 0;
    bool bSpendWindow = false;
    void ApplyDamageBatch(const FVelrathCombatDamageBatch& Batch);
    uint64 LastAppliedDamageTick = 0;
    bool bHasAppliedDamage = false;
    void ResetRuntimeState();
    void PublishAnchor();
    void DispatchCombatTick(uint64 TickIndex);
    TMap<TWeakObjectPtr<AVelrathCharacter>, uint64> CombatActors;
    TArray<TWeakObjectPtr<AVelrathCharacter>> PendingRegistrations;
    TArray<TWeakObjectPtr<UVelrathCombatGameplayAbility>> Actions;
    uint64 NextCombatActorId = 1;
    bool bDispatching = false;
    TSharedPtr<const FVelrathCombatHitBatch> LastSealedBatch;
    TSharedPtr<const FVelrathCombatDamageBatch> LastDamageBatch;
    FVelrathCombatBatchDelegate BatchSealedDelegate;

    static constexpr double AnchorPeriodSeconds = 0.1;
    static constexpr uint32 SustainedBacklogWorldTicks = 2;

    FVelrathCombatClock Clock;
    FGuid ClockEpoch;
    FVelrathCombatStepDelegate CombatStepDelegate;
    uint64 NextActionInstanceId = 1;
    double AnchorElapsedSeconds = 0.0;
    uint32 LastWorldTickStepCount = 0;
    uint32 ConsecutiveBacklogWorldTicks = 0;
    bool bLastWorldTickHitStepLimit = false;
    bool bSustainedBacklog = false;
    bool bOverrun = false;
    bool bGameplayClockActive = false;
};
