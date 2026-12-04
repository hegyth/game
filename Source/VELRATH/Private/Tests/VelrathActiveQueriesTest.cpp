#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "AbilitySystemComponent.h"
#include "Abilities/VELRATHGameplayTags.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Player/VelrathCharacter.h"
#include "Tests/AutomationEditorCommon.h"
#include "Tests/VelrathTestGameplayAbilities.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVelrathActiveQueriesTest, "VELRATH.Combat.ActiveQueries.Integration", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVelrathActiveQueriesTest::RunTest(const FString& Parameters)
{
    UWorld* W = FAutomationEditorCommonUtils::CreateNewMap();
    FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Pawn = W->SpawnActor<AVelrathCharacter>(FVector::ZeroVector, FRotator::ZeroRotator, P);
    AddExpectedError(TEXT("StartupAbilitySet is not configured"), EAutomationExpectedErrorFlags::Contains, 1);
    W->SpawnActor<APlayerController>()->Possess(Pawn);
    auto* Target = W->SpawnActor<AVelrathCharacter>(FVector(150,0,0), FRotator::ZeroRotator, P);
    auto* Other = W->SpawnActor<AVelrathCharacter>(FVector(180,0,0), FRotator::ZeroRotator, P);
    auto* ASC = Pawn->GetAbilitySystemComponent();
    for (bool Heavy : {false,true})
    {
        const auto Handle = ASC->GiveAbility(FGameplayAbilitySpec(Heavy ? UVelrathTimedHeavyTestAbility::StaticClass() : UVelrathTimedLightTestAbility::StaticClass(), 1));
        for (int32 Scenario=0; Scenario<8; ++Scenario)
        {
            Pawn->SetActorLocation(FVector::ZeroVector); Pawn->SetActorRotation(FRotator::ZeroRotator);
            Target->SetActorLocation((Scenario == 1 || Scenario == 4) ? FVector(1000,0,0) : Scenario == 2 ? FVector(-500,0,0) : Scenario == 3 ? FVector(150,-500,0) : FVector(150,0,0));
            Other->SetActorLocation(FVector(180,0,0));
            if (!TestTrue(TEXT("Activate"), ASC->TryActivateAbility(Handle))) return false;
            auto* A = Cast<UVelrathCombatGameplayAbility>(ASC->FindAbilitySpecFromHandle(Handle)->GetPrimaryInstance());
            auto Begin = [&] { return Heavy ? Cast<UVelrathTimedHeavyTestAbility>(A)->BeginTimingForTest(100, Scenario+1) : Cast<UVelrathTimedLightTestAbility>(A)->BeginTimingForTest(100, Scenario+1); };
            auto Step = [&](int32 Tick) { if (Heavy) Cast<UVelrathTimedHeavyTestAbility>(A)->AdvanceTimingForTest(100+Tick); else Cast<UVelrathTimedLightTestAbility>(A)->AdvanceTimingForTest(100+Tick); };
            TestTrue(TEXT("Begin fresh instance"), Begin());
            const int32 Start=Heavy?22:12, End=Heavy?31:19;
            Step(Start-1); TestEqual(TEXT("No Startup query"), A->GetHitQueryCount(),0);
            Step(Start); TestEqual(TEXT("Exact ActiveStart query"), A->GetHitQueryCount(),1);
            TestEqual(TEXT("Range angle and multiple targets"), A->GetRegisteredHitTargetCount(), Scenario==0 || Scenario>=5 ? 2 : 1);
            Pawn->SetActorRotation(FRotator(0,180,0));
            if (Scenario==3) Target->SetActorLocation(FVector(150,500,0));
            if (Scenario==4) Pawn->SetActorLocation(FVector(2000,0,0));
            Step(Start+1);
            TestEqual(TEXT("Crossing and frozen heading dedup"), A->GetRegisteredHitTargetCount(), Scenario==1 || Scenario==2 ? 1 : 2);
            Step(Start+1); TestEqual(TEXT("Duplicate tick suppressed"), A->GetHitQueryCount(),2);
            if (Scenario>=5)
            {
                if (Scenario==6)
                {
                    const FGameplayTagContainer Filter(VelrathGameplayTags::State_Control_GuardBreak);
                    ASC->CancelAbilities(&Filter);
                }
                else if (Scenario==7) TestTrue(TEXT("Dead transition"), Pawn->EnterDeadState());
                else ASC->CancelAbilityHandle(Handle);
                Step(End-1);
                TestEqual(TEXT("Cancel stops queries"), A->GetHitQueryCount(),2);
                TestEqual(TEXT("Cancel clears targets"), A->GetRegisteredHitTargetCount(),0);
                if (Scenario==7)
                {
                    Pawn->Destroy();
                    Pawn = W->SpawnActor<AVelrathCharacter>(FVector::ZeroVector, FRotator::ZeroRotator, P);
                    AddExpectedError(TEXT("StartupAbilitySet is not configured"), EAutomationExpectedErrorFlags::Contains, 1);
                    W->SpawnActor<APlayerController>()->Possess(Pawn);
                    ASC = Pawn->GetAbilitySystemComponent();
                }
                continue;
            }
            for(int32 T=Start+2;T<End;++T) Step(T);
            TestEqual(TEXT("Every Active tick queried"), A->GetHitQueryCount(),End-Start);
            Step(End); Step(End+1);
            TestEqual(TEXT("No ActiveEnd or Recovery query"), A->GetHitQueryCount(),End-Start);
            ASC->CancelAbilityHandle(Handle);
        }
    }
    return true;
}
#endif
