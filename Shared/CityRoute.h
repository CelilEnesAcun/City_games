#pragma once

#include <optional>

namespace CityGames
{
    // Coordinates start at the top left. X grows right, Y grows down.
    inline constexpr int GridWidth = 11;
    inline constexpr int EdgeLength = GridWidth - 1;
    inline constexpr int TileCount = 4 * EdgeLength;

    struct FGridPosition
    {
        int X;
        int Y;
    };

    // Each edge owns its starting corner. The next corner starts a new edge.
    [[nodiscard]] constexpr std::optional<FGridPosition> GetTilePosition(int TileIndex)
    {
        if (TileIndex < 0 || TileIndex >= TileCount)
        {
            return std::nullopt;
        }

        const int Offset = TileIndex % EdgeLength;
        switch (TileIndex / EdgeLength)
        {
        case 0:
            return FGridPosition{Offset, 0};
        case 1:
            return FGridPosition{EdgeLength, Offset};
        case 2:
            return FGridPosition{EdgeLength - Offset, EdgeLength};
        default:
            return FGridPosition{0, EdgeLength - Offset};
        }
    }
}
