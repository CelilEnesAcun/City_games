# City Games

Windows için Unreal Engine 5 ve C++ ile geliştireceğimiz sıra tabanlı bir şehir ve ekonomi oyunu. Hedefimiz, aynı yerel ağdaki 4–5 oyuncunun birlikte oynayabileceği bir prototip hazırlamak.

**Ekibe yeni katıldıysan bu depoyu kendi bilgisayarına bir kez klonla.** Klonlama, proje dosyalarını ve sürüm geçmişini indirir. Sonraki güncellemeleri aynı klasörde `git pull` ile alırsın. ZIP indirmen veya yeni bir GitHub deposu açman gerekmez.

Depoda şu anda `README.md`, `.gitignore` ve `.gitattributes` var. Unreal projesi henüz eklenmedi. **İlk kurulum için 1–4. adımları tamamlaman yeterli.** Bir görev aldığında 5. adımdan devam et.

## İlk kurulum · Her bilgisayarda bir kez

### 1. GitHub davetini kabul et

1. [GitHub](https://github.com/) hesabına giriş yap ve kullanıcı adını Celil'e ilet.
2. Celil seni [City_games erişim ayarlarından](https://github.com/CelilEnesAcun/City_games/settings/access) **Collaborators → Add people** ile eklediğinde e-postandaki veya GitHub bildirimlerindeki daveti aç.
3. Depo adının `CelilEnesAcun/City_games` olduğunu kontrol et ve **Accept invitation** ile daveti kabul et.

Depo herkese açık olduğu için davetten önce de dosyaları indirebilirsin. Kendi dalını bu depoya göndermek için daveti kabul etmen gerekir. Herkes kendi hesabını kullanır.

### 2. Git ve Git LFS'yi kur

1. [Git for Windows](https://git-scm.com/download/win) kurulumunu tamamla. Git Credential Manager seçeneğini açık bırak.
2. Yeni bir PowerShell penceresi aç. Aşağıdaki komutları sırayla çalıştır.

```powershell
git --version
git lfs version
```

İki komut da sürüm numarası göstermeli. İkinci komut çalışmazsa [Git LFS](https://git-lfs.com/) kurulumunu yapıp PowerShell'i yeniden aç. Ardından büyük oyun dosyaları için Git LFS'yi etkinleştir.

```powershell
git lfs install
```

### 3. Projeyi kendi bilgisayarına indir

Aşağıdaki komutlar Windows kullanıcı klasöründe `Projeler\City_games` klasörünü oluşturur. Komutları aynı PowerShell penceresinde sırayla çalıştır.

```powershell
New-Item -ItemType Directory -Force -Path "$HOME\Projeler" | Out-Null
Set-Location "$HOME\Projeler"
git clone https://github.com/CelilEnesAcun/City_games.git
Set-Location .\City_games
git status -sb
git remote -v
```

- `git status -sb` çıktısında `## main...origin/main` görmelisin.
- `git remote -v` çıktısında `origin` adresi `CelilEnesAcun/City_games.git` ile bitmeli.
- Klasör zaten varsa tekrar klonlama. Mevcut klasörü açıp bu iki komutla bağlantıyı kontrol et.

Bu örnek HTTPS kullanır. GitHub giriş ekranı açılırsa daveti kabul ettiğin hesapla giriş yap. Herkese açık depolarda bu ekran ilk gönderim sırasında açılabilir.

<details>
<summary>Kendi SSH anahtarım GitHub'da zaten kayıtlı</summary>

Yukarıdaki `git clone` satırını şu komutla değiştir. İki klonlama komutundan yalnızca birini çalıştır.

```powershell
git clone git@github.com:CelilEnesAcun/City_games.git
```

Özel SSH anahtarını kimseyle paylaşma.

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

**İlk kurulum tamamlandı.** Henüz `.uproject` dosyası görmemen normal. Ekip ortak Unreal projesini eklediğinde 8. adımdaki komutlarla indirebilirsin. Ayrı bir Unreal projesi oluşturma.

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
4. Bir ekip arkadaşından inceleme iste. Düzeltme gerekirse aynı dalda yeni bir commit oluşturup `git push` çalıştır. Açık istek güncellenir.
5. İnceleme tamamlandığında ekipten biri **Merge pull request** ile değişikliği `main` dalına ekler.

### 8. Ekibin son değişikliklerini bilgisayarına al

Kendi çalışmanı kaydettikten ve çalışma klasörünün temiz olduğunu kontrol ettikten sonra proje klasöründe şu komutları çalıştır.

```powershell
git switch main
git pull --ff-only
git status -sb
```

Bu işlem `main` dalında birleştirilen değişiklikleri indirir. Yeni bir görev için 5. adıma dön.

## Unreal Engine ile çalışırken

- Ortak proje eklendiğinde ekipçe aynı Unreal Engine sürümünü kullanın. C++ derlemesi için MSVC ve Windows SDK gerekecek.
- Aynı haritayı (`.umap`) veya Blueprint dosyasını (`.uasset`) aynı anda iki kişi düzenlemesin. Başlamadan önce dosyayı kimin üstlendiğini paylaşın.
- `.uproject`, `Source/`, `Config/` ve `Content/` proje dosyalarıdır. `.gitattributes` içindeki dosya türlerini Git LFS yönetir. `Binaries/`, `Intermediate/`, `Saved/` ve `DerivedDataCache/` yerel kalır.

## Sık karşılaşılan sorunlar

| Belirti | Yapılacak işlem |
| --- | --- |
| `not a git repository` | PowerShell'de `Set-Location "$HOME\Projeler\City_games"` çalıştırıp `git status` ile tekrar kontrol et. |
| Gönderirken `403` veya `Permission denied` | Daveti kabul ettiğini, doğru hesabı kullandığını ve `git remote -v` çıktısındaki adresi kontrol et. SSH kullanıyorsan `ssh -T git@github.com` ile hesabını doğrula. |
| Büyük dosyalar kısa metin dosyaları gibi görünüyor | Git LFS'yi kurduktan sonra proje klasöründe `git lfs install` ve `git lfs pull` çalıştır. |
| `git pull --ff-only` duruyor veya gönderim reddediliyor | `git status -sb` çıktısını ve hata mesajını ekiple paylaş. Dosyalarını silme veya zorla gönderim yapma. |
