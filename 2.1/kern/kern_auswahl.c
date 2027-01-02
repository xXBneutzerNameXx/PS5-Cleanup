/* PS5 Cleanup - gemeinsamer C-Kern
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * kern_auswahl.c - Auswahl, 1:1 aus Ausfuehren.cs (1.0.5):
 * Anzahl, AnzahlKomplett, Gewaehlt, HatPakete, SmZuruecksetzen, WaehleKomplett,
 * SM_MIT/SM_OHNE, SmGewaehlt, SetzeSmSpieldateien, M2Gewaehlt, GroessenZuruecksetzen.
 */
#include "kern.h"
#include <stdio.h>
#include <strings.h>   /* NEU 1.9: strncasecmp */

#define A (k->a)
#define FUER_ALLE(f) for (int _i = 0; _i < k->Funde.n; _i++) for (eintrag *f = k->Funde.e[_i]; f; f = NULL)

int kern_anzahl(kern *k, int kat) { int n = 0; FUER_ALLE(f) if (f->Kat == kat) n++; return n; }
int kern_anzahl_komplett(kern *k, int kat) { int n = 0; FUER_ALLE(f) if (f->Kat == kat && !f->Gesperrt && !f->Paket && !f->NurEinzeln && !f->SmDatei) n++; return n; }
/* NEU 1.0.7: die Zeile "Spieldatei" eines ShadowMount-Spiels wird nie selbst gelöscht - die Kachel nimmt die Datei mit (kern_sm_nach_auswahl) */
pliste kern_gewaehlt(kern *k) { pliste l = {0}; FUER_ALLE(f) if (f->Wahl && !f->SmDatei) pl_add(A, &l, f); return l; }

/* ShadowMount-Spiele (Bereich 1) auf "wie gefunden" zurücksetzen */
void kern_sm_zuruecksetzen(kern *k)
{
    FUER_ALLE(f) if (f->Quelle[0]) { f->Pfade = sl_kopie(A, &f->PfadeBasis); f->Text = f->TextBasis; }
}

const char *kern_sm_mit(void) { return T(" - Spiel + Kachel", " - game + tile"); }
const char *kern_sm_ohne(void) { return T(" - nur Kachel, Spiel bleibt", " - tile only, game stays"); }
/* (bis 27.10.2026 benutzt, seit 1.0.6 ohne Bereich 7) */

static sliste quelle_davor(kern *k, eintrag *f)
{
    sliste l = {0}; sl_add(A, &l, f->Quelle); sl_add_alle(A, &l, &f->PfadeBasis);
    /* NEU 1.1 (Anforderungen 27.10.2026): bei "Spiel + Kachel" geht auch der App-Datenspeicher mit ("nur Kachel": er bleibt) */
    htreffer t = f->PfadeBasis.n > 0 ? h_mt(A, f->PfadeBasis.e[0], "^/user/app/([^/]+)$") : (htreffer){0};
    const char *ad = t.ok ? kern_app_daten(k, t.gr[1]) : NULL;
    if (ad && !h_hat(&l, ad)) sl_add(A, &l, ad);
    for (int i = 0; i < f->QuelleMit.n; i++) if (!h_hat(&l, f->QuelleMit.e[i])) sl_add(A, &l, f->QuelleMit.e[i]);   /* NEU 1.9 (Prüfung 719 P2-2): Fake-Lizenz */
    return l;
}

/* Codex 617 (P1): ist die eigene Zeile der Spieldatei gesperrt (z. B. Backport eines installierten Spiels als ShadowMount-Quelle), geht die
 * Spieldatei auch nicht über ihre Kachel mit - weder bei "Alles bereinigen" noch in dessen Vorschau */
static bool sm_quelle_gesperrt(kern *k, const eintrag *f)
{
    for (int i = 0; i < k->Funde.n; i++) { const eintrag *d = k->Funde.e[i]; if (d->SmDatei && d->SmKachel == f && d->Gesperrt) return true; }
    return false;
}
/* NEU 1.0.6: Liegen die Daten eines Eintrags auf einem Speicher, der mit geleert wird? (ShadowMount: die Kachel liegt intern) */
static bool ort_dabei(int ort, bool m2, bool usb) { return ort == ORT_INTERN || (ort == ORT_M2 && m2) || (ort == ORT_ERW && usb); }
static int daten_ort(const eintrag *f) { return f->Quelle[0] ? ORT_INTERN : f->Ort; }

/* NEU 1.0.7 (PS5-Test 03.11.2026, da_Chris86: "bei der vollständigen Bereinigung fehlt die Hälfte"): eine Regel für Auswahl und Anzeige -
 * das erste Fenster der vollständigen Bereinigung zählt mit kern_komplett_dabei genau das, was kern_waehle_komplett nimmt.
 * Trophäen-Listen noch installierter Spiele (Paket) hängen daran, ob irgendwo ein Spiel bleibt - die zählt kern_komplett_pakete. */
/* NEU 1.3 (PS5-Test 21.11.2026: "Jailbreak: 1" = YouTube - Web-Zwischenspeicher; da_Chris86: "bei vollständiger Bereinigung sollen alle Jailbreaks
 * weiterhin da sein"): nichts aus dem Bereich Jailbreak (7) - auch Teile, die einzeln gehen dürfen, gehen nur einzeln */
/* NEU 1.3 (da_Chris86 22.11.2026 08:27/08:29, PS5-Test "Alles bereinigen": "liegen geblieben muss auch weg - was ist unser Prinzip dieses
 * Tools?"): die vollständige Bereinigung macht die Konsole so leer wie möglich - es bleiben nur der Bereich Jailbreak (7), Gesperrtes,
 * Nur-einzeln (Jailbreak, USB-Stick) und behaltene Speicher. Bis hier ließ sie vermutete Ordner (Erkannt), Sicherungskopien von Sonys
 * Datenbank (kern_db_sicherung) und Ordner mit unklarem Inhalt liegen (Entscheidungen 14.11. und 21.11.2026, damit aufgehoben). Der
 * Block-Haken und "ganzen Bereich wählen" lassen sie weiter aus (nur einzeln). */
static bool komplett_basis(const eintrag *f, bool m2, bool usb) { return !f->Gesperrt && !f->Paket && !f->NurEinzeln && f->Kat != 7 && ort_dabei(daten_ort(f), m2, usb); }
/* NEU 1.8 (Trockenlauf auf da_Chris86s PS5 10.12.2026: nach "Alles bereinigen" wäre der Backport von GTA VI liegen geblieben, obwohl das
 * Spiel mitging; da_Chris86: "Bei alles löschen wird alles gelöscht, bis auf Konto, Laufwerk, Lizenzen und was wir sonst noch ausgemacht
 * haben" - "als ob ich bei Steam ein Spiel lösche, Steam sagt, es ist weg, aber trotzdem noch da ist"): ein Backport ist nur gesperrt, solange
 * sein Spiel bleibt (backports_sperren). Er geht mit, wenn das Spiel ganz weggeht - beim einzelnen Löschen wie bei "Alles bereinigen".
 * Prüfung 654: "ganz weg" heißt - jeder Eintrag, der Daten des Spiels hält (Kachel bzw. Spiel, Spiel-Ordner /user/app/<ID> intern, M.2,
 * erweiterter Speicher, Spieldatei-Zeile seiner Kachel), geht mit; jede Spieldatei bzw. jeder entpackte Spielordner, den die Suche dem
 * Spiel zugeordnet hat (SPIEL_DA, auch ohne Kennung im Namen), liegt in einem Eintrag, der mitgeht. Eine ShadowMount-Kachel, deren Spiel
 * gerade nicht erreichbar oder unklar ist (nur die Kachel geht), hält den Backport (nur die tote Kachel nicht). Ist das Spiel installiert,
 * aber kein Eintrag hält seinen Spiel-Ordner: er bleibt. komplett = so, wie die vollständige Bereinigung wählt, sonst = was gewählt ist. */
static bool pfad_unter(const char *p, const char *o)
{
    size_t n = strlen(o);
    return n > 0 && !strncmp(p, o, n) && (p[n] == 0 || p[n] == '/');
}
static bool bp_geht(kern *k, const eintrag *s, bool komplett, bool m2, bool usb)
{
    return komplett ? komplett_basis(s, m2, usb) : (s->Wahl && !s->Gesperrt);
}
static bool bp_haelt_spiel(kern *k, const eintrag *s, const char *id, const char *ord[3], const sliste *da)
{
    if (s->KachelId && !s->SmDatei && txt_gleich_ci(s->KachelId, id) && (!s->Teil || ist_teil(s, "Spiel"))) return true;
    if (s->SmDatei && s->SmKachel && s->SmKachel->KachelId && txt_gleich_ci(s->SmKachel->KachelId, id)) return true;
    for (int j = 0; j < s->PfadeBasis.n; j++) {
        const char *p = s->PfadeBasis.e[j];
        for (int o = 0; o < 3; o++) if (pfad_unter(p, ord[o]) || pfad_unter(ord[o], p)) return true;
        for (int d = 0; da && d < da->n; d++) if (pfad_unter(p, da->e[d]) || pfad_unter(da->e[d], p)) return true;
    }
    return false;
}
bool kern_bp_gehoert(kern *k, const eintrag *s, const char *id)
{
    char o0[64], o1[64], o2[64]; snprintf(o0, sizeof o0, "/user/app/%s", id); snprintf(o1, sizeof o1, M2 "/user/app/%s", id); snprintf(o2, sizeof o2, USB_ERW "/user/app/%s", id);
    const char *ord[3] = { o0, o1, o2 };
    return !s->BackportId && bp_haelt_spiel(k, s, id, ord, mt_hole(&k->SPIEL_DA, id));
}
bool kern_bp_spiel_weg(kern *k, const eintrag *f, bool komplett, bool m2, bool usb)
{
    if (!f->BackportId) return false;
    const char *id = f->BackportId;
    char o0[64], o1[64], o2[64];   /* Prüfung 655 N4: feste Puffer - die Vorschau ruft das zweimal je 500 ms auf */
    snprintf(o0, sizeof o0, "/user/app/%s", id); snprintf(o1, sizeof o1, M2 "/user/app/%s", id); snprintf(o2, sizeof o2, USB_ERW "/user/app/%s", id);
    const char *ord[3] = { o0, o1, o2 };
    const sliste *da = mt_hole(&k->SPIEL_DA, id);
    bool gefunden = false, ordner = false;
    FUER_ALLE(s) {
        if (s == f || s->BackportId || !bp_haelt_spiel(k, s, id, ord, da)) continue;
        gefunden = true;
        if (!bp_geht(k, s, komplett, m2, usb)) return false;
        /* Prüfung 654 B1: ShadowMount-Kachel ohne erreichbares Spiel ("nur die Kachel") - das Spiel ist vielleicht noch da */
        if ((s->Art == ART_SM_KACHEL || s->Art == ART_SM_TOT || s->Art == ART_JAILBREAK) && !(s->Quelle && s->Quelle[0]) && !s->SmTipp) return false;   /* Prüfung 655 N2: auch Bereich Jailbreak */
        for (int j = 0; j < s->PfadeBasis.n; j++) for (int o = 0; o < 3; o++) if (pfad_unter(s->PfadeBasis.e[j], ord[o]) || pfad_unter(ord[o], s->PfadeBasis.e[j])) ordner = true;
    }
    /* Prüfung 654 B2: jede Spieldatei des Spiels liegt in einem Eintrag, der mitgeht */
    for (int d = 0; da && d < da->n; d++) {
        bool gedeckt = false;
        FUER_ALLE(s) {
            if (s->BackportId || !bp_geht(k, s, komplett, m2, usb)) continue;
            for (int j = 0; j < s->PfadeBasis.n && !gedeckt; j++) if (pfad_unter(da->e[d], s->PfadeBasis.e[j])) gedeckt = true;
            if (gedeckt) break;
        }
        if (!gedeckt) return false;
        gefunden = true;
    }
    if (mt_hat(&k->INSTALLIERT, id) && !ordner) return false;   /* installiert, aber kein Eintrag hält den Spiel-Ordner */
    return gefunden;
}
void kern_bp_zuruck(kern *k) { FUER_ALLE(f) if (f->BpMit) { f->Gesperrt = true; f->BpMit = false; f->Wahl = false; } }
/* Backports freigeben und mitwählen, deren Spiel mit dem Gewählten ganz weggeht - nie auf dem USB-Stick, nie im Bereich Jailbreak und nie auf
 * einem Speicher, den die vollständige Bereinigung behält (PL_BEHALTEN). Aufruf am Ende von kern_abhaengige_mitnehmen und kern_waehle_komplett. */
void kern_bp_freigeben(kern *k)
{
    kern_bp_zuruck(k);
    FUER_ALLE(f) {
        if (!f->BackportId || f->BpBleibt || !f->Gesperrt || f->SmDatei || f->NurEinzeln || f->Kat == 7 || f->Ort == ORT_USB_LAUFWERK) continue;
        if (f->Ort >= 0 && f->Ort < 31 && (k->PL_BEHALTEN & (1 << f->Ort))) continue;
        if (!kern_bp_spiel_weg(k, f, false, false, false)) continue;
        f->Gesperrt = false; f->BpMit = true; f->Wahl = true;
    }
}
/* Prüfung 654 B4: vor dem Löschen eines freigegebenen Backports nachsehen, ob sein Spiel wirklich weg ist (Spiel-Ordner und Spieldateien) */
bool kern_bp_spiel_noch_da(kern *k, const eintrag *f)
{
    if (!f->BackportId || k->simulation) return false;
    const char *id = f->BackportId;
    char o0[64], o1[64], o2[64];
    snprintf(o0, sizeof o0, "/user/app/%s", id); snprintf(o1, sizeof o1, M2 "/user/app/%s", id); snprintf(o2, sizeof o2, USB_ERW "/user/app/%s", id);
    const char *ord[3] = { o0, o1, o2 };
    const sliste *da = mt_hole(&k->SPIEL_DA, id);
    sliste p = {0};
    for (int o = 0; o < 3; o++) sl_add(A, &p, ord[o]);
    for (int d = 0; da && d < da->n; d++) sl_add(A, &p, da->e[d]);
    /* Prüfung 655 N1: dazu alle Pfade und die Spieldatei (Quelle) jedes Eintrags, der das Spiel hält - scheitert die Spieldatei, bleibt er */
    FUER_ALLE(s) {
        if (s == f || s->BackportId || !bp_haelt_spiel(k, s, id, ord, da)) continue;
        for (int j = 0; j < s->PfadeBasis.n; j++) sl_add(A, &p, s->PfadeBasis.e[j]);
        if (s->Quelle && s->Quelle[0] == '/') sl_add(A, &p, s->Quelle);
    }
    for (int i = 0; i < p.n; i++) {
        volatile bool ja = false;
        VERSUCHE { ja = s_existiert(k->S, p.e[i]); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ja = true; } ENDE_VERSUCHE;
        if (ja) return true;
    }
    return false;
}
/* NEU 1.9 (Befund PS4-Trophäen 15.12.2026, doku/BEFUND_PS4_TROPHAEEN_2026-12-15.md): PS4-Trophäen eines Kontos gehen nur zusammen -
 * Fortschritt aller PS4-Spiele und der Gesamtzähler (Teile), dazu die Listen dieser Spiele (gesperrt, Ps4TrListe) - eine Liste erst, wenn
 * die Teile aller Konten mit Fortschritt für ihr Spiel mitgehen (Ps4TrKonten). Belegt auf der Testkonsole: fehlt ein Teil, zeigt die PS5 "Laden nicht möglich"; alle zusammen gelöscht legt die
 * PS5 beim nächsten PS4-Spiel alles sauber neu an. Ein Teil gewählt -> alle Teile des Kontos; sind alle gewählt, gehen die Listen mit. */
static bool ps4tr_teil(const eintrag *f) { return f->Ps4TrKonto && !f->Ps4TrListe; }
/* NEU 1.9 (.102 20.12.2026): Fortschritt eines PS5-Spiels mit dieser Listen-Nummer (jedes Konto, auch die Kopie "<Liste>_BK") */
static bool ps5tr_fortschritt(const eintrag *s, const char *nr)
{
    if (!nr || s->Ps5TrListe || s->Kat != 3) return false;
    for (int i = 0; i < s->PfadeBasis.n; i++) {
        const char *d = strstr(s->PfadeBasis.e[i], "/trophy2/nobackup/data/");
        if (d && !strncasecmp(d + strlen("/trophy2/nobackup/data/"), nr, strlen(nr))) return true;
    }
    return false;
}
/* geht der ganze Fortschritt dieser Liste mit? (komplett: in der vollständigen Bereinigung, sonst: alles angehakt) */
static bool komplett_basis(const eintrag *f, bool m2, bool usb);
static bool ps5tr_liste_mit(kern *k, const eintrag *f, bool komplett, bool m2, bool usb)
{
    bool einer = false;
    FUER_ALLE(s) if (ps5tr_fortschritt(s, f->Ps5TrListe)) { if (komplett ? !komplett_basis(s, m2, usb) : (!s->Wahl || s->Gesperrt)) return false; einer = true; }
    return einer;
}
static void ps4tr_sperren(kern *k) { FUER_ALLE(f) if (f->Ps4TrMit) { f->Gesperrt = true; f->Ps4TrMit = false; f->Wahl = false; } }
/* ganz zurück (alles abwählen, Beginn der vollständigen Bereinigung): auch die Freigabe der Listen installierter Spiele vergessen */
void kern_ps4tr_zuruck(kern *k) { ps4tr_sperren(k); FUER_ALLE(f) f->Ps4TrPaket = false; k->PS5TR_PAKET_BLEIBT = false; }
/* alle Teile dieses Kontos gewählt (und mindestens einer da)? */
static bool ps4tr_ganz(kern *k, const char *konto)
{
    bool einer = false;
    FUER_ALLE(s) {
        if (!ps4tr_teil(s) || strcmp(s->Ps4TrKonto, konto) != 0) continue;
        if (!s->Wahl) return false;
        einer = true;
    }
    return einer;
}
/* NEU 1.9 (16.12.2026): Teil, der nur mit dem ganzen Konto geht - der Gesamtzähler und Fortschritt, der nicht einzeln geht (Ps4TrSpiel NULL) */
static bool ps4tr_buendel_teil(const eintrag *f) { return ps4tr_teil(f) && !f->Ps4TrSpiel; }
bool kern_ps4tr_buendel(kern *k, const char *konto)
{
    FUER_ALLE(s) if (ps4tr_buendel_teil(s) && s->Wahl && !strcmp(s->Ps4TrKonto, konto)) return true;
    return false;
}
/* Listen-Nummer einer Liste (/user/trophy/conf/<NPWR>), NULL = keine */
static const char *ps4tr_liste_npwr(kern *k, const eintrag *f)
{
    for (int j = 0; j < f->PfadeBasis.n; j++) { htreffer m = h_mt(A, f->PfadeBasis.e[j], "(?i)^/user/trophy/conf/(NPWR\\d{5}_\\d{2})$"); if (m.ok) return m.gr[1]; }
    return NULL;
}
/* alle Konten dieser Liste ganz gewählt - oder (NEU 1.9, einzeln) bei jedem Konto der Fortschritt genau dieses Spiels? */
static bool ps4tr_liste_ganz(kern *k, const eintrag *f)
{
    if (f->Ps4TrKonten.n == 0) return false;
    const char *nr = ps4tr_liste_npwr(k, f);
    for (int j = 0; j < f->Ps4TrKonten.n; j++) {
        const char *ko = f->Ps4TrKonten.e[j];
        if (ps4tr_ganz(k, ko)) continue;
        bool spiel = false;
        if (nr) FUER_ALLE(s) if (ps4tr_teil(s) && s->Ps4TrSpiel && s->Wahl && !strcmp(s->Ps4TrKonto, ko) && txt_gleich_ci(s->Ps4TrSpiel, nr)) spiel = true;
        if (!spiel) return false;
    }
    return true;
}
/* pakete: auch die Listen noch installierter Spiele (Paket) freigeben - nur die vollständige Bereinigung, wenn auf keinem behaltenen Speicher
 * ein Spiel bleibt (wie dort alle Listen installierter Spiele). Sonst bleibt so eine Liste: ohne Fortschritt ist sie wie bei einem Spiel,
 * das noch nie gestartet wurde, und die PS5 braucht sie für das installierte Spiel. */
static void ps4tr_mit(kern *k, bool pakete)
{
    ps4tr_sperren(k);
    /* NEU 1.9 (16.12.2026): sind alle einzeln löschbaren Spiele eines Kontos gewählt, geht das Konto ganz (mit dem Gesamtzähler) - das letzte
     * PS4-Spiel lässt sich nicht aus der Liste austragen (kern_trpuser_austragen), ganz gelöscht legt die PS5 alles neu an (Befund T3) */
    FUER_ALLE(f) {
        if (!ps4tr_teil(f) || !f->Ps4TrSpiel || !f->Wahl) continue;
        bool alle = true;
        FUER_ALLE(s) if (ps4tr_teil(s) && s->Ps4TrSpiel && !s->Wahl && !strcmp(s->Ps4TrKonto, f->Ps4TrKonto)) alle = false;
        if (alle) FUER_ALLE(s) if (ps4tr_buendel_teil(s) && !s->Wahl && !s->Gesperrt && !strcmp(s->Ps4TrKonto, f->Ps4TrKonto)) s->Wahl = true;
    }
    /* ein Teil, der nur mit dem Konto geht, gewählt -> alle Teile des Kontos (einzeln löschbare Spiele ziehen nichts nach) */
    FUER_ALLE(f) {
        if (!ps4tr_buendel_teil(f) || !f->Wahl) continue;
        FUER_ALLE(s) if (ps4tr_teil(s) && !s->Wahl && !s->Gesperrt && !strcmp(s->Ps4TrKonto, f->Ps4TrKonto)) s->Wahl = true;
    }
    FUER_ALLE(f) {
        if (!f->Ps4TrListe || !f->Gesperrt || f->NurEinzeln) continue;
        if (!ps4tr_liste_ganz(k, f)) { f->Ps4TrPaket = false; continue; }
        if (f->Paket && !pakete && !f->Ps4TrPaket) continue;
        f->Gesperrt = false; f->Ps4TrMit = true; f->Wahl = true;
        if (f->Paket) f->Ps4TrPaket = true;
    }
    /* NEU 1.9 (.102 20.12.2026): Liste eines PS5-Spiels - geht mit, wenn sein ganzer Fortschritt mitgeht (zuletzt gelöscht wie die PS4-Listen) */
    FUER_ALLE(f) if (f->Ps5TrListe && f->Gesperrt && !f->NurEinzeln && (!f->Paket || !k->PS5TR_PAKET_BLEIBT) && ps5tr_liste_mit(k, f, false, false, false)) {   /* Prüfung 713 P2-1: installiertes Spiel ebenso, außer "Alles bereinigen" behält ein Spiel (Merker, das spätere Nachziehen ruft ohne "pakete") */ f->Gesperrt = false; f->Ps4TrMit = true; f->Wahl = true; }
}
void kern_ps4tr_mitnehmen(kern *k) { ps4tr_mit(k, false); }
/* geht diese Liste in der vollständigen Bereinigung mit? (alle Teile aller ihrer Konten sind dabei; Listen installierter Spiele dazu nur,
 * wenn kein Spiel auf einem behaltenen Speicher bleibt - das prüfen die Aufrufer wie bei allen Listen installierter Spiele) */
bool kern_ps4tr_liste_komplett(kern *k, const eintrag *f, bool m2, bool usb)
{
    if (!f->Ps4TrListe || f->Ps4TrKonten.n == 0 || f->NurEinzeln) return false;
    for (int j = 0; j < f->Ps4TrKonten.n; j++) {
        bool einer = false;
        FUER_ALLE(s) { if (!ps4tr_teil(s) || strcmp(s->Ps4TrKonto, f->Ps4TrKonten.e[j]) != 0) continue; if (s->Gesperrt || !komplett_basis(s, m2, usb)) return false; einer = true; }
        if (!einer) return false;
    }
    return true;
}
/* vor dem Löschen einer mitgehenden Liste: ist von ihren Konten noch Fortschritt für DIESES Spiel da (Löschen gescheitert)? Dann bleibt sie.
 * Prüfung 682 (4): nicht den Gesamtzähler ansehen - den legt die PS5 von selbst neu an, sobald jemand die Trophäen öffnet (Befund D, T3). */
static bool pfad_da(kern *k, const char *p)
{
    volatile bool ja = false;
    VERSUCHE { ja = s_existiert(k->S, p); } FANGE { if (ausn_art == AUSN_ABBRUCH) WEITERWERFEN(); ja = true; } ENDE_VERSUCHE;
    return ja;
}
bool kern_ps4tr_fortschritt_da(kern *k, const eintrag *f)
{
    if (!f->Ps4TrMit || k->simulation) return false;
    if (f->Ps5TrListe) {   /* NEU 1.9: PS5-Liste - ist vom Fortschritt dafür noch etwas da (Löschen gescheitert)? Dann bleibt sie */
        FUER_ALLE(s) if (ps5tr_fortschritt(s, f->Ps5TrListe)) for (int i = 0; i < s->PfadeBasis.n; i++) if (pfad_da(k, s->PfadeBasis.e[i])) return true;
        return false;
    }
    for (int j = 0; j < f->PfadeBasis.n; j++) {
        htreffer m = h_mt(A, f->PfadeBasis.e[j], "(?i)^/user/trophy/conf/(NPWR\\d{5}_\\d{2})$");
        if (!m.ok) continue;
        FUER_ALLE(s) {
            if (!ps4tr_teil(s)) continue;
            bool sein = false; for (int q = 0; q < f->Ps4TrKonten.n; q++) if (!strcmp(s->Ps4TrKonto, f->Ps4TrKonten.e[q])) sein = true;
            if (!sein) continue;
            for (int i = 0; i < s->PfadeBasis.n; i++) {
                const char *b = h_blatt(A, s->PfadeBasis.e[i]);
                if (!strncasecmp(b, m.gr[1], strlen(m.gr[1])) && pfad_da(k, s->PfadeBasis.e[i])) return true;   /* auch die Kopie "<Liste>_BK" */
            }
        }
    }
    return false;
}
/* Prüfung 682 (1): nach dem Löschen - ist von den PS4-Trophäen dieses Kontos noch ein Teil da (Fehler oder Anhalten)? */
bool kern_ps4tr_rest(kern *k, const char *konto)
{
    if (k->simulation) return false;
    FUER_ALLE(s) {
        if (!ps4tr_teil(s) || strcmp(s->Ps4TrKonto, konto) != 0) continue;
        for (int i = 0; i < s->PfadeBasis.n; i++) if (pfad_da(k, s->PfadeBasis.e[i])) return true;
    }
    return false;
}
bool kern_komplett_dabei(kern *k, const eintrag *f, bool m2, bool usb)
{
    /* NEU 1.9: Liste der PS4-Trophäen - dabei, wenn alle Teile ihres Kontos dabei sind (Listen installierter Spiele zählt kern_komplett_pakete) */
    if (f->Ps4TrListe) return !f->Paket && kern_ps4tr_liste_komplett(k, f, m2, usb);
    if (f->Ps5TrListe) return !f->Paket && !f->NurEinzeln && ort_dabei(daten_ort(f), m2, usb) && ps5tr_liste_mit(k, f, true, m2, usb);   /* NEU 1.9 */
    if (f->BackportId)   /* Prüfung 654 B6: auch ein schon freigegebener Backport - je nach Wahl M.2/erweiterter Speicher */
        return !f->NurEinzeln && f->Kat != 7 && f->Ort != ORT_USB_LAUFWERK && ort_dabei(daten_ort(f), m2, usb) && kern_bp_spiel_weg(k, f, true, m2, usb);
    if (!komplett_basis(f, m2, usb)) return false;
    if (!kern_nur_mit_spiel(k, f)) return true;
    if (f->MitApp && f->ToolKachel) return f->AussenSpiel || komplett_basis(f->ToolKachel, m2, usb);   /* NEU 1.3: ps4mount-Daten - nur wenn ihr Spiel mitgeht; NEU 1.9: AussenSpiel immer */
    FUER_ALLE(s) if (ist_teil(s, "Spiel") && s->Gruppe && txt_gleich_ci(s->Gruppe, f->Gruppe) && komplett_basis(s, m2, usb)) return true;
    return false;
}
int kern_komplett_ort(const eintrag *f) { return daten_ort(f); }
/* NEU 1.1 (BLOCKER PS5-Test da_Chris86 16.11.2026: angezeigt etwa 40 GB, gelöscht 1,62 TB; Codex-Prüfung 345): siehe kern.h.
 * Bildet kern_waehle_komplett Schritt für Schritt nach, ohne etwas zu verändern:
 *  1. komplett_basis / Update nur mit Spiel (kern_komplett_dabei)
 *  2. Trophäen-Listen (Paket), wenn auf keinem behaltenen Speicher ein Spiel bleibt
 *  3. ShadowMount: Spieldatei (Quelle) und App-Datenspeicher, wenn der Speicher der Spieldatei geleert wird (quelle_davor)
 * Gezählt wird jeder Pfad einmal, auf dem Speicher, auf dem er liegt. Spiele: Bereich Spiele ohne Update/Zusatzinhalt/Trophäen-Liste -
 * ein ShadowMount-Spiel zählt dort, wo seine Spieldatei liegt (sonst bei seiner Kachel). */
/* NEU 1.1 (Codex-Prüfung 346): was gerade gewählt ist (Pfade der gewählten Einträge, jeder einmal) - für die Gegenprobe der App vor der
 * Abschlussfrage. false = nicht alles gezählt oder gekappt. Nur aufrufen, während der Kern auf eine Antwort wartet (Auswahl steht). */
bool kern_gewaehlt_bytes(kern *k, long long *aus)
{
    long long b = 0; bool alle = true;
    arena *a = arena_neu(); mtab gesehen = mt_neu(false);
    pthread_mutex_lock((pthread_mutex_t *)k->groessen_sperre);
    FUER_ALLE(f) if (f->Wahl && !f->SmDatei) for (int i = 0; i < f->Pfade.n; i++) {
        const char *p = f->Pfade.e[i];
        if (mt_hat(&gesehen, p)) continue;
        mt_setze(a, &gesehen, p, (void *)1);
        groesse *x = mt_hole(&k->PFAD_GROESSE, p);
        if (!x) { alle = false; continue; }
        if (x->Gekappt) alle = false;
        b += x->Bytes;
    }
    pthread_mutex_unlock((pthread_mutex_t *)k->groessen_sperre);
    arena_frei(a);
    *aus = b;
    return alle;
}
bool kern_komplett_vorschau(kern *k, bool m2, bool usb, kern_kv aus[4])
{
    for (int o = 0; o < 4; o++) aus[o] = (kern_kv){ 0, 0, 0 };
    bool spielBleibt = false;
    FUER_ALLE(f) if (ist_teil(f, "Spiel") && !ort_dabei(f->Ort, m2, usb)) spielBleibt = true;
    arena *a = arena_neu(); mtab gesehen = mt_neu(false); bool alle = true;
    FUER_ALLE(f) {
        if (f->SmDatei) continue;
        bool w = kern_komplett_dabei(k, f, m2, usb);
        if (!w && f->Paket && (!f->Gesperrt || f->Ps5TrListe) && !f->NurEinzeln && !spielBleibt) w = true;   /* 1.9: PS5-Liste mit Fortschritt (gesperrt) - hier geht der Fortschritt ja mit */
        if (!w && f->Paket && f->Ps4TrListe && !spielBleibt && kern_ps4tr_liste_komplett(k, f, m2, usb)) w = true;   /* NEU 1.9 (Prüfung 682 (2)): Liste der PS4-Trophäen */
        /* Codex-Prüfung 346 (P2): PS5 Cleanup selbst geht am Ende der vollständigen Bereinigung mit (kern_selbst_entfernen: intern und die
         * geleerten Speicher). Alte Protokolle (wenige KB) zählt die Vorschau nicht - deshalb "etwa". */
        if (!w && kern_selbst_gesperrt(f) && ort_dabei(daten_ort(f), m2, usb)) w = true;
        if (!w) continue;
        sliste pf = sl_kopie(a, &f->PfadeBasis);
        int sp_ort = daten_ort(f);
        bool quelle_mit = false;   /* NEU 1.7: die Spieldatei (ShadowMount) geht mit */
        if (f->Quelle[0] && !f->Gesperrt && !sm_quelle_gesperrt(k, f) && ort_dabei(kern_pfad_ort(f->Quelle), m2, usb)) {
            quelle_mit = true;
            sl_add(a, &pf, f->Quelle); if (f->SmAppDaten) sl_add(a, &pf, f->SmAppDaten);
            sp_ort = kern_pfad_ort(f->Quelle);
        }
        bool auf[4] = { false, false, false, false };
        pthread_mutex_lock((pthread_mutex_t *)k->groessen_sperre);
        for (int i = 0; i < pf.n; i++) {
            const char *p = pf.e[i];
            int o = kern_pfad_ort(p); if (o < 0 || o > 3) o = ORT_INTERN;
            auf[o] = true;
            if (mt_hat(&gesehen, p)) continue;
            mt_setze(a, &gesehen, p, (void *)1);
            groesse *x = mt_hole(&k->PFAD_GROESSE, p);
            if (!x) { alle = false; continue; }
            if (x->Gekappt) alle = false;   /* Codex-Prüfung 346 (P1): Teilsumme (Zeit-/Einträge-Grenze) - es wird mehr gelöscht */
            aus[o].bytes += x->Bytes;
        }
        pthread_mutex_unlock((pthread_mutex_t *)k->groessen_sperre);
        int dort = daten_ort(f); if (dort < 0 || dort > 3) dort = ORT_INTERN;
        auf[dort] = true;
        for (int o = 0; o < 4; o++) if (auf[o]) aus[o].eintraege++;
        /* 1.1 (PS5-Test da_Chris86 17.11.2026: "Interne SSD · 41 Spiele" - gezählt waren alle Zeilen im Bereich Spiele, ein Playden-Spiel
         * dreimal, ein PS4-Spiel zweimal): ein Spiel ist nur die Zeile, die das Spiel selbst ist (Spiel, App, Kachel, Spieldatei ohne Kachel) -
         * nicht seine Teile (Starter, Spieldateien, ps4mount-Daten, Installationsdateien, Einstellungen) */
        bool ist_spiel = f->Art == ART_SPIEL || f->Art == ART_APP || f->Art == ART_SM_KACHEL || f->Art == ART_SM_TOT || f->Art == ART_ABBILD;
        /* Codex-Prüfung 349 (P2): Spieldaten eines Spiels, das selbst auf einem anderen Speicher steht, zählen dort, wo sie liegen - sonst
         * fehlte z. B. bei Playden-Spielen mit Spieldateien auf der M.2 (Kachel intern) der Warnhinweis "Auch die Spiele auf M.2 ...".
         * Lieber ein Spiel zweimal (intern und M.2) als keine Warnung. Gilt für Playden-Spieldateien und PKG-Dateien eines Spiels. */
        /* Codex-Prüfung 350 (P2): unabhängig vom Bereich - steht Playden unter "Apps", stehen seine Spiele und deren Spieldaten mit dort */
        bool fremd_ort = !ist_spiel && daten_ort(f) != ORT_INTERN && ((f->PlSpiel && f->Art != ART_SM_KACHEL) || ((f->Kat == 1 || f->Kat == 5) && f->Art == ART_PAKET_DATEI && f->PkgArt == PKG_SPIEL));   /* Codex-Prüfung 351 (P3): nicht die PKG einer Tool-Kachel (Apps); Codex-Prüfung 353 (P2): aber auch eine Spiel-PKG ohne lesbare Kennung (Sonstiges) */
        if (fremd_ort) sp_ort = daten_ort(f);
        bool zaehlt = (f->Kat == 1 && ist_spiel) || (f->PlSpiel && f->Art == ART_SM_KACHEL) || fremd_ort;
        if (zaehlt && !f->Paket && !kern_nur_mit_spiel(k, f)) {
            if (sp_ort < 0 || sp_ort > 3) sp_ort = ORT_INTERN;
            aus[sp_ort].spiele++;
            /* NEU 1.7 (Prüfung 633 P3-2): "Spieldaten gehen mit" - eine ShadowMount-Kachel nur, wenn ihre Spieldatei mitgeht (M.2 aus: nur die
             * Kachel, das Spiel bleibt), eine tote Kachel nie (sie hat keine Spieldaten) */
            if (f->Art != ART_SM_TOT && !(f->Art == ART_SM_KACHEL && !quelle_mit)) aus[sp_ort].spieldaten++;
        }
    }
    arena_frei(a);
    return alle;
}
int kern_komplett_pakete(kern *k, bool *bedingt)
{
    int n = 0; bool aussen = false;
    FUER_ALLE(f) if (f->Paket && !f->NurEinzeln && (!f->Gesperrt || f->Ps4TrMit || f->Ps5TrListe || kern_ps4tr_liste_komplett(k, f, true, true))) n++;   /* 1.9: auch PS5-Listen mit Fortschritt */   /* 1.9: auch Listen der PS4-Trophäen */
    FUER_ALLE(f) if (ist_teil(f, "Spiel") && f->Ort != ORT_INTERN) aussen = true;
    if (bedingt) *bedingt = aussen;
    return n;
}

/* KOMPLETT: alles auf der internen SSD (Bereich 1-6); M.2 und USB-Speicher nur auf Wunsch (NEU 1.0.6: je eine Frage);
 * USB-Sticks nie (nur einzeln). */
void kern_waehle_komplett(kern *k, bool m2, bool usb)
{
    /* Anforderungen 27.10.2026: die vollständige Bereinigung umfasst alles Zulässige - M.2 wie in 1.0.5 auf Nachfrage.
     * "nur einzeln" (NurEinzeln) sind die Jailbreak-Einstiege (kommen über kern_jailbreak_dazu) und USB-Sticks. */
    kern_sm_zuruecksetzen(k);
    k->PL_BEHALTEN = (m2 ? 0 : 1 << ORT_M2) | (usb ? 0 : 1 << ORT_ERW) | 1 << ORT_USB_LAUFWERK;   /* NEU 1.0.10 (Codex-Prüfung 163 (1)) */
    kern_bp_zuruck(k);   /* NEU 1.8: Backports gibt danach kern_abhaengige_mitnehmen frei, wenn ihr Spiel mitgeht */
    kern_ps4tr_zuruck(k);   /* NEU 1.9: ebenso die Listen der PS4-Trophäen */
    k->NOCHMAL_BEHALTEN = 0; FUER_ALLE(f) f->BpBleibt = false;   /* Prüfung 825 P2-1: eine neue Entscheidung über die Speicher */
    FUER_ALLE(f) f->Wahl = false;
    FUER_ALLE(f) if (komplett_basis(f, m2, usb)) f->Wahl = true;
    /* NEU 1.0.7: Update/Zusatzinhalt nur mit ihrem Spiel - bleibt das Spiel (gesperrt, Game Compressor), bleiben sie auch */
    FUER_ALLE(f) if (f->Wahl && kern_nur_mit_spiel(k, f)) {
        bool spielDa = false;
        if (f->MitApp && f->ToolKachel) spielDa = f->ToolKachel->Wahl || f->AussenSpiel;   /* NEU 1.3: ps4mount-Daten hängen an ihrem Spiel (kein Gruppen-Eintrag); NEU 1.9: AussenSpiel */
        else FUER_ALLE(s) if (ist_teil(s, "Spiel") && s->Gruppe && txt_gleich_ci(s->Gruppe, f->Gruppe) && s->Wahl) spielDa = true;
        if (!spielDa) f->Wahl = false;
    }
    /* Trophäen-Listen noch installierter Spiele: gehen mit, wenn kein Spiel auf einem behaltenen Speicher bleibt */
    bool spielBleibt = false;
    FUER_ALLE(f) if (ist_teil(f, "Spiel") && !ort_dabei(f->Ort, m2, usb)) spielBleibt = true;
    if (!spielBleibt) FUER_ALLE(f) if (f->Paket && !f->Gesperrt && !f->NurEinzeln) f->Wahl = true;
    /* 1.9: PS5-Liste eines installierten Spiels mit Fortschritt (gesperrt) - hier geht aller Fortschritt mit, also auch sie (wie kern_komplett_vorschau) */
    k->PS5TR_PAKET_BLEIBT = spielBleibt;
    if (!spielBleibt) FUER_ALLE(f) if (f->Paket && f->Ps5TrListe && f->Gesperrt && !f->NurEinzeln) { f->Gesperrt = false; f->Ps4TrMit = true; f->Wahl = true; }
    /* ShadowMount-Spiele: Kachel immer; die Spieldatei geht mit, wenn ihr Speicher mit geleert wird (USB-Stick nie). */
    FUER_ALLE(f) {
        if (f->Quelle[0] == 0 || f->Gesperrt) continue;   /* 1.0.7: Spieldatei statt Bereich 1 (Jailbreak-Spiele stehen unter 7) */
        if (ort_dabei(kern_pfad_ort(f->Quelle), m2, usb) && !sm_quelle_gesperrt(k, f)) { f->Pfade = quelle_davor(k, f); f->Text = VERB(A, f->TextBasis, kern_sm_mit()); }
        else f->Text = VERB(A, f->TextBasis, kern_sm_ohne());
    }
    kern_bp_freigeben(k);   /* NEU 1.8: Backports, deren Spiel mitgeht (wie danach kern_abhaengige_mitnehmen) */
    ps4tr_mit(k, !spielBleibt);   /* NEU 1.9: Listen der PS4-Trophäen, wenn alle Teile ihres Kontos mitgehen (installierte Spiele: wie oben) */
}

/* NEU 1.1 (Anforderungen 27.10.2026): Jailbreak-Einstiege nur auf ausdrücklichen Wunsch */
/* Codex-Prüfung 36: Ort der Daten wie bei der vollständigen Bereinigung (ShadowMount: die Kachel liegt intern) */
int kern_anzahl_jailbreak(kern *k, bool m2, bool usb) { int n = 0; FUER_ALLE(f) if (f->Jailbreak && !f->Gesperrt && ort_dabei(daten_ort(f), m2, usb)) n++; return n; }
void kern_jailbreak_dazu(kern *k, bool m2, bool usb) { FUER_ALLE(f) if (f->Jailbreak && !f->Gesperrt && ort_dabei(daten_ort(f), m2, usb)) f->Wahl = true; }

pliste kern_sm_gewaehlt(kern *k) { pliste l = {0}; FUER_ALLE(f) if (f->Wahl && f->Quelle[0] && !f->SmDatei) pl_add(A, &l, f); return l; }

/* NEU 1.0.7 (da_Chris86 31.10.2026 12:49/12:51): Kachel und Spieldatei sind zwei Zeilen - die Abfrage beim Löschen entfällt.
 * Je gewählter ShadowMount-Kachel: "Spiel + Kachel", wenn ihre Zeile "Spieldatei" gewählt ist, sonst "nur Kachel". */
void kern_sm_nach_auswahl(kern *k)
{
    kern_sm_zuruecksetzen(k);
    pliste g = kern_sm_gewaehlt(k);
    for (int i = 0; i < g.n; i++) {
        eintrag *f = g.e[i];
        bool mit = false;
        FUER_ALLE(d) if (d->SmDatei && d->SmKachel == f && d->Wahl && !d->Gesperrt) mit = true;
        if (mit) { f->Pfade = quelle_davor(k, f); f->Text = VERB(A, f->TextBasis, kern_sm_mit()); }
        else f->Text = VERB(A, f->TextBasis, kern_sm_ohne());
    }
}

void kern_setze_sm_spieldateien(kern *k, bool mit)
{
    kern_sm_zuruecksetzen(k);
    pliste g = kern_sm_gewaehlt(k);
    for (int i = 0; i < g.n; i++) {
        eintrag *f = g.e[i];
        if (mit) { f->Pfade = quelle_davor(k, f); f->Text = VERB(A, f->TextBasis, kern_sm_mit()); }
        else f->Text = VERB(A, f->TextBasis, kern_sm_ohne());
    }
}

/* NEU 1.0.6: gewählte Einträge, deren Daten auf M.2, USB-Speicher oder USB-Stick liegen (statt M2Gewaehlt) */
pliste kern_ext_gewaehlt(kern *k) { pliste l = {0}; FUER_ALLE(f) if (f->Wahl && daten_ort(f) != ORT_INTERN) pl_add(A, &l, f); return l; }

