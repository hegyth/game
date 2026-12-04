#pragma once

#include "Abilities/GameplayAbility.h"
#include "Abilities/VelrathCombatGameplayAbility.h"
#include "VelrathTestGameplayAbilities.generated.h"

UCLASS(NotBlueprintable)
class UVelrathGrantTestAbilityOne final : public UGameplayAbility
{
    GENERATED_BODY()
};

UCLASS(NotBlueprintable)
class UVelrathGrantTestAbilityTwo final : public UGameplayAbility
{
    GENERATED_BODY()
};

UCLASS(NotBlueprintable)
class UVelrathGrantTestAbilityThree final : public UGameplayAbility
{
    GENERATED_BODY()
};

UCLASS(Abstract, NotBlueprintable)
class UVelrathCombatStateTestAbility : public UVelrathCombatGameplayAbility
{
    GENERATED_BODY()

public:
    UVelrathCombatStateTestAbility();

    virtual void ActivateAbility(
        const FGameplayAbilitySpecHandle Handle,
        const FGameplayAbilityActorInfo* ActorInfo,
        const FGameplayAbilityActivationInfo ActivationInfo,
        const FGameplayEventData* TriggerEventData) override;
};

UCLASS(NotBlueprintable)
class UVelrathLightStateTestAbility final : public UVelrathCombatStateTestAbility
{
    GENERATED_BODY()
public:
    UVelrathLightStateTestAbility();
};

UCLASS(NotBlueprintable)
class UVelrathHeavyStateTestAbility final : public UVelrathCombatStateTestAbility
{
    GENERATED_BODY()
public:
    UVelrathHeavyStateTestAbility();
};

UCLASS(NotBlueprintable)
class UVelrathBlockStateTestAbility final : public UVelrathCombatStateTestAbility
{
    GENERATED_BODY()
public:
    UVelrathBlockStateTestAbility();
};

UCLASS(NotBlueprintable)
class UVelrathParryStateTestAbility final : public UVelrathCombatStateTestAbility
{
    GENERATED_BODY()
public:
    UVelrathParryStateTestAbility();
};

UCLASS(NotBlueprintable)
class UVelrathDodgeStateTestAbility final : public UVelrathCombatStateTestAbility
{
    GENERATED_BODY()
public:
    UVelrathDodgeStateTestAbility();
};

UCLASS(NotBlueprintable)
class UVelrathAbilityCastStateTestAbility final : public UVelrathCombatStateTestAbility
{
    GENERATED_BODY()
public:
    UVelrathAbilityCastStateTestAbility();
};

UCLASS(NotBlueprintable)
class UVelrathEchoCastStateTestAbility final : public UVelrathCombatStateTestAbility
{
    GENERATED_BODY()
public:
    UVelrathEchoCastStateTestAbility();
};

UCLASS(NotBlueprintable)
class UVelrathTimedLightTestAbility final : public UVelrathCombatGameplayAbility
{
    GENERATED_BODY()

public:
    UVelrathTimedLightTestAbility();

    virtual void ActivateAbility(
        FGameplayAbilitySpecHandle Handle,
        const FGameplayAbilityActorInfo* ActorInfo,
        FGameplayAbilityActivationInfo ActivationInfo,
        const FGameplayEventData* TriggerEventData) override;

    bool BeginTimingForTest(uint64 InStartTick, uint64 InActionInstanceId)
    {
        return StartCombatTimingForTest(InStartTick, InActionInstanceId);
    }
    void AdvanceTimingForTest(uint64 TickIndex) { ProcessCombatTickForTest(TickIndex); }

    TArray<EVelrathCombatActionPhase> ObservedPhases;
    TArray<uint64> ObservedBoundaryTicks;
    TArray<uint64> ResolvedTicks;

protected:
    virtual void OnCombatPhaseChanged(
        EVelrathCombatActionPhase PreviousPhase,
        EVelrathCombatActionPhase NewPhase,
        uint64 BoundaryTick) override;
    virtual void OnCombatTickResolved(uint64 TickIndex, uint64 InLocalTick) override;
};

UCLASS(NotBlueprintable)
class UVelrathTimedHeavyTestAbility final : public UVelrathCombatGameplayAbility
{
    GENERATED_BODY()

public:
    UVelrathTimedHeavyTestAbility();

    virtual void ActivateAbility(
        FGameplayAbilitySpecHandle Handle,
        const FGameplayAbilityActorInfo* ActorInfo,
        FGameplayAbilityActivationInfo ActivationInfo,
        const FGameplayEventData* TriggerEventData) override;

    bool BeginTimingForTest(uint64 InStartTick, uint64 InActionInstanceId)
    {
        return StartCombatTimingForTest(InStartTick, InActionInstanceId);
    }
    void AdvanceTimingForTest(uint64 TickIndex) { ProcessCombatTickForTest(TickIndex); }
};

UCLASS(NotBlueprintable)
class UVelrathTimedBlockTestAbility final : public UVelrathCombatStateTestAbility
{
    GENERATED_BODY()
public:
    UVelrathTimedBlockTestAbility();
    bool BeginTimingForTest(uint64 Tick, uint64 Id) { return StartCombatTimingForTest(Tick, Id); }
};

UCLASS(NotBlueprintable)
class UVelrathControlTestAbility final : public UVelrathCombatStateTestAbility
{
    GENERATED_BODY()
public:
    UVelrathControlTestAbility();
};
