#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "EnhancedActionKeyMapping.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "Abilities/VELRATHGameplayTags.h"
#include "Abilities/VelrathLightAttackAbility.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Attributes/VelrathAttributeSet.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Player/VelrathCharacter.h"
#include "Player/VelrathCharacterMovementComponent.h"
#include "Tests/VelrathTestGameplayAbilities.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

namespace
{
const FEnhancedActionKeyMapping* FindMapping(
    const UInputMappingContext& MappingContext,
    const UInputAction* Action,
    const FKey Key)
{
    return MappingContext.GetMappings().FindByPredicate(
        [Action, Key](const FEnhancedActionKeyMapping& Mapping)
        {
            return Mapping.Action == Action && Mapping.Key == Key;
        });
}

const FEnhancedInputActionEventBinding* FindBinding(
    const UEnhancedInputComponent& InputComponent,
    const UInputAction* Action,
    const ETriggerEvent TriggerEvent)
{
    for (const TUniquePtr<FEnhancedInputActionEventBinding>& Binding : InputComponent.GetActionEventBindings())
    {
        if (Binding->GetAction() == Action && Binding->GetTriggerEvent() == TriggerEvent)
        {
            return Binding.Get();
        }
    }

    return nullptr;
}

class FValidateVelrathInputPieCommand final : public IAutomationLatentCommand
{
public:
    explicit FValidateVelrathInputPieCommand(FAutomationTestBase* InTest)
        : Test(InTest)
        , StartTimeSeconds(FPlatformTime::Seconds())
    {
    }

    virtual bool Update() override
    {
        if (GEngine == nullptr)
        {
            Test->AddError(TEXT("GEngine is unavailable while waiting for input PIE."));
            return true;
        }

        UWorld* PieWorld = nullptr;
        for (const FWorldContext& WorldContext : GEngine->GetWorldContexts())
        {
            if (WorldContext.WorldType == EWorldType::PIE && WorldContext.World() != nullptr)
            {
                PieWorld = WorldContext.World();
                break;
            }
        }

        APlayerController* PlayerController = PieWorld != nullptr ? PieWorld->GetFirstPlayerController() : nullptr;
        AVelrathCharacter* Character =
            PlayerController != nullptr ? Cast<AVelrathCharacter>(PlayerController->GetPawn()) : nullptr;
        if (Character == nullptr)
        {
            if (FPlatformTime::Seconds() - StartTimeSeconds >= 15.0)
            {
                Test->AddError(TEXT("Timed out waiting for BP_VelrathCharacter in input PIE."));
                return true;
            }

            return false;
        }

        ULocalPlayer* LocalPlayer = PlayerController->GetLocalPlayer();
        UEnhancedInputLocalPlayerSubsystem* InputSubsystem =
            LocalPlayer != nullptr ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
        if (InputSubsystem == nullptr)
        {
            Test->AddError(TEXT("The local PlayerController has no Enhanced Input subsystem."));
            return true;
        }

        if (!bInitialized)
        {
            Test->TestEqual(
                TEXT("Input PIE uses BP_VelrathCharacter"),
                Character->GetClass()->GetPathName(),
                FString(TEXT("/Game/Characters/BP_VelrathCharacter.BP_VelrathCharacter_C")));
            Test->TestTrue(
                TEXT("The local PlayerController has the Character mapping context"),
                InputSubsystem->HasMappingContext(Character->GetDefaultMappingContext()));

            const UEnhancedInputComponent* InputComponent = Cast<UEnhancedInputComponent>(Character->InputComponent);
            Test->TestNotNull(TEXT("BP_VelrathCharacter uses UEnhancedInputComponent"), InputComponent);
            Test->TestEqual(
                TEXT("BP_VelrathCharacter installs locomotion plus combat input event bindings"),
                InputComponent != nullptr ? InputComponent->GetActionEventBindings().Num() : 0,
                23);

            InitialHealth = Character->GetVelrathAttributeSet()->GetHealth();
            InitialStamina = Character->GetVelrathAttributeSet()->GetStamina();
            Test->TestTrue(TEXT("OnePlayerPIE input owner is locally controlled"), Character->IsLocallyControlled());
            Test->TestTrue(TEXT("OnePlayerPIE input owner is authoritative"), Character->HasAuthority());
            Test->TestEqual(TEXT("Startup Ability Set grants exactly three production abilities"),
                Character->GetStartupAbilityHandleCount(), 3);
            if (Character->GetStartupAbilityHandleCount() == 3)
            {
                LightAbilityHandle = Character->GetStartupAbilityHandles()[0];
                const FGameplayAbilitySpec* LightSpec =
                    Character->GetAbilitySystemComponent()->FindAbilitySpecFromHandle(LightAbilityHandle);
                Test->TestTrue(TEXT("The production input target is Light Attack"),
                    LightSpec != nullptr &&
                    LightSpec->Ability != nullptr &&
                    LightSpec->Ability->GetClass() == UVelrathLightAttackAbility::StaticClass());
            }

            const UAnimInstance* AnimInstance = Character->GetMesh()->GetAnimInstance();
            Test->TestNotNull(TEXT("BP_VelrathCharacter has an active AnimInstance"), AnimInstance);
            if (AnimInstance != nullptr)
            {
                Test->TestEqual(
                    TEXT("BP_VelrathCharacter uses ABP_Unarmed"),
                    AnimInstance->GetClass()->GetPathName(),
                    FString(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C")));
            }

            InitialLocation = Character->GetActorLocation();
            InitialControlYaw = PlayerController->GetControlRotation().Yaw;
            ExerciseStartTimeSeconds = FPlatformTime::Seconds();
            bInitialized = true;
        }

        if (!bReleasedInput)
        {
            InputSubsystem->InjectInputForAction(
                Character->GetMoveAction(),
                FInputActionValue(FVector2D(0.0f, 1.0f)),
                {},
                {});
            InputSubsystem->InjectInputForAction(
                Character->GetLookAction(),
                FInputActionValue(FVector2D(0.5f, 0.0f)),
                {},
                {});
            InputSubsystem->InjectInputForAction(
                Character->GetSprintAction(),
                FInputActionValue(true),
                {},
                {});
            bObservedSprintSpeed |= FMath::IsNearlyEqual(
                Character->GetCharacterMovement()->GetMaxSpeed(),
                Character->GetSprintSpeed());

            // Exercise Sprint before starting the attack because Light Attack intentionally suppresses
            // Sprint speed while preserving its input intent.
            if (bObservedSprintSpeed)
            {
                // Sustained Block is exercised separately by Combat.Block.Network;
                // simultaneous Light/Block Started ordering is not an input priority contract.
                const UInputAction* PressedCombatActions[] = {
                    Character->GetLightAttackAction(),
                    Character->GetParryAction(),
                    Character->GetDodgeAction(),
                    Character->GetEchoAction()};
                for (const UInputAction* CombatAction : PressedCombatActions)
                {
                    InputSubsystem->InjectInputForAction(CombatAction, FInputActionValue(true), {}, {});
                }

                if (const FGameplayAbilitySpec* LightSpec =
                        Character->GetAbilitySystemComponent()->FindAbilitySpecFromHandle(LightAbilityHandle))
                {
                    bObservedLightAttackActive |= LightSpec->IsActive();
                }
            }

            if (FPlatformTime::Seconds() - ExerciseStartTimeSeconds < 0.5)
            {
                return false;
            }

            InputSubsystem->InjectInputForAction(
                Character->GetMoveAction(),
                FInputActionValue(FVector2D::ZeroVector),
                {},
                {});
            InputSubsystem->InjectInputForAction(
                Character->GetLookAction(),
                FInputActionValue(FVector2D::ZeroVector),
                {},
                {});
            InputSubsystem->InjectInputForAction(
                Character->GetSprintAction(),
                FInputActionValue(false),
                {},
                {});
            const UInputAction* ReleasedCombatActions[] = {
                Character->GetLightAttackAction(),
                Character->GetHeavyAttackAction(),
                Character->GetBlockAction(),
                Character->GetParryAction(),
                Character->GetDodgeAction(),
                Character->GetEchoAction()};
            for (const UInputAction* CombatAction : ReleasedCombatActions)
            {
                InputSubsystem->InjectInputForAction(CombatAction, FInputActionValue(false), {}, {});
            }
            ReleaseTimeSeconds = FPlatformTime::Seconds();
            bReleasedInput = true;
            return false;
        }

        if (FPlatformTime::Seconds() - ReleaseTimeSeconds < 0.15)
        {
            return false;
        }

        if (Character->GetAbilitySystemComponent()->HasMatchingGameplayTag(
                VelrathGameplayTags::State_Combat_LightAttack))
        {
            return false;
        }

        Test->TestTrue(TEXT("Sprint input reaches 660 cm/s in PIE"), bObservedSprintSpeed);
        Test->TestEqual(
            TEXT("Releasing Sprint restores 520 cm/s in PIE"),
            Character->GetCharacterMovement()->GetMaxSpeed(),
            520.0f);
        Test->TestTrue(
            TEXT("Move input changes the Character capsule location in PIE"),
            FVector::DistSquared2D(InitialLocation, Character->GetActorLocation()) > FMath::Square(10.0f));
        Test->TestTrue(
            TEXT("Look input changes local ControlRotation yaw in PIE"),
            !FMath::IsNearlyEqual(InitialControlYaw, PlayerController->GetControlRotation().Yaw));
        Test->TestEqual(
            TEXT("Combat input does not change Health directly"),
            Character->GetVelrathAttributeSet()->GetHealth(),
            InitialHealth);
        Test->TestEqual(
            TEXT("Combat input does not change Stamina directly"),
            Character->GetVelrathAttributeSet()->GetStamina(),
            InitialStamina);
        UAbilitySystemComponent* AbilitySystem = Character->GetAbilitySystemComponent();
        FGameplayAbilitySpec* LightSpec = AbilitySystem->FindAbilitySpecFromHandle(LightAbilityHandle);
        Test->TestTrue(TEXT("IA_LightAttack activated the production GAS ability"),
            LightSpec != nullptr && bObservedLightAttackActive);
        AbilitySystem->CancelAbilityHandle(LightAbilityHandle);
        Test->TestTrue(TEXT("The server can enter Dead for the input gate test"), Character->EnterDeadState());

        const UEnhancedInputComponent* InputComponent = Cast<UEnhancedInputComponent>(Character->InputComponent);
        const FEnhancedInputActionEventBinding* LightStartedBinding = InputComponent != nullptr
            ? FindBinding(*InputComponent, Character->GetLightAttackAction(), ETriggerEvent::Started)
            : nullptr;
        Test->TestNotNull(TEXT("Light Attack Started binding remains available while Dead"), LightStartedBinding);
        if (LightStartedBinding != nullptr)
        {
            const FInputActionInstance LightInstance(Character->GetLightAttackAction());
            LightStartedBinding->Execute(LightInstance);
        }
        Test->TestFalse(TEXT("Combat input cannot activate an ability after death"),
            LightSpec != nullptr && LightSpec->IsActive());

        return true;
    }

private:
    FAutomationTestBase* Test;
    double StartTimeSeconds;
    double ExerciseStartTimeSeconds = 0.0;
    double ReleaseTimeSeconds = 0.0;
    FVector InitialLocation = FVector::ZeroVector;
    float InitialControlYaw = 0.0f;
    float InitialHealth = 0.0f;
    float InitialStamina = 0.0f;
    FGameplayAbilitySpecHandle LightAbilityHandle;
    bool bInitialized = false;
    bool bReleasedInput = false;
    bool bObservedSprintSpeed = false;
    bool bObservedLightAttackActive = false;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FVelrathInputBindingsTest,
    "VELRATH.Input.Bindings",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVelrathInputBindingsTest::RunTest(const FString& Parameters)
{
    UClass* CharacterClass = LoadClass<AVelrathCharacter>(
        nullptr,
        TEXT("/Game/Characters/BP_VelrathCharacter.BP_VelrathCharacter_C"));
    const AVelrathCharacter* CharacterDefaults = CharacterClass != nullptr
        ? Cast<AVelrathCharacter>(CharacterClass->GetDefaultObject())
        : nullptr;
    TestNotNull(TEXT("BP_VelrathCharacter loads with its input assets"), CharacterDefaults);
    if (CharacterDefaults == nullptr)
    {
        return false;
    }

    const UInputMappingContext* MappingContext = CharacterDefaults->GetDefaultMappingContext();
    const UInputAction* MoveAction = CharacterDefaults->GetMoveAction();
    const UInputAction* LookAction = CharacterDefaults->GetLookAction();
    const UInputAction* SprintAction = CharacterDefaults->GetSprintAction();
    const UInputAction* LightAction = CharacterDefaults->GetLightAttackAction();
    const UInputAction* HeavyAction = CharacterDefaults->GetHeavyAttackAction();
    const UInputAction* BlockAction = CharacterDefaults->GetBlockAction();
    const UInputAction* ParryAction = CharacterDefaults->GetParryAction();
    const UInputAction* DodgeAction = CharacterDefaults->GetDodgeAction();
    const UInputAction* EchoAction = CharacterDefaults->GetEchoAction();
    TestNotNull(TEXT("Default Input Mapping Context exists"), MappingContext);
    TestNotNull(TEXT("Move Input Action exists"), MoveAction);
    TestNotNull(TEXT("Look Input Action exists"), LookAction);
    TestNotNull(TEXT("Sprint Input Action exists"), SprintAction);
    TestNotNull(TEXT("Light Attack Input Action exists"), LightAction);
    TestNotNull(TEXT("Heavy Attack Input Action exists"), HeavyAction);
    TestNotNull(TEXT("Block Input Action exists"), BlockAction);
    TestNotNull(TEXT("Parry Input Action exists"), ParryAction);
    TestNotNull(TEXT("Dodge Input Action exists"), DodgeAction);
    TestNotNull(TEXT("Echo Input Action exists"), EchoAction);
    if (MappingContext == nullptr || MoveAction == nullptr || LookAction == nullptr || SprintAction == nullptr ||
        LightAction == nullptr || HeavyAction == nullptr || BlockAction == nullptr || ParryAction == nullptr ||
        DodgeAction == nullptr || EchoAction == nullptr)
    {
        return false;
    }

    TestEqual(TEXT("Move is an Axis2D action"), MoveAction->ValueType, EInputActionValueType::Axis2D);
    TestEqual(TEXT("Look is an Axis2D action"), LookAction->ValueType, EInputActionValueType::Axis2D);
    TestEqual(TEXT("Sprint is a Boolean action"), SprintAction->ValueType, EInputActionValueType::Boolean);
    const UInputAction* CombatActions[] = {LightAction, HeavyAction, BlockAction, ParryAction, DodgeAction, EchoAction};
    for (const UInputAction* CombatAction : CombatActions)
    {
        TestEqual(TEXT("Every combat action is Boolean"), CombatAction->ValueType, EInputActionValueType::Boolean);
    }
    TestEqual(TEXT("The asset context contains exactly twelve approved key mappings"), MappingContext->GetMappings().Num(), 12);
    TestEqual(TEXT("Mapping Context asset path"), MappingContext->GetPathName(), FString(TEXT("/Game/Input/IMC_Velrath.IMC_Velrath")));

    const FEnhancedActionKeyMapping* ForwardMapping = FindMapping(*MappingContext, MoveAction, EKeys::W);
    const FEnhancedActionKeyMapping* BackwardMapping = FindMapping(*MappingContext, MoveAction, EKeys::S);
    const FEnhancedActionKeyMapping* LeftMapping = FindMapping(*MappingContext, MoveAction, EKeys::A);
    const FEnhancedActionKeyMapping* RightMapping = FindMapping(*MappingContext, MoveAction, EKeys::D);
    TestNotNull(TEXT("W maps to Move"), ForwardMapping);
    TestNotNull(TEXT("S maps to Move"), BackwardMapping);
    TestNotNull(TEXT("A maps to Move"), LeftMapping);
    TestNotNull(TEXT("D maps to Move"), RightMapping);
    TestNotNull(TEXT("Mouse X/Y maps to Look"), FindMapping(*MappingContext, LookAction, EKeys::Mouse2D));
    TestNotNull(TEXT("Left Shift maps to Sprint"), FindMapping(*MappingContext, SprintAction, EKeys::LeftShift));
    TestNotNull(TEXT("Left Mouse maps to Light Attack"), FindMapping(*MappingContext, LightAction, EKeys::LeftMouseButton));
    TestNotNull(TEXT("Right Mouse maps to Heavy Attack"), FindMapping(*MappingContext, HeavyAction, EKeys::RightMouseButton));
    TestNotNull(TEXT("Q maps to Block"), FindMapping(*MappingContext, BlockAction, EKeys::Q));
    TestNotNull(TEXT("E maps to Parry"), FindMapping(*MappingContext, ParryAction, EKeys::E));
    TestNotNull(TEXT("Space maps to Dodge"), FindMapping(*MappingContext, DodgeAction, EKeys::SpaceBar));
    TestNotNull(TEXT("R maps to Echo"), FindMapping(*MappingContext, EchoAction, EKeys::R));

    TSet<FKey> UniqueKeys;
    for (const FEnhancedActionKeyMapping& Mapping : MappingContext->GetMappings())
    {
        TestTrue(TEXT("Every approved mapping uses a unique key"), !UniqueKeys.Contains(Mapping.Key));
        UniqueKeys.Add(Mapping.Key);
    }

    TestTrue(
        TEXT("W is swizzled onto the Move Y axis"),
        ForwardMapping != nullptr && ForwardMapping->Modifiers.Num() == 1 &&
            ForwardMapping->Modifiers[0]->IsA<UInputModifierSwizzleAxis>());
    TestTrue(
        TEXT("S is negated and swizzled onto the Move Y axis"),
        BackwardMapping != nullptr && BackwardMapping->Modifiers.Num() == 2 &&
            BackwardMapping->Modifiers[0]->IsA<UInputModifierNegate>() &&
            BackwardMapping->Modifiers[1]->IsA<UInputModifierSwizzleAxis>());
    TestTrue(
        TEXT("A is negated on the Move X axis"),
        LeftMapping != nullptr && LeftMapping->Modifiers.Num() == 1 &&
            LeftMapping->Modifiers[0]->IsA<UInputModifierNegate>());
    TestTrue(TEXT("D stays positive on the Move X axis"), RightMapping != nullptr && RightMapping->Modifiers.IsEmpty());

    UWorld* World = FAutomationEditorCommonUtils::CreateNewMap();
    TestNotNull(TEXT("An Unreal test world is available"), World);
    AVelrathCharacter* Character = World != nullptr
        ? World->SpawnActor<AVelrathCharacter>(CharacterClass)
        : nullptr;
    TestNotNull(TEXT("A VELRATH Character can be spawned"), Character);
    if (Character == nullptr)
    {
        return false;
    }

    UEnhancedInputComponent* InputComponent = NewObject<UEnhancedInputComponent>(Character);
    Character->SetupPlayerInputComponent(InputComponent);
    TestEqual(TEXT("Locomotion and combat expose twenty-three runtime event bindings"), InputComponent->GetActionEventBindings().Num(), 23);
    Character->SetupPlayerInputComponent(InputComponent);
    TestEqual(TEXT("Repeated setup does not duplicate input bindings"), InputComponent->GetActionEventBindings().Num(), 23);

    const FEnhancedInputActionEventBinding* MoveBinding =
        FindBinding(*InputComponent, Character->GetMoveAction(), ETriggerEvent::Triggered);
    const FEnhancedInputActionEventBinding* LookBinding =
        FindBinding(*InputComponent, Character->GetLookAction(), ETriggerEvent::Triggered);
    const FEnhancedInputActionEventBinding* SprintStartedBinding =
        FindBinding(*InputComponent, Character->GetSprintAction(), ETriggerEvent::Started);
    const FEnhancedInputActionEventBinding* SprintCompletedBinding =
        FindBinding(*InputComponent, Character->GetSprintAction(), ETriggerEvent::Completed);
    const FEnhancedInputActionEventBinding* SprintCanceledBinding =
        FindBinding(*InputComponent, Character->GetSprintAction(), ETriggerEvent::Canceled);
    TestNotNull(TEXT("Move binds Triggered"), MoveBinding);
    TestNotNull(TEXT("Look binds Triggered"), LookBinding);
    TestNotNull(TEXT("Sprint binds Started"), SprintStartedBinding);
    TestNotNull(TEXT("Sprint binds Completed"), SprintCompletedBinding);
    TestNotNull(TEXT("Sprint binds Canceled"), SprintCanceledBinding);
    for (const UInputAction* CombatAction : CombatActions)
    {
        TestNotNull(TEXT("Combat action binds Started"), FindBinding(*InputComponent, CombatAction, ETriggerEvent::Started));
        TestNotNull(TEXT("Combat action binds Completed"), FindBinding(*InputComponent, CombatAction, ETriggerEvent::Completed));
        TestNotNull(TEXT("Combat action binds Canceled"), FindBinding(*InputComponent, CombatAction, ETriggerEvent::Canceled));
    }

    const FInputActionInstance SprintInstance(Character->GetSprintAction());
    TestFalse(TEXT("Character starts without sprint intent"), Character->GetVelrathCharacterMovement()->WantsToSprint());
    if (SprintStartedBinding != nullptr)
    {
        SprintStartedBinding->Execute(SprintInstance);
        TestTrue(TEXT("Sprint Started records predicted sprint intent"), Character->GetVelrathCharacterMovement()->WantsToSprint());
    }
    if (SprintCompletedBinding != nullptr)
    {
        SprintCompletedBinding->Execute(SprintInstance);
        TestFalse(TEXT("Sprint Completed clears predicted sprint intent"), Character->GetVelrathCharacterMovement()->WantsToSprint());
    }
    if (SprintStartedBinding != nullptr && SprintCanceledBinding != nullptr)
    {
        SprintStartedBinding->Execute(SprintInstance);
        SprintCanceledBinding->Execute(SprintInstance);
        TestFalse(TEXT("Sprint Canceled clears predicted sprint intent"), Character->GetVelrathCharacterMovement()->WantsToSprint());
    }

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FVelrathInputPieTest,
    "VELRATH.Input.OnePlayerPIE",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVelrathInputPieTest::RunTest(const FString& Parameters)
{
    ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Maps/L_Dev")));
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
    ADD_LATENT_AUTOMATION_COMMAND(FValidateVelrathInputPieCommand(this));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());

    return true;
}

#endif
