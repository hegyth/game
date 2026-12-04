#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Subsystems/SubsystemCollection.h"
#include "Combat/VelrathCombatClockSubsystem.h"
#include "Abilities/VELRATHGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "Attributes/VelrathAttributeSet.h"
#include "Player/VelrathCharacter.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "Tests/AutomationEditorCommon.h"
#include "Tests/VelrathTestGameplayAbilities.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVelrathDamageApplicationTest, "VELRATH.Combat.Damage.Application",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVelrathDamageApplicationTest::RunTest(const FString& Parameters)
{
    UWorld* W = FAutomationEditorCommonUtils::CreateNewMap();
    FSubsystemCollection<UWorldSubsystem> Collection;
    auto* Clock = NewObject<UVelrathCombatClockSubsystem>(W);
    Clock->Initialize(Collection); Clock->OnWorldBeginPlay(*W);
    TArray<AVelrathCharacter*> Pawns;
    TArray<APlayerController*> Controllers;
    for (int32 I=0; I<2; ++I)
    {
        auto* Pawn = W->SpawnActor<AVelrathCharacter>();
        auto* PC = W->SpawnActor<APlayerController>();
        AddExpectedError(TEXT("StartupAbilitySet is not configured"), EAutomationExpectedErrorFlags::Contains, 1);
        PC->Possess(Pawn);
        Clock->RegisterCombatActor(Pawn);
        auto* ASC = Pawn->GetAbilitySystemComponent();
        ASC->SetNumericAttributeBase(UVelrathAttributeSet::GetMaxHealthAttribute(),1000);
        ASC->SetNumericAttributeBase(UVelrathAttributeSet::GetHealthAttribute(),1000);
        Pawns.Add(Pawn); Controllers.Add(PC);
    }
    auto MakeBatch = [&](uint64 Tick, int32 A, int32 B)
    {
        FVelrathCombatDamageBatch Damage;
        auto Hit = MakeShared<FVelrathCombatHitBatch>();
        Hit->ClockEpoch = Clock->GetClockEpoch(); Hit->CombatTick = Tick;
        for (int32 I=0; I<2; ++I)
        {
            FVelrathCombatHitResult H;
            H.CombatTick = Tick; H.ActionInstanceId = Tick*2+I;
            H.Source.Actor = Pawns[I]; H.Target.Actor = Pawns[1-I];
            H.AttackerCombatId = Clock->GetCombatActorId(Pawns[I]);
            H.TargetCombatId = Clock->GetCombatActorId(Pawns[1-I]);
            Hit->Hits.Add(H);
            Damage.Results.Add({I,I==0?A:B});
        }
        Damage.HitBatch = Hit; return Damage;
    };
    auto First = MakeBatch(1,115,180);
    Clock->ApplyDamageBatchForTest(First);
    TestEqual(TEXT("Exact Light health"),Pawns[1]->GetVelrathAttributeSet()->GetHealth(),885.f);
    TestEqual(TEXT("Exact Heavy health"),Pawns[0]->GetVelrathAttributeSet()->GetHealth(),820.f);
    Clock->ApplyDamageBatchForTest(First);
    TestEqual(TEXT("Replay cannot apply damage twice"),Pawns[1]->GetVelrathAttributeSet()->GetHealth(),885.f);
    Clock->ApplyDamageBatchForTest(MakeBatch(2,0,0));
    TestEqual(TEXT("Zero damage preserves health"),Pawns[0]->GetVelrathAttributeSet()->GetHealth(),820.f);
    Clock->ApplyDamageBatchForTest(MakeBatch(3,115,180));
    TestEqual(TEXT("New action independently damages target"),Pawns[1]->GetVelrathAttributeSet()->GetHealth(),770.f);
    auto Unavailable = MakeBatch(4,115,0);
    Clock->UnregisterCombatActor(Pawns[1]);
    Clock->ApplyDamageBatchForTest(Unavailable);
    TestEqual(TEXT("Unavailable destination is skipped"),Pawns[1]->GetVelrathAttributeSet()->GetHealth(),770.f);
    Clock->RegisterCombatActor(Pawns[1]);
    auto VanishedSource = MakeBatch(5,0,35);
    // The destination still receives the saved result when the source reference expires.
    auto CopiedHits = MakeShared<FVelrathCombatHitBatch>(*VanishedSource.HitBatch);
    CopiedHits->Hits[1].Source.Actor.Reset();
    VanishedSource.HitBatch = CopiedHits;
    Clock->ApplyDamageBatchForTest(VanishedSource);
    TestEqual(TEXT("Missing source preserves accepted damage"),Pawns[0]->GetVelrathAttributeSet()->GetHealth(),605.f);
    TArray<FGameplayAbilitySpecHandle> ActiveHandles;
    for (auto* Pawn : Pawns)
    {
        auto* ASC = Pawn->GetAbilitySystemComponent();
        auto Handle = ASC->GiveAbility(FGameplayAbilitySpec(UVelrathTimedLightTestAbility::StaticClass(),1));
        TestTrue(TEXT("Living ability activated before lethal batch"),ASC->TryActivateAbility(Handle));
        ActiveHandles.Add(Handle);
    }
    Clock->ApplyDamageBatchForTest(MakeBatch(6,1000,1000));
    for (int32 I=0; I<2; ++I)
        TestFalse(TEXT("Death cancels active ability"),Pawns[I]->GetAbilitySystemComponent()->FindAbilitySpecFromHandle(ActiveHandles[I])->IsActive());
    for (auto* Pawn : Pawns)
    {
        TestEqual(TEXT("Lethal trades clamp both at zero"),Pawn->GetVelrathAttributeSet()->GetHealth(),0.f);
        TestEqual(TEXT("Damage never changes MaxHealth"),Pawn->GetVelrathAttributeSet()->GetMaxHealth(),1000.f);
        TestEqual(TEXT("Exactly one Dead tag"),Pawn->GetAbilitySystemComponent()->GetGameplayTagCount(VelrathGameplayTags::State_Life_Dead),1);
        Pawn->EnterDeadState();
        TestEqual(TEXT("Repeated death remains idempotent"),Pawn->GetAbilitySystemComponent()->GetGameplayTagCount(VelrathGameplayTags::State_Life_Dead),1);
    }
    for (auto* Pawn : Pawns) { Clock->UnregisterCombatActor(Pawn); Pawn->Destroy(); }
    for (auto* PC : Controllers) PC->Destroy();
    Clock->Deinitialize();
    return true;
}
#endif
