# Cevirilerin adadaki yerine sigip sigmadigini olcer
import os
from PIL import ImageFont
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
L = ["en", "de", "fr", "es", "it", "pt", "ru", "az"]
F = {(s, b): ImageFont.truetype("res/fonts/inter-%s.ttf" % ("semibold" if b else "regular"), s * 10) for s in (12, 13, 14, 15, 16, 17) for b in (0, 1)}
w = lambda t, s, b: F[s, b].getlength(t) / 10
T = {}
for l in open("tools/ceviriler.txt", encoding="utf-8"):
    if l[0] == "#" or "=>" not in l: continue
    k, v = l.rstrip("\n").split("=>", 1); v = v.split("|"); T[k] = [v[i] if i < len(v) and v[i] else v[0] for i in range(8)]
R = []  # (yazilar, punto, kalin, en)
def add(size, bold, room, *keys): R.append((keys, size, bold, room))
add(13, 0, 296, "Birazdan tekrar denenecek", "Birkaç saniye sürebilir", "İnterneti kontrol edip buraya tıkla", "Yeni fikstür açıklanınca burada", "Enter ile kaydet, Esc ile vazgeç", "Hava durumunu görmek için şehrini seç", "Hava durumu alınıyor", "Sözler aranıyor", "Bu şarkı enstrümantal", "Sözlere ulaşılamadı, internet yok olabilir", "Bu şarkının sözleri bulunamadı", "Şarkı çalınca sözler burada", "Ses aygıtı bulunamadı", "Microsoft Edge WebView2 bulunamadı", "İlk açılış birkaç saniye sürebilir", "Dosyayı adanın üstüne sürükleyip bırak", "Bu şehir bulunamadı, başka türlü yazmayı dene")
add(15, 1, 296, "Veri alınamadı", "Takımlar alınamadı", "Takımlar alınıyor", "Planlı maç yok", "YouTube burada açılamadı", "YouTube açılıyor", "Raf boş", "Uygulamalar alınıyor", "Tablo alınamadı", "Liste alınamadı")
add(14, 0, 238, "Müzik", "Uygulamalar ve raf", "Maç", "Maç sırasında skoru göster", "Windows ile başlat", "Şarkı, ses ve pil", "Ses dalgası", "Kapak rengi", "Ekran görüntüsü", "Windows bildirimleri", "Biten indirmeler", "Yeni sürümü haber ver")
add(14, 0, 270, "Durum bilgisi", "Adayı ortaya al", "Ayar klasörü")
add(14, 1, 220, "Ekran görüntüsü")
add(12, 0, 164, "Tıkla aç, sürükle paylaş"); add(12, 0, 252, "Güncellenemedi, sonra tekrar dene", "Güncellemek için tıkla")
add(13, 1, 116, "Şarj oluyor", "Pil azaldı", "Pilden çalışıyor")
add(14, 1, 148, "Rafa koy", "Uygulamalara ekle"); add(12, 0, 148, "Sonra başka yere sürükle", "Tek tıkla aç")
add(13, 1, 112, "Spotify'ı aç", "Tarayıcıda aç"); add(13, 1, 80, "Şehir seç"); add(16, 1, 170, "Takımını seç")
add(16, 1, 184, "Çalan bir şey yok"); add(13, 0, 184, "Spotify'da bir şarkı başlat")
add(13, 0, 160, "uygulamayı açar", "hesaplar", "yüzde ekler", "çevirir"); add(14, 0, 270, "Uygulama, hesap ya da döviz"); add(12, 0, 96, "günlük kur", "Enter ile kopyala", "Kopyalandı")
add(12, 0, 66, "Ekle", "Aç"); add(12, 0, 116, "Kalan süre", "Durum"); add(12, 1, 128, "Saat belli değil", "Oynanıyor", "Bitti", "Süper Kupa", "Türkiye Kupası", "Şampiyonlar Ligi", "Avrupa Ligi", "Konferans Ligi")
add(13, 0, 74, "Yarın"); add(13, 0, 56, " maç"); add(13, 0, 160, "başka program kullanıyor", "Olmadı, tekrar dene"); add(12, 0, 118, "Açık", "Az bulutlu", "Parçalı bulutlu", "Bulutlu", "Sisli", "Çisenti", "Yağmurlu", "Karlı", "Sağanak", "Kar sağanağı", "Gök gürültülü", "Hava alınamadı")
add(13, 1, 116, "Vazgeç", "Tamam"); add(14, 0, 270, "Telefona gönder")
bad = 0
for keys, s, b, room in R:
    for k in keys:
        for i, t in enumerate(T[k]):
            if k == " maç": t = "16" + t
            if w(t, s, b) > room: bad += 1; print("%s  %-45s %3.0f > %d" % (L[i], t, w(t, s, b), room))
def wrap(t, s, b, room):  # draw.cpp'deki wrapped ile ayni
    l = []
    for k in t.split(" "):
        if l and w(l[-1] + " " + k, s, b) <= room: l[-1] += " " + k
        else: l.append(k)
    return l
for a, b in (("Kamerayla okut", "Telefonun aynı Wi-Fi'de olmalı"), ("Kamerayla okut", "Açılmıyorsa Windows Güvenlik Duvarı'nda izin ver"), ("Telefon bağlandı", "Telefonda İndir'e dokun"), ("Gönderiliyor", "Telefondaki sayfayı kapatma"), ("Gönderildi", "Dosya telefonuna indi"), ("Dosya açılamadı", "Taşınmış ya da silinmiş olabilir"), ("Ağ bağlantısı yok", "Bilgisayarı Wi-Fi'ye ya da kabloya bağla")):
    for i in range(8):
        x, y = wrap(T[a][i], 16, 1, 122), wrap(T[b][i], 13, 0, 122); wide = [t for t in x if w(t, 16, 1) > 122] + [t for t in y if w(t, 13, 0) > 122]
        if wide or len(x) > 2 or 22 * len(x) + 18 * len(y) > 116: bad += 1; print(L[i], "telefon ekrani", x, y, "genis:", wide)
def row(name, keys, pad, room, size=12):
    global bad
    for i in range(8):
        x = sum(w(T[k][i], size, 1) + pad for k in keys) + 4
        if x > room: bad += 1; print("%s  [%s] %.0f > %d" % (L[i], name, x, room))
row("ayar sekmeleri", ["Genel", "Sayfalar", "Tepkiler", "Hakkında"], 18, 328); row("mac sekmeleri (en dar)", ["Maç", "Fikstür", "Puan", "Goller"], 7, 214)
for i in range(8):
    a = sum(w(T[k][i], 12, 1) + 18 for k in ("Uygulamalar", "Raf")) + 4 + w(T["Temizle"][i], 12, 1) + 24
    if a > 324: bad += 1; print(L[i], "raf basligi", a)
    for x, y in (("Renk", "Takım rengi"), ("Boyut", "Çok büyük"), ("Kısayol", "Ctrl + Shift + Boşluk"), ("Dil", "Windows dili"), ("Güncelleme denetle", "Olmadı, tekrar dene"), ("Takım", "seçilmedi")):
        a = w(T[x][i], 14, 0) + min(172, w(T[y][i], 13, 0) + 2) + 8
        if a > 280: bad += 1; print(L[i], x, "/", y, round(a))
print("sigmayan:", bad)
