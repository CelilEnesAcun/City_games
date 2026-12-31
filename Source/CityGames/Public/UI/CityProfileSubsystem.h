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
 * Local persistent profile adapter for Issue #57.
 * Ready to swap backing store with Cüneyt's Issue #54 SQLite auth service.
 * Passwords are NEVER stored in plaintext, logged, or replicated.
 */
UCLASS()
class CITYGAMES_API UCityProfileSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    UFUNCTION(BlueprintCallable, Category = "CityGames|Profile")
    bool RegisterAccount(const FString& Username, const FString& DisplayName, const FString& Password, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Profile")
    bool LoginAccount(const FString& Username, const FString& Password, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Profile")
    bool UpdateDisplayName(const FString& NewDisplayName, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Profile")
    void SignOut();

    UFUNCTION(BlueprintPure, Category = "CityGames|Profile")
    bool IsSignedIn() const { return bSignedIn; }

    UFUNCTION(BlueprintPure, Category = "CityGames|Profile")
    FString GetSignedInUsername() const { return SignedInUsername; }

    UFUNCTION(BlueprintPure, Category = "CityGames|Profile")
    FString GetSignedInDisplayName() const { return SignedInDisplayName; }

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

    static FString SanitizeDisplayName(const FString& RawName);

private:
    struct FStoredAccount
    {
        FString AccountId;
        FString UsernameLower;
        FString DisplayName;
        FString SaltHex;
        FString PasswordHashHex;
    };

    bool SaveAccountsToDisk() const;
    static FString ComputeSaltedHashHex(const FString& SaltHex, const FString& Password);
    static FString NormalizeUsername(const FString& RawUsername);

    TArray<FStoredAccount> Accounts;
    FString OverrideStoreFilePath;
    bool bSignedIn = false;
    FString SignedInUsername;
    FString SignedInDisplayName;
    FString LastJoinIp = TEXT("127.0.0.1");
    int32 LastJoinPort = 7777;
    ECityMenuScreen CurrentScreen = ECityMenuScreen::Auth;
};
