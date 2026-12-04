#include "Combat/VelrathCombatDamage.h"
#include "Abilities/VELRATHGameplayTags.h"

bool VelrathCombatDamage::Calculate(FGameplayTag AttackType, EGuard Guard, int32& OutDamage)
{
    OutDamage = 0;
    int32 Base = 0;
    if (AttackType == VelrathGameplayTags::State_Combat_LightAttack) Base = 115;
    else if (AttackType == VelrathGameplayTags::State_Combat_HeavyAttack) Base = 180;
    else return false;
    // Exact rational MVP modifiers: Attack/Defense/State = 1. Guard = 30/100 or 1.
    // One final RoundHalfUp; integer arithmetic avoids the binary representation of .30.
    switch (Guard)
    {
    case EGuard::Parried: return true;
    case EGuard::Blocked: OutDamage = (Base * 30 + 50) / 100; return true;
    case EGuard::Unguarded: OutDamage = Base; return true;
    default: return false;
    }
}

// Pure snapshot query: caller is the authoritative clock before sealing.
bool VelrathCombatDamage::ResolveBlock(const FVelrathCombatHitResult& Hit)
{
    int32 BaseDamage = 0;
    if (!Hit.Target.bBlockReady || !Calculate(Hit.AttackType, EGuard::Unguarded, BaseDamage) ||
        !FMath::IsFinite(Hit.Target.Stamina) || Hit.Target.Stamina <= 0 ||
        !FMath::IsFinite(Hit.Target.Yaw)) return false;
    const FVector Offset = Hit.Source.Geometry.Center - Hit.Target.Geometry.Center;
    if (Offset.ContainsNaN() || Offset.SizeSquared2D() <= UE_SMALL_NUMBER) return false;
    const FVector Forward = FRotator(0, Hit.Target.Yaw, 0).Vector();
    // Inclusive +/-60 degrees; tolerance covers floating-point trig at the boundary.
    return FVector::DotProduct(Forward, Offset.GetSafeNormal2D()) >= 0.5 - 1.e-9;
}
