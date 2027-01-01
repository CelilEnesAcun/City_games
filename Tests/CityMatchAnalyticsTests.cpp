#include "../Shared/CityMatchAnalytics.h"

#include <cstdlib>
#include <iostream>

namespace
{
    int Fail(const char* Msg)
    {
        std::cerr << "FAIL: " << Msg << '\n';
        return EXIT_FAILURE;
    }

    const CityGames::FAnalyticsPlayerRecord* FindPlayer(
        const CityGames::FMatchAnalyticsReport& Report,
        int PlayerId)
    {
        for (const auto& P : Report.Players)
        {
            if (P.PlayerId == PlayerId)
            {
                return &P;
            }
        }
        return nullptr;
    }
}

int main()
{
    CityGames::FMatchAnalyticsAccumulator Acc;
    CityGames::FMonopolyHudSnapshot EmptySnap{};
    {
        const auto EmptyReport = Acc.BuildReport(EmptySnap);
        if (EmptyReport.bValid || EmptyReport.MatchId != 0 || EmptyReport.TotalRentTransferred != 0)
        {
            return Fail("Empty accumulator should produce invalid report");
        }
    }

    Acc.Reset(104001);
    // Player 0: rolls (3,4)=7, (2,2)=4 (double), (3,3)=6 (double) -> most=4 (tie with 6,7 -> smallest sum 4), least=4
    Acc.RecordDiceRoll(0, 3, 4);
    Acc.RecordDiceRoll(0, 2, 2);
    Acc.RecordDiceRoll(0, 3, 3);
    // Player 1: rolls (3,4)=7, (3,4)=7, (1,2)=3 -> most=7 (2x), least=3 (1x)
    Acc.RecordDiceRoll(1, 3, 4);
    Acc.RecordDiceRoll(1, 3, 4);
    Acc.RecordDiceRoll(1, 1, 2);
    // Invalid rolls ignored
    Acc.RecordDiceRoll(-1, 2, 2);
    Acc.RecordDiceRoll(0, 0, 5);
    Acc.RecordDiceRoll(0, 7, 1);

    auto MakeEv = [](CityGames::EMonopolyVisualEventKind Kind, int P1, int P2, int Tile, int Amount) {
        CityGames::FMonopolyVisualEvent Ev{};
        Ev.Kind = Kind;
        Ev.PrimaryPlayerId = P1;
        Ev.SecondaryPlayerId = P2;
        Ev.TileIndex = Tile;
        Ev.Amount = Amount;
        return Ev;
    };

    Acc.ConsumeVisualEvent(MakeEv(CityGames::EMonopolyVisualEventKind::PawnMoved, 0, -1, 7, 7));
    Acc.ConsumeVisualEvent(MakeEv(CityGames::EMonopolyVisualEventKind::PawnMoved, 0, -1, 11, 4));
    Acc.ConsumeVisualEvent(MakeEv(CityGames::EMonopolyVisualEventKind::PawnMoved, 1, -1, 10, 10));
    Acc.ConsumeVisualEvent(MakeEv(CityGames::EMonopolyVisualEventKind::PropertyPurchased, 0, -1, 3, 120));
    Acc.ConsumeVisualEvent(MakeEv(CityGames::EMonopolyVisualEventKind::BuildingConstructed, 0, -1, 3, 100));
    Acc.ConsumeVisualEvent(MakeEv(CityGames::EMonopolyVisualEventKind::BuildingConstructed, 0, -1, 5, 150));
    Acc.ConsumeVisualEvent(MakeEv(CityGames::EMonopolyVisualEventKind::PassedStart, 0, -1, 0, 200));
    Acc.ConsumeVisualEvent(MakeEv(CityGames::EMonopolyVisualEventKind::RentPaid, 1, 0, 3, 40));
    Acc.ConsumeVisualEvent(MakeEv(CityGames::EMonopolyVisualEventKind::RentPaid, 1, 0, 5, 95));
    Acc.ConsumeVisualEvent(MakeEv(CityGames::EMonopolyVisualEventKind::RentPaid, 0, 1, 14, 25));
    Acc.ConsumeVisualEvent(MakeEv(CityGames::EMonopolyVisualEventKind::TaxPaid, 1, -1, 4, 200));
    Acc.ConsumeVisualEvent(MakeEv(CityGames::EMonopolyVisualEventKind::CardDrawn, 0, -1, 7, 50));
    Acc.ConsumeVisualEvent(MakeEv(CityGames::EMonopolyVisualEventKind::CardDrawn, 1, -1, 17, -75));
    Acc.ConsumeVisualEvent(MakeEv(CityGames::EMonopolyVisualEventKind::TeamCashTransferred, 0, 1, -1, 30));

    CityGames::FMonopolyHudSnapshot Snap{};
    Snap.WinnerPlayerId = 0;
    Snap.Players.resize(3);
    Snap.Players[0].PlayerId = 0;
    Snap.Players[0].DisplayName = "Cüneyt";
    Snap.Players[0].Balance = 1600;
    Snap.Players[0].NetWorth64 = 2200;
    Snap.Players[1].PlayerId = 1;
    Snap.Players[1].DisplayName = "Celil";
    Snap.Players[1].Balance = 900;
    Snap.Players[1].NetWorth64 = 1100;
    Snap.Players[2].PlayerId = 2;
    Snap.Players[2].DisplayName = "Deniz";
    Snap.Players[2].Balance = 0;
    Snap.Players[2].NetWorth64 = 0;
    Snap.Players[2].bBankrupt = true;

    Snap.Tiles[3].OwnerPlayerId = 0;
    Snap.Tiles[3].Tier = CityGames::EBuildingTier::House;
    Snap.Tiles[5].OwnerPlayerId = 0;
    Snap.Tiles[5].Tier = CityGames::EBuildingTier::Skyscraper;
    Snap.Tiles[14].OwnerPlayerId = 1;
    Snap.Tiles[14].Tier = CityGames::EBuildingTier::Apartment;
    Snap.Tiles[16].OwnerPlayerId = 1;
    Snap.Tiles[16].Tier = CityGames::EBuildingTier::Complex;

    const auto Report = Acc.BuildReport(Snap);
    if (!Report.bValid || Report.MatchId != 104001)
    {
        return Fail("Report validity or MatchId mismatch");
    }
    if (Report.TotalTaxPaid != 200 || Report.TotalRentTransferred != 160 || Report.TotalBuildingsBuilt != 2 || Report.TotalTilesMoved != 21)
    {
        return Fail("Global totals mismatch");
    }
    // Global dice histogram: 7->3, 3->1, 4->1, 6->1 => most=7 (3x), least=3 (1x tie-break smallest)
    if (Report.GlobalMostRolledSum != 7 || Report.GlobalMostRolledCount != 3 ||
        Report.GlobalLeastRolledSum != 3 || Report.GlobalLeastRolledCount != 1)
    {
        return Fail("Global dice most/least mismatch");
    }
    if (Report.HighestRentAmount != 95 || Report.HighestRentFromPlayerId != 1 ||
        Report.HighestRentToPlayerId != 0 || Report.HighestRentTileIndex != 5)
    {
        return Fail("Highest rent record mismatch");
    }

    const auto* P0 = FindPlayer(Report, 0);
    const auto* P1 = FindPlayer(Report, 1);
    const auto* P2 = FindPlayer(Report, 2);
    if (!P0 || !P1 || !P2)
    {
        return Fail("Missing players in report");
    }
    if (P0->FinalRank != 1 || P1->FinalRank != 2 || P2->FinalRank != 3)
    {
        return Fail("FinalRank ordering mismatch");
    }
    if (P0->PlayerNumber != 1 || P1->PlayerNumber != 2 || P2->PlayerNumber != 3)
    {
        return Fail("PlayerNumber should be 1-based");
    }
    if (P0->OwnedPropertiesCount != 2 || P0->HousesCount != 1 || P0->SkyscrapersCount != 1 ||
        P1->OwnedPropertiesCount != 2 || P1->ApartmentsCount != 1 || P1->ComplexesCount != 1)
    {
        return Fail("Building tier counts mismatch");
    }
    if (P0->DiceRollCount != 3 || P0->DoublesCount != 2 || P0->MostRolledSum != 4 || P0->LeastRolledSum != 4 ||
        P1->DiceRollCount != 3 || P1->DoublesCount != 0 || P1->MostRolledSum != 7 || P1->MostRolledCount != 2 ||
        P1->LeastRolledSum != 3 || P1->LeastRolledCount != 1)
    {
        return Fail("Per-player dice stats mismatch");
    }
    // P0 spent: 120 (buy) + 100 (build) + 150 (build) + 25 (rent) + 30 (team) = 425
    // P0 earned: 200 (start) + 40 (rent) + 95 (rent) + 50 (card) = 385
    if (P0->TotalSpent != 425 || P0->TotalEarned != 385 || P0->TotalRentPaid != 25 || P0->TotalRentReceived != 135 || P0->TotalTilesMoved != 11)
    {
        return Fail("P0 financial totals mismatch");
    }
    // P1 spent: 40 + 95 + 200 (tax) + 75 (card loss) = 410
    // P1 earned: 25 (rent) + 30 (team) = 55
    if (P1->TotalSpent != 410 || P1->TotalEarned != 55 || P1->TotalTaxPaid != 200 || P1->TotalRentPaid != 135 || P1->TotalRentReceived != 25 || P1->TotalTilesMoved != 10)
    {
        return Fail("P1 financial totals mismatch");
    }

    // Pairwise payments sorted descending: (1->0: 135, count=2), (0->1: 55, count=2)
    if (Report.PairwisePayments.size() != 2 ||
        Report.PairwisePayments[0].FromPlayerId != 1 || Report.PairwisePayments[0].ToPlayerId != 0 ||
        Report.PairwisePayments[0].TotalAmount != 135 || Report.PairwisePayments[0].PaymentCount != 2 ||
        Report.PairwisePayments[0].FromDisplayName != "Celil" || Report.PairwisePayments[0].ToDisplayName != "Cüneyt" ||
        Report.PairwisePayments[1].FromPlayerId != 0 || Report.PairwisePayments[1].ToPlayerId != 1 ||
        Report.PairwisePayments[1].TotalAmount != 55 || Report.PairwisePayments[1].PaymentCount != 2)
    {
        return Fail("Pairwise payment aggregation/sorting mismatch");
    }

    // Reset clears accumulated data cleanly.
    Acc.Reset(204002);
    const auto ResetReport = Acc.BuildReport(EmptySnap);
    if (!ResetReport.bValid || ResetReport.MatchId != 204002 || ResetReport.TotalRentTransferred != 0 ||
        ResetReport.TotalBuildingsBuilt != 0 || ResetReport.GlobalMostRolledSum != 0 || !ResetReport.PairwisePayments.empty())
    {
        return Fail("Reset did not clear previous match stats");
    }

    std::cout << "PASS: CityMatchAnalyticsTests\n";
    return EXIT_SUCCESS;
}
