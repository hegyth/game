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

#if WITH_DEV_AUTOMATION_TESTS
    FGuid RecordedApplication;
    uint16 RecordedSourceId = 0;
    bool bReplayWasActive = false;
    FVector ReplayStart = FVector::ZeroVector;
#endif
    float SavedSlow = 1.f;
    bool bSavedBlockMovement = false;
    uint8 bSavedWantsToSprint : 1;
    uint8 bSavedAttackMovementActive : 1;

    virtual void Clear() override
    {
        Super::Clear();
#if WITH_DEV_AUTOMATION_TESTS
        RecordedApplication.Invalidate();
        RecordedSourceId = 0;
#endif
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
#if WITH_DEV_AUTOMATION_TESTS
        auto* Probe = Cast<UVelrathCharacterMovementComponent>(Character->GetCharacterMovement());
        bReplayWasActive = Probe && Probe->IsKnockbackActive();
        ReplayStart = Character->GetActorLocation();
        if (Probe && !Probe->ReplayScenarioForTest.IsEmpty())
        {
            Probe->ReplayTimestampForTest = TimeStamp;
            const auto Before = Probe->GetKnockbackSource();
            Probe->MoveProvenanceForTest.Add(FString::Printf(TEXT("Stage=BeforePrep Timestamp=%.6f Application=%s SavedLocalID=%u Ended=%s ActiveCount=%d Travel=%.6f"), TimeStamp, *RecordedApplication.ToString(), RecordedSourceId, *Probe->LastEndedKnockback.ToString(), Probe->CountKnockbackSourcesForTest(), Before ? Before->Travel : 0.));
        }
#endif
        auto* Movement = Cast<UVelrathCharacterMovementComponent>(Character->GetCharacterMovement());
        if (Movement && Movement->LastEndedKnockback.IsValid())
        {
            // ClientEnd is authoritative. A buffered move must not restore its
            // completed application during native CMC replay.
            for (const auto* Sources : { &SavedRootMotion.RootMotionSources, &SavedRootMotion.PendingAddRootMotionSources })
                for (const auto& Source : *Sources)
                    if (Source && Source->GetScriptStruct() == FVelrathKnockbackSource::StaticStruct() &&
                        StaticCastSharedPtr<FVelrathKnockbackSource>(Source)->ApplicationId == Movement->LastEndedKnockback)
                        Source->Status.SetFlag(ERootMotionSourceStatusFlags::MarkedForRemoval);
            SavedRootMotion.CleanUpInvalidRootMotion(DeltaTime, *Character, *Movement);
        }
        Super::PrepMoveFor(Character);
#if WITH_DEV_AUTOMATION_TESTS
        if (Probe && !Probe->ReplayScenarioForTest.IsEmpty())
        {
            const auto Prepared = Probe->GetKnockbackSource();
            const bool Stale = RecordedApplication.IsValid() && RecordedApplication == Probe->LastEndedKnockback;
            if (Stale && Prepared) ++Probe->ReplayViolationsForTest;
            Probe->MoveProvenanceForTest.Add(FString::Printf(TEXT("Stage=Prepared Timestamp=%.6f Application=%s SavedLocalID=%u Ended=%s LiveApplication=%s LiveLocalID=%u ActiveCount=%d Travel=%.6f"),
                TimeStamp, *RecordedApplication.ToString(), RecordedSourceId, *Probe->LastEndedKnockback.ToString(),
                Prepared ? *Prepared->ApplicationId.ToString() : TEXT("None"), Prepared ? Prepared->LocalID : 0,
                Probe->CountKnockbackSourcesForTest(), Prepared ? Prepared->Travel : 0.));
        }
#endif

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
#if WITH_DEV_AUTOMATION_TESTS
    virtual void PostUpdate(ACharacter* Character, EPostUpdateMode Mode) override
    {
        Super::PostUpdate(Character, Mode);
        auto* M = Cast<UVelrathCharacterMovementComponent>(Character->GetCharacterMovement());
        if (!M || M->ReplayScenarioForTest.IsEmpty()) return;
        if (Mode == PostUpdate_Record)
        {
            RecordedApplication.Invalidate();
            RecordedSourceId = 0;
            for (const auto& Source : SavedRootMotion.RootMotionSources)
                if (Source && Source->GetScriptStruct() == FVelrathKnockbackSource::StaticStruct())
                {
                    RecordedApplication = StaticCastSharedPtr<FVelrathKnockbackSource>(Source)->ApplicationId;
                    RecordedSourceId = Source->LocalID;
                }
            if (RecordedApplication.IsValid()) M->MoveProvenanceForTest.Add(FString::Printf(TEXT("Stage=Record Timestamp=%.6f Application=%s LocalID=%u"), TimeStamp, *RecordedApplication.ToString(), RecordedSourceId));
            return;
        }
        M->ReplayTimestampForTest = -1.f;
        if (!RecordedApplication.IsValid()) return;
        const auto Live = M->GetKnockbackSource();
        const bool Stale = RecordedApplication == M->LastEndedKnockback;
        if (Stale) ++M->ActualStaleMovesForTest;
        const bool NewSource = Live && (!bReplayWasActive || Live->ApplicationId != RecordedApplication || Live->LocalID != RecordedSourceId);
        if (M->CountKnockbackSourcesForTest() > 1 || (Stale && Live) || (Live && (Live->ApplicationId != RecordedApplication || Live->LocalID != RecordedSourceId))) ++M->ReplayViolationsForTest;
        auto* Clock = Character->GetWorld()->GetSubsystem<UVelrathCombatClockSubsystem>();
        M->MoveProvenanceForTest.Add(FString::Printf(TEXT("Scenario=%s Tick=%llu Timestamp=%.6f Application=%s SavedLocalID=%u BeforeActive=%d AfterActive=%d AfterLocalID=%u AuthorityTermination=%s ActiveCount=%d Travel=%.6f ReplayDisplacement=%.6f NewSource=%d Stale=%d"),
            *M->ReplayScenarioForTest, Clock->GetCurrentTick(), TimeStamp, *RecordedApplication.ToString(), RecordedSourceId,
            bReplayWasActive, Live.IsValid(), Live ? Live->LocalID : 0, *M->AuthorityTerminationForTest,
            M->CountKnockbackSourcesForTest(), Live ? Live->Travel : 0., FVector::Dist2D(ReplayStart, Character->GetActorLocation()), NewSource, Stale));
    }
#endif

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
#if WITH_DEV_AUTOMATION_TESTS
    MoveProvenanceForTest.Reset();
    PhysicalTerminationForTest = TEXT("ClockExpiry");
    MoveProvenanceForTest.Add(FString::Printf(TEXT("Stage=Install Tick=%llu WorldTime=%.6f Application=%s LocalIDPending=%u"), (GetWorld() && GetWorld()->GetSubsystem<UVelrathCombatClockSubsystem>() ? GetWorld()->GetSubsystem<UVelrathCombatClockSubsystem>()->GetCurrentTick() : 0), (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.), *Source->ApplicationId.ToString(), Source->LocalID));
#endif
    ApplyRootMotionSource(Source);
    ClientConfirmKnockback(Source->ApplicationId, Source->Force);
    return IsKnockbackActive();
}

void UVelrathCharacterMovementComponent::StopAuthoritativeKnockback()
{
    if (!IsKnockbackActive()) return;
    const auto Source = GetKnockbackSource();
#if WITH_DEV_AUTOMATION_TESTS
    MoveProvenanceForTest.Add(FString::Printf(TEXT("Stage=Remove Tick=%llu SourceTime=%.6f Travel=%.6f"), (GetWorld() && GetWorld()->GetSubsystem<UVelrathCombatClockSubsystem>() ? GetWorld()->GetSubsystem<UVelrathCombatClockSubsystem>()->GetCurrentTick() : 0), Source->GetTime(), Source->Travel));
#endif
    if (GetOwner()->HasAuthority()) ClientEndKnockback(Source->ApplicationId);
    RemoveRootMotionSourceByID(Source->LocalID);
    Velocity.X = Velocity.Y = 0;
}

bool UVelrathCharacterMovementComponent::MoveUpdatedComponentImpl(const FVector& Delta,
    const FQuat& Rotation, bool bSweep, FHitResult* OutHit, ETeleportType Teleport)
{
#if WITH_DEV_AUTOMATION_TESTS
    if (const auto During = GetKnockbackSource())
        if (LastEndedKnockback.IsValid() && During->ApplicationId == LastEndedKnockback)
            ++ReplayViolationsForTest;
#endif
    if (bUpdatingMovementBase || !IsKnockbackActive()) return Super::MoveUpdatedComponentImpl(Delta, Rotation, bSweep, OutHit, Teleport);
    const auto Source = GetKnockbackSource();
    FVector Limited = Delta;
    const double Distance = Delta.Size2D();
    const double Allowed = Source->bBlocked ? 0. : FMath::Max(0., 150. - Source->Travel);
    if (Distance > Allowed && Distance > 0) { Limited.X *= Allowed / Distance; Limited.Y *= Allowed / Distance; }
    const FVector Before = UpdatedComponent->GetComponentLocation();
    FHitResult Hit;
    const bool Result = Super::MoveUpdatedComponentImpl(Limited, Rotation, true, &Hit, Teleport);
    Source->Travel += FVector::Dist2D(Before, UpdatedComponent->GetComponentLocation());
    if (Hit.IsValidBlockingHit() && !(IsMovingOnGround() && IsWalkable(Hit)) && FVector::DotProduct(Hit.Normal.GetSafeNormal2D(), Source->Force.GetSafeNormal2D()) < -UE_SMALL_NUMBER)
        Source->bBlocked = true;
    if (OutHit) *OutHit = Hit;
    return Result;
}

void UVelrathCharacterMovementComponent::OnMovementUpdated(float DeltaSeconds, const FVector& OldLocation, const FVector& OldVelocity)
{
    Super::OnMovementUpdated(DeltaSeconds, OldLocation, OldVelocity);
#if WITH_DEV_AUTOMATION_TESTS
    if (const auto TimingSource = GetKnockbackSource())
        MoveProvenanceForTest.Add(FString::Printf(TEXT("Stage=Movement Tick=%llu Delta=%.9f SourceTime=%.6f Travel=%.6f Displacement=%.6f"), (GetWorld() && GetWorld()->GetSubsystem<UVelrathCombatClockSubsystem>() ? GetWorld()->GetSubsystem<UVelrathCombatClockSubsystem>()->GetCurrentTick() : 0), DeltaSeconds, TimingSource->GetTime(), TimingSource->Travel, FVector::Dist2D(OldLocation, UpdatedComponent->GetComponentLocation())));
#endif
    #if WITH_DEV_AUTOMATION_TESTS
    if (ReplayTimestampForTest >= 0.f)
    {
        const auto During = GetKnockbackSource();
        auto* Clock = GetWorld()->GetSubsystem<UVelrathCombatClockSubsystem>();
        const bool ClockEntry = Clock && Clock->HasKnockbackControlForTest(Cast<AVelrathCharacter>(CharacterOwner));
        if (ClockEntry) ++ReplayViolationsForTest;
        MoveProvenanceForTest.Add(FString::Printf(TEXT("Stage=DuringReplay Timestamp=%.6f Tick=%llu Ended=%s ActiveCount=%d Travel=%.6f ClockEntry=%d"), ReplayTimestampForTest, Clock ? Clock->GetCurrentTick() : 0, *LastEndedKnockback.ToString(), CountKnockbackSourcesForTest(), During ? During->Travel : 0., ClockEntry));
    }
    #endif
    const auto Source = GetKnockbackSource();
    if (Source && (Source->bBlocked || Source->Travel >= 150. - UE_SMALL_NUMBER))
    {
#if WITH_DEV_AUTOMATION_TESTS
        PhysicalTerminationForTest = Source->bBlocked ? TEXT("Collision") : TEXT("TravelCap");
        TerminationTravelForTest = Source->Travel;
#endif
        StopAuthoritativeKnockback();
        if (GetOwner()->HasAuthority())
            if (auto* Clock = GetWorld()->GetSubsystem<UVelrathCombatClockSubsystem>())
                Clock->NotifyKnockbackTerminated(Cast<AVelrathCharacter>(GetOwner()));
    }
}

void UVelrathCharacterMovementComponent::UpdateBasedMovement(float DeltaSeconds)
{
    // Native based movement is external displacement, not Knockback-generated travel.
    TGuardValue<bool> UpdatingBase(bUpdatingMovementBase, true);
    Super::UpdateBasedMovement(DeltaSeconds);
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
    LastEndedKnockback=ApplicationId;
    if (!CharacterOwner || CharacterOwner->GetLocalRole() != ROLE_AutonomousProxy) return;
    const auto Source = GetKnockbackSource();
    if (Source && Source->ApplicationId == ApplicationId) StopAuthoritativeKnockback();
#if WITH_DEV_AUTOMATION_TESTS
    const auto* Data = GetPredictionData_Client_Character();
    MoveProvenanceForTest.Add(FString::Printf(TEXT("Stage=ClientEnd WorldTime=%.6f Application=%s Buffered=%d AckTimestamp=%.6f"), GetWorld()->GetTimeSeconds(), *ApplicationId.ToString(), Data->SavedMoves.Num(), Data->LastAckedMove ? Data->LastAckedMove->TimeStamp : -1.f));
    auto* Pawn = CastChecked<AVelrathCharacter>(CharacterOwner);
    if (!Pawn->bManualResponseReleaseForTest) Pawn->ReleaseMovementResponsesForTest();
#endif
}

#if WITH_DEV_AUTOMATION_TESTS
bool UVelrathCharacterMovementComponent::HasSourceMappingForTest(uint16 ServerId, uint16 LocalId) const
{
    return RootMotionIDMappings.ContainsByPredicate([=](const auto& Mapping) { return Mapping.ServerID==ServerId && Mapping.LocalID==LocalId; });
}
void UVelrathCharacterMovementComponent::ClientHandleMoveResponse(const FCharacterMoveResponseDataContainer& Response)
{
    if (!Response.IsGoodMove())
    {
        ++ReceivedCorrectionsForTest;
        if (Response.bRootMotionSourceCorrection) ++ReceivedSourceCorrectionsForTest;
        if (!ReplayScenarioForTest.IsEmpty())
            MoveProvenanceForTest.Add(FString::Printf(TEXT("Stage=NativeResponse Pawn=%s Component=%s Timestamp=%.6f SourceCorrection=%d Ended=%s ValidData=%d Sources=%d"),
                *GetNameSafe(CharacterOwner), *GetPathName(), Response.ClientAdjustment.TimeStamp, Response.bRootMotionSourceCorrection,
                *LastEndedKnockback.ToString(), HasValidData(), CountKnockbackSourcesForTest()));
    }
    Super::ClientHandleMoveResponse(Response);
}
int32 UVelrathCharacterMovementComponent::CountKnockbackSourcesForTest() const
{
    int32 Count = 0;
    for (const auto* Sources : { &CurrentRootMotion.RootMotionSources, &CurrentRootMotion.PendingAddRootMotionSources })
        for (const auto& Source : *Sources)
            if (Source && Source->GetScriptStruct() == FVelrathKnockbackSource::StaticStruct() &&
                !Source->Status.HasFlag(ERootMotionSourceStatusFlags::MarkedForRemoval)) ++Count;
    return Count;
}
bool UVelrathCharacterMovementComponent::ClientUpdatePositionAfterServerUpdate()
{
    const auto* Data=GetPredictionData_Client_Character();
    const bool bWillReplay=Data && Data->bUpdatePosition && Data->SavedMoves.Num()>0;
    const bool bActive=IsKnockbackActive();
    bool bSavedSource = false;
    if (bWillReplay && !bActive)
        for (const auto& Move : Data->SavedMoves)
            if (Move.IsValid())
                for (const auto& Source : Move->SavedRootMotion.RootMotionSources)
                    if (Source && Source->GetScriptStruct()==FVelrathKnockbackSource::StaticStruct() &&
                        StaticCastSharedPtr<FVelrathKnockbackSource>(Source)->ApplicationId==LastEndedKnockback) bSavedSource=true;
    if (bWillReplay && !ReplayScenarioForTest.IsEmpty())
    {
        MoveProvenanceForTest.Add(FString::Printf(TEXT("Stage=BeforeBatch AckTimestamp=%.6f Buffered=%d Ended=%s ActiveCount=%d"),
            Data->LastAckedMove ? Data->LastAckedMove->TimeStamp : -1.f, Data->SavedMoves.Num(), *LastEndedKnockback.ToString(), CountKnockbackSourcesForTest()));
        for (const auto& Move : Data->SavedMoves)
        {
            const auto* Recorded = static_cast<const FSavedMove_Velrath*>(Move.Get());
            MoveProvenanceForTest.Add(FString::Printf(TEXT("Stage=Buffered Timestamp=%.6f Application=%s LocalID=%u"),
                Recorded->TimeStamp, *Recorded->RecordedApplication.ToString(), Recorded->RecordedSourceId));
        }
        for (const auto& Mapping : RootMotionIDMappings)
            MoveProvenanceForTest.Add(FString::Printf(TEXT("Stage=MappingBeforeBatch ServerID=%u LocalID=%u"), Mapping.ServerID, Mapping.LocalID));
    }
    const bool bResult=Super::ClientUpdatePositionAfterServerUpdate();
    if (bWillReplay && !ReplayScenarioForTest.IsEmpty())
    {
        if (LastEndedKnockback.IsValid() && GetKnockbackSource() && GetKnockbackSource()->ApplicationId == LastEndedKnockback) ++ReplayViolationsForTest;
        MoveProvenanceForTest.Add(FString::Printf(TEXT("Stage=AfterBatch ActiveCount=%d Ended=%s"), CountKnockbackSourcesForTest(), *LastEndedKnockback.ToString()));
    }
    if (bWillReplay && bResult && !bActive && bSavedSource)
    {
        ++InactiveSavedSourceReplaysForTest;
        if (IsKnockbackActive()) ++SourceResurrectionsForTest;
    }
    if (bWillReplay && bResult)
    {
        ++ReplayedCorrectionsForTest;
        if (bActive) ++ActiveKnockbackCorrectionsForTest;
    }
    return bResult;
}
#endif
