/* PS5 Cleanup 2.1 - NEU 02.01.2027 (Wächter, da_Chris86 19:19): Ordner, die sich zwei verschiedene Apps teilen, gehen nie mit nur einer weg.
 * Aufruf: test_geteilt <w> beide|eine|keine (Baum: geteilt_baum.py) */
#include "../../kern/ablauf.h"
#include <stdio.h>
#include <string.h>
static arena *A0; static kern *K; static int fehler;
static void still(void *k, const char *z) { (void)k; (void)z; }
static void pruefe(bool ok, const char *t) { printf("%s %s\n", ok ? "OK  " : "FAIL", t); if (!ok) fehler++; }
static const char *z(const eintrag *f) { return f ? kern_zeile(A0, f) : "nicht da"; }
static const char *kopf(const eintrag *f)   /* Kennung der Kachel, in deren Block der Eintrag steht ("-" = in keinem) */
{
    if (!f) return "fehlt";
    if (f->ToolKachel && f->ToolKachel->KachelId) return f->ToolKachel->KachelId;
    for (int i = 0; i < K->Funde.n; i++) { const eintrag *g = K->Funde.e[i]; if (g != f && g->KachelId && !strcmp(ablauf_block_schluessel(A0, g), ablauf_block_schluessel(A0, f))) return g->KachelId; }
    return "-";
}
static eintrag *zu(const char *pfad) { for (int i = 0; i < K->Funde.n; i++) { eintrag *f = K->Funde.e[i]; for (int j = 0; j < f->PfadeBasis.n; j++) if (!strcmp(f->PfadeBasis.e[j], pfad)) return f; } return NULL; }
int main(int argc, char **argv)
{
    if (argc < 3) return 2;
    A0 = arena_neu(); const char *v = argv[2]; bool beide = !strcmp(v, "beide"), eine = !strcmp(v, "eine");
    datei_optionen o = { .wurzel = argv[1], .sortiert = true, .ordnergroesse_null = true, .test_einspielungen = true, .test_hier = "." };
    K = kern_neu(zugriff_datei(&o)); K->melde = still;
    kern_selbstschutz_eigener_pfad(K, "/user/data/homebrew/PS5Cleanup"); kern_selbstschutz_ermitteln(K); kern_suche_funde(K);
    static const struct { const char *pfad, *eine, *name1, *name2; bool rot; } O[] = {
        { "/user/data/PS5LM", "PPSA99581", "PS5LM Plus", "PS5LM Strata", false },
        { "/user/data/triaevum", "PPSA83150", "Majora", "Ocarina", true },
        { "/user/data/longshot", "PPSA99198", "Longshot Plus", "Project Ura", true },
        { "/user/data/prospero-win", "PPSA11018", "PC5", "Prospero Win", true } };
    for (int i = 0; i < 4; i++) {
        eintrag *f = zu(O[i].pfad); const char *soll = eine ? O[i].eine : "-";
        pruefe(f && !strcmp(kopf(f), soll), a_fmt(A0, "%s: %s steht bei %s (ist: %s | %s)", v, O[i].pfad, soll, kopf(f), z(f)));
        if (!eine) pruefe(f && strstr(z(f), O[i].name1) && strstr(z(f), O[i].name2), a_fmt(A0, "%s: %s nennt beide Apps (%s)", v, O[i].pfad, z(f)));
        if (O[i].rot) pruefe(f && kern_ampel(f) == AMPEL_ROT, a_fmt(A0, "%s: %s ist rot (eigene Spieldateien)", v, O[i].pfad));
        if (beide && f) {   /* eine der beiden Apps ganz weg: der gemeinsame Ordner ist nicht dabei */
            for (int q = 0; q < K->Funde.n; q++) ((eintrag *)K->Funde.e[q])->Wahl = false;
            int n = 0; for (int q = 0; q < K->Funde.n; q++) { eintrag *g = K->Funde.e[q]; if (g->KachelId && !strcmp(g->KachelId, O[i].eine)) { g->Wahl = true; n++; } if (g->ToolKachel && g->ToolKachel->KachelId && !strcmp(g->ToolKachel->KachelId, O[i].eine)) g->Wahl = true; }
            kern_abhaengige_mitnehmen(K);
            pruefe(n > 0 && !f->Wahl, a_fmt(A0, "beide: %s allein gewählt - %s bleibt", O[i].eine, O[i].pfad));
        }
    }
    eintrag *u = zu("/user/data/ura"), *l = zu("/user/data/ura-llvm-test.log"), *d = zu("/user/data/ps5-drive"), *t = zu("/user/data/lmkg-tv");
    pruefe(u && !strcmp(kopf(u), beide ? "PPSA99796" : "-") && kern_ampel(u) == AMPEL_ROT && (beide || strstr(z(u), "gehört zu Project Ura")), a_fmt(A0, "%s: /data/ura bei Project Ura, rot (%s | %s)", v, kopf(u), z(u)));
    pruefe(l && (beide ? !strcmp(kopf(l), "PPSA99796") || strstr(z(l), "Project Ura") != NULL : strstr(z(l), "Project Ura") != NULL), a_fmt(A0, "%s: ura-llvm-test.log gehört zu Project Ura (%s | %s)", v, kopf(l), z(l)));
    pruefe(d && !strcmp(kopf(d), beide ? "PPSA99582" : "-"), a_fmt(A0, "%s: /data/ps5-drive bei PS5LM Strata (%s | %s)", v, kopf(d), z(d)));
    pruefe(t && !strcmp(kopf(t), !strcmp(v, "keine") ? "-" : "PPSA74210"), a_fmt(A0, "%s: /data/lmkg-tv bei Lmkg TV (%s | %s)", v, kopf(t), z(t)));
    printf("FEHLERZAHL %d\n", fehler);
    return fehler ? 1 : 0;
}
