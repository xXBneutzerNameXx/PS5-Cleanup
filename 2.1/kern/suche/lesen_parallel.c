/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.1 - Baustein Erkennung, Teil von kern/kern_suche.c: Programmdateien gleichzeitig lesen (NEU 28.12.2026).
 * Wird von kern_suche.c eingebunden (#include) - nicht einzeln übersetzen.
 *
 * da_Chris86 28.12.2026 19:23-19:26: "wie kann es sein, dass die Laufwerke denselben Fortschritt haben? ... Für was haben wir denn die ganzen CPU-Cores?"
 * Bis dahin las EIN Faden alle Programmdateien nacheinander, nach Größe gemischt über alle Laufwerke - die SSD wartete auf das USB-Laufwerk.
 * Jetzt hat jedes Laufwerk seine eigenen Leser (interne SSD 3, M.2 2, jedes USB-Laufwerk und der erweiterte Speicher 1), kleinste Datei zuerst.
 * Jeder Leser schreibt nur in das Feld seiner Datei und in seinen eigenen Speicher; ausgewertet wird erst danach im Hauptablauf (nachtrag.c), in
 * derselben Reihenfolge wie bisher. Ein Laufwerk, das nicht antwortet, hält nur seinen eigenen Leser auf (Frist LESE_FRIST_S wie bisher).
 * Nur lesen. */
#define REZ_LESER_MAX 12
typedef struct { rscan st; antwort antw; long long mzt; const char *mw; bool merk, da; } rez_vor;   /* merk: steht unverändert in der Merkliste; da: vorab gelesen, antw gilt */
typedef struct { kern *k; const sliste *dateien; rez_vor *vor; int *folge; int n, naechste, ort, leser; char wurzel[32]; } rez_reihe;   /* ein Laufwerk */
typedef struct { rez_reihe *q; arena *erg; pthread_t t; bool an, fertig, misst; } rez_leser;
static bool REZ_VORAB = false;   /* die Leser haben gelesen; sonst liest der Hauptablauf alles selbst und führt den Fortschritt (nachtrag.c) */
static volatile bool REZ_HALT = false;
static double REZ_AB = 0;   /* Anfang des Lesens - nur Protokoll */
static rez_leser REZ_LESER[REZ_LESER_MAX]; static int REZ_LESER_N = 0;
static mtab rez_umziehen(arena *a, const mtab *alt)   /* kleine Ergebnis-Tabelle in den Speicher, der bis zum Schluss bleibt (Reihenfolge wie vorher) */
{
    mtab n = mt_neu(true);
    for (int j = 0; j < alt->n; j++) mt_setze(a, &n, a_kopie(a, alt->e[j].k), alt->e[j].v);
    return n;
}
static void *rez_lese_faden(void *x)
{
    rez_leser *l = x; rez_reihe *q = l->q;
    zugriff_kein_wechsel = true; zugriff_messen_mit(l->misst);
    for (;;) {
        const int j = __atomic_fetch_add(&q->naechste, 1, __ATOMIC_RELAXED);
        if (j >= q->n || __atomic_load_n(&q->k->abbruch, __ATOMIC_RELAXED) || __atomic_load_n(&REZ_HALT, __ATOMIC_RELAXED) || __atomic_load_n(&REZ_ZEIT_AUS, __ATOMIC_RELAXED) || rez_jetzt() > REZ_BIS) break;
        const int i = q->folge[j]; rez_vor *v = &q->vor[i]; const char *p = q->dateien->e[i];
        basis_wo_setzen("Nachschauen, Programme lesen", "scan, reading programs", p);
        arena *fa = arena_neu();   /* eigener Speicher je Programm */
        v->st.a = fa; v->st.halt = &REZ_HALT;
        antwort r = q->k->S->z->stuecke(q->k->S->z, fa, p, BELEG_STUECK, rez_weiter, &v->st);
        if (r.code != 552) {   /* 552: nur als Besitzer lesbar - das macht der Hauptablauf selbst */
            v->antw = r; v->antw.text = r.code >= 400 ? a_kopie(l->erg, r.text) : "";
            v->st.zahl = rez_umziehen(l->erg, &v->st.zahl); v->st.nur_genannt = rez_umziehen(l->erg, &v->st.nur_genannt); v->st.wege = mt_neu(true);
            v->st.a = NULL; v->st.halt = NULL;
            __atomic_store_n(&v->da, !v->st.abbruch, __ATOMIC_RELEASE);
        }
        arena_frei(fa);
    }
    __atomic_store_n(&l->fertig, true, __ATOMIC_RELEASE);
    return NULL;
}
static void rez_vorab_frei(void)   /* nach dem Auswerten (oder Abbruch): Speicher der Leser */
{
    for (int l = 0; l < REZ_LESER_N; l++) { arena_frei(REZ_LESER[l].erg); REZ_LESER[l].erg = NULL; }
    REZ_LESER_N = 0;
}
/* was je Laufwerk gelesen ist - nur Anzeige (Balken, Ring) */
static void rez_stand(kern *k, const rez_reihe *q, int qn, long long gesamt)
{
    long long da[4] = { 0, 0, 0, 0 }, alle = 0;
    for (int i = 0; i < qn; i++) { int m = __atomic_load_n(&q[i].naechste, __ATOMIC_RELAXED); if (m > q[i].n) m = q[i].n;
                                   for (int j = 0; j < m; j++) { long long g = __atomic_load_n(&q[i].vor[q[i].folge[j]].st.gelesen, __ATOMIC_RELAXED); if (q[i].ort >= 0 && q[i].ort < 4) da[q[i].ort] += g; alle += g; } }
    /* Prüfung 766 P3-2b: fertig ist ein Speicher, wenn seine Leser alle Dateien durch haben - auch wenn eine nicht lesbar oder inzwischen kleiner war */
    for (int o = 0; o < 4; o++) {
        bool dabei = false, offen = false;
        for (int i = 0; i < qn; i++) if (q[i].ort == o) { dabei = true; if (__atomic_load_n(&q[i].naechste, __ATOMIC_RELAXED) < q[i].n) offen = true; }
        for (int l = 0; l < REZ_LESER_N; l++) if (REZ_LESER[l].q->ort == o && !__atomic_load_n(&REZ_LESER[l].fertig, __ATOMIC_ACQUIRE)) offen = true;
        if (dabei && !offen && REZ_VORAB && !__atomic_load_n(&REZ_ZEIT_AUS, __ATOMIC_RELAXED) && !REZ_HALT && !__atomic_load_n(&k->abbruch, __ATOMIC_RELAXED)) da[o] = k->SUCHE_LW_GES[o];
    }
    for (int o = 0; o < 4; o++) { k->SUCHE_LW_DA[o] = da[o]; if (!k->SUCHE_LW_MS[o] && k->SUCHE_LW_GES[o] > 0 && da[o] >= k->SUCHE_LW_GES[o]) k->SUCHE_LW_MS[o] = (int)((rez_jetzt() - REZ_AB) * 1000.0) + 1; }
    k->SUCHE_TEIL = gesamt > 0 ? (int)(alle >= gesamt ? KERN_SUCHE_TEILE : alle * KERN_SUCHE_TEILE / gesamt) : KERN_SUCHE_TEILE;
}
/* rord: Dateien nach Größe, rgr: Größen. Gelesen wird, was im Hauptablauf an die Reihe kommt (REZ_GESAMT_MAX) und nicht unverändert in der Merkliste steht */
static rez_vor *rez_vorab_lesen(kern *k, const sliste *dateien, const int *rord, const long long *rgr)
{
    const int n = dateien->n;
    rez_vor *vor = a_hole(A, sizeof *vor * (size_t)(n > 0 ? n : 1));
    rez_reihe q[REZ_LESER_MAX]; int qn = 0; long long summe = 0, gesamt = 0;
    memset(q, 0, sizeof q); rez_vorab_frei(); REZ_HALT = false; REZ_FORT_GESAMT = 0; REZ_VORAB = false;
    for (int o = 0; o < 4; o++) { k->SUCHE_LW_GES[o] = 0; k->SUCHE_LW_DA[o] = 0; k->SUCHE_LW_MS[o] = 0; }
    for (int ri = 0; ri < n; ri++) {
        const int i = rord[ri]; const char *p = dateien->e[i]; rez_vor *v = &vor[i];
        if (summe + rgr[i] > REZ_GESAMT_MAX) break;
        summe += rgr[i];
        v->st = (rscan){ k, NULL, mt_neu(true), mt_neu(true), mt_neu(true), {0}, 0, false, false, false, false };
        v->st.pw = 0xcbf29ce484222325ULL;
        v->mzt = MERK_PFAD[0] ? merk_zeit(k, p) : -1;
        v->mw = v->mzt >= 0 ? mt_hole(&MERK, p) : NULL;
        if (v->mw) { rscan probe = v->st; int r = -1; probe.a = arena_neu(); v->merk = merk_uebernehmen(v->mw, rgr[i], v->mzt, &probe, &r); arena_frei(probe.a); if (v->merk) continue; }
        int o = kern_pfad_ort(p); if (o < 0 || o > 3) o = ORT_INTERN;
        char w[32] = ""; if (o != ORT_INTERN && !strncmp(p, "/mnt/", 5)) { const char *e = strchr(p + 5, '/'); size_t l = e ? (size_t)(e - p) : strlen(p); if (l < sizeof w) { memcpy(w, p, l); w[l] = 0; } }
        int j = 0; while (j < qn && strcmp(q[j].wurzel, w)) j++;
        if (j == qn) {
            if (qn == REZ_LESER_MAX) j = 0;   /* mehr Laufwerke als Leser: beim ersten mitlesen */
            else { qn++; q[j].k = k; q[j].dateien = dateien; q[j].vor = vor; q[j].folge = a_hole(A, sizeof(int) * (size_t)n); q[j].ort = o; q[j].leser = o == ORT_INTERN ? 3 : o == ORT_M2 ? 2 : 1; snprintf(q[j].wurzel, sizeof q[j].wurzel, "%s", w); }
        }
        q[j].folge[q[j].n++] = i; gesamt += rgr[i]; k->SUCHE_LW_GES[o] += rgr[i];
        s_stuecke_vorab(k->S, p);
    }
    if (!k->S->z->parallel || !k->S->z->stuecke || gesamt == 0) { rez_stand(k, q, 0, gesamt == 0 ? 0 : 1); return vor; }   /* Nachbau aus einem Mitschnitt: der Hauptablauf liest wie bisher selbst */
    int ln = 0; REZ_AB = rez_jetzt(); REZ_VORAB = true;
    for (int runde = 0; runde < 3; runde++) for (int j = 0; j < qn; j++) {   /* erst jedem Laufwerk einen, dann die weiteren */
        if (runde >= q[j].leser || runde >= q[j].n || ln == REZ_LESER_MAX) continue;
        rez_leser *l = &REZ_LESER[ln]; memset(l, 0, sizeof *l); l->q = &q[j]; l->erg = arena_neu(); l->misst = zugriff_misst();
        l->an = basis_faden(&l->t, rez_lese_faden, l) == 0;
        if (!l->an) { arena_frei(l->erg); l->erg = NULL; continue; }   /* kein Faden: was übrig bleibt, liest der Hauptablauf */
        ln++; REZ_LESER_N = ln;
    }
    if (ln == 0) REZ_VORAB = false;
    for (bool alle = false; !alle; ) {
        alle = true; for (int l = 0; l < ln; l++) if (!__atomic_load_n(&REZ_LESER[l].fertig, __ATOMIC_ACQUIRE)) alle = false;
        rez_stand(k, q, qn, gesamt);
        if (!REZ_HALT && s_speicher_halt()) __atomic_store_n(&REZ_HALT, true, __ATOMIC_RELAXED);
        if (!alle) { struct timespec w = { 0, 20 * 1000000L }; nanosleep(&w, NULL); }
    }
    for (int l = 0; l < ln; l++) pthread_join(REZ_LESER[l].t, NULL);
    if (k->abbruch) { rez_vorab_frei(); wirf(AUSN_ABBRUCH, ""); }
    if (REZ_HALT) { REZ_HALT = false; rez_vorab_frei(); s_speicher_pruefen("Programme lesen"); for (int i = 0; i < n; i++) vor[i].da = false; REZ_VORAB = false; }   /* Speicherbremse: wirft; ging es inzwischen wieder, liest der Hauptablauf */
    return vor;
}
