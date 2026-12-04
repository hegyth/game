#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Abilities/VELRATHGameplayTags.h"
#include "Abilities/VelrathAbilitySet.h"
#include "Abilities/VelrathLightAttackAbility.h"
#include "AbilitySystemComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Player/VelrathCharacter.h"
#include "Player/VelrathCharacterMovementComponent.h"
#include "Tests/AutomationEditorCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FVelrathLightAttackDefinitionTest,
    "VELRATH.Combat.LightAttack.Definition",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVelrathLightAttackDefinitionTest::RunTest(const FString& Parameters)
{
    const UVelrathLightAttackAbility* Ability = GetDefault<UVelrathLightAttackAbility>();
    TestNotNull(TEXT("Production Light Attack class exists"), Ability);
    if (Ability == nullptr)
    {
        return false;
    }

    TestEqual(TEXT("Light Attack executes only on the server"),
        Ability->GetNetExecutionPolicy(), EGameplayAbilityNetExecutionPolicy::ServerOnly);
    TestTrue(TEXT("Light Attack owns its canonical action state"),
        Ability->GetCombatStateTag().MatchesTagExact(VelrathGameplayTags::State_Combat_LightAttack));
    TestTrue(TEXT("Light Attack exposes the native input tag"),
        Ability->GetAssetTags().HasTagExact(VelrathGameplayTags::Input_Ability_Attack_Light));
    TestTrue(TEXT("Light Attack exposes its stable ability identity"),
        Ability->GetAssetTags().HasTagExact(VelrathGameplayTags::Ability_Attack_Light));
    TestNull(TEXT("Light Attack has no Stamina cost Gameplay Effect"), Ability->GetCostGameplayEffect());

    const FVelrathCombatTimingDefinition& Timing = Ability->GetCombatTimingDefinition();
    TestTrue(TEXT("Production Light Attack timing is valid"), Timing.IsValid());
    TestEqual(TEXT("Light Attack total duration is 36 ticks"), Timing.TotalTicks, 36);
    TestEqual(TEXT("Tick 0 is Startup"), Timing.GetPhase(0), EVelrathCombatActionPhase::Startup);
    TestEqual(TEXT("Tick 11 is Startup"), Timing.GetPhase(11), EVelrathCombatActionPhase::Startup);
    TestEqual(TEXT("Tick 12 begins Active"), Timing.GetPhase(12), EVelrathCombatActionPhase::Active);
    TestEqual(TEXT("Tick 18 remains Active"), Timing.GetPhase(18), EVelrathCombatActionPhase::Active);
    TestEqual(TEXT("Tick 19 begins Recovery"), Timing.GetPhase(19), EVelrathCombatActionPhase::Recovery);
    TestEqual(TEXT("Tick 35 remains Recovery"), Timing.GetPhase(35), EVelrathCombatActionPhase::Recovery);
    TestEqual(TEXT("Tick 36 is End"), Timing.GetPhase(36), EVelrathCombatActionPhase::End);
    TestFalse(TEXT("Dodge is rejected at tick 26"),
        Timing.AllowsCancel(VelrathGameplayTags::State_Combat_Dodge, 26));
    TestTrue(TEXT("Dodge is accepted at tick 27"),
        Timing.AllowsCancel(VelrathGameplayTags::State_Combat_Dodge, 27));
    TestFalse(TEXT("Block is rejected at tick 28"),
        Timing.AllowsCancel(VelrathGameplayTags::State_Combat_Block, 28));
    TestTrue(TEXT("Block is accepted at tick 29"),
        Timing.AllowsCancel(VelrathGameplayTags::State_Combat_Block, 29));
    TestFalse(TEXT("An unauthored transition is rejected"),
        Timing.AllowsCancel(VelrathGameplayTags::State_Combat_Parry, 29));
    TestFalse(TEXT("Cancels are rejected at the end boundary"),
        Timing.AllowsCancel(VelrathGameplayTags::State_Combat_Dodge, 36));

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FVelrathLightAttackStartupAndMovementTest,
    "VELRATH.Combat.LightAttack.StartupAndMovement",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVelrathLightAttackStartupAndMovementTest::RunTest(const FString& Parameters)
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
        TestTrue(TEXT("Startup Ability Set grants production Light Attack"),
            StartupAsset->GetGrantedAbilities()[0] == UVelrathLightAttackAbility::StaticClass());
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
        VelrathGameplayTags::State_Combat_LightAttack,
        1,
        EGameplayTagReplicationState::CountToOwner);
    TestEqual(TEXT("Attack suppresses Sprint and selects 234 cm/s forward"),
        Movement->GetMaxSpeed(), 234.0f);
    TestEqual(TEXT("Backward attack speed is 198.9 cm/s"),
        Movement->CalculateAttackMaxSpeed(true), 198.9f);
    TestTrue(TEXT("Attack does not clear held Sprint intent"), Movement->WantsToSprint());

    AbilitySystem->SetLooseGameplayTagCount(
        VelrathGameplayTags::State_Combat_LightAttack,
        0,
        EGameplayTagReplicationState::CountToOwner);
    TestEqual(TEXT("Held Sprint resumes after attack cleanup"), Movement->GetMaxSpeed(), 660.0f);
    TestTrue(TEXT("Sprint intent remains held after cleanup"), Movement->WantsToSprint());

    return true;
}

#endif
