#pragma once

#include "Abilities/GameplayAbility.h"
#include "VelrathCombatGameplayAbility.generated.h"

class UVelrathCombatClockSubsystem;

UENUM(BlueprintType)
enum class EVelrathCombatActionPhase : uint8
{
    Startup,
    Active,
    Recovery,
    End
};

UENUM(BlueprintType)
enum class EVelrathCombatActionEndReason : uint8
{
    None,
    Completed,
    NormalCancel,
    Interrupted,
    InvalidTiming
};

USTRUCT(BlueprintType)
struct VELRATH_API FVelrathCombatTickWindow
{
    GENERATED_BODY()

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Timing", meta = (ClampMin = "0"))
    int32 StartTick = 0;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Timing", meta = (ClampMin = "0"))
    int32 EndTick = 0;

    bool IsValid() const;
    bool Contains(uint64 LocalTick) const;
};

USTRUCT(BlueprintType)
struct VELRATH_API FVelrathCombatCancelWindow
{
    GENERATED_BODY()

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Timing")
    FGameplayTag TargetActionState;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Timing")
    FVelrathCombatTickWindow Window;
};

USTRUCT(BlueprintType)
struct VELRATH_API FVelrathCombatTimingDefinition
{
    GENERATED_BODY()

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Timing")
    FVelrathCombatTickWindow ActiveWindow;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Timing", meta = (ClampMin = "1"))
    int32 TotalTicks = 0;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Timing")
    TArray<FVelrathCombatCancelWindow> CancelWindows;

    bool IsValid() const;
    EVelrathCombatActionPhase GetPhase(uint64 LocalTick) const;
    bool AllowsCancel(FGameplayTag TargetActionState, uint64 LocalTick) const;
};

/** GAS-owned combat action with optional authoritative integer-tick timing. */
UCLASS(Abstract)
class VELRATH_API UVelrathCombatGameplayAbility : public UGameplayAbility
{
    GENERATED_BODY()

public:
    virtual void ActivateAbility(
        FGameplayAbilitySpecHandle Handle,
        const FGameplayAbilityActorInfo* ActorInfo,
        FGameplayAbilityActivationInfo ActivationInfo,
        const FGameplayEventData* TriggerEventData) override;

    virtual void EndAbility(
        FGameplayAbilitySpecHandle Handle,
        const FGameplayAbilityActorInfo* ActorInfo,
        FGameplayAbilityActivationInfo ActivationInfo,
        bool bReplicateEndAbility,
        bool bWasCancelled) override;

    uint64 GetActionInstanceId() const { return ActionInstanceId; }
    uint64 GetStartTick() const { return StartTick; }
    uint64 GetLocalTick() const { return LocalTick; }
    EVelrathCombatActionPhase GetCombatPhase() const { return CombatPhase; }
    EVelrathCombatActionEndReason GetLastEndReason() const { return LastEndReason; }
    const FGameplayTag& GetCombatStateTag() const { return CombatStateTag; }
    const FVelrathCombatTimingDefinition& GetCombatTimingDefinition() const { return TimingDefinition; }
    bool IsCombatTimingActive() const { return bCombatTimingActive; }
    bool IsCancelTransitionAllowed(FGameplayTag TargetActionState) const;
    bool TryActivateCancelTransition(FGameplayAbilitySpecHandle TargetAbilityHandle);

protected:
    UVelrathCombatGameplayAbility();

    void ConfigureCombatState(
        FGameplayTag InCombatStateTag,
        bool bInterruptibleByStagger,
        bool bInterruptibleByGuardBreak);
    void ConfigureCombatTiming(const FVelrathCombatTimingDefinition& InTimingDefinition);

    virtual void OnCombatPhaseChanged(
        EVelrathCombatActionPhase PreviousPhase,
        EVelrathCombatActionPhase NewPhase,
        uint64 BoundaryTick);
    virtual void OnCombatTickResolved(uint64 TickIndex, uint64 InLocalTick);

    bool StartCombatTimingForTest(uint64 InStartTick, uint64 InActionInstanceId);
    void ProcessCombatTickForTest(uint64 TickIndex);

private:
    bool StartCombatTiming(uint64 InStartTick, uint64 InActionInstanceId);
    void ProcessCombatTick(uint64 TickIndex);
    void StopCombatTiming();

    UPROPERTY(EditDefaultsOnly, Category = "Combat|Timing")
    FVelrathCombatTimingDefinition TimingDefinition;

    FGameplayTag CombatStateTag;
    FDelegateHandle CombatStepDelegateHandle;
    TWeakObjectPtr<UVelrathCombatClockSubsystem> BoundClockSubsystem;
    uint64 ActionInstanceId = 0;
    uint64 StartTick = 0;
    uint64 LocalTick = 0;
    uint64 LastProcessedTick = 0;
    EVelrathCombatActionPhase CombatPhase = EVelrathCombatActionPhase::End;
    EVelrathCombatActionEndReason PendingEndReason = EVelrathCombatActionEndReason::None;
    EVelrathCombatActionEndReason LastEndReason = EVelrathCombatActionEndReason::None;
    bool bCombatTimingActive = false;
    bool bHasProcessedTick = false;
};
