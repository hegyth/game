#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "AbilitySystemComponent.h"
#include "Abilities/VELRATHGameplayTags.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Player/VelrathCharacter.h"
#include "Tests/AutomationEditorCommon.h"
#include "Tests/VelrathTestGameplayAbilities.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVelrathHitDeduplicationTest,
    "VELRATH.Combat.HitDeduplication.Lifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVelrathHitDeduplicationTest::RunTest(const FString& Parameters)
{
    using R = EVelrathHitRegistrationResult;
    UWorld* World = FAutomationEditorCommonUtils::CreateNewMap();
    if (!TestNotNull(TEXT("World"), World)) return false;
    auto Spawn = [&]()
    {
        AddExpectedError(TEXT("StartupAbilitySet is not configured"), EAutomationExpectedErrorFlags::Contains, 1);
        auto* Pawn = World->SpawnActor<AVelrathCharacter>();
        World->SpawnActor<APlayerController>()->Possess(Pawn);
        return Pawn;
    };
    auto* Pawn = Spawn();
    auto* ASC = Pawn->GetAbilitySystemComponent();
    const auto LightHandle = ASC->GiveAbility(FGameplayAbilitySpec(UVelrathTimedLightTestAbility::StaticClass(), 1));
    const auto HeavyHandle = ASC->GiveAbility(FGameplayAbilitySpec(UVelrathTimedHeavyTestAbility::StaticClass(), 1));
    auto* Target = World->SpawnActor<AActor>();
    auto* Other = World->SpawnActor<AActor>();
    auto* Uninitialized = NewObject<UVelrathTimedLightTestAbility>();
    TestEqual(TEXT("Uninitialized instance safely rejects"), Uninitialized->TryRegisterHitTarget(1, Target), R::Rejected);
    uint64 Id = 0;
    for (int32 Scenario = 0; Scenario < 5; ++Scenario)
    {
        if (!TestTrue(TEXT("Light activates"), ASC->TryActivateAbility(LightHandle))) return false;
        auto* Light = Cast<UVelrathTimedLightTestAbility>(ASC->FindAbilitySpecFromHandle(LightHandle)->GetPrimaryInstance());
        TestTrue(TEXT("New action begins"), Light->BeginTimingForTest(100, ++Id));
        TestEqual(TEXT("Null rejected"), Light->TryRegisterHitTarget(Id, nullptr), R::Rejected);
        TestEqual(TEXT("Self rejected"), Light->TryRegisterHitTarget(Id, Pawn), R::Rejected);
        TestEqual(TEXT("Stale key rejected"), Light->TryRegisterHitTarget(Id - 1, Target), R::Rejected);
        Light->AdvanceTimingForTest(112);
        TestEqual(TEXT("First registration accepted including after reuse"), Light->TryRegisterHitTarget(Id, Target), R::Accepted);
        auto* HurtboxA = NewObject<UCapsuleComponent>(Target);
        auto* HurtboxB = NewObject<UCapsuleComponent>(Target);
        TestEqual(TEXT("First hurtbox uses Actor identity"), Light->TryRegisterHitTarget(Id, HurtboxA->GetOwner()), R::Duplicate);
        TestEqual(TEXT("Second hurtbox uses same Actor identity"), Light->TryRegisterHitTarget(Id, HurtboxB->GetOwner()), R::Duplicate);
        Light->AdvanceTimingForTest(113);
        TestEqual(TEXT("Later Active tick duplicate"), Light->TryRegisterHitTarget(Id, Target), R::Duplicate);
        TestEqual(TEXT("Independent target accepted"), Light->TryRegisterHitTarget(Id, Other), R::Accepted);
        auto* Doomed = World->SpawnActor<AActor>();
        TestEqual(TEXT("Live target accepted"), Light->TryRegisterHitTarget(Id, Doomed), R::Accepted);
        Doomed->Destroy();
        TestEqual(TEXT("Destroyed target rejected"), Light->TryRegisterHitTarget(Id, Doomed), R::Rejected);
        TestEqual(TEXT("Existing identity survives invalid-reference pruning"), Light->TryRegisterHitTarget(Id, Target), R::Duplicate);
        TestEqual(TEXT("Destroyed weak identity pruned"), Light->GetRegisteredHitTargetCount(), 2);
        if (Scenario == 0) Light->AdvanceTimingForTest(136);
        else if (Scenario == 1)
        {
            const auto Dodge = ASC->GiveAbility(FGameplayAbilitySpec(UVelrathDodgeStateTestAbility::StaticClass(), 1));
            Light->AdvanceTimingForTest(127);
            TestTrue(TEXT("Authored normal cancel"), Light->TryActivateCancelTransition(Dodge));
            ASC->CancelAbilityHandle(Dodge);
        }
        else if (Scenario == 2) ASC->CancelAbilityHandle(LightHandle);
        else if (Scenario == 3)
        {
            const FGameplayTagContainer Filter(VelrathGameplayTags::State_Control_Stagger);
            ASC->CancelAbilities(&Filter);
        }
        else if (Scenario == 4) TestTrue(TEXT("Dead transition"), Pawn->EnterDeadState());
        TestEqual(TEXT("Every end path clears reservations"), Light->GetRegisteredHitTargetCount(), 0);
        TestEqual(TEXT("Ended action rejects registration"), Light->TryRegisterHitTarget(Id, Target), R::Rejected);
        if (Scenario == 4)
        {
            Pawn->Destroy();
            Pawn = Spawn();
            ASC = Pawn->GetAbilitySystemComponent();
            // Retirement/respawn receives fresh grants, never old ability instances.
            const auto Replacement = ASC->GiveAbility(FGameplayAbilitySpec(UVelrathTimedLightTestAbility::StaticClass(), 1));
            TestTrue(TEXT("Respawn activates"), ASC->TryActivateAbility(Replacement));
            auto* Fresh = Cast<UVelrathTimedLightTestAbility>(ASC->FindAbilitySpecFromHandle(Replacement)->GetPrimaryInstance());
            TestTrue(TEXT("Respawn starts fresh timing"), Fresh->BeginTimingForTest(200, ++Id));
            TestEqual(TEXT("Respawn accepts old target"), Fresh->TryRegisterHitTarget(Id, Target), R::Accepted);
            Pawn->Destroy();
            TestEqual(TEXT("Retirement clears dedup"), Fresh->GetRegisteredHitTargetCount(), 0);
            break;
        }
        TestTrue(TEXT("Heavy activates independently"), ASC->TryActivateAbility(HeavyHandle));
        auto* Heavy = Cast<UVelrathTimedHeavyTestAbility>(ASC->FindAbilitySpecFromHandle(HeavyHandle)->GetPrimaryInstance());
        TestTrue(TEXT("Heavy has its own action key"), Heavy->BeginTimingForTest(100, ++Id));
        TestEqual(TEXT("Heavy accepts same target"), Heavy->TryRegisterHitTarget(Id, Target), R::Accepted);
        TestEqual(TEXT("Heavy duplicate"), Heavy->TryRegisterHitTarget(Id, Target), R::Duplicate);
        ASC->CancelAbilityHandle(HeavyHandle);
        TestEqual(TEXT("Heavy cleared"), Heavy->GetRegisteredHitTargetCount(), 0);
    }
    return true;
}
#endif
