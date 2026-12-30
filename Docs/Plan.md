# City Games · Ekip planı

[Kurulum ve Git rehberi](../README.md) · [Celil](Celil.md) · [Cüneyt](Cuneyt.md) · [Furkan](Furkan.md)

**İlk hedef** ortak C++ kodunu Windows ve Ubuntu'da test etmek, ardından Windows bilgisayarlarında aynı Unreal C++ projesini açmak. İlk oynanabilir sürümde aynı yerel ağdaki 4–5 oyuncu özgün bir şehir rotasında sırayla ilerleyip mülk satın alabilecek ve kira ödeyebilecek.

## Birleştirme ve test durumu

- [x] **Furkan** — [Tahta ve kamera taslağı](TahtaGorunumu.md) ortak rotadaki indekslerle uyumlu. Git LFS ve Windows rota kontrolleri [PR #1](https://github.com/CelilEnesAcun/City_games/pull/1) içinde kayıtlı.
- [x] **Cüneyt** — Rota, kare verisi, zar, ekonomi, tur kaydı karşılaştırması, arayüz sonuçları ve oyun kuralları için yedi C++ test grubu Windows MSVC ve WSL Ubuntu GCC ile geçti.
- [ ] **CE0 · Celil ve Furkan** — Her iki Windows bilgisayarında UE 5.6.1 ile `CityGamesEditor` hedefini derleyin. Editor'ün açıldığını ve ortak kuralların Editor testini geçtiğini ayrı ayrı kaydedin.
- [ ] **CU1 ve CU6** — İlk tahta çıktısını referans koordinatlarıyla, arayüz eklendiğinde ekrandaki tutarları işlem sonuçlarıyla karşılaştırın.
- [ ] **CU5 ve CU7** — İki Windows bilgisayarından gerçek LAN tur kayıtlarını karşılaştırın. 4–5 oyunculu bir oturumun sonuçlarını Ubuntu'da yeniden doğrulayın. Mevcut testler örnek veriler kullanıyor.

Kişisel listelerde işaretlenmiş kod görevleri ile yukarıdaki ortak testleri ayrı takip ediyoruz. Fiyatlar, başlangıç bakiyesi, özel olaylar ve bitiş koşulları şimdilik test değerleridir.

## İlk görevlerin dağılımı

| Kişi | İlk görev | İlk dal | İnceleyen |
| --- | --- | --- | --- |
| [Celil](Celil.md) | CE0 · UE 5.6.1 ile CityGames C++ projesini oluştur ve Windows derlemesini doğrula. | `setup/ue-project` | Furkan |
| [Cüneyt](Cuneyt.md) | CU0 · Ubuntu'da rota testlerini çalıştır ve altı köşe geçişi örneği ekle. | `test/ubuntu-route` | Furkan |
| [Furkan](Furkan.md) | FU0 · Git LFS'yi doğrula, ilk tahta görünümünün taslağını ve görsel kontrol listesini hazırla. | `docs/board-view` | Celil |

Ortak C++ kuralları ve tahta taslağı `main` dalında. Unreal projesinin inceleme dalı `setup/ue-project`. Cüneyt [Ubuntu adımlarını](Cuneyt.md) izler. Celil ve Furkan Windows'ta derleme ve Editor testini yapar. Ortak Unreal projesini yalnızca Celil oluşturur. İlk rota testlerinin geçmesi CE0'ın tamamlandığı anlamına gelmez.

## Birleştirme sırası

Aynı satırdaki görevler, dosyaları farklıysa paralel hazırlanabilir. Önceki aşamanın ortak testini geçmeden yeni aşamaya başlamayın. Tablodaki kodlar kişisel listelerdeki görevleri gösterir. CE kodu Celil'e, CU kodu Cüneyt'e, FU kodu Furkan'a aittir.

| Aşama | Önerilen birleştirme sırası | Birlikte kabul testi |
| --- | --- | --- |
| 0 · Kurulum | CU0 ve FU0, ardından CE0 | Rota testleri iki işletim sisteminde geçer. Celil ve Furkan UE 5.6.1 ile Editor'ü açar. |
| 1 · Tahta | CE1 ve CU1, ardından FU1 | Ortak haritada 40 kare ve 4 köşe görünür. Ölçüyü değiştirip geri alınca kare sayısı sabit kalır. |
| 2 · Piyon | CU2 → CE2 → FU2 | Piyon 0, 1, 10 ve 39 numaralı karelerin merkezinde görünür. |
| 3 · Tur | CU3 → CE3 → FU3 | İki test oyuncusu dönüşümlü hareket eder. Sırası gelmeyen oyuncunun isteği konumu değiştirmez. |
| 4 · Ekonomi | CU4 → CE4 → FU4 | Satın alma bedeli bir kez düşer. Diğer oyuncunun ödediği kira aynı miktarda mülk sahibine geçer. |
| 5 · LAN | CE5 → CU5 → FU5 | İki ayrı bilgisayarda aynı oyuncu, tur, konum, bakiye ve sahiplik görünür. |
| 6 · Arayüz ve sunum | CU6 ve CE6, ardından FU6 | Menüden oturum açılır, katılım ve bir tam tur ekrandan tamamlanır. |
| 7 · Oyun sonu ve test | CU7 → CE7 → FU7 | 4–5 oyunculu LAN oturumunda özel olaylar, bağlantı kesilmesi ve oyun sonu denenir. |

## Her görevde izlenecek yol

1. Kişisel listendeki ilk açık görevi seç. CU0 için [başlangıç dalını](Cuneyt.md) kullan. Sonraki görevler için güncel `main` üzerinden tek görevlik bir dal aç. [README](../README.md) içinde 5–8. adımları izleyebilirsin.
2. Ortak bir dosyaya dokunacaksan önce ekibe haber ver. Aynı `.umap` veya `.uasset` dosyasını aynı anda tek kişi düzenlesin.
3. Görevi test et. Kendi listendeki ilgili kutuyu aynı dalda `[x]` yap. Böylece görev, değişiklikler birleştiğinde ana listede tamamlanmış görünür. Başkasının kutularını değiştirme.
4. Pull Request başlığına görev kodunu yaz. Açıklamaya değişen dosyaları, test adımlarını ve sonucu ekle. Görsel değişikliklerde ekran görüntüsü, ağ değişikliklerinde iki taraftaki sonucu paylaş.
5. İnceleyen kişi testi tekrarlar. CU0 için önce başlangıç dalındaki testleri doğrulayın. Diğer değişiklikler için aşağıdaki güncelleme yolunu izleyin. Başka bir görev önce birleştiyse kendi dalında `git fetch origin` ve `git merge origin/main` çalıştır. Çakışma varsa dosya sahibiyle çöz. Testi tekrarla ve `git push` ile güncelle.
6. İnceleme tamamlanınca değişikliği `main` ile birleştirin. Herkes temiz çalışma klasöründe `git switch main` ve `git pull --ff-only` çalıştırsın. Aşamanın son PR'ında ortak test sonucunu kaydedin.

### CE0 dalını birleşmeden önce deneme

Furkan temiz bir çalışma klasöründe aşağıdaki komutlarla CE0 dalını açar. Cüneyt kendi Ubuntu dalında ortak kodu test eder.

```powershell
git fetch origin
git switch --detach origin/setup/ue-project
```

Bu kopyada önce [rota testlerini](../README.md) çalıştırın. `.uproject` eklendiğinde Unreal derleme ve açılış testini de yapın. Sonucu CE0 incelemesine yazın. Düzenleme yapmadan `git switch main` ile dönün. CE0 birleştikten sonra `git pull --ff-only` çalıştırın.

## Ortak kararlar

- Celil proje ayarlarını, sunucu tarafındaki oyun akışını ve ağ bağlantısını yönetir. Cüneyt veri modellerini, kural hesaplarını ve otomatik testleri üstlenir. Furkan ortak haritayı, piyonları, kamera ve arayüzü yönetir.
- `Shared/` ve `Tests/` standart C++17 kullanır. Buraya Unreal, Windows veya Linux'a özgü bağımlılık eklemeyin. Unreal modülü `Source/CityGames/` altında yer alır. C++ klasörlerini o modülün altında ihtiyaç oldukça açın. Gerekli `Build.cs` değişikliklerini Celil ile koordine edin.
- Oyun durumu sunucuda değişir. Ekran oyuncunun isteğini gönderir ve sunucudan gelen sonucu gösterir. Kare konumu için tek kaynak mantıksal kare indeksidir.
- Windows sürümü **Unreal Engine 5.6.1**. Özgün mülk adlarını ve tutarları 4. aşama öncesinde, LAN bağlantı yöntemini ve ayrılma davranışını 5. aşama öncesinde ekipçe belirleyin.
