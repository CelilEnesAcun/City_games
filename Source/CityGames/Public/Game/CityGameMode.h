#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "CityGameMode.generated.h"

class ACityGameState;
struct FCityAuthoritativeState;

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
    bool StartMatchWithPlayers(const TArray<FString>& PlayerNames, int32 InitialBalance = 1500, int32 MaxTurns = 40);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Server")
    bool StartRegisteredLanMatch(int32 InitialBalance = 1500, int32 MaxTurns = 40);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Server")
    bool HandleRollDiceRequest(int32 RequestingPlayerId, int32 DeterministicDie1 = 0, int32 DeterministicDie2 = 0);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Server")
    bool HandlePurchaseDecision(int32 RequestingPlayerId, bool bWantsToBuy);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Server")
    bool HandlePlayerDisconnect(int32 PlayerId, bool bWasHost);

    UFUNCTION(BlueprintPure, Category = "CityGames|Server")
    ACityGameState* GetCityGameState() const;

    UFUNCTION(BlueprintCallable, Category = "CityGames|Server")
    void SetOverrideGameState(ACityGameState* InGameState);

#if WITH_DEV_AUTOMATION_TESTS || !UE_BUILD_SHIPPING
    bool SetPlayerTileIndexForTest(int32 PlayerId, int32 TileIndex);
#endif

protected:
    UPROPERTY(Transient)
    TObjectPtr<ACityGameState> OverrideGameState = nullptr;

private:
    void SyncToGameState();
    void FinalizeMatchStateFromCore();
    void AppendTurnLog(int32 ActivePlayerId, int32 Die1, int32 Die2, int32 NewTileIndex, const FString& Summary);

    TUniquePtr<FCityAuthoritativeState> AuthState;
};
