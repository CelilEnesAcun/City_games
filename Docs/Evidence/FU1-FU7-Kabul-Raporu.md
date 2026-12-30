# FU1–FU7 Görsel, Harita, Loopback LAN ve CU10 Kabul Raporu

Ortak harita (`Content/Maps/CityBoardMap.umap`, Git LFS), canlı tahta/piyon/HUD bağlantıları, 6 adet Unreal Engine `5.6.1` ekran görüntüsü ve **CU10** karşılaştırma kayıtları bu raporda toplanmıştır.

## 1. Doğrulanan Test ve Derleme Sonuçları

- **Motor:** Unreal Engine `5.6.1` (`CL 44394996`) · **Derleyici:** Visual Studio 2022 Build Tools (`MSVC 14.38.33130`), Windows SDK `10.0.26100.0`
- **`CityGamesEditor` derlemesi (`Scripts/BuildEditor.cmd`):** `Result: Succeeded` (0 hata, 0 uyarı)
- **UE otomasyon testleri (`CityGamesTools.CreateBoardMap+CityGamesTools.ExportCu10Reports+CityGames`):** **`10/10 Result={Success}` (`EXIT CODE: 0`)**
  - `CityGames.FU1.BoardGeneratorBuildAndResize`
  - `CityGames.FU2.PawnPlacementAndMultiPawn`
  - `CityGames.FU3.TurnAuthorityAndWrapAround`
  - `CityGames.FU4.EconomyPurchaseAndRent`
  - `CityGames.FU5.LanSessionCapAndErrorRecovery`
  - `CityGames.FU6.HudLayoutAndDicePresentation`
  - `CityGames.FU7.FivePlayerEndGameAndDisconnectCleanup`
  - `CityGames.Shared.PurchaseAndRent`
  - `CityGamesTools.CreateBoardMap`
  - `CityGamesTools.ExportCu10Reports`
- **Standalone C++17 testleri (`g++ 16.2.0`, `-std=c++17 -Wall -Wextra -Wpedantic -Werror`):** **`15/15` geçti** (0 hata, 0 uyarı)
- **Git LFS kontrolü:** `Content/Maps/CityBoardMap.umap` → `filter: lfs`

## 2. Görsel Kanıtlar (`FU1`, `FU2`, `FU6`, `FU7`)

| Görev | Dosya | Doğrulanan içerik |
| --- | --- | --- |
| **FU1** | [fu1-editor-viewport.png](fu1-editor-viewport.png) | Unreal Editor `5.6.1` içinde `CityBoardMap` haritası ve `ABoardGenerator` |
| **FU1** | [fu1-board-1280x720.png](fu1-board-1280x720.png) | `1280×720` çözünürlükte 40 kare (36 normal + 3 köşe + `0 START`), köşe etiketleri ve çakışmayan HUD |
| **FU2** | [fu2-pawns-0-1-10-39.png](fu2-pawns-0-1-10-39.png) | `0, 1, 10, 39` numaralı karelerde yüzeyle sıfır oturan 4 farklı şekil/renk/etiketli piyon |
| **FU2** | [fu2-five-pawns-same-tile.png](fu2-five-pawns-same-tile.png) | Aynı karede (`10`) çakışmadan ve taşmadan duran 5 piyon (`P1`–`P5`) |
| **FU6** | [fu6-hud-1920x1080.png](fu6-hud-1920x1080.png) | `1920×1080` çözünürlükte HUD ve orta 9×9 güvenli alanda `SATIN ALMA TEKLIFI` penceresi |
| **FU7** | [fu7-endgame-5players.png](fu7-endgame-5players.png) | 5 oyunculu oyun sonu ekranı (`WinnerPlayerId=0`, `452/512`, `488/488`) ve sağ panel sıralama uyumu |

![FU1 Editor Viewport](fu1-editor-viewport.png)
![FU1 Board 1280x720](fu1-board-1280x720.png)
![FU2 Pawns on 0, 1, 10, 39](fu2-pawns-0-1-10-39.png)
![FU2 Five Pawns Same Tile](fu2-five-pawns-same-tile.png)
![FU6 HUD 1920x1080](fu6-hud-1920x1080.png)
![FU7 End Game 5 Players](fu7-endgame-5players.png)

## 3. CU10 Kayıtları ve Karşılaştırma

- **[cu10-board-and-pawns-report.txt](cu10-board-and-pawns-report.txt):** 40 karenin tamamının dünya koordinatları (`Tile 00–39`), `0/1/10/39` tek piyon ve `Tile 10` üzerinde 5 piyon koordinatları + `BottomZ = 20.00` doğrulaması.
- **[cu10-lan-host-log.txt](cu10-lan-host-log.txt)** ↔ **[cu10-lan-client-log.txt](cu10-lan-client-log.txt):** İki ayrı `UnrealEditor.exe` süreci (`127.0.0.1:7777` loopback UDP replikasyonu) üzerinde 3 deterministik tur (`500→440`, `452/488` kira, `39→0→1 +200` başlangıç ödülü → `652`). **Host ve Client kayıtları satır satır birebir aynıdır (`EXACT_MATCH`).**
  - *Gizlilik notu:* `Docs/Plan.md` uyarınca işletim sistemi makine adı (`DESKTOP-...`) oyuncu etiketleri `LanHost` ve `LanClient` olarak anonimleştirildi.
- **[cu10-5player-endgame-log.txt](cu10-5player-endgame-log.txt):** 5 oyunculu deterministik maç (satın alma, kira, `P4` kopması, `39→0→1` tur geçişi, 12. turda `MaxRoundsReached`) tam tur günlüğü ve `ACityHud` sıralaması.

## 4. Kalan Tek Manuel Adım: 2 Fiziksel Windows PC LAN Testi

Bu makinede tek fiziksel bilgisayar bulunduğundan loopback (`127.0.0.1`) 2-süreçli LAN doğrulaması tamamlandı. İkinci bir Windows PC ile fiziksel LAN testi için hazır betikler eklendi:

1. **PC 1 (Host):** `Scripts\HostLan.cmd` (port `7777` üzerinde `CityBoardMap?listen` açar ve yerel IPv4 adresini yazar)
2. **PC 2 (Client):** `Scripts\JoinLan.cmd <HostIP>`
3. İstemci bağlandıktan sonra Host konsolunda (`~`): `CityStartMatch 500 40`, ardından `CityRoll`, `CityBuy`, `CityPass`, sonunda her iki bilgisayarda `CityExportLog host.txt` / `CityExportLog client.txt` çalıştırılarak `Saved\CityGamesLogs\` altındaki kayıtlar Cüneyt'e ve test özeti Celil'e iletilebilir.
