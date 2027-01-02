<div align="center">

<img src="bilder/1.4/banner.jpg" width="100%" alt="PS5 Cleanup – Pulisci la tua PS5, senza reinstallare né ripristinare">

🇬🇧 [English](README.md) · 🇩🇪 [Deutsch](README.de.md) · 🇪🇸 [Español](README.es.md) · 🇧🇷 [Português](README.pt.md) · 🇫🇷 [Français](README.fr.md) · 🇮🇹 **Italiano** · 🇸🇦 [العربية](README.ar.md) · 🇷🇺 [Русский](README.ru.md) · 🇵🇱 [Polski](README.pl.md) · 🇹🇷 [Türkçe](README.tr.md)

**Pulisci la tua PS5 come appena configurata – senza reinstallare né ripristinare.**

[![Version](https://img.shields.io/github/v/release/xXBneutzerNameXx/PS5-Cleanup?style=for-the-badge&label=Version&color=2f6fdf)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) [![Downloads](https://img.shields.io/github/downloads/xXBneutzerNameXx/PS5-Cleanup/total?style=for-the-badge&label=Downloads&color=1f7a3a)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases) [![Firmware](https://img.shields.io/badge/Firmware-4.03%20%E2%80%93%2014.42-444444?style=for-the-badge)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility) [![License](https://img.shields.io/badge/License-GPL--3.0-6e40c9?style=for-the-badge)](LICENSE)

### [⬇️ Scarica PS5 Cleanup 2.1](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest)

<sub>Basta un solo file: <code>ps5cleanup_v2.1.elf</code>. Facoltativo: l'app con la sua icona, <code>PS5Cleanup_App_2.1.zip</code>.</sub>

<sub>Funziona su PS5, PS5 Slim e PS5 Pro con firmware da 4.03 a 14.42 – dettagli in <a href="#compatibilità">Compatibilità</a>.</sub>

</div>

> [!IMPORTANT]
> **La 2.1 è stata migliorata il 2 gennaio 2027.** Se hai scaricato la 2.1 prima delle 22:00 (ora tedesca), scaricala di nuovo, per favore. PS5 Cleanup non può proporti da solo il nuovo file, perché il numero di versione resta lo stesso.
> - Eliminare molte immagini e molti video in una volta è molto più veloce e richiede molta meno memoria.
> - Una cartella vuota che la PS5 libera solo dopo un riavvio non viene più segnalata come errore (#4365).
> - Vengono riconosciute nuove app. Se due app condividono una cartella e ne elimini solo una, la cartella resta.

<div align="center">

[In breve](#in-breve) · [Istruzioni](#istruzioni) · [Feedback](#feedback) · [Community](#community-it)

<img src="bilder/2.0/ergebnis-en.jpg" width="100%" alt="PS5 Cleanup dopo l'analisi: cosa c'è sulla PS5">

<sub><b>Dopo l'analisi:</b> cosa c'è sulla tua PS5 – Giochi, Media e Altro. Non è stato modificato nulla.</sub>

</div>

<details>
<summary><b>📸 Altri screenshot</b> (selezione, icona aperta, backup e ripristino – clicca per espandere)</summary>
<br>

<table>
<tr>
<td width="33%"><img src="bilder/2.0/kacheln-en.jpg" alt="PS5 Cleanup 2.0 – Selezione"></td>
<td width="33%"><img src="bilder/2.0/geoeffnet-en.jpg" alt="PS5 Cleanup 2.0 – Icona aperta"></td>
<td width="33%"><img src="bilder/2.0/backup-en.jpg" alt="PS5 Cleanup 2.0 – Backup e ripristino"></td>
</tr>
<tr>
<td><b>Selezione:</b> ogni gioco e ogni app è un'icona con immagine, nome e dimensione. Prima non è spuntato nulla.</td>
<td><b>Icona aperta:</b> tutto ciò che le appartiene in una sola pagina. A sinistra: cosa verrà eliminato e cosa succede dopo.</td>
<td><b>Backup e ripristino:</b> salva salvataggi, trofei, immagini, video e app e ripristina esattamente ciò che vuoi.</td>
</tr>
</table>

<sub>Gli screenshot mostrano l'app in inglese. L'app funziona in inglese, tedesco, spagnolo, portoghese, francese, italiano, arabo, russo, polacco e turco; la lingua si cambia nella schermata iniziale.</sub>

</details>

> [!WARNING]
> **Non scegliere mai «Ricostruisci database»:** Sony elimina così i giochi che hai installato tu da file PKG (PS4 e PS5).
>
> <details>
> <summary><b>Da leggere prima di iniziare</b></summary>
>
> **Risultato migliore:** riavvia la PS5, carica il tuo jailbreak e avvia PS5 Cleanup. PS5 Cleanup chiude da solo i programmi in esecuzione prima di eliminare.
>
> **Backup e ripristino:** tieni una seconda copia dei salvataggi importanti (il backup di Sony o il cloud di PS Plus) e non affidarti solo a questo backup.
>
> **Menu di riparazione di Sony:** con PS5 Cleanup non ti serve «Ricostruisci database». Non scegliere mai nemmeno «Ripristina la PS5» o «Reinstalla il software di sistema».
>
> </details>

## Che cos'è?

**PS5 Cleanup** riporta una PS5 con jailbreak allo stato di una console appena configurata – senza reinstallare né ripristinare il software di sistema. Funziona **direttamente sulla PS5** (`ps5cleanup_v2.1.elf`, con la sua icona nella schermata Home – facoltativamente come app, senza PC e senza Homebrew Launcher, con il DualSense sulla TV – oppure in un browser sul telefono o sul PC), elenca tutto con nomi leggibili ed elimina solo ciò che scegli – singoli giochi, salvataggi e trofei, oppure tutto in una volta. Disponibile in **inglese, tedesco, spagnolo, portoghese, francese, italiano, arabo, russo, polacco e turco** (si avvia nella lingua di sistema della tua PS5 se è una di queste, altrimenti in inglese; Quadrato nella schermata iniziale cambia la lingua). Due modi per fare pulizia: **Scelgo io** (spuntare singole voci) oppure **Pulisci tutto** (tutto ciò che è sull'SSD interno in una volta; l'M.2 lo aggiungi tu, la memoria estesa e le unità USB restano sempre intatte). Il software di sistema, l'associazione dell'unità disco, l'account e le licenze vere non vengono mai toccati, e l'area Jailbreak resta sempre. All'avvio la **modalità test** è attiva: puoi guardare tutto, non viene eliminato nulla.

## In breve

| 🧹 Pulito | 🛡️ Sicuro | 🎮 Sulla TV o in un browser |
|---|---|---|
| Icone, app e giochi vengono rimossi da Sony stessa – niente icone vuote, nessuna ricostruzione del database | Il software di sistema, gli account e le licenze autentiche non vengono mai toccati. I giochi vengono eliminati solo se li selezioni o usi «Pulisci tutto». Nulla viene eliminato senza la tua conferma | Icona propria nella schermata Home, si usa con il controller – oppure in un browser sul telefono o sul PC. L'ELF non ha bisogno né di FTP né di un'unità USB |
| **📦 Un'icona per gioco e app** | **🧪 Modalità test** | **📱 Feedback direttamente dall'app** |
| Aprendola vedi tutto ciò che le appartiene – assegnato solo con prove, non si tira mai a indovinare | L'app si avvia in modalità test: mostra tutto come per una vera eliminazione e non elimina nulla finché non la disattivi | Inviato direttamente dalla PS5 con internet, altrimenti tramite codice QR sul telefono – niente account, niente password |

<details>
<summary><b>📋 Tutte le funzioni in dettaglio</b> (clicca per espandere)</summary>

<br>

**🎮 Comandi**

- Icona propria nella schermata Home, comando con il DualSense sulla TV – senza PC e senza Homebrew Launcher
- Controllo dal browser sul telefono o sul PC, nella rete domestica, senza login – la stessa app; per eliminare, invece di tenere premuto ✕ spunti «Ho controllato cosa verrà eliminato» e clicchi «Elimina ora»
- Panoramica a colpo d'occhio: modello, firmware, punti di ingresso del jailbreak configurati, associazione dell'unità disco e spazio libero
- Dimensione di ogni voce direttamente nell'elenco (calcolata in background)
- Facoltativamente come app con la sua icona in Contenuti multimediali (con ShadowMount+) – basta toccare l'icona: l'app porta con sé l'ELF e lo avvia da sola, c'è sempre una sola icona
- Disinstalla nell'app (Opzioni) rimuove PS5 Cleanup con l'icona, l'app e i registri sulla console – i registri sull'unità USB restano
- Inglese, tedesco, spagnolo, portoghese, francese, italiano, arabo, russo, polacco e turco – PS5 Cleanup si avvia nella lingua di sistema della tua PS5 se è una di queste, altrimenti in inglese; Quadrato nella schermata iniziale cambia la lingua
- Registro in qualsiasi momento nelle Opzioni («Salva registro»); inoltre PS5 Cleanup lo salva da solo come file – con un'unità USB subito all'avvio, altrimenti al più tardi prima dell'eliminazione, sulla memoria interna o sull'M.2
- Come sorgente propria nel Payload Manager: Settings → Manage Sources → Add Source, poi `https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json` – le nuove versioni arrivano lì da sole (idea e modello: Strongt1me)

**🧹 Eliminazione pulita**

- Basta un solo passaggio – prima di eliminare, i programmi caricati in sottofondo vengono chiusi; il jailbreak, nanoDNS, il Payload Manager e i server FTP continuano a girare, a meno che non siano proprio loro quelli selezionati per l'eliminazione
- Icone rimosse in modo pulito tramite il servizio di disinstallazione di Sony stessa, immagini e video tramite il servizio di eliminazione di Sony, salvataggi insieme alla loro voce nell'elenco dei salvataggi di Sony
- Ogni gioco e ogni file sull'M.2 elencato singolarmente – le cartelle stesse restano, e per l'M.2 c'è una conferma a parte
- Giochi ShadowMount: solo icona oppure gioco + icona, ShadowMount+ viene prima fermato in modo pulito
- Playden: si possono rimuovere singoli giochi di Steam, GOG, Epic ed EA e quelli importati – file del gioco, icona e voce nell'elenco dei giochi di Playden in un passaggio, Playden stesso resta installato. I giochi rimasti solo nell'elenco di Playden vengono tolti da lì. I loro salvataggi sono mostrati con immagine e nome sotto Dati salvati, anche per giochi già rimossi. I dati di Playden stesso sono segnati in rosso. Se Playden è aperto, PS5 Cleanup lo chiude prima
- Alla fine: schermata dei risultati con ogni voce – se è stato eliminato tutto: ✕ Riavvia (consigliato) o ○ Esci; se resta qualcosa, il motivo compare subito sotto: ✕ Riprova, △ Segnala un problema o ○ Esci

**🔎 Riconoscere e assegnare**

- Un blocco per app e per gioco (l'icona in alto, sotto tutto ciò che le appartiene, assegnato solo con prove – ID, nome o il programma stesso dell'app)
- Nomi leggibili e immagini in tre schede: Giochi (PS5, PS4 e ISO PS3) con aggiornamenti e ogni DLC selezionabili separatamente, Media (app e programmi) e Altro (salvataggi, trofei, altro, jailbreak)
- App homebrew sconosciute: le loro cartelle vengono trovate dai loro file di programma – ciò che è solo presunto non viene mai spuntato automaticamente
- Le cartelle di raccolta come games, saves, roms o backups nella cartella dati di un programma vengono suddivise quando è chiaro cosa appartiene a cosa: ogni gioco, salvataggio o backup diventa una voce a sé

**🛡️ Sicurezza**

- Protezione del jailbreak: YouTube (Y2JB), Netflix ('N Hack), giochi Lua, jailbreak tramite salvataggio PS2, jailbreak Ren'Py (yarpe), PS5 LiteJB e un jailbreak WebKit salvato offline vengono riconosciuti e mai spuntati automaticamente; se li spunti o li elimini compare un avviso chiaro
- Analizzare e spuntare non elimina nulla – nulla viene eliminato finché non confermi (Scelgo io: tieni premuto ✕ per 2 secondi, Pulisci tutto: scrivi `ELIMINA`)
- Modalità test all'avvio: guardare tutto, non eliminare nulla – si disattiva nelle Opzioni; il backup funziona anche in modalità test, il ripristino solo dopo averla disattivata

</details>

## Requisiti

- PS5 con jailbreak e un caricatore di payload o il Payload Manager
- Per l'ELF: non servono PC, FTP né unità USB
- Per il controllo dal browser: un telefono o un PC nella stessa rete domestica della PS5
- Solo per l'app (facoltativo): ShadowMount+, e copiare una volta la cartella dell'app sulla PS5 via FTP o con un gestore di file

## Istruzioni

1. **Avvio – due modi:**
   - **ELF:** carica il tuo jailbreak, avvia `ps5cleanup_v2.1.elf` dalle [release](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) con il tuo caricatore di payload o il Payload Manager.
   - **App (facoltativo):** copia la cartella `PSCL00001` da `PS5Cleanup_App_2.1.zip` in `/data/homebrew/` sulla tua PS5. ShadowMount+ aggiunge l'icona in Contenuti multimediali – dopo basta toccare l'icona. Per aggiornare, carica una volta l'ELF più recente dalla cartella principale di una chiavetta USB o tramite il Payload Manager – l'app si aggiorna da sola.

   Il registro va su un'unità USB collegata, altrimenti sulla PS5 (cartella `/data/PS5-Cleanup-Logs`). Per usare invece il telefono o il PC, apri in un browser l'indirizzo mostrato in basso nella schermata iniziale.
2. ✕ = *Analizza*, poi guarda con calma cosa è stato trovato. L'app è in **modalità test** e non elimina nulla. Se l'elenco va bene, disattiva la modalità test nelle Opzioni.
3. ✕ = *Scelgo io*: apri un'icona con ✕ e spunta ciò che deve andare via, □ = Continua per eliminare, nella schermata di conferma tieni premuto ✕ per 2 secondi – oppure △ = *Pulisci tutto*: se vuoi aggiungi l'M.2 con ✕, scrivi `ELIMINA`, △ = Pulisci.
4. Alla fine la schermata dei risultati mostra ogni voce. Se è stato eliminato tutto: ✕ *Riavvia* (consigliato) o ○ *Esci*. Se resta qualcosa, il motivo compare sotto: ✕ *Riprova* (analizza di nuovo e spunta ciò che è rimasto), △ *Segnala un problema* o ○ *Esci*. Prima di uscire o riavviare arriva la richiesta di feedback facoltativa. Poi avvia il tuo jailbreak come al solito.

**Più semplice con il Payload Manager:** PS5 Cleanup è disponibile lì come sorgente propria – non serve scaricare l'ELF e copiarlo tu. Nel Payload Manager vai su Settings → Manage Sources → Add Source e inserisci questo indirizzo:  
`https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json`  
PS5 Cleanup compare allora nell'elenco con la sua icona e si può avviare subito. Le nuove versioni vengono proposte da sole al prossimo aggiornamento delle sorgenti. Se compare «URL unreachable», sulla PS5 manca la risoluzione dei nomi, di solito perché nanoDNS non è in esecuzione.

**Sull'app:** copiala via FTP o con un gestore di file. L'app porta con sé l'ELF e lo avvia da sola tramite il caricatore di ELF del jailbreak (porta 9021). Se il caricatore non risponde, l'icona mostra «PS5 Cleanup non avviato» – allora carica tu l'ELF come al solito: l'app poi continua da sola. Se toccando l'icona la console mostra «CE-107750-0», manca il permesso di avvio: nel programma FTP imposta a 777 i permessi della cartella `PSCL00001` e di tutto il suo contenuto – oppure carica una volta l'ELF, che imposta i permessi da solo.

> [!WARNING]
> **Niente «Ricostruisci database»:** la ricostruzione di Sony (modalità provvisoria) elimina i giochi che hai installato tu da **file PKG (PS4 e PS5)** – dopo vanno installati di nuovo. Con PS5 Cleanup non serve. Non scegliere **mai** «Reimposta PS5» né «Reimposta PS5 (reinstalla software di sistema)».
>
> **Risultato migliore:** riavvia la PS5, carica il tuo jailbreak e avvia PS5 Cleanup. PS5 Cleanup chiude da solo i programmi in esecuzione prima di eliminare. Se ShadowMount non si ferma in tempo, tutto ciò che riguarda ShadowMount resta intatto per sicurezza. Non è un errore: riavvia ed elimina di nuovo.

Guida completa: [LEGGIMI.txt](docs/LEGGIMI.txt)

<details>
<summary><b>✨ Novità della 2.1 – solo correzioni</b> (clicca per espandere)</summary>

<br>

- **Trofei PS4:** backup, eliminazione e ripristino ora funzionano anche quando i contatori della PS5 non corrispondono al suo stesso elenco. Ciò che selezioni torna, anche se la PS5 ha già dei trofei per quel gioco. Funziona in qualsiasi ordine, anche insieme ai trofei PS5 e dopo averli eliminati tutti. Il riepilogo dei tuoi trofei PS4 non è più una voce a sé nell'elenco: PS5 Cleanup lo mantiene corretto quando elimini e ripristini. Se è già danneggiato, dopo la scansione chiede se deve ripararlo. I trofei stessi non vengono modificati.
- **Alcune icone e app rimanevano** se la PS5 rispondeva lentamente una volta, se il database di Sony nominava il gioco in un altro punto o se la cartella dell'app non c'era già più. Ora se ne vanno.
- **Giochi tramite ps4mount:** PS5 Cleanup ora aspetta abbastanza a lungo che ps4mount si chiuda. Con PS5 Cleanup aperto come app, ps4mount non si poteva mai chiudere e i giochi restavano. Ora funziona.
- **Playden:** i giochi di GOG, Epic ed EA e quelli importati ora si possono eliminare come i giochi Steam. Se Playden non risponde subito, PS5 Cleanup richiede invece di arrendersi.
- **Restano meno residui:** se un singolo file non può essere eliminato, restano solo quel file e le cartelle in cui si trova. Tutto il resto viene eliminato. Se hai selezionato giochi sull'archiviazione estesa, sull'SSD M.2 o su USB, ora vengono eliminati anche quando un altro programma ha dei giochi montati. “Pulisci tutto” continua a non toccare l'SSD M.2, a meno che tu non lo includa espressamente. I programmi in background hanno più tempo per chiudersi.
- **Unità USB grandi:** le cartelle con molte migliaia di file vengono analizzate più in fretta. Anche con un backup grande sull'unità, le dimensioni ora si calcolano in secondi e non in minuti.
- **Nomi corretti:** i salvataggi e i resti dei giochi eliminati ora si chiamano come nella tua libreria e non più, per esempio, «RebelSettings».

[Tutte le modifiche della 2.1](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/tag/v2.1)

</details>

<details>
<summary><b>✨ Novità della 2.0 – firmware da 14.00 a 14.42, icone con immagine, 4K con il chip grafico</b> (clicca per espandere)</summary>

<br>

- **Firmware da 14.00 a 14.42:** ora PS5 Cleanup analizza, elimina, fa backup e ripristina anche lì – come ELF, come app e nel browser. Serve kstuff; per l'app anche ShadowMount+.
- **Icone invece di un lungo elenco:** tutto si trova in tre schede – Giochi, Media e Altro. Ogni icona mostra immagine, nome e dimensione. Aprendola vedi in una sola pagina ciò che le appartiene: il gioco con aggiornamenti e componenti aggiuntivi, file di installazione, dati, immagini e video. Salvataggi e trofei hanno le loro icone nella scheda Altro.
- **Fluido e nitido in 4K:** ora l'app disegna con il chip grafico della PS5. Sullo sfondo appare l'immagine del gioco che hai selezionato.
- **Immagini e video uno per uno:** puoi guardare ogni acquisizione con l'anteprima e sceglierla singolarmente, divise in acquisizioni personali e acquisizioni dei trofei – anche quelle HDR.
- **I backup a colpo d'occhio:** se PS5 Cleanup è installato come app, la sua icona mostra da quale console e da quale account viene ogni backup, quando è stato fatto e quanto è grande. ✕ porta direttamente al ripristino.
- **Ripristinare è più facile:** non devi più avviare un gioco né ottenere un trofeo perché tornino salvataggi e trofei. Quello che manca lo crea PS5 Cleanup. Solo l'account deve essere ancora sulla PS5.
- **Giochi aperti:** se vuoi eliminare o ripristinare salvataggi o trofei di un gioco ancora aperto, PS5 Cleanup te lo dice prima e lo chiude da solo.

[Tutte le modifiche della 2.0](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/tag/v2.0)

</details>

Versioni precedenti: [tutte le release](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases)

## Compatibilità

La versione 2.1 è stata testata su due PS5 Pro (CFI-7121) con firmware 13.60 e 14.42, la 2.0 anche con 12.00 e 14.23. Secondo i vostri feedback, PS5 Cleanup funziona dal firmware 4.03 in su. Sul firmware 14.xx serve kstuff; per l'app anche ShadowMount+. Il firmware oltre 14.42 non è ancora testato: lì PS5 Cleanup analizza soltanto e fa backup – eliminazione, ripristino e disinstallazione arriveranno con un aggiornamento. Puoi segnalare la tua console e il tuo firmware in [Compatibility](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility).

## Risoluzione dei problemi

| Cosa succede | Cosa fare |
|---|---|
| L'icona mostra «PS5 Cleanup non avviato» | Il caricatore di ELF del jailbreak (porta 9021) non risponde. Ricarica il jailbreak o carica tu `ps5cleanup_v2.1.elf` – l'app poi si collega da sola. |
| Il Payload Manager dice «URL unreachable» | Sulla PS5 manca la risoluzione dei nomi, di solito perché nanoDNS non è in esecuzione. |
| Una voce resta perché è «in uso» | Un gioco o un programma tiene ancora i dati, spesso un gioco sospeso. Riavvia la PS5 ed elimina di nuovo la voce. |
| I giochi di Playden non si possono eliminare | Playden sta preparando un gioco in quel momento. Lascialo finire, poi elimina di nuovo. |
| La pagina del browser non si apre | L'indirizzo è mostrato in basso a destra nella schermata iniziale di PS5 Cleanup (di solito la porta 9100, altrimenti la successiva libera fino a 9109). Il telefono o il PC deve essere nella stessa rete domestica. |
| Alcune voci restano «per sicurezza perché ShadowMount era ancora attivo» | ShadowMount non si è fermato in tempo – non è un errore. Riavvia la PS5, non caricare ShadowMount (né Kraken Mount), elimina di nuovo. |
| Immagini o video restano e la schermata dei risultati dice che non è un errore | Sony elimina immagini e video solo mentre PS5 Cleanup è aperto sulla TV – non quando gira solo in background (controllo dal browser). Apri PS5 Cleanup dalla sua icona ed elimina di nuovo. |
| Un salvataggio resta perché il suo gioco è ancora aperto | Chiudi del tutto il gioco (anche in background) ed elimina di nuovo. |
| Qualcos'altro non ha funzionato | Alla fine invia un feedback con «No, qualcosa non ha funzionato» – il registro mi mostra cosa è successo. Oppure apri una [issue](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues). |

## Cosa il programma non tocca

Il software di sistema, l'associazione dell'unità disco, l'account utente, l'attivazione, le licenze vere, le app di sistema di Sony e le impostazioni di sistema. Non viene installato né ripristinato nulla. L'app per la PS5 modifica i database di Sony solo in modo mirato: le voci dei salvataggi eliminati, le informazioni rotte sui contenuti aggiuntivi di un gioco che elimini, le icone che uno strumento ha inserito direttamente nell'elenco delle app di Sony e che scegli di eliminare, e le voci dei giochi i cui file sono stati eliminati senza passare da Sony. Ognuna di queste modifiche viene prima controllata e poi applicata per intero o non applicata affatto.

## Privacy

PS5 Cleanup non tiene nulla sulla PS5 tranne la sua icona (e l'app, se la copi), i suoi **registri** (unità USB, altrimenti sulla PS5), un elenco sull'unità USB dei file di programma già letti (così la prossima analisi è più veloce) e il tuo backup, se ne fai uno. Nessuna impostazione. «Disinstalla» nell'app (con il solo ELF, «Rimuovi» alla fine dell'eliminazione) rimuove tutto questo dalla console; i registri, quell'elenco e il backup sull'unità USB restano, così come un backup sull'M.2.

<details>
<summary><b>Cosa passa per la rete</b> (clicca per espandere)</summary>

<br>

- **Avviso di aggiornamento:** all'avvio PS5 Cleanup chiede una volta a GitHub (`api.github.com`) qual è l'ultima versione. Viene inviata solo questa richiesta – come aprendo qualsiasi sito web, GitHub vede l'indirizzo internet. Senza internet non succede nulla.
- **Scarica aggiornamento:** solo se lo scegli nelle Opzioni. Allora PS5 Cleanup scarica la nuova versione da GitHub e ne controlla dimensione, somma di controllo e che sia davvero PS5 Cleanup prima di salvarla. Non viene avviata automaticamente; se qualcosa va storto, la vecchia versione resta invariata.
- **Controllo dal browser:** la pagina viene dalla PS5 stessa e risponde solo ai dispositivi della rete domestica. Nulla va su internet; nel browser non resta nulla tranne le immagini delle icone nella sua cache (al massimo 10 minuti). Una volta chiuso PS5 Cleanup, sparisce anche la pagina.
- **Schermata iniziale ed elenco dei nomi:** all'avvio e quando cambi lingua, PS5 Cleanup scarica dal server dei feedback (`feedback.ps5cleanup.workers.dev`) gli avvisi per la schermata iniziale e l'elenco aggiornato dei nomi degli homebrew. Vengono inviati solo la richiesta, i dati di versione e il codice della lingua – come aprendo qualsiasi sito web, il server vede l'indirizzo internet. Senza internet non succede nulla.
- **Feedback:** vedi [Feedback](#feedback) – nulla parte se non lo invii tu.

</details>

## Feedback

**Direttamente dall'app:** alla fine (prima di «Riavvia» o «Esci») e nelle Opzioni sotto «Lascia un feedback», PS5 Cleanup chiede brevemente se tutto ha funzionato – facoltativo, puoi sempre andare avanti senza feedback. Con internet la PS5 lo invia direttamente, senza internet mostra un codice QR per il telefono – niente account, niente PC.

<details>
<summary><b>Cosa contiene il feedback</b> (clicca per espandere)</summary>

<br>

Contiene versione, edizione (app, ELF o browser), lingua di sistema (solo il codice), data di compilazione, numero di modello, firmware, associazione dell'unità disco, punti di ingresso del jailbreak configurati, unità collegate, ShadowMount, numeri per area, in caso di errori brevi codici di errore (passaggio, tipo di voce, posizione, codice), la tua risposta e – se vuoi – una breve nota. **Mai inclusi: account, password, indirizzi IP e MAC, numero di serie.** L'essenziale è mostrato a destra della schermata sotto «QUESTO VERRÀ INVIATO»; nulla parte finché non scegli di inviare.

**Con internet** la PS5 invia anche il **registro ripulito** (indirizzi IP, e-mail e MAC, numeri di serie, ID utente e ID della console nel nome della cartella di backup rimossi) e i nomi dei programmi caricati in esecuzione (solo i nomi, nessun percorso). Il registro contiene nomi di giochi e app e percorsi di cartelle della tua console – così un errore si può ricostruire. **Senza internet** il codice QR contiene solo le informazioni e i numeri, nessun registro; non viene salvato nulla finché non invii dal telefono. Come per ogni visita a un sito web, il server vede per un attimo l'indirizzo internet – non viene salvato. La pagina gira su Cloudflare all'indirizzo `feedback.ps5cleanup.workers.dev` ([informativa sulla privacy](https://feedback.ps5cleanup.workers.dev/datenschutz?l=en)). Su richiesta il tuo feedback viene cancellato: apri una issue su [GitHub](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues) e indica il suo numero, mostrato dopo l'invio (o più o meno l'ora e il modello).

</details>

Più dettagli: tramite le [issues](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues) o le [Discussions](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions) (modello, firmware e risultato in [Compatibility](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility)) – meglio con il **registro**. Funziona anche senza eliminare nulla: nelle Opzioni, «Salva registro» lo salva sull'unità USB – anche in modalità test.

<a name="community-it"></a>
### 🗳️ Community PS5 Cleanup – il tuo feedback conta!

**Quale PS5 hai?** Aiutami a migliorare PS5 Cleanup sui diversi modelli di console e versioni del firmware!

[**🗳️ Vota nel sondaggio**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/4) · [**💬 Partecipa alle discussioni**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions) · [**🎮 Segnala la compatibilità**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility)

## Licenza e ringraziamenti

L'app per la PS5 (`2.1/`, `ps5cleanup_v2.1.elf`, `PS5Cleanup_App_2.1.zip`) è distribuita sotto GPL-3.0 o successiva (c) 2026 da_Chris86; il codice della vecchia versione per Windows è sotto MIT – testo della licenza: [LICENSE](LICENSE), componenti di terzi: [HINWEISE_LIZENZEN.txt](docs/HINWEISE_LIZENZEN.txt).

PS5 Cleanup è gratuito. Lo trovi sempre gratis su https://github.com/xXBneutzerNameXx/PS5-Cleanup – se da qualche parte lo hai pagato, non era necessario. Le versioni modificate o compilate da altri non possono essere presentate come versioni di da_Chris86 ([LIZENZ_ZUSATZ.txt](docs/LIZENZ_ZUSATZ.txt)).

Grazie a [drakmor](https://github.com/drakmor) (ftpsrv, ps5-hwinfo), [earthonion](https://github.com/earthonion) (ddd_status), [BlackBearRevived](https://github.com/BlackBearRevived) (ps5-opengl), [OpenGNM](https://github.com/PS4-OpenGNM), John Törnblom (ps5-payload-sdk, ftpsrv), [seregonwar](https://github.com/seregonwar) (zftpd), agli autori di ShadowMountPlus e PS5Upload e a [Project Nayuki](https://www.nayuki.io/page/qr-code-generator-library) (libreria per codici QR).

Grazie a tutti quelli che aiutano con registri e feedback – e per la vostra fiducia in PS5 Cleanup.

Sviluppato da da_Chris86 con Claude (Anthropic). Revisione del codice indipendente: Claude Code. Idea, requisiti e test sulla vera console di da_Chris86.

**Uso a tuo rischio – ciò che viene eliminato è perso per sempre.** Prima fai una copia di salvataggi, immagini, video e di tutto ciò che per te è importante. Progetto comunitario non ufficiale, senza legami con Sony. PlayStation e PS5 sono marchi di Sony Interactive Entertainment Inc.
