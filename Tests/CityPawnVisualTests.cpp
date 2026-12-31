#include "../Shared/CityPawnVisual.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string_view>
#include <vector>

namespace
{
    using CityGames::ComputePawnPlacement;
    using CityGames::FBoardLayoutConfig;
    using CityGames::FColorRgb;
    using CityGames::FPawnPlacement;
    using CityGames::GetPawnVisualProfile;
    using CityGames::MaxPawnPlayers;
    using CityGames::TileIndexToWorldCenter;

    bool NearlyEqual(double A, double B, double Eps = 1e-6)
    {
        return std::abs(A - B) <= Eps;
    }

    bool ColorsEqual(const FColorRgb& A, const FColorRgb& B)
    {
        return std::abs(A.R - B.R) <= 1e-5f &&
               std::abs(A.G - B.G) <= 1e-5f &&
               std::abs(A.B - B.B) <= 1e-5f;
    }

    bool CheckSinglePawnCenters()
    {
        const FBoardLayoutConfig Config{};
        constexpr double PawnHeight = 80.0;
        constexpr double PawnRadius = 25.0;
        constexpr int TestTiles[4] = {0, 1, 10, 39};

        for (int TileIndex : TestTiles)
        {
            const auto ExpectedCenter = TileIndexToWorldCenter(TileIndex, Config);
            const auto Placement = ComputePawnPlacement(0, TileIndex, 0, 1, PawnHeight, PawnRadius, Config);
            if (!ExpectedCenter || !Placement)
            {
                std::cerr << "Failed to compute single pawn placement on tile " << TileIndex << '\n';
                return false;
            }
            if (!NearlyEqual(Placement->WorldPosition.X, ExpectedCenter->X) ||
                !NearlyEqual(Placement->WorldPosition.Y, ExpectedCenter->Y) ||
                !NearlyEqual(Placement->BaseZ, Config.TileHeight) ||
                !NearlyEqual(Placement->WorldPosition.Z, Config.TileHeight + PawnHeight * 0.5) ||
                !Placement->bAboveTileSurface ||
                !Placement->bInsideTileBounds)
            {
                std::cerr << "Single pawn misaligned on tile " << TileIndex << '\n';
                return false;
            }
        }
        return true;
    }

    bool CheckReplacementProfiles()
    {
        using CityGames::AssignPawnProfiles;
        const auto Expected = CityGames::FPawnProfileOwners{0, 5, 2, 3, 4};
        if (AssignPawnProfiles({0, 2, 3, 4, 5}) != Expected ||
            AssignPawnProfiles({5, 4, 0, 3, 2}) != Expected ||
            AssignPawnProfiles({52, 15, 20, 11, 7}) != CityGames::FPawnProfileOwners{7, 11, 15, 20, 52} ||
            AssignPawnProfiles({1, 6}) != CityGames::FPawnProfileOwners{6, 1, -1, -1, -1} ||
            AssignPawnProfiles({0, 0}) || AssignPawnProfiles({-1, 2}) ||
            AssignPawnProfiles({0, 1, 2, 3, 4, 5}))
        {
            std::cerr << "Incorrect profile assignment after lobby turnover\n";
            return false;
        }
        return true;
    }

    bool CheckPlayerProfilesUnique()
    {
        constexpr std::string_view ExpectedTags[MaxPawnPlayers] = {"P1", "P2", "P3", "P4", "P5"};

        for (int I = 0; I < MaxPawnPlayers; ++I)
        {
            const auto A = GetPawnVisualProfile(I);
            if (!A || A->PlayerId != I || A->ShortTag != ExpectedTags[I])
            {
                std::cerr << "Invalid profile for player " << I << '\n';
                return false;
            }
            for (int J = I + 1; J < MaxPawnPlayers; ++J)
            {
                const auto B = GetPawnVisualProfile(J);
                if (!B)
                {
                    std::cerr << "Missing profile for player " << J << '\n';
                    return false;
                }
                if (ColorsEqual(A->Color, B->Color) ||
                    A->Shape == B->Shape ||
                    A->ShortTag == B->ShortTag)
                {
                    std::cerr << "Profiles " << I << " and " << J << " are not unique\n";
                    return false;
                }
            }
        }
        return true;
    }

    bool CheckMultiPawnSeparation()
    {
        const FBoardLayoutConfig Config{};
        constexpr double PawnHeight = 80.0;
        constexpr double PawnRadius = 25.0;
        constexpr double MinSeparation = 2.0 * PawnRadius;

        for (int Total = 2; Total <= MaxPawnPlayers; ++Total)
        {
            std::vector<FPawnPlacement> Placements;
            Placements.reserve(static_cast<std::size_t>(Total));

            for (int Slot = 0; Slot < Total; ++Slot)
            {
                const auto Placement = ComputePawnPlacement(Slot, 10, Slot, Total, PawnHeight, PawnRadius, Config);
                if (!Placement || !Placement->bAboveTileSurface || !Placement->bInsideTileBounds)
                {
                    std::cerr << "Invalid multi-pawn placement for total=" << Total
                              << " slot=" << Slot << '\n';
                    return false;
                }
                Placements.push_back(*Placement);
            }

            for (int I = 0; I < Total; ++I)
            {
                for (int J = I + 1; J < Total; ++J)
                {
                    const double Dx = Placements[I].WorldPosition.X - Placements[J].WorldPosition.X;
                    const double Dy = Placements[I].WorldPosition.Y - Placements[J].WorldPosition.Y;
                    const double Dist = std::sqrt(Dx * Dx + Dy * Dy);
                    if (Dist < MinSeparation)
                    {
                        std::cerr << "Pawns overlap for total=" << Total
                                  << " pair=(" << I << "," << J << ") dist=" << Dist << '\n';
                        return false;
                    }
                }
            }
        }
        return true;
    }

    bool CheckInvalidInputs()
    {
        for (int BadPlayer : {-1, 5})
        {
            if (GetPawnVisualProfile(BadPlayer).has_value() ||
                ComputePawnPlacement(BadPlayer, 0, 0, 1).has_value())
            {
                std::cerr << "Accepted invalid player id " << BadPlayer << '\n';
                return false;
            }
        }

        for (int BadTile : {-1, 40})
        {
            if (ComputePawnPlacement(0, BadTile, 0, 1).has_value())
            {
                std::cerr << "Accepted invalid tile index " << BadTile << '\n';
                return false;
            }
        }

        // Issue #26: tiny TileSize must reject overlapping pawns using relative tolerance.
        FBoardLayoutConfig TinyConfig{};
        TinyConfig.TileSize = 1e-5;
        if (ComputePawnPlacement(0, 0, 0, 2, 1e-5, 2.5e-6, TinyConfig).has_value() ||
            ComputePawnPlacement(1, 0, 1, 2, 1e-5, 2.5e-6, TinyConfig).has_value())
        {
            std::cerr << "Accepted overlapping pawns at tiny TileSize=1e-5\n";
            return false;
        }

        if (ComputePawnPlacement(0, 0, 0, 0).has_value() ||
            ComputePawnPlacement(0, 0, -1, 2).has_value() ||
            ComputePawnPlacement(0, 0, 2, 2).has_value() ||
            ComputePawnPlacement(0, 0, 0, 6).has_value() ||
            ComputePawnPlacement(0, 0, 0, 1, 0.0, 25.0).has_value() ||
            ComputePawnPlacement(0, 0, 0, 1, 80.0, 0.0).has_value() ||
            ComputePawnPlacement(0, 0, 0, 1, 80.0, 100.0).has_value() || // == 0.5 * TileSize
            ComputePawnPlacement(0, 0, 0, 1, 80.0, 120.0).has_value() || // > 0.5 * TileSize
            ComputePawnPlacement(0, 0, 0, 5, 80.0, 40.0).has_value() ||  // 5 pawns overlap at r=40
            ComputePawnPlacement(0, 0, 0, 2, 80.0, 50.0).has_value())    // 2 pawns overlap at r=50
        {
            std::cerr << "Accepted invalid slot, count, or pawn dimensions\n";
            return false;
        }

        // Issue #8: extreme TileSize / TileHeight / PawnHeight must not return ±inf coordinates.
        FBoardLayoutConfig MaxSizeConfig{};
        MaxSizeConfig.TileSize = (std::numeric_limits<double>::max)();
        if (ComputePawnPlacement(0, 0, 0, 1, 80.0, 25.0, MaxSizeConfig).has_value())
        {
            std::cerr << "Accepted overflowing TileSize in ComputePawnPlacement\n";
            return false;
        }

        FBoardLayoutConfig MaxHeightConfig{};
        MaxHeightConfig.TileHeight = (std::numeric_limits<double>::max)();
        if (ComputePawnPlacement(0, 0, 0, 1, (std::numeric_limits<double>::max)(), 25.0, MaxHeightConfig).has_value())
        {
            std::cerr << "Accepted overflowing TileHeight/PawnHeight in ComputePawnPlacement\n";
            return false;
        }
        return true;
    }
}

int main()
{
    if (!CheckSinglePawnCenters() ||
        !CheckPlayerProfilesUnique() ||
        !CheckReplacementProfiles() ||
        !CheckMultiPawnSeparation() ||
        !CheckInvalidInputs())
    {
        return EXIT_FAILURE;
    }

    std::cout << "PASS: FU2 pawn profiles, tile 0/1/10/39 center placement, and multi-pawn offsets verified.\n";
    return EXIT_SUCCESS;
}
