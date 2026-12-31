# City Games · İlk oynanabilir LAN sürümü

İlk teslim tek bir `CityBoardMap` haritasında, klasik kurallarla oynanan bir Win64 Development maçıdır. İki fiziksel bilgisayarda bağlantıyı ve bir tam maçın temel akışını doğruladıktan sonra aynı paketi 4–5 kişiyle deneyin. İlk paket için DX11 kullanın. Avrupa teması, açık artırma, takas ve bina yönetimi bu teslimin dışında.

## Görev dağılımı

| Sorumlu | Teslim |
| --- | --- |
| Furkan (@FurkanS19) | Bu dalın commit’ini UE 5.6.1 ile derle, `CityGames.` otomasyonunu çalıştır ve klavye akışını iki süreçte elle dene. Aynı commit’ten Win64 Development ZIP, SHA-256 ve test sonuçlarını paylaş. |
| Cüneyt (@cuneyt-g13) | Klasik modun ortak C++ testlerini çalıştır. Satın alma ve kira, bekleyen teklifte bağlantı kesilmesi ve 4–5 oyunculu bitiş için beklenen sonuçları kaydet. Paket raporlarındaki ilk sapmayı incele. |
| Celil | Paketin SHA-256 değerini doğrula. İki fiziksel PC’de kurulum ve kısa maç kontrolünü, ardından 4–5 kişilik tam maçı koordine et. Sonucu paket commit’iyle kaydet. |

## Paketi aç ve oyna

1. Her bilgisayarda aynı ZIP’in tamamını çıkar. Aşağıdaki komutları paketteki `CityGames\Binaries\Win64` klasöründe çalıştır.
2. Kurucu oyunu açar ve **F5** ile LAN odasını başlatır. Kurucunun yerel IPv4 adresini diğer oyuncularla paylaşın.

   ~~~powershell
   .\CityGames.exe -dx11 -windowed
   ~~~

3. Katılımcılar aşağıdaki örnek IP adresini kurucunun adresiyle değiştirir ve oyunu açar. Varsayılan port `7777`.

   ~~~powershell
   .\CityGames.exe '192.168.1.20:7777' -dx11 -windowed
   ~~~

4. Kurucu lobi listesinden oyuncuları kontrol eder ve **Enter** ile maçı başlatır. Her oyuncu 500 birimle başlar. Tur sınırı 40.
5. Sırası gelen oyuncu **Boşluk** ile zar atar. Satın alma teklifi gelirse **B** ile alır veya **P** ile geçer. Sahipli kareye gelindiğinde kira otomatik ödenir.
6. Sonuç ekranında kazananı ve sıralamayı karşılaştırın. **Backspace** sonuç ekranından yerel lobiye döner. Yeni bir LAN maçı için kurucu yeniden **F5** ile oda açar ve katılımcılar tekrar bağlanır.

## Kabul sırası

- **Aynı PC, iki süreç.** Kurucu ve istemcinin lobide göründüğünü, yalnız kurucunun maçı başlattığını ve yalnız sırası gelen kişinin işlem yapabildiğini kontrol edin.
- **İki fiziksel PC.** Bir satın alma ve bir kira ödemesinden sonra iki tarafta tur, bakiye, konum ve mülk sahibini karşılaştırın. Bir oyuncu ayrıldığında oyunun doğru şekilde sonuçlandığını veya kalan oyuncularla devam ettiğini kontrol edin.
- **4–5 oyuncu, tam maç.** 40 tur veya doğal bitiş sonunda tüm ekranlarda aynı kazanan ve sıralama görünmeli. Maç sonu lobi dönüşünü de deneyin.

Ağ senaryosunun otomatik kontrolü ve rapor alma komutları [LAN testi rehberinde](LanTesti.md).

## Menüden otomatik oda bulma

1. Aynı sürümü kullanan ve aynı yerel ağa bağlı bilgisayarlarda oyunu aç.
2. Kurucu **Oda Kur** ile lobi açsın. Diğer her oyuncu **Odaya Katıl** ekranına girsin. Tek bir açık oda bulunursa oyun otomatik bağlanır. Birden fazla açık oda varsa listeden birini seç.
3. Oda bulunamazsa **Yeniden Tara** ile aramayı tekrarla veya kurucunun IP adresi ve oyun portunu elle gir. Oda keşfi UDP 17777 kullanır. Maç bağlantısı kurucunun oyun portunu (varsayılan 7777) kullanır.
4. İki fiziksel bilgisayarda tek oda, birden çok oda ve oda bulunamayan durumları dene. Dolu veya başlamış maçlara yeni otomatik bağlantı önerilmemeli.
