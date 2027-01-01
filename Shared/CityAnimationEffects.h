#pragma once

#include "CityRoute.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace CityGames
{
    enum class EBuildingAnimKind : std::uint8_t
    {
        Construct,
        Upgrade,
        Demolish
    };

    struct FDiceDropSample
    {
        float HeightZ = 0.0f;
        float LateralProgress = 0.0f;
        float SpinProgress = 0.0f;
        float ShadowScale = 1.0f;
        float ImpactPulse = 0.0f;
        int BounceCount = 0;
        bool bSettled = false;
    };

    struct FBuildingAnimSample
    {
        float ScaleX = 1.0f;
        float ScaleY = 1.0f;
        float ScaleZ = 1.0f;
        float OffsetZ = 0.0f;
        float ShakeX = 0.0f;
        float ShakeY = 0.0f;
        float RingRadiusFactor = 0.0f;
        float RingHeightFactor = 0.0f;
        float RingAlpha = 0.0f;
        float FlashAlpha = 0.0f;
        float DebrisProgress = 0.0f;
    };

    namespace AnimDetail
    {
        [[nodiscard]] constexpr float ClampF(float V, float Lo, float Hi) noexcept
        {
            return (V < Lo) ? Lo : ((V > Hi) ? Hi : V);
        }

        [[nodiscard]] constexpr float MaxF(float A, float B) noexcept
        {
            return (A > B) ? A : B;
        }

        [[nodiscard]] inline float TrianglePulse(float T, float Center, float HalfWidth, float Peak) noexcept
        {
            const float Dist = std::fabs(T - Center);
            if (Dist >= HalfWidth || HalfWidth <= 0.0f)
            {
                return 0.0f;
            }
            return Peak * (1.0f - (Dist / HalfWidth));
        }
    } // namespace AnimDetail

    // Pure C++17 3-bounce gravity dice drop curve with shadow scale and impact pulse.
    [[nodiscard]] inline FDiceDropSample EvaluateDiceDropBounce(
        float RawT,
        float DropHeight,
        float PhaseOffset = 0.0f) noexcept
    {
        FDiceDropSample Out{};
        const float SafeHeight = AnimDetail::MaxF(0.0f, std::isfinite(DropHeight) ? DropHeight : 0.0f);
        const float SafePhase = AnimDetail::ClampF(std::isfinite(PhaseOffset) ? PhaseOffset : 0.0f, 0.0f, 0.5f);
        const float SafeRawT = std::isfinite(RawT) ? RawT : 1.0f;
        const float T = AnimDetail::ClampF((SafeRawT - SafePhase) / AnimDetail::MaxF(0.05f, 1.0f - SafePhase), 0.0f, 1.0f);

        if (T >= 1.0f)
        {
            Out.HeightZ = 0.0f;
            Out.LateralProgress = 1.0f;
            Out.SpinProgress = 1.0f;
            Out.ShadowScale = 1.0f;
            Out.ImpactPulse = 0.0f;
            Out.BounceCount = 3;
            Out.bSettled = true;
            return Out;
        }

        if (T < 0.38f)
        {
            const float U = T / 0.38f;
            Out.HeightZ = SafeHeight * (1.0f - U * U);
            Out.BounceCount = 0;
        }
        else if (T < 0.68f)
        {
            const float U = (T - 0.38f) / 0.30f;
            Out.HeightZ = 4.0f * (SafeHeight * 0.36f) * U * (1.0f - U);
            Out.BounceCount = 1;
        }
        else if (T < 0.88f)
        {
            const float U = (T - 0.68f) / 0.20f;
            Out.HeightZ = 4.0f * (SafeHeight * 0.13f) * U * (1.0f - U);
            Out.BounceCount = 2;
        }
        else
        {
            const float U = (T - 0.88f) / 0.12f;
            Out.HeightZ = 4.0f * (SafeHeight * 0.035f) * U * (1.0f - U);
            Out.BounceCount = 3;
        }

        const float InvT = 1.0f - T;
        Out.LateralProgress = 1.0f - InvT * InvT * InvT;
        Out.SpinProgress = AnimDetail::ClampF(1.0f - std::pow(InvT, 2.6f), 0.0f, 1.0f);
        const float NormH = SafeHeight > 1.0f ? (Out.HeightZ / SafeHeight) : 0.0f;
        Out.ShadowScale = AnimDetail::ClampF(1.0f - 0.42f * NormH, 0.45f, 1.0f);

        const float P1 = AnimDetail::TrianglePulse(T, 0.38f, 0.06f, 1.0f);
        const float P2 = AnimDetail::TrianglePulse(T, 0.68f, 0.06f, 0.55f);
        const float P3 = AnimDetail::TrianglePulse(T, 0.88f, 0.06f, 0.25f);
        Out.ImpactPulse = (std::max)(P1, (std::max)(P2, P3));
        Out.bSettled = false;
        return Out;
    }

    // Computes pawn forward heading yaw (degrees in [-180, 180]) along board edge direction.
    [[nodiscard]] inline double ComputePawnEdgeFacingYawDeg(int FromTile, int ToTile) noexcept
    {
        const int NormFrom = ((FromTile % TileCount) + TileCount) % TileCount;
        int NormTo = ((ToTile % TileCount) + TileCount) % TileCount;
        if (NormTo == NormFrom)
        {
            NormTo = (NormFrom + 1) % TileCount;
        }
        const auto PosA = GetTilePosition(NormFrom);
        const auto PosB = GetTilePosition(NormTo);
        if (!PosA.has_value() || !PosB.has_value())
        {
            return 0.0;
        }
        const double Dx = static_cast<double>(PosB->X - PosA->X);
        const double Dy = static_cast<double>(PosB->Y - PosA->Y);
        if (Dx == 0.0 && Dy == 0.0)
        {
            return 0.0;
        }
        constexpr double RadToDeg = 180.0 / 3.14159265358979323846;
        return std::atan2(Dy, Dx) * RadToDeg;
    }

    // Pure C++17 distinct building animation curves for Construct, Upgrade, and Demolish.
    [[nodiscard]] inline FBuildingAnimSample EvaluateBuildingActionSample(
        EBuildingAnimKind Kind,
        float RawT,
        float DropHeightCm = 110.0f,
        float ShakeAmplitudeCm = 12.0f) noexcept
    {
        FBuildingAnimSample Out{};
        const float T = AnimDetail::ClampF(std::isfinite(RawT) ? RawT : 1.0f, 0.0f, 1.0f);
        const float SafeDrop = AnimDetail::MaxF(0.0f, std::isfinite(DropHeightCm) ? DropHeightCm : 0.0f);
        const float SafeShake = AnimDetail::MaxF(0.0f, std::isfinite(ShakeAmplitudeCm) ? ShakeAmplitudeCm : 0.0f);

        switch (Kind)
        {
        case EBuildingAnimKind::Construct:
            if (T < 0.48f)
            {
                const float U = T / 0.48f;
                Out.OffsetZ = SafeDrop * (1.0f - U * U);
                const float XY = 0.45f + 0.55f * U;
                Out.ScaleX = XY;
                Out.ScaleY = XY;
                Out.ScaleZ = 0.55f + 0.57f * U;
                Out.FlashAlpha = 0.35f * U;
            }
            else if (T < 0.76f)
            {
                const float U = (T - 0.48f) / 0.28f;
                Out.OffsetZ = 0.0f;
                const float XY = 1.16f - 0.22f * U;
                Out.ScaleX = XY;
                Out.ScaleY = XY;
                Out.ScaleZ = 0.78f + 0.36f * U;
                Out.RingRadiusFactor = 0.40f + 1.10f * U;
                Out.RingHeightFactor = 0.02f;
                Out.RingAlpha = 0.90f * (1.0f - U);
                Out.FlashAlpha = 0.55f * (1.0f - U);
            }
            else
            {
                const float U = (T - 0.76f) / 0.24f;
                Out.OffsetZ = 0.0f;
                const float XY = 0.94f + 0.06f * U;
                Out.ScaleX = XY;
                Out.ScaleY = XY;
                Out.ScaleZ = 1.14f - 0.14f * U;
                Out.RingRadiusFactor = 1.50f;
                Out.RingHeightFactor = 0.02f;
                Out.RingAlpha = 0.0f;
                Out.FlashAlpha = 0.0f;
            }
            break;

        case EBuildingAnimKind::Upgrade:
            if (T < 0.22f)
            {
                const float U = T / 0.22f;
                const float XY = 1.0f + 0.12f * U;
                Out.ScaleX = XY;
                Out.ScaleY = XY;
                Out.ScaleZ = 1.0f - 0.28f * U;
                Out.RingRadiusFactor = 1.15f;
                Out.RingHeightFactor = 0.0f;
                Out.RingAlpha = 0.75f * U;
                Out.FlashAlpha = 0.85f * U;
            }
            else if (T < 0.72f)
            {
                const float U = (T - 0.22f) / 0.50f;
                const float XY = 1.12f - 0.17f * U;
                Out.ScaleX = XY;
                Out.ScaleY = XY;
                Out.ScaleZ = 0.72f + 0.46f * U;
                Out.RingRadiusFactor = 1.15f + 0.30f * U;
                Out.RingHeightFactor = 1.15f * U;
                Out.RingAlpha = 1.0f - 0.75f * U;
                Out.FlashAlpha = 0.85f * (1.0f - 0.5f * U);
            }
            else
            {
                const float U = (T - 0.72f) / 0.28f;
                const float XY = 0.95f + 0.05f * U;
                Out.ScaleX = XY;
                Out.ScaleY = XY;
                Out.ScaleZ = 1.18f - 0.18f * U;
                Out.RingRadiusFactor = 1.45f;
                Out.RingHeightFactor = 1.15f;
                Out.RingAlpha = 0.25f * (1.0f - U);
                Out.FlashAlpha = 0.425f * (1.0f - U);
            }
            break;

        case EBuildingAnimKind::Demolish:
            if (T < 0.32f)
            {
                const float U = T / 0.32f;
                Out.ShakeX = std::sin(T * 52.0f) * SafeShake;
                Out.ShakeY = std::cos(T * 43.0f) * SafeShake;
                const float XY = 1.0f + 0.08f * U;
                Out.ScaleX = XY;
                Out.ScaleY = XY;
                Out.ScaleZ = 1.0f - 0.14f * U;
                Out.RingRadiusFactor = 0.50f * U;
                Out.RingHeightFactor = 0.02f;
                Out.RingAlpha = 0.35f * U;
                Out.FlashAlpha = 0.95f;
                Out.DebrisProgress = 0.0f;
            }
            else
            {
                const float U = (T - 0.32f) / 0.68f;
                const float Remain = 1.0f - U;
                const float XY = AnimDetail::MaxF(0.0f, (1.08f - 0.95f * U) * Remain);
                Out.ScaleX = XY;
                Out.ScaleY = XY;
                Out.ScaleZ = AnimDetail::MaxF(0.0f, 0.86f * Remain * Remain);
                Out.ShakeX = 0.0f;
                Out.ShakeY = 0.0f;
                Out.RingRadiusFactor = 0.50f + 1.25f * U;
                Out.RingHeightFactor = 0.02f;
                Out.RingAlpha = 0.85f * Remain;
                Out.FlashAlpha = 0.95f * Remain;
                Out.DebrisProgress = U;
            }
            break;
        }

        return Out;
    }
} // namespace CityGames
