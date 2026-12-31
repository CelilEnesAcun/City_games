# Furkan · Windows, Unreal Engine ve sunum

[Ortak plan](Plan.md) · [Celil](Celil.md) · [Cüneyt](Cuneyt.md) · [Tahta taslağı](TahtaGorunumu.md)

**Sorumluluk** Windows derlemesi, Unreal projesi, tahta, piyonlar, arayüz ve ağ bağlantıları. Cüneyt ortak kuralları ve Ubuntu testlerini yürütür. Celil teslimleri inceler.

## Güncel görev

[UE 5.6.1 ile güncel LAN dalını derle, Win64 paketini test et ve sonuçları PR #21'e yaz.](Win64Teslim.md)

## FU8 · PR #2 için düzeltmeler

[FurkanS19](https://github.com/FurkanS19) · [PR #2](https://github.com/CelilEnesAcun/City_games/pull/2) açık. Aynı PR ve `feat/fu1-fu7-presentation` dalı üzerinden devam et. Cüneyt ortak kuralları, sen arayüzü ve Windows doğrulamasını üstleniyorsun.

- [x] Sunum kodunu ve testlerini gönder. `6da1f43` için Windows'ta G++ 16.2.0 ile 14/14 ve sıfır uyarı bildirildi.
- [x] **FU4 · Kısmi bakiye güncellemesi.** `ApplyServerEconomyUpdate` içinde ana oyuncu 99 listede yokken karşı taraf geçerli olsun. Hiçbir bakiye, mülk sayısı, açık teklif veya bildirim değişmemeli. Geçerli kira işleminde iki bakiye de güncellenmeli.
- [x] **FU5 · Kurucu kontrolü.** İki istemcide aynı oyuncu listesini kullanıp yalnızca `bIsHost` değerlerini değiştir. `AreClientLobbyViewsConsistent` farkı yakalamalı. Geçerli listede yalnızca bağlı kurucunun oyunu başlatabildiğini göster.
- [x] **FU7 · Eşit servet.** Cüneyt'in [CU9 örneklerini](Cuneyt.md) kullan. Oyuncu sırası değiştiğinde sonuç ekranı sunucudan farklı bir kazanan seçmemeli. Eşitlik kuralını iki yerde ayrı ayrı belirleme. CU8 ile gelen 64 bit servet hesabını, toplamı 32 bit sınırını geçen bir oyuncuyla da karşılaştır.
- [x] **FU7 · Kazanan yok.** Herkes iflas ettiğinde veya ayrıldığında `WinnerPlayerId == -1` ise kazanan ilan etme. Kurucu koptuğunda bağlantı mesajını koru. İki durumun metnini de test et.
- [x] Her düzeltme için ilgili sunum testine bir örnek ekle. CU8 ortak düzeltmeleri kabul edilince güncel `main`i dalına al. Windows'ta tüm testleri ve `min`/`max` makro kontrolünü tekrarla. Son SHA, derleyici, geçen/toplam ve uyarı sayısını PR #2'ye yaz. Aynı SHA'yı Ubuntu'da doğrulaması için @cuneyt-g13'e ilet.

## FU9 · Unreal projesini çalıştır

FU8 incelemedeyken başlayabilirsin. İki işi ayrı PR'larda tut.

- [x] **UE 5.6.1**, Visual Studio 2022 Build Tools 17.14, MSVC v143 x64/x86 ve Windows SDK 10.0.22621.0 kurulumunu doğrula. Projeyi başka sürüme dönüştürme.
- [x] [Unreal dalındaki derleme rehberini](https://github.com/CelilEnesAcun/City_games/blob/73e58505b02e0769430997b3977c33e9df1e2220/README.md) izle. `CityGamesEditor` hedefini derle ve boş `Entry` haritasını aç. Proje, modül ve derleme sorunlarını sen üstleniyorsun.
- [x] Editor'de `CityGames.Shared.PurchaseAndRent` testini çalıştır. Derleme, açılış ve test sonucunu ayrı yaz. Hata varsa ilk hata satırı ve tekrar adımlarını ekle.
- [x] FU8 birleşince güncel `main`i `setup/ue-project` dalına al ve kontrolleri tekrarla. [Unreal PR'ına](https://github.com/CelilEnesAcun/City_games/pull/5) son commit'i, Editor görüntüsünü ve test sonucunu ekle. Yerel derleme çıktılarını gönderme.

## Unreal geliştirme sırası

FU0 taslağı [PR #1](https://github.com/CelilEnesAcun/City_games/pull/1) ile birleşti. FU1–FU7 için mevcut C++ sunum hesaplarını kullan. Aşağıdaki maddelerin kabulü çalışan Editor veya LAN görüntüsü gerektirir.

- [x] **FU1 · Tahta** — `ABoardGenerator` içinde ortak köke bağlı taban, normal kareler ve köşeleri oluştur. Kamera, ışık ve materyalleri yerleştir. Ölçü değişince 36 normal ve 4 köşe kalmalı. (`Content/Maps/CityBoardMap.umap` + [kanıt raporu](Evidence/FU1-FU7-Kabul-Raporu.md))
- [x] **FU2 · Piyonlar** — Mantıksal indeksi dünya koordinatına bağla. 0, 1, 10 ve 39 numaralı kareler ile aynı karede beş piyonu göster. ([kanıt raporu](Evidence/FU1-FU7-Kabul-Raporu.md))
- [x] **FU3 · Tur** — GameMode ve PlayerController üzerinden sunucuya istek gönder. Cüneyt'in doğrulamalarını kullan. 39 → 0 → 1 hareketini ve sıra dışı isteğin reddini göster. (`CityGames.FU3.TurnAuthorityAndWrapAround` + CU10 kayıtları)
- [x] **FU4 · Ekonomi** — Satın alma, kira, sahiplik ve bakiyeyi sunucu sonucuna bağla. Tekrarlanan isteğin ikinci kez para düşürmediğini göster. (`CityGames.FU4.EconomyPurchaseAndRent` + CU10 kayıtları)
- [ ] **FU5 · LAN** — Oturum açma, katılma, beş oyuncu sınırı, RPC ve durum paylaşımını uygula. İki ayrı bilgisayardan aynı tura ait kayıtları Cüneyt'e ilet. *(Tek PC loopback `127.0.0.1:7777` `EXACT_MATCH` tamamlandı; **2 fiziksel Windows PC** testi `Scripts/HostLan.cmd` ve `Scripts/JoinLan.cmd` ile hazır.)*
- [x] **FU6 · Menü ve sunum** — Yeniden bağlanmayı, zar sonucunu ve ekran yerleşimini 1280×720 ve 1920×1080 çözünürlükte doğrula. ([kanıt raporu](Evidence/FU1-FU7-Kabul-Raporu.md))
- [ ] **FU7 · Bitiş** — Bağlantı kesilmesi ve sonuç ekranını bağla. 4–5 oyunculu oturumun kayıtlarını Cüneyt'e, test özetini Celil'e ilet. *(5 oyunculu ekran görüntüsü ve [CU10 raporu](Evidence/cu10-5player-endgame-log.txt) eklendi; 2 fiziksel PC oturum kaydı bekleniyor.)*

## FU0 için PowerShell kontrolü

Proje klasöründe çalıştır. Örnek yolları diskte oluşturman gerekmez.

```powershell
git lfs version
git check-attr filter -- Content/Maps/Test.umap Content/Props/Test.uasset
```
