#pragma once

#include "CityRoute.h"

#include <cctype>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace CityGames
{
    inline constexpr int MinLanPlayers = 2;
    inline constexpr int MaxLanPlayers = 5;

    enum class ELanScreenState
    {
        MainMenu,
        HostingLobby,
        JoiningSession,
        ConnectedLobby,
        ConnectionError,
        InGame
    };

    struct FLanPlayerSlot
    {
        int PlayerId = -1;
        std::string Name;
        bool bIsHost = false;
        bool bIsActiveTurn = false;
        bool bConnected = true;
    };

    struct FLanSessionUiState
    {
        ELanScreenState Screen = ELanScreenState::MainMenu;
        std::string HostAddress;
        int Port = 7777;
        int LocalPlayerId = -1;
        int ActivePlayerId = -1;
        std::vector<FLanPlayerSlot> Players;
        std::string ErrorMessage;
        bool bCanStartMatch = false;
    };

    [[nodiscard]] inline bool ValidateHostAddress(std::string_view Address, int Port = 7777)
    {
        if (Port <= 0 || Port > 65535 || Address.empty() || Address.size() > 253)
        {
            return false;
        }

        if (Address.front() == '.' || Address.back() == '.')
        {
            return false;
        }

        bool bAllDigitsOrDots = true;
        int LabelCount = 0;
        std::size_t Pos = 0;

        while (Pos < Address.size())
        {
            const std::size_t DotPos = Address.find('.', Pos);
            const std::size_t End = (DotPos == std::string_view::npos) ? Address.size() : DotPos;
            const std::string_view Label = Address.substr(Pos, End - Pos);

            if (Label.empty() || Label.size() > 63 || Label.front() == '-' || Label.back() == '-')
            {
                return false;
            }

            for (const char Ch : Label)
            {
                const unsigned char UCh = static_cast<unsigned char>(Ch);
                if (std::isspace(UCh) != 0)
                {
                    return false;
                }

                const bool bIsAlpha = (UCh >= 'A' && UCh <= 'Z') || (UCh >= 'a' && UCh <= 'z');
                const bool bIsDigit = (UCh >= '0' && UCh <= '9');
                const bool bIsHyphen = (UCh == '-');
                if (!bIsAlpha && !bIsDigit && !bIsHyphen)
                {
                    return false;
                }

                if (!bIsDigit)
                {
                    bAllDigitsOrDots = false;
                }
            }

            ++LabelCount;
            if (DotPos == std::string_view::npos)
            {
                break;
            }
            Pos = DotPos + 1;
        }

        if (bAllDigitsOrDots)
        {
            if (LabelCount != 4)
            {
                return false;
            }

            Pos = 0;
            while (Pos < Address.size())
            {
                const std::size_t DotPos = Address.find('.', Pos);
                const std::size_t End = (DotPos == std::string_view::npos) ? Address.size() : DotPos;
                const std::string_view Label = Address.substr(Pos, End - Pos);

                if (Label.size() > 3 || (Label.size() > 1 && Label[0] == '0'))
                {
                    return false;
                }

                int Octet = 0;
                for (const char Ch : Label)
                {
                    Octet = Octet * 10 + (Ch - '0');
                }
                if (Octet < 0 || Octet > 255)
                {
                    return false;
                }

                if (DotPos == std::string_view::npos)
                {
                    break;
                }
                Pos = DotPos + 1;
            }
        }

        return LabelCount >= 1;
    }

    [[nodiscard]] inline FLanSessionUiState CreateHostLobbyUi(
        int HostPlayerId,
        std::string_view HostName,
        int Port = 7777)
    {
        FLanSessionUiState State;
        State.HostAddress = "127.0.0.1";
        State.Port = Port;

        if (Port <= 0 || Port > 65535)
        {
            State.Screen = ELanScreenState::ConnectionError;
            State.ErrorMessage = "Geçersiz port numarası. 1 ile 65535 arasında bir değer girin.";
            State.bCanStartMatch = false;
            return State;
        }

        if (HostPlayerId < 0)
        {
            State.Screen = ELanScreenState::ConnectionError;
            State.LocalPlayerId = -1;
            State.ActivePlayerId = -1;
            State.Players.clear();
            State.ErrorMessage = "Geçersiz kurucu oyuncu kimliği. 0 veya pozitif bir değer girin.";
            State.bCanStartMatch = false;
            return State;
        }

        State.Screen = ELanScreenState::HostingLobby;
        State.LocalPlayerId = HostPlayerId;
        State.ActivePlayerId = -1;

        FLanPlayerSlot HostSlot;
        HostSlot.PlayerId = HostPlayerId;
        HostSlot.Name = HostName.empty() ? "Kurucu" : std::string(HostName);
        HostSlot.bIsHost = true;
        HostSlot.bIsActiveTurn = false;
        HostSlot.bConnected = true;

        State.Players.push_back(std::move(HostSlot));
        State.ErrorMessage.clear();
        State.bCanStartMatch = false;
        return State;
    }

    [[nodiscard]] inline FLanSessionUiState BeginJoinLanUi(
        std::string_view HostAddress,
        int Port = 7777)
    {
        FLanSessionUiState State;
        State.HostAddress = std::string(HostAddress);
        State.Port = Port;
        State.bCanStartMatch = false;

        if (!ValidateHostAddress(HostAddress, Port))
        {
            State.Screen = ELanScreenState::ConnectionError;
            State.ErrorMessage =
                "Geçersiz sunucu adresi veya port. Lütfen geçerli bir IP/alan adı ve 1-65535 arası port girip tekrar deneyin.";
            return State;
        }

        State.Screen = ELanScreenState::JoiningSession;
        State.ErrorMessage.clear();
        return State;
    }

    inline void ApplyConnectionFailure(FLanSessionUiState& State, std::string_view Reason)
    {
        State.Screen = ELanScreenState::ConnectionError;
        State.bCanStartMatch = false;

        if (Reason.empty())
        {
            State.ErrorMessage = "Sunucuya bağlanılamadı. Lütfen adresi kontrol edip tekrar deneyin.";
        }
        else
        {
            State.ErrorMessage = "Bağlantı kurulamadı: ";
            State.ErrorMessage.append(Reason);
            State.ErrorMessage.append(" Tekrar deneyebilirsiniz.");
        }
    }

    [[nodiscard]] inline bool ApplyServerRosterSnapshot(
        FLanSessionUiState& State,
        const std::vector<FLanPlayerSlot>& Roster,
        int ActivePlayerId,
        bool bMatchStarted)
    {
        if (Roster.empty() || static_cast<int>(Roster.size()) > MaxLanPlayers)
        {
            return false;
        }

        if (bMatchStarted && ActivePlayerId < 0)
        {
            return false;
        }

        std::vector<FLanPlayerSlot> UpdatedRoster;
        UpdatedRoster.reserve(Roster.size());
        int ConnectedCount = 0;
        int HostCount = 0;
        bool bHostConnected = false;
        bool bActivePlayerFoundConnected = false;
        bool bLocalIsConnectedHost = false;

        for (std::size_t i = 0; i < Roster.size(); ++i)
        {
            const FLanPlayerSlot& Incoming = Roster[i];
            if (Incoming.PlayerId < 0)
            {
                return false;
            }
            for (const FLanPlayerSlot& Existing : UpdatedRoster)
            {
                if (Existing.PlayerId == Incoming.PlayerId)
                {
                    return false;
                }
            }

            if (Incoming.bIsHost)
            {
                ++HostCount;
                if (HostCount > 1)
                {
                    return false;
                }
                bHostConnected = Incoming.bConnected;
            }

            FLanPlayerSlot Slot = Incoming;
            Slot.bIsActiveTurn = (Slot.PlayerId == ActivePlayerId);
            if (Slot.bConnected)
            {
                ++ConnectedCount;
                if (Slot.PlayerId == ActivePlayerId)
                {
                    bActivePlayerFoundConnected = true;
                }
                if (State.LocalPlayerId >= 0 && Slot.PlayerId == State.LocalPlayerId && Slot.bIsHost)
                {
                    bLocalIsConnectedHost = true;
                }
            }
            UpdatedRoster.push_back(std::move(Slot));
        }

        if (HostCount != 1 || !bHostConnected)
        {
            return false;
        }

        if (ActivePlayerId >= 0 && !bActivePlayerFoundConnected)
        {
            return false;
        }

        State.Players = std::move(UpdatedRoster);
        State.ActivePlayerId = ActivePlayerId;
        State.Screen = bMatchStarted ? ELanScreenState::InGame : ELanScreenState::ConnectedLobby;

        State.bCanStartMatch =
            (!bMatchStarted &&
             bLocalIsConnectedHost &&
             ConnectedCount >= MinLanPlayers &&
             ConnectedCount <= MaxLanPlayers);
        State.ErrorMessage.clear();
        return true;
    }

    [[nodiscard]] inline bool AreClientLobbyViewsConsistent(
        const FLanSessionUiState& A,
        const FLanSessionUiState& B)
    {
        if (A.Screen != B.Screen ||
            A.ActivePlayerId != B.ActivePlayerId ||
            A.Players.size() != B.Players.size())
        {
            return false;
        }

        for (std::size_t Index = 0; Index < A.Players.size(); ++Index)
        {
            const FLanPlayerSlot& SlotA = A.Players[Index];
            const FLanPlayerSlot& SlotB = B.Players[Index];
            if (SlotA.PlayerId != SlotB.PlayerId ||
                SlotA.Name != SlotB.Name ||
                SlotA.bIsHost != SlotB.bIsHost ||
                SlotA.bIsActiveTurn != SlotB.bIsActiveTurn ||
                SlotA.bConnected != SlotB.bConnected)
            {
                return false;
            }
        }

        return true;
    }
}
