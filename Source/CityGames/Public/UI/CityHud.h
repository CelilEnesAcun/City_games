#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "CityCardUiModel.h"
#include "CityGamesTypes.h"
#include "CityHud.generated.h"

class UTexture2D;
class ACityPlayerController;

UENUM(BlueprintType)
enum class ECityCardModalKind : uint8
{
    None,
    Purchase,
    Upgrade,
    SellMortgage,
    ChanceCard
};

UENUM(BlueprintType)
enum class ECityToastKind : uint8
{
    Info,
    Dice,
    Rent,
    Tax,
    StartBonus,
    Jail,
    Card
};

USTRUCT(BlueprintType)
struct FCityToastMessage
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    FString Text;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    ECityToastKind Kind = ECityToastKind::Info;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    double RemainingSec = 3.2;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    double DurationSec = 3.2;
};

USTRUCT(BlueprintType)
struct FCityPropertyTierRow
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    FString Label;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    int32 BuildCost = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    int32 Rent = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    int32 SellValue = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    bool bIsCurrent = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    bool bIsNext = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    bool bAchieved = false;
};

USTRUCT(BlueprintType)
struct FCityActiveCardModel
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    ECityCardModalKind Kind = ECityCardModalKind::None;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    int32 TileIndex = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    FString Title;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    FString Subtitle;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    FString CardBody;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    bool bIsCommunityChest = false;

    FString EffectLabel;
    FLinearColor EffectColor = FLinearColor::White;
    double OpenedAtWorldTime = -1.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    int32 PurchasePrice = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    int32 CurrentRent = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    int32 NextUpgradeCost = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    int32 NextRent = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    int32 SellValue = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    int32 MortgageValue = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    ECityBuildingTier CurrentTier = ECityBuildingTier::Land;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    bool bMortgaged = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    bool bCanBuy = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    bool bCanPass = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    bool bCanUpgrade = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    bool bCanSell = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    bool bCanMortgage = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    bool bCanUnmortgage = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|UI")
    TArray<FCityPropertyTierRow> TierRows;
};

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

    UPROPERTY(BlueprintReadOnly, Category = "CityGames|UI")
    FCityActiveCardModel ActiveCardModel;

    UPROPERTY(BlueprintReadOnly, Category = "CityGames|UI")
    TArray<FCityToastMessage> ActiveToasts;

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    void ApplyMonopolySnapshot(const FCityMonopolyHudSnapshot& Snapshot);

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    void OpenUpgradeModal(int32 TileIndex, const FString& TileName, ECityBuildingTier CurrentTier, int32 NextCost, int32 CurrentRent, int32 NextRent, int32 SellValue, bool bCanUpgrade);

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    void OpenSellMortgageModal(int32 TileIndex, const FString& TileName, ECityBuildingTier CurrentTier, int32 SellValue, int32 MortgageValue, bool bMortgaged, bool bCanSell, bool bCanMortgage, bool bCanUnmortgage = false);

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    void OpenChanceCardModal(const FString& Title, const FString& Body, bool bIsCommunityChest = false);

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    void CloseCardModal();

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    void ResetTransientHudObservers();

    UFUNCTION(BlueprintPure, Category = "CityGames|UI")
    bool IsAnyCardModalOpen() const { return bPurchaseModalOpen || bRentModalOpen || ActiveCardModel.Kind != ECityCardModalKind::None; }

    UFUNCTION(BlueprintPure, Category = "CityGames|UI")
    bool IsCursorOverHudHitBox() const { return HoveredHitBoxName != NAME_None; }

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    void PushToastNotification(const FString& Text, ECityToastKind Kind = ECityToastKind::Info, double DurationSec = 3.2);

    UFUNCTION(BlueprintCallable, Category = "CityGames|UI")
    void TickToasts(double DeltaTime);

    UFUNCTION(BlueprintPure, Category = "CityGames|UI")
    ECityCardModalKind GetActiveCardModalKind() const { return ActiveCardModel.Kind; }

    UFUNCTION(BlueprintPure, Category = "CityGames|UI")
    int32 GetToastCount() const { return ActiveToasts.Num(); }

    UFUNCTION(BlueprintPure, Category = "CityGames|UI")
    FString GetToastText(int32 Index) const;

    static TArray<FCityPropertyTierRow> BuildPropertyTierRows(int32 PurchasePrice, int32 BaseRent, ECityBuildingTier CurrentTier);
    static void ComputeEndScreenLayout(int32 ViewportWidth, int32 ViewportHeight, int32 PlayerCount, FBox2D& OutModalRect, TArray<FBox2D>& OutRowRects, FBox2D& OutReturnBtnRect);
    static FBox2D ComputeCameraToggleRect(int32 ViewportWidth, int32 ViewportHeight);
    static FBox2D ComputeCameraResetRect(int32 ViewportWidth, int32 ViewportHeight);
    static FString ResolveUiIconFilePath(const FString& FileName);
    static FString GetTierIconFileName(ECityBuildingTier Tier);
    static FString GetToastIconFileName(ECityToastKind Kind);
    UTexture2D* GetOrLoadUiIcon(const FString& FileName);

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
    TMap<FName, TFunction<void(ACityPlayerController&)>> ContextActions;
    FCityMonopolyTradeOffer TradeDraft;
    bool bTradeComposerOpen = false;
    int32 TradeTileCursor[2]{INDEX_NONE, INDEX_NONE};
    bool bOwnedAssetsOpen = false;
    int32 ManagedTileIndex = INDEX_NONE;
    int32 InspectedTileIndex = INDEX_NONE;
    bool bShowMatchAnalytics = false;
    int32 DiceHistogram[13]{};
    int64 ObservedRent = 0;
    int64 ObservedTax = 0;
    int64 ObservedTiles = 0;
    int32 ObservedBuildings = 0;
    int32 ObservedLargestRent = 0;
    int32 ObservedRentPayer = INDEX_NONE;
    int32 ObservedRentReceiver = INDEX_NONE;

    CityGames::FToastQueue SharedToastQueue;
    CityGames::FEventCardModal SharedEventCard;

    UPROPERTY(Transient)
    TMap<FString, TObjectPtr<UTexture2D>> CachedUiIcons;
    TSet<FString> FailedUiIconLoads;

    void SyncActiveToastsFromShared();

    uint32 LastSyncedStateHash = 0;
    double RentModalExpireWorldTime = 0.0;
    double LastToastTickWorldTime = -1.0;
    int32 LastObservedDieTurn = -1;
    int32 LastObservedDie1 = 0;
    int32 LastObservedDie2 = 0;
    int64 LastObservedVisualEventSeq = 0;
    ECityMatchPhase LastObservedMatchPhase = ECityMatchPhase::MainMenu;
    double LastMonopolyRpcWorldTime = -10.0;
    FString LastObservedBanner;
    FName HoveredHitBoxName = NAME_None;
};
