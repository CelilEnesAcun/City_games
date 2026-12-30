# Cüneyt · Ubuntu'da C++ ve oyun kuralları

[Ortak plan](Plan.md) · [Celil](Celil.md) · [Furkan](Furkan.md)

İlk dalın `test/ubuntu-route`. Furkan değişikliğini Windows'ta da çalıştırarak inceleyecek. Buradaki görevler için Ubuntu, Git ve C++17 destekli G++ yeterli. Unreal Editor, MSVC ve Windows SDK kurman gerekmiyor.

## İlk görev · CU0

### 1. Ortamı kontrol et

Ubuntu terminalinde aşağıdakileri çalıştır. Araçlar zaten kuruluysa sürüm kontrolüne geç.

```bash
sudo apt update
sudo apt install git git-lfs g++ openssh-client
git lfs install
git --version
g++ --version
```

### 2. Depoyu aç

Zaten klonladıysan mevcut klasörde terminal aç ve 3. adıma geç. İlk kurulumda GitHub hesabına kendi [SSH açık anahtarını](https://github.com/settings/keys) ekledikten sonra şu komutları kullan.

```bash
git clone git@github.com:CelilEnesAcun/City_games.git
cd City_games
```

### 3. Test dalını hazırla

`git status -sb` ile kaydedilmemiş değişiklik olmadığını doğrula. Rota kodu henüz `main` ile birleşmediyse aşağıdaki komutları çalıştır.

```bash
git fetch origin
git switch --no-track -c test/ubuntu-route origin/setup/ue-project
```

Kod zaten `main` dalındaysa yukarıdaki iki komut yerine `git fetch origin` ve `git switch --no-track -c test/ubuntu-route origin/main` kullan. Dalı bir kez oluşturduktan sonra tekrar açmak için `git switch test/ubuntu-route` yeterli.

### 4. İlk testi çalıştır

VS Code'da depo kökünü açıp **Ctrl+Shift+B** kullan veya aynı klasörde şu komutu çalıştır.

```bash
g++ -std=c++17 -Wall -Wextra -Wpedantic Tests/CityRouteTests.cpp -o CityRouteTests && ./CityRouteTests
```

Beklenen çıktı

```text
PASS: 40 unique tiles, 4 corners, closed route, invalid indices rejected.
```

### 5. İlk katkını gönder

- [x] **CU0 · Köşe dönüşlerini test et.** [Tests/CityRouteTests.cpp](../Tests/CityRouteTests.cpp) içindeki `Examples` dizisine köşelerin hemen öncesini ve sonrasını ekle. İlk sonucu doğruladıktan sonra aşağıdaki altı örneği ekleyip tekrar çalıştır. Geçici olarak bir beklentiyi değiştirerek testin hatayı yakaladığını gör. Doğru değeri geri yükle ve testi yeniden geçir.

| İndeks | Beklenen (X, Y) |
| --- | --- |
| 9 | (9, 0) |
| 11 | (10, 1) |
| 19 | (10, 9) |
| 21 | (9, 10) |
| 29 | (1, 10) |
| 31 | (0, 9) |

Koordinat başlangıcı sol üst köşe. X sağa, Y aşağı artar. Test geçince bu dosyada CU0 kutusunu işaretle. Yalnızca test kaynağını ve bu listeyi gönder.

```bash
git diff --check
git add -- Tests/CityRouteTests.cpp Docs/Cuneyt.md
git diff --cached --stat
git commit -m "CU0: Ubuntu üzerinde köşe dönüşlerini doğrula"
git push -u origin HEAD
```

[Pull Request aç](https://github.com/CelilEnesAcun/City_games/pulls). Başlangıç kodu henüz birleşmediyse hedef dalı `setup/ue-project`, birleştiyse `main` seç. Açıklamaya Ubuntu ve G++ sürümünü, test sonucunu ve bilerek bozduğun örneğin verdiği hatayı ekle.

## Sonraki aşamalar

Her aşamada yeni bir dal aç. Yalnızca `Shared/` altındaki ortak hesapları ve `Tests/` altındaki testleri değiştir. Unreal'a özgü bağlantıları Celil yapacak.

- [ ] **CU1 · Rota düzeni.** 40 merkezin beklenen sırayla döndüğünü doğrulayan bir referans tablo üret. Celil'in tahta çıktısıyla karşılaştır. **Test** — Her kenarda 10 adım vardır ve 39'dan 0'a geçiş bir adımdır.
- [ ] **CU2 · Kare verisi.** Özgün geçici adlarla kare verilerini ve doğrulayıcıyı hazırla. **Test** — Eksik, aralık dışı ve tekrarlanan indeksler reddedilir. 40 doğru kayıt kabul edilir.
- [ ] **CU3 · Zar ve ilerleme.** Sunucunun vereceği iki zar değerini doğrula, toplamı ve yeni indeksi hesapla. **Test** — 39'dan iki adım sonra indeks 1 olur. 0 ve 7 geçersiz zar değerleridir.
- [ ] **CU4 · Ekonomi.** Ekipçe seçilen fiyatlarla satın alma ve kira hesabını yaz. **Test** — Yetersiz bakiye, ikinci satın alma ve kendi mülküne gelme durumlarını kapsa. Kira transferinde toplam para korunur.
- [ ] **CU5 · Ağ sonuçlarını karşılaştırma.** Celil ve Furkan'ın iki Windows istemcisinden sağladığı örnek tur kayıtlarını Ubuntu'da karşılaştır. **Test** — Oyuncu, sıra, indeks, bakiye veya sahiplikteki ilk farkı raporla.
- [ ] **CU6 · Arayüz verisi.** Başarılı ve reddedilen işlemler için Furkan ile ortak sonuç tiplerini belirle. **Test** — Her sonuç, arayüzün göstereceği tutarı ve durum bilgisini içerir.
- [ ] **CU7 · Özel olaylar ve oyun sonu.** Kararlaştırılan kuralların normal ve sınır durumlarını otomatik test et. **Test** — 4–5 oyunculu test kaydındaki bitiş sonucunu aynı girdilerle Ubuntu'da doğrula.
