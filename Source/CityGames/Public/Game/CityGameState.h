#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "CityGamesTypes.h"
#include "CityGameState.generated.h"

UCLASS()
class CITYGAMES_API ACityGameState : public AGameStateBase
{
    GENERATED_BODY()

public:
    ACityGameState();

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|State")
    ECityMatchPhase MatchPhase = ECityMatchPhase::MainMenu;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|State")
    int32 ActivePlayerId = -1;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|State")
    int32 CompletedTurns = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|State")
    int32 MaxTurns = 40;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|State")
    int32 LastDie1 = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|State")
    int32 LastDie2 = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|State")
    int32 WinnerPlayerId = -1;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|State")
    ECityEndReason EndReason = ECityEndReason::Ongoing;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|State")
    TArray<int32> TileOwners;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|State")
    TArray<FCityPlayerSummary> PlayerSummaries;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|State")
    FCityPendingOffer PendingOffer;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|State")
    FString LastStatusBanner;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|State")
    TArray<FCityTurnLogEntry> TurnLog;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|Monopoly")
    bool bMonopolyModeActive = false;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|Monopoly")
    FCityMonopolyLobbyConfig MonopolyLobbyConfig;

    UPROPERTY(ReplicatedUsing = OnRep_MonopolySnapshot, BlueprintReadOnly, Category = "CityGames|Monopoly")
    FCityMonopolyHudSnapshot MonopolySnapshot;

    UFUNCTION()
    void OnRep_MonopolySnapshot();

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|Monopoly")
    TArray<FCityMonopolyVisualEvent> RecentVisualEvents;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|Monopoly")
    FCityMonopolyPendingTradeOffer PendingMonopolyTrade;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|Monopoly")
    FCityMatchEndAnalytics MatchEndAnalytics;

    UFUNCTION(NetMulticast, Reliable)
    void MulticastMonopolyVisualEvents(ECityBoardTheme Theme, const TArray<FCityMonopolyVisualEvent>& Events);

    UFUNCTION(BlueprintPure, Category = "CityGames|Monopoly")
    FCityMonopolyHudSnapshot BuildLocalMonopolyHudSnapshot(int32 ViewingPlayerId) const;

    UFUNCTION(BlueprintPure, Category = "CityGames|State")
    FString ExportTurnLogReport() const;

    UFUNCTION(BlueprintCallable, Category = "CityGames|State")
    bool SaveTurnLogReportToFile(const FString& FilePath) const;

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
