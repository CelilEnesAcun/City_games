#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "CityGamesTypes.h"
#include "CityHud.generated.h"

UCLASS()
class CITYGAMES_API ACityHud : public AHUD
{
    GENERATED_BODY()

public:
    UPROPERTY(BlueprintReadOnly, Category = "CityGames|UI")
    bool bShowEndScreen = false;

    UPROPERTY(BlueprintReadOnly, Category = "CityGames|UI")
    bool bReturnToMenuEnabled = false;

    UPROPERTY(BlueprintReadOnly, Category = "CityGames|UI")
    bool bRollButtonEnabled = false;

    UPROPERTY(BlueprintReadOnly, Category = "CityGames|UI")
    bool bPurchaseModalOpen = false;

    UPROPERTY(BlueprintReadOnly, Category = "CityGames|UI")
    bool bRentModalOpen = false;

    UPROPERTY(BlueprintReadOnly, Category = "CityGames|UI")
    ECityEndReason EndReason = ECityEndReason::Ongoing;

    UPROPERTY(BlueprintReadOnly, Category = "CityGames|UI")
    int32 WinnerPlayerId = -1;

    UPROPERTY(BlueprintReadOnly, Category = "CityGames|UI")
    FString BannerMessage;

    UPROPERTY(BlueprintReadOnly, Category = "CityGames|UI")
    FString RentModalMessage;

    UPROPERTY(BlueprintReadOnly, Category = "CityGames|UI")
    FCityPendingOffer ActiveOffer;

    UPROPERTY(BlueprintReadOnly, Category = "CityGames|UI")
    TArray<FCityPlayerSummary> SortedStandings;

    UPROPERTY(BlueprintReadOnly, Category = "CityGames|UI")
    int32 LastServerDie1 = 0;

    UPROPERTY(BlueprintReadOnly, Category = "CityGames|UI")
    int32 LastServerDie2 = 0;

    UPROPERTY(BlueprintReadOnly, Category = "CityGames|UI")
    int32 LocalPlayerId = -1;

    UPROPERTY(BlueprintReadOnly, Category = "CityGames|UI")
    int32 ActivePlayerId = -1;

    UPROPERTY(BlueprintReadOnly, Category = "CityGames|Monopoly")
    FCityMonopolyHudSnapshot ActiveMonopolySnapshot;

    UPROPERTY(BlueprintReadOnly, Category = "CityGames|Monopoly")
    FString LastCardDrawnBanner;

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    void ApplyMonopolySnapshot(const FCityMonopolyHudSnapshot& Snapshot);

    virtual void DrawHUD() override;
    virtual void NotifyHitBoxClick(FName BoxName) override;
    virtual void NotifyHitBoxBeginCursorOver(FName BoxName) override;
    virtual void NotifyHitBoxEndCursorOver(FName BoxName) override;
    void SyncFromGameState();

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    bool HandleHudButtonClick(FName BoxName);

    static TArray<FBox2D> ComputeCornerPlayerCardRects(int32 ViewportWidth, int32 ViewportHeight, int32 PlayerCount);
    static FBox2D ComputeActionPanelRect(int32 ViewportWidth, int32 ViewportHeight);

    UFUNCTION(BlueprintPure, Category = "CityGames|UI")
    bool VerifyCornerPlayerCardsLayout(int32 ViewportWidth, int32 ViewportHeight, int32 PlayerCount) const;

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    bool ComputeAndVerifyLayout(int32 ViewportWidth, int32 ViewportHeight) const;

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    bool FormatServerDice(int32 ServerDie1, int32 ServerDie2, int32& OutTotal) const;

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    TArray<int32> BuildWrapAnimationPath(int32 FromTile, int32 ToTile, double StepDurationSec = 0.18) const;

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    bool EvaluateRollButtonEnabled(int32 InLocalPlayerId, int32 InActivePlayerId, int32 TurnNumber, bool bRollInFlight) const;

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    void OpenPurchaseModal(const FCityPendingOffer& Offer);

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    void OpenRentModal(const FString& Banner);

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    void CloseRentModal();

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    void CloseAllModals();

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    void ApplyEndGameSnapshot(ECityEndReason Reason, const TArray<FCityPlayerSummary>& Players);

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    void ApplyDisconnectCleanup(int32 DisconnectedPlayerId, bool bWasHost, UPARAM(ref) TArray<FCityPlayerSummary>& InOutPlayers);

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    void TriggerReturnToMainMenu();

    UFUNCTION(BlueprintPure, Category = "CityGames|UI")
    bool IsEndScreenVisible() const { return bShowEndScreen; }

    UFUNCTION(BlueprintPure, Category = "CityGames|UI")
    bool IsReturnToMenuEnabled() const { return bReturnToMenuEnabled; }

    UFUNCTION(BlueprintPure, Category = "CityGames|UI")
    bool IsPurchaseModalOpen() const { return bPurchaseModalOpen; }

    UFUNCTION(BlueprintPure, Category = "CityGames|UI")
    bool IsRentModalOpen() const { return bRentModalOpen; }

    UFUNCTION(BlueprintPure, Category = "CityGames|UI")
    bool IsRollButtonEnabled() const { return bRollButtonEnabled; }

    UFUNCTION(BlueprintPure, Category = "CityGames|UI")
    int32 GetWinnerPlayerId() const { return WinnerPlayerId; }

    UFUNCTION(BlueprintPure, Category = "CityGames|UI")
    ECityEndReason GetEndReason() const { return EndReason; }

    UFUNCTION(BlueprintPure, Category = "CityGames|UI")
    FString GetBannerMessage() const { return BannerMessage; }

    UFUNCTION(BlueprintPure, Category = "CityGames|UI")
    FString GetRentModalMessage() const { return RentModalMessage; }

    UFUNCTION(BlueprintPure, Category = "CityGames|UI")
    TArray<FCityPlayerSummary> GetSortedStandings() const { return SortedStandings; }

    UFUNCTION(BlueprintPure, Category = "CityGames|UI")
    bool MatchesEndScreenState(const ACityHud* Other) const;

private:
    uint32 LastSyncedStateHash = 0;
    double RentModalExpireWorldTime = 0.0;
    FName HoveredHitBoxName = NAME_None;
};
