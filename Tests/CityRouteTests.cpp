#include "../Shared/CityRoute.h"

#include <array>
#include <cstdlib>
#include <iostream>
#include <limits>

namespace
{
    using CityGames::EdgeLength;
    using CityGames::FGridPosition;
    using CityGames::GetTilePosition;
    using CityGames::GridWidth;
    using CityGames::TileCount;

    bool IsEdge(int Value)
    {
        return Value == 0 || Value == EdgeLength;
    }

    bool CheckRoute()
    {
        std::array<bool, GridWidth * GridWidth> Visited{};
        int CornerCount = 0;
        for (int Index = 0; Index < TileCount; ++Index)
        {
            const auto Tile = GetTilePosition(Index);
            if (!Tile || Tile->X < 0 || Tile->X >= GridWidth ||
                Tile->Y < 0 || Tile->Y >= GridWidth)
            {
                std::cerr << "Outside grid at tile " << Index << '\n';
                return false;
            }

            const int Cell = Tile->Y * GridWidth + Tile->X;
            if (Visited[Cell] || (!IsEdge(Tile->X) && !IsEdge(Tile->Y)))
            {
                std::cerr << "Repeated or interior cell at tile " << Index << '\n';
                return false;
            }
            Visited[Cell] = true;
            if (IsEdge(Tile->X) && IsEdge(Tile->Y))
            {
                ++CornerCount;
            }

            const auto Next = GetTilePosition((Index + 1) % TileCount);
            if (!Next || std::abs(Next->X - Tile->X) + std::abs(Next->Y - Tile->Y) != 1)
            {
                std::cerr << "Broken connection after tile " << Index << '\n';
                return false;
            }
        }
        if (CornerCount != 4)
        {
            std::cerr << "Unexpected corner count: " << CornerCount << '\n';
            return false;
        }
        return true;
    }

    bool CheckPositions()
    {
        struct FExample
        {
            int Index;
            FGridPosition Expected;
        };
        constexpr FExample Examples[] = {
            {0, {0, 0}}, {1, {1, 0}}, {9, {9, 0}}, {10, {10, 0}},
            {11, {10, 1}}, {19, {10, 9}}, {20, {10, 10}}, {21, {9, 10}},
            {29, {1, 10}}, {30, {0, 10}}, {31, {0, 9}}, {39, {0, 1}}
        };
        for (const auto& Example : Examples)
        {
            const auto Tile = GetTilePosition(Example.Index);
            if (!Tile || Tile->X != Example.Expected.X || Tile->Y != Example.Expected.Y)
            {
                std::cerr << "Wrong coordinates at tile " << Example.Index << '\n';
                return false;
            }
        }
        return true;
    }
}

int main()
{
    static_assert(CityGames::TileCount == 40);
    for (int Invalid : {-1, 40, std::numeric_limits<int>::min(), std::numeric_limits<int>::max()})
    {
        if (CityGames::GetTilePosition(Invalid))
        {
            std::cerr << "Accepted invalid tile " << Invalid << '\n';
            return EXIT_FAILURE;
        }
    }
    if (!CheckPositions() || !CheckRoute())
    {
        return EXIT_FAILURE;
    }
    std::cout << "PASS: 40 unique tiles, 4 corners, closed route, invalid indices rejected.\n";
    return EXIT_SUCCESS;
}
