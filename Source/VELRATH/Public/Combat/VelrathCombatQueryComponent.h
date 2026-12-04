#pragma once
#include "Components/ActorComponent.h"
#include "Combat/VelrathCombatGeometry.h"
#include "VelrathCombatQueryComponent.generated.h"

struct FVelrathGeometryCandidate
{
    const AActor* Target = nullptr;
    VelrathCombatGeometry::FSample Current;
    TOptional<VelrathCombatGeometry::FSample> Previous;
};
struct FVelrathGeometryResult
{
    const AActor* Target = nullptr;
    double DistanceSquared = 0;
    bool bIntersects = false;
};
// Authority-only sample/geometry interface. The GAS action coordinates Active history.
UCLASS()
class VELRATH_API UVelrathCombatQueryComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    // One diagnostic snapshot only; no queries, targets or gameplay state.
    void DebugDrawAttackPreview(const VelrathCombatGeometry::FAttackShape& Shape) const;
    bool CaptureSample(uint64 Epoch, uint64 Tick, uint32 Revision, bool bDiscontinuity, VelrathCombatGeometry::FSample& Out) const;
    bool Evaluate(const VelrathCombatGeometry::FActionGeometry& Action,
        const VelrathCombatGeometry::FSample& Attacker,
        const TOptional<VelrathCombatGeometry::FSample>& PreviousAttacker,
        const TArray<FVelrathGeometryCandidate>& Candidates,
        TArray<FVelrathGeometryResult>& Results) const;
};
