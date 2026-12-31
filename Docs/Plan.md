# City Games · Ekip planı

[Giriş ve kurulum](../README.md) · [Celil](Celil.md) · [Cüneyt](Cuneyt.md) · [Furkan](Furkan.md)

**Cüneyt ve Furkan geliştirir. Celil inceler, testleri doğrular ve birleştirme kararını verir.** Hata düzeltmesi, test kodu ve uygulama değişiklikleri ilgili geliştiriciye döner.

## Güncel görev

Furkan, [Win64 paket teslimi](Win64Teslim.md) için `fix/lan-session-validation` dalını kullanacak. Celil sonuçları inceleyecek ve iki bilgisayardaki testi koordine edecek.

## Önceki görev dağılımı

| Sorumlu | İlk iş | Celil'e teslim |
| --- | --- | --- |
| [Cüneyt](Cuneyt.md) · Ubuntu | **CU8** · [PR #2'ye](https://github.com/CelilEnesAcun/City_games/pull/2) Ubuntu raporunu yaz ve [ortak düzeltmeleri PR #4'te doğrula](https://github.com/CelilEnesAcun/City_games/pull/4). | İki ayrı commit için ayrı test sonuçları |
| [Furkan](Furkan.md) · Windows | **FU8** · PR #2'de bakiye, kurucu, eşitlik ve kazanan mesajı bulgularını düzelt. | Regresyon testleri, son SHA ve Windows raporu |
| [Cüneyt](Cuneyt.md) · Ortak kurallar | **CU9** · Eşitlik örneklerini önce Furkan'a ilet. Para sınırları, Windows makroları, tekrarlı işlemler ve durum farklarını doğrula. | Ortak kural testleri ve gerekiyorsa ayrı düzeltme PR'ları |
| [Furkan](Furkan.md) · Unreal | **FU9** · [Unreal projesinde](https://github.com/CelilEnesAcun/City_games/pull/5) UE 5.6.1 derlemesini ve Editor testini başlat. | Ayrı PR, derleme günlüğü, Editor görüntüsü ve test sonucu |
| [Cüneyt](Cuneyt.md) · Kayıtlar | **CU10** · Furkan'dan gerçek Editor ve LAN kayıtları gelince karşılaştır. | İlk ayrışan tur veya eşleşme raporu |
| [Celil](Celil.md) · Denetim | **CE0** · PR'ları, ortak test sürümünü ve kabul kanıtlarını kontrol et. | Kabul kararı veya ilgili geliştiriciye geri bildirim |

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
3. CU8 ortak düzeltmelerini ayrı inceleyin. Kabul edilen ortak değişiklikleri Furkan PR #2 dalına alır. Cüneyt ve Furkan aynı son commit üzerinde tüm testleri tekrarlar. FU8 kabulünden sonra Furkan güncel `main`i Unreal dalına alıp FU9 kontrollerini tekrarlar.
4. Celil bir hatayı ilgili geliştiriciye geri gönderir. Düzeltme sonrasında başarısız olan test tekrarlanır. Kabul edilen değişiklikleri Celil `main`e birleştirir.
5. Sonraki aşamaya ortak kabul testi geçildiğinde başlanır. Aynı harita veya Blueprint'i tek kişi düzenler. Oyun durumunu sunucu belirler.

## Mevcut kayıtlar

- [x] [Furkan'ın ilk tahta taslağı](TahtaGorunumu.md) ve [PR #1](https://github.com/CelilEnesAcun/City_games/pull/1) birleşti.
- [x] Cüneyt'in yedi kural testi Windows MSVC ve WSL Ubuntu GCC ile geçti.
- [ ] FU8 ve CU8 için birleşik Windows ve Ubuntu sonuçları.
- [ ] UE 5.6.1 derlemesi ve Editor'de `CityGames.Shared.PurchaseAndRent` testi.
- [ ] İki fiziksel PC'de ağ testi ve 4–5 oyunculu oyun sonu denemesi.

Fiyatlar, ilk bakiye, özel olaylar ve bitiş koşulları şimdilik test değerleridir. Ekip, ilgili aşamaya gelince bu değerleri ve bağlantı kesilince uygulanacak kuralı netleştirir.
