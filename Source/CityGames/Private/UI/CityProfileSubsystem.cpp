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
    SignedInProfileHandle.Reset();
    SignedInProfileHandleLower.Reset();
    SignedInDisplayName.Reset();
    SignedInPreferredSeatId = -1;
    CurrentScreen = ECityMenuScreen::Auth;
    ReloadAccountsFromDisk();
}

FString UCityProfileSubsystem::NormalizeHandle(const FString& RawHandle)
{
    return RawHandle.TrimStartAndEnd().ToLower();
}

bool UCityProfileSubsystem::ValidateProfileHandle(const FString& RawHandle, FString& OutCleanHandle)
{
    OutCleanHandle = RawHandle.TrimStartAndEnd();
    if (OutCleanHandle.Len() < 3 || OutCleanHandle.Len() > 24)
    {
        return false;
    }
    for (TCHAR Ch : OutCleanHandle)
    {
        const bool bAlphaNum =
            (Ch >= TEXT('A') && Ch <= TEXT('Z')) ||
            (Ch >= TEXT('a') && Ch <= TEXT('z')) ||
            (Ch >= TEXT('0') && Ch <= TEXT('9'));
        const bool bExtra = (Ch == TEXT('_') || Ch == TEXT('-'));
        if (!bAlphaNum && !bExtra)
        {
            return false;
        }
    }
    return true;
}

FString UCityProfileSubsystem::SanitizeDisplayName(const FString& RawName)
{
    FString Clean;
    Clean.Reserve(RawName.Len());
    for (TCHAR Ch : RawName)
    {
        if (Ch < 0x20 || Ch == 0x7F ||
            Ch == TEXT('?') || Ch == TEXT('&') || Ch == TEXT('=') ||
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
    Accounts.Reset();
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
    if (!Root->TryGetArrayField(TEXT("accounts"), Arr) || !Arr)
    {
        return true;
    }

    for (const TSharedPtr<FJsonValue>& Val : *Arr)
    {
        const TSharedPtr<FJsonObject>* ObjPtr = nullptr;
        if (Val.IsValid() && Val->TryGetObject(ObjPtr) && ObjPtr && ObjPtr->IsValid())
        {
            FStoredAccount Acc;
            (*ObjPtr)->TryGetStringField(TEXT("account_id"), Acc.AccountId);
            if (!(*ObjPtr)->TryGetStringField(TEXT("profile_handle"), Acc.ProfileHandle))
            {
                // Graceful fallback for legacy JSON entries; password fields are ignored.
                (*ObjPtr)->TryGetStringField(TEXT("username"), Acc.ProfileHandle);
            }
            (*ObjPtr)->TryGetStringField(TEXT("display_name"), Acc.DisplayName);
            double SeatVal = -1.0;
            if ((*ObjPtr)->TryGetNumberField(TEXT("preferred_match_player_id"), SeatVal))
            {
                const int32 ParsedSeat = FMath::RoundToInt(SeatVal);
                Acc.PreferredMatchPlayerId = (ParsedSeat >= 0 && ParsedSeat <= 4) ? ParsedSeat : -1;
            }
            FString CleanHandle;
            if (ValidateProfileHandle(Acc.ProfileHandle, CleanHandle))
            {
                Acc.ProfileHandle = CleanHandle;
                Acc.ProfileHandleLower = NormalizeHandle(CleanHandle);
                Acc.DisplayName = SanitizeDisplayName(Acc.DisplayName);
                if (!Acc.DisplayName.IsEmpty())
                {
                    Accounts.Add(MoveTemp(Acc));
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
    Root->SetNumberField(TEXT("schema_version"), 1);

    TArray<TSharedPtr<FJsonValue>> Arr;
    Arr.Reserve(Accounts.Num());
    for (const FStoredAccount& Acc : Accounts)
    {
        TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
        Obj->SetStringField(TEXT("account_id"), Acc.AccountId);
        Obj->SetStringField(TEXT("profile_handle"), Acc.ProfileHandle);
        Obj->SetStringField(TEXT("display_name"), Acc.DisplayName);
        Obj->SetNumberField(TEXT("preferred_match_player_id"), Acc.PreferredMatchPlayerId);
        Arr.Add(MakeShared<FJsonValueObject>(Obj));
    }
    Root->SetArrayField(TEXT("accounts"), Arr);

    FString OutJson;
    const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutJson);
    if (!FJsonSerializer::Serialize(Root, Writer))
    {
        return false;
    }
    return FFileHelper::SaveStringToFile(OutJson, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

bool UCityProfileSubsystem::RegisterProfile(const FString& ProfileHandle, const FString& DisplayName, FString& OutError)
{
    OutError.Reset();
    FString CleanHandle;
    if (!ValidateProfileHandle(ProfileHandle, CleanHandle))
    {
        OutError = TEXT("Profil kimliği 3–24 karakter (harf, rakam, _, -) olmalıdır.");
        return false;
    }

    const FString CleanDisplay = SanitizeDisplayName(DisplayName);
    if (CleanDisplay.IsEmpty())
    {
        OutError = TEXT("Görünen ad boş olamaz (en fazla 32 karakter).");
        return false;
    }

    const FString HandleLower = NormalizeHandle(CleanHandle);
    for (const FStoredAccount& Existing : Accounts)
    {
        if (Existing.ProfileHandleLower == HandleLower)
        {
            OutError = TEXT("Bu profil kimliği zaten kayıtlı.");
            return false;
        }
    }

    FStoredAccount NewAcc;
    NewAcc.AccountId = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower);
    NewAcc.ProfileHandle = CleanHandle;
    NewAcc.ProfileHandleLower = HandleLower;
    NewAcc.DisplayName = CleanDisplay;
    NewAcc.PreferredMatchPlayerId = -1;

    Accounts.Add(NewAcc);
    if (!SaveAccountsToDisk())
    {
        Accounts.Pop();
        OutError = TEXT("Profil bilgisi diske kaydedilemedi.");
        return false;
    }

    bSignedIn = true;
    SignedInProfileHandle = NewAcc.ProfileHandle;
    SignedInProfileHandleLower = NewAcc.ProfileHandleLower;
    SignedInDisplayName = NewAcc.DisplayName;
    SignedInPreferredSeatId = NewAcc.PreferredMatchPlayerId;
    CurrentScreen = ECityMenuScreen::MainMenu;
    return true;
}

bool UCityProfileSubsystem::LoginProfile(const FString& ProfileHandle, FString& OutError)
{
    OutError.Reset();
    FString CleanHandle;
    if (!ValidateProfileHandle(ProfileHandle, CleanHandle))
    {
        OutError = TEXT("Geçerli bir profil kimliği girin (3–24 karakter).");
        return false;
    }

    const FString HandleLower = NormalizeHandle(CleanHandle);
    for (const FStoredAccount& Acc : Accounts)
    {
        if (Acc.ProfileHandleLower == HandleLower)
        {
            bSignedIn = true;
            SignedInProfileHandle = Acc.ProfileHandle;
            SignedInProfileHandleLower = Acc.ProfileHandleLower;
            SignedInDisplayName = Acc.DisplayName;
            SignedInPreferredSeatId = Acc.PreferredMatchPlayerId;
            CurrentScreen = ECityMenuScreen::MainMenu;
            return true;
        }
    }

    OutError = TEXT("Profil bulunamadı.");
    return false;
}

bool UCityProfileSubsystem::UpdateDisplayName(const FString& NewDisplayName, FString& OutError)
{
    OutError.Reset();
    if (!bSignedIn)
    {
        OutError = TEXT("Önce bir profile giriş yapmalısınız.");
        return false;
    }
    const FString CleanDisplay = SanitizeDisplayName(NewDisplayName);
    if (CleanDisplay.IsEmpty())
    {
        OutError = TEXT("Görünen ad boş olamaz (en fazla 32 karakter).");
        return false;
    }

    for (FStoredAccount& Acc : Accounts)
    {
        if (Acc.ProfileHandleLower == SignedInProfileHandleLower)
        {
            const FString Prev = Acc.DisplayName;
            Acc.DisplayName = CleanDisplay;
            if (!SaveAccountsToDisk())
            {
                Acc.DisplayName = Prev;
                OutError = TEXT("Görünen ad kaydedilemedi.");
                return false;
            }
            SignedInDisplayName = CleanDisplay;
            return true;
        }
    }

    OutError = TEXT("Aktif profil bulunamadı.");
    return false;
}

bool UCityProfileSubsystem::UpdateProfileHandle(const FString& NewProfileHandle, FString& OutError)
{
    OutError.Reset();
    if (!bSignedIn)
    {
        OutError = TEXT("Önce bir profile giriş yapmalısınız.");
        return false;
    }
    FString CleanHandle;
    if (!ValidateProfileHandle(NewProfileHandle, CleanHandle))
    {
        OutError = TEXT("Profil kimliği 3–24 karakter (harf, rakam, _, -) olmalıdır.");
        return false;
    }
    const FString NewLower = NormalizeHandle(CleanHandle);
    for (const FStoredAccount& Existing : Accounts)
    {
        if (Existing.ProfileHandleLower == NewLower && Existing.ProfileHandleLower != SignedInProfileHandleLower)
        {
            OutError = TEXT("Bu profil kimliği zaten kullanılıyor.");
            return false;
        }
    }

    for (FStoredAccount& Acc : Accounts)
    {
        if (Acc.ProfileHandleLower == SignedInProfileHandleLower)
        {
            const FString PrevHandle = Acc.ProfileHandle;
            const FString PrevLower = Acc.ProfileHandleLower;
            Acc.ProfileHandle = CleanHandle;
            Acc.ProfileHandleLower = NewLower;
            if (!SaveAccountsToDisk())
            {
                Acc.ProfileHandle = PrevHandle;
                Acc.ProfileHandleLower = PrevLower;
                OutError = TEXT("Profil kimliği kaydedilemedi.");
                return false;
            }
            SignedInProfileHandle = CleanHandle;
            SignedInProfileHandleLower = NewLower;
            return true;
        }
    }

    OutError = TEXT("Aktif profil bulunamadı.");
    return false;
}

bool UCityProfileSubsystem::UpdatePreferredMatchPlayerId(int32 NewSeatId, FString& OutError)
{
    OutError.Reset();
    if (!bSignedIn)
    {
        OutError = TEXT("Önce bir profile giriş yapmalısınız.");
        return false;
    }
    if (NewSeatId != -1 && (NewSeatId < 0 || NewSeatId > 4))
    {
        OutError = TEXT("Koltuk numarası -1 (otomatik) veya 0–4 olmalıdır.");
        return false;
    }

    for (FStoredAccount& Acc : Accounts)
    {
        if (Acc.ProfileHandleLower == SignedInProfileHandleLower)
        {
            const int32 PrevSeat = Acc.PreferredMatchPlayerId;
            Acc.PreferredMatchPlayerId = NewSeatId;
            if (!SaveAccountsToDisk())
            {
                Acc.PreferredMatchPlayerId = PrevSeat;
                OutError = TEXT("Koltuk tercihi kaydedilemedi.");
                return false;
            }
            SignedInPreferredSeatId = NewSeatId;
            return true;
        }
    }

    OutError = TEXT("Aktif profil bulunamadı.");
    return false;
}

void UCityProfileSubsystem::SignOut()
{
    bSignedIn = false;
    SignedInProfileHandle.Reset();
    SignedInProfileHandleLower.Reset();
    SignedInDisplayName.Reset();
    SignedInPreferredSeatId = -1;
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
