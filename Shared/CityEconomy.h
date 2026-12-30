#pragma once

#include "CityTileData.h"

#include <array>
#include <cstdint>
#include <limits>
#include <vector>

namespace CityGames
{
    inline constexpr int StartingBalance = 1500;
    inline constexpr int UnownedTile = -1;

    [[nodiscard]] constexpr int SafeAddInt(int Lhs, int Rhs)
    {
        const std::int64_t Sum = static_cast<std::int64_t>(Lhs) + static_cast<std::int64_t>(Rhs);
        if (Sum > (std::numeric_limits<int>::max)())
        {
            return (std::numeric_limits<int>::max)();
        }
        if (Sum < (std::numeric_limits<int>::min)())
        {
            return (std::numeric_limits<int>::min)();
        }
        return static_cast<int>(Sum);
    }

    enum class EEconomyStatus
    {
        Success,
        InvalidPlayer,
        InvalidTile,
        TileNotPurchasable,
        AlreadyOwned,
        InsufficientFunds,
        NoRentDue,
        OwnProperty
    };

    struct FPlayerEconomyState
    {
        int PlayerId;
        int Balance;
    };

    struct FEconomyTransaction
    {
        EEconomyStatus Status;
        int ActingPlayerId;
        int CounterpartyPlayerId;
        int TileIndex;
        int Amount;
        int ActingBalanceAfter;
        int CounterpartyBalanceAfter;
    };

    struct FEconomyBoardState
    {
        std::array<int, TileCount> Owners{};
        std::vector<FPlayerEconomyState> Players;

        [[nodiscard]] FPlayerEconomyState* FindPlayer(int PlayerId)
        {
            for (auto& Player : Players)
            {
                if (Player.PlayerId == PlayerId)
                {
                    return &Player;
                }
            }
            return nullptr;
        }

        [[nodiscard]] const FPlayerEconomyState* FindPlayer(int PlayerId) const
        {
            for (const auto& Player : Players)
            {
                if (Player.PlayerId == PlayerId)
                {
                    return &Player;
                }
            }
            return nullptr;
        }

        [[nodiscard]] int TotalMoney() const
        {
            std::int64_t Total = 0;
            for (const auto& Player : Players)
            {
                Total += static_cast<std::int64_t>(Player.Balance);
            }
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
    };

    [[nodiscard]] inline FEconomyBoardState MakeEconomyState(
        int PlayerCount,
        int InitialBalance = StartingBalance)
    {
        FEconomyBoardState State{};
        State.Owners.fill(UnownedTile);
        const int SafeBalance = InitialBalance > 0 ? InitialBalance : 0;
        State.Players.reserve(PlayerCount > 0 ? static_cast<std::size_t>(PlayerCount) : 0);
        for (int Id = 0; Id < PlayerCount; ++Id)
        {
            State.Players.push_back(FPlayerEconomyState{Id, SafeBalance});
        }
        return State;
    }

    [[nodiscard]] inline FEconomyTransaction PurchaseProperty(
        FEconomyBoardState& State,
        int PlayerId,
        int TileIndex,
        const std::array<FTileDefinition, TileCount>& Tiles = DefaultBoardTiles)
    {
        auto* Buyer = State.FindPlayer(PlayerId);
        if (!Buyer)
        {
            return FEconomyTransaction{EEconomyStatus::InvalidPlayer, PlayerId, UnownedTile, TileIndex, 0, 0, 0};
        }
        if (TileIndex < 0 || TileIndex >= TileCount)
        {
            return FEconomyTransaction{
                EEconomyStatus::InvalidTile, PlayerId, UnownedTile, TileIndex, 0, Buyer->Balance, 0
            };
        }

        const auto Slot = static_cast<std::size_t>(TileIndex);
        const auto& Tile = Tiles[Slot];
        if (Tile.Index != TileIndex || Tile.Kind != ETileKind::Property ||
            Tile.PurchasePrice <= 0 || Tile.BaseRent < 0)
        {
            return FEconomyTransaction{
                EEconomyStatus::TileNotPurchasable, PlayerId, UnownedTile, TileIndex, 0, Buyer->Balance, 0
            };
        }
        if (State.Owners[Slot] != UnownedTile)
        {
            return FEconomyTransaction{
                EEconomyStatus::AlreadyOwned, PlayerId, State.Owners[Slot], TileIndex, 0, Buyer->Balance, 0
            };
        }
        if (Buyer->Balance < Tile.PurchasePrice)
        {
            return FEconomyTransaction{
                EEconomyStatus::InsufficientFunds, PlayerId, UnownedTile, TileIndex, Tile.PurchasePrice, Buyer->Balance, 0
            };
        }

        Buyer->Balance -= Tile.PurchasePrice;
        State.Owners[Slot] = PlayerId;
        return FEconomyTransaction{
            EEconomyStatus::Success, PlayerId, UnownedTile, TileIndex, Tile.PurchasePrice, Buyer->Balance, 0
        };
    }

    [[nodiscard]] inline FEconomyTransaction PayRent(
        FEconomyBoardState& State,
        int VisitorPlayerId,
        int TileIndex,
        const std::array<FTileDefinition, TileCount>& Tiles = DefaultBoardTiles)
    {
        auto* Visitor = State.FindPlayer(VisitorPlayerId);
        if (!Visitor)
        {
            return FEconomyTransaction{EEconomyStatus::InvalidPlayer, VisitorPlayerId, UnownedTile, TileIndex, 0, 0, 0};
        }
        if (TileIndex < 0 || TileIndex >= TileCount)
        {
            return FEconomyTransaction{
                EEconomyStatus::InvalidTile, VisitorPlayerId, UnownedTile, TileIndex, 0, Visitor->Balance, 0
            };
        }

        const auto Slot = static_cast<std::size_t>(TileIndex);
        const auto& Tile = Tiles[Slot];
        if (Tile.Index != TileIndex || Tile.Kind != ETileKind::Property || Tile.BaseRent <= 0)
        {
            return FEconomyTransaction{
                EEconomyStatus::NoRentDue, VisitorPlayerId, UnownedTile, TileIndex, 0, Visitor->Balance, 0
            };
        }

        const int OwnerId = State.Owners[Slot];
        if (OwnerId == UnownedTile)
        {
            return FEconomyTransaction{
                EEconomyStatus::NoRentDue, VisitorPlayerId, UnownedTile, TileIndex, 0, Visitor->Balance, 0
            };
        }
        if (OwnerId == VisitorPlayerId)
        {
            return FEconomyTransaction{
                EEconomyStatus::OwnProperty, VisitorPlayerId, OwnerId, TileIndex, 0, Visitor->Balance, Visitor->Balance
            };
        }

        auto* Owner = State.FindPlayer(OwnerId);
        if (!Owner)
        {
            return FEconomyTransaction{
                EEconomyStatus::InvalidPlayer, VisitorPlayerId, OwnerId, TileIndex, 0, Visitor->Balance, 0
            };
        }
        if (Visitor->Balance < Tile.BaseRent)
        {
            return FEconomyTransaction{
                EEconomyStatus::InsufficientFunds,
                VisitorPlayerId,
                OwnerId,
                TileIndex,
                Tile.BaseRent,
                Visitor->Balance,
                Owner->Balance
            };
        }

        const int OwnerHeadroom = Owner->Balance >= 0
            ? ((std::numeric_limits<int>::max)() - Owner->Balance)
            : (std::numeric_limits<int>::max)();
        const int Transfer = OwnerHeadroom < Tile.BaseRent ? OwnerHeadroom : Tile.BaseRent;
        Visitor->Balance -= Transfer;
        Owner->Balance = SafeAddInt(Owner->Balance, Transfer);
        return FEconomyTransaction{
            EEconomyStatus::Success,
            VisitorPlayerId,
            OwnerId,
            TileIndex,
            Transfer,
            Visitor->Balance,
            Owner->Balance
        };
    }
}
