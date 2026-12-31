# PS5 Cleanup 2.0 – Tüm değişiklikler

**Firmware 14.xx**
- **14.00 ile 14.42 arasında başlatma:** ELF orada da televizyonda kendi görüntüsünü gösterir. Uygulama kuruluysa ve kstuff ile ShadowMount+ çalışıyorsa, onun yerine uygulamayı açar.
- **kstuff olmadan** neyin eksik olduğunu açıkça söyleyen bir uyarı gelir. Tarayıcıda PS5 Cleanup'ı yine de kullanabilirsin.
- **kstuff sonrası bekleme:** 14.xx'te kstuff daha yeni yüklenmişse PS5 Cleanup 55 saniyeye kadar bekler. Aksi halde konsol çökebilir.
- **ElNino** jailbreak olarak tanınır ve durum çubuğunda gösterilir.
- **14.42'den yeni firmware** henüz test edilmedi. PS5 Cleanup orada yalnızca tarar ve yedekler; silme ve geri yükleme bir güncellemeyle gelecek.
- **14.40 ve 14.42'de PS4 kupaları:** silme, yedekleme ve geri yükleme orada da çalışıyor (14.42'de test edildi). Sony'nin kupa genel bakışı yüklenmeye devam ediyor.

**Yeni arayüz**
- **Her yerde aynı:** televizyon, uygulama ve tarayıcı aynı simgeleri gösterir. Tarayıcıda sıralamayı artık tek tıkla değiştirirsin.
- **Simgeler:** her oyunu hemen tanıman için uzun adlar en fazla üç satıra yazılır. Bu da yetmezse ad, seçili simgede kayar.
- **Açılan simge:** birbirine ait olanlar, → ile açılan ve ← ile kapanan tek bir satırdır – örneğin bir oyunun tüm eklentileri veya tüm kurulum dosyaları.
- **Bilgi kartı:** solda seçili satırın ne içerdiğini ve silindikten sonra ne olacağını görürsün; ayrıca klasörler, kaynak (ShadowMount, Store, disk veya fPKG), kimlik ve hesap.
- **Durum çubuğu:** model, firmware, boş alanlarıyla tüm sürücüler, sürücü eşleştirmesi ve jailbreak her zaman görünür.
- **Kendi simgesi olmayan programlar** Medya altında tek tek, programın kendi resmiyle durur. USB bellekteki programlar tek bir simgede toplanır.
- **Payload Manager:** indirdikleri kendi simgesindedir. Senin yüklediklerin ayrı bir satırdır ve PS5 Cleanup silmeden önce bir kez daha sorar.
- **Sony'nin uygulama veritabanının kopyaları**, ps5-db-restore gibi bir program bunları bir klasöre koyduysa, tek tek tarihiyle görünür. Böylece yanlışlıkla başka bir programla birlikte kaybolmazlar.
- **Doğru adlar:** artık kurulu olmayan PS5 oyunlarının kayıtları şimdi oyunlarının adını taşıyor. Önceden bazen yalnızca kimlik, hatta başka bir oyunun adı yazıyordu.
- **Birden fazla kupa listesi:** bir oyunun birden fazla listesi varsa, DRIVECLUB ve DRIVECLUB BIKES gibi, her biri kendi resmini gösterir.
- **PS4 ve PS5 sürümü:** bir oyunun iki sürümü de varsa etiketlenirler – resimlerinde ve videolarında da.
- **Kurulum dosyaları:** PS5 Cleanup, PKG dosyasından bunun oyun mu, güncelleme mi yoksa eklenti mi olduğunu okur ve doğru yerde gösterir.
- **Artıklar oyununa ait:** boş oyun klasörleri, bulut eşitleme notları, paylaşım ayarları ve USB disklerdeki oyunların bilgileri önceden “Diğer” altında dağınık duruyordu. Şimdi hepsini ilgili oyunda bulursun. Bir oyundan geriye başka bir şey kalmadıysa, artıkları “Diğer” altında tek satırda durur.
- **Tarama ilerlemesi:** yüzde ve kalan süre artık sıçramak yerine gerçek süreye göre ilerler. Her sürücü artık kendi ilerlemesini gösterir, bir sayaç da kaç boyutun sayıldığını.

**Yedekle ve geri yükle**
- **Eksik klasörler:** PS5'te kayıt veya kupa klasörleri eksikse, PS5 Cleanup artık bunları oluşturur. Önceden oyunu bir kez başlatman gerekiyordu. M.2 SSD'deki kendi klasörlerin yedeklenir, ancak 1.9'da olduğu gibi geri yükleme için sunulmaz. Gerekirse onları sürücüden kendin kopyala.
- **Ya hep ya hiç:** bir oyun kaydı, bir kupa seti veya bir çekim eksiksiz geri gelir ya da her şey olduğu gibi kalır. Yarıda iptal etsen bile hiçbir şey yarım kalmaz.
- **Neyin geri geldiğini gör:** artık PS5'te olmayan çekimler önizlemelerini yedekten gösterir. Oyunlar ve kupa listeleri de resimlerini oradan alır.
- **Doğru hesap:** çekimler ait oldukları hesaba geri döner. Bir yedeğin hesabı konsolda yoksa, bu hesaptan hiçbir şey geri gelmez ve sayfa bunu söyler. **Bir gün PS5'i yine de yeniden kurarsan:** önce ek olarak Sony'nin kendi yedeğini al ve ilk olarak onu geri yükle. O olmadan hesabın yeni bir dahili numara alır ve PS5 Cleanup 2.0 bu hesabın verilerini geri yükleyemez.
- **Yedekte ad ve hesap kimliği:** her hesabın yanında artık adı ve hesap kimliği yazar, Uzaktan Oynama için gereken biçimde de. Böylece yeniden kurulumdan sonra hangisinin hangi hesaba ait olduğunu bilirsin. PS5 Cleanup hesap kimliğini yalnızca okur, asla değiştirmez.
- **Yedek bilgisi:** tam olarak bu durum yedeklenmişse, silerken geri yükleyebileceğin belirtilir.
- **1.9 yedeklerini** kullanmaya devam edebilirsin. Resimler ve videolar için yedekteki tüm hesapların hâlâ PS5'te olması gerekir. Yedekte oyun kaydı ve kupa yoksa, resimleri ve videoları geri gelmez – 2.0 ile yeni bir yedek al.

**Gizlilik**
- **Günlükler:** hesabının dahili numarası ve konsolunun kimliği artık günlük dosyasında yer almıyor. Ad ve hesap kimliği orada hiç yoktu.
- **Ad ve hesap kimliği:** yalnızca ekranında ve yedeğinde bulunur. Sürücün kimdeyse orada okuyabilir.

**Geliştirildi**
- **Daha hızlı tarama:** birden fazla sürücü aynı anda, program dosyalarının çoğu da yalnızca bir kez okunur.
- **PS menüsünden kapatılan uygulama:** PS5 Cleanup o zaman düzgün kapanır ve bir sonraki açılışta eski yerden devam etmek yerine baştan başlar.
- **Boyutlar** artık kilitli satırlarda da görünür.
- **Geri bildirimi** artık yedekleme ve geri yüklemeden sonra da gönderebilirsin.
- **Süren kurulumlara** PS5 Cleanup dokunmaz.
- **Yeni tanınan uygulamalar**, örneğin Prospero Horizon, PartyLink ve BuzzCast. Prospero Horizon'da ana profilin Minecraft dünyaları tek tek görünür.
- **Her zaman ücretsiz:** seçeneklerde artık bu sayfanın adresi yazıyor. PS5 Cleanup burada her zaman ücretsizdir. Bir yerde bunun için para ödediysen, gerek yoktu.

**Düzeltildi**
- **Okunamayan bir klasör** şimdiye kadar diğer her şeyi de durduruyordu. Artık yalnızca o klasör kalır, gerisi silinir (#3005).
- **Açık oyun ve kupalar:** oyun hâlâ açıkken kupalar silinebiliyor, kayıt ise kalıyordu. Artık oyun önce kapatılıyor.
- **Ölü simge kalıyordu**, çünkü başka oyunlar aynı paket bilgilerine sahipti (#2910).
- **Gizli oyunlar:** kütüphanede bir oyunu gizlediysen, sildikten sonra ölü bir simge kalıyordu. Artık kayboluyor.
- **Çalışan ShadowMount oyunu:** PS5 Cleanup artık ShadowMount'u durdurmadan önce oyunu kapatır. Oyun yine de bağlı kalırsa, sonuç sayfası gerçek nedeni söyler (#3200).
- **Uygulama kstuff olmadan açılmıyordu** ve kimse nedenini söylemiyordu. Artık PS5 Cleanup bunu önceden bildirir (#3122).
- **“Yeniden tara”** bir an için hâlâ önceki seferin yüzdesini gösteriyordu.
- **Tekil ve çoğul** resim ve videolarda artık tüm dillerde doğru (#2859).
- **Bellek:** art arda birkaç kez taramak her seferinde daha fazla bellek kullanıyordu. Bu artık geçmişte kaldı.

12.00, 13.60, 14.23 ve 14.42 firmware'li PS5 Pro üzerinde test edildi.
