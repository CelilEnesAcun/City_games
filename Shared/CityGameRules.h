#pragma once

#include "CityDiceMovement.h"
#include "CityEconomy.h"
#include "CityTileData.h"

#include <array>
#include <cstdint>
#include <limits>
#include <vector>

namespace CityGames
{
    inline constexpr int MinPlayers = 2;
    inline constexpr int MaxPlayers = 5;
    inline constexpr int PassStartBonus = 200;
    inline constexpr int TaxAmount = 150;
    inline constexpr int PenaltyTileIndex = 10;
    inline constexpr int PenaltyFine = 100;
    inline constexpr int ChanceReward = 100;
    inline constexpr int CommunityCost = 50;

    enum class EGameEndReason
    {
        Ongoing,
        LastPlayerStanding,
        MaxRoundsReached
    };

    struct FGamePlayer
    {
        int PlayerId;
        int TileIndex = 0;
        int Balance = StartingBalance;
        bool bBankrupt = false;
        bool bDisconnected = false;
        int SkipTurns = 0;
    };

    struct FGameState
    {
        std::vector<FGamePlayer> Players;
        std::array<int, TileCount> Owners{};
        int ActivePlayerSlot = 0;
        int CompletedTurns = 0;
        int MaxTurns = 40;
        bool bFinished = false;
        EGameEndReason EndReason = EGameEndReason::Ongoing;
        int WinnerPlayerId = -1;
    };

    struct FTurnInput
    {
        int PlayerId;
        FDiceRoll Roll;
        bool bWantsToBuy = false;
        bool bDisconnectBeforeTurn = false;
    };

    struct FTurnResult
    {
        bool bAccepted = false;
        bool bSkippedTurn = false;
        bool bPassedStart = false;
        bool bSentToPenalty = false;
        bool bPurchased = false;
        bool bPaidRent = false;
        bool bBankrupted = false;
        bool bGameFinished = false;
        int NewTileIndex = -1;
        int BalanceAfter = 0;
        int WinnerPlayerId = -1;
        EGameEndReason EndReason = EGameEndReason::Ongoing;
        int AmountDeducted = 0;
        int AmountCredited = 0;
    };

    [[nodiscard]] inline std::optional<FGameState> MakeInitialGameState(
        int PlayerCount,
        int InitialBalance = StartingBalance,
        int MaxTurns = 40)
    {
        if (PlayerCount < MinPlayers || PlayerCount > MaxPlayers || InitialBalance < 0 || MaxTurns <= 0)
        {
            return std::nullopt;
        }
        FGameState State{};
        State.Owners.fill(UnownedTile);
        State.MaxTurns = MaxTurns;
        State.Players.reserve(static_cast<std::size_t>(PlayerCount));
        for (int Id = 0; Id < PlayerCount; ++Id)
        {
            State.Players.push_back(FGamePlayer{Id, 0, InitialBalance, false, false, 0});
        }
        return State;
    }

    [[nodiscard]] inline int CountActivePlayers(const FGameState& State)
    {
        int Active = 0;
        for (const auto& Player : State.Players)
        {
            if (!Player.bBankrupt && !Player.bDisconnected)
            {
                ++Active;
            }
        }
        return Active;
    }

    inline void ReleasePlayerProperties(FGameState& State, int PlayerId)
    {
        for (int& Owner : State.Owners)
        {
            if (Owner == PlayerId)
            {
                Owner = UnownedTile;
            }
        }
    }

    [[nodiscard]] inline std::int64_t ComputeNetWorth64(
        const FGameState& State,
        int PlayerId,
        const std::array<FTileDefinition, TileCount>& Tiles = DefaultBoardTiles)
    {
        int Cash = 0;
        bool bFound = false;
        for (const auto& Player : State.Players)
        {
            if (Player.PlayerId == PlayerId)
            {
                Cash = Player.Balance;
                bFound = true;
                break;
            }
        }
        if (!bFound)
        {
            return 0;
        }
        std::int64_t AssetValue = 0;
        for (int Tile = 0; Tile < TileCount; ++Tile)
        {
            const auto Slot = static_cast<std::size_t>(Tile);
            if (State.Owners[Slot] == PlayerId)
            {
                AssetValue += static_cast<std::int64_t>(Tiles[Slot].PurchasePrice);
            }
        }
        return static_cast<std::int64_t>(Cash) + AssetValue;
    }

    [[nodiscard]] inline int ComputeNetWorth(
        const FGameState& State,
        int PlayerId,
        const std::array<FTileDefinition, TileCount>& Tiles = DefaultBoardTiles)
    {
        const std::int64_t Total = ComputeNetWorth64(State, PlayerId, Tiles);
        if (Total > (std::numeric_limits<int>::max)())
        {
            return (std::numeric_limits<int>::max)();
        }
        if (Total < (std::numeric_limits<int>::min)())
        {
            return (std::numeric_limits<int>::min)();
        }
        return static_cast<int>(Total);
    }

    inline void EvaluateGameEnd(
        FGameState& State,
        const std::array<FTileDefinition, TileCount>& Tiles = DefaultBoardTiles)
    {
        if (State.bFinished)
        {
            return;
        }

        int ActiveCount = 0;
        int LastActiveId = -1;
        for (const auto& Player : State.Players)
        {
            if (!Player.bBankrupt && !Player.bDisconnected)
            {
                ++ActiveCount;
                LastActiveId = Player.PlayerId;
            }
        }

        if (ActiveCount <= 1)
        {
            State.bFinished = true;
            State.EndReason = EGameEndReason::LastPlayerStanding;
            State.WinnerPlayerId = LastActiveId;
            return;
        }

        if (State.CompletedTurns >= State.MaxTurns)
        {
            State.bFinished = true;
            State.EndReason = EGameEndReason::MaxRoundsReached;
            int BestPlayerId = -1;
            std::int64_t BestWorth = -1;
            for (const auto& Player : State.Players)
            {
                if (Player.bBankrupt || Player.bDisconnected)
                {
                    continue;
                }
                const std::int64_t Worth = ComputeNetWorth64(State, Player.PlayerId, Tiles);
                if (BestPlayerId == -1 ||
                    Worth > BestWorth ||
                    (Worth == BestWorth && Player.PlayerId < BestPlayerId))
                {
                    BestPlayerId = Player.PlayerId;
                    BestWorth = Worth;
                }
            }
            State.WinnerPlayerId = BestPlayerId;
        }
    }

    inline void AdvanceActivePlayerSlot(FGameState& State)
    {
        const int Count = static_cast<int>(State.Players.size());
        if (Count <= 0)
        {
            return;
        }
        for (int Step = 1; Step <= Count; ++Step)
        {
            const int Candidate = (State.ActivePlayerSlot + Step) % Count;
            const auto& Player = State.Players[static_cast<std::size_t>(Candidate)];
            if (!Player.bBankrupt && !Player.bDisconnected)
            {
                State.ActivePlayerSlot = Candidate;
                return;
            }
        }
    }

    [[nodiscard]] inline FTurnResult ProcessTurn(
        FGameState& State,
        const FTurnInput& Input,
        const std::array<FTileDefinition, TileCount>& Tiles = DefaultBoardTiles)
    {
        FTurnResult Result{};
        if (State.bFinished || State.ActivePlayerSlot < 0 ||
            static_cast<std::size_t>(State.ActivePlayerSlot) >= State.Players.size())
        {
            Result.bGameFinished = State.bFinished;
            Result.WinnerPlayerId = State.WinnerPlayerId;
            Result.EndReason = State.EndReason;
            return Result;
        }

        auto& ActivePlayer = State.Players[static_cast<std::size_t>(State.ActivePlayerSlot)];
        if (ActivePlayer.PlayerId != Input.PlayerId ||
            ActivePlayer.bBankrupt ||
            ActivePlayer.bDisconnected)
        {
            Result.EndReason = State.EndReason;
            return Result;
        }

        if (Input.bDisconnectBeforeTurn)
        {
            ActivePlayer.bDisconnected = true;
            ReleasePlayerProperties(State, ActivePlayer.PlayerId);
            ++State.CompletedTurns;
            Result.bAccepted = true;
            Result.bSkippedTurn = true;
            EvaluateGameEnd(State, Tiles);
            if (!State.bFinished)
            {
                AdvanceActivePlayerSlot(State);
            }
            Result.bGameFinished = State.bFinished;
            Result.WinnerPlayerId = State.WinnerPlayerId;
            Result.EndReason = State.EndReason;
            return Result;
        }

        if (ActivePlayer.SkipTurns > 0)
        {
            --ActivePlayer.SkipTurns;
            ++State.CompletedTurns;
            Result.bAccepted = true;
            Result.bSkippedTurn = true;
            Result.NewTileIndex = ActivePlayer.TileIndex;
            Result.BalanceAfter = ActivePlayer.Balance;
            EvaluateGameEnd(State, Tiles);
            if (!State.bFinished)
            {
                AdvanceActivePlayerSlot(State);
            }
            Result.bGameFinished = State.bFinished;
            Result.WinnerPlayerId = State.WinnerPlayerId;
            Result.EndReason = State.EndReason;
            return Result;
        }

        const auto Move = AdvanceTileIndex(ActivePlayer.TileIndex, Input.Roll);
        if (!Move)
        {
            Result.EndReason = State.EndReason;
            return Result;
        }

        // Reject inconsistent board data before changing position, cash or turn count.
        const auto TileSlot = static_cast<std::size_t>(Move->NewIndex);
        const auto& Tile = Tiles[TileSlot];
        if (Tile.Index != Move->NewIndex)
        {
            return Result;
        }
        FGamePlayer* RentRecipient = nullptr;
        if (Tile.Kind == ETileKind::Property)
        {
            if (Tile.PurchasePrice <= 0 || Tile.BaseRent < 0)
            {
                return Result;
            }
            const int OwnerId = State.Owners[TileSlot];
            if (OwnerId != UnownedTile && OwnerId != ActivePlayer.PlayerId)
            {
                for (auto& Player : State.Players)
                {
                    if (Player.PlayerId == OwnerId && !Player.bBankrupt && !Player.bDisconnected)
                    {
                        RentRecipient = &Player;
                        break;
                    }
                }
                if (!RentRecipient)
                {
                    return Result;
                }
            }
        }

        Result.bAccepted = true;
        ActivePlayer.TileIndex = Move->NewIndex;
        if (Move->bPassedStart)
        {
            ActivePlayer.Balance = SafeAddInt(ActivePlayer.Balance, PassStartBonus);
            Result.bPassedStart = true;
        }

        auto ApplyCharge = [&](int Amount, FGamePlayer* Recipient) -> int
        {
            const bool bCannotPay = ActivePlayer.Balance < Amount;
            const int Available = ActivePlayer.Balance > 0 ? ActivePlayer.Balance : 0;
            int Paid = bCannotPay ? Available : Amount;
            int Credited = 0;
            if (Recipient)
            {
                const int RecipientHeadroom = Recipient->Balance >= 0
                    ? ((std::numeric_limits<int>::max)() - Recipient->Balance)
                    : (std::numeric_limits<int>::max)();
                if (Paid > RecipientHeadroom)
                {
                    Paid = RecipientHeadroom;
                }
                Recipient->Balance = SafeAddInt(Recipient->Balance, Paid);
                Credited = Paid;
            }
            ActivePlayer.Balance = Available - Paid;
            Result.AmountDeducted = Paid;
            Result.AmountCredited = Credited;
            if (bCannotPay)
            {
                ActivePlayer.bBankrupt = true;
                ReleasePlayerProperties(State, ActivePlayer.PlayerId);
                Result.bBankrupted = true;
            }
            return Paid;
        };

        switch (Tile.Kind)
        {
        case ETileKind::Property:
        {
            const int OwnerId = State.Owners[TileSlot];
            if (OwnerId == UnownedTile)
            {
                if (Input.bWantsToBuy && ActivePlayer.Balance >= Tile.PurchasePrice)
                {
                    ActivePlayer.Balance -= Tile.PurchasePrice;
                    State.Owners[TileSlot] = ActivePlayer.PlayerId;
                    Result.bPurchased = true;
                    Result.AmountDeducted = Tile.PurchasePrice;
                }
            }
            else if (RentRecipient && Tile.BaseRent > 0)
            {
                const int Paid = ApplyCharge(Tile.BaseRent, RentRecipient);
                Result.bPaidRent = (Paid > 0);
            }
            break;
        }
        case ETileKind::Tax:
            (void)ApplyCharge(TaxAmount, nullptr);
            break;
        case ETileKind::Chance:
            ActivePlayer.Balance = SafeAddInt(ActivePlayer.Balance, ChanceReward);
            break;
        case ETileKind::Community:
            (void)ApplyCharge(CommunityCost, nullptr);
            break;
        case ETileKind::GoToPenalty:
            ActivePlayer.TileIndex = PenaltyTileIndex;
            ActivePlayer.SkipTurns = 1;
            Result.bSentToPenalty = true;
            (void)ApplyCharge(PenaltyFine, nullptr);
            break;
        case ETileKind::Start:
        case ETileKind::FreeParking:
        case ETileKind::PenaltyZone:
            break;
        }

        ++State.CompletedTurns;
        Result.NewTileIndex = ActivePlayer.TileIndex;
        Result.BalanceAfter = ActivePlayer.Balance;

        EvaluateGameEnd(State, Tiles);
        if (!State.bFinished)
        {
            AdvanceActivePlayerSlot(State);
        }

        Result.bGameFinished = State.bFinished;
        Result.WinnerPlayerId = State.WinnerPlayerId;
        Result.EndReason = State.EndReason;
        return Result;
    }
}
