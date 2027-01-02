<div align="center">

<img src="bilder/1.4/banner.jpg" width="100%" alt="PS5 Cleanup – PS5'ini yeniden kurmadan ve sıfırlamadan temizle">

🇬🇧 [English](README.md) · 🇩🇪 [Deutsch](README.de.md) · 🇪🇸 [Español](README.es.md) · 🇧🇷 [Português](README.pt.md) · 🇫🇷 [Français](README.fr.md) · 🇮🇹 [Italiano](README.it.md) · 🇸🇦 [العربية](README.ar.md) · 🇷🇺 [Русский](README.ru.md) · 🇵🇱 [Polski](README.pl.md) · 🇹🇷 **Türkçe**

**PS5'ini ilk kurulumdaki gibi temizle – yeniden kurmadan, sıfırlamadan.**

[![Version](https://img.shields.io/github/v/release/xXBneutzerNameXx/PS5-Cleanup?style=for-the-badge&label=Version&color=2f6fdf)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) [![Downloads](https://img.shields.io/github/downloads/xXBneutzerNameXx/PS5-Cleanup/total?style=for-the-badge&label=Downloads&color=1f7a3a)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases) [![Firmware](https://img.shields.io/badge/Firmware-4.03%20%E2%80%93%2014.42-444444?style=for-the-badge)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility) [![License](https://img.shields.io/badge/License-GPL--3.0-6e40c9?style=for-the-badge)](LICENSE)

### [⬇️ PS5 Cleanup 2.1'u indir](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest)

<sub>Tek bir dosya yeterli: <code>ps5cleanup_v2.1.elf</code>. İsteğe bağlı: kendi simgesi olan uygulama, <code>PS5Cleanup_App_2.1.zip</code>.</sub>

<sub>4.03 ile 14.42 arasındaki firmware'lerde PS5, PS5 Slim ve PS5 Pro'da çalışır – ayrıntılar <a href="#uyumluluk">Uyumluluk</a> bölümünde.</sub>

</div>

> [!IMPORTANT]
> **2.1 sürümü 2 Ocak 2027'de iyileştirildi.** 2.1'i saat 22:00 (Almanya saati) öncesinde indirdiysen lütfen bir kez daha indir. Sürüm numarası aynı kaldığı için PS5 Cleanup yeni dosyayı sana kendisi sunamaz.
> - Çok sayıda görüntüyü ve videoyu bir seferde silmek çok daha hızlı ve çok daha az bellek gerektiriyor.
> - PS5'in ancak yeniden başlatmadan sonra serbest bıraktığı boş bir klasör artık hata olarak gösterilmiyor (#4365).
> - Yeni uygulamalar tanınıyor. İki uygulama aynı klasörü paylaşıyorsa ve yalnızca birini silersen klasör kalır.

<div align="center">

[Bir bakışta](#bir-bakista) · [Kullanım](#kullanim) · [Geri bildirim](#geri-bildirim) · [Topluluk](#community-tr)

<img src="bilder/2.0/ergebnis-en.jpg" width="100%" alt="Taramadan sonra PS5 Cleanup: PS5'te neler var">

<sub><b>Taramadan sonra:</b> PS5'inde neler olduğu – Oyunlar, Medya ve Diğer. Hiçbir şey değiştirilmedi.</sub>

</div>

<details>
<summary><b>📸 Daha fazla ekran görüntüsü</b></summary>
<br>

<table>
<tr>
<td width="33%"><img src="bilder/2.0/kacheln-en.jpg" alt="PS5 Cleanup 2.0 – Seç"></td>
<td width="33%"><img src="bilder/2.0/geoeffnet-en.jpg" alt="PS5 Cleanup 2.0 – Açılan simge"></td>
<td width="33%"><img src="bilder/2.0/backup-en.jpg" alt="PS5 Cleanup 2.0 – Yedekle ve geri yükle"></td>
</tr>
<tr>
<td><b>Seç:</b> her oyun ve her uygulama; resmi, adı ve boyutu olan bir simgedir. Önceden hiçbir şey işaretli değil.</td>
<td><b>Açılan simge:</b> ona ait her şey tek sayfada. Solda: neyin silineceği ve sonra ne olacağı.</td>
<td><b>Yedekle ve geri yükle:</b> oyun kayıtlarını, kupaları, resimleri, videoları ve uygulamaları yedekle, tam olarak istediğini geri yükle.</td>
</tr>
</table>

<sub>Ekran görüntüleri uygulamayı İngilizce gösteriyor. Uygulama İngilizce, Almanca, İspanyolca, Portekizce, Fransızca, İtalyanca, Arapça, Rusça, Lehçe ve Türkçe çalışır – dil başlangıç ekranında değiştirilir.</sub>

</details>

> [!WARNING]
> **Asla “Veritabanını Yeniden Oluştur” seçme:** Sony bununla PKG dosyalarından kendin kurduğun oyunları siler (PS4 ve PS5).
>
> <details>
> <summary><b>Başlamadan önce oku</b></summary>
>
> **En iyi sonuç:** PS5'i yeniden başlat, jailbreak'ini yükle ve PS5 Cleanup'ı başlat. PS5 Cleanup silmeden önce çalışan programları kendisi kapatır.
>
> **Yedekle ve geri yükle:** önemli oyun kayıtlarının ikinci bir kopyasını tut (Sony'nin kendi yedeği ya da PS Plus bulutu) ve yalnızca bu yedeğe güvenme.
>
> **Sony'nin onarım menüsü:** PS5 Cleanup ile “Veritabanını Yeniden Oluştur” gerekmez. “PS5 Sistemini Sıfırla” veya “PS5 Sistemini Sıfırla (Sistem Yazılımını Yeniden Kur)” seçeneklerini de asla seçme.
>
> </details>

## Nedir?

**PS5 Cleanup**, jailbreak'li bir PS5'i ilk kurulumdaki gibi bir duruma geri getirir – sistem yazılımını yeniden kurmadan ya da sıfırlamadan. **Doğrudan PS5'te** çalışır (`ps5cleanup_v2.1.elf`, ana ekranda kendi simgesi, isteğe bağlı olarak uygulama biçiminde; bilgisayar ve Homebrew Launcher gerekmez; televizyonda DualSense ile ya da telefonda veya bilgisayarda tarayıcıda), her şeyi okunabilir adlarla listeler ve yalnızca seçtiğin şeyleri siler – tek tek oyunlar, kayıtlı veriler ve kupalar ya da her şeyi bir kerede. **İngilizce, Almanca, İspanyolca, Portekizce, Fransızca, İtalyanca, Arapça, Rusça, Lehçe ve Türkçe** olarak kullanılabilir (PS5'inin sistem dili bunlardan biriyse o dilde, değilse İngilizce başlar; başlangıç ekranında □ dili değiştirir). Temizlemenin iki yolu var: **Kendin seç** (tek tek öğeleri işaretlersin) ya da **Her şeyi temizle** (dahili SSD'deki her şey bir kerede; M.2'yi kendin eklersin, genişletilmiş depolama ve USB sürücüleri her zaman dokunulmadan kalır). Sistem yazılımına, disk sürücüsü eşleştirmesine, hesaba ve gerçek lisanslara asla dokunulmaz; Jailbreak alanı her zaman kalır. Başlangıçta **test modu** açıktır: her şeye bakabilirsin, hiçbir şey silinmez.

<a name="bir-bakista"></a>
## Bir bakışta

| 🧹 Temiz | 🛡️ Güvenli | 🎮 Televizyonda ya da tarayıcıda |
|---|---|---|
| Simgeleri, uygulamaları ve oyunları Sony'nin kendisi kaldırır – boş simge yok, veritabanını yeniden oluşturmaya gerek yok | Sistem yazılımına, hesaplara ve gerçek lisanslara asla dokunulmaz. Oyunlar yalnızca onları seçersen veya “Her şeyi temizle”yi kullanırsan silinir. Sen onaylamadan hiçbir şey silinmez | Ana ekranda kendi simgesi, kontrolcüyle kullanım – ya da telefonda veya bilgisayarda tarayıcıda. ELF için FTP ya da USB sürücüsü gerekmez |
| **📦 Her oyun ve uygulama için bir simge** | **🧪 Test modu** | **📱 Doğrudan uygulamadan geri bildirim** |
| Açtığında ona ait her şeyi görürsün – yalnızca kanıtla atanır, hiçbir şey tahmin edilmez | Uygulama test modunda başlar: her şeyi gerçek silmedeki gibi gösterir ve sen kapatana kadar hiçbir şey silmez | İnternet varsa PS5 doğrudan gönderir, yoksa telefondaki QR koduyla – hesap yok, şifre yok |

<details>
<summary><b>📋 Tüm özellikler ayrıntılı</b> (açmak için tıkla)</summary>

<br>

**🎮 Kullanım**

- Ana ekranda kendi simgesi, televizyonda DualSense ile kontrol – bilgisayar ve Homebrew Launcher gerekmez
- Telefonda veya bilgisayarda tarayıcıdan kontrol, ev ağında, giriş yapmadan – aynı uygulama; silmek için ✕ tuşunu basılı tutmak yerine "Neyin silineceğini kontrol ettim" kutusunu işaretleyip "Şimdi sil"e tıklarsın
- Bir bakışta genel durum: model, firmware, kurulu jailbreak giriş noktaları, disk sürücüsü eşleştirmesi ve boş alan
- Her öğenin boyutu doğrudan listede (arka planda hesaplanır)
- İsteğe bağlı olarak Medya altında kendi simgesi olan bir uygulama (ShadowMount+ ile) – simgeye dokunman yeterli: uygulama ELF'i içinde getirir ve kendisi başlatır, her zaman yalnızca bir simge vardır
- Uygulamada kaldırma (Seçenekler) PS5 Cleanup'ı simgesi, uygulaması ve konsoldaki günlükleriyle birlikte kaldırır – USB sürücüsündeki günlükler kalır
- İngilizce, Almanca, İspanyolca, Portekizce, Fransızca, İtalyanca, Arapça, Rusça, Lehçe ve Türkçe – PS5'inin sistem dili bunlardan biriyse o dilde, değilse İngilizce başlar; başlangıç ekranında □ dili değiştirir
- Günlük istendiği an Seçenekler'den kaydedilebilir ("Günlüğü kaydet"); PS5 Cleanup onu ayrıca kendiliğinden dosya olarak da kaydeder – USB sürücüsü takılıysa hemen başlangıçta oraya, değilse en geç silmeden önce dahili depolamaya ya da M.2'ye
- Payload Manager'da kendi kaynağı olarak: Settings → Manage Sources → Add Source, sonra `https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json` – yeni sürümler oraya kendiliğinden gelir (fikir ve şablon: Strongt1me)

**🧹 Temiz silme**

- Tek geçiş yeterli – silmeden önce arka planda yüklü programlar kapatılır; jailbreak, nanoDNS, Payload Manager ve FTP sunucuları, silmek için tam olarak onlar seçilmediyse çalışmaya devam eder
- Simgeler Sony'nin kendi kaldırma hizmetiyle temiz biçimde, resimler ve videolar Sony'nin silme hizmetiyle, kayıtlı veriler ise Sony'nin kayıtlı veri listesindeki girdileriyle birlikte kaldırılır
- M.2'deki her oyun ve her dosya ayrı listelenir – klasörlerin kendisi kalır, M.2 için ayrı bir onay sorusu gelir
- ShadowMount oyunları: yalnızca simge ya da oyun + simge, ShadowMount+ önce düzgünce durdurulur
- Playden: Steam, GOG, Epic ve EA oyunları ile içe aktarılan oyunlar ayrı ayrı kaldırılabilir – oyun dosyaları, simge ve Playden'ın oyun listesindeki girdi tek geçişte; Playden'ın kendisi kurulu kalır. Yalnızca Playden'ın listesinde kalmış oyunlar oradan çıkarılır. Bu oyunların kayıtlı verileri, Kayıtlı veriler altında resim ve adla gösterilir – artık olmayan oyunlarınki de. Playden'ın kendi verileri kırmızıyla işaretlidir. Playden çalışıyorsa PS5 Cleanup önce onu kendisi kapatır
- Sonunda: her öğeyi gösteren sonuç ekranı – her şey silindiyse: ✕ Yeniden başlat (önerilir) ya da ○ Çık; bir şey kaldıysa nedeni hemen altında yazar: ✕ Tekrar dene, △ Sorun bildir ya da ○ Çık

**🔎 Tanıma ve atama**

- Her uygulama ve oyun için bir blok (simge üstte, ona ait her şey altında, yalnızca kanıtla atanır – ID, ad ya da uygulamanın kendi programı)
- Üç sekmede okunaklı adlar ve resimler: Oyunlar (PS5, PS4 ve PS3 ISO), güncellemeler ve her DLC ayrı ayrı seçilebilir; Medya (uygulamalar ve programlar) ve Diğer (oyun kayıtları, kupalar, diğer, jailbreak)
- Bilinmeyen homebrew uygulamaları: klasörleri program dosyalarından bulunur – yalnızca tahmine dayanan hiçbir şey otomatik işaretlenmez
- Bir programın veri klasöründeki games, saves, roms ya da backups gibi koleksiyon klasörleri, neyin neye ait olduğu açık olduğu sürece bölünür: her oyun, her kayıt ve her yedek ayrı bir öğe olur

**🛡️ Güvenlik**

- Jailbreak koruması: YouTube (Y2JB), Netflix ('N Hack), Lua oyunları, PS2 kayıt jailbreak'i, Ren'Py jailbreak'i (yarpe), PS5 LiteJB ve çevrimdışı kullanım için kaydedilmiş WebKit jailbreak'i tanınır ve asla otomatik işaretlenmez; işaretlerken ve silmeden önce açık bir uyarı çıkar
- Tarama ve işaretleme hiçbir şey silmez – sen onaylamadan hiçbir şey silinmez (Kendin seç: ✕'i 2 saniye basılı tut, Her şeyi temizle: `DELETE` yaz)
- Başlangıçta test modu: her şeye bak, hiçbir şey silme – Seçenekler'de kapatılır; yedekleme test modunda da çalışır, geri yükleme ancak test modu kapatıldıktan sonra

</details>

## Gereksinimler

- Payload yükleyicisi ya da Payload Manager olan jailbreak'li bir PS5
- ELF için: bilgisayar, FTP ve USB sürücüsü gerekmez
- Tarayıcıdan kontrol için: PS5 ile aynı ev ağında bir telefon ya da bilgisayar
- Yalnızca uygulama için (isteğe bağlı): ShadowMount+ ve uygulama klasörünü bir kez FTP ya da dosya yöneticisiyle PS5'e kopyalamak

<a name="kullanim"></a>
## Kullanım

1. **Başlatma – iki yol:**
   - **ELF:** jailbreak'ini yükle, [sürümler sayfasındaki](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) `ps5cleanup_v2.1.elf`'i payload yükleyicinle ya da Payload Manager ile başlat.
   - **Uygulama (isteğe bağlı):** `PS5Cleanup_App_2.1.zip` içindeki `PSCL00001` klasörünü PS5'inde `/data/homebrew/` içine kopyala. ShadowMount+ simgeyi Medya altına ekler – sonra simgeye dokunman yeterli. Güncellemek için daha yeni ELF'i bir kez USB sürücüsünün ana klasöründen ya da Payload Manager ile yükle – uygulama kendini günceller.

   Günlük takılı bir USB sürücüsüne, yoksa PS5'e (`/data/PS5-Cleanup-Logs` klasörü) kaydedilir. Bunun yerine telefonunu ya da bilgisayarını kullanmak için başlangıç ekranının altında gösterilen adresi tarayıcıda aç.
2. ✕ = *Tara*, sonra bulunanlara sakince bak. Uygulama **test modundadır** ve hiçbir şey silmez. Liste doğruysa test modunu Seçenekler'de kapat.
3. ✕ = *Kendin seç*: ✕ ile bir simge aç ve gitmesi gerekenleri işaretle, □ = Silmeye devam et, onay ekranında ✕'i 2 saniye basılı tut – ya da △ = *Her şeyi temizle*: istersen ✕ ile M.2'yi ekle, `DELETE` yaz, △ = Temizle.
4. Sonunda sonuç ekranı her öğeyi gösterir. Her şey silindiyse: ✕ *Yeniden başlat* (önerilir) ya da ○ *Çık*. Bir şey kaldıysa nedeni altında yazar: ✕ *Tekrar dene* (yeniden tarar ve kalanları işaretler), △ *Sorun bildir* ya da ○ *Çık*. Çıkmadan ya da yeniden başlatmadan önce isteğe bağlı geri bildirim gelir. Ardından jailbreak'ini her zamanki gibi başlat.

**Payload Manager ile daha kolay:** PS5 Cleanup orada kendi kaynağı olarak bulunur – ELF'i kendin indirip kopyalamana gerek yok. Payload Manager'da Settings → Manage Sources → Add Source'a git ve şu adresi gir:  
`https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json`  
PS5 Cleanup sonra simgesiyle listede görünür ve hemen başlatılabilir. Payload Manager yeni sürümleri, kaynaklar bir sonraki yenilendiğinde kendiliğinden sunar. "URL unreachable" görürsen PS5'te ad çözümleme eksiktir, genellikle nanoDNS çalışmadığı için.

**Uygulama hakkında:** onu FTP ya da dosya yöneticisiyle kopyala. Uygulama ELF'i içinde getirir ve jailbreak'in ELF yükleyicisi üzerinden (port 9021) kendisi başlatır. Yükleyici yanıt vermezse simge "PS5 Cleanup başlatılmadı" gösterir – o zaman ELF'i her zamanki gibi kendin yükle, uygulama kendiliğinden devam eder. Simgeye dokunduğunda konsol "CE-107750-0" gösterirse başlatma izni eksiktir: FTP programında `PSCL00001` klasörünün ve içindeki her şeyin izinlerini 777 yap – ya da ELF'i bir kez yükle, izinleri kendisi ayarlar.

> [!WARNING]
> **"Veritabanını Yeniden Oluştur" seçeneğini kullanma:** Sony'nin "Veritabanını Yeniden Oluştur" seçeneği (güvenli mod), **PKG dosyalarından (PS4 ve PS5)** kendin kurduğun oyunları siler – sonra bunları yeniden kurman gerekir. PS5 Cleanup ile yeniden oluşturmaya gerek yoktur. **Asla** "PS5 Sistemini Sıfırla" ya da "PS5 Sistemini Sıfırla (Sistem Yazılımını Yeniden Kur)" seçme.
>
> **En iyi sonuç:** PS5'i yeniden başlat, jailbreak'ini yükle ve PS5 Cleanup'ı başlat. PS5 Cleanup silmeden önce çalışan programları kendisi kapatır. ShadowMount zamanında durmazsa, ShadowMount ile ilgili her şey güvenlik için dokunulmadan kalır. Bu bir hata değil – yeniden başlat ve tekrar sil.

Tam kılavuz: [README_TR.txt](docs/README_TR.txt)

<details>
<summary><b>✨ 2.1'deki yenilikler – yalnızca hata düzeltmeleri</b> (açmak için tıkla)</summary>

<br>

- **PS4 kupaları:** yedekleme, silme ve geri yükleme, PS5'in sayaçları kendi listesiyle uyuşmadığında da artık çalışıyor. PS5'te o oyunun kupaları zaten olsa bile işaretlediklerin geri gelir. Bu, her sırayla, PS5 kupalarıyla karışık olarak ve hepsini sildikten sonra da çalışır. PS4 kupalarının özeti artık listede ayrı bir öğe değil: PS5 Cleanup, silme ve geri yükleme sırasında onu kendisi uyumlu tutar. Zaten bozuksa, taramadan sonra onarıp onarmayacağını sorar. Kupaların kendisi değiştirilmez.
- **Simgeler ve uygulamalar kalıyordu:** PS5 bir kez yavaş yanıt verdiğinde, Sony'nin veritabanı oyunu bir yerde daha andığında ya da uygulama klasörü zaten yoksa. Artık gidiyorlar.
- **ps4mount ile oyunlar:** PS5 Cleanup artık ps4mount kapanana kadar yeterince bekliyor. PS5 Cleanup uygulama olarak açıkken ps4mount hiç kapatılamıyordu ve oyunlar kalıyordu. Artık çalışıyor.
- **Playden:** GOG, Epic ve EA oyunları ile içe aktarılan oyunlar artık Steam oyunları gibi silinebiliyor. Playden hemen yanıt vermezse PS5 Cleanup vazgeçmek yerine tekrar soruyor.
- **Geride daha az şey kalıyor:** Tek bir dosya silinemezse yalnızca o dosya ve içinde bulunduğu klasörler kalır. Geri kalan her şey silinir. Genişletilmiş depolamada, M.2'de veya USB'de işaretlediğin oyunlar artık başka bir program oyun bağlamışken de siliniyor. “Her şeyi temizle” M.2'ye yine dokunmaz, sen açıkça eklemediğin sürece. Arka plandaki programların kapanmak için daha fazla zamanı var.
- **Büyük USB sürücüleri:** binlerce ve binlerce dosya içeren klasörler daha hızlı taranıyor. Sürücüde büyük bir yedek olsa bile boyutlar artık dakikalar değil saniyeler içinde hesaplanıyor.
- **Doğru adlar:** silinmiş oyunların kayıtları ve kalıntıları artık kütüphanendeki gibi adlandırılıyor, örneğin „RebelSettings“ diye değil.

[2.1'deki tüm değişiklikler](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/tag/v2.1)

</details>

<details>
<summary><b>✨ 2.0'daki yenilikler – firmware 14.00 ile 14.42 arası, resimli simgeler, grafik yongasıyla 4K</b> (açmak için tıkla)</summary>

<br>

- **Firmware 14.00 ile 14.42 arası:** PS5 Cleanup artık orada da tarıyor, siliyor, yedekliyor ve geri yüklüyor – ELF olarak, uygulama olarak ve tarayıcıda. kstuff gerekir; uygulama için ayrıca ShadowMount+.
- **Uzun liste yerine simgeler:** her şey üç sekmede – Oyunlar, Medya ve Diğer. Her simge resim, ad ve boyut gösterir. Açtığında ona ait olanları tek sayfada görürsün: güncellemeleri ve eklentileriyle oyun, kurulum dosyaları, veriler, resimler ve videolar. Kayıtların ve kupaların Diğer altında kendi simgeleri var.
- **4K'da akıcı ve net:** uygulama artık PS5'in grafik yongasıyla çiziyor. Arka planda seçtiğin oyunun resmi görünür.
- **Resimler ve videolar tek tek:** her çekime önizlemesiyle bakabilir ve tek tek seçebilirsin; kendi çekimlerin ve kupa çekimleri ayrıdır – HDR çekimler de dahil.
- **Yedekler bir bakışta:** PS5 Cleanup uygulama olarak kuruluysa, simgesi her yedeğin hangi konsoldan ve hangi hesaptan geldiğini, ne zaman yapıldığını ve boyutunu gösterir. ✕ doğrudan geri yüklemeye götürür.
- **Daha kolay geri yükleme:** kayıtların ve kupaların geri gelmesi için artık oyun başlatman veya kupa kazanman gerekmiyor. Eksik olanı PS5 Cleanup kendisi oluşturur. Yalnızca hesabın hâlâ PS5'te olması gerekir.
- **Açık oyunlar:** hâlâ açık olan bir oyunun kayıtlarını veya kupalarını silmek ya da geri yüklemek istersen, PS5 Cleanup bunu önceden söyler ve oyunu kendisi kapatır.

[2.0'daki tüm değişiklikler](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/tag/v2.0)

</details>

Eski sürümler: [tüm sürümler](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases)

<a name="uyumluluk"></a>
## Uyumluluk

Sürüm 2.1, firmware 13.60 ve 14.42 ile iki PS5 Pro (CFI-7121) üzerinde test edildi; 2.0 ayrıca 12.00 ve 14.23 ile. Geri bildirimlere göre PS5 Cleanup firmware 4.03'ten itibaren çalışıyor. Firmware 14.xx'te kstuff gerekir, uygulama için ayrıca ShadowMount+. 14.42'den yeni firmware henüz test edilmedi: PS5 Cleanup orada yalnızca tarar ve yedekler – silme, geri yükleme ve kaldırma bir güncellemeyle gelecek. Konsolunu ve firmware'ini [Compatibility](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility) bölümünde bildirebilirsin.

## Sorun giderme

| Ne oluyor | Ne yardımcı olur |
|---|---|
| Simge "PS5 Cleanup başlatılmadı" gösteriyor | Jailbreak'in ELF yükleyicisi (port 9021) yanıt vermiyor. Jailbreak'i yeniden yükle ya da `ps5cleanup_v2.1.elf`'i kendin yükle – uygulama sonra kendiliğinden bağlanır. |
| Payload Manager "URL unreachable" diyor | PS5'te ad çözümleme eksik, genellikle nanoDNS çalışmadığı için. |
| Bir öğe "kullanımda" olduğu için kaldı | Bir oyun ya da program verileri hâlâ tutuyor, çoğu zaman askıya alınmış bir oyun. PS5'i yeniden başlat ve öğeyi tekrar sil. |
| Playden oyunları silinemiyor | Playden şu anda bir oyun hazırlıyor. Bitmesini bekle, sonra yeniden sil. |
| Tarayıcı sayfası açılmıyor | Adres PS5 Cleanup başlangıç ekranının sağ altında yazar (genellikle port 9100, değilse 9109'a kadar bir sonraki boş port). Telefon ya da bilgisayar aynı ev ağında olmalı. |
| Bazı öğeler "güvenlik için kalıyor çünkü ShadowMount hâlâ etkindi" | ShadowMount zamanında durmadı – bu bir hata değil. PS5'i yeniden başlat, ShadowMount'u (ve Kraken Mount'u) yükleme, tekrar sil. |
| Resimler ya da videolar kalıyor ve sonuç ekranı bunun bir hata olmadığını söylüyor | Sony resimleri ve videoları yalnızca PS5 Cleanup televizyonda açıkken siler – yalnızca arka planda çalışırken (tarayıcıdan kontrol) silmez. PS5 Cleanup'ı simgesinden aç ve tekrar sil. |
| Bir kayıt (oyun kaydı), oyunu hâlâ açık olduğu için kalıyor | Oyunu tamamen kapat (arka planda da) ve tekrar sil. |
| Başka bir şey işe yaramadı | Sonda "Hayır, bir şey işe yaramadı" yanıtıyla geri bildirim gönder – günlük bana ne olduğunu gösterir. Ya da bir [issue](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues) aç. |

## Programın dokunmadıkları

Sistem yazılımı, disk sürücüsü eşleştirmesi, kullanıcı hesabı, etkinleştirme, gerçek lisanslar, Sony sistem uygulamaları ve sistem ayarları. Hiçbir şey kurulmaz ya da sıfırlanmaz. PS5 uygulaması Sony'nin veritabanlarını yalnızca nokta atışı değiştirir: silinen kayıtlı verilerin girdileri, sildiğin bir oyunun bozuk eklenti bilgileri, bir aracın doğrudan Sony'nin uygulama listesine yazdığı ve silmek için seçtiğin simgeler ve dosyaları Sony'yi atlayarak silinmiş oyunların girdileri. Bu değişikliklerin her biri önce kontrol edilir ve ya tamamen yapılır ya da hiç yapılmaz.

## Gizlilik

PS5 Cleanup, PS5'te kendi simgesi (ve kopyaladıysan uygulama), **günlükleri** (USB sürücüsünde, yoksa PS5'te), USB sürücüsündeki bir not listesi (hangi program dosyalarının zaten okunduğu – bir sonraki tarama daha hızlı olsun diye) ve yedekleme yaparsan yedeğin dışında hiçbir şey saklamaz. Ayar yok. Uygulamada kaldırma (yalnızca ELF ile: silmenin sonunda "Kaldır") bunları konsoldan yeniden kaldırır; USB sürücüsündeki günlükler, not listesi ve yedek kalır, M.2'deki bir yedek de öyle.

<details>
<summary><b>Ağ üzerinden neler gider</b> (açmak için tıkla)</summary>

<br>

- **Güncelleme bildirimi:** başlangıçta PS5 Cleanup GitHub'a (`api.github.com`) bir kez en son sürümü sorar. Yalnızca bu istek gönderilir – herhangi bir web sitesini açarken olduğu gibi GitHub internet adresini görür. İnternet yoksa hiçbir şey olmaz.
- **Güncellemeyi al:** yalnızca Seçenekler'de bunu seçersen. O zaman PS5 Cleanup yeni sürümü GitHub'dan indirir ve kaydetmeden önce boyutu, sağlama toplamını ve gerçekten PS5 Cleanup olup olmadığını kontrol eder. Otomatik olarak çalıştırılmaz; bir şey ters giderse eski sürüm değişmeden kalır.
- **Tarayıcıdan kontrol:** sayfa PS5'in kendisinden gelir ve yalnızca ev ağındaki cihazlara yanıt verir. İnternete hiçbir şey gitmez; tarayıcıda, önbelleğindeki simge resimleri dışında (en fazla 10 dakika) hiçbir şey kalmaz. PS5 Cleanup kapandığında sayfa da gider.
- **Başlangıç ekranı ve ad listesi:** başlangıçta ve dil değiştirildiğinde PS5 Cleanup, geri bildirim sunucusundan (`feedback.ps5cleanup.workers.dev`) başlangıç ekranı için notları ve homebrew adlarının güncel listesini alır. Yalnızca istek, sürüm bilgileri ve dil kodu gönderilir – herhangi bir web sitesini açarken olduğu gibi sunucu internet adresini görür. İnternet yoksa hiçbir şey olmaz.
- **Geri bildirim:** bkz. [Geri bildirim](#geri-bildirim) – sen göndermeden hiçbir şey çıkmaz.

</details>

<a name="geri-bildirim"></a>
## Geri bildirim

**Doğrudan uygulamadan:** sonunda (yeniden başlatmadan ya da çıkmadan önce) ve Seçenekler'de "Geri bildirim ver" altında PS5 Cleanup kısaca her şeyin işe yarayıp yaramadığını sorar – isteğe bağlıdır, geri bildirim vermeden devam etmek her zaman mümkündür. İnternet varsa PS5 doğrudan gönderir, yoksa telefon için bir QR kodu gösterir – hesap yok, bilgisayar yok.

<details>
<summary><b>Geri bildirimin içeriği</b> (açmak için tıkla)</summary>

<br>

Şunları içerir: sürüm, kullanım şekli (uygulama, ELF ya da tarayıcı), sistem dili (yalnızca kod), derleme damgası, model numarası, firmware, disk sürücüsü eşleştirmesi, kurulu jailbreak giriş noktaları, bağlı depolama, ShadowMount, alan başına sayılar, hatalarda kısa hata kodları (adım, öğe türü, konum, kod), cevabın ve – istersen – kısa bir not. **Asla gönderilmez: hesaplar, şifreler, IP ve MAC adresleri, seri numarası.** Ana bilgiler ekranın sağında "GÖNDERİLECEK OLAN" altında gösterilir; sen göndermeyi seçene kadar hiçbir şey çıkmaz.

**İnternet varsa** PS5 ayrıca **temizlenmiş günlüğü** (IP, e-posta ve MAC adresleri, seri numaraları, kullanıcı ID'si ve yedek klasörünün adındaki konsol kimliği kaldırılmış olarak) ve o anda çalışan yüklenmiş programların adlarını (yalnızca adlar, yol yok) gönderir. Günlük, oyun ve uygulama adlarını ve konsolunun klasör yollarını içerir – bir hatanın izini sürebilmek için. **İnternet yoksa** QR kodu yalnızca bilgileri ve sayıları içerir, günlüğü değil; telefonunda "Gönder"e dokunana kadar hiçbir şey kaydedilmez. Her web sitesi ziyaretinde olduğu gibi sunucu internet adresini kısa süre görür – kaydedilmez. Sayfa Cloudflare üzerinde `feedback.ps5cleanup.workers.dev` adresinde çalışır ([gizlilik bildirimi](https://feedback.ps5cleanup.workers.dev/datenschutz?l=en)). İstek üzerine geri bildirimin silinir: [GitHub'da](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues) bir issue aç ve gönderdikten sonra gösterilen numarasını yaz (ya da yaklaşık saati ve modeli).

</details>

Daha fazla ayrıntı: [issues](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues) veya [tartışmalar](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions) ([Compatibility](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility) altında model, firmware ve sonuç) üzerinden – en iyisi **günlükle** birlikte. Bu silmeden de çalışır: Seçenekler'de "Günlüğü kaydet" onu USB sürücüsüne kaydeder – test modunda da.

<a name="community-tr"></a>
### 🗳️ PS5 Cleanup Topluluğu – Görüşün önemli!

**Hangi PS5'e sahipsin?** PS5 Cleanup'ı farklı konsol modelleri ve firmware sürümleri için geliştirmeme yardım et!

[**🗳️ Ankette oy ver**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/4) · [**💬 Tartışmalara katıl**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions) · [**🎮 Uyumluluk bildir**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility)

## Lisans ve teşekkürler

PS5 uygulaması (`2.1/`, `ps5cleanup_v2.1.elf`, `PS5Cleanup_App_2.1.zip`) GPL-3.0-or-later (c) 2026 da_Chris86 lisanslıdır; eski Windows sürümünün kodu MIT lisanslıdır. Lisans metni: [LICENSE](LICENSE), başka yazarların bileşenleri: [HINWEISE_LIZENZEN.txt](docs/HINWEISE_LIZENZEN.txt).

PS5 Cleanup ücretsizdir. Onu her zaman https://github.com/xXBneutzerNameXx/PS5-Cleanup adresinden ücretsiz alırsın – bir yerde para ödediysen, gerek yoktu. Değiştirilmiş veya kendin derlenmiş sürümler da_Chris86 sürümü gibi gösterilemez ([LIZENZ_ZUSATZ.txt](docs/LIZENZ_ZUSATZ.txt)).

Teşekkürler: [drakmor](https://github.com/drakmor) (ftpsrv, ps5-hwinfo), [earthonion](https://github.com/earthonion) (ddd_status), [BlackBearRevived](https://github.com/BlackBearRevived) (ps5-opengl), [OpenGNM](https://github.com/PS4-OpenGNM), John Törnblom (ps5-payload-sdk, ftpsrv), [seregonwar](https://github.com/seregonwar) (zftpd), ShadowMountPlus ve PS5Upload'ın yapımcıları ve [Project Nayuki](https://www.nayuki.io/page/qr-code-generator-library) (QR kodu kütüphanesi).

Günlükler ve geri bildirimlerle yardım eden herkese – ve PS5 Cleanup'a duyduğunuz güven için – teşekkürler.

da_Chris86 tarafından Claude (Anthropic) ile geliştirildi. Bağımsız kod incelemesi: Claude Code. Fikir, gereksinimler ve gerçek konsoldaki testler da_Chris86'dan.

**Riski sana aittir – silinen veriler kalıcı olarak gider.** Kayıtlı verileri, resimleri, videoları ve senin için önemli olan her şeyi önce yedekle. Resmi olmayan topluluk projesi, Sony ile bağlantılı değildir. PlayStation ve PS5, Sony Interactive Entertainment Inc.'in ticari markalarıdır.
