// Simulate Windows min/max macros to ensure Windows header compatibility.
#ifndef min
#define min(a, b) (((a) < (b)) ? (a) : (b))
#endif
#ifndef max
#define max(a, b) (((a) > (b)) ? (a) : (b))
#endif

#include "CityProfileStore.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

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

    std::int64_t P1Id = 0;
    std::int64_t P2Id = 0;

    // 1. Single-step name-only entry (no account creation, no handle, no password).
    {
        FCityProfileStore Store;
        Expect(Store.Open(DbPath).IsOk(), "Open new SQLite DB");
        Expect(Store.GetSchemaVersion() == ProfileSchemaVersion, "Schema version is v3");

        const auto R1 = Store.EnterWithDisplayName("Cüneyt Şahin");
        Expect(R1.IsOk() && R1.Profile.has_value(), "Enter with Turkish name 1");
        Expect(R1.Profile->DisplayName == "Cüneyt Şahin", "Turkish display name 1 preserved");
        P1Id = R1.Profile->ProfileId;

        const auto R2 = Store.EnterWithDisplayName("İrem Özğü");
        Expect(R2.IsOk() && R2.Profile.has_value(), "Enter with Turkish name 2");
        P2Id = R2.Profile->ProfileId;

        // Invalid UTF-8 & edge cases
        Expect(Store.EnterWithDisplayName("   ").Status == EProfileStatus::InvalidDisplayName, "Blank name rejected");
        Expect(Store.EnterWithDisplayName(std::string(33, 'a')).Status == EProfileStatus::InvalidDisplayName, "Over-32 name rejected");
        Expect(Store.EnterWithDisplayName("\xE0\x80\x80").Status == EProfileStatus::InvalidDisplayName, "3-byte overlong UTF-8 rejected");
        Expect(Store.EnterWithDisplayName("\xED\xA0\x80").Status == EProfileStatus::InvalidDisplayName, "UTF-16 surrogate rejected");
        Expect(Store.EnterWithDisplayName("\xF0\x80\x80\x80").Status == EProfileStatus::InvalidDisplayName, "4-byte overlong UTF-8 rejected");
        Expect(Store.EnterWithDisplayName("\xF4\x90\x80\x80").Status == EProfileStatus::InvalidDisplayName, ">U+10FFFF UTF-8 rejected");
        Expect(Store.FindProfileById(0).Status == EProfileStatus::NotFound, "Zero ProfileId rejected");
        Expect(Store.UpdateDisplayName(-1, "Test").Status == EProfileStatus::NotFound, "Negative ProfileId rejected");
    }

    // 2. Restart persistence + name-only re-entry + rename.
    {
        FCityProfileStore Store;
        Expect(Store.Open(DbPath).IsOk(), "Reopen SQLite DB after restart");
        const auto Re1 = Store.EnterWithDisplayName("Cüneyt Şahin");
        Expect(Re1.IsOk() && Re1.Profile->ProfileId == P1Id, "Same profile returned on re-entry");

        const auto Ren = Store.UpdateDisplayName(P1Id, "Cüneyt");
        Expect(Ren.IsOk() && Ren.Profile->DisplayName == "Cüneyt", "DisplayName updated");
        Expect(Store.UpdateDisplayName(P1Id, "İrem Özğü").Status == EProfileStatus::DuplicateDisplayName,
               "Duplicate DisplayName rejected");

        const auto P3 = Store.EnterWithDisplayName("Furkan");
        const auto P4 = Store.EnterWithDisplayName("Celil");
        const auto P5 = Store.EnterWithDisplayName("Ece");
        Expect(P3.IsOk() && P4.IsOk() && P5.IsOk(), "Create 3 more local players");

        // 3. FreeForAll lobby: 1-based numbering (1..5), min 2 players, no teams, random order shuffle.
        FProfileLobbyRegistry Lobby;
        int Num = 0;
        Expect(Lobby.JoinLobby(*Ren.Profile, &Num) == EProfileStatus::Ok && Num == 1, "First player is Player 1");
        Expect(!Lobby.CanStartMatch(), "Cannot start with 1 player");
        Expect(Lobby.SwitchTeam(1, TeamTwo) == EProfileStatus::TeamsDisabled, "Team switch disabled in FreeForAll");

        Expect(Lobby.JoinLobby(*Store.FindProfileById(P2Id).Profile, &Num) == EProfileStatus::Ok && Num == 2,
               "Second player is Player 2");
        Expect(Lobby.CanStartMatch(), "Can start with just 2 players (room not full)");

        std::vector<int> ShuffledOrder;
        Expect(Lobby.StartMatchAndShuffleOrder(12345u, &ShuffledOrder) == EProfileStatus::Ok, "Start & shuffle 2 players");
        Expect(ShuffledOrder.size() == 2 &&
                   std::find(ShuffledOrder.begin(), ShuffledOrder.end(), 1) != ShuffledOrder.end() &&
                   std::find(ShuffledOrder.begin(), ShuffledOrder.end(), 2) != ShuffledOrder.end(),
               "Shuffled order is valid 1-based permutation");
        Expect(Lobby.BuildReplicatedSummary(1)->TurnOrder >= 1, "1-based TurnOrder assigned");
        Expect(Lobby.FormatSafeLogSummary(1) == "Oyuncu 1 (Cüneyt)", "1-based safe log format");

        // 4. Teams2v2 lobby: team switching allowed, 2v2 required to start.
        Lobby.Clear();
        Expect(Lobby.SetPlayMode(ELobbyPlayMode::Teams2v2) == EProfileStatus::Ok, "Enable Teams2v2");
        int N1 = 0, N2 = 0, N3 = 0, N4 = 0;
        Expect(Lobby.JoinLobby(*Ren.Profile, &N1) == EProfileStatus::Ok && N1 == 1, "Team lobby P1");
        Expect(Lobby.JoinLobby(*Store.FindProfileById(P2Id).Profile, &N2) == EProfileStatus::Ok && N2 == 2, "Team lobby P2");
        Expect(Lobby.JoinLobby(*P3.Profile, &N3) == EProfileStatus::Ok && N3 == 3, "Team lobby P3");
        Expect(!Lobby.CanStartMatch(), "Cannot start Teams2v2 with 3 players");
        Expect(Lobby.StartMatchAndShuffleOrder(7u) == EProfileStatus::UnbalancedTeams, "Start rejects 3-player Teams2v2");

        Expect(Lobby.JoinLobby(*P4.Profile, &N4) == EProfileStatus::Ok && N4 == 4, "Team lobby P4");
        Expect(Lobby.CanStartMatch(), "Can start balanced 2v2 match");

        // Team 1 has {1,3}, Team 2 has {2,4}; target team is full (2/2) until someone switches.
        Expect(Lobby.SwitchTeam(1, TeamTwo) == EProfileStatus::TeamFull, "Cannot switch into full team");
        Lobby.LeaveLobbyByPlayerNumber(4);
        Expect(Lobby.SwitchTeam(1, TeamTwo) == EProfileStatus::Ok, "Switch Player 1 to Team 2 when slot open");
        Expect(Lobby.BuildReplicatedSummary(1)->TeamId == TeamTwo, "Player 1 is now Team 2");

        // Switching back to FreeForAll clears TeamId to 0.
        Expect(Lobby.SetPlayMode(ELobbyPlayMode::FreeForAll) == EProfileStatus::Ok, "Switch back to FreeForAll");
        Expect(Lobby.BuildReplicatedSummary(1)->TeamId == TeamNone, "TeamId cleared in FreeForAll");
    }

    std::error_code CleanupError;
    std::filesystem::remove_all(TestDirectory, CleanupError);
    Expect(!CleanupError, "Remove temporary test directory");

    std::cout << "PASS: Name-only SQLite store, 1..5 numbering, min-2 start, random order, and Teams2v2 switching verified.\n";
    return 0;
}
