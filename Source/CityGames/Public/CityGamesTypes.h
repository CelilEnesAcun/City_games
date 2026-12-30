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
