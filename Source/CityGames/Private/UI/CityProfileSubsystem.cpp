#include "UI/CityProfileSubsystem.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

void UCityProfileSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    ReloadAccountsFromDisk();
}

FString UCityProfileSubsystem::GetStoreFilePath() const
{
    if (!OverrideStoreFilePath.IsEmpty())
    {
        return OverrideStoreFilePath;
    }
    return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("CityGamesProfiles"), TEXT("profiles.json"));
}

void UCityProfileSubsystem::SetStoreFilePathForTest(const FString& CustomPath)
{
    OverrideStoreFilePath = CustomPath;
    bSignedIn = false;
    SignedInAccountId.Reset();
    SignedInDisplayName.Reset();
    CurrentScreen = ECityMenuScreen::Auth;
    ReloadAccountsFromDisk();
}

FString UCityProfileSubsystem::NormalizeDisplayName(const FString& RawName)
{
    FString Out = RawName.TrimStartAndEnd();
    for (TCHAR& Ch : Out)
    {
        switch (Ch)
        {
        case 0x00C7: Ch = 0x00E7; break; // Ç -> ç
        case 0x011E: Ch = 0x011F; break; // Ğ -> ğ
        case 0x0130: Ch = TEXT('i'); break; // İ -> i
        case TEXT('I'): Ch = 0x0131; break; // I -> ı
        case 0x00D6: Ch = 0x00F6; break; // Ö -> ö
        case 0x015E: Ch = 0x015F; break; // Ş -> ş
        case 0x00DC: Ch = 0x00FC; break; // Ü -> ü
        default:
            if (Ch >= TEXT('A') && Ch <= TEXT('Z'))
            {
                Ch = static_cast<TCHAR>(Ch + 32);
            }
            break;
        }
    }
    return Out;
}

FString UCityProfileSubsystem::SanitizeDisplayName(const FString& RawName)
{
    FString Clean;
    Clean.Reserve(RawName.Len());
    for (TCHAR Ch : RawName)
    {
        if (Ch < 0x20 || Ch == 0x7F ||
            Ch == TEXT('?') || Ch == TEXT('&') || Ch == TEXT('=') ||
            Ch == TEXT(';') || Ch == TEXT('#') || Ch == TEXT('\t') ||
            Ch == TEXT('\r') || Ch == TEXT('\n'))
        {
            continue;
        }
        Clean.AppendChar(Ch);
    }
    Clean = Clean.TrimStartAndEnd();
    if (Clean.Len() > 32)
    {
        Clean.LeftInline(32);
        Clean = Clean.TrimStartAndEnd();
    }
    return Clean;
}

bool UCityProfileSubsystem::ReloadAccountsFromDisk()
{
    Players.Reset();
    const FString Path = GetStoreFilePath();
    if (!FPaths::FileExists(Path))
    {
        return true;
    }

    FString JsonStr;
    if (!FFileHelper::LoadFileToString(JsonStr, *Path))
    {
        return false;
    }

    TSharedPtr<FJsonObject> Root;
    const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonStr);
    if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
    {
        return false;
    }

    const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
    double LoadedMaster = 1.0;
    if (Root->TryGetNumberField(TEXT("audio_master_volume"), LoadedMaster) && FMath::IsFinite(LoadedMaster))
    {
        MasterVolume = FMath::Clamp(static_cast<float>(LoadedMaster), 0.0f, 1.0f);
    }
    double LoadedSfx = 0.85;
    if (Root->TryGetNumberField(TEXT("audio_sfx_volume"), LoadedSfx) && FMath::IsFinite(LoadedSfx))
    {
        SfxVolume = FMath::Clamp(static_cast<float>(LoadedSfx), 0.0f, 1.0f);
    }
    bool LoadedMuted = false;
    if (Root->TryGetBoolField(TEXT("audio_muted"), LoadedMuted))
    {
        bAudioMuted = LoadedMuted;
    }
    if (!Root->TryGetArrayField(TEXT("local_players"), Arr) || !Arr)
    {
        // Graceful fallback for legacy v1/v2 entries.
        if (!Root->TryGetArrayField(TEXT("accounts"), Arr) || !Arr)
        {
            return true;
        }
    }

    for (const TSharedPtr<FJsonValue>& Val : *Arr)
    {
        const TSharedPtr<FJsonObject>* ObjPtr = nullptr;
        if (Val.IsValid() && Val->TryGetObject(ObjPtr) && ObjPtr && ObjPtr->IsValid())
        {
            FStoredPlayer Entry;
            (*ObjPtr)->TryGetStringField(TEXT("account_id"), Entry.AccountId);
            (*ObjPtr)->TryGetStringField(TEXT("display_name"), Entry.DisplayName);
            Entry.DisplayName = SanitizeDisplayName(Entry.DisplayName);
            if (!Entry.DisplayName.IsEmpty())
            {
                if (Entry.AccountId.IsEmpty())
                {
                    Entry.AccountId = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower);
                }
                Entry.DisplayNameLower = NormalizeDisplayName(Entry.DisplayName);
                const bool bExists = Players.ContainsByPredicate([&Entry](const FStoredPlayer& P) {
                    return P.DisplayNameLower == Entry.DisplayNameLower;
                });
                if (!bExists)
                {
                    Players.Add(MoveTemp(Entry));
                }
            }
        }
    }
    return true;
}

bool UCityProfileSubsystem::SaveAccountsToDisk() const
{
    const FString Path = GetStoreFilePath();
    const FString Dir = FPaths::GetPath(Path);
    if (!Dir.IsEmpty())
    {
        IFileManager::Get().MakeDirectory(*Dir, true);
    }

    TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
    Root->SetNumberField(TEXT("schema_version"), 3);
    Root->SetNumberField(TEXT("audio_master_volume"), static_cast<double>(FMath::Clamp(MasterVolume, 0.0f, 1.0f)));
    Root->SetNumberField(TEXT("audio_sfx_volume"), static_cast<double>(FMath::Clamp(SfxVolume, 0.0f, 1.0f)));
    Root->SetBoolField(TEXT("audio_muted"), bAudioMuted);

    TArray<TSharedPtr<FJsonValue>> Arr;
    Arr.Reserve(Players.Num());
    for (const FStoredPlayer& Entry : Players)
    {
        TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
        Obj->SetStringField(TEXT("account_id"), Entry.AccountId);
        Obj->SetStringField(TEXT("display_name"), Entry.DisplayName);
        Arr.Add(MakeShared<FJsonValueObject>(Obj));
    }
    Root->SetArrayField(TEXT("local_players"), Arr);

    FString OutJson;
    const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutJson);
    if (!FJsonSerializer::Serialize(Root, Writer))
    {
        return false;
    }
    return FFileHelper::SaveStringToFile(OutJson, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

bool UCityProfileSubsystem::EnterWithDisplayName(const FString& DisplayName, FString& OutError)
{
    OutError.Reset();
    const FString CleanDisplay = SanitizeDisplayName(DisplayName);
    if (CleanDisplay.IsEmpty())
    {
        OutError = TEXT("Oyuncu adı boş olamaz (en fazla 32 karakter).");
        return false;
    }

    const FString Lower = NormalizeDisplayName(CleanDisplay);
    for (FStoredPlayer& Existing : Players)
    {
        if (Existing.DisplayNameLower == Lower)
        {
            bSignedIn = true;
            SignedInAccountId = Existing.AccountId;
            SignedInDisplayName = Existing.DisplayName;
            CurrentScreen = ECityMenuScreen::MainMenu;
            return true;
        }
    }

    FStoredPlayer NewEntry;
    NewEntry.AccountId = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower);
    NewEntry.DisplayName = CleanDisplay;
    NewEntry.DisplayNameLower = Lower;

    Players.Add(NewEntry);
    if (!SaveAccountsToDisk())
    {
        Players.Pop();
        OutError = TEXT("Oyuncu adı diske kaydedilemedi.");
        return false;
    }

    bSignedIn = true;
    SignedInAccountId = NewEntry.AccountId;
    SignedInDisplayName = NewEntry.DisplayName;
    CurrentScreen = ECityMenuScreen::MainMenu;
    return true;
}

bool UCityProfileSubsystem::UpdateDisplayName(const FString& NewDisplayName, FString& OutError)
{
    OutError.Reset();
    if (!bSignedIn)
    {
        OutError = TEXT("Önce bir oyuncu adı girin.");
        return false;
    }
    const FString CleanDisplay = SanitizeDisplayName(NewDisplayName);
    if (CleanDisplay.IsEmpty())
    {
        OutError = TEXT("Oyuncu adı boş olamaz (en fazla 32 karakter).");
        return false;
    }

    const FString NewLower = NormalizeDisplayName(CleanDisplay);
    for (const FStoredPlayer& Other : Players)
    {
        if (Other.DisplayNameLower == NewLower && Other.AccountId != SignedInAccountId)
        {
            OutError = TEXT("Bu oyuncu adı zaten kayıtlı.");
            return false;
        }
    }

    for (FStoredPlayer& Entry : Players)
    {
        if (Entry.AccountId == SignedInAccountId)
        {
            const FString PrevName = Entry.DisplayName;
            const FString PrevLower = Entry.DisplayNameLower;
            Entry.DisplayName = CleanDisplay;
            Entry.DisplayNameLower = NewLower;
            if (!SaveAccountsToDisk())
            {
                Entry.DisplayName = PrevName;
                Entry.DisplayNameLower = PrevLower;
                OutError = TEXT("Oyuncu adı kaydedilemedi.");
                return false;
            }
            SignedInDisplayName = CleanDisplay;
            return true;
        }
    }

    OutError = TEXT("Aktif oyuncu kaydı bulunamadı.");
    return false;
}

void UCityProfileSubsystem::SignOut()
{
    bSignedIn = false;
    SignedInAccountId.Reset();
    SignedInDisplayName.Reset();
    CurrentScreen = ECityMenuScreen::Auth;
}

void UCityProfileSubsystem::SetLastJoinTarget(const FString& Ip, int32 Port)
{
    const FString Trimmed = Ip.TrimStartAndEnd();
    if (!Trimmed.IsEmpty())
    {
        LastJoinIp = Trimmed;
    }
    if (Port >= 1 && Port <= 65535)
    {
        LastJoinPort = Port;
    }
}

void UCityProfileSubsystem::OpenSettingsFromCurrentScreen()
{
    if (CurrentScreen != ECityMenuScreen::Settings)
    {
        ReturnFromSettingsScreen = CurrentScreen;
        CurrentScreen = ECityMenuScreen::Settings;
    }
}

void UCityProfileSubsystem::CloseSettingsScreen()
{
    if (CurrentScreen == ECityMenuScreen::Settings)
    {
        CurrentScreen = (ReturnFromSettingsScreen == ECityMenuScreen::Settings)
            ? ECityMenuScreen::MainMenu
            : ReturnFromSettingsScreen;
    }
}

void UCityProfileSubsystem::SetMasterVolume(float NewVolume)
{
    MasterVolume = FMath::IsFinite(NewVolume) ? FMath::Clamp(NewVolume, 0.0f, 1.0f) : 1.0f;
    SaveAccountsToDisk();
}

void UCityProfileSubsystem::SetSfxVolume(float NewVolume)
{
    SfxVolume = FMath::IsFinite(NewVolume) ? FMath::Clamp(NewVolume, 0.0f, 1.0f) : 0.85f;
    SaveAccountsToDisk();
}

void UCityProfileSubsystem::SetAudioMuted(bool bMuted)
{
    bAudioMuted = bMuted;
    SaveAccountsToDisk();
}
