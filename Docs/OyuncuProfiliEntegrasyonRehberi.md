# Oyuncu Profili & Maç Veritabanı Entegrasyon Rehberi (Sadeleştirilmiş v3)

> **Güncel ekip kararı:**
> - **Hesap oluşturma, hesap kimliği (`profile_handle`) ve parola YOK.** Girişte yalnızca **görünen ad (`DisplayName`)** tutulur (`EnterWithDisplayName`).
> - **Masa/koltuk seçimi YOK.** Oyuncu numaraları **`1, 2, 3, 4, 5`** olarak atanır ve maç başladığında **sıra rastgele dağıtılır** (`StartMatchAndShuffleOrder`).
> - **En az 2 kişiyle başlar** (`2..5`); odanın tamamen dolmasına gerek yoktur.
> - **Takım sistemi yalnızca gruplu modda (`Teams2v2`) aktiftir**; oyuncular maç öncesi **Takım 1 ↔ Takım 2** geçişi yapabilir (`SwitchTeam`).

## 1. Dosyalar
- [`Shared/CityProfileStore.h`](../Shared/CityProfileStore.h) — SQLite `v3` isim bazlı profil deposu (`FCityProfileStore`) ve `1..5` / rastgele sıra / takım geçişli lobi yöneticisi (`FProfileLobbyRegistry`).
- [`Shared/CityMatchDatabase.h`](../Shared/CityMatchDatabase.h) — SQLite `v2` canlı maç kaydı (`SaveMatchSnapshot` / `LoadMatchSnapshot`) ve maç sonu istatistikleri (`BuildMatchEndAnalytics`).
- [`Tests/CityProfileStoreTests.cpp`](../Tests/CityProfileStoreTests.cpp) ve [`Tests/CityMatchDatabaseTests.cpp`](../Tests/CityMatchDatabaseTests.cpp).

## 2. Lobi & Profil Akışı (`#56`, `#57`)
1. Oyuncu adını girer → `Store.EnterWithDisplayName(DisplayName)` (varsa mevcut kaydı yükler, yoksa otomatik oluşturur; Türkçe `ÇĞİÖŞÜçğıöşü` tam destekli).
2. İsterse `Store.UpdateDisplayName(ProfileId, NewName)` ile adını değiştirir.
3. Odaya girer → `Lobby.JoinLobby(Profile, &PlayerNumber)` (`PlayerNumber` = `1..5`).
4. **Bireysel (`FreeForAll`):** `2..5` oyuncu ile `Lobby.CanStartMatch() == true`. Takım yoktur (`TeamId = 0`).
5. **Gruplu (`Teams2v2`):** Oyuncular `Lobby.SwitchTeam(PlayerNumber, 1|2)` ile takımlar arası geçiş yapabilir; `2 vs 2` tamamlandığında başlar.
6. Maç başlarken `Lobby.StartMatchAndShuffleOrder(Seed, &TurnOrderPlayerNumbers)` sırayı rastgele karıştırıp `1..N` sırasını atar.

## 3. Bağımsız Test Komutları
```bash
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror -IShared Tests/CityProfileStoreTests.cpp -lsqlite3 -o /tmp/CityProfileStoreTests && /tmp/CityProfileStoreTests
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror -IShared Tests/CityMatchDatabaseTests.cpp -lsqlite3 -o /tmp/CityMatchDatabaseTests && /tmp/CityMatchDatabaseTests
```
