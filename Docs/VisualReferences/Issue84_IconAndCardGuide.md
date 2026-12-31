# Issue #84 — Tahta Kare İkon Seti, Şans/Topluluk Kart Görselleri & Orta Alan Amblemi

Bu rehber, **Business Tour** ve **Monopoly Plus / Monopoly 2024** oyun içi görsel referansları doğrultusunda üretilen **20 adet `512×512` şeffaf RGBA PNG** varlığını ve renk paleti sözleşmesini belgeler.

- **Ham Yüksek Çözünürlüklü Paket & Kontakt Sayfası (Git Pre-release):** [`art-board-icons-v1`](https://github.com/CelilEnesAcun/City_games/releases/tag/art-board-icons-v1)
- **Oyun İçi Optimize PNG Dizinleri:**
  - `Content/UI/BoardIcons/` (**10** özel & köşe kare ikonu)
  - `Content/UI/Icons/` (**10** yeni kart/etki/amblem/zar ikonu + Issue #67'den gelen mevcut 13 ikon)

---

## 1. Araştırma Özeti (Business Tour & Monopoly Plus / 2024)
- **İzometrik Kare Okunabilirliği:** Köşe ve özel kare ikonları sade, kalın koyu dış konturlu ve yüksek doygunluklu seçilir; kamera `~40°` eğimli izometrik açıda uzaklaştığında bile havalimanı uçağı, `?` şans işareti, hazine sandığı, terazi/elmas ve hapishane parmaklıkları anında ayırt edilir.
- **Şans vs Topluluk Kasası Kontrastı:** İki deste zıt sıcak/soğuk paletle ayrılır:
  - **Şans Kartı (Chance):** Turuncu–Altın (`#F59826` → `#D45410`, altın çerçeve `#FCD66C`).
  - **Topluluk Kasası (Community Chest):** Kraliyet Mavisi–Altın (`#1E448A` → `#0F2654`, altın çerçeve `#FCD66C`).
- **Orta Alan Kompozisyonu:** 9×9 orta alanda diyagonal yerleşmiş iki kart destesi (Şans & Topluluk) ortadaki zar atma alanını kapatmayacak şekilde köşelere konumlanır; merkezde **`CITY GAMES`** arması yer alır.
- **Kart Modalları (`#85`):** Çift katmanlı krem gövde (`#FBF6EC`), üstte deste/grup renk şeridi + amblem, alt bölümde net etki rozeti (`+Para`, `-Para`, `Hareket`, `Hapis`).

---

## 2. Dosya Envanteri (`512×512` RGBA, Şeffaf Arka Plan)

### A. Özel & Köşe Kare İkonları (`Content/UI/BoardIcons/`)
| Dosya | Kullanılan Kare(ler) | Renk / Tema |
| :--- | :--- | :--- |
| `icon_tile_start.png` | `#0 START` | Kızıl-Altın ileri ok + yıldız |
| `icon_tile_airport.png` | `#5, #15, #25, #35` Havalimanı | Lacivert-Turkuaz kalkış uçağı |
| `icon_tile_beach.png` | `#12, #28` Plaj / Tatil | Mercan şemsiye, güneş, palmiye, dalga |
| `icon_tile_chance.png` | `#7, #22, #36` Şans | Turuncu-Altın 3D `?` ve kıvılcımlar |
| `icon_tile_community.png` | `#2, #17, #33` Topluluk Kasası | Açık ahşap/altın hazine sandığı |
| `icon_tile_tax_income.png` | `#4` Gelir Vergisi | Altın terazi + coin + `%` rozeti |
| `icon_tile_tax_luxury.png` | `#38` Lüks Vergisi | Mavi elmas yüzük + altın taç |
| `icon_tile_jail.png` | `#10` Hapishane | Demir parmaklık + kehribar çerçeve |
| `icon_tile_freeparking.png` | `#20` Ücretsiz Park | Kırmızı oyuncak araba + mavi `P` |
| `icon_tile_gotojail.png` | `#30` Hapishaneye Git | Polis rozeti, siren ve kelepçe |

### B. Kart, Etki Rozeti, Orta Alan & Zar Bildirimi İkonları (`Content/UI/Icons/`)
| Dosya | Kullanım |
| :--- | :--- |
| `icon_card_chance_emblem.png` | Şans Kartı modal üst amblemi (`#85`) |
| `icon_card_community_emblem.png` | Topluluk Kasası modal üst amblemi (`#85`) |
| `icon_card_chance_back.png` | Orta alan 3D Şans destesi arka yüz deseni (`#89`) |
| `icon_card_community_back.png` | Orta alan 3D Topluluk Kasası destesi arka yüz deseni (`#89`) |
| `icon_effect_cash_gain.png` | Kart etki rozeti: **+Para** (`#85`) |
| `icon_effect_cash_loss.png` | Kart etki rozeti: **−Para** (`#85`) |
| `icon_effect_move.png` | Kart etki rozeti: **Hareket** (`#85`) |
| `icon_effect_jail.png` | Kart etki rozeti: **Hapis** (`#85`) |
| `icon_board_center_emblem.png` | Tahta 9×9 orta alan `CITY GAMES` amblemi (`#89`) |
| `icon_prompt_roll_dice.png` | `"Sıra Sende — Zarını At"` bildirim kartı zar ikonu (`#88`) |

---

## 3. Renk Paleti Sözleşmesi (`Shared/CityTileData.h` ile Uyumlu)
| Öğe | Hex |
| :--- | :--- |
| Şans Kartı Vurgusu | `#F59826` (koyu: `#D45410`) |
| Topluluk Kasası Vurgusu | `#1E448A` (koyu: `#0F2654`) |
| Kart Krem Gövde | `#FBF6EC` |
| Başlangıç (`START`) | `#2E9E5C` |
| +Para / Yükseltme Onayı | `#228E52` / `#7CB342` |
| −Para / Ceza / Vergi | `#D32F2F` |
| Hareket / Ana Eylem | `#2196F3` |
| Altın Çerçeve / Vurgu | `#F4C64C` |

---

## 4. Kullanım Notları (`Celil #85/#88` & `Cüneyt #89`)
- Tüm dosyalar **gerçek `512×512` 32-bit RGBA PNG** formatındadır (Git LFS stub değildir, şeffaf arka plan doğrulanmıştır).
- **Slate / HUD (`#85`, `#88`):** `FSlateImageBrush` veya UE Texture2D (`TextureGroup = UI`, `sRGB = true`, `Compression = UserInterface2D`) olarak doğrudan bağlanabilir.
- **3D Tahta (`#89`):** `Shared/CityTileData.h::BuildBoardSurfaceSpecs()` içindeki `EBoardTileIconKind` değerleri bu ikon adlarıyla bire bir eşleşir.
