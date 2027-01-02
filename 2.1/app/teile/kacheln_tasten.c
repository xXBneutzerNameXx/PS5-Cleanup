/* Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt). PS5 Cleanup 2.1 - Teil von app/app.c: Tasten der Kachel-Auswahl (NEU 2.0, N4) - eingebunden vor sicherung_seite.c */
static void taste_optionen11(int t);   /* sicherung_seite.c */
static void taste_kacheln(int t)
{
    rt_ordnen();
    if (optionen_offen) { taste_optionen11(t); return; }
    switch (t) {
    case T_LINKS: rt_schritt(-1, 0); break;
    case T_RECHTS: rt_schritt(1, 0); break;
    case T_HOCH: rt_schritt(0, -1); break;
    case T_RUNTER: rt_schritt(0, 1); break;
    case T_L1: rt_reiter_wechsel(-1); break;
    case T_R1: rt_reiter_wechsel(1); break;
    case T_L2: case T_R2: { for (int i = 0; i < 3; i++) rt_schritt(0, t == T_R2 ? 1 : -1); break; }   /* NEU 2.0: 3 Reihen je Seite */
    case T_X: if (RT.n > 0) { rt_offen = rt_fokus; AL.k = -1; al_b = 0; al_t = -1; al_py = 0; rt_block = -1; } break;
    case T_DREIECK: if (RT.n > 0) rt_alles_reiter(); break;   /* NEU 2.0 (da_Chris86 26.12.2026 18:50): Alle an/aus - alle Kacheln des Reiters */
    case T_KREIS: AUSWAHL_OFFEN = false; optionen_offen = false; hinweis_bis = 0; break;
#ifdef NUR_LESEN
    case T_QUADRAT: kurz(T("In dieser Testversion gesperrt – es wird nur nachgeschaut.", "Locked in this test version – only looking.")); break;
#else
    case T_QUADRAT:
        if (testmodus) { kurz(testmodus_hinweis()); hinweis_dauer(6000); break; }
        /* ui_loesch 27.12.2026 (Befund LS9): in der Übersicht öffnet ✕ eine Kachel - der Hinweis sagt das (1.9: "Erst etwas auswählen (✕).") */
        if (gewaehlt_anzahl() > 0) { dlg_fokus = 0; dlg_scroll = 0; starte(AUF_AUSWAHL); } else kurz(T("Erst etwas auswählen: eine Kachel mit ✕ öffnen und anhaken – oder △ für alle.", "Select something first: open a tile with ✕ and tick – or △ for all."));
        break;
#endif
    case T_OPTIONS: optionen_offen = true; opt_fokus = 0; break;
    default: break;
    }
}
static bool rt_nur_offen(int b, int k) { if (!al_klappkopf(b)) return false; rt_td d; rt_teil_daten(b, -1, rt_block_kat(b, k), &d); return d.ne && !d.sl && !d.gesp && d.z == 0; }
/* Tasten in der geöffneten Kachel; false = nicht hier behandelt (L1/R1, □, Options, Touchpad laufen wie bisher) */
static bool rt_teile_taste(int t)
{
    rt_teil_pruefen();
    int n = rt_teil_n(), fo = rt_teil_fokus();
    /* NEU 2.0 (Spez 26.12.2026): Maße wie beim Zeichnen (schirm_liste -> rt_seite_offen) */
    int k = AL.n > 0 && AL.bl[0].kopf ? AL.bl[0].kopf->Kat : 1, y0 = R11_O + 50 + 20 + 46 + 20, ph = FUSS11_Y - 20 - y0;
    if (rt_block >= 0 && rt_block < AL.n && rt_block_kat(rt_block, k) == 4) {   /* Raster der Aufnahmen, 5 Spalten */
        int cw, ch, zl; rt_raster_mass(BREITE - R11_X - (R11_X + 500 + 24), ph, &cw, &ch, &zl);
        int ps = RTA_SP * zl;
        switch (t) {
        case T_LINKS: if (fo > 0) rt_teil_setzen(fo - 1); return true;
        case T_RECHTS: if (fo + 1 < n) rt_teil_setzen(fo + 1); return true;
        case T_HOCH: if (fo - RTA_SP >= 0) rt_teil_setzen(fo - RTA_SP); return true;
        case T_RUNTER: if (fo + RTA_SP < n) rt_teil_setzen(fo + RTA_SP); else if (fo / RTA_SP < (n - 1) / RTA_SP) rt_teil_setzen(n - 1); return true;
        case T_L2: rt_teil_setzen(fo / ps * ps - ps); return true;
        case T_R2: if (fo / ps < (n - 1) / ps) rt_teil_setzen(fo / ps * ps + ps); return true;
        default: break;
        }
    } else switch (t) {   /* Zeilenliste */
        case T_HOCH: if (fo > 0) rt_teil_setzen(fo - 1); return true;
        case T_RUNTER: if (fo + 1 < n) rt_teil_setzen(fo + 1); return true;
        /* wie 1.9 (→ "Teile wählen", ← "Zurück zum Block"): → klappt auf bzw. geht hinein, ← klappt zu */
        case T_RECHTS: if (rt_block < 0) { if (al_klapp(al_b) == 1) rt_klapp(al_b, true); else if (al_klapp(al_b) == 2) rt_teil_setzen(al_b + 1); } return true;
        case T_LINKS: if (rt_block < 0) rt_klapp(al_vater(al_b), false); return true;
        case T_L2: case T_R2: {   /* erste Zeile der vorigen bzw. nächsten Seite */
            if (n <= 0) return true;
            rt_z *z = a_hole(fa, sizeof(rt_z) * (size_t)(3 * n + 4)); int seiten = 1, nz = rt_zeilen_bauen(k, rt_liste_oh(ph), z, &seiten), fs = 0;
            for (int i = 0; i < nz; i++) if (z[i].art == 1 && z[i].i == fo) fs = z[i].seite;
            int ziel = fs + (t == T_R2 ? 1 : -1);
            if (ziel < 0) { rt_teil_setzen(0); return true; }
            for (int i = 0; i < nz; i++) if (z[i].art == 1 && z[i].seite == ziel) { rt_teil_setzen(z[i].i); break; }
            return true;
        }
        default: break;
    }
    switch (t) {
    case T_X:
        if (n <= 0) return true;
        if (rt_block >= 0) eintrag_umschalten(AL.bl[rt_block].teile.e[fo]);
        else if (rt_aufklappbar(al_b)) { rt_block = al_b; al_t = 0; al_py = 0; }
        else if (rt_nur_offen(al_b, k)) rt_klapp(al_b, al_klapp(al_b) == 1);   /* im Ganzen nicht wählbar: ✕ klappt auf, dann einzeln */
        else {   /* NEU 2.0 (Vorlage): Zeile, in der alles gesperrt ist (z. B. "Zusatzinhalte" - gehen nur mit dem Spiel) - ihr Grund statt "nur einzeln" */
            const kblock *xb = &AL.bl[al_b]; const char *g0 = NULL; bool frei = xb->teile.n <= 1 || xb->kopf == &RESTE_ZEILE;
            for (int i = 0; i < xb->teile.n && !frei; i++) { const char *g; if (!ablauf_eintrag_gesperrt(&A, xb->teile.e[i], &g)) frei = true; else if (!g0) g0 = g; }
            if (!frei && !(xb->kopf && xb->kopf->Sich)) kurz(g0 && g0[0] ? g0 : T("Nicht wählbar.", "Not selectable."));
            else rt_zeile_setzen(al_b);
        }
        return true;
    case T_DREIECK:
        if (rt_block >= 0) rt_zeile_setzen(rt_block);
        else if (rt_offen >= 0 && rt_offen < RT.n) rt_alles(&RT.t[rt_offen]);
        return true;
    case T_KREIS:
        if (rt_block >= 0) { al_b = rt_block; rt_block = -1; al_t = -1; al_py = 0; hinweis_bis = 0; return true; }
        rt_fokus = rt_offen; rt_offen = -1; AL.k = -1; al_py = 0; hinweis_bis = 0; return true;
    default: return false;
    }
}
