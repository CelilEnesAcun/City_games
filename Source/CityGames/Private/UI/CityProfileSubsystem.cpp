#include "UI/CityProfileSubsystem.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "HAL/FileManager.h"
#include "Hash/Blake3.h"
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
    SignedInUsername.Reset();
    SignedInDisplayName.Reset();
    CurrentScreen = ECityMenuScreen::Auth;
    ReloadAccountsFromDisk();
}

FString UCityProfileSubsystem::NormalizeUsername(const FString& RawUsername)
{
    return RawUsername.TrimStartAndEnd().ToLower();
}

FString UCityProfileSubsystem::SanitizeDisplayName(const FString& RawName)
{
    FString Clean = RawName;
    Clean.ReplaceInline(TEXT("?"), TEXT(""));
    Clean.ReplaceInline(TEXT("&"), TEXT(""));
    Clean.ReplaceInline(TEXT("="), TEXT(""));
    Clean.ReplaceInline(TEXT("\r"), TEXT(""));
    Clean.ReplaceInline(TEXT("\n"), TEXT(""));
    Clean = Clean.TrimStartAndEnd();
    if (Clean.Len() > 24)
    {
        Clean.LeftInline(24);
    }
    return Clean;
}

FString UCityProfileSubsystem::ComputeSaltedHashHex(const FString& SaltHex, const FString& Password)
{
    FTCHARToUTF8 SaltUtf8(*SaltHex);
    FTCHARToUTF8 PassUtf8(*Password);

    TArray<uint8> Seed;
    Seed.Reserve(SaltUtf8.Length() + PassUtf8.Length() + 1);
    Seed.Append(reinterpret_cast<const uint8*>(SaltUtf8.Get()), SaltUtf8.Length());
    Seed.Add(static_cast<uint8>(':'));
    Seed.Append(reinterpret_cast<const uint8*>(PassUtf8.Get()), PassUtf8.Length());

    FBlake3Hash Digest = FBlake3::HashBuffer(Seed.GetData(), Seed.Num());
    constexpr int32 Iterations = 4096;
    uint8 Work[32 + 64];
    const int32 SaltCopy = FMath::Min(SaltUtf8.Length(), 64);
    for (int32 i = 0; i < Iterations; ++i)
    {
        FMemory::Memcpy(Work, Digest.GetBytes(), 32);
        FMemory::Memcpy(Work + 32, SaltUtf8.Get(), SaltCopy);
        Digest = FBlake3::HashBuffer(Work, 32 + SaltCopy);
    }
    return BytesToHex(Digest.GetBytes(), 32);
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
            (*ObjPtr)->TryGetStringField(TEXT("username"), Acc.UsernameLower);
            (*ObjPtr)->TryGetStringField(TEXT("display_name"), Acc.DisplayName);
            (*ObjPtr)->TryGetStringField(TEXT("salt"), Acc.SaltHex);
            (*ObjPtr)->TryGetStringField(TEXT("password_hash"), Acc.PasswordHashHex);
            if (!Acc.UsernameLower.IsEmpty() && !Acc.PasswordHashHex.IsEmpty())
            {
                Accounts.Add(MoveTemp(Acc));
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
        Obj->SetStringField(TEXT("username"), Acc.UsernameLower);
        Obj->SetStringField(TEXT("display_name"), Acc.DisplayName);
        Obj->SetStringField(TEXT("salt"), Acc.SaltHex);
        Obj->SetStringField(TEXT("password_hash"), Acc.PasswordHashHex);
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

bool UCityProfileSubsystem::RegisterAccount(const FString& Username, const FString& DisplayName, const FString& Password, FString& OutError)
{
    OutError.Reset();
    const FString NormUser = NormalizeUsername(Username);
    const FString CleanDisplay = SanitizeDisplayName(DisplayName);

    if (NormUser.Len() < 3 || NormUser.Len() > 24)
    {
        OutError = TEXT("Kullanıcı adı 3–24 karakter arasında olmalıdır.");
        return false;
    }
    if (CleanDisplay.Len() < 2)
    {
        OutError = TEXT("Görünen ad en az 2 karakter olmalıdır.");
        return false;
    }
    if (Password.Len() < 4)
    {
        OutError = TEXT("Parola en az 4 karakter olmalıdır.");
        return false;
    }

    for (const FStoredAccount& Existing : Accounts)
    {
        if (Existing.UsernameLower == NormUser)
        {
            OutError = TEXT("Bu kullanıcı adı zaten kayıtlı.");
            return false;
        }
    }

    FStoredAccount NewAcc;
    NewAcc.AccountId = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower);
    NewAcc.UsernameLower = NormUser;
    NewAcc.DisplayName = CleanDisplay;
    NewAcc.SaltHex = FGuid::NewGuid().ToString(EGuidFormats::DigitsLower);
    NewAcc.PasswordHashHex = ComputeSaltedHashHex(NewAcc.SaltHex, Password);

    Accounts.Add(NewAcc);
    if (!SaveAccountsToDisk())
    {
        Accounts.Pop();
        OutError = TEXT("Hesap bilgisi diske kaydedilemedi.");
        return false;
    }

    bSignedIn = true;
    SignedInUsername = NewAcc.UsernameLower;
    SignedInDisplayName = NewAcc.DisplayName;
    CurrentScreen = ECityMenuScreen::MainMenu;
    return true;
}

bool UCityProfileSubsystem::LoginAccount(const FString& Username, const FString& Password, FString& OutError)
{
    OutError.Reset();
    const FString NormUser = NormalizeUsername(Username);
    if (NormUser.IsEmpty() || Password.IsEmpty())
    {
        OutError = TEXT("Kullanıcı adı ve parola gereklidir.");
        return false;
    }

    for (const FStoredAccount& Acc : Accounts)
    {
        if (Acc.UsernameLower == NormUser)
        {
            const FString CandidateHash = ComputeSaltedHashHex(Acc.SaltHex, Password);
            if (CandidateHash == Acc.PasswordHashHex)
            {
                bSignedIn = true;
                SignedInUsername = Acc.UsernameLower;
                SignedInDisplayName = Acc.DisplayName;
                CurrentScreen = ECityMenuScreen::MainMenu;
                return true;
            }
            OutError = TEXT("Parola hatalı.");
            return false;
        }
    }

    OutError = TEXT("Kullanıcı bulunamadı.");
    return false;
}

bool UCityProfileSubsystem::UpdateDisplayName(const FString& NewDisplayName, FString& OutError)
{
    OutError.Reset();
    if (!bSignedIn)
    {
        OutError = TEXT("Önce giriş yapmalısınız.");
        return false;
    }
    const FString CleanDisplay = SanitizeDisplayName(NewDisplayName);
    if (CleanDisplay.Len() < 2)
    {
        OutError = TEXT("Görünen ad en az 2 karakter olmalıdır.");
        return false;
    }

    for (FStoredAccount& Acc : Accounts)
    {
        if (Acc.UsernameLower == SignedInUsername)
        {
            Acc.DisplayName = CleanDisplay;
            if (!SaveAccountsToDisk())
            {
                OutError = TEXT("Görünen ad kaydedilemedi.");
                return false;
            }
            SignedInDisplayName = CleanDisplay;
            return true;
        }
    }

    OutError = TEXT("Aktif hesap bulunamadı.");
    return false;
}

void UCityProfileSubsystem::SignOut()
{
    bSignedIn = false;
    SignedInUsername.Reset();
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
