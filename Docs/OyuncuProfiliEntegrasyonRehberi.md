# Oyuncu Profili & Maç Veritabanı Entegrasyon Rehberi (Issue #54 — v1 + v2)

> **Ekip kararı:** Yerel LAN kullanımı için hesaplar **parolasız** çalışır; şifre/oturum belirteci saklanmaz ve replike edilmez. Oyuncu istediği zaman görünen adını (`DisplayName`), yerel profil kimliğini (`ProfileHandle`) ve lobide maç koltuk numarasını (`MatchPlayerId`, `0..4`) değiştirebilir.
>
> **v2 güncellemesi:** Sunucu belleğinde (RAM) tutulan güncel maç durumu (bakiye, konum, hapis, arsa sahiplikleri, bina kademeleri, ipotek) ve maç sonu istatistikleri artık aynı SQLite dosyasında kalıcı olarak saklanır.

## 1. Dosyalar
- [`Shared/CityProfileStore.h`](../Shared/CityProfileStore.h) — SQLite `v1` profil deposu (`FCityProfileStore`) ve lobi koltuk bağlayıcısı (`FProfileLobbyRegistry`).
- [`Shared/CityMatchDatabase.h`](../Shared/CityMatchDatabase.h) — SQLite `v2` maç kayıt/devam (`SaveMatchSnapshot` / `LoadMatchSnapshot`) ve maç sonu analiz deposu (`FCityMatchDatabase`, `BuildMatchEndAnalytics`).
- [`Tests/CityProfileStoreTests.cpp`](../Tests/CityProfileStoreTests.cpp) — Profil, Türkçe karakter ve koltuk değiştirme testleri.
- [`Tests/CityMatchDatabaseTests.cpp`](../Tests/CityMatchDatabaseTests.cpp) — `v1 → v2` migrasyon, çökme sonrası devam ve maç sonu istatistik testleri.

## 2. Veritabanı Şeması (`Saved/Profiles/city_profiles.sqlite3`, `WAL` modu)

| Sürüm | Tablo | İçerik |
| :--- | :--- | :--- |
| `v1` | `schema_migrations` | Uygulanan şema sürümleri (`1`, `2`) |
| `v1` | `accounts` | `account_id`, benzersiz `profile_handle`, UTF-8 `display_name`, `preferred_match_player_id` |
| `v2` | `matches` | Maç üst verisi (`mode`, `theme`, `play_mode`, `status`, `round_number`, `max_rounds`, `active_player_id`, `winner_player_id`, `end_reason`) |
| `v2` | `match_players` | Anlık oyuncu durumu (bakiye, net servet, kare, hapis, iflas, kopma, sıralama) |
| `v2` | `match_properties` | Arsa sahipliği, bina kademesi (`0=Arsa, 1=Ev, 2=Apartman, 3=Site, 4=Gökdelen`), ipotek |
| `v2` | `match_transfers` | Her para transferi (`from_player_id`, `to_player_id`, `-1=Banka`, `category`, `amount`, `tile_index`) |
| `v2` | `match_dice_rolls` | Her zar atışı (`die1`, `die2`, `dice_sum`, `is_double`, `steps_moved`, `from_tile`, `to_tile`) |

## 3. Maç Sonu İstatistikleri (`BuildMatchEndAnalytics`)
Oyun sonunda **Furkan (`#56`, `#57`)** doğrudan `FMatchEndAnalytics` yapısını ekrana basabilir:
- **Kim kime ne kadar ödedi:** `PairwisePayments` (`FromDisplayName → ToDisplayName`, toplam tutar ve ödeme sayısı, en yüksekten düşüğe sıralı).
- **Oyuncu bazında:** Toplam harcanan (`TotalSpent`), toplam kazanılan (`TotalEarned`), ödenen vergi (`TotalTaxPaid`), ödenen/alınan kira (`TotalRentPaid` / `TotalRentReceived`), bina sayıları (`Houses`/`Apartments`/`Complexes`/`Skyscrapers`), gidilen kare sayısı (`TotalTilesMoved`), çift zar sayısı, **en çok ve en az atılan zar toplamı** (`MostRolledSum` / `LeastRolledSum` + `DiceSumHistogram[2..12]`).
- **Maç geneli:** Toplam vergi, toplam kira hacmi, toplam gidilen kare, en yüksek tek kira ödemesi (`HighestRentPayment`) ve genel zar dağılımı.

## 4. Bağımsız Derleme ve Test (Ubuntu / GCC)
```bash
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror -IShared Tests/CityProfileStoreTests.cpp -lsqlite3 -o /tmp/CityProfileStoreTests && /tmp/CityProfileStoreTests
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror -IShared Tests/CityMatchDatabaseTests.cpp -lsqlite3 -o /tmp/CityMatchDatabaseTests && /tmp/CityMatchDatabaseTests
```
