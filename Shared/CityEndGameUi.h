#pragma once

#include "CityRoute.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace CityGames
{
    enum class EEndGameReasonUi
    {
        Ongoing,
        LastPlayerStanding,
        MaxRoundsReached,
        HostDisconnected
    };

    struct FPlayerStandingUi
    {
        int PlayerId = -1;
        std::string Name;
        int Balance = 0;
        int PropertyValue = 0;
        std::int64_t NetWorth = 0;
        bool bBankrupt = false;
        bool bDisconnected = false;
        int Rank = 0;
    };

    struct FEndGameScreenState
    {
        bool bShowEndScreen = false;
        bool bReturnToMenuEnabled = false;
        bool bRollButtonEnabled = false;
        bool bPurchaseModalOpen = false;
        bool bRentModalOpen = false;
        EEndGameReasonUi Reason = EEndGameReasonUi::Ongoing;
        int WinnerPlayerId = -1;
        std::vector<FPlayerStandingUi> Standings;
        std::string BannerMessage;
    };

    [[nodiscard]] constexpr std::int64_t ComputeStandingNetWorth64(int Balance, int PropertyValue)
    {
        return static_cast<std::int64_t>(Balance) + static_cast<std::int64_t>(PropertyValue);
    }

    [[nodiscard]] inline std::vector<FPlayerStandingUi> ComputeStandings(
        const std::vector<FPlayerStandingUi>& Players)
    {
        std::vector<FPlayerStandingUi> Sorted = Players;
        for (FPlayerStandingUi& Player : Sorted)
        {
            Player.NetWorth = ComputeStandingNetWorth64(Player.Balance, Player.PropertyValue);
        }

        std::sort(
            Sorted.begin(),
            Sorted.end(),
            [](const FPlayerStandingUi& A, const FPlayerStandingUi& B)
            {
                const bool bActiveA = (!A.bBankrupt && !A.bDisconnected);
                const bool bActiveB = (!B.bBankrupt && !B.bDisconnected);
                if (bActiveA != bActiveB)
                {
                    return bActiveA;
                }
                if (A.NetWorth != B.NetWorth)
                {
                    return A.NetWorth > B.NetWorth;
                }
                return A.PlayerId < B.PlayerId;
            });

        for (std::size_t Index = 0; Index < Sorted.size(); ++Index)
        {
            Sorted[Index].Rank = static_cast<int>(Index) + 1;
        }

        return Sorted;
    }

    [[nodiscard]] inline FEndGameScreenState BuildEndGameScreen(
        EEndGameReasonUi Reason,
        const std::vector<FPlayerStandingUi>& Players)
    {
        FEndGameScreenState State;
        State.Reason = Reason;
        State.Standings = ComputeStandings(Players);

        if (Reason == EEndGameReasonUi::Ongoing)
        {
            return State;
        }

        State.bShowEndScreen = true;
        State.bReturnToMenuEnabled = true;
        State.bRollButtonEnabled = false;
        State.bPurchaseModalOpen = false;
        State.bRentModalOpen = false;

        State.WinnerPlayerId = -1;
        if (Reason == EEndGameReasonUi::LastPlayerStanding ||
            Reason == EEndGameReasonUi::MaxRoundsReached)
        {
            for (const FPlayerStandingUi& Player : State.Standings)
            {
                if (!Player.bBankrupt && !Player.bDisconnected)
                {
                    State.WinnerPlayerId = Player.PlayerId;
                    break;
                }
            }
        }

        switch (Reason)
        {
        case EEndGameReasonUi::LastPlayerStanding:
            State.BannerMessage = (State.WinnerPlayerId >= 0)
                ? "Oyun bitti: Son kalan oyuncu kazandı."
                : "Oyun bitti: Aktif oyuncu kalmadı, kazanan yok.";
            break;
        case EEndGameReasonUi::MaxRoundsReached:
            State.BannerMessage = (State.WinnerPlayerId >= 0)
                ? "Oyun bitti: Maksimum tur sayısına ulaşıldı."
                : "Oyun bitti: Maksimum tur sayısına ulaşıldı, kazanan yok.";
            break;
        case EEndGameReasonUi::HostDisconnected:
            State.WinnerPlayerId = -1;
            State.BannerMessage = "Oyun sona erdi: Kurucu bağlantısı koptu.";
            break;
        case EEndGameReasonUi::Ongoing:
            break;
        }

        return State;
    }

    inline void ApplyPlayerDisconnectCleanup(
        FEndGameScreenState& State,
        int DisconnectedPlayerId,
        bool bWasHost,
        std::vector<FPlayerStandingUi>& Players)
    {
        if (State.bShowEndScreen || State.Reason != EEndGameReasonUi::Ongoing)
        {
            return;
        }

        bool bFoundPlayer = false;
        for (FPlayerStandingUi& Player : Players)
        {
            if (Player.PlayerId == DisconnectedPlayerId)
            {
                Player.bDisconnected = true;
                Player.PropertyValue = 0;
                bFoundPlayer = true;
            }
        }

        if (!bFoundPlayer)
        {
            return;
        }

        State.bPurchaseModalOpen = false;
        State.bRentModalOpen = false;

        if (bWasHost)
        {
            State = BuildEndGameScreen(EEndGameReasonUi::HostDisconnected, Players);
            return;
        }

        int ActiveCount = 0;
        for (const FPlayerStandingUi& Player : Players)
        {
            if (!Player.bDisconnected && !Player.bBankrupt)
            {
                ++ActiveCount;
            }
        }

        if (ActiveCount <= 1)
        {
            State = BuildEndGameScreen(EEndGameReasonUi::LastPlayerStanding, Players);
            return;
        }

        State.Standings = ComputeStandings(Players);
        State.bRollButtonEnabled = false;
        State.bPurchaseModalOpen = false;
        State.bRentModalOpen = false;
    }

    [[nodiscard]] inline FEndGameScreenState ResetForMainMenu()
    {
        return FEndGameScreenState{};
    }

    [[nodiscard]] inline bool AreEndScreensIdentical(
        const FEndGameScreenState& A,
        const FEndGameScreenState& B)
    {
        if (A.bShowEndScreen != B.bShowEndScreen ||
            A.bReturnToMenuEnabled != B.bReturnToMenuEnabled ||
            A.bRollButtonEnabled != B.bRollButtonEnabled ||
            A.bPurchaseModalOpen != B.bPurchaseModalOpen ||
            A.bRentModalOpen != B.bRentModalOpen ||
            A.Reason != B.Reason ||
            A.WinnerPlayerId != B.WinnerPlayerId ||
            A.BannerMessage != B.BannerMessage ||
            A.Standings.size() != B.Standings.size())
        {
            return false;
        }

        for (std::size_t Index = 0; Index < A.Standings.size(); ++Index)
        {
            const FPlayerStandingUi& SA = A.Standings[Index];
            const FPlayerStandingUi& SB = B.Standings[Index];
            if (SA.PlayerId != SB.PlayerId ||
                SA.Name != SB.Name ||
                SA.Balance != SB.Balance ||
                SA.PropertyValue != SB.PropertyValue ||
                SA.NetWorth != SB.NetWorth ||
                SA.bBankrupt != SB.bBankrupt ||
                SA.bDisconnected != SB.bDisconnected ||
                SA.Rank != SB.Rank)
            {
                return false;
            }
        }

        return true;
    }
}
