# Dünya Turu ve Avrupa · Tahta Rehberi, Monopoly Kuralları ve Windows Demo Adımları

[Ekip planı](Plan.md) · [Cüneyt](Cuneyt.md) · [Furkan](Furkan.md) · [Celil](Celil.md) · [UE 5.6.1 Entegrasyon Rehberi](UnrealMonopolyEntegrasyonRehberi.md)

Bu rehber **Issue #30** kapsamında hazırlanan **40 karelik Dünya Turu** (varsayılan) ve **Avrupa** temalarını, güncel Windows Unreal build'inde **şu an doğrudan çalışabilen** demo komutlarını ve **`Shared/CityMonopolyEngine.h` + `Shared/CityMonopolySession.h`** katmanını özetler.

> **Not:** `Türkiye` teması verisi `Shared/CityTileData.h` içinde korunmaktadır ancak ilk oynanabilir sürümden sonraki bir güncellemeyle açılacaktır (`PlayableReleaseThemes = { WorldTour, Europe }`).

---

## 1. Dünya Turu (Varsayılan) — 40 Karelik Tahta

| # | Kare Adı | Tür | Grup | Fiyat | Temel Kira |
| ---: | --- | --- | ---: | ---: | ---: |
| 0 | **Başlangıç** | `Start` | 0 | — | — |
| 1 | Kahire | `Property` | 1 | 60 | 10 |
| 2 | Topluluk Kasası 1 | `Community` | 0 | — | — |
| 3 | Kazablanka | `Property` | 1 | 60 | 12 |
| 4 | Gelir Vergisi | `Tax` | 0 | — | — |
| 5 | **İstanbul Havalimanı** | `Property` | 9 | 200 | 25 |
| 6 | Buenos Aires | `Property` | 2 | 100 | 16 |
| 7 | Şans Kartı 1 | `Chance` | 0 | — | — |
| 8 | Rio de Janeiro | `Property` | 2 | 100 | 16 |
| 9 | Santiago | `Property` | 2 | 120 | 20 |
| 10 | **Hapishane / Ziyaretçi** | `PenaltyZone` | 0 | — | — |
| 11 | Bangkok | `Property` | 3 | 140 | 22 |
| 12 | **Copacabana Plajı** | `Property` | 10 | 150 | 20 |
| 13 | Mumbai | `Property` | 3 | 140 | 22 |
| 14 | Seul | `Property` | 3 | 160 | 26 |
| 15 | Heathrow Havalimanı | `Property` | 9 | 200 | 25 |
| 16 | Atina | `Property` | 4 | 180 | 28 |
| 17 | Topluluk Kasası 2 | `Community` | 0 | — | — |
| 18 | **Roma** | `Property` | 4 | 180 | 28 |
| 19 | **İstanbul** | `Property` | 4 | 200 | 32 |
| 20 | **Ücretsiz Park** | `FreeParking` | 0 | — | — |
| 21 | Sidney | `Property` | 5 | 220 | 36 |
| 22 | Şans Kartı 2 | `Chance` | 0 | — | — |
| 23 | Auckland | `Property` | 5 | 220 | 36 |
| 24 | Singapur | `Property` | 5 | 240 | 40 |
| 25 | JFK Havalimanı | `Property` | 9 | 200 | 25 |
| 26 | Toronto | `Property` | 6 | 260 | 44 |
| 27 | Chicago | `Property` | 6 | 260 | 44 |
| 28 | Waikiki Sahili | `Property` | 10 | 150 | 20 |
| 29 | New York | `Property` | 6 | 280 | 48 |
| 30 | **Hapishaneye Git** | `GoToPenalty` | 0 | — | — |
| 31 | Amsterdam | `Property` | 7 | 300 | 52 |
| 32 | **Paris** | `Property` | 7 | 300 | 52 |
| 33 | Topluluk Kasası 3 | `Community` | 0 | — | — |
| 34 | **Londra** | `Property` | 7 | 320 | 56 |
| 35 | Haneda Havalimanı | `Property` | 9 | 200 | 25 |
| 36 | Şans Kartı 3 | `Chance` | 0 | — | — |
| 37 | Dubai | `Property` | 8 | 350 | 64 |
| 38 | Lüks Vergisi | `Tax` | 0 | — | — |
| 39 | **Tokyo** | `Property` | 8 | 400 | 80 |

---

## 2. Avrupa — 40 Karelik Tahta

| # | Kare Adı | Tür | Grup | Fiyat | Temel Kira |
| ---: | --- | --- | ---: | ---: | ---: |
| 0 | **Başlangıç** | `Start` | 0 | — | — |
| 1 | Belgrad | `Property` | 1 | 60 | 10 |
| 2 | Topluluk Kasası 1 | `Community` | 0 | — | — |
| 3 | Sofya | `Property` | 1 | 60 | 12 |
| 4 | Gelir Vergisi | `Tax` | 0 | — | — |
| 5 | Frankfurt Havalimanı | `Property` | 9 | 200 | 25 |
| 6 | Varşova | `Property` | 2 | 100 | 16 |
| 7 | Şans Kartı 1 | `Chance` | 0 | — | — |
| 8 | Budapeşte | `Property` | 2 | 100 | 16 |
| 9 | Prag | `Property` | 2 | 120 | 20 |
| 10 | **Hapishane / Ziyaretçi** | `PenaltyZone` | 0 | — | — |
| 11 | Lizbon | `Property` | 3 | 140 | 22 |
| 12 | Amalfi Sahili | `Property` | 10 | 150 | 20 |
| 13 | Barselona | `Property` | 3 | 140 | 22 |
| 14 | Madrid | `Property` | 3 | 160 | 26 |
| 15 | Charles de Gaulle Havalimanı | `Property` | 9 | 200 | 25 |
| 16 | Atina | `Property` | 4 | 180 | 28 |
| 17 | Topluluk Kasası 2 | `Community` | 0 | — | — |
| 18 | Milano | `Property` | 4 | 180 | 28 |
| 19 | Roma | `Property` | 4 | 200 | 32 |
| 20 | **Ücretsiz Park** | `FreeParking` | 0 | — | — |
| 21 | Kopenhag | `Property` | 5 | 220 | 36 |
| 22 | Şans Kartı 2 | `Chance` | 0 | — | — |
| 23 | Stockholm | `Property` | 5 | 220 | 36 |
| 24 | Oslo | `Property` | 5 | 240 | 40 |
| 25 | Schiphol Havalimanı | `Property` | 9 | 200 | 25 |
| 26 | Viyana | `Property` | 6 | 260 | 44 |
| 27 | Münih | `Property` | 6 | 260 | 44 |
| 28 | Costa del Sol Plajı | `Property` | 10 | 150 | 20 |
| 29 | Berlin | `Property` | 6 | 280 | 48 |
| 30 | **Hapishaneye Git** | `GoToPenalty` | 0 | — | — |
| 31 | Brüksel | `Property` | 7 | 300 | 52 |
| 32 | Amsterdam | `Property` | 7 | 300 | 52 |
| 33 | Topluluk Kasası 3 | `Community` | 0 | — | — |
| 34 | Paris | `Property` | 7 | 320 | 56 |
| 35 | Fiumicino Havalimanı | `Property` | 9 | 200 | 25 |
| 36 | Şans Kartı 3 | `Chance` | 0 | — | — |
| 37 | Zürih | `Property` | 8 | 350 | 64 |
| 38 | Lüks Vergisi | `Tax` | 0 | — | — |
| 39 | Londra | `Property` | 8 | 400 | 80 |

---

## 3. Windows Unreal Oyun İçi Demo Adımları (Şu An Çalışan Komutlar)

1. `CityBoardMap` açıldıktan sonra konsolu (`` ` `` veya `~`) açın.
2. **4 veya 5 oyunculu demo maçı başlatın:**
   - `CityStartDemoMatch 4 1500 40`
   - `CityStartDemoMatch 5 1500 40`
3. **Tur akışı:** `CityRoll`, `CityBuy`, `CityPass`
4. **LAN denemesi:** Host `CityHostLan 7777`, İstemci `CityJoinLan <HOST_IP> 7777`
5. **Log ve UTF-8 kontrolü:** `CityExportLog dunya_turu_demo.txt`

---

## 4. Genişletilmiş Monopoly Motoru (`CityMonopolyEngine.h` & `CityMonopolySession.h`)

- **5 kademeli yapılaşma:** `Arsa (1x / tam grup 2x) → Ev (3x) → Apartman (4x, tam grup) → Site (8x) → Gökdelen (14x)`; ilk turda `Site`/`Gökdelen` kilitli.
- **Klasik kurallar:** İpotek (`%50` / `%55`), yapı satışı/bankaya satış (`%50`), takas, açık artırma (aç/kapa opsiyonlu, `PurchasePrice / 2` asgari teklif tabanı), 12+12 Şans/Topluluk destesi, Hapishane.
- **2v2 Takım Modu:** 4 oyuncu (`A → B → A → B`), takım arkadaşına kira yok, ortak tekel/yapılaşma ve kurtarma nakit transferi.
- **UE 5.6.1 entegrasyon detayları:** [UnrealMonopolyEntegrasyonRehberi.md](UnrealMonopolyEntegrasyonRehberi.md) (**Issue #41**).

---

## 5. Ubuntu Doğrulama Komutları (`g++`)

```bash
g++ -std=c++17 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror -O2 Tests/CityTileDataTests.cpp -o /tmp/CityTileDataTests && /tmp/CityTileDataTests
g++ -std=c++17 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror -O2 Tests/CityMonopolyEngineTests.cpp -o /tmp/CityMonopolyEngineTests && /tmp/CityMonopolyEngineTests
g++ -std=c++17 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror -O2 Tests/CityMonopolySessionTests.cpp -o /tmp/CityMonopolySessionTests && /tmp/CityMonopolySessionTests
g++ -std=c++17 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror -O2 Tests/CityWorldTourDemoTests.cpp -o /tmp/CityWorldTourDemoTests && /tmp/CityWorldTourDemoTests
```
