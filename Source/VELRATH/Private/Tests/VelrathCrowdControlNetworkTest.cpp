#if WITH_DEV_AUTOMATION_TESTS
#include "CQTest.h"
#include "Abilities/VelrathBlockAbility.h"
#include "Tests/VelrathTestGameplayAbilities.h"
#include "Components/BoxComponent.h"
#include "Components/PIENetworkComponent.h"
#include "Abilities/VELRATHGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "Combat/VelrathCombatClockSubsystem.h"
#include "Engine/NetConnection.h"
#include "EngineUtils.h"
#include "Game/VelrathGameMode.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Player/VelrathCharacter.h"
#include "Player/VelrathCharacterMovementComponent.h"
#if ENABLE_PIE_NETWORK_TEST
namespace
{
struct FControlNetworkState : FBasePIENetworkComponentState {};
AVelrathCharacter* ControlPawn(UWorld* W, int32 Id)
{
    for (TActorIterator<AVelrathCharacter> It(W); It; ++It)
        if (It->GetPlayerState() && It->GetPlayerState()->GetPlayerId() == Id) return *It;
    return nullptr;
}
}
NETWORK_TEST_CLASS(FVelrathControlNetworkTest, "VELRATH.Combat.CrowdControl.Network")
{
    FPIENetworkComponent<FControlNetworkState> Network{TestRunner, TestCommandBuilder, bInitializing};
    int32 Recipient = INDEX_NONE;
    FVector ServerStart, ServerEnd;
    double EndTime = 0;
    uint64 StartTick = 0, EndTick = 0;
    UWorld* ServerWorld = nullptr;
    double MaxOwnerDeviation = 0, MaxRemoteDeviation = 0;
    FVector ClientStarts[2];
    UWorld* ClientWorlds[2] = {};
    FDelegateHandle Observation;
    bool bObserved = false;
    bool bEarlyClockCleanup = false;
    bool bOwnerSawSource = false;
    BEFORE_EACH()
    {
        FNetworkComponentBuilder<FControlNetworkState>().WithClients(2).AsListenServer()
            .WithGameInstanceClass(UGameInstance::StaticClass()).WithGameMode(AVelrathGameMode::StaticClass()).Build(Network);
    }
    bool bWall = false, bMoving = false;
    void SpawnWall(UWorld* W)
    {
        if (!bWall) return;
        auto* Wall=W->SpawnActor<AActor>();
        auto* Box=NewObject<UBoxComponent>(Wall);
        Wall->SetRootComponent(Box);
        Box->SetBoxExtent(FVector(10,500,500));
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        Box->RegisterComponent();
        Wall->SetActorLocation(FVector(1100,0,500));
    }
    TEST_METHOD(KnockbackFreeSpace) { RunKnockback(false,false); }
    TEST_METHOD(KnockbackRecovery) { RunKnockback(false,false); }
    TEST_METHOD(KnockbackWall) { RunKnockback(true,false); }
    TEST_METHOD(KnockbackMovingOwner) { RunKnockback(false,true); }
    void RunKnockback(bool Wall, bool Moving)
    {
        bWall=Wall; bMoving=Moving;
        Network.UntilServer(TEXT("Knockback real connections"), [this](FControlNetworkState& S) {
            if (S.ClientConnections.Num()!=2 || !S.World->GetNetDriver()) return false;
            auto* P = Cast<AVelrathCharacter>(S.ClientConnections[0]->PlayerController->GetPawn());
            if (!P || !P->AreDefaultAttributesInitialized()) return false;
            Recipient = P->GetPlayerState()->GetPlayerId();
            ServerWorld = S.World;
            SpawnWall(S.World);
            P->SetActorLocation(FVector(1000,0,500));
            P->GetVelrathCharacterMovement()->SetMovementMode(MOVE_Falling);
            P->GetVelrathCharacterMovement()->GravityScale=0;
            return true;
        }).UntilClients(TEXT("Knockback clients ready"), [this](FControlNetworkState& S) {
            auto* P=ControlPawn(S.World,Recipient);
            if (!P || FMath::Abs(P->GetActorLocation().X-1000.)>1.) return false;
            P->GetVelrathCharacterMovement()->GravityScale=0;
            SpawnWall(S.World);
            ClientWorlds[S.ClientIndex]=S.World;
            ClientStarts[S.ClientIndex]=P->GetActorLocation();
            return true;
        }).ThenServer(TEXT("Prepare moving owner"), [this](FControlNetworkState& S) {
            EndTime=S.World->GetTimeSeconds()+.25;
        }).UntilClient(TEXT("Owner moves before Knockback"), 0, [this](FControlNetworkState& S) {
            if (!bMoving) return true;
            ControlPawn(S.World,Recipient)->AddMovementInput(FVector::ForwardVector);
            return ServerWorld->GetTimeSeconds()>=EndTime;
        }).ThenClients(TEXT("Capture client start locations"), [this](FControlNetworkState& S) {
            ClientStarts[S.ClientIndex]=ControlPawn(S.World,Recipient)->GetActorLocation();
        }).ThenServer(TEXT("Confirmed authoritative RMS"), [this](FControlNetworkState& S) {
            auto* P=ControlPawn(S.World,Recipient);
            ServerStart=P->GetActorLocation();
            StartTick=S.World->GetSubsystem<UVelrathCombatClockSubsystem>()->GetCurrentTick();
            auto* Source=Cast<AVelrathCharacter>(S.ClientConnections[1]->PlayerController->GetPawn());
            Source->SetActorLocation(ServerStart-FVector(300,0,0));
            auto* Clock=S.World->GetSubsystem<UVelrathCombatClockSubsystem>();
            ASSERT_THAT(IsTrue(Clock->QueueControlIntent(Source,P,Clock->GetClockEpoch(),Clock->GetCurrentTick()+1,
                Clock->AllocateActionInstanceId(),VelrathGameplayTags::Effect_Knockback)));
            Observation=Clock->OnCombatStep().AddLambda([this,P](uint64 Tick) {
                if (!bObserved && P->GetVelrathCharacterMovement()->IsKnockbackActive())
                {
                    bObserved=true;
                    ServerStart=P->GetActorLocation();
                    StartTick=Tick+1;
                    for (int32 I=0; I<2; ++I) ClientStarts[I]=ControlPawn(ClientWorlds[I],Recipient)->GetActorLocation();
                }
                else if (bObserved && !EndTick && !P->GetVelrathCharacterMovement()->IsKnockbackActive())
                {
                    EndTick=Tick;
                    bEarlyClockCleanup=Tick<StartTick+12 && !P->GetWorld()->GetSubsystem<UVelrathCombatClockSubsystem>()->HasKnockbackControlForTest(P);
                }
            });
            EndTime=S.World->GetTimeSeconds()+1.;
        }).UntilClients(TEXT("Measure owner/remote convergence"), [this](FControlNetworkState& S) {
            auto* P=ControlPawn(S.World,Recipient);
            auto* Authority=ControlPawn(ServerWorld,Recipient);
            if (bMoving && S.ClientIndex==0 && ServerWorld->GetTimeSeconds()<EndTime-.8)
                P->AddMovementInput(FVector::ForwardVector);
            if (S.ClientIndex==0 && P->GetVelrathCharacterMovement()->IsKnockbackActive()) bOwnerSawSource=true;
            const double Deviation=FVector::Dist2D(P->GetActorLocation(),Authority->GetActorLocation());
            auto& MaxDeviation=S.ClientIndex==0 ? MaxOwnerDeviation : MaxRemoteDeviation;
            MaxDeviation=FMath::Max(MaxDeviation,Deviation);
            return ServerWorld->GetTimeSeconds()>=EndTime;
        }).ThenServer(TEXT("Capture authority end"), [this](FControlNetworkState& S) {
            auto* P=ControlPawn(S.World,Recipient);
            ServerEnd=P->GetActorLocation();
            S.World->GetSubsystem<UVelrathCombatClockSubsystem>()->OnCombatStep().Remove(Observation);
            TestRunner->AddInfo(FString::Printf(TEXT("Server measurement Start=%s End=%s Travel=%.6f"),*ServerStart.ToString(),*ServerEnd.ToString(),FVector::Dist2D(ServerStart,ServerEnd)));
            ASSERT_THAT(IsFalse(P->GetVelrathCharacterMovement()->IsKnockbackActive()));
            ASSERT_THAT(IsTrue(FVector::Dist2D(ServerStart,ServerEnd)<=150.01));
            if (bWall)
            {
                ASSERT_THAT(IsTrue(ServerEnd.X<1090.));
                ASSERT_THAT(IsTrue(bEarlyClockCleanup));
            }
        }).ThenClients(TEXT("Report physical coordinates"), [this](FControlNetworkState& S) {
            auto* P=ControlPawn(S.World,Recipient);
            TestRunner->AddInfo(FString::Printf(TEXT("Knockback Client=%d ServerStart=%s ServerEnd=%s ClientStart=%s ClientEnd=%s HorizontalTravel=%.3f MaxServerOwnerDeviation=%.3f MaxServerRemoteDeviation=%.3f KnockbackStartTick=%llu KnockbackEndTickObservedAtCombatStep=%llu TerminationReason=%s"),
                S.ClientIndex,*ServerStart.ToString(),*ServerEnd.ToString(),*ClientStarts[S.ClientIndex].ToString(),*P->GetActorLocation().ToString(),FVector::Dist2D(ServerStart,ServerEnd),MaxOwnerDeviation,MaxRemoteDeviation,StartTick,EndTick,bWall ? TEXT("Collision") : TEXT("ClockOrCap")));
            // Existing MovementReplication PositionTolerance is10cm; no larger tolerance introduced.
            ASSERT_THAT(IsTrue(bOwnerSawSource));
            ASSERT_THAT(IsFalse(P->GetVelrathCharacterMovement()->IsKnockbackActive()));
            ASSERT_THAT(IsTrue(FVector::Dist2D(P->GetActorLocation(),ServerEnd)<=10.));
        }).ThenServer(TEXT("Begin ordinary movement recovery"), [this](FControlNetworkState& S) {
            EndTime=S.World->GetTimeSeconds()+.5;
        }).UntilClient(TEXT("Owner supplies ordinary movement after termination"), 0, [this](FControlNetworkState& S) {
            ControlPawn(S.World,Recipient)->AddMovementInput(FVector::RightVector);
            return ServerWorld->GetTimeSeconds()>=EndTime;
        }).ThenServer(TEXT("Ordinary movement physically resumes"), [this](FControlNetworkState& S) {
            ASSERT_THAT(IsTrue(FVector::Dist2D(ServerEnd,ControlPawn(S.World,Recipient)->GetActorLocation())>1.));
        });
    }
    TEST_METHOD(FlinchApplicationInterruption) { RunControl(VelrathGameplayTags::State_Control_Flinch); }
    TEST_METHOD(StaggerApplicationInterruption) { RunControl(VelrathGameplayTags::State_Control_Stagger); }
    void RunControl(FGameplayTag Tag)
    {
        Network.UntilServer(TEXT("Two real connections and active Block"), [this](FControlNetworkState& S) {
            if (S.ClientConnections.Num()!=2 || !S.World->GetNetDriver()) return false;
            auto* P=Cast<AVelrathCharacter>(S.ClientConnections[0]->PlayerController->GetPawn());
            if (!P || !P->AreDefaultAttributesInitialized()) return false;
            Recipient=P->GetPlayerState()->GetPlayerId();
            auto* ASC=P->GetAbilitySystemComponent();
            auto* Spec=ASC->FindAbilitySpecFromClass(UVelrathControlTestAbility::StaticClass());
            if (!Spec) { ASC->GiveAbility(FGameplayAbilitySpec(UVelrathControlTestAbility::StaticClass(),1)); Spec=ASC->FindAbilitySpecFromClass(UVelrathControlTestAbility::StaticClass()); }
            ASC->TryActivateAbility(Spec->Handle);
            return Spec->IsActive();
        }).UntilClients(TEXT("Both clients observe active action"), [this](FControlNetworkState& S) {
            auto* P=ControlPawn(S.World,Recipient);
            return P && P->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Block);
        }).ThenServer(TEXT("Authoritative control interrupts action"), [this,Tag](FControlNetworkState& S) {
            auto* P=ControlPawn(S.World,Recipient);
            auto* Clock=S.World->GetSubsystem<UVelrathCombatClockSubsystem>();
            ASSERT_THAT(IsTrue(Clock->QueueControlIntent(P,P,Clock->GetClockEpoch(),Clock->GetCurrentTick()+1,
                Clock->AllocateActionInstanceId(),Tag)));
        }).UntilClients(TEXT("Owner and remote observe interruption and restriction"), [this,Tag](FControlNetworkState& S) {
            auto* P=ControlPawn(S.World,Recipient);
            return P && P->GetAbilitySystemComponent()->HasMatchingGameplayTag(Tag) &&
                !P->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Block);
        }).ThenServer(TEXT("Actual spec is inactive and activation is blocked"), [this](FControlNetworkState& S) {
            auto* ASC=ControlPawn(S.World,Recipient)->GetAbilitySystemComponent();
            auto* Spec=ASC->FindAbilitySpecFromClass(UVelrathControlTestAbility::StaticClass());
            ASSERT_THAT(IsFalse(Spec->IsActive()));
            ASSERT_THAT(IsFalse(Spec->Ability->CanActivateAbility(Spec->Handle,ASC->AbilityActorInfo.Get())));
        }).ThenClients(TEXT("Client cannot apply control"), [this,Tag](FControlNetworkState& S) {
            auto* P=ControlPawn(S.World,Recipient);
            auto* Clock=S.World->GetSubsystem<UVelrathCombatClockSubsystem>();
            ASSERT_THAT(IsFalse(Clock->QueueControlIntent(P,P,Clock->GetClockEpoch(),Clock->GetCurrentTick()+1,1,Tag)));
        }).UntilClients(TEXT("Control expiry replicates"), [this,Tag](FControlNetworkState& S) {
            return !ControlPawn(S.World,Recipient)->GetAbilitySystemComponent()->HasMatchingGameplayTag(Tag);
        });
    }
    TEST_METHOD(SlowAuthorityReplicationAndExpiry)
    {
        Network.UntilServer(TEXT("Real connections and initialized recipient"), [this](FControlNetworkState& S) {
            if (S.ClientConnections.Num() != 2 || !S.World->GetNetDriver()) return false;
            auto* P = Cast<AVelrathCharacter>(S.ClientConnections[0]->PlayerController->GetPawn());
            if (!P || !P->AreDefaultAttributesInitialized()) return false;
            Recipient = P->GetPlayerState()->GetPlayerId();
            ServerWorld=S.World;
            P->SetActorLocation(FVector(1000,0,500));
            P->GetVelrathCharacterMovement()->GravityScale=0;
            P->GetVelrathCharacterMovement()->SetMovementMode(MOVE_Falling);
            return true;
        }).UntilClients(TEXT("Owner and remote resolve recipient"), [this](FControlNetworkState& S) {
            auto* P=ControlPawn(S.World,Recipient);
            if(!P || FMath::Abs(P->GetActorLocation().X-1000.)>1.) return false;
            P->GetVelrathCharacterMovement()->GravityScale=0;
            return true;
        }).ThenServer(TEXT("Submit server Slow through open combat intent"), [this](FControlNetworkState& S) {
            auto* P = ControlPawn(S.World, Recipient);
            auto* Clock = S.World->GetSubsystem<UVelrathCombatClockSubsystem>();
            ASSERT_THAT(IsTrue(Clock->QueueRiftSlowIntent(P,P,Clock->GetClockEpoch(),Clock->GetCurrentTick()+1,
                Clock->AllocateActionInstanceId(),Clock->GetCurrentTick()+122)));
            ASSERT_THAT(IsTrue(Clock->QueueControlIntent(P, P, Clock->GetClockEpoch(), Clock->GetCurrentTick()+1,
                Clock->AllocateActionInstanceId(), VelrathGameplayTags::Effect_Slow)));
        }).UntilClients(TEXT("Owner and remote receive Slow GAS tag and movement magnitude"), [this](FControlNetworkState& S) {
            auto* P = ControlPawn(S.World, Recipient);
            return P && P->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::Effect_Slow) &&
                P->GetVelrathCharacterMovement()->GetSlowMultiplier() == .7f;
        }).ThenClients(TEXT("Clients cannot author authoritative Slow"), [this](FControlNetworkState& S) {
            auto* P = ControlPawn(S.World, Recipient);
            auto* Clock = S.World->GetSubsystem<UVelrathCombatClockSubsystem>();
            ASSERT_THAT(IsFalse(Clock->QueueControlIntent(P, P, Clock->GetClockEpoch(), Clock->GetCurrentTick()+1,
                1, VelrathGameplayTags::Effect_Slow)));
            P->GetVelrathCharacterMovement()->SetAuthoritativeSlowMultiplier(.1f);
            ASSERT_THAT(IsTrue(P->GetVelrathCharacterMovement()->GetSlowMultiplier() == .7f));
        }).UntilClients(TEXT("Generic expiry falls back to remaining Rift on owner and remote"), [this](FControlNetworkState& S) {
            auto* P = ControlPawn(S.World, Recipient);
            if(P && S.ClientIndex==0) P->AddMovementInput(FVector::ForwardVector);
            return P && P->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::Effect_Slow) &&
                P->GetVelrathCharacterMovement()->GetSlowMultiplier() == .75f;
        }).UntilClients(TEXT("Expiry tag and speed restore replicate"), [this](FControlNetworkState& S) {
            auto* P = ControlPawn(S.World, Recipient);
            return P && !P->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::Effect_Slow) &&
                P->GetVelrathCharacterMovement()->GetSlowMultiplier() == 1.f;
        }).ThenServer(TEXT("Allow ordinary CMC correction to settle"), [this](FControlNetworkState& S) {
            EndTime=S.World->GetTimeSeconds()+1.;
        }).UntilClients(TEXT("Moving Slow owner and remote converge after both expiries"), [this](FControlNetworkState& S) {
            if(ServerWorld->GetTimeSeconds()<EndTime) return false;
            TestRunner->AddInfo(FString::Printf(TEXT("Slow correction client%d=%s server=%s"),S.ClientIndex,
                *ControlPawn(S.World,Recipient)->GetActorLocation().ToString(),*ControlPawn(ServerWorld,Recipient)->GetActorLocation().ToString()));
            return FVector::Dist(ControlPawn(S.World,Recipient)->GetActorLocation(),ControlPawn(ServerWorld,Recipient)->GetActorLocation())<=10.;
        });
    }
};
#endif
#endif
