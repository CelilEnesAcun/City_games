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

    // Top-left: Active turn panel
    DrawPanelRect(Canvas, Zones.ActiveTurnPanel, PanelBg, PanelBorder);
    const double TurnMaxW = Zones.ActiveTurnPanel.Width - Pad * 2.0;
    const double TurnMaxY = Zones.ActiveTurnPanel.Y + Zones.ActiveTurnPanel.Height - Pad;
    const FString ThemeHeader = ActiveMonopolySnapshot.bActive
        ? FString::Printf(
            TEXT("MONOPOLY — %s | Tur %d/%d"),
            ActiveMonopolySnapshot.Theme == ECityBoardTheme::Europe ? TEXT("Avrupa") : (ActiveMonopolySnapshot.Theme == ECityBoardTheme::Turkey ? TEXT("Türkiye") : TEXT("Dünya Turu")),
            ActiveMonopolySnapshot.RoundNumber,
            ActiveMonopolySnapshot.MaxRounds)
        : (bClassicLobby ? TEXT("LAN LOBİSİ") : TEXT("AKTİF TUR"));
    DrawPanelText(Canvas, Font, ThemeHeader, TextAccent, Zones.ActiveTurnPanel.X + Pad, Zones.ActiveTurnPanel.Y + Pad, TurnMaxW, TurnMaxY);
    DrawPanelText(
        Canvas,
        Font,
        ActiveMonopolySnapshot.bActive
            ? FString::Printf(
                TEXT("Aktif: P%d | Yerel: P%d | %s | Mez.: %s"),
                ActivePlayerId,
                LocalPlayerId,
                ActiveMonopolySnapshot.PlayMode == ECityMatchPlayMode::Teams2v2 ? TEXT("2v2") : TEXT("Bireysel"),
                ActiveMonopolySnapshot.bAuctionsEnabled ? TEXT("Açık") : TEXT("Kapalı"))
            : (bClassicLobby
                ? FString::Printf(TEXT("Oyuncular: %d / 5"), State->PlayerSummaries.Num())
                : FString::Printf(TEXT("Aktif Oyuncu: %d | Yerel: %d"), ActivePlayerId, LocalPlayerId)),
        TextPrimary,
        Zones.ActiveTurnPanel.X + Pad,
        Zones.ActiveTurnPanel.Y + Pad + LineStep,
        TurnMaxW,
        TurnMaxY);
    if (bClassicLobby && Controller)
    {
        const TCHAR* LobbyAction = TEXT("Kurucu maçı başlatacak");
        if (GetNetMode() == NM_Standalone)
        {
            LobbyAction = TEXT("F5: LAN odası aç");
        }
        else if (GetNetMode() == NM_ListenServer)
        {
            LobbyAction = Controller->CanLocalStartLanMatch() ? TEXT("Enter: Maçı başlat") : TEXT("Oyuncu bekleniyor");
        }
        DrawPanelText(Canvas, Font, LobbyAction, TextAccent,
            Zones.ActiveTurnPanel.X + Pad, Zones.ActiveTurnPanel.Y + Pad + LineStep * 2.0, TurnMaxW, TurnMaxY);
        if (Controller->IsInConnectionError())
        {
            DrawPanelText(Canvas, Font, Controller->GetLastLanError(), TextPrimary,
                Zones.ActiveTurnPanel.X + Pad, Zones.ActiveTurnPanel.Y + Pad + LineStep * 3.0, TurnMaxW, TurnMaxY);
        }
    }
    else if (!BannerMessage.IsEmpty())
    {
        DrawPanelText(
            Canvas,
            Font,
            BannerMessage,
            TextPrimary,
            Zones.ActiveTurnPanel.X + Pad,
            Zones.ActiveTurnPanel.Y + Pad + LineStep * 2.0,
            TurnMaxW,
            TurnMaxY);
    }
    if (ActiveMonopolySnapshot.bActive && !LastCardDrawnBanner.IsEmpty())
    {
        DrawPanelText(
            Canvas,
            Font,
            FString::Printf(TEXT("Son Kart: %s"), *LastCardDrawnBanner),
            TextAccent,
            Zones.ActiveTurnPanel.X + Pad,
            Zones.ActiveTurnPanel.Y + Pad + LineStep * 3.0,
            TurnMaxW,
            TurnMaxY);
    }

    // Bottom-left: Dice button and server dice faces
    DrawPanelRect(Canvas, Zones.DiceActionPanel, PanelBg, PanelBorder);
    const double DiceMaxW = Zones.DiceActionPanel.Width - Pad * 2.0;
    const double DiceMaxY = Zones.DiceActionPanel.Y + Zones.DiceActionPanel.Height - Pad;
    DrawPanelText(Canvas, Font, TEXT("ZAR ALANI"), TextAccent, Zones.DiceActionPanel.X + Pad, Zones.DiceActionPanel.Y + Pad, DiceMaxW, DiceMaxY);
    DrawPanelText(
        Canvas,
        Font,
        ActiveMonopolySnapshot.bActive
            ? (bRollButtonEnabled ? TEXT("[ZAR AT] Aktif") : TEXT("[ZAR AT] Kapalı"))
            : (bClassicLobby ? TEXT("Maç bekleniyor") : (bRollButtonEnabled ? TEXT("Boşluk: Zar at") : TEXT("Sıra bekleniyor"))),
        bRollButtonEnabled ? FLinearColor(0.35f, 0.92f, 0.45f, 1.0f) : FLinearColor(0.65f, 0.65f, 0.68f, 1.0f),
        Zones.DiceActionPanel.X + Pad,
        Zones.DiceActionPanel.Y + Pad + LineStep,
        DiceMaxW,
        DiceMaxY);

    int32 DiceTotal = 0;
    if (FormatServerDice(LastServerDie1, LastServerDie2, DiceTotal))
    {
        DrawPanelText(
            Canvas,
            Font,
            FString::Printf(TEXT("Zar: %d + %d = %d"), LastServerDie1, LastServerDie2, DiceTotal),
            TextPrimary,
            Zones.DiceActionPanel.X + Pad,
            Zones.DiceActionPanel.Y + Pad + LineStep * 2.0,
            DiceMaxW,
            DiceMaxY);
    }
    else
    {
        DrawPanelText(
            Canvas,
            Font,
            TEXT("Zar: -"),
            TextPrimary,
            Zones.DiceActionPanel.X + Pad,
            Zones.DiceActionPanel.Y + Pad + LineStep * 2.0,
            DiceMaxW,
            DiceMaxY);
    }

    // Right: Player list and balances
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
        const FString StatusTag = Player.bDisconnected
            ? TEXT(" [Koptu]")
            : (Player.bBankrupt ? TEXT(" [Iflas]") : TEXT(""));
        const FString RowPrefix = bShowEndScreen
            ? FString::Printf(TEXT("%d."), Index + 1)
            : FString::Printf(TEXT("[P%d]"), Player.PlayerId);
        DrawPanelText(
            Canvas,
            Font,
            FString::Printf(
                TEXT("%s %s | Nakit: %d | Servet: %lld%s"),
                *RowPrefix,
                *Player.DisplayName,
                Player.Balance,
                static_cast<long long>(Player.NetWorth),
                *StatusTag),
            Player.bIsActiveTurn ? TextAccent : TextPrimary,
            Zones.PlayerListPanel.X + Pad,
            PlayerRowY,
            ListMaxW,
            ListMaxY);
        PlayerRowY += LineStep;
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
                DrawPanelText(
                    Canvas,
                    Font,
                    ActiveMonopolySnapshot.bActive ? TEXT("[Ana Menüye Dön]") : TEXT("Backspace: Lobiye dön"),
                    TextAccent,
                    Zones.ModalDialogZone.X + Pad,
                    ModalMaxY - LineStep,
                    ModalMaxW,
                    ModalMaxY);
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
                const TCHAR* PurchaseAction = Controller->CanLocalPlayerBuy(State) ? TEXT("B: Satın al | P: Pas") : TEXT("P: Pas");
                DrawPanelText(Canvas, Font, PurchaseAction, TextAccent,
                    Zones.ModalDialogZone.X + Pad, ModalY + LineStep, ModalMaxW, ModalMaxY);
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
