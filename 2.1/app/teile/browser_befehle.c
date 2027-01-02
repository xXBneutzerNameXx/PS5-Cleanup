/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.1 - Baustein Oberfläche, Teil von app/app.c: Bedienung im Browser - Daten und Befehle.
 * Wird von app.c eingebunden (#include) - nicht einzeln übersetzen. Aufgeteilt 26.12.2026 ohne Änderung am Code. */
/* =================================================================== NEU 1.0.9: Bedienung im Browser - Daten und Befehle
 * (da_Chris86 08.11.2026 16:09-16:12: "mit Maus und Tastatur ... am Handy mit Touch", "Wieso wird es gestreamt? Das ist doch Quatsch",
 * keine Freigabe, immer an.) Der Browser bekommt den Zustand der App und die Liste als JSON (fern.c), seine Seite (fern_seite.html) baut
 * sich daraus selbst auf. Seine Befehle führt der Hauptfaden aus wie einen Tastendruck am Controller - mit denselben Prüfungen: Testmodus,
 * gesperrte Einträge, "nur einzeln", die Frage muss die gerade gestellte sein (Nummer), "Löschen" erst nach 1,5 s Halten (auch hier
 * gezählt: frühestens 1,5 s nachdem die Frage erschienen ist), bei der vollständigen Bereinigung genau das Wort LÖSCHEN.
 * Am Fernseher läuft alles mit: was im Browser passiert, sieht man dort (dieselbe App, derselbe Zustand). */
static bool tv_vorrang(int t)   /* Tasten am Controller zuerst hierher: die Info-Seite der Browser-Bedienung schließen */
{
    if (fern_info_offen) { if (t == T_KREIS || t == T_X || t == T_OPTIONS) fern_info_offen = false; neu_zeichnen(); return true; }
    return false;
}
/* NEU 1.3 (Hintergrundbetrieb, Plan S5): Bilder und Videos - Sonys Löschdienst geht nur in einer App. Der Arbeitsfaden legt den Aufruf als
 * Auftrag ab; die TV-App sieht ihn im Zustand ("md"), meldet "an", ruft Sonys Dienst und meldet das Ergebnis (Befehl "md"). Ob eine TV-App
 * da ist, sagt ihr Lebenszeichen (Befehl "tv", jede Sekunde). Ohne TV-App bleiben Aufnahmen mit Grund stehen. Was danach wirklich weg ist,
 * prüft der Hintergrund wie bisher selbst (medium_loeschen wartet auf die Dateien). */
bool (*plattform_md_bereit)(char *grund, size_t gn) = NULL;
int (*plattform_md_auftrag)(const char *db, int *e, char *grund, size_t gn) = NULL;
static pthread_mutex_t md_m = PTHREAD_MUTEX_INITIALIZER;
static struct { int nr, zustand, e; char db[600], grund[200], wer[24]; } MD;   /* wer: Kennung der TV-App, deren Abholung angenommen ist */   /* zustand: 0 frei, 1 wartet auf die TV-App, 2 die TV-App ruft Sony, 3 Antwort da */
static volatile Uint32 tv_zuletzt;                                  /* letztes Lebenszeichen der TV-App (0 = keine) */
#ifdef HINTERGRUND
/* NEU 1.6 (PS5-Test da_Chris86 06.12.2026: die App-Anzeige stürzte ab, das Protokoll wusste nichts davon): 0 nie verbunden, 1 verbunden,
 * 2 ordentlich geschlossen, 3 verloren (meldet sich nicht mehr) - jeder Wechsel steht im Protokoll; bei "verloren" wird es gesichert */
static int tv_stand;
static void protokoll_sichern_still(void);
static void tv_wache(void)
{
    Uint32 z = __atomic_load_n(&tv_zuletzt, __ATOMIC_ACQUIRE);
    if (z && SDL_GetTicks() - z < 5000) {
        if (tv_stand == 3) ui_log(NULL, TP("App-Anzeige ist wieder verbunden.", "App display is connected again."));
        else if (tv_stand != 1) ui_log(NULL, TP("App-Anzeige verbunden.", "App display connected."));
        tv_stand = 1; return;
    }
    if (tv_stand == 1 && z) {
        tv_stand = 3;
        ui_log(NULL, TP("Die App-Anzeige meldet sich seit 5 Sekunden nicht mehr (Ruhemodus der PS5, geschlossen oder abgestürzt) – der Hintergrund arbeitet weiter.",
                        "The app display has not responded for 5 seconds (PS5 rest mode, closed or crashed) – the background keeps working."));
        protokoll_sichern_still();
    }
}
#endif
/* NEU 2.0 (Konsole .43, 28.12.2026 18:17): womit die Nummern der Aufträge (MD.nr) und der Liste (fd_liste_v) beginnen - mit der Laufzeit der PS5 (20 je Sekunde), nicht
 * mit 1. Die TV-App bleibt offen, wenn der Hintergrund neu startet (sie steht hinter einem Spiel still), und hielt Aufträge mit einer Nummer, die sie vom
 * vorigen Hintergrund schon kannte, für erledigt: Bilder und Videos blieben stehen, je 15 s Warten. So sind sie immer größer als alle vorigen */
static int zaehler_anfang(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (int)(((long long)t.tv_sec * 20 + t.tv_nsec / 50000000) & 0x3fffffff) + 1; }
static bool tv_da(void) { Uint32 z = __atomic_load_n(&tv_zuletzt, __ATOMIC_ACQUIRE); return z && SDL_GetTicks() - z < 3000; }
static bool hg_md_bereit(char *g, size_t gn)
{
    /* 1.5 (Rückmeldung #510, 1.4 App): beim ersten Durchlauf blieben Aufnahmen stehen ("App offen lassen"), obwohl die App offen war -
     * ihr Lebenszeichen kam während des Löschens kurz nicht durch. Jetzt bis zu 15 s darauf warten, statt sofort aufzugeben. */
    /* ohne TV-App (nur die ELF) nur einmal je Lauf warten, nicht bei jeder Aufnahme wieder (md_schon_gewartet, zurückgesetzt in starte) */
    if (!md_schon_gewartet) for (Uint32 t0 = SDL_GetTicks(); !tv_da() && SDL_GetTicks() - t0 < 15000; ) SDL_Delay(100);
    if (tv_da()) { md_schon_gewartet = false; return true; }
    /* NEU 1.9 (da_Chris86 17.12.2026, vollständige Bereinigung nur über die Browser-Bedienung, App zu: 7 Aufnahmen blieben stehen - "die ELF und die
     * App müssen und sollen die gleiche Funktion haben"): ist keine App da, öffnet der Hintergrund sie selbst (wie ein Kachel-Druck) und wartet bis
     * 30 s auf ihr Lebenszeichen. Nur wenn sie sich nicht öffnen lässt, bleiben die Aufnahmen mit Grund stehen - einmal je Lauf versucht. */
    if (!md_schon_geoeffnet) {
        md_schon_geoeffnet = true;
        int e = plattform_app_oeffnen();
        char mt[200];
        if (e >= 0) snprintf(mt, sizeof mt, "%s", TP("Bilder und Videos: die App PS5 Cleanup war nicht offen – sie wird jetzt geöffnet (Sonys Löschdienst geht nur in einer App).",
                                                     "Pictures and videos: the PS5 Cleanup app was not open – opening it now (Sony's delete service works only inside an app)."));
        else {
            /* NEU 2.0 (Wächter-Fund #3122): beide Versuche ins Protokoll; 0x80020008 (Exec format error) heißt fast immer: kstuff
             * läuft nicht - dann startet keine Homebrew-App, auch nicht über die Kachel */
            char c2[24] = "";
            if (plattform_app_codes[1] != 1) snprintf(c2, sizeof c2, ", 0x%08X", (unsigned)plattform_app_codes[1]);
            md_ohne_kstuff = plattform_app_codes[0] == (int)0x80020008 || plattform_app_codes[1] == (int)0x80020008;
            snprintf(mt, sizeof mt, TP("Bilder und Videos: die App PS5 Cleanup ließ sich nicht öffnen (0x%08X%s).", "Pictures and videos: the PS5 Cleanup app could not be opened (0x%08X%s)."),
                     (unsigned)(plattform_app_codes[0] != 1 ? plattform_app_codes[0] : e), c2);
            if (md_ohne_kstuff) { size_t l = strlen(mt); snprintf(mt + l, sizeof mt - l, "%s", TP(" Meist läuft kstuff nicht.", " Usually kstuff is not running.")); }
        }
        ui_log(NULL, mt);
        if (e >= 0) for (Uint32 t0 = SDL_GetTicks(); !tv_da() && SDL_GetTicks() - t0 < 30000; ) SDL_Delay(100);
        if (tv_da()) { md_schon_gewartet = false; ui_log(NULL, TP("Die App ist da – die Bilder und Videos löscht sie jetzt.", "The app is there – it now deletes the pictures and videos.")); return true; }
        if (e >= 0) ui_log(NULL, TP("Bilder und Videos: die App wurde geöffnet, hat sich aber in 30 Sekunden nicht gemeldet.", "Pictures and videos: the app was opened but did not report within 30 seconds."));   /* Prüfung 695 (P3-4) */
    }
    md_schon_gewartet = true;
    if (md_ohne_kstuff) { snprintf(g, gn, "%s", T("die PS5-Cleanup-App startet nicht – meist läuft kstuff nicht: kstuff laden, dann Bilder und Videos noch einmal löschen",
                                                  "the PS5 Cleanup app does not start – usually kstuff is not running: load kstuff, then delete the pictures and videos again")); return false; }
    snprintf(g, gn, "%s", T("Bilder und Videos löscht Sonys Dienst nur in einer App – dafür die PS5-Cleanup-App (Kachel) offen lassen",
                            "Sony's service deletes pictures and videos only inside an app – keep the PS5 Cleanup app (tile) open for this"));
    return false;
}
/* F-146 (.44 02.01.2027 19:31, gemessen): je Aufnahme vergingen 0,4 s, Sony selbst braucht davon unter 0,1 s. Ein großer Teil war die Übergabe: bis zu 120 ms, bis der
 * Auftrag im Zustand stand, und noch einmal so lange bis zur Zuteilung. md_eilig schickt beides sofort. Es bleibt bei abholen ("an"), zuteilen, ausführen - einer nach dem
 * anderen: gleich zugeteilt hätte eine TV-App, die hinter einem Spiel stillstand, ihn später noch ausgeführt, obwohl er schon abgesagt war (Code-Prüfung 828 Nr. 1). */
static volatile bool md_eilig;
static int hg_md_auftrag(const char *db, int *e, char *g, size_t gn)
{
    if (!hg_md_bereit(g, gn)) return 0;
    const uint64_t mess_a = mess_ms();
    pthread_mutex_lock(&md_m); MD.nr = MD.nr ? MD.nr + 1 : zaehler_anfang(); snprintf(MD.db, sizeof MD.db, "%s", db); MD.grund[0] = 0; MD.zustand = 1; MD.wer[0] = 0; pthread_mutex_unlock(&md_m);
    md_eilig = true; neu_zeichnen();
#ifdef VORSCHAU
    printf("MD angeboten %s\n", db); fflush(stdout);   /* lauf_anzeige.sh Teil 5d */
#endif
    Uint32 t0 = SDL_GetTicks(); int z;
    for (;;) {   /* höchstens 15 s, bis die TV-App ihn abholt, dann bis zur Antwort (Sony selbst: 30 s) */
        Uint32 d = SDL_GetTicks() - t0;
        pthread_mutex_lock(&md_m); z = MD.zustand; pthread_mutex_unlock(&md_m);
        if (z == 3 || (z == 1 && d >= 15000) || (z == 2 && d >= 55000)) break;   /* 1.5 (#510): Abholen bis 15 s (vorher 5 s) */
        SDL_Delay(10);   /* F-143: bis 2.1 50 - bei 1.834 Aufnahmen hintereinander zählt das */
    }
    int r;
    pthread_mutex_lock(&md_m);
    if (MD.zustand == 3) { *e = MD.e; snprintf(g, gn, "%s", MD.grund); r = MD.e == -2 ? 2 : 1; }   /* -2: die TV-App bekam von Sony keine Antwort */
    else if (MD.zustand == 1) { snprintf(g, gn, "%s", T("die PS5-Cleanup-App hat den Auftrag nicht abgeholt", "the PS5 Cleanup app did not pick up the job")); r = 0; }
    else { snprintf(g, gn, "%s", T("die PS5-Cleanup-App hat nicht geantwortet (45 s)", "the PS5 Cleanup app did not answer (45 s)")); r = 2; }
    MD.zustand = 0; MD.db[0] = 0;
    pthread_mutex_unlock(&md_m);
    md_zn++; md_zs += mess_ms() - mess_a;
#ifdef VORSCHAU
    printf("MD fertig %llu ms %s\n", (unsigned long long)(mess_ms() - mess_a), db); fflush(stdout);
#endif
    neu_zeichnen();
    return r;
}
static int fd_liste_v = 0, fd_info_i = -1, fd_info_fg = -1;
static bool fd_liste_ok(void) { return GESUCHT && ablauf_verbunden(&A) && !G.beschaeftigt; }
static void fj_roh(cJSON *o, const char *k, const char *v) { cJSON_AddStringToObject(o, k, v ? v : ""); }   /* Prüfung 722 P3-1: getippter Text - nie umformen */
static void fj_s(cJSON *o, const char *k, const char *v) { char mp[2048]; v = mz_anzeige(v, mp, sizeof mp); cJSON_AddStringToObject(o, k, v ? v : ""); }   /* NEU 1.9: pl/ru Wortform wie am Fernseher */
/* Prüfung 748 P3-7: ein Name, den der Browser zurückschickt, kam durch fj_s (pl/ru-Wortform angepasst) - verglichen wird mit derselben Fassung */
static bool fj_gleich(const char *vom_browser, const char *roh) { char mp[2048]; const char *v = mz_anzeige(roh, mp, sizeof mp); return vom_browser && !strcmp(vom_browser, v ? v : ""); }
static void fj_n(cJSON *o, const char *k, double v) { cJSON_AddNumberToObject(o, k, v); }
static void fj_b(cJSON *o, const char *k, bool v) { cJSON_AddBoolToObject(o, k, v); }
static const char *ampel_t(int a) { return a == AMPEL_ROT ? "r" : a == AMPEL_GELB ? "y" : "g"; }
/* Zeiger -> Nummer in K->Funde (offene Adressierung, einmal je Liste) */
typedef struct { const eintrag **k; int *v; int cap; } fd_nr_t;
static void fd_nr_bauen(fd_nr_t *t, arena *a)
{
    t->cap = 16; while (t->cap < K->Funde.n * 2 + 2) t->cap *= 2;
    t->k = a_hole(a, sizeof(eintrag *) * (size_t)t->cap); t->v = a_hole(a, sizeof(int) * (size_t)t->cap);
    memset(t->k, 0, sizeof(eintrag *) * (size_t)t->cap);
    for (int i = 0; i < K->Funde.n; i++) {
        size_t h = ((uintptr_t)K->Funde.e[i] >> 4) & (size_t)(t->cap - 1);
        while (t->k[h]) h = (h + 1) & (size_t)(t->cap - 1);
        t->k[h] = K->Funde.e[i]; t->v[h] = i;
    }
}
static int fd_nr(const fd_nr_t *t, const eintrag *f)
{
    if (!f || f == &RESTE_ZEILE) return -1;
    size_t h = ((uintptr_t)f >> 4) & (size_t)(t->cap - 1);
    while (t->k[h]) { if (t->k[h] == f) return t->v[h]; h = (h + 1) & (size_t)(t->cap - 1); }
    return -1;
}
/* die Liste: alle Einträge (Nummer = Stelle in K->Funde) und je Bereich die Blöcke wie am Fernseher (größte zuerst, "Reste" unten) */
/* NEU 2.0 (N5): ein Block als JSON - für die Bereiche und die Kacheln (fd_titel_json) gleich */
static void fd_block_json(cJSON *bl, const kblock *xb, int k, fd_nr_t *nr)
{
    const fd_stand st = fd_merken();
    cJSON *y = cJSON_CreateObject(); bool reste = (*xb).kopf == &RESTE_ZEILE; fj_n(y, "k", k);   /* NEU 2.0 (N5): Bereich des Blocks */
    fj_n(y, "kopf", reste ? -1 : fd_nr(nr, (*xb).kopf));
    fj_s(y, "name", (*xb).name ? (*xb).name : "");
    fj_s(y, "g", (*xb).groesse_da ? groesse_von(fa, (*xb).bytes, (*xb).gekappt) : "…");
    fj_n(y, "b", (*xb).groesse_da ? (double)(*xb).bytes : -1);
    if ((*xb).ohne_kachel) fj_b(y, "ok", true);
    if ((*xb).gruppe) fj_n(y, "gr", (*xb).gruppe);   /* NEU 1.0.10: einzelne Programmdatei - bleibt auch bei A–Z unten */
    if (reste) { fj_s(y, "s", T("nichts geht verloren", "nothing is lost")); fj_s(y, "a", "g"); }
    else {
        fj_s(y, "s", schild_text((*xb).kopf, k)); fj_s(y, "a", ampel_t(kern_ampel((*xb).kopf)));
        const char *bid = bild_kennung(block_bild(&(*xb))); if (bid && strlen(bid) < 16) fj_s(y, "i", bid);
        const char *da = kern_art_info(fa, (*xb).kopf); if (!da[0]) da = kern_folge((*xb).kopf);
        fj_s(y, "da", da);
    }
    cJSON *t = cJSON_AddArrayToObject(y, "t");
    for (int j = 0; j < (*xb).teile.n; j++) {
        int n = fd_nr(nr, (*xb).teile.e[j]); if (n < 0) continue;
        cJSON *u = cJSON_CreateObject(); fj_n(u, "e", n);
        fj_s(u, "n", (!reste && (*xb).teile.e[j] == (*xb).kopf && kopf_kurz((*xb).teile.e[j], (*xb).name)) ? kopf_kurz((*xb).teile.e[j], (*xb).name)
                   : reste ? ohne_ort_vorne(kern_zeile_anzeige(fa, (*xb).teile.e[j])) : unter_name(&(*xb), j, ohne_jb_start(ohne_kopf_jb((*xb).kopf, nach_name(ohne_ort_vorne(kern_zeile_anzeige(fa, (*xb).teile.e[j])), (*xb).name)
                                                                                                ? nach_name(ohne_ort_vorne(kern_zeile_anzeige(fa, (*xb).teile.e[j])), (*xb).name)
                                                                                                : ohne_ort_vorne(kern_zeile_anzeige(fa, (*xb).teile.e[j]))), k)));   /* Prüfung 745 P3-1: wie teil_name am Fernseher */
        if (!reste && teil_ebene(&(*xb), j) > 1) fj_n(u, "eb", teil_ebene(&(*xb), j));   /* NEU 1.1: Untergruppe */
        if (!reste && rt_bleibt((*xb).teile.e[j])) fj_b(u, "bl", true);   /* NEU 2.0: gesperrt und geht nie mit - zählt beim Haken der Kachel nicht (rt_kachel_zustand) */
        cJSON_AddItemToArray(t, u);
    }
    cJSON_AddItemToArray(bl, y); fd_zurueck(st);
}
/* NEU 2.0 (N5): Kacheln je Reiter für Browser und TV-App - Blöcke im selben Format wie die Bereiche */
static void fd_titel_json(cJSON *o, fd_nr_t *nr)
{
    cJSON *ra = cJSON_AddArrayToObject(o, "reiter");
    for (int r = 0; r < 3; r++) {
        cJSON *rr = cJSON_CreateObject(); fj_n(rr, "r", r); fj_s(rr, "name", rt_name(r));
        cJSON *ta = cJSON_AddArrayToObject(rr, "t");
        ktitel *tt = NULL; int n = rt_titel_gemerkt(r, sortierung, &tt);   /* K6: gemerkt */
        {   /* Zeile über den Kacheln wie schirm_kacheln */
            long long s = 0; bool alle = true; int inst = 0;
            for (int i = 0; i < n; i++) { if (tt[i].groesse_da) s += rt_titel_netto(fa, &tt[i]); else alle = false; if (tt[i].installiert) inst++; }   /* wie schirm_kacheln: ohne Gesperrtes */
            const char *zt = r == REITER_WEITERES ? BEREICHE_N(n) : TITEL_INST(n, inst);
            fj_s(rr, "zt", VERB(fa, zt, " · ", alle ? "" : T("mind. ", "min. "), kern_groesse_text(fa, s), " · ", sortierung == SORT_AZ ? "A–Z" : T("größte zuerst", "largest first")));
        }
        for (int i = 0; i < n; i++) {
            const fd_stand st = fd_merken();
            cJSON *y = cJSON_CreateObject(); const ktitel *q = &tt[i];
            fj_s(y, "id", q->id); fj_s(y, "n", q->name); fj_b(y, "inst", q->installiert);
            if (q->ohne_kachel) fj_b(y, "ok", true);   /* NEU 2.0 (27.12.2026): Programm ohne Kachel auf der PS5 - eigener Abschnitt */
            if (q->stick) fj_b(y, "us", true);   /* E-2712-18: USB-Symbol statt Bild */
            if (q->nur_pkg) fj_b(y, "np", true);   /* NEU 2.0 (Vorlage 26.12.2026): nicht installiert, nur Installationsdateien - eigener Abschnitt */
            {   /* NEU 2.0: Größe der Kachel wie am Fernseher (rt_netto) - ohne Gesperrtes, das nie mitgeht */
                long long weg = 0;
                if (q->groesse_da) for (int j = 0; j < q->bloecke.n; j++) { const kblock *xb = q->bloecke.e[j];
                    for (int u = 0; u < xb->teile.n; u++) { eintrag *e = xb->teile.e[u]; if (!rt_bleibt(e)) continue; groesse *gg = kern_eintrag_groesse_in(K, fa, e, true); if (gg) weg += gg->Bytes; } }
                fj_s(y, "gn", q->groesse_da ? kern_groesse_text(fa, q->bytes - weg > 0 ? q->bytes - weg : 0) : T("wird gezählt", "counting"));
            }
            fj_s(y, "g", q->groesse_da ? kern_groesse_text(fa, q->bytes) : "…"); fj_n(y, "b", q->groesse_da ? (double)q->bytes : -1);
            int kat = q->reiter == REITER_WEITERES ? q->kat : q->reiter == REITER_MEDIEN ? 6 : 1; fj_n(y, "k", kat);
            const eintrag *bf = rt_bild(q); if (bf) { const char *bid = bild_kennung(bf); if (bid && strlen(bid) < 16) fj_s(y, "i", bid); }
            cJSON *bl = cJSON_AddArrayToObject(y, "bl");
            for (int j = 0; j < q->bloecke.n; j++) { const kblock *xb = q->bloecke.e[j]; fd_block_json(bl, xb, xb->kopf ? xb->kopf->Kat : kat, nr); }
            cJSON_AddItemToArray(ta, y); fd_zurueck(st);
        }
        cJSON_AddItemToArray(ra, rr);
    }
}
static char *fd_liste_json(void)
{
    cJSON *o = cJSON_CreateObject();
    fj_n(o, "fg", such_nr); fj_n(o, "lv", fd_liste_v);
    cJSON *e = cJSON_AddArrayToObject(o, "e");
    for (int i = 0; i < K->Funde.n; i++) {
        const fd_stand st = fd_merken();
        eintrag *f = K->Funde.e[i]; cJSON *x = cJSON_CreateObject(); const char *g = NULL;
        const char *nm, *ws; zeile_teilen(f, f->Kat, &nm, &ws);
        fj_s(x, "n", nm); if (ws[0]) fj_s(x, "w", ws);
        fj_s(x, "z", ohne_ort_vorne(kern_zeile_anzeige(fa, f)));
        const char *gr = h_trim(fa, ablauf_eintrag_groesse(&A, f)); if (gr[0]) fj_s(x, "g", gr);
        groesse *gg = kern_eintrag_groesse_in(K, fa, f, true); fj_n(x, "b", gg ? (double)gg->Bytes : -1);
        fj_s(x, "a", ampel_t(kern_ampel(f))); fj_s(x, "s", schild_text(f, f->Kat));
#if defined(MITSCHNITT) || defined(VORSCHAU)   /* nur Test: Pfade je Eintrag, um die Liste gegen den Inhalt der Konsole zu halten */
        { cJSON *pl = cJSON_AddArrayToObject(x, "pf"); for (int q = 0; q < f->PfadeBasis.n && q < 40; q++) cJSON_AddItemToArray(pl, cJSON_CreateString(kern_ohne_identitaet_a(fa, f->PfadeBasis.e[q]))); fj_n(x, "pn", f->PfadeBasis.n); fj_n(x, "art", f->Art); }
#endif
        { const char *gd = gesichert_text(f); if (gd) fj_s(x, "gs", gd); }   /* NEU 2.0 (B12) */
        const char *ok = ort_kurz(anzeige_ort(f)); if (ok[0]) fj_s(x, "o", ok);
        if (ablauf_eintrag_gesperrt(&A, f, &g)) { fj_b(x, "x", true); if (g && g[0]) fj_s(x, "xg", g); }
        if (kern_nur_mit_spiel(K, f)) fj_b(x, "nms", true);   /* 1.4: für die Anzeige-App ("Gesperrt: nur mit dem Spiel") */
        if (f->Jailbreak) fj_b(x, "j", true);
        if (nur_einzeln_teil(0, f)) fj_b(x, "e", true);
        const char *bid = bild_kennung(f); if (bid && strlen(bid) < 16) fj_s(x, "i", bid);
        fj_n(x, "k", f->Kat);
        cJSON_AddItemToArray(e, x); fd_zurueck(st);
    }
    fd_nr_t nr; fd_nr_bauen(&nr, fa);
    cJSON *br = cJSON_AddArrayToObject(o, "bereiche");
    for (int ki = 0; ki < KAT_ANZ; ki++) {
        const fd_stand st = fd_merken();
        int k = ALLE_KAT[ki]; cJSON *b = cJSON_CreateObject();
        fj_n(b, "k", k); fj_s(b, "name", kern_kat_name(k)); fj_s(b, "info", kern_kat_info(k)); fj_b(b, "einzeln", ablauf_bereich_nur_einzeln(&A, k));
        cJSON *bl = cJSON_AddArrayToObject(b, "bl");
        kblock *x = NULL; int nb = bloecke_holen(fa, k, sortierung, &x);   /* NEU 1.1: dieselbe Reihenfolge wie am Fernseher */
        fj_s(b, "gs", bereich_groesse_text(fa, x, nb));   /* NEU 1.9: Summe des Reiters für die Zeile über der Liste */
        for (int i = 0; i < nb; i++) {
            fd_block_json(bl, &x[i], k, &nr);
        }
        cJSON_AddItemToArray(br, b); fd_zurueck(st);
    }
    fd_titel_json(o, &nr);   /* NEU 2.0 (N5) */
    char *s = cJSON_PrintUnformatted(o); cJSON_Delete(o);
    return s;
}
/* der Kasten zu einem Eintrag (wie rechts in der Auswahl am Fernseher) */
static void fd_info(cJSON *o, eintrag *f)
{
    cJSON *x = cJSON_AddObjectToObject(o, "info"); const char *grund = NULL;
    int k = f->Kat; bool gesp = ablauf_eintrag_gesperrt(&A, f, &grund);
    const char *nm, *ws; zeile_teilen(f, k, &nm, &ws);
    const char *gr = h_trim(fa, ablauf_eintrag_groesse(&A, f)); int o2 = anzeige_ort(f);
    fj_s(x, "titel", nm); fj_s(x, "unter", VERB(fa, gr, o2 != ORT_INTERN ? VERB(fa, gr[0] ? " · " : "", kern_ort_name(o2)) : ""));
    const char *bid = bild_kennung(f); if (bid && strlen(bid) < 16) fj_s(x, "i", bid);
    cJSON *ab = cJSON_AddArrayToObject(x, "abs");
    #define ABS(fr, tx, fa_) do { cJSON *z_ = cJSON_CreateObject(); if (fr) fj_s(z_, "f", fr); fj_s(z_, "t", tx); fj_s(z_, "c", fa_); cJSON_AddItemToArray(ab, z_); } while (0)
    ABS(T("Was wird gelöscht?", "What is deleted?"), ohne_ort_vorne(kern_zeile_anzeige(fa, f)), "t");
    int a = kern_ampel(f); const char *da = kern_art_info(fa, f); if (!da[0]) da = kern_folge(f);
    bool nie = gesp && grund && grund[0] && (f->Gesperrt || kern_nur_mit_spiel(K, f));
    if (nie) ABS(T("Warum nicht wählbar?", "Why can't I select it?"), grund, "y");
    else {
        ABS(T("Was passiert danach?", "What happens then?"), da, ampel_t(a));
        if (gesp && grund && grund[0]) ABS(NULL, grund, "y");
        else if (f->Jailbreak) ABS(NULL, kern_jb_hinweis(fa, f), "o");
        else if (f->Bezug) ABS(NULL, f->Bezug, "o");
    }
    ABS(f->Pfade.n == 1 && !(f->SmDatei && f->SmKachel && f->SmKachel->SmAppDaten) ? T("Ordner", "Folder") : T("Ordner", "Folders"), ordner_text(f), "d");   /* 1.8: mit App-Datenspeicher zwei (Prüfung 665) */
    #undef ABS
    fj_n(x, "e", fd_info_i);
}
static struct { Uint32 zeit; bool da[4]; long long frei[4], ges[4]; int usb_n; } fd_sp;
/* Prüfung 748 P3-6: Kennung der Kachel an Stelle pos (SKV) der Seite Sichern & Zurückholen - unabhängig von Stelle und Sortierung:
 * Ebene 0 der Schlüssel der Kachel (SKT.key), Ebene 1 Schlüssel der ersten Zeile des Teils + Konto, Ebene 2 Schlüssel der Zeile (gz.schl).
 * Als Zahl (FNV-1a, 31 Bit), damit beliebige Zeichen im Schlüssel den Weg durch den Browser nicht verfälschen. -1 = keine. */
static int sk_kennung_v(int pos)
{
    if (pos < 0 || pos >= SKVn) return -1;
    int e = sk_ebene(), idx = SKV[pos]; const char *a = NULL, *b = "";
    if (e == 0) { if (idx < 0 || idx >= SKTn) return -1; a = SKT[idx].key; }
    else if (e == 1) { if (idx < 0 || idx >= SKPn || SKP[idx].i0 < 0 || SKP[idx].i0 >= sp_n()) return -1; a = sp_z()[SKP[idx].i0].schl; b = SKP[idx].kid; }
    else { if (idx < 0 || idx >= sp_n()) return -1; a = sp_z()[idx].schl; }
    uint32_t h = 2166136261u;
    for (const char *q = a ? a : ""; *q; q++) { h ^= (unsigned char)*q; h *= 16777619u; }
    h ^= '|'; h *= 16777619u;
    for (const char *q = b; *q; q++) { h ^= (unsigned char)*q; h *= 16777619u; }
    return (int)(h & 0x7FFFFFFFu);
}
#include "../fern_tv.h"   /* NEU 1.1: was der Fernseher zeigt (Browserseite als Abbild der App) */
static char *fd_zustand_json(void)
{
    cJSON *o = cJSON_CreateObject();
    bool fertig = GESUCHT && ablauf_verbunden(&A);
    fj_s(o, "sprache", sp_kuerzel()); fj_s(o, "version", VERSION_ANZEIGE); if (eigenbau()) fj_s(o, "eigen", EIGENBAU_TEXT);   /* E-3012-02 */ fj_b(o, "testmodus", testmodus); fj_b(o, "sim", K->simulation);
    fj_s(o, "fassung", FASSUNG_ART);   /* NEU 1.3 (Codex-Prüfung 372) */
#ifdef HINTERGRUND   /* NEU 1.8: Kennzeichnung vor der Version wie am Fernseher (version_pille11) - die TV-App zeigt "App", die ELF-Oberfläche "ELF" */
    fj_s(o, "kennz", tv_da() && !tv_elf ? "App" : "ELF");
#else
    fj_s(o, "kennz", "ELF");
#endif
#ifdef NUR_LESEN
    fj_b(o, "nur_lesen", true);
#endif
    { char a[64]; fern_adresse(a, sizeof a); fj_s(o, "adresse", a); char u[32]; upd_holen(u, sizeof u); if (u[0]) fj_s(o, "update", u);
      if (u[0]) {   /* NEU 1.7: was neu ist - auch für die TV-App (bekam bisher nur die Nummer) */
          char (*p)[UPD_NEU_LAENGE] = malloc(sizeof(char[UPD_PUNKTE][UPD_NEU_LAENGE]));
          if (p) { bool s = false; int n = upd_punkte_holen(p, &s); cJSON *l = cJSON_AddArrayToObject(o, "update_p");
                   for (int i = 0; l && i < n; i++) cJSON_AddItemToArray(l, cJSON_CreateString(p[i])); fj_b(o, "update_s", s); free(p); }
      }
      pthread_mutex_lock(&upd_m);   /* NEU 1.8: Live-Kästchen - was der Rückmelde-Server geliefert hat, für TV-App und Browser */
      if (karte_sp[0] && (karte_n > 0 || karte_hinweis[0])) {
          cJSON *k = cJSON_AddObjectToObject(o, "karte"), *l = k ? cJSON_AddArrayToObject(k, "punkte") : NULL;
          for (int i = 0; l && i < karte_n; i++) cJSON_AddItemToArray(l, cJSON_CreateString(karte_p[i]));
          if (k) { fj_s(k, "hinweis", karte_hinweis); fj_s(k, "sp", karte_sp); fj_b(k, "upd", karte_upd); }
      }
      pthread_mutex_unlock(&upd_m);
    }
    /* Kopf: Konsole, Laufwerks-Kopplung, Jailbreak, Speicher (wie die Startseite) */
    {
        cJSON *x = cJSON_AddObjectToObject(o, "konsole");
        const char *reihe = kern_modell_name(K, T("Unbekanntes Modell", "Unknown model"));
        fj_s(x, "titel", KI.firmware[0] ? VERB(fa, reihe, " · Firmware ", KI.firmware) : reihe);
        fj_s(x, "unter", KI.modell[0] ? kern_modell_zeile(fa, KI.modell) : T("Modell nicht erkannt", "Model not detected"));
        kopplungsart ks = kern_kopplungs_stufe(K);
        const char *t = kern_laufwerk_text(K), *dp = strstr(t, ": ");
        cJSON *y = cJSON_AddObjectToObject(o, "kopplung");
        fj_s(y, "titel", dp ? a_kopie_n(fa, t, (size_t)(dp - t)) : t); { int la = kern_laufwerk_art(K); fj_s(y, "c", la == 1 ? "g" : la == 3 ? "y" : "d"); fj_s(y, "unter", kern_laufwerk_unter(K)); (void)ks; }   /* 1.5 */
        cJSON *z = cJSON_AddObjectToObject(o, "jailbreak");
        const char *warn = NULL, *jbt = fertig && !G.beschaeftigt ? kern_jailbreak_erkannt(K, fa, &warn) : NULL;
        fj_b(z, "geprueft", fertig && !G.beschaeftigt); if (jbt) fj_s(z, "titel", jbt);
        if (!fd_sp.zeit || SDL_GetTicks() - fd_sp.zeit > 5000) {
            for (int i = 0; i < 4; i++) fd_sp.da[i] = plattform_speicher(i, &fd_sp.frei[i], &fd_sp.ges[i]) && fd_sp.ges[i] > 0;
            fd_sp.usb_n = plattform_usb_anzahl(); fd_sp.zeit = SDL_GetTicks();
        }
        long long gef[4] = { 0, 0, 0, 0 }; if (fertig && !G.beschaeftigt) kern_bytes_je_ort(K, gef);
        const char *nm[4] = { T("Interne SSD", "Internal SSD"), T("M.2-SSD", "M.2 SSD"), T("Erweiterter Speicher", "Extended storage"),
                              fd_sp.usb_n > 1 ? a_fmt(fa, T("USB-Laufwerke (%d)", "USB drives (%d)"), fd_sp.usb_n) : T("USB-Laufwerk", "USB drive") };
        cJSON *sp = cJSON_AddArrayToObject(o, "speicher");
        for (int i = 0; i < 4; i++) if (fd_sp.da[i]) {
            cJSON *w = cJSON_CreateObject(); fj_s(w, "name", nm[i]); fj_n(w, "ges", (double)fd_sp.ges[i]); fj_n(w, "frei", (double)fd_sp.frei[i]); fj_n(w, "gef", (double)gef[i]);
            fj_s(w, "ges_t", kern_groesse_text(fa, fd_sp.ges[i])); fj_s(w, "frei_t", kern_groesse_text(fa, fd_sp.frei[i])); fj_s(w, "gef_t", kern_groesse_text(fa, gef[i]));
            cJSON_AddItemToArray(sp, w);
        }
    }
    pthread_mutex_lock(&md_m);   /* NEU 1.3 (Plan S5): Auftrag an die TV-App */
    if (MD.zustand == 1 || MD.zustand == 2) {   /* Codex-Prüfung 372 (P2): "an" + "wer" - ausführen darf nur die TV-App, deren Abholung angenommen ist */
        cJSON *m = cJSON_AddObjectToObject(o, "md"); fj_n(m, "nr", MD.nr); fj_s(m, "db", MD.db);
        if (MD.zustand == 2) { fj_b(m, "an", true); fj_s(m, "wer", MD.wer); }
    }
    pthread_mutex_unlock(&md_m);
    if (hinweis_bis && (Sint32)(hinweis_bis - SDL_GetTicks()) > 0) { cJSON *h = cJSON_AddObjectToObject(o, "hinweis"); fj_s(h, "t", hinweis_kurz); fj_n(h, "nr", hinweis_nr); }
    fj_n(o, "fg", such_nr); fj_n(o, "sn", nachschau_nr);
    /* welche Seite */
    const char *seite = G.art != D_KEINER ? "frage" : G.beschaeftigt ? (loeschseite ? "loeschen" : "arbeit") : fertig ? "liste" : "start";
    fj_s(o, "seite", seite);
    if (fd_liste_ok()) {
        fj_n(o, "lv", fd_liste_v);
        char *w = a_hole(fa, (size_t)K->Funde.n + 1);
        for (int i = 0; i < K->Funde.n; i++) w[i] = ((eintrag *)K->Funde.e[i])->Wahl ? '1' : '0';
        w[K->Funde.n] = 0; fj_s(o, "wahl", w);
        {   /* NEU 1.1 (Browser als Abbild): was gerade gesperrt ist, ändert sich mit der Auswahl (z. B. die Kachel, die mit der Spieldatei geht) */
            char *gs = a_hole(fa, (size_t)K->Funde.n + 1); cJSON *gg = cJSON_AddObjectToObject(o, "sperr_g");
            for (int i = 0; i < K->Funde.n; i++) {
                const char *gr = NULL; bool x = ablauf_eintrag_gesperrt(&A, K->Funde.e[i], &gr); gs[i] = x ? '1' : '0';
                if (x && gr && gr[0]) { char nr[16]; snprintf(nr, sizeof nr, "%d", i); fj_s(gg, nr, gr); }
            }
            gs[K->Funde.n] = 0; fj_s(o, "sperr", gs);
        }
        cJSON *br = cJSON_AddArrayToObject(o, "bereiche");
        long long summe = 0; bool alle_da = true, gekappt = false;
        for (int ki = 0; ki < KAT_ANZ; ki++) {
            int k = ALLE_KAT[ki], z = ablauf_bereich_zustand(&A, k);
            if (z == 2) { int m = 0, ww = 0; for (int j = 0; j < K->Funde.n; j++) { eintrag *f = K->Funde.e[j]; if (f->Kat == k && !f->Gesperrt) { m++; if (f->Wahl) ww++; } } if (ww < m) z = 1; }
            int n = 0; long long b = 0; bool da = true, gek = false;
            for (int j = 0; j < K->Funde.n; j++) { eintrag *f = K->Funde.e[j]; if (f->Kat != k) continue; n++; groesse *g = kern_eintrag_groesse_in(K, fa, f, true); if (!g) da = false; else { b += g->Bytes; if (g->Gekappt) gek = true; } }
            summe += b; if (!da) alle_da = false; if (gek) gekappt = true;
            cJSON *x = cJSON_CreateObject(); fj_n(x, "k", k); fj_n(x, "z", z); fj_n(x, "n", n); fj_s(x, "unter", bereich_unter(k, 0));
            fj_s(x, "g", !n ? "–" : (da || !zaehlen_laeuft()) ? groesse_von(fa, b, gek || !da) : T("zählt …", "counting …"));
            cJSON_AddItemToArray(br, x);
        }
        bool zl = zaehlen_laeuft();
        fj_s(o, "summe", VERB(fa, (!alle_da ? !zl : gekappt) ? T("mind. ", "min. ") : "", kern_groesse_text(fa, summe)));
        if (!alle_da && zl) fj_s(o, "zaehlt", a_fmt(fa, T("Größen werden gezählt (%d von %d) …", "Counting sizes (%d of %d) …"), A.hg_n, A.hg_gesamt));
        if (A.hintergrund && A.hg_gesamt > 0 && A.hg_n < A.hg_gesamt) { fj_n(o, "hg_n", A.hg_n); fj_n(o, "hg_g", A.hg_gesamt);   /* NEU 1.3: TV-App ("· Größen werden gezählt") */
            fj_s(o, "hgt", a_fmt(fa, T(" · Größen werden gezählt (%d von %d)", " · counting sizes (%d of %d)"), A.hg_n, A.hg_gesamt)); }   /* NEU 2.0: Browser, Kopfzeile der Übersicht wie schirm_kacheln */
        /* Auswahl-Leiste wie am Fernseher */
        int gw = 0; long long gb = 0; bool galle = true, ggek = false, rot = false, jbw = false;
        for (int i = 0; i < K->Funde.n; i++) {
            eintrag *f = K->Funde.e[i]; if (!f->Wahl) continue;
            gw++; if (kern_ampel(f) == AMPEL_ROT) rot = true; if (f->Jailbreak) jbw = true;
            groesse *g = kern_eintrag_groesse_in(K, fa, f, true); if (!g) galle = false; else { gb += g->Bytes; if (g->Gekappt) ggek = true; }
        }
        cJSON *l = cJSON_AddObjectToObject(o, "leiste");
        fj_n(l, "n", gw);
        fj_s(l, "kurz", gw == 0 ? T("Nichts ausgewählt", "Nothing selected") : VERB(fa, a_fmt(fa, T("%d ausgewählt", "%d selected"), gw), galle ? VERB(fa, " · ", groesse_von(fa, gb, ggek)) : ""));   /* 1.8: derselbe Text wie am Fernseher (es/pt/fr: Mehrzahl) */   /* NEU 1.1: Pille oben (Entwurf Browser) */
        fj_s(l, "t1", gw == 0 ? T("Nichts ausgewählt.", "Nothing selected.") : VERB(fa, T("Ausgewählt: ", "Selected: "), a_fmt(fa, "%d", gw), EINTRAEGE(gw), galle ? VERB(fa, " · ", groesse_von(fa, gb, ggek)) : ""));
        const char *eg = kern_endgueltig_satz(K, fa), *t2 = NULL, *c2 = "d";
        if (rot && eg[0]) { t2 = VERB(fa, T("Achtung: ", "Caution: "), eg); c2 = "r"; }
        else if (rot) { t2 = jbw ? T("Achtung: Jailbreak-Einstieg gewählt – dein Jailbreak startet danach nicht mehr so wie bisher.", "Caution: jailbreak entry selected – your jailbreak will no longer start the way it did.")
                                 : T("Achtung: Rot markierte Einträge sind danach endgültig weg.", "Caution: entries marked red are gone for good afterwards."); c2 = "r"; }
        else { const char *sh = kern_selbstschutz_hinweis(K, false); t2 = sh[0] ? sh : T("Gelöscht wird erst nach dem Bestätigen.", "Nothing is deleted before you confirm."); }
        bool auswahl = gw > 0, komplett = K->Funde.n > 0;
#ifdef NUR_LESEN
        auswahl = komplett = false;
#else
        if (testmodus) { auswahl = komplett = false; t2 = testmodus_hinweis(); c2 = "y"; }
#endif
        fj_s(l, "t2", t2); fj_s(l, "c2", c2); fj_b(l, "auswahl", auswahl); fj_b(l, "komplett", komplett);
        if (fd_info_i >= 0 && fd_info_fg == such_nr && fd_info_i < K->Funde.n) fd_info(o, K->Funde.e[fd_info_i]);
    }
    if (G.beschaeftigt && G.art == D_KEINER) {   /* "Nachschauen läuft" bzw. "Löschen läuft" */
        cJSON *x = cJSON_AddObjectToObject(o, "arbeit");
        pthread_mutex_lock(&G.m); char st[1024]; snprintf(st, sizeof st, "%s", G.stand); double p = G.prozent; bool unb = G.unbestimmt; pthread_mutex_unlock(&G.m);
        bool suchen = auftrag_jetzt == AUF_SUCHEN || nach_loeschen, ab = K->abbruch;
        fj_b(x, "suchen", suchen); fj_n(x, "seit", arbeit_seit ? (double)((SDL_GetTicks() - arbeit_seit) / 1000) : 0);
        fj_n(x, "prozent", (unb || (!loeschseite && !st[0])) ? -1 : p); fj_b(x, "abbrechbar", A.abbrechbar && !ab);
        fj_s(x, "abbr_t", si_abbr_oder(T("Abbrechen (es wird nichts gelöscht)", "Cancel (nothing is deleted)")));   /* NEU 1.9 (UI 19.12.) */
        if (loeschseite) {
            lz_nachfuehren();
            int nr = lf_jetzt.nr, n = lf_jetzt.n; bool sim = K->simulation, durch = n > 0 && nr >= n && !A.anhaltbar;
            fj_s(x, "titel", sim ? T("Simulation läuft …", "Simulation running …") : durch ? T("Fast fertig …", "Almost done …") : T("Wird gelöscht …", "Deleting …"));
            fj_n(x, "nr", nr); fj_n(x, "n", n);
            { const char *sw = sim ? NULL : sony_warte_text(); if (sw) fj_s(x, "warte", sw); }   /* NEU 1.4 */
            if (n > 0) { fj_s(x, "frei_l", sim ? T("Würde freigeräumt", "Would be freed") : T("Bisher freigeräumt", "Freed so far")); fj_s(x, "frei", groesse_von(fa, lf_jetzt.frei, lf_jetzt.gesamt < 0 && lf_jetzt.frei > 0));
                       if (lf_jetzt.gesamt > 0) { fj_s(x, "frei_g", groesse_von(fa, lf_jetzt.gesamt, false)); fj_n(x, "frei_p", (double)lf_jetzt.frei / (double)lf_jetzt.gesamt); } }   /* NEU 2.0 (Effekt 3) */
            cJSON *zl = cJSON_AddArrayToObject(x, "zeilen");
            for (int i = 0; i < lz_n; i++) {
                cJSON *z = cJSON_CreateObject(); fj_s(z, "n", lz[i].name); if (lz[i].teil[0]) fj_s(z, "t", lz[i].teil); fj_n(z, "z", lz[i].zustand); if (lz[i].hat_b) fj_s(z, "g", groesse_von(fa, lz[i].b, false));
                const char *bid = bild_kennung(lz[i].f); if (bid && strlen(bid) < 16) fj_s(z, "i", bid);
                if (lz[i].f) fj_n(z, "k", lz[i].f->Kat);   /* 1.0.9 (09.11.2026): Symbol des Bereichs, wenn kein Bild da ist - wie am Fernseher */
                fj_b(z, "h", lz[i].haupt && lz[i].f);   /* NEU 1.1: Hauptteil mit Bild */
                if (lz_sek(i) >= 0) fj_n(z, "s", lz_sek(i)); if (lz[i].d > 0) fj_n(z, "d", lz[i].d);   /* NEU 1.6: Laufzeit, Dateien */
                cJSON_AddItemToArray(zl, z);
            }
            int rest = n - nr; fj_n(x, "rest", rest < 0 ? 0 : rest);
            fj_b(x, "anhaltbar", A.loescht && A.anhaltbar && !anhalten_gewuenscht); fj_b(x, "haelt_an", anhalten_gewuenscht && A.anhaltbar);
            const char *wo = protokoll_wo();
            fj_s(x, "unten", sim ? T("Simulation: Es wird nichts gelöscht.", "Simulation: nothing is deleted.")
                               : VERB(fa, T("Bitte die Konsole nicht ausschalten.", "Please do not turn off the console."), wo[0] ? VERB(fa, T(" Das Protokoll wird ", " The log is being written "), wo, T(" mitgeschrieben.", ".")) : ""));
        } else {
            fj_s(x, "titel", ab ? T("Wird abgebrochen …", "Cancelling …") : nach_loeschen ? T("Schaue nach, was übrig ist …", "Checking what is left …") : suchen ? T("Schaue nach …", "Scanning …")
                         : txt_beginnt(st, T("Zähle", "Only counting")) ? T("Zähle die Größe …", "Counting the size …") : si_arbeit_titel(arbeit_si()) ? si_arbeit_titel(arbeit_si()) : T("Einen Moment …", "One moment …"));
            fj_s(x, "stand", st[0] ? st : T("Wird vorbereitet …", "Preparing …"));
            fj_s(x, "unten", nach_loeschen ? T("Das Löschen ist fertig – jetzt wird nur noch nachgeschaut.", "Deleting is done – now it only checks what is left.") : suchen ? T("Nur lesen – es wird nichts verändert.", "Read only – nothing is changed.") : si_unten_oder(T("Es wird noch nichts gelöscht – vorher kommt immer die Abschlussfrage.", "Nothing is deleted yet – the final question always comes first.")));
        }
    }
    if (G.art != D_KEINER) {   /* eine Frage: Bestätigen, LÖSCHEN eintippen, Frage, Fehler oder Fertig */
        cJSON *x = cJSON_AddObjectToObject(o, "frage");
        fj_b(x, "deinst", auftrag_jetzt == AUF_DEINST);   /* NEU 1.4: die TV-App zeigt die Frage ohne Schritte */
        pthread_mutex_lock(&G.m);
        dialogart art = G.art;
        const char *titel = a_kopie(fa, G.titel ? G.titel : ""), *txt = a_kopie(fa, G.text ? G.text : ""), *si = a_kopie(fa, G.sicher ? G.sicher : ""), *ge = a_kopie(fa, G.gef ? G.gef : "");
        const char *fk = a_kopie(fa, G.f_kopf ? G.f_kopf : ""), *ff = a_kopie(fa, G.f_frei ? G.f_frei : ""), *fs = a_kopie(fa, G.f_sm ? G.f_sm : ""); bool fok = G.f_ok;
        int dnr = G.dlg_nr;   /* Codex-Prüfung 140: Nummer und Art aus demselben Augenblick */
        bool inf = G.info, inf_ok = G.info_ok;   /* NEU 1.9: Meldung (Sichern & Wiederherstellen) */
        pthread_mutex_unlock(&G.m);
        fj_n(x, "nr", dnr);
        fj_s(x, "art", art == D_WAHL ? "wahl" : art == D_TEXT ? "text" : art == D_FEHLER ? "fehler" : "fertig");
        fj_b(x, "info", art == D_FEHLER && inf); fj_b(x, "info_ok", inf_ok); fj_b(x, "si_auf", auftrag_jetzt == AUF_SICHERN || auftrag_jetzt == AUF_ZURUECK || auftrag_jetzt == AUF_SI_WEG);   /* NEU 1.9 */
        fj_b(x, "bestaetigen", bestaetigen_aktiv()); fj_b(x, "tippen", tippen_aktiv());
        if (art == D_FEHLER && !strcmp(titel, "PS5 Cleanup")) { const char *v = T("Es ist ein Fehler aufgetreten:\n", "An error occurred:\n"); titel = T("Es ist ein Fehler aufgetreten", "An error occurred"); if (txt_beginnt(txt, v)) txt += strlen(v); }
        fj_s(x, "titel", titel); fj_s(x, "text", txt); fj_s(x, "sicher", si); fj_s(x, "gef", ge); fj_s(x, "wort", T("LÖSCHEN", "DELETE"));
        fj_b(x, "neutral", art == D_WAHL && A.wahl_neutral);   /* NEU 1.9: kein roter Knopf */
        if (bestaetigen_aktiv()) {   /* wie schirm_bestaetigen: Gruppen rot/gelb/grün, größte zuerst */
            int nges = 0; long long gbs[3] = { 0, 0, 0 }; int gn[3] = { 0, 0, 0 }; bool galle[3] = { true, true, true }, ggek[3] = { false, false, false }, jb_gew = false, jb_da = false;
            cJSON *gr = cJSON_AddArrayToObject(x, "gruppen"), *ga[3];
            for (int g = 0; g < 3; g++) ga[g] = cJSON_CreateArray();
            int nmax = 0; for (int i = 0; i < K->Funde.n; i++) if (((eintrag *)K->Funde.e[i])->Wahl) nmax++;
            b_zeile *gz[3]; for (int g = 0; g < 3; g++) gz[g] = a_hole(fa, sizeof(b_zeile) * (size_t)(nmax + 1));
            for (int i = 0; i < K->Funde.n; i++) {
                eintrag *f = K->Funde.e[i]; if (f->Jailbreak) jb_da = true;
                if (!f->Wahl || f->Gesperrt) continue;
                if (f->Jailbreak) jb_gew = true;
                int a = kern_ampel(f), g = a == AMPEL_ROT ? 0 : a == AMPEL_GELB ? 1 : 2;
                groesse *gg = kern_eintrag_groesse_in(K, fa, f, true);
                gz[g][gn[g]++] = (b_zeile){ f, gg ? gg->Bytes : -1, gg != NULL, gg ? gg->Gekappt : false };
                if (gg) { gbs[g] += gg->Bytes; if (gg->Gekappt) ggek[g] = true; } else galle[g] = false;
            }
            for (int g = 0; g < 3; g++) {
                if (!gn[g]) { cJSON_Delete(ga[g]); continue; }
                qsort(gz[g], (size_t)gn[g], sizeof(b_zeile), b_vergleich); nges += gn[g];
                cJSON *y = cJSON_CreateObject(); fj_s(y, "a", g == 0 ? "r" : g == 1 ? "y" : "g");
                fj_s(y, "titel", g == 0 ? T("Endgültig weg", "Gone for good") : g == 1 ? T("Neu laden oder einrichten", "Download or set up again") : T("Es geht nichts verloren", "Nothing is lost"));
                fj_s(y, "unter", VERB(fa, a_fmt(fa, "%d", gn[g]), EINTRAEGE(gn[g]), galle[g] ? VERB(fa, " · ", groesse_von(fa, gbs[g], ggek[g])) : ""));
                for (int i = 0; i < gn[g] && i < 200; i++) {
                    cJSON *z = cJSON_CreateObject(); fj_s(z, "n", ohne_ort_vorne(kern_zeile_anzeige(fa, gz[g][i].f))); fj_n(z, "k", gz[g][i].f->Kat);   /* 1.0.9: Symbol des Bereichs */
                    if (gz[g][i].da) fj_s(z, "g", groesse_von(fa, gz[g][i].b, gz[g][i].gek));
                    const char *ok = ort_kurz(anzeige_ort(gz[g][i].f)); if (ok[0]) fj_s(z, "o", ok);
                    const char *bid = bild_kennung(gz[g][i].f); if (bid && strlen(bid) < 16) fj_s(z, "i", bid);
                    cJSON_AddItemToArray(ga[g], z);
                }
                if (gn[g] > 200) fj_n(y, "mehr", gn[g] - 200);
                cJSON_AddItemToObject(y, "e", ga[g]); cJSON_AddItemToArray(gr, y);
            }
            const char *sub = VERB(fa, a_fmt(fa, "%d", nges), EINTRAEGE(nges));
            if (A.GROSS.Bytes > 0) sub = VERB(fa, sub, " · ", groesse_von(fa, A.GROSS.Bytes, A.GROSS.Gekappt), T(" werden frei", " will be freed"));
            if (tippen_aktiv()) sub = VERB(fa, T("Vollständige Bereinigung · ", "Full cleanup · "), sub);
            fj_s(x, "sub", sub); if (A.GROSS.Bytes > 0) fj_s(x, "gross_t", groesse_von(fa, A.GROSS.Bytes, A.GROSS.Gekappt));
            b_hinweis hw[16]; int nh = bestaetigen_hinweise(hw, 16);
            cJSON *h = cJSON_AddArrayToObject(x, "hinweise");
            for (int i = 0; i < nh; i++) { cJSON *z = cJSON_CreateObject(); fj_s(z, "t", hw[i].t); fj_s(z, "c", hw[i].f == N_ROT ? "r" : hw[i].f == N_GELB ? "y" : "d"); cJSON_AddItemToArray(h, z); }
            if (jb_gew) fj_s(x, "jb", T("Jailbreak-Einstieg ausgewählt", "Jailbreak entry selected")); else if (jb_da) fj_s(x, "jb_bleibt", T("Jailbreak bleibt (nicht ausgewählt)", "Jailbreak stays (not selected)"));
            {   /* NEU 1.1 (Entwurf BrowserBestaetigen): "Bleibt unangetastet" und "Speicher danach" wie am Fernseher */
                const char *bl = VERB(fa, T("Laufwerks-Kopplung, Lizenzen und Konten, Systemsoftware", "Disc drive pairing, licenses and accounts, system software"));
                if (jb_da && !jb_gew) { const char *jn = kopf_jb_name(); bl = VERB(fa, bl, ", ", jn && jn[0] ? VERB(fa, T("Jailbreak", "Jailbreak"), " ", jn) : T("Jailbreak", "Jailbreak")); }
                fj_s(x, "bleibt", VERB(fa, bl, T(" und alles nicht Angehakte.", " and everything not ticked.")));
                long long weg[4] = { 0, 0, 0, 0 };
                for (int i = 0; i < K->Funde.n; i++) {
                    eintrag *f = K->Funde.e[i]; if (!f->Wahl || f->Gesperrt) continue;
                    groesse *gg = kern_eintrag_groesse_in(K, fa, f, true);
                    if (gg) weg_zurechnen(weg, f, gg->Bytes);   /* 1.8: App-Datenspeicher intern (Prüfung 665) */
                }
                speicher11 sp = speicher11_holen();
                cJSON *dn = cJSON_AddArrayToObject(x, "danach");
                for (int o = 0; o < 4; o++) if (sp.da[o] && (o == 0 || weg[o] > 0)) {
                    long long fr = sp.frei[o] + weg[o]; if (fr > sp.ges[o]) fr = sp.ges[o];
                    cJSON *z = cJSON_CreateObject(); fj_s(z, "name", ort_name11(o, sp.usb_n)); fj_s(z, "frei", VERB(fa, kern_groesse_text(fa, fr), T(" frei", " free")));
                    if (weg[o] > 0) fj_s(z, "plus", VERB(fa, "+", kern_groesse_text(fa, weg[o])));
                    cJSON_AddItemToArray(dn, z);
                }
            }
            if (tippen_aktiv()) { pthread_mutex_lock(&G.m); fj_roh(x, "eingabe", G.eingabe); pthread_mutex_unlock(&G.m); }
        }
        if (art == D_FERTIG) {
            bool sim = K->simulation; const char *gt = groesse_von(fa, A.rm_frei.Bytes, A.rm_frei.Gekappt);
            fj_s(x, "gross", sim ? VERB(fa, gt, T(" würden frei", " would be freed")) : VERB(fa, gt, T(" freigeräumt", " freed")));
            fj_b(x, "ok", fok); fj_s(x, "kopf", fk); fj_s(x, "frei", ff); fj_s(x, "sm", fs);
            const char *rt = kern_rest_text(K, fa); fj_s(x, "rest", (fok && !rt[0]) ? "" : rt[0] ? rt : T("Nicht alles – was übrig ist, steht im Protokoll.", "Not everything – the log shows what is left."));
            const char *wo = protokoll_wo(), *pd = A.protokoll_datei ? A.protokoll_datei : "", *dp = strchr(pd, ':');
            fj_s(x, "prot", wo[0] ? VERB(fa, T("Gespeichert ", "Saved "), wo) : T("Nur in der Protokoll-Ansicht", "Only in the log view")); if (wo[0] && dp) fj_s(x, "prot_wo", dp + 2);
            rueckmeldung r = rueckmeldung_daten(); fj_s(x, "rueckmeldung", rueckmeldung_link(fa, &r));
            fj_b(x, "sim", sim);
            {   /* NEU 1.1 (Entwurf BrowserFertig): dieselbe Ergebnisliste und Überschrift wie am Fernseher (schirm_fertig) */
                bool fe = fertig_fehler(); int nf = 0;
                cJSON *el = cJSON_AddArrayToObject(x, "erg");
                pthread_mutex_lock(&erg_m);
                int *ix = erg_folge(fa);   /* NEU 1.4: nicht Erledigte zuerst, dann die größten */
                for (int q = 0; q < erg_n; q++) {
                    int i = ix[q];
                    if (erg[i].zustand >= 2) nf++;
                    if (cJSON_GetArraySize(el) >= 300) continue;
                    cJSON *z = cJSON_CreateObject(); const char *wt = erg[i].teil[0] ? erg[i].teil : NULL;
                    fj_s(z, "n", erg[i].name);
                    if (erg[i].zustand >= 2 && erg[i].grund[0]) { fj_s(z, "w", erg[i].grund); if (wt) fj_s(z, "t", wt); }   /* NEU 1.1: Grund wie am Fernseher; 1.8: "t" = der Teil */
                    else if (wt) fj_s(z, "w", wt);
                    if (erg[i].hat_b) fj_s(z, "g", groesse_von(fa, erg[i].b, false));
                    fj_n(z, "z", erg[i].zustand); fj_n(z, "k", erg[i].kat); if (erg[i].bild[0]) fj_s(z, "i", erg[i].bild);   /* NEU 1.3: Bild */
                    if (erg[i].video) fj_b(z, "v", true);   /* NEU 2.0: Video-Symbol statt "AV" */
                    cJSON_AddItemToArray(el, z);
                }
                pthread_mutex_unlock(&erg_m);
                fj_b(x, "fehler", fe); fj_b(x, "komplett", K->KOMPLETT_LAUF);
                if (auftrag_jetzt == AUF_DEINST) {   /* NEU 1.4 */
                    fj_s(x, "titel2", deinst_titel(fe, K->simulation)); fj_s(x, "s1", ""); fj_s(x, "gt", ""); fj_s(x, "s3", deinst_satz(fe, K->simulation)); fj_s(x, "leer", deinst_leer());
                } else {
                fj_s(x, "titel2", fe ? (nf == 1 ? T("Eins ist noch nicht weg.", "One thing is not gone yet.") : nf > 1 ? a_fmt(fa, T("%d sind noch nicht weg.", "%d are not gone yet."), nf) : T("Nicht alles hat geklappt.", "Not everything worked."))
                                     : sim ? T("Simulation fertig.", "Simulation done.") : T("Alles gelöscht.", "All deleted."));
                bool nichts = fe && nf > 0 && nf >= erg_n;   /* NEU 1.4: angehalten, bevor etwas gelöscht war */
                fj_s(x, "s1", nichts ? T("Es wurde nichts gelöscht.", "Nothing was deleted.") : fe ? T("Alles andere ist gelöscht · ", "Everything else is deleted · ") : "");
                fj_s(x, "gt", nichts ? "" : gt);
                fj_s(x, "s3", nichts ? "" : fe ? T(" freigeräumt", " freed") : sim ? T(" würden frei · es wurde nichts gelöscht", " would be freed · nothing was deleted") : T(" freigeräumt · nichts ist übrig geblieben", " freed · nothing is left over"));
                }
            }
        }
    }
    fd_tv(o);
    char *s = cJSON_PrintUnformatted(o); cJSON_Delete(o);
    return s;
}
/* ---- Befehle aus dem Browser */
static int tasten_name(const char *s);
/* NEU 1.1: Text aus dem Browser übernehmen - nur ganze UTF-8-Zeichen, keine Steuerzeichen, höchstens max Zeichen */
static void fd_text_kopie(char *d, size_t n, const char *q, int max)
{
    size_t j = 0; int z = 0;
    for (const unsigned char *p = (const unsigned char *)q; *p && z < max; ) {
        int l = *p >= 0xF0 ? 4 : *p >= 0xE0 ? 3 : *p >= 0xC0 ? 2 : 1, ok = 1;
        for (int i = 1; i < l && ok; i++) if ((p[i] & 0xC0) != 0x80) ok = 0;   /* bricht am Ende (0) ab */
        if (!ok || *p < 0x20 || (*p >= 0x80 && *p < 0xC0)) { p++; continue; }
        if (j + (size_t)l + 1 > n) break;
        memcpy(d + j, p, (size_t)l); j += (size_t)l; p += l; z++;
    }
    d[j] = 0;
}
static void fd_block_setzen(int k, int kopf)
{
    kblock *x = NULL; int nb = bloecke_holen(fa, k, sortierung, &x);   /* NEU 1.1: dieselbe Reihenfolge wie am Fernseher */
    for (int b = 0; b < nb; b++) {
        bool reste = x[b].kopf == &RESTE_ZEILE;
        if (kopf < 0 ? reste : (!reste && kopf < K->Funde.n && x[b].kopf == K->Funde.e[kopf])) { block_setzen_p(&x[b].teile, reste, true); return; }
    }
    kurz(T("Die Liste hat sich geändert – bitte noch einmal.", "The list has changed – please try again."));
}
static int jzahl(const cJSON *j, const char *k, int nein) { const cJSON *v = cJSON_GetObjectItemCaseSensitive(j, k); return cJSON_IsNumber(v) ? (int)v->valuedouble : nein; }
static bool jja(const cJSON *j, const char *k) { return cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(j, k)); }
static const char *jtext(const cJSON *j, const char *k) { const cJSON *v = cJSON_GetObjectItemCaseSensitive(j, k); return cJSON_IsString(v) && v->valuestring ? v->valuestring : NULL; }
/* Codex-Prüfung 140 (P1): Antwort nur, wenn sie zur gerade gestellten Frage gehört - Prüfen und Annehmen zusammen unter G.m, jede Frage
 * nur einmal (der Arbeitsfaden kann zwischen zwei Befehlen schon die nächste Frage stellen). eingabe: Text der Eingabe (oder NULL). */
static bool fd_antworten(int nr, dialogart art, bool wahl, bool eingabe_ok, const char *eingabe)
{
    pthread_mutex_lock(&G.m);
    bool ok = G.art == art && G.dlg_nr == nr && !G.beantwortet;
    if (ok && eingabe) snprintf(G.eingabe, sizeof G.eingabe, "%s", eingabe);
    if (ok && eingabe_ok && tippen_aktiv() && !eingabe_passt()) ok = false;
    if (ok) { G.wahl = wahl; G.eingabe_ok = eingabe_ok; G.beantwortet = true; pthread_cond_broadcast(&G.c); }
    pthread_mutex_unlock(&G.m);
    if (ok) { dlg_fokus = 0; dlg_scroll = 0; x_seit = 0; }
    return ok;
}
/* NEU 1.3: gedrückt/losgelassen - vom Controller (fern = false) und von der TV-App (fern = true, Befehl "pad") gleich behandelt */
static void pad_ereignis(int t, bool ab, bool fern)
{
    if (ab) {
        /* 1.4 (da_Chris86 25.11.2026: "wieso kommt dann unten links der Ladebalken? Wieso dauert es, bis das Optionsmenü geschlossen ist?"):
         * in den Optionen und im Protokoll schließt ○ sofort beim Drücken - dort beendet Halten nichts, also kein Warten aufs Loslassen und kein Balken */
        if (t == T_KREIS && (optionen_offen || protokoll_offen)) { taste(T_KREIS); return; }
        if (t == T_KREIS) { kreis_seit = SDL_GetTicks(); if (!kreis_seit) kreis_seit = 1; kreis_vom_fern = fern; kreis_fern_puls = kreis_seit; neu_zeichnen(); return; }   /* erst beim Loslassen (kurz) */
        if (t == T_X && halten_start()) { x_vom_pad = !fern; x_vom_fern = fern; x_fern_puls = SDL_GetTicks(); if (!fern) SDL_ClearError(); return; }   /* ✕ auf "Löschen" wird gehalten */
        taste(t); return;
    }
    if (t == T_KREIS && kreis_seit) { kreis_seit = 0; kreis_vom_fern = false; taste(T_KREIS); }
    if (t == T_X) { halten_ende(); x_vom_fern = false; }
}
static void fd_befehl(const cJSON *j)
{
    const char *b = jtext(j, "b"); if (!b) return;
    int fg = jzahl(j, "fg", -1), i = jzahl(j, "i", -1), k = jzahl(j, "k", -1), nr = jzahl(j, "nr", -1);
    bool frei = !G.beschaeftigt && G.art == D_KEINER, liste = fd_liste_ok() && G.art == D_KEINER && fg == such_nr;
    bool frage = G.art != D_KEINER && nr == G.dlg_nr && G.dlg_nr == dlg_gesehen;
    if (!strcmp(b, "info")) { if (fg == such_nr && i >= 0 && i < K->Funde.n) { fd_info_i = i; fd_info_fg = fg; } else fd_info_i = -1; return; }
    if (!strcmp(b, "protokoll_stick")) { protokoll_auf_stick(prot_meldung, sizeof prot_meldung); kurz(prot_meldung); return; }
    if (!strcmp(b, "sp")) {   /* 1.9 (Umbau 19.12.): Seite "Sichern & Wiederherstellen" - Zeile anklicken (Fokus + Haken), Bereich, Reiter */
        const char *aa = jtext(j, "a"); if (!sp_ueber() || !aa) return;
        if (!strcmp(aa, "tab")) { sp_tab_setzen(k == 1 ? 1 : 0); return; }
        int lp = 0; if (sp_lade_text(&lp) || (sp_tab == 1 && !RW.offen)) return;
        if ((sp_tab == 0 && (sw_fuer != such_nr || sw_vs != vs_nr)) || (sp_tab == 1 && rwg_fuer != RW.nr)) return;
        sp_neu();
        if (!strcmp(aa, "klick") && i >= 0 && i < RWZn) {   /* 20.12.2026: Markierung wie am Controller (Block bzw. Teil), dann ✕ */
            gz_ansicht *v = sp_v();
            if (RWZ[i].teil) v->ft = RWZ[i].i; else { v->fb = RWZ[i].i; v->ft = -1; }
            v->f = i; sp_umschalten(i);
        }
        else if (!strcmp(aa, "rollen") && jzahl(j, "d", 0) != 0 && RWZn > 0) {   /* Prüfung 723 (P3): Mausrad relativ zur echten Markierung */
            gz_ansicht *v = sp_v(); int z = v->f + jzahl(j, "d", 0); if (z < 0) z = 0; if (z >= RWZn) z = RWZn - 1;
            if (RWZ[z].teil) v->ft = RWZ[z].i; else { v->fb = RWZ[z].i; v->ft = -1; }
            v->f = z;
        }
        else if (!strcmp(aa, "rollen") && i >= 0 && i < RWZn) {   /* 1.9 (da_Chris86 22.12.2026 17:58): Mausrad bzw. Leiste im Browser - nur Markierung, kein Haken */
            gz_ansicht *v = sp_v();
            if (RWZ[i].teil) v->ft = RWZ[i].i; else { v->fb = RWZ[i].i; v->ft = -1; }
            v->f = i;
        }
        else if (!strcmp(aa, "ber")) sp_bereich(k);
        /* NEU 2.0 (N6, Kachel-Aufbau der Seite - sk_* in sicherung_seite.c): "kk" Klick auf Kachel i (absolut) = markieren und ✕, "kf" Markierung
         * um d verschieben (Mausrad), "kq" □ (ganze Kachel bzw. alle an/aus), "kv" → (Stand davor/neuester), "kr" Reiter r (0 Spiele, 1 Medien,
         * 2 Weiteres). "e" = Ebene, die der Browser zeigt (0 Titel, 1 Teile, 2 Einträge), "t" = Name der Kachel - passt beides nicht mehr, gilt der
         * Klick nicht. Gewählt wird nur über sk_taste - dieselben Tasten wie am Fernseher. */
        else if (sk_an && (!strcmp(aa, "kk") || !strcmp(aa, "kf") || !strcmp(aa, "kq") || !strcmp(aa, "kv") || !strcmp(aa, "kr"))) {
            sk_sicht();
            if (!strcmp(aa, "kr")) {
                int r = jzahl(j, "r", -1);
                for (int q = 0; q < 3 && r >= 0 && r <= 2 && sk_reiter[sp_tab] != r; q++) { int vor = sk_reiter[sp_tab]; sk_taste(r > vor ? T_R1 : T_L1); if (sk_reiter[sp_tab] == vor) break; }
            }
            else if (!strcmp(aa, "kf")) { int d = jzahl(j, "d", 0), za = jzahl(j, "z", -1), *f = sk_fok_p();   /* NEU 2.0 (h2): "z" = Stelle (Bildlaufleiste), sonst Schritte d (Mausrad) */
                if (za >= 0 && SKVn > 0) *f = za > SKVn - 1 ? SKVn - 1 : za;
                else if (d && SKVn > 0) { int z = *f + d; if (z < 0) z = 0; if (z > SKVn - 1) z = SKVn - 1; *f = z; } }
            /* Prüfung 750 P3-7: kk/kq/kv gelten nur für die Liste, die der Browser zeigte - Sichern/Zurückholen "tb" und Reiter "r" (fehlt beides:
             * alter Aufrufer, dann zählen wie bisher Ebene und Kennung) */
            else if (jzahl(j, "e", -1) != sk_ebene() || (jzahl(j, "tb", -1) >= 0 && jzahl(j, "tb", -1) != sp_tab)
                     || (jzahl(j, "r", -1) >= 0 && jzahl(j, "r", -1) != sk_reiter[sp_tab])) kurz(T("Die Liste hat sich geändert – bitte noch einmal.", "The list has changed – please try again."));
            else if (!strcmp(aa, "kk")) {
                /* Prüfung 748 P3-6: die Kachel zählt nach ihrer Kennung "x" (fern_tv.h kac.z[].x), nicht nur nach Stelle und Name - gleich heißende
                 * Kacheln und Umsortieren treffen so nie die falsche; ist sie nur verrutscht, gilt der Klick an ihrer neuen Stelle */
                const char *tn = jtext(j, "t"); rw_kachel q; int xk = jzahl(j, "x", -1), pos = -1;
                if (xk >= 0) { if (i >= 0 && i < SKVn && sk_kennung_v(i) == xk) pos = i; else for (int q2 = 0; q2 < SKVn && pos < 0; q2++) if (sk_kennung_v(q2) == xk) pos = q2; }
                if (pos >= 0) sk_kachel_daten(SKV[pos], &q);
                if (pos < 0 || !fj_gleich(tn, q.t ? q.t : "")) kurz(T("Die Liste hat sich geändert – bitte noch einmal.", "The list has changed – please try again."));   /* Prüfung 748 P3-7: Name wie fj_s */
                else { *sk_fok_p() = pos; sk_taste(T_X); }
            }
            /* Prüfung 748 P3-6: □ und → wirken auf die markierte Kachel - sie muss noch dieselbe sein wie im Browser ("x" = kac.fx) */
            else if (SKVn <= 0 || jzahl(j, "x", -1) < 0 || sk_kennung_v(*sk_fok_p()) != jzahl(j, "x", -1)) kurz(T("Die Liste hat sich geändert – bitte noch einmal.", "The list has changed – please try again."));
            else sk_taste(!strcmp(aa, "kq") ? T_QUADRAT : T_RECHTS);
        }
        sp_neu(); neu_zeichnen(); return;
    }
    /* NEU 1.1 (da_Chris86 15.11.2026 20:17: "genauso funktioniert und genauso ausschaut wie auf der App"): die Browserseite ist ein Abbild
     * der App - Tasten wie am Controller, Klicks = Fokus auf diesen Knopf und ✕. Dieselben Prüfungen wie am Fernseher (taste_*). */
    if (!strcmp(b, "zeit")) {   /* NEU 1.4: Zeitmessung der TV-App (Bildzeiten) ins Protokoll - nur Ziffern, Buchstaben und einfache Zeichen */
        const char *tx = jtext(j, "t"); if (!tx) return;
        char z[320]; size_t n = 0;
        for (const char *q = tx; *q && n + 1 < sizeof z; q++) { unsigned char c = (unsigned char)*q; z[n++] = (c >= 32 && c < 127) ? (char)c : '?'; }
        z[n] = 0;
        /* NEU 1.4 (da_Chris86 25.11.2026: Messwerte schimmerten auf der Seite "Einen Moment" durch): nur ins Kernel-Protokoll, nicht in das
         * Protokoll, das der Nutzer sieht */
        plattform_protokoll_zeile(VERB(fa, "Zeit TV-App: ", z));
        return;
    }
    if (!strcmp(b, "tv")) {
#ifdef HINTERGRUND
        if (jja(j, "weg") && tv_stand == 1) { tv_stand = 2; ui_log(NULL, TP("App-Anzeige geschlossen (ordentlich abgemeldet).", "App display closed (signed off properly).")); }
#endif
        if (!jja(j, "weg")) tv_elf = jja(j, "elf");   /* NEU 1.8 */
        __atomic_store_n(&tv_zuletzt, jja(j, "weg") ? 0 : (SDL_GetTicks() ? SDL_GetTicks() : 1), __ATOMIC_RELEASE); return; }
#ifdef HINTERGRUND
    if (!strcmp(b, "app_fehler")) {   /* NEU 1.6 (PS5-Test 06.12.2026: App-Absturz ohne Protokoll): die App meldet vor dem Abbruch, was fehlte */
        const char *tx = jtext(j, "t"); if (!tx) return;
        char z[400]; size_t n = 0;
        for (const char *q = tx; *q && n + 1 < sizeof z; q++) { unsigned char c = (unsigned char)*q; z[n++] = (c >= 32 && c != 127) ? (char)c : '?'; }
        z[n] = 0;
        ui_log(NULL, VERB(fa, TP("App-Anzeige meldet einen Fehler: ", "App display reports an error: "), z));
        char m[400]; protokoll_auf_stick(m, sizeof m);
        return;
    }
    if (!strcmp(b, "app_start")) {   /* NEU 2.0 (Arbeitsplan Punkt 9 a): woher die App ihre ELF genommen hat (/app0 oder ihr Ordner) - ins Protokoll */
        const char *tx = jtext(j, "t"); if (!tx) return;
        char z[480]; size_t n = 0;
        for (const char *q = tx; *q && n + 1 < sizeof z; q++) { unsigned char c = (unsigned char)*q; z[n++] = (c >= 32 && c < 127) ? (char)c : '?'; }
        z[n] = 0;
        ui_log(NULL, VERB(fa, TP("App-Anzeige hat PS5 Cleanup selbst gestartet: ", "App display started PS5 Cleanup itself: "), z));
        return;
    }
    if (!strcmp(b, "app_speicher")) {   /* NEU 1.6: Speicherstand der App-Anzeige (alle 30 s) - nur ins Kernel-Protokoll */
        const char *tx = jtext(j, "t"); if (!tx) return;
        char z[420]; size_t n = 0;   /* NEU 1.8: Platz für den Stand des Controllers */
        for (const char *q = tx; *q && n + 1 < sizeof z; q++) { unsigned char c = (unsigned char)*q; z[n++] = (c >= 32 && c < 127) ? (char)c : '?'; }
        z[n] = 0;
        plattform_protokoll_zeile(VERB(fa, "Speicher App-Anzeige: ", z));
        return;
    }
#endif   /* NEU 1.3: Lebenszeichen der TV-App */
    if (!strcmp(b, "md")) {   /* NEU 1.3 (Plan S5): die TV-App hat den Auftrag abgeholt ("an") bzw. Sonys Antwort ("fertig") */
        const char *st = jtext(j, "st"), *g = jtext(j, "g");
        pthread_mutex_lock(&md_m);
        if (st && nr == MD.nr) {
            const char *w = jtext(j, "wer");
            if (!strcmp(st, "an") && MD.zustand == 1 && w && w[0]) { snprintf(MD.wer, sizeof MD.wer, "%s", w); MD.zustand = 2; md_eilig = true; }
            else if (!strcmp(st, "fertig") && MD.zustand == 2 && w && !strcmp(w, MD.wer)) { MD.e = jzahl(j, "e", -1); snprintf(MD.grund, sizeof MD.grund, "%s", g ? g : ""); MD.zustand = 3; }
        }
        pthread_mutex_unlock(&md_m);
        return;
    }
    if (!strcmp(b, "pad")) {   /* NEU 1.3: Taste der TV-App gedrückt (ab), gehalten (halt) oder losgelassen */
        const char *tn = jtext(j, "t"); int t = tn ? tasten_name(tn) : T_ANDERE;
        if (t == T_ANDERE) return;
        if (jja(j, "halt")) {   /* Codex-Prüfung 372 (P1): der Puls gilt nur für die Frage, zu der gedrückt wurde */
            if (G.art != D_KEINER && nr != G.dlg_nr) return;
            if (t == T_X && x_vom_fern && x_seit) x_fern_puls = SDL_GetTicks(); if (t == T_KREIS && kreis_vom_fern && kreis_seit) kreis_fern_puls = SDL_GetTicks(); return; }
        static bool fern_geschluckt[T_ANDERE];   /* wie tv_geschluckt am Controller: die Info-Seite der Browser-Bedienung schließt zuerst */
        bool ab = jja(j, "ab");
        /* Codex-Prüfung 372 (P1): wie "taste" - ein Druck zu einer anderen (alten) Frage zählt nicht, auch nicht sein Halten. Loslassen gilt immer. */
        if (ab && G.art != D_KEINER && nr != G.dlg_nr) { fern_geschluckt[t] = true; return; }
        if (ab && tv_vorrang(t)) { fern_geschluckt[t] = true; return; }
        if (!ab && fern_geschluckt[t]) { fern_geschluckt[t] = false; return; }
        pad_ereignis(t, ab, true); neu_zeichnen(); return;
    }
    if (!strcmp(b, "taste")) {
        const char *tn = jtext(j, "t"); int t = tn ? tasten_name(tn) : T_ANDERE;
        if (t == T_ANDERE) return;
        if (G.art != D_KEINER && nr != G.dlg_nr) return;              /* zu einer anderen (alten) Frage */
        if (t == T_X && bestaetigen_aktiv() && G.art == D_WAHL) return; /* gelöscht wird im Browser nur mit dem Haken "geprüft" (antwort) */
        taste(t); neu_zeichnen(); return;
    }
    if (!strcmp(b, "klick")) {
        const char *wo = jtext(j, "wo"); if (!wo) return;
        if (!strcmp(wo, "opt")) {
            if (!optionen_offen || G.beschaeftigt || G.art != D_KEINER || UPD.offen) return;
            int ids[12], n = opt_ids11(ids); if (i < 0 || i >= n || ids[i] == OP_BROWSER) return;
            opt_fokus = i; taste_optionen11(T_X);
        }
        else if (!strcmp(wo, "upd")) { if (!UPD.offen || !optionen_offen) return; UPD.fokus = i == 1 ? 1 : 0; taste_upd11(T_X); }
        else if (!strcmp(wo, "si")) { if (!sp_ueber()) return; taste_sicherung11(i == 1 ? T_DREIECK : T_KREIS); }   /* NEU 1.9; 1.9 (Umbau 19.12.): 1 = △ Sichern/Zurückholen, sonst Schließen */
        else if (!strcmp(wo, "rm")) {
            if (RM.offen && i >= 10 && i <= 13 && RM.wertung == 1) { RM.fokus = 5; RM.gfokus = i - 10; taste_rueckmeldung(T_X); return; }   /* NEU 1.3: Grund */
            if (!RM.offen || i < 0 || i > 4 || i == 2) return; RM.fokus = i; taste_rueckmeldung(T_X); }
        else if (!strcmp(wo, "kb")) { if (!komplett_frage() || nr != G.dlg_nr) return; KB.fokus = i < 0 ? 0 : i; taste_komplett11(T_X); }
        else if (!strcmp(wo, "dlg")) { if (!frage || bestaetigen_aktiv() || (G.art != D_WAHL && G.art != D_FEHLER)) return; dlg_fokus = i ? 1 : 0; taste_dialog(T_X); }
        neu_zeichnen(); return;
    }
    if (!strcmp(b, "rm_text")) { const char *tx = jtext(j, "t"); if (!RM.offen || !tx) return; fd_text_kopie(RM.text, sizeof RM.text, tx, 200); if (!jja(j, "tv")) RM.fokus = 3; neu_zeichnen(); return; }   /* NEU 1.3: von der TV-App ("tv") wie am Fernseher - der Fokus bleibt auf dem Feld */
    if (!strcmp(b, "tippen")) {   /* NEU 1.3 (Hintergrundbetrieb): die TV-App öffnet Sonys Tastatur selbst und schickt, was getippt ist */
        const char *tx = jtext(j, "t"); if (!tx || nr != G.dlg_nr || !(komplett_frage() || tippen_aktiv())) return;
        if (komplett_frage()) komplett_vorbereiten();   /* (leert die Eingabe nur bei einer neuen Frage) */
        pthread_mutex_lock(&G.m); fd_text_kopie(G.eingabe, sizeof G.eingabe, tx, 30); pthread_mutex_unlock(&G.m);
        if (jja(j, "fertig") && tippen_aktiv() && tx[0]) dlg_fokus = 2;   /* wie nach Sonys Tastatur: Fokus auf "Löschen" */
        neu_zeichnen(); return;
    }
    if (!strcmp(b, "kb_wort")) {   /* Alles bereinigen: das eingetippte Wort (der Kern prüft es selbst noch einmal) */
        const char *tx = jtext(j, "t"); if (!tx || !komplett_frage() || nr != G.dlg_nr) return;
        pthread_mutex_lock(&G.m); fd_text_kopie(G.eingabe, sizeof G.eingabe, tx, 30); pthread_mutex_unlock(&G.m);
        /* 1.9 (Konsolentest 15.12.2026, belegt: leeres Wort + "Los" im Browser -> nach 3 s "Die Tastatur ließ sich nicht öffnen"): passte das Wort
         * nicht, öffnete △ hier Sonys Tastatur am Fernseher - aus dem Browser sinnlos (getippt wird dort), im Hintergrundteil ohne App geht sie
         * gar nicht auf. Jetzt: passt es, geht es los wie △; sonst nur der Hinweis wie am Controller (nie die Tastatur am Fernseher). */
        if (jja(j, "los")) {
            if (eingabe_passt()) taste_komplett11(T_DREIECK);
            else { kurz(T("Bitte genau LÖSCHEN eintippen, in Großbuchstaben.", "Please type DELETE exactly, in capital letters.")); hinweis_dauer(5000); }
        }
        neu_zeichnen(); return;
    }
    /* Prüfung 685 (P3-1): liegt die Tafel Sichern & Wiederherstellen offen, wirken Markierung, Reiter und Löschen aus dem Browser nicht darunter */
    if (si_offen && (!strcmp(b, "mark") || !strcmp(b, "reiter") || !strcmp(b, "rt") || !strcmp(b, "auswahl_loeschen") || !strcmp(b, "komplett"))) return;   /* Prüfung 748 P3-5: auch "rt" (Kacheln) */
    /* NEU 2.0 (N5): Kacheln aus Browser und TV-App - {"b":"rt","a":"reiter|fokus|auf|zu|alles","r":Reiter,"id":Kachel}
     * NEU 2.0 (N7): in der geöffneten Kachel die Teil-Kacheln - "teil" (Klick auf Teil i = markieren und ✕), "drei" (△), "zurueck" (○), "klapp" (Kopf einer Gruppe auf-/zuklappen);
     * dazu "rb" (der geöffnete Teil, den der Browser zeigt, -1 = keiner) und "n" (Name der Teil-Kachel). Gewählt, geöffnet und zurück geht es
     * nur über rt_teil_setzen und rt_teile_taste - genau wie die Tasten am Fernseher (kacheln_tasten.c) */
    if (!strcmp(b, "rt")) {
        if (!(fd_liste_ok() && G.art == D_KEINER)) return;
        if (!AUSWAHL_OFFEN) {   /* NEU 2.0 (Weiche mit drei Reitern): aus der Weiche heraus nur, wenn auch "Selbst auswählen" ginge */
            if (!(frei && GESUCHT && ablauf_verbunden(&A))) return;
            AUSWAHL_OFFEN = true; fokus_zone = 1; optionen_offen = false;
        }
        const char *aa = jtext(j, "a"), *id = jtext(j, "id"); int r = jzahl(j, "r", -1);
        if (!aa) return;
        /* NEU 2.0 (da_Chris86 26.12.2026 18:50, wie 1.9 "Alle an/aus"): △ der Übersicht im Browser - alles Freie ALLER Kacheln des Reiters r
         * (rt_alles_reiter, dieselbe Taste wie am Fernseher). Gilt nur zum Listenstand "fg" der Seite und nur in der Übersicht */
        if (!strcmp(aa, "alle") && (jzahl(j, "fg", -1) != such_nr || rt_offen >= 0)) { kurz(T("Die Liste hat sich geändert – bitte noch einmal.", "The list has changed – please try again.")); neu_zeichnen(); return; }
        if (r >= 0 && r <= 2 && r != rt_reiter) rt_reiter_wechsel(r - rt_reiter);
        rt_ordnen();
        int ti = -1; if (id) for (int q = 0; q < RT.n; q++) if (!strcmp(RT.t[q].id, id)) { ti = q; break; }
        /* Prüfung B7 (Abgleich 1.9, 27.12.2026): Klick auf eine Kachel, die es so nicht mehr gibt (Liste inzwischen neu) - nicht still, sondern
         * wie 1.9 bei "mark"/"wahl" der Hinweis; B5: rt_block wie kacheln_tasten.c T_X zurücksetzen, sonst öffnet die nächste Kachel im alten Teil */
        if ((!strcmp(aa, "fokus") || !strcmp(aa, "auf") || !strcmp(aa, "alles")) && ti < 0) { kurz(T("Die Liste hat sich geändert – bitte noch einmal.", "The list has changed – please try again.")); neu_zeichnen(); return; }
        if (!strcmp(aa, "fokus") && ti >= 0) { rt_fokus = ti; if (rt_offen >= 0 && rt_offen != ti) { rt_offen = -1; AL.k = -1; rt_block = -1; } }
        else if (!strcmp(aa, "auf") && ti >= 0) { rt_fokus = ti; rt_offen = ti; AL.k = -1; al_b = 0; al_t = -1; al_py = 0; rt_block = -1; rt_klapp_neu(); }
        else if (!strcmp(aa, "zu")) { if (rt_offen >= 0) rt_fokus = rt_offen; rt_offen = -1; AL.k = -1; rt_block = -1; }
        else if (!strcmp(aa, "alles") && ti >= 0) { rt_fokus = ti; rt_alles(&RT.t[ti]); }
        else if (!strcmp(aa, "alle")) { if (RT.n > 0) rt_alles_reiter(); }
        /* NEU 2.0 (da_Chris86 26.12.2026 18:46: Bildlaufleiste wie in 1.9): "zeile" = die Zeile nur markieren (kein Haken) - dieselben Prüfungen wie "teil" */
        /* Prüfung TB1 (27.12.2026): "seite" (d = Seiten vor/zurück) - Laufleiste auf eine Seite, deren Zeilen nicht in den Daten der Seite stehen
         * (die Zeilen kommen als Fenster um die Markierung): blättert wie L2/R2 am Fernseher, markiert nur, hakt nie an */
        else if (!strcmp(aa, "teil") || !strcmp(aa, "zeile") || !strcmp(aa, "klapp") || !strcmp(aa, "seite") || !strcmp(aa, "drei") || !strcmp(aa, "zurueck")) {
            /* die Seite zeigt noch dieselbe geöffnete Kachel und denselben geöffneten Teil - sonst gilt der Klick nicht */
            if (ti < 0 || ti != rt_offen) { kurz(T("Die Liste hat sich geändert – bitte noch einmal.", "The list has changed – please try again.")); neu_zeichnen(); return; }
            al_ordnen_titel(); rt_teil_pruefen();
            if (jzahl(j, "rb", -2) != rt_block) { kurz(T("Die Liste hat sich geändert – bitte noch einmal.", "The list has changed – please try again.")); neu_zeichnen(); return; }
            if (!strcmp(aa, "teil") || !strcmp(aa, "zeile") || !strcmp(aa, "klapp")) {
                /* Prüfung 748 P3-6: die Zeile zählt nach ihrem Eintrag ("e" = Nummer in K->Funde, -1 = Reste; "fg" = Stand der Liste, wie bei
                 * "mark"/"wahl") - nicht nur nach Stelle und Name. Gleich heißende Zeilen und Umsortieren treffen so nie die falsche; ist die
                 * Zeile nur verrutscht, gilt der Klick an ihrer neuen Stelle */
                int q = jzahl(j, "i", -1), n = rt_teil_n(), e = jzahl(j, "e", -2), pos = -1, kl = jzahl(j, "kl", -1); const char *nm = jtext(j, "n");   /* kl: Klappstand der Zeile (27.12.2026) - ein Kopf und sein erster Teil haben denselben Eintrag */
                if (jzahl(j, "fg", -1) == such_nr && e >= -1 && e < K->Funde.n) {
                    const eintrag *ziel = e == -1 ? &RESTE_ZEILE : K->Funde.e[e];
                    #define RT_ZEILE_E(p) (rt_block >= 0 ? (const eintrag *)AL.bl[rt_block].teile.e[p] : kl >= 0 && al_klappkopf(p) != (kl == 1 || kl == 2) ? NULL : AL.bl[p].kopf)
                    if (q >= 0 && q < n && RT_ZEILE_E(q) == ziel) pos = q;
                    else for (int p2 = 0; p2 < n && pos < 0; p2++) if (RT_ZEILE_E(p2) == ziel) pos = p2;
                    #undef RT_ZEILE_E
                }
                int kk = AL.n > 0 && AL.bl[0].kopf ? AL.bl[0].kopf->Kat : 1, bb = rt_block >= 0 ? rt_block : pos, tt = rt_block >= 0 ? pos : -1;
                rt_td d; if (pos >= 0) rt_teil_daten(bb, tt, rt_block_kat(bb, kk), &d);   /* dieselbe Kachel wie in den Daten (fd_reiter "rtt") */
                if (pos < 0 || !fj_gleich(nm, d.name)) { kurz(T("Die Liste hat sich geändert – bitte noch einmal.", "The list has changed – please try again.")); neu_zeichnen(); return; }   /* P3-7: Name wie fj_s */
                rt_teil_setzen(pos);
                if (!strcmp(aa, "klapp")) { if (kl == 1 || kl == 2) rt_klapp(pos, kl == 1); }   /* Klick auf einen Kopf: auf- bzw. zuklappen - nach dem Stand, den die Seite zeigt */
                else if (!strcmp(aa, "teil")) rt_teile_taste(T_X);
            }
            else if (!strcmp(aa, "seite")) { int d = jzahl(j, "d", 0); for (int q = 0; q < (d < 0 ? -d : d) && q < 2000; q++) rt_teile_taste(d > 0 ? T_R2 : T_L2); }
            else rt_teile_taste(!strcmp(aa, "drei") ? T_DREIECK : T_KREIS);
        }
        neu_zeichnen(); return;
    }
    if (!strcmp(b, "reiter")) {
        if (!(fd_liste_ok() && G.art == D_KEINER)) return;
        if (!AUSWAHL_OFFEN) { AUSWAHL_OFFEN = true; fokus_zone = 1; optionen_offen = false; }
        sicht_neu();
        { int kz = jzahl(j, "k", -1); if (kz >= 0) { i = -1; for (int q = 0; q < sicht_n; q++) if (sicht[q] == kz) { i = q; break; } } }   /* Codex-Prüfung 341 (P3): Kachel der Übersicht = ihr Bereich */
        if (i >= 0 && i < sicht_n && i != fokus_bereich) { fokus_bereich = i; AL.k = -1; al_b = 0; al_t = -1; al_py = 0; }
        neu_zeichnen(); return;
    }
    if (!strcmp(b, "mark")) {   /* Zeile der Liste markieren (Block bi, Teil ti oder -1) - der Kasten rechts zeigt sie, wie am Fernseher */
        if (!(fd_liste_ok() && G.art == D_KEINER && AUSWAHL_OFFEN && fg == such_nr)) return;
        sicht_neu();
        { int be = jzahl(j, "be", -1); if (be >= 0 && be < sicht_n && be != fokus_bereich) { fokus_bereich = be; AL.k = -1; al_b = 0; al_t = -1; al_py = 0; } }   /* NEU 1.4: Reiter der TV-App - sonst bleibt der Hintergrund beim Bereichswechsel stehen */
        int kk = sicht[fokus_bereich]; rt_ordnen(); if (rt_offen >= 0) al_ordnen_titel(); else al_ordnen(kk);   /* NEU 2.0 (N5): geöffnete Kachel */
        int bi = jzahl(j, "bi", -1), ti = jzahl(j, "ti", -1), ke = jzahl(j, "ke", -3);   /* ke: Eintrag des Blockkopfs, -1 = Reste */
        if (bi < 0 || bi >= AL.n) return;
        bool passt = ke == -1 ? AL.bl[bi].kopf == &RESTE_ZEILE : (ke >= 0 && ke < K->Funde.n && AL.bl[bi].kopf == K->Funde.e[ke]);
        if (!passt) return;   /* die Liste hat sich inzwischen geändert */
        if (ti >= 0) {   /* Codex-Prüfung 340 (P2): der Teil zählt nach seinem Eintrag, nicht nach seiner Stelle - Teile können sich umsortieren */
            int te = jzahl(j, "te", -1); ti = -1;
            if (te >= 0 && te < K->Funde.n) for (int q = 0; q < AL.bl[bi].teile.n; q++) if (AL.bl[bi].teile.e[q] == K->Funde.e[te]) { ti = q; break; }
            if (ti < 0) return;
        }
        al_b = bi; al_t = ti >= 0 && ti < AL.bl[bi].teile.n && al_mehr(bi) ? ti : -1; fokus_zone = 1;
        neu_zeichnen(); return;
    }
    if (!strcmp(b, "upd_auf")) {   /* Pille "Update verfügbar" geklickt: Optionen mit dem Update-Fenster */
        char un[32]; upd_holen(un, sizeof un);
        if (!un[0] || G.beschaeftigt || G.art != D_KEINER || RM.offen) return;
        optionen_offen = true; opt_fokus = 0;
        if (__atomic_load_n(&UPD.stand, __ATOMIC_ACQUIRE) != 1) { UPD.offen = true; UPD.fokus = 0; UPD.stand = 0; }
        neu_zeichnen(); return;
    }
    if (!strcmp(b, "prot")) { if (jja(j, "an") && G.beschaeftigt && G.art == D_KEINER) return;   /* 1.9: nicht während der Arbeit */
        protokoll_offen = jja(j, "an"); if (protokoll_offen) { optionen_offen = false; prot_scroll = 1 << 20; } neu_zeichnen(); return; }
    /* was den Zustand ändert, schließt am Fernseher das Options-Menü, das Protokoll und die Info-Seite (sonst läge dort etwas Altes) */
    optionen_offen = false; protokoll_offen = false; fern_info_offen = false; neu_zeichnen();
    /* Prüfung 684 (A): liegt die Tafel "Sichern & Wiederherstellen" offen, ändert kein Listen-Befehl die Auswahl darunter */
    if (si_offen && (!strcmp(b, "wahl") || !strcmp(b, "block") || !strcmp(b, "bereich") || !strcmp(b, "rt") || !strcmp(b, "sort"))) return;   /* Prüfung 748 P3-5; 2.0: "sort" */
    if (!strcmp(b, "nachschauen")) { if (frei) { AUSWAHL_OFFEN = false; starte(AUF_SUCHEN); } }
    else if (!strcmp(b, "auswahl")) { if (frei && GESUCHT && ablauf_verbunden(&A) && !AUSWAHL_OFFEN) { AUSWAHL_OFFEN = true; fokus_zone = 0; fokus_bereich = 0; AL.k = -1; al_b = 0; al_t = -1; al_py = 0; } }
    else if (!strcmp(b, "sprache")) { if (frei) sprache_wechseln(); }   /* NEU 1.1: auch nach dem Nachschauen (schaut neu nach) */
    else if (!strcmp(b, "testmodus")) { if (frei) testmodus_umschalten(); }
    else if (liste && (!strcmp(b, "wahl") || !strcmp(b, "block") || !strcmp(b, "bereich")) && !AUSWAHL_OFFEN) {   /* der Fernseher geht mit zur Auswahl */
        AUSWAHL_OFFEN = true; fokus_zone = 0; fokus_bereich = 0; AL.k = -1; al_b = 0; al_t = -1; al_py = 0; fd_befehl(j); return;
    }
    else if (!strcmp(b, "wahl")) { if (liste && i >= 0 && i < K->Funde.n) eintrag_umschalten(K->Funde.e[i]); else if (!liste) kurz(T("Die Liste hat sich geändert – bitte noch einmal.", "The list has changed – please try again.")); }
    else if (!strcmp(b, "block")) { if (liste) fd_block_setzen(k, jzahl(j, "kopf", -2)); }
    else if (!strcmp(b, "bereich")) {
        if (liste && k >= 1 && k <= KAT_ANZ) {
            int n = bereich_anzahl(k);
            if (n > 0 && ablauf_bereich_nur_einzeln(&A, k) && ablauf_bereich_zustand(&A, k) == 0)
                kurz(T("Hier nur einzeln wählbar: die Einträge einzeln anhaken.", "Individually only here: tick the entries one by one."));
            else if (n > 0) ablauf_bereich_setzen(&A, k, ablauf_bereich_zustand(&A, k) != 2);
        }
    }
    else if (!strcmp(b, "sort")) {   /* NEU 2.0 (da_Chris86 26.12.2026 18:51): Kopfzeile der Übersicht "größte zuerst" / "A–Z" anklickbar - wie
                                      * Optionen → Reihenfolge (taste_optionen11 OP_SORT); "s" = gewünschte Reihenfolge, doppelt geklickt bleibt sie */
        const char *s = jtext(j, "s"); int soll = s && !strcmp(s, "az") ? SORT_AZ : SORT_GROESSTE;
        if (fd_liste_ok() && G.art == D_KEINER && AUSWAHL_OFFEN && sortierung != soll) { sortierung = soll; al_py = 0; AL.k = -1; }
    }
    else if (!strcmp(b, "auswahl_loeschen") || !strcmp(b, "komplett")) {
        if (!liste) return;
#ifdef NUR_LESEN
        kurz(T("In dieser Testversion gesperrt – es wird nur nachgeschaut.", "Locked in this test version – only looking."));
#else
        if (testmodus) { kurz(testmodus_hinweis()); hinweis_dauer(6000); return; }
        if (!strcmp(b, "auswahl_loeschen")) { if (gewaehlt_anzahl() > 0) { dlg_fokus = 0; dlg_scroll = 0; starte(AUF_AUSWAHL); } else kurz(T("Erst etwas auswählen.", "Select something first.")); }
        else if (K->Funde.n > 0) { dlg_fokus = 0; dlg_scroll = 0; starte(AUF_KOMPLETT); }
#endif
    }
    else if (!strcmp(b, "antwort")) {   /* Frage mit zwei Knöpfen; "Löschen" auf der Seite Bestätigen nur gehalten und frühestens 1,5 s nach dem Erscheinen */
        if (!frage || G.art != D_WAHL || SDL_GetTicks() - dlg_seit < 400) return;   /* wie am Fernseher: kurz nach dem Erscheinen zählt nichts */
        bool ja = jja(j, "ja");
        /* NEU 1.1 (Entwurf BrowserBestaetigen): im Browser bestätigt der Haken "Ich habe geprüft, was gelöscht wird" statt des Haltens */
        bool geprueft = jja(j, "geprueft");
        if (bestaetigen_aktiv() && ja && (!(jja(j, "gehalten") || geprueft) || SDL_GetTicks() - dlg_seit < HALTEN_MS)) {
            kurz(geprueft ? T("Bitte erst in Ruhe prüfen, was gelöscht wird – dann noch einmal „Jetzt löschen“.", "Please check what will be deleted first – then press 'Delete now' again.")
                          : T("Zum Löschen „Löschen“ gedrückt halten, bis der Kreis voll ist.", "To delete, hold 'Delete' until the circle is full.")); return; }
        fd_antworten(nr, D_WAHL, ja, false, NULL);
    }
    else if (!strcmp(b, "eingabe")) {   /* LÖSCHEN eintippen (vollständige Bereinigung) bzw. eine Texteingabe */
        if (!frage || G.art != D_TEXT) return;
        if (jja(j, "zurueck")) { fd_antworten(nr, D_TEXT, false, false, NULL); return; }
        const char *t = jtext(j, "t"); if (!t) return;
        if (!fd_antworten(nr, D_TEXT, false, true, t) && tippen_aktiv()) { kurz(T("Bitte genau LÖSCHEN eintippen, in Großbuchstaben.", "Please type DELETE exactly, in capital letters.")); hinweis_dauer(5000); }
    }
    else if (!strcmp(b, "ok")) { if (frage) fd_antworten(nr, D_FEHLER, false, false, NULL); }
    else if (!strcmp(b, "ende")) {
        if (frage && G.art == D_FERTIG && jtext(j, "a") && !strcmp(jtext(j, "a"), "nochmal")) {   /* NEU 1.1: 5b "Noch einmal versuchen" auch im Browser */
            pthread_mutex_lock(&G.m); bool passt = G.dlg_nr == nr && !G.beantwortet; pthread_mutex_unlock(&G.m);
            if (passt && fertig_fehler()) nochmal_versuchen();
            return;
        }
        if (frage && G.art == D_FERTIG) { const char *a = jtext(j, "a"); int na = a && !strcmp(a, "neustart") ? 2 : 1;
#ifndef VORSCHAU
            if (!G.beantwortet) A.schluss_ohne_suche = na == 1 || !K->simulation;   /* Prüfung 815 P2: auch vor dem Neustart. NEU 1.0.10 (PS5-Test 13.11.2026): vor der Antwort - der Arbeitsfaden läuft danach sofort weiter */
#endif
            if (fd_antworten(nr, D_FERTIG, false, false, NULL)) nach_aktion = na; }
    }
    else if (!strcmp(b, "abbrechen")) { if (G.beschaeftigt && G.art == D_KEINER && A.abbrechbar && !K->abbruch) { K->abbruch = true; ui_stand(NULL, T("Breche ab …", "Cancelling ..."), ABLAUF_BALKEN_GLEICH); ui_log(NULL, TP("Abbrechen gewählt (im Browser).", "Cancel chosen (in the browser).")); } }
    else if (!strcmp(b, "anhalten")) { if (A.loescht && A.anhaltbar && G.art == D_KEINER && !anhalten_gewuenscht && ablauf_loeschen_anhalten(&A)) { anhalten_gewuenscht = true; kurz(T("Wird nach diesem Eintrag angehalten.", "Stopping after this entry.")); ui_log(NULL, TP("Anhalten gewählt – hält nach dem laufenden Eintrag an.", "Stop chosen – stops after the current entry.")); } }
    else if (!strcmp(b, "beenden")) { if (frei && !A.loescht) { ui_log(NULL, TP("PS5 Cleanup beendet sich (im Browser gewählt).", "PS5 Cleanup quits (chosen in the browser).")); laeuft = false; } }
}
static bool fern_befehl_neu;   /* NEU 1.3: in diesem Durchlauf kam ein Befehl - der neue Stand geht vor dem Zeichnen hinaus */
static void fern_befehle(void)   /* aus der Hauptschleife */
{
    char t[2100]; int n = 0;
    while (n++ < 16 && fern_befehl_holen(t, sizeof t)) {
        if (!zm_befehl) zm_befehl = mess_ms();   /* 2.0 (27.12.2026): vor dem Ausführen - sonst fehlt dessen Zeit in der Messung */
        cJSON *j = cJSON_Parse(t);
        if (j) { arena *alt = fa; fa = arena_oberflaeche(arena_neu()); fd_befehl(j); arena_frei(fa); fa = alt; ablauf_texte_frei(&A); }
        cJSON_Delete(j);
        fern_befehl_neu = true;
    }
}
/* Bilder der Kacheln für den Browser - im Hauptfaden geladen wie am Fernseher (nicht während des Nachschauens: dann ändert der Kern sie) */
static void fern_bild_senden(const char *id, unsigned char *px, int w, int h);
static void fern_bilder(void)
{
    /* 1.3: auch auf der Prüfseite und bei "Alles bereinigen" - dort wartet der Kern auf die Antwort (offene Frage, G.art); nie während des
     * Nachschauens (G.bestaetigen allein bleibt nach der Antwort stehen - darum bestaetigen_aktiv, Abschlussprüfung 20.11.2026) */
    /* 1.9 (Umbau 19.12.): auch wenn das Zurückholen auf die Auswahl wartet (RW.offen) - der Kern tut dann nichts, die Seite braucht ihre Bilder */
    /* 1.9 (da_Chris86 21.12.2026 16:02 "immer noch keine Bilder?"): auch beim Sichern und Zurückholen (Seite "läuft") - wie beim Löschen; vorher
     * bekamen Browser und TV-App die ganze Zeit 503 und zeigten nur Kürzel */
    /* NEU 2.0 (da_Chris86 28.12.2026 18:30, .43: gelöschte Driveclub-Aufnahmen nur mit Symbol): auch auf der Ergebnisseite (D_FERTIG) - der
     * Arbeitsfaden wartet dort auf die Antwort. Der Browser fragt zuerst nach der ganzen Aufnahme (AUB...); bis dahin bekam er endlos 503 und
     * fragte nie nach dem Bild, das vor dem Löschen geholt wurde (AUF..., bilder_vorladen) */
    if (G.beschaeftigt && !A.loescht && !bestaetigen_aktiv() && !komplett_frage() && !RW.offen && auftrag_jetzt != AUF_SICHERN && auftrag_jetzt != AUF_ZURUECK && !(G.art == D_FERTIG && !G.beantwortet)) return;
    char id[24]; int n = 0;
    while (n++ < 4) {
        /* NEU 1.0.10 (Codex-Prüfung 147): wie kachelbild() - läuft gerade ein Besitzer-Wechsel (private Ordner), erst beim nächsten Mal;
         * der Wunsch bleibt so lange stehen (erst nach der Sperre abholen) */
        if (!zugriff_wechsel_versuchen()) break;
        if (!fern_bild_wunsch(id, sizeof id)) { zugriff_wechsel_frei(); break; }
        int w = 0, h = 0; unsigned char *px = kachelbild_laden(id, &w, &h);
        zugriff_wechsel_frei();
        fern_bild_senden(id, px, w, h);
    }
}
/* das geladene Bild (RGBA, wird freigegeben) für den Browser verkleinern und abgeben; px = NULL: es gibt keins */
static void fern_bild_senden(const char *id, unsigned char *px, int w, int h)
{
    {
        if (!px) { fern_bild_geben(id, NULL, 0, 0); return; }
        /* 1.0.9 (da_Chris86 22:30, 4K): 144 statt 96 - auf Handy und 4K-Bildschirm (2-fache Pixeldichte) scharf, rund 7 KB je Bild; NEU 2.0: Aufnahme
         * 16:9 ganz (AUB, 256 x 144). NEU 2.0 (Entwurfsregel "nie beschnitten, nie verzerrt"): das Bild behält sein Seitenverhältnis - es wird in
         * die Fläche eingepasst statt hineingedrückt (quadratische Kachelbilder bleiben 144 x 144, ein Hochformat wie Playdens 600x900 wird schmaler) */
        /* NEU 2.0 (Bildschärfe 4K, da_Chris86 26.12.2026: Kachelbilder und Info-Karte unscharf/verpixelt): 448 statt 144 - die Kacheln sind jetzt 176,
         * das Bild der Info-Karte 209 logische Punkte groß, am 4K-Fernseher bzw. im Browser auf einem 4K-Bildschirm also 352 bzw. 418 Bildpunkte;
         * 144 wurde dort 2,4- bis 2,9-fach gestreckt (samt JPEG-Kästchen). Aufnahmen 896 x 504 (Info-Karte 444 x 249 -> 888 x 498). Nie größer als
         * das Original (icon0 meist 512, Aufnahmen höchstens 512 breit). Je Kachelbild rund 40-60 KB statt ~7 KB. */
        const bool aub = !strncmp(id, "AUB", 3);
        const int fb = aub ? 896 : 448, fh = aub ? 504 : 448;
        int sw = fb, s = fh;
        if (w > 0 && h > 0) { if ((long long)w * fh > (long long)h * fb) s = (int)((long long)h * fb / w); else sw = (int)((long long)w * fh / h); }
        if (w > 0 && h > 0 && (sw > w || s > h)) { sw = w; s = h; }   /* nie vergrößern */
        if (sw < 1) sw = 1;
        if (s < 1) s = 1;
        unsigned char *o = malloc((size_t)sw * s * 3);
        const unsigned hr = (N_KARTE >> 16) & 255, hg = (N_KARTE >> 8) & 255, hb = N_KARTE & 255;
        for (int y = 0; o && y < s; y++) for (int x = 0; x < sw; x++) {   /* Flächenmittel wie bild_verkleinert, auf den Kartengrund gelegt */
            int x0 = x * w / sw, x1 = (x + 1) * w / sw, y0 = y * h / s, y1 = (y + 1) * h / s;
            if (x1 <= x0) x1 = x0 + 1;
            if (y1 <= y0) y1 = y0 + 1;
            unsigned long r = 0, g = 0, b = 0, a = 0, m = 0;
            for (int yy = y0; yy < y1; yy++) for (int xx = x0; xx < x1; xx++) { const unsigned char *q = px + ((size_t)yy * (size_t)w + (size_t)xx) * 4; r += (unsigned long)q[0] * q[3]; g += (unsigned long)q[1] * q[3]; b += (unsigned long)q[2] * q[3]; a += q[3]; m++; }
            unsigned long am = a / m; unsigned char *z = o + ((size_t)y * sw + (size_t)x) * 3;
            z[0] = (unsigned char)((r / m + hr * (255 - am)) / 255); z[1] = (unsigned char)((g / m + hg * (255 - am)) / 255); z[2] = (unsigned char)((b / m + hb * (255 - am)) / 255);
        }
        stbi_image_free(px);
        fern_bild_geben(id, o, o ? sw : 0, o ? s : 0); free(o);
    }
}
/* NEU 1.3 (PS5-Test da_Chris86 20.11.2026 21:33: auf der Ergebnisseite standen gelöschte Kacheln nur mit Buchstaben - ihr Bild liegt in der
 * Kachel, die gerade gelöscht wurde). Auf der Prüfseite, bei "Alles bereinigen" und während des Löschens die Bilder aller gewählten Einträge
 * vorher in den Speicher holen (am Fernseher je Bild höchstens 2, für den Browser höchstens 2 - nur wenn einer zuschaut). Nur lesen. */
#ifndef HINTERGRUND
static bool bild_im_speicher(const char *id) { for (int i = 0; i < bilder_n; i++) if (!strcmp(bilder[i].id, id)) return true; return false; }
#endif
static void bilder_vorladen(void)
{
    /* PS5-Test 20.11.2026 21:52: im Browser blieben die Bilder aus - auf der Prüfseite gilt PS5 Cleanup als beschäftigt (der Arbeitsfaden wartet
     * auf die Antwort, die Einträge ändern sich dabei nicht). Darum nur noch: Prüfseite, "Alles bereinigen" oder Löschen läuft. */
    if (!K || !(A.loescht || bestaetigen_aktiv() || komplett_frage())) return;   /* bestaetigen_aktiv: nur solange die Frage offen ist */
    /* F-112 (01.01.2027, test_viele.py): das lief bei jedem Durchgang der Hauptschleife (60-mal je Sekunde) über alle gewählten Einträge. War kein Bild mehr zu holen,
     * reicht viermal je Sekunde - beim Löschen vieler Einträge war sonst ein Rechenkern allein damit beschäftigt */
    static Uint32 naechst; static bool getan = true;
    if (!getan && (Sint32)(SDL_GetTicks() - naechst) < 0) return;
    getan = false; naechst = SDL_GetTicks() + 250;
    bool browser = fern_aktiv(15000); int nb = 0;
    /* F-143 (.44 02.01.2027 18:45, 1.834 Aufnahmen auf einmal gelöscht): hier kamen die Vorschaubilder ALLER gewählten Aufnahmen in den Speicher (133 -> 260 MB in
     * dreieinhalb Minuten), und die Hauptschleife, die auch die Aufträge an die TV-App weitergibt, war dauernd mit Auspacken beschäftigt. Eine Aufnahme hat ihr eigenes
     * Bild und braucht es erst, wenn sie an der Reihe ist: darum nur die nächsten VORAB in der Reihenfolge des Löschens (Bereich 1 bis 7, kern_loeschen). Kachelbilder
     * (je Spiel eines, auch für Einträge nach dem Spiel) wie bisher alle. */
    enum { VORAB = 24 };
    /* Prüfung 827 Nr. 3: je Liste jedes Bild höchstens einmal - sonst verdrängen sich viele Kachelbilder gegenseitig und die Hauptschleife lädt ohne Ende */
    static unsigned char *geholt; static int geholt_n, geholt_fg = -1;
    if (geholt_fg != such_nr || geholt_n != K->Funde.n) { free(geholt); geholt = calloc((size_t)K->Funde.n + 1, 1); geholt_n = geholt ? K->Funde.n : 0; geholt_fg = such_nr; if (!geholt) return; }
    /* Code-Prüfung 828 Nr. 5: wer vor dem Löschen durch viele Aufnahmen blättert, verdrängt die vorab geholten Bilder - mit dem Löschen beginnt die Merkliste neu */
    static bool lief; if (A.loescht && !lief && geholt_n) memset(geholt, 0, (size_t)geholt_n); lief = A.loescht;
    lf_lesen(); const eintrag *dran = A.loescht && lf_jetzt.nr > 0 ? lf_jetzt.f : NULL; bool ab = !dran; int vorab = VORAB;
    for (int b = 1; b <= KAT_ANZ; b++) for (int i = 0; i < K->Funde.n; i++) {
        const eintrag *f = K->Funde.e[i];
        if (f->Kat != b) continue;
        if (f == dran) ab = true;
        if (!f->Wahl && !(f->Kachel && komplett_frage())) continue;   /* bei "Alles bereinigen" wählt der Kern erst beim Löschen - die Kacheln vorher */
        const char *id = bild_kennung(f); if (!id || !id[0] || strlen(id) >= 16 || bild_fehlt(id)) continue;
        if (!strncmp(id, "AUF", 3) && (!ab || vorab-- <= 0)) continue;
#ifndef HINTERGRUND   /* F-143: das Bild des Hintergrunds sieht niemand - sein eigener Bilderspeicher blieb trotzdem bis zum Ende voll */
        if (bilder_neu < 2 && !bild_im_speicher(id)) { kachelbild(f, 76); getan = true; }
#endif
        if (browser && nb < 2 && !geholt[i] && !fern_bild_bekannt(id)) {
            if (!zugriff_wechsel_versuchen()) return;
            int w = 0, h = 0; unsigned char *px = kachelbild_laden(id, &w, &h);
            zugriff_wechsel_frei();
            fern_bild_senden(id, px, w, h); nb++; getan = true; geholt[i] = 1;
        }
        if (bilder_neu >= 2 && (!browser || nb >= 2)) return;
    }
}
/* aus der Hauptschleife: Zustand und Liste für den Browser - nur wenn einer fragt; der Zustand höchstens alle 120 ms, die Liste bei einer
 * neuen Suche, beim Umschalten der Sprache und während des Zählens höchstens alle 1,5 s (dann ändern sich die Größen) */
static Uint32 fd_zeit, fd_l_zeit; static int fd_l_fg = -1, fd_l_hg = -1, fd_l_en = -1, fd_l_sort = -1, fd_l_bf = -1; static bool fd_l_da = false, fd_dringend = true;
static void fern_daten_raus(void)
{
    /* F-112 (01.01.2027): was die beiden an Zwischentexten brauchen (Kennungen), gleich wieder frei. Bis 2.0 blieb es bis zum nächsten gezeichneten Bild liegen - und auf der
     * Seite "Endgültig löschen?" wird nichts neu gezeichnet: mit 1.500 gewählten Einträgen wuchs der Speicher um 3,5 MB je Sekunde, solange die Frage offen war
     * (am PC 900 MB nach vier Minuten; auf der PS5 greift bei 150 MB die eigene Grenze: "Faden ohne Angabe (Anzeige, Browser-Bedienung)") */
    if (fa) { const fd_stand st = fd_merken(); fern_bilder(); bilder_vorladen(); /* NEU 1.3 */ fd_zurueck(st); }   /* fa fehlt vor dem ersten Bild - dann ist auch noch nichts zu holen */
    static bool im_browser = false;   /* Codex-Prüfung 140 (P3): Pille "IM BROWSER" an bzw. aus, auch wenn sich sonst nichts ändert */
    if (fern_aktiv(8000) != im_browser) { im_browser = !im_browser; neu_zeichnen(); }
    if (!fern_will_daten()) { fd_l_da = false; return; }
    Uint32 jetzt = SDL_GetTicks();
    if (!fd_dringend && !md_eilig && jetzt - fd_zeit < 120) return;
    md_eilig = false;   /* F-146: ein Auftrag an die TV-App wartet nicht */
    uint64_t mess_a = mess_ms();   /* NEU 1.3 */
    if (zm_befehl) ZM("ZEIT hg: Befehl bis Stand bauen %llu ms\n", (unsigned long long)(mess_a - zm_befehl));
    arena *alt = fa; fa = arena_oberflaeche(arena_neu());
    /* NEU 1.1: auch, wenn sich ein Kachelbild als nicht ladbar erwiesen hat (block_bild nimmt dann das Bild eines Teils) - höchstens alle 1,5 s */
    if (fd_liste_ok() && (!fd_l_da || fd_l_fg != such_nr || fd_l_en != SP_SPRACHE || fd_l_sort != sortierung || ((fd_l_hg != A.hg_n || fd_l_bf != bild_fehlt_n) && jetzt - fd_l_zeit >= 1500))) {
        fd_liste_v = fd_liste_v ? fd_liste_v + 1 : zaehler_anfang();   /* Konsole .43 28.12.2026: die TV-App holt die Liste nur bei neuer Nummer */
        char *l = fd_liste_json();
        if (l) { fern_liste_geben(l); fd_l_da = true; fd_l_fg = such_nr; fd_l_en = SP_SPRACHE; fd_l_sort = sortierung; fd_l_hg = A.hg_n; fd_l_bf = bild_fehlt_n; fd_l_zeit = jetzt; }
    }
    char *z = fd_zustand_json();
    arena_frei(fa); fa = alt; ablauf_texte_frei(&A);
    if (z) fern_zustand_geben(z);
    fd_zeit = jetzt; fd_dringend = false;
    mess_dazu(&MW_FERN, mess_ms() - mess_a, 50);
    if (zm_befehl) { ZM("ZEIT hg: Befehl bis Stand raus %llu ms (Stand bauen %llu ms)\n", (unsigned long long)(mess_ms() - zm_befehl), (unsigned long long)(mess_ms() - mess_a)); zm_befehl = 0; }
}
static int tastennr(int sdl)
{
    switch (sdl) {
    case SDL_CONTROLLER_BUTTON_A: return T_X; case SDL_CONTROLLER_BUTTON_B: return T_KREIS;
    case SDL_CONTROLLER_BUTTON_X: return T_QUADRAT; case SDL_CONTROLLER_BUTTON_Y: return T_DREIECK;
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return T_HOCH; case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return T_RUNTER;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return T_LINKS; case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return T_RECHTS;
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return T_L1; case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return T_R1;
    case SDL_CONTROLLER_BUTTON_START: return T_OPTIONS; case SDL_CONTROLLER_BUTTON_TOUCHPAD: return T_TOUCH; default: return T_ANDERE;
    }
}
static void pad_oeffnen(void)
{
    if (pad) return;
    for (int i = 0; i < SDL_NumJoysticks(); i++)
        if (SDL_IsGameController(i) && (pad = SDL_GameControllerOpen(i))) { SDL_GameControllerSetLED(pad, 0x2F, 0x6F, 0xDB); return; }
}

/* Name einer Taste -> T_... (Browser-Befehl "taste" und Skript der PC-Vorschau) - NEU 1.1: auch in der PS5-Fassung, der Browser braucht ihn */
static int tasten_name(const char *s)
{
    const char *n[] = { "X", "KREIS", "QUADRAT", "DREIECK", "HOCH", "RUNTER", "LINKS", "RECHTS", "L1", "R1", "OPTIONS", "L2", "R2", "TOUCH" };   /* TOUCH: NEU 1.9 */
    for (int i = 0; i < 14; i++) if (!strcmp(s, n[i])) return i;
    return T_ANDERE;
}
