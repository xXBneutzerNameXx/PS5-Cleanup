# PS5 Cleanup 1.9 – Tüm değişiklikler


**Yedekle ve geri yükle**
- **Tek sayfa, iki sekme:** yedekleme ve geri yükleme, temizlikteki liste gibi görünür – simge resimleri, her oyun ya da uygulama için bir blok ve işaretlerle. Dokunmatik yüzey sayfayı neredeyse her yerde açar (tarama ve silme sırasında ve sonuç sayfasında değil) ve sekmeyi değiştirir; □ sekmedeki her şeyi işaretler ya da işareti kaldırır. Açıldığında hiçbir şey işaretli değildir.
- **Neler yedeklenir:** oyun kayıtları, kupalar (PS4 ve PS5), resimler ve videolar, uygulamalar ve homebrew'lar verileriyle birlikte – PS5'in Oyunlar altında gösterdiği homebrew'lar da (program klasörü olarak) ve araç simgeleri. Oyunların kendisi, önbellekler, kilit dosyaları ve PS5 Cleanup'ın kendisi yedeklenmez; jailbreak girişi yalnızca işaretlersen.
- **Nereye:** USB sürücüdeki ya da M.2'deki `PS5-Cleanup-Sicherung` klasörüne, her konsol için ayrı; ikisi de varsa PS5 Cleanup sorar. Yedek, 4 GB'tan küçük parçalı arşivlerde durur – bu FAT32'de de çalışır. Genişletilmiş depolama hedef değildir; USB sürücü ve M.2 yoksa boş sayfa yerine bir ipucu gelir.
- **Yalnızca değişen:** zaten yedeklenmiş olan yeniden kopyalanmaz. Düğme önceden ne olacağını (örn. 13 öğe · 2,1 GB) ve boş alanı – ya da yetmediğini – gösterir.
- **“Önceki durum” ile kayıtlar:** oyun kayıtlarında yedek önceki durumu da saklar. Geri yüklerken → en yeni durum ile önceki durum arasında geçiş yapar.
- **İlerleme:** yüzde, GB, hız ve kalan süreyle ayrı bir sayfa. İptal, büyük bir dosyanın ortasında bile hemen çalışır.
- **Geri yükleme:** eksik olan eklenir, farklı olan değiştirilir (işaretlediğin); PS5'teki daha yeni olan yalnızca sorduktan sonra, mevcut kupalar asla. Bir bloğun başlığı yedeğin durumunu ve kaç parçanın eksik ya da farklı olduğunu gösterir. “Her şeyi temizle” sonrasında sayfa doğrudan geri yüklemede açılır.
- **Yeniden kaydedilir:** PS5 Cleanup geri yüklenen kayıtları ve çekimleri Sony'nin listelerine tekrar yazar – yeniden oyunlarının yanında ve medya galerisinde görünürler. Uygulamalar Sony'nin yükleyicisiyle yeniden kurulur, araç simgeleri yeniden kaydedilir.
- **Simge resimleriyle:** geri yüklerken kupalar, resimler ve videolar da oyunlarının simge resmini gösterir – silinmiş oyunlarda yedekteki aynı oyunun kayıtları ya da çekimleri üzerinden. PS5'te bir uygulamanın resmi eksikse yedekten gelir.
- **Kupaları geri yükleme:** PS4 oyunları hesabın kupa özetine tekrar yazılır. Mevcut bir özet tamamlanır, asla değiştirilmez – yalnızca PS5'in silmeden sonra kendisinin oluşturduğu boş bir özet yedektekiyle değiştirilir. PS5 kupaları yalnızca listeleriyle birlikte geri gelir. Bir şey uyuşmazsa her şey olduğu gibi kalır.
- **Geri yüklemeden sonra** PS5 Cleanup, PS5'in şimdi mi yoksa sonra mı yeniden başlatılacağını sorar.
- **Bir şey ters gitse bile güvenli:** yarıda kalan bir yedekleme ya da geri yüklemeyi PS5 Cleanup bir sonraki sefer fark eder; yarım geri yüklenenler işaretli kalır, önceki yedek korunur. Sürücü çıkarılırsa ya da PS5 dinlenme moduna geçerse sayfa ne olduğunu ve ne yapılacağını söyler. Bellek azaldığında PS5 Cleanup düzgünce durur. Yedekleme ve geri yükleme sırasında PS5 Cleanup, PS5'i uyanık tutar – ELF olarak da uygulama olarak da.
- **Yedek korunur:** “Her şeyi temizle” onu asla silmez; listede kilitli durur. Yalnızca Seçenekler'deki “Yedeği sil” ile silinebilir – USB sürücüde ve M.2'de, sen onayladıktan sonra ve yalnızca bir yedek varsa.
- **Daha yeni bir sürümden yedek:** bir yedek PS5 Cleanup'ın daha yeni bir sürümüyle oluşturulduysa PS5 Cleanup önce güncellemen gerektiğini söyler ve yedeği değiştirmez.
- **Test modunda** hiçbir şey geri yüklenmez. Gönderilen günlükte konsolun kimliği karartılır.
- **Tarayıcıda Yedekle ve geri yükle:** liste artık fare tekerleği ve kaydırma çubuğuyla kaydırılabiliyor.

**Kupalar**
- **PS4 kupaları – genel bakış artık yüklenmiyordu:** 1.8 ve öncesinde PS4 kupalarını silmek PS5'in kupa genel bakışını bozabiliyordu (yüklenemiyor) ve bir PS4 oyunu açılışta takılabiliyordu – hesabın kupa özeti oyunu hâlâ içeriyordu. 1.9 silerken tek bir PS4 oyununu kupa özetinden çıkarır ve kupalarını düşer, bazıları kazanılmış olsa bile; bir şey uyuşmazsa PS5 Cleanup hiçbir şeyi değiştirmez. İlerlemesi olan bir PS4 oyununun listesi yalnızca ilerlemeyle birlikte silinir.
- **Oyuna ve kupa durumuna göre ipuçları:** bir PS4 oyununun tek başına mı yoksa yalnızca hesabın tüm PS4 kupalarıyla birlikte mi gidebileceğini kutu artık o hesap için söylüyor. Kupa listelerinde oyunun hâlâ olup olmadığını ve listenin tek başına mı yoksa yalnızca ilerlemenle mi gidebileceğini belirtir; kurulu bir PS4 oyununun listesi oyun durdukça kalır.
- **Bir hesabın PS4 kupaları birliktedir:** kupa özetini işaretlersen o hesaptaki tüm PS4 oyunlarının ilerlemesi de gelir; bir hesabın son PS4 oyunu yalnızca kupa özetiyle birlikte gider.
- **PS5 kupaları:** bir PS5 oyununun listesi ilerlemesi olmadan silindiyse PS5 artık hiçbir kupayı yükleyemiyordu. Liste artık yalnızca ilerlemeyle birlikte silinir.
- **Genişletilmiş depolamadaki bir oyunun kupaları** artık o oyuna ait.
- **Bir hesabın PS4 kupalarının ortasında durdurma:** o hesabın kalan parçaları yine de sonuna kadar silinir, böylece hiçbir şey yarım kalmaz.

**Yeni**
- **Arapça, Rusça, Lehçe, Türkçe:** TV'de, uygulamada ve tarayıcıda metinler; günlük İngilizce kalır. Yazı tipi artık Kiril alfabesini içeriyor; Arapça harfler birleştirilir ve sağdan sola yazılır (#1709, #1638, #1961).
- **Koleksiyon klasörleri bölünür:** bir programın veri klasöründeki `games`, `saves`, `roms` veya `backups` gibi klasörler öğelerine ayrılır. Açıkça yalnızca bir öğeye ait olan, örneğin onun bulut kopyası, onunla birlikte gider. Birden fazla öğeye ait olabilecek şeyler ile bağlantı ya da çok fazla öğe içeren koleksiyon klasörleri güvenlik için programda kalır.
- **Geri bildirimlerinden atama:** günlüklerinde sık sık “Diğer” altında görünen adlar artık kendi programına ait – programın kendi dosyalarından tanınıyor.
- **Klasörün kendisinden tanıma:** bir program klasöründe tanınabilir izler bırakıyorsa PS5 Cleanup klasörü ona eşleştirir – program dosyası olmasa bile.
- **“Her şeyi temizle”** ek sürücü olarak yalnızca M.2'yi sunar; genişletilmiş depolama ve USB sürücüleri her zaman dokunulmadan kalır.
- **“Her şeyi temizle” ve genişletilmiş depolamadaki oyunlar:** oyunların kendisi kalır. Dahili SSD'deki simge bilgileri ve simge resimleri artık birlikte gider – PS5 Cleanup bunu belirtir; PSN olmadan simge resmi sonra eksik olabilir.
- **Mağaza resim önbelleği ve USB sürücülerindeki oyunlar hakkında bilgi:** tek tek işaretlenince bir uyarı – PSN olmadan sonra simge resimleri eksik kalabilir (GitHub #9).
- **Yeni alan simgeleri** genel bakışta.
- **Listenin üstünde toplam:** her listenin üstünde sekmesinin toplamı görünür.
- **PS5NAS** (`/data/ps5share`) kendi simgesine aittir; satır şifre kasasını belirtir.

**İyileştirildi**
- **Hata arama için günlük:** günlük artık her soruyu seçilen yanıtla, tarama sırasında okunamayanları (PS5’in yanıtıyla), başlangıçtaki yetkileri ve yedekleme ile geri yüklemede seçilen her öğeyi durumuyla birlikte kaydediyor – böylece sorunlar tekrar sormadan izlenebilir.
- **Günlük:** 13.60'tan yeni bir firmware açıkça belirtilir; her şey okunamadıysa etkilenen ilk dosya nedeniyle birlikte yazılır; sistem alanındaki fabrika çıkışı olmayan dosyalar listelenir.
- **Daha hızlı tarama:** USB sürücüsü takılıyken PS5 Cleanup daha önce okuduğu program dosyalarının not listesini tutar ve yalnızca değişenleri yeniden okur; boyutlar birden çok iş parçacığıyla sayılır. Genel bakış boyutlar sayılınca gelir (en fazla 30 sn – kalanı arka planda sayılır).
- **Genişletilmiş depolamadaki oyunlar:** dahili SSD'deki simge bilgileri artık oyunun bloğunda görünür.
- **Uygulama olmadan resimler ve videolar:** Sony'nin hizmeti bunları yalnızca bir uygulamanın içinde siler. Uygulama kapalıysa (tarayıcıdan kontrol ya da yalnızca ELF), PS5 Cleanup artık onu kendisi açar ve sonra siler. Açılamazsa sonuç sayfası nedenini ve ne yapılacağını söyler.
- **Çalışan bir oyunun kaydı:** oyunu açıkken (arka planda da) bir kayıt silinemez. Sonuç sayfasında artık günlük istemek yerine bu yazar.
- **Oyun hâlâ kısmen duruyor:** Sony büyük bir oyunu hâlâ arka planda siliyorsa, sonuç sayfası artık bunun bir hata olmadığını ve birkaç dakika sonra tekrar bakman gerektiğini söylüyor (#2409).
- **Sonuç sayfası:** resim ve video satırları listedeki gibi görünür (oyun ve parça).
- **“… SÜRÜMÜNDE YENİ” kutusu:** yalnızca sunucudan gelir, böylece asla eski bir sürüm göstermez.
- **Dinlenme modundan sonra günlük:** uyanırken USB sürücüsü kısa bir süre kaybolduysa, günlük dosyası yeniden açılır ve devam eder.
- **Tüm dillerdeki başlıklar** doğru şekilde büyük harfle yazılır (Lehçe, Türkçe, Rusça) ve 1 KB altındaki boyutlar çevrilmiştir.
- **“PS5 Cleanup”** asla iki satıra bölünmez.
- **Lehçe ve Rusça:** sayılardan sonraki kelimeler doğru biçimde.
- **Tarayıcı:** çok uzun adlar kesilmek yerine seçili satırda televizyondaki gibi kayar; alt çubuk kaymak yerine küçülür.
- **Daha fazla veri eşleştirildi:** nexHEN’in ayarları ve araç kutusu simgeleri tek bir blok; Ghost Play, Ghost Launcher, WheelPad, SmashStation Ultimate, BarrelRollPS64, Mariachii, Disc Dumper, EarthRitu ve diğerlerinin veri klasörleri artık kendi uygulamalarına ait.
- **Daha fazla veri eşleştirildi:** Super Odyssey (kendi oyunu ve anahtar dosyası prod.keys – kırmızı işaretli, silindikten sonra tamamen gider), Ghost VR (modlar ve oturum açma) ve PS5 Volume Bridge artık kendi uygulamasına ait.
- **Daha da fazla eşleştirildi:** Kodi (PS5MC) eklentileri ve medya kütüphanesiyle – kırmızı işaretli –, garlic-worker, VIVR ve ps5-mvfg, PKG Folderizer, PS5Upload, trophies360 ve diğerleri.
- **Yalnızca Sony’nin uygulama veritabanında kalan oyun:** bir oyun yalnızca orada kayıtlıysa ve oyun grubu yüklü olmayan bir sürümü gösteriyorsa her şey yerinde kalıyordu. 1.9, artık hiçbir kullanıcıda olmayan böyle bir kaydı kaldırır (#2181).
- **Adında sürüm numarası olan klasörlerdeki uygulamalar**, Home Screen Manager veya PS5 PC Game Launcher gibi, artık “Diğer” yerine kendi simgelerine ait (#2514).
- **Çok fazla kayıt:** 3.000'den fazla kayıtta uygulama ekranının belleği yetmiyor ve yeniden bağlanıyordu. 1.9 bunun için sistemden daha fazla bellek alır (#2592).
- **Başlatma hatası 0x80020008:** PS5 Cleanup arayüzün yine de çalışıp çalışmadığını kontrol eder, çalışmıyorsa bir kez daha dener ve çıkış yolunu söyler; kod günlükte yer alır.

**Düzeltildi**
- **Yanıt vermeyen USB bellek:** yavaş ya da arızalı bir USB bellekteki program dosyası taramayı dakikalarca durdurabiliyordu (#2031, #2162). Artık 20 sn sonra okunamaz sayılır.
- **Tarama sırasında dinlenme modu:** sonrasında USB sürücüsündeki her şey 0 bayt görünebiliyordu. PS5 Cleanup artık uyandıktan sonra sürücüyü 30 sn'ye kadar bekler ve yeniden tarar; sürücü geri gelmezse bu günlükte yazar.
- **“Klavye açılamadı”**: tarayıcıda “Her şeyi temizle” ekranında DELETE doğru yazılmadan △ tuşuna basıldığında çıkıyordu. Artık yalnızca kelimeyi yazman istenir.
- **İçinde yedek klasörü olan bir program klasörü**, yedekler zaten ayrı bir öğe olduğu halde ayarlar öğesinde yedekler için uyarı veriyordu.
- **Tarayıcı ve TV:** bir ad üç satır gerektirdiğinde, altındaki metin ona değmek yerine daha aşağıdan başlar.
- **Kimliği FAKE78 ile başlayan bir uygulama** (örneğin Playmuth) Playden bloğunda görünüyordu. Artık orada yalnızca gerçekten Playden’e ait uygulamalar var.
- **Adında kontrol karakteri olan dosya:** bir uygulamanın veri klasöründe böyle bir dosya varsa PS5 Cleanup güvenlik için duruyordu. 1.9 onu uygulama klasörüyle birlikte siler ve nedenini günlükte belirtir (#2308).
- **Başlangıçta çökme:** kstuff daha yeni yüklendiyse uygulamaya geçmek konsolu çökertebiliyordu. Bu durumda PS5 Cleanup artık 20 sn'ye kadar bekler.
- **Geride kalan sahte lisans:** bir oyunun yalnızca bir ShadowMount simgesi ve dahili SSD'de bir oyun dosyası varsa, sahte lisansı “Her şeyi temizle” sonrasında kalıyordu. Artık oyun dosyasıyla birlikte gider.
- **“Her şeyi temizle” sonrası kalıntılar:** Kraken Mount verileri ve bir homebrew önbelleği geride kalıyordu. PS5 Cleanup artık ikisini de buluyor.
- **ELF arayüzünün web önbelleği** Diğer altında duruyordu. Artık PS5 Cleanup'a ait ve kaldırırken birlikte silinir.
- **Çizim sırasında arayüzün nadir çökmesi** (1.4'ten beri) düzeltildi.
