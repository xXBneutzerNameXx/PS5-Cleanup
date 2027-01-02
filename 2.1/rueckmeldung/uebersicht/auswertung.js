// PS5 Cleanup – Auswertung der Rückmeldungen für die Übersicht (/uebersicht).
// Läuft im Browser des Entwicklers, NICHT im Worker: der Worker reicht die gespeicherten Rückmeldungen und Protokolle nur durch
// (kostenloser Plan: 10 ms CPU je Aufruf - das Auslesen von Protokollen mit bis zu 120.000 Zeichen gehört nicht dorthin).
// Reine Funktionen ohne Seitenzugriff - die Tests werten diese Datei mit echten Protokollen aus (test/uebersicht.test.mjs).
// Erwartet KARTEN (setzt der Worker davor ein): SCHRITT, ART, ORT, GRUND, DB_KZ, PROG, WEG, JB, BEREICHE - je [deutsch, englisch].

const AUSWERTUNG_VERSION = 1;

// ---------------------------------------------------------------- Modellnummer
// CFI-[Typ][Bauform][Region][A/B]: Typ 1 Original, 2 Slim, 7 Pro; A = mit Laufwerk, B = Digital Edition.
// Regionen nach psdevwiki.com/ps5/SKU_Models (Stand 26.11.2026); die Pro hat eigene Nummern.
const TYP = { 1: 'Original', 2: 'Slim', 7: 'Pro' };
const REG_STD = {
  '00': 'Japan', '02': 'Australien', '08': 'Russland, Ukraine, Indien, Zentralasien', '09': 'China',
  14: 'Mexiko, Mittel- und Südamerika', 15: 'USA, Kanada', 16: 'Europa, Nahost, Afrika', 18: 'Südostasien, Hongkong, Taiwan, Korea',
};
const REG_PRO = {
  '00': 'Japan', '02': 'Australien', 14: 'Mittel- und Südamerika', 19: 'USA, Kanada, Mexiko', 20: 'Mexiko',
  21: 'Europa, Emirate', 22: 'Südostasien, Hongkong, Taiwan, Korea',
};
const REG_KURZ = {
  Japan: 'Japan', Australien: 'Australien', China: 'China', 'USA, Kanada': 'Nordamerika', 'USA, Kanada, Mexiko': 'Nordamerika',
  Mexiko: 'Lateinamerika', 'Mexiko, Mittel- und Südamerika': 'Lateinamerika', 'Mittel- und Südamerika': 'Lateinamerika',
  'Europa, Nahost, Afrika': 'Europa', 'Europa, Emirate': 'Europa', 'Russland, Ukraine, Indien, Zentralasien': 'Osteuropa/Asien',
  'Südostasien, Hongkong, Taiwan, Korea': 'Asien',
};
const BAU = {
  Original: { 0: 'erste Bauform (2020)', 1: 'zweite Bauform (2021)', 2: 'dritte Bauform (2022)' },
  Slim: { 0: 'erste Slim (2023)', 1: 'zweite Slim', 2: 'dritte Slim' },
  Pro: { 0: 'erste Pro (2024)', 1: 'zweite Pro' },
};
// Sonys Werte der Laufwerks-Kopplung (wie im Worker KOPPLUNG)
const KOPPLUNG_TEXT = { 0: 'gekoppelt', 1: 'online gekoppelt', 2: 'nicht gekoppelt', 3: 'Koppeln nicht fertig', 4: 'Entkoppeln nicht fertig', 5: 'ab Werk gekoppelt', 6: 'ab Werk gekoppelt' };

function konsoleAus(m, voll, dd) {
  const r = { typ: '?', bauform: '?', region: '?', region_kurz: '?', laufwerk: 'unbekannt', ausgabe: '?', kopplung: 'nicht abgefragt' };
  const mm = /^CFI-(\d)(\d)(\d\d)([AB])?/.exec(m || '');
  if (dd !== null && dd !== undefined && dd !== -1) r.kopplung = KOPPLUNG_TEXT[dd] || `Wert ${dd}`;
  if (!mm) return r;
  const [, t, rev, reg, buch] = mm;
  const typ = TYP[t] || '?';
  r.typ = typ;
  r.bauform = (BAU[typ] && BAU[typ][rev]) || `Revision ${rev}`;
  const region = (typ === 'Pro' ? REG_PRO : REG_STD)[reg] || `Code ${reg}`;
  r.region = region;
  r.region_kurz = REG_KURZ[region] || region;
  // Ausgabe ab Werk: der Buchstabe steht bei der ersten PS5 direkt dran, bei Slim/Pro nach dem Leerzeichen (nur im Protokoll)
  let endung = buch || null;
  if (!endung && voll) {
    const v = /^CFI-\d{4}([AB])?\s*([AB])?/.exec(voll);
    if (v) endung = v[1] || v[2] || null;
  }
  if (endung) r.ausgabe = endung === 'A' ? 'mit Laufwerk (Disc Edition)' : 'Digital Edition';
  if (typ === 'Original') {
    r.laufwerk = endung === 'A' ? 'eingebaut' : endung === 'B' ? 'keins (Digital)' : 'unbekannt';
  } else if ([0, 1, 5, 6].includes(dd)) r.laufwerk = 'gekoppelt';
  else if (dd === 2) r.laufwerk = 'keins gekoppelt';
  else if (dd === 3 || dd === 4) r.laufwerk = 'unklar';
  return r;
}

// ---------------------------------------------------------------- Protokoll
// Größen wie kern_groesse_text (TB/GB/MB/KB/Byte), bei nicht ganz gezählten Ordnern mit „mindestens" (Codex-Prüfung 548).
// Die App schreibt das Protokoll in der Sprache der Seite (deutsch oder englisch; seit 1.5 auch spanisch und portugiesisch - dort stehen die
// Zusammenfassungen übersetzt, die Ergebniszeilen meist englisch). Alle Fassungen werden gelesen; Zahlen in es/pt wie deutsch (1.234,5).
const EINHEIT_GB = { TB: 1024, GB: 1, MB: 1 / 1024, KB: 1 / 1048576, kB: 1 / 1048576, bytes: 1 / 1073741824, Byte: 1 / 1073741824, B: 1 / 1073741824 };
function zahlAus(s, de) {
  const x = de ? s.trim().replace(/\./g, '').replace(',', '.') : s.trim().replace(/,/g, '');
  const n = Number(x);
  return Number.isFinite(n) ? n : null;
}
const ORT_SPIEL = { 'USB drive': 'USB', 'USB-Laufwerk': 'USB', 'extended storage': 'erweitert', 'erweiterter Speicher': 'erweitert' };
const RE_HAUPTZEILE = /^(?:deleted|gelöscht|eliminado|excluído|FEHLER|ERROR|unchanged|unverändert|sin cambios|inalterado)\s{2,}(?=[^\s–])/;

function protokollAuswerten(text) {
  const r = {
    modell_voll: null, reihe: null, ps4: [], spiele: [], tools: [], ohne_kachel: [], beendet: [], private: [],
    freigeraeumt_gb: null, dateien: null, ordner: null, ausgewaehlt_gb: null, abgebrochen: false, ablauf_fehler: [],
    zeit_start: null, zeit_scan: null, zeit_taste: null, zeit_bild: null, kein_m2_hinweis: false, appdb: null, gefunden: null,
    update_hinweis: null,   // NEU 15.12.2026: die App meldete „neuere Version x.y“ (Zeile in jeder Sprache gleich am Ende: „PS5 Cleanup x.y (github.com/…).“)
    geloescht: [], fehler_zeilen: [], sonstiges: [],
  };
  if (typeof text !== 'string' || !text) return r;
  // Zahlenformat je Zeile (ein Protokoll kann deutsche und englische Zeilen enthalten, wenn die Sprache umgestellt wurde):
  // deutsche Zeile 7.656 Dateien / 20,8 GB, englische Zeile 7,656 files / 20.8 GB
  let privat = false;
  let m;
  for (const roh of text.split(/\r?\n/)) {
    const l = roh.trim();
    if (!l) { privat = false; continue; }
    if ((m = /^(?:Model|Modell):\s*(CFI-\S+(?:\s+[A-Z0-9]{2,4})?)\s+(?:Series|Reihe):\s*(.+?)\s+Firmware/.exec(l))) {
      r.modell_voll = m[1].trim(); r.reihe = m[2].trim(); continue;
    }
    if (!/^(deleted|gelöscht|eliminado|excluído|FEHLER|ERROR)/.test(l) &&
        (m = /^(.+?) \(((?:CUSA|PPSA|PCSA|PLAS)\d{5})\) – (intern|internal|M\.2|USB[^–]*|erw[^–]*|extended[^–]*) – (.+)$/.exec(l))) {
      const o = m[3].trim();
      const ort = o.startsWith('intern') ? 'intern' : (o.startsWith('extended') || o.startsWith('erw')) ? 'erweitert' : o.startsWith('USB') ? 'USB' : o;
      r.ps4.push({ name: m[1], id: m[2], ort, info: m[4] }); continue;
    }
    if ((m = new RegExp(RE_HAUPTZEILE.source + /(?:(M\.2|USB drive|USB-Laufwerk|erweiterter Speicher|extended storage) – )?(.+?) \(([A-Z]{4}\d{5})\) - (?:ShadowMount game|ShadowMount-Spiel)(.*)$/.source).exec(l))) {
      let ort = m[1] || (/internal SSD|internen SSD/.test(m[4]) ? 'intern' : '?');
      ort = ORT_SPIEL[ort] || ort;
      r.spiele.push({ name: m[2].trim(), id: m[3], ort, spiel_bleibt: /tile only|nur Kachel|game stays|Spiel bleibt/.test(m[4]) });
    }
    if ((m = /\[(?:game|Spiel): (.+?) \(([A-Z]{4}\d{5})\)\]/.exec(l))) {
      r.spiele.push({ name: m[1], id: m[2], ort: /USB/.test(l) ? 'USB' : l.includes('M.2') ? 'M.2' : 'intern', spiel_bleibt: false });
    }
    if ((m = /(?:Tool tile|Tool-Kachel|Icono de herramienta|Ícone de ferramenta): (.+?) \(([A-Z0-9]{4}\d{5})\)/.exec(l))) r.tools.push({ name: m[1], id: m[2] });
    if ((m = /^([^\s/][^>]*?) -> (\/\S+)$/.exec(l))) { r.ohne_kachel.push({ name: m[1].trim(), ordner: m[2] }); continue; }
    if ((m = /^(?:closed|geschlossen)\s+(\S.*)$/.exec(l))) { r.beendet.push(m[1].trim()); continue; }
    if (/^(Private data|Private Daten)/.test(l)) { privat = true; continue; }
    if (privat) {
      if ((m = /^\/user\/data\/([^/\s]+)/.exec(l))) { if (!r.private.includes(m[1])) r.private.push(m[1]); continue; }
      privat = false;
    }
    // 07.12.2026 (da_Chris86: "wieso hab ich rechts Einträge und mal nicht"): auch "Liberado: ... en/em ... archivos/arquivos y/e ..." (es/pt) -
    // bis hier stand bei allen spanischen und portugiesischen Protokollen "–"
    if ((m = /^(?:Freed|Freigeräumt|Liberado):\s*(?:at least |mindestens |al menos |pelo menos )?([\d.,]+)\s*(TB|GB|MB|KB|kB|bytes|Byte|B)\s+(?:in|en|em)\s+([\d.,]+)\s+(?:files?|Datei(?:en)?|archivos?|arquivos?)\s+(?:and|und|y|e)\s+([\d.,]+)/.exec(l))) {
      const de = !l.startsWith('Freed'), g = zahlAus(m[1], de);
      r.freigeraeumt_gb = g === null ? null : Math.round(g * EINHEIT_GB[m[2]] * 1000) / 1000;
      r.dateien = Math.round(zahlAus(m[3], de) || 0); r.ordner = Math.round(zahlAus(m[4], de) || 0); continue;
    }
    // Prüfung 628: die App schreibt "Selected:" nie übersetzt, die Zahl aber im Format der Sprache ("Selected: unos 525,4 MB en 6.848 archivos")
    if ((m = /^(?:Selected|Ausgewählt|Seleccionado|Selecionado):\s*(about|etwa|at least|mindestens|unos|cerca de|al menos|pelo menos|aproximadamente)\s*([\d.,]+)\s*(TB|GB|MB|KB|kB|bytes|Byte|B)/.exec(l))) {
      const g = zahlAus(m[2], !/^(about|at least)$/.test(m[1]));
      m = [m[0], m[2], m[3]];
      r.ausgewaehlt_gb = g === null ? null : Math.round(g * EINHEIT_GB[m[2]] * 1000) / 1000; continue;
    }
    if (/^(Cancelled|Abgebrochen|Cancelado)/.test(l)) r.abgebrochen = true;
    if ((m = /^(?:ERROR in the process|FEHLER im Ablauf)\s*:\s*(.+)$/.exec(l)) && !r.ablauf_fehler.includes(m[1])) r.ablauf_fehler.push(m[1]);
    if ((m = /^(?:Time: start to first frame|Zeit: Start bis erstes Bild)\s+([\d.,]+) ms/.exec(l))) r.zeit_start = zahlAus(m[1], l.startsWith('Zeit'));
    if ((m = /PS5 Cleanup (\d+\.\d+(?:\.\d+)?) \(github\.com\/xXBneutzerNameXx\/PS5-Cleanup\)\.$/.exec(l))) r.update_hinweis = m[1];   // NEU 15.12.2026
    if ((m = /^(?:Time: scan|Zeit: Nachschauen)\s+([\d.,]+) ms/.exec(l))) r.zeit_scan = zahlAus(m[1], l.startsWith('Zeit'));
    if ((m = /^(?:Time: key press to frame|Zeit: Tastendruck bis Bild).*?(?:average|Mittel)\s+([\d.,]+) ms/.exec(l))) r.zeit_taste = zahlAus(m[1], l.startsWith('Zeit'));
    if ((m = /^(?:Time: drawing a frame|Zeit: Bild zeichnen).*?(?:average|Mittel)\s+([\d.,]+) ms/.exec(l))) r.zeit_bild = zahlAus(m[1], l.startsWith('Zeit'));
    if (/^(NOTE: No M\.2|HINWEIS: Keine M\.2)/.test(l)) r.kein_m2_hinweis = true;
    // NEU 1.5 (Arbeitsplan Punkt 16): Ordner unter Sonstiges (nur Namen in /user/data)
    if ((m = /^(?:Ordner unter Sonstiges|Folders under Other) \([\d.,]+\): (.+)$/.exec(l))) { r.sonstiges = m[1].split(' · ').map((x) => x.trim()).filter(Boolean); continue; }
    if ((m = /^(?:Sony's title list|Sonys Titel-Liste).*?:\s*(.+)$/.exec(l))) r.appdb = m[1];
    if ((m = /^([\d.,]+) (entries found|Einträge gefunden)/.exec(l))) r.gefunden = Math.round(zahlAus(m[1], m[2].startsWith('E')) || 0);
    if ((m = /^(?:deleted|gelöscht|eliminado|excluído)\s{2,}(?=[^\s–])(.+)$/.exec(l)) && r.geloescht.length < 400) r.geloescht.push(m[1].trim());
    if (/^(FEHLER|ERROR)\s{2,}/.test(l) && r.fehler_zeilen.length < 100) r.fehler_zeilen.push(l);
  }
  // „abgebrochen" nur, wenn danach nichts gelöscht wurde (sonst: einmal abgebrochen, dann doch bereinigt)
  if (r.abgebrochen && r.freigeraeumt_gb > 0) r.abgebrochen = false;
  // dasselbe Spiel nur einmal (Haupt- und Unterzeile)
  const seen = new Map();
  for (const s of r.spiele) {
    if (!seen.has(s.id)) seen.set(s.id, s);
    else seen.get(s.id).spiel_bleibt = seen.get(s.id).spiel_bleibt || s.spiel_bleibt;
  }
  r.spiele = [...seen.values()];
  return r;
}

// ---------------------------------------------------------------- Programme zusammenführen
// Ein Programm taucht unter mehreren Namen auf (Kachel, Prozessname, Ordner) - zusammengefasst unter einem Namen.
const PROG_GLEICH = {
  payloadmanager: 'pldmgr', webfilemanager: 'webfilemgr', ps5uploadminion: 'ps5upload', ps5uinstconn: 'ps5upload', shadowmount: 'shadowmountplus',
  prosperomanager: 'prosperomgr', kstufflite: 'kstuff', kstuffng: 'kstuff', ftpsrvdrakmor: 'ftpsrv', zftpd: 'ftpsrv', pkgmanager: 'pkgmgr',
  lz4gamecompressor: 'lz4compression', spielekompressor: 'gamecompressor', gt7p: 'gt7patcher', pstore: 'prosperostore', ps5appdumper: 'appdumper',
  // 28.11.2026, an den Protokollen geprüft: HearBridge-PS5 nutzt denselben Ordner /data/hearbridge wie HearBridge (Kachel HRBG00001);
  // ps5-dump-forge.elf steht in #101 und #262 zusammen mit der Kachel Dump Forge (PDFG00001) und deren Ordner dumpforge;
  // playden-games ist Playdens eigener Spiele-Ordner. NICHT zusammen: EglantinePS5 (/data/eglantineps5) und EdGlantine PS5 (/data/eden-nx2),
  // PS5SX2 Helper und PS5SX3Helper, dpi und dpiv2, onion_* / hen_* / hyperhen_*.
  hearbridgeps5: 'hearbridge', ps5dumpforge: 'dumpforge', playdengames: 'playden',
};
const PROG_NAME = {
  pldmgr: 'Payload Manager', webfilemgr: 'Web File Manager', ps5upload: 'ps5upload', shadowmountplus: 'ShadowMount+', prosperomgr: 'Prospero Manager',
  kstuff: 'kstuff', ftpsrv: 'FTP-Server', etahen: 'etaHEN', pkgmgr: 'PKG Manager', playden: 'Playden', prosperoeden: 'ProsperoEden', patchdl: 'PatchDL',
  cheatrunner: 'CheatRunner', krakenmount: 'Kraken Mount', pcsx2: 'PCSX2', lz4compression: 'LZ4 Game Compressor', gamecompressor: 'Game Compressor',
  klogsrv: 'klogsrv', elfldr: 'elfldr (ELF-Lader)', nanodns: 'nanodns', gt7patcher: 'GT7Patcher', prosperostore: 'ProsperoStore', orbitstore: 'Orbit Store',
  titancore: 'TITAN CORE', dumpforge: 'Dump Forge', homebrewlauncher: 'Homebrew Launcher', ps5medic: 'PS5 Medic', bfpilot: 'BFpilot',
  spectrumlibrary: 'Spectrum Library', ps4mount: 'PS4Mount', garlicsavemgr: 'Garlic Save Manager', tabshifter: 'TabShifter', appdumper: 'App Dumper',
  hearbridge: 'HearBridge', apremuupdater: 'APR Emu Updater',
};
function programmSchluessel(n) {
  let k = String(n || '').trim().toLowerCase()
    .replace(/\.(elf|bin)$/, '')
    .replace(/[_\-\s]*v?\d+(\.\d+)+.*$/, '')
    .replace(/[^a-z0-9]+/g, '');
  return PROG_GLEICH[k] || k;
}
function programmeAus(prot, hg) {
  const m = new Map();
  const dazu = (n, quelle) => {
    const k = programmSchluessel(n);
    if (!k || k === 'payload' || k === 'ps5cleanup' || k === 'eboot') return;
    if (!m.has(k)) m.set(k, { name: PROG_NAME[k] || String(n).trim().replace(/\.elf$/, ''), quellen: [] });
    if (!m.get(k).quellen.includes(quelle)) m.get(k).quellen.push(quelle);
  };
  if (prot) {
    prot.tools.forEach((t) => dazu(t.name, 'Kachel'));
    prot.ohne_kachel.forEach((t) => dazu(t.name, 'ohne Kachel'));
    prot.beendet.forEach((t) => dazu(t, 'lief'));
    prot.private.forEach((t) => dazu(t, 'Daten'));
    (prot.sonstiges || []).forEach((t) => dazu(t, 'Sonstiges'));
  }
  hg.forEach((t) => dazu(t, 'lief'));
  return [...m.values()];
}

// ---------------------------------------------------------------- eine Rückmeldung lesbar machen
const GR_TEXT = { fehlt: 'Etwas fehlte in der Liste', zuordnung: 'Falsch zugeordnet', loeschen: 'Löschen ging nicht', haengt: 'App hing' };
const BT_TEXT = { a: 'App', e: 'ELF-Oberfläche', w: 'nur Browser' };
const SM_TEXT = { 0: 'keine Spiele', 1: 'Spiele vorhanden', 2: 'angehalten', 3: 'unklar' };
const karte = (tab, k) => (tab && tab[k] ? tab[k][0] : k);
function codeText(c) {
  if (!c || c === '-') return 'ohne Code';
  if (c === 'g-550') return 'Zugriff verweigert oder Datei nicht da';
  const kt = { EACCES: 'Zugriff verweigert', EPERM: 'nicht erlaubt', ENOENT: 'nicht gefunden', EBUSY: 'gerade in Benutzung', ENOTEMPTY: 'Ordner nicht leer', EROFS: 'schreibgeschützt', EINVAL: 'von der Konsole abgelehnt', EIO: 'Lesefehler', ENOSPC: 'kein Platz', 'g-451': 'von der Konsole abgelehnt' }[c];
  if (kt) return `${kt} (${c.replace('g-', '')})`;   /* 30.12.2026: Klartext statt „EACCES · Reste“ */
  return karte(KARTEN.GRUND, c);
}
function zaehlerListe(s, tabs) {
  const out = [];
  for (const teil of String(s || '').split('~')) {
    const i = teil.lastIndexOf('*');
    if (i < 1) continue;
    const k = teil.slice(0, i), n = teil.slice(i + 1);
    const text = k.split('.').map((x) => { for (const t of tabs) if (t[x]) return t[x][0]; return x; }).join(' · ');
    out.push({ k, text, anz: /^\d+$/.test(n) ? Number(n) : n });
  }
  return out;
}

// NEU 15.12.2026: Kennungen der App für bekannte Nicht-Fehler (ab 1.9). Sind ALLE Fehler einer Meldung solche und ist sie nicht von Hand
// eingeordnet, gilt sie von selbst als „kein Fehler“ - Rückgabe: der Vermerk (wie Spalte einordnung) oder null. r = datensatz(...)
const NICHT_FEHLER = { 'g-appzu': 'Bilder/Videos blieben, weil die PS5 Cleanup-App nicht offen war', 'g-spoffen': 'Spielstand blieb, weil sein Spiel offen war' };
function automatischeEinordnung(r) {
  if (!r || String(r.einordnung || '').trim() || !Array.isArray(r.fehler_liste) || !r.fehler_liste.length) return null;
  // Prüfung 678 (P2-2): hat der Nutzer einen 👎-Grund gewählt, etwas geschrieben, oder steht ein Ablauffehler im Protokoll, entscheidet ein Mensch
  if (r.gr || String(r.text || '').trim() || (r.prot && Array.isArray(r.prot.ablauf_fehler) && r.prot.ablauf_fehler.length)) return null;
  if (!r.fehler_liste.every((e) => Object.prototype.hasOwnProperty.call(NICHT_FEHLER, e.code))) return null;
  return 'kein_fehler|automatisch: ' + [...new Set(r.fehler_liste.map((e) => NICHT_FEHLER[e.code]))].join('; ') + ' – Bedienung, kein Programmfehler.';
}

// NEU 30.12.2026 (#3494 „1.9.2“): von jemand anderem aus dem offenen Quellcode gebaut - Regel und Liste: src/index.js FASSUNGEN / istFremd
function istFremd(z) {
  const f = KARTEN.FASSUNGEN;
  if (!f || !z || !z.v || !z.bd || z.b === 't') return false;
  const l = Object.prototype.hasOwnProperty.call(f, z.v) ? f[z.v] : [];
  return l !== null && !l.includes(String(z.bd));
}

// z = eine Zeile aus /uebersicht.json (Spaltennamen wie in der Datenbank), prot = ausgewertetes Protokoll oder null
function datensatz(z, prot) {
  const r = { ...z, hat_protokoll: Boolean(z.mit_protokoll), prot: prot || null, fremd: istFremd(z) };
  r.konsole = konsoleAus(z.m, prot ? prot.modell_voll : null, z.dd);
  const sp = typeof z.sp === 'string' && z.sp.length === 3 ? z.sp : null;
  r.speicher = sp ? ['M.2', 'erweitert', 'USB'].filter((_, i) => sp[i] === '1') : null;
  r.jb_liste = String(z.jb || '').split(',').filter(Boolean).map((j) => karte(KARTEN.JB, j));
  r.hg_liste = String(z.hg || '').split(/[,~ ]+/).filter(Boolean);
  r.bereiche = null;
  if (z.a) {
    r.bereiche = {};
    String(z.a).split('.').forEach((v, i) => { if (KARTEN.BEREICHE[i] && /^\d+$/.test(v)) r.bereiche[KARTEN.BEREICHE[i][1]] = Number(v); });
  }
  const e = Array.isArray(z.e) ? z.e : [];
  r.fehler_liste = e.map((f) => ({
    schritt: karte(KARTEN.SCHRITT, f.schritt), art: karte(KARTEN.ART, f.art), ort: f.ort ? karte(KARTEN.ORT, f.ort) : '',
    code: f.code || '-', code_text: codeText(f.code), anz: f.anz || 1, key: `${f.schritt}.${f.art}.${f.code || '-'}`,
  }));
  r.uz_liste = String(z.uz || '').split('~').filter(Boolean).map((t) => ({ text: t.split('*')[0], anz: t.split('*')[1] || '' }));
  r.db_liste = String(z.db || '').split('.').filter((t) => /^[a-z]\d+$/.test(t)).map((t) => ({ text: karte(KARTEN.DB_KZ, t[0]), anz: Number(t.slice(1)) }));
  r.hb_liste = zaehlerListe(z.hb, [KARTEN.PROG]);
  r.ek_liste = zaehlerListe(z.ek, [KARTEN.WEG, KARTEN.ART]);
  r.gr_text = GR_TEXT[z.gr] || null;
  r.bt_text = BT_TEXT[z.bt] || null;
  r.sm_text = z.sm === null || z.sm === undefined ? null : (SM_TEXT[z.sm] || null);
  r.programme = programmeAus(prot, r.hg_liste);
  return r;
}
