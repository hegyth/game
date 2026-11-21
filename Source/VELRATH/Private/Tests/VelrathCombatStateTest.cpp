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
struct FStateAbilityCase
{
    TSubclassOf<UGameplayAbility> AbilityClass;
    FGameplayTag StateTag;
};

AVelrathCharacter* SpawnPossessedStateTestCharacter(UWorld& World)
{
    AVelrathCharacter* Character = World.SpawnActor<AVelrathCharacter>();
    APlayerController* Controller = World.SpawnActor<APlayerController>();
    if (Character != nullptr && Controller != nullptr)
    {
        Controller->Possess(Character);
    }
    return Character;
}

FGameplayAbilitySpecHandle GrantAbility(
    UAbilitySystemComponent& AbilitySystemComponent,
    const TSubclassOf<UGameplayAbility> AbilityClass)
{
    return AbilitySystemComponent.GiveAbility(FGameplayAbilitySpec(AbilityClass, 1));
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FVelrathCombatStateLifecycleTest,
    "VELRATH.Combat.State.Lifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVelrathCombatStateLifecycleTest::RunTest(const FString& Parameters)
{
    UWorld* World = FAutomationEditorCommonUtils::CreateNewMap();
    TestNotNull(TEXT("A state-transition test world is available"), World);
    if (World == nullptr)
    {
        return false;
    }

    AddExpectedError(TEXT("StartupAbilitySet is not configured"), EAutomationExpectedErrorFlags::Contains, 1);
    AVelrathCharacter* Character = SpawnPossessedStateTestCharacter(*World);
    TestNotNull(TEXT("An authoritative VELRATH Character is possessed"), Character);
    if (Character == nullptr)
    {
        return false;
    }

    UAbilitySystemComponent* AbilitySystem = Character->GetAbilitySystemComponent();
    TestNotNull(TEXT("The Character owns its ASC"), AbilitySystem);
    if (AbilitySystem == nullptr)
    {
        return false;
    }

    TestTrue(TEXT("Possession establishes Locomotion"),
        AbilitySystem->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Locomotion));
    TestEqual(TEXT("Locomotion is not duplicated"),
        AbilitySystem->GetGameplayTagCount(VelrathGameplayTags::State_Combat_Locomotion), 1);

    const TArray<FStateAbilityCase> Cases = {
        {UVelrathLightStateTestAbility::StaticClass(), VelrathGameplayTags::State_Combat_LightAttack},
        {UVelrathHeavyStateTestAbility::StaticClass(), VelrathGameplayTags::State_Combat_HeavyAttack},
        {UVelrathBlockStateTestAbility::StaticClass(), VelrathGameplayTags::State_Combat_Block},
        {UVelrathParryStateTestAbility::StaticClass(), VelrathGameplayTags::State_Combat_Parry},
        {UVelrathDodgeStateTestAbility::StaticClass(), VelrathGameplayTags::State_Combat_Dodge},
        {UVelrathAbilityCastStateTestAbility::StaticClass(), VelrathGameplayTags::State_Combat_AbilityCast},
        {UVelrathEchoCastStateTestAbility::StaticClass(), VelrathGameplayTags::State_Combat_EchoCast},
    };

    for (const FStateAbilityCase& AbilityCase : Cases)
    {
        const FGameplayAbilitySpecHandle Handle = GrantAbility(*AbilitySystem, AbilityCase.AbilityClass);
        TestTrue(TEXT("State test ability receives a valid GAS handle"), Handle.IsValid());
        TestTrue(TEXT("A living action activates from Locomotion"), AbilitySystem->TryActivateAbility(Handle));
        TestEqual(TEXT("The action owns its canonical tag exactly once"),
            AbilitySystem->GetGameplayTagCount(AbilityCase.StateTag), 1);
        TestFalse(TEXT("Locomotion is absent while an action is active"),
            AbilitySystem->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Locomotion));

        AbilitySystem->CancelAbilityHandle(Handle);
        TestEqual(TEXT("Action cleanup removes its canonical tag"),
            AbilitySystem->GetGameplayTagCount(AbilityCase.StateTag), 0);
        TestEqual(TEXT("Action cleanup restores one Locomotion tag"),
            AbilitySystem->GetGameplayTagCount(VelrathGameplayTags::State_Combat_Locomotion), 1);
        AbilitySystem->ClearAbility(Handle);
    }

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FVelrathCombatStateOverrideTest,
    "VELRATH.Combat.State.Overrides",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVelrathCombatStateOverrideTest::RunTest(const FString& Parameters)
{
    UWorld* World = FAutomationEditorCommonUtils::CreateNewMap();
    TestNotNull(TEXT("An override test world is available"), World);
    if (World == nullptr)
    {
        return false;
    }

    AddExpectedError(TEXT("StartupAbilitySet is not configured"), EAutomationExpectedErrorFlags::Contains, 1);
    AVelrathCharacter* Character = SpawnPossessedStateTestCharacter(*World);
    UAbilitySystemComponent* AbilitySystem = Character != nullptr ? Character->GetAbilitySystemComponent() : nullptr;
    TestNotNull(TEXT("An authoritative ASC is available"), AbilitySystem);
    if (Character == nullptr || AbilitySystem == nullptr)
    {
        return false;
    }

    const FGameplayAbilitySpecHandle LightHandle = GrantAbility(
        *AbilitySystem,
        UVelrathLightStateTestAbility::StaticClass());
    const FGameplayAbilitySpecHandle DodgeHandle = GrantAbility(
        *AbilitySystem,
        UVelrathDodgeStateTestAbility::StaticClass());
    TestTrue(TEXT("Light activates from Locomotion"), AbilitySystem->TryActivateAbility(LightHandle));
    TestFalse(TEXT("Dodge is rejected outside its future authored cancel window"),
        AbilitySystem->TryActivateAbility(DodgeHandle));

    AbilitySystem->SetLooseGameplayTagCount(
        VelrathGameplayTags::State_Control_Stagger,
        1,
        EGameplayTagReplicationState::CountToOwner);
    const FGameplayTagContainer StaggerFilter(VelrathGameplayTags::State_Control_Stagger);
    AbilitySystem->CancelAbilities(&StaggerFilter);
    TestFalse(TEXT("Stagger cancels an ability configured as Stagger-interruptible"),
        AbilitySystem->FindAbilitySpecFromHandle(LightHandle)->IsActive());
    TestFalse(TEXT("Control state suppresses Locomotion"),
        AbilitySystem->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Locomotion));

    AbilitySystem->SetLooseGameplayTagCount(
        VelrathGameplayTags::State_Control_Stagger,
        0,
        EGameplayTagReplicationState::CountToOwner);
    TestTrue(TEXT("Control cleanup restores Locomotion"),
        AbilitySystem->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Locomotion));

    const FGameplayAbilitySpecHandle HeavyHandle = GrantAbility(
        *AbilitySystem,
        UVelrathHeavyStateTestAbility::StaticClass());
    TestTrue(TEXT("Heavy activates after control cleanup"), AbilitySystem->TryActivateAbility(HeavyHandle));
    AbilitySystem->SetLooseGameplayTagCount(
        VelrathGameplayTags::State_Control_Stagger,
        1,
        EGameplayTagReplicationState::CountToOwner);
    AbilitySystem->CancelAbilities(&StaggerFilter);
    TestTrue(TEXT("Stagger preserves an ability not configured for Stagger"),
        AbilitySystem->FindAbilitySpecFromHandle(HeavyHandle)->IsActive());
    AbilitySystem->SetLooseGameplayTagCount(
        VelrathGameplayTags::State_Control_Stagger,
        0,
        EGameplayTagReplicationState::CountToOwner);

    AbilitySystem->SetLooseGameplayTagCount(
        VelrathGameplayTags::State_Control_GuardBreak,
        1,
        EGameplayTagReplicationState::CountToOwner);
    const FGameplayTagContainer GuardBreakFilter(VelrathGameplayTags::State_Control_GuardBreak);
    AbilitySystem->CancelAbilities(&GuardBreakFilter);
    TestFalse(TEXT("GuardBreak cancels an ability configured as GuardBreak-interruptible"),
        AbilitySystem->FindAbilitySpecFromHandle(HeavyHandle)->IsActive());
    AbilitySystem->SetLooseGameplayTagCount(
        VelrathGameplayTags::State_Control_GuardBreak,
        0,
        EGameplayTagReplicationState::CountToOwner);

    TestTrue(TEXT("A living action can activate before death"), AbilitySystem->TryActivateAbility(DodgeHandle));
    TestTrue(TEXT("The authority can enter Dead"), Character->EnterDeadState());
    TestFalse(TEXT("Dead cancels the active combat ability"),
        AbilitySystem->FindAbilitySpecFromHandle(DodgeHandle)->IsActive());
    TestEqual(TEXT("Dead is applied exactly once"),
        AbilitySystem->GetGameplayTagCount(VelrathGameplayTags::State_Life_Dead), 1);
    TestFalse(TEXT("Dead suppresses Locomotion"),
        AbilitySystem->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Locomotion));
    TestFalse(TEXT("Dead prevents new living actions"), AbilitySystem->TryActivateAbility(LightHandle));
    TestTrue(TEXT("Repeated authoritative death transition is idempotent"), Character->EnterDeadState());
    TestEqual(TEXT("Repeated death transition does not duplicate Dead"),
        AbilitySystem->GetGameplayTagCount(VelrathGameplayTags::State_Life_Dead), 1);

    return true;
}

#endif
