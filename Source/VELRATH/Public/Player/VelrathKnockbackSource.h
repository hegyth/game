#pragma once

#include "CoreMinimal.h"
#include "GameFramework/RootMotionSource.h"
#include "VelrathKnockbackSource.generated.h"

// Physical state travels with CMC's cloned/serialized SavedRootMotion, never a pawn-side counter.
USTRUCT()
struct VELRATH_API FVelrathKnockbackSource : public FRootMotionSource_ConstantForce
{
    GENERATED_BODY()
    FGuid ApplicationId;
    double Travel = 0.;
    bool bBlocked = false;
    virtual FRootMotionSource* Clone() const override { return new FVelrathKnockbackSource(*this); }
    virtual UScriptStruct* GetScriptStruct() const override { return StaticStruct(); }
    virtual bool Matches(const FRootMotionSource* Other) const override
    {
        return FRootMotionSource_ConstantForce::Matches(Other) &&
            ApplicationId == static_cast<const FVelrathKnockbackSource*>(Other)->ApplicationId;
    }
    virtual bool MatchesAndHasSameState(const FRootMotionSource* Other) const override
    {
        return FRootMotionSource_ConstantForce::MatchesAndHasSameState(Other) &&
            Travel == static_cast<const FVelrathKnockbackSource*>(Other)->Travel &&
            bBlocked == static_cast<const FVelrathKnockbackSource*>(Other)->bBlocked;
    }
    virtual bool UpdateStateFrom(const FRootMotionSource* Other, bool bCatchup = false) override
    {
        if (!FRootMotionSource_ConstantForce::UpdateStateFrom(Other, bCatchup)) return false;
        const auto* State = static_cast<const FVelrathKnockbackSource*>(Other);
        Travel = State->Travel;
        bBlocked = State->bBlocked;
        return true;
    }
    virtual bool NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bSuccess) override
    {
        if (!FRootMotionSource_ConstantForce::NetSerialize(Ar, Map, bSuccess)) return false;
        Ar << ApplicationId;
        Ar << Travel;
        Ar << bBlocked;
        bSuccess = !Ar.IsError() && FMath::IsFinite(Travel) && Travel >= 0. && Travel <= 150.;
        return bSuccess;
    }
};
template<> struct TStructOpsTypeTraits<FVelrathKnockbackSource> : TStructOpsTypeTraitsBase2<FVelrathKnockbackSource>
{
    enum { WithNetSerializer = true, WithCopy = true };
};
