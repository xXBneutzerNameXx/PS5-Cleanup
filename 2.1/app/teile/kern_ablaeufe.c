/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.1 - Baustein Oberfläche, Teil von app/app.c: Kern und Abläufe.
 * Wird von app.c eingebunden (#include) - nicht einzeln übersetzen. Aufgeteilt 26.12.2026 ohne Änderung am Code. */
/* =================================================================== Kern und Abläufe */
static kern *K;
static ablauf A;
/* NEU 2.1 (F-110): Zwischentexte eines Eintrags (Name, Zeile, Größe) gleich wieder frei - cJSON hat seine eigene Kopie. Bis 2.0 blieben sie bis zum Ende des Stands liegen:
 * bei vielen Einträgen 50 bis 100 MB auf einmal, und damit über der Bremse von 150 MB (Meldungen #3795, #3714, #3725, #3693) */
typedef struct { arena_stand f, t; } fd_stand;
static fd_stand fd_merken(void) { return (fd_stand){ arena_merken(fa), arena_merken(A.ta) }; }
static void fd_zurueck(fd_stand s) { arena_zurueck(fa, s.f); arena_zurueck(A.ta, s.t); }
static konsole_info KI;
static bool GESUCHT;                       /* Suche fertig, Liste gültig */
/* NEU 1.0.7: was die QR-Rückmeldung braucht - nur der Arbeitsfaden schreibt (wenn der Kern ruht: nach dem Nachschauen, am Ende des
 * Löschens), die Oberfläche liest eine Kopie. Beides unter rm_m (Codex-Prüfung 69: keine gleichzeitigen Zugriffe auf Kern-Daten).
 * Sperr-Reihenfolge: erst G.m, dann rm_m - nie umgekehrt. */
static pthread_mutex_t rm_m = PTHREAD_MUTEX_INITIALIZER;
static struct {
    bool gesucht; int gefunden; char jb[80]; int bereich[7], unlesbar, dauer_s; bool m2, ext, usb, sm_da;   /* letztes Nachschauen */
    bool da; int gewaehlt, fehler, teilweise, geschuetzt, unveraendert; bool ab, sm_angehalten, sm_unklar;   /* letztes Löschen */
    char fehlerliste[RM_MAX][48]; int fehler_anz[RM_MAX], fehler_n;   /* NEU 1.0.10: zusammengefasst, mit Anzahl */
    char uz[400];                                                  /* NEU 1.0.10: nicht lesbare Ordner nach Bereich und Grund (kern_rm_unlesbar) */
    char db[48];                                                   /* NEU 1.0.10: Datenbank-Übersicht als Zähler (K->APPDB_RM) */
    char prog[300], okl[300];                                      /* NEU 1.0.10: Programme der Fehler, erfolgreiche Wege ("k*n~...") */
} rm_stand;
static Uint32 rm_such_start;
/* im Arbeitsfaden aufrufen, wenn der Kern ruht (Ende des Löschens) */
static void rm_loeschen_merken(void)
{
    pthread_mutex_lock(&rm_m);
    rm_stand.da = A.rm_da; rm_stand.gewaehlt = A.rm_gewaehlt; rm_stand.fehler = A.rm_fehler; rm_stand.teilweise = A.rm_teilweise;
    rm_stand.geschuetzt = A.rm_geschuetzt; rm_stand.unveraendert = A.rm_unveraendert; rm_stand.ab = A.rm_abgebrochen;
    rm_stand.sm_angehalten = K->SM_ANGEHALTEN; rm_stand.sm_unklar = !K->SM_ANGEHALTEN && K->SM_GRUND && K->SM_GRUND[0];
    rm_stand.fehler_n = K->RM_FEHLER_N < 0 ? 0 : K->RM_FEHLER_N > RM_MAX ? RM_MAX : K->RM_FEHLER_N;
    for (int i = 0; i < rm_stand.fehler_n; i++) { memcpy(rm_stand.fehlerliste[i], K->RM_FEHLER[i], sizeof rm_stand.fehlerliste[i]); rm_stand.fehlerliste[i][47] = 0; rm_stand.fehler_anz[i] = K->RM_ANZ[i]; }
    kern_rm_zaehler_text(&K->RM_PROG, rm_stand.prog, sizeof rm_stand.prog);   /* NEU 1.0.10 */
    kern_rm_zaehler_text(&K->RM_OK, rm_stand.okl, sizeof rm_stand.okl);
    pthread_mutex_unlock(&rm_m);
}
static bool AUSWAHL_OFFEN;                 /* nach "Weiter zur Auswahl" */
static const char *eigener_ort(void)
{
    const char *o = plattform_eigener_ort();
    if (!o || !o[0]) return "";
    if (!strncmp(o, "/data/", 6)) return VERB(K->a, "/user", o);       /* /data ist /user/data */
    return o;
}
#ifdef MITSCHNITT
static zugriff *app_zugriff(void) { zugriff *z = plattform_zugriff(); return ms_f ? zugriff_mitschnitt(z, ms_schreib, NULL) : z; }
static void ms_speicher(const char *wann)
{
    static const char *const N[4] = { "intern", "M.2", "USB-Speicher", "USB-Laufwerk" };
    for (int o = ORT_INTERN; o <= ORT_USB_LAUFWERK; o++) {
        long long fr = 0, ge = 0;
        if (!plattform_speicher(o, &fr, &ge)) continue;
        char t[160]; snprintf(t, sizeof t, "SPEICHER %s %s frei=%lld gesamt=%lld", wann, N[o], fr, ge);
        ms_zeile('I', t, NULL, NULL);
    }
}
/* appinfo.db: jede Zeile, die der Kern bekommt, auch in den Mitschnitt (D) */
static void (*ms_ai_zeile)(struct kern *k, const char *titel, const char *feld, const char *wert);
static void ms_ai_weiter(struct kern *k, const char *titel, const char *feld, const char *wert) { ms_zeile('D', titel, feld, wert); ms_ai_zeile(k, titel, feld, wert); }
static void ms_appinfo_lesen(struct kern *k, void (*zeile)(struct kern *k, const char *titel, const char *feld, const char *wert))
{
    ms_ai_zeile = zeile;
    plattform_appinfo_lesen(k, ms_ai_weiter);
}
/* vor und nach dem Entfernen einer Kachel (zugriff_mitschnitt.c): steht die Kennung in app.db, welche Angaben hat appinfo.db - nur lesen */
static const char *ms_db_id; static int ms_db_n;
static void ms_db_zeile(void *c, const char *titel, const char *feld, const char *wert) { (void)c; (void)feld; (void)wert; if (titel && ms_db_id && !strcmp(titel, ms_db_id)) ms_db_n++; }
static void ms_db_zustand(const char *id, bool nachher, void (*zeile)(const char *t))
{
    const char *q = plattform_db_ordner();
    if (!q) { zeile("DB: kein Ordner mit app.db/appinfo.db"); return; }
    arena *a = arena_neu();
    const char *gr = "";
    int r = db_kennung_in_appdb(a, q, id, &gr);
    zeile(VERB(a, "DB ", nachher ? "NACH " : "VOR ", id, " app.db: ", r == 1 ? "drin" : r == 2 ? "nur Bibliothek" : r == 0 ? "nicht drin" : VERB(a, "nicht prüfbar (", gr ? gr : "", ")")));
    ms_db_id = id; ms_db_n = 0; gr = "";
    int z = db_appinfo_angaben(a, q, ms_db_zeile, NULL, &gr);
    zeile(VERB(a, "DB ", nachher ? "NACH " : "VOR ", id, " appinfo.db: ", z < 0 ? VERB(a, "nicht lesbar (", gr ? gr : "", ")") : a_fmt(a, "%d Angaben (Spielstand-Ordner, Zusatzinhalte) zu dieser Kennung", ms_db_n)));
    ms_db_id = NULL;
    arena_frei(a);
}
/* Bildschirmbilder: Kopie des Bilds (RGB) an einen eigenen Faden - die Oberfläche wartet nie auf das Packen; höchstens 3 warten */
typedef struct { unsigned char *rgb; int w, h, nr; } ms_bild;
static ms_bild ms_warte[3]; static int ms_warte_n = 0, ms_nr = 0, ms_verworfen = 0;
static pthread_mutex_t ms_bm = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t ms_bc = PTHREAD_COND_INITIALIZER;
static bool ms_faden_da = false, ms_arbeitet = false, ms_bilder_aus = false;
static Uint32 ms_anlass = 0, ms_geprueft = 0; static uint32_t ms_hash = 0;
typedef struct { int fd; bool fehler; } ms_png_ziel;
static int ms_png_fehler = 0;
static void ms_png_raus(void *ctx, void *d, int n)   /* Codex-Prüfung 74: stb meldet Schreibfehler nicht - darum hier merken */
{
    ms_png_ziel *z = ctx; const unsigned char *p = d;
    while (n > 0 && !z->fehler) {
        ssize_t k = write(z->fd, p, (size_t)n);
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) { z->fehler = true; return; }
        p += k; n -= (int)k;
    }
}
static void *ms_bild_faden(void *x)
{
    (void)x;
    for (;;) {
        pthread_mutex_lock(&ms_bm);
        while (ms_warte_n == 0) pthread_cond_wait(&ms_bc, &ms_bm);
        ms_bild b = ms_warte[0];
        memmove(ms_warte, ms_warte + 1, sizeof(ms_bild) * (size_t)(ms_warte_n - 1)); ms_warte_n--; ms_arbeitet = true;
        pthread_mutex_unlock(&ms_bm);
        /* Platz: höchstens 2000 Bilder zu etwa 250 KB - unter 500 MB frei keine Bilder mehr. Codex-Prüfung 75: hier im Bild-Faden, nie in der
         * Oberfläche (hängt das Laufwerk, darf nur dieser Faden warten) */
        if (b.nr % 10 == 1) {
            long long fr = plattform_frei_bytes(ms_ordner);
            if (fr >= 0 && fr < 500LL * 1024 * 1024) {
                free(b.rgb);
                char t[120]; snprintf(t, sizeof t, "BILDER AUS: nur noch %lld MB frei", fr / (1024 * 1024));
                pthread_mutex_lock(&ms_bm);
                for (int i = 0; i < ms_warte_n; i++) free(ms_warte[i].rgb);   /* die noch wartenden Bilder auch nicht mehr */
                ms_warte_n = 0; ms_arbeitet = false; ms_bilder_aus = true;
                pthread_mutex_unlock(&ms_bm);
                ms_zeile('I', t, NULL, NULL);
                continue;
            }
        }
        time_t j = time(NULL); struct tm tm; localtime_r(&j, &tm);
        char p[256]; snprintf(p, sizeof p, "%s/bild_%04d_%02d%02d%02d.png", ms_ordner, b.nr, tm.tm_hour, tm.tm_min, tm.tm_sec);
        zugriff_wechsel_sperren();   /* NEU 1.0.9: nie mitten in einem Besitzer-Wechsel anlegen */
        int fd = open(p, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
        zugriff_wechsel_frei();
        ms_png_ziel pz = { fd, false };
        int ok = fd >= 0 ? stbi_write_png_to_func(ms_png_raus, &pz, b.w, b.h, 3, b.rgb, b.w * 3) : 0;
        if (fd >= 0 && close(fd) != 0) pz.fehler = true;
        if (pz.fehler) ok = 0;
        free(b.rgb);
        char t[300]; snprintf(t, sizeof t, "BILD %d %s%s", b.nr, strrchr(p, '/') + 1, ok ? "" : fd < 0 ? " (nicht angelegt)" : " (unvollständig - Schreibfehler)");
        ms_zeile('I', t, NULL, NULL);
        pthread_mutex_lock(&ms_bm);
        ms_arbeitet = false;
        if (!ok && ++ms_png_fehler >= 3 && !ms_bilder_aus) { ms_bilder_aus = true; ms_zeile('I', "BILDER AUS: drei Bilder ließen sich nicht speichern", NULL, NULL); }
        pthread_mutex_unlock(&ms_bm);
    }
    return NULL;
}
static void ms_taste(void) { ms_anlass = SDL_GetTicks(); }
/* 2.0 (27.12.2026): Hintergrund mit Mitschnitt - das Bild wird nur hier ganz gemalt (sonst NUR_LOGIK, stil_11.h) */
static void zeichnen(void);
static void ms_bild_malen(void)
{
#if defined(HINTERGRUND) && !defined(VORSCHAU)
    ms_malen = true; zeichnen(); ms_malen = false;
#endif
}
/* ein Bild des Bildschirms, wenn er sich seit dem letzten verändert hat */
static bool ms_bilder_ende = false;               /* Codex-Prüfung 75: nach der Schlusszeile keine neuen Bilder */
static void ms_bild_jetzt(void)
{
    if (!ms_f || ms_bilder_aus || ms_bilder_ende || !ziel || ms_nr >= 2000 || ziel->format->BytesPerPixel != 4) return;
    if (SDL_MUSTLOCK(ziel)) SDL_LockSurface(ziel);
    uint32_t h = 2166136261u;
    for (int y = 0; y < ziel->h; y += 5) { const uint32_t *z = (const uint32_t *)((const unsigned char *)ziel->pixels + (size_t)y * (size_t)ziel->pitch); for (int x = 0; x < ziel->w; x += 5) { h ^= z[x]; h *= 16777619u; } }
    if (SDL_MUSTLOCK(ziel)) SDL_UnlockSurface(ziel);
    if (h == ms_hash) return;                      /* nichts verändert */
    SDL_Surface *rgb = SDL_ConvertSurfaceFormat(ziel, SDL_PIXELFORMAT_RGB24, 0);
    if (!rgb) return;
    unsigned char *d = malloc((size_t)rgb->w * (size_t)rgb->h * 3);
    if (d) for (int y = 0; y < rgb->h; y++) memcpy(d + (size_t)y * (size_t)rgb->w * 3, (const unsigned char *)rgb->pixels + (size_t)y * (size_t)rgb->pitch, (size_t)rgb->w * 3);
    int w = rgb->w, hh = rgb->h;
    SDL_FreeSurface(rgb);
    if (!d) return;
    ms_hash = h;
    pthread_mutex_lock(&ms_bm);
    if (!ms_faden_da) { pthread_t t; if (basis_faden(&t, ms_bild_faden, NULL) == 0) { pthread_detach(t); ms_faden_da = true; } }
    if (ms_faden_da && ms_warte_n < 3) { ms_warte[ms_warte_n++] = (ms_bild){ d, w, hh, ++ms_nr }; pthread_cond_signal(&ms_bc); d = NULL; }
    else ms_verworfen++;
    pthread_mutex_unlock(&ms_bm);
    free(d);
}
/* nach jedem Durchlauf der Hauptschleife: ein neues Bild, wenn es einen Anlass gibt (400 ms nach einer Taste oder neuen Frage, sonst alle 15 s) */
static void ms_bild_vielleicht(void)
{
    if (!ms_f) return;
    Uint32 jetzt = SDL_GetTicks();
    bool anlass = (ms_anlass && jetzt - ms_anlass >= 400) || jetzt - ms_geprueft >= 15000;
    if (!anlass) return;
    ms_anlass = 0; ms_geprueft = jetzt;
    ms_bild_malen();
    ms_bild_jetzt();
}
/* vor dem Beenden oder Neustart: letztes Bild, auf die noch wartenden Bilder warten (höchstens 4 s), Schlusszeile */
static void ms_ende(const char *wann)
{
    if (!ms_f) return;
    ms_bild_jetzt();
    ms_bilder_ende = true;                         /* Codex-Prüfung 75: danach keine neuen Bilder mehr (sonst stünden BILD-Zeilen hinter ENDE) */
    bool fertig = false;
    for (int i = 0; i < 400; i++) {
        pthread_mutex_lock(&ms_bm); fertig = ms_warte_n == 0 && !ms_arbeitet; pthread_mutex_unlock(&ms_bm);
        if (fertig) break;
        SDL_Delay(10);
    }
    char t[200]; snprintf(t, sizeof t, "ENDE %s bilder=%d verworfen=%d%s", wann, ms_nr, ms_verworfen, fertig ? "" : " (ein Bild wurde noch gespeichert)");
    { arena *a = arena_neu(); ms_schreib_x(zugriff_mitschnitt_zeile(a, 'I', t, NULL, NULL), true); arena_frei(a); }   /* Codex-Prüfung 75: auch bei vollem Puffer */
    for (int i = 0; i < 300; i++) {               /* höchstens 3 s, bis der Text geschrieben ist - hängt das Laufwerk, nicht länger */
        pthread_mutex_lock(&ms_m); bool leer = (ms_puf_n == 0 && !ms_schreibt) || ms_aus; pthread_mutex_unlock(&ms_m);
        if (leer) break;
        SDL_Delay(10);
    }
}
/* NEU (Codex-Prüfung 74): jede Suche beginnt im Mitschnitt mit "I SUCHE <n>" - auch das erneute Nachschauen nach dem Löschen - und nennt die
 * Sprache (sie lässt sich vor der ersten Suche umstellen). So gibt der PC-Nachbau die Suchen nacheinander mit demselben Kern wieder. */
static int ms_suche_nr = 0;
static void ms_suche_beginnen(bool nach_loeschen)
{
    if (!ms_f) return;
    char t[64]; snprintf(t, sizeof t, "I SUCHE %d%s\n", ++ms_suche_nr, nach_loeschen ? " NACH_LOESCHEN" : ""); ms_schreib(NULL, t);
    ms_zeile('I', SP_EN ? "SPRACHE en" : "SPRACHE de", NULL, NULL);
}
static void ms_neusuche(void *c) { (void)c; ms_suche_beginnen(true); ms_speicher("NACH_LOESCHEN"); }
static void ms_oeffnen(void)
{
    const char *o = plattform_test_ordner();
    if (!o) { ui_log(NULL, "TESTLAUF: kein Ordner für Mitschnitt und Bilder (USB-Laufwerk oder /data) - es wird nichts mitgeschnitten."); return; }
    long long fr = plattform_frei_bytes(o);
    if (fr >= 0 && fr < 200LL * 1024 * 1024) { char t[300]; snprintf(t, sizeof t, "TESTLAUF: in %s ist zu wenig Platz (unter 200 MB) - es wird nichts mitgeschnitten.", o); ui_log(NULL, t); return; }
    snprintf(ms_ordner, sizeof ms_ordner, "%s", o);
    time_t j = time(NULL); struct tm tm; localtime_r(&j, &tm);
    char p[256]; snprintf(p, sizeof p, "%s/mitschnitt_%04d-%02d-%02d_%02d%02d%02d.txt", o, tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
    int fd = open(p, O_WRONLY | O_CREAT | O_EXCL | O_APPEND | O_NOFOLLOW | O_CLOEXEC, 0644);
    FILE *f = fd >= 0 ? fdopen(fd, "a") : NULL;
    if (!f) { int e = errno; if (fd >= 0) close(fd); char t[400]; snprintf(t, sizeof t, "TESTLAUF: Mitschnitt nicht anlegbar: %s (%s)", p, strerror(e)); ui_log(NULL, t); return; }
    stbi_write_png_compression_level = 4;          /* schneller packen - die Bilder dürfen etwas größer sein */
    pthread_t sf;
    if (basis_faden(&sf, ms_schreib_faden, NULL) != 0) { fclose(f); ui_log(NULL, "TESTLAUF: Mitschnitt nicht möglich (kein Faden zum Schreiben) - es wird nichts mitgeschnitten."); return; }
    pthread_detach(sf);
    pthread_mutex_lock(&ms_m); ms_f = f; pthread_mutex_unlock(&ms_m);
    char t[400];
    snprintf(t, sizeof t, "%s PS5 Cleanup %s (%s)", MS_MARKE, VERSION_ANZEIGE, plattform_name()); ms_zeile('I', t, NULL, NULL);
    snprintf(t, sizeof t, "KONSOLE modell=%s firmware=%s ddd_bekannt=%d ddd=%d sprache=%s weg=%d sony=%s produkt=%s", KI.modell, KI.firmware, KI.ddd_bekannt ? 1 : 0, KI.ddd, SP_EN ? "en" : "de", KI.modell_weg, KI.modell_sony, KI.produkt);   /* 1.5: weg/sony (#316, #318) */ ms_zeile('I', t, NULL, NULL);
    snprintf(t, sizeof t, "EIGENER_ORT %s", plattform_eigener_ort() ? plattform_eigener_ort() : ""); ms_zeile('I', t, NULL, NULL);
    for (size_t i = 0; i < sizeof TEST_ORDNER_ORTE / sizeof TEST_ORDNER_ORTE[0]; i++) { snprintf(t, sizeof t, "TEST_ORDNER %s", TEST_ORDNER_ORTE[i]); ms_zeile('I', t, NULL, NULL); }   /* für den PC-Nachbau */
    ms_speicher("START");
    snprintf(t, sizeof t, "TESTLAUF: Mitschnitt und Bildschirmbilder kommen in den Ordner %s", o); ui_log(NULL, t);
}
#else
static zugriff *app_zugriff(void) { return plattform_zugriff(); }
#endif
static zugriff *neue_verbindung(void *c) { (void)c; return app_zugriff(); }

typedef enum { AUF_SUCHEN, AUF_KOMPLETT, AUF_AUSWAHL, AUF_DEINST, AUF_SICHERN, AUF_ZURUECK, AUF_VORSCHAU, AUF_SI_WEG } auftrag;   /* AUF_SI_WEG: NEU 1.9 Sicherung löschen */   /* NEU 1.9: Sichern, Fehlendes zurückholen */   /* NEU 1.4: AUF_DEINST = PS5 Cleanup deinstallieren */
#ifdef PRUEFLAUF
static volatile Uint32 pruef_fertig_ab;   /* Zeitpunkt, an dem der Prüflauf fertig war (0 = noch nicht) */
#endif
/* Prüfausgabe für den Vergleich mit 1.0.5 (Schritt 9): dieselben DETAIL-Zeilen wie
 * test/ref105 "detail". Geht nur an die Konsolen-Ausgabe (am PC über websrv /hbldr?pipe=1),
 * nicht auf den Bildschirm und in keine Datei. */
static const char *wf(bool b) { return b ? "True" : "False"; }
static void fundliste_ausgeben(kern *k, const char *titel)
{
    /* F-046 (.44 29.12.2026: je Nachschauen 5 bis 6 MB mehr): die Texte lagen im Speicher des Kerns und blieben bis zum Ende - auch in 1.9 */
    arena *a = arena_neu();
    printf("PRUEF %s SPRACHE=%s ANZAHL=%d\n", titel, SP_EN ? "en" : "de", k->Funde.n);
    for (int i = 0; i < k->Funde.n; i++) {
        eintrag *f = k->Funde.e[i];
        const char *dz = VERB(a, a_fmt(a, "%d", f->Kat), " | ", f->Text, " | basis=", f->TextBasis, " | gruppe=", f->Gruppe ? f->Gruppe : "-", " | teil=", f->Teil ? f->Teil : "-",
               " | gesperrt=", wf(f->Gesperrt), " | paket=", wf(f->Paket), " | nurleer=", wf(f->NurLeer), " | kachel=", wf(f->Kachel), " | smtipp=", wf(f->SmTipp),
               " | quelle=", f->Quelle, " :: ", sl_join(a, &f->Pfade, " | "), " || ", sl_join(a, &f->PfadeBasis, " | "));
#ifndef VORSCHAU
        dz = kern_ohne_identitaet_a(a, dz);   /* E-2912-09 (Prüfung 781 P3-5); am PC stehen nur erfundene Konten drin, dort wird die Zeile verglichen */
#endif
        printf("DETAIL %s\n", dz);
        if (i % 50 == 49) { arena_frei(a); a = arena_neu(); }
    }
    sliste h = r_split(a, h_trim(a, kern_speicher_hinweis(k)), "\n");
    printf("HINWEIS %s\n", sl_join(a, &h, " / "));
    printf("ANZAHL %d\n", k->Funde.n);
    printf("PRUEF ENDE %s\n", titel);
    fflush(stdout); arena_frei(a);
}
static void pruefausgabe(void)
{
    printf("PRUEF KONSOLE modell=%s firmware=%s ddd_bekannt=%s ddd=%d typ=%s digital=%s\n", KI.modell, KI.firmware, wf(KI.ddd_bekannt), KI.ddd, K->MODELL_TYP, wf(K->MODELL_DIGITAL));
    printf("PRUEF LAUFWERK %s\n", kern_laufwerk_text(K));
    printf("PRUEF SPEICHER m2=%s m2_ohne_user=%s usb=%s komprimierung=%d\n", wf(K->m2Da), wf(K->M2_OHNE_USER), wf(K->USB_SPEICHER), K->KOMPRIMIERUNG.n);
    printf("PRUEF EIGENER_ORT %s\n", eigener_ort());
    printf("PRUEF SCHUTZ aktiv=%s unsicher=%s eigen=%s launcher=%s\n", wf(K->SCHUTZ.aktiv), wf(K->SCHUTZ.unsicher), wf(K->SCHUTZ.eigen_gefunden), wf(K->SCHUTZ.launcher_gefunden));
    for (int i = 0; i < K->SCHUTZ.pfade.n; i++) printf("PRUEF SCHUTZPFAD %s\n", K->SCHUTZ.pfade.e[i]);
    if (ablauf_verbunden(&A)) fundliste_ausgeben(K, "MIT_SELBSTSCHUTZ");
#ifdef PRUEFLAUF
    /* Zweite, unsichtbare Suche OHNE Selbstschutz = genau wie 1.0.5 (für den 1:1-Vergleich).
     * Nur lesen; diese Liste wird nirgends angezeigt und kann nicht ausgewählt werden.
     * 1.0.6 Fix (30.10.2026): nur noch im Prüflauf-Bau - bis 1.0.6 lief sie in JEDEM Bau nach jedem Nachschauen mit
     * (doppelte Wartezeit, doppelter Speicher, gleichzeitig mit dem Größenzählen). */
    kern *k2 = kern_neu(plattform_zugriff());
    k2->simulation = true;
    k2->MODELL_TYP = K->MODELL_TYP; k2->MODELL_DIGITAL = K->MODELL_DIGITAL; k2->MODELL_NR = K->MODELL_NR; k2->DDD_BEKANNT = K->DDD_BEKANNT; k2->DDD_STATUS = K->DDD_STATUS;
    VERSUCHE { kern_suche_funde(k2); fundliste_ausgeben(k2, "OHNE_SELBSTSCHUTZ_WIE_105"); }
    FANGE { printf("PRUEF FEHLER zweite Suche: %s\n", ausn_text); } ENDE_VERSUCHE;
    /* Prüflauf vor Schritt 10 (nur lesen): Schutzentscheidung je Pfad, Größen, Auswahl - für den Vergleich
     * mit 1.0.5 ohne Selbstschutz, dazu dasselbe mit Selbstschutz (eigener, unsichtbarer Kern). */
    VERSUCHE { pruef_ausgabe(k2, "OHNE_SELBSTSCHUTZ_WIE_105"); }
    FANGE { printf("PRUEF FEHLER Prüflauf ohne Selbstschutz: %s\n", ausn_text); } ENDE_VERSUCHE;
    kern *k3 = kern_neu(plattform_zugriff());
    k3->simulation = true;
    k3->MODELL_TYP = K->MODELL_TYP; k3->MODELL_DIGITAL = K->MODELL_DIGITAL; k3->MODELL_NR = K->MODELL_NR; k3->DDD_BEKANNT = K->DDD_BEKANNT; k3->DDD_STATUS = K->DDD_STATUS;
    VERSUCHE { kern_selbstschutz_eigener_pfad(k3, eigener_ort()); kern_selbstschutz_ermitteln(k3); kern_suche_funde(k3); pruef_ausgabe(k3, "MIT_SELBSTSCHUTZ"); }
    FANGE { printf("PRUEF FEHLER Prüflauf mit Selbstschutz: %s\n", ausn_text); } ENDE_VERSUCHE;
    kern_frei(k3);
    printf("PRUEFLAUF FERTIG\n"); fflush(stdout);
    pruef_fertig_ab = SDL_GetTicks();    /* Prüflauf: 15 s danach schließt sich das Programm von selbst */
    kern_frei(k2);
#endif
}

/* 1.0.6 Fix (30.10.2026): Speicherverbrauch ins Protokoll - nach dem Nachschauen und wenn alle Größen gezählt sind */
static void speicher_zeile(const char *wann)
{
    /* NEU 1.8 (Arbeitsplan Punkt 1): mit dem Schritt, bei dem der Höchststand entstand; nur Deutsch/Englisch (TP) - übersetzt landete die
     * Zeile in es/pt/fr/it nicht unter „Technische Angaben“ (prot_technisch erkennt sie an „: Arbeitsspeicher“ / „: memory“) */
    char t[400], w[280]; basis_spitze_wo(w, sizeof w, SP_EN);
#ifdef VORSCHAU
    printf("SPEICHER_GENAU %zu\n", basis_speicher_belegt()); fflush(stdout);   /* test_abbruch_asan.py: wächst er mit jedem Nachschauen? (F-046) */
#endif
    snprintf(t, sizeof t, "%s: %s %.0f MB, %s %.0f MB%s%s", wann, TP("Arbeitsspeicher", "memory"), basis_speicher_belegt() / 1048576.0,
             TP("Höchststand", "peak"), basis_speicher_spitze() / 1048576.0, w[0] ? TP(" – bei: ", " – at: ") : "", w);
    ui_log(NULL, t);
}
/* NEU 2.1 (Frühwarnung, da_Chris86 1.1.2027 10:06): was noch gut ging, aber knapp war - Wartezeiten über der Hälfte, Speicher über 100 von 150 MB */
static void vorpruefung_knapp(void)
{
    char g[200], t[260];
    for (int i = 0; i < 16 && basis_frist_zeile(i, g, sizeof g, SP_EN); i++) { snprintf(t, sizeof t, TP("Vorprüfung: Antwort dauerte lange – %s", "Early check: answer took long – %s"), g); ui_log(NULL, t); }
    if (basis_speicher_spitze() > (size_t)100 * 1048576) { snprintf(t, sizeof t, TP("Vorprüfung: Speicher wird knapp – Höchststand %.0f von 150 MB", "Early check: memory is getting tight – peak %.0f of 150 MB"), basis_speicher_spitze() / 1048576.0); ui_log(NULL, t); }
}
static volatile int groessen_gemeldet = 0;
static void groesse_neu_app(void *c)
{
    (void)c;
    neu_zeichnen_bald();                           /* 1.0.8 (4.7): beim Zählen kommt das für jeden Eintrag */
#ifdef VORSCHAU   /* NEU 1.0.8 (PS5-Test 07.11.2026): PC-Vorschau - Zählen sichtbar langsam (VORSCHAU_ZAEHLEN = ms je Eintrag), für Bilder beim Zählen */
    static int zl = -1; if (zl < 0) { const char *e = getenv("VORSCHAU_ZAEHLEN"); zl = e ? atoi(e) : 0; }
    if (zl > 0 && A.hg_n < A.hg_gesamt) SDL_Delay((Uint32)zl);
#endif
    if (!groessen_gemeldet && A.hg_gesamt > 0 && A.hg_n >= A.hg_gesamt) {
        groessen_gemeldet = 1; speicher_zeile(TP("Größen fertig gezählt", "sizes counted")); vorpruefung_knapp();
        /* NEU 2.1 (F-118): wie lange das Zählen dauerte und woran es lag - bis dahin stand bei "nach 30 s nicht fertig" (48 Rückmeldungen) nicht, was so lange brauchte */
        const double dauer = kern_zaehl_dauer(K);
        if (dauer >= 3) { char z[420]; snprintf(z, sizeof z, TP("Zeit: Größen fertig gezählt nach %.0f s – am längsten %.0f s: %s", "Time: sizes counted after %.0f s – longest %.0f s: %s"), dauer, K->ZAEHL_MAX, K->ZAEHL_WER); ui_log(NULL, z); }
    }
    if (A.hg_gesamt > 0 && A.hg_n >= A.hg_gesamt) ablauf_lesefehler_ausgeben(&A);   /* Prüfung 734/735: nach jedem Zählen - gibt nur aus, wenn etwas dazukam */
}
/* NEU 1.0.8 (Codex-Prüfung 105, P2): zählt der Hintergrund gerade? Fehlen Größen, ohne dass noch gezählt wird (Zählen nach einem Lesefehler
 * beendet oder angehalten), heißt es "mind. …" statt endlos "zählt …" */
static bool zaehlen_laeuft(void) { return A.hintergrund && A.hg_gesamt > 0 && A.hg_n < A.hg_gesamt; }
/* NEU 1.0.8 (Arbeitsplan 2.5): In den Rückmeldungen stand „Nicht lesbare Ordner: 48“ (nur die Zahl). Welche Ordner das sind, steht jetzt
 * im Protokoll - es bleibt auf der Konsole, über den QR-Code geht weiter nur die Zahl. Am Verhalten ändert sich nichts: die Ordner bleiben
 * geschützt und werden nicht angeboten. "Zu tief" = tiefer verschachtelt, als der Selbstschutz durchsucht (kern_selbstschutz.c SUCH_TIEFE). */
/* NEU 1.0.10: Systemkürzel in Klartext fürs Protokoll (das Kürzel bleibt dahinter stehen, für die Fehlersuche) */
static const char *lese_grund_text(const char *c)
{
    static const struct { const char *c, *de, *en; } G[] = {
        { "EACCES", "kein Zugriff - gehört vermutlich einem anderen Programm", "no access - probably owned by another program" },
        { "EPERM", "nicht erlaubt", "not permitted" }, { "ENOENT", "inzwischen weg", "gone in the meantime" },
        { "EIO", "Lesefehler des Speichers", "storage read error" }, { "ENOTDIR", "kein Ordner", "not a folder" }, { "ELOOP", "Verknüpfungsschleife", "link loop" },
    };
    for (size_t i = 0; i < sizeof G / sizeof G[0]; i++) if (!strcmp(c, G[i].c)) return VERB(K->a, T(G[i].de, G[i].en), " ", c);
    return c;
}
static void unlesbar_melden(void)
{
    int n = K->SCHUTZ.diag.n, t = K->SCHUTZ.zu_tief.n;   /* in DIESER Suche gefunden (Codex-Prüfung 71); NEU 1.1: "zu viele Dateien" gibt es seit 1.0.10 nicht mehr */
    if (n <= 0) return;
    ui_log(NULL, VERB(K->a, TP("Geschützt und nicht angeboten: ", "Protected and not offered: "), a_fmt(K->a, "%d", n), TP(" Ordner (", " folders ("),
                      a_fmt(K->a, "%d", n - t), TP(" nicht lesbar, ", " not readable, "), a_fmt(K->a, "%d", t), TP(" zu tief verschachtelt", " nested too deep"), "):"));
    for (int i = 0, z = 0; i < n && z < 1000; i++) {   /* Codex-Prüfung 71: alle zeigen (bis 1000) */
        const char *p = K->SCHUTZ.diag.e[i];
        const char *lg = h_hat(&K->SCHUTZ.zu_tief, p) ? NULL : kern_lese_grund(K, p);   /* NEU 1.0.10: warum nicht lesbar */
        z++; ui_log(NULL, VERB(K->a, "   ", p, h_hat(&K->SCHUTZ.zu_tief, p) ? TP("  (zu tief)", "  (too deep)")
                                              : lg ? VERB(K->a, TP("  (nicht lesbar: ", "  (not readable: "), lese_grund_text(lg), ")") : TP("  (nicht lesbar)", "  (not readable)")));
    }
    if (n > 1000) ui_log(NULL, VERB(K->a, TP("   … und ", "   ... and "), a_fmt(K->a, "%d", n - 1000), TP(" weitere", " more")));
}
/* NEU 1.9 (da_Chris86 19.12.2026): Dateien im Systembereich mit echtem Datum - Sony ab Werk trägt dort den 01.01.1980. Nur Auskunft. */
static void sys_datiert_melden(void)
{
    int n = K->SCHUTZ.sys_datiert.n;
    if (n <= 0) return;
    ui_log(NULL, VERB(K->a, TP("Systembereich (/system_ex): ", "System area (/system_ex): "), a_fmt(K->a, "%d", n),
                      TP(" Datei(en) mit echtem Datum - nicht ab Werk (Sony: 01.01.1980), nur Auskunft:", " file(s) with a real date - not factory (Sony: 01/01/1980), info only:")));
    for (int i = 0; i < n; i++) ui_log(NULL, VERB(K->a, "   ", K->SCHUTZ.sys_datiert.e[i]));
}
/* NEU 1.9 (Sichern D: "Letzte Sicherung", Hinweis nach einer Bereinigung): Überblick über die Sicherung - nach jedem Nachschauen und Sichern */
static ablauf_ueberblick SIU; static volatile bool siu_da = false; static pthread_mutex_t siu_m = PTHREAD_MUTEX_INITIALIZER;
/* NEU 1.9 (Prüfung 719 P2-3): "nach einer Bereinigung" erst, wenn mindestens ein Viertel der Sicherung auf der PS5 fehlt - wer nur einzelne
 * gesicherte Apps bewusst löscht, bekommt Geändertes weiter vorangehakt und die Seite öffnet weiter auf "Sichern". Aufruf mit siu_m. */
static bool siu_bereinigt(void) { return siu_da && SIU.fehlt > 0 && (long long)SIU.fehlt * 4 >= (long long)SIU.pruefbar; }
/* F-043 (.44 29.12.2026 16:19: Seite Sichern "kein USB-Laufwerk und keine M.2-SSD gefunden · 436,1 GB frei" - die SSD steckte, aber erst seit dem
 * Nachschauen): der Überblick merkt sich, welche Laufwerke da waren (platten_jetzt). Kommt eins dazu oder geht weg, gilt er nicht mehr, die offene
 * Seite vergleicht bzw. lädt neu und der Überblick wird dabei neu geholt (siu_neu). */
static volatile int siu_platten = -1; static volatile bool siu_neu = false;
static int platten_jetzt(void)
{
    long long f = 0, g = 0;
    return plattform_usb_kennung() * 2 + (plattform_speicher(1, &f, &g) && g > 0);   /* Prüfung 776 P3-5: auch ein zweites oder getauschtes USB-Laufwerk */
}
static bool siu_veraltet(void)   /* Hauptfaden: true = eben für ungültig erklärt */
{
    if (!siu_da || siu_platten == platten_jetzt()) return false;
    pthread_mutex_lock(&siu_m); siu_da = false; pthread_mutex_unlock(&siu_m); siu_neu = true;
    return true;
}
static void siu_holen(void)
{
    if (!ablauf_verbunden(&A) || K->abbruch) return;
    uint64_t t0 = mess_ms(); int pl = platten_jetzt(); ablauf_ueberblick u; ablauf_sicherung_ueberblick(&A, &u);
    pthread_mutex_lock(&siu_m); SIU = u; siu_da = u.geprueft; siu_platten = pl; siu_neu = false; pthread_mutex_unlock(&siu_m);
    char z[200]; snprintf(z, sizeof z, TP("Sicherung: %d Ziel(e), %s, %d Einträge, %d fehlen auf der PS5 (%llu ms)", "Backup: %d target(s), %s, %d entries, %d missing on the PS5 (%llu ms)"),
                          u.ziele, u.zeit ? (u.ort == ORT_M2 ? "M.2" : "USB") : TP("keine", "none"), u.eintraege, u.fehlt, (unsigned long long)(mess_ms() - t0));
    ui_log(NULL, z);
}
/* Unterzeile der Wege 0 (Jetzt sichern) und 1 (Fehlendes zurückholen) auf der Tafel; NULL = der feste Text. *gold: Hinweis hervorheben */
static const char *si_unterzeile(int i, bool *gold)
{
    *gold = false;
    pthread_mutex_lock(&siu_m); ablauf_ueberblick u = SIU; bool da = siu_da; pthread_mutex_unlock(&siu_m);
    if (!da || i > 1) return NULL;
    if (u.ziele == 0) return i == 0 ? T("kein USB-Laufwerk und keine M.2-SSD gefunden", "no USB drive and no M.2 SSD found") : NULL;
    /* NEU 1.9 (da_Chris86 19.12.2026 20:08): ein Lauf kam nicht zu Ende (Neustart) - nur ein Hinweis, der Rest wird still erledigt */
    if (i == 0 && u.si_unterbrochen) { *gold = true; return T("Die letzte Sicherung wurde nicht fertig – bitte noch einmal sichern", "The last backup did not finish – please back up again"); }
    if (i == 1 && u.zu_unterbrochen) { *gold = true; return T("Das letzte Zurückholen wurde nicht fertig – bitte noch einmal zurückholen", "The last restore did not finish – please restore again"); }
    if (u.zeit == 0 && u.neuer_version) { *gold = true; return T("Sicherung von einer neueren Version – bitte PS5 Cleanup aktualisieren", "Backup from a newer version – please update PS5 Cleanup"); }   /* Prüfung 729 P2-2 */
    if (u.zeit == 0 && u.unlesbar) { *gold = true; return T("Sicherung nicht lesbar", "Backup not readable"); }
    if (u.zeit == 0) return i == 0 ? T("noch keine Sicherung – hake an, was gesichert werden soll", "no backup yet – tick what should be backed up") : T("noch keine Sicherung da", "no backup yet");
    if (i == 0) {
        time_t z = (time_t)u.zeit; struct tm tm; char d[48] = "";
        if (localtime_r(&z, &tm) && tm.tm_year >= 100) strftime(d, sizeof d, T("%d.%m., %H:%M", "%d/%m, %H:%M"), &tm);
        return a_fmt(fa, T("gesichert: %s · %s", "backed up: %s · %s"), d, u.ort == ORT_M2 ? T("M.2-SSD", "M.2 SSD") : T("USB-Laufwerk", "USB drive"));
    }
    if (u.fehlt <= 0) return NULL;
    *gold = true;
    return u.fehlt == 1 ? T("1 gesicherter Eintrag fehlt auf der PS5", "1 backed-up entry is missing on the PS5")
                        : a_fmt(fa, T("%d gesicherte Einträge fehlen auf der PS5", "%d backed-up entries are missing on the PS5"), u.fehlt);
}
static void lauf_suchen(void *x)
{
    (void)x;
    groessen_gemeldet = 0;
    ablauf_hintergrund_anhalten(&A);
#ifdef MITSCHNITT
    ms_suche_beginnen(false); ms_speicher("SUCHE");
#endif
    uint64_t m0 = mess_ms();   /* NEU 1.3: Teilzeiten des Nachschauens */
    kern_verbinden(K, app_zugriff());
    uint64_t m1 = mess_ms();
    /* NEU 1.4 (PS5-Prüfung 26.11.2026: "Abbrechen" kam erst nach 2-3 s, auf langsamen Konsolen nach bis zu 25 s): schon der Selbstschutz
     * lässt sich abbrechen. Bricht er ab, gilt eine frühere Liste nicht mehr (der Schutz ist nur halb ermittelt) - wie beim Abbrechen der Suche */
    kern_abbruch_verbinden(K);
    A.abbrechbar = true;
    VERSUCHE {
        /* Selbstschutz (NEU 1.1): eigener Ort + Homebrew Launcher, auf allen Speichern */
#ifdef HINTERGRUND
        kern_selbstschutz_im_speicher(K);   /* NEU 1.3: als Hintergrundprogramm ohne eigenen Ordner (Arbeitsordner "/") */
#else
        kern_selbstschutz_eigener_pfad(K, eigener_ort());
#endif
        kern_selbstschutz_ermitteln(K);
        if (K->abbruch) wirf(AUSN_ABBRUCH, "");
    }
    FANGE { A.abbrechbar = false; K->FUNDE_GUELTIG = false; WEITERWERFEN(); } ENDE_VERSUCHE;
    uint64_t m2 = mess_ms();
    static char modell_text[200];   /* 1.5 (#316, #318): woher die Nummer stammt - fester Puffer, weil hier ein eigener Faden läuft */
    if (KI.modell_weg) snprintf(modell_text, sizeof modell_text, "%s (%s %s)", KI.modell, T("über sysctl; Sony meldete", "via sysctl; Sony reported"), KI.modell_sony);
    else if (KI.produkt[0]) snprintf(modell_text, sizeof modell_text, "%s (%s %s)", KI.modell, T("keine gültige Konsolennummer; Produktcode", "no valid console number; product code"), KI.produkt);
    {   /* NEU 1.5 (da_Chris86 01.12.2026): welche Payloads beim Nachschauen liefen, ins Protokoll - grenzt Fehlerquellen ein */
        static char hg_liste[600]; char roh[400]; size_t g = 0;
        int n = plattform_hintergrund(roh, sizeof roh);
        hg_liste[0] = 0;
        if (n > 0) for (const char *q = roh; *q && g + 3 < sizeof hg_liste; q++) { if (*q == ',') { hg_liste[g++] = ','; hg_liste[g++] = ' '; } else hg_liste[g++] = *q; }
        hg_liste[g] = 0;
        K->HG_LISTE = n < 0 ? NULL : hg_liste;
    }
    { static bool einmal = false; if (!einmal && KI.start_diag[0]) { einmal = true; ui_log(NULL, KI.start_diag); } }   /* NEU 1.9 (Prüfung 732 C1.6) */
    ablauf_suchen(&A, KI.modell_weg || KI.produkt[0] ? modell_text : KI.modell, KI.firmware);
    {
        uint64_t m3 = mess_ms(); char z[240];
        snprintf(z, sizeof z, T("Zeit: Nachschauen %llu ms (Verbinden %llu ms, Selbstschutz %llu ms, Suchen %llu ms)",
                                "Time: scan %llu ms (connect %llu ms, self-protection %llu ms, search %llu ms)"),
                 (unsigned long long)(m3 - m0), (unsigned long long)(m1 - m0), (unsigned long long)(m2 - m1), (unsigned long long)(m3 - m2));
        ui_log(NULL, z);
    }
    {   /* NEU 1.4 (#119): Aufschlüsselung des Selbstschutzes - zeigt auf langsamen Konsolen, wo die Zeit hingeht */
        schutz_mess *M = &K->MESS119; char z[400];
        snprintf(z, sizeof z, T("Selbstschutz: /user/data %.0f ms, M.2 %.0f ms, USB-Erw %.0f ms, download %.0f ms, temp %.0f ms, bgft %.0f ms, USB-Sticks %.0f ms; Dateien geöffnet %ld, davon ELF ganz gelesen %ld (%lld MB)",
                                "Self-protection: /user/data %.0f ms, M.2 %.0f ms, USB-ext %.0f ms, download %.0f ms, temp %.0f ms, bgft %.0f ms, USB sticks %.0f ms; files opened %ld, of which ELF fully read %ld (%lld MB)"),
                 M->ort_ms[0], M->ort_ms[1], M->ort_ms[2], M->ort_ms[3], M->ort_ms[4], M->ort_ms[5], M->ort_ms[6],
                 M->geoeffnet, M->elf_gelesen, (long long)(M->bytes_elf / (1024LL*1024)));
        ui_log(NULL, z);
    }
    {   /* NEU 1.5 (#812: Nachschauen 22 s, Grenze erreicht): wie lange das Lesen der Programmdateien dauerte */
        char z[200];
        snprintf(z, sizeof z, TP("Zeit: Programme lesen %.0f ms (%d Programmdateien, %lld MB%s)", "Time: reading programs %.0f ms (%d program files, %lld MB%s)"),
                 K->MESS_REZ_MS, K->MESS_REZ_DATEIEN, (long long)(K->MESS_REZ_BYTES / (1024LL*1024)), K->MESS_REZ_VOLL == 1 ? TP(", Grenze erreicht", ", limit reached") : K->MESS_REZ_VOLL == 2 ? TP(", nicht alles lesbar", ", not everything readable")
                 : K->MESS_REZ_VOLL == 3 ? TP(", Lesezeit um – langsamer Speicher", ", reading time up – slow storage") : "");   /* NEU 1.8 (#1391) */
        ui_log(NULL, z);
        {   /* NEU 2.0 (28.12.2026): die Laufwerke werden zugleich gelesen - je Speicher, wie viel neu gelesen wurde und nach welcher Zeit er fertig war */
            char g[400]; size_t gl = 0; const char *const on[4] = { TP("intern", "internal"), "M.2", TP("erweiterter Speicher", "extended storage"), "USB" };
            for (int o = 0; o < 4 && gl < sizeof g; o++) if (K->SUCHE_LW_GES[o] > 0)
                gl += (size_t)snprintf(g + gl, sizeof g - gl, "%s%s %lld MB %s", gl ? ", " : "", on[o], (long long)(K->SUCHE_LW_GES[o] / (1024LL*1024)), K->SUCHE_LW_MS[o] ? "" : TP("(nicht fertig)", "(not finished)")),
                gl += K->SUCHE_LW_MS[o] && gl < sizeof g ? (size_t)snprintf(g + gl, sizeof g - gl, "%.1f s", K->SUCHE_LW_MS[o] / 1000.0) : 0;
            if (gl) { char gz[480]; snprintf(gz, sizeof gz, "%s%s", TP("   zugleich gelesen: ", "   read at the same time: "), g); ui_log(NULL, gz); }
        }
        if (K->MESS_BELEG_GELESEN + K->MESS_BELEG_BEKANNT > 0) { char g[200]; snprintf(g, sizeof g, TP("   Programme der Kacheln: %d noch einmal gelesen, %d schon bekannt", "   programs of the tiles: %d read again, %d already known"), K->MESS_BELEG_GELESEN, K->MESS_BELEG_BEKANNT); ui_log(NULL, g); }
        if (K->MESS_TEILE[0]) { char g[800]; snprintf(g, sizeof g, "%s%s", TP("   Teile von Schritt 9 und 11 über 200 ms (ms): ", "   parts of steps 9 and 11 above 200 ms (ms): "), K->MESS_TEILE); ui_log(NULL, g); }
        if (K->MESS_REZ_GRUND[0]) {   /* NEU 1.9 (da_Chris86 23.12.2026): warum nicht alles gelesen wurde - zum Nachstellen */
            char g[400]; snprintf(g, sizeof g, TP("   nicht alles gelesen – erste Stelle: %s (%d Stellen insgesamt)", "   not everything read – first place: %s (%d places in total)"), K->MESS_REZ_GRUND, K->MESS_REZ_GRUENDE);
            ui_log(NULL, g);
        }
    }
    if (zugriff_mess_summe() >= 3000.0) {   /* NEU 2.0 (GitHub #12): dauerte das Lesen länger, steht im Protokoll, was wie lange */
        char z[1200];
        for (int i = 0; zugriff_mess_zeile(i, z, sizeof z); i++) ui_log(NULL, z);
    }
    siu_holen();   /* NEU 1.9 (Sichern D) */
    unlesbar_melden(); sys_datiert_melden();   /* NEU 1.0.8 (Arbeitsplan 2.5) */
    pruefausgabe();
    speicher_zeile(TP("Nachschauen fertig", "scan finished"));
    mess_bericht();   /* NEU 1.3 */
#ifdef MITSCHNITT   /* NEU 1.0.10 (da_Chris86 14.11.2026 08:25, pbc-engine2.elf legte seinen Ordner nach dem Löschen neu an): Test-Fassung - was läuft */
    {
        static char pl[32768]; int n = plattform_prozessliste(pl, sizeof pl);
        if (n >= 0 || n <= -2) {
            char t[160]; snprintf(t, sizeof t, "TESTLAUF: laufende Programme: %d%s (Nummer, Eltern, Benutzer, Name, Pfad)", n >= 0 ? n : -2 - n, n >= 0 ? "" : " - Liste gekürzt"); ui_log(NULL, t);
            for (char *z = pl; *z; ) { char *e = strchr(z, '\n'); if (e) *e = 0; ui_log(NULL, z); if (!e) break; z = e + 1; }
        }
    }
#endif
}
static volatile int such_nr = 0;   /* NEU 1.0.9 (Browser): zählt jedes fertige Nachschauen - Befehle zu einer alten Liste gelten nicht */
static volatile int nachschau_nr = 0;   /* NEU 1.0.9 (Codex-Prüfung 145, P3): zählt nur fertige Nachschauen (Auftrag "Nachschauen") - danach
                                         * zeigt der Browser erst die Übersicht, wie der Fernseher; unabhängig davon, wann er nachfragt */
/* 1.9 (Umbau 19.12.2026, da_Chris86 18.12.: "keine Kontrolle, was gesichert wird"): gesichert wird, was auf der Seite "Sichern" angehakt ist
 * (eintrag.SiWahl, Jailbreak dort ein eigener Bereich, nicht vorangehakt) - der Schalter "Jailbreak mitsichern" ist weg */
/* NEU 1.9 (UI 19.12.2026, da_Chris86: "macht es so Sinn?" - "Sichern (270)", kopiert wurden 13): Vergleich vor dem Sichern. Der Arbeitsfaden
 * legt ihn hin, solange G.beschaeftigt ist - die Seite liest ihn erst danach (sw_bauen kopiert, was sie braucht). */
static arena *vsa; static ablauf_vorschau VS; static int vs_fuer = -1, vs_nr = 0, vs_versucht = -1;
static void job_vorschau(void *x)
{
    int nr = such_nr;
    arena *n = arena_neu(); ablauf_vorschau v; ablauf_sicherung_vorschau((ablauf *)x, n, &v);
    if (K->abbruch) { arena_frei(n); return; }   /* abgebrochen: beim nächsten Öffnen neu */
    if (vsa) arena_frei(vsa);
    vsa = n; VS = v; vs_fuer = nr; vs_nr++;
    if (siu_neu) siu_holen();   /* F-043 */
}
static void job_sichern(void *x) { ablauf_sichern((ablauf *)x, true, true); vs_fuer = -1; siu_holen(); }   /* danach neu vergleichen */   /* 1.9 (Sichern D): danach den Überblick neu */
static volatile bool rw_zurueck_ok;   /* 1.9 (Umbau 19.12.): beim Zurückholen wurde wirklich etwas bestätigt - nur dann ist die Liste danach alt */
#ifdef KERN_LOESCHEN
static int titel_zu_liste(const char *liste);   /* fragen.c */
#endif
static void job_zurueck(void *x)
{
#ifdef KERN_LOESCHEN
    K->titel_zu = titel_zu_liste;   /* NEU 2.0 (28.12.2026): offene Spiele vor dem Zurückholen schließen */
#endif
    rw_zurueck_ok = false; ablauf_selbst_zurueck((ablauf *)x); siu_holen(); }
static void job_si_weg(void *x) { ablauf_sicherung_loeschen((ablauf *)x); vs_fuer = -1; siu_holen(); }   /* NEU 1.9 */
/* NEU 2.1 (F-126): sieht während des Nachschauens viermal in der Sekunde nach, ob ein anderes Programm die Spiele ausblendet - die 8 s liegen sonst leicht dazwischen */
static volatile int verdeckt_waechter_an, verdeckt_gesehen;
static void *verdeckt_waechter(void *x)
{
    (void)x; char von[256];
    while (__atomic_load_n(&verdeckt_waechter_an, __ATOMIC_ACQUIRE)) { if (plattform_spiele_verdeckt(von, sizeof von)) __atomic_store_n(&verdeckt_gesehen, 1, __ATOMIC_RELEASE); SDL_Delay(250); }
    return NULL;
}
static pthread_t verdeckt_faden; static bool verdeckt_faden_da;
static void verdeckt_mitsehen(void)
{
    verdeckt_gesehen = 0; verdeckt_waechter_an = 1; verdeckt_faden_da = basis_faden(&verdeckt_faden, verdeckt_waechter, NULL) == 0;
    if (!verdeckt_faden_da) ui_log(NULL, TP("Ob ein anderes Programm zwischendurch die Spiele ausblendet, lässt sich gerade nicht mitverfolgen.", "Cannot watch right now whether another program hides the games in between."));
}
static bool verdeckt_mitgesehen(void)   /* true = die Spiele waren zwischendurch ausgeblendet */
{
    __atomic_store_n(&verdeckt_waechter_an, 0, __ATOMIC_RELEASE); if (verdeckt_faden_da) pthread_join(verdeckt_faden, NULL);
    verdeckt_faden_da = false; return verdeckt_gesehen != 0;
}
static bool spiele_sichtbar(void *c, int was)   /* A.sichtbar (ablauf.h) */
{
    (void)c;
    if (was == 1) { verdeckt_mitsehen(); return true; }
    if (was == 2) return !verdeckt_mitgesehen();
    if (was != 3 && spiele_sichtbar_abwarten()) return true;
    if (nach_aktion == 1 || nach_aktion == 2) return false;   /* Prüfung 815 P2: PS5 Cleanup endet gleich oder die PS5 startet neu - auf eine Meldung könnte niemand mehr antworten */
    verdeckt_melden(was == 3 || was == 5 ? 1 : was == 4 ? 2 : 0); return false;
}
static void *arbeit(void *x)
{
    auftrag a = (auftrag)(intptr_t)x;
    if (a != AUF_VORSCHAU) fundliste_vergessen();
    bool verdeckt = a != AUF_SUCHEN && !spiele_sichtbar_abwarten();   /* NEU 2.1 (F-126): Löschen, Sichern, Zurückholen nie mit ausgeblendeten Spielen */
    if (verdeckt) verdeckt_melden(0);
    ablauf_firmware(&A, KI.firmware);   /* NEU 2.0 (28.12.2026): Grenzen je Firmware - auch beim Zurückholen ohne Nachschauen */
    if (a == AUF_SUCHEN) {
        rm_such_start = SDL_GetTicks();
        for (int lauf_nr = 0; lauf_nr < 2; lauf_nr++) {   /* 1.9 (Ruhemodus): höchstens einmal von selbst wiederholen */
        __atomic_store_n(&K->LAUFWERK_WEG, 0, __ATOMIC_RELEASE);
        for (int vn = 0; ; vn++) {   /* NEU 2.1 (F-126): waren die Spiele zwischendurch ausgeblendet, noch einmal nachschauen (höchstens dreimal) */
            verdeckt = !spiele_sichtbar_abwarten(); if (verdeckt) break;
            verdeckt_mitsehen();
            ablauf_starte(&A, lauf_suchen, NULL);
            if (!verdeckt_mitgesehen() || !ablauf_verbunden(&A) || K->abbruch) break;
            if (vn >= 2) { verdeckt = true; break; }
            ui_log(NULL, TP("Während des Nachschauens hat ein anderes Programm die installierten Spiele kurz ausgeblendet – es wird noch einmal nachgeschaut.", "Another program briefly hid the installed games during the scan – scanning once more."));
            K->SUCHE_SCHRITT = 0; K->SUCHE_TEIL = 0; K->SUCHE_ORT = -1; suche_seit = SDL_GetTicks();
        }
        if (verdeckt) { __atomic_store_n(&K->FUNDE_GUELTIG, false, __ATOMIC_RELEASE); break; }
        /* NEU 1.9 (da_Chris86 21.12.2026 15:49: "Bei Nachschauen nach 100% steigt die Anzahl ... immer noch nach oben", 17:38 "es wird immer noch
         * nachgezählt"): die Übersicht kommt erst, wenn die Größen gezählt sind - der Ring läuft dabei von 60 auf 100 % (suche_pz11). Abbrechen
         * zeigt die Übersicht gleich (gezählt wird dann wie bisher im Hintergrund weiter, "wird noch gezählt"). */
        bool warten_ab = false;
        if (ablauf_verbunden(&A) && !K->abbruch && zaehlen_laeuft()) {
            /* Prüfung 715 P2-1: höchstens 30 s - hängt ein Laufwerk oder ist die Konsole sehr voll, kommt die Übersicht trotzdem, und gezählt
             * wird wie bisher im Hintergrund weiter ("wird noch gezählt") */
            uint64_t z0 = mess_ms();
            A.abbrechbar = true;
            while (zaehlen_laeuft() && !K->abbruch && mess_ms() - z0 < 30000) SDL_Delay(40);
            A.abbrechbar = false;
            bool zeit_um = zaehlen_laeuft() && !K->abbruch;
            warten_ab = K->abbruch; K->abbruch = false;   /* die Suche selbst ist fertig - nur das Warten wurde abgebrochen */
            char z[200]; snprintf(z, sizeof z, TP("Zeit: Größen zählen vor der Übersicht %llu ms%s", "Time: counting sizes before the overview %llu ms%s"),
                                  (unsigned long long)(mess_ms() - z0), warten_ab ? TP(" (abgebrochen, zählt im Hintergrund weiter)", " (cancelled, keeps counting in the background)")
                                  : zeit_um ? TP(" (nach 30 s nicht fertig, zählt im Hintergrund weiter)", " (not done after 30 s, keeps counting in the background)") : "");
            ui_log(NULL, z);
        }
        /* NEU 1.9 (Ruhemodus-Test .102 21.12.2026): war beim Zählen ein USB-Laufwerk bzw. der erweiterte Speicher weg (die PS5 hängt sie beim
         * Einschlafen aus), stimmt die Liste nicht - warten, bis das Laufwerk wieder da ist (höchstens 60 s), dann einmal neu nachschauen */
        int weg = __atomic_load_n(&K->LAUFWERK_WEG, __ATOMIC_ACQUIRE);
        if (!weg || lauf_nr > 0 || !ablauf_verbunden(&A) || K->abbruch || warten_ab) break;   /* Prüfung 715 P3-1: Abbrechen gilt auch hier */
        ui_log(NULL, TP("Ein Laufwerk war während des Nachschauens nicht erreichbar (Ruhemodus oder abgezogen) – warte bis zu 30 s darauf.",
                        "A drive was unreachable during the scan (rest mode or unplugged) – waiting up to 30 s for it."));
        ui_stand(NULL, T("Ein Laufwerk war kurz weg – warte darauf und schaue noch einmal nach …", "A drive was briefly gone – waiting for it and scanning again …"), ABLAUF_UNBESTIMMT);
        __atomic_store_n(&laufwerk_warten, true, __ATOMIC_RELEASE);   /* Prüfung 716 P3-1: der Titel der Nachschauen-Seite sagt es */
        A.abbrechbar = true;   /* Prüfung 715 P3-1: das Warten lässt sich abbrechen (dann gilt die Liste wie sie ist - mit "mind." bei Ungezähltem) */
        bool zurueck = false;
        for (int i = 0; i < 60 && !K->abbruch && !zurueck; i++) { long long fr = 0, ge = 0; if (plattform_speicher(weg, &fr, &ge) && ge > 0) zurueck = true; else SDL_Delay(500); }
        if (zurueck && !K->abbruch) SDL_Delay(2000);   /* das Laufwerk ist eingehängt - kurz zur Ruhe kommen lassen (Prüfung 716 P3-2: nur dann) */
        A.abbrechbar = false;
        __atomic_store_n(&laufwerk_warten, false, __ATOMIC_RELEASE);
        if (K->abbruch || !zurueck) {   /* Prüfung 716 P3-2: nicht still - die Liste zeigt Einträge eines fehlenden Laufwerks */
            ui_log(NULL, K->abbruch ? TP("Warten abgebrochen – kein neues Nachschauen. Einträge auf dem weggefallenen Laufwerk stehen ohne volle Größe in der Liste (\"mind.\").",
                                         "Waiting cancelled – no new scan. Entries on the missing drive are listed without their full size (\"at least\").")
                                      : TP("Das Laufwerk kam in 30 s nicht wieder – kein neues Nachschauen. Einträge darauf stehen ohne volle Größe in der Liste (\"mind.\"); bitte nach dem Anstecken noch einmal nachschauen.",
                                           "The drive did not come back within 30 s – no new scan. Entries on it are listed without their full size (\"at least\"); please scan again after plugging it in."));
            K->abbruch = false; break;
        }
        ui_log(NULL, TP("Laufwerk wieder da – es wird noch einmal nachgeschaut.", "Drive is back – scanning once more."));
        K->SUCHE_SCHRITT = 0; K->SUCHE_TEIL = 0; K->SUCHE_ORT = -1; suche_seit = SDL_GetTicks();
        }
        /* NEU 1.4: Ring auf 100 %, bevor die Übersicht kommt (beim Nachschauen nach dem Löschen ist der Ring nicht zu sehen - dort höchstens 1 s
         * Wartezeit; nach_loeschen gehört dem Hauptfaden und wird hier bewusst nicht gelesen, Codex-Prüfung 552) */
        if (verdeckt) verdeckt_melden(0);
        if (!verdeckt && ablauf_verbunden(&A) && !K->abbruch) { __atomic_store_n(&ring_ende, true, __ATOMIC_RELEASE); ring_auf_100(2); }
        if (!verdeckt && ablauf_verbunden(&A) && !K->abbruch) ablauf_starte(&A, (void (*)(void *))ablauf_trophaeen_pruefen, &A);   /* NEU 2.1 (F-116) */
    }
    else if (verdeckt) { }   /* F-126: gemeldet, nichts getan */
    else if (a == AUF_KOMPLETT) ablauf_starte(&A, (void (*)(void *))ablauf_komplett, &A);
    else if (a == AUF_DEINST) ablauf_starte(&A, (void (*)(void *))ablauf_deinstallieren, &A);   /* NEU 1.4 */
    else if (a == AUF_SICHERN) ablauf_starte(&A, job_sichern, &A);                                /* NEU 1.9 */
    else if (a == AUF_SI_WEG) ablauf_starte(&A, job_si_weg, &A);                                  /* NEU 1.9 */
    else if (a == AUF_VORSCHAU) ablauf_starte(&A, job_vorschau, &A);                              /* NEU 1.9 (UI 19.12.) */
    else if (a == AUF_ZURUECK) { ablauf_starte(&A, job_zurueck, &A); if (rw_zurueck_ok) { GESUCHT = false; AUSWAHL_OFFEN = false; } }   /* 1.9: nach dem Zurückholen neu nachschauen (Liste wäre alt) - nicht nach Abbrechen */
    else ablauf_starte(&A, (void (*)(void *))ablauf_auswahl, &A);
    if (A.liste_fehlt) { A.liste_fehlt = false; GESUCHT = false; AUSWAHL_OFFEN = false; }   /* NEU 2.1 (F-126): nach dem Löschen keine neue Liste - zurück zur Startseite */
    if (a == AUF_SUCHEN) {
        GESUCHT = ablauf_verbunden(&A) && !verdeckt; AUSWAHL_OFFEN = false;
        /* NEU 1.0.7: für die QR-Rückmeldung nur Zahlen und Kürzel merken (Reihenfolge der Bereiche wie am Bildschirm) */
        int bereich[7] = {0}; bool sm_da = false; char jb[80] = "";
        if (GESUCHT) {
            static const int REIHE[7] = { 1, 6, 2, 3, 4, 5, 7 };
            for (int i = 0; i < K->Funde.n; i++) {
                eintrag *f = K->Funde.e[i];
                for (int b = 0; b < 7; b++) if (f->Kat == REIHE[b]) bereich[b]++;
                if (f->Art == ART_SM_KACHEL || f->Art == ART_SM_DATEI) sm_da = true;
            }
            arena *ra = arena_neu(); snprintf(jb, sizeof jb, "%s", kern_jailbreak_kuerzel(K, ra)); arena_frei(ra);
        }
        pthread_mutex_lock(&rm_m);
        rm_stand.gesucht = GESUCHT; rm_stand.gefunden = GESUCHT ? K->Funde.n : 0;
        memcpy(rm_stand.bereich, bereich, sizeof bereich); rm_stand.sm_da = sm_da; snprintf(rm_stand.jb, sizeof rm_stand.jb, "%s", jb);
        rm_stand.unlesbar = GESUCHT ? K->SCHUTZ.unlesbar.n : 0;
        if (GESUCHT) kern_rm_unlesbar(K, rm_stand.uz, sizeof rm_stand.uz); else rm_stand.uz[0] = 0;   /* NEU 1.0.10 */
        snprintf(rm_stand.db, sizeof rm_stand.db, "%s", GESUCHT ? K->APPDB_RM : "");   /* NEU 1.0.10: Datenbank-Übersicht */
        rm_stand.m2 = GESUCHT && K->m2Da; rm_stand.ext = GESUCHT && K->USB_SPEICHER; rm_stand.usb = GESUCHT && K->STICK_DA;
        /* NEU 1.0.8 (PS5-Test 06.11.2026, Befund 9): in der Rückmeldung stand "Dauer 1 s" - das war das letzte, schnelle Nachschauen nach
         * dem Löschen. Jetzt zählt das längste Nachschauen dieses Starts (meist das erste) */
        if (GESUCHT) { int d = (int)((SDL_GetTicks() - rm_such_start) / 1000); if (d > rm_stand.dauer_s) rm_stand.dauer_s = d; }
        pthread_mutex_unlock(&rm_m);
        /* NEU 1.8 (Arbeitsplan Punkt 1, Gegenprobe - da_Chris86 09.12.2026: „wieder genau so ein Fall, wo das Protokoll einen Fehler nicht
         * aufgreift“): was die Rückmeldung nur als Zahl schickt und sonst in keiner Zeile steht - Bereiche, Jailbreak-Einstiege, Speicher */
        if (GESUCHT) {
            const char *ja = TP("ja", "yes"), *nein = TP("nein", "no");
            char z[400]; snprintf(z, sizeof z, TP("Rückmeldung (nur Zahlen): Einträge je Bereich %d Spiele, %d Apps, %d Spielstände, %d Trophäen, %d Bilder & Videos, %d Sonstiges, %d Jailbreak"
                                                  " · Jailbreak-Einstiege %s · M.2 %s, erweiterter Speicher %s, USB-Laufwerk %s · ShadowMount-Spiele %s",
                                                  "Feedback (numbers only): entries per area %d games, %d apps, %d saves, %d trophies, %d pictures & videos, %d other, %d jailbreak"
                                                  " · jailbreak entry points %s · M.2 %s, extended storage %s, USB drive %s · ShadowMount games %s"),
                     bereich[0], bereich[1], bereich[2], bereich[3], bereich[4], bereich[5], bereich[6], jb[0] ? jb : "-",
                     K->m2Da ? ja : nein, K->USB_SPEICHER ? ja : nein, K->STICK_DA ? ja : nein, sm_da ? ja : nein);
            ui_log(NULL, z);
        }
    } else { K->RM_ERFASSEN = false; rm_loeschen_merken(); }   /* auch nach einem Abbruch (dann gibt es keinen Endbildschirm) */
    basis_schritt = T("Liste/Menü", "list/menu");
    if (a == AUF_SUCHEN && GESUCHT) __atomic_add_fetch(&nachschau_nr, 1, __ATOMIC_ACQ_REL);
    if (a != AUF_VORSCHAU) __atomic_add_fetch(&such_nr, 1, __ATOMIC_ACQ_REL);   /* 1.9 (UI 19.12.): der Vergleich ändert die Liste nicht. NEU 1.0.9: neue Liste für den Browser - nach jeder Arbeit, auch nach dem Löschen (danach
                                                          * schaut der Kern neu nach; Codex-Prüfung 140, P2) */
    G.beschaeftigt = false; neu_zeichnen();
    return NULL;
}
static auftrag auftrag_jetzt = AUF_SUCHEN;
/* NEU 1.4 (PS5-Test 23.11.2026): Abschluss nach "PS5 Cleanup deinstallieren" - statt "Alles gelöscht · 0 Byte · Es wurde nichts gelöscht" */
static const char *deinst_titel(bool fehler, bool sim) { return fehler ? T("PS5 Cleanup ist noch nicht ganz weg.", "PS5 Cleanup is not completely gone yet.") : sim ? T("SIMULATION: PS5 Cleanup würde entfernt.", "SIMULATION: PS5 Cleanup would be removed.") : T("PS5 Cleanup wird entfernt.", "PS5 Cleanup is being removed."); }
static const char *deinst_satz(bool fehler, bool sim) { return fehler ? T("Was übrig ist, steht im Protokoll.", "The log shows what is left.") : sim ? T("SIMULATION: Es wird nichts entfernt.", "SIMULATION: nothing is removed.") : T("Fast fertig – den Rest erledigt PS5 Cleanup beim Beenden oder Neustart.", "Almost done – PS5 Cleanup does the rest when you quit or restart."); }
static const char *deinst_leer(void) { return T("Deine Spiele und Daten bleiben, wie sie sind.", "Your games and data stay as they are."); }   /* NEU 1.0.8 (4.5): was gerade läuft (Seite "Nachschauen läuft", Schritt oben) */
static Uint32 arbeit_seit = 0;               /* NEU 1.0.8 (4.5): seit wann ("Läuft seit") */
static bool nach_loeschen = false;           /* NEU 1.0.8 (Codex-Prüfung 76): "Fertig" war da - der Kern schaut gerade neu nach */
static bool si_offen;   /* NEU 1.9 (Prüfung 685 P3-1): unten definiert */
static bool sp_eigen;   /* 1.9 (Umbau 19.12.): das Nachschauen startet die Seite Sichern selbst - sie bleibt offen und zeigt den Fortschritt */
static bool md_schon_gewartet, md_schon_geoeffnet, md_ohne_kstuff;   /* NEU 1.9 (Prüfung 695 P2-2): Bilder und Videos - je Lauf einmal warten bzw. die App öffnen */
/* NEU 1.4 (PS5-Prüfung 26.11.2026, "Nochmal nachschauen"/Sprache): der Ring zeigte im ersten Bild noch den Stand der letzten Suche (91 %), bis
 * der Selbstschutz Schritt 0 meldete - jede Suche beginnt sichtbar bei 0. F-032 (27.12.2026): Browser und TV-App bekamen ebenso noch den alten
 * Stand (77 %, suche_pz11_jetzt wird erst beim Zeichnen gerechnet). Und es gehört VOR den Arbeitsfaden: startete der verspätet, zeichnete der
 * Hauptfaden dazwischen noch das Ende der letzten Suche (ring_ende -> 100 %, Gesamttest 23:12) */
static void suche_anzeige_null(void)   /* Hauptfaden, solange kein Arbeitsfaden läuft */
{
    K->SUCHE_SCHRITT = 0; K->SUCHE_TEIL = 0; K->SUCHE_ORT = -1;
    for (int i = 2; i < 8; i++) weich_w[i] = 0;
    __atomic_store_n(&weich_zehntel[2], 0, __ATOMIC_RELEASE);
    __atomic_store_n(&ring_ende, false, __ATOMIC_RELEASE);
    suche_pz11_jetzt = 0;
}
static void starte(auftrag a)
{
    if (G.beschaeftigt) return;
    G.beschaeftigt = true;
    md_schon_gewartet = md_schon_geoeffnet = md_ohne_kstuff = false;   /* jeder Lauf versucht es neu */
    if (a != AUF_SICHERN && a != AUF_ZURUECK && a != AUF_VORSCHAU && !(a == AUF_SUCHEN && sp_eigen)) si_offen = false;   /* Prüfung 685 (P3-1): ein anderer Ablauf schließt die Tafel - sie liegt nie über einer Frage */
    sp_eigen = false;
    auftrag_jetzt = a; suche_seit = arbeit_seit = SDL_GetTicks(); nach_loeschen = false;
    pthread_mutex_lock(&G.m); G.stand[0] = 0; G.prozent = 0; G.unbestimmt = false; pthread_mutex_unlock(&G.m);
    ring_offen = ring_da = false;   /* Codex-Prüfung 570: ein Lauf, der ohne ui_fertig endete (z. B. Speicher nicht gesund), setzt sonst beim nächsten Auftrag den Ring auf 100 */
    basis_schritt = a == AUF_SUCHEN ? T("Nachschauen", "scan") : a == AUF_KOMPLETT ? T("vollständige Bereinigung", "full cleanup") : a == AUF_DEINST ? T("deinstallieren", "uninstall") : a == AUF_SI_WEG ? T("Sicherung löschen", "delete backup") : a == AUF_SICHERN ? T("sichern", "backup") : a == AUF_ZURUECK ? T("zurückholen", "restore") : a == AUF_VORSCHAU ? T("vergleichen", "compare") : T("Auswahl löschen", "delete selection");
    if (a == AUF_SUCHEN) suche_anzeige_null();
    pthread_t t;
    if (basis_faden(&t, arbeit, (void *)(intptr_t)a) != 0) { G.beschaeftigt = false; return; }
    pthread_detach(t);
}

