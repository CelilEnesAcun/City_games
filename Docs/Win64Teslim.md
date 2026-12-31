# Furkan · UE 5.6.1 ve Win64 paket teslimi

@FurkanS19, [PR #21](https://github.com/CelilEnesAcun/City_games/pull/21) düzeltmelerini ve yeni piyon ile maç başlatma kontrollerini birlikte test etmeni rica ediyoruz. Yeni paketi **`fix/lan-session-validation`** dalından hazırla. Eski `v0.1-lan-test` paketini koru.

## 1. Çalışma kopyasını hazırla

Açık projedeki değişikliklerini kaydet ve Unreal Editor'ü kapat. Depo kökünde PowerShell 7 aç. Mevcut dalını değiştirmeden ayrı bir test klasörü oluşturmak için aşağıdaki komutları sırayla çalıştır. Bir adım hata verirse dur. Klasör zaten varsa farklı bir boş yol seç.

```powershell
git fetch origin --prune
git worktree add --detach ..\CityGames-Win64-QA origin/fix/lan-session-validation
Set-Location ..\CityGames-Win64-QA
git lfs pull
git status -sb
$sha = git rev-parse --short HEAD
$sha
```

Teslim raporunda bu kısa commit kimliğini kullan. `HEAD (no branch)` bu ayrı test kopyası için normal.

## 2. Editor'ü derle ve test et

```powershell
.\Scripts\BuildEditor.cmd --open
```

Motor bulunmazsa [kurulum yolunu belirt](../README.md). UE sürümü 5.6.1 olmalı. `CityBoardMap` açıldığında tahtayı kontrol et. Editor'ün **Output Log** komut alanında çalıştır.

```text
Automation RunTests CityGames.
```

Sekiz oyun testinin sonucunu kaydet. Özellikle `CityGames.FU2.PawnPlacementAndMultiPawn` ve `CityGames.FU5.LanSessionCapAndErrorRecovery` geçmeli. `CityGamesTools` harita ve kanıt dosyalarını yeniden yazar. Bunları paket için kullandığın kopyada çalıştırma. Editor'ü kapat ve `git status --short` ile takip edilen dosyaların değişmediğini kontrol et.

## 3. Win64 Development paketini al

Önceki pakette kullandığın `RunUAT.bat BuildCookRun` ayarlarıyla yeni bir klasöre paketle. Örnek komutta motor yolunu kendi kurulumuna göre değiştir.

```powershell
$ue = 'C:\Program Files\Epic Games\UE_5.6'
$proj = (Resolve-Path .\CityGames.uproject).Path
$out = Join-Path (Split-Path $PWD.Path -Parent) "CityGames-Win64-$sha"
& "$ue\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$proj" -noP4 -platform=Win64 -clientconfig=Development -build -cook -map=/Game/Maps/CityBoardMap -stage -pak -package -archive "-archivedirectory=$out" -utf8output
if ($LASTEXITCODE -ne 0) { throw 'Paketleme başarısız' }
```

## 4. Yeni paketi kontrol et

```powershell
$exe = Join-Path $out 'Windows\CityGames\Binaries\Win64\CityGames.exe'
.\Scripts\TestWin64Graphics.ps1 -GameExe $exe -Runs 2
.\Scripts\TestLanLoopback.ps1 -GameExe $exe
```

- Grafik kontrolünde DX11 ve DX12 ilk açılışlarını ayrı kaydet. Tahta, beş piyon ve arayüz görünmeli. Siyah ekran çıkarsa ilk görüntüyü sakla ve diğer testin sonucunu ayrıca bildir.
- Yerel ağ senaryosunda iki süreç üç turda eşleşmeli. P0'ın bakiyesi 652, P1'in bakiyesi 488 olmalı. Bu deneme iki fiziksel PC testinden ayrı.

## 5. Sonucu Celil'e ilet

[PR #21](https://github.com/CelilEnesAcun/City_games/pull/21) altına @CelilEnesAcun etiketli bir yorum yaz. Commit, UE sürümü, derleme sonucu, geçen/toplam test, DX11, DX12 ve yerel bağlantı sonuçlarını ekle. Bir adım takılırsa ilk hata satırını ve hangi adımda olduğunu paylaş.

Başarılı paketin tüm `Windows` klasörünü ZIP yap. Celil'e indirme bağlantısı ve SHA-256 değerini ilet. Mevcut sürümü değiştirme. Derleme klasörlerini, kişisel bilgi içeren günlükleri ve ZIP'i Git'e ekleme. Celil aynı paketle iki fiziksel PC ve 4–5 kişilik oturum kontrolünü koordine edecek.
