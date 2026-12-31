#include "../Shared/CityBoardView.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <vector>

namespace
{
    using CityGames::BuildBoardVisualLayout;
    using CityGames::ComputeTopDownCameraFrame;
    using CityGames::EBoardSurfaceMaterial;
    using CityGames::FBoardLayoutConfig;
    using CityGames::FColorRgb;
    using CityGames::FVec3;
    using CityGames::GetDefaultBoardLighting;
    using CityGames::GetMaterialColor;
    using CityGames::IsCornerTileIndex;
    using CityGames::TileCount;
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

    bool CheckLayoutAndUniqueness()
    {
        const FBoardLayoutConfig Config{};
        const auto Layout = BuildBoardVisualLayout(Config);
        if (Layout.size() != static_cast<std::size_t>(TileCount))
        {
            std::cerr << "Expected 40 tiles, got " << Layout.size() << '\n';
            return false;
        }

        int CornerCount = 0;
        int NormalCount = 0;
        int StartCount = 0;

        for (std::size_t I = 0; I < Layout.size(); ++I)
        {
            const auto& Tile = Layout[I];
            if (Tile.TileIndex != static_cast<int>(I))
            {
                std::cerr << "Mismatched tile index at " << I << '\n';
                return false;
            }
            if (!NearlyEqual(Tile.TopSurfaceZ, Config.TileHeight) ||
                !NearlyEqual(Tile.WorldCenter.Z, Config.TileHeight))
            {
                std::cerr << "Wrong top surface Z at tile " << I << '\n';
                return false;
            }

            if (IsCornerTileIndex(Tile.TileIndex))
            {
                if (!Tile.bIsCorner)
                {
                    std::cerr << "Corner flag missing at tile " << I << '\n';
                    return false;
                }
                ++CornerCount;
                if (Tile.TileIndex == 0)
                {
                    if (Tile.Material != EBoardSurfaceMaterial::StartCorner)
                    {
                        std::cerr << "Tile 0 must use StartCorner material\n";
                        return false;
                    }
                    ++StartCount;
                }
                else if (Tile.Material != EBoardSurfaceMaterial::CornerTile)
                {
                    std::cerr << "Corner tile " << I << " must use CornerTile material\n";
                    return false;
                }
            }
            else
            {
                if (Tile.bIsCorner || Tile.Material != EBoardSurfaceMaterial::NormalTile)
                {
                    std::cerr << "Normal tile " << I << " has wrong flags or material\n";
                    return false;
                }
                ++NormalCount;
            }

            for (std::size_t J = I + 1; J < Layout.size(); ++J)
            {
                const FVec3& A = Tile.WorldCenter;
                const FVec3& B = Layout[J].WorldCenter;
                if (NearlyEqual(A.X, B.X) && NearlyEqual(A.Y, B.Y) && NearlyEqual(A.Z, B.Z))
                {
                    std::cerr << "Duplicate world center between tiles " << I << " and " << J << '\n';
                    return false;
                }
            }
        }

        if (CornerCount != 4 || NormalCount != 36 || StartCount != 1)
        {
            std::cerr << "Unexpected tile counts: corners=" << CornerCount
                      << " normal=" << NormalCount << " start=" << StartCount << '\n';
            return false;
        }
        return true;
    }

    bool CheckResizeInvariant()
    {
        FBoardLayoutConfig Config{};
        const auto Before = BuildBoardVisualLayout(Config);

        Config.TileSize = 350.0;
        const auto Resized = BuildBoardVisualLayout(Config);
        if (Resized.size() != static_cast<std::size_t>(TileCount))
        {
            std::cerr << "Resized layout does not have 40 tiles\n";
            return false;
        }

        Config.TileSize = 200.0;
        const auto After = BuildBoardVisualLayout(Config);
        if (Before.size() != After.size())
        {
            std::cerr << "Layout size changed after resize round-trip\n";
            return false;
        }

        for (std::size_t I = 0; I < Before.size(); ++I)
        {
            if (Before[I].TileIndex != After[I].TileIndex ||
                !NearlyEqual(Before[I].WorldCenter.X, After[I].WorldCenter.X) ||
                !NearlyEqual(Before[I].WorldCenter.Y, After[I].WorldCenter.Y) ||
                !NearlyEqual(Before[I].WorldCenter.Z, After[I].WorldCenter.Z) ||
                Before[I].Material != After[I].Material ||
                Before[I].bIsCorner != After[I].bIsCorner)
            {
                std::cerr << "Resize round-trip invariant failed at tile " << I << '\n';
                return false;
            }
        }
        return true;
    }

    bool CheckInvalidInputs()
    {
        for (int InvalidIndex : {-1, 40, std::numeric_limits<int>::min(), std::numeric_limits<int>::max()})
        {
            if (TileIndexToWorldCenter(InvalidIndex).has_value())
            {
                std::cerr << "Accepted invalid tile index " << InvalidIndex << '\n';
                return false;
            }
        }

        for (double BadSize : {
                 0.0,
                 -1.0,
                 -200.0,
                 std::numeric_limits<double>::quiet_NaN(),
                 (std::numeric_limits<double>::max)()})
        {
            FBoardLayoutConfig BadConfig{};
            BadConfig.TileSize = BadSize;
            if (TileIndexToWorldCenter(0, BadConfig).has_value())
            {
                std::cerr << "Accepted invalid tile size in TileIndexToWorldCenter\n";
                return false;
            }
            if (!BuildBoardVisualLayout(BadConfig).empty())
            {
                std::cerr << "Expected empty layout for invalid tile size\n";
                return false;
            }
        }

        // Issue #7: huge TileSize and NaN TileHeight must yield finite, non-visible camera frames.
        FBoardLayoutConfig OverflowCamera{};
        OverflowCamera.TileSize = (std::numeric_limits<double>::max)() / 10.0;
        const auto OverflowFrame = ComputeTopDownCameraFrame(OverflowCamera);
        if (OverflowFrame.bAllFortyTilesVisible || OverflowFrame.bAllFourCornersVisible ||
            !std::isfinite(OverflowFrame.Location.X) ||
            !std::isfinite(OverflowFrame.Location.Y) ||
            !std::isfinite(OverflowFrame.Location.Z))
        {
            std::cerr << "Camera overflow produced non-finite frame\n";
            return false;
        }

        FBoardLayoutConfig NanHeightCamera{};
        NanHeightCamera.TileHeight = std::numeric_limits<double>::quiet_NaN();
        const auto NanFrame = ComputeTopDownCameraFrame(NanHeightCamera);
        if (NanFrame.bAllFortyTilesVisible || NanFrame.bAllFourCornersVisible ||
            !std::isfinite(NanFrame.LookAtTarget.Z))
        {
            std::cerr << "NaN TileHeight leaked into camera LookAtTarget\n";
            return false;
        }

        // Issue #27: zero, negative, and non-finite TileHeight must be rejected.
        for (double BadHeight : {
                 0.0,
                 -1.0,
                 -20.0,
                 std::numeric_limits<double>::quiet_NaN(),
                 std::numeric_limits<double>::infinity(),
                 -std::numeric_limits<double>::infinity()})
        {
            FBoardLayoutConfig BadHeightConfig{};
            BadHeightConfig.TileHeight = BadHeight;
            if (TileIndexToWorldCenter(0, BadHeightConfig).has_value())
            {
                std::cerr << "Accepted invalid TileHeight in TileIndexToWorldCenter\n";
                return false;
            }
            if (!BuildBoardVisualLayout(BadHeightConfig).empty())
            {
                std::cerr << "Expected empty layout for invalid TileHeight\n";
                return false;
            }
            const auto BadHeightFrame = ComputeTopDownCameraFrame(BadHeightConfig);
            if (BadHeightFrame.bAllFortyTilesVisible || BadHeightFrame.bAllFourCornersVisible ||
                !std::isfinite(BadHeightFrame.LookAtTarget.Z))
            {
                std::cerr << "Invalid TileHeight accepted by ComputeTopDownCameraFrame\n";
                return false;
            }
        }
        return true;
    }

    bool CheckMaterials()
    {
        const EBoardSurfaceMaterial Materials[4] = {
            EBoardSurfaceMaterial::Base,
            EBoardSurfaceMaterial::NormalTile,
            EBoardSurfaceMaterial::CornerTile,
            EBoardSurfaceMaterial::StartCorner
        };

        for (int I = 0; I < 4; ++I)
        {
            const FColorRgb A = GetMaterialColor(Materials[I]);
            for (int J = I + 1; J < 4; ++J)
            {
                const FColorRgb B = GetMaterialColor(Materials[J]);
                if (ColorsEqual(A, B))
                {
                    std::cerr << "Materials " << I << " and " << J << " share the same color\n";
                    return false;
                }
            }
        }
        return true;
    }

    bool CheckCameraAndLighting()
    {
        const double Aspects[2] = {1280.0 / 720.0, 1920.0 / 1080.0};
        for (double Aspect : Aspects)
        {
            FBoardLayoutConfig Config{};
            Config.AspectRatio = Aspect;
            const auto Frame = ComputeTopDownCameraFrame(Config);
            if (!Frame.bAllFortyTilesVisible || !Frame.bAllFourCornersVisible)
            {
                std::cerr << "Camera failed to frame all tiles/corners at aspect " << Aspect << '\n';
                return false;
            }
        }

        const auto Lighting = GetDefaultBoardLighting();
        if (!Lighting.bSoftShadows || !(Lighting.KeyIntensity > 0.0) || !(Lighting.FillIntensity > 0.0))
        {
            std::cerr << "Default lighting preset invalid\n";
            return false;
        }
        return true;
    }
}

int main()
{
    if (!CheckLayoutAndUniqueness() ||
        !CheckResizeInvariant() ||
        !CheckInvalidInputs() ||
        !CheckMaterials() ||
        !CheckCameraAndLighting())
    {
        return EXIT_FAILURE;
    }

    std::cout << "PASS: FU1 board view, camera framing, materials, and resize invariants verified.\n";
    return EXIT_SUCCESS;
}
