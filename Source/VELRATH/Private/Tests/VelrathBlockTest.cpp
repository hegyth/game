#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Abilities/VelrathBlockAbility.h"
#include "Abilities/VelrathAbilitySet.h"
#include "Abilities/VELRATHGameplayTags.h"
#include "Combat/VelrathCombatDamage.h"
#include "AbilitySystemComponent.h"
#include "Player/VelrathCharacter.h"
#include "Player/VelrathCharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Tests/AutomationEditorCommon.h"
#include "Engine/World.h"
#include "Combat/VelrathCombatClockSubsystem.h"
#include "Subsystems/SubsystemCollection.h"
#include "Attributes/VelrathAttributeSet.h"
#include "Tests/VelrathTestGameplayAbilities.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVelrathBlockBoundaries, "VELRATH.Combat.Block.Boundaries",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVelrathBlockBoundaries::RunTest(const FString&)
{
    const auto* Block = GetDefault<UVelrathBlockAbility>();
    const auto& Timing = Block->GetCombatTimingDefinition();
    TestTrue(TEXT("Sustained valid timing"), Timing.IsValid() && Timing.bSustained);
    for (uint64 Tick : {0ull, 1ull, 2ull})
        TestEqual(TEXT("No protection before third tick"),Timing.GetPhase(Tick),EVelrathCombatActionPhase::Startup);
    for (uint64 Tick : {3ull, 4ull, 10000000000ull})
        TestEqual(TEXT("Protection remains active until release"),Timing.GetPhase(Tick),EVelrathCombatActionPhase::Active);
    TestFalse(TEXT("Block to Parry is unsupported"),Timing.AllowsCancel(VelrathGameplayTags::State_Combat_Parry,3));
    FVelrathCombatHitResult Hit;
    Hit.Target.bBlockReady = true; Hit.Target.Stamina = 100;
    for (FGameplayTag Attack : TArray<FGameplayTag>{VelrathGameplayTags::State_Combat_LightAttack,VelrathGameplayTags::State_Combat_HeavyAttack})
    {
        Hit.AttackType = Attack;
        for (double Angle : {0.,59.999,60.,-60.,60.001,-60.001,90.,180.})
        {
            Hit.Source.Geometry.Center = FRotator(0,Angle,0).Vector()*150;
            const bool Expected = FMath::Abs(Angle)<=60.;
            TestEqual(TEXT("Inclusive sector boundary"),VelrathCombatDamage::ResolveBlock(Hit),Expected);
            int32 Damage=0;
            VelrathCombatDamage::Calculate(Attack,VelrathCombatDamage::ResolveBlock(Hit) ?
                VelrathCombatDamage::EGuard::Blocked : VelrathCombatDamage::EGuard::Unguarded,Damage);
            const bool Light=Attack==VelrathGameplayTags::State_Combat_LightAttack;
            TestEqual(TEXT("Exact blocked/direct damage"),Damage,Expected ? (Light?35:54) : (Light?115:180));
        }
    }
    Hit.Source.Geometry.Center=FVector(150,0,0);
    Hit.Target.bBlockReady=false;
    TestFalse(TEXT("Startup snapshot never protects"),VelrathCombatDamage::ResolveBlock(Hit));
    Hit.Target.bBlockReady=true; Hit.Target.Yaw=180;
    TestFalse(TEXT("Rotation changes sector"),VelrathCombatDamage::ResolveBlock(Hit));
    Hit.Target.Yaw=0; Hit.Target.Stamina=0;
    TestFalse(TEXT("No resource means no basic protection"),VelrathCombatDamage::ResolveBlock(Hit));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVelrathBlockMovement, "VELRATH.Combat.Block.Movement",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVelrathBlockMovement::RunTest(const FString&)
{
    auto* W=FAutomationEditorCommonUtils::CreateNewMap();
    auto* Pawn=W->SpawnActor<AVelrathCharacter>();
    auto* PC=W->SpawnActor<APlayerController>();
    AddExpectedError(TEXT("StartupAbilitySet is not configured"),EAutomationExpectedErrorFlags::Contains,1);
    PC->Possess(Pawn);
    auto* ASC=Pawn->GetAbilitySystemComponent(); auto* M=Pawn->GetVelrathCharacterMovement();
    M->SetWantsToSprint(true);
    ASC->SetLooseGameplayTagCount(VelrathGameplayTags::State_Combat_Block,1);
    TestEqual(TEXT("Block suppresses Sprint"),M->GetMaxSpeed(),312.f);
    TestEqual(TEXT("Backward composition"),M->CalculateBlockMaxSpeed(true),265.2f);
    TestTrue(TEXT("Intent preserved"),M->WantsToSprint());
    ASC->SetLooseGameplayTagCount(VelrathGameplayTags::State_Combat_Block,0);
    TestEqual(TEXT("Held Sprint restored"),M->GetMaxSpeed(),660.f);
    Pawn->Destroy();PC->Destroy();
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVelrathBlockSnapshot, "VELRATH.Combat.Block.SharedSnapshot",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVelrathBlockSnapshot::RunTest(const FString&)
{
    auto* W=FAutomationEditorCommonUtils::CreateNewMap();
    FSubsystemCollection<UWorldSubsystem> Collection;
    auto* Clock=NewObject<UVelrathCombatClockSubsystem>(W);
    Clock->Initialize(Collection);Clock->OnWorldBeginPlay(*W);
    TArray<AVelrathCharacter*> Pawns;TArray<APlayerController*> PCs;
    FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    for(int32 I=0;I<3;++I)
    {
        auto* P=W->SpawnActor<AVelrathCharacter>(FVector(I*100,0,0),FRotator(0,I?180:0,0),Params);
        auto* PC=W->SpawnActor<APlayerController>();
        P->SetStartupAbilitySet(LoadObject<UVelrathAbilitySet>(nullptr,TEXT("/Game/Abilities/DA_VelrathSharedStartup.DA_VelrathSharedStartup")));
        PC->Possess(P);Pawns.Add(P);PCs.Add(PC);Clock->RegisterCombatActor(P);
        auto* ASC=P->GetAbilitySystemComponent();
        ASC->SetNumericAttributeBase(UVelrathAttributeSet::GetMaxHealthAttribute(),1000);
        ASC->SetNumericAttributeBase(UVelrathAttributeSet::GetHealthAttribute(),1000);
        ASC->SetNumericAttributeBase(UVelrathAttributeSet::GetMaxStaminaAttribute(),100);
        ASC->SetNumericAttributeBase(UVelrathAttributeSet::GetStaminaAttribute(),100);
    }
    auto* ASC=Pawns[0]->GetAbilitySystemComponent();
    auto H=ASC->GiveAbility(FGameplayAbilitySpec(UVelrathTimedBlockTestAbility::StaticClass(),1));
    TestTrue(TEXT("Block GAS activation"),ASC->TryActivateAbility(H));
    auto* Block=Cast<UVelrathTimedBlockTestAbility>(ASC->FindAbilitySpecFromHandle(H)->GetPrimaryInstance());
    TestTrue(TEXT("Block starts at tick100"),Block->BeginTimingForTest(100,Clock->AllocateActionInstanceId()));
    Clock->RegisterAction(Block);
    for(int32 Round=0;Round<2;++Round)
    {
        TArray<FGameplayAbilitySpecHandle> Handles;
        for(int32 I=1;I<3;++I)
        {
            auto* A=Pawns[I]->GetAbilitySystemComponent();
            auto Handle=A->GiveAbility(FGameplayAbilitySpec(I==1?UVelrathTimedLightTestAbility::StaticClass():UVelrathTimedHeavyTestAbility::StaticClass(),1));
            TestTrue(TEXT("Attacker activated"),A->TryActivateAbility(Handle));Handles.Add(Handle);
            auto* Action=Cast<UVelrathCombatGameplayAbility>(A->FindAbilitySpecFromHandle(Handle)->GetPrimaryInstance());
            if(I==1) Cast<UVelrathTimedLightTestAbility>(Action)->BeginTimingForTest(90+Round,Clock->AllocateActionInstanceId());
            else Cast<UVelrathTimedHeavyTestAbility>(Action)->BeginTimingForTest(80+Round,Clock->AllocateActionInstanceId());
            Clock->RegisterAction(Action);
        }
        if(Round==1) ASC->SetNumericAttributeBase(UVelrathAttributeSet::GetStaminaAttribute(),0.3f);
        Clock->DispatchCombatTickForTest(102+Round);
        const auto Damage=Clock->GetLastDamageBatch();int32 Count=0;
        for(const auto& R:Damage->Results)
        {
            const auto& Hit=Damage->HitBatch->Hits[R.HitIndex];
            if(Hit.Target.Actor.Get()!=Pawns[0])continue;
            ++Count;
            TestEqual(TEXT("Shared readiness at exact startup boundary"),Hit.Target.bBlockReady,Round==1);
            TestEqual(TEXT("Sealed defensive outcome"),Hit.bBlocked,Round==1);
            const bool Light=Hit.AttackType==VelrathGameplayTags::State_Combat_LightAttack;
            TestEqual(TEXT("Sealed exact Block cost, unblocked free"),R.BlockCostUnits,Round ? (Light?230:360):0);
            TestEqual(TEXT("Exact pipeline damage"),R.Damage,Round ? (Light?35:54):(Light?115:180));
        }
        TestEqual(TEXT("Both attackers resolve against one defender snapshot"),Count,2);
        for(int32 I=1;I<3;++I) Pawns[I]->GetAbilitySystemComponent()->CancelAbilityHandle(Handles[I-1]);
        Pawns[0]->SetActorRotation(FRotator(0,180,0));
        for(const auto& Hit:Damage->HitBatch->Hits)
            if(Hit.Target.Actor.Get()==Pawns[0]) TestEqual(TEXT("Live rotation cannot rewrite snapshot"),Hit.Target.Yaw,0.);
        Pawns[0]->SetActorRotation(FRotator::ZeroRotator);
    }
    TestEqual(TEXT("Insufficient aggregate drains remainder"),Pawns[0]->GetVelrathAttributeSet()->GetStamina(),0.f);
    TestTrue(TEXT("Insufficient aggregate enters GuardBreak"),ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_GuardBreak));
    TestEqual(TEXT("Combined direct and blocked Health"),Pawns[0]->GetVelrathAttributeSet()->GetHealth(),616.f);
    for(auto* P:Pawns){Clock->UnregisterCombatActor(P);P->Destroy();}
    for(auto* PC:PCs)PC->Destroy();Clock->Deinitialize();return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVelrathBlockUpkeep, "VELRATH.Combat.Block.StaminaBoundaries",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVelrathBlockUpkeep::RunTest(const FString&)
{
    auto* W=FAutomationEditorCommonUtils::CreateNewMap();
    FSubsystemCollection<UWorldSubsystem> Collection;
    auto* Clock=NewObject<UVelrathCombatClockSubsystem>(W);
    Clock->Initialize(Collection); Clock->OnWorldBeginPlay(*W);
    auto* P=W->SpawnActor<AVelrathCharacter>();
    P->SetStartupAbilitySet(LoadObject<UVelrathAbilitySet>(nullptr,TEXT("/Game/Abilities/DA_VelrathSharedStartup.DA_VelrathSharedStartup")));
    auto* PC=W->SpawnActor<APlayerController>(); PC->Possess(P); Clock->RegisterCombatActor(P);
    auto* ASC=P->GetAbilitySystemComponent();
    auto H=ASC->GiveAbility(FGameplayAbilitySpec(UVelrathTimedBlockTestAbility::StaticClass(),1));
    TestTrue(TEXT("Activate"),ASC->TryActivateAbility(H));
    auto* Block=Cast<UVelrathTimedBlockTestAbility>(ASC->FindAbilitySpecFromHandle(H)->GetPrimaryInstance());
    Block->BeginTimingForTest(1,Clock->AllocateActionInstanceId()); Clock->RegisterAction(Block);
    auto Units=[&](){int32 S=0,M=0; P->GetVelrathAttributeSet()->GetExactStamina(S,M); return S;};
    for(uint64 T=1;T<=3;++T) {Clock->Tick(1.f/60.f); TestEqual(TEXT("Startup free"),Units(),1000);}
    Clock->Tick(1.f/60.f); TestEqual(TEXT("Local 3 costs two tenths"),Units(),998);
    Clock->Tick(59.f/60.f + 0.000001f);
    TestTrue(TEXT("Hitch uses bounded catchup"),Clock->DidLastWorldTickHitStepLimit());
    for(int32 I=0;I<8 && Clock->GetCurrentTick()<63;++I) Clock->Tick(0.f);
    TestEqual(TEXT("Catchup emits every tick"),Clock->GetCurrentTick(),uint64(63));
    TestEqual(TEXT("60 upkeep ticks exactly twelve"),Units(),880);
    ASC->SetNumericAttributeBase(UVelrathAttributeSet::GetStaminaAttribute(),0.2f);
    Clock->DispatchCombatTickForTest(64);
    TestEqual(TEXT("Upkeep exhausts"),Units(),0);
    TestFalse(TEXT("Block ended before snapshot"),Block->IsActive());
    for(uint64 T=64;T<100;++T)
    {
        if(T>64) Clock->DispatchCombatTickForTest(T);
        TestTrue(TEXT("GuardBreak [64,100)"),ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_GuardBreak));
    }
    Clock->DispatchCombatTickForTest(100);
    TestFalse(TEXT("GuardBreak excludes endpoint"),ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_GuardBreak));
    TestEqual(TEXT("No regen before spend+45"),Units(),0);
    Clock->DispatchCombatTickForTest(109); TestEqual(TEXT("Regen at spend+45"),Units(),3);
    Clock->DispatchCombatTickForTest(109); TestEqual(TEXT("Replay no second recovery"),Units(),3);
    ASC->SetNumericAttributeBase(UVelrathAttributeSet::GetStaminaAttribute(),59.f);
    auto Hits=MakeShared<FVelrathCombatHitBatch>(); Hits->ClockEpoch=Clock->GetClockEpoch(); Hits->CombatTick=110;
    for(int32 I=0;I<2;++I)
    {
        FVelrathCombatHitResult Hit; Hit.Target.Actor=P; Hit.TargetCombatId=Clock->GetCombatActorId(P);
        Hit.bBlocked=true; Hits->Hits.Add(Hit);
    }
    FVelrathCombatDamageBatch Damage; Damage.HitBatch=Hits;
    Damage.Results.Add({0,35,230}); Damage.Results.Add({1,54,360});
    const float Before=P->GetVelrathAttributeSet()->GetHealth();
    Clock->ApplyDamageBatchForTest(Damage);
    TestEqual(TEXT("Aggregated equality exhausts"),Units(),0);
    TestEqual(TEXT("Both hits retain mitigation"),P->GetVelrathAttributeSet()->GetHealth(),Before-89.f);
    Clock->ApplyDamageBatchForTest(Damage);
    TestEqual(TEXT("Replay no damage or cost"),P->GetVelrathAttributeSet()->GetHealth(),Before-89.f);
    for(uint64 T=111;T<147;++T)
    {
        Clock->DispatchCombatTickForTest(T);
        TestTrue(TEXT("Hit GuardBreak full [111,147)"),ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_GuardBreak));
    }
    Clock->DispatchCombatTickForTest(147);
    TestFalse(TEXT("Hit GuardBreak exact endpoint"),ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_GuardBreak));
    ASC->SetNumericAttributeBase(UVelrathAttributeSet::GetStaminaAttribute(),1.f);
    ASC->SetNumericAttributeBase(UVelrathAttributeSet::GetHealthAttribute(),1.f);
    auto LethalHits=MakeShared<FVelrathCombatHitBatch>(*Hits); LethalHits->CombatTick=148;
    Damage.HitBatch=LethalHits; Swap(Damage.Results[0],Damage.Results[1]);
    Clock->ApplyDamageBatchForTest(Damage);
    TestEqual(TEXT("Reversed aggregate partial debit"),Units(),0);
    TestTrue(TEXT("Death has priority"),ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Life_Dead));
    TestFalse(TEXT("Lethal blocked batch never grants GuardBreak"),ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_GuardBreak));
    Clock->UnregisterCombatActor(P); P->Destroy(); PC->Destroy(); Clock->Deinitialize();
    return true;
}
#endif
