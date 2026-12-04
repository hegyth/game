#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/VelrathCombatDamage.h"
#include "Abilities/VELRATHGameplayTags.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVelrathDamageTest, "VELRATH.Combat.Damage.Arithmetic",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVelrathDamageTest::RunTest(const FString& Parameters)
{
    using namespace VelrathCombatDamage;
    for (int32 Repeat=0; Repeat<100; ++Repeat)
    for (bool Heavy : {false, true})
    for (EGuard Guard : {EGuard::Unguarded, EGuard::Blocked, EGuard::Parried})
    {
        int32 Damage = -1;
        TestTrue(TEXT("Known arithmetic input"), Calculate(Heavy ? VelrathGameplayTags::State_Combat_HeavyAttack :
            VelrathGameplayTags::State_Combat_LightAttack, Guard, Damage));
        TestEqual(TEXT("Exact deterministic RoundHalfUp result"), Damage,
            Guard == EGuard::Parried ? 0 : Guard == EGuard::Blocked ? (Heavy ? 54 : 35) : (Heavy ? 180 : 115));
    }
    int32 InvalidDamage = 999;
    TestFalse(TEXT("Unknown attack rejected"), Calculate(FGameplayTag(), EGuard::Unguarded, InvalidDamage));
    TestEqual(TEXT("Invalid input clears output"), InvalidDamage, 0);
    TestFalse(TEXT("Invalid outcome rejected"), Calculate(VelrathGameplayTags::State_Combat_LightAttack,
        static_cast<EGuard>(255), InvalidDamage));
    return true;
}
#endif
