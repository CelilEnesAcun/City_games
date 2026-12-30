#include "Game/CityGameState.h"

#include "HAL/FileManager.h"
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
}
