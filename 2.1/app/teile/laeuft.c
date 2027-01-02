/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.1 - Baustein Oberfläche, Teil von app/app.c: Nachschauen läuft, Löschen läuft.
 * Wird von app.c eingebunden (#include) - nicht einzeln übersetzen. Aufgeteilt 26.12.2026 ohne Änderung am Code. */
/* =================================================================== NEU 1.0.8 (Arbeitsplan 4.5): "Nachschauen läuft" nach Entwurf 2
 * wie "Löschen läuft" aufgebaut - auch für die anderen Wartezeiten ohne Löschen (Größe zählen vor der Abschlussfrage, Abbrechen).
 * Oben was läuft und seit wann, darunter der Stand des Kerns mit Balken, die letzten Zeilen des Protokolls und der Hinweis, dass
 * nichts verändert wird. ○ bricht ab, solange der Kern es erlaubt (wie bisher). */
/* NEU 1.9 (UI 19.12.2026): beim Sichern stand unten "Es wird noch nichts gelöscht – vorher kommt immer die Abschlussfrage" und
 * "Abbrechen (es wird nichts gelöscht)" - Texte in rueckwahl.h (für ELF und TV-App gleich) */
static const char *si_arbeit_titel(int si); static const char *si_arbeit_unten(int si);
static bool sl_da(void); static void schirm_sichern_lauf(void);   /* NEU 1.9: unten (nach sichern_lauf.h) */
/* NEU 1.9 (da_Chris86 20.12.2026 10:48): Laden/Vergleichen für Sichern & Wiederherstellen (nur lesen) - keine Seite "Einen Moment" mit Protokoll */
static volatile bool titel_wartet;   /* fragen.c: ein offenes Spiel wird gerade geschlossen (bis rund 50 s) */
static bool arbeit_still(void) { return G.beschaeftigt && !titel_wartet && !A.spiel_wartet && (auftrag_jetzt == AUF_VORSCHAU || auftrag_jetzt == AUF_ZURUECK || auftrag_jetzt == AUF_SI_WEG) && !sl_da(); }   /* 1.9: auch Sicherung löschen (20.12.2026) */
static int arbeit_si(void) { return auftrag_jetzt == AUF_SICHERN ? 1 : auftrag_jetzt == AUF_ZURUECK ? 2 : auftrag_jetzt == AUF_VORSCHAU ? 3 : 0; }
static const char *si_unten_oder(const char *t) { const char *u = si_arbeit_unten(arbeit_si()); return u ? u : t; }
static const char *si_abbr_oder(const char *t) { return arbeit_si() ? T("Abbrechen", "Cancel") : t; }
static void schirm_arbeit(void)
{
    hintergrund11();
    bool suchen = auftrag_jetzt == AUF_SUCHEN || nach_loeschen, ab = K->abbruch;   /* nach "Fertig": der Kern schaut neu nach */
    kopf_neu(suchen ? 1 : 3, NULL);
    bilder_neu = 0;
    pthread_mutex_lock(&G.m);
    char st[1024]; snprintf(st, sizeof st, "%s", G.stand); double p = G.prozent; bool unb = G.unbestimmt;
    pthread_mutex_unlock(&G.m);
    int bw = BREITE - 2 * RAND_X, y = 280;   /* wie "Löschen läuft" */
    const char *titel = ab ? T("Wird abgebrochen …", "Cancelling …") : nach_loeschen ? T("Schaue nach, was übrig ist …", "Checking what is left …") : suchen ? T("Schaue nach …", "Scanning …")
                      : txt_beginnt(st, T("Zähle", "Only counting")) ? T("Zähle die Größe …", "Counting the size …")
                      : si_arbeit_titel(arbeit_si()) ? si_arbeit_titel(arbeit_si()) : T("Einen Moment …", "One moment …");
    text(RAND_X, y, 1, 48, N_TEXT, titel);
    int sek = arbeit_seit ? (int)((SDL_GetTicks() - arbeit_seit) / 1000) : 0;
    text_rechts(BREITE - RAND_X, y - 44, 0, 24, N_GRAU2, T("Läuft seit", "Running for"));
    text_rechts(BREITE - RAND_X, y, 1, 40, N_TEXT, a_fmt(fa, "%d:%02d", sek / 60, sek % 60));
    if (!unb && st[0]) p = weich(0, p < 0 ? 0 : p > 100 ? 100 : p);   /* NEU 1.4: weich nachlaufen */
    int ry = y + 64, pz = (int)(p + .5); if (pz < 0) pz = 0; if (pz > 100) pz = 100;
    bool mit_pz = !unb && pz > 0 && st[0];
    text_passend(RAND_X, ry, 1, 28, 22, N_TEXT2, st[0] ? st : T("Wird vorbereitet …", "Preparing …"), bw - (mit_pz ? 120 : 0));
    if (mit_pz) text_rechts(BREITE - RAND_X, ry, 1, 28, N_GRAU, a_fmt(fa, "%d %%", pz));
    int by = ry + 14;
    rund(RAND_X, by, bw, 16, 8, 0x1B2638);
    if (!mit_pz) { int w = 320, pos = (int)(SDL_GetTicks() / 3 % (Uint32)(bw + w)) - w, a = pos < 0 ? 0 : pos, b = pos + w > bw ? bw : pos + w; if (b > a) rund(RAND_X + a, by, b - a, 16, 8, N_BLAU); }
    else { int w = (int)(bw * (p > 100 ? 100 : p) / 100); rund(RAND_X, by, w < 16 ? 16 : w, 16, 8, N_BLAU); }   /* 1.4: Breite ohne Rundung auf ganze Prozent */
    /* 1.9 (da_Chris86 20.12.2026 15:28: "die Protokolle kann ein Nutzer am Ende schon anschauen … aber halt nicht während PS5 Cleanup
     * arbeitet"): kein Kasten mit Protokollzeilen mehr - darunter gleich, was garantiert ist */
    int iy = by + 16 + 64;
    symbol(SYM_SCHLOSS, RAND_X, iy - 20, 24, N_GRAU2);
    text(RAND_X + 36, iy, 0, 24, N_GRAU, nach_loeschen ? T("Das Löschen ist fertig – jetzt wird nur noch nachgeschaut.", "Deleting is done – now it only checks what is left.") : suchen ? T("Nur lesen – es wird nichts verändert.", "Read only – nothing is changed.")
                                               : si_unten_oder(T("Es wird noch nichts gelöscht – vorher kommt immer die Abschlussfrage.", "Nothing is deleted yet – the final question always comes first.")));
    fussknopf kn[2]; int nk = 0;
    if (A.abbrechbar && !ab) kn[nk++] = (fussknopf){ KN_O, si_abbr_oder(T("Abbrechen (es wird nichts gelöscht)", "Cancel (nothing is deleted)")), false };
    fuss_neu(kn, nk);
}

/* NEU 1.0.7 (da_Chris86 03.11.2026 19:09-19:12): freiwillige Rückmeldung per QR-Code - "wir müssen den Leuten klar machen, dass wir
 * keine inhaltsbezogenen persönlichen Daten übermitteln". Die PS5 sendet dabei NICHTS, sie zeigt nur einen Link als QR-Code. Im Link
 * stehen nur Version, Fassung, Modellnummer, Firmware und Zahlen - keine Namen von Spielen oder Apps, kein Konto, keine Pfade, keine IP.
 * Das Handy öffnet die Seite und zeigt dieselben Angaben noch einmal; gespeichert wird erst, wenn der Nutzer dort auf "Senden" tippt. */
#ifndef RUECKMELDUNG_ADRESSE
#define RUECKMELDUNG_ADRESSE "https://feedback.ps5cleanup.workers.dev/r"
#endif
#define RUECKMELDUNG_VERSION VERSION_NUMMER          /* 06.11.2026: 1.0.8 - die Rückmeldeseite vergleicht damit (NEUESTE_VERSION in rueckmeldung/wrangler.toml); 1.0.9: VERSION_NUMMER */
#ifdef KERN_LOESCHEN
#define RUECKMELDUNG_FASSUNG 'r'             /* normale ELF */
#else
#define RUECKMELDUNG_FASSUNG 't'             /* Test-ELF / Simulation (löscht nie) */
#endif
typedef struct {
    char modell[17], fw[6], bau[11], jb[80];
    char fe[RM_MAX][48]; int fa[RM_MAX], fe_n;   /* NEU 1.0.10: Fehler-Kürzel mit Anzahl, häufigste zuerst (bis 1.0.9: fehler, die ersten 5) */
    char uz[400];                                /* NEU 1.0.10: nicht lesbare Ordner "bereich.grund*anzahl~..." */
    char db[48];                                 /* NEU 1.0.10: Sonys Titel-Liste als Zähler "i12.p1.v3" (kern_appdb.c) */
    char hb[300], ek[300];                       /* NEU 1.0.10: Programme der Fehler ("playden*3~hb*1"), erfolgreiche Wege ("sony.ps5*2~datei.rest*9") */
    char hg[400];                                /* NEU 1.3: nachgeladene Programme, die liefen ("nanodns,pldmgr") - nur Namen */
    char bt[2];                                  /* NEU 1.4: Bedienung - a App mit eigener Kachel, e ELF-Oberfläche (wie 1.3), w nur Browser */
    char sl[9];                                  /* NEU 1.4: Systemsprache der PS5 als Kürzel ohne Land ("fr", "zh-hant") - welche Sprachen gebraucht werden */
    int s, n, g, f, p, ps, dd, sm, u, mb, t, bereich[7];
    bool ok, ab, sb, m2, ext, usb;
} rueckmeldung;
static int rm_zahl(int v) { return v < 0 ? 0 : v > 100000 ? 100000 : v; }
static bool tv_da(void);   /* steht weiter unten (Lebenszeichen der TV-App) */
static volatile int tv_elf;   /* NEU 1.8: die verbundene Anzeige ist die Oberfläche der ELF (App-Programm aus deren Startordner) */
static const char *kennz11(void);   /* seiten_11.h */
static const char *rm_bt_text(char c) { return c == 'a' ? "App" : c == 'w' ? T("Browser", "browser") : T("ELF-Oberfläche", "ELF interface"); }   /* NEU 1.4 */
static const char *rm_baustempel(void);
static bool tv_da(void);
static const char *prot_fassung(void)   /* NEU 1.4: für Kopf von Protokoll und Rückmeldung - wie "PS5 Cleanup" auf der Rückmelde-Seite */
{
    static char b[220];
#ifdef HINTERGRUND
    char c = tv_da() ? (tv_elf ? 'e' : 'a') : 'w';   /* 1.8: auch die ELF-Oberfläche ist jetzt eine Anzeige */
#else
    char c = 'e';
#endif
    snprintf(b, sizeof b, "%s %s · %s %s · %s %s", VERSION_ANZEIGE, rm_bt_text(c), T("Bau", "build"), rm_baustempel(),
             T("Sprache der PS5", "PS5 language"), plattform_sprache_kuerzel());   /* da_Chris86 25.11.2026: für mehr Sprachen in 1.5 */
    if (eigenbau()) { size_t l = strlen(b); snprintf(b + l, sizeof b - l, " · %s", EIGENBAU_TEXT); }   /* E-3012-02 */
    return b;
}
/* Bau-Stempel JJMMTTHHMM aus __DATE__ ("Nov  3 2026") und __TIME__ ("18:46:12") - welcher Code lief */
static const char *rm_baustempel(void)
{
    static char b[11];
    if (!b[0]) {
        static const char M[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
        const char *d = __DATE__, *z = __TIME__;
        int mon = 0; for (int i = 0; i < 12; i++) if (!strncmp(d, M + 3 * i, 3)) mon = i + 1;
        int tag = (d[4] == ' ' ? 0 : d[4] - '0') * 10 + (d[5] - '0');
        snprintf(b, sizeof b, "%c%c%02d%02d%c%c%c%c", d[9], d[10], mon, tag, z[0], z[1], z[3], z[4]);
    }
    return b;
}
/* nur erlaubte Zeichen übernehmen (Kürzel und Codes) - alles andere fällt weg */
static void rm_kopie(char *d, size_t n, const char *q, const char *erlaubt)
{
    size_t j = 0;
    for (; q && *q && j + 1 < n; q++) if ((*q >= 'a' && *q <= 'z') || (*q >= '0' && *q <= '9') || strchr(erlaubt, *q)) d[j++] = *q;
    d[j] = 0;
}
/* NEU 1.3 (21.11.2026): die laufenden nachgeladenen Programme - einmal beim Öffnen der Rückmeldung gelesen (nicht bei jedem Bild) */
static char rm_hg_puf[400];
static void rm_hg_lesen(void)
{
    char t[400] = ""; if (plattform_hintergrund(t, sizeof t) < 0) t[0] = 0;
    pthread_mutex_lock(&rm_m); snprintf(rm_hg_puf, sizeof rm_hg_puf, "%s", t); pthread_mutex_unlock(&rm_m);
}
static rueckmeldung rueckmeldung_daten(void)
{
    rueckmeldung r; memset(&r, 0, sizeof r);
    /* Modellnummer: nur A-Z, 0-9 und "-" bis zum ersten anderen Zeichen ("CFI-7021 B01Y" -> "CFI-7021") */
    size_t j = 0;
    for (const char *q = KI.modell; *q && j < sizeof r.modell - 1; q++) {
        char c = *q; if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-') r.modell[j++] = c; else break;
    }
    /* NEU 1.5 (#316, #318, #351): keine gültige Konsolennummer (z. B. CFI-ZDD1) - dann "ZDD1-" und der Produktcode (für alle Konsolen
     * eines Typs gleich, keine Kennung dieser Konsole), damit sich in der Übersicht klären lässt, welche Konsole es ist. Passt zu RE_MODELL. */
    if (KI.produkt[0] && !strncmp(r.modell, "CFI-", 4) && !(r.modell[4] >= '0' && r.modell[4] <= '9')) {
        char kurz[8]; snprintf(kurz, sizeof kurz, "%.4s", r.modell + 4);
        snprintf(r.modell, sizeof r.modell, "%s-%s", kurz, KI.produkt);
    }
    /* Firmware nur in der Form 12.00 bzw. 9.60, sonst "unbekannt" */
    const char *w = KI.firmware; int d = 0; while (d < 3 && w[d] >= '0' && w[d] <= '9') d++;
    if (d >= 1 && d <= 2 && w[d] == '.' && w[d + 1] >= '0' && w[d + 1] <= '9' && w[d + 2] >= '0' && w[d + 2] <= '9') { memcpy(r.fw, w, (size_t)d + 3); r.fw[d + 3] = 0; }
    snprintf(r.bau, sizeof r.bau, "%s", rm_baustempel());
    r.dd = KI.ddd_bekannt ? (KI.ddd < -1 ? -1 : KI.ddd > 99 ? 99 : KI.ddd) : -1;
    pthread_mutex_lock(&rm_m);
    __typeof__(rm_stand) st = rm_stand;
    char hg[400]; memcpy(hg, rm_hg_puf, sizeof hg); hg[sizeof hg - 1] = 0;
    pthread_mutex_unlock(&rm_m);
    rm_kopie(r.hg, sizeof r.hg, hg, ",._-");   /* NEU 1.3: nur Namen (Kleinbuchstaben, Ziffern, . _ -) */
#ifdef HINTERGRUND   /* NEU 1.4: Hintergrund - mit TV-App (App mit eigener Kachel) oder nur über den Browser */
    r.bt[0] = tv_da() ? (tv_elf ? 'e' : 'a') : 'w';
#else
    r.bt[0] = 'e';
#endif
    r.bt[1] = 0;
    rm_kopie(r.sl, sizeof r.sl, plattform_sprache_kuerzel(), "-");   /* NEU 1.4: nur Kleinbuchstaben und "-" */
#ifdef VORSCHAU
    /* nur PC-Vorschau: Fehler vorgeben, um den größten QR-Code zu prüfen (VORSCHAU_RM_FEHLER="a.b.c.d~...") */
    if (st.da && getenv("VORSCHAU_RM_FEHLER") && *getenv("VORSCHAU_RM_FEHLER")) {
        const char *q = getenv("VORSCHAU_RM_FEHLER"); st.fehler_n = 0; st.fehler = 0;
        while (*q && st.fehler_n < RM_MAX) { const char *e = strchr(q, '~'); size_t l = e ? (size_t)(e - q) : strlen(q); if (l > 47) l = 47;
            memcpy(st.fehlerliste[st.fehler_n], q, l); st.fehlerliste[st.fehler_n][l] = 0;
            char *stern = strchr(st.fehlerliste[st.fehler_n], '*'); st.fehler_anz[st.fehler_n] = stern ? atoi(stern + 1) : 1; if (stern) *stern = 0;
            st.fehler += st.fehler_anz[st.fehler_n]; st.fehler_n++; if (!e) break; q = e + 1; }
        if (getenv("VORSCHAU_RM_UZ")) snprintf(st.uz, sizeof st.uz, "%s", getenv("VORSCHAU_RM_UZ"));
        if (getenv("VORSCHAU_RM_DB")) snprintf(st.db, sizeof st.db, "%s", getenv("VORSCHAU_RM_DB"));
        if (getenv("VORSCHAU_RM_HB")) snprintf(st.prog, sizeof st.prog, "%s", getenv("VORSCHAU_RM_HB"));
        if (getenv("VORSCHAU_RM_EK")) snprintf(st.okl, sizeof st.okl, "%s", getenv("VORSCHAU_RM_EK"));
    }
#endif
    r.s = st.da ? 2 : st.gesucht ? 1 : 0;
    if (r.s >= 1) {
        r.n = rm_zahl(st.gefunden);
        rm_kopie(r.jb, sizeof r.jb, st.jb, ",");
        for (int b = 0; b < 7; b++) r.bereich[b] = rm_zahl(st.bereich[b]);
        r.u = rm_zahl(st.unlesbar); r.t = rm_zahl(st.dauer_s);
        rm_kopie(r.uz, sizeof r.uz, st.uz, ".*~-ABCDEFGHIJKLMNOPQRSTUVWXYZ");   /* NEU 1.0.10: nur Kürzel und Zahlen */
        rm_kopie(r.db, sizeof r.db, st.db, ".");                                 /* NEU 1.0.10: Datenbank-Übersicht, nur Kürzel und Zahlen */
        r.m2 = st.m2; r.ext = st.ext; r.usb = st.usb;
    }
    r.sm = st.sm_da ? 1 : 0;
    r.sb = zugriff_speicher_gebremst != 0;
    r.mb = rm_zahl((int)(basis_speicher_spitze() / 1048576));
    if (r.s == 2) {
        r.g = rm_zahl(st.gewaehlt); r.f = rm_zahl(st.fehler); r.p = rm_zahl(st.teilweise); r.ps = rm_zahl(st.geschuetzt); r.ab = st.ab;
        rm_kopie(r.hb, sizeof r.hb, st.prog, ".*~");   /* NEU 1.0.10: nur feste Kürzel und Zahlen */
        rm_kopie(r.ek, sizeof r.ek, st.okl, ".*~");
        if (st.sm_angehalten) r.sm = 2; else if (st.sm_unklar) r.sm = 3;
        for (int i = 0; i < st.fehler_n && r.fe_n < RM_MAX; i++) {
            char e[48]; rm_kopie(e, sizeof e, st.fehlerliste[i], ".-ABCDEFGHIJKLMNOPQRSTUVWXYZ");   /* EACCES & Co. in Großbuchstaben */
            if (!e[0]) continue;
            snprintf(r.fe[r.fe_n], sizeof r.fe[0], "%s", e); r.fa[r.fe_n] = st.fehler_anz[i] > 0 ? st.fehler_anz[i] : 1; r.fe_n++;
        }
        /* NEU 1.0.10: häufigste zuerst (passt der QR-Code nicht, fallen die seltensten weg) */
        for (int i = 0; i < r.fe_n; i++) for (int j = i + 1; j < r.fe_n; j++) if (r.fa[j] > r.fa[i]) {
            char x[48]; memcpy(x, r.fe[i], 48); memcpy(r.fe[i], r.fe[j], 48); memcpy(r.fe[j], x, 48); int y = r.fa[i]; r.fa[i] = r.fa[j]; r.fa[j] = y; }
    }
    r.ok = r.s == 2 ? (r.f == 0 && r.p == 0 && !r.ab && st.unveraendert == 0) : r.s == 1;   /* Codex-Prüfung 69: "unverändert" ist kein Erfolg */
    return r;
}
/* Nachtprüfung 16.11.2026 (Codex-Prüfung 341, P2): wie viele der gewählten Einträge wirklich gelöscht sind - Fehler, teilweise entfernte,
 * vom PS4-Schutz zurückgehaltene und unveränderte zählen nicht; wurde angehalten oder abgebrochen, zählen nur die Zeilen, die als
 * gelöscht abgeschlossen sind (nicht bearbeitete kommen in keiner Zahl des Kerns vor) */
static int rm_geloescht(const rueckmeldung *r)
{
    pthread_mutex_lock(&rm_m); int un = rm_stand.unveraendert; bool ab = rm_stand.ab; pthread_mutex_unlock(&rm_m);
    int d = r->g - r->f - r->p - r->ps - un;
    if (ab) {
        int z = 0; pthread_mutex_lock(&erg_m); for (int i = 0; i < erg_n; i++) if (erg[i].zustand == 1) z++; pthread_mutex_unlock(&erg_m);
        if (z < d) d = z;
    }
    return d < 0 ? 0 : d;
}
static const char *rm_satz_selbst(const rueckmeldung *r)
{
    int d = rm_geloescht(r);
    /* 1.3 (da_Chris86 21.11.2026: 47 angehakt, hier stand "48 selbst ausgewählt" - der 48. gehörte zu einem gewählten Spiel) */
    if (d >= r->g) return a_fmt(fa, T("Du hast selbst ausgewählt – %d Einträge sind gelöscht.", "You chose yourself – %d entries are deleted."), r->g);
    return a_fmt(fa, T("Du hast selbst ausgewählt – %d von %d Einträgen sind gelöscht.", "You chose yourself – %d of %d entries are deleted."), d, r->g);
}
/* NEU 1.0.10: max_e / max_uz begrenzen die Fehler-Kürzel und Bereiche der nicht lesbaren Ordner (für den QR-Code; -1 = alle); extra = auch
 * Programme der Fehler (hb) und erfolgreiche Wege (ek) */
/* Codex-Prüfung 524 (Befund 5): mit_hg - die Namen der Hintergrundprogramme nie im QR-Code (dort steht "Keine Namen von Spielen oder Apps") */
static const char *rueckmeldung_link_x(arena *a, const rueckmeldung *r, int max_e, int max_uz, bool extra, bool mit_hg)
{
    char e[RM_MAX * 56] = "";
    for (int i = 0; i < r->fe_n && (max_e < 0 || i < max_e); i++) { size_t l = strlen(e); snprintf(e + l, sizeof e - l, "%s%s*%d", l ? "~" : "", r->fe[i], r->fa[i]); }
    char uz[400] = "";
    for (const char *q = r->uz; *q && (max_uz != 0); ) {   /* Gruppen sind durch "~" getrennt, häufigste zuerst */
        const char *w = strchr(q, '~'); size_t l = w ? (size_t)(w - q) : strlen(q), ul = strlen(uz);
        if (ul + l + 2 >= sizeof uz) break;
        if (ul) uz[ul++] = '~';
        memcpy(uz + ul, q, l); uz[ul + l] = 0;
        if (max_uz > 0) max_uz--;
        if (!w) break;
        q = w + 1;
    }
    return a_fmt(a, "%s?v=%s&b=%c&bd=%s&s=%d&m=%s&fw=%s&l=%s&dd=%d&jb=%s&sp=%d%d%d&sm=%d&a=%d.%d.%d.%d.%d.%d.%d&n=%d&g=%d&f=%d&p=%d&ps=%d&u=%d&sb=%d&mb=%d&t=%d&ab=%d&ok=%d%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s",
                 RUECKMELDUNG_ADRESSE, RUECKMELDUNG_VERSION, RUECKMELDUNG_FASSUNG, r->bau, r->s, r->modell, r->fw, SP_EN ? "en" : "de", r->dd, r->jb,
                 r->m2, r->ext, r->usb, r->sm, r->bereich[0], r->bereich[1], r->bereich[2], r->bereich[3], r->bereich[4], r->bereich[5], r->bereich[6],
                 r->n, r->g, r->f, r->p, r->ps, r->u, r->sb, r->mb, r->t, r->ab, r->ok ? 1 : 0, r->db[0] ? "&db=" : "", r->db, e[0] ? "&e=" : "", e, uz[0] ? "&uz=" : "", uz,
                 extra && r->hb[0] ? "&hb=" : "", extra ? r->hb : "", extra && r->ek[0] ? "&ek=" : "", extra ? r->ek : "",
                 mit_hg && r->hg[0] ? "&hg=" : "", mit_hg ? r->hg : "",   /* NEU 1.3: hg - Programme im Hintergrund */
                 r->bt[0] ? "&bt=" : "", r->bt,   /* NEU 1.4: Bedienung */
                 r->sl[0] ? "&sl=" : "", r->sl);   /* NEU 1.4: Systemsprache der PS5 */
}
static const char *rueckmeldung_link_n(arena *a, const rueckmeldung *r, int max_e, int max_uz) { return rueckmeldung_link_x(a, r, max_e, max_uz, true, false); }   /* Links im Browser stehen neben "Keine Namen" - ohne hg */
static const char *rueckmeldung_link(arena *a, const rueckmeldung *r) { return eigenbau() ? "" : rueckmeldung_link_n(a, r, -1, -1); }
/* die wichtigsten Angaben in Klartext (steht neben dem QR-Code; alles Weitere zeigt das Handy vor dem Senden) */
static const char *rueckmeldung_werte(arena *a, const rueckmeldung *r)
{
    const char *t = VERB(a, RUECKMELDUNG_VERSION, RUECKMELDUNG_FASSUNG == 't' ? T(" Test", " test") : "", " · ",
                         r->modell[0] ? r->modell : T("Modell unbekannt", "model unknown"), " · FW ", r->fw[0] ? r->fw : T("unbekannt", "unknown"));
    if (r->s >= 1) t = VERB(a, t, " · ", a_fmt(a, "%d", r->n), T(" gefunden", " found"));
    if (r->s == 2) t = VERB(a, t, " · ", a_fmt(a, "%d", r->g), T(" gewählt · ", " selected · "), a_fmt(a, "%d", r->f), T(" Fehler", " errors"),
                            r->p ? VERB(a, " · ", a_fmt(a, "%d", r->p), T(" nur teilweise", " only partly")) : "");
    return t;
}
static uint8_t qr_bild[qrcodegen_BUFFER_LEN_FOR_VERSION(20)], qr_puffer[qrcodegen_BUFFER_LEN_FOR_VERSION(20)];
/* QR-Code in qr_bild; liefert die Kantenlänge in Modulen (0 = ging nicht) */
static int qr_kodieren(const char *t)
{
    if (!qrcodegen_encodeText(t, qr_puffer, qr_bild, qrcodegen_Ecc_LOW, 1, 20, qrcodegen_Mask_AUTO, true)) return 0;   /* boostEcl: so viel Korrektur, wie in dieselbe Größe passt */
    return qrcodegen_getSize(qr_bild);
}
/* NEU 1.0.10: Rückmeldung als QR-Code - passt nicht alles hinein, zuerst weniger Bereiche, dann weniger Fehler-Kürzel (häufigste bleiben).
 * Die Browser-Bedienung schickt immer alles (rueckmeldung_link). */
static int rueckmeldung_qr(const rueckmeldung *r)
{
    if (eigenbau()) return 0;   /* E-3012-02: die Rückmeldeseite gehört zu den Fassungen von da_Chris86 */
    /* NEU 1.0.10: zuerst fallen Bereiche und seltene Fehler weg, dann Programme und erfolgreiche Wege (hb, ek) */
    static const int STUFEN[][3] = { { -1, -1, 1 }, { -1, 6, 1 }, { 10, 4, 1 }, { 6, 3, 1 }, { 6, 3, 0 }, { 4, 2, 0 }, { 3, 0, 0 }, { 0, 0, 0 } };
    for (size_t i = 0; i < sizeof STUFEN / sizeof STUFEN[0]; i++) {
        int n = qr_kodieren(rueckmeldung_link_x(fa, r, STUFEN[i][0], STUFEN[i][1], STUFEN[i][2] != 0, false));
        if (n > 0) return n;
    }
    return 0;
}
static void qr_malen(int x, int y, int n, int m)   /* weißer Rand von 4 Modulen, schwarze Module - zeilenweise zusammengefasst */
{
    rechteck(x, y, (n + 8) * m, (n + 8) * m, 0xFFFFFF);
    for (int j = 0; j < n; j++)
        for (int i = 0; i < n; ) {
            if (!qrcodegen_getModule(qr_bild, i, j)) { i++; continue; }
            int b = i; while (i < n && qrcodegen_getModule(qr_bild, i, j)) i++;
            rechteck(x + (4 + b) * m, y + (4 + j) * m, (i - b) * m, m, 0x000000);
        }
}
/* Kasten "Rückmeldung (freiwillig)": QR-Code und darunter in Klartext, was drinsteht. Liefert die Höhe; 0 = passt nicht in max_h
 * (dann wird nichts gezeichnet). */
static int rueckmeldung_kasten(int x, int y, int w, int max_h)
{
    rueckmeldung r = rueckmeldung_daten();
    int n = rueckmeldung_qr(&r);
    if (n <= 0) return 0;
    const char *info = VERB(fa, T("Mit dem Handy scannen und sagen, ob es geklappt hat.\nIm Code: ", "Scan with your phone and tell us whether it worked.\nIn the code: "),
                            rueckmeldung_werte(fa, &r), T(" – dazu Jailbreak-Einstieg, Speicher, ShadowMount, Zahlen je Bereich", " – plus jailbreak entry, storage, ShadowMount, numbers per area"),
                            r.fe_n ? T(" und Fehlercodes", " and error codes") : "", T(". Das Handy zeigt alles vor dem Senden.", ". Your phone shows everything before sending."));
    const char *schutz = T("Keine Namen von Spielen oder Apps, kein Konto, keine Dateien. Gesendet wird erst mit „Senden“ am Handy.",
                           "No game or app names, no account, no files. Nothing is sent until you tap \"Send\" on your phone.");
    /* Adresse zum Eintippen (wie bei ps5-captures): ohne Gerätedaten, nur 👍/👎 und Text */
    const char *adr = RUECKMELDUNG_ADRESSE; if (!strncmp(adr, "https://", 8)) adr += 8;
    const char *eintippen = VERB(fa, T("Ohne Scannen: ", "Without scanning: "), adr);   /* mit /r - nur diese Seite gibt es (Codex-Prüfung 69) */
    zeilen zi = umbrechen(0, 18, info, w - 40), zs = umbrechen(0, 18, schutz, w - 40), za = umbrechen(0, 17, eintippen, w - 40);
    int kopf = 54, texth = (zi.n + zs.n + za.n) * 24 + 36, platz = max_h - kopf - texth - 16;
    if (platz > w - 60) platz = w - 60;
    int m = platz / (n + 8);
    if (m < 3) return 0;                     /* zu klein zum Scannen - dann lieber gar nicht */
    int s = m * (n + 8), h = kopf + s + texth + 16;
    karte(x, y, w, h, F_RAND, F_KARTE2);
    text(x + 20, y + 36, 1, 22, F_TEXT, T("Rückmeldung (freiwillig)", "Feedback (optional)"));
    qr_malen(x + (w - s) / 2, y + kopf, n, m);
    int ty = y + kopf + s + 34;
    for (int i = 0; i < zi.n; i++, ty += 24) text(x + 20, ty, 0, 18, F_TEXT, zi.z[i]);
    ty += 6;
    for (int i = 0; i < zs.n; i++, ty += 24) text(x + 20, ty, 0, 18, F_GRAU, zs.z[i]);
    ty += 6;
    for (int i = 0; i < za.n; i++, ty += 24) text(x + 20, ty, 0, 17, F_GRAU, za.z[i]);
    return h;
}

/* =================================================================== NEU 1.0.8 (Arbeitsplan 4.5): "Löschen läuft" und "Fertig" nach Entwurf 2
 * Löschen läuft: oben "Wird gelöscht …" und "Bisher freigeräumt", darunter "Eintrag N von M" mit Balken, die letzten erledigten Einträge,
 * der laufende und "noch N Einträge"; ○ halten = nach diesem Eintrag anhalten (Arbeitsplan 3.4). Die Angaben kommen aus dem Kern (A.lf_*,
 * bei jedem Eintrag gesetzt). Ob ein Eintrag mit Fehler endete, zeigen die Zähler des Kerns - nur Anzeige, maßgeblich bleibt das Protokoll.
 * Fertig: "X frei geräumt", die Meldung des Kerns, Karten "Übrig geblieben", "Protokoll" und "Rückmeldung" (QR), Knöpfe Beenden / Neu starten. */
/* Codex-Prüfung 91: in einen festen Puffer kopieren - nie mitten in einem UTF-8-Zeichen abschneiden; gekürzt endet es mit "…" */
static void utf8_kopie(char *ziel, size_t n, const char *q)
{
    size_t l = strlen(q);
    if (l < n) { memcpy(ziel, q, l + 1); return; }
    size_t m = n - 4;                                                /* Platz für "…" (3 Byte) und das Ende */
    while (m > 0 && ((unsigned char)q[m] & 0xC0) == 0x80) m--;      /* q[m] ist das erste nicht kopierte Byte: kein Folgebyte */
    memcpy(ziel, q, m); memcpy(ziel + m, "…", 4);
}
typedef struct { const eintrag *f; char name[200], teil[200]; long long b; bool hat_b; int zustand; bool haupt; Uint32 seit; int d; Uint32 fertig; } lz_zeile;   /* fertig: NEU 2.0 (Effekt 3) - wann der Eintrag fertig wurde */   /* seit, d: NEU 1.6 (Start des Eintrags, Dateien) */   /* haupt: NEU 1.1 - Kachel/Spiel, mit Bild */   /* zustand: 0 läuft, 1 erledigt, 2 Fehler, 3 unverändert */
#define LZ_MAX 4   /* höchstens drei erledigte und der laufende */
static lz_zeile lz[LZ_MAX]; static int lz_n = 0, lz_nr = 0, lz_fehler = 0, lz_unv = 0;
/* NEU 1.1 (Entwurf "5 – Fertig"): das Ergebnis je Eintrag (gleiche Zuordnung wie oben, nur ohne Grenze von vier Zeilen) */

static bool loeschseite = false, anhalten_gewuenscht = false;
/* Codex-Prüfung 76/77: alle Angaben des Kerns aus derselben Meldung (lf_seq ungerade = schreibt gerade; dann gilt der letzte Stand) -
 * die Seite liest nur diesen Stand. Fehler und Unverändertes je Meldung (lf_fehler, lf_unv) - so gehören sie zum richtigen Eintrag. */
typedef struct { int nr, n, fehler, unv; const eintrag *f; long long frei, gesamt; } lf_stand;
static lf_stand lf_jetzt;
static void lf_lesen(void)
{
    unsigned q = __atomic_load_n(&A.lf_seq, __ATOMIC_ACQUIRE);
    if (q & 1u) return;
    lf_stand s;
    s.nr = __atomic_load_n(&A.lf_nr, __ATOMIC_RELAXED); s.n = __atomic_load_n(&A.lf_n, __ATOMIC_RELAXED);
    s.fehler = __atomic_load_n(&A.lf_fehler, __ATOMIC_RELAXED); s.unv = __atomic_load_n(&A.lf_unv, __ATOMIC_RELAXED);
    s.f = __atomic_load_n(&A.lf_f, __ATOMIC_RELAXED);
    s.frei = __atomic_load_n(&A.lf_frei, __ATOMIC_RELAXED); s.gesamt = __atomic_load_n(&A.lf_gesamt, __ATOMIC_RELAXED);
    __atomic_thread_fence(__ATOMIC_ACQUIRE);
    if (__atomic_load_n(&A.lf_seq, __ATOMIC_RELAXED) != q) return;
    lf_jetzt = s;
}
static void loeschseite_beginnen(void) { lz_n = 0; lz_nr = 0; lz_fehler = 0; lz_unv = 0; memset(&lf_jetzt, 0, sizeof lf_jetzt); anhalten_gewuenscht = false; loeschseite = true;
    pthread_mutex_lock(&erg_m); if (erg_nr == 0) erg_n = 0; pthread_mutex_unlock(&erg_m); }   /* Codex-Prüfung 339: keine Zeilen eines früheren Laufs; Codex-Prüfung 340: hat der Arbeitsfaden den laufenden schon erfasst (erg_nr > 0), bleibt er */
static void lz_nachfuehren(void)
{
    lf_lesen();
    int nr = lf_jetzt.nr, fe = lf_jetzt.fehler, un = lf_jetzt.unv;
    const eintrag *f = lf_jetzt.f;
    if (nr != lz_nr && nr > 0 && f) {
        if (lz_n > 0 && lz[lz_n - 1].zustand == 0) {   /* der vorige ist fertig - genau zuordnen lässt es sich nur, wenn keiner dazwischen lag */
            lz[lz_n - 1].zustand = nr == lz_nr + 1 && fe > lz_fehler ? 2 : nr == lz_nr + 1 && un > lz_unv ? 3 : 1;
            lz[lz_n - 1].fertig = SDL_GetTicks() | 1u;   /* NEU 2.0 (Effekt 3) */
        }
        lz_fehler = fe; lz_unv = un;
        if (lz_n == LZ_MAX) { memmove(lz, lz + 1, sizeof lz[0] * (LZ_MAX - 1)); lz_n--; }
        lz_zeile *z = &lz[lz_n++];
        z->f = f; name_und_teil(fa, f, z->name, sizeof z->name, z->teil, sizeof z->teil); z->hat_b = f->HatGroesse; z->b = f->Bytes; z->zustand = 0;
        z->seit = SDL_GetTicks(); if (!z->seit) z->seit = 1; z->d = f->HatGroesse ? f->Dateien : 0; z->fertig = 0;   /* NEU 1.6; fertig 2.0 */
        z->haupt = f->Kachel || ist_teil(f, "Spiel");   /* NEU 1.1 (da_Chris86 16.11.2026: "beim Hauptprogramm die Kachel anzeigen" - wie bis 1.0.10) */
        /* 1.3 (PS5-Test da_Chris86 20.11.2026 21:56: bei "Alles bereinigen" standen Spieldateien ohne Kachel ohne Bild): jeder Eintrag mit Bild
         * zeigt es - wie die Ergebnisseite; ohne Bild bleibt der Kreis */
        if (!z->haupt) { const char *bk = bild_kennung(f); z->haupt = bk && bk[0] && !bild_fehlt(bk); }
        lz_nr = nr;
    }
    if (!A.anhaltbar && lz_n > 0 && lz[lz_n - 1].zustand == 0 && lf_jetzt.n > 0 && nr >= lf_jetzt.n)   /* der letzte ist durch - der Kern zählt nicht mehr */
    {
        lz[lz_n - 1].zustand = K->FEHLER_ZAHL > lz_fehler ? 2 : K->UNVERAENDERT.n > lz_unv ? 3 : 1;
        lz[lz_n - 1].fertig = SDL_GetTicks() | 1u;   /* NEU 2.0 (Effekt 3) */
    }
}
static const char *protokoll_wo(void)   /* "auf dem USB-Laufwerk" usw. (aus A.protokoll_datei); "" = nur in der Ansicht */
{
    if (__atomic_load_n(&prot_schreibfehler, __ATOMIC_ACQUIRE)) return "";   /* Prüfung 627: die Datei ist nicht vollständig */
    const char *p = A.protokoll_datei ? A.protokoll_datei : "";
    if (txt_beginnt(p, T("auf dem USB-Laufwerk", "on the USB drive"))) return T("auf dem USB-Laufwerk", "on the USB drive");
    if (txt_beginnt(p, T("auf der M.2", "on the M.2"))) return T("auf der M.2", "on the M.2");
    if (txt_beginnt(p, T("auf der PS5", "on the PS5"))) return T("auf der PS5", "on the PS5");
    return "";
}
static const char *kuerzen_still(int f, int gr, const char *t, int breite)   /* wie kuerzen, aber gewollt (ohne "ZU LANG") */
{
    t = mz_fa(t);   /* Prüfung 722 P3-2 */
    if (textbreite(f, gr, t) <= breite) return t;
#ifdef VORSCHAU
    if (vt_texte) fprintf(vt_texte, "~%s\n", t);   /* Vergleich Browser/Fernseher: gekürzt - der Browser darf den ganzen Text zeigen */
#endif
    zu_lang_still(gr, breite, t);
    int el = textbreite(f, gr, "…");
    const char *q = t; int b = 0;
    while (*q) { const char *v = q; Glyph *g = glyph(f, gr, cp_naechstes(&q)); b += g ? g->vorschub : 0; if (b + el > breite) { q = v; break; } }
    return VERB(fa, a_kopie_n(fa, t, (size_t)(q - t)), "…");
}
/* NEU 1.6 (PS5-Test da_Chris86 07.12.2026 16:10/16:13: RetroArch stand 104 s auf "läuft …" - "hier hängt die Konsole"; "bei längerem
 * Warten wird immer noch nicht angezeigt, wie lange es dauert. Und der Text wird abgeschnitten"): der laufende Eintrag zeigt ab 10 s, seit
 * wann er läuft, dazu die Zahl seiner Dateien; ab 30 s ein Satz, warum es dauert. Gemessen wird nur die Zeit - ob die PS5 vorankommt, weiß die
 * Oberfläche nicht (gelöscht wird im Hintergrund), darum kein "arbeitet noch". Für App (schirm_loeschen), TV-App (anzeige.h) und Browser. */
static long lz_sek(int i) { return i >= 0 && i < lz_n && lz[i].zustand == 0 && lz[i].seit ? (long)((SDL_GetTicks() - lz[i].seit) / 1000) : -1; }
static const char *lauf_dauer(long s) { return s >= 3600 ? a_fmt(fa, "%ld:%02ld:%02ld", s / 3600, s / 60 % 60, s % 60) : a_fmt(fa, "%ld:%02ld", s / 60, s % 60); }
static const char *lz_status(long s) { return s >= 10 ? a_fmt(fa, T("läuft · %s", "running · %s"), lauf_dauer(s)) : T("läuft …", "running …"); }
static const char *dateien_text(int d) { return d == 1 ? T("1 Datei", "1 file") : a_fmt(fa, T("%s Dateien", "%s files"), kern_zahl_n0(fa, d)); }
static const char *lz_unter(const char *g, int d) { return d > 0 ? (g && g[0] ? VERB(fa, g, " · ", dateien_text(d)) : dateien_text(d)) : g ? g : ""; }
static const char *lz_hinweis(bool sim, long s)
{
    if (s < 10) return sim ? T("wird geprüft …", "being checked …") : T("wird gelöscht …", "being deleted …");
    return a_fmt(fa, sim ? T("wird geprüft … seit %s", "being checked … for %s") : T("wird gelöscht … seit %s", "being deleted … for %s"), lauf_dauer(s));
}
static const char *lz_hinweis2(long s, int d)
{
    if (s < 30) return NULL;
    return d >= 1000 ? a_fmt(fa, T("Viele Dateien (%s) – das kann eine Weile dauern.", "Many files (%s) – this can take a while."), kern_zahl_n0(fa, d))
                     : T("Große Einträge können eine Weile dauern.", "Large entries can take a while.");
}
/* Name des laufenden Eintrags in der Mitte: bis zu zwei Zeilen statt abgeschnitten (gibt die Zahl der Zeilen zurück) */
static int name_zwei_zeilen(int cx, int y, const char *t, int breite)
{
    int g = 34; zeilen z = umbrechen(3, g, t, breite);
    while (z.n > 2 && g > 22) z = umbrechen(3, --g, t, breite);   /* F-074: erst kleiner, bevor in der zweiten Zeile etwas fehlt */
    if (z.n <= 1) { text_mitte_passend(cx, y, 3, g, g < 26 ? g : 26, S_TEXT_W, t, breite); return 1; }
    const char *r = z.z[1]; for (int j = 2; j < z.n; j++) r = VERB(fa, r, " ", z.z[j]);
    text_mitte_passend(cx, y, 3, g, g < 26 ? g : 26, S_TEXT_W, z.z[0], breite);
    text_mitte_passend(cx, y + 40, 3, g, g < 26 ? g : 26, S_TEXT_W, r, breite);
    return 2;
}
/* Laufschrift ohne "ZU LANG"-Meldung (gewollt: der laufende Eintrag läuft durch statt abgeschnitten) */
/* zweite Zeile im Ablauf: was es ist, Größe, beim laufenden die Zahl der Dateien. App und TV-App gleich */
static const char *lz_zeile2(const char *teil, const char *u) { return !teil[0] ? u : u[0] ? VERB(fa, teil, " · ", u) : teil; }
/* F-074: passt ein Name auch klein nicht in seine Zeile, wandert sein letzter Zusatz nach unten - "Einstellungen: CUSA00003 (DRIVECLUB, nicht mehr auf der
 * Konsole)" wird "Einstellungen: CUSA00003" / "DRIVECLUB, nicht mehr auf der Konsole · 1 KB". Browser: nameKurz in fern_seite.html rechnet genauso */
static const char *lz_name_kurz(const char *nm, const char **u, int tb)
{
    for (int v = 0; v < 2 && textbreite(1, 22, nm) > tb; v++) {
        size_t n = strlen(nm), tl = 2; const char *tr = NULL, *rest;
        if (n > 2 && nm[n - 1] == ')') { int kl = 0; for (size_t i = n - 1; i > 0; i--) { if (nm[i] == ')') kl++; else if (nm[i] == '(' && --kl == 0) { if (nm[i - 1] == ' ') tr = nm + i - 1; break; } } }   /* die Klammer, die am Ende schließt */
        if (tr) rest = a_kopie_n(fa, tr + 2, n - 1 - (size_t)(tr + 2 - nm));
        else { tl = 3; for (const char *q = nm; (q = strstr(q, " - ")) != NULL; q += 3) tr = q; rest = tr ? tr + tl : NULL; }
        int nz = 0; for (const char *q = nm; tr && q < tr; q++) if (((unsigned char)*q & 0xC0) != 0x80) nz++;   /* Zeichen, nicht Bytes - wie im Browser (Prüfung 790 P3-3) */
        if (!tr || nz < 8 || !rest[0]) break;
        *u = lz_zeile2(rest, *u); nm = a_kopie_n(fa, nm, (size_t)(tr - nm));
    }
    return nm;
}
/* laufender Eintrag links in der Mitte: Name (bis zwei Zeilen), darunter was es ist; gibt zurück, wie weit der Rest nach unten rückt */
static int lz_mitte(int cx, int y, const char *name, const char *teil, int breite)
{
    int dy = (name_zwei_zeilen(cx, y, name, breite) - 1) * 40;
    if (!teil[0]) return dy;
    int gr = 26; while (gr > 20 && textbreite(0, gr, teil) > breite) gr -= 2;
    text_mitte(cx, y + 36 + dy, 0, gr, S_TEXT2, kuerzen(0, gr, teil, breite));
    return dy + 34;
}
static void laufschrift_still(int x, int y, int f, int gr, uint32_t farbe, const char *t, int breite, const void *wer)
{
    int tw = textbreite(f, gr, t);
    if (tw <= breite) { text(x, y, f, gr, farbe, t); return; }
    if (wer != lauf_wer) { lauf_wer = wer; lauf_seit = SDL_GetTicks(); }
    int off = lauf_versatz(lauf_seit, tw - breite + 20, 90, 1500);
    clip_x0 = x; clip_x1 = x + breite;
    text(x - off, y, f, gr, farbe, t);
    clip_x0 = 0; clip_x1 = 1 << 30;
    lauf_aktiv = true;
}
/* NEU 1.1 (Entwurf, "Wusstest du?"): wechselnde Hinweise beim Warten - nur aus Angaben, die PS5 Cleanup wirklich hat */
static void wusstest_wahl(int art, const char **w, const char **s)   /* NEU 1.1: auch für die Browserseite (fern_tv.h) */
{
    const char *wert[6], *satz[6]; int n = 0;
    struct timespec ts; if (clock_gettime(CLOCK_MONOTONIC, &ts) == 0 && ts.tv_sec > 120) {
        long m = (long)(ts.tv_sec / 60);
        wert[n] = m >= 60 ? a_fmt(fa, T("%ld Std.", "%ld h"), m / 60) : a_fmt(fa, T("%ld Min.", "%ld min"), m);
        satz[n++] = T("läuft deine PS5 schon seit dem letzten Einschalten.", "your PS5 has been running since it was last switched on.");
    }
    if (art == 1 && lf_jetzt.frei > 0) { wert[n] = groesse_von(fa, lf_jetzt.frei, false); satz[n++] = K->simulation ? T("würden bei diesem Durchgang schon frei.", "would already be freed in this run.") : T("hat PS5 Cleanup bei diesem Durchgang schon freigeräumt.", "PS5 Cleanup has already freed in this run."); }
    if (GESUCHT && __atomic_load_n(&K->FUNDE_GUELTIG, __ATOMIC_ACQUIRE)) {   /* F-057: die Liste ist fertig, bevor sie gilt */
        const eintrag *gross = NULL; int spiele = 0; long long sum = 0;
        /* NEU 1.6 (PS5-Test da_Chris86 07.12.2026: "321,6 MB belegt Launcher5, dein größtes Spiel" - GTA VI mit 206 GB war da): HatGroesse
         * haben nur die gewählten Einträge (beim Löschen gezählt) - jetzt die gezählte Größe jedes Spiels; fehlt eine, kein "größtes Spiel".
         * Beim Löschen zählen die gewählten nicht mehr (sie gehen gerade). */
        long long gb = 0; bool alle = true;
        for (int i = 0; i < K->Funde.n; i++) {
            const eintrag *f = K->Funde.e[i];
            if (f->Kat != 1 || f->Teil == NULL || strcmp(f->Teil, "Spiel") || (art == 1 && f->Wahl && !K->simulation)) continue;
            spiele++;
            groesse *g = kern_eintrag_groesse_in(K, fa, f, true);
            if (!g || g->Gekappt) { alle = false; continue; }   /* Prüfung 630: eine gekappte Größe ("mind.") ist keine genaue */
            sum += g->Bytes; if (!gross || g->Bytes > gb) { gross = f; gb = g->Bytes; }
        }
        if (!alle) { gross = NULL; sum = 0; }
        if (gross && gb > 0) { wert[n] = groesse_von(fa, gb, false); satz[n++] = VERB(fa, T("belegt ", "is used by "), al_name(gross), T(", dein größtes Spiel.", ", your biggest game.")); }
        if (spiele > 1) { wert[n] = a_fmt(fa, "%d", spiele); satz[n++] = VERB(fa, T("Spiele liegen auf deiner PS5", "games are on your PS5"), sum > 0 ? VERB(fa, T(", zusammen ", ", together "), groesse_von(fa, sum, false)) : "", "."); }
    }
    if (!n) { wert[n] = T("Tipp:", "Tip:"); satz[n++] = T("Geschützte Daten fasst PS5 Cleanup nie an.", "PS5 Cleanup never touches protected data."); }
    int i = (int)(SDL_GetTicks() / 4500) % n;
#ifdef VORSCHAU   /* NEU 1.9 (Gesamttest 18.12.2026, loeschen_de/ref_2): im Vergleich Browser/Fernseher kein Wechsel - Bild und Browser
                   * entstehen nicht im selben Augenblick; der letzte Hinweis ändert sich nicht mit der Uhr */
    if (!getenv("VORSCHAU_UEBERGANG")) i = n - 1;
#endif
    *w = wert[i]; *s = satz[i];
}
static void wusstest11(int x, int y, int w, int art)   /* art 0 Nachschauen, 1 Löschen */
{
    const char *wert1, *satz1; wusstest_wahl(art, &wert1, &satz1);
    const char *wert[1] = { wert1 }, *satz[1] = { satz1 }; int i = 0;
    flaeche f = { false, V1(0xFFFFFF, .045f), 0xFFFFFF, .09f, .09f, 1, 0, 0 }; flaeche_zeichnen(x, y, w, 60, 14, &f);
    symbol(SYM_INFO, x + 18, y + 16, 28, S_GRAU2);
    int tx = x + 18 + 28 + 14;
    text(tx, y + 38, 1, 22, S_TEXT_W, wert[i]); tx += textbreite(1, 22, wert[i]) + 8;
    text_passend(tx, y + 38, 0, 22, 17, S_TEXT2, satz[i], x + w - 18 - tx);
    lauf_aktiv = true;   /* die Seite zeichnet regelmäßig neu (Wechsel) */
}
/* NEU 1.4 (PS5-Test da_Chris86 29.11.2026: 86 %, "macht nichts weiter"; Wortlaut 15:16 "warte auf Konsole" - mit Sony kann keiner was anfangen): wartet die Deinstallation auf Sony, steht das statt
 * "wird gelöscht …" da - mit der längsten Restzeit des Versuchs. NULL = wartet nicht. */
static const char *sony_warte_text(void)
{
    long ende = plattform_sony_warte_ende; int v = plattform_sony_versuch;
    if (ende <= 0) return NULL;
    long r = ende - (long)time(NULL); if (r < 0) r = 0;
    const char *t = a_fmt(fa, T("Warte auf die Konsole · höchstens noch %ld:%02ld", "Waiting for the console · at most %ld:%02ld left"), r / 60, r % 60);
    /* NEU 1.5 (#348: "Versuch 2 von 3" las sich wie ein Fehler): beim zweiten und dritten Anlauf nur, dass Sony länger braucht */
    return v > 1 ? VERB(fa, t, T(" · Sony braucht etwas länger, bitte warten", " · Sony needs a bit longer, please wait")) : t;
}
/* NEU 2.0 (Effekt 3 "Löschen sichtbar", da_Chris86 23.12.2026 21:50): unten in der linken Karte zählt mit, was schon frei ist, und ein
 * Balken läuft bis zur gewählten Menge (A.lf_frei / A.lf_gesamt aus dem Kern). Ohne alle Größen (gesamt < 0) nur die Zahl, kein Balken.
 * Weich nachlaufend im Anteil (weich 3), nie über das, was der Kern gemeldet hat. */
static void frei_balken11(int x, int y, int w, bool sim, long long frei, long long gesamt)
{
    if (frei < 0) frei = 0;
    long long zeige = frei; float anteil = 0.f;
    if (gesamt > 0) {
        double p = weich(3, frei >= gesamt ? 100.0 : (double)frei * 100.0 / (double)gesamt);
        anteil = (float)(p / 100.0); if (anteil > 1.f) anteil = 1.f;
        zeige = (long long)(p * (double)gesamt / 100.0); if (zeige > frei) zeige = frei;
    }
    const char *l = sim ? T("Würde freigeräumt", "Would be freed") : T("Bisher freigeräumt", "Freed so far");
    const char *v = gesamt > 0 ? VERB(fa, kern_groesse_text(fa, zeige), T(" von ", " of "), kern_groesse_text(fa, gesamt)) : kern_groesse_text(fa, zeige);
    text(x, y, 0, 24, S_GRAU, l);
    text_rechts(x + w, y, 1, 24, S_TEXT_W, v);
    if (gesamt <= 0) return;
    int by = y + 16, bh = 10;
    { flaeche sb = { false, V1(0xFFFFFF, .08f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(x, by, w, bh, bh / 2, &sb); }
    int bw = (int)(anteil * w + .5f);
    if (bw > 0) { if (bw < bh) bw = bh; rund(x, by, bw, bh, bh / 2, S_TUERKIS); leuchten(x, by - 6, bw, bh + 12, 8, 12, S_TUERKIS, .18f); }
}
/* NEU 2.0 (Effekt 3): ein gerade gelöschter Eintrag leuchtet kurz grün auf und verblasst (0,8 s) - ms = seit er fertig ist */
static void fertig_leuchten11(int x, int y, int w, int h, int zustand, long ms)
{
    if (zustand != 1 || ms < 0 || ms >= 800) return;
    float a = .45f * (1.f - (float)ms / 800.f);
    leuchten(x - 6, y - 6, w + 12, h + 12, 16, 22, S_GRUEN, a);
}
static void schirm_loeschen(void)
{
    /* NEU 1.1 (Entwurf "4 – Löschen läuft"): links der Ring mit Prozent und "Eintrag x von y", darunter was gerade gelöscht wird; rechts der
     * Ablauf (die letzten erledigten, der laufende, die wartenden), ein wechselnder Hinweis und "Bitte die PS5 jetzt nicht ausschalten." */
    hintergrund11();
    seite11_titel = K->simulation ? T("Simulation läuft", "Simulation running") : T("Wird gelöscht", "Deleting");
    kopf_neu(3, NULL);
    bilder_neu = 0;
    lz_nachfuehren();
    pthread_mutex_lock(&G.m); double p = G.prozent; bool unb = G.unbestimmt; pthread_mutex_unlock(&G.m);
    int nr = lf_jetzt.nr, n = lf_jetzt.n;
    bool sim = K->simulation;
    int y0 = R11_O + 50 + 20, unten = FUSS11_Y - 20, lw = 720, lx = R11_X, rx = lx + lw + 24, rw = BREITE - R11_X - rx;
    /* links: Ring */
    karte11(lx, y0, lw, unten - y0, 20);
    {
        /* Prozent über alle Schritte: die fertigen ganz, der laufende anteilig (G.prozent gilt nur für den laufenden Schritt) */
        /* NEU 1.1 (da_Chris86 16.11.2026: "1 von 4", aber schon 90 % - "Das soll schon der Echtzeit entsprechen"): G.prozent war der Anteil
         * der Größe über ALLE Einträge und wurde hier noch einmal zu den fertigen Einträgen gezählt. Jetzt zählen nur die fertigen Einträge -
         * passend zu "Eintrag x von y"; am Ende 100. */
        double ges = (!unb && p >= 100) ? 100 : n > 0 && nr > 0 ? (nr - 1) * 100.0 / n : unb ? 0 : p;
        if (nr > 0) ges = weich(1, ges < 0 ? 0 : ges > 100 ? 100 : ges);   /* NEU 1.4: weich nachlaufen */
        int cx = lx + lw / 2, cy = y0 + (unten - y0) / 2 - 80, pz = (int)(ges + .5); if (pz < 0) pz = 0; if (pz > 100) pz = 100;
        leuchten(cx - 190, cy - 190, 380, 380, 190, 60, S_TUERKIS, .25f);
        kreis(cx, cy, 190, 0x2A3644);
        if (nr == 0) { float a = (float)(SDL_GetTicks() % 1600) / 1600.f; ring_teil(cx, cy, 177.5f, 25, 1.f, 0x2A3644); (void)a; }
        else ring_teil(cx, cy, 177.5f, 25, (float)(ges > 100 ? 100 : ges) / 100.f, S_TUERKIS);   /* 1.4: Ring ohne Rundung auf ganze Prozent */
        kreis(cx, cy, 165, 0x161E28);
        text_mitte(cx, cy + 30, 3, 96, S_TEXT_W, nr == 0 ? "…" : a_fmt(fa, "%d %%", pz));
        text_mitte(cx, cy + 78, 0, 28, S_GRAU, nr > 0 ? a_fmt(fa, T("%d von %d Schritten", "%d of %d steps"), nr, n) : T("wird vorbereitet …", "preparing …"));
        const char *jetzt = lz_n > 0 && lz[lz_n - 1].zustand == 0 ? lz[lz_n - 1].name : "";
        if (jetzt[0]) {
            int dy = lz_mitte(cx, cy + 190 + 32 + 40, jetzt, lz[lz_n - 1].teil, lw - 80);   /* NEU 1.6: zwei Zeilen statt abgeschnitten; F-063 */
            const char *sw = sim ? NULL : sony_warte_text();   /* NEU 1.4 */
            long sek = lz_sek(lz_n - 1);
            text_mitte_passend(cx, cy + 190 + 32 + 40 + 40 + dy, 0, 26, 20, sw ? S_GOLD_T : S_GRAU, sw ? sw : lz_hinweis(sim, sek), lw - 80);
            const char *h2 = sw ? NULL : lz_hinweis2(sek, lz[lz_n - 1].d);   /* NEU 1.6 */
            if (h2) text_mitte_passend(cx, cy + 190 + 32 + 40 + 76 + dy, 0, 24, 17, S_GRAU2, h2, lw - 80);
        }
        frei_balken11(lx + 40, unten - 40 - 26, lw - 80, sim, lf_jetzt.frei, lf_jetzt.gesamt);   /* NEU 2.0 (Effekt 3) */
        lauf_aktiv = true;
    }
    /* rechts: Ablauf */
    karte11(rx, y0, rw, unten - y0, 20);
    text_gesperrt(rx + 32, y0 + 32 + 22, 1, 24, S_GRAU2, T("ABLAUF", "PROGRESS"), .14f);
    int rest = n - nr; if (rest < 0) rest = 0;
    int zeilen = lz_n + (rest > 0 ? 1 : 0), zy = y0 + 32 + 22 + 24, zh = 90;
    for (int i = 0; i < zeilen; i++) {
        bool wartet = i >= lz_n, laeuft = !wartet && lz[i].zustand == 0;
        int x = rx + 32, w = rw - 64, cy = zy + zh / 2;
        if (!wartet && lz[i].fertig) fertig_leuchten11(x, zy, w, zh, lz[i].zustand, (long)(SDL_GetTicks() - lz[i].fertig));   /* NEU 2.0 (Effekt 3) */
        if (laeuft) fokus11(x, zy, w, zh, 16, 2);
        else { flaeche f = { false, V1(0xFFFFFF, .045f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(x, zy, w, zh, 16, &f); }
        int sx = x + 20 + 19;
        bool bild = !wartet && lz[i].haupt && lz[i].f;
        if (bild) {   /* NEU 1.1 (da_Chris86 16.11.2026): Hauptteil (Kachel, Spiel) mit seinem Bild, der Stand als kleines Zeichen in der Ecke */
            int bs = 60, bx = x + 20, by = cy - bs / 2;
            bild_kachel11(bx, by, bs, 14, lz[i].f, lz[i].f->Kat, lz[i].name, 1.f);
            int ex = bx + bs - 4, ey = by + bs - 4;
            kreis(ex, ey, 15, 0x0E1622);
            if (laeuft) { ring(ex, ey, 11, 3, 0x13233A); ring_teil(ex, ey, 11, 3, .75f, S_TUERKIS); }
            else { int zu = lz[i].zustand; kreis(ex, ey, 12, zu == 1 ? S_GRUEN : zu == 2 ? N_ROT : S_GRAU2); symbol(zu == 1 ? SYM_HAKEN : zu == 2 ? SYM_WARNUNG : SYM_INFO, ex - 8, ey - 8, 16, 0x06261C); }
            sx = bx + bs - 19;   /* Text rechts neben dem Bild */
        }
        else if (wartet) ring(sx, cy, 17.5f, 3, 0x3B4A63);
        else if (laeuft) { ring(sx, cy, 17, 4, 0x13233A); ring_teil(sx, cy, 17, 4, .75f, S_TUERKIS); }
        else {
            int zu = lz[i].zustand; uint32_t f = zu == 1 ? S_GRUEN : zu == 2 ? N_ROT : S_GRAU2;
            kreis(sx, cy, 19, f); symbol(zu == 1 ? SYM_HAKEN : zu == 2 ? SYM_WARNUNG : SYM_INFO, sx - 13, cy - 13, 26, 0x06261C);
        }
        const char *zt = wartet ? T("wartet", "waiting") : laeuft ? lz_status(lz_sek(i)) : lz[i].zustand == 1 ? (sim ? T("geprüft", "checked") : T("gelöscht", "deleted"))
                       : lz[i].zustand == 2 ? T("Fehler", "error") : T("unverändert", "unchanged");
        uint32_t zf = wartet ? S_GRAU : laeuft ? S_TUERKIS : lz[i].zustand == 1 ? S_GRUEN : lz[i].zustand == 2 ? N_ROT : S_GRAU;
        text_rechts(x + w - 20, cy + 9, 1, 24, zf, zt);
        int tx = sx + 19 + 20, tb = x + w - 20 - textbreite(1, 24, zt) - 20 - tx;
        const char *nm = wartet ? (rest == 1 ? T("Noch 1 Eintrag", "1 more entry") : a_fmt(fa, T("Noch %d Einträge", "%d more entries"), rest)) : lz[i].name;
        const char *u = wartet ? T("kommt danach", "comes next") : lz[i].hat_b ? groesse_von(fa, lz[i].b, false) : "";
        if (laeuft) u = lz_unter(u, lz[i].d);   /* NEU 1.6: mit der Zahl der Dateien */
        if (!wartet) { u = lz_zeile2(lz[i].teil, u); nm = lz_name_kurz(nm, &u, tb); }   /* F-063, F-074 */
        if (laeuft && u[0] && textbreite(0, 18, u) > tb) {   /* 2.1 (Gesamttest 102, Portugiesisch): passt die Zeile nur deshalb nicht, fällt die Zahl der Dateien weg - nicht das Ende des Satzes */
            u = lz_zeile2(lz[i].teil, lz[i].hat_b ? groesse_von(fa, lz[i].b, false) : ""); nm = lz_name_kurz(lz[i].name, &u, tb); }
        if (laeuft) laufschrift_still(tx, cy - (u[0] ? 4 : -10), 1, 28, S_TEXT_W, nm, tb, (const void *)(uintptr_t)lz[i].seit);   /* Prüfung 630: &lz[i] blieb ab dem 5. Eintrag gleich */   /* NEU 1.6: läuft durch statt abgeschnitten */
        else if (wartet) text_passend(tx, cy - (u[0] ? 4 : -10), 1, 28, 20, S_TEXT2, nm, tb);
        else text_passend(tx, cy - (u[0] ? 4 : -10), 1, 28, 18, S_TEXT_W, nm, tb);   /* NEU 1.7: erst kleiner, dann kürzen; 2.1: bis 18 (Polnisch, Rest einer früheren Aufräumaktion) */
        if (u[0]) text_passend(tx, cy + 28, 0, 24, 18, S_GRAU, u, tb);
        zy += zh + 8;
    }
    wusstest11(rx + 32, zy + 4, rw - 64, 1);
    {   /* unten: nicht ausschalten bzw. Anhalten */
        const char *t = anhalten_gewuenscht && A.anhaltbar ? (nr > 0 ? T("Hält nach diesem Eintrag an – der laufende wird noch fertig gelöscht.", "Stopping after this entry – the current one is still being finished.")
                                                                     : T("Hält an, bevor etwas gelöscht wird.", "Stopping before anything is deleted."))
                      : sim ? T("Simulation: Es wird nichts gelöscht.", "Simulation: nothing is deleted.") : T("Bitte die PS5 jetzt nicht ausschalten.", "Please do not switch off the PS5 now.");
        int hy = unten - 32 - 62;
        gold11(rx + 32, hy, rw - 64, 62, 14, 1);
        symbol(SYM_WARNUNG, rx + 32 + 20, hy + 16, 30, S_GOLD);
        text_passend(rx + 32 + 20 + 30 + 16, hy + 40, 0, 24, 20, S_GOLD_T, t, rw - 64 - 20 - 30 - 16 - 20);
    }
    /* Fußleiste: links der Satz aus dem Entwurf, dazu ○ halten (Anhalten) */
    bool anhalten = A.loescht && A.anhaltbar && !anhalten_gewuenscht;
    {
        int x = R11_X, cy = FUSS11_Y + 22;
        text(x, gl11(FUSS11_Y, 44, 24), 0, 24, S_GRAU, T("Geschützte Daten werden nicht angefasst.", "Protected data is never touched.")); x += textbreite(0, 24, T("Geschützte Daten werden nicht angefasst.", "Protected data is never touched.")) + 32;
        if (anhalten) { knopf11(KN_O, x, cy, S_TEXT2);
            { float an = halte_anteil11(true); if (an > 0.f) ring_teil(x + 21, cy, 19.5f, 4.f, an, S_TUERKIS); }   /* NEU 1.4: Ring statt Balken */
            x += 42 + 12; text(x, gl11(FUSS11_Y, 44, 24), 0, 24, S_TEXT2, T("halten: nach diesem Eintrag anhalten", "hold: stop after this entry")); }
    }
    fuss11(NULL, 0, NULL);
}
