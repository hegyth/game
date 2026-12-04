#pragma once
#include "CoreMinimal.h"

namespace VelrathCombatGeometry
{
inline constexpr double Radius = 38.0;
inline constexpr double HalfHeight = 90.0;
inline constexpr double SectorHalfHeight = 90.0;
inline constexpr double TouchTolerance = 0.01;
struct VELRATH_API FAttackShape
{
    double Range = 0;
    double HalfAngleDegrees = 0;
    bool IsValid() const;
};
// Plain observed inputs, not reconstructed historical transforms.
struct VELRATH_API FSample
{
    uint64 Epoch = 0, Tick = 0;
    double WorldTime = 0;
    uint32 PawnLifetime = 0, Revision = 0;
    FVector Center = FVector::ZeroVector;
    double Radius = VelrathCombatGeometry::Radius;
    double HalfHeight = VelrathCombatGeometry::HalfHeight;
    bool bDiscontinuity = false;
    bool IsValid() const;
};
struct VELRATH_API FActionGeometry
{
    uint64 ActionId = 0, StartTick = 0;
    uint32 Revision = 0;
    double FrozenYaw = 0;
    FAttackShape Shape;
};
VELRATH_API bool CanSweep(const FSample& Previous, const FSample& Current);
// Relative centers must already be in the frozen yaw frame. Returns axis-to-volume distance squared.
VELRATH_API double DistanceSquared(const FVector& RelativeCenter, const FAttackShape& Shape, double Radius, double HalfHeight);
VELRATH_API double SweepDistanceSquared(const FVector& Previous, const FVector& Current, const FAttackShape& Shape, double Radius, double HalfHeight);
VELRATH_API bool Intersects(double DistanceSquared, double Radius);
}
