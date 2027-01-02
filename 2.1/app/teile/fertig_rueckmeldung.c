/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.1 - Baustein Oberfläche, Teil von app/app.c: Fertig, Nicht alles gelöscht, Rückmeldung.
 * Wird von app.c eingebunden (#include) - nicht einzeln übersetzen. Aufgeteilt 26.12.2026 ohne Änderung am Code. */
enum { T_X, T_KREIS, T_QUADRAT, T_DREIECK, T_HOCH, T_RUNTER, T_LINKS, T_RECHTS, T_L1, T_R1, T_OPTIONS, T_L2, T_R2, T_TOUCH, T_ANDERE };   /* T_TOUCH: NEU 1.9 (Sichern & Wiederherstellen) */   /* L2/R2 neu in 1.1 */
static void tastatur_auf(void);
/* =================================================================== NEU 1.1 (Entwurf "5 – Fertig", "5b – Nicht alles gelöscht", "6 – Rückmeldung")
 * Fertig: links das Ergebnis je Eintrag, rechts was als Nächstes kommt. Neu starten / Beenden öffnen zuerst die Rückmeldung (da_Chris86
 * 15.11.2026: "Bei Rückmeldung, bevor neu gestartet oder beendet wird"); mit Internet sendet die PS5 direkt (bereinigtes Protokoll, ohne
 * Namen, Konten, IP/MAC, Seriennummer), ohne Internet nur der QR-Code fürs Handy. "Noch einmal versuchen" (5b): nach dem Nachschauen sind die
 * Einträge angehakt, die übrig sind. */
static struct {
    bool offen; int aktion;            /* 1 Beenden, 2 Neu starten, 0 zurück zur Fertig-Seite, 3 (NEU 2.0) nach dem Zurückholen neu starten */
    int nach;                          /* NEU 2.0: 0 nach dem Löschen bzw. aus den Optionen, 3 nach dem Sichern, 4 nach dem Zurückholen */
    int fokus, wertung;                /* fokus: 0 Ja, 1 Nein, 2 Textfeld, 3 Senden, 4 Ohne, 5 Grund (NEU 1.3); wertung 0 gut, 1 Problem */
    int grund, gfokus;                 /* NEU 1.3 (21.11.2026): bei "Nein" ein Tipp, was nicht geklappt hat - 0 keiner, 1..4 RM_GRUND; gfokus 0..3 */
    char text[1024]; bool tippt;
    volatile int netz;                 /* 0 wird geprüft, 1 Internet, 2 kein Internet */
    volatile int senden;               /* 0 nichts, 1 läuft, 2 gesendet, 3 ging nicht */
    Uint32 zeit; bool offline;         /* offline = QR-Code (kein Internet oder Senden ging nicht) */
    size_t prot_bytes;
    volatile int nummer;               /* NEU 1.5 (Punkt 20): Nummer laut Rückmeldeseite, 0 = unbekannt */
} RM;
/* NEU 1.5 (Arbeitsplan Punkt 20): "Rückmeldung #123 gesendet – danke!" - die Nummer braucht man z. B. für einen Löschwunsch */
static const char *rm_gesendet_text(void)
{
    static char t[96]; int n = __atomic_load_n(&RM.nummer, __ATOMIC_ACQUIRE);
    if (n > 0) snprintf(t, sizeof t, T("Rückmeldung #%d gesendet – danke!", "Feedback #%d sent – thank you!"), n);
    else snprintf(t, sizeof t, "%s", T("Rückmeldung gesendet – danke!", "Feedback sent – thank you!"));
    return t;
}
/* NEU 1.3: die festen Gründe (gleiche Kürzel wie die Rückmeldeseite, rueckmeldung/src/index.js GRUENDE) */
static const char *const RM_GRUND[4][3] = { { "fehlt", TW("Etwas fehlt", "Something missing") }, { "zuordnung", TW("Falsch zugeordnet", "Wrongly grouped") },
                                            { "loeschen", TW("Löschen ging nicht", "Deleting failed") }, { "haengt", TW("Hängt / stürzt ab", "Hangs / crashes") } };
static const char *rm_grund_name(int g) { return g >= 1 && g <= 4 ? T(RM_GRUND[g - 1][1], RM_GRUND[g - 1][2]) : ""; }
static char *rm_koerper; static size_t rm_koerper_n;   /* Formular-Daten für den Faden (gehören ihm, bis er fertig ist) */
static void rm_name_merken(void) { plattform_name_merken(RUECKMELDUNG_ADRESSE); }
static const char *rm_url_basis(void) { static char b[160]; if (!b[0]) { snprintf(b, sizeof b, "%s", RUECKMELDUNG_ADRESSE); char *r = strrchr(b, '/'); if (r && r > b + 8) *r = 0; } return b; }
static void *rm_netz_faden(void *x)
{
    (void)x; char g[400] = "";
    char u[200]; snprintf(u, sizeof u, "%s/bereit", rm_url_basis());
    bool ok = plattform_erreichbar(u, VERSION_NUMMER, g, sizeof g);
    __atomic_store_n(&RM.netz, ok ? 1 : 2, __ATOMIC_RELEASE);
    if (!ok && g[0]) { char z[480]; snprintf(z, sizeof z, "Rückmeldung, Internet-Prüfung: %s", g); plattform_protokoll_zeile(z); }
    neu_zeichnen();
    return NULL;
}
static void *rm_sende_faden(void *x)
{
    (void)x; char g[400] = "";
    char u[200]; snprintf(u, sizeof u, "%s/direkt", rm_url_basis());
    bool ok = plattform_senden(u, VERSION_NUMMER, rm_koerper, rm_koerper_n, g, sizeof g);
    free(rm_koerper); rm_koerper = NULL;
    if (g[0]) { char z[480]; snprintf(z, sizeof z, "Rückmeldung senden: %s", g); plattform_protokoll_zeile(z); }
    __atomic_store_n(&RM.nummer, ok ? plattform_rm_nummer : 0, __ATOMIC_RELEASE);   /* NEU 1.5 (Punkt 20) */
    if (ok && plattform_rm_nummer > 0) { char z[80]; snprintf(z, sizeof z, "Rückmeldung #%d gesendet", plattform_rm_nummer); plattform_protokoll_zeile(z); }
    __atomic_store_n(&RM.senden, ok ? 2 : 3, __ATOMIC_RELEASE);
    neu_zeichnen();
    return NULL;
}
/* das Protokoll ohne persönliche Angaben (wie die Browser-Bedienung, fern_seite.html protokollBereinigt) */
#define RM_PROT_MAX 380000   /* F-080: bis 1.9 100.000. Die Rückmeldeseite nimmt 400.000 Zeichen (rueckmeldung/src/index.js MAX_PROTOKOLL) */
static const char *protokoll_bereinigt(arena *a, size_t max, bool problem)   /* problem: bei "Nein" geht die vor dem Löschen gemerkte Fundliste mit (F-124) */
{
    sliste *fl = fundliste(a);   /* NEU 1.5: vor G.m - liest nur die Funde */
    pthread_mutex_lock(&G.m);
    /* NEU 1.4: wie die Datei - oben der Ablauf (mit Fassung), unten "Technische Angaben" */
    const char *fz = VERB(a, T("Fassung: ", "Edition: "), prot_fassung()), *tk = VERB(a, "===== ", T("Technische Angaben (für die Fehlersuche)", "Technical details (for troubleshooting)"), " =====");
    size_t g = strlen(fz) + strlen(tk) + 4; for (int i = 0; i < G.log_n; i++) g += strlen(G.log[i]) + 1;
    if (fl) { g += 2; for (int i = 0; i < fl->n; i++) g += strlen(fl->e[i]) + 1; }
    const char *fg = !fl && problem ? fundliste_gemerkt : NULL; if (fg) g += strlen(fg) + 2;
    char *t = a_hole(a, g), *o = t;
    { size_t l = strlen(fz); memcpy(o, fz, l); o += l; *o++ = '\n'; }
    for (int d = 0; d < 2; d++) {
        if (d == 1) { *o++ = '\n'; size_t l = strlen(tk); memcpy(o, tk, l); o += l; *o++ = '\n'; }
        for (int i = 0; i < G.log_n; i++) { if (prot_technisch(G.log[i]) != (d == 1)) continue; size_t l = strlen(G.log[i]); memcpy(o, G.log[i], l); o += l; *o++ = '\n'; }
    }
    if (fl) { *o++ = '\n'; for (int i = 0; i < fl->n; i++) { size_t l = strlen(fl->e[i]); memcpy(o, fl->e[i], l); o += l; *o++ = '\n'; } }
    if (fg) { *o++ = '\n'; size_t l = strlen(fg); memcpy(o, fg, l); o += l; }
    *o = 0;
    pthread_mutex_unlock(&G.m);
    const char *x = t;
    x = r_r(a, x, "[A-Za-z0-9._%+-]+@[A-Za-z0-9-]+(\\.[A-Za-z0-9-]+)+", "[E-Mail]");
    x = r_r(a, x, "(?<![0-9A-Fa-f:-])[0-9A-Fa-f]{2}([:-])(?:[0-9A-Fa-f]{2}\\1){4}[0-9A-Fa-f]{2}(?![0-9A-Fa-f:-])", "[MAC]");
    x = r_r(a, x, "(?<![0-9.])(?:[0-9]{1,3}\\.){3}[0-9]{1,3}(?![0-9]|\\.[0-9])", "[IP]");
    /* Codex-Prüfung 339 (P2): auch IPv6 (mit "::" oder voll ausgeschrieben - Uhrzeiten wie 16:31:20 bleiben), Seriennummern und die
     * Benutzer-Kennung vor ":" */
    x = r_r(a, x, "(?<![0-9A-Za-z:.])(?=[0-9A-Fa-f:]*[0-9A-Fa-f])(?:(?:[0-9A-Fa-f]{1,4}:){7}[0-9A-Fa-f]{1,4}|(?:[0-9A-Fa-f]{0,4}:){1,7}:(?:[0-9A-Fa-f]{0,4}:){0,6}[0-9A-Fa-f]{0,4})(?![0-9A-Za-z:])", "[IP]");
    x = r_r(a, x, "(?i)(seriennummer|serien-nr\\.?|serial(?: number)?|s/n)(\\s*[:=]?\\s*)[A-Z0-9-]{6,}", "$1$2[entfernt]");
    x = r_r(a, x, "(/user/home/)[0-9A-Fa-f]{4,16}(?![0-9A-Fa-f])", "$1[Benutzer]");
    x = r_r(a, x, "(?<![0-9A-Za-z])(PS5-)[0-9A-Fa-f]{12}(?![0-9A-Za-z])", "$1[Konsole]");   /* NEU 1.9 (Prüfung 719 P2-5): Ordner der Sicherung, je Konsole gleich */
    return h_protokoll_kuerzen(a, x, max);   /* F-080 */
}
/* Codex-Prüfung 357 (P2): der Freitext ohne IP-, E-Mail- und MAC-Adressen, Seriennummern und lange Nummern (wie der Worker beim Speichern) -
 * "Nie dabei" gilt damit auch für das Textfeld, soweit es sich erkennen lässt */
static const char *text_geschwaerzt(arena *a, const char *x)
{
    return h_text_schwaerzen(a, x);   /* NEU 1.2: die Regeln stehen im Kern (kern/hilfen.c) - dort am PC getestet */
}
static const char *url_kodiert(arena *a, const char *t)
{
    size_t l = strlen(t); char *o = a_hole(a, l * 3 + 1), *p = o;
    for (const unsigned char *q = (const unsigned char *)t; *q; q++) {
        if ((*q >= 'a' && *q <= 'z') || (*q >= 'A' && *q <= 'Z') || (*q >= '0' && *q <= '9') || *q == '-' || *q == '_' || *q == '.' || *q == '~') *p++ = (char)*q;
        else if (*q == ' ') *p++ = '+';
        else { static const char H[] = "0123456789ABCDEF"; *p++ = '%'; *p++ = H[*q >> 4]; *p++ = H[*q & 15]; }
    }
    *p = 0; return o;
}
/* NEU 2.0 (da_Chris86 24.12.2026: "wieso gibt es da schon wieder eine Lücke?"): bis 1.9 gab es die Rückmeldung nur nach dem Löschen -
 * Sichern und Zurückholen konnten gar nicht gemeldet werden (in den ersten 57 Rückmeldungen zu 1.9 keine Spur davon). Jetzt kommt nach
 * beiden dieselbe Rückmeldung, mit der Art "sichern" bzw. "zurueck"; der Chip sagt, wonach. */
static bool rm_neustart(void) { return RM.aktion == 2 || RM.aktion == 3 || (RM.aktion == 1 && neustart_pflicht); }
static const char *rm_chip(void)   /* NULL = kein Chip */
{
    if (RM.nach == 3) return T("nach „Sichern“", "after \"Back up\"");
    if (RM.nach == 4) return RM.aktion == 3 ? VERB(fa, T("nach „Zurückholen“", "after \"Restore\""), " · ", T("Neu starten", "Restart"))
                                             : T("nach „Zurückholen“", "after \"Restore\"");
    if (!RM.aktion) return NULL;
    bool komplett = K->KOMPLETT_LAUF, neustart = rm_neustart();
    return VERB(fa, komplett ? T("nach „Alles bereinigen“", "after \"Clean up everything\"") : T("nach „Selbst auswählen“", "after \"Choose yourself\""), " · ", neustart ? T("Neu starten", "Restart") : T("Beenden", "Quit"));
}
/* NEU 2.0 (Test .102 24.12.2026: nach dem Zurückholen stand "Bis jetzt wurde nichts gelöscht", "0 gelöscht", "Freigeräumt 0 Byte"):
 * nach Sichern bzw. Zurückholen eigene Texte mit dem Ergebnis dieses Laufs (A.si_*). false = Rückmeldung nach dem Löschen (wie bisher). */
static bool rm_si_texte(const char **titel, const char **satz, const char **ja2, const char **erg, const char **fk, const char **fv)
{
    if (RM.nach != 3 && RM.nach != 4) return false;
    int ok = A.si_ok, fe = A.si_fehl, da = A.si_da, ha = A.si_halt;
    const char *nicht = fe ? a_fmt(fa, T(", %d nicht", ", %d not"), fe) : "";
    if (RM.nach == 3 && (ha || A.si_bremse)) {   /* NEU 2.0 (A5, 25.12.2026: nach Abbrechen stand "4 gesichert · 30 Fehler" - aber gespeichert wird nur Vollständiges) */
        *titel = T("Sichern angehalten", "Backup stopped");
        /* NEU 2.1 (S2): hat der knappe Arbeitsspeicher angehalten, hilft nicht einfach noch ein Versuch */
        *satz = A.si_bremse ? VERB(fa, T("Der Arbeitsspeicher der PS5 wurde knapp, darum hat PS5 Cleanup angehalten.", "The PS5 was running low on memory, so PS5 Cleanup stopped."), " ", T("Starte die PS5 neu und sichere dann noch einmal.", "Restart the PS5, then back up again.")) :
                a_fmt(fa, T("%d von %d Einträgen waren fertig. Gespeichert wird nur eine vollständige Sicherung – bitte noch einmal sichern.",
                            "%d of %d entries were finished. Only a complete backup is saved – please back up again."), ok, ok + ha);
        *ja2 = A.si_bremse ? T("Nur der Arbeitsspeicher war knapp", "Only the memory was low") : T("Ich habe selbst angehalten", "I stopped it myself");
        *erg = a_fmt(fa, T("angehalten · %d von %d fertig", "stopped · %d of %d finished"), ok, ok + ha);
        *fk = NULL; *fv = NULL;
        return true;
    }
    if (ha) nicht = VERB(fa, nicht, a_fmt(fa, T(", %d wegen Anhalten nicht", ", %d not, because stopped"), ha));
    if (RM.nach == 3) {
        *titel = T("Hat das Sichern geklappt?", "Did the backup work?");
        *satz = VERB(fa, ok == 1 ? T("1 Eintrag gesichert", "1 entry backed up") : a_fmt(fa, T("%d Einträge gesichert", "%d entries backed up"), ok),
                     da ? a_fmt(fa, T(", %d waren schon aktuell", ", %d were already up to date"), da) : "", nicht, ".");
        *ja2 = T("Alles ist gesichert", "Everything is backed up");
        *erg = a_fmt(fa, T("%d gesichert · %d Fehler", "%d backed up · %d errors"), ok, fe);
        *fk = T("Gesichert", "Backed up"); *fv = kern_groesse_text(fa, A.si_bytes);
    } else {
        *titel = T("Hat das Zurückholen geklappt?", "Did the restore work?");
        *satz = VERB(fa, ok == 1 ? T("1 Eintrag zurückgeholt", "1 entry restored") : a_fmt(fa, T("%d Einträge zurückgeholt", "%d entries restored"), ok),
                     da ? a_fmt(fa, T(", %d waren schon da", ", %d were already there"), da) : "", nicht, ".");
        if (A.si_bremse) *satz = VERB(fa, T("Der Arbeitsspeicher der PS5 wurde knapp, darum hat PS5 Cleanup angehalten.", "The PS5 was running low on memory, so PS5 Cleanup stopped."), " ", T("Starte die PS5 neu und hole den Rest danach zurück.", "Restart the PS5, then restore the rest."));   /* NEU 2.1 (S2); die Zahlen stehen daneben */
        *ja2 = A.si_bremse ? T("Nur der Arbeitsspeicher war knapp", "Only the memory was low") : T("Alles ist wieder da", "Everything is back");
        *erg = a_fmt(fa, T("%d zurückgeholt · %d Fehler", "%d restored · %d errors"), ok, fe);
        *fk = NULL; *fv = NULL;   /* nichts freigeräumt - die Zeile entfällt */
    }
    return true;
}
static const char *rm_art_text(bool komplett)   /* NEU 2.0: Zeile "Art" neben dem QR-Code */
{
    return RM.nach == 3 ? T("Sichern", "Back up") : RM.nach == 4 ? T("Zurückholen", "Restore")
         : komplett ? T("Alles bereinigen", "Clean up everything") : T("Selbst ausgewählt", "Selected yourself");
}
static void rm_aktion_ausfuehren(void);
static void rm_oeffnen(int aktion, int wertung)
{
    if (eigenbau()) {   /* E-3012-02: statt der Seite gleich weiter (Neu starten / Beenden); aus den Optionen heraus nur der Hinweis */
        memset(&RM, 0, sizeof RM); RM.aktion = aktion;
        if (aktion == 0) kurz(T("Eigenbau – Rückmeldungen bitte an den, der ihn gebaut hat.", "Custom build – please send feedback to whoever built it."));
        rm_aktion_ausfuehren(); return;
    }
    memset(&RM, 0, sizeof RM); RM.offen = true; RM.aktion = aktion; RM.wertung = wertung; RM.fokus = wertung ? 1 : 0;
    rm_hg_lesen();
    RM.prot_bytes = strlen(protokoll_bereinigt(fa, RM_PROT_MAX, wertung == 1));
    pthread_t t; if (basis_faden(&t, rm_netz_faden, NULL) == 0) pthread_detach(t); else RM.netz = 2;
}
static void rm_aktion_ausfuehren(void)   /* Neu starten / Beenden wie bisher (D_FERTIG beantworten) */
{
    int a = RM.aktion; RM.offen = false;
    if (a == 3) { nach_aktion = 2; return; }   /* NEU 2.0: nach dem Zurückholen - der Nutzer hatte "Jetzt neu starten" gewählt */
    if (a == 0 || G.art != D_FERTIG || G.beantwortet) return;
    nach_aktion = a;
#ifndef VORSCHAU
    A.schluss_ohne_suche = a == 1 || (a == 2 && !K->simulation);   /* NEU 1.0.10 (PS5-Test 13.11.2026): Beenden - nicht erst noch einmal alles nachschauen. 2.1 (Prüfung 815 P2): auch vor dem Neustart nicht */
#endif
    antworten(false, false);
}
/* NEU 1.4: Marke im App-Ordner "wird deinstalliert" - die App (anzeige.h) startet dann nicht mehr; geht mit dem App-Ordner weg */
static void deinst_marke_setzen(void)
{
#ifdef KERN_LOESCHEN
    struct stat s;
    if (lstat("/data/homebrew/PSCL00001/.ps5cleanup_app", &s) || !S_ISREG(s.st_mode)) return;   /* nur unser App-Ordner */
    int fd = open("/data/homebrew/PSCL00001/.ps5cleanup_deinst", O_WRONLY | O_CREAT | O_NOFOLLOW | O_CLOEXEC, 0644);
    if (fd >= 0) close(fd);
#endif
}
static void rm_senden(void)
{
    if (eigenbau()) { RM.senden = 3; RM.zeit = SDL_GetTicks(); return; }   /* E-3012-02 */
    rueckmeldung r = rueckmeldung_daten();
    const char *l = rueckmeldung_link_x(fa, &r, -1, -1, true, true), *q = strchr(l, '?');   /* NEU 1.3: nur das direkte Senden nimmt hg mit (steht unter "Das wird gesendet") */
    char fid[40]; { unsigned x = (unsigned)SDL_GetTicks() ^ (unsigned)time(NULL) * 2654435761u; x = x * 0xAE67465Fu ^ 0x61A6599Eu; snprintf(fid, sizeof fid, "ps5-%08x%08x%02x", x, (unsigned)rand(), (unsigned)rand() & 0xFF); }   /* 22 Zeichen wie beim Worker (RE_FID) */
    const char *k = VERB(fa, q ? q + 1 : "", "&wertung=", RM.wertung ? "problem" : "gut", "&quelle=ps5&art=", RM.nach == 3 ? "sichern" : RM.nach == 4 ? "zurueck" : K->KOMPLETT_LAUF ? "komplett" : "auswahl",
                         "&fid=", fid, RM.wertung && RM.grund >= 1 && RM.grund <= 4 ? VERB(fa, "&gr=", RM_GRUND[RM.grund - 1][0]) : "", RM.text[0] ? VERB(fa, "&text=", url_kodiert(fa, text_geschwaerzt(fa, RM.text))) : "",
                         "&mit_protokoll=1&protokoll=", url_kodiert(fa, protokoll_bereinigt(fa, RM_PROT_MAX, RM.wertung == 1)));
    free(rm_koerper); rm_koerper_n = strlen(k); rm_koerper = malloc(rm_koerper_n + 1);
    if (!rm_koerper) { RM.senden = 3; RM.zeit = SDL_GetTicks(); return; }
    memcpy(rm_koerper, k, rm_koerper_n + 1);
    RM.senden = 1; RM.zeit = SDL_GetTicks(); RM.nummer = 0;
    pthread_t t; if (basis_faden(&t, rm_sende_faden, NULL) == 0) pthread_detach(t); else { free(rm_koerper); rm_koerper = NULL; RM.senden = 3; }
}
static void rm_nachfuehren(void)   /* aus dem Zeichnen: nach dem Senden weiter */
{
    if (RM.tippt && !tastatur_offen) {   /* Text übernehmen, höchstens 200 Zeichen */
        RM.tippt = false;
        pthread_mutex_lock(&G.m); const char *e = G.eingabe; int z = 0; size_t j = 0;
        for (const unsigned char *p = (const unsigned char *)e; *p && j + 4 < sizeof RM.text; ) {
            int n = *p >= 0xF0 ? 4 : *p >= 0xE0 ? 3 : *p >= 0xC0 ? 2 : 1;
            if (z >= 200) break;
            memcpy(RM.text + j, p, (size_t)n); j += (size_t)n; p += n; z++;
        }
        RM.text[j] = 0; G.eingabe[0] = 0; pthread_mutex_unlock(&G.m);
    }
    int sd = __atomic_load_n(&RM.senden, __ATOMIC_ACQUIRE);
    if ((sd == 2 || sd == 3) && !RM.zeit) RM.zeit = SDL_GetTicks();
    if (sd == 2 && SDL_GetTicks() - RM.zeit > 3000) { ui_log(NULL, rm_gesendet_text()); rm_aktion_ausfuehren(); }
    if (sd == 3 && SDL_GetTicks() - RM.zeit > 3000) { RM.senden = 0; RM.offline = true; RM.zeit = 0; ui_log(NULL, TP("Rückmeldung: Senden ging nicht – QR-Code fürs Handy.", "Feedback: sending failed – QR code for the phone.")); }
}
static const char *dauer_text(int s)
{
    if (s < 60) return a_fmt(fa, T("%d Sekunden", "%d seconds"), s);
    int m = s / 60, r = s % 60;
    return r ? a_fmt(fa, T("%d Minuten %d Sekunden", "%d minutes %d seconds"), m, r) : a_fmt(fa, T("%d Minuten", "%d minutes"), m);
}
static void wahl_karte(int x, int y, int w, int h, bool an, bool fokus, bool warn, const char *titel, const char *satz)
{
    if (fokus) fokus11(x, y, w, h, 18, 2);
    else if (an) { flaeche f = F_FOKUS11(1); flaeche_zeichnen(x, y, w, h, 18, &f); }
    else { flaeche f = F_FELD11(); flaeche_zeichnen(x, y, w, h, 18, &f); }
    int cx = x + 24 + 23, cy = y + 24 + 23;
    ring(cx, cy, 22, 2, warn ? S_GOLD : S_TUERKIS);
    if (warn) text_mitte(cx, cy + 9, 1, 26, S_GOLD, "!"); else symbol(SYM_HAKEN, cx - 13, cy - 13, 26, S_TUERKIS);
    text_passend(x + 24, y + h - 58, 3, 28, 22, S_TEXT_W, titel, w - 48);
    text_passend(x + 24, y + h - 22, 0, 24, 20, S_TEXT2, satz, w - 48);
}
static void knopf_breit(int x, int y, int w, int h, bool haupt, bool fokus, knopfart k, const char *t)
{
    if (haupt) { leuchten(x, y, w, h, 14, 20, S_BLAU, fokus ? .5f : .3f); flaeche f = F_HAUPT11(); flaeche_zeichnen(x, y, w, h, 14, &f); }
    else if (fokus) fokus11(x, y, w, h, 14, 2);
    else { flaeche f = F_NEBEN11(); flaeche_zeichnen(x, y, w, h, 14, &f); }
    if (fokus && haupt) { flaeche r = { false, V1(0, 0), S_TUERKIS, 1, 1, 3, 0, 0 }; flaeche_zeichnen(x - 4, y - 4, w + 8, h + 8, 18, &r); }
    int tg = 28; while (tg > 20 && textbreite(3, tg, t) > w - 42 - 40) tg--;   /* Prüfung 790 P3-4: mittig auch in kleinerer Schrift */
    int tw = textbreite(3, tg, t); if (tw > w - 42 - 40) tw = w - 42 - 40;
    int gx = x + (w - (42 + 16 + tw)) / 2;
    knopf11(k, gx, y + h / 2, S_TEXT_W);
    text_passend(gx + 42 + 16, gl11(y, h, tg), 3, tg, 20, S_TEXT_W, t, w - 42 - 40);
}
/* NEU 1.1 (Entwurf UpdateDialog): Knopf mit Unterzeile - Symbol links, fett der Text, darunter klein der Zusatz */
static void knopf_breit2(int x, int y, int w, int h, bool haupt, bool fokus, knopfart k, const char *t, const char *u)
{
    if (haupt) { leuchten(x, y, w, h, 14, 20, S_BLAU, fokus ? .5f : .3f); flaeche f = F_HAUPT11(); flaeche_zeichnen(x, y, w, h, 14, &f); }
    else if (fokus) fokus11(x, y, w, h, 14, 2);
    else { flaeche f = F_NEBEN11(); flaeche_zeichnen(x, y, w, h, 14, &f); }
    if (fokus && haupt) { flaeche r = { false, V1(0, 0), S_TUERKIS, 1, 1, 3, 0, 0 }; flaeche_zeichnen(x - 4, y - 4, w + 8, h + 8, 18, &r); }
    int gx = x + 26, tx = gx + 42 + 18, tb = x + w - 20 - tx;
    if (fokus) knopf11(k, gx, y + h / 2, S_TEXT_W);   /* NEU 1.1 (PS5-Test 15.11.2026): das Tastenzeichen nur auf dem Knopf, den ✕ gerade auslöst */
    text_passend(tx, y + h / 2 - 6, 3, 28, 20, S_TEXT_W, t, tb);
    text_passend(tx, y + h / 2 + 28, 0, 22, 17, haupt ? 0xD6E4FF : S_GRAU, u, tb);
}
/* 30.12.2026: "PS5 Slim (erstes Modell) · CFI-2016" passte nicht in die Zeile ("CFI-2…") - die Modellnummer sagt schon, welches Modell es ist */
static const char *rm_konsole_text(const char *reihe, const char *modell)
{
    const char *kl = modell[0] ? strstr(reihe, " (") : NULL;
    return VERB(fa, kl ? a_kopie_n(fa, reihe, (size_t)(kl - reihe)) : reihe, modell[0] ? VERB(fa, " · ", modell) : "");
}
static void schirm_rueckmeldung(void)
{
    rm_nachfuehren();
    if (!RM.offen) return;
    hintergrund11();
    bilder_neu = 0;
    rueckmeldung r = rueckmeldung_daten();
    bool komplett = K->KOMPLETT_LAUF, neustart = rm_neustart(); (void)komplett;
    if (RM.nach == 3 || RM.nach == 4) komplett = false;   /* NEU 2.0: nach Sichern / Zurückholen nie die Zeilen von "Alles bereinigen" */
    int netz = __atomic_load_n(&RM.netz, __ATOMIC_ACQUIRE), sd = __atomic_load_n(&RM.senden, __ATOMIC_ACQUIRE);
    bool offline = RM.offline || netz == 2;
    /* Kopf: Schriftzug | Kurz bevor du gehst | (nach „…“ · Neu starten) ... Internet */
    {
        int cy = R11_O + 25, x = R11_X;
        x += logo11(x, cy - 22) + 24; rechteck(x, cy - 17, 2, 34, 0x222C3A); x += 26;
        const char *ti = T("Kurz bevor du gehst", "Before you go");
        text(x, gl11(cy - 22, 44, 30), 1, 30, S_TEXT, ti); x += textbreite(1, 30, ti) + 24;
        if (rm_chip()) {
            const char *c = rm_chip();
            int cw = textbreite(1, 24, c) + 32;
            flaeche f = { false, V1(S_TUERKIS, .08f), S_TUERKIS, .7f, .7f, 1, 0, 0 }; flaeche_zeichnen(x, cy - 23, cw, 46, 23, &f);
            text(x + 16, gl11(cy - 23, 46, 24), 1, 24, S_TUERKIS, c);
        }
        const char *nt = netz == 0 ? T("Internet wird geprüft …", "Checking internet …") : offline && netz == 1 ? T("Senden ging nicht", "Sending failed") : netz == 1 ? T("Internet verbunden", "Internet connected") : T("Kein Internet", "No internet");
        int nw = textbreite(2, 24, nt) + 32 + 22, nx = BREITE - R11_X - nw;
        uint32_t nf = netz == 1 && !offline ? S_GRUEN : S_GRAU;
        flaeche f = { false, V1(netz == 1 && !offline ? S_GRUEN : 0xFFFFFF, .06f), netz == 1 && !offline ? S_GRUEN_R : 0x3B4A63, 1, 1, 1, 0, 0 }; flaeche_zeichnen(nx, cy - 23, nw, 46, 23, &f);
        kreis(nx + 22, cy, 6, nf); text(nx + 38, gl11(cy - 23, 46, 24), 2, 24, netz == 1 && !offline ? S_GRUEN : S_TEXT2, nt);
    }
    int y0 = R11_O + 50 + 20, unten = FUSS11_Y + 44, lw = 1094, lx = R11_X, rx = lx + lw + 24, rw = BREITE - R11_X - rx;
    karte11(lx, y0, lw, unten - y0, 20);
    const char *aktt = RM.aktion == 0 ? T("zurück", "back") : neustart ? T("neu starten", "restart") : T("beenden", "quit");
    if (!offline) {
        /* 6 / 6b: Hat alles geklappt? */
        bool geloescht = r.s == 2;
        const char *si_t = NULL, *si_s = NULL, *si_j = NULL, *si_e = NULL, *si_fk = NULL, *si_fv = NULL;
        bool si = rm_si_texte(&si_t, &si_s, &si_j, &si_e, &si_fk, &si_fv);   /* NEU 2.0: nach Sichern / Zurückholen */
        if (si) { geloescht = false; komplett = false; }
        text_passend(lx + 40, y0 + 40 + 50, 3, 56, 36, S_TEXT_W, si ? si_t : !geloescht ? T("Wie läuft PS5 Cleanup bei dir?", "How is PS5 Cleanup doing for you?") : komplett ? T("Ist die PS5 jetzt sauber?", "Is the PS5 clean now?") : T("Hat alles geklappt?", "Did everything work?"), lw - 80);
        const char *sz = si ? si_s : !geloescht ? T("Bis jetzt wurde nichts gelöscht.", "Nothing has been deleted so far.") : komplett ? VERB(fa, T("Du hast die interne SSD", "You cleaned the internal SSD"), A.leeren_m2 ? T(" und die M.2-SSD", " and the M.2 SSD") : "", T(" komplett bereinigt.", " completely."))
                                  : rm_satz_selbst(&r);
        sz = VERB(fa, sz, T(" Deine Rückmeldung zeigt, wie PS5 Cleanup auf anderen Konsolen läuft – auch wenn alles gut ging.", " Your feedback shows how PS5 Cleanup runs on other consoles – even if everything went well."));
        zeilen z = umbrechen(0, 28, sz, lw - 80); if (z.n > 3) z.n = 3;
        for (int i = 0; i < z.n; i++) text(lx + 40, y0 + 40 + 50 + 40 + 30 + i * 42, 0, 28, S_TEXT2, z.z[i]);
        int cy = y0 + 264, cw = (lw - 80 - 18) / 2, chh = 200;
        if (!geloescht) komplett = false;
        wahl_karte(lx + 40, cy, cw, chh, RM.wertung == 0, RM.fokus == 0, false, komplett ? T("Ja, alles sauber", "Yes, all clean") : T("Ja, alles gut", "Yes, all good"),
                   si ? si_j : komplett ? T("Auf den gewählten Laufwerken ist alles weg", "Everything on the chosen drives is gone") : T("Alles Ausgewählte ist weg", "Everything selected is gone"));
        wahl_karte(lx + 40 + cw + 18, cy, cw, chh, RM.wertung == 1, RM.fokus == 1, true, komplett ? T("Nein, etwas ist noch da", "No, something is still there") : T("Nein, etwas hat nicht geklappt", "No, something did not work"),
                   T("Das Protokoll wird mitgeschickt", "The log is sent along"));
        /* NEU 1.3 (21.11.2026): bei "Nein" ein Tipp, was nicht geklappt hat (freiwillig) - darunter das Textfeld */
        int ty = cy + chh + 24, th = 98;
        if (RM.wertung == 1) {
            int gh = 64, gw = (lw - 80 - 3 * 12) / 4;
            for (int i = 0; i < 4; i++) {
                int gx = lx + 40 + i * (gw + 12); bool an = RM.grund == i + 1, fk = RM.fokus == 5 && RM.gfokus == i;
                if (fk) fokus11(gx, ty, gw, gh, 32, 2);
                else if (an) { flaeche f = F_FOKUS11(1); flaeche_zeichnen(gx, ty, gw, gh, 32, &f); }
                else { flaeche f = F_FELD11(); flaeche_zeichnen(gx, ty, gw, gh, 32, &f); }
                int gs = 24; while (gs > 18 && textbreite(2, gs, rm_grund_name(i + 1)) > gw - 24) gs--;   /* PS5-Test 21.11.2026: ganz lesbar statt "…" */
                text_mitte(gx + gw / 2, ty + gh / 2 + 9, 2, gs, an || fk ? S_TEXT_W : S_TEXT2, kuerzen_still(2, gs, rm_grund_name(i + 1), gw - 24));
            }
            ty += gh + 16;
        }
        /* Textfeld */
        if (RM.fokus == 2) fokus11(lx + 40, ty, lw - 80, th, 16, 2);
        else { flaeche f = { false, V1(0xFFFFFF, .035f), 0xFFFFFF, .18f, .18f, 1, 0, 0 }; flaeche_zeichnen(lx + 40, ty, lw - 80, th, 16, &f); }
        symbol(SYM_DOKUMENT, lx + 40 + 24, ty + th / 2 - 15, 30, S_TEXT2);
        if (RM.text[0]) { text_passend(lx + 40 + 74, ty + 42, 1, 28, 22, S_TEXT_W, RM.text, lw - 80 - 98); text(lx + 40 + 74, ty + 76, 0, 24, S_GRAU, T("✕ ändert den Text", "✕ changes the text")); }
        else { text(lx + 40 + 74, ty + 42, 1, 28, S_TEXT_W, T("Kurz etwas dazuschreiben", "Add a short note")); text(lx + 40 + 74, ty + 76, 0, 24, S_GRAU, tastatur_offen ? T("Tastatur ist offen …", "Keyboard is open …") : T("freiwillig · bis 200 Zeichen · ✕ öffnet die Tastatur der PS5", "optional · up to 200 characters · ✕ opens the PS5 keyboard")); }
        /* Hinweis und Knöpfe */
        const char *hw = RM.aktion == 0 ? (RM.nach ? T("Danach geht es zurück zur Startseite.", "Afterwards you return to the start page.") : T("Danach geht es zurück zum Ergebnis.", "Afterwards you return to the result."))
                       : neustart ? T("Du hast „Neu starten“ gewählt – die PS5 startet danach neu, mit oder ohne Rückmeldung.", "You chose \"Restart\" – the PS5 restarts afterwards, with or without feedback.")
                                  : T("Du hast „Beenden“ gewählt – PS5 Cleanup beendet sich danach, mit oder ohne Rückmeldung.", "You chose \"Quit\" – PS5 Cleanup quits afterwards, with or without feedback.");
        int by = unten - 40 - 76;
        symbol(SYM_INFO, lx + 40, by - 70, 28, S_GRAU2);
        { zeilen hz = umbrechen(0, 26, hw, lw - 80 - 46); for (int i = 0; i < hz.n && i < 2; i++) text(lx + 40 + 46, by - 70 + 22 + i * 32, 0, 26, S_TEXT2, hz.z[i]); }
        int b1 = (lw - 80 - 18) * 47 / 100, b2 = lw - 80 - 18 - b1;
        /* NEU 1.1 (PS5-Test 15.11.2026): Blau folgt dem Fokus (steht er oben, ist "Senden" blau) */
        knopf_breit(lx + 40, by, b1, 76, RM.fokus == 3, RM.fokus == 3, KN_X,   /* 1.4: blau nur, wenn ✕ ihn auslöst */ VERB(fa, T("Senden und ", "Send and "), aktt));
        knopf_breit(lx + 40 + b1 + 18, by, b2, 76, RM.fokus == 4, RM.fokus == 4, KN_O, VERB(fa, T("Ohne Rückmeldung ", "Without feedback: "), aktt));
    } else {
        /* 6a: ohne Internet - QR-Code fürs Handy */
        text_passend(lx + 40, y0 + 40 + 50, 3, 56, 36, S_TEXT_W, T("Rückmeldung per Handy", "Feedback via phone"), lw - 80);
        const char *sz = RM.offline && netz == 1 ? T("Direkt senden hat gerade nicht geklappt. Deine Rückmeldung geht trotzdem – über dein Handy.", "Sending directly did not work just now. Your feedback still works – via your phone.")
                                                 : T("Die PS5 ist gerade nicht mit dem Internet verbunden. Deine Rückmeldung geht trotzdem – über dein Handy.", "The PS5 is not connected to the internet right now. Your feedback still works – via your phone.");
        zeilen z = umbrechen(0, 28, sz, lw - 80); for (int i = 0; i < z.n && i < 3; i++) text(lx + 40, y0 + 40 + 50 + 40 + 30 + i * 42, 0, 28, S_TEXT2, z.z[i]);
        int qn = rueckmeldung_qr(&r), qy = y0 + 300, qs = 340;
        if (qn > 0) { int m = qs / (qn + 8); if (m < 3) m = 3; int s = m * (qn + 8); rund(lx + 120, qy + (qs - s) / 2 - 10, s + 20, s + 20, 18, 0xFFFFFF); qr_malen(lx + 130, qy + (qs - s) / 2, qn, m); }
        int sx = lx + 120 + qs + 60, sw = lx + lw - 40 - sx, yy = qy + 10;
        text(sx, yy + 30, 3, 32, S_TEXT_W, T("So geht es", "How it works")); yy += 64;
        const char *st[3] = { T("1. Code mit dem Handy scannen", "1. Scan the code with your phone"), T("2. „Hat geklappt“ oder „Hat nicht geklappt“ tippen", "2. Tap \"Worked\" or \"Did not work\""), T("3. Senden – erst dann geht etwas raus", "3. Send – only then is anything sent") };
        for (int i = 0; i < 3; i++) { zeilen q = umbrechen(0, 28, st[i], sw); for (int j = 0; j < q.n && j < 2; j++) text(sx, yy + 30 + j * 38, 0, 28, S_TEXT, q.z[j]); yy += q.n * 38 + 16; }
        { zeilen q = umbrechen(0, 24, neustart ? T("Das Protokoll ist zu groß für den Code – es bleibt auf dem USB-Laufwerk. Freiwillig – du kannst auch einfach neu starten.", "The log is too big for the code – it stays on the USB drive. Optional – you can simply restart.") : T("Das Protokoll ist zu groß für den Code – es bleibt auf dem USB-Laufwerk. Freiwillig – du kannst auch einfach weitermachen.", "The log is too big for the code – it stays on the USB drive. Optional – you can simply carry on."), sw);
          for (int j = 0; j < q.n && j < 4; j++) text(sx, yy + 26 + j * 30, 0, 24, S_GRAU, q.z[j]); }
        int by = unten - 40 - 76;
        knopf_breit(lx + 40, by, lw - 80, 76, true, true, KN_X, RM.aktion == 0 ? T("Zurück", "Back") : neustart ? T("Neu starten", "Restart") : T("Beenden", "Quit"));
    }
    /* rechts: Das wird gesendet / Das steckt im QR-Code */
    {
        const char *k[14], *v[14]; int n = 0;   /* Codex-Prüfung 339 (P1): bis zu 11 Zeilen (Alles bereinigen, online, mit Text); NEU 1.3: 12 mit Hintergrund */
        const char *reihe = kern_modell_name(K, "PS5");
        k[n] = T("Konsole", "Console"); v[n++] = rm_konsole_text(reihe, r.modell);
        k[n] = "Firmware"; v[n++] = VERB(fa, r.fw[0] ? r.fw : T("unbekannt", "unknown"), r.sl[0] ? T(" · Sprache ", " · language ") : "", r.sl);   /* NEU 1.4: Systemsprache */
        k[n] = "PS5 Cleanup"; v[n++] = VERB(fa, "Version ", VERSION_NUMMER, " · ", rm_bt_text(r.bt[0]));   /* NEU 1.4: Bedienung */
        k[n] = T("Art", "Type"); v[n++] = rm_art_text(komplett);
        if (komplett) { k[n] = T("Laufwerke", "Drives"); v[n++] = VERB(fa, T("Interne SSD", "Internal SSD"), A.leeren_m2 ? ", M.2-SSD" : "", A.leeren_usb ? T(", erweiterter Speicher", ", extended storage") : ""); }
        {   const char *si_t = NULL, *si_s = NULL, *si_j = NULL, *si_e = NULL, *si_fk = NULL, *si_fv = NULL;   /* NEU 2.0: nach Sichern / Zurückholen */
            if (rm_si_texte(&si_t, &si_s, &si_j, &si_e, &si_fk, &si_fv)) { k[n] = T("Ergebnis", "Result"); v[n++] = si_e; if (si_fk) { k[n] = si_fk; v[n++] = si_fv; } }
            else { k[n] = T("Ergebnis", "Result"); v[n++] = a_fmt(fa, T("%d gelöscht · %d Fehler", "%d deleted · %d errors"), rm_geloescht(&r), r.f);
                   k[n] = T("Freigeräumt", "Freed"); v[n++] = groesse_von(fa, A.rm_frei.Bytes, A.rm_frei.Gekappt); } }
        k[n] = T("Nachschauen", "Scan"); v[n++] = dauer_text(r.t);   /* 1.3 (da_Chris86 21.11.2026): es ist die Dauer des Nachschauens, nicht des Löschens */
        if (!offline) { k[n] = T("Protokoll", "Log"); v[n++] = VERB(fa, T("mit Spiel-/App-Namen · ", "with game/app names · "), kern_groesse_text(fa, (long long)RM.prot_bytes)); }   /* ehrlich: das bereinigte Protokoll nennt Spiele und Apps */
        if (!offline) { k[n] = T("Deine Antwort", "Your answer"); v[n++] = RM.wertung ? (RM.grund ? VERB(fa, T("Nein · ", "No · "), rm_grund_name(RM.grund)) : komplett ? T("Nein, etwas ist noch da", "No, something is still there") : T("Nein, etwas hat nicht geklappt", "No, something did not work")) : (komplett ? T("Ja, alles sauber", "Yes, all clean") : T("Ja, alles gut", "Yes, all good")); }
        if (!offline && RM.text[0]) { k[n] = T("Dein Text", "Your note"); v[n++] = text_geschwaerzt(fa, RM.text); }
        if (!offline && r.hg[0]) { k[n] = T("Im Hintergrund", "In background"); v[n++] = r_r(fa, r.hg, ",", ", "); }   /* NEU 1.3: Namen der laufenden Programme */
        int zh = n > 11 ? 52 : 56;   /* NEU 1.3: mit 12 Zeilen etwas enger, damit alles auf den Schirm passt */
        /* NEU 1.3 (PS5-Test da_Chris86 21.11.2026: die Namen der Hintergrundprogramme waren hinten mit "…" abgeschnitten): die letzte Zeile
         * "Im Hintergrund" bricht auf bis zu drei Zeilen um, die Karte wächst mit */
        bool hg_zeile = !offline && r.hg[0]; passend hgp = {0}; int hg_mehr = 0;
        if (hg_zeile) { hgp = einpassen(2, 26, 22, 20, v[n - 1], rw - 64 - 246, 3); hg_mehr = hgp.z.n > 1 ? (hgp.z.n - 1) * (hgp.gr + 6) : 0; }
        int h = 28 + 34 + n * zh + 12 + hg_mehr;
        karte11(rx, y0, rw, h, 20);
        text_gesperrt(rx + 32, y0 + 28 + 24, 1, 24, S_GRAU2, offline ? T("DAS STECKT IM QR-CODE", "WHAT THE QR CODE HOLDS") : T("DAS WIRD GESENDET", "THIS WILL BE SENT"), .14f);
        for (int i = 0; i < n; i++) {
            int yy = y0 + 28 + 34 + i * zh;
            text(rx + 32, yy + 38, 0, 26, S_GRAU, k[i]);
            if (hg_zeile && i == n - 1 && hgp.z.n > 1) { for (int q = 0; q < hgp.z.n && q < 3; q++) text(rx + 32 + 246, yy + 38 + q * (hgp.gr + 6), 2, hgp.gr, S_TEXT_W, hgp.z.z[q]); continue; }
            text_passend(rx + 32 + 246, yy + 38, 2, 26, 20, S_TEXT_W, v[i], rw - 64 - 246);
            rechteck(rx + 32, yy + 55, rw - 64, 1, 0x1E2A3A);
        }
        int gy = y0 + h + 24, gh = 140;
        gruen11(rx, gy, rw, gh, 20);
        symbol(SYM_SCHILD_HAKEN, rx + 32, gy + gh / 2 - 15, 30, S_GRUEN);
        text(rx + 32 + 44, gy + 44, 3, 28, S_TEXT_W, T("Nie dabei", "Never included"));
        zeilen z = umbrechen(0, 24, T("Konten, Passwörter, IP- und MAC-Adressen, Seriennummer", "Accounts, passwords, IP and MAC addresses, serial number"), rw - 64 - 44);
        for (int i = 0; i < z.n && i < 2; i++) text(rx + 32 + 44, gy + 80 + i * 30, 0, 24, S_TEXT, z.z[i]);
    }
    /* kurze Rückmeldung nach dem Senden (Entwurf "Gesendet") */
    if (sd == 1 || sd == 2 || sd == 3) {
        abdunkeln();
        int w = 900, h = 150, x = (BREITE - w) / 2, y = (HOEHE - h) / 2;
        if (sd == 3) gold11(x, y, w, h, 22, 2); else if (sd == 2) gruen11(x, y, w, h, 22); else karte11(x, y, w, h, 22);
        int cx = x + 36 + 38, cy = y + h / 2;
        if (sd == 2) { kreis(cx, cy, 38, S_GRUEN); symbol(SYM_HAKEN, cx - 20, cy - 20, 40, 0x06261C); }
        else if (sd == 3) { ring(cx, cy, 36, 3, S_GOLD); text_mitte(cx, cy + 14, 3, 40, S_GOLD, "!"); }
        else { ring(cx, cy, 30, 5, 0x2A3644); ring_teil(cx, cy, 30, 5, (float)(SDL_GetTicks() % 1200) / 1200.f, S_TUERKIS); lauf_aktiv = true; }
        const char *t1 = sd == 2 ? rm_gesendet_text() : sd == 3 ? T("Senden hat nicht geklappt", "Sending did not work") : T("Wird gesendet …", "Sending …");
        const char *t2 = sd == 2 ? (RM.aktion == 2 || neustart ? T("Die PS5 startet in 3 Sekunden neu …", "The PS5 restarts in 3 seconds …") : RM.aktion == 1 ? T("PS5 Cleanup beendet sich gleich …", "PS5 Cleanup quits in a moment …") : T("Gleich geht es zurück.", "Returning in a moment."))
                       : sd == 3 ? T("Kein Problem – gleich erscheint der QR-Code fürs Handy.", "No problem – the QR code for your phone appears in a moment.") : T("Bitte kurz warten.", "Please wait a moment.");
        text(cx + 38 + 28, cy - 6, 3, 34, S_TEXT_W, t1);
        text_passend(cx + 38 + 28, cy + 32, 0, 26, 22, S_TEXT2, t2, x + w - 36 - (cx + 38 + 28));
        if (sd != 1) lauf_aktiv = true;
    }
}
static void taste_rueckmeldung(int t)
{
    int sd = __atomic_load_n(&RM.senden, __ATOMIC_ACQUIRE), netz = __atomic_load_n(&RM.netz, __ATOMIC_ACQUIRE);
    if (sd) return;   /* während des Sendens und der kurzen Meldung nichts */
    bool offline = RM.offline || netz == 2;
    if (offline) { if (t == T_X || t == T_KREIS) rm_aktion_ausfuehren(); return; }
    switch (t) {
    /* NEU 1.3: Fokus 5 = Zeile mit den Gründen (nur bei "Nein") */
    case T_HOCH: RM.fokus = RM.fokus == 5 ? RM.wertung : (RM.fokus == 3 || RM.fokus == 4) ? 2 : RM.fokus == 2 ? (RM.wertung == 1 ? 5 : RM.wertung) : RM.fokus; break;
    case T_RUNTER: RM.fokus = RM.fokus <= 1 ? (RM.wertung == 1 ? 5 : 2) : RM.fokus == 5 ? 2 : RM.fokus == 2 ? 3 : RM.fokus; break;
    case T_LINKS: if (RM.fokus == 1) RM.fokus = 0; else if (RM.fokus == 4) RM.fokus = 3; else if (RM.fokus == 5 && RM.gfokus > 0) RM.gfokus--; break;
    case T_RECHTS: if (RM.fokus == 0) RM.fokus = 1; else if (RM.fokus == 3) RM.fokus = 4; else if (RM.fokus == 5 && RM.gfokus < 3) RM.gfokus++; break;
    case T_X:
        /* 1.4 (da_Chris86 25.11.2026: "warum kann ich Senden und Beenden nicht abschließen?"): nach der Wahl springt die Auswahl weiter -
         * bei "Ja" und nach einem Grund auf "Senden", bei "Nein" auf die Gründe. Bisher blieb sie stehen, ✕ wechselte unsichtbar weiter den Grund */
        if (RM.fokus <= 1) { RM.wertung = RM.fokus; RM.fokus = RM.wertung == 1 ? 5 : 3; RM.prot_bytes = strlen(protokoll_bereinigt(fa, RM_PROT_MAX, RM.wertung == 1)); }
        else if (RM.fokus == 5) { if (RM.wertung == 1) { RM.grund = RM.grund == RM.gfokus + 1 ? 0 : RM.gfokus + 1; if (RM.grund) RM.fokus = 3; } }
        else if (RM.fokus == 2) { tastatur_auf(); RM.tippt = true; }
        else if (RM.fokus == 3) {
            if (netz == 0) { kurz(T("Einen Moment – das Internet wird noch geprüft.", "One moment – the internet is still being checked.")); break; }
            rm_senden();
        }
        else rm_aktion_ausfuehren();
        break;
    case T_KREIS: rm_aktion_ausfuehren(); break;
    default: break;
    }
}
/* ---------------------------------------------------------------- Fertig (5) und Nicht alles gelöscht (5b) */
static bool fertig_fehler(void)
{
    bool ok; pthread_mutex_lock(&G.m); ok = G.f_ok; pthread_mutex_unlock(&G.m);
    int nf = 0; pthread_mutex_lock(&erg_m); for (int i = 0; i < erg_n; i++) if (erg[i].zustand >= 2) nf++; pthread_mutex_unlock(&erg_m);
    return !ok || nf > 0;
}
static bool nochmal_warten;                    /* "Noch einmal versuchen": nach dem Nachschauen die übrigen anhaken */
static char **nochmal_namen; static int nochmal_n;
/* NEU 1.8 (Befunde I6/I7, Vergleich Browser/Fernseher 09.12.2026): Ergebnis - der Grund bei "nicht gelöscht"/"unverändert" in zwei Zeilen
 * (vorher eine Zeile, der wichtige Teil abgeschnitten); "und n weitere" sagt, wie viele davon nicht gelöscht sind (vorher alle "erledigt") */
static void erg_grund_zeile(int tx, int cy, int tb, const char *name, const char *grund, int gz)   /* gz: Zeilen für den Grund (2-4) */
{
    int v = (gz - 2) * 11;   /* NEU 1.8 (13.12.2026): bei mehr Zeilen Name und Grund gemeinsam mittig */
    text_passend(tx, cy - 14 - v, 1, 28, 22, S_TEXT_W, kuerzen_still(1, 22, name, tb), tb);   /* 30.12.2026: lange Namen erst kleiner, dann gekürzt ("Grand Theft Auto V, nicht mehr auf der Konsole · Spielstä…") */
    zeilen z = umbrechen(0, 20, grund, tb);
    for (int q = 0; q < z.n && q < gz; q++) text(tx, cy + 12 - v + q * 22, 0, 20, S_GRAU, q == gz - 1 && z.n > gz ? kuerzen_still(0, 20, zeilen_rest(&z, q), tb) : z.z[q]);
}
/* NEU 1.8 (13.12.2026): wie viele Zeilen der längste Grund braucht (2-4) - Breite wie in der Liste (Statuswort rechts) */
static int erg_grund_zeilen(int lx, int lw, int zustand, const char *grund)
{
    if (zustand < 2 || !grund || !grund[0]) return 2;
    const char *st = zustand == 2 ? T("nicht gelöscht", "not deleted") : zustand == 3 ? T("unverändert", "unchanged") : T("geschützt", "protected");
    int tb = (lx + lw - 32 - 20 - textbreite(1, 26, st)) - 20 - (lx + 32 + 16 + 48 + 16);
    int n = umbrechen(0, 20, grund, tb).n; return n < 2 ? 2 : n > 4 ? 4 : n;
}
static const char *erg_rest_text(int rest, int nf)
{
    return nf ? a_fmt(fa, T("und %d weitere – davon %d nicht gelöscht, Näheres im Protokoll", "and %d more – %d of them not deleted, details in the log"), rest, nf)
              : a_fmt(fa, T("und %d weitere erledigt", "and %d more done"), rest);
}
static void schirm_fertig(void)
{
    if (RM.offen) { schirm_rueckmeldung(); if (RM.offen) return; }
    hintergrund11();
    seite11_titel = fertig_fehler() ? T("Ergebnis", "Result") : "";
    kopf_neu(4, NULL);
    bilder_neu = 0;
    pthread_mutex_lock(&G.m);
    const char *kopf = a_kopie(fa, G.f_kopf ? G.f_kopf : ""), *frei = a_kopie(fa, G.f_frei ? G.f_frei : ""), *sm = a_kopie(fa, G.f_sm ? G.f_sm : "");
    pthread_mutex_unlock(&G.m);
    (void)frei;
    bool sim = K->simulation, fehler = fertig_fehler();
    pthread_mutex_lock(&erg_m);
    int en = erg_n, nf = 0; erg_zeile *ez = a_hole(fa, sizeof(erg_zeile) * (size_t)(en + 1));
    { int *ix = erg_folge(fa); for (int i = 0; i < en; i++) { ez[i] = erg[ix[i]]; if (ez[i].zustand >= 2) nf++; } }   /* NEU 1.4: größte zuerst */
    pthread_mutex_unlock(&erg_m);
    /* oben: großer Haken bzw. Ausrufezeichen, Überschrift */
    {
        int cx = R11_X + 75, cy = R11_O + 50 + 20 + 75;
        uint32_t f = fehler ? S_GOLD : S_GRUEN;
        leuchten(cx - 75, cy - 75, 150, 150, 75, 40, f, .45f); kreis(cx, cy, 75, f);
        if (fehler) text_mitte(cx, cy + 30, 3, 84, 0x241A05, "!"); else symbol(SYM_HAKEN, cx - 42, cy - 42, 84, 0x0D1119);
        const char *gt = groesse_von(fa, A.rm_frei.Bytes, A.rm_frei.Gekappt);
        const char *ti = fehler ? (nf == 1 ? T("Eins ist noch nicht weg.", "One thing is not gone yet.") : nf > 1 ? a_fmt(fa, T("%d sind noch nicht weg.", "%d are not gone yet."), nf) : T("Nicht alles hat geklappt.", "Not everything worked."))
                            : sim ? T("Simulation fertig.", "Simulation done.") : T("Alles gelöscht.", "All deleted.");
        int tx = R11_X + 150 + 40;
        const char *s1 = fehler ? T("Alles andere ist gelöscht · ", "Everything else is deleted · ") : "";
        const char *s3 = fehler ? T(" freigeräumt", " freed") : sim ? T(" würden frei · es wurde nichts gelöscht", " would be freed · nothing was deleted") : T(" freigeräumt · nichts ist übrig geblieben", " freed · nothing is left over");
        /* NEU 1.4 (PS5-Test 25.11.2026 21:40: angehalten, bevor etwas gelöscht war - da stand "Alles andere ist gelöscht · 0 Byte freigeräumt") */
        if (fehler && nf > 0 && nf >= en) { s1 = T("Es wurde nichts gelöscht.", "Nothing was deleted."); gt = ""; s3 = ""; }
        if (auftrag_jetzt == AUF_DEINST) { ti = deinst_titel(fehler, sim); s1 = ""; gt = ""; s3 = deinst_satz(fehler, sim); }   /* NEU 1.4 */
        text_passend(tx, cy + 4, 3, 72, 44, S_TEXT_W, ti, BREITE - R11_X - tx);
        int x = tx; text(x, cy + 56, 0, 30, S_TEXT2, s1); x += textbreite(0, 30, s1);
        text(x, cy + 56, 1, 30, fehler ? S_TEXT_W : S_GRUEN, gt); x += textbreite(1, 30, gt);
        text_passend(x, cy + 56, 0, 30, 22, S_TEXT2, s3, BREITE - R11_X - x);
    }
    int y0 = R11_O + 50 + 20 + 150 + 30, unten = FUSS11_Y - 20, kw = fehler ? 560 : 520, lx = R11_X, rx = BREITE - R11_X - kw, lw = rx - 24 - lx;
    /* links: Ergebnis */
    karte11_ruhig(lx, y0, lw, unten - y0, 20);   /* NEU 1.4: ruhiger Hintergrund für den Text */
    text_gesperrt(lx + 32, y0 + 24 + 24, 1, 24, S_GRAU2, T("ERGEBNIS", "RESULT"), .14f);
    const char *wo = protokoll_wo(), *rt = kern_rest_text(K, fa);
    b_hinweis hw[6]; int nh = 0;
    if (__atomic_load_n(&prot_schreibfehler, __ATOMIC_ACQUIRE)) hw[nh++] = (b_hinweis){ T("Das Protokoll konnte nicht vollständig gespeichert werden (Speicher voll oder USB-Laufwerk entfernt). Vollständig siehst du es mit der Options-Taste.", "The log could not be saved completely (storage full or USB drive removed). View it in full with the Options button."), N_GELB, SYM_INFO };   /* Prüfung 627 */
    else hw[nh++] = (b_hinweis){ wo[0] ? VERB(fa, T("Das Protokoll liegt ", "The log is "), wo, ".") : T("Das Protokoll siehst du mit der Options-Taste.", "View the log with the Options button."), N_GRAU, SYM_INFO };
    { const char *nl = strchr(kopf, '\n'); if (nl && nl[1]) hw[nh++] = (b_hinweis){ nl + 1, N_GRAU, SYM_INFO }; }
    if (sm[0]) hw[nh++] = (b_hinweis){ sm, N_GELB, SYM_INFO };
    if (rt[0]) hw[nh++] = (b_hinweis){ rt, fehler ? N_GELB : N_GRAU, fehler ? SYM_WARNUNG : SYM_INFO };
    int hinh = hinweise_zeichnen(0, 0, lw - 64 - 12, hw, nh, false); if (hinh > 190) hinh = 190;
    int ly = y0 + 24 + 24 + 22, lu = unten - 24 - hinh - 18, zh = 84;
    hinweise_box(lx + 32 + 4, unten - 24 - hinh, lw - 64 - 12, hinh, hw, nh);
    /* NEU 1.8 (da_Chris86 13.12.2026: "abgeschnitten und zu lau erklärt"): der Grund ganz lesbar - bis 4 Zeilen, alle Zeilen der Liste gleich hoch */
    int gz = 2; for (int i = 0; i < en && i < 16; i++) { int n = erg_grund_zeilen(lx, lw, ez[i].zustand, ez[i].grund); if (n > gz) gz = n; }
    zh = 84 + (gz - 2) * 22;
    int platz = (lu - ly + 8) / (zh + 8), zeig = en < platz ? en : (platz > 1 ? platz - 1 : 0);
    if (en == 0 && auftrag_jetzt == AUF_DEINST && !fehler) deinst_zeilen11(lx + 32, ly, lw - 64, lu - ly);   /* NEU 1.4 */
    else if (en == 0) text(lx + 32, ly + 40, 0, 26, S_GRAU, auftrag_jetzt == AUF_DEINST ? deinst_leer() : sim ? T("In der Simulation wurde nichts gelöscht.", "Nothing was deleted in the simulation.") : T("Es wurde nichts gelöscht.", "Nothing was deleted."));
    for (int i = 0; i < zeig; i++) {
        const erg_zeile *e = &ez[i]; int yy = ly + i * (zh + 8), cy = yy + zh / 2;
        bool fz = e->zustand >= 2;
        if (fz) { flaeche f = { false, V1(0x1A1608, .9f), S_GOLD, 1, 1, 2, 0, 0 }; flaeche_zeichnen(lx + 32, yy, lw - 64, zh, 14, &f); }
        else { flaeche f = { false, V1(0xFFFFFF, .045f), 0, 0, 0, 0, 0, 0 }; flaeche_zeichnen(lx + 32, yy, lw - 64, zh, 14, &f); }
        const char *n1 = e->name, *n2 = e->teil;
        { SDL_Surface *eb = e->bild[0] ? kachelbild_id(e->bild, 76) : NULL;   /* NEU 1.3: das vorher geladene Bild der Kachel */
          if (eb) surf_rund(eb, lx + 32 + 16, cy - 24, 48, 48, 11); else if (!erg_aufn_symbol(e->bild, e->video, lx + 32 + 16, cy - 24, 48)) bild_kachel11(lx + 32 + 16, cy - 24, 48, 11, NULL, e->kat, n1, 1.f); }
        const char *st = e->zustand == 2 ? T("nicht gelöscht", "not deleted") : e->zustand == 3 ? T("unverändert", "unchanged") : e->zustand == 4 ? T("geschützt", "protected")
                       : sim ? T("geprüft", "checked") : T("gelöscht", "deleted");
        uint32_t sf = e->zustand == 2 || e->zustand == 4 ? S_GOLD : e->zustand == 3 ? S_GRAU : S_GRUEN;
        int sw = textbreite(1, 26, st) + (e->zustand <= 1 ? 36 : 0), sx = lx + lw - 32 - 20 - sw;
        if (e->zustand <= 1) symbol(SYM_HAKEN, sx, cy - 14, 28, sf);
        text(sx + (e->zustand <= 1 ? 36 : 0), cy + 9, 1, 26, sf, st);
        int tx = lx + 32 + 16 + 48 + 16, tb = sx - 20 - tx;
        const char *unter = VERB(fa, n2, n2[0] && e->hat_b ? " · " : "", e->hat_b ? groesse_von(fa, e->b, false) : "");
        /* NEU 1.8 (PS5-Test 13.12.2026: dreimal "DRIVECLUB" ohne Unterschied): mit Grund steht der Teil (Spiel, Update, ...) beim Namen */
        if (e->zustand >= 2 && e->grund[0]) erg_grund_zeile(tx, cy, tb, n2[0] ? VERB(fa, n1, " · ", n2) : n1, e->grund, gz);   /* NEU 1.8 (Befund I6): der Grund in zwei Zeilen */
        else {
            n1 = lz_name_kurz(n1, &unter, tb);   /* F-074 */
            text_passend(tx, cy - (unter[0] ? 4 : -10), 1, 28, 22, S_TEXT_W, kuerzen_still(1, 22, n1, tb), tb);
            if (unter[0]) text_passend(tx, cy + 28, 0, 24, 18, S_GRAU, unter, tb);
        }
    }
    if (zeig < en) { int rf = 0; for (int i = zeig; i < en; i++) if (ez[i].zustand >= 2) rf++;
                     text(lx + 32 + 16, ly + zeig * (zh + 8) + 30, 0, 24, rf ? S_GOLD_T : S_GRAU, erg_rest_text(en - zeig, rf)); }
    /* rechts */
    if (!fehler && auftrag_jetzt == AUF_DEINST) deinst_info11(rx, y0, kw, 220);   /* NEU 1.4 */
    if (!fehler) {
        int h = 220; if (auftrag_jetzt != AUF_DEINST) karte11(rx, y0, kw, h, 20);
        int cx = rx + 24 + 32; if (auftrag_jetzt != AUF_DEINST) { ring(cx, y0 + h / 2, 31, 2, S_GRAU3); symbol(SYM_DOKUMENT, cx - 18, y0 + h / 2 - 18, 36, S_SYM); }
        int tx = cx + 32 + 24, tb = rx + kw - 24 - tx;
        /* 1.5 (PS5-Test 03.12.2026, Portugiesisch): Überschrift lief über den Kartenrand, der Text brauchte 5 Zeilen und wurde abgeschnitten -
         * beides wird jetzt eingepasst (kleiner, höchstens 4 Zeilen) */
        if (auftrag_jetzt != AUF_DEINST) text_passend(tx, y0 + 52, 3, 28, 20, S_TEXT_W, T("Danach kurz Rückmeldung", "Then quick feedback"), tb);
        passend z = einpassen(0, 24, 24, 18, (auftrag_jetzt == AUF_DEINST) ? ""
                                   : T("Nach „Neu starten“ oder „Beenden“ fragt PS5 Cleanup kurz nach – Senden mit einem Knopfdruck, freiwillig. Kein Handy nötig.",
                                      "After Restart or Quit, PS5 Cleanup asks briefly – send with one press, optional. No phone needed."), tb, 4);
        for (int i = 0; i < z.z.n && i < 4; i++) text(tx, y0 + 94 + i * (z.gr + 10), 0, z.gr, S_TEXT2, z.z.z[i]);
        int bh = 130, by2 = unten - bh, by1 = by2 - 24 - bh;
        halte_karte_entwurf(rx, by1, kw, bh, -1.f, false, T("PS5 neu starten", "Restart PS5"), sim ? T("Simulation: wird nur angezeigt", "Simulation: only shown") : T("empfohlen – lädt alles frisch", "recommended – loads everything fresh"));
        { flaeche f = F_NEBEN11(); f.d = 2; f.rand = 0x3B4A63; f.rand_oben = f.rand_unten = 1; flaeche_zeichnen(rx, by2, kw, bh, 24, &f); }
        ring(rx + 24 + 26, by2 + bh / 2, 25, 2, S_GRAU); ring(rx + 24 + 26, by2 + bh / 2, 9, 2, S_TEXT2);
        text_passend(rx + 24 + 52 + 24, gl11(by2, bh, 30), 3, 30, 22, S_TEXT_W, neustart_pflicht ? T("Beenden (startet trotzdem neu)", "Quit (restarts anyway)") : T("Beenden", "Quit"), kw - (24 + 52 + 24) - 24);   /* PS5-Test 17:27: lief über den Rand */
        fussknopf kn[2] = { { KN_X, T("Neu starten", "Restart"), false }, { KN_O, T("Beenden", "Quit"), false } };
        fuss_neu(kn, 2);
    } else {
        int h = 230; karte11(rx, y0, kw, h, 20);
        text_gesperrt(rx + 32, y0 + 32 + 22, 1, 24, S_GRAU2, T("WENN ES WIEDER NICHT KLAPPT", "IF IT FAILS AGAIN"), .14f);
        zeilen z = umbrechen(0, 26, VERB(fa, T("PS5 neu starten und PS5 Cleanup noch einmal laufen lassen.", "Restart the PS5 and run PS5 Cleanup again."),
                                         wo[0] ? VERB(fa, T(" Das Protokoll liegt ", " The log is "), wo, ".") : ""), kw - 64);
        for (int i = 0; i < z.n && i < 4; i++) text(rx + 32, y0 + 32 + 22 + 48 + i * 38, 0, 26, S_TEXT, z.z[i]);
        int y2 = y0 + h + 24, h2 = 230; karte11(rx, y2, kw, h2, 20);
        int cx = rx + 24 + 32; ring(cx, y2 + h2 / 2, 31, 2, S_GRAU3); symbol(SYM_DOKUMENT, cx - 18, y2 + h2 / 2 - 18, 36, S_SYM);
        int tx = cx + 32 + 24, tb = rx + kw - 24 - tx;
        text_passend(tx, y2 + 52, 3, 28, 20, S_TEXT_W, T("Fehler melden", "Report a problem"), tb);   /* 1.5: wie oben eingepasst */
        passend z2 = einpassen(0, 24, 24, 18, T("Mit Internet direkt senden, ohne Internet per QR-Code – wie bei der Rückmeldung. Das Protokoll kommt mit, keine persönlichen Daten.",
                                       "With internet, send directly; without internet, via QR code – like the feedback. The log is included, no personal data."), tb, 4);
        for (int i = 0; i < z2.z.n && i < 4; i++) text(tx, y2 + 94 + i * (z2.gr + 10), 0, z2.gr, S_TEXT2, z2.z.z[i]);
        int bh = 130;
        halte_karte_entwurf(rx, unten - bh, kw, bh, -1.f, false, T("Noch einmal versuchen", "Try again"), T("nur das, was übrig ist", "only what is left"));
        fussknopf kn[3] = { { KN_X, T("Noch einmal versuchen", "Try again"), false }, { KN_DREIECK, T("Fehler melden", "Report a problem"), false }, { KN_O, T("Beenden", "Quit"), false } };
        fuss_neu(kn, 3);
    }
}
static void nochmal_versuchen(void)   /* 5b: die Namen merken, beantworten - nach dem Nachschauen anhaken (siehe Hauptschleife) */
{
    for (int i = 0; i < nochmal_n; i++) free(nochmal_namen[i]);
    free(nochmal_namen); nochmal_namen = NULL; nochmal_n = 0;
    pthread_mutex_lock(&erg_m);
    nochmal_namen = calloc((size_t)erg_n + 1, sizeof(char *));
    for (int i = 0; nochmal_namen && i < erg_n; i++) if (erg[i].zustand == 2 || erg[i].zustand == 3) nochmal_namen[nochmal_n++] = strdup(erg[i].schl);   /* nicht der PS4-Schutz (4) */
    pthread_mutex_unlock(&erg_m);
    nochmal_warten = true;
    nach_aktion = 3; A.schluss_ohne_suche = false;
    antworten(false, false);
}
static bool nochmal_war_dabei(void *c, const eintrag *f)
{
    (void)c; const char *z = erg_schluessel(fa, f);
    for (int j = 0; j < nochmal_n; j++) if (!strcmp(z, nochmal_namen[j])) return true;
    return false;
}
static void nochmal_anhaken(void)   /* aus der Hauptschleife, wenn nach "Noch einmal versuchen" fertig nachgeschaut ist */
{
    nochmal_warten = false;
    int n = 0;
    for (int i = 0; i < K->Funde.n; i++) {
        eintrag *f = K->Funde.e[i];
        const char *z = erg_schluessel(fa, f);   /* Codex-Prüfung 339 (P1): am Pfad wiedererkennen, nicht am Anzeigenamen */
        for (int j = 0; j < nochmal_n; j++) if (!strcmp(z, nochmal_namen[j]) && !f->Gesperrt) { if (!f->Wahl) eintrag_umschalten(f); n++; break; }
    }
    ablauf_nochmal_begrenzen(&A, nochmal_war_dabei, NULL);   /* Prüfung 818 P1-1: was bewusst behalten wurde (Ordner, M.2), wird nicht wieder angehakt */
    AUSWAHL_OFFEN = true; fokus_zone = 1; fokus_bereich = 0; AL.k = -1; al_b = 0; al_t = -1; al_py = 0;
    kurz(n == 1 ? T("Der übrige Eintrag ist angehakt – □ löscht ihn noch einmal.", "The remaining entry is ticked – □ deletes it again.")
         : n ? a_fmt(fa, T("%d übrige Einträge sind angehakt – □ löscht sie noch einmal.", "%d remaining entries are ticked – □ deletes them again."), n)
           : T("Nach dem Nachschauen ist nichts mehr davon da.", "After checking again, none of it is left."));
    hinweis_dauer(8000);
}
