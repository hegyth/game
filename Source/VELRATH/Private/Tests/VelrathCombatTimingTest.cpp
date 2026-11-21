#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Abilities/VELRATHGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Player/VelrathCharacter.h"
#include "Tests/AutomationEditorCommon.h"
#include "Tests/VelrathTestGameplayAbilities.h"

namespace
{
AVelrathCharacter* SpawnPossessedTimingTestCharacter(UWorld& World)
{
    AVelrathCharacter* Character = World.SpawnActor<AVelrathCharacter>();
    APlayerController* Controller = World.SpawnActor<APlayerController>();
    if (Character != nullptr && Controller != nullptr)
    {
        Controller->Possess(Character);
    }
    return Character;
}

template <typename TAbility>
TAbility* GrantAndActivateTimingAbility(
    UAbilitySystemComponent& AbilitySystem,
    FGameplayAbilitySpecHandle& OutHandle)
{
    OutHandle = AbilitySystem.GiveAbility(FGameplayAbilitySpec(TAbility::StaticClass(), 1));
    if (!OutHandle.IsValid() || !AbilitySystem.TryActivateAbility(OutHandle))
    {
        return nullptr;
    }

    FGameplayAbilitySpec* Spec = AbilitySystem.FindAbilitySpecFromHandle(OutHandle);
    return Spec != nullptr ? Cast<TAbility>(Spec->GetPrimaryInstance()) : nullptr;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FVelrathCombatTimingDefinitionTest,
    "VELRATH.Combat.Timing.Definition",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVelrathCombatTimingDefinitionTest::RunTest(const FString& Parameters)
{
    FVelrathCombatTimingDefinition Timing;
    Timing.ActiveWindow.StartTick = 12;
    Timing.ActiveWindow.EndTick = 19;
    Timing.TotalTicks = 36;

    TestTrue(TEXT("A valid phase definition is accepted"), Timing.IsValid());
    TestEqual(TEXT("Tick 11 is Startup"), Timing.GetPhase(11), EVelrathCombatActionPhase::Startup);
    TestEqual(TEXT("The Active start boundary is included"),
        Timing.GetPhase(12), EVelrathCombatActionPhase::Active);
    TestEqual(TEXT("The Active end boundary is excluded"),
        Timing.GetPhase(19), EVelrathCombatActionPhase::Recovery);
    TestEqual(TEXT("The total end boundary enters End"),
        Timing.GetPhase(36), EVelrathCombatActionPhase::End);

    FVelrathCombatTimingDefinition Invalid = Timing;
    Invalid.ActiveWindow.EndTick = Invalid.ActiveWindow.StartTick;
    TestFalse(TEXT("An empty Active window is invalid"), Invalid.IsValid());
    Invalid = Timing;
    Invalid.ActiveWindow.EndTick = 37;
    TestFalse(TEXT("An Active window beyond total duration is invalid"), Invalid.IsValid());
    Invalid = Timing;
    Invalid.TotalTicks = 0;
    TestFalse(TEXT("A timed definition requires a positive duration"), Invalid.IsValid());

    FVelrathCombatCancelWindow InvalidCancel;
    InvalidCancel.TargetActionState = VelrathGameplayTags::State_Combat_Dodge;
    InvalidCancel.Window.StartTick = 27;
    InvalidCancel.Window.EndTick = 37;
    Invalid = Timing;
    Invalid.CancelWindows.Add(InvalidCancel);
    TestFalse(TEXT("A cancel window beyond total duration is invalid"), Invalid.IsValid());

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FVelrathCombatTimingLifecycleTest,
    "VELRATH.Combat.Timing.Lifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVelrathCombatTimingLifecycleTest::RunTest(const FString& Parameters)
{
    UWorld* World = FAutomationEditorCommonUtils::CreateNewMap();
    TestNotNull(TEXT("A timing test world is available"), World);
    if (World == nullptr)
    {
        return false;
    }

    AddExpectedError(TEXT("StartupAbilitySet is not configured"), EAutomationExpectedErrorFlags::Contains, 1);
    AVelrathCharacter* Character = SpawnPossessedTimingTestCharacter(*World);
    UAbilitySystemComponent* AbilitySystem = Character != nullptr ? Character->GetAbilitySystemComponent() : nullptr;
    TestNotNull(TEXT("An authoritative timing-test ASC is available"), AbilitySystem);
    if (AbilitySystem == nullptr)
    {
        return false;
    }

    FGameplayAbilitySpecHandle LightHandle;
    UVelrathTimedLightTestAbility* Light =
        GrantAndActivateTimingAbility<UVelrathTimedLightTestAbility>(*AbilitySystem, LightHandle);
    TestNotNull(TEXT("The timed action has a per-actor ability instance"), Light);
    if (Light == nullptr)
    {
        return false;
    }

    TestTrue(TEXT("Timing starts with a server action instance"), Light->BeginTimingForTest(100, 41));
    TestEqual(TEXT("StartTick is retained exactly"), Light->GetStartTick(), 100ull);
    TestEqual(TEXT("LocalTick is zero on activation"), Light->GetLocalTick(), 0ull);
    TestEqual(TEXT("The action instance id is retained"), Light->GetActionInstanceId(), 41ull);
    TestEqual(TEXT("Activation begins in Startup"),
        Light->GetCombatPhase(), EVelrathCombatActionPhase::Startup);

    for (uint64 Tick = 101; Tick <= 136; ++Tick)
    {
        Light->AdvanceTimingForTest(Tick);
    }
    Light->AdvanceTimingForTest(136);

    TestEqual(TEXT("Catch-up observes each phase boundary exactly once"), Light->ObservedPhases.Num(), 4);
    if (Light->ObservedPhases.Num() == 4 && Light->ObservedBoundaryTicks.Num() == 4)
    {
        TestEqual(TEXT("Startup boundary is the activation tick"), Light->ObservedBoundaryTicks[0], 100ull);
        TestEqual(TEXT("Active begins at local tick 12"), Light->ObservedBoundaryTicks[1], 112ull);
        TestEqual(TEXT("Recovery begins at local tick 19"), Light->ObservedBoundaryTicks[2], 119ull);
        TestEqual(TEXT("End begins at local tick 36"), Light->ObservedBoundaryTicks[3], 136ull);
    }
    TestEqual(TEXT("Resolution runs once for every tick in [0,36)"), Light->ResolvedTicks.Num(), 36);
    TestFalse(TEXT("End removes the timing registration"), Light->IsCombatTimingActive());
    TestEqual(TEXT("Natural completion has a distinct reason"),
        Light->GetLastEndReason(), EVelrathCombatActionEndReason::Completed);
    TestFalse(TEXT("Natural completion removes the action state tag"),
        AbilitySystem->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_LightAttack));

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FVelrathCombatCancelWindowTest,
    "VELRATH.Combat.Timing.CancelWindows",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVelrathCombatCancelWindowTest::RunTest(const FString& Parameters)
{
    UWorld* World = FAutomationEditorCommonUtils::CreateNewMap();
    TestNotNull(TEXT("A cancel-window test world is available"), World);
    if (World == nullptr)
    {
        return false;
    }

    AddExpectedError(TEXT("StartupAbilitySet is not configured"), EAutomationExpectedErrorFlags::Contains, 1);
    AVelrathCharacter* Character = SpawnPossessedTimingTestCharacter(*World);
    UAbilitySystemComponent* AbilitySystem = Character != nullptr ? Character->GetAbilitySystemComponent() : nullptr;
    TestNotNull(TEXT("An authoritative cancel-test ASC is available"), AbilitySystem);
    if (AbilitySystem == nullptr)
    {
        return false;
    }

    const FGameplayAbilitySpecHandle DodgeHandle = AbilitySystem->GiveAbility(
        FGameplayAbilitySpec(UVelrathDodgeStateTestAbility::StaticClass(), 1));
    const FGameplayAbilitySpecHandle BlockHandle = AbilitySystem->GiveAbility(
        FGameplayAbilitySpec(UVelrathBlockStateTestAbility::StaticClass(), 1));

    FGameplayAbilitySpecHandle LightHandle;
    UVelrathTimedLightTestAbility* Light =
        GrantAndActivateTimingAbility<UVelrathTimedLightTestAbility>(*AbilitySystem, LightHandle);
    TestNotNull(TEXT("Light timing test ability activates"), Light);
    if (Light == nullptr || !Light->BeginTimingForTest(100, 1))
    {
        return false;
    }

    Light->AdvanceTimingForTest(126);
    TestFalse(TEXT("Light rejects an undescribed cancel target"),
        Light->IsCancelTransitionAllowed(VelrathGameplayTags::State_Combat_Parry));
    TestFalse(TEXT("Light rejects Dodge before local tick 27"),
        Light->IsCancelTransitionAllowed(VelrathGameplayTags::State_Combat_Dodge));
    Light->AdvanceTimingForTest(127);
    TestTrue(TEXT("Light accepts Dodge at local tick 27"),
        Light->IsCancelTransitionAllowed(VelrathGameplayTags::State_Combat_Dodge));
    TestFalse(TEXT("Light still rejects Block before local tick 29"),
        Light->IsCancelTransitionAllowed(VelrathGameplayTags::State_Combat_Block));
    TestTrue(TEXT("An allowed cancel ends Light and activates Dodge"),
        Light->TryActivateCancelTransition(DodgeHandle));
    TestEqual(TEXT("A normal cancel has a distinct reason"),
        Light->GetLastEndReason(), EVelrathCombatActionEndReason::NormalCancel);
    TestFalse(TEXT("Cancel cleanup removes Light state"),
        AbilitySystem->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_LightAttack));
    TestTrue(TEXT("The authored target action becomes active"),
        AbilitySystem->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Dodge));
    AbilitySystem->CancelAbilityHandle(DodgeHandle);

    Light = GrantAndActivateTimingAbility<UVelrathTimedLightTestAbility>(*AbilitySystem, LightHandle);
    if (Light == nullptr || !Light->BeginTimingForTest(200, 2))
    {
        return false;
    }
    Light->AdvanceTimingForTest(228);
    TestFalse(TEXT("Light rejects Block at local tick 28"),
        Light->IsCancelTransitionAllowed(VelrathGameplayTags::State_Combat_Block));
    Light->AdvanceTimingForTest(229);
    TestTrue(TEXT("Light accepts Block at local tick 29"),
        Light->IsCancelTransitionAllowed(VelrathGameplayTags::State_Combat_Block));
    TestTrue(TEXT("The Block transition uses the authored gate"),
        Light->TryActivateCancelTransition(BlockHandle));
    AbilitySystem->CancelAbilityHandle(BlockHandle);

    FGameplayAbilitySpecHandle HeavyHandle;
    UVelrathTimedHeavyTestAbility* Heavy =
        GrantAndActivateTimingAbility<UVelrathTimedHeavyTestAbility>(*AbilitySystem, HeavyHandle);
    if (Heavy == nullptr || !Heavy->BeginTimingForTest(300, 3))
    {
        return false;
    }
    Heavy->AdvanceTimingForTest(349);
    TestFalse(TEXT("Heavy rejects Dodge at local tick 49"),
        Heavy->IsCancelTransitionAllowed(VelrathGameplayTags::State_Combat_Dodge));
    Heavy->AdvanceTimingForTest(350);
    TestTrue(TEXT("Heavy accepts Dodge at local tick 50"),
        Heavy->IsCancelTransitionAllowed(VelrathGameplayTags::State_Combat_Dodge));
    TestFalse(TEXT("Heavy rejects Block at local tick 50"),
        Heavy->IsCancelTransitionAllowed(VelrathGameplayTags::State_Combat_Block));
    Heavy->AdvanceTimingForTest(354);
    TestTrue(TEXT("Heavy accepts Block at local tick 54"),
        Heavy->IsCancelTransitionAllowed(VelrathGameplayTags::State_Combat_Block));
    Heavy->AdvanceTimingForTest(360);
    TestFalse(TEXT("Heavy rejects cancels at the total end boundary"),
        Heavy->IsCancelTransitionAllowed(VelrathGameplayTags::State_Combat_Dodge));

    return true;
}

#endif
