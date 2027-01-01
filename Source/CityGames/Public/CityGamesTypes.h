#pragma once

#include "CoreMinimal.h"
#include "CityGamesTypes.generated.h"

UENUM(BlueprintType)
enum class ECityMatchPhase : uint8
{
    MainMenu,
    Lobby,
    InGame,
    Finished
};

UENUM(BlueprintType)
enum class ECityEndReason : uint8
{
    Ongoing,
    LastPlayerStanding,
    MaxRoundsReached,
    HostDisconnected
};

USTRUCT(BlueprintType)
struct FCityPlayerSummary
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    int32 PlayerId = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    int32 PlayerNumber = 0; // 1..5 user-facing number

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    FString DisplayName;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    int32 TileIndex = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    int32 Balance = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    int32 OwnedPropertyCount = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    int32 PropertyValue = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    int64 NetWorth = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    bool bIsHost = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    bool bBankrupt = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    bool bDisconnected = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    bool bIsActiveTurn = false;
};

USTRUCT(BlueprintType)
struct FCityPendingOffer
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    bool bVisible = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    int32 TileIndex = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    FString TileName;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    int32 PurchasePrice = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    int32 RentAmount = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    int32 OwnerPlayerId = -1;
};

USTRUCT(BlueprintType)
struct FCityTurnPlayerSnapshot
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    int32 PlayerId = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    int32 TileIndex = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    int32 Balance = 0;
};

USTRUCT(BlueprintType)
struct FCityTurnLogEntry
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    int32 TurnNumber = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    int32 ActivePlayerId = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    int32 Die1 = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    int32 Die2 = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    int32 NewTileIndex = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    FString ActionSummary;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    TArray<FCityTurnPlayerSnapshot> Players;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames")
    TArray<int32> TileOwners;
};

UENUM(BlueprintType)
enum class ECityBoardTheme : uint8
{
    WorldTour,
    Europe,
    Turkey
};

UENUM(BlueprintType)
enum class ECityMatchPlayMode : uint8
{
    FreeForAll,
    Teams2v2
};

UENUM(BlueprintType)
enum class ECityMonopolySubPhase : uint8
{
    None,
    WaitingForRoll,
    AwaitingBuyDecision,
    AwaitingAuctionBids,
    AwaitingDebtLiquidation,
    PostMoveManagement
};

UENUM(BlueprintType)
enum class ECityBuildingTier : uint8
{
    Land,
    House,
    Apartment,
    Complex,
    Skyscraper
};

UENUM(BlueprintType)
enum class ECityMonopolyVisualEventKind : uint8
{
    MatchStarted,
    PawnMoved,
    PassedStart,
    PropertyPurchased,
    RentPaid,
    TaxPaid,
    CardDrawn,
    BuildingConstructed,
    BuildingDestroyed,
    PropertyMortgaged,
    PropertyUnmortgaged,
    PropertySoldToBank,
    AuctionStarted,
    AuctionBidPlaced,
    AuctionResolved,
    TradeExecuted,
    TeamCashTransferred,
    PlayerJailed,
    PlayerReleasedFromJail,
    PlayerBankrupted,
    PlayerDisconnected,
    MatchFinished
};

USTRUCT(BlueprintType)
struct FCityMonopolyLobbyConfig
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    ECityBoardTheme Theme = ECityBoardTheme::WorldTour;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    ECityMatchPlayMode PlayMode = ECityMatchPlayMode::FreeForAll;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 InitialBalance = 1500;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 PassStartBonus = 200;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 MaxRounds = 40;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bEnablePropertyAuctions = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 TurnOrderSeed = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 CardDeckSeed = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bAllowUpcomingThemes = false;
};

USTRUCT(BlueprintType)
struct FCityMonopolyLocalActions
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bCanStartMatch = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bCanRoll = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bCanPayJailBail = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bCanUseFreeJailCard = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bCanBuyPendingTile = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bCanPassPendingTile = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bCanBidAuction = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bCanPassAuction = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bCanManageAssets = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bCanLiquidateAssets = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bCanTransferCashToTeammate = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bCanEndTurn = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bMustResolveDebt = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bCanDeclareBankruptcy = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bCanRequestRematch = false;
};

USTRUCT(BlueprintType)
struct FCityMonopolyTileState
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 TileIndex = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    FString Name;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 GroupId = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 PurchasePrice = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 BaseRent = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 CurrentRent = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 OwnerPlayerId = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 OwnerPlayerNumber = 0; // 0 = unowned, 1..5 = owner

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 OwnerProfileIndex = -1; // 0..4 stable color/pawn slot

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    ECityBuildingTier Tier = ECityBuildingTier::Land;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bMortgaged = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bCanBuild = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 NextUpgradeCost = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bCanDowngrade = false;
};

USTRUCT(BlueprintType)
struct FCityMonopolyPlayerState
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 PlayerId = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 PlayerNumber = 0; // 1..5 user-facing number

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    FString DisplayName;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 TeamId = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 TileIndex = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 Balance = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 OwnedPropertyCount = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int64 NetWorth = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bIsHost = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bInJail = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 JailTurnsLeft = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 FreeJailCards = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bBankrupt = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bDisconnected = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bIsActiveTurn = false;
};

USTRUCT(BlueprintType)
struct FCityMonopolyPendingDebt
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bActive = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 DebtorPlayerId = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 CreditorPlayerId = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 AmountOwed = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    FString Reason;
};

USTRUCT(BlueprintType)
struct FCityMonopolyActiveAuction
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bActive = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 TileIndex = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 HighestBidderId = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 HighestBid = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    TArray<int32> EligibleBidderIds;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    TArray<int32> PassedBidderIds;
};

USTRUCT(BlueprintType)
struct FCityMonopolyTradeOffer
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 FromPlayerId = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 ToPlayerId = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 CashFromTo = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 CashToFrom = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    TArray<int32> OfferedTileIndices;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    TArray<int32> RequestedTileIndices;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 FreeJailCardsFromTo = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 FreeJailCardsToFrom = 0;
};

USTRUCT(BlueprintType)
struct FCityMonopolyPendingTradeOffer
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bActive = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    FCityMonopolyTradeOffer Offer;
};

USTRUCT(BlueprintType)
struct FCityMonopolyVisualEvent
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int64 Seq = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    ECityMonopolyVisualEventKind Kind = ECityMonopolyVisualEventKind::MatchStarted;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 PrimaryPlayerId = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 SecondaryPlayerId = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 TileIndex = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 Amount = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    ECityBuildingTier NewTier = ECityBuildingTier::Land;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 CardId = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    FString Message;
};

USTRUCT(BlueprintType)
struct FCityMonopolyHudSnapshot
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bActive = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    ECityMatchPhase Phase = ECityMatchPhase::Lobby;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    ECityMonopolySubPhase SubPhase = ECityMonopolySubPhase::None;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    ECityBoardTheme Theme = ECityBoardTheme::WorldTour;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    ECityMatchPlayMode PlayMode = ECityMatchPlayMode::FreeForAll;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 ActivePlayerId = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 CompletedTurns = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 RoundNumber = 1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 MaxRounds = 40;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 LastDie1 = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 LastDie2 = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 PendingBuyTileIndex = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 PendingBuyPrice = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    FCityMonopolyPendingDebt PendingDebt;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    FCityMonopolyActiveAuction ActiveAuction;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    bool bAuctionsEnabled = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 WinnerPlayerId = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    int32 WinningTeamId = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    ECityEndReason EndReason = ECityEndReason::Ongoing;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    FString LastBanner;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    TArray<FCityMonopolyPlayerState> Players;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    TArray<FCityMonopolyTileState> Tiles;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Monopoly")
    FCityMonopolyLocalActions LocalActions;
};

USTRUCT(BlueprintType)
struct FCityPlayerPairPayment
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int32 FromPlayerId = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int32 ToPlayerId = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    FString FromDisplayName;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    FString ToDisplayName;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int64 TotalAmount = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int32 PaymentCount = 0;
};

USTRUCT(BlueprintType)
struct FCityPlayerMatchAnalytics
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int32 PlayerId = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int32 PlayerNumber = 0; // 1..5 user-facing number

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    FString DisplayName;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int32 FinalBalance = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int64 FinalNetWorth = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int32 FinalRank = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int32 OwnedPropertiesCount = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int32 HousesCount = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int32 ApartmentsCount = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int32 ComplexesCount = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int32 SkyscrapersCount = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int64 TotalSpent = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int64 TotalEarned = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int64 TotalTaxPaid = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int64 TotalRentPaid = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int64 TotalRentReceived = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int64 TotalTilesMoved = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int32 DiceRollCount = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int32 DoublesCount = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int32 MostRolledSum = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int32 MostRolledCount = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int32 LeastRolledSum = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int32 LeastRolledCount = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    TArray<int32> DiceSumHistogram;
};

USTRUCT(BlueprintType)
struct FCityMatchEndAnalytics
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    bool bValid = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int64 MatchId = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int64 TotalTaxPaid = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int64 TotalRentTransferred = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int32 TotalBuildingsBuilt = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int64 TotalTilesMoved = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int32 GlobalMostRolledSum = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int32 GlobalMostRolledCount = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int32 GlobalLeastRolledSum = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int32 GlobalLeastRolledCount = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    TArray<int32> GlobalDiceHistogram;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int32 HighestRentFromPlayerId = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int32 HighestRentToPlayerId = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int64 HighestRentAmount = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    int32 HighestRentTileIndex = -1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    TArray<FCityPlayerMatchAnalytics> Players;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CityGames|Analytics")
    TArray<FCityPlayerPairPayment> PairwisePayments;
};
