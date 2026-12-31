# Cüneyt · Ubuntu, ortak C++ ve doğrulama

[Ortak plan](Plan.md) · [Celil](Celil.md) · [Furkan](Furkan.md)

## Güncel görev · v0.7 Ubuntu doğrulaması

v0.7 Win64 paketiyle aynı `main` commit’ini (`d17764e`, `v0.7-phase3-d17764e`) doğrula. Bağımsız C++17 testlerini normal ve `-DNDEBUG` derlemelerinde çalıştır. Aşağıdaki Python testlerini çalıştır ve [LAN raporu karşılaştırıcısını](LanTesti.md) hem eşleşen raporlarla hem bir istemci raporunun geçici kopyasında sıralama farkı oluşturarak kontrol et. SHA’yı, Ubuntu/G++/Python sürümlerini, geçen/toplam sayılarını, uyarıları ve varsa ilk hatayla tekrar adımlarını [Issue #82](https://github.com/CelilEnesAcun/City_games/issues/82) altında paylaş.

```bash
python3 -B -m unittest discover -s Tests -p 'test_*.py' -v
```

## CU8 · Ubuntu teslimi

Ortak düzeltmeler [PR #4](https://github.com/CelilEnesAcun/City_games/pull/4) ile birleşti. Kurulum adımları sayfanın sonunda.

<details>
<summary>CU8 · İlk kontrol listesi · 6/6 tamamlandı</summary>

**Teslim** Furkan'ın [sunum PR'ı](https://github.com/CelilEnesAcun/City_games/pull/2) için Ubuntu test raporu. Kendi çalışmalarını koru. Furkan'ın dalına doğrudan gönderim yapma.

- [x] Önce güncel `main` üzerinde yedi ortak kural testini çalıştır. Aşağıdaki kurulum ve test notlarını kullan.
- [x] Furkan güncel `main`i sunum dalına alınca PR'daki son commit'i ayrı bir yerel dalda aç. Sürümü Windows test raporuyla karşılaştır.
- [x] `Tests/` altındaki her test dosyasını ayrı derleyip çalıştır. Mevcut iki çalışmada toplam 14 test dosyası var. Başarısız olanları ve eksik dosyaları adlarıyla belirt.
- [x] İki tarafta aynı ayarları kullanarak 40 kare merkezini, 0/10/20/30 köşelerini ve 39 → 0 → 1 geçişini karşılaştır. Ortak kural sonuçlarıyla arayüzün gösterdiği değerleri denetle.
- [x] Satın alma ve kira örneğini doğrula. İki oyuncu 500'er birimle başlar. İlk oyuncu 3. kareyi 60'a alır, ikincisi 12 kira öder. Son bakiyeler 452 ve 488 olmalı.
- [x] Furkan'ın PR'ına commit, Ubuntu ve G++ sürümü, geçen test sayısı ve varsa ilk hata ile tekrar adımlarını ekle. Ortak kural düzeltmesini ayrı bir PR ile gönder. Sunum hatasını Furkan'a ilet.

</details>

- [x] **Ubuntu raporunu [PR #2'ye](https://github.com/CelilEnesAcun/City_games/pull/2) yaz.** [Kendi dalında](https://github.com/CelilEnesAcun/City_games/commit/c1fe61d) işaretlediğin 14 test, 40 kare, köşeler, 39 → 0 → 1 geçişi ve 452/488 bakiyeleri için test ettiğin commit'i belirt. Windows raporu `6da1f43` için. Ubuntu ve G++ sürümünü, geçen/toplam dosya sayısını, uyarıları ve varsa ilk hatanın tekrar adımlarını ekle. Aynı sürümü test ettiysen mevcut çıktıyı kullan.
- [x] **[CU8 düzeltme PR'ını aç](https://github.com/CelilEnesAcun/City_games/pull/4).** Hedef `main`, kaynak `fix/cu8-shared-rule-fixes`. Güncel görev planını koru. [İkinci düzeltme turu](https://github.com/CelilEnesAcun/City_games/commit/81e6b16) dahil kira, taşma, rota ve kare verisi değişikliklerini test sonuçlarıyla açıkla. Bu dalın sonuçlarını PR #2 raporundan ayrı tut.
- [x] [Birleşen sunum çalışması](https://github.com/CelilEnesAcun/City_games/pull/2) için karşılaştırma tamamlandı. [Sonraki doğrulama raporu](https://github.com/CelilEnesAcun/City_games/pull/17#issuecomment-8238523907) aynı depodaki 15 testi kapsıyor.

### Tüm testleri tek komutla çalıştır

Depo kökünde Bash ile çalıştır. Her dosya ayrı derlenir. Bu dalda CU10 dahil 16 test dosyası var. Başarı sayısını ve commit'i birlikte kaydet.

```bash
(
  git rev-parse HEAD || exit 1
  out=$(mktemp -d) || exit 1
  passed=0
  total=0
  for src in Tests/*.cpp; do
    [ -f "$src" ] || continue
    total=$((total + 1))
    printf '\n%s\n' "$src"
    if g++ -std=c++17 -Wall -Wextra -Wpedantic "$src" -o "$out/test" && "$out/test"; then
      passed=$((passed + 1))
    else
      printf 'BAŞARISIZ %s\n' "$src" >&2
    fi
  done
  rm -f -- "$out/test"
  rmdir -- "$out"
  printf '%d/%d geçti\n' "$passed" "$total"
  [ "$total" -gt 0 ] && [ "$passed" -eq "$total" ]
)
```

## CU9 · Ortak kural ve sınır testleri

[PR #6](https://github.com/CelilEnesAcun/City_games/pull/6) ile birleşen kontroller aşağıda.

- [x] **Kazanan ve eşitlik.** Aynı servete sahip iki oyuncuyu [2, 1] ve [1, 2] sıralarında dene. `EvaluateGameEnd` ile sonuç ekranının kararlarını karşılaştır. Eşitlik kuralını Furkan'la netleştir. Kazanan yoksa kimliğin `-1` olduğunu doğrula.
- [x] **Para hareketleri.** Sıfır bakiye, kısmi kira, iflas ve alıcının bakiyesi üst sınıra yakınken borçtan düşen, alacaklıya eklenen ve raporlanan tutarları karşılaştır. Özellikle 12 kira, 5 bakiye ve alıcıda yalnızca 2 birimlik yer varken kalan 3 birimin akıbetini doğrula. Açıklanamayan kayıpları ortak kurallarda düzelt.
- [x] **Windows uyumu.** Yeni `numeric_limits` kullanımlarını `min` ve `max` makrolarıyla dene. Ortak başlıklardaki çakışmaları gider. Windows sonucunu Furkan'dan iste.
- [x] **Sıra ve tekrar.** Sırası gelmeyen, bağlantısı kesilen veya elenen oyuncunun komutlarını ve yinelenen zar/satın alma isteğini sınayıp ikinci hareket ya da ikinci tahsilat oluşmadığını doğrula.
- [x] **Durum karşılaştırması.** İki örnek tur kaydında sırayla oyuncu, konum, bakiye ve mülk sahibini değiştir. İlk ayrışan turu ve iki değeri raporla. Özdeş kayıtlarda fark çıkmamalı.

## CU10 · Kayıt doğrulaması

- [x] [CityEvidenceTests.cpp](../Tests/CityEvidenceTests.cpp) ile 40 merkez, dört tek piyon konumu ve aynı karedeki beş piyon konumu karşılaştırıldı.
- [x] Kayıtlı beş oyunculu senaryo 12 tur boyunca tekrar oynatıldı. Bağlantı kopması, mülkler, bakiyeler, 0 numaralı kazanan ve ekrandaki sıralama eşleşti. Bu senaryoda iflas gerçekleşmedi.
- [x] Aynı bilgisayardaki iki sürecin üç turu ve son özetleri eşleşti.
- [ ] [İki fiziksel bilgisayardan](LanTesti.md) alınan yeni kayıtlar ve iflas içeren gerçek oturum bekleniyor.

<details>
<summary>Ubuntu kurulumu ve rota testi · Yalnızca ilk kurulumda</summary>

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

</details>
