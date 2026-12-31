#pragma once

#include "CityRoute.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>

namespace CityGames
{
    struct FRect2D
    {
        double X = 0.0;
        double Y = 0.0;
        double Width = 0.0;
        double Height = 0.0;
    };

    struct FScreenResolution
    {
        int Width = 1920;
        int Height = 1080;
    };

    struct FHudLayoutZones
    {
        FRect2D BoardOuter;
        FRect2D BoardCenterSafe;
        FRect2D ActiveTurnPanel;
        FRect2D DiceActionPanel;
        FRect2D PlayerListPanel;
        FRect2D ModalDialogZone;
    };

    struct FDicePresentation
    {
        int Die1Face = 1;
        int Die2Face = 1;
        int Total = 2;
        bool bValid = false;
    };

    struct FMoveAnimationTrack
    {
        std::vector<int> StepTiles;
        double StepDurationSec = 0.18;
        double TotalDurationSec = 0.0;
    };

    [[nodiscard]] inline bool RectsOverlap(const FRect2D& A, const FRect2D& B)
    {
        if (A.Width <= 0.0 || A.Height <= 0.0 || B.Width <= 0.0 || B.Height <= 0.0)
        {
            return false;
        }

        return A.X < (B.X + B.Width) &&
               (A.X + A.Width) > B.X &&
               A.Y < (B.Y + B.Height) &&
               (A.Y + A.Height) > B.Y;
    }

    [[nodiscard]] inline bool RectInsideScreen(const FRect2D& R, const FScreenResolution& Res)
    {
        if (Res.Width <= 0 || Res.Height <= 0 || R.Width <= 0.0 || R.Height <= 0.0)
        {
            return false;
        }

        return R.X >= 0.0 &&
               R.Y >= 0.0 &&
               (R.X + R.Width) <= static_cast<double>(Res.Width) &&
               (R.Y + R.Height) <= static_cast<double>(Res.Height);
    }

    [[nodiscard]] inline bool RectInsideRect(const FRect2D& Inner, const FRect2D& Outer)
    {
        if (Inner.Width <= 0.0 || Inner.Height <= 0.0 || Outer.Width <= 0.0 || Outer.Height <= 0.0)
        {
            return false;
        }

        return Inner.X >= Outer.X &&
               Inner.Y >= Outer.Y &&
               (Inner.X + Inner.Width) <= (Outer.X + Outer.Width) &&
               (Inner.Y + Inner.Height) <= (Outer.Y + Outer.Height);
    }

    [[nodiscard]] inline FHudLayoutZones ComputeHudLayout(const FScreenResolution& Res)
    {
        if (Res.Width <= 0 || Res.Height <= 0)
        {
            return FHudLayoutZones{};
        }

        const double W = static_cast<double>(Res.Width);
        const double H = static_cast<double>(Res.Height);

        const double VerticalMargin = 0.05 * H;
        const double BoardSize = 0.90 * H;
        const double BoardX = (W - BoardSize) * 0.5;
        const double BoardY = VerticalMargin;

        const double CenterRatio = static_cast<double>(GridWidth - 2) / static_cast<double>(GridWidth);
        const double CenterSize = BoardSize * CenterRatio;
        const double CenterInset = (BoardSize - CenterSize) * 0.5;

        const double SideWidth = BoardX;
        const double SidePadOuter = SideWidth * 0.08;
        const double SideGapBoard = SideWidth * 0.08;
        const double SidePanelWidth = SideWidth - SidePadOuter - SideGapBoard;
        if (SidePanelWidth <= 0.0)
        {
            const double PadX = 0.04 * W;
            const double PadY = 0.02 * H;
            const double GapX = 0.02 * W;
            const double GapY = 0.02 * H;
            const double UsableW = W - 2.0 * PadX;
            const double TopBandH = 0.18 * H;
            const double BottomBandH = 0.18 * H;
            const double TopPanelW = (UsableW - GapX) * 0.5;
            const double AvailBoardH = H - 2.0 * PadY - TopBandH - BottomBandH - 2.0 * GapY;
            const double CompactBoardSize = (std::min)(UsableW, AvailBoardH);
            const double CompactBoardX = (W - CompactBoardSize) * 0.5;
            const double MiddleTopY = PadY + TopBandH + GapY;
            const double CompactBoardY = MiddleTopY + (AvailBoardH - CompactBoardSize) * 0.5;
            const double CompactCenterSize = CompactBoardSize * CenterRatio;
            const double CompactCenterInset = (CompactBoardSize - CompactCenterSize) * 0.5;
            const double CompactModalW = CompactCenterSize * 0.80;
            const double CompactModalH = CompactCenterSize * 0.62;

            FHudLayoutZones Zones;
            Zones.BoardOuter = {CompactBoardX, CompactBoardY, CompactBoardSize, CompactBoardSize};
            Zones.BoardCenterSafe = {CompactBoardX + CompactCenterInset, CompactBoardY + CompactCenterInset, CompactCenterSize, CompactCenterSize};
            Zones.ActiveTurnPanel = {PadX, PadY, TopPanelW, TopBandH};
            Zones.DiceActionPanel = {PadX + TopPanelW + GapX, PadY, TopPanelW, TopBandH};
            Zones.PlayerListPanel = {PadX, MiddleTopY + AvailBoardH + GapY, UsableW, BottomBandH};
            Zones.ModalDialogZone = {
                CompactBoardX + CompactCenterInset + (CompactCenterSize - CompactModalW) * 0.5,
                CompactBoardY + CompactCenterInset + (CompactCenterSize - CompactModalH) * 0.5,
                CompactModalW,
                CompactModalH};
            return Zones;
        }

        const double PanelGapY = BoardSize * 0.04;
        const double ActiveTurnHeight = BoardSize * 0.48;
        const double DiceActionHeight = BoardSize - ActiveTurnHeight - PanelGapY;

        const double ModalWidth = CenterSize * 0.80;
        const double ModalHeight = CenterSize * 0.62;
        const double ModalX = BoardX + CenterInset + (CenterSize - ModalWidth) * 0.5;
        const double ModalY = BoardY + CenterInset + (CenterSize - ModalHeight) * 0.5;

        FHudLayoutZones Zones;
        Zones.BoardOuter = {BoardX, BoardY, BoardSize, BoardSize};
        Zones.BoardCenterSafe = {BoardX + CenterInset, BoardY + CenterInset, CenterSize, CenterSize};
        Zones.ActiveTurnPanel = {SidePadOuter, BoardY, SidePanelWidth, ActiveTurnHeight};
        Zones.DiceActionPanel = {SidePadOuter, BoardY + ActiveTurnHeight + PanelGapY, SidePanelWidth, DiceActionHeight};
        Zones.PlayerListPanel = {BoardX + BoardSize + SideGapBoard, BoardY, SidePanelWidth, BoardSize};
        Zones.ModalDialogZone = {ModalX, ModalY, ModalWidth, ModalHeight};
        return Zones;
    }

    [[nodiscard]] inline bool VerifyHudLayoutNonOverlapping(
        const FHudLayoutZones& Zones,
        const FScreenResolution& Res)
    {
        if (!RectInsideScreen(Zones.BoardOuter, Res) ||
            !RectInsideScreen(Zones.BoardCenterSafe, Res) ||
            !RectInsideScreen(Zones.ActiveTurnPanel, Res) ||
            !RectInsideScreen(Zones.DiceActionPanel, Res) ||
            !RectInsideScreen(Zones.PlayerListPanel, Res) ||
            !RectInsideScreen(Zones.ModalDialogZone, Res))
        {
            return false;
        }

        if (!RectInsideRect(Zones.BoardCenterSafe, Zones.BoardOuter) ||
            !RectInsideRect(Zones.ModalDialogZone, Zones.BoardCenterSafe))
        {
            return false;
        }

        if (RectsOverlap(Zones.ActiveTurnPanel, Zones.DiceActionPanel) ||
            RectsOverlap(Zones.ActiveTurnPanel, Zones.PlayerListPanel) ||
            RectsOverlap(Zones.DiceActionPanel, Zones.PlayerListPanel) ||
            RectsOverlap(Zones.ActiveTurnPanel, Zones.BoardOuter) ||
            RectsOverlap(Zones.DiceActionPanel, Zones.BoardOuter) ||
            RectsOverlap(Zones.PlayerListPanel, Zones.BoardOuter))
        {
            return false;
        }

        return true;
    }

    [[nodiscard]] inline FDicePresentation BuildDicePresentation(int ServerDie1, int ServerDie2)
    {
        if (ServerDie1 < 1 || ServerDie1 > 6 || ServerDie2 < 1 || ServerDie2 > 6)
        {
            return FDicePresentation{0, 0, 0, false};
        }

        return FDicePresentation{ServerDie1, ServerDie2, ServerDie1 + ServerDie2, true};
    }

    [[nodiscard]] inline FMoveAnimationTrack BuildPawnMoveAnimation(
        int FromTileIndex,
        int TargetTileIndex,
        double StepDurationSec = 0.18)
    {
        FMoveAnimationTrack Track;
        if (FromTileIndex < 0 || FromTileIndex >= TileCount ||
            TargetTileIndex < 0 || TargetTileIndex >= TileCount ||
            FromTileIndex == TargetTileIndex ||
            !std::isfinite(StepDurationSec) || StepDurationSec <= 0.0)
        {
            return Track;
        }

        const int Steps = (TargetTileIndex - FromTileIndex + TileCount) % TileCount;
        Track.StepTiles.reserve(static_cast<std::size_t>(Steps));
        for (int Step = 1; Step <= Steps; ++Step)
        {
            Track.StepTiles.push_back((FromTileIndex + Step) % TileCount);
        }

        const double TotalDurationSec = static_cast<double>(Steps) * StepDurationSec;
        if (!std::isfinite(TotalDurationSec))
        {
            return FMoveAnimationTrack{};
        }

        Track.StepDurationSec = StepDurationSec;
        Track.TotalDurationSec = TotalDurationSec;
        return Track;
    }

    [[nodiscard]] inline std::optional<int> SampleAnimatedTile(
        const FMoveAnimationTrack& Track,
        double ElapsedSec)
    {
        if (Track.StepTiles.empty() ||
            !std::isfinite(Track.StepDurationSec) || Track.StepDurationSec <= 0.0 ||
            !std::isfinite(Track.TotalDurationSec) || Track.TotalDurationSec < 0.0 ||
            !std::isfinite(ElapsedSec))
        {
            return std::nullopt;
        }

        if (ElapsedSec <= 0.0)
        {
            return Track.StepTiles.front();
        }

        if (ElapsedSec >= Track.TotalDurationSec)
        {
            return Track.StepTiles.back();
        }

        std::size_t StepIndex = static_cast<std::size_t>(ElapsedSec / Track.StepDurationSec);
        if (StepIndex >= Track.StepTiles.size())
        {
            StepIndex = Track.StepTiles.size() - 1;
        }

        return Track.StepTiles[StepIndex];
    }
}
