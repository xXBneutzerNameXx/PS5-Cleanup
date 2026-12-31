# PS5 Cleanup 2.0 – Wszystkie zmiany

**Firmware 14.xx**
- **Start na 14.00 do 14.42:** ELF także tam pokazuje własny obraz na telewizorze. Jeśli aplikacja jest zainstalowana, a kstuff i ShadowMount+ działają, otwiera zamiast tego aplikację.
- **Bez kstuff** pojawia się jasna informacja, czego brakuje. W przeglądarce i tak możesz używać PS5 Cleanup.
- **Czekanie po kstuff:** na 14.xx PS5 Cleanup czeka do 55 s, jeśli kstuff został dopiero co załadowany. Inaczej konsola może się zawiesić.
- **ElNino** jest rozpoznawany jako jailbreak i widoczny na pasku stanu.
- **Firmware powyżej 14.42** nie jest jeszcze sprawdzony. PS5 Cleanup tam tylko skanuje i tworzy kopie; usuwanie i przywracanie pojawią się w aktualizacji.
- **Trofea PS4 na 14.40 i 14.42:** usuwanie, kopia i przywracanie działają także tam (sprawdzone na 14.42). Przegląd trofeów Sony nadal się wczytuje.

**Nowy wygląd**
- **Wszędzie tak samo:** telewizor, aplikacja i przeglądarka pokazują te same kafelki. W przeglądarce kolejność zmieniasz teraz jednym kliknięciem.
- **Kafelki:** długie nazwy zajmują do trzech wierszy, żeby od razu rozpoznać każdą grę. Jeśli to nie wystarczy, nazwa przesuwa się na zaznaczonym kafelku.
- **Otwarty kafelek:** to, co należy do siebie, jest jednym wierszem, który otwiera się przez →, a zamyka przez ← – na przykład wszystkie dodatki albo wszystkie pliki instalacyjne gry.
- **Karta informacji:** po lewej widzisz, co zawiera zaznaczony wiersz i co się stanie po usunięciu, a do tego foldery, pochodzenie (ShadowMount, Store, płyta lub fPKG), identyfikator i konto.
- **Pasek stanu:** model, firmware, wszystkie dyski z wolnym miejscem, parowanie napędu i jailbreak są zawsze widoczne.
- **Programy bez własnego kafelka** są pojedynczo w Multimediach, z obrazkiem z samego programu. Programy z pendrive'a są razem w jednym kafelku.
- **Payload Manager:** to, co pobrał, jest w jego kafelku. To, co sam wgrałeś, jest osobnym wierszem, a PS5 Cleanup przed usunięciem pyta jeszcze raz.
- **Kopie bazy aplikacji Sony**, które program taki jak ps5-db-restore odłożył w folderze, są pojedynczo z datą. Dzięki temu nie znikają przez przypadek razem z innym programem.
- **Właściwe nazwy:** zapisy gier PS5, które nie są już zainstalowane, nazywają się teraz jak ich gra. Dotąd czasem był tam tylko identyfikator albo nawet nazwa innej gry.
- **Kilka list trofeów:** jeśli gra ma więcej niż jedną, jak DRIVECLUB i DRIVECLUB BIKES, każda pokazuje własny obrazek.
- **Wersja PS4 i PS5:** jeśli masz obie wersje gry, są podpisane – także przy zdjęciach i filmach.
- **Pliki instalacyjne:** PS5 Cleanup odczytuje z pliku PKG, czy to gra, aktualizacja czy dodatek, i pokazuje go we właściwym miejscu.
- **Resztki należą do swojej gry:** puste foldery gier, notatki synchronizacji z chmurą, ustawienia udostępniania i informacje o grach na dyskach USB leżały dotąd luzem w „Inne”. Teraz znajdziesz je przy danej grze. Jeśli po grze nie ma już nic innego, jej resztki są w „Inne” w jednym wierszu.
- **Postęp skanowania:** procent i pozostały czas wynikają z rzeczywistego czasu, zamiast skakać. Każdy dysk pokazuje teraz własny postęp, a licznik – ile rozmiarów już policzono.

**Kopia i przywracanie**
- **Brakujące foldery:** jeśli na PS5 brakuje folderów na zapisy lub trofea, PS5 Cleanup teraz je tworzy. Dotąd trzeba było najpierw raz uruchomić grę. Twoje własne foldery na dysku SSD M.2 trafiają do kopii, ale tak jak w 1.9 nie są oferowane do przywrócenia. Jeśli ich potrzebujesz, skopiuj je sam z dysku.
- **Wszystko albo nic:** zapis gry, zestaw trofeów lub nagranie wraca w całości albo wszystko zostaje tak, jak było. Nawet jeśli przerwiesz w połowie, nic nie zostaje niedokończone.
- **Widzisz, co wraca:** nagrania, których nie ma już na PS5, pokazują podgląd z kopii. Gry i listy trofeów też biorą stamtąd obrazek.
- **Właściwe konto:** nagrania wracają na konto, do którego należą. Jeśli konta z kopii nie ma na konsoli, nic z tego konta nie wraca, a strona o tym informuje. **Jeśli jednak kiedyś zainstalujesz PS5 od nowa:** zrób przedtem dodatkowo kopię zapasową Sony i przywróć ją jako pierwszą. Bez niej Twoje konto dostaje nowy numer wewnętrzny i PS5 Cleanup 2.0 nie może przywrócić danych tego konta.
- **Nazwa i ID konta w kopii:** przy każdym koncie jest teraz nazwa i ID konta, także w zapisie dla gry zdalnej. Dzięki temu po ponownej konfiguracji nadal wiesz, które należało do którego konta. PS5 Cleanup tylko odczytuje ID konta i nigdy go nie zmienia.
- **Informacja o kopii:** jeśli w kopii jest dokładnie ten stan, przy usuwaniu widać, że możesz go przywrócić.
- **Kopii z 1.9** możesz używać dalej. Dla zdjęć i filmów wszystkie konta z kopii muszą nadal być na PS5. Jeśli w kopii nie ma zapisów ani trofeów, jej zdjęcia i filmy nie wracają – zrób nową kopię w 2.0.

**Prywatność**
- **Dzienniki:** wewnętrznego numeru Twojego konta i identyfikatora Twojej konsoli nie ma już w pliku dziennika. Nazwy i ID konta nigdy tam nie było.
- **Nazwa i ID konta:** są tylko na Twoim ekranie i w Twojej kopii. Kto ma Twój dysk, może je tam odczytać.

**Ulepszone**
- **Szybsze skanowanie:** kilka dysków jest czytanych jednocześnie, a większość plików programów tylko raz.
- **Aplikacja zamknięta przez menu PS:** PS5 Cleanup kończy się wtedy prawidłowo i następnym razem zaczyna od początku, zamiast wracać do starego miejsca.
- **Rozmiary** są teraz także przy zablokowanych wierszach.
- **Opinię** możesz teraz wysłać także po kopii i przywracaniu.
- **Trwających instalacji** PS5 Cleanup nie rusza.
- **Nowe rozpoznawane aplikacje**, na przykład Prospero Horizon, PartyLink i BuzzCast. W Prospero Horizon światy Minecrafta z głównego profilu są pokazane pojedynczo.
- **Zawsze za darmo:** w opcjach jest teraz adres tej strony. Tutaj PS5 Cleanup jest zawsze darmowy. Jeśli gdzieś za niego zapłaciłeś, nie było to potrzebne.

**Naprawione**
- **Jeden nieczytelny folder** zatrzymywał dotąd także całą resztę. Teraz zostaje tylko ten folder, a reszta jest usuwana (#3005).
- **Otwarta gra i trofea:** trofea można było usunąć, gdy gra była jeszcze otwarta, a zapis zostawał. Teraz gra jest najpierw zamykana.
- **Martwy kafelek zostawał**, bo inne tytuły miały te same dane pakietu (#2910).
- **Ukryte gry:** jeśli gra była ukryta w bibliotece, po usunięciu zostawał martwy kafelek. Teraz znika.
- **Działająca gra ShadowMount:** PS5 Cleanup zamyka ją teraz, zanim zatrzyma ShadowMount. Jeśli gra mimo to pozostaje zamontowana, strona wyniku podaje prawdziwy powód (#3200).
- **Aplikacja nie otwierała się bez kstuff** i nic nie mówiło dlaczego. Teraz PS5 Cleanup uprzedza o tym wcześniej (#3122).
- **„Skanuj ponownie”** przez chwilę pokazywało jeszcze procent z poprzedniego razu.
- **Liczba pojedyncza i mnoga** przy zdjęciach i filmach jest teraz poprawna we wszystkich językach (#2859).
- **Pamięć:** kilka skanowań z rzędu zajmowało za każdym razem więcej pamięci. To już przeszłość.

Sprawdzone na PS5 Pro z firmware 12.00, 13.60, 14.23 i 14.42.
