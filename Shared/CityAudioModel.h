#pragma once

#include "CityMonopolySession.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace CityGames
{
    enum class ECitySfxKind : std::uint8_t
    {
        None = 0,
        DiceRoll,
        PawnHop,
        BuyProperty,
        RentPay,
        BuildUpgrade,
        BuildDowngrade,
        CardDraw,
        AuctionBid,
        AuctionWin,
        JailBuzzer,
        Bankrupt,
        Victory,
        StartPass,
        UiClick,
        Count
    };

    struct FAudioMixConfig
    {
        float MasterVolume = 1.0f;
        float SfxVolume = 0.85f;
        bool bMuted = false;
        double MinEventCooldownSec = 0.045;
    };

    [[nodiscard]] constexpr float ClampAudioUnit(float Value) noexcept
    {
        if (!(Value >= 0.0f))
        {
            return 0.0f;
        }
        return (Value > 1.0f) ? 1.0f : Value;
    }

    [[nodiscard]] constexpr float GetSfxBaseBalance(ECitySfxKind Kind) noexcept
    {
        switch (Kind)
        {
        case ECitySfxKind::DiceRoll:       return 0.85f;
        case ECitySfxKind::PawnHop:        return 0.55f;
        case ECitySfxKind::BuyProperty:    return 0.90f;
        case ECitySfxKind::RentPay:        return 0.82f;
        case ECitySfxKind::BuildUpgrade:   return 0.88f;
        case ECitySfxKind::BuildDowngrade: return 0.72f;
        case ECitySfxKind::CardDraw:       return 0.78f;
        case ECitySfxKind::AuctionBid:     return 0.75f;
        case ECitySfxKind::AuctionWin:     return 0.95f;
        case ECitySfxKind::JailBuzzer:     return 0.86f;
        case ECitySfxKind::Bankrupt:       return 0.92f;
        case ECitySfxKind::Victory:        return 1.00f;
        case ECitySfxKind::StartPass:      return 0.88f;
        case ECitySfxKind::UiClick:        return 0.45f;
        case ECitySfxKind::None:
        case ECitySfxKind::Count:
            return 0.0f;
        }
        return 0.0f;
    }

    [[nodiscard]] constexpr ECitySfxKind MapVisualEventToSfx(EMonopolyVisualEventKind Kind) noexcept
    {
        switch (Kind)
        {
        case EMonopolyVisualEventKind::PropertyPurchased:   return ECitySfxKind::BuyProperty;
        case EMonopolyVisualEventKind::RentPaid:
        case EMonopolyVisualEventKind::TaxPaid:
        case EMonopolyVisualEventKind::TeamCashTransferred: return ECitySfxKind::RentPay;
        case EMonopolyVisualEventKind::BuildingConstructed: return ECitySfxKind::BuildUpgrade;
        case EMonopolyVisualEventKind::BuildingDestroyed:   return ECitySfxKind::BuildDowngrade;
        case EMonopolyVisualEventKind::CardDrawn:           return ECitySfxKind::CardDraw;
        case EMonopolyVisualEventKind::AuctionStarted:
        case EMonopolyVisualEventKind::AuctionBidPlaced:    return ECitySfxKind::AuctionBid;
        case EMonopolyVisualEventKind::AuctionResolved:     return ECitySfxKind::AuctionWin;
        case EMonopolyVisualEventKind::PlayerJailed:        return ECitySfxKind::JailBuzzer;
        case EMonopolyVisualEventKind::PlayerBankrupted:    return ECitySfxKind::Bankrupt;
        case EMonopolyVisualEventKind::MatchFinished:       return ECitySfxKind::Victory;
        case EMonopolyVisualEventKind::PassedStart:         return ECitySfxKind::StartPass;
        case EMonopolyVisualEventKind::MatchStarted:
        case EMonopolyVisualEventKind::PawnMoved:
        case EMonopolyVisualEventKind::PropertyMortgaged:
        case EMonopolyVisualEventKind::PropertyUnmortgaged:
        case EMonopolyVisualEventKind::PropertySoldToBank:
        case EMonopolyVisualEventKind::TradeExecuted:
        case EMonopolyVisualEventKind::PlayerReleasedFromJail:
        case EMonopolyVisualEventKind::PlayerDisconnected:
            return ECitySfxKind::None;
        }
        return ECitySfxKind::None;
    }

    inline bool ToggleAudioMute(FAudioMixConfig& Config) noexcept
    {
        Config.bMuted = !Config.bMuted;
        return Config.bMuted;
    }

    class FAudioCueScheduler
    {
    public:
        static constexpr std::size_t KindCount = static_cast<std::size_t>(ECitySfxKind::Count);

        FAudioCueScheduler() noexcept
        {
            Reset();
        }

        void Reset() noexcept
        {
            LastPlayedSec.fill(-1.0);
        }

        [[nodiscard]] bool TryAcceptCue(
            ECitySfxKind Kind,
            double NowSec,
            const FAudioMixConfig& Config,
            float& OutGain) noexcept
        {
            OutGain = 0.0f;
            const std::size_t Idx = static_cast<std::size_t>(Kind);
            if (Kind == ECitySfxKind::None || Idx >= KindCount)
            {
                return false;
            }
            if (Config.bMuted)
            {
                return false;
            }
            if (!std::isfinite(NowSec) || NowSec < 0.0)
            {
                return false;
            }

            const double Cooldown = (std::isfinite(Config.MinEventCooldownSec) && Config.MinEventCooldownSec >= 0.0)
                ? Config.MinEventCooldownSec
                : 0.045;
            const double Prev = LastPlayedSec[Idx];
            if (Prev >= 0.0 && (NowSec - Prev) < Cooldown)
            {
                return false;
            }

            const float Master = std::isfinite(Config.MasterVolume) ? ClampAudioUnit(Config.MasterVolume) : 0.0f;
            const float Sfx = std::isfinite(Config.SfxVolume) ? ClampAudioUnit(Config.SfxVolume) : 0.0f;
            const float Gain = ClampAudioUnit(Master * Sfx * GetSfxBaseBalance(Kind));
            if (Gain <= 0.0f)
            {
                return false;
            }

            LastPlayedSec[Idx] = NowSec;
            OutGain = Gain;
            return true;
        }

    private:
        std::array<double, KindCount> LastPlayedSec{};
    };
}
