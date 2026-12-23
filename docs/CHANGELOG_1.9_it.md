# PS5 Cleanup 1.9 – Tutte le modifiche


**Backup e ripristino**
- **Una pagina, due schede:** backup e ripristino si presentano come l'elenco della pulizia – con le immagini delle icone, un blocco per gioco o app e le spunte. Il touchpad apre la pagina in quasi ogni schermata (non durante l'analisi o l'eliminazione e non nella pagina dei risultati) e cambia scheda; □ spunta o toglie tutto nella scheda. All'apertura non c'è nulla di spuntato.
- **Cosa finisce nel backup:** salvataggi, trofei (PS4 e PS5), immagini e video, app e homebrew con i loro dati – anche gli homebrew che la PS5 elenca tra i Giochi (come cartella del programma) e le icone degli strumenti. I giochi stessi, le cache, i file di blocco e PS5 Cleanup stesso non vengono salvati; la voce del jailbreak solo se la spunti.
- **Dove:** nella cartella `PS5-Cleanup-Sicherung` sull'unità USB o sull'M.2, separata per console; se ci sono entrambe, PS5 Cleanup chiede. Il backup è salvato in archivi con parti sotto i 4 GB – funziona anche su FAT32. La memoria estesa non è una destinazione; senza unità USB e senza M.2 compare un avviso invece di una pagina vuota.
- **Solo ciò che è cambiato:** ciò che è già nel backup non viene ricopiato. Il pulsante mostra prima cosa succederà (ad es. 13 elementi · 2,1 GB) e lo spazio libero – o che non basta.
- **Salvataggi con «Stato precedente»:** per i salvataggi il backup conserva anche lo stato precedente. Durante il ripristino, → passa dallo stato più recente a quello precedente e viceversa.
- **Avanzamento:** una pagina apposita con percentuale, GB, velocità e tempo rimanente. Annullare funziona subito, anche a metà di un file grande.
- **Ripristino:** ciò che manca viene aggiunto, ciò che è diverso viene sostituito (ciò che spunti); ciò che è più recente sulla PS5 solo dopo conferma, i trofei esistenti mai. L'intestazione di un blocco indica lo stato del backup e quante parti mancano o sono diverse. Dopo «Pulisci tutto» la pagina si apre direttamente sul ripristino.
- **Di nuovo registrato:** PS5 Cleanup reinserisce nelle liste di Sony i salvataggi e le acquisizioni ripristinati – riappaiono con il loro gioco e nella Galleria multimediale. Le app vengono reinstallate con l'installer di Sony, le icone degli strumenti vengono registrate di nuovo.
- **Con le immagini delle icone:** al ripristino anche trofei, immagini e video mostrano l'immagine dell'icona del loro gioco – per i giochi eliminati tramite salvataggi o acquisizioni dello stesso gioco nel backup. Se sulla PS5 manca l'immagine di un'app, arriva dal backup.
- **Ripristino dei trofei:** i giochi PS4 vengono reinseriti nei totali dei trofei dell'account. Totali esistenti vengono completati, mai sostituiti – solo totali vuoti, creati dalla PS5 stessa dopo l'eliminazione, vengono sostituiti da quelli del backup. I trofei PS5 tornano solo insieme alla loro lista. Se qualcosa non torna, tutto resta com'era.
- **Dopo il ripristino,** PS5 Cleanup chiede se la PS5 deve riavviarsi subito o più tardi.
- **Sicuro anche se qualcosa va storto:** PS5 Cleanup riconosce la volta successiva un backup o un ripristino interrotto; ciò che è stato ripristinato a metà resta segnato e il backup precedente viene conservato. Se l'unità viene scollegata o la PS5 va in riposo, la pagina dice cosa è successo e cosa fare. Con poca memoria PS5 Cleanup si ferma in modo pulito. Durante backup e ripristino PS5 Cleanup tiene attiva la PS5 – come ELF e come app.
- **Il backup è protetto:** «Pulisci tutto» non lo elimina mai; nell'elenco è bloccato. Si può eliminare solo con «Elimina backup» nelle Opzioni – sull'unità USB e sull'M.2, dopo la tua conferma e solo se esiste un backup.
- **Backup di una versione più recente:** se un backup è stato creato da una versione più recente di PS5 Cleanup, PS5 Cleanup ti dice di aggiornare prima e lascia il backup invariato.
- **In modalità test** non viene ripristinato nulla. Nel registro inviato l'identificativo della console è oscurato.
- **Backup e ripristino nel browser:** ora l’elenco scorre con la rotellina del mouse e la barra di scorrimento.

**Trofei**
- **Trofei PS4 – il riepilogo non si caricava più:** fino alla 1.8 compresa, eliminare trofei PS4 poteva danneggiare il riepilogo dei trofei della PS5 (impossibile caricare), e un gioco PS4 poteva bloccarsi all'avvio – i totali dei trofei dell'account elencavano ancora il gioco. La 1.9 rimuove un singolo gioco PS4 dai totali dei trofei durante l'eliminazione e ne sottrae i trofei, anche se ne sono stati ottenuti; se qualcosa non torna, PS5 Cleanup non cambia nulla. La lista di un gioco PS4 con progressi si elimina solo insieme ai progressi.
- **Avvisi in base al gioco e allo stato dei trofei:** se un gioco PS4 può andare da solo o solo insieme a tutti i trofei PS4 dell'account, ora il riquadro lo dice per quell'account. Per le liste dei trofei indica se il gioco c'è ancora e se la lista può andare da sola o solo con i tuoi progressi; la lista di un gioco PS4 installato resta finché il gioco c'è.
- **I trofei PS4 di un account vanno insieme:** se spunti i totali dei trofei, vengono spuntati anche i progressi di tutti i giochi PS4 di quell'account; l'ultimo gioco PS4 di un account si elimina solo insieme ai totali dei trofei.
- **Trofei PS5:** se la lista di un gioco PS5 veniva eliminata senza i suoi progressi, la PS5 non riusciva più a caricare alcun trofeo. Ora la lista si elimina solo insieme ai progressi.
- **I trofei di un gioco sulla memoria estesa** ora appartengono a quel gioco.
- **Fermato a metà dei trofei PS4 di un account:** le parti rimanenti di quell'account vengono comunque eliminate fino in fondo, così nulla resta a metà.

**Nuovo**
- **Arabo, russo, polacco, turco:** i testi sulla TV, nell'app e nel browser; il registro resta in inglese. Il carattere ora contiene il cirillico; le lettere arabe vengono unite e scritte da destra a sinistra (#1709, #1638, #1961).
- **Cartelle di raccolta suddivise:** cartelle come `games`, `saves`, `roms` o `backups` nella cartella dati di un programma vengono suddivise nei loro elementi. Ciò che appartiene chiaramente a un solo elemento, come la sua copia nel cloud, va con esso. Ciò che potrebbe appartenere a più elementi, e le cartelle di raccolta con collegamenti o con moltissimi elementi, restano presso il programma per sicurezza.
- **Assegnazione dai vostri feedback:** i nomi che comparivano spesso in «Altro» nei registri ora appartengono al loro programma – riconosciuti dai file del programma stesso.
- **Riconosciuto dalla cartella stessa:** se un programma lascia tracce riconoscibili nella sua cartella, PS5 Cleanup gli assegna la cartella – anche senza il file del programma.
- **«Pulisci tutto»** offre come unità in più solo l'M.2; la memoria estesa e le unità USB restano sempre intatte.
- **«Pulisci tutto» e giochi sulla memoria estesa:** i giochi restano. Le loro informazioni e immagini dell'icona sull'SSD interno ora vengono eliminate insieme – PS5 Cleanup lo segnala; senza PSN l'immagine dell'icona potrebbe poi mancare.
- **Cache delle immagini dello Store e info sui giochi su unità USB:** un avviso quando li spunti uno per uno – senza PSN, dopo potrebbero mancare le immagini delle icone (GitHub #9).
- **Nuove icone delle sezioni** nella panoramica.
- **Totale sopra la lista:** sopra ogni lista c'è il totale della sua scheda.
- **PS5NAS** (`/data/ps5share`) appartiene alla sua icona; la riga nomina la cassaforte delle password.

**Migliorato**
- **Registro per la ricerca degli errori:** il registro ora annota anche ogni domanda con la risposta scelta, ciò che non è stato possibile leggere durante l’analisi (con la risposta della PS5), i permessi all’avvio e, per backup e ripristino, ogni voce scelta con il suo stato – così i problemi si possono ricostruire senza chiedere.
- **Registro:** un firmware più recente di 13.60 è indicato esplicitamente; se non tutto è stato letto, viene indicato il primo file interessato con il motivo; i file nell'area di sistema che non sono di fabbrica vengono elencati.
- **Analisi più veloce:** con un'unità USB collegata, PS5 Cleanup tiene un elenco note dei file di programma già letti e rilegge solo quelli cambiati; le dimensioni vengono contate con più thread. La panoramica compare quando le dimensioni sono contate (al massimo 30 s: il resto viene contato in background).
- **Giochi sulla memoria estesa:** le info delle loro icone sull'SSD interno ora compaiono nel blocco del gioco.
- **Immagini e video senza l'app:** il servizio di Sony li elimina solo dentro un'app. Se l'app è chiusa (controllo dal browser o solo l'ELF), PS5 Cleanup ora la apre da solo e poi elimina. Se non si riesce ad aprirla, la pagina dei risultati dice perché e cosa fare.
- **Salvataggio di un gioco in esecuzione:** un salvataggio non si può eliminare finché il suo gioco è aperto (anche in background). La pagina dei risultati ora lo dice invece di chiedere il registro.
- **Gioco ancora in parte presente:** se Sony sta ancora eliminando un gioco grande in background, la pagina dei risultati ora dice che non è un errore e di ricontrollare tra qualche minuto (#2409).
- **Pagina dei risultati:** le righe con immagini e video appaiono come nell'elenco (gioco e parte).
- **Riquadro «Novità in …»:** arriva solo dal server, così non mostra mai una versione vecchia.
- **Registro dopo la modalità di riposo:** se l'unità USB è sparita un attimo al risveglio, il file di registro viene riaperto e continua.
- **I titoli in tutte le lingue** sono scritti correttamente in maiuscolo (polacco, turco, russo) e le dimensioni sotto 1 KB sono tradotte.
- **«PS5 Cleanup»** non viene mai diviso su due righe.
- **Polacco e russo:** le parole dopo i numeri hanno la forma giusta.
- **Browser:** i nomi troppo lunghi scorrono nella riga selezionata come sulla TV invece di essere tagliati; la barra in basso si rimpicciolisce invece di scivolare.
- **Più dati assegnati:** le impostazioni di nexHEN e le icone della sua toolbox sono un unico blocco; le cartelle dati di Ghost Play, Ghost Launcher, WheelPad, SmashStation Ultimate, BarrelRollPS64, Mariachii, Disc Dumper, EarthRitu e altre ora appartengono alla loro app.
- **Più dati assegnati:** Super Odyssey (il suo gioco e il file di chiavi prod.keys – segnato in rosso, perso per sempre dopo l'eliminazione), Ghost VR (mod e accesso) e PS5 Volume Bridge ora appartengono alla loro app.
- **Ancora più assegnazioni:** Kodi (PS5MC) con add-on e libreria multimediale – segnato in rosso –, garlic-worker, VIVR e ps5-mvfg, PKG Folderizer, PS5Upload, trophies360 e altri.
- **Gioco rimasto solo nel database delle app di Sony:** se un gioco compariva solo lì e il suo gruppo di gioco indicava una versione non installata, restava tutto. La 1.9 rimuove una voce simile quando nessun utente ce l’ha più (#2181).
- **App in cartelle con un numero di versione nel nome**, come Home Screen Manager o PS5 PC Game Launcher, ora appartengono alla loro icona invece che ad «Altro» (#2514).
- **Moltissime voci:** con più di 3.000 voci la visualizzazione dell’app restava senza memoria e si ricollegava. La 1.9 prende più memoria dal sistema per questo (#2592).
- **Errore di avvio 0x80020008:** PS5 Cleanup controlla se l'interfaccia gira comunque, altrimenti riprova una volta e indica cosa fare; il codice è nel registro.

**Corretto**
- **Chiavetta USB bloccata:** un file di programma su una chiavetta USB lenta o difettosa poteva bloccare l'analisi per minuti (#2031, #2162). Ora dopo 20 s conta come non leggibile.
- **Modalità riposo durante l'analisi:** dopo poteva comparire 0 byte per tutto ciò che è sull'unità USB. Ora al risveglio PS5 Cleanup attende l'unità fino a 30 s e rianalizza; se non torna, lo dice il registro.
- **«Impossibile aprire la tastiera»** premendo △ nel browser in «Pulisci tutto» prima di aver scritto bene ELIMINA. Ora chiede solo di scrivere la parola.
- **Una cartella di programma con dentro una cartella di copie** avvisava di copie di sicurezza nella sua voce delle impostazioni, anche se le copie erano già una voce a sé.
- **Browser e TV:** quando un nome ha bisogno di tre righe, il testo sotto comincia più in basso invece di toccarlo.
- **Un’app con un ID che inizia con FAKE78** (come Playmuth) compariva nel blocco di Playden. Ora lì compaiono solo le app che appartengono davvero a Playden.
- **File con caratteri di controllo nel nome:** se la cartella dati di un’app conteneva un file così, PS5 Cleanup si fermava per sicurezza. La 1.9 lo elimina insieme alla cartella dell’app e indica il motivo nel registro (#2308).
- **Crash all'avvio:** se kstuff era stato appena caricato, passare all'app poteva far andare in crash la console. In questo caso PS5 Cleanup ora attende fino a 20 s.
- **Licenza falsa rimasta:** se un gioco aveva solo un'icona ShadowMount e un file di gioco sull'SSD interno, la sua licenza falsa restava dopo «Pulisci tutto». Ora viene eliminata con il file di gioco.
- **Residui dopo «Pulisci tutto»:** restavano dati di Kraken Mount e una cache di homebrew. Ora PS5 Cleanup trova entrambi.
- **La cache web dell'interfaccia ELF** compariva in Altro. Ora appartiene a PS5 Cleanup e viene rimossa durante la disinstallazione.
- **Raro crash dell'interfaccia durante il disegno** (dalla 1.4) corretto.
