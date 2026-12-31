# Oyuncu Profili Entegrasyon Rehberi (Issue #54)

> **Ekip kararı:** Yerel LAN kullanımı için hesaplar **parolasız** çalışır; şifre/oturum belirteci saklanmaz ve replike edilmez. Oyuncu istediği zaman görünen adını (`DisplayName`), yerel profil kimliğini (`ProfileHandle`) ve lobide maç koltuk numarasını (`MatchPlayerId`, `0..4`) değiştirebilir.

## 1. Dosyalar
- [`Shared/CityProfileStore.h`](../Shared/CityProfileStore.h) — SQLite tabanlı `FCityProfileStore` ve lobi koltuk bağlayıcısı `FProfileLobbyRegistry` (saf C++17 + `<sqlite3.h>`).
- [`Tests/CityProfileStoreTests.cpp`](../Tests/CityProfileStoreTests.cpp) — Kalıcılık, Türkçe karakter, `ProfileHandle` / `DisplayName` / `MatchPlayerId` değiştirme ve replikasyon gizliliği testleri.

## 2. UE 5.6.1 Bağlantısı (`#56` & `#57`)
1. `CityGames.Build.cs` içine `SQLiteCore` (veya sistem SQLite3 kütüphanesi) eklenir.
2. Veritabanı dosyası oda kurucusunun bilgisayarında `FPaths::ProjectSavedDir() / TEXT("Profiles/city_profiles.sqlite3")` altında açılır:
   - `Store.Open(DbPath)` ilk açılışta `schema_migrations` ve `accounts` tablolarını (`version = 1`, `WAL` modu) oluşturur.
   - Tekrar açılışlarda şema sürümü idempotent olarak korunur.
3. **Kayıt / Giriş / Güncelleme akışı (parolasız):**
   - `RegisterProfile(ProfileHandle, DisplayName, PreferredMatchPlayerId)` — benzersiz `ProfileHandle` (3–24 ASCII `[A-Za-z0-9_-]`, büyük/küçük harf duyarsız) + UTF-8 `DisplayName` (1–32 karakter, Türkçe `ÇĞİÖŞÜçğıöşü` tam destekli).
   - `LoginProfile(ProfileHandle)` — parolasız profil yükleme.
   - `UpdateProfileHandle(AccountId, NewHandle)` — kullanıcının oyuncu kimliğini değiştirmesi.
   - `UpdateDisplayName(AccountId, NewDisplayName)` — görünen ad güncelleme.
   - `UpdatePreferredMatchPlayerId(AccountId, Seat)` — varsayılan `MatchPlayerId` tercihi (`-1` veya `0..4`).
4. **Lobi & Replikasyon (`FProfileLobbyRegistry`):**
   - Oyuncu odaya girdiğinde `Lobby.AttachProfile(Profile, RequestedSeat, &AssignedSeat)` çağrılır.
   - Maç başlamadan önce oyuncu `Lobby.ChangeMatchPlayerId(AccountId, NewSeat)` ile `0..4` koltuğunu değiştirebilir. Maç başlayınca `Lobby.SetMatchStarted(true)` çağrılarak koltuk değişimi kilitlenir.
   - İstemcilere **yalnızca** `FReplicatedProfileSummary { MatchPlayerId, DisplayName }` dağıtılır (`AccountId` ve `ProfileHandle` replikasyon ve oyun günlükleri dışında tutulur).
   - `#56` köşe oyuncu kartları doğrudan `DisplayName` alanına bağlanır.

## 3. Bağımsız Derleme ve Test (Ubuntu / GCC)
```bash
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror -IShared Tests/CityProfileStoreTests.cpp -lsqlite3 -o /tmp/CityProfileStoreTests && /tmp/CityProfileStoreTests
```
