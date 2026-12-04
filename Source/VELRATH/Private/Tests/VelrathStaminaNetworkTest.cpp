#if WITH_DEV_AUTOMATION_TESTS
#include "CQTest.h"
#include "Components/PIENetworkComponent.h"
#include "Combat/VelrathCombatClockSubsystem.h"
#include "Abilities/VELRATHGameplayTags.h"
#include "Attributes/VelrathAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Engine/NetConnection.h"
#include "EngineUtils.h"
#include "Game/VelrathGameMode.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Player/VelrathCharacter.h"
#if ENABLE_PIE_NETWORK_TEST
namespace
{
struct FStaminaNetworkState : FBasePIENetworkComponentState {};
AVelrathCharacter* StaminaPawn(UWorld* W,int32 Id)
{
    for(TActorIterator<AVelrathCharacter> It(W);It;++It)
        if(It->GetPlayerState() && It->GetPlayerState()->GetPlayerId()==Id && !It->IsActorBeingDestroyed()) return *It;
    return nullptr;
}
}
NETWORK_TEST_CLASS(FVelrathStaminaNetworkTest,"VELRATH.Combat.Stamina.Network")
{
    FPIENetworkComponent<FStaminaNetworkState> Network{TestRunner,TestCommandBuilder,bInitializing};
    int32 PlayerId=INDEX_NONE;
    uint64 SpendTick=0;
    BEFORE_EACH()
    {
        FNetworkComponentBuilder<FStaminaNetworkState>().WithClients(2).AsListenServer()
            .WithGameInstanceClass(UGameInstance::StaticClass()).WithGameMode(AVelrathGameMode::StaticClass()).Build(Network);
    }
    TEST_METHOD(AuthorityReplicationDelayAndReplacement)
    {
        Network.UntilServer(TEXT("Production initialized pawns and real connections"),[this](FStaminaNetworkState& S)
        {
            if(S.ClientConnections.Num()!=2 || !S.ClientConnections[0] || !S.ClientConnections[1]) return false;
            auto* P=Cast<AVelrathCharacter>(S.ClientConnections[0]->PlayerController->GetPawn());
            if(!P || !P->AreDefaultAttributesInitialized() || !P->AreStartupAbilitiesGranted()) return false;
            PlayerId=P->GetPlayerState()->GetPlayerId(); return true;
        }).UntilClients(TEXT("Both clients see startup attributes"),[this](FStaminaNetworkState& S)
        {
            auto* P=StaminaPawn(S.World,PlayerId);
            return P && P->GetVelrathAttributeSet()->GetStamina()==100.f && P->GetVelrathAttributeSet()->GetHealth()==1000.f;
        }).ThenClients(TEXT("Client spending has no authority"),[this](FStaminaNetworkState& S)
        {
            auto* C=S.World->GetSubsystem<UVelrathCombatClockSubsystem>(); int32 Actual=0;
            ASSERT_THAT(IsFalse(C->TrySpendStamina(StaminaPawn(S.World,PlayerId),C->GetClockEpoch(),1,1,100,Actual)));
        }).ThenServer(TEXT("Server spends exactly once"),[this](FStaminaNetworkState& S)
        {
            auto* P=StaminaPawn(S.World,PlayerId); auto* C=S.World->GetSubsystem<UVelrathCombatClockSubsystem>();
            SpendTick=C->GetResourceSpendTick(); int32 Actual=0;
            ASSERT_THAT(IsTrue(C->TrySpendStamina(P,C->GetClockEpoch(),SpendTick,1,200,Actual)));
            ASSERT_THAT(IsTrue(Actual==200));
            ASSERT_THAT(IsFalse(C->TrySpendStamina(P,C->GetClockEpoch(),SpendTick,1,200,Actual)));
            ASSERT_THAT(IsTrue(P->GetVelrathAttributeSet()->GetStamina()==80.f));
        }).UntilClients(TEXT("Owner and remote receive server debit during delay"),[this](FStaminaNetworkState& S)
        { return StaminaPawn(S.World,PlayerId)->GetVelrathAttributeSet()->GetStamina()==80.f; })
        .ThenServer(TEXT("Synchronous exact boundary and repossession"),[this](FStaminaNetworkState& S)
        {
            auto* P=StaminaPawn(S.World,PlayerId); auto* C=S.World->GetSubsystem<UVelrathCombatClockSubsystem>();
            auto* PC=Cast<APlayerController>(P->GetController()); PC->UnPossess(); PC->Possess(P);
            while(C->GetCurrentTick()<SpendTick+44) C->Tick(1.f/60.f);
            ASSERT_THAT(IsTrue(P->GetVelrathAttributeSet()->GetStamina()==80.f));
            C->Tick(1.f/60.f);
            ASSERT_THAT(IsTrue(FMath::IsNearlyEqual(P->GetVelrathAttributeSet()->GetStamina(),80.3f)));
            // Fill to a stable replicated endpoint using the real production clock driver.
            for(int32 I=0;I<70;++I) C->Tick(1.f/60.f);
            ASSERT_THAT(IsTrue(P->GetVelrathAttributeSet()->GetStamina()==100.f));
        }).UntilClients(TEXT("Owner and remote receive regenerated endpoint"),[this](FStaminaNetworkState& S)
        { return StaminaPawn(S.World,PlayerId)->GetVelrathAttributeSet()->GetStamina()==100.f; })
        .ThenServer(TEXT("Death freezes spending and regeneration"),[this](FStaminaNetworkState& S)
        {
            auto* P=StaminaPawn(S.World,PlayerId); auto* C=S.World->GetSubsystem<UVelrathCombatClockSubsystem>(); int32 Actual=0;
            ASSERT_THAT(IsTrue(C->TrySpendStamina(P,C->GetClockEpoch(),C->GetResourceSpendTick(),2,100,Actual)));
            P->EnterDeadState();
            for(int32 I=0;I<100;++I) C->Tick(1.f/60.f);
            ASSERT_THAT(IsTrue(P->GetVelrathAttributeSet()->GetStamina()==90.f));
            ASSERT_THAT(IsFalse(C->TrySpendStamina(P,C->GetClockEpoch(),C->GetResourceSpendTick(),3,1,Actual)));
        }).UntilClients(TEXT("Dead state and frozen resource replicate"),[this](FStaminaNetworkState& S)
        {
            auto* P=StaminaPawn(S.World,PlayerId);
            return P->GetVelrathAttributeSet()->GetStamina()==90.f &&
                P->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Life_Dead);
        }).ThenServer(TEXT("Replace retired pawn with independent lifecycle"),[this](FStaminaNetworkState& S)
        {
            auto* Old=StaminaPawn(S.World,PlayerId); auto* PC=Cast<APlayerController>(Old->GetController());
            auto Class=Old->GetClass(); Old->Destroy();
            FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            auto* P=S.World->SpawnActor<AVelrathCharacter>(Class,FVector(10000,500,500),FRotator::ZeroRotator,Params); PC->Possess(P);
            auto* C=S.World->GetSubsystem<UVelrathCombatClockSubsystem>(); uint64 Last=0;
            ASSERT_THAT(IsFalse(C->GetLastStaminaSpendTick(P,Last)));
            ASSERT_THAT(IsTrue(P->GetVelrathAttributeSet()->GetStamina()==100.f));
        }).UntilClients(TEXT("Fresh stamina, health and combat state replicate"),[this](FStaminaNetworkState& S)
        {
            auto* P=StaminaPawn(S.World,PlayerId);
            return P && P->GetVelrathAttributeSet()->GetStamina()==100.f && P->GetVelrathAttributeSet()->GetHealth()==1000.f &&
                P->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Locomotion);
        });
    }
};
#endif
#endif
