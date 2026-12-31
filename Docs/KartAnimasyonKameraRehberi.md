# Kart, Bildirim, Animasyon ve İzometrik Kamera Entegrasyon Rehberi (`#68`, `#69`, `#70`)

Bu rehber, **PR #71** (`Shared/CityCardUiModel.h`) ve **`art-card-icons-v1`** hazır PNG ikon paketinin Unreal Engine 5.6.1 katmanına hızlıca bağlanması için hazırlanmıştır.

---

## 1. Hazır İkon Paketi (`Content/UI/Icons/`)
[`art-card-icons-v1`](https://github.com/CelilEnesAcun/City_games/releases/tag/art-card-icons-v1) sürümündeki **`citygames_card_and_notification_icons_split.zip`** içinde `512×512` PNG olarak kesilmiş **13 ayrı ikon** bulunur:

| Dosya | Kullanım |
| :--- | :--- |
| `icon_tier0_arsa.png` | Kademe 0 — **Arsa** |
| `icon_tier1_ev.png` | Kademe 1 — **Ev** |
| `icon_tier2_apartman.png` | Kademe 2 — **Apartman** |
| `icon_tier3_site.png` | Kademe 3 — **Site** |
| `icon_tier4_gokdelen.png` | Kademe 4 — **Gökdelen** |
| `icon_notif_buy.png` | Bildirim / Kart — **Satın Al** |
| `icon_notif_upgrade.png` | Bildirim / Kart — **Yükselt** |
| `icon_notif_sell_mortgage.png` | Bildirim / Kart — **Sat / İpotek** |
| `icon_notif_rent.png` | Bildirim / Kart — **Kira** |
| `icon_notif_chance.png` | Bildirim / Kart — **Şans / Kamu Fonu** |
| `icon_notif_tax.png` | Bildirim / Kart — **Vergi** |
| `icon_notif_jail.png` | Bildirim / Kart — **Hapis / Ceza** |
| `icon_notif_dice.png` | Bildirim / Kart — **Zar Atışı** |

---

## 2. İzometrik Kamera & Işıklandırma (`Issue #68`)
- **`Shared/CityCardUiModel.h` → `FCameraViewState`:**
  - Varsayılan: `FixedIsometric` (`Yaw = 45.0°`, `Pitch = -40.0°`, `Zoom = 1.0`).
  - Tek düğme / kısayol ile `ToggleMode()` (`FixedIsometric ↔ FreeOrbit`).
  - `FreeOrbit` modunda `ApplyOrbitDelta(dYaw, dPitch, dZoom)` (`Pitch` `[-75°, -20°]`, `Zoom` `[0.6, 1.8]` aralığına kırpılır).
  - Sıfırlama: `ResetToIsometric()` (`R` tuşu veya kamera sıfırla düğmesi).
- **Önerilen Stüdyo Arka Plan & Işık Paleti:**
  - Arka plan gradyanı: `#8EB9D9` → `#C8DFEE` (düz siyah yerine açık, yüksek kontrastlı gökyüzü/stüdyo tonu).
  - Ana güneş ışığı (Directional Light): sıcak gün ışığı, yumuşak gölgeler + hafif ambient/rim ışık.

---

## 3. Animasyonlar (`Issue #69`)
- **3D Zar Atma (`FDiceRollAnimState`):**
  - Sunucudan zar sonucu gelince `Start(ServerDie1, ServerDie2, 0.75f)` çağrılır; `bPlaying == true` iken yuvarlanma oynar, bitince kesin sunucu değerine oturur.
- **Seke Seke Piyon (`FPawnHopAnimState`):**
  - `StartHop(StartTile, Steps, 40, 0.16f, 32.0f)` sonrası her karede `Tick(DeltaSeconds)` çağrılır.
  - Piyon, `FromTile` → `ToTile` arasında `SegmentProgress` ile yatayda ve `ArcHeight` (`4*h*u*(1-u)`) ile dikeyde parabolik sıçrar. `bPassedStart == true` olduğunda kısa parlama/bildirim tetiklenir.
- **Kural:** Animasyonlar yalnızca görsel katmanda oynar; oyun durumunu ve in-flight kilidini etkilemez.

---

## 4. Kart Modalları, Bildirimler & `640×420` Düzeltmesi (`Issue #70`)
- **`BuildPropertyCardModel(...)`:** Satın alma (`Purchase`), bina yükseltme (`Upgrade`) ve satış/ipotek (`SellOrMortgage`) kartlarının tüm satırlarını (`Tiers[0..4]`), `bUnlocked` / `bIsCurrent` / `bIsNextUpgrade` işaretlerini ve düğme durumlarını üretir.
- **Önerilen Kart Paleti:** Çift katmanlı krem gövde `#FBF6EC`, üstte şehir renk şeridi + `X` kapatma düğmesi, seçili kademe vurgusu `#7CB342`, ana eylem düğmesi `#2196F3`.
- **Bildirimler:** `FEventCardModal` (Şans/Kamu Fonu ekran ortası kart) ve `FToastQueue` (en fazla `4` aktif bildirim, otomatik sönme).
- **`640×420` Oyun Sonu Notu (`Issue #66`):** Dar pencerede sonuç listesindeki 5. oyuncu satırının düğmenin altında kalmaması için liste dikey kaydırılabilir veya satır yüksekliği sıkıştırılabilir.
