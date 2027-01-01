#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace CityGames
{
    inline constexpr int BuildingTierCount = 5;
    inline constexpr int MaxToastNotifications = 4;

    enum class ECardBuildingTier
    {
        Land = 0,
        House = 1,
        Apartment = 2,
        Complex = 3,
        Skyscraper = 4
    };

    enum class EPropertyCardMode
    {
        Purchase,
        Upgrade,
        SellOrMortgage,
        Info
    };

    enum class ENotificationIcon
    {
        Buy,
        Upgrade,
        SellOrMortgage,
        Rent,
        Chance,
        Tax,
        Jail,
        DiceRoll
    };

    struct FBuildingTierRow
    {
        ECardBuildingTier Tier = ECardBuildingTier::Land;
        std::string Label;
        int BuildCost = 0;
        int RentAtTier = 0;
        bool bUnlocked = false;
        bool bIsCurrent = false;
        bool bIsNextUpgrade = false;
    };

    struct FPropertyCardModel
    {
        EPropertyCardMode Mode = EPropertyCardMode::Info;
        int TileIndex = 0;
        std::string CityName;
        std::uint32_t ColorGroupHex = 0x2F6FA3u;
        int OwnerPlayerNumber = 0; // 0 = unowned, 1..5 = owner
        int CurrentTier = 0;       // 0..4
        bool bMortgaged = false;

        std::array<FBuildingTierRow, BuildingTierCount> Tiers{};

        int BuyPrice = 0;
        int NextUpgradeCost = 0;
        int CurrentRent = 0;
        int SellValue = 0;
        int MortgageValue = 0;
        int UnmortgageCost = 0;

        bool bCanBuy = false;
        bool bCanUpgrade = false;
        bool bCanSell = false;
        bool bCanMortgage = false;
        bool bCanPass = false;
    };

    [[nodiscard]] inline const char* BuildingTierTurkishLabel(int Tier) noexcept
    {
        switch (Tier)
        {
        case 0: return "Arsa";
        case 1: return "Ev";
        case 2: return "Apartman";
        case 3: return "Site";
        case 4: return "Gökdelen";
        default: return "Arsa";
        }
    }

    [[nodiscard]] inline FPropertyCardModel BuildPropertyCardModel(
        int TileIndex,
        const std::string& CityName,
        std::uint32_t ColorGroupHex,
        int OwnerPlayerNumber,
        int CurrentTier,
        bool bMortgaged,
        int ViewerPlayerNumber,
        int ViewerBalance,
        const std::array<int, BuildingTierCount>& BuildCosts,
        const std::array<int, BuildingTierCount>& RentTable,
        bool bCanBuildMore,
        bool bIsPendingPurchaseOffer)
    {
        FPropertyCardModel Out{};
        Out.TileIndex = TileIndex;
        Out.CityName = CityName;
        Out.ColorGroupHex = ColorGroupHex;
        Out.OwnerPlayerNumber = OwnerPlayerNumber;
        Out.CurrentTier = (CurrentTier < 0) ? 0 : ((CurrentTier >= BuildingTierCount) ? (BuildingTierCount - 1) : CurrentTier);
        Out.bMortgaged = bMortgaged;

        Out.BuyPrice = BuildCosts[0] > 0 ? BuildCosts[0] : 0;
        Out.MortgageValue = Out.BuyPrice / 2;
        Out.UnmortgageCost = Out.MortgageValue + (Out.MortgageValue / 10);
        Out.CurrentRent = bMortgaged ? 0 : RentTable[static_cast<std::size_t>(Out.CurrentTier)];

        int InvestedTotal = Out.BuyPrice;
        for (int i = 1; i <= Out.CurrentTier; ++i)
        {
            InvestedTotal += BuildCosts[static_cast<std::size_t>(i)];
        }
        Out.SellValue = InvestedTotal / 2;

        for (int i = 0; i < BuildingTierCount; ++i)
        {
            const auto Slot = static_cast<std::size_t>(i);
            auto& Row = Out.Tiers[Slot];
            Row.Tier = static_cast<ECardBuildingTier>(i);
            Row.Label = BuildingTierTurkishLabel(i);
            Row.BuildCost = BuildCosts[Slot];
            Row.RentAtTier = RentTable[Slot];
            if (OwnerPlayerNumber > 0)
            {
                Row.bUnlocked = (i <= Out.CurrentTier);
                Row.bIsCurrent = (i == Out.CurrentTier);
                Row.bIsNextUpgrade = (!bMortgaged && bCanBuildMore && i == Out.CurrentTier + 1);
            }
        }

        const bool bIsOwnedByViewer = (ViewerPlayerNumber > 0 && OwnerPlayerNumber == ViewerPlayerNumber);
        if (OwnerPlayerNumber == 0 && bIsPendingPurchaseOffer)
        {
            Out.Mode = EPropertyCardMode::Purchase;
            Out.bCanBuy = (ViewerBalance >= Out.BuyPrice);
            Out.bCanPass = true;
        }
        else if (bIsOwnedByViewer)
        {
            Out.bCanSell = true;
            Out.bCanMortgage = (!bMortgaged && Out.CurrentTier == 0);
            if (!bMortgaged && bCanBuildMore && Out.CurrentTier + 1 < BuildingTierCount)
            {
                Out.NextUpgradeCost = BuildCosts[static_cast<std::size_t>(Out.CurrentTier + 1)];
                Out.bCanUpgrade = (ViewerBalance >= Out.NextUpgradeCost);
                Out.Mode = EPropertyCardMode::Upgrade;
            }
            else
            {
                Out.Mode = EPropertyCardMode::SellOrMortgage;
            }
        }
        else
        {
            Out.Mode = EPropertyCardMode::Info;
        }

        return Out;
    }

    struct FEventCardModal
    {
        bool bVisible = false;
        std::string Title;
        std::string Description;
        ENotificationIcon Icon = ENotificationIcon::Chance;
        int DeltaCash = 0;
        float RemainingSeconds = 0.0f;

        void Show(const std::string& InTitle, const std::string& InDesc, ENotificationIcon InIcon, int InDeltaCash, float Duration = 3.0f)
        {
            bVisible = true;
            Title = InTitle;
            Description = InDesc;
            Icon = InIcon;
            DeltaCash = InDeltaCash;
            RemainingSeconds = (Duration > 0.0f) ? Duration : 0.0f;
        }

        void Dismiss() noexcept
        {
            bVisible = false;
            RemainingSeconds = 0.0f;
        }

        void Tick(float DeltaSeconds) noexcept
        {
            if (!bVisible || DeltaSeconds <= 0.0f)
            {
                return;
            }
            RemainingSeconds -= DeltaSeconds;
            if (RemainingSeconds <= 0.0f)
            {
                Dismiss();
            }
        }
    };

    struct FToastNotification
    {
        ENotificationIcon Icon = ENotificationIcon::DiceRoll;
        std::string Text;
        int ActorPlayerNumber = 0; // 0 = system, 1..5 = player
        float RemainingSeconds = 2.8f;
        float TotalDuration = 2.8f;
    };

    class FToastQueue
    {
    public:
        void Push(ENotificationIcon Icon, const std::string& Text, int ActorPlayerNumber = 0, float Duration = 2.8f)
        {
            const float SafeDur = (Duration > 0.1f) ? Duration : 0.1f;
            const bool bIsCameraToast = (Text.rfind("Kamera", 0) == 0);
            Items.erase(
                std::remove_if(Items.begin(), Items.end(), [&](const FToastNotification& T) {
                    return T.Text == Text || (bIsCameraToast && T.Text.rfind("Kamera", 0) == 0);
                }),
                Items.end());
            if (Items.size() >= static_cast<std::size_t>(MaxToastNotifications))
            {
                Items.erase(Items.begin());
            }
            Items.push_back(FToastNotification{Icon, Text, ActorPlayerNumber, SafeDur, SafeDur});
        }

        void Tick(float DeltaSeconds)
        {
            if (DeltaSeconds <= 0.0f)
            {
                return;
            }
            for (auto& Item : Items)
            {
                Item.RemainingSeconds -= DeltaSeconds;
            }
            Items.erase(
                std::remove_if(Items.begin(), Items.end(), [](const FToastNotification& T) {
                    return T.RemainingSeconds <= 0.0f;
                }),
                Items.end());
        }

        void Clear()
        {
            Items.clear();
        }

        [[nodiscard]] const std::vector<FToastNotification>& GetActive() const noexcept
        {
            return Items;
        }

    private:
        std::vector<FToastNotification> Items;
    };

    // Camera contract: FixedIsometric (default diagonal tabletop) <-> FreeOrbit (360° orbit + zoom).
    enum class ECameraViewMode
    {
        FixedIsometric,
        FreeOrbit
    };

    struct FCameraViewState
    {
        static constexpr float DefaultIsometricYawDeg = 45.0f;
        static constexpr float DefaultIsometricPitchDeg = -40.0f;
        static constexpr float DefaultZoom = 1.0f;
        static constexpr float MinPitchDeg = -75.0f;
        static constexpr float MaxPitchDeg = -20.0f;
        static constexpr float MinZoom = 0.6f;
        static constexpr float MaxZoom = 1.8f;

        ECameraViewMode Mode = ECameraViewMode::FixedIsometric;
        float YawDeg = DefaultIsometricYawDeg;
        float PitchDeg = DefaultIsometricPitchDeg;
        float Zoom = DefaultZoom;

        void ToggleMode() noexcept
        {
            Mode = (Mode == ECameraViewMode::FixedIsometric)
                ? ECameraViewMode::FreeOrbit
                : ECameraViewMode::FixedIsometric;
        }

        void ResetToIsometric() noexcept
        {
            Mode = ECameraViewMode::FixedIsometric;
            YawDeg = DefaultIsometricYawDeg;
            PitchDeg = DefaultIsometricPitchDeg;
            Zoom = DefaultZoom;
        }

        void ApplyOrbitDelta(float DeltaYawDeg, float DeltaPitchDeg, float DeltaZoom) noexcept
        {
            if (Mode != ECameraViewMode::FreeOrbit ||
                !std::isfinite(DeltaYawDeg) ||
                !std::isfinite(DeltaPitchDeg) ||
                !std::isfinite(DeltaZoom))
            {
                return;
            }
            YawDeg = std::fmod(YawDeg + DeltaYawDeg, 360.0f);
            if (YawDeg < 0.0f)
            {
                YawDeg += 360.0f;
            }
            const float NewPitch = PitchDeg + DeltaPitchDeg;
            PitchDeg = (NewPitch < MinPitchDeg) ? MinPitchDeg : ((NewPitch > MaxPitchDeg) ? MaxPitchDeg : NewPitch);
            const float NewZoom = Zoom + DeltaZoom;
            Zoom = (NewZoom < MinZoom) ? MinZoom : ((NewZoom > MaxZoom) ? MaxZoom : NewZoom);
        }
    };

    // Visual-only dice roll animation timing contract; always settles to server dice values.
    struct FDiceRollAnimState
    {
        bool bPlaying = false;
        float Elapsed = 0.0f;
        float Duration = 0.75f;
        int FinalDie1 = 1;
        int FinalDie2 = 1;

        void Start(int ServerDie1, int ServerDie2, float InDuration = 0.75f) noexcept
        {
            FinalDie1 = (ServerDie1 < 1) ? 1 : ((ServerDie1 > 6) ? 6 : ServerDie1);
            FinalDie2 = (ServerDie2 < 1) ? 1 : ((ServerDie2 > 6) ? 6 : ServerDie2);
            Duration = (InDuration > 0.05f) ? InDuration : 0.05f;
            Elapsed = 0.0f;
            bPlaying = true;
        }

        void Tick(float DeltaSeconds) noexcept
        {
            if (!bPlaying || DeltaSeconds <= 0.0f)
            {
                return;
            }
            Elapsed += DeltaSeconds;
            if (Elapsed >= Duration)
            {
                Elapsed = Duration;
                bPlaying = false;
            }
        }

        [[nodiscard]] float GetNormalizedProgress() const noexcept
        {
            if (Duration <= 0.0f)
            {
                return 1.0f;
            }
            const float T = Elapsed / Duration;
            return (T < 0.0f) ? 0.0f : ((T > 1.0f) ? 1.0f : T);
        }
    };

    // Visual-only hop-by-hop pawn animation timing contract across board tiles.
    struct FPawnHopSample
    {
        int FromTile = 0;
        int ToTile = 0;
        float SegmentProgress = 0.0f; // 0..1 within current tile-to-tile hop
        float ArcHeight = 0.0f;       // Parabolic height offset
        bool bPassedStart = false;
        bool bFinished = true;
    };

    struct FPawnHopAnimState
    {
        bool bPlaying = false;
        int StartTile = 0;
        int TotalSteps = 0;
        int BoardTileCount = 40;
        float Elapsed = 0.0f;
        float StepDuration = 0.16f;
        float PeakArcHeight = 32.0f;

        void StartHop(int InStartTile, int InSteps, int InBoardTileCount = 40, float InStepDuration = 0.16f, float InPeakArcHeight = 32.0f) noexcept
        {
            BoardTileCount = (InBoardTileCount > 0) ? InBoardTileCount : 40;
            StartTile = ((InStartTile % BoardTileCount) + BoardTileCount) % BoardTileCount;
            TotalSteps = (InSteps > 0) ? InSteps : 0;
            StepDuration = (InStepDuration > 0.02f) ? InStepDuration : 0.02f;
            PeakArcHeight = (InPeakArcHeight > 0.0f) ? InPeakArcHeight : 0.0f;
            Elapsed = 0.0f;
            bPlaying = (TotalSteps > 0);
        }

        [[nodiscard]] FPawnHopSample Tick(float DeltaSeconds) noexcept
        {
            FPawnHopSample Out{};
            if (!bPlaying || TotalSteps <= 0)
            {
                const int FinalTile = (StartTile + TotalSteps) % BoardTileCount;
                Out.FromTile = FinalTile;
                Out.ToTile = FinalTile;
                Out.SegmentProgress = 1.0f;
                Out.ArcHeight = 0.0f;
                Out.bPassedStart = (StartTile + TotalSteps >= BoardTileCount) && (TotalSteps > 0);
                Out.bFinished = true;
                return Out;
            }

            if (DeltaSeconds > 0.0f)
            {
                Elapsed += DeltaSeconds;
            }

            const float TotalDuration = StepDuration * static_cast<float>(TotalSteps);
            if (Elapsed >= TotalDuration)
            {
                Elapsed = TotalDuration;
                bPlaying = false;
                const int FinalTile = (StartTile + TotalSteps) % BoardTileCount;
                Out.FromTile = FinalTile;
                Out.ToTile = FinalTile;
                Out.SegmentProgress = 1.0f;
                Out.ArcHeight = 0.0f;
                Out.bPassedStart = (StartTile + TotalSteps >= BoardTileCount);
                Out.bFinished = true;
                return Out;
            }

            const float StepFloat = Elapsed / StepDuration;
            const int StepIdx = static_cast<int>(StepFloat);
            const float U = StepFloat - static_cast<float>(StepIdx);

            Out.FromTile = (StartTile + StepIdx) % BoardTileCount;
            Out.ToTile = (StartTile + StepIdx + 1) % BoardTileCount;
            Out.SegmentProgress = U;
            Out.ArcHeight = 4.0f * PeakArcHeight * U * (1.0f - U);
            Out.bPassedStart = (StartTile + StepIdx + 1 >= BoardTileCount);
            Out.bFinished = false;
            return Out;
        }
    };

    // Convert 0-based internal player IDs to locked 1..5 user-facing player numbers.
    [[nodiscard]] constexpr int ToDisplayPlayerNumber(int ZeroBasedPlayerId) noexcept
    {
        return (ZeroBasedPlayerId >= 0) ? (ZeroBasedPlayerId + 1) : 0;
    }

    // Notification-style "Sıra Sende!" / roll-dice prompt model for the in-game HUD.
    struct FTurnRollPromptModel
    {
        bool bVisible = false;
        bool bCanRoll = false;
        int ActivePlayerNumber = 0; // 1..5
        int LocalPlayerNumber = 0;  // 1..5
        std::string ActivePlayerName;
        std::string Title;
        std::string Subtitle;
        std::string RollButtonLabel;
        int RoundNumber = 1;
        int MaxRounds = 40;
        int LastDie1 = 0;
        int LastDie2 = 0;
        bool bInJail = false;
    };

    [[nodiscard]] inline FTurnRollPromptModel BuildTurnRollPromptModel(
        bool bInGame,
        int ActivePlayerId,
        int LocalPlayerId,
        const std::string& ActivePlayerDisplayName,
        bool bCanRoll,
        bool bInJail = false,
        int RoundNumber = 1,
        int MaxRounds = 40,
        int LastDie1 = 0,
        int LastDie2 = 0)
    {
        FTurnRollPromptModel Out{};
        Out.ActivePlayerNumber = ToDisplayPlayerNumber(ActivePlayerId);
        Out.LocalPlayerNumber = ToDisplayPlayerNumber(LocalPlayerId);
        Out.ActivePlayerName = !ActivePlayerDisplayName.empty()
            ? ActivePlayerDisplayName
            : ((Out.ActivePlayerNumber > 0) ? ("Oyuncu " + std::to_string(Out.ActivePlayerNumber)) : std::string());
        Out.RoundNumber = (RoundNumber > 0) ? RoundNumber : 1;
        Out.MaxRounds = (MaxRounds > 0) ? MaxRounds : 40;
        Out.LastDie1 = LastDie1;
        Out.LastDie2 = LastDie2;
        Out.bInJail = bInJail;
        Out.RollButtonLabel = "Zar At [Boşluk]";

        const bool bIsLocalTurn = bInGame && (LocalPlayerId >= 0) && (LocalPlayerId == ActivePlayerId);
        Out.bVisible = bIsLocalTurn && bCanRoll;
        Out.bCanRoll = Out.bVisible;

        if (!bInGame)
        {
            Out.Title.clear();
            Out.Subtitle.clear();
        }
        else if (bIsLocalTurn)
        {
            Out.Title = "Sıra Sende!";
            Out.Subtitle = bInJail
                ? "Hapistesin — zar at veya kefalet öde"
                : "Zarını at ve hamleni yap";
        }
        else
        {
            Out.Title = "Sıra: " + Out.ActivePlayerName;
            Out.Subtitle = Out.ActivePlayerName + " hamlesini yapıyor...";
        }

        return Out;
    }
} // namespace CityGames
