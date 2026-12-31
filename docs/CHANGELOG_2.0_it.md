# PS5 Cleanup 2.0 – Tutte le modifiche

**Firmware 14.xx**
- **Avvio da 14.00 a 14.42:** anche lì la ELF mostra la propria immagine sul televisore. Se l'app è installata e kstuff e ShadowMount+ sono attivi, apre invece l'app.
- **Senza kstuff** compare un avviso chiaro su cosa manca. Nel browser puoi usare PS5 Cleanup lo stesso.
- **Attesa dopo kstuff:** su 14.xx PS5 Cleanup aspetta fino a 55 s se kstuff è appena stato caricato. Altrimenti la console può bloccarsi.
- **ElNino** viene riconosciuto come jailbreak e indicato nella barra di stato.
- **Il firmware oltre 14.42** non è ancora testato. Lì PS5 Cleanup analizza soltanto e fa backup; eliminazione e ripristino arriveranno con un aggiornamento.
- **Trofei PS4 su 14.40 e 14.42:** eliminare, fare backup e ripristinare funziona anche lì (testato su 14.42). Il riepilogo dei trofei di Sony continua a caricarsi.

**La nuova interfaccia**
- **Uguale ovunque:** televisore, app e browser mostrano le stesse icone. Nel browser ora cambi l'ordine con un clic.
- **Icone:** i nomi lunghi occupano fino a tre righe, così riconosci subito ogni gioco. Se non basta, il nome scorre nell'icona selezionata.
- **Icona aperta:** ciò che va insieme è una sola riga che si apre con → e si chiude con ← – per esempio tutti i componenti aggiuntivi o tutti i file di installazione di un gioco.
- **Scheda informazioni:** a sinistra vedi cosa contiene la riga selezionata e cosa succede dopo l'eliminazione, con cartelle, origine (ShadowMount, Store, disco o fPKG), identificativo e account.
- **Barra di stato:** modello, firmware, tutte le unità con lo spazio libero, l'associazione dell'unità e il jailbreak sono sempre visibili.
- **I programmi senza icona propria** compaiono uno per uno in Media, con l'immagine del programma stesso. I programmi sulla chiavetta USB sono insieme in un'icona.
- **Payload Manager:** quello che ha scaricato si trova nella sua icona. Quello che hai caricato tu è una riga a parte, e PS5 Cleanup chiede di nuovo prima di eliminarlo.
- **Le copie del database delle app di Sony** che un programma come ps5-db-restore ha messo in una cartella compaiono una per una con la data. Così non spariscono per sbaglio insieme a un altro programma.
- **Nomi giusti:** i salvataggi di giochi PS5 non più installati ora hanno il nome del loro gioco. Prima a volte c'era solo l'identificativo o addirittura il nome di un altro gioco.
- **Più elenchi di trofei:** se un gioco ne ha più di uno, come DRIVECLUB e DRIVECLUB BIKES, ognuno mostra la propria immagine.
- **Versione PS4 e PS5:** se hai entrambe le versioni di un gioco, sono indicate – anche nelle loro immagini e nei video.
- **File di installazione:** PS5 Cleanup legge dal file PKG se è il gioco, un aggiornamento o un componente aggiuntivo e lo mostra al posto giusto.
- **I residui stanno con il loro gioco:** cartelle di gioco vuote, note sulla sincronizzazione cloud, impostazioni di condivisione e informazioni sui giochi su dischi USB erano sparse in «Altro». Ora le trovi con il loro gioco. Se di un gioco non c'è più nient'altro, i suoi residui sono in «Altro» in una sola riga.
- **Avanzamento dell'analisi:** percentuale e tempo rimanente seguono il tempo reale invece di saltare. Ogni unità ora mostra il proprio avanzamento, e un contatore mostra quante dimensioni sono già state contate.

**Backup e ripristino**
- **Cartelle mancanti:** se sulla PS5 mancano le cartelle dei salvataggi o dei trofei, ora PS5 Cleanup le crea. Prima dovevi avviare il gioco una volta. Le tue cartelle sull'SSD M.2 entrano nel backup, ma, come nella 1.9, non vengono proposte per il ripristino. Se ti servono, copiale tu dall'unità.
- **Tutto o niente:** un salvataggio, un set di trofei o un'acquisizione torna per intero, oppure resta tutto com'era. Anche se annulli a metà, non resta niente di incompleto.
- **Vedere cosa torna:** le acquisizioni che non sono più sulla PS5 mostrano l'anteprima dal backup. Anche i giochi e gli elenchi di trofei prendono l'immagine da lì.
- **L'account giusto:** le acquisizioni tornano all'account a cui appartengono. Se l'account di un backup non è sulla console, non torna nulla di quell'account, e la pagina lo dice. **Se un giorno reinstalli una PS5:** fai prima anche il backup di Sony e ripristina quello per primo. Senza, il tuo account riceve un nuovo numero interno e PS5 Cleanup 2.0 non può ripristinare i dati di quell'account.
- **Nome e ID account nel backup:** ogni account ora viene salvato con nome e ID account, anche nel formato per la Riproduzione remota. Così, dopo una nuova configurazione, sai ancora quale apparteneva a quale account. PS5 Cleanup legge soltanto l'ID account e non lo cambia mai.
- **Avviso di backup:** se nel backup c'è esattamente questo stato, durante l'eliminazione è indicato che puoi ripristinarlo.
- **I backup della 1.9** si possono continuare a usare. Per immagini e video, tutti gli account del backup devono essere ancora sulla PS5. Se il backup non contiene salvataggi né trofei, le sue immagini e i suoi video non tornano: fai un nuovo backup con la 2.0.

**Privacy**
- **Registri:** il numero interno del tuo account e l'identificativo della tua console non compaiono più nel file di registro. Nome e ID account non ci sono mai stati.
- **Nome e ID account:** sono solo sul tuo schermo e nel tuo backup. Chi ha la tua unità può leggerli lì.

**Migliorato**
- **Analisi più veloce:** più unità vengono lette contemporaneamente, e la maggior parte dei file di programma una volta sola.
- **App chiusa dal menu PS:** PS5 Cleanup si chiude allora correttamente e la volta dopo ricomincia dall'inizio invece di continuare da dove era rimasto.
- **Le dimensioni** ora compaiono anche nelle righe bloccate.
- **Il feedback** ora si può inviare anche dopo il backup e il ripristino.
- **Le installazioni in corso** non vengono toccate.
- **Nuove app riconosciute**, per esempio Prospero Horizon, PartyLink e BuzzCast. Con Prospero Horizon i mondi di Minecraft del profilo principale compaiono uno per uno.
- **Sempre gratis:** nelle opzioni ora c'è l'indirizzo di questa pagina. Qui PS5 Cleanup è sempre gratuito. Se da qualche parte lo hai pagato, non era necessario.

**Corretto**
- **Una cartella illeggibile** finora bloccava anche tutto il resto. Ora resta solo quella cartella e il resto viene eliminato (#3005).
- **Gioco aperto e trofei:** i trofei potevano essere eliminati con il gioco ancora aperto, e il salvataggio restava. Ora il gioco viene chiuso prima.
- **Un'icona morta restava** perché altri titoli avevano le stesse informazioni di pacchetto (#2910).
- **Giochi nascosti:** se avevi nascosto un gioco nella libreria, dopo l'eliminazione restava un'icona morta. Ora sparisce.
- **Gioco ShadowMount in esecuzione:** ora PS5 Cleanup lo chiude prima di fermare ShadowMount. Se il gioco resta comunque montato, la pagina dei risultati dice il vero motivo (#3200).
- **L'app non si apriva senza kstuff** e niente diceva perché. Ora PS5 Cleanup lo segnala prima (#3122).
- **«Analizza di nuovo»** mostrava per un attimo ancora la percentuale della volta prima.
- **Singolare e plurale** di immagini e video ora sono giusti in tutte le lingue (#2859).
- **Memoria:** analizzare più volte di seguito occupava ogni volta più memoria. Ora non più.

Testato su PS5 Pro con firmware 12.00, 13.60, 14.23 e 14.42.
