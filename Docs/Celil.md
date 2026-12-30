# Celil · İnceleme ve kabul

[Ortak plan](Plan.md) · [Cüneyt](Cuneyt.md) · [Furkan](Furkan.md) · [Açık PR'lar](https://github.com/CelilEnesAcun/City_games/pulls)

**Sorumluluk** kapsamı belirlemek, teslimleri incelemek, testleri doğrulamak ve birleştirme kararı vermek. Uygulama ve hata düzeltmelerini Cüneyt ile Furkan üstlenir.

## CE0 · İlk inceleme

- [ ] Furkan'ın FU8 PR'ında güncel ortak kuralların korunduğunu ve yalnızca beklenen dosyaların değiştiğini kontrol et.
- [ ] Cüneyt'in CU8 Ubuntu raporu ile Furkan'ın Windows raporunda aynı commit'in test edildiğini doğrula. Başlangıçta yedi kural ve yedi sunum test dosyası bekleniyor.
- [ ] Hatalar kapanınca FU8'i birleştir. Furkan'dan Unreal dalını güncelleyip FU9 testini tekrarlamasını iste.
- [ ] FU9 için motor sürümünü, derleme sonucunu, Editor görüntüsünü ve satın alma/kira testini kontrol et. İkinci Windows bilgisayarında aynı sürümle açılışı doğrula veya beklemede bırak.
- [ ] Aşama 0 kabul sonucunu kaydet. Editor açılmadan tahta aşamasına onay verme.

## Sonraki incelemeler

[Ortak plandaki kabul ölçütlerini](Plan.md) kullan. Her PR için kapsamı ve test sonucunu birlikte kontrol et. LAN aşamasında iki ayrı PC'nin kayıtlarını iste. Oyun sonu için 4–5 oyunculu denemenin çıktısını incele.

| Bulgu | Düzeltme sorumlusu |
| --- | --- |
| Kare, zar, ekonomi, sıra, durum doğrulaması veya kayıt farkı | Cüneyt |
| Tahta, kamera, arayüz, motor derlemesi, bağlantı veya Unreal ağ kodu | Furkan |
| İki katmanın farklı sonuç üretmesi | Cüneyt örnek girdiyi ve beklenen sonucu belirler. Furkan Editor çıktısını karşılaştırır. |

## Geri bildirim biçimi

Her bulgu için görev kodunu, commit'i, tekrar adımlarını, beklenen sonucu, gerçekleşen sonucu ve sorumluyu yaz. Düzeltme sonrasında testi tekrar doğrula. Açık bir engel varsa birleştirmeyi beklet.
