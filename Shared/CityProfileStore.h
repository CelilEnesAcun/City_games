#pragma once

#include <sqlite3.h>

#include <algorithm>
#include <cstdint>
#include <ctime>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace CityGames
{
    inline constexpr int ProfileSchemaVersion = 1;
    inline constexpr int MinProfileHandleLength = 3;
    inline constexpr int MaxProfileHandleLength = 24;
    inline constexpr int MinDisplayNameCodePoints = 1;
    inline constexpr int MaxDisplayNameCodePoints = 32;
    inline constexpr int MinMatchPlayerSeat = 0;
    inline constexpr int MaxMatchPlayerSeat = 4; // Up to 5 players (0..4)

    enum class EProfileStatus
    {
        Ok,
        NotOpen,
        DatabaseError,
        InvalidHandle,
        InvalidDisplayName,
        InvalidSeat,
        DuplicateHandle,
        NotFound,
        SeatOccupied,
        MatchAlreadyStarted,
        ProfileAlreadyInLobby
    };

    struct FPlayerProfileRecord
    {
        std::int64_t AccountId = 0;
        std::string ProfileHandle;
        std::string DisplayName;
        int PreferredMatchPlayerId = -1; // -1 = auto-assign, or 0..4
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

    struct FReplicatedProfileSummary
    {
        int MatchPlayerId = -1;
        std::string DisplayName;
    };

    struct FLobbyProfileEntry
    {
        int MatchPlayerId = -1;
        std::int64_t AccountId = 0;
        std::string DisplayName;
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

        [[nodiscard]] inline bool ValidateProfileHandle(std::string_view Raw, std::string& OutNormalized)
        {
            OutNormalized = TrimAsciiWhitespace(Raw);
            const std::size_t Len = OutNormalized.size();
            if (Len < static_cast<std::size_t>(MinProfileHandleLength) ||
                Len > static_cast<std::size_t>(MaxProfileHandleLength))
            {
                return false;
            }
            for (unsigned char Ch : OutNormalized)
            {
                const bool bAlphaNum =
                    (Ch >= 'A' && Ch <= 'Z') ||
                    (Ch >= 'a' && Ch <= 'z') ||
                    (Ch >= '0' && Ch <= '9');
                const bool bExtra = (Ch == '_' || Ch == '-');
                if (!bAlphaNum && !bExtra)
                {
                    return false;
                }
            }
            return true;
        }

        // Counts UTF-8 code points and rejects invalid sequences and ASCII control characters.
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

        [[nodiscard]] inline bool IsValidSeatOrAuto(int Seat) noexcept
        {
            return Seat == -1 || (Seat >= MinMatchPlayerSeat && Seat <= MaxMatchPlayerSeat);
        }

        [[nodiscard]] inline bool IsValidConcreteSeat(int Seat) noexcept
        {
            return Seat >= MinMatchPlayerSeat && Seat <= MaxMatchPlayerSeat;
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

    // Passwordless local LAN persistent profile store backed by SQLite.
    // Passwords and session tokens are intentionally excluded for local LAN play.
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

        [[nodiscard]] FProfileResult RegisterProfile(
            std::string_view RawHandle,
            std::string_view RawDisplayName,
            int PreferredMatchPlayerId = -1)
        {
            if (!Db)
            {
                return FProfileResult{EProfileStatus::NotOpen, std::nullopt, "Profile store is not open"};
            }
            std::string Handle;
            if (!ProfileDetail::ValidateProfileHandle(RawHandle, Handle))
            {
                return FProfileResult{
                    EProfileStatus::InvalidHandle,
                    std::nullopt,
                    "Profile handle must be 3-24 ASCII chars [A-Za-z0-9_-]"};
            }
            std::string DisplayName;
            if (!ProfileDetail::ValidateDisplayName(RawDisplayName, DisplayName))
            {
                return FProfileResult{
                    EProfileStatus::InvalidDisplayName,
                    std::nullopt,
                    "Display name must be 1-32 valid UTF-8 characters"};
            }
            if (!ProfileDetail::IsValidSeatOrAuto(PreferredMatchPlayerId))
            {
                return FProfileResult{
                    EProfileStatus::InvalidSeat,
                    std::nullopt,
                    "Preferred match player id must be -1 or 0..4"};
            }

            const std::int64_t Now = ProfileDetail::NowUtcSeconds();
            static constexpr const char* Sql =
                "INSERT INTO accounts (profile_handle, display_name, preferred_match_player_id, created_at_utc, updated_at_utc) "
                "VALUES (?1, ?2, ?3, ?4, ?5);";
            sqlite3_stmt* RawStmt = nullptr;
            if (sqlite3_prepare_v2(Db, Sql, -1, &RawStmt, nullptr) != SQLITE_OK)
            {
                return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, sqlite3_errmsg(Db)};
            }
            ProfileDetail::FSqliteStmtGuard Guard(RawStmt);

            sqlite3_bind_text(Guard.Get(), 1, Handle.c_str(), static_cast<int>(Handle.size()), SQLITE_TRANSIENT);
            sqlite3_bind_text(Guard.Get(), 2, DisplayName.c_str(), static_cast<int>(DisplayName.size()), SQLITE_TRANSIENT);
            sqlite3_bind_int(Guard.Get(), 3, PreferredMatchPlayerId);
            sqlite3_bind_int64(Guard.Get(), 4, Now);
            sqlite3_bind_int64(Guard.Get(), 5, Now);

            const int StepRc = sqlite3_step(Guard.Get());
            if (StepRc == SQLITE_CONSTRAINT || StepRc == SQLITE_CONSTRAINT_UNIQUE)
            {
                return FProfileResult{
                    EProfileStatus::DuplicateHandle,
                    std::nullopt,
                    "Profile handle already exists"};
            }
            if (StepRc != SQLITE_DONE)
            {
                return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, sqlite3_errmsg(Db)};
            }

            const std::int64_t NewId = sqlite3_last_insert_rowid(Db);
            return FProfileResult{
                EProfileStatus::Ok,
                FPlayerProfileRecord{NewId, Handle, DisplayName, PreferredMatchPlayerId, Now, Now},
                {}};
        }

        // Passwordless local LAN login by case-insensitive profile handle.
        [[nodiscard]] FProfileResult LoginProfile(std::string_view RawHandle) const
        {
            if (!Db)
            {
                return FProfileResult{EProfileStatus::NotOpen, std::nullopt, "Profile store is not open"};
            }
            std::string Handle;
            if (!ProfileDetail::ValidateProfileHandle(RawHandle, Handle))
            {
                return FProfileResult{
                    EProfileStatus::InvalidHandle,
                    std::nullopt,
                    "Profile handle must be 3-24 ASCII chars [A-Za-z0-9_-]"};
            }

            static constexpr const char* Sql =
                "SELECT account_id, profile_handle, display_name, preferred_match_player_id, created_at_utc, updated_at_utc "
                "FROM accounts WHERE profile_handle = ?1 COLLATE NOCASE;";
            sqlite3_stmt* RawStmt = nullptr;
            if (sqlite3_prepare_v2(Db, Sql, -1, &RawStmt, nullptr) != SQLITE_OK)
            {
                return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, sqlite3_errmsg(Db)};
            }
            ProfileDetail::FSqliteStmtGuard Guard(RawStmt);
            sqlite3_bind_text(Guard.Get(), 1, Handle.c_str(), static_cast<int>(Handle.size()), SQLITE_TRANSIENT);

            const int StepRc = sqlite3_step(Guard.Get());
            if (StepRc == SQLITE_ROW)
            {
                return FProfileResult{EProfileStatus::Ok, ReadProfileRow(Guard.Get()), {}};
            }
            if (StepRc == SQLITE_DONE)
            {
                return FProfileResult{EProfileStatus::NotFound, std::nullopt, "Profile handle not found"};
            }
            return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, sqlite3_errmsg(Db)};
        }

        [[nodiscard]] FProfileResult FindProfileByAccountId(std::int64_t AccountId) const
        {
            if (!Db)
            {
                return FProfileResult{EProfileStatus::NotOpen, std::nullopt, "Profile store is not open"};
            }
            if (AccountId <= 0)
            {
                return FProfileResult{EProfileStatus::NotFound, std::nullopt, "Account not found"};
            }
            static constexpr const char* Sql =
                "SELECT account_id, profile_handle, display_name, preferred_match_player_id, created_at_utc, updated_at_utc "
                "FROM accounts WHERE account_id = ?1;";
            sqlite3_stmt* RawStmt = nullptr;
            if (sqlite3_prepare_v2(Db, Sql, -1, &RawStmt, nullptr) != SQLITE_OK)
            {
                return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, sqlite3_errmsg(Db)};
            }
            ProfileDetail::FSqliteStmtGuard Guard(RawStmt);
            sqlite3_bind_int64(Guard.Get(), 1, AccountId);

            const int StepRc = sqlite3_step(Guard.Get());
            if (StepRc == SQLITE_ROW)
            {
                return FProfileResult{EProfileStatus::Ok, ReadProfileRow(Guard.Get()), {}};
            }
            if (StepRc == SQLITE_DONE)
            {
                return FProfileResult{EProfileStatus::NotFound, std::nullopt, "Account not found"};
            }
            return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, sqlite3_errmsg(Db)};
        }

        // Allows the player to change their local Player ID handle.
        [[nodiscard]] FProfileResult UpdateProfileHandle(std::int64_t AccountId, std::string_view RawNewHandle)
        {
            if (!Db)
            {
                return FProfileResult{EProfileStatus::NotOpen, std::nullopt, "Profile store is not open"};
            }
            if (AccountId <= 0)
            {
                return FProfileResult{EProfileStatus::NotFound, std::nullopt, "Account not found"};
            }
            std::string NewHandle;
            if (!ProfileDetail::ValidateProfileHandle(RawNewHandle, NewHandle))
            {
                return FProfileResult{
                    EProfileStatus::InvalidHandle,
                    std::nullopt,
                    "Profile handle must be 3-24 ASCII chars [A-Za-z0-9_-]"};
            }

            const std::int64_t Now = ProfileDetail::NowUtcSeconds();
            static constexpr const char* Sql =
                "UPDATE accounts SET profile_handle = ?1, updated_at_utc = ?2 WHERE account_id = ?3;";
            sqlite3_stmt* RawStmt = nullptr;
            if (sqlite3_prepare_v2(Db, Sql, -1, &RawStmt, nullptr) != SQLITE_OK)
            {
                return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, sqlite3_errmsg(Db)};
            }
            ProfileDetail::FSqliteStmtGuard Guard(RawStmt);
            sqlite3_bind_text(Guard.Get(), 1, NewHandle.c_str(), static_cast<int>(NewHandle.size()), SQLITE_TRANSIENT);
            sqlite3_bind_int64(Guard.Get(), 2, Now);
            sqlite3_bind_int64(Guard.Get(), 3, AccountId);

            const int StepRc = sqlite3_step(Guard.Get());
            if (StepRc == SQLITE_CONSTRAINT || StepRc == SQLITE_CONSTRAINT_UNIQUE)
            {
                return FProfileResult{
                    EProfileStatus::DuplicateHandle,
                    std::nullopt,
                    "Profile handle already exists"};
            }
            if (StepRc != SQLITE_DONE)
            {
                return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, sqlite3_errmsg(Db)};
            }
            if (sqlite3_changes(Db) == 0)
            {
                return FProfileResult{EProfileStatus::NotFound, std::nullopt, "Account not found"};
            }
            return FindProfileByAccountId(AccountId);
        }

        [[nodiscard]] FProfileResult UpdateDisplayName(std::int64_t AccountId, std::string_view RawNewDisplayName)
        {
            if (!Db)
            {
                return FProfileResult{EProfileStatus::NotOpen, std::nullopt, "Profile store is not open"};
            }
            if (AccountId <= 0)
            {
                return FProfileResult{EProfileStatus::NotFound, std::nullopt, "Account not found"};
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
                "UPDATE accounts SET display_name = ?1, updated_at_utc = ?2 WHERE account_id = ?3;";
            sqlite3_stmt* RawStmt = nullptr;
            if (sqlite3_prepare_v2(Db, Sql, -1, &RawStmt, nullptr) != SQLITE_OK)
            {
                return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, sqlite3_errmsg(Db)};
            }
            ProfileDetail::FSqliteStmtGuard Guard(RawStmt);
            sqlite3_bind_text(Guard.Get(), 1, NewDisplayName.c_str(), static_cast<int>(NewDisplayName.size()), SQLITE_TRANSIENT);
            sqlite3_bind_int64(Guard.Get(), 2, Now);
            sqlite3_bind_int64(Guard.Get(), 3, AccountId);

            const int StepRc = sqlite3_step(Guard.Get());
            if (StepRc != SQLITE_DONE)
            {
                return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, sqlite3_errmsg(Db)};
            }
            if (sqlite3_changes(Db) == 0)
            {
                return FProfileResult{EProfileStatus::NotFound, std::nullopt, "Account not found"};
            }
            return FindProfileByAccountId(AccountId);
        }

        [[nodiscard]] FProfileResult UpdatePreferredMatchPlayerId(std::int64_t AccountId, int PreferredSeat)
        {
            if (!Db)
            {
                return FProfileResult{EProfileStatus::NotOpen, std::nullopt, "Profile store is not open"};
            }
            if (AccountId <= 0)
            {
                return FProfileResult{EProfileStatus::NotFound, std::nullopt, "Account not found"};
            }
            if (!ProfileDetail::IsValidSeatOrAuto(PreferredSeat))
            {
                return FProfileResult{
                    EProfileStatus::InvalidSeat,
                    std::nullopt,
                    "Preferred match player id must be -1 or 0..4"};
            }

            const std::int64_t Now = ProfileDetail::NowUtcSeconds();
            static constexpr const char* Sql =
                "UPDATE accounts SET preferred_match_player_id = ?1, updated_at_utc = ?2 WHERE account_id = ?3;";
            sqlite3_stmt* RawStmt = nullptr;
            if (sqlite3_prepare_v2(Db, Sql, -1, &RawStmt, nullptr) != SQLITE_OK)
            {
                return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, sqlite3_errmsg(Db)};
            }
            ProfileDetail::FSqliteStmtGuard Guard(RawStmt);
            sqlite3_bind_int(Guard.Get(), 1, PreferredSeat);
            sqlite3_bind_int64(Guard.Get(), 2, Now);
            sqlite3_bind_int64(Guard.Get(), 3, AccountId);

            const int StepRc = sqlite3_step(Guard.Get());
            if (StepRc != SQLITE_DONE)
            {
                return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, sqlite3_errmsg(Db)};
            }
            if (sqlite3_changes(Db) == 0)
            {
                return FProfileResult{EProfileStatus::NotFound, std::nullopt, "Account not found"};
            }
            return FindProfileByAccountId(AccountId);
        }

        [[nodiscard]] std::vector<FPlayerProfileRecord> ListProfiles() const
        {
            std::vector<FPlayerProfileRecord> Out;
            if (!Db)
            {
                return Out;
            }
            static constexpr const char* Sql =
                "SELECT account_id, profile_handle, display_name, preferred_match_player_id, created_at_utc, updated_at_utc "
                "FROM accounts ORDER BY account_id ASC;";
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
                if (!ExecSql(CreateAccountsV1))
                {
                    const std::string Msg = sqlite3_errmsg(Db);
                    SafeRollback();
                    return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, Msg};
                }

                static constexpr const char* InsertVersion =
                    "INSERT OR IGNORE INTO schema_migrations (version, applied_at_utc) VALUES (1, ?1);";
                sqlite3_stmt* RawStmt = nullptr;
                if (sqlite3_prepare_v2(Db, InsertVersion, -1, &RawStmt, nullptr) != SQLITE_OK)
                {
                    const std::string Msg = sqlite3_errmsg(Db);
                    SafeRollback();
                    return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, Msg};
                }
                ProfileDetail::FSqliteStmtGuard Guard(RawStmt);
                sqlite3_bind_int64(Guard.Get(), 1, ProfileDetail::NowUtcSeconds());
                if (sqlite3_step(Guard.Get()) != SQLITE_DONE)
                {
                    const std::string Msg = sqlite3_errmsg(Db);
                    SafeRollback();
                    return FProfileResult{EProfileStatus::DatabaseError, std::nullopt, Msg};
                }
                CurrentVersion = 1;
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
            Rec.AccountId = sqlite3_column_int64(Stmt, 0);
            Rec.ProfileHandle = ProfileDetail::ReadColumnText(Stmt, 1);
            Rec.DisplayName = ProfileDetail::ReadColumnText(Stmt, 2);
            Rec.PreferredMatchPlayerId = sqlite3_column_int(Stmt, 3);
            Rec.CreatedAtUtc = sqlite3_column_int64(Stmt, 4);
            Rec.UpdatedAtUtc = sqlite3_column_int64(Stmt, 5);
            return Rec;
        }

        sqlite3* Db = nullptr;
        int SchemaVersion = 0;
    };

    // Host-side lobby binding between persistent AccountId and in-match PlayerId (0..4).
    // Only FReplicatedProfileSummary (MatchPlayerId + DisplayName) is exposed for replication.
    class FProfileLobbyRegistry
    {
    public:
        void SetMatchStarted(bool bStarted) noexcept
        {
            bMatchStarted = bStarted;
        }

        [[nodiscard]] bool IsMatchStarted() const noexcept
        {
            return bMatchStarted;
        }

        void Clear()
        {
            Entries.clear();
            bMatchStarted = false;
        }

        [[nodiscard]] EProfileStatus AttachProfile(
            const FPlayerProfileRecord& Profile,
            int RequestedMatchPlayerId = -1,
            int* OutAssignedSeat = nullptr)
        {
            if (bMatchStarted)
            {
                return EProfileStatus::MatchAlreadyStarted;
            }
            if (Profile.AccountId <= 0)
            {
                return EProfileStatus::NotFound;
            }
            if (FindEntryByAccountId(Profile.AccountId) != nullptr)
            {
                return EProfileStatus::ProfileAlreadyInLobby;
            }
            if (!ProfileDetail::IsValidSeatOrAuto(RequestedMatchPlayerId))
            {
                return EProfileStatus::InvalidSeat;
            }

            int TargetSeat = -1;
            if (RequestedMatchPlayerId >= 0)
            {
                if (IsSeatOccupied(RequestedMatchPlayerId))
                {
                    return EProfileStatus::SeatOccupied;
                }
                TargetSeat = RequestedMatchPlayerId;
            }
            else if (ProfileDetail::IsValidConcreteSeat(Profile.PreferredMatchPlayerId) &&
                     !IsSeatOccupied(Profile.PreferredMatchPlayerId))
            {
                TargetSeat = Profile.PreferredMatchPlayerId;
            }
            else
            {
                for (int Seat = MinMatchPlayerSeat; Seat <= MaxMatchPlayerSeat; ++Seat)
                {
                    if (!IsSeatOccupied(Seat))
                    {
                        TargetSeat = Seat;
                        break;
                    }
                }
            }

            if (TargetSeat < 0)
            {
                return EProfileStatus::SeatOccupied;
            }

            Entries.push_back(FLobbyProfileEntry{TargetSeat, Profile.AccountId, Profile.DisplayName});
            if (OutAssignedSeat)
            {
                *OutAssignedSeat = TargetSeat;
            }
            return EProfileStatus::Ok;
        }

        // Allows changing a player's MatchPlayerId seat (0..4) while in lobby.
        [[nodiscard]] EProfileStatus ChangeMatchPlayerId(std::int64_t AccountId, int NewMatchPlayerId)
        {
            if (bMatchStarted)
            {
                return EProfileStatus::MatchAlreadyStarted;
            }
            if (!ProfileDetail::IsValidConcreteSeat(NewMatchPlayerId))
            {
                return EProfileStatus::InvalidSeat;
            }
            FLobbyProfileEntry* Entry = FindEntryByAccountId(AccountId);
            if (!Entry)
            {
                return EProfileStatus::NotFound;
            }
            if (Entry->MatchPlayerId == NewMatchPlayerId)
            {
                return EProfileStatus::Ok;
            }
            if (IsSeatOccupied(NewMatchPlayerId))
            {
                return EProfileStatus::SeatOccupied;
            }
            Entry->MatchPlayerId = NewMatchPlayerId;
            return EProfileStatus::Ok;
        }

        [[nodiscard]] EProfileStatus RefreshDisplayName(std::int64_t AccountId, std::string_view NewDisplayName)
        {
            std::string Normalized;
            if (!ProfileDetail::ValidateDisplayName(NewDisplayName, Normalized))
            {
                return EProfileStatus::InvalidDisplayName;
            }
            FLobbyProfileEntry* Entry = FindEntryByAccountId(AccountId);
            if (!Entry)
            {
                return EProfileStatus::NotFound;
            }
            Entry->DisplayName = std::move(Normalized);
            return EProfileStatus::Ok;
        }

        void DetachByAccountId(std::int64_t AccountId)
        {
            Entries.erase(
                std::remove_if(Entries.begin(), Entries.end(), [&](const FLobbyProfileEntry& E) {
                    return E.AccountId == AccountId;
                }),
                Entries.end());
        }

        void DetachByMatchPlayerId(int MatchPlayerId)
        {
            Entries.erase(
                std::remove_if(Entries.begin(), Entries.end(), [&](const FLobbyProfileEntry& E) {
                    return E.MatchPlayerId == MatchPlayerId;
                }),
                Entries.end());
        }

        [[nodiscard]] std::optional<FReplicatedProfileSummary> BuildReplicatedSummary(int MatchPlayerId) const
        {
            for (const auto& Entry : Entries)
            {
                if (Entry.MatchPlayerId == MatchPlayerId)
                {
                    return FReplicatedProfileSummary{Entry.MatchPlayerId, Entry.DisplayName};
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
                Out.push_back(FReplicatedProfileSummary{Entry.MatchPlayerId, Entry.DisplayName});
            }
            std::sort(Out.begin(), Out.end(), [](const FReplicatedProfileSummary& A, const FReplicatedProfileSummary& B) {
                return A.MatchPlayerId < B.MatchPlayerId;
            });
            return Out;
        }

        // Safe log format: exposes only MatchPlayerId and DisplayName (no AccountId or ProfileHandle).
        [[nodiscard]] std::string FormatSafeLogSummary(int MatchPlayerId) const
        {
            const auto Summary = BuildReplicatedSummary(MatchPlayerId);
            if (!Summary)
            {
                return "P" + std::to_string(MatchPlayerId) + " (unassigned)";
            }
            return "P" + std::to_string(Summary->MatchPlayerId) + " (" + Summary->DisplayName + ")";
        }

    private:
        [[nodiscard]] FLobbyProfileEntry* FindEntryByAccountId(std::int64_t AccountId)
        {
            for (auto& Entry : Entries)
            {
                if (Entry.AccountId == AccountId)
                {
                    return &Entry;
                }
            }
            return nullptr;
        }

        [[nodiscard]] bool IsSeatOccupied(int MatchPlayerId) const noexcept
        {
            for (const auto& Entry : Entries)
            {
                if (Entry.MatchPlayerId == MatchPlayerId)
                {
                    return true;
                }
            }
            return false;
        }

        std::vector<FLobbyProfileEntry> Entries;
        bool bMatchStarted = false;
    };
} // namespace CityGames
