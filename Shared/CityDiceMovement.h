#pragma once

#include "CityRoute.h"

#include <optional>

namespace CityGames
{
    inline constexpr int MinDieValue = 1;
    inline constexpr int MaxDieValue = 6;

    struct FDiceRoll
    {
        int First;
        int Second;
    };

    struct FMoveOutcome
    {
        int TotalSteps;
        int PreviousIndex;
        int NewIndex;
        bool bPassedStart;
        bool bIsDouble;
    };

    [[nodiscard]] constexpr bool IsValidDieValue(int Value)
    {
        return Value >= MinDieValue && Value <= MaxDieValue;
    }

    [[nodiscard]] constexpr bool IsValidDiceRoll(FDiceRoll Roll)
    {
        return IsValidDieValue(Roll.First) && IsValidDieValue(Roll.Second);
    }

    [[nodiscard]] constexpr std::optional<int> AdvanceBySteps(int CurrentIndex, int Steps)
    {
        if (CurrentIndex < 0 || CurrentIndex >= TileCount || Steps < 0)
        {
            return std::nullopt;
        }
        return (CurrentIndex + (Steps % TileCount)) % TileCount;
    }

    [[nodiscard]] constexpr std::optional<FMoveOutcome> AdvanceTileIndex(
        int CurrentIndex,
        FDiceRoll Roll)
    {
        if (CurrentIndex < 0 || CurrentIndex >= TileCount || !IsValidDiceRoll(Roll))
        {
            return std::nullopt;
        }

        const int TotalSteps = Roll.First + Roll.Second;
        const int RawTarget = CurrentIndex + TotalSteps;
        return FMoveOutcome{
            TotalSteps,
            CurrentIndex,
            RawTarget % TileCount,
            RawTarget >= TileCount,
            Roll.First == Roll.Second
        };
    }
}
