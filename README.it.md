<div align="center">

<img src="bilder/1.4/banner.jpg" width="100%" alt="PS5 Cleanup – Pulisci la tua PS5, senza reinstallare né ripristinare">

🇬🇧 [English](README.md) · 🇩🇪 [Deutsch](README.de.md) · 🇪🇸 [Español](README.es.md) · 🇧🇷 [Português](README.pt.md) · 🇫🇷 [Français](README.fr.md) · 🇮🇹 **Italiano**

**Pulisci la tua PS5 come appena configurata – senza reinstallare né ripristinare.**

[![Version](https://img.shields.io/github/v/release/xXBneutzerNameXx/PS5-Cleanup?style=for-the-badge&label=Version&color=2f6fdf)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) [![Downloads](https://img.shields.io/github/downloads/xXBneutzerNameXx/PS5-Cleanup/total?style=for-the-badge&label=Downloads&color=1f7a3a)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases) [![Firmware](https://img.shields.io/badge/Firmware-4.03%20%E2%80%93%2013.60-444444?style=for-the-badge)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility) [![License](https://img.shields.io/badge/License-GPL--3.0-6e40c9?style=for-the-badge)](LICENSE)

### [⬇️ Scarica PS5 Cleanup 1.8](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest)

<sub>Basta un solo file: <code>ps5cleanup_v1.8.elf</code>. Facoltativo: l'app con la sua icona, <code>PS5Cleanup_App_1.8.zip</code>.</sub>

<sub>Funziona su PS5, PS5 Slim e PS5 Pro con firmware da 4.03 a 13.60 – dettagli in <a href="#compatibilità">Compatibilità</a>.</sub>

</div>

<div align="center">

[In breve](#in-breve) · [Istruzioni](#istruzioni) · [Feedback](#feedback) · [Community](#community-it)

<img src="bilder/1.8/ergebnis-it.jpg" width="100%" alt="PS5 Cleanup dopo l'analisi: cosa c'è sulla PS5">

<sub><b>Dopo l'analisi:</b> cosa c'è sulla tua PS5, per area – giochi, app, salvataggi, trofei, screenshot e video. Non è stato modificato nulla.</sub>

</div>

<details>
<summary><b>📸 Altri screenshot</b> (scegliere, pulire tutto, fatto – clicca per espandere)</summary>
<br>

<table>
<tr>
<td width="33%"><img src="bilder/1.1/auswahl-en.jpg" alt="Scegliere le voci in PS5 Cleanup"></td>
<td width="33%"><img src="bilder/1.1/alles-bereinigen-en.jpg" alt="Pulisci tutto: cosa si libera per archivio"></td>
<td width="33%"><img src="bilder/1.1/fertig-en.jpg" alt="Schermata finale con feedback"></td>
</tr>
<tr>
<td><b>Scegliere:</b> ogni voce con l'immagine della sua icona, l'archivio e la dimensione. A destra: cosa verrà eliminato e cosa succede dopo. Prima non è spuntato nulla.</td>
<td><b>Pulisci tutto:</b> cosa si libera per archivio – con un avviso chiaro quando vengono eliminati anche i giochi sull'M.2. Nulla viene eliminato finché non scrivi ELIMINA.</td>
<td><b>Fatto:</b> cosa è stato eliminato, il registro sulla chiavetta USB e il feedback tramite codice QR.</td>
</tr>
</table>

<sub>Gli screenshot mostrano l'app in inglese. L'app funziona in inglese, tedesco, spagnolo, portoghese, francese e italiano; la lingua si cambia nella schermata iniziale.</sub>

</details>

## Che cos'è?

**PS5 Cleanup** riporta una PS5 con jailbreak allo stato di una console appena configurata – senza reinstallare né ripristinare il software di sistema. Funziona **direttamente sulla PS5** (`ps5cleanup_v1.8.elf`, con la sua icona nella schermata principale – facoltativamente come app, senza PC e senza Homebrew Launcher, con il DualSense sulla TV – oppure in un browser sul telefono o sul PC), elenca tutto con nomi leggibili ed elimina solo ciò che scegli – singoli giochi, salvataggi e trofei, oppure tutto in una volta. Disponibile in **inglese, tedesco, spagnolo, portoghese, francese e italiano** (si avvia nella lingua di sistema della tua PS5 se è una di queste, altrimenti in inglese; Quadrato nella schermata iniziale cambia la lingua).

## In breve

| 🧹 Pulito | 🛡️ Sicuro | 🎮 Sulla TV o in un browser |
|---|---|---|
| Icone, app e giochi vengono rimossi da Sony stessa – niente icone vuote, nessuna ricostruzione del database | I punti di ingresso del jailbreak e i giochi PS4 sono protetti. Nulla viene eliminato senza la tua conferma | La sua icona nella schermata principale, comandata con il controller – oppure in un browser sul telefono o sul PC. L'ELF non ha bisogno di FTP né di chiavetta USB |
| **📦 Un blocco per app** | **🧪 Modalità test** | **📱 Feedback direttamente dall'app** |
| L'icona in alto, sotto tutto ciò che le appartiene – assegnato solo con prove, non si tira mai a indovinare | L'app si avvia in modalità test: mostra tutto come per una vera eliminazione e non elimina nulla finché non la disattivi | Inviato direttamente dalla PS5 con internet, altrimenti tramite codice QR sul telefono – niente account, niente password |

<details>
<summary><b>📋 Tutte le funzioni in dettaglio</b> (clicca per espandere)</summary>

<br>

**🎮 Comandi**

- Comando con il DualSense sulla TV o in un browser sul telefono o sul PC (rete domestica, senza accesso)
- Panoramica con modello, firmware, punti di ingresso del jailbreak, associazione dell'unità disco e spazio libero
- Dimensione di ogni voce mostrata nell'elenco
- Facoltativamente come app con la sua icona in Contenuti multimediali (con ShadowMount+) – basta toccare l'icona: l'app porta con sé l'ELF e lo avvia da sola, c'è sempre una sola icona
- Disinstalla nell'app (Opzioni) rimuove PS5 Cleanup con l'icona, l'app e i registri sulla console – i registri sulla chiavetta USB restano
- Inglese, tedesco, spagnolo, portoghese, francese e italiano – Quadrato nella schermata iniziale cambia la lingua
- Registro in qualsiasi momento nelle Opzioni («Salva registro»), salvato anche da solo come file durante l'eliminazione
- Come sorgente propria nel Payload Manager: Settings → Manage Sources → Add Source, poi `https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json` – le nuove versioni arrivano lì da sole (idea e modello: Strongt1me)

**🧹 Eliminazione pulita**

- Basta un solo passaggio – prima di eliminare, i programmi caricati in sottofondo vengono chiusi; il jailbreak, nanoDNS, il Payload Manager e i server FTP continuano a girare, a meno che non siano proprio loro scelti per l'eliminazione
- Icone rimosse tramite il servizio di disinstallazione di Sony, screenshot e video tramite il servizio di eliminazione di Sony, salvataggi insieme alla loro voce nell'elenco dei salvataggi
- Ogni gioco e ogni file sull'M.2 elencato singolarmente (le cartelle restano)
- Giochi ShadowMount: solo icona oppure gioco + icona, ShadowMount+ viene prima fermato in modo pulito
- Playden: si possono rimuovere singoli giochi Steam – file del gioco, icona e voce nell'elenco dei giochi di Playden in un passaggio, Playden stesso resta installato. I giochi rimasti solo nell'elenco di Playden vengono tolti da lì. I loro salvataggi sono mostrati con immagine e nome sotto Salvataggi, anche per giochi già rimossi. I dati di Playden stesso sono in rosso. Per questo Playden deve essere chiuso
- Alla fine: schermata dei risultati con ogni voce – se resta qualcosa, il motivo compare subito sotto; poi riavvia (consigliato) o esci

**🔎 Riconoscere e assegnare**

- Un blocco per app e per gioco (l'icona in alto, sotto tutto ciò che le appartiene, assegnato solo con prove – ID, nome o il programma stesso dell'app)
- Nomi leggibili e immagini delle icone in 7 aree, giochi (PS5, PS4 e ISO PS3) con aggiornamento e ogni DLC selezionabili separatamente
- App homebrew sconosciute: le loro cartelle vengono trovate dai loro file di programma – ciò che è solo presunto non viene mai spuntato automaticamente

**🛡️ Sicurezza**

- Riconoscimento e protezione del jailbreak (YouTube/Y2JB, Netflix 'N Hack, giochi Lua, jailbreak tramite salvataggio PS2, PS5 LiteJB, jailbreak WebKit offline)
- Analizzare e spuntare non elimina nulla – nulla viene eliminato finché non confermi (Scelgo io: tieni premuto ✕ per 2 secondi, Pulisci tutto: scrivi `ELIMINA`)
- Modalità test all'avvio: guardare tutto, non eliminare nulla – si disattiva nelle Opzioni

</details>

## Requisiti

- PS5 con jailbreak e un caricatore di payload o il Payload Manager
- Per l'ELF: non servono PC, FTP né chiavetta USB
- Per il controllo dal browser: un telefono o un PC nella stessa rete domestica della PS5
- Solo per l'app (facoltativo): ShadowMount+, e copiare una volta la cartella dell'app sulla PS5 via FTP o con un gestore di file

## Istruzioni

1. **Avvio – due modi:**
   - **ELF:** carica il tuo jailbreak, avvia `ps5cleanup_v1.8.elf` dalle [release](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) con il tuo caricatore di payload o il Payload Manager.
   - **App (facoltativo):** copia la cartella `PSCL00001` da `PS5Cleanup_App_1.8.zip` in `/data/homebrew/` sulla tua PS5. ShadowMount+ aggiunge l'icona in Contenuti multimediali – dopo basta toccare l'icona. Per aggiornare, carica una volta l'ELF più recente dalla cartella principale di una chiavetta USB o tramite il Payload Manager – l'app si aggiorna da sola.

   Il registro va su una chiavetta USB collegata, altrimenti sulla PS5 (cartella `/data/PS5-Cleanup-Logs`). Per usare invece il telefono o il PC, apri in un browser l'indirizzo mostrato in basso nella schermata iniziale.
2. *Analizza* e guarda cosa è stato trovato. L'app è in **modalità test** e non elimina nulla. Se l'elenco va bene, disattiva la modalità test nelle Opzioni.
3. ✕ = *Scelgo io*: spunta le voci, □ = Continua per eliminare, tieni premuto ✕ per 2 secondi per confermare – oppure △ = *Pulisci tutto*: scegli gli archivi, scrivi `ELIMINA`.
4. Alla fine la schermata dei risultati mostra ogni voce, e ciò che resta con il motivo. Poi ✕ *Riavvia* (consigliato) o ○ *Esci* – prima arriva la richiesta di feedback facoltativa. Poi avvia il tuo jailbreak come al solito.

**Più semplice con il Payload Manager:** PS5 Cleanup è disponibile lì come sorgente propria – non serve scaricare l'ELF e copiarlo tu. Nel Payload Manager vai su Settings → Manage Sources → Add Source e inserisci questo indirizzo:  
`https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json`  
PS5 Cleanup compare allora nell'elenco con la sua icona e si può avviare subito. Le nuove versioni vengono proposte da sole al prossimo aggiornamento delle sorgenti. Se compare «URL unreachable», sulla PS5 manca la risoluzione dei nomi, di solito perché nanoDNS non è in esecuzione.

**Sull'app:** copiala via FTP o con un gestore di file. L'app porta con sé l'ELF e lo avvia da sola tramite il caricatore di ELF del jailbreak (porta 9021). Se il caricatore non risponde, l'icona mostra «PS5 Cleanup non avviato» – carica allora l'ELF tu come al solito, l'app continua da sola.

> [!WARNING]
> **Niente «Ricostruisci database»:** la ricostruzione di Sony (modalità provvisoria) elimina i giochi che hai installato tu da **file PKG (PS4 e PS5)** – dopo vanno installati di nuovo. Con PS5 Cleanup non serve. Non scegliere **mai** «Ripristina la PS5» né «Reinstalla il software di sistema».
>
> **Risultato migliore:** riavvia la PS5, carica solo il tuo jailbreak e avvia PS5 Cleanup – senza ShadowMount, Kraken Mount o altri payload del tuo autoloader. Se ShadowMount non si ferma in tempo, tutto ciò che riguarda ShadowMount resta intatto per sicurezza – non è un errore, riavvia ed elimina di nuovo.

Guida completa: [LEGGIMI.txt](docs/LEGGIMI.txt)

<details>
<summary><b>✨ Novità della 1.8 – vecchi giochi bloccati ripuliti, giochi aperti chiusi prima, i backport vanno via con il loro gioco</b> (clicca per espandere)</summary>

<br>

- **Nuovo:** un gioco o un'app ancora aperto viene chiuso prima di essere eliminato; un aggiornamento di sistema scaricato viene rilevato (PS5 Cleanup avvisa e indica il modo di Sony per eliminarlo); i residui senza nome ricevono il nome dall'elenco ufficiale dei giochi o dai cataloghi di ProsperoStore e JobeesLair; il riquadro «Novità in …» arriva aggiornato dal server; i file di programma che un'app mette altrove compaiono con quell'app.
- **Migliorato:** il browser appare come la TV; i vecchi residui dicono da quando sono lì; nexHEN e HyperHEN restano attivi durante l'eliminazione; l'elenco di avvio dell'autoloader è in Altro; se ShadowMount non si ferma in tempo, la fine dice chiaramente che non è un errore e cosa fare (#1468); con ps4mount, il registro dice passo per passo cosa fare quando PS5 Cleanup gira come app (#1637); la lettura dei programmi si ferma dopo 60 secondi su una memoria lenta (#1391); il motivo di ciò che resta compare per intero alla voce; klogsrv resta attivo durante l'eliminazione.
- **Corretto:** spegnimento improvviso della PS5 uscendo dall'ELF, tornandoci e uscendo di nuovo (dalla 1.1); vecchi giochi registrati come acquisto in un altro gioco restavano bloccati (#1443); un backport restava dopo l'eliminazione del suo gioco – ora va via con il suo gioco; cartelle con file di aggiornamento rimasti contavano come gioco; cartelle di strumenti e raccolte a volte venivano assegnate a un gioco (#1363, #1372); con una cartella del gioco vuota lasciata da Sony, PS5 Cleanup non aspetta più 5 minuti per gioco (#1498, #1277); restavano giochi PS4 e PS5 il cui numero era anche nella tabella dei contenuti aggiuntivi di Sony – ora l'icona viene tolta (#1585, #1670); un'icona restava con «il gioco è in esecuzione» anche se il gioco era chiuso (#1736); uno store restava con «Device busy» quando PS5 Cleanup girava come app (#1630, #1647, #1368).

[Tutte le modifiche della 1.8](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/tag/v1.8)

</details>

Versioni precedenti: [tutte le release](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases)

## Compatibilità

Secondo i feedback degli utenti, PS5 Cleanup funziona su PS5, PS5 Slim e PS5 Pro con firmware da 4.03 a 13.60. È sviluppato e testato su una PS5 Pro (CFI-7021) con firmware 12.00 e su una seconda PS5 Pro (CFI-7121) con firmware 13.60. Puoi segnalare la tua console e il tuo firmware in [Compatibility](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility).

## Risoluzione dei problemi

| Cosa succede | Cosa aiuta |
|---|---|
| L'icona mostra «PS5 Cleanup non avviato» | Il caricatore di ELF del jailbreak (porta 9021) non risponde. Ricarica il jailbreak o carica tu `ps5cleanup_v1.8.elf` – l'app poi si collega da sola. |
| Il Payload Manager dice «URL unreachable» | Sulla PS5 manca la risoluzione dei nomi, di solito perché nanoDNS non è in esecuzione. |
| Una voce resta perché è «in uso» | Un gioco o un programma tiene ancora i dati, spesso un gioco sospeso. Riavvia la PS5 ed elimina di nuovo la voce. |
| I giochi di Playden non si possono eliminare | Per questo Playden deve essere chiuso. |
| La pagina del browser non si apre | L'indirizzo è mostrato in basso nella schermata iniziale di PS5 Cleanup (di solito la porta 9100, altrimenti la successiva libera fino a 9109). Il telefono o il PC deve essere nella stessa rete domestica. |
| Alcune voci restano «per sicurezza perché ShadowMount era ancora attivo» | ShadowMount non si è fermato in tempo – non è un errore. Riavvia la PS5, non caricare ShadowMount (né Kraken Mount), elimina di nuovo. |
| Qualcos'altro non ha funzionato | Invia un feedback con 👎 alla fine – il registro mi mostra cosa è successo. Oppure apri una [issue](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues). |

## Cosa il programma non tocca

Il software di sistema, l'associazione dell'unità disco, l'account utente, l'attivazione e le licenze vere, le app di sistema di Sony. Non viene installato né ripristinato nulla. L'app per la PS5 modifica i database di Sony solo in modo mirato: le voci dei salvataggi eliminati, le informazioni rotte sui contenuti aggiuntivi di un gioco che elimini e le icone che uno strumento ha inserito direttamente nell'elenco delle app di Sony e che scegli di eliminare. Ognuna di queste modifiche viene prima controllata e fatta del tutto o per niente.

## Privacy

PS5 Cleanup non tiene nulla sulla PS5 tranne la sua icona (e l'app, se la copi) e i suoi **registri** (chiavetta USB, altrimenti sulla PS5) – nessuna impostazione, nessun elenco, nulla di memorizzato tra due avvii. «Disinstalla» nell'app (con il solo ELF, «Rimuovi» alla fine dell'eliminazione) rimuove di nuovo tutto; i registri sulla chiavetta USB restano.

<details>
<summary><b>Cosa passa per la rete</b> (clicca per espandere)</summary>

<br>

- **Avviso di aggiornamento:** all'avvio PS5 Cleanup chiede una volta a GitHub (`api.github.com`) qual è l'ultima versione. Viene inviata solo questa richiesta – come aprendo qualsiasi sito web, GitHub vede l'indirizzo internet. Senza internet non succede nulla.
- **Scarica aggiornamento:** solo se lo scegli nelle Opzioni. Allora PS5 Cleanup scarica la nuova versione da GitHub e ne controlla dimensione, somma di controllo e che sia davvero PS5 Cleanup prima di salvarla. Non viene avviata automaticamente; se qualcosa va storto, la vecchia versione resta invariata.
- **Controllo dal browser:** la pagina viene dalla PS5 stessa e risponde solo ai dispositivi della rete domestica. Nulla va su internet; nel browser non resta nulla tranne le immagini delle icone nella sua cache (al massimo 10 minuti). Una volta chiuso PS5 Cleanup, sparisce anche la pagina.
- **Feedback:** vedi [Feedback](#feedback) – nulla parte senza il tuo invio.

</details>

## Feedback

**Direttamente dall'app:** alla fine (prima del riavvio o dell'uscita) e nelle Opzioni sotto «Lascia un feedback», PS5 Cleanup chiede brevemente se tutto ha funzionato – facoltativo, puoi sempre andare avanti senza feedback. Con internet la PS5 lo invia direttamente, senza internet mostra un codice QR per il telefono – niente account, niente PC.

<details>
<summary><b>Cosa contiene il feedback</b> (clicca per espandere)</summary>

<br>

Contiene versione, edizione (app, ELF o browser), lingua di sistema (solo il codice), data di compilazione, numero di modello, firmware, associazione dell'unità, punti di ingresso del jailbreak, archivi collegati, ShadowMount, numeri per area, in caso di errori brevi codici di errore (passaggio, tipo di voce, posizione, codice), la tua risposta e – se vuoi – una breve nota. **Mai inclusi: account, password, indirizzi IP e MAC, numero di serie.** L'essenziale è mostrato a destra della schermata; nulla parte finché non scegli di inviare.

**Con internet** la PS5 invia anche il **registro ripulito** (indirizzi IP, e-mail e MAC, numeri di serie e ID utente rimossi). Contiene nomi di giochi e app e percorsi di cartelle della tua console – così un errore si può ricostruire. **Senza internet** il codice QR contiene solo le informazioni e i numeri, nessun registro; non viene salvato nulla finché non invii dal telefono. Come per ogni visita a un sito web, il server vede per un attimo l'indirizzo internet – non viene salvato. La pagina gira su Cloudflare all'indirizzo `feedback.ps5cleanup.workers.dev` ([informativa sulla privacy](https://feedback.ps5cleanup.workers.dev/datenschutz?l=en)). Su richiesta il tuo feedback viene cancellato: apri una issue su [GitHub](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues) e indica il suo numero, mostrato dopo l'invio (o più o meno l'ora e il modello).

</details>

Più dettagli: tramite le [issues](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues), le [Discussions](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions) (modello, firmware e risultato in [Compatibility](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility)) o su psxtools.de – meglio con il **registro**. Funziona anche senza eliminare nulla: nelle Opzioni, «Salva registro» lo salva sulla chiavetta USB – anche in modalità test.

<a name="community-it"></a>
### 🗳️ Community PS5 Cleanup – il tuo feedback conta!

**Quale PS5 hai?** Aiutami a migliorare PS5 Cleanup sui diversi modelli di console e versioni del firmware!

[**🗳️ Vota nel sondaggio**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/4) · [**💬 Partecipa alle discussioni**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions) · [**🎮 Segnala la compatibilità**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility)

## Licenza e ringraziamenti

L'app per la PS5 (`1.8/`, `ps5cleanup_v1.8.elf`, `PS5Cleanup_App_1.8.zip`) è distribuita sotto GPL-3.0 o successiva (c) 2026 da_Chris86; il codice della vecchia versione per Windows è sotto MIT – testo della licenza: [LICENSE](LICENSE), componenti di terzi: [HINWEISE_LIZENZEN.txt](docs/HINWEISE_LIZENZEN.txt).

Grazie a [drakmor](https://github.com/drakmor) (ftpsrv, ps5-hwinfo), [earthonion](https://github.com/earthonion) (ddd_status), John Törnblom (ps5-payload-sdk, ftpsrv), [seregonwar](https://github.com/seregonwar) (zftpd), agli autori di ShadowMountPlus e PS5Upload e a [Project Nayuki](https://www.nayuki.io/page/qr-code-generator-library) (libreria per codici QR).

Grazie a tutti quelli che aiutano con registri e feedback – e per la vostra fiducia in PS5 Cleanup.

Sviluppato da da_Chris86 con Claude (Anthropic). Revisione del codice indipendente: Claude Code. Idea, requisiti e test sulla vera console di da_Chris86.

**Uso a tuo rischio – ciò che viene eliminato è perso per sempre.** Prima fai una copia di salvataggi, immagini, video e di tutto ciò che per te è importante. Progetto comunitario non ufficiale, senza legami con Sony. PlayStation e PS5 sono marchi di Sony Interactive Entertainment Inc.
