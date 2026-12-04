#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Combat/VelrathCombatGeometry.h"
#include "Combat/VelrathCombatQueryComponent.h"
#include "Abilities/VelrathLightAttackAbility.h"
#include "Abilities/VelrathHeavyAttackAbility.h"
#include "Player/VelrathCharacter.h"
#include "Components/CapsuleComponent.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVelrathCombatGeometryTest,"VELRATH.Combat.Geometry",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FVelrathCombatGeometryTest::RunTest(const FString& Parameters)
{
    using namespace VelrathCombatGeometry;
    for (const FAttackShape S : {GetDefault<UVelrathLightAttackAbility>()->GetAttackShape(),GetDefault<UVelrathHeavyAttackAbility>()->GetAttackShape()})
    {
        auto Hit=[&](FVector Q,double R=38,double H=90){return Intersects(DistanceSquared(Q,S,R,H),R);};
        TestTrue(TEXT("Inside"),Hit(FVector(100,0,0)));
        TestFalse(TEXT("Outside"),Hit(FVector(1000,0,0)));
        for (double R : {20.0,38.0,60.0})
        {
            TestTrue(TEXT("Arc tangent"),Hit(FVector(S.Range+R,0,0),R,R+52));
            TestTrue(TEXT("Tolerance inside"),Hit(FVector(S.Range+R+0.005,0,0),R,R+52));
            TestFalse(TEXT("Tolerance outside"),Hit(FVector(S.Range+R+0.02,0,0),R,R+52));
        }
        const double A=FMath::DegreesToRadians(S.HalfAngleDegrees);
        const FVector Edge(FMath::Cos(A),FMath::Sin(A),0), Normal(-FMath::Sin(A),FMath::Cos(A),0);
        TestTrue(TEXT("Radial tangent"),Hit(Edge*120+Normal*38));
        TestFalse(TEXT("Radial outside"),Hit(Edge*120+Normal*38.02));
        TestTrue(TEXT("Angle point boundary"),Hit(Edge*120,0,0));
        TestFalse(TEXT("Side"),Hit(FVector(0,200,0)));
        TestFalse(TEXT("Behind"),Hit(FVector(-200,0,0)));
        TestTrue(TEXT("Vertex covered from behind"),Hit(FVector(-30,0,0)));
        TestTrue(TEXT("Top tangent"),Hit(FVector(100,0,180)));
        TestFalse(TEXT("Top outside"),Hit(FVector(100,0,180.02)));
        TestFalse(TEXT("Rounded corner rejects independent overlaps"),Hit(FVector(S.Range+30,0,172)));
        TestTrue(TEXT("Fast crossing, both endpoints outside"),Intersects(SweepDistanceSquared(FVector(100,-10000,0),FVector(100,10000,0),S,38,90),38));
        TestFalse(TEXT("Sweep outside"),Intersects(SweepDistanceSquared(FVector(-1000,-10000,0),FVector(-1000,10000,0),S,38,90),38));
        TestTrue(TEXT("Moving attacker relative crossing"),Intersects(SweepDistanceSquared(FVector(1000,0,0),FVector(-1000,0,0),S,38,90),38));
        TestFalse(TEXT("First instantaneous sample never bridges startup"),Hit(FVector(100,10000,0)));
    }
    FSample P,C; P.Tick=12; C.Tick=13;
    TestTrue(TEXT("Consecutive samples"),CanSweep(P,C));
    C.bDiscontinuity=true;TestFalse(TEXT("Teleport invalidates"),CanSweep(P,C)); C.bDiscontinuity=false;
    C.Epoch=1;TestFalse(TEXT("Epoch invalidates"),CanSweep(P,C)); C.Epoch=0;
    C.PawnLifetime=1;TestFalse(TEXT("Respawn invalidates"),CanSweep(P,C)); C.PawnLifetime=0;
    C.Tick=14;TestFalse(TEXT("Gap invalidates"),CanSweep(P,C)); C.Tick=13;
    C.Radius=40;TestFalse(TEXT("Shape change invalidates"),CanSweep(P,C));
    const auto* Character=GetDefault<AVelrathCharacter>();
    const auto* Hurt=Character->GetCombatHurtbox();
    TestTrue(TEXT("Separate capsule"),Hurt!=Character->GetCapsuleComponent());
    TestEqual(TEXT("Radius"),Hurt->GetUnscaledCapsuleRadius(),38.f);
    TestEqual(TEXT("Height"),Hurt->GetUnscaledCapsuleHalfHeight(),90.f);
    TestEqual(TEXT("Query only"),Hurt->GetCollisionEnabled(),ECollisionEnabled::QueryOnly);
    TestEqual(TEXT("Pawn type"),Hurt->GetCollisionObjectType(),ECC_Pawn);
    TestFalse(TEXT("No overlap events"),Hurt->GetGenerateOverlapEvents());
    for(int32 I=0;I<ECC_MAX;++I) TestEqual(TEXT("Ignore channels"),Hurt->GetCollisionResponseToChannel(static_cast<ECollisionChannel>(I)),ECR_Ignore);
    TestEqual(TEXT("Movement remains blocking"),Character->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_WorldStatic),ECR_Block);
    UWorld* W=FAutomationEditorCommonUtils::CreateNewMap();
    FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Owner=W->SpawnActor<AVelrathCharacter>(FVector::ZeroVector,FRotator::ZeroRotator,Spawn);
    auto* A=W->SpawnActor<AVelrathCharacter>(FVector(100,0,0),FRotator::ZeroRotator,Spawn);
    auto* B=W->SpawnActor<AVelrathCharacter>(FVector(150,0,0),FRotator::ZeroRotator,Spawn);
    if (!Owner || !A || !B) return false;
    FSample O,AS,BS;
    TestTrue(TEXT("Capture authoritative transform"),Owner->GetCombatQuery()->CaptureSample(1,12,0,false,O));
    A->GetCombatQuery()->CaptureSample(1,12,0,false,AS); B->GetCombatQuery()->CaptureSample(1,12,0,false,BS);
    FActionGeometry Action;Action.Shape=GetDefault<UVelrathLightAttackAbility>()->GetAttackShape();
    TArray<FVelrathGeometryCandidate> Candidates={{Owner,O,{}},{A,AS,{}},{B,BS,{}}};
    TArray<FVelrathGeometryResult> Results;
    TestTrue(TEXT("Server query"),Owner->GetCombatQuery()->Evaluate(Action,O,{},Candidates,Results));
    TestEqual(TEXT("All targets; self excluded"),Results.Num(),2);
    for (auto Result:Results) TestTrue(TEXT("Each target intersects"),Result.bIntersects);
    auto* Debug=IConsoleManager::Get().FindConsoleVariable(TEXT("velrath.Combat.GeometryDebug"));
    const int32 OldDebug=Debug->GetInt();Debug->Set(1,ECVF_SetByCode);
    TArray<FVelrathGeometryResult> Drawn;Owner->GetCombatQuery()->Evaluate(Action,O,{},Candidates,Drawn);
    Debug->Set(OldDebug,ECVF_SetByCode);
    TestEqual(TEXT("Debug candidate count unchanged"),Drawn.Num(),Results.Num());
    for(int32 I=0;I<Results.Num();++I) TestEqual(TEXT("Debug distance unchanged"),Drawn[I].DistanceSquared,Results[I].DistanceSquared);
    A->SetActorScale3D(FVector(2,1,1));
    TestFalse(TEXT("Unsupported scale rejected"),A->GetCombatQuery()->CaptureSample(1,13,0,false,AS));
    return true;
}
#endif
