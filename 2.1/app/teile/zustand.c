/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.1 - Baustein Oberfläche, Teil von app/app.c: gemeinsamer Zustand Arbeits-Faden und Oberfläche.
 * Wird von app.c eingebunden (#include) - nicht einzeln übersetzen. Aufgeteilt 26.12.2026 ohne Änderung am Code. */
/* =================================================================== gemeinsamer Zustand (Arbeits-Faden <-> Oberfläche) */
typedef enum { D_KEINER, D_WAHL, D_TEXT, D_FERTIG, D_FEHLER } dialogart;
static struct {
    pthread_mutex_t m; pthread_cond_t c;
    dialogart art; char *titel, *text, *sicher, *gef; bool beantwortet, wahl; char eingabe[256]; bool eingabe_ok;
    bool info, info_ok;             /* NEU 1.9: D_FEHLER als Meldung (Sichern & Wiederherstellen) - info_ok = geklappt (blau), sonst gelb */
    bool bestaetigen;               /* NEU 1.0.8 (Codex-Prüfung 76): die Frage ist "Endgültig löschen?" - unter G.m gesetzt, ohne Text lesbar */
    char *f_kopf, *f_frei, *f_sm; bool f_ok;
    char stand[1024]; double prozent; bool unbestimmt;
    char **log; int log_n, log_cap;
    time_t *log_zeit;              /* NEU 1.0.7: Uhrzeit je Zeile (für die Protokoll-Datei) */
    volatile bool beschaeftigt;
    volatile bool neu;
    volatile int dlg_nr;            /* jede neue Frage zählt hoch -> Fokus immer zuerst auf dem sicheren Knopf */
} G = { PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER };

static ablauf A;                     /* (Vorab-Deklaration, steht weiter unten) */
static void rm_loeschen_merken(void);   /* NEU 1.0.7: QR-Rückmeldung (steht weiter unten) */
static char *dup(const char *s) { return strdup(s ? s : ""); }
static void neu_zeichnen(void) { __atomic_store_n(&G.neu, true, __ATOMIC_RELEASE); }   /* Codex-Prüfung 78: kommt auch aus anderen Fäden - atomar */
/* NEU 1.0.8 (Arbeitsplan 4.7): Protokollzeilen, Stand und gezählte Größen kommen aus anderen Fäden, beim Nachschauen und beim Zählen der
 * Größen oft viele pro Sekunde. Bisher wurde für jede gleich neu gezeichnet (bis zu 60 Bilder pro Sekunde, alles über den Prozessor) -
 * jetzt gesammelt, höchstens alle 100 ms. Tasten, neue Fragen und die Liste zeichnen weiter sofort. */
static bool neu_bald;                /* Codex-Prüfung 78: nur atomar lesen und schreiben (mehrere Fäden) */
static void neu_zeichnen_bald(void) { __atomic_store_n(&neu_bald, true, __ATOMIC_RELEASE); }
static Uint32 bild_zeit;             /* wann zuletzt gezeichnet wurde */

/* NEU 1.0.7 (da_Chris86 31.10.2026 19:27/19:28): Protokoll als Datei - Zeile für Zeile (kostet keinen Speicher, bei einem Absturz
 * ist alles bis dahin gesichert - seit 1.7 bis auf die Zeilen, die der Schreibfaden noch nicht geschrieben hat, siehe pz_faden). Seit 02.11.2026 (da_Chris86 15:44/15:45) beginnt die Datei erst direkt vor dem ersten Löschen
 * (protokoll_beginnen): prot_stick_f auf dem USB-Stick, wenn einer steckt, sonst prot_f im Ordner /data/PS5-Cleanup-Logs (bis 1.3 PS5-Cleanup-Protokolle) (nicht mehr im
 * Ordner der eigenen Kachel - der geht bei der Selbstentfernung weg). □ in der Protokoll-Ansicht speichert jederzeit auf den Stick.
 * Nur die echte Fassung schreibt. Alles unter G.m. */
static FILE *prot_f, *prot_stick_f;
/* NEU 1.6 (Prüfung 627, P2): ging eine Zeile beim Löschen oder danach nicht in die Protokoll-Datei (Speicher voll, USB-Laufwerk abgezogen),
 * sagt das Ergebnis nicht mehr "Das Protokoll liegt ...", sondern dass es nicht vollständig gespeichert ist (protokoll_wo, Fertig-Schirm) */
static bool prot_schreibfehler;
/* NEU 2.0 (O6, .24 25.12.2026: gelbe Meldung "nicht vollständig gespeichert", die Datei auf dem Stick war aber vollständig): der erste Grund
 * kommt ins Systemprotokoll (klog), damit der nächste Lauf zeigt, woher die Meldung kommt - sonst unverändert */
static __attribute__((unused)) void prot_fehler_merken(const char *grund)
{
    if (!__atomic_exchange_n(&prot_schreibfehler, true, __ATOMIC_ACQ_REL)) printf("PS5 Cleanup: Protokoll gilt ab jetzt als nicht vollständig - Grund: %s\n", grund);
}
static char prot_intern_pfad[200], prot_stick_pfad[200];
/* NEU 1.0.7 (da_Chris86 31.10.2026 21:50, Punkt 5): Test- und Simulationsfassungen schreiben gar nichts - die schreibenden
 * Teile sind nur in der echten Fassung (KERN_LOESCHEN) eingebaut; sonst gibt es sie nicht einmal im Programm. */
static bool prot_datei_zeile(FILE *f, time_t z, const char *t)   /* false = Zeile nicht sicher in der Datei (Prüfung 627) */
{
#ifdef KERN_LOESCHEN
    struct tm tm; localtime_r(&z, &tm);
    int w = fprintf(f, "%02d:%02d:%02d %s\r\n", tm.tm_hour, tm.tm_min, tm.tm_sec, t ? t : "");
    int fl = fflush(f);
    return w >= 0 && fl == 0 && !ferror(f);
#else
    (void)f; (void)z; (void)t;
    return true;
#endif
}
/* NEU 1.7 (Hänger beim Nachschauen, PS5-Test da_Chris86 08.12.2026 10:32): bis 1.6 schrieb ui_log jede Zeile unter G.m direkt in die
 * Protokoll-Datei (fprintf + fflush). Stockte das Laufwerk (USB-Stick), hielt der schreibende Faden G.m fest - Bildschirm, Abbrechen und
 * Browser-Bedienung warten auf G.m, alles stand (Protokoll endete bei "Schaue nach ...", vom Anlegen der Datei bis "Modell" 23 s statt 1 s).
 * Seit 1.7 legt ui_log die Zeile nur in einen Puffer; ein eigener Faden schreibt sie (wie beim Mitschnitt, Codex 74). Wer die Dateien selbst
 * anfasst (Fundliste, Technische Angaben, Öffnen, Schließen), leert vorher den Puffer und hält prot_io_m - mit Frist (pz_sperren), damit ein
 * hängendes Laufwerk die Oberfläche nicht schon beim Warten auf den Puffer aufhält. Prüfung 639 (P2-1, schon in 1.6 so): diese Stellen schreiben
 * danach selbst unter G.m (Anlegen der Datei, Fundliste, Kopf auf dem Stick, Technische Angaben) - stockt das Laufwerk genau dabei, steht die
 * Oberfläche dort weiter; das betrifft wenige Momente je Lauf, nicht mehr jede Protokollzeile. Bei einem Absturz können die letzten Zeilen
 * im Puffer fehlen (sie liegen dort Millisekunden, P3-6). Sperren: G.m vor pz_m und vor prot_io_m; der Schreibfaden nimmt nie G.m.
 * prot_f / prot_stick_f werden nur geändert, wenn G.m UND prot_io_m gehalten sind; der Schreibfaden liest sie unter prot_io_m. */
#ifdef KERN_LOESCHEN
/* NEU 1.9 (Ruhemodus-Test .102, 13.12.2026 15:47: nach dem Aufwachen schrieb PS5 Cleanup das Protokoll nicht mehr auf den Stick - die PS5
 * hängt ihn im Ruhemodus aus und neu ein): scheitert eine Zeile, dieselbe Datei einmal neu öffnen und weiterschreiben (app/prot_wieder.h).
 * Erst wenn auch das scheitert, gilt das Protokoll als nicht vollständig (prot_schreibfehler, gelber Hinweis wie bisher). */
#include "../prot_wieder.h"
#define PROT_VERMERK TP("(Das Laufwerk war kurz nicht erreichbar, zum Beispiel im Ruhemodus – Datei wieder geöffnet, Zeilen direkt davor können fehlen oder doppelt stehen. Grund: ", \
                        "(The drive was briefly unavailable, for example in rest mode – file reopened, lines just before may be missing or appear twice. Reason: ")
/* eine Zeile wie prot_datei_zeile; scheitert sie, die Datei einmal neu öffnen, Vermerk samt Grund, Zeile noch einmal (Aufrufer hält prot_io_m
 * bzw. es gibt keinen Schreibfaden) */
static bool prot_zeile_sicher(FILE *f, const char *pfad, time_t z, const char *t)
{
    errno = 0;
    if (prot_datei_zeile(f, z, t)) return true;
    int grund = errno ? errno : EIO;
    if (prot_wieder_oeffnen(f, pfad) != 0) return false;
    if (fprintf(f, "\r\n%s%s)\r\n", PROT_VERMERK, strerror(grund)) < 0) return false;   /* Prüfung 674 P3-3: eigene Zeile */
    return prot_datei_zeile(f, z, t);
}
#define PZ_PUF_MAX (4u << 20)
#define PZ_FRIST_MS 3000
static pthread_mutex_t pz_m = PTHREAD_MUTEX_INITIALIZER, prot_io_m = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t pz_c = PTHREAD_COND_INITIALIZER;
static char *pz_puf; static size_t pz_n, pz_cap;
static bool pz_schreibt, pz_faden_an, pz_faden_versucht;
static long long pz_verloren;
static long long pz_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000; }
static void *pz_faden(void *x)
{
    (void)x;
    char *b = NULL; size_t bcap = 0;
    pthread_mutex_lock(&pz_m);
    for (;;) {
        while (pz_n == 0 && pz_verloren == 0) pthread_cond_wait(&pz_c, &pz_m);
        char *t = pz_puf; size_t n = pz_n, tc = pz_cap;
        pz_puf = b; pz_cap = bcap; pz_n = 0; b = t; bcap = tc;   /* Puffer tauschen - geschrieben wird ohne pz_m */
        long long verl = pz_verloren; pz_verloren = 0;
        pz_schreibt = true;
        pthread_mutex_unlock(&pz_m);
        pthread_mutex_lock(&prot_io_m);
        FILE *fs[2] = { prot_f, prot_stick_f };
        const char *ps[2] = { prot_intern_pfad, prot_stick_pfad };   /* NEU 1.9: werden wie die Dateien nur unter prot_io_m geändert */
        for (int k = 0; k < 2; k++) {
            if (!fs[k]) continue;
            /* NEU 1.9 (Ruhemodus): scheitert der Stapel, dieselbe Datei einmal neu öffnen und ihn noch einmal schreiben (prot_wieder.h) */
            bool ok = prot_stapel(fs[k], ps[k], b, n, verl, TP("(hier fehlen ", "(missing here: "),
                                  TP(" Zeilen – das Laufwerk kam nicht nach)", " lines – the drive could not keep up)"), PROT_VERMERK, NULL);
            if (!ok) prot_fehler_merken(k ? "Schreibfaden, USB-Datei" : "Schreibfaden, interne Datei");
        }
        pthread_mutex_unlock(&prot_io_m);
        pthread_mutex_lock(&pz_m);
        pz_schreibt = false;
        pthread_cond_broadcast(&pz_c);
    }
    return NULL;
}
/* eine Zeile für die Protokoll-Dateien - unter G.m, wartet nie auf das Laufwerk. Kein Schreibfaden möglich: wie bis 1.6 direkt schreiben. */
static void pz_zeile(time_t z, const char *t)
{
    if (!prot_f && !prot_stick_f) return;
    pthread_mutex_lock(&pz_m);
    if (!pz_faden_versucht) {
        pz_faden_versucht = true;
        pthread_t th; if (basis_faden(&th, pz_faden, NULL) == 0) { pthread_detach(th); pz_faden_an = true; }
    }
    if (!pz_faden_an) {
        pthread_mutex_unlock(&pz_m);
        if (prot_f && !prot_zeile_sicher(prot_f, prot_intern_pfad, z, t)) prot_fehler_merken("direkt, interne Datei");   /* 1.9: prot_zeile_sicher */
        if (prot_stick_f && !prot_zeile_sicher(prot_stick_f, prot_stick_pfad, z, t)) prot_fehler_merken("direkt, USB-Datei");
        return;
    }
    struct tm tm; localtime_r(&z, &tm);
    char k[16]; int kl = snprintf(k, sizeof k, "%02d:%02d:%02d ", tm.tm_hour, tm.tm_min, tm.tm_sec);
    size_t lt = t ? strlen(t) : 0, n = (size_t)kl + lt + 2;
    if (pz_n + n > PZ_PUF_MAX) { pz_verloren++; prot_fehler_merken("Puffer voll (4 MB)"); pthread_cond_broadcast(&pz_c); pthread_mutex_unlock(&pz_m); return; }
    if (pz_n + n > pz_cap) {
        size_t nc = pz_cap ? pz_cap : 16384;
        while (nc < pz_n + n) nc *= 2;
        char *np = realloc(pz_puf, nc);
        if (!np) { pz_verloren++; prot_fehler_merken("kein Speicher für den Puffer"); pthread_cond_broadcast(&pz_c); pthread_mutex_unlock(&pz_m); return; }
        pz_puf = np; pz_cap = nc;
    }
    memcpy(pz_puf + pz_n, k, (size_t)kl); pz_n += (size_t)kl;
    if (lt) { memcpy(pz_puf + pz_n, t, lt); pz_n += lt; }
    pz_puf[pz_n++] = '\r'; pz_puf[pz_n++] = '\n';
    pthread_cond_broadcast(&pz_c);
    pthread_mutex_unlock(&pz_m);
}
/* unter G.m: wartet höchstens PZ_FRIST_MS, bis der Puffer geschrieben ist, und nimmt prot_io_m. false = das Laufwerk hängt (Sperre nicht
 * gehalten) - der Aufrufer fasst die Dateien dann nicht an. Danach pz_frei(). */
static bool pz_sperren(void)
{
    long long bis = pz_ms() + PZ_FRIST_MS;
    pthread_mutex_lock(&pz_m);
    while (pz_faden_an && (pz_n > 0 || pz_verloren > 0 || pz_schreibt) && pz_ms() < bis) {
        struct timespec w; clock_gettime(CLOCK_REALTIME, &w);
        w.tv_nsec += 50L * 1000000L; if (w.tv_nsec >= 1000000000L) { w.tv_sec++; w.tv_nsec -= 1000000000L; }
        pthread_cond_timedwait(&pz_c, &pz_m, &w);
    }
    /* Prüfung 639 (P3-4/P3-5): ist der Puffer bis zur Frist nicht geschrieben, hängt das Laufwerk - dann nicht trotzdem die Sperre nehmen
     * (der Aufrufer schriebe vor den Zeilen im Puffer). Nur dann fehlen sicher Zeilen (prot_schreibfehler). Neue Zeilen kommen währenddessen
     * nicht dazu: pz_zeile läuft unter G.m, das der Aufrufer hält. */
    bool offen = pz_faden_an && (pz_n > 0 || pz_verloren > 0 || pz_schreibt);
    pthread_mutex_unlock(&pz_m);
    if (offen) { prot_fehler_merken("Laufwerk schrieb den Puffer nicht in 3 s"); return false; }
    while (pthread_mutex_trylock(&prot_io_m) != 0) {
        if (pz_ms() >= bis) return false;
        struct timespec w = { 0, 20L * 1000000L }; nanosleep(&w, NULL);
    }
    return true;
}
static void pz_frei(void) { pthread_mutex_unlock(&prot_io_m); }
static const char *pz_haengt_text(void) { return T("Das Laufwerk mit dem Protokoll reagiert gerade nicht (über 3 s) – ", "The drive holding the log is not responding (over 3 s) – "); }
#else
static void pz_zeile(time_t z, const char *t) { (void)z; (void)t; }
#endif
/* NEU 1.4 (da_Chris86 25.11.2026 22:26: "dass es wirklich Sinn macht ... die relevantesten Daten für Fehlerbehebungen"): technische Zeilen
 * (Zeitmessungen, Speicher, Verbindungen, Update-Prüfung, Browser-Bedienung, Sonys Titel-Liste) stehen im Protokoll gesammelt unten unter
 * "Technische Angaben" - oben bleibt der lesbare Ablauf. Nichts geht verloren; G.log und die Browser-Seite bleiben in zeitlicher Reihenfolge. */
/* NEU 1.5 (da_Chris86 03.12.2026, Bilder von Muxi: "wir sehen nur, was gelöscht wird ... aber was gesehen wurde"): die Fundliste im
 * Protokoll - jeder Eintrag mit Bereich, Haken, Zeile, Bezeichnung, Größe, Ort und Ordner. Steht in der Protokoll-Datei (beim Anlegen) und
 * in der Rückmeldung (unten). Nur Namen und Wege, keine Inhalte. Höchstens FUNDLISTE_MAX Zeichen. Liest nur (auch aus dem Arbeitsfaden:
 * eigene Arena, Größen über kern_eintrag_groesse_in). NULL = keine Liste (noch nicht nachgeschaut). */
static bool GESUCHT;
static const char *schild_text(const eintrag *f, int k);
static const char *ohne_ort_vorne(const char *t);
static int anzeige_ort(const eintrag *f);
static const char *ort_kurz(int o);
#define FUNDLISTE_MAX 300000   /* F-080 (da_Chris86 31.12.2026 11:59 "protokoll ist abgeschnitten"): bis 1.9 45.000 - bei 659 Einträgen fehlten 265. Die .44 (1.940 Einträge) braucht rund 220.000 */
static __thread bool fundliste_beim_loeschen;   /* Codex-Prüfung 596 (P2): nur protokoll_beginnen (Arbeitsfaden, vor dem Löschen) */
/* F-079 (da_Chris86 31.12.2026 11:05 "Ja"): die Aufnahmen eines Spiels stehen in der Fundliste wieder in EINER Zeile wie bis 1.9 ("2 Screenshots, 1 Video"),
 * ohne Datum und Uhrzeit. Seit sie einzeln wählbar sind (E-2512-01), stand jede für sich da - mit der Zeit, zu der gespielt wurde; bei vielen
 * Aufnahmen verdrängten sie außerdem alles dahinter (FUNDLISTE_MAX). Am Bildschirm ändert sich nichts. */
static const char *fundliste_aufnahmen(arena *a, const eintrag *f)
{
    int n = 0, wahl = 0, bilder = 0, videos = 0, troph = 0, reste = 0, dateien = 0; long long bytes = 0; bool gr = true, gesp = false; const char *name = NULL;
    for (int i = 0; i < K->Funde.n; i++) {
        eintrag *g = K->Funde.e[i]; if (g->Kat != f->Kat || !g->AufnSpiel || strcmp(g->AufnSpiel, f->AufnSpiel)) continue;
        n++; dateien += g->Pfade.n; if (g->Wahl) wahl++; if (g->Gesperrt) gesp = true; if (g->BlockName) name = g->BlockName;
        if (g->AufnRest) reste += g->PfadeBasis.n; else { if (g->AufnVideo) videos++; else bilder++; if (g->AufnTrophae) troph++; }
        groesse *x = kern_eintrag_groesse_in(K, a, g, true); if (x) bytes += x->Bytes; else gr = false;
    }
    if (!name) {   /* kein Block-Name: der Text ohne das Stück der einzelnen Aufnahme */
        const char *t = f->TextBasis ? f->TextBasis : f->Text; size_t lt = strlen(t), ld = f->AufnDetail ? strlen(f->AufnDetail) : 0;
        name = ld && lt > ld && !strcmp(t + lt - ld, f->AufnDetail) ? a_kopie_n(a, t, lt - ld) : TP("Aufnahmen", "Captures");
    }
    sliste was = {0};
    if (bilder) sl_add(a, &was, a_fmt(a, bilder == 1 ? TP("%d Screenshot", "%d screenshot") : TP("%d Screenshots", "%d screenshots"), bilder));
    if (videos) sl_add(a, &was, a_fmt(a, videos == 1 ? TP("%d Video", "%d video") : TP("%d Videos", "%d videos"), videos));
    if (reste) sl_add(a, &was, a_fmt(a, reste == 1 ? TP("%d Rest-Datei", "%d leftover file") : TP("%d Rest-Dateien", "%d leftover files"), reste));
    const char *pf = f->Pfade.n > 0 ? f->Pfade.e[0] : "", *id = VERB(a, "/", f->AufnSpiel, "/"), *s = strstr(pf, id);   /* der Ordner des Spiels statt der einzelnen Datei */
    return VERB(a, wahl == n ? "  [x] " : wahl ? a_fmt(a, "  [x %d/%d] ", wahl, n) : "  [ ] ", name, ": ", sl_join(a, &was, ", "),
                troph ? a_fmt(a, TP(" (davon %d an Trophäen)", " (%d of them from trophies)"), troph) : "", " · ", schild_text(f, f->Kat), " · ", gr ? kern_groesse_text(a, bytes) : "?", " · ",
                TP("intern", "internal"), " · ", s ? a_kopie_n(a, pf, (size_t)(s - pf) + strlen(id) - 1) : "/user/av_contents", dateien > 1 ? a_fmt(a, " (+%d)", dateien - 1) : "", gesp ? TP(" · gesperrt", " · locked") : "");
}
static sliste *fundliste(arena *a)
{
    /* Codex-Prüfung 596 (P2): während einer neuen Suche wird K->Funde ersetzt - dann keine Liste (Protokoll speichern, Rückmeldung) */
    if (!K || !GESUCHT || (G.beschaeftigt && !fundliste_beim_loeschen) || K->Funde.n <= 0) return NULL;
    sliste *l = a_hole(a, sizeof *l); memset(l, 0, sizeof *l);
    size_t z = 0; int weg = 0;
    sl_add(a, l, VERB(a, TP("===== Funde (", "===== Found entries ("), a_fmt(a, "%d", K->Funde.n),
                     TP(") – [x] angehakt · Zeile · danach · Größe · Ort · Ordner =====", ") – [x] ticked · line · afterwards · size · location · folder =====")));
    for (int ki = 0; ki < KAT_ANZ; ki++) {
        int k = ALLE_KAT[ki], n = 0;
        for (int i = 0; i < K->Funde.n; i++) if (((eintrag *)K->Funde.e[i])->Kat == k) n++;
        if (!n) continue;
        if (z < FUNDLISTE_MAX) sl_add(a, l, VERB(a, "-- ", kern_kat_name(k), a_fmt(a, " (%d)", n)));
        mtab spiele = mt_neu(true);   /* Aufnahmen, die schon ihre Zeile haben (F-079) */
        for (int i = 0; i < K->Funde.n; i++) {
            eintrag *f = K->Funde.e[i];
            if (f->Kat != k) continue;
            const bool aufn = f->AufnSpiel != NULL;   /* F-079 */
            if (aufn && mt_hat(&spiele, f->AufnSpiel)) continue;
            if (aufn) mt_setze(a, &spiele, f->AufnSpiel, (void *)1);
            if (z >= FUNDLISTE_MAX) { weg++; continue; }
            groesse *g = kern_eintrag_groesse_in(K, a, f, true);
            const char *o = ort_kurz(anzeige_ort(f));
            /* da_Chris86 03.12.2026 ("der USB-Datenträger hat ja nichts mit der Konsole zu tun"): was der Nutzer selbst auf das USB-Laufwerk
             * gelegt hat (Inhalt unklar), steht ohne Namen da - nur, dass es dort liegt und wie groß es ist */
            /* Codex-Prüfung 596 (P2): auch Verknüpfungen, leere Ordner und alles andere Eigene unter Sonstiges - mit Namen nur, was
             * PS5 Cleanup kennt (PKG-Dateien, Kopien der Konsole, FOUND.000, eigene Protokolle, Daten bekannter Programme) */
            bool eigen = (f->Ort == ORT_USB_LAUFWERK || f->Ort == ORT_ERW) && k == 5 && f->Art != ART_PAKET_DATEI && f->Art != ART_USB_KOPIE
                         && f->Art != ART_PROTOKOLL && f->Art != ART_TOOL_DATEN && f->Art != ART_TOOL_DATEN_WICHTIG && f->Art != ART_STORE_FASSUNG;
            if (f->WichtigEigen && (f->Ort == ORT_USB_LAUFWERK || f->Ort == ORT_ERW)) eigen = true;   /* NEU 2.1 (Prüfung 822 P3-2): rot wegen seines Inhalts, aber kein bekanntes Programm */
            const char *pf = f->Pfade.n > 0 ? f->Pfade.e[0] : "";
            if (eigen) { htreffer m = h_mt(a, pf, "^(/mnt/[a-z]+\\d+)/"); pf = m.ok ? VERB(a, m.gr[1], "/[…]") : "[…]"; }
            const char *t = aufn ? fundliste_aufnahmen(a, f)
                          : VERB(a, f->Wahl ? "  [x] " : "  [ ] ", eigen ? TP("[eigener Ordner oder eigene Datei]", "[own folder or file]") : ohne_ort_vorne(kern_zeile(a, f)),   /* Protokoll: nie ein Kontoname (Punkt 9 d) */
                                 " · ", schild_text(f, k), " · ", g ? kern_groesse_text(a, g->Bytes) : "?", " · ", o[0] ? o : TP("intern", "internal"), " · ",
                                 pf, f->Pfade.n > 1 ? a_fmt(a, " (+%d)", f->Pfade.n - 1) : "", f->Gesperrt ? TP(" · gesperrt", " · locked") : "");
            t = kern_ohne_identitaet_a(a, t);   /* E-2912-09 (Prüfung 781 P2-1): geht ohne ui_log in die Datei - der Pfad eines Spielstands nennt das Konto */
            z += strlen(t) + 1;
            sl_add(a, l, t);
        }
    }
    if (weg) sl_add(a, l, VERB(a, "  … ", a_fmt(a, "%d", weg), TP(" weitere (Liste gekürzt)", " more (list shortened)")));
    return l;
}
/* NEU 2.1 (F-124, da_Chris86 2.1.2027 10:00: "sollten wir unser Protokoll anpassen, damit wir solche Fehler in Zukunft auch lösen können"): die Rückmeldung wird auf der
 * Ergebnisseite geschrieben - da läuft das Löschen noch, und fundliste() gibt nichts her. Von den 27 schlechten Bewertungen zu 1.8 bis 2.0 hatte darum keine
 * die Liste, auch nicht bei "Etwas fehlte in der Liste". Jetzt wird sie vor dem Löschen gemerkt (unter G.m) und geht bei "Nein" mit */
static char *fundliste_gemerkt;
static void fundliste_merken(void)
{
    arena *ma = arena_neu(); const sliste *l = fundliste(ma); char *t = NULL;
    if (l) {
        size_t g = 1; for (int i = 0; i < l->n; i++) g += strlen(l->e[i]) + 1;
        char *o = t = malloc(g);
        for (int i = 0; t && i < l->n; i++) { size_t n = strlen(l->e[i]); memcpy(o, l->e[i], n); o += n; *o++ = '\n'; }
        if (t) *o = 0;
    }
    arena_frei(ma);
    pthread_mutex_lock(&G.m); free(fundliste_gemerkt); fundliste_gemerkt = t; pthread_mutex_unlock(&G.m);
}
/* Prüfung 814 P3-4: sie gilt nur für den Auftrag, in dem sie entstand */
static void fundliste_vergessen(void) { pthread_mutex_lock(&G.m); free(fundliste_gemerkt); fundliste_gemerkt = NULL; pthread_mutex_unlock(&G.m); }
static bool prot_technisch(const char *t)
{
    if (!t) return false;
    if (t[0] == ' ' && t[1] == ' ' && t[2] == ' ') {   /* Einzelzeile aus Sonys Titel-Liste: "   ABCD12345  Name – ..." */
        const char *q = t + 3; int i = 0;
        for (; i < 4 && q[i] >= 'A' && q[i] <= 'Z'; i++) {}
        if (i == 4) { for (; i < 9 && q[i] >= '0' && q[i] <= '9'; i++) {} if (i == 9 && (q[9] == 0 || (q[9] == ' ' && q[10] != '('))) return true; }   /* NEU 1.5 (#812): PS4-Zeile ohne Namen "ID (ID) – …" ist keine */
    }
    while (*t == ' ') t++;
    if (!strncmp(t, "Connection to the PS5", 21)) return false;   /* Prüfung 732 B3: Warnung beim Löschen, keine Verbindungs-Angabe */
    static const char *const V[] = { "Zeit:", "Time:", "Selbstschutz:", "Self-protection:", "Verbindung zu ", "Connection to ", "Browser-Bedienung", "Browser control",
                                     "Update-Prüfung", "Update check", "Vorprüfung:", "Early check:", "Sonys Titel-Liste", "Sony's title list", "Rückmeldung (nur Zahlen)", "Feedback (numbers only)", NULL };
    for (int i = 0; V[i]; i++) if (!strncmp(t, V[i], strlen(V[i]))) return true;
    return (strstr(t, ": Arbeitsspeicher ") && strstr(t, "Höchststand")) || (strstr(t, ": memory ") && strstr(t, "peak"));
}
static const char *prot_fassung(void);   /* weiter unten: "App" oder "ELF-Oberfläche", mit Bau */
#ifdef KERN_LOESCHEN
static bool prot_technik_geschrieben;   /* der Block "Technische Angaben" steht schon in den Dateien */
static void prot_datei_kopf(FILE *f, const sliste *fl)   /* Kopf + alles bisherige (unter G.m); fl = Fundliste, vorher gebaut (1.5) */
{
    time_t j = time(NULL); struct tm tm; localtime_r(&j, &tm);
    fprintf(f, "===== PS5 Cleanup %s (%s) - %04d-%02d-%02d %02d:%02d:%02d =====\r\n", VERSION_ANZEIGE, plattform_name(),
            tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
    fprintf(f, "%s %s\r\n", T("Fassung:", "Edition:"), prot_fassung());   /* NEU 1.4: App oder ELF, welcher Bau */
    for (int i = 0; i < G.log_n; i++) if (!prot_technisch(G.log[i])) prot_datei_zeile(f, G.log_zeit[i], G.log[i]);
    /* NEU 1.5: die Fundliste (was gefunden wurde, wie es heißt, was angehakt ist) - gebaut vor G.m vom Aufrufer */
    if (fl) { fprintf(f, "\r\n"); for (int i = 0; i < fl->n; i++) fprintf(f, "%s\r\n", fl->e[i]); fprintf(f, "\r\n"); fflush(f); }
}
/* NEU 1.4: zum Schluss (Beenden, Neustart) die technischen Zeilen gesammelt anhängen - unter G.m */
static void prot_technik_anhaengen(void)
{
    if (prot_technik_geschrieben || (!prot_f && !prot_stick_f)) return;
    if (!pz_sperren()) return;                     /* NEU 1.7: Laufwerk hängt - die Oberfläche nicht festhalten (prot_schreibfehler ist gesetzt) */
    prot_technik_geschrieben = true;
    FILE *fs[2] = { prot_f, prot_stick_f };
    const char *ps[2] = { prot_intern_pfad, prot_stick_pfad };   /* NEU 1.9: für prot_zeile_sicher (Ruhemodus) */
    for (int k = 0; k < 2; k++) {
        if (!fs[k]) continue;
        /* Prüfung 674 P3-2: auch die Überschrift geprüft schreiben (ggf. neu öffnen) - sonst fehlte sie still */
        char kopf[160]; snprintf(kopf, sizeof kopf, "\r\n===== %s =====\r\n", T("Technische Angaben (für die Fehlersuche)", "Technical details (for troubleshooting)"));
        if (!prot_stapel(fs[k], ps[k], kopf, strlen(kopf), 0, "", "", PROT_VERMERK, NULL)) prot_fehler_merken("Technik-Kopf");
        for (int i = 0; i < G.log_n; i++) if (prot_technisch(G.log[i]) && !prot_zeile_sicher(fs[k], ps[k], G.log_zeit[i], G.log[i])) prot_fehler_merken("Technik-Zeilen");
    }
    pz_frei();
}
#endif
#ifdef MITSCHNITT
/* NEU 1.0.8 (Arbeitsplan 2.7, Absprache da_Chris86 05.11.2026): nur die Test-Fassung für den Abschlusstest - nie in der veröffentlichten
 * Version (start/bauen_release.sh prüft das). Alles kommt in den Ordner PS5-Cleanup-Test auf dem USB-Laufwerk (sonst /data/PS5-Cleanup-Test):
 *  - mitschnitt_<Zeit>.txt: jede Frage an das Dateisystem samt Antwort, Befehle samt Antwort von Sony, Zustand vor und nach dem Entfernen
 *    einer Kachel (Ordner, app.db, appinfo.db), alle Zeilen des Protokolls, Zeilen aus appinfo.db, freier Speicher, Konsole. Format und
 *    PC-Nachbau: kern/zugriff_mitschnitt.c, test/kern/test_mitschnitt.c ("zeige").
 *  - bild_<Nr>_<Zeit>.png: ein Bild von jedem Bildschirm - nach jedem Tastendruck, bei jeder neuen Frage, sonst höchstens alle 15 s, nur
 *    wenn sich etwas verändert hat. Selbst gespeichert, ohne Sonys Screenshot-Funktion (Sonys Einblendungen sind darauf nicht zu sehen).
 * Der Ordner wird nie zum Löschen angeboten (K->TEST_ORDNER). */
static const char MS_MARKE[] = "PS5CLEANUP-MITSCHNITT-TESTFASSUNG";
static FILE *ms_f; static char ms_ordner[160];
/* Codex-Prüfung 74: Geschrieben wird nur von einem eigenen Faden. Wer eine Zeile abgibt (Oberfläche, Löschen, Bilder), legt sie nur in einen
 * Puffer (höchstens 8 MB) und wartet nie auf das Laufwerk - hängt es, gehen Zeilen verloren (gezählt), die Oberfläche läuft weiter.
 * Höchstens 2 GB Text; unter 500 MB frei oder bei einem Schreibfehler schreibt der Mitschnitt nicht weiter (letzte Zeile sagt warum). */
#define MS_PUF_MAX (8u << 20)
#define MS_TEXT_MAX (2048LL << 20)
#define MS_FREI_MIN (500LL << 20)
static pthread_mutex_t ms_m = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t ms_mc = PTHREAD_COND_INITIALIZER;
static char *ms_puf; static size_t ms_puf_n, ms_puf_cap;
static bool ms_schreibt, ms_aus; static long long ms_verloren;
/* NEU 1.3 (PS5-Test 21.11.2026: beim Suchen gingen 28 Lesezugriffe verloren, der PC-Nachbau stimmte darum nicht): ist der Puffer voll,
 * wartet der Aufrufer bis zu 10 s, bis der Schreibfaden Platz gemacht hat - erst wenn das Laufwerk wirklich hängt, gehen Zeilen verloren.
 * Danach wird nicht bei jeder Zeile wieder 10 s gewartet (ms_stockt), bis wieder ein Schreiben geklappt hat. */
static bool ms_stockt;
/* Codex-Prüfung 75: eine Aufzeichnung (z. B. eine Ordnerliste) kommt mit allen Folgezeilen in einem Aufruf - gezählt werden die Zeilen */
static long long ms_zeilen(const char *z, size_t n) { long long k = 0; for (size_t i = 0; i < n; i++) if (z[i] == '\n') k++; return k ? k : 1; }
/* zwingend: die Schlusszeile (ENDE) kommt auch in einen vollen Puffer - sie ist kurz */
static void ms_schreib_x(const char *z, bool zwingend)
{
    size_t n = strlen(z);
    pthread_mutex_lock(&ms_m);
    if (ms_f && !ms_aus) {
        if (ms_puf_n + n > MS_PUF_MAX && !zwingend && !ms_stockt) {
            struct timespec bis; clock_gettime(CLOCK_REALTIME, &bis); bis.tv_sec += 10;
            while (ms_f && !ms_aus && ms_puf_n > 0 && ms_puf_n + n > MS_PUF_MAX)
                if (pthread_cond_timedwait(&ms_mc, &ms_m, &bis) == ETIMEDOUT) { ms_stockt = true; break; }
        }
        if (!ms_f || ms_aus) { pthread_mutex_unlock(&ms_m); return; }
        if (ms_puf_n > 0 && ms_puf_n + n > MS_PUF_MAX && !zwingend) ms_verloren += ms_zeilen(z, n);
        else {
            if (ms_puf_n + n > ms_puf_cap) {
                size_t nc = ms_puf_cap ? ms_puf_cap : 65536;
                while (nc < ms_puf_n + n) nc *= 2;
                char *np = realloc(ms_puf, nc);
                if (!np) { ms_verloren += ms_zeilen(z, n); pthread_mutex_unlock(&ms_m); return; }
                ms_puf = np; ms_puf_cap = nc;
            }
            memcpy(ms_puf + ms_puf_n, z, n); ms_puf_n += n;
            pthread_cond_broadcast(&ms_mc);
        }
    }
    pthread_mutex_unlock(&ms_m);
}
static void ms_schreib(void *c, const char *z) { (void)c; ms_schreib_x(z, false); }
static void *ms_schreib_faden(void *x)
{
    (void)x;
    char *b = NULL; size_t bcap = 0;
    long long gemeldet = 0, geschrieben = 0, pruefen_ab = 16LL << 20;
    pthread_mutex_lock(&ms_m);
    for (;;) {
        while (ms_puf_n == 0 && ms_verloren == gemeldet) pthread_cond_wait(&ms_mc, &ms_m);
        char *t = ms_puf; size_t n = ms_puf_n, tc = ms_puf_cap;
        ms_puf = b; ms_puf_cap = bcap; ms_puf_n = 0; b = t; bcap = tc;   /* Puffer tauschen - geschrieben wird ohne Sperre */
        long long neu_verloren = ms_verloren - gemeldet; gemeldet = ms_verloren;
        FILE *f = ms_f; bool aus = ms_aus;
        ms_schreibt = true;
        pthread_mutex_unlock(&ms_m);
        const char *grund = NULL;
        if (f && !aus) {
            bool ok = true;
            if (neu_verloren > 0) { char v[128]; snprintf(v, sizeof v, "I VERLOREN%%20%lld%%20Zeilen%%20(Schreiben%%20kam%%20nicht%%20nach)\n", neu_verloren); ok = fputs(v, f) >= 0; }
            ok = ok && (n == 0 || fwrite(b, 1, n, f) == n) && fflush(f) == 0;
            geschrieben += (long long)n;
            if (!ok) grund = "Schreibfehler";
            else if (geschrieben > MS_TEXT_MAX) grund = "2 GB Text erreicht";
            else if (geschrieben >= pruefen_ab) {
                pruefen_ab = geschrieben + (16LL << 20);
                long long fr = plattform_frei_bytes(ms_ordner);
                if (fr >= 0 && fr < MS_FREI_MIN) grund = "unter 500 MB frei";
            }
            if (grund) { arena *a = arena_neu(); fputs(zugriff_mitschnitt_zeile(a, 'I', VERB(a, "MITSCHNITT AUS: ", grund), NULL, NULL), f); fflush(f); arena_frei(a); }
        }
        pthread_mutex_lock(&ms_m);
        ms_schreibt = false;
        if (grund) ms_aus = true;
        else if (f && !aus && n > 0) ms_stockt = false;
        pthread_cond_broadcast(&ms_mc);
    }
    return NULL;
}
static void ms_zeile(char typ, const char *t1, const char *t2, const char *t3)
{
    if (!ms_f) return;
    arena *a = arena_neu();
    ms_schreib(NULL, zugriff_mitschnitt_zeile(a, typ, t1, t2, t3));
    arena_frei(a);
}
static void ms_speicher(const char *wann);   /* weiter unten */
#endif
/* NEU 1.0.8 (Codex-Prüfungen 74/75): der Ordner der Test-Fassung an allen Orten, an denen plattform_test_ordner ihn anlegen kann (Wege wie im
 * Kern) - in JEDER Fassung nie angeboten und nie gelöscht, damit auch die normale Version Mitschnitt und Bilder des Tests in Ruhe lässt */
static const char *const TEST_ORDNER_ORTE[] = { "/user/data/PS5-Cleanup-Test", "/mnt/usb0/PS5-Cleanup-Test", "/mnt/usb1/PS5-Cleanup-Test", "/mnt/usb2/PS5-Cleanup-Test",
                                                "/mnt/usb3/PS5-Cleanup-Test", "/mnt/usb4/PS5-Cleanup-Test", "/mnt/usb5/PS5-Cleanup-Test", "/mnt/usb6/PS5-Cleanup-Test",
                                                "/mnt/usb7/PS5-Cleanup-Test" };
static void erg_grund_merken(const char *t);
static void ui_log(void *c, const char *t)
{
    (void)c;
    char *te = SP_EN ? kern_technik_en(t) : NULL; if (te) t = te;   /* NEU 2.1 (#3586) */
    const char *roh = t; char *ohne = kern_ohne_identitaet(t); if (ohne) t = ohne;   /* E-2912-09: nichts, was auf den Nutzer hinweist */
    pthread_mutex_lock(&G.m);
    time_t jetzt = time(NULL);
    if (G.log_n == G.log_cap) {   /* Codex-Prüfung 84: realloc kann scheitern - dann wird die Zeile nur nicht gemerkt (Datei und Ausgabe bleiben) */
        int cap = G.log_cap ? G.log_cap * 2 : 256;
        char **l = realloc(G.log, sizeof(char *) * (size_t)cap);
        if (l) G.log = l;
        time_t *z = l ? realloc(G.log_zeit, sizeof(time_t) * (size_t)cap) : NULL;
        if (z) G.log_zeit = z;
        if (l && z) G.log_cap = cap;
    }
    if (G.log_n < G.log_cap) { G.log_zeit[G.log_n] = jetzt; G.log[G.log_n++] = dup(t); }
    bool tech = prot_technisch(t);   /* NEU 1.4: technische Zeilen erst unten gesammelt */
    if (!tech) pz_zeile(jetzt, t);                 /* NEU 1.7 (Hänger 08.12.2026): nur in den Puffer - geschrieben wird vom eigenen Faden (Prüfung 627: Fehler -> prot_schreibfehler) */
    fern_zeile(t);                                 /* NEU 1.0.9: auch für die Seite "Protokoll" im Browser (NEU 1.3: unter G.m - dieselbe Reihenfolge wie G.log, auch wenn zwei Fäden gleichzeitig schreiben) */
    pthread_mutex_unlock(&G.m);
    printf("PS5 Cleanup: %s\n", t ? t : ""); fflush(stdout);
    plattform_protokoll_zeile(t);                  /* NEU 1.0.7: auch ins Kernel-Protokoll */
    erg_grund_merken(roh);                         /* NEU 1.1: Grund eines unveränderten oder nicht ganz gelöschten Eintrags für die Ergebnisseite */
#ifdef MITSCHNITT
    ms_zeile('P', t ? t : "", NULL, NULL);         /* NEU 1.0.8 (2.7): jede Zeile des Protokolls auch in den Mitschnitt */
#endif
    free(ohne); free(te);
    neu_zeichnen_bald();                           /* 1.0.8 (4.7) */
}
static void ui_meldung(const char *t) { ui_log(NULL, t); }   /* NEU 1.0.7: Zeilen der Plattform (Sony-Deinstallation) */
/* Protokoll auf den USB-Stick: neue Datei mit Datum und Uhrzeit, danach wird jede Zeile dort angehängt.
 * Rückgabe true = gespeichert (Meldung in m). Nie überschreiben: gibt es den Namen schon, wird nichts geschrieben. */
static unsigned ueb_n, ueb_bilder; static Uint32 ueb_ms_summe;   /* NEU 1.4: weiche Übergänge - Messung fürs Protokoll */
/* NEU 1.3: Zusammenfassung der Messwerte seit dem Start ins Protokoll */
static unsigned md_zn; static uint64_t md_zs;   /* F-146: Aufträge an Sonys Löschdienst (browser_befehle.c hg_md_auftrag) */
static void mess_bericht(void)
{
    mess_wert t, b, f, k;
    pthread_mutex_lock(&mess_m); t = MW_TASTE; b = MW_BILD; f = MW_FERN; k = MW_KACHEL; pthread_mutex_unlock(&mess_m);
    char z[300];
    #define MW_MITTEL(w) ((unsigned long long)((w).n ? (w).summe / (w).n : 0))
    if (t.n) { snprintf(z, sizeof z, T("Zeit: Tastendruck bis Bild %u mal, Mittel %llu ms, längstens %llu ms, über 100 ms: %u mal",
                                       "Time: key press to frame %u times, average %llu ms, longest %llu ms, over 100 ms: %u times"),
                        t.n, MW_MITTEL(t), (unsigned long long)t.max, t.langsam); ui_log(NULL, z); }
    if (b.n) { snprintf(z, sizeof z, T("Zeit: Bild zeichnen %u mal, Mittel %llu ms, längstens %llu ms, über 50 ms: %u mal",
                                       "Time: drawing a frame %u times, average %llu ms, longest %llu ms, over 50 ms: %u times"),
                        b.n, MW_MITTEL(b), (unsigned long long)b.max, b.langsam); ui_log(NULL, z); }
    if (f.n) { snprintf(z, sizeof z, T("Zeit: Daten für den Browser %u mal, Mittel %llu ms, längstens %llu ms, über 50 ms: %u mal",
                                       "Time: data for the browser %u times, average %llu ms, longest %llu ms, over 50 ms: %u times"),
                        f.n, MW_MITTEL(f), (unsigned long long)f.max, f.langsam); ui_log(NULL, z); }
    if (k.n) { snprintf(z, sizeof z, T("Zeit: Kachelbilder geladen %u mal, zusammen %llu ms, längstens %llu ms, über 100 ms: %u mal",
                                       "Time: tile images loaded %u times, total %llu ms, longest %llu ms, over 100 ms: %u times"),
                        k.n, (unsigned long long)k.summe, (unsigned long long)k.max, k.langsam); ui_log(NULL, z); }
    if (ueb_n) { snprintf(z, sizeof z, T("Zeit: weiche Übergänge %u mal, Mittel %u ms, %u Zwischenbilder je Übergang",
                                         "Time: smooth transitions %u times, average %u ms, %u frames per transition"),
                          ueb_n, ueb_ms_summe / ueb_n, ueb_bilder / ueb_n); ui_log(NULL, z); }
    #undef MW_MITTEL
    if (md_zn) { snprintf(z, sizeof z, TP("Zeit: Aufnahmen über Sonys Löschdienst %u mal, Mittel %llu ms (Übergabe an die App und Sonys Antwort)", "Time: captures via Sony's delete service %u times, average %llu ms (handover to the app and Sony's answer)"), md_zn, (unsigned long long)(md_zs / md_zn)); ui_log(NULL, z); }
}
static bool protokoll_auf_stick_innen(char *m, size_t ml);
static bool protokoll_auf_stick(char *m, size_t ml)   /* Prüfung p8, Befund 7: Haupt- und Arbeitsfaden nie gleichzeitig */
{
    mess_bericht();   /* NEU 1.3 */
    static pthread_mutex_t sm = PTHREAD_MUTEX_INITIALIZER;
    pthread_mutex_lock(&sm);
    bool r = protokoll_auf_stick_innen(m, ml);
    pthread_mutex_unlock(&sm);
    return r;
}
static bool protokoll_auf_stick_innen(char *m, size_t ml)
{
#ifndef KERN_LOESCHEN
    { arena *x = arena_neu(); const sliste *fl = fundliste(x); for (int i = 0; fl && i < fl->n; i++) printf("FUNDLISTE %s\n", fl->e[i]); fflush(stdout); arena_frei(x); }   /* nur Simulation: für test_bilder_offen.py (F-079) */
    snprintf(m, ml, "%s", T("Test-/Simulationsfassung: Es wird nichts gespeichert – das Protokoll steht nur hier auf dem Bildschirm.", "Test/simulation version: nothing is saved – the log is only shown here on screen."));
    return false;
#else
    pthread_mutex_lock(&G.m);
    bool schon = prot_stick_f != NULL;
    pthread_mutex_unlock(&G.m);
    if (schon) { snprintf(m, ml, "%s%s", T("Schon auf dem USB-Laufwerk gespeichert: ", "Already saved on the USB drive: "), prot_stick_pfad); return true; }
    const char *o = plattform_stick_ordner();
    if (!o) { snprintf(m, ml, "%s", T("Kein USB-Laufwerk gefunden – steck eins an, dann wird das Protokoll dort gespeichert. Ansehen geht mit □.", "No USB drive found – plug one in and the log is saved there. □ shows it.")); return false; }
    long long fr = plattform_frei_bytes(o);       /* da_Chris86 02.11.2026 17:23: Stick voll -> interne Platte */
    if (fr >= 0 && fr < PLATTFORM_PROT_MIN_FREI) { snprintf(m, ml, "%s", T("Das USB-Laufwerk ist voll – dort wird kein Protokoll gespeichert.", "The USB drive is full – no log is saved there.")); return false; }
    time_t j = time(NULL); struct tm tm; localtime_r(&j, &tm);
    char p[200];
    snprintf(p, sizeof p, "%s/ps5cleanup_log_%04d-%02d-%02d_%02d%02d%02d.txt", o, tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
    /* Prüfung p8, Befund 3: neu anlegen oder gar nicht (O_EXCL), nie einem Verweis folgen (O_NOFOLLOW) */
    /* Codex 02.11.2026: O_APPEND - der Hintergrundteil hängt schon an, während die Oberfläche noch schreibt; ohne würde sie seine Zeilen überschreiben */
    zugriff_wechsel_sperren();   /* NEU 1.0.9: nie mitten in einem Besitzer-Wechsel anlegen */
    int fd = open(p, O_WRONLY | O_CREAT | O_EXCL | O_APPEND | O_NOFOLLOW | O_CLOEXEC, 0644);
    { int e = errno; zugriff_wechsel_frei(); errno = e; }
    if (fd < 0 && errno == EEXIST) { snprintf(m, ml, "%s", T("Auf dem USB-Laufwerk gibt es diese Datei schon – bitte gleich nochmal versuchen.", "This file already exists on the USB drive – please try again in a moment.")); return false; }
    FILE *f = fd >= 0 ? fdopen(fd, "a") : NULL;
    if (!f) { int e = errno; if (fd >= 0) close(fd); snprintf(m, ml, "%s%s", T("Speichern auf dem USB-Laufwerk ging nicht: ", "Saving to the USB drive failed: "), strerror(e)); return false; }
    arena *fa2 = arena_neu(); sliste *fl = fundliste(fa2);   /* NEU 1.5: vor G.m */
    pthread_mutex_lock(&G.m);
    prot_datei_kopf(f, fl);
    /* Codex 618 (P2): nur ein nachweislich gespeicherter Kopf samt Fundliste zählt als Protokoll - sonst nicht freigeben (ohne Protokoll kein Löschen) */
    bool gut = fflush(f) == 0 && !ferror(f) && fsync(fileno(f)) == 0;
    int fe = errno;
    /* NEU 1.7: erst den Puffer in die schon offene Datei schreiben lassen (sonst stünden seine Zeilen in der neuen doppelt - der Kopf hat sie schon) */
    bool gesperrt = gut && pz_sperren();
    if (gesperrt) { prot_stick_f = f; snprintf(prot_stick_pfad, sizeof prot_stick_pfad, "%s", p); pz_frei(); }
    pthread_mutex_unlock(&G.m);
    arena_frei(fa2);
    if (gut && !gesperrt) { fclose(f); snprintf(m, ml, "%s%s", pz_haengt_text(), T("das Protokoll kommt nicht zusätzlich auf das USB-Laufwerk.", "the log is not also saved on the USB drive.")); return false; }
    if (!gut) { fclose(f); snprintf(m, ml, "%s%s", T("Speichern auf dem USB-Laufwerk ging nicht: ", "Saving to the USB drive failed: "), strerror(fe)); return false; }
    if (K) K->EIGENES_PROTOKOLL = prot_stick_pfad;   /* NEU 1.0.7 (02.11.2026): beim nächsten Nachschauen nicht zum Löschen anbieten (Codex-Prüfung 65: PROTOKOLL_JETZT bleibt das interne) */
    plattform_protokoll_stick_setzen(p);          /* der Hintergrundteil hängt bei der Selbstentfernung seine Zeilen an */
    snprintf(m, ml, "%s%s", T("Protokoll auf dem USB-Laufwerk gespeichert: ", "Log saved on the USB drive: "), p);
    return true;
#endif
}
#ifdef HINTERGRUND
static void protokoll_sichern_still(void) { char m[400]; protokoll_auf_stick(m, sizeof m); plattform_protokoll_zeile(m); }   /* NEU 1.6 */
#endif
static const char *ohne_ort_vorne(const char *t);
/* 1.9 (da_Chris86 14.12.2026, PS5-Test Mehrfach-/App-Löschen: "Aufnahmen von Grand Theft Auto IV (PPSA94004): 5 Screens..." auf der
 * Ergebnisseite abgeschnitten - "ich hätte gedacht, das wäre längst erledigt"): die Teilung in Name und Teil (1.8) griff nur bei
 * "Name – Teil". Aufnahmen heißen im Kern "Aufnahmen von <Spiel> (<Kennung>): <was>" - für Ergebnis und laufende Liste wie in der Liste
 * (zeile_teilen) "<Spiel> – <was>", dann teilen Fernseher, App-Anzeige und Browser sie gleich. Kern und Protokoll behalten die Zeile. */
static const char *anzeige_name(arena *a, const char *z)
{
    const char *v = T("Aufnahmen von ", "Captures of "), *e = strstr(z, "): ");
    if (!txt_beginnt(z, v) || !e || !e[3]) return z;
    const char *p = e; while (p > z && *p != '(') p--;
    if (p <= z + strlen(v) + 1 || p[-1] != ' ') return z;
    return VERB(a, a_kopie_n(a, z + strlen(v), (size_t)(p - 1 - (z + strlen(v)))), " – ", e + 3);
}
/* F-063 (da_Chris86 30.12.2026 18:16, .23: "Und immer haben wir das Problem mit den scheiß abgeschnittenen Texten" - 24-mal "Aufnahmen von Grand Theft Auto VI
 * (PPSA38500…"): "Wird gelöscht" und Ergebnis zeigen oben das Spiel, darunter was es ist. Der Name kommt aus dem Kern, nicht vom ersten " – " (Spielnamen
 * enthalten selbst welche). Fernseher, TV-App und Browser bekommen beides getrennt. a: eigene Arena, läuft auch im Arbeitsfaden */
static void name_und_teil(arena *a, const eintrag *f, char *name, size_t nl, char *teil, size_t tl)
{
    static const char sep[] = " – "; size_t sl = sizeof sep - 1;
    const char *z = ohne_ort_vorne(kern_zeile_anzeige(a, f)), *v = T("Aufnahmen von ", "Captures of "), *n = NULL, *r = NULL;
    if (txt_beginnt(z, v)) {   /* "Aufnahmen von X (PPSA...) – Screenshot vom ..." -> X / Screenshot vom ... */
        const char *p = strstr(z, " (PPSA"), *q = strstr(z, " (CUSA"); if (!p || (q && q < p)) p = q;
        const char *e = p ? strstr(p, ") – ") : NULL;
        if (e && p > z + strlen(v)) { n = a_kopie_n(a, z + strlen(v), (size_t)(p - z - strlen(v))); r = e + 1 + sl; }
    }
    if (!n) z = anzeige_name(a, z);
    if (!n) { const char *kn = kern_name(a, f); size_t l = kn ? strlen(kn) : 0; if (l && !strncmp(z, kn, l) && !strncmp(z + l, sep, sl)) { n = kn; r = z + l + sl; } }
    if (!n) { const char *p = strstr(z, sep); if (p && p > z) { n = a_kopie_n(a, z, (size_t)(p - z)); r = p + sl; } }
    if (!n) { n = z; r = ""; }
    r = r_r(a, r, sep, " · ");
    snprintf(name, nl, "%s", n); snprintf(teil, tl, "%s", r);
    for (int k = 0; k < 2; k++) {   /* nie mitten in einem Zeichen enden */
        char *q = k ? teil : name; size_t g = k ? tl : nl, l = strlen(q);
        if (l + 1 >= g) { while (l > 0 && ((unsigned char)q[l - 1] & 0xC0) == 0x80) l--; if (l > 0) l--; q[l] = 0; }
    }
}
/* NEU 1.1 (Entwurf "5 – Fertig"): Ergebnis je Eintrag - erfasst im Arbeitsfaden bei jeder Fortschrittsmeldung (fortschritt() setzt
 * A.lf_* direkt davor), so fehlt keiner. Ob der vorige mit Fehler endete bzw. unverändert blieb, zeigen die Zähler des Kerns. */
/* zustand: 0 läuft, 1 erledigt, 2 Fehler, 3 unverändert (auch: nach "Anhalten" nicht mehr drangekommen), 4 vom PS4-Schutz zurückgehalten.
 * schl: woran der Eintrag nach dem nächsten Nachschauen wiederzuerkennen ist (erster Pfad, sonst die Kachel) - nicht der Anzeigename, der bei
 * Spielständen verschiedener Benutzer gleich ist (Codex-Prüfung 339, P1) */
/* NEU 1.1 (PS5-Test da_Chris86 17.11.2026: auf der Ergebnisseite stand nur "unverändert", der Grund nur im Protokoll): text = Zeile des Kerns
 * (f->Text, so steht sie in seiner Meldung), grund = was der Kern in Klammern dahinter nennt */
/* 1.3 (PS5-Test da_Chris86 20.11.2026 21:33: Ergebnis zeigte Kacheln nur mit Buchstaben): bild = Kennung des Kachelbilds (bild_kennung_in) */
typedef struct { char name[160], teil[200], schl[320], text[400], grund[240], bild[24]; long long b; bool hat_b, video; int kat, zustand; } erg_zeile;
#define ERG_MAX 4000
static erg_zeile *erg; static int erg_n = 0, erg_nr = 0, erg_fe = 0, erg_un = 0, erg_gs = 0;
static pthread_mutex_t erg_m = PTHREAD_MUTEX_INITIALIZER;
/* NEU 1.4 (da_Chris86 29.11.2026, Ergebnis nach "Alles bereinigen": oben stand "GTA VI – Web-Zwischenspeicher · 0 Byte"): Reihenfolge der
 * Ergebniszeilen für Fernseher, TV-App und Browser - nicht Erledigte zuerst (wie bisher), danach die größten zuerst; ohne Größe und
 * 0 Byte ans Ende. Sonst bleibt die Reihenfolge des Löschens. Nur Anzeige. Unter erg_m aufrufen. */
static int erg_vgl(const void *pa, const void *pb)
{
    int i = *(const int *)pa, j = *(const int *)pb;
    int fi = erg[i].zustand >= 2, fj = erg[j].zustand >= 2;
    if (fi != fj) return fj - fi;
    if (!fi) {
        long long bi = erg[i].hat_b && erg[i].b > 0 ? erg[i].b : 0, bj = erg[j].hat_b && erg[j].b > 0 ? erg[j].b : 0;
        if (bi != bj) return bi > bj ? -1 : 1;
    }
    return i - j;
}
static int *erg_folge(arena *x)
{
    int *ix = a_hole(x, sizeof(int) * (size_t)(erg_n + 1));
    for (int i = 0; i < erg_n; i++) ix[i] = i;
    if (erg_n > 1) qsort(ix, (size_t)erg_n, sizeof(int), erg_vgl);
    return ix;
}
static const char *erg_schluessel(arena *x, const eintrag *f)
{
    if (f->Pfade.n > 0 && f->Pfade.e[0] && f->Pfade.e[0][0]) return f->Pfade.e[0];
    if (f->KachelId && f->KachelId[0]) return VERB(x, "kachel:", f->KachelId);
    return VERB(x, "name:", ohne_ort_vorne(kern_zeile_anzeige(x, f)));
}
static void erg_abschliessen(int fe, int un, int gs)   /* unter erg_m; gs: vom PS4-Schutz zurückgehalten (Codex-Prüfung 339, P2) */
{
    if (erg_n > 0 && erg[erg_n - 1].zustand == 0) erg[erg_n - 1].zustand = fe > erg_fe ? 2 : gs > erg_gs ? 4 : un > erg_un ? 3 : 1;
#ifdef VORSCHAU   /* PC-Vorschau: Eintrag Nr. VORSCHAU_ERG_FEHLER als Fehler zeigen (Seite "Nicht alles gelöscht") */
    { const char *e = getenv("VORSCHAU_ERG_FEHLER"); if (e && erg_n == atoi(e)) erg[erg_n - 1].zustand = 2; }
#endif
    erg_fe = fe; erg_un = un; erg_gs = gs;
}
/* NEU 1.1: Meldet der Kern einen Eintrag als unverändert, teilweise oder mit Fehler ("  unverändert   – <Zeile>   (Grund)"), kommt der Grund in
 * die Ergebniszeile, deren Kern-Zeile in der Meldung steht. Nur Anzeige - Zählung und Zustand bleiben, wie der Kern sie meldet. */
static int erg_wartet = -1;   /* Codex-Prüfung 357 (P3): Zeile, deren Grund erst in der folgenden "übrig:"-Zeile kommt */
static void erg_grund_merken(const char *t)
{
    if (!t) return;
    const char *v = t; while (*v == ' ') v++;
    if (!strncmp(v, "übrig: ", 8) || !strncmp(v, "left: ", 6)) {
        pthread_mutex_lock(&erg_m);
        if (erg && erg_wartet >= 0 && erg_wartet < erg_n && !erg[erg_wartet].grund[0]) {
            const char *r = v + (v[0] == 'l' ? 6 : 8); size_t n = strlen(r); while (n && (r[n - 1] == ' ' || r[n - 1] == '\n')) n--;
            if (n >= sizeof erg[0].grund) { n = sizeof erg[0].grund - 1; while (n && ((unsigned char)r[n] & 0xC0) == 0x80) n--; }
            if (n) { memcpy(erg[erg_wartet].grund, r, n); erg[erg_wartet].grund[n] = 0; }
        }
        erg_wartet = -1;
        pthread_mutex_unlock(&erg_m);
        return;
    }
    static const char *const WORT[] = { "unverändert", "unchanged", "TEILWEISE", "PARTLY", "FEHLER", "ERROR" };
    bool passt = false; for (size_t w = 0; w < sizeof WORT / sizeof WORT[0] && !passt; w++) passt = !strncmp(v, WORT[w], strlen(WORT[w]));
    if (!passt) return;
    pthread_mutex_lock(&erg_m);
    erg_wartet = -1;
    for (int i = erg_n - 1; erg && i >= 0 && i >= erg_n - 400; i--) {
        /* Codex-Prüfung 354: ein schon gemerkter Grund wird nie überschrieben (gleich benannte Spielstände, "Anhalten"), und der Grund ist alles
         * hinter dem Namen - mit oder ohne Klammer, mit einem oder drei Leerzeichen davor */
        if (!erg[i].text[0] || erg[i].grund[0]) continue;
        const char *p = strstr(v, erg[i].text); if (!p) continue;
        const char *r = p + strlen(erg[i].text); while (*r == ' ') r++;
        size_t n = strlen(r); while (n && (r[n - 1] == ' ' || r[n - 1] == '\n')) n--;
        if (n >= 2 && r[0] == '(' && r[n - 1] == ')') {   /* äußere Klammer nur weg, wenn sie wirklich den ganzen Grund umschließt */
            int tiefe = 0; size_t j = 0; for (; j < n; j++) { if (r[j] == '(') tiefe++; else if (r[j] == ')' && --tiefe == 0) break; }
            if (j == n - 1) { r++; n -= 2; }
        }
        {   /* NEU 1.9 (Sprachdurchlauf 22.12.2026): der Anhang " – nichts gelöscht" stammt aus dem Protokoll (nie übersetzt) - die Zeile sagt
             * schon "nicht gelöscht"; sonst stand in es/pt "… – nothing deleted" hinter dem übersetzten Grund */
            static const char *const ANH[] = { " – nothing deleted", " – nichts gelöscht", " - nothing deleted", " - nichts gelöscht" };
            for (size_t w = 0; w < sizeof ANH / sizeof ANH[0]; w++) { size_t l = strlen(ANH[w]); if (n > l && !memcmp(r + n - l, ANH[w], l)) { n -= l; break; } }
        }
        if (n >= sizeof erg[i].grund) { n = sizeof erg[i].grund - 1; while (n && ((unsigned char)r[n] & 0xC0) == 0x80) n--; }
        if (n) { memcpy(erg[i].grund, r, n); erg[i].grund[n] = 0; } else erg_wartet = i;
        break;
    }
    pthread_mutex_unlock(&erg_m);
}
static void erg_erfassen(void)   /* Arbeitsfaden */
{
    int nr = A.lf_nr; const eintrag *f = A.lf_f;
    if (!f || nr <= 0 || nr == erg_nr) return;
    pthread_mutex_lock(&erg_m);
    if (nr == 1 || nr < erg_nr) { erg_n = 0; erg_fe = A.lf_fehler; erg_un = A.lf_unv; erg_gs = K->PS4_GESCHUETZT; }   /* neuer Löschlauf */
    else erg_abschliessen(A.lf_fehler, A.lf_unv, K->PS4_GESCHUETZT);
    if (!erg) erg = calloc(ERG_MAX, sizeof *erg);
    if (erg && erg_n < ERG_MAX) {
        erg_zeile *e = &erg[erg_n++];
        arena *x = arena_neu(); name_und_teil(x, f, e->name, sizeof e->name, e->teil, sizeof e->teil); snprintf(e->schl, sizeof e->schl, "%s", erg_schluessel(x, f));
        /* Codex-Prüfung 357 (P3): passt der Name nicht ganz hinein, wird nicht abgeglichen - sonst begänne der Grund mitten im Namen */
        if (f->Text && strlen(f->Text) < sizeof e->text) snprintf(e->text, sizeof e->text, "%s", f->Text); else e->text[0] = 0;
        e->grund[0] = 0;
        { const char *bk = bild_kennung_in(x, f); snprintf(e->bild, sizeof e->bild, "%s", bk ? bk : ""); }   /* 1.3 */
        arena_frei(x);
        e->b = f->Bytes; e->hat_b = f->HatGroesse; e->kat = f->Kat; e->zustand = 0; e->video = f->AufnVideo;
    }
    erg_nr = nr;
    pthread_mutex_unlock(&erg_m);
}
/* NEU 1.4 (PS5-Test da_Chris86 28.11.2026 14:45: der Ring blieb bei 80 %, dann kam "Löschung abgeschlossen - PS5 Cleanup jetzt auch
 * entfernen?", erst nach der Antwort lief er auf 100 %): nach einem Löschlauf geht der Ring VOR der ersten Frage auf 100 % (ring_auf_100),
 * nicht erst in ui_fertig. Nur Anzeige. ring_offen: ein Löschlauf hat den Ring gezeigt; ring_da: er steht schon auf 100 (Arbeitsfaden). */
static bool ring_offen, ring_da;
static void ring_nach_loeschen(void)   /* Arbeitsfaden: nach dem Löschen, vor der Frage bzw. dem Abschluss */
{
    if (!ring_offen || A.loescht) return;
    ring_offen = false;
    if (K->anhalten || K->abbruch) return;
    pthread_mutex_lock(&G.m); G.unbestimmt = false; G.prozent = 100; pthread_mutex_unlock(&G.m);
    ring_auf_100(1);
    ring_da = true;
}
static void ui_stand(void *c, const char *t, double p)
{
    (void)c;
    if (A.loescht) { erg_erfassen(); ring_offen = true; ring_da = false; }   /* NEU 1.1; 1.4: ring_offen */
    pthread_mutex_lock(&G.m);
    if (t) snprintf(G.stand, sizeof G.stand, "%s", t);
    if (p == ABLAUF_UNBESTIMMT) G.unbestimmt = true;
    else if (p >= 0) { G.unbestimmt = false; G.prozent = p; }
    pthread_mutex_unlock(&G.m);
    neu_zeichnen_bald();                           /* 1.0.8 (4.7) */
#ifdef VORSCHAU   /* NEU 1.0.8 (4.5): PC-Vorschau - Löschen sichtbar langsam, damit Bilder der Seite "Löschen läuft" möglich sind */
    static int langsam = -1; if (langsam < 0) { const char *e = getenv("VORSCHAU_LANGSAM"); langsam = e ? atoi(e) : 0; }
    if (langsam > 0 && t && (txt_beginnt(t, T("Lösche Eintrag ", "Deleting entry ")) || txt_beginnt(t, T("SIMULATION · prüfe Eintrag ", "SIMULATION · checking entry ")))) SDL_Delay((Uint32)langsam);
    if (langsam > 0 && t && p == ABLAUF_UNBESTIMMT && txt_beginnt(t, T("Schaue nach, was auf der PS5 liegt", "Scanning what is on the PS5"))) SDL_Delay((Uint32)(langsam > 2000 ? 40000 : langsam * 20));   /* Seite "Nachschauen läuft"; 1.6: höchstens 40 s (lange Einträge beim Löschen nachstellen) */
#endif
}
static void warte_antwort(void)
{
    G.dlg_nr++; G.beantwortet = false; neu_zeichnen();
    while (!G.beantwortet) pthread_cond_wait(&G.c, &G.m);
    G.art = D_KEINER; neu_zeichnen();
}
static void dialog_frei(void) { free(G.titel); free(G.text); free(G.sicher); free(G.gef); G.titel = G.text = G.sicher = G.gef = NULL; }
static bool ui_wahl(void *c, const char *text, const char *titel, const char *sicher, const char *gef)
{
    (void)c;
    ring_nach_loeschen();   /* NEU 1.4: erst 100 %, dann die Frage (während des Löschens - A.loescht - nicht) */
    pthread_mutex_lock(&G.m);
    dialog_frei(); G.titel = dup(titel); G.text = dup(text); G.sicher = dup(sicher); G.gef = dup(gef);
    G.bestaetigen = titel && !strcmp(titel, T("Endgültig löschen?", "Delete permanently?"));
    G.art = D_WAHL; warte_antwort();
    bool w = G.wahl;
    pthread_mutex_unlock(&G.m);
    return w;
}
static char antwort_text[256];
static const char *ui_text(void *c, const char *text, const char *titel)
{
    (void)c;
    pthread_mutex_lock(&G.m);
    dialog_frei(); G.titel = dup(titel); G.text = dup(text); G.eingabe[0] = 0;
    G.bestaetigen = titel && !strcmp(titel, T("Endgültig löschen?", "Delete permanently?"));
    G.art = D_TEXT; warte_antwort();
    bool ok = G.eingabe_ok;
    /* te.Text.Trim() */
    const char *s = G.eingabe; while (*s == ' ') s++;
    snprintf(antwort_text, sizeof antwort_text, "%s", s);
    size_t l = strlen(antwort_text); while (l && antwort_text[l - 1] == ' ') antwort_text[--l] = 0;
    pthread_mutex_unlock(&G.m);
    return ok ? antwort_text : NULL;
}
static void ui_fertig(void *c, const char *kopf, bool ok, const char *frei, const char *sm)
{
    (void)c;
    /* NEU 1.4: der Ring der Seite "Wird gelöscht" geht vor dem Abschluss auf 100 % (siehe ring_auf_100) - nicht nach "Anhalten".
     * Ohne Abfrage von loeschseite (gehört dem Hauptfaden - Codex-Prüfung 552); ui_fertig kommt nur am Ende eines Löschlaufs. */
    if (!K->anhalten && !K->abbruch && !ring_da) {   /* 1.4: stand er schon vor der Frage auf 100, nicht nochmal warten */
        pthread_mutex_lock(&G.m); G.unbestimmt = false; G.prozent = 100; pthread_mutex_unlock(&G.m);
        ring_auf_100(1);
    }
    ring_offen = ring_da = false;
#ifdef MITSCHNITT
    ms_speicher("FERTIG");                         /* NEU 1.0.8 (2.7): freier Speicher nach der Arbeit */
#endif
    rm_loeschen_merken();   /* NEU 1.0.7: QR-Rückmeldung - der Kern ruht hier (Arbeitsfaden, vor G.m) */
    pthread_mutex_lock(&erg_m);   /* NEU 1.1 */
    erg_abschliessen((int)K->FEHLER_ZAHL, K->UNVERAENDERT.n, K->PS4_GESCHUETZT); erg_nr = 0;
    if (K->anhalten) {   /* Codex-Prüfung 339 (P2): nach "Anhalten" kommen die übrigen gewählten Einträge nicht mehr dran - sie stehen als "unverändert" in der Liste */
        if (!erg) erg = calloc(ERG_MAX, sizeof *erg);
        arena *x = arena_neu();
        for (int i = 0; erg && i < K->Funde.n && erg_n < ERG_MAX; i++) {
            const eintrag *f = K->Funde.e[i]; if (!f->Wahl || f->SmDatei) continue;
            const char *sl = erg_schluessel(x, f); bool da = false;
            for (int j = 0; j < erg_n && !da; j++) da = !strcmp(erg[j].schl, sl);
            if (da) continue;
            erg_zeile *e = &erg[erg_n++];
            name_und_teil(x, f, e->name, sizeof e->name, e->teil, sizeof e->teil); snprintf(e->schl, sizeof e->schl, "%s", sl);   /* 1.9: anzeige_name */
            { const char *bk = bild_kennung_in(x, f); snprintf(e->bild, sizeof e->bild, "%s", bk ? bk : ""); }   /* 1.3 */
            e->b = f->Bytes; e->hat_b = f->HatGroesse; e->kat = f->Kat; e->zustand = 3; e->video = f->AufnVideo;
            e->text[0] = 0; snprintf(e->grund, sizeof e->grund, "%s", T("nach „Anhalten“ nicht mehr drangekommen", "not reached after \"Stop\""));
        }
        arena_frei(x);
    }
    pthread_mutex_unlock(&erg_m);
    pthread_mutex_lock(&G.m);
    free(G.f_kopf); free(G.f_frei); free(G.f_sm);
    G.f_kopf = dup(kopf); G.f_frei = dup(frei); G.f_sm = dup(sm); G.f_ok = ok; G.bestaetigen = false;
    G.art = D_FERTIG; warte_antwort();
    pthread_mutex_unlock(&G.m);
}
static void ui_fehler(void *c, const char *t)
{
    (void)c;
    pthread_mutex_lock(&G.m);
    dialog_frei(); G.titel = dup("PS5 Cleanup"); G.text = dup(t); G.bestaetigen = false; G.info = G.info_ok = false;
    G.art = D_FEHLER; warte_antwort();
    pthread_mutex_unlock(&G.m);
}
static void ui_liste_neu(void *c) { (void)c; neu_zeichnen(); }
/* NEU 2.1 (F-126): blendet ein anderes Programm die installierten Spiele gerade aus (plattform_spiele_verdeckt), abwarten - höchstens eine Minute. Ohne Spiele in
 * /user/app hielte PS5 Cleanup ihre Daten für Reste. true = die Spiele sind zu sehen. Der Text nennt am Ende, was zu tun ist */
static const char *verdeckt_text(int wann)   /* 0 = noch nichts getan, 1 = nach dem Löschen, 2 = mitten im Zurückholen (Prüfung 815 P3) */
{
    if (wann == 1) return T("Ein anderes Programm blendet deine installierten Spiele gerade aus, zum Beispiel PS4Mount oder der Home Screen Manager. Das Löschen ist fertig. Nur die neue Liste zeigt PS5 Cleanup jetzt nicht, sie wäre falsch.\n\nStarte die PS5 neu und schaue dann noch einmal nach.",
                            "Another program is hiding your installed games right now, for example PS4Mount or Home Screen Manager. Deleting is finished. PS5 Cleanup just does not show the new list now because it would be wrong.\n\nRestart the PS5 and then scan again.");
    if (wann == 2) return T("Ein anderes Programm blendet deine installierten Spiele gerade aus, zum Beispiel PS4Mount oder der Home Screen Manager. Damit nichts an der falschen Stelle landet, hört PS5 Cleanup hier auf. Was schon zurückgeholt ist, bleibt.\n\nStarte die PS5 neu und hole den Rest dann noch einmal zurück.",
                            "Another program is hiding your installed games right now, for example PS4Mount or Home Screen Manager. So that nothing ends up in the wrong place, PS5 Cleanup stops here. What has already been restored stays.\n\nRestart the PS5 and then restore the rest again.");
    return T("Ein anderes Programm blendet deine installierten Spiele gerade aus, zum Beispiel PS4Mount oder der Home Screen Manager. Damit nichts schiefgeht, macht PS5 Cleanup jetzt nicht weiter. An deinen Spielen und Daten wurde nichts verändert.\n\nStarte die PS5 neu und versuche es dann noch einmal.",
             "Another program is hiding your installed games right now, for example PS4Mount or Home Screen Manager. So that nothing goes wrong, PS5 Cleanup stops here. Your games and data were not changed.\n\nRestart the PS5 and then try again.");
}
static Uint32 verdeckt_warten_ms(void)
{
#ifdef VORSCHAU
    const char *e = getenv("VORSCHAU_VERDECKT_MS"); if (e && *e) return (Uint32)atoi(e);
#endif
    return 60000;
}
static bool spiele_sichtbar_abwarten(void)
{
    char von[256] = "";
    if (!plattform_spiele_verdeckt(von, sizeof von)) return true;
    char z[400]; snprintf(z, sizeof z, TP("Die installierten Spiele sind gerade ausgeblendet (%s liegt über /user/app) – warte bis zu 60 s.", "The installed games are hidden right now (%s covers /user/app) – waiting up to 60 s."), von);
    ui_log(NULL, z);
    ui_stand(NULL, T("Ein anderes Programm trägt gerade Spiele ein – warte darauf …", "Another program is registering games right now – waiting for it …"), ABLAUF_BALKEN_GLEICH);
    Uint32 t0 = SDL_GetTicks();
    while (SDL_GetTicks() - t0 < verdeckt_warten_ms()) {
        SDL_Delay(250);
        if (A.abbrechbar && K->abbruch) return true;   /* Zurückholen: der Nutzer hat abgebrochen - der Aufrufer hört auf */
        if (!plattform_spiele_verdeckt(von, sizeof von)) {
            SDL_Delay(1000);   /* Sonys Dienst schreibt gleich danach noch in seine Listen */
            if (plattform_spiele_verdeckt(von, sizeof von)) continue;
            snprintf(z, sizeof z, TP("Die installierten Spiele sind wieder zu sehen (nach %u s).", "The installed games are visible again (after %u s)."), (unsigned)((SDL_GetTicks() - t0) / 1000)); ui_log(NULL, z);
            return true;
        }
    }
    ui_log(NULL, TP("Die installierten Spiele bleiben ausgeblendet – PS5 Cleanup macht nicht weiter.", "The installed games stay hidden – PS5 Cleanup does not continue."));
    return false;
}
/* NEU 1.9 (Sichern und Wiederherstellen): Meldung mit nur "OK" - Seite wie ein Fehler, aber blau (geklappt) bzw. gelb (ging nicht) */
static void ui_si_meldung(void *c, const char *kopf, bool ok, const char *t)
{
    (void)c;
    if (A.sicher_still) return;   /* 1.9 (da_Chris86 20.12.2026 10:48): fehlerfrei gesichert - keine Meldung, zurück zur Startseite (sp_tick: kurzer Hinweis) */
    pthread_mutex_lock(&G.m);
    dialog_frei(); G.titel = dup(kopf); G.text = dup(t); G.bestaetigen = false; G.info = true; G.info_ok = ok;
    G.art = D_FEHLER; warte_antwort();
    G.info = G.info_ok = false;
    pthread_mutex_unlock(&G.m);
}
/* NEU 2.1 (F-126): eigene Seite statt "Es ist ein Fehler aufgetreten" - auch beim stillen Sichern */
static void verdeckt_melden(int wann)
{
    bool still = A.sicher_still; A.sicher_still = false;
    ui_si_meldung(NULL, T("Installierte Spiele gerade ausgeblendet", "Installed games are hidden right now"), false, verdeckt_text(wann));
    A.sicher_still = still;
}
/* da_Chris86 30.10.2026 09:01: keine Frage "automatisch neu starten?" mehr vor dem Löschen - am Ende wird immer ausgeschaltet (Knopf) */
static int dlg_fokus, dlg_scroll;
/* NEU 1.0.6 (da_Chris86 28.10.2026): Auswahl am Ende der Bereinigung: 0 = zurück zur Liste (○), 1 Beenden, 2 Neu starten.
 * Ausgeführt wird erst, wenn der Arbeitsfaden fertig ist (main-Schleife). */
static volatile int nach_aktion;
static volatile bool ende_kommt;   /* NEU 1.4 (PS5-Test 25.11.2026 22:51): Beenden/Neustart läuft - bis zum Ende keine Seite mehr (die App zeigte kurz die Startseite) */
static volatile bool neustart_pflicht;   /* NEU 1.0.10 (da_Chris86 14.11.2026 12:10, PS5-Test: Absturz beim Start nach dem Löschen des Payload Managers): am Ende startet die PS5 neu, auch bei "Beenden" */
static int ende_hinweis;   /* NEU 1.0.7: ○ am Ende gedrückt - Hinweis (1 neu starten, 2 + Datenbank) beim Beenden als Benachrichtigung */
static void antworten(bool wahl, bool eingabe_ok)
{
    pthread_mutex_lock(&G.m);
    /* Prüfung 754 (P3-1): schon beantwortet und vom Arbeitsfaden noch nicht abgeholt - die erste Wahl gilt (wie fd_antworten). Zwei gestaute Tasten
     * zur selben Frage machten sonst aus "Ja" ein "Nein" oder umgekehrt */
    if (G.beantwortet) { pthread_mutex_unlock(&G.m); return; }
    dlg_fokus = 0; dlg_scroll = 0;           /* die nächste Frage beginnt wieder beim sicheren Knopf */
    G.wahl = wahl; G.eingabe_ok = eingabe_ok; G.beantwortet = true;
    pthread_cond_broadcast(&G.c);
    pthread_mutex_unlock(&G.m);
}

