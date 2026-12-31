#include "UI/CityHud.h"
#include "CityMonopolyEngine.h"

#include "Board/BoardGenerator.h"
#include "Game/CityGameState.h"
#include "Game/CityPlayerController.h"

#include "CanvasItem.h"
#include "Containers/StringConv.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "ImageUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"

#include "CityEconomyHud.h"
#include "CityEndGameUi.h"
#include "CityPawnVisual.h"
#include "CityTurnHud.h"
#include "CityUiLayoutAnim.h"

#include <string>
#include <vector>

namespace
{
    CityGames::EEndGameReasonUi ToSharedEndReason(ECityEndReason Reason)
    {
        switch (Reason)
        {
        case ECityEndReason::LastPlayerStanding:
            return CityGames::EEndGameReasonUi::LastPlayerStanding;
        case ECityEndReason::MaxRoundsReached:
            return CityGames::EEndGameReasonUi::MaxRoundsReached;
        case ECityEndReason::HostDisconnected:
            return CityGames::EEndGameReasonUi::HostDisconnected;
        case ECityEndReason::Ongoing:
        default:
            return CityGames::EEndGameReasonUi::Ongoing;
        }
    }

    ECityEndReason FromSharedEndReason(CityGames::EEndGameReasonUi Reason)
    {
        switch (Reason)
        {
        case CityGames::EEndGameReasonUi::LastPlayerStanding:
            return ECityEndReason::LastPlayerStanding;
        case CityGames::EEndGameReasonUi::MaxRoundsReached:
            return ECityEndReason::MaxRoundsReached;
        case CityGames::EEndGameReasonUi::HostDisconnected:
            return ECityEndReason::HostDisconnected;
        case CityGames::EEndGameReasonUi::Ongoing:
        default:
            return ECityEndReason::Ongoing;
        }
    }

    std::vector<CityGames::FPlayerStandingUi> ToSharedStandings(
        const TArray<FCityPlayerSummary>& Players,
        bool bAssignSequentialRanks)
    {
        std::vector<CityGames::FPlayerStandingUi> Result;
        Result.reserve(static_cast<std::size_t>(Players.Num()));

        for (int32 Index = 0; Index < Players.Num(); ++Index)
        {
            const FCityPlayerSummary& Src = Players[Index];
            CityGames::FPlayerStandingUi Dst;
            Dst.PlayerId = Src.PlayerId;
            Dst.Name = std::string(TCHAR_TO_UTF8(*Src.DisplayName));
            Dst.Balance = Src.Balance;
            Dst.PropertyValue = Src.PropertyValue;
            Dst.NetWorth = static_cast<std::int64_t>(Src.NetWorth);
            Dst.bBankrupt = Src.bBankrupt;
            Dst.bDisconnected = Src.bDisconnected;
            Dst.Rank = bAssignSequentialRanks ? (Index + 1) : 0;
            Result.push_back(Dst);
        }

        return Result;
    }

    const FCityPlayerSummary* FindPlayerById(const TArray<FCityPlayerSummary>& Players, int32 PlayerId)
    {
        for (const FCityPlayerSummary& Player : Players)
        {
            if (Player.PlayerId == PlayerId)
            {
                return &Player;
            }
        }
        return nullptr;
    }

    TArray<FCityPlayerSummary> FromSharedStandings(
        const std::vector<CityGames::FPlayerStandingUi>& Standings,
        const TArray<FCityPlayerSummary>& SourcePlayers)
    {
        TArray<FCityPlayerSummary> Result;
        Result.Reserve(static_cast<int32>(Standings.size()));

        for (const CityGames::FPlayerStandingUi& Src : Standings)
        {
            FCityPlayerSummary Dst;
            if (const FCityPlayerSummary* Existing = FindPlayerById(SourcePlayers, Src.PlayerId))
            {
                Dst = *Existing;
            }

            Dst.PlayerId = Src.PlayerId;
            Dst.DisplayName = FString(UTF8_TO_TCHAR(Src.Name.c_str()));
            Dst.Balance = Src.Balance;
            Dst.PropertyValue = Src.PropertyValue;
            Dst.NetWorth = static_cast<int64>(Src.NetWorth);
            Dst.bBankrupt = Src.bBankrupt;
            Dst.bDisconnected = Src.bDisconnected;
            Result.Add(Dst);
        }

        return Result;
    }

    CityGames::FEndGameScreenState BuildSharedEndScreenFromHud(const ACityHud& Hud)
    {
        CityGames::FEndGameScreenState State;
        State.bShowEndScreen = Hud.bShowEndScreen;
        State.bReturnToMenuEnabled = Hud.bReturnToMenuEnabled;
        State.bRollButtonEnabled = Hud.bRollButtonEnabled;
        State.bPurchaseModalOpen = Hud.bPurchaseModalOpen;
        State.bRentModalOpen = Hud.bRentModalOpen;
        State.Reason = ToSharedEndReason(Hud.EndReason);
        State.WinnerPlayerId = Hud.WinnerPlayerId;
        State.Standings = ToSharedStandings(Hud.SortedStandings, true);
        State.BannerMessage = std::string(TCHAR_TO_UTF8(*Hud.BannerMessage));
        return State;
    }

    void ApplySharedScreenToHud(
        ACityHud& Hud,
        const CityGames::FEndGameScreenState& State,
        const TArray<FCityPlayerSummary>& SourcePlayers)
    {
        Hud.bShowEndScreen = State.bShowEndScreen;
        Hud.bReturnToMenuEnabled = State.bReturnToMenuEnabled;
        Hud.bRollButtonEnabled = State.bRollButtonEnabled;
        Hud.bPurchaseModalOpen = State.bPurchaseModalOpen;
        Hud.bRentModalOpen = State.bRentModalOpen;
        Hud.EndReason = FromSharedEndReason(State.Reason);
        Hud.WinnerPlayerId = State.WinnerPlayerId;
        Hud.BannerMessage = FString(UTF8_TO_TCHAR(State.BannerMessage.c_str()));
        Hud.SortedStandings = FromSharedStandings(State.Standings, SourcePlayers);
        if (!Hud.bPurchaseModalOpen)
        {
            Hud.ActiveOffer = FCityPendingOffer();
        }
    }

    void DrawPanelRect(UCanvas* Canvas, const CityGames::FRect2D& Rect, const FLinearColor& FillColor, const FLinearColor& BorderColor)
    {
        if (!Canvas)
        {
            return;
        }

        FCanvasTileItem FillItem(
            FVector2D(static_cast<float>(Rect.X), static_cast<float>(Rect.Y)),
            FVector2D(static_cast<float>(Rect.Width), static_cast<float>(Rect.Height)),
            FillColor);
        FillItem.BlendMode = SE_BLEND_Translucent;
        Canvas->DrawItem(FillItem);

        const float BorderThickness = 2.0f;
        FCanvasTileItem TopBorder(
            FVector2D(static_cast<float>(Rect.X), static_cast<float>(Rect.Y)),
            FVector2D(static_cast<float>(Rect.Width), BorderThickness),
            BorderColor);
        TopBorder.BlendMode = SE_BLEND_Translucent;
        Canvas->DrawItem(TopBorder);

        FCanvasTileItem BottomBorder(
            FVector2D(static_cast<float>(Rect.X), static_cast<float>(Rect.Y + Rect.Height - BorderThickness)),
            FVector2D(static_cast<float>(Rect.Width), BorderThickness),
            BorderColor);
        BottomBorder.BlendMode = SE_BLEND_Translucent;
        Canvas->DrawItem(BottomBorder);

        FCanvasTileItem LeftBorder(
            FVector2D(static_cast<float>(Rect.X), static_cast<float>(Rect.Y)),
            FVector2D(BorderThickness, static_cast<float>(Rect.Height)),
            BorderColor);
        LeftBorder.BlendMode = SE_BLEND_Translucent;
        Canvas->DrawItem(LeftBorder);

        FCanvasTileItem RightBorder(
            FVector2D(static_cast<float>(Rect.X + Rect.Width - BorderThickness), static_cast<float>(Rect.Y)),
            FVector2D(BorderThickness, static_cast<float>(Rect.Height)),
            BorderColor);
        RightBorder.BlendMode = SE_BLEND_Translucent;
        Canvas->DrawItem(RightBorder);
    }

    void DrawPanelText(
        UCanvas* Canvas,
        UFont* Font,
        const FString& Text,
        const FLinearColor& Color,
        double X,
        double Y,
        double MaxWidth = 0.0,
        double MaxBottomY = 0.0)
    {
        if (!Canvas || !Font || Text.IsEmpty())
        {
            return;
        }

        FString Clipped = Text;
        float TextW = 0.0f;
        float TextH = 0.0f;
        Canvas->TextSize(Font, Clipped, TextW, TextH);
        const double MeasuredH = TextH > 0.0f ? static_cast<double>(TextH) : 14.0;
        if (MaxBottomY > 0.0 && Y + MeasuredH > MaxBottomY)
        {
            return;
        }

        if (MaxWidth > 0.0 && TextW > static_cast<float>(MaxWidth))
        {
            const FString Ellipsis = TEXT("...");
            float EllipsisW = 0.0f;
            float EllipsisH = 0.0f;
            Canvas->TextSize(Font, Ellipsis, EllipsisW, EllipsisH);
            if (EllipsisW <= static_cast<float>(MaxWidth))
            {
                while (Clipped.Len() > 0)
                {
                    Clipped.LeftChopInline(1);
                    Canvas->TextSize(Font, Clipped + Ellipsis, TextW, TextH);
                    if (TextW <= static_cast<float>(MaxWidth))
                    {
                        Clipped += Ellipsis;
                        break;
                    }
                }
            }
            else
            {
                while (Clipped.Len() > 0)
                {
                    Clipped.LeftChopInline(1);
                    Canvas->TextSize(Font, Clipped, TextW, TextH);
                    if (TextW <= static_cast<float>(MaxWidth))
                    {
                        break;
                    }
                }
                if (Clipped.IsEmpty())
                {
                    return;
                }
            }
        }

        const FColor PrevColor = Canvas->DrawColor;
        Canvas->DrawColor = Color.ToFColor(true);
        Canvas->DrawText(Font, Clipped, static_cast<float>(X), static_cast<float>(Y));
        Canvas->DrawColor = PrevColor;
    }

    void DrawButton(
        AHUD* Hud,
        UCanvas* Canvas,
        UFont* Font,
        const FName HitBoxName,
        const CityGames::FRect2D& Rect,
        const FString& Label,
        bool bEnabled,
        bool bHovered,
        const FLinearColor& EnabledFill,
        const FLinearColor& EnabledBorder)
    {
        if (!Canvas)
        {
            return;
        }
        const FLinearColor DisabledFill(0.16f, 0.19f, 0.24f, 0.72f);
        const FLinearColor DisabledBorder(0.38f, 0.42f, 0.48f, 0.65f);
        FLinearColor Fill = bEnabled ? EnabledFill : DisabledFill;
        if (bEnabled && bHovered)
        {
            Fill = FLinearColor(
                FMath::Min(1.0f, Fill.R + 0.10f),
                FMath::Min(1.0f, Fill.G + 0.10f),
                FMath::Min(1.0f, Fill.B + 0.10f),
                Fill.A);
        }
        const FLinearColor Border = bEnabled ? (bHovered ? FLinearColor(1.0f, 0.94f, 0.55f, 1.0f) : EnabledBorder) : DisabledBorder;
        DrawPanelRect(Canvas, Rect, Fill, Border);

        if (Font && !Label.IsEmpty())
        {
            float TextW = 0.0f;
            float TextH = 0.0f;
            Canvas->TextSize(Font, Label, TextW, TextH);
            const double TextX = Rect.X + FMath::Max(6.0, (Rect.Width - static_cast<double>(TextW)) * 0.5);
            const double TextY = Rect.Y + FMath::Max(2.0, (Rect.Height - static_cast<double>(TextH)) * 0.5);
            const FLinearColor TextColor = bEnabled ? FLinearColor(0.98f, 0.99f, 1.0f, 1.0f) : FLinearColor(0.62f, 0.66f, 0.72f, 0.85f);
            DrawPanelText(Canvas, Font, Label, TextColor, TextX, TextY, Rect.Width - 10.0, Rect.Y + Rect.Height - 2.0);
        }

        if (Hud && bEnabled && Rect.Width > 0.0 && Rect.Height > 0.0)
        {
            Hud->AddHitBox(
                FVector2D(static_cast<float>(Rect.X), static_cast<float>(Rect.Y)),
                FVector2D(static_cast<float>(Rect.Width), static_cast<float>(Rect.Height)),
                HitBoxName,
                /*bConsumesInput=*/true,
                /*Priority=*/10);
        }
    }

    FBox2D ToBox2D(const CityGames::FRect2D& R)
    {
        return FBox2D(
            FVector2D(static_cast<float>(R.X), static_cast<float>(R.Y)),
            FVector2D(static_cast<float>(R.X + R.Width), static_cast<float>(R.Y + R.Height)));
    }

    CityGames::FRect2D FromBox2D(const FBox2D& B)
    {
        return CityGames::FRect2D{
            static_cast<double>(B.Min.X),
            static_cast<double>(B.Min.Y),
            static_cast<double>(B.Max.X - B.Min.X),
            static_cast<double>(B.Max.Y - B.Min.Y)
        };
    }

    const FName HitBoxRollDice(TEXT("CityHud_RollDice"));
    const FName HitBoxBuyProperty(TEXT("CityHud_BuyProperty"));
    const FName HitBoxPassProperty(TEXT("CityHud_PassProperty"));
    const FName HitBoxPassPropertyCloseX(TEXT("CityHud_PassPropertyCloseX"));
    const FName HitBoxHostLan(TEXT("CityHud_HostLan"));
    const FName HitBoxStartMatch(TEXT("CityHud_StartMatch"));
    const FName HitBoxReturnToLobby(TEXT("CityHud_ReturnToLobby"));
    const FName HitBoxCameraToggle(TEXT("CityHud_CameraToggle"));
    const FName HitBoxCameraReset(TEXT("CityHud_CameraReset"));
    const FName HitBoxCloseCard(TEXT("CityHud_CloseCard"));
    const FName HitBoxCloseCardX(TEXT("CityHud_CloseCardX"));
    const FName HitBoxUpgradeConfirm(TEXT("CityHud_UpgradeConfirm"));
    const FName HitBoxSellConfirm(TEXT("CityHud_SellConfirm"));
    const FName HitBoxMortgageConfirm(TEXT("CityHud_MortgageConfirm"));
    const FName HitBoxUnmortgageConfirm(TEXT("CityHud_UnmortgageConfirm"));

    FLinearColor SrgbLinear(uint8 R, uint8 G, uint8 B, uint8 A = 255)
    {
        return FLinearColor::FromSRGBColor(FColor(R, G, B, A));
    }

    FLinearColor GetTileGroupColor(int32 TileIndex)
    {
        if (TileIndex < 0)
        {
            return SrgbLinear(56, 114, 178);
        }
        const int32 Side = (TileIndex / 10) % 4;
        switch (Side)
        {
        case 0:  return (TileIndex % 10 < 5) ? SrgbLinear(168, 92, 54)  : SrgbLinear(68, 168, 214);
        case 1:  return (TileIndex % 10 < 5) ? SrgbLinear(208, 64, 140) : SrgbLinear(230, 128, 42);
        case 2:  return (TileIndex % 10 < 5) ? SrgbLinear(216, 54, 48)  : SrgbLinear(224, 176, 40);
        default: return (TileIndex % 10 < 5) ? SrgbLinear(46, 158, 92)  : SrgbLinear(38, 96, 188);
        }
    }

    void FillSolidRect(UCanvas* Canvas, double X, double Y, double W, double H, const FLinearColor& Color)
    {
        if (!Canvas || W <= 0.0 || H <= 0.0)
        {
            return;
        }
        FCanvasTileItem Item(FVector2D(static_cast<float>(X), static_cast<float>(Y)), FVector2D(static_cast<float>(W), static_cast<float>(H)), Color);
        Item.BlendMode = SE_BLEND_Translucent;
        Canvas->DrawItem(Item);
    }

    void DrawCreamCardFrame(UCanvas* Canvas, const CityGames::FRect2D& Rect, const FLinearColor& HeaderColor, double HeaderH)
    {
        if (!Canvas)
        {
            return;
        }
        // Soft drop shadow
        FillSolidRect(Canvas, Rect.X + 7.0, Rect.Y + 9.0, Rect.Width, Rect.Height, FLinearColor(0.02f, 0.04f, 0.08f, 0.42f));
        // Outer warm rim (double-layer card effect)
        FillSolidRect(Canvas, Rect.X - 3.0, Rect.Y - 3.0, Rect.Width + 6.0, Rect.Height + 6.0, SrgbLinear(232, 222, 198, 250));
        // Inner warm cream card body
        FillSolidRect(Canvas, Rect.X, Rect.Y, Rect.Width, Rect.Height, SrgbLinear(252, 248, 238, 252));
        // Top header band
        FillSolidRect(Canvas, Rect.X, Rect.Y, Rect.Width, HeaderH, HeaderColor);
        // Subtle separator below header
        FillSolidRect(Canvas, Rect.X, Rect.Y + HeaderH, Rect.Width, 3.0, SrgbLinear(212, 198, 168, 255));
        // Crisp border lines
        const FLinearColor OuterLine = SrgbLinear(162, 146, 118, 230);
        FillSolidRect(Canvas, Rect.X - 3.0, Rect.Y - 3.0, Rect.Width + 6.0, 2.0, OuterLine);
        FillSolidRect(Canvas, Rect.X - 3.0, Rect.Y + Rect.Height + 1.0, Rect.Width + 6.0, 2.0, OuterLine);
        FillSolidRect(Canvas, Rect.X - 3.0, Rect.Y - 3.0, 2.0, Rect.Height + 6.0, OuterLine);
        FillSolidRect(Canvas, Rect.X + Rect.Width + 1.0, Rect.Y - 3.0, 2.0, Rect.Height + 6.0, OuterLine);
    }

    void DrawUiIconTexture(UCanvas* Canvas, UTexture2D* Tex, double X, double Y, double W, double H)
    {
        if (!Canvas || !Tex || !Tex->GetResource() || W <= 0.0 || H <= 0.0)
        {
            return;
        }
        FCanvasTileItem Item(
            FVector2D(static_cast<float>(X), static_cast<float>(Y)),
            Tex->GetResource(),
            FVector2D(static_cast<float>(W), static_cast<float>(H)),
            FLinearColor::White);
        Item.BlendMode = SE_BLEND_Translucent;
        Canvas->DrawItem(Item);
    }

    CityGames::ENotificationIcon ToSharedNotifIcon(ECityToastKind Kind)
    {
        switch (Kind)
        {
        case ECityToastKind::Dice:       return CityGames::ENotificationIcon::DiceRoll;
        case ECityToastKind::Rent:       return CityGames::ENotificationIcon::Rent;
        case ECityToastKind::Tax:        return CityGames::ENotificationIcon::Tax;
        case ECityToastKind::StartBonus: return CityGames::ENotificationIcon::Buy;
        case ECityToastKind::Jail:       return CityGames::ENotificationIcon::Jail;
        case ECityToastKind::Card:       return CityGames::ENotificationIcon::Chance;
        default:                         return CityGames::ENotificationIcon::Upgrade;
        }
    }

    ECityToastKind FromSharedNotifIcon(CityGames::ENotificationIcon Icon)
    {
        switch (Icon)
        {
        case CityGames::ENotificationIcon::DiceRoll: return ECityToastKind::Dice;
        case CityGames::ENotificationIcon::Rent:     return ECityToastKind::Rent;
        case CityGames::ENotificationIcon::Tax:      return ECityToastKind::Tax;
        case CityGames::ENotificationIcon::Buy:      return ECityToastKind::StartBonus;
        case CityGames::ENotificationIcon::Jail:     return ECityToastKind::Jail;
        case CityGames::ENotificationIcon::Chance:   return ECityToastKind::Card;
        default:                                     return ECityToastKind::Info;
        }
    }

    void DrawIsometricBuildingBadge(UCanvas* Canvas, UFont* Font, const CityGames::FRect2D& Box, ECityBuildingTier Tier, const FLinearColor& AccentColor, int32 TileIndex, UTexture2D* IconTex = nullptr)
    {
        if (!Canvas || Box.Width < 30.0 || Box.Height < 30.0)
        {
            return;
        }
        // Soft sky backdrop panel matching #FBF6EC warm cream modal frame
        FillSolidRect(Canvas, Box.X, Box.Y, Box.Width, Box.Height, SrgbLinear(240, 246, 250, 255));
        if (IconTex && IconTex->GetResource())
        {
            const double Pad = 4.0;
            const double Side = FMath::Min(Box.Width - Pad * 2.0, Box.Height - Pad * 2.0);
            const double Ix = Box.X + (Box.Width - Side) * 0.5;
            const double Iy = Box.Y + (Box.Height - Side) * 0.5;
            DrawUiIconTexture(Canvas, IconTex, Ix, Iy, Side, Side);
            const FLinearColor FrameCol = SrgbLinear(186, 174, 150, 255);
            FillSolidRect(Canvas, Box.X, Box.Y, Box.Width, 2.0, FrameCol);
            FillSolidRect(Canvas, Box.X, Box.Y + Box.Height - 2.0, Box.Width, 2.0, FrameCol);
            FillSolidRect(Canvas, Box.X, Box.Y, 2.0, Box.Height, FrameCol);
            FillSolidRect(Canvas, Box.X + Box.Width - 2.0, Box.Y, 2.0, Box.Height, FrameCol);
            if (TileIndex >= 0 && Font)
            {
                FillSolidRect(Canvas, Box.X + 6.0, Box.Y + 6.0, 38.0, 19.0, AccentColor);
                DrawPanelText(Canvas, Font, FString::Printf(TEXT("#%d"), TileIndex), FLinearColor::White, Box.X + 12.0, Box.Y + 8.0, 30.0, Box.Y + 25.0);
            }
            return;
        }
        FillSolidRect(Canvas, Box.X, Box.Y + Box.Height * 0.62, Box.Width, Box.Height * 0.38, SrgbLinear(186, 212, 188, 255));
        // Frame outline
        const FLinearColor FrameCol = SrgbLinear(186, 174, 150, 255);
        FillSolidRect(Canvas, Box.X, Box.Y, Box.Width, 2.0, FrameCol);
        FillSolidRect(Canvas, Box.X, Box.Y + Box.Height - 2.0, Box.Width, 2.0, FrameCol);
        FillSolidRect(Canvas, Box.X, Box.Y, 2.0, Box.Height, FrameCol);
        FillSolidRect(Canvas, Box.X + Box.Width - 2.0, Box.Y, 2.0, Box.Height, FrameCol);

        const double Cx = Box.X + Box.Width * 0.5;
        const double BaseY = Box.Y + Box.Height * 0.72;
        const double S = FMath::Min(Box.Width, Box.Height) / 110.0;

        // Plinth
        FillSolidRect(Canvas, Cx - 34.0 * S, BaseY, 68.0 * S, 10.0 * S, SrgbLinear(120, 134, 148, 255));
        FillSolidRect(Canvas, Cx - 30.0 * S, BaseY - 4.0 * S, 60.0 * S, 5.0 * S, SrgbLinear(238, 232, 214, 255));

        const int32 Level = static_cast<int32>(Tier);
        if (Level == 0)
        {
            // Arsa: green plot + accent flag
            FillSolidRect(Canvas, Cx - 22.0 * S, BaseY - 10.0 * S, 44.0 * S, 8.0 * S, SrgbLinear(92, 178, 112, 255));
            FillSolidRect(Canvas, Cx - 2.0 * S, BaseY - 38.0 * S, 3.0 * S, 30.0 * S, SrgbLinear(88, 66, 48, 255));
            FillSolidRect(Canvas, Cx + 1.0 * S, BaseY - 38.0 * S, 18.0 * S, 11.0 * S, AccentColor);
        }
        else if (Level == 1)
        {
            // Ev: cozy house + roof
            FillSolidRect(Canvas, Cx - 18.0 * S, BaseY - 26.0 * S, 36.0 * S, 24.0 * S, SrgbLinear(248, 242, 224, 255));
            FillSolidRect(Canvas, Cx - 22.0 * S, BaseY - 34.0 * S, 44.0 * S, 9.0 * S, SrgbLinear(204, 78, 62, 255));
            FillSolidRect(Canvas, Cx - 4.0 * S, BaseY - 14.0 * S, 8.0 * S, 12.0 * S, SrgbLinear(112, 74, 48, 255));
            FillSolidRect(Canvas, Cx - 13.0 * S, BaseY - 20.0 * S, 6.0 * S, 6.0 * S, SrgbLinear(92, 166, 218, 255));
            FillSolidRect(Canvas, Cx + 7.0 * S, BaseY - 20.0 * S, 6.0 * S, 6.0 * S, SrgbLinear(92, 166, 218, 255));
        }
        else if (Level == 2)
        {
            // Apartman: taller two-tone block with windows
            FillSolidRect(Canvas, Cx - 16.0 * S, BaseY - 46.0 * S, 32.0 * S, 44.0 * S, SrgbLinear(224, 232, 242, 255));
            FillSolidRect(Canvas, Cx + 2.0 * S, BaseY - 46.0 * S, 14.0 * S, 44.0 * S, SrgbLinear(182, 198, 216, 255));
            FillSolidRect(Canvas, Cx - 18.0 * S, BaseY - 50.0 * S, 36.0 * S, 5.0 * S, SrgbLinear(56, 104, 162, 255));
            for (int32 r = 0; r < 3; ++r)
            {
                FillSolidRect(Canvas, Cx - 11.0 * S, BaseY - (40.0 - r * 12.0) * S, 6.0 * S, 7.0 * S, SrgbLinear(92, 158, 214, 255));
                FillSolidRect(Canvas, Cx + 5.0 * S, BaseY - (40.0 - r * 12.0) * S, 6.0 * S, 7.0 * S, SrgbLinear(68, 128, 184, 255));
            }
        }
        else if (Level == 3)
        {
            // Site: twin residential towers
            FillSolidRect(Canvas, Cx - 24.0 * S, BaseY - 48.0 * S, 20.0 * S, 46.0 * S, SrgbLinear(246, 216, 168, 255));
            FillSolidRect(Canvas, Cx + 4.0 * S, BaseY - 56.0 * S, 20.0 * S, 54.0 * S, SrgbLinear(228, 188, 130, 255));
            FillSolidRect(Canvas, Cx - 26.0 * S, BaseY - 52.0 * S, 24.0 * S, 5.0 * S, SrgbLinear(198, 112, 42, 255));
            FillSolidRect(Canvas, Cx + 2.0 * S, BaseY - 60.0 * S, 24.0 * S, 5.0 * S, SrgbLinear(176, 94, 34, 255));
        }
        else
        {
            // Gökdelen: gleaming golden-glass landmark tower
            FillSolidRect(Canvas, Cx - 15.0 * S, BaseY - 66.0 * S, 30.0 * S, 64.0 * S, SrgbLinear(104, 170, 224, 255));
            FillSolidRect(Canvas, Cx, BaseY - 66.0 * S, 15.0 * S, 64.0 * S, SrgbLinear(68, 128, 184, 255));
            FillSolidRect(Canvas, Cx - 8.0 * S, BaseY - 76.0 * S, 16.0 * S, 11.0 * S, SrgbLinear(244, 198, 68, 255));
            FillSolidRect(Canvas, Cx - 2.0 * S, BaseY - 88.0 * S, 4.0 * S, 14.0 * S, SrgbLinear(244, 198, 68, 255));
        }

        // Corner tile badge
        if (TileIndex >= 0 && Font)
        {
            const FLinearColor BadgeBg = AccentColor;
            FillSolidRect(Canvas, Box.X + 6.0, Box.Y + 6.0, 38.0, 19.0, BadgeBg);
            DrawPanelText(Canvas, Font, FString::Printf(TEXT("#%d"), TileIndex), FLinearColor::White, Box.X + 12.0, Box.Y + 8.0, 30.0, Box.Y + 25.0);
        }
    }

    FLinearColor GetToastAccentColor(ECityToastKind Kind)
    {
        switch (Kind)
        {
        case ECityToastKind::Dice:       return SrgbLinear(56, 192, 232);
        case ECityToastKind::Rent:       return SrgbLinear(232, 92, 82);
        case ECityToastKind::Tax:        return SrgbLinear(236, 146, 48);
        case ECityToastKind::StartBonus: return SrgbLinear(52, 196, 112);
        case ECityToastKind::Jail:       return SrgbLinear(220, 54, 54);
        case ECityToastKind::Card:       return SrgbLinear(242, 196, 52);
        default:                         return SrgbLinear(132, 174, 224);
        }
    }
}

TArray<FCityPropertyTierRow> ACityHud::BuildPropertyTierRows(int32 PurchasePrice, int32 BaseRent, ECityBuildingTier CurrentTier)
{
    const int32 SafePrice = FMath::Max(10, PurchasePrice);
    const int32 SafeRent = FMath::Max(4, BaseRent);
    const std::array<int, CityGames::BuildingTierCount> BuildCosts = {
        SafePrice,
        FMath::RoundToInt(SafePrice * 0.5),
        FMath::RoundToInt(SafePrice * 0.65),
        FMath::RoundToInt(SafePrice * 0.85),
        FMath::RoundToInt(SafePrice * 1.1)
    };
    const std::array<int, CityGames::BuildingTierCount> RentTable = {
        SafeRent,
        FMath::RoundToInt(SafeRent * 2.5),
        FMath::RoundToInt(SafeRent * 5.2),
        FMath::RoundToInt(SafeRent * 8.8),
        FMath::RoundToInt(SafeRent * 13.5)
    };

    const CityGames::FPropertyCardModel SharedModel = CityGames::BuildPropertyCardModel(
        0,
        "",
        0x2F6FA3u,
        /*OwnerPlayerNumber=*/1,
        static_cast<int>(CurrentTier),
        /*bMortgaged=*/false,
        /*ViewerPlayerNumber=*/1,
        /*ViewerBalance=*/99999,
        BuildCosts,
        RentTable,
        /*bCanBuildMore=*/true,
        /*bIsPendingPurchaseOffer=*/false);

    TArray<FCityPropertyTierRow> Rows;
    Rows.Reserve(CityGames::BuildingTierCount);
    for (int32 i = 0; i < CityGames::BuildingTierCount; ++i)
    {
        const CityGames::FBuildingTierRow& Src = SharedModel.Tiers[static_cast<std::size_t>(i)];
        FCityPropertyTierRow Row;
        Row.Label = FString(UTF8_TO_TCHAR(Src.Label.c_str()));
        Row.BuildCost = Src.BuildCost;
        Row.Rent = Src.RentAtTier;
        Row.SellValue = FMath::RoundToInt(Src.BuildCost * 0.5);
        Row.bIsCurrent = Src.bIsCurrent;
        Row.bIsNext = Src.bIsNextUpgrade;
        Row.bAchieved = Src.bUnlocked;
        Rows.Add(MoveTemp(Row));
    }
    return Rows;
}

FString ACityHud::ResolveUiIconFilePath(const FString& FileName)
{
    return FPaths::Combine(FPaths::ProjectContentDir(), TEXT("UI"), TEXT("Icons"), FileName);
}

FString ACityHud::GetTierIconFileName(ECityBuildingTier Tier)
{
    switch (Tier)
    {
    case ECityBuildingTier::House:      return TEXT("icon_tier1_ev.png");
    case ECityBuildingTier::Apartment:  return TEXT("icon_tier2_apartman.png");
    case ECityBuildingTier::Complex:    return TEXT("icon_tier3_site.png");
    case ECityBuildingTier::Skyscraper: return TEXT("icon_tier4_gokdelen.png");
    case ECityBuildingTier::Land:
    default:                            return TEXT("icon_tier0_arsa.png");
    }
}

FString ACityHud::GetToastIconFileName(ECityToastKind Kind)
{
    switch (Kind)
    {
    case ECityToastKind::Dice:       return TEXT("icon_notif_dice.png");
    case ECityToastKind::Rent:       return TEXT("icon_notif_rent.png");
    case ECityToastKind::Tax:        return TEXT("icon_notif_tax.png");
    case ECityToastKind::StartBonus: return TEXT("icon_notif_buy.png");
    case ECityToastKind::Jail:       return TEXT("icon_notif_jail.png");
    case ECityToastKind::Card:       return TEXT("icon_notif_chance.png");
    default:                         return TEXT("icon_notif_upgrade.png");
    }
}

UTexture2D* ACityHud::GetOrLoadUiIcon(const FString& FileName)
{
    if (FileName.IsEmpty())
    {
        return nullptr;
    }
    if (TObjectPtr<UTexture2D>* Cached = CachedUiIcons.Find(FileName))
    {
        return Cached->Get();
    }
    if (FailedUiIconLoads.Contains(FileName))
    {
        return nullptr;
    }

    const FString FullPath = ResolveUiIconFilePath(FileName);
    if (!FPaths::FileExists(FullPath))
    {
        FailedUiIconLoads.Add(FileName);
        return nullptr;
    }

    UTexture2D* Tex = FImageUtils::ImportFileAsTexture2D(FullPath);
    if (Tex)
    {
        CachedUiIcons.Add(FileName, Tex);
        return Tex;
    }

    FailedUiIconLoads.Add(FileName);
    return nullptr;
}

void ACityHud::ComputeEndScreenLayout(
    int32 ViewportWidth,
    int32 ViewportHeight,
    int32 PlayerCount,
    FBox2D& OutModalRect,
    TArray<FBox2D>& OutRowRects,
    FBox2D& OutReturnBtnRect)
{
    OutRowRects.Reset();
    OutModalRect = FBox2D(EForceInit::ForceInit);
    OutReturnBtnRect = FBox2D(EForceInit::ForceInit);
    if (ViewportWidth <= 0 || ViewportHeight <= 0)
    {
        return;
    }

    const int32 ClampedPlayers = FMath::Clamp(PlayerCount, 0, 5);
    const CityGames::FScreenResolution Res{ ViewportWidth, ViewportHeight };
    const CityGames::FHudLayoutZones Zones = CityGames::ComputeHudLayout(Res);
    const bool bShortViewport = ViewportHeight <= 520;

    CityGames::FRect2D Modal = Zones.ModalDialogZone;
    if (bShortViewport)
    {
        // Expand vertically on short viewports (e.g. 640x420) so all 5 standings fit cleanly above the return button.
        const double TargetW = FMath::Clamp(static_cast<double>(ViewportWidth) * 0.78, 320.0, static_cast<double>(ViewportWidth) - 24.0);
        const double TargetH = FMath::Clamp(static_cast<double>(ViewportHeight) * 0.88, 220.0, static_cast<double>(ViewportHeight) - 20.0);
        Modal.X = (static_cast<double>(ViewportWidth) - TargetW) * 0.5;
        Modal.Y = (static_cast<double>(ViewportHeight) - TargetH) * 0.5;
        Modal.Width = TargetW;
        Modal.Height = TargetH;
    }

    const double Pad = bShortViewport ? 10.0 : (ViewportWidth >= 1600 ? 16.0 : 12.0);
    const double HeaderH = bShortViewport ? 56.0 : (ViewportWidth >= 1600 ? 84.0 : 68.0);
    const double BtnH = bShortViewport ? 28.0 : (ViewportWidth >= 1600 ? 42.0 : 34.0);
    const double BtnGap = bShortViewport ? 8.0 : 12.0;

    const double BtnY = Modal.Y + Modal.Height - Pad - BtnH;
    const double BtnW = FMath::Min(bShortViewport ? 220.0 : 260.0, Modal.Width - Pad * 2.0);
    OutReturnBtnRect = ToBox2D(CityGames::FRect2D{ Modal.X + (Modal.Width - BtnW) * 0.5, BtnY, BtnW, BtnH });

    const double RowsTop = Modal.Y + Pad + HeaderH;
    const double RowsBottom = BtnY - BtnGap;
    const double AvailH = FMath::Max(10.0, RowsBottom - RowsTop);
    const double RowGap = bShortViewport ? 3.0 : 5.0;
    const int32 DividerCount = FMath::Max(1, ClampedPlayers);
    const double RowH = FMath::Clamp((AvailH - RowGap * FMath::Max(0, DividerCount - 1)) / static_cast<double>(DividerCount), 14.0, bShortViewport ? 26.0 : 32.0);

    for (int32 i = 0; i < ClampedPlayers; ++i)
    {
        const double Ry = RowsTop + static_cast<double>(i) * (RowH + RowGap);
        OutRowRects.Add(ToBox2D(CityGames::FRect2D{ Modal.X + Pad, Ry, Modal.Width - Pad * 2.0, RowH }));
    }

    OutModalRect = ToBox2D(Modal);
}

FBox2D ACityHud::ComputeCameraToggleRect(int32 ViewportWidth, int32 ViewportHeight)
{
    if (ViewportWidth <= 0 || ViewportHeight <= 0)
    {
        return FBox2D(EForceInit::ForceInit);
    }
    const bool bCompact = ViewportWidth < 900;
    if (bCompact)
    {
        // Place neatly in the empty middle strip right below the narrow top ActionPanel (never overlaps player cards).
        const double W = 128.0;
        const double H = 26.0;
        const double TopY = 0.20 * static_cast<double>(ViewportHeight) + 6.0;
        const double RightEdge = static_cast<double>(ViewportWidth) - 16.0;
        return ToBox2D(CityGames::FRect2D{ RightEdge - W - 82.0, TopY, W, H });
    }
    const double W = 156.0;
    const double H = 28.0;
    const double RightEdge = static_cast<double>(ViewportWidth) - 14.0;
    const double Y = ComputeCornerPlayerCardRects(ViewportWidth, ViewportHeight, 2)[1].Max.Y + 8.0;
    return ToBox2D(CityGames::FRect2D{ RightEdge - W - 78.0, Y, W, H });
}

FBox2D ACityHud::ComputeCameraResetRect(int32 ViewportWidth, int32 ViewportHeight)
{
    if (ViewportWidth <= 0 || ViewportHeight <= 0)
    {
        return FBox2D(EForceInit::ForceInit);
    }
    const bool bCompact = ViewportWidth < 900;
    if (bCompact)
    {
        const double W = 76.0;
        const double H = 26.0;
        const double TopY = 0.20 * static_cast<double>(ViewportHeight) + 6.0;
        const double RightEdge = static_cast<double>(ViewportWidth) - 16.0;
        return ToBox2D(CityGames::FRect2D{ RightEdge - W, TopY, W, H });
    }
    const double W = 72.0;
    const double H = 28.0;
    const double RightEdge = static_cast<double>(ViewportWidth) - 14.0;
    const double Y = ComputeCornerPlayerCardRects(ViewportWidth, ViewportHeight, 2)[1].Max.Y + 8.0;
    return ToBox2D(CityGames::FRect2D{ RightEdge - W, Y, W, H });
}

FString ACityHud::GetToastText(int32 Index) const
{
    return ActiveToasts.IsValidIndex(Index) ? ActiveToasts[Index].Text : FString();
}

void ACityHud::OpenUpgradeModal(
    int32 TileIndex,
    const FString& TileName,
    ECityBuildingTier CurrentTier,
    int32 NextCost,
    int32 CurrentRent,
    int32 NextRent,
    int32 SellValue,
    bool bCanUpgrade)
{
    CloseRentModal();
    bPurchaseModalOpen = false;
    ActiveOffer = FCityPendingOffer();

    ActiveCardModel = FCityActiveCardModel();
    ActiveCardModel.Kind = ECityCardModalKind::Upgrade;
    ActiveCardModel.TileIndex = TileIndex;
    ActiveCardModel.Title = TileName;
    ActiveCardModel.Subtitle = TEXT("BİNA YÜKSELTME");
    ActiveCardModel.CurrentTier = CurrentTier;
    ActiveCardModel.NextUpgradeCost = NextCost;
    ActiveCardModel.CurrentRent = CurrentRent;
    ActiveCardModel.NextRent = NextRent;
    ActiveCardModel.SellValue = SellValue;
    ActiveCardModel.bCanUpgrade = bCanUpgrade;
    ActiveCardModel.TierRows = BuildPropertyTierRows(FMath::Max(60, NextCost * 2), FMath::Max(10, CurrentRent / FMath::Max(1, static_cast<int32>(CurrentTier) + 1)), CurrentTier);
    const int32 CurIdx = static_cast<int32>(CurrentTier);
    if (ActiveCardModel.TierRows.IsValidIndex(CurIdx))
    {
        ActiveCardModel.TierRows[CurIdx].Rent = CurrentRent;
    }
    if (ActiveCardModel.TierRows.IsValidIndex(CurIdx + 1))
    {
        ActiveCardModel.TierRows[CurIdx + 1].BuildCost = NextCost;
        ActiveCardModel.TierRows[CurIdx + 1].Rent = NextRent;
    }
}

void ACityHud::OpenSellMortgageModal(
    int32 TileIndex,
    const FString& TileName,
    ECityBuildingTier CurrentTier,
    int32 SellValue,
    int32 MortgageValue,
    bool bMortgaged,
    bool bCanSell,
    bool bCanMortgage,
    bool bCanUnmortgage)
{
    CloseRentModal();
    bPurchaseModalOpen = false;
    ActiveOffer = FCityPendingOffer();

    ActiveCardModel = FCityActiveCardModel();
    ActiveCardModel.Kind = ECityCardModalKind::SellMortgage;
    ActiveCardModel.TileIndex = TileIndex;
    ActiveCardModel.Title = TileName;
    ActiveCardModel.Subtitle = bMortgaged ? TEXT("İPOTEK YÖNETİMİ") : TEXT("MÜLK SATIŞ / İPOTEK");
    ActiveCardModel.CurrentTier = CurrentTier;
    ActiveCardModel.SellValue = SellValue;
    ActiveCardModel.MortgageValue = MortgageValue;
    ActiveCardModel.bMortgaged = bMortgaged;
    ActiveCardModel.bCanSell = bCanSell;
    ActiveCardModel.bCanMortgage = bCanMortgage;
    ActiveCardModel.bCanUnmortgage = bCanUnmortgage;
}

void ACityHud::OpenChanceCardModal(const FString& Title, const FString& Body, bool bIsCommunityChest)
{
    CloseRentModal();
    bPurchaseModalOpen = false;
    ActiveOffer = FCityPendingOffer();

    SharedEventCard.Show(
        std::string(TCHAR_TO_UTF8(*Title)),
        std::string(TCHAR_TO_UTF8(*Body)),
        CityGames::ENotificationIcon::Chance,
        0,
        10.0f);

    ActiveCardModel = FCityActiveCardModel();
    ActiveCardModel.Kind = ECityCardModalKind::ChanceCard;
    ActiveCardModel.Title = FString(UTF8_TO_TCHAR(SharedEventCard.Title.c_str()));
    ActiveCardModel.Subtitle = bIsCommunityChest ? TEXT("KAMU FONU") : TEXT("ŞANS KARTI");
    ActiveCardModel.CardBody = FString(UTF8_TO_TCHAR(SharedEventCard.Description.c_str()));
    ActiveCardModel.bIsCommunityChest = bIsCommunityChest;
    ActiveCardModel.OpenedAtWorldTime = GetWorld() ? GetWorld()->GetTimeSeconds() : -1.0;
}

void ACityHud::CloseCardModal()
{
    SharedEventCard.Dismiss();
    ActiveCardModel = FCityActiveCardModel();
}

void ACityHud::ResetTransientHudObservers()
{
    TradeDraft = {};
    bTradeComposerOpen = false;
    TradeTileCursor[0] = TradeTileCursor[1] = INDEX_NONE;
    bOwnedAssetsOpen = false;
    ManagedTileIndex = INDEX_NONE;
    InspectedTileIndex = INDEX_NONE;
    bShowMatchAnalytics = false;
    FMemory::Memzero(DiceHistogram);
    ObservedRent = ObservedTax = ObservedTiles = 0;
    ObservedBuildings = ObservedLargestRent = 0;
    ObservedRentPayer = ObservedRentReceiver = INDEX_NONE;
    CloseCardModal();
    SharedToastQueue.Clear();
    ActiveToasts.Empty();
    LastToastTickWorldTime = -1.0;
    LastObservedDieTurn = -1;
    LastObservedDie1 = 0;
    LastObservedDie2 = 0;
    LastObservedVisualEventSeq = 0;
    LastObservedBanner.Empty();
}

void ACityHud::SyncActiveToastsFromShared()
{
    const auto& Items = SharedToastQueue.GetActive();
    ActiveToasts.Reset(static_cast<int32>(Items.size()));
    // Present newest toast first at top-center while SharedToastQueue keeps FIFO eviction up to MaxToastNotifications (4).
    for (int32 i = static_cast<int32>(Items.size()) - 1; i >= 0; --i)
    {
        const CityGames::FToastNotification& Src = Items[static_cast<std::size_t>(i)];
        FCityToastMessage Dst;
        Dst.Text = FString(UTF8_TO_TCHAR(Src.Text.c_str()));
        Dst.Kind = FromSharedNotifIcon(Src.Icon);
        Dst.RemainingSec = static_cast<double>(Src.RemainingSeconds);
        Dst.DurationSec = static_cast<double>(Src.TotalDuration);
        ActiveToasts.Add(MoveTemp(Dst));
    }
}

void ACityHud::PushToastNotification(const FString& Text, ECityToastKind Kind, double DurationSec)
{
    if (Text.IsEmpty())
    {
        return;
    }
    const double CleanDur = FMath::IsFinite(DurationSec) ? DurationSec : 2.8;
    const float SafeDur = static_cast<float>(FMath::Clamp(CleanDur, 0.5, 12.0));
    SharedToastQueue.Push(ToSharedNotifIcon(Kind), std::string(TCHAR_TO_UTF8(*Text)), 0, SafeDur);
    SyncActiveToastsFromShared();
}

void ACityHud::TickToasts(double DeltaTime)
{
    if (!FMath::IsFinite(DeltaTime) || DeltaTime < 0.0)
    {
        return;
    }
    SharedToastQueue.Tick(static_cast<float>(DeltaTime));
    SyncActiveToastsFromShared();
}

TArray<FBox2D> ACityHud::ComputeCornerPlayerCardRects(int32 ViewportWidth, int32 ViewportHeight, int32 PlayerCount)
{
    TArray<FBox2D> Cards;
    if (ViewportWidth <= 0 || ViewportHeight <= 0)
    {
        return Cards;
    }

    const int32 ClampedCount = FMath::Clamp(PlayerCount, 1, 5);
    const CityGames::FScreenResolution Res{ViewportWidth, ViewportHeight};
    const CityGames::FHudLayoutZones Zones = CityGames::ComputeHudLayout(Res);
    const double W = static_cast<double>(ViewportWidth);
    const double H = static_cast<double>(ViewportHeight);
    const double SideSpaceLeft = Zones.BoardOuter.X;
    const bool bWide = SideSpaceLeft > 120.0;

    if (bWide)
    {
        const double PadX = FMath::Clamp(SideSpaceLeft * 0.08, 8.0, 24.0);
        const double CardW = FMath::Min(208.0, SideSpaceLeft - 2.0 * PadX);
        const double RightX = W - PadX - CardW;
        const double BoardY = Zones.BoardOuter.Y;
        const double BoardH = Zones.BoardOuter.Height;
        const double CardH = FMath::Clamp(BoardH * 0.14, 68.0, 95.0);

        const CityGames::FRect2D Slots[5] = {
            { PadX,   BoardY,                          CardW, CardH }, // 0: Top-Left
            { RightX, BoardY,                          CardW, CardH }, // 1: Top-Right
            { PadX,   BoardY + BoardH - CardH,         CardW, CardH }, // 2: Bottom-Left
            { RightX, BoardY + BoardH - CardH,         CardW, CardH }, // 3: Bottom-Right
            { RightX, BoardY + (BoardH - CardH) * 0.5, CardW, CardH }  // 4: Middle-Right (5th external slot)
        };
        for (int32 i = 0; i < ClampedCount; ++i)
        {
            Cards.Add(ToBox2D(Slots[i]));
        }
    }
    else
    {
        const double PadX = 0.04 * W;
        const double PadY = 0.02 * H;
        const double GapSmall = FMath::Max(4.0, 0.008 * H);
        const double UsableW = W - 2.0 * PadX;
        const double HalfW = FMath::Min(214.0, UsableW * 0.25);
        const double TopBandH = 0.18 * H;
        const double TopCardH = FMath::Min(64.0, TopBandH * 0.54);
        const double BottomY = Zones.PlayerListPanel.Y;
        const double BottomBandH = Zones.PlayerListPanel.Height;
        const double BotCardH = FMath::Min(64.0, ClampedCount >= 5 ? (BottomBandH - GapSmall) * 0.5 : BottomBandH);
        const double FifthW = HalfW;

        const CityGames::FRect2D Slots[5] = {
            { PadX,                                PadY,                        HalfW,  TopCardH }, // 0: Top-Left
            { W - PadX - HalfW,                 PadY,                        HalfW,  TopCardH }, // 1: Top-Right
            { PadX,                                BottomY,                     HalfW,  BotCardH }, // 2: Bottom-Left
            { W - PadX - HalfW,                 BottomY,                     HalfW,  BotCardH }, // 3: Bottom-Right
            { PadX + (UsableW - FifthW) * 0.5,     BottomY + BotCardH + GapSmall, FifthW, BotCardH } // 4: Lower centered external slot
        };
        for (int32 i = 0; i < ClampedCount; ++i)
        {
            Cards.Add(ToBox2D(Slots[i]));
        }
    }

    return Cards;
}

FBox2D ACityHud::ComputeActionPanelRect(int32 ViewportWidth, int32 ViewportHeight)
{
    if (ViewportWidth <= 0 || ViewportHeight <= 0)
    {
        return FBox2D(EForceInit::ForceInit);
    }

    const CityGames::FScreenResolution Res{ViewportWidth, ViewportHeight};
    const CityGames::FHudLayoutZones Zones = CityGames::ComputeHudLayout(Res);
    const double W = static_cast<double>(ViewportWidth);
    const double H = static_cast<double>(ViewportHeight);
    const double SideSpaceLeft = Zones.BoardOuter.X;
    if (SideSpaceLeft > 120.0)
    {
        const double PadX = FMath::Clamp(SideSpaceLeft * 0.08, 8.0, 24.0);
        const double PanelW = SideSpaceLeft - 2.0 * PadX;
        const double BoardY = Zones.BoardOuter.Y;
        const double BoardH = Zones.BoardOuter.Height;
        const double CardH = FMath::Clamp(BoardH * 0.14, 68.0, 95.0);
        const double GapY = FMath::Max(10.0, BoardH * 0.03);
        const double Y = BoardY + CardH + GapY;
        const double PanelH = BoardH - 2.0 * (CardH + GapY);
        return ToBox2D(CityGames::FRect2D{ PadX, Y, PanelW, PanelH });
    }
    else
    {
        const double PadX = 0.04 * W;
        const double PadY = 0.02 * H;
        const double GapSmall = FMath::Max(4.0, 0.008 * H);
        const double UsableW = W - 2.0 * PadX;
        const double TopBandH = 0.18 * H;
        const double TopCardH = TopBandH * 0.54;
        const double Y = PadY + TopCardH + GapSmall;
        const double PanelH = TopBandH - TopCardH - GapSmall;
        return ToBox2D(CityGames::FRect2D{ PadX, Y, UsableW, PanelH });
    }
}

bool ACityHud::VerifyCornerPlayerCardsLayout(int32 ViewportWidth, int32 ViewportHeight, int32 PlayerCount) const
{
    if (ViewportWidth <= 0 || ViewportHeight <= 0 || PlayerCount < 1 || PlayerCount > 5)
    {
        return false;
    }

    const CityGames::FScreenResolution Res{ViewportWidth, ViewportHeight};
    const CityGames::FHudLayoutZones Zones = CityGames::ComputeHudLayout(Res);
    const TArray<FBox2D> Cards = ComputeCornerPlayerCardRects(ViewportWidth, ViewportHeight, PlayerCount);
    const CityGames::FRect2D ActionRect = FromBox2D(ComputeActionPanelRect(ViewportWidth, ViewportHeight));

    if (Cards.Num() != PlayerCount)
    {
        return false;
    }
    if (!CityGames::RectInsideScreen(ActionRect, Res) || CityGames::RectsOverlap(ActionRect, Zones.BoardOuter))
    {
        return false;
    }

    for (int32 i = 0; i < Cards.Num(); ++i)
    {
        const CityGames::FRect2D Ci = FromBox2D(Cards[i]);
        if (!CityGames::RectInsideScreen(Ci, Res) ||
            CityGames::RectsOverlap(Ci, Zones.BoardOuter) ||
            CityGames::RectsOverlap(Ci, ActionRect))
        {
            return false;
        }
        for (int32 j = i + 1; j < Cards.Num(); ++j)
        {
            if (CityGames::RectsOverlap(Ci, FromBox2D(Cards[j])))
            {
                return false;
            }
        }
    }
    return true;
}

void ACityHud::NotifyHitBoxBeginCursorOver(FName BoxName)
{
    Super::NotifyHitBoxBeginCursorOver(BoxName);
    HoveredHitBoxName = BoxName;
}

void ACityHud::NotifyHitBoxEndCursorOver(FName BoxName)
{
    Super::NotifyHitBoxEndCursorOver(BoxName);
    if (HoveredHitBoxName == BoxName)
    {
        HoveredHitBoxName = NAME_None;
    }
}

void ACityHud::NotifyHitBoxClick(FName BoxName)
{
    Super::NotifyHitBoxClick(BoxName);
    HandleHudButtonClick(BoxName);
}

bool ACityHud::HandleHudButtonClick(FName BoxName)
{
    ACityPlayerController* Controller = Cast<ACityPlayerController>(GetOwningPlayerController());
    if (!Controller)
    {
        return false;
    }

    auto TryAcquireMonopolyRpcSlot = [this]() -> bool
    {
        const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : -1.0;
        if (Now >= 0.0 && LastMonopolyRpcWorldTime >= 0.0 && (Now - LastMonopolyRpcWorldTime) < 0.35)
        {
            return false;
        }
        LastMonopolyRpcWorldTime = Now;
        return true;
    };

    if (const auto* Action = ContextActions.Find(BoxName))
    {
        if (!TryAcquireMonopolyRpcSlot())
        {
            return false;
        }
        (*Action)(*Controller);
        return true;
    }

    if (BoxName == HitBoxRollDice)
    {
        return Controller->TriggerRollAction();
    }
    if (BoxName == HitBoxBuyProperty)
    {
        if (ActiveMonopolySnapshot.bActive)
        {
            if (!ActiveMonopolySnapshot.LocalActions.bCanBuyPendingTile || !TryAcquireMonopolyRpcSlot())
            {
                return false;
            }
            Controller->ServerMonopolyPurchaseDecision(true);
            return true;
        }
        return Controller->TriggerBuyAction();
    }
    if (BoxName == HitBoxPassProperty || BoxName == HitBoxPassPropertyCloseX)
    {
        if (ActiveMonopolySnapshot.bActive)
        {
            if (!ActiveMonopolySnapshot.LocalActions.bCanPassPendingTile || !TryAcquireMonopolyRpcSlot())
            {
                return false;
            }
            Controller->ServerMonopolyPurchaseDecision(false);
            return true;
        }
        return Controller->TriggerPassAction();
    }
    if (BoxName == HitBoxHostLan)
    {
        return Controller->TriggerHostLanAction();
    }
    if (BoxName == HitBoxStartMatch)
    {
        return Controller->TriggerStartLanMatchAction();
    }
    if (BoxName == HitBoxReturnToLobby)
    {
        return Controller->TriggerReturnToLobbyAction();
    }
    if (BoxName == HitBoxCameraToggle)
    {
        if (ABoardGenerator* Board = Cast<ABoardGenerator>(UGameplayStatics::GetActorOfClass(GetWorld(), ABoardGenerator::StaticClass())))
        {
            const ECityCameraMode Mode = Board->ToggleCameraMode();
            PushToastNotification(
                Mode == ECityCameraMode::FreeOrbit ? TEXT("Kamera: Serbest Döndürme (Sağ tık sürükle / Tekerlek)") : TEXT("Kamera: Sabit İzometrik"),
                ECityToastKind::Info,
                2.8);
            return true;
        }
        return false;
    }
    if (BoxName == HitBoxCameraReset)
    {
        if (ABoardGenerator* Board = Cast<ABoardGenerator>(UGameplayStatics::GetActorOfClass(GetWorld(), ABoardGenerator::StaticClass())))
        {
            Board->ResetCameraToIsometric();
            PushToastNotification(TEXT("Kamera sıfırlandı: Sabit İzometrik"), ECityToastKind::Info, 2.2);
            return true;
        }
        return false;
    }
    if (BoxName == HitBoxCloseCard || BoxName == HitBoxCloseCardX)
    {
        CloseCardModal();
        return true;
    }
    if (BoxName == HitBoxUpgradeConfirm && ActiveCardModel.Kind == ECityCardModalKind::Upgrade && ActiveCardModel.bCanUpgrade && ActiveCardModel.TileIndex >= 0)
    {
        if (!TryAcquireMonopolyRpcSlot())
        {
            return false;
        }
        Controller->ServerMonopolyBuildProperty(ActiveCardModel.TileIndex);
        CloseCardModal();
        return true;
    }
    if (BoxName == HitBoxSellConfirm && ActiveCardModel.Kind == ECityCardModalKind::SellMortgage && ActiveCardModel.bCanSell && ActiveCardModel.TileIndex >= 0)
    {
        if (!TryAcquireMonopolyRpcSlot())
        {
            return false;
        }
        Controller->ServerMonopolySellPropertyToBank(ActiveCardModel.TileIndex);
        CloseCardModal();
        return true;
    }
    if (BoxName == HitBoxMortgageConfirm && ActiveCardModel.Kind == ECityCardModalKind::SellMortgage && ActiveCardModel.bCanMortgage && ActiveCardModel.TileIndex >= 0)
    {
        if (!TryAcquireMonopolyRpcSlot())
        {
            return false;
        }
        Controller->ServerMonopolyMortgageProperty(ActiveCardModel.TileIndex);
        CloseCardModal();
        return true;
    }
    if (BoxName == HitBoxUnmortgageConfirm && ActiveCardModel.Kind == ECityCardModalKind::SellMortgage && ActiveCardModel.bMortgaged && ActiveCardModel.bCanUnmortgage && ActiveCardModel.TileIndex >= 0)
    {
        if (!TryAcquireMonopolyRpcSlot())
        {
            return false;
        }
        Controller->ServerMonopolyUnmortgageProperty(ActiveCardModel.TileIndex);
        CloseCardModal();
        return true;
    }
    return false;
}

void ACityHud::SyncFromGameState()
{
    UWorld* World = GetWorld();
    const ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
    if (!GS)
    {
        return;
    }

    if (GS->bMonopolyModeActive)
    {
        int32 ViewerId = -1;
        if (const ACityPlayerController* PC = Cast<ACityPlayerController>(GetOwningPlayerController()))
        {
            ViewerId = PC->GetEffectiveCityPlayerId();
        }
        LocalPlayerId = ViewerId;
        ApplyMonopolySnapshot(GS->BuildLocalMonopolyHudSnapshot(ViewerId));
        if (GS->MonopolySnapshot.Phase == ECityMatchPhase::Lobby || GS->MonopolySnapshot.Phase == ECityMatchPhase::Finished)
        {
            CloseCardModal();
        }
        for (const FCityMonopolyVisualEvent& Ev : GS->RecentVisualEvents)
        {
            if (Ev.Seq > 0 && Ev.Seq < LastObservedVisualEventSeq)
            {
                ResetTransientHudObservers();
            }
            if (Ev.Seq <= LastObservedVisualEventSeq)
            {
                continue;
            }
            if (Ev.Kind == ECityMonopolyVisualEventKind::MatchStarted)
            {
                ResetTransientHudObservers();
                LastObservedVisualEventSeq = Ev.Seq;
                continue;
            }
            LastObservedVisualEventSeq = Ev.Seq;
            switch (Ev.Kind)
            {
            case ECityMonopolyVisualEventKind::CardDrawn:
            {
                LastCardDrawnBanner = Ev.Message;
                PushToastNotification(FString::Printf(TEXT("Kart: %s"), *Ev.Message), ECityToastKind::Card, 4.0);
                const auto Matches = [&Ev](const CityGames::FCardDefinition& Card)
                {
                    return Card.CardId == Ev.CardId && Ev.Message == UTF8_TO_TCHAR(Card.Title.data());
                };
                const auto Community = std::find_if(CityGames::DefaultCommunityCards.begin(), CityGames::DefaultCommunityCards.end(), Matches);
                const auto Chance = std::find_if(CityGames::DefaultChanceCards.begin(), CityGames::DefaultChanceCards.end(), Matches);
                const bool bCommunity = Community != CityGames::DefaultCommunityCards.end();
                const CityGames::FCardDefinition* Definition = bCommunity ? &*Community
                    : (Chance != CityGames::DefaultChanceCards.end() ? &*Chance : nullptr);
                OpenChanceCardModal(Ev.Message, Definition ? FString(UTF8_TO_TCHAR(Definition->Description.data())) : Ev.Message, bCommunity);
                if (Ev.Amount != 0)
                {
                    ActiveCardModel.EffectLabel = FString::Printf(TEXT("%+d TL"), Ev.Amount);
                    ActiveCardModel.EffectColor = Ev.Amount > 0 ? SrgbLinear(32, 118, 76) : SrgbLinear(162, 52, 43);
                }
                else if (Definition && Definition->Effect == CityGames::ECardEffectType::GoToJail)
                {
                    ActiveCardModel.EffectLabel = TEXT("Hapishaneye Git");
                    ActiveCardModel.EffectColor = SrgbLinear(162, 52, 43);
                }
                else if (Definition && (Definition->Effect == CityGames::ECardEffectType::AdvanceToTile ||
                    Definition->Effect == CityGames::ECardEffectType::AdvanceToNearestGroup ||
                    Definition->Effect == CityGames::ECardEffectType::MoveSteps))
                {
                    ActiveCardModel.EffectLabel = TEXT("Hareket");
                    ActiveCardModel.EffectColor = SrgbLinear(104, 64, 147);
                }
                break;
            }
            case ECityMonopolyVisualEventKind::PropertyPurchased:
                PushToastNotification(Ev.Message.IsEmpty() ? TEXT("Mülk satın alındı") : Ev.Message, ECityToastKind::Info, 3.4);
                break;
            case ECityMonopolyVisualEventKind::BuildingConstructed:
                ++ObservedBuildings;
                PushToastNotification(Ev.Message.IsEmpty() ? TEXT("Bina inşa edildi") : Ev.Message, ECityToastKind::Info, 3.4);
                break;
            case ECityMonopolyVisualEventKind::RentPaid:
                ObservedRent += Ev.Amount;
                if (Ev.Amount > ObservedLargestRent)
                {
                    ObservedLargestRent = Ev.Amount;
                    ObservedRentPayer = Ev.PrimaryPlayerId;
                    ObservedRentReceiver = Ev.SecondaryPlayerId;
                }
                PushToastNotification(FString::Printf(TEXT("Kira ödendi: -%d TL"), Ev.Amount), ECityToastKind::Rent, 3.6);
                break;
            case ECityMonopolyVisualEventKind::TaxPaid:
                ObservedTax += Ev.Amount;
                PushToastNotification(FString::Printf(TEXT("Vergi: -%d TL"), Ev.Amount), ECityToastKind::Tax, 3.6);
                break;
            case ECityMonopolyVisualEventKind::PassedStart:
                PushToastNotification(TEXT("Başlangıçtan geçildi: +200 TL"), ECityToastKind::StartBonus, 3.4);
                break;
            case ECityMonopolyVisualEventKind::PlayerJailed:
                PushToastNotification(TEXT("Hapse gönderildi!"), ECityToastKind::Jail, 3.6);
                break;
            case ECityMonopolyVisualEventKind::PawnMoved:
                ObservedTiles += FMath::Abs(static_cast<int64>(Ev.Amount));
                if (Ev.Amount >= 2 && Ev.Amount <= 12)
                {
                    ++DiceHistogram[Ev.Amount];
                }
                break;
            default:
                break;
            }
        }
        return;
    }

    if (GS->MatchPhase == ECityMatchPhase::InGame &&
        (LastObservedMatchPhase != ECityMatchPhase::InGame || GS->CompletedTurns < LastObservedDieTurn))
    {
        const bool bKeepOpeningCard = LastObservedMatchPhase != ECityMatchPhase::InGame &&
            ActiveCardModel.Kind == ECityCardModalKind::ChanceCard;
        const FCityActiveCardModel InitialCard = ActiveCardModel;
        TArray<FCityToastMessage> OpeningToasts;
        if (bKeepOpeningCard)
        {
            OpeningToasts = MoveTemp(ActiveToasts);
        }
        ResetTransientHudObservers();
        if (bKeepOpeningCard)
        {
            ActiveCardModel = InitialCard;
            ActiveToasts = MoveTemp(OpeningToasts);
        }
    }
    LastObservedMatchPhase = GS->MatchPhase;

    if (GS->MatchPhase == ECityMatchPhase::MainMenu)
    {
        if (bShowEndScreen || bPurchaseModalOpen || bRentModalOpen || EndReason != ECityEndReason::Ongoing || SortedStandings.Num() > 0)
        {
            TriggerReturnToMainMenu();
            LastSyncedStateHash = 0;
        }
        return;
    }

    if (bRentModalOpen && RentModalExpireWorldTime > 0.0 && World->GetTimeSeconds() >= RentModalExpireWorldTime)
    {
        CloseRentModal();
    }

    ActivePlayerId = GS->ActivePlayerId;
    LastServerDie1 = GS->LastDie1;
    LastServerDie2 = GS->LastDie2;

    if (const ACityPlayerController* PC = Cast<ACityPlayerController>(GetOwningPlayerController()))
    {
        LocalPlayerId = PC->GetEffectiveCityPlayerId();
        bRollButtonEnabled = PC->CanLocalPlayerRoll(GS);
    }

    uint32 StateHash = GetTypeHash(static_cast<uint8>(GS->MatchPhase));
    StateHash = HashCombine(StateHash, GetTypeHash(static_cast<uint8>(GS->EndReason)));
    StateHash = HashCombine(StateHash, GetTypeHash(GS->WinnerPlayerId));
    StateHash = HashCombine(StateHash, GetTypeHash(GS->ActivePlayerId));
    StateHash = HashCombine(StateHash, GetTypeHash(GS->CompletedTurns));
    StateHash = HashCombine(StateHash, GetTypeHash(GS->LastDie1));
    StateHash = HashCombine(StateHash, GetTypeHash(GS->LastDie2));
    StateHash = HashCombine(StateHash, GetTypeHash(GS->PendingOffer.bVisible ? 1 : 0));
    StateHash = HashCombine(StateHash, GetTypeHash(GS->PendingOffer.TileIndex));
    StateHash = HashCombine(StateHash, GetTypeHash(GS->LastStatusBanner));
    for (const FCityPlayerSummary& Summary : GS->PlayerSummaries)
    {
        StateHash = HashCombine(StateHash, GetTypeHash(Summary.PlayerId));
        StateHash = HashCombine(StateHash, GetTypeHash(Summary.DisplayName));
        StateHash = HashCombine(StateHash, GetTypeHash(Summary.TileIndex));
        StateHash = HashCombine(StateHash, GetTypeHash(Summary.Balance));
        StateHash = HashCombine(StateHash, GetTypeHash(Summary.OwnedPropertyCount));
        StateHash = HashCombine(StateHash, GetTypeHash(Summary.PropertyValue));
        StateHash = HashCombine(StateHash, GetTypeHash(Summary.NetWorth));
        StateHash = HashCombine(StateHash, GetTypeHash(Summary.bDisconnected ? 1 : 0));
        StateHash = HashCombine(StateHash, GetTypeHash(Summary.bBankrupt ? 1 : 0));
        StateHash = HashCombine(StateHash, GetTypeHash(Summary.bIsActiveTurn ? 1 : 0));
    }

    if (GS->MatchPhase == ECityMatchPhase::Finished)
    {
        if (!bShowEndScreen || EndReason != GS->EndReason || StateHash != LastSyncedStateHash || SortedStandings.Num() != GS->PlayerSummaries.Num())
        {
            LastSyncedStateHash = StateHash;
            ApplyEndGameSnapshot(GS->EndReason, GS->PlayerSummaries);
        }
        return;
    }

    if (bShowEndScreen || EndReason != ECityEndReason::Ongoing)
    {
        bShowEndScreen = false;
        bReturnToMenuEnabled = false;
        EndReason = ECityEndReason::Ongoing;
        WinnerPlayerId = -1;
        LastSyncedStateHash = 0;
    }

    if (StateHash != LastSyncedStateHash || SortedStandings.Num() != GS->PlayerSummaries.Num())
    {
        LastSyncedStateHash = StateHash;
        SortedStandings = GS->PlayerSummaries;
        BannerMessage = GS->LastStatusBanner;

        if (GS->LastDie1 >= 1 && GS->LastDie1 <= 6 && GS->LastDie2 >= 1 && GS->LastDie2 <= 6 &&
            (GS->CompletedTurns != LastObservedDieTurn || GS->LastDie1 != LastObservedDie1 || GS->LastDie2 != LastObservedDie2))
        {
            LastObservedDieTurn = GS->CompletedTurns;
            LastObservedDie1 = GS->LastDie1;
            LastObservedDie2 = GS->LastDie2;
            PushToastNotification(
                FString::Printf(TEXT("Zar: %d + %d = %d"), GS->LastDie1, GS->LastDie2, GS->LastDie1 + GS->LastDie2),
                ECityToastKind::Dice,
                3.2);
        }

        if (!BannerMessage.IsEmpty() && BannerMessage != LastObservedBanner)
        {
            LastObservedBanner = BannerMessage;
            if (BannerMessage.Contains(TEXT("+200")) || BannerMessage.Contains(TEXT("Başlangıç"), ESearchCase::IgnoreCase) || BannerMessage.Contains(TEXT("Baslangic"), ESearchCase::IgnoreCase))
            {
                PushToastNotification(BannerMessage, ECityToastKind::StartBonus, 3.6);
            }
            else if (BannerMessage.Contains(TEXT("kira"), ESearchCase::IgnoreCase))
            {
                PushToastNotification(BannerMessage, ECityToastKind::Rent, 3.5);
            }
            else if (BannerMessage.Contains(TEXT("vergi"), ESearchCase::IgnoreCase))
            {
                PushToastNotification(BannerMessage, ECityToastKind::Tax, 3.5);
            }
            else if (BannerMessage.Contains(TEXT("hapis"), ESearchCase::IgnoreCase))
            {
                PushToastNotification(BannerMessage, ECityToastKind::Jail, 3.5);
            }
        }
    }

    const bool bIsLocalPlayersTurn = (LocalPlayerId >= 0 && LocalPlayerId == ActivePlayerId);
    if (GS->PendingOffer.bVisible && bIsLocalPlayersTurn)
    {
        OpenPurchaseModal(GS->PendingOffer);
    }
    else if (bPurchaseModalOpen)
    {
        bPurchaseModalOpen = false;
        ActiveOffer = FCityPendingOffer();
    }
}

void ACityHud::ApplyMonopolySnapshot(const FCityMonopolyHudSnapshot& Snapshot)
{
    ActiveMonopolySnapshot = Snapshot;
    ActivePlayerId = Snapshot.ActivePlayerId;
    LastServerDie1 = Snapshot.LastDie1;
    LastServerDie2 = Snapshot.LastDie2;
    BannerMessage = Snapshot.LastBanner;

    bRollButtonEnabled = Snapshot.LocalActions.bCanRoll;
    bPurchaseModalOpen = Snapshot.LocalActions.bCanBuyPendingTile || Snapshot.LocalActions.bCanPassPendingTile;

    SortedStandings.Reset(Snapshot.Players.Num());
    for (const FCityMonopolyPlayerState& P : Snapshot.Players)
    {
        FCityPlayerSummary S;
        S.PlayerId = P.PlayerId;
        S.PlayerNumber = P.PlayerNumber;
        S.DisplayName = P.DisplayName;
        S.TileIndex = P.TileIndex;
        S.Balance = P.Balance;
        S.OwnedPropertyCount = P.OwnedPropertyCount;
        S.PropertyValue = static_cast<int32>(FMath::Clamp<int64>(P.NetWorth - static_cast<int64>(P.Balance), 0, MAX_int32));
        S.NetWorth = P.NetWorth;
        S.bIsHost = P.bIsHost;
        S.bBankrupt = P.bBankrupt;
        S.bDisconnected = P.bDisconnected;
        S.bIsActiveTurn = P.bIsActiveTurn;
        SortedStandings.Add(MoveTemp(S));
    }

    ActiveOffer = FCityPendingOffer{};
    if (bPurchaseModalOpen && Snapshot.PendingBuyTileIndex >= 0)
    {
        ActiveOffer.bVisible = true;
        ActiveOffer.TileIndex = Snapshot.PendingBuyTileIndex;
        ActiveOffer.PurchasePrice = Snapshot.PendingBuyPrice;
        for (const FCityMonopolyTileState& T : Snapshot.Tiles)
        {
            if (T.TileIndex == Snapshot.PendingBuyTileIndex)
            {
                ActiveOffer.TileName = T.Name;
                ActiveOffer.RentAmount = T.CurrentRent;
                break;
            }
        }
    }

    if (Snapshot.Phase == ECityMatchPhase::Finished)
    {
        SortedStandings.StableSort([Winner = Snapshot.WinnerPlayerId](const FCityPlayerSummary& A, const FCityPlayerSummary& B)
        {
            if ((A.PlayerId == Winner) != (B.PlayerId == Winner))
            {
                return A.PlayerId == Winner;
            }
            if (A.NetWorth != B.NetWorth)
            {
                return A.NetWorth > B.NetWorth;
            }
            if (A.OwnedPropertyCount != B.OwnedPropertyCount)
            {
                return A.OwnedPropertyCount > B.OwnedPropertyCount;
            }
            return A.PlayerNumber < B.PlayerNumber;
        });
        bShowEndScreen = true;
        bReturnToMenuEnabled = true;
        WinnerPlayerId = Snapshot.WinnerPlayerId;
        EndReason = Snapshot.EndReason;
    }
    else
    {
        bShowEndScreen = false;
        bReturnToMenuEnabled = false;
        EndReason = ECityEndReason::Ongoing;
        WinnerPlayerId = -1;
    }
}

void ACityHud::DrawHUD()
{
    Super::DrawHUD();
    ContextActions.Reset();

    if (!Canvas)
    {
        return;
    }

    if (UWorld* ToastWorld = GetWorld())
    {
        const double Now = ToastWorld->GetTimeSeconds();
        if (LastToastTickWorldTime >= 0.0 && Now > LastToastTickWorldTime)
        {
            TickToasts(Now - LastToastTickWorldTime);
        }
        LastToastTickWorldTime = Now;
    }

    SyncFromGameState();

    const CityGames::FScreenResolution Res{static_cast<int>(Canvas->SizeX), static_cast<int>(Canvas->SizeY)};
    const CityGames::FHudLayoutZones Zones = CityGames::ComputeHudLayout(Res);
    if (!CityGames::VerifyHudLayoutNonOverlapping(Zones, Res))
    {
        return;
    }

    const bool bLargeViewport = Canvas->SizeX >= 1600.0f;
    UFont* Font = GEngine ? (bLargeViewport ? GEngine->GetMediumFont() : GEngine->GetSmallFont()) : nullptr;
    const FLinearColor PanelBg(0.05f, 0.08f, 0.12f, 0.86f);
    const FLinearColor PanelBorder(0.40f, 0.65f, 0.85f, 0.90f);
    const FLinearColor TextPrimary(0.95f, 0.97f, 1.0f, 1.0f);
    const FLinearColor TextAccent(0.98f, 0.84f, 0.36f, 1.0f);
    const double Pad = bLargeViewport ? 16.0 : 12.0;
    const double LineStep = bLargeViewport ? 26.0 : 20.0;

    const UWorld* World = GetWorld();
    const ACityGameState* State = World ? World->GetGameState<ACityGameState>() : nullptr;
    const ACityPlayerController* Controller = Cast<ACityPlayerController>(GetOwningPlayerController());
    const bool bClassicLobby = State && !State->bMonopolyModeActive &&
        (State->MatchPhase == ECityMatchPhase::MainMenu || State->MatchPhase == ECityMatchPhase::Lobby);

    {
        const bool bNarrowLayout = (Zones.BoardOuter.X <= 120.0);
        const int32 W = static_cast<int32>(Canvas->SizeX);
        const int32 H = static_cast<int32>(Canvas->SizeY);
        const TArray<FCityPlayerSummary>& Roster = SortedStandings;

        std::vector<int> RosterIds;
        RosterIds.reserve(static_cast<std::size_t>(Roster.Num()));
        for (const FCityPlayerSummary& P : Roster)
        {
            if (P.PlayerId >= 0)
            {
                RosterIds.push_back(P.PlayerId);
            }
        }
        const auto ProfileOwners = CityGames::AssignPawnProfiles(RosterIds);
        TMap<int32, int32> ProfileIdxById;
        if (ProfileOwners.has_value())
        {
            for (int32 Slot = 0; Slot < CityGames::MaxPawnPlayers; ++Slot)
            {
                if ((*ProfileOwners)[static_cast<std::size_t>(Slot)] >= 0)
                {
                    ProfileIdxById.Add((*ProfileOwners)[static_cast<std::size_t>(Slot)], Slot);
                }
            }
        }

        const TArray<FBox2D> CardRects = ComputeCornerPlayerCardRects(W, H, FMath::Max(1, Roster.Num()));
        for (int32 Idx = 0; Idx < Roster.Num() && Idx < CardRects.Num(); ++Idx)
        {
            const FCityPlayerSummary& P = Roster[Idx];
            const CityGames::FRect2D CardRect = FromBox2D(CardRects[Idx]);
            const int32* FoundProfile = ProfileIdxById.Find(P.PlayerId);
            const auto ProfileOpt = CityGames::GetPawnVisualProfile(FoundProfile ? *FoundProfile : (Idx % 5));
            const FLinearColor SwatchColor = ProfileOpt.has_value()
                ? FLinearColor(ProfileOpt->Color.R, ProfileOpt->Color.G, ProfileOpt->Color.B, 1.0f)
                : FLinearColor(0.55f, 0.65f, 0.85f, 1.0f);

            const bool bActive = (!bClassicLobby && !bShowEndScreen && (P.bIsActiveTurn || P.PlayerId == ActivePlayerId) && !P.bDisconnected && !P.bBankrupt);
            const FLinearColor CardBg = P.bDisconnected || P.bBankrupt
                ? FLinearColor(0.08f, 0.08f, 0.10f, 0.72f)
                : (bActive ? FLinearColor(0.11f, 0.14f, 0.21f, 0.94f) : PanelBg);
            const FLinearColor CardBorder = bActive ? TextAccent : (P.PlayerId == LocalPlayerId ? FLinearColor(0.42f, 0.86f, 0.62f, 0.92f) : PanelBorder);
            DrawPanelRect(Canvas, CardRect, CardBg, CardBorder);

            const double CardPad = bNarrowLayout ? 6.0 : (bLargeViewport ? 12.0 : 9.0);
            const double SwatchSize = bNarrowLayout ? 12.0 : (bLargeViewport ? 18.0 : 14.0);
            const CityGames::FRect2D SwatchRect{ CardRect.X + CardPad, CardRect.Y + CardPad + 2.0, SwatchSize, SwatchSize };
            DrawPanelRect(Canvas, SwatchRect, SwatchColor, FLinearColor(1.0f, 1.0f, 1.0f, 0.85f));

            const double TextX = SwatchRect.X + SwatchRect.Width + 6.0;
            const double TextMaxW = CardRect.X + CardRect.Width - CardPad - TextX;
            const double CardMaxY = CardRect.Y + CardRect.Height - CardPad;
            const double SmallStep = bNarrowLayout ? 15.0 : (bLargeViewport ? 24.0 : 19.0);

            const FString RoleTag = P.bIsHost ? TEXT(" [Kurucu]") : (P.PlayerId == LocalPlayerId ? TEXT(" (Sen)") : TEXT(""));
            DrawPanelText(Canvas, Font, FString::Printf(TEXT("%d  %s%s"), P.PlayerNumber > 0 ? P.PlayerNumber : Idx + 1, *P.DisplayName, *RoleTag), bActive ? TextAccent : TextPrimary, TextX, CardRect.Y + CardPad, TextMaxW, CardMaxY);

            FString StateLine;
            if (P.bDisconnected) StateLine = TEXT("Koptu");
            else if (P.bBankrupt) StateLine = TEXT("İflas");
            else if (bActive) StateLine = (P.PlayerId == LocalPlayerId ? TEXT("SIRA SENDE") : TEXT("AKTİF"));
            const double Line2Y = CardRect.Y + CardPad + SmallStep;
            DrawPanelText(
                Canvas,
                Font,
                FString::Printf(TEXT("Bakiye: %d | Mülk: %d"), P.Balance, P.OwnedPropertyCount),
                TextPrimary,
                CardRect.X + CardPad,
                Line2Y,
                CardRect.Width - CardPad * 2.0,
                CardMaxY);
            if (CardRect.Height >= SmallStep * 3.8)
            {
                const FString ThirdLine = !StateLine.IsEmpty()
                    ? FString::Printf(TEXT("Servet: %lld | %s"), static_cast<long long>(P.NetWorth), *StateLine)
                    : FString::Printf(TEXT("Servet: %lld"), static_cast<long long>(P.NetWorth));
                DrawPanelText(Canvas, Font, ThirdLine, bActive ? TextAccent : FLinearColor(0.75f, 0.82f, 0.92f, 0.95f), CardRect.X + CardPad, Line2Y + SmallStep, CardRect.Width - CardPad * 2.0, CardMaxY);
            }
            else if (!StateLine.IsEmpty())
            {
                DrawPanelText(Canvas, Font, StateLine, TextAccent, CardRect.X + CardPad, Line2Y + SmallStep, CardRect.Width - CardPad * 2.0, CardMaxY);
            }
        }

        if (bClassicLobby && Controller)
        {
            const CityGames::FRect2D LobbyRect = FromBox2D(ComputeActionPanelRect(W, H));
            const double ButtonW = FMath::Min(174.0, LobbyRect.Width);
            const CityGames::FRect2D Button{LobbyRect.X, LobbyRect.Y, ButtonW, 34.0};
            if (GetNetMode() == NM_Standalone)
            {
                DrawButton(this, Canvas, Font, HitBoxHostLan, Button, TEXT("Oda Kur [F5]"), true, HoveredHitBoxName == HitBoxHostLan, SrgbLinear(44, 108, 184), PanelBorder);
            }
            else if (GetNetMode() == NM_ListenServer)
            {
                DrawButton(this, Canvas, Font, HitBoxStartMatch, Button, TEXT("Maçı Başlat"), Controller->CanLocalStartLanMatch(), HoveredHitBoxName == HitBoxStartMatch, SrgbLinear(36, 116, 93), PanelBorder);
            }
            if (Controller->IsInConnectionError())
            {
                DrawPanelText(Canvas, Font, Controller->GetLastLanError(), TextPrimary, Button.X, Button.Y + 38.0, LobbyRect.Width, LobbyRect.Y + LobbyRect.Height);
            }
        }
        else if (!bShowEndScreen && (!ActiveMonopolySnapshot.bActive || ActiveMonopolySnapshot.Phase != ECityMatchPhase::Lobby))
        {
            const FCityPlayerSummary* Active = Roster.FindByPredicate([this](const FCityPlayerSummary& Player)
            {
                return Player.PlayerId == ActivePlayerId;
            });
            const FString ActiveName = Active ? Active->DisplayName : TEXT("—");
            const int32 Round = ActiveMonopolySnapshot.bActive ? ActiveMonopolySnapshot.RoundNumber : (State ? State->CompletedTurns + 1 : 1);
            const int32 MaxRounds = ActiveMonopolySnapshot.bActive ? ActiveMonopolySnapshot.MaxRounds : (State ? State->MaxTurns : 40);
            int32 DiceTotal = 0;
            const FString Dice = FormatServerDice(LastServerDie1, LastServerDie2, DiceTotal)
                ? FString::Printf(TEXT("  ·  Zar %d"), DiceTotal)
                : FString();
            const double StripWidth = FMath::Min(320.0, W * 0.46);
            const CityGames::FRect2D Strip{(W - StripWidth) * 0.5, H < 600 ? 4.0 : 10.0, StripWidth, 34.0};
            DrawPanelRect(Canvas, Strip, SrgbLinear(26, 40, 51, 244), SrgbLinear(95, 133, 136));
            DrawPanelText(Canvas, Font, FString::Printf(TEXT("Tur %d/%d  ·  %s%s"), FMath::Max(1, Round), MaxRounds, *ActiveName, *Dice),
                TextPrimary, Strip.X + 9.0, Strip.Y + 8.0, Strip.Width - 18.0, Strip.Y + Strip.Height);

            if (bRollButtonEnabled && !IsAnyCardModalOpen())
            {
                const double Width = FMath::Min(260.0, W * 0.42);
                const double BelowBoard = Zones.BoardOuter.Y + Zones.BoardOuter.Height + 6.0;
                const double Top = bNarrowLayout ? FMath::Min(BelowBoard, H - 80.0) : H - 92.0;
                const bool bUseSideSlot = !bNarrowLayout && H <= 800;
                const double X = bUseSideSlot ? FMath::Max(12.0, W * 0.40 - Width) : (W - Width) * 0.5;
                const CityGames::FRect2D Prompt{X, Top, Width, 74.0};
                DrawCreamCardFrame(Canvas, Prompt, SrgbLinear(34, 102, 101), 31.0);
                if (UTexture2D* RollIcon = GetOrLoadUiIcon(TEXT("icon_prompt_roll_dice.png")))
                {
                    DrawUiIconTexture(Canvas, RollIcon, Prompt.X + Prompt.Width - 29.0, Prompt.Y + 5.0, 21.0, 21.0);
                }
                DrawPanelText(Canvas, Font, TEXT("Sıra Sende!"), FLinearColor::White,
                    Prompt.X + 13.0, Prompt.Y + 7.0, Prompt.Width - 26.0, Prompt.Y + 31.0);
                const CityGames::FRect2D Button{Prompt.X + 10.0, Prompt.Y + 36.0, Prompt.Width - 20.0, 31.0};
                DrawButton(this, Canvas, Font, HitBoxRollDice, Button, TEXT("Zar At [Boşluk]"), true,
                    HoveredHitBoxName == HitBoxRollDice, SrgbLinear(37, 105, 89), SrgbLinear(87, 157, 132));
            }
        }
    }
    // Center 9x9 safe area: Lobby / Monopoly sub-phase / Purchase / Card Modal / Rent / End-game modal
    const bool bMonopolyLobby = ActiveMonopolySnapshot.bActive && ActiveMonopolySnapshot.Phase == ECityMatchPhase::Lobby;
    const bool bMonopolyAuction = ActiveMonopolySnapshot.bActive && ActiveMonopolySnapshot.SubPhase == ECityMonopolySubPhase::AwaitingAuctionBids;
    const bool bMonopolyDebt = ActiveMonopolySnapshot.bActive && ActiveMonopolySnapshot.SubPhase == ECityMonopolySubPhase::AwaitingDebtLiquidation;
    const bool bMonopolyPostMove = ActiveMonopolySnapshot.bActive && ActiveMonopolySnapshot.SubPhase == ECityMonopolySubPhase::PostMoveManagement;
    const auto& Snapshot = ActiveMonopolySnapshot;
    const auto& Actions = Snapshot.LocalActions;
    const auto FindPlayer = [&Snapshot](int32 Id)
    {
        return Snapshot.Players.FindByPredicate([Id](const FCityMonopolyPlayerState& P) { return P.PlayerId == Id; });
    };
    const auto FindTile = [&Snapshot](int32 Id)
    {
        return Snapshot.Tiles.FindByPredicate([Id](const FCityMonopolyTileState& T) { return T.TileIndex == Id; });
    };
    const auto PlayerName = [FindPlayer](int32 Id)
    {
        const auto* Player = FindPlayer(Id);
        return Player ? Player->DisplayName : FString(TEXT("—"));
    };
    const auto* Local = FindPlayer(LocalPlayerId);
    const auto* PendingTrade = State && Snapshot.bActive && Snapshot.Phase == ECityMatchPhase::InGame &&
        State->PendingMonopolyTrade.bActive ? &State->PendingMonopolyTrade.Offer : nullptr;
    const bool bShowTrade = PendingTrade
        ? PendingTrade->FromPlayerId == LocalPlayerId || PendingTrade->ToPlayerId == LocalPlayerId
        : bTradeComposerOpen && bMonopolyPostMove && Actions.bCanManageAssets;
    const bool bShowJail = Local && Local->bInJail && Snapshot.Phase == ECityMatchPhase::InGame &&
        Snapshot.SubPhase == ECityMonopolySubPhase::WaitingForRoll && LocalPlayerId == ActivePlayerId;
    const auto ContextButton = [&](const TCHAR* Id, const CityGames::FRect2D& Rect, const FString& Label,
        bool bEnabled, TFunction<void(ACityPlayerController&)> Action)
    {
        const FName Name(Id);
        if (bEnabled)
        {
            ContextActions.Add(Name, MoveTemp(Action));
        }
        DrawButton(this, Canvas, Font, Name, Rect, Label, bEnabled, HoveredHitBoxName == Name,
            SrgbLinear(37, 103, 104), SrgbLinear(107, 166, 160));
    };
    const bool bExtraCardModalOpen = !bShowEndScreen && !bPurchaseModalOpen &&
        (ActiveCardModel.Kind == ECityCardModalKind::Upgrade ||
         ActiveCardModel.Kind == ECityCardModalKind::SellMortgage ||
         ActiveCardModel.Kind == ECityCardModalKind::ChanceCard);

    if (bShowEndScreen)
    {
        FBox2D EndModalBox;
        TArray<FBox2D> RowBoxes;
        FBox2D RetBtnBox;
        const int32 ViewW = static_cast<int32>(Canvas->SizeX);
        const int32 ViewH = static_cast<int32>(Canvas->SizeY);
        ComputeEndScreenLayout(ViewW, ViewH, SortedStandings.Num(), EndModalBox, RowBoxes, RetBtnBox);

        const CityGames::FRect2D EndRect = FromBox2D(EndModalBox);
        const bool bShortView = ViewH <= 520;
        const double EndPad = bShortView ? 10.0 : Pad;
        const double EndHeaderStep = bShortView ? 17.0 : LineStep;
        DrawCreamCardFrame(Canvas, EndRect, SrgbLinear(36, 76, 128), bShortView ? 28.0 : 38.0);
        DrawPanelText(Canvas, Font, TEXT("OYUN SONU"), FLinearColor::White, EndRect.X + EndPad, EndRect.Y + (bShortView ? 6.0 : 10.0), EndRect.Width - EndPad * 2.0, EndRect.Y + 38.0);

        const double InfoTop = EndRect.Y + (bShortView ? 32.0 : 44.0);
        const FLinearColor DarkInk = SrgbLinear(32, 42, 58);
        const FLinearColor GoldInk = SrgbLinear(168, 114, 18);
        if (!BannerMessage.IsEmpty() && !bShortView)
        {
            DrawPanelText(Canvas, Font, BannerMessage, DarkInk, EndRect.X + EndPad, InfoTop, EndRect.Width - EndPad * 2.0, RetBtnBox.Min.Y - 4.0);
        }
        const FCityPlayerSummary* Winner = SortedStandings.FindByPredicate([this](const FCityPlayerSummary& P)
        {
            return P.PlayerId == WinnerPlayerId;
        });
        DrawPanelText(
            Canvas,
            Font,
            Winner ? FString::Printf(TEXT("Kazanan: %s"), *Winner->DisplayName) : TEXT("Kazanan yok"),
            GoldInk,
            EndRect.X + EndPad,
            bShortView ? InfoTop : (InfoTop + EndHeaderStep),
            EndRect.Width - EndPad * 2.0,
            RetBtnBox.Min.Y - 4.0);

        if (Snapshot.bActive)
        {
            const CityGames::FRect2D Tab{EndRect.X + EndRect.Width - 120.0, EndRect.Y + 5.0, 112.0, 24.0};
            ContextButton(TEXT("CityHud_EndAnalytics"), Tab, bShowMatchAnalytics ? TEXT("Sıralama") : TEXT("İstatistikler"), true,
                [this](ACityPlayerController&) { bShowMatchAnalytics = !bShowMatchAnalytics; });
        }
        if (Snapshot.bActive && bShowMatchAnalytics && !RowBoxes.IsEmpty())
        {
            const double X = EndRect.X + EndPad;
            const double Y = RowBoxes[0].Min.Y;
            const double Width = EndRect.Width - EndPad * 2.0;
            const double Bottom = RetBtnBox.Min.Y - 4.0;
            DrawPanelText(Canvas, Font, TEXT("Bu oturumda gözlenen olaylar"), DarkInk, X, Y, Width, Bottom);
            DrawPanelText(Canvas, Font, FString::Printf(TEXT("Kira %lld TL  ·  Vergi %lld TL  ·  Bina %d  ·  Hareket %lld kare"),
                ObservedRent, ObservedTax, ObservedBuildings, ObservedTiles), DarkInk, X, Y + 20.0, Width, Bottom);
            if (ObservedLargestRent > 0)
            {
                DrawPanelText(Canvas, Font, FString::Printf(TEXT("En yüksek kira: %s → %s · %d TL"),
                    *PlayerName(ObservedRentPayer), *PlayerName(ObservedRentReceiver), ObservedLargestRent), DarkInk, X, Y + 40.0, Width, Bottom);
            }
            int32 MaxCount = 1;
            for (int32 Die = 2; Die <= 12; ++Die)
            {
                MaxCount = FMath::Max(MaxCount, DiceHistogram[Die]);
            }
            const double BarWidth = Width / 11.0;
            const double BarTop = Y + 61.0;
            const double BarHeight = FMath::Clamp(Bottom - BarTop - 30.0, 0.0, 100.0);
            for (int32 Die = 2; Die <= 12; ++Die)
            {
                const double BarX = X + (Die - 2) * BarWidth;
                const double Height = BarHeight * DiceHistogram[Die] / MaxCount;
                if (Height > 0.0)
                {
                    FillSolidRect(Canvas, BarX + 3.0, BarTop + BarHeight - Height, BarWidth - 6.0, Height, SrgbLinear(37, 103, 104));
                }
                DrawPanelText(Canvas, Font, FString::Printf(TEXT("%d:%d"), Die, DiceHistogram[Die]), DarkInk,
                    BarX + 2.0, BarTop + BarHeight + 3.0, BarWidth - 3.0, Bottom);
            }
        }
        for (int32 Index = 0; (!Snapshot.bActive || !bShowMatchAnalytics) && Index < SortedStandings.Num() && Index < RowBoxes.Num(); ++Index)
        {
            const CityGames::FRect2D RowR = FromBox2D(RowBoxes[Index]);
            const FLinearColor RowBg = (Index == 0) ? SrgbLinear(248, 232, 178, 240) : ((Index % 2 == 0) ? SrgbLinear(240, 235, 222, 235) : SrgbLinear(248, 244, 234, 235));
            const FLinearColor RowBorder = (Index == 0) ? SrgbLinear(212, 162, 44, 240) : SrgbLinear(210, 198, 176, 200);
            DrawPanelRect(Canvas, RowR, RowBg, RowBorder);
            const FCityPlayerSummary& Player = SortedStandings[Index];
            const FString RowText = FString::Printf(
                TEXT("#%d %s · Oyuncu %d — Servet: %lld TL"),
                Index + 1,
                *Player.DisplayName,
                Player.PlayerNumber > 0 ? Player.PlayerNumber : Index + 1,
                static_cast<long long>(Player.NetWorth));
            DrawPanelText(Canvas, Font, RowText, DarkInk, RowR.X + 8.0, RowR.Y + FMath::Max(1.0, (RowR.Height - 14.0) * 0.5), RowR.Width - 14.0, RowR.Y + RowR.Height);
        }

        if (bReturnToMenuEnabled)
        {
            const CityGames::FRect2D RetRect = FromBox2D(RetBtnBox);
            if (ActiveMonopolySnapshot.bActive)
            {
                DrawButton(this, Canvas, Font, HitBoxReturnToLobby, RetRect, TEXT("Ana Menüye Dön"), true, HoveredHitBoxName == HitBoxReturnToLobby, SrgbLinear(44, 108, 184), SrgbLinear(88, 152, 224));
            }
            else
            {
                DrawButton(this, Canvas, Font, HitBoxReturnToLobby, RetRect, TEXT("Ana Menüye Dön (Backspace)"), true, HoveredHitBoxName == HitBoxReturnToLobby, SrgbLinear(44, 108, 184), SrgbLinear(88, 152, 224));
            }
        }
    }
    else if (bPurchaseModalOpen)
    {
        const FLinearColor GroupCol = GetTileGroupColor(ActiveOffer.TileIndex);
        const double CardW = FMath::Min(static_cast<double>(Canvas->SizeX) - 24.0, FMath::Clamp(Zones.BoardCenterSafe.Width * 0.90, 360.0, 520.0));
        const double CardH = FMath::Min(static_cast<double>(Canvas->SizeY) - 24.0, FMath::Clamp(Zones.BoardCenterSafe.Height * 0.72, 240.0, 350.0));
        const CityGames::FRect2D CardRect{
            FMath::Clamp(Zones.BoardCenterSafe.X + (Zones.BoardCenterSafe.Width - CardW) * 0.5, 12.0, FMath::Max(12.0, static_cast<double>(Canvas->SizeX) - CardW - 12.0)),
            FMath::Clamp(Zones.BoardCenterSafe.Y + (Zones.BoardCenterSafe.Height - CardH) * 0.5, 12.0, FMath::Max(12.0, static_cast<double>(Canvas->SizeY) - CardH - 12.0)),
            CardW,
            CardH
        };
        const double HeaderH = 44.0;
        DrawCreamCardFrame(Canvas, CardRect, GroupCol, HeaderH);

        const FString HeaderTitle = ActiveOffer.TileName.IsEmpty()
            ? FString::Printf(TEXT("Kare #%d"), ActiveOffer.TileIndex)
            : FString::Printf(TEXT("%s  (#%d)"), *ActiveOffer.TileName, ActiveOffer.TileIndex);
        DrawPanelText(Canvas, Font, HeaderTitle, FLinearColor::White, CardRect.X + 16.0, CardRect.Y + 12.0, CardRect.Width - 62.0, CardRect.Y + HeaderH);

        const CityGames::FRect2D CloseRect{ CardRect.X + CardRect.Width - 36.0, CardRect.Y + 8.0, 28.0, 28.0 };
        const bool bCanPass = ActiveMonopolySnapshot.bActive ? ActiveMonopolySnapshot.LocalActions.bCanPassPendingTile : (Controller ? Controller->CanLocalPlayerPass(State) : true);
        DrawButton(this, Canvas, Font, HitBoxPassPropertyCloseX, CloseRect, TEXT("X"), bCanPass, HoveredHitBoxName == HitBoxPassPropertyCloseX, SrgbLinear(180, 58, 52), SrgbLinear(245, 198, 192));

        const double InnerPad = 14.0;
        const double BodyTop = CardRect.Y + HeaderH + 14.0;
        const double FooterH = 48.0;
        const double BodyH = CardRect.Height - HeaderH - FooterH - 28.0;
        const double LeftW = CardRect.Width * 0.34;
        const CityGames::FRect2D BadgeRect{ CardRect.X + InnerPad, BodyTop, LeftW - InnerPad, FMath::Max(80.0, BodyH - 24.0) };
        DrawIsometricBuildingBadge(Canvas, Font, BadgeRect, ECityBuildingTier::Land, GroupCol, ActiveOffer.TileIndex, GetOrLoadUiIcon(GetTierIconFileName(ECityBuildingTier::Land)));

        const FLinearColor DarkInk = SrgbLinear(34, 42, 56);
        const FLinearColor MutedInk = SrgbLinear(96, 104, 118);
        DrawPanelText(Canvas, Font, FString::Printf(TEXT("Fiyat: %d TL"), ActiveOffer.PurchasePrice), DarkInk, BadgeRect.X, BadgeRect.Y + BadgeRect.Height + 6.0, BadgeRect.Width, CardRect.Y + CardRect.Height - FooterH);

        // Right column: Arsa / Ev / Apartman / Site / Gökdelen tier preview table
        const double TableX = CardRect.X + LeftW + 10.0;
        const double TableW = CardRect.Width - LeftW - 10.0 - InnerPad;
        const TArray<FCityPropertyTierRow> Rows = BuildPropertyTierRows(ActiveOffer.PurchasePrice, ActiveOffer.RentAmount, ECityBuildingTier::Land);
        const double RowH = FMath::Clamp((BodyH - 22.0) / 5.0, 20.0, 32.0);
        DrawPanelText(Canvas, Font, TEXT("Kademe"), MutedInk, TableX + 4.0, BodyTop, TableW * 0.42, BodyTop + 20.0);
        DrawPanelText(Canvas, Font, TEXT("Yapım"), MutedInk, TableX + TableW * 0.44, BodyTop, TableW * 0.18, BodyTop + 20.0);
        DrawPanelText(Canvas, Font, TEXT("Kira"), MutedInk, TableX + TableW * 0.64, BodyTop, TableW * 0.18, BodyTop + 20.0);
        DrawPanelText(Canvas, Font, TEXT("Satış"), MutedInk, TableX + TableW * 0.82, BodyTop, TableW * 0.18, BodyTop + 20.0);

        for (int32 i = 0; i < Rows.Num(); ++i)
        {
            const double Ry = BodyTop + 20.0 + i * RowH;
            FillSolidRect(Canvas, TableX, Ry, TableW, RowH - 2.0, i == 0 ? SrgbLinear(228, 240, 224, 245) : (i % 2 == 0 ? SrgbLinear(242, 236, 222, 235) : SrgbLinear(250, 246, 238, 235)));
            DrawPanelText(Canvas, Font, Rows[i].Label, DarkInk, TableX + 6.0, Ry + 3.0, TableW * 0.40, Ry + RowH);
            DrawPanelText(Canvas, Font, FString::Printf(TEXT("%d"), Rows[i].BuildCost), DarkInk, TableX + TableW * 0.44, Ry + 3.0, TableW * 0.18, Ry + RowH);
            DrawPanelText(Canvas, Font, FString::Printf(TEXT("%d"), Rows[i].Rent), SrgbLinear(30, 120, 62), TableX + TableW * 0.64, Ry + 3.0, TableW * 0.18, Ry + RowH);
            DrawPanelText(Canvas, Font, FString::Printf(TEXT("%d"), Rows[i].SellValue), MutedInk, TableX + TableW * 0.82, Ry + 3.0, TableW * 0.18, Ry + RowH);
        }

        const bool bCanBuy = ActiveMonopolySnapshot.bActive ? ActiveMonopolySnapshot.LocalActions.bCanBuyPendingTile : (Controller ? Controller->CanLocalPlayerBuy(State) : false);
        const double BtnGap = 12.0;
        const double BtnW = (CardRect.Width - InnerPad * 2.0 - BtnGap) * 0.5;
        const double BtnH = 38.0;
        const double BtnY = CardRect.Y + CardRect.Height - 10.0 - BtnH;
        const CityGames::FRect2D BuyRect{ CardRect.X + InnerPad, BtnY, BtnW, BtnH };
        const CityGames::FRect2D PassRect{ CardRect.X + InnerPad + BtnW + BtnGap, BtnY, BtnW, BtnH };
        if (!bCanBuy && bCanPass)
        {
            DrawPanelText(Canvas, Font, TEXT("Bakiye yetersiz — yalnızca Pas Geç"), SrgbLinear(192, 72, 34), CardRect.X + InnerPad, BtnY - 18.0, CardRect.Width - InnerPad * 2.0, BtnY);
        }
        DrawButton(this, Canvas, Font, HitBoxBuyProperty, BuyRect, FString::Printf(TEXT("Satın Al — %d TL (B)"), ActiveOffer.PurchasePrice), bCanBuy, HoveredHitBoxName == HitBoxBuyProperty, SrgbLinear(36, 152, 86), SrgbLinear(26, 112, 62));
        DrawButton(this, Canvas, Font, HitBoxPassProperty, PassRect, TEXT("Pas Geç (P)"), bCanPass, HoveredHitBoxName == HitBoxPassProperty, SrgbLinear(132, 138, 148), SrgbLinear(92, 98, 108));
    }
    else if (bExtraCardModalOpen)
    {
        const bool bIsUpgrade = ActiveCardModel.Kind == ECityCardModalKind::Upgrade;
        const bool bIsSell = ActiveCardModel.Kind == ECityCardModalKind::SellMortgage;
        const FLinearColor HeaderCol = bIsUpgrade
            ? GetTileGroupColor(ActiveCardModel.TileIndex)
            : (bIsSell ? SrgbLinear(192, 82, 54) : (ActiveCardModel.bIsCommunityChest ? SrgbLinear(44, 134, 168) : SrgbLinear(218, 152, 28)));
        const double OpenFraction = World && ActiveCardModel.OpenedAtWorldTime >= 0.0
            ? FMath::Clamp((World->GetTimeSeconds() - ActiveCardModel.OpenedAtWorldTime) / 0.18, 0.0, 1.0)
            : 1.0;
        const double OpenScale = 1.0 - 0.045 * FMath::Square(1.0 - OpenFraction);
        const double CardW = OpenScale * FMath::Min(static_cast<double>(Canvas->SizeX) - 24.0, FMath::Clamp(Zones.BoardCenterSafe.Width * 0.88, 340.0, 500.0));
        const double CardH = OpenScale * FMath::Min(static_cast<double>(Canvas->SizeY) - 24.0, FMath::Clamp(Zones.BoardCenterSafe.Height * (bIsSell ? 0.58 : 0.76), bIsSell ? 210.0 : 294.0, 370.0));
        const CityGames::FRect2D CardRect{
            FMath::Clamp(Zones.BoardCenterSafe.X + (Zones.BoardCenterSafe.Width - CardW) * 0.5, 12.0, FMath::Max(12.0, static_cast<double>(Canvas->SizeX) - CardW - 12.0)),
            FMath::Clamp(Zones.BoardCenterSafe.Y + (Zones.BoardCenterSafe.Height - CardH) * 0.5, 12.0, FMath::Max(12.0, static_cast<double>(Canvas->SizeY) - CardH - 12.0)),
            CardW,
            CardH
        };
        const double HeaderH = 44.0;
        DrawCreamCardFrame(Canvas, CardRect, HeaderCol, HeaderH);
        const FString HeaderText = ActiveCardModel.Subtitle.IsEmpty()
            ? ActiveCardModel.Title
            : FString::Printf(TEXT("%s — %s"), *ActiveCardModel.Subtitle, *ActiveCardModel.Title);
        DrawPanelText(Canvas, Font, HeaderText, FLinearColor::White, CardRect.X + 16.0, CardRect.Y + 12.0, CardRect.Width - 62.0, CardRect.Y + HeaderH);
        const CityGames::FRect2D CloseRect{ CardRect.X + CardRect.Width - 36.0, CardRect.Y + 8.0, 28.0, 28.0 };
        DrawButton(this, Canvas, Font, HitBoxCloseCardX, CloseRect, TEXT("X"), true, HoveredHitBoxName == HitBoxCloseCardX, SrgbLinear(140, 48, 44), SrgbLinear(245, 200, 196));

        const FLinearColor DarkInk = SrgbLinear(34, 42, 56);
        const FLinearColor MutedInk = SrgbLinear(96, 104, 118);
        const double InnerPad = 14.0;
        const double BodyTop = CardRect.Y + HeaderH + 14.0;
        const double BtnH = 38.0;
        const double BtnY = CardRect.Y + CardRect.Height - 12.0 - BtnH;

        if (bIsUpgrade)
        {
            const double LeftW = CardRect.Width * 0.34;
            const CityGames::FRect2D BadgeRect{ CardRect.X + InnerPad, BodyTop, LeftW - InnerPad, FMath::Max(80.0, BtnY - BodyTop - 42.0) };
            DrawIsometricBuildingBadge(Canvas, Font, BadgeRect, ActiveCardModel.CurrentTier, HeaderCol, ActiveCardModel.TileIndex, GetOrLoadUiIcon(GetTierIconFileName(ActiveCardModel.CurrentTier)));
            const int32 RentDiff = FMath::Max(0, ActiveCardModel.NextRent - ActiveCardModel.CurrentRent);
            DrawPanelText(Canvas, Font, FString::Printf(TEXT("Kira: %d -> %d (+%d TL)"), ActiveCardModel.CurrentRent, ActiveCardModel.NextRent, RentDiff), SrgbLinear(28, 124, 66), BadgeRect.X, BadgeRect.Y + BadgeRect.Height + 8.0, BadgeRect.Width + 60.0, BtnY - 4.0);

            const double TableX = CardRect.X + LeftW + 10.0;
            const double TableW = CardRect.Width - LeftW - 10.0 - InnerPad;
            const double RowH = FMath::Clamp((BtnY - BodyTop - 32.0) / 5.0, 20.0, 30.0);
            for (int32 i = 0; i < ActiveCardModel.TierRows.Num(); ++i)
            {
                const FCityPropertyTierRow& R = ActiveCardModel.TierRows[i];
                const double Ry = BodyTop + 6.0 + i * RowH;
                const FLinearColor RowBg = R.bIsNext ? SrgbLinear(222, 244, 224, 250) : (R.bAchieved ? SrgbLinear(234, 240, 248, 245) : SrgbLinear(248, 244, 236, 235));
                FillSolidRect(Canvas, TableX, Ry, TableW, RowH - 2.0, RowBg);
                const FString Mark = R.bAchieved ? TEXT("✓ ") : (R.bIsNext ? TEXT("-> ") : TEXT("   "));
                DrawPanelText(Canvas, Font, Mark + R.Label, R.bIsNext ? SrgbLinear(26, 118, 62) : DarkInk, TableX + 6.0, Ry + 3.0, TableW * 0.48, Ry + RowH);
                DrawPanelText(Canvas, Font, FString::Printf(TEXT("%d TL"), R.BuildCost), DarkInk, TableX + TableW * 0.50, Ry + 3.0, TableW * 0.24, Ry + RowH);
                DrawPanelText(Canvas, Font, FString::Printf(TEXT("Kira %d"), R.Rent), MutedInk, TableX + TableW * 0.74, Ry + 3.0, TableW * 0.25, Ry + RowH);
            }

            const double BtnGap = 12.0;
            const double BtnW = (CardRect.Width - InnerPad * 2.0 - BtnGap) * 0.5;
            DrawButton(this, Canvas, Font, HitBoxUpgradeConfirm, { CardRect.X + InnerPad, BtnY, BtnW, BtnH }, FString::Printf(TEXT("Yükselt — %d TL"), ActiveCardModel.NextUpgradeCost), ActiveCardModel.bCanUpgrade, HoveredHitBoxName == HitBoxUpgradeConfirm, SrgbLinear(36, 152, 86), SrgbLinear(26, 112, 62));
            DrawButton(this, Canvas, Font, HitBoxCloseCard, { CardRect.X + InnerPad + BtnW + BtnGap, BtnY, BtnW, BtnH }, TEXT("Kapat"), true, HoveredHitBoxName == HitBoxCloseCard, SrgbLinear(132, 138, 148), SrgbLinear(92, 98, 108));
        }
        else if (bIsSell)
        {
            const double LeftW = CardRect.Width * 0.34;
            const CityGames::FRect2D BadgeRect{ CardRect.X + InnerPad, BodyTop, LeftW - InnerPad, FMath::Max(72.0, BtnY - BodyTop - 18.0) };
            DrawIsometricBuildingBadge(Canvas, Font, BadgeRect, ActiveCardModel.CurrentTier, HeaderCol, ActiveCardModel.TileIndex, GetOrLoadUiIcon(GetTierIconFileName(ActiveCardModel.CurrentTier)));

            const double InfoX = CardRect.X + LeftW + 14.0;
            const double InfoW = CardRect.Width - LeftW - 14.0 - InnerPad;
            DrawPanelText(Canvas, Font, FString::Printf(TEXT("Bankaya Satış Değeri: +%d TL"), ActiveCardModel.SellValue), DarkInk, InfoX, BodyTop + 8.0, InfoW, BtnY);
            DrawPanelText(Canvas, Font, FString::Printf(TEXT("İpotek Değeri: +%d TL"), ActiveCardModel.MortgageValue), DarkInk, InfoX, BodyTop + 34.0, InfoW, BtnY);
            DrawPanelText(Canvas, Font, TEXT("Sunucu doğrulamalı işlem onayı"), MutedInk, InfoX, BodyTop + 66.0, InfoW, BtnY);

            const double BtnGap = 10.0;
            const double BtnW = (CardRect.Width - InnerPad * 2.0 - BtnGap * 2.0) / 3.0;
            DrawButton(this, Canvas, Font, HitBoxSellConfirm, { CardRect.X + InnerPad, BtnY, BtnW, BtnH }, TEXT("Sat"), ActiveCardModel.bCanSell, HoveredHitBoxName == HitBoxSellConfirm, SrgbLinear(198, 66, 52), SrgbLinear(146, 42, 34));
            if (ActiveCardModel.bMortgaged)
            {
                DrawButton(this, Canvas, Font, HitBoxUnmortgageConfirm, { CardRect.X + InnerPad + BtnW + BtnGap, BtnY, BtnW, BtnH }, TEXT("İpotek Kaldır"), ActiveCardModel.bCanUnmortgage, HoveredHitBoxName == HitBoxUnmortgageConfirm, SrgbLinear(44, 128, 178), SrgbLinear(32, 92, 134));
            }
            else
            {
                DrawButton(this, Canvas, Font, HitBoxMortgageConfirm, { CardRect.X + InnerPad + BtnW + BtnGap, BtnY, BtnW, BtnH }, TEXT("İpotek Et"), ActiveCardModel.bCanMortgage, HoveredHitBoxName == HitBoxMortgageConfirm, SrgbLinear(206, 136, 36), SrgbLinear(154, 98, 22));
            }
            DrawButton(this, Canvas, Font, HitBoxCloseCard, { CardRect.X + InnerPad + (BtnW + BtnGap) * 2.0, BtnY, BtnW, BtnH }, TEXT("Vazgeç"), true, HoveredHitBoxName == HitBoxCloseCard, SrgbLinear(132, 138, 148), SrgbLinear(92, 98, 108));
        }
        else // ChanceCard / CommunityChest
        {
            const CityGames::FRect2D EmblemRect{ CardRect.X + CardRect.Width * 0.5 - 38.0, BodyTop + 2.0, 76.0, 76.0 };
            if (UTexture2D* ChanceIcon = GetOrLoadUiIcon(ActiveCardModel.bIsCommunityChest ? TEXT("icon_card_community_emblem.png") : TEXT("icon_card_chance_emblem.png")))
            {
                DrawUiIconTexture(Canvas, ChanceIcon, EmblemRect.X, EmblemRect.Y, EmblemRect.Width, EmblemRect.Height);
            }
            else
            {
                FillSolidRect(Canvas, EmblemRect.X, EmblemRect.Y, EmblemRect.Width, EmblemRect.Height, HeaderCol);
                DrawPanelText(Canvas, Font, ActiveCardModel.bIsCommunityChest ? TEXT("TK") : TEXT("?"), FLinearColor::White, EmblemRect.X + 28.0, EmblemRect.Y + 26.0, 40.0, EmblemRect.Y + 60.0);
            }
            const double TextWidth = CardRect.Width - 44.0;
            double TextY = BodyTop + 86.0;
            if (!ActiveCardModel.EffectLabel.IsEmpty())
            {
                const CityGames::FRect2D Badge{CardRect.X + 22.0, TextY, FMath::Min(152.0, TextWidth), 25.0};
                FillSolidRect(Canvas, Badge.X, Badge.Y, Badge.Width, Badge.Height, ActiveCardModel.EffectColor);
                DrawPanelText(Canvas, Font, ActiveCardModel.EffectLabel, FLinearColor::White, Badge.X + 9.0, Badge.Y + 4.0, Badge.Width - 18.0, Badge.Y + Badge.Height);
                TextY += 31.0;
            }
            TArray<FString> Words;
            ActiveCardModel.CardBody.ParseIntoArrayWS(Words);
            FString Line;
            for (const FString& Word : Words)
            {
                const FString Candidate = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
                float MeasuredWidth = 0.0f;
                float MeasuredHeight = 0.0f;
                Canvas->TextSize(Font, Candidate, MeasuredWidth, MeasuredHeight);
                if (!Line.IsEmpty() && MeasuredWidth > TextWidth)
                {
                    DrawPanelText(Canvas, Font, Line, DarkInk, CardRect.X + 22.0, TextY, TextWidth, BtnY - 8.0);
                    TextY += FMath::Max(16.0, static_cast<double>(MeasuredHeight) + 3.0);
                    Line = Word;
                }
                else
                {
                    Line = Candidate;
                }
            }
            DrawPanelText(Canvas, Font, Line, DarkInk, CardRect.X + 22.0, TextY, TextWidth, BtnY - 8.0);
            const double OkW = FMath::Min(180.0, CardRect.Width - 40.0);
            DrawButton(this, Canvas, Font, HitBoxCloseCard, { CardRect.X + (CardRect.Width - OkW) * 0.5, BtnY, OkW, BtnH }, TEXT("Tamam"), true, HoveredHitBoxName == HitBoxCloseCard, SrgbLinear(33, 150, 243), SrgbLinear(25, 118, 210));
        }
    }
    else if (bShowTrade)
    {
        const double W = FMath::Min(static_cast<double>(Canvas->SizeX) - 24.0, 580.0);
        const double H = FMath::Min(static_cast<double>(Canvas->SizeY) - 24.0, 300.0);
        const CityGames::FRect2D Rect{(Canvas->SizeX - W) * 0.5, (Canvas->SizeY - H) * 0.5, W, H};
        DrawCreamCardFrame(Canvas, Rect, SrgbLinear(71, 71, 124), 42.0);
        DrawPanelText(Canvas, Font, TEXT("TAKAS MASASI"), FLinearColor::White, Rect.X + 14.0, Rect.Y + 11.0, W - 28.0, Rect.Y + 42.0);
        const auto& Offer = PendingTrade ? *PendingTrade : TradeDraft;
        const double Column = (W - 40.0) * 0.5;
        const double X[] = { Rect.X + 14.0, Rect.X + W * 0.5 + 6.0 };
        const double First = Rect.Y + 56.0;
        const auto Ink = SrgbLinear(34, 42, 56);
        const auto DrawTradeColumn = [&](int32 Index, int32 PlayerId, int32 Cash, const TArray<int32>& Tiles)
        {
            DrawPanelText(Canvas, Font, PlayerName(PlayerId), Ink, X[Index], First, Column, First + 24.0);
            DrawPanelText(Canvas, Font, FString::Printf(TEXT("Nakit: %d TL"), Cash), Ink, X[Index], First + 25.0, Column, First + 50.0);
            FString Properties;
            int64 Value = Cash;
            for (const int32 TileId : Tiles)
            {
                if (const auto* Tile = FindTile(TileId))
                {
                    if (!Properties.IsEmpty()) Properties += TEXT(", ");
                    Properties += Tile->Name;
                    Value += Tile->PurchasePrice;
                }
            }
            DrawPanelText(Canvas, Font, Properties.IsEmpty() ? TEXT("Mülk yok") : Properties, Ink, X[Index], First + 48.0, Column, First + 72.0);
            return Value;
        };
        const int64 FromValue = DrawTradeColumn(0, Offer.FromPlayerId, Offer.CashFromTo, Offer.OfferedTileIndices);
        const int64 ToValue = DrawTradeColumn(1, Offer.ToPlayerId, Offer.CashToFrom, Offer.RequestedTileIndices);
        DrawPanelText(Canvas, Font, FString::Printf(TEXT("Tapu fiyatı + nakit farkı: %+lld TL"), ToValue - FromValue),
            Ink, X[0], Rect.Y + H - 75.0, W - 28.0, Rect.Y + H - 48.0);
        const double Footer = Rect.Y + H - 42.0;
        if (PendingTrade)
        {
            const bool bRecipient = PendingTrade->ToPlayerId == LocalPlayerId;
            if (bRecipient)
            {
                ContextButton(TEXT("CityHud_TradeAccept"), {X[0], Footer, Column, 30}, TEXT("Kabul Et"), true,
                    [](ACityPlayerController& PC) { PC.ServerMonopolyRespondTrade(true); });
                ContextButton(TEXT("CityHud_TradeReject"), {X[1], Footer, Column, 30}, TEXT("Reddet"), true,
                    [](ACityPlayerController& PC) { PC.ServerMonopolyRespondTrade(false); });
            }
            else
            {
                DrawPanelText(Canvas, Font, TEXT("Karşı tarafın onayı bekleniyor"), Ink, X[0], Footer + 5.0, W - 28.0, Rect.Y + H);
            }
        }
        else
        {
            const auto* Partner = FindPlayer(Offer.ToPlayerId);
            TArray<int32> Partners;
            for (const auto& P : Snapshot.Players)
            {
                if (P.PlayerId != LocalPlayerId && !P.bBankrupt && !P.bDisconnected)
                {
                    Partners.Add(P.PlayerId);
                }
            }
            const auto DrawEdit = [&](int32 ColumnIndex, int32 PlayerId, int32 Cash, int32 Balance,
                const TArray<int32>& Selection, bool bSending)
            {
                TArray<int32> Owned;
                for (const auto& Tile : Snapshot.Tiles)
                {
                    if (Tile.OwnerPlayerId == PlayerId) Owned.Add(Tile.TileIndex);
                }
                const int32 Current = FMath::Max(0, Owned.Find(TradeTileCursor[ColumnIndex]));
                const int32 Candidate = Owned.IsEmpty() ? INDEX_NONE : Owned[Current];
                const int32 Next = Owned.IsEmpty() ? INDEX_NONE : Owned[(Current + 1) % Owned.Num()];
                const double Half = (Column - 4.0) * 0.5;
                const auto* CandidateTile = FindTile(Candidate);
                const bool bAlreadySelected = Selection.Contains(Candidate);
                ContextButton(bSending ? TEXT("CityHud_OfferTile") : TEXT("CityHud_WantTile"), {X[ColumnIndex], First + 75.0, Column - 36.0, 26},
                    CandidateTile ? (bAlreadySelected ? TEXT("− ") : TEXT("+ ")) + CandidateTile->Name : FString(TEXT("Mülk yok")),
                    CandidateTile != nullptr, [this, Candidate, bSending](ACityPlayerController&)
                    {
                        auto& Tiles = bSending ? TradeDraft.OfferedTileIndices : TradeDraft.RequestedTileIndices;
                        if (Tiles.RemoveSingle(Candidate) == 0)
                        {
                            Tiles.Add(Candidate);
                        }
                    });
                ContextButton(bSending ? TEXT("CityHud_NextOfferTile") : TEXT("CityHud_NextWantTile"),
                    {X[ColumnIndex] + Column - 32.0, First + 75.0, 32.0, 26}, TEXT("›"), Owned.Num() > 1,
                    [this, ColumnIndex, Next](ACityPlayerController&) { TradeTileCursor[ColumnIndex] = Next; });
                ContextButton(bSending ? TEXT("CityHud_OfferCashPlus") : TEXT("CityHud_WantCashPlus"),
                    {X[ColumnIndex], First + 105.0, Half, 24}, TEXT("+10 TL"), Cash < Balance,
                    [this, bSending, Cash, Balance](ACityPlayerController&)
                    {
                        (bSending ? TradeDraft.CashFromTo : TradeDraft.CashToFrom) = Cash + FMath::Min(10, Balance - Cash);
                    });
                ContextButton(bSending ? TEXT("CityHud_OfferCashMinus") : TEXT("CityHud_WantCashMinus"),
                    {X[ColumnIndex] + Half + 4.0, First + 105.0, Half, 24}, TEXT("−10 TL"), Cash > 0,
                    [this, bSending, Cash](ACityPlayerController&)
                    {
                        (bSending ? TradeDraft.CashFromTo : TradeDraft.CashToFrom) = FMath::Max(0, Cash - 10);
                    });
            };
            DrawEdit(0, LocalPlayerId, Offer.CashFromTo, Local ? Local->Balance : 0, Offer.OfferedTileIndices, true);
            DrawEdit(1, Offer.ToPlayerId, Offer.CashToFrom, Partner ? Partner->Balance : 0, Offer.RequestedTileIndices, false);
            const bool bHasTerms = Offer.CashFromTo || Offer.CashToFrom || !Offer.OfferedTileIndices.IsEmpty() || !Offer.RequestedTileIndices.IsEmpty();
            const int32 NextPartner = Partners.IsEmpty() ? INDEX_NONE : Partners[(Partners.Find(Offer.ToPlayerId) + 1) % Partners.Num()];
            const double FooterW = (W - 40.0) / 3.0;
            ContextButton(TEXT("CityHud_NextTradePartner"), {X[0], Footer, FooterW, 30}, TEXT("Oyuncu değiştir"), Partners.Num() > 1,
                [this, NextPartner](ACityPlayerController&)
                {
                    TradeDraft.ToPlayerId = NextPartner;
                    TradeDraft.RequestedTileIndices.Reset();
                    TradeDraft.CashToFrom = 0;
                    TradeTileCursor[1] = INDEX_NONE;
                });
            ContextButton(TEXT("CityHud_SendTrade"), {X[0] + FooterW + 6.0, Footer, FooterW, 30}, TEXT("Teklif Gönder"), Partner && bHasTerms,
                [this, Offer](ACityPlayerController& PC) { PC.ServerMonopolyProposeTrade(Offer); bTradeComposerOpen = false; });
            ContextButton(TEXT("CityHud_CloseTrade"), {X[0] + (FooterW + 6.0) * 2.0, Footer, FooterW, 30}, TEXT("Vazgeç"), true,
                [this](ACityPlayerController&) { bTradeComposerOpen = false; });
        }
    }
    else if (bShowJail)
    {
        const double W = FMath::Min(static_cast<double>(Canvas->SizeX) - 24.0, 430.0);
        const CityGames::FRect2D Rect{(Canvas->SizeX - W) * 0.5, (Canvas->SizeY - 146.0) * 0.5, W, 146.0};
        DrawCreamCardFrame(Canvas, Rect, SrgbLinear(120, 68, 58), 37.0);
        DrawPanelText(Canvas, Font, TEXT("HAPİSHANE"), FLinearColor::White, Rect.X + 12.0, Rect.Y + 8.0, W - 24.0, Rect.Y + 37.0);
        DrawPanelText(Canvas, Font, FString::Printf(TEXT("Kalan tur: %d   ·   Çıkış kartı: %d"), Local->JailTurnsLeft, Local->FreeJailCards),
            SrgbLinear(34, 42, 56), Rect.X + 12.0, Rect.Y + 55.0, W - 24.0, Rect.Y + 85.0);
        const double ButtonW = (W - 40.0) / 3.0;
        const double Y = Rect.Y + 102.0;
        ContextButton(TEXT("CityHud_Bail"), {Rect.X + 12.0, Y, ButtonW, 31}, TEXT("50 TL Kefalet"), Actions.bCanPayJailBail,
            [](ACityPlayerController& PC) { PC.ServerMonopolyPayJailBail(); });
        ContextButton(TEXT("CityHud_JailCard"), {Rect.X + 20.0 + ButtonW, Y, ButtonW, 31}, TEXT("Çıkış Kartı"), Actions.bCanUseFreeJailCard,
            [](ACityPlayerController& PC) { PC.ServerMonopolyUseFreeJailCard(); });
        ContextButton(TEXT("CityHud_JailRoll"), {Rect.X + 28.0 + 2.0 * ButtonW, Y, ButtonW, 31}, TEXT("Çift Zar Dene"), Actions.bCanRoll,
            [](ACityPlayerController& PC) { PC.ServerMonopolyRollDice(); });
    }
    else if (bRentModalOpen || bMonopolyLobby || bMonopolyAuction || bMonopolyDebt || bMonopolyPostMove)
    {
        CityGames::FRect2D ActiveModalRect = Zones.ModalDialogZone;
        if (!bRentModalOpen && !bMonopolyLobby && !bMonopolyAuction && !bMonopolyDebt && bMonopolyPostMove)
        {
            ActiveModalRect.Width = FMath::Min(ActiveModalRect.Width, 340.0);
            ActiveModalRect.X = Zones.ModalDialogZone.X + (Zones.ModalDialogZone.Width - ActiveModalRect.Width) * 0.5;
            ActiveModalRect.Height = bOwnedAssetsOpen ? 170.0 : 102.0;
        }
        DrawCreamCardFrame(Canvas, ActiveModalRect, SrgbLinear(39, 96, 108), LineStep + Pad);
        const double ModalMaxW = ActiveModalRect.Width - Pad * 2.0;
        const double ModalMaxY = ActiveModalRect.Y + ActiveModalRect.Height - Pad;
        double ModalY = ActiveModalRect.Y + Pad;

        if (bMonopolyLobby)
        {
            DrawPanelText(Canvas, Font, TEXT("LOBİ AYARLARI"), TextAccent, ActiveModalRect.X + Pad, ModalY, ModalMaxW, ModalMaxY);
            ModalY += LineStep;
            DrawPanelText(
                Canvas,
                Font,
                FString::Printf(TEXT("Tema: %s (Türkiye yakında)"), ActiveMonopolySnapshot.Theme == ECityBoardTheme::Europe ? TEXT("Avrupa") : TEXT("Dünya Turu")),
                SrgbLinear(34, 42, 56),
                ActiveModalRect.X + Pad,
                ModalY,
                ModalMaxW,
                ModalMaxY);
            ModalY += LineStep;
            DrawPanelText(
                Canvas,
                Font,
                ActiveMonopolySnapshot.LocalActions.bCanStartMatch ? TEXT("[MAÇI BAŞLAT] Hazır") : TEXT("Kurucu başlatması bekleniyor..."),
                TextAccent,
                ActiveModalRect.X + Pad,
                ModalY,
                ModalMaxW,
                ModalMaxY);
        }
        else if (bMonopolyAuction)
        {
            const auto& Auction = Snapshot.ActiveAuction;
            const auto* Tile = FindTile(Auction.TileIndex);
            const int32 Floor = Tile ? FMath::Max(1, Tile->PurchasePrice / 2) : 1;
            const auto Ink = SrgbLinear(34, 42, 56);
            DrawPanelText(Canvas, Font, TEXT("AÇIK ARTIRMA"), FLinearColor::White, ActiveModalRect.X + Pad, ModalY, ModalMaxW, ModalMaxY);
            ModalY += LineStep + 8.0;
            DrawPanelText(Canvas, Font, FString::Printf(TEXT("%s · Taban %d TL"), Tile ? *Tile->Name : TEXT("Mülk"), Floor),
                Ink, ActiveModalRect.X + Pad, ModalY, ModalMaxW, ModalMaxY);
            DrawPanelText(Canvas, Font, Auction.HighestBidderId == INDEX_NONE ? TEXT("İlk teklif bekleniyor")
                : FString::Printf(TEXT("Lider: %s · %d TL"), *PlayerName(Auction.HighestBidderId), Auction.HighestBid),
                SrgbLinear(123, 83, 21), ActiveModalRect.X + Pad, ModalY + LineStep, ModalMaxW, ModalMaxY);
            const double Y = ModalY + LineStep * 2.0 + 8.0;
            const double ButtonW = (ModalMaxW - 18.0) / 4.0;
            const TCHAR* ButtonIds[] = {TEXT("CityHud_Bid10"), TEXT("CityHud_Bid50"), TEXT("CityHud_Bid100")};
            const int32 Steps[] = {10, 50, 100};
            for (int32 Index = 0; Index < 3; ++Index)
            {
                const int64 Bid = Auction.HighestBid > 0
                    ? static_cast<int64>(Auction.HighestBid) + Steps[Index]
                    : static_cast<int64>(Floor) + Steps[Index] - Steps[0];
                const bool bCanBid = Auction.bActive && Actions.bCanBidAuction && Local && Bid <= Local->Balance;
                const FString Label = Auction.HighestBid > 0 ? FString::Printf(TEXT("+%d"), Steps[Index]) : FString::Printf(TEXT("%lld TL"), Bid);
                ContextButton(ButtonIds[Index], {ActiveModalRect.X + Pad + Index * (ButtonW + 6.0), Y, ButtonW, 32}, Label, bCanBid,
                    [Bid](ACityPlayerController& PC) { PC.ServerMonopolyAuctionBid(static_cast<int32>(Bid)); });
            }
            ContextButton(TEXT("CityHud_AuctionPass"), {ActiveModalRect.X + Pad + 3.0 * (ButtonW + 6.0), Y, ButtonW, 32},
                TEXT("Pas"), Auction.bActive && Actions.bCanPassAuction,
                [](ACityPlayerController& PC) { PC.ServerMonopolyAuctionPass(); });
        }
        else if (bMonopolyDebt || bMonopolyPostMove)
        {
            const auto Ink = SrgbLinear(34, 42, 56);
            DrawPanelText(Canvas, Font, bMonopolyDebt ? TEXT("BORÇ TASFİYESİ") : TEXT("TUR YÖNETİMİ"), FLinearColor::White,
                ActiveModalRect.X + Pad, ModalY, ModalMaxW, ModalMaxY);
            ModalY += LineStep + 8.0;
            if (bMonopolyDebt)
            {
                DrawPanelText(Canvas, Font, FString::Printf(TEXT("%s · %d TL borç"), *PlayerName(Snapshot.PendingDebt.DebtorPlayerId), Snapshot.PendingDebt.AmountOwed),
                    Ink, ActiveModalRect.X + Pad, ModalY, ModalMaxW, ModalMaxY);
                ModalY += LineStep;
            }
            const double Gap = 6.0;
            const double ButtonW = (ModalMaxW - 2.0 * Gap) / 3.0;
            const double X = ActiveModalRect.X + Pad;
            TArray<int32> Owned;
            if (Local && (Actions.bCanLiquidateAssets || Actions.bCanManageAssets))
            {
                for (const auto& Tile : Snapshot.Tiles)
                {
                    if (Tile.OwnerPlayerId == LocalPlayerId) Owned.Add(Tile.TileIndex);
                }
            }
            const int32 Selected = Owned.Contains(ManagedTileIndex) ? ManagedTileIndex : (Owned.IsEmpty() ? INDEX_NONE : Owned[0]);
            const auto* Tile = FindTile(Selected);
            const int32 Next = Owned.IsEmpty() ? INDEX_NONE : Owned[(Owned.Find(Selected) + 1) % Owned.Num()];
            ContextButton(TEXT("CityHud_OwnedAssets"), {X, ModalY, ButtonW, 28}, bOwnedAssetsOpen ? TEXT("Mülkü Gizle") : TEXT("Mülklerim"),
                !Owned.IsEmpty(), [this](ACityPlayerController&) { bOwnedAssetsOpen = !bOwnedAssetsOpen; });
            if (!bMonopolyDebt)
            {
                const auto* Partner = Snapshot.Players.FindByPredicate([this](const FCityMonopolyPlayerState& P)
                {
                    return P.PlayerId != LocalPlayerId && !P.bDisconnected && !P.bBankrupt;
                });
                ContextButton(TEXT("CityHud_TradeCompose"), {X + ButtonW + Gap, ModalY, ButtonW, 28}, TEXT("Takas"),
                    Actions.bCanManageAssets && Partner && !PendingTrade,
                    [this, PartnerId = Partner ? Partner->PlayerId : INDEX_NONE](ACityPlayerController&)
                    {
                        TradeDraft = {};
                        TradeTileCursor[0] = TradeTileCursor[1] = INDEX_NONE;
                        TradeDraft.FromPlayerId = LocalPlayerId;
                        TradeDraft.ToPlayerId = PartnerId;
                        bTradeComposerOpen = true;
                    });
                ContextButton(TEXT("CityHud_EndTurn"), {X + 2.0 * (ButtonW + Gap), ModalY, ButtonW, 28}, TEXT("Turu Bitir [E]"), Actions.bCanEndTurn,
                    [this](ACityPlayerController& PC) { PC.ServerMonopolyEndTurn(); bOwnedAssetsOpen = false; });
            }
            else
            {
                ContextButton(TEXT("CityHud_SettleDebt"), {X + ButtonW + Gap, ModalY, ButtonW, 28}, TEXT("Borcu Öde"),
                    Actions.bMustResolveDebt && Local && Local->Balance >= Snapshot.PendingDebt.AmountOwed,
                    [](ACityPlayerController& PC) { PC.ServerMonopolySettlePendingDebt(); });
                ContextButton(TEXT("CityHud_Bankrupt"), {X + 2.0 * (ButtonW + Gap), ModalY, ButtonW, 28}, TEXT("İflas Et"), Actions.bCanDeclareBankruptcy,
                    [](ACityPlayerController& PC) { PC.ServerMonopolyDeclareBankruptcy(); });
                if (Snapshot.PlayMode == ECityMatchPlayMode::Teams2v2 && Actions.bCanTransferCashToTeammate && Local && Local->Balance > 0)
                {
                    const auto* Mate = Snapshot.Players.FindByPredicate([Local](const FCityMonopolyPlayerState& P)
                    {
                        return P.PlayerId != Local->PlayerId && P.TeamId == Local->TeamId && !P.bBankrupt && !P.bDisconnected;
                    });
                    if (Mate)
                    {
                        const int32 Amount = FMath::Min(50, Local->Balance);
                        ContextButton(TEXT("CityHud_DebtTransfer"), {X, ModalY + 34.0, ModalMaxW, 28},
                            FString::Printf(TEXT("%s oyuncusuna %d TL aktar"), *Mate->DisplayName, Amount), true,
                            [To = Mate->PlayerId, Amount](ACityPlayerController& PC) { PC.ServerMonopolyTransferCashToTeammate(To, Amount); });
                        ModalY += 34.0;
                    }
                }
            }
            if (Tile && (bOwnedAssetsOpen || (bMonopolyDebt && Actions.bCanLiquidateAssets)))
            {
                ModalY += 35.0;
                ContextButton(TEXT("CityHud_CycleOwned"), {X, ModalY, ModalMaxW, 27}, Tile->Name + TEXT("  ›"), Owned.Num() > 1,
                    [this, Next](ACityPlayerController&) { ManagedTileIndex = Next; });
                ModalY += 33.0;
                ContextButton(TEXT("CityHud_Downgrade"), {X, ModalY, ButtonW, 28}, TEXT("Bina Sat"), Tile->bCanDowngrade,
                    [Selected](ACityPlayerController& PC) { PC.ServerMonopolyDowngradeProperty(Selected); });
                ContextButton(TEXT("CityHud_ManageMortgage"), {X + ButtonW + Gap, ModalY, ButtonW, 28}, TEXT("İpotek Et"),
                    !Tile->bMortgaged && Tile->Tier == ECityBuildingTier::Land && (Actions.bCanLiquidateAssets || Actions.bCanManageAssets),
                    [Selected](ACityPlayerController& PC) { PC.ServerMonopolyMortgageProperty(Selected); });
                if (!bMonopolyDebt)
                {
                    ContextButton(TEXT("CityHud_ManageBuild"), {X + 2.0 * (ButtonW + Gap), ModalY, ButtonW, 28}, TEXT("Bina İnşa Et"),
                        Tile->bCanBuild, [Selected](ACityPlayerController& PC) { PC.ServerMonopolyBuildProperty(Selected); });
                }
            }
        }
        else if (bRentModalOpen)
        {
            DrawPanelText(Canvas, Font, TEXT("KİRA BİLDİRİMİ"), TextAccent, ActiveModalRect.X + Pad, ModalY, ModalMaxW, ModalMaxY);
            ModalY += LineStep;
            const FString& DisplayRentText = RentModalMessage.IsEmpty() ? BannerMessage : RentModalMessage;
            DrawPanelText(Canvas, Font, DisplayRentText, SrgbLinear(34, 42, 56), ActiveModalRect.X + Pad, ModalY, ModalMaxW, ModalMaxY);
        }
    }

    if (Controller && Snapshot.bActive && Snapshot.Phase == ECityMatchPhase::InGame &&
        !bMonopolyAuction && !bMonopolyDebt && !bMonopolyPostMove && !bShowTrade && !bShowJail && !IsAnyCardModalOpen())
    {
        double MouseX = 0.0;
        double MouseY = 0.0;
        const auto* Board = Cast<ABoardGenerator>(Controller->GetViewTarget());
        FVector RayOrigin;
        FVector RayDirection;
        FVector TilePlane;
        const FCityMonopolyTileState* HoveredTile = nullptr;
        if (Board && Controller->GetMousePosition(MouseX, MouseY) &&
            Controller->DeprojectMousePositionToWorld(RayOrigin, RayDirection) && Board->GetTileWorldCenter(0, TilePlane) &&
            !FMath::IsNearlyZero(RayDirection.Z))
        {
            const double Distance = (TilePlane.Z + Board->GetTileHeight() * 0.5 - RayOrigin.Z) / RayDirection.Z;
            const FTransform& BoardTransform = Board->GetActorTransform();
            const FVector LocalHit = BoardTransform.InverseTransformPosition(RayOrigin + RayDirection * Distance);
            double BestDistance = TNumericLimits<double>::Max();
            if (Distance > 0.0)
            {
                for (const auto& Tile : Snapshot.Tiles)
                {
                    FVector Center;
                    if (!Board->GetTileWorldCenter(Tile.TileIndex, Center))
                    {
                        continue;
                    }
                    const FVector Delta = LocalHit - BoardTransform.InverseTransformPosition(Center);
                    const double Radius = Board->GetTileSize() * 0.53;
                    if (FMath::Abs(Delta.X) <= Radius && FMath::Abs(Delta.Y) <= Radius && Delta.SizeSquared2D() < BestDistance)
                    {
                        BestDistance = Delta.SizeSquared2D();
                        HoveredTile = &Tile;
                    }
                }
            }
        }
        const auto* Inspected = FindTile(InspectedTileIndex);
        const auto* Tile = Inspected ? Inspected : HoveredTile;
        if (Tile)
        {
            const double Width = FMath::Min(300.0, static_cast<double>(Canvas->SizeX) - 24.0);
            const double Height = Inspected ? 194.0 : 75.0;
            const double PreferredX = Inspected ? (Canvas->SizeX - Width) * 0.5 : MouseX + 14.0;
            const double PreferredY = Inspected ? (Canvas->SizeY - Height) * 0.5 : MouseY + 14.0;
            const CityGames::FRect2D Rect{
                FMath::Clamp(PreferredX, 10.0, FMath::Max(10.0, Canvas->SizeX - Width - 10.0)),
                FMath::Clamp(PreferredY, 10.0, FMath::Max(10.0, Canvas->SizeY - Height - 10.0)), Width, Height};
            const auto Profile = CityGames::GetPawnVisualProfile(Tile->OwnerProfileIndex);
            const FLinearColor Accent = Profile ? FLinearColor(Profile->Color.R, Profile->Color.G, Profile->Color.B) : SrgbLinear(62, 105, 111);
            DrawCreamCardFrame(Canvas, Rect, Accent, 25.0);
            DrawPanelText(Canvas, Font, Tile->Name, FLinearColor::White, Rect.X + 9.0, Rect.Y + 5.0, Width - 18.0, Rect.Y + 25.0);
            const FString OwnerLabel = Tile->OwnerPlayerId >= 0
                ? FString::Printf(TEXT("%d · %s"), Tile->OwnerPlayerNumber, *PlayerName(Tile->OwnerPlayerId))
                : FString(TEXT("Sahipsiz"));
            const auto Ink = SrgbLinear(34, 42, 56);
            const int32 Tier = FMath::Clamp(static_cast<int32>(Tile->Tier), 0, 4);
            const TCHAR* Tiers[] = {TEXT("Arsa"), TEXT("Ev"), TEXT("Apartman"), TEXT("Site"), TEXT("Gökdelen")};
            DrawPanelText(Canvas, Font, FString::Printf(TEXT("%s · %s%s"), *OwnerLabel, Tiers[Tier], Tile->bMortgaged ? TEXT(" · İpotekli") : TEXT("")),
                Ink, Rect.X + 9.0, Rect.Y + 31.0, Width - 18.0, Rect.Y + Height);
            if (Inspected)
            {
                for (int32 Index = 0; Index < 5; ++Index)
                {
                    const int64 Rent = static_cast<int64>(Tile->BaseRent) *
                        CityGames::GetTierRentMultiplier(static_cast<CityGames::EBuildingTier>(Index));
                    const double Y = Rect.Y + 54.0 + Index * 17.0;
                    DrawPanelText(Canvas, Font, FString::Printf(TEXT("%s · %lld TL%s"), Tiers[Index], Rent, Index == Tier ? TEXT(" · Mevcut") : TEXT("")),
                        Ink, Rect.X + 9.0, Y, Width - 18.0, Rect.Y + 150.0);
                }
                ContextButton(TEXT("CityHud_CloseDeed"), {Rect.X + 9.0, Rect.Y + 156.0, Width - 18.0, 28}, TEXT("Kapat"), true,
                    [this](ACityPlayerController&) { InspectedTileIndex = INDEX_NONE; });
            }
            else
            {
                const float W = static_cast<float>(Board->GetTileSize() * 0.5);
                // Keep the click target at the tile; the tooltip is intentionally offset from the pointer.
                const double HitW = FMath::Clamp(static_cast<double>(W), 12.0, 28.0);
                const FName Name(TEXT("CityHud_InspectTile"));
                ContextActions.Add(Name, [this, TileId = Tile->TileIndex](ACityPlayerController&) { InspectedTileIndex = TileId; });
                AddHitBox(FVector2D(MouseX - HitW * 0.5, MouseY - HitW * 0.5), FVector2D(HitW, HitW), Name, false, -1);
            }
        }
    }

    // Top-right compact camera mode buttons (hidden while any modal/end-screen/lobby covers the viewport)
    if (!bShowEndScreen && !bClassicLobby && !bPurchaseModalOpen && !bExtraCardModalOpen && !bRentModalOpen)
    {
        const int32 VW = static_cast<int32>(Canvas->SizeX);
        const int32 VH = static_cast<int32>(Canvas->SizeY);
        const ABoardGenerator* BoardActor = Cast<ABoardGenerator>(UGameplayStatics::GetActorOfClass(GetWorld(), ABoardGenerator::StaticClass()));
        const bool bOrbit = BoardActor && BoardActor->GetCameraMode() == ECityCameraMode::FreeOrbit;
        const FString CamLabel = bOrbit ? TEXT("Serbest [C]") : TEXT("İzometrik [C]");
        DrawButton(
            this,
            Canvas,
            Font,
            HitBoxCameraToggle,
            FromBox2D(ComputeCameraToggleRect(VW, VH)),
            CamLabel,
            true,
            HoveredHitBoxName == HitBoxCameraToggle,
            bOrbit ? SrgbLinear(44, 128, 178, 238) : SrgbLinear(36, 52, 74, 224),
            SrgbLinear(132, 186, 232, 235));
        DrawButton(
            this,
            Canvas,
            Font,
            HitBoxCameraReset,
            FromBox2D(ComputeCameraResetRect(VW, VH)),
            TEXT("Sıfırla [R]"),
            true,
            HoveredHitBoxName == HitBoxCameraReset,
            SrgbLinear(36, 52, 74, 224),
            SrgbLinear(132, 186, 232, 235));
    }

    // Top-center stacked event toast notifications (using CityGames::MaxToastNotifications + 512x512 PNG icons; hidden on end screen)
    if (!bShowEndScreen && ActiveToasts.Num() > 0 && Canvas->SizeY >= 360.0f)
    {
        const bool bNarrowView = Canvas->SizeX < 900.0f;
        const double MaxPillW = FMath::Min(440.0, static_cast<double>(Canvas->SizeX) * (bNarrowView ? 0.88 : 0.46));
        const double PillH = 30.0;
        double ToastY = bNarrowView ? (0.20 * static_cast<double>(Canvas->SizeY) + 40.0) : 50.0;
        const int32 MaxToasts = bNarrowView ? 2 : CityGames::MaxToastNotifications;
        for (int32 i = 0; i < ActiveToasts.Num() && i < MaxToasts; ++i)
        {
            const FCityToastMessage& Toast = ActiveToasts[i];
            UTexture2D* ToastIcon = GetOrLoadUiIcon(GetToastIconFileName(Toast.Kind));
            const double IconW = 22.0;
            float Tw = 0.0f, Th = 0.0f;
            if (Font)
            {
                Canvas->TextSize(Font, Toast.Text, Tw, Th);
            }
            const double PillW = FMath::Clamp(static_cast<double>(Tw) + 34.0 + IconW + (ToastIcon ? 6.0 : 0.0), 160.0, MaxPillW);
            const double PillX = (static_cast<double>(Canvas->SizeX) - PillW) * 0.5;
            const FLinearColor Accent = GetToastAccentColor(Toast.Kind);
            DrawPanelRect(Canvas, {PillX, ToastY, PillW, PillH}, SrgbLinear(25, 42, 51, 242), SrgbLinear(85, 119, 125));
            FillSolidRect(Canvas, PillX, ToastY, 5.0, PillH, Accent);
            FillSolidRect(Canvas, PillX, ToastY + PillH - 1.0, PillW, 1.0, SrgbLinear(112, 148, 184, 180));
            double TextX = PillX + 12.0;
            if (ToastIcon)
            {
                DrawUiIconTexture(Canvas, ToastIcon, TextX, ToastY + (PillH - IconW) * 0.5, IconW, IconW);
                TextX += IconW + 6.0;
            }
            if (!ToastIcon) {
                FillSolidRect(Canvas, TextX, ToastY + 11.0, 8.0, 8.0, Accent);
                TextX += 14.0;
            }
            DrawPanelText(Canvas, Font, Toast.Text, FLinearColor(0.96f, 0.98f, 1.0f, 1.0f), TextX, ToastY + 7.0, PillW - (TextX - PillX) - 10.0, ToastY + PillH);
            ToastY += PillH + 5.0;
        }
    }
}

bool ACityHud::ComputeAndVerifyLayout(int32 ViewportWidth, int32 ViewportHeight) const
{
    const CityGames::FScreenResolution Res{ViewportWidth, ViewportHeight};
    const CityGames::FHudLayoutZones Zones = CityGames::ComputeHudLayout(Res);
    return CityGames::VerifyHudLayoutNonOverlapping(Zones, Res);
}

bool ACityHud::FormatServerDice(int32 ServerDie1, int32 ServerDie2, int32& OutTotal) const
{
    const CityGames::FDicePresentation Presentation = CityGames::BuildDicePresentation(ServerDie1, ServerDie2);
    OutTotal = Presentation.bValid ? Presentation.Total : 0;
    return Presentation.bValid;
}

TArray<int32> ACityHud::BuildWrapAnimationPath(int32 FromTile, int32 ToTile, double StepDurationSec) const
{
    const CityGames::FMoveAnimationTrack Track = CityGames::BuildPawnMoveAnimation(FromTile, ToTile, StepDurationSec);
    TArray<int32> Result;
    Result.Reserve(static_cast<int32>(Track.StepTiles.size()));
    for (int Tile : Track.StepTiles)
    {
        Result.Add(Tile);
    }
    return Result;
}

bool ACityHud::EvaluateRollButtonEnabled(int32 InLocalPlayerId, int32 InActivePlayerId, int32 TurnNumber, bool bRollInFlight) const
{
    const CityGames::FTurnHudState TurnHud = CityGames::BuildTurnHudState(
        InLocalPlayerId,
        InActivePlayerId,
        TurnNumber,
        bRollInFlight,
        LastServerDie1,
        LastServerDie2);
    return TurnHud.bRollButtonEnabled;
}

void ACityHud::OpenPurchaseModal(const FCityPendingOffer& Offer)
{
    if (Offer.bVisible)
    {
        bRentModalOpen = false;
        CloseCardModal();
    }
    bPurchaseModalOpen = Offer.bVisible;
    ActiveOffer = Offer.bVisible ? Offer : FCityPendingOffer();
}

void ACityHud::OpenRentModal(const FString& Banner)
{
    bPurchaseModalOpen = false;
    CloseCardModal();
    ActiveOffer = FCityPendingOffer();
    bRentModalOpen = true;
    RentModalMessage = Banner;
    RentModalExpireWorldTime = GetWorld() ? (GetWorld()->GetTimeSeconds() + 4.0) : 0.0;
}

void ACityHud::CloseRentModal()
{
    bRentModalOpen = false;
    RentModalMessage.Empty();
    RentModalExpireWorldTime = 0.0;
}

void ACityHud::CloseAllModals()
{
    bPurchaseModalOpen = false;
    CloseCardModal();
    CloseRentModal();
    ActiveOffer = FCityPendingOffer();
}

void ACityHud::ApplyEndGameSnapshot(ECityEndReason Reason, const TArray<FCityPlayerSummary>& Players)
{
    CloseCardModal();
    const std::vector<CityGames::FPlayerStandingUi> SharedPlayers = ToSharedStandings(Players, false);
    const CityGames::FEndGameScreenState ScreenState = CityGames::BuildEndGameScreen(ToSharedEndReason(Reason), SharedPlayers);
    ApplySharedScreenToHud(*this, ScreenState, Players);
}

void ACityHud::ApplyDisconnectCleanup(int32 DisconnectedPlayerId, bool /*bWasHost*/, TArray<FCityPlayerSummary>& InOutPlayers)
{
    const FCityPlayerSummary* MatchedPlayer = nullptr;
    for (const FCityPlayerSummary& Player : InOutPlayers)
    {
        if (Player.PlayerId == DisconnectedPlayerId)
        {
            MatchedPlayer = &Player;
            break;
        }
    }

    if (MatchedPlayer == nullptr ||
        MatchedPlayer->bDisconnected ||
        bShowEndScreen ||
        EndReason != ECityEndReason::Ongoing)
    {
        return;
    }

    const bool bAuthoritativeHost = MatchedPlayer->bIsHost;
    CityGames::FEndGameScreenState ScreenState = BuildSharedEndScreenFromHud(*this);
    std::vector<CityGames::FPlayerStandingUi> SharedPlayers = ToSharedStandings(InOutPlayers, false);

    CityGames::ApplyPlayerDisconnectCleanup(ScreenState, DisconnectedPlayerId, bAuthoritativeHost, SharedPlayers);

    for (const CityGames::FPlayerStandingUi& SharedPlayer : SharedPlayers)
    {
        for (FCityPlayerSummary& Player : InOutPlayers)
        {
            if (Player.PlayerId == SharedPlayer.PlayerId)
            {
                Player.bDisconnected = SharedPlayer.bDisconnected;
                Player.PropertyValue = SharedPlayer.PropertyValue;
                if (Player.bDisconnected)
                {
                    Player.OwnedPropertyCount = 0;
                }
                Player.NetWorth = static_cast<int64>(CityGames::ComputeStandingNetWorth64(Player.Balance, Player.PropertyValue));
            }
        }
    }

    ApplySharedScreenToHud(*this, ScreenState, InOutPlayers);
    if (!ScreenState.bShowEndScreen)
    {
        BannerMessage = TEXT("Bir oyuncunun bağlantısı koptu. Sunucudan yeni tur bekleniyor.");
    }
}

void ACityHud::TriggerReturnToMainMenu()
{
    const CityGames::FEndGameScreenState ResetState = CityGames::ResetForMainMenu();
    const TArray<FCityPlayerSummary> EmptyPlayers;
    ApplySharedScreenToHud(*this, ResetState, EmptyPlayers);
    BannerMessage.Empty();
    RentModalMessage.Empty();
    RentModalExpireWorldTime = 0.0;
    SortedStandings.Empty();
    ActiveOffer = FCityPendingOffer();
    LastServerDie1 = 0;
    LastServerDie2 = 0;
    LocalPlayerId = -1;
    ActivePlayerId = -1;
    ResetTransientHudObservers();
    LastObservedMatchPhase = ECityMatchPhase::MainMenu;
    LastMonopolyRpcWorldTime = -10.0;
}

bool ACityHud::MatchesEndScreenState(const ACityHud* Other) const
{
    if (!Other)
    {
        return false;
    }

    const CityGames::FEndGameScreenState SelfState = BuildSharedEndScreenFromHud(*this);
    const CityGames::FEndGameScreenState OtherState = BuildSharedEndScreenFromHud(*Other);
    return CityGames::AreEndScreensIdentical(SelfState, OtherState);
}
