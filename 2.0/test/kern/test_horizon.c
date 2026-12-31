/* PS5 Cleanup 2.0 - Prüfung 792 (P2-1, P3-3): /data/horizon von Prospero Horizon. Aufruf: test_horizon <w> mit|ohne|umbenannt */
#include "../../kern/ablauf.h"
#include <stdio.h>
#include <string.h>
static arena *A0; static kern *K; static int fehler;
static void still(void *k, const char *z) { (void)k; (void)z; }
static void pruefe(bool ok, const char *t) { printf("%s %s\n", ok ? "OK  " : "FAIL", t); if (!ok) fehler++; }
static const char *z(const eintrag *f) { return f ? kern_zeile(A0, f) : "nicht da"; }
/* Kennung der Kachel, in deren Block der Eintrag steht ("-" = in keinem) */
static const char *kopf(const eintrag *f)
{
    if (!f) return "fehlt";
    if (f->ToolKachel && f->ToolKachel->KachelId) return f->ToolKachel->KachelId;
    for (int i = 0; i < K->Funde.n; i++) { const eintrag *g = K->Funde.e[i]; if (g != f && g->KachelId && !strcmp(ablauf_block_schluessel(A0, g), ablauf_block_schluessel(A0, f))) return g->KachelId; }
    return "-";
}
int main(int argc, char **argv)
{
    if (argc < 3) return 2;
    A0 = arena_neu(); const char *v = argv[2];
    datei_optionen o = { .wurzel = argv[1], .sortiert = true, .ordnergroesse_null = true, .test_einspielungen = true, .test_hier = "." };
    K = kern_neu(zugriff_datei(&o)); K->melde = still;
    kern_selbstschutz_eigener_pfad(K, "/user/data/homebrew/PS5Cleanup"); kern_selbstschutz_ermitteln(K); kern_suche_funde(K);
    const eintrag *welt = NULL, *rest = NULL, *nu = NULL;
    for (int i = 0; i < K->Funde.n; i++) { const eintrag *f = K->Funde.e[i];
        for (int j = 0; j < f->PfadeBasis.n; j++) { const char *p = f->PfadeBasis.e[j];
            if (!strcmp(p, "/user/data/horizon/saves/Welt1")) welt = f;
            if (!strcmp(p, "/user/data/nuvio")) nu = f;
            if (!strcmp(p, "/user/data/horizon/accounts") || !strcmp(p, "/user/data/horizon")) rest = f; } }
    const char *soll = !strcmp(v, "mit") ? "PPSA99364" : "-";
    const char *nr = z(rest), *nw = z(welt);
    pruefe(rest && !strcmp(kopf(rest), soll), a_fmt(A0, "%s: der Ordner steht bei %s, nie bei Horizon Forbidden West (ist: %s | %s)", v, soll, kopf(rest), nr));
    pruefe(welt && welt != rest && !strcmp(kopf(welt), soll), a_fmt(A0, "%s: die Welt steht einzeln und bei %s (ist: %s | %s)", v, soll, kopf(welt), nw));
    pruefe(rest && kern_ampel(rest) == AMPEL_ROT, a_fmt(A0, "%s: der übrige Ordner ist rot (Anmeldung)", v));
    pruefe(rest && !!strstr(nr, "Minecraft") == !!strcmp(v, "umbenannt"), a_fmt(A0, "%s: der Name nennt die Welten nur, solange welche darin liegen (%s)", v, nr));
    pruefe(nu && !strcmp(kopf(nu), "PPSA99996"), a_fmt(A0, "%s: /data/nuvio steht wie in 1.9 bei der Kachel Nuvio Pro (ist: %s | %s)", v, kopf(nu), z(nu)));
    printf("FEHLERZAHL %d\n", fehler);
    return fehler ? 1 : 0;
}
