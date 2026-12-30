#include "../Shared/CityEndGameUi.h"

#include <cassert>
#include <iostream>
#include <vector>

using namespace CityGames;

int main()
{
    // 5-player end-of-game standings and identical view across 5 clients
    const std::vector<FPlayerStandingUi> FivePlayers = {
        {1, "Ali", 500, 1200, 0, false, false, 0},
        {2, "Veli", 900, 800, 0, false, false, 0},   // tied net worth 1700 with Player 1 -> smaller ID (1) ranks higher
        {3, "Ayse", 1400, 700, 0, false, false, 0},  // 2100 -> rank 1
        {4, "Zeynep", 2000, 500, 0, true, false, 0}, // bankrupt -> behind active
        {5, "Can", 1000, 0, 0, false, true, 0}       // disconnected -> behind active
    };

    const FEndGameScreenState Client1 = BuildEndGameScreen(EEndGameReasonUi::MaxRoundsReached, FivePlayers);
    const FEndGameScreenState Client2 = BuildEndGameScreen(EEndGameReasonUi::MaxRoundsReached, FivePlayers);
    const FEndGameScreenState Client3 = BuildEndGameScreen(EEndGameReasonUi::MaxRoundsReached, FivePlayers);
    const FEndGameScreenState Client4 = BuildEndGameScreen(EEndGameReasonUi::MaxRoundsReached, FivePlayers);
    const FEndGameScreenState Client5 = BuildEndGameScreen(EEndGameReasonUi::MaxRoundsReached, FivePlayers);

    assert(AreEndScreensIdentical(Client1, Client2));
    assert(AreEndScreensIdentical(Client2, Client3));
    assert(AreEndScreensIdentical(Client3, Client4));
    assert(AreEndScreensIdentical(Client4, Client5));

    assert(Client1.bShowEndScreen);
    assert(Client1.bReturnToMenuEnabled);
    assert(!Client1.bRollButtonEnabled);
    assert(!Client1.bPurchaseModalOpen);
    assert(!Client1.bRentModalOpen);
    assert(Client1.WinnerPlayerId == 3);
    assert(!Client1.BannerMessage.empty());
    assert(Client1.Standings.size() == 5);
    assert(Client1.Standings[0].PlayerId == 3 && Client1.Standings[0].Rank == 1 && Client1.Standings[0].NetWorth == 2100);
    assert(Client1.Standings[1].PlayerId == 1 && Client1.Standings[1].Rank == 2 && Client1.Standings[1].NetWorth == 1700);
    assert(Client1.Standings[2].PlayerId == 2 && Client1.Standings[2].Rank == 3 && Client1.Standings[2].NetWorth == 1700);
    assert(Client1.Standings[3].Rank == 4);
    assert(Client1.Standings[4].Rank == 5);

    // Non-host disconnect closes open purchase/rent modals and disables roll button
    std::vector<FPlayerStandingUi> ActiveMatch = {
        {1, "Host", 1500, 300, 0, false, false, 0},
        {2, "GuestA", 1200, 100, 0, false, false, 0},
        {3, "GuestB", 1100, 0, 0, false, false, 0}
    };
    FEndGameScreenState MatchState;
    MatchState.bRollButtonEnabled = true;
    MatchState.bPurchaseModalOpen = true;
    MatchState.bRentModalOpen = true;

    ApplyPlayerDisconnectCleanup(MatchState, 3, false, ActiveMatch);
    assert(!MatchState.bShowEndScreen);
    assert(!MatchState.bPurchaseModalOpen);
    assert(!MatchState.bRentModalOpen);
    assert(!MatchState.bRollButtonEnabled);
    assert(ActiveMatch[2].bDisconnected);

    // Second guest disconnect leaves 1 active player -> LastPlayerStanding with Host as winner
    ApplyPlayerDisconnectCleanup(MatchState, 2, false, ActiveMatch);
    assert(MatchState.bShowEndScreen);
    assert(MatchState.bReturnToMenuEnabled);
    assert(!MatchState.bRollButtonEnabled);
    assert(MatchState.Reason == EEndGameReasonUi::LastPlayerStanding);
    assert(MatchState.WinnerPlayerId == 1);

    // Host disconnect triggers HostDisconnected end screen with return to menu enabled
    std::vector<FPlayerStandingUi> HostDropMatch = {
        {1, "Host", 1500, 0, 0, false, false, 0},
        {2, "GuestA", 1600, 0, 0, false, false, 0},
        {3, "GuestB", 1400, 0, 0, false, false, 0}
    };
    FEndGameScreenState HostDropState;
    HostDropState.bPurchaseModalOpen = true;
    HostDropState.bRentModalOpen = true;
    HostDropState.bRollButtonEnabled = true;

    ApplyPlayerDisconnectCleanup(HostDropState, 1, true, HostDropMatch);
    assert(HostDropState.bShowEndScreen);
    assert(HostDropState.bReturnToMenuEnabled);
    assert(!HostDropState.bRollButtonEnabled);
    assert(!HostDropState.bPurchaseModalOpen);
    assert(!HostDropState.bRentModalOpen);
    assert(HostDropState.Reason == EEndGameReasonUi::HostDisconnected);
    assert(HostDropState.WinnerPlayerId == -1);
    assert(!HostDropState.BannerMessage.empty());

    // Calling disconnect cleanup on already-finished game must not overwrite reason or winner
    ApplyPlayerDisconnectCleanup(HostDropState, 2, false, HostDropMatch);
    assert(HostDropState.Reason == EEndGameReasonUi::HostDisconnected);
    assert(HostDropState.WinnerPlayerId == -1);

    // Calling disconnect cleanup for unknown player id must not end an ongoing game
    std::vector<FPlayerStandingUi> OngoingPlayers = {
        {1, "Host", 1500, 0, 0, false, false, 0},
        {2, "Guest", 1500, 0, 0, false, false, 0}
    };
    FEndGameScreenState OngoingState;
    OngoingState.bPurchaseModalOpen = true;
    ApplyPlayerDisconnectCleanup(OngoingState, 999, true, OngoingPlayers);
    assert(!OngoingState.bShowEndScreen);
    assert(OngoingState.Reason == EEndGameReasonUi::Ongoing);
    assert(!OngoingState.bPurchaseModalOpen);

    // When all players are bankrupt/disconnected, WinnerPlayerId must be -1
    const std::vector<FPlayerStandingUi> NoActivePlayers = {
        {1, "A", 0, 0, 0, true, false, 0},
        {2, "B", 100, 0, 0, false, true, 0}
    };
    const FEndGameScreenState NoWinner = BuildEndGameScreen(EEndGameReasonUi::LastPlayerStanding, NoActivePlayers);
    assert(NoWinner.WinnerPlayerId == -1);

    // ResetForMainMenu clears all flags and state
    const FEndGameScreenState ResetState = ResetForMainMenu();
    assert(!ResetState.bShowEndScreen);
    assert(!ResetState.bReturnToMenuEnabled);
    assert(!ResetState.bRollButtonEnabled);
    assert(!ResetState.bPurchaseModalOpen);
    assert(!ResetState.bRentModalOpen);
    assert(ResetState.Reason == EEndGameReasonUi::Ongoing);
    assert(ResetState.WinnerPlayerId == -1);
    assert(ResetState.Standings.empty());
    assert(ResetState.BannerMessage.empty());

    std::cout << "PASS: FU7 4-5 player end screen, disconnect modal cleanup, and menu return verified.\n";
    return 0;
}
