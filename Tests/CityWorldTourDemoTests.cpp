#include "../Shared/CityEndGameUi.h"
#include "../Shared/CityGameRules.h"
#include "../Shared/CityMonopolyEngine.h"
#include "../Shared/CityTileData.h"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

using namespace CityGames;

namespace
{
    void VerifyLiveRulesEndScreenParity(const FGameState& State)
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

    void RunFourPlayerLiveRulesDemo()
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

        assert(State.bFinished && State.EndReason == EGameEndReason::MaxRoundsReached);
        VerifyLiveRulesEndScreenParity(State);

        std::cout << "PASS: 4-player live-rules WorldTour demo | Winner=P" << State.WinnerPlayerId
                  << " | NetWorth=" << ComputeNetWorth(State, State.WinnerPlayerId) << '\n';
    }

    void RunFivePlayerLiveRulesDemo()
    {
        auto State = *MakeInitialGameState(5, 1500, 5);
        const std::string_view IconicCities[5] = {"İstanbul", "Roma", "Paris", "Londra", "Tokyo"};
        const int IconicIndices[5] = {19, 18, 32, 34, 39};
        for (int i = 0; i < 5; ++i)
        {
            assert(DefaultBoardTiles[static_cast<std::size_t>(IconicIndices[i])].Name == IconicCities[i]);
        }

        assert(ProcessTurn(State, FTurnInput{0, {1, 2}, true, false}).bPurchased);   // #3 Kazablanka
        assert(ProcessTurn(State, FTurnInput{1, {2, 4}, true, false}).bPurchased);   // #6 Buenos Aires
        assert(ProcessTurn(State, FTurnInput{2, {1, 3}, false, false}).bAccepted);   // #4 Gelir Vergisi
        assert(ProcessTurn(State, FTurnInput{3, {3, 4}, false, false}).bAccepted);   // #7 Şans Kartı 1
        const auto RentTurn = ProcessTurn(State, FTurnInput{4, {1, 2}, false, false}); // #3 kira -> P0
        assert(RentTurn.bPaidRent && RentTurn.AmountDeducted == 12);

        assert(State.bFinished && State.EndReason == EGameEndReason::MaxRoundsReached);
        VerifyLiveRulesEndScreenParity(State);

        std::cout << "PASS: 5-player live-rules WorldTour demo | Winner=P" << State.WinnerPlayerId
                  << " | NetWorth=" << ComputeNetWorth(State, State.WinnerPlayerId) << '\n';
    }

    void VerifyMonopolyEndScreenParity(
        const FMonopolyGameState& State,
        const std::array<FTileDefinition, TileCount>& Board)
    {
        const auto ScreenA = BuildMonopolyEndGameScreen(State, Board);
        const auto ScreenB = BuildMonopolyEndGameScreen(State, Board);
        assert(ScreenA.bShowEndScreen);
        assert(!ScreenA.bRollButtonEnabled);
        assert(ScreenA.bReturnToMenuEnabled);
        assert(ScreenA.WinnerPlayerId == State.WinnerPlayerId);
        assert(AreEndScreensIdentical(ScreenA, ScreenB));
    }

    void RunFourPlayerMonopolyDemo()
    {
        auto State = *MakeInitialMonopolyState(4, EBoardTheme::WorldTour, FMonopolyEconomyConfig{}, 2);
        State.Players[0].Name = "Ece";
        State.Players[1].Name = "Mert";
        State.Players[2].Name = "Deniz";
        State.Players[3].Name = "Kaan";
        const auto& Board = GetBoardTilesForTheme(EBoardTheme::WorldTour);

        assert(ProcessMonopolyTurn(State, {0, {1, 2}, true}, Board).bBoughtProperty); // P0 -> 3 Kazablanka (60)
        assert(ProcessMonopolyTurn(State, {1, {2, 3}, true}, Board).bBoughtProperty); // P1 -> 5 Istanbul Havalimani (200)
        assert(ProcessMonopolyTurn(State, {2, {1, 3}, true}, Board).bPaidTax);        // P2 -> 4 Gelir Vergisi (-200)
        assert(ProcessMonopolyTurn(State, {3, {3, 4}, true}, Board).DrawnCard.has_value()); // P3 -> 7 Sans Karti 1

        State.Owners[1] = 0;
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::House, Board).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 3, EBuildingTier::House, Board).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Apartment, Board).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 3, EBuildingTier::Apartment, Board).Status == EBuildStatus::Success);
        // 1. Turda Site/Gokdelen RED!
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Complex, Board).Status == EBuildStatus::HighTierLockedOnFirstRound);

        // Tur 2: P0 baslangictan gecip Site ve Gokdelen kurar.
        State.Players[0].TileIndex = 39;
        State.ActivePlayerSlot = 0;
        const auto Wrap = ProcessMonopolyTurn(State, {0, {1, 1}, false}, Board);
        assert(Wrap.bPassedStart && State.Players[0].CompletedLaps >= 1);
        State.RoundNumber = 2;
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Complex, Board).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 3, EBuildingTier::Complex, Board).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Skyscraper, Board).Status == EBuildStatus::Success);
        assert(ComputeTileRent(State, 1, Board) == 140);

        State.RoundNumber = State.MaxRounds + 1;
        EvaluateMonopolyGameEnd(State, Board);
        assert(State.bFinished && State.EndReason == EGameEndReason::MaxRoundsReached);
        VerifyMonopolyEndScreenParity(State, Board);

        std::cout << "PASS: 4-player Monopoly WorldTour demo | Winner=P" << State.WinnerPlayerId
                  << " | NetWorth=" << ComputeMonopolyNetWorth64(State, State.WinnerPlayerId, Board) << '\n';
    }

    void RunFivePlayerMonopolyDemo()
    {
        auto State = *MakeInitialMonopolyState(5, EBoardTheme::WorldTour, FMonopolyEconomyConfig{}, 2);
        State.Players[0].Name = "Ali";
        State.Players[1].Name = "Ayse";
        State.Players[2].Name = "Deniz";
        State.Players[3].Name = "Ece";
        State.Players[4].Name = "Mert";
        const auto& Board = GetBoardTilesForTheme(EBoardTheme::WorldTour);

        State.Owners[19] = 0; // Istanbul
        State.Owners[18] = 1; // Roma
        State.Owners[32] = 2; // Paris
        State.Owners[34] = 3; // Londra
        State.Owners[39] = 4; // Tokyo

        const auto Air = ProcessMonopolyTurn(State, {0, {2, 3}, true}, Board);
        assert(Air.bBoughtProperty && Air.NewTileIndex == 5);
        const auto Com = ProcessMonopolyTurn(State, {1, {1, 1}, true}, Board);
        assert(Com.DrawnCard.has_value());
        State.Players[1].TileIndex = 0;
        State.ActivePlayerSlot = 2;
        const auto RentAir = ProcessMonopolyTurn(State, {2, {2, 3}, false}, Board);
        assert(RentAir.bPaidRent && RentAir.AmountDeducted == 25);

        State.Owners[12] = 0;
        State.Owners[28] = 0;
        assert(ComputeTileRent(State, 12, Board) == 50);

        State.Players[4].TileIndex = 27;
        State.ActivePlayerSlot = 4;
        const auto ToJail = ProcessMonopolyTurn(State, {4, {1, 2}, false}, Board);
        assert(ToJail.bSentToJail && State.Players[4].TileIndex == 10 && State.Players[4].bInJail);

        State.RoundNumber = State.MaxRounds + 1;
        EvaluateMonopolyGameEnd(State, Board);
        assert(State.bFinished && State.EndReason == EGameEndReason::MaxRoundsReached);
        VerifyMonopolyEndScreenParity(State, Board);

        std::cout << "PASS: 5-player Monopoly WorldTour demo | Winner=P" << State.WinnerPlayerId
                  << " | NetWorth=" << ComputeMonopolyNetWorth64(State, State.WinnerPlayerId, Board) << '\n';
    }
}

int main()
{
    RunFourPlayerLiveRulesDemo();
    RunFivePlayerLiveRulesDemo();
    RunFourPlayerMonopolyDemo();
    RunFivePlayerMonopolyDemo();
    return EXIT_SUCCESS;
}
