#pragma once
#include "CoreMinimal.h"

// Clock-owned occupied integer ticks, including admitted future reservations.
// Independent from GAS handles and GuardBreak's calendar.
struct VELRATH_API FVelrathStaggerLedger
{
    TSet<uint64> Occupied;
    TArray<uint64> Events;

    void Age(uint64 Start)
    {
        Events.RemoveAll([Start](uint64 E) { return Start >= 120 && E <= Start - 120; });
        for (auto It = Occupied.CreateIterator(); It; ++It)
            if (Start >= 120 && *It <= Start - 120) It.RemoveCurrent();
    }

    // Caller groups all requests at Start first. Return admitted prefix length.
    int32 Admit(uint64 Start, int32 BaseTicks)
    {
        Age(Start);
        if (BaseTicks <= 0 || BaseTicks > 120 || Start > MAX_uint64 - 240) return 0;
        int32 Prior = 0;
        for (uint64 E : Events) if (E < Start && (Start < 120 || E > Start - 120)) ++Prior;
        const int32 Divisor = Prior == 0 ? 1 : Prior == 1 ? 2 : 4;
        const int32 Duration = (BaseTicks * 2 + Divisor) / (Divisor * 2);
        int32 Admitted = 0;
        TSet<uint64> Candidate = Occupied;
        for (int32 D = 1; D <= Duration; ++D)
        {
            Candidate.Add(Start + D - 1);
            bool bFits = true;
            const uint64 First = Start > 119 ? Start - 119 : 0;
            for (uint64 T = First; T < Start + D; ++T)
            {
                int32 Count = 0;
                for (uint64 Tick : Candidate) if (Tick >= T && Tick - T < 120) ++Count;
                if (Count > 42) { bFits = false; break; }
            }
            if (!bFits) break;
            Admitted = D;
        }
        bool bAdded = false;
        for (int32 D = 0; D < Admitted; ++D)
        {
            bAdded |= !Occupied.Contains(Start + D);
            Occupied.Add(Start + D);
        }
        if (bAdded) Events.Add(Start);
        return Admitted;
    }

    void DropReservations(uint64 FirstUnusedTick)
    {
        for (auto It = Occupied.CreateIterator(); It; ++It)
            if (*It >= FirstUnusedTick) It.RemoveCurrent();
    }
};
