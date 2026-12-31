#include "../Shared/CityUiLayoutAnim.h"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>

using namespace CityGames;

int main()
{
    // Edge contact is not overlap
    const FRect2D Left{0.0, 0.0, 100.0, 100.0};
    const FRect2D Right{100.0, 0.0, 100.0, 100.0};
    assert(!RectsOverlap(Left, Right));

    // Layout checks for 1280x720 and 1920x1080
    const FScreenResolution Res720{1280, 720};
    const FHudLayoutZones Layout720 = ComputeHudLayout(Res720);
    assert(VerifyHudLayoutNonOverlapping(Layout720, Res720));
    assert(std::fabs(Layout720.BoardOuter.Height - 0.90 * 720.0) < 1e-6);
    assert(std::fabs(Layout720.BoardOuter.Width - Layout720.BoardOuter.Height) < 1e-6);
    assert(std::fabs(Layout720.BoardCenterSafe.Width - Layout720.BoardOuter.Width * (9.0 / 11.0)) < 1e-6);

    const FScreenResolution Res1080{1920, 1080};
    const FHudLayoutZones Layout1080 = ComputeHudLayout(Res1080);
    assert(VerifyHudLayoutNonOverlapping(Layout1080, Res1080));
    assert(std::fabs(Layout1080.BoardOuter.Height - 0.90 * 1080.0) < 1e-6);
    assert(std::fabs(Layout1080.BoardOuter.Width - Layout1080.BoardOuter.Height) < 1e-6);
    assert(std::fabs(Layout1080.BoardCenterSafe.Width - Layout1080.BoardOuter.Width * (9.0 / 11.0)) < 1e-6);

    // Portrait & narrow resolutions (W <= 0.90 * H) use compact non-overlapping fallback (Issue #27)
    auto AssertNonNegativeZones = [](const FHudLayoutZones& Zones) {
        assert(Zones.BoardOuter.Width >= 0.0 && Zones.BoardOuter.Height >= 0.0);
        assert(Zones.BoardCenterSafe.Width >= 0.0 && Zones.BoardCenterSafe.Height >= 0.0);
        assert(Zones.ActiveTurnPanel.Width >= 0.0 && Zones.ActiveTurnPanel.Height >= 0.0);
        assert(Zones.DiceActionPanel.Width >= 0.0 && Zones.DiceActionPanel.Height >= 0.0);
        assert(Zones.PlayerListPanel.Width >= 0.0 && Zones.PlayerListPanel.Height >= 0.0);
        assert(Zones.ModalDialogZone.Width >= 0.0 && Zones.ModalDialogZone.Height >= 0.0);
    };

    const FScreenResolution ResPortrait{720, 1280};
    const FHudLayoutZones LayoutPortrait = ComputeHudLayout(ResPortrait);
    AssertNonNegativeZones(LayoutPortrait);
    assert(VerifyHudLayoutNonOverlapping(LayoutPortrait, ResPortrait));
    assert(LayoutPortrait.BoardOuter.Width > 0.0 && LayoutPortrait.ActiveTurnPanel.Width > 0.0);

    const FScreenResolution ResNarrow{800, 900};
    const FHudLayoutZones LayoutNarrow = ComputeHudLayout(ResNarrow);
    AssertNonNegativeZones(LayoutNarrow);
    assert(VerifyHudLayoutNonOverlapping(LayoutNarrow, ResNarrow));
    assert(LayoutNarrow.BoardOuter.Width > 0.0 && LayoutNarrow.PlayerListPanel.Width > 0.0);

    const FScreenResolution ResZero{0, 0};
    const FHudLayoutZones LayoutZero = ComputeHudLayout(ResZero);
    AssertNonNegativeZones(LayoutZero);
    assert(!VerifyHudLayoutNonOverlapping(LayoutZero, ResZero));

    const FScreenResolution ResNegative{-100, 720};
    const FHudLayoutZones LayoutNegative = ComputeHudLayout(ResNegative);
    AssertNonNegativeZones(LayoutNegative);
    assert(!VerifyHudLayoutNonOverlapping(LayoutNegative, ResNegative));

    // Dice presentation validation
    const FDicePresentation ValidDice = BuildDicePresentation(3, 5);
    assert(ValidDice.bValid);
    assert(ValidDice.Die1Face == 3);
    assert(ValidDice.Die2Face == 5);
    assert(ValidDice.Total == 8);

    assert(!BuildDicePresentation(0, 5).bValid);
    assert(!BuildDicePresentation(3, 7).bValid);
    assert(!BuildDicePresentation(0, 0).bValid);
    assert(!BuildDicePresentation(7, 7).bValid);

    // Wrap-around pawn movement animation: 39 -> 0 -> 1
    const FMoveAnimationTrack WrapTrack = BuildPawnMoveAnimation(39, 1, 0.18);
    assert(WrapTrack.StepTiles.size() == 2);
    assert(WrapTrack.StepTiles[0] == 0);
    assert(WrapTrack.StepTiles[1] == 1);
    assert(std::fabs(WrapTrack.TotalDurationSec - 0.36) < 1e-9);

    assert(SampleAnimatedTile(WrapTrack, -0.05) == 0);
    assert(SampleAnimatedTile(WrapTrack, 0.0) == 0);
    assert(SampleAnimatedTile(WrapTrack, 0.10) == 0);
    assert(SampleAnimatedTile(WrapTrack, 0.20) == 1);
    assert(SampleAnimatedTile(WrapTrack, 0.36) == 1);
    assert(SampleAnimatedTile(WrapTrack, 1.0) == 1);

    // Invalid tracks & NaN/Inf guards
    const FMoveAnimationTrack SameTile = BuildPawnMoveAnimation(5, 5);
    assert(SameTile.StepTiles.empty());
    assert(!SampleAnimatedTile(SameTile, 0.1).has_value());
    assert(BuildPawnMoveAnimation(-1, 2).StepTiles.empty());
    assert(BuildPawnMoveAnimation(2, 40).StepTiles.empty());
    assert(BuildPawnMoveAnimation(2, 5, 0.0).StepTiles.empty());
    assert(BuildPawnMoveAnimation(0, 5, 1e308).StepTiles.empty());
    assert(!SampleAnimatedTile(WrapTrack, std::numeric_limits<double>::quiet_NaN()).has_value());
    assert(!SampleAnimatedTile(WrapTrack, std::numeric_limits<double>::infinity()).has_value());
    const FMoveAnimationTrack NanTrack{{0, 1, 2}, std::numeric_limits<double>::quiet_NaN(), 0.54};
    assert(!SampleAnimatedTile(NanTrack, 0.1).has_value());

    std::cout << "PASS: FU6 1280x720 & 1920x1080 layout non-overlap, dice faces, and animations verified.\n";
    return 0;
}
