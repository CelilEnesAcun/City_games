# Unreal Engine 5.6.1 — Dünya Turu + Avrupa Monopoly Entegrasyon Rehberi

Bu rehber **`Shared/CityMonopolySession.h`** katmanının Furkan'ın UE 5.6.1 sınıflarına (`ACityGameMode`, `ACityGameState`, `ACityPlayerController`, `ACityHud`, `ABoardGenerator`) birebir nasıl bağlanacağını gösterir.

> **Kapsam:** İlk oynanabilir sürümde **`Dünya Turu` (`EBoardTheme::WorldTour`)** ve **`Avrupa` (`EBoardTheme::Europe`)** aktiftir (`PlayableReleaseThemes`). **`Türkiye`** teması sonraki güncellemede `bAllowUpcomingThemes = true` ile açılacaktır.

---

## 1. Sunucu / Otorite Eşlemesi (`ACityGameMode`)

| Mevcut Sınıf / Akış | `FMonopolySession` Çağrısı |
| --- | --- |
| Lobi ayarları (host) | `ConfigureLobby(Config, OutError)` — tema, başlangıç parası, geçiş ödülü, açık artırma aç/kapa, `FreeForAll` / `Teams2v2` |
| `PostLogin` / `RegisterLanPlayer` | `RegisterPlayer(Name, bIsHost, AssignedId, OutError)` |
| `Logout` / `HandlePlayerDisconnect` | `HandlePlayerDisconnect(PlayerId, bWasHost)` |
| `StartRegisteredLanMatch` | `StartMatch(RequestingPlayerId, OutError)` |
| `ServerRequestRollDice` | `RollDice(PlayerId, Die1, Die2, OutError)` |
| Hapishane butonları | `PayJailBail(PlayerId, OutError)` / `UseFreeJailCard(PlayerId, OutError)` |
| `ServerRequestPurchaseDecision` | `DecidePurchase(PlayerId, bWantsToBuy, OutError)` |
| Açık artırma RPC'leri | `SubmitAuctionBid(BidderId, Amount, OutError)` / `PassAuction(BidderId, OutError)` |
| Yapılaşma & varlık yönetimi | `BuildProperty` / `DowngradeProperty` / `SellPropertyToBank` / `MortgageProperty` / `UnmortgageProperty` / `ExecuteTrade` / `TransferCashToTeammate` |
| Borç tasfiyesi & iflas | `SettlePendingDebt(PlayerId, OutError)` / `DeclareBankruptcy(PlayerId, OutError)` |
| Tur bitişi | `EndTurn(PlayerId, OutError)` |

---

## 2. Replikasyon ve HUD (`ACityGameState` + `ACityHud`)

Her mutasyon sonrası sunucu `Session.BuildHudSnapshot(ViewingPlayerId)` çıktısını düz Unreal `USTRUCT` alanlarına kopyalar:
- **Lobi Paneli (`Phase == Lobby`):** Tema seçici (`Dünya Turu`, `Avrupa` — `Türkiye` kilitli/yakında), başlangıç parası (`200..100000`), başlangıç geçiş ödülü (`0..20000`), açık artırma aç/kapa (`bEnablePropertyAuctions`), mod seçici (`Bireysel` / `2v2 Takım`).
- **Oyun İçi Alt Aşamalar (`SubPhase`):**
  - `WaitingForRoll` → `Zar At` (+ hapishanedeyse `Kefalet Öde` / `Çıkış Kartı Kullan`)
  - `AwaitingBuyDecision` → `Satın Al` / `Pas Geç` (açık artırma açıksa otomatik teklif ekranına geçer)
  - `AwaitingAuctionBids` → Canlı teklif artır / `Çekil`
  - `AwaitingDebtLiquidation` → `Yapı Sat`, `İpotek Et`, `Bankaya Sat`, *(2v2'de)* `Takım Destek`, `İflas İlan Et`
  - `PostMoveManagement` → `Bina Kur` (`Ev → Apartman → Site → Gökdelen`), `Takas`, `İpotek Kaldır`, `Turu Bitir`
- **Buton Güvenliği:** `Snapshot.LocalActions` bayrakları yalnızca ilgili oyuncuya ve geçerli alt aşamaya göre butonları açar.

---

## 3. 3D Tahta & Animasyon Akışı (`ABoardGenerator` + PR #39 Modelleri)

Sunucu her işlem sonunda `Session.ConsumeVisualEvents()` listesini okuyup istemcilere `Multicast` event olarak gönderir:
- `BuildingConstructed` → `TileIndex` karesindeki yapıyı `NewTier` seviyesine yükselt (`Ev`, `Apartman`, `Site` ortak mesh; `Gökdelen` = **PR #39**'daki `SM_City_19_Istanbul`, `SM_City_32_Paris`, `SM_City_34_Londra` ve kalan release modelleri).
- `BuildingDestroyed` → `TileIndex` karesindeki yapıyı küçült/kaldır (yıkılma animasyonu).
- `PawnMoved` / `PassedStart` / `PlayerJailed` → piyon taşıma + ses/efekt.
- `CardDrawn` → `CardDeck` ve `CardId` ile kart açılış animasyonu.
- `PropertyMortgaged` / `PropertyUnmortgaged` → kare üstünde soluk ipotek göstergesi.

---

## 4. Doğrulama Komutları (Ubuntu)

```bash
g++ -std=c++17 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror -O2 Tests/CityMonopolySessionTests.cpp -o /tmp/CityMonopolySessionTests && /tmp/CityMonopolySessionTests
g++ -std=c++17 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror -O2 Tests/CityWindowsMacroTests.cpp -o /tmp/CityWindowsMacroTests && /tmp/CityWindowsMacroTests
```
