# Cüneyt · Oyun verileri, kurallar ve testler

[Ortak plan](Plan.md) · [Celil](Celil.md) · [Furkan](Furkan.md)

İlk dalın `docs/build-check`. Çalışmanı Furkan inceler. Sonraki her madde için ayrı bir dal ve Pull Request aç.

- [ ] **CU0 · Derleme kontrol listesi.** UE5, MSVC ve Windows SDK kurulumunu kontrol et. `Docs/Derleme.md` içinde sürüm, proje dosyası, derleme, Editor açılışı ve hata kaydı için kontrol listesi hazırla. **Test** — Furkan adımları kendi bilgisayarında takip edebilsin. Celil'in CE0 dalı hazır olunca [ortak plandaki](Plan.md) komutlarla derle, sonucu CE0 incelemesine yaz.
- [ ] **CU1 · Tahta için test örnekleri.** Celil'in sınıfına dokunmadan `Docs/TahtaTestleri.md` içinde 40 benzersiz indeks, 4 köşe, ölçü değişimi ve yeniden oluşturma kontrollerini yaz. CE1 incelemesinde uygula. **Test** — İkinci oluşturma sonrasında 80 kare üretilmesi gibi bir hatayı hangi adımın yakalayacağı açık olsun.
- [ ] **CU2 · Kare verisi.** `ETileType`, `FBoardTileData` ve veri kaynağını ekle. Özgün geçici adlarla 0–39 aralığını tanımla. **Test** — Eksik ve tekrarlanan indeksler doğrulamadan geçmez. Doğru liste 40 kayıt içerir.
- [ ] **CU3 · Zar ve rota hesabı.** İki zarın geçerliliğini, toplamını ve dairesel ilerlemeyi test edilebilir fonksiyonlara ayır. Zar üretimini Celil'in sunucu akışı çağırır. **Test** — 1+1 sonucu 2, 6+6 sonucu 12 olur. 39'dan 2 adım ilerleyince 1'e varılır. 0 ve 7 zar yüzü olarak reddedilir.
- [ ] **CU4 · Ekonomi kuralları.** Ekipçe belirlenen fiyat ve kira verilerini kullan. Satın alınabilirlik, yeterli bakiye, sahiplik ve kira hesabını yaz. **Test** — Yetersiz bakiye, ikinci satın alma ve kendi mülküne gelme durumlarını dene. Kira aktarımında iki oyuncunun toplam parası değişmemeli.
- [ ] **CU5 · Ağ tutarlılığı testi.** İki bilgisayar için tur, zar, indeks, para ve mülk sahibi karşılaştırması hazırla. **Test** — Bir satın alma ve kira sonrasında tüm değerler eşleşir. Sırası olmayan oyuncunun isteği hiçbir değeri değiştirmez.
- [ ] **CU6 · Oyuncuya gösterilecek veriler.** Satın alma, kira ve reddedilen işlemler için sonuç türlerini ve örnek test verilerini Furkan ile belirle. **Test** — Başarı ve ret durumlarında arayüzün ihtiyaç duyduğu değerler eksiksizdir.
- [ ] **CU7 · Özel olaylar ve sonuç.** Ekibin seçtiği özgün şehir olaylarını ve oyun sonu koşullarını küçük görevler halinde uygula. **Test** — Her kural için normal ve sınır durumlarını çalıştır. 4–5 oyunculu son testte sonuçları kaydet.
