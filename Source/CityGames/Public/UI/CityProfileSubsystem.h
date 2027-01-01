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
    Settings UMETA(DisplayName = "Settings"),
    Hidden   UMETA(DisplayName = "Hidden")
};

/**
 * Simplified name-only local profile adapter aligned with PR #62 (Shared/CityProfileStore.h v3).
 * No passwords, no account handles, no manual seat selection.
 */
UCLASS()
class CITYGAMES_API UCityProfileSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    UFUNCTION(BlueprintCallable, Category = "CityGames|Profile")
    bool EnterWithDisplayName(const FString& DisplayName, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Profile")
    bool UpdateDisplayName(const FString& NewDisplayName, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Profile")
    void SignOut();

    UFUNCTION(BlueprintPure, Category = "CityGames|Profile")
    bool IsSignedIn() const { return bSignedIn; }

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

    UFUNCTION(BlueprintCallable, Category = "CityGames|Settings")
    void OpenSettingsFromCurrentScreen();

    UFUNCTION(BlueprintCallable, Category = "CityGames|Settings")
    void CloseSettingsScreen();

    UFUNCTION(BlueprintPure, Category = "CityGames|Settings")
    ECityMenuScreen GetReturnFromSettingsScreen() const { return ReturnFromSettingsScreen; }

    UFUNCTION(BlueprintPure, Category = "CityGames|Settings")
    float GetMasterVolume() const { return MasterVolume; }

    UFUNCTION(BlueprintCallable, Category = "CityGames|Settings")
    void SetMasterVolume(float NewVolume);

    UFUNCTION(BlueprintPure, Category = "CityGames|Settings")
    float GetSfxVolume() const { return SfxVolume; }

    UFUNCTION(BlueprintCallable, Category = "CityGames|Settings")
    void SetSfxVolume(float NewVolume);

    UFUNCTION(BlueprintPure, Category = "CityGames|Settings")
    bool IsAudioMuted() const { return bAudioMuted; }

    UFUNCTION(BlueprintCallable, Category = "CityGames|Settings")
    void SetAudioMuted(bool bMuted);

    UFUNCTION(BlueprintPure, Category = "CityGames|Profile")
    FString GetStoreFilePath() const;

    void SetStoreFilePathForTest(const FString& CustomPath);
    bool ReloadAccountsFromDisk();

    static FString SanitizeDisplayName(const FString& RawName);

private:
    struct FStoredPlayer
    {
        FString AccountId;
        FString DisplayName;
        FString DisplayNameLower;
    };

    bool SaveAccountsToDisk() const;
    static FString NormalizeDisplayName(const FString& RawName);

    TArray<FStoredPlayer> Players;
    FString OverrideStoreFilePath;
    bool bSignedIn = false;
    FString SignedInAccountId;
    FString SignedInDisplayName;
    FString LastJoinIp = TEXT("127.0.0.1");
    int32 LastJoinPort = 7777;
    ECityMenuScreen CurrentScreen = ECityMenuScreen::Auth;
    ECityMenuScreen ReturnFromSettingsScreen = ECityMenuScreen::MainMenu;
    float MasterVolume = 1.0f;
    float SfxVolume = 0.85f;
    bool bAudioMuted = false;
};
