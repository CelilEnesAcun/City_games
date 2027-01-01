#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "CityGamesTypes.h"
#include "CityGameMode.generated.h"

class ACityGameState;
struct FCityAuthoritativeState;
struct FCityMonopolyRuntimeState;

UCLASS()
class CITYGAMES_API ACityGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ACityGameMode();
    ACityGameMode(FVTableHelper& Helper);
    virtual ~ACityGameMode() override;

    virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
    virtual void PostLogin(APlayerController* NewPlayer) override;
    virtual void Logout(AController* Exiting) override;

    bool IsPlayerAuthorizedHost(int32 PlayerId) const;

    UFUNCTION(BlueprintCallable, Category = "CityGames|Server")
    bool RegisterLanPlayer(const FString& PlayerName, bool bAsHost, int32& OutPlayerId, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Server")
    bool SetRegisteredPlayerDisplayName(int32 PlayerId, const FString& NewDisplayName);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Server")
    bool StartMatchWithPlayers(const TArray<FString>& PlayerNames, int32 InitialBalance = 1500, int32 MaxTurns = 40);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Server")
    bool StartRegisteredLanMatch(int32 InitialBalance = 1500, int32 MaxTurns = 40, bool bShuffleTurnOrder = false);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Server")
    bool HandleRollDiceRequest(int32 RequestingPlayerId, int32 DeterministicDie1 = 0, int32 DeterministicDie2 = 0);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Server")
    bool HandlePurchaseDecision(int32 RequestingPlayerId, bool bWantsToBuy);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Server")
    bool HandlePlayerDisconnect(int32 PlayerId, bool bWasHost);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    bool EnableMonopolyLobbyMode(FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    bool SetMonopolyLobbyPlayerTeam(int32 PlayerId, int32 TeamId, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    bool ConfigureMonopolyLobby(const FCityMonopolyLobbyConfig& Config, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    bool RegisterMonopolyPlayer(const FString& DisplayName, bool bAsHost, int32& OutPlayerId, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    bool UnregisterMonopolyPlayer(int32 PlayerId);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    bool StartMonopolyMatch(int32 RequestingPlayerId, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    bool StartMonopolyDemoMatch(
        ECityBoardTheme Theme,
        int32 PlayerCount,
        bool bEnableAuctions,
        ECityMatchPlayMode PlayMode,
        FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    bool HandleMonopolyRollDice(int32 PlayerId, int32 DeterministicDie1, int32 DeterministicDie2, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    bool HandleMonopolyPayJailBail(int32 PlayerId, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    bool HandleMonopolyUseFreeJailCard(int32 PlayerId, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    bool HandleMonopolyPurchaseDecision(int32 PlayerId, bool bWantsToBuy, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    bool HandleMonopolyAuctionBid(int32 BidderId, int32 Amount, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    bool HandleMonopolyAuctionPass(int32 BidderId, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    bool HandleMonopolyBuildProperty(int32 PlayerId, int32 TileIndex, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    bool HandleMonopolyDowngradeProperty(int32 PlayerId, int32 TileIndex, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    bool HandleMonopolySellPropertyToBank(int32 PlayerId, int32 TileIndex, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    bool HandleMonopolyMortgageProperty(int32 PlayerId, int32 TileIndex, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    bool HandleMonopolyUnmortgageProperty(int32 PlayerId, int32 TileIndex, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    bool HandleMonopolyTrade(const FCityMonopolyTradeOffer& Offer, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    bool HandleMonopolyProposeTrade(int32 ProposerId, const FCityMonopolyTradeOffer& Offer, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    bool HandleMonopolyRespondTrade(int32 ResponderId, bool bAccept, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    bool HandleMonopolyTransferCashToTeammate(int32 FromId, int32 ToId, int32 Amount, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    bool HandleMonopolySettlePendingDebt(int32 PlayerId, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    bool HandleMonopolyDeclareBankruptcy(int32 PlayerId, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    bool HandleMonopolyEndTurn(int32 PlayerId, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    bool HandleMonopolyRematch(int32 RequestingPlayerId, bool bAutoStartMatch, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    void HandleMonopolyDisconnect(int32 PlayerId, bool bWasHost);

    UFUNCTION(BlueprintPure, Category = "CityGames|Monopoly")
    FCityMonopolyHudSnapshot BuildMonopolyHudSnapshotForPlayer(int32 ViewingPlayerId) const;

    UFUNCTION(BlueprintPure, Category = "CityGames|Monopoly")
    bool IsMonopolyModeActive() const;

    UFUNCTION(BlueprintPure, Category = "CityGames|Server")
    ACityGameState* GetCityGameState() const;

    UFUNCTION(BlueprintCallable, Category = "CityGames|Server")
    void SetOverrideGameState(ACityGameState* InGameState);

#if WITH_DEV_AUTOMATION_TESTS || !UE_BUILD_SHIPPING
    bool SetPlayerTileIndexForTest(int32 PlayerId, int32 TileIndex);
    void SetWriteMatchAnalyticsArchiveForTest(bool bEnabled) { bWriteMatchAnalyticsArchive = bEnabled; }
#endif

protected:
    UPROPERTY(Transient)
    TObjectPtr<ACityGameState> OverrideGameState = nullptr;

private:
    void SyncToGameState();
    void SyncMonopolyToGameState();
    void WriteMatchAnalyticsArchive(const FCityMatchEndAnalytics& Analytics) const;
    void FinalizeMatchStateFromCore();
    void AppendTurnLog(int32 ActivePlayerId, int32 Die1, int32 Die2, int32 NewTileIndex, const FString& Summary);

    bool bWriteMatchAnalyticsArchive = true;
    int64 LastGeneratedMatchId = 0;

    TUniquePtr<FCityAuthoritativeState> AuthState;
    TUniquePtr<FCityMonopolyRuntimeState> MonopolyState;
};
