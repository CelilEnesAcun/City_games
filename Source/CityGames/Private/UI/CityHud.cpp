#include "UI/CityHud.h"

#include "Game/CityGameState.h"
#include "Game/CityPlayerController.h"

#include "CanvasItem.h"
#include "Containers/StringConv.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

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
    const FName HitBoxHostLan(TEXT("CityHud_HostLan"));
    const FName HitBoxStartMatch(TEXT("CityHud_StartMatch"));
    const FName HitBoxReturnToLobby(TEXT("CityHud_ReturnToLobby"));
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
        const double CardW = SideSpaceLeft - 2.0 * PadX;
        const double RightX = Zones.BoardOuter.X + Zones.BoardOuter.Width + PadX;
        const double BoardY = Zones.BoardOuter.Y;
        const double BoardH = Zones.BoardOuter.Height;
        const double CardH = FMath::Clamp(BoardH * 0.22, 84.0, 190.0);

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
        const double GapX = 0.02 * W;
        const double GapSmall = FMath::Max(4.0, 0.008 * H);
        const double UsableW = W - 2.0 * PadX;
        const double HalfW = (UsableW - GapX) * 0.5;
        const double TopBandH = 0.18 * H;
        const double TopCardH = TopBandH * 0.54;
        const double BottomY = Zones.PlayerListPanel.Y;
        const double BottomBandH = Zones.PlayerListPanel.Height;
        const double BotCardH = (ClampedCount >= 5) ? ((BottomBandH - GapSmall) * 0.50) : BottomBandH;
        const double FifthW = UsableW * 0.60;

        const CityGames::FRect2D Slots[5] = {
            { PadX,                                PadY,                        HalfW,  TopCardH }, // 0: Top-Left
            { PadX + HalfW + GapX,                 PadY,                        HalfW,  TopCardH }, // 1: Top-Right
            { PadX,                                BottomY,                     HalfW,  BotCardH }, // 2: Bottom-Left
            { PadX + HalfW + GapX,                 BottomY,                     HalfW,  BotCardH }, // 3: Bottom-Right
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
        const double CardH = FMath::Clamp(BoardH * 0.22, 84.0, 190.0);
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

    if (BoxName == HitBoxRollDice)
    {
        return Controller->TriggerRollAction();
    }
    if (BoxName == HitBoxBuyProperty)
    {
        return Controller->TriggerBuyAction();
    }
    if (BoxName == HitBoxPassProperty)
    {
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
        LocalPlayerId = ViewerId >= 0 ? ViewerId : GS->ActivePlayerId;
        ApplyMonopolySnapshot(GS->BuildLocalMonopolyHudSnapshot(LocalPlayerId));
        if (GS->RecentVisualEvents.Num() > 0)
        {
            for (int32 i = GS->RecentVisualEvents.Num() - 1; i >= 0; --i)
            {
                if (GS->RecentVisualEvents[i].Kind == ECityMonopolyVisualEventKind::CardDrawn)
                {
                    LastCardDrawnBanner = GS->RecentVisualEvents[i].Message;
                    break;
                }
            }
        }
        return;
    }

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

    if (!Canvas)
    {
        return;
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
    const FLinearColor ModalBg(0.08f, 0.10f, 0.16f, 0.94f);
    const FLinearColor ModalBorder(0.95f, 0.78f, 0.28f, 0.95f);
    const FLinearColor TextPrimary(0.95f, 0.97f, 1.0f, 1.0f);
    const FLinearColor TextAccent(0.98f, 0.84f, 0.36f, 1.0f);
    const double Pad = bLargeViewport ? 16.0 : 12.0;
    const double LineStep = bLargeViewport ? 26.0 : 20.0;

    const UWorld* World = GetWorld();
    const ACityGameState* State = World ? World->GetGameState<ACityGameState>() : nullptr;
    const ACityPlayerController* Controller = Cast<ACityPlayerController>(GetOwningPlayerController());
    const bool bClassicLobby = State && !State->bMonopolyModeActive &&
        (State->MatchPhase == ECityMatchPhase::MainMenu || State->MatchPhase == ECityMatchPhase::Lobby);

    const bool bUseClassicCornerHud = !ActiveMonopolySnapshot.bActive;
    if (bUseClassicCornerHud)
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
            DrawPanelText(Canvas, Font, P.DisplayName + RoleTag, bActive ? TextAccent : TextPrimary, TextX, CardRect.Y + CardPad, TextMaxW, CardMaxY);

            FString StateLine;
            if (P.bDisconnected) StateLine = TEXT("Koptu");
            else if (P.bBankrupt) StateLine = TEXT("İflas");
            else if (bActive) StateLine = TEXT("SIRA SENDE / AKTİF");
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
            if (!bNarrowLayout && CardRect.Height >= SmallStep * 3.8)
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

        // Action & Dice Panel (middle-left on wide, upper compact strip on narrow)
        const CityGames::FRect2D ActionRect = FromBox2D(ComputeActionPanelRect(W, H));
        DrawPanelRect(Canvas, ActionRect, PanelBg, PanelBorder);
        const double ActPad = bNarrowLayout ? 6.0 : Pad;
        const double ActMaxW = ActionRect.Width - ActPad * 2.0;
        const double ActMaxY = ActionRect.Y + ActionRect.Height - ActPad;

        int32 DiceTotal = 0;
        const bool bValidDice = FormatServerDice(LastServerDie1, LastServerDie2, DiceTotal);
        const FString DiceStr = bValidDice
            ? FString::Printf(TEXT("Zar: %d + %d = %d"), LastServerDie1, LastServerDie2, DiceTotal)
            : TEXT("Zar: -");

        if (bNarrowLayout)
        {
            const double BtnW = FMath::Min(170.0, ActMaxW * 0.42);
            const double BtnH = FMath::Clamp(ActionRect.Height - ActPad * 2.0, 26.0, 40.0);
            const CityGames::FRect2D InfoRect{ ActionRect.X + ActPad, ActionRect.Y + ActPad, ActMaxW - BtnW - 8.0, ActionRect.Height - ActPad * 2.0 };
            const FString Header = bClassicLobby
                ? FString::Printf(TEXT("LAN LOBİSİ (%d/5) | %s"), State ? State->PlayerSummaries.Num() : 0, *DiceStr)
                : FString::Printf(TEXT("Aktif: P%d | %s"), ActivePlayerId, *DiceStr);
            DrawPanelText(Canvas, Font, Header, TextAccent, InfoRect.X, InfoRect.Y, InfoRect.Width, ActMaxY);
            if (!BannerMessage.IsEmpty() && !bClassicLobby)
            {
                DrawPanelText(Canvas, Font, BannerMessage, TextPrimary, InfoRect.X, InfoRect.Y + 16.0, InfoRect.Width, ActMaxY);
            }
            const CityGames::FRect2D BtnRect{ ActionRect.X + ActionRect.Width - ActPad - BtnW, ActionRect.Y + (ActionRect.Height - BtnH) * 0.5, BtnW, BtnH };
            if (bClassicLobby && Controller)
            {
                if (GetNetMode() == NM_Standalone)
                {
                    DrawButton(this, Canvas, Font, HitBoxHostLan, BtnRect, TEXT("Oda Kur (F5)"), true, HoveredHitBoxName == HitBoxHostLan, FLinearColor(0.18f, 0.45f, 0.78f, 0.95f), FLinearColor(0.45f, 0.75f, 1.0f, 1.0f));
                }
                else if (GetNetMode() == NM_ListenServer)
                {
                    DrawButton(this, Canvas, Font, HitBoxStartMatch, BtnRect, TEXT("Maçı Başlat"), Controller->CanLocalStartLanMatch(), HoveredHitBoxName == HitBoxStartMatch, FLinearColor(0.16f, 0.58f, 0.34f, 0.95f), FLinearColor(0.40f, 0.92f, 0.56f, 1.0f));
                }
            }
            else if (!bShowEndScreen)
            {
                DrawButton(this, Canvas, Font, HitBoxRollDice, BtnRect, TEXT("Zar At (Boşluk)"), bRollButtonEnabled, HoveredHitBoxName == HitBoxRollDice, FLinearColor(0.16f, 0.58f, 0.34f, 0.95f), FLinearColor(0.40f, 0.92f, 0.56f, 1.0f));
            }
        }
        else
        {
            double Y = ActionRect.Y + ActPad;
            DrawPanelText(Canvas, Font, bClassicLobby ? TEXT("LAN LOBİSİ") : TEXT("AKTİF TUR"), TextAccent, ActionRect.X + ActPad, Y, ActMaxW, ActMaxY);
            Y += LineStep;
            DrawPanelText(
                Canvas,
                Font,
                bClassicLobby
                    ? FString::Printf(TEXT("Oyuncular: %d / 5"), State ? State->PlayerSummaries.Num() : 0)
                    : FString::Printf(TEXT("Aktif: P%d | Sen: P%d"), ActivePlayerId, LocalPlayerId),
                TextPrimary,
                ActionRect.X + ActPad,
                Y,
                ActMaxW,
                ActMaxY);
            Y += LineStep;
            DrawPanelText(Canvas, Font, DiceStr, TextAccent, ActionRect.X + ActPad, Y, ActMaxW, ActMaxY);
            Y += LineStep + 4.0;
            if (!bClassicLobby && !BannerMessage.IsEmpty())
            {
                DrawPanelText(Canvas, Font, BannerMessage, TextPrimary, ActionRect.X + ActPad, Y, ActMaxW, ActMaxY - 48.0);
            }
            if (bClassicLobby && Controller && Controller->IsInConnectionError())
            {
                DrawPanelText(Canvas, Font, Controller->GetLastLanError(), FLinearColor(1.0f, 0.52f, 0.48f, 1.0f), ActionRect.X + ActPad, Y, ActMaxW, ActMaxY - 48.0);
            }

            const double BtnH = bLargeViewport ? 44.0 : 36.0;
            const CityGames::FRect2D BtnRect{ ActionRect.X + ActPad, FMath::Max(Y + 4.0, ActionRect.Y + ActionRect.Height - ActPad - BtnH), ActMaxW, BtnH };
            if (bClassicLobby && Controller)
            {
                if (GetNetMode() == NM_Standalone)
                {
                    DrawButton(this, Canvas, Font, HitBoxHostLan, BtnRect, TEXT("Oda Kur (F5)"), true, HoveredHitBoxName == HitBoxHostLan, FLinearColor(0.18f, 0.45f, 0.78f, 0.95f), FLinearColor(0.45f, 0.75f, 1.0f, 1.0f));
                }
                else if (GetNetMode() == NM_ListenServer)
                {
                    DrawButton(this, Canvas, Font, HitBoxStartMatch, BtnRect, TEXT("Maçı Başlat (Enter)"), Controller->CanLocalStartLanMatch(), HoveredHitBoxName == HitBoxStartMatch, FLinearColor(0.16f, 0.58f, 0.34f, 0.95f), FLinearColor(0.40f, 0.92f, 0.56f, 1.0f));
                }
                else
                {
                    DrawPanelText(Canvas, Font, TEXT("Kurucu maçı başlatacak..."), TextPrimary, BtnRect.X, BtnRect.Y + 8.0, BtnRect.Width, ActMaxY);
                }
            }
            else if (!bShowEndScreen)
            {
                DrawButton(this, Canvas, Font, HitBoxRollDice, BtnRect, TEXT("Zar At (Boşluk)"), bRollButtonEnabled, HoveredHitBoxName == HitBoxRollDice, FLinearColor(0.16f, 0.58f, 0.34f, 0.95f), FLinearColor(0.40f, 0.92f, 0.56f, 1.0f));
            }
        }
    }
    else
    {
        // Monopoly mode retains its existing 3-panel HUD layout.
        DrawPanelRect(Canvas, Zones.ActiveTurnPanel, PanelBg, PanelBorder);
        const double TurnMaxW = Zones.ActiveTurnPanel.Width - Pad * 2.0;
        const double TurnMaxY = Zones.ActiveTurnPanel.Y + Zones.ActiveTurnPanel.Height - Pad;
        const FString ThemeHeader = FString::Printf(
            TEXT("MONOPOLY — %s | Tur %d/%d"),
            ActiveMonopolySnapshot.Theme == ECityBoardTheme::Europe ? TEXT("Avrupa") : (ActiveMonopolySnapshot.Theme == ECityBoardTheme::Turkey ? TEXT("Türkiye") : TEXT("Dünya Turu")),
            ActiveMonopolySnapshot.RoundNumber,
            ActiveMonopolySnapshot.MaxRounds);
        DrawPanelText(Canvas, Font, ThemeHeader, TextAccent, Zones.ActiveTurnPanel.X + Pad, Zones.ActiveTurnPanel.Y + Pad, TurnMaxW, TurnMaxY);
        DrawPanelText(
            Canvas,
            Font,
            FString::Printf(
                TEXT("Aktif: P%d | Yerel: P%d | %s | Mez.: %s"),
                ActivePlayerId,
                LocalPlayerId,
                ActiveMonopolySnapshot.PlayMode == ECityMatchPlayMode::Teams2v2 ? TEXT("2v2") : TEXT("Bireysel"),
                ActiveMonopolySnapshot.bAuctionsEnabled ? TEXT("Açık") : TEXT("Kapalı")),
            TextPrimary,
            Zones.ActiveTurnPanel.X + Pad,
            Zones.ActiveTurnPanel.Y + Pad + LineStep,
            TurnMaxW,
            TurnMaxY);
        if (!BannerMessage.IsEmpty())
        {
            DrawPanelText(Canvas, Font, BannerMessage, TextPrimary, Zones.ActiveTurnPanel.X + Pad, Zones.ActiveTurnPanel.Y + Pad + LineStep * 2.0, TurnMaxW, TurnMaxY);
        }
        if (!LastCardDrawnBanner.IsEmpty())
        {
            DrawPanelText(Canvas, Font, FString::Printf(TEXT("Son Kart: %s"), *LastCardDrawnBanner), TextAccent, Zones.ActiveTurnPanel.X + Pad, Zones.ActiveTurnPanel.Y + Pad + LineStep * 3.0, TurnMaxW, TurnMaxY);
        }

        DrawPanelRect(Canvas, Zones.DiceActionPanel, PanelBg, PanelBorder);
        const double DiceMaxW = Zones.DiceActionPanel.Width - Pad * 2.0;
        const double DiceMaxY = Zones.DiceActionPanel.Y + Zones.DiceActionPanel.Height - Pad;
        DrawPanelText(Canvas, Font, TEXT("ZAR ALANI"), TextAccent, Zones.DiceActionPanel.X + Pad, Zones.DiceActionPanel.Y + Pad, DiceMaxW, DiceMaxY);
        DrawPanelText(
            Canvas,
            Font,
            bRollButtonEnabled ? TEXT("[ZAR AT] Aktif") : TEXT("[ZAR AT] Kapalı"),
            bRollButtonEnabled ? FLinearColor(0.35f, 0.92f, 0.45f, 1.0f) : FLinearColor(0.65f, 0.65f, 0.68f, 1.0f),
            Zones.DiceActionPanel.X + Pad,
            Zones.DiceActionPanel.Y + Pad + LineStep,
            DiceMaxW,
            DiceMaxY);
        int32 DiceTotal = 0;
        if (FormatServerDice(LastServerDie1, LastServerDie2, DiceTotal))
        {
            DrawPanelText(Canvas, Font, FString::Printf(TEXT("Zar: %d + %d = %d"), LastServerDie1, LastServerDie2, DiceTotal), TextPrimary, Zones.DiceActionPanel.X + Pad, Zones.DiceActionPanel.Y + Pad + LineStep * 2.0, DiceMaxW, DiceMaxY);
        }
        else
        {
            DrawPanelText(Canvas, Font, TEXT("Zar: -"), TextPrimary, Zones.DiceActionPanel.X + Pad, Zones.DiceActionPanel.Y + Pad + LineStep * 2.0, DiceMaxW, DiceMaxY);
        }

        DrawPanelRect(Canvas, Zones.PlayerListPanel, PanelBg, PanelBorder);
        const double ListMaxW = Zones.PlayerListPanel.Width - Pad * 2.0;
        const double ListMaxY = Zones.PlayerListPanel.Y + Zones.PlayerListPanel.Height - Pad;
        DrawPanelText(Canvas, Font, TEXT("OYUNCULAR"), TextAccent, Zones.PlayerListPanel.X + Pad, Zones.PlayerListPanel.Y + Pad, ListMaxW, ListMaxY);
        double PlayerRowY = Zones.PlayerListPanel.Y + Pad + LineStep;
        for (int32 Index = 0; Index < SortedStandings.Num(); ++Index)
        {
            if (PlayerRowY + LineStep > ListMaxY)
            {
                break;
            }
            const FCityPlayerSummary& Player = SortedStandings[Index];
            const FString StatusTag = Player.bDisconnected ? TEXT(" [Koptu]") : (Player.bBankrupt ? TEXT(" [Iflas]") : TEXT(""));
            const FString RowPrefix = bShowEndScreen ? FString::Printf(TEXT("%d."), Index + 1) : FString::Printf(TEXT("[P%d]"), Player.PlayerId);
            DrawPanelText(
                Canvas,
                Font,
                FString::Printf(TEXT("%s %s | Nakit: %d | Servet: %lld%s"), *RowPrefix, *Player.DisplayName, Player.Balance, static_cast<long long>(Player.NetWorth), *StatusTag),
                Player.bIsActiveTurn ? TextAccent : TextPrimary,
                Zones.PlayerListPanel.X + Pad,
                PlayerRowY,
                ListMaxW,
                ListMaxY);
            PlayerRowY += LineStep;
        }
    }

    // Center 9x9 safe area: Lobby / Monopoly sub-phase / Purchase / Rent / End-game modal
    const bool bMonopolyLobby = ActiveMonopolySnapshot.bActive && ActiveMonopolySnapshot.Phase == ECityMatchPhase::Lobby;
    const bool bMonopolyAuction = ActiveMonopolySnapshot.bActive && ActiveMonopolySnapshot.SubPhase == ECityMonopolySubPhase::AwaitingAuctionBids;
    const bool bMonopolyDebt = ActiveMonopolySnapshot.bActive && ActiveMonopolySnapshot.SubPhase == ECityMonopolySubPhase::AwaitingDebtLiquidation;
    const bool bMonopolyPostMove = ActiveMonopolySnapshot.bActive && ActiveMonopolySnapshot.SubPhase == ECityMonopolySubPhase::PostMoveManagement;
    if (bShowEndScreen || bPurchaseModalOpen || bRentModalOpen || bMonopolyLobby || bMonopolyAuction || bMonopolyDebt || bMonopolyPostMove)
    {
        CityGames::FRect2D ActiveModalRect = Zones.ModalDialogZone;
        if (!bShowEndScreen && !bPurchaseModalOpen && !bRentModalOpen && !bMonopolyLobby && !bMonopolyAuction && !bMonopolyDebt && bMonopolyPostMove)
        {
            // Keep the board and inner city labels unobstructed during post-move management.
            ActiveModalRect.Width = FMath::Min(ActiveModalRect.Width, 340.0);
            ActiveModalRect.X = Zones.ModalDialogZone.X + (Zones.ModalDialogZone.Width - ActiveModalRect.Width) * 0.5;
            ActiveModalRect.Height = LineStep * 2.0 + Pad * 2.5;
        }
        DrawPanelRect(Canvas, ActiveModalRect, ModalBg, ModalBorder);
        if (bPurchaseModalOpen && !bShowEndScreen)
        {
            static const FLinearColor SideBandColors[4] = {
                FLinearColor(0.84f, 0.42f, 0.22f, 1.0f), // bottom edge warm terracotta
                FLinearColor(0.82f, 0.24f, 0.56f, 1.0f), // right edge magenta
                FLinearColor(0.90f, 0.26f, 0.20f, 1.0f), // top edge crimson
                FLinearColor(0.18f, 0.52f, 0.86f, 1.0f), // left edge royal blue
            };
            const int32 SideIdx = (ActiveOffer.TileIndex >= 0 && ActiveOffer.TileIndex < 40) ? (ActiveOffer.TileIndex / 10) : 0;
            const CityGames::FRect2D HeaderBand{ ActiveModalRect.X + 1.0, ActiveModalRect.Y + 1.0, ActiveModalRect.Width - 2.0, 7.0 };
            DrawPanelRect(Canvas, HeaderBand, SideBandColors[SideIdx], SideBandColors[SideIdx]);
        }
        const double ModalMaxW = ActiveModalRect.Width - Pad * 2.0;
        const double ModalMaxY = ActiveModalRect.Y + ActiveModalRect.Height - Pad;
        double ModalY = ActiveModalRect.Y + Pad;

        if (bShowEndScreen)
        {
            DrawPanelText(Canvas, Font, TEXT("OYUN SONU"), TextAccent, Zones.ModalDialogZone.X + Pad, ModalY, ModalMaxW, ModalMaxY);
            ModalY += LineStep;
            if (!BannerMessage.IsEmpty())
            {
                DrawPanelText(Canvas, Font, BannerMessage, TextPrimary, Zones.ModalDialogZone.X + Pad, ModalY, ModalMaxW, ModalMaxY);
                ModalY += LineStep;
            }
            DrawPanelText(
                Canvas,
                Font,
                WinnerPlayerId >= 0
                    ? FString::Printf(TEXT("Kazanan Oyuncu ID: %d"), WinnerPlayerId)
                    : TEXT("Kazanan yok"),
                TextAccent,
                Zones.ModalDialogZone.X + Pad,
                ModalY,
                ModalMaxW,
                ModalMaxY);
            ModalY += LineStep;

            for (int32 Index = 0; Index < SortedStandings.Num(); ++Index)
            {
                if (ModalY + LineStep > ModalMaxY - LineStep)
                {
                    break;
                }
                const FCityPlayerSummary& Player = SortedStandings[Index];
                DrawPanelText(
                    Canvas,
                    Font,
                    FString::Printf(TEXT("#%d %s (ID %d) - Servet: %lld"), Index + 1, *Player.DisplayName, Player.PlayerId, static_cast<long long>(Player.NetWorth)),
                    TextPrimary,
                    Zones.ModalDialogZone.X + Pad,
                    ModalY,
                    ModalMaxW,
                    ModalMaxY);
                ModalY += LineStep;
            }

            if (bReturnToMenuEnabled)
            {
                if (ActiveMonopolySnapshot.bActive)
                {
                    DrawPanelText(Canvas, Font, TEXT("[Ana Menüye Dön]"), TextAccent, Zones.ModalDialogZone.X + Pad, ModalMaxY - LineStep, ModalMaxW, ModalMaxY);
                }
                else
                {
                    const double BtnH = bLargeViewport ? 42.0 : 34.0;
                    const CityGames::FRect2D RetBtn{ Zones.ModalDialogZone.X + Pad, ModalMaxY - BtnH, FMath::Min(260.0, ModalMaxW), BtnH };
                    DrawButton(this, Canvas, Font, HitBoxReturnToLobby, RetBtn, TEXT("Ana Menüye Dön (Backspace)"), true, HoveredHitBoxName == HitBoxReturnToLobby, FLinearColor(0.20f, 0.45f, 0.78f, 0.95f), FLinearColor(0.45f, 0.78f, 1.0f, 1.0f));
                }
            }
        }
        else if (bPurchaseModalOpen)
        {
            DrawPanelText(Canvas, Font, TEXT("SATIN ALMA TEKLIFI"), TextAccent, Zones.ModalDialogZone.X + Pad, ModalY, ModalMaxW, ModalMaxY);
            ModalY += LineStep;
            DrawPanelText(
                Canvas,
                Font,
                FString::Printf(TEXT("Kare #%d: %s"), ActiveOffer.TileIndex, *ActiveOffer.TileName),
                TextPrimary,
                Zones.ModalDialogZone.X + Pad,
                ModalY,
                ModalMaxW,
                ModalMaxY);
            ModalY += LineStep;
            DrawPanelText(
                Canvas,
                Font,
                FString::Printf(TEXT("Fiyat: %d | Kira: %d"), ActiveOffer.PurchasePrice, ActiveOffer.RentAmount),
                TextPrimary,
                Zones.ModalDialogZone.X + Pad,
                ModalY,
                ModalMaxW,
                ModalMaxY);
            if (!ActiveMonopolySnapshot.bActive && Controller)
            {
                const bool bCanBuy = Controller->CanLocalPlayerBuy(State);
                const bool bCanPass = Controller->CanLocalPlayerPass(State);
                const double BtnGap = 10.0;
                const double BtnW = (ModalMaxW - BtnGap) * 0.5;
                const double BtnH = bLargeViewport ? 44.0 : 36.0;
                const double BtnY = FMath::Min(ModalY + LineStep * 2.0 + 12.0, ModalMaxY - BtnH);
                const CityGames::FRect2D BuyRect{ Zones.ModalDialogZone.X + Pad, BtnY, BtnW, BtnH };
                const CityGames::FRect2D PassRect{ Zones.ModalDialogZone.X + Pad + BtnW + BtnGap, BtnY, BtnW, BtnH };
                if (!bCanBuy && bCanPass)
                {
                    DrawPanelText(Canvas, Font, TEXT("Bakiye yetersiz — yalnızca Pas Geç"), FLinearColor(1.0f, 0.65f, 0.35f, 1.0f), Zones.ModalDialogZone.X + Pad, ModalY + LineStep + 2.0, ModalMaxW, BtnY - 4.0);
                }
                DrawButton(this, Canvas, Font, HitBoxBuyProperty, BuyRect, TEXT("Satın Al (B)"), bCanBuy, HoveredHitBoxName == HitBoxBuyProperty, FLinearColor(0.16f, 0.58f, 0.34f, 0.95f), FLinearColor(0.42f, 0.92f, 0.58f, 1.0f));
                DrawButton(this, Canvas, Font, HitBoxPassProperty, PassRect, TEXT("Pas Geç (P)"), bCanPass, HoveredHitBoxName == HitBoxPassProperty, FLinearColor(0.62f, 0.40f, 0.16f, 0.95f), FLinearColor(0.95f, 0.72f, 0.32f, 1.0f));
            }
            else if (ActiveMonopolySnapshot.bActive && !ActiveMonopolySnapshot.LocalActions.bCanBuyPendingTile)
            {
                ModalY += LineStep;
                DrawPanelText(
                    Canvas,
                    Font,
                    TEXT("Nakit yetersiz — Pas (CityMonopolyPass)"),
                    TextAccent,
                    Zones.ModalDialogZone.X + Pad,
                    ModalY,
                    ModalMaxW,
                    ModalMaxY);
            }
        }
        else if (bMonopolyLobby)
        {
            DrawPanelText(Canvas, Font, TEXT("LOBİ AYARLARI"), TextAccent, Zones.ModalDialogZone.X + Pad, ModalY, ModalMaxW, ModalMaxY);
            ModalY += LineStep;
            DrawPanelText(
                Canvas,
                Font,
                FString::Printf(TEXT("Tema: %s (Türkiye yakında)"), ActiveMonopolySnapshot.Theme == ECityBoardTheme::Europe ? TEXT("Avrupa") : TEXT("Dünya Turu")),
                TextPrimary,
                Zones.ModalDialogZone.X + Pad,
                ModalY,
                ModalMaxW,
                ModalMaxY);
            ModalY += LineStep;
            DrawPanelText(
                Canvas,
                Font,
                ActiveMonopolySnapshot.LocalActions.bCanStartMatch ? TEXT("[MAÇI BAŞLAT] Hazır") : TEXT("Kurucu başlatması bekleniyor..."),
                TextAccent,
                Zones.ModalDialogZone.X + Pad,
                ModalY,
                ModalMaxW,
                ModalMaxY);
        }
        else if (bMonopolyAuction)
        {
            DrawPanelText(Canvas, Font, TEXT("AÇIK ARTIRMA"), TextAccent, Zones.ModalDialogZone.X + Pad, ModalY, ModalMaxW, ModalMaxY);
            ModalY += LineStep;
            DrawPanelText(
                Canvas,
                Font,
                FString::Printf(TEXT("Kare #%d | En Yüksek: %d (P%d)"), ActiveMonopolySnapshot.ActiveAuction.TileIndex, ActiveMonopolySnapshot.ActiveAuction.HighestBid, ActiveMonopolySnapshot.ActiveAuction.HighestBidderId),
                TextPrimary,
                Zones.ModalDialogZone.X + Pad,
                ModalY,
                ModalMaxW,
                ModalMaxY);
            ModalY += LineStep;
            DrawPanelText(
                Canvas,
                Font,
                ActiveMonopolySnapshot.LocalActions.bCanBidAuction ? TEXT("[TEKLİF VER] / [ÇEKİL]") : TEXT("Diğer oyuncular teklif veriyor..."),
                TextAccent,
                Zones.ModalDialogZone.X + Pad,
                ModalY,
                ModalMaxW,
                ModalMaxY);
        }
        else if (bMonopolyDebt)
        {
            DrawPanelText(Canvas, Font, TEXT("BORÇ TASFİYESİ"), TextAccent, Zones.ModalDialogZone.X + Pad, ModalY, ModalMaxW, ModalMaxY);
            ModalY += LineStep;
            DrawPanelText(
                Canvas,
                Font,
                FString::Printf(TEXT("Borçlu: P%d | Tutar: %d | %s"), ActiveMonopolySnapshot.PendingDebt.DebtorPlayerId, ActiveMonopolySnapshot.PendingDebt.AmountOwed, *ActiveMonopolySnapshot.PendingDebt.Reason),
                TextPrimary,
                Zones.ModalDialogZone.X + Pad,
                ModalY,
                ModalMaxW,
                ModalMaxY);
            ModalY += LineStep;
            DrawPanelText(
                Canvas,
                Font,
                ActiveMonopolySnapshot.LocalActions.bMustResolveDebt ? TEXT("[YAPI SAT] [İPOTEK] [BANKAYA SAT] [İFLAS]") : TEXT("Borç tasfiyesi bekleniyor..."),
                TextAccent,
                Zones.ModalDialogZone.X + Pad,
                ModalY,
                ModalMaxW,
                ModalMaxY);
        }
        else if (bMonopolyPostMove)
        {
            DrawPanelText(Canvas, Font, TEXT("YÖNETİM AŞAMASI"), TextAccent, ActiveModalRect.X + Pad, ModalY, ModalMaxW, ModalMaxY);
            ModalY += LineStep;
            DrawPanelText(
                Canvas,
                Font,
                ActiveMonopolySnapshot.LocalActions.bCanManageAssets ? TEXT("[BİNA KUR] [İPOTEK] [TAKAS] [TURU BİTİR]") : TEXT("Aktif oyuncu turunu yönetiyor..."),
                TextPrimary,
                ActiveModalRect.X + Pad,
                ModalY,
                ModalMaxW,
                ModalMaxY);
        }
        else if (bRentModalOpen)
        {
            DrawPanelText(Canvas, Font, TEXT("KIRA BILDIRIMI"), TextAccent, Zones.ModalDialogZone.X + Pad, ModalY, ModalMaxW, ModalMaxY);
            ModalY += LineStep;
            const FString& DisplayRentText = RentModalMessage.IsEmpty() ? BannerMessage : RentModalMessage;
            DrawPanelText(Canvas, Font, DisplayRentText, TextPrimary, Zones.ModalDialogZone.X + Pad, ModalY, ModalMaxW, ModalMaxY);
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
    }
    bPurchaseModalOpen = Offer.bVisible;
    ActiveOffer = Offer.bVisible ? Offer : FCityPendingOffer();
}

void ACityHud::OpenRentModal(const FString& Banner)
{
    bPurchaseModalOpen = false;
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
    CloseRentModal();
    ActiveOffer = FCityPendingOffer();
}

void ACityHud::ApplyEndGameSnapshot(ECityEndReason Reason, const TArray<FCityPlayerSummary>& Players)
{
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
