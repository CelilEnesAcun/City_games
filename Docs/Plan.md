# City Games · Ekip planı

[Giriş ve kurulum](../README.md) · [Celil](Celil.md) · [Cüneyt](Cuneyt.md) · [Furkan](Furkan.md)

**Furkan [DX12 hatasını](Evidence/Win64-Paket-Kontrolu.md) araştıracak. Cüneyt, `main` üzerindeki `d17764e` sürümünde v0.7 Ubuntu doğrulamasını yapacak. Celil gerçek oturumları koordine edecek.** Ubuntu doğrulaması [Issue #82](https://github.com/CelilEnesAcun/City_games/issues/82) üzerinden takip ediliyor. Önceki çalışmalar [Cüneyt](Cuneyt.md) ve [Furkan](Furkan.md) sayfalarında kayıtlı.

## Güncel durum

- [x] Ortak kurallar ve sunum için [CU8](https://github.com/CelilEnesAcun/City_games/pull/4), [CU9](https://github.com/CelilEnesAcun/City_games/pull/6), [FU8](https://github.com/CelilEnesAcun/City_games/pull/2) ve [sınır düzeltmeleri](https://github.com/CelilEnesAcun/City_games/pull/11) birleşti.
- [x] [UE 5.6.1 projesi](https://github.com/CelilEnesAcun/City_games/pull/5), [oyun akışı](https://github.com/CelilEnesAcun/City_games/pull/12) ve [harita ile test kayıtları](https://github.com/CelilEnesAcun/City_games/pull/17) ana dalda.
- [x] Tekrar başlatma koruması, lobi değişiminde benzersiz piyonlar, kayıt karşılaştırma aracı ve kayıtları yeniden oynatan test bu dala eklendi.
- [x] Furkan UE 5.6.1 derlemesini ve 8/8 otomasyon sonucunu PR #21'e yazdı.
- [x] [PR #21](https://github.com/CelilEnesAcun/City_games/pull/21) paketleme düzeltmesi bu dala alındı. [Yayımlanmış pakette](Evidence/Win64-Paket-Kontrolu.md) yerel bağlantı ve grafik modları denendi.
- [x] v0.2 paketi doğrulandı. DX12 hatası iki bilgisayarda da tekrarlandı.
- [ ] DX12 sorununu ayrı dalda incele. LAN testinde DX11 kullan.
- [ ] [İki fiziksel PC testi](LanTesti.md) ve 4–5 oyunculu gerçek oturum için sonuç kaydet.

## Kabul ölçütleri

| Aşama | Ortak C++ ve testler | Unreal ve Windows | Beklenen sonuç |
| --- | --- | --- | --- |
| 0 · Birleştirme | Kuralları ve sunum verilerini Ubuntu'da birlikte sına | İki dal için PR aç, Windows ve Editor sonuçlarını ekle | Windows ve Ubuntu sonuçları aynı commit'e ait, Editor testi başarılı |
| 1 · Tahta | Kare merkezlerini ve ölçü sınırlarını doğrula | Tahta üreticisini, kamerayı, ışığı ve haritayı kur | Ölçü değişse de 36 normal kare ve 4 köşe görünür |
| 2 · Piyon | İndeks ve ortak merkez hesabını koru | Dünya konumu, piyon ve aynı karede çoklu yerleşimi bağla | 0, 1, 10 ve 39 doğru. Beş piyon ayırt edilebilir |
| 3 · Sıra | Geçerli sıra, zar ve tekrar isteklerini denetleyen kuralları geliştir | GameMode ve oyuncu komutlarını bağla, zar ve hareketi göster | Sıra dışı veya yinelenen istekler ikinci hareket üretmez |
| 4 · Ekonomi | Satın alma, kira ve bakiye kurallarını tek yerde yönet | Sunucu doğrulamasını, sahipliği ve arayüzü bağla | Tek ödeme yapılır ve kira doğru kişiye geçer |
| 5 · LAN | Durum kayıtlarını ve izin kontrollerini doğrula | Oturum, RPC, replication ve lobi akışını kur | İki ayrı PC'de tur, konum, para ve mülkler eşleşir |
| 6 · Sunum | Başarı, ret ve bağlantı durumu verilerini sağla | Menü, geri dönüş, animasyon ve bildirimleri tamamla | Hatalı bağlantıdan sonra yeniden katılım çalışır |
| 7 · Oyun sonu | Olay, kopma ve bitiş kurallarını gerçek kayıtla karşılaştır | Ayrılma ve sonuç ekranlarını bağla, LAN denemesini yürüt | 4–5 oyunculu oturumda sonuçlar tutarlı |

## Doğrulama

[52738f3](https://github.com/CelilEnesAcun/City_games/commit/52738f3) sürümündeki 16 bağımsız C++ testi Windows ve Ubuntu 26.04.1 üzerinde G++ 15.2.0 ile geçti. Ubuntu'da Python 3.14 ile beş LAN rapor testi de geçti. Bu sonuçlar Unreal otomasyon testlerini kapsamıyor.

Depo kökünde [C++ testlerini](Cuneyt.md) ve aşağıdaki kontrolleri çalıştır. Python 3 standart kütüphanesi yeterli.

```bash
python3 -B -m unittest discover -s Tests -p 'test_*.py'
python3 Scripts/compare_lan.py Docs/Evidence/cu10-lan-host-log.txt Docs/Evidence/cu10-lan-client-log.txt
```

[Önceki Unreal raporu](Evidence/FU1-FU7-Kabul-Raporu.md) iki sürecin aynı makinede çalıştığını belgeliyor. Gerçek LAN kabulünde aynı koddan üretilmiş paketleri kullan. Her sonuçta sürümü, beklenen ve gerçekleşen davranışı belirt. Kişisel bilgileri ve yerel derleme çıktılarını paylaşma.

Fiyatlar, ilk bakiye, özel olaylar ve bitiş koşulları şimdilik test değerleridir. Ekip, ilgili aşamaya gelince bu değerleri ve bağlantı kesilince uygulanacak kuralı netleştirir.
