#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/VelrathStaggerLedger.h"
#include "Combat/VelrathCombatClockSubsystem.h"
#include "Abilities/VelrathAbilitySet.h"
#include "Abilities/VelrathBlockAbility.h"
#include "Tests/VelrathTestGameplayAbilities.h"
#include "Abilities/VELRATHGameplayTags.h"
#include "Attributes/VelrathAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Player/VelrathCharacter.h"
#include "Player/VelrathCharacterMovementComponent.h"
#include "Player/VelrathKnockbackSource.h"
#include "GameFramework/PlayerController.h"
#include "Tests/AutomationEditorCommon.h"
#include "Subsystems/SubsystemCollection.h"
#include "Engine/World.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVelrathStaggerDR, "VELRATH.Combat.CrowdControl.StaggerDR",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVelrathStaggerDR::RunTest(const FString&)
{
    FVelrathStaggerLedger L;
    TestEqual(TEXT("First"), L.Admit(100,18),18);
    TestEqual(TEXT("Absorbed prefix"),L.Admit(101,18),9);
    TestEqual(TEXT("Absorbed creates no event"),L.Events.Num(),1);
    TestEqual(TEXT("Second"),L.Admit(120,18),9);
    TestEqual(TEXT("Third rounds up"),L.Admit(140,18),5);
    FVelrathStaggerLedger Included, Excluded;
    Included.Admit(100,18); Excluded.Admit(100,18);
    TestEqual(TEXT("E=S-119 included"),Included.Admit(219,18),9);
    TestEqual(TEXT("E=S-120 excluded"),Excluded.Admit(220,18),18);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVelrathStaggerBudget, "VELRATH.Combat.CrowdControl.StaggerBudget",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVelrathStaggerBudget::RunTest(const FString&)
{
    FVelrathStaggerLedger L;
    for (uint64 T=100;T<141;++T) L.Occupied.Add(T);
    TestEqual(TEXT("41 plus partial one"),L.Admit(150,18),1);
    TestEqual(TEXT("42 suppresses"),L.Admit(160,18),0);
    TestEqual(TEXT("Suppression creates no event"),L.Events.Num(),1);
    FVelrathStaggerLedger Future;
    for (uint64 T=160;T<202;++T) Future.Occupied.Add(T);
    TestEqual(TEXT("Future reservations suppress earlier interval"),Future.Admit(150,18),0);
    Future.DropReservations(180);
    TestEqual(TEXT("Death retains elapsed occupancy"),Future.Occupied.Num(),20);
    TestEqual(TEXT("Reservation removal releases capacity"),Future.Admit(150,18),18);
    // Independently enumerate every rolling window on a reachable sequence.
    FVelrathStaggerLedger Sequence;
    TSet<uint64> All;
    for(uint64 S=1;S<400;++S)
    {
        const int32 D=Sequence.Admit(S,18);
        for(int32 I=0;I<D;++I) All.Add(S+I);
    }
    for(uint64 T=0;T<420;++T)
    {
        int32 Count=0;
        for(uint64 E:All) if(E>=T && E-T<120) ++Count;
        if(!TestTrue(TEXT("Every integer window respects 42/120"),Count<=42)) break;
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVelrathControlLifecycle, "VELRATH.Combat.CrowdControl.GASLifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVelrathControlLifecycle::RunTest(const FString&)
{
    auto* W=FAutomationEditorCommonUtils::CreateNewMap();
    FSubsystemCollection<UWorldSubsystem> Collection;
    auto* Clock=NewObject<UVelrathCombatClockSubsystem>(W);
    Clock->Initialize(Collection); Clock->OnWorldBeginPlay(*W);
    auto* P=W->SpawnActor<AVelrathCharacter>();
    P->SetStartupAbilitySet(LoadObject<UVelrathAbilitySet>(nullptr,TEXT("/Game/Abilities/DA_VelrathSharedStartup.DA_VelrathSharedStartup")));
    auto* PC=W->SpawnActor<APlayerController>(); PC->Possess(P); Clock->RegisterCombatActor(P);
    auto* ASC=P->GetAbilitySystemComponent();
    const float Health=P->GetVelrathAttributeSet()->GetHealth();
    const float Speed=P->GetVelrathCharacterMovement()->GetMaxSpeed();
    const uint64 Identity=Clock->AllocateActionInstanceId();
    auto Submit=[&](uint64 Tick)
    {
        if(Tick==1 || Tick==3 || Tick==4)
        {
            FGameplayTag Tag=Tick==4?VelrathGameplayTags::State_Control_Stagger:VelrathGameplayTags::State_Control_Flinch;
            TestTrue(TEXT("Server accepts open intent"),Clock->QueueControlIntent(P,P,Clock->GetClockEpoch(),Tick,Identity,Tag));
            TestFalse(TEXT("Duplicate rejected"),Clock->QueueControlIntent(P,P,Clock->GetClockEpoch(),Tick,Identity,Tag));
        }
    };
    auto Delegate=Clock->OnPreSnapshotSpending().AddLambda(Submit);
    Clock->DispatchCombatTickForTest(1);
    TestTrue(TEXT("Flinch installed after sealing"),ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_Flinch));
    TestEqual(TEXT("Flinch retains ordinary speed"),P->GetVelrathCharacterMovement()->GetMaxSpeed(),Speed);
    TestTrue(TEXT("Native Block opts into Flinch"),GetDefault<UVelrathBlockAbility>()->IsInterruptibleByFlinch());
    const auto* BlockSpec=ASC->FindAbilitySpecFromClass(UVelrathBlockAbility::StaticClass());
    if(TestNotNull(TEXT("Block spec"),BlockSpec))
        TestFalse(TEXT("Flinch rejects CanActivateAbility"),BlockSpec->Ability->CanActivateAbility(BlockSpec->Handle,ASC->AbilityActorInfo.Get()));
    Clock->DispatchCombatTickForTest(2);
    Clock->DispatchCombatTickForTest(3);
    Clock->DispatchCombatTickForTest(4);
    for(uint64 T=5;T<10;++T) Clock->DispatchCombatTickForTest(T);
    TestTrue(TEXT("Max-end refresh remains at 9"),ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_Flinch));
    Clock->DispatchCombatTickForTest(10);
    TestFalse(TEXT("Refreshed Flinch expires exactly at 10"),ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_Flinch));
    TestTrue(TEXT("Flinch removal preserves independent Stagger"),ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_Stagger));
    for(uint64 T=11;T<=23;++T) Clock->DispatchCombatTickForTest(T);
    TestFalse(TEXT("Stagger expires at start5 plus18"),ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_Stagger));
    TestEqual(TEXT("Control preserves Health"),P->GetVelrathAttributeSet()->GetHealth(),Health);
    const auto LastBatch=Clock->GetLastSealedBatch();
    Clock->OnPreSnapshotSpending().Remove(Delegate);
    Delegate=Clock->OnPreSnapshotSpending().AddLambda([&](uint64 Tick) {
        Clock->QueueControlIntent(P,P,Clock->GetClockEpoch(),Tick,Clock->AllocateActionInstanceId(),VelrathGameplayTags::State_Control_Stagger);
    });
    Clock->DispatchCombatTickForTest(24);
    TestTrue(TEXT("New Stagger installed"),ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_Stagger));
    P->EnterDeadState();
    TestFalse(TEXT("Death removes owned Stagger immediately"),ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_Stagger));
    TestEqual(TEXT("Previously sealed record unchanged"),LastBatch->CombatTick,uint64(23));
    Clock->DispatchCombatTickForTest(25);
    TestFalse(TEXT("Dead cannot receive new control"),ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_Stagger));
    Clock->OnPreSnapshotSpending().Remove(Delegate);
    Clock->UnregisterCombatActor(P); P->Destroy(); PC->Destroy(); Clock->Deinitialize();
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVelrathSlowLifecycle, "VELRATH.Combat.CrowdControl.SlowLifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVelrathSlowLifecycle::RunTest(const FString&)
{
    auto* W = FAutomationEditorCommonUtils::CreateNewMap();
    FSubsystemCollection<UWorldSubsystem> Collection;
    auto* Clock = NewObject<UVelrathCombatClockSubsystem>(W);
    Clock->Initialize(Collection); Clock->OnWorldBeginPlay(*W);
    auto* P = W->SpawnActor<AVelrathCharacter>();
    P->SetStartupAbilitySet(LoadObject<UVelrathAbilitySet>(nullptr, TEXT("/Game/Abilities/DA_VelrathSharedStartup.DA_VelrathSharedStartup")));
    auto* PC = W->SpawnActor<APlayerController>(); PC->Possess(P);
    Clock->RegisterCombatActor(P);
    auto* Movement = P->GetVelrathCharacterMovement();
    auto* ASC = P->GetAbilitySystemComponent();
    const uint64 A = Clock->AllocateActionInstanceId(), B = Clock->AllocateActionInstanceId();
    auto Binding = Clock->OnPreSnapshotSpending().AddLambda([&](uint64 Tick) {
        if (Tick == 1 || Tick == 11 || Tick == 21)
            TestTrue(TEXT("Slow intent accepted"), Clock->QueueControlIntent(P, P, Clock->GetClockEpoch(), Tick,
                Tick == 21 ? B : A, VelrathGameplayTags::Effect_Slow));
    });
    Clock->DispatchCombatTickForTest(1);
    TestTrue(TEXT("Slow tag installed"), ASC->HasMatchingGameplayTag(VelrathGameplayTags::Effect_Slow));
    TestTrue(TEXT("Walk composed once"), FMath::IsNearlyEqual(Movement->GetMaxSpeed(), 520.f * .7f));
    Movement->SetWantsToSprint(true);
    TestTrue(TEXT("Sprint composed once"), FMath::IsNearlyEqual(Movement->GetMaxSpeed(), 660.f * .7f));
    ASC->AddLooseGameplayTag(VelrathGameplayTags::State_Combat_LightAttack);
    TestTrue(TEXT("Attack excludes sprint then applies Slow"), FMath::IsNearlyEqual(Movement->GetMaxSpeed(), 520.f * .45f * .7f, .01f));
    ASC->RemoveLooseGameplayTag(VelrathGameplayTags::State_Combat_LightAttack);
    ASC->AddLooseGameplayTag(VelrathGameplayTags::State_Combat_Block);
    TestTrue(TEXT("Block excludes sprint then applies Slow"), FMath::IsNearlyEqual(Movement->GetMaxSpeed(), 520.f * .60f * .7f, .01f));
    ASC->RemoveLooseGameplayTag(VelrathGameplayTags::State_Combat_Block);
    for (uint64 T = 2; T <= 72; ++T) Clock->DispatchCombatTickForTest(T);
    TestEqual(TEXT("Independent source survives refreshed source expiry"), Movement->GetSlowMultiplier(), .7f);
    TestEqual(TEXT("Only independent source tag remains"), ASC->GetTagCount(VelrathGameplayTags::Effect_Slow), 1);
    PC->UnPossess(); PC->Possess(P); Clock->RegisterCombatActor(P);
    Movement->SetWantsToSprint(true);
    for (uint64 T = 73; T < 82; ++T) Clock->DispatchCombatTickForTest(T);
    TestEqual(TEXT("Active through end minus one after repossession"), Movement->GetSlowMultiplier(), .7f);
    Clock->DispatchCombatTickForTest(82);
    TestEqual(TEXT("Independent 60 ticks expires exactly"), Movement->GetSlowMultiplier(), 1.f);
    TestFalse(TEXT("Owned Slow tags removed"), ASC->HasMatchingGameplayTag(VelrathGameplayTags::Effect_Slow));
    TestTrue(TEXT("Held sprint restored from current state"), FMath::IsNearlyEqual(Movement->GetMaxSpeed(), 660.f));
    Clock->OnPreSnapshotSpending().Remove(Binding);
    Binding = Clock->OnPreSnapshotSpending().AddLambda([&](uint64 Tick) {
        Clock->QueueControlIntent(P, P, Clock->GetClockEpoch(), Tick, A, VelrathGameplayTags::Effect_Slow);
    });
    Clock->DispatchCombatTickForTest(83);
    P->EnterDeadState();
    TestEqual(TEXT("Death clears Slow immediately"), Movement->GetSlowMultiplier(), 1.f);
    TestFalse(TEXT("Death removes owned Slow tag"), ASC->HasMatchingGameplayTag(VelrathGameplayTags::Effect_Slow));
    Clock->OnPreSnapshotSpending().Remove(Binding);
    Clock->UnregisterCombatActor(P); P->Destroy(); PC->Destroy(); Clock->Deinitialize();
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVelrathRiftFallback, "VELRATH.Combat.CrowdControl.RiftFallback",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVelrathRiftFallback::RunTest(const FString&)
{
    auto* W = FAutomationEditorCommonUtils::CreateNewMap();
    FSubsystemCollection<UWorldSubsystem> Collection;
    auto* Clock = NewObject<UVelrathCombatClockSubsystem>(W);
    Clock->Initialize(Collection); Clock->OnWorldBeginPlay(*W);
    auto* P = W->SpawnActor<AVelrathCharacter>();
    P->SetStartupAbilitySet(LoadObject<UVelrathAbilitySet>(nullptr, TEXT("/Game/Abilities/DA_VelrathSharedStartup.DA_VelrathSharedStartup")));
    auto* PC = W->SpawnActor<APlayerController>(); PC->Possess(P);
    Clock->RegisterCombatActor(P);
    auto* Movement = P->GetVelrathCharacterMovement();
    auto* ASC = P->GetAbilitySystemComponent();
    const uint64 A = Clock->AllocateActionInstanceId(), B = Clock->AllocateActionInstanceId();
    auto Binding = Clock->OnPreSnapshotSpending().AddLambda([&](uint64 Tick) {
        if (Tick == 1)
            TestTrue(TEXT("Rift independent deadline"), Clock->QueueRiftSlowIntent(P,P,Clock->GetClockEpoch(),Tick,B,90));
        if (Tick == 1 || Tick == 11)
            TestTrue(TEXT("Slow intent accepted"), Clock->QueueControlIntent(P, P, Clock->GetClockEpoch(), Tick,
                A, VelrathGameplayTags::Effect_Slow));
    });
    Clock->DispatchCombatTickForTest(1);
    TestTrue(TEXT("Slow tag installed"), ASC->HasMatchingGameplayTag(VelrathGameplayTags::Effect_Slow));
    TestTrue(TEXT("Walk composed once"), FMath::IsNearlyEqual(Movement->GetMaxSpeed(), 520.f * .7f));
    Movement->SetWantsToSprint(true);
    TestTrue(TEXT("Sprint composed once"), FMath::IsNearlyEqual(Movement->GetMaxSpeed(), 660.f * .7f));
    ASC->AddLooseGameplayTag(VelrathGameplayTags::State_Combat_LightAttack);
    TestTrue(TEXT("Attack excludes sprint then applies Slow"), FMath::IsNearlyEqual(Movement->GetMaxSpeed(), 520.f * .45f * .7f, .01f));
    ASC->RemoveLooseGameplayTag(VelrathGameplayTags::State_Combat_LightAttack);
    ASC->AddLooseGameplayTag(VelrathGameplayTags::State_Combat_Block);
    TestTrue(TEXT("Block excludes sprint then applies Slow"), FMath::IsNearlyEqual(Movement->GetMaxSpeed(), 520.f * .60f * .7f, .01f));
    ASC->RemoveLooseGameplayTag(VelrathGameplayTags::State_Combat_Block);
    for (uint64 T = 2; T <= 72; ++T) Clock->DispatchCombatTickForTest(T);
    TestEqual(TEXT("Independent source survives refreshed source expiry"), Movement->GetSlowMultiplier(), .75f);
    TestEqual(TEXT("Only independent source tag remains"), ASC->GetTagCount(VelrathGameplayTags::Effect_Slow), 1);
    PC->UnPossess(); PC->Possess(P); Clock->RegisterCombatActor(P);
    Movement->SetWantsToSprint(true);
    for (uint64 T = 73; T < 90; ++T) Clock->DispatchCombatTickForTest(T);
    TestEqual(TEXT("Active through end minus one after repossession"), Movement->GetSlowMultiplier(), .75f);
    Clock->DispatchCombatTickForTest(90);
    TestEqual(TEXT("Independent 60 ticks expires exactly"), Movement->GetSlowMultiplier(), 1.f);
    TestFalse(TEXT("Owned Slow tags removed"), ASC->HasMatchingGameplayTag(VelrathGameplayTags::Effect_Slow));
    TestTrue(TEXT("Held sprint restored from current state"), FMath::IsNearlyEqual(Movement->GetMaxSpeed(), 660.f));
    Clock->OnPreSnapshotSpending().Remove(Binding);
    Binding = Clock->OnPreSnapshotSpending().AddLambda([&](uint64 Tick) {
        if(Tick==91 || Tick==92) Clock->QueueRiftSlowIntent(P,P,Clock->GetClockEpoch(),Tick,B,Tick==91 ? 200 : 93);
        if(Tick==93) Clock->QueueControlIntent(P, P, Clock->GetClockEpoch(), Tick, A, VelrathGameplayTags::Effect_Slow);
    });
    Clock->DispatchCombatTickForTest(91);
    TestEqual(TEXT("Independent Rift membership starts"),Movement->GetSlowMultiplier(),.75f);
    Clock->DispatchCombatTickForTest(92);
    TestEqual(TEXT("Membership leave removes only its own source"),Movement->GetSlowMultiplier(),1.f);
    Clock->DispatchCombatTickForTest(93);
    P->EnterDeadState();
    TestEqual(TEXT("Death clears Slow immediately"), Movement->GetSlowMultiplier(), 1.f);
    TestFalse(TEXT("Death removes owned Slow tag"), ASC->HasMatchingGameplayTag(VelrathGameplayTags::Effect_Slow));
    Clock->OnPreSnapshotSpending().Remove(Binding);
    Clock->UnregisterCombatActor(P); P->Destroy(); PC->Destroy(); Clock->Deinitialize();
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVelrathControlBoundaries, "VELRATH.Combat.CrowdControl.BoundariesAndRetirement",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVelrathControlBoundaries::RunTest(const FString&)
{
    auto* W = FAutomationEditorCommonUtils::CreateNewMap();
    FSubsystemCollection<UWorldSubsystem> Collection;
    auto* Clock = NewObject<UVelrathCombatClockSubsystem>(W);
    Clock->Initialize(Collection); Clock->OnWorldBeginPlay(*W);
    auto* P = W->SpawnActor<AVelrathCharacter>();
    P->SetStartupAbilitySet(LoadObject<UVelrathAbilitySet>(nullptr, TEXT("/Game/Abilities/DA_VelrathSharedStartup.DA_VelrathSharedStartup")));
    auto* PC = W->SpawnActor<APlayerController>(); PC->Possess(P); Clock->RegisterCombatActor(P);
    auto* ASC = P->GetAbilitySystemComponent();
    auto Binding = Clock->OnPreSnapshotSpending().AddLambda([&](uint64 Tick) {
        if (Tick == 1) Clock->QueueControlIntent(P, P, Clock->GetClockEpoch(), Tick,
            Clock->AllocateActionInstanceId(), VelrathGameplayTags::State_Control_Flinch);
        if (Tick == 8)
            for (int32 I = 0; I < 3; ++I) Clock->QueueControlIntent(P, P, Clock->GetClockEpoch(), Tick,
                Clock->AllocateActionInstanceId(), VelrathGameplayTags::State_Control_Stagger, I == 1 ? 18 : 6);
    });
    for (uint64 T = 1; T < 8; ++T) Clock->DispatchCombatTickForTest(T);
    TestTrue(TEXT("Unrefreshed Flinch lasts through tick7"), ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_Flinch));
    Clock->DispatchCombatTickForTest(8);
    TestFalse(TEXT("Flinch exact end2+6"), ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_Flinch));
    TestEqual(TEXT("Three same-tick requests own one Stagger"), ASC->GetTagCount(VelrathGameplayTags::State_Control_Stagger), 1);
    PC->UnPossess(); PC->Possess(P); Clock->RegisterCombatActor(P);
    for (uint64 T = 9; T < 27; ++T) Clock->DispatchCombatTickForTest(T);
    TestTrue(TEXT("Repossession preserves original end"), ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_Stagger));
    Clock->DispatchCombatTickForTest(27);
    TestFalse(TEXT("Simultaneous requests consume one first tier18"), ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_Stagger));
    Clock->OnPreSnapshotSpending().Remove(Binding);
    Binding = Clock->OnPreSnapshotSpending().AddLambda([&](uint64 Tick) {
        Clock->QueueControlIntent(P, P, Clock->GetClockEpoch(), Tick,
            Clock->AllocateActionInstanceId(), VelrathGameplayTags::State_Control_Stagger);
    });
    Clock->DispatchCombatTickForTest(28);
    TestTrue(TEXT("Control before retirement"), ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_Stagger));
    Clock->UnregisterCombatActor(P);
    TestFalse(TEXT("Retirement removes owned effect"), ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_Stagger));
    Clock->OnPreSnapshotSpending().Remove(Binding);
    P->Destroy(); PC->Destroy(); Clock->Deinitialize();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVelrathControlOverlap, "VELRATH.Combat.CrowdControl.OverlapActionsAndReplacement",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVelrathControlOverlap::RunTest(const FString&)
{
    auto* W=FAutomationEditorCommonUtils::CreateNewMap();
    FSubsystemCollection<UWorldSubsystem> Collection;
    auto* Clock=NewObject<UVelrathCombatClockSubsystem>(W);
    Clock->Initialize(Collection); Clock->OnWorldBeginPlay(*W);
    auto* Startup=LoadObject<UVelrathAbilitySet>(nullptr,TEXT("/Game/Abilities/DA_VelrathSharedStartup.DA_VelrathSharedStartup"));
    auto* P=W->SpawnActor<AVelrathCharacter>(); P->SetStartupAbilitySet(Startup);
    auto* PC=W->SpawnActor<APlayerController>(); PC->Possess(P); Clock->RegisterCombatActor(P);
    auto* ASC=P->GetAbilitySystemComponent();
    const auto* Block=ASC->FindAbilitySpecFromClass(UVelrathBlockAbility::StaticClass());
    if (!TestNotNull(TEXT("Block spec"),Block)) return false;
    auto CanBlock=[&]() { return Block->Ability->CanActivateAbility(Block->Handle,ASC->AbilityActorInfo.Get()); };
    auto Binding=Clock->OnPreSnapshotSpending().AddLambda([&](uint64 T) {
        if(T==1 || T==3) Clock->QueueControlIntent(P,P,Clock->GetClockEpoch(),T,Clock->AllocateActionInstanceId(),VelrathGameplayTags::State_Control_Flinch);
        if(T==4) Clock->QueueControlIntent(P,P,Clock->GetClockEpoch(),T,Clock->AllocateActionInstanceId(),VelrathGameplayTags::State_Control_Stagger);
    });
    for(uint64 T=1;T<23;++T)
    {
        Clock->DispatchCombatTickForTest(T);
        if(T==5) { PC->UnPossess(); PC->Possess(P); Clock->RegisterCombatActor(P); }
        if(T==2)
        {
            auto* M=P->GetVelrathCharacterMovement();
            P->SetActorLocation(FVector(0,0,500));
            M->InitializeComponent(); M->SetUpdatedComponent(P->GetCapsuleComponent());
            M->GravityScale=0; M->SetMovementMode(MOVE_Falling); M->Velocity=FVector(100,0,0);
            const FVector Before=P->GetActorLocation();
            M->PerformKnockbackMovementForTest(1.f/60.f);
            TestTrue(TEXT("Flinch preserves actual ordinary physical movement"),P->GetActorLocation().X>Before.X);
        }
        ASC->CancelAllAbilities();
        TestFalse(TEXT("Actual Block admission denied throughout control even after ordinary cancel"),CanBlock());
        if(T==10) TestFalse(TEXT("Flinch exact max expiry without additive duration"),ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_Flinch));
    }
    Clock->DispatchCombatTickForTest(23);
    TestTrue(TEXT("Block admission resumes at Stagger endpoint"),CanBlock());
    // Real blocked damage exhausts Stamina and installs the independent clock-owned GuardBreak.
    ASC->SetNumericAttributeBase(UVelrathAttributeSet::GetStaminaAttribute(),1.f);
    auto Hits=MakeShared<FVelrathCombatHitBatch>(); Hits->ClockEpoch=Clock->GetClockEpoch(); Hits->CombatTick=24;
    FVelrathCombatHitResult Hit; Hit.Target.Actor=P; Hit.TargetCombatId=Clock->GetCombatActorId(P); Hit.bBlocked=true; Hits->Hits.Add(Hit);
    FVelrathCombatDamageBatch Damage; Damage.HitBatch=Hits; Damage.Results.Add({0,0,10});
    Clock->ApplyDamageBatchForTest(Damage);
    Clock->OnPreSnapshotSpending().Remove(Binding);
    Binding=Clock->OnPreSnapshotSpending().AddLambda([&](uint64 T) {
        if(T==59) Clock->QueueControlIntent(P,P,Clock->GetClockEpoch(),T,Clock->AllocateActionInstanceId(),VelrathGameplayTags::State_Control_Stagger);
        if(T==25) for(FGameplayTag Tag:{FGameplayTag(VelrathGameplayTags::State_Control_Flinch),FGameplayTag(VelrathGameplayTags::State_Control_Stagger)})
            Clock->QueueControlIntent(P,P,Clock->GetClockEpoch(),T,Clock->AllocateActionInstanceId(),Tag);
    });
    for(uint64 T=25;T<61;++T)
    {
        Clock->DispatchCombatTickForTest(T);
        TestTrue(TEXT("GuardBreak keeps its full independent deadline"),ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_GuardBreak));
        TestFalse(TEXT("Control cleanup cannot enable Block under GuardBreak"),CanBlock());
    }
    Clock->DispatchCombatTickForTest(61);
    TestFalse(TEXT("GuardBreak exact expiry"),ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_GuardBreak));
    // Restore the resource prerequisite so admission measures remaining control only.
    ASC->SetNumericAttributeBase(UVelrathAttributeSet::GetStaminaAttribute(),100.f);
    for(uint64 T=61;T<65;++T)
    {
        if(T>61) Clock->DispatchCombatTickForTest(T);
        TestFalse(TEXT("Remaining Stagger still denies actions after GuardBreak expiry"),CanBlock());
    }
    Clock->DispatchCombatTickForTest(65);
    TestTrue(TEXT("Independent Stagger expires exactly after GuardBreak"),CanBlock());
    TestTrue(TEXT("Sealed hit remains blocked through overlap and cleanup"),Hits->Hits[0].bBlocked);
    Clock->OnPreSnapshotSpending().Remove(Binding);
    Binding=Clock->OnPreSnapshotSpending().AddLambda([&](uint64 T) {
        if(T==66) Clock->QueueControlIntent(P,P,Clock->GetClockEpoch(),T,Clock->AllocateActionInstanceId(),VelrathGameplayTags::State_Control_Flinch);
    });
    Clock->DispatchCombatTickForTest(66);
    P->EnterDeadState();
    TestFalse(TEXT("Death removes active Flinch immediately"),ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_Flinch));
    Clock->OnPreSnapshotSpending().Remove(Binding);
    Clock->UnregisterCombatActor(P);
    auto* Replacement=W->SpawnActor<AVelrathCharacter>(); Replacement->SetStartupAbilitySet(Startup);
    PC->UnPossess(); PC->Possess(Replacement); Clock->RegisterCombatActor(Replacement);
    auto* NewASC=Replacement->GetAbilitySystemComponent();
    const auto* NewBlock=NewASC->FindAbilitySpecFromClass(UVelrathBlockAbility::StaticClass());
    TestTrue(TEXT("Replacement respawn permits actions with fresh state"),NewBlock && NewBlock->Ability->CanActivateAbility(NewBlock->Handle,NewASC->AbilityActorInfo.Get()));
    TestTrue(TEXT("Replacement has fresh combat identity"),Clock->GetCombatActorId(Replacement)!=Hit.TargetCombatId);
    Clock->UnregisterCombatActor(Replacement); Replacement->Destroy(); P->Destroy(); PC->Destroy(); Clock->Deinitialize();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVelrathControlCatchup, "VELRATH.Combat.CrowdControl.CatchupIntervalsAndActions",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVelrathControlCatchup::RunTest(const FString&)
{
    auto Run=[&](int32 Chunk) {
        TArray<int32> States;
        auto* W=FAutomationEditorCommonUtils::CreateNewMap();
        FSubsystemCollection<UWorldSubsystem> Collection;
        auto* Clock=NewObject<UVelrathCombatClockSubsystem>(W);
        Clock->Initialize(Collection); Clock->OnWorldBeginPlay(*W);
        auto* P=W->SpawnActor<AVelrathCharacter>();
        P->SetStartupAbilitySet(LoadObject<UVelrathAbilitySet>(nullptr,TEXT("/Game/Abilities/DA_VelrathSharedStartup.DA_VelrathSharedStartup")));
        auto* PC=W->SpawnActor<APlayerController>(); PC->Possess(P); Clock->RegisterCombatActor(P);
        auto* ASC=P->GetAbilitySystemComponent();
        const auto* Block=ASC->FindAbilitySpecFromClass(UVelrathBlockAbility::StaticClass());
        Clock->OnPreSnapshotSpending().AddLambda([&](uint64 T) {
            if(T==1 || T==20 || T==30) Clock->QueueControlIntent(P,P,Clock->GetClockEpoch(),T,Clock->AllocateActionInstanceId(),VelrathGameplayTags::State_Control_Stagger);
        });
        Clock->OnCombatStep().AddLambda([&](uint64 T) {
            const bool Active=ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_Stagger);
            States.Add(Active ? 1 : 0);
            TestEqual(TEXT("Runtime DR intervals18/9/5 including post-seal restriction"),Active,T<20 || (T>=20 && T<30) || (T>=30 && T<36));
            if(Block) TestEqual(TEXT("Actual Block admission follows control calendar"),Block->Ability->CanActivateAbility(Block->Handle,ASC->AbilityActorInfo.Get()),!Active);
        });
        for(int32 I=0;I<40;I+=Chunk) Clock->Tick(float(Chunk)/60.f+0.0000001f);
        TestEqual(TEXT("All logical steps dispatched"),States.Num(),40);
        Clock->UnregisterCombatActor(P); P->Destroy(); PC->Destroy(); Clock->Deinitialize();
        return States;
    };
    const auto Single=Run(1), Catchup=Run(8);
    TestTrue(TEXT("Catch-up preserves final intervals and action restrictions"),Single==Catchup);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVelrathKnockbackClock, "VELRATH.Combat.CrowdControl.KnockbackClock",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVelrathKnockbackClock::RunTest(const FString&)
{
    auto* W = FAutomationEditorCommonUtils::CreateNewMap();
    FSubsystemCollection<UWorldSubsystem> Collection;
    auto* Clock = NewObject<UVelrathCombatClockSubsystem>(W);
    Clock->Initialize(Collection); Clock->OnWorldBeginPlay(*W);
    auto* Source = W->SpawnActor<AVelrathCharacter>();
    auto* Target = W->SpawnActor<AVelrathCharacter>();
    Source->SetActorLocation(FVector(0,0,500)); Target->SetActorLocation(FVector(300,0,500));
    auto* Startup = LoadObject<UVelrathAbilitySet>(nullptr,TEXT("/Game/Abilities/DA_VelrathSharedStartup.DA_VelrathSharedStartup"));
    Source->SetStartupAbilitySet(Startup); Target->SetStartupAbilitySet(Startup);
    auto* A = W->SpawnActor<APlayerController>(); auto* B = W->SpawnActor<APlayerController>();
    A->Possess(Source); B->Possess(Target);
    Clock->RegisterCombatActor(Source); Clock->RegisterCombatActor(Target);
    auto* M = Target->GetVelrathCharacterMovement();
    auto* OtherSource = W->SpawnActor<AVelrathCharacter>();
    OtherSource->SetActorLocation(FVector(600,0,500));
    OtherSource->SetStartupAbilitySet(Startup);
    auto* OtherController = W->SpawnActor<APlayerController>();
    OtherController->Possess(OtherSource);
    Clock->RegisterCombatActor(OtherSource);
    const uint64 OtherId = Clock->AllocateActionInstanceId();
    const uint64 Id = Clock->AllocateActionInstanceId();
    auto Binding = Clock->OnPreSnapshotSpending().AddLambda([&](uint64 Tick) {
        if (Tick == 1)
            TestTrue(TEXT("Higher-key request arrives first"),Clock->QueueControlIntent(OtherSource,Target,Clock->GetClockEpoch(),Tick,OtherId,VelrathGameplayTags::Effect_Knockback));
        if (Tick == 1 || Tick == 4)
            TestTrue(TEXT("Open authoritative intent"), Clock->QueueControlIntent(Source,Target,Clock->GetClockEpoch(),Tick,Id,VelrathGameplayTags::Effect_Knockback));
    });
    Clock->DispatchCombatTickForTest(1);
    TestTrue(TEXT("Installed post seal"), M->IsKnockbackActive());
    auto SourceState=StaticCastSharedPtr<FVelrathKnockbackSource>(M->GetRootMotionSource(TEXT("VelrathKnockback")));
    TestTrue(TEXT("Stable lower actor key wins despite reverse submission"),SourceState && SourceState->Force.X>0);
    const FVector CatchupStart=Target->GetActorLocation();
    B->UnPossess(); B->Possess(Target);
    Clock->RegisterCombatActor(Target);
    TestTrue(TEXT("Repossession preserves source identity"),SourceState==M->GetRootMotionSource(TEXT("VelrathKnockback")));
    for (uint64 Tick=2; Tick<14; ++Tick) {
        Clock->DispatchCombatTickForTest(Tick);
        TestTrue(TEXT("Active for twelve half-open ticks"), M->IsKnockbackActive());
    }
    TestTrue(TEXT("Clock catch-up does not integrate extra physical travel"),CatchupStart.Equals(Target->GetActorLocation()));
    Clock->DispatchCombatTickForTest(14);
    TestFalse(TEXT("Expires before tick14, active request did not extend"), M->IsKnockbackActive());
    TestTrue(TEXT("Horizontal source validates direction"), M->StartAuthoritativeKnockback(FVector(1,0,9)));
    const FVector Before = Target->GetActorLocation();
    FHitResult Hit;
    M->MoveUpdatedComponent(FVector(200,0,0), Target->GetActorQuat(), true, &Hit);
    TestEqual(TEXT("Swept travel capped at150"), Target->GetActorLocation().X-Before.X, 150.);
    TestEqual(TEXT("No vertical launch"), Target->GetActorLocation().Z, Before.Z);
    Clock->UnregisterCombatActor(Target);
    TestFalse(TEXT("Retirement removes source"), M->IsKnockbackActive());
    Clock->OnPreSnapshotSpending().Remove(Binding);
    Clock->RegisterCombatActor(Target);
    TestTrue(TEXT("Start before death"),M->StartAuthoritativeKnockback(FVector::ForwardVector));
    Target->EnterDeadState();
    TestFalse(TEXT("Death removes Knockback immediately"),M->IsKnockbackActive());
    auto* Replacement=W->SpawnActor<AVelrathCharacter>();
    TestFalse(TEXT("Replacement respawn inherits no source"),Replacement->GetVelrathCharacterMovement()->IsKnockbackActive());
    Replacement->Destroy(); OtherSource->Destroy(); OtherController->Destroy();
    Source->Destroy(); Target->Destroy(); A->Destroy(); B->Destroy(); Clock->Deinitialize();
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVelrathKnockbackPhysical, "VELRATH.Combat.CrowdControl.KnockbackPhysical",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVelrathKnockbackPhysical::RunTest(const FString&)
{
    auto* W = FAutomationEditorCommonUtils::CreateNewMap();
    auto* P = W->SpawnActor<AVelrathCharacter>();
    auto* C = W->SpawnActor<APlayerController>();
    P->SetStartupAbilitySet(LoadObject<UVelrathAbilitySet>(nullptr,TEXT("/Game/Abilities/DA_VelrathSharedStartup.DA_VelrathSharedStartup")));
    C->Possess(P);
    P->SetActorLocation(FVector(0,0,500));
    auto* M = P->GetVelrathCharacterMovement();
    M->InitializeComponent();
    M->SetUpdatedComponent(P->GetCapsuleComponent());
    M->GravityScale = 0;
    M->SetMovementMode(MOVE_Falling);
    TestTrue(TEXT("Authority starts source"), M->StartAuthoritativeKnockback(FVector(1,0,4)));
    const FVector Start = P->GetActorLocation();
    for (int32 I=0; I<12; ++I)
    {
        P->SetActorRotation(FRotator(0,I*20,0));
        M->PerformKnockbackMovementForTest(1.f/60.f);
        TestTrue(TEXT("Frozen direction"), FMath::Abs(P->GetActorLocation().Y-Start.Y)<.01);
        TestTrue(TEXT("Cap"), FVector::Dist2D(Start,P->GetActorLocation())<=150.01);
    }
    AddInfo(FString::Printf(TEXT("Physical Start=%s End=%s Velocity=%s Mode=%d"),*Start.ToString(),*P->GetActorLocation().ToString(),*M->Velocity.ToString(),int32(M->MovementMode)));
    TestTrue(TEXT("RMS physically reaches150"), FMath::Abs(P->GetActorLocation().X-Start.X-150.)<.01);
    TestTrue(TEXT("No launch"), FMath::Abs(P->GetActorLocation().Z-Start.Z)<.01);
    TestFalse(TEXT("Cap removes source"), M->IsKnockbackActive());
    M->Velocity = FVector(100,0,0);
    M->PerformKnockbackMovementForTest(1.f/60.f);
    TestTrue(TEXT("Ordinary movement resumes"), P->GetActorLocation().X>Start.X+150.);
    auto* Wall = W->SpawnActor<AActor>();
    auto* Box = NewObject<UBoxComponent>(Wall);
    Wall->SetRootComponent(Box);
    Box->SetBoxExtent(FVector(10,500,500));
    Box->SetCollisionProfileName(TEXT("BlockAll"));
    Box->RegisterComponent();
    const FVector WallStart=P->GetActorLocation();
    Wall->SetActorLocation(WallStart+FVector(100,0,0));
    TestTrue(TEXT("Restart after cap"), M->StartAuthoritativeKnockback(FVector::ForwardVector));
    for (int32 I=0; I<12; ++I) M->PerformKnockbackMovementForTest(1.f/60.f);
    TestFalse(TEXT("Wall terminates source"), M->IsKnockbackActive());
    TestTrue(TEXT("Wall clips travel"), P->GetActorLocation().X-WallStart.X<90.);
    FHitResult Penetration;
    M->MoveUpdatedComponent(FVector::ZeroVector,P->GetActorQuat(),true,&Penetration);
    TestFalse(TEXT("No penetration"), Penetration.bStartPenetrating);
    Wall->Destroy(); P->Destroy(); C->Destroy();
    return true;
}
#endif

