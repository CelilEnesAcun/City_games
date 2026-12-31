#include "../Shared/CityLanLobbyUi.h"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <iostream>
#include <vector>

using namespace CityGames;

int main()
{
    // Address validation
    assert(ValidateHostAddress("127.0.0.1", 7777));
    assert(ValidateHostAddress("localhost", 7777));
    assert(ValidateHostAddress("192.168.1.42", 8080));
    assert(ValidateHostAddress("oyun-sunucu.local", 7777));
    assert(ValidateHostAddress("2025.lan", 7777));
    assert(ValidateHostAddress("0.0.0.0", 7777));
    assert(ValidateHostAddress("10.0.0.1", 7777));
    assert(!ValidateHostAddress("", 7777));
    assert(!ValidateHostAddress("   ", 7777));
    assert(!ValidateHostAddress("127.0.0.1 ", 7777));
    assert(!ValidateHostAddress("192.168.1", 7777));
    assert(!ValidateHostAddress("999.168.1.1", 7777));
    assert(!ValidateHostAddress("001.002.003.004", 7777));
    assert(!ValidateHostAddress("01.02.03.04", 7777));
    assert(!ValidateHostAddress("bad host", 7777));
    assert(!ValidateHostAddress("127.0.0.1", 0));
    assert(!ValidateHostAddress("127.0.0.1", 65536));

    // Host lobby creation
    FLanSessionUiState HostState = CreateHostLobbyUi(1, "Ayse", 7777);
    assert(HostState.Screen == ELanScreenState::HostingLobby);
    assert(HostState.LocalPlayerId == 1);
    assert(HostState.Players.size() == 1);
    assert(HostState.Players[0].bIsHost);
    assert(HostState.Players[0].Name == "Ayse");
    assert(!HostState.bCanStartMatch);

    // Invalid host port
    FLanSessionUiState BadHost = CreateHostLobbyUi(1, "Ayse", -5);
    assert(BadHost.Screen == ELanScreenState::ConnectionError);
    assert(!BadHost.ErrorMessage.empty());

    // Invalid host player id
    FLanSessionUiState BadHostId = CreateHostLobbyUi(-1, "Bad", 7777);
    assert(BadHostId.Screen == ELanScreenState::ConnectionError);
    assert(BadHostId.Players.empty());
    assert(BadHostId.LocalPlayerId == -1);
    assert(!BadHostId.bCanStartMatch);
    assert(!BadHostId.ErrorMessage.empty());

    // Invalid join address produces Turkish error message and allows retry on same state
    FLanSessionUiState ClientState = BeginJoinLanUi("192.168. 1.5", 7777);
    assert(ClientState.Screen == ELanScreenState::ConnectionError);
    assert(!ClientState.ErrorMessage.empty());
    assert(!ClientState.bCanStartMatch);

    // Retry with valid address
    ClientState = BeginJoinLanUi("192.168.1.5", 7777);
    assert(ClientState.Screen == ELanScreenState::JoiningSession);
    assert(ClientState.ErrorMessage.empty());

    // Simulate connection failure and recover on the same state object
    ApplyConnectionFailure(ClientState, "Zaman aşımı.");
    assert(ClientState.Screen == ELanScreenState::ConnectionError);
    assert(ClientState.ErrorMessage.find("Zaman aşımı.") != std::string::npos);
    assert(!ClientState.bCanStartMatch);

    ClientState = BeginJoinLanUi("192.168.1.5", 7777);
    assert(ClientState.Screen == ELanScreenState::JoiningSession);

    // Two-client consistency after server roster snapshot
    const std::vector<FLanPlayerSlot> TwoPlayerRoster = {
        {1, "Ayse", true, false, true},
        {2, "Mehmet", false, false, true}
    };

    assert(ApplyServerRosterSnapshot(HostState, TwoPlayerRoster, 2, false));
    assert(ApplyServerRosterSnapshot(ClientState, TwoPlayerRoster, 2, false));
    assert(HostState.Screen == ELanScreenState::ConnectedLobby);
    assert(HostState.bCanStartMatch);
    assert(!ClientState.bCanStartMatch); // non-host / unassigned client cannot start
    ClientState.LocalPlayerId = 2;
    assert(ApplyServerRosterSnapshot(ClientState, TwoPlayerRoster, 2, false));
    assert(!ClientState.bCanStartMatch); // non-host player 2 still cannot start
    assert(AreClientLobbyViewsConsistent(HostState, ClientState));
    assert(!HostState.Players[0].bIsActiveTurn);
    assert(HostState.Players[1].bIsActiveTurn);

    // Reject duplicate or negative PlayerId roster snapshots
    const std::vector<FLanPlayerSlot> DuplicateIdRoster = {
        {1, "Ayse", true, false, true},
        {1, "Clone", false, false, true}
    };
    assert(!ApplyServerRosterSnapshot(HostState, DuplicateIdRoster, 1, false));
    const std::vector<FLanPlayerSlot> NegativeIdRoster = {
        {-1, "Bad", true, false, true},
        {2, "Mehmet", false, false, true}
    };
    assert(!ApplyServerRosterSnapshot(HostState, NegativeIdRoster, 2, false));
    assert(HostState.Players.size() == 2);

    // Disconnected guest means fewer than MinLanPlayers connected -> host cannot start
    const std::vector<FLanPlayerSlot> OneDisconnectedRoster = {
        {1, "Ayse", true, false, true},
        {2, "Mehmet", false, false, false}
    };
    assert(ApplyServerRosterSnapshot(HostState, OneDisconnectedRoster, 1, false));
    assert(!HostState.bCanStartMatch);
    assert(ApplyServerRosterSnapshot(HostState, TwoPlayerRoster, 2, false));
    assert(HostState.bCanStartMatch);

    // Match start keeps both views consistent
    assert(ApplyServerRosterSnapshot(HostState, TwoPlayerRoster, 1, true));
    assert(ApplyServerRosterSnapshot(ClientState, TwoPlayerRoster, 1, true));
    assert(HostState.Screen == ELanScreenState::InGame);
    assert(!HostState.bCanStartMatch);
    assert(AreClientLobbyViewsConsistent(HostState, ClientState));

    // Reject empty and 6-player snapshots without corrupting state
    const std::vector<FLanPlayerSlot> EmptyRoster;
    assert(!ApplyServerRosterSnapshot(HostState, EmptyRoster, -1, false));

    const std::vector<FLanPlayerSlot> SixPlayerRoster = {
        {1, "P1", true, false, true},
        {2, "P2", false, false, true},
        {3, "P3", false, false, true},
        {4, "P4", false, false, true},
        {5, "P5", false, false, true},
        {6, "P6", false, false, true}
    };
    assert(!ApplyServerRosterSnapshot(HostState, SixPlayerRoster, 1, true));
    assert(HostState.Players.size() == 2);
    assert(HostState.Screen == ELanScreenState::InGame);
    assert(AreClientLobbyViewsConsistent(HostState, ClientState));

    // AreClientLobbyViewsConsistent detects host flag mismatch
    FLanSessionUiState HostFlagMismatch = ClientState;
    HostFlagMismatch.Players[0].bIsHost = false;
    HostFlagMismatch.Players[1].bIsHost = true;
    assert(!AreClientLobbyViewsConsistent(HostState, HostFlagMismatch));

    // Reject roster with multiple hosts without corrupting state
    const std::vector<FLanPlayerSlot> TwoHostsRoster = {
        {1, "Ayse", true, false, true},
        {2, "Mehmet", true, false, true}
    };
    assert(!ApplyServerRosterSnapshot(HostState, TwoHostsRoster, 1, false));
    assert(HostState.Players.size() == 2);
    assert(HostState.Screen == ELanScreenState::InGame);

    // Reject ActivePlayerId missing from roster or disconnected without corrupting state
    assert(!ApplyServerRosterSnapshot(HostState, TwoPlayerRoster, 99, false));
    assert(HostState.Screen == ELanScreenState::InGame);
    assert(HostState.ActivePlayerId == 1);

    assert(!ApplyServerRosterSnapshot(HostState, OneDisconnectedRoster, 2, false));
    assert(HostState.Screen == ELanScreenState::InGame);
    assert(HostState.ActivePlayerId == 1);

    // Reject started match with ActivePlayerId == -1 without corrupting state
    assert(!ApplyServerRosterSnapshot(HostState, TwoPlayerRoster, -1, true));
    assert(HostState.Screen == ELanScreenState::InGame);
    assert(HostState.ActivePlayerId == 1);

    // Issue #27: Disconnected sole host roster must be rejected without corrupting prior state.
    const std::vector<FLanPlayerSlot> DisconnectedHostRoster = {
        {1, "Ayse", true, false, false},
        {2, "Mehmet", false, false, true},
        {3, "Deniz", false, false, true}
    };
    assert(!ApplyServerRosterSnapshot(HostState, DisconnectedHostRoster, 2, false));
    assert(!ApplyServerRosterSnapshot(ClientState, DisconnectedHostRoster, 2, false));
    assert(HostState.Players.size() == 2);
    assert(HostState.Screen == ELanScreenState::InGame);
    assert(AreClientLobbyViewsConsistent(HostState, ClientState));

    // Valid host handoff (departing host removed, player 2 promoted while connected) must succeed.
    const std::vector<FLanPlayerSlot> HandoffLobbyRoster = {
        {2, "Mehmet", true, false, true},
        {3, "Deniz", false, false, true}
    };
    HostState.LocalPlayerId = 1;
    ClientState.LocalPlayerId = 2;
    assert(ApplyServerRosterSnapshot(HostState, HandoffLobbyRoster, 2, false));
    assert(ApplyServerRosterSnapshot(ClientState, HandoffLobbyRoster, 2, false));
    assert(HostState.Screen == ELanScreenState::ConnectedLobby);
    assert(!HostState.bCanStartMatch); // former host cannot start
    assert(ClientState.bCanStartMatch); // new connected host can start
    assert(AreClientLobbyViewsConsistent(HostState, ClientState));

    // Issue #10: RFC 1035 DNS length limits (label <= 63, total <= 253) and 0-host roster rejection
    const std::string Label63(63, 'a');
    const std::string Label64(64, 'a');
    const std::string Label100(100, 'a');
    assert(ValidateHostAddress(Label63 + ".lan", 7777));
    assert(!ValidateHostAddress(Label64 + ".lan", 7777));
    assert(!ValidateHostAddress(Label100 + ".lan", 7777));

    const std::string MaxHost253 = Label63 + "." + Label63 + "." + Label63 + "." + std::string(61, 'b');
    const std::string OverHost254 = Label63 + "." + Label63 + "." + Label63 + "." + std::string(62, 'b');
    assert(MaxHost253.size() == 253);
    assert(OverHost254.size() == 254);
    assert(ValidateHostAddress(MaxHost253, 7777));
    assert(!ValidateHostAddress(OverHost254, 7777));
    assert(!ValidateHostAddress(std::string(300, 'c'), 7777));

    const std::vector<FLanPlayerSlot> ZeroHostRoster = {
        {1, "Ayse", false, false, true},
        {2, "Mehmet", false, false, true}
    };
    assert(!ApplyServerRosterSnapshot(HostState, ZeroHostRoster, 2, false));
    assert(HostState.Players.size() == 2);

    std::cout << "PASS: FU5 LAN lobby UI, two-client consistency, and error recovery verified.\n";
    return 0;
}
