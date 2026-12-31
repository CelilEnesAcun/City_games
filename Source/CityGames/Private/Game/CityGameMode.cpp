#include "Game/CityGameMode.h"

#include "Game/CityGameState.h"
#include "Game/CityPlayerController.h"
#include "Game/CityPlayerState.h"
#include "GameFramework/GameSession.h"
#include "UI/CityHud.h"
#include "CityDiceMovement.h"
#include "CityEconomy.h"
#include "CityGameRules.h"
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

ACityGameMode::ACityGameMode()
    : AuthState(MakeUnique<FCityAuthoritativeState>())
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
    if (!ErrorMessage.IsEmpty() || !AuthState)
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
    if (!AuthState || PlayerId < 0)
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

    const bool bShouldBeHost = AuthState && AuthState->RegisteredPlayers.Num() == 0;
    const FString DefaultName = CityPS->GetPlayerName();
    int32 AssignedId = -1;
    FString Error;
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
            HandlePlayerDisconnect(CityPS->CityPlayerId, CityPS->bIsHost);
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

bool ACityGameMode::StartRegisteredLanMatch(int32 InitialBalance, int32 MaxTurns)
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
