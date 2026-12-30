#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "CityPlayerState.generated.h"

UCLASS()
class CITYGAMES_API ACityPlayerState : public APlayerState
{
    GENERATED_BODY()

public:
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|Player")
    int32 CityPlayerId = -1;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|Player")
    int32 TileIndex = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|Player")
    int32 Balance = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|Player")
    int32 OwnedPropertyCount = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|Player")
    int32 PropertyValue = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|Player")
    int64 NetWorth64 = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|Player")
    bool bIsHost = false;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|Player")
    bool bBankrupt = false;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "CityGames|Player")
    bool bDisconnected = false;

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
