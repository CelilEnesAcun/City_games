#pragma once

#include <sqlite3.h>

#include <algorithm>
#include <cstdint>
#include <ctime>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace CityGames
{
    inline constexpr int ProfileSchemaVersion = 3;
    inline constexpr int MinDisplayNameCodePoints = 1;
    inline constexpr int MaxDisplayNameCodePoints = 32;
    inline constexpr int MinPlayerNumber = 1;
    inline constexpr int MaxPlayerNumber = 5;
    inline constexpr int MinPlayersToStart = 2;

    inline constexpr int TeamNone = 0;
    inline constexpr int TeamOne = 1;
    inline constexpr int TeamTwo = 2;
    inline constexpr int MaxPlayersPerTeam = 2;

    enum class ELobbyPlayMode
    {
        FreeForAll,
        Teams2v2
    };

    enum class EProfileStatus
    {
        Ok,
        NotOpen,
        DatabaseError,
        InvalidDisplayName,
        DuplicateDisplayName,
        NotFound,
        LobbyFull,
        MatchAlreadyStarted,
        ProfileAlreadyInLobby,
        NotEnoughPlayers,
        TeamsDisabled,
        InvalidTeam,
        TeamFull,
        UnbalancedTeams
    };

    struct FPlayerProfileRecord
    {
        std::int64_t ProfileId = 0;
        std::string DisplayName;
        std::int64_t CreatedAtUtc = 0;
        std::int64_t UpdatedAtUtc = 0;
    };

    struct FProfileResult
    {
        EProfileStatus Status = EProfileStatus::DatabaseError;
        std::optional<FPlayerProfileRecord> Profile;
        std::string ErrorMessage;

        [[nodiscard]] bool IsOk() const noexcept
        {
            return Status == EProfileStatus::Ok;
        }
    };

    // Replicated to all clients in lobby/match.
    // PlayerNumber is 1-based (1..5). TurnOrder is 0 before start, 1..N after shuffle.
    // TeamId is 0 (FreeForAll) or 1/2 (Teams2v2).
    struct FReplicatedProfileSummary
    {
        int PlayerNumber = 0;
        std::string DisplayName;
        int TeamId = TeamNone;
        int TurnOrder = 0;
    };

    struct FLobbyProfileEntry
    {
        int PlayerNumber = 0;
        std::int64_t ProfileId = 0;
        std::string DisplayName;
        int TeamId = TeamNone;
        int TurnOrder = 0;
    };

    namespace ProfileDetail
    {
        [[nodiscard]] inline std::int64_t NowUtcSeconds() noexcept
        {
            return static_cast<std::int64_t>(std::time(nullptr));
        }

        [[nodiscard]] inline std::string TrimAsciiWhitespace(std::string_view Input)
        {
            std::size_t Begin = 0;
            while (Begin < Input.size() &&
                   (Input[Begin] == ' ' || Input[Begin] == '\t' ||
                    Input[Begin] == '\r' || Input[Begin] == '\n'))
            {
                ++Begin;
            }
            std::size_t End = Input.size();
            while (End > Begin &&
                   (Input[End - 1] == ' ' || Input[End - 1] == '\t' ||
                    Input[End - 1] == '\r' || Input[End - 1] == '\n'))
            {
                --End;
            }
            return std::string(Input.substr(Begin, End - Begin));
        }

        // Counts valid UTF-8 code points and rejects ASCII control chars,
        // overlong encodings, UTF-16 surrogates (U+D800..U+DFFF), and > U+10FFFF.
        [[nodiscard]] inline bool CountValidUtf8CodePoints(std::string_view Text, int& OutCount)
        {
            OutCount = 0;
            std::size_t i = 0;
            while (i < Text.size())
            {
                const auto B0 = static_cast<unsigned char>(Text[i]);
                std::size_t SeqLen = 0;
                if (B0 < 0x80)
                {
                    if (B0 < 0x20 || B0 == 0x7F)
                    {
                        return false;
                    }
                    SeqLen = 1;
                }
                else if ((B0 & 0xE0) == 0xC0)
                {
                    if (B0 < 0xC2 || i + 1 >= Text.size())
                    {
                        return false;
                    }
                    const auto B1 = static_cast<unsigned char>(Text[i + 1]);
                    if ((B1 & 0xC0) != 0x80)
                    {
                        return false;
                    }
                    SeqLen = 2;
                }
                else if ((B0 & 0xF0) == 0xE0)
                {
                    if (i + 2 >= Text.size())
                    {
                        return false;
                    }
                    const auto B1 = static_cast<unsigned char>(Text[i + 1]);
                    const auto B2 = static_cast<unsigned char>(Text[i + 2]);
                    if ((B1 & 0xC0) != 0x80 || (B2 & 0xC0) != 0x80)
                    {
                        return false;
                    }
                    if ((B0 == 0xE0 && B1 < 0xA0) || (B0 == 0xED && B1 >= 0xA0))
                    {
                        return false;
                    }
                    SeqLen = 3;
                }
                else if ((B0 & 0xF8) == 0xF0)
                {
                    if (B0 > 0xF4 || i + 3 >= Text.size())
                    {
                        return false;
                    }
                    const auto B1 = static_cast<unsigned char>(Text[i + 1]);
                    const auto B2 = static_cast<unsigned char>(Text[i + 2]);
                    const auto B3 = static_cast<unsigned char>(Text[i + 3]);
                    if ((B1 & 0xC0) != 0x80 || (B2 & 0xC0) != 0x80 || (B3 & 0xC0) != 0x80)
                    {
                        return false;
                    }
                    if ((B0 == 0xF0 && B1 < 0x90) || (B0 == 0xF4 && B1 > 0x8F))
                    {
                        return false;
                    }
                    SeqLen = 4;
                }
                else
                {
                    return false;
                }
                i += SeqLen;
                ++OutCount;
            }
            return true;
        }

        [[nodiscard]] inline bool ValidateDisplayName(std::string_view Raw, std::string& OutNormalized)
        {
            OutNormalized = TrimAsciiWhitespace(Raw);
            int CodePoints = 0;
            if (!CountValidUtf8CodePoints(OutNormalized, CodePoints))
            {
                return false;
            }
            return CodePoints >= MinDisplayNameCodePoints &&
                   CodePoints <= MaxDisplayNameCodePoints;
        }

        [[nodiscard]] inline std::string ReadColumnText(sqlite3_stmt* Stmt, int Col)
        {
            const unsigned char* Ptr = sqlite3_column_text(Stmt, Col);
            if (!Ptr)
            {
                return {};
            }
            const int Bytes = sqlite3_column_bytes(Stmt, Col);
            return std::string(reinterpret_cast<const char*>(Ptr), static_cast<std::size_t>(Bytes));
        }

        class FSqliteStmtGuard
        {
        public:
            explicit FSqliteStmtGuard(sqlite3_stmt* InStmt = nullptr) noexcept : Stmt(InStmt) {}
            ~FSqliteStmtGuard()
            {
                if (Stmt)
                {
                    sqlite3_finalize(Stmt);
                }
            }
            FSqliteStmtGuard(const FSqliteStmtGuard&) = delete;
            FSqliteStmtGuard& operator=(const FSqliteStmtGuard&) = delete;
            [[nodiscard]] sqlite3_stmt* Get() const noexcept { return Stmt; }

        private:
            sqlite3_stmt* Stmt = nullptr;
        };
    } // namespace ProfileDetail

    // Simplified name-only local LAN persistent player store backed by SQLite.
    // No account creation screen, no account handle, no password.
    class FCityProfileStore
    {
    public:
        FCityProfileStore() = default;
        ~FCityProfileStore()
        {
            Close();
        }

        FCityProfileStore(const FCityProfileStore&) = delete;
        FCityProfileStore& operator=(const FCityProfileStore&) = delete;

        FCityProfileStore(FCityProfileStore&& Other) noexcept
            : Db(Other.Db), SchemaVersion(Other.SchemaVersion)
        {
            Other.Db = nullptr;
            Other.SchemaVersion = 0;
        }

        FCityProfileStore& operator=(FCityProfileStore&& Other) noexcept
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

        [[nodiscard]] FProfileResult Open(const std::string& DbPath)
        {
            Close();
            if (DbPath.empty())
            {
                return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, "Database path is empty"};
            }
            const int Rc = sqlite3_open_v2(
                DbPath.c_str(),
                &Db,
                SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE,
                nullptr);
            if (Rc != SQLITE_OK || !Db)
            {
                const std::string Msg = Db ? sqlite3_errmsg(Db) : "sqlite3_open_v2 failed";
                Close();
                return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, Msg};
            }

            sqlite3_busy_timeout(Db, 5000);
            if (!ExecSql("PRAGMA journal_mode=WAL;") || !ExecSql("PRAGMA foreign_keys=ON;"))
            {
                const std::string Msg = sqlite3_errmsg(Db);
                Close();
                return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, Msg};
            }

            const FProfileResult MigRes = RunMigrations();
            if (!MigRes.IsOk())
            {
                Close();
                return MigRes;
            }
            return FProfileResult{EProfileStatus::Ok, std::nullopt, {}};
        }

        // Single-step entry: finds existing profile by DisplayName (case-insensitive)
        // or creates a new one automatically.
        [[nodiscard]] FProfileResult EnterWithDisplayName(std::string_view RawDisplayName)
        {
            if (!Db)
            {
                return FProfileResult{EProfileStatus::NotOpen, std::nullopt, "Profile store is not open"};
            }
            std::string DisplayName;
            if (!ProfileDetail::ValidateDisplayName(RawDisplayName, DisplayName))
            {
                return FProfileResult{
                    EProfileStatus::InvalidDisplayName,
                    std::nullopt,
                    "Display name must be 1-32 valid UTF-8 characters"};
            }

            // Look up existing profile first.
            if (auto Existing = FindByDisplayName(DisplayName); Existing.IsOk())
            {
                return Existing;
            }

            const std::int64_t Now = ProfileDetail::NowUtcSeconds();
            static constexpr const char* Sql =
                "INSERT INTO local_players (display_name, created_at_utc, updated_at_utc) "
                "VALUES (?1, ?2, ?3);";
            sqlite3_stmt* RawStmt = nullptr;
            if (sqlite3_prepare_v2(Db, Sql, -1, &RawStmt, nullptr) != SQLITE_OK)
            {
                return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, sqlite3_errmsg(Db)};
            }
            ProfileDetail::FSqliteStmtGuard Guard(RawStmt);
            sqlite3_bind_text(Guard.Get(), 1, DisplayName.c_str(), static_cast<int>(DisplayName.size()), SQLITE_TRANSIENT);
            sqlite3_bind_int64(Guard.Get(), 2, Now);
            sqlite3_bind_int64(Guard.Get(), 3, Now);

            const int StepRc = sqlite3_step(Guard.Get());
            if (StepRc == SQLITE_CONSTRAINT || StepRc == SQLITE_CONSTRAINT_UNIQUE)
            {
                return FindByDisplayName(DisplayName);
            }
            if (StepRc != SQLITE_DONE)
            {
                return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, sqlite3_errmsg(Db)};
            }

            const std::int64_t NewId = sqlite3_last_insert_rowid(Db);
            return FProfileResult{
                EProfileStatus::Ok,
                FPlayerProfileRecord{NewId, DisplayName, Now, Now},
                {}};
        }

        [[nodiscard]] FProfileResult UpdateDisplayName(std::int64_t ProfileId, std::string_view RawNewDisplayName)
        {
            if (!Db)
            {
                return FProfileResult{EProfileStatus::NotOpen, std::nullopt, "Profile store is not open"};
            }
            if (ProfileId <= 0)
            {
                return FProfileResult{EProfileStatus::NotFound, std::nullopt, "Profile not found"};
            }
            std::string NewDisplayName;
            if (!ProfileDetail::ValidateDisplayName(RawNewDisplayName, NewDisplayName))
            {
                return FProfileResult{
                    EProfileStatus::InvalidDisplayName,
                    std::nullopt,
                    "Display name must be 1-32 valid UTF-8 characters"};
            }

            const std::int64_t Now = ProfileDetail::NowUtcSeconds();
            static constexpr const char* Sql =
                "UPDATE local_players SET display_name = ?1, updated_at_utc = ?2 WHERE profile_id = ?3;";
            sqlite3_stmt* RawStmt = nullptr;
            if (sqlite3_prepare_v2(Db, Sql, -1, &RawStmt, nullptr) != SQLITE_OK)
            {
                return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, sqlite3_errmsg(Db)};
            }
            ProfileDetail::FSqliteStmtGuard Guard(RawStmt);
            sqlite3_bind_text(Guard.Get(), 1, NewDisplayName.c_str(), static_cast<int>(NewDisplayName.size()), SQLITE_TRANSIENT);
            sqlite3_bind_int64(Guard.Get(), 2, Now);
            sqlite3_bind_int64(Guard.Get(), 3, ProfileId);

            const int StepRc = sqlite3_step(Guard.Get());
            if (StepRc == SQLITE_CONSTRAINT || StepRc == SQLITE_CONSTRAINT_UNIQUE)
            {
                return FProfileResult{
                    EProfileStatus::DuplicateDisplayName,
                    std::nullopt,
                    "Display name already exists"};
            }
            if (StepRc != SQLITE_DONE)
            {
                return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, sqlite3_errmsg(Db)};
            }
            if (sqlite3_changes(Db) == 0)
            {
                return FProfileResult{EProfileStatus::NotFound, std::nullopt, "Profile not found"};
            }
            return FindProfileById(ProfileId);
        }

        [[nodiscard]] FProfileResult FindProfileById(std::int64_t ProfileId) const
        {
            if (!Db)
            {
                return FProfileResult{EProfileStatus::NotOpen, std::nullopt, "Profile store is not open"};
            }
            if (ProfileId <= 0)
            {
                return FProfileResult{EProfileStatus::NotFound, std::nullopt, "Profile not found"};
            }
            static constexpr const char* Sql =
                "SELECT profile_id, display_name, created_at_utc, updated_at_utc "
                "FROM local_players WHERE profile_id = ?1;";
            sqlite3_stmt* RawStmt = nullptr;
            if (sqlite3_prepare_v2(Db, Sql, -1, &RawStmt, nullptr) != SQLITE_OK)
            {
                return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, sqlite3_errmsg(Db)};
            }
            ProfileDetail::FSqliteStmtGuard Guard(RawStmt);
            sqlite3_bind_int64(Guard.Get(), 1, ProfileId);

            const int StepRc = sqlite3_step(Guard.Get());
            if (StepRc == SQLITE_ROW)
            {
                return FProfileResult{EProfileStatus::Ok, ReadProfileRow(Guard.Get()), {}};
            }
            if (StepRc == SQLITE_DONE)
            {
                return FProfileResult{EProfileStatus::NotFound, std::nullopt, "Profile not found"};
            }
            return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, sqlite3_errmsg(Db)};
        }

        [[nodiscard]] std::vector<FPlayerProfileRecord> ListProfiles() const
        {
            std::vector<FPlayerProfileRecord> Out;
            if (!Db)
            {
                return Out;
            }
            static constexpr const char* Sql =
                "SELECT profile_id, display_name, created_at_utc, updated_at_utc "
                "FROM local_players ORDER BY profile_id ASC;";
            sqlite3_stmt* RawStmt = nullptr;
            if (sqlite3_prepare_v2(Db, Sql, -1, &RawStmt, nullptr) != SQLITE_OK)
            {
                return Out;
            }
            ProfileDetail::FSqliteStmtGuard Guard(RawStmt);
            while (sqlite3_step(Guard.Get()) == SQLITE_ROW)
            {
                Out.push_back(ReadProfileRow(Guard.Get()));
            }
            return Out;
        }

    private:
        [[nodiscard]] FProfileResult FindByDisplayName(std::string_view DisplayName) const
        {
            static constexpr const char* Sql =
                "SELECT profile_id, display_name, created_at_utc, updated_at_utc "
                "FROM local_players WHERE display_name = ?1 COLLATE NOCASE;";
            sqlite3_stmt* RawStmt = nullptr;
            if (sqlite3_prepare_v2(Db, Sql, -1, &RawStmt, nullptr) != SQLITE_OK)
            {
                return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, sqlite3_errmsg(Db)};
            }
            ProfileDetail::FSqliteStmtGuard Guard(RawStmt);
            sqlite3_bind_text(Guard.Get(), 1, DisplayName.data(), static_cast<int>(DisplayName.size()), SQLITE_TRANSIENT);

            const int StepRc = sqlite3_step(Guard.Get());
            if (StepRc == SQLITE_ROW)
            {
                return FProfileResult{EProfileStatus::Ok, ReadProfileRow(Guard.Get()), {}};
            }
            if (StepRc == SQLITE_DONE)
            {
                return FProfileResult{EProfileStatus::NotFound, std::nullopt, "Profile not found"};
            }
            return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, sqlite3_errmsg(Db)};
        }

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

        [[nodiscard]] bool TableExists(const char* TableName) const
        {
            static constexpr const char* Sql =
                "SELECT 1 FROM sqlite_master WHERE type='table' AND name=?1 LIMIT 1;";
            sqlite3_stmt* RawStmt = nullptr;
            if (sqlite3_prepare_v2(Db, Sql, -1, &RawStmt, nullptr) != SQLITE_OK)
            {
                return false;
            }
            ProfileDetail::FSqliteStmtGuard Guard(RawStmt);
            sqlite3_bind_text(Guard.Get(), 1, TableName, -1, SQLITE_STATIC);
            return sqlite3_step(Guard.Get()) == SQLITE_ROW;
        }

        [[nodiscard]] FProfileResult RunMigrations()
        {
            static constexpr const char* CreateMigrations =
                "CREATE TABLE IF NOT EXISTS schema_migrations ("
                "  version INTEGER PRIMARY KEY,"
                "  applied_at_utc INTEGER NOT NULL"
                ");";
            if (!ExecSql(CreateMigrations))
            {
                return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, sqlite3_errmsg(Db)};
            }

            if (!ExecSql("BEGIN IMMEDIATE TRANSACTION;"))
            {
                return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, sqlite3_errmsg(Db)};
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
                sqlite3_stmt* RawStmt = nullptr;
                if (sqlite3_prepare_v2(Db, SelectMax, -1, &RawStmt, nullptr) != SQLITE_OK)
                {
                    const std::string Msg = sqlite3_errmsg(Db);
                    SafeRollback();
                    return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, Msg};
                }
                ProfileDetail::FSqliteStmtGuard Guard(RawStmt);
                if (sqlite3_step(Guard.Get()) == SQLITE_ROW)
                {
                    CurrentVersion = sqlite3_column_int(Guard.Get(), 0);
                }
            }

            const bool bHasLocalPlayers = TableExists("local_players");
            if (CurrentVersion < ProfileSchemaVersion || !bHasLocalPlayers)
            {
                static constexpr const char* CreateLocalPlayers =
                    "CREATE TABLE IF NOT EXISTS local_players ("
                    "  profile_id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "  display_name TEXT NOT NULL UNIQUE COLLATE NOCASE,"
                    "  created_at_utc INTEGER NOT NULL,"
                    "  updated_at_utc INTEGER NOT NULL"
                    ");";
                if (!ExecSql(CreateLocalPlayers))
                {
                    const std::string Msg = sqlite3_errmsg(Db);
                    SafeRollback();
                    return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, Msg};
                }

                // Preserve display names if upgrading from legacy v1 accounts table.
                if (TableExists("accounts"))
                {
                    static constexpr const char* MigrateAccounts =
                        "INSERT OR IGNORE INTO local_players (display_name, created_at_utc, updated_at_utc) "
                        "SELECT display_name, created_at_utc, updated_at_utc FROM accounts;";
                    if (!ExecSql(MigrateAccounts))
                    {
                        const std::string Msg = sqlite3_errmsg(Db);
                        SafeRollback();
                        return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, Msg};
                    }
                }

                static constexpr const char* InsertVersion =
                    "INSERT OR IGNORE INTO schema_migrations (version, applied_at_utc) VALUES (?1, ?2);";
                sqlite3_stmt* RawStmt = nullptr;
                if (sqlite3_prepare_v2(Db, InsertVersion, -1, &RawStmt, nullptr) != SQLITE_OK)
                {
                    const std::string Msg = sqlite3_errmsg(Db);
                    SafeRollback();
                    return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, Msg};
                }
                ProfileDetail::FSqliteStmtGuard Guard(RawStmt);
                sqlite3_bind_int(Guard.Get(), 1, ProfileSchemaVersion);
                sqlite3_bind_int64(Guard.Get(), 2, ProfileDetail::NowUtcSeconds());
                if (sqlite3_step(Guard.Get()) != SQLITE_DONE)
                {
                    const std::string Msg = sqlite3_errmsg(Db);
                    SafeRollback();
                    return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, Msg};
                }
                CurrentVersion = ProfileSchemaVersion;
            }

            if (!ExecSql("COMMIT;"))
            {
                const std::string Msg = sqlite3_errmsg(Db);
                SafeRollback();
                return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, Msg};
            }

            SchemaVersion = CurrentVersion;
            return FProfileResult{EProfileStatus::Ok, std::nullopt, {}};
        }

        [[nodiscard]] static FPlayerProfileRecord ReadProfileRow(sqlite3_stmt* Stmt)
        {
            FPlayerProfileRecord Rec{};
            Rec.ProfileId = sqlite3_column_int64(Stmt, 0);
            Rec.DisplayName = ProfileDetail::ReadColumnText(Stmt, 1);
            Rec.CreatedAtUtc = sqlite3_column_int64(Stmt, 2);
            Rec.UpdatedAtUtc = sqlite3_column_int64(Stmt, 3);
            return Rec;
        }

        sqlite3* Db = nullptr;
        int SchemaVersion = 0;
    };

    // Host-side simplified lobby registry:
    // - 1-based PlayerNumber (1..5)
    // - No manual seat selection; turn order is shuffled randomly at match start
    // - FreeForAll starts with 2..5 players (no need to fill the room)
    // - Teams2v2 uses Team 1 & Team 2 with team switching before start
    class FProfileLobbyRegistry
    {
    public:
        [[nodiscard]] ELobbyPlayMode GetPlayMode() const noexcept
        {
            return PlayMode;
        }

        [[nodiscard]] bool IsMatchStarted() const noexcept
        {
            return bMatchStarted;
        }

        [[nodiscard]] std::size_t GetPlayerCount() const noexcept
        {
            return Entries.size();
        }

        void Clear()
        {
            Entries.clear();
            PlayMode = ELobbyPlayMode::FreeForAll;
            bMatchStarted = false;
        }

        [[nodiscard]] EProfileStatus SetPlayMode(ELobbyPlayMode NewMode)
        {
            if (bMatchStarted)
            {
                return EProfileStatus::MatchAlreadyStarted;
            }
            PlayMode = NewMode;
            if (PlayMode == ELobbyPlayMode::FreeForAll)
            {
                for (auto& Entry : Entries)
                {
                    Entry.TeamId = TeamNone;
                }
            }
            else
            {
                // Assign existing players into Team 1 and Team 2 (max 2 each).
                int Team1Count = 0;
                int Team2Count = 0;
                for (auto& Entry : Entries)
                {
                    if (Team1Count <= Team2Count && Team1Count < MaxPlayersPerTeam)
                    {
                        Entry.TeamId = TeamOne;
                        ++Team1Count;
                    }
                    else if (Team2Count < MaxPlayersPerTeam)
                    {
                        Entry.TeamId = TeamTwo;
                        ++Team2Count;
                    }
                    else
                    {
                        Entry.TeamId = TeamNone;
                    }
                }
            }
            return EProfileStatus::Ok;
        }

        [[nodiscard]] EProfileStatus JoinLobby(
            const FPlayerProfileRecord& Profile,
            int* OutPlayerNumber = nullptr)
        {
            if (bMatchStarted)
            {
                return EProfileStatus::MatchAlreadyStarted;
            }
            if (Profile.ProfileId <= 0)
            {
                return EProfileStatus::NotFound;
            }
            if (FindEntryByProfileId(Profile.ProfileId) != nullptr)
            {
                return EProfileStatus::ProfileAlreadyInLobby;
            }

            int AssignedNumber = 0;
            for (int Num = MinPlayerNumber; Num <= MaxPlayerNumber; ++Num)
            {
                if (!IsPlayerNumberUsed(Num))
                {
                    AssignedNumber = Num;
                    break;
                }
            }
            if (AssignedNumber == 0)
            {
                return EProfileStatus::LobbyFull;
            }

            int AssignedTeam = TeamNone;
            if (PlayMode == ELobbyPlayMode::Teams2v2)
            {
                const int T1 = CountPlayersInTeam(TeamOne);
                const int T2 = CountPlayersInTeam(TeamTwo);
                if (T1 <= T2 && T1 < MaxPlayersPerTeam)
                {
                    AssignedTeam = TeamOne;
                }
                else if (T2 < MaxPlayersPerTeam)
                {
                    AssignedTeam = TeamTwo;
                }
            }

            Entries.push_back(FLobbyProfileEntry{
                AssignedNumber,
                Profile.ProfileId,
                Profile.DisplayName,
                AssignedTeam,
                0});

            if (OutPlayerNumber)
            {
                *OutPlayerNumber = AssignedNumber;
            }
            return EProfileStatus::Ok;
        }

        // Allows switching between Team 1 and Team 2 only in Teams2v2 mode before match start.
        [[nodiscard]] EProfileStatus SwitchTeam(int PlayerNumber, int TargetTeam)
        {
            if (bMatchStarted)
            {
                return EProfileStatus::MatchAlreadyStarted;
            }
            if (PlayMode != ELobbyPlayMode::Teams2v2)
            {
                return EProfileStatus::TeamsDisabled;
            }
            if (TargetTeam != TeamOne && TargetTeam != TeamTwo)
            {
                return EProfileStatus::InvalidTeam;
            }
            FLobbyProfileEntry* Entry = FindEntryByPlayerNumber(PlayerNumber);
            if (!Entry)
            {
                return EProfileStatus::NotFound;
            }
            if (Entry->TeamId == TargetTeam)
            {
                return EProfileStatus::Ok;
            }
            if (CountPlayersInTeam(TargetTeam) >= MaxPlayersPerTeam)
            {
                return EProfileStatus::TeamFull;
            }
            Entry->TeamId = TargetTeam;
            return EProfileStatus::Ok;
        }

        [[nodiscard]] EProfileStatus RefreshDisplayName(std::int64_t ProfileId, std::string_view NewDisplayName)
        {
            std::string Normalized;
            if (!ProfileDetail::ValidateDisplayName(NewDisplayName, Normalized))
            {
                return EProfileStatus::InvalidDisplayName;
            }
            FLobbyProfileEntry* Entry = FindEntryByProfileId(ProfileId);
            if (!Entry)
            {
                return EProfileStatus::NotFound;
            }
            Entry->DisplayName = std::move(Normalized);
            return EProfileStatus::Ok;
        }

        void LeaveLobbyByProfileId(std::int64_t ProfileId)
        {
            Entries.erase(
                std::remove_if(Entries.begin(), Entries.end(), [&](const FLobbyProfileEntry& E) {
                    return E.ProfileId == ProfileId;
                }),
                Entries.end());
        }

        void LeaveLobbyByPlayerNumber(int PlayerNumber)
        {
            Entries.erase(
                std::remove_if(Entries.begin(), Entries.end(), [&](const FLobbyProfileEntry& E) {
                    return E.PlayerNumber == PlayerNumber;
                }),
                Entries.end());
        }

        [[nodiscard]] bool CanStartMatch() const noexcept
        {
            if (bMatchStarted)
            {
                return false;
            }
            if (PlayMode == ELobbyPlayMode::FreeForAll)
            {
                return Entries.size() >= static_cast<std::size_t>(MinPlayersToStart) &&
                       Entries.size() <= static_cast<std::size_t>(MaxPlayerNumber);
            }
            return Entries.size() == 4 &&
                   CountPlayersInTeam(TeamOne) == MaxPlayersPerTeam &&
                   CountPlayersInTeam(TeamTwo) == MaxPlayersPerTeam;
        }

        // Starts the match, locks lobby, and randomly shuffles turn order (1..N).
        // Pass Seed == 0 for non-deterministic hardware random shuffle.
        [[nodiscard]] EProfileStatus StartMatchAndShuffleOrder(
            std::uint32_t Seed = 0,
            std::vector<int>* OutTurnOrderPlayerNumbers = nullptr)
        {
            if (bMatchStarted)
            {
                return EProfileStatus::MatchAlreadyStarted;
            }
            if (Entries.size() < static_cast<std::size_t>(MinPlayersToStart))
            {
                return EProfileStatus::NotEnoughPlayers;
            }
            if (PlayMode == ELobbyPlayMode::Teams2v2 &&
                (Entries.size() != 4 ||
                 CountPlayersInTeam(TeamOne) != MaxPlayersPerTeam ||
                 CountPlayersInTeam(TeamTwo) != MaxPlayersPerTeam))
            {
                return EProfileStatus::UnbalancedTeams;
            }

            std::vector<std::size_t> OrderIdx;
            OrderIdx.reserve(Entries.size());
            for (std::size_t i = 0; i < Entries.size(); ++i)
            {
                OrderIdx.push_back(i);
            }

            std::mt19937 Rng(Seed != 0 ? Seed : std::random_device{}());
            std::shuffle(OrderIdx.begin(), OrderIdx.end(), Rng);

            if (OutTurnOrderPlayerNumbers)
            {
                OutTurnOrderPlayerNumbers->clear();
                OutTurnOrderPlayerNumbers->reserve(OrderIdx.size());
            }
            for (std::size_t Pos = 0; Pos < OrderIdx.size(); ++Pos)
            {
                auto& Entry = Entries[OrderIdx[Pos]];
                Entry.TurnOrder = static_cast<int>(Pos) + 1; // 1-based turn order
                if (OutTurnOrderPlayerNumbers)
                {
                    OutTurnOrderPlayerNumbers->push_back(Entry.PlayerNumber);
                }
            }

            bMatchStarted = true;
            return EProfileStatus::Ok;
        }

        [[nodiscard]] std::optional<FReplicatedProfileSummary> BuildReplicatedSummary(int PlayerNumber) const
        {
            for (const auto& Entry : Entries)
            {
                if (Entry.PlayerNumber == PlayerNumber)
                {
                    return FReplicatedProfileSummary{
                        Entry.PlayerNumber,
                        Entry.DisplayName,
                        Entry.TeamId,
                        Entry.TurnOrder};
                }
            }
            return std::nullopt;
        }

        [[nodiscard]] std::vector<FReplicatedProfileSummary> BuildAllReplicatedSummaries() const
        {
            std::vector<FReplicatedProfileSummary> Out;
            Out.reserve(Entries.size());
            for (const auto& Entry : Entries)
            {
                Out.push_back(FReplicatedProfileSummary{
                    Entry.PlayerNumber,
                    Entry.DisplayName,
                    Entry.TeamId,
                    Entry.TurnOrder});
            }
            std::sort(Out.begin(), Out.end(), [](const FReplicatedProfileSummary& A, const FReplicatedProfileSummary& B) {
                return A.PlayerNumber < B.PlayerNumber;
            });
            return Out;
        }

        [[nodiscard]] std::string FormatSafeLogSummary(int PlayerNumber) const
        {
            const auto Summary = BuildReplicatedSummary(PlayerNumber);
            if (!Summary)
            {
                return "Oyuncu " + std::to_string(PlayerNumber) + " (boş)";
            }
            return "Oyuncu " + std::to_string(Summary->PlayerNumber) + " (" + Summary->DisplayName + ")";
        }

    private:
        [[nodiscard]] FLobbyProfileEntry* FindEntryByProfileId(std::int64_t ProfileId)
        {
            for (auto& Entry : Entries)
            {
                if (Entry.ProfileId == ProfileId)
                {
                    return &Entry;
                }
            }
            return nullptr;
        }

        [[nodiscard]] FLobbyProfileEntry* FindEntryByPlayerNumber(int PlayerNumber)
        {
            for (auto& Entry : Entries)
            {
                if (Entry.PlayerNumber == PlayerNumber)
                {
                    return &Entry;
                }
            }
            return nullptr;
        }

        [[nodiscard]] bool IsPlayerNumberUsed(int PlayerNumber) const noexcept
        {
            for (const auto& Entry : Entries)
            {
                if (Entry.PlayerNumber == PlayerNumber)
                {
                    return true;
                }
            }
            return false;
        }

        [[nodiscard]] int CountPlayersInTeam(int TeamId) const noexcept
        {
            int Count = 0;
            for (const auto& Entry : Entries)
            {
                if (Entry.TeamId == TeamId)
                {
                    ++Count;
                }
            }
            return Count;
        }

        std::vector<FLobbyProfileEntry> Entries;
        ELobbyPlayMode PlayMode = ELobbyPlayMode::FreeForAll;
        bool bMatchStarted = false;
    };
} // namespace CityGames
