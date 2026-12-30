# Furkan · Tahta görünümü, piyon ve arayüz

[Ortak plan](Plan.md) · [Celil](Celil.md) · [Cüneyt](Cuneyt.md)

İlk dalın `docs/board-view`. Çalışmanı Celil inceler. Sonraki her madde için ayrı bir dal ve Pull Request aç.

- [x] **FU0 · Görünüm taslağı ve Git LFS.** `Docs/TahtaGorunumu.md` içinde üstten kamera, dört köşenin görünürlüğü, piyonların ayırt edilmesi ve arayüz alanı için basit bir çizim veya metin taslağı hazırla. **Test** — Aşağıdaki komutta iki dosya türü için de `filter: lfs` görünmeli. [Ortak plandaki](Plan.md) komutlarla başlangıç dalını aç. CU0 testlerini Windows'ta G++ ile doğrula. `.uproject` eklendiğinde Windows'ta derle ve Editor açılışını CE0 incelemesine yaz.
- [ ] **FU1 · İlk ortak harita.** CE1 hazır olunca tahta aktörünü haritaya yerleştir. Kamera, ışık ve basit materyalleri ekle. **Test** — Dört köşe ve tüm kareler aynı anda görünür. Editor ve oyun görüntülerini incelemeye ekle.
- [ ] **FU2 · Piyon.** CE2 konum sorgusuyla basit bir Pawn'ı kare merkezine yerleştir. Oyuncular için farklı renk veya şekiller kullan. **Test** — 0, 1, 10 ve 39 numaralı karelerde piyon yüzeyin üstünde ve merkezde görünür.
- [ ] **FU3 · Zar ve sıra ekranı.** Sıradaki oyuncuyu göster, zar düğmesini oyuncunun yetkisine göre etkinleştir. Piyonu sunucunun belirlediği hedefe ilerlet. **Test** — Bekleyen oyuncunun düğmesi kapalıdır. 39'dan 1'e geçerken piyon 0 üzerinden ilerler.
- [ ] **FU4 · Ekonomi ekranı.** Bakiye, fiyat, kira ve satın alma penceresini ekle. Düğmeler yalnızca istek göndersin. **Test** — Başarılı alım, yetersiz bakiye ve kira sonrasında ekrandaki tutarlar sunucu durumuyla eşleşir.
- [ ] **FU5 · LAN ekranı.** CE5 oturum işlemlerine bağlanan oyun kurma, katılma ve oyuncu listesi ekranlarını hazırla. **Test** — İki bilgisayarda oyuncu adları ve aktif sıra aynı görünür. Başarısız bağlantıda anlaşılır mesaj gösterilir.
- [ ] **FU6 · Görsel iyileştirme.** Menüleri, zar sunumunu ve hareket animasyonlarını tamamla. **Test** — Zar yüzleri sunucunun sonucuyla eşleşir. 1280×720 ve 1920×1080 çözünürlüklerde düğmeler birbirini örtmez.
- [ ] **FU7 · Bitiş ekranı ve son test.** Oyun sonu, oyuncu ayrılması ve menüye dönüş ekranlarını bağla. **Test** — 4–5 oyuncuyla aynı sonucu görüntüle. Kopma sonrasında ekranda kullanılamayan bir düğme veya kapanmayan pencere kalmamalı.

## FU0 için PowerShell kontrolü

Proje klasöründe çalıştır. Örnek yolları diskte oluşturman gerekmez.

```powershell
git lfs version
git check-attr filter -- Content/Maps/Test.umap Content/Props/Test.uasset
```
