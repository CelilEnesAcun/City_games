#pragma once

#include <array>
#include <limits>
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

    [[nodiscard]] constexpr bool operator==(const FGridPosition& Lhs, const FGridPosition& Rhs)
    {
        return Lhs.X == Rhs.X && Lhs.Y == Rhs.Y;
    }

    [[nodiscard]] constexpr bool operator!=(const FGridPosition& Lhs, const FGridPosition& Rhs)
    {
        return !(Lhs == Rhs);
    }

    struct FWorldPoint
    {
        double X;
        double Y;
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

    [[nodiscard]] constexpr bool IsCornerTile(int TileIndex)
    {
        return TileIndex >= 0 && TileIndex < TileCount && (TileIndex % EdgeLength == 0);
    }

    // Returns edge index 0..3 (top, right, bottom, left), or -1 if invalid.
    [[nodiscard]] constexpr int GetEdgeIndex(int TileIndex)
    {
        if (TileIndex < 0 || TileIndex >= TileCount)
        {
            return -1;
        }
        return TileIndex / EdgeLength;
    }

    [[nodiscard]] constexpr std::array<FGridPosition, TileCount> BuildRouteReferenceTable()
    {
        std::array<FGridPosition, TileCount> Table{};
        for (int Index = 0; Index < TileCount; ++Index)
        {
            const auto Pos = GetTilePosition(Index);
            Table[static_cast<std::size_t>(Index)] = Pos ? *Pos : FGridPosition{-1, -1};
        }
        return Table;
    }

    inline constexpr std::array<FGridPosition, TileCount> RouteReferenceTable =
        BuildRouteReferenceTable();

    // Returns centered 2D world coordinates for tile center, or std::nullopt if invalid.
    [[nodiscard]] constexpr std::optional<FWorldPoint> GetTileCenter(int TileIndex, double TileSpacing)
    {
        constexpr double HalfSpan = static_cast<double>(EdgeLength) / 2.0;
        if (!(TileSpacing > 0.0) || TileSpacing > (std::numeric_limits<double>::max)() / HalfSpan)
        {
            return std::nullopt;
        }
        const auto Tile = GetTilePosition(TileIndex);
        if (!Tile)
        {
            return std::nullopt;
        }
        return FWorldPoint{
            (static_cast<double>(Tile->X) - HalfSpan) * TileSpacing,
            (static_cast<double>(Tile->Y) - HalfSpan) * TileSpacing
        };
    }
}
