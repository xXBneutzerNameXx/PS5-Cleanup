# PS5 Cleanup 2.1 – Tutte le modifiche

Solo correzioni, nessuna nuova funzione.

**Corretto**
- **Giochi della tua libreria:** se avevi già disinstallato un gioco tuo, a volte compariva ancora come gioco e i suoi resti non si potevano eliminare. Ora se ne vanno solo i resti. Il gioco resta nella tua libreria (#3640, #3643, #4215).
- **Icone senza gioco:** se la PS5 rifiuta di rimuoverle, PS5 Cleanup ora può rimuovere anche le icone dei giochi PS5 che possiedi.
- **Nomi corretti:** i salvataggi e i resti dei giochi eliminati ora si chiamano come nella tua libreria e non più, per esempio, «RebelSettings» (#3646).
- **Unità USB grandi:** le cartelle con molte migliaia di file vengono analizzate più in fretta (#2982, #2999, #3668). Anche con un backup grande sull'unità, le dimensioni ora si calcolano in secondi e non in minuti.
- **Trofei PS4:** backup, eliminazione e ripristino ora funzionano anche quando i contatori della PS5 non corrispondono al suo stesso elenco (#3431, #3590, #3591, #3647, #3794, #3862). Ciò che selezioni torna, anche se la PS5 ha già dei trofei per quel gioco. Funziona in qualsiasi ordine, anche insieme ai trofei PS5 e dopo averli eliminati tutti. Il riepilogo dei tuoi trofei PS4 non è più una voce a sé nell'elenco: PS5 Cleanup lo mantiene corretto quando elimini e ripristini. Se è già danneggiato, dopo la scansione chiede se deve ripararlo. I trofei stessi non vengono modificati.
- **Alcuni resti rimanevano** se nel database di Sony c'era spazio inutilizzato. Ora se ne vanno (#3674).
- **I backup grandi,** con ben oltre mille immagini e video, si fermavano a metà perché la memoria era piena. Ora arrivano fino in fondo (#3853).
- **Alcuni video rimanevano** anche se la PS5 aveva accettato l'eliminazione. Ora PS5 Cleanup elimina da sé questi video subito dopo (#3818, #3820).
- **Alcune icone e app rimanevano** se la PS5 rispondeva lentamente una volta (#3735), se il database di Sony nominava il gioco in un altro punto (#3224, #3870) o se la cartella dell'app non c'era già più (#2323, #2959). Ora se ne vanno.
- **La cartella "_tmp_sdmemory" accanto ai tuoi dati salvati** non si poteva eliminare. Ora se ne va, purché nessun gioco e nessun'altra app siano aperti (#4208).
- **Giochi tramite ps4mount:** PS5 Cleanup ora aspetta abbastanza a lungo che ps4mount si chiuda (#3473, #3916). Con PS5 Cleanup aperto come app, ps4mount non si poteva mai chiudere e i giochi restavano. Ora funziona (#3752, #4091).
- **Servizio di Sony occupato:** mentre un altro programma registra dei giochi, per esempio Kraken Mount, la PS5 non risponde per circa 20 secondi. PS5 Cleanup ora aspetta invece di rinunciare (#2743, #3735, #4044).
- **Giochi nascosti:** PS4Mount e Home Screen Manager a volte nascondono per qualche secondo i tuoi giochi installati. PS5 Cleanup ora aspetta che tornino e nel frattempo non elimina nulla.
- **Kraken Mount:** quando lo elimini, ora vengono eliminati anche i suoi piccoli file di note sui tuoi giochi installati. Finora restavano e si potevano eliminare solo insieme al gioco.
- **Restano meno residui:** se un singolo file non può essere eliminato, restano solo quel file e le cartelle in cui si trova. Tutto il resto viene eliminato. Se hai selezionato giochi sull'archiviazione estesa, sull'SSD M.2 o su USB, ora vengono eliminati anche quando un altro programma ha dei giochi montati. “Pulisci tutto” continua a non toccare l'SSD M.2, a meno che tu non lo includa espressamente. I programmi in background hanno più tempo per chiudersi.
- **Playden:** i giochi di GOG, Epic ed EA e quelli importati ora si possono eliminare come i giochi Steam. Se Playden non risponde subito, PS5 Cleanup richiede invece di arrendersi.
- **Moltissime voci:** PS5 Cleanup ora usa molta meno memoria, anche se elimini moltissime immagini e video in una volta o se la pagina “Eliminare per sempre?” resta aperta a lungo (#3792, #3795).
- **Backup di immagini e video:** se non si riesce a stabilire a quale account appartiene un'acquisizione, ora risulta non salvata. Prima c'era scritto «salvata», ma non si poteva recuperare.
- **Confronto dopo l'eliminazione:** ora contano anche le acquisizioni eliminate (#3600). Non è più indicato come possibile solo in parte quando se ne va anche la cartella vuota dell'ultima app.
- **Dopo il recupero di un'app,** nei suoi dati non c'è più scritto «non più sulla console».

**Più chiaro**
- **«Pulisci tutto»** ora dice direttamente sul pulsante che vengono eliminati anche i tuoi giochi.
- **I tuoi giochi e salvataggi:** se una cartella contiene salvataggi o giochi che hai solo tu, ora c'è scritto «sparisce per sempre», per esempio con RPCS3, ProsperoEden o nella cartella di importazione di Playden. Finora a volte c'era scritto «configurare di nuovo» o «scaricare di nuovo». Queste cartelle vengono eliminate solo se le selezioni una per una o se pulisci tutto, e l'ultima domanda prima dell'eliminazione le nomina.
- **Lasciato stare di proposito:** se qualcosa sulla PS5 è diverso da ciò che PS5 Cleanup conosce, non viene toccato. Ora è scritto chiaramente e non sembra più un errore.
- **Gioco ancora aperto o ShadowMount ancora attivo:** queste voci ora compaiono nell'elenco come «invariato» e non più come «errore».
- **Poca memoria:** se PS5 Cleanup si ferma per questo durante un backup o un recupero, ora dice perché e cosa aiuta. Se la memoria non basta durante l'eliminazione, il database di Sony non resta mai modificato a metà.
- **Traduzioni:** i testi poco chiari sono stati migliorati in otto lingue.
- **Registro:** indica il motivo di ogni rifiuto. Così trovo gli errori più in fretta. Inoltre, già dopo la ricerca mostra che cosa potrebbe dare problemi in seguito. Se nel feedback rispondi «No», ora viene inviato anche l'elenco di tutto ciò che PS5 Cleanup ha trovato.
