# Dünya Turu · Tahta, Tema ve Monopoly Kuralları Rehberi

[Ekip planı](Plan.md) · [Cüneyt](Cuneyt.md) · [Furkan](Furkan.md) · [Celil](Celil.md)

Bu rehber **Issue #30** kapsamında hazırlanan **3 seçilebilir tema** (`Dünya Turu`, `Avrupa`, `Türkiye`), **40 karelik tam tahta sıralaması**, **5 kademeli yapılaşma**, **Şans / Topluluk Kasası desteleri**, **Havalimanı / Plaj kira ölçeklemesi**, **Hapishane** kuralları ve **4–5 kişilik demo senaryolarını** özetler.

---

## 1. Seçilebilir Temalar (`Shared/CityTileData.h`)

Üç temanın tamamı aynı **40 kare indeksini (`0..39`)**, türünü (`ETileKind`), grup kimliğini (`GroupId`), arsa fiyatını (`PurchasePrice`) ve temel kirasını (`BaseRent`) birebir korur:

| Tema (`EBoardTheme`) | Türkçe Ad | Örnek Şehirler | Havalimanları (`GroupId=9`) | Plaj / Sahil (`GroupId=10`) |
| --- | --- | --- | --- | --- |
| `WorldTour` *(varsayılan)* | **Dünya Turu** | **İstanbul, Roma, Paris, Londra, Tokyo**, Kahire, Buenos Aires, Rio, Bangkok, Seul, Sidney, Singapur, New York, Dubai | İstanbul, Heathrow, JFK, Haneda | Copacabana Plajı, Waikiki Sahili |
| `Europe` | **Avrupa** | Belgrad, Sofya, Varşova, Budapeşte, Prag, Lizbon, Barselona, Madrid, Atina, Milano, Roma, Kopenhag, Viyana, Berlin, Amsterdam, Paris, Zürih, Londra | Frankfurt, Charles de Gaulle, Schiphol, Fiumicino | Amalfi Sahili, Costa del Sol Plajı |
| `Turkey` | **Türkiye** | Rize, Trabzon, Erzurum, Mardin, Gaziantep, Kapadokya, Konya, Eskişehir, Çanakkale, Edirne, Bursa, Kaş, Fethiye, Antalya, Çeşme, Bodrum, İzmir, Ankara, Kadıköy, Beşiktaş, Beyoğlu, İstanbul | İstanbul, Esenboğa, Adnan Menderes, Antalya | Ölüdeniz Plajı, Konyaaltı Sahili |

---

## 2. Dünya Turu — 40 Karelik Tam Tahta Tablosu

| # | Kare Adı | Tür | Grup | Arsa Fiyatı | Temel Kira | Ev / Apartman / Site / Gökdelen |
| --- | --- | --- | --- | --- | --- | --- |
| 0 | **Başlangıç** | `Start` | 0 | — | — | Geçişte **+200** |
| 1 | Kahire | `Property` | 1 | 60 | 10 | 50 / 75 / 100 / 150 |
| 2 | Topluluk Kasası 1 | `Community` | 0 | — | — | Kart çek |
| 3 | Kazablanka | `Property` | 1 | 60 | 12 | 50 / 75 / 100 / 150 |
| 4 | Gelir Vergisi | `Tax` | 0 | — | — | **-200** |
| 5 | **İstanbul Havalimanı** | `Property` | 9 | 200 | 25 | 1/2/3/4 → **25/50/100/200** |
| 6 | Buenos Aires | `Property` | 2 | 100 | 16 | 50 / 75 / 100 / 150 |
| 7 | Şans Kartı 1 | `Chance` | 0 | — | — | Kart çek |
| 8 | Rio de Janeiro | `Property` | 2 | 100 | 16 | 50 / 75 / 100 / 150 |
| 9 | Santiago | `Property` | 2 | 120 | 20 | 50 / 75 / 100 / 150 |
| 10 | **Hapishane / Ziyaretçi** | `PenaltyZone` | 0 | — | — | Kefalet **50** / Çift zar / Kart |
| 11 | Bangkok | `Property` | 3 | 140 | 22 | 100 / 150 / 200 / 300 |
| 12 | **Copacabana Plajı** | `Property` | 10 | 150 | 20 | 1/2 → **20/50** |
| 13 | Mumbai | `Property` | 3 | 140 | 22 | 100 / 150 / 200 / 300 |
| 14 | Seul | `Property` | 3 | 160 | 26 | 100 / 150 / 200 / 300 |
| 15 | **Heathrow Havalimanı** | `Property` | 9 | 200 | 25 | 1/2/3/4 → **25/50/100/200** |
| 16 | Atina | `Property` | 4 | 180 | 28 | 100 / 150 / 200 / 300 |
| 17 | Topluluk Kasası 2 | `Community` | 0 | — | — | Kart çek |
| 18 | **Roma** | `Property` | 4 | 180 | 28 | 100 / 150 / 200 / 300 |
| 19 | **İstanbul** | `Property` | 4 | 200 | 32 | 100 / 150 / 200 / 300 |
| 20 | **Ücretsiz Park** | `FreeParking` | 0 | — | — | İşlem yok / güvenli durak |
| 21 | Sidney | `Property` | 5 | 220 | 36 | 150 / 225 / 300 / 450 |
| 22 | Şans Kartı 2 | `Chance` | 0 | — | — | Kart çek |
| 23 | Auckland | `Property` | 5 | 220 | 36 | 150 / 225 / 300 / 450 |
| 24 | Singapur | `Property` | 5 | 240 | 40 | 150 / 225 / 300 / 450 |
| 25 | **JFK Havalimanı** | `Property` | 9 | 200 | 25 | 1/2/3/4 → **25/50/100/200** |
| 26 | Toronto | `Property` | 6 | 260 | 44 | 150 / 225 / 300 / 450 |
| 27 | Chicago | `Property` | 6 | 260 | 44 | 150 / 225 / 300 / 450 |
| 28 | **Waikiki Sahili** | `Property` | 10 | 150 | 20 | 1/2 → **20/50** |
| 29 | New York | `Property` | 6 | 280 | 48 | 150 / 225 / 300 / 450 |
| 30 | **Hapishaneye Git** | `GoToPenalty` | 0 | — | — | Doğrudan `10` (Başlangıç ödülü yok) |
| 31 | Amsterdam | `Property` | 7 | 300 | 52 | 200 / 300 / 400 / 600 |
| 32 | **Paris** | `Property` | 7 | 300 | 52 | 200 / 300 / 400 / 600 |
| 33 | Topluluk Kasası 3 | `Community` | 0 | — | — | Kart çek |
| 34 | **Londra** | `Property` | 7 | 320 | 56 | 200 / 300 / 400 / 600 |
| 35 | **Haneda Havalimanı** | `Property` | 9 | 200 | 25 | 1/2/3/4 → **25/50/100/200** |
| 36 | Şans Kartı 3 | `Chance` | 0 | — | — | Kart çek |
| 37 | Dubai | `Property` | 8 | 350 | 64 | 200 / 300 / 400 / 600 |
| 38 | Lüks Vergisi | `Tax` | 0 | — | — | **-100** |
| 39 | **Tokyo** | `Property` | 8 | 400 | 80 | 200 / 300 / 400 / 600 |

---

## 3. Oyun Öncesi Ekonomi Seçimi ve Yapılaşma (`Shared/CityMonopolyEngine.h`)

Oyuncular maça başlamadan önce **tema (`Dünya Turu` / `Avrupa` / `Türkiye`)**, **başlangıç parası (`InitialBalance`: `200..100000`)**, **başlangıç geçiş ödülü (`StartBonus`: `0..20000`)**, **maksimum tur (`1..200`)** ve **ekonomi profilini (`EMonopolyEconomyPreset`)** seçebilir (`ValidatePreGameSetup` + `MakeInitialMonopolyStateFromSetup`):

| Profil | Başlangıç Parası | Başlangıç Geçiş Ödülü | Gelir / Lüks Vergisi | Maks. Tur |
| --- | --- | --- | --- | --- |
| **Hızlı (`Fast`)** | `1000` | `+150` | `120 / 75` | `25` |
| **Klasik (`Classic`)** | `1500` | `+200` | `200 / 100` | `40` |
| **Zengin (`Tycoon`)** | `2500` | `+350` | `200 / 100` | `40` |
| **Özel (`Custom`)** | Seçilen değer | Seçilen değer | Seçilen değer | Seçilen değer |

- **5 kademe:** `Arsa (1x, tam grupta 2x)` → `Ev (3x)` → `Apartman (4x)` → `Site (8x)` → `Gökdelen (14x)`.
- **Adım adım kural:** Seviye atlanamaz (`CannotSkipTier`).
- **1. tur / ilk lap kilidi:** `CompletedLaps < 1` veya `RoundNumber < 2` iken `Site` ve `Gökdelen` kurulumu **`HighTierLockedOnFirstRound`** ile reddedilir.
- **Tam renk grubu ve dengeli yapılaşma:** Varsayılan dengeli ayarda `Apartman`, `Site` ve `Gökdelen` tam renk grubu sahipliği (`RequiresFullGroup`) ister; aynı grupta sahibi olunan arsalar arasında en fazla **1 seviye** fark olabilir (`ViolatesEvenBuildingRule`).
- **Deste / sıra karıştırma ve adil eşitlik:** İsteğe bağlı `DeckShuffleSeed` ve `TurnOrderSeed` ile çapraz platform deterministik karıştırma (`xorshift32`) yapılır; `MaxRoundsReached` eşitliğinde sırasıyla **Net Değer → Nakit → Mülk Sayısı → Düşük `PlayerId`** kullanılır.
- **Bankaya satış / tasfiye (`%50` iade):** Oyuncular `TryDowngradeProperty` ile bina kademesini (`%50` iade, ters dengeli yapılaşma kuralıyla), `TrySellPropertyToBank` ile yapısız `Arsa` mülkünü (`%50` iade) bankaya satabilir.
- **İflas/ayrılma:** Oyuncunun mülkleri serbest kalır ve yapı kademeleri `Arsa` seviyesine sıfırlanır. Hapishanedeki mal sahibi kira almaya devam eder.
- **İpotek / İpotek Kaldırma (`TryMortgageProperty` / `TryUnmortgageProperty`):** Yapısız mülk `%50` değerine ipotek edilir (ipotekliyken kira `0` ve net değerde `%50` sayılır; gruptaki herhangi bir arsa ipotekliyken o gruba bina kurulamaz ve `2x` tekel kirası devre dışı kalır). `%55` bedelle ipotek kaldırılır.
- **Takas (`TryExecuteTrade`):** İki aktif oyuncu nakit, yapısız mülk ve ücretsiz çıkış kartı takas edebilir (ipotekli mülk ipoteğiyle devredilir).
- **Açık Artırma (`ResolvePropertyAuction`):** Reddedilen sahipsiz mülk en yüksek geçerli teklifi veren oyuncuya satılır. Oyun öncesi ekonomi ayarlarında `bEnablePropertyAuctions` ile açılıp kapatılabilir (varsayılan: `true`; kapalıyken `EAuctionStatus::AuctionsDisabled` döner).
- **2v2 Takım Modu (`EMatchPlayMode::Teams2v2`):** Tam 4 oyuncu gerektirir (`P0 & P2 = Takım A`, `P1 & P3 = Takım B`, sıra `A → B → A → B`). Takım arkadaşları birbirine kira ödemez; aynı renk grubundaki veya Havalimanı/Plaj karelerindeki sahiplikler takımca birleşir (`2x` tekel kirası ve `Apartman`/`Site`/`Gökdelen` inşası açılır). `TryTeamCashTransfer` ile aktif oyuncu takım arkadaşına nakit desteği verebilir.

### Sürekli Ekonomi Denge Testi
```bash
g++ -std=c++17 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror -O2 Tests/CityMonopolyBalanceTests.cpp -o /tmp/CityMonopolyBalanceTests && /tmp/CityMonopolyBalanceTests
```

---

## 4. Şans Kartları ve Topluluk Kasası

- **Şans Kartları (`DefaultChanceCards`, 12 kart):** Başlangıca ilerle (`+200`), en yakın havalimanı, en yakın plaj, Kodese gir, ücretsiz çıkış kartı, banka temettüsü (`+150`), 3 kare geri git (wrap-safe `2→39`), bina bakım ücreti (`25/50/100/150`), yol vergisi (`-100`), herkesten `+50`, hız cezası (`-50`), yatırım primi (`+100`).
- **Topluluk Kasası (`DefaultCommunityCards`, 12 kart):** Başlangıç desteği (`+200`), doğum günü fonu (herkesten `+25`), sağlık harcaması (`-100`), vergi iadesi (`+100`), Kodese sevk, tahliye izni kartı, altyapı yenileme (`40/75/115/175`), topluluk yardımı (herkese `25`), kira geri ödemesi (`+200`), eğitim katkı payı (`-50`), en yakın havalimanı transferi, mirastan pay (`+120`).

---

## 5. Tekrarlanabilir Doğrulama Komutları

### Ubuntu (`g++`)
```bash
g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror -O2 Tests/CityTileDataTests.cpp -o /tmp/CityTileDataTests && /tmp/CityTileDataTests
g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror -O2 Tests/CityMonopolyEngineTests.cpp -o /tmp/CityMonopolyEngineTests && /tmp/CityMonopolyEngineTests
g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror -O2 Tests/CityWorldTourDemoTests.cpp -o /tmp/CityWorldTourDemoTests && /tmp/CityWorldTourDemoTests
```

### Windows Doğrulama Adımları (Furkan / Celil)
- UE 5.6.1 `CityGamesEditor` derlemesi ve `Automation RunTests CityGames.` kontrolü (Türkçe şehir adlarının HUD ve `CityExportLog` çıktılarında UTF-8 olarak düzgün göründüğünü doğrulayın).
- 4–5 oyunculu demo senaryosunda tema seçimi, `Arsa → Ev → Apartman → Site → Gökdelen` sırası, 1. turda `Site`/`Gökdelen` reddi, Havalimanı/Plaj kira ölçeklemesi ve maç sonu sıralaması (`AreEndScreensIdentical`) kontrol edilir.
