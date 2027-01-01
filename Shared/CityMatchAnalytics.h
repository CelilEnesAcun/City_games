#pragma once

#include "CityMonopolySession.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace CityGames
{
    struct FAnalyticsPairPayment
    {
        int FromPlayerId = -1;
        int ToPlayerId = -1;
        std::string FromDisplayName;
        std::string ToDisplayName;
        std::int64_t TotalAmount = 0;
        int PaymentCount = 0;
    };

    struct FAnalyticsPlayerRecord
    {
        int PlayerId = -1;
        int PlayerNumber = 0; // 1..5 user-facing number
        std::string DisplayName;
        int FinalBalance = 0;
        std::int64_t FinalNetWorth = 0;
        int FinalRank = 0;

        int OwnedPropertiesCount = 0;
        int HousesCount = 0;
        int ApartmentsCount = 0;
        int ComplexesCount = 0;
        int SkyscrapersCount = 0;

        std::int64_t TotalSpent = 0;
        std::int64_t TotalEarned = 0;
        std::int64_t TotalTaxPaid = 0;
        std::int64_t TotalRentPaid = 0;
        std::int64_t TotalRentReceived = 0;

        std::int64_t TotalTilesMoved = 0;
        int DiceRollCount = 0;
        int DoublesCount = 0;
        int MostRolledSum = 0;
        int MostRolledCount = 0;
        int LeastRolledSum = 0;
        int LeastRolledCount = 0;
        std::array<int, 13> DiceSumHistogram{};
    };

    struct FMatchAnalyticsReport
    {
        std::int64_t MatchId = 0;
        bool bValid = false;

        std::int64_t TotalTaxPaid = 0;
        std::int64_t TotalRentTransferred = 0;
        int TotalBuildingsBuilt = 0;
        std::int64_t TotalTilesMoved = 0;

        int GlobalMostRolledSum = 0;
        int GlobalMostRolledCount = 0;
        int GlobalLeastRolledSum = 0;
        int GlobalLeastRolledCount = 0;
        std::array<int, 13> GlobalDiceSumHistogram{};

        int HighestRentFromPlayerId = -1;
        int HighestRentToPlayerId = -1;
        std::int64_t HighestRentAmount = 0;
        int HighestRentTileIndex = -1;

        std::vector<FAnalyticsPlayerRecord> Players;
        std::vector<FAnalyticsPairPayment> PairwisePayments;
    };

    namespace AnalyticsDetail
    {
        [[nodiscard]] inline std::int64_t SafeAddI64(std::int64_t Acc, std::int64_t Add) noexcept
        {
            const std::int64_t MaxV = (std::numeric_limits<std::int64_t>::max)();
            const std::int64_t MinV = (std::numeric_limits<std::int64_t>::min)();
            if (Add > 0 && Acc > MaxV - Add)
            {
                return MaxV;
            }
            if (Add < 0 && Acc < MinV - Add)
            {
                return MinV;
            }
            return Acc + Add;
        }

        inline void ComputeMostAndLeastRolled(
            const std::array<int, 13>& Histogram,
            int& OutMostSum,
            int& OutMostCount,
            int& OutLeastSum,
            int& OutLeastCount) noexcept
        {
            OutMostSum = 0;
            OutMostCount = 0;
            OutLeastSum = 0;
            OutLeastCount = 0;
            for (int Sum = 2; Sum <= 12; ++Sum)
            {
                const int Count = Histogram[static_cast<std::size_t>(Sum)];
                if (Count <= 0)
                {
                    continue;
                }
                if (OutMostSum == 0 || Count > OutMostCount || (Count == OutMostCount && Sum < OutMostSum))
                {
                    OutMostSum = Sum;
                    OutMostCount = Count;
                }
                if (OutLeastSum == 0 || Count < OutLeastCount || (Count == OutLeastCount && Sum < OutLeastSum))
                {
                    OutLeastSum = Sum;
                    OutLeastCount = Count;
                }
            }
        }
    } // namespace AnalyticsDetail

    class FMatchAnalyticsAccumulator
    {
    public:
        void Reset(std::int64_t NewMatchId = 0)
        {
            MatchId = NewMatchId > 0 ? NewMatchId : 0;
            TotalTaxPaid = 0;
            TotalRentTransferred = 0;
            TotalBuildingsBuilt = 0;
            TotalTilesMoved = 0;
            GlobalDiceSumHistogram.fill(0);
            HighestRentFromPlayerId = -1;
            HighestRentToPlayerId = -1;
            HighestRentAmount = 0;
            HighestRentTileIndex = -1;
            PlayerStats.clear();
            PairPayments.clear();
        }

        [[nodiscard]] std::int64_t GetMatchId() const noexcept
        {
            return MatchId;
        }

        void RecordDiceRoll(int PlayerId, int Die1, int Die2)
        {
            if (PlayerId < 0 || Die1 < 1 || Die1 > 6 || Die2 < 1 || Die2 > 6)
            {
                return;
            }
            const int Sum = Die1 + Die2;
            FPlayerAccum& Stat = PlayerStats[PlayerId];
            ++Stat.DiceSumHistogram[static_cast<std::size_t>(Sum)];
            ++Stat.DiceRollCount;
            if (Die1 == Die2)
            {
                ++Stat.DoublesCount;
            }
            ++GlobalDiceSumHistogram[static_cast<std::size_t>(Sum)];
        }

        void ConsumeVisualEvent(const FMonopolyVisualEvent& Ev)
        {
            const std::int64_t Amount = static_cast<std::int64_t>(Ev.Amount);
            switch (Ev.Kind)
            {
            case EMonopolyVisualEventKind::PawnMoved:
                if (Amount > 0)
                {
                    TotalTilesMoved = AnalyticsDetail::SafeAddI64(TotalTilesMoved, Amount);
                    if (Ev.PrimaryPlayerId >= 0)
                    {
                        FPlayerAccum& Stat = PlayerStats[Ev.PrimaryPlayerId];
                        Stat.TotalTilesMoved = AnalyticsDetail::SafeAddI64(Stat.TotalTilesMoved, Amount);
                    }
                }
                break;

            case EMonopolyVisualEventKind::RentPaid:
                if (Amount > 0)
                {
                    TotalRentTransferred = AnalyticsDetail::SafeAddI64(TotalRentTransferred, Amount);
                    if (Ev.PrimaryPlayerId >= 0)
                    {
                        FPlayerAccum& Payer = PlayerStats[Ev.PrimaryPlayerId];
                        Payer.TotalRentPaid = AnalyticsDetail::SafeAddI64(Payer.TotalRentPaid, Amount);
                        Payer.TotalSpent = AnalyticsDetail::SafeAddI64(Payer.TotalSpent, Amount);
                    }
                    if (Ev.SecondaryPlayerId >= 0)
                    {
                        FPlayerAccum& Receiver = PlayerStats[Ev.SecondaryPlayerId];
                        Receiver.TotalRentReceived = AnalyticsDetail::SafeAddI64(Receiver.TotalRentReceived, Amount);
                        Receiver.TotalEarned = AnalyticsDetail::SafeAddI64(Receiver.TotalEarned, Amount);
                    }
                    if (Ev.PrimaryPlayerId >= 0 && Ev.SecondaryPlayerId >= 0)
                    {
                        RecordPairPayment(Ev.PrimaryPlayerId, Ev.SecondaryPlayerId, Amount);
                    }
                    if (Amount > HighestRentAmount)
                    {
                        HighestRentAmount = Amount;
                        HighestRentFromPlayerId = Ev.PrimaryPlayerId;
                        HighestRentToPlayerId = Ev.SecondaryPlayerId;
                        HighestRentTileIndex = Ev.TileIndex;
                    }
                }
                break;

            case EMonopolyVisualEventKind::TaxPaid:
                if (Amount > 0)
                {
                    TotalTaxPaid = AnalyticsDetail::SafeAddI64(TotalTaxPaid, Amount);
                    if (Ev.PrimaryPlayerId >= 0)
                    {
                        FPlayerAccum& Payer = PlayerStats[Ev.PrimaryPlayerId];
                        Payer.TotalTaxPaid = AnalyticsDetail::SafeAddI64(Payer.TotalTaxPaid, Amount);
                        Payer.TotalSpent = AnalyticsDetail::SafeAddI64(Payer.TotalSpent, Amount);
                    }
                }
                break;

            case EMonopolyVisualEventKind::PropertyPurchased:
            case EMonopolyVisualEventKind::PropertyUnmortgaged:
                if (Ev.PrimaryPlayerId >= 0 && Amount > 0)
                {
                    FPlayerAccum& Stat = PlayerStats[Ev.PrimaryPlayerId];
                    Stat.TotalSpent = AnalyticsDetail::SafeAddI64(Stat.TotalSpent, Amount);
                }
                break;

            case EMonopolyVisualEventKind::AuctionResolved:
                if (Ev.PrimaryPlayerId >= 0 && Amount > 0)
                {
                    FPlayerAccum& Stat = PlayerStats[Ev.PrimaryPlayerId];
                    Stat.TotalSpent = AnalyticsDetail::SafeAddI64(Stat.TotalSpent, Amount);
                }
                break;

            case EMonopolyVisualEventKind::BuildingConstructed:
                ++TotalBuildingsBuilt;
                if (Ev.PrimaryPlayerId >= 0 && Amount > 0)
                {
                    FPlayerAccum& Stat = PlayerStats[Ev.PrimaryPlayerId];
                    Stat.TotalSpent = AnalyticsDetail::SafeAddI64(Stat.TotalSpent, Amount);
                }
                break;

            case EMonopolyVisualEventKind::BuildingDestroyed:
            case EMonopolyVisualEventKind::PropertySoldToBank:
            case EMonopolyVisualEventKind::PropertyMortgaged:
            case EMonopolyVisualEventKind::PassedStart:
                if (Ev.PrimaryPlayerId >= 0 && Amount > 0)
                {
                    FPlayerAccum& Stat = PlayerStats[Ev.PrimaryPlayerId];
                    Stat.TotalEarned = AnalyticsDetail::SafeAddI64(Stat.TotalEarned, Amount);
                }
                break;

            case EMonopolyVisualEventKind::CardDrawn:
                if (Ev.PrimaryPlayerId >= 0)
                {
                    FPlayerAccum& Stat = PlayerStats[Ev.PrimaryPlayerId];
                    if (Amount > 0)
                    {
                        Stat.TotalEarned = AnalyticsDetail::SafeAddI64(Stat.TotalEarned, Amount);
                    }
                    else if (Amount < 0)
                    {
                        const std::int64_t AbsAmount = -Amount;
                        Stat.TotalSpent = AnalyticsDetail::SafeAddI64(Stat.TotalSpent, AbsAmount);
                    }
                }
                break;

            case EMonopolyVisualEventKind::TeamCashTransferred:
                if (Ev.PrimaryPlayerId >= 0 && Ev.SecondaryPlayerId >= 0 && Amount > 0)
                {
                    FPlayerAccum& From = PlayerStats[Ev.PrimaryPlayerId];
                    FPlayerAccum& To = PlayerStats[Ev.SecondaryPlayerId];
                    From.TotalSpent = AnalyticsDetail::SafeAddI64(From.TotalSpent, Amount);
                    To.TotalEarned = AnalyticsDetail::SafeAddI64(To.TotalEarned, Amount);
                    RecordPairPayment(Ev.PrimaryPlayerId, Ev.SecondaryPlayerId, Amount);
                }
                break;

            default:
                break;
            }
        }

        [[nodiscard]] FMatchAnalyticsReport BuildReport(const FMonopolyHudSnapshot& Snap) const
        {
            FMatchAnalyticsReport Report{};
            Report.MatchId = MatchId;
            Report.bValid = (MatchId > 0);
            Report.TotalTaxPaid = TotalTaxPaid;
            Report.TotalRentTransferred = TotalRentTransferred;
            Report.TotalBuildingsBuilt = TotalBuildingsBuilt;
            Report.TotalTilesMoved = TotalTilesMoved;
            Report.GlobalDiceSumHistogram = GlobalDiceSumHistogram;
            AnalyticsDetail::ComputeMostAndLeastRolled(
                Report.GlobalDiceSumHistogram,
                Report.GlobalMostRolledSum,
                Report.GlobalMostRolledCount,
                Report.GlobalLeastRolledSum,
                Report.GlobalLeastRolledCount);
            Report.HighestRentFromPlayerId = HighestRentFromPlayerId;
            Report.HighestRentToPlayerId = HighestRentToPlayerId;
            Report.HighestRentAmount = HighestRentAmount;
            Report.HighestRentTileIndex = HighestRentTileIndex;

            std::map<int, std::size_t> IndexById;
            std::map<int, std::string> NameById;
            std::map<int, bool> BankruptById;
            Report.Players.reserve(Snap.Players.size());
            for (const FMonopolyPlayerHudView& P : Snap.Players)
            {
                FAnalyticsPlayerRecord Rec{};
                Rec.PlayerId = P.PlayerId;
                Rec.PlayerNumber = (P.PlayerId >= 0) ? (P.PlayerId + 1) : 0;
                Rec.DisplayName = P.DisplayName;
                Rec.FinalBalance = P.Balance;
                Rec.FinalNetWorth = P.NetWorth64;

                if (const auto It = PlayerStats.find(P.PlayerId); It != PlayerStats.end())
                {
                    const FPlayerAccum& Acc = It->second;
                    Rec.TotalSpent = Acc.TotalSpent;
                    Rec.TotalEarned = Acc.TotalEarned;
                    Rec.TotalTaxPaid = Acc.TotalTaxPaid;
                    Rec.TotalRentPaid = Acc.TotalRentPaid;
                    Rec.TotalRentReceived = Acc.TotalRentReceived;
                    Rec.TotalTilesMoved = Acc.TotalTilesMoved;
                    Rec.DiceRollCount = Acc.DiceRollCount;
                    Rec.DoublesCount = Acc.DoublesCount;
                    Rec.DiceSumHistogram = Acc.DiceSumHistogram;
                    AnalyticsDetail::ComputeMostAndLeastRolled(
                        Rec.DiceSumHistogram,
                        Rec.MostRolledSum,
                        Rec.MostRolledCount,
                        Rec.LeastRolledSum,
                        Rec.LeastRolledCount);
                }

                IndexById[P.PlayerId] = Report.Players.size();
                NameById[P.PlayerId] = P.DisplayName;
                BankruptById[P.PlayerId] = P.bBankrupt;
                Report.Players.push_back(std::move(Rec));
            }

            for (const FMonopolyTileHudView& Tile : Snap.Tiles)
            {
                const auto It = IndexById.find(Tile.OwnerPlayerId);
                if (It == IndexById.end())
                {
                    continue;
                }
                FAnalyticsPlayerRecord& Rec = Report.Players[It->second];
                ++Rec.OwnedPropertiesCount;
                switch (Tile.Tier)
                {
                case EBuildingTier::House:
                    ++Rec.HousesCount;
                    break;
                case EBuildingTier::Apartment:
                    ++Rec.ApartmentsCount;
                    break;
                case EBuildingTier::Complex:
                    ++Rec.ComplexesCount;
                    break;
                case EBuildingTier::Skyscraper:
                    ++Rec.SkyscrapersCount;
                    break;
                case EBuildingTier::Land:
                default:
                    break;
                }
            }

            std::vector<std::size_t> Order;
            Order.reserve(Report.Players.size());
            for (std::size_t i = 0; i < Report.Players.size(); ++i)
            {
                Order.push_back(i);
            }
            const int WinnerId = Snap.WinnerPlayerId;
            std::sort(Order.begin(), Order.end(), [&](std::size_t A, std::size_t B) {
                const FAnalyticsPlayerRecord& PA = Report.Players[A];
                const FAnalyticsPlayerRecord& PB = Report.Players[B];
                const bool bWinA = (WinnerId >= 0 && PA.PlayerId == WinnerId);
                const bool bWinB = (WinnerId >= 0 && PB.PlayerId == WinnerId);
                if (bWinA != bWinB)
                {
                    return bWinA;
                }
                const bool bBankA = BankruptById[PA.PlayerId];
                const bool bBankB = BankruptById[PB.PlayerId];
                if (bBankA != bBankB)
                {
                    return !bBankA;
                }
                if (PA.FinalNetWorth != PB.FinalNetWorth)
                {
                    return PA.FinalNetWorth > PB.FinalNetWorth;
                }
                if (PA.FinalBalance != PB.FinalBalance)
                {
                    return PA.FinalBalance > PB.FinalBalance;
                }
                return PA.PlayerId < PB.PlayerId;
            });
            for (std::size_t RankIdx = 0; RankIdx < Order.size(); ++RankIdx)
            {
                Report.Players[Order[RankIdx]].FinalRank = static_cast<int>(RankIdx + 1);
            }

            Report.PairwisePayments.reserve(PairPayments.size());
            for (const auto& Entry : PairPayments)
            {
                FAnalyticsPairPayment Pair{};
                Pair.FromPlayerId = Entry.first.first;
                Pair.ToPlayerId = Entry.first.second;
                if (const auto It = NameById.find(Pair.FromPlayerId); It != NameById.end())
                {
                    Pair.FromDisplayName = It->second;
                }
                if (const auto It = NameById.find(Pair.ToPlayerId); It != NameById.end())
                {
                    Pair.ToDisplayName = It->second;
                }
                Pair.TotalAmount = Entry.second.TotalAmount;
                Pair.PaymentCount = Entry.second.PaymentCount;
                Report.PairwisePayments.push_back(std::move(Pair));
            }

            std::sort(Report.PairwisePayments.begin(), Report.PairwisePayments.end(),
                [](const FAnalyticsPairPayment& A, const FAnalyticsPairPayment& B) {
                    if (A.TotalAmount != B.TotalAmount)
                    {
                        return A.TotalAmount > B.TotalAmount;
                    }
                    if (A.FromPlayerId != B.FromPlayerId)
                    {
                        return A.FromPlayerId < B.FromPlayerId;
                    }
                    return A.ToPlayerId < B.ToPlayerId;
                });

            return Report;
        }

    private:
        struct FPlayerAccum
        {
            std::int64_t TotalSpent = 0;
            std::int64_t TotalEarned = 0;
            std::int64_t TotalTaxPaid = 0;
            std::int64_t TotalRentPaid = 0;
            std::int64_t TotalRentReceived = 0;
            std::int64_t TotalTilesMoved = 0;
            int DiceRollCount = 0;
            int DoublesCount = 0;
            std::array<int, 13> DiceSumHistogram{};
        };

        struct FPairAccum
        {
            std::int64_t TotalAmount = 0;
            int PaymentCount = 0;
        };

        void RecordPairPayment(int FromId, int ToId, std::int64_t Amount)
        {
            FPairAccum& Pair = PairPayments[{FromId, ToId}];
            Pair.TotalAmount = AnalyticsDetail::SafeAddI64(Pair.TotalAmount, Amount);
            ++Pair.PaymentCount;
        }

        std::int64_t MatchId = 0;
        std::int64_t TotalTaxPaid = 0;
        std::int64_t TotalRentTransferred = 0;
        int TotalBuildingsBuilt = 0;
        std::int64_t TotalTilesMoved = 0;
        std::array<int, 13> GlobalDiceSumHistogram{};
        int HighestRentFromPlayerId = -1;
        int HighestRentToPlayerId = -1;
        std::int64_t HighestRentAmount = 0;
        int HighestRentTileIndex = -1;
        std::map<int, FPlayerAccum> PlayerStats;
        std::map<std::pair<int, int>, FPairAccum> PairPayments;
    };
} // namespace CityGames
