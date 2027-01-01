#include "../Shared/CityAnimationEffects.h"

#include <cmath>
#include <cstdlib>
#include <iostream>

namespace
{
    int Fail(const char* Msg)
    {
        std::cerr << "FAIL: " << Msg << '\n';
        return EXIT_FAILURE;
    }

    bool ApproxEq(double A, double B, double Eps = 1e-3)
    {
        return std::fabs(A - B) <= Eps;
    }
}

int main()
{
    // 1. Dice 3-bounce drop curve
    const auto DStart = CityGames::EvaluateDiceDropBounce(0.0f, 300.0f, 0.0f);
    if (!ApproxEq(DStart.HeightZ, 300.0) || DStart.BounceCount != 0 || DStart.bSettled || DStart.ShadowScale >= 0.7f)
    {
        return Fail("Dice start sample mismatch");
    }

    const auto DImpact1 = CityGames::EvaluateDiceDropBounce(0.38f, 300.0f, 0.0f);
    if (DImpact1.BounceCount != 1 || DImpact1.ImpactPulse < 0.9f || !ApproxEq(DImpact1.HeightZ, 0.0, 1e-1))
    {
        return Fail("Dice first bounce impact mismatch");
    }

    const auto DPeak1 = CityGames::EvaluateDiceDropBounce(0.53f, 300.0f, 0.0f);
    const auto DPeak2 = CityGames::EvaluateDiceDropBounce(0.78f, 300.0f, 0.0f);
    const auto DPeak3 = CityGames::EvaluateDiceDropBounce(0.94f, 300.0f, 0.0f);
    if (!(DPeak1.HeightZ > DPeak2.HeightZ && DPeak2.HeightZ > DPeak3.HeightZ && DPeak3.HeightZ > 0.0f))
    {
        return Fail("Dice bounce heights must strictly decay");
    }
    if (DPeak1.BounceCount != 1 || DPeak2.BounceCount != 2 || DPeak3.BounceCount != 3)
    {
        return Fail("Dice bounce counts mismatch");
    }

    const auto DPhase = CityGames::EvaluateDiceDropBounce(0.05f, 300.0f, 0.08f);
    if (!ApproxEq(DPhase.HeightZ, 300.0) || DPhase.BounceCount != 0)
    {
        return Fail("Dice phase offset should hold at drop height");
    }

    const auto DEnd = CityGames::EvaluateDiceDropBounce(1.0f, 300.0f, 0.06f);
    if (!DEnd.bSettled || !ApproxEq(DEnd.HeightZ, 0.0) || !ApproxEq(DEnd.LateralProgress, 1.0) ||
        !ApproxEq(DEnd.SpinProgress, 1.0) || !ApproxEq(DEnd.ShadowScale, 1.0) || !ApproxEq(DEnd.ImpactPulse, 0.0))
    {
        return Fail("Dice settled sample mismatch");
    }

    // 2. Pawn heading yaw along all 4 board edges
    const double Y01 = CityGames::ComputePawnEdgeFacingYawDeg(0, 1);
    const double Y1011 = CityGames::ComputePawnEdgeFacingYawDeg(10, 11);
    const double Y2021 = CityGames::ComputePawnEdgeFacingYawDeg(20, 21);
    const double Y3031 = CityGames::ComputePawnEdgeFacingYawDeg(30, 31);
    // Edges must be mutually perpendicular (4 distinct cardinal directions)
    if (ApproxEq(Y01, Y1011, 1.0) || ApproxEq(Y1011, Y2021, 1.0) || ApproxEq(Y2021, Y3031, 1.0))
    {
        return Fail("Board edges must yield distinct yaw headings");
    }
    // Same-tile fallback uses next tile
    if (!ApproxEq(CityGames::ComputePawnEdgeFacingYawDeg(5, 5), CityGames::ComputePawnEdgeFacingYawDeg(5, 6), 1e-3))
    {
        return Fail("Same-tile heading fallback mismatch");
    }

    // 3. Building Construct / Upgrade / Demolish curves
    const auto C0 = CityGames::EvaluateBuildingActionSample(CityGames::EBuildingAnimKind::Construct, 0.0f, 110.0f);
    const auto CImpact = CityGames::EvaluateBuildingActionSample(CityGames::EBuildingAnimKind::Construct, 0.50f, 110.0f);
    const auto CEnd = CityGames::EvaluateBuildingActionSample(CityGames::EBuildingAnimKind::Construct, 1.0f, 110.0f);
    if (!ApproxEq(C0.OffsetZ, 110.0) || !(CImpact.ScaleZ < 0.9f && CImpact.RingAlpha > 0.5f) ||
        !ApproxEq(CEnd.OffsetZ, 0.0) || !ApproxEq(CEnd.ScaleX, 1.0) || !ApproxEq(CEnd.ScaleZ, 1.0))
    {
        return Fail("Construct curve invariants failed");
    }

    const auto UCrouch = CityGames::EvaluateBuildingActionSample(CityGames::EBuildingAnimKind::Upgrade, 0.20f);
    const auto URise = CityGames::EvaluateBuildingActionSample(CityGames::EBuildingAnimKind::Upgrade, 0.65f);
    const auto UEnd = CityGames::EvaluateBuildingActionSample(CityGames::EBuildingAnimKind::Upgrade, 1.0f);
    if (!(UCrouch.ScaleZ < 0.85f) || !(URise.RingHeightFactor > 0.5f && URise.RingAlpha > 0.2f) ||
        !ApproxEq(UEnd.ScaleX, 1.0) || !ApproxEq(UEnd.ScaleZ, 1.0) || !ApproxEq(UEnd.RingAlpha, 0.0))
    {
        return Fail("Upgrade curve invariants failed");
    }

    const auto DemShake = CityGames::EvaluateBuildingActionSample(CityGames::EBuildingAnimKind::Demolish, 0.15f, 110.0f, 12.0f);
    const auto DemCollapse = CityGames::EvaluateBuildingActionSample(CityGames::EBuildingAnimKind::Demolish, 0.66f, 110.0f, 12.0f);
    const auto DemEnd = CityGames::EvaluateBuildingActionSample(CityGames::EBuildingAnimKind::Demolish, 1.0f, 110.0f, 12.0f);
    if ((std::fabs(DemShake.ShakeX) + std::fabs(DemShake.ShakeY)) < 1.0f || DemShake.FlashAlpha < 0.8f ||
        !(DemCollapse.DebrisProgress > 0.3f && DemCollapse.ScaleZ < 0.5f) ||
        !ApproxEq(DemEnd.ScaleX, 0.0) || !ApproxEq(DemEnd.ScaleZ, 0.0) || !ApproxEq(DemEnd.DebrisProgress, 1.0))
    {
        return Fail("Demolish curve invariants failed");
    }

    std::cout << "PASS: CityAnimationEffectsTests\n";
    return EXIT_SUCCESS;
}
