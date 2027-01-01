#include "Game/CityGameMode.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/World.h"
#include "Game/CityGameState.h"
#include "Game/CityPlayerController.h"
#include "Game/CityPlayerState.h"
#include "GameFramework/GameSession.h"
#include "HAL/FileManager.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UI/CityHud.h"
#include "UI/CityProfileSubsystem.h"
#include "CityDiceMovement.h"
#include "CityEconomy.h"
#include "CityGameRules.h"
#include "CityMatchAnalytics.h"
#include "CityMonopolySession.h"
#include "CityPawnVisual.h"
#include "CityTileData.h"
#include "CityUiResults.h"

#include <limits>
#include <string>

namespace
{
    FString TileNameToFString(std::string_view Name)
    {
        return FString(UTF8_TO_TCHAR(std::string(Name).c_str()));
    }

    ECityEndReason ConvertEndReason(CityGames::EGameEndReason Reason)
    {
        switch (Reason)
        {
        case CityGames::EGameEndReason::Ongoing:
            return ECityEndReason::Ongoing;
        case CityGames::EGameEndReason::LastPlayerStanding:
            return ECityEndReason::LastPlayerStanding;
        case CityGames::EGameEndReason::MaxRoundsReached:
            return ECityEndReason::MaxRoundsReached;
        }
        return ECityEndReason::Ongoing;
    }

    CityGames::FGamePlayer* FindPlayerByIdMutable(CityGames::FGameState& CoreState, int32 PlayerId, int32* OutSlot = nullptr)
    {
        for (int32 Slot = 0; Slot < static_cast<int32>(CoreState.Players.size()); ++Slot)
        {
            if (CoreState.Players[static_cast<std::size_t>(Slot)].PlayerId == PlayerId)
            {
                if (OutSlot != nullptr)
                {
                    *OutSlot = Slot;
                }
                return &CoreState.Players[static_cast<std::size_t>(Slot)];
            }
        }
        return nullptr;
    }

    int32 ApplyAuthoritativeCharge(
        CityGames::FGameState& CoreState,
        CityGames::FGamePlayer& Payer,
        int32 Amount,
        CityGames::FGamePlayer* Recipient,
        bool& bOutBankrupted)
    {
        bOutBankrupted = false;
        const bool bCannotPay = Payer.Balance < Amount;
        const int32 Available = Payer.Balance > 0 ? Payer.Balance : 0;
        int32 Paid = bCannotPay ? Available : Amount;

        if (Recipient != nullptr)
        {
            const int32 RecipientHeadroom = Recipient->Balance >= 0
                ? ((std::numeric_limits<int>::max)() - Recipient->Balance)
                : (std::numeric_limits<int>::max)();
            if (Paid > RecipientHeadroom)
            {
                Paid = RecipientHeadroom;
            }
            Recipient->Balance = CityGames::SafeAddInt(Recipient->Balance, Paid);
        }

        Payer.Balance = Available - Paid;
        if (bCannotPay)
        {
            Payer.bBankrupt = true;
            CityGames::ReleasePlayerProperties(CoreState, Payer.PlayerId);
            bOutBankrupted = true;
        }

        return Paid;
    }
}

struct FCityRegisteredPlayer
{
    int32 PlayerId = -1;
    FString DisplayName;
    bool bIsHost = false;
};

struct FCityAuthoritativeState
{
    ECityMatchPhase MatchPhase = ECityMatchPhase::MainMenu;
    ECityEndReason EndReason = ECityEndReason::Ongoing;
    int32 WinnerPlayerId = -1;
    int32 LastDie1 = 0;
    int32 LastDie2 = 0;
    bool bAwaitingPurchaseDecision = false;
    int32 PendingTileIndex = -1;
    int32 PendingTurnDie1 = 0;
    int32 PendingTurnDie2 = 0;
    bool bPendingPassedStart = false;
    FString LastStatusBanner;
    int32 NextPlayerId = 0;
    TArray<FCityRegisteredPlayer> RegisteredPlayers;
    CityGames::FGameState CoreState{};
    TArray<FCityTurnLogEntry> TurnLog;

    FCityAuthoritativeState()
    {
        CoreState.Owners.fill(CityGames::UnownedTile);
    }

    FCityRegisteredPlayer* FindRegistered(int32 PlayerId)
    {
        for (FCityRegisteredPlayer& Entry : RegisteredPlayers)
        {
            if (Entry.PlayerId == PlayerId)
            {
                return &Entry;
            }
        }
        return nullptr;
    }

    const FCityRegisteredPlayer* FindRegistered(int32 PlayerId) const
    {
        for (const FCityRegisteredPlayer& Entry : RegisteredPlayers)
        {
            if (Entry.PlayerId == PlayerId)
            {
                return &Entry;
            }
        }
        return nullptr;
    }
};

struct FCityMonopolyRuntimeState
{
    bool bActive = false;
    int64 CurrentMatchId = 0;
    bool bArchiveWrittenForMatch = false;
    CityGames::FMonopolySession Session;
    CityGames::FMatchAnalyticsAccumulator Analytics;
    FCityMonopolyPendingTradeOffer PendingTradeOffer;
    TMap<int32, FString> DisplayNameOverrides;
};

ACityGameMode::ACityGameMode()
    : AuthState(MakeUnique<FCityAuthoritativeState>())
    , MonopolyState(MakeUnique<FCityMonopolyRuntimeState>())
{
    GameStateClass = ACityGameState::StaticClass();
    PlayerStateClass = ACityPlayerState::StaticClass();
    PlayerControllerClass = ACityPlayerController::StaticClass();
    HUDClass = ACityHud::StaticClass();
    DefaultPawnClass = nullptr;
}

ACityGameMode::ACityGameMode(FVTableHelper& Helper)
    : Super(Helper)
    , AuthState(MakeUnique<FCityAuthoritativeState>())
    , MonopolyState(MakeUnique<FCityMonopolyRuntimeState>())
{
}

ACityGameMode::~ACityGameMode() = default;

void ACityGameMode::PreLogin(
    const FString& Options,
    const FString& Address,
    const FUniqueNetIdRepl& UniqueId,
    FString& ErrorMessage)
{
    Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
    if (!ErrorMessage.IsEmpty())
    {
        return;
    }

    if (IsMonopolyModeActive())
    {
        const CityGames::EMonopolySessionPhase Phase = MonopolyState->Session.GetPhase();
        if (Phase == CityGames::EMonopolySessionPhase::InGame || Phase == CityGames::EMonopolySessionPhase::Finished)
        {
            ErrorMessage = TEXT("Mac zaten basladi veya sona erdi.");
            return;
        }

        const CityGames::FMonopolyHudSnapshot Snap = MonopolyState->Session.BuildHudSnapshot(-1);
        if (static_cast<int32>(Snap.Players.size()) >= CityGames::MaxPlayers)
        {
            ErrorMessage = FString::Printf(TEXT("Oda dolu. En fazla %d oyuncu katilabilir."), CityGames::MaxPlayers);
            return;
        }
        return;
    }

    if (!AuthState)
    {
        return;
    }

    if (AuthState->MatchPhase == ECityMatchPhase::InGame || AuthState->MatchPhase == ECityMatchPhase::Finished)
    {
        ErrorMessage = TEXT("Mac zaten basladi veya sona erdi.");
        return;
    }

    if (AuthState->RegisteredPlayers.Num() >= CityGames::MaxPlayers)
    {
        ErrorMessage = FString::Printf(TEXT("Oda dolu. En fazla %d oyuncu katilabilir."), CityGames::MaxPlayers);
        return;
    }
}

bool ACityGameMode::IsPlayerAuthorizedHost(int32 PlayerId) const
{
    if (PlayerId < 0)
    {
        return false;
    }

    if (IsMonopolyModeActive())
    {
        const CityGames::FMonopolyHudSnapshot Snap = MonopolyState->Session.BuildHudSnapshot(PlayerId);
        for (const CityGames::FMonopolyPlayerHudView& P : Snap.Players)
        {
            if (P.PlayerId == PlayerId)
            {
                return P.bIsHost && !P.bDisconnected;
            }
        }
        return false;
    }

    if (!AuthState)
    {
        return false;
    }
    const FCityRegisteredPlayer* Reg = AuthState->FindRegistered(PlayerId);
    return Reg != nullptr && Reg->bIsHost;
}

void ACityGameMode::PostLogin(APlayerController* NewPlayer)
{
    Super::PostLogin(NewPlayer);

    ACityPlayerController* CityPC = Cast<ACityPlayerController>(NewPlayer);
    ACityPlayerState* CityPS = NewPlayer ? NewPlayer->GetPlayerState<ACityPlayerState>() : nullptr;
    if (!CityPC || !CityPS)
    {
        return;
    }

    if (CityPS->CityPlayerId >= 0)
    {
        CityPC->LocalCityPlayerId = CityPS->CityPlayerId;
        return;
    }

    const FString DefaultName = CityPS->GetPlayerName();
    int32 AssignedId = -1;
    FString Error;

    if (!IsMonopolyModeActive() && OptionsString.Contains(TEXT("monopoly=1"), ESearchCase::IgnoreCase))
    {
        FString MonoErr;
        if (!EnableMonopolyLobbyMode(MonoErr))
        {
            UE_LOG(LogTemp, Warning, TEXT("ACityGameMode::PostLogin EnableMonopolyLobbyMode failed: %s"), *MonoErr);
        }
    }

    if (IsMonopolyModeActive())
    {
        const CityGames::FMonopolyHudSnapshot Snap = MonopolyState->Session.BuildHudSnapshot(-1);
        const bool bShouldBeHost = Snap.Players.empty();
        if (RegisterMonopolyPlayer(DefaultName, bShouldBeHost, AssignedId, Error))
        {
            CityPS->CityPlayerId = AssignedId;
            CityPS->bIsHost = bShouldBeHost;
            CityPC->LocalCityPlayerId = AssignedId;
        }
        else
        {
            UE_LOG(LogTemp, Warning, TEXT("ACityGameMode::PostLogin (Monopoly) rejected player '%s': %s"), *DefaultName, *Error);
            CityPC->ClientNotifyJoinRejected(Error);
            if (GameSession)
            {
                GameSession->KickPlayer(CityPC, FText::FromString(Error));
            }
        }
        return;
    }

    const bool bShouldBeHost = AuthState && AuthState->RegisteredPlayers.Num() == 0;
    if (RegisterLanPlayer(DefaultName, bShouldBeHost, AssignedId, Error))
    {
        CityPS->CityPlayerId = AssignedId;
        CityPS->bIsHost = bShouldBeHost;
        CityPC->LocalCityPlayerId = AssignedId;
        SyncToGameState();
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("ACityGameMode::PostLogin rejected player '%s': %s"), *DefaultName, *Error);
        CityPC->ClientNotifyJoinRejected(Error);
        if (GameSession)
        {
            GameSession->KickPlayer(CityPC, FText::FromString(Error));
        }
    }
}

void ACityGameMode::Logout(AController* Exiting)
{
    if (ACityPlayerState* CityPS = Exiting ? Exiting->GetPlayerState<ACityPlayerState>() : nullptr)
    {
        if (CityPS->CityPlayerId >= 0)
        {
            if (IsMonopolyModeActive())
            {
                HandleMonopolyDisconnect(CityPS->CityPlayerId, CityPS->bIsHost);
            }
            else
            {
                HandlePlayerDisconnect(CityPS->CityPlayerId, CityPS->bIsHost);
            }
        }
    }

    Super::Logout(Exiting);
}

bool ACityGameMode::RegisterLanPlayer(const FString& PlayerName, bool bAsHost, int32& OutPlayerId, FString& OutError)
{
    OutPlayerId = -1;
    OutError.Reset();

    if (!AuthState)
    {
        OutError = TEXT("Sunucu durumu hazir degil.");
        return false;
    }

    if (AuthState->MatchPhase == ECityMatchPhase::InGame ||
        AuthState->MatchPhase == ECityMatchPhase::Finished)
    {
        OutError = TEXT("Mac devam ederken veya bittikten sonra yeni oyuncu katilamaz.");
        return false;
    }

    if (AuthState->RegisteredPlayers.Num() >= CityGames::MaxPlayers)
    {
        OutError = FString::Printf(TEXT("Oda dolu. En fazla %d oyuncu katilabilir."), CityGames::MaxPlayers);
        return false;
    }

    if (bAsHost)
    {
        for (const FCityRegisteredPlayer& Existing : AuthState->RegisteredPlayers)
        {
            if (Existing.bIsHost)
            {
                OutError = TEXT("Bu odada zaten bir kurucu (host) bulunuyor.");
                return false;
            }
        }
    }

    const int32 AssignedId = AuthState->NextPlayerId++;
    FString ResolvedName = PlayerName.TrimStartAndEnd();
    if (ResolvedName.IsEmpty())
    {
        ResolvedName = FString::Printf(TEXT("Oyuncu %d"), AssignedId + 1);
    }

    FCityRegisteredPlayer NewPlayer;
    NewPlayer.PlayerId = AssignedId;
    NewPlayer.DisplayName = ResolvedName;
    NewPlayer.bIsHost = bAsHost;

    AuthState->RegisteredPlayers.Add(NewPlayer);
    AuthState->MatchPhase = ECityMatchPhase::Lobby;
    AuthState->LastStatusBanner = FString::Printf(TEXT("%s lobiye katildi."), *ResolvedName);
    OutPlayerId = AssignedId;

    SyncToGameState();
    return true;
}

bool ACityGameMode::SetRegisteredPlayerDisplayName(int32 PlayerId, const FString& NewDisplayName)
{
    if (PlayerId < 0)
    {
        return false;
    }

    const FString CleanName = UCityProfileSubsystem::SanitizeDisplayName(NewDisplayName);
    if (CleanName.IsEmpty())
    {
        return false;
    }

    if (MonopolyState && MonopolyState->bActive)
    {
        if (MonopolyState->Session.GetPhase() != CityGames::EMonopolySessionPhase::Lobby)
        {
            return false;
        }
        const CityGames::FMonopolyHudSnapshot Snap = MonopolyState->Session.BuildHudSnapshot(-1);
        bool bFound = false;
        for (const auto& P : Snap.Players)
        {
            if (P.PlayerId == PlayerId)
            {
                bFound = true;
                break;
            }
        }
        if (!bFound)
        {
            return false;
        }
        MonopolyState->DisplayNameOverrides.Add(PlayerId, CleanName);
        if (UWorld* World = GetWorld())
        {
            for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
            {
                if (APlayerController* PC = It->Get())
                {
                    if (ACityPlayerState* PS = PC->GetPlayerState<ACityPlayerState>(); PS && PS->CityPlayerId == PlayerId)
                    {
                        PS->SetPlayerName(CleanName);
                        break;
                    }
                }
            }
        }
        SyncMonopolyToGameState();
        return true;
    }

    if (!AuthState)
    {
        return false;
    }

    // Bug Hunter #2: Display names can only change before the match begins.
    if (AuthState->MatchPhase != ECityMatchPhase::Lobby && AuthState->MatchPhase != ECityMatchPhase::MainMenu)
    {
        return false;
    }

    FCityRegisteredPlayer* Entry = AuthState->FindRegistered(PlayerId);
    if (!Entry)
    {
        return false;
    }

    Entry->DisplayName = CleanName;
    if (UWorld* World = GetWorld())
    {
        for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
        {
            if (APlayerController* PC = It->Get())
            {
                if (ACityPlayerState* PS = PC->GetPlayerState<ACityPlayerState>(); PS && PS->CityPlayerId == PlayerId)
                {
                    PS->SetPlayerName(CleanName);
                    break;
                }
            }
        }
    }
    SyncToGameState();
    return true;
}

bool ACityGameMode::StartMatchWithPlayers(const TArray<FString>& PlayerNames, int32 InitialBalance, int32 MaxTurns)
{
    // A local demo can replace its roster. A listen server must keep its registered players.
    if (!AuthState || GetNetMode() != NM_Standalone)
    {
        return false;
    }
    if (PlayerNames.Num() < CityGames::MinPlayers || PlayerNames.Num() > CityGames::MaxPlayers)
    {
        return false;
    }
    if (InitialBalance < 0 || MaxTurns <= 0)
    {
        return false;
    }

    AuthState->RegisteredPlayers.Reset();
    AuthState->NextPlayerId = PlayerNames.Num();
    for (int32 Index = 0; Index < PlayerNames.Num(); ++Index)
    {
        FString ResolvedName = PlayerNames[Index].TrimStartAndEnd();
        if (ResolvedName.IsEmpty())
        {
            ResolvedName = FString::Printf(TEXT("Oyuncu %d"), Index + 1);
        }

        FCityRegisteredPlayer Entry;
        Entry.PlayerId = Index;
        Entry.DisplayName = ResolvedName;
        Entry.bIsHost = (Index == 0);
        AuthState->RegisteredPlayers.Add(Entry);
    }

    AuthState->MatchPhase = ECityMatchPhase::Lobby;
    return StartRegisteredLanMatch(InitialBalance, MaxTurns);
}

bool ACityGameMode::StartRegisteredLanMatch(int32 InitialBalance, int32 MaxTurns, bool bShuffleTurnOrder)
{
    if (!AuthState || AuthState->MatchPhase != ECityMatchPhase::Lobby)
    {
        return false;
    }
    const int32 PlayerCount = AuthState->RegisteredPlayers.Num();
    auto InitialState = CityGames::MakeInitialGameState(PlayerCount, InitialBalance, MaxTurns);
    if (!InitialState.has_value())
    {
        return false;
    }

    if (bShuffleTurnOrder && PlayerCount >= 2)
    {
        for (int32 i = PlayerCount - 1; i > 0; --i)
        {
            const int32 SwapIdx = FMath::RandRange(0, i);
            if (SwapIdx != i)
            {
                AuthState->RegisteredPlayers.Swap(i, SwapIdx);
            }
        }
    }

    AuthState->CoreState = *InitialState;
    for (int32 Index = 0; Index < PlayerCount; ++Index)
    {
        AuthState->CoreState.Players[static_cast<std::size_t>(Index)].PlayerId =
            AuthState->RegisteredPlayers[Index].PlayerId;
    }

    AuthState->MatchPhase = ECityMatchPhase::InGame;
    AuthState->EndReason = ECityEndReason::Ongoing;
    AuthState->WinnerPlayerId = -1;
    AuthState->LastDie1 = 0;
    AuthState->LastDie2 = 0;
    AuthState->bAwaitingPurchaseDecision = false;
    AuthState->PendingTileIndex = -1;
    AuthState->PendingTurnDie1 = 0;
    AuthState->PendingTurnDie2 = 0;
    AuthState->bPendingPassedStart = false;
    AuthState->TurnLog.Reset();
    AuthState->LastStatusBanner = FString::Printf(
        TEXT("Mac basladi (%d oyuncu). Sira Oyuncu %d."),
        PlayerCount,
        AuthState->CoreState.Players[0].PlayerId);

    SyncToGameState();
    return true;
}

bool ACityGameMode::HandleRollDiceRequest(int32 RequestingPlayerId, int32 DeterministicDie1, int32 DeterministicDie2)
{
    if (!AuthState ||
        AuthState->MatchPhase != ECityMatchPhase::InGame ||
        AuthState->CoreState.bFinished ||
        AuthState->bAwaitingPurchaseDecision)
    {
        return false;
    }

    CityGames::FGameState& CoreState = AuthState->CoreState;
    if (CoreState.ActivePlayerSlot < 0 ||
        static_cast<std::size_t>(CoreState.ActivePlayerSlot) >= CoreState.Players.size())
    {
        return false;
    }

    CityGames::FGamePlayer& ActivePlayer = CoreState.Players[static_cast<std::size_t>(CoreState.ActivePlayerSlot)];
    if (ActivePlayer.PlayerId != RequestingPlayerId || ActivePlayer.bBankrupt || ActivePlayer.bDisconnected)
    {
        return false;
    }

    if (ActivePlayer.SkipTurns > 0)
    {
        --ActivePlayer.SkipTurns;
        ++CoreState.CompletedTurns;
        AuthState->LastDie1 = 0;
        AuthState->LastDie2 = 0;
        const FString Summary = TEXT("Ceza beklemesi nedeniyle tur atlandi.");
        AuthState->LastStatusBanner = FString::Printf(TEXT("Oyuncu %d: %s"), ActivePlayer.PlayerId, *Summary);
        AppendTurnLog(ActivePlayer.PlayerId, 0, 0, ActivePlayer.TileIndex, Summary);

        CityGames::EvaluateGameEnd(CoreState);
        if (!CoreState.bFinished)
        {
            CityGames::AdvanceActivePlayerSlot(CoreState);
        }
        FinalizeMatchStateFromCore();
        SyncToGameState();
        return true;
    }

    int32 Die1 = DeterministicDie1;
    int32 Die2 = DeterministicDie2;
    if (Die1 == 0 && Die2 == 0)
    {
        Die1 = FMath::RandRange(CityGames::MinDieValue, CityGames::MaxDieValue);
        Die2 = FMath::RandRange(CityGames::MinDieValue, CityGames::MaxDieValue);
    }

    const CityGames::FDiceRoll Roll{Die1, Die2};
    if (!CityGames::IsValidDiceRoll(Roll))
    {
        return false;
    }

    const auto Move = CityGames::AdvanceTileIndex(ActivePlayer.TileIndex, Roll);
    if (!Move.has_value())
    {
        return false;
    }

    AuthState->LastDie1 = Die1;
    AuthState->LastDie2 = Die2;
    ActivePlayer.TileIndex = Move->NewIndex;

    FString PassStartNote;
    if (Move->bPassedStart)
    {
        ActivePlayer.Balance = CityGames::SafeAddInt(ActivePlayer.Balance, CityGames::PassStartBonus);
        PassStartNote = FString::Printf(TEXT("Baslangic gecildi (+%d). "), CityGames::PassStartBonus);
    }

    const std::size_t TileSlot = static_cast<std::size_t>(Move->NewIndex);
    const CityGames::FTileDefinition& Tile = CityGames::DefaultBoardTiles[TileSlot];
    const FString TileName = TileNameToFString(Tile.Name);

    FString ActionSummary;
    switch (Tile.Kind)
    {
    case CityGames::ETileKind::Property:
    {
        const int32 OwnerId = CoreState.Owners[TileSlot];
        if (OwnerId == CityGames::UnownedTile)
        {
            AuthState->bAwaitingPurchaseDecision = true;
            AuthState->PendingTileIndex = Tile.Index;
            AuthState->PendingTurnDie1 = Die1;
            AuthState->PendingTurnDie2 = Die2;
            AuthState->bPendingPassedStart = Move->bPassedStart;

            if (ActivePlayer.Balance >= Tile.PurchasePrice)
            {
                AuthState->LastStatusBanner = FString::Printf(
                    TEXT("%sOyuncu %d, %s karesine geldi (Fiyat: %d, Kira: %d). Satin alma karari bekleniyor."),
                    *PassStartNote,
                    ActivePlayer.PlayerId,
                    *TileName,
                    Tile.PurchasePrice,
                    Tile.BaseRent);
            }
            else
            {
                AuthState->LastStatusBanner = FString::Printf(
                    TEXT("%sOyuncu %d, %s karesine geldi. Yetersiz bakiye (%d/%d)."),
                    *PassStartNote,
                    ActivePlayer.PlayerId,
                    *TileName,
                    ActivePlayer.Balance,
                    Tile.PurchasePrice);
            }

            SyncToGameState();
            return true;
        }

        if (OwnerId != ActivePlayer.PlayerId)
        {
            CityGames::FGamePlayer* Recipient = FindPlayerByIdMutable(CoreState, OwnerId);
            if (Recipient != nullptr && !Recipient->bBankrupt && !Recipient->bDisconnected && Tile.BaseRent > 0)
            {
                bool bBankrupted = false;
                const int32 Paid = ApplyAuthoritativeCharge(CoreState, ActivePlayer, Tile.BaseRent, Recipient, bBankrupted);
                if (bBankrupted)
                {
                    ActionSummary = FString::Printf(
                        TEXT("%s%s karesinde Oyuncu %d'e %d kira odendi ve oyuncu iflas etti."),
                        *PassStartNote,
                        *TileName,
                        OwnerId,
                        Paid);
                }
                else
                {
                    ActionSummary = FString::Printf(
                        TEXT("%s%s karesinde Oyuncu %d'e %d kira odendi."),
                        *PassStartNote,
                        *TileName,
                        OwnerId,
                        Paid);
                }
            }
            else
            {
                ActionSummary = FString::Printf(TEXT("%s%s karesine gelindi."), *PassStartNote, *TileName);
            }
        }
        else
        {
            ActionSummary = FString::Printf(TEXT("%sKendi mulkune (%s) geldi."), *PassStartNote, *TileName);
        }
        break;
    }
    case CityGames::ETileKind::Tax:
    {
        bool bBankrupted = false;
        const int32 Paid = ApplyAuthoritativeCharge(CoreState, ActivePlayer, CityGames::TaxAmount, nullptr, bBankrupted);
        ActionSummary = FString::Printf(
            TEXT("%s%s vergisi odendi (-%d)%s"),
            *PassStartNote,
            *TileName,
            Paid,
            bBankrupted ? TEXT(" ve iflas etti.") : TEXT("."));
        break;
    }
    case CityGames::ETileKind::Chance:
        ActivePlayer.Balance = CityGames::SafeAddInt(ActivePlayer.Balance, CityGames::ChanceReward);
        ActionSummary = FString::Printf(TEXT("%s%s: +%d odul."), *PassStartNote, *TileName, CityGames::ChanceReward);
        break;
    case CityGames::ETileKind::Community:
    {
        bool bBankrupted = false;
        const int32 Paid = ApplyAuthoritativeCharge(CoreState, ActivePlayer, CityGames::CommunityCost, nullptr, bBankrupted);
        ActionSummary = FString::Printf(
            TEXT("%s%s odemesi (-%d)%s"),
            *PassStartNote,
            *TileName,
            Paid,
            bBankrupted ? TEXT(" ve iflas etti.") : TEXT("."));
        break;
    }
    case CityGames::ETileKind::GoToPenalty:
    {
        ActivePlayer.TileIndex = CityGames::PenaltyTileIndex;
        ActivePlayer.SkipTurns = 1;
        bool bBankrupted = false;
        const int32 Paid = ApplyAuthoritativeCharge(CoreState, ActivePlayer, CityGames::PenaltyFine, nullptr, bBankrupted);
        ActionSummary = FString::Printf(
            TEXT("%s%s: Kare %d'e gonderildi, -%d ceza%s"),
            *PassStartNote,
            *TileName,
            CityGames::PenaltyTileIndex,
            Paid,
            bBankrupted ? TEXT(" ve iflas etti.") : TEXT("."));
        break;
    }
    case CityGames::ETileKind::Start:
    case CityGames::ETileKind::FreeParking:
    case CityGames::ETileKind::PenaltyZone:
        ActionSummary = FString::Printf(TEXT("%s%s karesinde durdu."), *PassStartNote, *TileName);
        break;
    }

    ++CoreState.CompletedTurns;
    AuthState->LastStatusBanner = FString::Printf(TEXT("Oyuncu %d: %s"), ActivePlayer.PlayerId, *ActionSummary);
    AppendTurnLog(ActivePlayer.PlayerId, Die1, Die2, ActivePlayer.TileIndex, ActionSummary);

    CityGames::EvaluateGameEnd(CoreState);
    if (!CoreState.bFinished)
    {
        CityGames::AdvanceActivePlayerSlot(CoreState);
    }
    FinalizeMatchStateFromCore();
    SyncToGameState();
    return true;
}

bool ACityGameMode::HandlePurchaseDecision(int32 RequestingPlayerId, bool bWantsToBuy)
{
    if (!AuthState ||
        AuthState->MatchPhase != ECityMatchPhase::InGame ||
        AuthState->CoreState.bFinished ||
        !AuthState->bAwaitingPurchaseDecision)
    {
        return false;
    }

    CityGames::FGameState& CoreState = AuthState->CoreState;
    if (CoreState.ActivePlayerSlot < 0 ||
        static_cast<std::size_t>(CoreState.ActivePlayerSlot) >= CoreState.Players.size())
    {
        return false;
    }

    CityGames::FGamePlayer& ActivePlayer = CoreState.Players[static_cast<std::size_t>(CoreState.ActivePlayerSlot)];
    if (ActivePlayer.PlayerId != RequestingPlayerId || ActivePlayer.bBankrupt || ActivePlayer.bDisconnected)
    {
        return false;
    }

    const int32 TileIndex = AuthState->PendingTileIndex;
    if (TileIndex < 0 || TileIndex >= CityGames::TileCount)
    {
        return false;
    }

    const std::size_t TileSlot = static_cast<std::size_t>(TileIndex);
    const CityGames::FTileDefinition& Tile = CityGames::DefaultBoardTiles[TileSlot];
    if (Tile.Kind != CityGames::ETileKind::Property || CoreState.Owners[TileSlot] != CityGames::UnownedTile)
    {
        return false;
    }

    const FString TileName = TileNameToFString(Tile.Name);
    const FString PassStartNote = AuthState->bPendingPassedStart
        ? FString::Printf(TEXT("Baslangic gecildi (+%d). "), CityGames::PassStartBonus)
        : FString();

    FString ActionSummary;
    if (bWantsToBuy)
    {
        if (ActivePlayer.Balance >= Tile.PurchasePrice)
        {
            ActivePlayer.Balance -= Tile.PurchasePrice;
            CoreState.Owners[TileSlot] = ActivePlayer.PlayerId;
            ActionSummary = FString::Printf(
                TEXT("%s%s mulku %d karsiliginda satin alindi."),
                *PassStartNote,
                *TileName,
                Tile.PurchasePrice);
        }
        else
        {
            ActionSummary = FString::Printf(
                TEXT("%s%s satin alinamadi: yetersiz bakiye (%d/%d)."),
                *PassStartNote,
                *TileName,
                ActivePlayer.Balance,
                Tile.PurchasePrice);
        }
    }
    else
    {
        ActionSummary = FString::Printf(TEXT("%s%s satin alinmadi."), *PassStartNote, *TileName);
    }

    const int32 LogDie1 = AuthState->PendingTurnDie1;
    const int32 LogDie2 = AuthState->PendingTurnDie2;

    AuthState->bAwaitingPurchaseDecision = false;
    AuthState->PendingTileIndex = -1;
    AuthState->PendingTurnDie1 = 0;
    AuthState->PendingTurnDie2 = 0;
    AuthState->bPendingPassedStart = false;

    ++CoreState.CompletedTurns;
    AuthState->LastStatusBanner = FString::Printf(TEXT("Oyuncu %d: %s"), ActivePlayer.PlayerId, *ActionSummary);
    AppendTurnLog(ActivePlayer.PlayerId, LogDie1, LogDie2, ActivePlayer.TileIndex, ActionSummary);

    CityGames::EvaluateGameEnd(CoreState);
    if (!CoreState.bFinished)
    {
        CityGames::AdvanceActivePlayerSlot(CoreState);
    }
    FinalizeMatchStateFromCore();
    SyncToGameState();
    return true;
}

bool ACityGameMode::HandlePlayerDisconnect(int32 PlayerId, bool /*bWasHost*/)
{
    if (!AuthState || AuthState->MatchPhase == ECityMatchPhase::Finished)
    {
        return false;
    }

    if (AuthState->MatchPhase == ECityMatchPhase::Lobby)
    {
        int32 RemovedIndex = INDEX_NONE;
        for (int32 i = 0; i < AuthState->RegisteredPlayers.Num(); ++i)
        {
            if (AuthState->RegisteredPlayers[i].PlayerId == PlayerId)
            {
                RemovedIndex = i;
                break;
            }
        }
        if (RemovedIndex == INDEX_NONE)
        {
            return false;
        }
        const bool bRemovedHost = AuthState->RegisteredPlayers[RemovedIndex].bIsHost;
        AuthState->RegisteredPlayers.RemoveAt(RemovedIndex);
        if (AuthState->RegisteredPlayers.Num() == 0)
        {
            AuthState->MatchPhase = ECityMatchPhase::MainMenu;
            AuthState->EndReason = ECityEndReason::Ongoing;
            AuthState->WinnerPlayerId = -1;
            AuthState->LastDie1 = 0;
            AuthState->LastDie2 = 0;
        }
        else if (bRemovedHost)
        {
            AuthState->RegisteredPlayers[0].bIsHost = true;
        }
        if (ACityGameState* GS = GetCityGameState())
        {
            for (APlayerState* BasePS : GS->PlayerArray)
            {
                ACityPlayerState* CityPS = Cast<ACityPlayerState>(BasePS);
                if (CityPS != nullptr && CityPS->CityPlayerId == PlayerId)
                {
                    CityPS->bIsHost = false;
                    CityPS->CityPlayerId = -1;
                }
            }
        }
        AuthState->LastStatusBanner = FString::Printf(TEXT("Oyuncu %d lobiden ayrildi."), PlayerId);
        SyncToGameState();
        return true;
    }

    int32 PlayerSlot = -1;
    CityGames::FGamePlayer* Player = FindPlayerByIdMutable(AuthState->CoreState, PlayerId, &PlayerSlot);
    if (Player == nullptr || Player->bDisconnected)
    {
        return false;
    }

    const FCityRegisteredPlayer* Reg = AuthState->FindRegistered(PlayerId);
    const bool bAuthoritativeHost = (Reg != nullptr) && Reg->bIsHost;

    CityGames::FGameState& CoreState = AuthState->CoreState;
    const bool bWasActiveTurn = (PlayerSlot == CoreState.ActivePlayerSlot);

    Player->bDisconnected = true;
    CityGames::ReleasePlayerProperties(CoreState, PlayerId);

    if (bWasActiveTurn && AuthState->bAwaitingPurchaseDecision)
    {
        ++CoreState.CompletedTurns;
        const FString BonusText = AuthState->bPendingPassedStart
            ? FString::Printf(TEXT(" (+%d baslangic bonusu)"), CityGames::PassStartBonus)
            : TEXT("");
        AppendTurnLog(
            PlayerId,
            AuthState->PendingTurnDie1,
            AuthState->PendingTurnDie2,
            Player->TileIndex,
            FString::Printf(TEXT("Satin alma karari beklenirken ayrildi%s."), *BonusText));
        AuthState->bAwaitingPurchaseDecision = false;
        AuthState->PendingTileIndex = -1;
        AuthState->PendingTurnDie1 = 0;
        AuthState->PendingTurnDie2 = 0;
        AuthState->bPendingPassedStart = false;
    }

    if (bAuthoritativeHost)
    {
        CoreState.bFinished = true;
        CoreState.WinnerPlayerId = -1;
        AuthState->EndReason = ECityEndReason::HostDisconnected;
        AuthState->WinnerPlayerId = -1;
        AuthState->MatchPhase = ECityMatchPhase::Finished;
        AuthState->LastStatusBanner = FString::Printf(TEXT("Kurucu (Oyuncu %d) ayrildi. Mac sonlandirildi."), PlayerId);
    }
    else
    {
        CityGames::EvaluateGameEnd(CoreState);
        if (!CoreState.bFinished && bWasActiveTurn)
        {
            CityGames::AdvanceActivePlayerSlot(CoreState);
        }
        FinalizeMatchStateFromCore();
        AuthState->LastStatusBanner = FString::Printf(TEXT("Oyuncu %d oyundan ayrildi."), PlayerId);
    }

    if (CoreState.bFinished || AuthState->MatchPhase == ECityMatchPhase::Finished)
    {
        AuthState->bAwaitingPurchaseDecision = false;
        AuthState->PendingTileIndex = -1;
        AuthState->PendingTurnDie1 = 0;
        AuthState->PendingTurnDie2 = 0;
        AuthState->bPendingPassedStart = false;
    }

    SyncToGameState();
    return true;
}

ACityGameState* ACityGameMode::GetCityGameState() const
{
    if (OverrideGameState != nullptr)
    {
        return OverrideGameState.Get();
    }
    return GetGameState<ACityGameState>();
}

void ACityGameMode::SetOverrideGameState(ACityGameState* InGameState)
{
    OverrideGameState = InGameState;
    SyncToGameState();
}

#if WITH_DEV_AUTOMATION_TESTS || !UE_BUILD_SHIPPING
bool ACityGameMode::SetPlayerTileIndexForTest(int32 PlayerId, int32 TileIndex)
{
    if (!AuthState || AuthState->MatchPhase != ECityMatchPhase::InGame || AuthState->CoreState.bFinished)
    {
        return false;
    }
    if (TileIndex < 0 || TileIndex >= CityGames::TileCount)
    {
        return false;
    }

    CityGames::FGamePlayer* Player = FindPlayerByIdMutable(AuthState->CoreState, PlayerId);
    if (Player == nullptr)
    {
        return false;
    }

    Player->TileIndex = TileIndex;
    SyncToGameState();
    return true;
}
#endif

void ACityGameMode::FinalizeMatchStateFromCore()
{
    if (!AuthState)
    {
        return;
    }
    if (AuthState->CoreState.bFinished)
    {
        AuthState->MatchPhase = ECityMatchPhase::Finished;
        AuthState->WinnerPlayerId = AuthState->CoreState.WinnerPlayerId;
        if (AuthState->EndReason != ECityEndReason::HostDisconnected)
        {
            AuthState->EndReason = ConvertEndReason(AuthState->CoreState.EndReason);
        }
    }
}

void ACityGameMode::AppendTurnLog(
    int32 ActivePlayerId,
    int32 Die1,
    int32 Die2,
    int32 NewTileIndex,
    const FString& Summary)
{
    if (!AuthState)
    {
        return;
    }
    FCityTurnLogEntry Entry;
    Entry.TurnNumber = AuthState->CoreState.CompletedTurns;
    Entry.ActivePlayerId = ActivePlayerId;
    Entry.Die1 = Die1;
    Entry.Die2 = Die2;
    Entry.NewTileIndex = NewTileIndex;
    Entry.ActionSummary = Summary;

    Entry.Players.Reset();
    for (const CityGames::FGamePlayer& Player : AuthState->CoreState.Players)
    {
        FCityTurnPlayerSnapshot Snap;
        Snap.PlayerId = Player.PlayerId;
        Snap.TileIndex = Player.TileIndex;
        Snap.Balance = Player.Balance;
        Entry.Players.Add(Snap);
    }

    Entry.TileOwners.SetNum(CityGames::TileCount);
    for (int32 TileIdx = 0; TileIdx < CityGames::TileCount; ++TileIdx)
    {
        Entry.TileOwners[TileIdx] = AuthState->CoreState.Owners[static_cast<std::size_t>(TileIdx)];
    }

    AuthState->TurnLog.Add(Entry);
}

void ACityGameMode::SyncToGameState()
{
    ACityGameState* GS = GetCityGameState();
    if (!AuthState || GS == nullptr)
    {
        return;
    }

    const CityGames::FGameState& CoreState = AuthState->CoreState;

    GS->MatchPhase = AuthState->MatchPhase;
    GS->CompletedTurns = CoreState.CompletedTurns;
    GS->MaxTurns = CoreState.MaxTurns;
    GS->LastDie1 = AuthState->LastDie1;
    GS->LastDie2 = AuthState->LastDie2;
    GS->WinnerPlayerId = AuthState->WinnerPlayerId;
    GS->EndReason = AuthState->EndReason;
    GS->LastStatusBanner = AuthState->LastStatusBanner;
    GS->TurnLog = AuthState->TurnLog;

    GS->TileOwners.SetNum(CityGames::TileCount);
    for (int32 TileIdx = 0; TileIdx < CityGames::TileCount; ++TileIdx)
    {
        if (AuthState->MatchPhase == ECityMatchPhase::InGame || AuthState->MatchPhase == ECityMatchPhase::Finished)
        {
            GS->TileOwners[TileIdx] = CoreState.Owners[static_cast<std::size_t>(TileIdx)];
        }
        else
        {
            GS->TileOwners[TileIdx] = CityGames::UnownedTile;
        }
    }

    int32 ActiveId = -1;
    if (AuthState->MatchPhase == ECityMatchPhase::InGame &&
        !CoreState.bFinished &&
        CoreState.ActivePlayerSlot >= 0 &&
        static_cast<std::size_t>(CoreState.ActivePlayerSlot) < CoreState.Players.size())
    {
        ActiveId = CoreState.Players[static_cast<std::size_t>(CoreState.ActivePlayerSlot)].PlayerId;
    }
    GS->ActivePlayerId = ActiveId;

    GS->PlayerSummaries.Reset();
    if (AuthState->MatchPhase == ECityMatchPhase::InGame || AuthState->MatchPhase == ECityMatchPhase::Finished)
    {
        for (const CityGames::FGamePlayer& Player : CoreState.Players)
        {
            int32 OwnedCount = 0;
            int32 PropertyValue = 0;
            for (int32 TileIdx = 0; TileIdx < CityGames::TileCount; ++TileIdx)
            {
                const std::size_t Slot = static_cast<std::size_t>(TileIdx);
                if (CoreState.Owners[Slot] == Player.PlayerId)
                {
                    ++OwnedCount;
                    PropertyValue = CityGames::SafeAddInt(PropertyValue, CityGames::DefaultBoardTiles[Slot].PurchasePrice);
                }
            }

            const FCityRegisteredPlayer* Reg = AuthState->FindRegistered(Player.PlayerId);
            FCityPlayerSummary Summary;
            Summary.PlayerId = Player.PlayerId;
            Summary.PlayerNumber = Player.PlayerId >= 0 ? (Player.PlayerId + 1) : 0;
            Summary.DisplayName = Reg != nullptr ? Reg->DisplayName : FString::Printf(TEXT("Oyuncu %d"), Player.PlayerId + 1);
            Summary.TileIndex = Player.TileIndex;
            Summary.Balance = Player.Balance;
            Summary.OwnedPropertyCount = OwnedCount;
            Summary.PropertyValue = PropertyValue;
            Summary.NetWorth = CityGames::ComputeNetWorth64(CoreState, Player.PlayerId);
            Summary.bIsHost = Reg != nullptr ? Reg->bIsHost : false;
            Summary.bBankrupt = Player.bBankrupt;
            Summary.bDisconnected = Player.bDisconnected;
            Summary.bIsActiveTurn = (Player.PlayerId == ActiveId);
            GS->PlayerSummaries.Add(Summary);

            for (APlayerState* BasePS : GS->PlayerArray)
            {
                ACityPlayerState* CityPS = Cast<ACityPlayerState>(BasePS);
                if (CityPS != nullptr && CityPS->CityPlayerId == Summary.PlayerId)
                {
                    CityPS->TileIndex = Summary.TileIndex;
                    CityPS->Balance = Summary.Balance;
                    CityPS->OwnedPropertyCount = Summary.OwnedPropertyCount;
                    CityPS->PropertyValue = Summary.PropertyValue;
                    CityPS->NetWorth64 = Summary.NetWorth;
                    CityPS->bIsHost = Summary.bIsHost;
                    CityPS->bBankrupt = Summary.bBankrupt;
                    CityPS->bDisconnected = Summary.bDisconnected;
                }
            }
        }
    }
    else
    {
        for (const FCityRegisteredPlayer& Reg : AuthState->RegisteredPlayers)
        {
            FCityPlayerSummary Summary;
            Summary.PlayerId = Reg.PlayerId;
            Summary.PlayerNumber = Reg.PlayerId >= 0 ? (Reg.PlayerId + 1) : 0;
            Summary.DisplayName = Reg.DisplayName;
            Summary.bIsHost = Reg.bIsHost;
            GS->PlayerSummaries.Add(Summary);

            for (APlayerState* BasePS : GS->PlayerArray)
            {
                ACityPlayerState* CityPS = Cast<ACityPlayerState>(BasePS);
                if (CityPS != nullptr && CityPS->CityPlayerId == Reg.PlayerId)
                {
                    CityPS->bIsHost = Reg.bIsHost;
                }
            }
        }
    }

    GS->PendingOffer = FCityPendingOffer{};
    if (AuthState->MatchPhase == ECityMatchPhase::InGame &&
        !AuthState->CoreState.bFinished &&
        AuthState->bAwaitingPurchaseDecision &&
        AuthState->PendingTileIndex >= 0 &&
        AuthState->PendingTileIndex < CityGames::TileCount)
    {
        const CityGames::FTileDefinition& Tile = CityGames::DefaultBoardTiles[static_cast<std::size_t>(AuthState->PendingTileIndex)];
        GS->PendingOffer.bVisible = true;
        GS->PendingOffer.TileIndex = Tile.Index;
        GS->PendingOffer.TileName = TileNameToFString(Tile.Name);
        GS->PendingOffer.PurchasePrice = Tile.PurchasePrice;
        GS->PendingOffer.RentAmount = Tile.BaseRent;
        GS->PendingOffer.OwnerPlayerId = CityGames::UnownedTile;
    }
}

namespace
{
    CityGames::EBoardTheme ToSharedTheme(ECityBoardTheme Theme)
    {
        switch (Theme)
        {
        case ECityBoardTheme::Europe:
            return CityGames::EBoardTheme::Europe;
        case ECityBoardTheme::Turkey:
            return CityGames::EBoardTheme::Turkey;
        case ECityBoardTheme::WorldTour:
        default:
            return CityGames::EBoardTheme::WorldTour;
        }
    }

    ECityBoardTheme FromSharedTheme(CityGames::EBoardTheme Theme)
    {
        switch (Theme)
        {
        case CityGames::EBoardTheme::Europe:
            return ECityBoardTheme::Europe;
        case CityGames::EBoardTheme::Turkey:
            return ECityBoardTheme::Turkey;
        case CityGames::EBoardTheme::WorldTour:
        default:
            return ECityBoardTheme::WorldTour;
        }
    }

    CityGames::EMatchPlayMode ToSharedPlayMode(ECityMatchPlayMode Mode)
    {
        return Mode == ECityMatchPlayMode::Teams2v2
            ? CityGames::EMatchPlayMode::Teams2v2
            : CityGames::EMatchPlayMode::FreeForAll;
    }

    ECityMatchPlayMode FromSharedPlayMode(CityGames::EMatchPlayMode Mode)
    {
        return Mode == CityGames::EMatchPlayMode::Teams2v2
            ? ECityMatchPlayMode::Teams2v2
            : ECityMatchPlayMode::FreeForAll;
    }

    ECityMatchPhase FromSharedSessionPhase(CityGames::EMonopolySessionPhase Phase)
    {
        switch (Phase)
        {
        case CityGames::EMonopolySessionPhase::InGame:
            return ECityMatchPhase::InGame;
        case CityGames::EMonopolySessionPhase::Finished:
            return ECityMatchPhase::Finished;
        case CityGames::EMonopolySessionPhase::Lobby:
        default:
            return ECityMatchPhase::Lobby;
        }
    }

    ECityMonopolySubPhase FromSharedSubPhase(CityGames::EMonopolyTurnSubPhase SubPhase)
    {
        switch (SubPhase)
        {
        case CityGames::EMonopolyTurnSubPhase::WaitingForRoll:
            return ECityMonopolySubPhase::WaitingForRoll;
        case CityGames::EMonopolyTurnSubPhase::AwaitingBuyDecision:
            return ECityMonopolySubPhase::AwaitingBuyDecision;
        case CityGames::EMonopolyTurnSubPhase::AwaitingAuctionBids:
            return ECityMonopolySubPhase::AwaitingAuctionBids;
        case CityGames::EMonopolyTurnSubPhase::AwaitingDebtLiquidation:
            return ECityMonopolySubPhase::AwaitingDebtLiquidation;
        case CityGames::EMonopolyTurnSubPhase::PostMoveManagement:
            return ECityMonopolySubPhase::PostMoveManagement;
        case CityGames::EMonopolyTurnSubPhase::None:
        default:
            return ECityMonopolySubPhase::None;
        }
    }

    ECityBuildingTier FromSharedBuildingTier(CityGames::EBuildingTier Tier)
    {
        switch (Tier)
        {
        case CityGames::EBuildingTier::House:
            return ECityBuildingTier::House;
        case CityGames::EBuildingTier::Apartment:
            return ECityBuildingTier::Apartment;
        case CityGames::EBuildingTier::Complex:
            return ECityBuildingTier::Complex;
        case CityGames::EBuildingTier::Skyscraper:
            return ECityBuildingTier::Skyscraper;
        case CityGames::EBuildingTier::Land:
        default:
            return ECityBuildingTier::Land;
        }
    }

    ECityMonopolyVisualEventKind FromSharedEventKind(CityGames::EMonopolyVisualEventKind Kind)
    {
        return static_cast<ECityMonopolyVisualEventKind>(static_cast<uint8>(Kind));
    }

    ECityEndReason FromSharedEndReason(CityGames::EGameEndReason Reason)
    {
        switch (Reason)
        {
        case CityGames::EGameEndReason::LastPlayerStanding:
            return ECityEndReason::LastPlayerStanding;
        case CityGames::EGameEndReason::MaxRoundsReached:
            return ECityEndReason::MaxRoundsReached;
        case CityGames::EGameEndReason::Ongoing:
        default:
            return ECityEndReason::Ongoing;
        }
    }

    FString StdUtf8ToFString(const std::string& Str)
    {
        return FString(UTF8_TO_TCHAR(Str.c_str()));
    }

    std::string FStringToStdUtf8(const FString& Str)
    {
        return std::string(TCHAR_TO_UTF8(*Str));
    }

    FCityMonopolyHudSnapshot ConvertMonopolySnapshot(const CityGames::FMonopolyHudSnapshot& Src, bool bActive)
    {
        FCityMonopolyHudSnapshot Dst;
        Dst.bActive = bActive;
        Dst.Phase = FromSharedSessionPhase(Src.Phase);
        Dst.SubPhase = FromSharedSubPhase(Src.SubPhase);
        Dst.Theme = FromSharedTheme(Src.Theme);
        Dst.PlayMode = FromSharedPlayMode(Src.PlayMode);
        Dst.ActivePlayerId = Src.ActivePlayerId;
        Dst.CompletedTurns = Src.CompletedTurns;
        Dst.RoundNumber = Src.RoundNumber;
        Dst.MaxRounds = Src.MaxRounds;
        Dst.LastDie1 = Src.LastDie1;
        Dst.LastDie2 = Src.LastDie2;
        Dst.PendingBuyTileIndex = Src.PendingBuyTileIndex;
        Dst.PendingBuyPrice = Src.PendingBuyPrice;

        Dst.PendingDebt.bActive = Src.PendingDebt.bActive;
        Dst.PendingDebt.DebtorPlayerId = Src.PendingDebt.DebtorPlayerId;
        Dst.PendingDebt.CreditorPlayerId = Src.PendingDebt.CreditorPlayerId;
        Dst.PendingDebt.AmountOwed = Src.PendingDebt.AmountOwed;
        Dst.PendingDebt.Reason = StdUtf8ToFString(Src.PendingDebt.ReasonTr);

        Dst.ActiveAuction.bActive = Src.ActiveAuction.bActive;
        Dst.ActiveAuction.TileIndex = Src.ActiveAuction.TileIndex;
        Dst.ActiveAuction.HighestBidderId = Src.ActiveAuction.HighestBidderId;
        Dst.ActiveAuction.HighestBid = Src.ActiveAuction.HighestBid;
        for (int Id : Src.ActiveAuction.EligibleBidderIds)
        {
            Dst.ActiveAuction.EligibleBidderIds.Add(Id);
        }
        for (int Id : Src.ActiveAuction.PassedBidderIds)
        {
            Dst.ActiveAuction.PassedBidderIds.Add(Id);
        }

        Dst.bAuctionsEnabled = Src.bAuctionsEnabled;
        Dst.WinnerPlayerId = Src.WinnerPlayerId;
        Dst.WinningTeamId = Src.WinningTeamId;
        Dst.EndReason = FromSharedEndReason(Src.EndReason);
        Dst.LastBanner = StdUtf8ToFString(Src.LastBannerTr);

        Dst.Players.Reserve(static_cast<int32>(Src.Players.size()));
        for (const CityGames::FMonopolyPlayerHudView& P : Src.Players)
        {
            FCityMonopolyPlayerState OutP;
            OutP.PlayerId = P.PlayerId;
            OutP.PlayerNumber = P.PlayerId >= 0 ? (P.PlayerId + 1) : 0;
            OutP.DisplayName = StdUtf8ToFString(P.DisplayName);
            OutP.TeamId = P.TeamId;
            OutP.TileIndex = P.TileIndex;
            OutP.Balance = P.Balance;
            OutP.OwnedPropertyCount = P.OwnedPropertyCount;
            OutP.NetWorth = static_cast<int64>(P.NetWorth64);
            OutP.bIsHost = P.bIsHost;
            OutP.bInJail = P.bInJail;
            OutP.JailTurnsLeft = P.JailTurnsLeft;
            OutP.FreeJailCards = P.FreeJailCards;
            OutP.bBankrupt = P.bBankrupt;
            OutP.bDisconnected = P.bDisconnected;
            OutP.bIsActiveTurn = P.bIsActiveTurn;
            Dst.Players.Add(MoveTemp(OutP));
        }

        Dst.Tiles.Reserve(static_cast<int32>(Src.Tiles.size()));
        for (const CityGames::FMonopolyTileHudView& T : Src.Tiles)
        {
            FCityMonopolyTileState OutT;
            OutT.TileIndex = T.TileIndex;
            OutT.Name = TileNameToFString(T.Name);
            OutT.GroupId = T.GroupId;
            OutT.PurchasePrice = T.PurchasePrice;
            OutT.BaseRent = T.BaseRent;
            OutT.CurrentRent = T.CurrentRent;
            OutT.OwnerPlayerId = T.OwnerPlayerId;
            OutT.OwnerPlayerNumber = (T.OwnerPlayerId >= 0) ? (T.OwnerPlayerId + 1) : 0;
            OutT.OwnerProfileIndex = -1;
            OutT.Tier = FromSharedBuildingTier(T.Tier);
            OutT.bMortgaged = T.bMortgaged;
            OutT.bCanBuild = T.bCanBuild;
            OutT.NextUpgradeCost = T.NextUpgradeCost;
            OutT.bCanDowngrade = T.bCanDowngrade;
            Dst.Tiles.Add(MoveTemp(OutT));
        }

        Dst.LocalActions.bCanStartMatch = Src.LocalActions.bCanStartMatch;
        Dst.LocalActions.bCanRoll = Src.LocalActions.bCanRoll;
        Dst.LocalActions.bCanPayJailBail = Src.LocalActions.bCanPayJailBail;
        Dst.LocalActions.bCanUseFreeJailCard = Src.LocalActions.bCanUseFreeJailCard;
        Dst.LocalActions.bCanBuyPendingTile = Src.LocalActions.bCanBuyPendingTile;
        Dst.LocalActions.bCanPassPendingTile = Src.LocalActions.bCanPassPendingTile;
        Dst.LocalActions.bCanBidAuction = Src.LocalActions.bCanBidAuction;
        Dst.LocalActions.bCanPassAuction = Src.LocalActions.bCanPassAuction;
        Dst.LocalActions.bCanManageAssets = Src.LocalActions.bCanManageAssets;
        Dst.LocalActions.bCanLiquidateAssets = Src.LocalActions.bCanLiquidateAssets;
        Dst.LocalActions.bCanTransferCashToTeammate = Src.LocalActions.bCanTransferCashToTeammate;
        Dst.LocalActions.bCanEndTurn = Src.LocalActions.bCanEndTurn;
        Dst.LocalActions.bMustResolveDebt = Src.LocalActions.bMustResolveDebt;
        Dst.LocalActions.bCanDeclareBankruptcy = Src.LocalActions.bCanDeclareBankruptcy;
        return Dst;
    }

    FCityMonopolyVisualEvent ConvertVisualEvent(const CityGames::FMonopolyVisualEvent& Src)
    {
        FCityMonopolyVisualEvent Dst;
        Dst.Seq = static_cast<int64>(Src.Seq);
        Dst.Kind = FromSharedEventKind(Src.Kind);
        Dst.PrimaryPlayerId = Src.PrimaryPlayerId;
        Dst.SecondaryPlayerId = Src.SecondaryPlayerId;
        Dst.TileIndex = Src.TileIndex;
        Dst.Amount = Src.Amount;
        Dst.NewTier = FromSharedBuildingTier(Src.NewTier);
        Dst.CardId = Src.CardId;
        Dst.Message = StdUtf8ToFString(Src.MessageTr);
        return Dst;
    }
}

bool ACityGameMode::IsMonopolyModeActive() const
{
    return MonopolyState && MonopolyState->bActive;
}

bool ACityGameMode::EnableMonopolyLobbyMode(FString& OutError)
{
    OutError.Reset();
    if (!MonopolyState)
    {
        OutError = TEXT("Monopoly oturum durumu hazir degil.");
        return false;
    }
    if (MonopolyState->bActive)
    {
        return true;
    }

    MonopolyState->Session = CityGames::FMonopolySession();
    MonopolyState->PendingTradeOffer = FCityMonopolyPendingTradeOffer();
    MonopolyState->DisplayNameOverrides.Empty();

    FCityMonopolyLobbyConfig DefaultCfg;
    DefaultCfg.Theme = ECityBoardTheme::WorldTour;
    DefaultCfg.PlayMode = ECityMatchPlayMode::FreeForAll;
    DefaultCfg.InitialBalance = 1500;
    DefaultCfg.PassStartBonus = 200;
    DefaultCfg.MaxRounds = 40;
    DefaultCfg.bEnablePropertyAuctions = true;
    DefaultCfg.bAllowUpcomingThemes = false;
    if (!ConfigureMonopolyLobby(DefaultCfg, OutError))
    {
        return false;
    }

    if (AuthState && AuthState->RegisteredPlayers.Num() > 0)
    {
        TMap<int32, int32> RemappedIds;
        for (const FCityRegisteredPlayer& Entry : AuthState->RegisteredPlayers)
        {
            int32 NewId = -1;
            if (!RegisterMonopolyPlayer(Entry.DisplayName, Entry.bIsHost, NewId, OutError))
            {
                return false;
            }
            RemappedIds.Add(Entry.PlayerId, NewId);
        }
        if (UWorld* World = GetWorld())
        {
            for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
            {
                ACityPlayerController* CityPC = Cast<ACityPlayerController>(It->Get());
                ACityPlayerState* CityPS = CityPC ? CityPC->GetPlayerState<ACityPlayerState>() : nullptr;
                if (CityPC && CityPS)
                {
                    if (const int32* Mapped = RemappedIds.Find(CityPS->CityPlayerId))
                    {
                        CityPS->CityPlayerId = *Mapped;
                        CityPC->LocalCityPlayerId = *Mapped;
                    }
                }
            }
        }
    }

    SyncMonopolyToGameState();
    return true;
}

bool ACityGameMode::SetMonopolyLobbyPlayerTeam(int32 PlayerId, int32 TeamId, FString& OutError)
{
    OutError.Reset();
    if (!MonopolyState || !MonopolyState->bActive)
    {
        OutError = TEXT("Monopoly modu aktif degil.");
        return false;
    }
    std::string Err;
    if (!MonopolyState->Session.SetLobbyPlayerTeam(PlayerId, TeamId, Err))
    {
        OutError = StdUtf8ToFString(Err);
        return false;
    }
    SyncMonopolyToGameState();
    return true;
}

bool ACityGameMode::ConfigureMonopolyLobby(const FCityMonopolyLobbyConfig& Config, FString& OutError)
{
    OutError.Reset();
    if (!MonopolyState)
    {
        OutError = TEXT("Monopoly oturum durumu hazir degil.");
        return false;
    }

    FCityMonopolyLobbyConfig EffectiveConfig = Config;
    if (EffectiveConfig.TurnOrderSeed <= 0)
    {
        EffectiveConfig.TurnOrderSeed = FMath::RandRange(1, MAX_int32 - 1);
    }
    if (EffectiveConfig.CardDeckSeed <= 0)
    {
        EffectiveConfig.CardDeckSeed = FMath::RandRange(1, MAX_int32 - 1);
    }

    CityGames::FMonopolySessionLobbyConfig NativeConfig;
    NativeConfig.Setup.Theme = ToSharedTheme(EffectiveConfig.Theme);
    NativeConfig.Setup.PlayMode = ToSharedPlayMode(EffectiveConfig.PlayMode);
    NativeConfig.Setup.InitialBalance = EffectiveConfig.InitialBalance;
    NativeConfig.Setup.StartBonus = EffectiveConfig.PassStartBonus;
    NativeConfig.Setup.MaxRounds = EffectiveConfig.MaxRounds;
    NativeConfig.Setup.bEnablePropertyAuctions = EffectiveConfig.bEnablePropertyAuctions;
    NativeConfig.Setup.TurnOrderSeed = static_cast<std::uint32_t>(EffectiveConfig.TurnOrderSeed);
    NativeConfig.Setup.DeckShuffleSeed = static_cast<std::uint32_t>(EffectiveConfig.CardDeckSeed);
    NativeConfig.bAllowUpcomingThemes = EffectiveConfig.bAllowUpcomingThemes;

    std::string Err;
    if (!MonopolyState->Session.ConfigureLobby(NativeConfig, Err))
    {
        OutError = StdUtf8ToFString(Err);
        return false;
    }

    MonopolyState->bActive = true;
    if (ACityGameState* GS = GetCityGameState())
    {
        GS->MonopolyLobbyConfig = EffectiveConfig;
    }
    SyncMonopolyToGameState();
    return true;
}

bool ACityGameMode::RegisterMonopolyPlayer(const FString& DisplayName, bool bAsHost, int32& OutPlayerId, FString& OutError)
{
    OutPlayerId = -1;
    OutError.Reset();
    if (!MonopolyState)
    {
        OutError = TEXT("Monopoly oturum durumu hazir degil.");
        return false;
    }

    std::string Err;
    int AssignedId = -1;
    if (!MonopolyState->Session.RegisterPlayer(FStringToStdUtf8(DisplayName), bAsHost, AssignedId, Err))
    {
        OutError = StdUtf8ToFString(Err);
        return false;
    }

    OutPlayerId = AssignedId;
    MonopolyState->bActive = true;
    SyncMonopolyToGameState();
    return true;
}

bool ACityGameMode::UnregisterMonopolyPlayer(int32 PlayerId)
{
    if (!MonopolyState || !MonopolyState->Session.UnregisterPlayer(PlayerId))
    {
        return false;
    }
    MonopolyState->DisplayNameOverrides.Remove(PlayerId);
    SyncMonopolyToGameState();
    return true;
}

bool ACityGameMode::StartMonopolyMatch(int32 RequestingPlayerId, FString& OutError)
{
    OutError.Reset();
    if (!MonopolyState)
    {
        OutError = TEXT("Monopoly oturum durumu hazir degil.");
        return false;
    }

    CityGames::FMonopolySessionLobbyConfig LobbyCfg = MonopolyState->Session.GetLobbyConfig();
    if (LobbyCfg.Setup.TurnOrderSeed == 0 || LobbyCfg.Setup.DeckShuffleSeed == 0)
    {
        if (LobbyCfg.Setup.TurnOrderSeed == 0)
        {
            LobbyCfg.Setup.TurnOrderSeed = static_cast<std::uint32_t>(FMath::RandRange(1, MAX_int32 - 1));
        }
        if (LobbyCfg.Setup.DeckShuffleSeed == 0)
        {
            LobbyCfg.Setup.DeckShuffleSeed = static_cast<std::uint32_t>(FMath::RandRange(1, MAX_int32 - 1));
        }
        std::string SeedErr;
        if (!MonopolyState->Session.ConfigureLobby(LobbyCfg, SeedErr))
        {
            OutError = StdUtf8ToFString(SeedErr);
            return false;
        }
        if (ACityGameState* GS = GetCityGameState())
        {
            GS->MonopolyLobbyConfig.TurnOrderSeed = static_cast<int32>(LobbyCfg.Setup.TurnOrderSeed);
            GS->MonopolyLobbyConfig.CardDeckSeed = static_cast<int32>(LobbyCfg.Setup.DeckShuffleSeed);
        }
    }

    std::string Err;
    if (!MonopolyState->Session.StartMatch(RequestingPlayerId, Err))
    {
        OutError = StdUtf8ToFString(Err);
        return false;
    }

    MonopolyState->PendingTradeOffer = FCityMonopolyPendingTradeOffer();
    const int64 TimestampMs = FDateTime::UtcNow().ToUnixTimestamp() * 1000LL;
    LastGeneratedMatchId = FMath::Max<int64>(LastGeneratedMatchId + 1, FMath::Max<int64>(1, TimestampMs));
    MonopolyState->CurrentMatchId = LastGeneratedMatchId;
    MonopolyState->bArchiveWrittenForMatch = false;
    MonopolyState->Analytics.Reset(MonopolyState->CurrentMatchId);
    MonopolyState->bActive = true;
    SyncMonopolyToGameState();
    return true;
}

bool ACityGameMode::StartMonopolyDemoMatch(
    ECityBoardTheme Theme,
    int32 PlayerCount,
    bool bEnableAuctions,
    ECityMatchPlayMode PlayMode,
    FString& OutError)
{
    OutError.Reset();
    if (!MonopolyState)
    {
        OutError = TEXT("Monopoly oturum durumu hazir degil.");
        return false;
    }

    const int32 ClampedCount = FMath::Clamp(PlayerCount, 2, 5);
    MonopolyState->Session = CityGames::FMonopolySession();
    MonopolyState->PendingTradeOffer = FCityMonopolyPendingTradeOffer();
    MonopolyState->DisplayNameOverrides.Empty();
    MonopolyState->bActive = true;

    FCityMonopolyLobbyConfig Config;
    Config.Theme = Theme;
    Config.PlayMode = PlayMode;
    Config.InitialBalance = 1500;
    Config.PassStartBonus = 200;
    Config.MaxRounds = 40;
    Config.bEnablePropertyAuctions = bEnableAuctions;
    Config.TurnOrderSeed = 42;
    Config.CardDeckSeed = 99;
    Config.bAllowUpcomingThemes = false;
    if (!ConfigureMonopolyLobby(Config, OutError))
    {
        return false;
    }

    const TCHAR* DemoNames[5] = { TEXT("Furkan"), TEXT("Cüneyt"), TEXT("Celil"), TEXT("Ayşe"), TEXT("Mehmet") };
    int32 HostId = -1;
    for (int32 i = 0; i < ClampedCount; ++i)
    {
        int32 OutId = -1;
        if (!RegisterMonopolyPlayer(DemoNames[i], i == 0, OutId, OutError))
        {
            return false;
        }
        if (i == 0)
        {
            HostId = OutId;
        }
    }

    return StartMonopolyMatch(HostId, OutError);
}

bool ACityGameMode::HandleMonopolyRollDice(int32 PlayerId, int32 DeterministicDie1, int32 DeterministicDie2, FString& OutError)
{
    OutError.Reset();
    if (!MonopolyState || !MonopolyState->bActive)
    {
        OutError = TEXT("Monopoly modu aktif degil.");
        return false;
    }

    const int32 D1 = (DeterministicDie1 >= 1 && DeterministicDie1 <= 6) ? DeterministicDie1 : FMath::RandRange(1, 6);
    const int32 D2 = (DeterministicDie2 >= 1 && DeterministicDie2 <= 6) ? DeterministicDie2 : FMath::RandRange(1, 6);
    std::string Err;
    if (!MonopolyState->Session.RollDice(PlayerId, D1, D2, Err))
    {
        OutError = StdUtf8ToFString(Err);
        return false;
    }

    MonopolyState->Analytics.RecordDiceRoll(PlayerId, D1, D2);
    SyncMonopolyToGameState();
    return true;
}

bool ACityGameMode::HandleMonopolyPayJailBail(int32 PlayerId, FString& OutError)
{
    OutError.Reset();
    std::string Err;
    if (!MonopolyState || !MonopolyState->bActive || !MonopolyState->Session.PayJailBail(PlayerId, Err))
    {
        OutError = Err.empty() ? TEXT("Kefalet odenemedi.") : StdUtf8ToFString(Err);
        return false;
    }
    SyncMonopolyToGameState();
    return true;
}

bool ACityGameMode::HandleMonopolyUseFreeJailCard(int32 PlayerId, FString& OutError)
{
    OutError.Reset();
    std::string Err;
    if (!MonopolyState || !MonopolyState->bActive || !MonopolyState->Session.UseFreeJailCard(PlayerId, Err))
    {
        OutError = Err.empty() ? TEXT("Cikis karti kullanilamadi.") : StdUtf8ToFString(Err);
        return false;
    }
    SyncMonopolyToGameState();
    return true;
}

bool ACityGameMode::HandleMonopolyPurchaseDecision(int32 PlayerId, bool bWantsToBuy, FString& OutError)
{
    OutError.Reset();
    std::string Err;
    if (!MonopolyState || !MonopolyState->bActive || !MonopolyState->Session.DecidePurchase(PlayerId, bWantsToBuy, Err))
    {
        OutError = Err.empty() ? TEXT("Satin alma karari uygulanamadi.") : StdUtf8ToFString(Err);
        return false;
    }
    SyncMonopolyToGameState();
    return true;
}

bool ACityGameMode::HandleMonopolyAuctionBid(int32 BidderId, int32 Amount, FString& OutError)
{
    OutError.Reset();
    std::string Err;
    if (!MonopolyState || !MonopolyState->bActive || !MonopolyState->Session.SubmitAuctionBid(BidderId, Amount, Err))
    {
        OutError = Err.empty() ? TEXT("Teklif kabul edilmedi.") : StdUtf8ToFString(Err);
        return false;
    }
    SyncMonopolyToGameState();
    return true;
}

bool ACityGameMode::HandleMonopolyAuctionPass(int32 BidderId, FString& OutError)
{
    OutError.Reset();
    std::string Err;
    if (!MonopolyState || !MonopolyState->bActive || !MonopolyState->Session.PassAuction(BidderId, Err))
    {
        OutError = Err.empty() ? TEXT("Acik artirmadan cekilinemiyor.") : StdUtf8ToFString(Err);
        return false;
    }
    SyncMonopolyToGameState();
    return true;
}

bool ACityGameMode::HandleMonopolyBuildProperty(int32 PlayerId, int32 TileIndex, FString& OutError)
{
    OutError.Reset();
    std::string Err;
    if (!MonopolyState || !MonopolyState->bActive || !MonopolyState->Session.BuildProperty(PlayerId, TileIndex, Err))
    {
        OutError = Err.empty() ? TEXT("Bina kurulamadi.") : StdUtf8ToFString(Err);
        return false;
    }
    SyncMonopolyToGameState();
    return true;
}

bool ACityGameMode::HandleMonopolyDowngradeProperty(int32 PlayerId, int32 TileIndex, FString& OutError)
{
    OutError.Reset();
    std::string Err;
    if (!MonopolyState || !MonopolyState->bActive || !MonopolyState->Session.DowngradeProperty(PlayerId, TileIndex, Err))
    {
        OutError = Err.empty() ? TEXT("Bina satilamadi.") : StdUtf8ToFString(Err);
        return false;
    }
    SyncMonopolyToGameState();
    return true;
}

bool ACityGameMode::HandleMonopolySellPropertyToBank(int32 PlayerId, int32 TileIndex, FString& OutError)
{
    OutError.Reset();
    std::string Err;
    if (!MonopolyState || !MonopolyState->bActive || !MonopolyState->Session.SellPropertyToBank(PlayerId, TileIndex, Err))
    {
        OutError = Err.empty() ? TEXT("Mulk bankaya satilamadi.") : StdUtf8ToFString(Err);
        return false;
    }
    SyncMonopolyToGameState();
    return true;
}

bool ACityGameMode::HandleMonopolyMortgageProperty(int32 PlayerId, int32 TileIndex, FString& OutError)
{
    OutError.Reset();
    std::string Err;
    if (!MonopolyState || !MonopolyState->bActive || !MonopolyState->Session.MortgageProperty(PlayerId, TileIndex, Err))
    {
        OutError = Err.empty() ? TEXT("Ipotek edilemedi.") : StdUtf8ToFString(Err);
        return false;
    }
    SyncMonopolyToGameState();
    return true;
}

bool ACityGameMode::HandleMonopolyUnmortgageProperty(int32 PlayerId, int32 TileIndex, FString& OutError)
{
    OutError.Reset();
    std::string Err;
    if (!MonopolyState || !MonopolyState->bActive || !MonopolyState->Session.UnmortgageProperty(PlayerId, TileIndex, Err))
    {
        OutError = Err.empty() ? TEXT("Ipotek kaldirilamadi.") : StdUtf8ToFString(Err);
        return false;
    }
    SyncMonopolyToGameState();
    return true;
}

bool ACityGameMode::HandleMonopolyTrade(const FCityMonopolyTradeOffer& Offer, FString& OutError)
{
    return HandleMonopolyProposeTrade(Offer.FromPlayerId, Offer, OutError);
}

bool ACityGameMode::HandleMonopolyProposeTrade(int32 ProposerId, const FCityMonopolyTradeOffer& Offer, FString& OutError)
{
    OutError.Reset();
    if (!MonopolyState || !MonopolyState->bActive)
    {
        OutError = TEXT("Monopoly modu aktif degil.");
        return false;
    }

    const CityGames::FMonopolyHudSnapshot Snap = MonopolyState->Session.BuildHudSnapshot(ProposerId);
    if (Snap.Phase != CityGames::EMonopolySessionPhase::InGame ||
        Snap.SubPhase != CityGames::EMonopolyTurnSubPhase::PostMoveManagement)
    {
        OutError = TEXT("Takas yalnizca yonetim asamasinda teklif edilebilir.");
        return false;
    }
    if (ProposerId < 0 || ProposerId != Snap.ActivePlayerId)
    {
        OutError = TEXT("Yalnizca aktif oyuncu takas teklif edebilir.");
        return false;
    }
    if (Offer.ToPlayerId < 0 || Offer.ToPlayerId == ProposerId)
    {
        OutError = TEXT("Gecersiz takas hedef oyuncusu.");
        return false;
    }
    bool bTargetValid = false;
    for (const auto& P : Snap.Players)
    {
        if (P.PlayerId == Offer.ToPlayerId && !P.bBankrupt && !P.bDisconnected)
        {
            bTargetValid = true;
            break;
        }
    }
    if (!bTargetValid)
    {
        OutError = TEXT("Hedef oyuncu takas icin uygun degil.");
        return false;
    }

    FCityMonopolyTradeOffer SafeOffer = Offer;
    SafeOffer.FromPlayerId = ProposerId;
    MonopolyState->PendingTradeOffer.bActive = true;
    MonopolyState->PendingTradeOffer.Offer = MoveTemp(SafeOffer);
    if (ACityGameState* GS = GetCityGameState())
    {
        GS->PendingMonopolyTrade = MonopolyState->PendingTradeOffer;
        FString FromLabel = FString::Printf(TEXT("Oyuncu %d"), ProposerId + 1);
        FString ToLabel = FString::Printf(TEXT("Oyuncu %d"), Offer.ToPlayerId + 1);
        for (const auto& P : Snap.Players)
        {
            const FString* Override = MonopolyState->DisplayNameOverrides.Find(P.PlayerId);
            const FString EffectiveName = Override ? *Override : StdUtf8ToFString(P.DisplayName);
            if (P.PlayerId == ProposerId && !EffectiveName.IsEmpty()) FromLabel = EffectiveName;
            if (P.PlayerId == Offer.ToPlayerId && !EffectiveName.IsEmpty()) ToLabel = EffectiveName;
        }
        GS->LastStatusBanner = FString::Printf(TEXT("%s → %s takas teklifi gönderdi (onay bekleniyor)."), *FromLabel, *ToLabel);
    }
    return true;
}

bool ACityGameMode::HandleMonopolyRespondTrade(int32 ResponderId, bool bAccept, FString& OutError)
{
    OutError.Reset();
    if (!MonopolyState || !MonopolyState->bActive || !MonopolyState->PendingTradeOffer.bActive)
    {
        OutError = TEXT("Bekleyen takas teklifi yok.");
        return false;
    }

    if (ResponderId != MonopolyState->PendingTradeOffer.Offer.ToPlayerId)
    {
        OutError = TEXT("Yalnizca teklif edilen oyuncu takasi yanitlayabilir.");
        return false;
    }

    const FCityMonopolyTradeOffer AcceptedOffer = MonopolyState->PendingTradeOffer.Offer;
    MonopolyState->PendingTradeOffer = FCityMonopolyPendingTradeOffer();
    if (ACityGameState* GS = GetCityGameState())
    {
        GS->PendingMonopolyTrade = FCityMonopolyPendingTradeOffer();
    }

    if (!bAccept)
    {
        if (ACityGameState* GS = GetCityGameState())
        {
            FString ResponderLabel = FString::Printf(TEXT("Oyuncu %d"), ResponderId + 1);
            if (const FString* Override = MonopolyState->DisplayNameOverrides.Find(ResponderId))
            {
                ResponderLabel = *Override;
            }
            else
            {
                const CityGames::FMonopolyHudSnapshot CurSnap = MonopolyState->Session.BuildHudSnapshot(ResponderId);
                for (const auto& P : CurSnap.Players)
                {
                    if (P.PlayerId == ResponderId && !P.DisplayName.empty())
                    {
                        ResponderLabel = StdUtf8ToFString(P.DisplayName);
                        break;
                    }
                }
            }
            GS->LastStatusBanner = FString::Printf(TEXT("%s takas teklifini reddetti."), *ResponderLabel);
        }
        return true;
    }

    CityGames::FTradeOffer NativeOffer;
    NativeOffer.FromPlayerId = AcceptedOffer.FromPlayerId;
    NativeOffer.ToPlayerId = AcceptedOffer.ToPlayerId;
    NativeOffer.OfferCash = AcceptedOffer.CashFromTo;
    NativeOffer.RequestCash = AcceptedOffer.CashToFrom;
    NativeOffer.OfferFreeJailCards = AcceptedOffer.FreeJailCardsFromTo;
    NativeOffer.RequestFreeJailCards = AcceptedOffer.FreeJailCardsToFrom;
    for (int32 TileIdx : AcceptedOffer.OfferedTileIndices)
    {
        NativeOffer.OfferTiles.push_back(TileIdx);
    }
    for (int32 TileIdx : AcceptedOffer.RequestedTileIndices)
    {
        NativeOffer.RequestTiles.push_back(TileIdx);
    }

    std::string Err;
    if (!MonopolyState->Session.ExecuteTrade(NativeOffer, Err))
    {
        OutError = StdUtf8ToFString(Err);
        return false;
    }
    SyncMonopolyToGameState();
    return true;
}

bool ACityGameMode::HandleMonopolyTransferCashToTeammate(int32 FromId, int32 ToId, int32 Amount, FString& OutError)
{
    OutError.Reset();
    std::string Err;
    if (!MonopolyState || !MonopolyState->bActive || !MonopolyState->Session.TransferCashToTeammate(FromId, ToId, Amount, Err))
    {
        OutError = Err.empty() ? TEXT("Takim destegi gonderilemedi.") : StdUtf8ToFString(Err);
        return false;
    }
    SyncMonopolyToGameState();
    return true;
}

bool ACityGameMode::HandleMonopolySettlePendingDebt(int32 PlayerId, FString& OutError)
{
    OutError.Reset();
    std::string Err;
    if (!MonopolyState || !MonopolyState->bActive || !MonopolyState->Session.SettlePendingDebt(PlayerId, Err))
    {
        OutError = Err.empty() ? TEXT("Borc odenemedi.") : StdUtf8ToFString(Err);
        return false;
    }
    SyncMonopolyToGameState();
    return true;
}

bool ACityGameMode::HandleMonopolyDeclareBankruptcy(int32 PlayerId, FString& OutError)
{
    OutError.Reset();
    std::string Err;
    if (!MonopolyState || !MonopolyState->bActive || !MonopolyState->Session.DeclareBankruptcy(PlayerId, Err))
    {
        OutError = Err.empty() ? TEXT("Iflas ilan edilemedi.") : StdUtf8ToFString(Err);
        return false;
    }
    MonopolyState->PendingTradeOffer = FCityMonopolyPendingTradeOffer();
    SyncMonopolyToGameState();
    return true;
}

bool ACityGameMode::HandleMonopolyEndTurn(int32 PlayerId, FString& OutError)
{
    OutError.Reset();
    std::string Err;
    if (!MonopolyState || !MonopolyState->bActive || !MonopolyState->Session.EndTurn(PlayerId, Err))
    {
        OutError = Err.empty() ? TEXT("Tur bitirilemedi.") : StdUtf8ToFString(Err);
        return false;
    }
    MonopolyState->PendingTradeOffer = FCityMonopolyPendingTradeOffer();
    SyncMonopolyToGameState();
    return true;
}

bool ACityGameMode::HandleMonopolyRematch(int32 RequestingPlayerId, bool bAutoStartMatch, FString& OutError)
{
    OutError.Reset();
    if (!MonopolyState || !MonopolyState->bActive)
    {
        OutError = TEXT("Monopoly modu aktif degil.");
        return false;
    }
    if (MonopolyState->Session.GetPhase() != CityGames::EMonopolySessionPhase::Finished)
    {
        OutError = TEXT("Yeni mac yalnizca mevcut mac tamamlandiginda baslatilabilir.");
        return false;
    }
    if (!IsPlayerAuthorizedHost(RequestingPlayerId))
    {
        OutError = TEXT("Yeni maci yalnizca kurucu (Host) baslatabilir.");
        return false;
    }

    const CityGames::FMonopolyHudSnapshot FinishedSnap = MonopolyState->Session.BuildHudSnapshot(RequestingPlayerId);
    struct FSavedRematchPlayer
    {
        int32 OldPlayerId = -1;
        FString DisplayName;
        bool bIsHost = false;
        int32 TeamId = -1;
    };
    TArray<FSavedRematchPlayer> SavedPlayers;
    for (const CityGames::FMonopolyPlayerHudView& P : FinishedSnap.Players)
    {
        if (P.bDisconnected)
        {
            continue;
        }
        FSavedRematchPlayer Entry;
        Entry.OldPlayerId = P.PlayerId;
        if (const FString* Override = MonopolyState->DisplayNameOverrides.Find(P.PlayerId))
        {
            Entry.DisplayName = *Override;
        }
        else
        {
            Entry.DisplayName = StdUtf8ToFString(P.DisplayName);
        }
        Entry.bIsHost = (P.PlayerId == RequestingPlayerId) || P.bIsHost;
        Entry.TeamId = P.TeamId;
        SavedPlayers.Add(MoveTemp(Entry));
    }

    if (SavedPlayers.Num() < 2)
    {
        OutError = TEXT("Yeni mac icin en az 2 bagli oyuncu gerekli.");
        return false;
    }

    const bool bIsTeams = (FinishedSnap.PlayMode == CityGames::EMatchPlayMode::Teams2v2);
    if (bAutoStartMatch && bIsTeams && SavedPlayers.Num() != 4)
    {
        OutError = TEXT("2v2 modunda otomatik yeni mac icin tam 4 oyuncu gerekli.");
        return false;
    }

    // Preserve pre-game lobby settings, clearing seeds so ConfigureMonopolyLobby generates fresh random seeds.
    FCityMonopolyLobbyConfig PreservedConfig;
    const CityGames::FMonopolySessionLobbyConfig PrevNativeCfg = MonopolyState->Session.GetLobbyConfig();
    PreservedConfig.Theme = FinishedSnap.Theme == CityGames::EBoardTheme::Europe
        ? ECityBoardTheme::Europe
        : (FinishedSnap.Theme == CityGames::EBoardTheme::Turkey ? ECityBoardTheme::Turkey : ECityBoardTheme::WorldTour);
    PreservedConfig.PlayMode = bIsTeams ? ECityMatchPlayMode::Teams2v2 : ECityMatchPlayMode::FreeForAll;
    PreservedConfig.InitialBalance = PrevNativeCfg.Setup.InitialBalance;
    PreservedConfig.PassStartBonus = PrevNativeCfg.Setup.StartBonus;
    PreservedConfig.MaxRounds = PrevNativeCfg.Setup.MaxRounds;
    PreservedConfig.bEnablePropertyAuctions = PrevNativeCfg.Setup.bEnablePropertyAuctions;
    PreservedConfig.TurnOrderSeed = 0;
    PreservedConfig.CardDeckSeed = 0;
    PreservedConfig.bAllowUpcomingThemes = PrevNativeCfg.bAllowUpcomingThemes;

    MonopolyState->Session = CityGames::FMonopolySession();
    MonopolyState->PendingTradeOffer = FCityMonopolyPendingTradeOffer();
    MonopolyState->DisplayNameOverrides.Empty();
    MonopolyState->CurrentMatchId = 0;
    MonopolyState->bArchiveWrittenForMatch = false;
    MonopolyState->Analytics.Reset(0);
    MonopolyState->bActive = true;

    if (ACityGameState* GS = GetCityGameState())
    {
        GS->RecentVisualEvents.Reset();
        GS->MatchEndAnalytics = FCityMatchEndAnalytics();
        GS->PendingMonopolyTrade = FCityMonopolyPendingTradeOffer();
        GS->TurnLog.Reset();
    }

    if (!ConfigureMonopolyLobby(PreservedConfig, OutError))
    {
        return false;
    }

    TMap<int32, int32> RemappedIds;
    int32 NewHostId = -1;
    for (const FSavedRematchPlayer& Entry : SavedPlayers)
    {
        int32 NewId = -1;
        if (!RegisterMonopolyPlayer(Entry.DisplayName, Entry.bIsHost, NewId, OutError))
        {
            return false;
        }
        RemappedIds.Add(Entry.OldPlayerId, NewId);
        MonopolyState->DisplayNameOverrides.Add(NewId, Entry.DisplayName);
        if (Entry.bIsHost && NewHostId < 0)
        {
            NewHostId = NewId;
        }
    }

    if (bIsTeams)
    {
        for (const FSavedRematchPlayer& Entry : SavedPlayers)
        {
            if (Entry.TeamId == 0 || Entry.TeamId == 1)
            {
                if (const int32* MappedId = RemappedIds.Find(Entry.OldPlayerId))
                {
                    FString TeamErr;
                    SetMonopolyLobbyPlayerTeam(*MappedId, Entry.TeamId, TeamErr);
                }
            }
        }
    }

    if (UWorld* World = GetWorld())
    {
        for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
        {
            ACityPlayerController* CityPC = Cast<ACityPlayerController>(It->Get());
            ACityPlayerState* CityPS = CityPC ? CityPC->GetPlayerState<ACityPlayerState>() : nullptr;
            if (CityPC && CityPS)
            {
                if (const int32* MappedId = RemappedIds.Find(CityPS->CityPlayerId))
                {
                    CityPS->CityPlayerId = *MappedId;
                    CityPS->bIsHost = (*MappedId == NewHostId);
                    CityPC->LocalCityPlayerId = *MappedId;
                }
            }
        }
    }

    if (bAutoStartMatch && NewHostId >= 0)
    {
        return StartMonopolyMatch(NewHostId, OutError);
    }

    SyncMonopolyToGameState();
    return true;
}

void ACityGameMode::WriteMatchAnalyticsArchive(const FCityMatchEndAnalytics& Analytics) const
{
    if (!Analytics.bValid || Analytics.MatchId <= 0)
    {
        return;
    }

    TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
    Root->SetNumberField(TEXT("match_id"), static_cast<double>(Analytics.MatchId));
    Root->SetNumberField(TEXT("total_tax_paid"), static_cast<double>(Analytics.TotalTaxPaid));
    Root->SetNumberField(TEXT("total_rent_transferred"), static_cast<double>(Analytics.TotalRentTransferred));
    Root->SetNumberField(TEXT("total_buildings_built"), Analytics.TotalBuildingsBuilt);
    Root->SetNumberField(TEXT("total_tiles_moved"), static_cast<double>(Analytics.TotalTilesMoved));
    Root->SetNumberField(TEXT("global_most_rolled_sum"), Analytics.GlobalMostRolledSum);
    Root->SetNumberField(TEXT("global_most_rolled_count"), Analytics.GlobalMostRolledCount);
    Root->SetNumberField(TEXT("global_least_rolled_sum"), Analytics.GlobalLeastRolledSum);
    Root->SetNumberField(TEXT("global_least_rolled_count"), Analytics.GlobalLeastRolledCount);
    Root->SetNumberField(TEXT("highest_rent_amount"), static_cast<double>(Analytics.HighestRentAmount));
    Root->SetNumberField(TEXT("highest_rent_from_player_id"), Analytics.HighestRentFromPlayerId);
    Root->SetNumberField(TEXT("highest_rent_to_player_id"), Analytics.HighestRentToPlayerId);
    Root->SetNumberField(TEXT("highest_rent_tile_index"), Analytics.HighestRentTileIndex);

    TArray<TSharedPtr<FJsonValue>> HistArr;
    for (int32 Count : Analytics.GlobalDiceHistogram)
    {
        HistArr.Add(MakeShared<FJsonValueNumber>(Count));
    }
    Root->SetArrayField(TEXT("global_dice_histogram"), HistArr);

    TArray<TSharedPtr<FJsonValue>> PlayersArr;
    for (const FCityPlayerMatchAnalytics& P : Analytics.Players)
    {
        TSharedRef<FJsonObject> PObj = MakeShared<FJsonObject>();
        PObj->SetNumberField(TEXT("player_id"), P.PlayerId);
        PObj->SetNumberField(TEXT("player_number"), P.PlayerNumber);
        PObj->SetStringField(TEXT("display_name"), P.DisplayName);
        PObj->SetNumberField(TEXT("final_rank"), P.FinalRank);
        PObj->SetNumberField(TEXT("final_balance"), P.FinalBalance);
        PObj->SetNumberField(TEXT("final_net_worth"), static_cast<double>(P.FinalNetWorth));
        PObj->SetNumberField(TEXT("owned_properties"), P.OwnedPropertiesCount);
        PObj->SetNumberField(TEXT("houses"), P.HousesCount);
        PObj->SetNumberField(TEXT("apartments"), P.ApartmentsCount);
        PObj->SetNumberField(TEXT("complexes"), P.ComplexesCount);
        PObj->SetNumberField(TEXT("skyscrapers"), P.SkyscrapersCount);
        PObj->SetNumberField(TEXT("total_spent"), static_cast<double>(P.TotalSpent));
        PObj->SetNumberField(TEXT("total_earned"), static_cast<double>(P.TotalEarned));
        PObj->SetNumberField(TEXT("total_tax_paid"), static_cast<double>(P.TotalTaxPaid));
        PObj->SetNumberField(TEXT("total_rent_paid"), static_cast<double>(P.TotalRentPaid));
        PObj->SetNumberField(TEXT("total_rent_received"), static_cast<double>(P.TotalRentReceived));
        PObj->SetNumberField(TEXT("total_tiles_moved"), static_cast<double>(P.TotalTilesMoved));
        PObj->SetNumberField(TEXT("dice_roll_count"), P.DiceRollCount);
        PObj->SetNumberField(TEXT("doubles_count"), P.DoublesCount);
        PObj->SetNumberField(TEXT("most_rolled_sum"), P.MostRolledSum);
        PObj->SetNumberField(TEXT("least_rolled_sum"), P.LeastRolledSum);
        PlayersArr.Add(MakeShared<FJsonValueObject>(PObj));
    }
    Root->SetArrayField(TEXT("players"), PlayersArr);

    TArray<TSharedPtr<FJsonValue>> PairArr;
    for (const FCityPlayerPairPayment& Pair : Analytics.PairwisePayments)
    {
        TSharedRef<FJsonObject> PairObj = MakeShared<FJsonObject>();
        PairObj->SetNumberField(TEXT("from_player_id"), Pair.FromPlayerId);
        PairObj->SetNumberField(TEXT("to_player_id"), Pair.ToPlayerId);
        PairObj->SetStringField(TEXT("from_display_name"), Pair.FromDisplayName);
        PairObj->SetStringField(TEXT("to_display_name"), Pair.ToDisplayName);
        PairObj->SetNumberField(TEXT("total_amount"), static_cast<double>(Pair.TotalAmount));
        PairObj->SetNumberField(TEXT("payment_count"), Pair.PaymentCount);
        PairArr.Add(MakeShared<FJsonValueObject>(PairObj));
    }
    Root->SetArrayField(TEXT("pairwise_payments"), PairArr);

    FString OutJson;
    const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutJson);
    if (!FJsonSerializer::Serialize(Root, Writer))
    {
        return;
    }

    const FString Dir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("CityGamesMatches"));
    IFileManager::Get().MakeDirectory(*Dir, true);
    const FString FilePath = FPaths::Combine(Dir, FString::Printf(TEXT("match_%lld.json"), static_cast<long long>(Analytics.MatchId)));
    FFileHelper::SaveStringToFile(OutJson, *FilePath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

void ACityGameMode::HandleMonopolyDisconnect(int32 PlayerId, bool bWasHost)
{
    if (!MonopolyState || !MonopolyState->bActive)
    {
        return;
    }
    MonopolyState->PendingTradeOffer = FCityMonopolyPendingTradeOffer();
    MonopolyState->Session.HandlePlayerDisconnect(PlayerId, bWasHost);
    SyncMonopolyToGameState();
}

FCityMonopolyHudSnapshot ACityGameMode::BuildMonopolyHudSnapshotForPlayer(int32 ViewingPlayerId) const
{
    if (!MonopolyState || !MonopolyState->bActive)
    {
        return FCityMonopolyHudSnapshot();
    }
    FCityMonopolyHudSnapshot Snap = ConvertMonopolySnapshot(MonopolyState->Session.BuildHudSnapshot(ViewingPlayerId), true);
    for (FCityMonopolyPlayerState& P : Snap.Players)
    {
        if (const FString* Override = MonopolyState->DisplayNameOverrides.Find(P.PlayerId))
        {
            P.DisplayName = *Override;
        }
    }
    return Snap;
}

void ACityGameMode::SyncMonopolyToGameState()
{
    ACityGameState* GS = GetCityGameState();
    if (!GS || !MonopolyState || !MonopolyState->bActive)
    {
        return;
    }

    const int32 ActiveId = MonopolyState->Session.GetActivePlayerId();
    FCityMonopolyHudSnapshot Snap = ConvertMonopolySnapshot(MonopolyState->Session.BuildHudSnapshot(ActiveId), true);
    // Issue #74 High #6: during AwaitingDebtLiquidation, evaluate bCanDowngrade for the actual debtor (BuildLocalMonopolyHudSnapshot masks non-debtors).
    if (Snap.SubPhase == ECityMonopolySubPhase::AwaitingDebtLiquidation &&
        Snap.PendingDebt.bActive &&
        Snap.PendingDebt.DebtorPlayerId >= 0 &&
        Snap.PendingDebt.DebtorPlayerId != ActiveId)
    {
        Snap = ConvertMonopolySnapshot(MonopolyState->Session.BuildHudSnapshot(Snap.PendingDebt.DebtorPlayerId), true);
    }

    // Issue #74 Medium #8: apply lobby display name overrides and populate 1..5 numbers + stable color profiles.
    std::vector<int> RosterIds;
    RosterIds.reserve(static_cast<std::size_t>(Snap.Players.Num()));
    for (FCityMonopolyPlayerState& P : Snap.Players)
    {
        if (const FString* Override = MonopolyState->DisplayNameOverrides.Find(P.PlayerId))
        {
            P.DisplayName = *Override;
        }
        P.PlayerNumber = (P.PlayerId >= 0) ? (P.PlayerId + 1) : 0;
        if (P.PlayerId >= 0)
        {
            RosterIds.push_back(P.PlayerId);
        }
    }

    TMap<int32, int32> ProfileByPlayerId;
    if (const auto ProfileOwners = CityGames::AssignPawnProfiles(RosterIds); ProfileOwners.has_value())
    {
        for (int32 Slot = 0; Slot < CityGames::MaxPawnPlayers; ++Slot)
        {
            const int32 OwnerId = (*ProfileOwners)[static_cast<std::size_t>(Slot)];
            if (OwnerId >= 0)
            {
                ProfileByPlayerId.Add(OwnerId, Slot);
            }
        }
    }
    for (FCityMonopolyTileState& T : Snap.Tiles)
    {
        T.OwnerPlayerNumber = (T.OwnerPlayerId >= 0) ? (T.OwnerPlayerId + 1) : 0;
        if (const int32* FoundProfile = ProfileByPlayerId.Find(T.OwnerPlayerId))
        {
            T.OwnerProfileIndex = *FoundProfile;
        }
        else
        {
            T.OwnerProfileIndex = -1;
        }
    }

    if (Snap.Phase != ECityMatchPhase::InGame || Snap.SubPhase != ECityMonopolySubPhase::PostMoveManagement)
    {
        MonopolyState->PendingTradeOffer = FCityMonopolyPendingTradeOffer();
    }
    GS->PendingMonopolyTrade = MonopolyState->PendingTradeOffer;

    GS->bMonopolyModeActive = true;
    GS->MonopolySnapshot = Snap;
    GS->OnRep_MonopolySnapshot();
    GS->MatchPhase = Snap.Phase;
    GS->ActivePlayerId = Snap.ActivePlayerId;
    GS->CompletedTurns = Snap.CompletedTurns;
    GS->MaxTurns = Snap.MaxRounds;
    GS->LastDie1 = Snap.LastDie1;
    GS->LastDie2 = Snap.LastDie2;
    GS->WinnerPlayerId = Snap.WinnerPlayerId;
    GS->LastStatusBanner = Snap.LastBanner;
    GS->EndReason = Snap.EndReason;

    GS->TileOwners.Init(-1, 40);
    for (const FCityMonopolyTileState& T : Snap.Tiles)
    {
        if (GS->TileOwners.IsValidIndex(T.TileIndex))
        {
            GS->TileOwners[T.TileIndex] = T.OwnerPlayerId;
        }
    }

    GS->PlayerSummaries.Reset(Snap.Players.Num());
    for (const FCityMonopolyPlayerState& P : Snap.Players)
    {
        FCityPlayerSummary Summary;
        Summary.PlayerId = P.PlayerId;
        Summary.PlayerNumber = (P.PlayerId >= 0) ? (P.PlayerId + 1) : 0;
        Summary.DisplayName = P.DisplayName;
        Summary.TileIndex = P.TileIndex;
        Summary.Balance = P.Balance;
        Summary.OwnedPropertyCount = P.OwnedPropertyCount;
        Summary.PropertyValue = static_cast<int32>(FMath::Clamp<int64>(P.NetWorth - static_cast<int64>(P.Balance), 0, MAX_int32));
        Summary.NetWorth = P.NetWorth;
        Summary.bIsHost = P.bIsHost;
        Summary.bBankrupt = P.bBankrupt;
        Summary.bDisconnected = P.bDisconnected;
        Summary.bIsActiveTurn = P.bIsActiveTurn;
        GS->PlayerSummaries.Add(MoveTemp(Summary));
    }

    // Issue #74 Medium #7: keep ACityPlayerState replicated fields in sync with Monopoly snapshot.
    for (APlayerState* BasePS : GS->PlayerArray)
    {
        ACityPlayerState* CityPS = Cast<ACityPlayerState>(BasePS);
        if (!CityPS)
        {
            continue;
        }
        for (const FCityPlayerSummary& Summary : GS->PlayerSummaries)
        {
            if (Summary.PlayerId == CityPS->CityPlayerId)
            {
                CityPS->TileIndex = Summary.TileIndex;
                CityPS->Balance = Summary.Balance;
                CityPS->OwnedPropertyCount = Summary.OwnedPropertyCount;
                CityPS->PropertyValue = Summary.PropertyValue;
                CityPS->NetWorth64 = Summary.NetWorth;
                CityPS->bIsHost = Summary.bIsHost;
                CityPS->bBankrupt = Summary.bBankrupt;
                CityPS->bDisconnected = Summary.bDisconnected;
                break;
            }
        }
    }

    GS->PendingOffer = FCityPendingOffer{};
    if (Snap.SubPhase == ECityMonopolySubPhase::AwaitingBuyDecision && Snap.PendingBuyTileIndex >= 0)
    {
        GS->PendingOffer.bVisible = true;
        GS->PendingOffer.TileIndex = Snap.PendingBuyTileIndex;
        GS->PendingOffer.PurchasePrice = Snap.PendingBuyPrice;
        for (const FCityMonopolyTileState& T : Snap.Tiles)
        {
            if (T.TileIndex == Snap.PendingBuyTileIndex)
            {
                GS->PendingOffer.TileName = T.Name;
                GS->PendingOffer.RentAmount = T.CurrentRent;
                break;
            }
        }
    }

    const std::vector<CityGames::FMonopolyVisualEvent> NativeEvents = MonopolyState->Session.ConsumeVisualEvents();
    if (!NativeEvents.empty())
    {
        TArray<FCityMonopolyVisualEvent> UeEvents;
        UeEvents.Reserve(static_cast<int32>(NativeEvents.size()));
        for (const CityGames::FMonopolyVisualEvent& Ev : NativeEvents)
        {
            MonopolyState->Analytics.ConsumeVisualEvent(Ev);
            FCityMonopolyVisualEvent Converted = ConvertVisualEvent(Ev);
            GS->RecentVisualEvents.Add(Converted);
            UeEvents.Add(MoveTemp(Converted));
        }

        constexpr int32 MaxRecentEvents = 64;
        if (GS->RecentVisualEvents.Num() > MaxRecentEvents)
        {
            GS->RecentVisualEvents.RemoveAt(0, GS->RecentVisualEvents.Num() - MaxRecentEvents);
        }

        GS->MulticastMonopolyVisualEvents(Snap.Theme, UeEvents);
    }

    if (MonopolyState->CurrentMatchId > 0 && (Snap.Phase == ECityMatchPhase::InGame || Snap.Phase == ECityMatchPhase::Finished))
    {
        CityGames::FMonopolyHudSnapshot NativeSnapForAnalytics = MonopolyState->Session.BuildHudSnapshot(ActiveId);
        for (CityGames::FMonopolyPlayerHudView& P : NativeSnapForAnalytics.Players)
        {
            if (const FString* Override = MonopolyState->DisplayNameOverrides.Find(P.PlayerId))
            {
                P.DisplayName = FStringToStdUtf8(*Override);
            }
        }
        const CityGames::FMatchAnalyticsReport NativeReport = MonopolyState->Analytics.BuildReport(NativeSnapForAnalytics);
        FCityMatchEndAnalytics UeAnalytics;
        UeAnalytics.bValid = NativeReport.bValid;
        UeAnalytics.MatchId = static_cast<int64>(NativeReport.MatchId);
        UeAnalytics.TotalTaxPaid = static_cast<int64>(NativeReport.TotalTaxPaid);
        UeAnalytics.TotalRentTransferred = static_cast<int64>(NativeReport.TotalRentTransferred);
        UeAnalytics.TotalBuildingsBuilt = NativeReport.TotalBuildingsBuilt;
        UeAnalytics.TotalTilesMoved = static_cast<int64>(NativeReport.TotalTilesMoved);
        UeAnalytics.GlobalMostRolledSum = NativeReport.GlobalMostRolledSum;
        UeAnalytics.GlobalMostRolledCount = NativeReport.GlobalMostRolledCount;
        UeAnalytics.GlobalLeastRolledSum = NativeReport.GlobalLeastRolledSum;
        UeAnalytics.GlobalLeastRolledCount = NativeReport.GlobalLeastRolledCount;
        UeAnalytics.GlobalDiceHistogram.Init(0, 13);
        for (int32 SumIdx = 0; SumIdx < 13; ++SumIdx)
        {
            UeAnalytics.GlobalDiceHistogram[SumIdx] = NativeReport.GlobalDiceSumHistogram[static_cast<std::size_t>(SumIdx)];
        }
        UeAnalytics.HighestRentFromPlayerId = NativeReport.HighestRentFromPlayerId;
        UeAnalytics.HighestRentToPlayerId = NativeReport.HighestRentToPlayerId;
        UeAnalytics.HighestRentAmount = static_cast<int64>(NativeReport.HighestRentAmount);
        UeAnalytics.HighestRentTileIndex = NativeReport.HighestRentTileIndex;

        UeAnalytics.Players.Reserve(static_cast<int32>(NativeReport.Players.size()));
        for (const CityGames::FAnalyticsPlayerRecord& P : NativeReport.Players)
        {
            FCityPlayerMatchAnalytics UeP;
            UeP.PlayerId = P.PlayerId;
            UeP.PlayerNumber = P.PlayerNumber;
            UeP.DisplayName = StdUtf8ToFString(P.DisplayName);
            UeP.FinalBalance = P.FinalBalance;
            UeP.FinalNetWorth = static_cast<int64>(P.FinalNetWorth);
            UeP.FinalRank = P.FinalRank;
            UeP.OwnedPropertiesCount = P.OwnedPropertiesCount;
            UeP.HousesCount = P.HousesCount;
            UeP.ApartmentsCount = P.ApartmentsCount;
            UeP.ComplexesCount = P.ComplexesCount;
            UeP.SkyscrapersCount = P.SkyscrapersCount;
            UeP.TotalSpent = static_cast<int64>(P.TotalSpent);
            UeP.TotalEarned = static_cast<int64>(P.TotalEarned);
            UeP.TotalTaxPaid = static_cast<int64>(P.TotalTaxPaid);
            UeP.TotalRentPaid = static_cast<int64>(P.TotalRentPaid);
            UeP.TotalRentReceived = static_cast<int64>(P.TotalRentReceived);
            UeP.TotalTilesMoved = static_cast<int64>(P.TotalTilesMoved);
            UeP.DiceRollCount = P.DiceRollCount;
            UeP.DoublesCount = P.DoublesCount;
            UeP.MostRolledSum = P.MostRolledSum;
            UeP.MostRolledCount = P.MostRolledCount;
            UeP.LeastRolledSum = P.LeastRolledSum;
            UeP.LeastRolledCount = P.LeastRolledCount;
            UeP.DiceSumHistogram.Init(0, 13);
            for (int32 SumIdx = 0; SumIdx < 13; ++SumIdx)
            {
                UeP.DiceSumHistogram[SumIdx] = P.DiceSumHistogram[static_cast<std::size_t>(SumIdx)];
            }
            UeAnalytics.Players.Add(MoveTemp(UeP));
        }

        UeAnalytics.PairwisePayments.Reserve(static_cast<int32>(NativeReport.PairwisePayments.size()));
        for (const CityGames::FAnalyticsPairPayment& Pair : NativeReport.PairwisePayments)
        {
            FCityPlayerPairPayment UePair;
            UePair.FromPlayerId = Pair.FromPlayerId;
            UePair.ToPlayerId = Pair.ToPlayerId;
            UePair.FromDisplayName = StdUtf8ToFString(Pair.FromDisplayName);
            UePair.ToDisplayName = StdUtf8ToFString(Pair.ToDisplayName);
            UePair.TotalAmount = static_cast<int64>(Pair.TotalAmount);
            UePair.PaymentCount = Pair.PaymentCount;
            UeAnalytics.PairwisePayments.Add(MoveTemp(UePair));
        }

        GS->MatchEndAnalytics = MoveTemp(UeAnalytics);
        if (Snap.Phase == ECityMatchPhase::Finished && !MonopolyState->bArchiveWrittenForMatch && bWriteMatchAnalyticsArchive)
        {
            WriteMatchAnalyticsArchive(GS->MatchEndAnalytics);
            MonopolyState->bArchiveWrittenForMatch = true;
        }
    }
}
