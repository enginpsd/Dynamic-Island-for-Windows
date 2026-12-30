# Dynamic Island for Windows

[English](README.md) · **Türkçe**

Windows ekranının üst ortasında duran küçük bir ada. Kapalıyken saati, günü ve hava durumunu gösterir. Fareyle üstüne gelince açılır: müzik ve şarkı sözleri, YouTube, uygulamaların ve dosyaların, arama ve takımının canlı maçları. Telefona hiçbir şey kurmadan, QR kodla telefonuna dosya da gönderir.

**[DynamicIsland.exe dosyasını indir](../../releases/latest/download/DynamicIsland.exe)** · Windows 10 (1809 ve üstü) ve Windows 11, 64 bit · tek dosya, yaklaşık 1 MB · yönetici izni istemez

![Bugün, Müzik, Maç, Puan, Arama ve Ayarlar, örnek veriyle](docs/tr.png)

## Kurulum

1. Yukarıdaki bağlantıdan `DynamicIsland.exe` dosyasını indir ve aç.
2. Dosya imzalı olmadığı için Windows SmartScreen uyarı gösterebilir. **Ek bilgi > Yine de çalıştır** de.
3. **Evet** dersen kurulur ve Windows ile birlikte başlar. **Hayır** dersen yalnız bu sefer çalışır.
4. Ligini seç, takımına tıkla. Futbol takip etmiyorsan geç ve Ayarlar'dan Maç sayfasını kapat.
5. Hava durumu için Bugün sayfasında şehrini yaz.

Kaldırmak için Windows Ayarları > Uygulamalar > **Dynamic Island for Windows** > Kaldır.

## Kullanım

| Ne yaparsan | Ne olur |
|---|---|
| Fareyle adanın üstüne gel | Açılır. Uzaklaşınca kapanır |
| Fare tekerleği | Sayfalar arasında geçer. Uzun listede önce listeyi kaydırır |
| Sağdaki simgeler | O sayfayı açar |
| Adayı yana sürükle | Ekranın üst kenarında yerini değiştirir |
| Sağ tık | Ara, Ayarlar, renk, takım, yenile, kapat |
| `Ctrl + Alt + Boşluk` | Her yerden aramayı açar ve kapatır |
| `Ctrl + Shift + F12` | Programı kapatır |
| Adanın üstüne dosya bırak | Dosyayı rafa koyar |

Tam ekran oyun ya da video açıkken ada kendiliğinden gizlenir.

## Sayfalar

### Bugün
Saat, tarih, hava durumu ve 4 günlük tahmin. Şehir, Ayarlar > Genel > Şehir'den değişir.

### Müzik
- Spotify'da çalan şarkıyı kapağıyla gösterir. Geri, duraklat ve ileri düğmeleri vardır, çubukta bir yere tıklayınca şarkı oraya sarar. Spotify çalmıyorsa tarayıcı gibi başka bir oynatıcıyı gösterir.
- **Mikrofon düğmesi:** şarkıyla birlikte ilerleyen sözler.
- **Ayar düğmesi:** genel ses ve her uygulamanın kendi sesi. Örneğin Spotify, oyun ve Discord'u ayrı ayrı ayarlarsın.
- Hesap bağlamak gerekmez. Spotify'ın bu bilgisayarda açık olması yeterli.

### YouTube
- YouTube'da ara ya da bir kez giriş yapıp hesabının ana sayfasında gez.
- **Çalanı ara**, o an çalan şarkıyı YouTube'da arar.
- Videoya tıklayınca varsayılan tarayıcında açılır.
- Google, gömülü sayfalarda girişi bazen reddeder. O zaman ok düğmesi YouTube'u kendi tarayıcında açar.

### Uygulamalar ve raf
- **Uygulamalar:** en çok kullandıkların, tek tıkla açılır. **Ekle** ile uygulama ya da klasör sabitlersin. Sabitlemek, kaldırmak ya da gizlemek için uygulamaya sağ tıkla.
- **Raf:** dosyaları kısa süre tutmak için. Dosyayı adanın üstüne bırak, sonra başka bir klasöre ya da programa sürükle. Dosya yerinden oynamaz, raf yalnız nerede olduğunu hatırlar. Açmak, klasörde göstermek ya da raftan çıkarmak için sağ tıkla.
- Biten indirmeler de rafa düşer.

### Telefona gönder
Fotoğraf, video ya da belgeyi uygulama, hesap ve kablo olmadan telefonuna atarsın:

1. Dosyayı adanın üstüne bırak, rafa düşsün.
2. Sağ tıklayıp **Telefona gönder**'i seç.
3. Çıkan QR kodu telefonunun kamerasıyla okut ve **İndir**'e dokun.

![Dört temada telefona gönder](docs/send.png)

Ada gönderimin yüzdesini gösterir, dosya ulaşınca kendiliğinden kapanır. Fotoğraf ve videolar telefonda önizlemeyle açılır, galeriye kaydetmek için fotoğrafa basılı tut. QR kod temanın rengine uyar.

Bilgisayar ve telefon aynı Wi-Fi'de ya da ev ağında olmalı. iPhone ve Android'de çalışır. Her seferinde tek dosya gönderilir, klasör gönderilmez.

### Maç
Üstte dört sekme var:
- **Maç:** sıradaki maç, kalan süre ve takımının son beş sonucu. Maç sırasında skor, dakika ve golleri atanlar görünür. Gol olunca ada kendiliğinden açılır.
- **Fikstür:** gelecek maçlar ve sonuçlar.
- **Puan:** lig tablosu ya da Şampiyonlar Ligi.
- **Goller:** gol krallığı.

Başka takım seçmek için sağ tık > **Takımı değiştir**.

## Arama

`Ctrl + Alt + Boşluk`'a bas ve yaz:

| Yaz | Sonuç |
|---|---|
| `spotify` | Uygulamayı açar |
| `1250*3` | 3750. Enter ile kopyalanır |
| `200 + %15` | 230 |
| `100 dolar` | Günlük kurla çevirir |
| başka bir şey | YouTube'da ya da internette arar |

Yukarı ve aşağı tuşlarıyla seç, Enter ile aç, Esc ile kapat.

## Adada beliren tepkiler

| Tepki | Ne yapar |
|---|---|
| Şarkı, ses ve pil | Yeni şarkıyı, ses değişimini, şarjı ya da azalan pili kısaca gösterir |
| Ses dalgası | Müzikle birlikte oynayan küçük çubuklar |
| Kapak rengi | Adayı albüm kapağının rengine hafifçe boyar |
| Ekran görüntüsü | Az önce aldığın görüntüyü gösterir. Tıklayınca açılır, sohbete ya da klasöre sürükleyebilirsin |
| Windows bildirimleri | Başlığı ve yazıyı gösterir, tıklayınca uygulama açılır. Windows ilk seferde izin ister |
| Biten indirmeler | İnen dosyayı gösterir, tıklayınca açılır. İnen bir programsa çalıştırılmaz, klasörde gösterilir |

Hepsi Ayarlar > Tepkiler'den tek tek kapatılabilir.

## Ayarlar

Adaya sağ tık > **Ayarlar**.

| Sekme | Ne değişir |
|---|---|
| **Genel** | Renk, boyut, kısayol, dil, şehir, Windows ile başlatma |
| **Sayfalar** | Hangi sayfaların görüneceği, takımın, maç sırasında kapalı adada skor |
| **Tepkiler** | Yukarıdaki tablodaki her tepki |
| **Hakkında** | Sürüm ve güncelleme, durum bilgisi, adayı ortaya alma, ayar klasörü |

**Renkler:** Siyah, Beyaz, Takım rengi ve Sıvı Cam. Takım rengi, takımının ana rengini kullanır. Sıvı Cam adanın arkasını bulandırır ve dördü içinde en çok kaynak kullanandır.

![Beyaz, iki takım rengi ve Sıvı Cam](docs/tr-renkler.png)

**Diller:** Türkçe, İngilizce, Almanca, Fransızca, İspanyolca, İtalyanca, Portekizce, Rusça ve Azerbaycanca. Sen seçene kadar Windows'un dilini kullanır.

**Güncelleme:** günde bir kez bu sayfaya bakar ve yeni sürüm varsa haber verir. Sen tıklamadan bir şey inmez. İnen dosya, GitHub'ın yayınladığı SHA-256 özetiyle karşılaştırılmadan kurulmaz.

## Bir şey çalışmıyorsa

| Sorun | Dene |
|---|---|
| Şarkı görünmüyor | Şarkıyı telefonda değil, bu bilgisayardaki Spotify'da başlat |
| Bildirimler gelmiyor | Windows Ayarları > Gizlilik > Bildirimler'den izin ver |
| Kısayol çalışmıyor | Başka bir program kullanıyor olabilir. Ayarlar > Genel > Kısayol'dan başkasını seç |
| Kamera QR'ı okumuyor | Bazı eski kameralar koyu zemindeki açık renkli kodu okuyamaz. Koda tıklayınca klasik siyah beyaza döner, tercihin hatırlanır |
| QR'ı okuttum, telefonda sayfa açılmıyor | İkisi de aynı Wi-Fi'de olmalı, misafir ağı olmaz. Windows ilk seferde ağ izni sorabilir, izin ver. Kaçırdıysan: Windows Güvenliği > Güvenlik duvarı > Bir uygulamaya güvenlik duvarını geçme izni ver, `DynamicIsland` satırında kullandığın ağ türünü işaretle |
| Şarkı sözü yok | Her şarkı söz arşivinde bulunmuyor |
| Ada yanlış yerde | Ayarlar > Hakkında > Adayı ortaya al |
| Başka bir sorun | Ayarlar > Hakkında > Durum bilgisi'ndeki yazıyla bir [kayıt aç](../../issues) |

## Gizlilik

Hesap yok, takip yok. Program internete yalnız adada gördüğün şeyler için bağlanır:

- **Hava durumu:** yazdığın şehir Open-Meteo'ya, o yanıt vermezse MET Norway'e gönderilir. Konumun otomatik bulunmaz.
- **Şarkı sözleri:** şarkının adı ve sanatçısı, yalnız sözler ekrandayken LRCLIB'e gönderilir.
- **Maçlar, kurlar ve güncelleme:** aşağıdaki kaynaklara yapılan düz istekler.
- **Bildirimler ve Sıvı Cam:** yalnız bellekte işlenir, kaydedilmez ve gönderilmez.
- **Telefona gönder:** dosya kendi ağından doğrudan telefonuna gider. Adres her seferinde rastgeledir, yalnız o dosyayı verir ve ekranı kapatınca çalışmaz. Bağlantı şifreli değildir (düz HTTP), bu yüzden herkese açık Wi-Fi'de özel dosya gönderme.
- **YouTube:** kendi tarayıcındaki çerezler okunmaz. Adada giriş yaparsan oturum bilgisayarında kalır.

Windows'un sistem dosyalarını değiştirmez. Yazdığı yerlerin tamamı:

| Yer | Ne |
|---|---|
| `%LOCALAPPDATA%\Programs\DynamicIsland` | Program |
| `%LOCALAPPDATA%\DynamicIsland` | Ayarlar, logolar, son 10 ekran görüntüsü, YouTube oturumu |
| `HKCU\...\CurrentVersion\Run` | Windows ile başlama |
| `HKCU\...\Uninstall\DynamicIsland` | Windows uygulama listesindeki kaydı |

## Geliştiriciler için

Saf C++17 ve Win32, Electron ya da .NET yok. Tarayıcı motoru (WebView2) yalnız YouTube sayfası kullanılırken çalışır, bir dakika sonra kapanır.

Linux ya da WSL'de derleme:

    sudo apt install g++-mingw-w64-x86-64 cmake
    cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=cmake/mingw.cmake
    cmake --build build

Kendi derlemende güncelleme denetimi için `-DISLAND_REPO=sahip/depo` ekle. GitHub Actions bunu kendisi yapar.

**Sessiz kurulum:** `DynamicIsland.exe --silent` hiç pencere açmadan kurar, `DynamicIsland.exe --kaldir --silent` programı ayarlarıyla birlikte kaldırır.

**Yeni sürüm:** `src/app.h`, `res/app.rc` ve `res/app.manifest` içindeki sürümü artır, `main` dalına gönder. O sürüm daha önce yayınlanmadıysa Actions exe'yi derler ve yayınlar.

**Çeviriler:** `tools/ceviriler.txt` dosyasını düzenle, `python3 tools/dil-tablosu.py` ile tabloyu yenile, `python3 tools/sigar-mi.py` ile yazıların sığdığına bak.

**Ayar klasörü** (Ayarlar > Hakkında > Ayar klasörü; değişiklikten sonra programı yeniden başlat):
- `ayar.ini`: `takim` ESPN takım numarası, `lig` ESPN lig kodudur.
- `ek-maclar.txt`: kaynağın vermediği kupa maçları elle eklenir.
- `turnuva`: turnuva logolarının yerine geçen saydam PNG'ler, örneğin `super-lig.png`.

## Veri ve lisans

Hava durumu: [Open-Meteo](https://open-meteo.com) (ücretsiz hizmeti ticari olmayan kullanım içindir) ve [MET Norway](https://api.met.no) (CC BY 4.0). Şarkı sözleri: [LRCLIB](https://lrclib.net). Kurlar: [Frankfurter](https://frankfurter.dev). Maç verileri ESPN, FotMob ve SofaScore'un belgelenmemiş adreslerinden, turnuva logoları hizliresim.com'dan gelir. Haber verilmeden değişebilir ya da kapanabilirler.

Kod [MIT lisanslıdır](LICENSE). Yazı tipi, [Inter](https://rsms.me/inter)'in adı değiştirilmiş ve küçültülmüş hâlidir, SIL Open Font License ile dağıtılır (`res/fonts/OFL-Inter.txt`). `WebView2Loader.dll` Microsoft'undur (`res/WebView2-LICENSE.txt`).

Bu bağımsız bir projedir. Apple, Microsoft, Spotify, Google, hiçbir kulüp ya da veri sağlayıcıyla bağlantısı yoktur. Dynamic Island, Apple Inc.'in ticari markasıdır. Takım adları ve logoları sahiplerine aittir.
