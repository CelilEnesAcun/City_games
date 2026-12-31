#include "../Shared/CityEndGameUi.h"
#include "../Shared/CityGameRules.h"
#include "../Shared/CityTileData.h"

#include <cassert>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

using namespace CityGames;

namespace
{
    void VerifyEndScreenParity(const FGameState& State)
    {
        std::vector<FPlayerStandingUi> Standings;
        Standings.reserve(State.Players.size());
        for (const auto& P : State.Players)
        {
            FPlayerStandingUi Entry;
            Entry.PlayerId = P.PlayerId;
            Entry.Name = "Oyuncu " + std::to_string(P.PlayerId);
            Entry.Balance = P.Balance;
            Entry.PropertyValue = ComputeNetWorth(State, P.PlayerId) - P.Balance;
            Entry.NetWorth = ComputeNetWorth(State, P.PlayerId);
            Entry.bBankrupt = P.bBankrupt;
            Entry.bDisconnected = P.bDisconnected;
            Standings.push_back(Entry);
        }

        const auto Reason = (State.EndReason == EGameEndReason::LastPlayerStanding)
            ? EEndGameReasonUi::LastPlayerStanding
            : EEndGameReasonUi::MaxRoundsReached;

        const auto ScreenA = BuildEndGameScreen(Reason, Standings);
        const auto ScreenB = BuildEndGameScreen(Reason, Standings);
        assert(ScreenA.bShowEndScreen);
        assert(!ScreenA.bRollButtonEnabled);
        assert(ScreenA.bReturnToMenuEnabled);
        assert(ScreenA.WinnerPlayerId == State.WinnerPlayerId);
        assert(AreEndScreensIdentical(ScreenA, ScreenB));
    }

    void RunFourPlayerBaseDemo()
    {
        auto State = *MakeInitialGameState(4, 1500, 4);
        assert(DefaultBoardTiles[19].Name == "İstanbul");
        assert(DefaultBoardTiles[32].Name == "Paris");
        assert(DefaultBoardTiles[34].Name == "Londra");

        // P0 buys Kazablanka (#3, price 60)
        const auto T0 = ProcessTurn(State, FTurnInput{0, {1, 2}, true, false});
        assert(T0.bAccepted && T0.bPurchased && T0.NewTileIndex == 3);
        assert(State.Owners[3] == 0 && State.Players[0].Balance == 1440);

        // P1 lands on Kazablanka (#3) and pays rent (12) to P0
        const auto T1 = ProcessTurn(State, FTurnInput{1, {1, 2}, false, false});
        assert(T1.bAccepted && T1.bPaidRent && T1.AmountDeducted == 12 && T1.NewTileIndex == 3);
        assert(State.Players[0].Balance == 1452 && State.Players[1].Balance == 1488);

        // P2 buys İstanbul Havalimanı (#5, price 200)
        const auto T2 = ProcessTurn(State, FTurnInput{2, {2, 3}, true, false});
        assert(T2.bAccepted && T2.bPurchased && T2.NewTileIndex == 5);
        assert(State.Owners[5] == 2 && State.Players[2].Balance == 1300);

        // P3 hits GoToPenalty (#30) from #27 and is moved to PenaltyZone (#10)
        State.Players[3].TileIndex = 27;
        const auto T3 = ProcessTurn(State, FTurnInput{3, {1, 2}, false, false});
        assert(T3.bAccepted && T3.bSentToPenalty && T3.NewTileIndex == 10);
        assert(State.Players[3].TileIndex == 10 && State.Players[3].SkipTurns > 0);

        // End of demo match: parity check across clients
        assert(State.bFinished && State.EndReason == EGameEndReason::MaxRoundsReached);
        VerifyEndScreenParity(State);

        std::cout << "PASS: 4-player live-rules WorldTour demo | Winner=P" << State.WinnerPlayerId
                  << " | NetWorth=" << ComputeNetWorth(State, State.WinnerPlayerId) << '\n';
    }

    void RunFivePlayerBaseDemo()
    {
        auto State = *MakeInitialGameState(5, 1500, 5);
        const std::string_view IconicCities[5] = {"İstanbul", "Roma", "Paris", "Londra", "Tokyo"};
        const int IconicIndices[5] = {19, 18, 32, 34, 39};
        for (int i = 0; i < 5; ++i)
        {
            assert(DefaultBoardTiles[static_cast<std::size_t>(IconicIndices[i])].Name == IconicCities[i]);
        }

        // Round 1: all 5 players roll, buy, pay rent, or hit special tiles
        assert(ProcessTurn(State, FTurnInput{0, {1, 2}, true, false}).bPurchased);   // #3 Kazablanka
        assert(ProcessTurn(State, FTurnInput{1, {2, 4}, true, false}).bPurchased);   // #6 Buenos Aires
        assert(ProcessTurn(State, FTurnInput{2, {1, 3}, false, false}).bAccepted);   // #4 Gelir Vergisi
        assert(ProcessTurn(State, FTurnInput{3, {3, 4}, false, false}).bAccepted);   // #7 Şans Kartı 1
        const auto RentTurn = ProcessTurn(State, FTurnInput{4, {1, 2}, false, false}); // #3 kira -> P0
        assert(RentTurn.bPaidRent && RentTurn.AmountDeducted == 12);

        // Conclude match deterministically
        assert(State.bFinished && State.EndReason == EGameEndReason::MaxRoundsReached);
        VerifyEndScreenParity(State);

        std::cout << "PASS: 5-player live-rules WorldTour demo | Winner=P" << State.WinnerPlayerId
                  << " | NetWorth=" << ComputeNetWorth(State, State.WinnerPlayerId) << '\n';
    }
}

int main()
{
    RunFourPlayerBaseDemo();
    RunFivePlayerBaseDemo();
    return EXIT_SUCCESS;
}
