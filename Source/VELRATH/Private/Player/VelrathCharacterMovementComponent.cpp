#include "Player/VelrathCharacterMovementComponent.h"

#include "Abilities/VELRATHGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "Player/VelrathCharacter.h"

class FSavedMove_Velrath final : public FSavedMove_Character
{
public:
    using Super = FSavedMove_Character;

    uint8 bSavedWantsToSprint : 1;
    uint8 bSavedAttackMovementActive : 1;

    virtual void Clear() override
    {
        Super::Clear();
        bSavedWantsToSprint = false;
        bSavedAttackMovementActive = false;
    }

    virtual uint8 GetCompressedFlags() const override
    {
        uint8 Result = Super::GetCompressedFlags();
        if (bSavedWantsToSprint)
        {
            Result |= FLAG_Custom_0;
        }
        return Result;
    }

    virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* Character, float MaxDelta) const override
    {
        const FSavedMove_Velrath* NewVelrathMove = static_cast<const FSavedMove_Velrath*>(NewMove.Get());
        if (bSavedWantsToSprint != NewVelrathMove->bSavedWantsToSprint ||
            bSavedAttackMovementActive != NewVelrathMove->bSavedAttackMovementActive)
        {
            return false;
        }

        return Super::CanCombineWith(NewMove, Character, MaxDelta);
    }

    virtual void SetMoveFor(
        ACharacter* Character,
        float InDeltaTime,
        const FVector& NewAcceleration,
        FNetworkPredictionData_Client_Character& ClientData) override
    {
        Super::SetMoveFor(Character, InDeltaTime, NewAcceleration, ClientData);

        UVelrathCharacterMovementComponent* MovementComponent =
            Cast<UVelrathCharacterMovementComponent>(Character->GetCharacterMovement());
        bSavedWantsToSprint = MovementComponent != nullptr && MovementComponent->WantsToSprint();
        bSavedAttackMovementActive =
            MovementComponent != nullptr && MovementComponent->IsCanonicalAttackMovementActive();
        if (MovementComponent != nullptr)
        {
            // Keep live autonomous prediction on the canonical replicated GAS
            // state while preserving the per-move snapshot for later replay.
            MovementComponent->SetSavedMoveAttackState(bSavedAttackMovementActive);
        }
    }

    virtual void PrepMoveFor(ACharacter* Character) override
    {
        Super::PrepMoveFor(Character);

        UVelrathCharacterMovementComponent* MovementComponent =
            Cast<UVelrathCharacterMovementComponent>(Character->GetCharacterMovement());
        if (MovementComponent != nullptr)
        {
            MovementComponent->SetWantsToSprint(bSavedWantsToSprint);
            MovementComponent->SetSavedMoveAttackState(bSavedAttackMovementActive);
        }
    }
};

namespace
{
class FNetworkPredictionData_Client_Velrath final : public FNetworkPredictionData_Client_Character
{
public:
    using Super = FNetworkPredictionData_Client_Character;

    explicit FNetworkPredictionData_Client_Velrath(const UCharacterMovementComponent& ClientMovement)
        : Super(ClientMovement)
    {
    }

    virtual FSavedMovePtr AllocateNewMove() override
    {
        return FSavedMovePtr(new FSavedMove_Velrath());
    }
};
}

UVelrathCharacterMovementComponent::UVelrathCharacterMovementComponent(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
    , bWantsToSprint(false)
    , bHasSavedMoveAttackState(false)
    , bSavedMoveAttackState(false)
{
}

void UVelrathCharacterMovementComponent::SetWantsToSprint(const bool bNewWantsToSprint)
{
    bWantsToSprint = bNewWantsToSprint;
}

float UVelrathCharacterMovementComponent::GetMaxSpeed() const
{
    const AVelrathCharacter* VelrathCharacter = CharacterOwner != nullptr
        ? Cast<AVelrathCharacter>(CharacterOwner)
        : Cast<AVelrathCharacter>(GetOwner());
    if (VelrathCharacter == nullptr)
    {
        return Super::GetMaxSpeed();
    }

    if (IsAttackMovementActive())
    {
        return CalculateAttackMaxSpeed(IsMovingBackwardForSpeed());
    }

    if (bWantsToSprint)
    {
        return VelrathCharacter->GetSprintSpeed();
    }

    return Super::GetMaxSpeed();
}

float UVelrathCharacterMovementComponent::CalculateAttackMaxSpeed(
    const bool bMovingBackward) const
{
    const AVelrathCharacter* VelrathCharacter = CharacterOwner != nullptr
        ? Cast<AVelrathCharacter>(CharacterOwner)
        : Cast<AVelrathCharacter>(GetOwner());
    if (VelrathCharacter == nullptr)
    {
        return Super::GetMaxSpeed();
    }

    const float DirectionalMultiplier = bMovingBackward
        ? VelrathCharacter->GetBackwardMovementMultiplier()
        : 1.0f;
    return VelrathCharacter->GetWalkSpeed() *
        VelrathCharacter->GetAttackMovementMultiplier() *
        DirectionalMultiplier;
}

bool UVelrathCharacterMovementComponent::IsAttackMovementActive() const
{
    const AVelrathCharacter* VelrathCharacter = CharacterOwner != nullptr
        ? Cast<AVelrathCharacter>(CharacterOwner)
        : Cast<AVelrathCharacter>(GetOwner());
    if (VelrathCharacter == nullptr)
    {
        return false;
    }

    // SavedMove state is used only by autonomous-proxy replay. Authority always
    // derives the modifier from the canonical GAS tag and never trusts a move flag.
    if (VelrathCharacter->GetLocalRole() == ROLE_AutonomousProxy && bHasSavedMoveAttackState)
    {
        return bSavedMoveAttackState;
    }

    return IsCanonicalAttackMovementActive();
}

bool UVelrathCharacterMovementComponent::IsCanonicalAttackMovementActive() const
{
    const AVelrathCharacter* VelrathCharacter = CharacterOwner != nullptr
        ? Cast<AVelrathCharacter>(CharacterOwner)
        : Cast<AVelrathCharacter>(GetOwner());
    const UAbilitySystemComponent* AbilitySystem = VelrathCharacter != nullptr
        ? VelrathCharacter->GetAbilitySystemComponent()
        : nullptr;
    return AbilitySystem != nullptr && AbilitySystem->HasMatchingGameplayTag(
        VelrathGameplayTags::State_Combat_LightAttack);
}

bool UVelrathCharacterMovementComponent::IsMovingBackwardForSpeed() const
{
    if (CharacterOwner == nullptr || Acceleration.IsNearlyZero())
    {
        return false;
    }

    const FVector PlanarAcceleration(Acceleration.X, Acceleration.Y, 0.0f);
    const FVector PlanarForward = CharacterOwner->GetActorForwardVector().GetSafeNormal2D();
    return FVector::DotProduct(PlanarAcceleration.GetSafeNormal(), PlanarForward) < 0.0f;
}

void UVelrathCharacterMovementComponent::SetSavedMoveAttackState(const bool bNewAttackState)
{
    bHasSavedMoveAttackState = true;
    bSavedMoveAttackState = bNewAttackState;
}

void UVelrathCharacterMovementComponent::UpdateFromCompressedFlags(const uint8 Flags)
{
    Super::UpdateFromCompressedFlags(Flags);
    bWantsToSprint = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
}

FNetworkPredictionData_Client* UVelrathCharacterMovementComponent::GetPredictionData_Client() const
{
    if (ClientPredictionData == nullptr)
    {
        UVelrathCharacterMovementComponent* MutableThis =
            const_cast<UVelrathCharacterMovementComponent*>(this);
        MutableThis->ClientPredictionData = new FNetworkPredictionData_Client_Velrath(*this);
    }

    return ClientPredictionData;
}
