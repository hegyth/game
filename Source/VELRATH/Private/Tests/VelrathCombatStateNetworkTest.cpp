#if WITH_DEV_AUTOMATION_TESTS

#include "CQTest.h"
#include "Components/PIENetworkComponent.h"

#include "Abilities/VELRATHGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "Attributes/VelrathAttributeSet.h"
#include "Combat/VelrathCombatClockSubsystem.h"
#include "Engine/NetConnection.h"
#include "EngineUtils.h"
#include "Game/VelrathGameMode.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Player/VelrathCharacter.h"

#if ENABLE_PIE_NETWORK_TEST

namespace
{
constexpr int32 StateOwningClientIndex = 0;

struct FVelrathCombatStateNetworkState : public FBasePIENetworkComponentState
{
    AVelrathCharacter* TargetCharacter = nullptr;
};

AVelrathCharacter* ApplyStateTestDamage(UWorld& World, AVelrathCharacter* Target, int32 Amount)
{
    auto* Clock = World.GetSubsystem<UVelrathCombatClockSubsystem>();
    auto Hit = MakeShared<FVelrathCombatHitBatch>();
    Hit->ClockEpoch = Clock->GetClockEpoch(); Hit->CombatTick = Clock->GetCurrentTick()+1;
    FVelrathCombatHitResult H;
    H.Target.Actor = Target; H.Source.Actor = Target;
    H.TargetCombatId = Clock->GetCombatActorId(Target);
    Hit->Hits.Add(H);
    FVelrathCombatDamageBatch Damage;
    Damage.HitBatch = Hit; Damage.Results.Add({0,Amount});
    AVelrathCharacter* Other = nullptr;
    if (Amount == 1000 && World.GetNetMode() == NM_ListenServer)
    {
        for (TActorIterator<AVelrathCharacter> It(&World); It; ++It)
            if (*It != Target && It->GetPlayerState() && It->AreDefaultAttributesInitialized())
            { Other = *It; break; }
        if (Other)
        {
            Hit->Hits[0].Source.Actor = Other;
            FVelrathCombatHitResult Reverse;
            Reverse.Source.Actor = Target; Reverse.Target.Actor = Other;
            Reverse.TargetCombatId = Clock->GetCombatActorId(Other);
            Hit->Hits.Add(Reverse); Damage.Results.Add({1,Amount});
        }
    }
    Clock->ApplyDamageBatchForTest(Damage);
    return Other;
}

AVelrathCharacter* FindStateCharacterForPlayerId(UWorld& World, const int32 PlayerId)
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
}

NETWORK_TEST_CLASS(FVelrathCombatStateNetworkTest, "VELRATH.Combat.State.Network.Authority")
{
    FPIENetworkComponent<FVelrathCombatStateNetworkState> Network{
        TestRunner,
        TestCommandBuilder,
        bInitializing};
    int32 TargetPlayerId = INDEX_NONE;
    int32 TradePlayerId = INDEX_NONE;

    BEFORE_EACH()
    {
        FNetworkComponentBuilder<FVelrathCombatStateNetworkState>()
            .WithClients(2)
            .AsListenServer()
            .WithGameInstanceClass(UGameInstance::StaticClass())
            .WithGameMode(AVelrathGameMode::StaticClass())
            .Build(Network);
    }

    TEST_METHOD(DeadIsServerOnlyAndReplicatesToOwnerAndRemote)
    {
        Network
            .UntilServer(TEXT("Wait for target Character on listen server"),
                [this](FVelrathCombatStateNetworkState& State)
                {
                    if (State.ClientConnections.Num() != 2 ||
                        State.ClientConnections[StateOwningClientIndex] == nullptr)
                    {
                        return false;
                    }

                    const APlayerController* Controller =
                        State.ClientConnections[StateOwningClientIndex]->PlayerController;
                    State.TargetCharacter = Controller != nullptr
                        ? Cast<AVelrathCharacter>(Controller->GetPawn())
                        : nullptr;
                    if (State.TargetCharacter == nullptr || State.TargetCharacter->GetPlayerState() == nullptr)
                    {
                        return false;
                    }

                    TargetPlayerId = State.TargetCharacter->GetPlayerState()->GetPlayerId();
                    const UAbilitySystemComponent* AbilitySystem =
                        State.TargetCharacter->GetAbilitySystemComponent();
                    return TargetPlayerId != INDEX_NONE && AbilitySystem != nullptr &&
                        AbilitySystem->HasMatchingGameplayTag(
                            VelrathGameplayTags::State_Combat_Locomotion);
                })
            .UntilClients(TEXT("Wait for initial Locomotion on owner and remote"),
                [this](FVelrathCombatStateNetworkState& State)
                {
                    State.TargetCharacter = FindStateCharacterForPlayerId(*State.World, TargetPlayerId);
                    const UAbilitySystemComponent* AbilitySystem = State.TargetCharacter != nullptr
                        ? State.TargetCharacter->GetAbilitySystemComponent()
                        : nullptr;
                    return AbilitySystem != nullptr &&
                        AbilitySystem->HasMatchingGameplayTag(
                            VelrathGameplayTags::State_Combat_Locomotion) &&
                        !AbilitySystem->HasMatchingGameplayTag(VelrathGameplayTags::State_Life_Dead);
                })
            .ThenClient(TEXT("Reject client-only Dead mutation"), StateOwningClientIndex,
                [this](FVelrathCombatStateNetworkState& State)
                {
                    ASSERT_THAT(IsFalse(State.TargetCharacter->HasAuthority(),
                        TEXT("Owning-client pawn must not have authority.")));
                    ApplyStateTestDamage(*State.World, State.TargetCharacter,115);
                    ASSERT_THAT(IsTrue(State.TargetCharacter->GetVelrathAttributeSet()->GetHealth() == 1000.f));
                    ASSERT_THAT(IsFalse(State.TargetCharacter->EnterDeadState(),
                        TEXT("A client must not enter authoritative Dead.")));
                    ASSERT_THAT(IsFalse(State.TargetCharacter->GetAbilitySystemComponent()->
                            HasMatchingGameplayTag(VelrathGameplayTags::State_Life_Dead),
                        TEXT("Rejected client mutation must not add Dead locally.")));
                })
            .ThenServer(TEXT("Apply exact GAS damage on listen server"),
                [this](FVelrathCombatStateNetworkState& State)
                {
                    ApplyStateTestDamage(*State.World, State.TargetCharacter,115);
                    ASSERT_THAT(IsTrue(State.TargetCharacter->GetVelrathAttributeSet()->GetHealth() == 885.f));
                })
            .UntilClients(TEXT("Wait for exact Health on owner and remote"),
                [](FVelrathCombatStateNetworkState& State)
                {
                    return State.TargetCharacter->GetVelrathAttributeSet()->GetHealth() == 885.f;
                })
            .ThenServer(TEXT("Apply authoritative Dead exactly once"),
                [this](FVelrathCombatStateNetworkState& State)
                {
                    UAbilitySystemComponent* AbilitySystem =
                        State.TargetCharacter->GetAbilitySystemComponent();
                    ASSERT_THAT(IsTrue(State.World->GetNetMode() == NM_ListenServer,
                        TEXT("State authority CQTest must use a listen server.")));
                    auto* Other = ApplyStateTestDamage(*State.World, State.TargetCharacter,1000);
                    ASSERT_THAT(IsNotNull(Other));
                    TradePlayerId = Other->GetPlayerState()->GetPlayerId();
                    ASSERT_THAT(IsTrue(Other->GetVelrathAttributeSet()->GetHealth() == 0.f));
                    ASSERT_THAT(IsTrue(Other->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Life_Dead)));
                    ASSERT_THAT(IsTrue(State.TargetCharacter->GetVelrathAttributeSet()->GetHealth() == 0.f));
                    ASSERT_THAT(IsTrue(State.TargetCharacter->EnterDeadState(),
                        TEXT("Repeated server Dead entry must be idempotent.")));
                    ASSERT_THAT(AreEqual(1,
                        AbilitySystem->GetGameplayTagCount(VelrathGameplayTags::State_Life_Dead),
                        TEXT("Server Dead count must remain exactly one.")));
                    ASSERT_THAT(IsFalse(AbilitySystem->HasMatchingGameplayTag(
                            VelrathGameplayTags::State_Combat_Locomotion),
                        TEXT("Server Dead must suppress Locomotion.")));
                    State.TargetCharacter->ForceNetUpdate();
                })
            .UntilClients(TEXT("Wait for Dead on owner and remote"),
                [this](FVelrathCombatStateNetworkState& State)
                {
                    const UAbilitySystemComponent* AbilitySystem =
                        State.TargetCharacter->GetAbilitySystemComponent();
                    auto* Other = FindStateCharacterForPlayerId(*State.World,TradePlayerId);
                    return Other && Other->GetVelrathAttributeSet()->GetHealth() == 0.f &&
                        Other->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Life_Dead) &&
                        State.TargetCharacter->GetVelrathAttributeSet()->GetHealth() == 0.f &&
                        AbilitySystem->HasMatchingGameplayTag(VelrathGameplayTags::State_Life_Dead) &&
                        !AbilitySystem->HasMatchingGameplayTag(
                            VelrathGameplayTags::State_Combat_Locomotion);
                })
            .ThenClients(TEXT("Validate owner and remote observe authoritative state"),
                [this](FVelrathCombatStateNetworkState& State)
                {
                    const UAbilitySystemComponent* AbilitySystem =
                        State.TargetCharacter->GetAbilitySystemComponent();
                    ASSERT_THAT(IsTrue(State.World->GetNetMode() == NM_Client,
                        TEXT("Both observation worlds must be real clients.")));
                    ASSERT_THAT(IsTrue(State.World->GetNetDriver() != nullptr,
                        TEXT("State replication must use a real NetDriver.")));
                    ASSERT_THAT(IsTrue(AbilitySystem->HasMatchingGameplayTag(
                            VelrathGameplayTags::State_Life_Dead),
                        TEXT("Owner and remote must observe Dead.")));
                    ASSERT_THAT(IsFalse(AbilitySystem->HasMatchingGameplayTag(
                            VelrathGameplayTags::State_Combat_Locomotion),
                        TEXT("Owner and remote must observe Locomotion removal.")));
                });
    }
};

#endif // ENABLE_PIE_NETWORK_TEST
#endif // WITH_DEV_AUTOMATION_TESTS
