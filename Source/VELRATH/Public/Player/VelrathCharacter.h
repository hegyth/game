#pragma once

#include "AbilitySystemInterface.h"
#include "Abilities/VelrathAbilitySet.h"
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameplayTagContainer.h"
#include "GameFramework/CharacterMovementReplication.h"
#include "VelrathCharacter.generated.h"

class UAbilitySystemComponent;
class UCapsuleComponent;
class UVelrathCombatQueryComponent;
class UCameraComponent;
class UInputAction;
class UInputComponent;
class UInputMappingContext;
class UEnhancedInputComponent;
class USpringArmComponent;
class UVelrathAttributeSet;
class UVelrathCharacterMovementComponent;
struct FInputActionValue;

UCLASS()
class VELRATH_API AVelrathCharacter : public ACharacter, public IAbilitySystemInterface
{
    GENERATED_BODY()

    uint32 CombatTransformRevision = 0;

public:
    AVelrathCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

#if WITH_DEV_AUTOMATION_TESTS
    virtual void ProcessEvent(UFunction* Function, void* Parameters) override;
    bool bHoldMovementResponsesForTest = false;
    bool bSelectReplayCorrectionForTest = false;
    bool bReleasedReplayCorrectionForTest = false;
    bool bManualResponseReleaseForTest = false;
    bool bEndPlayObservedForTest = false;
    int32 HeldMovementResponsesForTest = 0;
    void ReleaseMovementResponsesForTest();
    TArray<FCharacterMoveResponsePackedBits> MovementResponsesForTest;
#endif
    virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
    virtual bool TeleportTo(const FVector& DestLocation, const FRotator& DestRotation, bool bIsATest = false, bool bNoCheck = false) override;
    uint32 GetCombatTransformRevision() const { return CombatTransformRevision; }
    virtual void PawnClientRestart() override;
    virtual void PossessedBy(AController* NewController) override;
    virtual void UnPossessed() override;
    virtual void OnRep_PlayerState() override;
    virtual void Destroyed() override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

    const UVelrathAttributeSet* GetVelrathAttributeSet() const { return AttributeSet; }
    const UVelrathAbilitySet* GetStartupAbilitySet() const { return StartupAbilitySet; }
    bool AreDefaultAttributesInitialized() const { return bDefaultAttributesInitialized; }
    bool AreStartupAbilitiesGranted() const;
    int32 GetStartupAbilityHandleCount() const { return StartupAbilityHandles.Num(); }
    const TArray<FGameplayAbilitySpecHandle>& GetStartupAbilityHandles() const
    {
        return StartupAbilityHandles.GetAbilitySpecHandles();
    }
    bool GrantStartupAbilities();
    bool RemoveStartupAbilities();
    bool EnterDeadState();
    bool IsAbilitySystemRetired() const { return bAbilitySystemRetired; }
    UCapsuleComponent* GetCombatHurtbox() const { return CombatHurtbox; }
    UVelrathCombatQueryComponent* GetCombatQuery() const { return CombatQuery; }

#if WITH_EDITOR
    void SetStartupAbilitySet(UVelrathAbilitySet* InAbilitySet) { StartupAbilitySet = InAbilitySet; }
#endif

    USpringArmComponent* GetCameraBoom() const { return CameraBoom; }
    UCameraComponent* GetFollowCamera() const { return FollowCamera; }
    float GetInitialCameraPitch() const { return InitialCameraPitch; }

    float GetWalkSpeed() const { return WalkSpeed; }
    float GetSprintSpeed() const { return SprintSpeed; }
    float GetBackwardMovementMultiplier() const { return BackwardMovementMultiplier; }
    float GetAttackMovementMultiplier() const { return AttackMovementMultiplier; }
    float GetBlockMovementMultiplier() const { return BlockMovementMultiplier; }
    UVelrathCharacterMovementComponent* GetVelrathCharacterMovement() const;

    const UInputMappingContext* GetDefaultMappingContext() const { return DefaultMappingContext; }
    const UInputAction* GetMoveAction() const { return MoveAction; }
    const UInputAction* GetLookAction() const { return LookAction; }
    const UInputAction* GetSprintAction() const { return SprintAction; }
    const UInputAction* GetLightAttackAction() const { return LightAttackAction; }
    const UInputAction* GetHeavyAttackAction() const { return HeavyAttackAction; }
    const UInputAction* GetBlockAction() const { return BlockAction; }
    const UInputAction* GetParryAction() const { return ParryAction; }
    const UInputAction* GetDodgeAction() const { return DodgeAction; }
    const UInputAction* GetEchoAction() const { return EchoAction; }

private:
    UPROPERTY(VisibleAnywhere, Category="Combat")
    TObjectPtr<UCapsuleComponent> CombatHurtbox;
    UPROPERTY(VisibleAnywhere, Category="Combat")
    TObjectPtr<UVelrathCombatQueryComponent> CombatQuery;
    void ApplyDefaultMappingContext();
    void Move(const FInputActionValue& Value);
    void Look(const FInputActionValue& Value);
    void StartSprinting();
    void StopSprinting();
    void AbilityInputPressed(const FInputActionValue& Value, FGameplayTag InputTag);
    void AbilityInputReleased(const FInputActionValue& Value, FGameplayTag InputTag);
    void RouteAbilityInput(FGameplayTag InputTag, bool bPressed);
    void InitializeAbilityActorInfo();
    void InitializeDefaultAttributes();
    void RetireAbilitySystem();
    void BindCombatStateTags();
    void RefreshLocomotionState();
    void HandleOwnedGameplayTagChanged(FGameplayTag ChangedTag, int32 NewCount);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Abilities", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category = "Abilities", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UVelrathAttributeSet> AttributeSet;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Abilities|Startup", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UVelrathAbilitySet> StartupAbilitySet;

    UPROPERTY(Transient)
    bool bDefaultAttributesInitialized = false;

    UPROPERTY(Transient)
    bool bAuthoritativeAbilitySystemInitialized = false;

    UPROPERTY(Transient)
    bool bAbilitySystemRetired = false;

    FDelegateHandle CombatStateTagChangedHandle;

    UPROPERTY(Transient)
    FVelrathAbilitySetGrantedHandles StartupAbilityHandles;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<USpringArmComponent> CameraBoom;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UCameraComponent> FollowCamera;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UInputMappingContext> DefaultMappingContext;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UInputAction> MoveAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UInputAction> LookAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UInputAction> SprintAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|Combat", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UInputAction> LightAttackAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|Combat", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UInputAction> HeavyAttackAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|Combat", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UInputAction> BlockAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|Combat", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UInputAction> ParryAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|Combat", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UInputAction> DodgeAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input|Combat", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UInputAction> EchoAction;

    UPROPERTY(Transient)
    TWeakObjectPtr<UEnhancedInputComponent> BoundEnhancedInputComponent;

    // Starting framing hypothesis. Applied to the local PlayerController's ControlRotation after possession.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera|Configuration", meta = (AllowPrivateAccess = "true", ClampMin = "-89.0", ClampMax = "89.0", Units = "deg"))
    float InitialCameraPitch = -20.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement|Configuration", meta = (AllowPrivateAccess = "true", ClampMin = "0.0", Units = "cm/s"))
    float WalkSpeed = 520.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement|Configuration", meta = (AllowPrivateAccess = "true", ClampMin = "0.0", Units = "cm/s"))
    float SprintSpeed = 660.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement|Configuration", meta = (AllowPrivateAccess = "true", ClampMin = "0.0"))
    float BackwardMovementMultiplier = 0.85f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement|Configuration", meta = (AllowPrivateAccess = "true", ClampMin = "0.0"))
    float AttackMovementMultiplier = 0.45f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement|Configuration", meta = (AllowPrivateAccess = "true", ClampMin = "0.0"))
    float BlockMovementMultiplier = 0.60f;
};

