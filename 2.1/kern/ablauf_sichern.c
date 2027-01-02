/* PS5 Cleanup - gemeinsamer C-Kern
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * ablauf_sichern.c - NEU 1.9 (16.12.2026, doku/ENTWURF_SICHERN_WIEDERHERSTELLEN_1.9.md, Bauplan Schritt C): die Abläufe
 * "Sichern" und "Zurückholen". Gearbeitet wird nur über die Zugriffsschicht (SITE SICHERN-DATEI, ZURUECK-*, DB-*, PS4TR-*,
 * PKG-INSTALL ...) - in der Simulation also nur "auf dem Papier".
 *
 * Aufbau der Sicherung auf dem Ziel (USB-Laufwerk /mnt/usbN oder M.2 /mnt/ext1):
 *   PS5-Cleanup-Sicherung/<Konsole>/inhalt.json                 Inhaltsliste (kern_sicherung_json)
 *   PS5-Cleanup-Sicherung/<Konsole>/staende/<Nr>-<Zeit>/<Pfad>  Dateien eines Stands, Pfad wie auf der Konsole
 * Je Eintrag bleiben der neueste Stand und der davor; ein dritter verdrängt den ältesten (dessen Ordner wird gelöscht).
 * Neueres auf der Konsole wird beim Zurückholen nie still überschrieben (SI_NEUER nur, wenn der Nutzer es selbst anhakt).
 */
#include "ablauf.h"
#include "cJSON.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <pthread.h>

#define KN (a->K)
#define AR (a->K->a)
#define FUER_ALLE(f) for (int _i = 0; _i < KN->Funde.n; _i++) for (eintrag *f = KN->Funde.e[_i]; f; f = NULL)
#define SI_WURZEL "/PS5-Cleanup-Sicherung"
#define SI_RESERVE ABLAUF_SI_RESERVE   /* so viel bleibt auf dem Ziel immer frei (ablauf.h - die Seite rechnet gleich) */

const char *(*kern_konsole_kennung)(arena *a) = NULL;

static void logz(ablauf *a, const char *t) { if (a->ui.log) a->ui.log(a->ui.ctx, t); }
static void stand(ablauf *a, const char *t, double p) { if (a->ui.stand) a->ui.stand(a->ui.ctx, t, p); }
static bool frage_wahl(ablauf *a, const char *text, const char *titel, const char *sicher, const char *gefaehrlich)
{
    bool w = a->ui.frage_wahl ? a->ui.frage_wahl(a->ui.ctx, text, titel, sicher, gefaehrlich) : false;
    /* NEU 1.9 (Prüfung 732 C1.4, da_Chris86 23.12.2026: alles ins Protokoll): jede Frage mit der gewählten Taste - Titel und Taste wie angezeigt */
    logz(a, a_fmt(AR, TP("Frage „%s“ – Antwort: %s", "Question “%s” – answer: %s"), titel ? titel : "", w ? (gefaehrlich ? gefaehrlich : "2") : (sicher ? sicher : "1")));
    return w;
}
/* NEU 1.9 (Entwurf Sichern D: "Wahl USB/M.2 steht als Frage mit roter zweiter Taste - noch ändern"): zwei gleichwertige Wege, nichts Gefährliches */
static bool frage_wahl_neutral(ablauf *a, const char *text, const char *titel, const char *eins, const char *zwei)
{ a->wahl_neutral = true; bool w = frage_wahl(a, text, titel, eins, zwei); a->wahl_neutral = false; return w; }
static void merk_ende(ablauf *a);
static void melden(ablauf *a, const char *kopf, bool ok, const char *text)
{
    merk_ende(a);   /* NEU 1.9: der Lauf ist zu Ende, bevor die Meldung wartet - sonst bliebe die Merkdatei liegen, solange sie offen ist */
    logz(a, VERB(AR, TP("Meldung: ", "Message: "), kopf ? kopf : "", " – ", text ? text : ""));   /* Prüfung 732 C1.4: wie angezeigt */
    if (a->ui.meldung) a->ui.meldung(a->ui.ctx, kopf, ok, text);
    else if (a->ui.fertig) a->ui.fertig(a->ui.ctx, kopf, ok, text, NULL);
}
static antwort bef(ablauf *a, const char *b, const char *p) { zugriff *S = KN->S->z; antwort r = S->befehl(S, AR, b, p); sitzung_ablehnung_merken(b, p, r); return r; }   /* NEU 2.1: Ablehnungen merken */
/* NEU 1.9 (Härtetest .102 19.12.2026, Prüfung 707 P2-1): Befehl mit eigenem Speicher - je Datei blieben sonst rund 2,5 KB bis zum Ende
 * liegen (50.000 Dateien: über 100 MB; geht der Speicher aus, bricht PS5 Cleanup ab) */
static antwort bef_in(ablauf *a, arena *ar, const char *b, const char *p) { zugriff *S = KN->S->z; antwort r = S->befehl(S, ar, b, p); sitzung_ablehnung_merken(b, p, r); return r; }
/* NEU 1.9 (Härtetest .102 19.12.2026: beim Sichern von 100 Apps belegte PS5 Cleanup bis 570 MB, kurz danach ging die Konsole aus): die
 * Speicherbremse seit 1.0.7 (PS5 Cleanup selbst über 150 MB oder Sonys freier Speicher unter 100 MB, app/plattform_ps5.c speicher_knapp)
 * galt nur beim Nachschauen. Jetzt auch hier - sauber anhalten wie beim Abbrechen: bisher Gesichertes bzw. Zurückgeholtes bleibt. */
/* NEU 1.9 (PC-Test test_sicherung_gross 19.12.2026: Zurückholen von 15.000 Dateien belegte 78 MB - bei den 50.000 der Testkonsole wären
 * es über 250 MB, die Bremse hielte jedes Zurückholen an): Dateilisten, die nur zum Vergleichen gebraucht werden (Vergleich beim
 * Zurückholen, Überblick, unveränderte Einträge beim Sichern), entstehen in einem eigenen Speicher (SAR), der danach frei wird. */
static arena *SAR = NULL;
/* dazu (PC-Test 19.12.2026: nach vier Läufen ohne Nachschauen lagen 28 MB alter Inhaltslisten im Speicher): was nur während eines
 * Sicherungslaufs gebraucht wird (gelesene Inhaltsliste, Dateilisten der zu kopierenden Einträge), liegt im Speicher dieses Laufs */
static arena *SAR_LAUF = NULL;
#define SA (SAR ? SAR : SAR_LAUF ? SAR_LAUF : AR)
/* 1.9 (.102 19.12.2026 21:27): Liste zum Zurückholen (gelesene Inhaltsliste + Zeilen) - gehört dem Auftrag; die Oberfläche zeigt die Zeilen,
 * solange sie offen ist. Frei: ablauf_rueck_frei() im Hauptfaden, wenn die Liste zu ist und kein Auftrag läuft (oder beim nächsten Auftrag). */
static arena *RUECK_AR = NULL;
void ablauf_rueck_frei(void) { if (RUECK_AR) { arena_frei(RUECK_AR); RUECK_AR = NULL; } }
const char *ablauf_version = "";   /* NEU 2.1: setzt das Programm (app/app.c VERSION_HAUPT) */
static char BREMSE_GRUND[160];   /* "" = keine Bremse in diesem Lauf (PC-Test test_sicherung_gross: ohne Meldung am Bildschirm) */
static bool speicher_halt(ablauf *a)
{
    const char *g = NULL;
    if (KN->abbruch || !zugriff_speicher_knapp || !zugriff_speicher_knapp(&g)) return false;
    snprintf(BREMSE_GRUND, sizeof BREMSE_GRUND, "%s", g ? g : "");
    logz(a, VERB(AR, TP("SICHERHEITSSTOPP – Arbeitsspeicher knapp (", "SAFETY STOP – memory low ("), g ? g : "",
                 TP("). Angehalten.", "). Stopped.")));
    KN->abbruch = true;
    return true;
}
static const char *zs2(arena *ar, const char *x, const char *y) { char t[2] = { ZS_TRENNER, 0 }; return VERB(ar, x, t, y); }
static const char *zs3(arena *ar, const char *x, const char *y, const char *z) { char t[2] = { ZS_TRENNER, 0 }; return VERB(ar, x, t, y, t, z); }
static bool trophae_pfad(const char *p, char konto[9]);
static bool beginnt(const char *p, const char *q) { return strncmp(p, q, strlen(q)) == 0; }

/* ---- Ziele ---------------------------------------------------------------------------------------------------------- */

static const char *konsole(ablauf *a)
{
    const char *k = kern_konsole_kennung ? kern_konsole_kennung(AR) : NULL;
    return k && *k ? k : "PS5";
}
const char *ablauf_sicherung_ordner(ablauf *a, const char *wurzel) { return VERB(AR, wurzel, SI_WURZEL "/", konsole(a)); }

int ablauf_sicherung_ziele(ablauf *a, ablauf_ziel *z, int max)
{
    static const char *const W[] = { "/mnt/usb0", "/mnt/usb1", "/mnt/usb2", "/mnt/usb3", "/mnt/usb4", "/mnt/usb5", "/mnt/usb6", "/mnt/usb7", M2, NULL };
    int n = 0;
    if (!KN->S) return 0;
    for (int i = 0; W[i] && n < max; i++) {
        antwort r = bef(a, BEF_FREI_FRAGE, W[i]);
        if (r.code != 200) continue;
        z[n].wurzel = W[i]; z[n].ort = kern_pfad_ort(W[i]); z[n].frei = atoll(r.text + 4);
        antwort c = KN->S->z->cwd(KN->S->z, AR, ablauf_sicherung_ordner(a, W[i]));
        z[n].hat_sicherung = c.code == 250;
        n++;
    }
    return n;
}

/* ---- Dateien eines Eintrags auf der Konsole ------------------------------------------------------------------------- */

typedef struct { si_datei *d; int n, cap; } siliste;
static void d_dazu(arena *ar, siliste *l, const si_datei *d)
{
    if (l->n == l->cap) {
        int c = l->cap ? l->cap * 2 : 32;
        si_datei *neu = a_hole(ar, sizeof(si_datei) * (size_t)c);
        if (l->n) memcpy(neu, l->d, sizeof(si_datei) * (size_t)l->n);
        l->d = neu; l->cap = c;
    }
    l->d[l->n++] = *d;
}
/* STAT?: "200 f|d <Größe> <Modus> <uid> <gid> <Zeit>" */
/* NEU 1.9 (Pruefung 701 P3-6): dreiwertig - 1 = da, 0 = sicher nicht da (550), -1 = unklar (451 Lesefehler o. a.).
 * Ein Lesefehler darf NIE als "fehlt" gelten (sonst wuerde eine vorhandene Trophaeen-Datei ueberschrieben). d ist danach immer gesetzt (0 bei !=1). */
static int stat_holen(ablauf *a, const char *p, si_datei *d)
{
    antwort r = bef_in(a, SA, BEF_STAT_FRAGE, p);
    char art = 0; unsigned mo = 0, u = 0, g = 0; long long gr = 0, zeit = 0;
    memset(d, 0, sizeof *d);
    if (r.code == 200 && sscanf(r.text, "200 %c %lld %o %u %u %lld", &art, &gr, &mo, &u, &g, &zeit) == 6) {
        d->pfad = a_kopie(SA, p); d->ordner = art == 'd'; d->groesse = d->ordner ? 0 : gr; d->modus = mo; d->uid = u; d->gid = g; d->zeit = zeit;
        return 1;
    }
    return r.code == 550 ? 0 : -1;
}
static bool pfad_in(const sliste *l, const char *p) { for (int i = 0; i < l->n; i++) if (!strcmp(l->e[i], p)) return true; return false; }
/* NEU 1.9 (Prüfung 703 P2-2): was beim Sammeln nicht lesbar war - vorher fehlte es still, und der Eintrag zählte als "gesichert" */
static int SAMMEL_FEHLER = 0;
static bool SAMMEL_LOG = false;
static void sammel_fehler(ablauf *a, const char *was, const char *p)
{
    SAMMEL_FEHLER++;
    if (SAMMEL_LOG && SAMMEL_FEHLER <= 5) logz(a, VERB(AR, "      ", was, p));
}
static void sammeln(ablauf *a, const char *p, siliste *l, int tiefe)
{
    si_datei d;
    int s = stat_holen(a, p, &d);
    if (s != 1) { if (s < 0) sammel_fehler(a, TP("nicht lesbar: ", "not readable: "), p); return; }   /* P3-6: Lesefehler nicht wie "da" behandeln */
    d_dazu(SA, l, &d);
    if (!d.ordner) return;
    if (tiefe >= 32) { sammel_fehler(a, TP("zu tief verschachtelt: ", "nested too deep: "), p); return; }
    kdliste k = {0};
    antwort lr = KN->S->z->liste(KN->S->z, SA, p, &k); if (lr.code != 226) { sitzung_ablehnung_merken("LIST", p, lr); sammel_fehler(a, TP("Ordner nicht lesbar: ", "folder not readable: "), p); return; }
    for (int i = 0; i < k.n; i++) {
        if (k.e[i].link || !strcmp(k.e[i].name, ".") || !strcmp(k.e[i].name, "..")) continue;
        sammeln(a, VERB(SA, p, "/", k.e[i].name), l, tiefe + 1);
    }
}
/* die Pfade eines Eintrags aus seinem Schlüssel "<Bereich>:<Pfad>|<Pfad>..." */
static sliste schluessel_pfade(arena *ar, const char *s)
{
    sliste l = {0};
    const char *p = strchr(s, ':');
    if (!p) return l;
    p++;
    while (*p) {
        const char *e = strchr(p, '|');
        size_t n = e ? (size_t)(e - p) : strlen(p);
        if (n) sl_add(ar, &l, a_kopie_n(ar, p, n));
        p += n; if (*p == '|') p++;
    }
    return l;
}
/* NEU 1.9 (Prüfung 704 P1): was beim Vergleichen auf der PS5 gelesen wird - die Pfade des Schlüssels und dazu jede Wurzel des Stands,
 * die nicht darunter liegt (der mitgesicherte App-Datenspeicher /user/download/<Kennung>; der Schlüssel bleibt wie bei älteren Sicherungen) */
static bool unter_pfad(const char *p, const char *w) { size_t n = strlen(w); return !strncmp(p, w, n) && (p[n] == 0 || p[n] == '/'); }
static sliste vergleich_pfade(arena *ar, const si_eintrag *e)
{
    sliste p = schluessel_pfade(ar, e->schluessel);
    for (int j = 0; e->sn > 0 && j < e->s[0].dn; j++) {
        const char *d = e->s[0].d[j].pfad;
        if (!d || !*d) continue;
        bool drin = false;
        for (int i = 0; i < p.n && !drin; i++) drin = unter_pfad(d, p.e[i]);
        if (drin) continue;
        const char *w = d;   /* die oberste Stufe dieses Teils, die im Stand selbst vorkommt */
        for (int k = 0; k < e->s[0].dn; k++) { const char *o = e->s[0].d[k].pfad; if (o && strlen(o) < strlen(w) && unter_pfad(d, o)) w = o; }
        if (zugriff_sicherung_zurueck_ok(w)) sl_add(ar, &p, w);
    }
    return p;
}
static siliste konsole_stand(ablauf *a, const sliste *pfade)
{
    siliste l = {0};
    for (int i = 0; i < pfade->n; i++) sammeln(a, pfade->e[i], &l, 0);
    return l;
}
/* NEU 1.9 (da_Chris86 21.12.2026 17:09: "immer zäher und langsamer"): eine Datei des gesicherten Stands nach ihrem Pfad finden. Bisher wurde
 * jede Datei mit jeder verglichen - bei Einträgen mit Tausenden Dateien (Playden-Spielordner) Millionen Vergleiche. Jetzt einmal sortiert,
 * dann gesucht. Bei gleichem Pfad (kommt nicht vor) gilt wie bisher die erste. */
typedef struct { const si_datei **p; int n; } si_index;
static int si_pfad_vgl(const void *x, const void *y)
{
    const si_datei *a = *(const si_datei *const *)x, *b = *(const si_datei *const *)y;
    int c = strcmp(a->pfad, b->pfad);
    return c ? c : (a < b ? -1 : a > b);   /* gleicher Pfad: die frühere zuerst */
}
static si_index si_index_neu(const si_stand *s)
{
    si_index x = { NULL, 0 };
    if (s->dn <= 0) return x;
    x.p = malloc(sizeof *x.p * (size_t)s->dn);
    if (!x.p) return x;
    for (int i = 0; i < s->dn; i++) x.p[i] = &s->d[i];
    qsort(x.p, (size_t)s->dn, sizeof *x.p, si_pfad_vgl);
    x.n = s->dn;
    return x;
}
static const si_datei *si_finde(const si_index *x, const si_stand *s, const char *pfad)
{
    if (!x->p) { for (int i = 0; i < s->dn; i++) if (!strcmp(s->d[i].pfad, pfad)) return &s->d[i]; return NULL; }   /* kein Speicher: wie bisher */
    int lo = 0, hi = x->n;   /* die erste mit diesem Pfad */
    while (lo < hi) { int m = lo + (hi - lo) / 2; if (strcmp(x->p[m]->pfad, pfad) < 0) lo = m + 1; else hi = m; }
    return lo < x->n && !strcmp(x->p[lo]->pfad, pfad) ? x->p[lo] : NULL;
}
/* gleich wie der gesicherte Stand nach Pfad, Größe und Zeit (ohne alles neu zu lesen)? */
static bool wie_gesichert(const si_stand *s, const siliste *l)
{
    if (s->dn != l->n) return false;
    si_index x = si_index_neu(s); bool ok = true;
    for (int j = 0; j < l->n && ok; j++) {
        const si_datei *g = si_finde(&x, s, l->d[j].pfad);
        if (!g || g->ordner != l->d[j].ordner) ok = false;
        else if (!g->ordner && (g->groesse != l->d[j].groesse || g->zeit != l->d[j].zeit)) ok = false;
    }
    free(x.p);
    return ok;
}
/* NEU 2.0 (B5/B10): Sicherungen bis 1.9 hielten die Aufnahmen eines Spiels als EINEN Eintrag (Ordner photo|video/<App>/<Kennung>). Seit 2.0 ist
 * jede Aufnahme ein eigener Eintrag. Liegt eine Aufnahme unverändert (Größe, Zeit) in so einem alten Eintrag, gilt sie als gesichert - sonst
 * würde nach dem Update jede Aufnahme noch einmal kopiert. Zurückgeholt wird der alte Eintrag weiter als Ganzes. Nur Einträge, deren Schlüssel
 * Ordner nennt (alte Art), und nur mit derselben Spielkennung. Das Verzeichnis eines Stands bleibt für die nächste Aufnahme liegen (meist
 * dasselbe Spiel); aufn_alt_frei zu Beginn jedes Laufs. */
static const si_stand *aufn_alt_s; static si_index aufn_alt_x;
static void aufn_alt_frei(void) { free(aufn_alt_x.p); aufn_alt_x.p = NULL; aufn_alt_x.n = 0; aufn_alt_s = NULL; }
static bool aufn_alt_ordner(const char *schl)   /* "4:/a/b|/c/d": kein Pfad endet auf eine Datei mit Punkt */
{
    const char *p = strchr(schl, ':');
    for (p = p ? p + 1 : schl; p && *p; ) {
        const char *e = strchr(p, '|'), *z = e ? e : p + strlen(p), *s = p;
        for (const char *q = p; q < z; q++) if (*q == '/') s = q + 1;
        for (const char *q = s; q < z; q++) if (*q == '.') return false;
        p = e ? e + 1 : NULL;
    }
    return true;
}
static bool aufnahme_alt_gesichert(si_inhalt *in, const eintrag *f, const siliste *l)
{
    if (!f->AufnSpiel || f->Kat != 4 || l->n == 0 || strlen(f->AufnSpiel) > 16) return false;
    char nadel[24]; snprintf(nadel, sizeof nadel, "/%s", f->AufnSpiel);
    for (int i = 0; i < in->n; i++) {
        const si_eintrag *e = &in->e[i];
        if (e->kat != 4 || e->sn < 1 || !e->schluessel || !strstr(e->schluessel, nadel) || !aufn_alt_ordner(e->schluessel)) continue;
        if (aufn_alt_s != &e->s[0]) { aufn_alt_frei(); aufn_alt_x = si_index_neu(&e->s[0]); aufn_alt_s = &e->s[0]; }
        bool ok = true;
        for (int j = 0; j < l->n && ok; j++) {
            const si_datei *g = si_finde(&aufn_alt_x, &e->s[0], l->d[j].pfad);
            if (!g || g->ordner != l->d[j].ordner || (!g->ordner && (g->groesse != l->d[j].groesse || g->zeit != l->d[j].zeit))) ok = false;
        }
        if (ok) return true;
    }
    return false;
}
/* Prüfsummen für den Abgleich beim Zurückholen: nur wo Pfad und Größe zum gesicherten Stand passen (sonst ist es ohnehin anders) */
static void pruefsummen(ablauf *a, const si_stand *s, siliste *l)
{
    si_index x = si_index_neu(s);   /* 1.9 (21.12.2026): suchen statt jeder mit jedem */
    for (int j = 0; j < l->n; j++) {
        si_datei *d = &l->d[j];
        if (d->ordner) continue;
        const si_datei *g = si_finde(&x, s, d->pfad);
        if (!g || g->groesse != d->groesse) continue;
        /* NEU 1.9 (da_Chris86 18.12.2026: die Liste beim Zurückholen lud ewig - "Wird verglichen ... 20 %"): gleiche Größe UND gleiche Zeit
         * gilt wie beim Sichern (wie_gesichert) als unverändert - die Prüfsumme aus der Sicherung gilt, die Datei wird nicht gelesen */
        if (g->zeit == d->zeit && g->sha256[0]) { memcpy(d->sha256, g->sha256, 65); continue; }
        antwort r = bef_in(a, SA, BEF_SHA_FRAGE, d->pfad);
        long long n = 0; char h[65] = "";
        if (r.code == 200 && sscanf(r.text, "200 %lld %64s", &n, h) == 2) memcpy(d->sha256, h, 65);
        else sammel_fehler(a, TP("Prüfsumme nicht lesbar: ", "checksum not readable: "), VERB(SA, d->pfad, " (", r.text ? r.text : "-", ")"));   /* Prüfung 733 P3-4 */
    }
    free(x.p);
}

/* ---- Sonys Listen-Zeilen eines Eintrags (als JSON-Text im Stand) ---------------------------------------------------- */

/* Spielstand-Ordner -> Sonys Liste und Spielname; Aufnahme -> Pfad in der Liste ("/av_contents/...") */
static bool spielstand_liste(arena *ar, const char *p, const char **db, const char **titel)
{
    char benutzer[9] = ""; bool pros = false; char t[65] = "";
    if (!zugriff_spielstand_pfad(p, benutzer, &pros, t)) return false;
    *db = VERB(ar, pros ? "/system_data/savedata_prospero/" : "/system_data/savedata/", benutzer, "/db/user/savedata.db");
    *titel = a_kopie(ar, t);
    return true;
}
static bool ist_medium(const char *p)
{
    if (!beginnt(p, "/user/av_contents/")) return false;
    size_t l = strlen(p);
    return !(l > 5 && (!strcmp(p + l - 5, ".meta") || !strcmp(p + l - 4, ".dat") || !strcmp(p + l - 4, ".ext")));
}
/* Prüfung 715 P2-2: war eine Abfrage von Sonys Liste nicht möglich (nicht lesbar, gesperrt), *fehler = true - der Eintrag gilt dann nicht als
 * gesichert (vorher still übergangen: der Stand zählte als "gesichert", beim Zurückholen fehlte der Listeneintrag). 502 = diese Fassung kann
 * Sonys Listen nicht lesen (Simulation) - kein Fehler. */
/* Prüfung 716 P3-3: *fehler bekommt die Antwort der PS5 (ohne Code) - der Grund steht im Protokoll und in der Schlussmeldung; nach dem
 * ersten Fehler wird nichts mehr abgefragt */
#define ZEILEN_FEHLER(r) do { if ((r).code != 200 && (r).code != 502 && !*fehler) { const char *ft = (r).text && (r).text[0] ? (r).text : "?"; \
        ft += (strlen(ft) > 4 && ft[0] >= '0' && ft[0] <= '9' && ft[3] == ' ') ? 4 : 0; *fehler = a_kopie(AR, ft); } } while (0)
/* NEU 2.1 (D5, am Nachbau der .44 gefunden): War Sonys Aufnahmen-Liste beim Nachschauen nicht lesbar, ist das Konto einer Aufnahme unbekannt. Bis 2.0 hieß es
 * trotzdem "gesichert", zurück kam sie nie ("Konto der Aufnahme unbekannt"). Jetzt wird die Liste beim Sichern noch einmal gelesen; hilft das nicht, gilt die
 * Aufnahme ehrlich als nicht gesichert. Nennt die lesbare Liste kein eindeutiges Konto, bleibt es wie bisher. */
static int aufn_sql_konto(const char *sql);   /* weiter unten */
static const char *aufn_liste(ablauf *a, const eintrag *f)   /* Angaben aus Sonys Liste zu dieser Aufnahme, NULL = nicht darin gelesen */
{
    for (int i = 0; i < f->PfadeBasis.n; i++) if (ist_medium(f->PfadeBasis.e[i])) { const char *w = mt_hole(&KN->AUFNAHMEN, f->PfadeBasis.e[i]); if (w) return w; }
    return NULL;
}
static const char *aufn_konto(ablauf *a, const eintrag *f)   /* 8 Hex-Zeichen oder NULL */
{
    if (f->Konto && f->Konto[0]) return f->Konto;
    const char *w = aufn_liste(a, f), *k = w ? strstr(w, ";k=") : NULL;
    return k && strcspn(k + 3, ";") == 8 ? a_kopie_n(AR, k + 3, 8) : NULL;
}
static void aufn_zeile(kern *k, const char *titel, const char *feld, const char *wert)
{ if (titel && feld && wert && !strcmp(feld, "AUFNAHME") && beginnt(titel, "/av_contents/")) mt_setze(k->a, &k->AUFNAHMEN, VERB(k->a, "/user", titel), (void *)a_kopie(k->a, wert)); }
static void aufn_liste_nachlesen(ablauf *a, const pliste *wahl)
{
    bool fehlt = false;
    for (int i = 0; i < wahl->n && !fehlt; i++) { const eintrag *f = wahl->e[i]; fehlt = f->AufnSpiel && !f->AufnRest && !(f->Konto && f->Konto[0]) && !aufn_liste(a, f); }
    if (!fehlt || !KN->appinfo_lesen || KN->simulation) return;
    const bool df = KN->APPDB_FEHLER;
    VERSUCHE { KN->appinfo_lesen(KN, aufn_zeile); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); } ENDE_VERSUCHE;
    KN->APPDB_FEHLER = df;
}
static const char *zeilen_holen(ablauf *a, const eintrag *f, const siliste *l, const char **fehler)
{
    arena *ta = arena_neu();   /* F-101: Fragen und Antworten (je Aufnahme rund 10 KB) bleiben nicht bis zum Programmende liegen */
    cJSON *w = cJSON_CreateArray(); const char *konto = f->AufnSpiel ? aufn_konto(a, f) : NULL;
    for (int i = 0; i < f->PfadeBasis.n && !*fehler; i++) {
        const char *db, *t;
        if (!spielstand_liste(ta, f->PfadeBasis.e[i], &db, &t)) continue;
        antwort r = bef_in(a, ta, BEF_DB_ZEILEN_FRAGE, zs3(ta, "spielstand", db, t)); ZEILEN_FEHLER(r);
        int n = 0; const char *nl = r.code == 200 ? strchr(r.text, '\n') : NULL;
        if (!nl || sscanf(r.text, "200 %d", &n) != 1 || n <= 0) continue;
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "art", "spielstand"); cJSON_AddStringToObject(o, "db", db); cJSON_AddStringToObject(o, "schluessel", t);
        cJSON_AddStringToObject(o, "sql", nl + 1);
        cJSON_AddItemToArray(w, o);
    }
    for (int j = 0; j < l->n && !*fehler; j++) {
        const si_datei *d = &l->d[j];
        if (d->ordner) continue;
        if (ist_medium(d->pfad)) {
            const char *sl = d->pfad + 5;   /* Sonys Liste nennt die Aufnahme ohne "/user" */
            antwort r = bef_in(a, ta, BEF_DB_ZEILEN_FRAGE, zs3(ta, "aufnahme", "/system_data/priv/mms/av_content.db", sl)); ZEILEN_FEHLER(r);
            int n = 0; const char *nl = r.code == 200 ? strchr(r.text, '\n') : NULL;
            if (!nl || sscanf(r.text, "200 %d", &n) != 1 || n <= 0) continue;
            if (f->AufnSpiel && !konto && !aufn_liste(a, f) && aufn_sql_konto(nl + 1) != 0) {   /* NEU 2.1 (D5) */
                *fehler = TP("das Konto der Aufnahme ließ sich nicht feststellen, sie käme nie zurück – nochmal nachschauen und neu sichern",
                             "the account of this capture could not be determined, it could never be restored – scan again and back up again"); break; }
            cJSON *o = cJSON_CreateObject();
            cJSON_AddStringToObject(o, "art", "aufnahme"); cJSON_AddStringToObject(o, "db", "/system_data/priv/mms/av_content.db");
            cJSON_AddStringToObject(o, "schluessel", sl); cJSON_AddStringToObject(o, "sql", nl + 1);
            cJSON_AddItemToArray(w, o);
        }
    }
    for (int i = 0; i < f->PfadeBasis.n && !*fehler; i++) {   /* PS4-Trophäen: Eintrag in der Spiele-Liste des Gesamtzählers */
        if (!zugriff_ps4tr_pfad(f->PfadeBasis.e[i], NULL, NULL)) continue;
        antwort r = bef_in(a, ta, BEF_PS4TR_EINTRAG_FRAGE, f->PfadeBasis.e[i]);   /* F-116: nur noch zum Vergleichen (und für 1.9/2.0) - zurück kommt das Spiel auch ohne, darum nie ein Hindernis */
        if (r.code != 200 && r.code != 502) logz(a, VERB(AR, TP("   Sonys Liste der PS4-Spiele nicht gelesen: ", "   Sony's list of PS4 games not read: "), r.text ? r.text : ""));
        if (r.code != 200 || strlen(r.text) != 4 + 2 * 0x110) continue;
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "art", "ps4tr"); cJSON_AddStringToObject(o, "ordner", f->PfadeBasis.e[i]); cJSON_AddStringToObject(o, "eintrag", r.text + 4);
        cJSON_AddItemToArray(w, o);
    }
    if (konto) {   /* NEU 2.0 (22:24): Konto der Aufnahme laut Sonys Liste - fürs Zurückholen (zeilen_konto) */
        cJSON *o = cJSON_CreateObject(); cJSON_AddStringToObject(o, "art", "konto"); cJSON_AddStringToObject(o, "id", konto); cJSON_AddItemToArray(w, o); }
    const char *r = NULL;
    if (cJSON_GetArraySize(w) > 0) { char *t = cJSON_PrintUnformatted(w); if (t) { r = a_kopie(SA, t); cJSON_free(t); } }
    cJSON_Delete(w); arena_frei(ta);
    return r;
}

/* ---- Inhaltsliste --------------------------------------------------------------------------------------------------- */

static bool inhalt_lesen(ablauf *a, const char *ordner, si_inhalt *in, const char **grund)
{
    memset(in, 0, sizeof *in); *grund = NULL;
    const unsigned char *d = NULL; size_t n = 0;
    arena *ta = arena_neu();   /* Prüfung 707 P2-1: der Text (rund 10 MB bei 50.000 Dateien) wird nur zum Auswerten gebraucht */
    antwort r = KN->S->z->lies(KN->S->z, ta, VERB(ta, ordner, "/inhalt.json"), &d, &n);
    if (r.code != 226) {
        arena_frei(ta);
        /* Prüfung 708 P2: nur "gibt es sicher nicht" heißt "noch keine Sicherung" - ein Lesefehler (USB, Speicher, Rechte) darf nie dazu
         * führen, dass die alte Liste beim nächsten Sichern überschrieben wird und alle älteren Stände nicht mehr zurückzuholen sind */
        si_datei sd;
        if (stat_holen(a, VERB(AR, ordner, "/inhalt.json"), &sd) == 0) return true;   /* noch keine Sicherung */
        *grund = TP("Inhaltsliste der Sicherung ließ sich nicht lesen – nichts verändert", "backup content list could not be read – nothing changed");
        return false;
    }
    bool ok = kern_sicherung_lesen_n(SA, (const char *)d, n, in, grund);   /* 1.9: ohne zweite Kopie (bei 61.000 Dateien 19 MB) */
    arena_frei(ta);
    return ok;
}
static bool inhalt_schreiben(ablauf *a, const char *ordner, const si_inhalt *in)
{
    /* NEU 1.9 (Härtetest .102 19.12.2026: 100 Apps, 50.000 Dateien - der Speicher wuchs beim Sichern stetig auf über 300 MB): die Liste ist
     * dann rund 10 MB Text und wird alle 20 Einträge neu geschrieben - jeder Text blieb bis zum Ende im Speicher. Jetzt ein eigener Bereich,
     * danach wieder frei. */
    arena *ta = arena_neu();
    si_inhalt mit = *in; kern_sicherung_konten_merken(ta, &mit);   /* E-2912-09: auch Konten, die erst in diesem Lauf dazukamen */
    const char *t = kern_sicherung_json(ta, &mit);
    bool ok = false;
    if (t) {
        const char *neu = VERB(ta, ordner, "/inhalt.json.neu");
        bef(a, BEF_SICHERUNG_WEG, neu);   /* liegengebliebene von einem abgebrochenen Lauf */
        if (KN->S->z->schreibe(KN->S->z, ta, neu, t, strlen(t)).code == 226)
            ok = bef(a, BEF_SICHERUNG_ERSETZEN, zs2(ta, neu, VERB(ta, ordner, "/inhalt.json"))).code == 200;
    }
    arena_frei(ta);
    return ok;
}
/* NEU 2.1 (F-101, Rückmeldung #3853: 1467 Aufnahmen - nach 732 von 1762 Einträgen hielt die eigene Speichergrenze das Sichern an, eine vollständige Sicherung
 * war so nie möglich): bis 2.0 wurde das Feld mit jedem neuen Eintrag ganz neu angelegt und die alten blieben liegen - der Speicher wuchs im Quadrat (1762
 * Einträge: über 480 MB). Jetzt einmal Platz für alle Einträge dieses Laufs */
static void eintraege_platz(arena *ar, si_inhalt *in, int dazu)
{
    si_eintrag *neu = a_hole(ar, sizeof(si_eintrag) * (size_t)(in->n + dazu + 1));
    if (in->n) memcpy(neu, in->e, sizeof(si_eintrag) * (size_t)in->n);
    in->e = neu;
}

/* NEU 1.9 (D4, Konsolentest .102 18.12.2026: in "Selbst auswählen" standen "Tool-Kachel: Payload Manager (PLDM00001)" und "   – pldmgr"):
 * die Sicherung merkt sich die Zeile wie in der Löschliste (ohne Ort vorne) und den Namen des Spiels/der App, unter dem sie dort steht */
static const char *anzeige_zeile(ablauf *a, const eintrag *f)
{
    const char *t = kern_zeile(AR, f);
    for (int o = ORT_M2; o <= ORT_USB_LAUFWERK; o++) { const char *v = kern_ort_vorsatz(o); if (v && v[0] && beginnt(t, v)) return t + strlen(v); }
    return t;
}
static const char *konto_anzeige_f(ablauf *a, const char *t, const eintrag *f, const char *schl);   /* Zusatz 752 D */
static const char *block_name(ablauf *a, const eintrag *f) { const eintrag *k = kern_kopf_von(KN, f, f->Kat), *h = k ? k : f;
    if (h->AufnSpiel && h->BlockName) return h->BlockName;   /* NEU 2.0 (B5/B10): "Aufnahmen von <Spiel>" wie in der Auswahl */
    return kern_name(AR, h); }
/* ---- Sichern -------------------------------------------------------------------------------------------------------- */

/* Ziel wählen: eines -> das; USB und M.2 -> fragen; mehrere USB -> das mit Sicherung, sonst das erste */
static const ablauf_ziel *ziel_waehlen(ablauf *a, ablauf_ziel *z, int n)
{
    const ablauf_ziel *usb = NULL, *m2 = NULL;
    for (int i = 0; i < n; i++) {
        if (z[i].ort == ORT_M2) { if (!m2) m2 = &z[i]; continue; }
        if (!usb || (z[i].hat_sicherung && !usb->hat_sicherung)) usb = &z[i];
    }
    if (usb && m2)
        return frage_wahl_neutral(a, T("Wohin soll die Sicherung?\n\nUSB-Laufwerk – lässt sich abziehen und mitnehmen.\nM.2-SSD – bleibt in der Konsole.",
                               "Where should the backup go?\n\nUSB drive – can be unplugged and taken along.\nM.2 SSD – stays inside the console."),
                          T("Sichern", "Back up"), T("USB-Laufwerk", "USB drive"), T("M.2-SSD", "M.2 SSD")) ? m2 : usb;
    return usb ? usb : m2;
}

/* die Pfade eines Eintrags fürs Sichern (Sichern und Vorschau)
 * NEU 1.9 (Härtetest .102 19.12.2026): eine Spieldatei bringt ihren App-Datenspeicher mit (/user/download/<Kennung>, darin
 * download0.dat - beim Löschen geht er mit, SmAppDaten); ohne ihn fehlte nach dem Zurückholen, was die App unter /download0 ablegt.
 * Der Schlüssel bleibt der alte (nur PfadeBasis) - ältere Sicherungen passen weiter. */
static sliste eintrag_pfade(arena *ar, const eintrag *f)
{
    sliste p = sl_kopie(ar, &f->PfadeBasis);
    if (f->SmDatei && f->SmKachel && f->SmKachel->SmAppDaten && f->SmKachel->SmAppDaten[0] && !pfad_in(&p, f->SmKachel->SmAppDaten))
        sl_add(ar, &p, f->SmKachel->SmAppDaten);
    return p;
}
/* NEU 1.9 (UI 19.12.2026): Fortschritt mit Zahlen - "5 von 13 · 1,4 GB von 2,1 GB – Name" (die Zahlen vorne: ein langer Name wird hinten gekürzt) */
static void zahl_stand(ablauf *a, arena *ar, int i, int n, long long fertig, long long ges, const char *name)
{
    stand(a, a_fmt(ar, T("%d von %d · %s von %s – %s", "%d of %d · %s of %s – %s"), i + 1, n, kern_groesse_text(ar, fertig), kern_groesse_text(ar, ges), name ? name : ""),
          ges ? 100.0 * (double)fertig / (double)ges : 100.0 * i / (n ? n : 1));
}
/* NEU 1.9 (Konsolentest .102 19.12.2026): Fortschritt und Abbrechen mitten in einer großen Datei (zugriff_sicherung_weiter) - vorher stand die
 * Anzeige bei einer 17,6 GB-Datei über 15 Minuten still, und Abbrechen wartete auf ihr Ende */
static long long jetzt_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000; }
/* NEU 1.9: Stand für die Seite "Wird gesichert/zurückgeholt" (ablauf_si_fort_lesen) */
void (*ablauf_wach_halten)(void) = NULL;
static pthread_mutex_t SF_M = PTHREAD_MUTEX_INITIALIZER;
static ablauf_si_fort SF; static ablauf_si_zeile *SF_Z; static int SF_ZN;
#define SF_SETZ(x) do { pthread_mutex_lock(&SF_M); x; pthread_mutex_unlock(&SF_M); } while (0)
bool ablauf_si_fort_lesen(ablauf_si_fort *f, ablauf_si_zeile *z, int von, int max, int *zn)
{
    pthread_mutex_lock(&SF_M);
    *f = SF; int k = 0;
    for (int i = von; z && i < SF_ZN && k < max; i++) z[k++] = SF_Z[i];
    if (zn) *zn = k;
    pthread_mutex_unlock(&SF_M);
    return f->aktiv;
}
static void sf_beginn(int art, int ort, long long frei)
{
    SF_SETZ(free(SF_Z); SF_Z = NULL; SF_ZN = 0; memset(&SF, 0, sizeof SF); SF.aktiv = true; SF.art = art; SF.ort = ort; SF.frei = frei; SF.start_ms = jetzt_ms());
}
static void sf_ende(void) { SF_SETZ(free(SF_Z); SF_Z = NULL; SF_ZN = 0; SF.aktiv = false); }
static void sf_zeilen(ablauf_si_zeile *z, int n) { SF_SETZ(free(SF_Z); SF_Z = z; SF_ZN = z ? n : 0); }   /* z mit malloc, gehört danach SF */
static void kennung_aus(const char *s, char k[10])   /* erste Titelkennung (4 Großbuchstaben + 5 Ziffern) im Text, sonst "" */
{
    k[0] = 0;
    for (const char *p = s; p && *p; p++) {
        int i = 0; while (i < 4 && p[i] >= 'A' && p[i] <= 'Z') i++;
        if (i < 4) continue;
        int j = 0; while (j < 5 && p[4 + j] >= '0' && p[4 + j] <= '9') j++;
        if (j == 5) { memcpy(k, p, 9); k[9] = 0; return; }
    }
}
static long long WACH_T;
static void wach(void) { long long t = jetzt_ms(); if (ablauf_wach_halten && t - WACH_T >= 15000) { WACH_T = t; ablauf_wach_halten(); } }
static struct { ablauf *a; int i, n; long long basis, ges, e_start; const char *name; long long t; } WEITER;
static bool weiter_fn(long long n)
{
    ablauf *a = WEITER.a;
    long long t = jetzt_ms();
    SF_SETZ(SF.fertig = WEITER.basis + n; SF.e_fertig = WEITER.basis + n - WEITER.e_start);
    if (t - WEITER.t >= 250) { WEITER.t = t; arena *x = arena_neu(); zahl_stand(a, x, WEITER.i, WEITER.n, WEITER.basis + n, WEITER.ges, WEITER.name); arena_frei(x); wach(); }
    return !KN->abbruch;
}
/* NEU 1.9 (UI 19.12.2026): die ersten drei nicht gesicherten/zurückgeholten Einträge in der Schlussmeldung - vorher nur "siehe Protokoll" */
typedef struct { const char *t[3], *ken[3], *gr[3]; int n; } nicht_liste;   /* NEU 2.0 (.43): Name, Kennung (nur bei gleichen Namen gezeigt), Grund */
static void nicht_dazu(ablauf *a, nicht_liste *l, const char *name, const char *grund)
{
    if (l->n < 3) { l->t[l->n] = name && name[0] ? name : "?"; l->ken[l->n] = NULL; l->gr[l->n] = grund; }
    l->n++;
}
/* NEU 2.0 (Konsolentest .43 26.12.2026: "• DRIVECLUB™ – siehe Protokoll" stand zweimal): beim Zurückholen der Text des Eintrags - er nennt den Teil
 * ("DRIVECLUB™ – Trophäen-Liste"); die Kennung aus dem Schlüssel unterscheidet gleich heißende Zeilen (nur Anzeige, nie eine Entscheidung) */
static void nicht_dazu_e(ablauf *a, nicht_liste *l, const si_eintrag *e, const char *grund)
{
    const char *t = e->text && e->text[0] ? e->text : e->block && e->block[0] ? e->block : e->schluessel;
    while (t && *t == ' ') t++;
    if (t && !strncmp(t, "– ", strlen("– "))) t += strlen("– ");   /* ältere Sicherungen: Protokollzeile mit Einrückung */
    int i = l->n;
    nicht_dazu(a, l, t, grund);
    if (i < 3 && e->schluessel) { htreffer m = h_mt(AR, e->schluessel, "(NPWR\\d{5}_\\d{2}|(?<![A-Z])[A-Z]{4}\\d{5})"); if (m.ok) l->ken[i] = m.gr[1]; }
}
static const char *nicht_text(ablauf *a, const nicht_liste *l, const char *kopf)
{
    if (l->n <= 0) return "";
    const char *t = kopf && kopf[0] ? VERB(AR, "\n", kopf) : "";
    for (int i = 0; i < l->n && i < 3; i++) {   /* 1.9 (Vorschlag 19.12.2026): je Eintrag eine Zeile */
        bool dop = false; for (int j = 0; j < l->n && j < 3; j++) if (j != i && !strcmp(l->t[j], l->t[i])) dop = true;   /* NEU 2.0 (.43) */
        t = VERB(AR, t, "\n• ", l->t[i], dop && l->ken[i] ? VERB(AR, " (", l->ken[i], ")") : "", " – ", l->gr[i] ? l->gr[i] : "");
    }
    if (l->n > 3) t = VERB(AR, t, "\n", a_fmt(AR, T("… und %d weitere (siehe Protokoll)", "… and %d more (see log)"), l->n - 3));
    return t;
}
/* NEU 1.9 (da_Chris86 19.12.2026 20:06-20:08): eine Sicherung, die nicht zu Ende kam (Neustart, Absturz), wird beim nächsten Mal still
 * verworfen; der Nutzer bekommt nur den Hinweis, dass die letzte Sicherung nicht fertig wurde. Dafür: Merkdatei im Ordner staende (nur dort
 * darf PS5 Cleanup in der Sicherung löschen) - angelegt zu Beginn, weg am Ende (auch nach Abbrechen); ein Stand, auf den die Inhaltsliste
 * nicht zeigt, ist ein Rest. */
#define MERK_SICHERN "staende/laeuft_sichern"
#define MERK_ZURUECK "staende/laeuft_zurueck"
static bool merk_schreiben(ablauf *a, const char *ordner, const char *name, const char *text)
{
    arena *ta = arena_neu();
    const char *p = VERB(ta, ordner, "/", name);
    bef_in(a, ta, BEF_SICHERUNG_WEG, p);   /* eine alte (die Schicht überschreibt nie) */
    bool ok = KN->S->z->schreibe(KN->S->z, ta, p, text, strlen(text)).code == 226;
    arena_frei(ta);
    return ok;
}
static void merk_weg(ablauf *a, const char *ordner, const char *name) { arena *ta = arena_neu(); bef_in(a, ta, BEF_SICHERUNG_WEG, VERB(ta, ordner, "/", name)); arena_frei(ta); }
static char MERK_ORDNER[300];   /* Ordner der Sicherung dieses Laufs ("" = keine Merkdatei angelegt) */
static const char *MERK_NAME;   /* MERK_SICHERN oder MERK_ZURUECK */
static const char *MERK_REST;   /* Prüfung 716 P2-1: Schlüssel, die beim Ende vorgemerkt bleiben (nicht fertig zurückgeholt) */
static int MERK_HALB;   /* 22.12.2026: davon in DIESEM Lauf halb geblieben (der Rest stammt aus einem früher angehaltenen Zurückholen) */
static const char *MERK_DATEI;  /* Prüfung 717 P3-3: was zuletzt in der Merkdatei steht - steht dort schon das Richtige, nicht löschen und neu schreiben */
static void merk_ende(ablauf *a)
{
    /* Prüfung 716 P2-1: nach Anhalten, Speicherbremse oder Schreibfehler bleibt ein halb zurückgeholter Eintrag vorgemerkt - sonst sähe er
     * unter Sichern wie "geändert" aus und △ ersetzte den guten Stand durch den halben */
    if (MERK_ORDNER[0] && MERK_NAME) {
        if (MERK_REST && MERK_REST[0] && !strcmp(MERK_NAME, MERK_ZURUECK)) {
            int rest = 0; for (const char *c = MERK_REST; *c; c++) if (*c == '\n') rest++;
            if (!((MERK_DATEI && !strcmp(MERK_DATEI, MERK_REST)) || merk_schreiben(a, MERK_ORDNER, MERK_NAME, MERK_REST))) logz(a, TP("   Merkdatei nicht geschrieben", "   marker not written"));
            else if (MERK_HALB > 0)
                logz(a, TP("   Zurückholen nicht ganz fertig – die betroffenen Einträge bleiben vorgemerkt (in der Liste als „nicht fertig zurückgeholt“ markiert)",
                           "   restore not quite finished – the affected entries stay marked (marked “restore did not finish” in the list)"));
            /* 22.12.2026 (da_Chris86): nach einem vollständigen Lauf stand hier dieselbe Meldung - es ging aber um ein früher angehaltenes Zurückholen */
            else logz(a, rest == 1 ? TP("   aus einem früher angehaltenen Zurückholen bleibt 1 Eintrag vorgemerkt (in der Liste als „nicht fertig zurückgeholt“ markiert)",
                                        "   1 entry from an earlier stopped restore stays marked (marked “restore did not finish” in the list)")
                                   : a_fmt(AR, TP("   aus einem früher angehaltenen Zurückholen bleiben %d Einträge vorgemerkt (in der Liste als „nicht fertig zurückgeholt“ markiert)",
                                                  "   %d entries from an earlier stopped restore stay marked (marked “restore did not finish” in the list)"), rest));
        } else merk_weg(a, MERK_ORDNER, MERK_NAME);
    }
    MERK_ORDNER[0] = 0; MERK_REST = NULL; MERK_DATEI = NULL; MERK_HALB = 0;
}
static int reste_weg(ablauf *a, const char *ordner, const si_inhalt *in)   /* Stände ohne Eintrag in der Liste löschen; Zahl */
{
    /* Prüfung 710 P2-2: nur, wenn ein Lauf nachweislich unterbrochen wurde (Merkdatei) - sonst nie (eine fehlende oder alte Liste darf
     * keine fertigen Archive kosten); ohne lesbare Einträge in der Liste nur die halben Teile (".ps5c") */
    si_datei md;
    if (stat_holen(a, VERB(AR, ordner, "/" MERK_SICHERN), &md) != 1) return 0;
    bool nur_halbe = in->n == 0;
    arena *ta = arena_neu(); kdliste k = {0}; int weg = 0;
    /* Prüfung 711 P2-1: die Merkdatei nennt die Zeit des unterbrochenen Laufs - dessen Archive ("…-<Zeit>.tar…") gehören zu keiner Liste,
     * auch wenn es das erste Sichern war (leere Liste). Ohne lesbare Zeit wie bisher nur die halben Teile. */
    const char *lauf = NULL;
    {   const unsigned char *d = NULL; size_t dn = 0;
        if (KN->S->z->lies(KN->S->z, ta, VERB(ta, ordner, "/" MERK_SICHERN), &d, &dn).code == 226 && d && dn > 0 && dn < 32) {
            char t[32]; memcpy(t, d, dn); t[dn] = 0; char *e = NULL; long long z = strtoll(t, &e, 10);
            if (z > 0 && e != t) lauf = a_fmt(ta, "-%lld.tar", z);
        } }
    if (KN->S->z->liste(KN->S->z, ta, VERB(ta, ordner, "/staende"), &k).code == 226)
        for (int j = 0; j < k.n; j++) {
            const char *nm = k.e[j].name;
            if (!strcmp(nm, ".") || !strcmp(nm, "..") || !strcmp(nm, "laeuft_sichern") || !strcmp(nm, "laeuft_zurueck")) continue;
            const char *tar = strstr(nm, ".tar");   /* 1.9: Archiv-Teile X.tar.001 (.ps5c = unfertig) gehören zu staende/X.tar */
            const char *abl = VERB(ta, "staende/", tar ? a_kopie_n(ta, nm, (size_t)(tar - nm) + 4) : nm); bool ref = false;
            size_t nl = strlen(nm); bool unfertig = nl > 5 && !strcmp(nm + nl - 5, ".ps5c");
            for (int q = 0; q < in->n && !ref && !unfertig; q++) for (int s = 0; s < in->e[q].sn && !ref; s++) ref = in->e[q].s[s].ablage && !strcmp(in->e[q].s[s].ablage, abl);
            if (nur_halbe && !unfertig && !(lauf && strstr(nm, lauf))) continue;
            if (!ref && bef_in(a, ta, BEF_SICHERUNG_WEG, VERB(ta, ordner, "/staende/", nm)).code == 200) weg++;
        }
    arena_frei(ta);
    return weg;
}
static void sichern_lauf(ablauf *a, bool mit_jailbreak, bool nur_gewaehlt);
void ablauf_sichern(ablauf *a, bool mit_jailbreak, bool nur_gewaehlt)
{
    a->sicher_still = false; a->neustart_wunsch = false;   /* Prüfung 712 P3-4: nie aus einem früheren Lauf stehen bleiben */
    a->si_ok = a->si_fehl = a->si_da = a->si_halt = 0; a->si_bremse = false; a->si_bytes = 0;   /* NEU 2.0 */
    arena *ra = arena_neu(); SAR_LAUF = ra;   /* Speicher dieses Laufs - am Ende frei, auf jedem Weg */
    MERK_ORDNER[0] = 0; MERK_NAME = MERK_SICHERN;
    ablauf_lesefehler_ausgeben(a);   /* NEU 2.1: Übriges von vorher - danach nur abgelehnte Schritte dieses Laufs */
    sichern_lauf(a, mit_jailbreak, nur_gewaehlt);
    ablauf_lesefehler_ausgeben(a);
    merk_ende(a);   /* zu Ende gekommen (auch abgebrochen) - kein "unterbrochen" (meist schon vor der Schlussmeldung) */
    sf_ende();
    SAR = NULL; SAR_LAUF = NULL; arena_frei(ra);
}
static const char *trophae_npwr(ablauf *a, const char *p);
/* NEU 2.1 (F-113; da_Chris86 1.1.2027 13:35: was gesichert ist, kommt zurück, in jeder Zusammenstellung): angehakter Trophäen-Fortschritt nimmt mit, was er zum
 * Zurückkommen braucht - seine Trophäen-Liste (Namen und Bilder). Bis 2.0 kam nur das Angehakte in die Sicherung, und der Fortschritt blieb dann darin liegen.
 * Den Gesamtzähler der PS4-Spiele braucht es nicht: den schreibt Cleanup beim Zurückholen aus den Trophäen (F-116) */
static void trophaeen_dazu(ablauf *a, pliste *wahl, bool mit_jailbreak)
{
    mtab da = mt_neu(false), alle = mt_neu(false); const int n0 = wahl->n;
    FUER_ALLE(f) if (f->Kat == 3) for (int q = 0; q < f->PfadeBasis.n; q++) mt_setze(AR, &alle, f->PfadeBasis.e[q], f);
    for (int i = 0; i < n0; i++) { const eintrag *f = wahl->e[i]; for (int q = 0; f->Kat == 3 && q < f->PfadeBasis.n; q++) mt_setze(AR, &da, f->PfadeBasis.e[q], (void *)1); }
    for (int i = 0; i < n0; i++) {
        const eintrag *f = wahl->e[i];
        for (int q = 0; f->Kat == 3 && q < f->PfadeBasis.n; q++) {
            const char *p = f->PfadeBasis.e[q], *np = trophae_npwr(a, p); if (!np) continue;
            const bool ps4 = zugriff_ps4tr_pfad(p, NULL, NULL);
            if (ps4 && (a->fw_ungeprueft || KN->PS4TR_GESPERRT)) continue;
            const char *w = VERB(AR, ps4 ? "/user/trophy/conf/" : "/user/trophy2/nobackup/conf/", np);
            if (mt_hat(&da, w)) continue;
            mt_setze(AR, &da, w, (void *)1);
            eintrag *g = mt_hole(&alle, w);
            if (!g || !kern_sicherung_sicherbar(KN, g, mit_jailbreak)) { logz(a, VERB(AR, TP("   gehört zum Fortschritt, ist aber nicht auf der PS5: ", "   belongs to the progress but is not on the PS5: "), w)); continue; }
            for (int m = 0; m < g->PfadeBasis.n; m++) mt_setze(AR, &da, g->PfadeBasis.e[m], (void *)1);
            pl_add(AR, wahl, g); logz(a, VERB(AR, TP("   kommt mit (gehört zum Fortschritt): ", "   comes along (belongs to the progress): "), anzeige_zeile(a, g)));
        }
    }
}
static void sichern_lauf(ablauf *a, bool mit_jailbreak, bool nur_gewaehlt)
{
    ablauf_hintergrund_anhalten(a);
    KN->abbruch = false; BREMSE_GRUND[0] = 0;   /* NEU 1.9: ein früheres Abbrechen bzw. ein Sicherheitsstopp gilt nicht für diesen Lauf */
    stand(a, T("Ziel für die Sicherung wird gesucht …", "Looking for a backup target …"), ABLAUF_UNBESTIMMT);
    ablauf_ziel zl[12]; int zn = ablauf_sicherung_ziele(a, zl, 12);
    if (zn == 0) {
        melden(a, T("Kein Ziel für die Sicherung", "No backup target"), false,
            T("Bitte ein USB-Laufwerk anstecken (exFAT oder FAT32) oder eine M.2-SSD einbauen.", "Please plug in a USB drive (exFAT or FAT32) or install an M.2 SSD."));
        stand(a, T("Kein Ziel für die Sicherung.", "No backup target."), 0);
        return;
    }
    const ablauf_ziel *zi = ziel_waehlen(a, zl, zn);
    const char *ordner = ablauf_sicherung_ordner(a, zi->wurzel);
    logz(a, VERB(AR, TP("Sichern nach ", "Backing up to "), ordner));
    si_inhalt in; const char *grund = NULL;
    if (!inhalt_lesen(a, ordner, &in, &grund)) {
        melden(a, T("Sicherung nicht lesbar", "Backup not readable"), false, grund);
        logz(a, VERB(AR, TP("Inhaltsliste nicht lesbar: ", "Content list not readable: "), in.neuer_format ? TP("Sicherung von einer neueren Version von PS5 Cleanup – bitte aktualisieren", "backup made by a newer version of PS5 Cleanup – please update") : grund ? grund : ""));   /* Prüfung 729 P3-4: Protokoll nie übersetzt */
        return;
    }
    bool vorher = in.n > 0;   /* gab es schon eine Sicherung (für den Text beim Abbrechen) */
    if (!in.konsole) { in.konsole = konsole(a); in.version = ablauf_version; }   /* Versionsnummer neuer Sicherungen (ältere bleiben lesbar); 2.1: kommt vom Programm, stand hier fest */
    { int weg = reste_weg(a, ordner, &in);   /* 1.9: Reste eines unterbrochenen Laufs - still (nur im Protokoll) */
      if (weg) logz(a, a_fmt(AR, TP("Reste einer unterbrochenen Sicherung weggeräumt: %d", "Leftovers of an interrupted backup removed: %d"), weg));
      merk_weg(a, ordner, MERK_SICHERN);
      bef(a, BEF_SICHERUNG_WEG, VERB(AR, ordner, "/staende/laeuft_pkg")); bef(a, BEF_SICHERUNG_WEG, VERB(AR, ordner, "/staende/laeuft_zaehler")); }   /* Prüfung 711 P3-3 */
    /* Prüfung 710 P3-1: erledigt - der Hinweis "nicht fertig" geht weg, auch wenn dieser Lauf nichts kopiert */
    sf_beginn(1, zi->ort, zi->frei);
    /* was gesichert wird */
    pliste wahl = {0};
    FUER_ALLE(f) if (kern_sicherung_sicherbar(KN, f, mit_jailbreak) && (!nur_gewaehlt || f->SiWahl)) pl_add(AR, &wahl, f);   /* 1.9 (Umbau 19.12.): eigener Haken der Seite Sichern */
    if (nur_gewaehlt) trophaeen_dazu(a, &wahl, mit_jailbreak);
    if (wahl.n == 0) {
        melden(a, T("Nichts zu sichern", "Nothing to back up"), true, T("Es gibt gerade nichts, was gesichert werden kann.", "There is nothing that can be backed up right now."));
        return;
    }
    /* 1. Stand auf der Konsole: was hat sich seit der letzten Sicherung geändert? */
    typedef struct { eintrag *f; const char *schl; siliste l; si_eintrag *alt; } aufgabe;
    aufgabe *au = a_hole(AR, sizeof(aufgabe) * (size_t)wahl.n); int an = 0; long long bedarf = 0; int gleich = 0; bool namen_neu = kern_sicherung_konten_merken(SA, &in); int fehler_vorab = 0;   /* E-2912-09: Namen und Account-IDs auch ohne neuen Stand schreiben */
    if (a->firmware[0] && (!in.firmware || strcmp(in.firmware, a->firmware))) { in.firmware = a_kopie(SA, a->firmware); namen_neu |= in.n > 0; }   /* noch keine Liste: nur dafür keine anlegen (Prüfung 781 P3-1) */   /* welche PS5 das war ("PS5 Pro · 14.23") */
    if (KN->MODELL_NR && KN->MODELL_NR[0] && (!in.modell || strcmp(in.modell, KN->MODELL_NR))) { in.modell = a_kopie(SA, KN->MODELL_NR); namen_neu |= in.n > 0; }
    nicht_liste nicht = {0};
    a->abbrechbar = true;
    aufn_alt_frei();   /* NEU 2.0 (B5/B10) */
    aufn_liste_nachlesen(a, &wahl);   /* NEU 2.1 (D5) */
    for (int i = 0; i < wahl.n; i++) {
        if (KN->abbruch || speicher_halt(a)) break;
        eintrag *f = wahl.e[i];
        stand(a, VERB(AR, T("Wird geprüft: ", "Checking: "), f->Text), 100.0 * i / wahl.n);
        SF_SETZ(SF.i = i; SF.n = wahl.n);
        const char *schl = kern_sicherung_schluessel(AR, f);
        sliste p = eintrag_pfade(AR, f);
        if (a->fw_ungeprueft || KN->PS4TR_GESPERRT) {   /* 2.0 (28.12.2026): eigene Grenze PS5C_FW_PS4TR. NEU 1.9 (Prüfung 736 P3-4, da_Chris86 23.12.2026: auslassen): PS4-Trophäen brauchen beim Sichern das Einhängen einer
                                   * Kopie von trophy.img - auf einer ungeprüften Firmware nicht; der Eintrag zählt als "nicht gesichert" */
            bool p4 = false;
            for (int q = 0; q < p.n && !p4; q++) p4 = zugriff_ps4tr_pfad(p.e[q], NULL, NULL);   /* alle Pfade des Eintrags (auch seine Teile) */
            if (p4) {
                logz(a, VERB(AR, TP("   nicht gesichert: ", "   not backed up: "), f->Text,
                             TP(" – PS4-Trophäen werden auf einer ungeprüften Firmware noch nicht gesichert (Einhängen des Trophäen-Abbilds nicht geprüft)",
                                " – PS4 trophies are not backed up yet on an untested firmware (mounting the trophy image is not tested)")));
                fehler_vorab++; nicht_dazu(a, &nicht, block_name(a, f), T("PS4-Trophäen erst nach einem Update von PS5 Cleanup (Firmware noch nicht geprüft)", "PS4 trophies only after a PS5 Cleanup update (firmware not tested yet)"));
                continue;
            }
        }
        SAMMEL_FEHLER = 0; SAMMEL_LOG = true;
        arena *ta = arena_neu(); SAR = ta;
        siliste l = konsole_stand(a, &p);
        SAR = NULL;
        SAMMEL_LOG = false;
        if (SAMMEL_FEHLER) {   /* Prüfung 703 P2-2: nicht alles lesbar - nicht als "gesichert" zählen */
            logz(a, VERB(AR, TP("   nicht gesichert: ", "   not backed up: "), f->Text, TP(" – nicht alles lesbar (siehe oben)", " – not everything readable (see above)")));
            fehler_vorab++; nicht_dazu(a, &nicht, block_name(a, f), T("nicht alles lesbar", "not everything readable")); arena_frei(ta); continue;
        }
        if (l.n == 0) { arena_frei(ta); continue; }
        {   /* E-2912-02: nur leere Ordner - die werden beim Zurückholen nie angeboten (kommt_zurueck), also auch nicht als "gesichert" zählen */
            int dn = 0; for (int j = 0; j < l.n; j++) if (!l.d[j].ordner) dn++;
            if (!dn) { logz(a, VERB(AR, TP("   nichts zu sichern: ", "   nothing to back up: "), f->Text, TP(" – nur leere Ordner", " – only empty folders"))); arena_frei(ta); continue; } }
        si_eintrag *alt = kern_sicherung_finde(&in, schl);
        if (!alt && aufnahme_alt_gesichert(&in, f, &l)) { gleich++; arena_frei(ta); continue; }   /* NEU 2.0 (B5/B10): in einer Sicherung bis 1.9 */
        if (alt && alt->sn > 0 && wie_gesichert(&alt->s[0], &l)) {
            /* NEU 1.9 (D4): unverändert - nur die Namen von heute (ältere Sicherungen hatten die Protokollzeile, ohne Block) */
            const char *nt = anzeige_zeile(a, f), *nb = block_name(a, f);
            if (!alt->text || strcmp(alt->text, nt) || !alt->block || strcmp(alt->block, nb)) { alt->text = nt; alt->block = nb; namen_neu = true; }
            gleich++; arena_frei(ta); continue;
        }
        {   siliste k = {0};   /* wird kopiert: die Liste bleibt bis zum Ende des Laufs */
            k.cap = l.n; k.d = a_hole(SA, sizeof(si_datei) * (size_t)l.n);
            for (int j = 0; j < l.n; j++) { k.d[j] = l.d[j]; k.d[j].pfad = a_kopie(SA, l.d[j].pfad); }
            k.n = l.n;
            arena_frei(ta); l = k; }
        au[an].f = f; au[an].schl = schl; au[an].l = l; au[an].alt = alt; an++;
        for (int j = 0; j < l.n; j++) bedarf += l.d[j].groesse;
    }
    if (KN->abbruch) {
        a->abbrechbar = false; logz(a, TP("Abgebrochen – nichts gesichert.", "Cancelled – nothing backed up.")); stand(a, T("Abgebrochen.", "Cancelled."), 0);
        /* NEU 1.9 (PC-Test test_sicherung_gross): hat die Speicherbremse angehalten, nicht der Nutzer - das muss er sehen */
        if (BREMSE_GRUND[0]) { a->si_bremse = true;   /* NEU 2.1 (S2): Grund und Weg in Alltagssprache, die Zahl steht im Protokoll */
            melden(a, T("Sicherung angehalten", "Backup stopped"), false, VERB(AR, T("Der Arbeitsspeicher der PS5 wurde knapp, darum hat PS5 Cleanup angehalten.", "The PS5 was running low on memory, so PS5 Cleanup stopped."), "\n", T("Abgebrochen – nichts gesichert.", "Cancelled – nothing backed up."), " ", T("Starte die PS5 neu und sichere dann noch einmal.", "Restart the PS5, then back up again."))); }
        return;
    }
    if (an == 0 && !fehler_vorab) {
        a->abbrechbar = false;
        if (namen_neu && !inhalt_schreiben(a, ordner, &in)) logz(a, TP("Inhaltsliste: neue Namen nicht geschrieben", "Content list: new names not written"));
        melden(a, T("Sicherung ist aktuell", "Backup is up to date"), true,
            a_fmt(AR, gleich == 1 ? T("Seit der letzten Sicherung hat sich nichts geändert (1 Eintrag).", "Nothing has changed since the last backup (1 entry).") : T("Seit der letzten Sicherung hat sich nichts geändert (%d Einträge).", "Nothing has changed since the last backup (%d entries)."), gleich));
        stand(a, T("Sicherung ist aktuell.", "Backup is up to date."), 100);
        return;
    }
    if (an == 0) {   /* Prüfung 704 P3-2: nichts zu kopieren, aber Einträge ließen sich nicht sichern - keine Platzmeldung, kein leerer Katalog */
        a->abbrechbar = false;
        if (namen_neu && !inhalt_schreiben(a, ordner, &in)) logz(a, TP("Inhaltsliste: neue Namen nicht geschrieben", "Content list: new names not written"));
        /* Prüfung 705 P3-2: nur Texte, die es in allen Sprachen gibt (wie die Schlussmeldung unten) */
        const char *text = VERB(AR, a_fmt(AR, T("%d Einträge gesichert", "%d entries backed up"), 0),
            gleich ? a_fmt(AR, T(", %d unverändert", ", %d unchanged"), gleich) : "",
            a_fmt(AR, T(", %d nicht gesichert (siehe Protokoll)", ", %d not backed up (see log)"), fehler_vorab), ".",
            nicht_text(a, &nicht, T("Nicht gesichert: ", "Not backed up: ")));
        logz(a, VERB(AR, T("Sicherung mit Fehlern", "Backup with errors"), " – ", text));
        melden(a, T("Sicherung mit Fehlern", "Backup with errors"), false, text);
        stand(a, T("Sicherung mit Fehlern", "Backup with errors"), 100);
        return;
    }
    if (bedarf + SI_RESERVE > zi->frei) {
        a->abbrechbar = false;
        melden(a, T("Nicht genug Platz", "Not enough space"), false,
            a_fmt(AR, T("Auf dem Ziel ist nicht genug Platz: gebraucht %s, frei %s.\nNimm Haken bei großen Einträgen weg oder schaffe Platz auf dem Laufwerk.",
                        "There is not enough space on the target: needs %s, free %s.\nUntick large entries or free up space on the drive."),
                  kern_groesse_text(AR, bedarf + SI_RESERVE), kern_groesse_text(AR, zi->frei)));
        return;
    }
    if (bef(a, BEF_SICHERUNG_ORDNER, VERB(AR, ordner, "/staende")).code != 200) {
        a->abbrechbar = false;
        melden(a, T("Sicherung nicht möglich", "Backup not possible"), false, T("Auf dem Ziel lässt sich kein Ordner anlegen.", "No folder can be created on the target."));
        return;
    }
    /* 2. kopieren: je Eintrag ein neuer Stand */
    /* 1.9 (da_Chris86 19.12.2026): Merkdatei + Fortschritt; die Inhaltsliste wird NUR am Ende geschrieben (vorher alle 20 Einträge) und alte
     * Stände werden erst danach gelöscht - ein Neustart mittendrin lässt die vorige Sicherung so, wie sie war */
    snprintf(MERK_ORDNER, sizeof MERK_ORDNER, "%s", ordner);
    long long jetzt_lauf = (long long)time(NULL);   /* Prüfung 711 P2-1: dieselbe Zeit wie in den Archivnamen dieses Laufs */
    if (!merk_schreiben(a, ordner, MERK_SICHERN, a_fmt(AR, "%lld\n", jetzt_lauf))) logz(a, TP("   Merkdatei nicht geschrieben (ein Neustart mittendrin würde nicht erkannt)", "   marker not written (a restart midway would not be detected)"));
    {   ablauf_si_zeile *sz = calloc((size_t)(an ? an : 1), sizeof *sz);
        for (int k = 0; sz && k < an; k++) {
            snprintf(sz[k].name, sizeof sz[k].name, "%s", konto_anzeige_f(a, anzeige_zeile(a, au[k].f), au[k].f, au[k].schl)); sz[k].f = au[k].f;
            kennung_aus(au[k].schl, sz[k].kennung);
            for (int j = 0; j < au[k].l.n; j++) if (!au[k].l.d[j].ordner) { sz[k].bytes += au[k].l.d[j].groesse; sz[k].dateien++; }
        }
        sf_zeilen(sz, an);
        SF_SETZ(SF.phase = 1; SF.n = an; SF.i = 0; SF.ges = bedarf; SF.fertig = 0; SF.gleich = gleich; SF.fehler = fehler_vorab; SF.start_ms = jetzt_ms()); }
    long long jetzt = jetzt_lauf, kopiert = 0, t_start = jetzt_ms();
    int ok_n = 0, fehler_n = fehler_vorab;
    sliste neu_abl = {0}, alt_weg = {0};   /* Stände dieses Laufs / herausgefallene alte (erst nach der Liste löschen) */
    {   const si_eintrag *alt_feld = in.e;   /* F-101: einmal Platz für alle - die gemerkten Stellen ziehen mit um */
        eintraege_platz(SA, &in, an);
        for (int k = 0; k < an; k++) if (au[k].alt) au[k].alt = in.e + (au[k].alt - alt_feld); }
    arena *ea = NULL;   /* Prüfung 707 P2-1: Befehle und Antworten eines Eintrags - nach dem Eintrag frei */
    for (int i = 0; i < an && !KN->abbruch; i++) {
        if (ea) arena_frei(ea);
        ea = arena_neu();
        aufgabe *t = &au[i];
        long long e_bytes = 0; int e_dn = 0; for (int j = 0; j < t->l.n; j++) if (!t->l.d[j].ordner) { e_bytes += t->l.d[j].groesse; e_dn++; }
        SF_SETZ(SF.i = i; if (SF_Z && i < SF_ZN) SF_Z[i].zustand = 1; SF.e_ges = e_bytes; SF.e_fertig = 0; SF.fertig = kopiert; SF.e_dn = e_dn; SF.e_df = 0);
        WEITER.e_start = kopiert; WEITER.t = 0;
        zahl_stand(a, ea, i, an, kopiert, bedarf, t->f->Text);
        wach();
        const char *abl = a_fmt(AR, "staende/%06d-%lld.tar", in.n + i + 1, jetzt);   /* 1.9: ein Archiv je Stand */
        sl_add(AR, &neu_abl, abl);
        bool ok = true;
        { antwort ra = bef_in(a, ea, BEF_ARCHIV_AUF, VERB(ea, ordner, "/", abl));
          if (ra.code != 200) { logz(a, VERB(AR, TP("   nicht gesichert: ", "   not backed up: "), t->f->Text, " (", ra.text, ")")); ok = false; } }
        for (int j = 0; j < t->l.n && ok && !KN->abbruch && !speicher_halt(a); j++) {
            si_datei *d = &t->l.d[j];
            arena *fa = arena_neu();   /* Prüfung 708 P3-1: je Datei frei - auch ein einzelner Ordner mit 50.000 Dateien */
            WEITER.a = a; WEITER.i = i; WEITER.n = an; WEITER.basis = kopiert; WEITER.ges = bedarf; WEITER.name = t->f->Text;
            zugriff_sicherung_weiter = weiter_fn;
            antwort r = bef_in(a, fa, BEF_ARCHIV_DAZU, d->pfad);
            zugriff_sicherung_weiter = NULL;
            long long vs = 0, n = 0, zeit = 0; char h[65] = ""; unsigned mo, u, g; bool gut;
            if (d->ordner) gut = r.code == 200 && sscanf(r.text, "200 %lld d %o %u %u %lld", &vs, &mo, &u, &g, &zeit) == 5;
            else gut = r.code == 200 && sscanf(r.text, "200 %lld %lld %64s %o %u %u %lld", &vs, &n, h, &mo, &u, &g, &zeit) == 7;
            if (!gut) {
                if (!KN->abbruch) logz(a, VERB(AR, TP("   nicht gesichert: ", "   not backed up: "), d->pfad, " (", r.text, ")"));
                arena_frei(fa); ok = false; break;
            }
            d->versatz = vs; d->modus = mo; d->uid = u; d->gid = g; d->zeit = zeit;
            { size_t L = strlen(r.text); if (!d->ordner && L > 2 && !strcmp(r.text + L - 2, " P"))   /* 1.9: Protokolldatei lief weiter */
                logz(a, VERB(AR, TP("   Protokolldatei wurde während des Sicherns weiter beschrieben – gesichert ist der Stand vom Beginn: ",
                                    "   log file kept being written during the backup – the state from the start is backed up: "), d->pfad)); }
            /* 1.9 (Konsolentest .102 21.12.2026, Absturz beim Sichern, Kernel-Bericht: strlen in sichern_lauf): r.text liegt in fa - erst nach
             * dem letzten Lesen freigeben (vorher stand arena_frei davor; gab die Arena ihren Speicher ganz zurück, las strlen ins Leere) */
            arena_frei(fa);
            if (!d->ordner) { d->groesse = n; memcpy(d->sha256, h, 65); kopiert += n; }
            SF_SETZ(SF.fertig = kopiert; SF.e_fertig = kopiert - WEITER.e_start; if (!d->ordner) SF.e_df++);
        }
        if (ok && !KN->abbruch) {
            antwort rz = bef_in(a, ea, BEF_ARCHIV_ZU, "");
            if (rz.code != 200) { logz(a, VERB(AR, TP("   nicht gesichert: ", "   not backed up: "), t->f->Text, " (", rz.text, ")")); ok = false; }
        }
        if (!ok || KN->abbruch) bef_in(a, ea, BEF_ARCHIV_WEG, "");
        if (!ok || KN->abbruch) {
            kopiert = WEITER.e_start;   /* Prüfung 716 P3-3: das Archiv ist wieder weg - zählt nicht als gesichert */
            bef(a, BEF_SICHERUNG_WEG, VERB(AR, ordner, "/", abl));
            if (!ok && !KN->abbruch) { fehler_n++; nicht_dazu(a, &nicht, block_name(a, t->f), T("Kopieren fehlgeschlagen", "copying failed"));
                                       SF_SETZ(if (SF_Z && i < SF_ZN) SF_Z[i].zustand = 3; SF.fehler++); }
            continue;
        }
        const char *zfehler = NULL; const char *zl = zeilen_holen(a, t->f, &t->l, &zfehler);
        if (zfehler) {   /* Prüfung 715 P2-2, 716 P3-3: mit dem Grund der PS5 */
            bef(a, BEF_SICHERUNG_WEG, VERB(AR, ordner, "/", abl));
            kopiert = WEITER.e_start;
            logz(a, VERB(AR, TP("   nicht gesichert: ", "   not backed up: "), t->f->Text, TP(" (Sonys Liste dazu nicht lesbar: ", " (Sony's list for it not readable: "), zfehler, ")"));
            fehler_n++; nicht_dazu(a, &nicht, block_name(a, t->f), VERB(AR, T("Sonys Liste nicht lesbar", "Sony's list not readable"), " – ", T("siehe Protokoll", "see log")));
            SF_SETZ(if (SF_Z && i < SF_ZN) SF_Z[i].zustand = 3; SF.fehler++);
            continue;
        }
        si_stand s = { jetzt, abl, t->l.d, t->l.n, zl };
        if (!t->alt) {
            si_eintrag e; memset(&e, 0, sizeof e);
            e.schluessel = t->schl; e.kat = t->f->Kat; e.text = anzeige_zeile(a, t->f); e.block = block_name(a, t->f); e.jailbreak = t->f->Jailbreak;
            e.ps4tr = t->f->Ps4TrSpiel;
            in.e[in.n] = e; t->alt = &in.e[in.n++];   /* Platz: eintraege_platz vor der Schleife (F-101) */
        }
        si_stand weg[2]; int wn = kern_sicherung_stand_dazu2(t->alt, &s, kern_sicherung_staende(t->alt->kat ? t->alt->kat : t->f->Kat), weg);
        for (int w = 0; w < wn; w++) if (weg[w].ablage && beginnt(weg[w].ablage, "staende/")) sl_add(AR, &alt_weg, a_kopie(AR, weg[w].ablage));
        ok_n++;
        SF_SETZ(if (SF_Z && i < SF_ZN) SF_Z[i].zustand = 2; SF.fertig_n++);
        logz(a, a_fmt(AR, TP("   gesichert: %s · %s · %d Dateien · %s", "   backed up: %s · %s · %d files · %s"), t->f->Text, t->schl ? t->schl : "-", (int)t->l.n, abl ? abl : "-"));   /* 23.12.2026: Schlüssel, Dateien, Ablage - zum Nachstellen */
    }
    if (ea) arena_frei(ea);
    a->abbrechbar = false;
    long long dauer_s = (jetzt_ms() - t_start + 500) / 1000;
    const char *ziel_t = zi->ort == ORT_M2 ? T("Auf der M.2-SSD", "On the M.2 SSD") : T("Auf dem USB-Laufwerk", "On the USB drive");
    if (KN->abbruch) {   /* 1.9 (da_Chris86 19.12.2026): angehalten = dieser Lauf wird verworfen, die vorige Sicherung bleibt, wie sie war */
        for (int k = 0; k < neu_abl.n; k++) bef(a, BEF_SICHERUNG_WEG, VERB(AR, ordner, "/", neu_abl.e[k]));
        const char *kopf = T("Sicherung angehalten", "Backup stopped");
        const bool knapp = BREMSE_GRUND[0] != 0; a->si_bremse = knapp;   /* NEU 2.1 (S2): dann hilft ein Neustart, nicht einfach noch ein Versuch */
        const char *text = VERB(AR, knapp ? VERB(AR, T("Der Arbeitsspeicher der PS5 wurde knapp, darum hat PS5 Cleanup angehalten.", "The PS5 was running low on memory, so PS5 Cleanup stopped."), "\n") : "",
            vorher ? a_fmt(AR, T("%d von %d Einträgen waren fertig. Diese Sicherung wird nicht verwendet – deine vorherige bleibt, wie sie war.",
                                 "%d of %d entries were finished. This backup is not used – your previous one stays as it was."), ok_n, an)
                   : knapp ? a_fmt(AR, T("%d von %d Einträgen waren fertig. Gespeichert wird nur eine vollständige Sicherung.", "%d of %d entries were finished. Only a complete backup is saved."), ok_n, an)
                   : a_fmt(AR, T("%d von %d Einträgen waren fertig. Gespeichert wird nur eine vollständige Sicherung – bitte noch einmal sichern.",
                                 "%d of %d entries were finished. Only a complete backup is saved – please back up again."), ok_n, an), knapp ? VERB(AR, " ", T("Starte die PS5 neu und sichere dann noch einmal.", "Restart the PS5, then back up again.")) : "");
        logz(a, VERB(AR, kopf, " – ", text));
        stand(a, kopf, 0);
        a->si_ok = ok_n; a->si_fehl = 0; a->si_halt = an - ok_n > 0 ? an - ok_n : 1; a->si_bytes = kopiert;   /* NEU 2.0 (A5, 25.12.2026: Abbrechen stand als "30 Fehler" da): angehalten ist kein Fehler - nichts wird gespeichert */
        melden(a, kopf, false, text);
        return;
    }
    /* NEU 1.9 (D4): auch unveränderte Einträge bekommen die Namen von heute (ältere Sicherungen hatten die Protokollzeile) */
    for (int k = 0; k < an; k++) { si_eintrag *e = kern_sicherung_finde(&in, au[k].schl); if (e) { e->text = anzeige_zeile(a, au[k].f); e->block = block_name(a, au[k].f); } }
    bool liste_ok = inhalt_schreiben(a, ordner, &in);
    if (liste_ok) for (int k = 0; k < alt_weg.n; k++) bef(a, BEF_SICHERUNG_WEG, VERB(AR, ordner, "/", alt_weg.e[k]));   /* erst jetzt: die Liste zeigt nicht mehr darauf */
    else for (int k = 0; k < neu_abl.n; k++) bef(a, BEF_SICHERUNG_WEG, VERB(AR, ordner, "/", neu_abl.e[k]));          /* die alte Liste gilt weiter - neue Stände sind nutzlos */
    long long frei_danach = zi->frei - kopiert; if (frei_danach < 0) frei_danach = 0;
    const char *kopf, *text;
    if (!liste_ok) {
        /* 1.9 (.102 19.12.2026 21:16, Laufwerk umgesteckt): ist das Ziel weg, das auch so sagen */
        arena *ta = arena_neu(); kdliste kl = {0};
        bool ziel_da = KN->S->z->liste(KN->S->z, ta, ordner, &kl).code == 226;
        arena_frei(ta);
        kopf = T("Sicherung nicht gespeichert", "Backup not saved");
        text = !ziel_da ? (zi->ort == ORT_M2 ? T("Die M.2-SSD ist nicht mehr erreichbar. Bitte noch einmal sichern.", "The M.2 SSD can no longer be reached. Please back up again.")
                                             : T("Das USB-Laufwerk ist nicht mehr da – wurde es abgezogen, oder war die PS5 im Ruhemodus? Bitte wieder anstecken bzw. die PS5 aufwecken und noch einmal sichern.",
                                                 "The USB drive is gone – was it unplugged, or was the PS5 in rest mode? Please plug it back in or wake the PS5 and back up again."))
             : vorher ? T("Die Inhaltsliste ließ sich nicht schreiben. Diese Sicherung wird nicht verwendet – deine vorherige bleibt, wie sie war. Bitte noch einmal sichern.",
                          "The content list could not be written. This backup is not used – your previous one stays as it was. Please back up again.")
                      : T("Die Inhaltsliste ließ sich nicht schreiben. Gespeichert wird nur eine vollständige Sicherung – bitte noch einmal sichern.",
                          "The content list could not be written. Only a complete backup is saved – please back up again.");
    } else if (KN->simulation) {
        kopf = T("Sicherung fertig", "Backup finished");
        text = VERB(AR, T("SIMULATION – ", "SIMULATION – "), a_fmt(AR, ok_n == 1 ? T("1 Eintrag würde gesichert", "1 entry would be backed up") : T("%d Einträge würden gesichert", "%d entries would be backed up"), ok_n), ".");
    } else {
        kopf = fehler_n == 1 ? T("Sicherung fertig – mit 1 Ausnahme", "Backup finished – with 1 exception") : fehler_n ? a_fmt(AR, T("Sicherung fertig – mit %d Ausnahmen", "Backup finished – with %d exceptions"), fehler_n)
                        : T("Sicherung fertig", "Backup finished");
        text = VERB(AR,
            ok_n == 1 ? a_fmt(AR, T("1 Eintrag gesichert (%s in %s)", "1 entry backed up (%s in %s)"), kern_groesse_text(AR, kopiert), a_fmt(AR, "%lld:%02lld", dauer_s / 60, dauer_s % 60))
                      : a_fmt(AR, T("%d Einträge gesichert (%s in %s)", "%d entries backed up (%s in %s)"), ok_n, kern_groesse_text(AR, kopiert), a_fmt(AR, "%lld:%02lld", dauer_s / 60, dauer_s % 60)),
            gleich == 1 ? T(", 1 war schon aktuell", ", 1 was already up to date") : gleich ? a_fmt(AR, T(", %d waren schon aktuell", ", %d were already up to date"), gleich) : "", ".",
            nicht_text(a, &nicht, ""),
            fehler_n ? VERB(AR, "\n", T("Alles andere ist gesichert. Details stehen im Protokoll.", "Everything else is backed up. Details are in the log.")) : "",
            "\n", a_fmt(AR, T("%s sind noch %s frei.", "%s, %s is still free."), ziel_t, kern_groesse_text(AR, frei_danach)));
    }
    logz(a, VERB(AR, kopf, " – ", text));
    stand(a, kopf, 100);
    a->si_ok = ok_n; a->si_fehl = fehler_n; a->si_da = gleich; a->si_bytes = kopiert;   /* NEU 2.0: für die Rückmeldeseite */
    a->sicher_still = liste_ok && !fehler_n && !KN->simulation;   /* 1.9 (da_Chris86 20.12.2026): die Oberfläche zeigt diese Meldung nicht, sie geht zur Startseite */
    melden(a, kopf, liste_ok && !fehler_n, text);
}

/* NEU 1.9 (UI 19.12.2026): Vergleich vor dem Sichern - nur lesen. Ziel: das mit der neuesten Sicherung, sonst das erste (beim Sichern selbst
 * wird bei USB und M.2 gefragt - dort wird ohnehin neu verglichen). Speicher: je Eintrag ein eigener Bereich, heraus kommen nur Zahlen. */
void ablauf_sicherung_vorschau(ablauf *a, arena *aus, ablauf_vorschau *v)
{
    memset(v, 0, sizeof *v); v->ort = -1;
    if (!KN->S) return;
    ablauf_hintergrund_anhalten(a);
    KN->abbruch = false; BREMSE_GRUND[0] = 0;
    arena *ra = arena_neu(); SAR_LAUF = ra;
    stand(a, T("Sicherung wird gesucht …", "Looking for the backup …"), ABLAUF_UNBESTIMMT);
    ablauf_ziel zl[12]; int zn = ablauf_sicherung_ziele(a, zl, 12);
    si_inhalt in; memset(&in, 0, sizeof in);
    const ablauf_ziel *zi = zn > 0 ? &zl[0] : NULL; long long beste = -1; bool lesbar = true;
    for (int i = 0; i < zn; i++) {
        if (!zl[i].hat_sicherung) continue;
        si_inhalt x; const char *grund = NULL;
        if (!inhalt_lesen(a, ablauf_sicherung_ordner(a, zl[i].wurzel), &x, &grund)) { if (zi == &zl[i] || beste < 0) lesbar = false; continue; }
        long long t = 0; for (int k = 0; k < x.n; k++) if (x.e[k].sn > 0 && x.e[k].s[0].zeit > t) t = x.e[k].s[0].zeit;
        if (t > beste) { beste = t; in = x; zi = &zl[i]; lesbar = true; }
    }
    if (zi) { v->ort = zi->ort; v->frei = zi->frei; }
    int n = 0;
    FUER_ALLE(f) if (kern_sicherung_sicherbar(KN, f, true)) n++;
    v->e = a_hole(aus, sizeof(ablauf_vorschau_e) * (size_t)(n ? n : 1));
    a->abbrechbar = true;
    aufn_alt_frei();   /* NEU 2.0 (B5/B10) */
    long long vz0 = jetzt_ms(); long long vz_dateien = 0;   /* NEU 1.9 (21.12.2026): wie lange der Vergleich dauert - ins Protokoll */
    FUER_ALLE(f) {
        if (KN->abbruch || speicher_halt(a)) break;
        if (!kern_sicherung_sicherbar(KN, f, true) || v->n >= n) continue;
        arena *ta = arena_neu();
        stand(a, VERB(ta, T("Wird verglichen: ", "Comparing: "), f->Text), 100.0 * v->n / (n ? n : 1));
        ablauf_vorschau_e *e = &v->e[v->n]; memset(e, 0, sizeof *e);
        e->schluessel = kern_sicherung_schluessel(aus, f);
        sliste p = eintrag_pfade(ta, f);
        SAMMEL_FEHLER = 0; SAMMEL_LOG = false;
        SAR = ta; siliste l = konsole_stand(a, &p); SAR = NULL;
        for (int j = 0; j < l.n; j++) if (!l.d[j].ordner) { e->bytes += l.d[j].groesse; e->dateien++; }
        si_eintrag *alt = kern_sicherung_finde(&in, e->schluessel);
        if (alt && alt->sn > 0) e->zeit = alt->s[0].zeit;
        e->zustand = SAMMEL_FEHLER ? -1 : l.n == 0 ? 0 : !(alt && alt->sn > 0) ? (aufnahme_alt_gesichert(&in, f, &l) ? SI_GLEICH : SI_FEHLT) : wie_gesichert(&alt->s[0], &l) ? SI_GLEICH : SI_ANDERS;   /* 2.0 (B5/B10): auch in einer Sicherung bis 1.9 */
        if (e->zustand == SI_GLEICH && !e->zeit && aufn_alt_s) e->zeit = aufn_alt_s->zeit;   /* F-062: gesichert im Sammeleintrag der 1.9 - dessen Datum */
        vz_dateien += l.n;
        arena_frei(ta); v->n++;
    }
    a->abbrechbar = false;
    ablauf_lesefehler_ausgeben(a);   /* NEU 2.1 */
    v->ok = zi && lesbar && !KN->abbruch;
    logz(a, a_fmt(AR, TP("Vergleich mit der Sicherung: %d Einträge%s", "Compared with the backup: %d entries%s"), v->n,
                  !zi ? TP(" – kein Ziel", " – no target") : !lesbar ? TP(" – Inhaltsliste nicht lesbar", " – content list not readable") : KN->abbruch ? TP(" – abgebrochen", " – cancelled") : ""));
    logz(a, a_fmt(AR, TP("Zeit: Vergleich mit der Sicherung %lld ms (%lld Dateien und Ordner auf der PS5 nachgesehen)", "Time: comparing with the backup %lld ms (%lld files and folders checked on the PS5)"),
                  jetzt_ms() - vz0, vz_dateien));
    if (KN->abbruch && BREMSE_GRUND[0]) melden(a, T("Vergleich angehalten", "Comparison stopped"), false, VERB(AR, T("Der Arbeitsspeicher der PS5 wurde knapp, darum hat PS5 Cleanup angehalten.", "The PS5 was running low on memory, so PS5 Cleanup stopped."), " ", T("Starte die PS5 neu und versuche es dann noch einmal.", "Restart the PS5, then try again.")));
    SAR = NULL; SAR_LAUF = NULL; arena_frei(ra);
    stand(a, NULL, 0);
    if (!BREMSE_GRUND[0] && ablauf_verbunden(a)) ablauf_hintergrund_starten(a);   /* Prüfung 709 P3-1: auch nach abgebrochenem Vergleich - nur nicht bei knappem Speicher */
}

/* ---- Zurückholen ---------------------------------------------------------------------------------------------------- */

/* Sicherung lesen und je Eintrag den Zustand gegen die Konsole bestimmen (für die Liste in der Oberfläche).
 * Vorbelegt angehakt: was fehlt oder abweicht (SI_FEHLT, SI_ANDERS) - nie, was auf der Konsole neuer ist. */
/* 1.9 (Konsolentest .102 19.12.2026): ältere Sicherungen haben Kacheln ohne app.pkg (Tool-/ShadowMount-Kachel) - davon kommt keine Datei
 * zurück (Sony legt /user/app selbst an, das Programm trägt seine Kachel selbst ein). Solche Einträge werden weder angeboten noch gezählt. */
static bool kommt_zurueck(const si_eintrag *e)
{
    if (strstr(e->schluessel, "/trophy/data/sce_trop")) return false;   /* F-116: Sonys Liste der PS4-Spiele - Cleanup schreibt sie aus den zurückgeholten Trophäen; ältere Sicherungen enthalten sie noch */
    /* Prüfung 723 (P3): eine ältere Sicherung kann PS5 Cleanup selbst enthalten - nie zurückholen (legte eine alte Fassung über die laufende) */
    /* Prüfung 724 (P2): nur, wenn ALLES im Eintrag PS5 Cleanup ist - ein eigener Ordner mit einer alten ps5cleanup*.elf neben anderen
     * Programmen kommt weiter zurück (sonst fiele der ganze Ordner weg) */
    {   int alle = 0, cl = 0;
        for (int j = 0; e->sn > 0 && j < e->s[0].dn; j++) { if (e->s[0].d[j].ordner || !e->s[0].d[j].pfad) continue; alle++; if (kern_sicherung_cleanup_pfad(e->s[0].d[j].pfad)) cl++; }
        if (alle > 0 && cl == alle) return false; }
    for (int j = 0; e->sn > 0 && j < e->s[0].dn; j++) {
        const si_datei *d = &e->s[0].d[j];
        if (d->ordner || !d->pfad) continue;
        if (zugriff_sicherung_zurueck_ok(d->pfad) || (beginnt(d->pfad, "/user/app/") && strlen(d->pfad) == 10 + 9 + 8 && !strcmp(d->pfad + 19, "/app.pkg"))) return true;
    }
    return false;
}
/* F-061 (.23 30.12.2026, Update von 1.9): der Trophäen-Fortschritt lag zweimal in der Sicherung - von der 1.9 ohne die Statistik, von der 2.0 mit ihr (anderer
 * Schlüssel). Beide kamen zurück, der ältere zuerst; der neuere fand die Datei dann schon vor und blieb weg. Steht jede Datei eines Eintrags auch in einem
 * neueren Eintrag desselben Bereichs, zählt nur der neuere. */
static bool schluessel_gemeinsam(const char *a, const char *b)   /* mindestens ein Pfad aus a steht auch in b ("3:/pfad|/pfad") */
{
    const char *p = strchr(a, ':'); p = p ? p + 1 : a;
    while (*p) {
        size_t l = strcspn(p, "|");
        for (const char *q = b; l > 1 && (q = strchr(q, p[0])) != NULL; q++) if (!strncmp(q, p, l) && (q[l] == 0 || q[l] == '|') && (q == b || q[-1] == '|' || q[-1] == ':')) return true;
        p += l; if (*p == '|') p++;
    }
    return false;
}
static bool in_neuerem(const si_inhalt *in, const si_eintrag *e)
{
    if (e->sn < 1 || !e->schluessel) return false;
    const si_stand *s = &e->s[0]; int dateien = 0;
    for (int j = 0; j < s->dn; j++) if (!s->d[j].ordner && s->d[j].pfad) dateien++;
    if (!dateien) return false;
    for (int i = 0; i < in->n; i++) {
        const si_eintrag *x = &in->e[i];
        if (x == e || x->sn < 1 || !x->schluessel || x->kat != e->kat || x->s[0].zeit <= s->zeit || !schluessel_gemeinsam(e->schluessel, x->schluessel) || !kommt_zurueck(x)) continue;
        si_index xi = si_index_neu(&x->s[0]); bool alle = true;
        for (int j = 0; j < s->dn && alle; j++) if (!s->d[j].ordner && s->d[j].pfad) { const si_datei *g = si_finde(&xi, &x->s[0], s->d[j].pfad); if (!g || g->ordner) alle = false; }
        free(xi.p);
        if (alle) return true;
    }
    return false;
}
/* NEU 2.0 (Untersuchung nicht_installiert 4d, 26.12.2026): Spielstände/Trophäen eines Kontos, das es auf der Konsole nicht mehr gibt (Ordner
 * /user/home/<Kennung> fehlt), scheiterten beim Zurückholen mit 550 - Sony legt Kontoordner selbst an, PS5 Cleanup nicht. Solche Einträge sind
 * nicht angehakt und nicht anhakbar (kein_konto). Geprüft wird nur lesend über denselben Weg wie der Vergleich (stat_holen); nur ein klares
 * "gibt es nicht" (550) zählt - unklar gilt als da. Je Konto einmal nachgesehen (km). */
typedef struct { sliste weg, da; } konto_merk;
static bool konto_fehlt(ablauf *a, const sliste *p, konto_merk *km, const char **id_aus)   /* id_aus (Prüfung 750 Befund 2): Kennung fürs Protokoll */
{
    if (id_aus) *id_aus = NULL;
    for (int j = 0; p && j < p->n; j++) {
        const char *s = p->e[j]; if (!s || !beginnt(s, "/user/home/")) continue;
        const char *h = s + strlen("/user/home/"); size_t l = strcspn(h, "/");
        if (l < 1 || l > 16) continue;
        const char *id = a_kopie_n(SA, h, l);
        if (h_hat(&km->weg, id)) { if (id_aus) *id_aus = id; return true; }
        if (h_hat(&km->da, id)) continue;
        si_datei d;
        if (stat_holen(a, VERB(SA, "/user/home/", id), &d) == 0) { sl_add(SA, &km->weg, id); if (id_aus) *id_aus = id; return true; }
        sl_add(SA, &km->da, id);
    }
    return false;
}
/* NEU 2.0 (Entscheidung da_Chris86 26.12.2026 22:24 "fremdes Konto -> nichts davon zurück"): Konto einer Aufnahme laut Sonys Liste - beim Sichern
 * als {"art":"konto","id":...} in die Listen-Zeilen geschrieben (zeilen_holen); ältere Sicherungen haben es nicht - dann gilt aufn_alt_konto_weg (22:50) */
static bool konto_kennung_ok(const char *id) { return id && strlen(id) == 8 && strspn(id, "0123456789abcdef") == 8; }
static const char *zeilen_konto(arena *ar, const si_eintrag *e)
{
    if (!e || e->sn <= 0 || !e->s[0].zeilen || !strstr(e->s[0].zeilen, "konto")) return NULL;
    cJSON *w = cJSON_Parse(e->s[0].zeilen); const cJSON *o; const char *k = NULL;
    if (w) cJSON_ArrayForEach(o, w) {
        const cJSON *art = cJSON_GetObjectItemCaseSensitive(o, "art"), *id = cJSON_GetObjectItemCaseSensitive(o, "id");
        if (!cJSON_IsString(art) || strcmp(art->valuestring, "konto") || !cJSON_IsString(id)) continue;
        if (konto_kennung_ok(id->valuestring)) k = a_kopie(ar, id->valuestring);
        break;   /* Prüfung 763 P3-6: nur die erste Angabe, genau 8 Hex-Zeichen - dieselbe Regel wie beim Eintragen (eintrag_zurueck) */
    }
    if (w) cJSON_Delete(w);
    return k;
}
/* NEU 2.0 (Zusatz zu Prüfung 752, D): Aufnahmen liegen unter /user/av_contents - ihr Schlüssel nennt kein Konto, kern_text_konto liess dann
 * " – Konto N" stehen. Konto wie kern_zeile_anzeige über f->Konto (Sichern) bzw. die Kontoangabe der Sicherung (zeilen_konto, Zurückholen).
 * Nur Anzeige - Protokoll und Sicherung behalten "Konto N". */
static const char *konto_anzeige_f(ablauf *a, const char *t, const eintrag *f, const char *schl)
{
    if (f && f->KontoNr > 0 && f->Konto && strlen(f->Konto) == 8) return kern_text_konto(AR, t, VERB(AR, "/user/home/", f->Konto, "/"));
    return kern_text_konto(AR, t, schl);
}
const char *ablauf_sicherung_konto(arena *ar, const si_eintrag *e) { return zeilen_konto(ar, e); }
const char *ablauf_text_konto(arena *ar, const si_eintrag *e)
{
    if (!e || !e->text) return e ? e->text : NULL;
    if (e->schluessel && strstr(e->schluessel, "/user/home/")) return kern_text_konto(ar, e->text, e->schluessel);
    const char *k = zeilen_konto(ar, e);
    return k && strlen(k) == 8 ? kern_text_konto(ar, e->text, VERB(ar, "/user/home/", k, "/")) : e->text;
}
/* Pfade eines Eintrags samt "/user/home/<Konto>/" seiner Aufnahme (für konto_fehlt) */
static const sliste *mit_zeilen_konto(arena *ar, const si_eintrag *e, const sliste *p)
{
    const char *k = zeilen_konto(ar, e);
    if (!k) return p;
    sliste *q = a_hole(ar, sizeof *q); memset(q, 0, sizeof *q);
    for (int j = 0; p && j < p->n; j++) sl_add(ar, q, p->e[j]);
    sl_add(ar, q, VERB(ar, "/user/home/", k, "/"));
    return q;
}
static const char *const LISTEN_ORDNER[] = { "/user/trophy/conf", "/user/trophy2/nobackup/conf", "/user/np_uds/nobackup/conf", NULL };
/* NEU 2.0 (Entscheidung da_Chris86 26.12.2026 22:24): Trophäen-Listen, die NUR ein Konto braucht, das es auf der Konsole nicht gibt, kommen auch
 * nicht zurück. Eine Liste, die ein vorhandenes Konto braucht (Fortschritt in der Sicherung oder auf der Konsole; unklar gilt als gebraucht),
 * bleibt wie bisher. */
static bool konto_weg(ablauf *a, konto_merk *km, const char *id)
{
    if (h_hat(&km->weg, id)) return true;
    if (h_hat(&km->da, id)) return false;
    si_datei d;
    if (stat_holen(a, VERB(SA, "/user/home/", id), &d) == 0) { sl_add(SA, &km->weg, a_kopie(SA, id)); return true; }
    sl_add(SA, &km->da, a_kopie(SA, id)); return false;
}
/* NEU 2.0 (Entscheidung da_Chris86 26.12.2026 22:50/22:52, ergänzt 22:24): Aufnahmen aus einer Sicherung OHNE Kontoangabe je Aufnahme
 * ({"art":"konto"} schreibt zeilen_holen erst seit 26.12.2026). Ob Sonys Zeile (tbl_PhotoVideo, account1..account20 = Platz in tbl_Account,
 * nicht die Kennung - db/db_pruefen.c) ein Konto nennt, steht in der gesicherten Zeile; WELCHES, nicht. So eine Aufnahme kommt nur zurück,
 * wenn ALLE Konten dieser Sicherung (/user/home/<Kennung> in ihren Schlüsseln) auf der Konsole noch da sind (wie konto_fehlt: nur 550 zählt,
 * unklar gilt als da) - sonst gesperrt wie kein_konto. Ohne Konto in Sonys Zeile: kommt weiter zurück. Mit Kontoangabe: nur ihr Konto. */
static const char *sql_wert_ende(const char *p)   /* Ende eines Werts, wie sdb_wert (app/spielstand_db.c) ihn schreibt; NULL = unbekannt */
{
    if (*p == '\'') { for (p++; *p; p++) if (*p == '\'') { if (p[1] == '\'') p++; else return p + 1; } return NULL; }
    if (*p == 'X' && p[1] == '\'') { const char *e = strchr(p + 2, '\''); return e ? e + 1 : NULL; }
    if (!strncmp(p, "CAST(X'", 7)) { const char *e = strchr(p + 7, '\''); return e && !strncmp(e, "' AS TEXT)", 10) ? e + 10 : NULL; }
    const char *e = p; while (*e && *e != ',' && *e != ')' && *e != '\n') e++;
    return e > p ? e : NULL;
}
static int aufn_sql_konto(const char *sql)   /* 1 = Sonys Zeile nennt ein Konto, 0 = keins, -1 = nicht sicher lesbar (gilt wie "mit Konto") */
{
    static const char KOPF[] = "INSERT INTO tbl_PhotoVideo (", MITTE[] = ") VALUES (";
    if (!sql || strncmp(sql, KOPF, sizeof KOPF - 1)) return -1;
    const char *p = sql + sizeof KOPF - 1; bool konto[256]; int n = 0, kn = 0;
    while (*p == '"') {
        const char *s = ++p; while (*p && !(*p == '"' && p[1] != '"')) p += *p == '"' ? 2 : 1;
        if (*p != '"' || n >= 256) return -1;
        size_t l = (size_t)(p - s); int z = 0;
        konto[n] = l >= 8 && l <= 9 && !strncmp(s, "account", 7) && sscanf(s + 7, "%d", &z) == 1 && z >= 1 && z <= 20 && (size_t)snprintf(NULL, 0, "account%d", z) == l;
        if (konto[n]) kn++;
        n++; p++;
        if (*p == ',') p++;
    }
    if (n == 0 || kn == 0 || strncmp(p, MITTE, sizeof MITTE - 1)) return -1;   /* ohne Kontospalten (ältere Firmware?): nicht sicher */
    p += sizeof MITTE - 1; int erg = 0;
    for (int i = 0; i < n; i++) {
        const char *e = sql_wert_ende(p); if (!e) return -1;
        if (konto[i] && !(e - p == 4 && !strncmp(p, "NULL", 4))) { char *x = NULL; long long v = strtoll(p, &x, 10); if (x != e) return -1; if (v != 0) erg = 1; }
        p = e;
        if (i + 1 < n) { if (*p != ',') return -1; p++; }
    }
    return *p == ')' ? erg : -1;
}
static int aufn_zeilen_konto(const si_eintrag *e)   /* -2 = keine Aufnahme-Zeile im neuesten Stand; sonst wie aufn_sql_konto (über alle) */
{
    if (!e || e->sn <= 0 || !e->s[0].zeilen || !strstr(e->s[0].zeilen, "aufnahme")) return -2;
    cJSON *w = cJSON_Parse(e->s[0].zeilen); const cJSON *o; int r = -2;
    if (w) cJSON_ArrayForEach(o, w) {
        const cJSON *art = cJSON_GetObjectItemCaseSensitive(o, "art"), *sql = cJSON_GetObjectItemCaseSensitive(o, "sql");
        if (!cJSON_IsString(art) || strcmp(art->valuestring, "aufnahme")) continue;
        int k = cJSON_IsString(sql) ? aufn_sql_konto(sql->valuestring) : -1;
        if (r == -2 || k == 1 || (k == -1 && r == 0)) r = k;
    }
    if (w) cJSON_Delete(w);
    return r;
}
static sliste sicherung_konten(arena *ar, const si_inhalt *in)   /* Kennungen /user/home/<Kennung> in den Schlüsseln der Sicherung, je einmal */
{
    sliste l = {0};
    for (int m = 0; in && m < in->n; m++) {
        const char *k = zeilen_konto(ar, &in->e[m]); if (k && !h_hat(&l, k)) sl_add(ar, &l, k);
        if (!in->e[m].schluessel || !strstr(in->e[m].schluessel, "/user/home/")) continue;
        sliste q = schluessel_pfade(ar, in->e[m].schluessel);
        for (int t = 0; t < q.n; t++) {
            if (!beginnt(q.e[t], "/user/home/")) continue;
            const char *h = q.e[t] + 11; size_t n = strcspn(h, "/");
            if (n < 1 || n > 16 || (h[0] == '.' && (n == 1 || (n == 2 && h[1] == '.')))) continue;
            const char *id = a_kopie_n(ar, h, n);
            if (!h_hat(&l, id)) sl_add(ar, &l, id);
        }
    }
    return l;
}
/* Kennung eines fehlenden Kontos der Sicherung, wenn e eine Aufnahme ohne Kontoangabe ist, deren Zeile ein Konto nennt; KONTO_UNBEKANNT, wenn die
 * Sicherung keine einzige Kontokennung hat (Entscheidung Hauptsitzung zu Punkt 3: unklar = gesperrt, wie da_Chris86s Regel 22:50); sonst NULL */
static const char KONTO_UNBEKANNT[] = "";   /* nur über die Adresse verglichen - nie eine Kennung, nie als Konto ins Protokoll */
static const char *aufn_alt_konto_weg(ablauf *a, const si_eintrag *e, konto_merk *km, const sliste *sk)
{
    if (zeilen_konto(SA, e)) return NULL;   /* mit Kontoangabe: nur ihr eigenes Konto zählt (konto_fehlt) */
    int k = aufn_zeilen_konto(e);
    if (k == -2 || k == 0) return NULL;
    if (!sk || sk->n == 0) return KONTO_UNBEKANNT;
    for (int c = 0; c < sk->n; c++) if (konto_weg(a, km, sk->e[c])) return sk->e[c];
    return NULL;
}
static const char *liste_npwr(ablauf *a, const sliste *p)   /* Kennung NPWR... einer Trophäen-Liste unter Sonys Listen-Ordnern, sonst NULL */
{
    for (int j = 0; p && j < p->n; j++) for (int q = 0; p->e[j] && LISTEN_ORDNER[q]; q++) {
        size_t l = strlen(LISTEN_ORDNER[q]); const char *s = p->e[j];
        if (!strncmp(s, LISTEN_ORDNER[q], l) && s[l] == '/' && !strncmp(s + l + 1, "NPWR", 4)) return a_kopie_n(SA, s + l + 1, strcspn(s + l + 1, "/"));
    }
    return NULL;
}
static const char *fortschritt_konto(ablauf *a, const char *s, const char *np)   /* /user/home/<k>/(trophy/data|trophy2/nobackup/data)/<np> -> k */
{
    if (!s || !beginnt(s, "/user/home/")) return NULL;
    const char *h = s + 11; size_t l = strcspn(h, "/");
    if (l < 1 || l > 16 || h[l] != '/') return NULL;
    const char *r = h + l + 1, *w[2] = { "trophy/data/", "trophy2/nobackup/data/" }; size_t nl = strlen(np);
    for (int i = 0; i < 2; i++) { size_t wl = strlen(w[i]); if (!strncmp(r, w[i], wl) && !strncmp(r + wl, np, nl) && (r[wl + nl] == 0 || r[wl + nl] == '/')) return a_kopie_n(SA, h, l); }
    return NULL;
}
/* Liste np nur von fehlenden Konten gebraucht? *weg = eines davon (fürs Protokoll); kons = Konten der Konsole (einmal gelesen) */
static bool liste_nur_fehlendes_konto(ablauf *a, const si_inhalt *in, const char *np, konto_merk *km, sliste *kons, int *kons_da, const char **weg)
{
    *weg = NULL;
    for (int m = 0; m < in->n; m++) {
        sliste q = schluessel_pfade(SA, in->e[m].schluessel);
        for (int t = 0; t < q.n; t++) { const char *k = fortschritt_konto(a, q.e[t], np); if (!k) continue; if (!konto_weg(a, km, k)) return false; if (!*weg) *weg = k; }
    }
    if (!*weg) return false;   /* kein Konto in der Sicherung braucht sie - nicht nach dieser Regel */
    /* NEU 2.0 (Zusatz zu Prüfung 752, B): /user/home nicht lesbar (s_namen gäbe dann still eine leere Liste) - unklar gilt als gebraucht, nie
     * sperren; *kons_da: 0 noch nicht gelesen, 1 gelesen, -1 nicht lesbar */
    if (!*kons_da) { dliste *dl = s_liste(KN->S, "/user/home", false); *kons = (sliste){0}; *kons_da = dl ? 1 : -1;
                     for (int i = 0; dl && i < dl->n; i++) sl_add(SA, kons, dl->e[i].name);
                     if (!dl) logz(a, TP("   /user/home nicht lesbar – Trophäen-Listen werden deshalb nicht gesperrt", "   /user/home not readable – trophy lists are therefore not locked")); }
    if (*kons_da < 0) return false;
    for (int c = 0; c < kons->n; c++) {
        if (h_hat(&km->weg, kons->e[c])) continue;
        si_datei d;
        if (stat_holen(a, VERB(SA, "/user/home/", kons->e[c], "/trophy/data/", np), &d) != 0 || stat_holen(a, VERB(SA, "/user/home/", kons->e[c], "/trophy2/nobackup/data/", np), &d) != 0) return false;
    }
    return true;
}
/* NEU 2.1 (F-100; da_Chris86 22.12.2026 22:50: "wie kann der Stand auf der PS5 neuer sein?"): die Abbilder von PS4-Trophäen schreibt die PS5 bei jedem Öffnen neu,
 * auch ohne neue Trophäe. Ob dort dieselben Trophäen erspielt sind wie in der Sicherung, steht in ihrer Spiele-Liste (je Stufe, ab 0xB0 im Eintrag). Im
 * Zweifel nein - dann zeigt die Liste wie bei Spielständen, was neuer oder anders ist.
 * Prüfung 820 P3-1: gleich viele je Stufe reicht nicht - nach dem Löschen neu erspielt können es andere sein. Dazu muss es derselbe Fortschritt sein: seine Anlagezeit (+0x80) bleibt
 * beim Öffnen und bei jeder neuen Trophäe gleich (drei Stände desselben Spiels von der 13.60 und 14.42), ein neu angelegter hat eine andere */
static bool ps4_gleich_erspielt(ablauf *a, const si_stand *s)
{
    cJSON *w = s->zeilen && strstr(s->zeilen, "\"ps4tr\"") ? cJSON_Parse(s->zeilen) : NULL; if (!w) return false;
    const cJSON *o; int ja = 0, nein = 0;
    cJSON_ArrayForEach(o, w) {
        const cJSON *art = cJSON_GetObjectItemCaseSensitive(o, "art"), *or = cJSON_GetObjectItemCaseSensitive(o, "ordner"), *ei = cJSON_GetObjectItemCaseSensitive(o, "eintrag");
        if (!cJSON_IsString(art) || strcmp(art->valuestring, "ps4tr") || !cJSON_IsString(or) || !cJSON_IsString(ei)) continue;
        antwort r = bef_in(a, SA, BEF_PS4TR_EINTRAG_FRAGE, or->valuestring);
        const size_t von = 2 * 0xB0, n = 2 * 0x10, anl = 2 * 0x80, an = 2 * 8;
        if (r.code == 200 && r.text && strlen(r.text) >= 4 + von + n && strlen(ei->valuestring) >= von + n && !strncmp(r.text + 4 + von, ei->valuestring + von, n) && !strncmp(r.text + 4 + anl, ei->valuestring + anl, an)) ja++; else nein++;
    }
    cJSON_Delete(w);
    return ja > 0 && !nein;
}
int ablauf_rueck_liste(ablauf *a, const char *wurzel, ablauf_rueck **aus, const char **grund)
{
    *aus = NULL; *grund = NULL;
    const char *ordner = ablauf_sicherung_ordner(a, wurzel);
    si_inhalt *in = a_hole(SA, sizeof *in);   /* 1.9: SA = Speicher des Auftrags (RUECK_AR) */
    if (!inhalt_lesen(a, ordner, in, grund)) return -1;
    if (in->n == 0) return 0;
    ablauf_rueck *r = a_hole(SA, sizeof(ablauf_rueck) * (size_t)in->n);
    memset(r, 0, sizeof(ablauf_rueck) * (size_t)in->n);
    /* 1.9 (da_Chris86 19.12.2026 20:08): ein unterbrochenes Zurückholen - dessen Einträge sind beim nächsten Mal angehakt und werden komplett
     * überschrieben (keine Rückfrage wegen "auf der PS5 neuer"); die Merkdatei nennt ihre Schlüssel */
    sliste erneut = {0};
    {   const unsigned char *d = NULL; size_t dn = 0; arena *ta = arena_neu();
        if (KN->S->z->lies(KN->S->z, ta, VERB(ta, ordner, "/" MERK_ZURUECK), &d, &dn).code == 226 && d) {
            const char *t = a_kopie_n(SA, (const char *)d, dn);
            for (const char *p = t; *p; ) { const char *e = strchr(p, '\n'); size_t l = e ? (size_t)(e - p) : strlen(p); if (l) sl_add(SA, &erneut, a_kopie_n(SA, p, l)); if (!e) break; p = e + 1; }
        }
        arena_frei(ta); }
    konto_merk km = {0}; int kw_n = 0;   /* NEU 2.0 (4d) */
    const char **kw_id = a_hole(SA, sizeof(const char *) * (size_t)in->n); memset(kw_id, 0, sizeof(const char *) * (size_t)in->n);   /* Prüfung 750 Befund 2 */
    sliste sk = sicherung_konten(SA, in); bool *kw_alt = a_hole(SA, sizeof(bool) * (size_t)in->n); memset(kw_alt, 0, sizeof(bool) * (size_t)in->n); int kwa_n = 0, kwu_n = 0;   /* NEU 2.0 (22:50); kwu_n: Konto der Aufnahme unbekannt */
    for (int i = 0; i < in->n; i++) {
        si_eintrag *e = &in->e[i];
        if (KN->abbruch || speicher_halt(a)) break;   /* Prüfung 698 (P3-1): Seite beim Laden geschlossen - nicht zu Ende vergleichen (rueck_laden meldet "Abgebrochen") */
        stand(a, VERB(AR, T("Wird verglichen: ", "Comparing: "), e->text ? e->text : ""), 100.0 * i / in->n);
        if (!kommt_zurueck(e) || in_neuerem(in, e)) { r[i].e = NULL; continue; }
        sliste p = vergleich_pfade(SA, e);   /* Prüfung 704 P1: samt App-Datenspeicher */
        arena *ta = arena_neu(); SAR = ta;
        SAMMEL_FEHLER = 0; SAMMEL_LOG = true;   /* Prüfung 732 B1: ein Lesefehler darf nie als "fehlt" oder "anders" gelten (Zeile 118) */
        siliste l = konsole_stand(a, &p);
        SAMMEL_LOG = false;
        bool unklar = SAMMEL_FEHLER > 0;
        if (!unklar) { SAMMEL_LOG = true; pruefsummen(a, &e->s[0], &l); SAMMEL_LOG = false; unklar = SAMMEL_FEHLER > 0; }
        r[i].e = e; r[i].ordner = ordner; r[i].zustand = unklar ? -1 : kern_sicherung_zustand(&e->s[0], l.d, l.n);
        if (unklar) logz(a, VERB(AR, TP("   Vergleich unsicher – auf der PS5 nicht alles lesbar (siehe oben): ", "   comparison uncertain – not everything readable on the PS5 (see above): "), e->text ? e->text : e->schluessel));
        /* NEU 2.1 (F-100, da_Chris86 1.1.2027 10:04): Trophäen wie Spielstände - nur dieselben erspielten Trophäen gelten als "schon da" */
        if ((r[i].zustand == SI_NEUER || r[i].zustand == SI_ANDERS) && ps4_gleich_erspielt(a, &e->s[0])) r[i].zustand = SI_GLEICH;
        /* NEU 2.0 (Prüfung 752 "Schon da + Stand davor"; 1.9 verglich nur mit dem neuesten Stand - app.c 7732 wechselte den Stand ohne neuen
         * Vergleich): Zustand der Konsole auch gegenüber dem Stand davor, damit "auf der PS5 neuer" und die Frage "Neueres überschreiben?" für den
         * gewählten Stand gelten */
        if (e->sn > 1) {
            if (r[i].zustand == -1) r[i].zustand_davor = -1;
            else { SAMMEL_FEHLER = 0; SAMMEL_LOG = true; pruefsummen(a, &e->s[1], &l); SAMMEL_LOG = false;
                   r[i].zustand_davor = SAMMEL_FEHLER > 0 ? -1 : kern_sicherung_zustand(&e->s[1], l.d, l.n);
                   if ((r[i].zustand_davor == SI_NEUER || r[i].zustand_davor == SI_ANDERS) && ps4_gleich_erspielt(a, &e->s[1])) r[i].zustand_davor = SI_GLEICH; }
        }
        SAR = NULL; arena_frei(ta);
        r[i].wahl = r[i].zustand == SI_FEHLT || r[i].zustand == SI_ANDERS;
        if (h_hat(&erneut, e->schluessel)) {   /* 1.9: aus einem unterbrochenen Zurückholen */
            r[i].erneut = true; r[i].wahl = true;
            {   arena *ta = arena_neu();   /* halb geschriebene Dateien daneben (".ps5c") weg - auch wenn der Nutzer den Eintrag abwählt */
                for (int s = 0; s < e->sn; s++) for (int j = 0; j < e->s[s].dn; j++)
                    if (!e->s[s].d[j].ordner) {
                        const char *pf = e->s[s].d[j].pfad, *sl = strrchr(pf, '/'); bef_in(a, ta, BEF_ZURUECK_REST, pf);
                        /* Prüfung 806 P2-2: PS4-Fortschritt, der beim Ersetzen aufgehoben wurde - sein Eintrag in Sonys Liste ist noch der alte, also kommt er zurück */
                        if (sl && zugriff_ps4tr_pfad(a_kopie_n(ta, pf, (size_t)(sl - pf)), NULL, NULL)) bef_in(a, ta, BEF_ZURUECK_ALT, zs2(ta, pf, "zurueck"));
                    }
                arena_frei(ta); }
            if (r[i].zustand == SI_NEUER || r[i].zustand == SI_GLEICH) r[i].zustand = SI_ANDERS;
            if (r[i].zustand_davor == SI_NEUER || r[i].zustand_davor == SI_GLEICH) r[i].zustand_davor = SI_ANDERS;   /* NEU 2.0 (Prüfung 752): wie oben */
        }
        /* NEU 2.0 (Prüfung 752 Nr. 3): die Kontosperre (Konto fehlt, Konto einer alten Aufnahme fehlt oder unbekannt) gilt in JEDEM Zustand - auch
         * "anders" (ein Teil liegt noch da), "auf der PS5 neuer", "nicht lesbar" und vorgemerkt aus einem unterbrochenen Zurückholen; vorher nur bei
         * "fehlt", dann war die Zeile vorangehakt und kam samt Eintrag in Sonys Liste zurück.
         * 1.9 kannte keine Kontosperre. */
        if (konto_fehlt(a, mit_zeilen_konto(SA, e, &p), &km, &kw_id[i])) { r[i].kein_konto = true; r[i].wahl = false; kw_n++; }   /* NEU 2.0 (4d): kommt nicht zurück; 22:24: auch Aufnahmen des Kontos */
        else if ((kw_id[i] = aufn_alt_konto_weg(a, e, &km, &sk)) != NULL) { r[i].kein_konto = true; r[i].wahl = false; kw_alt[i] = true; if (kw_id[i] == KONTO_UNBEKANNT) kwu_n++; else { kw_n++; kwa_n++; } }   /* NEU 2.0 (22:50): Aufnahme aus alter Sicherung, ein Konto der Sicherung fehlt */
    }
    {   sliste kons = {0}; int kons_da = 0;   /* NEU 2.0 (22:24): Trophäen-Listen, die nur ein fehlendes Konto braucht */
        for (int i = 0; i < in->n && !KN->abbruch; i++) {
            if (!r[i].e || r[i].kein_konto) continue;   /* NEU 2.0 (Prüfung 752 Nr. 3): in jedem Zustand, nicht nur "fehlt" */
            sliste p = schluessel_pfade(SA, r[i].e->schluessel); const char *np = liste_npwr(a, &p), *weg = NULL;
            if (!np || !liste_nur_fehlendes_konto(a, in, np, &km, &kons, &kons_da, &weg)) continue;
            r[i].kein_konto = true; r[i].wahl = false; kw_n++; kw_id[i] = weg;
        } }
    /* Prüfung 750 Befund 2 ("kein stummer Abbruch"): je Konto der geprüfte Pfad und die Antwort, je Eintrag sein Text (Protokoll-Form,
     * "Konto N" - nie der Name des Kontos) */
    {   int zl = 0;
        for (int q = 0; q < km.weg.n && zl <= 1000; q++) {
            logz(a, VERB(AR, TP("   Konto ", "   account "), km.weg.e[q], TP(" gibt es auf der Konsole nicht mehr – geprüft: /user/home/", " no longer exists on the console – checked: /user/home/"),
                         km.weg.e[q], TP(" → Antwort 550 (nicht vorhanden)", " → answer 550 (not there)")));
            for (int i = 0; i < in->n; i++) {
                if (!kw_id[i] || !r[i].e || strcmp(kw_id[i], km.weg.e[q])) continue;
                if (++zl > 1000) { logz(a, TP("      … (weitere nicht aufgeführt)", "      … (more not listed)")); break; }
                if (kw_alt[i]) { sliste pp = schluessel_pfade(AR, r[i].e->schluessel);   /* NEU 2.0 (22:50): Grund, Kennungen und Pfad */
                    logz(a, VERB(AR, TP("      kommt nicht zurück (Aufnahme aus einer älteren Sicherung ohne Kontoangabe – nur, wenn alle Konten der Sicherung da sind: ",
                                        "      cannot be restored (capture from an older backup without account information – only if all accounts of the backup are present: "),
                                 sl_join(AR, &sk, ", "), "): ", r[i].e->text ? r[i].e->text : r[i].e->schluessel, " – ", pp.n ? pp.e[0] : "")); }
                else logz(a, VERB(AR, TP("      kommt nicht zurück: ", "      cannot be restored: "), r[i].e->text ? r[i].e->text : r[i].e->schluessel));
            }
        } }
    {   int zl = 0;   /* NEU 2.0 (22:50, Entscheidung Hauptsitzung zu Punkt 3): Sicherung ohne Kontokennung - je Eintrag Grund und Pfad, nie eine Kennung/ein Name */
        for (int i = 0; i < in->n && zl <= 1000; i++) {
            if (kw_id[i] != KONTO_UNBEKANNT || !r[i].e) continue;
            if (++zl > 1000) { logz(a, TP("      … (weitere nicht aufgeführt)", "      … (more not listed)")); break; }
            sliste pp = schluessel_pfade(AR, r[i].e->schluessel);
            logz(a, VERB(AR, TP("      kommt nicht zurück – Konto der Aufnahme unbekannt (ältere Sicherung ohne Kontoangabe): ",
                                "      cannot be restored – account of the capture unknown (older backup without account information): "),
                         r[i].e->text ? r[i].e->text : r[i].e->schluessel, " – ", pp.n ? pp.e[0] : ""));
        } }
    if (kw_n) logz(a, a_fmt(AR, TP("   %d Einträge gehören zu einem Konto, das es auf der Konsole nicht mehr gibt – nicht angehakt, sie kommen nicht zurück (Sony legt Konten selbst an)",
                                 "   %d entries belong to an account that no longer exists on the console – not ticked, they cannot be restored (Sony creates accounts itself)"), kw_n));
    if (kwa_n) logz(a, a_fmt(AR, TP("   davon %d Aufnahmen aus einer älteren Sicherung ohne Kontoangabe: ein Konto dieser Sicherung fehlt auf der Konsole – sie kommen nicht zurück",
                                  "   of these, %d captures from an older backup without account information: an account of this backup is missing on the console – they cannot be restored"), kwa_n));   /* NEU 2.0 (22:50) */
    if (kwu_n) logz(a, a_fmt(AR, TP("   %d Aufnahmen: Konto der Aufnahme unbekannt (ältere Sicherung ohne Kontoangabe) – nicht angehakt, sie kommen nicht zurück",
                                  "   %d captures: account of the capture unknown (older backup without account information) – not ticked, they cannot be restored"), kwu_n));   /* NEU 2.0 (22:50, Punkt 3) */
    if (KN->abbruch) { *aus = NULL; return 0; }
    int m = 0;   /* die nicht angebotenen heraus */
    for (int i = 0; i < in->n; i++) if (r[i].e) r[m++] = r[i];
    *aus = r;
    return m;
}

/* NEU 2.0 (B12, .24 25.12.2026: die Löschliste warnte "lässt sich nicht zurückholen", obwohl GT7 gesichert war): Schlüssel der neuesten
 * Sicherung mit ihrer Zeit - nach jedem Überblick (Nachschauen, Sichern) neu; nur Anzeige, nie eine Entscheidung beim Löschen. */
static pthread_mutex_t GS_M = PTHREAD_MUTEX_INITIALIZER;
static arena *GS_A = NULL; static mtab GS_T;
static void gs_setzen(arena *na, mtab nt) { pthread_mutex_lock(&GS_M); arena *alt = GS_A; GS_A = na; GS_T = nt; pthread_mutex_unlock(&GS_M); if (alt) arena_frei(alt); }
long long ablauf_gesichert_am(const char *schluessel)
{
    long long z = 0;
    if (!schluessel) return 0;
    pthread_mutex_lock(&GS_M);
    if (GS_A) { const long long *p = mt_hole(&GS_T, schluessel); if (p) z = *p; }
    pthread_mutex_unlock(&GS_M);
    return z;
}
/* 27.12.2026 (B12 nachgeprüft): "mit Backup zurückholbar" darf nur dastehen, wenn genau das gesichert ist, was gerade auf der Konsole liegt (Pfad,
 * Größe, Zeit wie beim Sichern) und es auch zurückkommen kann. Ist der Spielstand seit dem Sichern weitergespielt, das Konto weg, etwas nicht
 * lesbar oder der Eintrag sehr groß (über 300 Dateien - zu lange für jeden Überblick), bleibt die Warnung von 1.9 stehen. */
static bool gs_unveraendert(ablauf *a, const si_eintrag *e, const mtab *funde, konto_merk *km)
{
    if (e->sn <= 0 || !e->schluessel || e->s[0].dn <= 0 || e->s[0].dn > 300) return false;
    const eintrag *f = mt_hole(funde, e->schluessel);   /* Prüfung 756: dieselben Pfade wie Sichern und Vergleich (Spieldatei samt App-Datenspeicher) */
    if (!f) return false;   /* steht nicht in der Liste - dann fragt auch niemand */
    sliste p = eintrag_pfade(SA, f);
    if (p.n == 0 || konto_fehlt(a, mit_zeilen_konto(SA, e, &p), km, NULL)) return false;
    SAMMEL_FEHLER = 0; SAMMEL_LOG = false;
    siliste l = konsole_stand(a, &p);
    return !SAMMEL_FEHLER && wie_gesichert(&e->s[0], &l);
}
void ablauf_sicherung_ueberblick(ablauf *a, ablauf_ueberblick *u)
{
    memset(u, 0, sizeof *u); u->ort = -1;
    if (!KN->S) return;
    ablauf_ziel z[10]; int n = ablauf_sicherung_ziele(a, z, 10);
    u->geprueft = true; u->ziele = n;
    arena *ta = arena_neu(); SAR = ta;   /* nur Zahlen kommen heraus - die gelesene Liste wird danach frei */
    arena *gna = arena_neu(); mtab gnt = mt_neu(false);   /* NEU 2.0 (B12) */
    konto_merk ukm = {0};   /* NEU 2.0 (4d) */
    sliste ukons = {0}; int ukons_da = 0;   /* NEU 2.0 (22:24) */
    for (int i = 0; i < n; i++) {
        if (!z[i].hat_sicherung) continue;
        {   const char *o = ablauf_sicherung_ordner(a, z[i].wurzel); si_datei md;   /* 1.9: Merkdatei eines unterbrochenen Laufs */
            if (stat_holen(a, VERB(SA, o, "/" MERK_SICHERN), &md) == 1) u->si_unterbrochen = true;
            if (stat_holen(a, VERB(SA, o, "/" MERK_ZURUECK), &md) == 1) u->zu_unterbrochen = true; }
        si_inhalt in; const char *grund = NULL;
        if (!inhalt_lesen(a, ablauf_sicherung_ordner(a, z[i].wurzel), &in, &grund)) { u->unlesbar = true; if (in.neuer_format) u->neuer_version = true; continue; }   /* Prüfung 729 P2-2: nicht still "noch keine Sicherung" */
        long long t = 0;
        for (int k = 0; k < in.n; k++) if (in.e[k].sn > 0 && in.e[k].s[0].zeit > t) t = in.e[k].s[0].zeit;
        if (t <= u->zeit) continue;   /* mehrere Ziele: die neueste Sicherung zählt */
        u->zeit = t; u->ort = z[i].ort; u->eintraege = in.n; u->fehlt = 0; u->pruefbar = 0;
        arena_frei(gna); gna = arena_neu(); gnt = mt_neu(false);   /* NEU 2.0 (B12): nur die neueste Sicherung */
        mtab funde = mt_neu(false); FUER_ALLE(f) { const char *fs = kern_sicherung_schluessel(SA, f); if (fs) mt_setze(SA, &funde, fs, f); }
        sliste usk = sicherung_konten(SA, &in);   /* NEU 2.0 (22:50) */
        for (int k = 0; k < in.n; k++) {
            if (!kommt_zurueck(&in.e[k]) || in_neuerem(&in, &in.e[k])) continue;   /* 1.9: nicht zurückholbar - fehlt nicht im Sinne der Startseite */
            if (gs_unveraendert(a, &in.e[k], &funde, &ukm)) { long long *zp = a_hole(gna, sizeof *zp); *zp = in.e[k].s[0].zeit; mt_setze(gna, &gnt, a_kopie(gna, in.e[k].schluessel), zp); }
            sliste p = schluessel_pfade(SA, in.e[k].schluessel);
            bool da = false; si_datei d;
            for (int j = 0; j < p.n && !da; j++) da = stat_holen(a, p.e[j], &d) != 0;   /* P3-6: unklar gilt als da (nicht als fehlt) */
            if (p.n > 0 && !da && konto_fehlt(a, mit_zeilen_konto(SA, &in.e[k], &p), &ukm, NULL)) continue;   /* NEU 2.0 (4d): Konto gibt es nicht mehr - nicht zurückholbar, fehlt nicht im Sinne der Startseite */
            if (p.n > 0 && !da && aufn_alt_konto_weg(a, &in.e[k], &ukm, &usk)) continue;   /* NEU 2.0 (22:50): Aufnahme aus alter Sicherung, ein Konto der Sicherung fehlt - ebenso */
            {   const char *np = p.n > 0 && !da ? liste_npwr(a, &p) : NULL, *weg = NULL;   /* NEU 2.0 (22:24): Liste nur eines fehlenden Kontos */
                if (np && liste_nur_fehlendes_konto(a, &in, np, &ukm, &ukons, &ukons_da, &weg)) continue; }
            if (p.n > 0) u->pruefbar++;
            if (p.n > 0 && !da) u->fehlt++;
        }
    }
    SAR = NULL; arena_frei(ta);
    gs_setzen(gna, gnt);   /* NEU 2.0 (B12) */
}

/* NEU 1.9 (da_Chris86 20.12.2026: "Wie kann der Nutzer die Sicherung löschen, wenn er sie nicht mehr braucht?" - Entscheidung: nur ganz):
 * die Sicherung DIESER PS5 auf allen Zielen löschen, nur nach "LÖSCHEN"; Sicherungen anderer Konsolen bleiben. */
static char BILDER_ORDNER[420];
void ablauf_sicherung_loeschen(ablauf *a)
{
    if (!KN->S) return;
    BILDER_ORDNER[0] = 0;   /* Prüfung 712 P3-9 */
    ablauf_ziel z[10]; int n = ablauf_sicherung_ziele(a, z, 10), da = 0;
    for (int i = 0; i < n; i++) if (z[i].hat_sicherung) da++;
    if (!da) { melden(a, T("Keine Sicherung", "No backup"), true, T("Auf keinem Laufwerk liegt eine Sicherung dieser PS5.", "There is no backup of this PS5 on any drive.")); return; }
    /* 1.9 (Konsolentest .102 20.12.2026 15:24): Frage mit zwei Knöpfen - eine Texteingabe gibt es am Fernseher nur bei "Alles bereinigen" */
    bool ja = frage_wahl(a, T("Deine Sicherung dieser PS5 wird ganz gelöscht – alles, was PS5 Cleanup gesichert hat: Apps, Spielstände, Trophäen, Bilder und Videos. "
                              "Das lässt sich nicht rückgängig machen.",
                              "Your backup of this PS5 will be deleted completely – everything PS5 Cleanup backed up: apps, saves, trophies, captures. "
                              "This cannot be undone."),
                         T("Sicherung löschen?", "Delete backup?"), T("Abbrechen", "Cancel"), T("Sicherung löschen", "Delete backup"));
    if (!ja) { logz(a, TP("Sicherung löschen: abgebrochen - nichts gelöscht", "Delete backup: cancelled - nothing deleted")); return; }
    const char *fehler = NULL;
    for (int i = 0; i < n; i++) {
        if (!z[i].hat_sicherung) continue;
        const char *o = ablauf_sicherung_ordner(a, z[i].wurzel);
        antwort r = bef(a, BEF_SICHERUNG_WEG, o);
        logz(a, VERB(AR, TP("Sicherung löschen: ", "Delete backup: "), o, " -> ", r.text ? r.text : "-"));
        if (r.code != 200 && !fehler) fehler = r.text ? r.text : "-";
    }
    if (fehler) melden(a, T("Sicherung nicht ganz gelöscht", "Backup not fully deleted"), false,
                       VERB(AR, T("Ein Teil ließ sich nicht löschen (", "Part of it could not be deleted ("), fehler,
                            T("). Am PC lässt sich der Ordner PS5-Cleanup-Sicherung auf dem Laufwerk löschen.", "). On a PC, the folder PS5-Cleanup-Sicherung on the drive can be deleted.")));
    else melden(a, T("Sicherung gelöscht", "Backup deleted"), true, T("Deine Sicherung dieser PS5 ist gelöscht. Du kannst jederzeit neu sichern.", "Your backup of this PS5 is deleted. You can back up again at any time."));
}

static int pfad_vgl(const void *x, const void *y) { return strcmp(((const si_datei *)x)->pfad, ((const si_datei *)y)->pfad); }

static bool ist_archiv(const si_stand *s);   /* weiter unten */
/* PKG-App: app.pkg aus der Sicherung über Sonys Installer; wartet, bis Sony die App führt und app.pkg vollständig da ist */
static bool weiter_fn(long long n); static void wach(void);
/* liegt die App (app.pkg in voller Größe) auf der PS5 - intern, auf dem erweiterten Speicher oder der M.2? */
static bool app_liegt_da(ablauf *a, const si_datei *d)
{
    /* 1.9 (Konsolentest .102 21.12.2026, Apollo APOL00004): Sony legt eine PS4-App je nach Einstellung auch auf den erweiterten
     * Speicher oder die M.2 - dort gilt sie genauso als installiert */
    si_datei jetzt;
    if (stat_holen(a, d->pfad, &jetzt) == 1 && jetzt.groesse == d->groesse) return true;
    return beginnt(d->pfad, "/user/app/") && ((stat_holen(a, VERB(AR, USB_ERW, d->pfad), &jetzt) == 1 && jetzt.groesse == d->groesse)
                                              || (stat_holen(a, VERB(AR, M2, d->pfad), &jetzt) == 1 && jetzt.groesse == d->groesse));
}
static bool app_installieren(ablauf *a, const char *ordner, const si_stand *s, const si_datei *d, char kennung[10])
{
    const char *q = VERB(AR, ordner, "/", s->ablage, d->pfad);
    if (ist_archiv(s)) {   /* 1.9: Sonys Installer braucht eine echte Datei - aus dem Archiv holen (wird danach gelöscht) */
        /* Prüfung 710 P1-1: PKG-INSTALL nimmt nur ".../<Kennung>/app.pkg" - darum in einen Ordner mit der Kennung */
        bef(a, BEF_SICHERUNG_WEG, VERB(AR, ordner, "/staende/laeuft_pkg"));
        q = VERB(AR, ordner, "/staende/laeuft_pkg/", kennung, "/app.pkg");
        zugriff_sicherung_weiter = weiter_fn;   /* Fortschritt, Abbrechen und Wachhalten auch beim Holen (große Apps) */
        antwort rh = bef(a, BEF_ARCHIV_HOLEN, zs3(AR, a_fmt(AR, "%s/%s?ps5c@%lld:%lld", ordner, s->ablage, d->versatz, d->groesse), q, d->sha256));
        zugriff_sicherung_weiter = NULL;
        if (rh.code != 200) { logz(a, VERB(AR, TP("   App nicht installiert: ", "   app not installed: "), kennung, " (", rh.text, ")")); return false; }
    }
    antwort r = bef(a, BEF_PKG_INSTALL, zs2(AR, q, kennung));
    if (r.code != 200) { logz(a, VERB(AR, TP("   App nicht installiert: ", "   app not installed: "), kennung, " (", r.text, ")")); return false; }
    if (!strncmp(r.text, "200 0", 5)) return true;   /* schon installiert */
    if (KN->simulation) return true;
    long long grenze = 120 + d->groesse / (20LL * 1024 * 1024);   /* Sekunden: 2 min + 20 MB/s */
    for (long long t = 0; t < grenze && !KN->abbruch; t += 2) {
        struct timespec w = { 2, 0 }; nanosleep(&w, NULL);
        wach();   /* Prüfung 710 P1-1: auch beim Warten auf Sonys Installer */
        if (app_liegt_da(a, d) && bef(a, BEF_EINGETRAGEN_FRAGE, kennung).code == 200) return true;
        stand(a, a_fmt(AR, T("App wird installiert: %s (%lld s)", "Installing app: %s (%lld s)"), kennung, t), ABLAUF_BALKEN_GLEICH);
    }
    logz(a, VERB(AR, TP("   Installation nicht fertig geworden: ", "   installation did not finish: "), kennung));
    return false;
}

static bool trophae_pfad(const char *p, char konto[9]);
/* 1 = etwas zurückgeholt, 2 = alles war schon genau so da (Trophäen), 0 = Fehler.
 * PS4-Spiele: in Sonys Liste kommen sie erst am Ende, je Konto alle zusammen (wiederherstellen_lauf, SITE PS4TR-ABGLEICH) */
/* 1.9: wo eine Datei in der Sicherung liegt - im Archiv des Stands ("…X.tar?ps5c@versatz:größe") oder (ältere Sicherungen) als eigene Datei */
static bool ist_archiv(const si_stand *s) { size_t l = s->ablage ? strlen(s->ablage) : 0; return l > 4 && !strcmp(s->ablage + l - 4, ".tar"); }
static const char *quelle_pfad(arena *ar, const char *ordner, const si_stand *s, const si_datei *d)
{
    return ist_archiv(s) ? a_fmt(ar, "%s/%s?ps5c@%lld:%lld", ordner, s->ablage, d->versatz, d->groesse) : VERB(ar, ordner, "/", s->ablage, d->pfad);
}
static const si_stand *rueck_stand(const ablauf_rueck *z) { int k = z->stand > 0 && z->stand < z->e->sn ? z->stand : 0; return &z->e->s[k]; }   /* 1.9: neuester oder der davor */
int ablauf_rueck_zustand(const ablauf_rueck *z)   /* NEU 2.0 (Prüfung 752 "Schon da + Stand davor"): Zustand gegenüber dem gewählten Stand */
{
    if (!z) return 0;
    if (z->stand == 1 && z->e && z->e->sn > 1 && z->zustand != -1) return z->zustand_davor;
    return z->zustand;
}
static sliste TEIL_LISTE;   /* NEU 1.9 (Prüfung 720 P2): Spielstände, die Sonys Liste nur teilweise führt (Namen, je Zurückholen) */
static sliste KACHEL_SPAETER;   /* NEU 1.9 (20.12.2026): Kacheln, die Sony beim Zurückholen nicht übernommen hat (Namen) */
/* Prüfung 717 P3-1: hat eintrag_zurueck schon etwas auf die Konsole geschrieben (Datei, Ordner, App)? Nur dann ist ein Fehlschlag "halb" */
static bool ZU_BEGONNEN;
static int AUFR_BLIEB;   /* Prüfung 748 P3-10: nach dem Anhalten nicht wieder entfernte, eben neu angelegte Dateien/Ordner (je Zurückholen) */
/* Prüfung 748 P3-10 (Kein stummer Abbruch): ein liegen gebliebenes Teil mit Pfad und Grund bzw. Antwort ins Protokoll - Pfade tragen nur die
 * Kontonummer, nie einen Kontonamen */
static void aufr_blieb(ablauf *a, const char *pfad, bool erlaubt, antwort w)
{
    const char *grund = !erlaubt ? TP("Pfad nicht freigegeben", "path not permitted") : w.text && w.text[0] ? w.text : a_fmt(AR, "%d", w.code);
    logz(a, VERB(AR, TP("   blieb liegen: ", "   remained: "), pfad ? pfad : "", " (", grund, ")"));
    AUFR_BLIEB++;
}
/* NEU 2.0 (Konsolentest .43 26.12.2026): kurzer Grund eines gescheiterten Eintrags für die Schlussmeldung (statt "siehe Protokoll") - die genaue
 * Antwort steht weiter im Protokoll */
static const char *ZU_GRUND;
static const char *zu_grund_kurz(antwort r)
{
    const char *t = r.text ? r.text : "";
    if (strstr(t, "nicht anlegbar") && strstr(t, "No such file")) return T("Ordner fehlt auf dieser PS5", "folder missing on this PS5");
    if (strstr(t, "No space")) return T("kein Platz auf der PS5", "no space on the PS5");
    if (strstr(t, "beschädigt")) return T("Datei in der Sicherung beschädigt", "file in the backup is damaged");
    if (strstr(t, "nicht erlaubt") || strstr(t, "Verknüpfung")) return T("Ziel nicht erlaubt", "target not permitted");
    if (strstr(t, "keine Datei") || strstr(t, "nicht lesbar")) return T("in der Sicherung nicht lesbar", "not readable in the backup");
    return T("ließ sich nicht schreiben", "could not be written");
}
/* Prüfung 776 P3-3: Ordner über einem Eintrag, die dieses Zurückholen anlegen musste (frisch installierte PS5, E-2912-02) - äußere zuerst. Wird ein
 * Eintrag zurückgenommen, gehen sie wieder mit, soweit sie leer sind (RMD entfernt nur Leeres; ein Fehlschlag heißt: es liegt etwas darin) */
static sliste ELTERN_NEU;
static void eltern_merken(ablauf *a, const char *antw, const char *pfad)   /* Antwort "200 ... ab <erster angelegter Ordner>" */
{
    const char *ab = antw ? strstr(antw, " ab /") : NULL; if (!ab) return;
    ab += 4; size_t n = strlen(ab);
    if (strncmp(pfad, ab, n) != 0 || pfad[n] != '/') return;
    for (size_t i = n; pfad[i]; i++) if (pfad[i] == '/') sl_add(AR, &ELTERN_NEU, a_kopie_n(AR, pfad, i));
}
static bool rechte_spaeter(const char *antw)   /* Prüfung 777 P3-2: nur im eigenen Teil der Antwort, nicht in einem Ordnernamen dahinter */
{
    const char *s = antw ? strstr(antw, "Rechte spaeter") : NULL, *ab = antw ? strstr(antw, " ab /") : NULL; return s && (!ab || s < ab);
}
static void eltern_neu_weg(ablauf *a) { for (int t = ELTERN_NEU.n - 1; t >= 0; t--) bef(a, BEF_RMD, ELTERN_NEU.e[t]); }
/* NEU 2.0 (O4 "ganz oder gar nicht"): was dieser Lauf von einem Eintrag neu angelegt hat, wieder entfernen - nie etwas, das vorher schon da war */
static bool neu_wieder_weg(ablauf *a, const sliste *neu_d, const sliste *neu_o)   /* true = nichts davon blieb liegen */
{
    int weg_n = 0, bleibt_n = 0; si_datei xs;
    for (int t = neu_d->n - 1; t >= 0; t--) {
        if (!zugriff_sicherung_zurueck_ok(neu_d->e[t])) { bleibt_n++; aufr_blieb(a, neu_d->e[t], false, (antwort){0}); continue; }
        antwort w = bef(a, BEF_DELE, neu_d->e[t]);
        if (w.code < 300 || stat_holen(a, neu_d->e[t], &xs) == 0) weg_n++; else { bleibt_n++; aufr_blieb(a, neu_d->e[t], true, w); }   /* Prüfung 748 P3-10 */
    }
    for (int t = neu_o->n - 1; t >= 0; t--) {
        if (!zugriff_sicherung_zurueck_ok(neu_o->e[t])) { bleibt_n++; aufr_blieb(a, neu_o->e[t], false, (antwort){0}); continue; }
        antwort w = bef(a, BEF_RMD, neu_o->e[t]);
        if (w.code < 300 || stat_holen(a, neu_o->e[t], &xs) == 0) weg_n++; else { bleibt_n++; aufr_blieb(a, neu_o->e[t], true, w); }   /* Prüfung 748 P3-10 */
    }
    eltern_neu_weg(a);
    logz(a, a_fmt(AR, TP("   ganz oder gar nicht: %d neu angelegte Dateien/Ordner dieses Eintrags wieder entfernt%s",
                         "   all or nothing: %d newly created files/folders of this entry removed again%s"),
                  weg_n, bleibt_n ? TP(" - einige blieben (siehe Protokoll)", " - some remained (see log)") : ""));
    return bleibt_n == 0;
}
/* NEU 2.1 (Prüfung 805 Nr. 4, F-113): PS4-Fortschritt, der schon auf der PS5 lag, liegt beim Ersetzen daneben (<Datei>.ps5c_alt), bis sein Eintrag in Sonys
 * Spiele-Liste steht. Klappt der nicht, kommt er zurück - sonst passten Fortschritt und Liste nicht mehr zusammen, und die PS5 zeigte keine Trophäen mehr */
static sliste ALT_DATEIEN;   /* je Zurückholen: die Dateien, deren alter Stand noch daneben liegt, bis ihr Spiel in Sonys Liste steht */
static bool alt_fertig(ablauf *a, const sliste *d, bool zurueck)   /* true = alle erledigt */
{
    bool ok = true; int lag = 0;
    for (int i = 0; i < d->n; i++) {
        const antwort r = bef(a, BEF_ZURUECK_ALT, zs2(AR, d->e[i], zurueck ? "zurueck" : "weg"));
        if (r.code == 200 && r.text && !strcmp(r.text, "200 OK")) lag++;
        if (r.code != 200) { ok = false; logz(a, VERB(AR, zurueck ? TP("   vorheriger Stand nicht zurückgelegt: ", "   previous state not put back: ") : TP("   blieb liegen: ", "   remained: "), d->e[i], ".ps5c_alt (", r.text ? r.text : "", ")")); }
    }
    if (zurueck && ok && lag) logz(a, TP("   der Fortschritt, der vorher auf der PS5 war, liegt wieder an seinem Platz", "   the progress that was on the PS5 before is back in its place"));
    return ok;
}
static int eintrag_zurueck(ablauf *a, const ablauf_rueck *z, int *uebersprungen, int *trophae_da)
{
    ZU_GRUND = NULL;   /* NEU 2.0 (.43) */
    const si_stand *s = rueck_stand(z);
    si_datei *d = a_hole(AR, sizeof(si_datei) * (size_t)(s->dn ? s->dn : 1));
    memcpy(d, s->d, sizeof(si_datei) * (size_t)s->dn);
    qsort(d, (size_t)s->dn, sizeof *d, pfad_vgl);   /* Ordner vor ihrem Inhalt */
    /* NEU 1.9 (20.12.2026): App aus Sonys Installer (app.pkg) oder Tool-Kachel (nur sce_sys u. ä. - wird danach bei Sony eingetragen) */
    bool pkg_app = false; char kachel_id[10] = "";
    for (int i = 0; i < s->dn; i++) {
        const char *p = d[i].pfad;
        if (d[i].ordner || !beginnt(p, "/user/app/") || strlen(p) < 20 || p[19] != '/') continue;
        if (!strcmp(p + 19, "/app.pkg")) pkg_app = true;
        else if (!strcmp(p + 19, "/sce_sys/param.json")) { memcpy(kachel_id, p + 10, 9); kachel_id[9] = 0; }
    }
    bool ok = true, pkg_versucht = false; int geschrieben = 0, schon_da = 0;   /* Prüfung 718 P2-1: pkg_versucht */
    long long zt_eintrag = jetzt_ms();
    /* 1. App über Sonys Installer (die Dateien unter /user/app legt Sony selbst an) */
    for (int i = 0; i < s->dn && ok; i++) {
        char k[10] = "";
        if (d[i].ordner || !beginnt(d[i].pfad, "/user/app/") || strlen(d[i].pfad) != 10 + 9 + 8 || strcmp(d[i].pfad + 19, "/app.pkg")) continue;
        memcpy(k, d[i].pfad + 10, 9);
        pkg_versucht = true;   /* Prüfung 718 P2-1: Sonys Installer kann schon angefangen haben */
        /* Prüfung 815 P3: blendet ein anderes Programm die Spiele WÄHREND des Installierens aus, kann die App in dessen Ordner gelandet sein - dann nachsehen, ob sie wirklich da ist */
        if (a->sichtbar) a->sichtbar(a->sichtbar_ctx, 1);
        volatile bool gut = false;
        VERSUCHE { gut = app_installieren(a, z->ordner, s, &d[i], k); } FANGE { if (a->sichtbar) a->sichtbar(a->sichtbar_ctx, 2); WEITERWERFEN(); } ENDE_VERSUCHE;
        ok = gut;
        if (a->sichtbar && !a->sichtbar(a->sichtbar_ctx, 2) && ok) {
            const bool da = a->sichtbar(a->sichtbar_ctx, 4) && (KN->simulation || app_liegt_da(a, &d[i]));
            logz(a, VERB(AR, TP("   Während des Installierens hat ein anderes Programm die Spiele kurz ausgeblendet – ", "   Another program briefly hid the games during the installation – "),
                         da ? TP("die App ist trotzdem da.", "the app is there nevertheless.") : TP("die App ist danach nicht da.", "the app is missing afterwards.")));
            if (!da) ok = false;
        }
        if (!ok && !ZU_GRUND) ZU_GRUND = T("Installieren ging nicht", "installation failed");   /* NEU 2.0 (.43) */
        bef(a, BEF_SICHERUNG_WEG, VERB(AR, z->ordner, "/staende/laeuft_pkg"));   /* 1.9: die aus dem Archiv geholte Kopie (Prüfung 710 P1-1: Ordner) */
        if (ok && ist_archiv(s)) WEITER.basis += d[i].groesse;   /* Prüfung 711 P3-4: kein Rücksprung der Anzeige bei der nächsten Datei */
        if (ok) geschrieben++;
    }
    /* 2. Ordner und Dateien */
    arena *ea = arena_neu();   /* Prüfung 707 P2-1: Befehle und Antworten dieses Eintrags - danach frei */
    bool *spaet = a_hole(AR, (size_t)(s->dn ? s->dn : 1)); memset(spaet, 0, (size_t)(s->dn ? s->dn : 1));   /* Prüfung 705 P2-2 */
    bool zurueckgenommen = false;   /* Prüfung 764 P3-3: ganz zurückgenommen - nichts Halbes, der Eintrag wird nicht als "nicht fertig" vorgemerkt */
    const bool aufnahme = z->e->kat == 4 || (s->zeilen && strstr(s->zeilen, "\"aufnahme\""));   /* Prüfung 769 P3-5: auch am Bereich - beschädigte Zeilen nennen es womöglich nicht */
    int i2 = 0, ersetzt = 0;   /* ersetzt (Prüfung 764 P3-3): vorhandene Dateien, die dieser Lauf überschrieben hat */
    sliste alt_d = {0}; int alt_n = 0;   /* NEU 2.1 (Prüfung 805 Nr. 4): PS4-Fortschritt, der schon da war; alt_n davon ersetzt */
    sliste neu_d = {0}, neu_o = {0};   /* NEU 2.0 (O4): in diesem Lauf neu angelegt - fürs Anhalten "ganz oder gar nicht" */
    for (int i = 0; i < s->dn && ok && !KN->abbruch && !speicher_halt(a); i++, i2 = i) {
        if (!zugriff_sicherung_zurueck_ok(d[i].pfad) || (pkg_app && beginnt(d[i].pfad, "/user/app/"))) { if (!beginnt(d[i].pfad, "/user/app/")) (*uebersprungen)++; continue; }   /* App von Sony: deren Dateien legt der Installer an */
        {   /* NEU 2.1 (F-100, da_Chris86 1.1.2027: "lass doch einfach den Nutzer sichern und wiederherstellen mit den Trophäen, was sie wollen"): auch vorhandene Trophäen
             * kommen zurück. Genau Gleiches bleibt liegen. Die Datei wird ersetzt (eine neue an ihre Stelle), nie überschrieben, und nur, wenn die Trophäen nicht
             * geöffnet sind (Prüfung 699, Absturz 19.12.2026 08:31 auf der .102) */
            char k[9]; si_datei da;
            if (!d[i].ordner && trophae_pfad(d[i].pfad, k) && stat_holen(a, d[i].pfad, &da) != 0) {
                arena *ta = arena_neu(); antwort h = bef_in(a, ta, BEF_SHA_FRAGE, d[i].pfad); long long hn = 0; char hs[65] = "";
                const bool gleich = h.code == 200 && h.text && sscanf(h.text, "200 %lld %64s", &hn, hs) == 2 && !strcmp(hs, d[i].sha256);
                arena_frei(ta);
                if (gleich) {   /* ein unterbrochenes Zurückholen kann den vorherigen Stand daneben liegen gelassen haben - der wird unten mit entschieden */
                    char k3[9], np3[13]; const char *s3 = strrchr(d[i].pfad, '/');
                    if (zugriff_ps4tr_pfad(a_kopie_n(AR, d[i].pfad, (size_t)(s3 - d[i].pfad)), k3, np3)) sl_add(AR, &alt_d, d[i].pfad);
                    (*trophae_da)++; schon_da++; WEITER.basis += d[i].groesse; continue; }
            } }
        si_datei vorher_st; bool war_da = stat_holen(a, d[i].pfad, &vorher_st) != 0;   /* NEU 2.0 (O4) */
        antwort r;
        arena *fa = arena_neu();   /* Prüfung 708 P3-1: je Datei frei */
        if (d[i].ordner) { r = bef_in(a, fa, BEF_ZURUECK_ORDNER, zs2(fa, d[i].pfad, a_fmt(fa, "%o %u %u", d[i].modus, d[i].uid, d[i].gid)));
                           if (r.code == 200 && rechte_spaeter(r.text)) spaet[i] = true; }
        else { char k2[9], np[13]; const char *sl = strrchr(d[i].pfad, '/');
               const bool alt = war_da && zugriff_ps4tr_pfad(a_kopie_n(fa, d[i].pfad, (size_t)(sl - d[i].pfad)), k2, np);   /* NEU 2.1 (Prüfung 805 Nr. 4) */
               zugriff_sicherung_weiter = weiter_fn;   /* 1.9: Fortschritt/Abbrechen mitten in der Datei */
               r = bef_in(a, fa, BEF_ZURUECK_DATEI, zs3(fa, quelle_pfad(fa, z->ordner, s, &d[i]), d[i].pfad,
                                                  a_fmt(fa, "%o %u %u %lld %s%s", d[i].modus, d[i].uid, d[i].gid, d[i].zeit, d[i].sha256, alt ? " alt" : "")));
               zugriff_sicherung_weiter = NULL;
               if (r.code == 200) { geschrieben++; if (war_da) ersetzt++; if (alt) { sl_add(AR, &alt_d, d[i].pfad); alt_n++; } WEITER.basis += d[i].groesse; } }
        if (r.code == 200) eltern_merken(a, r.text, d[i].pfad);
        if (!war_da && (r.code == 200 || KN->abbruch)) sl_add(AR, d[i].ordner ? &neu_o : &neu_d, d[i].pfad);   /* NEU 2.0 (O4) */
        if (r.code != 200) { if (!KN->abbruch) logz(a, VERB(AR, TP("   nicht zurückgeholt: ", "   not restored: "), d[i].pfad, " (", r.text, ")")); ok = false; if (!ZU_GRUND) ZU_GRUND = zu_grund_kurz(r); }
        arena_frei(fa);
    }
    if (KN->abbruch && (i2 < s->dn || !ok)) {   /* Prüfung 706 P2-3: mitten im Eintrag angehalten - nicht "zurückgeholt", keine Sony-Zeilen.
                                                 * NEU 2.0 (Test .24 25.12.2026): auch mitten in der letzten Datei (ok schon false) - sonst fehlte die Zeile im Protokoll */
        ok = false;
        logz(a, VERB(AR, TP("   angehalten, nicht vollständig zurückgeholt: ", "   stopped, not completely restored: "), z->e->text ? z->e->text : ""));   /* Prüfung 707 P3-1 */
        /* NEU 2.0 (O4, da_Chris86 25.12.2026 22:52: "ganz oder gar nicht"): was dieser Lauf von diesem Eintrag neu angelegt hat, kommt
         * wieder weg - nie etwas, das vorher schon da war. Erst die Dateien, dann die neuen Ordner von innen nach außen (RMD: nur leere). */
        neu_wieder_weg(a, &neu_d, &neu_o);
        for (int t = 0; t < s->dn; t++) if (spaet[t] && h_hat(&neu_o, d[t].pfad)) spaet[t] = false;
        /* der Eintrag bleibt als "nicht fertig" gemerkt (Merkdatei, Überblick, beim nächsten Mal angehakt) - er kommt dann ganz zurück */
    } else if (!ok && aufnahme) zurueckgenommen = neu_wieder_weg(a, &neu_d, &neu_o);   /* Prüfung 768 P3-4: eine Datei der Aufnahme ging nicht - ohne Zeile in Sonys Liste läge der Rest unsichtbar auf der PS5 */
    /* Prüfung 705 P2-2: private Ordner bekommen erst jetzt Besitzer und Rechte - von innen nach außen, auch nach einem Fehler (sonst käme die
     * App selbst nicht mehr hinein) */
    for (int i = s->dn - 1; i >= 0; i--) {
        if (!spaet[i]) continue;
        antwort r = bef_in(a, ea, BEF_ZURUECK_RECHTE, zs2(ea, d[i].pfad, a_fmt(ea, "%o %u %u", d[i].modus, d[i].uid, d[i].gid)));
        if (r.code != 200) { logz(a, VERB(AR, TP("   Rechte nicht gesetzt: ", "   permissions not set: "), d[i].pfad, " (", r.text ? r.text : "", ")")); ok = false; if (!ZU_GRUND) ZU_GRUND = T("Rechte nicht setzbar", "permissions could not be set"); }
    }
    arena_frei(ea);
    /* 3. Sonys Listen (Spielstände, Aufnahmen) - erst, wenn die Dateien da sind */
    cJSON *w = ok && s->zeilen ? cJSON_Parse(s->zeilen) : NULL;
    if (ok && s->zeilen && s->zeilen[0] && !w) {   /* Prüfung 768 P3-5: Zeilen für Sonys Liste sind da, aber beschädigt - galt still als zurückgeholt */
        logz(a, VERB(AR, TP("   Eintrag in Sonys Liste fehlt: ", "   entry in Sony's list missing: "), z->e->text ? z->e->text : "", TP(" (Angaben in der Sicherung nicht lesbar)", " (details in the backup not readable)")));
        ok = false; if (!ZU_GRUND) ZU_GRUND = T("Eintrag in Sonys Liste fehlt", "entry in Sony's list missing");
        if (aufnahme) zurueckgenommen = neu_wieder_weg(a, &neu_d, &neu_o);
    }
    int aufn_ja = 0, aufn_nein = 0; sliste aufn_ab = {0};   /* Prüfung 763 P2-2 */
    const cJSON *o; const char *kto = NULL;   /* NEU 2.0 (28.12.2026): Konto der Aufnahme mitgeben - Sonys Zeile nennt nur dessen Platz */
    if (w) cJSON_ArrayForEach(o, w) {
        const cJSON *ka = cJSON_GetObjectItemCaseSensitive(o, "art"), *ki = cJSON_GetObjectItemCaseSensitive(o, "id");
        if (!cJSON_IsString(ka) || strcmp(ka->valuestring, "konto") || !cJSON_IsString(ki)) continue;
        if (konto_kennung_ok(ki->valuestring)) kto = ki->valuestring;
        break;
    }
    if (w) cJSON_ArrayForEach(o, w) {
        const cJSON *art = cJSON_GetObjectItemCaseSensitive(o, "art");
        if (!cJSON_IsString(art)) continue;
        antwort r;
        if (!strcmp(art->valuestring, "ps4tr")) continue;   /* F-116: der Eintrag entsteht am Ende aus dem Fortschritt */
        {
            const cJSON *db = cJSON_GetObjectItemCaseSensitive(o, "db"), *sl = cJSON_GetObjectItemCaseSensitive(o, "schluessel"), *sq = cJSON_GetObjectItemCaseSensitive(o, "sql");
            if (!cJSON_IsString(db) || !cJSON_IsString(sl) || !cJSON_IsString(sq)) continue;
            char t[2] = { ZS_TRENNER, 0 };
            bool mk = kto && !strcmp(art->valuestring, "aufnahme");
            r = bef(a, BEF_DB_EINTRAGEN, VERB(AR, art->valuestring, mk ? "@" : "", mk ? kto : "", t, db->valuestring, t, sl->valuestring, t, sq->valuestring));
        }
        if (!strcmp(art->valuestring, "aufnahme")) {
            if (r.code == 200) aufn_ja++;
            else {   /* Prüfung 764 P3-2: ihr Dateiname ohne Endung - bei einem Sammeleintrag gehen nur ihre eigenen neuen Dateien wieder weg */
                aufn_nein++;
                const cJSON *sl = cJSON_GetObjectItemCaseSensitive(o, "schluessel"); const char *b = cJSON_IsString(sl) ? strrchr(sl->valuestring, '/') : NULL, *pk = b ? strchr(b, '.') : NULL;
                if (pk && pk - b > 8) sl_add(AR, &aufn_ab, a_kopie_n(AR, b, (size_t)(pk - b + 1)));   /* "/20261228_175533_00787468." */
            }
        }
        if (r.code != 200) { logz(a, VERB(AR, TP("   Eintrag in Sonys Liste fehlt: ", "   entry in Sony's list missing: "), z->e->text ? z->e->text : "", " (", r.text, ")")); ok = false; if (!ZU_GRUND) ZU_GRUND = T("Eintrag in Sonys Liste fehlt", "entry in Sony's list missing"); }
        else if (r.text && !strncmp(r.text, "200 0 TEIL ", 11))   /* NEU 1.9 (Prüfung 719 P2-4): Dateien zurück, Sonys Liste nur teilweise */
            { logz(a, VERB(AR, TP("   Hinweis: ", "   Note: "), z->e->text ? z->e->text : "", " – ", r.text + 11));
              const char *nm = z->e->block && z->e->block[0] ? z->e->block : z->e->text ? z->e->text : "";
              if (nm[0] && !h_hat(&TEIL_LISTE, nm)) sl_add(AR, &TEIL_LISTE, a_kopie(AR, nm)); }
    }
    if (w) cJSON_Delete(w);
    /* Prüfung 763 P2-2: lehnt Sonys Liste die Aufnahme ab, lägen ihre Dateien unsichtbar auf der PS5 - ganz oder gar nicht (in der Sicherung bleibt
     * sie). Nur, wenn von diesem Eintrag keine Aufnahme eingetragen wurde (Sammeleinträge älterer Sicherungen haben mehrere) */
    if (aufn_nein && !aufn_ja) zurueckgenommen = neu_wieder_weg(a, &neu_d, &neu_o);
    else if (aufn_nein && aufn_ab.n) {   /* Prüfung 764 P3-2 */
        sliste x = {0}, leer = {0};
        for (int t = 0; t < neu_d.n; t++) for (int m = 0; m < aufn_ab.n; m++) if (strstr(neu_d.e[t], aufn_ab.e[m])) { sl_add(AR, &x, neu_d.e[t]); break; }
        if (x.n) neu_wieder_weg(a, &x, &leer);
    }
    /* 4. NEU 1.9 (da_Chris86 20.12.2026): Tool-Kachel - ihre Dateien sind zurück, jetzt bei Sony eintragen. Übernimmt Sony sie nicht, kommt sie
     *    wieder, sobald das Programm startet (es trägt sie selbst ein) - das sagt die Schlussmeldung mit Namen */
    if (ok && !pkg_app && kachel_id[0] && !KN->simulation) {
        antwort r = bef(a, BEF_KACHEL_EINTRAGEN, kachel_id);
        if (r.code == 200) { if (r.text && strncmp(r.text, "200 0", 5) != 0) geschrieben++; }
        else {
            const char *nm = z->e->block && z->e->block[0] ? z->e->block : z->e->text ? z->e->text : kachel_id;
            logz(a, VERB(AR, TP("   Kachel nicht eingetragen: ", "   tile not added: "), nm, " (", r.text ? r.text : "", ")"));
            if (!h_hat(&KACHEL_SPAETER, nm)) sl_add(AR, &KACHEL_SPAETER, a_kopie(AR, nm));
        }
    }
    /* 1.9 (20.12.2026): die Dateien werden einzeln nicht mehr gleich auf die Platte gezwungen (je Datei rund 10 ms) - einmal hier, bevor die
     * Merkdatei zum nächsten Eintrag weitergeht. Ein Neustart davor: dieser Eintrag steht noch in der Merkdatei und kommt komplett neu */
    if (!KN->simulation) {
        antwort r = bef(a, BEF_SICHERUNG_SYNC, "");
        long long zn, zp, zk, za, zs;   /* 1.9 (20.12.2026): wo bleibt die Zeit? - nur Zahlen, fürs Protokoll */
        if (r.code == 200 && r.text && sscanf(r.text, "200 ok %lld %lld %lld %lld %lld", &zn, &zp, &zk, &za, &zs) == 5 && zn > 0)
            logz(a, a_fmt(AR, "   Zeiten: %lld Dateien in %.1f s (Pruefen %.1f s, Kopieren %.1f s, Ablegen %.1f s, Sync %.1f s)",
                          zn, (jetzt_ms() - zt_eintrag) / 1000.0, zp / 1000.0, zk / 1000.0, za / 1000.0, zs / 1000.0));
    }
    if (alt_d.n && ok) for (int t = 0; t < alt_d.n; t++) sl_add(AR, &ALT_DATEIEN, alt_d.e[t]);   /* entschieden wird, wenn sein Spiel in Sonys Liste steht */
    else if (alt_d.n) { const bool e = alt_fertig(a, &alt_d, true); if (e && alt_n) { ersetzt -= alt_n; if (!neu_d.n) zurueckgenommen = true; } }
    ZU_BEGONNEN = !(zurueckgenommen && !ersetzt) && (geschrieben > 0 || i2 > 0 || pkg_versucht);
    if (!ok) return 0;
    return geschrieben == 0 && schon_da > 0 ? 2 : 1;
}

/* Trophäen-Datei? konto = Konto des Pfads (leer bei den Listen ohne Konto). Sind die Trophäen geöffnet, wird keine davon angefasst (Prüfung 699 P1/P3: eingehängte
 * Abbilder, Absturz 19.12.2026 08:31 auf der .102) */
static bool trophae_pfad(const char *p, char konto[9])
{
    konto[0] = 0;
    if (beginnt(p, "/user/trophy/conf/") || beginnt(p, "/user/trophy2/nobackup/conf/") || beginnt(p, "/user/np_uds/nobackup/conf/")) return true;
    if (!beginnt(p, "/user/home/") || strlen(p) < 11 + 8 + 1 || p[19] != '/') return false;
    if (!beginnt(p + 19, "/trophy/data/") && !beginnt(p + 19, "/trophy2/")) return false;
    memcpy(konto, p + 11, 8); konto[8] = 0;
    return true;
}
/* Listen-Nummer (NPWRxxxxx_xx) eines Fortschritts von PS4 (trophy/data) oder PS5 (trophy2/nobackup/data) */
static const char *trophae_npwr(ablauf *a, const char *p)
{
    htreffer m = h_mt(AR, p, "^/user/home/[0-9a-f]{8}/(?:trophy/data|trophy2/nobackup/data)/(NPWR\\d{5}_\\d{2})(?:_BK)?(?:/|$)");
    return m.ok ? m.gr[1] : NULL;
}
/* NEU 1.9 (da_Chris86 19.12.2026 "ergänzen, nicht ersetzen", Prüfung 699): vor dem Zurückholen
 *  - Fortschritt einer Trophäen-Liste und ihre Liste (Namen/Bilder) gehören zusammen: fehlt die Liste, kommt sie mit (P3-8)
 *  - zk (darf NULL sein) = Konten, für die PS4-Spiele zurückkommen: dort bringt Cleanup am Ende Sonys Liste in Ordnung (F-116) */
static sliste OHNE_LISTE;   /* Prüfung 712 P3-7: PS5-Fortschritt, der ohne seine Liste nicht zurückkommt (je Zurückholen, nur im Arbeitsfaden) */
static sliste OHNE_FS;      /* NEU 2.0 (.43 26.12.2026): PS4-Trophäen-Listen, die ohne Fortschritt ihres Kontos nicht zurückkommen */
static void ps4_fs_ohne_liste(ablauf *a, ablauf_rueck *z, int n)
{
    /* NEU 2.0 (Konsolentest .43 26.12.2026, Paket-Regel doku/BEFUND_PS4_TROPHAEEN_2026-12-15.md T4): PS4-Fortschritt nie ohne seine Liste - ist
     * /user/trophy/conf/<NPWR> weder auf der PS5 noch in diesem Zurückholen (z. B. weil /user/trophy fehlt), bleibt er in der Sicherung */
    for (int i = 0; i < n; i++) {
        if (!z[i].wahl) continue;
        sliste p = schluessel_pfade(AR, z[i].e->schluessel);
        for (int j = 0; j < p.n && z[i].wahl; j++) {
            char k2[9], np[13]; si_datei d;
            if (!zugriff_ps4tr_pfad(p.e[j], k2, np)) continue;
            bool liste = stat_holen(a, VERB(AR, "/user/trophy/conf/", np), &d) != 0;   /* da oder unklar */
            for (int m = 0; m < n && !liste; m++) if (z[m].wahl && strstr(z[m].e->schluessel, VERB(AR, "/user/trophy/conf/", np))) liste = true;
            if (liste) continue;
            z[i].wahl = false;
            { const char *wer = z[i].e->block && z[i].e->block[0] ? z[i].e->block : z[i].e->text ? z[i].e->text : z[i].e->schluessel; bool da = false;
              for (int m = 0; m < OHNE_LISTE.n && !da; m++) da = !strcmp(OHNE_LISTE.e[m], wer);
              if (!da) sl_add(AR, &OHNE_LISTE, wer); }
            logz(a, VERB(AR, TP("   nicht zurückgeholt (die PS4-Trophäen-Liste dazu ist nicht auf der PS5 und kommt nicht mit - ohne sie zeigt die PS5 keine Trophäen mehr): ",
                                "   not restored (its PS4 trophy list is not on the PS5 and does not come along - without it the PS5 shows no trophies): "), z[i].e->text ? z[i].e->text : z[i].e->schluessel));
        }
    }
}
static void zurueck_vorbereiten(ablauf *a, ablauf_rueck *z, int n, sliste *zk)
{
    for (int i = 0; i < n; i++) {
        if (!z[i].wahl) continue;
        sliste p = schluessel_pfade(AR, z[i].e->schluessel);
        for (int j = 0; j < p.n; j++) {
            const char *np = trophae_npwr(a, p.e[j]);
            if (!np) continue;
            for (int m = 0; m < n; m++) {
                if (z[m].wahl || z[m].zustand != SI_FEHLT || z[m].kein_konto || !strstr(z[m].e->schluessel, VERB(AR, "/conf/", np))) continue;   /* NEU 2.0 (.43): nie, was nicht zurückkommen kann */
                z[m].wahl = true;
                logz(a, VERB(AR, TP("   kommt mit (gehört zum Fortschritt): ", "   comes along (belongs to the progress): "), z[m].e->text ? z[m].e->text : z[m].e->schluessel));
            }
        }
    }
    /* NEU 1.9 (.102 20.12.2026): PS5-Fortschritt ohne seine Liste (/user/trophy2/nobackup/conf/<NPWR>) -> die PS5 zeigt gar keine Trophäen
     * mehr ("Laden nicht möglich"). Ist die Liste weder auf der PS5 noch in diesem Zurückholen, bleibt dieser Fortschritt in der Sicherung. */
    if (!zk) { OHNE_LISTE = (sliste){0}; TEIL_LISTE = (sliste){0}; ELTERN_NEU = (sliste){0}; }   /* Prüfung 712 P3-7: auch in der Schlussmeldung "Nicht zurückgeholt" nennen; Prüfung 713 P3-2: nur die Vorschau
                                          * beginnt neu - beim Lauf selbst ist der Haken schon weg, der Eintrag stünde sonst nirgends */
    for (int i = 0; i < n; i++) {
        if (!z[i].wahl) continue;
        sliste p = schluessel_pfade(AR, z[i].e->schluessel);
        for (int j = 0; j < p.n && z[i].wahl; j++) {
            if (!strstr(p.e[j], "/trophy2/nobackup/data/")) continue;
            const char *np = trophae_npwr(a, p.e[j]);
            if (!np) continue;
            si_datei d; bool liste = stat_holen(a, VERB(AR, "/user/trophy2/nobackup/conf/", np), &d) != 0;   /* da oder unklar */
            for (int m = 0; m < n && !liste; m++) if (z[m].wahl && strstr(z[m].e->schluessel, VERB(AR, "/trophy2/nobackup/conf/", np))) liste = true;
            if (liste) continue;
            z[i].wahl = false;
            { const char *wer = z[i].e->block && z[i].e->block[0] ? z[i].e->block : z[i].e->text ? z[i].e->text : z[i].e->schluessel; bool da = false;
              for (int m = 0; m < OHNE_LISTE.n && !da; m++) da = !strcmp(OHNE_LISTE.e[m], wer);
              if (!da) sl_add(AR, &OHNE_LISTE, wer); }
            logz(a, VERB(AR, TP("   nicht zurückgeholt (die Trophäen-Liste dazu fehlt auf der PS5 und in der Sicherung - ohne sie zeigt die PS5 gar keine Trophäen mehr): ",
                                "   not restored (its trophy list is missing on the PS5 and in the backup - without it the PS5 shows no trophies at all): "), z[i].e->text ? z[i].e->text : z[i].e->schluessel));
        }
    }
    ps4_fs_ohne_liste(a, z, n);   /* NEU 2.0 (Konsolentest .43 26.12.2026): PS4-Fortschritt nie ohne seine Liste */
    for (int i = 0; i < n; i++) if (z[i].kein_konto) z[i].wahl = false;   /* Prüfung 750 Befund 1 */
    /* NEU 2.0 (Konsolentest .43 26.12.2026, Paket-Regel aus dem Befund): eine PS4-Trophäen-Liste kommt nur zurück, wenn Fortschritt dafür (eines
     * Kontos) mitkommt oder schon da ist - sonst bleibt sie in der Sicherung */
    if (!zk) OHNE_FS = (sliste){0};
    sliste kons = {0}; bool kons_da = false;   /* NEU 2.0 (Zusatz zu Prüfung 752, A): Konten der Konsole, einmal gelesen */
    for (int i = 0; i < n; i++) {
        if (!z[i].wahl) continue;
        sliste p = schluessel_pfade(AR, z[i].e->schluessel);
        const char *np = NULL;
        for (int j = 0; j < p.n && !np; j++) if (!strncmp(p.e[j], "/user/trophy/conf/", 18) && p.e[j][18]) np = p.e[j] + 18;
        if (!np) continue;
        bool ok = false;
        for (int m = 0; m < n && !ok; m++) {
            sliste q = schluessel_pfade(AR, z[m].e->schluessel);
            for (int t = 0; t < q.n && !ok; t++) {
                char k2[9], np2[13]; si_datei d;
                if (!zugriff_ps4tr_pfad(q.e[t], k2, np2) || strcmp(np2, np)) continue;
                if (!z[m].wahl && stat_holen(a, VERB(AR, q.e[t], "/trophy.img"), &d) == 0) continue;   /* Fortschritt weder dabei noch da */
                ok = true;
            }
        }
        /* NEU 2.0 (Zusatz zu Prüfung 752, A): Fortschritt eines vorhandenen Kontos, der schon auf der PS5 liegt, aber kein Eintrag der Sicherung ist
         * (Zustand T4 aus doku/BEFUND_PS4_TROPHAEEN_2026-12-15.md: Liste weg, Fortschritt da - 1.9 reparierte das durch Zurückholen der Liste).
         * Konten wie liste_nur_fehlendes_konto aus /user/home; da oder unklar zählt als da (nur 550 = nicht da). /user/home nicht lesbar: bleibt
         * bei der Regel oben (keine Liste ohne belegten Fortschritt) */
        if (!ok && !kons_da) { dliste *dl = s_liste(KN->S, "/user/home", false); kons_da = true;
                               for (int c = 0; dl && c < dl->n; c++) sl_add(AR, &kons, dl->e[c].name); }
        for (int c = 0; !ok && c < kons.n; c++) {
            char k2[9], np2[13]; si_datei d; const char *fp = VERB(AR, "/user/home/", kons.e[c], "/trophy/data/", np);
            if (!zugriff_ps4tr_pfad(fp, k2, np2) || stat_holen(a, VERB(AR, fp, "/trophy.img"), &d) == 0) continue;
            ok = true;
            logz(a, VERB(AR, TP("   PS4-Trophäen-Liste kommt zurück – der Fortschritt dazu liegt schon auf der PS5: ", "   PS4 trophy list is restored – its progress is already on the PS5: "), fp));
        }
        /* NEU 2.0 (da_Chris86 28.12.2026 18:35, .43, DRIVECLUB "Trophäen-Liste 2"): liegt die Liste schon genau so auf der PS5, wird nichts geschrieben -
         * sie zählt als "war schon da" und nicht als "nicht zurückgeholt" */
        if (!ok && z[i].zustand == SI_GLEICH) {
            const si_stand *st = rueck_stand(&z[i]); si_datei d; bool alle = st && st->dn > 0;
            for (int t = 0; alle && t < st->dn; t++) if (!st->d[t].ordner && stat_holen(a, st->d[t].pfad, &d) == 0) alle = false;
            ok = alle;
        }
        /* NEU 2.0 (.43 28.12.2026 19:55, DRIVECLUB "Trophäen-Liste 2"): gehört die Liste zu einem installierten Spiel (es nennt sie in seiner npbind.dat), darf
         * sie auch ohne Fortschritt da sein - so legt die PS5 sie selbst an, und mit der ersten Liste ohne Fortschritt lud die Übersicht (19:47). Löschen ließ sie
         * sich einzeln, darum muss sie auch einzeln zurückkommen. Ohne das Spiel bleibt es bei der Regel oben */
        if (!ok && kern_npwr_installiert(KN, np)) {
            ok = true;
            logz(a, VERB(AR, TP("   PS4-Trophäen-Liste kommt ohne Fortschritt zurück – das Spiel ist installiert: ", "   PS4 trophy list is restored without progress – the game is installed: "), np));
        }
        if (ok) continue;
        z[i].wahl = false;
        const char *wer = z[i].e->text && z[i].e->text[0] ? z[i].e->text : z[i].e->schluessel;
        if (!h_hat(&OHNE_FS, wer)) sl_add(AR, &OHNE_FS, wer);
        logz(a, VERB(AR, TP("   nicht zurückgeholt (PS4-Trophäen-Liste nur zusammen mit dem Fortschritt): ",
                            "   not restored (PS4 trophy list only together with the progress): "), wer));
    }
    for (int i = 0; zk && i < n; i++) {
        sliste p = z[i].wahl ? schluessel_pfade(AR, z[i].e->schluessel) : (sliste){0};
        for (int j = 0; j < p.n; j++) { char k[9], np[13]; if (zugriff_ps4tr_pfad(p.e[j], k, np) && !h_hat(zk, k)) sl_add(AR, zk, a_kopie(AR, k)); }
    }
}

/* Prüfung 710 P2-1: die Merkdatei nennt nur den Eintrag, der gerade zurückgeholt wird - nur der kann halb geschrieben sein */
/* Prüfung 711 P3-1: dazu alle noch nicht erledigten Einträge aus einem früher unterbrochenen Zurückholen ("erneut") - sonst gingen sie bei einer
 * zweiten Unterbrechung verloren. P3-2: scheitert das Schreiben, bleibt MERK_ORDNER gesetzt - merk_ende räumt eine halbe Datei weg. */
static void merk_eintrag(ablauf *a, const ablauf_rueck *z, int n, int i, const bool *fertig, const sliste *halbe)
{
    if (!z[i].ordner) return;
    MERK_HALB = 0;
    snprintf(MERK_ORDNER, sizeof MERK_ORDNER, "%s", z[i].ordner);
    /* Prüfung 717 P2-1: früher Unterbrochenes bleibt vorgemerkt, auch wenn der Nutzer es diesmal abhakt (sonst ginge der Schutz verloren);
     * P3-1: der eigene Schlüssel nur, solange er nicht fertig ist */
    const char *t = "";   /* Prüfung 718 P3-3: in Listenreihenfolge wie merk_nach */
    for (int j = 0; j < n; j++)
        if (z[j].e && !fertig[j] && z[j].ordner && !strcmp(z[j].ordner, z[i].ordner) && (j == i || z[j].erneut || h_hat(halbe, z[j].e->schluessel))) {
            t = VERB(AR, t, z[j].e->schluessel, "\n");
            if (j == i || h_hat(halbe, z[j].e->schluessel)) MERK_HALB++;   /* 22.12.2026: der gerade laufende Eintrag zählt als dieser Lauf */
        }
    MERK_REST = t;
    if (!t[0]) { merk_weg(a, MERK_ORDNER, MERK_ZURUECK); MERK_DATEI = NULL; return; }   /* Prüfung 717 P3-1: nie eine leere Merkdatei */
    if (!merk_schreiben(a, MERK_ORDNER, MERK_ZURUECK, t)) { logz(a, TP("   Merkdatei nicht geschrieben", "   marker not written")); MERK_DATEI = NULL; }
    else MERK_DATEI = t;
}
/* Prüfung 716 P2-1: nach jedem Eintrag - was bliebe vorgemerkt, wenn der Lauf jetzt endet (früher unterbrochene und halb zurückgeholte) */
static void merk_nach(ablauf *a, const ablauf_rueck *z, int n, const bool *fertig, const sliste *halbe)
{
    const char *t = "";
    MERK_HALB = 0;
    for (int j = 0; j < n; j++)
        if (z[j].e && !fertig[j] && z[j].ordner && MERK_ORDNER[0] && !strcmp(z[j].ordner, MERK_ORDNER) && (z[j].erneut || h_hat(halbe, z[j].e->schluessel))) {
            t = VERB(AR, t, z[j].e->schluessel, "\n");
            if (h_hat(halbe, z[j].e->schluessel)) MERK_HALB++;
        }
    MERK_REST = t;
}
static void wiederherstellen_lauf(ablauf *a, ablauf_rueck *z, int n);
/* NEU 1.9 (da_Chris86 23.12.2026: "PS5 Cleanup soll solche Fehler im Vorhinein im Protokoll speichern, um ihn zu beheben" - ein Fehler aus
 * einer Rückmeldung muss sich ohne Rückfrage nachstellen lassen): vor dem Zurückholen jede gewählte Zeile mit Schlüssel, Bereich, Zustand,
 * gewähltem Stand (Zeit), Zahl der Dateien und Ablage in der Sicherung. Nur das Protokoll, nie übersetzt. */
static void rueck_wahl_protokoll(ablauf *a, const ablauf_rueck *z, int n)
{
    static const char *const ZD[5] = { "-", "fehlt", "gleich", "neuer", "anders" }, *const ZE[5] = { "-", "missing", "same", "newer", "differs" };
    const char *ordner = NULL; int k = 0;
    for (int i = 0; i < n; i++) {
        if (!z[i].wahl || !z[i].e) continue;
        if (!ordner && z[i].ordner) { ordner = z[i].ordner; logz(a, VERB(AR, TP("Zurückholen aus ", "Restoring from "), ordner)); }
        if (++k > 1000) { logz(a, TP("   … (weitere gewählte nicht aufgeführt)", "   … (more chosen entries not listed)")); break; }
        const si_eintrag *e = z[i].e; int s = z[i].stand > 0 && z[i].stand < e->sn ? z[i].stand : 0; const si_stand *st = e->sn > 0 ? &e->s[s] : NULL;
        int zg = ablauf_rueck_zustand(&z[i]), zu = zg >= 0 && zg <= 4 ? zg : 0;   /* NEU 2.0 (Prüfung 752): Zustand zum gewählten Stand */
        logz(a, a_fmt(AR, TP("   gewählt: [Bereich %d] %s · %s%s · Stand %s%lld · %d Dateien · %s", "   chosen: [area %d] %s · %s%s · state %s%lld · %d files · %s"),
                      e->kat, e->schluessel, zg == -1 ? TP("nicht lesbar", "not readable") : TP(ZD[zu], ZE[zu]), z[i].erneut ? TP(" (vorgemerkt)", " (pending)") : "",
                      s ? TP("davor ", "previous ") : "", st ? st->zeit : 0LL, st ? st->dn : 0, st && st->ablage ? st->ablage : "-"));
    }
}
void ablauf_wiederherstellen(ablauf *a, ablauf_rueck *z, int n)
{
    MERK_ORDNER[0] = 0; MERK_NAME = MERK_ZURUECK;
    a->si_ok = a->si_fehl = a->si_da = a->si_halt = 0; a->si_bremse = false; a->si_bytes = 0;   /* NEU 2.0: nie aus einem früheren Lauf */
    KACHEL_SPAETER = (sliste){0}; TEIL_LISTE = (sliste){0}; AUFR_BLIEB = 0;   /* Prüfung 721 P2: TEIL_LISTE füllt erst eintrag_zurueck in diesem Lauf */
    ablauf_lesefehler_ausgeben(a);   /* NEU 2.1 */
    /* NEU 2.1 (F-126, Prüfung 814 P2-2): geprüft wurde beim Öffnen der Seite, ausgewählt wird oft erst Minuten später */
    if (a->sichtbar && !a->sichtbar(a->sichtbar_ctx, 0)) { stand(a, T("Abgebrochen – nichts verändert.", "Cancelled – nothing changed."), 0); return; }
    wiederherstellen_lauf(a, z, n);
    ablauf_lesefehler_ausgeben(a);
    merk_ende(a);   /* zu Ende gekommen (auch abgebrochen) */
    sf_ende();
}
/* NEU 2.0 (da_Chris86 28.12.2026 18:23): wie beim Löschen - ein offenes Spiel, dessen Spielstand, Trophäen oder App zurückkommt, wird vorher
 * geschlossen. Gefragt wird, weil dort nicht Gespeichertes verloren geht. Bleibt es offen, wird gar nichts zurückgeholt. true = weiter
 * Prüfung 768 P2-1, 769 P2-1/P3-1: beim Löschen fängt Sonys "in Benutzung" ein offenes Spiel ab, beim Zurückholen gibt es das nicht. Darum gilt "nicht
 * feststellbar" nie als "zu", und auch der Spielbereich, in dem der Spielstand hängt, muss gelöst sein - egal, ob PS5 Cleanup oder der Nutzer das Spiel
 * geschlossen hat. Bleibt er hängen (z. B. Rest eines Absturzes), entscheidet der Nutzer: so kommt er immer an seine Sicherung */
static int noch_eingehaengt(ablauf *a, const sliste *ids, sliste *wer)   /* 1 = die Spielbereiche von *wer sind noch eingehängt, 0 = keiner, -1 = nicht feststellbar */
{
    int erg = 0; *wer = (sliste){0};
    for (int i = 0; i < ids->n; i++) {
        volatile int c = 502;
        VERSUCHE { c = s_befehl(KN->S, BEF_LAEUFT_FRAGE, ids->e[i]).code; } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); c = 502; } ENDE_VERSUCHE;
        if (c == 200) sl_add(AR, wer, ids->e[i]);
        else if (c == 502 && zugriff_titel_laeuft) erg = -1;   /* am PC gibt es die Frage nicht (wie kern_loeschen.c) */
    }
    return wer->n ? 1 : erg;
}
static bool offene_schliessen(ablauf *a, ablauf_rueck *z, int n)
{
    sliste ids = {0}, tr = {0}; bool tr_unklar = false;
    for (int i = 0; i < n; i++) if (z[i].wahl && z[i].e->kat == 3) {   /* Prüfung 768 P3-2: auch ohne Nachschauen */
        if (!tr.n) tr_unklar = !kern_npwr_ohne_suche(KN);
        sl_add(AR, &tr, z[i].e->text && z[i].e->text[0] ? z[i].e->text : z[i].e->schluessel);
    }
    if (tr_unklar) logz(a, TP("Trophäen: zu welchem Spiel sie gehören, war nicht ganz lesbar.", "Trophies: which game they belong to could not be read completely."));
    for (int i = 0; i < n; i++) {
        if (!z[i].wahl) continue;
        sliste p = schluessel_pfade(AR, z[i].e->schluessel);
        for (int j = 0; j < p.n; j++) kern_titel_aus_pfad(KN, AR, z[i].e->kat, p.e[j], &ids);
    }
    if (!ids.n && !tr_unklar) return true;
    sliste o = kern_titel_offen(KN, AR, &ids);
    if (KN->simulation) {   /* Prüfung 768 P3-3 */
        if (o.n) logz(a, VERB(AR, TP("Noch offen, würde vor dem Zurückholen geschlossen (Testmodus: es wird nichts geschlossen): ", "Still open, would be closed before restoring (test mode: nothing is closed): "), kern_titel_namen(KN, AR, &o)));
        return true;
    }
    if (o.n) {
        const char *nm = kern_titel_namen(KN, AR, &o);
        if (!frage_wahl(a, a_fmt(AR, T("Noch offen: %s\nWird vor dem Zurückholen geschlossen. Was dort nicht gespeichert ist, geht verloren.",
                                       "Still open: %s\nWill be closed before restoring. Anything not saved there will be lost."), nm),
                        T("Spiel ist noch offen", "Game is still open"), T("Abbrechen", "Cancel"), T("Schließen und zurückholen", "Close and restore")))
        { stand(a, T("Abgebrochen – nichts verändert.", "Cancelled – nothing changed."), 0); return false; }
        if (KN->titel_zu) KN->titel_zu(sl_join(AR, &o, ","));
        o = kern_titel_offen(KN, AR, &ids);
        if (o.n) {
            nm = kern_titel_namen(KN, AR, &o);
            logz(a, VERB(AR, TP("Zurückholen nicht begonnen – noch offen: ", "Restore not started – still open: "), nm));
            melden(a, T("Spiel ist noch offen", "Game is still open"), false,
                   a_fmt(AR, T("%s ließ sich nicht schließen. Bitte selbst schließen und dann noch einmal zurückholen.\nEs wurde nichts verändert.",
                               "%s could not be closed. Please close it yourself and then restore again.\nNothing was changed."), nm));
            return false;
        }
    }
    const bool unklar = KN->TITEL_UNKLAR || tr_unklar;   /* Prüfung 770 P3-1 */
    /* kurz nach dem Schließen hängt der Spielbereich noch: bis zu 20 s warten, sichtbar und abbrechbar (Prüfung 769 P3-3). Ist nicht klar, ob das Spiel zu ist,
     * hilft Warten nicht - dann gleich fragen (Prüfung 770 P3-3) */
    sliste wer = {0}; int hg = noch_eingehaengt(a, &ids, &wer);
    if (hg == 1 && !KN->TITEL_UNKLAR) {
        a->spiel_wartet = true; a->abbrechbar = true;
        for (int s = 1; hg == 1 && s <= 20 && !KN->abbruch; s++) {
            stand(a, a_fmt(AR, T("Warte, bis %s ganz geschlossen ist … %d s", "Waiting until %s is fully closed ... %d s"), kern_titel_namen(KN, AR, &wer), s), ABLAUF_UNBESTIMMT);
            if (KN->warte) KN->warte(KN->warte_ctx, 1000);
            hg = noch_eingehaengt(a, &ids, &wer);
        }
        a->abbrechbar = false; a->spiel_wartet = false;
        if (KN->abbruch) { stand(a, T("Abgebrochen – nichts verändert.", "Cancelled – nothing changed."), 0); return false; }
    }
    if (hg == 0 && !unklar) return true;
    const bool haengt = hg == 1 && !KN->TITEL_UNKLAR;
    const char *wovon = ids.n && !haengt ? kern_titel_namen(KN, AR, &ids) : "";   /* Prüfung 771 P3-4: sind die Trophäen unklar, stehen auch sie in der Frage */
    if (tr_unklar) wovon = VERB(AR, wovon, wovon[0] ? ", " : "", tr.e[0], tr.n > 1 ? ", " : "", tr.n > 1 ? tr.e[1] : "", tr.n > 2 ? " …" : "");
    if (hg == 1) logz(a, VERB(AR, TP("Spielbereich noch eingehängt: ", "Game area still mounted: "), kern_titel_namen(KN, AR, &wer), " (", sl_join(AR, &wer, ", "), ")"));
    /* hängt der Bereich und sind dazu Trophäen unklar, kommt nach der ersten Frage die zweite (Prüfung 772 P3-4) */
    if ((!haengt || frage_wahl(a, a_fmt(AR, T("%s ist noch nicht ganz geschlossen.\nAm sichersten: abbrechen, die PS5 neu starten und danach zurückholen. Ist das Spiel beim Zurückholen offen, kann der Spielstand kaputtgehen.",
                                             "%s is not fully closed yet.\nSafest: cancel, restart the PS5 and restore afterwards. If the game is open while restoring, the saved data may get damaged."), kern_titel_namen(KN, AR, &wer)),
                             T("Trotzdem zurückholen?", "Restore anyway?"), T("Abbrechen", "Cancel"), T("Zurückholen", "Restore")))
        && ((haengt && !tr_unklar) || frage_wahl(a, a_fmt(AR, T("PS5 Cleanup kann gerade nicht prüfen, ob noch etwas davon offen ist: %s\nSchließe es zuerst selbst. Ist es beim Zurückholen offen, kann der Spielstand kaputtgehen.",
                                             "PS5 Cleanup cannot check right now whether any of this is still open: %s\nPlease close it yourself first. If it is open while restoring, the saved data may get damaged."), wovon),
                             T("Ist das Spiel geschlossen?", "Is the game closed?"), T("Abbrechen", "Cancel"), T("Ja, zurückholen", "Yes, restore"))))
        return true;
    stand(a, T("Abgebrochen – nichts verändert.", "Cancelled – nothing changed."), 0);
    return false;
}
static void wiederherstellen_lauf(ablauf *a, ablauf_rueck *z, int n)
{
    a->sicher_still = false; a->neustart_wunsch = false;   /* Prüfung 712 P3-4 */
    ablauf_hintergrund_anhalten(a);
    KN->abbruch = false; BREMSE_GRUND[0] = 0;   /* NEU 1.9: wie beim Sichern */
    /* NEU 1.9 (da_Chris86 19.12.2026: "ergänzen, nicht ersetzen"): Sonys Liste der PS4-Spiele kommt nie aus der Sicherung. Am Ende stehen darin die Spiele, die
     * schon da waren, und die zurückgeholten - ihre Einträge schreibt Cleanup aus den Trophäen selbst (F-116) */
    {   int kw = 0; for (int i = 0; i < n; i++) if (z[i].wahl && z[i].kein_konto) { z[i].wahl = false; kw++; }   /* NEU 2.0 (4d): Konto gibt es nicht mehr */
        if (kw) logz(a, a_fmt(AR, TP("   %d angehakte Einträge eines Kontos, das es auf der Konsole nicht mehr gibt – nicht zurückgeholt", "   %d ticked entries of an account that no longer exists on the console – not restored"), kw)); }
    /* NEU 2.0 (28.12.2026): PS4-Trophäen auf einer dafür noch nie geprüften Firmware (PS5C_FW_PS4TR) - wie beim Sichern auslassen */
    sliste p4_fw = {0};
    if (KN->PS4TR_GESPERRT) for (int i = 0; i < n; i++) {
        if (!z[i].wahl) continue;
        sliste p = schluessel_pfade(AR, z[i].e->schluessel); bool p4 = false;
        for (int j = 0; j < p.n && !p4; j++) p4 = zugriff_ps4tr_pfad(p.e[j], NULL, NULL);
        if (!p4) continue;
        z[i].wahl = false;
        const char *wer = z[i].e->text && z[i].e->text[0] ? z[i].e->text : z[i].e->schluessel;
        logz(a, VERB(AR, TP("   nicht zurückgeholt: ", "   not restored: "), wer, TP(" – PS4-Trophäen sind auf dieser Firmware noch nicht geprüft", " – PS4 trophies are not tested on this firmware yet")));
        if (!h_hat(&p4_fw, wer)) sl_add(AR, &p4_fw, wer);
    }
    if (!offene_schliessen(a, z, n)) return;   /* NEU 2.0 (28.12.2026): vor dem Vorbereiten (Prüfung 765 P3-1) - ein offenes PS4-Spiel hält die Trophäen offen */
    sliste zk = {0};
    zurueck_vorbereiten(a, z, n, &zk);
    rueck_wahl_protokoll(a, z, n);   /* Prüfung 732 (A): nach dem Vorbereiten - samt dem, was PS5 Cleanup selbst dazunimmt */
    int gew = 0;
    for (int i = 0; i < n; i++) if (z[i].wahl) gew++;
    /* Prüfung 699 P1: sind die Trophäen eines betroffenen Kontos gerade geöffnet, wird gar nichts zurückgeholt */
    sliste tk = {0};
    for (int i = 0; i < n; i++) {
        if (!z[i].wahl) continue;
        sliste p = schluessel_pfade(AR, z[i].e->schluessel);
        for (int j = 0; j < p.n; j++) { char k[9]; if (trophae_pfad(p.e[j], k) && k[0] && !h_hat(&tk, k)) sl_add(AR, &tk, a_kopie(AR, k)); }
    }
    for (int q = 0; q < tk.n; q++) {
        antwort r = bef(a, BEF_PS4TR_FREI_FRAGE, tk.e[q]);
        if (r.code == 200) continue;
        logz(a, VERB(AR, TP("Zurückholen nicht begonnen – Trophäen: ", "Restore not started – trophies: "), r.text ? r.text : ""));
        bool offen = (r.art & ANTW_SPIEL_OFFEN) != 0;   /* Prüfung 765 P3-4: der deutsche Text für "ließ sich nicht prüfen" enthält auch "geöffnet" */
        melden(a, offen ? T("Trophäen sind gerade geöffnet", "Trophies are open right now") : T("Trophäen lassen sich gerade nicht prüfen", "Trophies cannot be checked right now"), false,
               offen ? T("Bitte das Trophäen-Menü bzw. das PS4-Spiel schließen und dann noch einmal zurückholen.\nEs wurde nichts verändert.",
                         "Please close the trophy menu or the PS4 game and then restore again.\nNothing was changed.")
                     : T("Ob die Trophäen gerade geöffnet sind, ließ sich nicht prüfen. Bitte die PS5 einmal neu starten und dann noch einmal zurückholen.\nEs wurde nichts verändert.",
                         "Whether the trophies are open could not be checked. Please restart the PS5 once and then restore again.\nNothing was changed."));
        return;
    }
    if (gew == 0) {   /* NEU 2.0 (.43): blieb wegen der Paket-Regel nichts übrig, sagt die Meldung, was und warum */
        nicht_liste nl = {0};
        for (int i = 0; i < OHNE_LISTE.n; i++) nicht_dazu(a, &nl, OHNE_LISTE.e[i], T("Trophäen-Liste fehlt", "trophy list missing"));
        for (int i = 0; i < p4_fw.n; i++) nicht_dazu(a, &nl, p4_fw.e[i], T("PS4-Trophäen erst nach einem Update von PS5 Cleanup (Firmware noch nicht geprüft)", "PS4 trophies only after a PS5 Cleanup update (firmware not tested yet)"));
        for (int i = 0; i < OHNE_FS.n; i++) nicht_dazu(a, &nl, OHNE_FS.e[i], T("nur zusammen mit dem Trophäen-Fortschritt", "only together with the trophy progress"));
        melden(a, T("Nichts gewählt", "Nothing selected"), true, VERB(AR, T("Es wurde nichts zurückgeholt.", "Nothing was restored."), nicht_text(a, &nl, T("Nicht zurückgeholt: ", "Not restored: "))));
        return;
    }
    int ok_n = 0, fehler_n = 0, da_n = 0, ueb = 0, nr = 0, tro_da = 0, halt_n = 0;
    nicht_liste nicht = {0};
    for (int i = 0; i < OHNE_LISTE.n; i++) nicht_dazu(a, &nicht, OHNE_LISTE.e[i], T("Trophäen-Liste fehlt", "trophy list missing"));   /* Prüfung 712 P3-7 */
    for (int i = 0; i < p4_fw.n; i++) nicht_dazu(a, &nicht, p4_fw.e[i], T("PS4-Trophäen erst nach einem Update von PS5 Cleanup (Firmware noch nicht geprüft)", "PS4 trophies only after a PS5 Cleanup update (firmware not tested yet)"));
    for (int i = 0; i < OHNE_FS.n; i++) nicht_dazu(a, &nicht, OHNE_FS.e[i], T("nur zusammen mit dem Trophäen-Fortschritt", "only together with the trophy progress"));   /* NEU 2.0 (.43) */
    long long r_ges = 0, r_fertig = 0;   /* NEU 1.9 (UI 19.12.2026): Größe der gewählten Einträge (letzter Stand) für den Fortschritt */
    for (int i = 0; i < n; i++) if (z[i].wahl && z[i].e->sn > 0) { const si_stand *s = rueck_stand(&z[i]); for (int t = 0; t < s->dn; t++) if (!s->d[t].ordner) r_ges += s->d[t].groesse; }
    /* 1.9: Fortschritt für die Seite und Merkdatei (Schlüssel der angehakten Einträge) - ein Neustart mittendrin wird beim nächsten Mal erkannt */
    int *sfi = a_hole(AR, sizeof(int) * (size_t)(n ? n : 1));
    bool *fertig = a_hole(AR, sizeof(bool) * (size_t)(n ? n : 1)); memset(fertig, 0, sizeof(bool) * (size_t)(n ? n : 1));   /* Prüfung 711 P3-1 */
    sliste halbe = {0};   /* Prüfung 716 P2-1: angefangen, aber nicht fertig zurückgeholt */
    {   sliste ow = {0};   /* Prüfung 711 P3-3: Zwischenablagen eines abgestürzten Laufs weg, unabhängig von der Merkdatei */
        for (int i = 0; i < n; i++) if (z[i].wahl && z[i].ordner && !h_hat(&ow, z[i].ordner)) {
            sl_add(AR, &ow, z[i].ordner);
            bef(a, BEF_SICHERUNG_WEG, VERB(AR, z[i].ordner, "/staende/laeuft_pkg")); bef(a, BEF_SICHERUNG_WEG, VERB(AR, z[i].ordner, "/staende/laeuft_zaehler"));
        } }
    {   ablauf_si_zeile *sz = calloc((size_t)gew, sizeof *sz); int k = 0;
        for (int i = 0; i < n; i++) {
            sfi[i] = -1;
            if (!z[i].wahl) continue;
            if (!sz) continue;
            sfi[i] = k;
            snprintf(sz[k].name, sizeof sz[k].name, "%s", z[i].e->text ? ablauf_text_konto(AR, z[i].e) : "");   /* NEU 2.0 (B8; Zusatz 752 D: auch Aufnahmen) */
            kennung_aus(z[i].e->schluessel, sz[k].kennung);
            sz[k].schl = z[i].e->schluessel;   /* NEU 2.0 (.43 26.12.2026): die Oberfläche sucht damit den Eintrag von heute (Bild wie in der Übersicht) */
            const si_stand *s = rueck_stand(&z[i]); for (int t = 0; t < s->dn; t++) if (!s->d[t].ordner) { sz[k].bytes += s->d[t].groesse; sz[k].dateien++; }
            k++;
        }
        sf_beginn(2, -1, 0); sf_zeilen(sz, k);
        SF_SETZ(SF.phase = 1; SF.n = gew; SF.ges = r_ges);
    }
    a->abbrechbar = true;
    /* Prüfung 700 P2-1: PS4-Fortschritt, der in diesem Lauf NEU entsteht (vorher fehlte) - kommt sein Spiel nicht in Sonys Liste, geht genau dieser Ordner
     * wieder weg (nie etwas, das vorher da war). Sonst bliebe "Fortschritt da, nicht in der Liste" (BEFUND_PS4_TROPHAEEN_2026-12-15.md, Zustand D: Übersicht "Fehler"). */
    bool *neu_fs = a_hole(AR, sizeof(bool) * (size_t)(n ? n : 1)), *wartet = a_hole(AR, sizeof(bool) * (size_t)(n ? n : 1)); ALT_DATEIEN = (sliste){0};
    int *erg = a_hole(AR, sizeof(int) * (size_t)(n ? n : 1));   /* Ergebnis je Eintrag: 1 = zurückgeholt, 2 = war schon da; wartet: fertig erst, wenn sein Spiel in Sonys Liste steht */
    for (int i = 0; i < n; i++) {
        neu_fs[i] = wartet[i] = false; erg[i] = 0;
        if (!z[i].wahl) continue;
        sliste p = schluessel_pfade(AR, z[i].e->schluessel);
        for (int j = 0; j < p.n; j++) {
            char k2[9], np[13]; si_datei d;
            if (zugriff_ps4tr_pfad(p.e[j], k2, np) && stat_holen(a, VERB(AR, p.e[j], "/trophy.img"), &d) == 0) neu_fs[i] = true;   /* P3-6: nur sicher fehlend */
        }
    }
    /* 1. die Dateien - Prüfung 712 P2-2: in zwei Durchgängen, die Trophäen-Listen zuerst; Fortschritt nur, wenn seine Liste danach wirklich auf der
     *    PS5 ist (sonst zeigt die PS5 gar keine Trophäen mehr, Befund .102 20.12.2026; PS4: F-116, Befund 15.12.2026 T4) */
    for (int durch = 0; durch < 2; durch++)
    for (int i = 0; i < n && !KN->abbruch; i++) {
        if (!z[i].wahl) continue;
        if ((durch == 0) != (strstr(z[i].e->schluessel, "/conf/NPWR") != NULL)) continue;
        if (durch == 1) {
            const char *ohne = NULL; sliste pp = schluessel_pfade(AR, z[i].e->schluessel);
            for (int j = 0; j < pp.n && !ohne; j++) {
                const bool ps4 = zugriff_ps4tr_pfad(pp.e[j], NULL, NULL);
                if (!ps4 && !strstr(pp.e[j], "/trophy2/nobackup/data/")) continue;
                const char *np = trophae_npwr(a, pp.e[j]); si_datei dl;
                if (np && !KN->simulation && stat_holen(a, VERB(AR, ps4 ? "/user/trophy/conf/" : "/user/trophy2/nobackup/conf/", np), &dl) == 0) ohne = np;
            }
            if (ohne) {
                fehler_n++; nr++;
                logz(a, VERB(AR, TP("   nicht zurückgeholt (die Trophäen-Liste dazu ist nicht auf der PS5 - ohne sie zeigt die PS5 gar keine Trophäen mehr): ",
                                    "   not restored (its trophy list is not on the PS5 - without it the PS5 shows no trophies at all): "), z[i].e->text ? z[i].e->text : ""));
                nicht_dazu_e(a, &nicht, z[i].e, T("Trophäen-Liste fehlt", "trophy list missing"));   /* NEU 2.0 (.43): Teil im Namen */
                SF_SETZ(if (SF_Z && sfi[i] >= 0 && sfi[i] < SF_ZN) SF_Z[sfi[i]].zustand = 3; SF.fehler++);
                continue;
            }
        }
        /* NEU 2.1 (F-126, Prüfung 814 P2-2): blendet ein anderes Programm die Spiele gerade aus, abwarten - sonst landeten Dateien in dessen Ordner statt in /user/app */
        if (a->sichtbar && !a->sichtbar(a->sichtbar_ctx, 4)) KN->abbruch = true;
        if (KN->abbruch) break;
        WEITER.a = a; WEITER.i = nr; WEITER.n = gew; WEITER.basis = r_fertig; WEITER.ges = r_ges; WEITER.name = z[i].e->text; WEITER.t = 0; WEITER.e_start = r_fertig;
        long long e_b = 0; int e_dn = 0; { const si_stand *s = rueck_stand(&z[i]); for (int t = 0; t < s->dn; t++) if (!s->d[t].ordner) { e_b += s->d[t].groesse; e_dn++; } }
        SF_SETZ(SF.i = sfi[i] >= 0 ? sfi[i] : nr; if (SF_Z && sfi[i] >= 0 && sfi[i] < SF_ZN) SF_Z[sfi[i]].zustand = 1; SF.e_ges = e_b; SF.e_fertig = 0; SF.fertig = r_fertig; SF.e_dn = e_dn; SF.e_df = -1);   /* P3-4 */
        merk_eintrag(a, z, n, i, fertig, &halbe);   /* Prüfung 710 P2-1 / 711 P3-1 */
        wach();
        { arena *ta = arena_neu(); zahl_stand(a, ta, nr++, gew, r_fertig, r_ges, z[i].e->text); arena_frei(ta); }
        ZU_BEGONNEN = true;   /* vorsichtig: kommt eintrag_zurueck nicht bis zum Ende, gilt der Eintrag als angefangen */
        int e = eintrag_zurueck(a, &z[i], &ueb, &tro_da);
        r_fertig += e_b;
        SF_SETZ(SF.fertig = r_fertig; if (SF_Z && sfi[i] >= 0 && sfi[i] < SF_ZN) SF_Z[sfi[i]].zustand = e == 1 || e == 2 ? 2 : 3; if (e == 1 || e == 2) SF.fertig_n++; else SF.fehler++);
        { char k2[9], np[13]; sliste p = schluessel_pfade(AR, z[i].e->schluessel); for (int j = 0; j < p.n; j++) if (zugriff_ps4tr_pfad(p.e[j], k2, np)) wartet[i] = true; }
        erg[i] = e; wartet[i] = wartet[i] && !KN->simulation && (e == 1 || e == 2);
        if ((e == 1 || e == 2) && !wartet[i]) fertig[i] = true;
        else if (wartet[i] && !h_hat(&halbe, z[i].e->schluessel)) sl_add(AR, &halbe, z[i].e->schluessel);   /* Prüfung 806 P2-2: endet der Lauf, bevor er in Sonys Liste steht, ist er halb */
        else if (ZU_BEGONNEN && !h_hat(&halbe, z[i].e->schluessel)) sl_add(AR, &halbe, z[i].e->schluessel);   /* Prüfung 716 P2-1, 717 P3-1 */
        merk_nach(a, z, n, fertig, &halbe);
        if (e == 1) { ok_n++; logz(a, VERB(AR, TP("   zurückgeholt: ", "   restored: "), z[i].e->text ? z[i].e->text : "")); }
        else if (e == 2) { da_n++; logz(a, VERB(AR, TP("   war schon da, bleibt: ", "   was already there, stays: "), z[i].e->text ? z[i].e->text : "")); }
        else if (KN->abbruch) halt_n++;   /* NEU 2.0 (A5): mitten im Eintrag angehalten - kein Fehler */
        else { fehler_n++; nicht_dazu_e(a, &nicht, z[i].e, ZU_GRUND ? ZU_GRUND : T("siehe Protokoll", "see log")); }   /* NEU 2.0 (.43): Teil und kurzer Grund */
    }
    /* ein Eintrag, der schon als zurückgeholt oder "war schon da" zählte, ging doch nicht - genau einmal umzählen, mit Namen in der Meldung */
    #define umzaehlen(i_, g_) do { const int x_ = (i_); if (erg[x_] == 1 || erg[x_] == 2) { if (erg[x_] == 1) ok_n--; else da_n--; \
        erg[x_] = 0; fehler_n++; nicht_dazu_e(a, &nicht, z[x_].e, (g_)); \
        SF_SETZ(if (SF_Z && sfi[x_] >= 0 && sfi[x_] < SF_ZN) SF_Z[sfi[x_]].zustand = 3; SF.fertig_n--; SF.fehler++); } } while (0)
    /* 2. NEU 2.1 (F-116): Sonys Liste je Konto - die zurückgeholten PS4-Spiele kommen mit dem Eintrag aus ihrem Fortschritt hinein (fehlt die Liste, entsteht sie).
     *    Auch nach "Anhalten": was schon zurück ist, bleibt und gehört hinein. Geht ein Spiel nicht hinein, kommt es nicht zurück. */
    for (int q = 0; q < zk.n; q++) {
        int ze = -1; sliste ein = {0}; si_datei d;
        for (int i = 0; i < n; i++) {
            sliste p = z[i].wahl ? schluessel_pfade(AR, z[i].e->schluessel) : (sliste){0}; char k[9], np[13];
            for (int j = 0; j < p.n; j++) {
                if (!zugriff_ps4tr_pfad(p.e[j], k, np) || strcmp(k, zk.e[q])) continue;
                if (ze < 0) ze = i;
                if (!h_hat(&ein, np) && (KN->simulation || stat_holen(a, VERB(AR, p.e[j], "/trophy.img"), &d) != 0)) sl_add(AR, &ein, a_kopie(AR, np));
            }
        }
        if (ze < 0 || !ein.n) continue;
        { arena *ta = arena_neu(); zahl_stand(a, ta, gew - 1, gew, r_fertig, r_ges, z[ze].e->text); arena_frei(ta); }
        merk_eintrag(a, z, n, ze, fertig, &halbe);
        if (KN->simulation) { logz(a, a_fmt(AR, TP("   Sonys Liste der PS4-Spiele würde angepasst (Spiele: %d)", "   Sony's list of PS4 games would be updated (games: %d)"), ein.n)); continue; }
        antwort r = bef(a, BEF_PS4TR_ABGLEICH, VERB(AR, zk.e[q], " stand ", sl_join(AR, &ein, ",")));
        const bool ja = r.code == 200; const char *fehlt_nw = ""; int fl = 0;
        if (ja) {
            int rr = 0, le = 0; if (r.text && sscanf(r.text, "200 %d %d%n", &rr, &fl, &le) == 2 && fl > 0) fehlt_nw = r.text + le;   /* die Namen dahinter */
            logz(a, a_fmt(AR, TP("   PS4-Trophäen: Sonys Spiele-Liste passt zu den zurückgeholten Spielen (Spiele: %d, geändert: %d, offen: %d)", "   PS4 trophies: Sony's game list matches the restored games (games: %d, changed: %d, open: %d)"), ein.n, rr, fl));
        } else logz(a, VERB(AR, TP("   PS4-Trophäen: Sonys Spiele-Liste ließ sich nicht anpassen (", "   PS4 trophies: Sony's game list could not be updated ("), r.text ? r.text : "", ")"));
        /* Rückweg: Fortschritt dieses Kontos, der in diesem Lauf neu entstanden ist und nicht in der Liste steht (einzelne Spiele, deren Fortschritt nicht
         * lesbar ist, sonst alle) - ohne Eintrag lüde die Übersicht der PS5 nicht mehr. Lag er schon vorher da, kommt der vorherige Stand zurück */
        int weg = 0, bleibt = 0; sliste alt_ja = {0}, alt_nein = {0}, rest = {0};
        for (int t = 0; t < ALT_DATEIEN.n; t++) {
            char k2[9], np[13]; const char *pf = ALT_DATEIEN.e[t], *sl = strrchr(pf, '/');
            if (!zugriff_ps4tr_pfad(a_kopie_n(AR, pf, (size_t)(sl - pf)), k2, np) || strcmp(k2, zk.e[q])) sl_add(AR, &rest, pf);
            else sl_add(AR, ja && !strstr(fehlt_nw, np) ? &alt_ja : &alt_nein, pf);
        }
        ALT_DATEIEN = rest; alt_fertig(a, &alt_ja, false); if (!alt_fertig(a, &alt_nein, true)) bleibt++;
        for (int i = 0; i < n; i++) {
            if (!z[i].wahl) continue;
            const si_stand *s = rueck_stand(&z[i]); bool hier = false;
            sliste ord = {0};
            for (int t = 0; t < s->dn; t++) {
                char k2[9], np[13];
                const char *pf = s->d[t].pfad, *sl = strrchr(pf, '/');
                const char *eltern = s->d[t].ordner ? pf : sl ? a_kopie_n(AR, pf, (size_t)(sl - pf)) : "";
                if (!zugriff_ps4tr_pfad(eltern, k2, np) || strcmp(k2, zk.e[q]) || (ja && !strstr(fehlt_nw, np))) continue;
                hier = true;
                if (!neu_fs[i]) continue;
                if (s->d[t].ordner) { if (!h_hat(&ord, pf)) sl_add(AR, &ord, pf); continue; }
                antwort w = bef(a, BEF_DELE, pf);
                if (w.code >= 300 && stat_holen(a, pf, &d) != 0) bleibt++;
            }
            for (int t = 0; t < ord.n; t++) { antwort w = bef(a, BEF_RMD, ord.e[t]); if (w.code >= 300 && stat_holen(a, ord.e[t], &d) != 0) bleibt++; else weg++; }
            if (hier) umzaehlen(i, T("nicht in Sonys Liste eintragbar", "could not be added to Sony's list"));   /* F-113: nie als zurückgeholt zählen; Prüfung 806 P2-1: auch "war schon da" nicht */
        }
        if (!ja) eltern_neu_weg(a);
        if (weg || bleibt || (ja && fl > 0)) logz(a, bleibt ? TP("   eben zurückgeholter PS4-Fortschritt ließ sich nicht ganz wieder entfernen – bitte das Protokoll schicken", "   just restored PS4 progress could not be removed completely – please send the log")
                                   : ja ? VERB(AR, TP("   nicht in Sonys Liste eingetragen (Fortschritt nicht lesbar), darum nicht zurückgeholt:", "   not added to Sony's list (progress not readable), so not restored:"), fehlt_nw)
                                          : TP("   eben zurückgeholter PS4-Fortschritt wieder entfernt – es ist alles wie vorher; bitte noch einmal zurückholen", "   just restored PS4 progress removed again – everything is as before; please restore again"));
        for (int i = 0; i < n && !bleibt; i++) {   /* die Spiele dieses Kontos, die auf ihn warteten (Prüfung 806 P3-2: nur die, nie ein halb gebliebenes) */
            if (!wartet[i]) continue;
            sliste p = schluessel_pfade(AR, z[i].e->schluessel); char k2[9], np[13];
            for (int j = 0; j < p.n; j++) if (zugriff_ps4tr_pfad(p.e[j], k2, np) && !strcmp(k2, zk.e[q])) fertig[i] = true;
        }
    }
    #undef umzaehlen
    merk_nach(a, z, n, fertig, &halbe);
    a->abbrechbar = false;
    bool kachel_fehlt = KACHEL_SPAETER.n > 0 || TEIL_LISTE.n > 0;   /* Prüfung 712 P3-3: dann nicht grün; Prüfung 721 P2: auch Spielstände, die Sonys Liste nur teilweise führt */
    const char *kopf = KN->abbruch ? T("Zurückholen angehalten", "Restore stopped") : fehler_n || kachel_fehlt ? T("Zurückgeholt, mit Fehlern", "Restored, with errors") : T("Zurückgeholt", "Restored");
    const bool knapp = KN->abbruch && BREMSE_GRUND[0] != 0; a->si_bremse = knapp;   /* NEU 2.1 (S2): bis 2.0 stand der Grund nur im Protokoll */
    const char *text = VERB(AR, KN->simulation ? T("SIMULATION – ", "SIMULATION – ") : "", knapp ? VERB(AR, T("Der Arbeitsspeicher der PS5 wurde knapp, darum hat PS5 Cleanup angehalten.", "The PS5 was running low on memory, so PS5 Cleanup stopped."), "\n") : "",
        a_fmt(AR, KN->simulation ? (ok_n == 1 ? T("1 Eintrag würde zurückgeholt", "1 entry would be restored") : T("%d Einträge würden zurückgeholt", "%d entries would be restored"))
                                 : (ok_n == 1 ? T("1 Eintrag zurückgeholt", "1 entry restored") : T("%d Einträge zurückgeholt", "%d entries restored")), ok_n),
        da_n == 1 ? T(", 1 war schon da (bleibt, wie er ist)", ", 1 was already there (stays as it is)")   /* NEU 2.0 (.43): Einzahl wie "1 war schon aktuell" */
                  : da_n ? a_fmt(AR, T(", %d waren schon da (bleiben, wie sie sind)", ", %d were already there (stay as they are)"), da_n) : "",
        fehler_n ? a_fmt(AR, T(", %d nicht (siehe Protokoll)", ", %d not (see log)"), fehler_n) : "",
        KN->abbruch && gew - ok_n - da_n - fehler_n > 0 ? a_fmt(AR, T(", %d wegen Anhalten nicht", ", %d not, because stopped"), gew - ok_n - da_n - fehler_n) : "", ".",   /* NEU 2.0 (A5) */
        nicht_text(a, &nicht, T("Nicht zurückgeholt: ", "Not restored: ")),
        AUFR_BLIEB ? a_fmt(AR, T("\nEben neu Angelegtes ließ sich nicht wieder entfernen (Dateien/Ordner: %d) – Pfad und Grund stehen im Protokoll.",
                                 "\nJust created items could not be removed again (files/folders: %d) – path and reason are in the log."), AUFR_BLIEB) : "",   /* Prüfung 748 P3-10 */
        KACHEL_SPAETER.n ? VERB(AR, T("\nDiese Kacheln hat Sony nicht eingetragen (siehe Protokoll): ", "\nSony did not add these tiles (see log): "),
                                sl_join(AR, &KACHEL_SPAETER, ", ")) : "",
        TEIL_LISTE.n ? VERB(AR, "\n", sl_join(AR, &TEIL_LISTE, ", "), ": ", T("Spielstände zurück, Sonys Liste führt nicht alle – siehe Protokoll", "saves restored, Sony's list does not show all – see log")) : "",   /* Prüfung 720/721 P2: nach der Schleife */
        knapp ? VERB(AR, "\n", T("Starte die PS5 neu und hole den Rest danach zurück.", "Restart the PS5, then restore the rest.")) :   /* NEU 2.1 (S2) */
        ok_n && (KN->abbruch || KN->simulation) ? T("\nBitte die PS5 einmal neu starten, damit alles wieder angezeigt wird.", "\nPlease restart the PS5 once so that everything shows up again.") : "");
    if (fehler_n && !KN->simulation) {   /* NEU 1.9 (Handtest 21.12.2026: Laufwerk mitten im Zurückholen abgezogen - es stand nur "siehe Protokoll") */
        const char *ord = NULL;
        for (int i = 0; i < n && !ord; i++) if (z[i].wahl && z[i].ordner) ord = z[i].ordner;
        if (ord) {
            arena *ta = arena_neu(); kdliste kl = {0};
            bool da = KN->S->z->liste(KN->S->z, ta, ord, &kl).code == 226;
            arena_frei(ta);
            if (!da) {
                kopf = T("Zurückholen nicht fertig", "Restore not finished");
                text = VERB(AR, kern_pfad_ort(ord) == ORT_M2 ? T("Die M.2-SSD ist nicht mehr erreichbar.", "The M.2 SSD can no longer be reached.")
                                                             : T("Das USB-Laufwerk ist nicht mehr da – wurde es abgezogen, oder war die PS5 im Ruhemodus?", "The USB drive is gone – was it unplugged, or was the PS5 in rest mode?"),
                            kern_pfad_ort(ord) == ORT_M2 ? T(" Bitte die PS5 neu starten und noch einmal zurückholen – was nicht fertig wurde, ist dann in der Liste markiert.", " Please restart the PS5 and restore again – whatever did not finish is then marked in the list.")   /* Prüfung 720 P3 */
                                                         : T(" Bitte wieder anstecken und noch einmal zurückholen – was nicht fertig wurde, ist dann in der Liste markiert.", " Please plug it back in and restore again – whatever did not finish is then marked in the list."),
                            "\n", text);
            }
        }
    }
    if (ueb) logz(a, a_fmt(AR, TP("   %d Dateien bewusst nicht zurückgeholt (Sony legt sie selbst an)", "   %d files deliberately not restored (Sony creates them itself)"), ueb));
    if (tro_da) logz(a, a_fmt(AR, TP("   %d Trophäen-Dateien lagen schon genau so auf der PS5", "   %d trophy files were already on the PS5 exactly like this"), tro_da));
    logz(a, VERB(AR, kopf, " – ", text));
    stand(a, kopf, 100);
    if (KN->abbruch) { halt_n = gew - ok_n - da_n - fehler_n; if (halt_n < 1) halt_n = 1; }   /* NEU 2.0 (A5): nicht Begonnenes zählt mit - gezählt die gewählten Einträge, nicht alle der Sicherung (Test .24 25.12.2026: "59" statt 46) */
    a->si_ok = ok_n; a->si_fehl = fehler_n; a->si_da = da_n; a->si_halt = halt_n; a->si_bytes = 0;   /* NEU 2.0: für die Rückmeldeseite */
    if (ok_n && !KN->abbruch && !KN->simulation) {   /* 1.9 (da_Chris86 20.12.2026 10:51): gleich neu starten oder später */
        merk_ende(a);
        if (frage_wahl_neutral(a, VERB(AR, text, T("\n\nJetzt neu starten?", "\n\nRestart now?")), kopf, T("Später", "Later"), T("Jetzt neu starten", "Restart now"))) {
            logz(a, TP("Neustart gewählt.", "Restart chosen."));
            a->neustart_wunsch = true;
        } else {
            logz(a, TP("Neustart später gewählt.", "Restart later chosen."));
            melden(a, kopf, !fehler_n && !kachel_fehlt, VERB(AR, text, "\n\n", T("Bitte starte die PS5 bald neu. Bis dahin werden zurückgeholte Spiele, Kacheln und Spielstände eventuell nicht richtig angezeigt oder funktionieren noch nicht.",
                                                                 "Please restart the PS5 soon. Until then, restored games, tiles and saves may not show up correctly or may not work yet.")));
        }
        return;
    }
    melden(a, kopf, !fehler_n && !KN->abbruch, text);
}

/* NEU 1.9 (Schritt D): "Fehlendes zurückholen" - wie beim iPhone: Sicherung finden, nur fehlen/abweichen vorbelegt, einmal bestätigen */
/* Sicherung finden (USB/M.2, bei beiden fragen) und ihre Liste mit dem Abgleich holen. -1 = schon gemeldet (keine, nicht lesbar, abgebrochen) */
static int rueck_laden(ablauf *a, ablauf_rueck **z)
{
    stand(a, T("Sicherung wird gesucht …", "Looking for the backup …"), ABLAUF_UNBESTIMMT);
    ablauf_ziel zl[12]; int zn = ablauf_sicherung_ziele(a, zl, 12);
    const ablauf_ziel *usb = NULL, *m2 = NULL;
    for (int i = 0; i < zn; i++) if (zl[i].hat_sicherung) { if (zl[i].ort == ORT_M2) { if (!m2) m2 = &zl[i]; } else if (!usb) usb = &zl[i]; }
    if (!usb && !m2) {
        melden(a, T("Keine Sicherung gefunden", "No backup found"), false,
               T("Auf dem USB-Laufwerk und der M.2-SSD liegt keine Sicherung dieser PS5.\nSteckt das richtige USB-Laufwerk?", "There is no backup of this PS5 on the USB drive or the M.2 SSD.\nIs the right USB drive plugged in?"));
        return -1;
    }
    const ablauf_ziel *zi = usb && m2 ? (frage_wahl_neutral(a, T("Es gibt eine Sicherung auf dem USB-Laufwerk und eine auf der M.2-SSD. Von wo soll zurückgeholt werden?",
                                                         "There is a backup on the USB drive and one on the M.2 SSD. Where should it be restored from?"),
                                                    T("Zurückholen", "Restore"), T("USB-Laufwerk", "USB drive"), T("M.2-SSD", "M.2 SSD")) ? m2 : usb)
                                     : usb ? usb : m2;
    const char *grund = NULL;
    a->abbrechbar = true;
    int n = ablauf_rueck_liste(a, zi->wurzel, z, &grund);
    a->abbrechbar = false;
    if (KN->abbruch) { stand(a, T("Abgebrochen.", "Cancelled."), 0); return -1; }
    if (n < 0) { melden(a, T("Sicherung nicht lesbar", "Backup not readable"), false, grund ? grund : ""); return -1; }
    return n;
}
/* NEU 1.9 (Schritt D, da_Chris86 15.12.2026: "gezielt wiederherstellen, nur was der Nutzer auswählt"): dieselbe Liste wie bei
 * "Fehlendes zurückholen", der Nutzer hakt selbst an. Vorbelegt ist, was fehlt oder abweicht; was auf der PS5 neuer ist, ist nicht
 * angehakt - hakt er es an, wird vor dem Überschreiben noch einmal gefragt (Entwurf: "bewusst anhakbar, dann mit Warnung"). */
static void selbst_zurueck_lauf(ablauf *a);
static void fehlendes_zurueck_lauf(ablauf *a);
static void rueck_auftrag(ablauf *a, void (*f)(ablauf *))
{
    ablauf_rueck_frei();   /* eine alte Liste (die Oberfläche zeigt sie nicht mehr - RW ist zu) */
    RUECK_AR = arena_neu(); arena *alt = SAR_LAUF; SAR_LAUF = RUECK_AR;
    f(a);
    SAR_LAUF = alt;   /* RUECK_AR bleibt, bis der Hauptfaden sie freigibt (die Zeilen können noch gezeichnet werden) */
}
void ablauf_selbst_zurueck(ablauf *a) { rueck_auftrag(a, selbst_zurueck_lauf); }
void ablauf_fehlendes_zurueck(ablauf *a) { rueck_auftrag(a, fehlendes_zurueck_lauf); }
/* NEU 1.9 (da_Chris86 20.12.2026: beim Zurückholen nur Buchstaben statt Kachelbildern): fehlt das Bild einer App auf der PS5, kommt ihr
 * icon0.png aus der Sicherung nach <Sicherung>/bilder/<Kennung>.png (einmal je Kennung, Prüfsumme wie beim Zurückholen) - die Oberfläche
 * zeigt es von dort (ablauf_bilder_ordner, nur lesen). Auf der PS5 wird dabei nichts verändert. */
const char *ablauf_bilder_ordner(void) { return BILDER_ORDNER; }
static void bilder_holen(ablauf *a, ablauf_rueck *z, int n)
{
    sliste fertig = {0}; int neu = 0;
    BILDER_ORDNER[0] = 0;   /* Prüfung 712 P3-9: je Zurückholen neu (anderes Ziel, Sicherung gelöscht) */
    for (int i = 0; i < n && !KN->abbruch; i++) {
        if (z[i].zustand != SI_FEHLT || !z[i].ordner || z[i].e->sn < 1) continue;
        if (!BILDER_ORDNER[0]) snprintf(BILDER_ORDNER, sizeof BILDER_ORDNER, "%s/bilder", z[i].ordner);
        char k[10]; kennung_aus(z[i].e->schluessel, k);
        if (!k[0] || h_hat(&fertig, k)) continue;
        si_datei d;
        if (stat_holen(a, VERB(AR, "/user/appmeta/", k, "/icon0.png"), &d) != 0) { sl_add(AR, &fertig, a_kopie(AR, k)); continue; }   /* die PS5 hat es (oder unklar) */
        const char *ziel = VERB(AR, z[i].ordner, "/bilder/", k, ".png");
        if (stat_holen(a, ziel, &d) != 0) { sl_add(AR, &fertig, a_kopie(AR, k)); continue; }
        const si_stand *s = &z[i].e->s[0];
        if (!ist_archiv(s)) continue;
        for (int t = 0; t < s->dn; t++) {
            const char *p = s->d[t].pfad; size_t l = strlen(p);
            if (s->d[t].ordner || l < 18 || strcmp(p + l - 18, "/sce_sys/icon0.png") || !strstr(p, k)) continue;
            antwort r = bef(a, BEF_ARCHIV_HOLEN, zs3(AR, quelle_pfad(AR, z[i].ordner, s, &s->d[t]), ziel, s->d[t].sha256));
            if (r.code == 200) { sl_add(AR, &fertig, a_kopie(AR, k)); neu++; }
            else logz(a, VERB(AR, TP("   Kachelbild aus der Sicherung nicht lesbar: ", "   tile image not readable from the backup: "), k, " (", r.text ? r.text : "-", ")"));
            break;
        }
    }
    if (neu) logz(a, a_fmt(AR, TP("Zurückholen: %d Kachelbilder aus der Sicherung (für Apps, die auf der PS5 fehlen)", "Restore: %d tile images from the backup (for apps missing on the PS5)"), neu));
}
/* NEU 2.0 (Funktionsplan Punkt 8, da_Chris86 26.12.2026): ist ein Spiel samt Trophäen-Datei nicht mehr auf der PS5, zeigt die Liste beim
 * Zurückholen sein Bild aus der SICHERUNG - aus der gesicherten Trophäen-Liste (TROPHY.UCP/.TRP, Bild icon0), sonst die Vorschau einer
 * gesicherten Aufnahme desselben Spiels, sonst bleibt es bei Buchstaben. Hier entsteht nur ein Verzeichnis, wo das Bild liegt (Archiv des
 * Stands + Stelle + Länge); gelesen wird es nur von der Oberfläche (ablauf_bild_sicherung). Auf der PS5 und in der Sicherung ändert sich nichts. */
static arena *BS_AR, *BS_AR_ALT; static mtab *volatile BS_MAP;   /* Kennung (Spiel, NPWR..._.. oder AUF...) -> "pfad\nab\nlänge\ntyp" (u/t Trophäen-Liste, j Vorschau einer Aufnahme) */
const char *ablauf_bild_sicherung(const char *id) { mtab *m = BS_MAP; return m && id && id[0] ? (const char *)mt_hole(m, id) : NULL; }
static bool bs_endet(const char *p, const char *e) { size_t l = strlen(p), m = strlen(e); return l > m && !strcasecmp(p + l - m, e); }
static const char *bs_spez(arena *ar, const char *ordner, const si_stand *s, const si_datei *d, char typ)
{
    if (!ist_archiv(s)) return a_fmt(ar, "%s/%s%s\n0\n%lld\n%c", ordner, s->ablage, d->pfad, d->groesse, typ);
    const char *datei; long long ab;   /* F-055 (30.12.2026): gelesen wurde "X.tar", die Datei heißt aber "X.tar.001" - aus einem Archiv kam nie ein Bild */
    return kern_archiv_stelle(ar, VERB(ar, ordner, "/", s->ablage), d->versatz, d->groesse, &datei, &ab) ? a_fmt(ar, "%s\n%lld\n%lld\n%c", datei, ab, d->groesse, typ) : NULL;
}
static void bs_spielkennung(const char *s, char k[10])   /* erste Titelkennung, nicht Sonys eigene (NPXS Galerie, NPWR Trophäen-Liste) */
{
    k[0] = 0;
    for (const char *p = s; p && *p; p++) {
        if (p > s && p[-1] >= 'A' && p[-1] <= 'Z') continue;
        int i = 0; while (i < 4 && p[i] >= 'A' && p[i] <= 'Z') i++;
        if (i < 4 || !strncmp(p, "NPXS", 4) || !strncmp(p, "NPWR", 4)) continue;
        int j = 0; while (j < 5 && p[4 + j] >= '0' && p[4 + j] <= '9') j++;
        if (j == 5) { memcpy(k, p, 9); k[9] = 0; return; }
    }
}
static bool bs_name_in(const char *block, const char *name)   /* der Spielname steht ganz im Block-Namen (wie sicherung_seite 3b: "… V" ≠ "… VI") */
{
    size_t bl = strlen(name); if (!bl) return false;
    for (const char *p = strstr(block, name); p; p = strstr(p + 1, name))
        if ((p == block || p[-1] == ' ') && (!p[bl] || p[bl] == ',' || p[bl] == ' ' || p[bl] == '(' || p[bl] == ':')) return true;
    return false;
}
/* F-056 (30.12.2026): die Vorschau einer gesicherten Aufnahme - dieselbe wie beim Nachschauen (lauf.c): Sonys JPEG, sonst das der SDR-Fassung, sonst HDR */
static const si_datei *bs_vorschau(const si_eintrag *e)
{
    const si_datei *jpg = NULL, *sdr = NULL, *jxr = NULL; static const char TN[] = "/user/av_contents/thumbnails/";
    static const char *const EN[] = { ".jxr", ".jpg", ".jpeg", ".png", ".mp4", ".webm", ".mov" };
    if (e->kat != 4 || e->sn < 1) return NULL;
    /* Prüfung 785 P3-2: nur, wenn der Eintrag genau EINE Aufnahme ist (nicht "Reste ohne Aufnahme", nicht der Sammeleintrag je Spiel aus 1.9) - und nur deren Vorschau */
    const char *name = NULL; size_t stamm = 0;
    for (int t = 0; t < e->s[0].dn; t++) {
        const si_datei *d = &e->s[0].d[t]; const char *b = strrchr(d->pfad, '/');
        if (d->ordner || !b || (strncmp(d->pfad, "/user/av_contents/photo/", 24) && strncmp(d->pfad, "/user/av_contents/video/", 24))) continue;
        bool med = false; for (size_t q = 0; q < sizeof EN / sizeof EN[0]; q++) if (bs_endet(b, EN[q])) med = true;
        if (!med) continue;
        if (name) return NULL;
        name = b + 1; stamm = (size_t)(strrchr(name, '.') - name) + 1;   /* mit dem Punkt */
    }
    if (!name) return NULL;
    for (int t = 0; t < e->s[0].dn; t++) {
        const si_datei *d = &e->s[0].d[t];
        if (d->ordner || d->groesse < 8 || d->groesse > 4 * 1024 * 1024 || strncmp(d->pfad, TN, sizeof TN - 1) || strncmp(strrchr(d->pfad, '/') + 1, name, stamm)) continue;
        bool s = !strncmp(d->pfad + sizeof TN - 1, "sdr/", 4);
        if (bs_endet(d->pfad, ".jpeg") || bs_endet(d->pfad, ".jpg")) { if (s) sdr = d; else jpg = d; }
        else if (!s && bs_endet(d->pfad, ".jxr")) jxr = d;
    }
    return jpg ? jpg : sdr ? sdr : jxr;
}
/* Prüfung 785 P3-1: eigene Kennung (nicht die der Datei auf der PS5) - die konnte nach dem Löschen schon einmal "kein Bild" ergeben haben, und das merken sich App und Browser */
static const char *bs_aufn_kennung(arena *ar, const char *pfad) { return kern_aufn_kennung(ar, VERB(ar, "Sicherung:", pfad)); }
const char *ablauf_sicherung_aufn(arena *ar, const si_eintrag *e) { const si_datei *d = bs_vorschau(e); return d ? bs_aufn_kennung(ar, d->pfad) : NULL; }
static void bilder_sicherung_merken(ablauf *a, ablauf_rueck *z, int n)
{
    arena *ar = arena_neu(); mtab *m = a_hole(ar, sizeof *m); *m = mt_neu(false);
    sliste tn = {0}, ts = {0}; int nt = 0, nj = 0;   /* Name des Trophäen-Blocks -> Spezifikation */
    for (int i = 0; i < n && !KN->abbruch; i++) {   /* 1. Trophäen-Listen, die die PS5 selbst nicht mehr hat */
        const si_eintrag *e = z[i].e;
        if (!z[i].ordner || e->sn < 1 || e->kat != 3) continue;
        const si_stand *s = &e->s[0];
        for (int t = 0; t < s->dn; t++) {
            const si_datei *d = &s->d[t]; char typ = d->ordner ? 0 : bs_endet(d->pfad, "/TROPHY.UCP") ? 'u' : bs_endet(d->pfad, "/TROPHY.TRP") ? 't' : 0;
            const char *np = typ ? strstr(d->pfad, "NPWR") : NULL;
            if (!np || strlen(np) < 12) continue;
            char npwr[13]; memcpy(npwr, np, 12); npwr[12] = 0;
            if (mt_hat(m, npwr)) break;
            si_datei x; if (stat_holen(a, a_fmt(AR, typ == 'u' ? "/user/trophy2/nobackup/conf/%s/TROPHY.UCP" : "/user/trophy/conf/%s/TROPHY.TRP", npwr), &x) != 0) break;   /* die PS5 hat sie (oder unklar) */
            const char *sp = bs_spez(ar, z[i].ordner, s, d, typ); if (!sp) break;
            mt_setze(ar, m, a_kopie(ar, npwr), (void *)sp); nt++;
            if (e->block && e->block[0]) { sl_add(AR, &tn, e->block); sl_add(AR, &ts, sp); }
            break;
        }
    }
    sliste fertig = {0};
    for (int i = 0; i < n && !KN->abbruch; i++) {   /* 2. Spielkennungen ohne Bild auf der PS5 */
        const si_eintrag *e = z[i].e;
        if (!z[i].ordner || e->sn < 1) continue;
        char k[10]; bs_spielkennung(e->schluessel, k);
        if (!k[0] || mt_hat(m, k) || h_hat(&fertig, k)) continue;
        const char *sp = NULL;
        for (int j = 0; j < tn.n && !sp && e->block; j++) if (bs_name_in(e->block, tn.e[j])) sp = ts.e[j];   /* die Trophäen-Liste desselben Spiels */
        if (!sp) continue;   /* nie das Bild einer Aufnahme (E-2612-09, F-054) */
        sl_add(AR, &fertig, a_kopie(AR, k));
        si_datei x; if (stat_holen(a, VERB(AR, "/user/appmeta/", k, "/icon0.png"), &x) != 0) continue;   /* die PS5 hat das Kachelbild */
        mt_setze(ar, m, a_kopie(ar, k), (void *)sp); nj++;
    }
    for (int i = 0; i < n && !KN->abbruch; i++) {   /* 3. F-056: Aufnahmen - ohne Vorschau war nicht zu sehen, welche zurückkommt */
        const si_datei *d = z[i].ordner ? bs_vorschau(z[i].e) : NULL; if (!d) continue;
        const char *id = bs_aufn_kennung(ar, d->pfad), *sp = mt_hat(m, id) ? NULL : bs_spez(ar, z[i].ordner, &z[i].e->s[0], d, 'j');
        if (sp) mt_setze(ar, m, id, (void *)sp);
    }
    if (BS_AR_ALT) arena_frei(BS_AR_ALT);   /* das vorletzte Verzeichnis - das letzte kann noch gezeichnet werden */
    BS_AR_ALT = BS_AR; BS_AR = ar; BS_MAP = m;
    if (nt + nj) logz(a, a_fmt(AR, TP("Zurückholen: Bilder aus der Sicherung für %d Spiele ohne Kachel (Trophäen-Listen %d)", "Restore: images from the backup for %d games without tile (trophy lists %d)"), nt + nj, nt));
}
static void selbst_zurueck_lauf(ablauf *a)
{
    ablauf_hintergrund_anhalten(a);
    ablauf_rueck *z = NULL;
    int n = rueck_laden(a, &z);
    if (n < 0) return;
    if (n == 0) { melden(a, T("Sicherung ist leer", "Backup is empty"), true, T("In der Sicherung liegt noch nichts.", "There is nothing in the backup yet.")); return; }
    if (!a->ui.rueck_wahl) { logz(a, TP("Selbst auswählen: diese Oberfläche kann keine Liste zeigen - nichts zurückgeholt", "Choose yourself: this interface cannot show a list - nothing restored")); return; }
    if (!KN->simulation) bilder_holen(a, z, n);
    bilder_sicherung_merken(a, z, n);   /* liest nur, darum auch in der Simulation */   /* NEU 1.9 (20.12.2026): vor der Liste - sie zeigt die Bilder; 2.0: auch aus Trophäen/Aufnahmen */
    for (int i = 0; i < n; i++) z[i].wahl = false;   /* Prüfung 728 (P3): nichts vorangehakt (da_Chris86 22.12.2026) - auch nicht für die Vorschau */
    zurueck_vorbereiten(a, z, n, NULL);   /* Prüfung 700 P3-6: vor der Liste */
    stand(a, T("Bitte auswählen, was zurückkommt", "Please choose what to restore"), ABLAUF_UNBESTIMMT);
    if (!a->ui.rueck_wahl(a->ui.ctx, z, n)) { stand(a, T("Abgebrochen – nichts verändert.", "Cancelled – nothing changed."), 0); return; }
    int gew = 0, neuer = 0, unklar = 0;
    for (int i = 0; i < n; i++) if (z[i].wahl) {
        gew++;
        int zu = ablauf_rueck_zustand(&z[i]);   /* NEU 2.0 (Prüfung 752): mit dem gewählten Stand verglichen - "Stand davor" über Neuerem fragt auch */
        if (zu == -1) { unklar++; continue; }   /* Prüfung 732 B1 */
        if (zu == SI_NEUER) neuer++;
    }
    if (gew == 0) { melden(a, T("Nichts gewählt", "Nothing selected"), true, T("Es wurde nichts zurückgeholt.", "Nothing was restored.")); return; }
    if (neuer && !frage_wahl(a, a_fmt(AR, neuer == 1 ? T("1 angehakter Eintrag ist auf der PS5 neuer als in der Sicherung.\nEr wird mit dem älteren Stand aus der Sicherung überschrieben.",
                                                          "1 ticked entry is newer on the PS5 than in the backup.\nIt will be overwritten with the older state from the backup.")
                                                       : T("%d angehakte Einträge sind auf der PS5 neuer als in der Sicherung.\nSie werden mit dem älteren Stand aus der Sicherung überschrieben.",
                                                          "%d ticked entries are newer on the PS5 than in the backup.\nThey will be overwritten with the older state from the backup."), neuer),
                              T("Neueres überschreiben?", "Overwrite newer?"), T("Abbrechen", "Cancel"), T("Überschreiben", "Overwrite")))
    { stand(a, T("Abgebrochen – nichts verändert.", "Cancelled – nothing changed."), 0); return; }
    if (unklar && !frage_wahl(a, a_fmt(AR, T("Angehakt, aber auf der PS5 nicht ganz lesbar: %d (siehe Protokoll).\nZurückholen kann dort Vorhandenes überschreiben.",
                                              "Ticked but not fully readable on the PS5: %d (see the log).\nRestoring may overwrite what is there."), unklar),
                              T("Trotzdem zurückholen?", "Restore anyway?"), T("Abbrechen", "Cancel"), T("Zurückholen", "Restore")))
    { stand(a, T("Abgebrochen – nichts verändert.", "Cancelled – nothing changed."), 0); return; }   /* Prüfung 732 B1 */
    logz(a, a_fmt(AR, TP("Selbst auswählen: %d von %d Einträgen angehakt (%d davon auf der PS5 neuer, %d nicht ganz lesbar)", "Choose yourself: %d of %d entries ticked (%d of them newer on the PS5, %d not fully readable)"), gew, n, neuer, unklar));
    ablauf_wiederherstellen(a, z, n);
}
static void fehlendes_zurueck_lauf(ablauf *a)
{
    ablauf_hintergrund_anhalten(a);
    ablauf_rueck *z = NULL;
    int n = rueck_laden(a, &z);
    if (n < 0) return;
    zurueck_vorbereiten(a, z, n, NULL);   /* Prüfung 699 P2-5: nur ankündigen, was wirklich zurückkommt */
    sliste l = {0}; int gew = 0, neuer = 0;
    for (int i = 0; i < n; i++) {
        if (z[i].zustand == SI_NEUER) neuer++;
        if (!z[i].wahl) continue;
        gew++;
        if (l.n < 15) sl_add(AR, &l, VERB(AR, "   ", z[i].e->text ? z[i].e->text : z[i].e->schluessel));
    }
    /* NEU 2.0 (Zusatz zu Prüfung 752, C): Gesperrtes (Konto fehlt) fehlt zwar, kommt aber nicht zurück - nie "Alles ist da",
     * sondern zählen und nennen (Grund und Pfad je Eintrag stehen schon im Protokoll, ablauf_rueck_liste) */
    int gesp = 0;
    for (int i = 0; i < n; i++) if (z[i].kein_konto && (z[i].zustand == SI_FEHLT || z[i].zustand == SI_ANDERS)) gesp++;
    const char *gs = !gesp ? "" : gesp == 1 ? T("\n1 Eintrag kommt nicht zurück (Konto gibt es auf dieser Konsole nicht) – siehe Protokoll.",
                                                 "\n1 entry cannot be restored (account does not exist on this console) – see the log.")
                                : a_fmt(AR, T("\n%d Einträge kommen nicht zurück (Konto gibt es auf dieser Konsole nicht) – siehe Protokoll.",
                                              "\n%d entries cannot be restored (account does not exist on this console) – see the log."), gesp);
    if (gew == 0 && gesp) {
        melden(a, T("Nichts zurückzuholen", "Nothing to restore"), true,
               VERB(AR, T("Was auf der PS5 aus der Sicherung fehlt, kann nicht zurückkommen.", "What is missing on the PS5 from the backup cannot be restored."), gs,
                    neuer ? a_fmt(AR, T("\n%d Einträge sind auf der PS5 neuer als in der Sicherung – sie bleiben, wie sie sind.", "\n%d entries are newer on the PS5 than in the backup – they stay as they are."), neuer) : ""));
        return;
    }
    if (gew == 0) {
        melden(a, T("Alles ist da", "Everything is there"), true,
               VERB(AR, T("Auf der PS5 fehlt nichts aus der Sicherung.", "Nothing from the backup is missing on the PS5."),
                    neuer ? a_fmt(AR, T("\n%d Einträge sind auf der PS5 neuer als in der Sicherung – sie bleiben, wie sie sind.", "\n%d entries are newer on the PS5 than in the backup – they stay as they are."), neuer) : ""));
        return;
    }
    const char *liste = sl_join(AR, &l, "\n");
    if (gew > 15) liste = VERB(AR, liste, a_fmt(AR, T("\n   … und %d weitere", "\n   … and %d more"), gew - 15));
    if (!frage_wahl_neutral(a, VERB(AR, gew == 1 ? T("Das fehlt auf der PS5 und kommt zurück:\n", "This is missing on the PS5 and will be restored:\n")
                                       : a_fmt(AR, T("Diese %d Einträge fehlen auf der PS5 und kommen zurück:\n", "These %d entries are missing on the PS5 and will be restored:\n"), gew),
                            liste, gesp ? VERB(AR, "\n", gs) : "", T("\n\nWas auf der PS5 neuer ist, bleibt, wie es ist.", "\n\nAnything newer on the PS5 stays as it is.")),   /* Zusatz 752 C */
                    T("Fehlendes zurückholen", "Restore what is missing"), T("Abbrechen", "Cancel"), T("Zurückholen", "Restore")))
    { stand(a, T("Abgebrochen – nichts verändert.", "Cancelled – nothing changed."), 0); return; }
    ablauf_wiederherstellen(a, z, n);
}

/* NEU 2.1 (F-116; da_Chris86 1.1.2027 16:06: "Was ist denn, wenn beim Nachschauen festgestellt wird, dass der Trophäenzähler kaputt ist, aber die Trophäen
 * eigentlich richtig sind? Kann PS5 Cleanup das reparieren"): nach dem Nachschauen - passt Sonys Liste der PS4-Spiele zu den Trophäen? Nur wo nicht, wird
 * gefragt, einmal je Start; repariert wird nur auf ein Ja, und nur die Liste - die Trophäen selbst fasst Cleanup dabei nie an. */
void ablauf_trophaeen_pruefen(ablauf *a)
{
    if (!KN->S || !KN->PS4TR_EINZELN || KN->PS4TR_GESPERRT) return;
    dliste *dl = s_liste(KN->S, "/user/home", false); sliste kaputt = {0}; int verwaist = 0, gut = 0, leere = 0, unklar = 0; const long long t0 = jetzt_ms();
    for (int c = 0; dl && c < dl->n && !KN->abbruch; c++) {
        const char *k = dl->e[c].name; int v = 0, f = 0, u = 0, x = 0, w = 0;
        if (strlen(k) != 8 || strspn(k, "0123456789abcdef") != 8) continue;
        const antwort r = bef(a, BEF_PS4TR_LAGE_FRAGE, k);
        if (r.code != 200 || !r.text || sscanf(r.text, "200 %d %d %d %d %d", &v, &f, &u, &x, &w) < 3) { logz(a, VERB(AR, TP("PS4-Trophäen: Sonys Spiele-Liste nicht geprüft, Konto ", "PS4 trophies: Sony's game list not checked, account "), k, ": ", r.text ? r.text : "")); continue; }
        if (w) { unklar++; logz(a, a_fmt(AR, TP("PS4-Trophäen: Sonys Spiele-Liste von Konto %s: %d Einträge mit auffälliger Uhrzeit, deren Spiel sich nicht öffnen lässt - nicht geprüft", "PS4 trophies: Sony's game list of account %s: %d entries with a suspicious time whose game cannot be opened - not checked"), k, w)); }   /* Prüfung 813 P3-1 */
        if (!v && !f && !u && !x) { gut += !w; continue; }
        logz(a, a_fmt(AR, TP("PS4-Trophäen: Sonys Spiele-Liste von Konto %s passt nicht zu den Trophäen - Spiele ohne Trophäen: %d, Trophäen ohne Eintrag: %d, falsche Einträge: %d%s", "PS4 trophies: Sony's game list of account %s does not match the trophies - games without trophies: %d, trophies without an entry: %d, wrong entries: %d%s"),
                      k, v, f, x, u ? TP(", Liste nicht lesbar", ", list not readable") : ""));
        sl_add(AR, &kaputt, a_kopie(AR, k)); verwaist += v; leere += u == 2;   /* 2: nicht lesbar, und kein PS4-Spiel hat dort Trophäen */
    }
    logz(a, a_fmt(AR, TP("PS4-Trophäen geprüft: %d Konten in Ordnung, %d nicht, %d nicht ganz geprüft (%lld ms)", "PS4 trophies checked: %d accounts fine, %d not, %d not fully checked (%lld ms)"), gut, kaputt.n, unklar, jetzt_ms() - t0));
    if (!kaputt.n || a->tr_gefragt || KN->abbruch) return;
    a->tr_gefragt = true;
    const char *t = T("Die Übersicht deiner PS4-Trophäen ist beschädigt. Die PS5 zeigt dann „Laden nicht möglich“.", "The overview of your PS4 trophies is damaged. The PS5 then shows an error instead of your trophies.");
    if (!verwaist && leere < kaputt.n) t = VERB(AR, t, "\n", T("Deine Trophäen selbst sind noch da.", "Your trophies themselves are still there."));
    if (verwaist) t = VERB(AR, t, "\n", a_fmt(AR, T("Sie nennt PS4-Spiele, deren Trophäen nicht mehr auf der PS5 sind (Anzahl: %d).", "It lists PS4 games whose trophies are no longer on the PS5 (count: %d)."), verwaist),
                          " ", T("Hast du sie gesichert, kannst du sie auch nach dem Reparieren noch zurückholen.", "If you backed them up, you can still restore them after the repair."));
    t = VERB(AR, t, "\n\n", T("PS5 Cleanup kann die Übersicht neu schreiben, genau mit den PS4-Spielen, deren Trophäen da sind. Die Trophäen selbst werden dabei nicht verändert.",
                             "PS5 Cleanup can rewrite the overview with exactly the PS4 games whose trophies are there. The trophies themselves are not changed."));
    if (!frage_wahl_neutral(a, t, T("PS4-Trophäen reparieren?", "Repair PS4 trophies?"), T("So lassen", "Leave as is"), T("Reparieren", "Repair"))) return;
    if (KN->simulation) { melden(a, T("PS4-Trophäen reparieren?", "Repair PS4 trophies?"), true, T("SIMULATION – die Übersicht würde neu geschrieben, es wurde nichts verändert.", "SIMULATION – the overview would be rewritten, nothing was changed.")); return; }
    int ok = 0; const char *gr = "";
    for (int i = 0; i < kaputt.n; i++) {
        const antwort r = bef(a, BEF_PS4TR_ABGLEICH, VERB(AR, kaputt.e[i], " alles -"));
        int v = 0, f = 0, u = 0, x = 0, w = 0; const antwort n = r.code == 200 ? bef(a, BEF_PS4TR_LAGE_FRAGE, kaputt.e[i]) : r;   /* nachsehen, nicht nur glauben */
        const bool heil = n.code == 200 && n.text && sscanf(n.text, "200 %d %d %d %d %d", &v, &f, &u, &x, &w) >= 3 && !v && !f && !u && !x && !w;
        logz(a, VERB(AR, TP("PS4-Trophäen: Reparatur für Konto ", "PS4 trophies: repair for account "), kaputt.e[i], heil ? TP(" gelungen (", " succeeded (") : TP(" nicht gelungen (", " failed ("), r.text ? r.text : "", ")"));
        if (heil) ok++; else gr = r.code == 200 ? T("Die Trophäen eines Spiels sind nicht lesbar.", "The trophies of a game are not readable.") : r.text && strlen(r.text) > 4 ? r.text + 4 : "";
    }
    if (ok == kaputt.n) melden(a, T("PS4-Trophäen repariert", "PS4 trophies repaired"), true, T("Die Übersicht passt wieder zu deinen Trophäen.", "The overview matches your trophies again."));
    else if (ok) melden(a, T("PS4-Trophäen teilweise repariert", "PS4 trophies partly repaired"), false,   /* Prüfung 820 P3-2 */
                        VERB(AR, a_fmt(AR, T("Bei %d von %d Konten passt die Übersicht wieder.", "The overview matches again for %d of %d accounts."), ok, kaputt.n), gr[0] ? "\n" : "", gr, "\n", T("Deine Trophäen wurden nicht verändert.", "Your trophies were not changed.")));
    else melden(a, T("PS4-Trophäen nicht repariert", "PS4 trophies not repaired"), false, VERB(AR, gr, "\n", T("Deine Trophäen wurden nicht verändert.", "Your trophies were not changed.")));
}
