<div align="center">

<img src="bilder/1.4/banner.jpg" width="100%" alt="PS5 Cleanup – Clean up your PS5, no reinstall, no reset">

🇬🇧 [English](README.md) · 🇩🇪 **Deutsch** · 🇪🇸 [Español](README.es.md) · 🇧🇷 [Português](README.pt.md) · 🇫🇷 [Français](README.fr.md) · 🇮🇹 [Italiano](README.it.md) · 🇸🇦 [العربية](README.ar.md) · 🇷🇺 [Русский](README.ru.md) · 🇵🇱 [Polski](README.pl.md) · 🇹🇷 [Türkçe](README.tr.md)

**Deine PS5 aufräumen wie frisch eingerichtet – ohne Neuinstallation, ohne Zurücksetzen.**

[![Version](https://img.shields.io/github/v/release/xXBneutzerNameXx/PS5-Cleanup?style=for-the-badge&label=Version&color=2f6fdf)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) [![Downloads](https://img.shields.io/github/downloads/xXBneutzerNameXx/PS5-Cleanup/total?style=for-the-badge&label=Downloads&color=1f7a3a)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases) [![Firmware](https://img.shields.io/badge/Firmware-4.03%20%E2%80%93%2014.42-444444?style=for-the-badge)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility) [![Lizenz](https://img.shields.io/badge/Lizenz-GPL--3.0-6e40c9?style=for-the-badge)](LICENSE)

### [⬇️ PS5 Cleanup 2.1 herunterladen](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest)

<sub>Eine Datei reicht: <code>ps5cleanup_v2.1.elf</code>. Freiwillig dazu die App mit eigener Kachel: <code>PS5Cleanup_App_2.1.zip</code>.</sub>

<sub>Läuft auf PS5, PS5 Slim und PS5 Pro mit Firmware 4.03 bis 14.42 – Details unter <a href="#kompatibilität">Kompatibilität</a>.</sub>

</div>

> [!IMPORTANT]
> **2.1 wurde am 2. Januar 2027 nachgebessert.** Wenn du 2.1 vor 22:00 Uhr (deutscher Zeit) geladen hast, lade sie bitte noch einmal herunter. PS5 Cleanup kann dir die neue Datei nicht selbst anbieten, weil die Versionsnummer gleich bleibt.
> - Viele Bilder und Videos auf einmal zu löschen geht deutlich schneller und braucht viel weniger Arbeitsspeicher.
> - Ein leerer Ordner, den die PS5 erst nach einem Neustart freigibt, wird nicht mehr als Fehler gemeldet (#4365).
> - Neue Apps werden erkannt. Teilen sich zwei Apps einen Ordner und du löschst nur eine davon, bleibt der Ordner.

<div align="center">

[Auf einen Blick](#auf-einen-blick) · [So geht's](#so-gehts) · [Rückmeldung](#rückmeldungen) · [Community](#community)

<img src="bilder/2.0/ergebnis.jpg" width="100%" alt="PS5 Cleanup nach dem Nachschauen: was auf der PS5 liegt">

<sub><b>Nach dem Nachschauen:</b> was auf deiner PS5 liegt – Spiele, Medien und Weiteres. Nichts wurde verändert.</sub>

</div>

<details>
<summary><b>📸 Mehr Bilder</b> (Auswahl, geöffnete Kachel, Sichern & Wiederherstellen – zum Aufklappen)</summary>
<br>

<table>
<tr>
<td width="33%"><img src="bilder/2.0/kacheln.jpg" alt="PS5 Cleanup 2.0 – Auswahl"></td>
<td width="33%"><img src="bilder/2.0/geoeffnet.jpg" alt="PS5 Cleanup 2.0 – Geöffnete Kachel"></td>
<td width="33%"><img src="bilder/2.0/backup.jpg" alt="PS5 Cleanup 2.0 – Sichern &amp; Wiederherstellen"></td>
</tr>
<tr>
<td><b>Auswahl:</b> jedes Spiel und jede App ist eine Kachel mit Bild, Name und Größe. Angehakt ist vorher nichts.</td>
<td><b>Geöffnete Kachel:</b> alles, was dazugehört, auf einer Seite. Links steht, was gelöscht wird und was danach passiert.</td>
<td><b>Sichern &amp; Wiederherstellen:</b> Spielstände, Trophäen, Bilder, Videos und Apps sichern und gezielt zurückholen.</td>
</tr>
</table>

</details>

> [!WARNING]
> **Nie „Datenbank neu aufbauen“ wählen:** Sony löscht dabei Spiele, die du selbst aus PKG-Dateien installiert hast (PS4 und PS5).
>
> <details>
> <summary><b>Vor dem Start kurz lesen</b></summary>
>
> **Bestes Ergebnis:** PS5 neu starten, Jailbreak laden, PS5 Cleanup starten. Laufende Programme beendet PS5 Cleanup vor dem Löschen selbst.
>
> **Sichern & Wiederherstellen:** Heb wichtige Spielstände ein zweites Mal auf (Sonys eigene Sicherung oder die PS-Plus-Cloud) und verlass dich nicht nur auf diese Sicherung.
>
> **Sonys Reparatur-Menü:** Mit PS5 Cleanup brauchst du „Datenbank neu aufbauen“ nicht. Wähle auch nie „PS5 zurücksetzen“ oder „Systemsoftware neu installieren“.
>
> </details>

## Worum geht's?

Wer seine PS5 mit Jailbreak eine Weile nutzt, kennt das: tote Kacheln, Reste gelöschter Spiele, alte Downloads, Fehlerberichte, Daten von Tools, die man längst nicht mehr nutzt. Die Systemsoftware neu aufspielen will man deswegen aber nicht – erst recht nicht bei Slim und Pro, wo dabei die Laufwerks-Kopplung verloren gehen kann.

**PS5 Cleanup** läuft direkt auf der PS5, listet alles übersichtlich mit Namen auf und löscht nur das, was du auswählst.

**Zwei Arten aufzuräumen:**
- **Selbst auswählen** – einzelne Einträge anhaken: Macht ein Spiel oder Tool Probleme, löschst du nur dessen Daten, Spielstand oder Trophäen, der Rest bleibt.
- **Alles bereinigen** – alles auf der internen SSD auf einmal, wie frisch eingerichtet – auch Reste, bei denen nicht sicher ist, welchem Programm sie gehören (wer davon etwas behalten will, nimmt „Selbst auswählen“). Systemsoftware, Laufwerks-Kopplung, Konto und echte Lizenzen fasst PS5 Cleanup nie an, der Bereich Jailbreak bleibt immer. Die M.2 schaltest du selbst dazu, erweiterter Speicher und USB-Laufwerk bleiben immer unangetastet; vorher steht je Speicher, wie viele Spiele und Einträge gelöscht werden (Bestätigung mit `LÖSCHEN`).

Beim Start ist der **Testmodus** an: Du kannst alles anschauen, gelöscht wird nichts.

## Auf einen Blick

| 🧹 Sauber | 🛡️ Sicher | 🎮 Am Fernseher oder im Browser |
|---|---|---|
| Kacheln, Apps und Spiele trägt Sony selbst aus – keine leeren Kacheln, kein Datenbank-Neuaufbau | Systemsoftware, Konten und echte Lizenzen bleiben immer unangetastet. Spiele gehen nur, wenn du sie auswählst oder „Alles bereinigen“ nimmst. Gelöscht wird erst nach deiner Bestätigung | Eigene Kachel, Bedienung mit dem Controller – oder im Browser am Handy oder PC. Die ELF braucht kein FTP und kein USB-Laufwerk |
| **📦 Eine Kachel pro Spiel und App** | **🧪 Testmodus** | **📱 Rückmeldung direkt aus der App** |
| Öffnest du sie, siehst du alles, was dazugehört – zugeordnet nur mit Beleg, geraten wird nie | Die App startet im Testmodus: Sie zeigt alles wie beim echten Löschen und löscht nichts, bis du ihn ausschaltest | Mit Internet direkt von der PS5, sonst per QR-Code mit dem Handy – ohne Konto, ohne Passwörter |

<details>
<summary><b>📋 Alle Funktionen im Einzelnen</b> (zum Aufklappen)</summary>

<br>

**🎮 Bedienung**

- **Eigene Kachel** auf dem Startbildschirm, Bedienung mit dem Controller am Fernseher – kein PC, kein Homebrew Launcher nötig
- **Bedienung im Browser** am Handy oder PC, im Heimnetz, ohne Anmeldung – dieselbe App; zum Löschen setzt du statt ✕ halten den Haken „Ich habe geprüft, was gelöscht wird“ und klickst „Jetzt löschen“
- **Übersicht auf einen Blick:** Modell, Firmware, eingerichtete Jailbreak-Einstiege, Laufwerks-Kopplung und freier Speicher
- **Größe jedes Eintrags direkt in der Liste** (wird im Hintergrund gezählt)
- **Freiwillig als App** mit eigener Kachel unter Medien (mit ShadowMount+) – Kachel antippen genügt: Die App bringt die ELF mit und startet sie selbst, es gibt immer nur eine Kachel
- **Deinstallieren** in der App (Optionen) entfernt PS5 Cleanup samt Kachel, App und Protokollen auf der Konsole – Protokolle auf dem USB-Laufwerk bleiben
- **Protokoll** jederzeit in den Optionen („Protokoll speichern“); außerdem speichert PS5 Cleanup es von selbst als Datei – mit USB-Laufwerk gleich beim Start dort, sonst spätestens vor dem Löschen auf der internen Platte oder der M.2
- **Deutsch, Englisch, Spanisch, Portugiesisch, Französisch, Italienisch, Arabisch, Russisch, Polnisch und Türkisch** – PS5 Cleanup startet in der Systemsprache der PS5, wenn sie dabei ist, sonst auf Englisch; Quadrat auf der Startseite schaltet um
- **Im Payload Manager als eigene Quelle:** Settings → Manage Sources → Add Source, dann `https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json` – neue Versionen kommen dort von selbst an (Idee und Vorlage: Strongt1me)

**🧹 Sauber löschen**

- **Ein Durchgang reicht** – vor dem Löschen werden die nachgeladenen Programme im Hintergrund geschlossen; Jailbreak, nanoDNS, Payload Manager und FTP-Server laufen weiter, außer sie selbst sind zum Löschen gewählt
- **Kacheln verschwinden sauber** über Sonys eigenen Deinstallations-Dienst, **Bilder und Videos** über Sonys Löschdienst, **Spielstände** samt Eintrag in Sonys Spielstand-Liste
- **M.2: jedes Spiel und jede Datei einzeln** – die Ordner selbst bleiben stehen, für die M.2 gibt es eine eigene Rückfrage
- **ShadowMount-Spiele:** wahlweise nur die Kachel oder Spiel samt Kachel – ShadowMount+ wird vorher sauber angehalten
- **Playden:** einzelne Spiele (von Steam, GOG, Epic und EA sowie importierte) lassen sich gezielt entfernen – Spieldateien, Kachel und Eintrag in Playdens Spieleliste in einem Durchgang, Playden selbst bleibt installiert. Spiele, die nur noch in Playdens Liste stehen, werden ausgetragen. Die Spielstände stehen mit Bild und Namen unter Spielstände, auch von Spielen, die schon weg sind. Playdens eigene Daten sind rot markiert. Läuft Playden gerade, beendet PS5 Cleanup es vorher selbst
- **Am Ende:** Ergebnisseite mit jedem Eintrag – ist alles weg: ✕ Neu starten (empfohlen) oder ○ Beenden; bleibt etwas übrig, steht der Grund direkt darunter: ✕ Noch einmal versuchen, △ Fehler melden oder ○ Beenden

**🔎 Erkennen und zuordnen**

- **Ein Block pro App und Spiel:** Kachel oben, darunter alles, was dazugehört – zugeordnet nur mit Beleg (Kennung, Name oder das Programm der App selbst)
- **Klarnamen und Bilder** in drei Reitern: Spiele (PS5, PS4 und PS3-ISO) mit **Updates und DLCs einzeln wählbar**, Medien (Apps und Programme) und Weiteres (Spielstände, Trophäen, Sonstiges, Jailbreak)
- **Unbekannte Homebrew-Apps:** ihre Ordner werden aus den Programmdateien erkannt – Vermutetes wird nie automatisch angehakt
- **Sammelordner** wie games, saves, roms oder backups im Datenordner eines Programms werden aufgeteilt, wo eindeutig ist, was wozu gehört: Jedes Spiel, jeder Spielstand und jede Sicherung wird ein eigener Eintrag

**🛡️ Sicherheit**

- **Jailbreak-Schutz:** YouTube (Y2JB), Netflix ('N Hack), Lua-Spiele, PS2-Spielstand-Jailbreak, Ren'Py-Jailbreak (yarpe), PS5 LiteJB und offline gespeicherter WebKit-Jailbreak werden erkannt und nie automatisch angehakt; beim Anhaken und vor dem Löschen kommt eine deutliche Warnung
- **Nachschauen und Anhaken löschen nichts** – gelöscht wird erst nach ausdrücklicher Bestätigung (Selbst auswählen: ✕ 2 Sekunden halten, Alles bereinigen: `LÖSCHEN` eintippen)
- **Testmodus** beim Start: alles anschauen, nichts löschen – in den Optionen ausschalten; Sichern geht auch im Testmodus, Zurückholen erst, wenn er aus ist

</details>

## Voraussetzungen

- PS5 mit Jailbreak und einem Payload-Lader oder dem Payload Manager
- Für die ELF kein PC, kein FTP und kein USB-Laufwerk nötig
- Für die Bedienung im Browser: Handy oder PC im selben Heimnetz wie die PS5
- Nur für die App (freiwillig): ShadowMount+ und einmal den App-Ordner per FTP oder Dateimanager auf die PS5 kopieren

## So geht's

1. **Starten – zwei Wege:**
   - **ELF:** Jailbreak laden, `ps5cleanup_v2.1.elf` von der [Download-Seite](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) über den Payload-Lader oder den Payload Manager starten.
   - **App (freiwillig):** den Ordner `PSCL00001` aus `PS5Cleanup_App_2.1.zip` nach `/data/homebrew/` auf die PS5 kopieren. ShadowMount+ trägt die Kachel unter Medien ein – danach genügt es, die Kachel anzutippen. Für ein Update die neuere ELF einmal aus dem Hauptordner des USB-Sticks oder über den Payload Manager laden – die App bringt sich selbst auf den neuen Stand.

   Das Protokoll kommt auf ein eingestecktes USB-Laufwerk, sonst auf die PS5 (Ordner `/data/PS5-Cleanup-Logs`). Wer lieber am Handy oder PC bedient, öffnet dort im Browser die Adresse unten auf der Startseite.
2. ✕ = **Nachschauen**, dann in Ruhe ansehen, was gefunden wurde. Die App ist im **Testmodus** und löscht nichts. Stimmt die Liste, den Testmodus in den Optionen ausschalten.
3. ✕ = **Selbst auswählen**: Kachel mit ✕ öffnen und Haken setzen, □ = Weiter zum Löschen, auf der Bestätigungsseite ✕ 2 Sekunden halten – oder △ = **Alles bereinigen**: bei Bedarf mit ✕ die M.2 dazuschalten, `LÖSCHEN` eintippen, △ = Bereinigen.
4. Am Ende zeigt die Ergebnisseite jeden Eintrag. Ist alles weg: **✕ Neu starten** (empfohlen) oder **○ Beenden**. Bleibt etwas übrig, steht der Grund darunter: **✕ Noch einmal versuchen** (schaut neu nach und hakt an, was übrig ist), **△ Fehler melden** oder **○ Beenden**. Vor dem Beenden oder Neustart kommt die freiwillige Rückmeldung. Nach dem Neustart den Jailbreak wie gewohnt starten.

**Bequemer über den Payload Manager:** PS5 Cleanup gibt es dort als eigene Quelle – dann musst du die ELF nicht mehr selbst herunterladen und rüberkopieren. Im Payload Manager unter Settings → Manage Sources → Add Source diese Adresse eintragen:  
`https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json`  
PS5 Cleanup erscheint dann mit Symbol in der Liste und lässt sich direkt starten. Neue Versionen bietet der Payload Manager beim nächsten Aktualisieren der Quellen von selbst an. Kommt „URL unreachable“, fehlt auf der PS5 die Namensauflösung, meist weil nanoDNS nicht läuft.

**Zur App:** Kopieren geht per FTP oder Dateimanager. Die App bringt die ELF mit und startet sie selbst über den ELF-Loader des Jailbreaks (Port 9021). Antwortet der ELF-Loader nicht, zeigt die Kachel „PS5 Cleanup nicht gestartet“ – dann die ELF wie gewohnt selbst laden, die App macht danach von selbst weiter. Meldet die Konsole beim Antippen „CE-107750-0“, fehlt das Start-Recht: im FTP-Programm für den Ordner `PSCL00001` samt Inhalt die Rechte auf 777 setzen – oder einmal die ELF laden, sie setzt die Rechte selbst.

> ⚠️ **Kein „Datenbank neu aufbauen“:** Sonys „Datenbank neu aufbauen“ (abgesicherter Modus) löscht selbst installierte **Spiele aus PKG-Dateien (PS4 und PS5)** – sie müssen danach neu installiert werden. Mit PS5 Cleanup ist der Neuaufbau nicht nötig. **Nie** „PS5 zurücksetzen“ oder „Systemsoftware neu installieren“ wählen.
>
> **Bestes Ergebnis:** PS5 neu starten, Jailbreak laden, PS5 Cleanup starten. PS5 Cleanup schließt laufende Programme vor dem Löschen selbst. Hält ShadowMount dabei nicht rechtzeitig an, bleibt zur Sicherheit alles unangetastet, was ShadowMount betrifft. Das ist kein Fehler – einfach neu starten und noch einmal löschen.

Ausführliche Anleitung: [LIESMICH.txt](docs/LIESMICH.txt)

<details>
<summary><b>✨ Neu in 2.1 – nur Fehlerbehebungen</b> (zum Aufklappen)</summary>

<br>

- **PS4-Trophäen:** Sichern, Löschen und Zurückholen klappen jetzt auch, wenn die Zähler der PS5 nicht zu ihrer eigenen Liste passen. Was du anhakst, kommt zurück, auch wenn auf der PS5 schon Trophäen für das Spiel da sind. Das geht in jeder Reihenfolge, auch gemischt mit PS5-Trophäen und nachdem du alle gelöscht hast. Die Übersicht deiner PS4-Trophäen steht nicht mehr als eigener Punkt zur Auswahl: PS5 Cleanup hält sie beim Löschen und Zurückholen selbst passend. Ist sie schon beschädigt, fragt es nach dem Nachschauen, ob es sie reparieren soll. Die Trophäen selbst ändert es dabei nicht.
- **Kacheln und Apps blieben stehen,** wenn die PS5 einmal langsam antwortete, Sonys Datenbank das Spiel noch an einer weiteren Stelle nannte oder der App-Ordner schon weg war. Jetzt gehen sie weg.
- **Spiele über ps4mount:** PS5 Cleanup wartet jetzt lange genug, bis ps4mount beendet ist. War PS5 Cleanup als App offen, ließ sich ps4mount nie beenden, und die Spiele blieben stehen. Jetzt klappt das.
- **Playden:** Spiele von GOG, Epic und EA sowie importierte Spiele lassen sich jetzt löschen wie Steam-Spiele. Antwortet Playden nicht sofort, fragt PS5 Cleanup nach, statt aufzugeben.
- **Weniger bleibt liegen:** Lässt sich eine einzelne Datei nicht löschen, bleiben nur sie und die Ordner, in denen sie steckt. Alles andere geht weg. Hast du Spiele auf dem erweiterten Speicher, der M.2 oder USB angehakt, werden sie jetzt auch gelöscht, wenn ein anderes Programm gerade Spiele eingebunden hat. Bei „Alles bereinigen“ bleibt die M.2 wie immer unberührt, außer du nimmst sie ausdrücklich dazu. Programme im Hintergrund bekommen mehr Zeit, sich zu beenden.
- **Große USB-Laufwerke:** Ordner mit vielen Tausend Dateien sind schneller durchgesehen. Auch mit einer großen Sicherung auf dem Laufwerk sind die Größen jetzt in Sekunden statt Minuten gezählt.
- **Richtige Namen:** Spielstände und Reste gelöschter Spiele heißen jetzt wie in deiner Bibliothek und nicht mehr zum Beispiel „RebelSettings“.

[Alle Änderungen in 2.1](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/tag/v2.1)

</details>

<details>
<summary><b>✨ Neu in 2.0 – Firmware 14.00 bis 14.42, Kacheln mit Bild, 4K mit dem Grafikchip</b> (zum Aufklappen)</summary>

<br>

- **Firmware 14.00 bis 14.42:** PS5 Cleanup schaut dort jetzt nach, löscht, sichert und holt zurück – als ELF, als App und im Browser. Nötig ist kstuff, für die App zusätzlich ShadowMount+.
- **Kacheln statt langer Liste:** Alles steht in drei Reitern – Spiele, Medien und Weiteres. Jede Kachel zeigt Bild, Name und Größe. Öffnest du sie, siehst du auf einer Seite, was dazugehört: das Spiel mit Updates und Zusatzinhalten, Installationsdateien, Daten, Bilder und Videos. Spielstände und Trophäen haben eigene Kacheln unter Weiteres.
- **Flüssig und scharf in 4K:** Die App zeichnet jetzt mit dem Grafikchip der PS5. Im Hintergrund erscheint das Bild des Spiels, das du gerade ausgewählt hast.
- **Bilder und Videos einzeln:** Du kannst jede Aufnahme mit Vorschaubild ansehen und einzeln auswählen, getrennt nach eigenen Aufnahmen und Trophäen-Aufnahmen – auch HDR-Aufnahmen.
- **Sicherungen auf einen Blick:** Ist PS5 Cleanup als App installiert, zeigt seine Kachel, von welcher Konsole und von welchem Konto jede Sicherung stammt, wann sie gemacht wurde und wie groß sie ist. ✕ führt direkt zum Zurückholen.
- **Zurückholen ohne Umweg:** Du musst kein Spiel mehr starten und keine Trophäe holen, bevor Spielstände und Trophäen zurückkommen. Was dafür fehlt, legt PS5 Cleanup selbst an. Nur das Konto muss noch auf der PS5 sein.
- **Offene Spiele:** Willst du Spielstände oder Trophäen eines Spiels löschen oder zurückholen, das noch offen ist, sagt PS5 Cleanup das vorher und schließt es selbst.

[Alle Änderungen in 2.0](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/tag/v2.0)

</details>

Ältere Versionen: [alle Versionen](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases)

## Kompatibilität

Version 2.1 wurde auf zwei PS5 Pro (CFI-7121) mit Firmware 13.60 und 14.42 getestet, 2.0 außerdem mit 12.00 und 14.23. Laut euren Rückmeldungen läuft PS5 Cleanup ab Firmware 4.03. Auf Firmware 14.xx ist kstuff nötig, für die App auch ShadowMount+. Firmware über 14.42 ist noch nicht geprüft: Dort schaut PS5 Cleanup nur nach und sichert – Löschen, Zurückholen und Deinstallieren kommen mit einem Update. Deine Konsole und Firmware kannst du im Bereich [Kompatibilität](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility) melden.

## Hilfe bei Problemen

| Was passiert | Was hilft |
|---|---|
| Die Kachel zeigt „PS5 Cleanup nicht gestartet“ | Der ELF-Loader des Jailbreaks (Port 9021) antwortet nicht. Jailbreak neu laden oder `ps5cleanup_v2.1.elf` selbst laden – die App verbindet sich danach von selbst. |
| Der Payload Manager meldet „URL unreachable“ | Auf der PS5 fehlt die Namensauflösung, meist läuft nanoDNS nicht. |
| Ein Eintrag bleibt übrig, weil er „gerade benutzt“ wird | Ein Spiel oder Programm hält die Daten noch fest, oft ein pausiertes Spiel. PS5 neu starten und den Eintrag noch einmal löschen. |
| Playden-Spiele lassen sich nicht löschen | Playden richtet gerade ein Spiel ein. Lass es fertig werden und lösch dann noch einmal. |
| Die Seite im Browser geht nicht auf | Die Adresse steht unten rechts auf der Startseite von PS5 Cleanup (meist Port 9100, sonst der nächste freie bis 9109). Handy oder PC müssen im selben Heimnetz sein. |
| Einige Einträge bleiben „zur Sicherheit, weil ShadowMount noch aktiv war“ | ShadowMount hat nicht rechtzeitig angehalten – das ist kein Fehler. PS5 neu starten, ShadowMount (oder Kraken Mount) nicht laden, noch einmal löschen. |
| Bilder oder Videos bleiben, laut Ergebnisseite ist das kein Fehler | Sony löscht Bilder und Videos nur, solange PS5 Cleanup am Fernseher geöffnet ist – nicht, wenn es nur im Hintergrund läuft (Bedienung im Browser). PS5 Cleanup über die Kachel öffnen und noch einmal löschen. |
| Ein Spielstand bleibt, weil sein Spiel noch offen ist | Das Spiel ganz schließen (auch im Hintergrund) und noch einmal löschen. |
| Etwas anderes hat nicht geklappt | Am Ende eine Rückmeldung mit „Nein, etwas hat nicht geklappt“ schicken – mit dem Protokoll sehe ich, was los war. Oder einen [Fehlerbericht auf GitHub](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues) schreiben. |

## Was das Programm nicht anfasst

Systemsoftware, Laufwerks-Kopplung, Benutzerkonto, Aktivierung, echte Lizenzen, die Sony-Systemanwendungen und die Systemeinstellungen. Es wird nichts installiert und nichts zurückgesetzt. Sonys Datenbanken ändert die PS5-App nur gezielt: die Einträge gelöschter Spielstände, kaputte Zusatzinhalt-Angaben eines Spiels, das du löschst, Kacheln, die ein Tool direkt in Sonys App-Liste eingetragen hat und die du zum Löschen auswählst, sowie die Einträge von Spielen, deren Dateien an Sony vorbei gelöscht wurden. Jede dieser Änderungen wird vorher geprüft und ganz oder gar nicht gemacht.

## Datenschutz

PS5 Cleanup legt auf der PS5 nichts ab außer seiner eigenen Kachel (und der App, wenn du sie kopierst), seinen **Protokollen** (USB-Laufwerk, sonst auf der PS5), einer Merkliste auf dem USB-Laufwerk (welche Programmdateien schon gelesen sind – damit das nächste Nachschauen schneller geht) und deiner Sicherung, wenn du sicherst. Keine Einstellungen. „Deinstallieren“ in der App (mit der ELF allein „Entfernen“ am Ende des Löschens) entfernt das auf der Konsole wieder; Protokolle, Merkliste und Sicherung auf dem USB-Laufwerk bleiben, ebenso eine Sicherung auf der M.2.

<details>
<summary><b>Was dabei ins Netz geht</b> (zum Aufklappen)</summary>

<br>

- **Update-Hinweis:** Beim Start fragt PS5 Cleanup einmal bei GitHub (`api.github.com`) nach der neuesten Version. Gesendet wird nur diese Anfrage – wie beim Öffnen einer Webseite sieht GitHub dabei die Internet-Adresse. Ohne Internet passiert nichts.
- **Update holen:** nur wenn du es in den Optionen auswählst. Dann lädt PS5 Cleanup die neue Version von GitHub und prüft Größe, Prüfsumme und dass es wirklich PS5 Cleanup ist, bevor sie abgelegt wird. Ausgeführt wird sie nicht von selbst; geht etwas schief, bleibt die alte Version unverändert.
- **Bedienung im Browser:** Die Seite kommt von der PS5 selbst und antwortet nur Geräten aus dem Heimnetz. Ins Internet geht dabei nichts, im Browser bleibt nichts außer den Kachelbildern im Zwischenspeicher (höchstens 10 Minuten). Sobald PS5 Cleanup beendet ist, ist auch die Seite weg.
- **Startseite und Namensliste:** Beim Start und beim Wechsel der Sprache holt PS5 Cleanup vom Rückmelde-Server (`feedback.ps5cleanup.workers.dev`) die Hinweise für die Startseite und die aktuelle Liste der Homebrew-Namen. Gesendet werden nur die Anfrage, Versionsangaben und das Sprachkürzel – wie beim Öffnen einer Webseite sieht der Server dabei die Internet-Adresse. Ohne Internet passiert nichts.
- **Rückmeldung:** siehe [Rückmeldungen](#rückmeldungen) – ohne dein „Senden“ geht nichts raus.

</details>

## Rückmeldungen

**Direkt aus der App:** Am Ende (vor „Neu starten“ oder „Beenden“) und in den Optionen unter „Rückmeldung geben“ fragt PS5 Cleanup kurz, ob alles geklappt hat – freiwillig, „Ohne Rückmeldung“ geht immer. Mit Internet sendet die PS5 direkt, ohne Internet zeigt sie einen QR-Code fürs Handy – ohne Konto, ohne PC.

<details>
<summary><b>Was in der Rückmeldung steht</b> (zum Aufklappen)</summary>

<br>

Gesendet werden Version, Fassung (App, ELF oder Browser), Systemsprache (nur das Kürzel), Bau-Stempel, Modellnummer, Firmware, Laufwerks-Kopplung, eingerichtete Jailbreak-Einstiege, angeschlossene Speicher, ShadowMount, Zahlen je Bereich, bei Fehlern kurze Fehlercodes (Schritt, Art des Eintrags, Ort, Code), deine Antwort und – wenn du willst – ein kurzer Text. **Nie dabei: Konten, Passwörter, IP- und MAC-Adressen, Seriennummer.** Das Wichtigste steht auf der Seite rechts unter „Das wird gesendet“; gesendet wird erst mit „Senden“.

**Mit Internet** schickt die PS5 zusätzlich das **bereinigte Protokoll** mit (entfernt sind IP-, E-Mail- und MAC-Adressen, Seriennummern, die Benutzer-Kennung und die Kennung der Konsole im Namen des Sicherungsordners) und die Namen der nachgeladenen Programme, die gerade laufen (nur die Namen, keine Pfade). Das Protokoll enthält Namen von Spielen und Apps und Ordnerpfade deiner Konsole – damit sich ein Fehler nachvollziehen lässt. **Ohne Internet** stehen im QR-Code nur die Angaben und Zahlen, kein Protokoll; gespeichert wird erst, wenn du am Handy auf „Senden“ tippst. Wie bei jedem Webseitenaufruf sieht der Server kurz die Internet-Adresse – sie wird nicht gespeichert. Die Seite läuft bei Cloudflare unter `feedback.ps5cleanup.workers.dev` ([Datenschutz-Hinweis](https://feedback.ps5cleanup.workers.dev/datenschutz)). Auf Wunsch wird deine Rückmeldung gelöscht: Schreib dazu ein Issue auf [GitHub](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues) und nenne ihre Nummer, die nach dem Senden angezeigt wird (oder ungefähr Uhrzeit und Modell).

</details>

Ausführlicher: über [Fehlerberichte](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues) oder die [Diskussionen](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions) (Modell, Firmware und Ergebnis gern im Bereich [Kompatibilität](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility)) – am besten mit dem **Protokoll**. Das geht auch ohne etwas zu löschen: In den Optionen speichert „Protokoll speichern“ es auf das USB-Laufwerk – auch im Testmodus.

<a name="community"></a>
### 🗳️ PS5 Cleanup Community – Deine Meinung zählt!

**Welche PS5 nutzt du?** Hilf mir, PS5 Cleanup für verschiedene Konsolen und Firmware-Versionen zu verbessern!

[**🗳️ Jetzt abstimmen**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/4) · [**💬 Diskussionen & Vorschläge**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions) · [**🎮 Kompatibilität melden**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility)

## Aufbau

<details>
<summary>Ordner im Quellcode (zum Aufklappen)</summary>

<br>

| Ordner | Inhalt |
|---|---|
| `2.1/kern/` | Kern der PS5-App: Schutzliste, Suche, Löschen, Abläufe |
| `2.1/app/` | Oberfläche am Fernseher (ps5-opengl, SDL2, DualSense), Bedienung im Browser (`fern.c`, `fern_seite.html`) und PS5-Anbindung (Sony-Deinstallation, Löschdienst, Spielstand-Liste); `app/ps5app/` baut die freiwillige App (PSCL00001) |
| `2.1/start/` | `ps5cleanup.elf`: Start, eigene Kachel ohne App (PSCL00002), Hintergrundteil für Selbstentfernung und Neustart |
| `2.1/db/` | Prüfung von Sonys Datenbanken (SQLite) |
| `2.1/rueckmeldung/` | Handy-Seite für die Rückmeldung per QR-Code (Cloudflare Worker) |
| `2.1/test/` | Tests am PC |
| `2.1/fremd/` | Anleitung und Skript für die fremden Bibliotheken (PCRE2, cJSON, jxrlib …) |
| `Quellcode/` | die frühere Windows-Fassung 1.0.6 (C#) – nicht mehr weiterentwickelt, die Tests am PC nutzen sie als Vergleich |

</details>

## Lizenz

Die PS5-App (`2.1/`, `ps5cleanup_v2.1.elf`, `PS5Cleanup_App_2.1.zip`) steht unter der GPL-3.0 (oder später) – Copyright (c) 2026 da_Chris86. Der Code der bisherigen Windows-Fassung steht unter MIT. Lizenztext: [LICENSE](LICENSE). Bestandteile anderer Urheber: [HINWEISE_LIZENZEN.txt](docs/HINWEISE_LIZENZEN.txt).

PS5 Cleanup ist kostenlos. Du bekommst es immer umsonst unter https://github.com/xXBneutzerNameXx/PS5-Cleanup – falls du irgendwo dafür bezahlt hast, war das nicht nötig. Geänderte oder selbst gebaute Fassungen dürfen nicht als Fassung von da_Chris86 ausgegeben werden ([LIZENZ_ZUSATZ.txt](docs/LIZENZ_ZUSATZ.txt)).

## Danke an

[drakmor](https://github.com/drakmor) (ftpsrv, ps5-hwinfo), [earthonion](https://github.com/earthonion) (ddd_status), [BlackBearRevived](https://github.com/BlackBearRevived) (ps5-opengl), [OpenGNM](https://github.com/PS4-OpenGNM), John Törnblom (ps5-payload-sdk, ftpsrv), [seregonwar](https://github.com/seregonwar) (zftpd), die Macher von ShadowMountPlus und PS5Upload sowie [Project Nayuki](https://www.nayuki.io/page/qr-code-generator-library) (QR-Code-Bibliothek).

Danke an alle, die mit Protokollen und Rückmeldungen helfen – und für euer Vertrauen in PS5 Cleanup.

Entwickelt von da_Chris86 mit Claude (Anthropic). Unabhängige Code-Prüfung: Claude Code. Idee, Vorgaben und die Tests an der echten Konsole kommen von mir.

**Benutzung auf eigene Gefahr – Gelöschtes ist endgültig weg.** Spielstände, Bilder, Videos und alles andere, was dir wichtig ist, vorher sichern.
Inoffizielles Community-Projekt, keine Verbindung zu Sony. PlayStation und PS5 sind Marken von Sony Interactive Entertainment Inc.
