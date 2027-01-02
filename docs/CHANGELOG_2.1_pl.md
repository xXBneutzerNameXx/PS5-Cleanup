# PS5 Cleanup 2.1 – Wszystkie zmiany

Tylko poprawki, bez nowych funkcji.

**Naprawione**
- **Gry z Twojej biblioteki:** jeśli Twoja gra była już odinstalowana, czasem nadal widniała jako gra, a jej resztek nie dało się usunąć. Teraz znikają tylko resztki. Gra zostaje w Twojej bibliotece (#3640, #3643, #4215).
- **Kafelki bez gry:** jeśli PS5 odmawia ich usunięcia, PS5 Cleanup potrafi teraz usunąć także kafelki Twoich gier PS5.
- **Właściwe nazwy:** zapisy i resztki usuniętych gier nazywają się teraz tak jak w Twojej bibliotece, a nie na przykład „RebelSettings” (#3646).
- **Duże dyski USB:** foldery z wieloma tysiącami plików są sprawdzane szybciej (#2982, #2999, #3668). Także przy dużej kopii na dysku rozmiary są teraz liczone w sekundy, a nie w minuty.
- **Trofea PS4:** kopia, usuwanie i przywracanie działają teraz także wtedy, gdy liczniki PS5 nie zgadzają się z jej własną listą (#3431, #3590, #3591, #3647, #3794, #3862). To, co zaznaczysz, wraca, nawet jeśli PS5 ma już trofea tej gry. Działa to w dowolnej kolejności, także razem z trofeami PS5 i po usunięciu wszystkich. Przegląd Twoich trofeów PS4 nie jest już osobną pozycją na liście: PS5 Cleanup sam dba o jego zgodność przy usuwaniu i przywracaniu. Jeśli jest już uszkodzony, po skanowaniu pyta, czy ma go naprawić. Same trofea nie są zmieniane.
- **Resztki zostawały,** gdy w bazie danych Sony było nieużywane miejsce. Teraz znikają (#3674).
- **Duże kopie** z grubo ponad tysiącem zdjęć i filmów zatrzymywały się w połowie, bo brakowało pamięci. Teraz dochodzą do końca (#3853).
- **Zostawały filmy,** choć PS5 przyjęła usunięcie. Teraz PS5 Cleanup sam usuwa potem takie filmy (#3818, #3820).
- **Kafelki i aplikacje zostawały,** gdy PS5 raz odpowiedziała powoli (#3735), gdy baza danych Sony wymieniała grę w jeszcze jednym miejscu (#3224, #3870) albo gdy folderu aplikacji już nie było (#2323, #2959). Teraz znikają.
- **Folderu „_tmp_sdmemory” obok zapisanych danych** nie dało się usunąć. Teraz znika, o ile żadna gra ani inna aplikacja nie jest otwarta (#4208).
- **Gry przez ps4mount:** PS5 Cleanup czeka teraz wystarczająco długo, aż ps4mount się zamknie (#3473, #3916). Gdy PS5 Cleanup był otwarty jako aplikacja, ps4mount nigdy nie dał się zamknąć i gry zostawały. Teraz to działa (#3752, #4091).
- **Usługa Sony zajęta:** gdy inny program rejestruje gry, na przykład Kraken Mount, PS5 nie odpowiada przez około 20 sekund. PS5 Cleanup teraz czeka, zamiast rezygnować (#2743, #3735, #4044).
- **Ukryte gry:** PS4Mount i Home Screen Manager czasem na kilka sekund ukrywają twoje zainstalowane gry. PS5 Cleanup czeka teraz, aż wrócą, i do tego czasu niczego nie usuwa.
- **Kraken Mount:** gdy go usuwasz, znikają teraz także jego małe pliki z notatkami o zainstalowanych grach. Dotąd zostawały i można było je usunąć tylko razem z grą.
- **Mniej zostaje:** jeśli jednego pliku nie da się usunąć, zostaje tylko on i foldery, w których się znajduje. Cała reszta zostaje usunięta. Gry zaznaczone w pamięci rozszerzonej, na M.2 lub USB są teraz usuwane także wtedy, gdy inny program ma zamontowane gry. „Sprzątnij wszystko” nadal nie rusza M.2, chyba że wyraźnie ją dodasz. Programy w tle mają więcej czasu na zamknięcie.
- **Playden:** gry z GOG, Epic i EA oraz gry zaimportowane można teraz usuwać tak samo jak gry ze Steam. Jeśli Playden nie odpowie od razu, PS5 Cleanup pyta ponownie, zamiast się poddać.
- **Bardzo dużo pozycji:** PS5 Cleanup potrzebuje teraz znacznie mniej pamięci, także wtedy, gdy usuwasz naraz bardzo dużo obrazów i filmów albo gdy strona „Usunąć trwale?” długo pozostaje otwarta (#3792, #3795).
- **Kopia zrzutów i filmów:** jeśli nie da się ustalić, do którego konta należy nagranie, liczy się ono teraz jako niezapisane. Wcześniej było napisane „zapisane”, ale nie dało się go przywrócić.
- **Porównanie po usunięciu:** usunięte nagrania są teraz liczone (#3600). Nie jest już opisywane jako możliwe tylko częściowo, gdy razem z ostatnią aplikacją znika też jej pusty folder.
- **Po przywróceniu aplikacji** przy jej danych nie ma już napisu „nie ma jej już na konsoli”.

**Czytelniej**
- **„Sprzątnij wszystko”** mówi teraz już na samym przycisku, że usuwane są także Twoje gry.
- **Twoje własne gry i zapisy:** jeśli w folderze są zapisy lub gry, które masz tylko Ty, widnieje tam teraz „nie do odzyskania”, na przykład przy RPCS3, ProsperoEden albo w folderze importu Playden. Dotąd czasem było tam „skonfiguruj ponownie” lub „pobierz ponownie”. Takie foldery są usuwane tylko wtedy, gdy zaznaczysz je pojedynczo albo sprzątniesz wszystko, a ostatnie pytanie przed usunięciem je wymienia.
- **Celowo nieruszone:** jeśli coś na PS5 różni się od tego, co zna PS5 Cleanup, zostaje nietknięte. Teraz jest to jasno napisane i nie brzmi już jak błąd.
- **Gra nadal otwarta albo ShadowMount nadal aktywny:** takie pozycje widnieją teraz na liście jako „bez zmian”, a nie jako „błąd”.
- **Mało pamięci:** jeśli PS5 Cleanup z tego powodu zatrzyma kopię lub przywracanie, mówi teraz dlaczego i co pomaga. Jeśli pamięci zabraknie podczas usuwania, baza danych Sony nigdy nie zostaje zmieniona tylko w połowie.
- **Tłumaczenia:** mylące sformułowania poprawiono w ośmiu językach.
- **Dziennik:** podaje powód każdej odmowy. Dzięki temu szybciej znajduję błędy. Już po wyszukiwaniu pokazuje też, co mogłoby później sprawić kłopot. Jeśli w opinii odpowiesz „Nie”, wysyłana jest teraz także lista wszystkiego, co znalazł PS5 Cleanup.
