# Tahta Görünümü ve Arayüz Taslağı

[Ortak plan](Plan.md) · [Furkan](Furkan.md) · [Celil](Celil.md) · [Cüneyt](Cuneyt.md)

Bu belge, `FU0` görevi kapsamında hazırlanan tahta görünümü, kamera kadrajı, arayüz (HUD) yerleşimi, piyon ayırt etme kuralları ve görsel kabul listesini tanımlar. Koordinat ve indeks kuralları [Shared/CityRoute.h](../Shared/CityRoute.h) dosyasıyla birebir uyumludur.

## 1. Amaç ve koordinat uyumu

- **Izgara boyutu:** `GridWidth = 11`, `EdgeLength = 10`, `TileCount = 40`.
- **Kare dağılımı:** 4 köşe (`0, 10, 20, 30`) ve her kenarda 9'ar adet olmak üzere 36 normal kare (`1–9`, `11–19`, `21–29`, `31–39`).
- **Başlangıç ve eksenler:** `(0, 0)` sol üst köşedir. `X` sağa (`0→10`), `Y` aşağı (`0→10`) artar.
- **İlerleyiş yönü:** Saat yönünde kapalı rota. Her kenar kendi başlangıç köşesine sahiptir ve bir sonraki köşe yeni kenarı başlatır.

| Kenar | İndeks aralığı | Başlangıç → Bitiş (X, Y) | Yön |
| --- | --- | --- | --- |
| Üst | `0–9` | `(0, 0)` → `(9, 0)` | Sağa (`→`) |
| Sağ | `10–19` | `(10, 0)` → `(10, 9)` | Aşağı (`↓`) |
| Alt | `20–29` | `(10, 10)` → `(1, 10)` | Sola (`←`) |
| Sol | `30–39` | `(0, 10)` → `(0, 1)` | Yukarı (`↑`) |

- **Köşe kapanışı:** `39` numaralı kare `(0, 1)` ile `0` numaralı kare `(0, 0)` komşudur; rota `39 → 0` geçişiyle tek adımda kapanır.
- **Tek kaynak:** Ekranda gösterilen tüm konumlar sunucudaki mantıksal kare indeksinden (`0–39`) ve `CE2` konum sorgusundan üretilir; arayüz kendi konum hesabını tutmaz.

## 2. Üstten kamera ve kadraj

- **Kamera açısı:** Tahta merkezine (`X = 5`, `Y = 5` karşılığı dünya noktası) bakan sabit üstten veya hafif eğimli (önerilen başlangıç: `65°–75°` dikey eğim) kamera kullanılır. Köşelerdeki ve uzak kenardaki kare adlarının perspektif nedeniyle daralmaması için dik açı (`90°`) ile de karşılaştırılır.
- **Tam görünürlük:** 4 köşe (`0, 10, 20, 30`) ve 40 karenin tamamı aynı anda, kesilmeden tek ekranda görünür.
- **16:9 güvenli kadraj:** Hem `1280×720` hem `1920×1080` çözünürlüklerde aynı 16:9 görünüm oranı korunur.
  - Tahtanın dış kenarı ile ekran sınırları arasında her yönde en az `%4–%6` dikey güvenli boşluk bırakılır.
  - Yatayda tahta kare olarak ortalanır; sol ve sağda kalan doğal 16:9 boşluklar arayüz panellerine ayrılır (`FU1` ve `FU6` ile uyumlu).
  - Görsel öğeler sabit piksel yerine DPI/çözünürlük ölçekli ankrajlarla yerleştirilir.
- **Aydınlatma ve kontrast (FU1):** Köşeler, normal kareler ve taban ayrı temel materyallerle birbirinden net biçimde ayrılır. Sert gölgeler kare indekslerini veya piyonları gizlemeyecek şekilde yumuşak yönlü ışık ve doldurma ışığı kullanılır.

## 3. Tahta ve arayüz (HUD) yerleşim taslağı

Aşağıdaki taslak `16:9` ekranda 11×11 tahta, 4 köşe indeksi ve çevresindeki HUD bölgelerinin ilişkisini gösterir (`39 → 0 → 1` geçişi sol üst köşededir):

```text
+------------------------+  +--------------------------------+  +------------------------+
| AKTİF TUR (FU3)        |  |   →  →  →  Üst Kenar  →  →  →  |  | OYUNCULAR (FU4, FU5)   |
| Sıra: [P1] Adı         |  +--+--+--+--+--+--+--+--+--+--+--+  | 4–5 oyuncunun özeti:   |
| Durum: Zar bekleniyor  |  | 0| 1| 2| 3| 4| 5| 6| 7| 8| 9|10|  | • [●] P1  Bakiye  Mülk |
|                        |  +--+--+--+--+--+--+--+--+--+--+--+  | • [■] P2  Bakiye  Mülk |
|                        |  |39|                          |11|  | • [▲] P3  Bakiye  Mülk |
|                        |  +--+ ORTA ALAN (9×9 iç hücre) +--+  | • [◆] P4  Bakiye  Mülk |
|                        |  |38|    (40 kare dışı)        |12|  | • [★] P5  Bakiye  Mülk |
|                        |  +--+                          +--+  |                        |
|                        |  |37|  [ Zar Sonucu / Bilgi ]  |13|  |                        |
|                        |  +--+                          +--+  +------------------------+
|                        |  |36|  [ Satın Alma / Kira  ]  |14|
|                        |  +--+  [   Onay Penceresi   ]  +--+
|                        |  |35|  [    (FU3 / FU4)     ]  |15|
|                        |  +--+                          +--+
+------------------------+  |34|  (Sadece gerektiğinde    |16|
| EYLEM / ZAR (FU3)      |  +--+         açılır)          +--+
| [   ZAR AT   ]         |  |33|                          |17|
|                        |  +--+                          +--+
| Yetkili oyuncu: aktif  |  |32|                          |18|
| Bekleyen oyuncu: pasif |  +--+                          +--+
|                        |  |31|                          |19|
| [Sunucu mesajı / hata] |  +--+--+--+--+--+--+--+--+--+--+--+
|                        |  |30|29|28|27|26|25|24|23|22|21|20|
+------------------------+  +--+--+--+--+--+--+--+--+--+--+--+
                              ←  ←  ←  Alt Kenar  ←  ←  ←
```

- **Sol üst bölge — Aktif tur ve sıradaki oyuncu (`FU3`):** Sıradaki oyuncunun rengi, kısa etiketi, adı ve tur durumu burada gösterilir.
- **Sol alt bölge — Zar atma ve eylem düğmesi (`FU3`):** Düğme yalnızca sırası gelen oyuncunun istemcisinde etkindir; bekleyen oyuncularda kapalı (pasif) görünür ve görsel olarak ayırt edilir.
- **Sağ bölge — Oyuncu listesi, bakiye ve sahiplik özeti (`FU4`, `FU5`):** 4–5 oyuncunun tamamı kaydırma gerektirmeden tek bakışta görünür. Her satırda piyon sembolü/rengi, ad, güncel bakiye ve sahip olunan mülk sayısı yer alır. Aktif oyuncu satırı vurgulanır.
- **Tahta orta alanı — Geçici pencereler (`FU3`, `FU4`):** Zar sonucu ve satın alma/kira onay penceresi yalnızca tahtanın iç boşluğunda (9×9 hücrelik merkez alanda) açılır. Düğmeler doğrudan işlem yapmaz; yalnızca sunucuya istek gönderir.
- **Örtüşmeme kuralı:** Hiçbir HUD paneli, düğme, bildirim veya onay penceresi 40 kareden veya 4 köşeden (`0, 10, 20, 30`) herhangi birini örtmemelidir.

## 4. Piyonların ayırt edilmesi ve yerleşimi

- **Çift/üçlü ayrım (renk + şekil + etiket):** Yalnızca renge güvenmek yerine renk körlüğü ve hızlı okunurluk için her oyuncuda üç belirleyici birlikte kullanılır:

| Oyuncu | Renk (örnek palet) | Şekil / siluet | Kısa etiket |
| --- | --- | --- | --- |
| 1 | Kırmızı | Silindir (`●`) | `P1` |
| 2 | Mavi | Küp (`■`) | `P2` |
| 3 | Yeşil | Koni (`▲`) | `P3` |
| 4 | Sarı / Turuncu | Prizma / elmas (`◆`) | `P4` |
| 5 | Mor | Yıldız / sekizgen (`★`) | `P5` |

- **Kare yüzeyi ve merkezleme (`FU2`):** Piyon tabanı kare üst yüzeyinin tam üstünde durur (yüzeye gömülmez veya havada kalmaz). Tek piyon bulunduğunda piyon kare merkezindedir (`CE2` dünya konumu sorgusu).
- **Aynı karede birden fazla piyon:** Bir karede 2–5 piyon toplandığında piyonlar üst üste binmeyecek şekilde kare içinde küçük alt-ofsetlere ayrılır:
  - 1 piyon: merkez `(0, 0)`
  - 2 piyon: sol / sağ yan yana `(-d, 0)`, `(+d, 0)`
  - 3–4 piyon: `2×2` ızgara köşeleri `(±d, ±d)`
  - 5 piyon: 4 köşe + merkez `(±d, ±d)` ve `(0, 0)`
  - `d` ofseti, piyon taban yarıçapını ve kare kenar payını aşmayacak şekilde seçilir; piyon komşu kareye taşmaz.
- **Köşe geçişi okunurluğu (`FU3`):** `39 → 0 → 1` geçişinde piyon doğrudan `39`'dan `1`'e çapraz veya ters yönde atlamaz; mutlaka `0` numaralı köşe karesi üzerinden adım adım ilerler. `0` köşesi (başlangıç) belirgin bir renk/işaret ile diğer karelerden ayrılır.

## 5. Görsel kontrol listesi

### FU0 · Taslak ve Git LFS
- [x] `Docs/TahtaGorunumu.md` oluşturuldu ve `Shared/CityRoute.h` koordinatlarıyla doğrulandı.
- [x] `git lfs version` komutu kurulu sürümü döndürüyor.
- [x] `git check-attr filter -- Content/Maps/Test.umap Content/Props/Test.uasset` çıktısında iki dosya türü için de `filter: lfs` görünüyor.
- [x] `docs/board-view` dalı açıldı ve `Docs/Furkan.md` içinde yalnızca `FU0` işaretlendi.

### FU1 · İlk ortak harita
- [ ] 4 köşe (`0, 10, 20, 30`) ve 36 normal kare olmak üzere toplam 40 kare eksiksiz görünüyor.
- [ ] `0 → 9`, `10 → 19`, `20 → 29`, `30 → 39` sıralaması saat yönünde ve `39 → 0` kapanışı doğru.
- [ ] Kamera kadrajında 4 köşe ve 40 karenin tamamı kesilmeden tek ekranda yer alıyor.
- [ ] Taban, normal kareler, köşeler ve ışıklandırma birbirinden net biçimde ayrılıyor.
- [ ] Hem Editor hem oyun modundan alınan ekran görüntüleri PR/incelemeye eklendi.

### FU2 · Piyon yerleşimi
- [ ] `0`, `1`, `10` ve `39` numaralı karelerde piyonlar kare yüzeyinin üstünde (gömülmeden/uçmadan) ve merkezde görünüyor.
- [ ] 4–5 oyuncu piyonu yalnızca renkle değil şekil ve kısa etiketle de ayırt ediliyor.
- [ ] Aynı karede 4–5 piyon olduğunda alt-ofset yerleşimi çakışma yapmadan kare içinde kalıyor.

### FU6 · Görsel iyileştirme ve çözünürlük kontrolü
- [ ] `1280×720` çözünürlükte hiçbir HUD düğmesi/paneli birbiriyle veya 40 kareyle örtüşmüyor.
- [ ] `1920×1080` çözünürlükte hiçbir HUD düğmesi/paneli birbiriyle veya 40 kareyle örtüşmüyor.
- [ ] Zar yüzleri sunucunun gönderdiği sonuçla birebir eşleşiyor.
- [ ] `39 → 0 → 1` hareket animasyonu `0` köşesinden geçerek akıcı ve anlaşılır oynuyor.
