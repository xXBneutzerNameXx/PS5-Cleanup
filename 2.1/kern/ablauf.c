/* PS5 Cleanup - gemeinsamer C-Kern
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * ablauf.c - Bedien-Abläufe 1:1 aus Fenster.cs (1.0.5): Starte, Suchen (aus Verbinde),
 * KomplettAblauf, AuswahlAblauf, Zusammenfassung, GroesseErmitteln, LoescheJetzt,
 * Kästchen-Logik (ZeigeBereiche/GruppenAbgleich), KopfText, AktualisiereStand,
 * HintergrundStarten/-Anhalten. Texte wortgleich.
 *
 * NEU 1.1 (nur Anzeige):
 *  - Simulation (KN->simulation): überall deutlich "SIMULATION", "würde", nie "gelöscht".
 *    Nach der Simulation zeigt die Liste wieder den echten Stand (frische Simulationsschicht).
 *  - Selbstschutz-Hinweis in den Fragen; PS5 Cleanup entfernt sich am Ende selbst (vollständig: immer, Auswahl: auf Nachfrage).
 *  - Anzeige-Texte im eigenen Speicher (a->ta), weil die Oberfläche jedes Bild neu zeichnet.
 */
#include "ablauf.h"
#include <pthread.h>
#include <time.h>   /* NEU 1.5: clock_gettime, nanosleep */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>    /* NEU 1.7: snprintf (Suchwache) */
static bool sl_enthaelt(const sliste *l, const char *s) { for (int i = 0; i < l->n; i++) if (strcmp(l->e[i], s) == 0) return true; return false; }  /* NEU 1.0.6: wie in kern_suche.c */

#define KN (a->K)
#define AR (a->K->a)
/* F-057 (Gesamttest 30.12.2026, seit E-2712-19): die Rückfrage zu selbst hochgeladenen Programmen fragt im Arbeitsfaden, ob ein Eintrag gesperrt ist, und
 * dessen Hinweistext kam aus dem Speicher der Oberfläche - die gibt ihn mehrmals je Sekunde frei. Im Ablauf kommt jetzt alles aus dem Speicher des Kerns. */
static _Thread_local bool im_ablauf;
static arena *ta_von(ablauf *a) { return im_ablauf ? a->K->a : a->ta; }
#define TA ta_von(a)
#define FUER_ALLE(f) for (int _i = 0; _i < KN->Funde.n; _i++) for (eintrag *f = KN->Funde.e[_i]; f; f = NULL)

static void logz(ablauf *a, const char *t) { if (a->ui.log) a->ui.log(a->ui.ctx, t); }
static void stand(ablauf *a, const char *t, double p) { if (a->ui.stand) a->ui.stand(a->ui.ctx, t, p); }
static void liste_neu(ablauf *a) { if (a->ui.liste_neu) a->ui.liste_neu(a->ui.ctx); }
static bool frage_wahl(ablauf *a, const char *text, const char *titel, const char *sicher, const char *gefaehrlich)
{
    bool w = a->ui.frage_wahl ? a->ui.frage_wahl(a->ui.ctx, text, titel, sicher, gefaehrlich) : false;
    /* NEU 1.9 (Prüfung 732 C1.4, da_Chris86 23.12.2026: alles ins Protokoll): jede Frage mit der gewählten Taste - Titel und Taste wie angezeigt */
    logz(a, a_fmt(AR, TP("Frage „%s“ – Antwort: %s", "Question “%s” – answer: %s"), titel ? titel : "", w ? (gefaehrlich ? gefaehrlich : "2") : (sicher ? sicher : "1")));
    return w;
}
static const char *frage_text(ablauf *a, const char *text, const char *titel) { return a->ui.frage_text ? a->ui.frage_text(a->ui.ctx, text, titel) : NULL; }
static int selbst_entfernen_sicher(ablauf *a, bool m2, bool usb);   /* Prüfung 733 P3-7, weiter unten */
static const char *zahl(arena *ar, long long n) { return a_fmt(ar, "%lld", n); }   /* string + int in C# (ohne Trenner) */
/* NEU 1.1 (U11): Einzahl - "1 Eintrag" statt "1 Einträge" wie in 1.0.5 */
static const char *eintraege(long long n) { return n == 1 ? T(" Eintrag", " entry") : T(" Einträge", " entries"); }
/* NEU 1.0.7 (PS5-Test 03.11.2026, da_Chris86 beim Fenster "Vollständige Bereinigung": "Hier kann das nicht stimmen"): Seit "ein Block pro
 * Kachel" stehen Daten, Updates und Zusatzinhalte als eigene Zeilen unter ihrer Kachel - gezählt wurden Zeilen ("Apps: 22" bei rund 13 Apps).
 * Jetzt zählt jeder Block (Kachel samt allem darunter) einmal; die Zahl der Zeilen steht dahinter, wenn sie abweicht. */
static const char *block_schluessel(arena *ar, const eintrag *f)
{
    if (f->BlockKopf && f->BlockKopf->Kat == f->Kat) f = f->BlockKopf;   /* NEU 2.0 (B5/B10): Aufnahmen eines Spiels = ein Block */
    for (int i = 0; i < 8 && f->Erkannt && f->Begleit && f->Begleit->Kat == f->Kat; i++) f = f->Begleit;   /* Codex-Prüfung 225 (P3): erkannter Daten-Ordner zählt mit dem Block seiner App; Prüfung 667 (P3): auch eine Stufe tiefer */
    if (f->SmDatei && f->SmKachel) f = f->SmKachel;   /* Codex-Prüfung 48: Spieldatei gehört zum Block ihrer ShadowMount-Kachel */
    for (int i = 0; f->ToolKachel && i < 8; i++) f = f->ToolKachel;
    /* Codex-Prüfung 109 (P3): eine ShadowMount-Kachel im Block ihrer gleichnamigen App- oder Tool-Kachel (Begleit, kern_suche.c
     * kachel_bloecke) zählt mit ihr als EIN Block - wie in der Auswahl (kern_kopf_von). Prüfer 110: auch unter einer installierten App (die
     * trägt kein .Kachel); Begleit an einem Eintrag mit .Kachel setzt nur kachel_bloecke */
    if (f->Kachel && f->Begleit && f->Begleit->Kat == f->Kat) f = f->Begleit;
    /* Codex-Pruefung 289 (P3): ein Rest im Block "<Spiel> - nicht installiert" (kern_suche.c pkg_rest_von) zaehlt mit diesem Block */
    if (f->Begleit && f->Begleit->PkgOhneSpiel && f->Begleit->Kat == f->Kat) f = f->Begleit;   /* Codex-Pruefung 290 (P3): auch Update-/Zusatzinhalt-PKG */
    /* Codex-Prüfung 574 (P3): eine PKG-Datei im Block eines gleichnamigen Programms ohne Kachel (kern_suche.c pkg_zum_programm) zählt mit ihm;
     * Codex-Prüfung 580 (P3): ebenso die Reste in reste_ohne_kachel (Begleit an einem Kopf ohne Kachel oder an einer Kachel) */
    if (f->Begleit && f->Begleit->Kat == f->Kat && (f->Begleit->OhneKachel || f->Begleit->Kachel)) f = f->Begleit;
    /* NEU 1.5 (Codex-Prüfung 598, P3): eine PKG-Datei im Block des Daten-Ordners ihres Programms (kern_suche.c pkg_im_ordner) zählt mit ihm */
    if (f->PkgArt && f->Begleit && !f->Begleit->PkgArt && f->Begleit->Kat == 6 && f->Kat == 6) f = f->Begleit;
    /* Codex-Prüfung 174 (P3): ein Download eines Payload-Verwalters im Block seines Programms (kern_suche.c repo_kopien_ordnen) zählt mit
     * ihm als EIN Block - wie in der Auswahl (kern_kopf_von) */
    if (f->RepoName && f->Begleit && f->Begleit->Kat == f->Kat) {
        f = f->Begleit;
        for (int i = 0; f->ToolKachel && i < 8; i++) f = f->ToolKachel;
        if (f->Kachel && f->Begleit && f->Begleit->Kat == f->Kat) f = f->Begleit;
    }
    if (f->Teil && f->Gruppe) return VERB(ar, "G|", f->Gruppe);
    return a_fmt(ar, "%p", (const void *)f);
}
const char *ablauf_block_schluessel(arena *ar, const eintrag *f) { return block_schluessel(ar, f); }   /* auch für test_zuordnung */
/* NEU 1.0.8 (F3, da_Chris86s Bilder vom 04.11.2026): die Klammer passt zum Bereich - "mit Daten und Updates" nur bei Spielen (bei Trophäen
 * klang das falsch), "mit App-Daten" bei Apps, sonst nur die Zahl der Einträge. kat 0 = Spiele/Apps gemischt (Warnung beim Leeren). */
static const char *bereich_zahl(arena *ar, int kat, int bloecke, int zeilen)
{
    if (bloecke == zeilen) return zahl(ar, zeilen);
    const char *mit = kat == 1 || kat == 0 ? T("mit Daten und Updates ", "with data and updates ") : kat == 6 ? T("mit App-Daten ", "with app data ") : "";
    return SP_EN ? VERB(ar, zahl(ar, bloecke), " (", zahl(ar, zeilen), eintraege(zeilen), mit[0] ? " " : "", mit[0] ? a_kopie_n(ar, mit, strlen(mit) - 1) : "", ")")
                 : VERB(ar, zahl(ar, bloecke), " (", mit, zahl(ar, zeilen), eintraege(zeilen), ")");
}
/* NEU 1.0.7 (PS5-Test 03.11.2026): vollständige Bereinigung - was je Speicher dabei ist, nach Bereichen; gezählt werden Spiele/Apps
 * (Blöcke), dahinter die Zeilen. Regel = kern_komplett_dabei (dieselbe wie die Auswahl). ShadowMount: die Kachel zählt intern, ihre
 * Spieldatei dort, wo sie liegt (intern steht sie schon mit der Kachel da). */
static bool komplett_zaehlt(ablauf *a, const eintrag *f, int ort)
{
    if (!kern_komplett_dabei(KN, f, true, ort == ORT_ERW)) return false;   /* Prüfung 713 P3-6: intern ohne das, was nur mit Spielen auf dem erweiterten
                                                                           * Speicher ginge (er wird nie geleert); für ihn selbst gezählt, was dort liegt ("bleibt unangetastet") */
    if (f->SmDatei) return ort != ORT_INTERN && f->Ort == ort;
    return kern_komplett_ort(f) == ort;
}
static const char *komplett_liste(ablauf *a, int ort, int *zeilen)
{
    const char *z = ""; int zs = 0;
    for (int ki = 0; ki < KAT_ANZ; ki++) {
        int k = ALLE_KAT[ki], n = 0; mtab bl = mt_neu(false);
        FUER_ALLE(f) if (f->Kat == k && komplett_zaehlt(a, f, ort)) { n++; mt_setze(AR, &bl, block_schluessel(AR, f), (void *)1); }
        if (n > 0) { z = VERB(AR, z, "   - ", kern_kat_name(k), ": ", bereich_zahl(AR, k, bl.n, n), "\n"); zs += n; }
    }
    if (zeilen) *zeilen = zs;
    return z;
}
static const char *anzahl_bloecke(arena *ar, int bloecke, int zeilen)
{
    return bloecke == zeilen ? VERB(ar, zahl(ar, zeilen), eintraege(zeilen)) : bereich_zahl(ar, 0, bloecke, zeilen);
}
/* "auf der M.2-SSD" / "auf dem erweiterten Speicher (USB-Festplatte für Spiele)" - da_Chris86 03.11.2026: nie nur "USB" */
static const char *ort_auf(int o)
{
    switch (o) {
    case ORT_M2: return T("auf der M.2-SSD", "on the M.2 SSD");
    case ORT_ERW: return T("auf dem erweiterten Speicher (USB-Festplatte für Spiele)", "on the extended storage (USB drive for games)");
    case ORT_USB_LAUFWERK: return T("auf dem USB-Laufwerk", "on the USB drive");
    }
    return T("auf der internen SSD", "on the internal SSD");
}
/* NEU 1.1: Hinweis vor der Statuszeile und im Protokoll (Testversion "nur lesen" setzt einen eigenen) */
static const char *sim_kurz(ablauf *a) { return a->sim_hinweis ? a->sim_hinweis : T("SIMULATION – es wird nichts gelöscht.", "SIMULATION – nothing will be deleted."); }

void ablauf_init(ablauf *a, kern *k, const ablauf_ui *ui) { memset(a, 0, sizeof *a); a->K = k; a->ui = *ui; a->ta = arena_oberflaeche(arena_neu()); }
void ablauf_texte_frei(ablauf *a) { arena_frei(a->ta); a->ta = arena_oberflaeche(arena_neu()); }
/* F-057 (30.12.2026): die Liste gilt als leer. Zuerst ungültig, dann die Zahl auf 0 - die Tabelle selbst bleibt liegen, die Oberfläche kann beim Löschen gerade darin lesen */
static void liste_leeren(ablauf *a) { __atomic_store_n(&KN->FUNDE_GUELTIG, false, __ATOMIC_RELEASE); __atomic_store_n(&KN->Funde.n, 0, __ATOMIC_RELEASE); KN->FUNDE_NR++; }
bool ablauf_verbunden(ablauf *a) { return KN->S != NULL && __atomic_load_n(&KN->FUNDE_GUELTIG, __ATOMIC_ACQUIRE) && KN->funde_verbindung_nr == KN->verbindung_nr; }

/* ------------------------------------------------------------- Kästchen (ZeigeBereiche / GruppenAbgleich) */
static bool gruppe_gewaehlt(ablauf *a, const char *gruppe)
{
    FUER_ALLE(f) if (f->Wahl && ist_teil(f, "Spiel") && f->Gruppe && txt_gleich_ci(f->Gruppe, gruppe)) return true;   /* H.Tab = ohne Groß/klein */
    return false;
}
/* NEU 2.1 (Prüfung 824 P1-1): Spiel selbst neu angehakt (einzeln, über den Bereich oder die Kachel) - eigene Auswahl, wie PL_BEHALTEN: seine Backports gehen wieder mit */
static void bp_neu_gewaehlt(ablauf *a, const eintrag *ff) { FUER_ALLE(x) if (x->BpBleibt && kern_bp_gehoert(KN, ff, x->BackportId)) x->BpBleibt = false; }
void ablauf_eintrag_setzen(ablauf *a, eintrag *ff, bool an)
{
    const char *grund;
    if (ablauf_eintrag_gesperrt(a, ff, &grund)) return;       /* cb.IsEnabled = false */
    ff->Wahl = an;
    if (an) bp_neu_gewaehlt(a, ff);
    KN->PL_BEHALTEN = 0;   /* NEU 1.0.10: eigene Auswahl - keine Speicher-Entscheidung der vollständigen Bereinigung mehr */
    KN->PS5TR_PAKET_BLEIBT = false;   /* Prüfung 714 P3-1: ebenso */
    /* Spiel abgewählt -> seine Updates/DLCs auch wieder abwählen */
    if (ist_teil(ff, "Spiel") && !ff->Wahl)
        FUER_ALLE(x) if (x->Gruppe != NULL && ff->Gruppe != NULL && strcmp(x->Gruppe, ff->Gruppe) == 0 && !ist_teil(x, "Spiel")) x->Wahl = false;
    /* NEU 1.0.10 (Codex-Prüfung 163 (8)): ein Teil eines Playden-Spiels abgewählt - das ganze Spiel (sonst wählt der Rest ihn gleich wieder) */
    /* NEU 1.3: App abgewählt -> ihre mitgehenden Daten (Web-Zwischenspeicher, ps4mount-Daten) auch wieder abwählen */
    if (!ff->Wahl) FUER_ALLE(x) if (x->MitApp && x->ToolKachel == ff) x->Wahl = false;
    /* NEU 2.1 (Prüfung 817 P2-2): nur den eigenen Ordner eines importierten Spiels abgewählt, der Rest des Spiels ist noch gewählt - der Ordner bleibt, der Rest geht */
    ff->PlBleibt = false;
    if (!ff->Wahl && kern_pl_eigener_ordner(ff)) FUER_ALLE(x) if (x != ff && x->Wahl && x->PlSpiel && !strcmp(x->PlSpiel, ff->PlSpiel)) ff->PlBleibt = true;
    if (!ff->Wahl && ff->PlSpiel && !ff->PlBleibt) FUER_ALLE(x) if (x->PlSpiel && !strcmp(x->PlSpiel, ff->PlSpiel)) { x->Wahl = false; x->PlBleibt = false; }
    /* NEU 1.9 (Befund PS4-Trophäen 15.12.2026): ein Teil der PS4-Trophäen eines Kontos abgewählt - alle (sonst wählt der Rest ihn gleich wieder) */
    /* NEU 1.9 (16.12.2026): ein einzeln löschbares PS4-Spiel abgewählt - nur das, was ganz mit dem Konto geht (Gesamtzähler), wählt es sonst gleich wieder */
    if (!ff->Wahl && ff->Ps4TrKonto && !ff->Ps4TrListe)
        FUER_ALLE(x) if (x->Ps4TrKonto && !x->Ps4TrListe && !strcmp(x->Ps4TrKonto, ff->Ps4TrKonto) && (!ff->Ps4TrSpiel || !x->Ps4TrSpiel)) x->Wahl = false;
    kern_abhaengige_mitnehmen(KN);                               /* GruppenAbgleich() */
}
/* NEU 2.1 (Prüfung 818 P1-1): "Noch einmal versuchen" schaut neu nach und hakt an, was übrig ist. Was dabei von selbst mitkäme, im letzten Lauf aber bewusst behalten wurde,
 * bleibt auch jetzt: der eigene Ordner eines importierten Playden-Spiels und alles auf einem Speicher, den "Alles bereinigen" behalten hat (M.2, E-0201-09) */
void ablauf_nochmal_begrenzen(ablauf *a, bool (*uebrig)(void *c, const eintrag *f), void *c)
{
    const int beh = KN->LAUF_BEHALTEN; const bool paket = KN->LAUF_PAKET_BLEIBT;
    FUER_ALLE(f) if (f->Wahl && (f->PlSpiel || f->MitApp) && !uebrig(c, f) && (kern_pl_eigener_ordner(f) || (f->Ort >= 0 && f->Ort < 31 && (beh & (1 << f->Ort))))) { f->Wahl = false; f->PlBleibt = true; }
    KN->NOCHMAL_BEHALTEN = beh;   /* Prüfung 825 P1-1: auch für den Versuch danach */
    FUER_ALLE(f) if (f->BackportId && !uebrig(c, f) && f->Ort >= 0 && f->Ort < 31 && (beh & (1 << f->Ort))) f->BpBleibt = true;   /* Prüfung 824 P1-1: kern_bp_freigeben gibt ihn sonst mit dem Spiel frei */
    KN->PS5TR_PAKET_BLEIBT = paket;   /* Trophäen-Listen installierter Spiele: wie im letzten Lauf */
    kern_abhaengige_mitnehmen(KN);
}
/* NEU 1.0.7 (Grundlage da_Chris86 31.10.2026 13:12): Rotes (endgültig weg) nur einzeln; Update/Zusatzinhalt eines installierten
 * Spiels nur mit dem Spiel (kommt über kern_abhaengige_mitnehmen). Beim Abwählen gehen beide mit. */
static bool nur_einzeln_107(ablauf *a, const eintrag *f) { return f->Rot || f->Erkannt || kern_db_sicherung(f) || kern_nur_mit_spiel(KN, f) || kern_pl_importiert(KN, f); }   /* 2.1 (F-135): auch Kachel und Starter eines importierten Playden-Spiels - sie nähmen seine Dateien (rot) mit */
/* NEU 2.0 (ui_loesch 27.12.2026, Befund B1/L1 "wie 1.9"): die Regel von "ganzen Bereich wählen" als Prädikate - dieselben für den Bereich
 * (ablauf_bereich_setzen/-zustand/-nur_einzeln, unverändert wie 1.9) und für eine Liste von Einträgen (△ "Alle an/aus" in der Übersicht der
 * Kacheln und in den Kacheln unter Weiteres, app/teile/kacheln.c). ablauf_bereich_frei: geht mit "alles an" (nicht gesperrt, nicht Paket/nur
 * einzeln/Rotes - damit nie Teile einer App auf dem USB-Laufwerk, die tragen NurEinzeln); bereich_zaehlt: zählt für "alles an";
 * bereich_einzeln: geht nur einzeln. Ausgeschaltet wird alles, was nicht gesperrt ist (auch einzeln Angehaktes) - wie 1.9. */
bool ablauf_bereich_frei(ablauf *a, const eintrag *f) { return !f->Gesperrt && !(f->Paket || f->NurEinzeln || nur_einzeln_107(a, f)); }
static bool bereich_zaehlt(ablauf *a, const eintrag *f) { return !f->Gesperrt && (!(f->NurEinzeln || nur_einzeln_107(a, f)) || f->Wahl); }   /* NEU 1.1: nicht gewähltes "nur einzeln" zählt nicht mit */
static bool bereich_einzeln(ablauf *a, const eintrag *f) { return f->NurEinzeln || f->Paket || nur_einzeln_107(a, f); }
void ablauf_bereich_setzen(ablauf *a, int kat, bool an)
{
    KN->PL_BEHALTEN = 0;   /* NEU 1.0.10 */
    KN->PS5TR_PAKET_BLEIBT = false;   /* Prüfung 714 P3-1 */
    /* Trophäen-Listen noch installierter Spiele (gelb) nur einzeln - beim Abwählen gehen sie mit */
    /* NEU 1.1: "nur einzeln" Wählbares (M.2, Browserspeicher) ebenso - beim Abwählen geht es mit */
    FUER_ALLE(f) if (f->Kat == kat && !f->Gesperrt && (!an || ablauf_bereich_frei(a, f))) { if (an && !f->Wahl) bp_neu_gewaehlt(a, f); f->Wahl = an; }
    kern_abhaengige_mitnehmen(KN);
}
/* NEU 2.0: dasselbe für eine Liste von Einträgen (Kacheln eines Reiters bzw. eine Kachel unter Weiteres) */
void ablauf_liste_bereich_setzen(ablauf *a, const pliste *p, bool an)
{
    KN->PL_BEHALTEN = 0; KN->PS5TR_PAKET_BLEIBT = false;
    for (int i = 0; i < p->n; i++) { eintrag *f = p->e[i]; if (!f->Gesperrt && (!an || ablauf_bereich_frei(a, f))) { if (an && !f->Wahl) bp_neu_gewaehlt(a, f); f->Wahl = an; } }
    kern_abhaengige_mitnehmen(KN);
}
int ablauf_liste_bereich_zustand(ablauf *a, const pliste *p)
{
    int n = 0, w = 0;
    for (int i = 0; i < p->n; i++) { const eintrag *f = p->e[i]; if (bereich_zaehlt(a, f)) { n++; if (f->Wahl) w++; } }
    return w == 0 ? 0 : (w == n ? 2 : 1);
}
bool ablauf_liste_bereich_nur_einzeln(ablauf *a, const pliste *p)
{
    int n = 0, e = 0;
    for (int i = 0; i < p->n; i++) { const eintrag *f = p->e[i]; if (f->Gesperrt) continue; n++; if (bereich_einzeln(a, f)) e++; }
    return n > 0 && e == n;
}
/* NEU 1.4 (da_Chris86 28.11.2026: "viele Homebrews schreiben mittlerweile auf M.2 oder USB ... die Daten werden beim Löschen nicht
 * angefasst"): Teile einer App auf dem USB-Laufwerk, die PS5 Cleanup ihr zuordnet (Datenordner, Zwischenspeicher, Downloads), gehen mit
 * dem Block-Haken der App mit. Weiter nur einzeln bleibt auf dem USB-Laufwerk die Sammlung des Nutzers: Spiele, Spieldateien, Abbilder,
 * PKG/ISO-Dateien, Programmdateien (.elf, .bin ...) und Archive - dazu Rotes und Jailbreak-Einstiege wie überall. "Ganzen Bereich wählen" und die vollständige Bereinigung lassen das
 * USB-Laufwerk weiter aus (NurEinzeln bleibt gesetzt). */
static bool usb_app_teil(const eintrag *f)
{
    /* Codex-Prüfung 567: auch der INHALT zählt - UsbAppTeil setzt die Suche nur, wenn im Teil nichts aus der Sammlung liegt (kern_suche.c
     * usb_app_teile, auch in Unterordnern); hier nur noch, was sich seither ändern kann */
    return f->UsbAppTeil && f->NurEinzeln && f->Ort == ORT_USB_LAUFWERK && f->ToolKachel && !f->Jailbreak && !f->Rot && !f->Paket;
}
/* NEU 1.3: aus app/app.c (nur_einzeln_teil, block_setzen_p) - Regeln unverändert */
bool ablauf_block_nur_einzeln(const eintrag *f)
{
    /* NEU 1.0.10 (da_Chris86 14.11.2026 10:40, Antworten b und c): Sicherungskopie und Playden-Spiele nicht mit dem Block-Haken; 1.0.10
     * (da_Chris86 13.11.2026): selbst Hochgeladenes nicht mit dem Block; Paket: Codex-Prüfung 90; Codex-Prüfung 98: auch bei den Resten */
    /* E-2912-07: die Protokolle von PS5 Cleanup auf dem USB-Laufwerk (auf der .44: 52) stehen in einer Zeile - die geht auch im Ganzen anzuhaken */
    return f->Rot || f->Erkannt || (f->NurEinzeln && !usb_app_teil(f) && !kern_cleanup_protokoll(f)) || f->Paket || kern_selbst_hochgeladen(f) || kern_db_sicherung(f) || f->PlSpiel
        || (f->KachelId && !strncmp(f->KachelId, "FAKE78", 6));
}
bool ablauf_block_setzen(ablauf *a, const pliste *p)
{
    const char *g;
    int frei = 0, an = 0, alle_an = 0;
    for (int i = 0; i < p->n; i++) {
        eintrag *f = p->e[i]; if (ablauf_eintrag_gesperrt(a, f, &g)) continue;
        if (f->Wahl) alle_an++;
        if (ablauf_block_nur_einzeln(f)) continue;
        frei++; if (f->Wahl) an++;
    }
    if (frei == 0 && alle_an == 0) return false;
    bool ein = frei > 0 && an < frei;
    for (int i = 0; i < p->n; i++) {
        eintrag *f = p->e[i]; if (ablauf_eintrag_gesperrt(a, f, &g)) continue;
        if (ein && ablauf_block_nur_einzeln(f)) continue;
        if (f->Wahl != ein) ablauf_eintrag_setzen(a, f, ein);
    }
    return true;
}
int ablauf_bereich_zustand(ablauf *a, int kat)
{
    int n = 0, w = 0;
    /* NEU 1.1: nicht gewähltes "nur einzeln" zählt nicht mit - sonst ließe sich ein Bereich nie ganz abwählen */
    FUER_ALLE(f) if (f->Kat == kat && bereich_zaehlt(a, f)) { n++; if (f->Wahl) w++; }
    return w == 0 ? 0 : (w == n ? 2 : 1);
}
/* NEU 1.1: true, wenn im Bereich nichts gesammelt wählbar ist, aber etwas einzeln (z. B. die M.2 mit Selbstschutz) */
bool ablauf_bereich_nur_einzeln(ablauf *a, int kat)
{
    int n = 0, e = 0;
    FUER_ALLE(f) if (f->Kat == kat && !f->Gesperrt) { n++; if (bereich_einzeln(a, f)) e++; }
    return n > 0 && e == n;
}
bool ablauf_eintrag_gesperrt(ablauf *a, const eintrag *f, const char **grund)
{
    *grund = NULL;
    if (f->Gesperrt && f->BpBleibt && f->Ort != ORT_USB_LAUFWERK && f->Kat != 7 && !f->NurEinzeln && kern_bp_spiel_weg(KN, f, false, false, false)) { *grund = T("Bleibt, weil sein Speicher beim letzten Mal bleiben sollte. Soll er mitgehen, wähle das Spiel ab und neu an.", "Stays, because its storage was to be kept last time. To include it, deselect the game and select it again."); return true; }   /* Prüfung 825 P3-1 */
    if (f->Gesperrt) { *grund = f->SperrGrund ? f->SperrGrund : T("Gesperrt – der Game Compressor arbeitet gerade daran.", "Locked – the Game Compressor is working on it."); return true; }
    if (f->BpMit) { *grund = T("Geht mit dem Spiel weg.", "Goes with the game."); return true; }   /* NEU 1.8 (Prüfung 654 B6): Backport, dessen Spiel mitgeht */
    if (f->Ps4TrMit && f->Ps5TrListe) { *grund = T("Geht mit deinem Trophäen-Fortschritt weg.", "Goes with your trophy progress."); return true; }   /* NEU 1.9 */
    if (f->Ps4TrMit) { *grund = T("Geht mit deinen PS4-Trophäen weg.", "Goes with your PS4 trophies."); return true; }   /* NEU 1.9: Liste eines PS4-Spiels */
    if (f->Teil != NULL && strcmp(f->Teil, "Spiel") != 0 && f->Gruppe && gruppe_gewaehlt(a, f->Gruppe)) { *grund = T("Geht mit dem Spiel weg.", "Goes with the game."); return true; }
    if (f->MitApp == 2 && f->ToolKachel && f->ToolKachel->Wahl) { *grund = T("Geht mit dem Spiel weg.", "Goes with the game."); return true; }   /* NEU 1.3 */
    /* NEU 1.0.7: Update/Zusatzinhalt nur zusammen mit dem Spiel */
    if (kern_nur_mit_spiel(KN, f)) { *grund = f->Kat == 6 || f->Kat == 7 ? T("Geht nur zusammen mit der App weg – wähle dafür die App.", "Goes only together with the app – select the app for that.") : T("Geht nur zusammen mit dem Spiel weg – wähle dafür das Spiel.", "Goes only together with the game – select the game for that."); return true; }
    /* NEU 1.0.7: ShadowMount-Kachel, deren Zeile "Spieldatei" gewählt ist */
    if (f->Quelle && f->Quelle[0]) FUER_ALLE(d) if (d->SmDatei && d->SmKachel == f && d->Wahl) { *grund = T("Geht mit der Spieldatei weg.", "Goes with the game file."); return true; }
    /* NEU 1.9 (Befund PS4-Trophäen 15.12.2026): Teil der PS4-Trophäen eines Kontos - rot dazu wie sonst "nur einzeln, endgültig weg" */
    if (f->Ps4TrKonto && !f->Ps4TrListe && f->Ps4TrSpiel) {   /* NEU 1.9 (16.12.2026): einzeln - PS5 Cleanup trägt das Spiel aus der Spiele-Liste aus; 2.1 (F-116): den Gesamtzähler sieht der Nutzer nicht mehr */
        const char *ps4 = T("PS4-Trophäen: PS5 Cleanup passt dabei auch die Trophäen-Übersicht der PS5 an, damit sie deine übrigen Trophäen weiter anzeigt.", "PS4 trophies: PS5 Cleanup also updates the PS5's trophy overview, so that it keeps showing your other trophies.");
        *grund = f->Rot ? VERB(TA, T("Nur einzeln wählbar – danach endgültig weg.", "Individually only – gone for good afterwards."), " ", ps4) : ps4;
    }
    else if (f->Ps4TrKonto && !f->Ps4TrListe) {
        const char *ps4 = T("PS4-Trophäen: Fortschritt aller PS4-Spiele und Trophäen-Gesamtzähler eines Kontos gehen nur zusammen – sonst kann die PS5 die Trophäen nicht mehr anzeigen.", "PS4 trophies: the progress of all PS4 games and the trophy totals of an account go only together – otherwise the PS5 can no longer show the trophies.");
        *grund = f->Rot ? VERB(TA, T("Nur einzeln wählbar – danach endgültig weg.", "Individually only – gone for good afterwards."), " ", ps4) : ps4;
    }
    else if (f->SmTipp) *grund = T("ShadowMount: Wird das Spiel gelöscht, verschwindet auch seine Kachel im Menü.", "ShadowMount: if the game is deleted, its tile disappears from the menu too.");
    else if (f->Jailbreak) *grund = kern_jb_hinweis(TA, f);   /* NEU 1.1 (Anforderungen 27.10.2026); 1.0.6 mit Namen (da_Chris86 29.10.2026) */
    else if (usb_app_teil(f)) *grund = T("USB-Laufwerk: geht mit dem Haken am Block der App mit – nie über „ganzen Bereich wählen“ und nie in der vollständigen Bereinigung.", "USB drive: goes with the tick on the app's block - never via \"select the whole area\" and never in the full cleanup.");   /* NEU 1.4 */
    else if (f->NurEinzeln && kern_cleanup_protokoll(f)) *grund = T("USB-Laufwerk: geht mit seiner Zeile – nie über „ganzen Bereich wählen“ und nie in der vollständigen Bereinigung.", "USB drive: goes with its row – never via \"select the whole area\" and never in the full cleanup.");
    else if (f->NurEinzeln && f->Ort == ORT_USB_LAUFWERK) *grund = (T("USB-Laufwerk: nur einzeln wählbar – nie über „ganzen Bereich wählen“ und nie in der vollständigen Bereinigung.", "USB drive: individually only – never via \"select the whole area\" and never in the full cleanup."));   /* NEU 1.0.6 */
    else if (f->NurEinzeln) *grund = T("Nur einzeln wählbar – nicht über „ganzen Bereich wählen“.", "Individually only – not via \"select the whole area\".");   /* NEU 1.1 */
    else if (f->Rot) *grund = T("Nur einzeln wählbar – danach endgültig weg.", "Individually only – gone for good afterwards.");   /* NEU 1.0.7 */
    return false;
}

/* ------------------------------------------------------------- Größen in der Anzeige */
static const char *groesse_kurz(arena *ar, groesse g) { return VERB(ar, g.Gekappt ? T("mind. ", "min. ") : "", kern_groesse_text(ar, g.Bytes)); }
static void plus(groesse *s, const groesse *g) { s->Bytes += g->Bytes; s->Dateien += g->Dateien; s->Ordner += g->Ordner; if (g->Gekappt) s->Gekappt = true; if (g->Lesefehler) s->Lesefehler = true; }

const char *ablauf_eintrag_groesse(ablauf *a, const eintrag *f)
{
    groesse *g = kern_eintrag_groesse_in(KN, TA, f, true);
    return g ? VERB(TA, "   ", groesse_kurz(TA, *g)) : "";
}
const char *ablauf_bereich_kopf(ablauf *a, int k)
{
    int n = 0; FUER_ALLE(f) if (f->Kat == k) n++;
    const char *t = VERB(TA, "[", zahl(TA, k), "] ", kern_kat_name(k), "   (", zahl(TA, n), eintraege(n));
    if (n > 0) {
        groesse sum = {0}; bool alleDa = true;
        FUER_ALLE(f) if (f->Kat == k && alleDa) { groesse *g = kern_eintrag_groesse_in(KN, TA, f, true); if (!g) alleDa = false; else plus(&sum, g); }
        if (alleDa) t = VERB(TA, t, " · ", groesse_kurz(TA, sum));
    }
    return VERB(TA, t, ")");
}
const char *ablauf_stand_text(ablauf *a)
{
    int n = 0; FUER_ALLE(f) if (f->Wahl) n++;
    const char *t = n == 0 ? T("Nichts ausgewählt.", "Nothing selected.") : VERB(TA, zahl(TA, n), eintraege(n), T(" ausgewählt.", " selected."));
    if (n > 0) {
        groesse sum = {0}; bool alleDa = true;
        FUER_ALLE(f) if (f->Wahl && alleDa) { groesse *g = kern_eintrag_groesse_in(KN, TA, f, true); if (!g) alleDa = false; else plus(&sum, g); }
        if (alleDa) t = VERB(TA, zahl(TA, n), eintraege(n), T(" ausgewählt (", " selected ("), groesse_kurz(TA, sum), ").");
    }
    /* statt "TESTMODUS - es wird nichts gelöscht." in 1.0.5 */
    if (KN->simulation) t = VERB(TA, sim_kurz(a), "  ", t);
    int hn = a->hg_n, hg = a->hg_gesamt;
    if (a->hintergrund && hg > 0 && hn < hg) t = VERB(TA, t, "   ", T("Größen werden ermittelt (", "Counting sizes ("), zahl(TA, hn), T(" von ", " of "), zahl(TA, hg), ") ...");
    return t;
}

/* ------------------------------------------------------------- Zusammenfassung (Arbeits-Faden) */
const char *ablauf_zusammenfassung(ablauf *a, bool komplett)
{
    pliste g = kern_gewaehlt(KN);
    const char *t = VERB(AR, T("Wird ENDGÜLTIG gelöscht: ", "Will be deleted PERMANENTLY: "), zahl(AR, g.n), eintraege(g.n), "\n");
    /* NEU 1.0.7 (Grundlage da_Chris86 31.10.2026 13:12, Punkt 5): vorneweg konkret, was endgültig weg ist */
    { const char *e = kern_endgueltig_satz(KN, AR); if (e[0]) t = VERB(AR, e, "\n\n", t); }
    /* NEU 2.0 (da_Chris86 28.12.2026 18:23): ist ein betroffenes Spiel noch offen, vorher sagen, dass PS5 Cleanup es schließt */
    {
        sliste ids = {0}; for (int i = 0; i < g.n; i++) kern_titel_sammeln(KN, AR, g.e[i], &ids);
        sliste o = kern_titel_offen(KN, AR, &ids);
        if (o.n && KN->simulation) t = VERB(AR, a_fmt(AR, T("HINWEIS: Noch offen: %s – würde vor dem Löschen geschlossen. Im Testmodus wird nichts geschlossen.",
                                                            "NOTE: Still open: %s – would be closed before deleting. In test mode nothing is closed."), kern_titel_namen(KN, AR, &o)), "\n\n", t);   /* Prüfung 768 P3-3 */
        else if (o.n) t = VERB(AR, a_fmt(AR, T("HINWEIS: Noch offen: %s – wird vor dem Löschen geschlossen. Was dort nicht gespeichert ist, geht verloren.",
                                            "NOTE: Still open: %s – will be closed before deleting. Anything not saved there will be lost."), kern_titel_namen(KN, AR, &o)), "\n\n", t);
    }
    for (int ki = 0; ki < KAT_ANZ; ki++) {
        int k = ALLE_KAT[ki], c = 0, pak = 0;
        mtab bl = mt_neu(false);
        for (int i = 0; i < g.n; i++) {
            eintrag *f = g.e[i];
            if (f->Kat != k) continue;
            if (f->Paket) { pak++; continue; }   /* NEU 1.0.8 (F3): getrennt gezählt wie im ersten Fenster */
            c++; mt_setze(AR, &bl, block_schluessel(AR, f), (void *)1);
        }
        if (c > 0) t = VERB(AR, t, "   - ", kern_kat_name(k), ": ", bereich_zahl(AR, k, bl.n, c), "\n");
        if (pak > 0) t = VERB(AR, t, T("   - Trophäen-Listen installierter Spiele: ", "   - Trophy lists of installed games: "), zahl(AR, pak), "\n");
    }
    int ext[4] = { 0, 0, 0, 0 }, smDatei = 0;
    /* NEU 1.0.8 (F2, da_Chris86s Bilder vom 04.11.2026): sind auf einem Speicher nur einzelne Dateien gewählt (z. B. drei Protokolle auf dem
     * USB-Laufwerk), nur diese Dateien nennen - "was darin liegt (Spiele, Ordner, Dateien)" klang nach dem ganzen Laufwerk */
    int nurDatei[4] = { 0, 0, 0, 0 }, dateiZahl[4] = { 0, 0, 0, 0 }, dn[4] = { 0, 0, 0, 0 };
    const char *dnamen[4] = { "", "", "", "" };
    for (int i = 0; i < g.n; i++) {
        eintrag *f = g.e[i];
        int o = f->Ort;
        if (f->Quelle[0]) { o = ORT_INTERN; for (int j = 0; j < f->Pfade.n; j++) if (!strcmp(f->Pfade.e[j], f->Quelle)) o = kern_pfad_ort(f->Quelle); }   /* Codex-Prüfung 28 */
        if (o >= 0 && o <= 3) ext[o]++;
        if (o >= 1 && o <= 3 && f->HatGroesse && f->Ordner == 0 && f->Dateien >= 1 && !f->Quelle[0] && f->Pfade.n > 0) {
            nurDatei[o]++; dateiZahl[o] += f->Dateien;
            for (int j = 0; j < f->Pfade.n && dn[o] < 5; j++) { const char *p = f->Pfade.e[j], *b = strrchr(p, '/'); dnamen[o] = VERB(AR, dnamen[o], dn[o] ? ", " : "", b ? b + 1 : p); dn[o]++; }
        }
        if (f->Quelle[0] && !f->PlSpiel) for (int j = 0; j < f->Pfade.n; j++) if (!strcmp(f->Pfade.e[j], f->Quelle)) { smDatei++; break; }   /* F-136: bei einem Playden-Spiel ist das nur der Starter */
    }
    if (smDatei > 0) t = VERB(AR, t, T("   davon ShadowMount-Spiele MIT Spieldatei: ", "   of these, ShadowMount games WITH game file: "), zahl(AR, smDatei), "\n");
    /* NEU 1.0.7 (da_Chris86 31.10.2026 19:56): installierte PS4-Spiele - welche gehen mit (ausdrücklich gewählt), wie viele bleiben */
    if (KN->PS4.n > 0) {
        kern_ps4_weg_setzen(KN);
        const char *weg = "", *weg_m = ""; int bleiben = 0;
        for (int i = 0; i < KN->PS4.n; i++) {
            const ps4_spiel *s = KN->PS4.e[i];
            if (!kern_ps4_installiert(s)) continue;
            if (mt_hat(&KN->PS4_WEG, VERB(AR, s->basis, "|", s->id))) { const char **w = kern_ps4_ueber_mount(s) ? &weg_m : &weg; *w = VERB(AR, *w, "      ", kern_ps4_zeile(AR, s), "\n"); }
            else bleiben++;
        }
        if (weg[0]) t = VERB(AR, t, T("   PS4-Spiele, die GELÖSCHT werden (installiertes Spiel weg, PKG neu installieren nötig):\n", "   PS4 games that will be DELETED (installed game gone, PKG must be installed again):\n"), weg);
        if (weg_m[0]) t = VERB(AR, t, T("   PS4-Spiele über PS4Mount, die aus dem Menü GELÖSCHT werden:\n", "   PS4 games via PS4Mount that will be DELETED from the menu:\n"), weg_m);   /* NEU 2.1 (F-133): nicht installiert - "neu installieren" wäre falsch */
        if (bleiben > 0) t = VERB(AR, t, T("   PS4-Spiele, die geschützt bleiben: ", "   PS4 games that stay protected: "), zahl(AR, bleiben), "\n");
    }
    /* 1.0.10 (14.11.2026) stand hier "Bleibt liegen (wird nie automatisch gelöscht): ... vermutete Ordner oder Sicherungskopien".
     * ENTFERNT 1.3 (da_Chris86 22.11.2026: "liegen geblieben muss auch weg"): die vollständige Bereinigung nimmt diese jetzt mit -
     * was bleibt, ist der Bereich Jailbreak (eigene Zeile unten) und ein behaltener Speicher ("Bleibt unverändert"). */
    if (komplett) t = VERB(AR, t, T("   Am Ende startet die PS5 neu.\n", "   At the end the PS5 restarts.\n"));   /* NEU 1.0.10 (da_Chris86 14.11.2026 12:10, PS5-Test: Absturz beim Start nach dem Löschen des Payload Managers) */
    /* NEU 1.0.6: je Speicher außerhalb der internen SSD */
    for (int o = ORT_M2; o <= ORT_USB_LAUFWERK; o++) {
        if (komplett && ext[o] == 0 && (o == ORT_M2 ? KN->m2Da : o == ORT_ERW ? KN->USB_SPEICHER : false))
            t = (VERB(AR, t, T("   Bleibt unverändert: ", "   Stays unchanged: "), kern_ort_name(o), "\n"));   /* 03.11.2026: keine Klammer in Klammer */
        if (!komplett && ext[o] > 0) {
            if (nurDatei[o] == ext[o])   /* NEU 1.0.8 (F2): nur einzelne Dateien */
                t = VERB(AR, o == ORT_USB_LAUFWERK ? T("Auf dem USB-Laufwerk", "On the USB drive") : o == ORT_M2 ? T("Auf der M.2-SSD", "On the M.2 SSD") : T("Auf dem erweiterten Speicher", "On the extended storage"),
                         T(" werden nur einzelne Dateien gelöscht (", ", only single files are deleted ("), zahl(AR, dateiZahl[o]), "): ", dnamen[o], dateiZahl[o] > dn[o] ? T(" und weitere", " and more") : "", ".\n\n", t);
            else
                t = VERB(AR, T("!!! ACHTUNG: ", "!!! WARNING: "), zahl(AR, ext[o]), eintraege(ext[o]), " ", ort_auf(o), nurDatei[o] > 0 ? T(" sind gewählt, darunter Ordner", " are selected, including folders") : T(" sind gewählt", " are selected"),
                         T(" – was in diesen Ordnern liegt (Spiele, Dateien), ist danach weg !!!\n\n", " – whatever is in these folders (games, files) will be gone !!!\n\n"), t);
        }
    }
    int gesp = 0, gesp11 = 0;
    bool selbst = false;
    FUER_ALLE(f) if (f->Gesperrt) {
        /* Codex-Prüfung 49: Spieldatei-Zeile nicht doppelt; PS5 Cleanup selbst geht bei der vollständigen Bereinigung zum Schluss mit */
        if (f->SmDatei || (f->Sich && f->Sich->folge)) continue;   /* Prüfung 779 P3-2: eine Sicherung zählt einmal */
        /* Codex-Prüfungen 49-53: PS5 Cleanup selbst nicht als Zahl - was davon bleibt, hängt an Kopien auf behaltenen Speichern
         * (kern_loeschen.c selbst_weg_erlaubt); hier nur ein Satz */
        if (komplett && kern_selbst_gesperrt(f)) { selbst = true; continue; }
        /* NEU 1.5 (PS5-Test 04.12.2026: zwei Testspiele gewählt, die Frage nannte „Bleibt (gesperrt): 2“ - gezählt waren PS5 Cleanups
         * eigene Einträge, die gar nicht gewählt waren): bei der Auswahl nur, was zu einem gewählten Spiel gehört (gleiche Gruppe) - der
         * Rest steht schon unter „Bleibt: alles nicht Angehakte“. Die vollständige Bereinigung zählt wie bisher alles. */
        if (!komplett) {
            bool dazu = false;
            if (f->Gruppe) for (int g = 0; g < KN->Funde.n && !dazu; g++) { eintrag *w = KN->Funde.e[g]; if (w->Wahl && w->Gruppe && h_gleich(w->Gruppe, f->Gruppe)) dazu = true; }
            if (!dazu) continue;
        }
        if (f->SperrGrund) gesp11++; else gesp++;
    }
    if (gesp > 0) t = VERB(AR, t, T("   Bleibt (Game Compressor arbeitet daran): ", "   Kept (Game Compressor is working on it): "), zahl(AR, gesp), "\n");
    if (gesp11 > 0) t = VERB(AR, t, T("   Bleibt (gesperrt, der Grund steht am Eintrag): ", "   Kept (locked, the reason is shown at the entry): "), zahl(AR, gesp11), "\n");   /* NEU 1.1 */
    if (selbst) t = VERB(AR, t, T("   PS5 Cleanup selbst wird zum Schluss entfernt – Kopien auf einem USB-Laufwerk, auf behaltener M.2 oder behaltenem erweitertem Speicher bleiben.\n",
                                  "   PS5 Cleanup itself is removed at the end – copies on a USB drive, on a kept M.2 or kept extended storage stay.\n"));   /* Codex-Prüfung 53 */
    if (!komplett) { const char *h = kern_speicher_hinweis(KN); if (h[0]) { while (*h == '\n') h++; t = VERB(AR, t, h, "\n"); } }
    t = VERB(AR, t, T("\nDas sind ", "\nThat is "), kern_groesse_satz(AR, a->GROSS), ".\n");
    t = VERB(AR, t, "\n", kern_kopplungs_text(KN), T("\nBenutzung auf eigene Gefahr – Gelöschtes ist endgültig weg.", "\nUse at your own risk – deleted data is gone for good."));
    /* NEU 1.1 */
    const char *sh = kern_selbstschutz_hinweis(KN, komplett);
    if (sh[0]) t = VERB(AR, t, "\n\n", sh);
    if (KN->simulation) t = VERB(AR, T("SIMULATION – es wird NICHTS gelöscht. So sähe es beim echten Löschen aus:\n\n", "SIMULATION – NOTHING will be deleted. This is how real deleting would look:\n\n"), t);
    return t;
}

/* ------------------------------------------------------------- Größen im Hintergrund */
typedef struct { ablauf *a; pthread_t t; volatile bool stopp; bool laeuft; volatile bool fertig; } hlauf;   /* fertig: NEU 1.5 */
static bool h_stopp(void *c) { return ((hlauf *)c)->stopp; }
static int h_ort(const eintrag *e) { int o = e->Quelle && e->Quelle[0] ? kern_pfad_ort(e->Quelle) : e->Ort; return o >= 0 && o < 4 ? o : ORT_INTERN; }   /* wo die Bytes liegen (ShadowMount: die Spieldatei) */
static void h_fertig(void *c, eintrag *e)
{
    hlauf *h = c;
    if (h->stopp) return;
    h->a->hg_n++; if (e) h->a->hg_lw_n[h_ort(e)]++;
    if (h->a->groesse_neu) h->a->groesse_neu(h->a->groesse_ctx);
}
static void *h_lauf(void *c)
{
    hlauf *h = c;
    basis_zaehlt = 1;
    zugriff_bremse_hier = 1;      /* NEU 1.0.7: kern_groessen_im_hintergrund fängt jedes Anhalten auf */
    kern_groessen_im_hintergrund(h->a->K, h_stopp, h, h_fertig, h);
    zugriff_bremse_hier = 0;
    basis_zaehlt = 0;
    if (!h->stopp) { h->a->hg_n = h->a->hg_gesamt; for (int o = 0; o < 4; o++) h->a->hg_lw_n[o] = h->a->hg_lw_ges[o]; if (h->a->groesse_neu) h->a->groesse_neu(h->a->groesse_ctx); }
    __atomic_store_n(&h->fertig, true, __ATOMIC_RELEASE);   /* NEU 1.5 */
    return NULL;
}
void ablauf_hintergrund_starten(ablauf *a)
{
    ablauf_hintergrund_anhalten(a);
    if (!ablauf_verbunden(a) || KN->Funde.n == 0) return;
    hlauf *h = calloc(1, sizeof *h); h->a = a;
    a->hg_n = 0; a->hg_gesamt = KN->Funde.n;
    { int g[4] = { 0, 0, 0, 0 }; for (int i = 0; i < KN->Funde.n; i++) g[h_ort(KN->Funde.e[i])]++; for (int o = 0; o < 4; o++) { a->hg_lw_n[o] = 0; a->hg_lw_ges[o] = g[o]; } }
    a->hintergrund = h;
    if (basis_faden(&h->t, h_lauf, h) == 0) h->laeuft = true;   /* 1.0.6 Fix: mit ausreichend Stapel */ else { a->hintergrund = NULL; free(h); }
}
/* NEU 1.0.8 (Arbeitsplan 3.4): Löschen nach dem laufenden Eintrag anhalten. Wirkt nur zwischen zwei Einträgen (kern_loeschen.c) - der
 * laufende Eintrag wird immer fertig. Danach keine Selbstentfernung und keine alten Protokolle; was übrig ist, sagt das Protokoll. */
/* Codex-Prüfung 89: Annehmen des Wunsches (Oberfläche) und Schließen des Fensters (Löschfaden) sind gegeneinander gesperrt - sonst
 * konnte die Oberfläche "Wird angehalten" sagen, während der Lauf schon an der letzten Prüfung vorbei war (und PS5 Cleanup sich entfernte) */
static pthread_mutex_t anhalt_m = PTHREAD_MUTEX_INITIALIZER;
bool ablauf_loeschen_anhalten(ablauf *a)
{
    pthread_mutex_lock(&anhalt_m);
    bool ok = a->anhaltbar;
    if (ok) KN->anhalten = true;
    pthread_mutex_unlock(&anhalt_m);
    return ok;
}
/* Hält die Zählung an und wartet, bis ihr Faden wirklich weg ist - erst danach geht es zum Löschen weiter. */
void ablauf_hintergrund_anhalten(ablauf *a)
{
    hlauf *h = a->hintergrund; a->hintergrund = NULL;
    if (!h) return;
    h->stopp = true;
    if (h->laeuft && !pthread_equal(h->t, pthread_self())) {
        /* NEU 1.5 (PS5-Test da_Chris86 05.12.2026: "Wird vorbereitet ..." über 7 Minuten, ohne Text, ohne Zeile im Protokoll): nicht stumm
         * warten - nach 2 s sagt der Bildschirm, worauf gewartet wird, nach 5 s und dann alle 30 s steht im Protokoll, wie lange schon und
         * welcher Eintrag gerade gezählt wird. Gewartet wird weiter bis zum Ende des Fadens (er arbeitet mit den Einträgen der Liste). */
        struct timespec t0, t1; clock_gettime(CLOCK_MONOTONIC, &t0);
        long naechste = 5; bool gezeigt = false;
        while (!__atomic_load_n(&h->fertig, __ATOMIC_ACQUIRE)) {
            struct timespec w = { 0, 100L * 1000000L }; nanosleep(&w, NULL);
            clock_gettime(CLOCK_MONOTONIC, &t1); long s = (long)(t1.tv_sec - t0.tv_sec);
            if (s >= 2 && !gezeigt) { gezeigt = true; stand(a, T("Größenzählung wird angehalten …", "Stopping the size count …"), ABLAUF_UNBESTIMMT); }
            if (s >= naechste) {
                const char *e = KN ? __atomic_load_n(&KN->ZAEHLT_TEXT, __ATOMIC_ACQUIRE) : NULL;
                logz(a, VERB(AR, TP("Warte, bis die Größenzählung anhält: seit ", "Waiting for the size count to stop: for "), a_fmt(AR, "%ld s", s),
                             e ? TP(" – zählt gerade: ", " – currently counting: ") : "", e ? e : ""));
                naechste = s + 30;
            }
        }
        pthread_join(h->t, NULL);
        if (gezeigt) {
            clock_gettime(CLOCK_MONOTONIC, &t1);
            logz(a, VERB(AR, TP("Größenzählung angehalten nach ", "Size count stopped after "), a_fmt(AR, "%ld s", (long)(t1.tv_sec - t0.tv_sec)), "."));
            stand(a, NULL, 0);
        }
    }
    free(h);
}

/* ------------------------------------------------------------- GroesseErmitteln */
static void groesse_stand(void *c, long long b, int n)
{
    ablauf *a = c;
    stand(a, VERB(AR, T("Zähle nur die Größe – es wird noch NICHTS gelöscht … bisher ", "Only counting the size – NOTHING is deleted yet ... so far "), kern_groesse_text(AR, b),
                  " (", kern_zahl_n0(AR, n), n == 1 ? T(" Datei", " file") : T(" Dateien", " files"), ")"), ABLAUF_BALKEN_GLEICH);   /* NEU 1.5: Einzahl; 1.9 (Übersetzungsprüfung 22.12.): "12 GB (5 Dateien)" statt eines unübersetzten " in " - passt in jeder Sprache */
}
static void groesse_ermitteln(ablauf *a)
{
    bool fehlt = false;
    FUER_ALLE(f) if (f->Wahl && !fehlt) for (int j = 0; j < f->Pfade.n; j++) if (!kern_pfad_gezaehlt(KN, f->Pfade.e[j])) { fehlt = true; break; }
    if (!fehlt) stand(a, T("Die Größe der Auswahl wird zusammengerechnet …", "Adding up the size of the selection …"), ABLAUF_UNBESTIMMT);   /* NEU 1.5 */
    if (fehlt) {
        logz(a, TP("Zähle, wie viel gewählt ist (noch wird NICHTS gelöscht – danach kommt die Abschlussfrage) ...", "Counting the selection (NOTHING is deleted yet – the final question comes next) ..."));
        stand(a, T("Zähle nur die Größe – es wird noch NICHTS gelöscht …", "Only counting the size – NOTHING is deleted yet ..."), ABLAUF_UNBESTIMMT);
    }
    KN->GroesseStand = groesse_stand; KN->groesse_ctx = a;
    a->abbrechbar = fehlt;
    VERSUCHE { a->GROSS = kern_ermittle_groessen(KN); }
    FANGE { a->abbrechbar = false; KN->GroesseStand = NULL; WEITERWERFEN(); } ENDE_VERSUCHE;
    a->abbrechbar = false;
    KN->GroesseStand = NULL;
    if (fehlt) stand(a, NULL, 0);
    if (KN->abbruch) wirf(AUSN_ABBRUCH, "");
    logz(a, VERB(AR, TP("Ausgewählt: ", "Selected: "), kern_groesse_satz(AR, a->GROSS), "."));
}

/* ------------------------------------------------------------- LoescheJetzt */
/* string.Length / Substring zählen UTF-16-Einheiten */
static int net_laenge(const char *s) { int n = 0; const unsigned char *p = (const unsigned char *)s; while (*p) { uint32_t c = utf8_naechstes(&p); n += c >= 0x10000 ? 2 : 1; } return n; }
static const char *net_anfang(arena *ar, const char *s, int n)
{
    const unsigned char *p = (const unsigned char *)s; int z = 0;
    while (*p) { const unsigned char *v = p; uint32_t c = utf8_naechstes(&p); int w = c >= 0x10000 ? 2 : 1; if (z + w > n) { p = v; break; } z += w; }
    return a_kopie_n(ar, s, (size_t)(p - (const unsigned char *)s));
}
typedef struct { ablauf *a; bool groessenDa; long long gesamt, erledigt; const eintrag *vorher; } fstand;
static void fortschritt(void *c, int i, int n, const eintrag *f)
{
    fstand *s = c; ablauf *a = s->a;
    if (s->vorher && s->vorher->HatGroesse) s->erledigt += s->vorher->Bytes;
    s->vorher = f;
    const char *name = net_laenge(f->Text) > 70 ? VERB(AR, net_anfang(AR, f->Text, 67), "...") : f->Text;
    const char *t = VERB(AR, KN->simulation ? T("SIMULATION · prüfe Eintrag ", "SIMULATION · checking entry ") : T("Lösche Eintrag ", "Deleting entry "), zahl(AR, i), T(" von ", " of "), zahl(AR, n),
                         (s->groessenDa && s->gesamt > 0) ? VERB(AR, "  ·  ", kern_groesse_text(AR, s->erledigt), T(" von ", " of "), kern_groesse_text(AR, s->gesamt)) : "", "  ·  ", name);
    double wert = n > 0 ? (i - 1) * 100.0 / n : 0;   /* NEU 1.1 (16.11.2026): fertige Einträge, wie "Eintrag i von n" (vorher Anteil der Größe) */
    /* NEU 1.0.8 (4.5) - Codex-Prüfung 76: die Oberfläche liest die Angaben in einem anderen Faden; lf_seq ist ungerade, solange sie
     * geschrieben werden (die Oberfläche nimmt dann den Stand beim nächsten Bild). Frei geräumt: nur, was wirklich weg ist (FREI_BISHER). */
    unsigned q = a->lf_seq;
    __atomic_store_n(&a->lf_seq, q + 1u, __ATOMIC_RELAXED);
    __atomic_thread_fence(__ATOMIC_RELEASE);
    __atomic_store_n(&a->lf_frei, (long long)KN->FREI_BISHER, __ATOMIC_RELAXED);
    __atomic_store_n(&a->lf_gesamt, (s->groessenDa && s->gesamt > 0) ? s->gesamt : -1LL, __ATOMIC_RELAXED);
    __atomic_store_n(&a->lf_f, f, __ATOMIC_RELAXED);
    __atomic_store_n(&a->lf_n, n, __ATOMIC_RELAXED);
    __atomic_store_n(&a->lf_nr, i, __ATOMIC_RELAXED);
    __atomic_store_n(&a->lf_fehler, (int)KN->FEHLER_ZAHL, __ATOMIC_RELAXED);   /* Codex-Prüfung 77: Fehler bis vor diesen Eintrag */
    __atomic_store_n(&a->lf_unv, KN->UNVERAENDERT.n, __ATOMIC_RELAXED);
    __atomic_store_n(&a->lf_seq, q + 2u, __ATOMIC_RELEASE);
    stand(a, t, wert);
}

static void bremse_melden(ablauf *a);   /* NEU 1.0.7, unten */
/* NEU 2.1 (F-126, Prüfung 814 P2-1): das Nachschauen nach dem Löschen - wie beim Auftrag "Nachschauen" nie eine Liste, solange die installierten Spiele ausgeblendet sind
 * oder zwischendurch ausgeblendet waren (ihre Daten sähen sonst wie Reste aus). false = keine Liste, gemeldet */
static bool neu_nachschauen(ablauf *a)
{
    if (!a->sichtbar) { kern_suche_funde(KN); return true; }
    for (volatile int i = 0; i < 3; i++) {
        if (!a->sichtbar(a->sichtbar_ctx, 5)) return false;
        a->sichtbar(a->sichtbar_ctx, 1);
        VERSUCHE { kern_suche_funde(KN); } FANGE { a->sichtbar(a->sichtbar_ctx, 2); WEITERWERFEN(); } ENDE_VERSUCHE;
        if (a->sichtbar(a->sichtbar_ctx, 2)) return true;
        logz(a, TP("Während des Nachschauens hat ein anderes Programm die installierten Spiele kurz ausgeblendet.", "Another program briefly hid the installed games during the scan."));
    }
    a->sichtbar(a->sichtbar_ctx, 3);
    return false;
}
static void loesche_jetzt(ablauf *a)
{
    /* NEU 1.0.7: direkt vor dem ersten Löschen (vor_loeschen - die PS5-App beginnt dort das Protokoll, bis 02.11.2026 stand hier die
     * Datenbank-Sicherung). Meldet es false, wird nichts gelöscht */
    /* NEU 1.0.5: "Eintrag i von n" (und GB, wenn die Größen bekannt sind) - nur Anzeige */
    fstand fs = { a, true, 0, 0, NULL };
    int rm_n = 0;   /* NEU 1.0.7: für die Rückmeldung per QR-Code (nur die Zahl) */
    int lf_n0 = 0;  /* NEU 1.0.9 (PS5-Test da_Chris86 09.11.2026 16:09: "1 von 49", danach "11 von 48"): wie der Kern zählen - eine
                     * ShadowMount-Spieldatei (SmDatei) geht mit ihrer Kachel und ist kein eigener Schritt (kern_gewaehlt) */
    FUER_ALLE(f) if (f->Wahl) { rm_n++; if (!f->SmDatei) lf_n0++; if (!f->HatGroesse) fs.groessenDa = false; else fs.gesamt += f->Bytes; }
    a->lf_nr = 0; a->lf_n = lf_n0; a->lf_f = NULL; a->lf_frei = 0; a->lf_gesamt = fs.groessenDa && fs.gesamt > 0 ? fs.gesamt : -1;   /* NEU 1.0.8 (4.5) */
    /* NEU 1.4 (PS5-Test da_Chris86 25.11.2026 21:41: zwischen "2 Sekunden halten" und dem Ablauf kam eine Seite mit Protokoll und "Es wird noch
     * nichts gelöscht - vorher kommt immer die Abschlussfrage"): ab der Antwort gilt "Löschen läuft" - die Oberfläche zeigt gleich die Löschseite.
     * Anhalten geht erst, wenn der Kern beginnt (anhaltbar). */
    a->loescht = true;
    if (a->vor_loeschen && !a->vor_loeschen(a->vor_loeschen_ctx)) {
        a->loescht = false;
        logz(a, TP("Es wurde NICHTS gelöscht.", "NOTHING was deleted."));
        kern_sm_zuruecksetzen(KN); liste_neu(a); ablauf_hintergrund_starten(a);
        return;
    }
    stand(a, KN->simulation ? T("SIMULATION – es wird nichts gelöscht …", "SIMULATION – nothing is deleted ...") : T("Lösche … (große Spiele können etwas dauern)", "Deleting ... (large games can take a while)"), 0);
    KN->Fortschritt = fortschritt; KN->fortschritt_ctx = &fs;
    memset(&a->rm_frei, 0, sizeof a->rm_frei);
    logz(a, "");
    static _Thread_local ergebnis erg;          /* (über longjmp hinweg gültig) */
    static _Thread_local bool rm_ab;            /* NEU 1.0.7 (Codex-Prüfung 69): Abbruch über Ausnahme (z. B. Speicherbremse) */
    rm_ab = false;
    memset(&erg, 0, sizeof erg);
    /* NEU 1.0.7 (Gegenprüfung 03.11.2026): ungünstig vorbelegen - endet der Lauf über eine Ausnahme, zeigt der QR-Code "abgebrochen" statt
     * eines alten Stands; der normale Schluss überschreibt es */
    a->rm_da = true; a->rm_abgebrochen = true; a->rm_gewaehlt = rm_n; a->rm_fehler = 1; a->rm_teilweise = a->rm_geschuetzt = a->rm_unveraendert = 0;
    a->loescht = true;
    KN->RM_FEHLER_N = 0; KN->RM_SCHRITT[0] = 0; KN->RM_CODE[0] = 0; KN->RM_ERFASSEN = true;   /* NEU 1.0.7: QR-Rückmeldung */
    KN->RM_PROG.z = 0; KN->RM_OK.z = 0;   /* NEU 1.0.10: Programme der Fehler, erfolgreiche Wege */
    KN->FEHLER_ZAHL = 0; KN->FREI_BISHER = 0;   /* NEU 1.0.8 (Codex-Prüfung 76): Anzeige "Löschen läuft" */
    pthread_mutex_lock(&anhalt_m); KN->anhalten = false; a->anhaltbar = true; pthread_mutex_unlock(&anhalt_m);   /* NEU 1.0.8 (3.4): ein alter Wunsch gilt nicht für diesen Lauf */
    ablauf_lesefehler_ausgeben(a);   /* NEU 2.1: was noch vom Zählen der Größen dasteht - danach nur abgelehnte Schritte dieses Laufs */
    VERSUCHE { erg = kern_fuehre_loeschung(KN, NULL, NULL); }   /* 1.6: Rückfrage sm_frage entfernt (seit 1.1.1 nie mehr aufgerufen) */
    FANGE {
        if (ausn_art != AUSN_ABBRUCH) { pthread_mutex_lock(&anhalt_m); a->anhaltbar = false; pthread_mutex_unlock(&anhalt_m); a->loescht = false; KN->RM_ERFASSEN = false; KN->Fortschritt = NULL; WEITERWERFEN(); }
        /* kann heute nicht vorkommen (Abbrechen ist beim Löschen gesperrt) - aber dann ehrlich melden */
        memset(&erg, 0, sizeof erg); erg.Fehler = 1; rm_ab = true;
        logz(a, TP("Löschen wurde unterbrochen – ein Teil kann schon gelöscht sein. Bitte das Protokoll prüfen.", "Deleting was interrupted – part may already be deleted. Please check the log."));
        if (zugriff_speicher_gebremst) bremse_melden(a);   /* NEU 1.0.7: Grund nennen */
    } ENDE_VERSUCHE;
    basis_wo_setzen(NULL, NULL, NULL);
    ablauf_lesefehler_ausgeben(a);
    {   /* NEU 1.8 (Arbeitsplan Punkt 1): Speicher nach jedem Löschdurchgang - mit dem Schritt, bei dem der Höchststand entstand */
        char w[280]; basis_spitze_wo(w, sizeof w, SP_EN);
        logz(a, a_fmt(AR, TP("Löschen fertig: Arbeitsspeicher %.0f MB, Höchststand %.0f MB%s%s", "deleting finished: memory %.0f MB, peak %.0f MB%s%s"),
                      basis_speicher_belegt() / 1048576.0, basis_speicher_spitze() / 1048576.0, w[0] ? TP(" – bei: ", " – at: ") : "", w));
    }
    pthread_mutex_lock(&anhalt_m); a->anhaltbar = false; bool gewuenscht = KN->anhalten; pthread_mutex_unlock(&anhalt_m);   /* Codex-Prüfung 89 */
    a->loescht = false;
    /* Codex-Prüfung 75: kam der Wunsch erst während des letzten Eintrags (oder danach), gilt er trotzdem - auch dann keine Selbstentfernung
     * und keine alten Protokolle */
    if (gewuenscht && !erg.Angehalten && !erg.Abgebrochen && !rm_ab) {
        erg.Angehalten = true;
        logz(a, TP("Angehalten auf deinen Wunsch – da lief schon der letzte Eintrag, übrig ist nichts.", "Stopped at your request – the last entry was already running, nothing is left."));
    }
    KN->RM_ERFASSEN = false;
    KN->Fortschritt = NULL;
    stand(a, "", ABLAUF_BALKEN_GLEICH);
    if (erg.Abgebrochen) {
        a->rm_gewaehlt = rm_n; a->rm_fehler = erg.Fehler; a->rm_teilweise = erg.Teilweise; a->rm_geschuetzt = erg.Geschuetzt; a->rm_unveraendert = erg.Unveraendert; a->rm_abgebrochen = true; a->rm_da = true;   /* NEU 1.0.7 */
        if (KN->SM_STOP_GESENDET) logz(a, TP("Abgebrochen – nichts gelöscht. ShadowMount hat das Stopp-Signal erhalten – zum Weiterspielen neu laden.", "Cancelled – nothing deleted. ShadowMount received the stop signal – load it again to keep playing."));
        else if (erg.Spaet) logz(a, TP("Abgebrochen – nichts gelöscht. Programme im Hintergrund oder ein offenes Spiel können dabei schon geschlossen worden sein.", "Cancelled – nothing deleted. Background programs or an open game may already have been closed."));   /* Prüfung 815 P3 */
        else logz(a, TP("Abgebrochen – nichts verändert.", "Cancelled – nothing changed."));
        kern_sm_zuruecksetzen(KN); return;
    }
    stand(a, "", 100);
    /* NEU 28.10.2026 (da_Chris86): PS5 Cleanup ganz zum Schluss selbst entfernen - vollständige Bereinigung ohne Frage,
     * Auswahl auf Nachfrage. Nur wenn alles andere fehlerfrei durchlief (sonst wird PS5 Cleanup evtl. noch gebraucht). */
    const char *selbst_text = "";
    bool sm2 = a->selbst_modus == 1 && a->leeren_m2, susb = a->selbst_modus == 1 && a->leeren_usb;   /* Codex-Prüfung 28 */
    /* NEU 03.11.2026 (da_Chris86 17:51): vollständige Bereinigung - alte Protokolle auf der Konsole mit (nie auf dem USB-Laufwerk, nie dieses) */
    /* 1.4 (da_Chris86 25.11.2026: "Das letztgespeicherte, fertig"): auch nach der eigenen Auswahl - auf der Konsole bleibt nur das Protokoll
     * dieses Laufs (liegt es auf dem USB-Laufwerk, keins); vorher sammelte sich bei jedem Löschen eine Datei an */
    /* NEU 1.7 (da_Chris86 08.12.2026 21:53 "2 behalten", wie schon am 06.12.: ältere Protokolle sollen bleiben, man soll auf sie
     * zurückgreifen können und löscht sie bei Bedarf selbst - sie stehen in der Liste): nach einer AUSWAHL bleiben sie (25.11. damit
     * aufgehoben). Nur die vollständige Bereinigung nimmt sie weiter mit (Konsole so leer wie möglich, 22.11.; steht in ihrer Übersicht). */
    if (a->selbst_modus == 1 && erg.Fehler == 0 && !erg.Angehalten) {
        KN->RM_SCHRITT[0] = 0; KN->RM_CODE[0] = 0; KN->RM_ERFASSEN = true;   /* NEU 1.0.7: QR-Rückmeldung */
        int pf = kern_alte_protokolle_weg(KN, a->leeren_m2);   /* Prüfung 653 B1 */
        KN->RM_ERFASSEN = false;
        if (pf > 0) kern_rm_fehler_dazu(KN, "datei", "rest");
        erg.Fehler += pf; KN->LETZT_FT = KN->LETZT_FT < 0 ? KN->LETZT_FT : KN->LETZT_FT + pf;   /* Prüfung 679 (A-2): auch das zählt für "kein Fehler" am Ende */
    }
    if (a->selbst_modus && kern_selbst_da(KN, sm2, susb)) {
        if (erg.Angehalten) {   /* NEU 1.0.8 (3.4) */
            selbst_text = erg.Rest > 0 ? T("PS5 Cleanup bleibt, weil du angehalten hast – so kannst du später weitermachen.", "PS5 Cleanup stays because you stopped – so you can continue later.")
                                       : T("PS5 Cleanup bleibt, weil du angehalten hast.", "PS5 Cleanup stays because you stopped.");
            logz(a, selbst_text);
        } else if (erg.Fehler > 0) {
            selbst_text = T("PS5 Cleanup bleibt, weil Fehler aufgetreten sind – so kannst du es nochmal versuchen.", "PS5 Cleanup stays because errors occurred – so you can try again.");
            logz(a, selbst_text);
        } else if (a->selbst_modus != 1 && (erg.Unveraendert > 0 || erg.Teilweise > 0)) {
            /* NEU 1.0.10 (PS5-Test 13.11.2026 11:56, Hitman: alles blieb unverändert, trotzdem kam "Löschung abgeschlossen - PS5 Cleanup jetzt
             * auch entfernen?"): bei der Auswahl bleibt PS5 Cleanup ohne Frage, wenn etwas Gewähltes unverändert oder nur teilweise entfernt
             * blieb - es wird vielleicht noch gebraucht. Die vollständige Bereinigung bleibt wie entschieden (28.10.: geht ohne Frage mit). */
            selbst_text = T("PS5 Cleanup bleibt, weil nicht alles Gewählte entfernt wurde (Grund steht oben) – so kannst du es nochmal versuchen.",
                            "PS5 Cleanup stays because not everything selected was removed (reason above) – so you can try again.");
            logz(a, selbst_text);
        } else {
            bool weg = a->selbst_modus == 1
                || frage_wahl(a, T("Löschung abgeschlossen.\n\nPS5 Cleanup jetzt auch entfernen (Programm, eigene Daten und Kachel)?\n\nBEHALTEN: PS5 Cleanup bleibt für die nächste Bereinigung.\n\nENTFERNEN: PS5 Cleanup löscht sich jetzt selbst.",
                                     "Deletion finished.\n\nRemove PS5 Cleanup too now (program, its data and tile)?\n\nKEEP: PS5 Cleanup stays for the next cleanup.\n\nREMOVE: PS5 Cleanup deletes itself now."),
                              "PS5 Cleanup", T("Behalten", "Keep"), T("Entfernen", "Remove"));
            if (weg) {
                logz(a, TP("Entferne PS5 Cleanup selbst ...", "Removing PS5 Cleanup itself ..."));
                if (a->vor_selbstweg) a->vor_selbstweg(a->vor_selbstweg_ctx);   /* NEU 1.0.7: Protokoll vorher auf den Stick */
                int f = selbst_entfernen_sicher(a, sm2, susb);   /* Prüfung 733 P3-7 */
                if (f > 0) kern_rm_fehler_dazu(KN, "selbst", "app");
                a->loescht = false;
                erg.Fehler += f; KN->LETZT_FT = KN->LETZT_FT < 0 ? KN->LETZT_FT : KN->LETZT_FT + f;   /* Prüfung 681 (A-2) */
                selbst_text = f == 0 ? (KN->simulation ? T("PS5 Cleanup würde sich jetzt selbst entfernen.", "PS5 Cleanup would now remove itself.")
                                                       : T("PS5 Cleanup hat sich selbst entfernt.", "PS5 Cleanup has removed itself."))
                                     : T("PS5 Cleanup konnte sich nicht ganz selbst entfernen – siehe Protokoll.", "PS5 Cleanup could not remove itself completely – see log.");
                /* Codex-Prüfung 32: Sony hat die eigene Kachel nicht ausgetragen - dann nicht "ganz entfernt" melden */
                /* NEU 1.0.6 (da_Chris86 29.10.2026 23:08): Kachel + Startordner entfernt der Hintergrundteil nach dem Beenden -
                 * "vollständig entfernt" meldet erst er, nachdem er es geprüft hat (Benachrichtigung + Kernel-Protokoll) */
                if (f == 0 && KN->SELBST_UEBERGEBEN)
                    selbst_text = T("PS5 Cleanup hat seine Dateien entfernt. Die Kachel wird entfernt, gleich nachdem du ✕ oder ○ gedrückt hast – danach kommt eine Benachrichtigung.",
                                    "PS5 Cleanup has removed its files. The tile is removed right after you press ✕ or ○ – a notification follows.");   /* da_Chris86 30.10.2026 09:07 */
                if (f == 0 && sl_enthaelt(&KN->GEISTER, "PS5 Cleanup"))
                    selbst_text = ((KN->simulation ? T("PS5 Cleanup würde seine Dateien entfernen – die eigene Kachel bliebe im Menü sichtbar.", "PS5 Cleanup would remove its files – its tile would stay visible in the menu.")
                                                                         : T("PS5 Cleanup hat seine Dateien entfernt – die eigene Kachel bleibt im Menü sichtbar.", "PS5 Cleanup has removed its files – its tile stays visible in the menu.")));
                logz(a, selbst_text);
            }
        }
    }
    /* NEU 1.0.10 (Codex-Prüfung 149): letzte Kontrolle für alles danach (eigene Kopien prüfen, alte Protokolle, Selbstentfernung) - kam
     * PS5 Cleanup nach einem Besitzer-Wechsel nicht zu seinen Rechten zurück, heißt es nie "alles gelöscht" */
    if (zugriff_rechte_kaputt && erg.Fehler == 0) {
        erg.Fehler = 1; KN->LETZT_FT = KN->LETZT_FT < 0 ? KN->LETZT_FT : KN->LETZT_FT + 1;   /* Prüfung 681 (A-2) */
        strcpy(KN->RM_SCHRITT, "datei"); strcpy(KN->RM_CODE, "g-rechte");
        kern_rm_fehler_dazu(KN, "datei", "sonst");
        logz(a, TP("SICHERHEITSSTOPP: Nach dem Wechsel auf den Benutzer eines Programms bekam PS5 Cleanup seine Rechte nicht zurück. Bitte PS5 Cleanup beenden und neu starten.",
                  "SAFETY STOP: after switching to an app's user, PS5 Cleanup did not get its rights back. Please close PS5 Cleanup and start it again."));
    }
    logz(a, "");
    const char *kopf, *kopf_meldung, *frei;
    const char *smtext = erg.SmText ? erg.SmText : "";
    if (KN->simulation) {
        kopf = erg.Fehler == 0 ? T("SIMULATION fertig – es wurde NICHTS gelöscht. So wäre es beim echten Löschen gelaufen.", "SIMULATION done – NOTHING was deleted. This is how real deleting would have gone.")
                               : VERB(AR, T("SIMULATION fertig – es wurde NICHTS gelöscht. Beim echten Löschen gäbe es ", "SIMULATION done – NOTHING was deleted. Real deleting would have "), zahl(AR, erg.Fehler), T(" Fehler – siehe Protokoll.", " error(s) – see log."));
        kopf_meldung = kopf;
        const char *ft = kern_freigeraeumt_text(AR, erg.Frei);       /* "Freigeräumt: ..." */
        const char *nach = strchr(ft, ':');
        frei = VERB(AR, T("Würde freigeräumt", "Would be freed"), nach ? nach : "");
    } else {
        kopf = erg.Fehler == 0 ? T("Fertig – alles Ausgewählte ist gelöscht.", "Done – everything selected has been deleted.")
                               : VERB(AR, T("Fertig, aber mit ", "Done, but with "), zahl(AR, erg.Fehler), T(" Fehler(n) – siehe oben.", " error(s) – see above."));
        kopf_meldung = erg.Fehler == 0 ? kopf : VERB(AR, T("Fertig, aber mit ", "Done, but with "), zahl(AR, erg.Fehler), T(" Fehler(n) – siehe Protokoll.", " error(s) – see log."));
        frei = kern_freigeraeumt_text(AR, erg.Frei);
    }
    /* NEU 1.0.6 (da_Chris86 28.10.2026): Ein Eintrag, dessen Kachel Sony nicht entfernt hat, gilt nicht als ganz entfernt */
    if (erg.Teilweise > 0 && erg.Fehler == 0) {
        const char *tw = VERB(AR, zahl(AR, erg.Teilweise), erg.Teilweise == 1 ? T(" Eintrag wurde nur teilweise entfernt", " entry was only partly removed")
                                                                            : T(" Einträge wurden nur teilweise entfernt", " entries were only partly removed"),
                              (T(" – was übrig ist, steht im Protokoll.", " – the log shows what is left.")));   /* PS5-Test 03.11.2026: nicht immer eine Kachel */
        if (KN->simulation) kopf = kopf_meldung = VERB(AR, T("SIMULATION fertig – es wurde NICHTS gelöscht. ", "SIMULATION done – NOTHING was deleted. "), T("Beim echten Löschen: ", "Real deleting: "), tw);
        else kopf = kopf_meldung = VERB(AR, T("Fertig – aber ", "Done – but "), tw);
    }
    /* NEU 1.0.8 (PS5-Test 07.11.2026 17:40, da_Chris86: "ps5 upload wurde nicht sauber entfernt"): blieb ein Eintrag unverändert (Sony lehnt
     * ab, die Kachel bleibt, Einbindung unklar), stand oben trotzdem "alles Ausgewählte ist gelöscht" mit grünem Haken - jetzt ehrlich, wie
     * viele sich nicht ganz entfernen ließen (kein Fehler, aber orange wie "teilweise"). Codex-Prüfung 118 (P2): nicht "blieb unverändert" -
     * hat Sony einen Auftrag angenommen, kann Sony Dateien noch im Hintergrund entfernen. Der Vergleichsmodus 1.0.6 der Tests behält den
     * alten Text. */
    /* Codex-Prüfung 202 (4): auch was der PS4-Schutz zurückgehalten hat, ist nicht gelöscht - dann nie "alles Ausgewählte ist gelöscht" */
    const int zurueck = erg.Unveraendert + erg.Geschuetzt;
    const bool unv = zurueck > 0 && erg.Fehler == 0 && erg.Teilweise == 0;
    /* NEU 1.5 (#587: "Fertig – aber 1 Eintrag ließ sich nicht ganz entfernen" las sich wie ein Fehler, dabei hatte nur der PS4-Schutz
     * etwas behalten): hat NUR der PS4-Schutz etwas zurückgehalten, sagt der Kopf genau das. Codex-Prüfung 594 (P2): die Ergebnisseite bleibt
 * wie bisher (der behaltene Eintrag steht dort mit Grund) - ok bleibt false, nie "Alles gelöscht" */
    const bool nur_schutz = unv && erg.Unveraendert == 0;
    /* NEU 1.8 (#1637-Test 13.12.2026): blieb ALLES Ausgewählte, stand oben trotzdem "alles andere ist gelöscht" - dann ehrlich "nichts gelöscht" */
    /* Prüfung 671 P2: wie der Kern zählen (lf_n0 - eine ShadowMount-Spieldatei geht mit ihrer Kachel); P3: "von der Auswahl", denn alte Protokolle
     * und die Selbstentfernung können trotzdem gelaufen sein */
    const char *vorn_rest = zurueck >= lf_n0 ? T("Fertig – nichts von der Auswahl ist gelöscht. ", "Done – nothing of the selection was deleted. ") : T("Fertig – alles andere ist gelöscht. ", "Done – everything else is deleted. ");
    if (nur_schutz) {
        const char *z = zahl(AR, zurueck);
        bool eins = zurueck == 1;
        if (KN->simulation)
            kopf = kopf_meldung = VERB(AR, T("SIMULATION fertig – es wurde NICHTS gelöscht. Beim echten Löschen ", "SIMULATION done – NOTHING was deleted. Real deleting would keep "),
                                       eins ? VERB(AR, T("bliebe ", ""), z, T(" Eintrag", " entry")) : VERB(AR, T("blieben ", ""), z, T(" Einträge", " entries")),
                                       T(" zum Schutz deiner PS4-Spiele (siehe unten).", " to protect your PS4 games (see below)."));
        else
            kopf = kopf_meldung = VERB(AR, vorn_rest, z,
                                       eins ? T(" Eintrag bleibt zum Schutz deiner PS4-Spiele (siehe unten).", " entry stays to protect your PS4 games (see below).")
                                            : T(" Einträge bleiben zum Schutz deiner PS4-Spiele (siehe unten).", " entries stay to protect your PS4 games (see below)."));
    } else if (unv && erg.Geschuetzt == 0 && KN->UNV_P4M > 0 && KN->UNV_P4M + KN->UNV_FOLGE == erg.Unveraendert && !KN->simulation) {
        /* NEU 1.8 (#1637, PS5-Test 12.12.2026): nur ps4mount hat sich wegen der laufenden App geweigert - kein Fehler, das sagt der Kopf */
        const char *z = zahl(AR, zurueck);
        kopf = kopf_meldung = VERB(AR, vorn_rest, z,
                                   zurueck == 1 ? T(" Eintrag bleibt, weil sich ps4mount aus der App nicht anhalten lässt (siehe unten).", " entry stays because ps4mount won't stop while PS5 Cleanup runs as an app (see below).")
                                                : T(" Einträge bleiben, weil sich ps4mount aus der App nicht anhalten lässt (siehe unten).", " entries stay because ps4mount won't stop while PS5 Cleanup runs as an app (see below)."));
    } else if (unv && erg.Geschuetzt == 0 && (KN->UNV_SSO > 0) + (KN->UNV_MED > 0) + (KN->UNV_ANDERS > 0) >= 2 && !KN->simulation
               && KN->UNV_SSO + KN->UNV_MED + KN->UNV_ANDERS + KN->UNV_FOLGE + (KN->UNV_ANDERS > 0 ? KN->UNV_ABH : 0) == erg.Unveraendert) {   /* UNV_ANDERS: NEU 2.1 */
        /* Prüfung 678 (P3-1): beides zusammen - Spielstand mit offenem Spiel und Bilder/Videos ohne App: kein Fehler, unten stehen beide Wege */
        kopf = kopf_meldung = VERB(AR, vorn_rest, zahl(AR, zurueck), T(" Einträge bleiben – das ist kein Fehler (siehe unten).", " entries stay – this is not an error (see below)."));
    } else if (unv && erg.Geschuetzt == 0 && KN->UNV_ANDERS > 0 && KN->UNV_ANDERS + KN->UNV_FOLGE + KN->UNV_ABH == erg.Unveraendert && !KN->simulation) {
        /* NEU 2.1 (E-0101-02): bei Sony ist etwas anders, als die PS5 es anlegt - bewusst in Ruhe gelassen, das sagt der Kopf */
        const char *z = zahl(AR, zurueck);
        kopf = kopf_meldung = VERB(AR, vorn_rest, z,
                                   zurueck == 1 ? T(" Eintrag bleibt – PS5 Cleanup lässt ihn bewusst in Ruhe (siehe unten).", " entry stays – PS5 Cleanup deliberately leaves it alone (see below).")
                                                : T(" Einträge bleiben – PS5 Cleanup lässt sie bewusst in Ruhe (siehe unten).", " entries stay – PS5 Cleanup deliberately leaves them alone (see below)."));
    } else if (unv && erg.Geschuetzt == 0 && KN->UNV_SSO > 0 && KN->UNV_SSO + KN->UNV_FOLGE == erg.Unveraendert && !KN->simulation) {
        /* NEU 1.9 (#2018): nur Spielstände blieben, weil ihr Spiel offen war - kein Fehler, das sagt der Kopf */
        const char *z = zahl(AR, zurueck);
        kopf = kopf_meldung = VERB(AR, vorn_rest, z,
                                   zurueck == 1 ? T(" Eintrag bleibt, weil sein Spiel noch offen war (siehe unten).", " entry stays because its game was still open (see below).")
                                                : T(" Einträge bleiben, weil ihr Spiel noch offen war (siehe unten).", " entries stay because their game was still open (see below)."));
    } else if (unv && erg.Geschuetzt == 0 && KN->UNV_MED > 0 && KN->UNV_MED + KN->UNV_FOLGE == erg.Unveraendert && !KN->simulation) {
        /* NEU 1.9 (PS5-Test 15.12.2026): nur Bilder und Videos blieben, weil die App nicht offen war - kein Fehler, das sagt der Kopf */
        const char *z = zahl(AR, zurueck);
        kopf = kopf_meldung = VERB(AR, vorn_rest, z,
                                   zurueck == 1 ? T(" Eintrag bleibt, weil die PS5-Cleanup-App nicht offen war (siehe unten).", " entry stays because the PS5 Cleanup app was not open (see below).")
                                                : T(" Einträge bleiben, weil die PS5-Cleanup-App nicht offen war (siehe unten).", " entries stay because the PS5 Cleanup app was not open (see below)."));
    } else if (unv && erg.Geschuetzt == 0 && KN->UNV_SM > 0 && KN->UNV_SM + KN->UNV_FOLGE == erg.Unveraendert && !KN->simulation) {
        /* NEU 1.8 (#1468): nur ShadowMount hat etwas zurückgehalten - kein Fehler, das sagt der Kopf (wie nur_schutz, #587) */
        const char *z = zahl(AR, zurueck);
        bool eins = zurueck == 1;
        kopf = kopf_meldung = VERB(AR, vorn_rest, z,
                                   eins ? (KN->SM_SICHER_AUS ? T(" Eintrag bleibt zur Sicherheit, weil er gerade eingebunden sein könnte (siehe unten).", " entry stays to be safe because it could be mounted right now (see below).")
                                                             : T(" Eintrag bleibt zur Sicherheit, weil ShadowMount noch aktiv war (siehe unten).", " entry stays to be safe because ShadowMount was still active (see below)."))
                                        : (KN->SM_SICHER_AUS ? T(" Einträge bleiben zur Sicherheit, weil sie gerade eingebunden sein könnten (siehe unten).", " entries stay to be safe because they could be mounted right now (see below).")
                                                             : T(" Einträge bleiben zur Sicherheit, weil ShadowMount noch aktiv war (siehe unten).", " entries stay to be safe because ShadowMount was still active (see below).")));
    } else if (unv) {
        const char *z = zahl(AR, zurueck);
        bool eins = zurueck == 1;
        if (KN->simulation)
            kopf = kopf_meldung = VERB(AR, T("SIMULATION fertig – es wurde NICHTS gelöscht. Beim echten Löschen ", "SIMULATION done – NOTHING was deleted. Real deleting would not fully remove "),
                                       eins ? VERB(AR, T("ließe sich ", ""), z, T(" Eintrag nicht ganz entfernen", " entry")) : VERB(AR, T("ließen sich ", ""), z, T(" Einträge nicht ganz entfernen", " entries")),
                                       T(" (siehe unten).", " (see below)."));
        else
            kopf = kopf_meldung = VERB(AR, T("Fertig – aber ", "Done – but "), z,
                                       eins ? T(" Eintrag ließ sich nicht ganz entfernen", " entry could not be fully removed") : T(" Einträge ließen sich nicht ganz entfernen", " entries could not be fully removed"),
                                       T(" (siehe unten).", " (see below)."));
    }
    if (erg.Angehalten && erg.Rest == 0) {   /* Codex-Prüfung 75: angehalten erst beim letzten Eintrag - gelöscht ist alles, nur der Schluss fehlt */
        const char *fz = erg.Fehler ? VERB(AR, T(", dazu ", ", plus "), zahl(AR, erg.Fehler), T(" Fehler", " error(s)")) : "";
        if (KN->simulation) kopf = kopf_meldung = T("SIMULATION angehalten – es wurde NICHTS gelöscht. Es war schon der letzte Eintrag.", "SIMULATION stopped – NOTHING was deleted. It was already the last entry.");
        else {
            kopf = VERB(AR, T("Angehalten – es war schon der letzte Eintrag", "Stopped – it was already the last entry"), fz, T(" (siehe oben).", " (see above)."));
            kopf_meldung = VERB(AR, T("Angehalten – es war schon der letzte Eintrag", "Stopped – it was already the last entry"), fz, T(" (siehe Protokoll).", " (see log)."));
        }
    } else if (erg.Angehalten) {   /* NEU 1.0.8 (3.4): ehrlich sagen, dass nicht alles gelöscht ist */
        const char *rest = VERB(AR, zahl(AR, erg.Rest), erg.Rest == 1 ? T(" Eintrag wurde", " entry was") : T(" Einträge wurden", " entries were"));
        if (KN->simulation) kopf = kopf_meldung = VERB(AR, T("SIMULATION angehalten – es wurde NICHTS gelöscht. ", "SIMULATION stopped – NOTHING was deleted. "), rest, T(" nicht mehr geprüft.", " not checked any more."));
        else {
            kopf = VERB(AR, T("Angehalten – ", "Stopped – "), rest, T(" nicht gelöscht", " not deleted"),
                        erg.Fehler ? VERB(AR, T(", dazu ", ", plus "), zahl(AR, erg.Fehler), T(" Fehler", " error(s)")) : "", T(" (siehe oben).", " (see above)."));
            kopf_meldung = VERB(AR, T("Angehalten – ", "Stopped – "), rest, T(" nicht gelöscht", " not deleted"),
                                erg.Fehler ? VERB(AR, T(", dazu ", ", plus "), zahl(AR, erg.Fehler), T(" Fehler", " error(s)")) : "", T(" (siehe Protokoll).", " (see log)."));
        }
    }
    logz(a, kopf);
    logz(a, frei);
    /* NEU 1.1.1 (da_Chris86 17.11.2026, Rückmeldung #13: "0 Byte freigeräumt" bedeutet nicht "nichts verändert"): Änderungen an Listen und
     * Datenbanken stehen immer dabei, auch wenn dabei kein Platz frei wurde */
    if (!KN->simulation && (KN->AUS_SPIELSTAND > 0 || KN->AUS_KACHELDB > 0)) {
        const char *t = T("Außerdem geändert:", "Also changed:");
        if (KN->AUS_SPIELSTAND > 0) t = VERB(AR, t, " ", zahl(AR, KN->AUS_SPIELSTAND), T(" Spielstand-Gruppe(n) aus Sonys Spielstand-Liste ausgetragen", " saved data group(s) removed from Sony's saved data list"));
        if (KN->AUS_KACHELDB > 0) t = VERB(AR, t, KN->AUS_SPIELSTAND > 0 ? "," : "", " ", zahl(AR, KN->AUS_KACHELDB), T(" Kachel(n) aus Sonys Datenbank ausgetragen", " tile(s) removed from Sony's database"));
        logz(a, VERB(AR, t, TP(" (siehe Protokoll).", " (see log).")));
    }
    logz(a, kern_kopplungs_text(KN));
    if (smtext[0]) logz(a, smtext);
    if (selbst_text[0]) kopf_meldung = VERB(AR, kopf_meldung, "\n", selbst_text);
    /* NEU 1.0.6: "Datenbank neu aufbauen" nur noch, wenn Kacheln im Menü bleiben. Ohne Sonys Dienst (PC/Windows) wie bisher immer. */
    {   /* NEU 1.0.7 (da_Chris86 31.10.2026 19:56): was bleibt, benennen - Neuaufbau nicht empfehlen, PS4-Folgen nennen */
        const char *rt = kern_rest_text(KN, AR);
        if (rt[0]) { sliste z = r_split(AR, rt, "\n"); for (int i = 0; i < z.n; i++) logz(a, z.e[i]); }
        if (KN->PS4_GESCHUETZT > 0) logz(a, VERB(AR, zahl(AR, KN->PS4_GESCHUETZT), TP(" Einträge hat der PS4-Schutz zurückgehalten – sie gehören zu installierten PS4-Spielen, die nicht gewählt waren.",
                                                                              " entries were held back by the PS4 protection – they belong to installed PS4 games that were not selected.")));
    }
    a->rm_gewaehlt = rm_n; a->rm_fehler = erg.Fehler; a->rm_teilweise = erg.Teilweise; a->rm_geschuetzt = erg.Geschuetzt; a->rm_unveraendert = erg.Unveraendert; a->rm_abgebrochen = rm_ab || erg.Angehalten; a->rm_da = true;   /* NEU 1.0.7: QR-Rückmeldung */
    a->rm_frei = erg.Frei;   /* NEU 1.0.8 (4.5): "X frei geräumt" */
    if (a->ui.fertig) a->ui.fertig(a->ui.ctx, kopf_meldung, erg.Fehler == 0 && erg.Teilweise == 0 && !erg.Angehalten && !unv, frei, smtext);   /* 1.0.8: !unv */
    /* neu nachschauen, damit die Liste stimmt. Klappt das nicht, keine alte Liste stehen lassen. */
    if (KN->simulation && a->neue_verbindung) {
        zugriff *z = a->neue_verbindung(a->verbindung_ctx);
        if (z) { kern_verbinden(KN, z); logz(a, TP("SIMULATION: Die Liste zeigt wieder den echten Stand – es wurde nichts gelöscht.", "SIMULATION: the list shows the real state again – nothing was deleted.")); }
    }
    /* NEU 1.0.10 (PS5-Test 13.11.2026 16:55, da_Chris86: "immer wenn ich auf Beenden drücke, kommt: Schaue nach, was übrig ist"): wurde am
     * Ende "Beenden" gewählt, endet die Oberfläche gleich danach - das neue Nachschauen (über eine Minute) entfällt, die Liste gilt als leer */
    bool ohne_suche = a->schluss_ohne_suche; a->schluss_ohne_suche = false;
    if (!ohne_suche && a->vor_neusuche) a->vor_neusuche(a->vor_neusuche_ctx);   /* NEU 1.0.8 (Codex-Prüfung 74): Mitschnitt der Test-Fassung */
    VERSUCHE { KN->abbruch = false; if (ohne_suche) liste_leeren(a); else if (!neu_nachschauen(a)) { a->liste_fehlt = true; liste_leeren(a); } }
    FANGE {
        logz(a, VERB(AR, TP("Konnte nicht neu nachschauen: ", "Could not scan again: "), ausn_text, TP(" – bitte neu verbinden.", " – please connect again.")));
        liste_leeren(a);
    } ENDE_VERSUCHE;
    liste_neu(a);
    stand(a, NULL, 0);
    ablauf_hintergrund_starten(a);
}

/* ------------------------------------------------------------- KomplettAblauf */
static void alles_abwaehlen(ablauf *a) { KN->NOCHMAL_BEHALTEN = 0; FUER_ALLE(f) { f->Wahl = false; f->PlBleibt = false; f->BpBleibt = false; } kern_sm_zuruecksetzen(KN); kern_bp_zuruck(KN); kern_ps4tr_zuruck(KN); }   /* NEU 1.9: Backports und PS4-Trophäen-Listen wieder sperren */   /* NEU 1.8: Backports wieder sperren */

/* NEU 1.7 (Weg B): die alten Protokolle stehen als Einträge in der Liste und zählen dort mit - die eigene Zeile nennt nur die übrigen */
static int alte_protokolle_ohne_eintrag(ablauf *a)
{
    sliste l = kern_alte_protokolle_pfade(KN); int n = 0;
    for (int i = 0; i < l.n; i++) {
        if (strncmp(l.e[i], "/user/data/", 11)) continue;   /* Prüfung 653 B1: die eigene Zeile nennt nur die auf der Konsole */
        bool drin = false;
        FUER_ALLE(f) if (!f->Gesperrt) for (int j = 0; j < f->PfadeBasis.n && !drin; j++) if (!strcmp(f->PfadeBasis.e[j], l.e[i])) drin = true;
        if (!drin) n++;
    }
    return n;
}
void ablauf_komplett(ablauf *a)
{
    if (KN) KN->KOMPLETT_LAUF = true;   /* NEU 1.0.10 (da_Chris86 14.11.2026 12:18): am Ende Neustart (app.c neustart_pflicht) */
    ablauf_hintergrund_anhalten(a);
    stand(a, T("Die Übersicht wird zusammengestellt …", "Putting the overview together …"), ABLAUF_UNBESTIMMT);   /* NEU 1.5 */
    const char *t = T("VOLLSTÄNDIGE BEREINIGUNG: Auf der internen SSD wird ALLES gelöscht:\n", "FULL CLEANUP: EVERYTHING on the internal SSD will be deleted:\n");
    int extAnz[3] = { 0, 0, 0 };
    const char *extListe[3] = { "", "", "" };
    {
        /* NEU 1.0.7 (PS5-Test 03.11.2026, da_Chris86: "es kann doch nicht sein, dass bei der vollständigen Bereinigung die Hälfte fehlt"):
         * alles zeigen - interne SSD, M.2, erweiterter Speicher und was auf jeden Fall bleibt; gezählt nach Spielen/Apps */
        t = VERB(AR, t, komplett_liste(a, ORT_INTERN, NULL));
        { int ap = alte_protokolle_ohne_eintrag(a);   /* NEU 03.11.2026 (da_Chris86 17:51); 1.7: nur die, die nicht schon als Eintrag dastehen */
          if (ap > 0) t = VERB(AR, t, T("   - alte Protokolle von PS5 Cleanup auf der Konsole: ", "   - old PS5 Cleanup logs on the console: "), zahl(AR, ap),
                               T(" (die auf dem USB-Laufwerk bleiben)\n", " (those on the USB drive stay)\n")); }
        bool bedingt = false; int pak = kern_komplett_pakete(KN, &bedingt);
        if (pak > 0) t = VERB(AR, t, T("   - Trophäen-Listen installierter Spiele: ", "   - Trophy lists of installed games: "), zahl(AR, pak),
                              bedingt ? T(" – gehen nur mit, wenn auf keinem Speicher ein Spiel bleibt\n", " – only go if no game stays on any storage\n") : "\n");
        /* 1.9 (da_Chris86 20.12.2026 19:16): "Bei der vollständigen Bereinigung wird nur der interne Speicher und der M2-Speicher zum
         * vollständigen Löschen angeboten" - der erweiterte Speicher (USB-Festplatte) wird nie geleert, also auch nicht aufgezählt und nicht
         * gefragt (die Zusammenfassung sagt "Bleibt unverändert"); weg gehen nur die Kacheln seiner ShadowMount-Spiele, sie liegen intern */
        for (int o = ORT_M2; o <= ORT_ERW; o++) {
            extListe[o] = komplett_liste(a, o, &extAnz[o]);   /* erweiterter Speicher: nur gezählt - das Schluss-Fenster sagt "bleibt unangetastet" */
            if (extAnz[o] > 0 && o == ORT_M2) t = VERB(AR, t, "\n", o == ORT_M2 ? T("Auf der M.2-SSD", "On the M.2 SSD") : T("Auf dem erweiterten Speicher (USB-Festplatte für Spiele)", "On the extended storage (USB drive for games)"),
                                         T(" – gleich kommt die Frage: behalten oder auch leeren.\n", " – you will be asked next: keep or also wipe.\n"), extListe[o]);
        }
        if (extAnz[ORT_M2] > 0)
            t = VERB(AR, t, T("\n(Hat ein Spiel Daten auf mehreren Speichern, steht es bei jedem – bei einem ShadowMount-Spiel die Kachel intern und die Spieldatei auf der M.2.)\n",
                              "\n(A game with data on several storages is listed at each of them – for a ShadowMount game, the tile internally and the game file on the M.2.)\n"));
        t = VERB(AR, t, T("\nDas heißt:\n - Spielstände, die du nicht vorher gesichert hast, sind endgültig weg.\n - Nie mit dem PSN abgeglichene Trophäen sind weg.\n - Jailbreak-Tools samt Einstellungen sind weg – danach den Jailbreak NEU EINRICHTEN.\n",
                          "\nThis means:\n - Saved data you did not back up first is gone for good.\n - Trophies never synced with PSN are gone.\n - Jailbreak tools and their settings are gone – set up your jailbreak AGAIN afterwards.\n"));
        if (extAnz[ORT_ERW] > 0)   /* 1.9 (da_Chris86 21.12.2026 17:07: "Bei alles bereinigen kommt alles weg ... einen Hinweis geben, fertig") */
            t = VERB(AR, t, T(" - Spiele auf dem erweiterten Speicher bleiben – ihre Kachel-Infos und Kachelbilder auf der internen SSD sind weg. Ohne PSN fehlt danach womöglich das Kachelbild.\n",
                              " - Games on the extended storage stay – their tile info and tile images on the internal SSD are gone. Without PSN the tile image may be missing afterwards.\n"));
        t = VERB(AR, t, T("\nBleibt auf jeden Fall:\n", "\nStays in any case:\n"));
        int jb = kern_anzahl_jailbreak(KN, true, true);
        if (jb > 0) t = VERB(AR, t, T(" - Jailbreak-Einstiege: ", " - Jailbreak entries: "), zahl(AR, jb),
                             T(" – die vollständige Bereinigung fasst den Bereich „Jailbreak“ nie an (einzeln löschen geht dort)\n", " – the full cleanup never touches the \"Jailbreak\" section (you can delete them individually there)\n"));
        if (KN->STICK_DA) {
            int st = 0; FUER_ALLE(f) if (f->Ort == ORT_USB_LAUFWERK && !f->SmDatei && !(f->Sich && f->Sich->folge)) st++;
            t = VERB(AR, t, T(" - USB-Laufwerk mit Dateien (PKG, ELF, Protokoll): ", " - USB drive with files (PKG, ELF, log): "), zahl(AR, st), eintraege(st),
                     T(" – wird nie angefasst (einzeln löschen geht)\n", " – never touched (you can delete them individually)\n"));
        }
        int gesp = 0; FUER_ALLE(f) if (f->Gesperrt && !f->SmDatei && !(f->Sich && f->Sich->folge) && !kern_selbst_gesperrt(f) && !kern_komplett_dabei(KN, f, true, false) && !(f->Paket && kern_ps4tr_liste_komplett(KN, f, true, false)) && !(f->Paket && f->Ps5TrListe && !f->NurEinzeln)) gesp++;   /* Prüfung 714 P3-2: PS5-Listen wie kern_komplett_pakete */   /* 1.9 (Prüfung 682 (2)): Liste der PS4-Trophäen steht bei den Listen installierter Spiele */   /* NEU 1.8: ein Backport, der mit seinem Spiel geht, bleibt nicht */   /* Codex-Prüfung 48: PS5 Cleanup selbst - hängt an der Antwort zu M.2/erweitertem Speicher, steht nicht unter "auf jeden Fall" */
        if (gesp > 0) t = VERB(AR, t, T(" - Gesperrt: ", " - Locked: "), zahl(AR, gesp), eintraege(gesp), T(" (der Grund steht am Eintrag)\n", " (the reason is shown at the entry)\n"));
        t = VERB(AR, t, T(" - Systemsoftware, Laufwerks-Kopplung, Benutzerkonto, echte Lizenzen, Sony-Systemanwendungen.", " - system software, disc drive pairing, user account, real licenses, Sony system apps."));
    }
    t = VERB(AR, t, kern_speicher_hinweis(KN));
    /* NEU 1.1 */
    const char *sh = kern_selbstschutz_hinweis(KN, true);
    if (sh[0]) t = VERB(AR, t, "\n\n", sh);
    if (KN->simulation) t = VERB(AR, T("SIMULATION – es wird NICHTS gelöscht.\n\n", "SIMULATION – NOTHING will be deleted.\n\n"), t);
    if (!frage_wahl(a, t, T("Vollständige Bereinigung", "Full cleanup"), T("Abbrechen", "Cancel"), T("Weiter", "Continue"))) { ablauf_hintergrund_starten(a); return; }
    /* da_Chris86 28.10.2026: M.2 und erweiterter Speicher gehören zur vollständigen Bereinigung - je auf Nachfrage (wie 1.0.5 bei der M.2).
     * Zählt die Spieldateien von ShadowMount-Spielen mit, die auf diesem Speicher liegen. USB-Sticks nie (nur einzeln).
     * 1.0.7: gezählt wie im ersten Fenster (komplett_liste); bis 1.0.6 wie unten. */
    /* Codex-Prüfung 37: Jailbreak-Einstiege auf M.2/USB zählen mit (sonst fehlt die Frage, wenn dort nur Einstiege liegen) */
    bool leeren[3] = { false, false, false };
    /* NEU 1.9 (Entwurf Sichern D): liegt auf der M.2 eine Sicherung von PS5 Cleanup, bleibt sie auch beim Leeren (kern_sicherung_pfad) - dazusagen */
    bool m2Sich = extAnz[ORT_M2] > 0 && KN->S && KN->S->z->cwd(KN->S->z, AR, ablauf_sicherung_ordner(a, M2)).code == 250;
    const char *m2SichText = m2Sich ? T(" Deine Sicherung von PS5 Cleanup darauf bleibt.", " Your PS5 Cleanup backup on it stays.") : "";
    for (int o = ORT_M2; o <= ORT_M2; o++) {   /* 1.9 (da_Chris86 20.12.2026 19:16): nur noch die M.2 */
        if (extAnz[o] == 0) continue;
        {
            /* PS5-Test 03.11.2026: dieselbe Aufzählung wie im ersten Fenster, klarer Name (erweiterter Speicher = USB-Festplatte für Spiele) */
            const char *kurz = o == ORT_M2 ? T("M.2-SSD", "M.2 SSD") : T("Erweiterten Speicher", "Extended storage");
            leeren[o] = frage_wahl(a, VERB(AR, o == ORT_M2 ? T("Auf der M.2-SSD liegen:\n", "On the M.2 SSD there are:\n") : T("Auf dem erweiterten Speicher (USB-Festplatte für Spiele) liegen:\n", "On the extended storage (USB drive for games) there are:\n"),
                extListe[o],
                T("\nBEHALTEN: Die Spiele bleiben. Nur die Kacheln der ShadowMount-Spiele, deren Spieldateien darauf liegen, gehen weg (die Kacheln liegen intern) – sie kommen wieder, sobald ShadowMount neu eingerichtet ist.\n\nAUCH LEEREN: Alle Spiele und Dateien darauf werden endgültig gelöscht.",
                  "\nKEEP: the games stay. Only the tiles of ShadowMount games whose game files are on it go (the tiles are internal) – they come back once ShadowMount is set up again.\n\nALSO WIPE: all games and files on it are deleted permanently."),
                o == ORT_M2 ? m2SichText : ""),
                o == ORT_M2 ? T("M.2-SSD", "M.2 SSD") : T("Erweiterter Speicher (USB-Festplatte)", "Extended storage (USB drive)"),
                VERB(AR, kurz, T(" behalten (empfohlen)", ": keep (recommended)")), VERB(AR, kurz, T(" auch leeren", ": also wipe")));
            continue;
        }
        const char *n = kern_ort_name(o);
        leeren[o] = frage_wahl(a, VERB(AR, T("Auf ", "On "), o == ORT_M2 ? T("der M.2-SSD", "the M.2 SSD") : T("dem USB-Speicher", "the USB storage"), T(" liegen ", " there are "), zahl(AR, extAnz[o]), eintraege(extAnz[o]),
            T(" (Spiele, Ordner, Dateien).\n\nBEHALTEN: Die Spiele bleiben. Nur Kacheln von ShadowMount-Spielen darauf gehen weg – sie kommen wieder, sobald ShadowMount neu eingerichtet ist.\n\nAUCH LEEREN: Alle Spiele und Dateien darauf werden endgültig gelöscht.",
              " (games, folders, files).\n\nKEEP: the games stay. Only tiles of ShadowMount games on it go – they come back once ShadowMount is set up again.\n\nALSO WIPE: all games and files on it are deleted permanently.")),   /* Text bis 1.0.6 (nur PC-Vergleichstests) */
            n, VERB(AR, n, T(" behalten (empfohlen)", ": keep (recommended)")), VERB(AR, n, T(" auch leeren", ": also wipe")));
    }
    bool m2Leeren = leeren[ORT_M2], usbLeeren = false;   /* 1.9: erweiterter Speicher nie */
    /* NEU 1.1 (Anforderungen 27.10.2026): Jailbreak-Einstiege nur auf ausdrücklichen Wunsch */
    int jbAnz = 0;   /* 1.0.7: keine Frage - Jailbreak bleibt */
    bool jbLoeschen = false;
    if (jbAnz > 0)
        jbLoeschen = frage_wahl(a, VERB(AR, T("Gefunden: ", "Found: "), zahl(AR, jbAnz), T(" mögliche Jailbreak-Einstiege (YouTube, Netflix, Lua-Spiele, PS2-Spielstände, Browser) samt ihren Daten.", " possible jailbreak entries (YouTube, Netflix, Lua games, PS2 saves, browser) with their data."),
            T("\n\nBEHALTEN: Sie bleiben – dieser Jailbreak-Weg funktioniert weiter.\n\nAUCH LÖSCHEN: Sie werden mit gelöscht. Danach funktioniert dieser Jailbreak-Weg erst wieder, wenn er neu eingerichtet ist.",
              "\n\nKEEP: they stay – this jailbreak method keeps working.\n\nALSO DELETE: they are deleted too. This jailbreak method only works again once it has been set up again.")),
            T("Jailbreak-Einstiege", "Jailbreak entries"), T("Behalten (empfohlen)", "Keep (recommended)"), T("Auch löschen", "Also delete"));
    kern_waehle_komplett(KN, m2Leeren, usbLeeren);
    if (jbLoeschen) kern_jailbreak_dazu(KN, m2Leeren, usbLeeren);
    liste_neu(a);                                               /* ZeigeHaken(); AktualisiereStand(); */
    { bool paketBleibt = false; FUER_ALLE(f) if (f->Paket && !f->Wahl) paketBleibt = true;
      if (paketBleibt) logz(a, (TP("(Trophäen-Listen bleiben, weil Spiele auf der M.2, dem erweiterten Speicher oder dem USB-Laufwerk bleiben.)", "(Trophy lists stay because games on the M.2, the extended storage or the USB drive stay.)"))); }
    VERSUCHE { groesse_ermitteln(a); }
    FANGE { if (ausn_art == AUSN_ABBRUCH) { alles_abwaehlen(a); liste_neu(a); } WEITERWERFEN(); } ENDE_VERSUCHE;
    /* da_Chris86 28.10.2026: deutliche Warnung mit der echten Anzahl, wenn M.2 oder USB mit geleert werden
     * (gezählt nach der Auswahl - mit Jailbreak-Einträgen und ShadowMount-Spieldateien, Codex-Prüfung 28) */
    int gewAnz[3] = { 0, 0, 0 };
    mtab gewBl[3] = { mt_neu(false), mt_neu(false), mt_neu(false) };
    FUER_ALLE(f) if (f->Wahl && !(f->SmDatei)) {   /* Codex-Prüfung 48: Spieldatei zählt über ihre Kachel (Pfade), nicht doppelt */
        int o = f->Ort;
        if (f->Quelle[0]) { o = ORT_INTERN; for (int j = 0; j < f->Pfade.n; j++) if (!strcmp(f->Pfade.e[j], f->Quelle)) o = kern_pfad_ort(f->Quelle); }
        if (o == ORT_M2 || o == ORT_ERW) { gewAnz[o]++; mt_setze(AR, &gewBl[o], block_schluessel(AR, f), (void *)1); }
    }
    const char *warn = "";
    for (int o = ORT_M2; o <= ORT_ERW; o++) {
        if (extAnz[o] == 0) continue;
        {   /* PS5-Test 03.11.2026: klarer Name, gezählt nach Spielen/Apps */
            if (leeren[o]) warn = VERB(AR, warn, T("!!! ACHTUNG: ", "!!! WARNING: "), o == ORT_M2 ? T("DIE M.2-SSD", "THE M.2 SSD") : T("DER ERWEITERTE SPEICHER (USB-FESTPLATTE FÜR SPIELE)", "THE EXTENDED STORAGE (USB DRIVE FOR GAMES)"),
                                       T(" WIRD MIT GELEERT – ", " WILL BE WIPED TOO – "), anzahl_bloecke(AR, gewBl[o].n, gewAnz[o]), T(", alle Spiele und Dateien darauf sind danach weg !!!", ", all games and files on it will be gone !!!"),
                                       o == ORT_M2 ? m2SichText : "", "\n\n");
            else warn = VERB(AR, warn, o == ORT_M2 ? T("Die M.2-SSD", "The M.2 SSD") : T("Der erweiterte Speicher (USB-Festplatte für Spiele)", "The extended storage (USB drive for games)"), T(" bleibt unangetastet.\n\n", " stays untouched.\n\n"));
            continue;
        }
        if (leeren[o]) warn = VERB(AR, warn, T("!!! ACHTUNG: ", "!!! WARNING: "), o == ORT_M2 ? T("DIE M.2-SSD", "THE M.2 SSD") : T("DER USB-SPEICHER", "THE USB STORAGE"),
                                   T(" WIRD MIT GELEERT – ", " WILL BE WIPED TOO – "), zahl(AR, gewAnz[o]), eintraege(gewAnz[o]), T(", alle Spiele und Dateien darauf sind danach weg !!!\n\n", ", all games and files on it will be gone !!!\n\n"));
        else warn = VERB(AR, warn, o == ORT_M2 ? T("Die M.2-SSD", "The M.2 SSD") : T("Der USB-Speicher", "The USB storage"), T(" bleibt unangetastet.\n\n", " stays untouched.\n\n"));
    }
    if (jbAnz > 0 && !jbLoeschen) warn = VERB(AR, warn, T("Die Jailbreak-Einstiege bleiben.\n\n", "The jailbreak entries stay.\n\n"));
    a->leeren_m2 = m2Leeren; a->leeren_usb = usbLeeren;   /* Codex-Prüfung 50: die Zusammenfassung muss wissen, was mit geleert wird */
    const char *antw = frage_text(a, VERB(AR, warn, ablauf_zusammenfassung(a, true), T("\n\nZum Bestätigen LÖSCHEN eintippen (alles andere = abbrechen):", "\n\nType DELETE to confirm (anything else = cancel):")), T("Endgültig löschen?", "Delete permanently?"));
    bool bestaetigt = antw != NULL && (SP_EN ? (!strcmp(antw, "DELETE") || !strcmp(antw, T("LÖSCHEN", "DELETE"))) : (!strcmp(antw, "LOESCHEN") || !strcmp(antw, "LÖSCHEN")));
    if (!bestaetigt) {
        logz(a, TP("Abgebrochen – nichts verändert.", "Cancelled – nothing changed."));
        a->leeren_m2 = a->leeren_usb = false;
        alles_abwaehlen(a); liste_neu(a); ablauf_hintergrund_starten(a);
        return;
    }
    a->selbst_modus = 1;                     /* vollständige Bereinigung: PS5 Cleanup am Ende ohne Frage mit entfernen */
    a->leeren_m2 = m2Leeren; a->leeren_usb = usbLeeren;
    loesche_jetzt(a);
    a->selbst_modus = 0; a->leeren_m2 = a->leeren_usb = false;
}

/* ------------------------------------------------------------- AuswahlAblauf */
/* NEU 2.0 (E-2712-19, da_Chris86 27.12.2026 17:54/17:58/18:00): geht ein Payload-Verwalter weg, wird EINMAL gefragt, ob auch die Programme weg sollen,
 * die du selbst zu ihm hochgeladen hast - sie gehen nie still mit (13.11.2026) und bleiben nie unbemerkt liegen. Seine Downloads nimmt schon der
 * Haken auf der App mit (kacheln.c rt_zeile_setzen). Der Verwalter eines Programms ist die App bzw. der Eintrag, dem der Rest seines Ordners gehört.
 * Rückgabe: was durch die Antwort dazukam (bei "Abbrechen" danach wieder abgewählt). */
static const eintrag *verwalter_von(ablauf *a, const eintrag *u)
{
    const char *p = u->PfadeBasis.e[0], *s = strchr(p + 11, '/');   /* "/user/data/<Verwalter>" - kern_selbst_hochgeladen hat den Pfad geprüft */
    const eintrag *w = NULL; const char *v = s ? a_kopie_n(AR, p, (size_t)(s - p)) : NULL;
    if (v) FUER_ALLE(f) {
        if (!kern_verwalter_eigen(f, v)) continue;
        const eintrag *h = f; for (int i = 0; h->ToolKachel && i < 8; i++) h = h->ToolKachel;
        if (!w || (h->Wahl && !w->Wahl)) w = h;
    }
    return w;
}
static pliste hochgeladenes_fragen(ablauf *a)
{
    pliste u = {0}, dazu = {0}; const char *wer = NULL; bool mehrere = false;
    FUER_ALLE(f) {
        const char *g; if (f->Wahl || !kern_selbst_hochgeladen(f) || ablauf_eintrag_gesperrt(a, f, &g)) continue;
        const eintrag *v = verwalter_von(a, f); if (!v || !v->Wahl) continue;
        const char *n = kern_name(AR, v); if (!wer) wer = n; else if (strcmp(wer, n)) mehrere = true;
        pl_add(AR, &u, f);
    }
    if (!u.n) return dazu;
    if (mehrere) wer = T("Payload-Verwalter", "payload managers");
    const char *l = "";
    for (int i = 0; i < u.n && i < 15; i++) l = VERB(AR, l, "\n   ", kern_name(AR, u.e[i]));
    if (u.n > 15) l = VERB(AR, l, T("\n   … und ", "\n   ... and "), zahl(AR, u.n - 15), T(" weitere", " more"));
    const char *t = u.n == 1 ? a_fmt(AR, T("Auch das Programm löschen, das du selbst hochgeladen hast (%s)?", "Also delete the program you uploaded yourself (%s)?"), wer)
                             : a_fmt(AR, T("Auch die %d Programme löschen, die du selbst hochgeladen hast (%s)?", "Also delete the %d programs you uploaded yourself (%s)?"), u.n, wer);
    bool ja = frage_wahl(a, VERB(AR, t, "\n", l, T("\n\nWillst du später eins davon wieder, musst du es neu laden.\n\nGelöscht wird erst nach der Abschlussfrage.", "\n\nIf you want one of them back later, you have to get it again.\n\nNothing is deleted before the final question.")),
                         T("Selbst hochgeladene Programme", "Programs you uploaded"), T("Behalten", "Keep"), T("Auch löschen", "Delete too"));
    if (ja) for (int i = 0; i < u.n; i++) { eintrag *f = u.e[i]; ablauf_eintrag_setzen(a, f, true); if (f->Wahl) pl_add(AR, &dazu, f); }
    logz(a, a_fmt(AR, ja ? TP("Selbst hochgeladene Programme beim Payload-Verwalter: %d gehen mit.", "Programs uploaded to the payload manager: %d are included.") : TP("Selbst hochgeladene Programme beim Payload-Verwalter: %d bleiben.", "Programs uploaded to the payload manager: %d stay."), u.n));
    return dazu;
}
static void auswahl_abbrechen(ablauf *a, const pliste *dazu)
{
    for (int i = 0; i < dazu->n; i++) ablauf_eintrag_setzen(a, dazu->e[i], false);   /* nur, was die Rückfrage dazugenommen hat */
    logz(a, TP("Abgebrochen – nichts verändert.", "Cancelled – nothing changed.")); kern_sm_zuruecksetzen(KN); ablauf_hintergrund_starten(a);
}
void ablauf_auswahl(ablauf *a)
{
    ablauf_hintergrund_anhalten(a);
    stand(a, T("Die Auswahl wird geprüft …", "Checking the selection …"), ABLAUF_UNBESTIMMT);   /* NEU 1.5: jeder Schritt mit eigenem Text */
    pliste dazu = hochgeladenes_fragen(a);   /* E-2712-19 */
    /* NEU 1.0.7 (da_Chris86 31.10.2026 12:51): keine Abfrage mehr - Kachel und Spieldatei sind eigene Zeilen */
    kern_sm_nach_auswahl(KN);
    pliste m2 = kern_ext_gewaehlt(KN);   /* NEU 1.0.6: M.2, USB-Speicher und USB-Stick */
    if (m2.n > 0) {
        sliste z = {0}; for (int i = 0; i < m2.n && i < 15; i++) sl_add(AR, &z, VERB(AR, "   ", ((eintrag *)m2.e[i])->Text));
        const char *l = sl_join(AR, &z, "\n");
        if (m2.n > 15) l = VERB(AR, l, T("\n   … und ", "\n   ... and "), zahl(AR, m2.n - 15), T(" weitere", " more"));
        /* NEU 1.0.8 (F2, wie in der Zusammenfassung): nur einzelne Dateien gewählt (z. B. Protokolle auf dem USB-Laufwerk) - dann keine
         * Warnung "Alles, was darin liegt", das klang nach dem ganzen Laufwerk. Hier ist meist nur im Hintergrund gezählt (die Zählung
         * für die Abschlussfrage kommt erst danach) - ein Ordner zählt dort als Ordner (baum_groesse). Ohne Zählung bleibt die Warnung. */
        int nd = 0, dz = 0;
        for (int i = 0; i < m2.n; i++) {
            eintrag *f = m2.e[i];
            if (f->Quelle[0] || f->Pfade.n == 0) continue;
            int ordner = -1, dateien = 0;
            if (f->HatGroesse) { ordner = f->Ordner; dateien = f->Dateien; }
            else { groesse *g = kern_eintrag_groesse_in(KN, AR, f, false); if (g) { ordner = g->Ordner; dateien = g->Dateien; } }
            if (ordner == 0 && dateien >= 1) { nd++; dz += dateien; }
        }
        bool nurDateien = nd == m2.n;
        const char *schluss = !nurDateien ? T("\n\nAlles, was darin liegt (Spiele, Ordner, Dateien), wird endgültig gelöscht.\n\nGelöscht wird erst nach der Abschlussfrage.", "\n\nEverything in them (games, folders, files) will be deleted permanently.\n\nNothing is deleted before the final question.")
                            : dz == 1 ? T("\n\nDiese Datei wird endgültig gelöscht.\n\nGelöscht wird erst nach der Abschlussfrage.", "\n\nThis file will be deleted permanently.\n\nNothing is deleted before the final question.")
                                      : T("\n\nDiese Dateien werden endgültig gelöscht.\n\nGelöscht wird erst nach der Abschlussfrage.", "\n\nThese files will be deleted permanently.\n\nNothing is deleted before the final question.");
        if (!frage_wahl(a, VERB(AR, nurDateien ? T("Du hast ", "You selected ") : T("ACHTUNG – du hast ", "WARNING – you selected "), zahl(AR, m2.n),
                ((m2.n == 1 ? T(" Eintrag außerhalb der internen SSD gewählt (M.2, erweiterter Speicher, USB-Laufwerk):\n", " entry outside the internal SSD (M.2, extended storage, USB drive):\n")
                                                 : T(" Einträge außerhalb der internen SSD gewählt (M.2, erweiterter Speicher, USB-Laufwerk):\n", " entries outside the internal SSD (M.2, extended storage, USB drive):\n"))), l,
                schluss),
                T("Außerhalb der internen SSD", "Outside the internal SSD"), T("Abbrechen", "Cancel"), T("Weiter (diese Einträge löschen)", "Continue (delete these entries)")))
        { auswahl_abbrechen(a, &dazu); return; }
    }
    /* NEU 1.0.6 (da_Chris86 29.10.2026 07:28): gewählte Jailbreak-Einstiege - deutliche Warnung mit Namen */
    {
        sliste z = {0}; int jn = 0;
        FUER_ALLE(f) if (f->Wahl && f->Jailbreak && !f->Gesperrt) { jn++; if (z.n < 15) sl_add(AR, &z, VERB(AR, "   ", f->Text, " → ", kern_jb_weg_eintrag(f))); }
        if (jn > 0) {
            const char *l = sl_join(AR, &z, "\n");
            if (jn > 15) l = VERB(AR, l, T("\n   … und ", "\n   ... and "), zahl(AR, jn - 15), T(" weitere", " more"));
            if (!frage_wahl(a, VERB(AR, T("ACHTUNG – du hast ", "WARNING – you selected "), zahl(AR, jn), jn == 1 ? T(" Eintrag gewählt, der zu deinem Jailbreak gehört:\n", " entry that belongs to your jailbreak:\n") : T(" Einträge gewählt, die zu deinem Jailbreak gehören:\n", " entries that belong to your jailbreak:\n"), l,
                    T("\n\nWerden sie gelöscht, funktioniert dieser Jailbreak erst wieder, wenn er neu eingerichtet ist.\n\nGelöscht wird erst nach der Abschlussfrage.", "\n\nIf they are deleted, this jailbreak only works again once it has been set up again.\n\nNothing is deleted before the final question.")),
                    "Jailbreak", T("Abbrechen", "Cancel"), T("Weiter (trotzdem löschen)", "Continue (delete anyway)")))
            { auswahl_abbrechen(a, &dazu); return; }
        }
    }
    groesse_ermitteln(a);
    if (KN) KN->KOMPLETT_LAUF = false;
    stand(a, T("Die Abschlussfrage wird vorbereitet …", "Preparing the final question …"), ABLAUF_UNBESTIMMT);   /* NEU 1.5 */
    if (!frage_wahl(a, ablauf_zusammenfassung(a, false), T("Endgültig löschen?", "Delete permanently?"), T("Abbrechen", "Cancel"), T("Jetzt endgültig löschen", "Delete permanently now")))
    { auswahl_abbrechen(a, &dazu); return; }
    a->selbst_modus = 2;                     /* Auswahl: am Ende fragen, ob PS5 Cleanup auch weg soll */
    loesche_jetzt(a);
    a->selbst_modus = 0;
}

/* ------------------------------------------------------------- Suchen (Teil aus Verbinde) */
/* NEU 1.7 (Hänger beim Nachschauen, PS5-Test da_Chris86 08.12.2026 10:32: Protokoll endete bei "Schaue nach ...", ohne jeden Hinweis wo):
 * dauert das Nachschauen länger als 20 s, steht alle 20 s im Protokoll, wie lange schon und welcher Ordner zuletzt begonnen wurde.
 * Auf USB-Laufwerken nur das Laufwerk (Dateinamen dort gehören dem Nutzer). Eigener Faden, nur lesend. */
/* NEU 1.8 (Arbeitsplan R1, #1391: 858 solche Zeilen über 4,8 Stunden): die ersten 2 Minuten alle 20 s, danach alle 5 Minuten; jede Zeile
 * nennt, wie viele Ordner bisher gelesen wurden und ob seit der letzten Zeile keiner dazukam (dann hängt das Lesen, statt nur zu dauern). */
typedef struct { ablauf *a; volatile bool stopp; } suchwache;
static void *suchwache_faden(void *x)
{
    suchwache *w = x;
    struct timespec t0; clock_gettime(CLOCK_MONOTONIC, &t0);
    long naechste = 20, zahl0 = zugriff_ordner_zahl(), zahl_vorher = -1;
    long einheit_ms = 1000;   /* NEU 1.8 (R1): nur Test - TEST_SUCHWACHE_MS verkürzt die Sekunde, damit der Takt prüfbar ist */
    { const char *e = getenv("TEST_SUCHWACHE_MS"); if (e && atol(e) > 0) einheit_ms = atol(e); }
    while (!__atomic_load_n(&w->stopp, __ATOMIC_ACQUIRE)) {
        struct timespec s = { 0, (einheit_ms < 1000 ? 2L : 200L) * 1000000L }; nanosleep(&s, NULL);
        struct timespec t1; clock_gettime(CLOCK_MONOTONIC, &t1);
        long sek = (long)(((t1.tv_sec - t0.tv_sec) * 1000L + (t1.tv_nsec - t0.tv_nsec) / 1000000L) / einheit_ms);
        if (sek < naechste || __atomic_load_n(&w->stopp, __ATOMIC_ACQUIRE)) continue;
        naechste = sek < 120 ? sek + 20 : sek + 300;
        char o[240] = ""; zugriff_zuletzt(o, sizeof o);
        if (!strncmp(o, "/mnt/usb", 8) || !strncmp(o, "/mnt/ext", 8)) { char *z = strchr(o + 8, '/'); if (z) *z = 0; }
        long zahl = zugriff_ordner_zahl() - zahl0;
        char zeile[840];
        snprintf(zeile, sizeof zeile, "%s%ld s%s%s%s%ld%s", TP("Nachschauen läuft seit ", "Scanning for "), sek,
                 o[0] ? TP(" – zuletzt begonnener Ordner: ", " – last folder started: ") : "", o,
                 TP(" – Ordner gelesen: ", " – folders read: "), zahl,
                 zahl == zahl_vorher ? TP(" (seit der letzten Zeile keiner dazu)", " (none since the last line)") : "");
        zahl_vorher = zahl;
        {   char g[330]; zugriff_mess_jetzt(g, sizeof g);   /* NEU 2.0: woran es gerade hängt - "Ordner" allein sagte es nicht (GitHub #12) */
            size_t l = strlen(zeile); if (g[0] && l + 1 < sizeof zeile) snprintf(zeile + l, sizeof zeile - l, "%s%s", TP(" – gerade: ", " – right now: "), g); }
        logz(w->a, zeile);
    }
    return NULL;
}
static void wegdiagnose_zeile(void *c, const char *t) { logz((ablauf *)c, t); }   /* NEU 1.1.1 */
/* Prüfung 733 P3-7: wirft die Selbstentfernung, blieben loescht und RM_ERFASSEN gesetzt - danach ließ sich PS5 Cleanup nicht beenden */
static int selbst_entfernen_sicher(ablauf *a, bool m2, bool usb)
{
    volatile int f = 0;
    a->loescht = true;
    KN->RM_SCHRITT[0] = 0; KN->RM_CODE[0] = 0; KN->RM_ERFASSEN = true;   /* NEU 1.0.7 (Codex-Prüfung 69): auch hier Fehlercodes */
    KN->SELBST_M2_BLEIBT = a->selbst_modus == 1 && !a->leeren_m2;   /* Prüfung 816 P2-1 */
    VERSUCHE { f = kern_selbst_entfernen(KN, m2, usb); }
    FANGE { KN->RM_ERFASSEN = false; a->loescht = false; WEITERWERFEN(); }
    ENDE_VERSUCHE;
    KN->RM_ERFASSEN = false; a->loescht = false;
    return f;
}
static void lesefehler_ausgeben(ablauf *a);
void ablauf_lesefehler_ausgeben(ablauf *a) { lesefehler_ausgeben(a); }   /* Prüfung 734 P3-3: nach dem Zählen der Größen (app.c) */
static void lesefehler_ausgeben(ablauf *a)   /* NEU 1.9 (Prüfung 732 C1.1, 733 P3-6) */
{
    int g = sitzung_lesefehler_gesamt(), n = sitzung_lesefehler_zahl();
    if (g) {
        logz(a, a_fmt(AR, TP("Abgelehnte Schritte: %d (Schritt Pfad -> Grund)", "Steps that were refused: %d (step path -> reason)"), g));
        for (int i = 0; i < n; i++) logz(a, VERB(AR, "   ", sitzung_lesefehler_zeile(i)));
        if (g > n) logz(a, a_fmt(AR, TP("   … und %d weitere", "   … and %d more"), g - n));
        if (sitzung_lesefehler_gleich()) logz(a, a_fmt(AR, TP("   (dazu %d gleiche Zeilen)", "   (plus %d identical lines)"), sitzung_lesefehler_gleich()));
    }
    sitzung_lesefehler_leeren();
}
bool ablauf_fw_ungeprueft(const char *firmware)   /* NEU 1.9 (Prüfung 737 P3-2): wie fw_ungeprueft in app.c - nicht lesbar zählt als ungeprüft */
{
    int fa = 0, fb = 0;
    return !firmware || sscanf(firmware, "%d.%d", &fa, &fb) != 2 || fa * 100 + fb > PS5C_FW_GEPRUEFT;
}
void ablauf_firmware(ablauf *a, const char *firmware)   /* NEU 2.0 (28.12.2026): vor jedem Auftrag der Oberfläche - auch Zurückholen ohne Nachschauen */
{
    int fa = 0, fb = 0;
    a->fw_ungeprueft = ablauf_fw_ungeprueft(firmware);   /* NEU 1.9 (Prüfung 736 P3-4) */
    snprintf(a->firmware, sizeof a->firmware, "%s", firmware ? firmware : "");
    if (KN) KN->PS4TR_GESPERRT = !firmware || sscanf(firmware, "%d.%d", &fa, &fb) != 2 || fa * 100 + fb > PS5C_FW_PS4TR;
}
void ablauf_suchen(ablauf *a, const char *modell, const char *firmware)
{
    ablauf_firmware(a, firmware);
    ablauf_hintergrund_anhalten(a);
    SP_PROTOKOLL = true;   /* NEU 1.7: Modell und Laufwerk stehen im Protokoll ganz auf Deutsch bzw. Englisch (vorher halb übersetzt) */
    const char *reihe = kern_modell_name(KN, T("unbekannt", "unknown"));
    if (!modell || !modell[0]) modell = T("unbekannt", "unknown");
    logz(a, VERB(AR, TP("Modell: ", "Model: "), modell, TP("  Reihe: ", "  Series: "), reihe, "  Firmware: ", firmware ? firmware : ""));
    logz(a, VERB(AR, TP("Laufwerk: ", "Disc drive: "), kern_laufwerk_text(KN)));
    {   /* NEU 1.9 (da_Chris86 23.12.2026: "wenn jemand auf der neuen Firmware 14.23 PS5 Cleanup startet ... das muss schon ein bisschen intelligenter
         * sein, das Protokoll"): eine Firmware, die wir nie selbst geprüft haben, steht sichtbar im Protokoll - jede Abweichung danach ist ein Hinweis */
        int fa = 0, fb = 0;
        if (firmware && sscanf(firmware, "%d.%d", &fa, &fb) == 2 && fa * 100 + fb > PS5C_FW_GEPRUEFT)
            logz(a, a_fmt(AR, TP("HINWEIS: Firmware %s ist neuer als die höchste selbst geprüfte (%d.%02d) – was in diesem Protokoll ungewöhnlich ist, kann an der neuen Firmware liegen",
                                 "NOTE: firmware %s is newer than the highest firmware tested so far (%d.%02d) – anything unusual in this log may be due to the new firmware"),
                          firmware, PS5C_FW_GEPRUEFT / 100, PS5C_FW_GEPRUEFT % 100));
        else if (!firmware || sscanf(firmware, "%d.%d", &fa, &fb) != 2)   /* Prüfung 732 (A): gerade bei einer unbekannten Firmware */
            logz(a, TP("HINWEIS: Firmware nicht lesbar – PS5 Cleanup schaut nur nach und sichert, wie bei einer ungeprüften Firmware", "NOTE: firmware not readable – PS5 Cleanup only looks and backs up, as on an untested firmware"));
    }
    SP_PROTOKOLL = false;
    if (KN->HG_LISTE) logz(a, VERB(AR, TP("Läuft im Hintergrund: ", "Running in background: "), KN->HG_LISTE[0] ? KN->HG_LISTE : TP("keine nachgeladenen Programme", "no loaded payloads")));   /* NEU 1.5 */
    if (zugriff_wegdiagnose) zugriff_wegdiagnose(wegdiagnose_zeile, a);   /* NEU 1.1.1: nur in der Diagnose-Fassung */
    logz(a, TP("Schaue nach, was drauf ist ...", "Scanning what is on it ..."));
    stand(a, T("Schaue nach, was auf der PS5 liegt …", "Scanning what is on the PS5 ..."), ABLAUF_UNBESTIMMT);
    a->abbrechbar = true;
    suchwache sw = { a, false }; pthread_t swt; bool sw_an = basis_faden(&swt, suchwache_faden, &sw) == 0;   /* NEU 1.7 */
    sitzung_lesefehler_leeren();   /* NEU 1.9 (Prüfung 732 C1.1) */
    zugriff_messen(true);          /* NEU 2.0: welcher Zugriff wie lange dauert (nur dieser Faden) */
    VERSUCHE { kern_suche_funde(KN); }                         /* Fehler gehen wie in 1.0.5 an Starte() */
    FANGE { zugriff_messen(false); lesefehler_ausgeben(a); SP_PROTOKOLL = false; a->abbrechbar = false; if (sw_an) { __atomic_store_n(&sw.stopp, true, __ATOMIC_RELEASE); pthread_join(swt, NULL); } WEITERWERFEN(); } ENDE_VERSUCHE;
    zugriff_messen(false);
    if (sw_an) { __atomic_store_n(&sw.stopp, true, __ATOMIC_RELEASE); pthread_join(swt, NULL); }
    a->abbrechbar = false;
    stand(a, NULL, 0);
    if (KN->KOMPRIMIERUNG.n > 0) {
        logz(a, TP("ACHTUNG: Der Game Compressor arbeitet gerade (oder wurde abgebrochen):", "WARNING: The Game Compressor is working right now (or was interrupted):"));
        for (int i = 0; i < KN->KOMPRIMIERUNG.n; i++) logz(a, VERB(AR, "   ", KN->KOMPRIMIERUNG.e[i]));
        logz(a, TP("Das betroffene Spiel ist GESPERRT. Lass den Game Compressor erst fertig werden.", "The affected game is LOCKED. Let the Game Compressor finish first."));
    }
    liste_neu(a);
    if (KN->Funde.n == 0) logz(a, TP("Nichts zu tun – die PS5 ist bereits sauber.", "Nothing to do – the PS5 is already clean."));
    else { SP_PROTOKOLL = true; logz(a, VERB(AR, zahl(AR, KN->Funde.n), eintraege(KN->Funde.n), TP(" gefunden. Nichts wurde verändert.", " found. Nothing was changed."))); SP_PROTOKOLL = false; }
    { const char *h = h_trim(AR, kern_speicher_hinweis(KN)); if (h[0]) logz(a, h); }
    /* NEU 1.0.7 (da_Chris86 31.10.2026 19:56): installierte PS4-Spiele ins Protokoll (Name, Kennung, Ort, Größe, Update, Lizenz) */
    if (KN->PS4.n > 0) {
        logz(a, VERB(AR, TP("PS4-Spiele (geschützt, solange du das Spiel selbst nicht anhakst): ", "PS4 games (protected unless you tick the game itself): "), zahl(AR, KN->PS4.n)));
        for (int i = 0; i < KN->PS4.n; i++) logz(a, VERB(AR, "   ", kern_ps4_zeile(AR, KN->PS4.e[i])));
    }
    /* NEU 1.0.7 (PS5-Test 02.11.2026, Red Dead Redemption 2): kaputte Zusatzinhalt-Angaben deutlich melden */
    for (int i = 0; i < KN->SID_WARNUNG.n; i++) logz(a, KN->SID_WARNUNG.e[i]);
    /* NEU 1.0.10 (da_Chris86 10.11.2026): Datenbank-Übersicht - was in Sonys Titel-Liste steht und ob es dazu eine Installation gibt */
    for (int i = 0; i < KN->APPDB_ZEILEN.n; i++) logz(a, KN->APPDB_ZEILEN.e[i]);
    /* NEU 1.5 (Arbeitsplan Punkt 16, da_Chris86 01.12.2026): welche Ordner unter "Sonstiges" liegen - nur die Namen direkt in /user/data
     * (bzw. /data), keine Inhalte, höchstens 60. Kein Zeichen-Filter (Entscheidung da_Chris86 19:19: Programmordner dürfen nicht
     * ausgesperrt werden). Steht im Protokoll und damit in der Rückmeldung - so werden Programme sichtbar, die PS5 Cleanup noch nicht kennt. */
    {
        sliste nm = {0};
        for (int i = 0; i < KN->Funde.n && nm.n < 60; i++) {
            eintrag *f = KN->Funde.e[i];
            if (f->Kat != 5) continue;
            for (int j = 0; j < f->Pfade.n && nm.n < 60; j++) {
                htreffer t = h_mt(AR, f->Pfade.e[j], "^/(?:user/)?data/([^/]+)");
                if (t.ok && !h_hat(&nm, t.gr[1])) sl_add(AR, &nm, t.gr[1]);
            }
        }
        if (nm.n) logz(a, VERB(AR, TP("Ordner unter Sonstiges (", "Folders under Other ("), zahl(AR, nm.n), "): ", sl_join(AR, &nm, " · ")));
    }
    lesefehler_ausgeben(a);   /* NEU 1.9 (Prüfung 732 C1.1) */
    if (KN->simulation) logz(a, VERB(AR, "(", sim_kurz(a), ")"));
    ablauf_hintergrund_starten(a);
}

/* ------------------------------------------------------------- Starte */
/* NEU 1.0.7: Text der Sicherheitsbremse (Speicher knapp) */
static void bremse_melden(ablauf *a)
{
    logz(a, VERB(AR, TP("SICHERHEITSSTOPP: Der Arbeitsspeicher der PS5 wird knapp (", "SAFETY STOP: The PS5 is running low on memory ("), (const char *)zugriff_speicher_grund,
                 TP("). PS5 Cleanup hat angehalten, damit die Konsole nicht einfriert. Bitte PS5 Cleanup beenden (○ halten), die PS5 neu starten und es dann nochmal versuchen.",
                   "). PS5 Cleanup has stopped so the console does not freeze. Please quit PS5 Cleanup (hold ○), restart the PS5 and then try again.")));
    /* NEU 1.6 (#866: im Protokoll stand nicht, wobei der Speicher knapp wurde) */
    if (zugriff_speicher_wo[0])
        logz(a, VERB(AR, TP("   Angehalten bei: ", "   Stopped at: "), (const char *)zugriff_speicher_wo));
}
void ablauf_starte(ablauf *a, void (*fn)(void *), void *arg)
{
    KN->abbruch = false;
    zugriff_speicher_gebremst = 0;
    zugriff_bremse_hier = 1;      /* NEU 1.0.7: hier wird jedes Anhalten aufgefangen (FANGE unten) */
    im_ablauf = true;             /* F-057 */
    VERSUCHE { fn(arg); }
    FANGE {
        if (ausn_art == AUSN_ABBRUCH && zugriff_speicher_gebremst) {
            bremse_melden(a);
            stand(a, T("Sicherheitsstopp – Speicher knapp.", "Safety stop – low memory."), 0);
            kern_sm_zuruecksetzen(KN);
        } else if (ausn_art == AUSN_ABBRUCH) {
            logz(a, TP("Abgebrochen – nichts gelöscht.", "Cancelled – nothing deleted."));
            stand(a, T("Abgebrochen.", "Cancelled."), 0);
            kern_sm_zuruecksetzen(KN);
            if (ablauf_verbunden(a)) ablauf_hintergrund_starten(a);
        } else {
            const char *msg = a_kopie(AR, ausn_text);
            logz(a, VERB(AR, TP("FEHLER bei ", "ERROR in "), TP("dem Ablauf", "the process"), " : ", msg));
            logz(a, a_fmt(AR, TP("   (Art der Ausnahme %d)", "   (kind of exception %d)"), (int)ausn_art));   /* Prüfung 732 C1.8; 733 P3-8: ohne den veralteten Ort */
            if (a->ui.fehler) a->ui.fehler(a->ui.ctx, VERB(AR, T("Es ist ein Fehler aufgetreten:\n", "An error occurred:\n"), msg,
                T("\n\nDas Protokoll liegt hier:\n", "\n\nThe log is here:\n"), a->protokoll_datei ? a->protokoll_datei : "",
                T("\n\nBitte diese Datei bei einer Fehlermeldung mitschicken.", "\n\nPlease attach this file when reporting the problem.")));
            stand(a, NULL, 0);
        }
    } ENDE_VERSUCHE;
    zugriff_bremse_hier = 0; im_ablauf = false;
    liste_neu(a);
}

/* NEU 1.4 (da_Chris86 22.11.2026 21:10: "Wenn ich das Programm nicht brauche, dann soll ich es deinstallieren können, um keine Reste zu
 * hinterlassen"): PS5 Cleanup entfernt sich selbst - Programm, eigene Daten, Kachel und (wenn installiert) die App. An den Spielen und
 * Daten der PS5 ändert sich nichts. Wie die Selbstentfernung nach dem Löschen (ablauf_komplett/ablauf_auswahl), nur ohne Löschlauf davor. */
void ablauf_deinstallieren(ablauf *a)
{
    if (!frage_wahl(a, T("PS5 Cleanup deinstallieren?\n\nWIRD ENTFERNT: nur PS5 Cleanup selbst – das Programm, die App mit ihrer Kachel, die eigenen Daten und die Protokolle auf der Konsole.\n\nBLEIBT: deine Spiele, Spielstände und Daten, deine Sicherungen – und Protokolle auf einem USB-Laufwerk.",
                         "Uninstall PS5 Cleanup?\n\nREMOVED: only PS5 Cleanup itself – the program, the app with its tile, its own data and the logs on the console.\n\nSTAYS: your games, saves and data, your backups – and logs on a USB drive."),
                    "PS5 Cleanup", T("Behalten", "Keep"), T("Deinstallieren", "Uninstall"))) {
        logz(a, TP("Deinstallieren abgebrochen – nichts verändert.", "Uninstall cancelled – nothing changed."));
        return;
    }
    logz(a, TP("Entferne PS5 Cleanup selbst ...", "Removing PS5 Cleanup itself ..."));
    /* NEU 1.4 (PS5-Test 25.11.2026: vom Deinstallieren stand nichts im Protokoll): wie vor jedem Löschen das Protokoll beginnen - mit USB-Laufwerk
     * dort; der Hintergrundteil hängt seine Schritte (Kachel, Startordner, Reste) an. 1.6: Klappt es nicht, wird NICHT deinstalliert. */
    /* NEU 1.6 (Codex 611, P1 - da_Chris86 06.12.2026: ohne gespeichertes Protokoll kein Löschen): gilt auch fürs Deinstallieren */
    if (a->vor_loeschen && !a->vor_loeschen(a->vor_loeschen_ctx)) {
        logz(a, TP("Deinstallieren abgebrochen – nichts verändert.", "Uninstall cancelled – nothing changed."));
        return;
    }
    if (a->vor_selbstweg) a->vor_selbstweg(a->vor_selbstweg_ctx);
    int f = selbst_entfernen_sicher(a, false, false);   /* Prüfung 733 P3-7 */
    const char *t = f == 0 ? (KN->simulation ? T("SIMULATION: PS5 Cleanup würde sich jetzt selbst entfernen – es wurde NICHTS gelöscht.", "SIMULATION: PS5 Cleanup would now remove itself – NOTHING was deleted.")
                                             : KN->SELBST_UEBERGEBEN ? T("PS5 Cleanup hat seine Dateien entfernt. Kachel und App werden gleich nach dem Beenden entfernt – danach kommt eine Benachrichtigung.",   /* 1.4: Deinstallieren beendet ohne Tastendruck */
                                                                         "PS5 Cleanup has removed its files. Tile and app are removed right after it closes – a notification follows.")
                                                                     : T("PS5 Cleanup hat sich selbst entfernt.", "PS5 Cleanup has removed itself."))
                           : T("PS5 Cleanup konnte sich nicht ganz selbst entfernen – siehe Protokoll.", "PS5 Cleanup could not remove itself completely – see log.");
    logz(a, t);
    if (a->ui.fertig) a->ui.fertig(a->ui.ctx, t, f == 0, "", "");
}
