#pragma once

#include "CityRoute.h"

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <vector>

namespace CityGames
{
    struct FPlayerSnapshot
    {
        int PlayerId;
        int TileIndex;
        int Balance;
    };

    struct FTurnSnapshot
    {
        int TurnNumber;
        int ActivePlayerId;
        std::vector<FPlayerSnapshot> Players;
        std::array<int, TileCount> Owners{};
    };

    enum class EDiffField
    {
        None,
        TurnCount,
        TurnNumber,
        ActivePlayer,
        PlayerCount,
        PlayerId,
        TileIndex,
        Balance,
        Ownership
    };

    struct FTurnDiff
    {
        EDiffField Field;
        int RecordIndex;
        int TurnNumber;
        int SubjectId;
        int ExpectedValue;
        int ActualValue;
        std::string Message;
    };

    [[nodiscard]] inline std::optional<FTurnDiff> FindFirstTurnDiff(
        const std::vector<FTurnSnapshot>& ClientA,
        const std::vector<FTurnSnapshot>& ClientB)
    {
        const std::size_t CommonCount = (std::min)(ClientA.size(), ClientB.size());
        for (std::size_t i = 0; i < CommonCount; ++i)
        {
            const auto& A = ClientA[i];
            const auto& B = ClientB[i];
            const int RecordIdx = static_cast<int>(i);

            if (A.TurnNumber != B.TurnNumber)
            {
                return FTurnDiff{
                    EDiffField::TurnNumber, RecordIdx, A.TurnNumber, -1,
                    A.TurnNumber, B.TurnNumber,
                    "Turn number mismatch at record " + std::to_string(RecordIdx)
                };
            }
            if (A.ActivePlayerId != B.ActivePlayerId)
            {
                return FTurnDiff{
                    EDiffField::ActivePlayer, RecordIdx, A.TurnNumber, -1,
                    A.ActivePlayerId, B.ActivePlayerId,
                    "Active player mismatch at turn " + std::to_string(A.TurnNumber)
                };
            }
            if (A.Players.size() != B.Players.size())
            {
                return FTurnDiff{
                    EDiffField::PlayerCount, RecordIdx, A.TurnNumber, -1,
                    static_cast<int>(A.Players.size()), static_cast<int>(B.Players.size()),
                    "Player count mismatch at turn " + std::to_string(A.TurnNumber)
                };
            }
            for (std::size_t p = 0; p < A.Players.size(); ++p)
            {
                const auto& PA = A.Players[p];
                const auto& PB = B.Players[p];
                if (PA.PlayerId != PB.PlayerId)
                {
                    return FTurnDiff{
                        EDiffField::PlayerId, RecordIdx, A.TurnNumber, static_cast<int>(p),
                        PA.PlayerId, PB.PlayerId,
                        "Player ID mismatch at turn " + std::to_string(A.TurnNumber) +
                            " slot " + std::to_string(p)
                    };
                }
                if (PA.TileIndex != PB.TileIndex)
                {
                    return FTurnDiff{
                        EDiffField::TileIndex, RecordIdx, A.TurnNumber, PA.PlayerId,
                        PA.TileIndex, PB.TileIndex,
                        "Tile index mismatch at turn " + std::to_string(A.TurnNumber) +
                            " for player " + std::to_string(PA.PlayerId)
                    };
                }
                if (PA.Balance != PB.Balance)
                {
                    return FTurnDiff{
                        EDiffField::Balance, RecordIdx, A.TurnNumber, PA.PlayerId,
                        PA.Balance, PB.Balance,
                        "Balance mismatch at turn " + std::to_string(A.TurnNumber) +
                            " for player " + std::to_string(PA.PlayerId)
                    };
                }
            }
            for (int Tile = 0; Tile < TileCount; ++Tile)
            {
                const auto Slot = static_cast<std::size_t>(Tile);
                if (A.Owners[Slot] != B.Owners[Slot])
                {
                    return FTurnDiff{
                        EDiffField::Ownership, RecordIdx, A.TurnNumber, Tile,
                        A.Owners[Slot], B.Owners[Slot],
                        "Ownership mismatch at turn " + std::to_string(A.TurnNumber) +
                            " for tile " + std::to_string(Tile)
                    };
                }
            }
        }

        if (ClientA.size() != ClientB.size())
        {
            return FTurnDiff{
                EDiffField::TurnCount,
                static_cast<int>(CommonCount),
                static_cast<int>(CommonCount),
                -1,
                static_cast<int>(ClientA.size()),
                static_cast<int>(ClientB.size()),
                "Turn log length mismatch"
            };
        }

        return std::nullopt;
    }
}
