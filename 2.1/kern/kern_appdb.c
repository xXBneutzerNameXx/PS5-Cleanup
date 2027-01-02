/* PS5 Cleanup - Datenbank-Übersicht: wie Sonys Titel-Liste (app.db) zu dem passt, was auf der Konsole liegt
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * NEU 1.0.10 (da_Chris86 10.11.2026 17:14/17:30, doku/ANALYSE_1.0.10.md Punkt 1 und PLAN_1.0.10_DATENBANK_ERKENNUNG.md Abschnitt 7):
 * Meldungen wie #3 (FW 9.00, 22 Fehler "ohne Code") zeigen nicht, was in Sonys Liste steht. Darum nach jeder Suche je Titel aus app.db
 * eine Einordnung ins Protokoll und als Zähler in die Rückmeldung. NUR LESEN - hier wird nichts verändert und nichts entschieden, was
 * gelöscht wird. Sony wird nur gefragt, ob es den Titel führt (sceAppInstUtilAppExists, wie beim PS4-Inventar).
 *
 * Einordnung (Reihenfolge = Vorrang):
 *   s  System (NPXS..., uninstallable 0) - nur gezählt
 *   p  Platzhalter: contentLocation 0 = nicht installiert (Download, gekauft, Spielebibliothek) - Sony verwaltet ihn. Ein fehlender
 *      Ordner ist hier normal (Beleg: PPSA01650 auf da_Chris86s PS5, Download mit download0.dat, 10.11.2026)
 *      NEU 2.0: eine gefundene Installation (i) geht vor - Sony führt auch installierte Spiele mit contentLocation 0 (.24, FW 14.42)
 *   i  installiert: PS5 Cleanup hat die Installation gefunden (bis 12.11.2026 auch: "Sony führt den Titel" - siehe k)
 *   x  auf erweitertem Speicher (hddLocation / externalHddAppStatus nicht 0), aber kein solches Laufwerk angeschlossen
 *   w  widersprüchlich: dieselbe Spielgruppe (localConceptId) gehört noch anderen Titeln
 *   v  ohne Installation: Sony führt ihn nicht, keine Installation gefunden, Speicher erreichbar - nur noch ein Eintrag in Sonys Liste
 *      (Kandidat für die spätere Austragung - die gibt es hier NICHT)
 *   k  Kachel ohne Dateien (NEU 1.0.10, da_Chris86 12.11.2026 20:06, TabShifter TBSH00001): Sony führt den Titel noch (Kachel im Menü),
 *      app.db sagt "installiert, interne SSD", auf keinem Speicher liegt etwas dazu. Bis dahin zählte "Sony führt den Titel" allein als
 *      installiert - so stand TBSH00001 (Ordner weg, Kachel im Menü) im Protokoll vom 12.11.2026 19:42 unter "installiert 20" und wurde nicht
 *      angeboten. Ob sie angeboten wird, entscheidet die Suche mit weiteren Belegen (kern_suche.c kachel_ohne_dateien).
 *   u  unklar: Sony ließ sich nicht fragen, Angaben fehlen oder unbekannter Speicherort-Wert
 */
#include "kern.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define A (k->a)

/* Wert eines Kürzels aus "u=..;l=..;...;n=Name" ("n" ist immer das letzte und darf ';' enthalten). "" = fehlt */
static const char *wert_von(arena *a, const char *w, char kz)
{
    if (!w) return "";
    if (kz == 'n') { const char *p = strstr(w, ";n="); return p ? p + 3 : !strncmp(w, "n=", 2) ? w + 2 : ""; }
    for (const char *p = w; *p; ) {
        if (p[0] == kz && p[1] == '=') { const char *e = strchr(p + 2, ';'); return e ? a_kopie_n(a, p + 2, (size_t)(e - p - 2)) : a_kopie(a, p + 2); }
        if (p[0] == 'n' && p[1] == '=') break;
        const char *e = strchr(p, ';'); if (!e) break; p = e + 1;
    }
    return "";
}
static bool null_wert(const char *v) { return !strcmp(v, "0"); }
static bool bekannt(const char *v) { return v[0] && strcmp(v, "?") != 0; }

static const char *name_aus(kern *k, const char *w)   /* "n=" eines Werts; "" = keiner, zu lang oder mit Steuerzeichen */
{
    if (!w) return "";
    const char *n = wert_von(A, w, 'n');
    size_t l = strlen(n);
    if (l == 0 || l > 300) return "";
    for (const unsigned char *p = (const unsigned char *)n; *p; p++) if (*p < 0x20 || *p == 0x7F) return "";
    return n;
}
const char *kern_appdb_name(kern *k, const char *id)
{
    if (!k || !id || !id[0]) return "";
    return name_aus(k, mt_hole(&k->APPDB, id));
}
/* NEU 2.1 (F-081 und Meldung #3646 "RebelSettings"): Sonys Bibliothek (app.db tbl_iconinfo) führt auch Titel, die längst deinstalliert sind - mit
 * ihrem richtigen Namen */
const char *kern_bibliothek_name(kern *k, const char *id) { return k && id && id[0] ? name_aus(k, mt_hole(&k->BIBLIOTHEK, id)) : ""; }
int kern_bibliothek_stand(kern *k, const char *id)
{
    const char *w = k && id && id[0] ? mt_hole(&k->BIBLIOTHEK, id) : NULL;
    return !w || strncmp(w, "i=", 2) ? -1 : w[2] == '1' ? 1 : w[2] == '0' ? 0 : -1;
}
/* NEU 2.0 (Test .102 FW 14.23, 24.12.2026: GTA VI wurde gerade installiert - contentStatus 1, Download-Auftrag offen, noch nichts übertragen -,
 * PS5 Cleanup zeigte seine 205,9 GB Installationsdaten (PlayGo) und die Kachel-Daten grün als "Reste – Spiel nicht mehr installiert"):
 * contentStatus in app.db war bei allen installierten Titeln 0 (geprüft auf 12.00, 13.60, 14.23). Nicht 0 = Sony arbeitet gerade an dem Titel.
 * Fehlt die Spalte (andere Firmware, "?"), gilt nichts davon - es bleibt wie bisher. */
bool kern_appdb_installation_laeuft(kern *k, const char *id)
{
    if (!k || !id || !id[0] || !strncmp(id, "NPXS", 4)) return false;
    const char *w = mt_hole(&k->APPDB, id);
    if (!w) return false;
    const char *s = wert_von(A, w, 's');
    return bekannt(s) && !null_wert(s);
}
char kern_appdb_einordnen(arena *a, const char *id, const char *w, int sony, bool installiert, bool ext_da, const char **text)
{
    const char *u = wert_von(a, w, 'u'), *l = wert_von(a, w, 'l'), *h = wert_von(a, w, 'h'), *x = wert_von(a, w, 'x'), *g = wert_von(a, w, 'g');
    *text = "";
    if ((id && !strncmp(id, "NPXS", 4)) || null_wert(u)) { *text = T("System", "system"); return 's'; }
    /* NEU 2.0 (Arbeitsplan Punkt 9 h, Original-.24 FW 14.42): GT7, Forza Horizon 5, F1 25 und GTA VI waren installiert, app.db führte
     * sie aber mit contentLocation 0 - das Protokoll zählte "installiert 3, Platzhalter 4". contentLocation 0 heißt also nicht immer
     * "nicht installiert". Hat PS5 Cleanup die Installation gefunden, gilt sie zuerst (wie bei allen anderen Werten). */
    if (installiert) { *text = T("installiert", "installed"); return 'i'; }
    if (null_wert(l)) { *text = T("nicht installiert – Sonys Platzhalter (Download, Kauf oder Spielebibliothek), verwaltet Sony selbst",
                                  "not installed – Sony's placeholder (download, purchase or game library), managed by Sony"); return 'p'; }
    bool ext = (bekannt(h) && !null_wert(h)) || (bekannt(x) && !null_wert(x));
    if (ext && !ext_da) { *text = T("auf erweitertem Speicher eingetragen – kein solches Laufwerk angeschlossen, bleibt unangetastet",
                                    "registered on extended storage – no such drive connected, left untouched"); return 'x'; }
    /* NEU 1.7 (PS5-Härtetest 08.12.2026, Testkacheln K6 A/B mit geteilter Spielgruppe: PS5 Cleanup zeigte sie gar nicht an): führt Sony den
     * Titel noch (Kachel im Menü), gilt er wie jede Kachel ohne Dateien (k) - entfernt wird sie zuerst über Sonys Deinstallation, die die
     * geteilte Gruppe selbst regelt; Sonys Datenbank selbst fasst PS5 Cleanup bei geteilter Gruppe weiter nicht an (kz_austragen). Nur ohne
     * Sony (nicht geführt oder nicht fragbar) bleibt es bei "widersprüchlich". */
    if (bekannt(g) && !null_wert(g) && sony != 1) { *text = a_fmt(a, T("widersprüchlich – die Spielgruppe gehört noch %s anderen Titel(n)", "contradictory – the game group also belongs to %s other title(s)"), g); return 'w'; }
    if (!bekannt(u) || !bekannt(l)) { *text = T("unklar – Angaben in app.db unvollständig", "unclear – entries in app.db incomplete"); return 'u'; }
    /* ohne Angabe zum Speicherort (ältere Firmware ohne diese Spalten) lässt sich ein externer Titel nicht ausschließen */
    if (!bekannt(h) || !bekannt(x)) { *text = T("unklar – app.db nennt den Speicherort nicht (vielleicht auf erweitertem Speicher)", "unclear – app.db does not name the storage (maybe on extended storage)"); return 'u'; }
    if (strcmp(l, "2") != 0 && !ext) { *text = a_fmt(a, T("unklar – unbekannter Speicherort-Wert %s", "unclear – unknown storage value %s"), l); return 'u'; }
    if (sony == 0) { *text = T("ohne Installation – Sony führt den Titel nicht mehr, nur noch ein Eintrag in Sonys Liste",
                               "without installation – Sony no longer lists the title, only an entry in Sony's list is left"); return 'v'; }
    if (sony == 1 && ext) { *text = T("installiert", "installed"); return 'i'; }   /* Codex-Prüfung 169 (6): erweiterter Speicher - wie bis 12.11.2026 */
    if (sony == 1) { *text = T("Kachel ohne Dateien – Sony führt den Titel (Kachel im Menü), auf keinem Speicher liegt etwas dazu",
                               "tile without files – Sony lists the title (tile in the menu), nothing for it is on any storage"); return 'k'; }
    *text = T("unklar – Sony ließ sich nicht fragen, keine Installation gefunden", "unclear – Sony could not be asked, no installation found");
    return 'u';
}

/* Prüfung 741 (P3-1): liegt zu der Kennung nur ein leerer interner Spielordner (keine Kopie auf M.2/USB)? Dann ist das keine gefundene Installation */
static bool nur_leerer_ordner(kern *k, const char *id)
{
    volatile bool leer = false;
    VERSUCHE {
        leer = s_namen(k->S, VERB(A, "/user/app/", id), true).n == 0
               && !s_existiert(k->S, VERB(A, M2 "/user/app/", id)) && !s_existiert(k->S, VERB(A, USB_ERW "/user/app/", id));
    }
    FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); leer = false; } ENDE_VERSUCHE;
    return leer;
}
void kern_appdb_uebersicht(kern *k)
{
    k->APPDB_ZEILEN = (sliste){0}; k->APPDB_RM[0] = 0;
    if (k->APPDB.n == 0) return;
    volatile bool ext_da = false;
    VERSUCHE { ext_da = s_existiert(k->S, M2 "/user") || s_existiert(k->S, USB_ERW "/user"); }
    FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ext_da = false; } ENDE_VERSUCHE;
    static const char REIHE[] = "ipxwvkus";
    int anz[8] = { 0 };
    k->APPDB_KACHEL = mt_neu(true);
    sliste zeilen = {0};
    SP_PROTOKOLL = true;   /* NEU 1.7: nur fürs Protokoll (nie übersetzt); ein Abbruch setzt es in ablauf_suchen zurück */
    for (int i = 0; i < k->APPDB.n; i++) {
        const char *id = k->APPDB.e[i].k, *w = k->APPDB.e[i].v;
        bool inst = mt_hat(&k->INSTALLIERT, id);
        if (inst && null_wert(wert_von(A, w, 'l')) && nur_leerer_ordner(k, id)) inst = false;   /* Prüfung 741 (P3-1): wie bis 2.0 Platzhalter */
        for (int j = 0; !inst && j < k->PS4.n; j++) { const ps4_spiel *s = k->PS4.e[j]; if (!strcmp(s->id, id) && kern_ps4_installiert(s)) inst = true; }
        int sony = -1;
        /* nur fragen, wenn es etwas entscheidet: System, Platzhalter und gefundene Installationen brauchen Sony nicht */
        const char *tx;
        char vor = kern_appdb_einordnen(A, id, w, -1, inst, ext_da, &tx);
        if ((vor == 'u' || vor == 'w') && kern_ps4_sony_eingetragen) sony = kern_ps4_sony_eingetragen(id);   /* 1.7: auch bei geteilter Gruppe fragen (K6) */
        char e = sony == -1 ? vor : kern_appdb_einordnen(A, id, w, sony, inst, ext_da, &tx);
        const char *r = strchr(REIHE, e); if (r) anz[r - REIHE]++;
        if (e == 'k') mt_setze(A, &k->APPDB_KACHEL, id, (void *)1);
        if (e != 's' && kern_appdb_installation_laeuft(k, id)) {   /* NEU 2.0: auch Platzhalter - eine laufende Installation steht immer im Protokoll */
            const char *n = wert_von(A, w, 'n');
            sl_add(A, &zeilen, VERB(A, "   ", id, n[0] ? VERB(A, "  ", n) : "", " – ", T("Installation läuft (Sony installiert bzw. lädt gerade) – seine Daten bleiben unangetastet",
                                                                                          "installation in progress (Sony is installing or downloading) – its data is left untouched")));
            continue;
        }
        if (e == 's' || e == 'i' || e == 'p') continue;   /* 1.4 (da_Chris86 25.11.2026: "was ergibt es für einen Sinn? Platzhalter"): Sonys Platzhalter nur zählen */
        const char *n = wert_von(A, w, 'n');
        sl_add(A, &zeilen, VERB(A, "   ", id, n[0] ? VERB(A, "  ", n) : "", " – ", tx));
    }
    int ges = 0; for (int i = 0; i < 8; i++) ges += anz[i];
    sl_add(A, &k->APPDB_ZEILEN, a_fmt(A, T("Sonys Titel-Liste (app.db, nur gelesen): %d Titel – installiert %d, Platzhalter %d, Laufwerk fehlt %d, widersprüchlich %d, ohne Installation %d, Kachel ohne Dateien %d, unklar %d, System %d",
                                          "Sony's title list (app.db, read only): %d titles – installed %d, placeholder %d, drive missing %d, contradictory %d, without installation %d, tile without files %d, unclear %d, system %d"),
                                      ges, anz[0], anz[1], anz[2], anz[3], anz[4], anz[5], anz[6], anz[7]));
    for (int i = 0; i < zeilen.n; i++) sl_add(A, &k->APPDB_ZEILEN, zeilen.e[i]);
    SP_PROTOKOLL = false;
    /* Rückmeldung wie bisher "i.p.x.w.v.u" (der Empfänger kennt nur diese Kürzel): "Kachel ohne Dateien" zählt dort bei v (nur noch Sonys Eintrag) */
    static const char RM[] = "ipxwvu";
    int rm[6] = { anz[0], anz[1], anz[2], anz[3], anz[4] + anz[5], anz[6] };
    size_t l = 0;
    for (int i = 0; i < 6; i++) if (rm[i] || i == 0) l += (size_t)snprintf(k->APPDB_RM + l, sizeof k->APPDB_RM - l, "%s%c%d", l ? "." : "", RM[i], rm[i] > 9999 ? 9999 : rm[i]);
}
