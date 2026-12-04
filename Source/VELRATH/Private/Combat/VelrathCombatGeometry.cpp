#include "Combat/VelrathCombatGeometry.h"
namespace VelrathCombatGeometry
{
bool FAttackShape::IsValid() const
{
    return FMath::IsFinite(Range) && FMath::IsFinite(HalfAngleDegrees) && Range > 0 && HalfAngleDegrees > 0 && HalfAngleDegrees < 90;
}
bool FSample::IsValid() const
{
    return !Center.ContainsNaN() && FMath::IsFinite(WorldTime) && FMath::IsFinite(Radius) && FMath::IsFinite(HalfHeight) && Radius > 0 && HalfHeight >= Radius;
}
bool CanSweep(const FSample& P, const FSample& C)
{
    return P.IsValid() && C.IsValid() && !C.bDiscontinuity && P.Epoch == C.Epoch && P.Tick != MAX_uint64 && P.Tick + 1 == C.Tick && P.PawnLifetime == C.PawnLifetime && P.Revision == C.Revision && P.Radius == C.Radius && P.HalfHeight == C.HalfHeight && C.WorldTime >= P.WorldTime;
}
double DistanceSquared(const FVector& Q, const FAttackShape& S, double R, double H)
{
    if (!S.IsValid() || Q.ContainsNaN() || !FMath::IsFinite(R) || !FMath::IsFinite(H) || R < 0 || H < R) return TNumericLimits<double>::Max();
    const FVector2D P(Q.X, Q.Y);
    const double A = FMath::DegreesToRadians(S.HalfAngleDegrees);
    const double Len = P.Size();
    double XY = 0;
    if (Q.X >= 0 && FMath::Abs(Q.Y) <= Q.X * FMath::Tan(A))
        XY = FMath::Square(FMath::Max(0.0, Len - S.Range));
    else
    {
        XY = TNumericLimits<double>::Max();
        for (double Sign : {-1.0, 1.0})
        {
            const FVector2D Edge(FMath::Cos(A), Sign * FMath::Sin(A));
            const double T = FMath::Clamp(FVector2D::DotProduct(P, Edge), 0.0, S.Range);
            XY = FMath::Min(XY, (P - Edge * T).SizeSquared());
        }
    }
    const double Z = FMath::Max(0.0, FMath::Abs(Q.Z) - (H - R) - SectorHalfHeight);
    return XY + Z * Z;
}
double SweepDistanceSquared(const FVector& P, const FVector& C, const FAttackShape& S, double R, double H)
{
    // Squared distance to a closed convex sector extrusion is convex. Minimizing
    // along the relative axis translation covers the entire swept parallelogram.
    // 128 ternary contractions bound the remaining parameter interval by (2/3)^128.
    double Lo = 0, Hi = 1;
    for (int32 I = 0; I < 128; ++I)
    {
        const double A = Lo + (Hi - Lo) / 3, B = Hi - (Hi - Lo) / 3;
        if (DistanceSquared(FMath::Lerp(P,C,A),S,R,H) <= DistanceSquared(FMath::Lerp(P,C,B),S,R,H)) Hi = B;
        else Lo = A;
    }
    return FMath::Min3(DistanceSquared(P,S,R,H), DistanceSquared(C,S,R,H), DistanceSquared(FMath::Lerp(P,C,(Lo+Hi)*0.5),S,R,H));
}
bool Intersects(double D, double R) { return FMath::IsFinite(D) && R >= 0 && D <= FMath::Square(R + TouchTolerance); }
}
