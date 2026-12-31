#pragma once

#include "CityBoardView.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string_view>
#include <vector>

namespace CityGames
{
    inline constexpr int MinPawnPlayers = 2;
    inline constexpr int MaxPawnPlayers = 5;

    // Network IDs keep increasing after lobby departures. Reserve the original
    // profiles first, then give replacement players the unused slots in ID order.
    using FPawnProfileOwners = std::array<int, MaxPawnPlayers>;

    [[nodiscard]] inline std::optional<FPawnProfileOwners> AssignPawnProfiles(std::vector<int> Ids)
    {
        if (Ids.size() > MaxPawnPlayers)
        {
            return std::nullopt;
        }
        std::sort(Ids.begin(), Ids.end());
        FPawnProfileOwners Owners;
        Owners.fill(-1);
        int Previous = -1;
        for (const int Id : Ids)
        {
            if (Id < 0 || Id == Previous)
            {
                return std::nullopt;
            }
            Previous = Id;
            if (Id < MaxPawnPlayers)
            {
                Owners[static_cast<std::size_t>(Id)] = Id;
            }
            else
            {
                // At most five distinct IDs, so there is always a free slot.
                *std::find(Owners.begin(), Owners.end(), -1) = Id;
            }
        }
        return Owners;
    }

    enum class EPawnShape
    {
        Cylinder,
        Cube,
        Cone,
        Diamond,
        Star
    };

    struct FPawnVisualProfile
    {
        int PlayerId = 0;
        FColorRgb Color{};
        EPawnShape Shape = EPawnShape::Cylinder;
        std::string_view ShortTag{};
    };

    struct FPawnPlacement
    {
        int PlayerId = 0;
        int TileIndex = 0;
        FVec3 WorldPosition{};
        double BaseZ = 0.0;
        bool bAboveTileSurface = false;
        bool bInsideTileBounds = false;
    };

    [[nodiscard]] constexpr std::optional<FPawnVisualProfile> GetPawnVisualProfile(int PlayerId)
    {
        switch (PlayerId)
        {
        case 0:
            return FPawnVisualProfile{0, FColorRgb{0.85f, 0.18f, 0.18f}, EPawnShape::Cylinder, "P1"};
        case 1:
            return FPawnVisualProfile{1, FColorRgb{0.16f, 0.42f, 0.88f}, EPawnShape::Cube, "P2"};
        case 2:
            return FPawnVisualProfile{2, FColorRgb{0.16f, 0.70f, 0.32f}, EPawnShape::Cone, "P3"};
        case 3:
            return FPawnVisualProfile{3, FColorRgb{0.95f, 0.68f, 0.12f}, EPawnShape::Diamond, "P4"};
        case 4:
            return FPawnVisualProfile{4, FColorRgb{0.60f, 0.25f, 0.82f}, EPawnShape::Star, "P5"};
        default:
            return std::nullopt;
        }
    }

    [[nodiscard]] inline FVec3 ComputeMultiPawnOffset(
        int SlotInTile,
        int TotalOnTile,
        double TileSize,
        double PawnRadius)
    {
        if (TotalOnTile <= 0 || SlotInTile < 0 || SlotInTile >= TotalOnTile ||
            !(TileSize > 0.0) || !std::isfinite(TileSize) ||
            !(PawnRadius >= 0.0) || !std::isfinite(PawnRadius))
        {
            return FVec3{0.0, 0.0, 0.0};
        }

        const double MaxOffset = 0.45 * TileSize - PawnRadius;
        const double SafeMaxOffset = (MaxOffset > 0.0) ? MaxOffset : 0.0;
        const double TargetOffset = 0.28 * TileSize;
        const double D = (TargetOffset < SafeMaxOffset) ? TargetOffset : SafeMaxOffset;

        switch (TotalOnTile)
        {
        case 1:
            return FVec3{0.0, 0.0, 0.0};
        case 2:
            return (SlotInTile == 0) ? FVec3{-D, 0.0, 0.0} : FVec3{D, 0.0, 0.0};
        case 3:
        case 4:
            switch (SlotInTile)
            {
            case 0:
                return FVec3{-D, -D, 0.0};
            case 1:
                return FVec3{ D, -D, 0.0};
            case 2:
                return FVec3{-D,  D, 0.0};
            default:
                return FVec3{ D,  D, 0.0};
            }
        case 5:
            switch (SlotInTile)
            {
            case 0:
                return FVec3{-D, -D, 0.0};
            case 1:
                return FVec3{ D, -D, 0.0};
            case 2:
                return FVec3{-D,  D, 0.0};
            case 3:
                return FVec3{ D,  D, 0.0};
            default:
                return FVec3{0.0, 0.0, 0.0};
            }
        default:
            return FVec3{0.0, 0.0, 0.0};
        }
    }

    [[nodiscard]] inline std::optional<FPawnPlacement> ComputePawnPlacement(
        int PlayerId,
        int TileIndex,
        int SlotInTile,
        int TotalOnTile,
        double PawnHeight = 80.0,
        double PawnRadius = 25.0,
        const FBoardLayoutConfig& Config = {})
    {
        if (!GetPawnVisualProfile(PlayerId))
        {
            return std::nullopt;
        }
        if (TotalOnTile <= 0 || TotalOnTile > MaxPawnPlayers ||
            SlotInTile < 0 || SlotInTile >= TotalOnTile)
        {
            return std::nullopt;
        }
        if (!(PawnHeight > 0.0) || !std::isfinite(PawnHeight) ||
            !(PawnRadius > 0.0) || !std::isfinite(PawnRadius) ||
            !(Config.TileSize > 0.0) || !std::isfinite(Config.TileSize) ||
            !std::isfinite(Config.TileHeight) ||
            PawnRadius >= 0.5 * Config.TileSize)
        {
            return std::nullopt;
        }

        const auto Center = TileIndexToWorldCenter(TileIndex, Config);
        if (!Center)
        {
            return std::nullopt;
        }

        const FVec3 Offset = ComputeMultiPawnOffset(SlotInTile, TotalOnTile, Config.TileSize, PawnRadius);
        if (TotalOnTile > 1)
        {
            const double MinSpacing = 2.0 * PawnRadius;
            for (int OtherSlot = 0; OtherSlot < TotalOnTile; ++OtherSlot)
            {
                if (OtherSlot == SlotInTile)
                {
                    continue;
                }
                const FVec3 OtherOffset =
                    ComputeMultiPawnOffset(OtherSlot, TotalOnTile, Config.TileSize, PawnRadius);
                const double Dx = Offset.X - OtherOffset.X;
                const double Dy = Offset.Y - OtherOffset.Y;
                const double MinDistSq = MinSpacing * MinSpacing;
                const double RelEps = MinDistSq * 1e-9;
                if ((Dx * Dx + Dy * Dy) + RelEps < MinDistSq)
                {
                    return std::nullopt;
                }
            }
        }
        const FVec3 WorldPosition{
            Center->X + Offset.X,
            Center->Y + Offset.Y,
            Config.TileHeight + PawnHeight * 0.5
        };
        const double BaseZ = Config.TileHeight;
        if (!std::isfinite(WorldPosition.X) ||
            !std::isfinite(WorldPosition.Y) ||
            !std::isfinite(WorldPosition.Z) ||
            !std::isfinite(BaseZ))
        {
            return std::nullopt;
        }
        const double HalfTile = 0.5 * Config.TileSize;
        const bool bAboveSurface = (BaseZ >= Config.TileHeight) && (WorldPosition.Z > Config.TileHeight);
        const bool bInsideBounds =
            (std::abs(Offset.X) + PawnRadius <= HalfTile) &&
            (std::abs(Offset.Y) + PawnRadius <= HalfTile);

        return FPawnPlacement{
            PlayerId,
            TileIndex,
            WorldPosition,
            BaseZ,
            bAboveSurface,
            bInsideBounds
        };
    }
}
