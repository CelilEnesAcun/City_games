#pragma once

#include "CityRoute.h"

#include <cmath>
#include <limits>
#include <optional>
#include <vector>

namespace CityGames
{
    struct FVec3
    {
        double X = 0.0;
        double Y = 0.0;
        double Z = 0.0;
    };

    struct FColorRgb
    {
        float R = 0.0f;
        float G = 0.0f;
        float B = 0.0f;
    };

    enum class EBoardSurfaceMaterial
    {
        Base,
        NormalTile,
        CornerTile,
        StartCorner
    };

    struct FBoardLayoutConfig
    {
        double TileSize = 200.0;
        double TileHeight = 20.0;
        double BaseThickness = 10.0;
        double CameraPitchDeg = 70.0;
        double VerticalFovDeg = 50.0;
        double SafeMarginRatio = 0.05;
        double AspectRatio = 16.0 / 9.0;
    };

    struct FTileVisualTransform
    {
        int TileIndex = 0;
        FGridPosition Grid{0, 0};
        FVec3 WorldCenter{};
        double TopSurfaceZ = 0.0;
        EBoardSurfaceMaterial Material = EBoardSurfaceMaterial::NormalTile;
        bool bIsCorner = false;
    };

    struct FCameraFrameSetup
    {
        FVec3 Location{};
        FVec3 LookAtTarget{};
        double PitchDeg = 0.0;
        double VerticalFovDeg = 0.0;
        bool bAllFortyTilesVisible = false;
        bool bAllFourCornersVisible = false;
    };

    struct FLightingPreset
    {
        double KeyLightPitchDeg = 0.0;
        double KeyLightYawDeg = 0.0;
        double KeyIntensity = 0.0;
        double FillIntensity = 0.0;
        bool bSoftShadows = false;
    };

    [[nodiscard]] constexpr bool IsCornerTileIndex(int TileIndex)
    {
        return TileIndex >= 0 && TileIndex < TileCount && (TileIndex % EdgeLength) == 0;
    }

    [[nodiscard]] inline bool IsValidBoardTileSize(double TileSize)
    {
        return (TileSize > 0.0) &&
               std::isfinite(TileSize) &&
               (TileSize <= ((std::numeric_limits<double>::max)() / 5.5));
    }

    [[nodiscard]] inline bool IsValidBoardTileHeight(double TileHeight)
    {
        return (TileHeight > 0.0) && std::isfinite(TileHeight);
    }

    [[nodiscard]] inline std::optional<FVec3> TileIndexToWorldCenter(
        int TileIndex,
        const FBoardLayoutConfig& Config = {})
    {
        if (!IsValidBoardTileSize(Config.TileSize) ||
            !IsValidBoardTileHeight(Config.TileHeight))
        {
            return std::nullopt;
        }

        const auto Grid = GetTilePosition(TileIndex);
        if (!Grid)
        {
            return std::nullopt;
        }

        const double WorldX = (static_cast<double>(Grid->X) - 5.0) * Config.TileSize;
        const double WorldY = (static_cast<double>(Grid->Y) - 5.0) * Config.TileSize;
        if (!std::isfinite(WorldX) || !std::isfinite(WorldY))
        {
            return std::nullopt;
        }

        return FVec3{WorldX, WorldY, Config.TileHeight};
    }

    [[nodiscard]] inline std::vector<FTileVisualTransform> BuildBoardVisualLayout(
        const FBoardLayoutConfig& Config = {})
    {
        if (!IsValidBoardTileSize(Config.TileSize) ||
            !IsValidBoardTileHeight(Config.TileHeight))
        {
            return {};
        }

        std::vector<FTileVisualTransform> Layout;
        Layout.reserve(static_cast<std::size_t>(TileCount));

        for (int Index = 0; Index < TileCount; ++Index)
        {
            const auto Grid = GetTilePosition(Index);
            const auto Center = TileIndexToWorldCenter(Index, Config);
            if (!Grid || !Center)
            {
                return {};
            }

            const bool bCorner = IsCornerTileIndex(Index);
            EBoardSurfaceMaterial Material = EBoardSurfaceMaterial::NormalTile;
            if (Index == 0)
            {
                Material = EBoardSurfaceMaterial::StartCorner;
            }
            else if (bCorner)
            {
                Material = EBoardSurfaceMaterial::CornerTile;
            }

            Layout.push_back(FTileVisualTransform{
                Index,
                *Grid,
                *Center,
                Config.TileHeight,
                Material,
                bCorner
            });
        }

        return Layout;
    }

    [[nodiscard]] inline FCameraFrameSetup ComputeTopDownCameraFrame(
        const FBoardLayoutConfig& Config = {})
    {
        FCameraFrameSetup Result{};
        if (!IsValidBoardTileSize(Config.TileSize) ||
            !IsValidBoardTileHeight(Config.TileHeight) ||
            !(Config.CameraPitchDeg > 0.0 && Config.CameraPitchDeg <= 90.0) ||
            !(Config.VerticalFovDeg > 0.0 && Config.VerticalFovDeg < 180.0) ||
            !(Config.AspectRatio > 0.0) || !std::isfinite(Config.AspectRatio) ||
            !(Config.SafeMarginRatio >= 0.0 && Config.SafeMarginRatio < 1.0))
        {
            return Result;
        }

        Result.LookAtTarget = FVec3{0.0, 0.0, Config.TileHeight};
        Result.PitchDeg = Config.CameraPitchDeg;
        Result.VerticalFovDeg = Config.VerticalFovDeg;

        constexpr double Pi = 3.14159265358979323846;
        const double PitchRad = Config.CameraPitchDeg * (Pi / 180.0);
        const double CosPitch = std::cos(PitchRad);
        const double SinPitch = std::sin(PitchRad);

        const double HalfVFovRad = Config.VerticalFovDeg * 0.5 * (Pi / 180.0);
        const double TanHalfVFov = std::tan(HalfVFovRad);
        const double TanHalfHFov = TanHalfVFov * Config.AspectRatio;
        const double MaxNdc = 1.0 - Config.SafeMarginRatio;

        const double HalfBoardExtent = 5.5 * Config.TileSize;
        const double HorizontalBound = HalfBoardExtent * CosPitch +
            HalfBoardExtent / (MaxNdc * TanHalfHFov);
        const double VerticalBound = HalfBoardExtent * CosPitch +
            (HalfBoardExtent * SinPitch) / (MaxNdc * TanHalfVFov);
        const double RawDistance = (HorizontalBound > VerticalBound) ? HorizontalBound : VerticalBound;
        const double Distance = RawDistance * 1.01;

        // Camera positioned on +Y looking toward -Y and -Z so grid X=0 is left and grid Y=0 is top.
        const FVec3 Forward{0.0, -CosPitch, -SinPitch};
        const FVec3 Right{1.0, 0.0, 0.0};
        const FVec3 Up{0.0, -SinPitch, CosPitch};

        const FVec3 Location{
            Result.LookAtTarget.X - Forward.X * Distance,
            Result.LookAtTarget.Y - Forward.Y * Distance,
            Result.LookAtTarget.Z - Forward.Z * Distance
        };
        if (!std::isfinite(Distance) ||
            !std::isfinite(Location.X) ||
            !std::isfinite(Location.Y) ||
            !std::isfinite(Location.Z))
        {
            return FCameraFrameSetup{};
        }
        Result.Location = Location;

        auto IsPointVisibleInSafeNdc = [&](const FVec3& Point) -> bool
        {
            const FVec3 Rel{
                Point.X - Result.Location.X,
                Point.Y - Result.Location.Y,
                Point.Z - Result.Location.Z
            };
            const double Depth = Rel.X * Forward.X + Rel.Y * Forward.Y + Rel.Z * Forward.Z;
            if (!(Depth > 0.0))
            {
                return false;
            }
            const double CamX = Rel.X * Right.X + Rel.Y * Right.Y + Rel.Z * Right.Z;
            const double CamY = Rel.X * Up.X + Rel.Y * Up.Y + Rel.Z * Up.Z;
            const double NdcX = CamX / (Depth * TanHalfHFov);
            const double NdcY = CamY / (Depth * TanHalfVFov);
            return std::abs(NdcX) <= MaxNdc && std::abs(NdcY) <= MaxNdc;
        };

        const FVec3 BoardCorners[4] = {
            {-HalfBoardExtent, -HalfBoardExtent, Config.TileHeight},
            { HalfBoardExtent, -HalfBoardExtent, Config.TileHeight},
            { HalfBoardExtent,  HalfBoardExtent, Config.TileHeight},
            {-HalfBoardExtent,  HalfBoardExtent, Config.TileHeight}
        };

        bool bAllCornersVisible = true;
        for (const auto& Corner : BoardCorners)
        {
            if (!IsPointVisibleInSafeNdc(Corner))
            {
                bAllCornersVisible = false;
                break;
            }
        }

        const double HalfTile = 0.5 * Config.TileSize;
        bool bAllTilesVisible = true;
        for (int Index = 0; Index < TileCount; ++Index)
        {
            const auto Center = TileIndexToWorldCenter(Index, Config);
            if (!Center || !IsPointVisibleInSafeNdc(*Center))
            {
                bAllTilesVisible = false;
                break;
            }
            const FVec3 TileCorners[4] = {
                {Center->X - HalfTile, Center->Y - HalfTile, Config.TileHeight},
                {Center->X + HalfTile, Center->Y - HalfTile, Config.TileHeight},
                {Center->X + HalfTile, Center->Y + HalfTile, Config.TileHeight},
                {Center->X - HalfTile, Center->Y + HalfTile, Config.TileHeight}
            };
            for (const auto& TileCorner : TileCorners)
            {
                if (!IsPointVisibleInSafeNdc(TileCorner))
                {
                    bAllTilesVisible = false;
                    break;
                }
            }
            if (!bAllTilesVisible)
            {
                break;
            }
        }

        Result.bAllFourCornersVisible = bAllCornersVisible;
        Result.bAllFortyTilesVisible = bAllTilesVisible;
        return Result;
    }

    [[nodiscard]] constexpr FColorRgb GetMaterialColor(EBoardSurfaceMaterial Material)
    {
        switch (Material)
        {
        case EBoardSurfaceMaterial::Base:
            return FColorRgb{0.16f, 0.19f, 0.23f};
        case EBoardSurfaceMaterial::NormalTile:
            return FColorRgb{0.88f, 0.86f, 0.80f};
        case EBoardSurfaceMaterial::CornerTile:
            return FColorRgb{0.82f, 0.66f, 0.30f};
        case EBoardSurfaceMaterial::StartCorner:
            return FColorRgb{0.18f, 0.62f, 0.36f};
        }
        return FColorRgb{};
    }

    [[nodiscard]] constexpr FLightingPreset GetDefaultBoardLighting()
    {
        return FLightingPreset{
            55.0,
            -35.0,
            2.8,
            0.7,
            true
        };
    }
}
