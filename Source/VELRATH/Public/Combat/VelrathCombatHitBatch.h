#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Combat/VelrathCombatGeometry.h"

class AVelrathCharacter;
class UVelrathCombatGameplayAbility;

/** Values observed once after all phase transitions. References never own pawn lifetimes. */
struct VELRATH_API FVelrathCombatPawnSnapshot
{
    uint64 CombatActorId = 0;
    TWeakObjectPtr<AVelrathCharacter> Actor;
    VelrathCombatGeometry::FSample Geometry;
    double Yaw = 0;
    FGameplayTagContainer Tags;
    float Health = 0, Stamina = 0;
    bool bBlockReady = false;
};

struct VELRATH_API FVelrathCombatHitResult
{
    uint64 CombatTick = 0, AttackerCombatId = 0, ActionInstanceId = 0, TargetCombatId = 0;
    uint64 ActionStartTick = 0, LocalTick = 0;
    FGameplayTag AttackType;
    VelrathCombatGeometry::FAttackShape AttackShape;
    double FrozenYaw = 0;
    FVelrathCombatPawnSnapshot Source, Target;
    // Resolved from the shared tick snapshot before sealing.
    bool bBlocked = false;
    bool operator<(const FVelrathCombatHitResult& Other) const
    {
        if (CombatTick != Other.CombatTick) return CombatTick < Other.CombatTick;
        if (AttackerCombatId != Other.AttackerCombatId) return AttackerCombatId < Other.AttackerCombatId;
        if (ActionInstanceId != Other.ActionInstanceId) return ActionInstanceId < Other.ActionInstanceId;
        return TargetCombatId < Other.TargetCombatId;
    }
};

struct VELRATH_API FVelrathCombatHitBatch
{
    FGuid ClockEpoch;
    uint64 CombatTick = 0;
    TArray<FVelrathCombatHitResult> Hits;
};

// Transient collection record; never exposed as a sealed gameplay result.
struct FVelrathPendingCombatHit
{
    TWeakObjectPtr<UVelrathCombatGameplayAbility> Ability;
    FVelrathCombatHitResult Result;
};
