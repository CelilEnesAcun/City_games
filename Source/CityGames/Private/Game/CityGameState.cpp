#include "Game/CityGameState.h"

#include "Board/BoardGenerator.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Net/UnrealNetwork.h"

namespace
{
    FString MatchPhaseToString(ECityMatchPhase Phase)
    {
        switch (Phase)
        {
        case ECityMatchPhase::MainMenu:
            return TEXT("MainMenu");
        case ECityMatchPhase::Lobby:
            return TEXT("Lobby");
        case ECityMatchPhase::InGame:
            return TEXT("InGame");
        case ECityMatchPhase::Finished:
            return TEXT("Finished");
        }
        return TEXT("Unknown");
    }

    FString EndReasonToString(ECityEndReason Reason)
    {
        switch (Reason)
        {
        case ECityEndReason::Ongoing:
            return TEXT("Ongoing");
        case ECityEndReason::LastPlayerStanding:
            return TEXT("LastPlayerStanding");
        case ECityEndReason::MaxRoundsReached:
            return TEXT("MaxRoundsReached");
        case ECityEndReason::HostDisconnected:
            return TEXT("HostDisconnected");
        }
        return TEXT("Unknown");
    }
}

ACityGameState::ACityGameState()
{
    TileOwners.Init(-1, 40);
}

FString ACityGameState::ExportTurnLogReport() const
{
    TArray<FString> Lines;
    Lines.Add(TEXT("=== CityGames Mac Raporu ==="));
    Lines.Add(FString::Printf(
        TEXT("Durum: %s | Tur: %d/%d | AktifOyuncu: %d | Kazanan: %d | BitisNedeni: %s"),
        *MatchPhaseToString(MatchPhase),
        CompletedTurns,
        MaxTurns,
        ActivePlayerId,
        WinnerPlayerId,
        *EndReasonToString(EndReason)));
    Lines.Add(FString::Printf(TEXT("SonZar: (%d, %d) | Bilgi: %s"), LastDie1, LastDie2, *LastStatusBanner));

    Lines.Add(TEXT("--- Oyuncular ---"));
    if (PlayerSummaries.Num() == 0)
    {
        Lines.Add(TEXT("(Oyuncu yok)"));
    }
    else
    {
        for (const FCityPlayerSummary& Summary : PlayerSummaries)
        {
            Lines.Add(FString::Printf(
                TEXT("P%d [%s] | Kare=%d | Bakiye=%d | MulkSayisi=%d | MulkDegeri=%d | NetDeger=%lld | Host=%d | Iflas=%d | Kopuk=%d | Aktif=%d"),
                Summary.PlayerId,
                *Summary.DisplayName,
                Summary.TileIndex,
                Summary.Balance,
                Summary.OwnedPropertyCount,
                Summary.PropertyValue,
                static_cast<long long>(Summary.NetWorth),
                Summary.bIsHost ? 1 : 0,
                Summary.bBankrupt ? 1 : 0,
                Summary.bDisconnected ? 1 : 0,
                Summary.bIsActiveTurn ? 1 : 0));
        }
    }

    Lines.Add(TEXT("--- Mulk Sahiplikleri ---"));
    int32 OwnedCount = 0;
    for (int32 TileIdx = 0; TileIdx < TileOwners.Num(); ++TileIdx)
    {
        if (TileOwners[TileIdx] >= 0)
        {
            Lines.Add(FString::Printf(TEXT("Kare %d -> Oyuncu %d"), TileIdx, TileOwners[TileIdx]));
            ++OwnedCount;
        }
    }
    if (OwnedCount == 0)
    {
        Lines.Add(TEXT("(Sahip olunmus mulk yok)"));
    }

    Lines.Add(TEXT("--- Tur Gunlugu ---"));
    if (TurnLog.Num() == 0)
    {
        Lines.Add(TEXT("(Kayitli tur yok)"));
    }
    else
    {
        for (const FCityTurnLogEntry& Entry : TurnLog)
        {
            FString PlayerSnap;
            for (const FCityTurnPlayerSnapshot& P : Entry.Players)
            {
                if (!PlayerSnap.IsEmpty())
                {
                    PlayerSnap += TEXT(",");
                }
                PlayerSnap += FString::Printf(TEXT("P%d@%d:$%d"), P.PlayerId, P.TileIndex, P.Balance);
            }

            FString OwnersSnap;
            for (int32 OwnerIdx = 0; OwnerIdx < Entry.TileOwners.Num(); ++OwnerIdx)
            {
                if (OwnerIdx > 0)
                {
                    OwnersSnap += TEXT(",");
                }
                OwnersSnap += FString::FromInt(Entry.TileOwners[OwnerIdx]);
            }

            Lines.Add(FString::Printf(
                TEXT("Tur %d | Oyuncu %d | Zar=(%d,%d) | YeniKare=%d | Players=[%s] | Owners=[%s] | %s"),
                Entry.TurnNumber,
                Entry.ActivePlayerId,
                Entry.Die1,
                Entry.Die2,
                Entry.NewTileIndex,
                *PlayerSnap,
                *OwnersSnap,
                *Entry.ActionSummary));
        }
    }

    return FString::Join(Lines, TEXT("\n"));
}

bool ACityGameState::SaveTurnLogReportToFile(const FString& FilePath) const
{
    if (FilePath.IsEmpty())
    {
        return false;
    }

    const FString Dir = FPaths::GetPath(FilePath);
    if (!Dir.IsEmpty())
    {
        IFileManager::Get().MakeDirectory(*Dir, true);
    }

    return FFileHelper::SaveStringToFile(
        ExportTurnLogReport(),
        *FilePath,
        FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

void ACityGameState::OnRep_MonopolySnapshot()
{
    if (MonopolySnapshot.bActive && GetWorld())
    {
        if (ABoardGenerator* Board = Cast<ABoardGenerator>(UGameplayStatics::GetActorOfClass(GetWorld(), ABoardGenerator::StaticClass())))
        {
            Board->SetBoardTheme(MonopolySnapshot.Theme);
            Board->SyncMonopolyTilesFromSnapshot(MonopolySnapshot.Tiles);
        }
    }
}

void ACityGameState::MulticastMonopolyVisualEvents_Implementation(ECityBoardTheme Theme, const TArray<FCityMonopolyVisualEvent>& Events)
{
    if (Events.IsEmpty())
    {
        return;
    }

    if (UWorld* World = GetWorld())
    {
        if (ABoardGenerator* Board = Cast<ABoardGenerator>(UGameplayStatics::GetActorOfClass(World, ABoardGenerator::StaticClass())))
        {
            Board->SetBoardTheme(Theme);
            Board->ApplyMonopolyVisualEvents(Events);
        }
    }
}

FCityMonopolyHudSnapshot ACityGameState::BuildLocalMonopolyHudSnapshot(int32 ViewingPlayerId) const
{
    FCityMonopolyHudSnapshot Snap = MonopolySnapshot;
    Snap.LocalActions = FCityMonopolyLocalActions();
    if (!bMonopolyModeActive)
    {
        return Snap;
    }

    const FCityMonopolyPlayerState* Viewer = nullptr;
    for (const FCityMonopolyPlayerState& P : Snap.Players)
    {
        if (P.PlayerId == ViewingPlayerId)
        {
            Viewer = &P;
            break;
        }
    }

    const bool bViewerActive = (Viewer != nullptr && !Viewer->bBankrupt && !Viewer->bDisconnected);
    const bool bCanBuildPhase = (Snap.Phase == ECityMatchPhase::InGame && bViewerActive &&
        Snap.SubPhase == ECityMonopolySubPhase::PostMoveManagement && Snap.ActivePlayerId == ViewingPlayerId);
    const bool bCanDowngradeDebtPhase = (Snap.Phase == ECityMatchPhase::InGame && bViewerActive &&
        Snap.SubPhase == ECityMonopolySubPhase::AwaitingDebtLiquidation &&
        Snap.PendingDebt.bActive && Snap.PendingDebt.DebtorPlayerId == ViewingPlayerId);
    for (FCityMonopolyTileState& T : Snap.Tiles)
    {
        if (T.OwnerPlayerId != ViewingPlayerId || (!bCanBuildPhase && !bCanDowngradeDebtPhase))
        {
            T.bCanBuild = false;
            T.bCanDowngrade = false;
        }
        else if (bCanDowngradeDebtPhase)
        {
            T.bCanBuild = false;
        }
    }

    if (Snap.Phase == ECityMatchPhase::Lobby)
    {
        const bool bIsHost = Viewer != nullptr && Viewer->bIsHost;
        const bool bThemeOk = (Snap.Theme == ECityBoardTheme::WorldTour || Snap.Theme == ECityBoardTheme::Europe);
        const bool bCountOk = (Snap.PlayMode == ECityMatchPlayMode::Teams2v2)
            ? (Snap.Players.Num() == 4)
            : (Snap.Players.Num() >= 2 && Snap.Players.Num() <= 5);
        Snap.LocalActions.bCanStartMatch = bIsHost && bThemeOk && bCountOk;
        return Snap;
    }

    if (Snap.Phase == ECityMatchPhase::Finished)
    {
        const bool bIsHost = Viewer != nullptr && Viewer->bIsHost && !Viewer->bDisconnected;
        Snap.LocalActions.bCanRequestRematch = bIsHost;
        return Snap;
    }

    if (Snap.Phase != ECityMatchPhase::InGame || !bViewerActive)
    {
        return Snap;
    }

    const bool bIsActive = (Snap.ActivePlayerId == ViewingPlayerId);
    switch (Snap.SubPhase)
    {
    case ECityMonopolySubPhase::WaitingForRoll:
        if (bIsActive)
        {
            Snap.LocalActions.bCanRoll = true;
            Snap.LocalActions.bCanPayJailBail = Viewer->bInJail && Viewer->Balance >= 50;
            Snap.LocalActions.bCanUseFreeJailCard = Viewer->bInJail && Viewer->FreeJailCards > 0;
        }
        break;
    case ECityMonopolySubPhase::AwaitingBuyDecision:
        if (bIsActive)
        {
            Snap.LocalActions.bCanBuyPendingTile = Viewer->Balance >= Snap.PendingBuyPrice && Snap.PendingBuyTileIndex >= 0;
            Snap.LocalActions.bCanPassPendingTile = true;
        }
        break;
    case ECityMonopolySubPhase::AwaitingAuctionBids:
        if (Snap.ActiveAuction.bActive &&
            Snap.ActiveAuction.EligibleBidderIds.Contains(ViewingPlayerId) &&
            !Snap.ActiveAuction.PassedBidderIds.Contains(ViewingPlayerId) &&
            Snap.ActiveAuction.HighestBidderId != ViewingPlayerId)
        {
            int32 TilePrice = 0;
            for (const FCityMonopolyTileState& T : Snap.Tiles)
            {
                if (T.TileIndex == Snap.ActiveAuction.TileIndex)
                {
                    TilePrice = T.PurchasePrice;
                    break;
                }
            }
            const int32 MinFloor = FMath::Max(1, TilePrice / 2);
            const int32 RequiredMin = (Snap.ActiveAuction.HighestBid > 0) ? (Snap.ActiveAuction.HighestBid + 1) : MinFloor;
            Snap.LocalActions.bCanBidAuction = (Viewer->Balance >= RequiredMin);
            Snap.LocalActions.bCanPassAuction = true;
        }
        break;
    case ECityMonopolySubPhase::AwaitingDebtLiquidation:
        if (Snap.PendingDebt.bActive && Snap.PendingDebt.DebtorPlayerId == ViewingPlayerId)
        {
            Snap.LocalActions.bMustResolveDebt = true;
            Snap.LocalActions.bCanLiquidateAssets = true;
            Snap.LocalActions.bCanDeclareBankruptcy = true;
        }
        if (Snap.PlayMode == ECityMatchPlayMode::Teams2v2 &&
            Snap.PendingDebt.bActive &&
            Snap.PendingDebt.DebtorPlayerId != ViewingPlayerId &&
            Viewer->TeamId >= 0)
        {
            for (const FCityMonopolyPlayerState& P : Snap.Players)
            {
                if (P.PlayerId == Snap.PendingDebt.DebtorPlayerId && P.TeamId == Viewer->TeamId)
                {
                    Snap.LocalActions.bCanTransferCashToTeammate = Viewer->Balance > 0;
                    break;
                }
            }
        }
        break;
    case ECityMonopolySubPhase::PostMoveManagement:
        if (bIsActive)
        {
            Snap.LocalActions.bCanManageAssets = true;
            Snap.LocalActions.bCanLiquidateAssets = true;
            Snap.LocalActions.bCanEndTurn = true;
            if (Snap.PlayMode == ECityMatchPlayMode::Teams2v2 && Viewer->TeamId >= 0 && Viewer->Balance > 0)
            {
                for (const FCityMonopolyPlayerState& P : Snap.Players)
                {
                    if (P.PlayerId != ViewingPlayerId && P.TeamId == Viewer->TeamId && !P.bBankrupt && !P.bDisconnected)
                    {
                        Snap.LocalActions.bCanTransferCashToTeammate = true;
                        break;
                    }
                }
            }
        }
        break;
    case ECityMonopolySubPhase::None:
    default:
        break;
    }

    return Snap;
}

void ACityGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(ACityGameState, MatchPhase);
    DOREPLIFETIME(ACityGameState, ActivePlayerId);
    DOREPLIFETIME(ACityGameState, CompletedTurns);
    DOREPLIFETIME(ACityGameState, MaxTurns);
    DOREPLIFETIME(ACityGameState, LastDie1);
    DOREPLIFETIME(ACityGameState, LastDie2);
    DOREPLIFETIME(ACityGameState, WinnerPlayerId);
    DOREPLIFETIME(ACityGameState, EndReason);
    DOREPLIFETIME(ACityGameState, TileOwners);
    DOREPLIFETIME(ACityGameState, PlayerSummaries);
    DOREPLIFETIME(ACityGameState, PendingOffer);
    DOREPLIFETIME(ACityGameState, LastStatusBanner);
    DOREPLIFETIME(ACityGameState, TurnLog);
    DOREPLIFETIME(ACityGameState, bMonopolyModeActive);
    DOREPLIFETIME(ACityGameState, MonopolyLobbyConfig);
    DOREPLIFETIME(ACityGameState, MonopolySnapshot);
    DOREPLIFETIME(ACityGameState, RecentVisualEvents);
    DOREPLIFETIME(ACityGameState, PendingMonopolyTrade);
    DOREPLIFETIME(ACityGameState, MatchEndAnalytics);
}
