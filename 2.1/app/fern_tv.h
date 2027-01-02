/* PS5 Cleanup - Bedienung im Browser
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * fern_tv.h - NEU 1.1 (da_Chris86 15.11.2026 20:17: "Ich möchte, dass die Browsersteuerung genauso funktioniert und genauso ausschaut
 * wie auf der App"; 20:26: "1.0.10 war auch ein Abbild von der App"): was der Fernseher gerade zeigt, als Daten für die Browserseite.
 * Die Seite (fern_seite.html) baut daraus dasselbe Bild in HTML (kein Fernsehbild, kein Steuerkreuz - da_Chris86 08.11.2026) und schickt
 * dieselben Tasten bzw. Klicks zurück (fd_befehl: "taste", "klick", ...). Die Texte kommen aus denselben Funktionen wie am Fernseher.
 * Wird von app.c eingebunden (vor fd_zustand_json); alles static.
 */

/* welche Seite der Fernseher zeigt (wie zeichnen()) */
static const char *fd_schirm(bool *dialog)
{
    *dialog = false;
    if (!laeuft || ende_kommt || ((nach_aktion == 1 || nach_aktion == 2) && G.art != D_FERTIG)) return "leise";   /* 1.4: auch nach ○ halten (PS5-Test 22:56: kurz "antwortet nicht") */   /* NEU 1.4: nach der letzten Antwort keine Seite mehr (Startseite blitzte auf) */
    if (RM.offen && G.art != D_FERTIG && !G.beschaeftigt) return "rm";
    if (G.art == D_FERTIG) return RM.offen ? "rm" : "fertig";
    if (KB.auto_an && G.art != D_KEINER && !G.beantwortet && (G.art == D_TEXT || G.art == D_WAHL)) return "arbeit";
    if (komplett_frage()) return "komplett";
    if (bestaetigen_aktiv()) return "best";
    if (G.art == D_WAHL || G.art == D_FEHLER) return "frage";
    *dialog = G.art != D_KEINER;
    if (G.beschaeftigt && !arbeit_still()) return loeschseite ? "loeschen" : sl_da() ? "sichern" : (auftrag_jetzt == AUF_SUCHEN && !nach_loeschen) ? "suche" : "arbeit";   /* 1.9: "sichern"; arbeit_still: 20.12.2026 */
    if (GESUCHT && AUSWAHL_OFFEN && ablauf_verbunden(&A)) return "liste";
    return GESUCHT && ablauf_verbunden(&A) ? "nachher" : "start";
}
static void fj_paar(cJSON *a, const char *k, const char *v) { cJSON *z = cJSON_CreateObject(); fj_s(z, "k", k); fj_s(z, "v", v); cJSON_AddItemToArray(a, z); }

/* drei Zeilen oben rechts auf der Startseite (start_oben11): art 0 Glas, 1 grün, 2 gold, 3 noch offen; sym; bild 0-5 (Konsole) oder -1 */
static void fd_chips(cJSON *t)
{
    cJSON *c = cJSON_AddArrayToObject(t, "chips");
    bool fertig = GESUCHT && ablauf_verbunden(&A);
    #define CHIP(art_, sym_, bild_, ti_, un_) do { cJSON *z_ = cJSON_CreateObject(); fj_n(z_, "a", art_); fj_s(z_, "sym", sym_); fj_n(z_, "b", bild_); fj_s(z_, "t", ti_); fj_s(z_, "u", un_); cJSON_AddItemToArray(c, z_); } while (0)
    {
        const char *reihe = kern_modell_name(K, T("Unbekanntes Modell", "Unknown model"));
        const char *titel = reihe;   /* 1.5 (da_Chris86 01.12.2026): das Laufwerk steht auf der eigenen Karte */
        const char *nr = kern_modell_nr(fa, KI.modell);
        const bild11 *kb = konsole_bild11(); int bi = kb->px ? (int)(kb - b11_kon) : -1;
        CHIP(0, "KONSOLE", bi, titel, KI.firmware[0] ? VERB(fa, nr, " · Firmware ", KI.firmware) : nr);
    }
    {
        const char *tt = kern_laufwerk_text(K), *dp = strstr(tt, ": "); int la = kern_laufwerk_art(K);   /* 1.5 */
        CHIP(la, la == 1 ? "SCHILD_HAKEN" : "SCHEIBE", -1, dp ? a_kopie_n(fa, tt, (size_t)(dp - tt)) : tt, kern_laufwerk_unter(K));
    }
    {
        const char *warn = NULL, *jb = fertig && !G.beschaeftigt ? kern_jailbreak_erkannt(K, fa, &warn) : NULL;
        if (!fertig || G.beschaeftigt) CHIP(3, G.beschaeftigt ? "LAEDT" : "JAILBREAK", -1, T("Jailbreak", "Jailbreak"), G.beschaeftigt ? T("wird erkannt …", "being detected …") : T("noch nicht geprüft", "not checked yet"));
        else if (!jb) CHIP(0, "JAILBREAK", -1, T("Jailbreak", "Jailbreak"), T("kein Einstieg gefunden", "no entry found"));
        else {
            sliste nm = r_split(fa, jb, ", "); const char *erst = nm.n ? nm.e[0] : jb, *kurz, *ueber = jb_ueber11(erst, &kurz);
            const char *unter = VERB(fa, kurz, " · ", nm.n > 2 ? a_fmt(fa, T("bleibt geschützt · %d weitere erkannt", "stays protected · %d more detected"), nm.n - 1) : nm.n == 2 ? T("bleibt geschützt · 1 weitere erkannt", "stays protected · 1 more detected") : T("bleibt geschützt", "stays protected"));
            CHIP(2, "SCHILD_HAKEN", -1, VERB(fa, T("Jailbreak", "Jailbreak"), " ", ueber), unter);
        }
    }
    #undef CHIP
}
/* NEU 2.0 (Runde 2, 26.12.2026): Statusleiste rechts neben den Reitern - dieselben Angaben wie statusleiste11 (seiten_11.h) */
static void fd_statusleiste(cJSON *t)
{
    cJSON *s = cJSON_AddObjectToObject(t, "stl");
    const char *mn = kern_modell_name(K, T("PS5", "PS5")), *kl = strstr(mn, " ("); if (kl) mn = a_kopie_n(fa, mn, (size_t)(kl - mn));
    const char *nr = kern_modell_nr(fa, KI.modell); if (strncmp(nr, "CFI", 3)) nr = "";
    fj_s(s, "m", mn); fj_s(s, "mu", VERB(fa, nr, nr[0] && KI.firmware[0] ? " · " : "", KI.firmware));
    fj_s(s, "nr", nr); fj_s(s, "fw", KI.firmware);   /* NEU 2.0 (h2, da_Chris86 19:38): getrennt für die Kürz-Stufe 4 ("PS5 Pro · 14.23") */
    const bild11 *kb = konsole_bild11(); fj_n(s, "b", kb->px ? (int)(kb - b11_kon) : -1);
    speicher11 sp = speicher11_holen(); cJSON *lw = cJSON_AddArrayToObject(s, "lw");
    for (int o = 0; o < 4; o++) if (sp.da[o]) {
        cJSON *z = cJSON_CreateObject(); fj_n(z, "o", o);
        fj_s(z, "n", o == 0 ? "SSD" : o == 1 ? "M.2" : o == 2 ? T("Erweitert", "Extended") : "USB");
        fj_n(z, "f", (double)sp.frei[o]); fj_n(z, "g", (double)sp.ges[o]); fj_s(z, "ft", VERB(fa, kern_groesse_text(fa, sp.frei[o]), T(" frei", " free")));
        fj_s(z, "fz", kern_groesse_text(fa, sp.frei[o])); fj_s(z, "fr", stl11_rund(sp.frei[o]));   /* fr: Stufe 3, GB ohne Nachkommastelle, TB mit einer (Prüfung 750 Nr. 9) */   /* NEU 2.0 (h2, abgestimmt mit app_vorlage): ohne "frei" - letzte Kürz-Stufe wie statusleiste11 */
        cJSON_AddItemToArray(lw, z);
    }
    int la = kern_laufwerk_art(K); fj_n(s, "la", la);
    const char *lt = la == 1 ? T("Laufwerk", "Disc drive") : la == 0 ? T("Kein Laufwerk", "No disc drive") : NULL;
    if (!lt) { const char *tt = kern_laufwerk_text(K), *dp = strstr(tt, ": "); lt = dp ? a_kopie_n(fa, tt, (size_t)(dp - tt)) : tt; }
    fj_s(s, "lt", lt);
    { size_t m = strlen(lt); while (m > 0 && lt[m - 1] == ' ') m--; fj_s(s, "lk", stl11_kopplung_kurz(la, a_kopie_n(fa, lt, m))); }   /* NEU 2.0 (h2): Kopplung kurz (Stufe 5) */
    const char *jn = kopf_jb_name(), *jk = NULL; if (jn) jb_ueber11(jn, &jk);
    fj_s(s, "jk", jk ? jk : ""); fj_s(s, "jt", jk && jk[0] ? jk : T("Kein Jailbreak erkannt", "No jailbreak detected"));
    fj_s(s, "jn", jk && jk[0] ? jk : T("Kein Jailbreak", "No jailbreak"));   /* NEU 2.0 (h2): Jailbreak kurz (Stufe 6) */
}
/* Nachschauen läuft (start_suche11) */
static void fd_suche(cJSON *t)
{
    cJSON *s = cJSON_AddObjectToObject(t, "suche");
    int schritt = K->SUCHE_SCHRITT;
    if (schritt < 0) schritt = 0; if (schritt > KERN_SUCHE_SCHRITTE) schritt = KERN_SUCHE_SCHRITTE;
    int pz = suche_pz11_jetzt;   /* NEU 1.1 (16.11.2026): wie am Fernseher (dort gemessen) */
    fj_n(s, "pz", pz); fj_n(s, "teil", K->SUCHE_TEIL); fj_b(s, "pruef", schritt == 0); fj_b(s, "ab", K->abbruch); fj_b(s, "abbr", A.abbrechbar);   /* NEU 1.3: TV-App zeigt "Abbrechen" wie am Fernseher */
    fj_b(s, "lw_w", __atomic_load_n(&laufwerk_warten, __ATOMIC_ACQUIRE));   /* Prüfung 716 P3-1 */
    fj_s(s, "rest", suche_rest11());
    speicher11 sp = speicher11_holen();
    cJSON *lw = cJSON_AddArrayToObject(s, "lw");
    for (int o = 0; o < 4; o++) if (sp.da[o]) {
        float an; int zu = suche_lw11(o, schritt, pz, &an);   /* dieselbe Rechnung wie am Fernseher */
        cJSON *z = cJSON_CreateObject(); fj_s(z, "n", ort_name11(o, sp.usb_n)); fj_s(z, "g", kern_groesse_text(fa, sp.ges[o])); fj_n(z, "zu", zu); fj_n(z, "an", an);
        cJSON_AddItemToArray(lw, z);
    }
    fj_n(s, "gef", schritt > 0 ? suche_gefunden11() : 0); fj_s(s, "eintr", EINTRAEGE(suche_gefunden11()));
    fj_s(s, "gz", suche_groessen11());   /* F-048 */
}
/* "Wusstest du?" - dieselbe Auswahl wie wusstest11 */
static void fd_wusstest(cJSON *t, int art)
{
    const char *w = NULL, *s = NULL; wusstest_wahl(art, &w, &s);
    cJSON *x = cJSON_AddObjectToObject(t, "wusstest"); fj_s(x, "w", w); fj_s(x, "s", s);
}
/* nach dem Nachschauen (start_nachher11) */
static void fd_nachher(cJSON *t)
{
    cJSON *x = cJSON_AddObjectToObject(t, "nachher");
    long long ges[8] = { 0 }; int anz[8] = { 0 }; bool alle_da = true, da_k[8] = { 0 }; long long summe = 0;
    for (int ki = 0; ki < KAT_ANZ; ki++) {
        const fd_stand st = fd_merken();   /* F-110 */
        int k = ALLE_KAT[ki]; kblock *b = NULL; int nb = kern_bloecke(K, fa, k, SORT_AZ, &b);
        anz[k] = kern_anzahl(K, k); da_k[k] = true;
        for (int i = 0; i < nb; i++) { if (!b[i].groesse_da) alle_da = da_k[k] = false; else ges[k] += b[i].bytes; }
        summe += ges[k]; fd_zurueck(st);
    }
    bool zl = zaehlen_laeuft();
    speicher11 sp = speicher11_holen(); const char *orte = NULL;
    for (int o = 0; o < 4; o++) if (sp.da[o]) orte = orte ? VERB(fa, orte, o == 3 ? T(" und ", " and ") : ", ", ort_name11(o, sp.usb_n)) : ort_name11(o, sp.usb_n);
    fj_s(x, "zusatz", VERB(fa, orte ? orte : "", T(" · nichts wurde verändert", " · nothing was changed")));
    fj_s(x, "gross", VERB(fa, !alle_da && !zl ? T("mind. ", "min. ") : "", kern_groesse_text(fa, summe)));
    fj_b(x, "zaehlt", !alle_da && zl);
    cJSON *ka = cJSON_AddArrayToObject(x, "k");   /* NEU 2.0 (Neuentwurf): die drei Reiter statt der 7 Bereiche (wie start_nachher11) */
    for (int r = 0; r < 3; r++) {
        const char *gt, *zahl; weiche_reiter(r, zl, &gt, &zahl);
        cJSON *z = cJSON_CreateObject(); fj_n(z, "k", WEICHE_SYM[r]); fj_n(z, "bi", kat_index11(WEICHE_SYM[r])); fj_s(z, "n", rt_name(r));
        fj_s(z, "g", gt); fj_s(z, "z", zahl); fj_n(z, "r", r);
        cJSON_AddItemToArray(ka, z);
    }
    (void)anz; (void)da_k;
}
/* 1.9 (Umbau 19.12.2026): Seite "Sichern & Wiederherstellen" (sicherung11) - alles, was rueckwahl_zeichnen braucht, nur die sichtbaren Zeilen */
static void fd_sicherung(cJSON *t)
{
    rw_sicht v; rw_zeile z[RW_SICHT]; static char b[RW_SICHT][300];
    memset(&v, 0, sizeof v);
    sp_sicht_fuellen(&v, z, b);
    rw_kachel kz[RW_KN]; if (sk_an && !v.laden && !v.leer_t) sk_sicht_fuellen(&v, kz);   /* NEU 2.0 (N6): Kachel-Aufbau */
    cJSON *x = cJSON_AddObjectToObject(t, "sp"), *ba = cJSON_AddArrayToObject(x, "ber"), *za;
    if (!cJSON_GetObjectItem(t, "stl")) fd_statusleiste(t);   /* Runde 2: Statusleiste rechts neben den Reitern auch auf der Sicherungsseite (Objekt "stl") */
    if (v.kacheln) {   /* NEU 2.0 (N6): e Ebene (0 Titel, 1 Teile, 2 Einträge), sp Spalten, ges/top/fok wie beim Zeichnen, z = gezeigte Kacheln */
        cJSON *kc = cJSON_AddObjectToObject(x, "kac"), *kq = cJSON_AddArrayToObject(kc, "z");
        fj_n(kc, "e", v.k_ebene); fj_n(kc, "sp", v.k_spalten); fj_n(kc, "ges", v.k_ges); fj_n(kc, "top", v.k_top); fj_n(kc, "fok", v.k_fok); fj_b(kc, "auf", v.k_auf);
        fj_n(kc, "fx", sk_kennung_v(v.k_fok));   /* Prüfung 748 P3-6: Kennung der markierten Kachel (für "kq"/"kv") */
        if (v.k_seite) fj_s(kc, "seite", v.k_seite);
        for (int i = 0; i < v.kn; i++) {
            const rw_kachel *q = &kz[i]; cJSON *o = cJSON_CreateObject();
            fj_s(o, "t", q->t ? q->t : ""); if (q->bild) fj_s(o, "i", q->bild); if (q->gr) fj_s(o, "g", q->gr); if (q->unter) fj_s(o, "u", q->unter);
            fj_n(o, "k", q->kat); fj_n(o, "h", q->haken); fj_n(o, "a", q->art); fj_n(o, "zu", q->zu); fj_n(o, "uf", (double)q->uf);
            fj_n(o, "x", sk_kennung_v(v.k_top + i));   /* Prüfung 748 P3-6: Kennung der Kachel (für "kk") */
            if (q->aufn) fj_s(o, "au", q->aufn);   /* NEU t2: Aufnahme (Raster 16:9) */
            if (q->gesp) fj_n(o, "gs", 1);   /* NEU 2.0 (h3): nicht anhakbar - Schloss, Grund in "u" (z. B. Konto nicht mehr auf der Konsole) */
            cJSON_AddItemToArray(kq, o);
        }
        if (v.st_n > 0) {   /* NEU t2: Bilderstreifen unter der Aufnahmen-Zeile (st_i = Eintrag) */
            cJSON *sa = cJSON_AddArrayToObject(kc, "st"); fj_n(kc, "sti", v.st_i);
            for (int i = 0; i < v.st_n; i++) cJSON_AddItemToArray(sa, cJSON_CreateString(v.st_id[i]));
        }
    }
    fj_n(x, "tab", v.tab); if (v.status) fj_s(x, "st", v.status); fj_b(x, "sg", v.status_gold);
    fj_b(x, "laden", v.laden); if (v.lade_t) fj_s(x, "lt", v.lade_t); fj_n(x, "lp", v.lade_p); if (v.leer_t) fj_s(x, "leer", v.leer_t);
    for (int i = 0; i < v.bn; i++) { cJSON *o = cJSON_CreateObject(); fj_s(o, "n", v.ber[i]); fj_n(o, "an", v.ber_an[i]); fj_n(o, "k", v.ber_k[i]); fj_n(o, "z", v.ber_n[i]); cJSON_AddItemToArray(ba, o); }
    if (v.info) fj_s(x, "inf", v.info); fj_n(x, "bn", v.blk_n); fj_n(x, "ba", v.blk_a); fj_n(x, "bb", v.blk_b); fj_n(x, "tl", v.teile);   /* 20.12.2026 */
    if (v.k_titel) {   /* 20.12.2026: Kasten rechts */
        cJSON *k = cJSON_AddObjectToObject(x, "ka"), *ab = cJSON_AddArrayToObject(k, "ab");
        fj_s(k, "t", v.k_titel); if (v.k_unter) fj_s(k, "u", v.k_unter); if (v.k_bild) fj_s(k, "i", v.k_bild); fj_n(k, "kat", v.k_kat);
        fj_n(k, "art", v.k_art); if (v.k_st) fj_s(k, "st", v.k_st);
        if (v.k_gr) fj_s(k, "gr", v.k_gr); if (v.k_herkunft) fj_s(k, "hk", v.k_herkunft); if (v.k_ken) fj_s(k, "kn", v.k_ken);   /* NEU t2: Info-Karte */
        if (v.k_teil) fj_s(k, "tt", v.k_teil); if (v.k_aufn) fj_s(k, "au", v.k_aufn);
        if (v.k_auft) fj_s(k, "auf", v.k_auft);   /* NEU 2.0 (h3): Aufteilung je Bereich (Info-Karte) */
        if (v.k_sym) fj_n(k, "sym", 1);   /* NEU 2.0 (22:43): ohne Bild das Bereichssymbol (rw_infokarte k_sym) */
        for (int i = 0; i < v.k_n && i < RW_KASTEN; i++) { cJSON *o = cJSON_CreateObject(); fj_s(o, "f", v.k_f[i] ? gross11(v.k_f[i]) : "");   /* wie der Kasten der Löschliste: Überschrift in Großbuchstaben */ fj_s(o, "t", v.k_t[i] ? v.k_t[i] : ""); cJSON_AddItemToArray(ab, o); }
    }
    fj_n(x, "bi", v.bi); fj_n(x, "f", v.f); fj_n(x, "top", v.top); fj_n(x, "ges", v.ges); fj_n(x, "an", v.an); if (v.knopf) fj_s(x, "kn", v.knopf); if (v.quadrat) fj_s(x, "qt", v.quadrat);
    za = cJSON_AddArrayToObject(x, "z");
    for (int i = 0; i < v.n; i++) {
        cJSON *o = cJSON_CreateObject(); fj_s(o, "t", z[i].t ? z[i].t : ""); fj_n(o, "zu", z[i].zu); fj_n(o, "h", z[i].haken); fj_b(o, "k", z[i].kopf); fj_b(o, "p", z[i].teil);
        fj_n(o, "kat", z[i].kat); if (z[i].bild) fj_s(o, "i", z[i].bild); if (z[i].r) fj_s(o, "r", z[i].r);
        if (z[i].unter) fj_s(o, "u", z[i].unter); if (z[i].gr) fj_s(o, "g", z[i].gr);   /* 20.12.2026 */
        cJSON_AddItemToArray(za, o);
    }
}
/* NEU 1.9 (19.12.2026): Seite "Wird gesichert/zurückgeholt" (sichern_lauf_zeichnen) */
static void fd_sichern_lauf(cJSON *t)
{
    sl_sicht v; sl_fuellen(&v);
    cJSON *x = cJSON_AddObjectToObject(t, "sl"), *g = cJSON_AddArrayToObject(x, "g"), *za = cJSON_AddArrayToObject(x, "z");
    fj_n(x, "art", v.art); fj_n(x, "ph", v.phase); fj_b(x, "ab", v.ab); fj_b(x, "abbr", v.abbr); fj_n(x, "pz", v.pz);
#define SLS(k, w) if (w) fj_s(x, k, w)
    SLS("gb", v.gb); SLS("gb2", v.gb2); SLS("r", v.rate); SLS("rd", v.rate_d); SLS("rz", v.rest_z); SLS("rg", v.rest_gb); SLS("ei", v.ein); SLS("pr", v.pruef); SLS("ka", v.kopf_ab); SLS("sek", v.sek);
    SLS("zi", v.ziel); SLS("fj", v.frei_jetzt); SLS("fd", v.frei_danach);
#undef SLS
    for (int i = 0; i < v.gn; i++) cJSON_AddItemToArray(g, cJSON_CreateNumber((int)(v.graf[i] * 1000) / 1000.0));
    for (int i = 0; i < v.zn; i++) {
        cJSON *o = cJSON_CreateObject(); fj_s(o, "n", v.z[i].name ? v.z[i].name : ""); if (v.z[i].unter) fj_s(o, "u", v.z[i].unter);
        if (v.z[i].bild) fj_s(o, "i", v.z[i].bild); fj_n(o, "k", v.z[i].kat); fj_n(o, "zu", v.z[i].zu); fj_n(o, "a", (int)(v.z[i].anteil * 1000) / 1000.0);
        cJSON_AddItemToArray(za, o);
    }
    if (v.vn) { cJSON *vi = cJSON_AddArrayToObject(x, "vi"); for (int i = 0; i < v.vn; i++) cJSON_AddItemToArray(vi, cJSON_CreateString(v.voraus[i])); }   /* NEU 2.0 (.43 26.12.2026): Bilder der nächsten Einträge - die TV-App holt sie vorab */
}
/* Tafel "Optionen" (optionen11) */
static void fd_optionen(cJSON *t)
{
    cJSON *x = cJSON_AddObjectToObject(t, "optionen");
    int ids[12], n = opt_ids11(ids);
    fj_n(x, "f", opt_fokus < n ? opt_fokus : n - 1);
    cJSON *z = cJSON_AddArrayToObject(x, "z");
    for (int i = 0; i < n; i++) {
        const char *t1 = "", *t2 = ""; char a[64];
        switch (ids[i]) {
        case OP_SPRACHE: t1 = T("Sprache", "Language"); t2 = sp_name(SP_SPRACHE); break;
        case OP_TEST: t1 = T("Testmodus", "Test mode");
#ifdef NUR_LESEN
            t2 = T("diese Testversion schaut immer nur nach", "this test version only ever looks");
#else
            t2 = testmodus ? T("an – es wird nur angeschaut", "on – only looking") : T("aus – Löschen ist möglich", "off – deleting is possible");
#endif
            break;
        case OP_NOCHMAL: t1 = T("Nochmal nachschauen", "Scan again"); t2 = T("sucht alles noch einmal", "searches everything again"); break;
        case OP_SI_WEG: t1 = T("Sicherung löschen", "Delete backup"); t2 = T("deine Sicherung dieser PS5 ganz – mit Rückfrage", "your whole backup of this PS5 – with confirmation"); break;
        case OP_SICHERUNG: t1 = T("Sichern & Wiederherstellen", "Back up & restore"); t2 = T("Spielstände, Trophäen, Bilder, App-Daten · Touchpad", "Saves, trophies, captures, app data · touchpad"); break;   /* NEU 1.9 */
        case OP_SORT: t1 = T("Reihenfolge", "Order"); t2 = sortierung == SORT_AZ ? "A–Z" : T("größte zuerst", "largest first"); break;
        case OP_ORDNER: t1 = T("Ordner anzeigen", "Show folders"); t2 = ordner_zeigen ? T("an – in der Info-Karte links", "on – in the info card on the left") /* ui_loesch 27.12.2026 (F8), wie update_optionen.c */ : T("aus", "off"); break;
        case OP_BROWSER: t1 = T("Bedienung im Browser", "Browser control"); if (fern_an()) { fern_adresse(a, sizeof a); t2 = VERB(fa, T("an · ", "on · "), txt_beginnt(a, "http://") ? a + 7 : a); } else t2 = T("nicht verfügbar", "not available"); break;
        case OP_PROT: t1 = T("Protokoll speichern", "Save log");   /* 1.4 (da_Chris86 25.11.2026: ohne USB-Laufwerk stand trotzdem "auf das USB-Laufwerk") */
            t2 = prot_stick_f ? T("schon auf dem USB-Laufwerk · □ ansehen", "already on the USB drive · □ view")
               : plattform_stick_ordner() ? T("auf das USB-Laufwerk · □ ansehen", "to the USB drive · □ view")
               : T("geht mit USB-Laufwerk – keins steckt · □ ansehen", "needs a USB drive – none plugged in · □ view"); break;
        case OP_DEINST: t1 = T("PS5 Cleanup deinstallieren", "Uninstall PS5 Cleanup"); t2 = (GESUCHT && ablauf_verbunden(&A)) ? T("Programm, eigene Daten, Kachel und App – mit Rückfrage", "program, its data, tile and app – asks first") : T("schaut zuerst kurz nach, dann kommt die Rückfrage", "scans first, then asks"); break;
        default: t1 = T("Rückmeldung geben", "Give feedback"); t2 = T("Direkt senden · ohne Internet per QR-Code", "Send directly · without internet via QR code"); break;
        }
        cJSON *r = cJSON_CreateObject(); fj_n(r, "id", ids[i]); fj_s(r, "t1", t1); fj_s(r, "t2", t2); cJSON_AddItemToArray(z, r);
    }
    char un[32]; upd_holen(un, sizeof un);
    fj_s(x, "info", VERB(fa, T("Version ", "Version "), VERSION_NUMMER, T(" · von da_Chris86", " · by da_Chris86")));
    if (un[0]) { fj_s(x, "un", un); fj_s(x, "ort", VERB(fa, T("Kommt dorthin, wo PS5 Cleanup jetzt liegt: ", "Goes where PS5 Cleanup is now: "), upd_ort_name())); fj_s(x, "ortn", upd_ort_kurz()); }   /* ortn: Nachtprüfung 16.11.2026 - kurze Zeile wie am Fernseher */
}
/* Update-Fenster (upd_dialog11) */
static void fd_update(cJSON *t)
{
    cJSON *x = cJSON_AddObjectToObject(t, "upd");
    char un[32]; upd_holen(un, sizeof un);
    int st = __atomic_load_n(&UPD.stand, __ATOMIC_ACQUIRE);
    fj_n(x, "st", st); fj_n(x, "f", UPD.fokus); fj_s(x, "un", un); fj_s(x, "alt", VERSION_NUMMER);
    fj_s(x, "ort", VERB(fa, upd_ort_name(), T(" – dort, wo PS5 Cleanup jetzt liegt", " – where PS5 Cleanup is now")));
    fj_b(x, "ab", upd_alte_elf(fa)[0] != 0);
    fj_b(x, "start", upd_neu_startbar());   /* NEU 1.6: der linke Knopf heißt dann "Neue Version starten" */   /* NEU 1.3: alte Programmdatei eindeutig bekannt - nur dann "Ja, ersetzen" */
    if (st == 2) { fj_s(x, "ziel", UPD.ziel); fj_s(x, "datei", UPD.datei); fj_b(x, "da", UPD.schon_da); fj_s(x, "ai", UPD.altinfo); fj_s(x, "ft", upd_fertig_text()); }   /* NEU 1.8: "ft" = fertiger Text (upd_fertig_text) */
    if (st == 3) fj_s(x, "grund", UPD.grund);
}
/* Rückmeldung (schirm_rueckmeldung) */
static void fd_rm(cJSON *t)
{
    cJSON *x = cJSON_AddObjectToObject(t, "rm");
    rueckmeldung r = rueckmeldung_daten();
    bool komplett = K->KOMPLETT_LAUF, neustart = rm_neustart(); (void)komplett;
    if (RM.nach == 3 || RM.nach == 4) komplett = false;   /* NEU 2.0 (wie app.c) */
    int netz = __atomic_load_n(&RM.netz, __ATOMIC_ACQUIRE), sd = __atomic_load_n(&RM.senden, __ATOMIC_ACQUIRE);
    bool offline = RM.offline || netz == 2, geloescht = r.s == 2;
    fj_n(x, "aktion", RM.aktion); fj_n(x, "f", RM.fokus); fj_n(x, "w", RM.wertung); fj_roh(x, "text", RM.text);
    fj_n(x, "gr", RM.grund); fj_n(x, "gf", RM.gfokus);   /* NEU 1.3: Grund bei "Nein" */
    { cJSON *gn = cJSON_AddArrayToObject(x, "gn"); for (int i = 1; i <= 4; i++) cJSON_AddItemToArray(gn, cJSON_CreateString(rm_grund_name(i))); }
    fj_n(x, "netz", netz); fj_n(x, "sd", sd); fj_b(x, "offline", offline); fj_b(x, "neustart", neustart);
    if (rm_chip()) fj_s(x, "chip", rm_chip());   /* NEU 2.0: auch nach Sichern / Zurückholen */
    fj_s(x, "nt", netz == 0 ? T("Internet wird geprüft …", "Checking internet …") : offline && netz == 1 ? T("Senden ging nicht", "Sending failed") : netz == 1 ? T("Internet verbunden", "Internet connected") : T("Kein Internet", "No internet"));
    const char *aktt = RM.aktion == 0 ? T("zurück", "back") : neustart ? T("neu starten", "restart") : T("beenden", "quit");
    fj_s(x, "aktt", aktt);
    const char *si_t = NULL, *si_s = NULL, *si_j = NULL, *si_e = NULL, *si_fk = NULL, *si_fv = NULL;
    bool si = rm_si_texte(&si_t, &si_s, &si_j, &si_e, &si_fk, &si_fv);   /* NEU 2.0: nach Sichern / Zurückholen (wie app.c) */
    if (si) { geloescht = false; komplett = false; }
    bool kp = geloescht && komplett;
    if (!offline) {
        fj_s(x, "titel", si ? si_t : !geloescht ? T("Wie läuft PS5 Cleanup bei dir?", "How is PS5 Cleanup doing for you?") : komplett ? T("Ist die PS5 jetzt sauber?", "Is the PS5 clean now?") : T("Hat alles geklappt?", "Did everything work?"));
        const char *sz = si ? si_s : !geloescht ? T("Bis jetzt wurde nichts gelöscht.", "Nothing has been deleted so far.") : komplett ? VERB(fa, T("Du hast die interne SSD", "You cleaned the internal SSD"), A.leeren_m2 ? T(" und die M.2-SSD", " and the M.2 SSD") : "", T(" komplett bereinigt.", " completely."))
                                  : rm_satz_selbst(&r);
        fj_s(x, "satz", VERB(fa, sz, T(" Deine Rückmeldung zeigt, wie PS5 Cleanup auf anderen Konsolen läuft – auch wenn alles gut ging.", " Your feedback shows how PS5 Cleanup runs on other consoles – even if everything went well.")));
        fj_s(x, "ja", kp ? T("Ja, alles sauber", "Yes, all clean") : T("Ja, alles gut", "Yes, all good"));
        fj_s(x, "ja2", si ? si_j : kp ? T("Auf den gewählten Laufwerken ist alles weg", "Everything on the chosen drives is gone") : T("Alles Ausgewählte ist weg", "Everything selected is gone"));
        fj_s(x, "nein", kp ? T("Nein, etwas ist noch da", "No, something is still there") : T("Nein, etwas hat nicht geklappt", "No, something did not work"));
        fj_s(x, "hw", RM.aktion == 0 ? (RM.nach ? T("Danach geht es zurück zur Startseite.", "Afterwards you return to the start page.") : T("Danach geht es zurück zum Ergebnis.", "Afterwards you return to the result."))
                      : neustart ? T("Du hast „Neu starten“ gewählt – die PS5 startet danach neu, mit oder ohne Rückmeldung.", "You chose \"Restart\" – the PS5 restarts afterwards, with or without feedback.")
                                 : T("Du hast „Beenden“ gewählt – PS5 Cleanup beendet sich danach, mit oder ohne Rückmeldung.", "You chose \"Quit\" – PS5 Cleanup quits afterwards, with or without feedback."));
    } else {
        fj_s(x, "titel", T("Rückmeldung per Handy", "Feedback via phone"));
        fj_s(x, "satz", RM.offline && netz == 1 ? T("Direkt senden hat gerade nicht geklappt. Deine Rückmeldung geht trotzdem – über dein Handy.", "Sending directly did not work just now. Your feedback still works – via your phone.")
                                                : T("Die PS5 ist gerade nicht mit dem Internet verbunden. Deine Rückmeldung geht trotzdem – über dein Handy.", "The PS5 is not connected to the internet right now. Your feedback still works – via your phone."));
        fj_s(x, "link", rueckmeldung_link(fa, &r));
        {   /* derselbe QR-Code wie am Fernseher (rueckmeldung_qr): Zeilen aus 0/1 */
            int qn = rueckmeldung_qr(&r);
            if (qn > 0) { char *q = a_hole(fa, (size_t)qn * (size_t)(qn + 1) + 1); size_t p = 0;
                for (int j = 0; j < qn; j++) { for (int i = 0; i < qn; i++) q[p++] = qrcodegen_getModule(qr_bild, i, j) ? '1' : '0'; q[p++] = j + 1 < qn ? '/' : 0; }
                fj_s(x, "qr", q); }
        }
        fj_s(x, "knopf", RM.aktion == 0 ? T("Zurück", "Back") : neustart ? T("Neu starten", "Restart") : T("Beenden", "Quit"));
        fj_s(x, "qr_hw", neustart ? T("Das Protokoll ist zu groß für den Code – es bleibt auf dem USB-Laufwerk. Freiwillig – du kannst auch einfach neu starten.", "The log is too big for the code – it stays on the USB drive. Optional – you can simply restart.") : T("Das Protokoll ist zu groß für den Code – es bleibt auf dem USB-Laufwerk. Freiwillig – du kannst auch einfach weitermachen.", "The log is too big for the code – it stays on the USB drive. Optional – you can simply carry on."));
    }
    cJSON *kv = cJSON_AddArrayToObject(x, "kv");
    const char *reihe = kern_modell_name(K, "PS5");
    fj_paar(kv, T("Konsole", "Console"), rm_konsole_text(reihe, r.modell));
    fj_paar(kv, "Firmware", VERB(fa, r.fw[0] ? r.fw : T("unbekannt", "unknown"), r.sl[0] ? T(" · Sprache ", " · language ") : "", r.sl));   /* NEU 1.4: Systemsprache */
    fj_paar(kv, "PS5 Cleanup", VERB(fa, "Version ", VERSION_NUMMER, " · ", rm_bt_text(r.bt[0])));   /* NEU 1.4: Bedienung */
    fj_paar(kv, T("Art", "Type"), rm_art_text(komplett));
    if (komplett) fj_paar(kv, T("Laufwerke", "Drives"), VERB(fa, T("Interne SSD", "Internal SSD"), A.leeren_m2 ? ", M.2-SSD" : "", A.leeren_usb ? T(", erweiterter Speicher", ", extended storage") : ""));
    if (si) { fj_paar(kv, T("Ergebnis", "Result"), si_e); if (si_fk) fj_paar(kv, si_fk, si_fv); }   /* NEU 2.0 */
    else {
        fj_paar(kv, T("Ergebnis", "Result"), a_fmt(fa, T("%d gelöscht · %d Fehler", "%d deleted · %d errors"), rm_geloescht(&r), r.f));
        fj_paar(kv, T("Freigeräumt", "Freed"), groesse_von(fa, A.rm_frei.Bytes, A.rm_frei.Gekappt));
    }
    fj_paar(kv, T("Nachschauen", "Scan"), dauer_text(r.t));   /* 1.3: Dauer des Nachschauens (wie app.c) */
    if (!offline) fj_paar(kv, T("Protokoll", "Log"), VERB(fa, T("mit Spiel-/App-Namen · ", "with game/app names · "), kern_groesse_text(fa, (long long)RM.prot_bytes)));
    if (!offline) fj_paar(kv, T("Deine Antwort", "Your answer"), RM.wertung ? (RM.grund ? VERB(fa, T("Nein · ", "No · "), rm_grund_name(RM.grund)) : kp ? T("Nein, etwas ist noch da", "No, something is still there") : T("Nein, etwas hat nicht geklappt", "No, something did not work")) : (kp ? T("Ja, alles sauber", "Yes, all clean") : T("Ja, alles gut", "Yes, all good")));
    if (!offline && RM.text[0]) fj_paar(kv, T("Dein Text", "Your note"), text_geschwaerzt(fa, RM.text));   /* Codex-Prüfung 359: wie gesendet */
    if (!offline && r.hg[0]) fj_paar(kv, T("Im Hintergrund", "In background"), r_r(fa, r.hg, ",", ", "));   /* NEU 1.3 (wie app.c) */
    if (sd) {
        fj_s(x, "s1", sd == 2 ? rm_gesendet_text() : sd == 3 ? T("Senden hat nicht geklappt", "Sending did not work") : T("Wird gesendet …", "Sending …"));
        fj_s(x, "s2", sd == 2 ? (RM.aktion == 2 || neustart ? T("Die PS5 startet in 3 Sekunden neu …", "The PS5 restarts in 3 seconds …") : RM.aktion == 1 ? T("PS5 Cleanup beendet sich gleich …", "PS5 Cleanup quits in a moment …") : T("Gleich geht es zurück.", "Returning in a moment."))
                       : sd == 3 ? T("Kein Problem – gleich erscheint der QR-Code fürs Handy.", "No problem – the QR code for your phone appears in a moment.") : T("Bitte kurz warten.", "Please wait a moment."));
    }
}
/* Speicher danach (speicher_danach11): je Laufwerk Name, gesamt, frei danach, was frei wird */
static void fd_speicher_danach(cJSON *x, const long long *weg)
{
    speicher11 sp = speicher11_holen();
    cJSON *a = cJSON_AddArrayToObject(x, "sd");
    for (int o = 0; o < 4; o++) if (sp.da[o] && (o == 0 || weg[o] > 0)) {
        long long ges = sp.ges[o], jetzt = sp.frei[o] < ges ? sp.frei[o] : ges, frei = sp.frei[o] + weg[o]; if (frei > ges) frei = ges;
        cJSON *z = cJSON_CreateObject(); fj_s(z, "n", ort_name11(o, sp.usb_n)); fj_s(z, "frei", speicher_frei_text(jetzt, frei));   /* PS5-Test 17:58: jetzt → danach */
        if (weg[o] > 0) fj_s(z, "plus", VERB(fa, " · +", kern_groesse_text(fa, weg[o])));
        fj_n(z, "belegt", ges > 0 ? (double)(ges - frei) / (double)ges : 0); fj_n(z, "weg", ges > 0 ? (double)weg[o] / (double)ges : 0);
        cJSON_AddItemToArray(a, z);
    }
}
/* Alles bereinigen (schirm_komplett11) */
static void fd_komplett(cJSON *t)
{
    komplett_vorbereiten();
    cJSON *x = cJSON_AddObjectToObject(t, "kb");
    speicher11 sp = speicher11_holen();
    int orte[3] = { ORT_INTERN, ORT_M2, ORT_ERW };
    long long frei_ges = 0; int anz_ges = 0; const char *wo = T("Interne SSD", "Internal SSD");
    long long weg[4] = { 0, 0, 0, 0 };
    cJSON *ol = cJSON_AddArrayToObject(x, "orte");
    for (int i = 0; i < 3; i++) {
        int o = orte[i]; if (o != ORT_INTERN && !KB.da[o]) continue;
        int an_n = 0, sp_n = 0; long long b = o == ORT_INTERN ? komplett_bytes_wahl(o, &an_n, &sp_n) : komplett_bytes(o, &an_n, &sp_n);   /* 1.3: wie app.c */
        bool an = o == ORT_INTERN || KB.leeren[o];
        if (an) { int wn = 0; long long wb = komplett_bytes_wahl(o, &wn, NULL); frei_ges += wb; anz_ges += wn; weg[o] = wb; if (o != ORT_INTERN) wo = VERB(fa, wo, T(" und ", " and "), ort_name11(o, sp.usb_n)); }   /* 1.1: wie am Fernseher */
        cJSON *z = cJSON_CreateObject(); fj_s(z, "n", ort_name11(o, sp.usb_n)); fj_b(z, "fest", o == ORT_INTERN); fj_b(z, "an", an);
        fj_s(z, "u", komplett_unter(o, an_n, sp_n, b));   /* 1.1: wie am Fernseher (mit den Spielen) */
        cJSON_AddItemToArray(ol, z);
    }
    fj_n(x, "f", KB.fokus); fj_s(x, "warn", komplett_warnung());   /* 1.1 */
    fj_s(x, "frei", VERB(fa, kv_voll ? T("etwa ", "about ") : T("mindestens ", "at least "), kern_groesse_text(fa, frei_ges)));
    fj_s(x, "wo", VERB(fa, wo, " · ", a_fmt(fa, "%d", anz_ges), EINTRAEGE(anz_ges)));
    const char *jn = kopf_jb_name();
    fj_s(x, "bleibt", VERB(fa, T("Laufwerks-Kopplung, Lizenzen und Konten, Systemsoftware", "Disc drive pairing, licenses and accounts, system software"),
                       jn ? VERB(fa, T(", Jailbreak ", ", jailbreak "), jn) : "", T(", der Bereich Jailbreak und alles auf dem USB-Laufwerk.", ", the jailbreak area and everything on the USB drive.")));
    pthread_mutex_lock(&G.m); char ein[64]; snprintf(ein, sizeof ein, "%s", G.eingabe); pthread_mutex_unlock(&G.m);
    fj_roh(x, "eingabe", ein); fj_b(x, "passt", eingabe_passt()); fj_s(x, "wort", T("LÖSCHEN", "DELETE"));
    fd_speicher_danach(x, weg);
}
/* Bestätigen (schirm_bestaetigen): nach Bereichen wie am Fernseher, was bleibt, Speicher danach */
static void fd_best(cJSON *t)
{
    cJSON *x = cJSON_AddObjectToObject(t, "best");
    static const int KO[8] = { 1, 6, 2, 3, 4, 5, 7, 0 };
    int nmax = 0; for (int i = 0; i < K->Funde.n; i++) if (((eintrag *)K->Funde.e[i])->Wahl) nmax++;
    b_zeile *gz[8]; int gn[8] = { 0 }; long long weg[4] = { 0, 0, 0, 0 }; bool jb_gew = false, jb_da = false;
    for (int g = 0; g < 8; g++) gz[g] = a_hole(fa, sizeof(b_zeile) * (size_t)(nmax + 1));
    for (int i = 0; i < K->Funde.n; i++) {
        eintrag *f = K->Funde.e[i]; if (f->Jailbreak) jb_da = true;
        if (!f->Wahl || f->Gesperrt) continue;
        if (f->Jailbreak) jb_gew = true;
        int g = 7; for (int j = 0; j < 8; j++) if (KO[j] == f->Kat) g = j;
        groesse *gr = kern_eintrag_groesse_in(K, fa, f, true);
        gz[g][gn[g]++] = (b_zeile){ f, gr ? gr->Bytes : -1, gr != NULL, gr ? gr->Gekappt : false };
        if (gr) weg_zurechnen(weg, f, gr->Bytes);   /* 1.8: App-Datenspeicher intern (Prüfung 665) */
    }
    fj_s(x, "titel", tippen_aktiv() ? T("Alles wird gelöscht", "Everything will be deleted") : T("Das wird gelöscht", "This will be deleted"));
    if (A.GROSS.Bytes > 0) fj_s(x, "gt", groesse_von(fa, A.GROSS.Bytes, A.GROSS.Gekappt));
    cJSON *ga = cJSON_AddArrayToObject(x, "g");
    for (int g = 0; g < 8; g++) {
        if (!gn[g]) continue;
        qsort(gz[g], (size_t)gn[g], sizeof(b_zeile), b_vergleich);
        cJSON *y = cJSON_CreateObject(); fj_n(y, "k", KO[g]); fj_s(y, "n", gross11(kern_kat_name(KO[g]))); fj_n(y, "anz", gn[g]);
        cJSON *e = cJSON_AddArrayToObject(y, "e");
        for (int j = 0; j < gn[g] && j < 60; j++) {
            eintrag *f = gz[g][j].f; char nm[160], ws[200]; name_und_teil(fa, f, nm, sizeof nm, ws, sizeof ws);   /* F-074 */
            cJSON *z = cJSON_CreateObject(); fj_s(z, "n", nm); fj_s(z, "u", ws[0] ? VERB(fa, ws, " · ", schild_text(f, f->Kat)) : schild_text(f, f->Kat));
            if (kern_ampel(f) == AMPEL_ROT) fj_b(z, "rot", true);
            if (gz[g][j].da) fj_s(z, "g", groesse_von(fa, gz[g][j].b, gz[g][j].gek));
            const char *bid = bild_kennung(f); if (bid && strlen(bid) < 16) fj_s(z, "i", bid);
            fj_n(z, "k", f->Kat); cJSON_AddItemToArray(e, z);
        }
        cJSON_AddItemToArray(ga, y);
    }
    cJSON *bl = cJSON_AddArrayToObject(x, "bleibt");
    cJSON_AddItemToArray(bl, cJSON_CreateString(T("Laufwerks-Kopplung", "Disc drive pairing"))); cJSON_AddItemToArray(bl, cJSON_CreateString(T("Lizenzen und Konten", "Licenses and accounts")));
    cJSON_AddItemToArray(bl, cJSON_CreateString(T("Systemsoftware", "System software")));
    if (jb_da && !jb_gew) { const char *jn = kopf_jb_name(); cJSON_AddItemToArray(bl, cJSON_CreateString(jn && jn[0] ? VERB(fa, T("Jailbreak", "Jailbreak"), " ", jn) : T("Jailbreak", "Jailbreak"))); }
    cJSON_AddItemToArray(bl, cJSON_CreateString(T("Alles nicht Angehakte", "Everything not ticked")));
    fd_speicher_danach(x, weg);
    if (tippen_aktiv()) { fj_b(x, "tippen", true); fj_b(x, "tast", tastatur_offen); pthread_mutex_lock(&G.m); fj_roh(x, "eingabe", G.eingabe); pthread_mutex_unlock(&G.m); fj_b(x, "passt", eingabe_passt()); }
}
/* Fertig (schirm_fertig): die Hinweise unter dem Ergebnis */
static void fd_fertig(cJSON *t)
{
    cJSON *x = cJSON_AddObjectToObject(t, "fertig");
    pthread_mutex_lock(&G.m); const char *kopf = a_kopie(fa, G.f_kopf ? G.f_kopf : ""), *sm = a_kopie(fa, G.f_sm ? G.f_sm : ""); pthread_mutex_unlock(&G.m);
    bool fehler = fertig_fehler();
    const char *wo = protokoll_wo(), *rt = kern_rest_text(K, fa);
    cJSON *h = cJSON_AddArrayToObject(x, "hw");
    #define HW(t_, c_, s_) do { cJSON *z_ = cJSON_CreateObject(); fj_s(z_, "t", t_); fj_s(z_, "c", c_); fj_s(z_, "s", s_); cJSON_AddItemToArray(h, z_); } while (0)
    if (__atomic_load_n(&prot_schreibfehler, __ATOMIC_ACQUIRE)) HW(T("Das Protokoll konnte nicht vollständig gespeichert werden (Speicher voll oder USB-Laufwerk entfernt). Vollständig siehst du es mit der Options-Taste.", "The log could not be saved completely (storage full or USB drive removed). View it in full with the Options button."), "y", "INFO");   /* Prüfung 627 */
    else HW(wo[0] ? VERB(fa, T("Das Protokoll liegt ", "The log is "), wo, ".") : T("Das Protokoll siehst du mit der Options-Taste.", "View the log with the Options button."), "d", "INFO");
    { const char *nl = strchr(kopf, '\n'); if (nl && nl[1]) HW(nl + 1, "d", "INFO"); }
    if (sm[0]) HW(sm, "y", "INFO");
    if (rt[0]) HW(rt, fehler ? "y" : "d", fehler ? "WARNUNG" : "INFO");
    #undef HW
    fj_b(x, "pflicht", neustart_pflicht);
    {   /* NEU 1.3: die TV-App zeichnet die Seite selbst - Überschrift und Ergebnis je Eintrag wie schirm_fertig (nicht Erledigte zuerst) */
        fj_b(x, "fehler", fehler); fj_b(x, "sim", K->simulation); fj_b(x, "deinst", auftrag_jetzt == AUF_DEINST);   /* NEU 1.4 */ fj_s(x, "gt", groesse_von(fa, A.rm_frei.Bytes, A.rm_frei.Gekappt));
        cJSON *e = cJSON_AddArrayToObject(x, "e"); int nf = 0, n = 0;
        pthread_mutex_lock(&erg_m);
        int *ix = erg_folge(fa);   /* NEU 1.4: nicht Erledigte zuerst, dann die größten */
        for (int q = 0; q < erg_n; q++) {
            int i = ix[q];
            if (erg[i].zustand >= 2) nf++;
            if (n++ >= 30) continue;
            cJSON *z = cJSON_CreateObject(); fj_s(z, "n", erg[i].name); if (erg[i].teil[0]) fj_s(z, "t", erg[i].teil); fj_n(z, "k", erg[i].kat); fj_n(z, "z", erg[i].zustand);
            if (erg[i].hat_b) fj_s(z, "g", groesse_von(fa, erg[i].b, false));
            if (erg[i].grund[0]) fj_s(z, "gr", erg[i].grund);
            if (erg[i].bild[0]) fj_s(z, "i", erg[i].bild);   /* NEU 1.4 (PS5-Test 25.11.2026: in der App nur Buchstaben statt der Bilder) */
            if (erg[i].video) fj_b(z, "v", true);            /* NEU 2.0 (Prüfung 764 P3-1): Video ohne Vorschaubild - Abspiel-Zeichen wie in ELF und Browser */
            cJSON_AddItemToArray(e, z);
        }
        fj_n(x, "en", erg_n); fj_n(x, "nf", nf);
        pthread_mutex_unlock(&erg_m);
    }
    fj_s(x, "wieder", VERB(fa, T("PS5 neu starten und PS5 Cleanup noch einmal laufen lassen.", "Restart the PS5 and run PS5 Cleanup again."), wo[0] ? VERB(fa, T(" Das Protokoll liegt ", " The log is "), wo, ".") : ""));
}
/* Auswahl: Reiter wie am Fernseher (sicht[]) und welcher gewählt ist */
static void fd_reiter(cJSON *t)
{
    sicht_neu();
    cJSON *a = cJSON_AddArrayToObject(t, "sicht");
    for (int i = 0; i < sicht_n; i++) cJSON_AddItemToArray(a, cJSON_CreateNumber(sicht[i]));
    fj_n(t, "ber", fokus_bereich);
    int k = sicht[fokus_bereich]; rt_ordnen(); if (rt_offen >= 0) al_ordnen_titel(); else al_ordnen(k);   /* NEU 2.0 (N5) */
    fj_n(t, "mb", al_b); fj_n(t, "mt", al_mehr(al_b) ? al_t : -1);
    fd_statusleiste(t);   /* NEU 2.0 (Runde 2) */
    if (rt_offen >= 0 && rt_offen < RT.n) {   /* NEU 2.0 (N7): geöffnete Kachel = Teil-Kacheln; rb = geöffneter Teil (Raster), rtf = markierte Kachel */
        rt_teil_pruefen();
        int n = rt_teil_n(); fj_n(t, "rb", rt_block); fj_n(t, "rtf", rt_teil_fokus());
        int kk = AL.n > 0 && AL.bl[0].kopf ? AL.bl[0].kopf->Kat : 1;
        if (rt_block >= 0 && rt_block < AL.n) { const kblock *rb = &AL.bl[rt_block]; fj_s(t, "rbn", rb->name ? rb->name : ""); fj_n(t, "rbk", rt_block_kat(rt_block, kk)); fj_s(t, "rbg", rt_block_groesse(rt_block));   /* TB3 (ui_loesch 27.12.2026): ohne Gesperrtes wie die Zeile */
            fj_s(t, "rrz", rt_raster_zeile()); fj_n(t, "rgw", rt_block_gewaehlt(rt_block));   /* TB3/TB4: zweite Kopfzeile des Rasters wie am Fernseher (mit "Größen werden gezählt"), Zahl gewählt */
            rt_td bd; rt_teil_daten(rt_block, -1, rt_block_kat(rt_block, kk), &bd); fj_s(t, "rbt", bd.name ? rt_aufn_voll(rt_block, bd.name) : ""); fj_s(t, "rbz", rt_block_zahl(rt_block)); }   /* rbz: "4 Einträge" bzw. "3 Aufnahmen + Reste …" (.43 26.12.) */   /* Runde 4: Name wie im Kopf des Rasters */
        /* NEU 2.0 (ui_loesch 27.12.2026, Befund TB1, P1 - wie die Sicherungsseite top/kn/ges): vorher nur die ersten 400 Zeilen - Browser und TV-App
         * setzten Haken auf einer Zeile, die sie nicht hatten, und zählten Seiten falsch. Jetzt: rtt = Fenster der Zeilen, rtt[j] = Zeile rt0 + j,
         * rtn = alle Zeilen, rtf = echte Stelle der Markierung; bis 400 Zeilen alle (rt0 = 0), sonst ab dem Anfang der Seite der Markierung
         * (Zeilenliste: Seiten aus rt_zeilen_bauen wie am Fernseher; Raster: ps = Kacheln je Seite, rt_raster_mass). rtsi = Seite der Markierung
         * (ab 0), rtsn = Seitenzahl, rtps = Kacheln je Seite (nur Raster); "rts" = "Seite x von y" daraus (nicht mehr vom letzten Zeichnen) */
        int fo_ = rt_teil_fokus(), py0 = R11_O + 50 + 20 + 46 + 20, pph = FUSS11_Y - 20 - py0, r0 = 0, si = 0, sn = 1;
        bool ras_ = rt_block >= 0 && rt_block < AL.n && rt_block_kat(rt_block, kk) == 4;
        if (ras_) {
            int cw, ch, zl; rt_raster_mass(BREITE - R11_X - (R11_X + 500 + 24), pph, &cw, &ch, &zl);
            int ps = RTA_SP * zl; if (ps < 1) ps = 1;
            fj_n(t, "rtps", ps); si = fo_ / ps; sn = (n + ps - 1) / ps; if (sn < 1) sn = 1;
            if (n > 400) r0 = si * ps;
        } else if (n > 0) {
            rt_z *zz = a_hole(fa, sizeof(rt_z) * (size_t)(3 * n + 4)); int *zs = a_hole(fa, sizeof(int) * (size_t)n), nzz = rt_zeilen_bauen(kk, rt_liste_oh(pph), zz, &sn);
            for (int i = 0; i < n; i++) zs[i] = 0;
            for (int i = 0; i < nzz; i++) if (zz[i].art == 1 && zz[i].i >= 0 && zz[i].i < n) zs[zz[i].i] = zz[i].seite;
            si = fo_ >= 0 && fo_ < n ? zs[fo_] : 0;
            if (n > 400) { r0 = fo_ >= 0 && fo_ < n ? fo_ : 0; while (r0 > 0 && zs[r0 - 1] == si) r0--; }
        }
        fj_n(t, "rt0", r0); fj_n(t, "rtn", n); fj_n(t, "rtsi", si); fj_n(t, "rtsn", sn);
        if (sn > 1) fj_s(t, "rts", a_fmt(fa, T("Seite %d von %d", "page %d of %d"), si + 1, sn));   /* "Seite x von y" wie am Fernseher */
        cJSON *q = cJSON_AddArrayToObject(t, "rtt");
        const char **kzl = rt_kz_liste(kk);   /* NEU 2.0 (Runde 2) */
        fd_nr_t rnr; fd_nr_bauen(&rnr, fa);   /* Prüfung 748 P3-6: je Zeile ihr Eintrag ("e", Nummer in K->Funde, -1 = Reste) für den Klick "teil" */
        for (int i = r0; i < n && i < r0 + 400; i++) {
            int b = rt_block >= 0 ? rt_block : i, ti = rt_block >= 0 ? i : -1, kb = rt_block_kat(b, kk);
            rt_td d; rt_teil_daten(b, ti, kb, &d);
            cJSON *o = cJSON_CreateObject();
            fj_s(o, "n", d.name); fj_s(o, "g", d.gr); if (d.unter && d.unter[0]) fj_s(o, "u", d.unter);
            char uc[2] = { d.uc, 0 }; fj_s(o, "c", uc); fj_n(o, "k", kb); fj_n(o, "z", d.z); fj_n(o, "a", d.art);
            fj_n(o, "e", fd_nr(&rnr, ti >= 0 ? (const eintrag *)AL.bl[b].teile.e[ti] : AL.bl[b].kopf));
            if (d.gesp) fj_b(o, "x", true); if (d.jb) fj_b(o, "j", true); if (d.auf) fj_b(o, "o", true); if (d.sl) fj_b(o, "sl", true); if (d.kl) fj_n(o, "kl", d.kl); if (d.ne) fj_b(o, "ne", true);   /* ne: nur aufklappen (.43 26.12.) */
            if (ti < 0 && rt_sich_eigen(b)) fj_b(o, "rh", true);   /* E-2912-08: ✕ führt zum Zurückholen */
            if (d.zb) fj_b(o, "zb", true);   /* NEU 2.0 (22:43): Zeile mit dem Bild ihres Spiels ("i") - Weiteres -> Spielstände/Trophäen */
            if (d.art == 2 && d.bild && d.bild->AufnBild) { char id[24]; snprintf(id, sizeof id, "AUB%s", d.bild->AufnBild + 3); fj_s(o, "i", id); }
            else if (d.art == 0 && d.bild && d.bild != &RESTE_ZEILE) { const char *bid = bild_kennung(d.bild); if (bid && strlen(bid) < 16) fj_s(o, "i", bid); }
            /* NEU 2.0 (Runde 2, Spez Zeilenliste): Bereich der Zeile (Überschrift), Größe ohne Ort, Kennung bei gleichen Namen, Bilderstreifen */
            if (ti >= 0) { const eintrag *fv = AL.bl[b].teile.e[ti]; if (fv->AufnVideo) fj_b(o, "v", true); if (fv->AufnRest) fj_b(o, "rs", true); }   /* rs: Reste ohne Aufnahme (Raster-Zeichen, .43 26.12.) */   /* Runde 4 (TV-App): "▶ Video" im Raster */
            int gp = rt_ueber(b, kk); fj_n(o, "grp", gp); fj_s(o, "grpn", rt_gruppe_name(gp));
            fj_s(o, "sz", rt_zeile_groesse(b, ti)); if (kzl[i]) fj_s(o, "kz", kzl[i]);
            if (!ras_) { const char *zo = rt_zeile_ort(b, ti); if (zo && zo[0]) fj_s(o, "ort", zo); }   /* F7/E6 (ui_loesch 27.12.2026): Ort jeder Zeile wie 1.9 - fehlt bei Reste und im Raster */
            /* NEU 2.0 (Vorlage "Kachel geöffnet", 26./27.12.2026): "za" = Art der Zeile (0 sonst, 1 Spiel/App, 2 Zusatzinhalte, 3 jeder andere
             * Teil, 4 eigene Aufnahmen, 5 Trophäen-Aufnahmen, 6 Kopf der Installationsdateien, 7 Untergruppe); "kl" = Klappstand (1 zu, 2 auf, 3 eingerückter
             * Teil unter einem aufgeklappten Kopf); "sl" = Schloss statt Kästchen; "aufb" (Bilderstreifen) steht jetzt
             * nur an der LETZTEN Aufnahmen-Zeile (Reste und Unfertiges folgen ohne) und enthält die Bilder der markierten Aufnahmen-Zeile (sonst aller, E-2712-22); "x" (gesperrt) fehlt bei Teilen, die
             * gesperrt sind, aber mitgehen (Zusatzinhalte mit dem Spiel) - dort zeigt "z" den Haken */
            { int za = ti < 0 ? al_zeilenart(b) : 0; if (za) fj_n(o, "za", za); }
            if (rt_streifen_hier(i, kk)) {
                cJSON *sb = cJSON_AddArrayToObject(o, "aufb"); const eintrag *bi[12]; int nbi = rt_streifen_bilder(kk, bi, 12);
                for (int j = 0, m = 0; j < nbi && m < 8; j++) {
                    const eintrag *e = bi[j]; if (!e->AufnBild || strncmp(e->AufnBild, "AUF", 3)) continue;
                    char id[24]; snprintf(id, sizeof id, "AUB%s", e->AufnBild + 3); cJSON_AddItemToArray(sb, cJSON_CreateString(id)); m++;
                }
            }
            cJSON_AddItemToArray(q, o);
        }
    }
    kasten_d d; memset(&d, 0, sizeof d);
    rt_ordnen();
    if (rt_offen < 0) rt_kasten_daten(&d);   /* NEU 2.0 (N5): Kachel markiert - ihr Kasten */
    else {
        al_ordnen_titel(); eintrag *mk = al_markiert(); al_kasten_daten(520, mk && mk->Kat > 0 ? mk->Kat : k, &d);
        /* LS6 (ui_loesch 27.12.2026): der Ampel-Satz steht nicht mehr im Text, sondern als Statuskasten unten (kasten.st/st_art, wie 1.9) */
    }
    cJSON *x = cJSON_AddObjectToObject(t, "kasten");
    fj_s(x, "t", d.titel ? d.titel : ""); fj_s(x, "u", d.unter ? d.unter : ""); fj_n(x, "k", d.k);
    if (d.bild && d.bild != &RESTE_ZEILE) { const char *bid = bild_kennung(d.bild); if (bid && strlen(bid) < 16) fj_s(x, "i", bid); fj_b(x, "mitbild", true); }
    cJSON *ab = cJSON_AddArrayToObject(x, "abs");
    for (int i = 0; i < d.n; i++) {
        const k_absatz *q = &d.ab[i]; if (!q->text || !q->text[0]) continue;
        cJSON *z = cJSON_CreateObject();
        if (q->frage) fj_s(z, "f", gross11(q->frage));
        fj_s(z, "t", q->text);
        fj_s(z, "c", q->farbe == N_ROT ? "r" : q->farbe == N_GRUEN ? "g" : q->farbe == N_GELB || q->farbe == N_ORANGE ? "y" : q->farbe == N_GRAU || q->farbe == N_GRAU2 ? "d" : "t");
        if (q->sym) fj_s(z, "sym", q->sym == SYM_JAILBREAK ? "JAILBREAK" : q->sym == SYM_WARNUNG ? "WARNUNG" : q->sym == SYM_SCHLOSS ? "SCHLOSS" : q->sym == SYM_HAKEN ? "HAKEN" : q->sym == SYM_NEU ? "NEU" : "INFO");   /* HAKEN/NEU: NEU 2.0 (Ampel-Satz) */
        fj_n(z, "fc", (double)q->farbe);   /* NEU 1.3: genaue Farbe für die TV-App ("c" fasst Gelb und Orange zusammen) */
        cJSON_AddItemToArray(ab, z);
    }
    fj_n(x, "st_art", d.st_art); if (d.st) fj_s(x, "st", d.st);
    if (rt_offen >= 0 && rt_offen < RT.n) {   /* NEU 2.0 (Runde 2): Kopf der Liste und Info-Karte links (rt_info_karte); der Text darunter ist "kasten" */
        int kk = AL.n > 0 && AL.bl[0].kopf ? AL.bl[0].kopf->Kat : 1; const ktitel *tt = &RT.t[rt_offen];
        bool ras = rt_block >= 0 && rt_block < AL.n && rt_block_kat(rt_block, kk) == 4;
        fj_s(t, "rkopf", rt_liste_kopf(kk)); fj_b(t, "rtu", rt_block < 0 && tt->reiter != REITER_WEITERES); fj_b(t, "rras", ras);
        cJSON *ik = cJSON_AddObjectToObject(t, "info");
        fj_s(ik, "n", tt->name ? tt->name : ""); fj_s(ik, "gi", rt_info_gi(tt));
        /* NEU 2.0 (Vorlage 26.12.2026): "sum" = "152,3 GB zusammen" (ohne Gesperrtes, nicht installiert: " · nicht installiert"), "auf" = Aufteilung
         * je Bereich, "ort" = Speicherort(e), Kasten unten: "alz" (-1 nichts Freies, 0/1/2 wie ein Haken), "alt" Titel, "alu" Text; "gew" (oben in t)
         * = Fußleiste "Gewählt: …" dieser Kachel */
        fj_s(ik, "sum", rt_zusammen(tt, rt_offen)); fj_s(ik, "auf", rt_aufteilung(tt));
        { const char *ort = rt_ort_text(tt); if (ort && ort[0]) fj_s(ik, "ort", ort); }
        fj_n(ik, "alz", rt_alles_zustand(tt)); fj_s(ik, "alt", rt_alles_titel(tt)); fj_s(ik, "alu", rt_alles_unter(tt));
        fj_s(t, "gew", rt_gewaehlt_text());
        const char *hk = rt_herkunft(tt); if (hk) fj_s(ik, "rth", hk);
        const char *kn = rt_kennungen(tt); if (kn[0]) fj_s(ik, "rtk", kn);
        const eintrag *be = rt_info_ersatz(tt); const char *bid = be ? bild_kennung(be) : NULL;   /* F-058 */
        if (bid && bid[0] && strlen(bid) < 16) fj_s(ik, "i", bid);           /* quadratisches Kachelbild (/bild) */
        if (be) fj_b(ik, "ib", true);                                          /* es gibt einen Eintrag fürs Bild (sonst Bereichssymbol) */
        if (ist_kennung11(bid)) fj_s(ik, "pk", bid);                           /* breites Startbildschirm-Bild über /hgbild?id= (pic0) */
        eintrag *mk = al_markiert();
        if (ras) {
            fj_s(ik, "an", rt_markiert_name(kk)); fj_s(ik, "au", rt_info_au(&d, mk));
            if (mk && mk->AufnBild && !strncmp(mk->AufnBild, "AUF", 3)) { char id[24]; snprintf(id, sizeof id, "AUB%s", mk->AufnBild + 3); fj_s(ik, "ai", id); }
        } else {
            const char *zn = rt_info_zn(kk, &d); if (zn) fj_s(ik, "zn", zn);
            /* NEU 2.0 (Auftrag ui19 Nr. 3/7): Bild der markierten Zeile, wenn sie eins hat (rt_info_bild; "zpk" = breites Bild über /hgbild),
             * und "zo" = Größe · Ort der markierten Zeile (rt_info_ort) */
            const eintrag *zb = rt_info_bild(&d); const char *zid = zb ? bild_kennung(zb) : NULL;
            if (zid && zid[0] && strlen(zid) < 16) { fj_s(ik, "zi", zid); if (ist_kennung11(zid)) fj_s(ik, "zpk", zid); }
            const char *zo = rt_info_ort(kk); if (zo && zo[0]) fj_s(ik, "zo", zo);
        }
    }
    fj_s(t, "sort", sortierung == SORT_AZ ? "az" : "gr");
    fj_b(t, "ordner", ordner_zeigen);
    /* NEU 2.0 (N5): Kacheln - Reiter, markierte Kachel (id), geöffnete Kachel (id, "" = keine) */
    rt_ordnen();
    fj_n(t, "rr", rt_reiter); fj_s(t, "rf", RT.n > 0 && rt_fokus < RT.n ? RT.t[rt_fokus].id : ""); fj_s(t, "ro", rt_offen >= 0 && rt_offen < RT.n ? RT.t[rt_offen].id : "");
}
/* NEU 1.3 (Hintergrundbetrieb): was die TV-App für "Einen Moment" (schirm_arbeit) und "Wird gelöscht" (schirm_loeschen) braucht */
static void fd_arbeit_tv(cJSON *t)
{
    cJSON *x = cJSON_AddObjectToObject(t, "ar");
    pthread_mutex_lock(&G.m);
    fj_s(x, "st", G.stand); fj_n(x, "p", G.prozent); fj_b(x, "unb", G.unbestimmt);
    cJSON *lg = cJSON_AddArrayToObject(x, "log");
    for (int i = G.log_n - 40 < 0 ? 0 : G.log_n - 40; i < G.log_n; i++) cJSON_AddItemToArray(lg, cJSON_CreateString(G.log[i]));
    pthread_mutex_unlock(&G.m);
    fj_n(x, "ms", arbeit_seit ? (double)(SDL_GetTicks() - arbeit_seit) : -1);
    fj_b(x, "suchen", auftrag_jetzt == AUF_SUCHEN || nach_loeschen); fj_b(x, "nl", nach_loeschen); fj_b(x, "ab", K->abbruch); fj_b(x, "abbr", A.abbrechbar);
    fj_n(x, "si", arbeit_si());   /* NEU 1.9 (UI 19.12.) */
}
static void fd_loeschen_tv(cJSON *t)
{
    cJSON *x = cJSON_AddObjectToObject(t, "lo");
    lz_nachfuehren();
    fj_n(x, "nr", lf_jetzt.nr); fj_n(x, "n", lf_jetzt.n); fj_b(x, "sim", K->simulation);
    fj_n(x, "fr", (double)lf_jetzt.frei); fj_n(x, "fg", (double)lf_jetzt.gesamt);   /* NEU 2.0 (Effekt 3): bisher frei / zusammen */
    { const char *sw = K->simulation ? NULL : sony_warte_text(); if (sw) fj_s(x, "w", sw); }   /* NEU 1.4: wartet auf Sony */
    cJSON *zl = cJSON_AddArrayToObject(x, "z");
    for (int i = 0; i < lz_n; i++) {
        cJSON *z = cJSON_CreateObject(); fj_s(z, "n", lz[i].name); if (lz[i].teil[0]) fj_s(z, "t", lz[i].teil); fj_n(z, "z", lz[i].zustand); if (lz[i].hat_b) fj_s(z, "g", groesse_von(fa, lz[i].b, false));
        if (lz[i].haupt && lz[i].f) { fj_b(z, "h", true); fj_n(z, "k", lz[i].f->Kat); const char *bid = bild_kennung(lz[i].f); if (bid && strlen(bid) < 16) fj_s(z, "i", bid); }
        if (lz_sek(i) >= 0) fj_n(z, "s", lz_sek(i)); if (lz[i].d > 0) fj_n(z, "d", lz[i].d);   /* NEU 1.6: Laufzeit, Dateien (TV-App) */
        if (lz[i].fertig && SDL_GetTicks() - lz[i].fertig < 1000) fj_n(z, "fm", SDL_GetTicks() - lz[i].fertig);   /* NEU 2.0 (Effekt 3) */
        cJSON_AddItemToArray(zl, z);
    }
    fj_b(x, "anh", anhalten_gewuenscht && A.anhaltbar); fj_b(x, "anhalten", A.loescht && A.anhaltbar && !anhalten_gewuenscht);
}
static void fd_tv(cJSON *o)
{
    cJSON *t = cJSON_AddObjectToObject(o, "tv");
    bool dialog; const char *s = fd_schirm(&dialog);
    fj_s(t, "s", s); fj_b(t, "dialog", dialog); fj_s(o, "vnr", VERSION_NUMMER); fj_s(o, "bau", __DATE__ " " __TIME__);   /* NEU 1.5: eine neu geladene ELF erkennt daran einen anderen Bau */ fj_b(t, "opt", optionen_offen && !G.beschaeftigt && G.art == D_KEINER);
    fj_b(t, "prot", protokoll_offen); fj_n(t, "df", dlg_fokus); fj_b(t, "upd_offen", UPD.offen && optionen_offen);
    fj_n(t, "psc", prot_scroll);   /* NEU 1.3: TV-App - Bildlauf der Protokoll-Ansicht */
    if (fern_info_offen && fern_an()) {   /* NEU 1.3: TV-App - Tafel "Bedienung im Browser" (schirm_fern_info) */
        char a[64]; fern_adresse(a, sizeof a); char st[300]; int sk = fern_kontakt(st, sizeof st);
        cJSON *fi = cJSON_AddObjectToObject(t, "fi"); fj_s(fi, "a", a); fj_s(fi, "st", st); fj_n(fi, "sk", sk);
    }
    fj_b(t, "besch", G.beschaeftigt); fj_n(t, "dsc", dlg_scroll); fj_b(t, "such", auftrag_jetzt == AUF_SUCHEN);   /* NEU 1.3: TV-App (kein ○-Balken, solange gearbeitet wird) */
    /* NEU 1.3 (Hintergrundbetrieb): Halten, wie es der Hintergrund zählt - die TV-App zeichnet daraus Kreis und Balken (0 bis 1000) */
    if (kreis_seit) { Uint32 m = SDL_GetTicks() - kreis_seit; fj_n(t, "kh", m > 1000 ? 1000 : m); }
    if (x_seit) { Uint32 m = SDL_GetTicks() - x_seit; fj_n(t, "xh", m >= HALTEN_MS ? 1000 : m * 1000 / HALTEN_MS); }
    if (!strcmp(s, "start") || !strcmp(s, "suche") || !strcmp(s, "nachher")) fd_chips(t);
    if (!strcmp(s, "suche")) { fd_suche(t); fd_wusstest(t, 0); }
    if (!strcmp(s, "loeschen")) fd_wusstest(t, 1);
    if (!strcmp(s, "nachher")) fd_nachher(t);
    if (!strcmp(s, "liste")) fd_reiter(t);
    if (optionen_offen) fd_optionen(t);
    fj_b(t, "si_offen", sp_ueber()); if (sp_ueber()) fd_sicherung(t);   /* NEU 1.9; Umbau 19.12.: eine Seite mit zwei Reitern */
    if (UPD.offen) fd_update(t);
    if (RM.offen) fd_rm(t);
    if (!strcmp(s, "komplett")) fd_komplett(t);
    if (!strcmp(s, "best")) fd_best(t);
    if (!strcmp(s, "fertig")) fd_fertig(t);
    if (protokoll_offen) {   /* wo das Protokoll liegt und der Kasten "Rückmeldung (freiwillig)" - wie schirm_protokoll */
        pthread_mutex_lock(&G.m);
        const char *wo = prot_stick_f ? VERB(fa, T("Gespeichert auf dem USB-Laufwerk: ", "Saved on the USB drive: "), prot_stick_pfad)
                       : prot_f ? VERB(fa, T("Gespeichert auf der PS5: ", "Saved on the PS5: "), prot_intern_pfad, T("  ·  □ = zusätzlich auf das USB-Laufwerk", "  ·  □ = also save to the USB drive"))
#ifdef KERN_LOESCHEN
                       : T("Nur hier in der Ansicht  ·  □ = auf das USB-Laufwerk speichern", "Only in this view  ·  □ = save to the USB drive");
#else
                       : T("Nur hier in der Ansicht – die Testfassung speichert nichts", "Only in this view – the test version saves nothing");
#endif
        pthread_mutex_unlock(&G.m);
        fj_s(t, "prot_wo", prot_meldung[0] ? prot_meldung : wo); fj_b(t, "prot_gelb", prot_meldung[0] != 0);
#ifdef KERN_LOESCHEN
        fj_b(t, "prot_usb", true);
#endif
        rueckmeldung r = rueckmeldung_daten(); int qn = rueckmeldung_qr(&r);
        if (qn > 0) {
            cJSON *k = cJSON_AddObjectToObject(t, "prot_rm");
            char *q = a_hole(fa, (size_t)qn * (size_t)(qn + 1) + 1); size_t p = 0;
            for (int j = 0; j < qn; j++) { for (int i = 0; i < qn; i++) q[p++] = qrcodegen_getModule(qr_bild, i, j) ? '1' : '0'; q[p++] = j + 1 < qn ? '/' : 0; }
            fj_s(k, "qr", q);
            fj_s(k, "info", VERB(fa, T("Mit dem Handy scannen und sagen, ob es geklappt hat.\nIm Code: ", "Scan with your phone and tell us whether it worked.\nIn the code: "),
                                 rueckmeldung_werte(fa, &r), T(" – dazu Jailbreak-Einstieg, Speicher, ShadowMount, Zahlen je Bereich", " – plus jailbreak entry, storage, ShadowMount, numbers per area"),
                                 r.fe_n ? T(" und Fehlercodes", " and error codes") : "", T(". Das Handy zeigt alles vor dem Senden.", ". Your phone shows everything before sending.")));
            fj_s(k, "schutz", T("Keine Namen von Spielen oder Apps, kein Konto, keine Dateien. Gesendet wird erst mit „Senden“ am Handy.",
                                "No game or app names, no account, no files. Nothing is sent until you tap \"Send\" on your phone."));
            const char *adr = RUECKMELDUNG_ADRESSE; if (!strncmp(adr, "https://", 8)) adr += 8;
            fj_s(k, "adr", VERB(fa, T("Ohne Scannen: ", "Without scanning: "), adr));
            fj_s(k, "link", rueckmeldung_link(fa, &r));
        }
    }
    if (!strcmp(s, "arbeit") && !sp_ueber()) fd_arbeit_tv(t);   /* 1.9 (Umbau 19.12.): unter der Seite Sichern & Wiederherstellen nicht - die Laufzeit änderte die Daten 12-mal je Sekunde, die App zeichnete jedes Mal neu (Ruckeln) */
    if (!strcmp(s, "loeschen")) fd_loeschen_tv(t);
    if (!strcmp(s, "sichern")) fd_sichern_lauf(t);   /* NEU 1.9 */
    if (!strcmp(s, "loeschen")) { pthread_mutex_lock(&G.m); fj_b(t, "unb", G.unbestimmt); fj_n(t, "p", G.prozent); pthread_mutex_unlock(&G.m); }
}
