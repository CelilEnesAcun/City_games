#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "GameFramework/PlayerController.h"
#include "CityPlayerController.generated.h"

class ABoardGenerator;
class ACityGameState;
class FCityLanDiscovery;
class SCityMenuOverlay;
class UNetDriver;
struct FCityLanClientState;

UCLASS()
class CITYGAMES_API ACityPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    ACityPlayerController();
    ACityPlayerController(FVTableHelper& Helper);
    virtual ~ACityPlayerController() override;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|Player")
    int32 LocalCityPlayerId = -1;

    UFUNCTION(BlueprintPure, Category = "CityGames|Player")
    int32 GetEffectiveCityPlayerId() const;

    virtual void BeginPlay() override;
    virtual void SetupInputComponent() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void PlayerTick(float DeltaTime) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    void HandleNetworkFailure(UWorld* InWorld, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString);
    void HandleTravelFailure(UWorld* InWorld, ETravelFailure::Type FailureType, const FString& ErrorString);
    void HandleHostNetworkFailure(const FString& Reason);

    UPROPERTY(BlueprintReadOnly, Category = "CityGames|LAN")
    FString LastLanError;

    UPROPERTY(BlueprintReadOnly, Category = "CityGames|LAN")
    bool bInConnectionError = false;

    UFUNCTION(BlueprintCallable, Category = "CityGames|LAN")
    bool HostLanSession(const FString& HostName, int32 Port, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|LAN")
    bool JoinLanSession(const FString& HostAddress, int32 Port, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|LAN")
    void NotifyConnectionFailed(const FString& Reason);

    FCityLanDiscovery& GetLanDiscovery();
    bool ConnectToLanRoom(const FString& Address, int32 Port, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|LAN")
    bool SyncLobbyRosterFromGameState(const ACityGameState* State);

    UFUNCTION(BlueprintPure, Category = "CityGames|LAN")
    bool CanLocalStartLanMatch() const;

    UFUNCTION(BlueprintPure, Category = "CityGames|LAN")
    FString GetLastLanError() const { return LastLanError; }

    UFUNCTION(BlueprintPure, Category = "CityGames|LAN")
    bool IsInConnectionError() const { return bInConnectionError; }

    UFUNCTION(BlueprintPure, Category = "CityGames|UI")
    bool CanLocalPlayerRoll(const ACityGameState* State) const;

    UFUNCTION(BlueprintPure, Category = "CityGames|UI")
    bool CanLocalPlayerBuy(const ACityGameState* State) const;

    UFUNCTION(BlueprintPure, Category = "CityGames|UI")
    bool CanLocalPlayerPass(const ACityGameState* State) const;

    UFUNCTION(BlueprintPure, Category = "CityGames|Camera")
    bool CanUseBoardCameraInput() const;

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    bool TriggerHostLanAction();

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    bool TriggerStartLanMatchAction();

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    bool TriggerRollAction();

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    bool TriggerBuyAction();

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    bool TriggerPassAction();

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    bool TriggerEndTurnAction();

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    bool TriggerReturnToLobbyAction();

    UFUNCTION(BlueprintPure, Category = "CityGames|UI")
    bool CanLocalRequestRematch() const;

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    bool TriggerRematchAction(bool bAutoStartMatch = false);

    void SyncActionGuards(const ACityGameState* State);

    UFUNCTION(Server, Reliable)
    void ServerRequestRollDice();

    UFUNCTION(Server, Reliable)
    void ServerRequestPurchaseDecision(bool bWantsToBuy);

    UFUNCTION(Server, Reliable)
    void ServerNotifyDisconnect();

    UFUNCTION(Client, Reliable)
    void ClientNotifyJoinRejected(const FString& Reason);

    UFUNCTION(Server, Reliable)
    void ServerStartLanMatch(int32 InitialBalance, int32 MaxTurns);

    UFUNCTION(Server, Reliable)
    void ServerSetPlayerDisplayName(const FString& DisplayName);

    UFUNCTION(BlueprintCallable, Category = "CityGames|LAN")
    void ClearConnectionError();

    UFUNCTION(BlueprintPure, Category = "CityGames|LAN")
    int32 GetActiveHostPort() const { return ActiveHostPort; }

    UFUNCTION(BlueprintCallable, Category = "CityGames|Menu")
    void ExitGameFromMenu();

    UFUNCTION(BlueprintCallable, Category = "CityGames|Menu")
    void ReturnToMainMenuFromEndScreen();

    UFUNCTION(BlueprintPure, Category = "CityGames|LAN")
    FString GetLocalLanIpv4Address() const;

    UFUNCTION(Server, Reliable)
    void ServerEnableMonopolyLobby();

    UFUNCTION(Server, Reliable)
    void ServerSetMonopolyLobbyTeam(int32 TeamId);

    UFUNCTION(Server, Reliable)
    void ServerConfigureMonopolyLobby(const FCityMonopolyLobbyConfig& Config);

    UFUNCTION(Server, Reliable)
    void ServerStartMonopolyMatch();

    UFUNCTION(Server, Reliable)
    void ServerMonopolyRollDice();

    UFUNCTION(Server, Reliable)
    void ServerMonopolyPayJailBail();

    UFUNCTION(Server, Reliable)
    void ServerMonopolyUseFreeJailCard();

    UFUNCTION(Server, Reliable)
    void ServerMonopolyPurchaseDecision(bool bWantsToBuy);

    UFUNCTION(Server, Reliable)
    void ServerMonopolyAuctionBid(int32 Amount);

    UFUNCTION(Server, Reliable)
    void ServerMonopolyAuctionPass();

    UFUNCTION(Server, Reliable)
    void ServerMonopolyBuildProperty(int32 TileIndex);

    UFUNCTION(Server, Reliable)
    void ServerMonopolyDowngradeProperty(int32 TileIndex);

    UFUNCTION(Server, Reliable)
    void ServerMonopolySellPropertyToBank(int32 TileIndex);

    UFUNCTION(Server, Reliable)
    void ServerMonopolyMortgageProperty(int32 TileIndex);

    UFUNCTION(Server, Reliable)
    void ServerMonopolyUnmortgageProperty(int32 TileIndex);

    UFUNCTION(Server, Reliable)
    void ServerMonopolyTrade(const FCityMonopolyTradeOffer& Offer);

    UFUNCTION(Server, Reliable)
    void ServerMonopolyProposeTrade(const FCityMonopolyTradeOffer& Offer);

    UFUNCTION(Server, Reliable)
    void ServerMonopolyRespondTrade(bool bAccept);

    UFUNCTION(Server, Reliable)
    void ServerMonopolyTransferCashToTeammate(int32 ToPlayerId, int32 Amount);

    UFUNCTION(Server, Reliable)
    void ServerMonopolySettlePendingDebt();

    UFUNCTION(Server, Reliable)
    void ServerMonopolyDeclareBankruptcy();

    UFUNCTION(Server, Reliable)
    void ServerMonopolyEndTurn();

    UFUNCTION(Server, Reliable)
    void ServerMonopolyRequestRematch(bool bAutoStartMatch);

    UFUNCTION(Exec)
    void CityMonopolyDemo(int32 PlayerCount = 4, bool bEuropeTheme = false, bool bTeams2v2 = false, bool bAuctions = true);

    UFUNCTION(Exec)
    void CityMonopolyRoll();

    UFUNCTION(Exec)
    void CityMonopolyBuy();

    UFUNCTION(Exec)
    void CityMonopolyPass();

    UFUNCTION(Exec)
    void CityMonopolyBid(int32 Amount);

    UFUNCTION(Exec)
    void CityMonopolyAuctionPass();

    UFUNCTION(Exec)
    void CityMonopolyBuild(int32 TileIndex);

    UFUNCTION(Exec)
    void CityMonopolyEndTurn();

    UFUNCTION(Exec)
    void CityStartMatch(int32 InitialBalance = 1500, int32 MaxTurns = 40);

    UFUNCTION(Exec)
    void CityStartDemoMatch(int32 PlayerCount = 5, int32 InitialBalance = 1500, int32 MaxTurns = 40);

    UFUNCTION(Exec)
    void CityRoll();

    UFUNCTION(Exec)
    void CityBuy();

    UFUNCTION(Exec)
    void CityPass();

    UFUNCTION(Exec)
    void CityExportLog(const FString& FileName = TEXT("turn_log.txt"));

    UFUNCTION(Exec)
    void CityHostLan(int32 Port = 7777);

    UFUNCTION(Exec)
    void CityJoinLan(const FString& Address, int32 Port = 7777);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Audio")
    bool ToggleAudioMute();

    UFUNCTION(BlueprintCallable, Category = "CityGames|Audio")
    void SetAudioMuted(bool bMute);

    UFUNCTION(BlueprintPure, Category = "CityGames|Audio")
    bool IsAudioMuted() const;

    UFUNCTION(BlueprintCallable, Category = "CityGames|Audio")
    void SetAudioMasterVolume(float NewVolume);

    UFUNCTION(BlueprintPure, Category = "CityGames|Audio")
    float GetAudioMasterVolume() const;

    UFUNCTION(BlueprintCallable, Category = "CityGames|Audio")
    void SetAudioSfxVolume(float NewVolume);

    UFUNCTION(BlueprintPure, Category = "CityGames|Audio")
    float GetAudioSfxVolume() const;

    UFUNCTION(BlueprintCallable, Category = "CityGames|Settings")
    void ApplyWindowDisplayMode(int32 ModeIndex);

    UFUNCTION(BlueprintPure, Category = "CityGames|Settings")
    int32 GetCurrentWindowDisplayMode() const;

    UFUNCTION(BlueprintCallable, Category = "CityGames|Settings")
    void ToggleSettingsMenu();

    UFUNCTION(BlueprintPure, Category = "CityGames|Board")
    int32 GetHoveredTileIndex() const;

    UFUNCTION(BlueprintPure, Category = "CityGames|Board")
    int32 GetSelectedTileIndex() const;

    UFUNCTION(BlueprintCallable, Category = "CityGames|Board")
    void ClearSelectedTile();

    UFUNCTION(BlueprintCallable, Category = "CityGames|Animation")
    void SetAnimationSpeedMultiplier(float NewMultiplier);

    UFUNCTION(BlueprintPure, Category = "CityGames|Animation")
    float GetAnimationSpeedMultiplier() const;

    UFUNCTION(BlueprintCallable, Category = "CityGames|Animation")
    float ToggleAnimationSpeed();

    static FString BuildHostListenTravelUrl(int32 Port, bool bMonopoly = false);
    static FString SanitizeExportLogFileName(const FString& FileName);

private:
    const ACityGameState* GetClassicGameState() const;
    void HostLanFromKeyboard();
    void StartLanMatchFromKeyboard();
    void RollFromKeyboard();
    void BuyFromKeyboard();
    void PassFromKeyboard();
    void EndTurnFromKeyboard();
    void ReturnToLobbyFromKeyboard();
    void ToggleCameraModeFromKeyboard();
    void ResetCameraFromKeyboard();
    void ZoomCameraInFromWheel();
    void ZoomCameraOutFromWheel();
    void ToggleAudioMuteFromKeyboard();
    void ToggleSettingsMenuFromKeyboard();
    void SelectHoveredTileFromMouse();
    void ToggleAnimationSpeedFromKeyboard();
    int32 ResolveEffectivePlayerId() const;
    void HandleAutomationTick(float DeltaTime);
    void AttachMenuOverlay();
    void RemoveMenuOverlay();

    TUniquePtr<FCityLanClientState> LanClientState;
    TSharedPtr<SCityMenuOverlay> MenuOverlayWidget;
    TWeakObjectPtr<ABoardGenerator> CachedBoard;
    bool bPendingMenuJoin = false;
    FDelegateHandle NetworkFailureHandle;
    FDelegateHandle TravelFailureHandle;
    bool bShowcasePawnsLocked = false;
    uint32 LastSyncedSummaryHash = 0;
    int32 LastAnimDiceTurn = -1;
    int32 LastAnimDie1 = 0;
    int32 LastAnimDie2 = 0;
    FString LastAnimBanner;
    int32 ActiveHostPort = 7777;
    bool bDisplayNameSyncedToServer = false;
    bool bLocalAudioMuted = false;
    float LocalAnimationSpeed = 1.0f;
    FString LastSyncedDisplayName;

    bool bRollRequestInFlight = false;
    int32 RollInFlightTurnNumber = -1;
    int32 RollInFlightPlayerId = -1;
    bool bPurchaseDecisionInFlight = false;
    int32 PurchaseInFlightTurnNumber = -1;
    int32 PurchaseInFlightTileIndex = -1;

    bool bCaptureActive = false;
    bool bCaptureScenePrepared = false;
    bool bCaptureRequested = false;
    float CaptureTimerSec = 0.0f;
    FString CaptureMode;
    FString CaptureOutPath;

    bool bLanAutoActive = false;
    bool bLanAutoStarted = false;
    bool bLanAutoLogWritten = false;
    float LanAutoElapsedSec = 0.0f;
    float LanAutoPostLogSec = 0.0f;
    FString LanAutoRole;
    FString LanAutoLogOutPath;
};
