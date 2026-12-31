// Simulate Windows min/max macros to ensure Windows header compatibility.
#ifndef min
#define min(a, b) (((a) < (b)) ? (a) : (b))
#endif
#ifndef max
#define max(a, b) (((a) > (b)) ? (a) : (b))
#endif

#include "CityProfileStore.h"
#include "CityMatchDatabase.h"

#include <chrono>
#include <filesystem>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace CityGames;

static void Expect(bool Cond, const char* Msg)
{
    if (!Cond)
    {
        std::cerr << "FAIL: " << Msg << "\n";
        std::exit(1);
    }
}

int main()
{
    const auto TestRun = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto TestDirectory = std::filesystem::temp_directory_path() /
        ("city_match_test_" + std::to_string(TestRun));
    Expect(std::filesystem::create_directory(TestDirectory), "Create temporary test directory");
    const auto DatabaseFile = TestDirectory / "test.sqlite3";
    const std::string DbPath = DatabaseFile.u8string();

    std::int64_t MatchId = 0;
    std::int64_t Acc0 = 0;
    std::int64_t Acc1 = 0;
    std::int64_t Acc2 = 0;

    // 1. Start with a CityProfileStore DB containing 3 name-only profiles.
    {
        FCityProfileStore Profiles;
        Expect(Profiles.Open(DbPath).IsOk(), "Open profile DB");
        Expect(Profiles.GetSchemaVersion() == ProfileSchemaVersion, "Initial schema is v3");
        auto P0 = Profiles.EnterWithDisplayName("Cüneyt");
        auto P1 = Profiles.EnterWithDisplayName("Furkan");
        auto P2 = Profiles.EnterWithDisplayName("Celil");
        Expect(P0.IsOk() && P1.IsOk() && P2.IsOk(), "Register 3 profiles");
        Acc0 = P0.Profile->ProfileId;
        Acc1 = P1.Profile->ProfileId;
        Acc2 = P2.Profile->ProfileId;
    }

    // 2. Open match DB on the same file, create match, save mid-game snapshot, record transfers & dice rolls.
    {
        FCityMatchDatabase MatchDb;
        Expect(MatchDb.Open(DbPath), "Open match DB alongside profile DB");
        Expect(MatchDb.GetSchemaVersion() >= 2, "Match schema ready");

        // Confirm profiles are intact
        FCityProfileStore Profiles;
        Expect(Profiles.Open(DbPath).IsOk(), "Reopen profile store alongside match DB");
        Expect(Profiles.EnterWithDisplayName("Cüneyt").IsOk(), "Profile preserved alongside match DB");

        FMatchMetadata Meta{};
        Meta.Mode = "Monopoly";
        Meta.Theme = "WorldTour";
        Meta.PlayMode = "FreeForAll";
        Meta.Status = "InProgress";
        Meta.RoundNumber = 7;
        Meta.MaxRounds = 40;
        Meta.ActivePlayerId = 1;
        Meta.TurnPhase = "AwaitingRoll";
        auto IdOpt = MatchDb.CreateMatch(Meta);
        Expect(IdOpt.has_value() && *IdOpt > 0, "Create match");
        MatchId = *IdOpt;

        FMatchSnapshotRecord MidSnap{};
        MidSnap.Meta = Meta;
        MidSnap.Players = {
            FMatchPlayerSnapshot{0, Acc0, "Cüneyt", -1, 19, 1420, 2220, false, 0, false, false, 0},
            FMatchPlayerSnapshot{1, Acc1, "Furkan", -1, 10, 980, 1580, true, 2, false, false, 0},
            FMatchPlayerSnapshot{2, Acc2, "Celil", -1, 32, 1150, 1850, false, 0, false, false, 0},
        };
        MidSnap.Properties = {
            FMatchPropertySnapshot{1, 0, 0, false},  // Land
            FMatchPropertySnapshot{3, 0, 1, false},  // House
            FMatchPropertySnapshot{6, 0, 2, false},  // Apartment
            FMatchPropertySnapshot{19, 0, 4, false}, // Skyscraper
            FMatchPropertySnapshot{32, 2, 3, true},  // Complex (mortgaged)
        };
        Expect(MatchDb.SaveMatchSnapshot(MatchId, MidSnap), "Save mid-game snapshot");

        // Transfers
        Expect(MatchDb.RecordTransfer(MatchId, {1, 0, BankParticipantId, EMatchTransferCategory::Purchase, 160, 19}), "Purchase transfer");
        Expect(MatchDb.RecordTransfer(MatchId, {2, 1, 0, EMatchTransferCategory::Rent, 120, 19}), "Rent P1->P0 #1");
        Expect(MatchDb.RecordTransfer(MatchId, {4, 1, 0, EMatchTransferCategory::Rent, 80, 19}), "Rent P1->P0 #2");
        Expect(MatchDb.RecordTransfer(MatchId, {5, 2, 0, EMatchTransferCategory::Rent, 250, 19}), "Rent P2->P0");
        Expect(MatchDb.RecordTransfer(MatchId, {5, 0, BankParticipantId, EMatchTransferCategory::Tax, 150, 4}), "Tax P0");
        Expect(MatchDb.RecordTransfer(MatchId, {6, 1, BankParticipantId, EMatchTransferCategory::Tax, 100, 38}), "Tax P1");
        Expect(MatchDb.RecordTransfer(MatchId, {6, BankParticipantId, 0, EMatchTransferCategory::PassStart, 200, 0}), "PassStart P0");
        Expect(MatchDb.RecordTransfer(MatchId, {7, BankParticipantId, 2, EMatchTransferCategory::CardReward, 100, 7}), "CardReward P2");
        Expect(MatchDb.RecordTransfer(MatchId, {7, 0, BankParticipantId, EMatchTransferCategory::Build, 100, 3}), "Build P0");
        Expect(!MatchDb.RecordTransfer(MatchId, {7, 0, 1, EMatchTransferCategory::Rent, -5, 1}), "Negative transfer rejected");
        Expect(!MatchDb.RecordTransfer(MatchId, {7, -99, 1, EMatchTransferCategory::Rent, 10, 1}), "Invalid participant ID rejected");

        // Dice rolls
        Expect(MatchDb.RecordDiceRoll(MatchId, {1, 0, 3, 4, 7, 0, 7}), "P0 roll 7");
        Expect(MatchDb.RecordDiceRoll(MatchId, {2, 0, 3, 4, 7, 7, 14}), "P0 roll 7 again");
        Expect(MatchDb.RecordDiceRoll(MatchId, {3, 0, 1, 1, 2, 14, 16}), "P0 roll double 2");
        Expect(MatchDb.RecordDiceRoll(MatchId, {2, 1, 5, 5, 10, 0, 10}), "P1 roll double 10");
        Expect(MatchDb.RecordDiceRoll(MatchId, {3, 2, 6, 6, 12, 20, 32}), "P2 roll double 12");
        Expect(!MatchDb.RecordDiceRoll(MatchId, {3, 2, 0, 4, 4, 0, 4}), "Invalid die rejected");
        Expect(!MatchDb.RecordDiceRoll(MatchId, {3, -1, 2, 4, 6, 0, 6}), "Negative player ID in dice roll rejected");
    }

    // 3. Reopen DB (simulate crash/restart), verify resume snapshot, finalize match, and check analytics.
    {
        FCityMatchDatabase MatchDb;
        Expect(MatchDb.Open(DbPath), "Reopen v2 DB after restart");
        const auto Latest = MatchDb.FindLatestInProgressMatchId();
        Expect(Latest.has_value() && *Latest == MatchId, "Latest in-progress match found");

        auto ResumedOpt = MatchDb.LoadMatchSnapshot(MatchId);
        Expect(ResumedOpt.has_value(), "Load mid-game snapshot");
        const auto& Resumed = *ResumedOpt;
        Expect(Resumed.Meta.RoundNumber == 7 && Resumed.Meta.ActivePlayerId == 1, "Meta resumed");
        Expect(Resumed.Players.size() == 3, "3 players resumed");
        Expect(Resumed.Players[0].Balance == 1420 && Resumed.Players[1].bInJail && Resumed.Players[1].JailTurnsRemaining == 2,
               "Player balance and jail state resumed");
        Expect(Resumed.Properties.size() == 5, "5 properties resumed");
        Expect(Resumed.Properties[3].BuildingTier == 4 && Resumed.Properties[4].bMortgaged,
               "Building tier and mortgage flag resumed");

        // Finalize match
        auto FinalSnap = Resumed;
        FinalSnap.Meta.Status = "Finished";
        FinalSnap.Meta.WinnerPlayerId = 0;
        FinalSnap.Meta.EndReason = "MaxRoundsReached";
        FinalSnap.Players[0].FinalRank = 1;
        FinalSnap.Players[1].FinalRank = 3;
        FinalSnap.Players[2].FinalRank = 2;
        Expect(MatchDb.SaveMatchSnapshot(MatchId, FinalSnap), "Save finished snapshot");
        Expect(!MatchDb.FindLatestInProgressMatchId().has_value(), "No in-progress matches after finish");

        const auto AnalyticsOpt = MatchDb.BuildMatchEndAnalytics(MatchId);
        Expect(AnalyticsOpt.has_value(), "Build match end analytics");
        const auto& A = *AnalyticsOpt;

        // Global checks
        Expect(A.TotalMatchTaxPaid == 250, "Total match tax == 250");
        Expect(A.TotalMatchRentTransferred == 450, "Total match rent == 450");
        Expect(A.TotalMatchTilesMoved == 38, "Total match tiles moved == 38");
        Expect(A.HighestRentPayment.FromPlayerId == 2 && A.HighestRentPayment.ToPlayerId == 0 &&
               A.HighestRentPayment.Amount == 250 && A.HighestRentPayment.TileIndex == 19,
               "Highest rent payment tracked");
        Expect(A.GlobalMostRolledSum == 7 && A.GlobalMostRolledCount == 2, "Global most rolled sum == 7 (2x)");
        Expect(A.GlobalLeastRolledSum == 2 && A.GlobalLeastRolledCount == 1, "Global least rolled sum == 2 (1x)");

        // Pairwise payments (sorted DESC)
        Expect(A.PairwisePayments.size() == 2, "2 pairwise payment pairs");
        Expect(A.PairwisePayments[0].FromPlayerId == 2 && A.PairwisePayments[0].ToPlayerId == 0 &&
               A.PairwisePayments[0].TotalAmount == 250 && A.PairwisePayments[0].PaymentCount == 1,
               "Pairwise #1 Celil->Cuneyt == 250");
        Expect(A.PairwisePayments[1].FromPlayerId == 1 && A.PairwisePayments[1].ToPlayerId == 0 &&
               A.PairwisePayments[1].TotalAmount == 200 && A.PairwisePayments[1].PaymentCount == 2,
               "Pairwise #2 Furkan->Cuneyt == 200 (2 payments)");

        // Per-player checks (P0 = Cuneyt)
        const auto& P0 = A.Players[0];
        Expect(P0.OwnedPropertiesCount == 4 && P0.HousesCount == 1 && P0.ApartmentsCount == 1 &&
               P0.ComplexesCount == 0 && P0.SkyscrapersCount == 1,
               "P0 building tier counts");
        Expect(P0.TotalSpent == 410, "P0 total spent == 160+150+100 == 410");
        Expect(P0.TotalEarned == 650, "P0 total earned == 120+80+250+200 == 650");
        Expect(P0.TotalTaxPaid == 150 && P0.TotalRentReceived == 450 && P0.TotalRentPaid == 0,
               "P0 tax & rent totals");
        Expect(P0.TotalTilesMoved == 16 && P0.DiceRollCount == 3 && P0.DoublesCount == 1,
               "P0 tiles moved, roll count, doubles");
        Expect(P0.MostRolledSum == 7 && P0.MostRolledCount == 2 &&
               P0.LeastRolledSum == 2 && P0.LeastRolledCount == 1,
               "P0 most/least rolled dice");
    }

    std::filesystem::remove(TestDirectory / "test.sqlite3-wal");
    std::filesystem::remove(TestDirectory / "test.sqlite3-shm");
    std::filesystem::remove(DatabaseFile);
    std::filesystem::remove(TestDirectory);

    std::cout << "PASS: SQLite v2 migration, live match save/resume, and end-game analytics verified.\n";
    return 0;
}
