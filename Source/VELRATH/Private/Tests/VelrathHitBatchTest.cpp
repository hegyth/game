#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Subsystems/SubsystemCollection.h"
#include "Combat/VelrathCombatClockSubsystem.h"
#include "Combat/VelrathCombatQueryComponent.h"
#include "Abilities/VELRATHGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "Attributes/VelrathAttributeSet.h"
#include "Player/VelrathCharacter.h"
#include "GameFramework/PlayerController.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Tests/AutomationEditorCommon.h"
#include "Tests/VelrathTestGameplayAbilities.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVelrathHitBatchTest, "VELRATH.Combat.HitBatch.SnapshotTradesAndOrder",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVelrathHitBatchTest::RunTest(const FString& Parameters)
{
    UWorld* W = FAutomationEditorCommonUtils::CreateNewMap();
    FSubsystemCollection<UWorldSubsystem> Collection;
    FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    TArray<FString> Baselines;
    for (int32 Mode = 0; Mode < 2; ++Mode)
    for (int32 Seed = 0; Seed < 8; ++Seed)
    {
        auto* Clock = NewObject<UVelrathCombatClockSubsystem>(W);
        Clock->Initialize(Collection);
        Clock->OnWorldBeginPlay(*W);
        TArray<AVelrathCharacter*> Pawns;
        TArray<APlayerController*> Controllers;
        TArray<UVelrathCombatGameplayAbility*> Abilities;
        for (int32 I = 0; I < 3; ++I)
        {
            auto* Pawn = W->SpawnActor<AVelrathCharacter>(FVector(I == 0 ? 0 : I == 1 ? 150 : 230,0,0),
                FRotator(0,I == 0 ? 0 : 180,0), Spawn);
            auto* PC = W->SpawnActor<APlayerController>();
            AddExpectedError(TEXT("StartupAbilitySet is not configured"), EAutomationExpectedErrorFlags::Contains, 1);
            PC->Possess(Pawn);
            Pawns.Add(Pawn); Controllers.Add(PC);
            TestEqual(TEXT("Monotonic nonzero actor ID"), Clock->RegisterCombatActor(Pawn), uint64(I+1));
            auto* ASC = Pawn->GetAbilitySystemComponent();
            ASC->SetNumericAttributeBase(UVelrathAttributeSet::GetMaxHealthAttribute(),1000.f);
            ASC->SetNumericAttributeBase(UVelrathAttributeSet::GetHealthAttribute(),1000.f);
            const bool Heavy = Mode == 1 && I == 1;
            const auto Handle = ASC->GiveAbility(FGameplayAbilitySpec(Heavy ? UVelrathTimedHeavyTestAbility::StaticClass() : UVelrathTimedLightTestAbility::StaticClass(),1));
            if (!TestTrue(TEXT("Activate GAS action"), ASC->TryActivateAbility(Handle))) return false;
            auto* A = Cast<UVelrathCombatGameplayAbility>(ASC->FindAbilitySpecFromHandle(Handle)->GetPrimaryInstance());
            const uint64 Id = Clock->AllocateActionInstanceId();
            TestTrue(TEXT("Begin exact timing"), Heavy ? Cast<UVelrathTimedHeavyTestAbility>(A)->BeginTimingForTest(90,Id) : Cast<UVelrathTimedLightTestAbility>(A)->BeginTimingForTest(100,Id));
            Abilities.Add(A);
        }
        // Multiple components still represent one canonical combat pawn.
        auto* Extra = NewObject<UCapsuleComponent>(Pawns[1]); Extra->RegisterComponent();
        Controllers[0]->UnPossess();
        AddExpectedError(TEXT("StartupAbilitySet is not configured"), EAutomationExpectedErrorFlags::Contains, 1);
        Controllers[0]->Possess(Pawns[0]);
        TestEqual(TEXT("Repossession and repeated registration preserve ID"), Clock->RegisterCombatActor(Pawns[0]), 1ull);
        FRandomStream Random(Seed);
        TArray<int32> Order{0,1,2};
        for (int32 I=2; I>0; --I) Order.Swap(I,Random.RandRange(0,I));
        for (int32 I : Order) Clock->RegisterAction(Abilities[I]);
        Clock->DispatchCombatTickForTest(111);
        // In mixed timing B is not Active either (local 21).
        TestEqual(TEXT("No results before Active"), Clock->GetLastSealedBatch()->Hits.Num(),0);
        TArray<float> MaxHealthBefore;
        TArray<int32> EffectsBefore;
        for (auto* Pawn : Pawns)
        {
            MaxHealthBefore.Add(Pawn->GetVelrathAttributeSet()->GetMaxHealth());
            EffectsBefore.Add(Pawn->GetAbilitySystemComponent()->GetActiveEffects(FGameplayEffectQuery()).Num());
        }
        Clock->DispatchCombatTickForTest(112);
        for (int32 I=0; I<Pawns.Num(); ++I)
        {
            TestEqual(TEXT("Calculation preserves MaxHealth"), Pawns[I]->GetVelrathAttributeSet()->GetMaxHealth(), MaxHealthBefore[I]);
            TestEqual(TEXT("Calculation adds no active effects"), Pawns[I]->GetAbilitySystemComponent()->GetActiveEffects(FGameplayEffectQuery()).Num(), EffectsBefore[I]);
        }
        auto Sealed = Clock->GetLastSealedBatch();
        if (!TestEqual(TEXT("Both mutual hits and all multi-target contacts"), Sealed->Hits.Num(),5)) return false;
        const auto DamageBatch = Clock->GetLastDamageBatch();
        TestTrue(TEXT("Damage retains exact sealed batch"), DamageBatch->HitBatch == Sealed);
        TestEqual(TEXT("One calculation per contact"), DamageBatch->Results.Num(), 5);
        for (int32 I=0; I<5; ++I)
        {
            TestEqual(TEXT("Ordered damage contact index"), DamageBatch->Results[I].HitIndex, I);
            TestEqual(TEXT("Exact trade damage"), DamageBatch->Results[I].Damage,
                Mode == 1 && Sealed->Hits[I].AttackerCombatId == 2 ? 180 : 115);
        }
        FString Keys;
        for (const auto& Hit : Sealed->Hits)
        {
            Keys += FString::Printf(TEXT("%llu/%llu/%llu/%llu;"),Hit.CombatTick,Hit.AttackerCombatId,Hit.ActionInstanceId,Hit.TargetCombatId);
            TestEqual(TEXT("Source uses same tick snapshot"),Hit.Source.Geometry.Tick,112ull);
            TestEqual(TEXT("Target uses same tick snapshot"),Hit.Target.Geometry.Tick,112ull);
            TestEqual(TEXT("Snapshot target lifetime ID"),Hit.Target.CombatActorId,Hit.TargetCombatId);
            int32 TotalDamage = 0;
            for (const auto& Result : DamageBatch->Results)
                if (Sealed->Hits[Result.HitIndex].TargetCombatId == Hit.TargetCombatId) TotalDamage += Result.Damage;
            TestEqual(TEXT("Sealed pipeline applies exact independent target damage"),
                Hit.Target.Actor->GetVelrathAttributeSet()->GetHealth(),1000.f-TotalDamage);
            TestEqual(TEXT("Copied attack type"),Hit.AttackType,Abilities[int32(Hit.AttackerCombatId-1)]->GetCombatStateTag());
        }
        const FString Expected = TEXT("112/1/1/2;112/1/1/3;112/2/2/1;112/3/3/1;112/3/3/2;");
        TestEqual(TEXT("HIT-05/06 exact ordered results"),Keys,Expected);
        if (Seed == 0) Baselines.Add(Keys);
        else TestEqual(TEXT("Seeded callback permutation and replay preserve all keys"),Keys,Baselines[Mode]);
        Clock->DispatchCombatTickForTest(112);
        Clock->DispatchCombatTickForTest(110);
        TestTrue(TEXT("Sealed tick cannot be reopened"),Clock->GetLastSealedBatch() == Sealed);
        Clock->DispatchCombatTickForTest(113);
        TestEqual(TEXT("Repeated Active contact deduplicated"),Clock->GetLastSealedBatch()->Hits.Num(),0);
        TestEqual(TEXT("Duplicate yields no damage"),Clock->GetLastDamageBatch()->Results.Num(),0);
        for (auto* A : Abilities) Clock->UnregisterAction(A);
        TestTrue(TEXT("Downstream terminal transition"),Pawns[0]->EnterDeadState());
        Pawns[1]->GetAbilitySystemComponent()->CancelAllAbilities();
        const auto OldId = Clock->GetCombatActorId(Pawns[2]);
        Clock->UnregisterCombatActor(Pawns[2]); Pawns[2]->Destroy();
        TestEqual(TEXT("Destroyed mapping removed"),Clock->GetCombatActorId(Pawns[2]),0ull);
        auto* Replacement = W->SpawnActor<AVelrathCharacter>(FVector(180,0,0),FRotator::ZeroRotator,Spawn);
        TestTrue(TEXT("Replacement never reuses ID"),Clock->RegisterCombatActor(Replacement)>OldId);
        for (int32 I=0; I<5; ++I)
            TestEqual(TEXT("Cancel/destroy/respawn preserve damage"), DamageBatch->Results[I].Damage,
                Mode == 1 && Sealed->Hits[I].AttackerCombatId == 2 ? 180 : 115);
        TestEqual(TEXT("Terminal cleanup cannot rewrite sealed trades"),Sealed->Hits.Num(),5);
        TestTrue(TEXT("Destroyed weak target expires"),!Sealed->Hits[1].Target.Actor.IsValid());
        TestEqual(TEXT("Source values survive death"),Sealed->Hits[0].Source.CombatActorId,1ull);
        TestFalse(TEXT("Sealed source was alive at capture"),Sealed->Hits[0].Source.Tags.HasTag(VelrathGameplayTags::State_Life_Dead));
        // Ended actions still in a frozen list cannot submit new contacts.
        Clock->RegisterAction(Abilities[0]); Clock->RegisterAction(Abilities[1]);
        Clock->DispatchCombatTickForTest(114);
        TestEqual(TEXT("Cancel/death exclude later ticks"),Clock->GetLastSealedBatch()->Hits.Num(),0);
        for (auto* Pawn : Pawns) { Clock->UnregisterCombatActor(Pawn); if (IsValid(Pawn)) Pawn->Destroy(); }
        Clock->UnregisterCombatActor(Replacement); Replacement->Destroy();
        for (auto* PC : Controllers) PC->Destroy();
        Clock->OnWorldEndPlay(*W);
        TestFalse(TEXT("World end drops batch"),Clock->GetLastSealedBatch().IsValid());
        Clock->Deinitialize();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVelrathHitBatchClockTest, "VELRATH.Combat.HitBatch.CatchUpAndIdentity",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVelrathHitBatchClockTest::RunTest(const FString& Parameters)
{
    UWorld* W = FAutomationEditorCommonUtils::CreateNewMap();
    auto* Clock = NewObject<UVelrathCombatClockSubsystem>(W);
    FSubsystemCollection<UWorldSubsystem> Collection;
    Clock->Initialize(Collection);
    auto* A = W->SpawnActor<AVelrathCharacter>();
    TestEqual(TEXT("Registration waits for epoch"),Clock->RegisterCombatActor(A),0ull);
    Clock->OnWorldBeginPlay(*W);
    TestEqual(TEXT("Deferred registration retains event order"),Clock->GetCombatActorId(A),1ull);
    Clock->SetNextCombatActorIdForTest(MAX_uint64);
    auto* B = W->SpawnActor<AVelrathCharacter>();
    TestEqual(TEXT("Last uint64 value usable once"),Clock->RegisterCombatActor(B),uint64(MAX_uint64));
    auto* C = W->SpawnActor<AVelrathCharacter>();
    AddExpectedError(TEXT("CombatActorId exhausted"),EAutomationExpectedErrorFlags::Contains,1);
    TestEqual(TEXT("Overflow fails closed"),Clock->RegisterCombatActor(C),0ull);
    A->SetActorLocation(FVector::ZeroVector); A->SetActorRotation(FRotator::ZeroRotator);
    B->SetActorLocation(FVector(150,0,0));
    auto* PC = W->SpawnActor<APlayerController>();
    AddExpectedError(TEXT("StartupAbilitySet is not configured"),EAutomationExpectedErrorFlags::Contains,1);
    PC->Possess(A);
    auto* ASC = A->GetAbilitySystemComponent();
    const auto Handle = ASC->GiveAbility(FGameplayAbilitySpec(UVelrathTimedLightTestAbility::StaticClass(),1));
    TestTrue(TEXT("Catch-up GAS activation"),ASC->TryActivateAbility(Handle));
    auto* Ability = Cast<UVelrathTimedLightTestAbility>(ASC->FindAbilitySpecFromHandle(Handle)->GetPrimaryInstance());
    Ability->BeginTimingForTest(0,Clock->AllocateActionInstanceId()); Clock->RegisterAction(Ability);
    TArray<TSharedPtr<const FVelrathCombatHitBatch>> Batches;
    TArray<TSharedPtr<const FVelrathCombatDamageBatch>> DamageBatches;
    Clock->OnBatchSealed().AddLambda([&](const auto&) { Batches.Add(Clock->GetLastSealedBatch()); DamageBatches.Add(Clock->GetLastDamageBatch()); });
    Clock->Tick(0.25f);
    TestEqual(TEXT("Eight-step catch-up cap"),Batches.Num(),8);
    Clock->Tick(0);
    TestEqual(TEXT("Backlog drains into separate batches"),Batches.Num(),15);
    for(int32 I=0;I<Batches.Num();++I)
    {
        TestTrue(TEXT("Catch-up preserves damage batch identity"), DamageBatches[I]->HitBatch == Batches[I]);
        TestEqual(TEXT("Catch-up damage contact count"), DamageBatches[I]->Results.Num(), Batches[I]->Hits.Num());
        for (const auto& Result : DamageBatches[I]->Results)
            TestEqual(TEXT("Catch-up exact Light damage"), Result.Damage, 115);
        TestEqual(TEXT("Contiguous immutable ticks"),Batches[I]->CombatTick,uint64(I+1));
        TestEqual(TEXT("Epoch namespace"),Batches[I]->ClockEpoch,Clock->GetClockEpoch());
    }
    TestEqual(TEXT("Catch-up first Active batch has one hit"),Batches[11]->Hits.Num(),1);
    if (Batches[11]->Hits.Num() == 1)
    {
        TestEqual(TEXT("Catch-up exact attacker key"),Batches[11]->Hits[0].AttackerCombatId,1ull);
        TestEqual(TEXT("Catch-up exact target key"),Batches[11]->Hits[0].TargetCombatId,uint64(MAX_uint64));
    }
    TestEqual(TEXT("Following catch-up batch deduplicates"),Batches[12]->Hits.Num(),0);
    ASC->CancelAllAbilities(); Clock->UnregisterAction(Ability); PC->Destroy();
    Clock->OnWorldEndPlay(*W);
    TestEqual(TEXT("World end clears registry"),Clock->GetCombatActorId(A),0ull);
    A->Destroy(); B->Destroy(); C->Destroy();
    Clock->Deinitialize();
    return true;
}
#endif
