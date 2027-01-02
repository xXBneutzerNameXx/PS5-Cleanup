<div align="center">

<img src="bilder/1.4/banner.jpg" width="100%" alt="PS5 Cleanup – sprzątanie PS5 bez ponownej instalacji i bez resetu">

🇬🇧 [English](README.md) · 🇩🇪 [Deutsch](README.de.md) · 🇪🇸 [Español](README.es.md) · 🇧🇷 [Português](README.pt.md) · 🇫🇷 [Français](README.fr.md) · 🇮🇹 [Italiano](README.it.md) · 🇸🇦 [العربية](README.ar.md) · 🇷🇺 [Русский](README.ru.md) · 🇵🇱 **Polski** · 🇹🇷 [Türkçe](README.tr.md)

**Posprzątaj PS5 jak po pierwszej konfiguracji – bez ponownej instalacji i bez resetu.**

[![Version](https://img.shields.io/github/v/release/xXBneutzerNameXx/PS5-Cleanup?style=for-the-badge&label=Version&color=2f6fdf)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) [![Downloads](https://img.shields.io/github/downloads/xXBneutzerNameXx/PS5-Cleanup/total?style=for-the-badge&label=Downloads&color=1f7a3a)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases) [![Firmware](https://img.shields.io/badge/Firmware-4.03%20%E2%80%93%2014.42-444444?style=for-the-badge)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility) [![License](https://img.shields.io/badge/License-GPL--3.0-6e40c9?style=for-the-badge)](LICENSE)

### [⬇️ Pobierz PS5 Cleanup 2.1](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest)

<sub>Wystarczy jeden plik: <code>ps5cleanup_v2.1.elf</code>. Opcjonalnie: aplikacja z własnym kafelkiem, <code>PS5Cleanup_App_2.1.zip</code>.</sub>

<sub>Działa na PS5, PS5 Slim i PS5 Pro z firmware od 4.03 do 14.42 – szczegóły w sekcji <a href="#zgodnosc">Zgodność</a>.</sub>

</div>

> [!IMPORTANT]
> **Wersja 2.1 została poprawiona 2 stycznia 2027.** Jeśli pobrałeś 2.1 przed 22:00 (czasu niemieckiego), pobierz ją proszę jeszcze raz. PS5 Cleanup nie może sam zaproponować nowego pliku, ponieważ numer wersji pozostaje taki sam.
> - Usuwanie wielu zdjęć i filmów naraz jest znacznie szybsze i wymaga dużo mniej pamięci.
> - Pusty folder, który PS5 zwalnia dopiero po ponownym uruchomieniu, nie jest już zgłaszany jako błąd (#4365).
> - Rozpoznawane są nowe aplikacje. Jeśli dwie aplikacje korzystają z tego samego folderu, a usuniesz tylko jedną z nich, folder zostaje.

<div align="center">

[W skrócie](#w-skrocie) · [Jak używać](#jak-uzywac) · [Opinia](#opinia) · [Społeczność](#community-pl)

<img src="bilder/2.0/ergebnis-en.jpg" width="100%" alt="PS5 Cleanup po skanowaniu: co jest na PS5">

<sub><b>Po skanowaniu:</b> co jest na Twojej PS5 – Gry, Multimedia i Więcej. Nic nie zostało zmienione.</sub>

</div>

<details>
<summary><b>📸 Więcej zrzutów ekranu</b></summary>
<br>

<table>
<tr>
<td width="33%"><img src="bilder/2.0/kacheln-en.jpg" alt="PS5 Cleanup 2.0 – Wybór"></td>
<td width="33%"><img src="bilder/2.0/geoeffnet-en.jpg" alt="PS5 Cleanup 2.0 – Otwarty kafelek"></td>
<td width="33%"><img src="bilder/2.0/backup-en.jpg" alt="PS5 Cleanup 2.0 – Kopia i przywracanie"></td>
</tr>
<tr>
<td><b>Wybór:</b> każda gra i każda aplikacja to kafelek z obrazkiem, nazwą i rozmiarem. Nic nie jest zaznaczone z góry.</td>
<td><b>Otwarty kafelek:</b> wszystko, co do niego należy, na jednej stronie. Po lewej: co zostanie usunięte i co stanie się potem.</td>
<td><b>Kopia i przywracanie:</b> kopiuj zapisy, trofea, zdjęcia, filmy i aplikacje i przywracaj dokładnie to, co chcesz.</td>
</tr>
</table>

<sub>Zrzuty pokazują aplikację po angielsku. Aplikacja działa po angielsku, niemiecku, hiszpańsku, portugalsku, francusku, włosku, arabsku, rosyjsku, polsku i turecku – język przełącza się na ekranie startowym.</sub>

</details>

> [!WARNING]
> **Nigdy nie wybieraj „Odbuduj bazę danych”:** Sony usuwa wtedy gry zainstalowane samodzielnie z plików PKG (PS4 i PS5).
>
> <details>
> <summary><b>Przeczytaj przed rozpoczęciem</b></summary>
>
> **Najlepszy wynik:** uruchom ponownie PS5, załaduj jailbreak i uruchom PS5 Cleanup. PS5 Cleanup sam zamyka działające programy przed usuwaniem.
>
> **Kopia i przywracanie:** miej drugą kopię ważnych zapisów (kopia zapasowa Sony albo chmura PS Plus) i nie polegaj wyłącznie na tej kopii.
>
> **Menu naprawy Sony:** z PS5 Cleanup nie potrzebujesz „Odbuduj bazę danych”. Nigdy nie wybieraj też „Zresetuj PS5” ani „Zresetuj PS5 (przeinstaluj oprogramowanie systemu)”.
>
> </details>

## Co to jest?

**PS5 Cleanup** przywraca PS5 z jailbreakiem do stanu jak po pierwszej konfiguracji – bez ponownej instalacji i bez resetu oprogramowania systemowego. Działa **bezpośrednio na PS5** (`ps5cleanup_v2.1.elf`, własny kafelek na ekranie głównym – opcjonalnie jako aplikacja, bez komputera i bez Homebrew Launchera, obsługa DualSense na telewizorze – albo w przeglądarce na telefonie lub komputerze), pokazuje wszystko z czytelnymi nazwami i usuwa tylko to, co wybierzesz – pojedyncze gry, zapisane dane i trofea albo wszystko naraz. Dostępny po **angielsku, niemiecku, hiszpańsku, portugalsku, francusku, włosku, arabsku, rosyjsku, polsku i turecku** (startuje w języku systemu PS5, jeśli jest wśród nich, w przeciwnym razie po angielsku; □ na ekranie startowym przełącza język). Dwa sposoby sprzątania: **Wybierz samodzielnie** (zaznaczasz pojedyncze pozycje) albo **Sprzątnij wszystko** (wszystko na wewnętrznym SSD naraz; M.2 dołączasz samodzielnie, rozszerzona pamięć masowa i dyski USB zawsze pozostają nietknięte). Oprogramowania systemowego, sparowania napędu płyt, konta i prawdziwych licencji program nigdy nie dotyka, a obszar Jailbreak zawsze zostaje. Przy starcie włączony jest **tryb testowy**: możesz wszystko obejrzeć, nic nie jest usuwane.

<a name="w-skrocie"></a>
## W skrócie

| 🧹 Czysto | 🛡️ Bezpiecznie | 🎮 Na telewizorze lub w przeglądarce |
|---|---|---|
| Kafelki, aplikacje i gry usuwa samo Sony – bez pustych kafelków, bez odbudowy bazy danych | Oprogramowanie systemu, konta i prawdziwe licencje zawsze pozostają nietknięte. Gry są usuwane tylko wtedy, gdy je zaznaczysz albo użyjesz „Sprzątnij wszystko”. Nic nie jest usuwane, dopóki nie potwierdzisz | Własny kafelek na ekranie głównym, sterowanie kontrolerem – albo w przeglądarce na telefonie lub komputerze. ELF nie potrzebuje FTP ani dysku USB |
| **📦 Jeden kafelek na grę i aplikację** | **🧪 Tryb testowy** | **📱 Opinia prosto z aplikacji** |
| Po otwarciu widzisz wszystko, co do niego należy – przypisane tylko na podstawie dowodów, nic nie jest zgadywane | Aplikacja startuje w trybie testowym: pokazuje wszystko jak przy prawdziwym usuwaniu i niczego nie usuwa, dopóki go nie wyłączysz | Z internetem PS5 wysyła ją sama, bez internetu przez kod QR na telefonie – bez konta, bez haseł |

<details>
<summary><b>📋 Wszystkie funkcje szczegółowo</b> (kliknij, aby rozwinąć)</summary>

<br>

**🎮 Sterowanie**

- Własny kafelek na ekranie głównym, sterowanie DualSense na telewizorze – bez komputera i bez Homebrew Launchera
- Sterowanie przez przeglądarkę na telefonie lub komputerze, w sieci domowej, bez logowania – ta sama aplikacja; aby usunąć, zamiast przytrzymywać ✕ zaznaczasz „Sprawdziłem, co zostanie usunięte” i klikasz „Usuń teraz”
- Przegląd na pierwszy rzut oka: model, firmware, skonfigurowane punkty wejścia jailbreaka, sparowanie napędu płyt i wolne miejsce
- Rozmiar każdej pozycji od razu na liście (liczony w tle)
- Opcjonalnie jako aplikacja z własnym kafelkiem w sekcji Multimedia (z ShadowMount+) – wystarczy nacisnąć kafelek: aplikacja zawiera ELF i sama go uruchamia, kafelek jest zawsze tylko jeden
- Odinstalowanie w aplikacji (Opcje) usuwa PS5 Cleanup razem z kafelkiem, aplikacją i dziennikami na konsoli – dzienniki na dysku USB zostają
- Angielski, niemiecki, hiszpański, portugalski, francuski, włoski, arabski, rosyjski, polski i turecki – startuje w języku systemu PS5, jeśli jest wśród nich, w przeciwnym razie po angielsku; □ na ekranie startowym przełącza język
- Dziennik w każdej chwili w Opcjach („Zapisz dziennik”); PS5 Cleanup zapisuje go też sam jako plik – gdy podłączony jest dysk USB, od razu przy starcie na nim, w przeciwnym razie najpóźniej przed usuwaniem w pamięci wewnętrznej lub na M.2
- Jako osobne źródło w Payload Managerze: Settings → Manage Sources → Add Source, potem `https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json` – nowe wersje trafiają tam same (pomysł i wzór: Strongt1me)

**🧹 Czyste usuwanie**

- Wystarczy jedno przejście – przed usuwaniem załadowane programy w tle są zamykane; jailbreak, nanoDNS, Payload Manager i serwery FTP działają dalej, chyba że to właśnie one są wybrane do usunięcia
- Kafelki usuwane porządnie przez własną usługę odinstalowania Sony, zdjęcia i filmy przez usługę usuwania Sony, zapisane dane razem z ich wpisem na liście zapisanych danych Sony
- Każda gra i każdy plik na M.2 pokazane osobno – same foldery zostają, a dla M.2 jest osobne pytanie o potwierdzenie
- Gry ShadowMount: tylko kafelek albo gra + kafelek, ShadowMount+ jest najpierw porządnie zatrzymywany
- Playden: pojedyncze gry ze Steam, GOG, Epic i EA oraz gry zaimportowane można usunąć osobno – pliki gry, kafelek i wpis na liście gier Playden w jednym przejściu, sam Playden zostaje zainstalowany. Gry, które zostały już tylko na liście Playden, są z niej usuwane. Ich zapisane dane są pokazane z obrazkiem i nazwą w obszarze Zapisane dane, także dla gier, których już nie ma. Własne dane Playden są oznaczone na czerwono. Jeśli Playden jest uruchomiony, PS5 Cleanup najpierw sam go zamyka
- Na końcu: ekran wyniku z każdą pozycją – jeśli usunięto wszystko: ✕ Uruchom ponownie (zalecane) albo ○ Wyjście; jeśli coś zostało, przyczyna jest podana tuż pod nią: ✕ Spróbuj ponownie, △ Zgłoś problem albo ○ Wyjście

**🔎 Rozpoznawanie i przypisywanie**

- Jeden blok na aplikację i grę (kafelek u góry, wszystko, co do niego należy, pod nim, przypisane tylko na podstawie dowodów – ID, nazwa albo własny program aplikacji)
- Czytelne nazwy i obrazki w trzech zakładkach: Gry (PS5, PS4 i PS3 ISO) z aktualizacjami i każdym DLC do wyboru osobno, Multimedia (aplikacje i programy) i Więcej (zapisy gier, trofea, inne, jailbreak)
- Nieznane aplikacje homebrew: ich foldery są znajdowane na podstawie ich plików programu – to, co jest tylko przypuszczeniem, nigdy nie jest zaznaczane automatycznie
- Foldery zbiorcze takie jak games, saves, roms czy backups w folderze danych programu są dzielone, o ile jasne jest, co do czego należy: każda gra, każdy zapis i każda kopia zapasowa staje się osobną pozycją

**🛡️ Bezpieczeństwo**

- Ochrona jailbreaka: YouTube (Y2JB), Netflix ('N Hack), gry Lua, jailbreak przez zapis PS2, jailbreak Ren'Py (yarpe), PS5 LiteJB i zapisany do użytku offline jailbreak WebKit są rozpoznawane i nigdy nie są zaznaczane automatycznie; przy zaznaczaniu i przed usuwaniem pojawia się wyraźne ostrzeżenie
- Skanowanie i zaznaczanie niczego nie usuwa – nic nie jest usuwane, dopóki nie potwierdzisz (Wybierz samodzielnie: przytrzymaj ✕ przez 2 sekundy, Sprzątnij wszystko: wpisz `DELETE`)
- Tryb testowy przy starcie: wszystko obejrzeć, niczego nie usuwać – wyłączasz go w Opcjach; kopia zapasowa działa także w trybie testowym, przywracanie dopiero po jego wyłączeniu

</details>

## Wymagania

- PS5 z jailbreakiem i loaderem payloadów albo Payload Managerem
- Dla ELF: nie potrzeba komputera, FTP ani dysku USB
- Do sterowania przez przeglądarkę: telefon lub komputer w tej samej sieci domowej co PS5
- Tylko dla aplikacji (opcjonalnie): ShadowMount+ i jednorazowe skopiowanie folderu aplikacji na PS5 przez FTP lub menedżer plików

<a name="jak-uzywac"></a>
## Jak używać

1. **Start – dwa sposoby:**
   - **ELF:** załaduj jailbreak, uruchom `ps5cleanup_v2.1.elf` ze [strony wydań](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) swoim loaderem payloadów albo w Payload Managerze.
   - **Aplikacja (opcjonalnie):** skopiuj folder `PSCL00001` z `PS5Cleanup_App_2.1.zip` do `/data/homebrew/` na PS5. ShadowMount+ dodaje kafelek w sekcji Multimedia – potem wystarczy nacisnąć kafelek. Aby zaktualizować, raz załaduj nowszy ELF z głównego folderu dysku USB albo przez Payload Manager – aplikacja sama się zaktualizuje.

   Dziennik trafia na podłączony dysk USB, w przeciwnym razie na PS5 (folder `/data/PS5-Cleanup-Logs`). Aby zamiast tego używać telefonu lub komputera, otwórz w przeglądarce adres pokazany na dole ekranu startowego.
2. ✕ = *Skanuj*, potem spokojnie obejrzyj, co znaleziono. Aplikacja jest w **trybie testowym** i niczego nie usuwa. Jeśli lista się zgadza, wyłącz tryb testowy w Opcjach.
3. ✕ = *Wybierz samodzielnie*: otwórz kafelek przyciskiem ✕ i zaznacz, co ma zniknąć, □ = Dalej do usuwania, na ekranie potwierdzenia przytrzymaj ✕ przez 2 sekundy – albo △ = *Sprzątnij wszystko*: w razie potrzeby dołącz M.2 przyciskiem ✕, wpisz `DELETE`, △ = Sprzątnij.
4. Na końcu ekran wyniku pokazuje każdą pozycję. Jeśli usunięto wszystko: ✕ *Uruchom ponownie* (zalecane) albo ○ *Wyjście*. Jeśli coś zostało, przyczyna jest podana pod nią: ✕ *Spróbuj ponownie* (skanuje od nowa i zaznacza to, co zostało), △ *Zgłoś problem* albo ○ *Wyjście*. Przed wyjściem lub ponownym uruchomieniem pojawia się opcjonalna opinia. Następnie uruchom jailbreak jak zwykle.

**Łatwiej z Payload Managerem:** PS5 Cleanup jest tam dostępny jako osobne źródło – nie musisz samodzielnie pobierać i kopiować ELF. W Payload Managerze przejdź do Settings → Manage Sources → Add Source i wpisz ten adres:  
`https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json`  
PS5 Cleanup pojawi się wtedy na liście ze swoją ikoną i można go od razu uruchomić. Payload Manager sam zaproponuje nowe wersje przy następnym odświeżeniu źródeł. Jeśli pojawia się „URL unreachable”, na PS5 brakuje rozwiązywania nazw, zwykle dlatego, że nanoDNS nie działa.

**O aplikacji:** skopiuj ją przez FTP lub menedżer plików. Aplikacja zawiera ELF i sama uruchamia go przez loader ELF jailbreaka (port 9021). Jeśli loader nie odpowiada, kafelek pokazuje „PS5 Cleanup nie jest uruchomiony” – wtedy załaduj ELF samodzielnie jak zwykle – aplikacja potem sama będzie kontynuować. Jeśli po naciśnięciu kafelka konsola pokazuje „CE-107750-0”, brakuje uprawnienia do uruchamiania: w programie FTP ustaw dla folderu `PSCL00001` i całej jego zawartości uprawnienia 777 – albo raz załaduj ELF, który sam ustawi uprawnienia.

> [!WARNING]
> **Nie używaj „Odbuduj bazę danych”:** funkcja Sony „Odbuduj bazę danych” (tryb bezpieczny) usuwa samodzielnie zainstalowane gry z **plików PKG (PS4 i PS5)** – potem trzeba je instalować od nowa. Z PS5 Cleanup odbudowa nie jest potrzebna. **Nigdy** nie wybieraj „Zresetuj PS5” ani „Zresetuj PS5 (przeinstaluj oprogramowanie systemu)”.
>
> **Najlepszy wynik:** uruchom ponownie PS5, załaduj jailbreak i uruchom PS5 Cleanup. PS5 Cleanup sam zamyka działające programy przed usuwaniem. Jeśli ShadowMount nie zatrzyma się na czas, wszystko, co dotyczy ShadowMount, dla bezpieczeństwa zostaje nietknięte. To nie jest błąd – po prostu uruchom ponownie i usuń jeszcze raz.

Pełny przewodnik: [README_PL.txt](docs/README_PL.txt)

<details>
<summary><b>✨ Nowości w 2.1 – tylko poprawki</b> (kliknij, aby rozwinąć)</summary>

<br>

- **Trofea PS4:** kopia, usuwanie i przywracanie działają teraz także wtedy, gdy liczniki PS5 nie zgadzają się z jej własną listą. To, co zaznaczysz, wraca, nawet jeśli PS5 ma już trofea tej gry. Działa to w dowolnej kolejności, także razem z trofeami PS5 i po usunięciu wszystkich. Przegląd Twoich trofeów PS4 nie jest już osobną pozycją na liście: PS5 Cleanup sam dba o jego zgodność przy usuwaniu i przywracaniu. Jeśli jest już uszkodzony, po skanowaniu pyta, czy ma go naprawić. Same trofea nie są zmieniane.
- **Kafelki i aplikacje zostawały,** gdy PS5 raz odpowiedziała powoli, gdy baza danych Sony wymieniała grę w jeszcze jednym miejscu albo gdy folderu aplikacji już nie było. Teraz znikają.
- **Gry przez ps4mount:** PS5 Cleanup czeka teraz wystarczająco długo, aż ps4mount się zamknie. Gdy PS5 Cleanup był otwarty jako aplikacja, ps4mount nigdy nie dał się zamknąć i gry zostawały. Teraz to działa.
- **Playden:** gry z GOG, Epic i EA oraz gry zaimportowane można teraz usuwać tak samo jak gry ze Steam. Jeśli Playden nie odpowie od razu, PS5 Cleanup pyta ponownie, zamiast się poddać.
- **Mniej zostaje:** jeśli jednego pliku nie da się usunąć, zostaje tylko on i foldery, w których się znajduje. Cała reszta zostaje usunięta. Gry zaznaczone w pamięci rozszerzonej, na M.2 lub USB są teraz usuwane także wtedy, gdy inny program ma zamontowane gry. „Sprzątnij wszystko” nadal nie rusza M.2, chyba że wyraźnie ją dodasz. Programy w tle mają więcej czasu na zamknięcie.
- **Duże dyski USB:** foldery z wieloma tysiącami plików są sprawdzane szybciej. Także przy dużej kopii na dysku rozmiary są teraz liczone w sekundy, a nie w minuty.
- **Właściwe nazwy:** zapisy i resztki usuniętych gier nazywają się teraz tak jak w Twojej bibliotece, a nie na przykład „RebelSettings”.

[Wszystkie zmiany w 2.1](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/tag/v2.1)

</details>

<details>
<summary><b>✨ Nowości w 2.0 – firmware od 14.00 do 14.42, kafelki z obrazkiem, 4K dzięki układowi graficznemu</b> (kliknij, aby rozwinąć)</summary>

<br>

- **Firmware od 14.00 do 14.42:** PS5 Cleanup skanuje, usuwa, tworzy kopie i przywraca teraz także tam – jako ELF, jako aplikacja i w przeglądarce. Potrzebny jest kstuff, a dla aplikacji także ShadowMount+.
- **Kafelki zamiast długiej listy:** wszystko jest w trzech zakładkach – Gry, Multimedia i Więcej. Każdy kafelek pokazuje obrazek, nazwę i rozmiar. Po otwarciu widzisz na jednej stronie, co do niego należy: grę z aktualizacjami i dodatkami, pliki instalacyjne, dane, zdjęcia i filmy. Zapisy i trofea mają własne kafelki w zakładce Więcej.
- **Płynnie i ostro w 4K:** aplikacja rysuje teraz układem graficznym PS5. W tle widać obraz gry, którą masz zaznaczoną.
- **Zdjęcia i filmy pojedynczo:** każde nagranie możesz obejrzeć na podglądzie i wybrać osobno, z podziałem na własne nagrania i nagrania trofeów – także nagrania HDR.
- **Kopie na pierwszy rzut oka:** jeśli PS5 Cleanup jest zainstalowany jako aplikacja, jego kafelek pokazuje, z której konsoli i z którego konta jest każda kopia, kiedy powstała i ile zajmuje. ✕ prowadzi prosto do przywracania.
- **Łatwiejsze przywracanie:** nie musisz już uruchamiać gry ani zdobywać trofeum, żeby zapisy i trofea wróciły. Czego brakuje, PS5 Cleanup tworzy sam. Tylko konto musi nadal być na PS5.
- **Otwarte gry:** jeśli chcesz usunąć lub przywrócić zapisy albo trofea gry, która jest jeszcze otwarta, PS5 Cleanup najpierw to mówi i sam ją zamyka.

[Wszystkie zmiany w 2.0](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/tag/v2.0)

</details>

Starsze wersje: [wszystkie wydania](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases)

<a name="zgodnosc"></a>
## Zgodność

Wersję 2.1 przetestowano na dwóch PS5 Pro (CFI-7121) z firmware 13.60 i 14.42, wersję 2.0 także z 12.00 i 14.23. Według opinii użytkowników PS5 Cleanup działa od firmware 4.03. Na firmware 14.xx potrzebny jest kstuff, a dla aplikacji także ShadowMount+. Firmware powyżej 14.42 nie jest jeszcze sprawdzony: PS5 Cleanup tam tylko skanuje i tworzy kopie – usuwanie, przywracanie i odinstalowanie pojawią się w aktualizacji. Swoją konsolę i firmware możesz zgłosić w sekcji [Compatibility](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility).

## Rozwiązywanie problemów

| Co się dzieje | Co pomaga |
|---|---|
| Kafelek pokazuje „PS5 Cleanup nie jest uruchomiony” | Loader ELF jailbreaka (port 9021) nie odpowiada. Załaduj ponownie jailbreak albo załaduj `ps5cleanup_v2.1.elf` samodzielnie – aplikacja połączy się potem sama. |
| Payload Manager pokazuje „URL unreachable” | Na PS5 brakuje rozwiązywania nazw, zwykle dlatego, że nanoDNS nie działa. |
| Pozycja została, bo jest „w użyciu” | Gra lub program wciąż trzyma dane, często wstrzymana gra. Uruchom ponownie PS5 i usuń pozycję jeszcze raz. |
| Gier Playden nie da się usunąć | Playden właśnie przygotowuje grę. Poczekaj, aż skończy, i usuń jeszcze raz. |
| Strona w przeglądarce się nie otwiera | Adres jest w prawym dolnym rogu ekranu startowego PS5 Cleanup (zwykle port 9100, w przeciwnym razie następny wolny do 9109). Telefon lub komputer musi być w tej samej sieci domowej. |
| Niektóre pozycje zostają „dla bezpieczeństwa, bo ShadowMount był jeszcze aktywny” | ShadowMount nie zatrzymał się na czas – to nie jest błąd. Uruchom ponownie PS5, nie ładuj ShadowMount (ani Kraken Mount), usuń jeszcze raz. |
| Zdjęcia lub filmy zostają, a ekran wyniku informuje, że to nie błąd | Sony usuwa zdjęcia i filmy tylko wtedy, gdy PS5 Cleanup jest otwarty na telewizorze – nie wtedy, gdy działa tylko w tle (sterowanie przez przeglądarkę). Otwórz PS5 Cleanup z jego kafelka i usuń jeszcze raz. |
| Zapis zostaje, bo jego gra jest jeszcze otwarta | Zamknij grę całkowicie (także w tle) i usuń jeszcze raz. |
| Coś innego nie zadziałało | Na końcu wyślij opinię z odpowiedzią „Nie, coś nie zadziałało” – dziennik pokaże mi, co się stało. Albo otwórz [issue](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues). |

## Czego program nie dotyka

Oprogramowania systemowego, sparowania napędu płyt, konta użytkownika, aktywacji, prawdziwych licencji, aplikacji systemowych Sony i ustawień systemowych. Nic nie jest instalowane ani resetowane. Aplikacja na PS5 zmienia bazy danych Sony tylko punktowo: wpisy usuniętych zapisanych danych, uszkodzone informacje o dodatkach gry, którą usuwasz, kafelki, które narzędzie wpisało bezpośrednio do listy aplikacji Sony i które wybierasz do usunięcia, oraz wpisy gier, których pliki zostały usunięte z pominięciem Sony. Każda taka zmiana jest najpierw sprawdzana i wykonywana w całości albo wcale.

## Prywatność

PS5 Cleanup nie przechowuje na PS5 niczego poza własnym kafelkiem (i aplikacją, jeśli ją skopiujesz), swoimi **dziennikami** (na dysku USB, w przeciwnym razie na PS5), listą notatek na dysku USB (które pliki programów zostały już odczytane – żeby następne skanowanie szło szybciej) i Twoją kopią zapasową, jeśli ją robisz. Żadnych ustawień. Odinstalowanie w aplikacji (z samym ELF: „Usuń” na końcu usuwania) znów usuwa to z konsoli; dzienniki, lista notatek i kopia zapasowa na dysku USB zostają, podobnie jak kopia zapasowa na M.2.

<details>
<summary><b>Co idzie przez sieć</b> (kliknij, aby rozwinąć)</summary>

<br>

- **Informacja o aktualizacji:** przy starcie PS5 Cleanup raz pyta GitHub (`api.github.com`) o najnowszą wersję. Wysyłane jest tylko to zapytanie – jak przy otwarciu dowolnej strony, GitHub widzi adres IP. Bez internetu nic się nie dzieje.
- **Pobierz aktualizację:** tylko jeśli wybierzesz to w Opcjach. Wtedy PS5 Cleanup pobiera nową wersję z GitHuba i przed zapisaniem sprawdza rozmiar, sumę kontrolną i czy to naprawdę PS5 Cleanup. Nie jest uruchamiana automatycznie; jeśli coś pójdzie nie tak, stara wersja zostaje bez zmian.
- **Sterowanie przez przeglądarkę:** strona pochodzi z samej PS5 i odpowiada tylko urządzeniom w sieci domowej. Nic nie trafia do internetu; w przeglądarce nic nie zostaje poza obrazkami kafelków w jej pamięci podręcznej (najwyżej 10 minut). Gdy PS5 Cleanup się zamknie, strona też znika.
- **Ekran startowy i lista nazw:** przy starcie i przy zmianie języka PS5 Cleanup pobiera z serwera opinii (`feedback.ps5cleanup.workers.dev`) komunikaty dla ekranu startowego i aktualną listę nazw homebrew. Wysyłane są tylko zapytanie, informacje o wersji i kod języka – jak przy otwarciu dowolnej strony, serwer widzi adres IP. Bez internetu nic się nie dzieje.
- **Opinia:** zobacz [Opinia](#opinia) – dopóki nie wyślesz, nic nie wychodzi.

</details>

<a name="opinia"></a>
## Opinia

**Prosto z aplikacji:** na końcu (przed ponownym uruchomieniem lub wyjściem) i w Opcjach w punkcie „Wyślij opinię” PS5 Cleanup krótko pyta, czy wszystko zadziałało – to opcjonalne, zawsze można przejść dalej bez opinii. Z internetem PS5 wysyła ją sama, bez internetu pokazuje kod QR dla telefonu – bez konta, bez komputera.

<details>
<summary><b>Co zawiera opinia</b> (kliknij, aby rozwinąć)</summary>

<br>

Zawiera wersję, wariant (aplikacja, ELF lub przeglądarka), język systemu (tylko kod), znacznik kompilacji, numer modelu, firmware, sparowanie napędu płyt, skonfigurowane punkty wejścia jailbreaka, podłączone nośniki, ShadowMount, liczby dla każdego obszaru, przy błędach krótkie kody błędów (krok, rodzaj pozycji, miejsce, kod), Twoją odpowiedź i – jeśli chcesz – krótką notatkę. **Nigdy nie są wysyłane: konta, hasła, adresy IP i MAC, numer seryjny.** Najważniejsze dane są pokazane po prawej stronie ekranu pod „ZOSTANIE WYSŁANE”; nic nie wychodzi, dopóki nie wybierzesz wysłania.

**Z internetem** PS5 wysyła też **oczyszczony dziennik** (z usuniętymi adresami IP, e-mail i MAC, numerami seryjnymi, ID użytkownika i identyfikatorem konsoli w nazwie folderu kopii zapasowej) oraz nazwy załadowanych programów, które właśnie działają (tylko nazwy, bez ścieżek). Dziennik zawiera nazwy gier i aplikacji oraz ścieżki folderów Twojej konsoli – żeby dało się prześledzić błąd. **Bez internetu** kod QR zawiera tylko dane i liczby, bez dziennika; nic nie jest zapisywane, dopóki nie stukniesz „Wyślij” na telefonie. Jak przy każdej wizycie na stronie, serwer krótko widzi adres IP – nie jest on zapisywany. Strona działa na Cloudflare pod adresem `feedback.ps5cleanup.workers.dev` ([informacja o prywatności](https://feedback.ps5cleanup.workers.dev/datenschutz?l=en)). Na życzenie Twoja opinia zostanie usunięta: otwórz issue na [GitHubie](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues) i podaj jej numer, pokazany po wysłaniu (albo mniej więcej czas i model).

</details>

Więcej szczegółów: przez [issues](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues) lub [dyskusje](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions) (model, firmware i wynik w sekcji [Compatibility](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility)) – najlepiej z **dziennikiem**. Działa to także bez usuwania: w Opcjach „Zapisz dziennik” zapisuje go na dysku USB – również w trybie testowym.

<a name="community-pl"></a>
### 🗳️ Społeczność PS5 Cleanup – Twoje zdanie się liczy!

**Jaką masz PS5?** Pomóż mi ulepszyć PS5 Cleanup dla różnych modeli konsoli i wersji firmware!

[**🗳️ Zagłosuj w ankiecie**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/4) · [**💬 Dołącz do dyskusji**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions) · [**🎮 Zgłoś zgodność**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility)

## Licencja i podziękowania

Aplikacja na PS5 (`2.1/`, `ps5cleanup_v2.1.elf`, `PS5Cleanup_App_2.1.zip`) jest objęta licencją GPL-3.0-or-later (c) 2026 da_Chris86; kod dawnej wersji dla Windows – licencją MIT. Tekst licencji: [LICENSE](LICENSE), składniki innych autorów: [HINWEISE_LIZENZEN.txt](docs/HINWEISE_LIZENZEN.txt).

PS5 Cleanup jest darmowy. Zawsze dostaniesz go za darmo na https://github.com/xXBneutzerNameXx/PS5-Cleanup – jeśli gdzieś za niego zapłaciłeś, nie było to potrzebne. Wersji zmienionych lub zbudowanych samodzielnie nie wolno podawać za wersje da_Chris86 ([LIZENZ_ZUSATZ.txt](docs/LIZENZ_ZUSATZ.txt)).

Dziękuję [drakmor](https://github.com/drakmor) (ftpsrv, ps5-hwinfo), [earthonion](https://github.com/earthonion) (ddd_status), [BlackBearRevived](https://github.com/BlackBearRevived) (ps5-opengl), [OpenGNM](https://github.com/PS4-OpenGNM), Johnowi Törnblomowi (ps5-payload-sdk, ftpsrv), [seregonwar](https://github.com/seregonwar) (zftpd), twórcom ShadowMountPlus i PS5Upload oraz [Project Nayuki](https://www.nayuki.io/page/qr-code-generator-library) (biblioteka kodów QR).

Dziękuję wszystkim, którzy pomagają dziennikami i opiniami – i za Wasze zaufanie do PS5 Cleanup.

Opracowane przez da_Chris86 z Claude (Anthropic). Niezależny przegląd kodu: Claude Code. Pomysł, wymagania i testy na prawdziwej konsoli: da_Chris86.

**Używasz na własne ryzyko – usunięte dane przepadają bezpowrotnie.** Najpierw zrób kopię zapasową zapisanych danych, zdjęć, filmów i wszystkiego, co jest dla Ciebie ważne. Nieoficjalny projekt społeczności, niepowiązany z Sony. PlayStation i PS5 są znakami towarowymi Sony Interactive Entertainment Inc.
