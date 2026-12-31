# v0.9 HUD ve stüdyo doğrulaması

| Kontrol | DX11 | DX12 |
|---|---|---|
| Zar kartı ve START karesi, 1280×720 | [Görüntü](zar-720p-dx11.jpg) | [Görüntü](zar-720p-dx12.jpg) |
| Tahta, ışık ve zar kartı, 1920×1080 | [Görüntü](zar-1080p-dx11.jpg) | [Görüntü](zar-1080p-dx12.jpg) |
| Beş kişilik maç sonucu, 640×420 | [Görüntü](sonuc-640x420-dx11.jpg) | [Görüntü](sonuc-640x420-dx12.jpg) |

Görüntüler, fareyle seçim ve ses düğmelerinin son entegrasyonundan önce, v0.9 HUD ve stüdyo düzeniyle alındı. Son entegrasyon UE 5.6.1 Editor derlemesi ve CityGames otomasyonu ile kontrol edildi.

- #98 kapsamında açık artırma ve takas sunucu işlemlerine bağlandı. Modalların oyuncular arası görsel kabulü bekliyor.
- #99 kapsamında tapu incelemesi, hapishane ve borç eylemleri, yönetim düğmeleri, ses ve animasyon hızı bağlandı. Çözünürlükler arası tooltip kabulü bekliyor.
- #100 istatistikleri şu anda HUD’ın gözlediği oturum olaylarından geliyor. SQLite maç kimliği ve analitik sonucunun HUD’a bağlanması ile yeni maç akışı bekliyor.
