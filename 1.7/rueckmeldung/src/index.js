// PS5 Cleanup – Rückmeldungs-Seite (Cloudflare Worker, eine einzige Datei, keine Abhängigkeiten)
//
// Wege:
//   GET  /r             Rückmeldungs-Seite: zeigt die Daten aus dem QR-Code-Link in Klartext
//   POST /senden        Rückmeldung prüfen (Turnstile), Text schwärzen, in D1 speichern
//   GET  /uebersicht    Übersicht für den Entwickler (HTTP Basic Auth) - NEU 1.4: Auswertung im Browser (uebersicht/)
//   GET  /uebersicht.json  NEU 1.4: Daten für die Übersicht in Stücken (gleiche Basic Auth)
//   GET  /export.json   alle Meldungen als JSON (gleiche Basic Auth)
//   GET  /datenschutz   Datenschutz-Hinweis (DE/EN)
//   GET  /bereit        NEU 1.1: kurze Antwort "ok" - PS5 Cleanup prüft damit, ob es Internet hat (sonst QR-Code)
//   POST /direkt        NEU 1.1: Rückmeldung direkt aus der App bzw. der Browser-Bedienung (ohne Turnstile, siehe direkt())
//   alles andere        404
//
// Grundsatz: Gespeichert wird nur, was auf der Seite steht, plus 👍/👎 und Text
// (dazu Uhrzeit und eine zufällige Formular-Nummer gegen doppeltes Absenden).
// Keine IP, kein User-Agent, kein Land, keine Cookies – weder gespeichert noch geloggt.

const MAX_TEXT = 500; // Zeichen im Textfeld (wie maxlength im Browser gezählt)
const MAX_ZAHL = 100000;
const MAX_FEHLER = 16; // NEU 1.0.10: verschiedene Fehler-Kürzel (mit Anzahl); bis 1.0.9 die ersten 5
const MAX_FEHLER_ALT = 5; // Spalte „fehler“ (CHECK ... BETWEEN 1 AND 5) bekommt weiter höchstens 5 – alles in „fehler2“
const MAX_UZ = 16; // NEU 1.0.10: Gruppen der nicht lesbaren Ordner
const MAX_PROTOKOLL = 120000; // NEU 1.0.10: Zeichen des freiwillig mitgeschickten, bereinigten Protokolls
const MAX_TOKEN = 2048;
const MAX_KOERPER = 393216; // Bytes für POST /senden (NEU 1.0.10: mit Protokoll; bis 1.0.9 16 KB)
const MAX_ROH = 400; // längster erlaubter Rohwert eines Link-Parameters
const MAX_ROH_LANG = 1600; // NEU 1.0.10: für e und uz (bis zu 16 Kürzel mit Anzahl)
const TAGESLIMIT = 20; // höchstens so viele einzelne 👍-Benachrichtigungen an Home Assistant pro UTC-Tag (darüber: gesammelt, siehe sammelSenden)
// NEU 1.4 (da_Chris86 26.11.2026: "#233 kam nicht" - die 20 waren aufgebraucht; "kann man das nicht intelligenter lösen?"):
// 👎 kommt immer einzeln (Schutz nur gegen Fluten: PROBLEM_LIMIT), Test-Fassungen zählen nicht zum 👍-Limit (eigenes TEST_LIMIT),
// 👍 über dem Limit werden gezählt und stündlich als eine Sammelmeldung geschickt ("7 weitere 👍 seit 14:05 Uhr").
const PROBLEM_LIMIT = 100;
const TEST_LIMIT = 50;
const WEBHOOK_TEXT = 200; // Freitext in der Benachrichtigung, gekürzt auf so viele Zeichen
const SITEVERIFY_URL = 'https://challenges.cloudflare.com/turnstile/v0/siteverify';
const TURNSTILE_JS = 'https://challenges.cloudflare.com/turnstile/v0/api.js';
const TURNSTILE_HOST = 'https://challenges.cloudflare.com';
const GITHUB_ISSUES = 'https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues';
const RELEASES_SEITE = 'https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest'; // Ziel des Hinweises „neuere Version“
const CF_DATENSCHUTZ = { de: 'https://www.cloudflare.com/de-de/privacypolicy/', en: 'https://www.cloudflare.com/privacypolicy/' };
const CF_TURNSTILE_DATENSCHUTZ = 'https://www.cloudflare.com/turnstile-privacy-policy/';
const ENTFERNT = '[entfernt]';

// ---------------------------------------------------------------------------
// Einstieg
// ---------------------------------------------------------------------------

export default {
  // NEU 1.4: stündlich die gesammelten 👍 an Home Assistant (siehe sammelSenden)
  async scheduled(event, env, ctx) {
    ctx.waitUntil(sammelSenden(env || {}));
  },
  async fetch(request, env, ctx) {
    let antwort;
    try {
      antwort = await verteile(request, env || {}, ctx);
    } catch (_) {
      // Bewusst nur ein fester Text: keine Anfrage-Daten (IP, Header, Text) ins Log.
      console.error('Interner Fehler im Rueckmeldungs-Worker');
      antwort = htmlAntwort(fehlerSeite('de', 'Interner Fehler', 'Bitte später nochmal versuchen.'), 500);
    }
    if (request.method === 'HEAD') {
      return new Response(null, { status: antwort.status, headers: antwort.headers });
    }
    return antwort;
  },
};

async function verteile(request, env, ctx) {
  const url = new URL(request.url);
  const pfad = url.pathname;
  const methode = request.method;
  const lesen = methode === 'GET' || methode === 'HEAD';

  if (pfad === '/r' && lesen) return seiteRueckmeldung(url, env, request);
  if (pfad === '/senden' && methode === 'POST') return senden(request, env, ctx, url);
  if (pfad === '/uebersicht' && lesen) return uebersicht(request, env);
  if (pfad === '/uebersicht.json' && lesen) return uebersichtDaten(request, env, url); // NEU 1.4
  if (pfad === '/export.json' && lesen) return exportJson(request, env);
  if (pfad === '/protokoll' && lesen) return protokollAnsehen(request, env, url); // NEU 1.0.10
  if (pfad === '/bereit' && lesen) return bereit(); // NEU 1.1
  if (pfad === '/direkt' && methode === 'POST') return direkt(request, env, ctx, url); // NEU 1.1
  if (pfad === '/datenschutz' && lesen) return htmlAntwort(datenschutzSeite(spracheAus(url.searchParams.get('l'))), 200);
  const l = spracheAus(url.searchParams.get('l'));
  return htmlAntwort(fehlerSeite(l, '404', T[l].nichtGefunden), 404);
}

// ---------------------------------------------------------------------------
// Feste Listen (alles, was nicht hier steht, wird verworfen)
// ---------------------------------------------------------------------------

const JB = {
  y2jb: ['YouTube (Y2JB)', 'YouTube (Y2JB)'],
  netflix: ["Netflix ('N Hack)", "Netflix ('N Hack)"],
  lua: ['Lua-Spiel', 'Lua game'],
  ps2: ['PS2-Spielstand', 'PS2 save'],
  renpy: ["Ren'Py", "Ren'Py"],
  webkit: ['WebKit', 'WebKit'],
  bd: ['Blu-ray-Disc', 'Blu-ray disc'],
  browser: ['Browserspeicher', 'browser storage'],
};
const SCHRITT = {
  sony: ['Sony-Deinstallation', 'Sony uninstall'],
  datei: ['Datei/Ordner löschen', 'deleting file/folder'],
  ss: ['Spielstand-Liste', 'save data list'],
  med: ['Mediengalerie', 'media gallery'],
  sm: ['ShadowMount-Einbindung', 'ShadowMount mount'],
  appinfo: ['Zusatzinhalt-Reparatur', 'add-on repair'],
  lesen: ['Nachschauen', 'scanning'],
  selbst: ['Selbstentfernung', 'self-removal'],
  sysex: ['Systemordner /system_ex', 'system folder /system_ex'],
  sonst: ['Sonstiges', 'other'],
};
const ART = {
  ps4: ['PS4-Spiel', 'PS4 game'],
  ps5: ['PS5-Spiel', 'PS5 game'],
  app: ['App', 'app'],
  tool: ['Tool', 'tool'],
  ss: ['Spielstand', 'save data'],
  tr: ['Trophäen', 'trophies'],
  med: ['Bilder & Videos', 'pictures & videos'],
  rest: ['Reste', 'leftovers'],
  rest4: ['Reste eines PS4-Spiels', 'leftovers of a PS4 game'],
  jb: ['Jailbreak', 'jailbreak'],
  sonst: ['Sonstiges', 'other'],
};
const ORT = {
  i: ['intern', 'internal'],
  m2: ['M.2', 'M.2'],
  ext: ['erweiterter Speicher', 'extended storage'],
  usb: ['USB-Laufwerk', 'USB drive'],
};
// NEU 1.0.10: Grund-Kürzel der App, wenn keine Fehlernummer da ist (app: kern/kern_loeschen.c GRUENDE und rm_fehler_g)
const GRUND = {
  'g-appdb': ['nicht im PS5-Menü, steht aber in Sonys App-Datenbank – zur Sicherheit nichts gelöscht', 'not in the PS5 menu but still in Sony’s app database – nothing deleted to be safe'],
  'g-appdbx': ['Sonys App-Datenbank ließ sich nicht prüfen – nichts gelöscht', 'Sony’s app database could not be checked – nothing deleted'],
  'g-bleibt': ['Sony hat angenommen, die Kachel blieb aber eingetragen', 'Sony accepted, but the tile stayed registered'],
  'g-pruef': ['vorher nicht prüfbar, ob die Kachel eingetragen ist', 'could not check beforehand whether the tile is registered'],
  'g-still': ['Sonys Dienst antwortet nicht', 'Sony’s service does not answer'],
  'g-id': ['Kennung ungültig', 'invalid ID'],
  'g-selbst': ['gehört zum laufenden PS5 Cleanup', 'belongs to the running PS5 Cleanup'],
  'g-dlc': ['Zusatzinhalt-Angaben kaputt', 'broken add-on data'],
  'g-mount': ['Einbindung unklar bzw. nicht lösbar', 'mount unclear or could not be released'],
  'g-verb': ['Verbindung verloren', 'connection lost'],
  'g-spiel': ['das Spiel selbst ließ sich nicht löschen', 'the game itself could not be deleted'],
  'g-nein': ['abgelehnt, nichts gelöscht', 'refused, nothing deleted'],
  'g-teil': ['nur teilweise entfernt', 'only partly removed'],
  'g-laeuft': ['Sony löscht noch im Hintergrund', 'Sony is still deleting in the background'],
  'g-sysex': ['/system_ex ließ sich nicht beschreibbar machen', '/system_ex could not be made writable'],
  'g-smstopp': ['ShadowMount nicht sicher angehalten', 'ShadowMount not stopped safely'],
  'g-ohneapp': ['App-Ordner war schon weg', 'app folder was already gone'],
  'g-gesperrt': ['Update oder Zusatzinhalt gesperrt', 'update or add-on locked'],
  'g-loesch': ['Löschen gescheitert', 'deleting failed'],
  'g-leer': ['Leerer Ordner blieb (Rest entfernt)', 'empty folder stayed (rest removed)'], // NEU 1.5 (Punkt 25)
  'g-rechte': ['Sicherheitsstopp: Rechte nach dem Besitzer-Wechsel nicht zurück – nichts mehr gelöscht', 'safety stop: rights not restored after the owner switch – nothing more deleted'],
};
// NEU 1.0.10: nicht lesbare Ordner – Bereich (app: kern/kern_selbstschutz.c rm_bereich) und Grund
const UZ_BEREICH = {
  app4: ['App-Ordner PS4-Spiel', 'app folder PS4 game'], app5: ['App-Ordner PS5-Spiel', 'app folder PS5 game'], appx: ['App-Ordner Homebrew', 'app folder homebrew'],
  patch4: ['Update PS4', 'update PS4'], patch5: ['Update PS5', 'update PS5'], patchx: ['Update sonstiges', 'update other'],
  dlc4: ['Zusatzinhalt PS4', 'add-on PS4'], dlc5: ['Zusatzinhalt PS5', 'add-on PS5'], dlcx: ['Zusatzinhalt sonstiges', 'add-on other'],
  meta4: ['Kachel-Daten PS4', 'tile data PS4'], meta5: ['Kachel-Daten PS5', 'tile data PS5'], metax: ['Kachel-Daten Homebrew', 'tile data homebrew'],
  data: ['Homebrew-Daten', 'homebrew data'], home: ['Benutzerordner', 'user folder'], av: ['Bilder & Videos', 'pictures & videos'],
  tmp: ['Zwischenablage', 'temp'], dl: ['Downloads', 'downloads'], lic: ['Lizenzen', 'licenses'], sysex: ['/system_ex', '/system_ex'],
  sys: ['Systemdaten', 'system data'], m2: ['M.2', 'M.2'], ext: ['erweiterter Speicher', 'extended storage'], usb: ['USB-Laufwerk', 'USB drive'],
  user: ['sonstiges unter /user', 'other under /user'], sonst: ['sonstiges', 'other'],
};
const UZ_GRUND = {
  lesen: ['nicht lesbar', 'not readable'],
  tief: ['zu tief verschachtelt', 'nested too deep'],
  viel: ['zu viele Einträge', 'too many entries'],
  EACCES: ['kein Zugriff (gehört vermutlich einem anderen Programm)', 'no access (probably owned by another program)'],
  EPERM: ['nicht erlaubt', 'not permitted'],
};
// NEU 1.0.10 (Christian 10.11.2026 18:15): Sonys Titel-Liste (app: kern/kern_appdb.c), Programme der Fehler (kern_rm_programm) und
// erfolgreiche Wege (rm_ok) – nur Kürzel aus festen Listen
const DB_KZ = {
  i: ['installiert', 'installed'],
  p: ['Platzhalter von Sony (Download, Kauf)', 'Sony placeholder (download, purchase)'],
  x: ['Laufwerk nicht angeschlossen', 'drive not connected'],
  w: ['widersprüchlich', 'contradictory'],
  v: ['ohne Installation (nur noch in Sonys Liste)', 'without installation (only in Sony’s list)'],
  u: ['unklar', 'unclear'],
};
const PROG = {
  playden: ['Playden', 'Playden'], pstore: ['ProsperoStore', 'ProsperoStore'], sm: ['ShadowMount', 'ShadowMount'], ps5upload: ['ps5upload', 'ps5upload'],
  pldmgr: ['Payload Manager', 'Payload Manager'], tabshifter: ['TabShifter', 'TabShifter'], pkgmgr: ['PKG Manager', 'PKG Manager'],
  patchmgr: ['Patch Manager', 'Patch Manager'], etahen: ['etaHEN', 'etaHEN'], selbst: ['PS5 Cleanup selbst', 'PS5 Cleanup itself'],
  bekannt: ['andere bekannte App', 'other known app'], hb: ['Homebrew/App, nicht in der Liste', 'homebrew/app, not in the list'],
  spiel: ['Spiel', 'game'], sonst: ['Sonstiges', 'other'],
};
const WEG = {
  sony: ['über Sony entfernt', 'removed via Sony'], datei: ['Dateien gelöscht', 'files deleted'], med: ['über Sonys Löschdienst', 'via Sony’s delete service'],
  ss: ['samt Spielstand-Eintrag', 'with save data entry'], reste: ['Reste ohne Kachel', 'leftovers without tile'], weg: ['war schon weg', 'already gone'],
};
const RE_DB = /^[ipxwvu][0-9]{1,4}(?:\.[ipxwvu][0-9]{1,4}){0,5}$/;
const BEREICHE = [
  ['spiele', 'Spiele', 'games'],
  ['apps', 'Apps', 'apps'],
  ['spielstaende', 'Spielstände', 'saves'],
  ['trophaeen', 'Trophäen', 'trophies'],
  ['medien', 'Bilder & Videos', 'pictures & videos'],
  ['sonstiges', 'Sonstiges', 'other'],
  ['jailbreak', 'Jailbreak', 'jailbreak'],
];
const SPEICHER = [
  ['m2', 'M.2', 'M.2'],
  ['ext', 'erweiterter Speicher', 'extended storage'],
  ['usb', 'USB-Laufwerk', 'USB drive'],
];

// NEU 1.0.8 (06.11.2026): Laufwerks-Kopplung in Worten wie in der App (kern/kern_konsole.c), die Zahl in Klammern dahinter.
// Sonys Namen der Werte: 0 PAIRED, 1 PAIRED_TO_ANOTHER, 2 NOT_PAIRED, 3 REGISTER_INCOMPLETE, 4 DELETE_INCOMPLETE, 5 FACTORY_PAIRED,
// 6 FACTORY_PAIRED_TO_ANOTHER (earthonion/ddd_status). Die App fragt ohne die Kennung des Laufwerks - dann meldet eine online gekoppelte
// Slim/Pro 1 und eine ab Werk gekoppelte Slim 6; "TO_ANOTHER" heißt nicht "mit einer anderen Konsole".
// Erste PS5 (CFI-10xx bis 12xx): fest eingebautes Laufwerk bzw. Digital Edition, der Wert sagt dort nichts (auch die Digital Edition meldet 0).
const KOPPLUNG = {
  0: ['gekoppelt', 'paired'],
  1: ['online gekoppelt', 'paired online'],
  2: ['nicht gekoppelt', 'not paired'],
  3: ['Koppeln nicht fertig', 'pairing not finished'],
  4: ['Entkoppeln nicht fertig', 'unpairing not finished'],
  5: ['ab Werk gekoppelt', 'factory paired'],
  6: ['ab Werk gekoppelt', 'factory paired'],
};
function kopplungText(x, m, i) {
  if (x === -1) return ['nicht abgefragt', 'not queried'][i];
  const zahl = [`Wert ${x}`, `value ${x}`][i];
  if (m && /^CFI-1[012]/.test(m)) {
    const art = /^CFI-[0-9]{4}B/.test(m) ? ['erste PS5, Digital Edition', 'original PS5, Digital Edition'] : ['erste PS5, Laufwerk fest eingebaut', 'original PS5, built-in drive'];
    return `${art[i]} (${zahl})`;
  }
  return hat(KOPPLUNG, x) ? `${KOPPLUNG[x][i]} (${zahl})` : zahl;
}

const idx = (l) => (l === 'en' ? 1 : 0);
const hat = (liste, schluessel) => Object.hasOwn(liste, schluessel);

// ---------------------------------------------------------------------------
// Daten aus Link bzw. Formular prüfen (immer serverseitig, für GET und POST)
// ---------------------------------------------------------------------------

const RE_VERSION = /^[0-9]{1,2}\.[0-9]{1,2}(?:\.[0-9]{1,2})?$/; // NEU 1.1: auch zweiteilig (1.1)
const RE_BAU = /^[0-9]{10}$/;
const RE_MODELL = /^[A-Z0-9-]{0,16}$/; // leer = unbekannt
const RE_FIRMWARE = /^[0-9]{1,2}\.[0-9]{2}$/;
const RE_ZAHL = /^[0-9]{1,6}$/;
const RE_KOPPLUNG = /^(?:-1|[0-9]{1,2})$/;
const RE_SPEICHER = /^[01]{3}$/;
const RE_BEREICHE = /^[0-9]{1,6}(?:\.[0-9]{1,6}){6}$/;
const RE_CODE = /^(?:0x[0-9a-f]{8}|E[A-Z0-9]{2,15}|-?[0-9]{1,6}|-|g-[a-z0-9]{2,10})$/; // NEU 1.0.10: g-... Grund-Kürzel
const RE_UZ_GRUND = /^(?:lesen|tief|viel|E[A-Z0-9]{2,15})$/;
const RE_FID = /^[A-Za-z0-9_-]{22}$/;

// Neueste veröffentlichte Version aus der Einstellung NEUESTE_VERSION (wrangler.toml [vars]).
// Fehlt sie oder ist sie ungültig: '' (dann zeigt die Seite keinen Hinweis).
function neuesteVersion(env) {
  const x = env && typeof env.NEUESTE_VERSION === 'string' ? env.NEUESTE_VERSION.trim() : '';
  return RE_VERSION.test(x) ? x : '';
}

// true, wenn Version v älter ist als neueste (Teile als Zahlen: 1.0.9 < 1.0.10). Ungültig: false.
function istAelter(v, neueste) {
  if (typeof v !== 'string' || typeof neueste !== 'string' || !RE_VERSION.test(v) || !RE_VERSION.test(neueste)) return false;
  const a = v.split('.').map(Number);
  const b = neueste.split('.').map(Number);
  for (let i = 0; i < 3; i++) if ((a[i] || 0) !== (b[i] || 0)) return (a[i] || 0) < (b[i] || 0); // 1.1 = 1.1.0
  return false;
}

// Alle Link-Parameter in der Reihenfolge, in der die App sie schreibt.
const PARAMETER = ['v', 'b', 'bd', 's', 'm', 'fw', 'l', 'dd', 'jb', 'sp', 'sm', 'a', 'n', 'g', 'f', 'p', 'ps', 'u', 'sb', 'mb', 't', 'ab', 'ok', 'e', 'uz', 'db', 'hb', 'ek', 'hg', 'bt', 'sl'];
// NEU 1.4 (23.11.2026, Christian: "mehr Sprachen"): sl = Systemsprache der PS5 (kommt von der App), gl = Sprache des Geräts, auf dem die
// Seite geöffnet wird (aus dem Accept-Language-Kopf, steht nicht im Link). Beide nur als Sprachkürzel - ohne Region (also kein Land):
// "fr", "pt", "zh-hant" (Schrift statt Land). Damit sieht man, welche Sprachen für die Oberfläche gebraucht werden.
const RE_SPRACHE = /^[a-z]{2,3}(?:-[a-z]{4})?$/;
function geraetSprache(request) {
  const kopf = request && request.headers ? request.headers.get('accept-language') || '' : '';
  if (kopf.length > 200) return null;
  const erstes = kopf.split(',')[0].split(';')[0].trim().toLowerCase();
  if (!erstes || erstes === '*') return null;
  const teile = erstes.split('-');
  const basis = teile[0];
  // NEU 1.4 (Codex-Pruefung 532): nur ein echtes Schrift-Kuerzel direkt nach der Sprache, gegen eine feste Liste - nie ein
  // privater Zusatz (x-...) oder ein beliebiges Wort an spaeterer Stelle (sonst landet z. B. "en-US-x-john" als "en-john" in der DB).
  const SCHRIFTEN = new Set(['hans', 'hant', 'latn', 'cyrl', 'arab', 'hebr', 'grek', 'jpan', 'kana', 'hira', 'kore', 'hang', 'thai', 'deva', 'armn', 'geor', 'mong']);
  const schrift = teile[1] && SCHRIFTEN.has(teile[1]) ? teile[1] : null; // zh-Hant-TW -> zh-hant; fr-FR -> fr; sr-Cyrl -> sr-cyrl
  const kurz = schrift ? `${basis}-${schrift}` : basis;
  return RE_SPRACHE.test(kurz) ? kurz : null;
}
function sprachName(code, l) {
  try {
    const n = new Intl.DisplayNames([l], { type: 'language' }).of(code);
    return n && n.toLowerCase() !== code ? `${n} (${code})` : code;
  } catch (_) {
    return code;
  }
}
// NEU 1.4 (23.11.2026): bt = womit PS5 Cleanup bedient wurde - a App mit eigener Kachel, e ELF-Oberfläche (wie 1.3), w nur Browser
// NEU 1.3 (21.11.2026): hg = Namen der nachgeladenen Programme, die beim Senden liefen (nur Programmnamen wie nanodns, pldmgr - keine Pfade)
const RE_HG = /^[a-z0-9._-]{1,24}(?:,[a-z0-9._-]{1,24}){0,19}$/;
// NEU 1.3: gr = ein Tipp, was nicht geklappt hat (nur bei 👎, feste Liste)
const GRUENDE = {
  fehlt: ['Etwas fehlt in der Liste', 'Something is missing from the list'],
  zuordnung: ['Falsch zugeordnet', 'Wrongly grouped'],
  loeschen: ['Löschen ging nicht', 'Deleting failed'],
  haengt: ['Hängt oder stürzt ab', 'Hangs or crashes'],
};
function grundAus(wert, wertung) {
  return wertung === 'problem' && typeof wert === 'string' && Object.prototype.hasOwnProperty.call(GRUENDE, wert) ? wert : null;
}
const LISTEN = ['e', 'uz', 'hb', 'ek']; // NEU 1.0.10: Listen-Parameter (leer = [])
const ZAHLEN = ['n', 'g', 'f', 'p', 'ps', 'u', 'mb', 't'];
const SCHALTER = ['sb', 'ab', 'ok']; // nur 0 oder 1

function spracheAus(wert) {
  return wert === 'en' ? 'en' : 'de';
}

// holen(name) liefert den rohen Wert (String) oder null.
// Ergebnis: nur geprüfte Werte, alles Ungültige ist null (bzw. bei e: weggelassen).
function pruefeDaten(holen) {
  const roh = (name) => {
    const x = holen(name);
    return typeof x === 'string' && x.length <= (LISTEN.includes(name) ? MAX_ROH_LANG : MAX_ROH) ? x : null;
  };
  const passt = (name, muster) => {
    const x = roh(name);
    return x !== null && muster.test(x) ? x : null;
  };
  const zahl = (name) => {
    const x = passt(name, RE_ZAHL);
    if (x === null) return null;
    const z = Number(x);
    return z <= MAX_ZAHL ? z : null;
  };
  const auswahl = (name, erlaubt) => {
    const x = roh(name);
    return x !== null && erlaubt.includes(x) ? Number(x) : null;
  };

  const d = {
    v: passt('v', RE_VERSION),
    b: ((x) => (x === 'r' || x === 't' ? x : null))(roh('b')),
    bd: pruefeBau(roh('bd')),
    s: auswahl('s', ['0', '1', '2']),
    m: ((x) => (x === null || x === '' ? null : x))(passt('m', RE_MODELL)),
    fw: passt('fw', RE_FIRMWARE),
    l: spracheAus(roh('l')),
    dd: ((x) => (x === null ? null : Number(x)))(passt('dd', RE_KOPPLUNG)),
    jb: pruefeJailbreak(roh('jb')),
    sp: passt('sp', RE_SPEICHER),
    sm: auswahl('sm', ['0', '1', '2', '3']),
    a: pruefeBereiche(roh('a')),
    e: pruefeFehler(roh('e')),
    uz: pruefeUnlesbar(roh('uz')),
    db: pruefeDb(roh('db')),
    hb: pruefeZaehler(roh('hb'), (k) => hat(PROG, k)),
    ek: pruefeZaehler(roh('ek'), (k) => { const [w, a, ...r] = k.split('.'); return !r.length && hat(WEG, w) && hat(ART, a || ''); }),
    hg: passt('hg', RE_HG),
    bt: ((x) => (x === 'a' || x === 'e' || x === 'w' ? x : null))(roh('bt')),
    sl: passt('sl', RE_SPRACHE),
    gl: null, // steht nicht im Link - setzt der Aufrufer aus dem Kopf der Anfrage (geraetSprache)
  };
  for (const name of ZAHLEN) d[name] = zahl(name);
  for (const name of SCHALTER) d[name] = auswahl(name, ['0', '1']);
  return d;
}

// Bau-Stempel JJMMTTHHMM, zusätzlich auf gültiges Datum/Uhrzeit geprüft.
function pruefeBau(x) {
  if (x === null || !RE_BAU.test(x)) return null;
  const [mo, ta, st, mi] = [x.slice(2, 4), x.slice(4, 6), x.slice(6, 8), x.slice(8, 10)].map(Number);
  if (mo < 1 || mo > 12 || ta < 1 || ta > 31 || st > 23 || mi > 59) return null;
  return x;
}

// Kommagetrennt aus fester Liste; Unbekanntes verwerfen, doppelte weg, Reihenfolge wie im Link.
// null = Parameter fehlt, [] = Parameter da, aber nichts Gültiges darin.
function pruefeJailbreak(x) {
  if (x === null) return null;
  const liste = [];
  for (const teil of x.split(',').slice(0, 20)) {
    if (hat(JB, teil) && !liste.includes(teil)) liste.push(teil);
  }
  return liste;
}

function pruefeBereiche(x) {
  if (x === null || !RE_BEREICHE.test(x)) return null;
  const zahlen = x.split('.').map(Number);
  return zahlen.every((z) => z <= MAX_ZAHL) ? zahlen : null;
}

// Fehler „schritt.art.ort.code“, getrennt durch ~ (NEU 1.0.10: bis zu 16, mit „*anzahl“ dahinter; ohne = 1 wie bis 1.0.9).
// Ungültige einzeln verwerfen.
function pruefeFehler(x) {
  const liste = [];
  if (x === null) return liste;
  for (const teil of x.split('~').slice(0, 40)) {
    const [kern, anzRoh, ...zuviel] = teil.split('*');
    if (zuviel.length) continue;
    let anz = 1;
    if (anzRoh !== undefined) {
      if (!RE_ZAHL.test(anzRoh)) continue;
      anz = Number(anzRoh);
      if (anz < 1 || anz > MAX_ZAHL) continue;
    }
    const stuecke = kern.split('.');
    if (stuecke.length !== 4) continue;
    const [schritt, art, ort, code] = stuecke;
    if (!hat(SCHRITT, schritt) || !hat(ART, art) || !hat(ORT, ort) || !RE_CODE.test(code)) continue;
    liste.push(anz === 1 ? { schritt, art, ort, code } : { schritt, art, ort, code, anz });
    if (liste.length === MAX_FEHLER) break;
  }
  return liste;
}

// NEU 1.0.10: nicht lesbare Ordner „bereich.grund*anzahl“, getrennt durch ~ (nur Kürzel aus festen Listen, keine Pfade)
function pruefeUnlesbar(x) {
  const liste = [];
  if (x === null) return liste;
  for (const teil of x.split('~').slice(0, 40)) {
    const m = /^([a-z0-9]{1,8})\.([A-Za-z0-9]{2,16})\*([0-9]{1,6})$/.exec(teil);
    if (!m || !hat(UZ_BEREICH, m[1]) || !RE_UZ_GRUND.test(m[2])) continue;
    const anz = Number(m[3]);
    if (anz < 1 || anz > MAX_ZAHL) continue;
    liste.push({ bereich: m[1], grund: m[2], anz });
    if (liste.length === MAX_UZ) break;
  }
  return liste;
}

// NEU 1.0.10: Sonys Titel-Liste als Zähler „i12.p1.v3“ – nur bekannte Buchstaben, jeder höchstens einmal
function pruefeDb(x) {
  if (x === null || !RE_DB.test(x)) return null;
  const w = {};
  for (const t of x.split('.')) { if (hat(w, t[0])) return null; w[t[0]] = Number(t.slice(1)); }
  return w;
}
// NEU 1.0.10: Kürzel mit Anzahl „kürzel*n~…“ (Programme der Fehler, erfolgreiche Wege) – unbekannte Kürzel fallen weg
function pruefeZaehler(x, erlaubt) {
  const liste = [];
  if (x === null) return liste;
  for (const teil of x.split('~').slice(0, 40)) {
    const m = /^([a-z0-9.]{1,31})\*([0-9]{1,6})$/.exec(teil);
    if (!m || !erlaubt(m[1])) continue;
    const anz = Number(m[2]);
    if (anz < 1 || anz > MAX_ZAHL || liste.some((z) => z.k === m[1])) continue;
    liste.push({ k: m[1], anz });
    if (liste.length === MAX_UZ) break;
  }
  return liste;
}
const dbText = (w) => Object.keys(DB_KZ).filter((k) => hat(w, k)).map((k) => `${k}${w[k]}`).join('.');
const zaehlerText = (l) => l.map((z) => `${z.k}*${z.anz}`).join('~');

// Gibt es überhaupt Gerätedaten? (Sprache zählt nicht.)
function hatGeraetedaten(d) {
  return PARAMETER.some((name) => name !== 'l' && (LISTEN.includes(name) ? d[name].length > 0 : d[name] !== null));
}

// Geprüfte Werte wieder als Text in Link-Schreibweise (für versteckte Felder und Sprachwechsel).
function alsLinkWerte(d) {
  const w = {};
  for (const name of PARAMETER) {
    const x = d[name];
    if (name === 'e') {
      if (x.length) w.e = x.map((f) => `${f.schritt}.${f.art}.${f.ort}.${f.code}${f.anz ? `*${f.anz}` : ''}`).join('~');
    } else if (name === 'uz') {
      if (x.length) w.uz = x.map((u) => `${u.bereich}.${u.grund}*${u.anz}`).join('~');
    } else if (name === 'db') {
      if (x !== null) w.db = dbText(x);
    } else if (name === 'hb' || name === 'ek') {
      if (x.length) w[name] = zaehlerText(x);
    } else if (name === 'jb') {
      if (x !== null) w.jb = x.join(',');
    } else if (name === 'a') {
      if (x !== null) w.a = x.join('.');
    } else if (x !== null) {
      w[name] = String(x);
    }
  }
  return w;
}

// Text aus dem Textfeld: Zeilenumbrüche vereinheitlichen (Browser senden \r\n,
// zählen im Feld aber \n), Steuer- und Richtungszeichen entfernen, Leerraum am Rand weg.
function bereinigeText(wert) {
  if (typeof wert !== 'string') return '';
  return wert
    .replace(/\r\n?/g, '\n')
    .replace(/\t/g, ' ')
    .replace(/[\u0000-\u0008\u000B-\u001F\u007F‪-‮⁦-⁩]/g, '')
    .trim();
}

// ---------------------------------------------------------------------------
// Freitext schwärzen: IP-Adressen (v4/v6), E-Mail-Adressen, MAC-Adressen,
// Folgen von 9+ Ziffern und Telefonnummern mit Leerzeichen/Strichen → „[entfernt]“
// ---------------------------------------------------------------------------

const OKTETT = '(?:25[0-5]|2[0-4][0-9]|1[0-9]{2}|[1-9]?[0-9])';
const RE_EMAIL = /[\p{L}\p{N}._%+-]+@[\p{L}\p{N}-]+(?:\.[\p{L}\p{N}-]+)+/gu;
const RE_MAC = /(?<![0-9A-Fa-f:-])[0-9A-Fa-f]{2}([:-])(?:[0-9A-Fa-f]{2}\1){4}[0-9A-Fa-f]{2}(?![0-9A-Fa-f:-])/g;
const RE_MAC_PUNKT = /(?<![0-9A-Fa-f.])[0-9A-Fa-f]{4}\.[0-9A-Fa-f]{4}\.[0-9A-Fa-f]{4}(?![0-9A-Fa-f.])/g;
const RE_IPV6_KANDIDAT = new RegExp(
  `(?<![0-9A-Za-z:.])(?:[0-9A-Fa-f]{0,4}:){2,7}(?:(?:${OKTETT}\\.){3}${OKTETT}|[0-9A-Fa-f]{0,4})(?:%[0-9A-Za-z]{1,15})?(?![0-9A-Za-z:])`,
  'g'
);
const RE_IPV4 = new RegExp(`(?<![0-9.])(?:${OKTETT}\\.){3}${OKTETT}(?![0-9]|\\.[0-9])`, 'g');
const RE_ZIFFERN = /[0-9]{9,}/g;
const RE_TELEFON = /(?<![\p{L}\p{N}+])(?:\+|\(?0)[0-9 ()/-]{7,}[0-9]/gu;

function istIPv6(kandidat) {
  const ohneZone = kandidat.replace(/%.*$/, '');
  if (!/[0-9A-Fa-f]/.test(ohneZone) || (ohneZone.match(/:/g) || []).length < 2) return false;
  try {
    new URL(`http://[${ohneZone}]/`);
    return true;
  } catch (_) {
    return false;
  }
}

function schwaerze(text) {
  return text
    .replace(RE_EMAIL, ENTFERNT)
    .replace(RE_MAC, ENTFERNT)
    .replace(RE_MAC_PUNKT, ENTFERNT)
    .replace(RE_IPV6_KANDIDAT, (k) => (istIPv6(k) ? ENTFERNT : k))
    .replace(RE_IPV4, ENTFERNT)
    .replace(RE_ZIFFERN, ENTFERNT)
    .replace(RE_TELEFON, (k) => ((k.match(/[0-9]/g) || []).length >= 9 ? ENTFERNT : k));
}

// NEU 1.0.10 (da_Chris86 10.11.2026: „alles soll mitgesendet werden außer Name, IP usw. – privat nicht“): das freiwillig mitgeschickte
// Protokoll. Die Browser-Bedienung bereinigt es schon vor dem Senden (app/fern_seite.html protokollBereinigt); hier ein zweites Mal,
// mit wenigen, schnellen Mustern (kostenloser Plan: 10 ms Rechenzeit je Aufruf). Spiel- und App-Namen bleiben (für die Fehlersuche).
const RE_BENUTZER_ORDNER = /(\/user\/home\/)[0-9A-Fa-f]{4,16}(?![0-9A-Fa-f])/g; // NEU 1.1 (Codex-Prüfung 339): auch vor ":"
const RE_SERIE = /(seriennummer|serien-nr\.?|serial(?: number)?|s\/n)(\s*[:=]?\s*)[A-Z0-9-]{6,}/gi; // NEU 1.1
function bereinigeProtokoll(wert) {
  if (typeof wert !== 'string' || !wert.length) return null;
  let x = wert.length > MAX_PROTOKOLL ? wert.slice(0, MAX_PROTOKOLL) : wert;
  x = x.replace(/\r\n?/g, '\n').replace(/[\u0000-\u0008\u000b\u000c\u000e-\u001f\u007f\u202a-\u202e\u2066-\u2069]/g, '');
  x = x.replace(RE_EMAIL, ENTFERNT).replace(RE_MAC, ENTFERNT).replace(RE_IPV6_KANDIDAT, (k) => (istIPv6(k) ? ENTFERNT : k)).replace(RE_IPV4, ENTFERNT)
    .replace(RE_SERIE, `$1$2${ENTFERNT}`).replace(RE_BENUTZER_ORDNER, '$1[Benutzer]');
  x = x.trim();
  return x.length ? x : null;
}

// Auf höchstens max UTF-16-Einheiten kürzen, ohne ein Emoji zu zerschneiden.
function kuerzeEinheiten(s, max) {
  if (s.length <= max) return s;
  let x = s.slice(0, max);
  if (/[\uD800-\uDBFF]$/.test(x)) x = x.slice(0, -1);
  return x;
}

// Auf höchstens max Zeichen kürzen (mit „…“ am Ende, wenn gekürzt).
function kuerzeZeichen(s, max) {
  const zeichen = Array.from(s);
  return zeichen.length <= max ? s : zeichen.slice(0, max - 1).join('') + '…';
}

// ---------------------------------------------------------------------------
// GET /r
// ---------------------------------------------------------------------------

function seiteRueckmeldung(url, env, request) {
  const daten = pruefeDaten((name) => url.searchParams.get(name));
  daten.gl = geraetSprache(request); // NEU 1.4: wird auf der Seite angezeigt, bevor gesendet wird
  const mitLink = PARAMETER.some((name) => name !== 'l' && url.searchParams.has(name));
  const bereit = istEingerichtet(env);
  const nonce = erzeugeZufall();
  const html = formularSeite(daten, {
    nonce,
    fid: erzeugeZufall(),
    sitekey: bereit ? env.TURNSTILE_SITEKEY : '',
    bereit,
    mitLink,
    wertung: null,
    text: '',
    meldung: bereit ? null : T[daten.l].nichtEingerichtet,
    neueste: neuesteVersion(env),
    protokoll: null, // NEU 1.0.10: kommt im Browser aus dem # des Links (siehe Skript)
    mitProtokoll: false, // NEU 1.0.10 (Christian 10.11.2026 18:15): erweiterte Fehlerdiagnose nur nach ausdrücklicher Zustimmung
  });
  return htmlAntwort(html, bereit ? 200 : 503, { nonce, turnstile: bereit });
}

function istEingerichtet(env) {
  return Boolean(
    env &&
      typeof env.TURNSTILE_SITEKEY === 'string' && env.TURNSTILE_SITEKEY.length > 0 &&
      typeof env.TURNSTILE_SECRET === 'string' && env.TURNSTILE_SECRET.length > 0 &&
      env.DB
  );
}

// ---------------------------------------------------------------------------
// POST /senden
// ---------------------------------------------------------------------------

const SPALTEN = ['zeit', 'wertung', 'text', 'v', 'b', 'bd', 's', 'm', 'fw', 'l', 'dd', 'jb', 'sp', 'sm', 'a',
  'n', 'g', 'f', 'p', 'ps', 'u', 'sb', 'mb', 't', 'ab', 'ok', 'fehler', 'fehler2', 'uz', 'db', 'hb', 'ek', 'hg', 'gr', 'bt', 'gl', 'sl', 'protokoll', 'formular_id'];
// Für Listen ohne das (große) Protokoll – nur ob eins da ist
const SPALTEN_LESEN = ['id', ...SPALTEN.filter((s) => s !== 'formular_id' && s !== 'protokoll'), '(protokoll IS NOT NULL) AS mit_protokoll', 'art', 'quelle'].join(', ');

async function senden(request, env, ctx, url) {
  const art = (request.headers.get('content-type') || '').toLowerCase();
  if (!art.startsWith('application/x-www-form-urlencoded')) {
    return htmlAntwort(fehlerSeite('de', T.de.ungueltigTitel, T.de.ungueltigText), 400);
  }
  const koerper = await leseKoerper(request, MAX_KOERPER);
  if (koerper === null) {
    return htmlAntwort(fehlerSeite('de', T.de.ungueltigTitel, T.de.zuGross), 413);
  }
  const form = new URLSearchParams(koerper);
  const daten = pruefeDaten((name) => form.get(name));
  daten.gl = geraetSprache(request); // NEU 1.4
  const t = T[daten.l];
  const wertungRoh = form.get('wertung');
  const wertung = wertungRoh === 'gut' || wertungRoh === 'problem' ? wertungRoh : null;
  const text = bereinigeText(form.get('text'));
  const token = form.get('cf-turnstile-response') || '';
  const fidRoh = form.get('fid') || '';
  const fid = RE_FID.test(fidRoh) ? fidRoh : null;

  // Bei behebbaren Fehlern die Seite mit Hinweis erneut zeigen (Wertung und Text bleiben erhalten).
  const nochmal = (status, meldung) => {
    const nonce = erzeugeZufall();
    const bereit = istEingerichtet(env);
    const html = formularSeite(daten, {
      nonce,
      fid: fid || erzeugeZufall(),
      sitekey: bereit ? env.TURNSTILE_SITEKEY : '',
      bereit,
      mitLink: hatGeraetedaten(daten),
      wertung,
      grund: grundAus(form.get('gr'), 'problem'),
      text,
      meldung,
      neueste: neuesteVersion(env),
      protokoll: bereinigeProtokoll(form.get('protokoll')), // NEU 1.0.10: bleibt beim erneuten Anzeigen erhalten
      mitProtokoll: form.get('mit_protokoll') === '1',
    });
    return htmlAntwort(html, status, { nonce, turnstile: bereit });
  };

  if (!istEingerichtet(env)) return nochmal(503, t.nichtEingerichtet);
  if (!fid) return nochmal(400, t.formularAlt);

  // Doppelt abgeschickt (Doppel-Tippen, Neu laden, Zurück + nochmal)? Dann einfach wieder „Danke“.
  const schonDa = await sucheFormular(env, fid);
  if (schonDa !== null) return htmlAntwort(dankeSeite(daten.l, schonDa), 200);

  if (!wertung) return nochmal(400, t.fehltWertung);
  if (text.length > MAX_TEXT) return nochmal(400, t.zuLang);
  if (!token || token.length > MAX_TOKEN) return nochmal(400, t.fehltSpamschutz);

  const pruefung = await pruefeTurnstile(token, env.TURNSTILE_SECRET);
  if (!pruefung.ok) {
    if (pruefung.grund === 'nicht_erreichbar') return nochmal(503, t.spamschutzWeg);
    if (pruefung.grund === 'einrichtung') return nochmal(503, t.nichtEingerichtet);
    if (pruefung.grund === 'abgelaufen') return nochmal(403, t.spamschutzAbgelaufen);
    return nochmal(403, t.spamschutzFalsch);
  }

  const sauber = kuerzeEinheiten(schwaerze(text), MAX_TEXT);
  const zeit = new Date().toISOString().replace(/\.\d{3}Z$/, 'Z');
  const werte = {
    ...daten,
    zeit,
    wertung,
    text: sauber.length > 0 ? sauber : null,
    jb: daten.jb === null ? null : daten.jb.join(','),
    a: daten.a === null ? null : daten.a.join('.'),
    fehler: daten.e.length ? JSON.stringify(daten.e.slice(0, MAX_FEHLER_ALT).map(({ schritt, art, ort, code }) => ({ schritt, art, ort, code }))) : null,
    fehler2: daten.e.length ? JSON.stringify(daten.e) : null,
    uz: daten.uz.length ? daten.uz.map((u) => `${u.bereich}.${u.grund}*${u.anz}`).join('~') : null,
    db: daten.db === null ? null : dbText(daten.db),
    hb: daten.hb.length ? zaehlerText(daten.hb) : null,
    ek: daten.ek.length ? zaehlerText(daten.ek) : null,
    gr: grundAus(form.get('gr'), wertung),
    protokoll: form.get('mit_protokoll') === '1' ? bereinigeProtokoll(form.get('protokoll')) : null,
    formular_id: fid,
  };
  const zeile = await env.DB.prepare(
    `INSERT INTO meldungen (${SPALTEN.join(', ')}) VALUES (${SPALTEN.map(() => '?').join(', ')}) ` +
      'ON CONFLICT (formular_id) DO NOTHING RETURNING id'
  )
    .bind(...SPALTEN.map((s) => werte[s]))
    .first();

  if (!zeile) {
    // Gleichzeitig doppelt abgeschickt: die andere Anfrage hat schon gespeichert.
    return htmlAntwort(dankeSeite(daten.l, await sucheFormular(env, fid)), 200);
  }

  // Benachrichtigung erst NACH dem Speichern und im Hintergrund – sie kann das Speichern nie verhindern.
  const auftrag = benachrichtige(env, url.origin, zeile.id, zeit, daten, wertung, werte.text);
  if (ctx && typeof ctx.waitUntil === 'function') ctx.waitUntil(auftrag);
  else await auftrag;

  return htmlAntwort(dankeSeite(daten.l, zeile.id), 200);
}

// ---------------------------------------------------------------------------
// NEU 1.1: GET /bereit und POST /direkt
// ---------------------------------------------------------------------------
// Die App sendet die Rückmeldung per Knopfdruck selbst (am Fernseher gibt es kein Turnstile); die Browser-Bedienung schickt sie vom
// Handy/PC aus. Schutz statt Turnstile: nur vollständige Gerätedaten im bekannten Format, Formular-Nummer im festen Format, höchstens
// DIREKT_TAGESLIMIT Meldungen pro UTC-Tag insgesamt (Zähler in D1 - ohne IP oder sonst etwas über den Absender).
const DIREKT_TAGESLIMIT = 300;
const DIREKT_TEXT = 200; // Zeichen - wie das Textfeld in der App
const RE_FID_DIREKT = /^(ps5|web)-[0-9a-f]{18}$/;
const DIREKT_KOPF = {
  'Content-Type': 'application/json; charset=utf-8',
  'Cache-Control': 'no-store',
  'X-Content-Type-Options': 'nosniff',
  'Referrer-Policy': 'no-referrer',
  'Access-Control-Allow-Origin': '*', // die Browser-Bedienung läuft unter der Adresse der PS5 im Heimnetz
};
function jsonAntwort(obj, status) {
  return new Response(JSON.stringify(obj), { status, headers: DIREKT_KOPF });
}
function bereit() {
  return new Response('ok', { status: 200, headers: { ...DIREKT_KOPF, 'Content-Type': 'text/plain; charset=utf-8' } });
}
async function direkt(request, env, ctx, url) {
  const art = (request.headers.get('content-type') || '').toLowerCase();
  if (!art.startsWith('application/x-www-form-urlencoded')) return jsonAntwort({ ok: false, fehler: 'format' }, 400);
  if (!env.DB) return jsonAntwort({ ok: false, fehler: 'eingerichtet' }, 503);
  const koerper = await leseKoerper(request, MAX_KOERPER);
  if (koerper === null) return jsonAntwort({ ok: false, fehler: 'gross' }, 413);
  const form = new URLSearchParams(koerper);
  const daten = pruefeDaten((name) => form.get(name));
  daten.gl = geraetSprache(request); // NEU 1.4: bei der Browser-Bedienung die Sprache des Handys/PCs
  const quelle = form.get('quelle') === 'ps5' || form.get('quelle') === 'browser' ? form.get('quelle') : null;
  const bereinigung = form.get('art') === 'komplett' || form.get('art') === 'auswahl' ? form.get('art') : null;
  const wertung = form.get('wertung') === 'gut' || form.get('wertung') === 'problem' ? form.get('wertung') : null;
  const fid = RE_FID_DIREKT.test(form.get('fid') || '') ? form.get('fid') : null;
  const text = bereinigeText(form.get('text'));
  // nur, was im Format von PS5 Cleanup kommt: Version und Gerätedaten wie im QR-Link
  // Codex-Prüfung 339 (P2): wie die App sie schickt - Version, Fassung, Firmware und Zeitpunkt; die Version allein reicht nicht
  if (!quelle || !wertung || !fid || !daten.v || !daten.b || !daten.fw || daten.s === null) return jsonAntwort({ ok: false, fehler: 'daten' }, 400);
  if (text.length > DIREKT_TEXT) return jsonAntwort({ ok: false, fehler: 'text' }, 400);

  const schonDa = await sucheFormular(env, fid);
  if (schonDa !== null) return jsonAntwort({ ok: true, id: schonDa }, 200);

  const zeit = new Date().toISOString().replace(/\.\d{3}Z$/, 'Z');
  const tag = zeit.slice(0, 10);
  const zaehler = await env.DB.prepare(
    'INSERT INTO direkt_tage (tag, anzahl) VALUES (?, 1) ON CONFLICT (tag) DO UPDATE SET anzahl = anzahl + 1 WHERE anzahl < ? RETURNING anzahl'
  )
    .bind(tag, DIREKT_TAGESLIMIT)
    .first();
  if (!zaehler) return jsonAntwort({ ok: false, fehler: 'limit' }, 429);
  if (zaehler.anzahl === 1) await env.DB.prepare("DELETE FROM direkt_tage WHERE tag < date(?, '-7 days')").bind(tag).run();

  const sauber = kuerzeEinheiten(schwaerze(text), DIREKT_TEXT);
  const werte = {
    ...daten,
    zeit,
    wertung,
    text: sauber.length > 0 ? sauber : null,
    jb: daten.jb === null ? null : daten.jb.join(','),
    a: daten.a === null ? null : daten.a.join('.'),
    fehler: daten.e.length ? JSON.stringify(daten.e.slice(0, MAX_FEHLER_ALT).map(({ schritt, art, ort, code }) => ({ schritt, art, ort, code }))) : null,
    fehler2: daten.e.length ? JSON.stringify(daten.e) : null,
    uz: daten.uz.length ? daten.uz.map((u) => `${u.bereich}.${u.grund}*${u.anz}`).join('~') : null,
    db: daten.db === null ? null : dbText(daten.db),
    hb: daten.hb.length ? zaehlerText(daten.hb) : null,
    ek: daten.ek.length ? zaehlerText(daten.ek) : null,
    gr: grundAus(form.get('gr'), wertung),
    protokoll: form.get('mit_protokoll') === '1' ? bereinigeProtokoll(form.get('protokoll')) : null,
    formular_id: fid, // ps5-/web- und 18 Zeichen = 22 wie bei /senden
    art: bereinigung,
    quelle,
  };
  const spalten = [...SPALTEN, 'art', 'quelle'];
  const zeile = await env.DB.prepare(
    `INSERT INTO meldungen (${spalten.join(', ')}) VALUES (${spalten.map(() => '?').join(', ')}) ON CONFLICT (formular_id) DO NOTHING RETURNING id`
  )
    .bind(...spalten.map((x) => werte[x]))
    .first();
  if (!zeile) return jsonAntwort({ ok: true, id: await sucheFormular(env, fid) }, 200);
  const auftrag = benachrichtige(env, url.origin, zeile.id, zeit, daten, wertung, werte.text);
  if (ctx && typeof ctx.waitUntil === 'function') ctx.waitUntil(auftrag);
  else await auftrag;
  return jsonAntwort({ ok: true, id: zeile.id }, 200);
}

async function sucheFormular(env, fid) {
  const z = await env.DB.prepare('SELECT id FROM meldungen WHERE formular_id = ?').bind(fid).first();
  return z ? z.id : null;
}

async function leseKoerper(request, max) {
  const laengeKopf = request.headers.get('content-length');
  if (laengeKopf !== null && Number(laengeKopf) > max) return null;
  if (!request.body) return '';
  const leser = request.body.getReader();
  const teile = [];
  let laenge = 0;
  for (;;) {
    const { done, value } = await leser.read();
    if (done) break;
    laenge += value.byteLength;
    if (laenge > max) {
      try {
        await leser.cancel();
      } catch (_) {
        /* egal */
      }
      return null;
    }
    teile.push(value);
  }
  const alles = new Uint8Array(laenge);
  let pos = 0;
  for (const teil of teile) {
    alles.set(teil, pos);
    pos += teil.byteLength;
  }
  return new TextDecoder().decode(alles);
}

// Turnstile serverseitig prüfen. Die IP des Besuchers wird bewusst NICHT
// mitgeschickt (der Parameter remoteip ist freiwillig).
async function pruefeTurnstile(token, secret) {
  let antwort;
  try {
    antwort = await fetch(SITEVERIFY_URL, {
      method: 'POST',
      body: new URLSearchParams({ secret, response: token }),
      signal: AbortSignal.timeout(10000),
    });
  } catch (_) {
    return { ok: false, grund: 'nicht_erreichbar' };
  }
  let ergebnis;
  try {
    ergebnis = await antwort.json();
  } catch (_) {
    return { ok: false, grund: 'nicht_erreichbar' };
  }
  if (ergebnis && ergebnis.success === true) return { ok: true };
  const codes = ergebnis && Array.isArray(ergebnis['error-codes']) ? ergebnis['error-codes'] : [];
  if (codes.includes('timeout-or-duplicate')) return { ok: false, grund: 'abgelaufen' };
  if (codes.includes('missing-input-secret') || codes.includes('invalid-input-secret')) {
    return { ok: false, grund: 'einrichtung' };
  }
  if (codes.includes('internal-error') || !antwort.ok) return { ok: false, grund: 'nicht_erreichbar' };
  return { ok: false, grund: 'ungueltig' };
}

// ---------------------------------------------------------------------------
// Benachrichtigung an Home Assistant (Webhook)
// ---------------------------------------------------------------------------

function webhookNachricht(origin, id, daten, wertung, text) {
  const t = T.de;
  const fassung = daten.b === 't' ? 'Test' : daten.b === 'r' ? 'normal' : 'Fassung unbekannt';
  const teile = [
    daten.m !== null ? daten.m : 'Modell unbekannt',
    `FW ${daten.fw !== null ? daten.fw : 'unbekannt'}`,
    `${daten.v !== null ? daten.v : 'Version unbekannt'}/${fassung}`,
    daten.e.length ? `Fehler: ${fehlerKlartext(daten.e[0], 'de', ', ')}` : 'kein Fehler gemeldet',
  ];
  if (text) teile.push(`„${kuerzeZeichen(text.replace(/\s+/g, ' '), WEBHOOK_TEXT)}“`);
  return {
    titel: `PS5 Cleanup: ${wertung === 'problem' ? t.problem : t.gut}`,
    text: teile.join(' · '),
    link: `${origin}/uebersicht#m${id}`,
  };
}

async function zaehleHoch(env, schluessel, grenze) {
  // Zähler in D1 hochzählen – aber nur, solange er unter der Grenze liegt (in einem Schritt, ohne Wettlauf). null = Grenze erreicht.
  return env.DB.prepare(
    'INSERT INTO benachrichtigungen (tag, anzahl) VALUES (?, 1) ' +
      'ON CONFLICT (tag) DO UPDATE SET anzahl = anzahl + 1 WHERE anzahl < ? RETURNING anzahl'
  )
    .bind(schluessel, grenze)
    .first();
}

async function benachrichtige(env, origin, id, zeit, daten, wertung, text) {
  try {
    const ziel = env.HA_WEBHOOK_URL;
    if (typeof ziel !== 'string' || !/^https:\/\/[^\s]+$/i.test(ziel)) return; // nicht gesetzt → nichts senden
    const tag = zeit.slice(0, 10); // UTC-Tag, z. B. 2026-11-03
    // 👎 immer (eigener Zähler nur gegen Fluten), Test-Fassung eigener Zähler, sonst das 👍-Tageslimit
    const schluessel = wertung === 'problem' ? `${tag}-p` : daten.b === 't' ? `${tag}-t` : tag;
    const grenze = wertung === 'problem' ? PROBLEM_LIMIT : daten.b === 't' ? TEST_LIMIT : TAGESLIMIT;
    const zaehler = await zaehleHoch(env, schluessel, grenze);
    if (!zaehler) {
      // Grenze erreicht: ein 👍 der normalen Fassung wird für die stündliche Sammelmeldung mitgezählt, sonst nur gespeichert
      if (wertung !== 'problem' && daten.b !== 't') {
        await env.DB.prepare(
          'INSERT INTO ha_sammel (id, anzahl, seit) VALUES (1, 1, ?) ON CONFLICT (id) DO UPDATE SET anzahl = anzahl + 1'
        )
          .bind(zeit)
          .run();
      }
      return;
    }
    if (zaehler.anzahl === 1) {
      // Erster des Tages (je Zähler): alte Zählerzeilen (älter als 7 Tage, auch tag-p/tag-t) aufräumen - Codex-Prüfung 559.
      await env.DB.prepare("DELETE FROM benachrichtigungen WHERE tag < date(?, '-7 days')").bind(tag).run();
    }
    await fetch(ziel, {
      method: 'POST',
      headers: { 'content-type': 'application/json' },
      body: JSON.stringify(webhookNachricht(origin, id, daten, wertung, text)),
      signal: AbortSignal.timeout(10000),
    });
  } catch (_) {
    // Fehler schlucken: die Meldung ist längst gespeichert. Nichts loggen.
  }
}

// NEU 1.4: stündlich (Cron in wrangler.toml) - gesammelte 👍 als eine Meldung. Die Zeile wird in einem Schritt entnommen (DELETE …
// RETURNING), damit nichts doppelt kommt; scheitert das Senden, ist diese eine Sammelmeldung verloren (die Rückmeldungen selbst nicht).
const UHR_BERLIN = new Intl.DateTimeFormat('de-DE', { timeZone: 'Europe/Berlin', hour: '2-digit', minute: '2-digit' });
const TAG_BERLIN = new Intl.DateTimeFormat('de-DE', { timeZone: 'Europe/Berlin', day: '2-digit', month: '2-digit' });
function sammelNachricht(origin, anzahl, seit, jetzt) {
  const d = new Date(seit);
  const gleicherTag = !isNaN(d) && TAG_BERLIN.format(d) === TAG_BERLIN.format(jetzt);
  const ab = isNaN(d) ? '' : `seit ${gleicherTag ? '' : TAG_BERLIN.format(d) + ' '}${UHR_BERLIN.format(d)} Uhr · `;
  return {
    titel: `PS5 Cleanup: ${anzahl} weitere${anzahl === 1 ? 's' : ''} 👍`,
    text: `${ab}einzeln kommen höchstens ${TAGESLIMIT} 👍 am Tag, 👎 immer`,
    link: `${origin}/uebersicht`,
  };
}
async function sammelSenden(env, jetzt = new Date()) {
  try {
    const ziel = env.HA_WEBHOOK_URL;
    if (!env.DB || typeof ziel !== 'string' || !/^https:\/\/[^\s]+$/i.test(ziel)) return;
    const z = await env.DB.prepare('DELETE FROM ha_sammel WHERE id = 1 RETURNING anzahl, seit').first();
    if (!z || !(z.anzahl > 0)) return;
    const origin = typeof env.OEFFENTLICHE_ADRESSE === 'string' && /^https:\/\/[^\s/]+$/i.test(env.OEFFENTLICHE_ADRESSE)
      ? env.OEFFENTLICHE_ADRESSE : 'https://feedback.ps5cleanup.workers.dev';
    await fetch(ziel, {
      method: 'POST',
      headers: { 'content-type': 'application/json' },
      body: JSON.stringify(sammelNachricht(origin, z.anzahl, z.seit, jetzt)),
      signal: AbortSignal.timeout(10000),
    });
  } catch (_) {
    // still - wie benachrichtige
  }
}

// ---------------------------------------------------------------------------
// GET /uebersicht und GET /export.json (Basic Auth)
// ---------------------------------------------------------------------------

function nichtAngemeldet() {
  const antwort = htmlAntwort(fehlerSeite('de', 'Anmeldung nötig', 'Diese Seite ist mit einem Passwort geschützt.'), 401);
  antwort.headers.set('WWW-Authenticate', 'Basic realm="PS5 Cleanup Uebersicht", charset="UTF-8"');
  return antwort;
}

// NEU 1.4: Die Übersicht ist eine Seite, die ihre Daten selbst lädt (/uebersicht.json) und im Browser auswertet
// (Konsolen, Spiele, Programme, Fehler, Leistung - auch aus den Protokollen). Der Worker reicht nur durch:
// kostenloser Plan, 10 ms CPU je Aufruf. Quelle der Seite: uebersicht/*.js, *.css - eingebaut mit "npm run seite".
async function uebersicht(request, env) {
  if (!(await istAngemeldet(request, env))) return nichtAngemeldet();
  if (!env.DB) return htmlAntwort(fehlerSeite('de', 'Nicht eingerichtet', 'Die Datenbank (D1-Bindung „DB“) fehlt.'), 503);
  const nonce = erzeugeZufall();
  return htmlAntwort(uebersichtSeite(nonce), 200, { nonce, skript: true });
}

// NEU 1.4: Daten der Übersicht in Stücken (Schlüssel: id aufsteigend).
// teil=basis: alle Spalten außer dem Protokoll; teil=protokolle: nur id und Protokoll.
// D1 erlaubt laut Doku höchstens 32 Argumente je SQL-Funktion und 2 MB je Wert - 10 zu einem Wert zusammengefasste Protokolle mit
// vielen Sonderzeichen wären darüber (Codex-Prüfung 548). Darum: Meldungen als normale Zeilen, JSON im Worker (200 Zeilen ≈ 1 ms);
// Protokolle je Zeile als JSON aus D1, hier nur aneinandergehängt (kostenloser Plan: 10 ms CPU je Aufruf).
const UEB_BASIS_STUECK = 200;
const UEB_PROT_STUECK = 5;
const UEB_SPALTEN = ['id', 'zeit', 'wertung', 'text', 'v', 'b', 'bd', 's', 'm', 'fw', 'l', 'dd', 'jb', 'sp', 'sm', 'a', 'n', 'g', 'f', 'p', 'ps', 'u',
  'sb', 'mb', 't', 'ab', 'ok', 'uz', 'db', 'hb', 'ek', 'hg', 'gr', 'bt', 'gl', 'sl', 'art', 'quelle', 'einordnung'];   // NEU 30.11.2026: Vermerk des Entwicklers
const UEB_BASIS_SQL =
  `SELECT ${UEB_SPALTEN.join(', ')}, COALESCE(fehler2, fehler) AS e, (protokoll IS NOT NULL) AS mit_protokoll ` +
  `FROM meldungen WHERE id > ? ORDER BY id LIMIT ${UEB_BASIS_STUECK}`;
// Protokolle: D1 wandelt jedes einzeln in JSON um (je Wert höchstens ~240 KB, weit unter 2 MB), der Worker hängt die fertigen Texte nur
// aneinander - JSON.stringify von 10 × 120.000 Sonderzeichen hätte hier ~8 ms gekostet. Je Stück 5 Protokolle (schlimmster Fall
// ~2 ms); die Seite holt dafür 4 Stücke gleichzeitig.
const UEB_PROT_SQL =
  "SELECT id, json_object('id', id, 'p', protokoll) AS zeile FROM meldungen WHERE id > ? AND protokoll IS NOT NULL " +
  `ORDER BY id LIMIT ${UEB_PROT_STUECK}`;
function fehlerListe(roh) {
  if (typeof roh !== 'string' || !roh) return [];
  try {
    const x = JSON.parse(roh);
    return Array.isArray(x) ? x : [];
  } catch {
    return [];
  }
}

async function uebersichtDaten(request, env, url) {
  if (!(await istAngemeldet(request, env))) return nichtAngemeldet();
  const kopf = { ...sicherheitsHeader({}), 'Content-Type': 'application/json; charset=utf-8' };
  if (!env.DB) return new Response('{"fehler":"eingerichtet"}', { status: 503, headers: kopf });
  const teil = url.searchParams.get('teil');
  // NEU 28.11.2026: Download-Zähler der Not-Download-Seite (Tabelle downloads: Tag, Datei, Anzahl - keine Nutzerdaten)
  if (teil === 'downloads') {
    let zeilen = [];
    try {
      const { results } = await env.DB.prepare('SELECT tag, datei, anzahl FROM downloads ORDER BY tag DESC, datei LIMIT 400').all();
      zeilen = (results || []).map((z) => ({ tag: String(z.tag), datei: String(z.datei), anzahl: Number(z.anzahl) || 0 }));
    } catch (e) {
      zeilen = [];
    }
    return new Response(JSON.stringify({ zeilen }), { status: 200, headers: kopf });
  }
  const abRoh = url.searchParams.get('ab') || '0';
  if ((teil !== 'basis' && teil !== 'protokolle') || !/^[0-9]{1,12}$/.test(abRoh)) {
    return new Response('{"fehler":"anfrage"}', { status: 400, headers: kopf });
  }
  const ab = Number(abRoh);
  const basis = teil === 'basis';
  const groesse = basis ? UEB_BASIS_STUECK : UEB_PROT_STUECK;
  const { results } = await env.DB.prepare(basis ? UEB_BASIS_SQL : UEB_PROT_SQL).bind(ab).all();
  const zeilen = results || [];
  const bis = zeilen.length ? Number(zeilen[zeilen.length - 1].id) : ab;
  let json;
  if (basis) {
    for (const z of zeilen) z.e = fehlerListe(z.e);
    json = JSON.stringify({ weiter: zeilen.length === groesse, bis, zeilen });
  } else {
    json = `{"weiter":${zeilen.length === groesse},"bis":${bis},"zeilen":[${zeilen.map((z) => z.zeile).join(',')}]}`;
  }
  return new Response(json, { status: 200, headers: kopf });
}

const EXPORT_STUECK = 500;
const ja_nein_json = (stelle) => `CASE substr(sp, ${stelle}, 1) WHEN '1' THEN 'true' ELSE 'false' END`;
const BEREICH_ARRAY = "'[' || replace(a, '.', ',') || ']'";
const EXPORT_SQL =
  'SELECT COUNT(*) AS anzahl, MAX(id) AS bis, json_group_array(json(zeile)) AS teil FROM (' +
  'SELECT id, json_object(' +
  "'id', id, 'zeit', zeit, 'wertung', wertung, 'text', text, 'v', v, 'b', b, 'bd', bd, 's', s, 'm', m, 'fw', fw, 'l', l, 'dd', dd, " +
  "'jb', json(CASE WHEN jb IS NULL THEN 'null' WHEN jb = '' THEN '[]' ELSE '[\"' || replace(jb, ',', '\",\"') || '\"]' END), " +
  `'sp', json(CASE WHEN sp IS NULL THEN 'null' ELSE '{"m2":' || ${ja_nein_json(1)} || ',"ext":' || ${ja_nein_json(2)} || ',"usb":' || ${ja_nein_json(3)} || '}' END), ` +
  "'sm', sm, " +
  `'a', json(CASE WHEN a IS NULL THEN 'null' ELSE json_object(${BEREICHE.map(([k], i) => `'${k}', json_extract(${BEREICH_ARRAY}, '$[${i}]')`).join(', ')}) END), ` +
  "'n', n, 'g', g, 'f', f, 'p', p, 'ps', ps, 'u', u, 'sb', sb, 'mb', mb, 't', t, 'ab', ab, 'ok', ok, " +
  "'e', json(COALESCE(fehler2, fehler, '[]')), 'uz', uz, 'db', db, 'hb', hb, 'ek', ek, 'hg', hg, 'gr', gr, 'bt', bt, 'gl', gl, 'sl', sl, 'protokoll', (protokoll IS NOT NULL), 'art', art, 'quelle', quelle" +
  `) AS zeile FROM meldungen WHERE id > ? ORDER BY id LIMIT ${EXPORT_STUECK})`;
const EXPORT_HINWEIS =
  'Zeiten in UTC. Kurznamen wie im QR-Link: v Version, b Fassung (r normal, t Test), bd Bau-Stempel JJMMTTHHMM, ' +
  's Zeitpunkt (0 vor, 1 nach dem Nachschauen, 2 am Ende), m Modell, fw Firmware, l Sprache, dd Laufwerks-Kopplung (-1 nicht abgefragt), ' +
  'jb Jailbreak-Einstiege, sp Speicher, sm ShadowMount (0 keine Spiele, 1 Spiele vorhanden, 2 vor dem Löschen angehalten, 3 unklar), ' +
  'a Einträge je Bereich, n gefunden, g ausgewählt, f Fehler, p teilweise entfernt, ps vom PS4-Schutz zurückgehalten, ' +
  'u nicht geprüfte Ordner (nicht lesbar oder zu tief, geschützt), sb Speicherbremse, mb höchster Speicherverbrauch MB, t Dauer s, ab abgebrochen, ok Ergebnis laut App, ' +
  'e Fehlerliste (schritt, art, ort, code, ab 1.0.10 anz = wie oft; code g-... = Grund ohne Fehlernummer), ' +
  'uz nicht geprüfte Ordner nach Bereich.Grund*Anzahl (ab 1.0.10), db Sonys Titel-Liste (i installiert, p Platzhalter, x Laufwerk fehlt, ' +
  'w widersprüchlich, v ohne Installation, u unklar), hb Programme der Fehler, ek erfolgreiche Wege (weg.art), ' +
  'protokoll = erweiterte Fehlerdiagnose (bereinigtes Protokoll) mitgeschickt (ansehen: /protokoll?id=), ' +
  'art = Art der Bereinigung (auswahl selbst ausgewählt, komplett alles bereinigen; ab 1.1), quelle = direkt gesendet (ps5 aus der App, browser aus der Browser-Bedienung; ab 1.1), ' +
  'hg Programme im Hintergrund (ab 1.3), gr Grund bei 👎 (ab 1.3), bt Bedienung (a App mit eigener Kachel, e ELF-Oberfläche, w nur Browser; ab 1.4), ' +
  'gl Sprache des Geräts, auf dem die Seite geöffnet wurde (nur Sprachkürzel, ab 23.11.2026), sl Systemsprache der PS5 (ab 1.4).';

// NEU 1.0.10: ein mitgeschicktes Protokoll als reiner Text (gleiche Anmeldung wie die Übersicht)
async function protokollAnsehen(request, env, url) {
  if (!(await istAngemeldet(request, env))) return nichtAngemeldet();
  if (!env.DB) return htmlAntwort(fehlerSeite('de', 'Nicht eingerichtet', 'Die Datenbank (D1-Bindung „DB“) fehlt.'), 503);
  const id = Number(url.searchParams.get('id'));
  if (!Number.isInteger(id) || id < 1) return htmlAntwort(fehlerSeite('de', '404', T.de.nichtGefunden), 404);
  const z = await env.DB.prepare('SELECT protokoll FROM meldungen WHERE id = ?').bind(id).first();
  if (!z || typeof z.protokoll !== 'string') return htmlAntwort(fehlerSeite('de', '404', 'Zu dieser Meldung gibt es kein Protokoll.'), 404);
  return new Response(z.protokoll, {
    status: 200,
    headers: {
      'Content-Type': 'text/plain; charset=utf-8',
      'Cache-Control': 'no-store',
      'X-Content-Type-Options': 'nosniff',
      'Content-Disposition': `inline; filename="ps5cleanup_meldung_${id}.txt"`,
    },
  });
}

async function exportJson(request, env) {
  if (!(await istAngemeldet(request, env))) return nichtAngemeldet();
  if (!env.DB) return htmlAntwort(fehlerSeite('de', 'Nicht eingerichtet', 'Die Datenbank (D1-Bindung „DB“) fehlt.'), 503);
  // Das JSON baut die Datenbank selbst (json_object / json_group_array), in Stücken zu je 500 Meldungen.
  // So bleibt die Rechenzeit im Worker auch bei vielen Meldungen klein (kostenloser Plan: 10 ms CPU je Aufruf).
  const teile = [];
  let anzahl = 0;
  let ab = 0;
  for (let runde = 0; runde < 900; runde++) {
    const stueck = await env.DB.prepare(EXPORT_SQL).bind(ab).first();
    if (!stueck || !stueck.anzahl) break;
    teile.push(stueck.teil.slice(1, -1));
    anzahl += stueck.anzahl;
    ab = stueck.bis;
    if (stueck.anzahl < EXPORT_STUECK) break;
  }
  const jetzt = new Date().toISOString().replace(/\.\d{3}Z$/, 'Z');
  const kopf = { erzeugt: jetzt, anzahl, hinweis: EXPORT_HINWEIS };
  const json = `${JSON.stringify(kopf).slice(0, -1)},"meldungen":[\n${teile.join(',\n')}\n]}\n`;
  return new Response(json, {
    status: 200,
    headers: {
      ...sicherheitsHeader({}),
      'Content-Type': 'application/json; charset=utf-8',
      'Content-Disposition': `attachment; filename="ps5cleanup-rueckmeldungen-${jetzt.slice(0, 10)}.json"`,
    },
  });
}

async function istAngemeldet(request, env) {
  const soll = env.UEBERSICHT_PASSWORT;
  if (typeof soll !== 'string' || soll.length === 0) return false; // ohne Passwort immer gesperrt
  let ist = '';
  const kopf = request.headers.get('authorization') || '';
  const treffer = /^Basic[ ]+([A-Za-z0-9+/=]+)[ ]*$/i.exec(kopf);
  if (treffer) {
    try {
      const binaer = atob(treffer[1]);
      const bytes = Uint8Array.from(binaer, (z) => z.charCodeAt(0));
      const klar = new TextDecoder().decode(bytes);
      const doppelpunkt = klar.indexOf(':');
      if (doppelpunkt >= 0) ist = klar.slice(doppelpunkt + 1); // Benutzername ist egal
    } catch (_) {
      ist = '';
    }
  }
  const gleich = await zeitkonstantGleich(ist, soll);
  return treffer !== null && gleich;
}

// Vergleich in konstanter Zeit: beide Seiten werden gehasht (gleiche Länge),
// dann Byte für Byte ohne vorzeitigen Abbruch verglichen.
async function zeitkonstantGleich(a, b) {
  const kodierer = new TextEncoder();
  const [ha, hb] = await Promise.all([
    crypto.subtle.digest('SHA-256', kodierer.encode(a)),
    crypto.subtle.digest('SHA-256', kodierer.encode(b)),
  ]);
  const x = new Uint8Array(ha);
  const y = new Uint8Array(hb);
  let unterschied = 0;
  for (let i = 0; i < x.length; i++) unterschied |= x[i] ^ y[i];
  return unterschied === 0;
}

// ---------------------------------------------------------------------------
// Antworten und Sicherheits-Header
// ---------------------------------------------------------------------------

function erzeugeZufall() {
  const bytes = new Uint8Array(16);
  crypto.getRandomValues(bytes);
  return btoa(String.fromCharCode(...bytes)).replace(/[+/=]/g, (z) => ({ '+': '-', '/': '_', '=': '' })[z]);
}

function inhaltsRichtlinie(opt) {
  const teile = ["default-src 'none'"];
  if (opt.turnstile && opt.nonce) {
    teile.push(`script-src 'nonce-${opt.nonce}' ${TURNSTILE_HOST}`);
    teile.push(`frame-src ${TURNSTILE_HOST}`);
    teile.push("connect-src 'self'");
  } else if (opt.skript && opt.nonce) {
    // NEU 1.4: Übersicht - nur die eigenen Skripte mit Einmal-Schlüssel, Daten nur von dieser Adresse
    teile.push(`script-src 'nonce-${opt.nonce}'`);
    teile.push("connect-src 'self'");
  }
  // Stile nur inline (keine externen Schriften/Stylesheets). Alle Ausgaben werden escaped.
  teile.push("style-src 'unsafe-inline'");
  teile.push("form-action 'self'");
  teile.push("base-uri 'none'");
  teile.push("frame-ancestors 'none'");
  return teile.join('; ');
}

function sicherheitsHeader(opt) {
  return {
    'Content-Security-Policy': inhaltsRichtlinie(opt),
    'X-Content-Type-Options': 'nosniff',
    'Referrer-Policy': 'no-referrer',
    'X-Frame-Options': 'DENY',
    'Permissions-Policy': 'camera=(), microphone=(), geolocation=(), payment=(), usb=()',
    'Strict-Transport-Security': 'max-age=31536000',
    'Cache-Control': 'no-store',
    'X-Robots-Tag': 'noindex, nofollow',
  };
}

function htmlAntwort(html, status, opt = {}) {
  return new Response(html, {
    status,
    headers: { 'Content-Type': 'text/html; charset=utf-8', ...sicherheitsHeader(opt) },
  });
}

const ESC_ZEICHEN = { '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' };
function esc(wert) {
  const s = String(wert === null || wert === undefined ? '' : wert);
  return /[&<>"']/.test(s) ? s.replace(/[&<>"']/g, (z) => ESC_ZEICHEN[z]) : s;
}

// ---------------------------------------------------------------------------
// Texte
// ---------------------------------------------------------------------------

const T = {
  de: {
    lang: 'de',
    titel: 'PS5 Cleanup – Rückmeldung',
    imLink: 'Diese Angaben stehen im Link:',
    ohneDaten: 'Diese Rückmeldung wird ohne Gerätedaten gesendet – im Link stehen keine Angaben.',
    unbekannt: 'unbekannt',
    ja: 'ja',
    nein: 'nein',
    gruppe: { programm: 'Programm', konsole: 'Konsole', umgebung: 'Umgebung', ergebnis: 'Ergebnis', fehler: 'Fehler', unlesbar: 'Nicht geprüfte Ordner (Bereich · Grund)',
      programme: 'Fehler gehören zu', hintergrund: 'Liefen im Hintergrund (Programmnamen)', erfolge: 'Geklappt', erfolgeSim: 'Wäre gelöscht worden (Simulation – nichts gelöscht)', datenbank: 'Sonys Titel-Liste (nur gelesen)' },
    feld: {
      v: 'Version',
      b: 'Fassung',
      bd: 'Bau',
      s: 'Zeitpunkt',
      l: 'Seitensprache',
      m: 'Modell',
      fw: 'Firmware',
      dd: 'Laufwerks-Kopplung',
      jb: 'Jailbreak-Einstiege',
      sp: 'Speicher',
      sm: 'ShadowMount',
      bt: 'Bedienung',
      sl: 'Sprache der PS5',
      gl: 'Sprache deines Geräts',
      a: 'Einträge je Bereich',
      n: 'Gefundene Einträge',
      g: 'Zum Löschen ausgewählt',
      f: 'Fehler',
      p: 'Nur teilweise entfernt',
      ps: 'Vom PS4-Schutz zurückgehalten',
      u: 'Nicht geprüfte Ordner',
      sb: 'Speicherbremse',
      mb: 'Höchster Speicherverbrauch',
      t: 'Dauer des Nachschauens',
      ab: 'Abgebrochen',
      ok: 'Ergebnis laut App',
    },
    b: { r: 'normale Fassung (löscht)', t: 'Test-Fassung (löscht nie)' },
    s: { 0: 'vor dem Nachschauen', 1: 'nach dem Nachschauen', 2: 'am Ende, nach dem Löschen' },
    s2Test: 'am Ende, nach der Simulation',
    sm: { 0: 'keine ShadowMount-Spiele', 1: 'ShadowMount-Spiele vorhanden', 2: 'vor dem Löschen angehalten', 3: 'Zustand unklar' },
    bt: { a: 'App mit eigener Kachel', e: 'ELF-Oberfläche (Rettungsanker)', w: 'nur Browser' },
    dd: (x, m) => kopplungText(x, m, 0),
    bau: (x) => `${x.slice(4, 6)}.${x.slice(2, 4)}.${x.slice(0, 2)} ${x.slice(6, 8)}:${x.slice(8, 10)}`,
    jbLeer: 'keine angegeben',
    ok: { 1: 'alles geklappt', 0: 'nicht alles geklappt' },
    okSim: { 1: 'Simulation ohne Fehler (nichts gelöscht)', 0: 'Simulation mit Fehlern (nichts gelöscht)' }, // NEU 1.2 (Christian 18.11.2026): Test-Fassung löscht nie
    keinCode: 'ohne Code',
    keineFehler: 'keine Fehlerdetails im Link',
    sekunden: (x) => `${x} s`,
    hinweis:
      'Gesendet wird nur, was hier steht, plus dein 👍/👎 und dein Text – und, wenn unten angehakt, das bereinigte Protokoll. Kein Konto, keine IP-Adresse, keine Dateien. Wie bei jedem Webseitenaufruf sieht der Server kurz die Internet-Adresse deines Geräts – wir speichern sie nicht.',
    protTitel: 'Erweiterte Fehlerdiagnose (freiwillig)',
    protText: (n) => `Mit diesem Haken geht zusätzlich das Protokoll dieser Sitzung mit (${n} Zeilen): Arbeitsschritte, Fehlermeldungen und Sony-Codes, Namen und Kennungen von Spielen und Apps, betroffene Ordnerpfade und die Übersicht von Sonys Titel-Liste. Vorher entfernt: IP-Adressen, E-Mail-Adressen, MAC-Adressen und Benutzer-Nummern. Nie dabei: Datenbank-Dateien, Zugangsdaten, vollständige Dateilisten. Du siehst unten genau, was mitgeht.`,
    protHaken: 'Ja, die erweiterte Fehlerdiagnose mitschicken',
    protZeigen: 'Ansehen, was mitgeht',
    protKaputt: 'Das Protokoll im Link ließ sich nicht lesen – die Rückmeldung geht ohne Protokoll.',
    hinweisKlein: 'Außerdem gespeichert: die Uhrzeit des Absendens und eine zufällige Formular-Nummer, die doppeltes Absenden verhindert.',
    frage: 'Wie lief es?',
    gut: '👍 Hat geklappt',
    problem: '👎 Problem',
    textLabel: 'Was ist passiert? (freiwillig, höchstens 500 Zeichen)',
    textHinweis: 'Bitte schreib keine persönlichen Daten in das Textfeld.',
    textPlatzhalter: 'z. B. was nicht geklappt hat',
    grundFrage: 'Bei 👎: Was hat nicht geklappt? (freiwillig, ein Tipp)',
    senden: 'Senden',
    wirdGesendet: 'Wird gesendet …',
    schonGesendet: 'Schon gesendet. Für eine weitere Rückmeldung bitte die Seite neu laden.',
    nichtsGespeichert: 'Erst wenn du auf „Senden“ tippst, wird etwas gespeichert.',
    datenschutz: 'Datenschutz',
    andereSprache: 'English',
    keinJs: 'Für den Spamschutz braucht diese Seite JavaScript. Bitte JavaScript einschalten.',
    jsFehltWertung: 'Bitte zuerst 👍 oder 👎 antippen.',
    jsFehltToken: 'Der Spamschutz prüft noch – bitte einen Moment warten und nochmal tippen.',
    tsFehler: 'Der Spamschutz konnte nicht geladen werden. Bitte die Seite neu laden.',
    nichtEingerichtet: 'Rückmeldungen sind gerade nicht möglich, weil die Seite noch nicht fertig eingerichtet ist.',
    formularAlt: 'Das Formular war unvollständig oder veraltet. Bitte nochmal auf „Senden“ tippen.',
    fehltWertung: 'Bitte wähle 👍 oder 👎 aus.',
    zuLang: 'Der Text ist zu lang. Bitte höchstens 500 Zeichen.',
    fehltSpamschutz: 'Die Spamschutz-Prüfung fehlt. Bitte warte kurz, bis sie fertig ist, und tippe dann nochmal auf „Senden“.',
    spamschutzFalsch: 'Die Spamschutz-Prüfung hat nicht geklappt. Bitte nochmal versuchen.',
    spamschutzAbgelaufen: 'Die Spamschutz-Prüfung ist abgelaufen oder wurde schon benutzt. Bitte nochmal auf „Senden“ tippen.',
    spamschutzWeg: 'Der Spamschutz ist gerade nicht erreichbar. Bitte in ein paar Minuten nochmal versuchen.',
    ungueltigTitel: 'Ungültige Anfrage',
    ungueltigText: 'Diese Anfrage konnte nicht verarbeitet werden.',
    zuGross: 'Die Anfrage ist zu groß.',
    nichtGefunden: 'Diese Seite gibt es nicht.',
    dankeTitel: 'Danke! Deine Rückmeldung ist angekommen.',
    dankeNummer: (id) => `Deine Meldungs-Nummer: ${id}`,
    dankeLoeschen: 'Falls du deine Meldung später löschen lassen willst, nenne diese Nummer in einem GitHub-Issue.',
    dankeSchliessen: 'Du kannst diese Seite jetzt schließen.',
    neuTitel: (x) => `Es gibt eine neuere Version: ${x}`,
    neuText: (x) => `Du nutzt ${x}. Deine Rückmeldung kannst du trotzdem schicken.`,
    neuLink: 'Zur neuen Version (GitHub)',
  },
  en: {
    lang: 'en',
    titel: 'PS5 Cleanup – Feedback',
    imLink: 'This is the information in the link:',
    ohneDaten: 'This feedback is sent without device data – the link contains no information.',
    unbekannt: 'unknown',
    ja: 'yes',
    nein: 'no',
    gruppe: { programm: 'Program', konsole: 'Console', umgebung: 'Environment', ergebnis: 'Result', fehler: 'Errors', unlesbar: 'Folders not checked (area · reason)',
      programme: 'Errors belong to', hintergrund: 'Running in the background (program names)', erfolge: 'Worked', erfolgeSim: 'Would have been deleted (simulation – nothing deleted)', datenbank: 'Sony’s title list (read only)' },
    feld: {
      v: 'Version',
      b: 'Build',
      bd: 'Built',
      s: 'Point in time',
      l: 'Page language',
      m: 'Model',
      fw: 'Firmware',
      dd: 'Drive pairing',
      jb: 'Jailbreak entry points',
      sp: 'Storage',
      sm: 'ShadowMount',
      bt: 'Used via',
      sl: 'PS5 language',
      gl: 'Your device language',
      a: 'Entries per area',
      n: 'Entries found',
      g: 'Selected for deletion',
      f: 'Errors',
      p: 'Only partly removed',
      ps: 'Held back by PS4 protection',
      u: 'Folders not checked',
      sb: 'Memory brake',
      mb: 'Highest memory use',
      t: 'Scan duration',
      ab: 'Cancelled',
      ok: 'Result according to app',
    },
    b: { r: 'normal build (deletes)', t: 'test build (never deletes)' },
    s: { 0: 'before scanning', 1: 'after scanning', 2: 'at the end, after deleting' },
    s2Test: 'at the end, after the simulation',
    sm: { 0: 'no ShadowMount games', 1: 'ShadowMount games present', 2: 'paused before deleting', 3: 'state unclear' },
    bt: { a: 'app with its own tile', e: 'ELF interface (fallback)', w: 'browser only' },
    dd: (x, m) => kopplungText(x, m, 1),
    bau: (x) => `20${x.slice(0, 2)}-${x.slice(2, 4)}-${x.slice(4, 6)} ${x.slice(6, 8)}:${x.slice(8, 10)}`,
    jbLeer: 'none given',
    ok: { 1: 'everything worked', 0: 'not everything worked' },
    okSim: { 1: 'simulation without errors (nothing deleted)', 0: 'simulation with errors (nothing deleted)' },
    keinCode: 'no code',
    keineFehler: 'no error details in the link',
    sekunden: (x) => `${x} s`,
    hinweis:
      'Only what is shown here is sent, plus your 👍/👎 and your text – and, if ticked below, the cleaned log. No account, no IP address, no files. As with any website visit, the server briefly sees your device’s internet address – we do not store it.',
    protTitel: 'Extended error diagnosis (optional)',
    protText: (n) => `With this box ticked, the log of this session is sent too (${n} lines): steps, error messages and Sony codes, names and IDs of games and apps, affected folder paths and the overview of Sony’s title list. Removed beforehand: IP addresses, e-mail addresses, MAC addresses and user numbers. Never included: database files, credentials, complete file lists. Below you can see exactly what is sent.`,
    protHaken: 'Yes, send the extended error diagnosis',
    protZeigen: 'View what is sent',
    protKaputt: 'The log in the link could not be read – the feedback is sent without the log.',
    hinweisKlein: 'Also stored: the time of sending and a random form number that prevents sending twice.',
    frage: 'How did it go?',
    gut: '👍 It worked',
    problem: '👎 Problem',
    textLabel: 'What happened? (optional, at most 500 characters)',
    textHinweis: 'Please do not write any personal data into the text field.',
    textPlatzhalter: 'e.g. what did not work',
    grundFrage: 'With 👎: what did not work? (optional, one tap)',
    senden: 'Send',
    wirdGesendet: 'Sending …',
    schonGesendet: 'Already sent. To send another report, please reload the page.',
    nichtsGespeichert: 'Nothing is stored until you tap “Send”.',
    datenschutz: 'Privacy',
    andereSprache: 'Deutsch',
    keinJs: 'This page needs JavaScript for its spam protection. Please enable JavaScript.',
    jsFehltWertung: 'Please tap 👍 or 👎 first.',
    jsFehltToken: 'The spam check is still running – please wait a moment and tap again.',
    tsFehler: 'The spam protection could not be loaded. Please reload the page.',
    nichtEingerichtet: 'Feedback is not possible right now because this page has not been fully set up yet.',
    formularAlt: 'The form was incomplete or outdated. Please tap “Send” again.',
    fehltWertung: 'Please choose 👍 or 👎.',
    zuLang: 'The text is too long. Please use at most 500 characters.',
    fehltSpamschutz: 'The spam check is missing. Please wait until it has finished and tap “Send” again.',
    spamschutzFalsch: 'The spam check failed. Please try again.',
    spamschutzAbgelaufen: 'The spam check expired or was already used. Please tap “Send” again.',
    spamschutzWeg: 'The spam protection is not reachable right now. Please try again in a few minutes.',
    ungueltigTitel: 'Invalid request',
    ungueltigText: 'This request could not be processed.',
    zuGross: 'The request is too large.',
    nichtGefunden: 'This page does not exist.',
    dankeTitel: 'Thank you! Your feedback has arrived.',
    dankeNummer: (id) => `Your report number: ${id}`,
    dankeLoeschen: 'If you want your report deleted later, mention this number in a GitHub issue.',
    dankeSchliessen: 'You can close this page now.',
    neuTitel: (x) => `A newer version is available: ${x}`,
    neuText: (x) => `You are using ${x}. You can still send your feedback.`,
    neuLink: 'Get the new version (GitHub)',
  },
};

// ---------------------------------------------------------------------------
// Klartext (gemeinsam für /r, /uebersicht und Benachrichtigung)
// ---------------------------------------------------------------------------

function codeKlartext(code, l) {
  if (code === '-') return T[l].keinCode;
  if (hat(GRUND, code)) return GRUND[code][idx(l)]; // NEU 1.0.10
  return code;
}
function fehlerKlartext(f, l, trenner = ' · ') {
  const i = idx(l);
  const teile = [SCHRITT[f.schritt][i], ART[f.art][i], ORT[f.ort][i], codeKlartext(f.code, l)];
  return teile.join(trenner) + (f.anz > 1 ? ` · ${f.anz}×` : ''); // NEU 1.0.10: wie oft
}
function unlesbarKlartext(u, l) {
  const i = idx(l);
  const g = hat(UZ_GRUND, u.grund) ? UZ_GRUND[u.grund][i] : u.grund;
  return `${UZ_BEREICH[u.bereich][i]} · ${g} · ${u.anz}×`;
}

function zeitpunktText(d, t) {
  if (d.s === null) return t.unbekannt;
  if (d.s === 2 && d.b === 't') return t.s2Test;
  return t.s[d.s];
}

// Liefert die Gruppen Programm · Konsole · Umgebung · Ergebnis · Fehler mit [Bezeichnung, Wert]-Zeilen.
// Kernangaben (Version, Fassung, Zeitpunkt, Modell, Firmware) erscheinen immer (ggf. „unbekannt“),
// alle anderen nur, wenn sie im Link gültig vorhanden sind.
function gruppen(d, l) {
  const t = T[l];
  const i = idx(l);
  const F = t.feld;
  const janein = (x) => (x === 1 ? t.ja : t.nein);
  const wennDa = (zeilen, name, text) => {
    if (d[name] !== null) zeilen.push([F[name], text(d[name])]);
  };

  const programm = [
    [F.v, d.v !== null ? d.v : t.unbekannt],
    [F.b, d.b !== null ? t.b[d.b] : t.unbekannt],
  ];
  wennDa(programm, 'bd', t.bau);
  programm.push([F.s, zeitpunktText(d, t)]);
  programm.push([F.l, d.l === 'en' ? 'English' : 'Deutsch']);
  wennDa(programm, 'sl', (x) => sprachName(x, l)); // NEU 1.4
  wennDa(programm, 'gl', (x) => sprachName(x, l)); // NEU 1.4

  const konsole = [
    [F.m, d.m !== null ? d.m : t.unbekannt],
    [F.fw, d.fw !== null ? d.fw : t.unbekannt],
  ];
  wennDa(konsole, 'dd', (x) => t.dd(x, d.m));

  const umgebung = [];
  wennDa(umgebung, 'jb', (x) => (x.length ? x.map((k) => JB[k][i]).join(', ') : t.jbLeer));
  wennDa(umgebung, 'sp', (x) => SPEICHER.map(([, de, en], k) => `${l === 'en' ? en : de} ${x[k] === '1' ? t.ja : t.nein}`).join(', '));
  wennDa(umgebung, 'sm', (x) => t.sm[x]);
  wennDa(umgebung, 'bt', (x) => t.bt[x]);

  const ergebnis = [];
  wennDa(ergebnis, 'a', (x) => BEREICHE.map(([, de, en], k) => `${l === 'en' ? en : de} ${x[k]}`).join(' · '));
  for (const name of ['n', 'g', 'f', 'p', 'ps', 'u']) wennDa(ergebnis, name, String);
  wennDa(ergebnis, 'sb', janein);
  wennDa(ergebnis, 'mb', (x) => `${x} MB`);
  wennDa(ergebnis, 't', t.sekunden);
  wennDa(ergebnis, 'ab', janein);
  wennDa(ergebnis, 'ok', (x) => (d.b === 't' ? t.okSim : t.ok)[x]); // NEU 1.2: b=t ist die Test-Fassung, die nie löscht

  const fehler = d.e.length ? d.e.map((f, k) => [`${k + 1}.`, fehlerKlartext(f, l)]) : [['', t.keineFehler]];
  const unlesbar = d.uz.map((u, k) => [`${k + 1}.`, unlesbarKlartext(u, l)]); // NEU 1.0.10
  // NEU 1.0.10 (Christian 10.11.2026 18:15): Sonys Titel-Liste, Programme der Fehler, was geklappt hat
  const datenbank = d.db === null ? [] : Object.keys(DB_KZ).filter((k) => hat(d.db, k)).map((k) => [DB_KZ[k][i], String(d.db[k])]);
  const programme = d.hb.map((z, k) => [`${k + 1}.`, `${PROG[z.k][i]} · ${z.anz}×`]);
  const erfolge = d.ek.map((z, k) => { const [w, a] = z.k.split('.'); return [`${k + 1}.`, `${WEG[w][i]} · ${ART[a][i]} · ${z.anz}×`]; });

  return [
    ['programm', programm],
    ['konsole', konsole],
    ['umgebung', umgebung],
    ['ergebnis', ergebnis],
    ['fehler', fehler],
    ['unlesbar', unlesbar],
    ['programme', programme],
    ['erfolge', erfolge],
    ['hintergrund', d.hg === null ? [] : d.hg.split(',').map((n, k) => [`${k + 1}.`, n])],
    ['datenbank', datenbank],
  ]
    .filter(([, zeilen]) => zeilen.length > 0)
    .map(([schluessel, zeilen]) => ({ schluessel, titel: schluessel === 'erfolge' && d.b === 't' ? t.gruppe.erfolgeSim : t.gruppe[schluessel], zeilen }));
}

// ---------------------------------------------------------------------------
// HTML
// ---------------------------------------------------------------------------

const STIL = `
:root{color-scheme:dark;--bg:#0f1216;--karte:#181d24;--rand:#2a313b;--text:#e9edf2;--leise:#a3adba;
--gut:#1f7a3a;--gut-hell:#2fa356;--problem:#9b2c2c;--problem-hell:#d24545;--blau:#2f6fdf;--warn:#5a4310;--warn-text:#ffe2a3}
*{box-sizing:border-box}
html{-webkit-text-size-adjust:100%}
body{margin:0;background:var(--bg);color:var(--text);font:17px/1.5 system-ui,-apple-system,"Segoe UI",Roboto,"Helvetica Neue",Arial,sans-serif}
main{max-width:560px;margin:0 auto;padding:20px 16px 40px}
h1{font-size:1.45rem;line-height:1.25;margin:4px 0 16px}
h2{font-size:1.05rem;margin:0 0 6px}
p{margin:0 0 12px}
a{color:#8fb6ff}
.karte{background:var(--karte);border:1px solid var(--rand);border-radius:14px;padding:12px 16px;margin:0 0 12px}
.klein{font-size:.92rem;color:var(--leise)}
.hinweis{background:#13243f;border:1px solid #2c4a7a;border-radius:14px;padding:14px 16px;margin:16px 0 18px}
.hinweis p:last-child{margin:0}
.meldung{background:var(--warn);color:var(--warn-text);border-radius:14px;padding:14px 16px;margin:0 0 14px;font-weight:600}
.neu{background:#12301d;border:1px solid var(--gut-hell);border-radius:14px;padding:14px 16px;margin:0 0 14px}
.neu p{margin:0 0 4px}
.neu strong{font-size:1.08rem}
.knopf.zweit{background:transparent;border:2px solid var(--gut-hell);color:var(--text);min-height:52px;margin-top:12px;font-size:1.05rem}
table.werte{border-collapse:collapse;width:100%;font-size:.95rem}
table.werte th,table.werte td{text-align:left;padding:5px 4px;border-top:1px solid var(--rand);vertical-align:top;overflow-wrap:anywhere}
table.werte tr:first-child th,table.werte tr:first-child td{border-top:0}
table.werte th{font-weight:400;color:var(--leise);width:45%}
table.liste-fehler th{width:2.2em}
table.werte td{font-weight:600}
fieldset{border:0;padding:0;margin:0 0 14px}
legend{font-size:1.1rem;font-weight:700;padding:0;margin:0 0 10px}
.wahl{display:flex;gap:12px}
.wahl label{flex:1;position:relative}
.wahl input{position:absolute;opacity:0;width:1px;height:1px}
.wahl span{display:flex;align-items:center;justify-content:center;min-height:64px;padding:10px;border-radius:14px;
border:2px solid var(--rand);background:var(--karte);font-size:1.1rem;font-weight:700;text-align:center;cursor:pointer;user-select:none}
.wahl .gut input:checked+span{background:var(--gut);border-color:var(--gut-hell)}
.wahl .problem input:checked+span{background:var(--problem);border-color:var(--problem-hell)}
.wahl input:focus-visible+span{outline:3px solid #8fb6ff;outline-offset:2px}
.gruende{display:flex;flex-wrap:wrap;gap:8px}
.gruende label{position:relative}
.gruende input{position:absolute;opacity:0;width:1px;height:1px}
.gruende span{display:inline-block;padding:8px 14px;border-radius:999px;border:1px solid var(--rand);background:var(--karte);cursor:pointer;user-select:none}
.gruende input:checked+span{background:var(--problem);border-color:var(--problem-hell)}
.gruende input:focus-visible+span{outline:3px solid #8fb6ff;outline-offset:2px}
label.text{display:block;font-weight:600;margin:0 0 4px}
section.prot{border:1px solid var(--rand);border-radius:12px;padding:10px 12px;margin:12px 0}
section.prot h3{font-size:1rem;margin:0 0 4px}
label.haken{display:flex;gap:8px;align-items:center;margin:6px 0}
section.prot pre{max-height:320px;overflow:auto;white-space:pre-wrap;overflow-wrap:anywhere;font-size:.8rem;background:#0b0e12;border-radius:8px;padding:8px}
textarea{width:100%;min-height:120px;padding:12px;border-radius:12px;border:1px solid var(--rand);background:#0b0e12;color:var(--text);font:inherit;resize:vertical}
.zaehler{text-align:right;font-size:.9rem;color:var(--leise);margin-top:4px}
.ts{margin:16px 0;min-height:65px}
button,.knopf{display:flex;align-items:center;justify-content:center;width:100%;min-height:60px;padding:10px 16px;border:0;border-radius:14px;background:var(--blau);color:#fff;font:inherit;font-size:1.2rem;font-weight:700;line-height:1.25;cursor:pointer;text-align:center;text-decoration:none}
button:disabled{opacity:.6;cursor:default}
#jsHinweis{color:var(--warn-text);font-weight:600;min-height:1.5em;margin:10px 0 0}
footer{margin-top:26px;font-size:.92rem;color:var(--leise);display:flex;gap:18px;flex-wrap:wrap}
`;

function grundgeruest(l, titel, inhalt, extraKopf = '') {
  return `<!doctype html>
<html lang="${esc(l)}">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="color-scheme" content="dark">
<meta name="robots" content="noindex, nofollow">
<title>${esc(titel)}</title>
<style>${STIL}</style>
${extraKopf}
</head>
<body>
<main>
${inhalt}
</main>
</body>
</html>`;
}

function gruppenHtml(d, l) {
  return gruppen(d, l)
    .map(
      (g) => `<section class="karte">
<h2>${esc(g.titel)}</h2>
<table class="werte${['fehler', 'unlesbar', 'programme', 'erfolge', 'hintergrund'].includes(g.schluessel) ? ' liste-fehler' : ''}">${g.zeilen.map(([name, wert]) => `<tr><th scope="row">${esc(name)}</th><td>${esc(wert)}</td></tr>`).join('')}</table>
</section>`
    )
    .join('\n');
}

function formularSeite(daten, opt) {
  const t = T[daten.l];
  const andere = daten.l === 'de' ? 'en' : 'de';
  const linkWerte = alsLinkWerte(daten);
  const versteckt = Object.entries(linkWerte)
    .map(([name, wert]) => `<input type="hidden" name="${esc(name)}" value="${esc(wert)}">`)
    .join('\n');
  const sprachLink = new URLSearchParams({ ...linkWerte, l: andere }).toString();

  const formular = opt.bereit
    ? `<form id="formular" method="post" action="/senden" accept-charset="utf-8" novalidate>
${versteckt}
<input type="hidden" name="fid" value="${esc(opt.fid)}">
<fieldset>
<legend>${esc(t.frage)}</legend>
<div class="wahl">
<label class="gut"><input type="radio" name="wertung" value="gut"${opt.wertung === 'gut' ? ' checked' : ''}><span>${esc(t.gut)}</span></label>
<label class="problem"><input type="radio" name="wertung" value="problem"${opt.wertung === 'problem' ? ' checked' : ''}><span>${esc(t.problem)}</span></label>
</div>
</fieldset>
<fieldset class="grund">
<legend>${esc(t.grundFrage)}</legend>
<div class="gruende">
${Object.entries(GRUENDE).map(([k, n]) => `<label><input type="radio" name="gr" value="${esc(k)}"${opt.grund === k ? ' checked' : ''}><span>${esc(n[idx(daten.l)])}</span></label>`).join('\n')}
</div>
</fieldset>
<label class="text" for="text">${esc(t.textLabel)}</label>
<p class="klein">${esc(t.textHinweis)}</p>
<textarea id="text" name="text" maxlength="${MAX_TEXT}" placeholder="${esc(t.textPlatzhalter)}">${esc(opt.text)}</textarea>
<div class="zaehler" id="zaehler" aria-live="polite">${opt.text.length} / ${MAX_TEXT}</div>
<section class="prot" id="protBox"${opt.protokoll ? '' : ' hidden'}>
<h3>${esc(t.protTitel)}</h3>
<p class="klein" id="protText">${esc(t.protText(opt.protokoll ? opt.protokoll.split('\n').length : 0))}</p>
<label class="haken"><input type="checkbox" id="mitProt" name="mit_protokoll" value="1"${opt.mitProtokoll ? ' checked' : ''}> ${esc(t.protHaken)}</label>
<details><summary>${esc(t.protZeigen)}</summary><pre id="protVorschau">${esc(opt.protokoll || '')}</pre></details>
<textarea id="protokoll" name="protokoll" hidden>${esc(opt.protokoll || '')}</textarea>
</section>
<p class="klein" id="protKaputt" hidden>${esc(t.protKaputt)}</p>
<div class="ts"><div class="cf-turnstile" data-sitekey="${esc(opt.sitekey)}" data-theme="dark" data-size="flexible" data-language="${esc(daten.l)}" data-action="rueckmeldung" data-callback="tsFertig" data-expired-callback="tsWeg" data-timeout-callback="tsWeg" data-error-callback="tsFehler"></div></div>
<noscript><p class="meldung">${esc(t.keinJs)}</p></noscript>
<button type="submit" id="senden">${esc(t.senden)}</button>
<p id="jsHinweis" role="status"></p>
<p class="klein">${esc(t.nichtsGespeichert)}</p>
</form>`
    : '';

  const texte = { wird: t.wirdGesendet, schon: t.schonGesendet, wertung: t.jsFehltWertung, token: t.jsFehltToken, tsFehler: t.tsFehler,
    protText: t.protText('{n}') };
  const skript = opt.bereit
    ? `<script nonce="${esc(opt.nonce)}">
(function () {
  var TEXTE = ${JSON.stringify(texte).replace(/</g, '\\u003c')};
  var token = '';
  var gesendet = false;
  window.tsFertig = function (wert) { token = wert || ''; if (!gesendet) hinweis(''); };
  window.tsWeg = function () { token = ''; };
  window.tsFehler = function () { token = ''; hinweis(TEXTE.tsFehler); };
  function hinweis(x) { var el = document.getElementById('jsHinweis'); if (el) el.textContent = x; }
  // NEU 1.0.10: das (schon in der Browser-Bedienung bereinigte) Protokoll steht hinter dem # im Link – der Teil hinter # geht beim
  // Öffnen der Seite NICHT an den Server, erst beim Senden (und nur mit Haken).
  function protokollAusLink() {
    var h = location.hash || '';
    var m = /^#(pz|p)=([A-Za-z0-9_-]+)$/.exec(h);
    if (!m) return;
    var box = document.getElementById('protBox'), feld = document.getElementById('protokoll'), vor = document.getElementById('protVorschau');
    function kaputt() { var k = document.getElementById('protKaputt'); if (k) k.hidden = false; }
    var b64 = m[2].replace(/-/g, '+').replace(/_/g, '/');
    while (b64.length % 4) b64 += '=';
    var bin;
    try { bin = atob(b64); } catch (e) { kaputt(); return; }
    var bytes = new Uint8Array(bin.length);
    for (var i = 0; i < bin.length; i++) bytes[i] = bin.charCodeAt(i);
    function fertig(text) {
      if (!text) { kaputt(); return; }
      feld.value = text; vor.textContent = text;
      document.getElementById('protText').textContent = TEXTE.protText.replace('{n}', String(text.split('\\n').length));
      box.hidden = false;
    }
    if (m[1] === 'p') { try { fertig(new TextDecoder().decode(bytes)); } catch (e) { kaputt(); } return; }
    if (typeof DecompressionStream === 'undefined') { kaputt(); return; }
    try {
      var s = new Blob([bytes]).stream().pipeThrough(new DecompressionStream('deflate-raw'));
      new Response(s).text().then(fertig, kaputt);
    } catch (e) { kaputt(); }
  }
  document.addEventListener('DOMContentLoaded', function () {
    var form = document.getElementById('formular');
    var feld = document.getElementById('text');
    var zaehler = document.getElementById('zaehler');
    var knopf = document.getElementById('senden');
    if (feld && zaehler) {
      feld.addEventListener('input', function () { zaehler.textContent = feld.value.length + ' / ${MAX_TEXT}'; });
    }
    if (!form) return;
    protokollAusLink();
    form.addEventListener('change', function (e) {
      if (e.target && e.target.name === 'wertung' && document.getElementById('jsHinweis').textContent === TEXTE.wertung) hinweis('');
    });
    form.addEventListener('submit', function (e) {
      if (gesendet) { e.preventDefault(); return; }
      if (!form.querySelector('input[name="wertung"]:checked')) { e.preventDefault(); hinweis(TEXTE.wertung); return; }
      var feldToken = form.querySelector('input[name="cf-turnstile-response"]');
      if (!token && !(feldToken && feldToken.value)) { e.preventDefault(); hinweis(TEXTE.token); return; }
      gesendet = true;
      // Codex-Prüfung 205 (1): ohne Haken geht das Protokoll gar nicht erst mit (ein abgeschaltetes Feld wird nicht gesendet)
      var mp = document.getElementById('mitProt'), pf = document.getElementById('protokoll');
      if (pf && !(mp && mp.checked)) pf.disabled = true;
      knopf.disabled = true;
      knopf.textContent = TEXTE.wird;
      hinweis('');
    });
    // Zurück-Taste nach dem Senden: Seite kommt aus dem Zwischenspeicher – nicht nochmal senden lassen.
    window.addEventListener('pageshow', function (e) {
      if (e.persisted && gesendet) { knopf.disabled = true; hinweis(TEXTE.schon); }
    });
    // Spamschutz-Skript gar nicht geladen (z. B. blockiert)? Dann nach einer Weile Bescheid sagen.
    setTimeout(function () { if (!window.turnstile && !token && !gesendet) hinweis(TEXTE.tsFehler); }, 12000);
  });
})();
</script>
<script nonce="${esc(opt.nonce)}" src="${TURNSTILE_JS}" async defer></script>`
    : '';

  const daten_ = opt.mitLink
    ? `<p class="klein">${esc(t.imLink)}</p>\n${gruppenHtml(daten, daten.l)}`
    : `<section class="karte"><p style="margin:0">${esc(t.ohneDaten)}</p></section>`;

  // Hinweis „Es gibt eine neuere Version“, wenn die Version im Link älter ist als NEUESTE_VERSION.
  const neu = istAelter(daten.v, opt.neueste)
    ? `<section class="neu">
<p><strong>${esc(t.neuTitel(opt.neueste))}</strong></p>
<p class="klein">${esc(t.neuText(daten.v))}</p>
<a class="knopf zweit" href="${esc(RELEASES_SEITE)}" target="_blank" rel="noopener noreferrer">${esc(t.neuLink)}</a>
</section>`
    : '';

  const inhalt = `
<h1>${esc(t.titel)}</h1>
${opt.meldung ? `<p class="meldung" role="alert">${esc(opt.meldung)}</p>` : ''}
${neu}
${daten_}
<section class="hinweis">
<p>${esc(t.hinweis)}</p>
<p class="klein">${esc(t.hinweisKlein)} <a href="/datenschutz?l=${esc(daten.l)}">${esc(t.datenschutz)}</a></p>
</section>
${formular}
<footer>
<a href="/datenschutz?l=${esc(daten.l)}">${esc(t.datenschutz)}</a>
<a href="/r?${esc(sprachLink)}" lang="${andere}">${esc(t.andereSprache)}</a>
</footer>
${skript}`;
  return grundgeruest(daten.l, t.titel, inhalt);
}

function dankeSeite(l, id) {
  const t = T[l];
  const inhalt = `
<h1>${esc(t.titel)}</h1>
<section class="karte">
<p style="font-size:1.25rem;font-weight:700">${esc(t.dankeTitel)}</p>
${id !== null && id !== undefined ? `<p>${esc(t.dankeNummer(id))}</p><p class="klein">${esc(t.dankeLoeschen)}</p>` : ''}
<p class="klein" style="margin:0">${esc(t.dankeSchliessen)}</p>
</section>
<footer><a href="/datenschutz?l=${esc(l)}">${esc(t.datenschutz)}</a></footer>`;
  return grundgeruest(l, t.titel, inhalt);
}

function fehlerSeite(l, titel, text) {
  const inhalt = `
<h1>${esc(titel)}</h1>
<section class="karte"><p style="margin:0">${esc(text)}</p></section>`;
  return grundgeruest(l, titel, inhalt);
}

function datenschutzSeite(l) {
  const andere = l === 'de' ? 'en' : 'de';
  const link = (href, text) => `<a href="${esc(href)}" rel="noreferrer noopener">${esc(text)}</a>`;
  const inhalt =
    l === 'de'
      ? `
<h1>Datenschutz – PS5 Cleanup Rückmeldung</h1>
<section class="karte">
<p>Diese Seite sammelt Rückmeldungen zum Programm PS5 Cleanup. Die PS5 selbst sendet nichts: Sie zeigt nur einen QR-Code mit einem Link. Erst wenn du auf deinem Handy auf „Senden“ tippst, wird etwas gespeichert.</p>
<h2>Was gespeichert wird</h2>
<ul>
<li>die Angaben aus dem Link, so wie sie auf der Seite angezeigt werden: Programmversion, Fassung, Bau-Stempel, Zeitpunkt in der App, Modellnummer und Firmware der PS5, Laufwerks-Kopplung, eingerichtete Jailbreak-Einstiege, vorhandene Speicherorte, ShadowMount-Zustand, Anzahl der Einträge je Bereich, die Zahlen aus dem Ergebnis (gefunden, ausgewählt, Fehler usw.), die Fehler als Kürzel mit Fehlercode bzw. Grund und Anzahl (bis zu 16 verschiedene) und die nicht geprüften Ordner als Bereich, Grund und Anzahl (ohne Pfade), dazu die Namen der nachgeladenen Programme, die gerade liefen (zum Beispiel nanodns oder pldmgr – nur Programmnamen, keine Pfade)</li>
<li>bei 👎 auf Wunsch ein Tipp, was nicht geklappt hat (feste Auswahl)</li>
<li>nur wenn du den Haken „Erweiterte Fehlerdiagnose“ setzt (freiwillig, zuerst aus): das Protokoll von PS5 Cleanup. Es wird vorher bereinigt – IP-Adressen, E-Mail-Adressen, MAC-Adressen und Benutzer-Nummern werden entfernt. Darin stehen aber Namen von Spielen und Apps und Ordnerpfade deiner Konsole. Du siehst es vor dem Senden vollständig.</li>
<li>deine Wertung 👍 oder 👎 und dein Text, falls du einen schreibst. Im Text werden IP-Adressen, E-Mail-Adressen, MAC-Adressen, Telefonnummern und lange Ziffernfolgen vor dem Speichern automatisch durch „[entfernt]“ ersetzt.</li>
<li>die Uhrzeit des Absendens (UTC), eine laufende Meldungs-Nummer und eine zufällige Formular-Nummer, die doppeltes Absenden verhindert</li>
<li>die Sprache der Seite, die eingestellte Sprache deines Geräts (nur das Sprachkürzel wie „fr“, ohne Land) und ab PS5 Cleanup 1.4 die Systemsprache der PS5 – damit wir sehen, in welche Sprachen PS5 Cleanup übersetzt werden sollte</li>
</ul>
<h2>Was nicht gespeichert wird</h2>
<p>Keine IP-Adresse, kein Browser- oder Handy-Typ, kein Land, keine Cookies, keine Dateien, kein Konto. Namen von Spielen und Apps nur, wenn du das Protokoll mitschickst.</p>
<h2>Wofür</h2>
<p>Nur um die Kompatibilität von PS5 Cleanup zu verbessern und Fehler zu finden. Keine Werbung, keine Weitergabe, kein Verkauf. Die Meldungen sieht nur der Entwickler von PS5 Cleanup über eine passwortgeschützte Übersicht. Bei einer neuen Meldung bekommt er eine kurze Benachrichtigung auf sein eigenes System (Modell, Firmware, Version, erster Fehler und der Anfang deines Textes).</p>
<h2>Wer die Seite technisch betreibt</h2>
<p>Die Seite und die Datenbank laufen bei Cloudflare (Cloudflare Workers und D1). Wie bei jedem Webseitenaufruf verarbeitet Cloudflare dabei technisch nötige Daten wie die IP-Adresse deines Handys. Diese Seite speichert die IP-Adresse nicht. Details: ${link(CF_DATENSCHUTZ.de, 'Datenschutzerklärung von Cloudflare')}.</p>
<p>Gegen Spam wird Cloudflare Turnstile verwendet. Turnstile prüft beim Laden der Seite, ob ein Mensch sie benutzt, und wertet dafür technische Merkmale aus (zum Beispiel IP-Adresse und Browser-Angaben). Diese Seite bekommt davon nur das Ergebnis „geprüft“ oder „nicht geprüft“. Details: ${link(CF_TURNSTILE_DATENSCHUTZ, 'Turnstile-Datenschutzhinweis von Cloudflare (englisch)')}.</p>
<h2>Löschen</h2>
<p>Die Meldungen werden aufbewahrt, solange sie für die Weiterentwicklung von PS5 Cleanup nützlich sind. Auf Wunsch wird deine Meldung gelöscht: Schreib dazu ein Issue auf ${link(GITHUB_ISSUES, 'GitHub')} und nenne die Meldungs-Nummer, die nach dem Senden angezeigt wurde (oder ungefähr Uhrzeit und Modell). Schreib dort bitte keine persönlichen Daten.</p>
</section>
<footer><a href="/datenschutz?l=${andere}" lang="${andere}">English</a></footer>`
      : `
<h1>Privacy – PS5 Cleanup feedback</h1>
<section class="karte">
<p>This page collects feedback about the program PS5 Cleanup. The PS5 itself sends nothing: it only shows a QR code with a link. Nothing is stored until you tap “Send” on your phone.</p>
<h2>What is stored</h2>
<ul>
<li>the information from the link, exactly as shown on the page: program version, build, build stamp, point in time in the app, model number and firmware of the PS5, drive pairing, jailbreak entry points set up, storage locations present, ShadowMount state, number of entries per area, the result numbers (found, selected, errors etc.), the errors as short codes with error code or reason and count (up to 16 different ones) and the folders not checked as area, reason and count (no paths), plus the names of the loaded programs that were running (for example nanodns or pldmgr – program names only, no paths)</li>
<li>with 👎, if you like, one tap on what did not work (fixed choice)</li>
<li>only if you tick “Extended error diagnosis” (optional, off at first): the PS5 Cleanup log. It is cleaned first – IP addresses, e-mail addresses, MAC addresses and user numbers are removed. It does contain names of games and apps and folder paths of your console. You see all of it before sending.</li>
<li>your rating 👍 or 👎 and your text, if you write one. IP addresses, e-mail addresses, MAC addresses, phone numbers and long digit sequences in the text are automatically replaced by “[entfernt]” before storing.</li>
<li>the time of sending (UTC), a running report number and a random form number that prevents sending twice</li>
<li>the language of the page, the language set on your device (only the language code such as “fr”, no country) and, from PS5 Cleanup 1.4 on, the system language of the PS5 – so we can see which languages PS5 Cleanup should be translated into</li>
</ul>
<h2>What is not stored</h2>
<p>No IP address, no browser or phone type, no country, no cookies, no files, no account. Names of games and apps only if you send the log.</p>
<h2>What for</h2>
<p>Only to improve the compatibility of PS5 Cleanup and to find bugs. No advertising, no sharing, no selling. Only the developer of PS5 Cleanup sees the reports, through a password-protected overview. For each new report he gets a short notification on his own system (model, firmware, version, first error and the beginning of your text).</p>
<h2>Who runs the page technically</h2>
<p>The page and the database run on Cloudflare (Cloudflare Workers and D1). As with any website visit, Cloudflare processes technically necessary data such as your phone’s IP address. This page does not store the IP address. Details: ${link(CF_DATENSCHUTZ.en, 'Cloudflare privacy policy')}.</p>
<p>Cloudflare Turnstile is used against spam. When the page loads, Turnstile checks whether a human is using it and evaluates technical signals for that (for example IP address and browser details). This page only receives the result “checked” or “not checked”. Details: ${link(CF_TURNSTILE_DATENSCHUTZ, 'Cloudflare Turnstile privacy addendum')}.</p>
<h2>Deletion</h2>
<p>Reports are kept as long as they are useful for developing PS5 Cleanup. On request your report will be deleted: open an issue on ${link(GITHUB_ISSUES, 'GitHub')} and mention the report number shown after sending (or roughly the time and model). Please do not post personal data there.</p>
</section>
<footer><a href="/datenschutz?l=${andere}" lang="${andere}">Deutsch</a></footer>`;
  return grundgeruest(l, l === 'de' ? 'Datenschutz – PS5 Cleanup' : 'Privacy – PS5 Cleanup', inhalt);
}

// ---------------------------------------------------------------------------
// NEU 1.4: Seite der Übersicht (Gerüst; Inhalt baut das Skript im Browser)
// ---------------------------------------------------------------------------

function uebersichtSeite(nonce) {
  // Klartexte wie auf der Rückmelde-Seite, für die Auswertung im Browser
  const karten = JSON.stringify({ SCHRITT, ART, ORT, GRUND, DB_KZ, PROG, WEG, JB, BEREICHE, PROT_STUECK: UEB_PROT_STUECK }).replace(/</g, '\\u003c');
  const reiter = [['liste', 'Rückmeldungen'], ['konsolen', 'Konsolen'], ['fehler', 'Fehler'], ['spiele', 'Spiele'],
    ['programme', 'Programme &amp; Jailbreak'], ['versionen', 'Versionen &amp; Firmware'], ['leistung', 'Leistung']];
  return `<!DOCTYPE html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="robots" content="noindex, nofollow">
<title>PS5 Cleanup – Übersicht der Rückmeldungen</title>
<style>${UEBERSICHT_CSS}</style>
</head>
<body>
<div class="wrap">
<header><div class="logo">🧹</div><div><h1>PS5 Cleanup · Rückmeldungen</h1><div class="sub" id="stand"></div></div><a class="btn rechts" href="/export.json" download>Herunterladen (JSON)</a></header>
<noscript><p class="hint">Diese Übersicht braucht JavaScript.</p></noscript>
<div id="status" class="status"></div>
<div class="kpis" id="kpis"></div>
<nav class="tabs" id="tabs">${reiter.map(([k, n], i) => `<button type="button" data-t="${k}"${i === 0 ? ' class="on"' : ''}>${n}</button>`).join('')}</nav>
<section class="panel on" id="p-liste">
<div class="filters">
<input id="suche" type="search" placeholder="Suchen: Modell, Firmware, Spiel, Programm, Text …" aria-label="Suchen">
<select id="fAns" aria-label="Ansicht" title="Aktuell: die zwei neuesten Versionen und alle offenen 👎 – Archiv: alles"><option value="aktuell">Aktuell</option><option value="">Alle (mit Archiv)</option></select>
<select id="fErg" aria-label="Ergebnis"><option value="">alle Ergebnisse</option><option value="gut">👍 gut</option><option value="problem">👎 Problem</option><option value="abbruch">abgebrochen</option><option value="fehler">mit Fehlern</option><option value="eo_offen">👎 offen / nicht eingeordnet</option><option value="eo_behoben">👎 behoben</option></select>
<select id="fTyp" aria-label="Konsole"><option value="">alle Konsolen</option><option>Original</option><option>Slim</option><option>Pro</option></select>
<select id="fVer" aria-label="Version"><option value="">alle Versionen</option></select>
<label class="sortw">Sortieren nach <select id="fSort" aria-label="Sortieren"><option value="neu">neueste zuerst</option><option value="alt">älteste zuerst</option><option value="problem">👎 zuerst</option><option value="modell">Konsole und Modell</option><option value="fw">neueste Firmware zuerst</option><option value="frei">meist freigeräumt</option><option value="fehler">meiste Fehler</option></select></label>
</div>
<div class="filters" id="aktiv"></div>
<div id="liste"></div>
</section>
${reiter.slice(1).map(([k]) => `<section class="panel" id="p-${k}"></section>`).join('\n')}
<footer>Klick auf eine Zeile in den Auswertungen zeigt die passenden Rückmeldungen · alle Zeiten in deutscher Zeit</footer>
</div>
<script nonce="${nonce}">const KARTEN = ${karten};
${UEBERSICHT_AUSWERTUNG_JS}</script>
<script nonce="${nonce}">${UEBERSICHT_OBERFLAECHE_JS}</script>
</body>
</html>`;
}

// <<< UEBERSICHT-GEBAUT (nicht von Hand ändern - Quelle: uebersicht/seite.css, auswertung.js, oberflaeche.js; einbauen: npm run seite)
const UEBERSICHT_CSS = ":root{--bg:#0b0e14;--card:#141a26;--card2:#0f1420;--line:#232c3f;--tx:#e7ecf6;--mut:#8b94a8;--mut2:#5f697e;--acc:#3b82f6;--acc2:#60a5fa;--good:#34d399;--bad:#f87171;--warn:#fbbf24;--r:12px}\n*{box-sizing:border-box}\nhtml,body{margin:0;background:var(--bg);color:var(--tx);font:14px/1.45 -apple-system,BlinkMacSystemFont,\"Segoe UI\",Roboto,Inter,system-ui,sans-serif;-webkit-font-smoothing:antialiased}\na{color:var(--acc2)}\n.wrap{max-width:1180px;margin:0 auto;padding:16px 14px 60px}\nheader{display:flex;align-items:center;gap:12px;margin-bottom:14px}\nheader .rechts{margin-left:auto}\n.logo{width:40px;height:40px;border-radius:11px;background:linear-gradient(135deg,#2563eb,#60a5fa);display:flex;align-items:center;justify-content:center;font-size:20px}\nh1{font-size:18px;margin:0;font-weight:650}.sub{color:var(--mut);font-size:12px}\n.status{display:none;background:var(--card2);border:1px solid var(--line);border-radius:8px;padding:8px 12px;font-size:12.5px;color:var(--mut);margin-bottom:12px}\n.status.an{display:block}.status.b{color:var(--bad);border-color:#5a2b2b}\n.kpis{display:grid;grid-template-columns:repeat(6,1fr);gap:10px;margin-bottom:14px}\n.kpi.klickbar{cursor:pointer}.kpi.klickbar:hover{border-color:var(--acc2)}\n.count .btn{margin-left:6px;padding:2px 8px;font-size:12px}\n.kpi{background:var(--card);border:1px solid var(--line);border-radius:var(--r);padding:11px 13px}\n.kpi .l{font-size:11.5px;color:var(--mut)}.kpi .v{font-size:22px;font-weight:720;margin-top:3px}.kpi .n{font-size:11px;color:var(--mut2)}\n.g{color:var(--good)}.b{color:var(--bad)}.w{color:var(--warn)}\n.tabs{display:flex;gap:2px;overflow-x:auto;border-bottom:1px solid var(--line);margin-bottom:12px;position:sticky;top:0;background:var(--bg);z-index:5}\n.tabs button{background:none;border:0;color:var(--mut);font:inherit;font-weight:600;padding:10px 12px;cursor:pointer;white-space:nowrap;position:relative}\n.tabs button.on{color:var(--tx)}.tabs button.on::after{content:\"\";position:absolute;left:8px;right:8px;bottom:-1px;height:2.5px;background:var(--acc);border-radius:2px}\n.panel{display:none}.panel.on{display:block}\n.card{background:var(--card);border:1px solid var(--line);border-radius:var(--r);padding:14px 15px;margin-bottom:12px;overflow-x:auto}\n.card h3{margin:0 0 2px;font-size:14px}.cap{color:var(--mut);font-size:12px;margin:0 0 10px}\n.grid2{display:grid;grid-template-columns:1fr 1fr;gap:12px}\n.hint{background:var(--card2);border:1px solid var(--line);border-left:3px solid var(--acc);border-radius:8px;padding:9px 12px;font-size:12.5px;color:var(--mut);margin-bottom:12px}\n.filters{display:flex;gap:8px;flex-wrap:wrap;align-items:center;margin-bottom:10px}\n.filters input,.filters select{background:var(--card2);border:1px solid var(--line);color:var(--tx);border-radius:8px;padding:7px 10px;font:inherit;font-size:13px}\n.filters input{flex:1;min-width:200px}\n.chip{display:inline-flex;align-items:center;gap:6px;background:rgba(59,130,246,.15);color:var(--acc2);border:1px solid rgba(59,130,246,.4);border-radius:999px;padding:4px 10px;font-size:12px}\n.chip button{background:none;border:0;color:inherit;cursor:pointer;font-size:14px;padding:0}\n.count{color:var(--mut);font-size:12px;margin-left:auto}\ndetails.row{background:var(--card);border:1px solid var(--line);border-radius:10px;margin-bottom:6px;scroll-margin-top:52px}\ndetails.row[open]{border-color:#34507f}\ndetails.row>summary{list-style:none;cursor:pointer;display:grid;grid-template-columns:52px 82px 46px 44px minmax(180px,1.6fr) 74px 90px 70px 54px;gap:8px;align-items:center;padding:9px 12px;font-size:12.5px}\ndetails.row>summary::-webkit-details-marker{display:none}\n.sid{color:var(--mut)}.sm{color:var(--mut);font-size:11.5px}\n.num{text-align:right;font-variant-numeric:tabular-nums}\n.body{padding:4px 12px 12px;display:grid;grid-template-columns:repeat(3,1fr);gap:10px}\n.box{background:var(--card2);border:1px solid var(--line);border-radius:8px;padding:10px 11px;font-size:12.5px;min-width:0}\n.box h4{margin:0 0 6px;font-size:12px;color:var(--acc2);text-transform:uppercase;letter-spacing:.4px}\n.kv{display:grid;grid-template-columns:auto 1fr;gap:3px 10px}.kv>div:nth-child(odd){color:var(--mut)}\n.full{grid-column:1/-1}\n.tags{display:flex;flex-wrap:wrap;gap:4px}.tag{background:#1b2333;border:1px solid var(--line);border-radius:6px;padding:1px 7px;font-size:11.5px}\n.tag.k{border-color:#2d4a7c}.tag.l{border-color:#2a5b46}.tag.o{border-color:#5a4a26}\nul.plain{margin:0;padding-left:16px}ul.plain li{margin:2px 0}\npre{white-space:pre-wrap;word-break:break-word;font:11.5px/1.5 ui-monospace,Consolas,monospace;background:#080b10;border:1px solid var(--line);border-radius:8px;padding:10px;max-height:520px;overflow:auto;margin:6px 0 0}\n.btn{display:inline-block;background:#1d2a42;border:1px solid #2d4a7c;color:var(--acc2);border-radius:7px;padding:5px 11px;font:inherit;font-size:12px;cursor:pointer;text-decoration:none}\ntable{width:100%;border-collapse:collapse;font-size:12.5px}\nth,td{text-align:left;padding:7px 8px;border-bottom:1px solid var(--line)}\nth{color:var(--mut);font-weight:600;font-size:11px;text-transform:uppercase;letter-spacing:.3px;white-space:nowrap}\ntr.click{cursor:pointer}tr.click:hover td{background:#18202f}\n.bar{height:7px;background:#1b2333;border-radius:4px;overflow:hidden;min-width:60px}.bar>i{display:block;height:100%;background:var(--good)}\n.bar.a>i{background:var(--acc)}\n.pill{display:inline-block;padding:1px 8px;border-radius:999px;font-size:11px;font-weight:600}\n.pill.g{background:rgba(52,211,153,.14)}.pill.b{background:rgba(248,113,113,.14)}.pill.n{background:rgba(139,148,168,.18)}\n.typ{display:grid;grid-template-columns:repeat(3,1fr);gap:10px}\n.typ .t{background:var(--card2);border:1px solid var(--line);border-radius:10px;padding:12px;cursor:pointer}\n.typ .t:hover{border-color:#34507f}.typ .big{font-size:26px;font-weight:740}\n.typ .row2{display:flex;justify-content:space-between;font-size:12px;color:var(--mut);border-top:1px solid var(--line);padding-top:5px;margin-top:6px}\ndetails.sub>summary{cursor:pointer;list-style:none}details.sub>summary::-webkit-details-marker{display:none}\ndetails.fz{border-bottom:1px solid var(--line);padding:7px 0}\ndetails.fz>summary{display:grid;grid-template-columns:1fr 70px 90px;gap:8px}\nfooter{color:var(--mut2);font-size:11.5px;text-align:center;margin-top:20px}\n@media(max-width:860px){.kpis{grid-template-columns:repeat(2,1fr)}.grid2,.typ,.body{grid-template-columns:1fr}\ndetails.row>summary{grid-template-columns:44px 1fr 42px 34px;row-gap:3px}\ndetails.row>summary .hm{display:none}details.row>summary .km{grid-column:1/-1}}\n\n/* Uhrzeit in der Zeile (Datum oben, Uhrzeit darunter) und Sortier-Auswahl je Tabelle */\n.zt{display:flex;flex-direction:column;line-height:1.25;white-space:nowrap;font-size:11.5px;color:var(--mut)}.zt b{color:var(--tx);font-weight:600}\n.ckopf{display:flex;justify-content:space-between;align-items:flex-start;gap:10px;flex-wrap:wrap;margin-bottom:6px}.ckopf h3{margin-bottom:2px}.ckopf .cap{margin:0}\n.sortw{font-size:11.5px;color:var(--mut);display:flex;align-items:center;gap:6px;white-space:nowrap}\n.sortw select,#fSort{background:var(--card2);border:1px solid var(--line);color:var(--tx);border-radius:7px;padding:4px 8px;font:inherit;font-size:12px}\n@media(max-width:860px){details.row>summary .zt{flex-direction:row;gap:6px}}\n";
const UEBERSICHT_AUSWERTUNG_JS = "// PS5 Cleanup – Auswertung der Rückmeldungen für die Übersicht (/uebersicht).\n// Läuft im Browser des Entwicklers, NICHT im Worker: der Worker reicht die gespeicherten Rückmeldungen und Protokolle nur durch\n// (kostenloser Plan: 10 ms CPU je Aufruf - das Auslesen von Protokollen mit bis zu 120.000 Zeichen gehört nicht dorthin).\n// Reine Funktionen ohne Seitenzugriff - die Tests werten diese Datei mit echten Protokollen aus (test/uebersicht.test.mjs).\n// Erwartet KARTEN (setzt der Worker davor ein): SCHRITT, ART, ORT, GRUND, DB_KZ, PROG, WEG, JB, BEREICHE - je [deutsch, englisch].\n\nconst AUSWERTUNG_VERSION = 1;\n\n// ---------------------------------------------------------------- Modellnummer\n// CFI-[Typ][Bauform][Region][A/B]: Typ 1 Original, 2 Slim, 7 Pro; A = mit Laufwerk, B = Digital Edition.\n// Regionen nach psdevwiki.com/ps5/SKU_Models (Stand 26.11.2026); die Pro hat eigene Nummern.\nconst TYP = { 1: 'Original', 2: 'Slim', 7: 'Pro' };\nconst REG_STD = {\n  '00': 'Japan', '02': 'Australien', '08': 'Russland, Ukraine, Indien, Zentralasien', '09': 'China',\n  14: 'Mexiko, Mittel- und Südamerika', 15: 'USA, Kanada', 16: 'Europa, Nahost, Afrika', 18: 'Südostasien, Hongkong, Taiwan, Korea',\n};\nconst REG_PRO = {\n  '00': 'Japan', '02': 'Australien', 14: 'Mittel- und Südamerika', 19: 'USA, Kanada, Mexiko', 20: 'Mexiko',\n  21: 'Europa, Emirate', 22: 'Südostasien, Hongkong, Taiwan, Korea',\n};\nconst REG_KURZ = {\n  Japan: 'Japan', Australien: 'Australien', China: 'China', 'USA, Kanada': 'Nordamerika', 'USA, Kanada, Mexiko': 'Nordamerika',\n  Mexiko: 'Lateinamerika', 'Mexiko, Mittel- und Südamerika': 'Lateinamerika', 'Mittel- und Südamerika': 'Lateinamerika',\n  'Europa, Nahost, Afrika': 'Europa', 'Europa, Emirate': 'Europa', 'Russland, Ukraine, Indien, Zentralasien': 'Osteuropa/Asien',\n  'Südostasien, Hongkong, Taiwan, Korea': 'Asien',\n};\nconst BAU = {\n  Original: { 0: 'erste Bauform (2020)', 1: 'zweite Bauform (2021)', 2: 'dritte Bauform (2022)' },\n  Slim: { 0: 'erste Slim (2023)', 1: 'zweite Slim', 2: 'dritte Slim' },\n  Pro: { 0: 'erste Pro (2024)', 1: 'zweite Pro' },\n};\n// Sonys Werte der Laufwerks-Kopplung (wie im Worker KOPPLUNG)\nconst KOPPLUNG_TEXT = { 0: 'gekoppelt', 1: 'online gekoppelt', 2: 'nicht gekoppelt', 3: 'Koppeln nicht fertig', 4: 'Entkoppeln nicht fertig', 5: 'ab Werk gekoppelt', 6: 'ab Werk gekoppelt' };\n\nfunction konsoleAus(m, voll, dd) {\n  const r = { typ: '?', bauform: '?', region: '?', region_kurz: '?', laufwerk: 'unbekannt', ausgabe: '?', kopplung: 'nicht abgefragt' };\n  const mm = /^CFI-(\\d)(\\d)(\\d\\d)([AB])?/.exec(m || '');\n  if (dd !== null && dd !== undefined && dd !== -1) r.kopplung = KOPPLUNG_TEXT[dd] || `Wert ${dd}`;\n  if (!mm) return r;\n  const [, t, rev, reg, buch] = mm;\n  const typ = TYP[t] || '?';\n  r.typ = typ;\n  r.bauform = (BAU[typ] && BAU[typ][rev]) || `Revision ${rev}`;\n  const region = (typ === 'Pro' ? REG_PRO : REG_STD)[reg] || `Code ${reg}`;\n  r.region = region;\n  r.region_kurz = REG_KURZ[region] || region;\n  // Ausgabe ab Werk: der Buchstabe steht bei der ersten PS5 direkt dran, bei Slim/Pro nach dem Leerzeichen (nur im Protokoll)\n  let endung = buch || null;\n  if (!endung && voll) {\n    const v = /^CFI-\\d{4}([AB])?\\s*([AB])?/.exec(voll);\n    if (v) endung = v[1] || v[2] || null;\n  }\n  if (endung) r.ausgabe = endung === 'A' ? 'mit Laufwerk (Disc Edition)' : 'Digital Edition';\n  if (typ === 'Original') {\n    r.laufwerk = endung === 'A' ? 'eingebaut' : endung === 'B' ? 'keins (Digital)' : 'unbekannt';\n  } else if ([0, 1, 5, 6].includes(dd)) r.laufwerk = 'gekoppelt';\n  else if (dd === 2) r.laufwerk = 'keins gekoppelt';\n  else if (dd === 3 || dd === 4) r.laufwerk = 'unklar';\n  return r;\n}\n\n// ---------------------------------------------------------------- Protokoll\n// Größen wie kern_groesse_text (TB/GB/MB/KB/Byte), bei nicht ganz gezählten Ordnern mit „mindestens\" (Codex-Prüfung 548).\n// Die App schreibt das Protokoll in der Sprache der Seite (deutsch oder englisch; seit 1.5 auch spanisch und portugiesisch - dort stehen die\n// Zusammenfassungen übersetzt, die Ergebniszeilen meist englisch). Alle Fassungen werden gelesen; Zahlen in es/pt wie deutsch (1.234,5).\nconst EINHEIT_GB = { TB: 1024, GB: 1, MB: 1 / 1024, KB: 1 / 1048576, kB: 1 / 1048576, bytes: 1 / 1073741824, Byte: 1 / 1073741824, B: 1 / 1073741824 };\nfunction zahlAus(s, de) {\n  const x = de ? s.trim().replace(/\\./g, '').replace(',', '.') : s.trim().replace(/,/g, '');\n  const n = Number(x);\n  return Number.isFinite(n) ? n : null;\n}\nconst ORT_SPIEL = { 'USB drive': 'USB', 'USB-Laufwerk': 'USB', 'extended storage': 'erweitert', 'erweiterter Speicher': 'erweitert' };\nconst RE_HAUPTZEILE = /^(?:deleted|gelöscht|eliminado|excluído|FEHLER|ERROR|unchanged|unverändert|sin cambios|inalterado)\\s{2,}(?=[^\\s–])/;\n\nfunction protokollAuswerten(text) {\n  const r = {\n    modell_voll: null, reihe: null, ps4: [], spiele: [], tools: [], ohne_kachel: [], beendet: [], private: [],\n    freigeraeumt_gb: null, dateien: null, ordner: null, ausgewaehlt_gb: null, abgebrochen: false, ablauf_fehler: [],\n    zeit_start: null, zeit_scan: null, zeit_taste: null, zeit_bild: null, kein_m2_hinweis: false, appdb: null, gefunden: null,\n    geloescht: [], fehler_zeilen: [], sonstiges: [],\n  };\n  if (typeof text !== 'string' || !text) return r;\n  // Zahlenformat je Zeile (ein Protokoll kann deutsche und englische Zeilen enthalten, wenn die Sprache umgestellt wurde):\n  // deutsche Zeile 7.656 Dateien / 20,8 GB, englische Zeile 7,656 files / 20.8 GB\n  let privat = false;\n  let m;\n  for (const roh of text.split(/\\r?\\n/)) {\n    const l = roh.trim();\n    if (!l) { privat = false; continue; }\n    if ((m = /^(?:Model|Modell):\\s*(CFI-\\S+(?:\\s+[A-Z0-9]{2,4})?)\\s+(?:Series|Reihe):\\s*(.+?)\\s+Firmware/.exec(l))) {\n      r.modell_voll = m[1].trim(); r.reihe = m[2].trim(); continue;\n    }\n    if (!/^(deleted|gelöscht|eliminado|excluído|FEHLER|ERROR)/.test(l) &&\n        (m = /^(.+?) \\(((?:CUSA|PPSA|PCSA|PLAS)\\d{5})\\) – (intern|internal|M\\.2|USB[^–]*|erw[^–]*|extended[^–]*) – (.+)$/.exec(l))) {\n      const o = m[3].trim();\n      const ort = o.startsWith('intern') ? 'intern' : (o.startsWith('extended') || o.startsWith('erw')) ? 'erweitert' : o.startsWith('USB') ? 'USB' : o;\n      r.ps4.push({ name: m[1], id: m[2], ort, info: m[4] }); continue;\n    }\n    if ((m = new RegExp(RE_HAUPTZEILE.source + /(?:(M\\.2|USB drive|USB-Laufwerk|erweiterter Speicher|extended storage) – )?(.+?) \\(([A-Z]{4}\\d{5})\\) - (?:ShadowMount game|ShadowMount-Spiel)(.*)$/.source).exec(l))) {\n      let ort = m[1] || (/internal SSD|internen SSD/.test(m[4]) ? 'intern' : '?');\n      ort = ORT_SPIEL[ort] || ort;\n      r.spiele.push({ name: m[2].trim(), id: m[3], ort, spiel_bleibt: /tile only|nur Kachel|game stays|Spiel bleibt/.test(m[4]) });\n    }\n    if ((m = /\\[(?:game|Spiel): (.+?) \\(([A-Z]{4}\\d{5})\\)\\]/.exec(l))) {\n      r.spiele.push({ name: m[1], id: m[2], ort: /USB/.test(l) ? 'USB' : l.includes('M.2') ? 'M.2' : 'intern', spiel_bleibt: false });\n    }\n    if ((m = /(?:Tool tile|Tool-Kachel|Icono de herramienta|Ícone de ferramenta): (.+?) \\(([A-Z0-9]{4}\\d{5})\\)/.exec(l))) r.tools.push({ name: m[1], id: m[2] });\n    if ((m = /^([^\\s/][^>]*?) -> (\\/\\S+)$/.exec(l))) { r.ohne_kachel.push({ name: m[1].trim(), ordner: m[2] }); continue; }\n    if ((m = /^(?:closed|geschlossen)\\s+(\\S.*)$/.exec(l))) { r.beendet.push(m[1].trim()); continue; }\n    if (/^(Private data|Private Daten)/.test(l)) { privat = true; continue; }\n    if (privat) {\n      if ((m = /^\\/user\\/data\\/([^/\\s]+)/.exec(l))) { if (!r.private.includes(m[1])) r.private.push(m[1]); continue; }\n      privat = false;\n    }\n    // 07.12.2026 (da_Chris86: \"wieso hab ich rechts Einträge und mal nicht\"): auch \"Liberado: ... en/em ... archivos/arquivos y/e ...\" (es/pt) -\n    // bis hier stand bei allen spanischen und portugiesischen Protokollen \"–\"\n    if ((m = /^(?:Freed|Freigeräumt|Liberado):\\s*(?:at least |mindestens |al menos |pelo menos )?([\\d.,]+)\\s*(TB|GB|MB|KB|kB|bytes|Byte|B)\\s+(?:in|en|em)\\s+([\\d.,]+)\\s+(?:files?|Datei(?:en)?|archivos?|arquivos?)\\s+(?:and|und|y|e)\\s+([\\d.,]+)/.exec(l))) {\n      const de = !l.startsWith('Freed'), g = zahlAus(m[1], de);\n      r.freigeraeumt_gb = g === null ? null : Math.round(g * EINHEIT_GB[m[2]] * 1000) / 1000;\n      r.dateien = Math.round(zahlAus(m[3], de) || 0); r.ordner = Math.round(zahlAus(m[4], de) || 0); continue;\n    }\n    // Prüfung 628: die App schreibt \"Selected:\" nie übersetzt, die Zahl aber im Format der Sprache (\"Selected: unos 525,4 MB en 6.848 archivos\")\n    if ((m = /^(?:Selected|Ausgewählt|Seleccionado|Selecionado):\\s*(about|etwa|at least|mindestens|unos|cerca de|al menos|pelo menos|aproximadamente)\\s*([\\d.,]+)\\s*(TB|GB|MB|KB|kB|bytes|Byte|B)/.exec(l))) {\n      const g = zahlAus(m[2], !/^(about|at least)$/.test(m[1]));\n      m = [m[0], m[2], m[3]];\n      r.ausgewaehlt_gb = g === null ? null : Math.round(g * EINHEIT_GB[m[2]] * 1000) / 1000; continue;\n    }\n    if (/^(Cancelled|Abgebrochen|Cancelado)/.test(l)) r.abgebrochen = true;\n    if ((m = /^(?:ERROR in the process|FEHLER im Ablauf)\\s*:\\s*(.+)$/.exec(l)) && !r.ablauf_fehler.includes(m[1])) r.ablauf_fehler.push(m[1]);\n    if ((m = /^(?:Time: start to first frame|Zeit: Start bis erstes Bild)\\s+([\\d.,]+) ms/.exec(l))) r.zeit_start = zahlAus(m[1], l.startsWith('Zeit'));\n    if ((m = /^(?:Time: scan|Zeit: Nachschauen)\\s+([\\d.,]+) ms/.exec(l))) r.zeit_scan = zahlAus(m[1], l.startsWith('Zeit'));\n    if ((m = /^(?:Time: key press to frame|Zeit: Tastendruck bis Bild).*?(?:average|Mittel)\\s+([\\d.,]+) ms/.exec(l))) r.zeit_taste = zahlAus(m[1], l.startsWith('Zeit'));\n    if ((m = /^(?:Time: drawing a frame|Zeit: Bild zeichnen).*?(?:average|Mittel)\\s+([\\d.,]+) ms/.exec(l))) r.zeit_bild = zahlAus(m[1], l.startsWith('Zeit'));\n    if (/^(NOTE: No M\\.2|HINWEIS: Keine M\\.2)/.test(l)) r.kein_m2_hinweis = true;\n    // NEU 1.5 (Arbeitsplan Punkt 16): Ordner unter Sonstiges (nur Namen in /user/data)\n    if ((m = /^(?:Ordner unter Sonstiges|Folders under Other) \\([\\d.,]+\\): (.+)$/.exec(l))) { r.sonstiges = m[1].split(' · ').map((x) => x.trim()).filter(Boolean); continue; }\n    if ((m = /^(?:Sony's title list|Sonys Titel-Liste).*?:\\s*(.+)$/.exec(l))) r.appdb = m[1];\n    if ((m = /^([\\d.,]+) (entries found|Einträge gefunden)/.exec(l))) r.gefunden = Math.round(zahlAus(m[1], m[2].startsWith('E')) || 0);\n    if ((m = /^(?:deleted|gelöscht|eliminado|excluído)\\s{2,}(?=[^\\s–])(.+)$/.exec(l)) && r.geloescht.length < 400) r.geloescht.push(m[1].trim());\n    if (/^(FEHLER|ERROR)\\s{2,}/.test(l) && r.fehler_zeilen.length < 100) r.fehler_zeilen.push(l);\n  }\n  // „abgebrochen\" nur, wenn danach nichts gelöscht wurde (sonst: einmal abgebrochen, dann doch bereinigt)\n  if (r.abgebrochen && r.freigeraeumt_gb > 0) r.abgebrochen = false;\n  // dasselbe Spiel nur einmal (Haupt- und Unterzeile)\n  const seen = new Map();\n  for (const s of r.spiele) {\n    if (!seen.has(s.id)) seen.set(s.id, s);\n    else seen.get(s.id).spiel_bleibt = seen.get(s.id).spiel_bleibt || s.spiel_bleibt;\n  }\n  r.spiele = [...seen.values()];\n  return r;\n}\n\n// ---------------------------------------------------------------- Programme zusammenführen\n// Ein Programm taucht unter mehreren Namen auf (Kachel, Prozessname, Ordner) - zusammengefasst unter einem Namen.\nconst PROG_GLEICH = {\n  payloadmanager: 'pldmgr', webfilemanager: 'webfilemgr', ps5uploadminion: 'ps5upload', ps5uinstconn: 'ps5upload', shadowmount: 'shadowmountplus',\n  prosperomanager: 'prosperomgr', kstufflite: 'kstuff', kstuffng: 'kstuff', ftpsrvdrakmor: 'ftpsrv', zftpd: 'ftpsrv', pkgmanager: 'pkgmgr',\n  lz4gamecompressor: 'lz4compression', spielekompressor: 'gamecompressor', gt7p: 'gt7patcher', pstore: 'prosperostore', ps5appdumper: 'appdumper',\n  // 28.11.2026, an den Protokollen geprüft: HearBridge-PS5 nutzt denselben Ordner /data/hearbridge wie HearBridge (Kachel HRBG00001);\n  // ps5-dump-forge.elf steht in #101 und #262 zusammen mit der Kachel Dump Forge (PDFG00001) und deren Ordner dumpforge;\n  // playden-games ist Playdens eigener Spiele-Ordner. NICHT zusammen: EglantinePS5 (/data/eglantineps5) und EdGlantine PS5 (/data/eden-nx2),\n  // PS5SX2 Helper und PS5SX3Helper, dpi und dpiv2, onion_* / hen_* / hyperhen_*.\n  hearbridgeps5: 'hearbridge', ps5dumpforge: 'dumpforge', playdengames: 'playden',\n};\nconst PROG_NAME = {\n  pldmgr: 'Payload Manager', webfilemgr: 'Web File Manager', ps5upload: 'ps5upload', shadowmountplus: 'ShadowMount+', prosperomgr: 'Prospero Manager',\n  kstuff: 'kstuff', ftpsrv: 'FTP-Server', etahen: 'etaHEN', pkgmgr: 'PKG Manager', playden: 'Playden', prosperoeden: 'ProsperoEden', patchdl: 'PatchDL',\n  cheatrunner: 'CheatRunner', krakenmount: 'Kraken Mount', pcsx2: 'PCSX2', lz4compression: 'LZ4 Game Compressor', gamecompressor: 'Game Compressor',\n  klogsrv: 'klogsrv', elfldr: 'elfldr (ELF-Lader)', nanodns: 'nanodns', gt7patcher: 'GT7Patcher', prosperostore: 'ProsperoStore', orbitstore: 'Orbit Store',\n  titancore: 'TITAN CORE', dumpforge: 'Dump Forge', homebrewlauncher: 'Homebrew Launcher', ps5medic: 'PS5 Medic', bfpilot: 'BFpilot',\n  spectrumlibrary: 'Spectrum Library', ps4mount: 'PS4Mount', garlicsavemgr: 'Garlic Save Manager', tabshifter: 'TabShifter', appdumper: 'App Dumper',\n  hearbridge: 'HearBridge', apremuupdater: 'APR Emu Updater',\n};\nfunction programmSchluessel(n) {\n  let k = String(n || '').trim().toLowerCase()\n    .replace(/\\.(elf|bin)$/, '')\n    .replace(/[_\\-\\s]*v?\\d+(\\.\\d+)+.*$/, '')\n    .replace(/[^a-z0-9]+/g, '');\n  return PROG_GLEICH[k] || k;\n}\nfunction programmeAus(prot, hg) {\n  const m = new Map();\n  const dazu = (n, quelle) => {\n    const k = programmSchluessel(n);\n    if (!k || k === 'payload' || k === 'ps5cleanup' || k === 'eboot') return;\n    if (!m.has(k)) m.set(k, { name: PROG_NAME[k] || String(n).trim().replace(/\\.elf$/, ''), quellen: [] });\n    if (!m.get(k).quellen.includes(quelle)) m.get(k).quellen.push(quelle);\n  };\n  if (prot) {\n    prot.tools.forEach((t) => dazu(t.name, 'Kachel'));\n    prot.ohne_kachel.forEach((t) => dazu(t.name, 'ohne Kachel'));\n    prot.beendet.forEach((t) => dazu(t, 'lief'));\n    prot.private.forEach((t) => dazu(t, 'Daten'));\n    (prot.sonstiges || []).forEach((t) => dazu(t, 'Sonstiges'));\n  }\n  hg.forEach((t) => dazu(t, 'lief'));\n  return [...m.values()];\n}\n\n// ---------------------------------------------------------------- eine Rückmeldung lesbar machen\nconst GR_TEXT = { fehlt: 'Etwas fehlte in der Liste', zuordnung: 'Falsch zugeordnet', loeschen: 'Löschen ging nicht', haengt: 'App hing' };\nconst BT_TEXT = { a: 'App', e: 'ELF-Oberfläche', w: 'nur Browser' };\nconst SM_TEXT = { 0: 'keine Spiele', 1: 'Spiele vorhanden', 2: 'angehalten', 3: 'unklar' };\nconst karte = (tab, k) => (tab && tab[k] ? tab[k][0] : k);\nfunction codeText(c) {\n  if (!c || c === '-') return 'ohne Code';\n  if (c === 'g-550') return 'Zugriff verweigert oder Datei nicht da';\n  return karte(KARTEN.GRUND, c);\n}\nfunction zaehlerListe(s, tabs) {\n  const out = [];\n  for (const teil of String(s || '').split('~')) {\n    const i = teil.lastIndexOf('*');\n    if (i < 1) continue;\n    const k = teil.slice(0, i), n = teil.slice(i + 1);\n    const text = k.split('.').map((x) => { for (const t of tabs) if (t[x]) return t[x][0]; return x; }).join(' · ');\n    out.push({ k, text, anz: /^\\d+$/.test(n) ? Number(n) : n });\n  }\n  return out;\n}\n\n// z = eine Zeile aus /uebersicht.json (Spaltennamen wie in der Datenbank), prot = ausgewertetes Protokoll oder null\nfunction datensatz(z, prot) {\n  const r = { ...z, hat_protokoll: Boolean(z.mit_protokoll), prot: prot || null };\n  r.konsole = konsoleAus(z.m, prot ? prot.modell_voll : null, z.dd);\n  const sp = typeof z.sp === 'string' && z.sp.length === 3 ? z.sp : null;\n  r.speicher = sp ? ['M.2', 'erweitert', 'USB'].filter((_, i) => sp[i] === '1') : null;\n  r.jb_liste = String(z.jb || '').split(',').filter(Boolean).map((j) => karte(KARTEN.JB, j));\n  r.hg_liste = String(z.hg || '').split(/[,~ ]+/).filter(Boolean);\n  r.bereiche = null;\n  if (z.a) {\n    r.bereiche = {};\n    String(z.a).split('.').forEach((v, i) => { if (KARTEN.BEREICHE[i] && /^\\d+$/.test(v)) r.bereiche[KARTEN.BEREICHE[i][1]] = Number(v); });\n  }\n  const e = Array.isArray(z.e) ? z.e : [];\n  r.fehler_liste = e.map((f) => ({\n    schritt: karte(KARTEN.SCHRITT, f.schritt), art: karte(KARTEN.ART, f.art), ort: f.ort ? karte(KARTEN.ORT, f.ort) : '',\n    code: f.code || '-', code_text: codeText(f.code), anz: f.anz || 1, key: `${f.schritt}.${f.art}.${f.code || '-'}`,\n  }));\n  r.uz_liste = String(z.uz || '').split('~').filter(Boolean).map((t) => ({ text: t.split('*')[0], anz: t.split('*')[1] || '' }));\n  r.db_liste = String(z.db || '').split('.').filter((t) => /^[a-z]\\d+$/.test(t)).map((t) => ({ text: karte(KARTEN.DB_KZ, t[0]), anz: Number(t.slice(1)) }));\n  r.hb_liste = zaehlerListe(z.hb, [KARTEN.PROG]);\n  r.ek_liste = zaehlerListe(z.ek, [KARTEN.WEG, KARTEN.ART]);\n  r.gr_text = GR_TEXT[z.gr] || null;\n  r.bt_text = BT_TEXT[z.bt] || null;\n  r.sm_text = z.sm === null || z.sm === undefined ? null : (SM_TEXT[z.sm] || null);\n  r.programme = programmeAus(prot, r.hg_liste);\n  return r;\n}\n";
const UEBERSICHT_OBERFLAECHE_JS = "// PS5 Cleanup – Oberfläche der Übersicht (/uebersicht). Läuft im Browser; Daten kommen von /uebersicht.json (gleiche Anmeldung).\n// Sicherheit: keine Klick-Befehle im HTML (die Seite erlaubt nur Skripte mit Einmal-Schlüssel), alle Texte aus Rückmeldungen\n// gehen durch esc() - sie stammen von fremden Konsolen.\n(function () {\n  'use strict';\n  const $ = (s) => document.querySelector(s);\n  const esc = (s) => String(s ?? '').replace(/[&<>\"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '\"': '&quot;', \"'\": '&#39;' }[c]));\n  const pct = (a, b) => (b ? Math.round((a / b) * 100) : 0);\n  const fmtGB = (g) => (g == null ? '–' : g >= 1 ? g.toFixed(1).replace('.', ',') + ' GB' : g * 1024 >= 1 ? Math.round(g * 1024) + ' MB' : '< 1 MB');\n  const UHR = new Intl.DateTimeFormat('de-DE', { timeZone: 'Europe/Berlin', day: '2-digit', month: '2-digit', hour: '2-digit', minute: '2-digit' });\n  const UHR_LANG = new Intl.DateTimeFormat('de-DE', { timeZone: 'Europe/Berlin', day: '2-digit', month: '2-digit', year: 'numeric', hour: '2-digit', minute: '2-digit' });\n  const datum = (z) => UHR.format(new Date(z)).replace(',', '');\n  // NEU (da_Chris86 26.11.2026: \"ich sehe nicht die Uhrzeit\"): Datum und Uhrzeit untereinander, in der Zeile nie abgeschnitten\n  const TAG = new Intl.DateTimeFormat('de-DE', { timeZone: 'Europe/Berlin', weekday: 'short', day: '2-digit', month: '2-digit', year: 'numeric' });\n  const NUR_UHR = new Intl.DateTimeFormat('de-DE', { timeZone: 'Europe/Berlin', hour: '2-digit', minute: '2-digit' });\n  const eingang = (z) => { const d = new Date(z); return isNaN(d) ? '–' : `${TAG.format(d)} · ${NUR_UHR.format(d)} Uhr`; };\n  const zeitZelle = (z) => { const d = new Date(z); return isNaN(d) ? '<span class=\"sm\">–<\/span>' : `<span class=\"zt\"><span>${esc(UHR.format(d).split(',')[0])}<\/span><b>${esc(NUR_UHR.format(d))} Uhr<\/b><\/span>`; };\n  const isHB = (id) => /^(FAKE|PPSA99)/.test(id || '');\n  const avg = (a) => { a = a.filter((x) => x != null && !isNaN(x)); return a.length ? a.reduce((s, x) => s + x, 0) / a.length : null; };\n  const LAUFW_ERKL = '„unklar\" heißt: Die PS5 meldet „Entkoppeln nicht fertig\". Häufigster Grund: Ein Laufwerk war gekoppelt und wurde abgesteckt, z. B. in eine andere Konsole umgesteckt. Die App fragt außerdem ohne Laufwerks-Kennung, die Antwort ist deshalb nur ungefähr.';\n\n  let BASIS = [];\n  const PROT = new Map();\n  let D = [];\n  let protokolleFertig = false;\n  let gescheitert = false;\n\n  // ---------- Laden\n  function status(t, fehler) { const s = $('#status'); s.textContent = t || ''; s.className = 'status' + (t ? ' an' : '') + (fehler ? ' b' : ''); }\n  async function holeTeil(teil, ab) {\n    const a = await fetch(`/uebersicht.json?teil=${teil}&ab=${ab}`, { credentials: 'same-origin', cache: 'no-store' });\n    if (!a.ok) throw new Error(`Antwort ${a.status}`);\n    return a.json();\n  }\n  function baue() {\n    D = BASIS.map((z) => datensatz(z, PROT.has(z.id) ? protokollAuswerten(PROT.get(z.id)) : null)).sort((a, b) => b.id - a.id);\n  }\n  async function lade() {\n    try {\n      status('Lade Rückmeldungen …');\n      // bis zum Ende laden; nur abbrechen, wenn der Server nicht weiterkommt (sonst Endlosschleife) - Codex-Prüfung 548: keine feste Obergrenze\n      for (let ab = 0; ;) {\n        const j = await holeTeil('basis', ab);\n        BASIS.push(...j.zeilen);\n        if (!j.weiter) break;\n        if (!(j.bis > ab)) throw new Error('Rückmeldungen: Server kommt nicht weiter');\n        ab = j.bis;\n      }\n      baue(); alles(); oeffneAnker();\n      // Protokolle: die Nummern sind aus den Rückmeldungen bekannt - darum 4 Stücke gleichzeitig (Stück = KARTEN.PROT_STUECK ab einer Nummer)\n      const ids = BASIS.filter((z) => z.mit_protokoll).map((z) => z.id).sort((a, b) => a - b);\n      const S = KARTEN.PROT_STUECK || 5, starts = [];\n      for (let i = 0; i < ids.length; i += S) starts.push(i === 0 ? 0 : ids[i - 1]);\n      // gescheitert = ein Abruf ging schief: die anderen hören auf und überschreiben die Fehlermeldung nicht (Codex-Prüfung 549)\n      const anzeigen = () => { if (!gescheitert) status(`Protokolle werden ausgewertet: ${PROT.size} von ${ids.length} …`); };\n      let naechstes = 0;\n      const arbeiter = async () => {\n        while (naechstes < starts.length && !gescheitert) {\n          try {\n            const j = await holeTeil('protokolle', starts[naechstes++]);\n            if (gescheitert) return;\n            for (const x of j.zeilen) PROT.set(x.id, x.p);\n          } catch (e) { gescheitert = true; throw e; }\n          anzeigen();\n        }\n      };\n      anzeigen();\n      await Promise.all([arbeiter(), arbeiter(), arbeiter(), arbeiter()]);\n      // fehlt noch eins (z. B. andere Stückgröße am Server), der Reihe nach ab dort bis zum Ende\n      const fehlt = ids.findIndex((id) => !PROT.has(id));\n      if (fehlt >= 0) {\n        for (let ab = fehlt === 0 ? 0 : ids[fehlt - 1]; ;) {\n          const j = await holeTeil('protokolle', ab);\n          for (const x of j.zeilen) PROT.set(x.id, x.p);\n          anzeigen();\n          if (!j.weiter) break;\n          if (!(j.bis > ab)) throw new Error('Protokolle: Server kommt nicht weiter');\n          ab = j.bis;\n        }\n      }\n      protokolleFertig = true;\n      const offen = [...document.querySelectorAll('details.row[open]')].map((d) => d.dataset.id);\n      baue(); alles();\n      offen.forEach((id) => { const d = document.querySelector(`details.row[data-id=\"${id}\"]`); if (d) d.open = true; });\n      status('');\n    } catch (e) {\n      gescheitert = true;\n      // was schon da ist, trotzdem zeigen (offene Zeilen bleiben offen)\n      if (BASIS.length) {\n        const offen = [...document.querySelectorAll('details.row[open]')].map((d) => d.dataset.id);\n        baue(); alles();\n        offen.forEach((id) => { const d = document.querySelector(`details.row[data-id=\"${id}\"]`); if (d) d.open = true; });\n      }\n      status('Laden fehlgeschlagen: ' + e.message + ` – ${PROT.size} Protokolle ausgewertet, Rest fehlt. Seite neu laden.`, true);\n    }\n  }\n  function oeffneAnker() {\n    const m = /^#m(\\d+)$/.exec(location.hash);\n    if (!m) return;\n    let d = document.querySelector(`details.row[data-id=\"${m[1]}\"]`);\n    // Prüfung 633: liegt die Meldung im Archiv, erst \"Alle\" zeigen (Link aus der Benachrichtigung)\n    if (!d && F.ans && D.some((r) => String(r.id) === m[1])) { F.ans = ''; $('#fAns').value = ''; liste(); d = document.querySelector(`details.row[data-id=\"${m[1]}\"]`); }\n    if (d) { d.open = true; d.scrollIntoView({ block: 'start' }); }\n  }\n\n  // ---------- Filter\n  const F = { suche: '', erg: '', typ: '', ver: '', extra: null, sort: 'neu', ans: 'aktuell' };\n  // NEU 07.12.2026 (da_Chris86: \"unsere Seite des Feedbacks optimieren, alte Protokolle oder Feedbacks rausnehmen\"): nichts löschen,\n  // nur die Liste aufräumen - \"Aktuell\" zeigt die zwei neuesten Versionen und jedes noch offene 👎; der Rest liegt im Archiv\n  // (Auswahl \"Alle\"). Suche, Versionsauswahl und Klick-Filter aus den Auswertungen gehen immer über alles.\n  let AKTUELL = new Set();\n  const imArchiv = (r) => F.ans === 'aktuell' && !F.suche && !F.ver && !F.extra && AKTUELL.size && !AKTUELL.has(r.v) && !eoOffen(r);\n  const ms = (r) => +new Date(r.zeit) || 0;\n  const frei = (r) => (r.prot && r.prot.freigeraeumt_gb != null ? r.prot.freigeraeumt_gb : -1);\n  const LISTE_SORT = {\n    neu: (a, b) => ms(b) - ms(a) || b.id - a.id,\n    alt: (a, b) => ms(a) - ms(b) || a.id - b.id,\n    problem: (a, b) => (a.wertung === 'gut') - (b.wertung === 'gut') || ms(b) - ms(a),\n    modell: (a, b) => (TYP_REIHE[a.konsole.typ] ?? 9) - (TYP_REIHE[b.konsole.typ] ?? 9) || String(a.m || '').localeCompare(String(b.m || ''), 'de', { numeric: true }) || ms(b) - ms(a),\n    fw: (a, b) => vgl(b.fw || '0', a.fw || '0') || ms(b) - ms(a),\n    frei: (a, b) => frei(b) - frei(a) || ms(b) - ms(a),   /* ohne Messwert ganz unten, 0 GB davor (Codex-Prüfung 558) */\n    fehler: (a, b) => b.fehler_liste.reduce((s, e) => s + (+e.anz || 1), 0) - a.fehler_liste.reduce((s, e) => s + (+e.anz || 1), 0) || ms(b) - ms(a),\n  };\n  // NEU 30.11.2026 (da_Chris86: \"bei allen, die negativ bewertet worden sind, einen kleinen Kommentar ... ob der Fehler behoben worden ist\"):\n  // Vermerk des Entwicklers in der Spalte einordnung - \"behoben|Text\", \"kein_fehler|Text\" oder \"offen|Text\"; ohne Vermerk gilt ein 👎 als offen\n  function eo(r) { const s = String(r.einordnung || ''), i = s.indexOf('|'); const k = i < 0 ? s : s.slice(0, i); return { k: ['behoben', 'kein_fehler', 'offen'].includes(k) ? k : '', t: i < 0 ? '' : s.slice(i + 1) }; }\n  const eoOffen = (r) => r.wertung === 'problem' && !['behoben', 'kein_fehler'].includes(eo(r).k);\n  const EO_NAME = { behoben: 'behoben', kein_fehler: 'kein Programmfehler', offen: 'offen', '': 'noch nicht eingeordnet' };\n  let FILTER = new Map();\n  let fz = 0;\n  function passt(r, ohneArchiv) {\n    if (F.erg === 'gut' && r.wertung !== 'gut') return false;\n    if (F.erg === 'problem' && r.wertung !== 'problem') return false;\n    if (F.erg === 'abbruch' && !(r.prot && r.prot.abgebrochen)) return false;\n    if (F.erg === 'fehler' && !r.fehler_liste.length) return false;\n    if (F.erg === 'eo_offen' && !eoOffen(r)) return false;\n    if (F.erg === 'eo_behoben' && !(r.wertung === 'problem' && eo(r).k === 'behoben')) return false;\n    if (F.typ && r.konsole.typ !== F.typ) return false;\n    if (F.ver && r.v !== F.ver) return false;\n    if (!ohneArchiv && imArchiv(r)) return false;\n    if (F.extra && !F.extra.f(r)) return false;\n    if (F.suche && !suchtext(r).includes(F.suche.toLowerCase())) return false;\n    return true;\n  }\n  function suchtext(r) {\n    const p = r.prot || {};\n    return [r.id, r.m, p.modell_voll, r.fw, r.v, r.text, r.konsole.region, r.konsole.typ,\n      ...(p.spiele || []).map((x) => x.name + ' ' + x.id), ...(p.ps4 || []).map((x) => x.name + ' ' + x.id),\n      ...r.programme.map((x) => x.name), ...r.jb_liste, ...r.fehler_liste.map((x) => x.code + ' ' + x.code_text), eo(r).t].join(' ').toLowerCase();\n  }\n  // Klickbare Zeile: Filter wird hier gemerkt, im HTML steht nur eine Nummer (data-f)\n  function klick(titel, f) { const k = 'f' + fz++; FILTER.set(k, { titel, f }); return `data-f=\"${k}\"`; }\n  function zeigeGefiltert(k) {\n    const x = FILTER.get(k); if (!x) return;\n    F.extra = x; F.suche = ''; F.erg = F.typ = F.ver = '';\n    $('#suche').value = ''; $('#fErg').value = $('#fTyp').value = $('#fVer').value = '';\n    tab('liste'); liste(); window.scrollTo({ top: 0 });\n  }\n\n  // ---------- Kennzahlen\n  function kpis() {\n    const n = D.length, gut = D.filter((r) => r.wertung === 'gut').length;\n    const typ = (t) => D.filter((r) => r.konsole.typ === t).length;\n    const mitFrei = D.filter((r) => r.prot && r.prot.freigeraeumt_gb != null);\n    const frei = mitFrei.reduce((s, r) => s + r.prot.freigeraeumt_gb, 0);\n    const abb = D.filter((r) => r.prot && r.prot.abgebrochen).length;\n    const warte = protokolleFertig ? '' : ' …';\n    $('#kpis').innerHTML = [\n      ['Rückmeldungen', n, `${D.filter((r) => r.hat_protokoll).length} mit Protokoll`, ''],\n      ['Zufriedenheit', pct(gut, n) + '%', `👍 ${gut} · 👎 ${n - gut}`, 'g'],\n      ['Konsolen', `${typ('Original')} · ${typ('Slim')} · ${typ('Pro')}`, 'Original · Slim · Pro', ''],\n      ['Freigeräumt gesamt', Math.round(frei).toLocaleString('de-DE') + ' GB' + warte, `bei ${mitFrei.length} Bereinigungen`, ''],\n      ['Abgebrochen', abb + warte, 'Nutzer hat vor dem Löschen aufgehört', 'w'],\n      ['Offene 👎', D.filter(eoOffen).length, 'offen oder nicht eingeordnet – anklicken', 'b', klick('👎 offen / nicht eingeordnet', eoOffen)],\n    ].map(([l, v, s, c, k]) => `<div class=\"kpi${k ? ' klickbar' : ''}\" ${k || ''}><div class=\"l\">${l}<\/div><div class=\"v ${c}\">${v}<\/div><div class=\"n\">${s}<\/div><\/div>`).join('');\n    const neu = D[0];\n    $('#stand').textContent = `${n} Rückmeldungen` + (neu ? ` · neueste ${UHR_LANG.format(new Date(neu.zeit)).replace(',', '')} Uhr` : '');\n  }\n\n  // ---------- Liste\n  function liste() {\n    const rows = D.filter((r) => passt(r)).sort(   /* 08.12.2026: nicht filter(passt) - filter gibt die Zeilennummer als 2. Wert mit, das hob das Archiv ab Zeile 2 auf */\n      LISTE_SORT[F.sort] || LISTE_SORT.neu);\n    $('#aktiv').innerHTML = (F.extra ? `<span class=\"chip\">${esc(F.extra.titel)} <button type=\"button\" data-chip-weg=\"1\" aria-label=\"Filter entfernen\">×<\/button><\/span>` : '') +\n      `<span class=\"count\">${rows.length} von ${D.length} Rückmeldungen` +\n      (() => { const n = D.filter((r) => imArchiv(r) && passt(r, true)).length;   /* Prüfung 633: mit den übrigen Filtern */ return n ? ` · ${n} ältere im Archiv <button type=\"button\" class=\"btn\" data-archiv=\"1\">anzeigen<\/button>` : ''; })() + '<\/span>';\n    $('#liste').innerHTML = rows.map((r) => {\n      const p = r.prot || {};\n      const nf = r.fehler_liste.reduce((s, e) => s + (+e.anz || 1), 0);\n      const e = eo(r);   /* 👎 mit Vermerk: ✓ behoben · – kein Programmfehler · ! offen bzw. noch nicht eingeordnet */\n      const erg = r.wertung === 'gut' ? '<span class=\"pill g\">👍<\/span>'\n        : `<span class=\"pill ${e.k === 'behoben' ? 'g' : e.k === 'kein_fehler' ? 'n' : 'b'}\" title=\"${esc(EO_NAME[e.k] + (e.t ? ': ' + e.t : ''))}\">👎${e.k === 'behoben' ? '✓' : e.k === 'kein_fehler' ? '–' : '!'}<\/span>`;\n      return `<details class=\"row\" data-id=\"${r.id}\" id=\"m${r.id}\"><summary>\n        <span class=\"sid\">#${r.id}<\/span>${zeitZelle(r.zeit)}${erg}<span>${esc(r.v || '–')}<\/span>\n        <span class=\"km\"><b>${esc(r.konsole.typ)}<\/b> <span class=\"sm\">${esc(p.modell_voll || r.m || '')} · ${esc(r.konsole.region_kurz)}<\/span><\/span>\n        <span class=\"sm hm\">FW ${esc(r.fw || '?')}<\/span>\n        <span class=\"sm hm\">${r.art === 'komplett' ? 'Alles' : r.art === 'auswahl' ? 'Auswahl' : '–'}${p.abgebrochen ? ' · <span class=\"w\">Abbruch<\/span>' : ''}<\/span>\n        <span class=\"num hm\">${fmtGB(p.freigeraeumt_gb)}<\/span>\n        <span class=\"num hm ${nf ? 'b' : ''}\">${nf ? nf + ' F' : ''}<\/span><\/summary><div class=\"body\"><\/div><\/details>`;\n    }).join('') || '<div class=\"hint\">Keine Rückmeldung passt zum Filter.<\/div>';\n  }\n  document.addEventListener('toggle', (e) => {\n    const d = e.target;\n    if (d.matches && d.matches('details.row') && d.open) {\n      const b = d.querySelector('.body');\n      if (!b.dataset.ok) { const r = D.find((x) => String(x.id) === d.dataset.id); if (r) { b.innerHTML = detail(r); b.dataset.ok = '1'; } }\n    }\n  }, true);\n\n  function kv(a) { return '<div class=\"kv\">' + a.filter((x) => x[1] != null && x[1] !== '').map(([k, v]) => `<div>${k}<\/div><div>${v}<\/div>`).join('') + '<\/div>'; }\n  function detail(r) {\n    const p = r.prot || {}, k = r.konsole;\n    const laufw = esc(k.laufwerk) + (k.laufwerk === 'unklar' ? ` <span class=\"sm\">(${esc(k.kopplung)})<\/span>` : '');\n    const z = (x) => (x == null ? null : esc(x));\n    let h = '';\n    if (r.wertung === 'problem') {\n      const e = eo(r);\n      h += `<div class=\"box full\"><h4>Einordnung<\/h4><div class=\"${e.k === 'behoben' ? 'g' : e.k === 'kein_fehler' ? '' : 'w'}\"><b>${esc(EO_NAME[e.k])}<\/b>${e.t ? ' – ' + esc(e.t) : ''}<\/div><\/div>`;\n    }\n    h += `<div class=\"box\"><h4>Konsole<\/h4>${kv([\n      ['Modell', z(p.modell_voll || r.m)], ['Typ', esc(k.typ) + (p.reihe ? ` <span class=\"sm\">(${esc(p.reihe)})<\/span>` : '')], ['Bauform', z(k.bauform)],\n      ['Verkauft für', z(k.region)], ['Ab Werk', z(k.ausgabe)], ['Laufwerk jetzt', laufw], ['Kopplung', z(k.kopplung)], ['Firmware', z(r.fw)],\n      ['Zusatzspeicher', r.speicher ? (r.speicher.length ? esc(r.speicher.join(', ')) : 'keiner') : null],\n      ['Sprache PS5', z(r.sl)], ['Sprache Gerät', z(r.gl)]])}${k.laufwerk === 'unklar' ? `<div class=\"sm\" style=\"margin-top:6px\">${LAUFW_ERKL}<\/div>` : ''}<\/div>`;\n    h += `<div class=\"box\"><h4>Jailbreak &amp; Programme<\/h4>${kv([['Einstieg', z(r.jb_liste.join(', '))], ['Bedienung', z(r.bt_text)], ['ShadowMount', z(r.sm_text)]])}\n      <div style=\"margin-top:7px\" class=\"tags\">${r.programme.map((x) => `<span class=\"tag ${x.quellen.includes('Kachel') ? 'k' : x.quellen.includes('lief') ? 'l' : 'o'}\" title=\"${esc(x.quellen.join(', '))}\">${esc(x.name)}<\/span>`).join('') || `<span class=\"sm\">${r.hat_protokoll && !protokolleFertig ? 'Protokoll wird geladen …' : 'keine erkannt'}<\/span>`}<\/div>\n      <div class=\"sm\" style=\"margin-top:5px\">blau = mit Kachel · grün = lief gerade · gelb = nur Ordner/Daten<\/div><\/div>`;\n    h += `<div class=\"box\"><h4>Bereinigung<\/h4>${kv([['Eingegangen', esc(eingang(r.zeit))], ['Art', r.art === 'komplett' ? 'Alles bereinigen' : r.art === 'auswahl' ? 'Selbst auswählen' : '–'],\n      ['Fassung', r.b === 't' ? 'Test (löscht nie)' : 'normal'], ['Version', esc(r.v) + (r.bd ? ` <span class=\"sm\">Bau ${esc(r.bd)}<\/span>` : '')],\n      ['Gefunden', z(r.n)], ['Ausgewählt', r.g != null ? esc(r.g) + (p.ausgewaehlt_gb != null ? ` (${fmtGB(p.ausgewaehlt_gb)})` : '') : null],\n      ['Freigeräumt', p.freigeraeumt_gb != null ? `${fmtGB(p.freigeraeumt_gb)} · ${(p.dateien || 0).toLocaleString('de-DE')} Dateien · ${(p.ordner || 0).toLocaleString('de-DE')} Ordner` : null],\n      ['Abgebrochen', p.abgebrochen || r.ab ? '<span class=\"w\">ja<\/span>' : 'nein'], ['Laut App geklappt', r.ok == null ? null : r.ok ? 'ja' : '<span class=\"b\">nein<\/span>'],\n      ['Fehler', z(r.f)], ['Nur teilweise', r.p || null], ['PS4-Schutz', r.ps || null], ['Nicht lesbar', r.u || null]])}\n      ${r.bereiche ? `<div class=\"tags\" style=\"margin-top:7px\">${Object.entries(r.bereiche).map(([a, b]) => `<span class=\"tag\">${esc(a)} ${esc(b)}<\/span>`).join('')}<\/div>` : ''}<\/div>`;\n    if (r.fehler_liste.length || r.hb_liste.length || r.uz_liste.length || (p.ablauf_fehler || []).length) {\n      h += `<div class=\"box full\"><h4>Fehler<\/h4><ul class=\"plain\">${r.fehler_liste.map((e) => `<li><b>${esc(e.code_text)}<\/b> <span class=\"sm\">· ${esc(e.schritt)} · ${esc(e.art)}${e.ort ? ' · ' + esc(e.ort) : ''} · Code ${esc(e.code)}<\/span> ×${esc(e.anz)}<\/li>`).join('')}\n        ${(p.ablauf_fehler || []).map((x) => `<li class=\"b\">${esc(x)}<\/li>`).join('')}<\/ul>\n        ${r.hb_liste.length ? `<div class=\"sm\" style=\"margin-top:5px\">Betroffene Programme: ${r.hb_liste.map((x) => esc(x.text) + ' ×' + esc(x.anz)).join(', ')}<\/div>` : ''}\n        ${r.uz_liste.length ? `<div class=\"sm\">Nicht prüfbare Ordner: ${r.uz_liste.map((x) => esc(x.text) + ' ×' + esc(x.anz)).join(', ')}<\/div>` : ''}\n        ${(p.fehler_zeilen || []).length ? `<details class=\"sub\" style=\"margin-top:5px\"><summary class=\"btn\">Fehlerzeilen aus dem Protokoll (${p.fehler_zeilen.length})<\/summary><pre>${esc(p.fehler_zeilen.join('\\n'))}<\/pre><\/details>` : ''}<\/div>`;\n    }\n    const sp = p.spiele || [], p4 = p.ps4 || [];\n    if (sp.length || p4.length) {\n      h += `<div class=\"box full\"><h4>Spiele &amp; Apps (aus dem Protokoll)<\/h4><div class=\"grid2\">\n        <div><div class=\"sm\">PS5 / ShadowMount (${sp.length})<\/div><ul class=\"plain\">${sp.map((s) => `<li>${esc(s.name)} <span class=\"sm\">${esc(s.id)} · ${esc(s.ort)}${s.spiel_bleibt ? ' · nur Kachel entfernt' : ''}${isHB(s.id) ? ' · Homebrew' : ''}<\/span><\/li>`).join('') || '<li class=\"sm\">–<\/li>'}<\/ul><\/div>\n        <div><div class=\"sm\">PS4 (${p4.length})<\/div><ul class=\"plain\">${p4.map((s) => `<li>${esc(s.name)} <span class=\"sm\">${esc(s.id)} · ${esc(s.ort)} · ${esc(s.info)}<\/span><\/li>`).join('') || '<li class=\"sm\">–<\/li>'}<\/ul><\/div><\/div><\/div>`;\n    }\n    h += `<div class=\"box\"><h4>Leistung<\/h4>${kv([['Start bis erstes Bild', p.zeit_start != null ? Math.round(p.zeit_start) + ' ms' : null],\n      ['Nachschauen', r.t != null ? esc(r.t) + ' s' : p.zeit_scan != null ? (p.zeit_scan / 1000).toFixed(1) + ' s' : null],\n      ['Tastendruck bis Bild', p.zeit_taste != null ? Math.round(p.zeit_taste) + ' ms' : null], ['Bild zeichnen', p.zeit_bild != null ? Math.round(p.zeit_bild) + ' ms' : null],\n      ['Höchster Speicher', r.mb != null ? esc(r.mb) + ' MB' : null], ['Speicherbremse', r.sb ? '<span class=\"w\">ja<\/span>' : r.sb === 0 ? 'nein' : null]])}<\/div>`;\n    h += `<div class=\"box\"><h4>Sonys Titel-Liste<\/h4>${r.db_liste.length ? kv(r.db_liste.map((x) => [esc(x.text), esc(x.anz)])) : p.appdb ? esc(p.appdb) : '<span class=\"sm\">–<\/span>'}\n      ${p.kein_m2_hinweis ? '<div class=\"sm w\" style=\"margin-top:6px\">Hinweis an den Nutzer: keine M.2 gefunden<\/div>' : ''}<\/div>`;\n    h += `<div class=\"box\"><h4>Nutzer sagt<\/h4>${r.gr_text ? `<div class=\"b\">👎 ${esc(r.gr_text)}<\/div>` : ''}${r.text ? `<div>„${esc(r.text)}\"<\/div>` : '<span class=\"sm\">kein Text<\/span>'}<\/div>`;\n    if ((p.geloescht || []).length) h += `<div class=\"box full\"><details class=\"sub\"><summary class=\"btn\">Was gelöscht wurde (${p.geloescht.length} Einträge)<\/summary><ul class=\"plain\" style=\"margin-top:6px\">${p.geloescht.map((x) => `<li>${esc(x)}<\/li>`).join('')}<\/ul><\/details><\/div>`;\n    if (r.hat_protokoll) {\n      h += `<div class=\"box full\">${PROT.has(r.id) ? `<details class=\"sub\"><summary class=\"btn\">Ganzes Protokoll anzeigen<\/summary><pre>${esc(PROT.get(r.id))}<\/pre><\/details>` : '<span class=\"sm\">Protokoll wird geladen …<\/span>'}\n        <a class=\"btn\" style=\"margin-left:6px\" href=\"/protokoll?id=${r.id}\" target=\"_blank\" rel=\"noopener\">als Textdatei öffnen<\/a><\/div>`;\n    }\n    return h;\n  }\n\n  // ---------- Tabellen\n  function gruppe(fn) { const m = new Map(); for (const r of D) for (const k of [].concat(fn(r) ?? [])) { if (k == null || k === '') continue; if (!m.has(k)) m.set(k, []); m.get(k).push(r); } return m; }\n  function stat(rs) { rs = rs.filter((r) => !(r.wertung === 'problem' && eo(r).k === 'kein_fehler')); const n = rs.length, g = rs.filter((r) => r.wertung === 'gut').length; return { n, g, b: n - g, p: pct(g, n) }; }   /* NEU 30.11.2026: 👎 ohne Programmfehler zählt nicht (da_Chris86 29.11., #360) */\n  // ---------- Sortieren (da_Chris86 26.11.2026: \"wie bei Shops ... aufsteigend, absteigend\"): je Tabelle ein Auswahlfeld.\n  // Einträge sind [Schlüssel, Liste der Rückmeldungen] oder [Kennung, {name, rs: Set}] (Spiele).\n  const SORT = new Map();\n  const TYP_REIHE = { Original: 0, Slim: 1, Pro: 2 };\n  const vnum = (k) => String(k).replace(/^FW /, '').split(/[ .]/).map((x) => (isNaN(x) ? 0 : +x));\n  const vgl = (a, b) => { const x = vnum(a), y = vnum(b); for (let i = 0; i < 4; i++) if ((x[i] || 0) !== (y[i] || 0)) return (x[i] || 0) - (y[i] || 0); return 0; };\n  const menge = (e) => (Array.isArray(e[1]) ? e[1].length : e[1].rs.size);\n  const nam = (e) => String(Array.isArray(e[1]) ? e[0] : e[1].name || e[0]);\n  const abc = (a, b) => nam(a).localeCompare(nam(b), 'de', { numeric: true, sensitivity: 'base' });\n  const typNr = (e) => { const r = Array.isArray(e[1]) ? e[1][0] : null; return r ? TYP_REIHE[r.konsole.typ] ?? 9 : 9; };\n  const fwTeil = (k) => { const m = /FW ([\\d.]+)/.exec(k); return m ? m[1] : '0'; };\n  const SA = {\n    typ: ['nach Typ und Nummer', (a, b) => typNr(a) - typNr(b) || abc(a, b)],\n    typfw: ['nach Typ, neueste Firmware zuerst', (a, b) => typNr(a) - typNr(b) || vgl(fwTeil(b[0]), fwTeil(a[0]))],\n    neu: ['neueste zuerst', (a, b) => vgl(b[0], a[0])],\n    alt: ['älteste zuerst', (a, b) => vgl(a[0], b[0])],\n    viel: ['meiste zuerst', (a, b) => menge(b) - menge(a) || abc(a, b)],\n    wenig: ['wenigste zuerst', (a, b) => menge(a) - menge(b) || abc(a, b)],\n    gut: ['am zufriedensten', (a, b) => stat(b[1]).p - stat(a[1]).p || menge(b) - menge(a)],\n    schlecht: ['am unzufriedensten', (a, b) => stat(a[1]).p - stat(b[1]).p || menge(b) - menge(a)],\n    daumen: ['meiste 👎', (a, b) => stat(b[1]).b - stat(a[1]).b || menge(b) - menge(a)],\n    az: ['A–Z', abc],\n    za: ['Z–A', (a, b) => abc(b, a)],\n  };\n  const SORT_STAT = ['viel', 'wenig', 'gut', 'schlecht', 'daumen', 'az', 'za'];\n  function sortiere(id, eintraege, arten) { const w = SORT.get(id), k = arten.includes(w) ? w : arten[0]; return [...eintraege].sort(SA[k][1]); }\n  function sortWahl(id, arten, bereich) {\n    const w = SORT.get(id), k = arten.includes(w) ? w : arten[0];\n    return `<label class=\"sortw\">Sortieren nach <select data-sort=\"${id}\" data-bereich=\"${bereich}\" aria-label=\"Sortieren\">${arten.map((a) => `<option value=\"${a}\"${a === k ? ' selected' : ''}>${SA[a][0]}<\/option>`).join('')}<\/select><\/label>`;\n  }\n  const kopfzeile = (titel, cap, wahl) => `<div class=\"ckopf\"><div><h3>${titel}<\/h3>${cap ? `<p class=\"cap\">${cap}<\/p>` : ''}<\/div>${wahl || ''}<\/div>`;\n  function tabelle(id, kopf, zeilen, max = 15) {\n    const n = zeilen.length;\n    const z = zeilen.map((x, i) => (i < max ? x : x.replace('<tr', '<tr data-mehr-zeile=\"1\" hidden')));\n    return `<table id=\"${id}\"><thead><tr>${kopf.map((k) => `<th>${k}<\/th>`).join('')}<\/tr><\/thead><tbody>${z.join('') || `<tr><td colspan=\"${kopf.length}\" class=\"sm\">noch keine<\/td><\/tr>`}<\/tbody><\/table>` +\n      (n > max ? `<button type=\"button\" class=\"btn\" style=\"margin-top:8px\" data-mehr=\"${id}\" data-n=\"${n}\">alle ${n} anzeigen<\/button>` : '');\n  }\n  function mehr(b) {\n    const rs = document.querySelectorAll(`#${b.dataset.mehr} tr[data-mehr-zeile]`);\n    const zu = rs[0] && rs[0].hidden;\n    rs.forEach((r) => { r.hidden = !zu; });\n    b.textContent = zu ? 'weniger anzeigen' : `alle ${b.dataset.n} anzeigen`;\n  }\n  const balken = (p, c) => `<div class=\"bar ${c || ''}\"><i style=\"width:${p}%\"><\/i><\/div>`;\n  function statZeile(name, rs, f) {\n    const s = stat(rs);\n    return `<tr class=\"click\" ${klick(name, f)}><td>${esc(name)}<\/td><td class=\"num\">${s.n}<\/td><td class=\"num g\">${s.g}<\/td><td class=\"num b\">${s.b}<\/td><td style=\"width:120px\">${balken(s.p)}<span class=\"sm\">${s.p}%<\/span><\/td><\/tr>`;\n  }\n  const SK = ['Meldungen', '👍', '👎', 'Zufrieden'];\n  const wartet = () => (protokolleFertig ? '' : '<div class=\"hint\">Die Protokolle werden noch geladen – Angaben daraus fehlen noch.<\/div>');\n\n  function konsolen() {\n    const typen = ['Original', 'Slim', 'Pro'];\n    let h = `<div class=\"hint\">Die Modellnummer verrät Typ, Bauform und Verkaufsregion. „Verkauft für\" ist die Region, für die Sony die Konsole gebaut hat, nicht der Wohnort. Ob ein Laufwerk dran ist, kommt bei Original aus der Nummer, bei Slim und Pro aus der Kopplung.<\/div>`;\n    h += `<div class=\"typ\">${typen.map((t) => {\n      const rs = D.filter((r) => r.konsole.typ === t), s = stat(rs), f = rs.reduce((a, r) => a + (r.f || 0), 0), scan = avg(rs.map((r) => r.t));\n      return `<div class=\"t\" ${klick('Konsole: ' + t, (r) => r.konsole.typ === t)}><div style=\"display:flex;justify-content:space-between\"><b>${t}<\/b><span class=\"sm\">${s.n} Meldungen<\/span><\/div>\n        <div class=\"big ${s.p >= 95 ? 'g' : s.p < 88 ? 'b' : ''}\">${s.p}%<\/div><div class=\"sm\">zufrieden<\/div>\n        <div class=\"row2\"><span>Fehler gesamt<\/span><b>${f}<\/b><\/div><div class=\"row2\"><span>ø Nachschauen<\/span><b>${scan != null ? scan.toFixed(1) + ' s' : '–'}<\/b><\/div><\/div>`;\n    }).join('')}<\/div><div style=\"height:12px\"><\/div>`;\n    const tab2 = (titel, cap, id, kopf, fn, start) => { const m = gruppe(fn), arten = start === 'typ' ? ['typ', ...SORT_STAT] : SORT_STAT; return `<div class=\"card\">${kopfzeile(titel, cap, sortWahl(id, arten, 'konsolen'))}${tabelle(id, [kopf, ...SK], sortiere(id, m, arten).map(([k, rs]) => statZeile(k, rs, (r) => fn(r) === k)))}<\/div>`; };\n    h += `<div class=\"grid2\">${tab2('Typ und Bauform', 'Welche Bauform läuft wie gut', 'tb', 'Typ · Bauform', (r) => r.konsole.typ + ' · ' + r.konsole.bauform, 'typ')}${tab2('Verkaufsregion', 'Für welche Region die Konsole gebaut wurde', 'tr', 'Region', (r) => r.konsole.region)}<\/div>`;\n    h += `<div class=\"grid2\">${tab2('Laufwerk', esc(LAUFW_ERKL), 'tl', 'Typ · Laufwerk', (r) => r.konsole.typ + ' · ' + r.konsole.laufwerk, 'typ')}${tab2('Ausgabe ab Werk', 'Disc Edition oder Digital Edition, aus der vollen Modellnummer', 'ta', 'Typ · Ausgabe', (r) => r.konsole.typ + ' · ' + r.konsole.ausgabe, 'typ')}<\/div>`;\n    const mod = gruppe((r) => r.m);\n    const artenM = ['typ', ...SORT_STAT];\n    h += `<div class=\"card\">${kopfzeile('Alle Modelle', 'Klick zeigt die Rückmeldungen', sortWahl('tm', artenM, 'konsolen'))}${tabelle('tm', ['Modell', 'Typ', 'Bauform', 'Verkauft für', ...SK], sortiere('tm', mod, artenM).map(([k, rs]) => {\n      const kk = rs[0].konsole, s = stat(rs);\n      return `<tr class=\"click\" ${klick('Modell ' + k, (r) => r.m === k)}><td><b>${esc(k)}<\/b><\/td><td>${esc(kk.typ)}<\/td><td class=\"sm\">${esc(kk.bauform)}<\/td><td class=\"sm\">${esc(kk.region)}<\/td><td class=\"num\">${s.n}<\/td><td class=\"num g\">${s.g}<\/td><td class=\"num b\">${s.b}<\/td><td style=\"width:120px\">${balken(s.p)}<span class=\"sm\">${s.p}%<\/span><\/td><\/tr>`;\n    }))}<\/div>`;\n    $('#p-konsolen').innerHTML = h;\n  }\n\n  function fehler() {\n    const m = new Map();\n    for (const r of D) for (const e of r.fehler_liste) { if (!m.has(e.key)) m.set(e.key, { e, anz: 0, rs: new Set() }); const x = m.get(e.key); x.anz += +e.anz || 1; x.rs.add(r); }\n    const top = (rs, fn) => { const c = new Map(); rs.forEach((r) => { const k = fn(r); c.set(k, (c.get(k) || 0) + 1); }); return [...c].sort((a, b) => b[1] - a[1]).map(([k, n]) => `${esc(k)} (${n})`).join(', '); };\n    const FS = { anz: ['häufigste zuerst', (a, b) => b.anz - a.anz], meld: ['in den meisten Rückmeldungen', (a, b) => b.rs.size - a.rs.size || b.anz - a.anz],\n      az: ['A–Z', (a, b) => a.e.code_text.localeCompare(b.e.code_text, 'de')], selten: ['seltenste zuerst', (a, b) => a.anz - b.anz] };\n    const fk = FS[SORT.get('fe')] ? SORT.get('fe') : 'anz';\n    const fw = `<label class=\"sortw\">Sortieren nach <select data-sort=\"fe\" data-bereich=\"fehler\" aria-label=\"Sortieren\">${Object.entries(FS).map(([k, [t]]) => `<option value=\"${k}\"${k === fk ? ' selected' : ''}>${t}<\/option>`).join('')}<\/select><\/label>`;\n    let h = `<div class=\"hint\">Jeder Fehler mit Anzahl und in wie vielen Rückmeldungen er vorkam. Aufklappen zeigt, auf welchen Konsolen, Firmwares und Versionen er auftritt.<\/div><div class=\"card\">${kopfzeile('Fehler', '', fw)}`;\n    h += [...m.values()].sort(FS[fk][1]).map((x) => {\n      const rs = [...x.rs];\n      return `<details class=\"sub fz\"><summary><span><b>${esc(x.e.code_text)}<\/b> <span class=\"sm\">· ${esc(x.e.schritt)} · ${esc(x.e.art)} · ${esc(x.e.code)}<\/span><\/span><span class=\"num b\">${x.anz}×<\/span><span class=\"num sm\">in ${rs.length} Meld.<\/span><\/summary>\n        <div style=\"padding:6px 0 4px\" class=\"sm\">${kv([['Konsolen', top(rs, (r) => r.konsole.typ)], ['Modelle', top(rs, (r) => r.m)], ['Firmware', top(rs, (r) => r.fw)], ['Versionen', top(rs, (r) => r.v)]])}\n        <button type=\"button\" class=\"btn\" style=\"margin-top:6px\" ${klick('Fehler: ' + x.e.code_text + ' (' + x.e.schritt + ' · ' + x.e.art + ')', (r) => r.fehler_liste.some((e) => e.key === x.e.key))}>Diese ${rs.length} Rückmeldungen zeigen<\/button><\/div><\/details>`;\n    }).join('') || '<span class=\"sm\">noch keine<\/span>';\n    h += '<\/div>';\n    const ab = D.filter((r) => r.prot && r.prot.abgebrochen), grs = gruppe((r) => r.gr_text);\n    h += `<div class=\"grid2\"><div class=\"card\"><h3>Abgebrochen<\/h3><p class=\"cap\">Nutzer hat vor dem Löschen aufgehört · ${ab.length} mal<\/p>${tabelle('tab', ['Konsole', 'Anzahl'], ['Original', 'Slim', 'Pro'].map((t) => `<tr class=\"click\" ${klick('Abgebrochen · ' + t, (r) => r.prot && r.prot.abgebrochen && r.konsole.typ === t)}><td>${t}<\/td><td class=\"num\">${ab.filter((r) => r.konsole.typ === t).length}<\/td><\/tr>`))}<\/div>\n      <div class=\"card\">${kopfzeile('👎 Was laut Nutzer nicht ging', 'Tipp bei negativer Rückmeldung (ab 1.3)', sortWahl('tg', ['viel', 'az'], 'fehler'))}${tabelle('tg', ['Grund', 'Anzahl'], sortiere('tg', grs, ['viel', 'az']).map(([k, rs]) => `<tr class=\"click\" ${klick('👎 ' + k, (r) => r.gr_text === k)}><td>${esc(k)}<\/td><td class=\"num\">${rs.length}<\/td><\/tr>`))}<\/div><\/div>`;\n    $('#p-fehler').innerHTML = wartet() + h;\n  }\n\n  function spiele() {\n    const p4 = new Map(), p5 = new Map();\n    const dazu = (m, s, r) => { if (!m.has(s.id)) m.set(s.id, { name: s.name, rs: new Set(), ort: new Map() }); const x = m.get(s.id); x.rs.add(r); x.ort.set(s.ort, (x.ort.get(s.ort) || 0) + 1); };\n    for (const r of D) { const p = r.prot; if (!p) continue; p.ps4.forEach((s) => dazu(p4, s, r)); p.spiele.forEach((s) => dazu(p5, s, r)); }\n    const zeile = (id, x) => `<tr class=\"click\" ${klick(x.name, (r) => r.prot && (r.prot.ps4.some((s) => s.id === id) || r.prot.spiele.some((s) => s.id === id)))}><td>${esc(x.name)}<\/td><td class=\"sm\">${esc(id)}<\/td><td class=\"num\">${x.rs.size}<\/td><td class=\"sm\">${[...x.ort].map(([o, n]) => `${esc(o)} ${n}`).join(', ')}<\/td><\/tr>`;\n    const AS = ['viel', 'az', 'za'];\n    const sortiert = (id, m, f) => sortiere(id, [...m].filter(([k]) => f(k)), AS);\n    const s5 = sortiert('t5', p5, (id) => !isHB(id)), sh = sortiert('th', p5, isHB), s4 = sortiert('t4', p4, () => true);\n    const sw = (id) => sortWahl(id, AS, 'spiele');\n    let h = `<div class=\"hint\">Spiele kennen wir nur, soweit sie im Protokoll stehen: die PS4-Spieleliste und alle Spiele, die gelöscht oder deren Kachel entfernt wurde. Ein Spiel, das niemand angefasst hat, taucht nicht auf. „Konsolen\" heißt: auf so vielen Konsolen gesehen.<\/div>`;\n    h += `<div class=\"grid2\"><div class=\"card\">${kopfzeile('PS5-Spiele', s5.length + ' verschiedene', sw('t5'))}${tabelle('t5', ['Spiel', 'Kennung', 'Konsolen', 'wo'], s5.map(([id, x]) => zeile(id, x)))}<\/div>\n      <div class=\"card\">${kopfzeile('PS4-Spiele', s4.length + ' verschiedene', sw('t4'))}${tabelle('t4', ['Spiel', 'Kennung', 'Konsolen', 'wo'], s4.map(([id, x]) => zeile(id, x)))}<\/div><\/div>`;\n    h += `<div class=\"card\">${kopfzeile('Homebrew als Spiel eingebunden', 'Programme, die über ShadowMount wie ein Spiel laufen (Kennung FAKE… oder PPSA99…)', sw('th'))}${tabelle('th', ['Programm', 'Kennung', 'Konsolen', 'wo'], sh.map(([id, x]) => zeile(id, x)))}<\/div>`;\n    $('#p-spiele').innerHTML = wartet() + h;\n  }\n\n  function programme() {\n    const pm = gruppe((r) => r.programme.map((x) => x.name));\n    const quel = (rs, name) => { const c = {}; rs.forEach((r) => { const p = r.programme.find((x) => x.name === name); (p ? p.quellen : []).forEach((q) => { c[q] = (c[q] || 0) + 1; }); }); return Object.entries(c).map(([q, n]) => `${q} ${n}`).join(', '); };\n    let h = `<div class=\"hint\">Programme kommen aus vier Quellen: Kachel im Menü, lief gerade (beim Senden oder vor dem Löschen beendet), Ordner ohne Kachel, private Daten eines Programms. Pro Konsole wird jedes Programm einmal gezählt.<\/div>`;\n    h += `<div class=\"card\">${kopfzeile('Programme', pm.size + ' verschiedene · auf wie vielen Konsolen gesehen', sortWahl('tp', ['viel', 'wenig', 'az', 'za'], 'programme'))}${tabelle('tp', ['Programm', 'Konsolen', 'Anteil', 'woher bekannt'], sortiere('tp', pm, ['viel', 'wenig', 'az', 'za']).map(([k, rs]) => `<tr class=\"click\" ${klick('Programm: ' + k, (r) => r.programme.some((x) => x.name === k))}><td><b>${esc(k)}<\/b><\/td><td class=\"num\">${rs.length}<\/td><td style=\"width:110px\">${balken(pct(rs.length, D.length), 'a')}<\/td><td class=\"sm\">${esc(quel(rs, k))}<\/td><\/tr>`))}<\/div>`;\n    const einfach = (id, t, fn, cap) => { const m = gruppe(fn); return `<div class=\"card\">${kopfzeile(t, cap, sortWahl(id, SORT_STAT, 'programme'))}${tabelle(id, ['', ...SK], sortiere(id, m, SORT_STAT).map(([k, rs]) => statZeile(k, rs, (r) => [].concat(fn(r) ?? []).includes(k))))}<\/div>`; };\n    h += `<div class=\"grid2\">${einfach('tj', 'Jailbreak-Einstieg', (r) => r.jb_liste)}${einfach('tz', 'Zusatzspeicher', (r) => (r.speicher == null ? null : r.speicher.length ? r.speicher.join(' + ') : 'keiner'))}<\/div>`;\n    h += `<div class=\"grid2\">${einfach('ts', 'ShadowMount beim Nachschauen', (r) => r.sm_text)}${einfach('tbt', 'Bedienung', (r) => r.bt_text, 'wird ab 1.4 erfasst')}<\/div>`;\n    $('#p-programme').innerHTML = wartet() + h;\n  }\n\n  function versionen() {\n    const vk = (r) => (r.v || '?') + (r.b === 't' ? ' · Test-Fassung' : '');\n    const v = gruppe(vk), fw = gruppe((r) => r.fw), tf = gruppe((r) => r.konsole.typ + ' · FW ' + r.fw);\n    const AV = ['neu', 'alt', ...SORT_STAT.filter((x) => x !== 'az' && x !== 'za')];\n    let h = `<div class=\"grid2\"><div class=\"card\">${kopfzeile('Versionen', 'Wird es mit jeder Version besser?', sortWahl('tv', AV, 'versionen'))}${tabelle('tv', ['Version', ...SK], sortiere('tv', v, AV).map(([k, rs]) => statZeile(k, rs, (r) => vk(r) === k)))}<\/div>`;\n    h += `<div class=\"card\">${kopfzeile('Firmware', 'Auf welchem Stand sind die Konsolen', sortWahl('tf', AV, 'versionen'))}${tabelle('tf', ['Firmware', ...SK], sortiere('tf', fw, AV).map(([k, rs]) => statZeile('FW ' + k, rs, (r) => r.fw === k)))}<\/div><\/div>`;\n    const AX = ['typfw', ...SORT_STAT.filter((x) => x !== 'az' && x !== 'za')];\n    h += `<div class=\"card\">${kopfzeile('Konsole × Firmware', 'Wo häufen sich Probleme', sortWahl('tx', AX, 'versionen'))}${tabelle('tx', ['Konsole · Firmware', ...SK], sortiere('tx', tf, AX).map(([k, rs]) => statZeile(k, rs, (r) => r.konsole.typ + ' · FW ' + r.fw === k)))}<\/div>`;\n    $('#p-versionen').innerHTML = h;\n  }\n\n  function leistung() {\n    const typen = ['Original', 'Slim', 'Pro'];\n    const z = (f, d = 0, e = '') => typen.map((t) => { const a = avg(D.filter((r) => r.konsole.typ === t).map(f)); return `<td class=\"num\">${a == null ? '–' : a.toFixed(d) + e}<\/td>`; }).join('');\n    let h = `<div class=\"card\"><h3>Leistung je Konsole<\/h3><p class=\"cap\">Durchschnitt aus allen Rückmeldungen mit Messwert<\/p><table><thead><tr><th><\/th>${typen.map((t) => `<th class=\"num\">${t}<\/th>`).join('')}<\/tr><\/thead><tbody>\n      <tr><td>Start bis erstes Bild<\/td>${z((r) => r.prot && r.prot.zeit_start, 0, ' ms')}<\/tr>\n      <tr><td>Nachschauen<\/td>${z((r) => r.t, 1, ' s')}<\/tr>\n      <tr><td>Tastendruck bis Bild<\/td>${z((r) => r.prot && r.prot.zeit_taste, 0, ' ms')}<\/tr>\n      <tr><td>Bild zeichnen<\/td>${z((r) => r.prot && r.prot.zeit_bild, 0, ' ms')}<\/tr>\n      <tr><td>Höchster Speicher<\/td>${z((r) => r.mb, 0, ' MB')}<\/tr>\n      <tr><td>Gefundene Einträge<\/td>${z((r) => r.n, 0)}<\/tr>\n      <tr><td>Freigeräumt pro Bereinigung<\/td>${z((r) => r.prot && r.prot.freigeraeumt_gb, 1, ' GB')}<\/tr><\/tbody><\/table><\/div>`;\n    const stufen = [['unter 1 GB', 0, 1], ['1–10 GB', 1, 10], ['10–100 GB', 10, 100], ['100–500 GB', 100, 500], ['über 500 GB', 500, 1e12]];\n    const fr = D.filter((r) => r.prot && r.prot.freigeraeumt_gb != null);\n    h += `<div class=\"grid2\"><div class=\"card\"><h3>Wie viel wird freigeräumt<\/h3><p class=\"cap\">${fr.length} Bereinigungen<\/p>${tabelle('tfr', ['Menge', 'Bereinigungen', ''], stufen.map(([n, a, b]) => { const rs = fr.filter((r) => r.prot.freigeraeumt_gb >= a && r.prot.freigeraeumt_gb < b); return `<tr class=\"click\" ${klick('Freigeräumt ' + n, (r) => r.prot && r.prot.freigeraeumt_gb != null && r.prot.freigeraeumt_gb >= a && r.prot.freigeraeumt_gb < b)}><td>${n}<\/td><td class=\"num\">${rs.length}<\/td><td style=\"width:140px\">${balken(pct(rs.length, fr.length), 'a')}<\/td><\/tr>`; }))}<\/div>`;\n    h += `<div class=\"card\"><h3>Auffällig langsam<\/h3><p class=\"cap\">Nachschauen über 60 Sekunden oder Speicherbremse<\/p>${tabelle('tla', ['', 'Anzahl'], [\n      `<tr class=\"click\" ${klick('Nachschauen über 60 s', (r) => r.t > 60)}><td>Nachschauen über 60 s<\/td><td class=\"num\">${D.filter((r) => r.t > 60).length}<\/td><\/tr>`,\n      `<tr class=\"click\" ${klick('Speicherbremse aktiv', (r) => r.sb)}><td>Speicherbremse aktiv<\/td><td class=\"num\">${D.filter((r) => r.sb).length}<\/td><\/tr>`])}<\/div><\/div>`;\n    $('#p-leistung').innerHTML = wartet() + h;\n  }\n\n  // ---------- Reiter, Bedienung\n  function tab(t) {\n    document.querySelectorAll('#tabs button').forEach((b) => b.classList.toggle('on', b.dataset.t === t));\n    document.querySelectorAll('.panel').forEach((p) => p.classList.toggle('on', p.id === 'p-' + t));\n  }\n  function alles() {\n    FILTER = new Map(); fz = 0;\n    const vers = [...new Set(D.map((r) => r.v).filter(Boolean))].sort((a, b) => vgl(b, a));\n    // Prüfung 633: nur Versionen mit mindestens 3 Meldungen - eine einzelne Meldung mit erfundener Nummer schiebt nichts ins Archiv\n    const anz = new Map(); D.forEach((r) => { if (r.v) anz.set(r.v, (anz.get(r.v) || 0) + 1); });\n    const fest = vers.filter((v) => anz.get(v) >= 3).slice(0, 2);\n    // 08.12.2026 (da_Chris86: #1166 fehlte unter Aktuell): eine frisch veröffentlichte Version mit noch weniger als 3 Meldungen gehört\n    // trotzdem zu Aktuell - alles, was neuer ist als die neueste Version mit 3 Meldungen (schiebt selbst nichts ins Archiv)\n    AKTUELL = new Set([...(fest.length ? vers.filter((v) => vgl(v, fest[0]) > 0) : []), ...fest]);\n    const fv = $('#fVer'), alt = fv.value;\n    fv.innerHTML = '<option value=\"\">alle Versionen<\/option>' + vers.map((v) => `<option value=\"${esc(v)}\">Version ${esc(v)}<\/option>`).join('');\n    fv.value = alt;\n    // ein aktiver Klick-Filter behält seine Bedingung (die Funktion), nur die Nummer ist neu\n    kpis(); liste(); konsolen(); fehler(); spiele(); programme(); versionen(); leistung();\n  }\n  document.addEventListener('click', (e) => {\n    const el = e.target.closest('[data-f],[data-mehr],[data-chip-weg],[data-archiv],#tabs button');\n    if (!el) return;\n    if (el.matches('#tabs button')) tab(el.dataset.t);\n    else if (el.dataset.archiv) { F.ans = ''; $('#fAns').value = ''; liste(); }\n    else if (el.dataset.chipWeg) { F.extra = null; liste(); }\n    else if (el.dataset.mehr) mehr(el);\n    else if (el.dataset.f) { e.preventDefault(); zeigeGefiltert(el.dataset.f); }\n  });\n  $('#suche').addEventListener('input', (e) => { F.suche = e.target.value.trim(); liste(); });\n  $('#fAns').addEventListener('change', (e) => { F.ans = e.target.value; liste(); });\n  $('#fErg').addEventListener('change', (e) => { F.erg = e.target.value; liste(); });\n  $('#fTyp').addEventListener('change', (e) => { F.typ = e.target.value; liste(); });\n  $('#fVer').addEventListener('change', (e) => { F.ver = e.target.value; liste(); });\n  $('#fSort').addEventListener('change', (e) => { F.sort = LISTE_SORT[e.target.value] ? e.target.value : 'neu'; liste(); });\n  // Sortier-Auswahl der Tabellen: nur den betroffenen Reiter neu zeichnen (offene \"alle anzeigen\" bleiben dort zu)\n  const BEREICHE = { konsolen: () => konsolen(), fehler: () => fehler(), spiele: () => spiele(), programme: () => programme(), versionen: () => versionen() };\n  document.addEventListener('change', (e) => {\n    const s = e.target;\n    if (!s.matches || !s.matches('select[data-sort]')) return;\n    SORT.set(s.dataset.sort, s.value);\n    const f = BEREICHE[s.dataset.bereich]; if (f) f();\n    const neu = document.querySelector(`select[data-sort=\"${s.dataset.sort}\"]`); if (neu) neu.focus();\n  });\n  window.addEventListener('hashchange', oeffneAnker);\n  lade();\n})();\n";
// >>> UEBERSICHT-GEBAUT
