# Win64 paket kontrolü

## v0.2 · 1ebef54

[Furkan'ın teslimi](https://github.com/CelilEnesAcun/City_games/pull/21#issuecomment-8248381202) · [Win64 Development paketi](https://github.com/CelilEnesAcun/City_games/releases/tag/v0.2-lan-test-1ebef54)

Furkan UE 5.6.1 derlemesinde sıfır hata ve uyarı, oyun otomasyonunda 8/8 başarı bildirdi. İndirilen `CityGames-Win64-1ebef54.zip` için hesaplanan SHA-256 değeri teslimle eşleşti.

```text
6819C057819A192D7928FFFE72FC6FF3EBB22C58A30C08E20866E8688565973A
```

| Kontrol | Furkan | Celil |
| --- | --- | --- |
| DX11, iki açılış | 121/121, 121/121 | 121/121, 121/121 |
| DX12, iki açılış | 0/121, 0/121 | 0/121, 0/121 |
| Aynı bilgisayarda üç tur | Geçti | Geçti |

Her iki makinedeki yerel denemede P0 üçüncü karenin sahibiydi. Bakiyeler 652 ve 488 oldu. İki bilgisayar henüz birbirine bağlanmadı. Fiziksel LAN testinde `-dx11` kullan. Arşivde oyun doğrudan `CityGames/Binaries/Win64/CityGames.exe` altında.

**Furkan'ın sıradaki görevi** DX12'de siyah tahtanın nedenini ayrı bir dalda araştır. Aynı sahnede yalnızca tek ayarı değiştirerek dene. Düzeltme önerisinde kullanılan GPU, sürücü, RHI, ilk açılış ve tekrar sonuçlarını belirt. DX11 ve DX12 için ikişer görüntüde en az 100/121 örnek ve beş görünür piyon bekleniyor. Mevcut paketi koru.

## Önceki paket

[Yayımlanmış v0.1-lan-test](https://github.com/CelilEnesAcun/City_games/releases/tag/v0.1-lan-test) · [8ded6bf](https://github.com/CelilEnesAcun/City_games/commit/8ded6bf) · Windows · NVIDIA GeForce RTX 3060 Laptop GPU

İndirilen arşivin SHA-256 değeri doğrulandı.

```text
38359e6644221214915abf19568766bdc86825cef3c137f7d47995ccc4e98554
```

## Tahta ve piyonların görünürlüğü

Aynı beş oyunculu sahnede iki grafik modu da başarı koduyla kapandı. İlk DX12 görüntüsünde kullanıcı arayüzü ve etiketler göründü ancak tahta ve piyonlar siyahtı. Sonraki denemelerde sorun tekrarlanmadı. Nedeni henüz belirlenmedi. LAN kontrolünde şimdilik DX11 kullan.

| Deneme | Aydınlık örnek sayısı | Görüntü |
| --- | --- | --- |
| DX11, ilk açılış | 121/121 | [Tahta görünüyor](win64-dx11.png) |
| DX12, ilk açılış | 0/121 | [Tahta siyah](win64-dx12.png) |
| DX12, ilk komutla tekrar | 121/121 | [Tahta görünüyor](win64-dx12-retry.png) |

### Tekrarlama

Win64 Development paketini çıkar. Depo kökünde PowerShell 7 aç. Aşağıdaki örnekte paketin içindeki gerçek oyun dosyasının yolunu kullan.

```powershell
.\Scripts\TestWin64Graphics.ps1 -GameExe 'D:\CityGames\Binaries\Win64\CityGames.exe' -Runs 2
```

Her turda DX11 ve DX12 ayrı açılır. Betik, günlükten kullanılan grafik modunu doğrular ve tahtanın ortasındaki 121 pikseli ölçer. RGB toplamı 45'i geçen piksel sayısı 100'den azsa test hata verir. Bu eşik mevcut kamera ve tahta rengi için seçildi. Piyonları ve menüleri ayrıca gözle incele. Çıktılar `Saved/GraphicsQA/` altında her çalıştırma için ayrı klasöre yazılır.

İki turluk otomatik tekrarda dört görüntünün her biri 121/121 aldı. Bu sonuç ilk açılış hatasının giderildiğini göstermiyor.

## Üç turluk bağlantı kontrolü

[Yerel kontrol](../LanTesti.md) sırasında tek Windows bilgisayarda iki ayrı süreç DX11 ile `127.0.0.1:17883` üzerinden bağlandı. İkisi de başarıyla kapandı. `Scripts/compare_lan.py` üç turun ve maç özetlerinin eşleştiğini doğruladı. P0 birinci karede 652, P1 üçüncü karede 488 bakiye ile bitirdi.

PowerShell 7 ile `TestLanLoopback.ps1` hem varsayılan 17883 portunda hem de 17884 portunda geçti. İki denemede de 3. karenin sahibi P0 idi.

Bu paket daha sonraki lobi ve piyon düzeltmelerini içermiyor. Güncel daldan yeni paket alındığında grafik kontrolünü, [iki bilgisayarda LAN testini](../LanTesti.md) ve 4–5 oyunculu oturumu tamamla.
