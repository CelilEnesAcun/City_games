#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "CityPlayerController.generated.h"

class ACityGameState;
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

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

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

    UFUNCTION(BlueprintPure, Category = "CityGames|LAN")
    FString GetLastLanError() const { return LastLanError; }

    UFUNCTION(BlueprintPure, Category = "CityGames|LAN")
    bool IsInConnectionError() const { return bInConnectionError; }

    UFUNCTION(BlueprintPure, Category = "CityGames|UI")
    bool CanLocalPlayerRoll(const ACityGameState* State) const;

    UFUNCTION(BlueprintPure, Category = "CityGames|UI")
    bool CanLocalPlayerBuy(const ACityGameState* State) const;

    UFUNCTION(Server, Reliable)
    void ServerRequestRollDice();

    UFUNCTION(Server, Reliable)
    void ServerRequestPurchaseDecision(bool bWantsToBuy);

    UFUNCTION(Server, Reliable)
    void ServerNotifyDisconnect();

    UFUNCTION(Client, Reliable)
    void ClientNotifyJoinRejected(const FString& Reason);

private:
    int32 ResolveEffectivePlayerId() const;

    TUniquePtr<FCityLanClientState> LanClientState;
};
