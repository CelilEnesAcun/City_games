#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "CityProfileSubsystem.generated.h"

UENUM(BlueprintType)
enum class ECityMenuScreen : uint8
{
    Auth     UMETA(DisplayName = "Auth"),
    MainMenu UMETA(DisplayName = "MainMenu"),
    JoinLan  UMETA(DisplayName = "JoinLan"),
    Lobby    UMETA(DisplayName = "Lobby"),
    Hidden   UMETA(DisplayName = "Hidden")
};

/**
 * Passwordless local persistent profile adapter aligned with PR #59 (Shared/CityProfileStore.h).
 * Zero passwords or session tokens are stored, logged, or replicated.
 * Ready to swap backing store directly with SQLite (FCityProfileStore) on host.
 */
UCLASS()
class CITYGAMES_API UCityProfileSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    UFUNCTION(BlueprintCallable, Category = "CityGames|Profile")
    bool RegisterProfile(const FString& ProfileHandle, const FString& DisplayName, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Profile")
    bool LoginProfile(const FString& ProfileHandle, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Profile")
    bool UpdateDisplayName(const FString& NewDisplayName, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Profile")
    bool UpdateProfileHandle(const FString& NewProfileHandle, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Profile")
    bool UpdatePreferredMatchPlayerId(int32 NewSeatId, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Profile")
    void SignOut();

    UFUNCTION(BlueprintPure, Category = "CityGames|Profile")
    bool IsSignedIn() const { return bSignedIn; }

    UFUNCTION(BlueprintPure, Category = "CityGames|Profile")
    FString GetSignedInProfileHandle() const { return SignedInProfileHandle; }

    UFUNCTION(BlueprintPure, Category = "CityGames|Profile")
    FString GetSignedInDisplayName() const { return SignedInDisplayName; }

    UFUNCTION(BlueprintPure, Category = "CityGames|Profile")
    int32 GetPreferredMatchPlayerId() const { return SignedInPreferredSeatId; }

    UFUNCTION(BlueprintPure, Category = "CityGames|Profile")
    FString GetLastJoinIp() const { return LastJoinIp; }

    UFUNCTION(BlueprintPure, Category = "CityGames|Profile")
    int32 GetLastJoinPort() const { return LastJoinPort; }

    UFUNCTION(BlueprintCallable, Category = "CityGames|Profile")
    void SetLastJoinTarget(const FString& Ip, int32 Port);

    UFUNCTION(BlueprintPure, Category = "CityGames|Menu")
    ECityMenuScreen GetCurrentMenuScreen() const { return CurrentScreen; }

    UFUNCTION(BlueprintCallable, Category = "CityGames|Menu")
    void SetCurrentMenuScreen(ECityMenuScreen NewScreen) { CurrentScreen = NewScreen; }

    UFUNCTION(BlueprintPure, Category = "CityGames|Profile")
    FString GetStoreFilePath() const;

    void SetStoreFilePathForTest(const FString& CustomPath);
    bool ReloadAccountsFromDisk();

    static bool ValidateProfileHandle(const FString& RawHandle, FString& OutCleanHandle);
    static FString SanitizeDisplayName(const FString& RawName);

private:
    struct FStoredAccount
    {
        FString AccountId;
        FString ProfileHandle;
        FString ProfileHandleLower;
        FString DisplayName;
        int32 PreferredMatchPlayerId = -1; // -1 = auto-assign, or 0..4
    };

    bool SaveAccountsToDisk() const;
    static FString NormalizeHandle(const FString& RawHandle);

    TArray<FStoredAccount> Accounts;
    FString OverrideStoreFilePath;
    bool bSignedIn = false;
    FString SignedInProfileHandle;
    FString SignedInProfileHandleLower;
    FString SignedInDisplayName;
    int32 SignedInPreferredSeatId = -1;
    FString LastJoinIp = TEXT("127.0.0.1");
    int32 LastJoinPort = 7777;
    ECityMenuScreen CurrentScreen = ECityMenuScreen::Auth;
};
