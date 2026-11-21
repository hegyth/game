#if WITH_DEV_AUTOMATION_TESTS

#include "CQTest.h"
#include "Components/PIENetworkComponent.h"

#include "Abilities/VELRATHGameplayTags.h"
#include "Abilities/VelrathLightAttackAbility.h"
#include "AbilitySystemComponent.h"
#include "Attributes/VelrathAttributeSet.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/NetConnection.h"
#include "EngineUtils.h"
#include "Game/VelrathGameMode.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "InputActionValue.h"
#include "Player/VelrathCharacter.h"
#include "Player/VelrathCharacterMovementComponent.h"

#if ENABLE_PIE_NETWORK_TEST

namespace
{
constexpr int32 LightOwningClientIndex = 0;

struct FVelrathLightAttackNetworkState : public FBasePIENetworkComponentState
{
    AVelrathCharacter* TargetCharacter = nullptr;
};

AVelrathCharacter* FindLightCharacterForPlayerId(UWorld& World, const int32 PlayerId)
{
    for (TActorIterator<AVelrathCharacter> It(&World); It; ++It)
    {
        AVelrathCharacter* Character = *It;
        const APlayerState* PlayerState = Character->GetPlayerState();
        if (IsValid(Character) && PlayerState != nullptr && PlayerState->GetPlayerId() == PlayerId)
        {
            return Character;
        }
    }
    return nullptr;
}

UEnhancedInputLocalPlayerSubsystem* GetLightInputSubsystem(AVelrathCharacter& Character)
{
    const APlayerController* Controller = Cast<APlayerController>(Character.GetController());
    const ULocalPlayer* LocalPlayer = Controller != nullptr ? Controller->GetLocalPlayer() : nullptr;
    return LocalPlayer != nullptr ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
}

const FEnhancedInputActionEventBinding* FindLightStartedBinding(AVelrathCharacter& Character)
{
    const UEnhancedInputComponent* InputComponent =
        Cast<UEnhancedInputComponent>(Character.InputComponent);
    if (InputComponent == nullptr)
    {
        return nullptr;
    }

    for (const TUniquePtr<FEnhancedInputActionEventBinding>& Binding :
        InputComponent->GetActionEventBindings())
    {
        if (Binding->GetAction() == Character.GetLightAttackAction() &&
            Binding->GetTriggerEvent() == ETriggerEvent::Started)
        {
            return Binding.Get();
        }
    }
    return nullptr;
}

bool ExecuteLightStartedBinding(AVelrathCharacter& Character)
{
    const FEnhancedInputActionEventBinding* Binding = FindLightStartedBinding(Character);
    if (Binding == nullptr)
    {
        return false;
    }
    const FInputActionInstance Instance(Character.GetLightAttackAction());
    Binding->Execute(Instance);
    return true;
}

const UVelrathLightAttackAbility* GetLightInstance(const AVelrathCharacter& Character)
{
    const UAbilitySystemComponent* AbilitySystem = Character.GetAbilitySystemComponent();
    if (AbilitySystem == nullptr)
    {
        return nullptr;
    }

    for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
    {
        if (Spec.Ability != nullptr && Spec.Ability->GetClass() == UVelrathLightAttackAbility::StaticClass())
        {
            return Cast<UVelrathLightAttackAbility>(Spec.GetPrimaryInstance());
        }
    }
    return nullptr;
}
}

NETWORK_TEST_CLASS(FVelrathLightAttackNetworkTest, "VELRATH.Combat.LightAttack.Network.Authority")
{
    FPIENetworkComponent<FVelrathLightAttackNetworkState> Network{
        TestRunner,
        TestCommandBuilder,
        bInitializing};
    int32 TargetPlayerId = INDEX_NONE;
    uint64 ServerActionInstanceId = 0;
    uint64 ServerStartTick = 0;
    float InitialStamina = 0.0f;

    BEFORE_EACH()
    {
        FNetworkComponentBuilder<FVelrathLightAttackNetworkState>()
            .WithClients(2)
            .AsListenServer()
            .WithGameInstanceClass(UGameInstance::StaticClass())
            .WithGameMode(AVelrathGameMode::StaticClass())
            .Build(Network);
    }

    TEST_METHOD(OwningInputActivatesOneAuthoritativeLightAttack)
    {
        Network
            .UntilServer(TEXT("Wait for production Light Attack grant"),
                [this](FVelrathLightAttackNetworkState& State)
                {
                    if (State.ClientConnections.Num() != 2 ||
                        State.ClientConnections[LightOwningClientIndex] == nullptr)
                    {
                        return false;
                    }
                    const APlayerController* Controller =
                        State.ClientConnections[LightOwningClientIndex]->PlayerController;
                    State.TargetCharacter = Controller != nullptr
                        ? Cast<AVelrathCharacter>(Controller->GetPawn())
                        : nullptr;
                    if (State.TargetCharacter == nullptr || State.TargetCharacter->GetPlayerState() == nullptr ||
                        GetLightInstance(*State.TargetCharacter) == nullptr)
                    {
                        return false;
                    }
                    TargetPlayerId = State.TargetCharacter->GetPlayerState()->GetPlayerId();
                    InitialStamina = State.TargetCharacter->GetVelrathAttributeSet()->GetStamina();
                    return TargetPlayerId != INDEX_NONE;
                })
            .UntilClients(TEXT("Resolve startup ability on owner and pawn on remote"),
                [this](FVelrathLightAttackNetworkState& State)
                {
                    State.TargetCharacter = FindLightCharacterForPlayerId(*State.World, TargetPlayerId);
                    if (State.TargetCharacter == nullptr)
                    {
                        return false;
                    }
                    return State.ClientIndex != LightOwningClientIndex ||
                        (GetLightInstance(*State.TargetCharacter) != nullptr &&
                            GetLightInputSubsystem(*State.TargetCharacter) != nullptr &&
                            FindLightStartedBinding(*State.TargetCharacter) != nullptr);
                })
            .ThenClient(TEXT("Hold Sprint intent before attacking"), LightOwningClientIndex,
                [this](FVelrathLightAttackNetworkState& State)
                {
                    UEnhancedInputLocalPlayerSubsystem* InputSubsystem =
                        GetLightInputSubsystem(*State.TargetCharacter);
                    ASSERT_THAT(IsNotNull(InputSubsystem,
                        TEXT("Owning client must have Enhanced Input.")));
                    InputSubsystem->InjectInputForAction(
                        State.TargetCharacter->GetMoveAction(),
                        FInputActionValue(FVector2D(0.0f, 1.0f)), {}, {});
                    State.TargetCharacter->GetVelrathCharacterMovement()->SetWantsToSprint(true);
                })
            .UntilServer(TEXT("Wait for Sprint intent through CharacterMovement"),
                [](FVelrathLightAttackNetworkState& State)
                {
                    return State.TargetCharacter->GetVelrathCharacterMovement()->WantsToSprint();
                })
            .ThenClient(TEXT("Press IA_LightAttack after Sprint is authoritative"),
                LightOwningClientIndex,
                [this](FVelrathLightAttackNetworkState& State)
                {
                    ASSERT_THAT(IsTrue(ExecuteLightStartedBinding(*State.TargetCharacter),
                        TEXT("IA_LightAttack Started binding must execute on the owner.")));
                })
            .UntilServer(TEXT("Wait for authoritative Light Attack acceptance"),
                [this](FVelrathLightAttackNetworkState& State)
                {
                    const UAbilitySystemComponent* AbilitySystem =
                        State.TargetCharacter->GetAbilitySystemComponent();
                    const UVelrathLightAttackAbility* Light = GetLightInstance(*State.TargetCharacter);
                    return Light != nullptr && Light->IsActive() && Light->IsCombatTimingActive() &&
                        Light->GetActionInstanceId() != 0 &&
                        AbilitySystem->HasMatchingGameplayTag(
                            VelrathGameplayTags::State_Combat_LightAttack);
                })
            .ThenServer(TEXT("Validate authoritative timing, state, cost, and speed"),
                [this](FVelrathLightAttackNetworkState& State)
                {
                    const UVelrathLightAttackAbility* Light = GetLightInstance(*State.TargetCharacter);
                    ServerActionInstanceId = Light->GetActionInstanceId();
                    ServerStartTick = Light->GetStartTick();
                    ASSERT_THAT(IsTrue(State.World->GetNetMode() == NM_ListenServer,
                        TEXT("Light Attack CQTest must use a listen server.")));
                    ASSERT_THAT(IsTrue(ServerActionInstanceId != 0,
                        TEXT("The server must allocate a non-zero ActionInstanceId.")));
                    ASSERT_THAT(IsTrue(ServerStartTick > 0,
                        TEXT("The server Combat Clock must provide StartTick.")));
                    ASSERT_THAT(IsNear(234.0f,
                        State.TargetCharacter->GetCharacterMovement()->GetMaxSpeed(),
                        UE_SMALL_NUMBER,
                        TEXT("Authoritative forward attack max speed must be 234 cm/s.")));
                    ASSERT_THAT(IsTrue(
                        State.TargetCharacter->GetVelrathCharacterMovement()->WantsToSprint(),
                        TEXT("Attack must preserve held Sprint intent.")));
                    ASSERT_THAT(IsNear(InitialStamina,
                        State.TargetCharacter->GetVelrathAttributeSet()->GetStamina(),
                        UE_SMALL_NUMBER,
                        TEXT("Light Attack must spend zero Stamina.")));
                    State.TargetCharacter->ForceNetUpdate();
                })
            .ThenClient(TEXT("Press Light Attack again while active"), LightOwningClientIndex,
                [](FVelrathLightAttackNetworkState& State)
                {
                    ExecuteLightStartedBinding(*State.TargetCharacter);
                })
            .UntilClients(TEXT("Observe authoritative Light Attack on owner and remote"),
                [](FVelrathLightAttackNetworkState& State)
                {
                    return State.TargetCharacter->GetAbilitySystemComponent()->HasMatchingGameplayTag(
                        VelrathGameplayTags::State_Combat_LightAttack);
                })
            .ThenServer(TEXT("Duplicate input did not create a second action"),
                [this](FVelrathLightAttackNetworkState& State)
                {
                    const UVelrathLightAttackAbility* Light = GetLightInstance(*State.TargetCharacter);
                    ASSERT_THAT(IsTrue(Light != nullptr && Light->IsActive(),
                        TEXT("The original Light Attack remains active.")));
                    ASSERT_THAT(AreEqual(ServerActionInstanceId, Light->GetActionInstanceId(),
                        TEXT("Repeated activation must retain the original action instance.")));
                    ASSERT_THAT(AreEqual(ServerStartTick, Light->GetStartTick(),
                        TEXT("Repeated activation must not replace StartTick.")));
                })
            .UntilServer(TEXT("Wait for tick 36 completion"),
                [](FVelrathLightAttackNetworkState& State)
                {
                    const UAbilitySystemComponent* AbilitySystem =
                        State.TargetCharacter->GetAbilitySystemComponent();
                    return !AbilitySystem->HasMatchingGameplayTag(
                            VelrathGameplayTags::State_Combat_LightAttack) &&
                        AbilitySystem->HasMatchingGameplayTag(
                            VelrathGameplayTags::State_Combat_Locomotion);
                })
            .ThenServer(TEXT("Validate completion restores movement"),
                [this](FVelrathLightAttackNetworkState& State)
                {
                    const UVelrathLightAttackAbility* Light = GetLightInstance(*State.TargetCharacter);
                    ASSERT_THAT(IsTrue(Light != nullptr && !Light->IsActive(),
                        TEXT("Light Attack must end at TotalTicks.")));
                    ASSERT_THAT(AreEqual(EVelrathCombatActionEndReason::Completed,
                        Light->GetLastEndReason(), TEXT("Tick 36 must be natural completion.")));
                    ASSERT_THAT(IsNear(660.0f,
                        State.TargetCharacter->GetCharacterMovement()->GetMaxSpeed(),
                        UE_SMALL_NUMBER,
                        TEXT("Held Sprint speed must resume after completion.")));
                    ASSERT_THAT(IsNear(InitialStamina,
                        State.TargetCharacter->GetVelrathAttributeSet()->GetStamina(),
                        UE_SMALL_NUMBER,
                        TEXT("Stamina must remain unchanged after completion.")));
                    State.TargetCharacter->ForceNetUpdate();
                })
            .UntilClients(TEXT("Owner and remote observe Locomotion cleanup"),
                [](FVelrathLightAttackNetworkState& State)
                {
                    const UAbilitySystemComponent* AbilitySystem =
                        State.TargetCharacter->GetAbilitySystemComponent();
                    return !AbilitySystem->HasMatchingGameplayTag(
                            VelrathGameplayTags::State_Combat_LightAttack) &&
                        AbilitySystem->HasMatchingGameplayTag(
                            VelrathGameplayTags::State_Combat_Locomotion);
                })
            .ThenClient(TEXT("Release held movement input"), LightOwningClientIndex,
                [](FVelrathLightAttackNetworkState& State)
                {
                    UEnhancedInputLocalPlayerSubsystem* InputSubsystem =
                        GetLightInputSubsystem(*State.TargetCharacter);
                    InputSubsystem->InjectInputForAction(
                        State.TargetCharacter->GetMoveAction(), FInputActionValue(FVector2D::ZeroVector), {}, {});
                    State.TargetCharacter->GetVelrathCharacterMovement()->SetWantsToSprint(false);
                    InputSubsystem->InjectInputForAction(
                        State.TargetCharacter->GetLightAttackAction(), FInputActionValue(false), {}, {});
                });
    }
};

#endif
#endif
