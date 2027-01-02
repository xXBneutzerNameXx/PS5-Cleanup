/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.1 - Baustein Erkennung, Teil von kern/kern_suche.c: Die Suche: Abbruch, Rezepte, bekannte Tools.
 * Wird von kern_suche.c eingebunden (#include) - nicht einzeln übersetzen. Aufgeteilt 26.12.2026 ohne Änderung am Code. */
/* ---------------------------------------------------------------
 * Die Suche
 * --------------------------------------------------------------- */
static bool abbruch_kern(void *c) { return ((kern *)c)->abbruch; }
/* NEU 1.4 (PS5-Prüfung 26.11.2026): schon für den Selbstschutz vor der Suche - "Abbrechen" wirkt ab dem ersten Augenblick */
void kern_abbruch_verbinden(kern *k) { if (k && k->S) { k->S->abbruch = abbruch_kern; k->S->abbruch_ctx = k; } }

/* NEU 1.0.6 (PS5-Test 28.10.2026, da_Chris86: "Benutzerfreundlichkeit"): die Daten eines Jailbreak-Tools stehen direkt unter
 * seiner Tool-Kachel (eingerückt mit "   – "), jeder Eintrag bleibt einzeln wählbar (nur Tool, nur Daten oder beides).
 * Zugeordnet wird nur, wenn genau EINE Kachel passt - sonst bleibt der Eintrag, wo er war. */
static const char *tool_schluessel_a(arena *a, const char *s)
{
    size_t n = strlen(s), pl = 0; for (const char *q = s; (q = strchr(q, '+')); q++) pl++;
    char *o = a_hole(a, n + 3 * pl + 1); size_t j = 0;
    for (size_t i = 0; i < n; i++) { char c = s[i]; if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a'); if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) o[j++] = c;
                                     else if (c == '+') { memcpy(o + j, "plus", 4); j += 4; } }   /* NEU 1.0.7 (PS5-Test 03.11.2026): "Shadow Mount+" = ShadowMountPlus_1.7-beta7.elf */
    o[j] = 0; return o;
}
static const char *tool_schluessel(kern *k, const char *s) { return tool_schluessel_a(A, s); }
static const char *const TOOL_ALIAS[][2] = { { "PLDM00001", "pldmgr" }, { "HOST00014", "elninoautoloader" }, { "ELNA00001", "elninoautoloader" }, { "PKGM00001", "pkgmgr" }, { "APDU00001", "ps5appdumper" },
                                             { "PSGC50001", "gamecompressor" }, { "LZGC50001", "amprstudio" }, { NULL, NULL } };
/* 1.8 (da_Chris86 09.12.2026 15:27/15:33: "ps5_autoloader gehört zu keinem JB"): die festen Zuordnungen WKAL00001 und LITE00001 ->
 * ps5_autoloader (seit 1.0.8 Befund 14 bzw. 1.7) sind entfernt. Den Ordner lesen alle Autoloader - ps5-unified-autoloader von itsPLK
 * (Y2JB, BD-JB, Lua; README: ohne autoload.txt startet er den mitgebrachten Payload Manager), der WebKit-Autoloader, PS5 LiteJB,
 * BD-UN-JB-Poops. Er steht immer für sich unter Sonstiges (kern_art.c autoload_liste). */
static const char *tool_alias(const char *id)
{
    /* NEU 1.0.7 (da_Chris86 01.11.2026 23:22): Game Compressor = PSGC50001 (/data/GameCompressor), LZ4-Game-Compressor = LZGC50001
     * (/data/AMPRStudio) - Belege doku/recherche_tools_B_2026-10-31.md */
    /* NEU 1.0.8 (PS5-Test 06.11.2026, Befund 14): WebKit Autoloader (itsPLK, WKAL00001) liest autoload.txt und die Payloads aus dem Ordner
     * ps5_autoloader (oben auf dem USB-Laufwerk, sonst /data/ps5_autoloader) - README github.com/itsPLK/ps5-webkit-autoloader */
    for (int i = 0; TOOL_ALIAS[i][0]; i++) if (!strcmp(TOOL_ALIAS[i][0], id)) return TOOL_ALIAS[i][1];
    return "";
}
/* NEU 1.4: rückwärts - zu welcher Kennung gehört der Daten-Ordner laut fester Liste? (z. B. /data/AMPRStudio -> LZGC50001) */
static const char *tool_alias_kennung(kern *k, const char *ordner)
{
    const char *s = tool_schluessel(k, ordner);
    for (int i = 0; TOOL_ALIAS[i][0]; i++) if (!strcmp(TOOL_ALIAS[i][1], s)) return TOOL_ALIAS[i][0];
    return NULL;
}
/* NEU 1.0.7 (Recherche 31.10.2026, Quellcode LZ4 Game Compressor ampr-ps5/standalone/library.h mountFolderView): Der LZ4 Game
 * Compressor blendet den gewählten Spielordner schreibgeschützt (nullfs) unter <Tool-Ordner>/folder-source ein. Das ist das ORIGINAL
 * des Spiels, keine Kopie (da_Chris86s PS5: /data/AMPRStudio/folder-source = F1 25 von der M.2, 86 GB). Damit es weder mitgezählt noch
 * mitgelöscht wird, steht so ein Tool-Ordner als sein Inhalt OHNE folder-source in den Pfaden (die Löschschicht lehnt eingehängte
 * Ordner zusätzlich ab). f->ToolOrdner merkt sich den Tool-Ordner für Name und Art der Zeile. Ist sonst nichts drin: kein Eintrag. */
static void ohne_eingeblendete_ordner(kern *k, pliste *liste)
{
    pliste neu = {0};
    for (int i = 0; i < liste->n; i++) {
        eintrag *f = liste->e[i];
        bool betroffen = false;
        sliste pf = {0};
        for (int j = 0; j < f->PfadeBasis.n; j++) {
            const char *p = f->PfadeBasis.e[j];
            dliste *dl = h_m(p, "^/user/data/(homebrew/)?[^/]+$") ? s_liste(k->S, p, false) : NULL;
            bool hat = false;
            for (int x = 0; dl && x < dl->n; x++) if (dl->e[x].ist_ordner && !strcmp(dl->e[x].name, "folder-source")) hat = true;
            /* 31.10.2026 (da_Chris86: "Du entscheidest"): LEERES folder-source = nichts eingeblendet (z. B. nach Neustart) - dann ist es
             * nur ein Rest-Ordner und geht mit dem Tool-Ordner mit. Nicht lesbar = wie eingeblendet behandeln. Wird inzwischen doch
             * eingeblendet, lehnt die Löschschicht ab (zugriff_datei.c baum_pruefen/baum_loeschen: einbindung). */
            if (hat) { dliste *fs = s_liste(k->S, VERB(A, p, "/folder-source"), false); if (fs && fs->n == 0) hat = false; }
            if (!hat) { sl_add(A, &pf, p); continue; }
            betroffen = true;
            if (!f->ToolOrdner) f->ToolOrdner = p;
            for (int x = 0; x < dl->n; x++) if (strcmp(dl->e[x].name, "folder-source")) sl_add(A, &pf, VERB(A, p, "/", dl->e[x].name));
        }
        if (betroffen) {
            if (pf.n == 0) continue;                         /* nur der eingeblendete Spielordner: nichts anzubieten */
            f->PfadeBasis = pf; f->Pfade = sl_kopie(A, &pf);
        }
        pl_add(A, &neu, f);
    }
    *liste = neu;
}

/* NEU 1.0.7 (da_Chris86 31.10.2026): bekannte Homebrew-Tools - ihre Daten-Ordner unter /user/data stehen auch ohne Kachel unter "Apps".
 * Schlüssel wie tool_schluessel (klein, nur Buchstaben/Ziffern). Belegt durch die Ordner auf da_Chris86s PS5 (Exe-Protokoll 30.10.2026)
 * und die dazugehörigen Tools; die Liste wird mit der Repository-Liste von nexgen999 erweitert. Unbekannte Ordner -> "Sonstiges". */
static const char *const BEKANNTE_TOOLS[] = { "pldmgr", "pkgmgr", "bfpilot", "orbitstore", "shadowmount", "ps5upload", "gamecompressor",
                                              "homebrew", "nanodns", "etahen", "spectrumlibrary", "playden", "zftpd", "blackbox", "blackboxv2",
                                              "ps5autoloader",   /* bekannt (keine Zuordnung per Namensvergleich); seit 1.8 unter Sonstiges, nicht Apps (da_Chris86 09.12.2026) */
                                              /* NEU 1.0.7 (Recherche 31.10.2026, doku/recherche_tools_*.md, recherche_tooldaten_*.md): Daten-Ordner aus dem Quellcode der Tools */
                                              "cheatrunner", "garlic", "liveshell", "neoenabler", "neosettings", "onionhen", "ps4mount", "dumpforge", "ps5dumpforge",
                                              "wfm", "ps5save", "orbitstore", "amprstudio", "ps5appdumper", "elfarsenal", "goldhen", "psxs5", "exfat2ampr",
                                              "ps5suitefancfg", "user",
                                              "ps5library",   /* NEU 1.0.10: PS5 Library (ELF, /data/ps5-library: Kataloge, Einstellungen, Downloads - laut README) */
                                              "krakenmount",   /* NEU 1.4 (PS5-Test da_Chris86 28.11.2026 14:47: /data/krakenmount stand unter Sonstiges "Inhalt
                                                                * unklar" - die Programmdatei lag nicht mehr im Ordner, ShadowKraken nennt ihn als eigenen): der
                                                                * Datenordner von Kraken Mount, immer unter Apps. Die Zwischenspeicher der Spiele darin regelt
                                                                * weiter kraken_spiele (gehören zum Spiel) */
                                              NULL };   /* "user" = /data/user/patches von ps-patch-system (Patch Manager, APP_DATEN) */
/* NEU 1.0.9 (#146, da_Chris86 08.11.2026 08:12 zum ProsperoStore: "die alle sauber zu löschen dann wieder"): Daten-Ordner unter /data der
 * meistgenutzten Apps aus dem Katalog von ProsperoStore (darkxex/ps5-homebrew-catalog @d22b744, die 50 mit den meisten Likes und
 * Kommentaren) - je App im Quellcode nachgesehen, nur gelesen; Belege in doku/recherche_prosperostore_2026-11-08.md. Nur der eigene Ordner
 * der App, keine gemeinsam benutzten Ablagen (games, roms, xbox360, evoplayer, downloads). Gebraucht für: die feste Zuordnung zur Kachel mit
 * dieser Kennung (kachel_bloecke, vor dem Namensvergleich - "prospero-win" heißt nicht wie "PC5"); "bekannt" (ohne die App unter Apps statt
 * unter Sonstiges, in der Zeile "gehört zu <App>"); und wo darin nachweislich eigene Dateien liegen, was das ist (rot, "endgültig weg"). Wo
 * das nur manchmal so ist (games, roms, saves, memcards ...), erkennt es wie bisher wichtiger_inhalt. */
typedef struct { const char *id, *app, *ordner, *w_de, *w_en; } app_daten;
static const app_daten APP_DATEN[] = {
    { "PPSA99008", "ProsperoEden", "prosperoeden", NULL, NULL },
    { "PPSA99874", "ProsperoCraft", "ProsperoCraft", NULL, NULL },
    { "PPSA99000", "ProsperoStore", "prosperostore", NULL, NULL },
    { "PPSA11018", "PC5 / Prospero Win", "prospero-win", TW("deine Windows-Spiele, Schlüssel und Spielstände", "your Windows games, keys and saves") },
    { "PPSA99203", "PS5SX2", "PCSX2", NULL, NULL },
    { "PPSA99764", "Porpoise", "porpoise", NULL, NULL },
    { "PPSA99810", "PSBox Cloud Gaming", "psbox", NULL, NULL },
    { "PPSA99360", "PS5-ECAM", "ps5cemu", NULL, NULL },
    { "PPSA99515", "Emby5", "Emby5", NULL, NULL },
    { "PPSA99474", "Twispero", "ps5twitch", NULL, NULL },
    { "PPSA99002", "ProsperoLight", "prosperolight", NULL, NULL },
    { "PPSA90212", "Breath of the Wild", "savagewind", TW("Spieldateien aus deinem eigenen Dump", "game files from your own dump") },
    { "PPSA90210", "Prospero Themes", "prospero-themes", NULL, NULL },
    { "PPSA74126", "Stremio Plus", "Stremio", TW("deine heruntergeladenen Filme und Serien", "your downloaded movies and shows") },
    { "PPSA92878", "Breeze", "breeze", NULL, NULL },
    { "PPSA97358", "XPSemu", "xpsemu", NULL, NULL },
    { "PPSA97358", "XPSemu", "xemu", NULL, NULL },
    { "PPSA99030", "Forever Launcher", "forever", NULL, NULL },
    { "PPSA99320", "Ship of Harkinian", "soh", TW("Spielstände und die Spieldaten aus deinem eigenen ROM", "saves and the game data made from your own ROM") },
    { "PPSA99350", "Steam Remote Play", "steamlink-ps5", NULL, NULL },
    { "PPSA99025", "reUndr (NFS: Underground)", "nfsu1", TW("Spieldateien aus deinem eigenen Disc-Abbild", "game files from your own disc image") },
    { "PPSA99062", "ORION Media Center", "orion", NULL, NULL },
    { "PPSA99170", "MihawkOS", "ps5proton", TW("deine Windows-Umgebung mit Steam-Anmeldung und Spielen", "your Windows environment with Steam sign-in and games") },
    { "PPSA85300", "VLC", "vlc", NULL, NULL },
    { "PPSA98510", "SwanStationPS5", "SwanStationPS5", NULL, NULL },
    { "PPSA99003", "ProsperoTV", "prosperotv", NULL, NULL },
    { "PPSA99842", "Trophy Manager", "trophy-manager", TW("Trophäen-Sicherungen", "trophy backups") },
    /* NEU 1.6 (PS5-Test da_Chris86 07.12.2026: /data/ProsperoMgr stand unter Sonstiges): darin liegt die Installationsdatei von Prospero Manager
     * (PMGR09999) selbst - der Ordner der App */
    { "PMGR09999", "Prospero Manager", "ProsperoMgr", NULL, NULL },
    /* NEU 1.6 (Rückmeldungen 1.3-1.5, 07.12.2026: unter Sonstiges bei 20-28 Konsolen) - je im Quellcode belegt:
     * Playtendoh (premohq/PlayTendoh site/guide/files.md, Kennung PPSA99360 wie ps5cemu): je System ein eigener Ordner mit Spielen, Schlüsseln
     * und Spielständen; EglantinePS5 (heydemoura/EglantinePS5 README, PPSA98515): /data/eglantineps5 (Spiele, Schlüssel, Firmware) - den
     * Ordner nutzt auch Playtendoh; Itemzflow (Kennung ITEM00001, Phoenixx1202/LegacyJB legacyjb/source/main.cpp prepare_itemzflow_filesystem) */
    { "PPSA99360", "Playtendoh (PS5-ECAM)", "cemu", TW("deine Wii-U-Spiele, Schlüssel und Spielstände", "your Wii U games, keys and saves") },
    { "PPSA99360", "Playtendoh (PS5-ECAM)", "azahar", TW("deine 3DS-Spiele und Spielstände", "your 3DS games and saves") },
    { "PPSA99360", "Playtendoh (PS5-ECAM)", "melonds", TW("deine DS-Spiele, BIOS und Spielstände", "your DS games, BIOS and saves") },
    { "PPSA99360", "Playtendoh (PS5-ECAM)", "eden", TW("deine Switch-Spiele, Schlüssel und Firmware", "your Switch games, keys and firmware") },
    { "PPSA98515", "EglantinePS5", "eglantineps5", TW("deine Switch-2-Spiele, Schlüssel und Firmware", "your Switch 2 games, keys and firmware") },
    { "PPSA99360", "Playtendoh (PS5-ECAM)", "eglantineps5", TW("deine Switch-2-Spiele, Schlüssel und Firmware", "your Switch 2 games, keys and firmware") },
    { "ITEM00001", "Itemzflow", "itemzflow", NULL, NULL },
    { "PPSA99773", "PShare", "pshare", TW("deine gespeicherten Dateien", "your saved files") },
    { "PPSA27360", "PS5NAS", "ps5share", TW("Anmeldungen, Schlüssel und gespeicherte Passwörter (Tresor)", "sign-ins, keys and saved passwords (vault)") },   /* NEU 1.9 (Wächter 10.12.2026): adriend1102/PS5NAS docs/GUIA.md - users.conf, master.key, sessions.conf, tls/, SSH-Schlüssel, vault/<Nutzer> */
    { "PPSA99991", "YouTube Max'd", "youtube-maxd", NULL, NULL },
    { "PPSA99001", "ProsperoRadio", "prosperoradio", NULL, NULL },
    { "PPSA96024", "Chiral-FTP", "chiral-ftp", NULL, NULL },
    { "PPSA99318", "Art Swap", "artswap", NULL, NULL },
    /* NEU 1.0.9 (PS5-Test 09.11.2026 18:58): Patch Manager = ps-patch-system von illusionyy (github.com/illusionyy/ps-patch-system, nur gelesen):
     * Kachel ILNY26228 mit deeplinkUri http://127.0.0.1:23900 (laut Anleitung seine Seite), Patches in /data/user/patches (xml_orbis,
     * xml_prospero), Zwischenspeicher /data/user/patch_backup; auf da_Chris86s PS5 Kachel und Ordner in derselben Minute angelegt */
    { "ILNY26228", "Patch Manager", "user", TW("deine Spiel-Patches und ihre Sicherungen", "your game patches and their backups") },
    /* NEU 1.0.10 (da_Chris86 10.11.2026, Erkennungsliste; Belege in doku/recherche_beliebteste_2026-11-09.md, Quellcode nur gelesen):
     * Playden (leolobato/playden-ps5: README, tools/title-remover/main.c) - drei eigene Ordner; seine Spiel-Kacheln FAKE78xxx stehen
     * seit 1.0.10 in seinem Block (kachel_bloecke, playden_spiele - bis 1.0.9: geschützt, "nur in Playden entfernen") */
    { "FAKE77031", "Playden", "playden", NULL, NULL },   /* was darin liegt, sagt kern_art.c (Spielstände der PC-Spiele) */
    { "FAKE77031", "Playden", "playden-games", TW("deine PC-Spiele", "your PC games") },
    { "FAKE77031", "Playden", "playden-import", TW("PC-Spiele, die du zum Importieren abgelegt hast", "PC games you put there to import") },
    /* weitere Apps aus den Top 50 von ProsperoStore (Downloads) - je der eigene Ordner, Beleg Datei:Zeile in der Recherche */
    { "PPSA97510", "PSXS5", "PSXS5", TW("deine Spiele, Cover und BIOS-Dateien", "your games, covers and BIOS files") },
    { "PPSA92000", "RecompStore", "recompstore", NULL, NULL },
    { "PPSA99922", "Snes9x PS5", "snes9x", TW("deine ROMs", "your ROMs") },
    { "PPSA99064", "Mupen64Plus PS5", "mupen64plus", TW("deine ROMs und Cheats", "your ROMs and cheats") },
    { "PPSA99004", "ProsperoAI", "prosperoai", TW("heruntergeladene KI-Modelle (groß)", "downloaded AI models (large)") },
    { "PPSA98766", "DriftCheck", "driftcheck", NULL, NULL },
    { "PPSA99594", "Alembic", "alembic", NULL, NULL },
    { "PPSA76677", "RommPS", "romm-sync", NULL, NULL },
    { "PPSA99997", "Nuvio PS5", "nuvio", NULL, NULL },
    { "PPSA99930", "Forwarder Manager", "ps5fwdgen-dev", NULL, NULL },
    /* ein Ordner, zwei Kennungen (zwei Apps bzw. ein Spiegel): fest zu der Kachel, die wirklich installiert ist (kern_bekannte_app_ids) */
    { "PPSA99995", "PC5 / Prospero Win", "prospero-win", TW("deine Windows-Spiele, Schlüssel und Spielstände", "your Windows games, keys and saves") },
    { "PPSA99016", "ProsperoEden", "prosperoeden", NULL, NULL },
    /* NEU 1.9 (Auswertung der Rückmelde-Protokolle 18.12.2026: in 1.8 standen diese Ordner bei vielen Nutzern unter Sonstiges, ihr Besitzer
     * war in anderen Protokollen über die Programmdatei der App klar - "Home Screen Manager -> /data/homescreenmanager" 100x, ProsperoWeb 69x,
     * Parallax Browser 58x, FBNeo PS5 54x, Game Shop 41x, isShelf 16x, PS Play 3.0 7x; dazu Zuordnungs-Test .102 17.12.2026: die App aus dem
     * ProsperoStore-Katalog einmal gestartet, genau dieser Ordner entstand - Home Screen Manager, ProsperoWeb, PKG Folderizer, Parallax
     * Browser, isShelf, FBNeo, OGBox). Kennung laut Katalog (darkxex/ps5-homebrew-catalog apps/<Kennung>.json). PKG Folderizer nicht hier
 * (Prüfung 696 P2-1: PPSA99180 trägt laut namensliste/titel_homebrew.tsv auch "Port World") - steht ohne Kennung in PROG_DATEN. */
    { "PPSA97979", "Home Screen Manager", "homescreenmanager", NULL, NULL },
    { "PRWB00001", "ProsperoWeb", "prosperoweb", NULL, NULL },
    { "PPSA99207", "Parallax Browser", "ps5webkit", NULL, NULL },
    { "PPSA99541", "isShelf", "console-shelf", NULL, NULL },
    { "PPSA99924", "FBNeo PS5", "fbneo", NULL, NULL },
    { "PPSA99251", "OGBox", "ogbox", NULL, NULL },
    { "PPSA87500", "Game Shop", "gameshop", NULL, NULL },
    { "PSPL47000", "PS Play 3.0", "ps_play", NULL, NULL },
    /* NEU 1.9 (Wächter 18.12.2026, je Quelle gelesen; Zuordnungs-Test .102 18.12.2026: alle drei Ordner landeten schon über das Rezept bei
     * ihrer App, aber als "Einstellungen - neu einrichten"):
     * Super Odyssey (MooBooMaboo/super-odyssey-ps5 README): in /data/odyssey/import legt der Nutzer sein eigenes Spiel (NSP/XCI, Update) und
     * seine prod.keys von der eigenen Switch, /data/odyssey/extracted ist das entpackte Spiel - nicht wiederzubeschaffen, darum rot.
     * Ghost VR (theghostonline1/Ghost-VR MANUAL.md): /data/ghostvr mit Mods (mods), Nexus-Mods-Anmeldung (nexus), /data/tgovr vom
     * Hintergrundprogramm TGOVR (Firmware-Dateien) - Prüfung 697 (P2): Kennung PPSA99480 hat auch RadioPS5, darum ohne Kennung in PROG_DATEN.
     * PS5 Volume Bridge (HulkHogan420/ps5-volbridge README): /data/ps5vol = config.ini, eigene Ausgabe-Profile, Zugangsschlüssel der Geräte -
     * neu koppelbar, darum ohne roten Text. Die zweite Kachel VOLB00001 legt ihr Hintergrundprogramm an (nicht getestet). */
    { "PPSA90310", "Super Odyssey", "odyssey", TW("dein eigenes Spiel (NSP/XCI) und deine prod.keys von deiner Switch", "your own game (NSP/XCI) and your prod.keys from your Switch") },
    { "PPSA91085", "PS5 Volume Bridge", "ps5vol", NULL, NULL },
    /* NEU 1.9 (Wächter 05.-22.12.2026, Notiz areas/ps5-cleanup-ueberwachung; da_Chris86 22.12.2026 19:30 "die neuen Wächterfunde bauen wir
     * noch bitte mit ein"): Datenordner, deren Namen nicht zur App passen - je laut Quellcode bzw. README der App (Quelle in der Notiz) */
    { "PPSA99461", "Ghost Play", "ghostplay", NULL, NULL },                    /* theghostonline1/Ghost-Play README */
    { "PPSA99490", "Ghost Launcher", "ghostlauncher", NULL, NULL },            /* theghostonline1/Ghost-Launcher src/data/install.js */
    { "PPSA99460", "Ghost Stream", "ps5stream", NULL, NULL },                  /* Ghost-Launcher-Quellcode: Ghost Stream nutzt /data/ps5stream */
    { "PPSA91290", "WheelPad", "wheelprobe", NULL, NULL },                     /* Shadow1363/WheelSupport */
    { "PPSA96505", "SmashStation Ultimate", "opensmash", TW("Spieldateien aus deinem eigenen Dump", "game files from your own dump") },   /* geeohgeesus/SmashStation-Ultimate */
    { "PPSA96464", "BarrelRollPS64", "sar-ps5", TW("Spielstände und die Spieldaten aus deinem eigenen ROM", "saves and the game data made from your own ROM") },   /* geeohgeesus/BRPS64 */
    { "PPSA99021", "Mariachii", "mariachii", TW("deine ROMs", "your ROMs") },  /* mihawk-99/PS5_Mariachii */
    { "PPSA77450", "Disc Dumper", "disc dumps", TW("Spieldateien aus deinem eigenen Disc-Abbild", "game files from your own disc image") },   /* Spolaryzowany/Disc-Dumper-PS5 */
    { "PPSA99587", "PS5 PC Game Launcher", "ps5steam", TW("deine Windows-Umgebung mit Steam-Anmeldung und Spielen", "your Windows environment with Steam sign-in and games") },   /* alter Name vor der Umbenennung (sysophelper-droid/ps5pcgl) */
    { "PPSA99060", "EarthRitu", "nimbus", NULL, NULL },                        /* ProsperoStore-Katalog/Quellcode: /data/nimbus */
    { "PPSA99813", "Prospero Chain", "AstralChain", NULL, NULL },              /* FSKiller/Prospero-Chain */
    { "PPSA99732", "ChaosControl 2", "chaoscontrol-2", TW("Spieldateien aus deinem eigenen Dump", "game files from your own dump") },   /* BaZZtian/ChaosControl-2-Battle */
    { "PPSA99033", "Supermodel", "supermodel", TW("deine ROMs", "your ROMs") },
    { "PPSA99888", "MHGURecomp PS5", "mhgu", TW("Spieldateien aus deinem eigenen Dump", "game files from your own dump") },
    { "PPSA98720", "Breath of the Wild VR", "botwvr", TW("Spieldateien aus deinem eigenen Dump", "game files from your own dump") },
    { "PPSA88127", "ApazPlayer", "apazplayer", NULL, NULL },
    { "PPSA97350", "PS5VR", "ps5vr", NULL, NULL },
    { "PPSA98649", "OdinStation", "OdinStation", NULL, NULL },
    /* NEU 2.0 (Wächter 26.12.2026): NextPort Store (youss17x/nextport-store v1.0.3, README: Ordner /data/homebrew/PPSA13099) - src/np_types.h
     * NP_DATA_DIR "/data/nextport" (config.json, favorites.json, catalog_cache.json, cache/), src/np_bgft_helper.c NP_HELPER_LOG
     * "/data/nextport/bgft_helper.log". Die Downloads liegen im gemeinsamen /data/pkg (NP_PKG_DIR) - der gehört NextPort nicht allein. */
    { "PPSA13099", "NextPort Store", "nextport", NULL, NULL },
    /* NEU 2.0 (Wächter 28./29.12.2026, je Quelle dort): neue Apps, deren Ordner anders heißt als die App oder in dem etwas Eigenes liegt.
     * Debrid Manager (docs/TECHNICAL.md): Downloads und Disc-Abbilder, dazu die Schlüssel der Anbieter. ActionSTORE PS3 (native/src).
     * HotelSuite3 (src/platform/platform_ps5.h), MikuPan, ReiPan (README): Spielstände und das eigene Spiel - rot. Ultimate IPTV: die ELF-Fassung
     * legt ihre Kachel unter einer zweiten Nummer an (starter/main.c make_tile), beide nutzen denselben Ordner */
    { "PPSA83626", "Debrid Manager", "debrid-manager", TW("deine gespeicherten Dateien", "your saved files") },
    { "PPSA99424", "ActionSTORE PS3", "ps3store", NULL, NULL },
    { "PPSA99438", "HotelSuite3", "lm3recomp", TW("Spielstände und die Spieldateien aus deiner eigenen Kopie des Spiels", "saves and the game files from your own copy of the game") },
    { "PPSA39390", "MikuPan PS5", "MikuPan", TW("Spielstände und die Spieldateien aus deiner eigenen Kopie des Spiels", "saves and the game files from your own copy of the game") },
    { "PPSA39393", "ReiPan PS5", "ReiPan", TW("Spielstände und die Spieldateien aus deiner eigenen Kopie des Spiels", "saves and the game files from your own copy of the game") },
    { "PPSA98686", "Ultimate IPTV", "ultimateiptv", NULL, NULL },
    { "UIPT00001", "Ultimate IPTV", "ultimateiptv", NULL, NULL },
    { "PPSA99362", "PS5 Guard", "ps5guard", NULL, NULL },
    /* NEU 2.0 (Wächter 30.12.2026, READMEs gelesen; da_Chris86 22:32): Prospero Horizon (canersin/prospero-horizon) - Welten, Einstellungen, Spieldateien
     * und accounts/ (Anmeldung bei Microsoft) in /data/horizon; bis v0.1.0-alpha.3 mit der Nummer PPSA99264, derselbe Ordner. BuzzCast
     * (Free-Pass/BuzzCast-PS5-Installer): /data/buzzcast-installer = die ursprüngliche Programmdatei von PS5SX3 (PPSA99303). PartyLink
     * steht ohne Kennung in PROG_DATEN: PPSA99501 trägt laut namensliste/titel_homebrew.tsv auch "YouTube TV" */
    { "PPSA99364", "Prospero Horizon", "horizon", TW("deine Minecraft-Welten und deine Microsoft-Anmeldung", "your Minecraft worlds and your Microsoft sign-in") },
    { "PPSA99264", "Prospero Horizon", "horizon", TW("deine Minecraft-Welten und deine Microsoft-Anmeldung", "your Minecraft worlds and your Microsoft sign-in") },
    { "PPSA99468", "BuzzCast PS5 Installer", "buzzcast-installer", TW("deine ursprünglichen Programmdateien von PS5SX3", "your original program files of PS5SX3") },
    /* NEU 2.1 (Wächter 01.01.2027, READMEs und Quelltext gelesen): Ordner, die anders heißen als die App oder in denen etwas Eigenes liegt.
     * Exiled Kingdoms Recompiled (Aykoth): /data/ek-java mit der eigenen Spieldatei und user/ = Spielstände. Majora's Mask 3D Recompiled
     * (Aykoth, aus TriAevum): /data/triaevum/mm3d mit den eigenen Spieldaten und Spielständen. FruityStation (luvmyrice): /data/fruitystation
     * = FL Studio samt Projekten ("never delete it once it holds your projects"). ActionSTORE Switch ist der umbenannte Switch Store
     * mit neuer Nummer, ActionSTORE (DoctorXGR, Nachfolger aller vier Läden): /data/actionstore. Nicht nötig: TyzenTube (legt alles im
     * eigenen Speicher der App ab, /download0/hui), TeW (Quelltext nicht öffentlich, nennt keinen Ordner) */
    { "PPSA99879", "Exiled Kingdoms Recompiled", "ek-java", TW("Spielstände und die Spieldateien aus deiner eigenen Kopie des Spiels", "saves and the game files from your own copy of the game") },
    { "PPSA83150", "Majora's Mask 3D / Ocarina of Time 3D Recompiled", "triaevum", TW("Spielstände und die Spieldateien aus deiner eigenen Kopie des Spiels", "saves and the game files from your own copy of the game") },   /* zwei Apps, ein Ordner - siehe unten */
    { "FAKE20260", "FruityStation", "fruitystation", TW("deine gespeicherten Dateien", "your saved files") },
    { "PPSA99422", "ActionSTORE Switch", "switchstore", NULL, NULL },
    { "PPSA99425", "ActionSTORE", "actionstore", NULL, NULL },
    /* NEU 2.1 (Wächter 02.01.2027, READMEs gelesen; da_Chris86 19:19 "das bitte noch hinzunehmen"). Ein " / " im Namen heißt: verschiedene Apps teilen sich den Ordner -
     * sind beide installiert, gehört er keiner allein und geht nie mit nur einer weg (kennung_bilder.c, Schritt 1b).
     * Ocarina of Time 3D (Aykoth): /data/triaevum/oot3d neben mm3d. Project Ura (ProjectUra/PS5_ProjectUra): der eigene Dump liegt in /data/longshot, dem Ordner von
     * PS5 Longshot Plus, Spielstände und Einstellungen in /data/ura/player. PS5LM Strata (drix93/ps5-strata-lm): "shares /data/PS5LM/models" mit PS5LM Plus, dazu
     * /data/ps5-drive. Lmkg TV (cptlamarca/lmkg-tv): /data/lmkg-tv, bis v1.4.1 mit der Nummer PPSA97801 */
    { "PPSA83151", "Majora's Mask 3D / Ocarina of Time 3D Recompiled", "triaevum", TW("Spielstände und die Spieldateien aus deiner eigenen Kopie des Spiels", "saves and the game files from your own copy of the game") },
    { "PPSA99198", "PS5 Longshot Plus / Project Ura", "longshot", TW("Spieldateien aus deinem eigenen Dump", "game files from your own dump") },
    { "PPSA99796", "PS5 Longshot Plus / Project Ura", "longshot", TW("Spieldateien aus deinem eigenen Dump", "game files from your own dump") },
    { "PPSA99796", "Project Ura", "ura", TW("Spielstände und die Spieldateien aus deiner eigenen Kopie des Spiels", "saves and the game files from your own copy of the game") },
    { "PPSA99581", "PS5LM Plus / PS5LM Strata", "PS5LM", NULL, NULL },
    { "PPSA99582", "PS5LM Plus / PS5LM Strata", "PS5LM", NULL, NULL },
    { "PPSA99582", "PS5LM Strata", "ps5-drive", NULL, NULL },
    { "PPSA74210", "Lmkg TV", "lmkg-tv", NULL, NULL },
    { "PPSA97801", "Lmkg TV", "lmkg-tv", NULL, NULL },
    { NULL, NULL, NULL, NULL, NULL } };
/* NEU 1.0.10 (da_Chris86 11.11.2026, universelle Erkennung): REZEPT der Programme ohne Kachel (ELF-Payloads, etaHEN-Plugins, lose eboot.bin).
 * Jedes Programm hat den Ordner, in den es schreibt, im Klartext in seiner Datei stehen ("/data/ps5upload/..."). rezept_payloads liest die
 * Programmdateien in den Homebrew-Zonen (/data, oben auf USB und M.2) und merkt sich je Programm seinen eigenen Ordner: den, den es am
 * häufigsten nennt (gemeinsame Ordner wie homebrew, etaHEN, games zählen nie). Ordner -> Programmname. Gilt nur für die laufende Suche. */
typedef struct { const char *name, *id; } rez_prog;   /* id: Kennung der Kachel, wenn das Programm zu einer gehört (sonst NULL) */
static mtab REZ;
static bool REZ_AN = false;
static kern *REZ_K = NULL;
static mtab REZ_ALLE;        /* NEU 1.3 (PS5-Test 21.11.2026): Ordner -> sliste* aller Programme, die ihn klar als eigenen haben ("Name\tKennung") - auch wenn es zwei sind */
/* NEU 1.8 (da_Chris86 12.12.2026 21:26, PS5 Center und PS5 Backup Center: "Universell bitte"): jede Programmdatei, die das Rezept ganz gelesen
 * hat, bekommt einen Schlüssel (Größe und Prüfwert über den ganzen Inhalt). Liegt dieselbe Datei im Ordner einer installierten App
 * (/data/homebrew/<Kennung>/...), bringt diese App sie mit - eine Kopie anderswo (Payload Manager, Stick) gehört dann zu dieser App
 * (bzw. zu allen Apps, die sie mitbringen). Keine Liste einzelner Apps, nur der Vergleich der Dateien. */
static mtab PROG_SCHL;       /* Pfad -> Schlüssel "Größe:Prüfwert" (nur ganz gelesene Programmdateien) */
static mtab PROG_APPS;       /* Schlüssel -> sliste* der Kennungen installierter Apps, in deren Ordner diese Datei liegt */
static mtab PROG_NENNT;      /* NEU 1.8: Pfad -> "|Ordner|Ordner|...|" - alle /data-Ordner, die diese ganz gelesene Programmdatei nennt */
static mtab PROG_ALLE;       /* jede gesammelte Programmdatei, gelesen oder nicht (Prüfung 667: eine nicht gelesene darf nicht übersehen werden) */
static mtab REZ_GENANNT;     /* Codex-Prüfung 156: jeder Ordner, den irgendein gelesenes Programm nennt (auch ohne klaren Gewinner) */
static bool REZ_UNVOLL = false; static char REZ_GRUND[240]; static int REZ_GRUENDE;   /* NEU 1.9 (da_Chris86 23.12.2026): Protokoll nennt, warum nicht alles lesbar war */
static void rez_unvoll(const char *was, const char *pfad, const char *name)
{
    REZ_UNVOLL = true; REZ_GRUENDE++;
    if (!REZ_GRUND[0]) snprintf(REZ_GRUND, sizeof REZ_GRUND, "%s: %s%s%s", was, pfad ? pfad : "", name ? "/" : "", name ? name : "");
}   /* Codex-Prüfung 157: nicht alles Genannte erfasst - dann keine Aussage "von keinem Programm genannt" */   /* Codex-Prüfung 155: der Inhalt liegt im Speicher dieser Suche - mit ihr vergessen (kern_rezept_frei) */
static const rez_prog *rezept_eintrag(const char *ordner)
{
    if (!REZ_AN || !ordner || !ordner[0]) return NULL;
    return mt_hole(&REZ, ordner);
}
static const char *rezept_programm(const char *ordner) { const rez_prog *r = rezept_eintrag(ordner); return r ? r->name : NULL; }
bool kern_rezept_aktiv(void) { return REZ_AN; }
void kern_rezept_aus(void) { REZ_AN = false; REZ_UNVOLL = false; REZ = mt_neu(true); REZ_ALLE = mt_neu(true); REZ_GENANNT = mt_neu(true); REZ_K = NULL;
                             PROG_SCHL = mt_neu(false); PROG_APPS = mt_neu(true); PROG_ALLE = mt_neu(false); PROG_NENNT = mt_neu(false); }   /* NEU 1.8; Prüfung 668: Pfade mit Groß/Klein */
/* NEU 1.8 (Blindtest 12.12.2026): true = das Rezept hat diese Programmdatei ganz gelesen und sie nennt den Ordner /data/<ordner> NICHT */
static bool prog_nennt_nicht(const char *pfad, const char *ordner)
{
    if (getenv("TEST_OHNE_NENNT")) return false;   /* nur Test (Lauf 13): beweist, dass die große Datei wirklich nicht gelesen wurde */
    const char *s = pfad && ordner && ordner[0] && !strchr(ordner, '/') && !strchr(ordner, '|') ? mt_hole(&PROG_NENNT, pfad) : NULL;   /* '|' trennt die gemerkten Namen (Prüfung 767 P3-3): im Zweifel "nennt" */
    if (!s) return false;
    size_t n = strlen(ordner);
    /* Prüfung 668 (P2): ohne Groß/Klein - das Rezept merkt sich je Name nur die zuerst gesehene Schreibweise; Prüfung 669: mit demselben
     * Vergleich wie seine Tabelle (txt_gleich_ci, auch Umlaute und andere Schriften) */
    (void)n;
    char w[260];
    for (const char *p = strchr(s, '|'); p && p[1]; p = strchr(p + 1, '|')) {
        const char *e = strchr(p + 1, '|'); size_t l = e ? (size_t)(e - p - 1) : strlen(p + 1);
        if (l >= sizeof w) return false;   /* zu lang: im Zweifel "nennt" */
        memcpy(w, p + 1, l); w[l] = 0;
        if (txt_gleich_ci(w, ordner)) return false;
    }
    return true;
}
/* NEU 1.9 (Zuordnungs-Test .102 17.12.2026: homebrew/kodi-psmc stand unter Sonstiges "neu herunterladen"): Daten-Ordner bekannter Apps IN
 * /data/homebrew (kein Kennungs-Ordner), je im Quellcode belegt - getrennt von APP_DATEN, dort zählt ein gleichnamiger Ordner in homebrew nie
 * (Codex-Prüfung 137). PS5MC (Kodi 22, Notedop/xbmc-ps5 xbmc/platform/ps5/main.cpp HOME_PATH "/data/homebrew/kodi-psmc", darin .kodi =
 * Kodis Benutzerordner mit Einstellungen, Add-ons und Mediathek). Gebraucht für: die feste Zuordnung zur Kachel mit dieser Kennung
 * (besitzer_teil), ohne die App unter Apps mit "gehört zu" (bereiche_107, kern_art.c), rot mit dem, was darin liegt (kern_art.c wichtig_was). */
static const app_daten HB_DATEN[] = {
    { "PPSA99420", "PS5MC (Kodi)", "kodi-psmc", TW("deine Add-ons und Mediathek", "your add-ons and media library") },
    /* NEU 1.9 (.102 20.12.2026: homebrew/dev.conf stand unter Sonstiges "neu herunterladen"): MihawkOS (PPSA99170) nennt die Datei in seiner
     * Programmdatei: "/data/homebrew/dev.conf is missing ... and the access daemon stops without it" (DEV_SERVER=127.0.0.1, DEV_PORT=8080) */
    { "PPSA99170", "MihawkOS", "dev.conf", NULL, NULL },
    { NULL, NULL, NULL, NULL, NULL }
};
const char *kern_hb_app(const char *ordner, const char **id, const char **wichtig)
{
    if (id) *id = NULL;
    if (wichtig) *wichtig = NULL;
    if (!ordner) return NULL;
    for (int i = 0; HB_DATEN[i].id; i++) if (h_gleich(ordner, HB_DATEN[i].ordner)) {
        if (id) *id = HB_DATEN[i].id;
        if (wichtig && HB_DATEN[i].w_de) *wichtig = T(HB_DATEN[i].w_de, HB_DATEN[i].w_en);
        return HB_DATEN[i].app;
    }
    return NULL;
}
/* NEU 1.8: Kennungen der installierten Apps, die genau diese Programmdatei mitbringen (NULL = keine bzw. nicht ganz gelesen) */
static const sliste *prog_apps(const char *pfad)
{
    const char *s = pfad ? mt_hole(&PROG_SCHL, pfad) : NULL;
    return s ? mt_hole(&PROG_APPS, s) : NULL;
}
bool kern_rezept_genannt(const char *ordner) { return !REZ_AN || REZ_UNVOLL || !ordner || mt_hat(&REZ_GENANNT, ordner); }   /* im Zweifel: genannt */
void kern_rezept_frei(kern *k) { if (k && k == REZ_K) kern_rezept_aus(); }
/* NEU 1.0.10: alle Kennungen, denen ein Ordner gehört (ein Ordner kann zu zwei Kacheln gehören, z. B. prospero-win). Anzahl, höchstens max */
int kern_bekannte_app_ids(const char *ordner, const char **ids, int max)
{
    int n = 0;
    if (!ordner) return 0;
    for (int i = 0; APP_DATEN[i].id && n < max; i++) if (h_gleich(ordner, APP_DATEN[i].ordner)) {
        bool schon = false;
        for (int j = 0; j < n; j++) if (!strcmp(ids[j], APP_DATEN[i].id)) schon = true;
        if (!schon) ids[n++] = APP_DATEN[i].id;
    }
    return n;   /* Codex-Prüfung 156: das Rezept macht nie eine feste Zuordnung zu einer Kachel - das bleibt beleg_aus_programmen */
}
/* NEU 1.6 (Rückmeldungen 1.3-1.5, 07.12.2026: in 219 Protokollen steht "Ordner unter Sonstiges", am häufigsten Dateien und Ordner von Payloads
 * ohne Kachel): Namen direkt in /user/data, die ein Payload anlegt - je im Quellcode bzw. in der Programmdatei belegt. Gilt wie APP_DATEN
 * (unter Apps statt Sonstiges, "gehört zu ..."), nur ohne Kennung: eine feste Zuordnung zu einer Kachel gibt es dafür nicht. */
typedef struct { const char *muster, *app, *w_de, *w_en; } prog_daten;
static const prog_daten PROG_DATEN[] = {
    /* VIVR / Frame Generation für GTA VI (thenayr/vivr native/vivr_migrate.inc VIVR_OURS: was ältere Fassungen direkt in /data legten; neu in
     * /data/vivr). Prüfung 628: die Dateien des Grafiktreibers (VIVR_DRIVER: ps5-lsfg-agc.txt, ps5-lsfg-dbg.txt, ps5-isa*, ps5-devmem.txt,
     * ps5-hang*) zählt VIVR selbst nicht zu sich - sie bleiben "Inhalt unklar" */
    /* Test auf der Testkonsole 16.12.2026: auto-mvfg120.elf (Swordpdf/ps5-mvfg 0.9) legt ps5-fg-auto.pid, ps5-fg-autoarm, ps5-fg-patch-noblur
     * und ps5-fg-preset-auto an - dieselben Namen wie ältere VIVR-Fassungen (vivr_migrate.inc). Beide möglich: beide nennen, nicht raten */
    { "(?i)^ps5-fg-.*$", "VIVR / ps5-mvfg (GTA VI)", NULL, NULL },
    /* NEU 1.9 (Zuordnungs-Test .102 17.12.2026: /data/ps5-fg stand unter Sonstiges "Inhalt unklar"): auto-mvfg120.elf (ps5-mvfg) nennt
     * "/data/ps5-fg" und schreibt darin settings.txt, settings.applied, report.zip, report-prev.zip ("%s/settings.applied") - sein zweiter
     * Ordner neben ps5-framegen-logs (das Rezept nimmt je Programm nur den meistgenannten). Nur ps5-mvfg: VIVR legt seine Dateien in
     * /data/vivr (thenayr/vivr native/vivr_dir.h VIVR_DIR), die ps5-fg-* in /data selbst sind laut vivr_dirs.inc die von ps5-mvfg */
    { "(?i)^ps5-fg$", "ps5-mvfg (GTA VI)", NULL, NULL },
    /* NEU 1.9 (Zuordnungs-Test .102 17.12.2026, Stufe C: Programmdateien aus dem Payload Manager genommen - diese Ordner standen dann unter
     * Sonstiges, obwohl ihre Programme sie im Klartext nennen; mit der Programmdatei ordnete sie bisher nur das Rezept zu):
     * ps5-framegen-logs (auto-mvfg120.elf, ps5-mvfg: ps5-fg-loader.txt, ps5-fg-sensors.txt ...), lpz (lpz_framegen.elf, 75x "/data/lpz"),
     * vi-patch (vi-patch.elf, 48x "/data/vi-patch"), fileden (fileden.elf, "/data/fileden"). Nur Einstellungen und Protokolle - gelb */
    { "(?i)^ps5-framegen-logs$", "ps5-mvfg (GTA VI)", NULL, NULL },
    { "(?i)^lpz$", "LPZ Framegen", NULL, NULL },
    { "(?i)^vi-patch$", "VI-Patch", NULL, NULL },
    { "(?i)^fileden$", "FileDen", NULL, NULL },
    /* NEU 1.9 (Rückmelde-Protokolle 18.12.2026, in 1.8 unter Sonstiges): /data/linuxdebug nennen die Linux-Lader als eigenen Ordner
     * (bazzite-bootc-loader 53x, ps5-linux-loader-all10 24x, ps5-linux-loader 9x); /data/patchdl nennt patchdl.elf (203x) */
    { "(?i)^linuxdebug$", "PS5 Linux Loader / Bazzite Loader", NULL, NULL },   /* Prüfung 696 (P3-3): beide nennen, nicht raten */
    { "(?i)^pkg-folderizer$", "PKG Folderizer", NULL, NULL },   /* Prüfung 696 (P2-1): ohne Kennung - mit Kachel über den Namen */
    /* NEU 1.9 (Wächter 18.12.2026, Prüfung 697 P2): Ghost VR (theghostonline1/Ghost-VR MANUAL.md) - Kennung PPSA99480 hat auch RadioPS5 */
    { "(?i)^ghostvr$", "Ghost VR", TW("deine Mods und deine Anmeldung bei Nexus Mods", "your mods and your Nexus Mods sign-in") },
    { "(?i)^tgovr$", "Ghost VR", NULL, NULL },
    /* NEU 2.0 (Wächter 30.12.2026): PartyLink (PXVLOMUSIC/partylink-ps5) - config.json mit der Anmeldung beim PlayStation Network */
    { "(?i)^partylink$", "PartyLink", TW("deine PSN-Anmeldung", "your PSN sign-in") },
    /* ps5upload-13.1.38.elf schreibt "/data/ps5upload_startup.log" - in 1.8 bei 60 Konsolen unter Sonstiges (ohne den Ordner ps5upload daneben) */
    { "(?i)^ps5upload_startup\\.log$", "PS5Upload", NULL, NULL },
    { "(?i)^patchdl$", "PatchDL", NULL, NULL },
    /* NEU 1.9 (Zuordnungs-Test 17.12.2026, je 12 Konsolen in den Protokollen von 1.8 unter Sonstiges): die Protokolldateien des
     * Grafiktreibers schreibt der Treiber, den VIVR und ps5-mvfg beide mitbringen (Swordpdf/ps5-mvfg driver/ps5vk_compute.c: ps5-lsfg-dbg.txt,
     * ps5-isa.txt, ps5-isa-all.txt; ps5vk_queue.c: ps5-lsfg-agc.txt, ps5-hang*; ps5vk_memory.c: ps5-devmem.txt; dieselben Namen in
     * thenayr/vivr native/tools). Prüfung 628 ließ sie "Inhalt unklar", weil VIVR sie nicht zu seinen eigenen zählt - der Treiber gehört
     * aber zu beiden Programmen; welches von beiden, ist nicht zu erkennen: beide nennen */
    { "(?i)^(ps5-lsfg-(agc|dbg)\\.txt|ps5-isa(-all)?\\.txt|ps5-devmem\\.txt|ps5-hang.*)$", "VIVR / ps5-mvfg (GTA VI)", NULL, NULL },
    { "(?i)^(?!ps5-lsfg-(agc|dbg)\\.txt)(vivr|ps5-lsfg.*|ps5-vr(-prev)?\\.txt|ps5-worker\\.txt|ps5-hotas\\.txt|ps5-(cal|cap|mv|up)-.*|ps5-chain\\.txt|ps5-dcb\\..*|ps5-fwprobe.*|ps5-golden\\.txt|ps5-heap\\.txt|ps5-m3b2b?-ran\\.txt|ps5-mod-ran\\.txt|ps5-peek\\.bin|ps5-probe.*|ps5-pssroff.*|ps5-replica\\.txt|ps5-timing\\.txt|ps5-vi-vr.*|ps5-vk-ok\\.txt)$",
      "VIVR (GTA VI)", NULL, NULL },   /* Prüfung 629: Name ohne deutsche Wörter - die Tabelle wird nicht übersetzt */
    /* NEU 2.0 (Wächter 28./29.12.2026): lose Dateien direkt in /data - Couchcord (src/main.cpp: Anmeldung bei Discord), ActionSTORE PS3 (Einstellungen) */
    { "(?i)^couchcord(-token\\.txt|-portal\\.txt|\\.log)$", "Couchcord", NULL, NULL },
    { "(?i)^ps3store\\.conf$", "ActionSTORE PS3", NULL, NULL },
    { "(?i)^ura-llvm-test\\.log$", "Project Ura", NULL, NULL },   /* NEU 2.1 (Wächter 02.01.2027): README, Abschnitt STOPPED */
    { "(?i)^y2jb-installer$", "Y2JB Installer", NULL, NULL },                                 /* jamesst20/ps5-y2jb-installer src/paths.h */
    { "(?i)^\\.orbit-drive.*$", "Orbit Store", NULL, NULL },                                    /* orbit_store_v1.9.7.elf: ".orbit-drive", ".orbit-drive-%s.tmp" */
    { "(?i)^save_files$", "garlic-savemgr", TW("Spielstände, die garlic gerade bearbeitet", "saves garlic is working on") },   /* garlic-savemgr_v2.0.elf: /data/save_files */
    { "(?i)^garlic-savemgr\\.instance\\.lock$", "garlic-savemgr", NULL, NULL },                /* garlic-savemgr_v2.0.elf */
    { "(?i)^leonida_loader\\.log$", "Leonida Loader", NULL, NULL },                            /* bizkut/OpenLeonidaLoader LeonidaLoader/source/main.c */
    { "(?i)^leonida$", "Leonida Loader", NULL, NULL },                                         /* LeonidaLoader_v0.5b.elf: /data/leonida */
    { "(?i)^legacy_jb(\\.prev)?\\.log$", "LegacyJB", NULL, NULL },                             /* Phoenixx1202/LegacyJB legacyjb/source/main.cpp LEGACY_LOG_PATH */
    { "(?i)^PS5SXHelper\\..*$", "PS5SX2", NULL, NULL },                                         /* Swordpdf/PS5SX2 ps5/dischelper/helper-host/main.c: /data/PS5SXHelper.lock */
    { "(?i)^(gtavi-unlockfps(\\.pid)?|vicetuner)$", "ViceTuner (GTA VI FPS Unlocker)", NULL, NULL },   /* HSgod/ps5-fpsunlocker-gta6 README: /data/vicetuner, früher /data/gtavi-unlockfps */
    { "(?i)^ps5dm$", "PS5 Download Manager", NULL, NULL },                                      /* jpemendonca/PS5-Download-Manager README: /data/ps5dm/ps5dm.txt */
    /* NEU 1.9 (Zuordnungs-Test 17.12.2026, 54 Konsolen unter Sonstiges): garlic-worker (earthonion/garlic-worker src/ps5/savedata.c) hängt
     * beim Entschlüsseln/Neu-Signieren von Spielständen kurz einen Spielstand unter /data/garlic_mnt bzw. /data/garlic_mnt_w<N> ein
     * (sceFsMountSaveData; alte Reste hängt es beim Start selbst wieder aus). Leer ist der Einhängepunkt harmlos (gelb, wird neu
     * angelegt); liegt gerade ein Spielstand darin, gilt er über die Angabe als wichtig (rot, nur einzeln) - nichts darin wegwerfen. */
    { "(?i)^garlic_mnt(_w[0-9]+)?$", "garlic-worker", TW("Spielstände, die garlic gerade bearbeitet", "saves garlic is working on") },
    /* NEU 1.9 (da_Chris86 20.12.2026 21:30: "unter Sonstiges ist vieles durcheinander ... die Daten liegen ja schon auf der Hand, wir
     * müssen es nur richtig lesen"): Namen, die in den Rückmelde-Protokollen 1.3-1.8 am häufigsten unter "Ordner unter Sonstiges" standen
     * (1571 Protokolle, Zahl = Konsolen), je belegt: der Name steht im Klartext in der Programmdatei (626 Programme gelesen: .102, ProsperoStore-
     * Katalog, Payload-Liste itsPLK, JobeesLair, nexgen999-Liste) oder im Quellcode auf GitHub. Liste mit Belegen: Versionen/1.9/Tests/
     * zuordnung_sonstiges_2026-12-20.csv. Allgemeine Ablagen (downloads, logs, tmp, pkgs ...) bewusst nicht - sie gehören keinem Programm allein. */
    { "(?i)^download0$", "Y2JB Installer", NULL, NULL },                                         /* 262: jamesst20/ps5-y2jb-installer src/device/download0.c */
    { "(?i)^y2jb_update\\.zip$", "Y2JB Updater", NULL, NULL },                                  /* 21: itsPLK/y2jb-updater */
    { "(?i)^rpcs3(-ps5)?$", "RPCS3 PS5", NULL, NULL },                                          /* 96+25: lavavex/rpcs3-PS5; ps5directo: "PS3UPDAT.PUP a /data/rpcs3/" */
    { "(?i)^kstuff[-_].*\\.(log|lock)$", "kstuff", NULL, NULL },   /* NEU 2.0 (Arbeitsplan Punkt 9 c, Prüfung 744 P2-1): auch kstuff_p3.log von KStuff-NG für 14.42 (Name steht in kstuff.elf) */                                   /* 83+30+21: kstuff-startup.log, kstuff-loader.log, kstuff-backpork-monitor.lock (Soonniicc/kstuff-a53) */
    { "(?i)^nexHEN$", "nexHEN", NULL, NULL },                                                   /* 25: Datenordner laut ItsJokerZz/nexHEN README (kern_art.c) */
    { "(?i)^dkb-ps5$", "eow-ps5-recomp / orb-ps5-recomp", NULL, NULL },                       /* 83: Cloudiny/eow-ps5-recomp, Cloudiny/orb-ps5-recomp scripts/deploy_ftp.py */
    { "(?i)^poords4$", "PoorDS4", NULL, NULL },                                                 /* 75: PoorDS4 "/data/poords4/game-pad-bridge-last.txt" */
    { "(?i)^web-browser-fullscreen\\.ini$", "ps5-web-browser-fullscreen", NULL, NULL },        /* 72: ps5-web-browser-fullscreen (WFM und Disk Space Analyzer lesen sie nur) */
    { "(?i)^ps5browser(-native-startup\\.log)?$", "PS5 Browser", NULL, NULL },                 /* 69+51: PS5 Browser "/data/ps5browser-native-startup.log" */
    { "(?i)^trophies360$", "Grand Theft Auto IV (Xbox 360)", TW("deine gespeicherten Dateien", "your saved files") },   /* Prüfung 713 P3-5 */                     /* 69: "/data/trophies360" */
    { "(?i)^padrino-update$", "Padrino Store", NULL, NULL },                                    /* 65: B4ckd0orl/Padrino-Store app/state/install-location.js */
    { "(?i)^torbox-ps5$", "TorBox Downloader", NULL, NULL },                                    /* 60: "/data/torbox-ps5" */
    { "(?i)^prospero-disk$", "Prospero Disk", NULL, NULL },                                     /* 45 */
    { "(?i)^JobeesLair$", "JobeesLair", NULL, NULL },                                           /* 42: CONTROL_DIR "/data/JobeesLair/update" */
    { "(?i)^titan-core$", "TITAN CORE", NULL, NULL },                                           /* 41: TITAN-CORE-v1.0.elf "/data/titan-core/ampr/" */
    { "(?i)^forwarder-manager$", "Forwarder Manager", NULL, NULL },                             /* 40 */
    { "(?i)^pegasus-dl$", "Pegasus DL", NULL, NULL },                                           /* 39: pegasus-ps5/pegasus-dl */
    { "(?i)^nfs-blackbox$", "NFS Most Wanted (SpeedBreaker)", NULL, NULL },                    /* 38: "/data/nfs-blackbox" */
    { "(?i)^prefbar$", "PrefBar", NULL, NULL },                                                 /* 36 */
    { "(?i)^GTA6_TR$", "ViceLauncher", NULL, NULL },                                            /* 31: LuckyHead11/ViceLauncher Data/mod-rules.json */
    { "(?i)^PS5SX2-Installer$", "PS5SX2", NULL, NULL },                                         /* 31: "/data/PS5SX2-Installer" */
    { "(?i)^mpcps5$", "Media Player Classic PS5", NULL, NULL },                                 /* 31 */
    { "(?i)^davinci-core$", "Davinci Core", NULL, NULL },                                       /* 30: Davinci-Core-v1.0.1.elf "/data/davinci-core/ampr/" */
    { "(?i)^odyssey-ps5$", "Super Odyssey", NULL, NULL },                                       /* 30: ProsperoStore-Katalog apps/PPSA90310.json */
    { "(?i)^(machete\\.log|machete_pfs_helper\\.log|machete_pfs_ready|MacheteSVG)$", "Machete Save Manager", NULL, NULL },
    { "(?i)^save_staging$", "Machete Save Manager", TW("deine gespeicherten Dateien", "your saved files") },   /* Prüfung 713 P3-5: Spielstände in Arbeit */   /* 29+10+8+8+5 */
    { "(?i)^ps5mc$", "PS5MC (Kodi)", TW("deine Add-ons und Mediathek", "your add-ons and media library") },   /* Prüfung 713 P3-5: wie kodi-psmc */                                              /* 28: "/data/ps5mc/kodi21" */
    { "(?i)^GTA6Menu(Loader\\.log)?$", "GTA6 Menu", NULL, NULL },                               /* 28+15 */
    { "(?i)^jewelcase(-scan\\.txt|-index\\.txt)?$", "Jewel Case", NULL, NULL },                 /* 27 je: "/data/jewelcase-scan.txt" */
    { "(?i)^disk-space-analyzer$", "Disk Space Analyzer", NULL, NULL },                         /* 27: "Kept by the payload in /data/disk-space-analyzer/settings.json" */
    { "(?i)^anypad$", "any pad", NULL, NULL },                                                  /* 26 */
    { "(?i)^CommonFPS_.*\\.log$", "Common FPS for PS5", NULL, NULL },                           /* 25: porhe911/Common-FPS-for-PS5 */
    { "(?i)^arcade-startup\\.log$", "Arcade Gallery", NULL, NULL },                             /* 25 */
    { "(?i)^patch-radar$", "Patch Radar", NULL, NULL },                                         /* 25 */
    { "(?i)^ps5upload-play$", "PS5Upload Play", NULL, NULL },                                   /* 25 */
    { "(?i)^ps5lin_probe\\.log$", "PS5 Linux Loader", NULL, NULL },                             /* 24: PS5 Pro 12.xx Linux Loader */
    { "(?i)^fwprobe\\.txt$", "VIVR / ps5-vicefx (GTA VI)", NULL, NULL },                        /* 23: thenayr/vivr, windystrife/ps5-vicefx */
    { "(?i)^fsr4-results$", "ps5-fsr4", NULL, NULL },                                           /* 15: manoboi888/ps5-fsr4 */
    { "(?i)^nfsu2$", "reUndr 2", NULL, NULL },                                                  /* 23: reUndr 2 (NFS Underground 2) */
    { "(?i)^hearbridge$", "HearBridge", NULL, NULL },                                           /* 22: X-F1REBALL-X/HearBridge-PS5 */
    { "(?i)^(ps5_homebrew_launcher\\.log|launcher5)$", "Launcher5", NULL, NULL },               /* 22+16: launcher5_v2.5.14.elf */
    { "(?i)^ghostcontrol-app-service$", "GhostControl", NULL, NULL },                           /* 21: StonedModder/Ghostcontrol-PS5-USB-Controller-Patcher */
    { "(?i)^kinect-tracker.*$", "TrinityX360", NULL, NULL },                                    /* 20+19+19: TrinityX360 "/data/kinect-tracker.log" */
    { "(?i)^(pbc-backup-center|PBC Backup)$", "PS5 Backup Center", TW("deine gespeicherten Dateien", "your saved files") },   /* Prüfung 713 P3-5 */                /* 20+13: consolecenterstudio/ps5-backup-center */
    { "(?i)^ps5pcgamelauncher$", "PS5 PC Game Launcher", NULL, NULL },                          /* 20 */
    { "(?i)^genplus$", "Genesis Plus GX PS5", NULL, NULL },                                     /* 19 */
    { "(?i)^PS5-Cooling-Center$", "PS5 Cooling & System Center", NULL, NULL },                  /* 18: "/data/PS5-Cooling-Center/config.json" */
    { "(?i)^android-fast$", "Roblox / ProsperoBlox", NULL, NULL },                              /* 17: beide Programmdateien nennen /data/android-fast */
    { "(?i)^porpoise-move\\.txt$", "Porpoise", NULL, NULL },                                    /* 16: Porpoise "/data/porpoise-move.txt" */
    { "(?i)^mkw_trophies$", "Mario Kart World: Pit Stop", NULL, NULL },                         /* 16 */
    { "(?i)^ps5directo$", "ps5directo", NULL, NULL },                                           /* 15: jstrdev/ps5directo */
    { "(?i)^ps5screen-av3\\.txt$", "PlayBridge", NULL, NULL },                                  /* 15: ramalhoboss/PlayBridge */
    { "(?i)^ps5discord$", "PSCord", NULL, NULL },                                               /* 15 */
    { "(?i)^ps5-discord$", "ps5-discord-ng", NULL, NULL },                                      /* 14: geodox/ps5-discord-ng */
    { "(?i)^ZhiThemes$", "AniketosHEN", NULL, NULL },                                           /* 15: xS3Cx/AniketosHEN */
    { "(?i)^azimuth-ps5$", "Playmuth", NULL, NULL },                                            /* 15 */
    { "(?i)^ruffle$", "Ruffle Flash", NULL, NULL },                                             /* 14 */
    { "(?i)^prospero-hifi$", "Prospero Hi-Fi", NULL, NULL },                                    /* 13 */
    { "(?i)^jsrf-ps5$", "JSRF Unleashed", NULL, NULL },                                         /* 12 */
    { "(?i)^ps64$", "PS64", NULL, NULL },                                                       /* 12: "(/data/ps64/games)" */
    { "(?i)^droidstation5$", "Droid Station 5", NULL, NULL },                                   /* 12 */
    { "(?i)^getsu-raider$", "GETSU RAIDER", NULL, NULL },                                       /* 11 */
    /* NEU 1.9 (.102 20.12.2026, in 1.8 bei 246 Konsolen unter Sonstiges): VLC schreibt "added to /data/whitelist.txt", PSXS5 trägt sich
     * selbst ein ("desbloquea las apps de /data/whitelist.txt"); SwanStationPS5 und XPSemu nennen sie auch - eine gemeinsame Liste */
    { "(?i)^whitelist\\.txt$", "VLC / PSXS5 / SwanStationPS5 / XPSemu", NULL, NULL },
    /* NEU 1.9 (Wächter 15.12.2026, OdobGames/switch-store): Katalog-Speicher des Switch Store - über den Namen, die Kennung PPSA99420 hat auch Kodi */
    { "(?i)^switchstore(\\.conf)?$", "Switch Store / ActionSTORE Switch", NULL, NULL },
    /* NEU 2.1 (Wächter 01.01.2027): lose Protokolle direkt in /data von Exiled Kingdoms Recompiled (README: "logs are /data/JEK004-*.log") */
    { "(?i)^JEK004-.*\\.log$", "Exiled Kingdoms Recompiled", NULL, NULL },
    { NULL, NULL, NULL, NULL } };
