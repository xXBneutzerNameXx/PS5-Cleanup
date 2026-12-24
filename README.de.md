<div align="center">

<img src="bilder/1.4/banner.jpg" width="100%" alt="PS5 Cleanup – Clean up your PS5, no reinstall, no reset">

🇬🇧 [English](README.md) · 🇩🇪 **Deutsch** · 🇪🇸 [Español](README.es.md) · 🇧🇷 [Português](README.pt.md) · 🇫🇷 [Français](README.fr.md) · 🇮🇹 [Italiano](README.it.md) · 🇸🇦 [العربية](README.ar.md) · 🇷🇺 [Русский](README.ru.md) · 🇵🇱 [Polski](README.pl.md) · 🇹🇷 [Türkçe](README.tr.md)

**Deine PS5 aufräumen wie frisch eingerichtet – ohne Neuinstallation, ohne Zurücksetzen.**

[![Version](https://img.shields.io/github/v/release/xXBneutzerNameXx/PS5-Cleanup?style=for-the-badge&label=Version&color=2f6fdf)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) [![Downloads](https://img.shields.io/github/downloads/xXBneutzerNameXx/PS5-Cleanup/total?style=for-the-badge&label=Downloads&color=1f7a3a)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases) [![Firmware](https://img.shields.io/badge/Firmware-4.03%20%E2%80%93%2013.60-444444?style=for-the-badge)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility) [![Lizenz](https://img.shields.io/badge/Lizenz-GPL--3.0-6e40c9?style=for-the-badge)](LICENSE)

### [⬇️ PS5 Cleanup 1.9 herunterladen](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest)

<sub>Eine Datei reicht: <code>ps5cleanup_v1.9.elf</code>. Freiwillig dazu die App mit eigener Kachel: <code>PS5Cleanup_App_1.9.zip</code>.</sub>

<sub>Läuft auf PS5, PS5 Slim und PS5 Pro mit Firmware 4.03 bis 13.60 – Details unter <a href="#kompatibilität">Kompatibilität</a>.</sub>

</div>

<div align="center">

[Auf einen Blick](#auf-einen-blick) · [So geht's](#so-gehts) · [Rückmeldung](#rückmeldungen) · [Community](#community)

<img src="bilder/1.4/ergebnis.jpg" width="100%" alt="PS5 Cleanup nach dem Nachschauen: was auf der PS5 liegt">

<sub><b>Nach dem Nachschauen:</b> was auf deiner PS5 liegt, nach Bereichen – Spiele, Apps, Spielstände, Trophäen, Bilder &amp; Videos. Nichts wurde verändert.</sub>

</div>

<details>
<summary><b>📸 Mehr Bilder</b> (Auswahl, Alles bereinigen, Fertig – zum Aufklappen)</summary>
<br>

<table>
<tr>
<td width="33%"><img src="bilder/1.1/auswahl.jpg" alt="Auswahl der Einträge in PS5 Cleanup"></td>
<td width="33%"><img src="bilder/1.1/alles-bereinigen.jpg" alt="Alles bereinigen: was je Speicher frei wird"></td>
<td width="33%"><img src="bilder/1.1/fertig.jpg" alt="Fertig-Seite mit Rückmeldung"></td>
</tr>
<tr>
<td><b>Auswahl:</b> jeder Eintrag mit Kachelbild, Speicherort und Größe. Rechts steht, was gelöscht wird und was danach passiert. Angehakt ist vorher nichts.</td>
<td><b>Alles bereinigen:</b> je Speicher, was frei wird – mit klarer Warnung, wenn auch die Spiele auf der M.2 gelöscht werden. Gelöscht wird erst, wenn du LÖSCHEN eintippst.</td>
<td><b>Fertig:</b> was gelöscht wurde, Protokoll auf dem USB-Laufwerk und Rückmeldung per QR-Code.</td>
</tr>
</table>

</details>

> [!WARNING]
> **Sichern & Wiederherstellen ist neu:** bisher auf zwei Konsolen getestet (PS5 Pro, Firmware 12.00 und 13.60), und jede Konsole ist anders eingerichtet. Behalte von wichtigen Spielständen eine zweite Kopie (Sonys eigene Sicherung oder die PS-Plus-Cloud) und verlass dich anfangs nicht allein auf diese Sicherung.
>
> **Firmware 14.xx:** Firmware 14.00 bis 14.22 ist noch nicht getestet: PS5 Cleanup sollte dort jetzt starten, schaut aber nur nach und sichert – Löschen, Zurückholen und Deinstallieren kommen mit einem Update, sobald sie getestet ist. Auf 14.23 und neuer startet PS5 Cleanup noch nicht. Die Unterstützung für 14.23 bis 14.42 kommt mit Version 2.0, die auf einer echten PS5 Pro mit 14.42 getestet wird. Auf 14.00 bis 14.22 werden PS4-Trophäen noch nicht gesichert.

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
| Kacheln, Apps und Spiele trägt Sony selbst aus – keine leeren Kacheln, kein Datenbank-Neuaufbau | Jailbreak-Einstiege und PS4-Spiele sind geschützt. Gelöscht wird erst nach deiner Bestätigung | Eigene Kachel, Bedienung mit dem Controller – oder im Browser am Handy oder PC. Die ELF braucht kein FTP und kein USB-Laufwerk |
| **📦 Ein Block pro App** | **🧪 Testmodus** | **📱 Rückmeldung direkt aus der App** |
| Kachel oben, darunter alles, was dazugehört – zugeordnet nur mit Beleg, geraten wird nie | Die App startet im Testmodus: Sie zeigt alles wie beim echten Löschen und löscht nichts, bis du ihn ausschaltest | Mit Internet direkt von der PS5, sonst per QR-Code mit dem Handy – ohne Konto, ohne Passwörter |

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
- **Playden:** einzelne Steam-Spiele lassen sich gezielt entfernen – Spieldateien, Kachel und Eintrag in Playdens Spieleliste in einem Durchgang, Playden selbst bleibt installiert. Spiele, die nur noch in Playdens Liste stehen, werden ausgetragen. Die Spielstände stehen mit Bild und Namen unter Spielstände, auch von Spielen, die schon weg sind. Playdens eigene Daten sind rot markiert. Playden muss dafür geschlossen sein
- **Am Ende:** Ergebnisseite mit jedem Eintrag – ist alles weg: ✕ Neu starten (empfohlen) oder ○ Beenden; bleibt etwas übrig, steht der Grund direkt darunter: ✕ Noch einmal versuchen, △ Fehler melden oder ○ Beenden

**🔎 Erkennen und zuordnen**

- **Ein Block pro App und Spiel:** Kachel oben, darunter alles, was dazugehört – zugeordnet nur mit Beleg (Kennung, Name oder das Programm der App selbst)
- **Klarnamen und Kachelbilder** in 7 Bereichen: Spiele (PS5, PS4 und PS3-ISO) mit **Update und DLCs einzeln wählbar**, Apps, Spielstände, Trophäen, Bilder & Videos, Sonstiges, Jailbreak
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
   - **ELF:** Jailbreak laden, `ps5cleanup_v1.9.elf` von der [Download-Seite](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) über den Payload-Lader oder den Payload Manager starten.
   - **App (freiwillig):** den Ordner `PSCL00001` aus `PS5Cleanup_App_1.9.zip` nach `/data/homebrew/` auf die PS5 kopieren. ShadowMount+ trägt die Kachel unter Medien ein – danach genügt es, die Kachel anzutippen. Für ein Update die neuere ELF einmal aus dem Hauptordner des USB-Sticks oder über den Payload Manager laden – die App bringt sich selbst auf den neuen Stand.

   Das Protokoll kommt auf ein eingestecktes USB-Laufwerk, sonst auf die PS5 (Ordner `/data/PS5-Cleanup-Logs`). Wer lieber am Handy oder PC bedient, öffnet dort im Browser die Adresse unten auf der Startseite.
2. ✕ = **Nachschauen**, dann in Ruhe ansehen, was gefunden wurde. Die App ist im **Testmodus** und löscht nichts. Stimmt die Liste, den Testmodus in den Optionen ausschalten.
3. ✕ = **Selbst auswählen**: Einträge anhaken, □ = Weiter zum Löschen, auf der Bestätigungsseite ✕ 2 Sekunden halten – oder △ = **Alles bereinigen**: bei Bedarf mit ✕ die M.2 dazuschalten, `LÖSCHEN` eintippen, △ = Bereinigen.
4. Am Ende zeigt die Ergebnisseite jeden Eintrag. Ist alles weg: **✕ Neu starten** (empfohlen) oder **○ Beenden**. Bleibt etwas übrig, steht der Grund darunter: **✕ Noch einmal versuchen** (schaut neu nach und hakt an, was übrig ist), **△ Fehler melden** oder **○ Beenden**. Vor dem Beenden oder Neustart kommt die freiwillige Rückmeldung. Nach dem Neustart den Jailbreak wie gewohnt starten.

**Bequemer über den Payload Manager:** PS5 Cleanup gibt es dort als eigene Quelle – dann musst du die ELF nicht mehr selbst herunterladen und rüberkopieren. Im Payload Manager unter Settings → Manage Sources → Add Source diese Adresse eintragen:  
`https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json`  
PS5 Cleanup erscheint dann mit Symbol in der Liste und lässt sich direkt starten. Neue Versionen bietet der Payload Manager beim nächsten Aktualisieren der Quellen von selbst an. Kommt „URL unreachable“, fehlt auf der PS5 die Namensauflösung, meist weil nanoDNS nicht läuft.

**Zur App:** Kopieren geht per FTP oder Dateimanager. Die App bringt die ELF mit und startet sie selbst über den ELF-Loader des Jailbreaks (Port 9021). Antwortet der ELF-Loader nicht, zeigt die Kachel „PS5 Cleanup nicht gestartet“ – dann die ELF wie gewohnt selbst laden, die App macht danach von selbst weiter. Meldet die Konsole beim Antippen „CE-107750-0“, fehlt das Start-Recht: im FTP-Programm für den Ordner `PSCL00001` samt Inhalt die Rechte auf 777 setzen – oder einmal die ELF laden, sie setzt die Rechte selbst.

> ⚠️ **Kein „Datenbank neu aufbauen“:** Sonys „Datenbank neu aufbauen“ (abgesicherter Modus) löscht selbst installierte **Spiele aus PKG-Dateien (PS4 und PS5)** – sie müssen danach neu installiert werden. Mit PS5 Cleanup ist der Neuaufbau nicht nötig. **Nie** „PS5 zurücksetzen“ oder „Systemsoftware neu installieren“ wählen.
>
> **Bestes Ergebnis:** PS5 neu starten, nur den Jailbreak laden und PS5 Cleanup starten – ohne ShadowMount, Kraken Mount oder andere Payloads aus dem Autoloader. Hält ShadowMount nicht rechtzeitig an, bleibt zur Sicherheit alles unangetastet, was ShadowMount betrifft – das ist kein Fehler, einfach neu starten und noch einmal löschen.

Ausführliche Anleitung: [LIESMICH.txt](docs/LIESMICH.txt)

<details>
<summary><b>✨ Neu in 1.9 – Sichern & Wiederherstellen, zehn Sprachen, Sammelordner aufgeteilt, klare Worte statt „schick das Protokoll“</b> (zum Aufklappen)</summary>

<br>

- **Sichern & Wiederherstellen:** Spielstände, Trophäen, Bilder und Videos, Apps und Homebrews samt ihren Daten und Einstellungen auf das USB-Laufwerk oder die M.2 sichern und gezielt zurückholen – auch nach „Alles bereinigen“. Spiele werden nicht gesichert. Das Touchpad („Backup“) öffnet es von fast jeder Seite aus (nicht während Nachschauen/Löschen und nicht auf der Ergebnisseite) – dieselbe Liste wie beim Bereinigen, mit Kachelbildern und Haken. Zurückholen ergänzt, was fehlt, und ersetzt, was auf der PS5 anders ist; ist es dort neuer, fragt PS5 Cleanup vorher. Trophäen werden nie überschrieben.
- **Genauere Zuordnung:** Viele Dateien und Ordner, die bisher unter „Sonstiges“ standen, gehören jetzt ihrem Programm.
- **„Alles bereinigen“ nur noch mit M.2:** Zum Mitlöschen wird nur noch die M.2 angeboten; erweiterter Speicher und USB-Laufwerk bleiben dabei immer unangetastet.
- **Vier neue Sprachen:** Arabisch, Russisch, Polnisch und Türkisch – zehn insgesamt. Umschalten mit □ auf der Startseite. Arabischer Text läuft von rechts nach links, der Seitenaufbau bleibt wie in den anderen Sprachen. Das Protokoll bleibt Englisch.
- **Sammelordner werden aufgeteilt:** Legt ein Programm Spiele, Spielstände, ROMs oder Sicherungen in Sammelordnern ab, ist jetzt jedes davon ein eigener Eintrag, wo eindeutig ist, was wozu gehört. Die Einstellungen des Programms bleiben ein eigener Eintrag.
- **Klare Worte statt „schick das Protokoll“:** Bleiben Bilder oder Videos, weil PS5 Cleanup nur im Hintergrund lief, oder ein Spielstand, weil sein Spiel noch läuft, sagt die Ergebnisseite jetzt, dass das kein Fehler ist – und was zu tun ist.
- **PS5NAS:** Sein Datenordner (`/data/ps5share`) gehört jetzt zu seiner Kachel; der Passwort-Tresor (Anmeldungen, Schlüssel und gespeicherte Passwörter) wird genannt und rot markiert – nach dem Löschen endgültig weg.

[Alle Änderungen in 1.9](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/tag/v1.9)

</details>

Ältere Versionen: [alle Versionen](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases)

## Kompatibilität

Laut Rückmeldungen der Nutzer läuft PS5 Cleanup auf PS5, PS5 Slim und PS5 Pro mit Firmware 4.03 bis 13.60. Version 1.9 wurde auf zwei PS5 Pro getestet: CFI-7121 mit Firmware 13.60 und CFI-7021 mit Firmware 12.00. Firmware 14.00 bis 14.22 ist noch nicht getestet: PS5 Cleanup sollte dort jetzt starten, schaut aber nur nach und sichert – Löschen, Zurückholen und Deinstallieren kommen mit einem Update, sobald sie getestet ist. Auf 14.23 und neuer startet PS5 Cleanup noch nicht. Die Unterstützung für 14.23 bis 14.42 kommt mit Version 2.0, die auf einer echten PS5 Pro mit 14.42 getestet wird. Auf 14.00 bis 14.22 werden PS4-Trophäen noch nicht gesichert. Deine Konsole und Firmware kannst du im Bereich [Kompatibilität](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility) melden.

## Hilfe bei Problemen

| Was passiert | Was hilft |
|---|---|
| Die Kachel zeigt „PS5 Cleanup nicht gestartet“ | Der ELF-Loader des Jailbreaks (Port 9021) antwortet nicht. Jailbreak neu laden oder `ps5cleanup_v1.9.elf` selbst laden – die App verbindet sich danach von selbst. |
| Der Payload Manager meldet „URL unreachable“ | Auf der PS5 fehlt die Namensauflösung, meist läuft nanoDNS nicht. |
| Ein Eintrag bleibt übrig, weil er „gerade benutzt“ wird | Ein Spiel oder Programm hält die Daten noch fest, oft ein pausiertes Spiel. PS5 neu starten und den Eintrag noch einmal löschen. |
| Playden-Spiele lassen sich nicht löschen | Playden muss dafür geschlossen sein. |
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
| `1.9/kern/` | Kern der PS5-App: Schutzliste, Suche, Löschen, Abläufe |
| `1.9/app/` | Oberfläche am Fernseher (SDL2, DualSense), Bedienung im Browser (`fern.c`, `fern_seite.html`) und PS5-Anbindung (Sony-Deinstallation, Löschdienst, Spielstand-Liste); `app/ps5app/` baut die freiwillige App (PSCL00001) |
| `1.9/start/` | `ps5cleanup.elf`: Start, eigene Kachel ohne App (PSCL00002), Hintergrundteil für Selbstentfernung und Neustart |
| `1.9/db/` | Prüfung von Sonys Datenbanken (SQLite) |
| `1.9/rueckmeldung/` | Handy-Seite für die Rückmeldung per QR-Code (Cloudflare Worker) |
| `1.9/test/` | Tests am PC |
| `1.9/fremd/` | Anleitung und Skript für die fremden Bibliotheken (PCRE2, cJSON) |
| `Quellcode/` | die frühere Windows-Fassung 1.0.6 (C#) – nicht mehr weiterentwickelt, die Tests am PC nutzen sie als Vergleich |

</details>

## Lizenz

Die PS5-App (`1.9/`, `ps5cleanup_v1.9.elf`, `PS5Cleanup_App_1.9.zip`) steht unter der GPL-3.0 (oder später) – Copyright (c) 2026 da_Chris86. Der Code der bisherigen Windows-Fassung steht unter MIT. Lizenztext: [LICENSE](LICENSE). Bestandteile anderer Urheber: [HINWEISE_LIZENZEN.txt](docs/HINWEISE_LIZENZEN.txt).

## Danke an

[drakmor](https://github.com/drakmor) (ftpsrv, ps5-hwinfo), [earthonion](https://github.com/earthonion) (ddd_status), John Törnblom (ps5-payload-sdk, ftpsrv), [seregonwar](https://github.com/seregonwar) (zftpd), die Macher von ShadowMountPlus und PS5Upload sowie [Project Nayuki](https://www.nayuki.io/page/qr-code-generator-library) (QR-Code-Bibliothek).

Danke an alle, die mit Protokollen und Rückmeldungen helfen – und für euer Vertrauen in PS5 Cleanup.

Entwickelt von da_Chris86 mit Claude (Anthropic). Unabhängige Code-Prüfung: Claude Code. Idee, Vorgaben und die Tests an der echten Konsole kommen von mir.

**Benutzung auf eigene Gefahr – Gelöschtes ist endgültig weg.** Spielstände, Bilder, Videos und alles andere, was dir wichtig ist, vorher sichern.
Inoffizielles Community-Projekt, keine Verbindung zu Sony. PlayStation und PS5 sind Marken von Sony Interactive Entertainment Inc.
