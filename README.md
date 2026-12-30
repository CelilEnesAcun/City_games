# City Games

Windows için Unreal Engine 5 ve C++ ile geliştireceğimiz sıra tabanlı bir şehir ve ekonomi oyunu. Hedefimiz, aynı yerel ağdaki 4–5 oyuncunun birlikte oynayabileceği bir prototip hazırlamak.

Depo şu anda ekip çalışması için hazırlanıyor. Unreal projesi ve oyun kodu henüz eklenmedi.

## İlk kurulum

Git ve Git LFS kurulu olmalı. Her ekip üyesi kendi GitHub hesabını ve kendi SSH anahtarını kullanır.

```powershell
git lfs install
git clone git@github.com:CelilEnesAcun/City_games.git
cd City_games
```

## Bir değişiklik gönderirken

1. Üstlendiğin işi ekiple paylaş. Aynı haritayı veya Blueprint dosyasını aynı anda iki kişi düzenlemesin.
2. Güncel `main` dalından yeni bir dal aç. Aşağıdaki örnekte dal adı `feature/kamera`.

```powershell
git switch main
git pull --ff-only
git switch -c feature/kamera
```

3. Değişikliği test et. `git status` ile dosyaları kontrol et ve yalnızca ilgili dosyaları `git add` ile seç.
4. `git diff --cached --stat` ile seçimini doğrula. Ardından commit oluşturup dalını gönder.

```powershell
git commit -m "Üstten görünüm kamerasını ekle"
git push -u origin feature/kamera
```

5. GitHub'da `main` dalına bir Pull Request aç. Neyi değiştirdiğini ve nasıl test ettiğini yaz. Bir ekip arkadaşı inceleyince birleştirin.

## Dosya paylaşımı

`.uproject`, `Source/`, `Config/` ve `Content/` proje oluşturulduğunda depoya eklenir. Git LFS, `.gitattributes` içindeki harita, varlık ve kaynak dosyalarını yönetir. Üretilen `Binaries/`, `Intermediate/`, `Saved/` ve `DerivedDataCache/` dizinleri yerel kalır.
