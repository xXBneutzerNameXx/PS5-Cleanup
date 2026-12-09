/* PS5 Cleanup - Test Laufwerks-Anzeige: 1:1 die Prüfungen aus TestKern.Laufwerk() (1.0.5),
 * gleiche Ausgabezeilen. (Der letzte Teil von 1.0.5 - die Antwort von ps5info.elf einlesen -
 * entfällt: auf der Konsole wird direkt abgefragt.)
 * NEU 1.0.8 (06.11.2026): alle Werte 0..6 in Worten (kern_konsole.c) - Vergleich gegen test/kern/laufwerk_108.out
 * (die Ausgabe von 1.0.5, nur die Zeilen der Werte 0, 1, 3 bis 6 bei Slim/Pro/unbekanntem Modell auf die neuen Texte gesetzt). */
#include "../../kern/kern.h"
#include <stdio.h>
#include <string.h>

static int fehler = 0;
static void pruefe(bool ok, const char *was) { printf("%s%s\n", ok ? "OK   " : "FAIL ", was); if (!ok) fehler++; }
static const char *stufe_name(kopplungsart s) { switch (s) { case KOPPLUNG_BESTAETIGT: return "Bestaetigt"; case KOPPLUNG_KEINE: return "Keine"; case KOPPLUNG_UNKLAR: return "Unklar"; default: return "NichtAuslesbar"; } }

int main(void)
{
    const char *modelle[] = { "CFI-1016A", "CFI-1216B", "CFI-2016", "CFI-2116B", "CFI-7021 B01Y", "CFI-7016", "" };
    int werte[] = { 0, -1, 0, 1, 2, 3, 4, 5, 6, 7, 99, -5 };   /* werte[0] = null */
    for (int en = 0; en < 2; en++) {
        SP_EN = en; const char *sp = en ? "EN" : "DE";
        for (int mi = 0; mi < 7; mi++)
            for (int wi = 0; wi < 12; wi++) {
                datei_optionen o = { .wurzel = "/gibtsnicht" };
                kern *K = kern_neu(zugriff_datei(&o));
                arena *a = K->a;
                const char *m = modelle[mi];
                K->MODELL_TYP = kern_modell_typ(a, m); K->MODELL_DIGITAL = kern_modell_digital(a, m);
                K->DDD_BEKANNT = wi != 0; K->DDD_STATUS = werte[wi];
                const char *t = kern_laufwerk_text(K);
                const char *was = VERB(a, sp, " ", m[0] ? m : "Modell unbekannt", " Status ", wi ? a_fmt(a, "%d", werte[wi]) : "nicht abgefragt", ": ", t);
                const char *soll;
                int w = werte[wi]; bool hat = wi != 0;
                /* 1.5 (da_Chris86 01.12.2026, mit Bild abgestimmt): Überschrift = Text vor dem Doppelpunkt */
                if (!strcmp(K->MODELL_TYP, "fat")) soll = K->MODELL_DIGITAL ? "Digital Edition: " : (en ? "Built-in disc drive: " : "Laufwerk fest eingebaut: ");
                else if (!hat) soll = en ? "Pairing not readable: could not be read." : "Kopplung nicht lesbar: Konnte nicht gelesen werden.";
                else if (w == 0) soll = en ? "Disc drive paired: this console" : "Laufwerk gekoppelt: Diese Konsole";
                else if (w == 1) soll = en ? "Disc drive paired (online): " : "Laufwerk gekoppelt (online): ";
                else if (w == 2) soll = en ? "No disc drive paired: " : "Kein Laufwerk gekoppelt: ";
                else if (w == 3) soll = en ? "Pairing not finished: " : "Koppeln nicht abgeschlossen: ";
                else if (w == 4) soll = en ? "Unpairing not finished: " : "Entkoppeln nicht abgeschlossen: ";
                else if (w == 5 || w == 6) soll = en ? "Disc drive paired (factory): " : "Laufwerk gekoppelt (ab Werk): ";
                else soll = en ? "Pairing not readable: could not be read." : "Kopplung nicht lesbar: Konnte nicht gelesen werden.";
                pruefe(txt_beginnt(t, soll), was);
                kopplungsart st = kern_kopplungs_stufe(K);
                kopplungsart stSoll = (!strcmp(K->MODELL_TYP, "fat") || (hat && w == 2)) ? KOPPLUNG_KEINE
                                    : (hat && (w == 0 || w == 1 || w == 5 || w == 6)) ? KOPPLUNG_BESTAETIGT : (hat && (w == 3 || w == 4)) ? KOPPLUNG_UNKLAR : KOPPLUNG_NICHT_AUSLESBAR;
                pruefe(st == stSoll, VERB(a, "  Farbe/Stufe passt zum Text: ", stufe_name(st)));
                pruefe(!r_m(t, "ANDEREN|anderen Konsole|ANOTHER|another console"), "  keine unbelegte Aussage 'andere Konsole'");
                if (en) pruefe(!r_m(t, "[äöüÄÖÜß]|Kopplung|Laufwerk"), "  keine deutschen Wörter");
                pruefe(txt_beginnt(kern_kopplungs_text(K), t), "  KopplungsText baut darauf auf");
                kern_frei(K);
            }
    }
    /* NEU 1.5 (da_Chris86 01.12.2026): genauer Konsolenname mit Baureihe, CFI-22xx und CFI-ZDD1 (#316, #318) */
    {
        static const char *fall[][3] = {
            { "CFI-1016A", "PS5 (erstes Modell)", "PS5 (first model)" },
            { "CFI-1116B", "PS5 Digital Edition (2. Modell)", "PS5 Digital Edition (2nd model)" },
            { "CFI-1216A", "PS5 (3. Modell)", "PS5 (3rd model)" },
            { "CFI-2016A", "PS5 Slim (erstes Modell)", "PS5 Slim (first model)" },
            { "CFI-2116B", "PS5 Slim Digital Edition (2. Modell)", "PS5 Slim Digital Edition (2nd model)" },
            { "CFI-2200A", "PS5 Slim (Japan-Modell)", "PS5 Slim (Japan model)" },
            { "CFI-2316A", "PS5 Slim (neueres Modell)", "PS5 Slim (newer model)" },
            { "CFI-7021 B01Y", "PS5 Pro (erstes Modell)", "PS5 Pro (first model)" },
            { "CFI-7121 B01", "PS5 Pro (2. Modell)", "PS5 Pro (2nd model)" },
            { "CFI-ZDD1 AF", "PS5 Slim oder Pro", "PS5 Slim or Pro" },
            { "CFI-1316A", "Unbekanntes Modell", "Unknown model" },
            { "", "Unbekanntes Modell", "Unknown model" },
        };
        for (int en = 0; en < 2; en++)
            for (size_t i = 0; i < sizeof fall / sizeof fall[0]; i++) {
                SP_EN = en;
                datei_optionen o = { .wurzel = "/gibtsnicht" };
                kern *K = kern_neu(zugriff_datei(&o));
                const char *m = fall[i][0];
                K->MODELL_TYP = kern_modell_typ(K->a, m); K->MODELL_DIGITAL = kern_modell_digital(K->a, m); K->MODELL_NR = m;
                const char *n = kern_modell_name(K, en ? "Unknown model" : "Unbekanntes Modell");
                pruefe(!strcmp(n, fall[i][1 + en]), VERB(K->a, en ? "EN " : "DE ", "Name ", m[0] ? m : "(leer)", ": ", n));
                kern_frei(K);
            }
        SP_EN = 0;
        arena *a = arena_neu();
        pruefe(!strcmp(kern_modell_nr(a, "CFI-ZDD1 AF"), "Modellnummer nicht lesbar"), "Nummer bei CFI-ZDD1: Modellnummer nicht lesbar");
        pruefe(!strcmp(kern_modell_nr(a, "CFI-7021 B01Y"), "CFI-7021"), "Nummer CFI-7021 B01Y: CFI-7021");
        pruefe(!strcmp(kern_modell_zeile(a, "CFI-ZDD1 AF"), "Modellnummer nicht lesbar"), "Modellzeile bei CFI-ZDD1");
        pruefe(strstr(kern_modell_zeile(a, "CFI-2116B"), "Sep. 2025") != NULL, "Modellzeile CFI-2116B: seit Sep. 2025");
        arena_frei(a);
    }
    printf("FEHLERZAHL %d\n", fehler);
    return 0;
}
