#pragma once

#include <sqlite3.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <ctime>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace CityGames
{
    inline constexpr int MatchDbSchemaVersion = 2;
    inline constexpr int BankParticipantId = -1;

    enum class EMatchTransferCategory
    {
        Rent,
        Purchase,
        Build,
        Tax,
        PassStart,
        CardReward,
        CardPenalty,
        Auction,
        Mortgage,
        Unmortgage,
        Trade,
        JailFine,
        DowngradeRefund
    };

    [[nodiscard]] inline const char* TransferCategoryToString(EMatchTransferCategory Cat) noexcept
    {
        switch (Cat)
        {
        case EMatchTransferCategory::Rent: return "Rent";
        case EMatchTransferCategory::Purchase: return "Purchase";
        case EMatchTransferCategory::Build: return "Build";
        case EMatchTransferCategory::Tax: return "Tax";
        case EMatchTransferCategory::PassStart: return "PassStart";
        case EMatchTransferCategory::CardReward: return "CardReward";
        case EMatchTransferCategory::CardPenalty: return "CardPenalty";
        case EMatchTransferCategory::Auction: return "Auction";
        case EMatchTransferCategory::Mortgage: return "Mortgage";
        case EMatchTransferCategory::Unmortgage: return "Unmortgage";
        case EMatchTransferCategory::Trade: return "Trade";
        case EMatchTransferCategory::JailFine: return "JailFine";
        case EMatchTransferCategory::DowngradeRefund: return "DowngradeRefund";
        }
        return "Rent";
    }

    struct FMatchMetadata
    {
        std::string Mode = "Monopoly";        // "Classic" | "Monopoly"
        std::string Theme = "WorldTour";      // "WorldTour" | "Europe" | "Turkey"
        std::string PlayMode = "FreeForAll";  // "FreeForAll" | "Teams2v2"
        std::string Status = "InProgress";    // "InProgress" | "Finished" | "Aborted"
        int RoundNumber = 1;
        int MaxRounds = 40;
        int ActivePlayerId = 0;
        std::string TurnPhase = "AwaitingRoll";
        int WinnerPlayerId = -1;
        std::string EndReason;
        std::int64_t StartedAtUtc = 0;
        std::int64_t UpdatedAtUtc = 0;
        std::int64_t FinishedAtUtc = 0;
    };

    struct FMatchPlayerSnapshot
    {
        int MatchPlayerId = 0;
        std::int64_t AccountId = 0;
        std::string DisplayName;
        int TeamId = -1;
        int TileIndex = 0;
        int Balance = 0;
        int NetWorth = 0;
        bool bInJail = false;
        int JailTurnsRemaining = 0;
        bool bBankrupt = false;
        bool bDisconnected = false;
        int FinalRank = 0;
    };

    struct FMatchPropertySnapshot
    {
        int TileIndex = 0;
        int OwnerPlayerId = -1;
        int BuildingTier = 0; // 0=Land, 1=House, 2=Apartment, 3=Complex, 4=Skyscraper
        bool bMortgaged = false;
    };

    struct FMatchSnapshotRecord
    {
        FMatchMetadata Meta{};
        std::vector<FMatchPlayerSnapshot> Players;
        std::vector<FMatchPropertySnapshot> Properties;
    };

    struct FMatchTransferRecord
    {
        int TurnNumber = 0;
        int FromPlayerId = BankParticipantId; // -1 = Bank
        int ToPlayerId = BankParticipantId;   // -1 = Bank
        EMatchTransferCategory Category = EMatchTransferCategory::Rent;
        std::int64_t Amount = 0;
        int TileIndex = -1;
    };

    struct FMatchDiceRollRecord
    {
        int TurnNumber = 0;
        int PlayerId = 0;
        int Die1 = 1;
        int Die2 = 1;
        int StepsMoved = 0;
        int FromTile = 0;
        int ToTile = 0;
    };

    struct FPlayerPairPayment
    {
        int FromPlayerId = -1;
        std::string FromDisplayName;
        int ToPlayerId = -1;
        std::string ToDisplayName;
        std::int64_t TotalAmount = 0;
        int PaymentCount = 0;
    };

    struct FHighestRentRecord
    {
        int FromPlayerId = -1;
        int ToPlayerId = -1;
        std::int64_t Amount = 0;
        int TileIndex = -1;
    };

    struct FPlayerMatchAnalytics
    {
        int MatchPlayerId = 0;
        std::string DisplayName;
        int FinalBalance = 0;
        int FinalNetWorth = 0;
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

    struct FMatchEndAnalytics
    {
        std::int64_t MatchId = 0;
        FMatchMetadata Meta{};
        std::vector<FPlayerMatchAnalytics> Players;
        std::vector<FPlayerPairPayment> PairwisePayments;

        std::int64_t TotalMatchTaxPaid = 0;
        std::int64_t TotalMatchRentTransferred = 0;
        std::int64_t TotalMatchTilesMoved = 0;
        int GlobalMostRolledSum = 0;
        int GlobalMostRolledCount = 0;
        int GlobalLeastRolledSum = 0;
        int GlobalLeastRolledCount = 0;
        std::array<int, 13> GlobalDiceSumHistogram{};
        FHighestRentRecord HighestRentPayment{};
    };

    namespace MatchDbDetail
    {
        [[nodiscard]] inline std::int64_t NowUtcSeconds() noexcept
        {
            return static_cast<std::int64_t>(std::time(nullptr));
        }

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

        [[nodiscard]] inline std::string ReadText(sqlite3_stmt* Stmt, int Col)
        {
            const unsigned char* Ptr = sqlite3_column_text(Stmt, Col);
            if (!Ptr)
            {
                return {};
            }
            const int Bytes = sqlite3_column_bytes(Stmt, Col);
            return std::string(reinterpret_cast<const char*>(Ptr), static_cast<std::size_t>(Bytes));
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

        class FStmtGuard
        {
        public:
            explicit FStmtGuard(sqlite3_stmt* InStmt = nullptr) noexcept : Stmt(InStmt) {}
            ~FStmtGuard()
            {
                if (Stmt)
                {
                    sqlite3_finalize(Stmt);
                }
            }
            FStmtGuard(const FStmtGuard&) = delete;
            FStmtGuard& operator=(const FStmtGuard&) = delete;
            [[nodiscard]] sqlite3_stmt* Get() const noexcept { return Stmt; }

        private:
            sqlite3_stmt* Stmt = nullptr;
        };
    } // namespace MatchDbDetail

    // Persistent SQLite v2 database for live match state (save/resume) and end-game analytics.
    // Safely upgrades either a fresh DB or an existing v1 CityProfileStore DB to schema v2.
    class FCityMatchDatabase
    {
    public:
        FCityMatchDatabase() = default;
        ~FCityMatchDatabase()
        {
            Close();
        }

        FCityMatchDatabase(const FCityMatchDatabase&) = delete;
        FCityMatchDatabase& operator=(const FCityMatchDatabase&) = delete;

        FCityMatchDatabase(FCityMatchDatabase&& Other) noexcept
            : Db(Other.Db), SchemaVersion(Other.SchemaVersion)
        {
            Other.Db = nullptr;
            Other.SchemaVersion = 0;
        }

        FCityMatchDatabase& operator=(FCityMatchDatabase&& Other) noexcept
        {
            if (this != &Other)
            {
                Close();
                Db = Other.Db;
                SchemaVersion = Other.SchemaVersion;
                Other.Db = nullptr;
                Other.SchemaVersion = 0;
            }
            return *this;
        }

        [[nodiscard]] bool IsOpen() const noexcept
        {
            return Db != nullptr;
        }

        [[nodiscard]] int GetSchemaVersion() const noexcept
        {
            return SchemaVersion;
        }

        void Close() noexcept
        {
            if (Db)
            {
                sqlite3_close(Db);
                Db = nullptr;
            }
            SchemaVersion = 0;
        }

        [[nodiscard]] bool Open(const std::string& DbPath)
        {
            Close();
            if (DbPath.empty())
            {
                return false;
            }
            const int Rc = sqlite3_open_v2(
                DbPath.c_str(),
                &Db,
                SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE,
                nullptr);
            if (Rc != SQLITE_OK || !Db)
            {
                Close();
                return false;
            }
            sqlite3_busy_timeout(Db, 5000);
            if (!ExecSql("PRAGMA journal_mode=WAL;") || !ExecSql("PRAGMA foreign_keys=ON;"))
            {
                Close();
                return false;
            }
            if (!RunMigrations())
            {
                Close();
                return false;
            }
            return true;
        }

        [[nodiscard]] std::optional<std::int64_t> CreateMatch(const FMatchMetadata& Meta)
        {
            if (!Db)
            {
                return std::nullopt;
            }
            const std::int64_t Now = MatchDbDetail::NowUtcSeconds();
            const std::int64_t Started = Meta.StartedAtUtc > 0 ? Meta.StartedAtUtc : Now;
            const std::int64_t Updated = Meta.UpdatedAtUtc > 0 ? Meta.UpdatedAtUtc : Started;

            static constexpr const char* Sql =
                "INSERT INTO matches ("
                "  mode, theme, play_mode, status, round_number, max_rounds, active_player_id, "
                "  turn_phase, winner_player_id, end_reason, started_at_utc, updated_at_utc, finished_at_utc"
                ") VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13);";
            sqlite3_stmt* Raw = nullptr;
            if (sqlite3_prepare_v2(Db, Sql, -1, &Raw, nullptr) != SQLITE_OK)
            {
                return std::nullopt;
            }
            MatchDbDetail::FStmtGuard Guard(Raw);
            sqlite3_bind_text(Guard.Get(), 1, Meta.Mode.c_str(), static_cast<int>(Meta.Mode.size()), SQLITE_TRANSIENT);
            sqlite3_bind_text(Guard.Get(), 2, Meta.Theme.c_str(), static_cast<int>(Meta.Theme.size()), SQLITE_TRANSIENT);
            sqlite3_bind_text(Guard.Get(), 3, Meta.PlayMode.c_str(), static_cast<int>(Meta.PlayMode.size()), SQLITE_TRANSIENT);
            sqlite3_bind_text(Guard.Get(), 4, Meta.Status.c_str(), static_cast<int>(Meta.Status.size()), SQLITE_TRANSIENT);
            sqlite3_bind_int(Guard.Get(), 5, Meta.RoundNumber);
            sqlite3_bind_int(Guard.Get(), 6, Meta.MaxRounds);
            sqlite3_bind_int(Guard.Get(), 7, Meta.ActivePlayerId);
            sqlite3_bind_text(Guard.Get(), 8, Meta.TurnPhase.c_str(), static_cast<int>(Meta.TurnPhase.size()), SQLITE_TRANSIENT);
            sqlite3_bind_int(Guard.Get(), 9, Meta.WinnerPlayerId);
            sqlite3_bind_text(Guard.Get(), 10, Meta.EndReason.c_str(), static_cast<int>(Meta.EndReason.size()), SQLITE_TRANSIENT);
            sqlite3_bind_int64(Guard.Get(), 11, Started);
            sqlite3_bind_int64(Guard.Get(), 12, Updated);
            sqlite3_bind_int64(Guard.Get(), 13, Meta.FinishedAtUtc);

            if (sqlite3_step(Guard.Get()) != SQLITE_DONE)
            {
                return std::nullopt;
            }
            return sqlite3_last_insert_rowid(Db);
        }

        [[nodiscard]] bool SaveMatchSnapshot(std::int64_t MatchId, const FMatchSnapshotRecord& Snapshot)
        {
            if (!Db || MatchId <= 0)
            {
                return false;
            }
            if (!ExecSql("BEGIN IMMEDIATE TRANSACTION;"))
            {
                return false;
            }

            auto Rollback = [&]() -> bool {
                if (!sqlite3_get_autocommit(Db))
                {
                    (void)ExecSql("ROLLBACK;");
                }
                return false;
            };

            const std::int64_t Now = MatchDbDetail::NowUtcSeconds();
            const std::int64_t Updated = Snapshot.Meta.UpdatedAtUtc > 0 ? Snapshot.Meta.UpdatedAtUtc : Now;
            const std::int64_t Finished =
                (Snapshot.Meta.Status == "Finished" && Snapshot.Meta.FinishedAtUtc <= 0)
                    ? Now
                    : Snapshot.Meta.FinishedAtUtc;

            // Update match metadata
            {
                static constexpr const char* Sql =
                    "UPDATE matches SET "
                    "  mode = ?1, theme = ?2, play_mode = ?3, status = ?4, round_number = ?5, "
                    "  max_rounds = ?6, active_player_id = ?7, turn_phase = ?8, winner_player_id = ?9, "
                    "  end_reason = ?10, updated_at_utc = ?11, finished_at_utc = ?12 "
                    "WHERE match_id = ?13;";
                sqlite3_stmt* Raw = nullptr;
                if (sqlite3_prepare_v2(Db, Sql, -1, &Raw, nullptr) != SQLITE_OK)
                {
                    return Rollback();
                }
                MatchDbDetail::FStmtGuard Guard(Raw);
                const auto& M = Snapshot.Meta;
                sqlite3_bind_text(Guard.Get(), 1, M.Mode.c_str(), static_cast<int>(M.Mode.size()), SQLITE_TRANSIENT);
                sqlite3_bind_text(Guard.Get(), 2, M.Theme.c_str(), static_cast<int>(M.Theme.size()), SQLITE_TRANSIENT);
                sqlite3_bind_text(Guard.Get(), 3, M.PlayMode.c_str(), static_cast<int>(M.PlayMode.size()), SQLITE_TRANSIENT);
                sqlite3_bind_text(Guard.Get(), 4, M.Status.c_str(), static_cast<int>(M.Status.size()), SQLITE_TRANSIENT);
                sqlite3_bind_int(Guard.Get(), 5, M.RoundNumber);
                sqlite3_bind_int(Guard.Get(), 6, M.MaxRounds);
                sqlite3_bind_int(Guard.Get(), 7, M.ActivePlayerId);
                sqlite3_bind_text(Guard.Get(), 8, M.TurnPhase.c_str(), static_cast<int>(M.TurnPhase.size()), SQLITE_TRANSIENT);
                sqlite3_bind_int(Guard.Get(), 9, M.WinnerPlayerId);
                sqlite3_bind_text(Guard.Get(), 10, M.EndReason.c_str(), static_cast<int>(M.EndReason.size()), SQLITE_TRANSIENT);
                sqlite3_bind_int64(Guard.Get(), 11, Updated);
                sqlite3_bind_int64(Guard.Get(), 12, Finished);
                sqlite3_bind_int64(Guard.Get(), 13, MatchId);
                if (sqlite3_step(Guard.Get()) != SQLITE_DONE || sqlite3_changes(Db) == 0)
                {
                    return Rollback();
                }
            }

            // Replace players
            if (!DeleteByMatchId("DELETE FROM match_players WHERE match_id = ?1;", MatchId))
            {
                return Rollback();
            }
            {
                static constexpr const char* Sql =
                    "INSERT INTO match_players ("
                    "  match_id, match_player_id, account_id, display_name, team_id, tile_index, "
                    "  balance, net_worth, in_jail, jail_turns_remaining, bankrupt, disconnected, final_rank"
                    ") VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13);";
                sqlite3_stmt* Raw = nullptr;
                if (sqlite3_prepare_v2(Db, Sql, -1, &Raw, nullptr) != SQLITE_OK)
                {
                    return Rollback();
                }
                MatchDbDetail::FStmtGuard Guard(Raw);
                for (const auto& P : Snapshot.Players)
                {
                    sqlite3_reset(Guard.Get());
                    sqlite3_clear_bindings(Guard.Get());
                    sqlite3_bind_int64(Guard.Get(), 1, MatchId);
                    sqlite3_bind_int(Guard.Get(), 2, P.MatchPlayerId);
                    sqlite3_bind_int64(Guard.Get(), 3, P.AccountId);
                    sqlite3_bind_text(Guard.Get(), 4, P.DisplayName.c_str(), static_cast<int>(P.DisplayName.size()), SQLITE_TRANSIENT);
                    sqlite3_bind_int(Guard.Get(), 5, P.TeamId);
                    sqlite3_bind_int(Guard.Get(), 6, P.TileIndex);
                    sqlite3_bind_int(Guard.Get(), 7, P.Balance);
                    sqlite3_bind_int(Guard.Get(), 8, P.NetWorth);
                    sqlite3_bind_int(Guard.Get(), 9, P.bInJail ? 1 : 0);
                    sqlite3_bind_int(Guard.Get(), 10, P.JailTurnsRemaining);
                    sqlite3_bind_int(Guard.Get(), 11, P.bBankrupt ? 1 : 0);
                    sqlite3_bind_int(Guard.Get(), 12, P.bDisconnected ? 1 : 0);
                    sqlite3_bind_int(Guard.Get(), 13, P.FinalRank);
                    if (sqlite3_step(Guard.Get()) != SQLITE_DONE)
                    {
                        return Rollback();
                    }
                }
            }

            // Replace properties
            if (!DeleteByMatchId("DELETE FROM match_properties WHERE match_id = ?1;", MatchId))
            {
                return Rollback();
            }
            {
                static constexpr const char* Sql =
                    "INSERT INTO match_properties ("
                    "  match_id, tile_index, owner_player_id, building_tier, mortgaged"
                    ") VALUES (?1, ?2, ?3, ?4, ?5);";
                sqlite3_stmt* Raw = nullptr;
                if (sqlite3_prepare_v2(Db, Sql, -1, &Raw, nullptr) != SQLITE_OK)
                {
                    return Rollback();
                }
                MatchDbDetail::FStmtGuard Guard(Raw);
                for (const auto& Prop : Snapshot.Properties)
                {
                    if (Prop.BuildingTier < 0 || Prop.BuildingTier > 4)
                    {
                        return Rollback();
                    }
                    sqlite3_reset(Guard.Get());
                    sqlite3_clear_bindings(Guard.Get());
                    sqlite3_bind_int64(Guard.Get(), 1, MatchId);
                    sqlite3_bind_int(Guard.Get(), 2, Prop.TileIndex);
                    sqlite3_bind_int(Guard.Get(), 3, Prop.OwnerPlayerId);
                    sqlite3_bind_int(Guard.Get(), 4, Prop.BuildingTier);
                    sqlite3_bind_int(Guard.Get(), 5, Prop.bMortgaged ? 1 : 0);
                    if (sqlite3_step(Guard.Get()) != SQLITE_DONE)
                    {
                        return Rollback();
                    }
                }
            }

            if (!ExecSql("COMMIT;"))
            {
                return Rollback();
            }
            return true;
        }

        [[nodiscard]] std::optional<FMatchSnapshotRecord> LoadMatchSnapshot(std::int64_t MatchId) const
        {
            if (!Db || MatchId <= 0)
            {
                return std::nullopt;
            }
            FMatchSnapshotRecord Out{};
            {
                static constexpr const char* Sql =
                    "SELECT mode, theme, play_mode, status, round_number, max_rounds, active_player_id, "
                    "       turn_phase, winner_player_id, end_reason, started_at_utc, updated_at_utc, finished_at_utc "
                    "FROM matches WHERE match_id = ?1;";
                sqlite3_stmt* Raw = nullptr;
                if (sqlite3_prepare_v2(Db, Sql, -1, &Raw, nullptr) != SQLITE_OK)
                {
                    return std::nullopt;
                }
                MatchDbDetail::FStmtGuard Guard(Raw);
                sqlite3_bind_int64(Guard.Get(), 1, MatchId);
                if (sqlite3_step(Guard.Get()) != SQLITE_ROW)
                {
                    return std::nullopt;
                }
                auto& M = Out.Meta;
                M.Mode = MatchDbDetail::ReadText(Guard.Get(), 0);
                M.Theme = MatchDbDetail::ReadText(Guard.Get(), 1);
                M.PlayMode = MatchDbDetail::ReadText(Guard.Get(), 2);
                M.Status = MatchDbDetail::ReadText(Guard.Get(), 3);
                M.RoundNumber = sqlite3_column_int(Guard.Get(), 4);
                M.MaxRounds = sqlite3_column_int(Guard.Get(), 5);
                M.ActivePlayerId = sqlite3_column_int(Guard.Get(), 6);
                M.TurnPhase = MatchDbDetail::ReadText(Guard.Get(), 7);
                M.WinnerPlayerId = sqlite3_column_int(Guard.Get(), 8);
                M.EndReason = MatchDbDetail::ReadText(Guard.Get(), 9);
                M.StartedAtUtc = sqlite3_column_int64(Guard.Get(), 10);
                M.UpdatedAtUtc = sqlite3_column_int64(Guard.Get(), 11);
                M.FinishedAtUtc = sqlite3_column_int64(Guard.Get(), 12);
            }

            {
                static constexpr const char* Sql =
                    "SELECT match_player_id, account_id, display_name, team_id, tile_index, "
                    "       balance, net_worth, in_jail, jail_turns_remaining, bankrupt, disconnected, final_rank "
                    "FROM match_players WHERE match_id = ?1 ORDER BY match_player_id ASC;";
                sqlite3_stmt* Raw = nullptr;
                if (sqlite3_prepare_v2(Db, Sql, -1, &Raw, nullptr) != SQLITE_OK)
                {
                    return std::nullopt;
                }
                MatchDbDetail::FStmtGuard Guard(Raw);
                sqlite3_bind_int64(Guard.Get(), 1, MatchId);
                while (sqlite3_step(Guard.Get()) == SQLITE_ROW)
                {
                    FMatchPlayerSnapshot P{};
                    P.MatchPlayerId = sqlite3_column_int(Guard.Get(), 0);
                    P.AccountId = sqlite3_column_int64(Guard.Get(), 1);
                    P.DisplayName = MatchDbDetail::ReadText(Guard.Get(), 2);
                    P.TeamId = sqlite3_column_int(Guard.Get(), 3);
                    P.TileIndex = sqlite3_column_int(Guard.Get(), 4);
                    P.Balance = sqlite3_column_int(Guard.Get(), 5);
                    P.NetWorth = sqlite3_column_int(Guard.Get(), 6);
                    P.bInJail = sqlite3_column_int(Guard.Get(), 7) != 0;
                    P.JailTurnsRemaining = sqlite3_column_int(Guard.Get(), 8);
                    P.bBankrupt = sqlite3_column_int(Guard.Get(), 9) != 0;
                    P.bDisconnected = sqlite3_column_int(Guard.Get(), 10) != 0;
                    P.FinalRank = sqlite3_column_int(Guard.Get(), 11);
                    Out.Players.push_back(std::move(P));
                }
            }

            {
                static constexpr const char* Sql =
                    "SELECT tile_index, owner_player_id, building_tier, mortgaged "
                    "FROM match_properties WHERE match_id = ?1 ORDER BY tile_index ASC;";
                sqlite3_stmt* Raw = nullptr;
                if (sqlite3_prepare_v2(Db, Sql, -1, &Raw, nullptr) != SQLITE_OK)
                {
                    return std::nullopt;
                }
                MatchDbDetail::FStmtGuard Guard(Raw);
                sqlite3_bind_int64(Guard.Get(), 1, MatchId);
                while (sqlite3_step(Guard.Get()) == SQLITE_ROW)
                {
                    FMatchPropertySnapshot Prop{};
                    Prop.TileIndex = sqlite3_column_int(Guard.Get(), 0);
                    Prop.OwnerPlayerId = sqlite3_column_int(Guard.Get(), 1);
                    Prop.BuildingTier = sqlite3_column_int(Guard.Get(), 2);
                    Prop.bMortgaged = sqlite3_column_int(Guard.Get(), 3) != 0;
                    Out.Properties.push_back(Prop);
                }
            }

            return Out;
        }

        [[nodiscard]] std::optional<std::int64_t> FindLatestInProgressMatchId() const
        {
            if (!Db)
            {
                return std::nullopt;
            }
            static constexpr const char* Sql =
                "SELECT match_id FROM matches WHERE status = 'InProgress' "
                "ORDER BY updated_at_utc DESC, match_id DESC LIMIT 1;";
            sqlite3_stmt* Raw = nullptr;
            if (sqlite3_prepare_v2(Db, Sql, -1, &Raw, nullptr) != SQLITE_OK)
            {
                return std::nullopt;
            }
            MatchDbDetail::FStmtGuard Guard(Raw);
            if (sqlite3_step(Guard.Get()) == SQLITE_ROW)
            {
                return sqlite3_column_int64(Guard.Get(), 0);
            }
            return std::nullopt;
        }

        [[nodiscard]] bool RecordTransfer(std::int64_t MatchId, const FMatchTransferRecord& Transfer)
        {
            if (!Db || MatchId <= 0 || Transfer.Amount < 0 ||
                Transfer.FromPlayerId < BankParticipantId ||
                Transfer.ToPlayerId < BankParticipantId)
            {
                return false;
            }
            static constexpr const char* Sql =
                "INSERT INTO match_transfers ("
                "  match_id, turn_number, from_player_id, to_player_id, category, amount, tile_index"
                ") VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7);";
            sqlite3_stmt* Raw = nullptr;
            if (sqlite3_prepare_v2(Db, Sql, -1, &Raw, nullptr) != SQLITE_OK)
            {
                return false;
            }
            MatchDbDetail::FStmtGuard Guard(Raw);
            const char* CatStr = TransferCategoryToString(Transfer.Category);
            sqlite3_bind_int64(Guard.Get(), 1, MatchId);
            sqlite3_bind_int(Guard.Get(), 2, Transfer.TurnNumber);
            sqlite3_bind_int(Guard.Get(), 3, Transfer.FromPlayerId);
            sqlite3_bind_int(Guard.Get(), 4, Transfer.ToPlayerId);
            sqlite3_bind_text(Guard.Get(), 5, CatStr, -1, SQLITE_STATIC);
            sqlite3_bind_int64(Guard.Get(), 6, Transfer.Amount);
            sqlite3_bind_int(Guard.Get(), 7, Transfer.TileIndex);
            return sqlite3_step(Guard.Get()) == SQLITE_DONE;
        }

        [[nodiscard]] bool RecordDiceRoll(std::int64_t MatchId, const FMatchDiceRollRecord& Roll)
        {
            if (!Db || MatchId <= 0 ||
                Roll.PlayerId < 0 ||
                Roll.Die1 < 1 || Roll.Die1 > 6 ||
                Roll.Die2 < 1 || Roll.Die2 > 6 ||
                Roll.StepsMoved < 0)
            {
                return false;
            }
            static constexpr const char* Sql =
                "INSERT INTO match_dice_rolls ("
                "  match_id, turn_number, player_id, die1, die2, dice_sum, is_double, steps_moved, from_tile, to_tile"
                ") VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10);";
            sqlite3_stmt* Raw = nullptr;
            if (sqlite3_prepare_v2(Db, Sql, -1, &Raw, nullptr) != SQLITE_OK)
            {
                return false;
            }
            MatchDbDetail::FStmtGuard Guard(Raw);
            const int DiceSum = Roll.Die1 + Roll.Die2;
            const int IsDouble = (Roll.Die1 == Roll.Die2) ? 1 : 0;
            sqlite3_bind_int64(Guard.Get(), 1, MatchId);
            sqlite3_bind_int(Guard.Get(), 2, Roll.TurnNumber);
            sqlite3_bind_int(Guard.Get(), 3, Roll.PlayerId);
            sqlite3_bind_int(Guard.Get(), 4, Roll.Die1);
            sqlite3_bind_int(Guard.Get(), 5, Roll.Die2);
            sqlite3_bind_int(Guard.Get(), 6, DiceSum);
            sqlite3_bind_int(Guard.Get(), 7, IsDouble);
            sqlite3_bind_int(Guard.Get(), 8, Roll.StepsMoved);
            sqlite3_bind_int(Guard.Get(), 9, Roll.FromTile);
            sqlite3_bind_int(Guard.Get(), 10, Roll.ToTile);
            return sqlite3_step(Guard.Get()) == SQLITE_DONE;
        }

        [[nodiscard]] std::optional<FMatchEndAnalytics> BuildMatchEndAnalytics(std::int64_t MatchId) const
        {
            const auto SnapOpt = LoadMatchSnapshot(MatchId);
            if (!SnapOpt)
            {
                return std::nullopt;
            }

            FMatchEndAnalytics Out{};
            Out.MatchId = MatchId;
            Out.Meta = SnapOpt->Meta;

            std::map<int, std::size_t> PlayerIdx;
            std::map<int, std::string> PlayerNames;
            Out.Players.reserve(SnapOpt->Players.size());
            for (const auto& P : SnapOpt->Players)
            {
                FPlayerMatchAnalytics Stat{};
                Stat.MatchPlayerId = P.MatchPlayerId;
                Stat.DisplayName = P.DisplayName;
                Stat.FinalBalance = P.Balance;
                Stat.FinalNetWorth = P.NetWorth;
                Stat.FinalRank = P.FinalRank;
                PlayerIdx[P.MatchPlayerId] = Out.Players.size();
                PlayerNames[P.MatchPlayerId] = P.DisplayName;
                Out.Players.push_back(std::move(Stat));
            }

            // Aggregate properties & building tiers per player
            for (const auto& Prop : SnapOpt->Properties)
            {
                const auto It = PlayerIdx.find(Prop.OwnerPlayerId);
                if (It == PlayerIdx.end())
                {
                    continue;
                }
                auto& Stat = Out.Players[It->second];
                ++Stat.OwnedPropertiesCount;
                if (Prop.BuildingTier == 1) ++Stat.HousesCount;
                else if (Prop.BuildingTier == 2) ++Stat.ApartmentsCount;
                else if (Prop.BuildingTier == 3) ++Stat.ComplexesCount;
                else if (Prop.BuildingTier == 4) ++Stat.SkyscrapersCount;
            }

            // Aggregate transfers
            std::map<std::pair<int, int>, FPlayerPairPayment> PairMap;
            {
                static constexpr const char* Sql =
                    "SELECT from_player_id, to_player_id, category, amount, tile_index "
                    "FROM match_transfers WHERE match_id = ?1;";
                sqlite3_stmt* Raw = nullptr;
                if (sqlite3_prepare_v2(Db, Sql, -1, &Raw, nullptr) != SQLITE_OK)
                {
                    return std::nullopt;
                }
                MatchDbDetail::FStmtGuard Guard(Raw);
                sqlite3_bind_int64(Guard.Get(), 1, MatchId);
                while (sqlite3_step(Guard.Get()) == SQLITE_ROW)
                {
                    const int FromId = sqlite3_column_int(Guard.Get(), 0);
                    const int ToId = sqlite3_column_int(Guard.Get(), 1);
                    const std::string Cat = MatchDbDetail::ReadText(Guard.Get(), 2);
                    const std::int64_t Amount = sqlite3_column_int64(Guard.Get(), 3);
                    const int TileIndex = sqlite3_column_int(Guard.Get(), 4);

                    const auto FromIt = (FromId >= 0) ? PlayerIdx.find(FromId) : PlayerIdx.end();
                    const auto ToIt = (ToId >= 0) ? PlayerIdx.find(ToId) : PlayerIdx.end();
                    const bool bFromKnownOrBank = (FromId == BankParticipantId) || (FromIt != PlayerIdx.end());
                    const bool bToKnownOrBank = (ToId == BankParticipantId) || (ToIt != PlayerIdx.end());
                    if (!bFromKnownOrBank || !bToKnownOrBank)
                    {
                        continue;
                    }

                    if (FromIt != PlayerIdx.end())
                    {
                        auto& Stat = Out.Players[FromIt->second];
                        Stat.TotalSpent = MatchDbDetail::SafeAddI64(Stat.TotalSpent, Amount);
                        if (Cat == "Tax")
                        {
                            Stat.TotalTaxPaid = MatchDbDetail::SafeAddI64(Stat.TotalTaxPaid, Amount);
                        }
                        else if (Cat == "Rent")
                        {
                            Stat.TotalRentPaid = MatchDbDetail::SafeAddI64(Stat.TotalRentPaid, Amount);
                        }
                    }

                    if (ToIt != PlayerIdx.end())
                    {
                        auto& Stat = Out.Players[ToIt->second];
                        Stat.TotalEarned = MatchDbDetail::SafeAddI64(Stat.TotalEarned, Amount);
                        if (Cat == "Rent")
                        {
                            Stat.TotalRentReceived = MatchDbDetail::SafeAddI64(Stat.TotalRentReceived, Amount);
                        }
                    }

                    if (Cat == "Tax")
                    {
                        Out.TotalMatchTaxPaid = MatchDbDetail::SafeAddI64(Out.TotalMatchTaxPaid, Amount);
                    }
                    if (Cat == "Rent")
                    {
                        Out.TotalMatchRentTransferred = MatchDbDetail::SafeAddI64(Out.TotalMatchRentTransferred, Amount);
                        if (Amount > Out.HighestRentPayment.Amount)
                        {
                            Out.HighestRentPayment = FHighestRentRecord{FromId, ToId, Amount, TileIndex};
                        }
                    }

                    if (FromId >= 0 && ToId >= 0 && FromId != ToId)
                    {
                        const auto Key = std::make_pair(FromId, ToId);
                        auto& Pair = PairMap[Key];
                        if (Pair.PaymentCount == 0)
                        {
                            Pair.FromPlayerId = FromId;
                            Pair.ToPlayerId = ToId;
                            Pair.FromDisplayName = PlayerNames[FromId];
                            Pair.ToDisplayName = PlayerNames[ToId];
                        }
                        Pair.TotalAmount = MatchDbDetail::SafeAddI64(Pair.TotalAmount, Amount);
                        ++Pair.PaymentCount;
                    }
                }
            }

            Out.PairwisePayments.reserve(PairMap.size());
            for (auto& Kv : PairMap)
            {
                Out.PairwisePayments.push_back(std::move(Kv.second));
            }
            std::sort(Out.PairwisePayments.begin(), Out.PairwisePayments.end(),
                      [](const FPlayerPairPayment& A, const FPlayerPairPayment& B) {
                          if (A.TotalAmount != B.TotalAmount) return A.TotalAmount > B.TotalAmount;
                          if (A.FromPlayerId != B.FromPlayerId) return A.FromPlayerId < B.FromPlayerId;
                          return A.ToPlayerId < B.ToPlayerId;
                      });

            // Aggregate dice rolls
            {
                static constexpr const char* Sql =
                    "SELECT player_id, dice_sum, is_double, steps_moved "
                    "FROM match_dice_rolls WHERE match_id = ?1;";
                sqlite3_stmt* Raw = nullptr;
                if (sqlite3_prepare_v2(Db, Sql, -1, &Raw, nullptr) != SQLITE_OK)
                {
                    return std::nullopt;
                }
                MatchDbDetail::FStmtGuard Guard(Raw);
                sqlite3_bind_int64(Guard.Get(), 1, MatchId);
                while (sqlite3_step(Guard.Get()) == SQLITE_ROW)
                {
                    const int PlayerId = sqlite3_column_int(Guard.Get(), 0);
                    const int DiceSum = sqlite3_column_int(Guard.Get(), 1);
                    const bool bIsDouble = sqlite3_column_int(Guard.Get(), 2) != 0;
                    const int StepsMoved = sqlite3_column_int(Guard.Get(), 3);

                    const auto It = PlayerIdx.find(PlayerId);
                    if (It == PlayerIdx.end())
                    {
                        continue;
                    }

                    Out.TotalMatchTilesMoved = MatchDbDetail::SafeAddI64(Out.TotalMatchTilesMoved, StepsMoved);
                    if (DiceSum >= 2 && DiceSum <= 12)
                    {
                        ++Out.GlobalDiceSumHistogram[static_cast<std::size_t>(DiceSum)];
                    }

                    auto& Stat = Out.Players[It->second];
                    ++Stat.DiceRollCount;
                    Stat.TotalTilesMoved = MatchDbDetail::SafeAddI64(Stat.TotalTilesMoved, StepsMoved);
                    if (bIsDouble)
                    {
                        ++Stat.DoublesCount;
                    }
                    if (DiceSum >= 2 && DiceSum <= 12)
                    {
                        ++Stat.DiceSumHistogram[static_cast<std::size_t>(DiceSum)];
                    }
                }
            }

            for (auto& Stat : Out.Players)
            {
                MatchDbDetail::ComputeMostAndLeastRolled(
                    Stat.DiceSumHistogram,
                    Stat.MostRolledSum,
                    Stat.MostRolledCount,
                    Stat.LeastRolledSum,
                    Stat.LeastRolledCount);
            }
            MatchDbDetail::ComputeMostAndLeastRolled(
                Out.GlobalDiceSumHistogram,
                Out.GlobalMostRolledSum,
                Out.GlobalMostRolledCount,
                Out.GlobalLeastRolledSum,
                Out.GlobalLeastRolledCount);

            return Out;
        }

    private:
        [[nodiscard]] bool ExecSql(const char* Sql) const
        {
            char* ErrMsg = nullptr;
            const int Rc = sqlite3_exec(Db, Sql, nullptr, nullptr, &ErrMsg);
            if (ErrMsg)
            {
                sqlite3_free(ErrMsg);
            }
            return Rc == SQLITE_OK;
        }

        [[nodiscard]] bool DeleteByMatchId(const char* Sql, std::int64_t MatchId) const
        {
            sqlite3_stmt* Raw = nullptr;
            if (sqlite3_prepare_v2(Db, Sql, -1, &Raw, nullptr) != SQLITE_OK)
            {
                return false;
            }
            MatchDbDetail::FStmtGuard Guard(Raw);
            sqlite3_bind_int64(Guard.Get(), 1, MatchId);
            return sqlite3_step(Guard.Get()) == SQLITE_DONE;
        }

        [[nodiscard]] bool TableExists(const char* TableName) const
        {
            static constexpr const char* Sql =
                "SELECT 1 FROM sqlite_master WHERE type='table' AND name=?1 LIMIT 1;";
            sqlite3_stmt* Raw = nullptr;
            if (sqlite3_prepare_v2(Db, Sql, -1, &Raw, nullptr) != SQLITE_OK)
            {
                return false;
            }
            MatchDbDetail::FStmtGuard Guard(Raw);
            sqlite3_bind_text(Guard.Get(), 1, TableName, -1, SQLITE_STATIC);
            return sqlite3_step(Guard.Get()) == SQLITE_ROW;
        }

        [[nodiscard]] bool RunMigrations()
        {
            static constexpr const char* CreateMigrations =
                "CREATE TABLE IF NOT EXISTS schema_migrations ("
                "  version INTEGER PRIMARY KEY,"
                "  applied_at_utc INTEGER NOT NULL"
                ");";
            if (!ExecSql(CreateMigrations))
            {
                return false;
            }

            if (!ExecSql("BEGIN IMMEDIATE TRANSACTION;"))
            {
                return false;
            }
            auto SafeRollback = [&]() {
                if (!sqlite3_get_autocommit(Db))
                {
                    (void)ExecSql("ROLLBACK;");
                }
            };

            int CurrentVersion = 0;
            {
                static constexpr const char* SelectMax =
                    "SELECT COALESCE(MAX(version), 0) FROM schema_migrations;";
                sqlite3_stmt* Raw = nullptr;
                if (sqlite3_prepare_v2(Db, SelectMax, -1, &Raw, nullptr) != SQLITE_OK)
                {
                    SafeRollback();
                    return false;
                }
                MatchDbDetail::FStmtGuard Guard(Raw);
                if (sqlite3_step(Guard.Get()) == SQLITE_ROW)
                {
                    CurrentVersion = sqlite3_column_int(Guard.Get(), 0);
                }
            }

            auto InsertVersion = [&](int Version) -> bool {
                static constexpr const char* Sql =
                    "INSERT OR IGNORE INTO schema_migrations (version, applied_at_utc) VALUES (?1, ?2);";
                sqlite3_stmt* Raw = nullptr;
                if (sqlite3_prepare_v2(Db, Sql, -1, &Raw, nullptr) != SQLITE_OK)
                {
                    return false;
                }
                MatchDbDetail::FStmtGuard Guard(Raw);
                sqlite3_bind_int(Guard.Get(), 1, Version);
                sqlite3_bind_int64(Guard.Get(), 2, MatchDbDetail::NowUtcSeconds());
                return sqlite3_step(Guard.Get()) == SQLITE_DONE;
            };

            if (CurrentVersion < 1)
            {
                static constexpr const char* CreateAccountsV1 =
                    "CREATE TABLE IF NOT EXISTS accounts ("
                    "  account_id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "  profile_handle TEXT NOT NULL UNIQUE COLLATE NOCASE,"
                    "  display_name TEXT NOT NULL,"
                    "  preferred_match_player_id INTEGER NOT NULL DEFAULT -1,"
                    "  created_at_utc INTEGER NOT NULL,"
                    "  updated_at_utc INTEGER NOT NULL"
                    ");";
                if (!ExecSql(CreateAccountsV1) || !InsertVersion(1))
                {
                    SafeRollback();
                    return false;
                }
                CurrentVersion = 1;
            }

            const bool bHasMatches = TableExists("matches");
            if (CurrentVersion < 2 || !bHasMatches)
            {
                static constexpr const char* CreateV2 =
                    "CREATE TABLE IF NOT EXISTS matches ("
                    "  match_id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "  mode TEXT NOT NULL,"
                    "  theme TEXT NOT NULL,"
                    "  play_mode TEXT NOT NULL,"
                    "  status TEXT NOT NULL,"
                    "  round_number INTEGER NOT NULL,"
                    "  max_rounds INTEGER NOT NULL,"
                    "  active_player_id INTEGER NOT NULL,"
                    "  turn_phase TEXT NOT NULL,"
                    "  winner_player_id INTEGER NOT NULL DEFAULT -1,"
                    "  end_reason TEXT NOT NULL DEFAULT '',"
                    "  started_at_utc INTEGER NOT NULL,"
                    "  updated_at_utc INTEGER NOT NULL,"
                    "  finished_at_utc INTEGER NOT NULL DEFAULT 0"
                    ");"
                    "CREATE TABLE IF NOT EXISTS match_players ("
                    "  match_id INTEGER NOT NULL,"
                    "  match_player_id INTEGER NOT NULL,"
                    "  account_id INTEGER NOT NULL DEFAULT 0,"
                    "  display_name TEXT NOT NULL,"
                    "  team_id INTEGER NOT NULL DEFAULT -1,"
                    "  tile_index INTEGER NOT NULL DEFAULT 0,"
                    "  balance INTEGER NOT NULL DEFAULT 0,"
                    "  net_worth INTEGER NOT NULL DEFAULT 0,"
                    "  in_jail INTEGER NOT NULL DEFAULT 0,"
                    "  jail_turns_remaining INTEGER NOT NULL DEFAULT 0,"
                    "  bankrupt INTEGER NOT NULL DEFAULT 0,"
                    "  disconnected INTEGER NOT NULL DEFAULT 0,"
                    "  final_rank INTEGER NOT NULL DEFAULT 0,"
                    "  PRIMARY KEY (match_id, match_player_id),"
                    "  FOREIGN KEY (match_id) REFERENCES matches(match_id) ON DELETE CASCADE"
                    ");"
                    "CREATE TABLE IF NOT EXISTS match_properties ("
                    "  match_id INTEGER NOT NULL,"
                    "  tile_index INTEGER NOT NULL,"
                    "  owner_player_id INTEGER NOT NULL,"
                    "  building_tier INTEGER NOT NULL DEFAULT 0,"
                    "  mortgaged INTEGER NOT NULL DEFAULT 0,"
                    "  PRIMARY KEY (match_id, tile_index),"
                    "  FOREIGN KEY (match_id) REFERENCES matches(match_id) ON DELETE CASCADE"
                    ");"
                    "CREATE TABLE IF NOT EXISTS match_transfers ("
                    "  transfer_id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "  match_id INTEGER NOT NULL,"
                    "  turn_number INTEGER NOT NULL,"
                    "  from_player_id INTEGER NOT NULL,"
                    "  to_player_id INTEGER NOT NULL,"
                    "  category TEXT NOT NULL,"
                    "  amount INTEGER NOT NULL,"
                    "  tile_index INTEGER NOT NULL DEFAULT -1,"
                    "  FOREIGN KEY (match_id) REFERENCES matches(match_id) ON DELETE CASCADE"
                    ");"
                    "CREATE TABLE IF NOT EXISTS match_dice_rolls ("
                    "  roll_id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "  match_id INTEGER NOT NULL,"
                    "  turn_number INTEGER NOT NULL,"
                    "  player_id INTEGER NOT NULL,"
                    "  die1 INTEGER NOT NULL,"
                    "  die2 INTEGER NOT NULL,"
                    "  dice_sum INTEGER NOT NULL,"
                    "  is_double INTEGER NOT NULL,"
                    "  steps_moved INTEGER NOT NULL,"
                    "  from_tile INTEGER NOT NULL,"
                    "  to_tile INTEGER NOT NULL,"
                    "  FOREIGN KEY (match_id) REFERENCES matches(match_id) ON DELETE CASCADE"
                    ");"
                    "CREATE INDEX IF NOT EXISTS idx_match_transfers_match_id ON match_transfers(match_id);"
                    "CREATE INDEX IF NOT EXISTS idx_match_dice_rolls_match_id ON match_dice_rolls(match_id);";

                if (!ExecSql(CreateV2) || !InsertVersion(2))
                {
                    SafeRollback();
                    return false;
                }
                CurrentVersion = 2;
            }

            if (!ExecSql("COMMIT;"))
            {
                SafeRollback();
                return false;
            }

            SchemaVersion = CurrentVersion;
            return true;
        }

        sqlite3* Db = nullptr;
        int SchemaVersion = 0;
    };
} // namespace CityGames
