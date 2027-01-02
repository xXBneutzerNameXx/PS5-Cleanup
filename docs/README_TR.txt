PS5 CLEANUP 2.1 – yapan: da_Chris86
===================================

Jailbreak'li bir PS5'i ilk kurulumdaki gibi bir duruma geri getirir –
yeniden kurmadan ve sıfırlamadan. Program hesabına, lisanslarına, sistem
yazılımına ve disk sürücüsü eşleştirmesine asla dokunmaz. Tüm PS5
modelleri için (PS5, Slim, Pro – disk sürücülü ya da Digital Edition).

HANGİ DOSYA NE İŞE YARAR? – ÖNCE BUNU OKU!
------------------------------------------
  ps5cleanup_v2.1.elf        PS5 uygulaması. TEST MODUNDA başlar (üstte
                             "TEST MODU"): her şeyi gösterir ve hiçbir şey
                             silmez. Ancak test modunu Seçenekler'de
                             kapatıp silmeyi AYRICA açıkça onayladığında
                             siler.
  PS5Cleanup_App_2.1.zip     İSTEĞE BAĞLI, ayrı indirme: Medya altında
                             kendi simgesi olan bir uygulama olarak PS5
                             Cleanup (ShadowMount+ gerekir). Uygulama
                             ELF'i kendi içinde getirir: simgeye dokunman
                             yeterli, PS5 Cleanup'ı kendisi başlatır.
                             Aşağıda "UYGULAMA OLARAK" bölümüne bak.
                             Uygulama olmadan her şey eskisi gibi çalışır.
  Emin değil misin, başka model ya da başka firmware mı? Test modunu açık
  bırak ve önce sunulanlara acele etmeden bak.

ÖNEMLİ: "VERİTABANINI YENİDEN OLUŞTUR" SEÇENEĞİNİ KULLANMA
----------------------------------------------------------
- Sony'nin "Veritabanını Yeniden Oluştur" seçeneği (güvenli mod,
  "Önbelleği Temizle ve Veritabanını Yeniden Oluştur" altında), PKG
  dosyalarından kendin kurduğun oyunları siler (PS4 ve PS5) – sonra
  bunları yeniden kurman gerekir. PS5 Cleanup ile yeniden oluşturmaya
  gerek yoktur.
- ASLA "PS5 Sistemini Sıfırla" ya da "PS5 Sistemini Sıfırla (Sistem
  Yazılımını Yeniden Kur)" seçme.
- En iyi sonuç: PS5'i yeniden başlat, jailbreak'ini yükle ve PS5 Cleanup'ı
  başlat. PS5 Cleanup silmeden önce çalışan programları kendisi kapatır.
  ShadowMount zamanında durmazsa, ShadowMount ile ilgili her şey güvenlik
  için dokunulmadan kalır. Bu bir hata değil – yeniden başlat ve tekrar
  sil.

İKİ YOL
  - Kendin seç: tek tek öğeleri işaretlersin. Bir oyun ya da bir araç
    sorun çıkarıyorsa, sadece onun verilerini, kayıtlı verilerini ya da
    kupalarını sil. Geri kalan her şey kalır. Önceden hiçbir şey işaretli
    değildir.
  - Her şeyi temizle: dahili SSD'deki her şey bir kerede, ilk kurulumdaki
    gibi – sahibi kesin olmayan artıklar ve araçların yaptığı yedek
    kopyalar dahil. Bunlardan bir şeyi tutmak istiyorsan "Kendin seç"
    kullan. Sistem yazılımı, sürücü eşleştirmesi, hesap ve gerçek
    lisanslara asla dokunulmaz ve "Jailbreak" bölümü her zaman kalır.
    M.2'yi ekleyebilirsin; genişletilmiş depolama ve USB sürücüler
    asla dahil edilmez. Önceden her
    sürücüde kaç oyun ve öğenin silineceği ve sonra ne kadar yerin boş
    kalacağı tam olarak gösterilir. Oyunu başka bir sürücüde kalan
    simgeler ayrı sayılır.

TEST EDİLDİ: 2.1, firmware 13.60 ve 14.42 ile iki PS5 Pro (CFI-7121)
üzerinde; 2.0 ayrıca 12.00 ve 14.23 ile. Geri bildirimlere göre PS5
Cleanup firmware 4.03'ten itibaren çalışıyor. Firmware 14.xx'te kstuff
gerekir, uygulama için ayrıca ShadowMount+. 14.42'den yeni firmware henüz
test edilmedi: PS5 Cleanup orada yalnızca tarar ve yedekler - silme, geri
yükleme ve kaldırma bir güncellemeyle gelecek.

GERİ BİLDİRİM
  Sonunda PS5 Cleanup kısaca her şeyin işe yarayıp yaramadığını sorar –
  isteğe bağlıdır, "Geri bildirim olmadan" her zaman mümkündür.
  PS5 internete bağlıysa geri bildirim doğrudan gönderilir. İnternet yoksa
  bir QR kodu gösterilir: telefonunla tara, "İşe yaradı" ya da "İşe
  yaramadı"ya dokun – bitti, hesap ve bilgisayar gerekmez. Neyin
  gönderildiği o ekranın sağında "GÖNDERİLECEK OLAN" altında ve burada
  AYRINTILAR altında "Geri bildirim" başlığında yazar. Daha fazla ayrıntı
  için GitHub'ı kullan (issues ya da tartışmalar) – en iyisi model,
  firmware ve günlükle birlikte (AYRINTILAR altında "Günlük" başlığına
  bak). Bu silme yapmadan da çalışır.


KULLANIM (PS5 uygulaması, doğrudan PS5'te)
------------------------------------------
1. Jailbreak'ini yükle ve ps5cleanup_v2.1.elf'i payload yükleyicinle ya da
   Payload Manager ile başlat. USB sürücüsüne gerek yok – takılıysa günlük
   oraya kaydedilir.
   Payload Manager'da ayrıca kendi kaynağı olarak da çalışır: Settings ->
   Manage Sources -> Add Source, sonra şunu gir:
   https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json
2. İlk başlatmada "PS5 Cleanup" simgesi görünür. Başlangıç ekranı konsolu,
   disk sürücüsü eşleştirmesini ve jailbreak'i bir bakışta gösterir.
3. ✕ = "Tara". Sonra üç sekmeyi boyutlarıyla görürsün: Oyunlar, Medya ve
   Diğer. Test modu açık, hiçbir şey silinmez. Her şey doğruysa test
   modunu Seçenekler'de kapat.
4. ✕ = "Kendin seç": her oyun ve her uygulama bir simgedir. ✕ onu açar ve
   ona ait her şeyi gösterir. Gitmesi gerekenleri orada işaretle, sonra □
   = "Silmeye devam et". Onay ekranı solda neyin silineceğini, sağda neyin
   her durumda kalacağını gösterir. Silmek için ✕ tuşunu 2 saniye basılı
   tut (bırakmak = iptal).
   Ya da △ = "Her şeyi temizle": M.2'yi ✕ ile ekle,
   △ ile DELETE yaz, sonra △ = "Temizle".
5. Sonunda sonuç ekranı her öğeyi gösterir. Her şey silindiyse: ✕ =
   "Yeniden başlat" (önerilir) ya da ○ = "Çık". Bir şey kaldıysa nedeni
   hemen altında yazar; o zaman ✕ = "Tekrar dene" (yeniden tarar ve
   kalanları işaretler), △ = "Sorun bildir" ya da ○ = "Çık". Çıkmadan ya
   da yeniden başlatmadan önce isteğe bağlı geri bildirim gelir. Yeniden
   başlattıktan sonra jailbreak'ini her zamanki gibi başlat. Veritabanını
   yeniden oluşturma (yukarıya bak).

DÜĞMELER
  ✕                simgeyi aç, işaretle, onayla
  ○                geri; başlangıç ekranında basılı tut = çık
  △                "Her şeyi temizle"; genel bakışta: tümü açık/kapalı;
                   açık bir simgede: hepsini seç
  □                dil (başlangıç ekranı); seçimde: "Silmeye devam et"
  L1 / R1          sekme değiştir (Oyunlar, Medya, Diğer); başlangıç
                   ekranında taramadan sonra R1 = "Yeniden tara"
  L2 / R2          bir sayfa ileri
  Sağ / Sol        açık bir simgede: satırı genişlet ve daralt
  Dokunmatik yüzey "Yedekle ve geri yükle" (Backup), neredeyse her
                   ekrandan (tarama/silme sırasında ve sonuç ekranında
                   değil)
  Options          seçenekler; tarama ve silme sırasında: günlük
  Alttaki düğme çubuğu o ekranda neyin çalıştığını her zaman gösterir.

TARAYICIDAN KONTROL (telefonda ya da bilgisayarda)
  Her şey tarayıcıda da çalışır – fareyle, klavyeyle ya da parmakla. Adres
  başlangıç ekranının sağ altında yazar (genellikle port 9100; doluysa
  9109'a kadar bir sonraki boş port) ve Seçenekler'de "Tarayıcıdan
  kontrol" altında QR kodu olarak da bulunur. Telefon ya da bilgisayar PS5
  ile aynı ev ağında olmalı. Oturum açma yok, kurulacak bir şey yok.
  Sayfa televizyondakiyle aynısını gösterir: aynı adımlar, aynı test modu.
  Yalnızca silme onayı farklıdır: ✕ tuşunu 2 saniye basılı tutmak yerine
  "Neyin silineceğini kontrol ettim" kutusunu işaretler, sonra
  "Şimdi sil"e tıklarsın. "Her şeyi temizle" için DELETE yaz. Tarayıcıda
  işaretlediğin şey televizyonda da görünür. PS5 Cleanup kapandığında
  sayfa da gider.

UYGULAMA OLARAK (isteğe bağlı, ShadowMount+ ile)
  1. PS5Cleanup_App_2.1.zip içindeki PSCL00001 klasörünü PS5'inde
     /data/homebrew/ içine kopyala (FTP ya da dosya yöneticisi).
  2. ShadowMount+ "PS5 Cleanup" simgesini Medya altına ekler. Bunun için
     ShadowMount+ çalışıyor olmalı – ShadowMount simgelerini PS5 Cleanup
     ile sildiysen ShadowMount+'ı yeniden yükle ya da PS5'i yeniden
     başlat.
  3. Simgeye dokun – bitti. Uygulama PS5 Cleanup'ı (ELF) kendi içinde
     getirir ve jailbreak'in ELF yükleyicisi üzerinden (port 9021) kendisi
     başlatır. Artık ELF'i kendin yüklemen gerekmez. PS5 Cleanup zaten
     çalışıyorsa uygulama doğrudan ona bağlanır.
  Yeni sürüm: daha yeni ELF'i bir kez USB belleğin ana klasöründen ya da
  Payload Manager üzerinden yükle – uygulama kendini günceller (uygulama
  dosyaları ve içindeki ELF), kopyalamaya gerek yok. Uygulama o anda
  açıksa güncelleme, onu kapattığında gelir. ELF yalnızca ağ üzerinden ELF
  yükleyicisine gönderilirse uygulamanın içindeki ELF eski kalır –
  uygulama o zaman ne yapacağını söyler.
  ELF yükleyicisi yanıt vermezse simge "PS5 Cleanup başlatılmadı"
  gösterir. O zaman ps5cleanup_v2.1.elf'i her zamanki gibi kendin yükle –
  uygulama kendiliğinden devam eder. Simgeye dokunduğunda konsol
  "CE-107750-0" gösteriyorsa başlatma izni eksiktir: FTP programında
  PSCL00001 klasörünün ve içindeki her şeyin izinlerini 777 yap – ya da
  ELF'i bir kez yükle, izinleri kendisi ayarlar.
  Sağ altta uygulamada mı yoksa ELF'te mi olduğun görünür. Uygulama
  kuruluyken elle yüklenen bir ELF yalnızca arka planda çalışır – onu
  uygulama üzerinden kullanırsın. Yeniden sadece ELF'i kullanmak için:
  uygulamada "PS5 Cleanup'ı kaldır" seç.

KALDIRMA
  Uygulamayla: Seçenekler, "PS5 Cleanup'ı kaldır". Yalnızca ELF ile:
  silmenin sonunda "Kaldır" seç. İkisi de PS5 Cleanup'ın kendisini
  kaldırır – programı, simgesini, başlatma klasörünü, içindeki ELF ile
  uygulamayı, kendi verilerini ve dahili depolama ile M.2'deki günlükleri.
  Oyunların ve verilerin olduğu gibi kalır. Yedeklerin ve USB
  sürücüsündeki günlükler de kalır. Bir şey kaldırılamazsa PS5 Cleanup
  başlatılabilir kalır ve günlüklerini saklar, böylece ne olduğunu
  görebilirsin.

GÜNCELLEMELER
  Başlangıçta PS5 Cleanup yeni bir sürüm olup olmadığını kontrol eder.
  Varsa üstte yeni sürüm bildirimi, Seçenekler'de de "Güncellemeyi al" (△)
  görünür. Yeni sürüm indirilir ve kontrol edilir (boyut, sağlama toplamı,
  gerçekten PS5 Cleanup olup olmadığı) ve PS5 Cleanup'ın şu an bulunduğu
  yere konur. "Evet, değiştir" (önerilir) eski dosyayı ancak yenisi
  tamamen kontrol edildikten sonra siler; "Hayır, ikisini de tut" yenisini
  yanına koyar. Bir şey ters giderse eski sürüm değişmeden kalır. Ardından
  "Yeni sürümü başlat" yeni sürümü hemen başlatır – eskisi kapanır.
  Yalnızca az önce kontrol edilen dosya başlatılır.
  Yeni sürümü başlatma düğmesi 1.6'dan beri var; 1.5'ten 1.6'ya
  güncellerken PS5 Cleanup'tan çık ve yeni dosyayı kendin başlat. 1.2'den
  güncellerken 1.2'deki güncelleyici yeni dosyayı eskisinin yerine koymak
  yerine yanına koyabilir. Bu durumda eski ps5cleanup_v1.2.elf dosyasını
  kendin sil. 1.3'ten itibaren güncelleme onu düzgünce değiştirir.


YEDEKLEME VE GERİ YÜKLEME
-------------------------
  Dokunmatik yüzey (düğme çubuğunda "Backup", tarayıcıda "Backup" düğmesi)
  neredeyse her ekrandan "Yedekle ve geri yükle"yi açar. Tarama ya da
  silme sırasında ve sonuç ekranında açmaz - orada yalnızca kısa bir uyarı
  çıkar. Silmeden önceki bir soruda (onay, DELETE yazma) dokunmatik yüzey
  soruyu iptal eder; seçimin kalır. Sayfa temizleme listesi gibi görünür:
  bölümler, simge resimleri, onay kutuları.
  - Yedekleme: oyun kayıtları, kupalar, resimler ve videolar, uygulamalar
    ve homebrew'lar verileri ve ayarlarıyla birlikte - USB sürücüsüne ya da
    M.2 SSD'ye, PS5-Cleanup-Sicherung klasörüne, her konsol için ayrı.
    Oyunlar yedeklenmez; jailbreak girişi yalnızca kendin işaretlersen
    yedeklenir. USB sürücüsü ve M.2 yoksa hedef de yoktur - yalnızca bir
    uyarı çıkar (genişletilmiş depolama hedef değildir). Önceden hiçbir
    şey işaretli gelmez, sen işaretlersin; zaten yedeklenmiş olan yeniden kopyalanmaz.
  - Geri yükleme (ikinci sekme, dokunmatik yüzey): geri gelmesi gerekeni
    işaretle. PS5'te eksik olan eklenir. Orada farklı olan yedekteki
    durumla değiştirilir; PS5'teki daha yeniyse PS5 Cleanup önce sorar.
    PS5'te o oyunun kupaları zaten olsa bile işaretlediğin kupalar geri
    gelir. Sonra başka bir şey geri yüklersen, önce geri gelen kalır. "Her
    şeyi temizle"den sonra sayfa doğrudan geri yüklemede açılır.
  - Test modu: yedekleme test modunda da çalışır (yalnızca kopyalanır,
    PS5'te her şey olduğu gibi kalır). Geri yükleme ancak test modu
    kapalıyken çalışır: geri yükleme sekmesinde △'ye basarsan uygulama
    test modunun açık olduğunu ve geri yüklemek için onu Options
    düğmesiyle kapatman gerektiğini söyler.
  - Bir yedekleme bitmediyse (iptal, dinlenme modu, yeniden başlatma) PS5
    Cleanup bunu bir sonraki sefer söyler - o zaman yeniden yedekle.
  - Kayıtlar yedekte iki sürüm tutar. Sağ ok tuşuyla en yenisi yerine
    bir öncekini geri yüklersin.
  - "Yedeği sil" bu PS5'in yedeğini tamamen siler - USB sürücüde ve
    M.2'de -, yalnızca sorduktan sonra.


2.1'DEKİ YENİLİKLER
-------------------
Yalnızca hata düzeltmeleri, yeni işlev yok.

Düzeltildi
- Kütüphanendeki oyunlar: sahip olduğun bir oyunu zaten kaldırmışsan,
  bazen hâlâ oyun olarak görünüyor ve kalıntıları silinemiyordu. Artık
  yalnızca kalıntılar gider. Oyun kütüphanende kalır.
- Oyunu olmayan simgeler: PS5 bunları kaldırmayı reddederse PS5 Cleanup
  artık sahip olduğun PS5 oyunlarının simgelerini de kaldırabilir.
- Doğru adlar: silinmiş oyunların kayıtları ve kalıntıları artık
  kütüphanendeki gibi adlandırılıyor, örneğin "RebelSettings" diye değil.
- Büyük USB sürücüleri: binlerce ve binlerce dosya içeren klasörler daha
  hızlı taranıyor. Sürücüde büyük bir yedek olsa bile boyutlar artık
  dakikalar değil saniyeler içinde hesaplanıyor.
- PS4 kupaları: yedekleme, silme ve geri yükleme, PS5'in sayaçları kendi
  listesiyle uyuşmadığında da artık çalışıyor. PS5'te o oyunun kupaları
  zaten olsa bile işaretlediklerin geri gelir. Bu, her sırayla, PS5
  kupalarıyla karışık olarak ve hepsini sildikten sonra da çalışır. PS4
  kupalarının özeti artık listede ayrı bir öğe değil: PS5 Cleanup, silme
  ve geri yükleme sırasında onu kendisi uyumlu tutar. Zaten bozuksa,
  taramadan sonra onarıp onarmayacağını sorar. Kupaların kendisi
  değiştirilmez.
- Kalıntılar duruyordu, Sony'nin veritabanında kullanılmayan alan varsa.
  Artık gidiyorlar.
- Büyük yedekler (binden çok daha fazla resim ve video) bellek dolduğu
  için yarıda duruyordu. Artık sonuna kadar gidiyor.
- Videolar kalıyordu, PS5 silmeyi kabul ettiği hâlde. Artık PS5 Cleanup
  böyle videoları ardından kendisi siliyor.
- Simgeler ve uygulamalar kalıyordu: PS5 bir kez yavaş yanıt verdiğinde,
  Sony'nin veritabanı oyunu bir yerde daha andığında ya da uygulama
  klasörü zaten yoksa. Artık gidiyorlar.
- Kayıtlı verilerinin yanındaki "_tmp_sdmemory" klasörü silinemiyordu.
  Artık hiçbir oyun ve başka uygulama açık değilse gidiyor.
- ps4mount ile oyunlar: PS5 Cleanup artık ps4mount kapanana kadar
  yeterince bekliyor. PS5 Cleanup uygulama olarak açıkken ps4mount hiç
  kapatılamıyordu ve oyunlar kalıyordu. Artık çalışıyor.
- Sony'nin hizmeti meşgul: başka bir program oyun kaydederken, örneğin
  Kraken Mount, PS5 yaklaşık 20 saniye yanıt vermiyor. PS5 Cleanup artık
  vazgeçmek yerine bekliyor.
- Gizlenen oyunlar: PS4Mount ve Home Screen Manager yüklü oyunlarını bazen
  birkaç saniyeliğine gizliyor. PS5 Cleanup artık geri gelmelerini
  bekliyor ve bu sırada hiçbir şey silmiyor.
- Kraken Mount: Onu sildiğinde, yüklü oyunlarınla ilgili küçük not
  dosyaları da artık siliniyor. Şimdiye kadar kalıyorlardı ve yalnızca
  oyunla birlikte silinebiliyorlardı.
- Geride daha az şey kalıyor: Tek bir dosya silinemezse yalnızca o dosya
  ve içinde bulunduğu klasörler kalır. Geri kalan her şey silinir.
  Genişletilmiş depolamada, M.2'de veya USB'de işaretlediğin oyunlar artık
  başka bir program oyun bağlamışken de siliniyor. "Her şeyi temizle"
  M.2'ye yine dokunmaz, sen açıkça eklemediğin sürece. Arka plandaki
  programların kapanmak için daha fazla zamanı var.
- Playden: GOG, Epic ve EA oyunları ile içe aktarılan oyunlar artık Steam
  oyunları gibi silinebiliyor. Playden hemen yanıt vermezse PS5 Cleanup
  vazgeçmek yerine tekrar soruyor.
- Çok fazla öğe: PS5 Cleanup artık çok daha az bellek kullanıyor – "Kalıcı
  olarak silinsin mi?" sayfası uzun süre açık kalsa bile.
- Resim ve videoları yedekleme: bir çekimin hangi hesaba ait olduğu
  belirlenemezse artık yedeklenmemiş sayılır. Önceden "yedeklendi"
  yazıyordu ama geri alınamıyordu.
- Silme sonrası karşılaştırma: silinen çekimler artık sayılıyor. Son
  uygulamayla birlikte boş klasörü de gittiğinde artık yalnızca kısmen
  mümkün olarak gösterilmiyor.
- Bir uygulamayı geri aldıktan sonra verilerinde artık "artık konsolda
  değil" yazmıyor.

Daha anlaşılır
- "Her şeyi temizle" artık doğrudan düğmenin üzerinde oyunlarının da
  silineceğini söylüyor.
- Kendi oyunların ve kayıtların: Bir klasörde yalnızca sende olan kayıtlar
  veya oyunlar varsa artık "kalıcı olarak gider" yazıyor, örneğin RPCS3,
  ProsperoEden veya Playden'in içe aktarma klasöründe. Şimdiye kadar bazen
  "yeniden kur" veya "yeniden indir" yazıyordu. Böyle klasörler yalnızca
  tek tek işaretlersen veya her şeyi temizlersen silinir ve silmeden
  önceki son soru onları adıyla gösterir.
- Bilerek dokunulmadı: PS5'te bir şey PS5 Cleanup'ın bildiğinden farklıysa
  ona dokunulmaz. Bu artık açıkça yazıyor ve hata gibi görünmüyor.
- Oyun hâlâ açık ya da ShadowMount hâlâ etkin: böyle öğeler listede artık
  "değişmedi" olarak görünüyor, "hata" olarak değil.
- Az bellek: PS5 Cleanup bu yüzden yedeklemeyi veya geri almayı durdurursa
  artık nedenini ve ne yapılabileceğini söylüyor. Silme sırasında bellek
  yetmezse Sony'nin veritabanı asla yarım değiştirilmiş kalmaz.
- Çeviriler: yanıltıcı ifadeler sekiz dilde iyileştirildi.
- Günlük: her reddin nedenini belirtiyor. Böylece hataları daha hızlı
  buluyorum. Ayrıca daha taramadan sonra, ileride neyin sorun
  çıkarabileceğini gösteriyor. Geri bildirimde "Hayır" dersen artık PS5
  Cleanup'ın bulduğu her şeyin listesi de gönderiliyor.


2.0'DAKİ YENİLİKLER
-------------------
- Firmware 14.00 ile 14.42 arası: PS5 Cleanup artık orada da tarıyor,
  siliyor, yedekliyor ve geri yüklüyor – ELF olarak, uygulama olarak ve
  tarayıcıda. kstuff gerekir; uygulama için ayrıca ShadowMount+.
- Uzun liste yerine simgeler: her şey üç sekmede – Oyunlar, Medya ve
  Diğer. Her simge resim, ad ve boyut gösterir. Açtığında ona ait olanları
  tek sayfada görürsün: güncellemeleri ve eklentileriyle oyun, kurulum
  dosyaları, veriler, resimler ve videolar. Kayıtların ve kupaların Diğer
  altında kendi simgeleri var.
- 4K'da akıcı ve net: uygulama artık PS5'in grafik yongasıyla çiziyor.
  Arka planda seçtiğin oyunun resmi görünür.
- Resimler ve videolar tek tek: her çekime önizlemesiyle bakabilir ve tek
  tek seçebilirsin; kendi çekimlerin ve kupa çekimleri ayrıdır – HDR
  çekimler de dahil.
- Yedekler bir bakışta: PS5 Cleanup uygulama olarak kuruluysa, simgesi her
  yedeğin hangi konsoldan ve hangi hesaptan geldiğini, ne zaman
  yapıldığını ve boyutunu gösterir. ✕ doğrudan geri yüklemeye götürür.
- Daha kolay geri yükleme: kayıtların ve kupaların geri gelmesi için artık
  oyun başlatman veya kupa kazanman gerekmiyor. Eksik olanı PS5 Cleanup
  kendisi oluşturur. Yalnızca hesabın hâlâ PS5'te olması gerekir.
- Açık oyunlar: hâlâ açık olan bir oyunun kayıtlarını veya kupalarını
  silmek ya da geri yüklemek istersen, PS5 Cleanup bunu önceden söyler ve
  oyunu kendisi kapatır.

Firmware 14.xx
- 14.00 ile 14.42 arasında başlatma: ELF orada da televizyonda kendi
  görüntüsünü gösterir. Uygulama kuruluysa ve kstuff ile ShadowMount+
  çalışıyorsa, onun yerine uygulamayı açar.
- kstuff olmadan neyin eksik olduğunu açıkça söyleyen bir uyarı gelir.
  Tarayıcıda PS5 Cleanup'ı yine de kullanabilirsin.
- kstuff sonrası bekleme: 14.xx'te kstuff daha yeni yüklenmişse PS5
  Cleanup 55 saniyeye kadar bekler. Aksi halde konsol çökebilir.
- ElNino jailbreak olarak tanınır ve durum çubuğunda gösterilir.
- 14.42'den yeni firmware henüz test edilmedi. PS5 Cleanup orada yalnızca
  tarar ve yedekler; silme ve geri yükleme bir güncellemeyle gelecek.
- 14.40 ve 14.42'de PS4 kupaları: silme, yedekleme ve geri yükleme orada
  da çalışıyor (14.42'de test edildi). Sony'nin kupa genel bakışı
  yüklenmeye devam ediyor.

Yeni arayüz
- Her yerde aynı: televizyon, uygulama ve tarayıcı aynı simgeleri
  gösterir. Tarayıcıda sıralamayı artık tek tıkla değiştirirsin.
- Simgeler: her oyunu hemen tanıman için uzun adlar en fazla üç satıra
  yazılır. Bu da yetmezse ad, seçili simgede kayar.
- Açılan simge: birbirine ait olanlar, → ile açılan ve ← ile kapanan tek
  bir satırdır – örneğin bir oyunun tüm eklentileri veya tüm kurulum
  dosyaları.
- Bilgi kartı: solda seçili satırın ne içerdiğini ve silindikten sonra ne
  olacağını görürsün; ayrıca klasörler, kaynak (ShadowMount, Store, disk
  veya fPKG), kimlik ve hesap.
- Durum çubuğu: model, firmware, boş alanlarıyla tüm sürücüler, sürücü
  eşleştirmesi ve jailbreak her zaman görünür.
- Kendi simgesi olmayan programlar Medya altında tek tek, programın kendi
  resmiyle durur. USB bellekteki programlar tek bir simgede toplanır.
- Payload Manager: indirdikleri kendi simgesindedir. Senin yüklediklerin
  ayrı bir satırdır ve PS5 Cleanup silmeden önce bir kez daha sorar.
- Sony'nin uygulama veritabanının kopyaları, ps5-db-restore gibi bir
  program bunları bir klasöre koyduysa, tek tek tarihiyle görünür. Böylece
  yanlışlıkla başka bir programla birlikte kaybolmazlar.
- Doğru adlar: artık kurulu olmayan PS5 oyunlarının kayıtları şimdi
  oyunlarının adını taşıyor. Önceden bazen yalnızca kimlik, hatta başka
  bir oyunun adı yazıyordu.
- Birden fazla kupa listesi: bir oyunun birden fazla listesi varsa,
  DRIVECLUB ve DRIVECLUB BIKES gibi, her biri kendi resmini gösterir.
- PS4 ve PS5 sürümü: bir oyunun iki sürümü de varsa etiketlenirler –
  resimlerinde ve videolarında da.
- Kurulum dosyaları: PS5 Cleanup, PKG dosyasından bunun oyun mu,
  güncelleme mi yoksa eklenti mi olduğunu okur ve doğru yerde gösterir.
- Artıklar oyununa ait: boş oyun klasörleri, bulut eşitleme notları,
  paylaşım ayarları ve USB disklerdeki oyunların bilgileri önceden "Diğer"
  altında dağınık duruyordu. Şimdi hepsini ilgili oyunda bulursun. Bir
  oyundan geriye başka bir şey kalmadıysa, artıkları "Diğer" altında tek
  satırda durur.
- Tarama ilerlemesi: yüzde ve kalan süre artık sıçramak yerine gerçek
  süreye göre ilerler. Her sürücü artık kendi ilerlemesini gösterir, bir
  sayaç da kaç boyutun sayıldığını.

Yedekle ve geri yükle
- Eksik klasörler: PS5'te kayıt veya kupa klasörleri eksikse, PS5 Cleanup
  artık bunları oluşturur. Önceden oyunu bir kez başlatman gerekiyordu.
  M.2 SSD'deki kendi klasörlerin yedeklenir, ancak 1.9'da olduğu gibi geri
  yükleme için sunulmaz. Gerekirse onları sürücüden kendin kopyala.
- Ya hep ya hiç: bir oyun kaydı, bir kupa seti veya bir çekim eksiksiz
  geri gelir ya da her şey olduğu gibi kalır. Yarıda iptal etsen bile
  hiçbir şey yarım kalmaz.
- Neyin geri geldiğini gör: artık PS5'te olmayan çekimler önizlemelerini
  yedekten gösterir. Oyunlar ve kupa listeleri de resimlerini oradan alır.
- Doğru hesap: çekimler ait oldukları hesaba geri döner. Bir yedeğin
  hesabı konsolda yoksa, bu hesaptan hiçbir şey geri gelmez ve sayfa bunu
  söyler. Bir gün PS5'i yine de yeniden kurarsan: önce ek olarak Sony'nin
  kendi yedeğini al ve ilk olarak onu geri yükle. O olmadan hesabın yeni
  bir dahili numara alır ve PS5 Cleanup 2.0 bu hesabın verilerini geri
  yükleyemez.
- Yedekte ad ve hesap kimliği: her hesabın yanında artık adı ve hesap
  kimliği yazar, Uzaktan Oynama için gereken biçimde de. Böylece yeniden
  kurulumdan sonra hangisinin hangi hesaba ait olduğunu bilirsin. PS5
  Cleanup hesap kimliğini yalnızca okur, asla değiştirmez.
- Yedek bilgisi: tam olarak bu durum yedeklenmişse, silerken geri
  yükleyebileceğin belirtilir.
- 1.9 yedeklerini kullanmaya devam edebilirsin. Resimler ve videolar için
  yedekteki tüm hesapların hâlâ PS5'te olması gerekir. Yedekte oyun kaydı
  ve kupa yoksa, resimleri ve videoları geri gelmez – 2.0 ile yeni bir
  yedek al.

Gizlilik
- Günlükler: hesabının dahili numarası ve konsolunun kimliği artık günlük
  dosyasında yer almıyor. Ad ve hesap kimliği orada hiç yoktu.
- Ad ve hesap kimliği: yalnızca ekranında ve yedeğinde bulunur. Sürücün
  kimdeyse orada okuyabilir.

Geliştirildi
- Daha hızlı tarama: birden fazla sürücü aynı anda, program dosyalarının
  çoğu da yalnızca bir kez okunur.
- PS menüsünden kapatılan uygulama: PS5 Cleanup o zaman düzgün kapanır ve
  bir sonraki açılışta eski yerden devam etmek yerine baştan başlar.
- Boyutlar artık kilitli satırlarda da görünür.
- Geri bildirimi artık yedekleme ve geri yüklemeden sonra da
  gönderebilirsin.
- Süren kurulumlara PS5 Cleanup dokunmaz.
- Yeni tanınan uygulamalar, örneğin Prospero Horizon, PartyLink ve
  BuzzCast. Prospero Horizon'da ana profilin Minecraft dünyaları tek tek
  görünür.
- Her zaman ücretsiz: seçeneklerde artık bu sayfanın adresi yazıyor. PS5
  Cleanup burada her zaman ücretsizdir. Bir yerde bunun için para
  ödediysen, gerek yoktu.

Düzeltildi
- Okunamayan bir klasör şimdiye kadar diğer her şeyi de durduruyordu.
  Artık yalnızca o klasör kalır, gerisi silinir (#3005).
- Açık oyun ve kupalar: oyun hâlâ açıkken kupalar silinebiliyor, kayıt ise
  kalıyordu. Artık oyun önce kapatılıyor.
- Ölü simge kalıyordu, çünkü başka oyunlar aynı paket bilgilerine sahipti
  (#2910).
- Gizli oyunlar: kütüphanede bir oyunu gizlediysen, sildikten sonra ölü
  bir simge kalıyordu. Artık kayboluyor.
- Çalışan ShadowMount oyunu: PS5 Cleanup artık ShadowMount'u durdurmadan
  önce oyunu kapatır. Oyun yine de bağlı kalırsa, sonuç sayfası gerçek
  nedeni söyler (#3200).
- Uygulama kstuff olmadan açılmıyordu ve kimse nedenini söylemiyordu.
  Artık PS5 Cleanup bunu önceden bildirir (#3122).
- "Yeniden tara" bir an için hâlâ önceki seferin yüzdesini gösteriyordu.
- Tekil ve çoğul resim ve videolarda artık tüm dillerde doğru (#2859).
- Bellek: art arda birkaç kez taramak her seferinde daha fazla bellek
  kullanıyordu. Bu artık geçmişte kaldı.


1.9'DAKİ YENİLİKLER
-------------------
Yeni
- Yedekle ve geri yükle: oyun kayıtları, kupalar, resimler ve videolar,
  uygulamalar ve homebrew'lar USB sürücüsüne ya da M.2'ye yedeklenir ve tek
  tek geri yüklenir - "Her şeyi temizle"den sonra da. Bkz. YEDEKLEME VE
  GERİ YÜKLEME.
- Daha doğru atama: eskiden "Diğer" altında duran birçok dosya ve klasör
  artık kendi programına ait - programın kendi dosyalarından ve
  kullanıcı geri bildirimlerinden tanınıyor.
- "Her şeyi temizle" ek sürücü olarak yalnızca M.2'yi sunar;
  genişletilmiş depolama ve USB sürücüleri her zaman dokunulmadan kalır.
- Mağaza resim önbelleği ve USB sürücülerindeki oyunlar hakkında bilgi:
  tek tek işaretlenince PSN olmadan simge resimlerinin eksik
  kalabileceğine dair bir uyarı gösterilir.
- Arapça, Rusça, Lehçe, Türkçe: TV'de, uygulamada ve tarayıcıda metinler;
  günlük İngilizce kalır. Yazı tipi artık Kiril alfabesini içeriyor;
  Arapça harfler birleştirilir ve sağdan sola yazılır.
- Koleksiyon klasörleri bölünür: bir programın veri klasöründeki games,
  saves, roms veya backups gibi klasörler öğelerine ayrılır. Açıkça
  yalnızca bir öğeye ait olan, örneğin onun bulut kopyası, onunla birlikte
  gider. Birden fazla öğeye ait olabilecek şeyler ile bağlantı ya da çok
  fazla öğe içeren koleksiyon klasörleri güvenlik için programda kalır.
- Yeni alan simgeleri genel bakışta.
- PS5NAS (/data/ps5share) kendi simgesine aittir; satır şifre kasasını
  belirtir.
İyileştirildi
- Daha hızlı tarama: USB sürücüsü takılıyken PS5 Cleanup daha önce okuduğu
  program dosyalarının not listesini tutar ve yalnızca değişenleri
  yeniden okur; boyutlar birden çok iş parçacığıyla sayılır. Genel bakış
  boyutlar sayılınca gelir (en fazla 30 sn – kalanı arka planda
  sayılır).
- Hedefsiz yedekleme ve geri yükleme: USB sürücüsü ve M.2 yoksa dokunmatik
  yüzey boş bir sayfa yerine bir uyarı gösterir. Genişletilmiş depolama
  bir yedekleme hedefi değildir.
- Genişletilmiş depolamadaki oyunlar: dahili SSD'deki simge bilgileri
  artık oyunun bloğunda görünür.
- Uygulama olmadan resimler ve videolar: Sony'nin hizmeti bunları yalnızca
  bir uygulamanın içinde siler. PS5 Cleanup yalnızca arka planda
  çalışıyorsa (uygulama kapalı, tarayıcıdan kullanım), öğe artık tam
  olarak bunu söyler - sonda da: PS5 Cleanup'ı simgesinden aç ve yeniden
  sil.
- Çalışan bir oyunun kaydı: oyunu açıkken (arka planda da) bir kayıt
  silinemez. Sonda artık günlük istemek yerine bu yazar.
- Sonuç sayfası: resim ve video satırları listedeki gibi görünür (oyun ve
  parça).
- "… SÜRÜMÜNDE YENİ" kutusu: yalnızca sunucudan gelir, böylece asla
  eski bir sürüm göstermez.
- Dinlenme modundan sonra günlük: uyanırken USB sürücüsü kısa bir süre
  kaybolduysa, günlük dosyası yeniden açılır ve devam eder.
- Tüm dillerdeki başlıklar doğru şekilde büyük harfle yazılır (Lehçe,
  Türkçe, Rusça) ve 1 KB altındaki boyutlar çevrilmiştir.
- "PS5 Cleanup" asla iki satıra bölünmez.
Düzeltildi
- Yanıt vermeyen USB bellek: yavaş ya da arızalı bir USB bellekteki program
  dosyası taramayı dakikalarca durdurabiliyordu (#2031, #2162). Artık 20
  sn sonra okunamaz sayılır.
- Tarama sırasında dinlenme modu: sonrasında USB sürücüsündeki her şey 0
  bayt görünebiliyordu. PS5 Cleanup artık uyandıktan sonra sürücüyü 30
  sn'ye kadar bekler ve yeniden tarar; sürücü geri gelmezse bu günlükte
  yazar.
- Yedekleme: bir öğenin Sony'deki listesi okunamazsa öğe yine de yedeklenmiş
  sayılıyordu. Artık yedeklenmedi olarak bildirilir.
- "Klavye açılamadı": tarayıcıda "Her şeyi temizle" ekranında DELETE doğru
  yazılmadan △ tuşuna basıldığında çıkıyordu. Artık yalnızca kelimeyi
  yazman istenir.
- İçinde yedek klasörü olan bir program klasörü, yedekler zaten ayrı bir
  öğe olduğu halde ayarlar öğesinde yedekler için uyarı veriyordu.
- Tarayıcı ve TV: bir ad üç satır gerektirdiğinde, altındaki metin ona
  değmek yerine daha aşağıdan başlar.

Eski sürümlerin değişiklikleri (1.8 ve öncesi), bilinen kısıtlamalar ve
eski bir ELF'e dönüş dahil, İngilizce kılavuzda (README_EN.txt) ve
GitHub'daki sürümler sayfasında yazılı.


PROGRAMIN ASLA DOKUNMADIKLARI
-----------------------------
- Sistem yazılımı ve disk sürücüsü eşleştirmesi
- Kullanıcı hesabı, etkinleştirme ve gerçek lisanslar
- Sony sistem uygulamaları ve sistem ayarları
PS5 uygulaması Sony'nin veritabanlarını yalnızca nokta atışı değiştirir:
silinen kayıtlı verilerin girişleri, sildiğin bir oyunun bozuk eklenti
bilgileri, bir aracın doğrudan Sony'nin uygulama listesine yazdığı ve
silmek için seçtiğin simgeler ve dosyaları Sony dışında silinmiş oyunların
girişleri. Bu değişikliklerin her biri önce kontrol edilir ve ya tamamen
yapılır ya da hiç yapılmaz.


NELER GİDEBİLİR (sen seçersin)
------------------------------
Her şey üç sekmede; her simge resim, ad ve boyut gösterir.
[1] Oyunlar - dahili SSD'de, M.2'de ve genişletilmiş depolamada (USB
    sürücüsü), konumu gösterilir. Simgenin içinde: oyun, güncellemeler ve
    her DLC ayrı ayrı seçilebilir (oyun kendi güncellemelerini ve DLC'sini
    de götürür), kurulum dosyaları (.pkg), veriler, resimler ve videolar.
[2] Medya - normal uygulamalar ve homebrew araçları, verileri ve ELF
    dosyalarıyla. Kendi simgesi olmayan programlar altta tek tek, USB
    sürücüsündeki programlar tek bir simgede toplanır.
[3] Diğer - her biri için bir simge: oyun kayıtları, kupalar, oyunu
    olmayan fotoğraf ve videolar, Diğer (hata raporları, geçici dosyalar,
    bilinmeyen klasörler ve kime ait olduğu kesin olmayan her şey) ve
    Jailbreak (sadece jailbreak'inin başlamak için ihtiyaç duyduğu şeyler;
    yalnızca tek tek seçilebilir, asla "Her şeyi temizle"nin parçası
    değildir).
Silinmiş oyunların artıkları kendi oyununda, "Artık konsolda değil"
altında durur.
Boş alanlar gösterilmez. Dahili SSD dışındaki öğeler (M.2, genişletilmiş
depolama, USB sürücüsü): seçilmişlerse ayrı bir onay gelir. USB
sürücüsündeki dosyalar yalnızca tek tek seçilebilir. "Her şeyi temizle"de
M.2'yi kendin eklersin – yoksa dokunulmadan kalır. Genişletilmiş depolamaya
hiçbir zaman dokunulmaz: üzerindeki oyunlar kalır, ancak bu oyunların dahili
SSD'deki simge bilgileri, simge resimleri, oyun kayıtları ve kupaları
silinir (PSN olmadan sonrasında simge resmi eksik olabilir).


ÖNEMLİ
------
- Veritabanını yeniden oluşturma seçeneğini KULLANMA (yukarıya bak). PS5
  Cleanup'ın değiştirmeden bırakmak zorunda kaldığı şeyler, sonunda sonuç
  ekranında nedeniyle birlikte gösterilir.
- Konsol birden kendiliğinden mi kapanıyor? Bazı değiştirilmiş PS4
  paketleri, çoğunlukla sonradan DLC eklenmiş güncellemeler, bozuk eklenti
  kayıtları içerir. PS5 bunları arka planda okuduğunda çöker ve kapanır –
  oyun çalışmıyor olsa bile. PS5 Cleanup bu tür oyunları tarama sırasında
  bulur ve "UYARI: bozuk eklenti kayıtları" ile gösterir. Çözüm: bu oyunu
  PS5 Cleanup ile sil (önce kayıtlar onarılır) ve değiştirilmemiş bir
  güncellemeyle yeniden kur.
- Silinen veriler kalıcı olarak gider – önceden yedeklemediğin kayıtlı
  veriler de.
- PS5 Cleanup başlarken açık oyunu kapatır – önce kaydet.
- Sen onaylamadan hiçbir şey silinmez (✕ tuşunu 2 saniye basılı tut ya da
  DELETE yaz) – test modunda da asla. Her soruda güvenli seçenek önceden
  seçilidir. Bir boyut henüz sayılmadıysa program önce onu sayar – bu
  sırada HİÇBİR ŞEY silinmez. "Seçime geri dön" = hiçbir şey olmaz.
- "Her şeyi temizle"den sonra jailbreak araçlarını yeniden kurman gerekir.
  Jailbreak giriş noktaları asla buna dahil değildir – yalnızca onları tek
  tek işaretlersen giderler.
- Program tarama sırasında bir hata bildirirse hiçbir şey silinmez –
  sadece yeniden tara. Eksik bir listeyle silmektense iptal etmek daha
  iyidir.
- Bir M.2 takılıysa ama program "M.2 SSD bulunamadı" bildiriyorsa: silme,
  PS5'i yeniden başlat.
- Riski sana aittir. Hatalar olabilir. Kayıtlı verileri, resimleri,
  videoları ve senin için önemli olan her şeyi önce yedekle.
- Sorun olursa: Seçenekler'de "Günlüğü kaydet" günlüğü USB sürücüsüne
  kaydeder (□ gösterir). Lütfen bana gönder (AYRINTILAR altında "GERİ
  BİLDİRİM" ve "Günlük" başlıklarına bak).


AYRINTILAR (yalnızca tam olarak bilmek istiyorsan)
--------------------------------------------------

Disk sürücüsü eşleştirmesi
  Slim ve Pro'da çıkarılabilir disk sürücüsü konsolla eşleştirilmiştir.
  Program eşleştirme durumunu okur ve gösterir. Sistem yazılımına ve
  sistem ayarlarına asla dokunmaz. Orijinal PS5'te eşleştirmesiz yerleşik
  bir sürücü vardır, Digital Edition'larda sürücü yoktur.
  Gösterim şunları ayırt eder: "Disk sürücüsü eşleştirilmiş (çevrimiçi)",
  "Disk sürücüsü eşleştirilmiş (fabrika)", "Disk sürücüsü eşleştirilmiş",
  "Eşleştirilmiş disk sürücüsü yok", "Eşleştirme tamamlanmadı" ve
  "Eşleştirmeyi kaldırma tamamlanmadı" (başlatıldı ama bitmedi) ve
  "Eşleştirme okunamıyor" (geçerli yanıt yok). PS5, bir sürücünün daha önce
  başka bir konsolla eşleştirilip eşleştirilmediğini anlayamaz.

Programları kapatma
  PS5 Cleanup başlarken o anda açık olan oyunu kapatır – önce kaydet.
  Silmeden önce PS5 Cleanup arka planda çalışan yüklü programları kapatır
  – yoksa silinenleri hemen yeniden oluştururlar. Jailbreak (yükleyici,
  kstuff, etaHEN, onionHEN, Byepervisor), nanoDNS, Payload Manager ve FTP
  sunucuları çalışmaya devam eder – silmek için tam olarak bunlar
  seçilmediyse. ShadowMount, ps4mount ve Playden kendi yollarıyla
  durdurulur. PS5 Cleanup'ın kendisi her zaman çalışmaya devam eder. Sonra
  ihtiyacın olanı yeniden yükle ya da PS5'i yeniden başlat (önerilir).

ShadowMount oyunları
  Menüde yalnızca bir simge vardır; oyunun kendisi M.2'de, dahili SSD'de
  ya da USB sürücüsündedir. Oyun silinirse simge her zaman onunla birlikte
  gider. Yalnızca simge silinirse, ShadowMount yeniden yüklenir yüklenmez
  geri gelir. Bir oyun dosyası bir bağlantının arkasındaysa yalnızca simge
  sunulur – asla diğer dosya değil. Game Compressor çalışırken ilgili oyun
  kilitlidir.

M.2 SSD
  M.2'deki klasörler açılır: içlerindeki her oyun ve her dosya ayrı bir
  öğedir. Klasörlerin kendisi kalır. Boş bir klasör yalnızca silme anında
  hâlâ boşsa kaldırılır.

Boyutlar
  Taramadan hemen sonra program her öğenin boyutunu arka planda sayar ve
  gösterir. "en az" şu demektir: tamamen sayılmadı (çok büyük ya da
  okunamıyor).

Kupalar
  Her oyun tek bir blok olarak gösterilir. Üstte kupa listesi: oyunun
  getirdiği kupaların açıklaması (adlar, metinler, resimler). Altında kupa
  ilerlemesi: bir hesabın hangi kupaları kazandığı – birden fazla hesapta
  her hesap için bir tane. İkisi farklı yerlerde saklanır ve ayrı ayrı
  işaretlenebilir. İlerlemeyi silmek: PSN ile eşitlenmiş kupalar oyunu bir
  sonraki başlatışında geri gelir, hiç eşitlenmemiş olanlar gider. "Her
  şeyi temizle", kalan oyunların kupa listelerini silmez.

Atama (hangi veri hangi simgeye ait?)
  Bir simgenin altına yalnızca açıkça kanıtlanmış olanlar girer: onun
  ID'sini taşıyan klasörler, onun adını taşıyan klasörler (büyük/küçük
  harf, boşluk ve tireler göz ardı edilir, "+" "plus" sayılır), adı bir
  oyunun baş harfleriyle ya da iç adıyla tam eşleşen klasörler (en az 4
  karakter ve yalnızca bir oyun uyuyorsa), klasörünün yanında adı klasörün
  adıyla başlayan bir dosya – ve programının kendisinin adını verdiği
  şeyler. Bunun için PS5 Cleanup simgelerin program dosyalarını okur
  (uygulama klasörleri, homebrew klasörleri, payload'lar); hiçbir şey
  değiştirilmez. İki simge eşit derecede uyuyorsa ya da bir program
  tamamen okunamadıysa hiçbir şey tahmin edilmez: öğe "Diğer" altında
  kalır. Yalnızca tahmin edilen (kanıtlanmamış) her şey, uygulamanın
  bloğunda kendi onay kutusuyla listelenir – bloğu işaretlemek onu
  dışarıda bırakır, "Her şeyi temizle" onu alır. Artık kurulu olmayan bir
  programın artıkları, açıkça ona aitse "Uygulamalar" altında o programla
  birlikte kalır. ELF dosyaları asla başka bir uygulamanın programı
  üzerinden atanmaz – bir program çoğu zaman yalnızca kullandığı başka
  araçların adını verir.

Koleksiyon klasörleri
  Bir program oyunları, kayıtları, ROM'ları ya da yedekleri /data
  altındaki veri klasörünün games, saves, roms ya da backups gibi
  koleksiyon klasörlerinde tutuyorsa, içlerindeki her parça ayrı bir
  öğedir. Açıkça yalnızca bir parçaya ait olan, örneğin onun bulut
  kopyası, onunla birlikte gider. Birden fazla parçaya ait olabilecek
  şeyler programda kalır, veri klasöründeki diğer her şey de. İçinde
  bağlantı ya da çok fazla parça olan bir koleksiyon klasörü bütünüyle
  programda kalır. Jailbreak'in, ShadowMount'un ve Playden'ın klasörleri
  bölünmez. Programın ayarları ayrı bir öğe olarak kalır.

Playden
  Steam, GOG, Epic ve EA oyunları ile içe aktarılan oyunlar tanınır ve
  Playden'ın oyun listesindeki girişleriyle birlikte kaldırılır; kayıtlı
  verileri "Kayıtlı veriler" altında resim ve adla gösterilir. Playden'ın
  kendi verileri kırmızıyla işaretlidir, çünkü onlar olmadan Playden artık
  başlamaz. Playden o sırada bir oyunu kuruyorsa oyun değişmeden kalır –
  Playden'ın bitirmesini bekle, sonra yeniden sil.

Jailbreak koruması
  Jailbreak'inin başladığı giriş noktaları tanınır ve asla otomatik
  işaretlenmez – ne tüm alan seçildiğinde ne de "Her şeyi temizle"de.
  Onları işaretlemek ya da silmek bir uyarı gösterir. Tanınanlar: YouTube
  (Y2JB), Netflix ('N Hack), Lua jailbreak'i (bilinen Lua oyunları ve
  kayıtları), PS2 kayıt jailbreak'i (Okage, Star Wars Racer Revenge, Jak
  X), Ren'Py jailbreak'i (yarpe), PS5 LiteJB, WebKit Autoloader (simge ve
  tarayıcının çevrimdışı depolaması, ayrıca PSH5/Goldengames) ve tarayıcı
  deposu. Yalnızca jailbreak'inin başlamak için ihtiyaç duyduğu şeyler
  korunur. Jailbreak araçları (etaHEN, Payload Manager, autoloader
  ayarları, güncelleme paketleri, ELF dosyaları) her zamanki gibi
  seçilebilir.

Test modu
  Başlangıçta test modu açıktır ve üstte "TEST MODU" yazar. Uygulama her
  şeyi gerçek silmedeki gibi gösterir, ama silme düğmeleri kilitlidir –
  onlara basarsan uygulama test modunun açık olduğunu söyler. Bir yedeği
  geri yüklemek de kilitlidir: geri yükleme sekmesinde △ yalnızca test
  modunu Options düğmesiyle kapatma uyarısını gösterir. Yedekleme ise test
  modunda da çalışır (yalnızca kopyalanır, PS5'te her şey olduğu gibi
  kalır). Test modunu kapatmak için: Seçenekler, "Test modu". Uygulama
  bunu hatırlamaz.

Silmeyi durdurma
  Silme sırasında ○ tuşunu bir saniye basılı tutmak, silmeyi geçerli öğeden
  sonra durdurur. Bir öğe asla yarıda kesilmez. Diğerlerinin hepsi
  değişmeden kalır ve sonuç ekranında öyle listelenir. PS5 Cleanup o zaman
  kendini kaldırmaz, böylece sonra devam edebilirsin.

Sonuç
  Sonuç ekranı her öğeyi gösterir: silindi, kısmen, değişmedi ya da hata.
  Bir şey kaldıysa nedeni ve ne yapılacağı hemen altında yazar. "Tekrar
  dene" yeniden tarar ve tam olarak kalanları işaretler.

Günlük
  Seçenekler, "Günlüğü kaydet" günlüğü gösterir (□) ve USB sürücüsüne
  kaydeder – her zaman, silmeden ve test modunda bile. PS5 Cleanup onu
  ayrıca kendiliğinden bir dosya olarak kaydeder
  (ps5cleanup_log_<tarih>_<saat>.txt) – USB sürücüsü varsa hemen
  başlangıçta, yoksa en geç silmeden önce. Hiçbir yere kaydedilemiyorsa
  PS5 Cleanup silmez. USB sürücüsüne kaydedilir; yoksa, doluysa ya da
  yazılamıyorsa dahili depolamada /data/PS5-Cleanup-Logs klasörüne; o da
  doluysa M.2'de PS5-Cleanup-Logs klasörüne. Her çalıştırma kendi
  dosyasını alır. 1.3'e kadar klasörlerin adı PS5-Cleanup-Protokolle idi –
  eski günlükler aynı şekilde işlenir. Klasörlerin kendisi asla silinmek
  üzere sunulmaz; içlerindeki eski günlükler PS5 Cleanup altında tek tek
  listelenir ve yalnızca onları işaretlersen gider – geçerli olan asla.
  PS5 Cleanup kendini tamamen kaldırırsa ("PS5 Cleanup'ı kaldır" ya da
  sonunda "Kaldır"), dahili depolama ve M.2'deki günlükleri de onunla
  gider – USB sürücüsündekiler her zaman kalır. Kaldırma tam olarak
  çalışmazsa tüm günlükler kalır. "Her şeyi temizle" de dahili depolama ve
  M.2'deki eski günlükleri kaldırır – geçerli olanı asla, USB
  sürücüsündekileri asla. Onları FTP ile ya da bir dosya yöneticisiyle al.

Gizlilik – PS5 Cleanup'ın sakladıkları ve gönderdikleri
  PS5'te PS5 Cleanup kendi simgesi (ve kopyaladıysan uygulama), günlükleri
  (USB sürücüsü, yoksa PS5'te), USB sürücüsünde bir not listesi
  (ps5cleanup_merkliste.txt: her program dosyasının yolu, boyutu, tarihi
  ve sağlama toplamı, programın andığı klasör adları, Kstuff-NG sürümü ve
  program sürümünün damgası - bir sonraki tarama daha hızlı olsun diye) ve
  yedekleme yaptıysan (içinde hesaplarının adı ve kimliği de bulunan)
  yedeğin dışında hiçbir şey saklamaz. Ayar yok. Uygulamadaki "PS5
  Cleanup'ı kaldır" (yalnızca ELF ile: silmenin sonunda "Kaldır") bunları
  konsoldan kaldırır; USB sürücüsündeki günlükler, not listesi ve yedek
  kalır, M.2'deki bir yedek de kalır. Not listesi PS5 Cleanup altında
  listelenir ve oradan silinebilir; bir sonraki taramada yeniden
  oluşturulur.
  - Güncelleme bildirimi: başlangıçta PS5 Cleanup GitHub'a
    (api.github.com) bir kez en son sürümü sorar. Yalnızca bu istek
    gönderilir – herhangi bir web sitesini açarken olduğu gibi GitHub
    internet adresini görür. İnternet yoksa hiçbir şey olmaz.
  - Güncellemeyi al: yalnızca Seçenekler'de bunu seçersen. O zaman PS5
    Cleanup yeni sürümü GitHub'dan indirir ve kaydetmeden önce kontrol
    eder (GÜNCELLEMELER bölümüne bak). Otomatik olarak çalıştırılmaz.
  - Tarayıcıdan kontrol: sayfa PS5'in kendisinden gelir ve yalnızca ev
    ağındaki cihazlara yanıt verir. İnternete hiçbir şey gitmez.
    Tarayıcıda, önbelleğindeki simge resimleri dışında (en fazla 10
    dakika) hiçbir şey kalmaz.
  - Başlangıç sayfası ve ad listesi: başlangıçta ve dili değiştirdiğinde
    PS5 Cleanup geri bildirim sunucusundan (feedback.ps5cleanup.workers.dev)
    başlangıç sayfası notlarını ve homebrew adlarının güncel listesini
    alır. Yalnızca istek, sürüm bilgileri ve dil kodu gönderilir – herhangi
    bir web sitesini açarken olduğu gibi sunucu internet adresini görür.
    İnternet yoksa hiçbir şey olmaz.
  - Geri bildirim: aşağıya bak. Sen "Gönder"i seçmeden hiçbir geri
    bildirim gönderilmez.

Geri bildirim (isteğe bağlı)
  Ekran sonunda "Yeniden başlat" ya da "Çık"tan önce gelir ve istediğin
  zaman Seçenekler'de "Geri bildirim ver" ile açılır. "Geri bildirim
  olmadan" her zaman mümkündür. Ekran açıldığında PS5 geri
  bildirim sunucusuna ulaşıp ulaşamadığını kısaca kontrol eder (yalnızca
  istek gönderilir). Ekranın sağ tarafı gönderilecek şeyin ana kısımlarını
  gösterir. Toplamda şunlar:
  - PS5 Cleanup sürümü, normal ya da test sürümü, derleme damgası
  - uygulama mı, ELF mi yoksa tarayıcı mı kullanıldığı; PS5 sistem dili
    (yalnızca dil kodu, ülke yok)
  - model numarası, firmware, disk sürücüsü eşleştirme durumu
  - kurulu jailbreak giriş noktaları, bağlı depolama (M.2, genişletilmiş
    depolama, USB sürücüsü), ShadowMount
  - sayılar: alan başına öğeler, seçilen, silinen, hatalar, bellek
    kullanımı, açılan alan, süre; "Kendin seç" mi yoksa "Her şeyi temizle"
    mi
  - okunamayan klasörler yalnızca alan, neden ve sayı olarak – yollar
    olmadan
  - Sony'nin başlık listesinden sayaçlar
  - hatalarda en fazla 16 kısa kod: adım, öğe türü, konum ve hata kodu,
    ayrıca programın kısa kodu
  - cevabın (her şey yolunda ya da bir şey işe yaramadı); "işe yaramadı"
    dediğinde isteğe bağlı olarak neyin işe yaramadığına bir dokunuş ("Bir
    şey eksik", "Yanlış gruplandı", "Silme başarısız", "Takılma / çökme")
    ve istersen kısa bir not (en fazla 200 karakter)
  - internetle: yüklü ve çalışan programların adları – yalnızca adlar,
    yollar yok
  - internetle ayrıca temizlenmiş günlük. Oyun ve uygulama adlarını ve
    konsolunun klasör yollarını içerir; IP, e-posta ve MAC adresleri, seri
    numaraları, kullanıcı ID'si ve yedek klasörünün adındaki konsol ID'si
    önceden kaldırılır.
  Asla gönderilmez: hesaplar, şifreler, IP ve MAC adresleri, seri
  numarası.
  İnternet varken PS5 ancak "Gönder"i seçtiğinde gönderir. İnternet yoksa
  bir QR kodu gösterir – yalnızca bilgileri ve sayıları içerir, günlüğü
  değil (o USB sürücüsünde kalır). Telefonunda "Gönder"e dokunana kadar
  hiçbir şey kaydedilmez. Birinin metin alanına yazdığı kişisel bilgileri
  (IP, e-posta ve MAC adresleri, seri numaraları, uzun sayılar) PS5
  göndermeden önce kaldırır – "Notun" tam olarak neyin gönderildiğini
  gösterir. Her web sitesi ziyaretinde olduğu gibi sunucu internet adresini
  kısa süre görür – kaydedilmez. Sayfa Cloudflare üzerinde çalışır:
  https://feedback.ps5cleanup.workers.dev (gizlilik bildirimi orada
  /datenschutz altında).
  İstek üzerine geri bildirimin silinir: GitHub'da bir issue aç
  (https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues) ve gönderdikten
  sonra gösterilen numarasını yaz (ya da yaklaşık saati ve modeli).

Sistem klasörü
  Homebrew simgeleri, yazmaya karşı korumalı sistem alanında (/system_ex)
  boş bir klasör oluşturur. PS5 Cleanup bunu simgeyle birlikte
  kaldırabilmek için bu alanı ShadowMount ile aynı komutla yazılabilir
  yapar ve ShadowMount gibi bir sonraki yeniden başlatmaya kadar öyle
  bırakır. Yeniden başlatma yazma korumasını geri getirir. Orada yalnızca
  seçilen simgelerin boş klasörleri ve Sony'nin önce gerçekten artık
  kaldığını onayladığı başlatma klasörleri silinir – asla Sony'nin
  dosyaları.

Dil
  Dil, PS5 sistem diline göre belirlenir (Almanca, İspanyolca, Portekizce,
  Fransızca, İtalyanca, Arapça, Rusça, Lehçe ya da Türkçe, değilse
  İngilizce). Başlangıç ekranında □ dili değiştirir (Deutsch -> English ->
  Español -> Português -> Français -> Italiano -> العربية -> Русский ->
  Polski -> Türkçe), taramadan sonra da (o zaman yeniden tarar). Almanca
  ve İngilizce dışındaki tüm dillerde günlük İngilizcedir.

Dosyalar
  ps5cleanup_v2.1.elf          PS5 uygulaması (test modunda başlar)
  README_TR.txt                bu kılavuz (Türkçe)
  README_EN.txt                bu kılavuz (İngilizce, tüm sürümlerin
                               geçmişiyle)
  LIESMICH.txt                 bu kılavuz (Almanca)
  LEEME.txt                    bu kılavuz (İspanyolca)
  LEIAME.txt                   bu kılavuz (Portekizce)
  LISEZMOI.txt                 bu kılavuz (Fransızca)
  LEGGIMI.txt                  bu kılavuz (İtalyanca)
  README_AR.txt                bu kılavuz (Arapça)
  README_RU.txt                bu kılavuz (Rusça)
  README_PL.txt                bu kılavuz (Lehçe)
  LICENSE                      PS5 uygulamasının lisansı (GPL-3.0)
  HINWEISE_LIZENZEN.txt        başka yazarların bileşenleri ve eski
                               Windows sürümünün MIT lisansı (Almanca ve
                               İngilizce)
  LIZENZ_ZUSATZ.txt            ad ve köken hakkında ek koşullar (2.0'dan
                               itibaren)
  SHA256.txt                   dosyaların sağlama toplamları
  Ayrı indirme (isteğe bağlı):
  PS5Cleanup_App_2.1.zip       kendi simgesi olan uygulama, PS5 Cleanup'ı
                               kendisi başlatır (UYGULAMA OLARAK bölümüne
                               bak)
  Kaynak kodu GitHub'da:
  https://github.com/xXBneutzerNameXx/PS5-Cleanup


YASAL BİLGİLER
--------------
PS5 Cleanup, da_Chris86'nın resmi olmayan, bağımsız bir topluluk
projesidir. Sony Interactive Entertainment ile bağlantılı değildir, onun
tarafından onaylanmamış ya da desteklenmemiştir. PlayStation ve PS5, Sony
Interactive Entertainment Inc.'in ticari markalarıdır.

Lisans: PS5 uygulaması GNU General Public License v3.0 ya da daha yeni bir
sürümü (GPL-3.0) altında lisanslanmıştır – Copyright (c) 2026 da_Chris86.
Eski Windows sürümünün kodu MIT Lisansı altındadır. Ayrıntılar ve başka
yazarların bileşenleri HINWEISE_LIZENZEN.txt içinde.

PS5 Cleanup ücretsizdir. Onu her zaman
https://github.com/xXBneutzerNameXx/PS5-Cleanup adresinden ücretsiz
alırsın - bir yerde para ödediysen, gerek yoktu. Değiştirilmiş veya kendin
derlenmiş sürümler da_Chris86 sürümü gibi gösterilemez
(LIZENZ_ZUSATZ.txt).

da_Chris86 tarafından Claude (Anthropic) ile geliştirildi. Bağımsız kod
incelemesi: Claude Code. Fikir, gereksinimler ve gerçek konsoldaki testler
da_Chris86'dan.

Çeviride bir hata mı fark ettin? GitHub'da bildir.

