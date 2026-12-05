#if WITH_DEV_AUTOMATION_TESTS
#include "CQTest.h"
#include "Tests/VelrathKnockbackTestPlatform.h"
#include "Abilities/VelrathBlockAbility.h"
#include "Tests/VelrathTestGameplayAbilities.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PIENetworkComponent.h"
#include "Abilities/VELRATHGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "Combat/VelrathCombatClockSubsystem.h"
#include "Engine/NetConnection.h"
#include "Engine/ActorChannel.h"
#include "Engine/NetDriver.h"
#include "Engine/Engine.h"
#include "IPAddress.h"
#include "IpNetDriver.h"
#include "Sockets.h"
#include "GameFramework/WorldSettings.h"
#include "EngineUtils.h"
#include "Game/VelrathGameMode.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Player/VelrathCharacter.h"
#include "Player/VelrathCharacterMovementComponent.h"
#include "Player/VelrathKnockbackSource.h"
#include "UObject/StrongObjectPtr.h"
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
    FDelegateHandle FallingObservation;
    bool bFallingXYZ=false;
    struct FFallingSample
    {
        float MoveTime=0, TransformTime=0;
        FVector Position=FVector::ZeroVector, Replicated=FVector::ZeroVector;
        uint8 Mode=0;
    };
    TArray<FFallingSample> FallingSamples[3];
    uint8 LastFallingMode[3]={255,255,255};
    double FallingRawOwnerError=0,FallingRawRemoteError=0;
    bool bObserved = false;
    bool bEarlyClockCleanup = false;
    bool bOwnerSawSource = false;
    FGuid ServerApplication;
    TSet<uint16> ObservedOwnerLocalIds;
    int32 MaxSourceCounts[3] = {};
    BEFORE_EACH()
    {
        FNetworkComponentBuilder<FControlNetworkState>().WithClients(2).AsListenServer()
            .WithGameInstanceClass(UGameInstance::StaticClass()).WithGameMode(AVelrathGameMode::StaticClass()).Build(Network);
    }
    bool bForceCorrections = false;
    bool bStaleReplay = false;
    int32 StaleReplayStart = 0, ResurrectionStart = 0;
    int32 CorrectionStart = 0, ActiveCorrectionStart = 0;
    int32 EmulatedLag = 0, EmulatedLoss = 0;
    bool bCapReplay = false;
    bool bWall = false, bMoving = false;
    bool bPlatform = false;
    bool bPlatformMotion = false;
    bool bPlatformBeforeMotion = false;
    bool bBaseSwitch = false, bBaseLoss = false, bObservedBaseTransition = false;
    AActor* SecondPlatform = nullptr;
    FVector PlatformStart=FVector::ZeroVector;
    AActor* Platform = nullptr;
    TSet<int32> PlatformClientsObserved;
    float WorldHitch = 0;
    FDelegateHandle HitchStartHandle, HitchEndHandle;
    bool bHitchInjected=false, bHitchPending=false, bHitchMeasured=false;
    uint64 HitchBeforeTick=0;
    FVector HitchBeforePosition;
    float HitchActualDelta=0, PreviousDilation=1, PreviousMaxDilation=20;
    AFTER_EACH()
    {
        if (ServerWorld && IsValid(ServerWorld) && ServerWorld->GetNetDriver() && bWireGateArmed)
            ServerWorld->GetNetDriver()->SendRPCDel.Unbind();
        if (DisconnectedConnection.IsValid()) DisconnectedConnection->LowLevelSendDel.Unbind();
        FGameModeEvents::GameModePreLoginEvent.Remove(TransportPreLogin);
        FGameModeEvents::GameModePostLoginEvent.Remove(TransportPostLogin);
        FGameModeEvents::GameModeLogoutEvent.Remove(TransportLogout);
        DisconnectedMovement.Reset();
        DisconnectedASC.Reset();
        DisconnectedConnection.Reset();
        LifecycleOwner.Reset();
        LifecycleAuthority.Reset();
        FWorldDelegates::OnWorldPostActorTick.Remove(FallingObservation);
        FWorldDelegates::OnWorldTickStart.Remove(HitchStartHandle);
        FWorldDelegates::OnWorldPostActorTick.Remove(HitchEndHandle);
    }
    void SpawnWall(UWorld* W)
    {
        if (!bWall) return;
        auto* Wall=W->SpawnActor<AActor>();
        auto* Box=NewObject<UBoxComponent>(Wall);
        Wall->SetRootComponent(Box);
        Box->SetBoxExtent(FVector(10,500,500));
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        Box->RegisterComponent();
        Wall->SetActorLocation(FVector(bForceCorrections ? 1165 : 1100,0,500));
    }
    TStrongObjectPtr<AVelrathCharacter> LifecycleOwner;
    TStrongObjectPtr<AVelrathCharacter> LifecycleAuthority;
    uint64 LifecycleOldId=0;
    int32 LifecycleSequence=0;
    bool bLifecycleReleased=false;
    uint16 LifecycleServerSource=0, LifecycleOwnerSource=0;
    TStrongObjectPtr<UNetConnection> DisconnectedConnection;
    TStrongObjectPtr<UVelrathCharacterMovementComponent> DisconnectedMovement;
    TStrongObjectPtr<UAbilitySystemComponent> DisconnectedASC;
    TWeakObjectPtr<APlayerController> DisconnectedController;
    FDelegateHandle TransportPreLogin,TransportPostLogin,TransportLogout;
    int32 TransportLogouts=0,TransportPostLogins=0;
    bool bReconnectTransport=false, bReconnectRequested=false;
    bool bDelayWire=false, bWireGateArmed=false, bWireResponseSeen=false;
    TArray<uint8> DelayedWirePacket;
    int32 DelayedWireBits=0;
    float DelayedWireTimestamp=0;
    TSharedPtr<const FInternetAddr> OldWireAddress;
    double WireReleaseTime=0;
    TWeakObjectPtr<UNetDriver> OldClientDriver;
    TEST_METHOD(KnockbackClosedChannelWire) { bDelayWire=true; bReconnectTransport=true; RunTransportDisconnect(); }
    FName ReconnectContext;
    FVector ReconnectMovementStart=FVector::ZeroVector;
    TWeakObjectPtr<UVelrathCharacterMovementComponent> DisconnectedOwnerMovement;
    TWeakObjectPtr<AVelrathCharacter> ReconnectedPawn;
    TWeakObjectPtr<UNetConnection> ReconnectedConnection;
    TEST_METHOD(KnockbackRealDisconnect) { RunTransportDisconnect(); }
    TEST_METHOD(KnockbackRealReconnect) { bReconnectTransport=true; RunTransportDisconnect(); }
    void RunTransportDisconnect()
    {
        TestRunner->AddExpectedError(TEXT("UEngine::BroadcastNetworkFailure"), EAutomationExpectedErrorFlags::Contains, 1);
        TransportPreLogin=FGameModeEvents::GameModePreLoginEvent.AddLambda([this](AGameModeBase* Mode,const FUniqueNetIdRepl&,FString&) {
            if (Mode->GetWorld()==ServerWorld) TestRunner->AddInfo(FString::Printf(TEXT("Transport PreLogin Time=%.6f"),ServerWorld->GetTimeSeconds()));
        });
        TransportPostLogin=FGameModeEvents::GameModePostLoginEvent.AddLambda([this](AGameModeBase* Mode,APlayerController* PC) {
            if (Mode->GetWorld()!=ServerWorld) return;
            ++TransportPostLogins;
            TestRunner->AddInfo(FString::Printf(TEXT("Transport PostLogin Controller=%s Time=%.6f"),*GetNameSafe(PC),ServerWorld->GetTimeSeconds()));
        });
        TransportLogout=FGameModeEvents::GameModeLogoutEvent.AddLambda([this](AGameModeBase* Mode,AController* PC) {
            if (Mode->GetWorld()!=ServerWorld) return;
            ++TransportLogouts;
            TestRunner->AddInfo(FString::Printf(TEXT("Transport Logout Controller=%s Time=%.6f"),*GetNameSafe(PC),ServerWorld->GetTimeSeconds()));
        });
        Network.UntilServer(TEXT("Disconnect real connections ready"), [this](FControlNetworkState& S) {
            if (S.ClientConnections.Num()!=2) return false;
            auto* P=Cast<AVelrathCharacter>(S.ClientConnections[0]->PlayerController->GetPawn());
            if (!P || !P->AreDefaultAttributesInitialized()) return false;
            ServerWorld=S.World; Recipient=P->GetPlayerState()->GetPlayerId();
            LifecycleAuthority.Reset(P); DisconnectedConnection.Reset(S.ClientConnections[0]);
            DisconnectedMovement.Reset(P->GetVelrathCharacterMovement());
            DisconnectedASC.Reset(P->GetAbilitySystemComponent());
            DisconnectedController=S.ClientConnections[0]->PlayerController;
            P->SetActorLocation(FVector(1000,0,500));
            P->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
            P->GetCharacterMovement()->GravityScale=0;
            return true;
        }).UntilClients(TEXT("Disconnect owner and remote ready"), [this](FControlNetworkState& S) {
            auto* P=ControlPawn(S.World,Recipient);
            if (!P || FMath::Abs(P->GetActorLocation().X-1000.)>1.) return false;
            P->GetCharacterMovement()->GravityScale=0;
            ClientWorlds[S.ClientIndex]=S.World;
            if (S.ClientIndex==0) LifecycleOwner.Reset(P);
            return true;
        }).ThenServer(TEXT("Disconnect authoritative Knockback admission"), [this](FControlNetworkState& S) {
            auto* Source=Cast<AVelrathCharacter>(S.ClientConnections[1]->PlayerController->GetPawn());
            Source->SetActorLocation(LifecycleAuthority->GetActorLocation()-FVector(300,0,0));
            auto* Clock=S.World->GetSubsystem<UVelrathCombatClockSubsystem>();
            ASSERT_THAT(IsTrue(Clock->QueueControlIntent(Source,LifecycleAuthority.Get(),Clock->GetClockEpoch(),Clock->GetCurrentTick()+1,
                Clock->AllocateActionInstanceId(),VelrathGameplayTags::Effect_Knockback)));
        }).UntilClient(TEXT("Disconnect during real source-bearing SavedMoves"),0,[this](FControlNetworkState& S) {
            auto* M=LifecycleOwner->GetVelrathCharacterMovement();
            auto* SM=LifecycleAuthority->GetVelrathCharacterMovement();
            if (!M->IsKnockbackActive() || !SM->IsKnockbackActive()) return false;
            auto* Data=static_cast<FNetworkPredictionData_Client_Character*>(M->GetPredictionData_Client());
            for (const auto& Move : Data->SavedMoves)
            {
                auto Source=StaticCastSharedPtr<FVelrathKnockbackSource>(Move->SavedRootMotion.GetRootMotionSource(TEXT("VelrathKnockback")));
                if (!Source) continue;
                auto ServerSource=StaticCastSharedPtr<FVelrathKnockbackSource>(SM->GetRootMotionSource(TEXT("VelrathKnockback")));
                if (!ServerSource || Source->ApplicationId!=ServerSource->ApplicationId) continue;
                UNetConnection* Connection=S.World->GetNetDriver()->ServerConnection;
                if (bDelayWire && !bWireGateArmed)
                {
                    bWireGateArmed=true;
                    OldClientDriver=S.World->GetNetDriver();
                    OldWireAddress=DisconnectedConnection->GetRemoteAddr();
                    ServerWorld->GetNetDriver()->SendRPCDel.BindLambda([this](AActor* Actor,UFunction* Function,void* Parameters,FOutParmRec*,FFrame*,UObject*,bool&) {
                        if (Actor!=LifecycleAuthority.Get() || Function->GetFName()!=FName(TEXT("ClientMoveResponsePacked"))) return;
                        auto* Bits=static_cast<FCharacterMoveResponsePackedBits*>(Parameters);
                        FBitReader Reader(reinterpret_cast<uint8*>(Bits->DataBits.GetData()),Bits->DataBits.Num());
                        uint8 Ack=0; float Timestamp=0; Reader.SerializeBits(&Ack,1); Reader<<Timestamp;
                        if (!Reader.IsError() && !Ack) { bWireResponseSeen=true; DelayedWireTimestamp=Timestamp; }
                    });
                    DisconnectedConnection->LowLevelSendDel.BindLambda([this](void* Data,int32 Count,bool& Block) {
                        if (!bWireResponseSeen || !DelayedWirePacket.IsEmpty()) return;
                        DelayedWireBits=Count*8;
                        DelayedWirePacket.Append(static_cast<uint8*>(Data),Count);
                        Block=true;
                    });
                    LifecycleAuthority->AddActorWorldOffset(FVector(0,20,0),true);
                    SM->ForceClientAdjustment();
                    return false;
                }
                if (bDelayWire && DelayedWirePacket.IsEmpty()) { SM->ForceClientAdjustment(); return false; }
                if (bDelayWire)
                {
                    ServerWorld->GetNetDriver()->SendRPCDel.Unbind();
                    DisconnectedConnection->LowLevelSendDel.Unbind();
                }
                TestRunner->AddInfo(FString::Printf(TEXT("RealDisconnect OldConnection=%s ClientConnection=%s OldPawn=%s ActorChannel=%s Time=%.6f CombatActorId=%llu Application=%s ServerSourceId=%u LocalSourceId=%u SavedTimestamp=%.6f ClockEntry=%d ActiveRMSCount=%d"),
                    *DisconnectedConnection->GetPathName(),*Connection->GetPathName(),*LifecycleAuthority->GetPathName(),
                    *GetNameSafe(Connection->FindActorChannelRef(LifecycleOwner.Get())),S.World->GetTimeSeconds(),
                    ServerWorld->GetSubsystem<UVelrathCombatClockSubsystem>()->GetCombatActorId(LifecycleAuthority.Get()),
                    *Source->ApplicationId.ToString(),ServerSource->LocalID,Source->LocalID,Move->TimeStamp,
                    ServerWorld->GetSubsystem<UVelrathCombatClockSubsystem>()->HasKnockbackControlForTest(LifecycleAuthority.Get()),M->CountKnockbackSourcesForTest()));
                ReconnectContext=GEngine->GetWorldContextFromWorldChecked(S.World).ContextHandle;
                DisconnectedOwnerMovement=LifecycleOwner->GetVelrathCharacterMovement();
                LifecycleOwner.Reset(); // Client travel must be free to collect the old world.
                Connection->Close();
                return true;
            }
            return false;
        }).UntilServer(TEXT("Native transport logout and server cleanup"),[this](FControlNetworkState& S) {
            return !S.World->GetNetDriver()->ClientConnections.Contains(DisconnectedConnection.Get()) && LifecycleAuthority->bEndPlayObservedForTest;
        }).ThenServer(TEXT("Disconnect leaves no RMS clock entry or retired GAS"),[this](FControlNetworkState& S) {
            ASSERT_THAT(AreEqual(1,TransportLogouts));
            ASSERT_THAT(IsTrue(DisconnectedConnection->GetConnectionState()==USOCK_Closed));
            ASSERT_THAT(IsFalse(IsValid(DisconnectedController.Get())));
            ASSERT_THAT(IsTrue(LifecycleAuthority->IsAbilitySystemRetired()));
            ASSERT_THAT(AreEqual(0,DisconnectedMovement->CountKnockbackSourcesForTest()));
            ASSERT_THAT(IsFalse(S.World->GetSubsystem<UVelrathCombatClockSubsystem>()->HasKnockbackControlForTest(LifecycleAuthority.Get())));
            ASSERT_THAT(IsNull(DisconnectedConnection->FindActorChannelRef(LifecycleAuthority.Get())));
            ASSERT_THAT(IsFalse(DisconnectedOwnerMovement.IsValid() && DisconnectedOwnerMovement->HasValidData()));
            ASSERT_THAT(AreEqual(1,S.World->GetNetDriver()->ClientConnections.Num()));
            ASSERT_THAT(IsTrue(S.ClientConnections[1]->GetConnectionState()==USOCK_Open));
            ASSERT_THAT(IsNotNull(S.ClientConnections[1]->PlayerController->GetPawn()));
            TestRunner->AddInfo(FString::Printf(TEXT("RealDisconnect CleanupTime=%.6f ConnectionClosed=1 PawnEndPlay=1 RMS=0 ClockEntry=0 RemoteOpen=1"),S.World->GetTimeSeconds()));
       }).UntilServer(TEXT("Reconnect through native client travel and Login"),[this](FControlNetworkState& S) {
            if (!bReconnectTransport) return true;
            if (!bReconnectRequested)
            {
                for (const auto& Context : GEngine->GetWorldContexts())
                {
                    if (Context.ContextHandle!=ReconnectContext || !Context.World()) continue;
                    GEngine->SetClientTravel(Context.World(),*FString::Printf(TEXT("127.0.0.1:%d"),S.World->GetNetDriver()->GetLocalAddr()->GetPort()),TRAVEL_Absolute);
                    bReconnectRequested=true;
                    break;
                }
                return false;
            }
            for (UNetConnection* C : S.World->GetNetDriver()->ClientConnections)
            {
                if (C==DisconnectedConnection.Get() || C==S.ClientConnections[1] || C->GetConnectionState()!=USOCK_Open || !C->PlayerController) continue;
                auto* P=Cast<AVelrathCharacter>(C->PlayerController->GetPawn());
                if (!P || !P->AreDefaultAttributesInitialized()) continue;
                P->SetActorLocation(FVector(1000,0,500));
                P->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
                P->GetCharacterMovement()->GravityScale=0;
                ReconnectedPawn=P; ReconnectedConnection=C;
                return true;
            }
            return false;
        }).UntilServer(TEXT("Reconnect fresh owner and remote replication"),[this](FControlNetworkState& S) {
            if (!bReconnectTransport) return true;
            auto* P=ReconnectedPawn.Get();
            if (!P) return false;
            UWorld* OwnerWorld=nullptr;
            for (const auto& Context : GEngine->GetWorldContexts())
                if (Context.ContextHandle==ReconnectContext) OwnerWorld=Context.World();
            if (!OwnerWorld || OwnerWorld->GetNetMode()!=NM_Client) return false;
            const int32 Id=P->GetPlayerState()->GetPlayerId();
            auto* Owner=ControlPawn(OwnerWorld,Id); auto* Remote=ControlPawn(ClientWorlds[1],Id);
            if (!Owner || !Remote || !Owner->GetController() || Owner->GetController()->GetPawn()!=Owner) return false;
            Owner->GetCharacterMovement()->GravityScale=0;
            Remote->GetCharacterMovement()->GravityScale=0;
            for (auto* Pawn : {P,Owner,Remote})
            {
                if (!Pawn->GetAbilitySystemComponent()->AbilityActorInfo.IsValid()) return false;
                if (!this->Assert.AreEqual(0,Pawn->GetVelrathCharacterMovement()->CountKnockbackSourcesForTest())) return true;
                if (!this->Assert.IsFalse(Pawn->GetVelrathCharacterMovement()->GetLastEndedKnockbackForTest().IsValid())) return true;
                if (!this->Assert.IsFalse(Pawn->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Life_Dead))) return true;
            }
            if (!this->Assert.IsTrue(P!=LifecycleAuthority.Get())) return true;
            if (!this->Assert.IsTrue(P->GetAbilitySystemComponent()!=DisconnectedASC.Get())) return true;
            if (!this->Assert.IsFalse(S.World->GetSubsystem<UVelrathCombatClockSubsystem>()->HasKnockbackControlForTest(P))) return true;
            TestRunner->AddInfo(FString::Printf(TEXT("RealReconnect NewConnection=%s NewPawn=%s CombatActorId=%llu OwnerPossessed=1 OwnerRemoteRMS=0 OldPawnEndPlay=%d Time=%.6f"),
                *ReconnectedConnection->GetPathName(),*P->GetPathName(),S.World->GetSubsystem<UVelrathCombatClockSubsystem>()->GetCombatActorId(P),
                LifecycleAuthority->bEndPlayObservedForTest,S.World->GetTimeSeconds()));
            if (!this->Assert.AreEqual(1,TransportPostLogins)) return true;
            ReconnectMovementStart=P->GetActorLocation();
            return true;
        }).ThenServer(TEXT("Release captured socket datagram after old channel cleanup"),[this](FControlNetworkState& S) {
            if (!bDelayWire) return;
            ASSERT_THAT(IsTrue(DelayedWireBits>0 && bWireResponseSeen));
            ASSERT_THAT(IsNull(DisconnectedConnection->FindActorChannelRef(LifecycleAuthority.Get())));
            ASSERT_THAT(IsFalse(OldClientDriver.IsValid()));
            ASSERT_THAT(IsTrue(ReconnectedConnection->GetRemoteAddr()->GetPort()!=OldWireAddress->GetPort()));
            auto* Driver=Cast<UIpNetDriver>(S.World->GetNetDriver());
            ASSERT_THAT(IsNotNull(Driver));
            int32 BytesSent=0;
            ASSERT_THAT(IsTrue(Driver->GetSocket()->SendTo(DelayedWirePacket.GetData(),DelayedWirePacket.Num(),BytesSent,*OldWireAddress)));
            ASSERT_THAT(AreEqual(DelayedWirePacket.Num(),BytesSent));
            WireReleaseTime=S.World->GetTimeSeconds();
            TestRunner->AddInfo(FString::Printf(TEXT("ClosedChannelWire NOT_APPLICABLE OriginalEndpointDestroyed=1 NewEndpointDistinct=1 OldActorChannelAbsent=1 ResponseTimestamp=%.6f PacketBits=%d ReleaseTime=%.6f"),DelayedWireTimestamp,DelayedWireBits,WireReleaseTime));
        }).UntilServer(TEXT("Reconnect native owner movement reaches server and remote"),[this](FControlNetworkState& S) {
            if (!bReconnectTransport) return true;
            UWorld* W=nullptr;
            for (const auto& Context : GEngine->GetWorldContexts()) if (Context.ContextHandle==ReconnectContext) W=Context.World();
            if (!W || !ReconnectedPawn.IsValid()) return false;
            auto* P=ReconnectedPawn.Get();
            auto* Owner=ControlPawn(W,P->GetPlayerState()->GetPlayerId());
            auto* Remote=ControlPawn(ClientWorlds[1],P->GetPlayerState()->GetPlayerId());
            if (!Owner || !Remote) return false;
            if (P->GetActorLocation().X-ReconnectMovementStart.X<30. || (bDelayWire && S.World->GetTimeSeconds()<WireReleaseTime+.5))
            {
                Owner->AddMovementInput(FVector::ForwardVector,1.f);
                return false;
            }
            if (FVector::Dist(P->GetActorLocation(),Remote->GetActorLocation())>10.) return false;
            if (P->GetVelrathCharacterMovement()->CountKnockbackSourcesForTest()!=0 || Owner->GetVelrathCharacterMovement()->CountKnockbackSourcesForTest()!=0)
                TestRunner->AddError(TEXT("Reconnect resurrected old RMS during movement"));
            TestRunner->AddInfo(TEXT("RealReconnect NativeMovement=1 RemoteConvergenceWithin10cm=1 RMS=0"));
            return true;
        });
    }
    TEST_METHOD(KnockbackReplacementCorrectionA) { RunReplacementCorrection(0); }
    TEST_METHOD(KnockbackReplacementCorrectionB) { RunReplacementCorrection(1); }
    TEST_METHOD(KnockbackReplacementCorrectionC) { RunReplacementCorrection(2); }
    TEST_METHOD(KnockbackReplacementCorrectionD) { RunReplacementCorrection(3); }
    void RunReplacementCorrection(int32 Sequence)
    {
        LifecycleSequence=Sequence;
        Network.UntilServer(TEXT("Lifecycle server and two actual connections"), [this](FControlNetworkState& S) {
            if (S.ClientConnections.Num()!=2 || !S.World->GetNetDriver()) return false;
            auto* P=Cast<AVelrathCharacter>(S.ClientConnections[0]->PlayerController->GetPawn());
            if (!P || !P->AreDefaultAttributesInitialized()) return false;
            ServerWorld=S.World; Recipient=P->GetPlayerState()->GetPlayerId();
            LifecycleAuthority.Reset(P);
            P->SetActorLocation(FVector(1000,0,500));
            P->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
            P->GetCharacterMovement()->GravityScale=0;
            LifecycleOldId=S.World->GetSubsystem<UVelrathCombatClockSubsystem>()->GetCombatActorId(P);
            return true;
        }).UntilClients(TEXT("Lifecycle owner ready and response gate armed"), [this](FControlNetworkState& S) {
            auto* P=ControlPawn(S.World,Recipient);
            if (!P || FMath::Abs(P->GetActorLocation().X-1000.)>1.) return false;
            P->GetCharacterMovement()->GravityScale=0;
            ClientWorlds[S.ClientIndex]=S.World;
            if (S.ClientIndex==0)
            {
                if (!P->GetController()) return false;
                LifecycleOwner.Reset(P);
                P->bHoldMovementResponsesForTest=true;
                P->bManualResponseReleaseForTest=true;
                P->bSelectReplayCorrectionForTest=true;
                P->GetVelrathCharacterMovement()->ReplayScenarioForTest=FString::Printf(TEXT("Replacement%c"),TEXT('A')+LifecycleSequence);
            }
            return true;
        }).ThenServer(TEXT("Lifecycle authoritative admission"), [this](FControlNetworkState& S) {
            auto* P=LifecycleAuthority.Get();
            auto* Source=Cast<AVelrathCharacter>(S.ClientConnections[1]->PlayerController->GetPawn());
            Source->SetActorLocation(P->GetActorLocation()-FVector(300,0,0));
            auto* Clock=S.World->GetSubsystem<UVelrathCombatClockSubsystem>();
            ASSERT_THAT(IsTrue(Clock->QueueControlIntent(Source,P,Clock->GetClockEpoch(),Clock->GetCurrentTick()+1,
                Clock->AllocateActionInstanceId(),VelrathGameplayTags::Effect_Knockback)));
        }).UntilClient(TEXT("Hold genuine correction and source-bearing unacked moves"),0,[this](FControlNetworkState& S) {
            auto* ServerM=LifecycleAuthority->GetVelrathCharacterMovement();
            auto* P=LifecycleOwner.Get(); auto* M=P->GetVelrathCharacterMovement();
            if (!ServerM->IsKnockbackActive() || !M->IsKnockbackActive()) return false;
            if (!bObserved)
            {
                bObserved=true;
                LifecycleAuthority->AddActorWorldOffset(FVector(0,20,0),true);
                auto Source=StaticCastSharedPtr<FVelrathKnockbackSource>(ServerM->GetRootMotionSource(TEXT("VelrathKnockback")));
                ServerApplication=Source->ApplicationId;
                LifecycleServerSource=Source->LocalID;
                TestRunner->AddInfo(FString::Printf(TEXT("LifecycleCreate Scenario=%c OldPawn=%s CombatActorId=%llu Application=%s ServerSourceId=%u"),
                    TEXT('A')+LifecycleSequence,*LifecycleAuthority->GetPathName(),LifecycleOldId,*ServerApplication.ToString(),Source->LocalID));
            }
            ServerM->ForceClientAdjustment();
            auto OwnerSource=StaticCastSharedPtr<FVelrathKnockbackSource>(M->GetRootMotionSource(TEXT("VelrathKnockback")));
            if (!OwnerSource || OwnerSource->ApplicationId!=ServerApplication) return false;
            LifecycleOwnerSource=OwnerSource->LocalID;
            auto* Data=static_cast<FNetworkPredictionData_Client_Character*>(M->GetPredictionData_Client());
            int32 SourceMoves=0;
            for (const auto& Move : Data->SavedMoves) if (Move->SavedRootMotion.HasActiveRootMotionSources()) ++SourceMoves;
            bool Correction=false;
            for (auto& Bits : P->MovementResponsesForTest)
            {
                FBitReader Reader(reinterpret_cast<uint8*>(Bits.DataBits.GetData()),Bits.DataBits.Num());
                uint8 Ack=0; float Timestamp=0; Reader.SerializeBits(&Ack,1); Reader<<Timestamp;
                if (!Reader.IsError() && !Ack) Correction=true;
            }
            return SourceMoves>=2 && Correction;
        }).UntilClient(TEXT("A releases before retirement and observes native active replay"),0,[this](FControlNetworkState& S) {
            if (LifecycleSequence!=0) return true;
            auto* P=LifecycleOwner.Get(); auto* M=P->GetVelrathCharacterMovement();
            if (!bLifecycleReleased)
            {
                P->ReleaseMovementResponsesForTest(); bLifecycleReleased=P->bReleasedReplayCorrectionForTest;
            }
            return bLifecycleReleased && M->ActiveKnockbackCorrectionsForTest>0;
        }).ThenServer(TEXT("Authoritative Dead ends application before retirement"),[this](FControlNetworkState& S) {
            auto* P=LifecycleAuthority.Get(); auto* Clock=S.World->GetSubsystem<UVelrathCombatClockSubsystem>();
            for (auto* Pawn : {P,LifecycleOwner.Get()})
            {
                auto Source=StaticCastSharedPtr<FVelrathKnockbackSource>(Pawn->GetCharacterMovement()->GetRootMotionSource(TEXT("VelrathKnockback")));
                if (Source)
                {
                    ASSERT_THAT(IsTrue(Source->Travel<=150.01));
                    ASSERT_THAT(IsTrue(Source->ApplicationId==ServerApplication));
                    ASSERT_THAT(AreEqual(1,Pawn->GetVelrathCharacterMovement()->CountKnockbackSourcesForTest()));
                    TestRunner->AddInfo(FString::Printf(TEXT("LifecycleTravel Pawn=%s Travel=%.6f XYZ=%s Application=%s LocalID=%u"),
                        *Pawn->GetPathName(),Source->Travel,*Pawn->GetActorLocation().ToString(),*Source->ApplicationId.ToString(),Source->LocalID));
                }
            }
            ASSERT_THAT(IsTrue(P->EnterDeadState()));
            ASSERT_THAT(IsFalse(P->GetVelrathCharacterMovement()->IsKnockbackActive()));
            ASSERT_THAT(IsFalse(Clock->HasKnockbackControlForTest(P)));
            if (LifecycleSequence==0)
                ASSERT_THAT(IsTrue(LifecycleOwner->GetVelrathCharacterMovement()->HasSourceMappingForTest(LifecycleServerSource,LifecycleOwnerSource)));
            TestRunner->AddInfo(FString::Printf(TEXT("LifecycleDead Tick=%llu Pawn=%s Sources=%d Entry=%d"),Clock->GetCurrentTick(),*P->GetPathName(),P->GetVelrathCharacterMovement()->CountKnockbackSourcesForTest(),Clock->HasKnockbackControlForTest(P)));
        }).UntilClient(TEXT("Actual owner ClientEnd received"),0,[this](FControlNetworkState& S) {
            return LifecycleOwner->GetVelrathCharacterMovement()->GetLastEndedKnockbackForTest()==ServerApplication;
        }).UntilClient(TEXT("D releases after termination while native replay is possible"),0,[this](FControlNetworkState& S) {
            if (LifecycleSequence!=3) return true;
            auto* P=LifecycleOwner.Get(); auto* M=P->GetVelrathCharacterMovement();
            if (!bLifecycleReleased) { P->ReleaseMovementResponsesForTest(); bLifecycleReleased=P->bReleasedReplayCorrectionForTest; }
            if (M->ActualStaleMovesForTest>0 && !M->HasSourceMappingForTest(LifecycleServerSource,LifecycleOwnerSource)) TestRunner->AddError(TEXT("D native source ID mapping missing"));
            return bLifecycleReleased && M->ActualStaleMovesForTest>0;
        }).ThenServer(TEXT("Retire old server pawn; B/C deliver to original client Actor"),[this](FControlNetworkState& S) {
            auto* Old=LifecycleAuthority.Get(); auto* Clock=S.World->GetSubsystem<UVelrathCombatClockSubsystem>();
            APlayerController* PC=S.ClientConnections[0]->PlayerController;
            PC->UnPossess(); Old->Destroy();
            ASSERT_THAT(IsTrue(Old->IsAbilitySystemRetired()));
            ASSERT_THAT(IsTrue(Old->bEndPlayObservedForTest));
            ASSERT_THAT(IsFalse(Clock->HasKnockbackControlForTest(Old)));
            TestRunner->AddInfo(FString::Printf(TEXT("LifecycleRetirement Tick=%llu OldPawn=%s OwnerStillValid=%d OwnerEndPlay=%d"),
                Clock->GetCurrentTick(),*Old->GetPathName(),IsValid(LifecycleOwner.Get()),LifecycleOwner->bEndPlayObservedForTest));
            if (LifecycleSequence==2) SpawnLifecycleReplacement(S);
            if (LifecycleSequence==1 || LifecycleSequence==2)
            {
                auto* Owner=LifecycleOwner.Get(); auto* M=Owner->GetVelrathCharacterMovement();
                ASSERT_THAT(IsTrue(IsValid(Owner)));
                ASSERT_THAT(IsFalse(Owner->bEndPlayObservedForTest));
                const int32 Before=M->ReceivedCorrectionsForTest;
                Owner->ReleaseMovementResponsesForTest();
                ASSERT_THAT(IsTrue(Owner->bReleasedReplayCorrectionForTest));
                ASSERT_THAT(AreEqual(Before+1,M->ReceivedCorrectionsForTest));
                ASSERT_THAT(IsTrue(M->HasSourceMappingForTest(LifecycleServerSource,LifecycleOwnerSource)));
                ASSERT_THAT(AreEqual(0,M->CountKnockbackSourcesForTest()));
                TestRunner->AddInfo(FString::Printf(TEXT("LifecycleDelayed Scenario=%c OriginalTarget=%s NewServerPawn=%s Sources=%d Entry=%d"),
                    TEXT('A')+LifecycleSequence,*Owner->GetPathName(),*GetNameSafe(PC->GetPawn()),M->CountKnockbackSourcesForTest(),Clock->HasKnockbackControlForTest(Old)));
            }
            if (LifecycleSequence!=2) SpawnLifecycleReplacement(S);
            EndTime=S.World->GetTimeSeconds()+.75;
        }).UntilClients(TEXT("New pawn possession replicates; old channel closes"),[this](FControlNetworkState& S) {
            auto* P=ControlPawn(S.World,Recipient);
            if (!P || P==LifecycleOwner.Get() || !P->GetAbilitySystemComponent()->AbilityActorInfo.IsValid()) return false;
            if (S.ClientIndex==0 && (!P->GetController() || P->GetController()->GetPawn()!=P)) return false;
            return ServerWorld->GetTimeSeconds()>=EndTime;
        }).ThenClients(TEXT("Separate new CMC/GAS and native old EndPlay evidence"),[this](FControlNetworkState& S) {
            auto* P=ControlPawn(S.World,Recipient); auto* M=P->GetVelrathCharacterMovement();
            ASSERT_THAT(AreEqual(0,M->CountKnockbackSourcesForTest()));
            ASSERT_THAT(IsFalse(M->GetLastEndedKnockbackForTest().IsValid()));
            ASSERT_THAT(IsFalse(P->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Life_Dead)));
            ASSERT_THAT(AreEqual(0,M->ReceivedSourceCorrectionsForTest));
            if (S.ClientIndex==0)
            {
                auto* OldM=LifecycleOwner->GetVelrathCharacterMovement();
                ASSERT_THAT(IsTrue(LifecycleOwner->bEndPlayObservedForTest));
                ASSERT_THAT(IsFalse(OldM->HasValidData()));
                ASSERT_THAT(IsTrue(OldM->ReceivedSourceCorrectionsForTest>0));
                ASSERT_THAT(AreEqual(0,OldM->ReplayViolationsForTest));
                ASSERT_THAT(AreEqual(0,OldM->CountKnockbackSourcesForTest()));
                if (LifecycleSequence==3) ASSERT_THAT(IsTrue(OldM->ActualStaleMovesForTest>0));
                for (const auto& Row : OldM->MoveProvenanceForTest) TestRunner->AddInfo(Row);
                TestRunner->AddInfo(FString::Printf(TEXT("LifecycleSeparation NewPawn=%s OldPawn=%s OldEndPlay=%d OldSourceResponses=%d OldStaleMoves=%d"),
                    *P->GetPathName(),*LifecycleOwner->GetPathName(),LifecycleOwner->bEndPlayObservedForTest,OldM->ReceivedSourceCorrectionsForTest,OldM->ActualStaleMovesForTest));
                TestRunner->AddInfo(FString::Printf(TEXT("LifecycleAfterDestruction OldValid=%d OldCMCValidData=%d NewControllerPawn=%s (no dispatch or replay invoked on destroyed Actor)"),
                    IsValid(LifecycleOwner.Get()),OldM->HasValidData(),*GetNameSafe(P->GetController()->GetPawn())));
            }
        }).ThenServer(TEXT("New movement start"),[this](FControlNetworkState& S) {
            ServerStart=ControlPawn(S.World,Recipient)->GetActorLocation(); EndTime=S.World->GetTimeSeconds()+.5;
        }).UntilClient(TEXT("New owner normal movement"),0,[this](FControlNetworkState& S) {
            ControlPawn(S.World,Recipient)->AddMovementInput(FVector::ForwardVector);
            return ServerWorld->GetTimeSeconds()>=EndTime;
        }).ThenServer(TEXT("New movement and clean clock"),[this](FControlNetworkState& S) {
            auto* P=ControlPawn(S.World,Recipient);
            ASSERT_THAT(IsTrue(FVector::Dist2D(ServerStart,P->GetActorLocation())>1.));
            ASSERT_THAT(IsFalse(S.World->GetSubsystem<UVelrathCombatClockSubsystem>()->HasKnockbackControlForTest(P)));
        });
    }
    void SpawnLifecycleReplacement(FControlNetworkState& S)
    {
        APlayerController* PC=S.ClientConnections[0]->PlayerController;
        S.World->GetAuthGameMode()->RestartPlayerAtTransform(PC,FTransform(FVector(1000,0,300)));
        auto* P=Cast<AVelrathCharacter>(PC->GetPawn());
        if (!P) { TestRunner->AddError(TEXT("GameMode replacement absent")); return; }
        auto* Clock=S.World->GetSubsystem<UVelrathCombatClockSubsystem>();
        if (Clock->GetCombatActorId(P)==LifecycleOldId || P->GetAbilitySystemComponent()==LifecycleAuthority->GetAbilitySystemComponent()) TestRunner->AddError(TEXT("Replacement lifetime reused"));
        TestRunner->AddInfo(FString::Printf(TEXT("LifecyclePossession Tick=%llu NewPawn=%s CombatActorId=%llu Sources=%d Entry=%d"),
            Clock->GetCurrentTick(),*P->GetPathName(),Clock->GetCombatActorId(P),P->GetVelrathCharacterMovement()->CountKnockbackSourcesForTest(),Clock->HasKnockbackControlForTest(P)));
    }
    TEST_METHOD(KnockbackRetirementRespawn)
    {
        Network.UntilServer(TEXT("Admit Knockback before replacement"), [this](FControlNetworkState& S) {
            if (S.ClientConnections.Num()!=2) return false;
            auto* P=Cast<AVelrathCharacter>(S.ClientConnections[0]->PlayerController->GetPawn());
            auto* Source=Cast<AVelrathCharacter>(S.ClientConnections[1]->PlayerController->GetPawn());
            if (!P || !Source || !P->AreDefaultAttributesInitialized()) return false;
            Recipient=P->GetPlayerState()->GetPlayerId();
            P->SetActorLocation(FVector(1000,0,500));
            P->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
            P->GetCharacterMovement()->GravityScale=0;
            return true;
        }).UntilClients(TEXT("Replacement clients have initialized pawn"), [this](FControlNetworkState& S) {
            auto* P=ControlPawn(S.World,Recipient);
            if (!P || FMath::Abs(P->GetActorLocation().X-1000.)>1.) return false;
            P->GetCharacterMovement()->GravityScale=0;
            return P && P->GetAbilitySystemComponent()->AbilityActorInfo.IsValid() && (S.ClientIndex!=0 || P->GetController()!=nullptr);
        }).ThenServer(TEXT("Queue replacement Knockback after clients are ready"), [this](FControlNetworkState& S) {
            auto* P=Cast<AVelrathCharacter>(S.ClientConnections[0]->PlayerController->GetPawn());
            auto* Source=Cast<AVelrathCharacter>(S.ClientConnections[1]->PlayerController->GetPawn());
            auto* Clock=S.World->GetSubsystem<UVelrathCombatClockSubsystem>();
            Source->SetActorLocation(P->GetActorLocation()-FVector(300,0,0));
            ASSERT_THAT(IsTrue(Clock->QueueControlIntent(Source,P,Clock->GetClockEpoch(),Clock->GetCurrentTick()+1,
                Clock->AllocateActionInstanceId(),VelrathGameplayTags::Effect_Knockback)));
        }).UntilClient(TEXT("Owner records real source-bearing SavedMoves before retirement"), 0, [this](FControlNetworkState& S) {
            auto* P=ControlPawn(S.World,Recipient);
            if (!P || !P->GetVelrathCharacterMovement()->IsKnockbackActive()) return false;
            auto* M=P->GetVelrathCharacterMovement();
            auto* Data=static_cast<FNetworkPredictionData_Client_Character*>(M->GetPredictionData_Client());
            for (const auto& Move : Data->SavedMoves)
                if (Move->SavedRootMotion.HasActiveRootMotionSources())
                {
                    TestRunner->AddInfo(FString::Printf(TEXT("Replacement OwnerOldPawn=%s SavedTimestamp=%.6f Sources=%d"),
                        *P->GetPathName(),Move->TimeStamp,M->CountKnockbackSourcesForTest()));
                    return true;
                }
            return false;
        }).UntilServer(TEXT("Retire active pawn and GameMode restart"), [this](FControlNetworkState& S) {
            APlayerController* PC=S.ClientConnections[0]->PlayerController;
            auto* Old=Cast<AVelrathCharacter>(PC->GetPawn());
            auto* M=Old->GetVelrathCharacterMovement();
            if (!M->IsKnockbackActive()) return false;
            auto* Clock=S.World->GetSubsystem<UVelrathCombatClockSubsystem>();
            if (!Clock->HasKnockbackControlForTest(Old)) return false;
            auto* OldASC=Old->GetAbilitySystemComponent();
            // Same-pawn real controller unpossess/possess retains application and deadline.
            auto RMS=StaticCastSharedPtr<FVelrathKnockbackSource>(M->GetRootMotionSource(TEXT("VelrathKnockback")));
            PC->UnPossess(); PC->Possess(Old);
            if (RMS!=M->GetRootMotionSource(TEXT("VelrathKnockback"))) TestRunner->AddError(TEXT("Repossession replaced RMS"));
            TestRunner->AddInfo(FString::Printf(TEXT("Replacement OldPawn=%s CombatActorId=%llu Application=%s ServerSourceId=%u RetirementTime=%.6f"),
                *Old->GetPathName(),Clock->GetCombatActorId(Old),*RMS->ApplicationId.ToString(),RMS->LocalID,S.World->GetTimeSeconds()));
            if (!Old->EnterDeadState()) TestRunner->AddError(TEXT("Old pawn did not enter ordinary Dead lifecycle"));
            PC->UnPossess(); Old->Destroy();
            if (M->IsKnockbackActive() || Clock->HasKnockbackControlForTest(Old)) TestRunner->AddError(TEXT("Retirement retained RMS/clock ownership"));
            S.World->GetAuthGameMode()->RestartPlayerAtTransform(PC,FTransform(FVector(1000,0,300)));
            auto* New=Cast<AVelrathCharacter>(PC->GetPawn());
            if (!New || New==Old || New->GetAbilitySystemComponent()==OldASC) TestRunner->AddError(TEXT("GameMode did not create fresh pawn/ASC"));
            if (New && (New->GetVelrathCharacterMovement()->IsKnockbackActive() || Clock->HasKnockbackControlForTest(New))) TestRunner->AddError(TEXT("Replacement inherited Knockback"));
            if (New && New->GetVelrathCharacterMovement()->GetLastEndedKnockbackForTest().IsValid()) TestRunner->AddError(TEXT("Replacement inherited termination identity"));
            if (New) TestRunner->AddInfo(FString::Printf(TEXT("Replacement NewPawn=%s CombatActorId=%llu PossessionTime=%.6f Sources=%d"),
                *New->GetPathName(),Clock->GetCombatActorId(New),S.World->GetTimeSeconds(),New->GetVelrathCharacterMovement()->CountKnockbackSourcesForTest()));
            EndTime=S.World->GetTimeSeconds()+1.; ServerWorld=S.World;
            return true;
        }).UntilClients(TEXT("Replacement replicates with no old-pawn source"), [this](FControlNetworkState& S) {
            auto* P=ControlPawn(S.World,Recipient);
            if (!P) return false;
            if (P->GetVelrathCharacterMovement()->IsKnockbackActive()) TestRunner->AddError(TEXT("Client replacement inherited old application"));
            return ServerWorld->GetTimeSeconds()>=EndTime;
        }).ThenServer(TEXT("Capture replacement movement recovery start"), [this](FControlNetworkState& S) {
            ServerStart=ControlPawn(S.World,Recipient)->GetActorLocation();
            EndTime=S.World->GetTimeSeconds()+.5;
        }).UntilClient(TEXT("Replacement owner supplies ordinary movement"), 0, [this](FControlNetworkState& S) {
            ControlPawn(S.World,Recipient)->AddMovementInput(FVector::ForwardVector);
            return ServerWorld->GetTimeSeconds()>=EndTime;
        }).ThenServer(TEXT("Replacement GAS and movement recovered"), [this](FControlNetworkState& S) {
            auto* P=ControlPawn(S.World,Recipient);
            ASSERT_THAT(IsTrue(FVector::Dist2D(ServerStart,P->GetActorLocation())>1.));
            ASSERT_THAT(IsTrue(P->AreDefaultAttributesInitialized()));
            ASSERT_THAT(IsFalse(P->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Life_Dead)));
            ASSERT_THAT(AreEqual(0,P->GetVelrathCharacterMovement()->CountKnockbackSourcesForTest()));
        });
    }
    TEST_METHOD(KnockbackWallCorrection) { bForceCorrections=true; EmulatedLag=40; RunKnockback(true,true); }
    TEST_METHOD(KnockbackWallStaleReplay) { bStaleReplay=true; bForceCorrections=true; EmulatedLag=40; RunKnockback(true,true); }
    TEST_METHOD(KnockbackCapStaleReplay) { bCapReplay=true; bStaleReplay=true; bForceCorrections=true; RunKnockback(false,false); }
    TEST_METHOD(KnockbackStaleReplay) { bStaleReplay=true; bForceCorrections=true; EmulatedLag=80; RunKnockback(false,true); }
    TEST_METHOD(KnockbackForcedCorrection) { bForceCorrections=true; EmulatedLag=40; RunKnockback(false,true); }
    TEST_METHOD(KnockbackLatency) { EmulatedLag=80; RunKnockback(false,false); }
    TEST_METHOD(KnockbackPacketLoss) { EmulatedLoss=10; RunKnockback(false,false); }
    TEST_METHOD(KnockbackLatencyAndLoss) { EmulatedLag=80; EmulatedLoss=10; RunKnockback(false,false); }
    TEST_METHOD(KnockbackFreeSpace) { RunKnockback(false,false); }
    TEST_METHOD(KnockbackStationaryBase) { bPlatform=true; RunKnockback(false,false); }
    TEST_METHOD(KnockbackTranslatingBase) { bPlatform=true; bPlatformMotion=true; RunKnockback(false,false); }
    TEST_METHOD(KnockbackAlreadyTranslatingBase) { bPlatform=true; bPlatformMotion=true; bPlatformBeforeMotion=true; RunKnockback(false,false); }
    TEST_METHOD(KnockbackTranslatingBaseWall) { bPlatform=true; bPlatformMotion=true; RunKnockback(true,false); }
    TEST_METHOD(KnockbackBaseSwitch) { bPlatform=true; bBaseSwitch=true; RunKnockback(false,false); }
    TEST_METHOD(KnockbackBaseLoss) { bPlatform=true; bBaseLoss=true; RunKnockback(false,false); }
    TEST_METHOD(KnockbackFallingXYZ) { bFallingXYZ=true; bPlatform=true; bBaseLoss=true; RunKnockback(false,false); }
    TEST_METHOD(KnockbackBaseLossStaleReplay)
    {
        bPlatform=true; bBaseLoss=true; bCapReplay=true; bStaleReplay=true; bForceCorrections=true;
        RunKnockback(false,false);
    }
    TEST_METHOD(KnockbackMovingBaseStaleReplay)
    {
        bPlatform=true; bPlatformMotion=true; bCapReplay=true; bStaleReplay=true; bForceCorrections=true;
        RunKnockback(false,false);
    }
    TEST_METHOD(KnockbackBaseSwitchStaleReplay)
    {
        bPlatform=true; bBaseSwitch=true; bCapReplay=true; bStaleReplay=true; bForceCorrections=true;
        RunKnockback(false,false);
    }
    TEST_METHOD(KnockbackWorldHitch100) { WorldHitch=.1f; RunKnockback(false,false); }
    TEST_METHOD(KnockbackWorldHitch250) { WorldHitch=.25f; RunKnockback(false,false); }
    TEST_METHOD(KnockbackWorldHitch500) { WorldHitch=.5f; RunKnockback(false,false); }
    TEST_METHOD(KnockbackWorldHitch100StaleReplay) { WorldHitch=.1f; bStaleReplay=true; bForceCorrections=true; EmulatedLag=80; RunKnockback(false,true); }
    TEST_METHOD(KnockbackWorldHitch250StaleReplay) { WorldHitch=.25f; bStaleReplay=true; bForceCorrections=true; EmulatedLag=80; RunKnockback(false,true); }
    TEST_METHOD(KnockbackWorldHitch500StaleReplay) { WorldHitch=.5f; bStaleReplay=true; bForceCorrections=true; EmulatedLag=80; RunKnockback(false,true); }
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
            if (bFallingXYZ) P->GetCharacterMovement()->bNetworkAlwaysReplicateTransformUpdateTimestamp=true;
            if (bPlatform)
            {
                Platform=S.World->SpawnActor<AVelrathKnockbackTestPlatform>();
                Platform->SetActorLocation(FVector(1000,0,390));
                if (bBaseSwitch || bBaseLoss) Platform->SetActorScale3D(FVector(.075,1,1));
                if (bBaseLoss)
                {
                    // A lower landing surface allows a settled XYZ comparison after
                    // native falling; it cannot support the pawn at the original height.
                    auto* Landing=S.World->SpawnActor<AVelrathKnockbackTestPlatform>();
                    Landing->SetActorLocation(FVector(1150,0,-20));
                }
                if (bBaseSwitch)
                {
                    SecondPlatform=S.World->SpawnActor<AVelrathKnockbackTestPlatform>();
                    SecondPlatform->SetActorLocation(FVector(1150,0,390));
                    SecondPlatform->SetActorScale3D(FVector(.075,1,1));
                }
                P->GetVelrathCharacterMovement()->GravityScale=1;
            }
            return true;
        }).UntilClients(TEXT("Knockback clients ready"), [this](FControlNetworkState& S) {
            auto* P=ControlPawn(S.World,Recipient);
            if (!P || FMath::Abs(P->GetActorLocation().X-1000.)>1.) return false;
            P->GetVelrathCharacterMovement()->GravityScale=0;
            if (bPlatform)
            {
                P->GetVelrathCharacterMovement()->GravityScale=1;
                // Shape configuration is fixture data, not replicated UBoxComponent state.
                // The actor/component themselves replicate so native based-move references map.
                for (TActorIterator<AActor> It(S.World); It; ++It)
                    if (It->IsA<AVelrathKnockbackTestPlatform>())
                        if (auto* Box=Cast<UBoxComponent>(It->GetRootComponent()))
                        {
                            Box->SetBoxExtent(FVector(1000,1000,20));
                            Box->SetCollisionProfileName(TEXT("BlockAll"));
                            if (!PlatformClientsObserved.Contains(S.ClientIndex))
                            {
                                PlatformClientsObserved.Add(S.ClientIndex);
                                TestRunner->AddInfo(FString::Printf(TEXT("Platform Client=%d Location=%s Pawn=%s Base=%s"),S.ClientIndex,
                                    *It->GetActorLocation().ToString(),*P->GetActorLocation().ToString(),*GetNameSafe(P->GetMovementBase())));
                            }
                        }
                if (!P->GetMovementBase() || !P->GetMovementBase()->GetOwner()->IsA<AVelrathKnockbackTestPlatform>()) return false;
            }
            SpawnWall(S.World);
            ClientWorlds[S.ClientIndex]=S.World;
            ClientStarts[S.ClientIndex]=P->GetActorLocation();
            return true;
        }).ThenServer(TEXT("Prepare moving owner"), [this](FControlNetworkState& S) {
            EndTime=S.World->GetTimeSeconds()+.25;
            if (bPlatformBeforeMotion) CastChecked<AVelrathKnockbackTestPlatform>(Platform)->FixtureVelocity=FVector(300,0,0);
        }).UntilClient(TEXT("Owner moves before Knockback"), 0, [this](FControlNetworkState& S) {
            if (bPlatformBeforeMotion) return ServerWorld->GetTimeSeconds()>=EndTime;
            if (!bMoving) return true;
            ControlPawn(S.World,Recipient)->AddMovementInput(FVector::ForwardVector);
            return ServerWorld->GetTimeSeconds()>=EndTime;
        }).ThenClients(TEXT("Capture client start locations"), [this](FControlNetworkState& S) {
            ClientStarts[S.ClientIndex]=ControlPawn(S.World,Recipient)->GetActorLocation();
        }).ThenServer(TEXT("Confirmed authoritative RMS"), [this](FControlNetworkState& S) {
            auto* P=ControlPawn(S.World,Recipient);
            auto* OwnerMovement=ControlPawn(ClientWorlds[0],Recipient)->GetVelrathCharacterMovement();
            if (bStaleReplay && (bWall || bCapReplay)) ControlPawn(ClientWorlds[0],Recipient)->bHoldMovementResponsesForTest = true;
            ControlPawn(ClientWorlds[0],Recipient)->bSelectReplayCorrectionForTest = bCapReplay;
            OwnerMovement->ReplayScenarioForTest = bCapReplay ? TEXT("TravelCap") : bWall ? TEXT("Wall") : TEXT("FreeSpace");
            StaleReplayStart=OwnerMovement->InactiveSavedSourceReplaysForTest;
            ResurrectionStart=OwnerMovement->SourceResurrectionsForTest;
            CorrectionStart=OwnerMovement->ReplayedCorrectionsForTest;
            ActiveCorrectionStart=OwnerMovement->ActiveKnockbackCorrectionsForTest;
            FPacketSimulationSettings Settings;
            Settings.PktLag=EmulatedLag;
            Settings.PktLoss=EmulatedLoss;
            S.World->GetNetDriver()->SetPacketSimulationSettings(Settings);
            for (UWorld* ClientWorld : ClientWorlds)
                ClientWorld->GetNetDriver()->SetPacketSimulationSettings(Settings);
            for (UWorld* TestWorld : {S.World,ClientWorlds[0],ClientWorlds[1]})
            {
                ASSERT_THAT(AreEqual(EmulatedLag,TestWorld->GetNetDriver()->PacketSimulationSettings.PktLag));
                ASSERT_THAT(AreEqual(EmulatedLoss,TestWorld->GetNetDriver()->PacketSimulationSettings.PktLoss));
            }
            TestRunner->AddInfo(FString::Printf(TEXT("Emulation enabled on listen-server and both client NetDrivers: outgoing PktLag=%dms PktLoss=%d%%"),EmulatedLag,EmulatedLoss));
            ServerStart=P->GetActorLocation();
            if (bPlatform)
            {
                ASSERT_THAT(IsTrue(P->GetMovementBase()==Platform->GetRootComponent()));
                TestRunner->AddInfo(TEXT("Stationary replicated platform acquired by native floor detection; platform displacement=0"));
            }
            StartTick=S.World->GetSubsystem<UVelrathCombatClockSubsystem>()->GetCurrentTick();
            auto* Source=Cast<AVelrathCharacter>(S.ClientConnections[1]->PlayerController->GetPawn());
            Source->SetActorLocation(ServerStart-FVector(300,0,0));
            auto* Clock=S.World->GetSubsystem<UVelrathCombatClockSubsystem>();
            ASSERT_THAT(IsTrue(Clock->QueueControlIntent(Source,P,Clock->GetClockEpoch(),Clock->GetCurrentTick()+1,
                Clock->AllocateActionInstanceId(),VelrathGameplayTags::Effect_Knockback)));
            Observation=Clock->OnCombatStep().AddLambda([this,P](uint64 Tick) {
                if (bPlatform && P->GetVelrathCharacterMovement()->IsKnockbackActive())
                {
                    auto Source=StaticCastSharedPtr<FVelrathKnockbackSource>(P->GetVelrathCharacterMovement()->GetRootMotionSource(TEXT("VelrathKnockback")));
                    if (Source && !Source->Force.Equals(FVector(750,0,0),.01)) TestRunner->AddError(TEXT("Base transition changed frozen force"));
                    if ((bBaseSwitch && P->GetMovementBase()==SecondPlatform->GetRootComponent()) ||
                        (bBaseLoss && !P->GetMovementBase())) bObservedBaseTransition=true;
                }
                if (bForceCorrections && (bStaleReplay || P->GetVelrathCharacterMovement()->IsKnockbackActive()))
                    P->GetVelrathCharacterMovement()->ForceClientAdjustment();
                if (!bObserved && P->GetVelrathCharacterMovement()->IsKnockbackActive())
                {
                    bObserved=true;
                    if (bPlatform && bCapReplay)
                    {
                        // Fixture-only disagreement: matching based movement otherwise emits
                        // only good-move ACKs, so ForceClientAdjustment alone cannot prove replay.
                        // Keep this outside the measured source-travel interval; native CMC
                        // generates and transports the correction, and the existing gate holds it.
                        P->AddActorWorldOffset(FVector(0,20,0),true);
                        TestRunner->AddInfo(TEXT("Based replay fixture: authority-only 20cm lateral disagreement before travel capture"));
                    }
                    auto RMS=StaticCastSharedPtr<FVelrathKnockbackSource>(P->GetVelrathCharacterMovement()->GetRootMotionSource(TEXT("VelrathKnockback")));
                    if (RMS) {
                        ServerApplication=RMS->ApplicationId;
                        TestRunner->AddInfo(FString::Printf(TEXT("Server RMS Application=%s LocalID=%u Duration=%.3f"),*ServerApplication.ToString(),RMS->LocalID,RMS->Duration));
                    }
                    ServerStart=P->GetActorLocation();
                    if (bPlatform)
                    {
                        PlatformStart=Platform->GetActorLocation();
                        if (bPlatformMotion) CastChecked<AVelrathKnockbackTestPlatform>(Platform)->FixtureVelocity=FVector(300,0,0);
                    }
                    StartTick=Tick+1;
                    for (int32 I=0; I<2; ++I) ClientStarts[I]=ControlPawn(ClientWorlds[I],Recipient)->GetActorLocation();
                }
                else if (bObserved && !EndTick && !P->GetVelrathCharacterMovement()->IsKnockbackActive())
                {
                    EndTick=Tick;
                    if (bPlatform) CastChecked<AVelrathKnockbackTestPlatform>(Platform)->FixtureVelocity=FVector::ZeroVector;
                    ControlPawn(ClientWorlds[0],Recipient)->GetVelrathCharacterMovement()->AuthorityTerminationForTest = P->GetVelrathCharacterMovement()->PhysicalTerminationForTest;
                    bEarlyClockCleanup=Tick<StartTick+12 && !P->GetWorld()->GetSubsystem<UVelrathCombatClockSubsystem>()->HasKnockbackControlForTest(P);
                }
            });
            EndTime=S.World->GetTimeSeconds()+(bBaseLoss ? 1.5 : 1.);
            if (bFallingXYZ)
            {
                FallingObservation=FWorldDelegates::OnWorldPostActorTick.AddLambda([this](UWorld* W,ELevelTick,float) {
                    int32 Index=W==ServerWorld ? 0 : W==ClientWorlds[0] ? 1 : W==ClientWorlds[1] ? 2 : INDEX_NONE;
                    if (Index==INDEX_NONE) return;
                    auto* P=ControlPawn(W,Recipient); if (!P) return;
                    auto* M=P->GetVelrathCharacterMovement();
                    FFallingSample Sample;
                    Sample.Position=P->GetActorLocation(); Sample.Mode=M->MovementMode;
                    Sample.Replicated=P->GetReplicatedMovement().Location;
                    Sample.TransformTime=Index==0 ? M->GetServerLastTransformUpdateTimeStamp() : P->GetReplicatedServerLastTransformUpdateTimeStamp();
                    if (Index==0) Sample.MoveTime=M->GetPredictionData_Server_Character()->CurrentClientTimeStamp;
                    else if (Index==1) Sample.MoveTime=M->GetPredictionData_Client_Character()->CurrentTimeStamp;
                    FallingSamples[Index].Add(Sample);
                    if (Index==0 && Sample.Mode==MOVE_Falling)
                    {
                        if (auto* Owner=ControlPawn(ClientWorlds[0],Recipient)) FallingRawOwnerError=FMath::Max(FallingRawOwnerError,FVector::Dist(Sample.Position,Owner->GetActorLocation()));
                        if (auto* Remote=ControlPawn(ClientWorlds[1],Recipient)) FallingRawRemoteError=FMath::Max(FallingRawRemoteError,FVector::Dist(Sample.Position,Remote->GetActorLocation()));
                    }
                    auto Source=StaticCastSharedPtr<FVelrathKnockbackSource>(M->GetRootMotionSource(TEXT("VelrathKnockback")));
                    if (Source && !FMath::IsNearlyZero(Source->Force.Z)) TestRunner->AddError(TEXT("Knockback introduced vertical force"));
                    if (LastFallingMode[Index]!=Sample.Mode)
                    {
                        LastFallingMode[Index]=Sample.Mode;
                        const auto* Data=Index==2 ? M->GetPredictionData_Client_Character() : nullptr;
                        TestRunner->AddInfo(FString::Printf(TEXT("FallingPhase Role=%d XYZ=%s MeshXYZ=%s Mode=%d Base=%s Sources=%d MoveTimestamp=%.6f TransformTimestamp=%.6f SmoothingOffset=%s"),
                            Index,*Sample.Position.ToString(),*P->GetMesh()->GetComponentLocation().ToString(),Sample.Mode,*GetNameSafe(P->GetMovementBase()),M->CountKnockbackSourcesForTest(),
                            Sample.MoveTime,Sample.TransformTime,Data ? *Data->MeshTranslationOffset.ToString() : TEXT("None")));
                    }
                    if (Sample.Position.ContainsNaN() || P->GetMesh()->GetComponentLocation().ContainsNaN()) TestRunner->AddError(TEXT("Nonfinite falling presentation"));
                });
            }
            if (WorldHitch>0)
            {
                HitchStartHandle=FWorldDelegates::OnWorldTickStart.AddLambda([this](UWorld* W,ELevelTick,float Delta) {
                    if (W!=ServerWorld) return;
                    auto* Clock=W->GetSubsystem<UVelrathCombatClockSubsystem>();
                    auto* P=ControlPawn(W,Recipient);
                    if (bHitchPending)
                    {
                        bHitchPending=false; bHitchMeasured=true;
                        TestRunner->AddInfo(FString::Printf(TEXT("NetworkWorldHitch Requested=%.6f Actual=%.6f CatchUp=%llu Steps=%u Displacement=%.6f Sources=%d Entry=%d"),
                            WorldHitch,HitchActualDelta,Clock->GetCurrentTick()-HitchBeforeTick,Clock->GetLastWorldTickStepCount(),
                            (P->GetActorLocation()-HitchBeforePosition).Size2D(),P->GetVelrathCharacterMovement()->CountKnockbackSourcesForTest(),Clock->HasKnockbackControlForTest(P)));
                        if (!FMath::IsNearlyEqual(HitchActualDelta,WorldHitch,1.e-5f)) TestRunner->AddError(TEXT("Requested World hitch was not reproduced"));
                        if (Clock->GetCurrentTick()-HitchBeforeTick!=uint64(WorldHitch<.2f ? 6 : 8)) TestRunner->AddError(TEXT("Unexpected World clock catch-up"));
                    }
                    if (bHitchInjected || !bOwnerSawSource || !P->GetVelrathCharacterMovement()->IsKnockbackActive() || Delta<=0) return;
                    bHitchInjected=true;
                    HitchBeforeTick=Clock->GetCurrentTick(); HitchBeforePosition=P->GetActorLocation();
                    auto* Settings=W->GetWorldSettings();
                    PreviousDilation=Settings->TimeDilation; PreviousMaxDilation=Settings->MaxGlobalTimeDilation;
                    Settings->MaxGlobalTimeDilation=1000.f;
                    Settings->SetTimeDilation(WorldHitch/Delta);
                });
                HitchEndHandle=FWorldDelegates::OnWorldPostActorTick.AddLambda([this](UWorld* W,ELevelTick,float Delta) {
                    if (W!=ServerWorld || !bHitchInjected || bHitchMeasured || bHitchPending) return;
                    HitchActualDelta=Delta; bHitchPending=true;
                    W->GetWorldSettings()->SetTimeDilation(PreviousDilation);
                    W->GetWorldSettings()->MaxGlobalTimeDilation=PreviousMaxDilation;
                });
            }
        }).UntilClients(TEXT("Measure owner/remote convergence"), [this](FControlNetworkState& S) {
            auto* P=ControlPawn(S.World,Recipient);
            auto* Authority=ControlPawn(ServerWorld,Recipient);
            if (bMoving && S.ClientIndex==0 && ServerWorld->GetTimeSeconds()<EndTime-.8)
                P->AddMovementInput(FVector::ForwardVector);
            if (S.ClientIndex==0 && P->GetVelrathCharacterMovement()->IsKnockbackActive()) bOwnerSawSource=true;
            auto* Movement=P->GetVelrathCharacterMovement();
            if (bCapReplay && S.ClientIndex==0 && Movement->GetLastEndedKnockbackForTest().IsValid())
            {
                if (!P->bReleasedReplayCorrectionForTest) P->ReleaseMovementResponsesForTest();
                if (Movement->ActualStaleMovesForTest>0 && P->bSelectReplayCorrectionForTest)
                {
                    P->bSelectReplayCorrectionForTest=false;
                    P->ReleaseMovementResponsesForTest();
                }
            }
            MaxSourceCounts[S.ClientIndex]=FMath::Max(MaxSourceCounts[S.ClientIndex],Movement->CountKnockbackSourcesForTest());
            MaxSourceCounts[2]=FMath::Max(MaxSourceCounts[2],Authority->GetVelrathCharacterMovement()->CountKnockbackSourcesForTest());
            if (MaxSourceCounts[S.ClientIndex]>1 || MaxSourceCounts[2]>1) TestRunner->AddError(TEXT("Duplicate live Knockback sources"));
            auto RMS=StaticCastSharedPtr<FVelrathKnockbackSource>(Movement->GetRootMotionSource(TEXT("VelrathKnockback")));
            if (S.ClientIndex==0 && RMS && !ObservedOwnerLocalIds.Contains(RMS->LocalID))
            {
                ObservedOwnerLocalIds.Add(RMS->LocalID);
                TestRunner->AddInfo(FString::Printf(TEXT("Owner RMS Application=%s LocalID=%u Travel=%.6f"),*RMS->ApplicationId.ToString(),RMS->LocalID,RMS->Travel));
                if (RMS->ApplicationId!=ServerApplication) TestRunner->AddError(TEXT("Owner RMS application differs from authority"));
            }
            const double Deviation=FVector::Dist2D(P->GetActorLocation(),Authority->GetActorLocation());
            auto& MaxDeviation=S.ClientIndex==0 ? MaxOwnerDeviation : MaxRemoteDeviation;
            MaxDeviation=FMath::Max(MaxDeviation,Deviation);
            return ServerWorld->GetTimeSeconds()>=EndTime;
        }).ThenServer(TEXT("Capture authority end"), [this](FControlNetworkState& S) {
            if (bFallingXYZ)
            {
                FWorldDelegates::OnWorldPostActorTick.Remove(FallingObservation);
                int32 MatchedOwner=0,MatchedRemote=0; double OwnerError=0,RemoteError=0;
                for (const auto& Server : FallingSamples[0])
                {
                    if (Server.Mode!=MOVE_Falling) continue;
                    for (const auto& Owner : FallingSamples[1])
                        if (Owner.Mode==MOVE_Falling && FMath::IsNearlyEqual(Server.MoveTime,Owner.MoveTime,1.e-5f))
                        { ++MatchedOwner; OwnerError=FMath::Max(OwnerError,FVector::Dist(Server.Position,Owner.Position)); break; }
                    for (const auto& Remote : FallingSamples[2])
                        if (Remote.Mode==MOVE_Falling && FMath::IsNearlyEqual(Server.TransformTime,Remote.TransformTime,1.e-5f))
                        { ++MatchedRemote; RemoteError=FMath::Max(RemoteError,FVector::Dist(Server.Position,Remote.Replicated)); break; }
                }
                TestRunner->AddInfo(FString::Printf(TEXT("FallingAligned OwnerSamples=%d RemoteSamples=%d OwnerXYZError=%.6f RemoteReplicatedXYZError=%.6f"),MatchedOwner,MatchedRemote,OwnerError,RemoteError));
                TestRunner->AddInfo(FString::Printf(TEXT("FallingContemporaneous CapsuleOwnerXYZMax=%.6f CapsuleRemoteXYZMax=%.6f (different prediction/replication times; not timestamp-aligned error)"),FallingRawOwnerError,FallingRawRemoteError));
                ASSERT_THAT(IsTrue(MatchedOwner>0)); ASSERT_THAT(IsTrue(MatchedRemote>0));
                ASSERT_THAT(IsTrue(OwnerError<=10.)); ASSERT_THAT(IsTrue(RemoteError<=10.));
                for (int32 Index=0;Index<3;++Index)
                {
                    ASSERT_THAT(IsTrue(FallingSamples[Index].ContainsByPredicate([](const FFallingSample& V){return V.Mode==MOVE_Falling;})));
                    ASSERT_THAT(IsTrue(FallingSamples[Index].Last().Mode==MOVE_Walking));
                }
            }
            auto* P=ControlPawn(S.World,Recipient);
            ServerEnd=P->GetActorLocation();
            TestRunner->AddInfo(FString::Printf(TEXT("AuthorityEndpoint XYZ=%s Mode=%d Base=%s Termination=%s TerminationTravel=%.6f"),
                *ServerEnd.ToString(),int32(P->GetCharacterMovement()->MovementMode),*GetNameSafe(P->GetMovementBase()),
                *P->GetVelrathCharacterMovement()->PhysicalTerminationForTest,P->GetVelrathCharacterMovement()->TerminationTravelForTest));
            S.World->GetSubsystem<UVelrathCombatClockSubsystem>()->OnCombatStep().Remove(Observation);
            TestRunner->AddInfo(FString::Printf(TEXT("Server measurement Start=%s End=%s Travel=%.6f"),*ServerStart.ToString(),*ServerEnd.ToString(),FVector::Dist2D(ServerStart,ServerEnd)));
            for (const auto& Row : P->GetVelrathCharacterMovement()->MoveProvenanceForTest) TestRunner->AddInfo(Row);
            ASSERT_THAT(IsFalse(P->GetVelrathCharacterMovement()->IsKnockbackActive()));
            if (WorldHitch>0)
            {
                ASSERT_THAT(IsTrue(bHitchMeasured));
                ASSERT_THAT(IsFalse(S.World->GetSubsystem<UVelrathCombatClockSubsystem>()->HasKnockbackControlForTest(P)));
            }
            const FVector BaseDelta=bPlatform ? Platform->GetActorLocation()-PlatformStart : FVector::ZeroVector;
            const double OwnTravel=(ServerEnd-ServerStart-BaseDelta).Size2D();
            TestRunner->AddInfo(FString::Printf(TEXT("WorldTravel=%.6f PlatformTravel=%.6f OwnTravel=%.6f"),
                FVector::Dist2D(ServerStart,ServerEnd),BaseDelta.Size2D(),OwnTravel));
            ASSERT_THAT(IsTrue(OwnTravel<=150.01));
            if (bPlatform)
            {
                FCollisionQueryParams Params; Params.AddIgnoredActor(P);
                ASSERT_THAT(IsFalse(S.World->OverlapBlockingTestByChannel(ServerEnd,P->GetActorQuat(),ECC_Pawn,
                    FCollisionShape::MakeCapsule(P->GetCapsuleComponent()->GetScaledCapsuleRadius(),P->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()),Params)));
            }
            if (bBaseSwitch || bBaseLoss)
            {
                TestRunner->AddInfo(FString::Printf(TEXT("Native base transition during active RMS observed=%d Switch=%d Loss=%d FinalZ=%.6f"),bObservedBaseTransition,bBaseSwitch,bBaseLoss,ServerEnd.Z));
                ASSERT_THAT(IsTrue(bObservedBaseTransition));
            }
            if (bCapReplay)
            {
                ASSERT_THAT(IsFalse(S.World->GetSubsystem<UVelrathCombatClockSubsystem>()->HasKnockbackControlForTest(P)));
                ASSERT_THAT(IsTrue(P->GetVelrathCharacterMovement()->PhysicalTerminationForTest == TEXT("TravelCap")));
                ASSERT_THAT(IsTrue(FMath::IsNearlyEqual(P->GetVelrathCharacterMovement()->TerminationTravelForTest,150.,.01)));
            }
            if (bWall)
            {
                ASSERT_THAT(IsTrue(ServerEnd.X < (bForceCorrections ? 1165. : 1100.)-10.-P->GetSimpleCollisionRadius()));
                ASSERT_THAT(IsTrue(bEarlyClockCleanup));
            }
        }).ThenClients(TEXT("Report physical coordinates"), [this](FControlNetworkState& S) {
            auto* P=ControlPawn(S.World,Recipient);
            TestRunner->AddInfo(FString::Printf(TEXT("Knockback Client=%d ServerStart=%s ServerEnd=%s ClientStart=%s ClientEnd=%s HorizontalTravel=%.3f MaxServerOwnerDeviation=%.3f MaxServerRemoteDeviation=%.3f KnockbackStartTick=%llu KnockbackEndTickObservedAtCombatStep=%llu TerminationReason=%s"),
                S.ClientIndex,*ServerStart.ToString(),*ServerEnd.ToString(),*ClientStarts[S.ClientIndex].ToString(),*P->GetActorLocation().ToString(),FVector::Dist2D(ServerStart,ServerEnd),MaxOwnerDeviation,MaxRemoteDeviation,StartTick,EndTick,bCapReplay ? TEXT("TravelCap") : bWall ? TEXT("Collision") : TEXT("ClockOrCap")));
            if (S.ClientIndex==0)
            {
                auto* Movement=P->GetVelrathCharacterMovement();
                TestRunner->AddInfo(FString::Printf(TEXT("Actual owner CMC replays=%d active-Knockback replays=%d"),Movement->ReplayedCorrectionsForTest-CorrectionStart,Movement->ActiveKnockbackCorrectionsForTest-ActiveCorrectionStart));
                TestRunner->AddInfo(FString::Printf(TEXT("Inactive replay with buffered Knockback=%d SourceResurrections=%d"),Movement->InactiveSavedSourceReplaysForTest-StaleReplayStart,Movement->SourceResurrectionsForTest-ResurrectionStart));
                for (const auto& Row : Movement->MoveProvenanceForTest) TestRunner->AddInfo(Row);
                TestRunner->AddInfo(FString::Printf(TEXT("Actual individual stale moves=%d ReplayViolations=%d"), Movement->ActualStaleMovesForTest, Movement->ReplayViolationsForTest));
                ASSERT_THAT(AreEqual(0, Movement->ReplayViolationsForTest));
                if (bStaleReplay) {
                    ASSERT_THAT(IsTrue(Movement->ActualStaleMovesForTest>0));
                    ASSERT_THAT(IsTrue(Movement->InactiveSavedSourceReplaysForTest>StaleReplayStart));
                    ASSERT_THAT(AreEqual(ResurrectionStart,Movement->SourceResurrectionsForTest));
                }
                if (bStaleReplay && (bWall || bCapReplay)) {
                    ASSERT_THAT(IsTrue(P->HeldMovementResponsesForTest>0));
                } else if (bForceCorrections && !(WorldHitch>0 && bStaleReplay)) {
                    // The hitch-stale fixtures require actual post-ClientEnd replay above.
                    // A long world frame may expire the source before the first correction;
                    // active-source replay remains required by the existing correction fixtures.
                    ASSERT_THAT(IsTrue(Movement->ActiveKnockbackCorrectionsForTest>ActiveCorrectionStart));
                }
            }
            TestRunner->AddInfo(FString::Printf(TEXT("FinalDeviation Client=%d cm=%.6f MaxRMSCount=%d OwnerDistinctLocalIDs=%d"),S.ClientIndex,FVector::Dist2D(P->GetActorLocation(),ServerEnd),MaxSourceCounts[S.ClientIndex],ObservedOwnerLocalIds.Num()));
            ASSERT_THAT(AreEqual(0,P->GetVelrathCharacterMovement()->CountKnockbackSourcesForTest()));
            // Existing MovementReplication PositionTolerance is10cm; no larger tolerance introduced.
            ASSERT_THAT(IsTrue(bOwnerSawSource));
            for (const auto& Row : P->GetVelrathCharacterMovement()->MoveProvenanceForTest) TestRunner->AddInfo(Row);
            ASSERT_THAT(IsFalse(P->GetVelrathCharacterMovement()->IsKnockbackActive()));
            ASSERT_THAT(IsTrue(FVector::Dist2D(P->GetActorLocation(),ServerEnd)<=10.));
            if (bPlatform)
            {
                auto* Authority=ControlPawn(ServerWorld,Recipient);
                TestRunner->AddInfo(FString::Printf(TEXT("Presentation Client=%d XYZ=%s Mode=%d Base=%s XYZDeviation=%.6f"),
                    S.ClientIndex,*P->GetActorLocation().ToString(),int32(P->GetCharacterMovement()->MovementMode),
                    *GetNameSafe(P->GetMovementBase()),FVector::Dist(P->GetActorLocation(),ServerEnd)));
                // Falling continues between latent commands: compare with the current
                // authority position, not a frozen endpoint from an earlier frame.
                ASSERT_THAT(IsTrue(FVector::Dist(P->GetActorLocation(),Authority->GetActorLocation())<=10.));
                ASSERT_THAT(AreEqual(int32(Authority->GetCharacterMovement()->MovementMode),int32(P->GetCharacterMovement()->MovementMode)));
            }
        }).ThenServer(TEXT("Begin ordinary movement recovery"), [this](FControlNetworkState& S) {
            FPacketSimulationSettings Settings;
            S.World->GetNetDriver()->SetPacketSimulationSettings(Settings);
            for (UWorld* ClientWorld : ClientWorlds)
                ClientWorld->GetNetDriver()->SetPacketSimulationSettings(Settings);
            TestRunner->AddInfo(TEXT("Network emulation disabled on all three NetDrivers for recovery"));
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
