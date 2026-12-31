// Simulate Windows min/max macros to ensure Windows header compatibility.
#ifndef min
#define min(a, b) (((a) < (b)) ? (a) : (b))
#endif
#ifndef max
#define max(a, b) (((a) > (b)) ? (a) : (b))
#endif

#include "CityProfileStore.h"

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
        ("city_profile_test_" + std::to_string(TestRun));
    Expect(std::filesystem::create_directory(TestDirectory), "Create temporary test directory");
    const auto DatabaseFile = TestDirectory / "test.sqlite3";
    const std::string DbPath = DatabaseFile.u8string();

    std::int64_t Account1Id = 0;
    std::int64_t Account2Id = 0;

    // 1. Open DB, verify schema migration v1, register 2 accounts (with Turkish display names, no password).
    {
        FCityProfileStore Store;
        Expect(Store.Open(DbPath).IsOk(), "Open new SQLite DB");
        Expect(Store.IsOpen(), "Store is open");
        Expect(Store.GetSchemaVersion() == 1, "Schema version is 1");

        const auto R1 = Store.RegisterProfile("cuneyt_01", "Cüneyt Şahin", 0);
        Expect(R1.IsOk() && R1.Profile.has_value(), "Register profile 1");
        Expect(R1.Profile->DisplayName == "Cüneyt Şahin", "Turkish display name 1 preserved");
        Expect(R1.Profile->PreferredMatchPlayerId == 0, "Preferred seat 0 stored");
        Account1Id = R1.Profile->AccountId;

        const auto R2 = Store.RegisterProfile("irem-tr", "İrem Özğü", 2);
        Expect(R2.IsOk() && R2.Profile.has_value(), "Register profile 2");
        Expect(R2.Profile->DisplayName == "İrem Özğü", "Turkish display name 2 preserved");
        Account2Id = R2.Profile->AccountId;

        // Duplicate handle (case-insensitive)
        const auto Dup = Store.RegisterProfile("CUNEYT_01", "Başka Ad");
        Expect(Dup.Status == EProfileStatus::DuplicateHandle, "Case-insensitive duplicate handle rejected");

        // Invalid handles & display names
        Expect(Store.RegisterProfile("ab", "Kısa").Status == EProfileStatus::InvalidHandle, "Short handle rejected");
        Expect(Store.RegisterProfile("bad space", "Boşluk").Status == EProfileStatus::InvalidHandle, "Space in handle rejected");
        Expect(Store.RegisterProfile("valid_id", "   ").Status == EProfileStatus::InvalidDisplayName, "Blank display name rejected");
        Expect(Store.RegisterProfile("valid_id", std::string(33, 'a')).Status == EProfileStatus::InvalidDisplayName, "Over-32 display name rejected");
        Expect(Store.RegisterProfile("valid_id", "\xE0\x80\x80").Status == EProfileStatus::InvalidDisplayName, "3-byte overlong UTF-8 rejected");
        Expect(Store.RegisterProfile("valid_id", "\xED\xA0\x80").Status == EProfileStatus::InvalidDisplayName, "UTF-16 surrogate rejected");
        Expect(Store.RegisterProfile("valid_id", "\xF0\x80\x80\x80").Status == EProfileStatus::InvalidDisplayName, "4-byte overlong UTF-8 rejected");
        Expect(Store.RegisterProfile("valid_id", "\xF4\x90\x80\x80").Status == EProfileStatus::InvalidDisplayName, ">U+10FFFF UTF-8 rejected");
        Expect(Store.RegisterProfile("valid_id", "Valid Name", 5).Status == EProfileStatus::InvalidSeat, "Out-of-range seat rejected");
        Expect(Store.FindProfileByAccountId(0).Status == EProfileStatus::NotFound, "Zero AccountId rejected");
        Expect(Store.UpdateDisplayName(-1, "Test").Status == EProfileStatus::NotFound, "Negative AccountId rejected");
    }

    // 2. Simulate restart: reopen DB, verify idempotent migration and passwordless login persistence.
    {
        FCityProfileStore Store;
        Expect(Store.Open(DbPath).IsOk(), "Reopen SQLite DB after restart");
        Expect(Store.GetSchemaVersion() == 1, "Idempotent migration keeps schema v1");

        const auto L1 = Store.LoginProfile("CUNEYT_01");
        Expect(L1.IsOk() && L1.Profile.has_value(), "Passwordless login 1 (case-insensitive)");
        Expect(L1.Profile->AccountId == Account1Id, "Account 1 ID persisted");
        Expect(L1.Profile->DisplayName == "Cüneyt Şahin", "Display name 1 persisted across restart");

        const auto L2 = Store.LoginProfile("irem-tr");
        Expect(L2.IsOk() && L2.Profile.has_value(), "Passwordless login 2");
        Expect(L2.Profile->AccountId == Account2Id, "Account 2 ID persisted");
        Expect(L2.Profile->DisplayName == "İrem Özğü", "Display name 2 persisted across restart");

        Expect(Store.LoginProfile("nonexistent_user").Status == EProfileStatus::NotFound, "Unknown handle returns NotFound");

        // 3. Change user-facing ProfileHandle (Player ID) and DisplayName
        Expect(Store.UpdateProfileHandle(Account1Id, "irem-tr").Status == EProfileStatus::DuplicateHandle,
               "Cannot rename handle to existing user's handle");
        const auto Renamed = Store.UpdateProfileHandle(Account1Id, "cuneyt_pro");
        Expect(Renamed.IsOk() && Renamed.Profile->ProfileHandle == "cuneyt_pro", "ProfileHandle updated");
        Expect(Store.LoginProfile("cuneyt_01").Status == EProfileStatus::NotFound, "Old handle no longer logs in");
        Expect(Store.LoginProfile("cuneyt_pro").IsOk(), "New handle logs in without password");

        const auto RenamedDisplay = Store.UpdateDisplayName(Account1Id, "Cüneyt Çağrı");
        Expect(RenamedDisplay.IsOk() && RenamedDisplay.Profile->DisplayName == "Cüneyt Çağrı",
               "DisplayName updated with Turkish chars");
        Expect(Store.UpdatePreferredMatchPlayerId(Account1Id, 3).IsOk(), "Preferred MatchPlayerId updated to 3");
    }

    // 4. Verify persistence after handle/name/seat change + lobby binding & seat change rules.
    {
        FCityProfileStore Store;
        Expect(Store.Open(DbPath).IsOk(), "Reopen SQLite DB third time");
        const auto P1 = Store.LoginProfile("cuneyt_pro");
        const auto P2 = Store.LoginProfile("irem-tr");
        Expect(P1.IsOk() && P2.IsOk(), "Updated profiles loaded after restart");
        Expect(P1.Profile->DisplayName == "Cüneyt Çağrı", "Updated Turkish display name persisted");
        Expect(P1.Profile->PreferredMatchPlayerId == 3, "Preferred MatchPlayerId 3 persisted");

        FProfileLobbyRegistry Lobby;
        FPlayerProfileRecord InvalidRec{};
        Expect(Lobby.AttachProfile(InvalidRec) == EProfileStatus::NotFound, "Default AccountId=0 rejected in lobby");
        int Seat1 = -1;
        int Seat2 = -1;
        Expect(Lobby.AttachProfile(*P1.Profile, -1, &Seat1) == EProfileStatus::Ok && Seat1 == 3,
               "Preferred seat 3 honored");
        Expect(Lobby.AttachProfile(*P2.Profile, -1, &Seat2) == EProfileStatus::Ok && Seat2 == 2,
               "Preferred seat 2 honored");
        Expect(Lobby.AttachProfile(*P1.Profile, 1) == EProfileStatus::ProfileAlreadyInLobby,
               "Duplicate attach rejected");

        // Player changes seat (MatchPlayerId) in lobby
        Expect(Lobby.ChangeMatchPlayerId(P1.Profile->AccountId, 2) == EProfileStatus::SeatOccupied,
               "Cannot move onto occupied seat");
        Expect(Lobby.ChangeMatchPlayerId(P1.Profile->AccountId, 5) == EProfileStatus::InvalidSeat,
               "Cannot move to out-of-range seat");
        Expect(Lobby.ChangeMatchPlayerId(P1.Profile->AccountId, 1) == EProfileStatus::Ok,
               "Change MatchPlayerId in lobby from 3 to 1");

        // Replicated summary & safe log omit private fields (AccountId / ProfileHandle)
        const auto Summary = Lobby.BuildReplicatedSummary(1);
        Expect(Summary.has_value() && Summary->MatchPlayerId == 1 && Summary->DisplayName == "Cüneyt Çağrı",
               "Replicated summary exposes only MatchPlayerId and DisplayName");
        const std::string LogLine = Lobby.FormatSafeLogSummary(1);
        Expect(LogLine.find("cuneyt_pro") == std::string::npos, "Safe log excludes ProfileHandle");
        Expect(LogLine.find("Cüneyt Çağrı") != std::string::npos, "Safe log includes DisplayName");

        // Lock seat changes after match starts
        Lobby.SetMatchStarted(true);
        Expect(Lobby.ChangeMatchPlayerId(P1.Profile->AccountId, 4) == EProfileStatus::MatchAlreadyStarted,
               "Seat change locked after match starts");
        Expect(Lobby.BuildAllReplicatedSummaries().size() == 2, "All replicated summaries count == 2");
    }

    std::filesystem::remove(TestDirectory / "test.sqlite3-wal");
    std::filesystem::remove(TestDirectory / "test.sqlite3-shm");
    std::filesystem::remove(DatabaseFile);
    std::filesystem::remove(TestDirectory);

    std::cout << "PASS: Issue #54 passwordless SQLite profile store, Turkish names, handle/seat changes, and lobby replication safety verified.\n";
    return 0;
}
