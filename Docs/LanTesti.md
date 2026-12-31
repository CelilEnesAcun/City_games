# İki bilgisayarda LAN testi

İki Windows bilgisayarda aynı Win64 **Development** paketini ve aynı depo sürümünü kullan. Güncel [v0.2 paketi](https://github.com/CelilEnesAcun/City_games/releases/tag/v0.2-lan-test-1ebef54) `1ebef54` koduna ait ve yeni lobi düzeltmelerini içeriyor. [SHA-256 kontrolünden](Evidence/Win64-Paket-Kontrolu.md) sonra `-dx11` ile kullan. Önceki [v0.1-lan-test](https://github.com/CelilEnesAcun/City_games/releases/tag/v0.1-lan-test) paketi `8ded6bf` koduna ait. Bu pakette sonraki maç başlatma ve piyon düzeltmeleri yok. Kabul testinde v0.2 kullan.

## Tek bilgisayarda hızlı kontrol

Önce aynı paketin iki kopyasını yerel olarak çalıştırabilirsin. Paketi bir kez çıkarman yeterli. Depo kökünde PowerShell 7 aç ve `Binaries\Win64` altındaki oyun dosyasını göster.

```powershell
.\Scripts\TestLanLoopback.ps1 -GameExe 'D:\CityGames\Binaries\Win64\CityGames.exe'
```

Betik DX11 ile sunucuyu başlatır. Sunucu belirtilen portu dinlemeye başladığında istemci `127.0.0.1` adresine bağlanır. Varsayılan 17883 portu doluysa örneğin `-Port 17884` ekle. Üç tur sonunda raporların aynı olması, P0'ın 1. karede 652, P1'in 3. karede 488 bakiyeyle durması ve 3. karenin P0'a ait olması gerekir.

Her denemenin raporları ve günlükleri `Saved/CityGamesLogs/` altında ayrı bir klasöre yazılır. Fark çıkarsa aynı klasördeki `host.txt` ve `client.txt` dosyalarını aşağıdaki karşılaştırma komutuyla incele. Bu kontrol fiziksel ağ bağlantısını sınamaz.

## İki bilgisayarda üç turluk otomatik kontrol

1. İki makinede de paketi tamamen çıkar. PowerShell'de depo köküne geç. Komutlardaki oyun yolunu ve örnek IP adresini kendi ortamına göre değiştir.
2. İstemci komutunu önceden hazırla. Her iki komutun sonuna `-Preview` ekleyerek oyunu açmadan parametreleri denetleyebilirsin.
3. İlk PC'de sunucuyu başlat.

```powershell
.\Scripts\RunLanCheck.ps1 -Role host -GameExe 'D:\CityGames\CityGames\Binaries\Win64\CityGames.exe'
```

4. Harita açılınca ikinci PC'de istemciyi başlat. Senaryo 35 saniyede zaman aşımına uğrar. Varsayılan port 7777. İstersen iki komuta da aynı `-Port` değerini ekle.

```powershell
.\Scripts\RunLanCheck.ps1 -Role client -ServerAddress 192.168.1.20 -GameExe 'D:\CityGames\CityGames\Binaries\Win64\CityGames.exe'
```

5. Başlatıcı DirectX 11 kullanır. Her bilgisayar, raporundaki tur sırasını, zarları, bakiyeleri, konumları ve mülk sahiplerini [CU10 örneğiyle](Evidence/cu10-lan-host-log.txt) karşılaştırır. Hata mesajındaki satır numarasını raporda incele. Oyuncu adları ve açıklama metinleri bu kontrolde dikkate alınmaz. İki raporu ayrıca birbiriyle karşılaştır. Paket içindeki test modu iki oyuncu gelince satın alma, kira ve 39 → 0 → 1 geçişini oynatır. İki süreç de kendiliğinden kapanır. Her bilgisayarda `Saved/CityGamesLogs/` altında zaman damgalı bir rapor oluşur.
6. İki raporu aynı bilgisayarda topla. Aşağıdaki örnekteki adları gerçek dosya adlarıyla değiştir. Ubuntu'da `python` yerine `python3` kullanılabilir.

```powershell
python Scripts/compare_lan.py Saved/CityGamesLogs/host.txt Saved/CityGamesLogs/client.txt
```

Çıkış kodu `0` eşleşme, `1` farklı sonuç, `2` geçersiz veya eksik dosya anlamına gelir. Üçüncü turun sonunda P0 için 652 ve P1 için 488 beklenir. İki dosyadaki oyuncu adları ve son özet de aynı olmalı. Gerçek kişi ve makine adlarını paylaşmadan önce iki kayıtta aynı takma adları kullan.

## Dört veya beş oyuncunun kayıtlarını karşılaştırma

Aynı maçın aynı turunda her bilgisayardan ayrı rapor al. Sunucuyu ilk sırada, istemcileri katılım sırasıyla ver. Dört oyunculu maçta son dosyayı çıkar.

```bash
python3 Scripts/compare_lan.py host.txt client1.txt client2.txt client3.txt client4.txt
```

Her farklı istemci için ilk fark ayrı yazılır. İstemci numarası komuttaki dosya sırasıdır. Normal `CityExportLog` çıktısı ekran sıralaması içermez. Bu durumda ekranları ayrıca karşılaştır. [Beş oyunculu örnek](Evidence/cu10-5player-endgame-log.txt) gibi sıralama içeren raporlarda araç ekranın görünürlüğünü, kazananı, oyuncu listesini ve her sıranın içeriğini kontrol eder.

## Manuel kabul

- İki fiziksel bilgisayardaki üç turluk testin ardından farklı bir oturumda 4–5 oyuncuyla dene. Tek PC üzerinde çalışan iki süreç yalnızca yerel bağlantıyı doğrular.
- Beş kişilik lobide bir misafir ayrılsın ve biri yeniden katılsın. Beş farklı piyon etiketi görünmeli. Bir oyuncu oyun sırasında ayrıldığında diğer oyuncuların görünümü değişmemeli.
- Kurucu `CityStartMatch 500 40` ile maçı başlatsın. İlk satın alma teklifinde ve ilk tur sonunda komutu yinelemek teklifi, mülkleri, bakiyeleri ya da geçmişi sıfırlamamalı.
- İflas, kopma ve tur sınırında kazananı ve sıralamayı karşılaştır. Her iki makinede aynı tur tamamlandıktan sonra `CityExportLog host.txt` ve `CityExportLog client.txt` kullan. Bu dosyalar oyunun kendi `Saved/CityGamesLogs` klasörüne yazılır.
- Test edilen commit'i, paket sürümünü, oyuncu sayısını, kullanılan grafik modunu ve varsa ilk farkı kaydet. DirectX 12'de siyah görüntü sorununu ayrıca yeniden dene.
