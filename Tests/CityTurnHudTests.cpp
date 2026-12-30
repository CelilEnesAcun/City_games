#include "../Shared/CityTurnHud.h"

#include <cstdlib>
#include <iostream>
#include <vector>

namespace
{
    using CityGames::BuildClockwiseStepPath;
    using CityGames::BuildTurnHudState;
    using CityGames::FRollDiceRequest;
    using CityGames::FTurnHudState;
    using CityGames::TileCount;
    using CityGames::TryCreateRollRequest;

    bool CheckTurnAuthority()
    {
        const FTurnHudState ActiveHud = BuildTurnHudState(1, 1, 4, false, 3, 5);
        if (!ActiveHud.bRollButtonEnabled || ActiveHud.StatusText.empty() ||
            ActiveHud.LastDie1 != 3 || ActiveHud.LastDie2 != 5)
        {
            std::cerr << "Active player HUD state mismatch\n";
            return false;
        }

        const auto ActiveReq = TryCreateRollRequest(ActiveHud);
        if (!ActiveReq || ActiveReq->RequestingPlayerId != 1 ||
            ActiveReq->TurnNumber != 4 || !ActiveReq->bAuthorized)
        {
            std::cerr << "Active player failed to create authorized roll request\n";
            return false;
        }

        const FTurnHudState WaitingHud = BuildTurnHudState(2, 1, 4, false, 2, 4);
        if (WaitingHud.bRollButtonEnabled || WaitingHud.StatusText.empty())
        {
            std::cerr << "Waiting player roll button should be disabled\n";
            return false;
        }
        if (TryCreateRollRequest(WaitingHud).has_value())
        {
            std::cerr << "Waiting player should not create roll request\n";
            return false;
        }

        const FTurnHudState InFlightHud = BuildTurnHudState(1, 1, 4, true, 3, 5);
        if (InFlightHud.bRollButtonEnabled || InFlightHud.StatusText.empty())
        {
            std::cerr << "Roll button must be disabled while dice roll is in flight\n";
            return false;
        }
        if (TryCreateRollRequest(InFlightHud).has_value())
        {
            std::cerr << "Roll request must be rejected while dice roll is in flight\n";
            return false;
        }

        const FTurnHudState InvalidLocalHud = BuildTurnHudState(-1, -1, 1, false);
        if (InvalidLocalHud.bRollButtonEnabled || TryCreateRollRequest(InvalidLocalHud).has_value())
        {
            std::cerr << "Invalid local player must not roll\n";
            return false;
        }

        FTurnHudState ForgedWaiting = WaitingHud;
        ForgedWaiting.bRollButtonEnabled = true;
        if (TryCreateRollRequest(ForgedWaiting).has_value())
        {
            std::cerr << "Forged waiting HUD must not create roll request\n";
            return false;
        }

        FTurnHudState ForgedInFlight = InFlightHud;
        ForgedInFlight.bRollButtonEnabled = true;
        if (TryCreateRollRequest(ForgedInFlight).has_value())
        {
            std::cerr << "Forged in-flight HUD must not create roll request\n";
            return false;
        }

        const FTurnHudState ZeroTurnHud = BuildTurnHudState(1, 1, 0, false, 3, 5);
        if (ZeroTurnHud.bRollButtonEnabled || ZeroTurnHud.StatusText.empty() ||
            TryCreateRollRequest(ZeroTurnHud).has_value())
        {
            std::cerr << "TurnNumber 0 must disable roll and reject request\n";
            return false;
        }
        FTurnHudState ForgedZeroTurn = ZeroTurnHud;
        ForgedZeroTurn.bRollButtonEnabled = true;
        if (TryCreateRollRequest(ForgedZeroTurn).has_value())
        {
            std::cerr << "Forged TurnNumber 0 HUD must not create roll request\n";
            return false;
        }

        const FTurnHudState NegTurnHud = BuildTurnHudState(1, 1, -5, false, 3, 5);
        if (NegTurnHud.bRollButtonEnabled || NegTurnHud.StatusText.empty() ||
            TryCreateRollRequest(NegTurnHud).has_value())
        {
            std::cerr << "TurnNumber -5 must disable roll and reject request\n";
            return false;
        }
        FTurnHudState ForgedNegTurn = NegTurnHud;
        ForgedNegTurn.bRollButtonEnabled = true;
        if (TryCreateRollRequest(ForgedNegTurn).has_value())
        {
            std::cerr << "Forged TurnNumber -5 HUD must not create roll request\n";
            return false;
        }

        const FTurnHudState InvalidDice1 = BuildTurnHudState(1, 1, 4, false, 0, 7);
        const FTurnHudState InvalidDice2 = BuildTurnHudState(1, 1, 4, false, 99, -1);
        if (InvalidDice1.LastDie1 != 0 || InvalidDice1.LastDie2 != 0 ||
            InvalidDice2.LastDie1 != 0 || InvalidDice2.LastDie2 != 0)
        {
            std::cerr << "Invalid dice values must be reset to 0, 0\n";
            return false;
        }

        return true;
    }

    bool CheckPath(int FromTile, int TargetTile, const std::vector<int>& Expected)
    {
        const std::vector<int> Actual = BuildClockwiseStepPath(FromTile, TargetTile);
        if (Actual != Expected)
        {
            std::cerr << "Unexpected path from " << FromTile << " to " << TargetTile << '\n';
            return false;
        }
        return true;
    }

    bool CheckPaths()
    {
        return CheckPath(39, 1, {0, 1}) &&
               CheckPath(38, 2, {39, 0, 1, 2}) &&
               CheckPath(0, 5, {1, 2, 3, 4, 5}) &&
               CheckPath(5, 5, {}) &&
               CheckPath(-1, 2, {}) &&
               CheckPath(0, TileCount, {}) &&
               CheckPath(TileCount, 0, {}) &&
               CheckPath(2, -1, {});
    }
}

int main()
{
    if (!CheckTurnAuthority() || !CheckPaths())
    {
        return EXIT_FAILURE;
    }

    std::cout << "PASS: FU3 turn HUD authority, roll request gating, and 39->0->1 step path verified.\n";
    return EXIT_SUCCESS;
}
