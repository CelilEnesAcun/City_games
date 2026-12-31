#include "../Shared/CityMonopolyEngine.h"

#include <cassert>
#include <cstdlib>
#include <iostream>

using namespace CityGames;

namespace
{
    void TestThemesAndPrices()
    {
        for (const EBoardTheme Theme : {EBoardTheme::WorldTour, EBoardTheme::Europe, EBoardTheme::Turkey})
        {
            const auto& Board = GetBoardTilesForTheme(Theme);
            assert(ValidateTileDefinitions(Board).bValid);
            const auto ScheduleCity = ComputeBuildingPriceSchedule(Board[19]); // Group 4, price 200
            assert(ScheduleCity.LandPrice == 200);
            assert(ScheduleCity.HousePrice == 100);
            assert(ScheduleCity.ApartmentPrice == 150);
            assert(ScheduleCity.ComplexPrice == 200);
            assert(ScheduleCity.SkyscraperPrice == 300);

            // Airports and Beaches cannot have building schedules.
            assert(ComputeBuildingPriceSchedule(Board[5]).HousePrice == 0);
            assert(ComputeBuildingPriceSchedule(Board[12]).HousePrice == 0);
            assert(ComputeBuildingPriceSchedule(Board[0]).HousePrice == 0);
        }
    }

    void TestAirportAndBeachRentScaling()
    {
        auto State = *MakeInitialMonopolyState(2, EBoardTheme::WorldTour);
        State.Owners[5] = 0;
        assert(ComputeTileRent(State, 5) == 25);
        State.Owners[15] = 0;
        assert(ComputeTileRent(State, 5) == 50);
        State.Owners[25] = 0;
        assert(ComputeTileRent(State, 5) == 100);
        State.Owners[35] = 0;
        assert(ComputeTileRent(State, 5) == 200);

        State.Owners[12] = 1;
        assert(ComputeTileRent(State, 12) == 20);
        State.Owners[28] = 1;
        assert(ComputeTileRent(State, 12) == 50);
    }

    void TestBuildingProgressionAndFirstRoundLock()
    {
        auto State = *MakeInitialMonopolyState(2, EBoardTheme::WorldTour);
        State.Players[0].Balance = 5000;
        // Player 0 owns full Group 1 (tiles 1 & 3).
        State.Owners[1] = 0;
        State.Owners[3] = 0;

        // Round 1, Lap 0: House & Apartment allowed sequentially on both tiles.
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Apartment).Status == EBuildStatus::CannotSkipTier);
        assert(TryUpgradeProperty(State, 0, 5, EBuildingTier::House).Status == EBuildStatus::NotBuildableTile);
        assert(TryUpgradeProperty(State, 0, 12, EBuildingTier::House).Status == EBuildStatus::NotBuildableTile);
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::House).Status == EBuildStatus::Success);
        // Even-building rule blocks Apartment on tile 1 while tile 3 is still Land.
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Apartment).Status == EBuildStatus::ViolatesEvenBuildingRule);
        assert(TryUpgradeProperty(State, 0, 3, EBuildingTier::House).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Apartment).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 3, EBuildingTier::Apartment).Status == EBuildStatus::Success);

        // First-round lock blocks Site (Complex) & Skyscraper!
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Complex).Status == EBuildStatus::HighTierLockedOnFirstRound);
        State.RoundNumber = 2;
        // Still locked while CompletedLaps == 0!
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Complex).Status == EBuildStatus::HighTierLockedOnFirstRound);
        State.Players[0].CompletedLaps = 1;

        // Unlocked after passing Start AND Round >= 2!
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Complex).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 3, EBuildingTier::Complex).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Skyscraper).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 1).Status == EBuildStatus::MaxTierReached);

        // Rent reflects Skyscraper (16x BaseRent = 160 on Kahire).
        assert(ComputeTileRent(State, 1) == 160);
        // Bankruptcy/release resets building tiers and invested costs.
        ReleaseMonopolyPlayerProperties(State, 0);
        assert(State.Owners[1] == UnownedTile);
        assert(State.BuildingTiers[1] == EBuildingTier::Land);
        assert(State.InvestedBuildingCost[1] == 0);
    }

    void TestHighTierRequiresFullGroup()
    {
        auto State = *MakeInitialMonopolyState(2, EBoardTheme::Europe);
        State.Players[0].Balance = 5000;
        State.Players[0].CompletedLaps = 2;
        State.RoundNumber = 3;
        State.Owners[1] = 0; // Owns only Belgrad, not Sofya (3).

        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::House).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Apartment).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Complex).Status == EBuildStatus::RequiresFullGroup);
    }

    void TestCardsWrapAndJail()
    {
        auto State = *MakeInitialMonopolyState(2, EBoardTheme::Turkey);
        State.Players[0].TileIndex = 2;
        // Force Chance card #6 ("3 Kare Geri Git") -> wraps 2 -> 39!
        State.NextChanceIndex = 6;
        const auto Back = DrawAndApplyCard(State, 0, ECardDeck::Chance, TurkeyBoardTiles);
        assert(Back.bApplied && Back.NewTileIndex == 39 && !Back.bPassedStart);

        // Force Chance card #3 ("Kodese Gir!") -> tile 10, bInJail=true, no Start bonus.
        const int BalBeforeJail = State.Players[0].Balance;
        State.NextChanceIndex = 3;
        const auto Jail = DrawAndApplyCard(State, 0, ECardDeck::Chance, TurkeyBoardTiles);
        assert(Jail.bSentToJail && State.Players[0].TileIndex == 10 && State.Players[0].bInJail);
        assert(State.Players[0].Balance == BalBeforeJail);

        // 3rd-turn forced bail when staying in jail without doubles.
        const auto T1 = ProcessMonopolyTurn(State, {0, {1, 2}, false, EJailEscapeAction::RollDoubles}, TurkeyBoardTiles);
        assert(T1.bAccepted && T1.bStayedInJail);
        State.ActivePlayerSlot = 0;
        const auto T2 = ProcessMonopolyTurn(State, {0, {2, 3}, false, EJailEscapeAction::RollDoubles}, TurkeyBoardTiles);
        assert(T2.bAccepted && T2.bStayedInJail);
        State.ActivePlayerSlot = 0;
        const auto T3 = ProcessMonopolyTurn(State, {0, {1, 2}, false, EJailEscapeAction::RollDoubles}, TurkeyBoardTiles);
        assert(T3.bAccepted && T3.bEscapedJail && !State.Players[0].bInJail && T3.NewTileIndex == 13);

        // 3 consecutive doubles send player straight to Jail.
        State.ActivePlayerSlot = 0;
        State.Players[0].TileIndex = 0;
        const auto D1 = ProcessMonopolyTurn(State, {0, {1, 1}, false}, TurkeyBoardTiles);
        assert(D1.bBonusTurn);
        const auto D2 = ProcessMonopolyTurn(State, {0, {2, 2}, false}, TurkeyBoardTiles);
        assert(D2.bBonusTurn);
        const auto D3 = ProcessMonopolyTurn(State, {0, {3, 3}, false}, TurkeyBoardTiles);
        assert(D3.bSentToJail && !D3.bBonusTurn && State.Players[0].bInJail && State.Players[0].TileIndex == 10);
    }

    void TestMaintenanceCardAndBankruptcy()
    {
        auto State = *MakeInitialMonopolyState(2, EBoardTheme::WorldTour);
        State.Owners[1] = 0;
        State.Owners[3] = 0;
        State.BuildingTiers[1] = EBuildingTier::House;      // 25
        State.BuildingTiers[3] = EBuildingTier::Skyscraper; // 150
        State.Players[0].Balance = 100;                     // cannot pay 175
        State.NextChanceIndex = 7;                          // Bina Bakim Ucreti
        const auto Res = DrawAndApplyCard(State, 0, ECardDeck::Chance);
        assert(Res.bBankrupted && State.Players[0].bBankrupt && State.Players[0].Balance == 0);
        assert(State.Owners[1] == UnownedTile && State.BuildingTiers[3] == EBuildingTier::Land);
    }

    void TestAuditRegressions()
    {
        // 1. AdvanceToTile(0) when already on tile 0 must NOT grant Start bonus.
        auto S1 = *MakeInitialMonopolyState(2, EBoardTheme::WorldTour);
        S1.Players[0].TileIndex = 0;
        S1.NextChanceIndex = 0;
        const int StartBal = S1.Players[0].Balance;
        const auto StayStart = DrawAndApplyCard(S1, 0, ECardDeck::Chance);
        assert(!StayStart.bPassedStart && S1.Players[0].Balance == StartBal && S1.Players[0].CompletedLaps == 0);

        // 2. Card movement resolves destination tile (Chance #1 AdvanceToNearestGroup Airport pays rent).
        auto S2 = *MakeInitialMonopolyState(2, EBoardTheme::WorldTour);
        S2.Owners[15] = 1; // Heathrow Havalimani owned by P1
        S2.Players[0].TileIndex = 4;
        S2.NextChanceIndex = 1; // En Yakin Havalimani
        const auto Turn = ProcessMonopolyTurn(S2, {0, {1, 2}, false}); // 4 -> 7 (Chance) -> 15 (Heathrow)
        assert(Turn.bAccepted && Turn.NewTileIndex == 15 && Turn.bPaidRent && Turn.AmountDeducted == 25);

        // 3. Config.bRequireFullGroupForHighTierBuildings == false is respected.
        FMonopolyEconomyConfig Relaxed{};
        Relaxed.bRequireFullGroupForHighTierBuildings = false;
        auto S3 = *MakeInitialMonopolyState(2, EBoardTheme::WorldTour, Relaxed);
        S3.Players[0].Balance = 5000;
        S3.Players[0].CompletedLaps = 1;
        S3.RoundNumber = 2;
        S3.Owners[1] = 0;
        assert(TryUpgradeProperty(S3, 0, 1, EBuildingTier::House).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(S3, 0, 1, EBuildingTier::Apartment).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(S3, 0, 1, EBuildingTier::Complex).Status == EBuildStatus::Success);

        // 4. 3rd-turn forced-bail bankruptcy clears bInJail.
        auto S4 = *MakeInitialMonopolyState(2, EBoardTheme::WorldTour);
        SendPlayerToJail(S4, S4.Players[0]);
        S4.Players[0].JailTurnsLeft = 1;
        S4.Players[0].Balance = 10; // < JailBailFee (50)
        const auto Bankr = ProcessMonopolyTurn(S4, {0, {1, 2}, false, EJailEscapeAction::RollDoubles});
        assert(Bankr.bAccepted && Bankr.bBankrupted && S4.Players[0].bBankrupt && !S4.Players[0].bInJail);
    }
}

int main()
{
    TestThemesAndPrices();
    TestAirportAndBeachRentScaling();
    TestBuildingProgressionAndFirstRoundLock();
    TestHighTierRequiresFullGroup();
    TestCardsWrapAndJail();
    TestMaintenanceCardAndBankruptcy();
    TestAuditRegressions();
    std::cout << "PASS: CityMonopolyEngine themes, 5-tier buildings, Round-1 lock, cards, jail, and bankruptcy verified.\n";
    return EXIT_SUCCESS;
}
