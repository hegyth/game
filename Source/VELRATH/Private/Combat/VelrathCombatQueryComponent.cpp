#include "Combat/VelrathCombatQueryComponent.h"
#include "DrawDebugHelpers.h"
#include "Player/VelrathCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "GameFramework/Actor.h"
static TAutoConsoleVariable<int32> CVarCombatGeometryDebug(TEXT("velrath.Combat.GeometryDebug"),0,TEXT("Authority combat geometry diagnostics"),ECVF_Cheat);


#if !UE_BUILD_SHIPPING
namespace
{
void DrawAttackSector(UWorld* W, const VelrathCombatGeometry::FSample& Attacker,
    const VelrathCombatGeometry::FActionGeometry& Action, float Lifetime)
{
    using namespace VelrathCombatGeometry;
    const FRotator Rotation(0, Action.FrozenYaw, 0);
    for (double Z : {-SectorHalfHeight,SectorHalfHeight})
    {
        FVector Last = Attacker.Center+FVector(0,0,Z);
        for (int32 I=0; I<=32; ++I)
        {
            const double A=FMath::DegreesToRadians(-Action.Shape.HalfAngleDegrees+2*Action.Shape.HalfAngleDegrees*I/32.0);
            FVector Next=Attacker.Center+Rotation.RotateVector(FVector(Action.Shape.Range*FMath::Cos(A),Action.Shape.Range*FMath::Sin(A),Z));
            DrawDebugLine(W,Last,Next,FColor::Cyan,false,Lifetime); Last=Next;
            if (I==0 || I==32) DrawDebugLine(W,Next,Next-FVector(0,0,2*Z),FColor::Cyan,false,Lifetime);
        }
        DrawDebugLine(W,Last,Attacker.Center+FVector(0,0,Z),FColor::Cyan,false,Lifetime);
    }
    DrawDebugDirectionalArrow(W,Attacker.Center,Attacker.Center+Rotation.Vector()*Action.Shape.Range,15,FColor::Yellow,false,Lifetime);
}
}
#endif

void UVelrathCombatQueryComponent::DebugDrawAttackPreview(const VelrathCombatGeometry::FAttackShape& Shape) const
{
#if !UE_BUILD_SHIPPING
    if (CVarCombatGeometryDebug.GetValueOnGameThread() == 0 || !Shape.IsValid() ||
        !GetOwner() || !GetOwner()->HasAuthority()) return;
    VelrathCombatGeometry::FSample Sample;
    if (!CaptureSample(0, 0, 0, true, Sample)) return;
    VelrathCombatGeometry::FActionGeometry Action;
    Action.Shape = Shape;
    Action.FrozenYaw = GetOwner()->GetActorRotation().Yaw;
    constexpr float Lifetime = 3.0f;
    DrawDebugCapsule(GetWorld(), Sample.Center, Sample.HalfHeight, Sample.Radius,
        FQuat::Identity, FColor::Cyan, false, Lifetime);
    DrawAttackSector(GetWorld(), Sample, Action, Lifetime);
    DrawDebugString(GetWorld(), Sample.Center + FVector(0,0,110),
        FString::Printf(TEXT("DIAGNOSTIC SNAPSHOT (3s) hurtbox R %.0f HH %.0f / attack R %.0f half-angle %.0f yaw %.1f"),
            Sample.Radius, Sample.HalfHeight, Shape.Range, Shape.HalfAngleDegrees, Action.FrozenYaw),
        nullptr, FColor::Yellow, Lifetime);
#endif
}


bool UVelrathCombatQueryComponent::Evaluate(const VelrathCombatGeometry::FActionGeometry& Action,
    const VelrathCombatGeometry::FSample& Attacker,
    const TOptional<VelrathCombatGeometry::FSample>& PreviousAttacker,
    const TArray<FVelrathGeometryCandidate>& Candidates,
    TArray<FVelrathGeometryResult>& Results) const
{
    using namespace VelrathCombatGeometry;
    Results.Reset();
    if (!GetOwner() || !GetOwner()->HasAuthority() || !Attacker.IsValid() || !Action.Shape.IsValid() || !FMath::IsFinite(Action.FrozenYaw)) return false;
    const FRotator Rotation(0,Action.FrozenYaw,0);
    for (const auto& Candidate : Candidates)
    {
        const auto& C = Candidate.Current;
        if (!IsValid(Candidate.Target) || !Cast<AVelrathCharacter>(Candidate.Target) || Candidate.Target == GetOwner() || !C.IsValid() || C.Epoch != Attacker.Epoch || C.Tick != Attacker.Tick) continue;
        const FVector Q = Rotation.UnrotateVector(C.Center - Attacker.Center);
        double D = DistanceSquared(Q,Action.Shape,C.Radius,C.HalfHeight);
        const bool bSweep = PreviousAttacker.IsSet() && Candidate.Previous.IsSet() && CanSweep(PreviousAttacker.GetValue(),Attacker) && CanSweep(Candidate.Previous.GetValue(),C) && PreviousAttacker->Epoch == Candidate.Previous->Epoch && PreviousAttacker->Tick == Candidate.Previous->Tick;
        FVector P = Q;
        if (bSweep)
        {
            P = Rotation.UnrotateVector(Candidate.Previous->Center - PreviousAttacker->Center);
            D = SweepDistanceSquared(P,Q,Action.Shape,C.Radius,C.HalfHeight);
        }
        const bool bHit = Intersects(D,C.Radius);
        Results.Add({Candidate.Target,D,bHit});
#if !UE_BUILD_SHIPPING
        if (CVarCombatGeometryDebug.GetValueOnGameThread() != 0)
        {
            UWorld* W = GetWorld();
            DrawDebugCapsule(W,C.Center,C.HalfHeight,C.Radius,FQuat::Identity,FColor::Cyan,false,0.12f);
            DrawDebugLine(W,C.Center-FVector(0,0,C.HalfHeight-C.Radius),C.Center+FVector(0,0,C.HalfHeight-C.Radius),FColor::Cyan,false,0.12f);
            DrawDebugLine(W,Attacker.Center+Rotation.RotateVector(P),C.Center,bHit?FColor::Green:FColor::Red,false,0.12f);
            DrawDebugPoint(W,Attacker.Center+Rotation.RotateVector(P),8,FColor::Yellow,false,0.12f);
            DrawDebugPoint(W,C.Center,8,bHit?FColor::Green:FColor::Red,false,0.12f);
            DrawAttackSector(W,Attacker,Action,0.12f);
            DrawDebugString(W,C.Center,FString::Printf(TEXT("epoch %llu tick %llu action %llu interval %llu..%llu R %.2f angle %.2f distance %.6f"),Attacker.Epoch,Attacker.Tick,Action.ActionId,bSweep?PreviousAttacker->Tick:Attacker.Tick,Attacker.Tick,Action.Shape.Range,Action.Shape.HalfAngleDegrees,FMath::Sqrt(D)),nullptr,bHit?FColor::Green:FColor::Red,0.12f);
        }
#endif
    }
    return true;
}

bool UVelrathCombatQueryComponent::CaptureSample(uint64 Epoch, uint64 Tick, uint32 Revision, bool bDiscontinuity, VelrathCombatGeometry::FSample& Out) const
{
    const auto* Character = Cast<AVelrathCharacter>(GetOwner());
    if (!Character || !Character->HasAuthority() || !GetWorld()) return false;
    const UCapsuleComponent* Hurt = Character->GetCombatHurtbox();
    if (!Hurt || !Hurt->GetComponentScale().Equals(FVector::OneVector,1.e-6) || !Hurt->GetUpVector().Equals(FVector::UpVector,1.e-6)) return false;
    Out = {};
    Out.Epoch=Epoch; Out.Tick=Tick; Out.Revision=Revision + Character->GetCombatTransformRevision(); Out.bDiscontinuity=bDiscontinuity;
    Out.WorldTime=GetWorld()->GetTimeSeconds(); Out.PawnLifetime=Character->GetUniqueID();
    Out.Center=Hurt->GetComponentLocation(); Out.Radius=Hurt->GetUnscaledCapsuleRadius(); Out.HalfHeight=Hurt->GetUnscaledCapsuleHalfHeight();
    return Out.IsValid();
}
