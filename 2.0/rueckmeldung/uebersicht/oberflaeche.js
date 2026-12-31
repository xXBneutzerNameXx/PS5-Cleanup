// PS5 Cleanup – Oberfläche der Übersicht (/uebersicht). Läuft im Browser; Daten kommen von /uebersicht.json (gleiche Anmeldung).
// Sicherheit: keine Klick-Befehle im HTML (die Seite erlaubt nur Skripte mit Einmal-Schlüssel), alle Texte aus Rückmeldungen
// gehen durch esc() - sie stammen von fremden Konsolen.
// NEU 09.12.2026 (freigegebener Entwurf, doku/RUECKMELDESEITE_NEU.md): Themen, Kennzahlen mit Balken, „Braucht dich“,
// Fehler nach Ursache, Ansicht nach Tagen (daneben „Liste wie bisher“), je Reiter 3 Kennzahlen und Karten. Alle bisherigen
// Tabellen (sortierbar, anklickbar) stehen unverändert unter „Alle Tabellen wie bisher“.
(function () {
  'use strict';
  const $ = (s) => document.querySelector(s);
  const esc = (s) => String(s ?? '').replace(/[&<>"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
  // 23.12.2026 (da_Chris86): nie aufrunden - abgerundet auf eine Nachkommastelle, 100 % nur, wenn wirklich alle; Text mit Komma
  const pct = (a, b) => (b ? Math.floor((a * 1000) / b + 1e-9) / 10 : 0);
  const pz = (x) => (Number.isInteger(x) ? String(x) : x.toFixed(1).replace('.', ','));
  const pctT = (a, b) => pz(pct(a, b));
  const zahl = (n) => Number(n || 0).toLocaleString('de-DE');
  const fmtGB = (g) => (g == null ? '–' : g >= 1 ? g.toFixed(1).replace('.', ',') + ' GB' : g * 1024 >= 1 ? Math.round(g * 1024) + ' MB' : '< 1 MB');
  const UHR = new Intl.DateTimeFormat('de-DE', { timeZone: 'Europe/Berlin', day: '2-digit', month: '2-digit', hour: '2-digit', minute: '2-digit' });
  const UHR_LANG = new Intl.DateTimeFormat('de-DE', { timeZone: 'Europe/Berlin', day: '2-digit', month: '2-digit', year: 'numeric', hour: '2-digit', minute: '2-digit' });
  // NEU (da_Chris86 26.11.2026: "ich sehe nicht die Uhrzeit"): Datum und Uhrzeit untereinander, in der Zeile nie abgeschnitten
  const TAG = new Intl.DateTimeFormat('de-DE', { timeZone: 'Europe/Berlin', weekday: 'short', day: '2-digit', month: '2-digit', year: 'numeric' });
  const TAG_KEY = new Intl.DateTimeFormat('en-CA', { timeZone: 'Europe/Berlin', year: 'numeric', month: '2-digit', day: '2-digit' });
  const NUR_UHR = new Intl.DateTimeFormat('de-DE', { timeZone: 'Europe/Berlin', hour: '2-digit', minute: '2-digit' });
  const eingang = (z) => { const d = new Date(z); return isNaN(d) ? '–' : `${TAG.format(d)} · ${NUR_UHR.format(d)} Uhr`; };
  const zeitZelle = (z) => { const d = new Date(z); return isNaN(d) ? '<span class="sm">–</span>' : `<span class="zt"><span>${esc(UHR.format(d).split(',')[0])}</span><b>${esc(NUR_UHR.format(d))} Uhr</b></span>`; };
  const tagVon = (z) => { const d = new Date(z); return isNaN(d) ? '' : TAG_KEY.format(d); };
  const isHB = (id) => /^(FAKE|PPSA9\d{4})/.test(id || '');   /* 12.12.2026: Homebrew nutzt PPSA9xxxx, nicht nur PPSA99xxx (RecompStore PPSA92000, Prospero Themes PPSA90210 …) */
  const avg = (a) => { a = a.filter((x) => x != null && !isNaN(x)); return a.length ? a.reduce((s, x) => s + x, 0) / a.length : null; };
  /* NEU 12.12.2026 (Seitenprüfung): Zeiten als Median - ein Lauf mit 4,8 Stunden (#1391) hob den Durchschnitt von 1.7 von 9,5 auf 87,8 s */
  const med = (a) => { a = a.filter((x) => x != null && !isNaN(x)).sort((x, y) => x - y); if (!a.length) return null; const m = a.length >> 1; return a.length % 2 ? a[m] : (a[m - 1] + a[m]) / 2; };
  const meldungen = (n) => `${zahl(n)} Meldung${n === 1 ? '' : 'en'}`;
  const komma = (x, d = 1) => (x == null ? '–' : x.toFixed(d).replace('.', ','));
  const LAUFW_ERKL = '„unklar" heißt: Die PS5 meldet „Entkoppeln nicht fertig". Häufigster Grund: Ein Laufwerk war gekoppelt und wurde abgesteckt, z. B. in eine andere Konsole umgesteckt. Die App fragt außerdem ohne Laufwerks-Kennung, die Antwort ist deshalb nur ungefähr.';
  const NEUESTE = typeof KARTEN.NEUESTE === 'string' ? KARTEN.NEUESTE : '';
  const SPRACHE = { en: 'Englisch', pt: 'Portugiesisch', es: 'Spanisch', de: 'Deutsch', fr: 'Französisch', ar: 'Arabisch', it: 'Italienisch', ru: 'Russisch',
    pl: 'Polnisch', th: 'Thai', nl: 'Niederländisch', 'zh-hans': 'Chinesisch (vereinfacht)', 'zh-hant': 'Chinesisch (traditionell)', tr: 'Türkisch', vi: 'Vietnamesisch',
    id: 'Indonesisch', el: 'Griechisch', cs: 'Tschechisch', ja: 'Japanisch', ko: 'Koreanisch', sv: 'Schwedisch', da: 'Dänisch', fi: 'Finnisch', no: 'Norwegisch',
    nb: 'Norwegisch', hu: 'Ungarisch', ro: 'Rumänisch', uk: 'Ukrainisch' };
  const spracheName = (c) => SPRACHE[String(c).toLowerCase()] || String(c);

  // ---------- Thema (Nacht / Grafit / Hell) und Ansicht merken - nur in diesem Browser
  const merke = (k, v) => { try { localStorage.setItem(k, v); } catch (e) { /* ohne Speicher geht es auch */ } };
  const gemerkt = (k) => { try { return localStorage.getItem(k); } catch (e) { return null; } };
  const THEMEN = ['nacht', 'grafit', 'hell'];
  function thema(t) {
    if (!THEMEN.includes(t)) t = 'nacht';
    document.documentElement.dataset.thema = t;
    document.querySelectorAll('[data-thema-wahl]').forEach((b) => { const an = b.dataset.themaWahl === t; b.classList.toggle('on', an); b.setAttribute('aria-pressed', an); });
  }
  thema(gemerkt('ps5c_thema'));
  const ANSICHTEN = ['tage', 'fw', 'ver', 'typ', 'liste'];
  let ANSICHT = ANSICHTEN.includes(gemerkt('ps5c_ansicht')) ? gemerkt('ps5c_ansicht') : 'tage';
  function ansichtKnoepfe() { document.querySelectorAll('[data-ansicht]').forEach((b) => { const an = b.dataset.ansicht === ANSICHT; b.classList.toggle('on', an); b.setAttribute('aria-pressed', an); }); }
  ansichtKnoepfe();

  let BASIS = [];
  const PROT = new Map();
  /* NEU 15.12.2026 (Seitenprüfung: gut 7 s, bis alles da ist, mit jeder Meldung mehr): ein Protokoll ändert sich nie - Protokolle und ihre
   * Auswertung bleiben in diesem Browser gespeichert (IndexedDB), geholt und ausgewertet werden nur neue. Die gespeicherte Auswertung gilt
   * nur zum selben Auswertungs-Skript (Prüfsumme seines Textes) - ändert es sich, wird einmal neu ausgewertet. Ohne Speicher wie bisher.
   * Abmelden löscht den Speicher. */
  const AUSW = new Map();
  const AUSW_KEY = (() => {
    const s = [...document.scripts].map((x) => x.textContent).find((t) => t.includes('function protokollAuswerten')) || '';
    let h = 2166136261; for (let i = 0; i < s.length; i++) { h ^= s.charCodeAt(i); h = Math.imul(h, 16777619); }
    return (h >>> 0).toString(36) + ':' + s.length;
  })();
  const SP_NAME = 'ps5c_uebersicht';
  const spOeffnen = () => new Promise((ok) => {
    try {
      const q = indexedDB.open(SP_NAME, 1);
      q.onupgradeneeded = () => { q.result.createObjectStore('prot', { keyPath: 'id' }); };
      q.onsuccess = () => ok(q.result); q.onerror = () => ok(null); q.onblocked = () => ok(null);
    } catch (e) { ok(null); }
  });
  const spAlle = (db) => new Promise((ok) => {
    try { const q = db.transaction('prot').objectStore('prot').getAll(); q.onsuccess = () => ok(q.result || []); q.onerror = () => ok([]); } catch (e) { ok([]); }
  });
  const spSchreiben = (db, rein, raus) => new Promise((ok) => {
    try {
      const t = db.transaction('prot', 'readwrite'), st = t.objectStore('prot');
      for (const x of rein) { try { st.put(x); } catch (e) { try { st.put({ id: x.id, p: x.p }); } catch (e2) { /* nicht speicherbar - dann nächstes Mal neu */ } } }
      for (const id of raus) st.delete(id);
      t.oncomplete = () => ok(true); t.onerror = t.onabort = () => ok(false);
    } catch (e) { ok(false); }
  });
  const GESPEICHERT = new Map();   // id -> Schlüssel der gespeicherten Auswertung ('' = nur das Protokoll)
  const auswertung = (id) => { if (!AUSW.has(id)) AUSW.set(id, protokollAuswerten(PROT.get(id))); return AUSW.get(id); };
  let SP_DB = null;   /* Prüfung 678 (P3-7): offene Verbindung - vor dem Löschen schließen, sonst wartet die Löschanfrage */
  const spLoeschen = () => { try { if (SP_DB) SP_DB.close(); SP_DB = null; indexedDB.deleteDatabase(SP_NAME); } catch (e) { /* egal */ } };
  document.querySelectorAll('form[action="/abmelden"]').forEach((f) => f.addEventListener('submit', spLoeschen));
  let D = [], FREMD = [];   /* NEU 30.12.2026 (#3494 „1.9.2“): FREMD = fremde Fassungen - nur in der Liste (gekennzeichnet), in keiner Zahl und keiner Auswertung */
  const mitFremden = () => (FREMD.length ? [...D, ...FREMD].sort((a, b) => b.id - a.id) : D);
  let protokolleFertig = false;
  let gescheitert = false;

  // ---------- Laden
  function status(t, fehler) { const s = $('#status'); s.textContent = t || ''; s.className = 'status' + (t ? ' an' : '') + (fehler ? ' b' : ''); }
  async function holeTeil(teil, ab) {
    const a = await fetch(`/uebersicht.json?teil=${teil}&ab=${ab}`, { credentials: 'same-origin', cache: 'no-store' });
    if (a.status === 401 || a.status === 403 || /\/anmelden/.test(a.url)) spLoeschen();   /* Prüfung 678 (P3-7): Anmeldung abgelaufen - Speicher weg */
    if (!a.ok) throw new Error(`Antwort ${a.status}`);
    return a.json();
  }
  function baue() {
    const alle = BASIS.map((z) => datensatz(z, PROT.has(z.id) ? auswertung(z.id) : null)).sort((a, b) => b.id - a.id);
    D = alle.filter((r) => !r.fremd); FREMD = alle.filter((r) => r.fremd);
    /* NEU 12.12.2026 (da_Chris86 08:18: „wenn es kein Fehler von uns war, Daumen hoch, fertig“): ein 👎, das nach Prüfung als
     * „kein Fehler“ eingeordnet ist, gilt überall als 👍 - in der Liste, oben in der Zufriedenheit, je Version und je Tag.
     * Der Vermerk selbst bleibt (Spalte einordnung, im Eintrag sichtbar); r.wertung_nutzer hält fest, was der Nutzer gewählt hatte. */
    /* NEU 15.12.2026: Kennungen der App für bekannte Nicht-Fehler (1.9) - eine Meldung, deren Fehler alle solche sind, ist ohne Handarbeit
     * „kein Fehler“; eine Einordnung von Hand geht vor */
    for (const r of alle) { const a = eo(r).k ? null : automatischeEinordnung(r); if (a) r.einordnung = a; }   /* Regel: auswertung.js */
    for (const r of alle) {
      r.wertung_nutzer = r.wertung; r.fehler_liste_alle = r.fehler_liste;
      if (eo(r).k === 'kein_fehler') { if (r.wertung === 'problem') r.wertung = 'gut'; r.fehler_liste = []; }   /* auch nicht „mit Fehlern“ (da_Chris86 08:26) */
    }
  }
  function neuZeichnen() {
    const offen = [...document.querySelectorAll('details.row[open]')].map((d) => d.dataset.id);
    HALTEN = offen; baue(); alles(); HALTEN = [];
    offen.forEach((id) => { const d = document.querySelector(`details.row[data-id="${id}"]`); if (d) d.open = true; });
  }
  async function lade() {
    try {
      status('Lade Rückmeldungen …');
      // bis zum Ende laden; nur abbrechen, wenn der Server nicht weiterkommt (sonst Endlosschleife) - Codex-Prüfung 548: keine feste Obergrenze
      for (let ab = 0; ;) {
        const j = await holeTeil('basis', ab);
        BASIS.push(...j.zeilen);
        if (!j.weiter) break;
        if (!(j.bis > ab)) throw new Error('Rückmeldungen: Server kommt nicht weiter');
        ab = j.bis;
      }
      baue(); alles(); oeffneAnker();
      // Protokolle: die Nummern sind aus den Rückmeldungen bekannt - darum 4 Stücke gleichzeitig (Stück = KARTEN.PROT_STUECK ab einer Nummer)
      const ids = BASIS.filter((z) => z.mit_protokoll).map((z) => z.id).sort((a, b) => a - b);
      const idSet = new Set(ids);
      const db = await spOeffnen(); SP_DB = db;   // NEU 15.12.2026: gespeicherte Protokolle zuerst
      const spRaus = [];
      if (db) for (const x of await spAlle(db)) {
        if (!idSet.has(x.id) || typeof x.p !== 'string') { spRaus.push(x.id); continue; }
        PROT.set(x.id, x.p);
        if (x.k === AUSW_KEY && x.a) { AUSW.set(x.id, x.a); GESPEICHERT.set(x.id, x.k); } else GESPEICHERT.set(x.id, '');
      }
      const S = KARTEN.PROT_STUECK || 5, starts = [];
      for (let i = 0; i < ids.length; i += S) if (ids.slice(i, i + S).some((id) => !PROT.has(id))) starts.push(i === 0 ? 0 : ids[i - 1]);   // nur Stücke mit Neuem
      // gescheitert = ein Abruf ging schief: die anderen hören auf und überschreiben die Fehlermeldung nicht (Codex-Prüfung 549)
      const anzeigen = () => { if (!gescheitert) status(`Protokolle werden ausgewertet: ${PROT.size} von ${ids.length} …`); };
      let naechstes = 0;
      const arbeiter = async () => {
        while (naechstes < starts.length && !gescheitert) {
          try {
            const j = await holeTeil('protokolle', starts[naechstes++]);
            if (gescheitert) return;
            for (const x of j.zeilen) PROT.set(x.id, x.p);
          } catch (e) { gescheitert = true; throw e; }
          anzeigen();
        }
      };
      anzeigen();
      await Promise.all([arbeiter(), arbeiter(), arbeiter(), arbeiter()]);
      // fehlt noch eins (z. B. andere Stückgröße am Server), der Reihe nach ab dort bis zum Ende
      const fehlt = ids.findIndex((id) => !PROT.has(id));
      if (fehlt >= 0) {
        for (let ab = fehlt === 0 ? 0 : ids[fehlt - 1]; ;) {
          const j = await holeTeil('protokolle', ab);
          for (const x of j.zeilen) PROT.set(x.id, x.p);
          anzeigen();
          if (!j.weiter) break;
          if (!(j.bis > ab)) throw new Error('Protokolle: Server kommt nicht weiter');
          ab = j.bis;
        }
      }
      protokolleFertig = true;
      neuZeichnen();
      status('');
      // NEU 15.12.2026: Neues und neu Ausgewertetes speichern, Gelöschtes aus dem Speicher nehmen (im Hintergrund, Fehler egal)
      if (db) {
        const rein = ids.filter((id) => PROT.has(id) && GESPEICHERT.get(id) !== AUSW_KEY).map((id) => ({ id, p: PROT.get(id), k: AUSW_KEY, a: auswertung(id) }));
        spSchreiben(db, rein, spRaus);
      }
    } catch (e) {
      gescheitert = true;
      // was schon da ist, trotzdem zeigen (offene Zeilen bleiben offen)
      if (BASIS.length) neuZeichnen();
      status('Laden fehlgeschlagen: ' + e.message + ` – ${PROT.size} Protokolle ausgewertet, Rest fehlt. Seite neu laden.`, true);
    }
  }
  function oeffneAnker() {
    const m = /^#m(\d+)$/.exec(location.hash);
    if (!m) return;
    const r = mitFremden().find((x) => String(x.id) === m[1]);
    if (!r) return;
    tab('liste');
    // Prüfung 633: liegt die Meldung im Archiv oder passt nicht zum Filter, erst alle Filter lösen (Link aus der Benachrichtigung)
    if (!passt(r)) filterLoesen();
    liste(m[1]);
    const d = document.querySelector(`details.row[data-id="${m[1]}"]`);
    if (d) { d.open = true; d.scrollIntoView({ block: 'start' }); }
  }
  function zeigeMeldung(id) {
    if (location.hash === '#m' + id) oeffneAnker(); else location.hash = 'm' + id;
  }

  // ---------- Filter
  const F = { suche: '', erg: '', typ: '', ver: '', fw: '', reg: '', sl: '', lw: '', sp: '', art: '', jb: '', extra: null, sort: 'neu', ans: 'aktuell' };
  /* NEU 30.12.2026 (da_Chris86 21:51: „was man noch alles ausfiltern kann“, „nach Firmware der Konsole“): Filter mit eigener Auswahl.
   * w(r) = Wert(e) einer Meldung, name = Anzeige, reihe = Reihenfolge der Auswahl. Alle Zahlen dahinter zählen die eigenen Fassungen */
  const ART_NAME = { auswahl: 'Auswahl gelöscht', komplett: 'Alles bereinigt', sichern: 'Gesichert', zurueck: 'Zurückgeholt' };
  const FELDER = {
    typ: { id: 'fTyp', titel: 'Konsole', alle: 'alle Konsolen', w: (r) => (r.konsole.typ === '?' ? null : r.konsole.typ), reihe: (a, b) => (TYP_REIHE[a[0]] ?? 9) - (TYP_REIHE[b[0]] ?? 9) },
    ver: { id: 'fVer', titel: 'Version', alle: 'alle Versionen', w: (r) => r.v || null, name: (k) => 'Version ' + k, reihe: (a, b) => vgl(b[0], a[0]) },
    fw: { id: 'fFw', titel: 'Firmware', alle: 'alle Firmwares', w: (r) => r.fw || null, reihe: (a, b) => vgl(b[0], a[0]) },
    reg: { id: 'fReg', titel: 'Region', alle: 'alle Regionen', w: (r) => (r.konsole.region_kurz === '?' ? null : r.konsole.region_kurz) },
    sl: { id: 'fSl', titel: 'Sprache', alle: 'alle Sprachen', w: (r) => r.sl || null, name: (k) => spracheName(k) },
    lw: { id: 'fLw', titel: 'Laufwerk', alle: 'egal', w: (r) => lw(r), name: (k) => ({ mit: 'mit Laufwerk', ohne: 'ohne Laufwerk', unklar: 'unklar' }[k] || k) },
    sp: { id: 'fSp', titel: 'Zusatzspeicher', alle: 'egal', w: (r) => speicherVon(r), name: (k) => (k === 'nichts' ? 'nichts eingesteckt' : k) },
    art: { id: 'fArt', titel: 'Was gemacht', alle: 'alles', w: (r) => r.art || null, name: (k) => ART_NAME[k] || k },
    jb: { id: 'fJb', titel: 'Jailbreak', alle: 'alle', w: (r) => r.jb_liste },
  };
  const hatWert = (feld, r) => [].concat(FELDER[feld].w(r) ?? []).includes(F[feld]);
  const FELD_MEHR = ['reg', 'sl', 'lw', 'sp', 'art', 'jb'];
  const feldAktiv = () => Object.keys(FELDER).filter((k) => k !== 'typ' && F[k]);   /* diese Filter gehen wie die Version über alles, auch über das Archiv */
  // NEU 07.12.2026 (da_Chris86: "unsere Seite des Feedbacks optimieren, alte Protokolle oder Feedbacks rausnehmen"): nichts löschen,
  // nur die Liste aufräumen - "Aktuell" zeigt die zwei neuesten Versionen und jedes noch offene 👎; der Rest liegt im Archiv
  // (Auswahl "Alle"). Suche, Versionsauswahl und Klick-Filter aus den Auswertungen gehen immer über alles.
  let AKTUELL = new Set();
  let VERS_AUF = [];   // Versionen mit mindestens 3 Meldungen, älteste zuerst
  // 09.12.2026 (da_Chris86: "fällt dir was auf"): "Aktuell" nach Datum statt nach Version - mit der Regel "zwei neueste Versionen" rutschte 1.5
  // ins Archiv, sobald 1.7 drei Meldungen hatte, obwohl 1.5 noch täglich Dutzende Meldungen bekam (heute 43, die Liste zeigte 35)
  const AKTUELL_TAGE = 14;
  const ms = (r) => +new Date(r.zeit) || 0;
  const alt = (r) => ms(r) < Date.now() - AKTUELL_TAGE * 86400000;
  const istAktuell = (r) => !alt(r) || eoOffen(r);
  const ueberAlles = () => Boolean(F.suche || F.extra || feldAktiv().length);
  const imArchiv = (r) => F.ans === 'aktuell' && !ueberAlles() && !istAktuell(r);
  const frei = (r) => (r.prot && r.prot.freigeraeumt_gb != null ? r.prot.freigeraeumt_gb : -1);
  const LISTE_SORT = {
    neu: (a, b) => ms(b) - ms(a) || b.id - a.id,
    alt: (a, b) => ms(a) - ms(b) || a.id - b.id,
    problem: (a, b) => (a.wertung === 'gut') - (b.wertung === 'gut') || ms(b) - ms(a),
    modell: (a, b) => (TYP_REIHE[a.konsole.typ] ?? 9) - (TYP_REIHE[b.konsole.typ] ?? 9) || String(a.m || '').localeCompare(String(b.m || ''), 'de', { numeric: true }) || ms(b) - ms(a),
    fw: (a, b) => vgl(b.fw || '0', a.fw || '0') || ms(b) - ms(a),
    fwalt: (a, b) => vgl(a.fw || '99', b.fw || '99') || ms(b) - ms(a),
    ver: (a, b) => vgl(b.v || '0', a.v || '0') || ms(b) - ms(a),
    frei: (a, b) => frei(b) - frei(a) || ms(b) - ms(a),   /* ohne Messwert ganz unten, 0 GB davor (Codex-Prüfung 558) */
    fehler: (a, b) => b.fehler_liste.reduce((s, e) => s + (+e.anz || 1), 0) - a.fehler_liste.reduce((s, e) => s + (+e.anz || 1), 0) || ms(b) - ms(a),
  };
  // NEU 30.11.2026 (da_Chris86: "bei allen, die negativ bewertet worden sind, einen kleinen Kommentar ... ob der Fehler behoben worden ist"):
  // Vermerk des Entwicklers in der Spalte einordnung - "behoben|Text", "kein_fehler|Text" oder "offen|Text"; ohne Vermerk gilt ein 👎 als offen
  function eo(r) { const s = String(r.einordnung || ''), i = s.indexOf('|'); const k = i < 0 ? s : s.slice(0, i); return { k: ['behoben', 'kein_fehler', 'offen'].includes(k) ? k : '', t: i < 0 ? '' : s.slice(i + 1) }; }
  const eoOffen = (r) => r.wertung === 'problem' && !['behoben', 'kein_fehler'].includes(eo(r).k);
  const EO_NAME = { behoben: 'behoben', kein_fehler: 'kein Programmfehler', offen: 'offen', '': 'noch nicht eingeordnet' };
  // NEU 09.12.2026: offenes 👎, dessen Vermerk „in X behoben“ sagt - wartet, bis X erschienen ist (X neuer als NEUESTE_VERSION)
  const behobenIn = (r) => { const m = /\bin (\d+\.\d+(?:\.\d+)?) behoben/.exec(eo(r).t); return m ? m[1] : null; };
  const wartet = (r) => { const x = eoOffen(r) ? behobenIn(r) : null; return Boolean(x && NEUESTE && vgl(x, NEUESTE) > 0); };
  let FILTER = new Map();
  let fz = 0;
  function passtErg(r) {
    if (F.erg === 'gut' && r.wertung !== 'gut') return false;
    if (F.erg === 'problem' && r.wertung !== 'problem') return false;
    if (F.erg === 'abbruch' && !(r.prot && r.prot.abgebrochen)) return false;
    if (F.erg === 'fehler' && !r.fehler_liste.length) return false;
    if (F.erg === 'fremd' && !r.fremd) return false;
    if (F.erg === 'eo_offen' && (r.fremd || !eoOffen(r))) return false;
    if (F.erg === 'eo_behoben' && !(r.wertung === 'problem' && eo(r).k === 'behoben')) return false;
    if (F.erg === 'eo_kein' && !(r.wertung_nutzer === 'problem' && eo(r).k === 'kein_fehler')) return false;
    if (F.erg === 'text' && !String(r.text || '').trim()) return false;
    if (F.erg.startsWith('gr_') && !(r.wertung_nutzer === 'problem' && (r.gr_text || 'ohne Grund') === F.erg.slice(3))) return false;
    return true;
  }
  function passt(r, ohneArchiv) {
    if (r.fremd && F.extra) return false;   /* Klick auf eine Zahl zeigt genau, was sie gezählt hat */
    if (!passtErg(r)) return false;
    for (const k of Object.keys(FELDER)) if (F[k] && !hatWert(k, r)) return false;
    if (!ohneArchiv && imArchiv(r)) return false;
    if (F.extra && !F.extra.f(r)) return false;
    if (F.suche && !suchtext(r).includes(F.suche.toLowerCase())) return false;
    return true;
  }
  function suchtext(r) {
    const p = r.prot || {};
    return ['#' + r.id, r.m, p.modell_voll, r.fw, 'fw ' + r.fw, r.v, r.text, r.konsole.region, r.konsole.typ,
      ...(p.spiele || []).map((x) => x.name + ' ' + x.id), ...(p.ps4 || []).map((x) => x.name + ' ' + x.id),
      ...r.programme.map((x) => x.name), ...r.jb_liste, ...r.fehler_liste_alle.map((x) => x.code + ' ' + x.code_text), eo(r).t].join(' ').toLowerCase();
  }
  function filterLoesen() {
    felderLeeren(); F.extra = null; F.ans = ''; $('#fAns').value = '';
  }
  function felderLeeren() {
    F.suche = ''; F.erg = ''; $('#suche').value = ''; $('#fErg').value = '';
    for (const k of Object.keys(FELDER)) { F[k] = ''; $('#' + FELDER[k].id).value = ''; }
  }
  const ERG_NAME = { gut: '👍 gut', problem: '👎 Problem', eo_offen: '👎 offen', eo_behoben: '👎 behoben', eo_kein: '👎 kein Programmfehler', abbruch: 'abgebrochen', fehler: 'mit Fehlern', text: 'mit Text vom Nutzer', fremd: 'fremde Fassungen' };
  const ergName = (k) => ERG_NAME[k] || (k.startsWith('gr_') ? '👎 ' + k.slice(3) : k);
  /* Auswahlfelder mit der Zahl dahinter: so viele Meldungen zeigt die Liste, wenn man genau das wählt (die übrigen Filter gelten schon).
   * Was dann nichts zeigen würde, steht nicht zur Wahl; die eigene Wahl bleibt immer stehen */
  const RANG = Object.fromEntries(Object.keys(FELDER).map((k) => [k, []]));   // feste Reihenfolge der Auswahl, damit sie beim Filtern nicht springt
  function auswahlRang() { for (const [k, f] of Object.entries(FELDER)) RANG[k] = [...gruppeVon(D, f.w)].map(([w, rs]) => [String(w), rs]).sort(f.reihe || ((a, b) => b[1].length - a[1].length || a[0].localeCompare(b[0], 'de'))).map((x) => x[0]); }
  function auswahlFuellen() {
    const opt = (v, n, z) => `<option value="${esc(v)}">${esc(n)}${z == null ? '' : ` (${zahl(z)})`}</option>`;
    const felder = Object.keys(FELDER), Z = Object.fromEntries(felder.map((k) => [k, new Map()])), E = [], suche = F.suche.toLowerCase(), ganz = ueberAlles();
    let fremde = 0;
    if (!F.extra) for (const r of FREMD) {   /* fremde Fassungen zählen nur in ihrer eigenen Auswahl */
      if (suche && !suchtext(r).includes(suche)) continue;
      const weg = felder.filter((k) => F[k] && !hatWert(k, r)), hier = ganz || F.ans !== 'aktuell' || istAktuell(r);
      if (!weg.length && hier) fremde++;
      if (F.erg === 'fremd' && weg.length < 2) for (const k of weg.length ? weg : felder) if (k !== 'typ' || hier) for (const w of [].concat(FELDER[k].w(r) ?? [])) Z[k].set(String(w), (Z[k].get(String(w)) || 0) + 1);
    }
    for (const r of D) {
      if ((F.extra && !F.extra.f(r)) || (suche && !suchtext(r).includes(suche))) continue;
      const ergOk = passtErg(r), weg = felder.filter((k) => F[k] && !hatWert(k, r));
      if (weg.length + (ergOk ? 0 : 1) > 1) continue;
      const hier = ganz || F.ans !== 'aktuell' || istAktuell(r);
      if (!weg.length && hier) E.push(r);
      if (ergOk) for (const k of weg.length ? weg : felder) if (k !== 'typ' || hier) for (const w of [].concat(FELDER[k].w(r) ?? [])) Z[k].set(String(w), (Z[k].get(String(w)) || 0) + 1);
    }
    for (const [k, f] of Object.entries(FELDER)) {
      const s = $('#' + f.id);
      if (F[k] && RANG[k].length && !RANG[k].includes(F[k])) F[k] = '';
      s.innerHTML = opt('', f.alle) + RANG[k].filter((w) => Z[k].get(w) || w === F[k]).map((w) => opt(w, f.name ? f.name(w) : w, Z[k].get(w) || 0)).join('');
      s.value = F[k];
    }
    const n = (fn) => E.filter(fn).length, da = (v, name, z) => (z || v === F.erg ? opt(v, name, z) : ''), P = E.filter((r) => r.wertung_nutzer === 'problem');
    const gruende = new Map([...new Set(D.filter((r) => r.wertung_nutzer === 'problem').map((r) => r.gr_text || 'ohne Grund'))].map((g) => [g, P.filter((r) => (r.gr_text || 'ohne Grund') === g).length]));
    const kasten = (t, innen) => (innen ? `<optgroup label="${t}">${innen}</optgroup>` : '');
    $('#fErg').innerHTML = opt('', 'alle Ergebnisse') + da('gut', ERG_NAME.gut, n((r) => r.wertung === 'gut')) + da('problem', ERG_NAME.problem, n((r) => r.wertung === 'problem')) +
      kasten('👎 nach Stand', da('eo_offen', 'offen / nicht eingeordnet', n(eoOffen)) + da('eo_behoben', 'behoben', n((r) => r.wertung === 'problem' && eo(r).k === 'behoben')) + da('eo_kein', 'kein Programmfehler', n((r) => r.wertung_nutzer === 'problem' && eo(r).k === 'kein_fehler'))) +
      kasten('👎 nach Grund', [...gruende].sort((a, b) => b[1] - a[1] || a[0].localeCompare(b[0], 'de')).map(([g, z]) => da('gr_' + g, g, z)).join('')) +
      kasten('Ablauf', da('text', ERG_NAME.text, n((r) => String(r.text || '').trim())) + da('fehler', ERG_NAME.fehler, n((r) => r.fehler_liste.length)) + da('abbruch', ERG_NAME.abbruch, n((r) => r.prot && r.prot.abgebrochen)) + da('fremd', ERG_NAME.fremd, fremde));
    $('#fErg').value = F.erg; if ($('#fErg').value !== F.erg) { $('#fErg').value = ''; F.erg = ''; }
  }
  // Klickbare Zeile: Filter wird hier gemerkt, im HTML steht nur eine Nummer (data-f)
  const filterWeg = (bereich) => document.querySelectorAll(bereich + ' [data-f]').forEach((e) => FILTER.delete(e.dataset.f));   /* vor dem Neuzeichnen eines Bereichs */
  function klick(titel, f) { const k = 'f' + fz++; FILTER.set(k, { titel, f }); return `data-f="${k}" tabindex="0" role="button"`; }
  function zeigeGefiltert(k) {
    const x = FILTER.get(k); if (!x) return;
    felderLeeren(); F.extra = x;
    tab('liste'); liste(); $('#alle').scrollIntoView({ block: 'start' });
  }

  // ---------- Bausteine: Balken und Karten
  const teile = (xs) => `<div class="teile">${xs.map(([p, f]) => `<i style="width:${Math.max(0, Math.min(100, p))}%;background:var(--${f})"></i>`).join('')}</div>`;
  // o = { t: Titel, h: Hinweis, zeilen: [{ name, wert, teile: [[Prozent, Farbe]], f: Filter, titel }], legende: [[Name, Farbe]], innen }
  function karte(o) {
    const z = o.zeilen.map((x) => `<div class="bz${x.f ? ' klickbar' : ''}" ${x.f ? klick(x.titel || x.name, x.f) : ''}><div class="oben"><span class="bn" title="${esc(x.name)}">${esc(x.name)}${x.unter ? ` <small>${esc(x.unter)}</small>` : ''}</span><span class="bw">${esc(x.wert)}</span></div>${x.teile && x.teile.length ? teile(x.teile) : ''}</div>`).join('') +
      (o.mehr ? `<button type="button" class="btn klein" data-blick-auf="${esc(o.mehr.id)}">${o.mehr.auf ? 'weniger anzeigen' : `alle ${zahl(o.mehr.n)} anzeigen`}</button>` : '');
    return `<div class="karte${o.innen ? ' innen' : ''}"><div class="t">${esc(o.t)}</div>${o.h ? `<div class="h">${esc(o.h)}</div>` : ''}<div class="zeilen">${z || '<div class="leer">noch keine Daten</div>'}</div>` +
      (o.legende ? `<div class="legende">${o.legende.map(([n, f]) => `<span><i style="background:var(--${f})"></i>${esc(n)}</span>`).join('')}</div>` : '') + '</div>';
  }
  const kzBlock = (xs) => `<div class="kz">${xs.map(([l, v, n]) => `<div><div class="l">${esc(l)}</div><div class="v" title="${esc(v)}">${esc(v)}</div><div class="n">${esc(n)}</div></div>`).join('')}</div>`;
  const reiterKopf = (titel, quelle) => `<div class="reiterkopf"><h2>${esc(titel)}</h2><span>${esc(quelle)}</span></div>`;
  function gruppeVon(rs, fn) { const m = new Map(); for (const r of rs) for (const k of [].concat(fn(r) ?? [])) { if (k == null || k === '') continue; if (!m.has(k)) m.set(k, []); m.get(k).push(r); } return m; }
  const meiste = (m) => [...m].sort((a, b) => (b[1].length ?? b[1].rs.size) - (a[1].length ?? a[1].rs.size) || String(a[0]).localeCompare(String(b[0]), 'de'));
  // Anteil-Zeile: n von g, Balken in Farbe f
  const anteil = (name, n, g, f, filter, wert) => ({ name, wert: wert || `${zahl(n)} · ${pctT(n, g)} %`, teile: [[pct(n, g), f]], f: filter });
  // Zufriedenheit: Meldungen und Anteil 👍 (👎 ohne Programmfehler zählt nicht, wie in den Tabellen)
  const zuf = (name, rs, filter, grenze) => { const s = stat(rs); return { name, wert: `${meldungen(s.n)} · ${s.pt} % 👍`, teile: [[s.p, grenze && s.p < grenze ? 'warn' : 'okBar']], f: filter }; };
  const lw = (r) => { const l = r.konsole.laufwerk; return l === 'eingebaut' || l === 'gekoppelt' ? 'mit' : l === 'keins (Digital)' || l === 'keins gekoppelt' ? 'ohne' : l === 'unklar' ? 'unklar' : null; };
  const SPEICHER_NAME = { USB: 'USB-Laufwerk', 'M.2': 'M.2', erweitert: 'erweiterter Speicher (PS4)' };
  const speicherVon = (r) => (r.speicher == null ? null : r.speicher.length ? r.speicher.map((s) => SPEICHER_NAME[s] || s) : 'nichts');
  // Ordnernamen, die kein Programm sind
  const KEIN_PROGRAMM = new Set(['downloads', 'download', 'homebrew', 'payloads', 'payload', 'data', 'temp', 'tmp', 'backup', 'backups', 'logs', 'log', 'cache', 'user',
    'savedata', 'apps', 'app', 'games', 'game', 'pkg', 'pkgs', 'dumps', 'dump', 'elf', 'elfs', 'test', 'neuer ordner', 'new folder']);

  // ---------- Kennzahlen
  function kpis() {
    const n = D.length, gut = D.filter((r) => r.wertung === 'gut').length;
    /* NEU 12.12.2026 (da_Chris86 08:13: „die Fehler, die keine sind, nicht als Fehler vermerken – das verfälscht die %-Zahl“): wie stat() */
    const zf = stat(D), kf = n - zf.n;
    const typ = (t) => D.filter((r) => r.konsole.typ === t).length;
    const o = typ('Original'), s = typ('Slim'), p = typ('Pro'), alleTyp = o + s + p;
    const mitFrei = D.filter((r) => r.prot && r.prot.freigeraeumt_gb != null);
    const fr = mitFrei.reduce((a, r) => a + r.prot.freigeraeumt_gb, 0);
    const mitProt = D.filter((r) => r.prot).length;
    const abb = D.filter((r) => r.prot && r.prot.abgebrochen).length;
    const warte = protokolleFertig ? '' : ' …';
    const heute = tagVon(new Date()), heuteN = D.filter((r) => tagVon(r.zeit) === heute).length;
    const aktuell = D.filter(istAktuell).length;
    const offen = D.filter(eoOffen), wt = offen.filter(wartet);
    const wtVers = [...new Set(wt.map(behobenIn))].join(', ');
    const vz = VERS_AUF.slice(-3).reverse().map((v) => `${v}: ${stat(D.filter((r) => r.v === v)).pt} %`).join(' · ');
    const k = [
      { l: 'Rückmeldungen', v: zahl(n), s: `${zahl(D.filter((r) => r.hat_protokoll).length)} mit Protokoll · heute ${heuteN}`, t: [[pct(aktuell, n), 'bar']], d: `Aktuell ${zahl(aktuell)} · Archiv ${zahl(n - aktuell)}` },
      { l: 'Zufriedenheit', v: pz(zf.p) + ' %', c: 'g', s: `👍 ${zahl(zf.g)} · 👎 ${zahl(zf.b)}` + (kf ? ` · ${zahl(kf)} 👎 ohne Fehler nicht gezählt` : ''), t: [[zf.p, 'okBar']], d: vz },
      { l: 'Konsolentyp', v: `${zahl(o)} · ${zahl(s)} · ${zahl(p)}`, s: 'Original · Slim · Pro (Meldungen)', t: [[pct(o, alleTyp), 'bar'], [pct(s, alleTyp), 'okBar'], [pct(p, alleTyp), 'warn']], d: `${pctT(o, alleTyp)} % · ${pctT(s, alleTyp)} % · ${pctT(p, alleTyp)} %` },
      { l: 'Freigeräumt gesamt', v: zahl(Math.round(fr)) + ' GB' + warte, s: `bei ${zahl(mitFrei.length)} Bereinigungen`, t: [[100, 'bar']], d: mitFrei.length ? `im Schnitt ${komma(fr / mitFrei.length)} GB pro Bereinigung` : '' },
      { l: 'Abgebrochen', v: abb + warte, c: 'w', s: 'Nutzer hat vor dem Löschen aufgehört', t: [[Math.max(pct(abb, mitProt), abb ? 1 : 0), 'warn']], d: mitProt ? `${komma((abb / mitProt) * 100)} % aller Läufe mit Protokoll` : '' },
      { l: 'Offene 👎', v: offen.length, c: 'w', warn: true, s: `${offen.length - wt.length} brauchen dich` + (wt.length ? ` · ${wt.length} wartet auf ${wtVers}` : ''),
        t: [[pct(offen.length - wt.length, offen.length), 'warn'], [pct(wt.length, offen.length), 'okBar']], d: 'anklicken zeigt nur diese', klick: klick('👎 offen / nicht eingeordnet', eoOffen) },
    ];
    $('#kpis').innerHTML = k.map((x) => `<div class="kpi${x.klick ? ' klickbar' : ''}${x.warn ? ' warn' : ''}" ${x.klick || ''}><div class="l">${x.l}</div><div class="v ${x.c || ''}">${x.v}</div><div class="n">${x.s}</div>${teile(x.t)}<div class="d">${esc(x.d)}</div></div>`).join('');
    const neu = D[0];
    $('#stand').textContent = `Rückmeldungen · ${zahl(n)} insgesamt` + (neu ? ` · neueste ${UHR_LANG.format(new Date(neu.zeit)).replace(',', '')} Uhr` : '');
  }

  // ---------- Reiter Rückmeldungen: Braucht dich, Fehler nach Ursache, Versionen, Konsolen auf einen Blick
  const kurz = (s, n) => { s = String(s || '').replace(/\s+/g, ' ').trim(); if (s.length <= n) return s; const k = s.slice(0, n - 1), w = k.lastIndexOf(' '); return (w > n * 0.6 ? k.slice(0, w) : k).replace(/[\s,;:–-]+$/, '') + ' …'; };
  function eintrag(r, gestrichelt) {
    const e = eo(r), x = behobenIn(r);
    const titel = e.t ? kurz(e.t.split(/\.\s/)[0], 200) : r.gr_text ? '👎 ' + r.gr_text : r.text ? '„' + kurz(r.text, 80) + '“' : '👎 ohne Grund und ohne Text';
    const info = [UHR.format(new Date(r.zeit)).split(',')[0], r.v, r.konsole.typ, r.fw ? 'FW ' + r.fw : '', !e.t && r.gr_text && r.text ? '„' + kurz(r.text, 60) + '“' : '', e.t && r.gr_text ? '👎 ' + r.gr_text : ''].filter(Boolean).join(' · ');
    const grund = e.t ? '' : [...new Set(r.fehler_liste.map((x) => x.code_text))].join(' · ');   /* 30.12.2026: was PS5 Cleanup selbst dazu gemeldet hat */
    let badge = `<span class="badge">${e.k === 'offen' ? 'offen' : 'nicht eingeordnet'}</span>`;
    if (gestrichelt) badge = `<span class="badge ok">wird mit ${esc(x)} „behoben“</span>`;
    else if (x && NEUESTE && vgl(x, NEUESTE) <= 0) badge = `<span class="badge ok">${esc(x)} erschienen – als behoben eintragen</span>`;
    return `<button type="button" class="eintrag${gestrichelt ? ' gestrichelt' : ''}" data-meldung="${r.id}" title="${esc(e.t)}"><span class="nr ${gestrichelt ? 'g' : 'w'}">#${r.id}</span>` +
      `<span class="was"><b>${esc(titel)}</b>${grund ? `<span class="grund">${esc(grund)}</span>` : ''}<span>${esc(info)}</span></span>${badge}</button>`;
  }
  function brauchtDich() {
    const offen = D.filter(eoOffen).sort((a, b) => b.id - a.id), wt = offen.filter(wartet), br = offen.filter((r) => !wartet(r));
    let h = `<div class="kopfzeile"><h2>Braucht dich · ${br.length}</h2><span class="cap">👎 ohne „behoben“ oder „kein Fehler“</span></div>`;
    h += `<div class="liste-k" style="margin-top:14px">${br.map((r) => eintrag(r)).join('') || '<div class="leer">Nichts offen.</div>'}</div>`;
    if (wt.length) h += `<div class="abschnitt g">WARTET AUF VERÖFFENTLICHUNG · ${wt.length}</div><div class="liste-k">${wt.map((r) => eintrag(r, true)).join('')}</div>`;
    $('#braucht').innerHTML = h;
  }
  // Fehler nach Ursache: gleiche Ursache (Fehlertext · Art) aus allen Meldungen zusammen. 09.12.2026 (da_Chris86: oben 2 offene 👎, rechts
  // 9 offene Ursachen): offen = kommt in der neuesten veröffentlichten Version (NEUESTE_VERSION) vor; gehört eine Ursache zu einem offenen 👎,
  // steht sie dort (nicht doppelt); erledigt = seit einer Version in keiner Meldung mehr (Regel 08.12.2026: taucht es wieder auf, wird gesucht)
  function ursachenListe() {
    const m = new Map();
    for (const r of D) for (const e of r.fehler_liste) {
      const k = e.code_text + ' · ' + e.art;
      if (!m.has(k)) m.set(k, { name: k, rs: new Set(), vers: new Set() });
      const x = m.get(k); x.rs.add(r); if (r.v) x.vers.add(r.v);
    }
    const offen = [], erledigt = [];
    const neueste = NEUESTE || VERS_AUF[VERS_AUF.length - 1] || '';
    const reihe = [...new Set([...VERS_AUF, neueste].filter(Boolean))].sort(vgl);
    /* 12.12.2026 (Seitenprüfung): „offen“ hing nur an der Version - Ursachen, deren Meldungen alle behoben sind (#1443, #1585 …), standen
     * trotzdem bei OFFEN. Jetzt: offen, solange eine ihrer Meldungen weder „behoben“ noch „kein Fehler“ ist (neue Meldung = wieder offen). */
    const geklaert = (r) => ['behoben', 'kein_fehler'].includes(eo(r).k);
    for (const x of m.values()) {
      const vs = [...x.vers].sort(vgl);
      x.vs = vs;
      const rs = [...x.rs], ungeklaert = rs.filter((r) => !geklaert(r));
      if (ungeklaert.length) { if (ungeklaert.every(eoOffen)) continue; offen.push(x); }   /* nur offene 👎: stehen dort (nicht doppelt) */
      else {
        const neu = rs.map(behobenIn).filter((v) => v && NEUESTE && vgl(v, NEUESTE) > 0).sort(vgl).pop();
        if (neu) x.seitText = `behoben in ${neu} (noch nicht veröffentlicht)`;
        else { const letzte = vs[vs.length - 1] || '0'; x.seit = reihe.find((v) => vgl(v, letzte) > 0) || ''; }
        erledigt.push(x);
      }
    }
    const nachMenge = (a, b) => b.rs.size - a.rs.size || a.name.localeCompare(b.name, 'de');
    return { offen: offen.sort(nachMenge), erledigt: erledigt.sort((a, b) => vgl(b.seit || '0', a.seit || '0') || nachMenge(a, b)) };
  }
  let URS_SORT = 'viel', URS_AUF = false;
  const kleineWahl = (was, name, opt, jetzt) => `<label class="sortw">${esc(name)} <select data-klein="${was}" aria-label="${esc(name)}">${opt.map(([k, n]) => `<option value="${esc(k)}"${k === jetzt ? ' selected' : ''}>${esc(n)}</option>`).join('')}</select></label>`;
  function ursachen() {
    filterWeg('#ursachen');
    const u = ursachenListe();
    const ob = gruppeVon(D.filter((r) => eoOffen(r) && !wartet(r)), (r) => r.gr_text || 'ohne Grund');
    /* 15.12.2026 (Seitenprüfung: oben „Offene 👎 0“, hier „OFFEN 2“): OFFEN = nur offene 👎 (braucht dich). Ursachen, die nie nachgestellt
     * werden konnten und an keinem offenen 👎 hängen, heißen VORGEMERKT (Regel da_Chris86 01.12.2026) - bleiben sichtbar, aber nicht als offen */
    const offen = [...ob].map(([g, rs]) => ({ name: '👎 ' + g, info: rs.map((r) => '#' + r.id).join(' · ') + ' · offenes 👎', rs }));
    const menge = (x) => x.rs.size ?? x.rs.length;
    const jung = (rs) => Math.max(0, ...[...rs].map(ms));
    const nachWahl = { viel: (a, b) => menge(b) - menge(a) || a.name.localeCompare(b.name, 'de'), neu: (a, b) => jung(b.rs) - jung(a.rs), az: (a, b) => a.name.localeCompare(b.name, 'de') }[URS_SORT];
    u.offen.sort(nachWahl); u.erledigt.sort(nachWahl); offen.sort(nachWahl);
    const vorg = u.offen.map((x) => ({ name: x.name, info: `${meldungen(x.rs.size)} · ${x.vs.join(', ') || 'ohne Version'}`, rs: [...x.rs] }));
    const ursZeilen = (liste, teil) => liste.map((x, i) => {
      const ids = new Set(x.rs.map((r) => r.id));
      return `<div class="ursache" ${klick('Ursache: ' + x.name, (r) => ids.has(r.id))}${i >= 6 ? ` hidden data-teil="${teil}"` : ''}><b>${esc(x.name)}</b><span>${esc(x.info)}</span></div>`;
    }).join('');
    let h = `<div class="kopfzeile"><h2>Fehler nach Ursache</h2>${kleineWahl('ursachen', 'Sortieren', [['viel', 'meiste Meldungen'], ['neu', 'neueste zuerst'], ['az', 'A–Z']], URS_SORT)}</div><div class="cap" style="margin-top:4px">eine Ursache, alle ihre Meldungen – Klick zeigt sie</div>`;
    h += `<div class="abschnitt w">OFFEN · ${offen.length}</div><div class="liste-k">${ursZeilen(offen, 'uo') || '<div class="leer">keine</div>'}</div>`;
    if (offen.length > 6) h += `<button type="button" class="btn" style="margin-top:8px" data-teil-knopf="uo" data-n="${offen.length}">alle ${offen.length} anzeigen</button>`;
    if (vorg.length) {
      h += `<div class="abschnitt">VORGEMERKT · ${vorg.length}</div><div class="cap">nicht nachgestellt, kein offenes 👎 – taucht es wieder auf, wird gesucht</div><div class="liste-k">${ursZeilen(vorg, 'uv')}</div>`;
      if (vorg.length > 6) h += `<button type="button" class="btn" style="margin-top:8px" data-teil-knopf="uv" data-n="${vorg.length}">alle ${vorg.length} anzeigen</button>`;
    }
    h += `<details class="erl-kl"${URS_AUF ? ' open' : ''}><summary class="abschnitt g">ERLEDIGT · ${u.erledigt.length}</summary><div class="erledigt" id="erl">${u.erledigt.map((x, i) => {
      const ids = new Set([...x.rs].map((r) => r.id));
      return `<div ${klick('Erledigt: ' + x.name, (r) => ids.has(r.id))}><span>${esc(x.name)}</span><span>${x.seitText ? esc(x.seitText) : x.seit ? 'nicht mehr seit ' + esc(x.seit) : esc(x.vs.join(', '))}</span></div>`;
    }).join('') || '<div class="leer">keine</div>'}</div></details>`;
    $('#ursachen').innerHTML = h;
  }
  function versionenKarte() {
    const vs = VERS_AUF.slice().reverse().slice(0, 4);
    $('#versionen-k').innerHTML = `<h2>Versionen</h2><div class="cap" style="margin-top:4px">Meldungen und Anteil 👍 je Version</div>` +
      `<div class="zeilen">${vs.map((v) => { const rs = D.filter((r) => r.v === v), s = stat(rs); return `<div class="bz klickbar" ${klick('Version ' + v, (r) => r.v === v)}><div class="oben"><b>${esc(v)}</b><span class="bw">${meldungen(rs.length)} · ${s.pt} % 👍</span></div>${teile([[s.p, 'okBar']])}</div>`; }).join('') || '<div class="leer">noch keine</div>'}</div>`;
  }
  // Konsolen-Karten (auch im Reiter Konsolen)
  /* NEU 30.12.2026 (da_Chris86 21:52: „das hier unten hätte ich auch gern übersichtlicher. Auch mit sortieren und so weiter“): Zeitraum, Version und
   * Reihenfolge wählbar, dazu Firmware und Zusatzspeicher; jede Karte zeigt auf Wunsch alles, kein Name wird abgeschnitten */
  const BLICK = { sort: 'viel', ver: '', tage: '', ab: 0, auf: new Set() };
  const BLICK_N = 8, BLICK_MIN = 5;
  const BLICK_SORT = [['viel', 'meiste zuerst'], ['wenig', 'wenigste zuerst'], ['az', 'nach Name'], ['gut', 'am zufriedensten'], ['schlecht', 'am unzufriedensten']];
  function konsolenKarten(innen) {
    const ver = BLICK.ver, ab = BLICK.ab;   /* fest wie beim Zeichnen gezählt: die Liste zeigt nach dem Klick genau diese Meldungen (Prüfung 791) */
    const basis = innen ? (r) => (!ver || r.v === ver) && (!ab || ms(r) >= ab) : () => true;
    const sort = innen ? BLICK.sort : 'viel', zufr = sort === 'gut' || sort === 'schlecht';
    const X = D.filter(basis), dazu = innen ? (BLICK.ver ? ' · Version ' + BLICK.ver : '') + ({ 30: ' · letzte 30 Tage', 7: ' · letzte 7 Tage', 1: ' · letzte 24 Stunden' }[BLICK.tage] || '') : '';
    const karteAus = (id, t, h, fn, name, farbe, abc2) => {
      const mit = X.filter((r) => [].concat(fn(r) ?? []).length), m = [...gruppeVon(mit, fn)];
      const st = new Map(m.map(([k, rs]) => [k, stat(rs)])), wenig = (k) => st.get(k).n < BLICK_MIN;
      const nachName = abc2 || ((a, b) => name(a[0], a[1])[0].localeCompare(name(b[0], b[1])[0], 'de', { numeric: true }));
      const viel = (a, b) => b[1].length - a[1].length || nachName(a, b);
      m.sort({ viel, wenig: (a, b) => a[1].length - b[1].length || nachName(a, b), az: nachName,
        gut: (a, b) => wenig(a[0]) - wenig(b[0]) || st.get(b[0]).p - st.get(a[0]).p || viel(a, b),
        schlecht: (a, b) => wenig(a[0]) - wenig(b[0]) || st.get(a[0]).p - st.get(b[0]).p || viel(a, b) }[sort]);
      const auf = BLICK.auf.has(id), zeigen = auf ? m : m.slice(0, BLICK_N);
      return karte({ innen, t, h: typeof h === 'function' ? h(mit.length, m.length) : h,
        mehr: m.length > BLICK_N ? { id, n: m.length, auf } : null,
        zeilen: zeigen.map(([k, rs]) => { const [n1, n2] = name(k, rs), s = st.get(k);
          return { name: n1, unter: n2, titel: `${t}: ${n1}${dazu}`, f: (r) => basis(r) && [].concat(fn(r) ?? []).includes(k),
            wert: zufr ? `${s.pt} % 👍 · ${zahl(rs.length)}` : `${zahl(rs.length)} · ${pctT(rs.length, mit.length)} %`,
            teile: zufr ? [[s.p, wenig(k) ? 'mut2' : s.p < 90 ? 'warn' : 'okBar']] : [[pct(rs.length, mit.length), farbe]] }; }) });
    };
    const lwZeile = (name, rs) => {
      const mit = rs.filter((r) => lw(r) === 'mit').length, ohne = rs.filter((r) => lw(r) === 'ohne').length, un = rs.filter((r) => lw(r) === 'unklar').length, g = mit + ohne + un;
      return { name, wert: `${zahl(mit)} mit · ${zahl(ohne)} ohne` + (un ? ` · ${zahl(un)} unklar` : ''), teile: [[pct(mit, g), 'okBar'], [pct(ohne, g), 'bar'], [pct(un, g), 'warn']],
        f: (r) => basis(r) && (name === 'Alle' || r.konsole.typ === name) && lw(r) === 'unklar', titel: 'Laufwerk unklar · ' + name + dazu };
    };
    return [
      karteAus('fw', 'Firmware', 'Firmware der Konsole', (r) => r.fw || null, (k) => [k], 'bar', (a, b) => vgl(b[0], a[0])),
      karteAus('mod', 'Modelle', (n, z) => `${zahl(z)} verschiedene · Typ und Verkaufsregion`, (r) => r.m || null, (k, rs) => [k, `${rs[0].konsole.typ} · ${rs[0].konsole.region_kurz}`], 'bar'),
      karteAus('reg', 'Verkaufsregion', 'aus der Modellnummer – nicht das Land, in dem die Konsole steht', (r) => (r.konsole.region_kurz === '?' ? null : r.konsole.region_kurz), (k) => [k], 'bar'),
      karteAus('sl', 'Sprache der PS5', (n) => `${zahl(n)} Meldungen mit Sprache (ältere Versionen schickten sie nicht mit)`, (r) => r.sl || null, (k) => [spracheName(k)], 'okBar'),
      karteAus('sp', 'Zusatzspeicher', (n) => `was eingesteckt war, mehrere möglich · ${zahl(n)} Meldungen mit Angabe`, speicherVon, (k) => [k === 'nichts' ? 'nichts eingesteckt' : k], 'okBar'),
      karte({ innen, t: 'Mit oder ohne Laufwerk', h: 'Original: aus der Modellnummer · Slim und Pro: ob ein Laufwerk gekoppelt ist · Klick zeigt die unklaren',
        legende: [['mit Laufwerk', 'okBar'], ['ohne', 'bar'], ['unklar', 'warn']],
        zeilen: [lwZeile('Alle', X), ...['Original', 'Slim', 'Pro'].map((t) => lwZeile(t, X.filter((r) => r.konsole.typ === t)))] }),
    ];
  }
  function blick() {
    const vs = VERS_AUF.slice().reverse(); if (BLICK.ver && !vs.includes(BLICK.ver)) BLICK.ver = '';
    BLICK.ab = BLICK.tage ? Date.now() - Number(BLICK.tage) * 86400000 : 0;
    const n = D.filter((r) => (!BLICK.ver || r.v === BLICK.ver) && (!BLICK.ab || ms(r) >= BLICK.ab)).length;
    filterWeg('#blick');
    $('#blick').innerHTML = `<div class="kopfzeile"><h2>Konsolen auf einen Blick</h2><div class="blickwahl">` +
      kleineWahl('b_tage', 'Zeitraum', [['', 'alle'], ['30', 'letzte 30 Tage'], ['7', 'letzte 7 Tage'], ['1', 'letzte 24 Stunden']], BLICK.tage) +
      kleineWahl('b_ver', 'Version', [['', 'alle'], ...vs.map((v) => [v, v])], BLICK.ver) + kleineWahl('b_sort', 'Sortieren', BLICK_SORT, BLICK.sort) + '</div></div>' +
      `<div class="cap" style="margin-top:6px">${zahl(n)} Rückmeldungen · Klick auf eine Zeile zeigt ihre Meldungen${BLICK.sort === 'gut' || BLICK.sort === 'schlecht' ? ` · Anteil 👍, unter ${BLICK_MIN} Meldungen grau und ganz unten` : ''}</div>` +
      `<div class="karten drei" style="margin-top:14px">${konsolenKarten(true).join('')}</div>`;
  }

  // ---------- Liste: nach Tagen oder wie bisher
  const OFFENE_TAGE = new Set();
  function zeile(r) {
    const p = r.prot || {};
    const nf = r.fehler_liste.reduce((s, e) => s + (+e.anz || 1), 0);
    const e = eo(r);   /* 👎 mit Vermerk: ✓ behoben · – kein Programmfehler · ! offen bzw. noch nicht eingeordnet */
    const erg = r.wertung === 'gut' ? '<span class="pill g">👍</span>'
      : `<span class="pill ${e.k === 'behoben' ? 'g' : e.k === 'kein_fehler' ? 'n' : 'b'}" title="${esc(EO_NAME[e.k] + (e.t ? ': ' + e.t : ''))}">👎${e.k === 'behoben' ? '✓' : e.k === 'kein_fehler' ? '–' : '!'}</span>`;
    return `<details class="row" data-id="${r.id}" id="m${r.id}"><summary>
      <span class="sid">#${r.id}</span>${zeitZelle(r.zeit)}${erg}<span>${esc(r.v || '–')}${r.fremd ? ' <span class="pill n" title="Nicht von uns gebaut (aus dem offenen Quellcode) – zählt nirgends mit">fremd</span>' : ''}</span>
      <span class="km"><b>${esc(r.konsole.typ)}</b> <span class="sm">${esc(p.modell_voll || r.m || '')} · ${esc(r.konsole.region_kurz)}</span></span>
      <span class="sm hm">FW ${esc(r.fw || '?')}</span>
      <span class="sm hm">${r.art === 'komplett' ? 'Alles' : r.art === 'auswahl' ? 'Auswahl' : r.art === 'sichern' ? 'Sichern' : r.art === 'zurueck' ? 'Zurückholen' : '–'}${p.abgebrochen ? ' · <span class="w">Abbruch</span>' : ''}</span>
      <span class="num hm">${fmtGB(p.freigeraeumt_gb)}</span>
      <span class="num hm ${nf ? 'b' : ''}">${nf ? nf + ' F' : ''}</span></summary><div class="body"></div></details>`;
  }
  /* NEU 30.12.2026: zusammenfassen nach Tag, Firmware, Version oder Konsole. „Sortieren nach Firmware“ stellt die Ansicht gleich mit um -
   * vorher wirkte es nur innerhalb jedes Tages und sah aus, als täte es nichts */
  const GRUPPEN = {
    tage: { k: (r) => tagVon(r.zeit) || 'ohne Datum', name: (k) => { const d = new Date(k + 'T12:00:00Z'); return isNaN(d) ? k : TAG.format(d); }, reihe: (a, b) => (F.sort === 'alt' ? a.localeCompare(b) : b.localeCompare(a)) },
    fw: { k: (r) => r.fw || '?', name: (k) => (k === '?' ? 'ohne Angabe' : 'Firmware ' + k), reihe: (a, b) => (a === '?') - (b === '?') || (F.sort === 'fwalt' ? vgl(a, b) : vgl(b, a)) },
    ver: { k: (r) => r.v || '?', name: (k) => (k === '?' ? 'ohne Angabe' : 'Version ' + k), reihe: (a, b) => (a === '?') - (b === '?') || vgl(b, a) },
    typ: { k: (r) => r.konsole.typ, name: (k) => (k === '?' ? 'unbekannt' : k), reihe: (a, b) => (TYP_REIHE[a] ?? 9) - (TYP_REIHE[b] ?? 9) },
  };
  const SORT_ANSICHT = { fw: 'fw', fwalt: 'fw', ver: 'ver', modell: 'typ', problem: 'liste', fehler: 'liste', frei: 'liste' };
  function ansichtSetzen(a) { ANSICHT = ANSICHTEN.includes(a) ? a : 'tage'; OFFENE_TAGE.clear(); ansichtKnoepfe(); }
  const STUECK = 100;   /* so viele Zeilen auf einmal - tausend Zeilen machten die Seite träge */
  let STAPEL = new Map();   // Schlüssel -> alle Zeilen einer Gruppe
  let HALTEN = [];   // offene Meldungen beim Neuzeichnen: ihre Zeilen müssen wieder da sein (Prüfung 791)
  let BIS = new Map(), LAGE = '';   // Gruppe -> so viele Zeilen waren schon da; gilt, solange Filter und Ansicht gleich bleiben
  const zeilenAb = (key, ab, bis) => { const rs = STAPEL.get(key) || [], e = Math.min(rs.length, bis); BIS.set(key, Math.max(BIS.get(key) || 0, e)); return rs.slice(ab, e).map(zeile).join('') + (e < rs.length ? `<button type="button" class="btn weiter" data-weiter="${esc(key)}" data-ab="${e}">weitere ${zahl(Math.min(STUECK, rs.length - e))} von ${zahl(rs.length - e)} anzeigen</button>` : ''); };
  const erstes = (key, offenId) => {
    const ids = new Set([offenId, ...HALTEN].filter(Boolean).map(String));
    const i = ids.size ? (STAPEL.get(key) || []).reduce((m, r, j) => (ids.has(String(r.id)) ? j : m), -1) : -1;
    return zeilenAb(key, 0, Math.max(STUECK, BIS.get(key) || 0, i + 1));
  };
  let TAGE = new Map();
  function filterChips() {
    const c = [];
    const chip = (k, t) => c.push(`<span class="chip">${esc(t)} <button type="button" data-chip-weg="${k}" aria-label="Filter „${esc(t)}“ entfernen">×</button></span>`);
    if (F.extra) chip('extra', F.extra.titel);
    if (F.suche) chip('suche', 'Suche: ' + F.suche);
    if (F.erg) chip('erg', ergName(F.erg));
    for (const [k, f] of Object.entries(FELDER)) if (F[k]) chip(k, k === 'ver' || k === 'typ' || k === 'lw' ? (f.name ? f.name(F[k]) : F[k]) : `${f.titel}: ${f.name ? f.name(F[k]) : F[k]}`);
    return c;
  }
  function liste(offenId) {
    auswahlFuellen();
    const lage = [ANSICHT, F.suche, F.erg, F.ans, F.sort, ...Object.keys(FELDER).map((k) => F[k]), F.extra ? F.extra.titel : ''].join('|');
    if (lage !== LAGE) { LAGE = lage; BIS = new Map(); }
    const sort = LISTE_SORT[F.sort] || LISTE_SORT.neu;
    const rows = mitFremden().filter((r) => passt(r)).sort(sort), eigene = (rs) => rs.filter((r) => !r.fremd), anzE = eigene(rows).length, anzF = rows.length - anzE;   /* 08.12.2026: nicht filter(passt) - filter gibt die Zeilennummer als 2. Wert mit, das hob das Archiv ab Zeile 2 auf */
    const archiv = mitFremden().filter((r) => imArchiv(r) && passt(r, true)).length;   /* Prüfung 633: mit den übrigen Filtern */
    const chips = filterChips(), sA = stat(eigene(rows)), mehrN = FELD_MEHR.filter((k) => F[k]).length;
    $('#mehrzahl').textContent = mehrN ? ` · ${mehrN} aktiv` : '';
    $('#aktiv').innerHTML = `<span class="count"><b>${zahl(anzE)}</b> von ${zahl(D.length)} Rückmeldungen${anzE ? ` · ${sA.pt} % 👍` : ''}${anzF ? ` · dazu ${zahl(anzF)} aus fremden Fassungen (zählen nicht mit)` : ''}${F.ans === 'aktuell' ? (ueberAlles() ? ' · auch aus dem Archiv' : ` · Aktuell = die letzten ${AKTUELL_TAGE} Tage und jedes offene 👎`) : ''}${ANSICHT === 'tage' && !['neu', 'alt'].includes(F.sort) ? ' · sortiert innerhalb jedes Tages' : ''}</span>` +
      (archiv ? `<button type="button" class="btn" data-archiv="1">${zahl(archiv)} ältere im Archiv anzeigen</button>` : '') +
      (chips.length ? `<span class="chips">${chips.join('')}<button type="button" class="btn klein" data-chip-weg="alles">Filter zurücksetzen</button></span>` : '');
    STAPEL = new Map();
    if (ANSICHT === 'liste') {
      STAPEL.set('*', rows);
      $('#liste').innerHTML = rows.length ? erstes('*', offenId) : '<div class="hint">Keine Rückmeldung passt zum Filter.</div>';
      return;
    }
    // je Gruppe eine aufklappbare Zeile mit Balken; innen dieselben Zeilen wie in der Liste
    const G = GRUPPEN[ANSICHT] || GRUPPEN.tage;
    TAGE = new Map();
    for (const r of rows) { const k = G.k(r); if (!TAGE.has(k)) TAGE.set(k, []); TAGE.get(k).push(r); }
    for (const [k, rs] of TAGE) STAPEL.set(k, rs);
    const tage = [...TAGE.keys()].sort(G.reihe);
    const max = Math.max(1, ...[...TAGE.values()].map((x) => x.length));
    const offenR = offenId ? mitFremden().find((r) => String(r.id) === String(offenId)) : null, offenTag = offenR ? G.k(offenR) : '';
    const alleAuf = rows.length <= 40 && (F.extra || F.suche || F.erg || F.typ || feldAktiv().length);
    $('#liste').innerHTML = tage.map((k) => {
      const rs = TAGE.get(k), rsE = eigene(rs), st = stat(rsE), g = st.g, b = st.b, f = rsE.filter((r) => r.fehler_liste.length).length;   /* 12.12.2026: 👎 ohne Fehler zählt nicht */
      const fr = rsE.reduce((a, r) => a + (r.prot && r.prot.freigeraeumt_gb > 0 ? r.prot.freigeraeumt_gb : 0), 0);
      const auf = alleAuf || OFFENE_TAGE.has(k) || k === offenTag;
      return `<details class="tag-gr" data-tag="${esc(k)}"${auf ? ' open' : ''}><summary><span class="pf">▸</span><span class="dt">${esc(G.name(k))}</span>` +
        `<span class="tb"><i style="width:${Math.round((rsE.length / max) * 100)}%"></i></span>` +
        `<span class="tz"><span>${zahl(rsE.length)} Meldung${rsE.length === 1 ? '' : 'en'}${rs.length > rsE.length ? ` · ${rs.length - rsE.length} fremd` : ''}</span><span class="g">${zahl(g)} 👍</span><span class="w">${b ? `<b>${b} 👎</b>` : ''}</span>` +
        `<span class="${f ? 'b' : 'sm'}">${f} mit Fehlern</span><span class="sm">${ANSICHT === 'tage' ? fmtGB(fr) + ' frei' : st.n ? st.pt + ' % 👍' : ''}</span></span></summary>` +
        `<div class="inhalt">${auf ? erstes(k, k === offenTag ? offenId : '') : ''}</div></details>`;
    }).join('') || '<div class="hint">Keine Rückmeldung passt zum Filter.</div>';
  }
  document.addEventListener('toggle', (e) => {
    const d = e.target;
    if (!d.matches) return;
    if (d.matches('details.tag-gr')) {
      const k = d.dataset.tag;
      if (d.open) {
        OFFENE_TAGE.add(k);
        const inh = d.querySelector('.inhalt');
        if (!inh.firstChild && STAPEL.has(k)) inh.innerHTML = erstes(k);
      } else OFFENE_TAGE.delete(k);
    } else if (d.matches('details.erl-kl')) URS_AUF = d.open;
    else if (d.matches('details.row') && d.open) {
      const b = d.querySelector('.body');
      if (!b.dataset.ok) { const r = mitFremden().find((x) => String(x.id) === d.dataset.id); if (r) { b.innerHTML = detail(r); b.dataset.ok = '1'; } }
    }
  }, true);

  function kv(a) { return '<div class="kv">' + a.filter((x) => x[1] != null && x[1] !== '').map(([k, v]) => `<div>${k}</div><div>${v}</div>`).join('') + '</div>'; }
  function detail(r) {
    const p = r.prot || {}, k = r.konsole;
    const laufw = esc(k.laufwerk) + (k.laufwerk === 'unklar' ? ` <span class="sm">(${esc(k.kopplung)})</span>` : '');
    const z = (x) => (x == null ? null : esc(x));
    let h = '';
    if (r.wertung === 'problem') {
      const e = eo(r);
      h += `<div class="box full"><h4>Einordnung</h4><div class="${e.k === 'behoben' ? 'g' : e.k === 'kein_fehler' ? '' : 'w'}"><b>${esc(EO_NAME[e.k])}</b>${e.t ? ' – ' + esc(e.t) : ''}</div></div>`;
    }
    h += `<div class="box"><h4>Konsole</h4>${kv([
      ['Modell', z(p.modell_voll || r.m)], ['Typ', esc(k.typ) + (p.reihe ? ` <span class="sm">(${esc(p.reihe)})</span>` : '')], ['Bauform', z(k.bauform)],
      ['Verkauft für', z(k.region)], ['Ab Werk', z(k.ausgabe)], ['Laufwerk jetzt', laufw], ['Kopplung', z(k.kopplung)], ['Firmware', z(r.fw)],
      ['Zusatzspeicher', r.speicher ? (r.speicher.length ? esc(r.speicher.join(', ')) : 'keiner') : null],
      ['Sprache PS5', r.sl ? esc(spracheName(r.sl)) + ` <span class="sm">(${esc(r.sl)})</span>` : null], ['Sprache Gerät', z(r.gl)]])}${k.laufwerk === 'unklar' ? `<div class="sm" style="margin-top:6px">${LAUFW_ERKL}</div>` : ''}</div>`;
    h += `<div class="box"><h4>Jailbreak &amp; Programme</h4>${kv([['Einstieg', z(r.jb_liste.join(', '))], ['Bedienung', z(r.bt_text)], ['ShadowMount', z(r.sm_text)]])}
      <div style="margin-top:7px" class="tags">${r.programme.map((x) => `<span class="tag ${x.quellen.includes('Kachel') ? 'k' : x.quellen.includes('lief') ? 'l' : 'o'}" title="${esc(x.quellen.join(', '))}">${esc(x.name)}</span>`).join('') || `<span class="sm">${r.hat_protokoll && !protokolleFertig ? 'Protokoll wird geladen …' : 'keine erkannt'}</span>`}</div>
      <div class="sm" style="margin-top:5px">blauer Rand = mit Kachel · grüner Rand = lief gerade · gelber Rand = nur Ordner/Daten</div></div>`;
    h += `<div class="box"><h4>Bereinigung</h4>${kv([['Eingegangen', esc(eingang(r.zeit))], ['Art', r.art === 'komplett' ? 'Alles bereinigen' : r.art === 'auswahl' ? 'Selbst auswählen' : r.art === 'sichern' ? 'Sichern' : r.art === 'zurueck' ? 'Zurückholen' : '–'],
      ['Fassung', r.b === 't' ? 'Test (löscht nie)' : r.fremd ? '<span class="w">fremd – nicht von uns gebaut, zählt nicht mit</span>' : 'normal'], ['Version', esc(r.v) + (r.bd ? ` <span class="sm">Bau ${esc(r.bd)}</span>` : '')],
      ['Gefunden', z(r.n)], ['Ausgewählt', r.g != null ? esc(r.g) + (p.ausgewaehlt_gb != null ? ` (${fmtGB(p.ausgewaehlt_gb)})` : '') : null],
      ['Freigeräumt', p.freigeraeumt_gb != null ? `${fmtGB(p.freigeraeumt_gb)} · ${(p.dateien || 0).toLocaleString('de-DE')} Dateien · ${(p.ordner || 0).toLocaleString('de-DE')} Ordner` : null],
      ['Abgebrochen', p.abgebrochen || r.ab ? '<span class="w">ja</span>' : 'nein'], ['Laut App geklappt', r.ok == null ? null : r.ok ? 'ja' : '<span class="b">nein</span>'],
      ['Fehler', z(r.f)], ['Nur teilweise', r.p || null], ['PS4-Schutz', r.ps || null], ['Nicht lesbar', r.u || null]])}
      ${r.bereiche ? `<div class="tags" style="margin-top:7px">${Object.entries(r.bereiche).map(([a, b]) => `<span class="tag">${esc(a)} ${esc(b)}</span>`).join('')}</div>` : ''}</div>`;
    if (r.fehler_liste_alle.length || r.hb_liste.length || r.uz_liste.length || (p.ablauf_fehler || []).length) {
      h += `<div class="box full"><h4>Fehler${eo(r).k === 'kein_fehler' ? ' <span class="sm">(eingeordnet: kein Fehler von PS5 Cleanup – zählt nicht)</span>' : ''}</h4><ul class="plain">${r.fehler_liste_alle.map((e) => `<li><b>${esc(e.code_text)}</b> <span class="sm">· ${esc(e.schritt)} · ${esc(e.art)}${e.ort ? ' · ' + esc(e.ort) : ''} · Code ${esc(e.code)}</span> ×${esc(e.anz)}</li>`).join('')}
        ${(p.ablauf_fehler || []).map((x) => `<li class="b">${esc(x)}</li>`).join('')}</ul>
        ${r.hb_liste.length ? `<div class="sm" style="margin-top:5px">Betroffene Programme: ${r.hb_liste.map((x) => esc(x.text) + ' ×' + esc(x.anz)).join(', ')}</div>` : ''}
        ${r.uz_liste.length ? `<div class="sm">Nicht prüfbare Ordner: ${r.uz_liste.map((x) => esc(x.text) + ' ×' + esc(x.anz)).join(', ')}</div>` : ''}
        ${(p.fehler_zeilen || []).length ? `<details class="sub" style="margin-top:5px"><summary class="btn">Fehlerzeilen aus dem Protokoll (${p.fehler_zeilen.length})</summary><pre>${esc(p.fehler_zeilen.join('\n'))}</pre></details>` : ''}</div>`;
    }
    const sp = p.spiele || [], p4 = p.ps4 || [];
    if (sp.length || p4.length) {
      h += `<div class="box full"><h4>Spiele &amp; Apps (aus dem Protokoll)</h4><div class="grid2">
        <div><div class="sm">PS5 / ShadowMount (${sp.length})</div><ul class="plain">${sp.map((s) => `<li>${esc(s.name)} <span class="sm">${esc(s.id)} · ${esc(s.ort)}${s.spiel_bleibt ? ' · nur Kachel entfernt' : ''}${isHB(s.id) ? ' · Homebrew' : ''}</span></li>`).join('') || '<li class="sm">–</li>'}</ul></div>
        <div><div class="sm">PS4 (${p4.length})</div><ul class="plain">${p4.map((s) => `<li>${esc(s.name)} <span class="sm">${esc(s.id)} · ${esc(s.ort)} · ${esc(s.info)}</span></li>`).join('') || '<li class="sm">–</li>'}</ul></div></div></div>`;
    }
    h += `<div class="box"><h4>Leistung</h4>${kv([['Start bis erstes Bild', p.zeit_start != null ? Math.round(p.zeit_start) + ' ms' : null],
      ['Nachschauen', r.t != null ? esc(r.t) + ' s' : p.zeit_scan != null ? (p.zeit_scan / 1000).toFixed(1) + ' s' : null],
      ['Tastendruck bis Bild', p.zeit_taste != null ? Math.round(p.zeit_taste) + ' ms' : null], ['Bild zeichnen', p.zeit_bild != null ? Math.round(p.zeit_bild) + ' ms' : null],
      ['Höchster Speicher', r.mb != null ? esc(r.mb) + ' MB' : null], ['Speicherbremse', r.sb ? '<span class="w">ja</span>' : r.sb === 0 ? 'nein' : null]])}</div>`;
    h += `<div class="box"><h4>Sonys Titel-Liste</h4>${r.db_liste.length ? kv(r.db_liste.map((x) => [esc(x.text), esc(x.anz)])) : p.appdb ? esc(p.appdb) : '<span class="sm">–</span>'}
      ${p.kein_m2_hinweis ? '<div class="sm w" style="margin-top:6px">Hinweis an den Nutzer: keine M.2 gefunden</div>' : ''}</div>`;
    h += `<div class="box"><h4>Nutzer sagt</h4>${r.gr_text ? `<div class="b">👎 ${esc(r.gr_text)}</div>` : ''}${r.text ? `<div>„${esc(r.text)}"</div>` : '<span class="sm">kein Text</span>'}</div>`;
    if ((p.geloescht || []).length) h += `<div class="box full"><details class="sub"><summary class="btn">Was gelöscht wurde (${p.geloescht.length} Einträge)</summary><ul class="plain" style="margin-top:6px">${p.geloescht.map((x) => `<li>${esc(x)}</li>`).join('')}</ul></details></div>`;
    if (r.hat_protokoll) {
      h += `<div class="box full">${PROT.has(r.id) ? `<details class="sub"><summary class="btn">Ganzes Protokoll anzeigen</summary><pre>${esc(PROT.get(r.id))}</pre></details>` : '<span class="sm">Protokoll wird geladen …</span>'}
        <a class="btn" style="margin-left:6px" href="/protokoll?id=${r.id}" target="_blank" rel="noopener">als Textdatei öffnen</a></div>`;
    }
    return h;
  }

  // ---------- Tabellen (wie bisher, unter „Alle Tabellen wie bisher“)
  function gruppe(fn) { return gruppeVon(D, fn); }
  function stat(rs) { rs = rs.filter((r) => !(r.wertung === 'problem' && eo(r).k === 'kein_fehler')); const n = rs.length, g = rs.filter((r) => r.wertung === 'gut').length; return { n, g, b: n - g, p: pct(g, n), pt: pctT(g, n) }; }   /* NEU 30.11.2026: 👎 ohne Programmfehler zählt nicht (da_Chris86 29.11., #360) */
  // ---------- Sortieren (da_Chris86 26.11.2026: "wie bei Shops ... aufsteigend, absteigend"): je Tabelle ein Auswahlfeld.
  // Einträge sind [Schlüssel, Liste der Rückmeldungen] oder [Kennung, {name, rs: Set}] (Spiele).
  const SORT = new Map();
  const TYP_REIHE = { Original: 0, Slim: 1, Pro: 2 };
  const vnum = (k) => String(k).replace(/^FW /, '').split(/[ .]/).map((x) => (isNaN(x) ? 0 : +x));
  const vgl = (a, b) => { const x = vnum(a), y = vnum(b); for (let i = 0; i < 4; i++) if ((x[i] || 0) !== (y[i] || 0)) return (x[i] || 0) - (y[i] || 0); return 0; };
  const menge = (e) => (Array.isArray(e[1]) ? e[1].length : e[1].rs.size);
  const nam = (e) => String(Array.isArray(e[1]) ? e[0] : e[1].name || e[0]);
  const abc = (a, b) => nam(a).localeCompare(nam(b), 'de', { numeric: true, sensitivity: 'base' });
  const typNr = (e) => { const r = Array.isArray(e[1]) ? e[1][0] : null; return r ? TYP_REIHE[r.konsole.typ] ?? 9 : 9; };
  const fwTeil = (k) => { const m = /FW ([\d.]+)/.exec(k); return m ? m[1] : '0'; };
  const SA = {
    typ: ['nach Typ und Nummer', (a, b) => typNr(a) - typNr(b) || abc(a, b)],
    typfw: ['nach Typ, neueste Firmware zuerst', (a, b) => typNr(a) - typNr(b) || vgl(fwTeil(b[0]), fwTeil(a[0]))],
    neu: ['neueste zuerst', (a, b) => vgl(b[0], a[0])],
    alt: ['älteste zuerst', (a, b) => vgl(a[0], b[0])],
    viel: ['meiste zuerst', (a, b) => menge(b) - menge(a) || abc(a, b)],
    wenig: ['wenigste zuerst', (a, b) => menge(a) - menge(b) || abc(a, b)],
    gut: ['am zufriedensten', (a, b) => stat(b[1]).p - stat(a[1]).p || menge(b) - menge(a)],
    schlecht: ['am unzufriedensten', (a, b) => stat(a[1]).p - stat(b[1]).p || menge(b) - menge(a)],
    daumen: ['meiste 👎', (a, b) => stat(b[1]).b - stat(a[1]).b || menge(b) - menge(a)],
    az: ['A–Z', abc],
    za: ['Z–A', (a, b) => abc(b, a)],
  };
  const SORT_STAT = ['viel', 'wenig', 'gut', 'schlecht', 'daumen', 'az', 'za'];
  function sortiere(id, eintraege, arten) { const w = SORT.get(id), k = arten.includes(w) ? w : arten[0]; return [...eintraege].sort(SA[k][1]); }
  function sortWahl(id, arten, bereich) {
    const w = SORT.get(id), k = arten.includes(w) ? w : arten[0];
    return `<label class="sortw">Sortieren nach <select data-sort="${id}" data-bereich="${bereich}" aria-label="Sortieren">${arten.map((a) => `<option value="${a}"${a === k ? ' selected' : ''}>${SA[a][0]}</option>`).join('')}</select></label>`;
  }
  const kopfzeile = (titel, cap, wahl) => `<div class="ckopf"><div><h3>${titel}</h3>${cap ? `<p class="cap">${cap}</p>` : ''}</div>${wahl || ''}</div>`;
  function tabelle(id, kopf, zeilen, max = 15) {
    const n = zeilen.length;
    const z = zeilen.map((x, i) => (i < max ? x : x.replace('<tr', '<tr data-mehr-zeile="1" hidden')));
    return `<table id="${id}"><thead><tr>${kopf.map((k) => `<th>${k}</th>`).join('')}</tr></thead><tbody>${z.join('') || `<tr><td colspan="${kopf.length}" class="sm">noch keine</td></tr>`}</tbody></table>` +
      (n > max ? `<button type="button" class="btn" style="margin-top:8px" data-mehr="${id}" data-n="${n}">alle ${n} anzeigen</button>` : '');
  }
  function mehr(b) {
    const rs = document.querySelectorAll(`#${b.dataset.mehr} tr[data-mehr-zeile]`);
    const zu = rs[0] && rs[0].hidden;
    rs.forEach((r) => { r.hidden = !zu; });
    b.textContent = zu ? 'weniger anzeigen' : `alle ${b.dataset.n} anzeigen`;
  }
  const balken = (p, c) => `<div class="bar ${c || ''}"><i style="width:${p}%"></i></div>`;
  function statZeile(name, rs, f) {
    const s = stat(rs);
    return `<tr class="click" ${klick(name, f)}><td>${esc(name)}</td><td class="num">${s.n}</td><td class="num g">${s.g}</td><td class="num b">${s.b}</td><td style="width:120px">${balken(s.p)}<span class="sm">${s.pt} %</span></td></tr>`;
  }
  const SK = ['Meldungen', '👍', '👎', 'Zufrieden'];
  const wartetHinweis = () => (protokolleFertig ? '' : '<div class="hint">Die Protokolle werden noch geladen – Angaben daraus fehlen noch.</div>');

  function konsolen() {
    const typen = ['Original', 'Slim', 'Pro'];
    let h = `<div class="hint">Die Modellnummer verrät Typ, Bauform und Verkaufsregion. „Verkauft für" ist die Region, für die Sony die Konsole gebaut hat, nicht der Wohnort. Ob ein Laufwerk dran ist, kommt bei Original aus der Nummer, bei Slim und Pro aus der Kopplung.</div>`;
    h += `<div class="typ">${typen.map((t) => {
      const rs = D.filter((r) => r.konsole.typ === t), s = stat(rs), f = rs.reduce((a, r) => a + (r.f || 0), 0), scan = med(rs.map((r) => r.t));
      return `<div class="t" ${klick('Konsole: ' + t, (r) => r.konsole.typ === t)}><div style="display:flex;justify-content:space-between"><b>${t}</b><span class="sm">${s.n} Meldungen</span></div>
        <div class="big ${s.p >= 95 ? 'g' : s.p < 88 ? 'b' : ''}">${s.pt} %</div><div class="sm">zufrieden</div>
        <div class="row2"><span>Fehler gesamt</span><b>${f}</b></div><div class="row2"><span>ø Nachschauen</span><b>${scan != null ? scan.toFixed(1) + ' s' : '–'}</b></div></div>`;
    }).join('')}</div><div style="height:12px"></div>`;
    const tab2 = (titel, cap, id, kopf, fn, start) => { const m = gruppe(fn), arten = start === 'typ' ? ['typ', ...SORT_STAT] : SORT_STAT; return `<div class="card">${kopfzeile(titel, cap, sortWahl(id, arten, 'konsolen'))}${tabelle(id, [kopf, ...SK], sortiere(id, m, arten).map(([k, rs]) => statZeile(k, rs, (r) => fn(r) === k)))}</div>`; };
    h += `<div class="grid2">${tab2('Typ und Bauform', 'Welche Bauform läuft wie gut', 'tb', 'Typ · Bauform', (r) => r.konsole.typ + ' · ' + r.konsole.bauform, 'typ')}${tab2('Verkaufsregion', 'Für welche Region die Konsole gebaut wurde', 'tr', 'Region', (r) => r.konsole.region)}</div>`;
    h += `<div class="grid2">${tab2('Laufwerk', esc(LAUFW_ERKL), 'tl', 'Typ · Laufwerk', (r) => r.konsole.typ + ' · ' + r.konsole.laufwerk, 'typ')}${tab2('Ausgabe ab Werk', 'Disc Edition oder Digital Edition, aus der vollen Modellnummer', 'ta', 'Typ · Ausgabe', (r) => r.konsole.typ + ' · ' + r.konsole.ausgabe, 'typ')}</div>`;
    const mod = gruppe((r) => r.m);
    const artenM = ['typ', ...SORT_STAT];
    h += `<div class="card">${kopfzeile('Alle Modelle', 'Klick zeigt die Rückmeldungen', sortWahl('tm', artenM, 'konsolen'))}${tabelle('tm', ['Modell', 'Typ', 'Bauform', 'Verkauft für', ...SK], sortiere('tm', mod, artenM).map(([k, rs]) => {
      const kk = rs[0].konsole, s = stat(rs);
      return `<tr class="click" ${klick('Modell ' + k, (r) => r.m === k)}><td><b>${esc(k)}</b></td><td>${esc(kk.typ)}</td><td class="sm">${esc(kk.bauform)}</td><td class="sm">${esc(kk.region)}</td><td class="num">${s.n}</td><td class="num g">${s.g}</td><td class="num b">${s.b}</td><td style="width:120px">${balken(s.p)}<span class="sm">${s.pt} %</span></td></tr>`;
    }))}</div>`;
    $('#a-konsolen').innerHTML = h;
  }

  function fehler() {
    const m = new Map();
    for (const r of D) for (const e of r.fehler_liste) { if (!m.has(e.key)) m.set(e.key, { e, anz: 0, rs: new Set() }); const x = m.get(e.key); x.anz += +e.anz || 1; x.rs.add(r); }
    const top = (rs, fn) => { const c = new Map(); rs.forEach((r) => { const k = fn(r); c.set(k, (c.get(k) || 0) + 1); }); return [...c].sort((a, b) => b[1] - a[1]).map(([k, n]) => `${esc(k)} (${n})`).join(', '); };
    const FS = { anz: ['häufigste zuerst', (a, b) => b.anz - a.anz], meld: ['in den meisten Rückmeldungen', (a, b) => b.rs.size - a.rs.size || b.anz - a.anz],
      az: ['A–Z', (a, b) => a.e.code_text.localeCompare(b.e.code_text, 'de')], selten: ['seltenste zuerst', (a, b) => a.anz - b.anz] };
    const fk = FS[SORT.get('fe')] ? SORT.get('fe') : 'anz';
    const fw = `<label class="sortw">Sortieren nach <select data-sort="fe" data-bereich="fehler" aria-label="Sortieren">${Object.entries(FS).map(([k, [t]]) => `<option value="${k}"${k === fk ? ' selected' : ''}>${t}</option>`).join('')}</select></label>`;
    let h = `<div class="hint">Jeder Fehler mit Anzahl und in wie vielen Rückmeldungen er vorkam. Aufklappen zeigt, auf welchen Konsolen, Firmwares und Versionen er auftritt.</div><div class="card">${kopfzeile('Fehler', '', fw)}`;
    h += [...m.values()].sort(FS[fk][1]).map((x) => {
      const rs = [...x.rs];
      return `<details class="sub fz"><summary><span><b>${esc(x.e.code_text)}</b> <span class="sm">· ${esc(x.e.schritt)} · ${esc(x.e.art)} · ${esc(x.e.code)}</span></span><span class="num b">${x.anz}×</span><span class="num sm">in ${rs.length} Meld.</span></summary>
        <div style="padding:6px 0 4px" class="sm">${kv([['Konsolen', top(rs, (r) => r.konsole.typ)], ['Modelle', top(rs, (r) => r.m)], ['Firmware', top(rs, (r) => r.fw)], ['Versionen', top(rs, (r) => r.v)]])}
        <button type="button" class="btn" style="margin-top:6px" ${klick('Fehler: ' + x.e.code_text + ' (' + x.e.schritt + ' · ' + x.e.art + ')', (r) => r.fehler_liste.some((e) => e.key === x.e.key))}>${rs.length === 1 ? 'Diese Rückmeldung zeigen' : `Diese ${rs.length} Rückmeldungen zeigen`}</button></div></details>`;
    }).join('') || '<span class="sm">noch keine</span>';
    h += '</div>';
    const ab = D.filter((r) => r.prot && r.prot.abgebrochen), grs = gruppe((r) => r.gr_text);
    h += `<div class="grid2"><div class="card"><h3>Abgebrochen</h3><p class="cap">Nutzer hat vor dem Löschen aufgehört · ${ab.length} mal</p>${tabelle('tab', ['Konsole', 'Anzahl'], ['Original', 'Slim', 'Pro'].map((t) => `<tr class="click" ${klick('Abgebrochen · ' + t, (r) => r.prot && r.prot.abgebrochen && r.konsole.typ === t)}><td>${t}</td><td class="num">${ab.filter((r) => r.konsole.typ === t).length}</td></tr>`))}</div>
      <div class="card">${kopfzeile('👎 Was laut Nutzer nicht ging', 'Tipp bei negativer Rückmeldung (ab 1.3)', sortWahl('tg', ['viel', 'az'], 'fehler'))}${tabelle('tg', ['Grund', 'Anzahl'], sortiere('tg', grs, ['viel', 'az']).map(([k, rs]) => `<tr class="click" ${klick('👎 ' + k, (r) => r.gr_text === k)}><td>${esc(k)}</td><td class="num">${rs.length}</td></tr>`))}</div></div>`;
    $('#a-fehler').innerHTML = wartetHinweis() + h;
  }

  function spieleMaps() {
    const p4 = new Map(), p5 = new Map();
    const dazu = (m, s, r) => { if (!m.has(s.id)) m.set(s.id, { name: s.name, rs: new Set(), ort: new Map() }); const x = m.get(s.id); x.rs.add(r); x.ort.set(s.ort, (x.ort.get(s.ort) || 0) + 1); };
    for (const r of D) { const p = r.prot; if (!p) continue; p.ps4.forEach((s) => dazu(p4, s, r)); p.spiele.forEach((s) => dazu(p5, s, r)); }
    return { p4, p5 };
  }
  function spiele() {
    const { p4, p5 } = spieleMaps();
    const zeile5 = (id, x) => `<tr class="click" ${klick(x.name, (r) => r.prot && (r.prot.ps4.some((s) => s.id === id) || r.prot.spiele.some((s) => s.id === id)))}><td>${esc(x.name)}</td><td class="sm">${esc(id)}</td><td class="num">${x.rs.size}</td><td class="sm">${[...x.ort].map(([o, n]) => `${esc(o)} ${n}`).join(', ')}</td></tr>`;
    const AS = ['viel', 'az', 'za'];
    const sortiert = (id, m, f) => sortiere(id, [...m].filter(([k]) => f(k)), AS);
    const s5 = sortiert('t5', p5, (id) => !isHB(id)), sh = sortiert('th', p5, isHB), s4 = sortiert('t4', p4, () => true);
    const sw = (id) => sortWahl(id, AS, 'spiele');
    let h = `<div class="hint">Spiele kennen wir nur, soweit sie im Protokoll stehen: die PS4-Spieleliste und alle Spiele, die gelöscht oder deren Kachel entfernt wurde. Ein Spiel, das niemand angefasst hat, taucht nicht auf. „Meldungen“ heißt: in so vielen Rückmeldungen gesehen.</div>`;
    h += `<div class="grid2"><div class="card">${kopfzeile('PS5-Spiele', s5.length + ' verschiedene', sw('t5'))}${tabelle('t5', ['Spiel', 'Kennung', 'Meldungen', 'wo'], s5.map(([id, x]) => zeile5(id, x)))}</div>
      <div class="card">${kopfzeile('PS4-Spiele', s4.length + ' verschiedene', sw('t4'))}${tabelle('t4', ['Spiel', 'Kennung', 'Meldungen', 'wo'], s4.map(([id, x]) => zeile5(id, x)))}</div></div>`;
    h += `<div class="card">${kopfzeile('Homebrew als Spiel eingebunden', 'Programme, die über ShadowMount wie ein Spiel laufen (Kennung FAKE… oder PPSA9…)', sw('th'))}${tabelle('th', ['Programm', 'Kennung', 'Meldungen', 'wo'], sh.map(([id, x]) => zeile5(id, x)))}</div>`;
    $('#a-spiele').innerHTML = wartetHinweis() + h;
  }

  function programme() {
    const pm = gruppe((r) => r.programme.map((x) => x.name));
    const quel = (rs, name) => { const c = {}; rs.forEach((r) => { const p = r.programme.find((x) => x.name === name); (p ? p.quellen : []).forEach((q) => { c[q] = (c[q] || 0) + 1; }); }); return Object.entries(c).map(([q, n]) => `${q} ${n}`).join(', '); };
    let h = `<div class="hint">Programme kommen aus vier Quellen: Kachel im Menü, lief gerade (beim Senden oder vor dem Löschen beendet), Ordner ohne Kachel, private Daten eines Programms. Pro Meldung wird jedes Programm einmal gezählt.</div>`;
    h += `<div class="card">${kopfzeile('Programme', pm.size + ' verschiedene · in wie vielen Meldungen gesehen', sortWahl('tp', ['viel', 'wenig', 'az', 'za'], 'programme'))}${tabelle('tp', ['Programm', 'Meldungen', 'Anteil', 'woher bekannt'], sortiere('tp', pm, ['viel', 'wenig', 'az', 'za']).map(([k, rs]) => `<tr class="click" ${klick('Programm: ' + k, (r) => r.programme.some((x) => x.name === k))}><td><b>${esc(k)}</b></td><td class="num">${rs.length}</td><td style="width:110px">${balken(pct(rs.length, D.length), 'a')}</td><td class="sm">${esc(quel(rs, k))}</td></tr>`))}</div>`;
    const einfach = (id, t, fn, cap) => { const m = gruppe(fn); return `<div class="card">${kopfzeile(t, cap, sortWahl(id, SORT_STAT, 'programme'))}${tabelle(id, ['', ...SK], sortiere(id, m, SORT_STAT).map(([k, rs]) => statZeile(k, rs, (r) => [].concat(fn(r) ?? []).includes(k))))}</div>`; };
    h += `<div class="grid2">${einfach('tj', 'Jailbreak-Einstieg', (r) => r.jb_liste)}${einfach('tz', 'Zusatzspeicher', (r) => (r.speicher == null ? null : r.speicher.length ? r.speicher.join(' + ') : 'keiner'))}</div>`;
    h += `<div class="grid2">${einfach('ts', 'ShadowMount beim Nachschauen', (r) => r.sm_text)}${einfach('tbt', 'Bedienung', (r) => r.bt_text, 'wird ab 1.4 erfasst')}</div>`;
    $('#a-programme').innerHTML = wartetHinweis() + h;
  }

  function versionen() {
    const vk = (r) => (r.v || '?') + (r.b === 't' ? ' · Test-Fassung' : '');
    const v = gruppe(vk), fw = gruppe((r) => r.fw), tf = gruppe((r) => r.konsole.typ + ' · FW ' + r.fw);
    const AV = ['neu', 'alt', ...SORT_STAT.filter((x) => x !== 'az' && x !== 'za')];
    let h = `<div class="grid2"><div class="card">${kopfzeile('Versionen', 'Wird es mit jeder Version besser?', sortWahl('tv', AV, 'versionen'))}${tabelle('tv', ['Version', ...SK], sortiere('tv', v, AV).map(([k, rs]) => statZeile(k, rs, (r) => vk(r) === k)))}</div>`;
    h += `<div class="card">${kopfzeile('Firmware', 'Stand der Konsole beim Senden, gezählt nach Meldungen', sortWahl('tf', AV, 'versionen'))}${tabelle('tf', ['Firmware', ...SK], sortiere('tf', fw, AV).map(([k, rs]) => statZeile('FW ' + k, rs, (r) => r.fw === k)))}</div></div>`;
    const AX = ['typfw', ...SORT_STAT.filter((x) => x !== 'az' && x !== 'za')];
    h += `<div class="card">${kopfzeile('Konsole × Firmware', 'Wo häufen sich Probleme', sortWahl('tx', AX, 'versionen'))}${tabelle('tx', ['Konsole · Firmware', ...SK], sortiere('tx', tf, AX).map(([k, rs]) => statZeile(k, rs, (r) => r.konsole.typ + ' · FW ' + r.fw === k)))}</div>`;
    $('#a-versionen').innerHTML = h;
  }

  function leistung() {
    const typen = ['Original', 'Slim', 'Pro'];
    const z = (f, d = 0, e = '') => typen.map((t) => { const a = med(D.filter((r) => r.konsole.typ === t).map(f)); return `<td class="num">${a == null ? '–' : a.toFixed(d) + e}</td>`; }).join('');
    let h = `<div class="card"><h3>Leistung je Konsole</h3><p class="cap">Median aus allen Rückmeldungen mit Messwert</p><table><thead><tr><th></th>${typen.map((t) => `<th class="num">${t}</th>`).join('')}</tr></thead><tbody>
      <tr><td>Start bis erstes Bild</td>${z((r) => r.prot && r.prot.zeit_start, 0, ' ms')}</tr>
      <tr><td>Nachschauen</td>${z((r) => r.t, 1, ' s')}</tr>
      <tr><td>Tastendruck bis Bild</td>${z((r) => r.prot && r.prot.zeit_taste, 0, ' ms')}</tr>
      <tr><td>Bild zeichnen</td>${z((r) => r.prot && r.prot.zeit_bild, 0, ' ms')}</tr>
      <tr><td>Höchster Speicher</td>${z((r) => r.mb, 0, ' MB')}</tr>
      <tr><td>Gefundene Einträge</td>${z((r) => r.n, 0)}</tr>
      <tr><td>Freigeräumt pro Bereinigung</td>${z((r) => r.prot && r.prot.freigeraeumt_gb, 1, ' GB')}</tr></tbody></table></div>`;
    const fr = D.filter((r) => r.prot && r.prot.freigeraeumt_gb != null);
    h += `<div class="grid2"><div class="card"><h3>Wie viel wird freigeräumt</h3><p class="cap">${fr.length} Bereinigungen</p>${tabelle('tfr', ['Menge', 'Bereinigungen', ''], STUFEN.map(([n, a, b]) => { const rs = fr.filter((r) => r.prot.freigeraeumt_gb >= a && r.prot.freigeraeumt_gb < b); return `<tr class="click" ${klick('Freigeräumt ' + n, (r) => r.prot && r.prot.freigeraeumt_gb != null && r.prot.freigeraeumt_gb >= a && r.prot.freigeraeumt_gb < b)}><td>${n}</td><td class="num">${rs.length}</td><td style="width:140px">${balken(pct(rs.length, fr.length), 'a')}</td></tr>`; }))}</div>`;
    h += `<div class="card"><h3>Auffällig langsam</h3><p class="cap">Nachschauen über 60 Sekunden oder Speicherbremse</p>${tabelle('tla', ['', 'Anzahl'], [
      `<tr class="click" ${klick('Nachschauen über 60 s', (r) => r.t > 60)}><td>Nachschauen über 60 s</td><td class="num">${D.filter((r) => r.t > 60).length}</td></tr>`,
      `<tr class="click" ${klick('Speicherbremse aktiv', (r) => r.sb)}><td>Speicherbremse aktiv</td><td class="num">${D.filter((r) => r.sb).length}</td></tr>`])}</div></div>`;
    $('#a-leistung').innerHTML = wartetHinweis() + h;
  }
  const STUFEN = [['unter 1 GB', 0, 1], ['1–10 GB', 1, 10], ['10–100 GB', 10, 100], ['100–500 GB', 100, 500], ['über 500 GB', 500, 1e12]];

  // ---------- NEU 09.12.2026: je Reiter 3 Kennzahlen und die wichtigsten Karten (nur Daten aus Rückmeldung und Protokoll)
  function sKonsolen() {
    filterWeg('#s-konsolen');
    const n = D.length, typ = (t) => D.filter((r) => r.konsole.typ === t).length, o = typ('Original'), s = typ('Slim'), p = typ('Pro'), at = o + s + p;
    const mit = D.filter((r) => lw(r) === 'mit').length, ohne = D.filter((r) => lw(r) === 'ohne').length, un = D.filter((r) => lw(r) === 'unklar').length, g = mit + ohne + un;
    const sp = D.filter((r) => r.speicher != null), spAnt = (k) => pctT(sp.filter((r) => [].concat(speicherVon(r)).includes(k)).length, sp.length);
    const bau = gruppeVon(D, (r) => (r.konsole.typ === '?' ? null : r.konsole.typ + ' · ' + r.konsole.bauform));
    let h = reiterKopf('Konsolen', `aus Modellnummer, Laufwerks-Kopplung, Sprache und Protokoll · ${zahl(n)} Meldungen`);
    h += kzBlock([['Original · Slim · Pro', `${pctT(o, at)} · ${pctT(s, at)} · ${pctT(p, at)} %`, `${zahl(o)} · ${zahl(s)} · ${zahl(p)} Meldungen`],
      ['Mit Laufwerk', `${pctT(mit, g)} %`, `${zahl(mit)} von ${zahl(g)} · ${zahl(un)} unklar`],
      ['Zusatzspeicher', `${spAnt('USB-Laufwerk')} % USB`, `M.2 ${spAnt('M.2')} % · erweitert ${spAnt('erweiterter Speicher (PS4)')} % · nichts ${spAnt('nichts')} % · ${zahl(sp.length)} mit Angabe`]]);
    h += `<div class="karten">${konsolenKarten(false).join('')}` +
      karte({ t: 'Bauform', h: 'aus der Modellnummer', zeilen: meiste(bau).map(([k, rs]) => anteil(k, rs.length, n, 'bar', (r) => r.konsole.typ + ' · ' + r.konsole.bauform === k)) }) +
      karte({ t: 'Zufriedenheit je Typ', h: 'Anteil 👍 (👎 ohne Programmfehler zählt nicht)', zeilen: ['Original', 'Slim', 'Pro'].map((t) => zuf(t, D.filter((r) => r.konsole.typ === t), (r) => r.konsole.typ === t)) }) + '</div>';
    $('#s-konsolen').innerHTML = h;
  }
  function sFehler() {
    const mitF = D.filter((r) => r.fehler_liste.length), u = ursachenListe();
    const akt = VERS_AUF.filter((v) => AKTUELL.has(v));
    const aktF = mitF.filter((r) => AKTUELL.has(r.v));
    const haeufig = new Map();
    for (const r of D) for (const e of r.fehler_liste) { const k = e.code_text + ' · ' + e.art; if (!haeufig.has(k)) haeufig.set(k, { rs: new Set(), vs: new Set() }); haeufig.get(k).rs.add(r); if (r.v) haeufig.get(k).vs.add(r.v); }
    const hz = [...haeufig].sort((a, b) => b[1].rs.size - a[1].rs.size || a[0].localeCompare(b[0], 'de')).slice(0, 6);
    const maxH = hz.length ? hz[0][1].rs.size : 1;
    const mitGrR = D.filter((r) => r.gr_text && r.wertung === 'problem'), grs = gruppeVon(mitGrR, (r) => r.gr_text), mitGr = mitGrR.length;   /* 12.12.2026: „kein Fehler“ gilt als 👍 */
    const offU = gruppeVon(D.filter((r) => eoOffen(r) && !wartet(r)), (r) => r.gr_text || 'ohne Grund').size;   /* 15.12.2026: nur offene 👎 */
    let h = reiterKopf('Fehler', 'aus der Fehlerliste jeder Meldung und dem 👎-Grund');
    h += kzBlock([['Meldungen mit Fehlern', zahl(mitF.length), `${pctT(mitF.length, D.length)} % aller Meldungen`],
      [akt.length ? `In ${akt.join(' und ')}` : 'In den aktuellen Versionen', zahl(aktF.length), akt.map((v) => `${v}: ${aktF.filter((r) => r.v === v).length}`).join(' · ')],
      ['Ursachen', `${offU} offen`, `${u.offen.length} vorgemerkt · ${u.erledigt.length} erledigt`]]);
    h += '<div class="karten">' +
      karte({ t: 'Meldungen mit Fehler je Version', h: 'Anteil an allen Meldungen der Version', zeilen: VERS_AUF.map((v) => { const rs = D.filter((r) => r.v === v), f = rs.filter((r) => r.fehler_liste.length).length; return anteil(v, f, rs.length, 'warn', (r) => r.v === v && r.fehler_liste.length > 0, `${f} von ${zahl(rs.length)} · ${pctT(f, rs.length)} %`); }) }) +
      karte({ t: 'Häufigste Fehler', h: 'nach Zahl der Meldungen · in welchen Versionen', zeilen: hz.map(([k, x]) => { const ids = new Set([...x.rs].map((r) => r.id)); return { name: k, wert: `${x.rs.size} Meld. · ${[...x.vs].sort(vgl).join(', ')}`, teile: [[pct(x.rs.size, maxH), 'warn']], f: (r) => ids.has(r.id), titel: 'Fehler: ' + k }; }) }) +
      karte({ t: 'Was Nutzer bei 👎 angaben', h: `Auswahl im 👎-Formular (seit 1.3) · ${mitGr} Meldungen mit Grund`, zeilen: meiste(grs).map(([k, rs]) => anteil(k, rs.length, mitGr, 'warn', (r) => r.gr_text === k, String(rs.length))) }) + '</div>';
    $('#s-fehler').innerHTML = h;
  }
  function sSpiele() {
    const { p4, p5 } = spieleMaps();
    const konsP4 = D.filter((r) => r.prot && r.prot.ps4.length).length;
    const n5 = [...p5.keys()].filter((id) => !isHB(id)), hb = [...p5.keys()].filter(isHB);
    const topK = (m, f, anz) => { const z = [...m].filter(([id]) => f(id)).sort((a, b) => b[1].rs.size - a[1].rs.size || String(a[1].name).localeCompare(String(b[1].name), 'de')).slice(0, anz); const max = z.length ? z[0][1].rs.size : 1;
      return z.map(([id, x]) => ({ name: !x.name || x.name === id ? `${id} (Name fehlt)` : `${x.name} · ${id}`, wert: meldungen(x.rs.size), teile: [[pct(x.rs.size, max), 'bar']], f: (r) => r.prot && (r.prot.ps4.some((s) => s.id === id) || r.prot.spiele.some((s) => s.id === id)), titel: x.name })); };
    const ort = new Map(); let alleS = 0;
    for (const r of D) for (const s of (r.prot ? r.prot.spiele : [])) { ort.set(s.ort, (ort.get(s.ort) || 0) + 1); alleS++; }
    let h = reiterKopf('Spiele', 'aus dem Protokoll: PS4-Spieleliste und jedes angefasste ShadowMount-Spiel') + wartetHinweis();
    h += kzBlock([['PS4-Spiele', zahl(p4.size), `verschiedene · in ${meldungen(konsP4)}`], ['PS5-Kennungen', zahl(n5.length), 'Spiele und Apps, gelöscht oder Kachel entfernt'], ['Homebrew als Spiel', zahl(hb.length), 'Kennung FAKE… oder PPSA9…']]);
    h += '<div class="karten">' + karte({ t: 'Häufigste PS4-Spiele', h: 'in wie vielen Meldungen gesehen', zeilen: topK(p4, () => true, 8) }) +
      karte({ t: 'Häufigste PS5-Kennungen', h: 'gelöscht oder Kachel entfernt', zeilen: topK(p5, (id) => !isHB(id), 8) }) +
      karte({ t: 'Homebrew als Spiel', h: 'über ShadowMount eingebunden', zeilen: topK(p5, isHB, 8) }) +
      karte({ t: 'Wo ShadowMount-Spiele liegen', h: `${zahl(alleS)} angefasste Spiele`, zeilen: [...ort].sort((a, b) => b[1] - a[1]).map(([k, n]) => anteil(k === '?' ? 'unbekannt' : k === 'intern' ? 'interne SSD' : k, n, alleS, 'bar', (r) => r.prot && r.prot.spiele.some((s) => s.ort === k), null)) }) + '</div>';
    $('#s-spiele').innerHTML = h;
  }
  function sProgramme() {
    const n = D.length;
    const pm = gruppeVon(D, (r) => r.programme.map((x) => x.name).filter((x) => !KEIN_PROGRAMM.has(String(x).toLowerCase())));
    const bt = D.filter((r) => r.bt_text), btN = (t) => bt.filter((r) => r.bt_text === t).length;
    const smA = D.filter((r) => r.sm_text), smMit = smA.filter((r) => r.sm === 1 || r.sm === 2).length;
    // „Browserspeicher“ steht auf fast jeder Konsole (Spur im Browser, kein eigener Einstieg) - getrennt genannt, nicht mitgezählt
    const BS = 'Browserspeicher', einst = (r) => r.jb_liste.filter((j) => j !== BS);
    const mitJb = D.filter((r) => einst(r).length), jb = gruppeVon(mitJb, einst), jbTop = meiste(jb)[0], nBs = D.filter((r) => r.jb_liste.includes(BS)).length;
    let h = reiterKopf('Programme & Jailbreak', 'aus dem Protokoll: Kacheln, laufende Programme, Ordner und Daten') + wartetHinweis();
    h += kzBlock([['Bedienung', `App ${pctT(btN('App'), bt.length)} %`, `ELF ${pctT(btN('ELF-Oberfläche'), bt.length)} % · nur Browser ${btN('nur Browser')} · ${zahl(bt.length)} mit Angabe`],
      ['ShadowMount mit Spielen', `${pctT(smMit, smA.length)} %`, `${zahl(smMit)} von ${zahl(smA.length)} Meldungen mit Angabe`],
      ['Häufigster Einstieg', jbTop ? `${jbTop[0]} ${pctT(jbTop[1].length, mitJb.length)} %` : '–', jbTop ? `${zahl(jbTop[1].length)} von ${zahl(mitJb.length)} Meldungen mit Angabe` : '']]);
    h += '<div class="karten">' +
      karte({ t: 'Häufigste Programme', h: 'in wie vielen Meldungen · Ordnernamen wie „downloads“ ausgeblendet', zeilen: meiste(pm).slice(0, 10).map(([k, rs]) => ({ ...anteil(k, rs.length, n, 'bar', (r) => r.programme.some((x) => x.name === k)), titel: 'Programm: ' + k })) }) +
      karte({ t: 'Jailbreak-Einstieg', h: `mehrere je Konsole möglich · ${zahl(mitJb.length)} mit Angabe · „${BS}“ (in ${meldungen(nBs)}) nicht mitgezählt`, zeilen: meiste(jb).map(([k, rs]) => anteil(k, rs.length, mitJb.length, 'okBar', (r) => r.jb_liste.includes(k), null)) }) +
      karte({ t: 'ShadowMount beim Nachschauen', h: 'Zustand, den PS5 Cleanup vorfand', zeilen: meiste(gruppeVon(smA, (r) => r.sm_text)).map(([k, rs]) => anteil(k, rs.length, smA.length, 'bar', (r) => r.sm_text === k, null)) }) +
      karte({ t: 'Bedienung', h: `seit 1.4 erfasst · ${zahl(bt.length)} Meldungen`, zeilen: meiste(gruppeVon(bt, (r) => r.bt_text)).map(([k, rs]) => anteil(k, rs.length, bt.length, 'okBar', (r) => r.bt_text === k, null)) }) + '</div>';
    $('#s-programme').innerHTML = h;
  }
  function sVersionen() {
    const neueste = VERS_AUF[VERS_AUF.length - 1];
    const fw = gruppeVon(D, (r) => r.fw || null), fwTop = meiste(fw);
    const haupt = gruppeVon(D, (r) => (r.fw ? String(r.fw).split('.')[0] + '.x' : null));
    const hz = [...haupt].sort((a, b) => vgl(b[0], a[0]));
    const schwach = hz.filter(([, rs]) => rs.length >= 5).map(([k, rs]) => [k, stat(rs)]).sort((a, b) => a[1].p - b[1].p)[0];
    let h = reiterKopf('Versionen & Firmware', 'Version von PS5 Cleanup und Firmware der Konsole · Anteil 👍');
    h += kzBlock([['Neueste Version mit Meldungen', neueste ? `${neueste} · ${stat(D.filter((r) => r.v === neueste)).pt} %` : '–', neueste ? `${zahl(D.filter((r) => r.v === neueste).length)} Meldungen` + (NEUESTE && vgl(NEUESTE, neueste) > 0 ? ` · ${NEUESTE} noch ohne 3 Meldungen` : '') : ''],
      ['Häufigste Firmware', fwTop[0] ? fwTop[0][0] : '–', fwTop[0] ? `${meldungen(fwTop[0][1].length)} · ${pctT(fwTop[0][1].length, D.length)} %` : ''],
      ['Am wenigsten zufrieden', schwach ? `${schwach[0]} · ${schwach[1].pt} %` : '–', schwach ? `Firmware-Hauptversion · ${schwach[1].n} Meldungen` : '']]);
    /* NEU 15.12.2026 (da_Chris86: „warum bleiben die Leute auf einer älteren Version“): seit die neueste Version erschienen ist (erste echte
     * Meldung damit) - wie viele Meldungen kamen noch von älteren Versionen, und wie viele davon hatten den Update-Hinweis im Protokoll */
    const relZeit = NEUESTE ? D.filter((r) => r.v === NEUESTE && r.b === 'r').map((r) => String(r.zeit)).sort()[0] : null;
    const seitRel = relZeit ? D.filter((r) => String(r.zeit) >= relZeit && r.b === 'r') : [];
    const altV = seitRel.filter((r) => r.v && vgl(r.v, NEUESTE) < 0), altP = altV.filter((r) => r.prot), altH = altP.filter((r) => r.prot.update_hinweis);   /* Prüfung 678 P3-8 */
    const altJe = [...gruppeVon(altV, (r) => r.v)].sort((a, b) => vgl(b[0], a[0]));
    const updKarte = relZeit ? karte({ t: 'Alte Version trotz Update-Hinweis',
      h: `seit ${NEUESTE} (${String(relZeit).slice(8, 10)}.${String(relZeit).slice(5, 7)}.): ${zahl(altV.length)} von ${zahl(seitRel.length)} Meldungen (${pctT(altV.length, seitRel.length)} %) · ${zahl(altH.length)} von ${zahl(altP.length)} mit Protokoll hatten den Hinweis`,
      zeilen: altJe.map(([v, rs]) => ({ name: v, wert: `${meldungen(rs.length)} · ${rs.filter((r) => r.prot && r.prot.update_hinweis).length} mit Hinweis`,
        teile: [[pct(rs.length, seitRel.length), 'warn']], f: (r) => r.v === v && String(r.zeit) >= relZeit && r.b === 'r', titel: `Version ${v} seit ${NEUESTE}` })) }) : '';
    h += '<div class="karten">' + updKarte +
      karte({ t: 'Versionen', h: 'Zufriedenheit je Version · unter 85 % gelb', zeilen: [...gruppeVon(D, (r) => r.v || null)].sort((a, b) => vgl(b[0], a[0])).map(([k, rs]) => zuf(k, rs, (r) => r.v === k, 85)) }) +
      karte({ t: 'Häufigste Firmware', h: 'Zufriedenheit je Firmware · die 8 häufigsten', zeilen: fwTop.slice(0, 8).map(([k, rs]) => zuf('FW ' + k, rs, (r) => r.fw === k)) }) +
      karte({ t: 'Firmware-Hauptversion', h: 'unter 85 % gelb hervorgehoben', zeilen: hz.map(([k, rs]) => zuf(k, rs, (r) => r.fw && String(r.fw).split('.')[0] + '.x' === k, 85)) }) + '</div>';
    $('#s-versionen').innerHTML = h;
  }
  function sLeistung() {
    /* 15.12.2026: Median nur aus Läufen ohne USB-Laufwerk - mit USB dauert das Nachschauen etwa doppelt so lang, und der Anteil mit USB
     * stieg von Version zu Version; so sah 1.8 langsamer aus als 1.5, obwohl derselbe Mitschnitt in 1.5 bis 1.9 gleich schnell läuft */
    const ohneUsb = (r) => r.t > 0 && Array.isArray(r.speicher) && !r.speicher.includes('USB');   /* 0 s = alte Meldung ohne Messung */
    const vs = VERS_AUF.filter((v) => D.filter((r) => r.v === v && ohneUsb(r)).length >= 10);   /* unter 10 Läufen kein fairer Vergleich (1.1-1.3: ohne Speicher-Angabe) */
    const je = vs.map((v) => { const rs = D.filter((r) => r.v === v && ohneUsb(r)); return { v, a: med(rs.map((r) => r.t)), l: D.filter((r) => r.v === v && r.t > 60).length }; });
    const maxA = Math.max(1, ...je.map((x) => x.a || 0));
    const letzte = je[je.length - 1], erste = je[0];
    const ueber = D.filter((r) => r.t > 60), aeltAkt = VERS_AUF.find((v) => AKTUELL.has(v));
    const typen = ['Original', 'Slim', 'Pro'];
    const jeTyp = (f, d, e) => typen.map((t) => { const a = med(D.filter((r) => r.konsole.typ === t).map(f)); return a == null ? '–' : komma(a, d); }).join(' · ') + e;
    const fr = D.filter((r) => r.prot && r.prot.freigeraeumt_gb != null);
    let h = reiterKopf('Leistung', 'Messwerte aus Rückmeldung und Protokoll · Median (typischer Wert, Ausreißer verzerren ihn nicht)') + wartetHinweis();
    h += kzBlock([[letzte ? `Nachschauen ${letzte.v} (ohne USB)` : 'Nachschauen', letzte ? komma(letzte.a) + ' s' : '–', erste && erste !== letzte ? `${erste.v} waren es ${komma(erste.a)} s` : ''],
      ['Über 60 s', `${ueber.length} Läufe`, aeltAkt ? `seit ${aeltAkt} nur ${ueber.filter((r) => vgl(r.v || '0', aeltAkt) >= 0).length}` : ''],
      ['Speicherbremse', `${D.filter((r) => r.sb).length}×`, `in ${zahl(D.length)} Meldungen`]]);
    h += '<div class="karten">' +
      karte({ t: 'Nachschauen je Version', h: 'Median ohne USB-Laufwerk (es bremst etwa 2×) · Läufe über 60 s: alle', zeilen: je.map((x) => ({ name: x.v, wert: `${komma(x.a)} s · ${x.l}× über 60 s`, teile: [[pct(x.a, maxA), 'bar']], f: (r) => r.v === x.v && r.t > 60, titel: `Version ${x.v} · Nachschauen über 60 s` })) }) +
      karte({ t: 'Je Konsole', h: 'Original · Slim · Pro', zeilen: [
        { name: 'Start bis erstes Bild', wert: jeTyp((r) => r.prot && r.prot.zeit_start, 0, ' ms') }, { name: 'Nachschauen', wert: jeTyp((r) => r.t, 1, ' s') },
        { name: 'Tastendruck bis Bild', wert: jeTyp((r) => r.prot && r.prot.zeit_taste, 0, ' ms') }, { name: 'Höchster Speicher', wert: jeTyp((r) => r.mb, 1, ' MB') },
        { name: 'Gefundene Einträge', wert: jeTyp((r) => r.n, 0, '') }] }) +
      karte({ t: 'Wie viel freigeräumt wird', h: `${zahl(fr.length)} Bereinigungen`, zeilen: STUFEN.map(([n, a, b]) => anteil(n, fr.filter((r) => r.prot.freigeraeumt_gb >= a && r.prot.freigeraeumt_gb < b).length, fr.length, 'okBar',
        (r) => r.prot && r.prot.freigeraeumt_gb != null && r.prot.freigeraeumt_gb >= a && r.prot.freigeraeumt_gb < b, null)) }) + '</div>';
    $('#s-leistung').innerHTML = h;
  }

  // ---------- Reiter, Bedienung
  function tab(t) {
    document.querySelectorAll('#tabs button').forEach((b) => { const an = b.dataset.t === t; b.classList.toggle('on', an); b.setAttribute('aria-selected', an); });
    document.querySelectorAll('.panel').forEach((p) => p.classList.toggle('on', p.id === 'p-' + t));
  }
  function alles() {
    FILTER = new Map(); fz = 0;
    const vers = [...new Set(D.map((r) => r.v).filter(Boolean))].sort((a, b) => vgl(b, a));
    // Prüfung 633: nur Versionen mit mindestens 3 Meldungen - eine einzelne Meldung mit erfundener Nummer schiebt nichts ins Archiv
    const anz = new Map(); D.forEach((r) => { if (r.v) anz.set(r.v, (anz.get(r.v) || 0) + 1); });
    const fest = vers.filter((v) => anz.get(v) >= 3).slice(0, 2);
    VERS_AUF = vers.filter((v) => anz.get(v) >= 3).reverse();
    // 08.12.2026 (da_Chris86: #1166 fehlte unter Aktuell): eine frisch veröffentlichte Version mit noch weniger als 3 Meldungen gehört
    // trotzdem zu Aktuell - alles, was neuer ist als die neueste Version mit 3 Meldungen (schiebt selbst nichts ins Archiv)
    AKTUELL = new Set([...(fest.length ? vers.filter((v) => vgl(v, fest[0]) > 0) : []), ...fest]);
    auswahlRang();
    // ein aktiver Klick-Filter behält seine Bedingung (die Funktion), nur die Nummer ist neu
    kpis(); brauchtDich(); ursachen(); versionenKarte(); blick(); liste();
    sKonsolen(); sFehler(); sSpiele(); sProgramme(); sVersionen(); sLeistung();
    konsolen(); fehler(); spiele(); programme(); versionen(); leistung();
  }
  document.addEventListener('click', (e) => {
    const el = e.target.closest('[data-f],[data-mehr],[data-chip-weg],[data-archiv],[data-weiter],[data-blick-auf],[data-meldung],[data-thema-wahl],[data-ansicht],[data-teil-knopf],#tabs button');
    if (!el) return;
    if (el.matches('#tabs button')) tab(el.dataset.t);
    else if (el.dataset.themaWahl) { thema(el.dataset.themaWahl); merke('ps5c_thema', el.dataset.themaWahl); }
    else if (el.dataset.ansicht) { ansichtSetzen(el.dataset.ansicht); merke('ps5c_ansicht', ANSICHT); liste(); }
    else if (el.dataset.meldung) zeigeMeldung(el.dataset.meldung);
    else if (el.dataset.teilKnopf) {
      const xs = document.querySelectorAll(`[data-teil="${el.dataset.teilKnopf}"]`), zeigen = xs.length > 0 && xs[0].hidden;
      xs.forEach((x) => { x.hidden = !zeigen; });
      el.textContent = zeigen ? 'weniger anzeigen' : `alle ${el.dataset.n} anzeigen`;
    }
    else if (el.dataset.archiv) { F.ans = ''; $('#fAns').value = ''; liste(); }
    else if (el.dataset.weiter != null) { const k = el.dataset.weiter, ab = Number(el.dataset.ab); el.insertAdjacentHTML('beforebegin', zeilenAb(k, ab, ab + STUECK)); el.remove(); }
    else if (el.dataset.blickAuf) { const k = el.dataset.blickAuf; if (BLICK.auf.has(k)) BLICK.auf.delete(k); else BLICK.auf.add(k); blick(); sKonsolen(); }
    else if (el.dataset.chipWeg) {
      const k = el.dataset.chipWeg;
      if (k === 'alles') { felderLeeren(); F.extra = null; } else if (k === 'extra') F.extra = null;
      else if (k === 'suche') { F.suche = ''; $('#suche').value = ''; } else if (k === 'erg') { F.erg = ''; $('#fErg').value = ''; }
      else if (FELDER[k]) { F[k] = ''; $('#' + FELDER[k].id).value = ''; }
      liste();
    }
    else if (el.dataset.mehr) mehr(el);
    else if (el.dataset.f) { e.preventDefault(); zeigeGefiltert(el.dataset.f); }
  });
  // Klick-Zeilen sind auch mit der Tastatur erreichbar (Enter oder Leertaste)
  document.addEventListener('keydown', (e) => {
    if ((e.key === 'Enter' || e.key === ' ') && e.target.matches && e.target.matches('[data-f]:not(button)')) { e.preventDefault(); zeigeGefiltert(e.target.dataset.f); }
  });
  $('#suche').addEventListener('input', (e) => { F.suche = e.target.value.trim(); if (F.suche) tab('liste'); liste(); });
  $('#fAns').addEventListener('change', (e) => { F.ans = e.target.value; liste(); });
  $('#fErg').addEventListener('change', (e) => { F.erg = e.target.value; liste(); });
  for (const [k, f] of Object.entries(FELDER)) $('#' + f.id).addEventListener('change', (e) => { F[k] = e.target.value; liste(); });
  $('#fSort').addEventListener('change', (e) => {
    F.sort = LISTE_SORT[e.target.value] ? e.target.value : 'neu';
    ansichtSetzen(SORT_ANSICHT[F.sort] || (ANSICHT === 'liste' ? 'liste' : 'tage'));
    liste();
  });
  document.addEventListener('change', (e) => {
    const s = e.target;
    if (!s.matches || !s.matches('select[data-klein]')) return;
    const w = s.dataset.klein;
    if (w === 'ursachen') { URS_SORT = s.value; ursachen(); } else if (w === 'b_sort') { BLICK.sort = s.value; blick(); }
    else if (w === 'b_ver') { BLICK.ver = s.value; blick(); } else if (w === 'b_tage') { BLICK.tage = s.value; blick(); }
    const neu = document.querySelector(`select[data-klein="${w}"]`); if (neu) neu.focus();
  });
  // Sortier-Auswahl der Tabellen: nur den betroffenen Reiter neu zeichnen (offene "alle anzeigen" bleiben dort zu)
  const BEREICHE = { konsolen: () => konsolen(), fehler: () => fehler(), spiele: () => spiele(), programme: () => programme(), versionen: () => versionen() };
  document.addEventListener('change', (e) => {
    const s = e.target;
    if (!s.matches || !s.matches('select[data-sort]')) return;
    SORT.set(s.dataset.sort, s.value);
    const f = BEREICHE[s.dataset.bereich]; if (f) f();
    const neu = document.querySelector(`select[data-sort="${s.dataset.sort}"]`); if (neu) neu.focus();
  });
  window.addEventListener('hashchange', oeffneAnker);
  lade();
})();
