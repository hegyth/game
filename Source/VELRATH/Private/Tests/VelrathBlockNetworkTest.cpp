#if WITH_DEV_AUTOMATION_TESTS
#include "CQTest.h"
#include "Tests/VelrathTestGameplayAbilities.h"
#include "Components/PIENetworkComponent.h"
#include "Abilities/VelrathBlockAbility.h"
#include "Abilities/VelrathLightAttackAbility.h"
#include "Abilities/VelrathHeavyAttackAbility.h"
#include "Abilities/VELRATHGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "Attributes/VelrathAttributeSet.h"
#include "Combat/VelrathCombatClockSubsystem.h"
#include "EnhancedInputComponent.h"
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
struct FBlockNetworkState : FBasePIENetworkComponentState {};
AVelrathCharacter* BlockPawn(UWorld* W,int32 Id)
{
    for (TActorIterator<AVelrathCharacter> It(W);It;++It)
        if (It->GetPlayerState() && It->GetPlayerState()->GetPlayerId()==Id) return *It;
    return nullptr;
}
bool BlockInput(AVelrathCharacter* Pawn,ETriggerEvent Event)
{
    const auto* Input=Cast<UEnhancedInputComponent>(Pawn->InputComponent);
    if (!Input) return false;
    for (const auto& Binding : Input->GetActionEventBindings())
        if (Binding->GetAction()==Pawn->GetBlockAction() && Binding->GetTriggerEvent()==Event)
        { Binding->Execute(FInputActionInstance(Pawn->GetBlockAction()));return true; }
    return false;
}
}
NETWORK_TEST_CLASS(FVelrathBlockNetworkTest,"VELRATH.Combat.Block.Network")
{
    FPIENetworkComponent<FBlockNetworkState> Network{TestRunner,TestCommandBuilder,bInitializing};
    int32 Defender=INDEX_NONE,Attacker=INDEX_NONE;
    BEFORE_EACH()
    {
        FNetworkComponentBuilder<FBlockNetworkState>().WithClients(2).AsListenServer()
            .WithGameInstanceClass(UGameInstance::StaticClass()).WithGameMode(AVelrathGameMode::StaticClass()).Build(Network);
    }
    TEST_METHOD(SimultaneousExhaustionReplication)
    {
        Network.UntilServer(TEXT("Prepare two-client simultaneous contact scene"),[this](FBlockNetworkState& S)
        {
            if(S.ClientConnections.Num()!=2) return false;
            auto* P=Cast<AVelrathCharacter>(S.ClientConnections[0]->PlayerController->GetPawn());
            if(!P || !P->AreDefaultAttributesInitialized()) return false;
            Defender=P->GetPlayerState()->GetPlayerId();
            P->GetCharacterMovement()->DisableMovement();
            P->TeleportTo(FVector(10000,0,500),FRotator::ZeroRotator,false,true);
            return true;
        }).UntilClients(TEXT("Wait for defender and owner grants"),[this](FBlockNetworkState& S)
        {
            auto* P=BlockPawn(S.World,Defender);
            return P && (!P->IsLocallyControlled() || (P->GetAbilitySystemComponent()->FindAbilitySpecFromClass(UVelrathBlockAbility::StaticClass()) && P->InputComponent));
        }).ThenClient(TEXT("Owner presses Q for simultaneous hits"),0,[this](FBlockNetworkState& S)
        { ASSERT_THAT(IsTrue(BlockInput(BlockPawn(S.World,Defender),ETriggerEvent::Started))); })
        .UntilServer(TEXT("Resolve Light and Heavy against one positive snapshot"),[this](FBlockNetworkState& S)
        {
            auto* P=BlockPawn(S.World,Defender); auto* ASC=P->GetAbilitySystemComponent();
            auto* Spec=ASC->FindAbilitySpecFromClass(UVelrathBlockAbility::StaticClass());
            auto* Block=Spec?Cast<UVelrathBlockAbility>(Spec->GetPrimaryInstance()):nullptr;
            if(!Block || Block->GetLocalTick()<3) return false;
            auto* Clock=S.World->GetSubsystem<UVelrathCombatClockSubsystem>();
            const uint64 N=Clock->GetCurrentTick()+1;
            if(N<23) return false;
            ASC->SetNumericAttributeBase(UVelrathAttributeSet::GetStaminaAttribute(),1.f);
            ASC->SetNumericAttributeBase(UVelrathAttributeSet::GetHealthAttribute(),1000.f);
            TArray<AVelrathCharacter*> Sources;
            TArray<APlayerController*> Controllers;
            for(int32 I=0;I<2;++I)
            {
                FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                auto* A=S.World->SpawnActor<AVelrathCharacter>(P->GetClass(),FVector(10100+I*50,0,500),FRotator(0,180,0),Params);
                auto* PC=S.World->SpawnActor<APlayerController>(); PC->Possess(A);
                A->GetCharacterMovement()->DisableMovement(); Sources.Add(A); Controllers.Add(PC);
                auto* AA=A->GetAbilitySystemComponent();
                auto H=AA->GiveAbility(FGameplayAbilitySpec(I?UVelrathTimedHeavyTestAbility::StaticClass():UVelrathTimedLightTestAbility::StaticClass(),1));
                if(!AA->TryActivateAbility(H)) return false;
                auto* Action=Cast<UVelrathCombatGameplayAbility>(AA->FindAbilitySpecFromHandle(H)->GetPrimaryInstance());
                if(I) Cast<UVelrathTimedHeavyTestAbility>(Action)->BeginTimingForTest(N-22,Clock->AllocateActionInstanceId());
                else Cast<UVelrathTimedLightTestAbility>(Action)->BeginTimingForTest(N-12,Clock->AllocateActionInstanceId());
                Clock->RegisterAction(Action);
            }
            Clock->DispatchCombatTickForTest(N);
            const bool Passed=P->GetVelrathAttributeSet()->GetHealth()==911.f && P->GetVelrathAttributeSet()->GetStamina()==0.f;
            for(auto* A:Sources) A->Destroy(); for(auto* PC:Controllers) PC->Destroy();
            return Passed;
        }).UntilClients(TEXT("Both clients receive aggregate exhaustion, mitigated Health and GuardBreak"),[this](FBlockNetworkState& S)
        {
            auto* P=BlockPawn(S.World,Defender);
            return P && P->GetVelrathAttributeSet()->GetHealth()==911.f && P->GetVelrathAttributeSet()->GetStamina()==0.f &&
                P->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_GuardBreak);
        });
    }
    TEST_METHOD(HeldInputDamageReplicationAndCleanup)
    {
        Network.UntilServer(TEXT("Resolve production pawns"),[this](FBlockNetworkState& S)
        {
            if(S.ClientConnections.Num()!=2) return false;
            auto* A=Cast<AVelrathCharacter>(S.ClientConnections[0]->PlayerController->GetPawn());
            auto* B=Cast<AVelrathCharacter>(S.ClientConnections[1]->PlayerController->GetPawn());
            if(!A || !B || !A->AreStartupAbilitiesGranted() || !B->AreStartupAbilitiesGranted()) return false;
            Defender=A->GetPlayerState()->GetPlayerId();Attacker=B->GetPlayerState()->GetPlayerId();
            A->GetCharacterMovement()->DisableMovement(); B->GetCharacterMovement()->DisableMovement();
            A->TeleportTo(FVector(10000,0,500),FRotator::ZeroRotator,false,true);
            B->TeleportTo(FVector(10150,0,500),FRotator(0,180,0),false,true);
            return true;
        }).UntilClients(TEXT("Wait for owner grants and placements"),[this](FBlockNetworkState& S)
        {
            auto* A=BlockPawn(S.World,Defender);auto* B=BlockPawn(S.World,Attacker);
            if(!A || !B) return false;
            A->GetCharacterMovement()->DisableMovement();B->GetCharacterMovement()->DisableMovement();
            A->SetActorLocation(FVector(10000,0,500));A->SetActorRotation(FRotator::ZeroRotator);
            B->SetActorLocation(FVector(10150,0,500));B->SetActorRotation(FRotator(0,180,0));
            if (S.ClientIndex==1) return B->IsLocallyControlled() && B->GetAbilitySystemComponent()->AbilityActorInfo.IsValid() &&
                B->GetAbilitySystemComponent()->FindAbilitySpecFromClass(UVelrathHeavyAttackAbility::StaticClass());
            const auto* Input=Cast<UEnhancedInputComponent>(A->InputComponent);
            if (!A->IsLocallyControlled() || !Input || !A->GetAbilitySystemComponent()->AbilityActorInfo.IsValid() ||
                !A->GetAbilitySystemComponent()->FindAbilitySpecFromClass(UVelrathBlockAbility::StaticClass())) return false;
            for(const auto& Binding:Input->GetActionEventBindings())
                if(Binding->GetAction()==A->GetBlockAction() && Binding->GetTriggerEvent()==ETriggerEvent::Started) return true;
            return false;
        }).ThenClient(TEXT("Owning Enhanced Input Block Started"),0,[this](FBlockNetworkState& S)
        { ASSERT_THAT(IsTrue(BlockInput(BlockPawn(S.World,Defender),ETriggerEvent::Started))); })
        .UntilServer(TEXT("Server authorizes protection only after startup"),[this](FBlockNetworkState& S)
        {
            auto* ASC=BlockPawn(S.World,Defender)->GetAbilitySystemComponent();
            auto* Spec=ASC->FindAbilitySpecFromClass(UVelrathBlockAbility::StaticClass());
            auto* Block=Spec?Cast<UVelrathBlockAbility>(Spec->GetPrimaryInstance()):nullptr;
            if (!Block || !Block->IsCombatTimingActive() || Block->GetLocalTick()<3) return false;
            auto* Move=BlockPawn(S.World,Defender)->GetVelrathCharacterMovement();
            Move->SetWantsToSprint(true);
            return Move->GetMaxSpeed()==312.f;
        }).UntilClients(TEXT("Owner and remote see canonical Block"),[this](FBlockNetworkState& S)
        { return BlockPawn(S.World,Defender)->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Block); })
        .ThenClient(TEXT("Owner predicts Block movement while preserving Sprint"),0,[this](FBlockNetworkState& S)
        {
            auto* Move=BlockPawn(S.World,Defender)->GetVelrathCharacterMovement();
            Move->SetWantsToSprint(true);
            ASSERT_THAT(IsTrue(FMath::IsNearlyEqual(312.f,Move->GetMaxSpeed())));
        })
        .ThenClient(TEXT("Attacker owner activates Light"),1,[this](FBlockNetworkState& S)
        { ASSERT_THAT(IsTrue(BlockPawn(S.World,Attacker)->GetAbilitySystemComponent()->TryActivateAbilityByClass(UVelrathLightAttackAbility::StaticClass()))); })
        .UntilServer(TEXT("Authoritative Light block applies 35"),[this](FBlockNetworkState& S)
        { return BlockPawn(S.World,Defender)->GetVelrathAttributeSet()->GetHealth()==965.f; })
        .UntilClients(TEXT("Both clients receive blocked Health"),[this](FBlockNetworkState& S)
        { return BlockPawn(S.World,Defender)->GetVelrathAttributeSet()->GetHealth()==965.f &&
            BlockPawn(S.World,Defender)->GetVelrathAttributeSet()->GetStamina()<=77.f &&
            BlockPawn(S.World,Attacker)->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Locomotion); })
        .ThenClient(TEXT("Attacker owner activates Heavy"),1,[this](FBlockNetworkState& S)
        { ASSERT_THAT(IsTrue(BlockPawn(S.World,Attacker)->GetAbilitySystemComponent()->TryActivateAbilityByClass(UVelrathHeavyAttackAbility::StaticClass()))); })
        .UntilServer(TEXT("Authoritative Heavy block applies 54"),[this](FBlockNetworkState& S)
        { return BlockPawn(S.World,Defender)->GetVelrathAttributeSet()->GetHealth()==911.f; })
        .UntilClients(TEXT("Both clients receive cumulative Health"),[this](FBlockNetworkState& S)
        { return BlockPawn(S.World,Defender)->GetVelrathAttributeSet()->GetHealth()==911.f &&
            BlockPawn(S.World,Defender)->GetVelrathAttributeSet()->GetStamina()<=41.f; })
        .ThenClient(TEXT("Owning Enhanced Input Block Completed"),0,[this](FBlockNetworkState& S)
        { ASSERT_THAT(IsTrue(BlockInput(BlockPawn(S.World,Defender),ETriggerEvent::Completed))); })
        .UntilServer(TEXT("Release ends authoritative Block"),[this](FBlockNetworkState& S)
        { return !BlockPawn(S.World,Defender)->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Block); })
        .UntilClients(TEXT("Owner and remote converge after release"),[this](FBlockNetworkState& S)
        { return BlockPawn(S.World,Defender)->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Locomotion); })
        .ThenServer(TEXT("Start Heavy outside its Block cancel window"),[this](FBlockNetworkState& S)
        {
            auto* P=BlockPawn(S.World,Defender);
            ASSERT_THAT(IsTrue(P->GetAbilitySystemComponent()->TryActivateAbilityByClass(UVelrathHeavyAttackAbility::StaticClass())));
        })
        .ThenClient(TEXT("Owner attempts early predicted Block"),0,[this](FBlockNetworkState& S)
        { ASSERT_THAT(IsTrue(BlockInput(BlockPawn(S.World,Defender),ETriggerEvent::Started))); })
        .UntilClients(TEXT("Rejected prediction converges to Heavy without stale Block"),[this](FBlockNetworkState& S)
        {
            auto* ASC=BlockPawn(S.World,Defender)->GetAbilitySystemComponent();
            return ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_HeavyAttack) &&
                !ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Block);
        })
        .ThenServer(TEXT("Client cannot bypass authoritative Heavy cancel window"),[this](FBlockNetworkState& S)
        {
            auto* ASC=BlockPawn(S.World,Defender)->GetAbilitySystemComponent();
            ASSERT_THAT(IsFalse(ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Block)));
            ASSERT_THAT(IsTrue(ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_HeavyAttack)));
        })
        .ThenClient(TEXT("Release rejected Block intent"),0,[this](FBlockNetworkState& S)
        { ASSERT_THAT(IsTrue(BlockInput(BlockPawn(S.World,Defender),ETriggerEvent::Completed))); })
        .UntilClients(TEXT("Heavy completes before next input"),[this](FBlockNetworkState& S)
        { return BlockPawn(S.World,Defender)->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Locomotion); })
        .ThenClient(TEXT("Press and release within one frame"),0,[this](FBlockNetworkState& S)
        {
            ASSERT_THAT(IsTrue(BlockInput(BlockPawn(S.World,Defender),ETriggerEvent::Started)));
            ASSERT_THAT(IsTrue(BlockInput(BlockPawn(S.World,Defender),ETriggerEvent::Completed)));
        })
        .ThenServer(TEXT("Roundtrip barrier after quick release"),[](FBlockNetworkState&) {})
        .UntilServer(TEXT("Quick release leaves no stuck Block"),[this](FBlockNetworkState& S)
        { return !BlockPawn(S.World,Defender)->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Block); })
        .UntilClients(TEXT("Quick release converges"),[this](FBlockNetworkState& S)
        { return !BlockPawn(S.World,Defender)->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Block); })
        .ThenClient(TEXT("Block before interruption"),0,[this](FBlockNetworkState& S)
        { ASSERT_THAT(IsTrue(BlockInput(BlockPawn(S.World,Defender),ETriggerEvent::Started))); })
        .UntilServer(TEXT("Block reactivated"),[this](FBlockNetworkState& S)
        { return BlockPawn(S.World,Defender)->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Block); })
        .ThenServer(TEXT("Server interrupts Block"),[this](FBlockNetworkState& S)
        { BlockPawn(S.World,Defender)->GetAbilitySystemComponent()->CancelAllAbilities(); })
        .UntilClients(TEXT("Interruption removes owner and remote state"),[this](FBlockNetworkState& S)
        { return !BlockPawn(S.World,Defender)->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Block); })
        .ThenClient(TEXT("Release interrupted input"),0,[this](FBlockNetworkState& S)
        { ASSERT_THAT(IsTrue(BlockInput(BlockPawn(S.World,Defender),ETriggerEvent::Completed))); })
        .ThenClient(TEXT("Block for resource exhaustion"),0,[this](FBlockNetworkState& S)
        { ASSERT_THAT(IsTrue(BlockInput(BlockPawn(S.World,Defender),ETriggerEvent::Started))); })
        .UntilServer(TEXT("Wait for active guard before draining"),[this](FBlockNetworkState& S)
        {
            auto* ASC=BlockPawn(S.World,Defender)->GetAbilitySystemComponent();
            if(!ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Block)) return false;
            ASC->SetNumericAttributeBase(UVelrathAttributeSet::GetStaminaAttribute(),0.2f); return true;
        })
        .UntilClients(TEXT("Owner and remote receive exhaustion and GuardBreak"),[this](FBlockNetworkState& S)
        {
            auto* P=BlockPawn(S.World,Defender); auto* ASC=P->GetAbilitySystemComponent();
            return P->GetVelrathAttributeSet()->GetStamina()==0.f &&
                ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_GuardBreak) &&
                !ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Block);
        })
        .UntilClients(TEXT("GuardBreak expires without held Q restart"),[this](FBlockNetworkState& S)
        {
            auto* P=BlockPawn(S.World,Defender); auto* ASC=P->GetAbilitySystemComponent();
            return P->GetVelrathAttributeSet()->GetStamina()>0.f &&
                !ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Control_GuardBreak) &&
                !ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Block);
        })
        .ThenClient(TEXT("Release exhausted Q for a fresh press"),0,[this](FBlockNetworkState& S)
        { ASSERT_THAT(IsTrue(BlockInput(BlockPawn(S.World,Defender),ETriggerEvent::Completed))); })
        .ThenServer(TEXT("Restore resource for death lifecycle check"),[this](FBlockNetworkState& S)
        { BlockPawn(S.World,Defender)->GetAbilitySystemComponent()->SetNumericAttributeBase(UVelrathAttributeSet::GetStaminaAttribute(),100.f); })
        .UntilClients(TEXT("Resource restoration replicates"),[this](FBlockNetworkState& S)
        { return BlockPawn(S.World,Defender)->GetVelrathAttributeSet()->GetStamina()==100.f; })
        .ThenClient(TEXT("Block before death"),0,[this](FBlockNetworkState& S)
        { ASSERT_THAT(IsTrue(BlockInput(BlockPawn(S.World,Defender),ETriggerEvent::Started))); })
        .UntilServer(TEXT("Block active before death"),[this](FBlockNetworkState& S)
        { return BlockPawn(S.World,Defender)->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Block); })
        .ThenServer(TEXT("Death cleans Block"),[this](FBlockNetworkState& S)
        {
            auto* P=BlockPawn(S.World,Defender);
            ASSERT_THAT(IsTrue(P->EnterDeadState()));
            ASSERT_THAT(IsFalse(P->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Block)));
        })
        .UntilClients(TEXT("Death and Block cleanup replicate"),[this](FBlockNetworkState& S)
        { auto* ASC=BlockPawn(S.World,Defender)->GetAbilitySystemComponent();
          return ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Life_Dead) &&
              !ASC->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Block); })
        .ThenServer(TEXT("Retire and replace the old pawn"),[this](FBlockNetworkState& S)
        {
            auto* Old=BlockPawn(S.World,Defender);
            auto* PC=Cast<APlayerController>(Old->GetController());
            auto Class=Old->GetClass(); Old->Destroy();
            FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            auto* Replacement=S.World->SpawnActor<AVelrathCharacter>(Class,FVector(10000,500,500),FRotator::ZeroRotator,Params);
            PC->Possess(Replacement);
            ASSERT_THAT(IsFalse(Replacement->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Block)));
        })
        .UntilClients(TEXT("Replacement has fresh living state"),[this](FBlockNetworkState& S)
        { auto* P=BlockPawn(S.World,Defender);return P &&
            P->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Locomotion) &&
            !P->GetAbilitySystemComponent()->HasMatchingGameplayTag(VelrathGameplayTags::State_Combat_Block); });
    }
};
#endif
#endif
