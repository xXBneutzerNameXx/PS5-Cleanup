# PS5 Cleanup 2.1 – Tüm değişiklikler

Yalnızca hata düzeltmeleri, yeni işlev yok.

**Düzeltildi**
- **Kütüphanendeki oyunlar:** sahip olduğun bir oyunu zaten kaldırmışsan, bazen hâlâ oyun olarak görünüyor ve kalıntıları silinemiyordu. Artık yalnızca kalıntılar gider. Oyun kütüphanende kalır (#3640, #3643, #4215).
- **Oyunu olmayan simgeler:** PS5 bunları kaldırmayı reddederse PS5 Cleanup artık sahip olduğun PS5 oyunlarının simgelerini de kaldırabilir.
- **Doğru adlar:** silinmiş oyunların kayıtları ve kalıntıları artık kütüphanendeki gibi adlandırılıyor, örneğin „RebelSettings“ diye değil (#3646).
- **Büyük USB sürücüleri:** binlerce ve binlerce dosya içeren klasörler daha hızlı taranıyor (#2982, #2999, #3668). Sürücüde büyük bir yedek olsa bile boyutlar artık dakikalar değil saniyeler içinde hesaplanıyor.
- **PS4 kupaları:** yedekleme, silme ve geri yükleme, PS5'in sayaçları kendi listesiyle uyuşmadığında da artık çalışıyor (#3431, #3590, #3591, #3647, #3794, #3862). PS5'te o oyunun kupaları zaten olsa bile işaretlediklerin geri gelir. Bu, her sırayla, PS5 kupalarıyla karışık olarak ve hepsini sildikten sonra da çalışır. PS4 kupalarının özeti artık listede ayrı bir öğe değil: PS5 Cleanup, silme ve geri yükleme sırasında onu kendisi uyumlu tutar. Zaten bozuksa, taramadan sonra onarıp onarmayacağını sorar. Kupaların kendisi değiştirilmez.
- **Kalıntılar duruyordu,** Sony'nin veritabanında kullanılmayan alan varsa. Artık gidiyorlar (#3674).
- **Büyük yedekler** (binden çok daha fazla resim ve video) bellek dolduğu için yarıda duruyordu. Artık sonuna kadar gidiyor (#3853).
- **Videolar kalıyordu,** PS5 silmeyi kabul ettiği hâlde. Artık PS5 Cleanup böyle videoları ardından kendisi siliyor (#3818, #3820).
- **Simgeler ve uygulamalar kalıyordu:** PS5 bir kez yavaş yanıt verdiğinde (#3735), Sony'nin veritabanı oyunu bir yerde daha andığında (#3224, #3870) ya da uygulama klasörü zaten yoksa (#2323, #2959). Artık gidiyorlar.
- **Kayıtlı verilerinin yanındaki "_tmp_sdmemory" klasörü** silinemiyordu. Artık hiçbir oyun ve başka uygulama açık değilse gidiyor (#4208).
- **ps4mount ile oyunlar:** PS5 Cleanup artık ps4mount kapanana kadar yeterince bekliyor (#3473, #3916). PS5 Cleanup uygulama olarak açıkken ps4mount hiç kapatılamıyordu ve oyunlar kalıyordu. Artık çalışıyor (#3752, #4091).
- **Sony'nin hizmeti meşgul:** başka bir program oyun kaydederken, örneğin Kraken Mount, PS5 yaklaşık 20 saniye yanıt vermiyor. PS5 Cleanup artık vazgeçmek yerine bekliyor (#2743, #3735, #4044).
- **Gizlenen oyunlar:** PS4Mount ve Home Screen Manager yüklü oyunlarını bazen birkaç saniyeliğine gizliyor. PS5 Cleanup artık geri gelmelerini bekliyor ve bu sırada hiçbir şey silmiyor.
- **Kraken Mount:** Onu sildiğinde, yüklü oyunlarınla ilgili küçük not dosyaları da artık siliniyor. Şimdiye kadar kalıyorlardı ve yalnızca oyunla birlikte silinebiliyorlardı.
- **Geride daha az şey kalıyor:** Tek bir dosya silinemezse yalnızca o dosya ve içinde bulunduğu klasörler kalır. Geri kalan her şey silinir. Genişletilmiş depolamada, M.2'de veya USB'de işaretlediğin oyunlar artık başka bir program oyun bağlamışken de siliniyor. “Her şeyi temizle” M.2'ye yine dokunmaz, sen açıkça eklemediğin sürece. Arka plandaki programların kapanmak için daha fazla zamanı var.
- **Playden:** GOG, Epic ve EA oyunları ile içe aktarılan oyunlar artık Steam oyunları gibi silinebiliyor. Playden hemen yanıt vermezse PS5 Cleanup vazgeçmek yerine tekrar soruyor.
- **Çok fazla öğe:** PS5 Cleanup artık çok daha az bellek kullanıyor – bir seferde çok sayıda görüntü ve video silsen ya da “Kalıcı olarak silinsin mi?” sayfası uzun süre açık kalsa bile (#3792, #3795).
- **Resim ve videoları yedekleme:** bir çekimin hangi hesaba ait olduğu belirlenemezse artık yedeklenmemiş sayılır. Önceden „yedeklendi“ yazıyordu ama geri alınamıyordu.
- **Silme sonrası karşılaştırma:** silinen çekimler artık sayılıyor (#3600). Son uygulamayla birlikte boş klasörü de gittiğinde artık yalnızca kısmen mümkün olarak gösterilmiyor.
- **Bir uygulamayı geri aldıktan sonra** verilerinde artık „artık konsolda değil“ yazmıyor.

**Daha anlaşılır**
- **„Her şeyi temizle“** artık doğrudan düğmenin üzerinde oyunlarının da silineceğini söylüyor.
- **Kendi oyunların ve kayıtların:** Bir klasörde yalnızca sende olan kayıtlar veya oyunlar varsa artık „kalıcı olarak gider“ yazıyor, örneğin RPCS3, ProsperoEden veya Playden'in içe aktarma klasöründe. Şimdiye kadar bazen „yeniden kur“ veya „yeniden indir“ yazıyordu. Böyle klasörler yalnızca tek tek işaretlersen veya her şeyi temizlersen silinir ve silmeden önceki son soru onları adıyla gösterir.
- **Bilerek dokunulmadı:** PS5'te bir şey PS5 Cleanup'ın bildiğinden farklıysa ona dokunulmaz. Bu artık açıkça yazıyor ve hata gibi görünmüyor.
- **Oyun hâlâ açık ya da ShadowMount hâlâ etkin:** böyle öğeler listede artık „değişmedi“ olarak görünüyor, „hata“ olarak değil.
- **Az bellek:** PS5 Cleanup bu yüzden yedeklemeyi veya geri almayı durdurursa artık nedenini ve ne yapılabileceğini söylüyor. Silme sırasında bellek yetmezse Sony'nin veritabanı asla yarım değiştirilmiş kalmaz.
- **Çeviriler:** yanıltıcı ifadeler sekiz dilde iyileştirildi.
- **Günlük:** her reddin nedenini belirtiyor. Böylece hataları daha hızlı buluyorum. Ayrıca daha taramadan sonra, ileride neyin sorun çıkarabileceğini gösteriyor. Geri bildirimde “Hayır” dersen artık PS5 Cleanup'ın bulduğu her şeyin listesi de gönderiliyor.
