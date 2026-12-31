#include "../Shared/CityMonopolyEngine.h"

#include <cassert>
#include <cstdlib>
#include <iostream>
#include <vector>

using namespace CityGames;

namespace
{
    void VerifyEndScreenParity(const FMonopolyGameState& State, const std::array<FTileDefinition, TileCount>& Board)
    {
        const auto ScreenA = BuildMonopolyEndGameScreen(State, Board);
        const auto ScreenB = BuildMonopolyEndGameScreen(State, Board);
        assert(ScreenA.bShowEndScreen);
        assert(!ScreenA.bRollButtonEnabled);
        assert(ScreenA.bReturnToMenuEnabled);
        assert(ScreenA.WinnerPlayerId == State.WinnerPlayerId);
        assert(AreEndScreensIdentical(ScreenA, ScreenB));
    }

    void RunFourPlayerWorldTourDemo()
    {
        auto State = *MakeInitialMonopolyState(4, EBoardTheme::WorldTour, FMonopolyEconomyConfig{}, 2);
        State.Players[0].Name = "Ece";
        State.Players[1].Name = "Mert";
        State.Players[2].Name = "Deniz";
        State.Players[3].Name = "Kaan";
        const auto& Board = GetBoardTilesForTheme(EBoardTheme::WorldTour);

        // Tur 1: Alimlar, vergi, ozel kareler ve 1. tur Site/Gokdelen kilidi.
        assert(ProcessMonopolyTurn(State, {0, {1, 2}, true}, Board).bBoughtProperty); // P0 -> 3 Kazablanka (60)
        assert(ProcessMonopolyTurn(State, {1, {2, 3}, true}, Board).bBoughtProperty); // P1 -> 5 Istanbul Havalimani (200)
        assert(ProcessMonopolyTurn(State, {2, {1, 3}, true}, Board).bPaidTax);        // P2 -> 4 Gelir Vergisi (-200)
        assert(ProcessMonopolyTurn(State, {3, {3, 4}, true}, Board).DrawnCard.has_value()); // P3 -> 7 Sans Karti 1

        // P0 full Group 1 icin Kahire'ye sahip olur (simulasyon kurulumu).
        State.Owners[1] = 0;
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::House, Board).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 3, EBuildingTier::House, Board).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Apartment, Board).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 3, EBuildingTier::Apartment, Board).Status == EBuildStatus::Success);
        // 1. Turda Site/Gokdelen RED!
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Complex, Board).Status == EBuildStatus::HighTierLockedOnFirstRound);

        // Tur 2: P0 baslangictan gecip (CompletedLaps=1, RoundNumber=2) Site ve Gokdelen kurar.
        State.Players[0].TileIndex = 39; // Tokyo'dan bir sonraki adim Baslangic'tan gecer.
        State.ActivePlayerSlot = 0;
        const auto Wrap = ProcessMonopolyTurn(State, {0, {1, 1}, false}, Board); // Bonus tur (cift zar) -> kare 1 (+200)
        assert(Wrap.bPassedStart && State.Players[0].CompletedLaps >= 1);
        State.RoundNumber = 2;
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Complex, Board).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 3, EBuildingTier::Complex, Board).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Skyscraper, Board).Status == EBuildStatus::Success);
        assert(ComputeTileRent(State, 1, Board) == 160);

        // Mac sonu degerlendirmesi ve 4 istemci esitligi.
        State.RoundNumber = State.MaxRounds + 1;
        EvaluateMonopolyGameEnd(State, Board);
        assert(State.bFinished && State.EndReason == EGameEndReason::MaxRoundsReached);
        VerifyEndScreenParity(State, Board);

        std::cout << "PASS: 4-player WorldTour demo completed | Winner=P" << State.WinnerPlayerId
                  << " | NetWorth=" << ComputeMonopolyNetWorth64(State, State.WinnerPlayerId, Board) << '\n';
    }

    void RunFivePlayerWorldTourDemo()
    {
        auto State = *MakeInitialMonopolyState(5, EBoardTheme::WorldTour, FMonopolyEconomyConfig{}, 2);
        State.Players[0].Name = "Ali";
        State.Players[1].Name = "Ayse";
        State.Players[2].Name = "Deniz";
        State.Players[3].Name = "Ece";
        State.Players[4].Name = "Mert";
        const auto& Board = GetBoardTilesForTheme(EBoardTheme::WorldTour);

        // Bes ikonik sehir: Istanbul(19), Roma(18), Paris(32), Londra(34), Tokyo(39).
        State.Owners[19] = 0; // Istanbul
        State.Owners[18] = 1; // Roma
        State.Owners[32] = 2; // Paris
        State.Owners[34] = 3; // Londra
        State.Owners[39] = 4; // Tokyo

        // Havalimani (5) ve Plaj (12) alimi + kira kontrolu.
        const auto Air = ProcessMonopolyTurn(State, {0, {2, 3}, true}, Board);
        assert(Air.bBoughtProperty && Air.NewTileIndex == 5);
        const auto Com = ProcessMonopolyTurn(State, {1, {1, 1}, true}, Board); // 2 Topluluk Kasasi 1
        assert(Com.DrawnCard.has_value());
        State.Players[1].TileIndex = 0;
        State.ActivePlayerSlot = 2;
        const auto RentAir = ProcessMonopolyTurn(State, {2, {2, 3}, false}, Board); // 5 Istanbul Havalimani -> 25 kira
        assert(RentAir.bPaidRent && RentAir.AmountDeducted == 25);

        // Plaj kira kontrolu (P0 12 ve 28'e sahip).
        State.Owners[12] = 0;
        State.Owners[28] = 0;
        assert(ComputeTileRent(State, 12, Board) == 50);

        // P4 Hapishaneye Git karesine (30) dusup 10'a gonderilir.
        State.Players[4].TileIndex = 27;
        State.ActivePlayerSlot = 4;
        const auto ToJail = ProcessMonopolyTurn(State, {4, {1, 2}, false}, Board);
        assert(ToJail.bSentToJail && State.Players[4].TileIndex == 10 && State.Players[4].bInJail);

        // Beraberlikte dusuk PlayerId kazanir.
        State.RoundNumber = State.MaxRounds + 1;
        EvaluateMonopolyGameEnd(State, Board);
        assert(State.bFinished && State.EndReason == EGameEndReason::MaxRoundsReached);
        VerifyEndScreenParity(State, Board);

        std::cout << "PASS: 5-player WorldTour demo completed | Winner=P" << State.WinnerPlayerId
                  << " | NetWorth=" << ComputeMonopolyNetWorth64(State, State.WinnerPlayerId, Board) << '\n';
    }
}

int main()
{
    RunFourPlayerWorldTourDemo();
    RunFivePlayerWorldTourDemo();
    return EXIT_SUCCESS;
}
