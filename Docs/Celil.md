# Celil · Geliştirme ve kabul

[Ortak plan](Plan.md) · [LAN testi](LanTesti.md) · [Açık PR'lar](https://github.com/CelilEnesAcun/City_games/pulls)

## Son düzeltmeler

- [x] **FU5** · LAN başlatma isteğini lobi aşamasıyla sınırla. Tekrar geldiğinde tur raporu, bekleyen teklif ve sonuç korunsun.
- [x] **FU2** · Ayrılan kişinin yerine gelen oyuncuya boş piyon profili ver. Ağ kimliği korunsun.
- [x] **CU10** · Kayıtlı 40 kareyi, dokuz piyon konumunu ve 12 turluk maçın sonuçlarını doğrula. Host ve istemci kayıtlarında ilk farkı bulmayı otomatikleştir.

## Unreal ve gerçek oturum

- [x] [Furkan'ın paket tesliminde](Win64Teslim.md) commit, UE 5.6.1 derlemesi, FU2 ve FU5 dahil sekiz oyun testinin sonuçlarını incele.
- [x] [Yayımlanmış pakette](Evidence/Win64-Paket-Kontrolu.md) iki yerel süreci ve DX11 ile DX12 görüntülerini kontrol et.
- [x] [1ebef54 paketinin](Evidence/Win64-Paket-Kontrolu.md) SHA-256 değerini doğrula, yerel bağlantı ve grafik kontrollerini tekrarla.
- [ ] İki fiziksel PC'de aynı paketi `-dx11` ile kullanarak [LAN rehberini](LanTesti.md) uygula.
- [ ] Gerçek 4–5 oyunculu oturumda ayrılma, iflas, kazanan ve sıralamayı karşılaştır. Test edilen commit'i ve ilk farkı kaydet. Doğrulama sonrası birleştirme kararını ver.
