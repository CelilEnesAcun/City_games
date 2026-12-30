#include "Game/CityPlayerController.h"

#include "Game/CityGameMode.h"
#include "Game/CityGameState.h"
#include "Game/CityPlayerState.h"
#include "CityEconomyHud.h"
#include "CityLanLobbyUi.h"
#include "CityTurnHud.h"

#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

#include <string>

struct FCityLanClientState
{
    CityGames::FLanSessionUiState UiState;
};

ACityPlayerController::ACityPlayerController()
    : LanClientState(MakeUnique<FCityLanClientState>())
{
}

ACityPlayerController::ACityPlayerController(FVTableHelper& Helper)
    : Super(Helper)
    , LanClientState(MakeUnique<FCityLanClientState>())
{
}

ACityPlayerController::~ACityPlayerController() = default;

bool ACityPlayerController::HostLanSession(const FString& HostName, int32 Port, FString& OutError)
{
    OutError.Reset();

    const int32 HostId = LocalCityPlayerId >= 0 ? LocalCityPlayerId : 0;
    const std::string HostNameUtf8(TCHAR_TO_UTF8(*HostName));
    LanClientState->UiState = CityGames::CreateHostLobbyUi(HostId, HostNameUtf8, Port);

    if (LanClientState->UiState.Screen == CityGames::ELanScreenState::ConnectionError)
    {
        bInConnectionError = true;
        LastLanError = UTF8_TO_TCHAR(LanClientState->UiState.ErrorMessage.c_str());
        OutError = LastLanError;
        return false;
    }

    bInConnectionError = false;
    LastLanError.Reset();
    LocalCityPlayerId = LanClientState->UiState.LocalPlayerId;
    return true;
}

bool ACityPlayerController::JoinLanSession(const FString& HostAddress, int32 Port, FString& OutError)
{
    OutError.Reset();

    const std::string AddressUtf8(TCHAR_TO_UTF8(*HostAddress));
    LanClientState->UiState = CityGames::BeginJoinLanUi(AddressUtf8, Port);

    if (LanClientState->UiState.Screen == CityGames::ELanScreenState::ConnectionError)
    {
        bInConnectionError = true;
        LastLanError = UTF8_TO_TCHAR(LanClientState->UiState.ErrorMessage.c_str());
        OutError = LastLanError;
        return false;
    }

    bInConnectionError = false;
    LastLanError.Reset();
    return true;
}

void ACityPlayerController::NotifyConnectionFailed(const FString& Reason)
{
    const std::string ReasonUtf8(TCHAR_TO_UTF8(*Reason));
    CityGames::ApplyConnectionFailure(LanClientState->UiState, ReasonUtf8);
    bInConnectionError = true;
    LastLanError = UTF8_TO_TCHAR(LanClientState->UiState.ErrorMessage.c_str());
}

bool ACityPlayerController::CanLocalPlayerRoll(const ACityGameState* State) const
{
    if (State == nullptr || State->MatchPhase != ECityMatchPhase::InGame)
    {
        return false;
    }

    const int32 EffectivePlayerId = ResolveEffectivePlayerId();
    const CityGames::FTurnHudState Hud = CityGames::BuildTurnHudState(
        EffectivePlayerId,
        State->ActivePlayerId,
        State->CompletedTurns + 1,
        State->PendingOffer.bVisible,
        State->LastDie1,
        State->LastDie2);

    return Hud.bRollButtonEnabled;
}

bool ACityPlayerController::CanLocalPlayerBuy(const ACityGameState* State) const
{
    if (State == nullptr || State->MatchPhase != ECityMatchPhase::InGame || !State->PendingOffer.bVisible)
    {
        return false;
    }

    const int32 EffectivePlayerId = ResolveEffectivePlayerId();
    int32 LocalBalance = -1;
    for (const FCityPlayerSummary& Summary : State->PlayerSummaries)
    {
        if (Summary.PlayerId == EffectivePlayerId)
        {
            LocalBalance = Summary.Balance;
            break;
        }
    }

    if (LocalBalance < 0)
    {
        return false;
    }

    const int32 TileIndex = State->PendingOffer.TileIndex;
    const bool bTileUnowned = State->TileOwners.IsValidIndex(TileIndex) && State->TileOwners[TileIndex] == -1;
    const std::string TileNameUtf8(TCHAR_TO_UTF8(*State->PendingOffer.TileName));

    const CityGames::FPropertyOfferPrompt Prompt = CityGames::BuildPurchasePrompt(
        EffectivePlayerId,
        State->ActivePlayerId,
        TileIndex,
        TileNameUtf8,
        State->PendingOffer.PurchasePrice,
        State->PendingOffer.RentAmount,
        LocalBalance,
        bTileUnowned,
        false);

    return Prompt.bBuyButtonEnabled;
}

void ACityPlayerController::ServerRequestRollDice_Implementation()
{
    UWorld* World = GetWorld();
    if (World == nullptr)
    {
        return;
    }

    if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
    {
        GM->HandleRollDiceRequest(ResolveEffectivePlayerId());
    }
}

void ACityPlayerController::ServerRequestPurchaseDecision_Implementation(bool bWantsToBuy)
{
    UWorld* World = GetWorld();
    if (World == nullptr)
    {
        return;
    }

    if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
    {
        GM->HandlePurchaseDecision(ResolveEffectivePlayerId(), bWantsToBuy);
    }
}

void ACityPlayerController::ServerNotifyDisconnect_Implementation()
{
    UWorld* World = GetWorld();
    if (World == nullptr)
    {
        return;
    }

    if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
    {
        bool bIsHost = false;
        if (const ACityPlayerState* CityPS = GetPlayerState<ACityPlayerState>())
        {
            bIsHost = CityPS->bIsHost;
        }
        GM->HandlePlayerDisconnect(ResolveEffectivePlayerId(), bIsHost);
    }
}

int32 ACityPlayerController::GetEffectiveCityPlayerId() const
{
    return ResolveEffectivePlayerId();
}

void ACityPlayerController::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ACityPlayerController, LocalCityPlayerId);
}

void ACityPlayerController::ClientNotifyJoinRejected_Implementation(const FString& Reason)
{
    UE_LOG(LogTemp, Warning, TEXT("ACityPlayerController: join rejected: %s"), *Reason);
    NotifyConnectionFailed(Reason);
}

int32 ACityPlayerController::ResolveEffectivePlayerId() const
{
    if (const ACityPlayerState* CityPS = GetPlayerState<ACityPlayerState>())
    {
        return CityPS->CityPlayerId;
    }
    return -1;
}
