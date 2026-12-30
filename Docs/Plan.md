# City Games · Ekip planı

[Kurulum ve Git rehberi](../README.md) · [Celil](Celil.md) · [Cüneyt](Cuneyt.md) · [Furkan](Furkan.md)

**İlk hedef** üç bilgisayarda da aynı boş Unreal C++ projesini derleyip açmak. İlk oynanabilir sürümde aynı yerel ağdaki 4–5 oyuncu özgün bir şehir rotasında sırayla ilerleyip mülk satın alabilecek ve kira ödeyebilecek.

## Bugün başlayın

| Kişi | İlk görev | İlk dal | İnceleyen |
| --- | --- | --- | --- |
| [Celil](Celil.md) | CE0 · Ortak sürümü ekiple belirle, tek C++ projesini oluştur ve derle. | `setup/ue-project` | Cüneyt |
| [Cüneyt](Cuneyt.md) | CU0 · Derleme araçlarını kontrol et, boş proje için tekrarlanabilir test adımlarını yaz. | `docs/build-check` | Furkan |
| [Furkan](Furkan.md) | FU0 · Git LFS'yi doğrula, ilk tahta görünümünün taslağını ve görsel kontrol listesini hazırla. | `docs/board-view` | Celil |

Üç görev de hemen başlayabilir. Herkes kendi bilgisayarında Git LFS, UE5, MSVC ve Windows SDK kurulumunu kontrol etsin. Cüneyt ve Furkan kendi bilgisayarlarında ikinci bir Unreal projesi oluşturmaz. CE0 incelemeye açılınca ikisi de o dalı indirip kendi bilgisayarında doğrular. **İlk aşama üç bilgisayardaki sonuçlar kaydedildiğinde biter.**

## Birleştirme sırası

Aynı satırdaki görevler, dosyaları farklıysa paralel hazırlanabilir. Önceki aşamanın ortak testini geçmeden yeni aşamaya başlamayın. Tablodaki kodlar kişisel listelerdeki görevleri gösterir. CE kodu Celil'e, CU kodu Cüneyt'e, FU kodu Furkan'a aittir.

| Aşama | Önerilen birleştirme sırası | Birlikte kabul testi |
| --- | --- | --- |
| 0 · Kurulum | CU0 ve FU0, ardından CE0 | Üç kişi de aynı sürümle projeyi derler ve Editor'de açar. |
| 1 · Tahta | CE1 ve CU1, ardından FU1 | Ortak haritada 40 kare ve 4 köşe görünür. Ölçüyü değiştirip geri alınca kare sayısı sabit kalır. |
| 2 · Piyon | CU2 → CE2 → FU2 | Piyon 0, 1, 10 ve 39 numaralı karelerin merkezinde görünür. |
| 3 · Tur | CU3 → CE3 → FU3 | İki test oyuncusu dönüşümlü hareket eder. Sırası gelmeyen oyuncunun isteği konumu değiştirmez. |
| 4 · Ekonomi | CU4 → CE4 → FU4 | Satın alma bedeli bir kez düşer. Diğer oyuncunun ödediği kira aynı miktarda mülk sahibine geçer. |
| 5 · LAN | CE5 → CU5 → FU5 | İki ayrı bilgisayarda aynı oyuncu, tur, konum, bakiye ve sahiplik görünür. |
| 6 · Arayüz ve sunum | CU6 ve CE6, ardından FU6 | Menüden oturum açılır, katılım ve bir tam tur ekrandan tamamlanır. |
| 7 · Oyun sonu ve test | CU7 → CE7 → FU7 | 4–5 oyunculu LAN oturumunda özel olaylar, bağlantı kesilmesi ve oyun sonu denenir. |

## Her görevde izlenecek yol

1. Kişisel listendeki ilk açık görevi seç. Güncel `main` üzerinden tek görevlik bir dal aç. [README](../README.md) içinde 5–8. adımları izleyebilirsin.
2. Ortak bir dosyaya dokunacaksan önce ekibe haber ver. Aynı `.umap` veya `.uasset` dosyasını aynı anda tek kişi düzenlesin.
3. Görevi test et. Kendi listendeki ilgili kutuyu aynı dalda `[x]` yap. Böylece görev, değişiklikler birleştiğinde ana listede tamamlanmış görünür. Başkasının kutularını değiştirme.
4. Pull Request başlığına görev kodunu yaz. Açıklamaya değişen dosyaları, test adımlarını ve sonucu ekle. Görsel değişikliklerde ekran görüntüsü, ağ değişikliklerinde iki taraftaki sonucu paylaş.
5. Tablodaki inceleyen kişi testi tekrarlar. Başka bir görev önce birleştiyse kendi dalında `git fetch origin` ve `git merge origin/main` çalıştır. Çakışma varsa dosya sahibiyle çöz. Testi tekrarla ve `git push` ile güncelle.
6. İnceleme tamamlanınca değişikliği `main` ile birleştirin. Herkes temiz çalışma klasöründe `git switch main` ve `git pull --ff-only` çalıştırsın. Aşamanın son PR'ında ortak test sonucunu kaydedin.

### CE0 dalını birleşmeden önce deneme

Celil dalı GitHub'a gönderdikten sonra Cüneyt ve Furkan kendi işlerini kaydedip temiz bir çalışma klasöründe şu komutları çalıştırır.

```powershell
git fetch origin
git switch --detach origin/setup/ue-project
```

Bu kopyada yalnızca derleme ve açılış testi yapın. Sonucu CE0 incelemesine yazın. Düzenleme yapmadan `git switch main` ile dönün. CE0 birleştikten sonra `git pull --ff-only` çalıştırın.

## Ortak kararlar

- Celil proje ayarlarını, sunucu tarafındaki oyun akışını ve ağ bağlantısını yönetir. Cüneyt veri modellerini, kural hesaplarını ve otomatik testleri üstlenir. Furkan ortak haritayı, piyonları, kamera ve arayüzü yönetir.
- Gerçek modül adı CE0'da belli olur. C++ klasörlerini o modülün altında ihtiyaç oldukça açın. Gerekli `Build.cs` değişikliklerini Celil ile koordine edin.
- Oyun durumu sunucuda değişir. Ekran oyuncunun isteğini gönderir ve sunucudan gelen sonucu gösterir. Kare konumu için tek kaynak mantıksal kare indeksidir.
- UE5 alt sürümünü CE0 öncesinde, özgün mülk adlarını ve tutarları 4. aşama öncesinde, LAN bağlantı yöntemini ve ayrılma davranışını 5. aşama öncesinde ekipçe belirleyin.
