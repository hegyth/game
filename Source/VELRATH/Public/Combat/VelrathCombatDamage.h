#pragma once

#include "CoreMinimal.h"
#include "Combat/VelrathCombatHitBatch.h"

/** Arithmetic inputs are resolved outcomes, not a Block/Parry eligibility implementation. */
namespace VelrathCombatDamage
{
    enum class EGuard : uint8 { Unguarded, Blocked, Parried };
    VELRATH_API bool ResolveBlock(const FVelrathCombatHitResult& Hit);
    VELRATH_API bool Calculate(FGameplayTag AttackType, EGuard Guard, int32& OutDamage);
}

/** Index retains the exact sealed contact and its snapshots without owning live Actors. */
struct VELRATH_API FVelrathCombatDamageResult
{
    int32 HitIndex = INDEX_NONE;
    int32 Damage = 0;
    int32 BlockCostUnits = 0;
};

struct VELRATH_API FVelrathCombatDamageBatch
{
    TSharedPtr<const FVelrathCombatHitBatch> HitBatch;
    TArray<FVelrathCombatDamageResult> Results;
};
