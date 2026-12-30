# Cüneyt · Ubuntu, ortak C++ ve doğrulama

[Ortak plan](Plan.md) · [Celil](Celil.md) · [Furkan](Furkan.md)

**Sorumluluk** oyun kuralları, ortak veri yapıları, sunucu kararlarının doğrulanması ve otomatik testler. İncelemeyi Celil yapar. Unreal bağlantılarını Furkan üstlenir.

## CU8 · Şimdi başla

**Teslim** Furkan'ın [sunum dalı](https://github.com/CelilEnesAcun/City_games/tree/feat/fu1-fu7-presentation) için Ubuntu test raporu. Kendi çalışmalarını koru. Furkan'ın dalına doğrudan gönderim yapma.

- [x] Önce güncel `main` üzerinde yedi ortak kural testini çalıştır. Aşağıdaki kurulum ve test notlarını kullan.
- [x] Furkan güncel `main`i sunum dalına alınca PR'daki son commit'i ayrı bir yerel dalda aç. Sürümü Windows test raporuyla karşılaştır.
- [x] `Tests/` altındaki her test dosyasını ayrı derleyip çalıştır. Mevcut iki çalışmada toplam 14 test dosyası var. Başarısız olanları ve eksik dosyaları adlarıyla belirt.
- [x] İki tarafta aynı ayarları kullanarak 40 kare merkezini, 0/10/20/30 köşelerini ve 39 → 0 → 1 geçişini karşılaştır. Ortak kural sonuçlarıyla arayüzün gösterdiği değerleri denetle.
- [x] Satın alma ve kira örneğini doğrula. İki oyuncu 500'er birimle başlar. İlk oyuncu 3. kareyi 60'a alır, ikincisi 12 kira öder. Son bakiyeler 452 ve 488 olmalı.
- [x] Furkan'ın PR'ına commit, Ubuntu ve G++ sürümü, geçen test sayısı ve varsa ilk hata ile tekrar adımlarını ekle. Ortak kural düzeltmesini ayrı bir PR ile gönder. Sunum hatasını Furkan'a ilet.

## Sonraki sorumluluklar

- [ ] **Tahta ve piyon** — Furkan'ın gerçek Editor çıktısını ortak rota verileriyle karşılaştır. Koordinat ve indeks hatalarını ortak katmanda düzelt.
- [ ] **Sıra ve ekonomi** — Oyun durumuna uygulanan komutları, sıra dışı istekleri ve aynı işlemin ikinci kez uygulanmasını denetle. Beklenen sonuçları Furkan ile paylaş.
- [ ] **LAN** — Furkan'ın iki Windows bilgisayarından sağladığı gerçek tur kayıtlarını karşılaştır. İlk farkı tur, oyuncu, alan ve değerlerle raporla.
- [ ] **Oyun sonu** — Gerçek 4–5 oyunculu oturumdaki kopma, iflas ve bitiş sonucunu aynı girdilerle Ubuntu'da doğrula.

## Daha önce teslim edilenler

CU0–CU7 kapsamındaki ortak kural kodu ve örnek verilerle çalışan testler `main` dalında. Editor ve LAN kabul sonuçları [ortak planda](Plan.md) ayrıca izleniyor.

## Ubuntu kurulumu ve rota testi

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

### 3. İlk testi çalıştır

VS Code'da depo kökünü açıp **Ctrl+Shift+B** kullan veya aynı klasörde şu komutu çalıştır.

```bash
g++ -std=c++17 -Wall -Wextra -Wpedantic Tests/CityRouteTests.cpp -o CityRouteTests && ./CityRouteTests
```

Beklenen çıktı

```text
PASS: 40 unique tiles, 4 corners, closed route, invalid indices rejected.
```


Bu kısayol yalnızca rota testini çalıştırır. CU8 raporunda her test dosyasının sonucunu ayrı göster.
