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

    bool CheckReferenceTable()
    {
        constexpr std::array<FGridPosition, TileCount> Expected = {{
            // Top edge (0..9)
            {0, 0}, {1, 0}, {2, 0}, {3, 0}, {4, 0}, {5, 0}, {6, 0}, {7, 0}, {8, 0}, {9, 0},
            // Right edge (10..19)
            {10, 0}, {10, 1}, {10, 2}, {10, 3}, {10, 4}, {10, 5}, {10, 6}, {10, 7}, {10, 8}, {10, 9},
            // Bottom edge (20..29)
            {10, 10}, {9, 10}, {8, 10}, {7, 10}, {6, 10}, {5, 10}, {4, 10}, {3, 10}, {2, 10}, {1, 10},
            // Left edge (30..39)
            {0, 10}, {0, 9}, {0, 8}, {0, 7}, {0, 6}, {0, 5}, {0, 4}, {0, 3}, {0, 2}, {0, 1}
        }};

        for (int Index = 0; Index < TileCount; ++Index)
        {
            const auto Tile = GetTilePosition(Index);
            const auto& ExpectedPos = Expected[static_cast<std::size_t>(Index)];
            const auto& TablePos = CityGames::RouteReferenceTable[static_cast<std::size_t>(Index)];
            if (!Tile || *Tile != ExpectedPos || TablePos != ExpectedPos)
            {
                std::cerr << "Reference table mismatch at tile " << Index << '\n';
                return false;
            }
        }
        return true;
    }

    bool CheckEdgesAndWrap()
    {
        constexpr std::array<FGridPosition, 4> Directions = {{
            {1, 0}, {0, 1}, {-1, 0}, {0, -1}
        }};

        for (int Edge = 0; Edge < 4; ++Edge)
        {
            int Steps = 0;
            const auto& Dir = Directions[static_cast<std::size_t>(Edge)];
            for (int Offset = 0; Offset < EdgeLength; ++Offset)
            {
                const int Index = Edge * EdgeLength + Offset;
                const int NextIndex = (Index + 1) % TileCount;
                if (CityGames::GetEdgeIndex(Index) != Edge)
                {
                    std::cerr << "Wrong edge index at tile " << Index << '\n';
                    return false;
                }
                const bool ExpectedCorner = (Offset == 0);
                if (CityGames::IsCornerTile(Index) != ExpectedCorner)
                {
                    std::cerr << "Wrong corner flag at tile " << Index << '\n';
                    return false;
                }
                const auto Cur = GetTilePosition(Index);
                const auto Next = GetTilePosition(NextIndex);
                if (!Cur || !Next ||
                    Next->X - Cur->X != Dir.X || Next->Y - Cur->Y != Dir.Y)
                {
                    std::cerr << "Wrong step direction from tile " << Index << " to " << NextIndex << '\n';
                    return false;
                }
                ++Steps;
            }
            if (Steps != 10)
            {
                std::cerr << "Unexpected step count on edge " << Edge << ": " << Steps << '\n';
                return false;
            }
        }

        // Verify 39 -> 0 is a single step.
        const auto Tile39 = GetTilePosition(39);
        const auto Tile0 = GetTilePosition(0);
        if (!Tile39 || !Tile0 ||
            std::abs(Tile0->X - Tile39->X) + std::abs(Tile0->Y - Tile39->Y) != 1)
        {
            std::cerr << "39 -> 0 wrap is not a single step\n";
            return false;
        }

        if (CityGames::GetEdgeIndex(-1) != -1 || CityGames::GetEdgeIndex(TileCount) != -1)
        {
            std::cerr << "Accepted invalid edge index\n";
            return false;
        }
        if (CityGames::IsCornerTile(-1) || CityGames::IsCornerTile(TileCount))
        {
            std::cerr << "Accepted invalid corner tile index\n";
            return false;
        }

        // Verify centered world coordinates are unique and reject invalid inputs.
        constexpr double Spacing = 2.0;
        std::array<CityGames::FWorldPoint, TileCount> Centers{};
        for (int Index = 0; Index < TileCount; ++Index)
        {
            const auto Center = CityGames::GetTileCenter(Index, Spacing);
            if (!Center)
            {
                std::cerr << "Missing world center at tile " << Index << '\n';
                return false;
            }
            Centers[static_cast<std::size_t>(Index)] = *Center;
            for (int Prev = 0; Prev < Index; ++Prev)
            {
                const auto& PrevCenter = Centers[static_cast<std::size_t>(Prev)];
                if (PrevCenter.X == Center->X && PrevCenter.Y == Center->Y)
                {
                    std::cerr << "Duplicate world center at tile " << Index << '\n';
                    return false;
                }
            }
        }
        if (CityGames::GetTileCenter(-1, Spacing) ||
            CityGames::GetTileCenter(TileCount, Spacing) ||
            CityGames::GetTileCenter(0, 0.0) ||
            CityGames::GetTileCenter(0, -1.0) ||
            CityGames::GetTileCenter(0, std::numeric_limits<double>::quiet_NaN()) ||
            CityGames::GetTileCenter(0, std::numeric_limits<double>::infinity()) ||
            CityGames::GetTileCenter(0, std::numeric_limits<double>::max()))
        {
            std::cerr << "Accepted invalid GetTileCenter arguments\n";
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
    if (!CheckPositions() || !CheckRoute() || !CheckReferenceTable() || !CheckEdgesAndWrap())
    {
        return EXIT_FAILURE;
    }
    std::cout << "PASS: 40 unique tiles, 4 corners, closed route, invalid indices rejected.\n";
    return EXIT_SUCCESS;
}
