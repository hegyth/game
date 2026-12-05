#if WITH_DEV_AUTOMATION_TESTS

#include "CQTest.h"
#include "Components/PIENetworkComponent.h"

#include "Abilities/VELRATHGameplayTags.h"
#include "Abilities/VelrathHeavyAttackAbility.h"
#include "AbilitySystemComponent.h"
#include "Abilities/VelrathLightAttackAbility.h"
#include "Combat/VelrathCombatClockSubsystem.h"
#include "Tests/VelrathTestGameplayAbilities.h"
#include "Attributes/VelrathAttributeSet.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/NetConnection.h"
#include "EngineUtils.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Game/VelrathGameMode.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "InputActionValue.h"
#include "Player/VelrathCharacter.h"
#include "Player/VelrathCharacterMovementComponent.h"

#if ENABLE_PIE_NETWORK_TEST

namespace
{
void SpawnHeavyAttackTestFloor(UWorld& World, const FVector& CharacterLocation)
{
    FActorSpawnParameters SpawnParameters;
    SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AStaticMeshActor* Floor = World.SpawnActor<AStaticMeshActor>(
        CharacterLocation - FVector(0.0f, 0.0f, 140.0f),
        FRotator::ZeroRotator,
        SpawnParameters);
    check(Floor != nullptr);
    Floor->SetReplicates(false);

    UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    check(CubeMesh != nullptr);
    UStaticMeshComponent* FloorMesh = Floor->GetStaticMeshComponent();
    FloorMesh->SetMobility(EComponentMobility::Movable);
    FloorMesh->SetStaticMesh(CubeMesh);
    FloorMesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
    Floor->SetActorScale3D(FVector(50.0f, 50.0f, 1.0f));
    FloorMesh->SetMobility(EComponentMobility::Static);
}

constexpr int32 HeavyOwningClientIndex = 0;

struct FVelrathHeavyAttackNetworkState : public FBasePIENetworkComponentState
{
    AVelrathCharacter* TargetCharacter = nullptr;
};

AVelrathCharacter* FindHeavyCharacterForPlayerId(UWorld& World, const int32 PlayerId)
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

UEnhancedInputLocalPlayerSubsystem* GetHeavyInputSubsystem(AVelrathCharacter& Character)
{
    const APlayerController* Controller = Cast<APlayerController>(Character.GetController());
    const ULocalPlayer* LocalPlayer = Controller != nullptr ? Controller->GetLocalPlayer() : nullptr;
    return LocalPlayer != nullptr ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
}

const FEnhancedInputActionEventBinding* FindHeavyStartedBinding(AVelrathCharacter& Character)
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
        if (Binding->GetAction() == Character.GetHeavyAttackAction() &&
            Binding->GetTriggerEvent() == ETriggerEvent::Started)
        {
            return Binding.Get();
        }
    }
    return nullptr;
}

bool ExecuteHeavyStartedBinding(AVelrathCharacter& Character)
{
    const FEnhancedInputActionEventBinding* Binding = FindHeavyStartedBinding(Character);
    if (Binding == nullptr)
    {
        return false;
    }
    const FInputActionInstance Instance(Character.GetHeavyAttackAction());
    Binding->Execute(Instance);
    return true;
}

const UVelrathHeavyAttackAbility* GetHeavyInstance(const AVelrathCharacter& Character)
{
    const UAbilitySystemComponent* AbilitySystem = Character.GetAbilitySystemComponent();
    if (AbilitySystem == nullptr)
    {
        return nullptr;
    }

    for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
    {
        if (Spec.Ability != nullptr && Spec.Ability->GetClass() == UVelrathHeavyAttackAbility::StaticClass())
        {
            return Cast<UVelrathHeavyAttackAbility>(Spec.GetPrimaryInstance());
        }
    }
    return nullptr;
}
}

NETWORK_TEST_CLASS(FVelrathHeavyAttackNetworkTest, "VELRATH.Combat.HeavyAttack.Network.Authority")
{
    FPIENetworkComponent<FVelrathHeavyAttackNetworkState> Network{
        TestRunner,
        TestCommandBuilder,
        bInitializing};
    int32 TargetPlayerId = INDEX_NONE;
    int32 DamageVictimId = INDEX_NONE;
    uint64 ServerActionInstanceId = 0;
    uint64 ServerStartTick = 0;
    float InitialStamina = 0.0f;
    FVector ServerEndLocation = FVector::ZeroVector;
    FVector FloorOrigin = FVector::ZeroVector;

    BEFORE_EACH()
    {
        FNetworkComponentBuilder<FVelrathHeavyAttackNetworkState>()
            .WithClients(2)
            .AsListenServer()
            .WithGameInstanceClass(UGameInstance::StaticClass())
            .WithGameMode(AVelrathGameMode::StaticClass())
            .Build(Network);
    }

    TEST_METHOD(OwnerAttacksApplyAndReplicateExactDamage)
    {
        Network.UntilServer(TEXT("Resolve two possessed combat pawns"),
            [this](FVelrathHeavyAttackNetworkState& State)
            {
                if (State.ClientConnections.Num()!=2) return false;
                APlayerController* PC = State.ClientConnections[0]->PlayerController;
                APlayerController* OtherPC = State.ClientConnections[1]->PlayerController;
                auto* Attacker = PC ? Cast<AVelrathCharacter>(PC->GetPawn()) : nullptr;
                auto* Victim = OtherPC ? Cast<AVelrathCharacter>(OtherPC->GetPawn()) : nullptr;
                if (!Attacker || !Victim || !Attacker->AreStartupAbilitiesGranted() || !Victim->AreDefaultAttributesInitialized()) return false;
                State.TargetCharacter = Attacker;
                TargetPlayerId = Attacker->GetPlayerState()->GetPlayerId();
                DamageVictimId = Victim->GetPlayerState()->GetPlayerId();
                Attacker->GetCharacterMovement()->DisableMovement();
                Victim->GetCharacterMovement()->DisableMovement();
                Attacker->TeleportTo(FVector(10000,0,500),FRotator::ZeroRotator,false,true);
                Victim->TeleportTo(FVector(10150,0,500),FRotator::ZeroRotator,false,true);
                return true;
            })
        .UntilClients(TEXT("Wait for combat placement and owner grants"),
            [this](FVelrathHeavyAttackNetworkState& State)
            {
                State.TargetCharacter = FindHeavyCharacterForPlayerId(*State.World,TargetPlayerId);
                auto* Victim = FindHeavyCharacterForPlayerId(*State.World,DamageVictimId);
                if (!State.TargetCharacter || !Victim) return false;
                State.TargetCharacter->GetCharacterMovement()->DisableMovement();
                Victim->GetCharacterMovement()->DisableMovement();
                State.TargetCharacter->SetActorLocation(FVector(10000,0,500));
                Victim->SetActorLocation(FVector(10150,0,500));
                return State.ClientIndex!=0 || GetHeavyInstance(*State.TargetCharacter);
            })
        .ThenClient(TEXT("Owner activates production Heavy"),0,
            [this](FVelrathHeavyAttackNetworkState& State)
            { ASSERT_THAT(IsTrue(State.TargetCharacter->GetAbilitySystemComponent()->TryActivateAbilityByClass(UVelrathHeavyAttackAbility::StaticClass()))); })
        .UntilServer(TEXT("Server confirms Heavy damage through sealed pipeline"),
            [this](FVelrathHeavyAttackNetworkState& State)
            { return FindHeavyCharacterForPlayerId(*State.World,DamageVictimId)->GetVelrathAttributeSet()->GetHealth()==820.f; })
        .UntilClients(TEXT("Owner and remote receive exact Heavy health"),
            [this](FVelrathHeavyAttackNetworkState& State)
            { return FindHeavyCharacterForPlayerId(*State.World,DamageVictimId)->GetVelrathAttributeSet()->GetHealth()==820.f; })
        .UntilClients(TEXT("Wait for Heavy completion"),
            [](FVelrathHeavyAttackNetworkState& State)
            { return State.TargetCharacter->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Locomotion); })
        .ThenClient(TEXT("Owner activates production Light"),0,
            [this](FVelrathHeavyAttackNetworkState& State)
            { ASSERT_THAT(IsTrue(State.TargetCharacter->GetAbilitySystemComponent()->TryActivateAbilityByClass(UVelrathLightAttackAbility::StaticClass()))); })
        .UntilServer(TEXT("Server applies independent Light damage"),
            [this](FVelrathHeavyAttackNetworkState& State)
            { return FindHeavyCharacterForPlayerId(*State.World,DamageVictimId)->GetVelrathAttributeSet()->GetHealth()==705.f; })
        .UntilClients(TEXT("Both clients receive exact cumulative health"),
            [this](FVelrathHeavyAttackNetworkState& State)
            { return FindHeavyCharacterForPlayerId(*State.World,DamageVictimId)->GetVelrathAttributeSet()->GetHealth()==705.f; });
    }

    TEST_METHOD(OwningInputActivatesOneAuthoritativeHeavyAttack)
    {
        Network
            .UntilServer(TEXT("Wait for production Heavy Attack grant"),
                [this](FVelrathHeavyAttackNetworkState& State)
                {
                    if (State.ClientConnections.Num() != 2 ||
                        State.ClientConnections[HeavyOwningClientIndex] == nullptr)
                    {
                        return false;
                    }
                    const APlayerController* Controller =
                        State.ClientConnections[HeavyOwningClientIndex]->PlayerController;
                    State.TargetCharacter = Controller != nullptr
                        ? Cast<AVelrathCharacter>(Controller->GetPawn())
                        : nullptr;
                    if (State.TargetCharacter == nullptr || State.TargetCharacter->GetPlayerState() == nullptr ||
                        GetHeavyInstance(*State.TargetCharacter) == nullptr)
                    {
                        return false;
                    }
                    TargetPlayerId = State.TargetCharacter->GetPlayerState()->GetPlayerId();
                    InitialStamina = State.TargetCharacter->GetVelrathAttributeSet()->GetStamina();
                    return TargetPlayerId != INDEX_NONE;
                })
            .ThenServer(TEXT("Create attack movement floor"), [this](FVelrathHeavyAttackNetworkState& State)
                {
                    FloorOrigin = State.TargetCharacter->GetActorLocation();
                    SpawnHeavyAttackTestFloor(*State.World, FloorOrigin);
                })
            .ThenClients(TEXT("Create client attack movement floors"), [this](FVelrathHeavyAttackNetworkState& State)
                { SpawnHeavyAttackTestFloor(*State.World, FloorOrigin); })
            .UntilClients(TEXT("Resolve startup ability on owner and pawn on remote"),
                [this](FVelrathHeavyAttackNetworkState& State)
                {
                    State.TargetCharacter = FindHeavyCharacterForPlayerId(*State.World, TargetPlayerId);
                    if (State.TargetCharacter == nullptr)
                    {
                        return false;
                    }
                    return State.ClientIndex != HeavyOwningClientIndex ||
                        (GetHeavyInstance(*State.TargetCharacter) != nullptr &&
                            GetHeavyInputSubsystem(*State.TargetCharacter) != nullptr &&
                            FindHeavyStartedBinding(*State.TargetCharacter) != nullptr);
                })
            .ThenClient(TEXT("Hold Sprint intent before attacking"), HeavyOwningClientIndex,
                [this](FVelrathHeavyAttackNetworkState& State)
                {
                    UEnhancedInputLocalPlayerSubsystem* InputSubsystem =
                        GetHeavyInputSubsystem(*State.TargetCharacter);
                    ASSERT_THAT(IsNotNull(InputSubsystem,
                        TEXT("Owning client must have Enhanced Input.")));
                    InputSubsystem->InjectInputForAction(
                        State.TargetCharacter->GetMoveAction(),
                        FInputActionValue(FVector2D(0.0f, 1.0f)), {}, {});
                    State.TargetCharacter->GetVelrathCharacterMovement()->SetWantsToSprint(true);
                })
            .UntilServer(TEXT("Wait for Sprint intent through CharacterMovement"),
                [](FVelrathHeavyAttackNetworkState& State)
                {
                    return State.TargetCharacter->GetVelrathCharacterMovement()->WantsToSprint();
                })
            .ThenClient(TEXT("Press IA_HeavyAttack after Sprint is authoritative"),
                HeavyOwningClientIndex,
                [this](FVelrathHeavyAttackNetworkState& State)
                {
                    ASSERT_THAT(IsTrue(ExecuteHeavyStartedBinding(*State.TargetCharacter),
                        TEXT("IA_HeavyAttack Started binding must execute on the owner.")));
                })
            .UntilServer(TEXT("Wait for authoritative Heavy Attack acceptance"),
                [this](FVelrathHeavyAttackNetworkState& State)
                {
                    const UAbilitySystemComponent* AbilitySystem =
                        State.TargetCharacter->GetAbilitySystemComponent();
                    const UVelrathHeavyAttackAbility* Heavy = GetHeavyInstance(*State.TargetCharacter);
                    return Heavy != nullptr && Heavy->IsActive() && Heavy->IsCombatTimingActive() &&
                        Heavy->GetActionInstanceId() != 0 &&
                        AbilitySystem->HasMatchingGameplayTag(
                            VelrathGameplayTags::State_Combat_HeavyAttack);
                })
            .ThenServer(TEXT("Validate authoritative timing, state, cost, and speed"),
                [this](FVelrathHeavyAttackNetworkState& State)
                {
                    const UVelrathHeavyAttackAbility* Heavy = GetHeavyInstance(*State.TargetCharacter);
                    int32 LightCount = 0;
                    int32 HeavyCount = 0;
                    for (const FGameplayAbilitySpec& Spec : State.TargetCharacter->GetAbilitySystemComponent()->GetActivatableAbilities())
                    {
                        LightCount += Spec.Ability->GetClass() == UVelrathLightAttackAbility::StaticClass();
                        HeavyCount += Spec.Ability->GetClass() == UVelrathHeavyAttackAbility::StaticClass();
                    }
                    ASSERT_THAT(AreEqual(1, LightCount));
                    ASSERT_THAT(AreEqual(1, HeavyCount));
                    ServerActionInstanceId = Heavy->GetActionInstanceId();
                    ServerStartTick = Heavy->GetStartTick();
                    ASSERT_THAT(IsTrue(State.World->GetNetMode() == NM_ListenServer,
                        TEXT("Heavy Attack CQTest must use a listen server.")));
                    ASSERT_THAT(IsTrue(ServerActionInstanceId != 0,
                        TEXT("The server must allocate a non-zero ActionInstanceId.")));
                    auto* RegistrationAbility = const_cast<UVelrathHeavyAttackAbility*>(Heavy);
                    FActorSpawnParameters GeometrySpawn;
                    GeometrySpawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                    auto* Witness = State.World->SpawnActor<AVelrathCharacter>(
                        State.TargetCharacter->GetActorLocation() + State.TargetCharacter->GetActorForwardVector() * 150.0,
                        FRotator::ZeroRotator, GeometrySpawn);
                    const float WitnessHealth = Witness->GetVelrathAttributeSet()->GetHealth();
                    auto* QueryClock = State.World->GetSubsystem<UVelrathCombatClockSubsystem>();
                    TArray<FVelrathCombatHitResult> OrderedHits;
                    TArray<int32> DamageValues;
                    const auto BatchHandle = QueryClock->OnBatchSealed().AddLambda([&](const FVelrathCombatHitBatch& Batch)
                    {
                        const auto DamageBatch = QueryClock->GetLastDamageBatch();
                        for (const auto& Result : DamageBatch->Results)
                            if (Batch.Hits[Result.HitIndex].ActionInstanceId == ServerActionInstanceId &&
                                Batch.Hits[Result.HitIndex].Target.Actor.Get() == Witness) DamageValues.Add(Result.Damage);
                        for (const auto& Hit : Batch.Hits)
                            if (Hit.ActionInstanceId == ServerActionInstanceId && Hit.Target.Actor.Get() == Witness) OrderedHits.Add(Hit);
                    });
                    while (Heavy->GetLocalTick() < 23) QueryClock->Tick(1.0f / 60.0f);
                    QueryClock->OnBatchSealed().Remove(BatchHandle);
                    ASSERT_THAT(AreEqual(1, OrderedHits.Num()));
                    ASSERT_THAT(AreEqual(1, DamageValues.Num()));
                    ASSERT_THAT(AreEqual(180, DamageValues[0]));
                    ASSERT_THAT(AreEqual(QueryClock->GetCombatActorId(State.TargetCharacter), OrderedHits[0].AttackerCombatId));
                    ASSERT_THAT(AreEqual(QueryClock->GetCombatActorId(Witness), OrderedHits[0].TargetCombatId));
                    ASSERT_THAT(AreEqual(ServerStartTick + 22, OrderedHits[0].CombatTick));
                    ASSERT_THAT(AreEqual(ServerActionInstanceId, OrderedHits[0].ActionInstanceId));
                    ASSERT_THAT(IsTrue(OrderedHits[0].AttackType == VelrathGameplayTags::State_Combat_HeavyAttack));
                    ASSERT_THAT(IsTrue(Heavy->GetHitQueryCount() >= 2));
                    ASSERT_THAT(AreEqual(EVelrathHitRegistrationResult::Duplicate,
                        RegistrationAbility->TryRegisterHitTarget(ServerActionInstanceId, Witness)));
                    ASSERT_THAT(IsNear(WitnessHealth, Witness->GetVelrathAttributeSet()->GetHealth(), UE_SMALL_NUMBER));
                    auto* HitTarget = State.World->SpawnActor<AActor>();
                    ASSERT_THAT(AreEqual(EVelrathHitRegistrationResult::Accepted,
                        RegistrationAbility->TryRegisterHitTarget(ServerActionInstanceId, HitTarget)));
                    ASSERT_THAT(AreEqual(EVelrathHitRegistrationResult::Duplicate,
                        RegistrationAbility->TryRegisterHitTarget(ServerActionInstanceId, HitTarget)));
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
                        TEXT("Heavy Attack must spend zero Stamina.")));
                    State.TargetCharacter->ForceNetUpdate();
                })
            .ThenClients(TEXT("Client copies cannot register authoritative hits"),
                [this](FVelrathHeavyAttackNetworkState& State)
                {
                    ASSERT_THAT(IsFalse(State.TargetCharacter->HasAuthority()));
                    auto* ClientClock = State.World->GetSubsystem<UVelrathCombatClockSubsystem>();
                    ASSERT_THAT(AreEqual(uint64(0), ClientClock->RegisterCombatActor(State.TargetCharacter)));
                    ClientClock->DispatchCombatTickForTest(ServerStartTick + 22);
                    ClientClock->Tick(1.0f);
                    ASSERT_THAT(IsFalse(ClientClock->GetLastSealedBatch().IsValid()));
                    ASSERT_THAT(IsFalse(ClientClock->GetLastDamageBatch().IsValid()));
                    auto* Instance = const_cast<UVelrathHeavyAttackAbility*>(GetHeavyInstance(*State.TargetCharacter));
                    // Remote clients have no private GAS spec; a local unactivated instance
                    // must also fail closed. Owner uses its actual replicated ability instance.
                    if (Instance == nullptr) Instance = NewObject<UVelrathHeavyAttackAbility>(State.TargetCharacter);
                    auto* LocalTarget = State.World->SpawnActor<AActor>();
                    ASSERT_THAT(AreEqual(EVelrathHitRegistrationResult::Rejected,
                        Instance->TryRegisterHitTarget(ServerActionInstanceId, LocalTarget)));
                    ASSERT_THAT(AreEqual(0, Instance->GetRegisteredHitTargetCount()));
                })
            .ThenClient(TEXT("Press Heavy Attack again while active"), HeavyOwningClientIndex,
                [](FVelrathHeavyAttackNetworkState& State)
                {
                    ExecuteHeavyStartedBinding(*State.TargetCharacter);
                })
            .UntilClients(TEXT("Observe authoritative Heavy Attack on owner and remote"),
                [](FVelrathHeavyAttackNetworkState& State)
                {
                    return State.TargetCharacter->GetAbilitySystemComponent()->HasMatchingGameplayTag(
                        VelrathGameplayTags::State_Combat_HeavyAttack);
                })
            .ThenServer(TEXT("Duplicate input did not create a second action"),
                [this](FVelrathHeavyAttackNetworkState& State)
                {
                    const UVelrathHeavyAttackAbility* Heavy = GetHeavyInstance(*State.TargetCharacter);
                    ASSERT_THAT(IsTrue(Heavy != nullptr && Heavy->IsActive(),
                        TEXT("The original Heavy Attack remains active.")));
                    ASSERT_THAT(AreEqual(ServerActionInstanceId, Heavy->GetActionInstanceId(),
                        TEXT("Repeated activation must retain the original action instance.")));
                    ASSERT_THAT(AreEqual(ServerStartTick, Heavy->GetStartTick(),
                        TEXT("Repeated activation must not replace StartTick.")));
                })
            .UntilServer(TEXT("Wait for tick 60 completion"),
                [](FVelrathHeavyAttackNetworkState& State)
                {
                    const UAbilitySystemComponent* AbilitySystem =
                        State.TargetCharacter->GetAbilitySystemComponent();
                    return !AbilitySystem->HasMatchingGameplayTag(
                            VelrathGameplayTags::State_Combat_HeavyAttack) &&
                        AbilitySystem->HasMatchingGameplayTag(
                            VelrathGameplayTags::State_Combat_Locomotion);
                })
            .ThenServer(TEXT("Validate completion restores movement"),
                [this](FVelrathHeavyAttackNetworkState& State)
                {
                    const UVelrathHeavyAttackAbility* Heavy = GetHeavyInstance(*State.TargetCharacter);
                    ASSERT_THAT(IsTrue(Heavy != nullptr && !Heavy->IsActive(),
                        TEXT("Heavy Attack must end at TotalTicks.")));
                    ASSERT_THAT(AreEqual(EVelrathCombatActionEndReason::Completed,
                        Heavy->GetLastEndReason(), TEXT("Tick 60 must be natural completion.")));
                    ASSERT_THAT(IsNear(660.0f,
                        State.TargetCharacter->GetCharacterMovement()->GetMaxSpeed(),
                        UE_SMALL_NUMBER,
                        TEXT("Held Sprint speed must resume after completion.")));
                    ASSERT_THAT(IsNear(InitialStamina,
                        State.TargetCharacter->GetVelrathAttributeSet()->GetStamina(),
                        UE_SMALL_NUMBER,
                        TEXT("Stamina must remain unchanged after completion.")));
                    ServerEndLocation = State.TargetCharacter->GetActorLocation();
                    State.TargetCharacter->ForceNetUpdate();
                })
            .UntilClients(TEXT("Owner and remote observe Locomotion cleanup and position convergence"),
                [this](FVelrathHeavyAttackNetworkState& State)
                {
                    const UAbilitySystemComponent* AbilitySystem =
                        State.TargetCharacter->GetAbilitySystemComponent();
                    return FVector::Dist(State.TargetCharacter->GetActorLocation(), ServerEndLocation) < 15.0f &&
                        !AbilitySystem->HasMatchingGameplayTag(
                            VelrathGameplayTags::State_Combat_HeavyAttack) &&
                        AbilitySystem->HasMatchingGameplayTag(
                            VelrathGameplayTags::State_Combat_Locomotion);
                })
            .ThenClient(TEXT("Release held movement input"), HeavyOwningClientIndex,
                [](FVelrathHeavyAttackNetworkState& State)
                {
                    UEnhancedInputLocalPlayerSubsystem* InputSubsystem =
                        GetHeavyInputSubsystem(*State.TargetCharacter);
                    InputSubsystem->InjectInputForAction(
                        State.TargetCharacter->GetMoveAction(), FInputActionValue(FVector2D::ZeroVector), {}, {});
                    State.TargetCharacter->GetVelrathCharacterMovement()->SetWantsToSprint(false);
                    InputSubsystem->InjectInputForAction(
                        State.TargetCharacter->GetHeavyAttackAction(), FInputActionValue(false), {}, {});
                });
    }

    TEST_METHOD(ProductionLifecycleAndCancelGates)
    {
        Network.UntilServer(TEXT("Wait for production startup grants"),
            [](FVelrathHeavyAttackNetworkState& State)
            {
                for (TActorIterator<AVelrathCharacter> It(State.World); It; ++It)
                {
                    if (GetHeavyInstance(**It) != nullptr)
                    {
                        State.TargetCharacter = *It;
                        return true;
                    }
                }
                return false;
            })
        .ThenServer(TEXT("Exercise production GAS with exact combat steps"),
            [this](FVelrathHeavyAttackNetworkState& State)
            {
                auto* ASC = State.TargetCharacter->GetAbilitySystemComponent();
                auto* Clock = State.World->GetSubsystem<UVelrathCombatClockSubsystem>();
                auto HeavyHandle = ASC->FindAbilitySpecFromClass(UVelrathHeavyAttackAbility::StaticClass())->Handle;
                auto LightHandle = ASC->FindAbilitySpecFromClass(UVelrathLightAttackAbility::StaticClass())->Handle;
                const auto DodgeHandle = ASC->GiveAbility(FGameplayAbilitySpec(UVelrathDodgeStateTestAbility::StaticClass(), 1));
                const auto BlockHandle = ASC->GiveAbility(FGameplayAbilitySpec(UVelrathBlockStateTestAbility::StaticClass(), 1));
                FActorSpawnParameters Spawn;
                Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                auto* GeometryTarget = State.World->SpawnActor<AVelrathCharacter>(
                    State.TargetCharacter->GetActorLocation() + State.TargetCharacter->GetActorForwardVector() * 150.0,
                    FRotator::ZeroRotator, Spawn);
                const float HealthBefore = GeometryTarget->GetVelrathAttributeSet()->GetHealth();
                const float StaminaBefore = GeometryTarget->GetVelrathAttributeSet()->GetStamina();
                uint64 LastId = 0;
                for (int32 Scenario = 0; Scenario < 6; ++Scenario)
                {
                    ASSERT_THAT(IsTrue(ASC->TryActivateAbility(HeavyHandle)));
                    auto* Heavy = Cast<UVelrathHeavyAttackAbility>(ASC->FindAbilitySpecFromHandle(HeavyHandle)->GetPrimaryInstance());
                    ASSERT_THAT(IsTrue(Heavy->GetActionInstanceId() > LastId));
                    LastId = Heavy->GetActionInstanceId();
                    ASSERT_THAT(AreEqual(Clock->GetCurrentTick(), Heavy->GetStartTick()));
                    ASSERT_THAT(IsFalse(ASC->TryActivateAbility(HeavyHandle)));
                    ASSERT_THAT(IsFalse(ASC->TryActivateAbility(LightHandle)));
                    ASSERT_THAT(IsFalse(Heavy->TryActivateCancelTransition(LightHandle)));
                    for (int32 Tick = 1; Tick <= 60; ++Tick)
                    {
                        Clock->Tick(1.0f / 60.0f);
                        if (Scenario == 0)
                        {
                            ASSERT_THAT(AreEqual(FMath::Clamp(Tick - 21, 0, 9), Heavy->GetHitQueryCount()));
                            if (Tick >= 22 && Tick <= 30)
                            {
                                ASSERT_THAT(IsTrue(Heavy->GetRegisteredHitTargetCount() >= 1));
                                ASSERT_THAT(AreEqual(EVelrathHitRegistrationResult::Duplicate,
                                    Heavy->TryRegisterHitTarget(Heavy->GetActionInstanceId(), GeometryTarget)));
                            }
                            ASSERT_THAT(IsNear(HealthBefore, GeometryTarget->GetVelrathAttributeSet()->GetHealth(), UE_SMALL_NUMBER));
                            ASSERT_THAT(IsNear(StaminaBefore, GeometryTarget->GetVelrathAttributeSet()->GetStamina(), UE_SMALL_NUMBER));

                            const auto Expected = Tick < 22 ? EVelrathCombatActionPhase::Startup :
                                Tick < 31 ? EVelrathCombatActionPhase::Active :
                                Tick < 60 ? EVelrathCombatActionPhase::Recovery : EVelrathCombatActionPhase::End;
                            ASSERT_THAT(AreEqual(Expected, Heavy->GetCombatPhase()));
                            ASSERT_THAT(IsTrue(Heavy->IsCancelTransitionAllowed(VelrathGameplayTags::State_Combat_Dodge) == (Tick >= 50 && Tick < 60)));
                            ASSERT_THAT(IsTrue(Heavy->IsCancelTransitionAllowed(VelrathGameplayTags::State_Combat_Block) == (Tick >= 54 && Tick < 60)));
                        }
                        else if ((Scenario == 1 && Tick == 50) || (Scenario == 2 && Tick == 54))
                        {
                            const auto Target = Scenario == 1 ? DodgeHandle : BlockHandle;
                            ASSERT_THAT(IsTrue(Heavy->TryActivateCancelTransition(Target)));
                            ASSERT_THAT(IsFalse(Heavy->IsCombatTimingActive()));
                            ASSERT_THAT(AreEqual(EVelrathCombatActionEndReason::NormalCancel, Heavy->GetLastEndReason()));
                            ASC->CancelAbilityHandle(Target);
                            break;
                        }
                        else if (Scenario >= 3 && Tick == 10)
                        {
                            if (Scenario == 5)
                            {
                                ASSERT_THAT(IsTrue(State.TargetCharacter->EnterDeadState()));
                            }
                            else
                            {
                                const FGameplayTag Tag = Scenario == 3 ? VelrathGameplayTags::State_Control_Stagger : VelrathGameplayTags::State_Control_GuardBreak;
                                ASC->SetLooseGameplayTagCount(Tag, 1, EGameplayTagReplicationState::CountToOwner);
                                const FGameplayTagContainer Filter(Tag);
                                ASC->CancelAbilities(&Filter);
                                ASSERT_THAT(IsFalse(ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Locomotion)));
                                ASC->SetLooseGameplayTagCount(Tag, 0, EGameplayTagReplicationState::CountToOwner);
                            }
                            ASSERT_THAT(IsFalse(Heavy->IsCombatTimingActive()));
                            ASSERT_THAT(IsFalse(Heavy->IsActive()));
                            ASSERT_THAT(AreEqual(EVelrathCombatActionEndReason::Interrupted, Heavy->GetLastEndReason()));
                            break;
                        }
                    }
                    ASSERT_THAT(IsFalse(ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_HeavyAttack)));
                    if (Scenario == 0)
                    {
                        ASSERT_THAT(AreEqual(EVelrathCombatActionEndReason::Completed, Heavy->GetLastEndReason()));
                        ASSERT_THAT(IsTrue(ASC->TryActivateAbility(LightHandle)));
                        ASSERT_THAT(IsFalse(ASC->TryActivateAbility(HeavyHandle)));
                        ASC->CancelAbilityHandle(LightHandle);
                    }
                }
            });
    }
};

#endif
#endif

