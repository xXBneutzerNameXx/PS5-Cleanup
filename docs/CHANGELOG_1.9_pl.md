# PS5 Cleanup 1.9 – Wszystkie zmiany


**Kopia i przywracanie**
- **Jedna strona, dwie zakładki:** kopia i przywracanie wyglądają jak lista przy sprzątaniu – z obrazami kafelków, blokiem na każdą grę lub aplikację i znacznikami. Touchpad otwiera stronę niemal wszędzie (nie podczas przeglądania i usuwania ani na stronie wyników) i przełącza zakładki; □ zaznacza lub odznacza wszystko w zakładce. Po otwarciu nic nie jest zaznaczone.
- **Co trafia do kopii:** zapisy gier, trofea (PS4 i PS5), zdjęcia i filmy, aplikacje i homebrew z ich danymi – także homebrew, które PS5 pokazuje w grach (jako folder programu), oraz kafelki narzędzi. Same gry, pamięci podręczne, pliki blokad ani samo PS5 Cleanup nie są kopiowane; wejście jailbreaka tylko wtedy, gdy je zaznaczysz.
- **Dokąd:** do folderu `PS5-Cleanup-Sicherung` na dysku USB lub M.2, osobno dla każdej konsoli; jeśli są oba, PS5 Cleanup pyta. Kopia leży w archiwach z częściami poniżej 4 GB – to działa także na FAT32. Rozszerzona pamięć masowa nie jest celem; bez dysku USB i bez M.2 pojawia się wskazówka zamiast pustej strony.
- **Tylko to, co się zmieniło:** to, co już jest w kopii, nie jest kopiowane ponownie. Przycisk pokazuje wcześniej, co się stanie (np. 13 elementów · 2,1 GB), oraz wolne miejsce – albo że go nie wystarczy.
- **Zapisy gier z „Poprzedni stan”:** przy zapisach gier kopia zachowuje też poprzedni stan. Podczas przywracania → przełącza między najnowszym a poprzednim stanem.
- **Postęp:** osobna strona z procentami, GB, prędkością i pozostałym czasem. Anulowanie działa od razu, nawet w środku dużego pliku.
- **Przywracanie:** brakujące jest dodawane, różniące się zastępowane (to, co zaznaczysz); nowsze na PS5 tylko po pytaniu, istniejące trofea nigdy. Nagłówek bloku pokazuje stan kopii i ile części brakuje lub się różni. Po „Sprzątnij wszystko” strona otwiera się od razu na przywracaniu.
- **Wpisane ponownie:** PS5 Cleanup wpisuje przywrócone zapisy gier i nagrania z powrotem do list Sony – znów są widoczne przy grze i w galerii multimediów. Aplikacje są instalowane ponownie instalatorem Sony, kafelki narzędzi rejestrowane od nowa.
- **Z obrazami kafelków:** przy przywracaniu także trofea, zdjęcia i filmy pokazują obraz kafelka swojej gry – przy usuniętych grach przez zapisy lub nagrania tej samej gry w kopii. Jeśli na PS5 brakuje obrazu aplikacji, pochodzi on z kopii.
- **Przywracanie trofeów:** gry PS4 są ponownie wpisywane do podsumowania trofeów konta. Istniejące podsumowanie jest uzupełniane, nigdy zastępowane – tylko puste, które PS5 sama utworzyła po usunięciu, zostaje zastąpione podsumowaniem z kopii. Trofea PS5 wracają tylko razem ze swoją listą. Jeśli coś się nie zgadza, wszystko zostaje jak było.
- **Po przywróceniu** PS5 Cleanup pyta, czy uruchomić PS5 ponownie teraz, czy później.
- **Bezpiecznie, nawet gdy coś pójdzie nie tak:** przerwaną kopię lub przywracanie PS5 Cleanup rozpoznaje następnym razem; w połowie przywrócone pozostaje zaznaczone, a poprzednia kopia zostaje zachowana. Jeśli odłączysz dysk lub PS5 przejdzie w tryb spoczynku, strona mówi, co się stało i co zrobić. Przy małej ilości pamięci PS5 Cleanup zatrzymuje się czysto. Podczas tworzenia kopii i przywracania PS5 Cleanup nie pozwala PS5 przejść w tryb spoczynku – jako ELF i jako aplikacja.
- **Kopia jest chroniona:** „Sprzątnij wszystko” nigdy jej nie usuwa; na liście jest zablokowana. Usunąć ją można tylko przez „Usuń kopię” w Opcjach – na dysku USB i M.2, po twoim potwierdzeniu i tylko wtedy, gdy kopia istnieje.
- **Kopia z nowszej wersji:** jeśli kopię utworzyła nowsza wersja PS5 Cleanup, PS5 Cleanup informuje, że najpierw trzeba zaktualizować, i zostawia kopię bez zmian.
- **W trybie testowym** nic nie jest przywracane. W wysyłanym dzienniku identyfikator konsoli jest zaczerniony.
- **Kopia i przywracanie w przeglądarce:** listę można teraz przewijać kółkiem myszy i paskiem przewijania.

**Trofea**
- **Trofea PS4 – przegląd przestał się wczytywać:** do wersji 1.8 włącznie usunięcie trofeów PS4 mogło uszkodzić przegląd trofeów PS5 (nie można wczytać), a gra PS4 mogła zawiesić się przy starcie – podsumowanie trofeów konta wciąż zawierało grę. 1.9 przy usuwaniu wypisuje pojedynczą grę PS4 z podsumowania trofeów i odejmuje jej trofea, nawet jeśli część zdobyto; jeśli coś się nie zgadza, PS5 Cleanup niczego nie zmienia. Lista gry PS4 z postępem jest usuwana tylko razem z postępem.
- **Wskazówki zależne od gry i stanu trofeów:** czy gra PS4 może odejść sama, czy tylko razem ze wszystkimi trofeami PS4 konta – okno mówi to teraz dla danego konta. Przy listach trofeów podaje, czy gra wciąż jest i czy lista może odejść sama, czy tylko z twoim postępem; lista zainstalowanej gry PS4 zostaje, dopóki gra jest.
- **Trofea PS4 jednego konta idą razem:** jeśli zaznaczysz podsumowanie trofeów, zaznaczany jest też postęp wszystkich gier PS4 tego konta; ostatnia gra PS4 konta odchodzi tylko razem z podsumowaniem trofeów.
- **Trofea PS5:** jeśli lista gry PS5 została usunięta bez jej postępu, PS5 nie mogła już wczytać żadnych trofeów. Teraz lista jest usuwana tylko razem z postępem.
- **Trofea gry na rozszerzonej pamięci masowej** należą teraz do tej gry.
- **Zatrzymanie w środku trofeów PS4 konta:** pozostałe części tego konta są jeszcze usuwane do końca, żeby nic nie zostało w połowie.

**Nowe**
- **Arabski, rosyjski, polski, turecki:** teksty na telewizorze, w aplikacji i w przeglądarce; dziennik pozostaje po angielsku. Czcionka zawiera teraz cyrylicę; litery arabskie są łączone i pisane od prawej do lewej (#1709, #1638, #1961).
- **Foldery zbiorcze dzielone:** foldery takie jak `games`, `saves`, `roms` czy `backups` w folderze danych programu są dzielone na swoje elementy. To, co wyraźnie należy tylko do jednego elementu, na przykład jego kopia w chmurze, trafia razem z nim. To, co mogłoby należeć do więcej niż jednego elementu, oraz foldery zbiorcze z dowiązaniami lub z bardzo wieloma elementami zostają dla bezpieczeństwa przy programie.
- **Przypisanie na podstawie opinii użytkowników:** nazwy, które w przesłanych dziennikach często pojawiały się w „Inne”, należą teraz do swojego programu – rozpoznane po plikach samego programu.
- **Rozpoznawanie po samym folderze:** jeśli program zostawia w swoim folderze rozpoznawalne ślady, PS5 Cleanup przypisuje mu folder – nawet bez pliku programu.
- **„Sprzątnij wszystko”** proponuje dodatkowo już tylko M.2; rozszerzona pamięć masowa i dyski USB zawsze zostają nietknięte.
- **„Sprzątnij wszystko” a gry na rozszerzonej pamięci masowej:** same gry zostają. Ich informacje i obrazy kafelków na wewnętrznym SSD są teraz usuwane razem z resztą – PS5 Cleanup o tym informuje; bez PSN może potem brakować obrazu kafelka.
- **Pamięć podręczna obrazów sklepu i informacje o grach na dyskach USB:** ostrzeżenie przy zaznaczaniu pojedynczo – bez PSN może potem brakować obrazków kafelków (GitHub #9).
- **Nowe ikony obszarów** w przeglądzie.
- **Suma nad listą:** nad każdą listą widać sumę jej zakładki.
- **PS5NAS** (`/data/ps5share`) należy do swojego kafelka; wiersz wymienia sejf haseł.

**Ulepszone**
- **Dziennik do szukania błędów:** dziennik zapisuje teraz także każde pytanie z wybraną odpowiedzią, to, czego nie dało się odczytać podczas sprawdzania (z odpowiedzią PS5), uprawnienia przy starcie oraz przy kopii i przywracaniu każdy wybrany element z jego stanem – dzięki temu problemy można prześledzić bez dopytywania.
- **Dziennik:** firmware nowszy niż 13.60 jest wyraźnie zaznaczony; jeśli nie wszystko dało się odczytać, podany jest pierwszy plik z przyczyną; wymienione są pliki w obszarze systemowym, które nie są fabryczne.
- **Szybsze skanowanie:** z podłączonym dyskiem USB PS5 Cleanup prowadzi listę notatek już przeczytanych plików programów i czyta ponownie tylko zmienione; rozmiary są liczone w kilku wątkach. Przegląd pojawia się, gdy rozmiary są policzone (najwyżej 30 s – reszta liczy się w tle).
- **Gry na rozszerzonej pamięci masowej:** ich informacje kafelka na wewnętrznym SSD są teraz w bloku gry.
- **Zdjęcia i filmy bez aplikacji:** usługa Sony usuwa je tylko wewnątrz aplikacji. Jeśli aplikacja jest zamknięta (sterowanie w przeglądarce albo sam ELF), PS5 Cleanup teraz sam ją otwiera i potem usuwa. Jeśli nie da się jej otworzyć, strona wyników mówi dlaczego i co zrobić.
- **Zapis działającej gry:** zapisu nie da się usunąć, dopóki jego gra jest otwarta (także w tle). Na stronie wyników jest to teraz napisane zamiast prośby o dziennik.
- **Gra wciąż częściowo obecna:** jeśli Sony wciąż usuwa dużą grę w tle, na stronie wyników jest teraz napisane, że to nie błąd i że warto sprawdzić ponownie za kilka minut (#2409).
- **Strona wyniku:** wiersze ze zdjęciami i filmami wyglądają jak na liście (gra i część).
- **Ramka „Nowości w …”:** przychodzi tylko z serwera, więc nigdy nie pokazuje starej wersji.
- **Dziennik po trybie spoczynku:** jeśli dysk USB przy wybudzaniu na chwilę zniknął, plik dziennika jest otwierany ponownie i pisze dalej.
- **Nagłówki we wszystkich językach** są poprawnie pisane wielkimi literami (polski, turecki, rosyjski), a rozmiary poniżej 1 KB są przetłumaczone.
- **„PS5 Cleanup”** nigdy nie jest dzielone na dwie linie.
- **Polski i rosyjski:** słowa po liczbach mają właściwą formę.
- **Przeglądarka:** zbyt długie nazwy przewijają się w zaznaczonym wierszu jak na telewizorze zamiast być ucinane; dolny pasek zmniejsza się zamiast się przesuwać.
- **Więcej danych przypisanych:** ustawienia nexHEN i ikony jego przybornika to jeden blok; foldery danych Ghost Play, Ghost Launcher, WheelPad, SmashStation Ultimate, BarrelRollPS64, Mariachii, Disc Dumper, EarthRitu i innych należą teraz do swojej aplikacji.
- **Więcej przypisanych danych:** Super Odyssey (własna gra i plik kluczy prod.keys – oznaczony na czerwono, po usunięciu przepada na zawsze), Ghost VR (mody i logowanie) oraz PS5 Volume Bridge należą teraz do swojej aplikacji.
- **Jeszcze więcej przypisanych:** Kodi (PS5MC) z dodatkami i biblioteką multimediów – oznaczone na czerwono –, garlic-worker, VIVR i ps5-mvfg, PKG Folderizer, PS5Upload, trophies360 i inne.
- **Gra pozostała tylko w bazie aplikacji Sony:** jeśli gra figurowała już tylko tam, a jej grupa wskazywała niezainstalowaną wersję, wszystko zostawało. 1.9 usuwa taki wpis, gdy żaden użytkownik go już nie ma (#2181).
- **Aplikacje w folderach z numerem wersji w nazwie**, takie jak Home Screen Manager czy PS5 PC Game Launcher, należą teraz do swojego kafelka zamiast do „Inne” (#2514).
- **Bardzo wiele wpisów:** przy ponad 3000 wpisów widokowi aplikacji brakowało pamięci i łączył się ponownie. 1.9 pobiera na to więcej pamięci od systemu (#2592).
- **Błąd startu 0x80020008:** PS5 Cleanup sprawdza, czy interfejs mimo to działa, w przeciwnym razie próbuje jeszcze raz i podaje wyjście; kod jest w dzienniku.

**Naprawione**
- **Zawieszony pendrive:** plik programu na wolnym lub uszkodzonym pendrivie mógł wstrzymywać skanowanie na minuty (#2031, #2162). Teraz po 20 s uznaje się go za nieczytelny.
- **Tryb spoczynku podczas skanowania:** potem wszystko na dysku USB mogło mieć 0 bajtów. Po wybudzeniu PS5 Cleanup czeka teraz do 30 s na dysk i skanuje ponownie; jeśli dysk nie wróci, informuje o tym dziennik.
- **„Nie udało się otworzyć klawiatury”** po naciśnięciu △ w przeglądarce w „Sprzątnij wszystko”, zanim DELETE zostało poprawnie wpisane. Teraz pojawia się tylko prośba o wpisanie słowa.
- **Folder programu z folderem kopii w środku** ostrzegał o kopiach zapasowych przy swojej pozycji ustawień, choć kopie były już osobną pozycją.
- **Przeglądarka i telewizor:** gdy nazwa potrzebuje trzech linii, tekst pod nią zaczyna się niżej, zamiast jej dotykać.
- **Aplikacja z ID zaczynającym się od FAKE78** (np. Playmuth) pojawiała się w bloku Playden. Teraz są tam tylko aplikacje, które naprawdę należą do Playden.
- **Plik ze znakami sterującymi w nazwie:** jeśli w folderze danych aplikacji był taki plik, PS5 Cleanup zatrzymywał się dla bezpieczeństwa. 1.9 usuwa go razem z folderem aplikacji i podaje powód w dzienniku (#2308).
- **Awaria przy starcie:** jeśli kstuff dopiero co został wczytany, przejście do aplikacji mogło spowodować awarię konsoli. W takim przypadku PS5 Cleanup czeka teraz do 20 s.
- **Pozostawała fałszywa licencja:** jeśli gra miała tylko kafelek ShadowMount i plik gry na wewnętrznym SSD, jej fałszywa licencja zostawała po „Sprzątnij wszystko”. Teraz jest usuwana razem z plikiem gry.
- **Resztki po „Sprzątnij wszystko”:** zostawały dane Kraken Mount i pamięć podręczna homebrew. Teraz PS5 Cleanup znajduje jedno i drugie.
- **Pamięć podręczna WWW interfejsu ELF** była w Inne. Teraz należy do PS5 Cleanup i jest usuwana przy odinstalowaniu.
- **Rzadka awaria interfejsu podczas rysowania** (od 1.4) naprawiona.
