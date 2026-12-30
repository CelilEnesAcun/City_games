# Furkan · Windows, Unreal Engine ve sunum

[Ortak plan](Plan.md) · [Celil](Celil.md) · [Cüneyt](Cuneyt.md) · [Tahta taslağı](TahtaGorunumu.md)

**Sorumluluk** Windows derlemesi, Unreal projesi, tahta, piyonlar, arayüz ve ağ bağlantıları. Cüneyt ortak kuralları ve Ubuntu testlerini yürütür. Celil teslimleri inceler.

## FU8 · Mevcut sunum dalını incelemeye hazırla

- [ ] [Sunum dalındaki](https://github.com/CelilEnesAcun/City_games/tree/feat/fu1-fu7-presentation) yedi commit'i koru. Güncel `main`i bu dala al. Çakışma olursa ortak hesapları Cüneyt ile karşılaştır.
- [ ] Windows'ta yedi kural ve yedi sunum test dosyasını ayrı ayrı derle ve çalıştır. Hata varsa hangi dosyada ve hangi adımda oluştuğunu kaydet.
- [ ] [Sunum PR'ını aç](https://github.com/CelilEnesAcun/City_games/compare/main...feat/fu1-fu7-presentation). Açıklamaya test edilen commit'i, derleyici sürümünü ve sonuçları ekle. Cüneyt aynı commit'i Ubuntu'da sınasın. İncelemeyi Celil'den iste.
- [ ] Sunum hesaplarındaki düzeltmeleri kendi dalına gönder. Yeni commit oluştuğunda Cüneyt'e güncel sürümü bildir.

## FU9 · Unreal projesini çalıştır

FU8 incelemedeyken başlayabilirsin. İki işi ayrı PR'larda tut.

- [ ] **UE 5.6.1**, Visual Studio 2022 Build Tools 17.14, MSVC v143 x64/x86 ve Windows SDK 10.0.22621.0 kurulumunu doğrula. Projeyi başka sürüme dönüştürme.
- [ ] [Unreal dalındaki derleme rehberini](https://github.com/CelilEnesAcun/City_games/blob/setup/ue-project/README.md) izle. `CityGamesEditor` hedefini derle ve boş `Entry` haritasını aç. Proje, modül ve derleme sorunlarını sen üstleniyorsun.
- [ ] Editor'de `CityGames.Shared.PurchaseAndRent` testini çalıştır. Derleme, açılış ve test sonucunu ayrı yaz. Hata varsa ilk hata satırı ve tekrar adımlarını ekle.
- [ ] FU8 birleşince güncel `main`i `setup/ue-project` dalına al ve kontrolleri tekrarla. [Unreal PR'ına](https://github.com/CelilEnesAcun/City_games/compare/main...setup/ue-project) son commit'i, Editor görüntüsünü ve test sonucunu ekle. Yerel derleme çıktılarını gönderme.

## Unreal geliştirme sırası

FU0 taslağı [PR #1](https://github.com/CelilEnesAcun/City_games/pull/1) ile birleşti. FU1–FU7 için mevcut C++ sunum hesaplarını kullan. Aşağıdaki maddelerin kabulü çalışan Editor veya LAN görüntüsü gerektirir.

- [ ] **FU1 · Tahta** — `ABoardGenerator` içinde ortak köke bağlı taban, normal kareler ve köşeleri oluştur. Kamera, ışık ve materyalleri yerleştir. Ölçü değişince 36 normal ve 4 köşe kalmalı.
- [ ] **FU2 · Piyonlar** — Mantıksal indeksi dünya koordinatına bağla. 0, 1, 10 ve 39 numaralı kareler ile aynı karede beş piyonu göster.
- [ ] **FU3 · Tur** — GameMode ve PlayerController üzerinden sunucuya istek gönder. Cüneyt'in doğrulamalarını kullan. 39 → 0 → 1 hareketini ve sıra dışı isteğin reddini göster.
- [ ] **FU4 · Ekonomi** — Satın alma, kira, sahiplik ve bakiyeyi sunucu sonucuna bağla. Tekrarlanan isteğin ikinci kez para düşürmediğini göster.
- [ ] **FU5 · LAN** — Oturum açma, katılma, beş oyuncu sınırı, RPC ve durum paylaşımını uygula. İki ayrı bilgisayardan aynı tura ait kayıtları Cüneyt'e ilet.
- [ ] **FU6 · Menü ve sunum** — Yeniden bağlanmayı, zar sonucunu ve ekran yerleşimini 1280×720 ve 1920×1080 çözünürlükte doğrula.
- [ ] **FU7 · Bitiş** — Bağlantı kesilmesi ve sonuç ekranını bağla. 4–5 oyunculu oturumun kayıtlarını Cüneyt'e, test özetini Celil'e ilet.

## FU0 için PowerShell kontrolü

Proje klasöründe çalıştır. Örnek yolları diskte oluşturman gerekmez.

```powershell
git lfs version
git check-attr filter -- Content/Maps/Test.umap Content/Props/Test.uasset
```
