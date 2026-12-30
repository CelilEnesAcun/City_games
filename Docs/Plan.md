# City Games · Ekip planı

[Giriş ve kurulum](../README.md) · [Celil](Celil.md) · [Cüneyt](Cuneyt.md) · [Furkan](Furkan.md)

**Cüneyt ve Furkan geliştirir. Celil inceler, testleri doğrular ve birleştirme kararını verir.** Hata düzeltmesi, test kodu ve uygulama değişiklikleri ilgili geliştiriciye döner.

## Şimdi yapılacaklar

| Sorumlu | İlk iş | Celil'e teslim |
| --- | --- | --- |
| [Furkan](Furkan.md) · Windows | **FU8** · [Sunum dalını](https://github.com/CelilEnesAcun/City_games/tree/feat/fu1-fu7-presentation) güncel `main` ile eşitle ve `main` hedefli PR aç. | İncelenecek commit, Windows test özeti ve açık sorunlar |
| [Cüneyt](Cuneyt.md) · Ubuntu | **CU8** · Ortak kuralları ve sunum kodunu aynı sürümde test et. Furkan'ın son commit'i ile sonuçları eşleştir. | PR'da Ubuntu sonuçları ve varsa tekrarlanabilir hata örnekleri |
| [Furkan](Furkan.md) · Windows | **FU9** · [Unreal dalında](https://github.com/CelilEnesAcun/City_games/tree/setup/ue-project) UE 5.6.1 derlemesini ve Editor testini yap. FU8 incelemesi sürerken başlayabilirsin. | Ayrı bir PR'da derleme günlüğü, Editor görüntüsü ve test sonucu |
| [Celil](Celil.md) · Denetim | **CE0** · İki PR'ı ayrı incele. Her testin incelenen commit'e ait olduğunu doğrula. | Kabul veya sorumluya atanmış düzeltme listesi |

**İlk hedef** oyun kurallarının ve sunum hesaplarının aynı sürümde çalışması, ardından Unreal Editor'de satın alma ve kiranın doğrulanması. Mevcut dala eklenen C++ ekran hesapları için Editor görüntüsü ve gerçek LAN testi ayrıca gerekir.

## Görev paylaşımı ve kabul ölçütleri

| Aşama | Cüneyt · Ortak C++ ve testler | Furkan · Unreal ve Windows | Celil'in doğrulayacağı sonuç |
| --- | --- | --- | --- |
| 0 · Birleştirme | Kuralları ve sunum verilerini Ubuntu'da birlikte sına | İki dal için PR aç, Windows ve Editor sonuçlarını ekle | Windows ve Ubuntu sonuçları aynı commit'e ait, Editor testi başarılı |
| 1 · Tahta | Kare merkezlerini ve ölçü sınırlarını doğrula | Tahta üreticisini, kamerayı, ışığı ve haritayı kur | Ölçü değişse de 36 normal kare ve 4 köşe görünür |
| 2 · Piyon | İndeks ve ortak merkez hesabını koru | Dünya konumu, piyon ve aynı karede çoklu yerleşimi bağla | 0, 1, 10 ve 39 doğru. Beş piyon ayırt edilebilir |
| 3 · Sıra | Geçerli sıra, zar ve tekrar isteklerini denetleyen kuralları geliştir | GameMode ve oyuncu komutlarını bağla, zar ve hareketi göster | Sıra dışı veya yinelenen istekler ikinci hareket üretmez |
| 4 · Ekonomi | Satın alma, kira ve bakiye kurallarını tek yerde yönet | Sunucu doğrulamasını, sahipliği ve arayüzü bağla | Tek ödeme yapılır ve kira doğru kişiye geçer |
| 5 · LAN | Durum kayıtlarını ve izin kontrollerini doğrula | Oturum, RPC, replication ve lobi akışını kur | İki ayrı PC'de tur, konum, para ve mülkler eşleşir |
| 6 · Sunum | Başarı, ret ve bağlantı durumu verilerini sağla | Menü, geri dönüş, animasyon ve bildirimleri tamamla | Hatalı bağlantıdan sonra yeniden katılım çalışır |
| 7 · Oyun sonu | Olay, kopma ve bitiş kurallarını gerçek kayıtla karşılaştır | Ayrılma ve sonuç ekranlarını bağla, LAN denemesini yürüt | 4–5 oyunculu oturumda sonuçlar tutarlı |

## İnceleme ve birleştirme

1. Furkan kendi sunum dalını ve Unreal dalını ayrı tutar. Cüneyt inceleme için aynı commit'i kullanır. Gerekli düzeltmeleri dosyanın sorumlusu kendi dalında yapar.
2. PR açıklamasına görev kodunu, commit'i, çalıştırılan testleri, beklenen ve gözlenen sonucu yazın. Yapılmayan testi açık bırakın. İstemci verilerinde kişisel bilgileri paylaşmayın.
3. Önce FU8 ve CU8 birlikte incelenir. Sunum PR'ı birleştikten sonra Furkan güncel `main`i Unreal dalına alır, derlemeyi ve Editor testini tekrarlar. Celil son sürümü kontrol eder.
4. Celil bir hatayı ilgili geliştiriciye geri gönderir. Düzeltme sonrasında başarısız olan test tekrarlanır. Kabul edilen değişiklikleri Celil `main`e birleştirir.
5. Sonraki aşamaya ortak kabul testi geçildiğinde başlanır. Aynı harita veya Blueprint'i tek kişi düzenler. Oyun durumunu sunucu belirler.

## Mevcut kayıtlar

- [x] [Furkan'ın ilk tahta taslağı](TahtaGorunumu.md) ve [PR #1](https://github.com/CelilEnesAcun/City_games/pull/1) birleşti.
- [x] Cüneyt'in yedi kural testi Windows MSVC ve WSL Ubuntu GCC ile geçti.
- [ ] FU8 ve CU8 için birleşik Windows ve Ubuntu sonuçları.
- [ ] UE 5.6.1 derlemesi ve Editor'de `CityGames.Shared.PurchaseAndRent` testi.
- [ ] İki fiziksel PC'de ağ testi ve 4–5 oyunculu oyun sonu denemesi.

Fiyatlar, ilk bakiye, özel olaylar ve bitiş koşulları şimdilik test değerleridir. Ekip, ilgili aşamaya gelince bu değerleri ve bağlantı kesilince uygulanacak kuralı netleştirir.
