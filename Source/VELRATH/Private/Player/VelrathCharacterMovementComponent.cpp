#include "Player/VelrathCharacterMovementComponent.h"

#include "Abilities/VELRATHGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "Net/UnrealNetwork.h"
#include "Player/VelrathKnockbackSource.h"
#include "Combat/VelrathCombatClockSubsystem.h"
#include "Player/VelrathCharacter.h"

class FSavedMove_Velrath final : public FSavedMove_Character
{
public:
    using Super = FSavedMove_Character;

    float SavedSlow = 1.f;
    bool bSavedBlockMovement = false;
    uint8 bSavedWantsToSprint : 1;
    uint8 bSavedAttackMovementActive : 1;

    virtual void Clear() override
    {
        Super::Clear();
        SavedSlow = 1.f;
        bSavedBlockMovement = false;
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
        if (SavedSlow != NewVelrathMove->SavedSlow || bSavedBlockMovement != NewVelrathMove->bSavedBlockMovement ||
            bSavedWantsToSprint != NewVelrathMove->bSavedWantsToSprint ||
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
        bForceNoCombine |= Character->GetCharacterMovement()->HasRootMotionSources();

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
            bSavedBlockMovement = MovementComponent->IsCanonicalBlockMovementActive();
            SavedSlow = MovementComponent->GetSlowMultiplier();
            MovementComponent->SavedSlowMultiplier = SavedSlow;
            MovementComponent->bHasSavedSlowState = true;
            MovementComponent->bHasSavedBlockState = true;
            MovementComponent->bSavedBlockState = bSavedBlockMovement;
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
            MovementComponent->SavedSlowMultiplier = SavedSlow;
            MovementComponent->bHasSavedSlowState = true;
            MovementComponent->bHasSavedBlockState = true;
            MovementComponent->bSavedBlockState = bSavedBlockMovement;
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
    SetIsReplicatedByDefault(true);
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

    const float Slow = VelrathCharacter->GetLocalRole() == ROLE_AutonomousProxy && bHasSavedSlowState ? SavedSlowMultiplier : SlowMultiplier;
    if (IsBlockMovementActive()) return CalculateBlockMaxSpeed(IsMovingBackwardForSpeed()) * Slow;

    if (IsAttackMovementActive())
    {
        return CalculateAttackMaxSpeed(IsMovingBackwardForSpeed()) * Slow;
    }

    if (bWantsToSprint)
    {
        return VelrathCharacter->GetSprintSpeed() * Slow;
    }

    return Super::GetMaxSpeed() * Slow;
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
    return AbilitySystem != nullptr &&
        (AbilitySystem->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_LightAttack) ||
         AbilitySystem->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_HeavyAttack));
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

bool UVelrathCharacterMovementComponent::IsCanonicalBlockMovementActive() const
{
    const auto* Character = Cast<AVelrathCharacter>(GetOwner());
    const auto* ASC = Character ? Character->GetAbilitySystemComponent() : nullptr;
    return ASC && ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Block);
}
bool UVelrathCharacterMovementComponent::IsBlockMovementActive() const
{
    return CharacterOwner && CharacterOwner->GetLocalRole() == ROLE_AutonomousProxy && bHasSavedBlockState
        ? bSavedBlockState : IsCanonicalBlockMovementActive();
}
float UVelrathCharacterMovementComponent::CalculateBlockMaxSpeed(bool bMovingBackward) const
{
    const auto* Character = Cast<AVelrathCharacter>(GetOwner());
    return Character ? Character->GetWalkSpeed() * Character->GetBlockMovementMultiplier() *
        (bMovingBackward ? Character->GetBackwardMovementMultiplier() : 1.f) : Super::GetMaxSpeed();
}

void UVelrathCharacterMovementComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UVelrathCharacterMovementComponent, SlowMultiplier);
}

void UVelrathCharacterMovementComponent::SetAuthoritativeSlowMultiplier(float Multiplier)
{
    if (GetOwner() && GetOwner()->HasAuthority() && FMath::IsFinite(Multiplier) && Multiplier > 0.f && Multiplier <= 1.f)
        SlowMultiplier = Multiplier;
}


bool UVelrathCharacterMovementComponent::StartAuthoritativeKnockback(const FVector& Direction)
{
    if (!GetOwner() || !GetOwner()->HasAuthority() || IsKnockbackActive() || Direction.ContainsNaN() ||
        Direction.SizeSquared2D() <= UE_SMALL_NUMBER) return false;
    auto Source = MakeShared<FVelrathKnockbackSource>();
    Source->ApplicationId = FGuid::NewGuid();
    Source->InstanceName = TEXT("VelrathKnockback");
    Source->Priority = 1000;
    Source->AccumulateMode = ERootMotionAccumulateMode::Override;
    Source->Settings.SetFlag(ERootMotionSourceSettingsFlags::IgnoreZAccumulate);
    Source->Force = Direction.GetSafeNormal2D() * 750.f;
    // Logical clock owns expiry; movement never replays missed combat steps.
    Source->Duration = -1.f;
    ApplyRootMotionSource(Source);
    ClientConfirmKnockback(Source->ApplicationId, Source->Force);
    return IsKnockbackActive();
}

void UVelrathCharacterMovementComponent::StopAuthoritativeKnockback()
{
    if (!IsKnockbackActive()) return;
    const auto Source = GetKnockbackSource();
    if (GetOwner()->HasAuthority()) ClientEndKnockback(Source->ApplicationId);
    RemoveRootMotionSourceByID(Source->LocalID);
    Velocity.X = Velocity.Y = 0;
}

bool UVelrathCharacterMovementComponent::MoveUpdatedComponentImpl(const FVector& Delta,
    const FQuat& Rotation, bool bSweep, FHitResult* OutHit, ETeleportType Teleport)
{
    if (!IsKnockbackActive()) return Super::MoveUpdatedComponentImpl(Delta, Rotation, bSweep, OutHit, Teleport);
    const auto Source = GetKnockbackSource();
    FVector Limited = Delta;
    const double Distance = Delta.Size2D();
    const double Allowed = Source->bBlocked ? 0. : FMath::Max(0., 150. - Source->Travel);
    if (Distance > Allowed && Distance > 0) { Limited.X *= Allowed / Distance; Limited.Y *= Allowed / Distance; }
    const FVector Before = UpdatedComponent->GetComponentLocation();
    FHitResult Hit;
    const bool Result = Super::MoveUpdatedComponentImpl(Limited, Rotation, true, &Hit, Teleport);
    Source->Travel += FVector::Dist2D(Before, UpdatedComponent->GetComponentLocation());
    if (Hit.IsValidBlockingHit() && FVector::DotProduct(Hit.Normal.GetSafeNormal2D(), Source->Force.GetSafeNormal2D()) < -UE_SMALL_NUMBER)
        Source->bBlocked = true;
    if (OutHit) *OutHit = Hit;
    return Result;
}

void UVelrathCharacterMovementComponent::OnMovementUpdated(float DeltaSeconds, const FVector& OldLocation, const FVector& OldVelocity)
{
    Super::OnMovementUpdated(DeltaSeconds, OldLocation, OldVelocity);
    const auto Source = GetKnockbackSource();
    if (Source && (Source->bBlocked || Source->Travel >= 150. - UE_SMALL_NUMBER))
    {
        StopAuthoritativeKnockback();
        if (GetOwner()->HasAuthority())
            if (auto* Clock = GetWorld()->GetSubsystem<UVelrathCombatClockSubsystem>())
                Clock->NotifyKnockbackTerminated(Cast<AVelrathCharacter>(GetOwner()));
    }
}

bool UVelrathCharacterMovementComponent::StepUp(const FVector& GravDir, const FVector& Delta,
    const FHitResult& Hit, FStepDownResult* OutStepDownResult)
{
    if (IsKnockbackActive()) return false;
    return Super::StepUp(GravDir, Delta, Hit, OutStepDownResult);
}

TSharedPtr<FVelrathKnockbackSource> UVelrathCharacterMovementComponent::GetKnockbackSource() const
{
    for (const auto* Sources : { &CurrentRootMotion.RootMotionSources, &CurrentRootMotion.PendingAddRootMotionSources })
        for (const auto& Source : *Sources)
            if (Source && Source->GetScriptStruct() == FVelrathKnockbackSource::StaticStruct() &&
                !Source->Status.HasFlag(ERootMotionSourceStatusFlags::MarkedForRemoval))
                return StaticCastSharedPtr<FVelrathKnockbackSource>(Source);
    return nullptr;
}
bool UVelrathCharacterMovementComponent::IsKnockbackActive() const
{
    return GetKnockbackSource().IsValid();
}

void UVelrathCharacterMovementComponent::ClientConfirmKnockback_Implementation(FGuid ApplicationId, FVector Force)
{
    if (!CharacterOwner || CharacterOwner->GetLocalRole() != ROLE_AutonomousProxy) return;
    if (const auto Existing = GetKnockbackSource())
    {
        if (Existing->ApplicationId == ApplicationId) return;
        RemoveRootMotionSourceByID(Existing->LocalID);
    }
    auto Source = MakeShared<FVelrathKnockbackSource>();
    Source->ApplicationId = ApplicationId;
    Source->InstanceName = TEXT("VelrathKnockback");
    Source->Priority = 1000;
    Source->AccumulateMode = ERootMotionAccumulateMode::Override;
    Source->Settings.SetFlag(ERootMotionSourceSettingsFlags::IgnoreZAccumulate);
    Source->Force = Force;
    Source->Duration = -1.f;
    ApplyRootMotionSource(Source);
}
void UVelrathCharacterMovementComponent::ClientEndKnockback_Implementation(FGuid ApplicationId)
{
    if (!CharacterOwner || CharacterOwner->GetLocalRole() != ROLE_AutonomousProxy) return;
    const auto Source = GetKnockbackSource();
    if (Source && Source->ApplicationId == ApplicationId) StopAuthoritativeKnockback();
}
