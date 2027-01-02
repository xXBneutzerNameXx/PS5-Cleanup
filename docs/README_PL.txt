PS5 CLEANUP 2.1 – autor: da_Chris86
===================================

Przywraca PS5 z jailbreakiem do stanu jak po pierwszej konfiguracji – bez
ponownej instalacji i bez resetu. Program nigdy nie dotyka Twojego konta,
licencji, oprogramowania systemowego ani sparowania napędu płyt. Dla
wszystkich modeli PS5 (PS5, Slim, Pro – z napędem płyt lub jako Digital
Edition).

KTÓRY PLIK DO CZEGO? – NAJPIERW PRZECZYTAJ!
-------------------------------------------
  ps5cleanup_v2.1.elf        aplikacja na PS5. Uruchamia się w TRYBIE
                             TESTOWYM (u góry „TRYB TESTOWY”): pokazuje
                             wszystko i niczego nie usuwa. Usuwa dopiero
                             wtedy, gdy wyłączysz tryb testowy w opcjach I
                             wyraźnie potwierdzisz usuwanie.
  PS5Cleanup_App_2.1.zip     OPCJONALNIE, osobne pobieranie: PS5 Cleanup
                             jako aplikacja z własnym kafelkiem w sekcji
                             Multimedia (wymaga ShadowMount+). Aplikacja
                             zawiera ELF: wystarczy nacisnąć kafelek, a
                             sama uruchomi PS5 Cleanup. Zobacz „JAKO
                             APLIKACJA” poniżej. Bez aplikacji wszystko
                             działa jak dotąd.
  Nie masz pewności, inny model albo inny firmware? Zostaw tryb testowy
  włączony i najpierw spokojnie obejrzyj, co jest proponowane.

WAŻNE: NIE UŻYWAJ „ODBUDUJ BAZĘ DANYCH”
---------------------------------------
- „Odbuduj bazę danych” Sony (tryb bezpieczny, punkt „Wyczyść pamięć
  podręczną i odbuduj bazę danych”) usuwa gry zainstalowane samodzielnie z
  plików PKG (PS4 i PS5) – potem trzeba je instalować od nowa. Z PS5
  Cleanup odbudowa nie jest potrzebna.
- NIGDY nie wybieraj „Zresetuj PS5” ani „Zresetuj PS5 (przeinstaluj
  oprogramowanie systemu)”.
- Najlepszy wynik: uruchom ponownie PS5, załaduj jailbreak i uruchom PS5
  Cleanup. PS5 Cleanup sam zamyka działające programy przed usuwaniem.
  Jeśli ShadowMount nie zatrzyma się na czas, wszystko, co dotyczy
  ShadowMount, dla bezpieczeństwa zostaje nietknięte. To nie jest błąd –
  po prostu uruchom ponownie i usuń jeszcze raz.

DWA SPOSOBY
  - Wybierz samodzielnie: zaznaczasz pojedyncze pozycje. Jeśli jedna gra lub
    jedno narzędzie sprawia problemy, usuń tylko jego dane, zapisane dane
    albo trofea. Cała reszta zostaje. Nic nie jest zaznaczone z góry.
  - Sprzątnij wszystko: wszystko na wewnętrznym dysku SSD naraz, jak po
    pierwszej konfiguracji – łącznie z pozostałościami, co do których nie
    ma pewności, do czego należą, i kopiami zapasowymi zrobionymi przez
    narzędzia. Jeśli chcesz coś z tego zachować, użyj „Wybierz
    samodzielnie”. Oprogramowanie systemowe, sparowanie napędu, konto i
    prawdziwe licencje nigdy nie są ruszane, a obszar „Jailbreak” zawsze
    zostaje.
    Dysk M.2 możesz dodać; rozszerzona pamięć masowa i dyski USB
    nigdy nie są uwzględniane.
    Wcześniej widać dokładnie, ile gier i pozycji zostanie usuniętych na
    każdym nośniku i ile miejsca będzie potem wolne. Kafelki, których gra
    zostaje na innym nośniku, są liczone osobno.

PRZETESTOWANO: wersję 2.1 na dwóch PS5 Pro (CFI-7121) z firmware 13.60 i
14.42, wersję 2.0 także z 12.00 i 14.23. Według opinii użytkowników PS5
Cleanup działa od firmware 4.03. Na firmware 14.xx potrzebny jest kstuff,
a dla aplikacji także ShadowMount+. Firmware powyżej 14.42 nie jest
jeszcze sprawdzony: PS5 Cleanup tam tylko skanuje i tworzy kopie -
usuwanie, przywracanie i odinstalowanie pojawią się w aktualizacji.

OPINIA
  Na końcu PS5 Cleanup krótko pyta, czy wszystko zadziałało – to
  opcjonalne, „Bez opinii” działa zawsze. Jeśli PS5 jest
  połączona z internetem, opinia jest wysyłana bezpośrednio. Bez internetu
  pokazuje się kod QR: zeskanuj go telefonem, stuknij „Zadziałało” albo
  „Nie zadziałało” – gotowe, bez konta i bez komputera. Co jest wysyłane,
  widać po prawej stronie tego ekranu pod „ZOSTANIE WYSŁANE” i opisano
  tutaj w SZCZEGÓŁACH w punkcie „Opinia”. Jeśli chcesz opisać coś
  dokładniej, napisz na GitHubie (issues lub dyskusje) – najlepiej z
  modelem, firmware i dziennikiem (zobacz „Dziennik” w SZCZEGÓŁACH).
  Działa to także bez usuwania.


JAK UŻYWAĆ (aplikacja na PS5, bezpośrednio na PS5)
--------------------------------------------------
1. Załaduj jailbreak i uruchom ps5cleanup_v2.1.elf swoim loaderem
   payloadów albo w Payload Managerze. Dysk USB nie jest potrzebny – jeśli
   jest podłączony, dziennik zapisuje się na nim.
   W Payload Managerze PS5 Cleanup działa też jako osobne źródło: Settings
   -> Manage Sources -> Add Source, potem wpisz:
   https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json
2. Przy pierwszym uruchomieniu pojawia się kafelek „PS5 Cleanup”. Ekran
   startowy od razu pokazuje konsolę, sparowanie napędu płyt i jailbreak.
3. ✕ = „Skanuj”. Potem widzisz trzy zakładki z ich rozmiarem: Gry,
   Multimedia i Więcej. Tryb testowy jest włączony, nic nie jest usuwane.
   Jeśli wszystko się zgadza, wyłącz tryb testowy w opcjach.
4. ✕ = „Wybierz samodzielnie”: każda gra i każda aplikacja to kafelek. ✕
   otwiera go i pokazuje wszystko, co do niego należy. Zaznacz tam, co ma
   zniknąć, potem □ = „Dalej do usuwania”. Ekran potwierdzenia pokazuje po
   lewej, co zostanie usunięte, a po prawej, co i tak zostaje. Aby usunąć,
   przytrzymaj ✕ przez 2 sekundy (puszczenie = anulowanie).
   Albo △ = „Sprzątnij wszystko”: dodaj M.2 przyciskiem ✕,
   wpisz DELETE przyciskiem △, potem △ = „Sprzątnij”.
5. Na końcu ekran wyniku pokazuje każdą pozycję. Jeśli usunięto wszystko:
   ✕ = „Uruchom ponownie” (zalecane) albo ○ = „Wyjście”. Jeśli coś
   zostało, przyczyna jest podana tuż pod nią; wtedy ✕ =
   „Spróbuj ponownie” (skanuje jeszcze raz i zaznacza to, co zostało), △ =
   „Zgłoś problem” albo ○ = „Wyjście”. Przed wyjściem lub ponownym
   uruchomieniem pojawia się opcjonalna opinia. Po ponownym uruchomieniu
   włącz jailbreak jak zwykle. Nie odbudowuj bazy danych (patrz wyżej).

PRZYCISKI
  ✕                  otwórz kafelek, zaznacz, potwierdź
  ○                  wstecz; na ekranie startowym przytrzymaj = wyjście
  △                  „Sprzątnij wszystko”; w przeglądzie: wszystko
                     wł./wył.; w otwartym kafelku: wybierz całość
  □                  język (ekran startowy); przy wyborze: „Dalej do
                     usuwania”
  L1 / R1            zmiana zakładki (Gry, Multimedia, Więcej); na ekranie
                     startowym po skanowaniu R1 = „Skanuj ponownie”
  L2 / R2            o stronę dalej
  W prawo / W lewo   w otwartym kafelku: rozwiń i zwiń wiersz
  Touchpad           „Kopia i przywracanie” (Backup),
                     z prawie każdego ekranu (nie podczas
                     skanowania/usuwania i nie na ekranie wyniku)
  Options            opcje; podczas skanowania i usuwania: dziennik
  Pasek przycisków na dole zawsze pokazuje, co działa na danym ekranie.

STEROWANIE PRZEZ PRZEGLĄDARKĘ (na telefonie lub komputerze)
  Wszystko działa też w przeglądarce – myszą, klawiaturą lub palcem. Adres
  jest w prawym dolnym rogu ekranu startowego (zwykle port 9100; jeśli
  jest zajęty, następny wolny do 9109), a w opcjach w punkcie „Sterowanie
  przez przeglądarkę” także jako kod QR. Telefon lub komputer musi być w
  tej samej sieci domowej co PS5. Bez logowania, niczego nie trzeba
  instalować.
  Strona pokazuje to samo co telewizor: te same kroki, ten sam tryb
  testowy. Inaczej wygląda tylko potwierdzenie usuwania: zamiast
  przytrzymywać ✕ przez 2 sekundy, zaznaczasz
  „Sprawdziłem, co zostanie usunięte” i klikasz „Usuń teraz”. Przy
  „Sprzątnij wszystko” wpisz DELETE. To, co zaznaczasz w przeglądarce,
  widać też na telewizorze. Gdy PS5 Cleanup się zamyka, strona też znika.

JAKO APLIKACJA (opcjonalnie, z ShadowMount+)
  1. Skopiuj folder PSCL00001 z PS5Cleanup_App_2.1.zip do /data/homebrew/
     na PS5 (FTP lub menedżer plików).
  2. ShadowMount+ dodaje kafelek „PS5 Cleanup” w sekcji Multimedia.
     ShadowMount+ musi przy tym działać – jeśli kafelki ShadowMount zostały
     usunięte za pomocą PS5 Cleanup, załaduj ShadowMount+ ponownie albo
     uruchom ponownie PS5.
  3. Naciśnij kafelek – gotowe. Aplikacja zawiera PS5 Cleanup (ELF) i sama
     uruchamia go przez loader ELF jailbreaka (port 9021). Nie musisz już
     samodzielnie ładować ELF. Jeśli PS5 Cleanup już działa, aplikacja od
     razu się z nim łączy.
  Nowa wersja: raz załaduj nowszy ELF z głównego folderu pendrive'a albo
  przez Payload Manager – aplikacja sama się zaktualizuje (pliki aplikacji
  i ELF w środku), nic nie trzeba kopiować. Jeśli aplikacja jest w tym
  momencie otwarta, aktualizacja nastąpi po jej zamknięciu. Jeśli ELF
  zostanie wysłany tylko przez sieć do loadera ELF, ELF w aplikacji
  pozostaje stary – aplikacja powie wtedy, co zrobić.
  Jeśli loader ELF nie odpowiada, kafelek pokazuje „PS5 Cleanup nie jest
  uruchomiony”. Wtedy załaduj ps5cleanup_v2.1.elf samodzielnie, jak zwykle –
  aplikacja będzie kontynuować sama. Jeśli po naciśnięciu kafelka konsola
  pokazuje „CE-107750-0”, brakuje uprawnienia do uruchomienia: ustaw w
  programie FTP uprawnienia 777 dla folderu PSCL00001 i całej jego
  zawartości – albo raz załaduj ELF, sam je ustawi.
  W prawym dolnym rogu widać, czy jesteś w aplikacji, czy w ELF. Gdy
  aplikacja jest zainstalowana, ręcznie załadowany ELF działa tylko w tle
  – używasz go przez aplikację. Aby znowu używać tylko ELF: wybierz w
  aplikacji „Odinstaluj PS5 Cleanup”.

ODINSTALOWANIE
  Z aplikacją: opcje, „Odinstaluj PS5 Cleanup”. Z samym ELF: na końcu
  usuwania wybierz „Usuń”. Jedno i drugie usuwa tylko PS5 Cleanup –
  program, kafelek, folder startowy, aplikację z ELF w środku, jego własne
  dane i dzienniki w pamięci wewnętrznej i na M.2. Twoje gry i dane
  zostają bez zmian. Zostają też Twoje kopie zapasowe i dzienniki na dysku
  USB. Jeśli czegoś nie da się usunąć, PS5 Cleanup nadal da się uruchomić
  i zachowuje swoje dzienniki, żeby było widać, co się stało.

AKTUALIZACJE
  Przy starcie PS5 Cleanup sprawdza, czy jest nowa wersja. Jeśli tak, u
  góry pojawia się informacja o nowej wersji, a w opcjach „Pobierz
  aktualizację” (△). Nowa wersja jest pobierana i sprawdzana (rozmiar,
  suma kontrolna, czy to naprawdę PS5 Cleanup) i trafia tam, gdzie teraz
  jest PS5 Cleanup. „Tak, zastąp” (zalecane) usuwa stary plik dopiero
  wtedy, gdy nowy jest w pełni sprawdzony; „Nie, zachowaj obie” umieszcza
  go obok. Jeśli coś pójdzie nie tak, stara wersja zostaje bez zmian. Potem
  „Uruchom nową wersję” od razu uruchamia nową wersję – stara się zamyka.
  Uruchamiany jest tylko właśnie sprawdzony plik.
  Przycisk uruchomienia nowej wersji jest od wersji 1.6; przy aktualizacji z
  1.5 do 1.6 zamknij PS5 Cleanup i samodzielnie uruchom nowy plik. Przy
  aktualizacji z 1.2 program aktualizujący wersji 1.2 może położyć nowy plik
  obok starego, zamiast go zastąpić. Wtedy po prostu samodzielnie usuń stary
  plik ps5cleanup_v1.2.elf. Od wersji 1.3 aktualizacja zastępuje go
  prawidłowo.


KOPIA I PRZYWRACANIE
-----------------------------
  Touchpad („Backup” na pasku przycisków, przycisk „Backup” w
  przeglądarce) otwiera „Kopia i przywracanie” z prawie każdego
  ekranu. Nie podczas skanowania lub usuwania i nie na ekranie wyniku –
  tam pojawia się tylko krótki komunikat. Przy pytaniu przed usuwaniem
  (potwierdzenie, wpisywanie DELETE) touchpad anuluje pytanie; Twój wybór
  zostaje. Strona wygląda jak lista sprzątania: obszary, obrazki kafelków,
  pola wyboru.
  - Kopia zapasowa: zapisy gier, trofea, zdjęcia i filmy, aplikacje
    i homebrew z ich danymi i ustawieniami – na dysk USB albo dysk M.2,
    do folderu PS5-Cleanup-Sicherung, osobno dla każdej konsoli. Gry nie
    są kopiowane, punkt wejścia jailbreaka tylko wtedy, gdy go zaznaczysz.
    Bez dysku USB i bez M.2 nie ma celu – pojawi się tylko komunikat
    (rozszerzona pamięć masowa nie jest celem). Nic nie jest zaznaczone
    z góry, zaznaczasz sam; tego, co już jest w kopii, nie kopiuje się ponownie.
  - Przywracanie (druga karta, Touchpad): zaznacz, co ma wrócić. Czego
    brakuje na PS5, to zostaje dodane. To, co jest tam inne, jest
    zastępowane stanem z kopii; jeśli na PS5 jest nowsze, PS5 Cleanup
    najpierw pyta. Zaznaczone trofea wracają, nawet jeśli PS5 ma już
    trofea tej gry. Jeśli później przywrócisz coś jeszcze, wcześniej
    przywrócone zostaje. Po „Sprzątnij wszystko” strona otwiera się od
    razu na przywracaniu.
  - Tryb testowy: kopia zapasowa działa także w trybie testowym (tylko
    kopiuje, na PS5 wszystko zostaje). Przywracanie działa dopiero po
    wyłączeniu trybu testowego: jeśli naciśniesz △ na karcie przywracania,
    aplikacja powie, że tryb testowy jest włączony i że aby przywrócić,
    trzeba go wyłączyć przyciskiem Options.
  - Jeśli kopia się nie skończyła (anulowanie, tryb spoczynku, restart),
    PS5 Cleanup powie o tym następnym razem – wtedy po prostu wykonaj
    kopię jeszcze raz.
  - Zapisy gier przechowują w kopii dwie wersje. Strzałką w prawo
    przywracasz poprzednią zamiast najnowszej.
  - „Usuń kopię” usuwa całą kopię tej PS5 - na dysku USB i na M.2 -,
    dopiero po potwierdzeniu.


NOWOŚCI W 2.1
-------------
Tylko poprawki, bez nowych funkcji.

Naprawione
- Gry z Twojej biblioteki: jeśli Twoja gra była już odinstalowana, czasem
  nadal widniała jako gra, a jej resztek nie dało się usunąć. Teraz
  znikają tylko resztki. Gra zostaje w Twojej bibliotece.
- Kafelki bez gry: jeśli PS5 odmawia ich usunięcia, PS5 Cleanup potrafi
  teraz usunąć także kafelki Twoich gier PS5.
- Właściwe nazwy: zapisy i resztki usuniętych gier nazywają się teraz tak
  jak w Twojej bibliotece, a nie na przykład „RebelSettings”.
- Duże dyski USB: foldery z wieloma tysiącami plików są sprawdzane
  szybciej. Także przy dużej kopii na dysku rozmiary są teraz liczone w
  sekundy, a nie w minuty.
- Trofea PS4: kopia, usuwanie i przywracanie działają teraz także wtedy,
  gdy liczniki PS5 nie zgadzają się z jej własną listą. To, co zaznaczysz,
  wraca, nawet jeśli PS5 ma już trofea tej gry. Działa to w dowolnej
  kolejności, także razem z trofeami PS5 i po usunięciu wszystkich.
  Przegląd Twoich trofeów PS4 nie jest już osobną pozycją na liście: PS5
  Cleanup sam dba o jego zgodność przy usuwaniu i przywracaniu. Jeśli jest
  już uszkodzony, po skanowaniu pyta, czy ma go naprawić. Same trofea nie
  są zmieniane.
- Resztki zostawały, gdy w bazie danych Sony było nieużywane miejsce.
  Teraz znikają.
- Duże kopie z grubo ponad tysiącem zdjęć i filmów zatrzymywały się w
  połowie, bo brakowało pamięci. Teraz dochodzą do końca.
- Zostawały filmy, choć PS5 przyjęła usunięcie. Teraz PS5 Cleanup sam
  usuwa potem takie filmy.
- Kafelki i aplikacje zostawały, gdy PS5 raz odpowiedziała powoli, gdy
  baza danych Sony wymieniała grę w jeszcze jednym miejscu albo gdy
  folderu aplikacji już nie było. Teraz znikają.
- Folderu „_tmp_sdmemory” obok zapisanych danych nie dało się usunąć.
  Teraz znika, o ile żadna gra ani inna aplikacja nie jest otwarta.
- Gry przez ps4mount: PS5 Cleanup czeka teraz wystarczająco długo, aż
  ps4mount się zamknie. Gdy PS5 Cleanup był otwarty jako aplikacja,
  ps4mount nigdy nie dał się zamknąć i gry zostawały. Teraz to działa.
- Usługa Sony zajęta: gdy inny program rejestruje gry, na przykład Kraken
  Mount, PS5 nie odpowiada przez około 20 sekund. PS5 Cleanup teraz czeka,
  zamiast rezygnować.
- Ukryte gry: PS4Mount i Home Screen Manager czasem na kilka sekund
  ukrywają twoje zainstalowane gry. PS5 Cleanup czeka teraz, aż wrócą, i
  do tego czasu niczego nie usuwa.
- Kraken Mount: gdy go usuwasz, znikają teraz także jego małe pliki z
  notatkami o zainstalowanych grach. Dotąd zostawały i można było je
  usunąć tylko razem z grą.
- Mniej zostaje: jeśli jednego pliku nie da się usunąć, zostaje tylko on i
  foldery, w których się znajduje. Cała reszta zostaje usunięta. Gry
  zaznaczone w pamięci rozszerzonej, na M.2 lub USB są teraz usuwane także
  wtedy, gdy inny program ma zamontowane gry. „Sprzątnij wszystko” nadal
  nie rusza M.2, chyba że wyraźnie ją dodasz. Programy w tle mają więcej
  czasu na zamknięcie.
- Playden: gry z GOG, Epic i EA oraz gry zaimportowane można teraz usuwać
  tak samo jak gry ze Steam. Jeśli Playden nie odpowie od razu, PS5
  Cleanup pyta ponownie, zamiast się poddać.
- Bardzo dużo pozycji: PS5 Cleanup potrzebuje teraz znacznie mniej
  pamięci, także wtedy, gdy strona „Usunąć trwale?” długo pozostaje
  otwarta.
- Kopia zrzutów i filmów: jeśli nie da się ustalić, do którego konta
  należy nagranie, liczy się ono teraz jako niezapisane. Wcześniej było
  napisane „zapisane”, ale nie dało się go przywrócić.
- Porównanie po usunięciu: usunięte nagrania są teraz liczone. Nie jest
  już opisywane jako możliwe tylko częściowo, gdy razem z ostatnią
  aplikacją znika też jej pusty folder.
- Po przywróceniu aplikacji przy jej danych nie ma już napisu „nie ma jej
  już na konsoli”.

Czytelniej
- „Sprzątnij wszystko” mówi teraz już na samym przycisku, że usuwane są
  także Twoje gry.
- Twoje własne gry i zapisy: jeśli w folderze są zapisy lub gry, które
  masz tylko Ty, widnieje tam teraz „nie do odzyskania”, na przykład przy
  RPCS3, ProsperoEden albo w folderze importu Playden. Dotąd czasem było
  tam „skonfiguruj ponownie” lub „pobierz ponownie”. Takie foldery są
  usuwane tylko wtedy, gdy zaznaczysz je pojedynczo albo sprzątniesz
  wszystko, a ostatnie pytanie przed usunięciem je wymienia.
- Celowo nieruszone: jeśli coś na PS5 różni się od tego, co zna PS5
  Cleanup, zostaje nietknięte. Teraz jest to jasno napisane i nie brzmi
  już jak błąd.
- Gra nadal otwarta albo ShadowMount nadal aktywny: takie pozycje widnieją
  teraz na liście jako „bez zmian”, a nie jako „błąd”.
- Mało pamięci: jeśli PS5 Cleanup z tego powodu zatrzyma kopię lub
  przywracanie, mówi teraz dlaczego i co pomaga. Jeśli pamięci zabraknie
  podczas usuwania, baza danych Sony nigdy nie zostaje zmieniona tylko w
  połowie.
- Tłumaczenia: mylące sformułowania poprawiono w ośmiu językach.
- Dziennik: podaje powód każdej odmowy. Dzięki temu szybciej znajduję
  błędy. Już po wyszukiwaniu pokazuje też, co mogłoby później sprawić
  kłopot. Jeśli w opinii odpowiesz „Nie”, wysyłana jest teraz także lista
  wszystkiego, co znalazł PS5 Cleanup.


NOWOŚCI W 2.0
-------------
- Firmware od 14.00 do 14.42: PS5 Cleanup skanuje, usuwa, tworzy kopie i
  przywraca teraz także tam – jako ELF, jako aplikacja i w przeglądarce.
  Potrzebny jest kstuff, a dla aplikacji także ShadowMount+.
- Kafelki zamiast długiej listy: wszystko jest w trzech zakładkach – Gry,
  Multimedia i Więcej. Każdy kafelek pokazuje obrazek, nazwę i rozmiar. Po
  otwarciu widzisz na jednej stronie, co do niego należy: grę z
  aktualizacjami i dodatkami, pliki instalacyjne, dane, zdjęcia i filmy.
  Zapisy i trofea mają własne kafelki w zakładce Więcej.
- Płynnie i ostro w 4K: aplikacja rysuje teraz układem graficznym PS5. W
  tle widać obraz gry, którą masz zaznaczoną.
- Zdjęcia i filmy pojedynczo: każde nagranie możesz obejrzeć na podglądzie
  i wybrać osobno, z podziałem na własne nagrania i nagrania trofeów –
  także nagrania HDR.
- Kopie na pierwszy rzut oka: jeśli PS5 Cleanup jest zainstalowany jako
  aplikacja, jego kafelek pokazuje, z której konsoli i z którego konta
  jest każda kopia, kiedy powstała i ile zajmuje. ✕ prowadzi prosto do
  przywracania.
- Łatwiejsze przywracanie: nie musisz już uruchamiać gry ani zdobywać
  trofeum, żeby zapisy i trofea wróciły. Czego brakuje, PS5 Cleanup tworzy
  sam. Tylko konto musi nadal być na PS5.
- Otwarte gry: jeśli chcesz usunąć lub przywrócić zapisy albo trofea gry,
  która jest jeszcze otwarta, PS5 Cleanup najpierw to mówi i sam ją
  zamyka.

Firmware 14.xx
- Start na 14.00 do 14.42: ELF także tam pokazuje własny obraz na
  telewizorze. Jeśli aplikacja jest zainstalowana, a kstuff i ShadowMount+
  działają, otwiera zamiast tego aplikację.
- Bez kstuff pojawia się jasna informacja, czego brakuje. W przeglądarce i
  tak możesz używać PS5 Cleanup.
- Czekanie po kstuff: na 14.xx PS5 Cleanup czeka do 55 s, jeśli kstuff
  został dopiero co załadowany. Inaczej konsola może się zawiesić.
- ElNino jest rozpoznawany jako jailbreak i widoczny na pasku stanu.
- Firmware powyżej 14.42 nie jest jeszcze sprawdzony. PS5 Cleanup tam
  tylko skanuje i tworzy kopie; usuwanie i przywracanie pojawią się w
  aktualizacji.
- Trofea PS4 na 14.40 i 14.42: usuwanie, kopia i przywracanie działają
  także tam (sprawdzone na 14.42). Przegląd trofeów Sony nadal się
  wczytuje.

Nowy wygląd
- Wszędzie tak samo: telewizor, aplikacja i przeglądarka pokazują te same
  kafelki. W przeglądarce kolejność zmieniasz teraz jednym kliknięciem.
- Kafelki: długie nazwy zajmują do trzech wierszy, żeby od razu rozpoznać
  każdą grę. Jeśli to nie wystarczy, nazwa przesuwa się na zaznaczonym
  kafelku.
- Otwarty kafelek: to, co należy do siebie, jest jednym wierszem, który
  otwiera się przez →, a zamyka przez ← – na przykład wszystkie dodatki
  albo wszystkie pliki instalacyjne gry.
- Karta informacji: po lewej widzisz, co zawiera zaznaczony wiersz i co
  się stanie po usunięciu, a do tego foldery, pochodzenie (ShadowMount,
  Store, płyta lub fPKG), identyfikator i konto.
- Pasek stanu: model, firmware, wszystkie dyski z wolnym miejscem,
  parowanie napędu i jailbreak są zawsze widoczne.
- Programy bez własnego kafelka są pojedynczo w Multimediach, z obrazkiem
  z samego programu. Programy z pendrive'a są razem w jednym kafelku.
- Payload Manager: to, co pobrał, jest w jego kafelku. To, co sam wgrałeś,
  jest osobnym wierszem, a PS5 Cleanup przed usunięciem pyta jeszcze raz.
- Kopie bazy aplikacji Sony, które program taki jak ps5-db-restore odłożył
  w folderze, są pojedynczo z datą. Dzięki temu nie znikają przez
  przypadek razem z innym programem.
- Właściwe nazwy: zapisy gier PS5, które nie są już zainstalowane,
  nazywają się teraz jak ich gra. Dotąd czasem był tam tylko identyfikator
  albo nawet nazwa innej gry.
- Kilka list trofeów: jeśli gra ma więcej niż jedną, jak DRIVECLUB i
  DRIVECLUB BIKES, każda pokazuje własny obrazek.
- Wersja PS4 i PS5: jeśli masz obie wersje gry, są podpisane – także przy
  zdjęciach i filmach.
- Pliki instalacyjne: PS5 Cleanup odczytuje z pliku PKG, czy to gra,
  aktualizacja czy dodatek, i pokazuje go we właściwym miejscu.
- Resztki należą do swojej gry: puste foldery gier, notatki synchronizacji
  z chmurą, ustawienia udostępniania i informacje o grach na dyskach USB
  leżały dotąd luzem w „Inne”. Teraz znajdziesz je przy danej grze. Jeśli
  po grze nie ma już nic innego, jej resztki są w „Inne” w jednym wierszu.
- Postęp skanowania: procent i pozostały czas wynikają z rzeczywistego
  czasu, zamiast skakać. Każdy dysk pokazuje teraz własny postęp, a
  licznik – ile rozmiarów już policzono.

Kopia i przywracanie
- Brakujące foldery: jeśli na PS5 brakuje folderów na zapisy lub trofea,
  PS5 Cleanup teraz je tworzy. Dotąd trzeba było najpierw raz uruchomić
  grę. Twoje własne foldery na dysku SSD M.2 trafiają do kopii, ale tak
  jak w 1.9 nie są oferowane do przywrócenia. Jeśli ich potrzebujesz,
  skopiuj je sam z dysku.
- Wszystko albo nic: zapis gry, zestaw trofeów lub nagranie wraca w
  całości albo wszystko zostaje tak, jak było. Nawet jeśli przerwiesz w
  połowie, nic nie zostaje niedokończone.
- Widzisz, co wraca: nagrania, których nie ma już na PS5, pokazują podgląd
  z kopii. Gry i listy trofeów też biorą stamtąd obrazek.
- Właściwe konto: nagrania wracają na konto, do którego należą. Jeśli
  konta z kopii nie ma na konsoli, nic z tego konta nie wraca, a strona o
  tym informuje. Jeśli jednak kiedyś zainstalujesz PS5 od nowa: zrób
  przedtem dodatkowo kopię zapasową Sony i przywróć ją jako pierwszą. Bez
  niej Twoje konto dostaje nowy numer wewnętrzny i PS5 Cleanup 2.0 nie
  może przywrócić danych tego konta.
- Nazwa i ID konta w kopii: przy każdym koncie jest teraz nazwa i ID
  konta, także w zapisie dla gry zdalnej. Dzięki temu po ponownej
  konfiguracji nadal wiesz, które należało do którego konta. PS5 Cleanup
  tylko odczytuje ID konta i nigdy go nie zmienia.
- Informacja o kopii: jeśli w kopii jest dokładnie ten stan, przy usuwaniu
  widać, że możesz go przywrócić.
- Kopii z 1.9 możesz używać dalej. Dla zdjęć i filmów wszystkie konta z
  kopii muszą nadal być na PS5. Jeśli w kopii nie ma zapisów ani trofeów,
  jej zdjęcia i filmy nie wracają – zrób nową kopię w 2.0.

Prywatność
- Dzienniki: wewnętrznego numeru Twojego konta i identyfikatora Twojej
  konsoli nie ma już w pliku dziennika. Nazwy i ID konta nigdy tam nie
  było.
- Nazwa i ID konta: są tylko na Twoim ekranie i w Twojej kopii. Kto ma
  Twój dysk, może je tam odczytać.

Ulepszone
- Szybsze skanowanie: kilka dysków jest czytanych jednocześnie, a
  większość plików programów tylko raz.
- Aplikacja zamknięta przez menu PS: PS5 Cleanup kończy się wtedy
  prawidłowo i następnym razem zaczyna od początku, zamiast wracać do
  starego miejsca.
- Rozmiary są teraz także przy zablokowanych wierszach.
- Opinię możesz teraz wysłać także po kopii i przywracaniu.
- Trwających instalacji PS5 Cleanup nie rusza.
- Nowe rozpoznawane aplikacje, na przykład Prospero Horizon, PartyLink i
  BuzzCast. W Prospero Horizon światy Minecrafta z głównego profilu są
  pokazane pojedynczo.
- Zawsze za darmo: w opcjach jest teraz adres tej strony. Tutaj PS5
  Cleanup jest zawsze darmowy. Jeśli gdzieś za niego zapłaciłeś, nie było
  to potrzebne.

Naprawione
- Jeden nieczytelny folder zatrzymywał dotąd także całą resztę. Teraz
  zostaje tylko ten folder, a reszta jest usuwana (#3005).
- Otwarta gra i trofea: trofea można było usunąć, gdy gra była jeszcze
  otwarta, a zapis zostawał. Teraz gra jest najpierw zamykana.
- Martwy kafelek zostawał, bo inne tytuły miały te same dane pakietu
  (#2910).
- Ukryte gry: jeśli gra była ukryta w bibliotece, po usunięciu zostawał
  martwy kafelek. Teraz znika.
- Działająca gra ShadowMount: PS5 Cleanup zamyka ją teraz, zanim zatrzyma
  ShadowMount. Jeśli gra mimo to pozostaje zamontowana, strona wyniku
  podaje prawdziwy powód (#3200).
- Aplikacja nie otwierała się bez kstuff i nic nie mówiło dlaczego. Teraz
  PS5 Cleanup uprzedza o tym wcześniej (#3122).
- „Skanuj ponownie” przez chwilę pokazywało jeszcze procent z poprzedniego
  razu.
- Liczba pojedyncza i mnoga przy zdjęciach i filmach jest teraz poprawna
  we wszystkich językach (#2859).
- Pamięć: kilka skanowań z rzędu zajmowało za każdym razem więcej pamięci.
  To już przeszłość.


NOWOŚCI W 1.9
-------------
Nowe
- Kopia i przywracanie: kopia zapisów gier, trofeów, zdjęć i
  filmów, aplikacji i homebrew na dysk USB albo M.2 i przywracanie
  pojedynczo – także po „Sprzątnij wszystko”. Zobacz KOPIA ZAPASOWA I
  PRZYWRACANIE.
- Dokładniejsze przypisanie: wiele plików i folderów, które były w
  „Inne”, należy teraz do swojego programu – rozpoznane po plikach
  samego programu i po opiniach użytkowników.
- „Sprzątnij wszystko” proponuje dodatkowo już tylko M.2; rozszerzona
  pamięć masowa i dyski USB zawsze zostają nietknięte.
- Pamięć podręczna obrazów sklepu i informacje o grach na dyskach USB:
  po zaznaczeniu pojedynczo pojawia się ostrzeżenie, że bez PSN może
  potem brakować obrazków kafelków.
- Arabski, rosyjski, polski, turecki: teksty na telewizorze, w aplikacji i
  w przeglądarce; dziennik pozostaje po angielsku. Czcionka zawiera teraz
  cyrylicę; litery arabskie są łączone i pisane od prawej do lewej.
- Foldery zbiorcze dzielone: foldery takie jak games, saves, roms czy
  backups w folderze danych programu są dzielone na swoje elementy. To, co
  wyraźnie należy tylko do jednego elementu, na przykład jego kopia w
  chmurze, trafia razem z nim. To, co mogłoby należeć do więcej niż
  jednego elementu, oraz foldery zbiorcze z dowiązaniami lub z bardzo
  wieloma elementami zostają dla bezpieczeństwa przy programie.
- Nowe ikony obszarów w przeglądzie.
- PS5NAS (/data/ps5share) należy do swojego kafelka; wiersz wymienia sejf
  haseł.
Ulepszone
- Szybsze skanowanie: z podłączonym dyskiem USB PS5 Cleanup prowadzi
  listę notatek już przeczytanych plików programów i czyta ponownie
  tylko zmienione; rozmiary są liczone w kilku wątkach. Przegląd pojawia
  się, gdy rozmiary są policzone (najwyżej 30 s – reszta liczy się w
  tle).
- Kopia i przywracanie bez celu: bez dysku USB i bez M.2 touchpad
  pokazuje komunikat zamiast pustej strony. Rozszerzona pamięć masowa
  nie jest celem kopii.
- Gry na rozszerzonej pamięci masowej: ich informacje kafelka na
  wewnętrznym SSD są teraz w bloku gry.
- Zdjęcia i filmy bez aplikacji: usługa Sony usuwa je tylko wewnątrz
  aplikacji. Jeśli PS5 Cleanup działa tylko w tle (aplikacja zamknięta,
  obsługa z przeglądarki), pozycja mówi teraz dokładnie to – a na końcu:
  otwórz PS5 Cleanup z jego kafelka i usuń jeszcze raz.
- Zapis działającej gry: zapisu nie da się usunąć, dopóki jego gra jest
  otwarta (także w tle). Na końcu jest to teraz napisane zamiast prośby o
  dziennik.
- Strona wyniku: wiersze ze zdjęciami i filmami wyglądają jak na liście
  (gra i część).
- Ramka „Nowości w …”: przychodzi tylko z serwera, więc nigdy nie pokazuje
  starej wersji.
- Dziennik po trybie spoczynku: jeśli dysk USB przy wybudzaniu na chwilę
  zniknął, plik dziennika jest otwierany ponownie i pisze dalej.
- Nagłówki we wszystkich językach są poprawnie pisane wielkimi literami
  (polski, turecki, rosyjski), a rozmiary poniżej 1 KB są przetłumaczone.
- „PS5 Cleanup” nigdy nie jest dzielone na dwie linie.
Naprawione
- Zawieszony pendrive: plik programu na wolnym lub uszkodzonym pendrivie
  mógł wstrzymywać skanowanie na minuty (#2031, #2162). Teraz po 20 s
  uznaje się go za nieczytelny.
- Tryb spoczynku podczas skanowania: potem wszystko na dysku USB mogło
  mieć 0 bajtów. Po wybudzeniu PS5 Cleanup czeka teraz do 30 s na dysk i
  skanuje ponownie; jeśli dysk nie wróci, informuje o tym dziennik.
- Kopia zapasowa: jeśli listy Sony dla pozycji nie dało się odczytać,
  pozycja i tak liczyła się jako skopiowana. Teraz jest zgłaszana jako
  nieskopiowana.
- „Nie udało się otworzyć klawiatury” po naciśnięciu △ w przeglądarce w
  „Sprzątnij wszystko”, zanim DELETE zostało poprawnie wpisane. Teraz
  pojawia się tylko prośba o wpisanie słowa.
- Folder programu z folderem kopii w środku ostrzegał o kopiach zapasowych
  przy swojej pozycji ustawień, choć kopie były już osobną pozycją.
- Przeglądarka i telewizor: gdy nazwa potrzebuje trzech linii, tekst pod
  nią zaczyna się niżej, zamiast jej dotykać.

Zmiany starszych wersji (1.8 i wcześniejszych), w tym znane ograniczenia i
powrót do starszego ELF, są opisane w angielskim przewodniku README_EN.txt
i na stronie wydań na GitHubie.


PROGRAM NIGDY NIE DOTYKA
------------------------
- oprogramowania systemowego i sparowania napędu płyt
- konta użytkownika, aktywacji i prawdziwych licencji
- aplikacji systemowych Sony i ustawień systemu
Aplikacja na PS5 zmienia bazy danych Sony tylko punktowo: wpisy usuniętych
zapisanych danych, uszkodzone informacje o dodatkach gry, którą usuwasz,
kafelki, które narzędzie wpisało bezpośrednio do listy aplikacji Sony i
które wybierasz do usunięcia, oraz wpisy gier, których pliki zostały
usunięte poza Sony. Każda taka zmiana jest najpierw sprawdzana i
wykonywana w całości albo wcale.


CO MOŻE ZNIKNĄĆ (ty wybierasz)
------------------------------
Wszystko jest w trzech zakładkach, każdy kafelek ma obrazek, nazwę i
rozmiar.
[1] Gry - na wewnętrznym SSD, M.2 i rozszerzonej pamięci masowej (dysk
    USB), lokalizacja jest podana. W kafelku: grę, aktualizacje i każde
    DLC można wybrać osobno (gra zabiera ze sobą aktualizacje i DLC),
    pliki instalacyjne (.pkg), dane, zdjęcia i filmy.
[2] Multimedia - zwykłe aplikacje i narzędzia homebrew z danymi i plikiem
    ELF. Programy bez własnego kafelka są poniżej pojedynczo, a programy z
    dysku USB razem w jednym kafelku.
[3] Więcej - po jednym kafelku na zapisy gier, trofea, zdjęcia i filmy bez
    gry, Inne (raporty błędów, pliki tymczasowe, nieznane foldery i
    wszystko, co do czego nie ma pewności, do kogo należy) oraz Jailbreak
    (tylko to, czego Twój jailbreak potrzebuje do startu; można wybrać
    tylko pojedynczo, nigdy nie wchodzi w „Sprzątnij wszystko”).
Resztki usuniętych gier są przy danej grze, pod „Nie ma już na konsoli”.
Puste obszary nie są pokazywane. Pozycje poza wewnętrznym SSD (M.2,
rozszerzona pamięć masowa, dysk USB): jeśli są wybrane, jest osobne
potwierdzenie. Pliki na dysku USB można wybrać tylko pojedynczo. Przy
„Sprzątnij wszystko” M.2 dodajesz samodzielnie – inaczej zostaje nietknięty.
Rozszerzona pamięć masowa zawsze zostaje nietknięta: gry na niej zostają,
ale ich informacje kafelka, obrazy kafelków, zapisy gier i trofea na
wewnętrznym SSD są usuwane (bez PSN potem może brakować obrazu kafelka).


WAŻNE
-----
- ŻADNEGO odbudowywania bazy danych (patrz wyżej). To, co PS5 Cleanup
  musiał zostawić bez zmian, jest pokazane na końcu na ekranie wyniku
  razem z przyczyną.
- Konsola nagle sama się wyłącza? Niektóre zmodyfikowane pakiety PS4,
  najczęściej aktualizacje z później wbudowanymi DLC, zawierają uszkodzone
  wpisy dodatków. Gdy PS5 odczytuje je w tle, zawiesza się i wyłącza –
  nawet jeśli gra nie jest uruchomiona. PS5 Cleanup wykrywa takie gry
  podczas skanowania i pokazuje „OSTRZEŻENIE: uszkodzone wpisy
  dodatków”. Rozwiązanie: usuń tę grę za pomocą PS5 Cleanup (najpierw
  wpisy są naprawiane) i zainstaluj ją ponownie z niezmodyfikowaną
  aktualizacją.
- Usunięte dane znikają na zawsze – także zapisane dane bez wcześniejszej
  kopii zapasowej.
- Przy starcie PS5 Cleanup zamyka otwartą grę – najpierw zapisz stan gry.
- Nic nie jest usuwane, dopóki nie potwierdzisz (przytrzymaj ✕ przez 2
  sekundy albo wpisz DELETE) – i nigdy w trybie testowym. W każdym pytaniu
  z góry wybrana jest bezpieczna opcja. Jeśli rozmiar nie jest jeszcze
  policzony, program najpierw go liczy – w tym czasie NIC nie jest
  usuwane. „Wróć do wyboru” = nic się nie dzieje.
- Po „Sprzątnij wszystko” trzeba ponownie skonfigurować narzędzia
  jailbreaka. Same punkty wejścia jailbreaka nigdy do tego nie należą –
  znikają tylko wtedy, gdy zaznaczysz je pojedynczo.
- Jeśli program zgłosi błąd podczas skanowania, nic nie jest usuwane – po
  prostu skanuj ponownie. Lepiej anulować, niż usuwać z niepełną listą.
- Jeśli M.2 jest zamontowany, a program zgłasza „nie znaleziono M.2
  SSD”: nie usuwaj, tylko uruchom ponownie PS5.
- Używasz na własne ryzyko. Błędy są możliwe. Najpierw zrób kopię
  zapasową zapisanych danych, zdjęć, filmów i wszystkiego, co jest dla
  Ciebie ważne.
- Jeśli są problemy: w opcjach „Zapisz dziennik” zapisuje dziennik na
  dysku USB (□ go pokazuje). Proszę, wyślij mi go (zobacz „OPINIA” i
  „Dziennik” w SZCZEGÓŁACH).


SZCZEGÓŁY (tylko jeśli chcesz wiedzieć dokładnie)
-------------------------------------------------

Sparowanie napędu płyt
  W Slim i Pro odłączany napęd płyt jest sparowany z konsolą. Program
  odczytuje i pokazuje stan sparowania. Nigdy nie dotyka oprogramowania
  systemowego ani ustawień systemu. Oryginalna PS5 ma wbudowany napęd bez
  parowania, wersje Digital Edition nie mają napędu.
  Wyświetlanie rozróżnia: „Napęd płyt sparowany (online)”, „Napęd płyt
  sparowany (fabrycznie)”, „Napęd płyt sparowany”, „Brak sparowanego napędu
  płyt”, „Parowanie niedokończone” i „Rozparowanie niedokończone”
  (rozpoczęte, ale nie zakończone) oraz „Parowanie nieczytelne” (brak
  poprawnej odpowiedzi). PS5 nie potrafi rozpoznać, czy napęd był kiedyś
  sparowany z inną konsolą.

Zamykanie programów
  Przy starcie PS5 Cleanup zamyka grę, która jest właśnie otwarta –
  najpierw zapisz stan gry.
  Przed usuwaniem PS5 Cleanup zamyka załadowane programy działające w tle
  – inaczej od razu odtworzyłyby usunięte rzeczy. Jailbreak (loader,
  kstuff, etaHEN, onionHEN, Byepervisor), nanoDNS, Payload Manager i
  serwery FTP działają dalej – chyba że to właśnie one są wybrane do
  usunięcia. ShadowMount, ps4mount i Playden są zatrzymywane na swój
  sposób. Sam PS5 Cleanup zawsze działa dalej. Potem załaduj ponownie to,
  czego potrzebujesz, albo uruchom ponownie PS5 (zalecane).

Gry ShadowMount
  W menu jest tylko kafelek; sama gra jest na M.2, wewnętrznym SSD albo na
  dysku USB. Gdy gra jest usuwana, kafelek zawsze znika razem z nią. Gdy
  usuwany jest tylko kafelek, wraca on, gdy tylko ShadowMount zostanie
  znowu załadowany. Jeśli plik gry jest za dowiązaniem, proponowany jest
  tylko kafelek – nigdy inny plik. Gdy Game Compressor pracuje, dana gra
  jest zablokowana.

Dysk SSD M.2
  Foldery na M.2 są rozwijane: każda gra i każdy plik w nich to osobna
  pozycja. Same foldery zostają. Pusty folder jest usuwany tylko wtedy, gdy
  w chwili usuwania nadal jest pusty.

Rozmiary
  Zaraz po skanowaniu program w tle liczy rozmiar każdej pozycji i go
  pokazuje. „min.” oznacza: nie policzono w całości (bardzo duże lub
  nieczytelne).

Trofea
  Każda gra jest pokazana jako jeden blok. U góry lista trofeów: opis
  trofeów, które gra przynosi (nazwy, teksty, obrazy). Pod nią postęp
  trofeów: które trofea konto już zdobyło – przy kilku kontach po jednym
  na konto. Jedno i drugie jest zapisane w różnych miejscach i można je
  zaznaczyć osobno. Usuwanie postępu: trofea zsynchronizowane z PSN
  wracają przy następnym uruchomieniu gry, niezsynchronizowane znikają.
  „Sprzątnij wszystko” nie usuwa list trofeów gier, które zostają.

Przypisanie (które dane należą do którego kafelka?)
  Pod kafelek trafia tylko to, co jest jasno udowodnione: foldery z jego
  ID, foldery z jego nazwą (bez względu na wielkość liter, spacje i
  myślniki, „+” liczy się jak „plus”), foldery, których nazwa dokładnie
  pasuje do inicjałów lub wewnętrznej nazwy gry (co najmniej 4 znaki i
  pasuje tylko jedna gra), plik obok swojego folderu, którego nazwa
  zaczyna się od nazwy folderu – oraz to, co wymienia sam jego program. W
  tym celu PS5 Cleanup czyta pliki programów kafelków (foldery aplikacji,
  foldery homebrew, payloady); nic nie jest zmieniane. Jeśli dwa kafelki
  pasują równie dobrze albo programu nie udało się przeczytać w całości,
  nic nie jest zgadywane: pozycja zostaje w obszarze „Inne”. Wszystko, co
  jest tylko przypuszczeniem, stoi w bloku aplikacji z własnym polem
  wyboru – zaznaczenie bloku go pomija, „Sprzątnij wszystko” go zabiera.
  Pozostałości programu, który nie jest już zainstalowany, zostają w
  obszarze „Aplikacje” przy tym programie, jeśli jasno do niego należą.
  Pliki ELF nigdy nie są przypisywane przez program innej aplikacji –
  program często wymienia inne narzędzia, z których tylko korzysta.

Foldery zbiorcze
  Jeśli program trzyma gry, zapisane dane, ROM-y lub kopie zapasowe w
  folderach zbiorczych swojego folderu danych w /data, takich jak games,
  saves, roms lub backups, każdy element w nich to osobna pozycja. To, co
  wyraźnie należy tylko do jednego elementu, na przykład jego kopia w
  chmurze, trafia razem z nim. To, co mogłoby należeć do więcej niż
  jednego elementu, zostaje przy programie, tak jak cała reszta folderu
  danych. Folder zbiorczy z dowiązaniami w środku albo z bardzo wieloma
  elementami zostaje w całości przy programie. Foldery jailbreaka,
  ShadowMount i Playden nie są dzielone. Ustawienia programu pozostają
  osobną pozycją.

Playden
  Gry ze Steam, GOG, Epic i EA oraz gry zaimportowane są rozpoznawane i
  usuwane razem z wpisem na liście gier Playden; ich zapisane dane są
  pokazane z obrazkiem i nazwą w obszarze „Zapisane dane”. Własne dane
  Playden są oznaczone na czerwono, bo bez nich Playden się już nie
  uruchomi. Jeśli Playden właśnie instaluje grę, gra zostaje bez zmian –
  pozwól Playden skończyć, potem usuń ponownie.

Ochrona jailbreaka
  Punkty wejścia, z których startuje Twój jailbreak, są rozpoznawane i
  nigdy nie są zaznaczane automatycznie – ani przy wyborze całego obszaru,
  ani przy „Sprzątnij wszystko”. Zaznaczenie lub usunięcie ich pokazuje
  ostrzeżenie. Rozpoznawane są: YouTube (Y2JB), Netflix ('N Hack),
  jailbreak Lua (znane gry Lua i ich zapisy), jailbreak przez zapis PS2
  (Okage, Star Wars Racer Revenge, Jak X), jailbreak Ren'Py (yarpe), PS5
  LiteJB, WebKit Autoloader (kafelek i pamięć offline przeglądarki, także
  PSH5/Goldengames) oraz pamięć przeglądarki. Chronione jest tylko to,
  czego jailbreak potrzebuje do startu. Narzędzia jailbreaka (etaHEN,
  Payload Manager, ustawienia autoloadera, pakiety aktualizacji, pliki
  ELF) można wybierać jak zwykle.

Tryb testowy
  Przy starcie tryb testowy jest włączony, a u góry widać „TRYB TESTOWY”.
  Aplikacja pokazuje wszystko jak przy prawdziwym usuwaniu, ale przyciski
  usuwania są zablokowane – jeśli je naciśniesz, aplikacja powie, że tryb
  testowy jest włączony. Przywracanie kopii też jest zablokowane: △ na
  karcie przywracania pokazuje tylko komunikat, by wyłączyć tryb testowy
  przyciskiem Options. Kopia zapasowa natomiast działa także w trybie
  testowym (tylko kopiuje, na PS5 wszystko zostaje). Aby wyłączyć tryb
  testowy: opcje, „Tryb testowy”. Aplikacja tego nie zapamiętuje.

Zatrzymanie usuwania
  Podczas usuwania przytrzymanie ○ przez sekundę zatrzymuje usuwanie po
  bieżącej pozycji. Pozycja nigdy nie jest przerywana w połowie. Wszystkie
  pozostałe zostają bez zmian i tak są pokazane na ekranie wyniku. PS5
  Cleanup nie usuwa wtedy samego siebie, aby można było kontynuować później.

Wynik
  Ekran wyniku pokazuje każdą pozycję: usunięta, częściowo, bez zmian albo
  błąd. Jeśli coś zostało, przyczyna i co zrobić są podane tuż pod nią.
  „Spróbuj ponownie” skanuje jeszcze raz i zaznacza dokładnie to, co
  zostało.

Dziennik
  Opcje, „Zapisz dziennik” pokazuje dziennik (□) i zapisuje go na dysku
  USB – w każdej chwili, także bez usuwania i w trybie testowym. PS5
  Cleanup zapisuje go też sam jako plik
  (ps5cleanup_log_<data>_<godzina>.txt) – z dyskiem USB od razu przy
  starcie, inaczej najpóźniej przed usuwaniem. Jeśli nie da się go nigdzie
  zapisać, PS5 Cleanup nie usuwa. Zapisywany jest na dysku USB; jeśli go
  nie ma albo jest pełny lub niezapisywalny – w pamięci wewnętrznej w
  folderze /data/PS5-Cleanup-Logs; jeśli i ona jest pełna – na M.2 w
  folderze PS5-Cleanup-Logs. Każde uruchomienie dostaje własny plik. Do
  wersji 1.3 foldery nazywały się PS5-Cleanup-Protokolle – stare dzienniki
  są traktowane tak samo. Same foldery nigdy nie są proponowane do
  usunięcia; starsze dzienniki w nich są wymienione pojedynczo przy PS5
  Cleanup i znikają tylko wtedy, gdy je zaznaczysz – nigdy bieżący. Gdy
  PS5 Cleanup usuwa się całkowicie (odinstalowanie albo „Usuń” na końcu),
  jego dzienniki w pamięci wewnętrznej i na M.2 znikają razem z nim – te
  na dysku USB zawsze zostają. Jeśli usunięcie nie uda się w pełni,
  wszystkie dzienniki zostają. „Sprzątnij wszystko” również usuwa stare
  dzienniki w pamięci wewnętrznej i na M.2 – nigdy bieżący i nigdy te z
  dysku USB. Pobierzesz je przez FTP albo menedżerem plików.

Prywatność – co PS5 Cleanup przechowuje i wysyła
  Na konsoli PS5 Cleanup nie przechowuje niczego poza własnym kafelkiem
  (i aplikacją, jeśli ją skopiujesz), swoimi dziennikami (dysk USB,
  inaczej na PS5), listą notatek na dysku USB (ps5cleanup_merkliste.txt:
  ścieżka, rozmiar, data i suma kontrolna każdego pliku programu, nazwy
  folderów, które program wymienia, wersja Kstuff-NG i znacznik wersji
  programu – żeby następne skanowanie było szybsze) i Twoją kopią
  zapasową, jeśli ją zrobisz (są w niej też nazwy i ID Twoich kont).
  Żadnych ustawień. Odinstalowanie w aplikacji (z samym ELF: „Usuń” na
  końcu usuwania) usuwa to z konsoli; dzienniki, lista notatek i kopia
  na dysku USB zostają, podobnie jak kopia na M.2. Lista notatek jest
  widoczna na liście przy PS5 Cleanup i można ją tam usunąć; przy
  następnym skanowaniu powstaje od nowa.
  - Informacja o aktualizacji: przy starcie PS5 Cleanup raz pyta GitHub
    (api.github.com) o najnowszą wersję. Wysyłane jest tylko to zapytanie
    – jak przy otwarciu dowolnej strony, GitHub widzi adres IP. Bez
    internetu nic się nie dzieje.
  - Pobierz aktualizację: tylko jeśli wybierzesz to w opcjach. Wtedy PS5
    Cleanup pobiera nową wersję z GitHuba i sprawdza ją przed zapisaniem
    (zobacz AKTUALIZACJE). Nie jest uruchamiana automatycznie.
  - Sterowanie przez przeglądarkę: strona pochodzi z samej PS5 i odpowiada
    tylko urządzeniom w sieci domowej. Nic nie trafia do internetu. W
    przeglądarce nic nie zostaje poza obrazkami kafelków w jej pamięci
    podręcznej (najwyżej 10 minut).
  - Strona startowa i lista nazw: przy starcie i przy zmianie języka PS5
    Cleanup pobiera z serwera opinii (feedback.ps5cleanup.workers.dev)
    wskazówki strony startowej i aktualną listę nazw homebrew. Wysyłane
    są tylko zapytanie, dane wersji i kod języka – jak przy otwarciu
    dowolnej strony, serwer widzi adres IP. Bez internetu nic się nie
    dzieje.
  - Opinia: zobacz niżej. Żadna opinia nie wychodzi bez Twojego „Wyślij”.

Opinia (opcjonalna)
  Ekran pojawia się na końcu przed ponownym uruchomieniem lub wyjściem, a
  także w każdej chwili w opcjach, „Wyślij opinię”. „Bez opinii” działa
  zawsze. Gdy ekran się otwiera, PS5 krótko sprawdza, czy serwer
  opinii jest osiągalny (wysyłane jest tylko zapytanie). Prawa strona
  ekranu pokazuje najważniejsze części tego, co zostałoby wysłane. Łącznie
  jest to:
  - wersja PS5 Cleanup, wersja zwykła lub testowa, znacznik kompilacji
  - czy użyto aplikacji, ELF czy przeglądarki; język systemu PS5 (tylko
    kod języka, bez kraju)
  - numer modelu, firmware, stan sparowania napędu płyt
  - skonfigurowane punkty wejścia jailbreaka, podłączone nośniki (M.2,
    rozszerzona pamięć masowa, dysk USB), ShadowMount
  - liczby: pozycje w obszarach, wybrane, usunięte, błędy, użycie pamięci,
    zwolnione miejsce, czas trwania; czy „Wybierz samodzielnie”, czy
    „Sprzątnij wszystko”
  - foldery, których nie dało się odczytać – tylko obszar, przyczyna i
    liczba, bez ścieżek
  - liczniki z listy tytułów Sony
  - przy błędach do 16 krótkich kodów: krok, rodzaj pozycji, miejsce i kod
    błędu, a także krótki kod programu
  - Twoja odpowiedź („wszystko dobrze” albo „coś nie zadziałało”); przy
    „nie zadziałało” opcjonalnie jedno stuknięcie, co dokładnie („Czegoś
    brakuje”, „Źle przypisane”, „Usuwanie nie powiodło się”, „Zawieszenie
    / awaria”), oraz, jeśli chcesz, krótka notatka (do 200 znaków)
  - z internetem: nazwy załadowanych, działających programów – tylko
    nazwy, bez ścieżek
  - z internetem także oczyszczony dziennik. Zawiera nazwy gier i
    aplikacji oraz ścieżki folderów Twojej konsoli; adresy IP, e-mail i
    MAC, numery seryjne, ID użytkownika i ID konsoli w nazwie folderu kopii
    są wcześniej usuwane.
  Nigdy nie są wysyłane: konta, hasła, adresy IP i MAC, numer seryjny.
  Z internetem PS5 wysyła dopiero wtedy, gdy wybierzesz „Wyślij”. Bez
  internetu pokazuje kod QR – zawiera tylko dane i liczby, bez dziennika
  (ten zostaje na dysku USB). Nic nie jest zapisywane, dopóki nie
  stukniesz „Wyślij” na telefonie. Dane osobowe, które ktoś wpisze w pole
  tekstowe (adresy IP, e-mail i MAC, numery seryjne, długie liczby), PS5
  usuwa już przed wysłaniem – „Twoja notatka” pokazuje dokładnie, co jest
  wysyłane. Jak przy każdej wizycie na stronie, serwer krótko widzi adres
  IP – nie jest on zapisywany. Strona działa na Cloudflare:
  https://feedback.ps5cleanup.workers.dev (informacja o prywatności tam
  pod /datenschutz).
  Na życzenie Twoja opinia zostanie usunięta: otwórz issue na GitHubie
  (https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues) i podaj jej
  numer, pokazany po wysłaniu (albo mniej więcej czas i model).

Folder systemowy
  Kafelki homebrew tworzą pusty folder w chronionym przed zapisem obszarze
  systemowym (/system_ex). Aby PS5 Cleanup mógł go usunąć razem z
  kafelkiem, udostępnia ten obszar do zapisu – tym samym poleceniem co
  ShadowMount – i zostawia go tak do następnego ponownego uruchomienia,
  tak jak ShadowMount. Ponowne uruchomienie przywraca ochronę przed
  zapisem. Usuwane są tam tylko puste foldery wybranych kafelków i foldery
  startowe, o których Sony najpierw potwierdzi, że naprawdę zostały jako
  pozostałość – nigdy pliki Sony.

Język
  Język zależy od języka systemu PS5 (niemiecki, hiszpański, portugalski,
  francuski, włoski, arabski, rosyjski, polski lub turecki, w przeciwnym
  razie angielski). □ na ekranie startowym go przełącza (Deutsch ->
  English -> Español -> Português -> Français -> Italiano -> العربية ->
  Русский -> Polski -> Türkçe), także po skanowaniu (wtedy skanuje od
  nowa). We wszystkich językach poza niemieckim i angielskim dziennik jest
  po angielsku.

Pliki
  ps5cleanup_v2.1.elf          aplikacja na PS5 (uruchamia się w trybie
                               testowym)
  README_PL.txt                ten przewodnik (polski)
  README_EN.txt                ten przewodnik (angielski, z historią
                               wszystkich wersji)
  LIESMICH.txt                 ten przewodnik (niemiecki)
  LEEME.txt                    ten przewodnik (hiszpański)
  LEIAME.txt                   ten przewodnik (portugalski)
  LISEZMOI.txt                 ten przewodnik (francuski)
  LEGGIMI.txt                  ten przewodnik (włoski)
  README_AR.txt                ten przewodnik (arabski)
  README_RU.txt                ten przewodnik (rosyjski)
  README_TR.txt                ten przewodnik (turecki)
  LICENSE                      licencja aplikacji na PS5 (GPL-3.0)
  HINWEISE_LIZENZEN.txt        składniki innych autorów i licencja MIT
                               dawnej wersji dla Windows (po niemiecku i
                               angielsku)
  LIZENZ_ZUSATZ.txt            dodatkowe warunki dotyczące nazwy i pochodzenia
                               (od 2.0)
  SHA256.txt                   sumy kontrolne plików
  Osobne pobieranie (opcjonalne):
  PS5Cleanup_App_2.1.zip       aplikacja z własnym kafelkiem, sama
                               uruchamia PS5 Cleanup (zobacz JAKO
                               APLIKACJA)
  Kod źródłowy jest na GitHubie:
  https://github.com/xXBneutzerNameXx/PS5-Cleanup


INFORMACJE PRAWNE
-----------------
PS5 Cleanup to nieoficjalny, niezależny projekt społeczności autorstwa
da_Chris86. Nie jest powiązany z Sony Interactive Entertainment ani przez
nią popierany czy sponsorowany. PlayStation i PS5 są znakami towarowymi
Sony Interactive Entertainment Inc.

Licencja: aplikacja na PS5 jest objęta licencją GNU General Public License
v3.0 lub nowszą (GPL-3.0) – Copyright (c) 2026 da_Chris86. Kod dawnej
wersji dla Windows jest objęty licencją MIT. Szczegóły i składniki innych
autorów w HINWEISE_LIZENZEN.txt.

PS5 Cleanup jest darmowy. Zawsze dostaniesz go za darmo na
https://github.com/xXBneutzerNameXx/PS5-Cleanup - jeśli gdzieś za niego
zapłaciłeś, nie było to potrzebne. Wersji zmienionych lub zbudowanych
samodzielnie nie wolno podawać za wersje da_Chris86 (LIZENZ_ZUSATZ.txt).

Opracowane przez da_Chris86 z Claude (Anthropic). Niezależny przegląd
kodu: Claude Code. Pomysł, wymagania i testy na prawdziwej konsoli:
da_Chris86.

Błąd w tłumaczeniu? Zgłoś go na GitHubie.

