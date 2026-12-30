# City Games

Windows için Unreal Engine 5 ve C++ ile geliştireceğimiz sıra tabanlı bir şehir ve ekonomi oyunu. Hedefimiz, aynı yerel ağdaki 4–5 oyuncunun birlikte oynayabileceği bir prototip hazırlamak.

**Ekibe yeni katıldıysan bu depoyu kendi bilgisayarına SSH ile bir kez klonla.** Herkes kendi GitHub hesabını ve kendi bilgisayarındaki SSH anahtarını kullanır. Klonlama, proje dosyalarını ve sürüm geçmişini indirir. Sonraki güncellemeleri aynı klasörde `git pull` ile alırsın. ZIP indirmen veya yeni bir GitHub deposu açman gerekmez.

Proje planı ve kişisel görev listeleri `Docs/` klasöründe. Unreal projesinin ilk inceleme dalı `setup/ue-project`. Windows'ta 1–4. adımları izle. **Ubuntu kullanıyorsan doğrudan [Cüneyt'in kurulum ve görev rehberine](Docs/Cuneyt.md) geç.**

## Windows için ortak sürüm · Unreal Engine 5.6.1

Windows üzerinde derleme ve kabul testi için **Unreal Engine 5.6.1** kullanıyoruz. Proje ve C++ modül adı `CityGames`. Ortak proje dosyası depo kökündeki `CityGames.uproject`. İkinci bir proje oluşturma veya projeyi daha yeni bir motor sürümüne dönüştürme.

- Windows araçları — Visual Studio 2022 Build Tools 17.14, MSVC v143 x64/x86 ve Windows SDK 10.0.22621.0. Kod editörü VS Code.
- **Furkan** — İlk Editor kontrolü için [FU9 görevini aç](Docs/Furkan.md). Ardından aşağıdaki Windows derleme adımlarını uygula.
- **Cüneyt** — Ubuntu'daki C++17 ve G++ testleri aynı şekilde devam ediyor.

[UE 5.6.1 sürüm duyurusu](https://forums.unrealengine.com/t/5-6-1-hotfix-released/2639316) · [Epic'in Windows araçları tablosu](https://dev.epicgames.com/documentation/en-us/unreal-engine/setting-up-visual-studio-development-environment-for-cplusplus-projects-in-unreal-engine?application_version=5.6)

## Windows'ta CityGamesEditor derlemesi

1. Epic Games Launcher ile **Unreal Engine 5.6.1** kur. C++ araçlarını Visual Studio Installer üzerinden ekle. Motorun kendi `Engine` klasörünü Git'e ekleme.
2. [CityGames.uproject](CityGames.uproject) dosyasını içeren depo klasörünü VS Code'da aç. Editor açıksa kapat.
3. **Terminal → Run Task → City Games - UE 5.6.1 Editor** seç. Alternatif olarak depo kökünde PowerShell'den çalıştır.

```powershell
.\Scripts\BuildEditor.cmd --open
```

[Derleme betiği](Scripts/BuildEditor.cmd) motorun Windows kayıt defterindeki yolunu, ardından standart kurulum konumunu dener. Motoru başka bir klasöre kurduysan örnek yolu kendi dizininle değiştir.

```powershell
.\Scripts\BuildEditor.cmd --open "D:\Epic Games\UE_5.6"
```

`.uproject` içindeki `5.6` Launcher sürüm ailesini gösterir. Betik, kurulumdaki `Build.version` dosyasından **5.6.1** yamasını ayrıca denetler. `--open` olmadan yalnızca derler. Betiği kullanmadan doğrudan Unreal Build Tool çağırmak için standart kurulumdaki komut şöyledir.

```powershell
$project = (Resolve-Path .\CityGames.uproject).Path
& 'C:\Program Files\Epic Games\UE_5.6\Engine\Build\BatchFiles\Build.bat' CityGamesEditor Win64 Development "-Project=$project" -WaitMutex
```

### CE0 kontrolü

- `CityGamesEditor` derlemesi hatasız bitmeli. [Oyun hedefi](Source/CityGames.Target.cs) ve [Editor hedefi](Source/CityGamesEditor.Target.cs) aynı [CityGames modülünü](Source/CityGames/CityGames.Build.cs) kullanır.
- Editor açıldığında motorun boş `Entry` haritasını görmelisin. Tahta ve ortak oyun haritası sonraki aşamada eklenecek. Bu aşamada motor haritasını değiştirme.
- Editor'de **Output Log** komut alanına `Automation RunTests CityGames.Shared.PurchaseAndRent` yaz. [Ortak kural testi](Source/CityGames/Private/Tests/CityGamesSharedTurnTest.cpp) iki oyuncunun aynı kareye gelmesini, satın alma bedelini, kirayı ve tur sayısını doğrular. Test sonucunu derleme sonucundan ayrı kaydet. Bu kontrol tek Editor sürecinde çalışır. LAN testi ayrıca yapılacak.
- Editor'ü kapatıp `git status -sb` çalıştır. `Binaries/`, `Intermediate/`, `Saved/` ve `DerivedDataCache/` değişiklik listesinde görünmemeli.
- Furkan, FU9 incelemesine motor sürümünü, derleme sonucunu ve Editor'ün açılıp açılmadığını yaz. Hata aldıysan ilk hata satırını da ekle. Rota testleri ve Unreal derlemesi ayrı ayrı doğrulanır.

## Üç kişilik çalışma planı

[Ortak hedefler ve birleştirme sırası](Docs/Plan.md) · [Celil'in görevleri](Docs/Celil.md) · [Cüneyt'in görevleri](Docs/Cuneyt.md) · [Furkan'ın görevleri](Docs/Furkan.md)

**Celil** teslimleri denetler, testleri doğrular ve birleştirme kararı verir. **Cüneyt** ortak oyun kurallarını ve Ubuntu testlerini, **Furkan** Unreal projesini, ağ bağlantılarını ve arayüzü geliştirir. [İlk teslimler ve kabul ölçütleri](Docs/Plan.md).

## İlk çalışan kod · Şehir rotası

[CityRoute.h](Shared/CityRoute.h) 0–39 arasındaki kare indeksini 11 × 11 ızgarada bir konuma dönüştürür. Rota sol üstten başlar ve saat yönünde ilerler. Geçersiz indekslerde konum dönmez. [Testler](Tests/CityRouteTests.cpp) tüm kareleri, köşe sayısını, komşuluğu ve son kareden ilkine bağlantıyı denetler.

Depo kökünü VS Code'da aç. Terminalde `g++ --version` çalışıyorsa **Ctrl+Shift+B → City Games - Rota testleri** ile derle ve çalıştır. Ortak testlerde C++17 destekli G++ yeterli. Windows'taki Unreal derlemesinde ayrıca MSVC ve Windows SDK kullanılacak.

**Ubuntu terminali**

```bash
g++ -std=c++17 -Wall -Wextra -Wpedantic Tests/CityRouteTests.cpp -o CityRouteTests && ./CityRouteTests
```

**Windows PowerShell**

```powershell
g++ -std=c++17 -Wall -Wextra -Wpedantic Tests/CityRouteTests.cpp -o CityRouteTests
if ($LASTEXITCODE -eq 0) { .\CityRouteTests.exe }
```

Başarılı testte `PASS` ile başlayan bir satır görünür. Üretilen çalıştırılabilir dosyalar Git'e eklenmez.

## Windows kurulumu · Her bilgisayarda bir kez

### 1. GitHub davetini kabul et

1. [GitHub](https://github.com/) hesabına giriş yap ve kullanıcı adını Celil'e ilet.
2. Celil seni [City_games erişim ayarlarından](https://github.com/CelilEnesAcun/City_games/settings/access) **Collaborators → Add people** ile eklediğinde e-postandaki veya GitHub bildirimlerindeki daveti aç.
3. Depo adının `CelilEnesAcun/City_games` olduğunu kontrol et ve **Accept invitation** ile daveti kabul et.

Depo herkese açık olduğu için davetten önce de dosyaları indirebilirsin. Kendi dalını bu depoya göndermek için daveti kabul etmen gerekir.

### 2. Git, Git LFS ve SSH araçlarını kontrol et

1. [Git for Windows](https://git-scm.com/download/win) kurulumunu tamamla.
2. Yeni bir PowerShell penceresi aç. Aşağıdaki komutları sırayla çalıştır.

```powershell
git --version
git lfs version
ssh -V
Get-Command ssh-keygen
```

İlk üç komut sürüm bilgisi, son komut `ssh-keygen` programının yolunu göstermeli. Eksikse [Git LFS](https://git-lfs.com/) veya Windows'un **İsteğe bağlı özellikler** bölümünden **OpenSSH İstemcisi** kurulumunu tamamla. PowerShell'i yeniden açıp komutları tekrar dene. Ardından büyük oyun dosyaları için Git LFS'yi etkinleştir.

```powershell
git lfs install
```

### 3. SSH bağlantısını kur ve projeyi indir

#### 3a. Kendi SSH anahtarını hazırla

Bu bilgisayardan GitHub'a zaten SSH ile bağlanıyorsan doğrudan **3c** adımına geç. İlk kez kuruyorsan PowerShell'de mevcut anahtarları kontrol et.

```powershell
Get-ChildItem -Path "$HOME\.ssh" -Filter "id_*" -ErrorAction SilentlyContinue
```

- Listede sana ait `id_ed25519` ve `id_ed25519.pub` varsa bu çifti kullanabilirsin. **3b** adımına geç.
- Bu iki dosyadan yalnızca biri varsa üzerine yazma. [GitHub'ın mevcut anahtarları kontrol etme rehberini](https://docs.github.com/en/authentication/connecting-to-github-with-ssh/checking-for-existing-ssh-keys) incele.
- İki dosya da yoksa aşağıdaki komutlarla [yeni bir anahtar oluştur](https://docs.github.com/en/authentication/connecting-to-github-with-ssh/generating-a-new-ssh-key-and-adding-it-to-the-ssh-agent).

```powershell
New-Item -ItemType Directory -Force -Path "$HOME\.ssh" | Out-Null
ssh-keygen -t ed25519 -C "City_games-$env:COMPUTERNAME" -f "$HOME\.ssh\id_ed25519"
```

Parola sorulduğunda anahtarı koruyacak bir parola seç ve ikinci kez gir. Yazarken ekranda karakter görünmemesi normal. `Overwrite` sorusu çıkarsa `n` ile dur.

#### 3b. Yalnızca açık anahtarı GitHub hesabına ekle

Bu komut `.pub` uzantılı açık anahtarı panoya kopyalar.

```powershell
Get-Content -LiteralPath "$HOME\.ssh\id_ed25519.pub" | Set-Clipboard
```

1. Daveti kabul ettiğin hesapla [GitHub → New SSH key](https://github.com/settings/ssh/new) sayfasını aç.
2. **Title** alanına bilgisayarını tanıyacağın bir ad yaz. Örneğin `City Games - Ev PC`.
3. **Key type** alanında **Authentication Key** seç.
4. **Key** alanına `Ctrl+V` ile yapıştır. Satır `ssh-ed25519` ile başlamalı.
5. **Add SSH key** düğmesine bas ve istenirse hesap doğrulamasını tamamla.

> **Uzantısız `id_ed25519` dosyası özel anahtarındır.** Dosyayı veya parolanı kimseyle paylaşma. Anahtar dosyalarını proje klasörüne taşıma.

#### 3c. SSH bağlantısını test et

```powershell
ssh -T git@github.com
```

İlk bağlantıda onay sorulursa ekrandaki parmak izini [GitHub'ın yayımladığı sunucu parmak izleriyle](https://docs.github.com/en/authentication/keeping-your-account-and-data-secure/githubs-ssh-key-fingerprints) karşılaştır. Yalnızca eşleşirse `yes` yaz. Anahtar parolası sorulursa 3a'da belirlediğin parolayı gir.

Başarılı [bağlantı testinde](https://docs.github.com/en/authentication/connecting-to-github-with-ssh/testing-your-ssh-connection) aşağıdaki mesajda kendi kullanıcı adını görmelisin. Mesajın sonundaki `does not provide shell access` ifadesi normaldir.

```text
Hi KULLANICI_ADIN! You've successfully authenticated, but GitHub does not provide shell access.
```

#### 3d. Depoyu SSH ile bilgisayarına klonla

Projeyi daha önce indirdiysen aşağıdaki klonlama komutlarını atla. Bu bölümün sonundaki mevcut kopya adımlarını kullan.

Aşağıdaki komutlar Windows kullanıcı klasöründe `Projeler\City_games` klasörünü oluşturur. Komutları aynı PowerShell penceresinde sırayla çalıştır.

```powershell
New-Item -ItemType Directory -Force -Path "$HOME\Projeler" | Out-Null
Set-Location "$HOME\Projeler"
git clone git@github.com:CelilEnesAcun/City_games.git
Set-Location .\City_games
git status -sb
git remote -v
```

- `git status -sb` çıktısında `## main...origin/main` görmelisin.
- `git remote -v` çıktısında hem `fetch` hem `push` için `git@github.com:CelilEnesAcun/City_games.git` görmelisin.

<details>
<summary>Projeyi daha önce indirdim. Mevcut kopyayı SSH ile nasıl kullanırım?</summary>

Mevcut `City_games` klasöründe PowerShell aç ve `git remote -v` çalıştır. `origin` bu projenin SSH adresini gösteriyorsa 4. adıma geç. Aynı projenin HTTPS adresini gösteriyorsa bağlantıyı aşağıdaki komutlarla SSH'ye geçir ve erişimi doğrula. Dosyalarını yeniden indirmen gerekmez.

```powershell
git remote set-url origin git@github.com:CelilEnesAcun/City_games.git
git remote -v
git ls-remote origin HEAD
```

Son komut bir commit kimliği ve `HEAD` göstermeli. Sonraki adımlarda örnek klasör yolu yerine kendi proje klasörünü kullan.

</details>

### 4. Adını ve e-posta adresini ayarla

`City_games` klasöründeyken örnek bilgileri kendi bilgilerinle değiştir. Bu ayarlar yalnızca bu depoda oluşturduğun commit'lerde görünür. E-postanı gizlemek istersen [GitHub e-posta ayarlarında](https://github.com/settings/emails) gösterilen `noreply` adresini kullan.

```powershell
git config --local user.name "Ad Soyad"
git config --local user.email "adresin@example.com"
git config --local --get user.name
git config --local --get user.email
```

[VS Code](https://code.visualstudio.com/) kullanıyorsan `code .` komutuyla bu klasörü aç. Komut tanınmazsa **File → Open Folder** menüsünden `City_games` klasörünü seç.

**İlk kurulum tamamlandı.** Ortak proje `main` dalına birleştirildiğinde 8. adımdaki komutlarla güncelle. Ayrı bir Unreal projesi oluşturma.

## Ekip çalışması · Her yeni görevde

### 5. Güncel sürümden kendi dalını aç

Önce ekiple hangi dosyaları değiştireceğini konuş. Aşağıdaki örnek, README'ye katkı yapan biri için `docs/kurulum` dalını kullanıyor. Kendi görevine uygun, ekipte başka birinin kullanmadığı bir dal adı seç.

```powershell
Set-Location "$HOME\Projeler\City_games"
git status -sb
```

Çıktıda dal adının altında değişen dosyalar listeleniyorsa dal değiştirmeden önce mevcut işini tamamla. Çalışma klasörün temizse devam et.

```powershell
git switch main
git pull --ff-only
git switch -c docs/kurulum
```

Yeni dal açmak için `-c` kullanılır. Ertesi gün aynı göreve devam ederken `git switch docs/kurulum` yeterlidir.

### 6. Değişikliklerini kontrol et ve kendi dalına gönder

Dosyalarını düzenle, kaydet ve yaptığın değişikliği test et. Aşağıdaki örnekte yalnızca `README.md` değişti. Kendi işinde ilgili dosya yollarını ve açıklamayı kullan.

```powershell
git status -sb
git diff -- README.md
git add -- README.md
git diff --cached --stat
```

İlk satırda kendi dalının adını, son komutun çıktısında yalnızca göndermek istediğin dosyaları gördüğünden emin ol. Ardından değişikliği yerel geçmişe kaydet (`commit`) ve GitHub'a gönder (`push`).

```powershell
git commit -m "Windows kurulum adımlarını açıkla"
git push -u origin HEAD
```

`HEAD` o anda açık olan dalı temsil eder. Ekibin çalışma kuralı, değişiklikleri kendi dalına gönderip inceleme sonrasında `main` ile birleştirmektir.

### 7. GitHub'da inceleme iste

1. [Pull Requests](https://github.com/CelilEnesAcun/City_games/pulls) sayfasında **New pull request** düğmesine tıkla.
2. **base** için `main`, **compare** için kendi dalını seç.
3. Değişen dosyaları kontrol et. **Create pull request** ile başlığı ve açıklamayı gir. Neyi değiştirdiğini ve nasıl test ettiğini yazıp isteği oluştur.
4. Celil'den inceleme iste. Düzeltme gerekirse aynı dalda yeni bir commit oluşturup `git push` çalıştır. Açık istek güncellenir.
5. İnceleme tamamlandığında Celil **Merge pull request** ile değişikliği `main` dalına ekler.

### 8. Ekibin son değişikliklerini bilgisayarına al

Kendi çalışmanı kaydettikten ve çalışma klasörünün temiz olduğunu kontrol ettikten sonra proje klasöründe şu komutları çalıştır.

```powershell
git switch main
git pull --ff-only
git status -sb
```

Bu işlem `main` dalında birleştirilen değişiklikleri indirir. Yeni bir görev için 5. adıma dön.

## Unreal Engine ile çalışırken

- Windows'ta Unreal projesini açanlar aynı motor sürümünü kullansın. Cüneyt, Ubuntu'da ortak kodu G++ ile test edebilir.
- Aynı haritayı (`.umap`) veya Blueprint dosyasını (`.uasset`) aynı anda iki kişi düzenlemesin. Başlamadan önce dosyayı kimin üstlendiğini paylaşın.
- `.uproject`, `Source/`, `Config/` ve `Content/` proje dosyalarıdır. `.gitattributes` içindeki dosya türlerini Git LFS yönetir. `Binaries/`, `Intermediate/`, `Saved/` ve `DerivedDataCache/` yerel kalır.

## Sık karşılaşılan sorunlar

| Belirti | Yapılacak işlem |
| --- | --- |
| `not a git repository` | PowerShell'de `Set-Location "$HOME\Projeler\City_games"` çalıştırıp `git status` ile tekrar kontrol et. |
| `Permission denied (publickey)` | 3b ve 3c adımlarını kontrol et. Açık anahtarın daveti kabul ettiğin GitHub hesabında kayıtlı olmalı. |
| SSH testi başarılı ama `push` reddediliyor | Testteki kullanıcı adını, daveti kabul ettiğini ve `git remote -v` çıktısındaki SSH adresini kontrol et. |
| Büyük dosyalar kısa metin dosyaları gibi görünüyor | Git LFS'yi kurduktan sonra proje klasöründe `git lfs install` ve `git lfs pull` çalıştır. |
| `git pull --ff-only` duruyor veya gönderim reddediliyor | `git status -sb` çıktısını ve hata mesajını ekiple paylaş. Dosyalarını silme veya zorla gönderim yapma. |


ben furkan
"
