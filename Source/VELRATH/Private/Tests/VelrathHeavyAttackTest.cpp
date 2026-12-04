#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Abilities/VELRATHGameplayTags.h"
#include "Abilities/VelrathAbilitySet.h"
#include "Abilities/VelrathHeavyAttackAbility.h"
#include "AbilitySystemComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Player/VelrathCharacter.h"
#include "Player/VelrathCharacterMovementComponent.h"
#include "Tests/AutomationEditorCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FVelrathHeavyAttackDefinitionTest,
    "VELRATH.Combat.HeavyAttack.Definition",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVelrathHeavyAttackDefinitionTest::RunTest(const FString& Parameters)
{
    const UVelrathHeavyAttackAbility* Ability = GetDefault<UVelrathHeavyAttackAbility>();
    TestNotNull(TEXT("Production Heavy Attack class exists"), Ability);
    if (Ability == nullptr)
    {
        return false;
    }

    TestEqual(TEXT("Heavy Attack executes only on the server"),
        Ability->GetNetExecutionPolicy(), EGameplayAbilityNetExecutionPolicy::ServerOnly);
    TestTrue(TEXT("Heavy Attack owns its canonical action state"),
        Ability->GetCombatStateTag().MatchesTagExact(VelrathGameplayTags::State_Combat_HeavyAttack));
    TestTrue(TEXT("Heavy Attack exposes the native input tag"),
        Ability->GetAssetTags().HasTagExact(VelrathGameplayTags::Input_Ability_Attack_Heavy));
    TestTrue(TEXT("Heavy Attack exposes its stable ability identity"),
        Ability->GetAssetTags().HasTagExact(VelrathGameplayTags::Ability_Attack_Heavy));
    TestNull(TEXT("Heavy Attack has no Stamina cost Gameplay Effect"), Ability->GetCostGameplayEffect());

    const FVelrathCombatTimingDefinition& Timing = Ability->GetCombatTimingDefinition();
    TestTrue(TEXT("Production Heavy Attack timing is valid"), Timing.IsValid());
    TestEqual(TEXT("Heavy Attack total duration is 60 ticks"), Timing.TotalTicks, 60);
    TestEqual(TEXT("Tick 0 is Startup"), Timing.GetPhase(0), EVelrathCombatActionPhase::Startup);
    TestEqual(TEXT("Tick 21 is Startup"), Timing.GetPhase(21), EVelrathCombatActionPhase::Startup);
    TestEqual(TEXT("Tick 22 begins Active"), Timing.GetPhase(22), EVelrathCombatActionPhase::Active);
    TestEqual(TEXT("Tick 30 remains Active"), Timing.GetPhase(30), EVelrathCombatActionPhase::Active);
    TestEqual(TEXT("Tick 31 begins Recovery"), Timing.GetPhase(31), EVelrathCombatActionPhase::Recovery);
    TestEqual(TEXT("Tick 59 remains Recovery"), Timing.GetPhase(59), EVelrathCombatActionPhase::Recovery);
    TestEqual(TEXT("Tick 60 is End"), Timing.GetPhase(60), EVelrathCombatActionPhase::End);
    TestFalse(TEXT("Dodge is rejected at tick 49"),
        Timing.AllowsCancel(VelrathGameplayTags::State_Combat_Dodge, 49));
    TestTrue(TEXT("Dodge is accepted at tick 50"),
        Timing.AllowsCancel(VelrathGameplayTags::State_Combat_Dodge, 50));
    TestFalse(TEXT("Block is rejected at tick 53"),
        Timing.AllowsCancel(VelrathGameplayTags::State_Combat_Block, 53));
    TestTrue(TEXT("Block is accepted at tick 54"),
        Timing.AllowsCancel(VelrathGameplayTags::State_Combat_Block, 54));
    TestFalse(TEXT("An unauthored transition is rejected"),
        Timing.AllowsCancel(VelrathGameplayTags::State_Combat_Parry, 54));
    TestFalse(TEXT("Cancels are rejected at the end boundary"),
        Timing.AllowsCancel(VelrathGameplayTags::State_Combat_Dodge, 60));

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FVelrathHeavyAttackStartupAndMovementTest,
    "VELRATH.Combat.HeavyAttack.StartupAndMovement",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVelrathHeavyAttackStartupAndMovementTest::RunTest(const FString& Parameters)
{
    UVelrathAbilitySet* StartupAsset = LoadObject<UVelrathAbilitySet>(
        nullptr, TEXT("/Game/Abilities/DA_VelrathSharedStartup.DA_VelrathSharedStartup"));
    TestNotNull(TEXT("Shared startup Ability Set loads"), StartupAsset);
    if (StartupAsset == nullptr)
    {
        return false;
    }

    TestEqual(TEXT("Startup Ability Set contains three abilities"),
        StartupAsset->GetGrantedAbilities().Num(), 3);
    if (StartupAsset->GetGrantedAbilities().Num() == 3)
    {
        TestTrue(TEXT("Startup Ability Set grants production Heavy Attack"),
            StartupAsset->GetGrantedAbilities()[1] == UVelrathHeavyAttackAbility::StaticClass());
    }

    UWorld* World = FAutomationEditorCommonUtils::CreateNewMap();
    AddExpectedError(TEXT("StartupAbilitySet is not configured"),
        EAutomationExpectedErrorFlags::Contains, 1);
    AVelrathCharacter* Character = World != nullptr ? World->SpawnActor<AVelrathCharacter>() : nullptr;
    APlayerController* Controller = World != nullptr ? World->SpawnActor<APlayerController>() : nullptr;
    if (Character != nullptr && Controller != nullptr)
    {
        Controller->Possess(Character);
    }
    TestNotNull(TEXT("Movement test Character is possessed"), Character);
    if (Character == nullptr)
    {
        return false;
    }

    UAbilitySystemComponent* AbilitySystem = Character->GetAbilitySystemComponent();
    UVelrathCharacterMovementComponent* Movement = Character->GetVelrathCharacterMovement();
    Movement->SetWantsToSprint(true);
    TestEqual(TEXT("Held Sprint selects 660 cm/s before the attack"), Movement->GetMaxSpeed(), 660.0f);

    AbilitySystem->SetLooseGameplayTagCount(
        VelrathGameplayTags::State_Combat_HeavyAttack,
        1,
        EGameplayTagReplicationState::CountToOwner);
    TestEqual(TEXT("Attack suppresses Sprint and selects 234 cm/s forward"),
        Movement->GetMaxSpeed(), 234.0f);
    TestEqual(TEXT("Backward attack speed is 198.9 cm/s"),
        Movement->CalculateAttackMaxSpeed(true), 198.9f);
    TestTrue(TEXT("Attack does not clear held Sprint intent"), Movement->WantsToSprint());

    AbilitySystem->SetLooseGameplayTagCount(
        VelrathGameplayTags::State_Combat_HeavyAttack,
        0,
        EGameplayTagReplicationState::CountToOwner);
    TestEqual(TEXT("Held Sprint resumes after attack cleanup"), Movement->GetMaxSpeed(), 660.0f);
    TestTrue(TEXT("Sprint intent remains held after cleanup"), Movement->WantsToSprint());

    return true;
}

#endif
