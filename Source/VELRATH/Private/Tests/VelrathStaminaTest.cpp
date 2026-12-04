#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Subsystems/SubsystemCollection.h"
#include "Combat/VelrathCombatClockSubsystem.h"
#include "Abilities/VelrathAbilitySet.h"
#include "AbilitySystemComponent.h"
#include "Attributes/VelrathAttributeSet.h"
#include "Player/VelrathCharacter.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "Tests/AutomationEditorCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVelrathStaminaTest, "VELRATH.Combat.Stamina.Accounting",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVelrathStaminaTest::RunTest(const FString& Parameters)
{
    auto* W = FAutomationEditorCommonUtils::CreateNewMap();
    FSubsystemCollection<UWorldSubsystem> Collection;
    auto* Clock = NewObject<UVelrathCombatClockSubsystem>(W);
    Clock->Initialize(Collection); Clock->OnWorldBeginPlay(*W);
    auto* Startup = LoadObject<UVelrathAbilitySet>(nullptr, TEXT("/Game/Abilities/DA_VelrathSharedStartup.DA_VelrathSharedStartup"));
    if (!TestNotNull(TEXT("Production startup"), Startup)) return false;
    auto* P = W->SpawnActor<AVelrathCharacter>(); P->SetStartupAbilitySet(Startup);
    auto* PC = W->SpawnActor<APlayerController>(); PC->Possess(P);
    Clock->RegisterCombatActor(P);
    auto Units = [&]() { int32 S=-1,M=-1; TestTrue(TEXT("Exact coherent GAS backing"), P->GetVelrathAttributeSet()->GetExactStamina(S,M)); return S; };
    auto Spend = [&](uint64 Id, int32 Cost, bool Partial=false) { int32 Actual=-1; return Clock->TrySpendStamina(P,Clock->GetClockEpoch(),Clock->GetResourceSpendTick(),Id,Cost,Actual,Partial) ? Actual : -1; };
    uint64 Last=0;
    TestEqual(TEXT("Startup current"), Units(), 1000);
    TestEqual(TEXT("Startup maximum"), P->GetVelrathAttributeSet()->GetMaxStamina(),100.f);
    TestEqual(TEXT("Zero succeeds"), Spend(1,0),0);
    TestFalse(TEXT("Zero has no delay"),Clock->GetLastStaminaSpendTick(P,Last));
    TestEqual(TEXT("Negative rejected"), Spend(2,-1),-1);
    TestEqual(TEXT("Insufficient full spend rejected"), Spend(3,1001),-1);
    TestEqual(TEXT("Invalid request leaves resource"),Units(),1000);
    TestFalse(TEXT("Failed request has no delay"),Clock->GetLastStaminaSpendTick(P,Last));
    TestEqual(TEXT("One tenth debit"),Spend(4,1),1);
    TestEqual(TEXT("Replay rejected"),Spend(4,1),-1);
    TestEqual(TEXT("Multiple same tick debits"),Spend(5,199),199);
    TestEqual(TEXT("Exact two debits"),Units(),800);
    TestTrue(TEXT("Positive spend sets delay"),Clock->GetLastStaminaSpendTick(P,Last));
    TestEqual(TEXT("Spend assigned first eligible combat tick"),Last,uint64(1));
    int32 Dummy=0;
    TestFalse(TEXT("Stale epoch rejected"),Clock->TrySpendStamina(P,FGuid::NewGuid(),1,6,1,Dummy));
    TestFalse(TEXT("Wrong tick rejected"),Clock->TrySpendStamina(P,Clock->GetClockEpoch(),2,6,1,Dummy));
    for(uint64 T=1;T<=45;++T) Clock->DispatchCombatTickForTest(T);
    TestEqual(TEXT("No regen N through N+44"),Units(),800);
    bool bLateRejected=false;
    auto Late=Clock->OnCombatStep().AddLambda([&](uint64 T){ int32 A=0; bLateRejected=!Clock->TrySpendStamina(P,Clock->GetClockEpoch(),T,99,1,A); });
    Clock->DispatchCombatTickForTest(46);
    TestEqual(TEXT("First regen N+45"),Units(),803);
    TestTrue(TEXT("Observers cannot spend after regeneration"),bLateRejected);
    Clock->OnCombatStep().Remove(Late);
    Clock->DispatchCombatTickForTest(46);
    TestEqual(TEXT("Replay tick cannot regenerate twice"),Units(),803);
    for(uint64 T=47;T<=105;++T) Clock->DispatchCombatTickForTest(T);
    TestEqual(TEXT("60 eligible ticks recover exactly 18"),Units(),980);
    // Spending at the late barrier suppresses a tick that would otherwise regenerate.
    auto LateSpend=Clock->OnResourceSpending().AddLambda([&](uint64 T){ int32 A=0; TestTrue(TEXT("Late spend accepted"),Clock->TrySpendStamina(P,Clock->GetClockEpoch(),T,1,1,A)); });
    Clock->DispatchCombatTickForTest(106);
    Clock->OnResourceSpending().Remove(LateSpend);
    TestEqual(TEXT("Late spending wins"),Units(),979);
    TestTrue(TEXT("Delay refreshed"),Clock->GetLastStaminaSpendTick(P,Last)); TestEqual(TEXT("LastSpend exact"),Last,uint64(106));
    PC->UnPossess(); PC->Possess(P); Clock->RegisterCombatActor(P);
    TestEqual(TEXT("Repossession preserves value"),Units(),979);
    for(uint64 T=107;T<=150;++T) Clock->DispatchCombatTickForTest(T);
    TestEqual(TEXT("Repossession preserves delay"),Units(),979);
    for(uint64 T=151;T<=200;++T) Clock->DispatchCombatTickForTest(T);
    TestEqual(TEXT("Clamp max, no stored overflow"),Units(),1000);
    TestEqual(TEXT("Partial drain explicit"),Spend(1,2000,true),1000);
    TestEqual(TEXT("Clamp zero"),Units(),0);
    TestEqual(TEXT("Empty partial has zero debit"),Spend(2,1,true),0);
    P->EnterDeadState();
    for(uint64 T=201;T<=300;++T) Clock->DispatchCombatTickForTest(T);
    TestEqual(TEXT("Dead cannot regenerate"),Units(),0);
    TestEqual(TEXT("Dead spend rejected"),Spend(3,0),-1);
    Clock->UnregisterCombatActor(P);
    TestFalse(TEXT("Retirement clears resource tracking"),Clock->GetLastStaminaSpendTick(P,Last));
    P->Destroy();
    P=W->SpawnActor<AVelrathCharacter>(); P->SetStartupAbilitySet(Startup); PC->Possess(P); Clock->RegisterCombatActor(P);
    TestEqual(TEXT("Replacement fresh resource"),Units(),1000);
    TestFalse(TEXT("Replacement fresh delay"),Clock->GetLastStaminaSpendTick(P,Last));
    auto* ASC=P->GetAbilitySystemComponent();
    AddExpectedError(TEXT("Unsupported non-tenth Stamina mutation"),EAutomationExpectedErrorFlags::Contains,1);
    ASC->SetNumericAttributeBase(UVelrathAttributeSet::GetStaminaAttribute(),99.95f);
    int32 S=0,M=0; TestFalse(TEXT("Unsupported precision detected"),P->GetVelrathAttributeSet()->GetExactStamina(S,M));
    ASC->SetNumericAttributeBase(UVelrathAttributeSet::GetStaminaAttribute(),99.9f);
    TestEqual(TEXT("Representable GAS write synchronizes backing"),Units(),999);
    Clock->UnregisterCombatActor(P); P->Destroy(); PC->Destroy(); Clock->Deinitialize();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVelrathStaminaCatchupTest,"VELRATH.Combat.Stamina.Catchup",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVelrathStaminaCatchupTest::RunTest(const FString& Parameters)
{
    auto* W=FAutomationEditorCommonUtils::CreateNewMap();
    FSubsystemCollection<UWorldSubsystem> Collection;
    auto Run=[&](double FrameSeconds)
    {
        auto* Clock=NewObject<UVelrathCombatClockSubsystem>(W); Clock->Initialize(Collection); Clock->OnWorldBeginPlay(*W);
        auto* P=W->SpawnActor<AVelrathCharacter>();
        P->SetStartupAbilitySet(LoadObject<UVelrathAbilitySet>(nullptr,TEXT("/Game/Abilities/DA_VelrathSharedStartup.DA_VelrathSharedStartup")));
        auto* PC=W->SpawnActor<APlayerController>(); PC->Possess(P); Clock->RegisterCombatActor(P);
        int32 Actual=0;
        Clock->TrySpendStamina(P,Clock->GetClockEpoch(),1,1,500,Actual);
        // Binary-exact elapsed time totals 2 seconds at every partition, draining retained backlog.
        for(int32 I=0;I<FMath::RoundToInt(2.0/FrameSeconds);++I) Clock->Tick(static_cast<float>(FrameSeconds));
        while(Clock->GetCurrentTick()<120) Clock->Tick(0.f);
        int32 S=0,M=0; P->GetVelrathAttributeSet()->GetExactStamina(S,M);
        TestEqual(TEXT("120 contiguous ticks"),Clock->GetCurrentTick(),uint64(120));
        TestEqual(TEXT("75 eligible recoveries after delay"),S,725);
        Clock->UnregisterCombatActor(P);P->Destroy();PC->Destroy();Clock->Deinitialize(); return S;
    };
    TestEqual(TEXT("FPS partitions preserve resource"),Run(1.0/128.0),Run(1.0/32.0));
    TestEqual(TEXT("Hitch catch-up preserves resource"),Run(0.5),725);
    return true;
}
#endif
