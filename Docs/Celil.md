# Celil · Proje, oyun akışı ve ağ

[Ortak plan](Plan.md) · [Cüneyt](Cuneyt.md) · [Furkan](Furkan.md)

İlk dalın `setup/ue-project`. Windows derlemesini Furkan inceler. Cüneyt ortak C++ testlerini Ubuntu'da doğrular. Sonraki her madde için ayrı bir dal ve Pull Request aç.

- [ ] **CE0 · Ortak C++ projesi.** Windows bilgisayarlarında kullanılacak UE5 sürümünü ve modül adını ekiple belirle. Tek bir boş Windows C++ projesi oluştur. `.uproject`, kaynaklar ve gerekli ayarları ekle. Gerçek sürümü, dosya yolunu ve derleme adımlarını README'ye yaz. `Shared/CityRoute.h` için ortak testleri çalıştır. **Test** — Editor açılır, üretilen klasörler Git'e girmez. Furkan'dan Windows Editor, Cüneyt'ten Ubuntu rota testi sonucunu al.
- [ ] **CE1 · Tahta üretimi.** `Board/` içinde `ABoardGenerator` oluştur. Kare merkezleri için `CityGames::GetTilePosition` sonucunu dünya koordinatlarına dönüştür. Ortak bir `SceneRoot` altında taban, normal kareler ve köşeleri ayrı bileşenlerde tut. `OnConstruction` sırasında eski örnekleri temizle. **Test** — Details panelinden ölçüler iki kez değiştirildiğinde log hâlâ 36 normal kare ve 4 köşe gösterir.
- [ ] **CE2 · Kare konumu.** CU2'deki veri sırasını tahta geometrisine bağla. Furkan'ın kullanacağı indeks üzerinden dünya konumu sorgusunu ekle. **Test** — 0 ve 39 komşudur, 0–39 arası merkezler benzersizdir. Geçersiz indeks güvenli biçimde reddedilir.
- [ ] **CE3 · Sıra yönetimi.** GameMode içinde oyuncu ve tur doğrulamasını yap. CU3'teki hesabı kullanarak sunucuda zar sonucunu ve oyuncu indeksini güncelle. **Test** — İki oyuncuyla aynı turda ikinci isteğin ve sıra dışı isteğin reddedildiğini göster.
- [ ] **CE4 · Satın alma ve kira.** CU4 kurallarını sunucudaki oyuncu durumuna bağla. İşlemin geçerli tur ve kareye ait olduğunu doğrula. **Test** — Aynı satın alma isteğini iki kez gönder. Para bir kez düşmeli ve tek sahip görünmeli.
- [ ] **CE5 · LAN oturumu.** Kararlaştırılan yöntemle host ve katılma akışını kur. PlayerController üzerinden sunucu isteklerini doğrula. GameState ve PlayerState ile durumu paylaş. **Test** — İki PC'de bir tur tamamla. Beş oyuncu sınırını ve geçersiz sıra isteğini ayrıca kontrol et.
- [ ] **CE6 · Oturum geçişleri.** Menü, bağlantı, oyun başlangıcı ve ayrılma durumlarını arayüze bildir. **Test** — Başarısız bağlantının ardından uygulamayı kapatmadan tekrar katıl.
- [ ] **CE7 · Oyun sonu ve kopma.** CU7'deki bitiş kurallarını ve ekibin belirlediği bağlantı kesilme davranışını uygula. **Test** — 4–5 oyuncuyla aktif oyuncu ayrıldığında ve oyun bittiğinde sunucu ile istemcilerde aynı sonucu doğrula.
