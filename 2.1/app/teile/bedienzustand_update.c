/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.1 - Baustein Oberfläche, Teil von app/app.c: Bedienzustand, Bildschirme, Update-Hinweis.
 * Wird von app.c eingebunden (#include) - nicht einzeln übersetzen. Aufgeteilt 26.12.2026 ohne Änderung am Code. */
/* =================================================================== Bedienzustand */
static int fokus_zone = 0;      /* 0 Bereiche, 1 Einträge */
static int fokus_bereich = 0;   /* Index in sicht[] */
/* NEU 1.0.6 (da_Chris86 28.10.2026): leere Bereiche werden nicht angezeigt (solange überhaupt etwas gefunden wurde) */
static int sicht[KAT_ANZ], sicht_n = 0;
/* dlg_fokus - Dialog: 0 sicher, 1 gefährlich  |  Text: 0 Feld, 1 Abbrechen, 2 OK (oben deklariert) */
static int dlg_gesehen = 0;
static Uint32 dlg_seit = 0;    /* kurz nach dem Erscheinen einer Frage zählt ✕ nicht (kein versehentliches Doppel-Drücken) */
static bool protokoll_offen = false; static int prot_scroll = 0;
static bool tastatur_offen = false, tastatur_gesehen = false; static Uint32 tastatur_seit = 0;
static Uint32 kreis_seit = 0;   /* ○ gehalten seit */
static bool laeuft = true;
static char hinweis_kurz[1024];  static Uint32 hinweis_bis = 0;   /* kurze Meldung unten */
static SDL_Window *fenster;
#ifdef GPU
#ifdef TV_TEST
static void (*tvb_haken)(void);   /* tvbild_test.h: das fertige Bild lesen, bevor es gezeigt wird */
#endif
static void fenster_zeigen(void)
{
    gz_ende();
#ifdef TV_TEST
    if (tvb_haken) tvb_haken();
#endif
    plattform_gpu_zeigen();
}
static void ziel_speichern_bmp(const char *p)   /* NEU 2.0: die Fläche des Grafikchips (4K: 3840 x 2160) */
{
    float sk = gz_skala(); int w = (int)(BREITE * sk + .5f), h = (int)(HOEHE * sk + .5f);
    unsigned char *b = malloc((size_t)w * h * 4); if (!b) return;
    gz_ende();
    if (gz_lesen(b, &w, &h)) { SDL_Surface *o = SDL_CreateRGBSurfaceWithFormatFrom(b, w, h, 32, w * 4, SDL_PIXELFORMAT_RGBA32); if (o) { SDL_SaveBMP(o, p); SDL_FreeSurface_echt(o); } }
    free(b);
}
#else
static void fenster_zeigen(void) { SDL_UpdateWindowSurface(fenster); }
static void ziel_speichern_bmp(const char *p) { SDL_SaveBMP(ziel, p); }
#endif

/* Codex-Prüfung 80: 0 heißt "keine Meldung" - fiele das Ende beim Überlauf der Uhr genau auf 0, stünde dort 1 */
static void hinweis_dauer(Uint32 ms) { hinweis_bis = SDL_GetTicks() + ms; if (!hinweis_bis) hinweis_bis = 1; }
static int hinweis_nr = 0;   /* NEU 1.0.9: zählt die kurzen Meldungen (die Seite im Browser zeigt jede einmal) */
static void kurz(const char *t) { snprintf(hinweis_kurz, sizeof hinweis_kurz, "%s", t); hinweis_dauer(4000); hinweis_nr++; neu_zeichnen(); }
/* NEU 1.0.8 (Arbeitsplan 3.6, da_Chris86 05.11.2026 20:33/20:41): Testmodus wie der Haken der Windows-Fassung - beim Start an, dann wird nur
 * angeschaut; Löschen geht erst, wenn er im Options-Menü aus ist. Die App merkt sich das nicht (bei jedem Start wieder an). Damit gibt es
 * beim Veröffentlichen nur noch eine ELF. */
static bool testmodus = true;
/* NEU 1.9 (da_Chris86 23.12.2026: 14.xx nicht verlieren, aber nichts riskieren): auf einer Firmware über der höchsten selbst geprüften
 * (PS5C_FW_GEPRUEFT) bleibt der Testmodus an - nachschauen, Liste, Sichern und Protokoll gehen, Löschen und Zurückholen erst nach einem Update */
static bool fw_ungeprueft(void) { int a = 0, b = 0; return !KI.firmware[0] || sscanf(KI.firmware, "%d.%d", &a, &b) != 2 || a * 100 + b > PS5C_FW_GEPRUEFT; }   /* Prüfung 733 P3-1: nicht lesbar = ungeprüft */
static const char *fw_hinweis(void) { return a_fmt(fa, T("Firmware %s ist noch nicht geprüft – PS5 Cleanup schaut hier nur nach und sichert. Löschen und Zurückholen kommen mit einem Update, sobald sie geprüft ist.",
                                                          "Firmware %s has not been tested yet – PS5 Cleanup only looks and backs up here. Deleting and restoring will come with an update once it is tested."), KI.firmware[0] ? KI.firmware : "?"); }
static bool optionen_offen = false; static int opt_fokus = 0;
static bool si_offen; static int sp_tab; static void sicherung11(void); static bool sp_ueber(void); static void sp_oeffnen(int tab);   /* NEU 1.9 (D4) */   /* NEU 1.9: Tafel Sichern & Wiederherstellen (steht weiter unten) */   /* Options-Menü (Startseite und Auswahl) */
static Uint32 x_ruhe_bis = 0;   /* NEU 1.0.8 (PS5-Test 07.11.2026): bis dahin zählt ✕ nicht (gleich nach dem Umschalten des Testmodus) */
#ifndef NUR_LESEN
static const char *testmodus_hinweis(void) { if (fw_ungeprueft()) return fw_hinweis();   /* NEU 1.9 (14.xx) */
                                             return T("Testmodus ist an: Es wird nur angeschaut. Zum Löschen mit der Options-Taste ausschalten.",
                                                      "Test mode is on: only looking. To delete, switch it off with the Options button."); }
#endif
static void testmodus_umschalten(void)
{
#ifdef NUR_LESEN
    kurz(T("Diese Testversion schaut immer nur nach.", "This test version only ever looks."));
#else
    if (testmodus && fw_ungeprueft()) {   /* NEU 1.9 (14.xx): bleibt an */
        kurz(fw_hinweis()); hinweis_dauer(8000);
        ui_log(NULL, a_fmt(fa, TP("Testmodus bleibt an: Firmware %s ist noch nicht geprüft (höchste geprüfte %d.%02d) – nur anschauen und sichern",
                                  "Test mode stays on: firmware %s has not been tested yet (highest tested %d.%02d) – only looking and backing up"), KI.firmware[0] ? KI.firmware : "?", PS5C_FW_GEPRUEFT / 100, PS5C_FW_GEPRUEFT % 100));
        return;
    }
    testmodus = !testmodus;
    kurz(testmodus ? T("Testmodus an: Es wird nur angeschaut.", "Test mode on: only looking.")
                   : T("Testmodus aus: Löschen ist jetzt möglich – vorher fragt die App noch einmal nach.", "Test mode off: deleting is now possible – the app asks once more first."));
    ui_log(NULL, testmodus ? TP("Testmodus an – es wird nur angeschaut.", "Test mode on – only looking.")
                           : TP("Testmodus aus – Löschen ist jetzt möglich (die App fragt vorher nach).", "Test mode off – deleting is now possible (the app asks first)."));
#ifdef MITSCHNITT
    ms_zeile('I', testmodus ? "TESTMODUS an" : "TESTMODUS aus", NULL, NULL);
#endif
#endif
}
/* NEU 1.0.8 (PS5-Test 07.11.2026, da_Chris86 08:46: "Löschen konnte ich nichts ... auch wenn er aus war"): laut Mitschnitt ging der Testmodus
 * um 08:39:56 aus und in derselben Sekunde durch ein zweites ✕ wieder an (der Satz "erst nach dem Bestätigen" klang nach noch einmal ✕).
 * Jetzt schließt sich das Options-Menü gleich nach dem Umschalten, und ✕ zählt kurz danach nicht - sonst hakte ein doppeltes ✕ einen Eintrag an. */
static void testmodus_aus_menue(void)
{
    testmodus_umschalten();
    optionen_offen = false;
    x_ruhe_bis = SDL_GetTicks() + 700; if (!x_ruhe_bis) x_ruhe_bis = 1;
}

static int bereich_anzahl(int k) { int n = 0; for (int i = 0; i < K->Funde.n; i++) if (((eintrag *)K->Funde.e[i])->Kat == k) n++; return n; }
static void sicht_neu(void)
{
    sicht_n = 0;
    for (int i = 0; i < KAT_ANZ; i++) if (bereich_anzahl(ALLE_KAT[i]) > 0) sicht[sicht_n++] = ALLE_KAT[i];
    if (sicht_n == 0) for (int i = 0; i < KAT_ANZ; i++) sicht[sicht_n++] = ALLE_KAT[i];
    if (fokus_bereich >= sicht_n) fokus_bereich = sicht_n - 1;
    if (fokus_bereich < 0) fokus_bereich = 0;
}
#ifndef NUR_LESEN   /* 1.0.8: nur für "Nur Auswahl löschen" gebraucht - die Testfassungen meldeten es als unbenutzt */
static int gewaehlt_anzahl(void) { int n = 0; for (int i = 0; i < K->Funde.n; i++) if (((eintrag *)K->Funde.e[i])->Wahl) n++; return n; }
#endif

/* =================================================================== Bildschirme
 * 1.0.8 (4.5): der alte Kopf (kopf) und die alte Fußleiste (fuss) sind weg - alle Seiten nutzen kopf_neu und fuss_neu. */

/* =================================================================== NEU 1.0.8 (Arbeitsplan 4.1/4.2): Kopf, Fußleiste und Startseite
 * nach Entwurf 2 ("Start vor dem Nachschauen" und "Start nach dem Nachschauen"). Die Bedienung bleibt wie bisher. */
static void text_rechts(int xr, int y, int f, int gr, uint32_t farbe, const char *t) { text(xr - textbreite(f, gr, t), y, f, gr, farbe, t); }
/* NEU 2.0 (E-3012-07, da_Chris86 30.12.2026: "ich mache daraus Geld"): wer PS5 Cleanup irgendwo gekauft hat, sieht in den Optionen, dass es
 * nichts kostet und woher es kommt. xr = rechte Kante, xl = so weit links darf der Text beginnen; passt er nicht, wird die Schrift kleiner */
#define PS5C_ADRESSE "github.com/xXBneutzerNameXx/PS5-Cleanup"
static void opt_kostenlos(int xr, int y, int xl)
{
    const char *a = T("PS5 Cleanup ist kostenlos", "PS5 Cleanup is free"); int g1 = 24, g2 = 20;
    while (g1 > 18 && textbreite(1, g1, a) > xr - xl) g1--;
    while (g2 > 16 && textbreite(0, g2, PS5C_ADRESSE) > xr - xl) g2--;
    text_rechts(xr, y + 50, 1, g1, S_TEXT_W, a); text_rechts(xr, y + 78, 0, g2, S_TEXT2, PS5C_ADRESSE);
}
static void text_mitte(int cx, int y, int f, int gr, uint32_t farbe, const char *t) { text(cx - textbreite(f, gr, t) / 2, y, f, gr, farbe, t); }
/* Kopf: Logo, Name, Version, Hinweis-Abzeichen der Testfassungen, Schritte 1-2-3 rechts. schritt = aktueller Schritt (1..3), 4 = alle erledigt */
/* =================================================================== NEU 1.0.9: Update-Hinweis (da_Chris86 08.11.2026 01:16: bei jedem Start)
 * Beim Start fragt ein eigener Faden GitHub nach der neuesten veröffentlichten Version (plattform_neueste_version, nur lesen). Ist sie
 * neuer, steht auf der Startseite oben "Neue Version x" und einmal kommt eine kurze Meldung, wo es sie gibt. Ohne Netz oder ohne Antwort
 * passiert nichts (nur eine Zeile im Protokoll). Gespeichert wird nichts. */
static pthread_mutex_t upd_m = PTHREAD_MUTEX_INITIALIZER;
static char upd_neu[32];                /* neuere Version laut GitHub (ohne "v"), "" = keine oder unbekannt - unter upd_m */
static bool upd_gezeigt = false;        /* kurze Meldung schon gezeigt (nur Hauptfaden) */
static void upd_holen(char *v, size_t n) { pthread_mutex_lock(&upd_m); snprintf(v, n, "%s", upd_neu); pthread_mutex_unlock(&upd_m); }
/* NEU 1.3 (da_Chris86 20.11.2026: "Bekommt der Nutzer eine Info, was in 1.2 neu ist?" - bis 1.2 nur "Update x verfügbar"): die
 * wichtigsten Punkte aus den Release-Notes der neuen Version (app/upd_suche.c upd_neu_punkte), für beide Sprachen gemerkt - die Sprache
 * lässt sich jederzeit umschalten. Deutsch: die Überschriften der Punkte; Englisch: der Kurztext in Sätzen. Auf der Startseite (vor dem
 * Nachschauen) unter "Neu in x", ganz im Protokoll. */
#define UPD_PUNKTE 6
static char upd_p_de[UPD_PUNKTE][UPD_NEU_LAENGE], upd_p_en[UPD_PUNKTE][UPD_NEU_LAENGE];   /* unter upd_m */
static int upd_pn_de, upd_pn_en;                                                          /* unter upd_m */
static bool upd_en_saetze;   /* NEU 1.7: die englischen Punkte sind Sätze aus "In short:" (sonst Überschriften wie im Deutschen) - unter upd_m */
static int upd_punkte_holen(char (*p)[UPD_NEU_LAENGE], bool *saetze)   /* Punkte in der eingestellten Sprache (höchstens UPD_PUNKTE) */
{
    pthread_mutex_lock(&upd_m);
    if (saetze) *saetze = SP_EN && upd_en_saetze;
    int n = SP_EN ? upd_pn_en : upd_pn_de;
    memcpy(p, SP_EN ? upd_p_en : upd_p_de, sizeof(char[UPD_NEU_LAENGE]) * (size_t)n);
    pthread_mutex_unlock(&upd_m);
    return n;
}
/* NEU 1.8 (da_Chris86 09.12.2026: "wieso können wir das Kästchen nicht einfach so machen, dass es Live-Interaktionen zulässt?"): was der
 * Rückmelde-Server für die linke Karte und das Update-Fenster liefert (GET /karte, rueckmeldung/src/index.js) - Punkte und ein Hinweis, in
 * der Sprache beim Laden. Ohne Antwort (kein Netz, 204, Fehler) bleibt alles wie bisher (Release-Notes bzw. eingebauter Text). Unter upd_m. */
static char karte_p[UPD_PUNKTE][UPD_NEU_LAENGE], karte_hinweis[320], karte_sp[8]; static int karte_n; static bool karte_upd;
static int karte_aktuell(bool fuer_update, char (*p)[UPD_NEU_LAENGE], char *hinweis, size_t hn)   /* Punkte (Anzahl) und Hinweis - "" / 0, wenn nichts passt */
{
    pthread_mutex_lock(&upd_m);
    bool sp_ok = karte_sp[0] && !strcmp(karte_sp, sp_kuerzel());
    int n = sp_ok && karte_upd == fuer_update ? karte_n : 0;
    if (p) for (int i = 0; i < n; i++) memcpy(p[i], karte_p[i], UPD_NEU_LAENGE);
    if (hinweis && hn) snprintf(hinweis, hn, "%s", sp_ok ? karte_hinweis : "");
    pthread_mutex_unlock(&upd_m);
    return n;
}
static void karte_uebernehmen(const cJSON *j, const char *sp, bool fuer_update)   /* aus der Antwort des Servers bzw. (TV-App) vom Hintergrund */
{
    pthread_mutex_lock(&upd_m);
    karte_n = 0; karte_hinweis[0] = 0; snprintf(karte_sp, sizeof karte_sp, "%s", sp ? sp : ""); karte_upd = fuer_update;
    const cJSON *pe, *l = cJSON_GetObjectItemCaseSensitive(j, "punkte");
    cJSON_ArrayForEach(pe, l) if (karte_n < UPD_PUNKTE && cJSON_IsString(pe) && pe->valuestring[0]) snprintf(karte_p[karte_n++], UPD_NEU_LAENGE, "%s", pe->valuestring);
    const cJSON *h = cJSON_GetObjectItemCaseSensitive(j, "hinweis");
    if (cJSON_IsString(h)) snprintf(karte_hinweis, sizeof karte_hinweis, "%s", h->valuestring);
    pthread_mutex_unlock(&upd_m);
}
#ifndef ANZEIGE
/* NEU 1.8 (da_Chris86 09.12.2026 21:11: "dass Cloudflare sich einmal am Tag die aktuelle Liste holt"): aktuelle Homebrew-Namen vom
 * Rückmelde-Server (GET /namen - dort täglich aus dem ProsperoStore- und dem JobeesLair-Katalog). Die Konsole schickt nichts mit außer
 * der Programmversion im Kopf der Anfrage. Nur einmal je Lauf; ohne Antwort bleibt die eingebaute Liste (kern/kern_titel.c). */
static void namen_laden(void)
{
    static int einmal; if (__atomic_exchange_n(&einmal, 1, __ATOMIC_ACQ_REL)) return;
    char *d = NULL; size_t l = 0; char g[300] = "", z[420];
    if (!plattform_holen("https://feedback.ps5cleanup.workers.dev/namen", VERSION_NUMMER, "text/plain", &d, &l, 524288, g, sizeof g)) {
        free(d); snprintf(z, sizeof z, TP("Namensliste: keine Antwort vom Rückmelde-Server (%s) - es bleibt die eingebaute.",
                                          "Name list: no answer from the feedback server (%s) - the built-in one stays."), g);
        plattform_protokoll_zeile(z); return;
    }
    int n = kern_titel_online_setzen(d, l); free(d);
    snprintf(z, sizeof z, TP("Namensliste: %d aktuelle Homebrew-Namen vom Rückmelde-Server.", "Name list: %d current homebrew names from the feedback server."), n);
    ui_log(NULL, z);
}
static void karte_laden(const char *upd)   /* im Faden der Update-Prüfung - die Oberfläche wartet nicht darauf */
{
    char url[200], g[300] = ""; const char *sp = sp_kuerzel();
    snprintf(url, sizeof url, "https://feedback.ps5cleanup.workers.dev/karte?v=%s&sp=%s%s%s", VERSION_HAUPT, sp, upd[0] ? "&upd=" : "", upd);
    char *d = NULL; size_t l = 0;
    char z[500];
    if (!plattform_holen(url, VERSION_NUMMER, "application/json", &d, &l, 16384, g, sizeof g)) {   /* 204 (nichts hinterlegt), kein Netz: eingebauter Text */
        free(d); snprintf(z, sizeof z, TP("Startseite: kein Text vom Rückmelde-Server (%s) - es bleibt der eingebaute.", "Start page: no text from the feedback server (%s) - the built-in one stays."), g[0] ? g : "-");
        plattform_protokoll_zeile(z); return;   /* nur ins Kernel-Protokoll - der Normalfall soll die Liste nicht füllen */
    }
    cJSON *j = cJSON_ParseWithLength(d, l); free(d);
    if (!j) { plattform_protokoll_zeile(TP("Startseite: Antwort des Rückmelde-Servers nicht lesbar - es bleibt der eingebaute Text.", "Start page: feedback server answer not readable - the built-in text stays.")); return; }
    karte_uebernehmen(j, sp, upd[0] != 0);
    cJSON_Delete(j);
    pthread_mutex_lock(&upd_m); int n = karte_n; bool h = karte_hinweis[0] != 0; pthread_mutex_unlock(&upd_m);
    snprintf(z, sizeof z, TP("Startseite: %d Punkte%s vom Rückmelde-Server.", "Start page: %d points%s from the feedback server."), n, h ? TP(" und ein Hinweis", " and a notice") : "");
    ui_log(NULL, z);
}
#endif
/* was neu ist - für "Neu in x" und das Update-Fenster: zuerst der Rückmelde-Server, sonst die Release-Notes (saetze: englische Sätze) */
static int neu_punkte_update(char (*p)[UPD_NEU_LAENGE], bool *saetze)
{
    *saetze = false;
    int n = karte_aktuell(true, p, NULL, 0);
    return n > 0 ? n : upd_punkte_holen(p, saetze);
}
/* NEU 1.3 (Update-Probe 1.1 -> 1.2, da_Chris86 18.11.2026: "Ja, ersetzen" ließ die alte Datei liegen, weil das Update vor dem ersten
 * Nachschauen geholt wurde): die alte Programmdatei auch ohne Nachschauen kennen. Gesucht wird in einem eigenen Faden (nur lesen,
 * app/upd_suche.c) - bei der Update-Prüfung und noch einmal direkt vor dem Ablegen; angezeigt wird das gemerkte Ergebnis. */
static char upd_alt_such[1024];          /* unter upd_m: die gefundene alte Programmdatei, "" = keine eindeutige */
static void upd_alt_suchen(void)          /* Dateizugriffe - nur aus einem eigenen Faden, nie aus der Zeichenschleife */
{
    const char *o[16]; int n = plattform_upd_suchorte(o, 16);
    char p[1024] = ""; int t = upd_eigene_elf_suchen(o, n, KERN_KENNUNG, VERSION_NUMMER, p, sizeof p);
    pthread_mutex_lock(&upd_m); snprintf(upd_alt_such, sizeof upd_alt_such, "%s", p); pthread_mutex_unlock(&upd_m);
    char z[1300]; snprintf(z, sizeof z, "Update: alte Programmdatei gesucht (ohne Nachschauen) - %d Kopie(n) von PS5 Cleanup gefunden, %s%s",
                           t, p[0] ? "ersetzt würde: " : "keine ist eindeutig die laufende Version", p);
    plattform_protokoll_zeile(z);
}
static void rm_name_merken(void);
#if defined(HINTERGRUND) && defined(KERN_LOESCHEN)
/* NEU 1.4-2.0 (Codex-Prüfung 538): die App startet PS5 Cleanup selbst mit der ELF in ihrem Ordner. Kam die App über "Als App
 * installieren" (die ELF trägt nur die App-Dateien in sich, nicht sich selbst), fehlt sie dort. Der Hintergrund legt dann eine
 * Kopie seiner eigenen Programmdatei hinein - nur wenn genau eine Kopie dieser Version eindeutig gefunden wird (Kennung und Version,
 * wie "Update holen"), nur in den eigenen App-Ordner (Markierung) und nur, wenn dort noch keine ps5cleanup*.elf liegt. */
/* NEU 1.5 (da_Chris86 02.12.2026, Arbeitsplan Punkt 7: "Das soll die App alleine machen können"): liegt in der App nur eine ÄLTERE
 * Version (Versionsmarke kleiner, oder gar keine - 1.4), wird sie durch diese ersetzt; ältere Kopien von PS5 Cleanup daneben gehen
 * weg (nur Dateien mit unserer Kennung). Liegt dort dieselbe oder eine neuere Version, bleibt alles, wie es ist. */
ssize_t read(int, void *, size_t); int close(int);   /* unistd.h nicht: app.c hat eine eigene Funktion dup() */
/* NEU 1.5: Version einer Programmdatei von PS5 Cleanup (Versionsmarke) - 0 = unsere (Kennung), v = Nummer oder "" (ohne Marke, z. B. 1.4);
 * -1 = nicht lesbar, keine ELF oder ohne unsere Kennung. Nur lesen. */
static int app_elf_version(const char *p, char *v, size_t vn, bool *dieser_bau)
{
    v[0] = 0; struct stat s;
    if (dieser_bau) *dieser_bau = false;
    if (lstat(p, &s) || !S_ISREG(s.st_mode) || s.st_size < 64 || s.st_size > (off_t)(128u << 20)) return -1;
    char *b = malloc((size_t)s.st_size); if (!b) return -1;
    int fd = open(p, O_RDONLY | O_NOFOLLOW); size_t r = 0;
    if (fd >= 0) { while (r < (size_t)s.st_size) { ssize_t k = read(fd, b + r, (size_t)s.st_size - r); if (k <= 0) break; r += (size_t)k; } close(fd); }
    int erg = -1;
    if (r == (size_t)s.st_size && !memcmp(b, "\x7f" "ELF", 4)) {
        size_t kl = strlen(KERN_KENNUNG); bool unsere = false;
        for (size_t i = 0; !unsere && i + kl <= r; i++) if (b[i] == KERN_KENNUNG[0] && !memcmp(b + i, KERN_KENNUNG, kl)) unsere = true;
        if (unsere) {
            version_aus_daten(b, r, v, vn); erg = 0;
            if (dieser_bau) { size_t ml = strlen(BAU_MARKE); for (size_t i = 0; !*dieser_bau && i + ml <= r; i++) if (b[i] == 'P' && !memcmp(b + i, BAU_MARKE, ml)) *dieser_bau = true; }
        }
    }
    free(b);
    return erg;
}
/* NEU 1.5 (PS5-Test 03.12.2026 15:39: in der App blieb die .elf vom Vortag, weil sie dieselbe Versionsnummer trug): 1 = ersetzen (ältere
 * Version oder dieselbe Version aus einem anderen Bau - der laufende Hintergrund ist der zuletzt gestartete, wie bei den App-Dateien),
 * 0 = bleibt (dieser Bau oder eine neuere Version), -1 = fremd oder nicht lesbar (nichts anfassen). v = gelesene Nummer. */
static int app_elf_ersetzbar(const char *p, char *v, size_t vn)
{
    bool bau = false;
    if (app_elf_version(p, v, vn, &bau) != 0) return -1;
    int c = version_vgl(v, VERSION_NUMMER);
    return c < 0 || (c == 0 && !bau) ? 1 : 0;
}
#include "../elf_teile.h"
/* Codex 614 (P2): ist die ELF vollständig - reicht die Datei bis zum Ende jedes Programmteils (Programmkopf)? Eine abgeschnittene Kopie
 * trägt sonst noch alle Marken und würde die funktionierende ELF in der App ersetzen. */
static bool elf_vollstaendig(const char *b, size_t r)
{
    if (r < 64 || memcmp(b, "\x7f" "ELF", 4) || (unsigned char)b[4] != 2) return false;   /* nur 64 Bit */
    uint64_t phoff; uint16_t phentsize, phnum;
    memcpy(&phoff, b + 32, 8); memcpy(&phentsize, b + 54, 2); memcpy(&phnum, b + 56, 2);
    if (phentsize < 56 || phnum == 0 || phoff > r || (uint64_t)phentsize * phnum > r - phoff) return false;
    for (uint16_t i = 0; i < phnum; i++) {
        const char *ph = b + phoff + (uint64_t)i * phentsize; uint64_t off, fsz;
        memcpy(&off, ph + 8, 8); memcpy(&fsz, ph + 32, 8);
        if (off > r || fsz > r - off) return false;
    }
    return true;
}
/* Eine Programmdatei ganz lesen und prüfen: vollständig, Prüfsummen, diese Version, dieser Bau. malloc, NULL = taugt nicht - warum, steht im
 * Protokoll (Prüfung 775 P3-2: nicht nur im Kernel-Protokoll) */
static char *app_elf_quelle(const char *p, size_t *rn)
{
    struct stat s; char z[1300]; *rn = 0;
    if (lstat(p, &s) || !S_ISREG(s.st_mode) || s.st_size < 64 || s.st_size > (off_t)(128u << 20)) return NULL;
    char *b = malloc((size_t)s.st_size); if (!b) return NULL;
    int fd = open(p, O_RDONLY | O_NOFOLLOW); size_t r = 0;
    if (fd >= 0) { while (r < (size_t)s.st_size) { ssize_t k = read(fd, b + r, (size_t)s.st_size - r); if (k <= 0) break; r += (size_t)k; } close(fd); }
    if (r != (size_t)s.st_size || memcmp(b, "\x7f" "ELF", 4)) { free(b); return NULL; }
    if (!elf_vollstaendig(b, r)) { free(b); snprintf(z, sizeof z, "App: %s ist unvollständig (abgeschnitten) - nicht in die App gelegt", p); ui_log(NULL, z); return NULL; }   /* Codex 614 */
    if (elf_teile_heil(b, r) != ELF_TEILE) { free(b); snprintf(z, sizeof z, "App: %s ist beschädigt (Prüfsumme) - nicht in die App gelegt", p); ui_log(NULL, z); return NULL; }   /* NEU 2.0 (Prüfung 774) */
    /* NEU 1.5: die Quelle muss genau diese Version sein (Versionsmarke) */
    char v[32]; version_aus_daten(b, r, v, sizeof v);
    if (version_vgl(v, VERSION_NUMMER) != 0) { free(b); snprintf(z, sizeof z, "App: %s trägt Version %s statt %s - nichts in die App gelegt", p, v[0] ? v : "?", VERSION_NUMMER); plattform_protokoll_zeile(z); return NULL; }
    /* NEU 1.5 (PS5-Test 03.12.2026): und genau dieser Bau (Baumarke des laufenden Hintergrunds) - sonst käme ein anderer Bau derselben Version hinein */
    size_t ml = strlen(BAU_MARKE); bool bau = false;
    for (size_t i = 0; !bau && i + ml <= r; i++) if (b[i] == 'P' && !memcmp(b + i, BAU_MARKE, ml)) bau = true;
    if (!bau) { free(b); snprintf(z, sizeof z, "App: %s ist ein anderer Bau von Version %s - nichts in die App gelegt", p, VERSION_NUMMER); plattform_protokoll_zeile(z); return NULL; }
    *rn = r; return b;
}
static void app_elf_nachlegen(void)
{
    static const char ORD[] = "/data/homebrew/PSCL00001";
    struct stat s;
    if (lstat("/data/homebrew/PSCL00001/.ps5cleanup_app", &s) || !S_ISREG(s.st_mode)) return;
    /* Codex-Prüfung 589 (P1): App-Ordner und homebrew selbst echte Ordner (keine Verknüpfung), Markierung wirklich von PS5 Cleanup */
    if (lstat("/data/homebrew", &s) || !S_ISDIR(s.st_mode) || lstat(ORD, &s) || !S_ISDIR(s.st_mode)) return;
    {   char m[64] = ""; int fm = open("/data/homebrew/PSCL00001/.ps5cleanup_app", O_RDONLY | O_NOFOLLOW);
        if (fm < 0) return; ssize_t ml = read(fm, m, sizeof m - 1); close(fm);
        if (ml < 15 || strncmp(m, "PS5CLEANUP-APP ", 15)) return; }
    DIR *d = opendir(ORD); if (!d) return;
    struct dirent *e; enum { AMAX = 32 }; char alte[AMAX][300];   /* Codex-Prüfung 590 (P2): 32 statt 8 */ int an = 0; bool neuer_da = false, fremd = false;
    while ((e = readdir(d)) != NULL) {
        size_t l = strlen(e->d_name);
        if (l < 14 || strncasecmp(e->d_name, "ps5cleanup", 10) || strcasecmp(e->d_name + l - 4, ".elf")) continue;
        char q[300]; if (snprintf(q, sizeof q, "%s/%s", ORD, e->d_name) >= (int)sizeof q) continue;
        char v[32]; int k = app_elf_ersetzbar(q, v, sizeof v);
        if (k < 0) { fremd = true; continue; }                           /* nicht lesbar oder fremd: nichts anfassen */
        if (k == 0) neuer_da = true;                                     /* dieser Bau oder eine neuere Version liegt schon da */
        else if (an < AMAX) snprintf(alte[an++], sizeof alte[0], "%s", q);
    }
    closedir(d);
    if (fremd) return;
    char z[1300];
    if (neuer_da) {   /* Codex-Prüfung 589 (P2): dieselbe oder eine neuere Version liegt da - ältere Kopien daneben trotzdem weg (sonst startet die
                       * App womöglich eine davon) */
        for (int i = 0; i < an; i++) {
            char v[32]; if (app_elf_ersetzbar(alte[i], v, sizeof v) != 1) continue;
            int u = plattform_app_alte_elf_weg(alte[i]);
            snprintf(z, sizeof z, "App: ältere Kopie %s (Version %s) entfernt -> %s", alte[i], v[0] ? v : "ohne Marke", u == 0 ? "ok" : strerror(u));
            plattform_protokoll_zeile(z);
        }
        return;
    }
    enum { OMAX = 48, PMAX = 32 };
    const char *o[OMAX]; int n = 0;
    const char *uo[16]; int un = plattform_upd_suchorte(uo, 16);
    for (int i = 0; i < un && n < OMAX; i++) if (strcmp(uo[i], ORD)) o[n++] = uo[i];
    /* Payload Manager: /data/pldmgr/payloads/<Quelle>/ und eine Ebene tiefer (Codex-Prüfung 540: <Quelle>/<Payload>/) */
    static char pm[PMAX][400]; int pn = 0;
    DIR *q = opendir("/data/pldmgr/payloads");
    if (q) { while (pn < PMAX && n < OMAX && (e = readdir(q)) != NULL) { if (e->d_name[0] == '.') continue; snprintf(pm[pn], sizeof pm[pn], "/data/pldmgr/payloads/%.200s", e->d_name); o[n++] = pm[pn++]; } closedir(q); }
    for (int i = 0, oben = pn; i < oben && pn < PMAX && n < OMAX; i++) {
        DIR *u = opendir(pm[i]); if (!u) continue;
        while (pn < PMAX && n < OMAX && (e = readdir(u)) != NULL) {
            if (e->d_name[0] == '.' || !strcasestr(e->d_name, "cleanup")) continue;   /* Codex-Prüfung 541: nur Ordner von PS5 Cleanup - sonst wäre die Liste schnell voll */
            char t[400]; snprintf(t, sizeof t, "%.200s/%.180s", pm[i], e->d_name);
            if (lstat(t, &s) || !S_ISDIR(s.st_mode)) continue;
            snprintf(pm[pn], sizeof pm[pn], "%s", t); o[n++] = pm[pn++];
        }
        closedir(u);
    }
    /* Codex-Prüfung 539: auch Payload Manager; Codex-Prüfung 592: nur Kopien genau dieses Baus (sonst verdrängte z. B. ein anderer Bau auf dem USB-Laufwerk die passende Kopie) */
    char p[1024] = ""; int t = upd_quelle_bau_suchen(o, n, KERN_KENNUNG, VERSION_NUMMER, BAU_MARKE, p, sizeof p);
    if (!p[0]) { snprintf(z, sizeof z, "App: keine eindeutige eigene Programmdatei dieses Baus gefunden (%d Kopie(n)) - die App behält ihre bisherige", t); plattform_protokoll_zeile(z); return; }
    size_t r = 0; char *b = app_elf_quelle(p, &r);
    /* Prüfung 775 P3-2: die erste Kopie (USB-Laufwerk zuerst) ist beschädigt - eine heile daneben nehmen statt die App alt zu lassen */
    for (int i = 0; !b && i < n; i++) {
        char p2[1024] = ""; upd_quelle_bau_suchen(&o[i], 1, KERN_KENNUNG, VERSION_NUMMER, BAU_MARKE, p2, sizeof p2);
        if (p2[0] && strcmp(p2, p) && (b = app_elf_quelle(p2, &r)) != NULL) snprintf(p, sizeof p, "%s", p2);
    }
    if (!b) return;
    char name[64], ziel[1100], g[400]; bool schon = false, weg = false;
    snprintf(name, sizeof name, "ps5cleanup.elf");   /* fester Name in der App - die App sucht /app0/ps5cleanup.elf */
    /* NEU 1.5: liegt dort schon eine ältere ps5cleanup.elf, wird genau sie ersetzt (sonst kommt die neue daneben) */
    char ersetzt[300] = ""; for (int i = 0; i < an; i++) { const char *bn = strrchr(alte[i], '/'); if (bn && !strcasecmp(bn + 1, name)) snprintf(ersetzt, sizeof ersetzt, "%s", alte[i]); }
    /* Codex-Prüfung 590 (P1): direkt vor dem Schreiben noch einmal: App-Ordner und homebrew echte Ordner (keine Verknüpfung). Ein
     * Austausch genau in den Sekunden des Schreibens bleibt als Restrisiko (nur mit gezieltem Eingriff von außen, z. B. per FTP) */
    if (lstat("/data/homebrew", &s) || !S_ISDIR(s.st_mode) || lstat(ORD, &s) || !S_ISDIR(s.st_mode)) { free(b); return; }
    if (ersetzt[0]) {   /* Codex-Prüfung 589 (P1): direkt davor noch einmal - ist sie inzwischen neuer oder fremd, bleibt sie */
        char v[32]; if (app_elf_ersetzbar(ersetzt, v, sizeof v) != 1) { free(b); return; }
    }
    bool ok = plattform_update_ablegen(ORD, name, b, r, ersetzt[0] ? ersetzt : NULL, ersetzt[0] != 0, ziel, sizeof ziel, &schon, &weg, g, sizeof g);
    free(b);
    snprintf(z, sizeof z, "App: eigene Programmdatei %s (Version %s) in die App gelegt -> %s %s", p, VERSION_NUMMER, ok ? ziel : "nicht geklappt:", ok ? "" : g);
    if (ok) ui_log(NULL, z); else plattform_protokoll_zeile(z);   /* NEU 1.6 (Fundament): eine Änderung gehört ins Protokoll, nicht nur ins Kernel-Protokoll */
    if (!ok) return;
    for (int i = 0; i < an; i++) {   /* NEU 1.5: übrige ältere Kopien von PS5 Cleanup in der App - sonst könnte die App eine davon starten */
        if (!strcmp(alte[i], ziel) || (ersetzt[0] && !strcmp(alte[i], ersetzt))) continue;
        char v[32]; if (app_elf_ersetzbar(alte[i], v, sizeof v) != 1) continue;   /* noch einmal prüfen */
        int u = plattform_app_alte_elf_weg(alte[i]);
        snprintf(z, sizeof z, "App: ältere Kopie %s (Version %s) entfernt -> %s", alte[i], v[0] ? v : "ohne Marke", u == 0 ? "ok" : strerror(u));
        if (u == 0) ui_log(NULL, z); else plattform_protokoll_zeile(z);   /* NEU 1.6 (Fundament): Änderung ins Protokoll */
    }
}
#endif
static void *upd_faden(void *x)
{
    (void)x;
    {   /* NEU 1.6 (Fundament, da_Chris86 06.12.2026: "Es muss nachweisbar sein."): was der Start an der Konsole verändert hat */
        static char sb[3200];
        if (plattform_startbericht(sb, sizeof sb) > 0)
            for (char *z = sb, *e; *z; z = e + 1) {
                e = strchr(z, '\n'); if (!e) break; *e = 0;
                if (*z) { char w[700]; snprintf(w, sizeof w, "%s%s", T("Beim Start verändert: ", "Changed at start: "), z); ui_log(NULL, w); }
            }
    }
#if defined(HINTERGRUND) && defined(KERN_LOESCHEN)
    app_elf_nachlegen();   /* NEU 1.4-2.0 */
#endif
#ifdef KERN_LOESCHEN
    /* NEU 1.6 (da_Chris86 06.12.2026 22:35/22:37: "sollte das Protokoll nicht schon beim Starten entstehen? ... ich finde schon gut, dass wir
     * selbst schreibende Protokolle haben und nicht eine einzige"): jeder Start legt gleich seine eigene Protokolldatei mit Datum und Uhrzeit auf
     * dem USB-Stick an und schreibt dort laufend weiter - stürzt später etwas ab, ist bis dahin alles nachweisbar. Ohne Stick wie bisher. */
    { char m[400] = ""; if (protokoll_auf_stick(m, sizeof m)) ui_log(NULL, m); }
#endif
    rm_name_merken();   /* NEU 1.1 (PS5-Test 17.11.2026 17:31): Rückmeldung auch nach "Alles bereinigen" (nanoDNS gelöscht) */
    char tag[64] = "", grund[400] = "", z[700];   /* 1.0.9 (Codex-Prüfung 145): Platz für die Rückgabewerte des zweiten Versuchs */
    char upd_zeilen[UPD_PUNKTE][UPD_NEU_LAENGE]; int upd_zeilen_n = 0;   /* NEU 1.3: was neu ist, fürs Protokoll (nur dieser Faden) */
    bool ok = plattform_neueste_version(VERSION_NUMMER, tag, sizeof tag, grund, sizeof grund);
    const char *v = tag[0] == 'v' || tag[0] == 'V' ? tag + 1 : tag;
    /* 1.0.10 (da_Chris86 12.11.2026 09:34): auch ohne Antwort nur ein kurzer Satz - der Grund (Fehlercodes) steht im Kernel-Protokoll */
    if (!ok) snprintf(z, sizeof z, "%s", T("Update-Prüfung: GitHub gerade nicht erreichbar.", "Update check: GitHub not reachable right now."));
    else if (!kern_version_gueltig(tag) || strlen(v) >= sizeof upd_neu) snprintf(z, sizeof z, "%s", T("Update-Prüfung: unbekannte Versionsangabe von GitHub.", "Update check: unknown version from GitHub."));
    else if (kern_version_neuer(tag, VERSION_NUMMER)) {
        pthread_mutex_lock(&upd_m); snprintf(upd_neu, sizeof upd_neu, "%.31s", v); pthread_mutex_unlock(&upd_m);   /* Länge oben geprüft */
        upd_alt_suchen();   /* NEU 1.3 */
        snprintf(z, sizeof z, T("Update-Prüfung: Es gibt eine neuere Version: PS5 Cleanup %s (github.com/xXBneutzerNameXx/PS5-Cleanup).",
                                "Update check: a newer version is available: PS5 Cleanup %s (github.com/xXBneutzerNameXx/PS5-Cleanup)."), v);
        {   /* NEU 1.3: was neu ist - für die Startseite merken, ganz ins Protokoll (nach der Zeile oben) */
            char *rn = malloc(65536);   /* 1.7 (Prüfung 642): wie upd_text */
            char (*de)[UPD_NEU_LAENGE] = malloc(sizeof(char[UPD_PUNKTE][UPD_NEU_LAENGE])), (*en)[UPD_NEU_LAENGE] = malloc(sizeof(char[UPD_PUNKTE][UPD_NEU_LAENGE]));
            if (rn && de && en) {
                plattform_neueste_text(rn, 65536);
                int nd = upd_neu_punkte(rn, UPD_NEU_TITEL, de, UPD_PUNKTE), ne = upd_neu_punkte(rn, UPD_NEU_EN, en, UPD_PUNKTE);
                bool saetze = ne > 0;
                if (!saetze) ne = upd_neu_punkte(rn, UPD_NEU_TITEL_EN, en, UPD_PUNKTE);   /* NEU 1.7: ohne "In short:" (ab 1.6) - Überschriften aus "New in" */
                pthread_mutex_lock(&upd_m);
                memcpy(upd_p_de, de, sizeof upd_p_de); upd_pn_de = nd; memcpy(upd_p_en, en, sizeof upd_p_en); upd_pn_en = ne; upd_en_saetze = saetze;
                pthread_mutex_unlock(&upd_m);
                /* Protokoll: Sätze aus "In short:" oder die ganzen Punkte (Deutsch aus "Neu in", sonst aus "New in") - Prüfung 642 P3-2 */
                bool ks = SP_EN && saetze;
                int nz = ks ? ne : upd_neu_punkte(rn, SP_EN ? UPD_NEU_GANZ_EN : UPD_NEU_GANZ, de, UPD_PUNKTE);
                for (int i = 0; i < nz; i++) snprintf(upd_zeilen[i], sizeof upd_zeilen[i], "%s", ks ? en[i] : de[i]);
                upd_zeilen_n = nz;
            }
            free(rn); free(de); free(en);
        }
    } else snprintf(z, sizeof z, "%s", T("Update-Prüfung: keine neuere Version.", "Update check: no newer version."));
    /* 1.0.10 (da_Chris86 12.11.2026 06:41 "das mit der updatzeprüfung nervt"): die Technik des zweiten Versuchs (ohne Zertifikatsprüfung,
     * Rückgabewerte) steht nicht mehr in der Zeile für den Nutzer, sondern nur noch im Kernel-Protokoll - zur Fehlersuche bleibt sie da */
    if (grund[0]) { char e[480]; snprintf(e, sizeof e, "Update-Prüfung, Einzelheiten: %s", grund); plattform_protokoll_zeile(e); }
    ui_log(NULL, z);
    for (int i = 0; i < upd_zeilen_n && i < UPD_PUNKTE; i++) {   /* NEU 1.3 */
        char w[UPD_NEU_LAENGE + 64]; snprintf(w, sizeof w, T("Neu in %s: %s", "New in %s: %s"), v, upd_zeilen[i]); ui_log(NULL, w);
    }
#ifndef ANZEIGE
    { char un[32]; upd_holen(un, sizeof un); karte_laden(un); }   /* NEU 1.8: Live-Kästchen */
    namen_laden();   /* NEU 1.8: aktuelle Homebrew-Namen (Namensliste) */
#endif
    neu_zeichnen();
    return NULL;
}
static void upd_starten(void)
{
    pthread_t t;
    if (basis_faden(&t, upd_faden, NULL) == 0) pthread_detach(t);
    else ui_log(NULL, TP("Update-Prüfung: nicht gestartet (kein Faden).", "Update check: not started (no thread)."));
}
static void upd_anzeigen(void)   /* aus der Hauptschleife: einmal eine kurze Meldung, solange die Startseite vor dem ersten Nachschauen zu sehen ist */
{
    if (upd_gezeigt || G.beschaeftigt || G.art != D_KEINER || GESUCHT || optionen_offen || protokoll_offen) return;
    char v[32]; upd_holen(v, sizeof v);
    if (!v[0]) return;
    upd_gezeigt = true;
    /* NEU 1.1 (Entwurf): keine eingeblendete Meldung mehr - das Update steht in der Versions-Pille unten und unter Optionen › Info */
    neu_zeichnen();
}
/* Tasten der Fußleiste: gezeichnetes Symbol im Ring (wie auf dem DualSense) */
typedef enum { KN_X, KN_O, KN_DREIECK, KN_QUADRAT, KN_OPT, KN_HOCHRUNTER, KN_LINKSRECHTS, KN_L1R1, KN_R1, KN_TOUCH } knopfart;   /* KN_R1: NEU 1.1 */
typedef struct { knopfart k; const char *t; bool rechts; } fussknopf;
/* NEU 1.3: die zuletzt gedrückte Taste leuchtet kurz auf (Rückmeldung "Taste ist angekommen"); ○ leuchtet, solange es gehalten wird */
static knopfart leucht_k = KN_X; static int leucht_lr = -1; static Uint32 leucht_bis = 0;
static bool leucht_ohne_pause = false;   /* PC-Vorschau mit Skript (Tests): ohne die kurze Pause */   /* leucht_lr: bei L1/R1 0 = links, 1 = rechts */
static bool knopf_leuchtet(knopfart k)
{
    if (k == KN_O && kreis_seit) return true;   /* ○ wirkt erst beim Loslassen */
    if (!leucht_bis || (Sint32)(leucht_bis - SDL_GetTicks()) <= 0) return false;
    return k == leucht_k || (leucht_k == KN_R1 && k == KN_L1R1);
}
#define LEUCHT_GRUND 0xFFFFFF
#define LEUCHT_ZEICHEN 0x0D1119
static int knopf_breite(knopfart k) { return k == KN_OPT ? 46 : k == KN_L1R1 ? textbreite(1, 18, "L1") * 2 + 40 : k == KN_LINKSRECHTS || k == KN_HOCHRUNTER ? 44 : 36; }
static void knopf_glyph(knopfart k, int x, int cy, uint32_t ring_f, uint32_t sym_f)
{
    switch (k) {
    case KN_OPT: karte_rund(x, cy - 18, 46, 36, 18, 2, ring_f, N_FUSS); symbol(SYM_KN_OPTIONEN, x + 14, cy - 9, 18, sym_f); return;
    case KN_L1R1: {
        int w = textbreite(1, 18, "L1") + 16;
        karte_rund(x, cy - 16, w, 32, 8, 2, ring_f, N_FUSS); text(x + 8, cy + 6, 1, 18, sym_f, "L1");
        karte_rund(x + w + 8, cy - 16, w, 32, 8, 2, ring_f, N_FUSS); text(x + w + 16, cy + 6, 1, 18, sym_f, "R1");
        return; }
    case KN_HOCHRUNTER: karte_rund(x, cy - 18, 44, 36, 18, 2, ring_f, N_FUSS); symbol(SYM_KN_HOCH_RUNTER, x + 13, cy - 9, 18, sym_f); return;
    case KN_LINKSRECHTS: karte_rund(x, cy - 18, 44, 36, 10, 2, ring_f, N_FUSS); symbol(SYM_KN_LINKS_RECHTS, x + 12, cy - 7, 14, sym_f); return;
    default: break;
    }
    if (knopf_leuchtet(k)) { rund(x + 1, cy - 17, 34, 34, 17, LEUCHT_GRUND); sym_f = LEUCHT_ZEICHEN; }   /* NEU 1.3 */
    ring(x + 18, cy, 17, 2, ring_f);
    const float *s = k == KN_X ? SYM_KN_KREUZ : k == KN_O ? SYM_KN_KREIS : k == KN_DREIECK ? SYM_KN_DREIECK : SYM_KN_QUADRAT;
    symbol(s, x + 10, cy - 8, 16, sym_f);
}
static const char *kennz11(void);   /* NEU 1.8: seiten_11.h - "App" oder "ELF" */
/* hinweis_ueber: untere Kante der kurzen Meldung (0 = über der Fußleiste) - gilt für ein Bild; liest fuss11 (seiten_11.h) */
static int hinweis_ueber = 0;
static const float *kat_symbol(int k)
{
    switch (k) { case 1: return SYM_SPIELE; case 2: return SYM_SPIELSTAND; case 3: return SYM_TROPHAE; case 4: return SYM_BILDER; case 6: return SYM_APPS; case 7: return SYM_JAILBREAK; default: return SYM_SONSTIGES; }
}

/* Startseite: (Nochmal nachschauen), (Sprache), Testmodus, Protokoll & Rückmeldung, Browser-Bedienung (1.0.9) */
enum { SO_NOCHMAL, SO_SPRACHE, SO_TEST, SO_PROT, SO_FERN };
static void sim_hinweis_setzen(void);
static void sprache_umschalten(void)
{
    sp_setzen((SP_SPRACHE + 1) % SP_ANZAHL); sim_hinweis_setzen();   /* NEU 1.5: Deutsch -> English -> Español -> Português (1.7: -> Français -> Italiano) */
    plattform_absturzmelder(SP_EN ? "PS5 Cleanup " VERSION_TEXT_EN : "PS5 Cleanup " VERSION_TEXT);   /* Codex-Prüfung 70: auch der Absturzmelder */
}
static void starte(auftrag a);
/* NEU 1.1 (da_Chris86 16.11.2026 17:58: "Sprache auf Viereck ... sofort"): die Sprache lässt sich jetzt auch nach dem Nachschauen umstellen -
 * die Texte der Liste entstehen beim Suchen, darum schaut PS5 Cleanup danach von selbst neu nach (wie "Nochmal nachschauen"). Vorher
 * wie bisher nur umstellen. Für Fernseher, Optionen und Browser gleich. */
#ifndef ANZEIGE
static void *karte_faden(void *x) { (void)x; char un[32]; upd_holen(un, sizeof un); karte_laden(un); neu_zeichnen(); return NULL; }
#endif
static void sprache_wechseln(void)
{
    sprache_umschalten(); fern_sprache(SP_EN);
#ifndef ANZEIGE
    { pthread_t t; if (!pthread_create(&t, NULL, karte_faden, NULL)) pthread_detach(t); }   /* NEU 1.8: Live-Kästchen in der neuen Sprache */
#endif
    if (GESUCHT && ablauf_verbunden(&A)) {
        AUSWAHL_OFFEN = false; optionen_offen = false;
        starte(AUF_SUCHEN);   /* NEU 1.4 (PS5-Prüfung 26.11.2026): kein Hinweis mehr - er lag halb über dem Text der Suchseite, die selbst zeigt, dass neu nachgeschaut wird */
    }
}
static void optionen11(void);
static void wusstest11(int x, int y, int w, int art);
static void text_gesperrt(int x, int y, int f, int gr, uint32_t farbe, const char *t, float abst);
static void ring_teil(float cx, float cy, float r, float d, float anteil, uint32_t farbe);
#include "../seiten_11.h"   /* NEU 1.1: Seiten der neuen Oberfläche */
#define kopf_neu kopf_neu11   /* 1.9: die alten kopf_neu/fuss_neu von 1.0.8 sind entfernt - alle Seiten nutzen die von seiten_11.h */
#define fuss_neu fuss_neu11

static const char *groesse_von(arena *ar, long long b, bool gekappt) { return VERB(ar, gekappt ? T("mind. ", "min. ") : "", kern_groesse_text(ar, b)); }

