#include "Player/VelrathCharacter.h"
#include "Combat/VelrathCombatQueryComponent.h"
#include "Combat/VelrathCombatClockSubsystem.h"

#include "Player/VelrathCharacterMovementComponent.h"

#include "Abilities/VelrathAbilitySet.h"
#include "Abilities/VELRATHGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "ActiveGameplayEffectHandle.h"
#include "Attributes/VelrathAttributeSet.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "Serialization/BitReader.h"

DEFINE_LOG_CATEGORY_STATIC(LogVelrathCharacter, Log, All);

AVelrathCharacter::AVelrathCharacter(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer.SetDefaultSubobjectClass<UVelrathCharacterMovementComponent>(
          ACharacter::CharacterMovementComponentName))
{
    bReplicates = true;

    GetCapsuleComponent()->InitCapsuleSize(38.0f, 90.0f);

    CombatHurtbox = CreateDefaultSubobject<UCapsuleComponent>(TEXT("CombatHurtbox"));
    CombatHurtbox->SetupAttachment(RootComponent);
    CombatHurtbox->InitCapsuleSize(VelrathCombatGeometry::Radius, VelrathCombatGeometry::HalfHeight);
    CombatHurtbox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    CombatHurtbox->SetCollisionObjectType(ECC_Pawn);
    CombatHurtbox->SetCollisionResponseToAllChannels(ECR_Ignore);
    CombatHurtbox->SetGenerateOverlapEvents(false);
    CombatHurtbox->SetCanEverAffectNavigation(false);
    CombatQuery = CreateDefaultSubobject<UVelrathCombatQueryComponent>(TEXT("CombatQuery"));

    UCharacterMovementComponent* MovementComponent = GetCharacterMovement();
    MovementComponent->MaxWalkSpeed = WalkSpeed;
    MovementComponent->MaxAcceleration = 3000.0f;
    MovementComponent->BrakingDecelerationWalking = 3600.0f;
    MovementComponent->bOrientRotationToMovement = true;

    bUseControllerRotationPitch = false;
    bUseControllerRotationYaw = false;
    bUseControllerRotationRoll = false;

    CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
    CameraBoom->SetupAttachment(RootComponent);
    CameraBoom->TargetArmLength = 700.0f;
    CameraBoom->SocketOffset = FVector(0.0f, 0.0f, 100.0f);
    CameraBoom->bUsePawnControlRotation = true;
    CameraBoom->bDoCollisionTest = true;
    CameraBoom->bEnableCameraLag = false;

    FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
    FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
    FollowCamera->FieldOfView = 80.0f;
    FollowCamera->bUsePawnControlRotation = false;

    AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
    AbilitySystemComponent->SetIsReplicated(true);
    AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);

    // Keep the native subobject name stable so existing Character Blueprints retain their serialized reference.
    AttributeSet = CreateDefaultSubobject<UVelrathAttributeSet>(TEXT("AttributeSet"));
}

UAbilitySystemComponent* AVelrathCharacter::GetAbilitySystemComponent() const
{
    return AbilitySystemComponent;
}

UVelrathCharacterMovementComponent* AVelrathCharacter::GetVelrathCharacterMovement() const
{
    return CastChecked<UVelrathCharacterMovementComponent>(GetCharacterMovement());
}

void AVelrathCharacter::PawnClientRestart()
{
    Super::PawnClientRestart();

    ApplyDefaultMappingContext();

    APlayerController* PlayerController = Cast<APlayerController>(GetController());
    if (PlayerController != nullptr && PlayerController->IsLocalController())
    {
        FRotator ControlRotation = PlayerController->GetControlRotation();
        ControlRotation.Pitch = InitialCameraPitch;
        ControlRotation.Roll = 0.0f;
        PlayerController->SetControlRotation(ControlRotation);
    }
}

void AVelrathCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);

    UEnhancedInputComponent* EnhancedInputComponent = CastChecked<UEnhancedInputComponent>(PlayerInputComponent);
    if (BoundEnhancedInputComponent.Get() == EnhancedInputComponent)
    {
        return;
    }
    BoundEnhancedInputComponent = EnhancedInputComponent;

    EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ThisClass::Move);
    EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ThisClass::Look);
    EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Started, this, &ThisClass::StartSprinting);
    EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Completed, this, &ThisClass::StopSprinting);
    EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Canceled, this, &ThisClass::StopSprinting);

    const auto BindCombatAction = [this, EnhancedInputComponent](const UInputAction* Action, const FGameplayTag InputTag)
    {
        if (Action == nullptr)
        {
            return;
        }

        EnhancedInputComponent->BindAction(
            Action, ETriggerEvent::Started, this, &ThisClass::AbilityInputPressed, InputTag);
        EnhancedInputComponent->BindAction(
            Action, ETriggerEvent::Completed, this, &ThisClass::AbilityInputReleased, InputTag);
        EnhancedInputComponent->BindAction(
            Action, ETriggerEvent::Canceled, this, &ThisClass::AbilityInputReleased, InputTag);
    };

    BindCombatAction(LightAttackAction, VelrathGameplayTags::Input_Ability_Attack_Light);
    BindCombatAction(HeavyAttackAction, VelrathGameplayTags::Input_Ability_Attack_Heavy);
    BindCombatAction(BlockAction, VelrathGameplayTags::Input_Ability_Block);
    BindCombatAction(ParryAction, VelrathGameplayTags::Input_Ability_Parry);
    BindCombatAction(DodgeAction, VelrathGameplayTags::Input_Ability_Dodge);
    BindCombatAction(EchoAction, VelrathGameplayTags::Input_Ability_Echo_Cast);
}

void AVelrathCharacter::ApplyDefaultMappingContext()
{
    const APlayerController* PlayerController = Cast<APlayerController>(GetController());
    if (PlayerController == nullptr || !PlayerController->IsLocalController())
    {
        return;
    }

    const ULocalPlayer* LocalPlayer = PlayerController->GetLocalPlayer();
    UEnhancedInputLocalPlayerSubsystem* InputSubsystem =
        LocalPlayer != nullptr ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
    if (InputSubsystem != nullptr && DefaultMappingContext != nullptr &&
        !InputSubsystem->HasMappingContext(DefaultMappingContext))
    {
        InputSubsystem->AddMappingContext(DefaultMappingContext, 0);
    }
}

void AVelrathCharacter::Move(const FInputActionValue& Value)
{
    if (Controller == nullptr)
    {
        return;
    }

    const FVector2D MovementInput = Value.Get<FVector2D>();
    const FRotator YawRotation(0.0f, Controller->GetControlRotation().Yaw, 0.0f);
    const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
    const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

    AddMovementInput(ForwardDirection, MovementInput.Y);
    AddMovementInput(RightDirection, MovementInput.X);
}

void AVelrathCharacter::Look(const FInputActionValue& Value)
{
    const FVector2D LookInput = Value.Get<FVector2D>();
    AddControllerYawInput(LookInput.X);
    AddControllerPitchInput(LookInput.Y);
}

void AVelrathCharacter::StartSprinting()
{
    GetVelrathCharacterMovement()->SetWantsToSprint(true);
}

void AVelrathCharacter::StopSprinting()
{
    GetVelrathCharacterMovement()->SetWantsToSprint(false);
}

void AVelrathCharacter::AbilityInputPressed(const FInputActionValue& Value, const FGameplayTag InputTag)
{
    RouteAbilityInput(InputTag, true);
}

void AVelrathCharacter::AbilityInputReleased(const FInputActionValue& Value, const FGameplayTag InputTag)
{
    RouteAbilityInput(InputTag, false);
}

void AVelrathCharacter::RouteAbilityInput(const FGameplayTag InputTag, const bool bPressed)
{
    if (!IsLocallyControlled() || !InputTag.IsValid() || AbilitySystemComponent == nullptr ||
        !AbilitySystemComponent->AbilityActorInfo.IsValid())
    {
        return;
    }

    if (bPressed &&
        (AbilitySystemComponent->HasMatchingGameplayTag(VelrathGameplayTags::State_Life_Dead) ||
            AbilitySystemComponent->HasMatchingGameplayTag(VelrathGameplayTags::State_Life_Respawn)))
    {
        return;
    }

    FScopedAbilityListLock AbilityListLock(*AbilitySystemComponent);
    for (FGameplayAbilitySpec& AbilitySpec : AbilitySystemComponent->GetActivatableAbilities())
    {
        const UGameplayAbility* Ability = AbilitySpec.Ability;
        if (Ability == nullptr || !Ability->GetAssetTags().HasTagExact(InputTag))
        {
            continue;
        }

        if (bPressed)
        {
            AbilitySystemComponent->AbilitySpecInputPressed(AbilitySpec);
            if (!AbilitySpec.IsActive())
            {
                AbilitySystemComponent->TryActivateAbility(AbilitySpec.Handle);
            }
        }
        else
        {
            AbilitySystemComponent->AbilitySpecInputReleased(AbilitySpec);
            if (AbilitySpec.IsActive())
            {
                const auto* Instance = AbilitySpec.GetPrimaryInstance();
                const auto Key = Instance ? Instance->GetCurrentActivationInfo().GetActivationPredictionKey()
                    : FPredictionKey();
                AbilitySystemComponent->InvokeReplicatedEvent(
                    EAbilityGenericReplicatedEvent::InputReleased, AbilitySpec.Handle, Key);
            }
        }
    }
}

void AVelrathCharacter::PossessedBy(AController* NewController)
{
    Super::PossessedBy(NewController);
    // PossessedBy is the authoritative Pawn possession hook; clients use OnRep_PlayerState.
    bAuthoritativeAbilitySystemInitialized = true;
    InitializeAbilityActorInfo();
    InitializeDefaultAttributes();
    if (StartupAbilitySet != nullptr)
    {
        GrantStartupAbilities();
    }
}

void AVelrathCharacter::UnPossessed()
{
    StopSprinting();
    BoundEnhancedInputComponent.Reset();
    Super::UnPossessed();
}

void AVelrathCharacter::OnRep_PlayerState()
{
    Super::OnRep_PlayerState();
    InitializeAbilityActorInfo();
}

void AVelrathCharacter::BeginPlay()
{
    Super::BeginPlay();
    if (HasAuthority())
        if (auto* Clock = GetWorld()->GetSubsystem<UVelrathCombatClockSubsystem>()) Clock->RegisterCombatActor(this);
}

void AVelrathCharacter::Destroyed()
{
    RetireAbilitySystem();
    Super::Destroyed();
}

void AVelrathCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
#if WITH_DEV_AUTOMATION_TESTS
    bEndPlayObservedForTest = true;
    if (bManualResponseReleaseForTest)
        UE_LOG(LogTemp, Display, TEXT("LifecycleEndPlay Pawn=%s Role=%d Reason=%d Held=%d"), *GetPathName(), int32(GetLocalRole()), int32(EndPlayReason), MovementResponsesForTest.Num());
#endif
    RetireAbilitySystem();
    Super::EndPlay(EndPlayReason);
}

void AVelrathCharacter::InitializeAbilityActorInfo()
{
    AbilitySystemComponent->AddAttributeSetSubobject(AttributeSet.Get());
    AbilitySystemComponent->InitAbilityActorInfo(this, this);
    BindCombatStateTags();
    RefreshLocomotionState();
}

void AVelrathCharacter::BindCombatStateTags()
{
    if (CombatStateTagChangedHandle.IsValid())
    {
        return;
    }

    CombatStateTagChangedHandle = AbilitySystemComponent->RegisterGenericGameplayTagEvent().AddUObject(
        this,
        &ThisClass::HandleOwnedGameplayTagChanged);
}

void AVelrathCharacter::HandleOwnedGameplayTagChanged(const FGameplayTag ChangedTag, const int32 NewCount)
{
    RefreshLocomotionState();
}

void AVelrathCharacter::RefreshLocomotionState()
{
    if (AbilitySystemComponent == nullptr || !AbilitySystemComponent->AbilityActorInfo.IsValid())
    {
        return;
    }

    FGameplayTagContainer ActionStates;
    ActionStates.AddTag(VelrathGameplayTags::State_Combat_LightAttack);
    ActionStates.AddTag(VelrathGameplayTags::State_Combat_HeavyAttack);
    ActionStates.AddTag(VelrathGameplayTags::State_Combat_Block);
    ActionStates.AddTag(VelrathGameplayTags::State_Combat_Parry);
    ActionStates.AddTag(VelrathGameplayTags::State_Combat_Dodge);
    ActionStates.AddTag(VelrathGameplayTags::State_Combat_AbilityCast);
    ActionStates.AddTag(VelrathGameplayTags::State_Combat_EchoCast);
    const bool bHasActionState = AbilitySystemComponent->HasAnyMatchingGameplayTags(ActionStates);
    const bool bHasControlState =
        AbilitySystemComponent->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_Stagger) ||
        AbilitySystemComponent->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_GuardBreak);
    const bool bHasNonLivingState =
        AbilitySystemComponent->HasMatchingGameplayTag(VelrathGameplayTags::State_Life_Dead) ||
        AbilitySystemComponent->HasMatchingGameplayTag(VelrathGameplayTags::State_Life_Respawn);
    const int32 DesiredCount = bHasActionState || bHasControlState || bHasNonLivingState ? 0 : 1;
    const EGameplayTagReplicationState ReplicationState = HasAuthority()
        ? EGameplayTagReplicationState::CountToOwner
        : EGameplayTagReplicationState::None;

    if (AbilitySystemComponent->GetGameplayTagCount(VelrathGameplayTags::State_Combat_Locomotion) != DesiredCount)
    {
        AbilitySystemComponent->SetLooseGameplayTagCount(
            VelrathGameplayTags::State_Combat_Locomotion,
            DesiredCount,
            ReplicationState);
    }
}

bool AVelrathCharacter::EnterDeadState()
{
    if (!HasAuthority() || bAbilitySystemRetired || AbilitySystemComponent == nullptr ||
        !AbilitySystemComponent->AbilityActorInfo.IsValid())
    {
        return false;
    }

    if (!AbilitySystemComponent->HasMatchingGameplayTag(VelrathGameplayTags::State_Life_Dead))
    {
        AbilitySystemComponent->SetLooseGameplayTagCount(
            VelrathGameplayTags::State_Life_Dead,
            1,
            EGameplayTagReplicationState::CountToOwner);
    }
    else
    {
        return true;
    }
    AbilitySystemComponent->CancelAllAbilities();
    RefreshLocomotionState();
    return true;
}

bool AVelrathCharacter::AreStartupAbilitiesGranted() const
{
    return StartupAbilityHandles.IsGrantCompleteFor(AbilitySystemComponent, StartupAbilitySet);
}

bool AVelrathCharacter::GrantStartupAbilities()
{
    if (!HasAuthority())
    {
        return false;
    }

    if (AreStartupAbilitiesGranted())
    {
        return true;
    }

    if (AbilitySystemComponent == nullptr ||
        !AbilitySystemComponent->AbilityActorInfo.IsValid() ||
        AbilitySystemComponent->GetOwnerActor() != this ||
        AbilitySystemComponent->GetAvatarActor() != this)
    {
        UE_LOG(
            LogVelrathCharacter,
            Error,
            TEXT("Cannot grant startup abilities for %s: server Ability Actor Info is not ready."),
            *GetPathName());
        return false;
    }

    if (StartupAbilitySet == nullptr)
    {
        UE_LOG(
            LogVelrathCharacter,
            Error,
            TEXT("Cannot grant startup abilities for %s: startup ability configuration is missing."),
            *GetPathName());
        return false;
    }

    FText ValidationError;
    if (!StartupAbilitySet->ValidateInitialAttributesEffect(ValidationError) ||
        !StartupAbilitySet->ValidateGrantedAbilities(ValidationError))
    {
        UE_LOG(
            LogVelrathCharacter,
            Error,
            TEXT("Cannot grant startup abilities for %s from %s: %s"),
            *GetPathName(),
            *StartupAbilitySet->GetPathName(),
            *ValidationError.ToString());
        return false;
    }

    if (!StartupAbilitySet->GiveToAbilitySystem(
        *AbilitySystemComponent,
        StartupAbilityHandles,
        ValidationError))
    {
        UE_LOG(
            LogVelrathCharacter,
            Error,
            TEXT("Cannot grant startup abilities for %s from %s: %s"),
            *GetPathName(),
            *StartupAbilitySet->GetPathName(),
            *ValidationError.ToString());
        return false;
    }

    return true;
}

bool AVelrathCharacter::RemoveStartupAbilities()
{
    if (!HasAuthority() && !bAuthoritativeAbilitySystemInitialized)
    {
        return false;
    }

    const UVelrathAbilitySet* GrantingAbilitySet = StartupAbilityHandles.GetGrantingAbilitySet();
    if (GrantingAbilitySet == nullptr)
    {
        return !StartupAbilityHandles.HasGrantState();
    }

    FText RemovalError;
    if (!GrantingAbilitySet->TakeFromAbilitySystem(StartupAbilityHandles, RemovalError))
    {
        UE_LOG(
            LogVelrathCharacter,
            Error,
            TEXT("Cannot remove startup abilities for %s: %s"),
            *GetPathName(),
            *RemovalError.ToString());
        return false;
    }

    return true;
}

void AVelrathCharacter::RetireAbilitySystem()
{
    if (bAbilitySystemRetired || AbilitySystemComponent == nullptr)
    {
        return;
    }
    bAbilitySystemRetired = true;
    if (auto* Clock = GetWorld()->GetSubsystem<UVelrathCombatClockSubsystem>()) Clock->UnregisterCombatActor(this);

    if (CombatStateTagChangedHandle.IsValid())
    {
        AbilitySystemComponent->RegisterGenericGameplayTagEvent().Remove(CombatStateTagChangedHandle);
        CombatStateTagChangedHandle.Reset();
    }

    if (bAuthoritativeAbilitySystemInitialized)
    {
        AbilitySystemComponent->CancelAllAbilities();
        const TArray<FActiveGameplayEffectHandle> ActiveEffectHandles =
            AbilitySystemComponent->GetActiveEffects(FGameplayEffectQuery());
        for (const FActiveGameplayEffectHandle& ActiveEffectHandle : ActiveEffectHandles)
        {
            AbilitySystemComponent->RemoveActiveGameplayEffect(ActiveEffectHandle);
        }

        if (!RemoveStartupAbilities())
        {
            UE_LOG(
                LogVelrathCharacter,
                Error,
                TEXT("Failed to remove startup abilities while retiring %s."),
                *GetPathName());
        }
    }

    // These persistent loose tags belong to this Character lifetime. Do not
    // leave retired pawn state queryable after the ASC ActorInfo is cleared.
    AbilitySystemComponent->SetLooseGameplayTagCount(
        VelrathGameplayTags::State_Combat_Locomotion,
        0);
    AbilitySystemComponent->SetLooseGameplayTagCount(VelrathGameplayTags::State_Life_Dead, 0);
    AbilitySystemComponent->SetLooseGameplayTagCount(VelrathGameplayTags::State_Life_Respawn, 0);

    AbilitySystemComponent->ClearActorInfo();
}

void AVelrathCharacter::InitializeDefaultAttributes()
{
    if (!HasAuthority() || bDefaultAttributesInitialized)
    {
        return;
    }

    if (AbilitySystemComponent == nullptr || AttributeSet == nullptr ||
        !AbilitySystemComponent->AbilityActorInfo.IsValid() ||
        AbilitySystemComponent->GetOwnerActor() != this ||
        AbilitySystemComponent->GetAvatarActor() != this)
    {
        UE_LOG(
            LogVelrathCharacter,
            Error,
            TEXT("Cannot initialize attributes for %s: server Ability Actor Info is not ready."),
            *GetPathName());
        return;
    }

    if (StartupAbilitySet == nullptr)
    {
        UE_LOG(
            LogVelrathCharacter,
            Error,
            TEXT("Cannot initialize attributes for %s: StartupAbilitySet is not configured."),
            *GetPathName());
        return;
    }

    FText ValidationError;
    if (!StartupAbilitySet->ValidateInitialAttributesEffect(ValidationError))
    {
        UE_LOG(
            LogVelrathCharacter,
            Error,
            TEXT("Cannot initialize attributes for %s from %s: %s"),
            *GetPathName(),
            *StartupAbilitySet->GetPathName(),
            *ValidationError.ToString());
        return;
    }

    FGameplayEffectContextHandle EffectContext = AbilitySystemComponent->MakeEffectContext();
    EffectContext.AddSourceObject(StartupAbilitySet);
    const FGameplayEffectSpecHandle EffectSpec = AbilitySystemComponent->MakeOutgoingSpec(
        StartupAbilitySet->GetInitialAttributesEffect(),
        1.0f,
        EffectContext);
    if (!EffectSpec.IsValid())
    {
        UE_LOG(
            LogVelrathCharacter,
            Error,
            TEXT("Cannot initialize attributes for %s: failed to create a spec from %s."),
            *GetPathName(),
            *StartupAbilitySet->GetInitialAttributesEffect()->GetPathName());
        return;
    }

    const FActiveGameplayEffectHandle AppliedHandle =
        AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*EffectSpec.Data.Get());
    if (!AppliedHandle.WasSuccessfullyApplied())
    {
        UE_LOG(
            LogVelrathCharacter,
            Error,
            TEXT("Cannot initialize attributes for %s: %s was rejected by GAS."),
            *GetPathName(),
            *StartupAbilitySet->GetInitialAttributesEffect()->GetPathName());
        return;
    }

    bDefaultAttributesInitialized = true;
}



bool AVelrathCharacter::TeleportTo(const FVector& DestLocation, const FRotator& DestRotation, bool bIsATest, bool bNoCheck)
{
    const bool bMoved = Super::TeleportTo(DestLocation, DestRotation, bIsATest, bNoCheck);
    if (bMoved && !bIsATest) ++CombatTransformRevision;
    return bMoved;
}

#if WITH_DEV_AUTOMATION_TESTS
void AVelrathCharacter::ProcessEvent(UFunction* Function, void* Parameters)
{
    if (bHoldMovementResponsesForTest && Function->GetFName() == FName(TEXT("ClientMoveResponsePacked")))
    {
        // Single reflected RPC parameter; retain the received packed payload unchanged.
        MovementResponsesForTest.Add(*static_cast<FCharacterMoveResponsePackedBits*>(Parameters));
        ++HeldMovementResponsesForTest;
        FBitReader Reader(reinterpret_cast<uint8*>(MovementResponsesForTest.Last().DataBits.GetData()), MovementResponsesForTest.Last().DataBits.Num());
        uint8 Ack = 0;
        float Timestamp = 0;
        Reader.SerializeBits(&Ack, 1);
        Reader << Timestamp;
        GetVelrathCharacterMovement()->MoveProvenanceForTest.Add(FString::Printf(TEXT("Stage=HeldResponse Ack=%d Timestamp=%.6f"), Ack, Timestamp));
        return;
    }
    Super::ProcessEvent(Function, Parameters);
}

void AVelrathCharacter::ReleaseMovementResponsesForTest()
{
    if (bSelectReplayCorrectionForTest)
    {
        // Forward one genuine correction, keeping later ACKs gated until native replay.
        for (int32 Index = 0; Index < MovementResponsesForTest.Num(); ++Index)
        {
            auto& Bits = MovementResponsesForTest[Index];
            FBitReader Reader(reinterpret_cast<uint8*>(Bits.DataBits.GetData()), Bits.DataBits.Num());
            uint8 Ack = 0;
            float Timestamp = 0;
            Reader.SerializeBits(&Ack, 1);
            Reader << Timestamp;
            if (Reader.IsError() || Ack) continue;
            GetVelrathCharacterMovement()->MoveProvenanceForTest.Add(FString::Printf(TEXT("Stage=ReleaseCorrection Timestamp=%.6f Ended=%s"), Timestamp, *GetVelrathCharacterMovement()->GetLastEndedKnockbackForTest().ToString()));
            auto Response = Bits;
            MovementResponsesForTest.RemoveAt(Index);
            bReleasedReplayCorrectionForTest = true;
            Super::ProcessEvent(FindFunctionChecked(TEXT("ClientMoveResponsePacked")), &Response);
            return;
        }
        return;
    }
    bHoldMovementResponsesForTest = false;
    auto Responses = MoveTemp(MovementResponsesForTest);
    UFunction* Function = FindFunctionChecked(TEXT("ClientMoveResponsePacked"));
    for (auto& Response : Responses) Super::ProcessEvent(Function, &Response);
}
#endif
