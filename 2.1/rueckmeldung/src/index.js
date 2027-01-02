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
//   GET  /namen         NEU 1.8: Homebrew-Namensliste für PS5 Cleanup (täglich aus ProsperoStore und JobeesLair, siehe namenAktualisieren)
//   GET  /karte         NEU 1.8: Live-Kästchen der App (Neu in / Update / eine Live-Zeile, siehe karte und zahlenAktualisieren)
//   GET  /kompatibel    NEU 1.8: öffentliche Kompatibilitätsliste - nur Summen je Firmware und Modell (siehe kompatibel)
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
const MAX_PROTOKOLL = 400000; // Zeichen des freiwillig mitgeschickten, bereinigten Protokolls (bis 1.9: 120.000; F-080, 31.12.2026: 2.0 schickt es ganz, höchstens 380.000)
const MAX_TOKEN = 2048;
const MAX_KOERPER = 1310720; // Bytes für POST /senden und /direkt (400.000 Zeichen Protokoll, kodiert; bis 1.9: 393216)
const MAX_ROH = 400; // längster erlaubter Rohwert eines Link-Parameters
const MAX_ROH_LANG = 1600; // NEU 1.0.10: für e und uz (bis zu 16 Kürzel mit Anzahl)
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
  // stündlich (Cron in wrangler.toml); die Benachrichtigung an Home Assistant schickt nur der Lauf um 20 Uhr Berliner Zeit (tagesmeldung)
  async scheduled(event, env, ctx) {
    ctx.waitUntil(tagesmeldung(env || {}));
    ctx.waitUntil(namenAktualisieren(env || {})); // NEU 1.8: Namensliste, höchstens einmal am Tag neu
    ctx.waitUntil(zahlenAktualisieren(env || {})); // NEU 1.8: Zahlen für die Live-Zeile, höchstens einmal am Tag neu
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
  // NEU 1.8 (da_Chris86 09.12.2026: die blanke Adresse zeigte 404 - Muxi wollte nachsehen, wohin der QR-Code führt): zur Datenschutz-Seite
  if (pfad === '/' && lesen) return new Response(null, { status: 302, headers: { Location: '/datenschutz?l=' +
    (/^de/i.test(request.headers.get('accept-language') || '') ? 'de' : 'en'), ...sicherheitsHeader({}) } });
  if (pfad === '/senden' && methode === 'POST') return senden(request, env, ctx, url);
  if (pfad === '/uebersicht' && lesen) return uebersicht(request, env);
  if (pfad === '/anmelden' && methode === 'POST') return anmelden(request, env); // NEU 09.12.2026: eigene Anmeldeseite
  if (pfad === '/anmelden' && lesen) return htmlAntwort(anmeldeSeite('/uebersicht', false), 200, { bild: true });
  if (pfad === '/abmelden' && methode === 'POST') return abmelden();
  if (pfad === '/uebersicht.json' && lesen) return uebersichtDaten(request, env, url); // NEU 1.4
  if (pfad === '/export.json' && lesen) return exportJson(request, env);
  if (pfad === '/protokoll' && lesen) return protokollAnsehen(request, env, url); // NEU 1.0.10
  if (pfad === '/bereit' && lesen) return bereit(); // NEU 1.1
  if (pfad === '/karte' && lesen) return karte(env, url); // NEU 1.8: Live-Kästchen der Startseite und des Update-Fensters
  if (pfad === '/namen' && lesen) return namenAusgeben(env); // NEU 1.8: Namensliste
  if (pfad === '/kompatibel' && lesen && env.KOMPATIBEL === '1') return kompatibel(env, url, request); // NEU 1.8: Kompatibilitätsliste (E4) - erst nach Freigabe da_Chris86 (KOMPATIBEL = "1" in wrangler.toml)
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
  ps4tr: ['Liste der PS4-Trophäen', 'list of PS4 trophies'], // NEU 2.1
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
  'g-appzu': ['Bilder/Videos: PS5 Cleanup-App war nicht offen (kein Fehler)', 'pictures/videos: PS5 Cleanup app was not open (not an error)'], // NEU 1.9
  'g-spoffen': ['Spielstand: sein Spiel war offen (kein Fehler)', 'saved data: its game was open (not an error)'], // NEU 1.9 (#2018)
  'g-anders': ['bei Sony etwas anders als bekannt – bewusst in Ruhe gelassen', 'something at Sony differs from what we know – deliberately left alone'], // NEU 2.1 (E-0101-02); zählt nicht von selbst als "kein Fehler" – könnte auch eine Lücke bei uns sein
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
// NEU 1.0.10 (da_Chris86 10.11.2026 18:15): Sonys Titel-Liste (app: kern/kern_appdb.c), Programme der Fehler (kern_rm_programm) und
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

// NEU 30.12.2026 (#3494, "PS5 Cleanup 1.9.2"; da_Chris86: ja): der Quellcode ist offen, wer sich eine eigene Fassung baut, behält diese Adresse.
// Unsere Fassungen mit ihren Bau-Stempeln (bd). null = jeder Stempel gilt (Versionen vor 1.5: nicht mehr vollständig belegbar; 2.0: noch in Arbeit).
// Alles andere ist eine fremde Fassung: sie wird angenommen und in der Übersicht gekennzeichnet, zählt aber nirgends mit und meldet abends nichts.
// BEI JEDER VERÖFFENTLICHUNG den Stempel der Release-ELF eintragen - sonst schlägt "npm test" fehl (Test "neueste Version steht in FASSUNGEN").
export const FASSUNGEN = {
  '1.0': null, '1.0.1': null, '1.0.2': null, '1.0.3': null, '1.0.4': null, '1.0.5': null, '1.0.6': null, '1.0.6.1': null, '1.0.7': null, '1.0.8': null,
  '1.0.9': null, '1.0.10': null, '1.1': null, '1.1.1': null, '1.2': null, '1.3': null, '1.4': null,
  '1.5': ['2612031810', '2612051024', '2612051025'],
  '1.6': ['2612072136', '2612072137'],
  '1.7': ['2612090128', '2612090129'],
  '1.8': ['2612131557'],
  '1.9': ['2612231040', '2612231041'],
  '2.0': ['2612241943', '2612311219', '2612311220', '2612311221'],
  '2.1': null, // in Arbeit - bei der Veröffentlichung die Bau-Stempel eintragen
};
// Ohne Version oder Bau-Stempel (alte Links) und Test-Fassungen (b = t): nicht fremd. Dieselbe Regel im Browser: uebersicht/auswertung.js istFremd
export function istFremd(z) {
  if (!z || !z.v || !z.bd || z.b === 't') return false;
  const l = Object.prototype.hasOwnProperty.call(FASSUNGEN, z.v) ? FASSUNGEN[z.v] : [];
  return l !== null && !l.includes(String(z.bd));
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
// NEU 1.4 (23.11.2026, da_Chris86: "mehr Sprachen"): sl = Systemsprache der PS5 (kommt von der App), gl = Sprache des Geräts, auf dem die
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
  if (/^[0-9]{1,2}:[0-9]{2}:[0-9]{2}$/.test(kandidat)) return false; // F-080: Uhrzeit am Zeilenanfang - tausende Male je Protokoll, "new URL" kostete die meiste Zeit
  const ohneZone = kandidat.replace(/%.*$/, '');
  if (!/[0-9A-Fa-f]/.test(ohneZone) || (ohneZone.match(/:/g) || []).length < 2) return false;
  try {
    new URL(`http://[${ohneZone}]/`);
    return true;
  } catch (_) {
    return false;
  }
}

// F-080: E-Mail-Adressen in langen Texten. RE_EMAIL sucht an jeder Stelle nach Buchstaben aller Schriften (300 KB: 60 ms). Eine Adresse enthält
// nie ein Leerzeichen, also reicht es, nur die Wörter anzusehen, in denen ein @ steht - gleiches Ergebnis, 2 ms.
function ohneMail(x) {
  let p = x.indexOf('@');
  if (p < 0) return x;
  const teile = [];
  let ab = 0;
  while (p >= 0) {
    let v = p;
    while (v > ab && !/\s/.test(x[v - 1])) v--;
    let e = p + 1;
    while (e < x.length && !/\s/.test(x[e])) e++;
    teile.push(x.slice(ab, v), x.slice(v, e).replace(RE_EMAIL, ENTFERNT));
    ab = e;
    p = x.indexOf('@', e);
  }
  teile.push(x.slice(ab));
  return teile.join('');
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
  x = ohneMail(x).replace(RE_MAC, ENTFERNT).replace(RE_IPV6_KANDIDAT, (k) => (istIPv6(k) ? ENTFERNT : k)).replace(RE_IPV4, ENTFERNT)
    .replace(RE_SERIE, `$1$2${ENTFERNT}`).replace(RE_BENUTZER_ORDNER, '$1[Benutzer]');
  x = x.trim();
  return x.length ? x : null;
}

// F-080: die Spalte „protokoll“ fasst 120.000 Zeichen (CHECK der Tabelle), der Rest steht in „protokoll2“ (migration_20.sql). Gelesen werden immer beide.
const PROTOKOLL_SPALTE = 120000;
function protokollSpalten(p) {
  if (p === null || p.length <= PROTOKOLL_SPALTE) return { protokoll: p, protokoll2: null };
  const a = kuerzeEinheiten(p, PROTOKOLL_SPALTE);
  return { protokoll: a, protokoll2: p.slice(a.length) };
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
    mitProtokoll: false, // NEU 1.0.10 (da_Chris86 10.11.2026 18:15): erweiterte Fehlerdiagnose nur nach ausdrücklicher Zustimmung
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
  'n', 'g', 'f', 'p', 'ps', 'u', 'sb', 'mb', 't', 'ab', 'ok', 'fehler', 'fehler2', 'uz', 'db', 'hb', 'ek', 'hg', 'gr', 'bt', 'gl', 'sl', 'protokoll', 'protokoll2', 'formular_id'];
// Für Listen ohne das (große) Protokoll – nur ob eins da ist
const SPALTEN_LESEN = ['id', ...SPALTEN.filter((s) => s !== 'formular_id' && s !== 'protokoll' && s !== 'protokoll2'), '(protokoll IS NOT NULL) AS mit_protokoll', 'art', 'quelle'].join(', ');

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
    ...protokollSpalten(form.get('mit_protokoll') === '1' ? bereinigeProtokoll(form.get('protokoll')) : null),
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

  // 13.12.2026 (da_Chris86): keine Einzelmeldung mehr nach dem Speichern - 👎 kommen gesammelt einmal am Abend (tagesmeldung)

  return htmlAntwort(dankeSeite(daten.l, zeile.id), 200);
}

// ---------------------------------------------------------------------------
// NEU 1.1: GET /bereit und POST /direkt
// ---------------------------------------------------------------------------
// Die App sendet die Rückmeldung per Knopfdruck selbst (am Fernseher gibt es kein Turnstile); die Browser-Bedienung schickt sie vom
// Handy/PC aus. Schutz statt Turnstile: nur vollständige Gerätedaten im bekannten Format, Formular-Nummer im festen Format, höchstens
// DIREKT_TAGESLIMIT Meldungen pro UTC-Tag insgesamt (Zähler in D1 - ohne IP oder sonst etwas über den Absender).
const DIREKT_TAGESLIMIT = 1000; // bis 2.1.2027: 300 - am 1.1.2027 um 21:49 erreicht (F-121), da_Chris86 08:37 "Ja, bitte"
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
// NEU 1.8 (da_Chris86 09.12.2026: "wieso können wir das Kästchen nicht einfach so machen, dass es Live-Interaktionen zulässt?"):
// GET /karte?v=<eigene Version>&sp=<Sprache>[&upd=<angebotene Version>] - was die App in der linken Karte (und im Update-Fenster) zeigt.
// Mit upd: was diese Version bringt (art 'update'), sonst: was in v neu ist (art 'eigen'); dazu höchstens ein Hinweis für v (art 'hinweis').
// Sprache der Zeile, sonst Englisch, sonst Deutsch. Antwort klein und begrenzt (nur Text); 204 = nichts da (die App zeigt dann ihren
// eingebauten Text). Nichts über den Aufrufer wird gespeichert.
const KARTE_SPRACHEN = ['de', 'en', 'es', 'pt', 'fr', 'it', 'ar', 'ru', 'pl', 'tr'];   // 1.9: ar/ru/pl/tr (Prüfung 679 D-4)
function versionGleichOderNeuer(v, grenze) { return !istAelter(v, grenze); }
function karteText(x, max) { return typeof x === 'string' ? x.replace(/[\u0000-\u001f\u007f]/g, ' ').trim().slice(0, max) : ''; }
function karteTag() { return Math.floor(Date.now() / 86400000); }
// abgerundet, damit "Über ..." immer stimmt: ab 10.000 auf Tausender, ab 1.000 auf Hunderter, ab 100 auf Zehner
export function zahlRund(n) {
  const s = n >= 10000 ? 1000 : n >= 1000 ? 100 : n >= 100 ? 10 : 1;
  return Math.floor(n / s) * s;
}
export function zahlText(n, sp) {
  const t = sp === 'en' || sp === 'ar' ? ',' : sp === 'fr' || sp === 'ru' || sp === 'pl' ? ' ' : '.';   // 1.9: ar wie en, ru/pl mit Leerzeichen
  return String(zahlRund(n)).replace(/\B(?=(\d{3})+(?!\d))/g, t);
}
export function zahlenEinsetzen(text, zahlen, sp) {
  if (typeof text !== 'string' || !text) return null;
  if (!text.includes('{')) return text;
  let fehlt = false;
  const aus = text.replace(/\{(eintraege|downloads)\}/g, (_, k) => {
    const n = zahlen && Number.isInteger(zahlen[k]) && zahlen[k] > 0 ? zahlen[k] : null;
    if (n === null) { fehlt = true; return ''; }
    return zahlText(n, sp);
  });
  return fehlt || /[{}]/.test(aus) ? null : aus;
}
async function zahlenLesen(env) {
  try { return await env.DB.prepare('SELECT eintraege, downloads FROM zahlen WHERE id = 1').first(); } catch (_) { return null; }
}
async function karte(env, url) {
  const v = url.searchParams.get('v') || '', upd = url.searchParams.get('upd') || '', sp0 = url.searchParams.get('sp') || '';
  if (!RE_VERSION.test(v) || (upd && !RE_VERSION.test(upd))) return jsonAntwort({ fehler: 'version' }, 400);
  const sp = KARTE_SPRACHEN.includes(sp0) ? sp0 : 'en';
  const folge = [sp, 'en', 'de'].filter((x, i, a) => a.indexOf(x) === i);
  const kopf = { ...DIREKT_KOPF, 'Cache-Control': 'public, max-age=300' };
  if (!env.DB) return new Response(null, { status: 204, headers: kopf });
  const zeilen = (await env.DB.prepare('SELECT id, art, version, ab, bis, sprache, titel, punkte, text FROM karte WHERE aktiv = 1').all()).results || [];
  const waehle = (passt) => { for (const s of folge) { const z = zeilen.find((r) => r.sprache === s && passt(r)); if (z) return z; } return null; };
  const haupt = waehle((r) => r.art === (upd ? 'update' : 'eigen') && r.version === (upd || v));
  // NEU 1.8 (da_Chris86 13.12.2026: "kurz und knapp, ein paar Highlights"): mehrere Hinweise je Sprache wechseln täglich - genau einer wird
  // gezeigt. {eintraege} und {downloads} setzt der Worker aus der Tabelle zahlen ein (zahlenAktualisieren); fehlt eine Zahl, fällt der Satz weg.
  const hinweisPasst = (r) => r.art === 'hinweis' && (!r.ab || (RE_VERSION.test(r.ab) && versionGleichOderNeuer(v, r.ab))) && (!r.bis || (RE_VERSION.test(r.bis) && versionGleichOderNeuer(r.bis, v)));
  const zahlen = zeilen.some((r) => hinweisPasst(r) && /\{/.test(r.text || '')) ? await zahlenLesen(env) : null;
  let hinweis = null;
  for (const s of folge) {
    const kand = zeilen.filter((r) => r.sprache === s && hinweisPasst(r)).sort((a, b) => a.id - b.id)
      .map((r) => zahlenEinsetzen(r.text, zahlen, s)).filter(Boolean);
    if (kand.length) { hinweis = { text: kand[karteTag() % kand.length] }; break; }
  }
  if (!haupt && !hinweis) return new Response(null, { status: 204, headers: kopf });
  const aus = {};
  if (haupt) {
    let p = [];
    try { p = JSON.parse(haupt.punkte || '[]'); } catch (_) { p = []; }
    aus.titel = karteText(haupt.titel, 60);
    aus.punkte = (Array.isArray(p) ? p : []).map((x) => karteText(x, 200)).filter(Boolean).slice(0, 6);
    aus.sprache = haupt.sprache;
  }
  if (hinweis) aus.hinweis = karteText(hinweis.text, 300);
  return new Response(JSON.stringify(aus), { status: 200, headers: { ...kopf, 'Content-Type': 'application/json; charset=utf-8' } });
}
// ---------------------------------------------------------------------------
// NEU 1.8: Namensliste für Reste ohne Namen (da_Chris86 09.12.2026 21:11: "dass Cloudflare sich einmal am Tag die aktuelle Liste holt")
// ---------------------------------------------------------------------------
// Einmal am Tag (im stündlichen Zeitplan, sobald die gespeicherte Liste älter als NAMEN_ALTER_MS ist) holt der Worker die beiden offenen
// Homebrew-Kataloge und speichert daraus eine kleine Textliste in D1; PS5 Cleanup lädt sie mit GET /namen (schickt dabei nichts mit).
//   ProsperoStore (prosperostore.net/api/v1/, GPL-3.0-or-later): Spielnummer als eigene Angabe - hat Vorrang (Quelle P)
//   JobeesLair (JVK3R/JobeesLair-Homebrew index.json, GPL-3.0-or-later): Nummer nur aus dem Dateinamen abgelesen - nur eindeutig und nur,
//   wo der ProsperoStore die Nummer nicht kennt (Quelle J; die App nimmt J nie auf offiziellen Nummern)
// Keine Kataloge von Piraterie-Stores (Orbit Store, Overdrive) - Vorgabe da_Chris86 09.12.2026.
// Zeile: KENNUNG<TAB>P|J<TAB>Name[<TAB>Name2]  - zwei Namen, wenn sich zwei Programme eine Nummer teilen. Playden (FAKE78xxx) nie.
const NAMEN_QUELLE_P = 'https://prosperostore.net/api/v1/';
const NAMEN_QUELLE_J = 'https://raw.githubusercontent.com/JVK3R/JobeesLair-Homebrew/main/index.json';
const NAMEN_ALTER_MS = 20 * 3600 * 1000;
const NAMEN_MIN = 50; // weniger Einträge: Katalog vermutlich kaputt - die alte Liste bleibt
const NAMEN_MAX_ROH = 8 * 1024 * 1024;
const RE_KENNUNG = /^[A-Z]{4}\d{5}$/;
function namenSauber(s) {
  return typeof s === 'string' ? s.replace(/[\u0000-\u001f\u007f-\u009f\u2028\u2029]/g, ' ').replace(/\s+/g, ' ').trim().slice(0, 95).trim() : '';
}
function namenNorm(s) { return s.toLowerCase().replace(/[^a-z0-9\u0080-\uffff]/g, ''); }
function namenDazu(liste, roh) {
  const n = namenSauber(roh);
  if (!n || liste.length >= 2) return;
  const x = namenNorm(n);
  if (!x) return;
  if (liste.some((a) => { const y = namenNorm(a); return y && (x === y || x.includes(y) || y.includes(x)); })) return;
  liste.push(n);
}
async function namenKatalog(url) {
  const r = await fetch(url, { headers: { 'User-Agent': 'PS5-Cleanup-Rueckmeldung (Namensliste)', Accept: 'application/json' } });
  if (!r.ok) throw new Error('Antwort ' + r.status);
  const t = await r.text();
  if (t.length > NAMEN_MAX_ROH) throw new Error('zu groß');
  return JSON.parse(t);
}
// beide Kataloge -> Textliste (ohne Netz: testbar)
export function namenAusKatalogen(p, j) {
  const ps = new Map();
  for (const x of [...((p && p.apps) || []), ...((p && p.shared) || [])]) {
    const id = x && x.titleid;
    if (typeof id !== 'string' || !RE_KENNUNG.test(id) || id.startsWith('FAKE78')) continue;
    if (!ps.has(id)) ps.set(id, []);
    namenDazu(ps.get(id), x.name);
  }
  const jl = new Map();
  for (const x of (j && j.apps) || []) {
    const ids = new Set();
    for (const f of (x && x.files) || []) {
      const t = String((f && f.name) || '') + ' ' + String((f && f.url) || '').split('/').pop();
      for (const m of t.matchAll(/\b([A-Z]{4}\d{5})\b/g)) ids.add(m[1]);
    }
    if (ids.size !== 1) continue;
    const id = [...ids][0];
    if (ps.has(id) || id.startsWith('FAKE78')) continue;
    if (!jl.has(id)) jl.set(id, []);
    namenDazu(jl.get(id), x.name);
  }
  const zeilen = [];
  for (const [q, m] of [['P', ps], ['J', jl]]) for (const [id, n] of m) if (n.length) zeilen.push([id, q, ...n].join('\t'));
  zeilen.sort();
  return zeilen;
}
async function namenAktualisieren(env, jetzt = new Date()) {
  if (!env.DB) return;
  try {
    await env.DB.prepare('CREATE TABLE IF NOT EXISTS namensliste (id INTEGER PRIMARY KEY CHECK (id = 1), stand TEXT NOT NULL, anzahl INTEGER NOT NULL, text TEXT NOT NULL)').run();
    const alt = await env.DB.prepare('SELECT stand FROM namensliste WHERE id = 1').first();
    if (alt && jetzt.getTime() - Date.parse(alt.stand) < NAMEN_ALTER_MS) return;
    const [p, j] = await Promise.all([namenKatalog(NAMEN_QUELLE_P), namenKatalog(NAMEN_QUELLE_J).catch(() => null)]);
    const zeilen = namenAusKatalogen(p, j);
    if (zeilen.length < NAMEN_MIN) return;
    await env.DB.prepare('INSERT INTO namensliste (id, stand, anzahl, text) VALUES (1, ?, ?, ?) ON CONFLICT(id) DO UPDATE SET stand = excluded.stand, anzahl = excluded.anzahl, text = excluded.text')
      .bind(jetzt.toISOString(), zeilen.length, zeilen.join('\n') + '\n').run();
  } catch (_) {
    console.error('Namensliste: nicht aktualisiert'); // die alte Liste bleibt
  }
}
// NEU 1.8 (da_Chris86 13.12.2026): Zahlen für die Live-Zeile des Kästchens, einmal am Tag. eintraege = gelöschte Einträge laut
// Rückmeldungen echter Löschläufe, die ganz geklappt haben (ohne PS4-Schutz) - wirklich gelöscht wurde mehr, darum "Über". downloads = Summe der Downloads aller Release-Dateien auf GitHub (öffentliche Zahl). Ist GitHub nicht
// erreichbar, bleibt die alte Download-Zahl und der Worker versucht es zur nächsten Stunde wieder.
const ZAHLEN_GITHUB = 'https://api.github.com/repos/xXBneutzerNameXx/PS5-Cleanup/releases?per_page=100';
const ZAHLEN_ALTER_MS = 20 * 3600 * 1000;
async function githubDownloads() {
  const r = await fetch(ZAHLEN_GITHUB, { headers: { 'User-Agent': 'PS5-Cleanup-Rueckmeldung (Zahlen)', Accept: 'application/vnd.github+json' } });
  if (!r.ok) return null;
  const d = await r.json();
  if (!Array.isArray(d)) return null;
  let n = 0;
  for (const rel of d) for (const a of (rel && Array.isArray(rel.assets) ? rel.assets : [])) if (a && Number.isInteger(a.download_count) && a.download_count > 0) n += a.download_count;
  return n > 0 ? n : null;
}
export async function zahlenAktualisieren(env, jetzt = new Date()) {
  if (!env.DB) return;
  try {
    await env.DB.prepare('CREATE TABLE IF NOT EXISTS zahlen (id INTEGER PRIMARY KEY CHECK (id = 1), stand TEXT NOT NULL, eintraege INTEGER NOT NULL, downloads INTEGER)').run();
    const alt = await env.DB.prepare('SELECT stand, downloads FROM zahlen WHERE id = 1').first();
    if (alt && jetzt.getTime() - Date.parse(alt.stand) < ZAHLEN_ALTER_MS) return;
    // Prüfung 671 P3: unverändert gebliebene Einträge schickt die App nicht mit - darum nur Läufe, die laut App ganz geklappt haben (ok = 1 heißt:
    // keine Fehler, nichts teilweise, nichts unverändert, nicht abgebrochen; app/app.c rm_geloescht) - eine sichere Untergrenze
    const e = await env.DB.prepare("SELECT COALESCE(SUM(MAX(0, COALESCE(g, 0) - COALESCE(ps, 0))), 0) AS n FROM meldungen " +
      "WHERE s = 2 AND b = 'r' AND ok = 1 AND COALESCE(ab, 0) = 0").first();
    let dl = null;
    try { dl = await githubDownloads(); } catch (_) { dl = null; }
    const stand = dl === null ? new Date(0).toISOString() : jetzt.toISOString();   // ohne GitHub-Zahl: nächste Stunde neuer Versuch
    await env.DB.prepare('INSERT INTO zahlen (id, stand, eintraege, downloads) VALUES (1, ?, ?, ?) ON CONFLICT(id) DO UPDATE SET stand = excluded.stand, eintraege = excluded.eintraege, downloads = excluded.downloads')
      .bind(stand, Number(e && e.n) || 0, dl ?? (alt ? alt.downloads : null)).run();
  } catch (_) {
    console.error('Zahlen: nicht aktualisiert'); // die alten Zahlen bleiben
  }
}
async function namenAusgeben(env) {
  const kopf = { ...DIREKT_KOPF, 'Content-Type': 'text/plain; charset=utf-8', 'Cache-Control': 'public, max-age=3600' };
  let z = null;
  try { z = env.DB ? await env.DB.prepare('SELECT stand, text FROM namensliste WHERE id = 1').first() : null; } catch (_) { z = null; }
  if (!z) return new Response(null, { status: 204, headers: kopf });
  return new Response(z.text, { status: 200, headers: { ...kopf, 'X-Stand': z.stand } });
}
// ---------------------------------------------------------------------------
// NEU 1.8 (Arbeitsplan E4): öffentliche Kompatibilitätsliste - nur Summen aus den Rückmeldungen
// ---------------------------------------------------------------------------
// Gezählt werden abgeschlossene Bereinigungen (s = 2) der normalen Fassung (b = 'r'), je Firmware und Modellreihe (die Ziffer nach "CFI-").
// Keine Texte, keine Protokolle, keine einzelnen Meldungen - nur Anzahlen. "Ohne Fehler" = laut PS5 Cleanup hat alles geklappt (ok = 1).
// Einstiege: was PS5 Cleanup auf der Konsole gefunden hat (Liste jb) - nicht unbedingt der, mit dem der Jailbreak gestartet wurde.
const KOMPAT_REIHEN = { 1: 'PS5', 2: 'PS5 Slim', 7: 'PS5 Pro' };
const RE_FW = /^\d{1,2}\.\d{2}$/;
function fwZahl(fw) { const [a, b] = fw.split('.').map(Number); return a * 100 + b; }
async function kompatibel(env, url, request) {
  const l = url.searchParams.get('l') ? spracheAus(url.searchParams.get('l')) : (/^de/i.test(request.headers.get('accept-language') || '') ? 'de' : 'en');
  const de = l === 'de';
  if (!env.DB) return htmlAntwort(fehlerSeite(l, '503', de ? 'Gerade nicht verfügbar.' : 'Not available right now.'), 503);
  const rohe = (await env.DB.prepare(
    "SELECT fw, substr(m, 5, 1) AS reihe, count(*) AS n, sum(COALESCE(ok, 0) = 1 OR einordnung LIKE 'kein_fehler|%') AS gut FROM meldungen " +   // 12.12.2026 (da_Chris86): als „kein Fehler“ eingeordnet zählt nicht als Fehler
    "WHERE s = 2 AND b = 'r' AND fw IS NOT NULL AND m LIKE 'CFI-%' GROUP BY fw, reihe").all()).results || [];
  const einst = (await env.DB.prepare(
    "SELECT fw, jb FROM meldungen WHERE s = 2 AND b = 'r' AND fw IS NOT NULL AND jb IS NOT NULL AND jb <> ''").all()).results || [];
  const tab = new Map(); let summe = 0, summeGut = 0;
  for (const r of rohe) {
    if (!RE_FW.test(r.fw || '') || !KOMPAT_REIHEN[r.reihe]) continue;
    if (!tab.has(r.fw)) tab.set(r.fw, {});
    const z = tab.get(r.fw)[r.reihe] || { n: 0, gut: 0 };
    z.n += r.n; z.gut += r.gut; tab.get(r.fw)[r.reihe] = z; summe += r.n; summeGut += r.gut;
  }
  const je = new Map();
  for (const r of einst) {
    if (!RE_FW.test(r.fw || '')) continue;
    if (!je.has(r.fw)) je.set(r.fw, new Map());
    for (const e of String(r.jb).split(',')) if (JB[e] && e !== 'browser') je.get(r.fw).set(e, (je.get(r.fw).get(e) || 0) + 1);   // Browserspeicher ist kein Einstieg
  }
  const fws = [...tab.keys()].sort((a, b) => fwZahl(b) - fwZahl(a));
  const zelle = (z) => (z ? `<td><strong>${z.gut}</strong> / ${z.n}</td>` : '<td class="klein">–</td>');
  const zeilen = fws.map((fw) => {
    const t = tab.get(fw), alle = Object.values(t).reduce((a, z) => ({ n: a.n + z.n, gut: a.gut + z.gut }), { n: 0, gut: 0 });
    return `<tr><th>${esc(fw)}</th>${zelle(t[1])}${zelle(t[2])}${zelle(t[7])}${zelle(alle)}</tr>`;
  }).join('');
  const einZeilen = fws.filter((fw) => je.has(fw) && je.get(fw).size > 0).map((fw) => {
    const m = [...je.get(fw).entries()].sort((a, b) => b[1] - a[1]);
    return `<tr><th>${esc(fw)}</th><td>${m.map(([e, n]) => `${esc(JB[e][de ? 0 : 1])} <span class="klein">${n}</span>`).join(' · ')}</td></tr>`;
  }).join('');
  const heute = new Date().toISOString().slice(0, 10), stand = de ? heute.split('-').reverse().join('.') : heute;
  const andere = de ? 'en' : 'de';
  const inhalt = `
<h1>${de ? 'PS5 Cleanup – auf welchen Konsolen es läuft' : 'PS5 Cleanup – which consoles it runs on'}</h1>
<section class="karte">
<p style="margin-top:0">${de
    ? 'Aus den freiwilligen Rückmeldungen von PS5 Cleanup – nur Summen, keine Texte, keine Protokolle, keine einzelnen Meldungen. Gezählt werden abgeschlossene Bereinigungen der normalen Fassung.'
    : 'From the voluntary feedback of PS5 Cleanup – totals only, no texts, no logs, no single reports. Counted are finished cleanups of the regular version.'}</p>
<p>${de ? 'Je Feld: <strong>ohne Fehler</strong> / gemeldet. „Ohne Fehler“ heißt: laut PS5 Cleanup hat alles geklappt.' : 'Each cell: <strong>without errors</strong> / reported. “Without errors” means: according to PS5 Cleanup everything worked.'}</p>
<p class="klein" style="margin-bottom:0">${de ? 'Stand' : 'As of'} ${stand} · ${de ? 'zusammen' : 'total'} <strong>${summeGut}</strong> / ${summe} · <a href="/kompatibel?l=${andere}">${de ? 'English' : 'Deutsch'}</a></p>
</section>
<section class="karte">
<h2>${de ? 'Firmware und Modell' : 'Firmware and model'}</h2>
<table class="werte kompat"><tr><th>Firmware</th><th>PS5</th><th>PS5 Slim</th><th>PS5 Pro</th><th>${de ? 'zusammen' : 'total'}</th></tr>${zeilen}</table>
</section>
<section class="karte">
<h2>${de ? 'Gefundene Jailbreak-Einstiege je Firmware' : 'Jailbreak entry points found per firmware'}</h2>
<p class="klein" style="margin-top:0">${de ? 'Was PS5 Cleanup auf der Konsole gefunden hat (Anzahl der Rückmeldungen) – nicht unbedingt der Einstieg, mit dem der Jailbreak gestartet wurde.' : 'What PS5 Cleanup found on the console (number of reports) – not necessarily the entry point the jailbreak was started with.'}</p>
<table class="werte kompat">${einZeilen}</table>
</section>
<p class="klein">${de ? 'PS5 Cleanup ist ein inoffizielles Community-Projekt ohne Verbindung zu Sony.' : 'PS5 Cleanup is an unofficial community project, not affiliated with Sony.'} · <a href="${RELEASES_SEITE}" rel="noreferrer noopener">GitHub</a> · <a href="/datenschutz?l=${l}">${de ? 'Datenschutz' : 'Privacy'}</a></p>`;
  const antwort = htmlAntwort(grundgeruest(l, de ? 'PS5 Cleanup – Kompatibilität' : 'PS5 Cleanup – compatibility', inhalt), 200);
  antwort.headers.set('Cache-Control', 'public, max-age=3600'); // nur Summen - eine Stunde zwischenspeichern ist in Ordnung
  return antwort;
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
  // F-075 (30.12.2026): 2.0 schickt nach Sichern und Zurückholen art=sichern bzw. zurueck. Die Spalte art der Datenbank lässt nur auswahl und
  // komplett zu - das Speichern schlug fehl und die Rückmeldung wäre verloren gewesen. Bis die Datenbank es kennt, bleibt die Art leer
  const bereinigung = ['komplett', 'auswahl'].includes(form.get('art')) ? form.get('art') : null;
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
    ...protokollSpalten(form.get('mit_protokoll') === '1' ? bereinigeProtokoll(form.get('protokoll')) : null),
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

// 13.12.2026 (da_Chris86: "Ich möchte nur noch über eine negative Bewertung benachrichtigt werden und nicht mehr stündlich, sondern
// täglich ... 20 Uhr"): bis dahin kam jede Rückmeldung einzeln (👍 mit Tageslimit, darüber stündlich gesammelt). Jetzt: einmal am Tag um
// 20 Uhr Berliner Zeit (stündlicher Cron, nur der Lauf in dieser Stunde sendet) eine Meldung mit allen 👎 seit der letzten Meldung -
// ohne Test-Fassung (eigene Tests) und ohne die als "kein Fehler" eingeordneten. Keine 👎 → keine Meldung. 👍 werden nie gemeldet.
// Zeitpunkt der letzten Meldung: Zeile "tagesmeldung" in benachrichtigungen (anzahl = Unix-Sekunden) - wird VOR dem Senden gesetzt,
// damit nichts doppelt kommt; scheitert das Senden, ist diese eine Meldung verloren (die Rückmeldungen selbst nicht, siehe Übersicht).
const MELDE_STUNDE = 20;
const MELDE_SCHLUESSEL = 'tagesmeldung';
const MELDE_HOECHSTENS = 5; // so viele 👎 einzeln in der Meldung, der Rest als Anzahl
const STUNDE_BERLIN = new Intl.DateTimeFormat('de-DE', { timeZone: 'Europe/Berlin', hour: '2-digit', hourCycle: 'h23' });
function tagesNachricht(origin, zeilen) {
  const teile = zeilen.slice(0, MELDE_HOECHSTENS).map((z) => {
    let t = `#${z.id} ${z.m || 'Modell unbekannt'} · FW ${z.fw || 'unbekannt'} · ${z.v || 'Version unbekannt'}`;
    if (z.text) t += ` „${kuerzeZeichen(String(z.text).replace(/\s+/g, ' '), 80)}“`;
    return t;
  });
  if (zeilen.length > MELDE_HOECHSTENS) teile.push(`und ${zeilen.length - MELDE_HOECHSTENS} weitere`);
  return {
    titel: `PS5 Cleanup: ${zeilen.length} × 👎 seit gestern 20 Uhr`,
    text: teile.join(' | '),
    link: `${origin}/uebersicht`,
  };
}
export async function tagesmeldung(env, jetzt = new Date()) {
  try {
    const ziel = env.HA_WEBHOOK_URL;
    if (!env.DB || typeof ziel !== 'string' || !/^https:\/\/[^\s]+$/i.test(ziel)) return;
    if (Number(STUNDE_BERLIN.formatToParts(jetzt).find((t) => t.type === 'hour').value) !== MELDE_STUNDE) return; // de-DE schreibt sonst "20 Uhr"
    const jetztS = Math.floor(jetzt.getTime() / 1000);
    const alt = await env.DB.prepare('SELECT anzahl FROM benachrichtigungen WHERE tag = ?').bind(MELDE_SCHLUESSEL).first();
    const seitS = alt && alt.anzahl > 0 ? alt.anzahl : jetztS - 86400;
    if (jetztS - seitS < 3 * 3600) return; // in dieser Stunde schon gemeldet
    // Prüfung 676: obere Grenze 2 Minuten vor dem Lauf - eine Meldung, deren Zeit vor dem Lauf gebildet, aber erst danach gespeichert
    // wurde, kommt so morgen statt nie, und keine kommt doppelt (die nächste Meldung beginnt genau an dieser Grenze)
    const grenzeS = jetztS - 120;
    const gesetzt = await env.DB.prepare(
      'INSERT INTO benachrichtigungen (tag, anzahl) VALUES (?, ?) ON CONFLICT (tag) DO UPDATE SET anzahl = excluded.anzahl WHERE anzahl = ? RETURNING anzahl'
    )
      .bind(MELDE_SCHLUESSEL, grenzeS, alt ? alt.anzahl : -1)
      .first();
    if (!gesetzt) return; // ein gleichzeitiger Lauf war schneller
    const iso = (s) => new Date(s * 1000).toISOString().replace(/\.\d{3}Z$/, 'Z');
    const seit = iso(seitS), bis = iso(grenzeS);
    const erg = await env.DB.prepare(
      "SELECT id, m, fw, v, b, bd, text FROM meldungen WHERE wertung = 'problem' AND (b IS NULL OR b <> 't') AND zeit >= ? AND zeit < ? " +
        "AND (einordnung IS NULL OR einordnung NOT LIKE 'kein_fehler%') ORDER BY id"
    )
      .bind(seit, bis)
      .all();
    const zeilen = ((erg && erg.results) || []).filter((z) => !istFremd(z));   // 30.12.2026: fremde Fassungen melden nichts
    if (!zeilen.length) return;
    const origin = typeof env.OEFFENTLICHE_ADRESSE === 'string' && /^https:\/\/[^\s/]+$/i.test(env.OEFFENTLICHE_ADRESSE)
      ? env.OEFFENTLICHE_ADRESSE : 'https://feedback.ps5cleanup.workers.dev';
    let ok = false;
    try {
      const r = await fetch(ziel, {
        method: 'POST',
        headers: { 'content-type': 'application/json' },
        body: JSON.stringify(tagesNachricht(origin, zeilen)),
        signal: AbortSignal.timeout(10000),
      });
      ok = !!r && r.ok;
    } catch (_) {
      ok = false;
    }
    // Prüfung 676: Webhook gescheitert - Merker zurück, dann kommen dieselben 👎 morgen um 20 Uhr (statt verloren)
    if (!ok) await env.DB.prepare('UPDATE benachrichtigungen SET anzahl = ? WHERE tag = ? AND anzahl = ?').bind(seitS, MELDE_SCHLUESSEL, grenzeS).run();
  } catch (_) {
    // still: nichts loggen (keine Daten ins Log)
  }
}

// ---------------------------------------------------------------------------
// GET /uebersicht und GET /export.json (Basic Auth)
// ---------------------------------------------------------------------------

// NEU 09.12.2026 (da_Chris86: "ich möchte eine richtige Anmeldeseite"): statt der grauen Abfrage des Browsers (Basic Auth,
// WWW-Authenticate) eine eigene Anmeldeseite. Nach der Anmeldung ein Cookie für 30 Tage, unterschrieben mit einem Schlüssel aus dem
// Passwort - ändert sich das Passwort, gilt keine alte Anmeldung mehr. Basic Auth geht weiter (Werkzeuge, Tests), die Browser-Abfrage
// kommt aber nie mehr. Nach der Anmeldung geht es zurück zur aufgerufenen Seite (nur eigene, feste Wege).
const ANMELDE_COOKIE = '__Host-ps5c_uebersicht';
const ANMELDE_TAGE = 30;
const ANMELDE_ZIELE = /^\/(?:uebersicht|protokoll\?id=[0-9]{1,12}|export\.json)$/;
function zielAus(roh) {
  return typeof roh === 'string' && ANMELDE_ZIELE.test(roh) ? roh : '/uebersicht';
}
function nichtAngemeldet(request) {
  let ziel = '/uebersicht';
  try {
    const u = new URL(request.url);
    ziel = zielAus(u.pathname + u.search);
  } catch (_) {
    ziel = '/uebersicht';
  }
  return htmlAntwort(anmeldeSeite(ziel, false), 401, { bild: true });
}
function b64url(bytes) {
  return btoa(String.fromCharCode(...bytes)).replace(/[+/=]/g, (z) => ({ '+': '-', '/': '_', '=': '' })[z]);
}
async function anmeldeZeichen(passwort, bis) {
  const kodierer = new TextEncoder();
  const roh = await crypto.subtle.digest('SHA-256', kodierer.encode('ps5c-anmeldung|' + passwort));
  const schluessel = await crypto.subtle.importKey('raw', roh, { name: 'HMAC', hash: 'SHA-256' }, false, ['sign']);
  const sig = await crypto.subtle.sign('HMAC', schluessel, kodierer.encode('uebersicht|' + bis));
  return `v1.${bis}.${b64url(new Uint8Array(sig))}`;
}
function cookieWert(request, name) {
  const kopf = request.headers.get('cookie') || '';
  for (const teil of kopf.split(';')) {
    const i = teil.indexOf('=');
    if (i > 0 && teil.slice(0, i).trim() === name) return teil.slice(i + 1).trim();
  }
  return '';
}
async function anmeldungGueltig(request, soll) {
  const wert = cookieWert(request, ANMELDE_COOKIE);
  const m = /^v1\.([0-9]{13})\.[A-Za-z0-9_-]{43}$/.exec(wert);
  if (!m) return false;
  const bis = Number(m[1]);
  if (!(bis > Date.now()) || bis > Date.now() + (ANMELDE_TAGE + 1) * 86400000) return false;
  return zeitkonstantGleich(wert, await anmeldeZeichen(soll, m[1]));
}
async function anmelden(request, env) {
  const soll = env.UEBERSICHT_PASSWORT;
  let form = null;
  try {
    const roh = await request.text();
    if (roh.length <= 4096) form = new URLSearchParams(roh);
  } catch (_) {
    form = null;
  }
  const ziel = zielAus(form ? form.get('ziel') : '');
  const pw = form ? form.get('passwort') || '' : '';
  const ok = typeof soll === 'string' && soll.length > 0 && (await zeitkonstantGleich(pw, soll));
  if (!ok) {
    await new Promise((fertig) => setTimeout(fertig, 800)); // bremst das Durchprobieren (Wartezeit, keine Rechenzeit)
    return htmlAntwort(anmeldeSeite(ziel, true), 401, { bild: true });
  }
  const bis = String(Date.now() + ANMELDE_TAGE * 86400000);
  return new Response(null, {
    status: 303,
    headers: {
      ...sicherheitsHeader({}),
      Location: ziel,
      'Set-Cookie': `${ANMELDE_COOKIE}=${await anmeldeZeichen(soll, bis)}; Max-Age=${ANMELDE_TAGE * 86400}; Path=/; Secure; HttpOnly; SameSite=Lax`,
    },
  });
}
function abmelden() {
  return new Response(null, {
    status: 303,
    headers: { ...sicherheitsHeader({}), Location: '/uebersicht', 'Set-Cookie': `${ANMELDE_COOKIE}=; Max-Age=0; Path=/; Secure; HttpOnly; SameSite=Lax` },
  });
}
function anmeldeSeite(ziel, fehler) {
  return `<!DOCTYPE html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="robots" content="noindex, nofollow">
<title>PS5 Cleanup – Anmelden</title>
<style>
*{box-sizing:border-box}
html,body{margin:0;min-height:100%;background:#081024;color:#eaf1ff;font:15px/1.45 Inter,-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,system-ui,sans-serif}
body{display:flex;align-items:center;justify-content:center;min-height:100vh;padding:24px;background:radial-gradient(1200px 600px at 50% -10%,#14306a 0%,#081024 60%)}
main{width:100%;max-width:400px;background:#0f1c38;border:1px solid #1f3360;border-radius:22px;padding:28px 28px 24px;box-shadow:0 20px 60px rgba(0,0,0,.45)}
.marke{display:flex;align-items:center;gap:14px}
.marke img{width:60px;height:60px;border-radius:16px;display:block}
.wort{font-size:22px;font-weight:800;letter-spacing:.04em}.wort span{color:#38bdf8}
.sub{color:#93a3c3;font-size:13px;margin-top:3px}
h1{font-size:18px;margin:26px 0 14px;font-weight:700}
label{display:block;font-size:13px;font-weight:600;color:#93a3c3;margin-bottom:6px}
input[type=password]{width:100%;height:48px;border-radius:12px;border:1px solid #1f3360;background:#0b1630;color:#eaf1ff;font:inherit;font-size:16px;padding:0 14px;outline:none}
input[type=password]:focus{border-color:#38bdf8;box-shadow:0 0 0 3px rgba(56,189,248,.25)}
button{margin-top:16px;width:100%;height:48px;border:0;border-radius:12px;background:#38bdf8;color:#04121f;font:inherit;font-size:16px;font-weight:700;cursor:pointer}
button:hover{background:#7dd3fc}button:focus-visible{outline:3px solid #7dd3fc;outline-offset:2px}
.fehler{background:#2b1a0c;border:1px solid #5c3614;color:#fdba74;border-radius:12px;padding:10px 12px;font-size:14px;margin:0 0 14px}
.klein{color:#7182a5;font-size:12.5px;margin:16px 0 0;text-align:center}
</style>
</head>
<body>
<main>
<div class="marke"><img src="${UEBERSICHT_LOGO}" alt="PS5 Cleanup Logo" width="60" height="60"><div><div class="wort">PS5 <span>CLEANUP</span></div><div class="sub">Übersicht der Rückmeldungen</div></div></div>
<h1>Anmelden</h1>
${fehler ? '<p class="fehler" role="alert">Das Passwort stimmt nicht.</p>' : ''}
<form method="post" action="/anmelden">
<input type="text" name="benutzer" value="PS5 Cleanup Übersicht" autocomplete="username" style="display:none" tabindex="-1" aria-hidden="true">
<input type="hidden" name="ziel" value="${esc(ziel)}">
<label for="pw">Passwort</label>
<input id="pw" name="passwort" type="password" autocomplete="current-password" required autofocus>
<button type="submit">Anmelden</button>
</form>
<p class="klein">Du bleibst ${ANMELDE_TAGE} Tage angemeldet – Abmelden oben in der Übersicht.</p>
</main>
</body>
</html>`;
}

// NEU 1.4: Die Übersicht ist eine Seite, die ihre Daten selbst lädt (/uebersicht.json) und im Browser auswertet
// (Konsolen, Spiele, Programme, Fehler, Leistung - auch aus den Protokollen). Der Worker reicht nur durch:
// kostenloser Plan, 10 ms CPU je Aufruf. Quelle der Seite: uebersicht/*.js, *.css - eingebaut mit "npm run seite".
async function uebersicht(request, env) {
  if (!(await istAngemeldet(request, env))) return nichtAngemeldet(request);
  if (!env.DB) return htmlAntwort(fehlerSeite('de', 'Nicht eingerichtet', 'Die Datenbank (D1-Bindung „DB“) fehlt.'), 503);
  const nonce = erzeugeZufall();
  return htmlAntwort(uebersichtSeite(nonce, env), 200, { nonce, skript: true });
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
// Protokolle: D1 wandelt jedes einzeln in JSON um (je Wert höchstens ~800 KB, unter 2 MB), der Worker hängt die fertigen Texte nur
// aneinander - JSON.stringify von 10 × 120.000 Sonderzeichen hätte hier ~8 ms gekostet. Je Stück 5 Protokolle (bei 120.000 Zeichen schlimmster Fall
// ~2 ms; längere sind sehr selten); die Seite holt dafür 4 Stücke gleichzeitig.
const UEB_PROT_SQL =
  "SELECT id, json_object('id', id, 'p', protokoll || COALESCE(protokoll2, '')) AS zeile FROM meldungen WHERE id > ? AND protokoll IS NOT NULL " +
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
  if (!(await istAngemeldet(request, env))) return nichtAngemeldet(request);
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
  'art = Art der Bereinigung (auswahl selbst ausgewählt, komplett alles bereinigen; ab 1.1; leer nach Sichern und Zurückholen ab 2.0), quelle = direkt gesendet (ps5 aus der App, browser aus der Browser-Bedienung; ab 1.1), ' +
  'hg Programme im Hintergrund (ab 1.3), gr Grund bei 👎 (ab 1.3), bt Bedienung (a App mit eigener Kachel, e ELF-Oberfläche, w nur Browser; ab 1.4), ' +
  'gl Sprache des Geräts, auf dem die Seite geöffnet wurde (nur Sprachkürzel, ab 23.11.2026), sl Systemsprache der PS5 (ab 1.4).';

// NEU 1.0.10: ein mitgeschicktes Protokoll als reiner Text (gleiche Anmeldung wie die Übersicht)
async function protokollAnsehen(request, env, url) {
  if (!(await istAngemeldet(request, env))) return nichtAngemeldet(request);
  if (!env.DB) return htmlAntwort(fehlerSeite('de', 'Nicht eingerichtet', 'Die Datenbank (D1-Bindung „DB“) fehlt.'), 503);
  const id = Number(url.searchParams.get('id'));
  if (!Number.isInteger(id) || id < 1) return htmlAntwort(fehlerSeite('de', '404', T.de.nichtGefunden), 404);
  const z = await env.DB.prepare("SELECT protokoll || COALESCE(protokoll2, '') AS protokoll FROM meldungen WHERE id = ?").bind(id).first();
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
  if (!(await istAngemeldet(request, env))) return nichtAngemeldet(request);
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
  if (await anmeldungGueltig(request, soll)) return true; // NEU 09.12.2026: Anmeldeseite (Cookie)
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
    teile.push('img-src data:');   // NEU 09.12.2026: Logo der Übersicht (eingebettet, keine fremde Adresse)
  } else if (opt.bild) {
    teile.push('img-src data:');   // NEU 09.12.2026: Logo der Anmeldeseite (eingebettet, ohne Skript)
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
    bt: { a: 'App mit eigener Kachel', e: 'ELF-Oberfläche', w: 'nur Browser' },
    dd: (x, m) => kopplungText(x, m, 0),
    bau: (x) => `${x.slice(4, 6)}.${x.slice(2, 4)}.${x.slice(0, 2)} ${x.slice(6, 8)}:${x.slice(8, 10)}`,
    jbLeer: 'keine angegeben',
    ok: { 1: 'alles geklappt', 0: 'nicht alles geklappt' },
    okSim: { 1: 'Simulation ohne Fehler (nichts gelöscht)', 0: 'Simulation mit Fehlern (nichts gelöscht)' }, // NEU 1.2 (da_Chris86 18.11.2026): Test-Fassung löscht nie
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
  // NEU 1.0.10 (da_Chris86 10.11.2026 18:15): Sonys Titel-Liste, Programme der Fehler, was geklappt hat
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
table.kompat th{width:auto;white-space:nowrap}table.kompat tr:first-child th{color:var(--text)}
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
<p>Diese Seite sammelt Rückmeldungen zum Programm PS5 Cleanup. Es gibt zwei Wege: Hat die PS5 Internet, schickt PS5 Cleanup die Rückmeldung direkt, sobald du in der App das Senden bestätigst. Ohne Internet zeigt die PS5 einen QR-Code mit einem Link – dann wird erst etwas gespeichert, wenn du auf deinem Handy auf „Senden“ tippst. Ohne dein „Senden“ wird nie etwas gespeichert.</p>
<h2>Was gespeichert wird</h2>
<ul>
<li>die Angaben aus dem Link, so wie sie auf der Seite angezeigt werden: Programmversion, Fassung, Bau-Stempel, Zeitpunkt in der App, Modellnummer und Firmware der PS5, Laufwerks-Kopplung, eingerichtete Jailbreak-Einstiege, vorhandene Speicherorte, ShadowMount-Zustand, Anzahl der Einträge je Bereich, die Zahlen aus dem Ergebnis (gefunden, ausgewählt, Fehler usw.), die Fehler als Kürzel mit Fehlercode bzw. Grund und Anzahl (bis zu 16 verschiedene) und die nicht geprüften Ordner als Bereich, Grund und Anzahl (ohne Pfade), dazu die Namen der nachgeladenen Programme, die gerade liefen (zum Beispiel nanodns oder pldmgr – nur Programmnamen, keine Pfade)</li>
<li>bei 👎 auf Wunsch ein Tipp, was nicht geklappt hat (feste Auswahl)</li>
<li>das Protokoll von PS5 Cleanup: beim direkten Senden aus der App immer (die App zeigt das vor dem Senden an), beim QR-Code nur, wenn du den Haken „Erweiterte Fehlerdiagnose“ setzt (freiwillig, zuerst aus – du siehst es dann vor dem Senden vollständig). Es wird vorher bereinigt – IP-Adressen, E-Mail-Adressen, MAC-Adressen, Benutzer-Nummern und die Konsolen-ID werden entfernt. Darin stehen aber Namen von Spielen und Apps und Ordnerpfade deiner Konsole.</li>
<li>deine Wertung 👍 oder 👎 und dein Text, falls du einen schreibst. Im Text werden IP-Adressen, E-Mail-Adressen, MAC-Adressen, Telefonnummern und lange Ziffernfolgen vor dem Speichern automatisch durch „[entfernt]“ ersetzt.</li>
<li>die Uhrzeit des Absendens (UTC), eine laufende Meldungs-Nummer und eine zufällige Formular-Nummer, die doppeltes Absenden verhindert</li>
<li>die Sprache der Seite, die eingestellte Sprache deines Geräts (nur das Sprachkürzel wie „fr“, ohne Land) und ab PS5 Cleanup 1.4 die Systemsprache der PS5 – damit wir sehen, in welche Sprachen PS5 Cleanup übersetzt werden sollte</li>
</ul>
<h2>Was nicht gespeichert wird</h2>
<p>Keine IP-Adresse, kein Browser- oder Handy-Typ, kein Land, keine Cookies, keine Dateien, kein Konto. Namen von Spielen und Apps nur im Protokoll (siehe oben).</p>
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
<p>This page collects feedback about the program PS5 Cleanup. There are two ways: if the PS5 has internet, PS5 Cleanup sends the feedback directly as soon as you confirm sending in the app. Without internet the PS5 shows a QR code with a link – then nothing is stored until you tap “Send” on your phone. Nothing is ever stored without your “Send”.</p>
<h2>What is stored</h2>
<ul>
<li>the information from the link, exactly as shown on the page: program version, build, build stamp, point in time in the app, model number and firmware of the PS5, drive pairing, jailbreak entry points set up, storage locations present, ShadowMount state, number of entries per area, the result numbers (found, selected, errors etc.), the errors as short codes with error code or reason and count (up to 16 different ones) and the folders not checked as area, reason and count (no paths), plus the names of the loaded programs that were running (for example nanodns or pldmgr – program names only, no paths)</li>
<li>with 👎, if you like, one tap on what did not work (fixed choice)</li>
<li>the PS5 Cleanup log: always when sending directly from the app (the app shows this before sending), with the QR code only if you tick “Extended error diagnosis” (optional, off at first – you then see all of it before sending). It is cleaned first – IP addresses, e-mail addresses, MAC addresses, user numbers and the console ID are removed. It does contain names of games and apps and folder paths of your console.</li>
<li>your rating 👍 or 👎 and your text, if you write one. IP addresses, e-mail addresses, MAC addresses, phone numbers and long digit sequences in the text are automatically replaced by “[entfernt]” before storing.</li>
<li>the time of sending (UTC), a running report number and a random form number that prevents sending twice</li>
<li>the language of the page, the language set on your device (only the language code such as “fr”, no country) and, from PS5 Cleanup 1.4 on, the system language of the PS5 – so we can see which languages PS5 Cleanup should be translated into</li>
</ul>
<h2>What is not stored</h2>
<p>No IP address, no browser or phone type, no country, no cookies, no files, no account. Names of games and apps only in the log (see above).</p>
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

function uebersichtSeite(nonce, env) {
  // Klartexte wie auf der Rückmelde-Seite, für die Auswertung im Browser; NEUESTE: „wartet auf Veröffentlichung“ (NEU 09.12.2026)
  const karten = JSON.stringify({ SCHRITT, ART, ORT, GRUND, DB_KZ, PROG, WEG, JB, BEREICHE, PROT_STUECK: UEB_PROT_STUECK, NEUESTE: neuesteVersion(env), FASSUNGEN }).replace(/</g, '\\u003c');
  const reiter = [['liste', 'Rückmeldungen'], ['konsolen', 'Konsolen'], ['fehler', 'Fehler'], ['spiele', 'Spiele'],
    ['programme', 'Programme &amp; Jailbreak'], ['versionen', 'Versionen &amp; Firmware'], ['leistung', 'Leistung']];
  const wahl = (id, name, optionen) => `<label class="f"><span>${name}</span><select id="${id}" aria-label="${name}">${optionen}</select></label>`;
  // NEU 09.12.2026: Aufbau nach dem freigegebenen Entwurf (doku/RUECKMELDESEITE_NEU.md) - Filter, Sortierungen und Reiter wie bisher
  return `<!DOCTYPE html>
<html lang="de" data-thema="nacht">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="robots" content="noindex, nofollow">
<title>PS5 Cleanup – Übersicht der Rückmeldungen</title>
<style>${UEBERSICHT_CSS}</style>
</head>
<body>
<div class="wrap">
<header>
<div class="marke"><img src="${UEBERSICHT_LOGO}" alt="PS5 Cleanup Logo" width="52" height="52"><div><div class="wort">PS5 <span>CLEANUP</span></div><div class="sub" id="stand"></div></div></div>
<div class="kopfrechts">
<label class="suche"><svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" aria-hidden="true"><circle cx="11" cy="11" r="7"/><path d="m20 20-3.5-3.5"/></svg><input id="suche" type="search" placeholder="#Nummer, Modell, Spiel, Programm, Firmware, Text …" aria-label="Suchen"></label>
<div class="gruppe" role="group" aria-label="Thema"><button type="button" data-thema-wahl="nacht">Nacht</button><button type="button" data-thema-wahl="grafit">Grafit</button><button type="button" data-thema-wahl="hell">Hell</button></div>
<a class="btn" href="/export.json" download title="Alle Rückmeldungen herunterladen (JSON)">JSON</a>
<form method="post" action="/abmelden" style="margin:0"><button class="btn" type="submit" title="Abmelden">Abmelden</button></form>
</div>
</header>
<noscript><p class="hint">Diese Übersicht braucht JavaScript.</p></noscript>
<div id="status" class="status"></div>
<section class="kpis" id="kpis" aria-label="Kennzahlen"></section>
<nav class="reiter" id="tabs" aria-label="Bereiche">${reiter.map(([k, n], i) => `<button type="button" data-t="${k}"${i === 0 ? ' class="on"' : ''}>${n}</button>`).join('')}</nav>
<section class="panel on" id="p-liste">
<div class="zwei"><div class="haupt">
<div class="card" id="braucht"></div>
<div class="card" id="alle">
<div class="kopfzeile"><h2>Alle Rückmeldungen</h2><div class="gruppe umbruch" role="group" aria-label="Zusammenfassen nach"><button type="button" data-ansicht="tage">nach Tagen</button><button type="button" data-ansicht="fw">nach Firmware</button><button type="button" data-ansicht="ver">nach Version</button><button type="button" data-ansicht="typ">nach Konsole</button><button type="button" data-ansicht="liste">einfache Liste</button></div></div>
<div class="filters">
${wahl('fAns', 'Zeitraum', '<option value="aktuell">Aktuell</option><option value="">Alle (mit Archiv)</option>')}
${wahl('fErg', 'Ergebnis', '<option value="">alle Ergebnisse</option>')}
${wahl('fTyp', 'Konsole', '<option value="">alle Konsolen</option>')}
${wahl('fVer', 'Version', '<option value="">alle Versionen</option>')}
${wahl('fFw', 'Firmware', '<option value="">alle Firmwares</option>')}
${wahl('fSort', 'Sortieren', '<option value="neu">neueste zuerst</option><option value="alt">älteste zuerst</option><option value="fw">Firmware: neueste zuerst</option><option value="fwalt">Firmware: älteste zuerst</option><option value="ver">Version: neueste zuerst</option><option value="modell">Konsole und Modell</option><option value="problem">👎 zuerst</option><option value="fehler">meiste Fehler</option><option value="frei">meist freigeräumt</option>')}
</div>
<details class="mehrfilter" id="mehrfilter"><summary>Mehr Filter<span id="mehrzahl"></span></summary><div class="filters">
${wahl('fReg', 'Verkaufsregion', '<option value="">alle Regionen</option>')}
${wahl('fSl', 'Sprache der PS5', '<option value="">alle Sprachen</option>')}
${wahl('fLw', 'Laufwerk', '<option value="">egal</option>')}
${wahl('fSp', 'Zusatzspeicher', '<option value="">egal</option>')}
${wahl('fArt', 'Was gemacht', '<option value="">alles</option>')}
${wahl('fJb', 'Jailbreak', '<option value="">alle</option>')}
</div></details>
<div class="aktiv" id="aktiv"></div>
<div id="liste"></div>
</div>
</div>
<aside><div class="card" id="ursachen"></div><div class="card" id="versionen-k"></div></aside></div>
<div class="card" id="blick"></div>
</section>
${reiter.slice(1).map(([k]) => `<section class="panel" id="p-${k}"><div id="s-${k}" style="display:flex;flex-direction:column;gap:18px"></div><details class="alt"><summary>Alle Tabellen wie bisher (sortierbar, Klick zeigt die Meldungen)</summary><div id="a-${k}"></div></details></section>`).join('\n')}
<footer>Klick auf eine Zeile in den Auswertungen zeigt die passenden Rückmeldungen · alle Zeiten in deutscher Zeit · Verkaufsregion aus der Modellnummer, nicht das Land</footer>
</div>
<script nonce="${nonce}">const KARTEN = ${karten};
${UEBERSICHT_AUSWERTUNG_JS}</script>
<script nonce="${nonce}">${UEBERSICHT_OBERFLAECHE_JS}</script>
</body>
</html>`;
}

// <<< UEBERSICHT-GEBAUT (nicht von Hand ändern - Quelle: uebersicht/seite.css, auswertung.js, oberflaeche.js, logo.png; einbauen: npm run seite)
const UEBERSICHT_CSS = "/* Übersicht der Rückmeldungen – neu 09.12.2026 nach dem freigegebenen Entwurf (doku/RUECKMELDESEITE_NEU.md): Themen Nacht/Grafit/Hell */\n:root,[data-thema=\"nacht\"]{--bg:#081024;--head:#0d1a36;--card:#0f1c38;--card2:#0b1630;--line:#1f3360;--line2:#1a2c52;--tx:#eaf1ff;--mut:#93a3c3;--mut2:#7182a5;\n  --acc:#38bdf8;--acc2:#7dd3fc;--sel:#123a5c;--selTx:#e0f2fe;--track:#182a4d;--bar:#38bdf8;--good:#5eead4;--okBar:#2dd4bf;--bad:#f87171;--warn:#fdba74;\n  --warnBg:#2b1a0c;--warnLine:#5c3614;--hover:#13244a;--pre:#060c1c;--bOkBg:#0f3b3a;--bOk:#5eead4;--bWarnBg:#3b2410;--bWarn:#fdba74;--r:18px}\n[data-thema=\"grafit\"]{--bg:#121316;--head:#1a1c21;--card:#1b1d22;--card2:#16181c;--line:#2c2f37;--line2:#272a31;--tx:#f1f2f4;--mut:#a2a7b3;--mut2:#7d8290;\n  --acc:#7dd3fc;--acc2:#7dd3fc;--sel:#2c3a4d;--selTx:#f1f5f9;--track:#2a2d35;--bar:#7dd3fc;--good:#86efac;--okBar:#4ade80;--bad:#f87171;--warn:#fdba74;\n  --warnBg:#2a1f14;--warnLine:#4f3a22;--hover:#22252c;--pre:#0e0f12;--bOkBg:#1d3a2a;--bOk:#86efac;--bWarnBg:#3a2a18;--bWarn:#fdba74}\n[data-thema=\"hell\"]{--bg:#f3f6fb;--head:#ffffff;--card:#ffffff;--card2:#f6f8fc;--line:#dde4ef;--line2:#e4e9f2;--tx:#0f172a;--mut:#566379;--mut2:#6b778c;\n  --acc:#0369a1;--acc2:#0369a1;--sel:#dbeefe;--selTx:#0c4a6e;--track:#e5ebf4;--bar:#0ea5e9;--good:#047857;--okBar:#10b981;--bad:#b91c1c;--warn:#b45309;\n  --warnBg:#fff4e6;--warnLine:#f5d0a3;--hover:#eef3fa;--pre:#f1f5f9;--bOkBg:#dcfce7;--bOk:#166534;--bWarnBg:#ffedd5;--bWarn:#9a3412}\n*{box-sizing:border-box}\n[hidden]{display:none!important}\nhtml,body{margin:0;background:var(--bg);color:var(--tx);font:14px/1.45 Inter,-apple-system,BlinkMacSystemFont,\"Segoe UI\",Roboto,system-ui,sans-serif;-webkit-font-smoothing:antialiased}\na{color:var(--acc2);text-decoration:none}a:hover{text-decoration:underline}\nbutton{font:inherit}\n.wrap{max-width:1320px;margin:0 auto;padding:22px 24px 60px;display:flex;flex-direction:column;gap:18px}\n.wrap>*{min-width:0}\n\n/* Kopf */\nheader{display:flex;flex-wrap:wrap;align-items:center;gap:14px;justify-content:space-between;background:var(--head);border:1px solid var(--line);border-radius:20px;padding:14px 18px}\n.marke{display:flex;align-items:center;gap:14px;min-width:0}\n.marke img{width:52px;height:52px;border-radius:14px;display:block}\n.wort{font-size:20px;font-weight:800;letter-spacing:.04em;line-height:1.1}.wort span{color:var(--acc)}\n.sub{color:var(--mut);font-size:13px;margin-top:4px}\n.kopfrechts{display:flex;flex-wrap:wrap;align-items:center;gap:10px;flex:0 1 640px;justify-content:flex-end}\n.suche{display:flex;align-items:center;gap:8px;background:var(--card2);border:1px solid var(--line);border-radius:12px;padding:0 14px;height:44px;flex:1 1 260px}\n.suche input{background:transparent;border:0;outline:0;color:var(--tx);font:inherit;font-size:14px;width:100%}\n.suche input::placeholder{color:var(--mut2)}\n.suche svg{flex:none}\n.gruppe{display:flex;gap:3px;background:var(--card2);border:1px solid var(--line);border-radius:12px;padding:3px}\n.gruppe button{border:0;border-radius:9px;padding:8px 13px;font-size:13px;font-weight:600;min-height:36px;background:transparent;color:var(--mut);cursor:pointer}\n.gruppe button.on{background:var(--sel);color:var(--selTx)}\n.gruppe button:focus-visible,.reiter button:focus-visible,.btn:focus-visible{outline:2px solid var(--acc);outline-offset:2px}\n\n.status{display:none;background:var(--card2);border:1px solid var(--line);border-radius:12px;padding:9px 14px;font-size:13px;color:var(--mut)}\n.status.an{display:block}.status.b{color:var(--bad);border-color:var(--warnLine)}\n\n/* Kennzahlen */\n.kpis{display:grid;grid-template-columns:repeat(3,1fr);gap:12px}\n@media(max-width:1100px){.kpis{grid-template-columns:1fr 1fr}}\n.kpi{background:var(--card);border:1px solid var(--line);border-radius:var(--r);padding:16px 18px}\n.kpi.klickbar{cursor:pointer}.kpi.klickbar:hover{border-color:var(--acc)}\n.kpi.warn{background:var(--warnBg);border-color:var(--warnLine)}.kpi.warn .l{color:var(--warn)}\n.kpi .l{font-size:13px;font-weight:600;color:var(--mut)}\n.kpi .v{font-size:32px;font-weight:800;letter-spacing:-.02em;margin-top:2px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}\n.kpi .n,.kpi .d{font-size:12.5px;color:var(--mut)}.kpi .d{font-size:12px;margin-top:6px}\n.teile{display:flex;height:6px;border-radius:99px;overflow:hidden;background:var(--track);margin-top:10px}\n.teile>i{display:block;height:100%}\n.g{color:var(--good)}.b{color:var(--bad)}.w{color:var(--warn)}\n\n/* Reiter */\n.reiter{display:flex;flex-wrap:wrap;gap:6px;position:sticky;top:0;z-index:5;background:var(--bg);padding:6px 0}\n.reiter button{border-radius:12px;padding:10px 18px;font-size:14px;font-weight:600;min-height:44px;border:1px solid var(--line);background:var(--card);color:var(--mut);cursor:pointer}\n.reiter button.on{border-color:var(--acc);background:var(--sel);color:var(--selTx)}\n.panel{display:none}.panel.on{display:flex;flex-direction:column;gap:18px}\n\n/* Karten */\n.card{background:var(--card);border:1px solid var(--line);border-radius:20px;padding:20px;overflow-x:auto}\n.card>h2,.card h2{margin:0;font-size:17px;font-weight:700}\n.card h3{margin:0 0 2px;font-size:15px;font-weight:700}.cap{color:var(--mut);font-size:12.5px;margin:0 0 10px}\n.kopfzeile{display:flex;justify-content:space-between;align-items:baseline;gap:12px;flex-wrap:wrap}\n.kopfzeile .cap{margin:0}\n.zwei{display:flex;flex-wrap:wrap;gap:18px;align-items:flex-start}\n.zwei>.haupt{flex:999 1 560px;min-width:0;display:flex;flex-direction:column;gap:18px}\n.zwei>aside{flex:1 1 340px;min-width:0;display:flex;flex-direction:column;gap:18px}\n.abschnitt{font-size:12px;font-weight:700;letter-spacing:.06em;margin:16px 0 8px}\n.abschnitt.w{color:var(--warn)}.abschnitt.g{color:var(--good)}\n.liste-k{display:flex;flex-direction:column;gap:8px}\n.eintrag{display:flex;flex-wrap:wrap;gap:6px 14px;align-items:center;background:var(--card2);border:1px solid var(--line2);border-radius:14px;padding:12px 14px;color:var(--tx);cursor:pointer;text-align:left;width:100%}\n.eintrag:hover{border-color:var(--acc);text-decoration:none}\n.eintrag.gestrichelt{background:transparent;border-style:dashed;border-color:var(--line)}\n.eintrag .nr{font-weight:700;min-width:52px}.eintrag .nr.w{color:var(--warn)}.eintrag .nr.g{color:var(--good)}\n.eintrag .was{flex:1 1 220px;min-width:0}.eintrag .was b{display:block;font-size:14px;font-weight:600}\n.eintrag .was span{display:block;font-size:12.5px;color:var(--mut);margin-top:2px}\n.badge{font-size:12px;font-weight:600;border-radius:99px;padding:4px 10px;white-space:nowrap;background:var(--bWarnBg);color:var(--bWarn)}\n.badge.ok{background:var(--bOkBg);color:var(--bOk)}\n.ursache{background:var(--card2);border:1px solid var(--line2);border-radius:14px;padding:12px 14px;cursor:pointer}\n.ursache:hover{border-color:var(--acc)}\n.ursache b{display:block;font-size:14px;font-weight:600}.ursache span{display:block;font-size:12.5px;color:var(--mut);margin-top:3px}\n.erledigt{display:flex;flex-direction:column;gap:7px;font-size:13px}\n.erledigt>div{display:flex;justify-content:space-between;gap:8px;cursor:pointer}.erledigt>div:hover>span:first-child{color:var(--acc2)}\n.erledigt>div>span:last-child{color:var(--mut);white-space:nowrap}\n\n/* Balken-Karten */\n.karten{display:grid;grid-template-columns:repeat(auto-fit,minmax(300px,1fr));gap:14px}\n.karten.vier{grid-template-columns:repeat(auto-fit,minmax(250px,1fr))}\n.karte{background:var(--card);border:1px solid var(--line);border-radius:18px;padding:16px 18px;min-width:0}\n.karte.innen{background:var(--card2);border-color:var(--line2);border-radius:16px}\n.karte .t{font-size:15px;font-weight:700}.karte .h{font-size:12px;color:var(--mut);margin-top:3px}\n.zeilen{display:flex;flex-direction:column;gap:9px;margin-top:12px}\n.bz{display:block;color:var(--tx);border-radius:8px}\n.bz.klickbar{cursor:pointer}.bz.klickbar:hover .bn{color:var(--acc2)}\n.bz .oben{display:flex;justify-content:space-between;gap:8px;font-size:13px}\n.bz .bn{min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}\n.bz .bw{color:var(--mut);white-space:nowrap}\n.bz .teile{height:7px;margin-top:4px}\n.legende{display:flex;flex-wrap:wrap;gap:10px;margin-top:12px;font-size:12px;color:var(--mut)}\n.legende span{display:flex;align-items:center;gap:5px}.legende i{width:9px;height:9px;border-radius:99px;display:inline-block}\n.reiterkopf{display:flex;flex-wrap:wrap;align-items:baseline;justify-content:space-between;gap:10px}\n.reiterkopf h2{margin:0;font-size:22px;font-weight:800}.reiterkopf span{font-size:13px;color:var(--mut)}\n.kz{display:grid;grid-template-columns:repeat(auto-fit,minmax(240px,1fr));gap:12px}\n.kz>div{background:var(--card);border:1px solid var(--line);border-radius:16px;padding:14px 16px}\n.kz .l{font-size:12.5px;color:var(--mut);font-weight:600}.kz .v{font-size:26px;font-weight:800;margin-top:2px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}.kz .n{font-size:12.5px;color:var(--mut)}\ndetails.alt{background:var(--card);border:1px solid var(--line);border-radius:20px;padding:6px 20px}\ndetails.alt>summary{cursor:pointer;padding:12px 0;font-weight:700;font-size:15px;list-style:none}\ndetails.alt>summary::-webkit-details-marker{display:none}\ndetails.alt>summary::before{content:\"▸ \";color:var(--mut)}details.alt[open]>summary::before{content:\"▾ \"}\ndetails.alt[open]{padding-bottom:16px}\ndetails.alt .card{background:var(--card2);border-color:var(--line2)}\n\n/* Liste und Filter */\n.filters{display:flex;gap:8px;flex-wrap:wrap;align-items:flex-end;margin-top:14px}\n.filters label.f{display:flex;flex-direction:column;gap:4px;flex:1 1 105px;min-width:0}\n.filters label.f>span{font-size:11.5px;font-weight:600;color:var(--mut);letter-spacing:.04em;text-transform:uppercase}\n.filters select{background:var(--card2);color:var(--tx);border:1px solid var(--line);border-radius:10px;height:40px;padding:0 10px;font:inherit;font-size:13.5px}\n.aktiv{display:flex;flex-wrap:wrap;justify-content:space-between;align-items:center;gap:8px;margin-top:12px;font-size:13px;color:var(--mut)}\n.chip{display:inline-flex;align-items:center;gap:6px;background:var(--sel);color:var(--selTx);border:1px solid var(--acc);border-radius:999px;padding:4px 10px;font-size:12px}\n.chip button{background:none;border:0;color:inherit;cursor:pointer;font-size:14px;padding:0}\n.count .btn{margin-left:6px;padding:2px 8px;font-size:12px}\n#liste{margin-top:12px}\n.tag-gr{border:1px solid var(--line2);border-radius:14px;background:var(--card2);overflow:hidden;margin-bottom:6px}\n.tag-gr>summary{list-style:none;cursor:pointer;display:grid;grid-template-columns:12px 132px minmax(80px,1fr) auto;align-items:center;gap:6px 14px;padding:12px 14px}\n.tag-gr>summary::-webkit-details-marker{display:none}\n.tag-gr>summary .pf{color:var(--mut);width:12px;display:inline-block;transition:transform .15s}.tag-gr[open]>summary .pf{transform:rotate(90deg)}\n.tag-gr>summary .dt{font-weight:700;font-size:14px}\n.tag-gr>summary .tb{height:8px;background:var(--track);border-radius:99px;overflow:hidden}.tag-gr>summary .tb>i{display:block;height:100%;background:var(--bar);border-radius:99px}\n.tag-gr>summary .tz{font-size:13px;display:grid;grid-template-columns:110px 58px 44px 100px 92px;gap:10px;text-align:right;white-space:nowrap}\n.tag-gr .inhalt{border-top:1px solid var(--line2);padding:8px}\ndetails.row{background:var(--card);border:1px solid var(--line);border-radius:10px;margin-bottom:6px;scroll-margin-top:70px}\n.tag-gr details.row{background:var(--card)}\ndetails.row[open]{border-color:var(--acc)}\ndetails.row>summary{list-style:none;cursor:pointer;display:grid;grid-template-columns:52px 82px 46px 44px minmax(180px,1.6fr) 74px 90px 70px 54px;gap:8px;align-items:center;padding:9px 12px;font-size:12.5px}\ndetails.row>summary:hover{background:var(--hover);border-radius:10px}\ndetails.row>summary::-webkit-details-marker{display:none}\n.sid{color:var(--mut)}.sm{color:var(--mut);font-size:11.5px}\n.num{text-align:right;font-variant-numeric:tabular-nums}\n.body{padding:4px 12px 12px;display:grid;grid-template-columns:repeat(3,1fr);gap:10px}\n.box{background:var(--card2);border:1px solid var(--line);border-radius:8px;padding:10px 11px;font-size:12.5px;min-width:0}\n.box h4{margin:0 0 6px;font-size:12px;color:var(--acc2);text-transform:uppercase;letter-spacing:.4px}\n.kv{display:grid;grid-template-columns:auto 1fr;gap:3px 10px}.kv>div:nth-child(odd){color:var(--mut)}\n.full{grid-column:1/-1}\n.tags{display:flex;flex-wrap:wrap;gap:4px}.tag{background:var(--track);border:1px solid var(--line);border-radius:6px;padding:1px 7px;font-size:11.5px}\n.tag.k{border-color:var(--acc)}.tag.l{border-color:var(--okBar)}.tag.o{border-color:var(--warn)}\nul.plain{margin:0;padding-left:16px}ul.plain li{margin:2px 0}\npre{white-space:pre-wrap;word-break:break-word;font:11.5px/1.5 ui-monospace,Consolas,monospace;background:var(--pre);border:1px solid var(--line);border-radius:8px;padding:10px;max-height:520px;overflow:auto;margin:6px 0 0}\n.btn{display:inline-block;background:var(--sel);border:1px solid var(--line);color:var(--selTx);border-radius:9px;padding:6px 12px;font:inherit;font-size:12.5px;font-weight:600;cursor:pointer;text-decoration:none}\n.btn:hover{border-color:var(--acc);text-decoration:none}\n.hint{background:var(--card2);border:1px solid var(--line);border-left:3px solid var(--acc);border-radius:10px;padding:9px 12px;font-size:12.5px;color:var(--mut);margin-bottom:12px}\ntable{width:100%;border-collapse:collapse;font-size:12.5px}\nth,td{text-align:left;padding:7px 8px;border-bottom:1px solid var(--line)}\nth{color:var(--mut);font-weight:600;font-size:11px;text-transform:uppercase;letter-spacing:.3px;white-space:nowrap}\ntr.click{cursor:pointer}tr.click:hover td{background:var(--hover)}\n.bar{height:7px;background:var(--track);border-radius:4px;overflow:hidden;min-width:60px}.bar>i{display:block;height:100%;background:var(--okBar)}\n.bar.a>i{background:var(--bar)}\n.pill{display:inline-block;padding:1px 8px;border-radius:999px;font-size:11px;font-weight:600}\n.pill.g{background:var(--bOkBg)}.pill.b{background:var(--bWarnBg)}.pill.n{background:var(--track)}\n.grid2{display:grid;grid-template-columns:1fr 1fr;gap:12px}\n.typ{display:grid;grid-template-columns:repeat(3,1fr);gap:10px}\n.typ .t{background:var(--card2);border:1px solid var(--line);border-radius:10px;padding:12px;cursor:pointer}\n.typ .t:hover{border-color:var(--acc)}.typ .big{font-size:26px;font-weight:740}\n.typ .row2{display:flex;justify-content:space-between;font-size:12px;color:var(--mut);border-top:1px solid var(--line);padding-top:5px;margin-top:6px}\ndetails.sub>summary{cursor:pointer;list-style:none}details.sub>summary::-webkit-details-marker{display:none}\ndetails.fz{border-bottom:1px solid var(--line);padding:7px 0}\ndetails.fz>summary{display:grid;grid-template-columns:1fr 70px 90px;gap:8px}\n.zt{display:flex;flex-direction:column;line-height:1.25;white-space:nowrap;font-size:11.5px;color:var(--mut)}.zt b{color:var(--tx);font-weight:600}\n.ckopf{display:flex;justify-content:space-between;align-items:flex-start;gap:10px;flex-wrap:wrap;margin-bottom:6px}.ckopf h3{margin-bottom:2px}.ckopf .cap{margin:0}\n.sortw{font-size:11.5px;color:var(--mut);display:flex;align-items:center;gap:6px;white-space:nowrap}\n.sortw select{background:var(--card2);border:1px solid var(--line);color:var(--tx);border-radius:7px;padding:4px 8px;font:inherit;font-size:12px}\n.leer{color:var(--mut);font-size:13px}\nfooter{color:var(--mut2);font-size:11.5px;text-align:center;margin-top:6px}\n@media(max-width:860px){.wrap{padding:14px 12px 50px}.tag-gr>summary{grid-template-columns:12px 1fr}.tag-gr>summary .tb{display:none}.tag-gr>summary .tz{grid-column:1/-1;display:flex;flex-wrap:wrap;text-align:left}.kpi .v{font-size:24px}.grid2,.typ,.body{grid-template-columns:1fr}\ndetails.row>summary{grid-template-columns:44px 1fr 42px 34px;row-gap:3px}\ndetails.row>summary .hm{display:none}details.row>summary .km{grid-column:1/-1}details.row>summary .zt{flex-direction:row;gap:6px}}\n@media(max-width:560px){.kpis{grid-template-columns:1fr}}\n\n/* NEU 30.12.2026: mehr Filter, Ansichten, Konsolen auf einen Blick */\n.gruppe.umbruch{flex-wrap:wrap}\n.filters{display:grid;grid-template-columns:repeat(3,minmax(0,1fr))}\n@media(max-width:680px){.filters{grid-template-columns:repeat(2,minmax(0,1fr))}}\n.tag-gr>summary .tz{grid-template-columns:minmax(110px,auto) 58px 44px 100px 92px}\n.eintrag .was .grund{color:var(--tx)}\n.filters select{width:100%}\n.mehrfilter{margin-top:10px}\n.mehrfilter>summary{cursor:pointer;list-style:none;display:inline-flex;align-items:center;gap:4px;font-size:13px;font-weight:600;color:var(--acc2);padding:6px 0}\n.mehrfilter>summary::-webkit-details-marker{display:none}\n.mehrfilter>summary::before{content:\"▸\";color:var(--mut);margin-right:4px}.mehrfilter[open]>summary::before{content:\"▾\"}\n.mehrfilter .filters{margin-top:6px}\n.count b{color:var(--tx);font-size:15px}\n.chips{display:flex;flex-wrap:wrap;gap:6px;align-items:center;width:100%}\n.btn.klein{padding:4px 10px;font-size:12px;min-height:0}\n.btn.weiter{display:block;width:100%;margin:4px 0 8px}\n.zeilen .btn.klein{align-self:flex-start;margin-top:2px}\n.karten.drei{grid-template-columns:repeat(3,minmax(0,1fr))}\n@media(max-width:1000px){.karten.drei{grid-template-columns:repeat(2,minmax(0,1fr))}}\n@media(max-width:680px){.karten.drei{grid-template-columns:minmax(0,1fr)}}\n.karte .bn{white-space:normal;overflow-wrap:anywhere}.karte .bn small{color:var(--mut);font-size:12px}\n.blickwahl{display:flex;flex-wrap:wrap;gap:8px 14px;align-items:center}\n.erl-kl>summary{cursor:pointer;list-style:none}.erl-kl>summary::-webkit-details-marker{display:none}\n.erl-kl>summary::before{content:\"▸ \"}.erl-kl[open]>summary::before{content:\"▾ \"}\n";
const UEBERSICHT_AUSWERTUNG_JS = "// PS5 Cleanup – Auswertung der Rückmeldungen für die Übersicht (/uebersicht).\n// Läuft im Browser des Entwicklers, NICHT im Worker: der Worker reicht die gespeicherten Rückmeldungen und Protokolle nur durch\n// (kostenloser Plan: 10 ms CPU je Aufruf - das Auslesen von Protokollen mit bis zu 120.000 Zeichen gehört nicht dorthin).\n// Reine Funktionen ohne Seitenzugriff - die Tests werten diese Datei mit echten Protokollen aus (test/uebersicht.test.mjs).\n// Erwartet KARTEN (setzt der Worker davor ein): SCHRITT, ART, ORT, GRUND, DB_KZ, PROG, WEG, JB, BEREICHE - je [deutsch, englisch].\n\nconst AUSWERTUNG_VERSION = 1;\n\n// ---------------------------------------------------------------- Modellnummer\n// CFI-[Typ][Bauform][Region][A/B]: Typ 1 Original, 2 Slim, 7 Pro; A = mit Laufwerk, B = Digital Edition.\n// Regionen nach psdevwiki.com/ps5/SKU_Models (Stand 26.11.2026); die Pro hat eigene Nummern.\nconst TYP = { 1: 'Original', 2: 'Slim', 7: 'Pro' };\nconst REG_STD = {\n  '00': 'Japan', '02': 'Australien', '08': 'Russland, Ukraine, Indien, Zentralasien', '09': 'China',\n  14: 'Mexiko, Mittel- und Südamerika', 15: 'USA, Kanada', 16: 'Europa, Nahost, Afrika', 18: 'Südostasien, Hongkong, Taiwan, Korea',\n};\nconst REG_PRO = {\n  '00': 'Japan', '02': 'Australien', 14: 'Mittel- und Südamerika', 19: 'USA, Kanada, Mexiko', 20: 'Mexiko',\n  21: 'Europa, Emirate', 22: 'Südostasien, Hongkong, Taiwan, Korea',\n};\nconst REG_KURZ = {\n  Japan: 'Japan', Australien: 'Australien', China: 'China', 'USA, Kanada': 'Nordamerika', 'USA, Kanada, Mexiko': 'Nordamerika',\n  Mexiko: 'Lateinamerika', 'Mexiko, Mittel- und Südamerika': 'Lateinamerika', 'Mittel- und Südamerika': 'Lateinamerika',\n  'Europa, Nahost, Afrika': 'Europa', 'Europa, Emirate': 'Europa', 'Russland, Ukraine, Indien, Zentralasien': 'Osteuropa/Asien',\n  'Südostasien, Hongkong, Taiwan, Korea': 'Asien',\n};\nconst BAU = {\n  Original: { 0: 'erste Bauform (2020)', 1: 'zweite Bauform (2021)', 2: 'dritte Bauform (2022)' },\n  Slim: { 0: 'erste Slim (2023)', 1: 'zweite Slim', 2: 'dritte Slim' },\n  Pro: { 0: 'erste Pro (2024)', 1: 'zweite Pro' },\n};\n// Sonys Werte der Laufwerks-Kopplung (wie im Worker KOPPLUNG)\nconst KOPPLUNG_TEXT = { 0: 'gekoppelt', 1: 'online gekoppelt', 2: 'nicht gekoppelt', 3: 'Koppeln nicht fertig', 4: 'Entkoppeln nicht fertig', 5: 'ab Werk gekoppelt', 6: 'ab Werk gekoppelt' };\n\nfunction konsoleAus(m, voll, dd) {\n  const r = { typ: '?', bauform: '?', region: '?', region_kurz: '?', laufwerk: 'unbekannt', ausgabe: '?', kopplung: 'nicht abgefragt' };\n  const mm = /^CFI-(\\d)(\\d)(\\d\\d)([AB])?/.exec(m || '');\n  if (dd !== null && dd !== undefined && dd !== -1) r.kopplung = KOPPLUNG_TEXT[dd] || `Wert ${dd}`;\n  if (!mm) return r;\n  const [, t, rev, reg, buch] = mm;\n  const typ = TYP[t] || '?';\n  r.typ = typ;\n  r.bauform = (BAU[typ] && BAU[typ][rev]) || `Revision ${rev}`;\n  const region = (typ === 'Pro' ? REG_PRO : REG_STD)[reg] || `Code ${reg}`;\n  r.region = region;\n  r.region_kurz = REG_KURZ[region] || region;\n  // Ausgabe ab Werk: der Buchstabe steht bei der ersten PS5 direkt dran, bei Slim/Pro nach dem Leerzeichen (nur im Protokoll)\n  let endung = buch || null;\n  if (!endung && voll) {\n    const v = /^CFI-\\d{4}([AB])?\\s*([AB])?/.exec(voll);\n    if (v) endung = v[1] || v[2] || null;\n  }\n  if (endung) r.ausgabe = endung === 'A' ? 'mit Laufwerk (Disc Edition)' : 'Digital Edition';\n  if (typ === 'Original') {\n    r.laufwerk = endung === 'A' ? 'eingebaut' : endung === 'B' ? 'keins (Digital)' : 'unbekannt';\n  } else if ([0, 1, 5, 6].includes(dd)) r.laufwerk = 'gekoppelt';\n  else if (dd === 2) r.laufwerk = 'keins gekoppelt';\n  else if (dd === 3 || dd === 4) r.laufwerk = 'unklar';\n  return r;\n}\n\n// ---------------------------------------------------------------- Protokoll\n// Größen wie kern_groesse_text (TB/GB/MB/KB/Byte), bei nicht ganz gezählten Ordnern mit „mindestens\" (Codex-Prüfung 548).\n// Die App schreibt das Protokoll in der Sprache der Seite (deutsch oder englisch; seit 1.5 auch spanisch und portugiesisch - dort stehen die\n// Zusammenfassungen übersetzt, die Ergebniszeilen meist englisch). Alle Fassungen werden gelesen; Zahlen in es/pt wie deutsch (1.234,5).\nconst EINHEIT_GB = { TB: 1024, GB: 1, MB: 1 / 1024, KB: 1 / 1048576, kB: 1 / 1048576, bytes: 1 / 1073741824, Byte: 1 / 1073741824, B: 1 / 1073741824 };\nfunction zahlAus(s, de) {\n  const x = de ? s.trim().replace(/\\./g, '').replace(',', '.') : s.trim().replace(/,/g, '');\n  const n = Number(x);\n  return Number.isFinite(n) ? n : null;\n}\nconst ORT_SPIEL = { 'USB drive': 'USB', 'USB-Laufwerk': 'USB', 'extended storage': 'erweitert', 'erweiterter Speicher': 'erweitert' };\nconst RE_HAUPTZEILE = /^(?:deleted|gelöscht|eliminado|excluído|FEHLER|ERROR|unchanged|unverändert|sin cambios|inalterado)\\s{2,}(?=[^\\s–])/;\n\nfunction protokollAuswerten(text) {\n  const r = {\n    modell_voll: null, reihe: null, ps4: [], spiele: [], tools: [], ohne_kachel: [], beendet: [], private: [],\n    freigeraeumt_gb: null, dateien: null, ordner: null, ausgewaehlt_gb: null, abgebrochen: false, ablauf_fehler: [],\n    zeit_start: null, zeit_scan: null, zeit_taste: null, zeit_bild: null, kein_m2_hinweis: false, appdb: null, gefunden: null,\n    update_hinweis: null,   // NEU 15.12.2026: die App meldete „neuere Version x.y“ (Zeile in jeder Sprache gleich am Ende: „PS5 Cleanup x.y (github.com/…).“)\n    geloescht: [], fehler_zeilen: [], sonstiges: [],\n  };\n  if (typeof text !== 'string' || !text) return r;\n  // Zahlenformat je Zeile (ein Protokoll kann deutsche und englische Zeilen enthalten, wenn die Sprache umgestellt wurde):\n  // deutsche Zeile 7.656 Dateien / 20,8 GB, englische Zeile 7,656 files / 20.8 GB\n  let privat = false;\n  let m;\n  for (const roh of text.split(/\\r?\\n/)) {\n    const l = roh.trim();\n    if (!l) { privat = false; continue; }\n    if ((m = /^(?:Model|Modell):\\s*(CFI-\\S+(?:\\s+[A-Z0-9]{2,4})?)\\s+(?:Series|Reihe):\\s*(.+?)\\s+Firmware/.exec(l))) {\n      r.modell_voll = m[1].trim(); r.reihe = m[2].trim(); continue;\n    }\n    if (!/^(deleted|gelöscht|eliminado|excluído|FEHLER|ERROR)/.test(l) &&\n        (m = /^(.+?) \\(((?:CUSA|PPSA|PCSA|PLAS)\\d{5})\\) – (intern|internal|M\\.2|USB[^–]*|erw[^–]*|extended[^–]*) – (.+)$/.exec(l))) {\n      const o = m[3].trim();\n      const ort = o.startsWith('intern') ? 'intern' : (o.startsWith('extended') || o.startsWith('erw')) ? 'erweitert' : o.startsWith('USB') ? 'USB' : o;\n      r.ps4.push({ name: m[1], id: m[2], ort, info: m[4] }); continue;\n    }\n    if ((m = new RegExp(RE_HAUPTZEILE.source + /(?:(M\\.2|USB drive|USB-Laufwerk|erweiterter Speicher|extended storage) – )?(.+?) \\(([A-Z]{4}\\d{5})\\) - (?:ShadowMount game|ShadowMount-Spiel)(.*)$/.source).exec(l))) {\n      let ort = m[1] || (/internal SSD|internen SSD/.test(m[4]) ? 'intern' : '?');\n      ort = ORT_SPIEL[ort] || ort;\n      r.spiele.push({ name: m[2].trim(), id: m[3], ort, spiel_bleibt: /tile only|nur Kachel|game stays|Spiel bleibt/.test(m[4]) });\n    }\n    if ((m = /\\[(?:game|Spiel): (.+?) \\(([A-Z]{4}\\d{5})\\)\\]/.exec(l))) {\n      r.spiele.push({ name: m[1], id: m[2], ort: /USB/.test(l) ? 'USB' : l.includes('M.2') ? 'M.2' : 'intern', spiel_bleibt: false });\n    }\n    if ((m = /(?:Tool tile|Tool-Kachel|Icono de herramienta|Ícone de ferramenta): (.+?) \\(([A-Z0-9]{4}\\d{5})\\)/.exec(l))) r.tools.push({ name: m[1], id: m[2] });\n    if ((m = /^([^\\s/][^>]*?) -> (\\/\\S+)$/.exec(l))) { r.ohne_kachel.push({ name: m[1].trim(), ordner: m[2] }); continue; }\n    if ((m = /^(?:closed|geschlossen)\\s+(\\S.*)$/.exec(l))) { r.beendet.push(m[1].trim()); continue; }\n    if (/^(Private data|Private Daten)/.test(l)) { privat = true; continue; }\n    if (privat) {\n      if ((m = /^\\/user\\/data\\/([^/\\s]+)/.exec(l))) { if (!r.private.includes(m[1])) r.private.push(m[1]); continue; }\n      privat = false;\n    }\n    // 07.12.2026 (da_Chris86: \"wieso hab ich rechts Einträge und mal nicht\"): auch \"Liberado: ... en/em ... archivos/arquivos y/e ...\" (es/pt) -\n    // bis hier stand bei allen spanischen und portugiesischen Protokollen \"–\"\n    if ((m = /^(?:Freed|Freigeräumt|Liberado):\\s*(?:at least |mindestens |al menos |pelo menos )?([\\d.,]+)\\s*(TB|GB|MB|KB|kB|bytes|Byte|B)\\s+(?:in|en|em)\\s+([\\d.,]+)\\s+(?:files?|Datei(?:en)?|archivos?|arquivos?)\\s+(?:and|und|y|e)\\s+([\\d.,]+)/.exec(l))) {\n      const de = !l.startsWith('Freed'), g = zahlAus(m[1], de);\n      r.freigeraeumt_gb = g === null ? null : Math.round(g * EINHEIT_GB[m[2]] * 1000) / 1000;\n      r.dateien = Math.round(zahlAus(m[3], de) || 0); r.ordner = Math.round(zahlAus(m[4], de) || 0); continue;\n    }\n    // Prüfung 628: die App schreibt \"Selected:\" nie übersetzt, die Zahl aber im Format der Sprache (\"Selected: unos 525,4 MB en 6.848 archivos\")\n    if ((m = /^(?:Selected|Ausgewählt|Seleccionado|Selecionado):\\s*(about|etwa|at least|mindestens|unos|cerca de|al menos|pelo menos|aproximadamente)\\s*([\\d.,]+)\\s*(TB|GB|MB|KB|kB|bytes|Byte|B)/.exec(l))) {\n      const g = zahlAus(m[2], !/^(about|at least)$/.test(m[1]));\n      m = [m[0], m[2], m[3]];\n      r.ausgewaehlt_gb = g === null ? null : Math.round(g * EINHEIT_GB[m[2]] * 1000) / 1000; continue;\n    }\n    if (/^(Cancelled|Abgebrochen|Cancelado)/.test(l)) r.abgebrochen = true;\n    if ((m = /^(?:ERROR in the process|FEHLER im Ablauf)\\s*:\\s*(.+)$/.exec(l)) && !r.ablauf_fehler.includes(m[1])) r.ablauf_fehler.push(m[1]);\n    if ((m = /^(?:Time: start to first frame|Zeit: Start bis erstes Bild)\\s+([\\d.,]+) ms/.exec(l))) r.zeit_start = zahlAus(m[1], l.startsWith('Zeit'));\n    if ((m = /PS5 Cleanup (\\d+\\.\\d+(?:\\.\\d+)?) \\(github\\.com\\/xXBneutzerNameXx\\/PS5-Cleanup\\)\\.$/.exec(l))) r.update_hinweis = m[1];   // NEU 15.12.2026\n    if ((m = /^(?:Time: scan|Zeit: Nachschauen)\\s+([\\d.,]+) ms/.exec(l))) r.zeit_scan = zahlAus(m[1], l.startsWith('Zeit'));\n    if ((m = /^(?:Time: key press to frame|Zeit: Tastendruck bis Bild).*?(?:average|Mittel)\\s+([\\d.,]+) ms/.exec(l))) r.zeit_taste = zahlAus(m[1], l.startsWith('Zeit'));\n    if ((m = /^(?:Time: drawing a frame|Zeit: Bild zeichnen).*?(?:average|Mittel)\\s+([\\d.,]+) ms/.exec(l))) r.zeit_bild = zahlAus(m[1], l.startsWith('Zeit'));\n    if (/^(NOTE: No M\\.2|HINWEIS: Keine M\\.2)/.test(l)) r.kein_m2_hinweis = true;\n    // NEU 1.5 (Arbeitsplan Punkt 16): Ordner unter Sonstiges (nur Namen in /user/data)\n    if ((m = /^(?:Ordner unter Sonstiges|Folders under Other) \\([\\d.,]+\\): (.+)$/.exec(l))) { r.sonstiges = m[1].split(' · ').map((x) => x.trim()).filter(Boolean); continue; }\n    if ((m = /^(?:Sony's title list|Sonys Titel-Liste).*?:\\s*(.+)$/.exec(l))) r.appdb = m[1];\n    if ((m = /^([\\d.,]+) (entries found|Einträge gefunden)/.exec(l))) r.gefunden = Math.round(zahlAus(m[1], m[2].startsWith('E')) || 0);\n    if ((m = /^(?:deleted|gelöscht|eliminado|excluído)\\s{2,}(?=[^\\s–])(.+)$/.exec(l)) && r.geloescht.length < 400) r.geloescht.push(m[1].trim());\n    if (/^(FEHLER|ERROR)\\s{2,}/.test(l) && r.fehler_zeilen.length < 100) r.fehler_zeilen.push(l);\n  }\n  // „abgebrochen\" nur, wenn danach nichts gelöscht wurde (sonst: einmal abgebrochen, dann doch bereinigt)\n  if (r.abgebrochen && r.freigeraeumt_gb > 0) r.abgebrochen = false;\n  // dasselbe Spiel nur einmal (Haupt- und Unterzeile)\n  const seen = new Map();\n  for (const s of r.spiele) {\n    if (!seen.has(s.id)) seen.set(s.id, s);\n    else seen.get(s.id).spiel_bleibt = seen.get(s.id).spiel_bleibt || s.spiel_bleibt;\n  }\n  r.spiele = [...seen.values()];\n  return r;\n}\n\n// ---------------------------------------------------------------- Programme zusammenführen\n// Ein Programm taucht unter mehreren Namen auf (Kachel, Prozessname, Ordner) - zusammengefasst unter einem Namen.\nconst PROG_GLEICH = {\n  payloadmanager: 'pldmgr', webfilemanager: 'webfilemgr', ps5uploadminion: 'ps5upload', ps5uinstconn: 'ps5upload', shadowmount: 'shadowmountplus',\n  prosperomanager: 'prosperomgr', kstufflite: 'kstuff', kstuffng: 'kstuff', ftpsrvdrakmor: 'ftpsrv', zftpd: 'ftpsrv', pkgmanager: 'pkgmgr',\n  lz4gamecompressor: 'lz4compression', spielekompressor: 'gamecompressor', gt7p: 'gt7patcher', pstore: 'prosperostore', ps5appdumper: 'appdumper',\n  // 28.11.2026, an den Protokollen geprüft: HearBridge-PS5 nutzt denselben Ordner /data/hearbridge wie HearBridge (Kachel HRBG00001);\n  // ps5-dump-forge.elf steht in #101 und #262 zusammen mit der Kachel Dump Forge (PDFG00001) und deren Ordner dumpforge;\n  // playden-games ist Playdens eigener Spiele-Ordner. NICHT zusammen: EglantinePS5 (/data/eglantineps5) und EdGlantine PS5 (/data/eden-nx2),\n  // PS5SX2 Helper und PS5SX3Helper, dpi und dpiv2, onion_* / hen_* / hyperhen_*.\n  hearbridgeps5: 'hearbridge', ps5dumpforge: 'dumpforge', playdengames: 'playden',\n};\nconst PROG_NAME = {\n  pldmgr: 'Payload Manager', webfilemgr: 'Web File Manager', ps5upload: 'ps5upload', shadowmountplus: 'ShadowMount+', prosperomgr: 'Prospero Manager',\n  kstuff: 'kstuff', ftpsrv: 'FTP-Server', etahen: 'etaHEN', pkgmgr: 'PKG Manager', playden: 'Playden', prosperoeden: 'ProsperoEden', patchdl: 'PatchDL',\n  cheatrunner: 'CheatRunner', krakenmount: 'Kraken Mount', pcsx2: 'PCSX2', lz4compression: 'LZ4 Game Compressor', gamecompressor: 'Game Compressor',\n  klogsrv: 'klogsrv', elfldr: 'elfldr (ELF-Lader)', nanodns: 'nanodns', gt7patcher: 'GT7Patcher', prosperostore: 'ProsperoStore', orbitstore: 'Orbit Store',\n  titancore: 'TITAN CORE', dumpforge: 'Dump Forge', homebrewlauncher: 'Homebrew Launcher', ps5medic: 'PS5 Medic', bfpilot: 'BFpilot',\n  spectrumlibrary: 'Spectrum Library', ps4mount: 'PS4Mount', garlicsavemgr: 'Garlic Save Manager', tabshifter: 'TabShifter', appdumper: 'App Dumper',\n  hearbridge: 'HearBridge', apremuupdater: 'APR Emu Updater',\n};\nfunction programmSchluessel(n) {\n  let k = String(n || '').trim().toLowerCase()\n    .replace(/\\.(elf|bin)$/, '')\n    .replace(/[_\\-\\s]*v?\\d+(\\.\\d+)+.*$/, '')\n    .replace(/[^a-z0-9]+/g, '');\n  return PROG_GLEICH[k] || k;\n}\nfunction programmeAus(prot, hg) {\n  const m = new Map();\n  const dazu = (n, quelle) => {\n    const k = programmSchluessel(n);\n    if (!k || k === 'payload' || k === 'ps5cleanup' || k === 'eboot') return;\n    if (!m.has(k)) m.set(k, { name: PROG_NAME[k] || String(n).trim().replace(/\\.elf$/, ''), quellen: [] });\n    if (!m.get(k).quellen.includes(quelle)) m.get(k).quellen.push(quelle);\n  };\n  if (prot) {\n    prot.tools.forEach((t) => dazu(t.name, 'Kachel'));\n    prot.ohne_kachel.forEach((t) => dazu(t.name, 'ohne Kachel'));\n    prot.beendet.forEach((t) => dazu(t, 'lief'));\n    prot.private.forEach((t) => dazu(t, 'Daten'));\n    (prot.sonstiges || []).forEach((t) => dazu(t, 'Sonstiges'));\n  }\n  hg.forEach((t) => dazu(t, 'lief'));\n  return [...m.values()];\n}\n\n// ---------------------------------------------------------------- eine Rückmeldung lesbar machen\nconst GR_TEXT = { fehlt: 'Etwas fehlte in der Liste', zuordnung: 'Falsch zugeordnet', loeschen: 'Löschen ging nicht', haengt: 'App hing' };\nconst BT_TEXT = { a: 'App', e: 'ELF-Oberfläche', w: 'nur Browser' };\nconst SM_TEXT = { 0: 'keine Spiele', 1: 'Spiele vorhanden', 2: 'angehalten', 3: 'unklar' };\nconst karte = (tab, k) => (tab && tab[k] ? tab[k][0] : k);\nfunction codeText(c) {\n  if (!c || c === '-') return 'ohne Code';\n  if (c === 'g-550') return 'Zugriff verweigert oder Datei nicht da';\n  const kt = { EACCES: 'Zugriff verweigert', EPERM: 'nicht erlaubt', ENOENT: 'nicht gefunden', EBUSY: 'gerade in Benutzung', ENOTEMPTY: 'Ordner nicht leer', EROFS: 'schreibgeschützt', EINVAL: 'von der Konsole abgelehnt', EIO: 'Lesefehler', ENOSPC: 'kein Platz', 'g-451': 'von der Konsole abgelehnt' }[c];\n  if (kt) return `${kt} (${c.replace('g-', '')})`;   /* 30.12.2026: Klartext statt „EACCES · Reste“ */\n  return karte(KARTEN.GRUND, c);\n}\nfunction zaehlerListe(s, tabs) {\n  const out = [];\n  for (const teil of String(s || '').split('~')) {\n    const i = teil.lastIndexOf('*');\n    if (i < 1) continue;\n    const k = teil.slice(0, i), n = teil.slice(i + 1);\n    const text = k.split('.').map((x) => { for (const t of tabs) if (t[x]) return t[x][0]; return x; }).join(' · ');\n    out.push({ k, text, anz: /^\\d+$/.test(n) ? Number(n) : n });\n  }\n  return out;\n}\n\n// NEU 15.12.2026: Kennungen der App für bekannte Nicht-Fehler (ab 1.9). Sind ALLE Fehler einer Meldung solche und ist sie nicht von Hand\n// eingeordnet, gilt sie von selbst als „kein Fehler“ - Rückgabe: der Vermerk (wie Spalte einordnung) oder null. r = datensatz(...)\nconst NICHT_FEHLER = { 'g-appzu': 'Bilder/Videos blieben, weil die PS5 Cleanup-App nicht offen war', 'g-spoffen': 'Spielstand blieb, weil sein Spiel offen war' };\nfunction automatischeEinordnung(r) {\n  if (!r || String(r.einordnung || '').trim() || !Array.isArray(r.fehler_liste) || !r.fehler_liste.length) return null;\n  // Prüfung 678 (P2-2): hat der Nutzer einen 👎-Grund gewählt, etwas geschrieben, oder steht ein Ablauffehler im Protokoll, entscheidet ein Mensch\n  if (r.gr || String(r.text || '').trim() || (r.prot && Array.isArray(r.prot.ablauf_fehler) && r.prot.ablauf_fehler.length)) return null;\n  if (!r.fehler_liste.every((e) => Object.prototype.hasOwnProperty.call(NICHT_FEHLER, e.code))) return null;\n  return 'kein_fehler|automatisch: ' + [...new Set(r.fehler_liste.map((e) => NICHT_FEHLER[e.code]))].join('; ') + ' – Bedienung, kein Programmfehler.';\n}\n\n// NEU 30.12.2026 (#3494 „1.9.2“): von jemand anderem aus dem offenen Quellcode gebaut - Regel und Liste: src/index.js FASSUNGEN / istFremd\nfunction istFremd(z) {\n  const f = KARTEN.FASSUNGEN;\n  if (!f || !z || !z.v || !z.bd || z.b === 't') return false;\n  const l = Object.prototype.hasOwnProperty.call(f, z.v) ? f[z.v] : [];\n  return l !== null && !l.includes(String(z.bd));\n}\n\n// z = eine Zeile aus /uebersicht.json (Spaltennamen wie in der Datenbank), prot = ausgewertetes Protokoll oder null\nfunction datensatz(z, prot) {\n  const r = { ...z, hat_protokoll: Boolean(z.mit_protokoll), prot: prot || null, fremd: istFremd(z) };\n  r.konsole = konsoleAus(z.m, prot ? prot.modell_voll : null, z.dd);\n  const sp = typeof z.sp === 'string' && z.sp.length === 3 ? z.sp : null;\n  r.speicher = sp ? ['M.2', 'erweitert', 'USB'].filter((_, i) => sp[i] === '1') : null;\n  r.jb_liste = String(z.jb || '').split(',').filter(Boolean).map((j) => karte(KARTEN.JB, j));\n  r.hg_liste = String(z.hg || '').split(/[,~ ]+/).filter(Boolean);\n  r.bereiche = null;\n  if (z.a) {\n    r.bereiche = {};\n    String(z.a).split('.').forEach((v, i) => { if (KARTEN.BEREICHE[i] && /^\\d+$/.test(v)) r.bereiche[KARTEN.BEREICHE[i][1]] = Number(v); });\n  }\n  const e = Array.isArray(z.e) ? z.e : [];\n  r.fehler_liste = e.map((f) => ({\n    schritt: karte(KARTEN.SCHRITT, f.schritt), art: karte(KARTEN.ART, f.art), ort: f.ort ? karte(KARTEN.ORT, f.ort) : '',\n    code: f.code || '-', code_text: codeText(f.code), anz: f.anz || 1, key: `${f.schritt}.${f.art}.${f.code || '-'}`,\n  }));\n  r.uz_liste = String(z.uz || '').split('~').filter(Boolean).map((t) => ({ text: t.split('*')[0], anz: t.split('*')[1] || '' }));\n  r.db_liste = String(z.db || '').split('.').filter((t) => /^[a-z]\\d+$/.test(t)).map((t) => ({ text: karte(KARTEN.DB_KZ, t[0]), anz: Number(t.slice(1)) }));\n  r.hb_liste = zaehlerListe(z.hb, [KARTEN.PROG]);\n  r.ek_liste = zaehlerListe(z.ek, [KARTEN.WEG, KARTEN.ART]);\n  r.gr_text = GR_TEXT[z.gr] || null;\n  r.bt_text = BT_TEXT[z.bt] || null;\n  r.sm_text = z.sm === null || z.sm === undefined ? null : (SM_TEXT[z.sm] || null);\n  r.programme = programmeAus(prot, r.hg_liste);\n  return r;\n}\n";
const UEBERSICHT_OBERFLAECHE_JS = "// PS5 Cleanup – Oberfläche der Übersicht (/uebersicht). Läuft im Browser; Daten kommen von /uebersicht.json (gleiche Anmeldung).\n// Sicherheit: keine Klick-Befehle im HTML (die Seite erlaubt nur Skripte mit Einmal-Schlüssel), alle Texte aus Rückmeldungen\n// gehen durch esc() - sie stammen von fremden Konsolen.\n// NEU 09.12.2026 (freigegebener Entwurf, doku/RUECKMELDESEITE_NEU.md): Themen, Kennzahlen mit Balken, „Braucht dich“,\n// Fehler nach Ursache, Ansicht nach Tagen (daneben „Liste wie bisher“), je Reiter 3 Kennzahlen und Karten. Alle bisherigen\n// Tabellen (sortierbar, anklickbar) stehen unverändert unter „Alle Tabellen wie bisher“.\n(function () {\n  'use strict';\n  const $ = (s) => document.querySelector(s);\n  const esc = (s) => String(s ?? '').replace(/[&<>\"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '\"': '&quot;', \"'\": '&#39;' }[c]));\n  // 23.12.2026 (da_Chris86): nie aufrunden - abgerundet auf eine Nachkommastelle, 100 % nur, wenn wirklich alle; Text mit Komma\n  const pct = (a, b) => (b ? Math.floor((a * 1000) / b + 1e-9) / 10 : 0);\n  const pz = (x) => (Number.isInteger(x) ? String(x) : x.toFixed(1).replace('.', ','));\n  const pctT = (a, b) => pz(pct(a, b));\n  const zahl = (n) => Number(n || 0).toLocaleString('de-DE');\n  const fmtGB = (g) => (g == null ? '–' : g >= 1 ? g.toFixed(1).replace('.', ',') + ' GB' : g * 1024 >= 1 ? Math.round(g * 1024) + ' MB' : '< 1 MB');\n  const UHR = new Intl.DateTimeFormat('de-DE', { timeZone: 'Europe/Berlin', day: '2-digit', month: '2-digit', hour: '2-digit', minute: '2-digit' });\n  const UHR_LANG = new Intl.DateTimeFormat('de-DE', { timeZone: 'Europe/Berlin', day: '2-digit', month: '2-digit', year: 'numeric', hour: '2-digit', minute: '2-digit' });\n  // NEU (da_Chris86 26.11.2026: \"ich sehe nicht die Uhrzeit\"): Datum und Uhrzeit untereinander, in der Zeile nie abgeschnitten\n  const TAG = new Intl.DateTimeFormat('de-DE', { timeZone: 'Europe/Berlin', weekday: 'short', day: '2-digit', month: '2-digit', year: 'numeric' });\n  const TAG_KEY = new Intl.DateTimeFormat('en-CA', { timeZone: 'Europe/Berlin', year: 'numeric', month: '2-digit', day: '2-digit' });\n  const NUR_UHR = new Intl.DateTimeFormat('de-DE', { timeZone: 'Europe/Berlin', hour: '2-digit', minute: '2-digit' });\n  const eingang = (z) => { const d = new Date(z); return isNaN(d) ? '–' : `${TAG.format(d)} · ${NUR_UHR.format(d)} Uhr`; };\n  const zeitZelle = (z) => { const d = new Date(z); return isNaN(d) ? '<span class=\"sm\">–<\/span>' : `<span class=\"zt\"><span>${esc(UHR.format(d).split(',')[0])}<\/span><b>${esc(NUR_UHR.format(d))} Uhr<\/b><\/span>`; };\n  const tagVon = (z) => { const d = new Date(z); return isNaN(d) ? '' : TAG_KEY.format(d); };\n  const isHB = (id) => /^(FAKE|PPSA9\\d{4})/.test(id || '');   /* 12.12.2026: Homebrew nutzt PPSA9xxxx, nicht nur PPSA99xxx (RecompStore PPSA92000, Prospero Themes PPSA90210 …) */\n  const avg = (a) => { a = a.filter((x) => x != null && !isNaN(x)); return a.length ? a.reduce((s, x) => s + x, 0) / a.length : null; };\n  /* NEU 12.12.2026 (Seitenprüfung): Zeiten als Median - ein Lauf mit 4,8 Stunden (#1391) hob den Durchschnitt von 1.7 von 9,5 auf 87,8 s */\n  const med = (a) => { a = a.filter((x) => x != null && !isNaN(x)).sort((x, y) => x - y); if (!a.length) return null; const m = a.length >> 1; return a.length % 2 ? a[m] : (a[m - 1] + a[m]) / 2; };\n  const meldungen = (n) => `${zahl(n)} Meldung${n === 1 ? '' : 'en'}`;\n  const komma = (x, d = 1) => (x == null ? '–' : x.toFixed(d).replace('.', ','));\n  const LAUFW_ERKL = '„unklar\" heißt: Die PS5 meldet „Entkoppeln nicht fertig\". Häufigster Grund: Ein Laufwerk war gekoppelt und wurde abgesteckt, z. B. in eine andere Konsole umgesteckt. Die App fragt außerdem ohne Laufwerks-Kennung, die Antwort ist deshalb nur ungefähr.';\n  const NEUESTE = typeof KARTEN.NEUESTE === 'string' ? KARTEN.NEUESTE : '';\n  const SPRACHE = { en: 'Englisch', pt: 'Portugiesisch', es: 'Spanisch', de: 'Deutsch', fr: 'Französisch', ar: 'Arabisch', it: 'Italienisch', ru: 'Russisch',\n    pl: 'Polnisch', th: 'Thai', nl: 'Niederländisch', 'zh-hans': 'Chinesisch (vereinfacht)', 'zh-hant': 'Chinesisch (traditionell)', tr: 'Türkisch', vi: 'Vietnamesisch',\n    id: 'Indonesisch', el: 'Griechisch', cs: 'Tschechisch', ja: 'Japanisch', ko: 'Koreanisch', sv: 'Schwedisch', da: 'Dänisch', fi: 'Finnisch', no: 'Norwegisch',\n    nb: 'Norwegisch', hu: 'Ungarisch', ro: 'Rumänisch', uk: 'Ukrainisch' };\n  const spracheName = (c) => SPRACHE[String(c).toLowerCase()] || String(c);\n\n  // ---------- Thema (Nacht / Grafit / Hell) und Ansicht merken - nur in diesem Browser\n  const merke = (k, v) => { try { localStorage.setItem(k, v); } catch (e) { /* ohne Speicher geht es auch */ } };\n  const gemerkt = (k) => { try { return localStorage.getItem(k); } catch (e) { return null; } };\n  const THEMEN = ['nacht', 'grafit', 'hell'];\n  function thema(t) {\n    if (!THEMEN.includes(t)) t = 'nacht';\n    document.documentElement.dataset.thema = t;\n    document.querySelectorAll('[data-thema-wahl]').forEach((b) => { const an = b.dataset.themaWahl === t; b.classList.toggle('on', an); b.setAttribute('aria-pressed', an); });\n  }\n  thema(gemerkt('ps5c_thema'));\n  const ANSICHTEN = ['tage', 'fw', 'ver', 'typ', 'liste'];\n  let ANSICHT = ANSICHTEN.includes(gemerkt('ps5c_ansicht')) ? gemerkt('ps5c_ansicht') : 'tage';\n  function ansichtKnoepfe() { document.querySelectorAll('[data-ansicht]').forEach((b) => { const an = b.dataset.ansicht === ANSICHT; b.classList.toggle('on', an); b.setAttribute('aria-pressed', an); }); }\n  ansichtKnoepfe();\n\n  let BASIS = [];\n  const PROT = new Map();\n  /* NEU 15.12.2026 (Seitenprüfung: gut 7 s, bis alles da ist, mit jeder Meldung mehr): ein Protokoll ändert sich nie - Protokolle und ihre\n   * Auswertung bleiben in diesem Browser gespeichert (IndexedDB), geholt und ausgewertet werden nur neue. Die gespeicherte Auswertung gilt\n   * nur zum selben Auswertungs-Skript (Prüfsumme seines Textes) - ändert es sich, wird einmal neu ausgewertet. Ohne Speicher wie bisher.\n   * Abmelden löscht den Speicher. */\n  const AUSW = new Map();\n  const AUSW_KEY = (() => {\n    const s = [...document.scripts].map((x) => x.textContent).find((t) => t.includes('function protokollAuswerten')) || '';\n    let h = 2166136261; for (let i = 0; i < s.length; i++) { h ^= s.charCodeAt(i); h = Math.imul(h, 16777619); }\n    return (h >>> 0).toString(36) + ':' + s.length;\n  })();\n  const SP_NAME = 'ps5c_uebersicht';\n  const spOeffnen = () => new Promise((ok) => {\n    try {\n      const q = indexedDB.open(SP_NAME, 1);\n      q.onupgradeneeded = () => { q.result.createObjectStore('prot', { keyPath: 'id' }); };\n      q.onsuccess = () => ok(q.result); q.onerror = () => ok(null); q.onblocked = () => ok(null);\n    } catch (e) { ok(null); }\n  });\n  const spAlle = (db) => new Promise((ok) => {\n    try { const q = db.transaction('prot').objectStore('prot').getAll(); q.onsuccess = () => ok(q.result || []); q.onerror = () => ok([]); } catch (e) { ok([]); }\n  });\n  const spSchreiben = (db, rein, raus) => new Promise((ok) => {\n    try {\n      const t = db.transaction('prot', 'readwrite'), st = t.objectStore('prot');\n      for (const x of rein) { try { st.put(x); } catch (e) { try { st.put({ id: x.id, p: x.p }); } catch (e2) { /* nicht speicherbar - dann nächstes Mal neu */ } } }\n      for (const id of raus) st.delete(id);\n      t.oncomplete = () => ok(true); t.onerror = t.onabort = () => ok(false);\n    } catch (e) { ok(false); }\n  });\n  const GESPEICHERT = new Map();   // id -> Schlüssel der gespeicherten Auswertung ('' = nur das Protokoll)\n  const auswertung = (id) => { if (!AUSW.has(id)) AUSW.set(id, protokollAuswerten(PROT.get(id))); return AUSW.get(id); };\n  let SP_DB = null;   /* Prüfung 678 (P3-7): offene Verbindung - vor dem Löschen schließen, sonst wartet die Löschanfrage */\n  const spLoeschen = () => { try { if (SP_DB) SP_DB.close(); SP_DB = null; indexedDB.deleteDatabase(SP_NAME); } catch (e) { /* egal */ } };\n  document.querySelectorAll('form[action=\"/abmelden\"]').forEach((f) => f.addEventListener('submit', spLoeschen));\n  let D = [], FREMD = [];   /* NEU 30.12.2026 (#3494 „1.9.2“): FREMD = fremde Fassungen - nur in der Liste (gekennzeichnet), in keiner Zahl und keiner Auswertung */\n  const mitFremden = () => (FREMD.length ? [...D, ...FREMD].sort((a, b) => b.id - a.id) : D);\n  let protokolleFertig = false;\n  let gescheitert = false;\n\n  // ---------- Laden\n  function status(t, fehler) { const s = $('#status'); s.textContent = t || ''; s.className = 'status' + (t ? ' an' : '') + (fehler ? ' b' : ''); }\n  async function holeTeil(teil, ab) {\n    const a = await fetch(`/uebersicht.json?teil=${teil}&ab=${ab}`, { credentials: 'same-origin', cache: 'no-store' });\n    if (a.status === 401 || a.status === 403 || /\\/anmelden/.test(a.url)) spLoeschen();   /* Prüfung 678 (P3-7): Anmeldung abgelaufen - Speicher weg */\n    if (!a.ok) throw new Error(`Antwort ${a.status}`);\n    return a.json();\n  }\n  function baue() {\n    const alle = BASIS.map((z) => datensatz(z, PROT.has(z.id) ? auswertung(z.id) : null)).sort((a, b) => b.id - a.id);\n    D = alle.filter((r) => !r.fremd); FREMD = alle.filter((r) => r.fremd);\n    /* NEU 12.12.2026 (da_Chris86 08:18: „wenn es kein Fehler von uns war, Daumen hoch, fertig“): ein 👎, das nach Prüfung als\n     * „kein Fehler“ eingeordnet ist, gilt überall als 👍 - in der Liste, oben in der Zufriedenheit, je Version und je Tag.\n     * Der Vermerk selbst bleibt (Spalte einordnung, im Eintrag sichtbar); r.wertung_nutzer hält fest, was der Nutzer gewählt hatte. */\n    /* NEU 15.12.2026: Kennungen der App für bekannte Nicht-Fehler (1.9) - eine Meldung, deren Fehler alle solche sind, ist ohne Handarbeit\n     * „kein Fehler“; eine Einordnung von Hand geht vor */\n    for (const r of alle) { const a = eo(r).k ? null : automatischeEinordnung(r); if (a) r.einordnung = a; }   /* Regel: auswertung.js */\n    for (const r of alle) {\n      r.wertung_nutzer = r.wertung; r.fehler_liste_alle = r.fehler_liste;\n      if (eo(r).k === 'kein_fehler') { if (r.wertung === 'problem') r.wertung = 'gut'; r.fehler_liste = []; }   /* auch nicht „mit Fehlern“ (da_Chris86 08:26) */\n    }\n  }\n  function neuZeichnen() {\n    const offen = [...document.querySelectorAll('details.row[open]')].map((d) => d.dataset.id);\n    HALTEN = offen; baue(); alles(); HALTEN = [];\n    offen.forEach((id) => { const d = document.querySelector(`details.row[data-id=\"${id}\"]`); if (d) d.open = true; });\n  }\n  async function lade() {\n    try {\n      status('Lade Rückmeldungen …');\n      // bis zum Ende laden; nur abbrechen, wenn der Server nicht weiterkommt (sonst Endlosschleife) - Codex-Prüfung 548: keine feste Obergrenze\n      for (let ab = 0; ;) {\n        const j = await holeTeil('basis', ab);\n        BASIS.push(...j.zeilen);\n        if (!j.weiter) break;\n        if (!(j.bis > ab)) throw new Error('Rückmeldungen: Server kommt nicht weiter');\n        ab = j.bis;\n      }\n      baue(); alles(); oeffneAnker();\n      // Protokolle: die Nummern sind aus den Rückmeldungen bekannt - darum 4 Stücke gleichzeitig (Stück = KARTEN.PROT_STUECK ab einer Nummer)\n      const ids = BASIS.filter((z) => z.mit_protokoll).map((z) => z.id).sort((a, b) => a - b);\n      const idSet = new Set(ids);\n      const db = await spOeffnen(); SP_DB = db;   // NEU 15.12.2026: gespeicherte Protokolle zuerst\n      const spRaus = [];\n      if (db) for (const x of await spAlle(db)) {\n        if (!idSet.has(x.id) || typeof x.p !== 'string') { spRaus.push(x.id); continue; }\n        PROT.set(x.id, x.p);\n        if (x.k === AUSW_KEY && x.a) { AUSW.set(x.id, x.a); GESPEICHERT.set(x.id, x.k); } else GESPEICHERT.set(x.id, '');\n      }\n      const S = KARTEN.PROT_STUECK || 5, starts = [];\n      for (let i = 0; i < ids.length; i += S) if (ids.slice(i, i + S).some((id) => !PROT.has(id))) starts.push(i === 0 ? 0 : ids[i - 1]);   // nur Stücke mit Neuem\n      // gescheitert = ein Abruf ging schief: die anderen hören auf und überschreiben die Fehlermeldung nicht (Codex-Prüfung 549)\n      const anzeigen = () => { if (!gescheitert) status(`Protokolle werden ausgewertet: ${PROT.size} von ${ids.length} …`); };\n      let naechstes = 0;\n      const arbeiter = async () => {\n        while (naechstes < starts.length && !gescheitert) {\n          try {\n            const j = await holeTeil('protokolle', starts[naechstes++]);\n            if (gescheitert) return;\n            for (const x of j.zeilen) PROT.set(x.id, x.p);\n          } catch (e) { gescheitert = true; throw e; }\n          anzeigen();\n        }\n      };\n      anzeigen();\n      await Promise.all([arbeiter(), arbeiter(), arbeiter(), arbeiter()]);\n      // fehlt noch eins (z. B. andere Stückgröße am Server), der Reihe nach ab dort bis zum Ende\n      const fehlt = ids.findIndex((id) => !PROT.has(id));\n      if (fehlt >= 0) {\n        for (let ab = fehlt === 0 ? 0 : ids[fehlt - 1]; ;) {\n          const j = await holeTeil('protokolle', ab);\n          for (const x of j.zeilen) PROT.set(x.id, x.p);\n          anzeigen();\n          if (!j.weiter) break;\n          if (!(j.bis > ab)) throw new Error('Protokolle: Server kommt nicht weiter');\n          ab = j.bis;\n        }\n      }\n      protokolleFertig = true;\n      neuZeichnen();\n      status('');\n      // NEU 15.12.2026: Neues und neu Ausgewertetes speichern, Gelöschtes aus dem Speicher nehmen (im Hintergrund, Fehler egal)\n      if (db) {\n        const rein = ids.filter((id) => PROT.has(id) && GESPEICHERT.get(id) !== AUSW_KEY).map((id) => ({ id, p: PROT.get(id), k: AUSW_KEY, a: auswertung(id) }));\n        spSchreiben(db, rein, spRaus);\n      }\n    } catch (e) {\n      gescheitert = true;\n      // was schon da ist, trotzdem zeigen (offene Zeilen bleiben offen)\n      if (BASIS.length) neuZeichnen();\n      status('Laden fehlgeschlagen: ' + e.message + ` – ${PROT.size} Protokolle ausgewertet, Rest fehlt. Seite neu laden.`, true);\n    }\n  }\n  function oeffneAnker() {\n    const m = /^#m(\\d+)$/.exec(location.hash);\n    if (!m) return;\n    const r = mitFremden().find((x) => String(x.id) === m[1]);\n    if (!r) return;\n    tab('liste');\n    // Prüfung 633: liegt die Meldung im Archiv oder passt nicht zum Filter, erst alle Filter lösen (Link aus der Benachrichtigung)\n    if (!passt(r)) filterLoesen();\n    liste(m[1]);\n    const d = document.querySelector(`details.row[data-id=\"${m[1]}\"]`);\n    if (d) { d.open = true; d.scrollIntoView({ block: 'start' }); }\n  }\n  function zeigeMeldung(id) {\n    if (location.hash === '#m' + id) oeffneAnker(); else location.hash = 'm' + id;\n  }\n\n  // ---------- Filter\n  const F = { suche: '', erg: '', typ: '', ver: '', fw: '', reg: '', sl: '', lw: '', sp: '', art: '', jb: '', extra: null, sort: 'neu', ans: 'aktuell' };\n  /* NEU 30.12.2026 (da_Chris86 21:51: „was man noch alles ausfiltern kann“, „nach Firmware der Konsole“): Filter mit eigener Auswahl.\n   * w(r) = Wert(e) einer Meldung, name = Anzeige, reihe = Reihenfolge der Auswahl. Alle Zahlen dahinter zählen die eigenen Fassungen */\n  const ART_NAME = { auswahl: 'Auswahl gelöscht', komplett: 'Alles bereinigt', sichern: 'Gesichert', zurueck: 'Zurückgeholt' };\n  const FELDER = {\n    typ: { id: 'fTyp', titel: 'Konsole', alle: 'alle Konsolen', w: (r) => (r.konsole.typ === '?' ? null : r.konsole.typ), reihe: (a, b) => (TYP_REIHE[a[0]] ?? 9) - (TYP_REIHE[b[0]] ?? 9) },\n    ver: { id: 'fVer', titel: 'Version', alle: 'alle Versionen', w: (r) => r.v || null, name: (k) => 'Version ' + k, reihe: (a, b) => vgl(b[0], a[0]) },\n    fw: { id: 'fFw', titel: 'Firmware', alle: 'alle Firmwares', w: (r) => r.fw || null, reihe: (a, b) => vgl(b[0], a[0]) },\n    reg: { id: 'fReg', titel: 'Region', alle: 'alle Regionen', w: (r) => (r.konsole.region_kurz === '?' ? null : r.konsole.region_kurz) },\n    sl: { id: 'fSl', titel: 'Sprache', alle: 'alle Sprachen', w: (r) => r.sl || null, name: (k) => spracheName(k) },\n    lw: { id: 'fLw', titel: 'Laufwerk', alle: 'egal', w: (r) => lw(r), name: (k) => ({ mit: 'mit Laufwerk', ohne: 'ohne Laufwerk', unklar: 'unklar' }[k] || k) },\n    sp: { id: 'fSp', titel: 'Zusatzspeicher', alle: 'egal', w: (r) => speicherVon(r), name: (k) => (k === 'nichts' ? 'nichts eingesteckt' : k) },\n    art: { id: 'fArt', titel: 'Was gemacht', alle: 'alles', w: (r) => r.art || null, name: (k) => ART_NAME[k] || k },\n    jb: { id: 'fJb', titel: 'Jailbreak', alle: 'alle', w: (r) => r.jb_liste },\n  };\n  const hatWert = (feld, r) => [].concat(FELDER[feld].w(r) ?? []).includes(F[feld]);\n  const FELD_MEHR = ['reg', 'sl', 'lw', 'sp', 'art', 'jb'];\n  const feldAktiv = () => Object.keys(FELDER).filter((k) => k !== 'typ' && F[k]);   /* diese Filter gehen wie die Version über alles, auch über das Archiv */\n  // NEU 07.12.2026 (da_Chris86: \"unsere Seite des Feedbacks optimieren, alte Protokolle oder Feedbacks rausnehmen\"): nichts löschen,\n  // nur die Liste aufräumen - \"Aktuell\" zeigt die zwei neuesten Versionen und jedes noch offene 👎; der Rest liegt im Archiv\n  // (Auswahl \"Alle\"). Suche, Versionsauswahl und Klick-Filter aus den Auswertungen gehen immer über alles.\n  let AKTUELL = new Set();\n  let VERS_AUF = [];   // Versionen mit mindestens 3 Meldungen, älteste zuerst\n  // 09.12.2026 (da_Chris86: \"fällt dir was auf\"): \"Aktuell\" nach Datum statt nach Version - mit der Regel \"zwei neueste Versionen\" rutschte 1.5\n  // ins Archiv, sobald 1.7 drei Meldungen hatte, obwohl 1.5 noch täglich Dutzende Meldungen bekam (heute 43, die Liste zeigte 35)\n  const AKTUELL_TAGE = 14;\n  const ms = (r) => +new Date(r.zeit) || 0;\n  const alt = (r) => ms(r) < Date.now() - AKTUELL_TAGE * 86400000;\n  const istAktuell = (r) => !alt(r) || eoOffen(r);\n  const ueberAlles = () => Boolean(F.suche || F.extra || feldAktiv().length);\n  const imArchiv = (r) => F.ans === 'aktuell' && !ueberAlles() && !istAktuell(r);\n  const frei = (r) => (r.prot && r.prot.freigeraeumt_gb != null ? r.prot.freigeraeumt_gb : -1);\n  const LISTE_SORT = {\n    neu: (a, b) => ms(b) - ms(a) || b.id - a.id,\n    alt: (a, b) => ms(a) - ms(b) || a.id - b.id,\n    problem: (a, b) => (a.wertung === 'gut') - (b.wertung === 'gut') || ms(b) - ms(a),\n    modell: (a, b) => (TYP_REIHE[a.konsole.typ] ?? 9) - (TYP_REIHE[b.konsole.typ] ?? 9) || String(a.m || '').localeCompare(String(b.m || ''), 'de', { numeric: true }) || ms(b) - ms(a),\n    fw: (a, b) => vgl(b.fw || '0', a.fw || '0') || ms(b) - ms(a),\n    fwalt: (a, b) => vgl(a.fw || '99', b.fw || '99') || ms(b) - ms(a),\n    ver: (a, b) => vgl(b.v || '0', a.v || '0') || ms(b) - ms(a),\n    frei: (a, b) => frei(b) - frei(a) || ms(b) - ms(a),   /* ohne Messwert ganz unten, 0 GB davor (Codex-Prüfung 558) */\n    fehler: (a, b) => b.fehler_liste.reduce((s, e) => s + (+e.anz || 1), 0) - a.fehler_liste.reduce((s, e) => s + (+e.anz || 1), 0) || ms(b) - ms(a),\n  };\n  // NEU 30.11.2026 (da_Chris86: \"bei allen, die negativ bewertet worden sind, einen kleinen Kommentar ... ob der Fehler behoben worden ist\"):\n  // Vermerk des Entwicklers in der Spalte einordnung - \"behoben|Text\", \"kein_fehler|Text\" oder \"offen|Text\"; ohne Vermerk gilt ein 👎 als offen\n  function eo(r) { const s = String(r.einordnung || ''), i = s.indexOf('|'); const k = i < 0 ? s : s.slice(0, i); return { k: ['behoben', 'kein_fehler', 'offen'].includes(k) ? k : '', t: i < 0 ? '' : s.slice(i + 1) }; }\n  const eoOffen = (r) => r.wertung === 'problem' && !['behoben', 'kein_fehler'].includes(eo(r).k);\n  const EO_NAME = { behoben: 'behoben', kein_fehler: 'kein Programmfehler', offen: 'offen', '': 'noch nicht eingeordnet' };\n  // NEU 09.12.2026: offenes 👎, dessen Vermerk „in X behoben“ sagt - wartet, bis X erschienen ist (X neuer als NEUESTE_VERSION)\n  const behobenIn = (r) => { const m = /\\bin (\\d+\\.\\d+(?:\\.\\d+)?) behoben/.exec(eo(r).t); return m ? m[1] : null; };\n  const wartet = (r) => { const x = eoOffen(r) ? behobenIn(r) : null; return Boolean(x && NEUESTE && vgl(x, NEUESTE) > 0); };\n  let FILTER = new Map();\n  let fz = 0;\n  function passtErg(r) {\n    if (F.erg === 'gut' && r.wertung !== 'gut') return false;\n    if (F.erg === 'problem' && r.wertung !== 'problem') return false;\n    if (F.erg === 'abbruch' && !(r.prot && r.prot.abgebrochen)) return false;\n    if (F.erg === 'fehler' && !r.fehler_liste.length) return false;\n    if (F.erg === 'fremd' && !r.fremd) return false;\n    if (F.erg === 'eo_offen' && (r.fremd || !eoOffen(r))) return false;\n    if (F.erg === 'eo_behoben' && !(r.wertung === 'problem' && eo(r).k === 'behoben')) return false;\n    if (F.erg === 'eo_kein' && !(r.wertung_nutzer === 'problem' && eo(r).k === 'kein_fehler')) return false;\n    if (F.erg === 'text' && !String(r.text || '').trim()) return false;\n    if (F.erg.startsWith('gr_') && !(r.wertung_nutzer === 'problem' && (r.gr_text || 'ohne Grund') === F.erg.slice(3))) return false;\n    return true;\n  }\n  function passt(r, ohneArchiv) {\n    if (r.fremd && F.extra) return false;   /* Klick auf eine Zahl zeigt genau, was sie gezählt hat */\n    if (!passtErg(r)) return false;\n    for (const k of Object.keys(FELDER)) if (F[k] && !hatWert(k, r)) return false;\n    if (!ohneArchiv && imArchiv(r)) return false;\n    if (F.extra && !F.extra.f(r)) return false;\n    if (F.suche && !suchtext(r).includes(F.suche.toLowerCase())) return false;\n    return true;\n  }\n  function suchtext(r) {\n    const p = r.prot || {};\n    return ['#' + r.id, r.m, p.modell_voll, r.fw, 'fw ' + r.fw, r.v, r.text, r.konsole.region, r.konsole.typ,\n      ...(p.spiele || []).map((x) => x.name + ' ' + x.id), ...(p.ps4 || []).map((x) => x.name + ' ' + x.id),\n      ...r.programme.map((x) => x.name), ...r.jb_liste, ...r.fehler_liste_alle.map((x) => x.code + ' ' + x.code_text), eo(r).t].join(' ').toLowerCase();\n  }\n  function filterLoesen() {\n    felderLeeren(); F.extra = null; F.ans = ''; $('#fAns').value = '';\n  }\n  function felderLeeren() {\n    F.suche = ''; F.erg = ''; $('#suche').value = ''; $('#fErg').value = '';\n    for (const k of Object.keys(FELDER)) { F[k] = ''; $('#' + FELDER[k].id).value = ''; }\n  }\n  const ERG_NAME = { gut: '👍 gut', problem: '👎 Problem', eo_offen: '👎 offen', eo_behoben: '👎 behoben', eo_kein: '👎 kein Programmfehler', abbruch: 'abgebrochen', fehler: 'mit Fehlern', text: 'mit Text vom Nutzer', fremd: 'fremde Fassungen' };\n  const ergName = (k) => ERG_NAME[k] || (k.startsWith('gr_') ? '👎 ' + k.slice(3) : k);\n  /* Auswahlfelder mit der Zahl dahinter: so viele Meldungen zeigt die Liste, wenn man genau das wählt (die übrigen Filter gelten schon).\n   * Was dann nichts zeigen würde, steht nicht zur Wahl; die eigene Wahl bleibt immer stehen */\n  const RANG = Object.fromEntries(Object.keys(FELDER).map((k) => [k, []]));   // feste Reihenfolge der Auswahl, damit sie beim Filtern nicht springt\n  function auswahlRang() { for (const [k, f] of Object.entries(FELDER)) RANG[k] = [...gruppeVon(D, f.w)].map(([w, rs]) => [String(w), rs]).sort(f.reihe || ((a, b) => b[1].length - a[1].length || a[0].localeCompare(b[0], 'de'))).map((x) => x[0]); }\n  function auswahlFuellen() {\n    const opt = (v, n, z) => `<option value=\"${esc(v)}\">${esc(n)}${z == null ? '' : ` (${zahl(z)})`}<\/option>`;\n    const felder = Object.keys(FELDER), Z = Object.fromEntries(felder.map((k) => [k, new Map()])), E = [], suche = F.suche.toLowerCase(), ganz = ueberAlles();\n    let fremde = 0;\n    if (!F.extra) for (const r of FREMD) {   /* fremde Fassungen zählen nur in ihrer eigenen Auswahl */\n      if (suche && !suchtext(r).includes(suche)) continue;\n      const weg = felder.filter((k) => F[k] && !hatWert(k, r)), hier = ganz || F.ans !== 'aktuell' || istAktuell(r);\n      if (!weg.length && hier) fremde++;\n      if (F.erg === 'fremd' && weg.length < 2) for (const k of weg.length ? weg : felder) if (k !== 'typ' || hier) for (const w of [].concat(FELDER[k].w(r) ?? [])) Z[k].set(String(w), (Z[k].get(String(w)) || 0) + 1);\n    }\n    for (const r of D) {\n      if ((F.extra && !F.extra.f(r)) || (suche && !suchtext(r).includes(suche))) continue;\n      const ergOk = passtErg(r), weg = felder.filter((k) => F[k] && !hatWert(k, r));\n      if (weg.length + (ergOk ? 0 : 1) > 1) continue;\n      const hier = ganz || F.ans !== 'aktuell' || istAktuell(r);\n      if (!weg.length && hier) E.push(r);\n      if (ergOk) for (const k of weg.length ? weg : felder) if (k !== 'typ' || hier) for (const w of [].concat(FELDER[k].w(r) ?? [])) Z[k].set(String(w), (Z[k].get(String(w)) || 0) + 1);\n    }\n    for (const [k, f] of Object.entries(FELDER)) {\n      const s = $('#' + f.id);\n      if (F[k] && RANG[k].length && !RANG[k].includes(F[k])) F[k] = '';\n      s.innerHTML = opt('', f.alle) + RANG[k].filter((w) => Z[k].get(w) || w === F[k]).map((w) => opt(w, f.name ? f.name(w) : w, Z[k].get(w) || 0)).join('');\n      s.value = F[k];\n    }\n    const n = (fn) => E.filter(fn).length, da = (v, name, z) => (z || v === F.erg ? opt(v, name, z) : ''), P = E.filter((r) => r.wertung_nutzer === 'problem');\n    const gruende = new Map([...new Set(D.filter((r) => r.wertung_nutzer === 'problem').map((r) => r.gr_text || 'ohne Grund'))].map((g) => [g, P.filter((r) => (r.gr_text || 'ohne Grund') === g).length]));\n    const kasten = (t, innen) => (innen ? `<optgroup label=\"${t}\">${innen}<\/optgroup>` : '');\n    $('#fErg').innerHTML = opt('', 'alle Ergebnisse') + da('gut', ERG_NAME.gut, n((r) => r.wertung === 'gut')) + da('problem', ERG_NAME.problem, n((r) => r.wertung === 'problem')) +\n      kasten('👎 nach Stand', da('eo_offen', 'offen / nicht eingeordnet', n(eoOffen)) + da('eo_behoben', 'behoben', n((r) => r.wertung === 'problem' && eo(r).k === 'behoben')) + da('eo_kein', 'kein Programmfehler', n((r) => r.wertung_nutzer === 'problem' && eo(r).k === 'kein_fehler'))) +\n      kasten('👎 nach Grund', [...gruende].sort((a, b) => b[1] - a[1] || a[0].localeCompare(b[0], 'de')).map(([g, z]) => da('gr_' + g, g, z)).join('')) +\n      kasten('Ablauf', da('text', ERG_NAME.text, n((r) => String(r.text || '').trim())) + da('fehler', ERG_NAME.fehler, n((r) => r.fehler_liste.length)) + da('abbruch', ERG_NAME.abbruch, n((r) => r.prot && r.prot.abgebrochen)) + da('fremd', ERG_NAME.fremd, fremde));\n    $('#fErg').value = F.erg; if ($('#fErg').value !== F.erg) { $('#fErg').value = ''; F.erg = ''; }\n  }\n  // Klickbare Zeile: Filter wird hier gemerkt, im HTML steht nur eine Nummer (data-f)\n  const filterWeg = (bereich) => document.querySelectorAll(bereich + ' [data-f]').forEach((e) => FILTER.delete(e.dataset.f));   /* vor dem Neuzeichnen eines Bereichs */\n  function klick(titel, f) { const k = 'f' + fz++; FILTER.set(k, { titel, f }); return `data-f=\"${k}\" tabindex=\"0\" role=\"button\"`; }\n  function zeigeGefiltert(k) {\n    const x = FILTER.get(k); if (!x) return;\n    felderLeeren(); F.extra = x;\n    tab('liste'); liste(); $('#alle').scrollIntoView({ block: 'start' });\n  }\n\n  // ---------- Bausteine: Balken und Karten\n  const teile = (xs) => `<div class=\"teile\">${xs.map(([p, f]) => `<i style=\"width:${Math.max(0, Math.min(100, p))}%;background:var(--${f})\"><\/i>`).join('')}<\/div>`;\n  // o = { t: Titel, h: Hinweis, zeilen: [{ name, wert, teile: [[Prozent, Farbe]], f: Filter, titel }], legende: [[Name, Farbe]], innen }\n  function karte(o) {\n    const z = o.zeilen.map((x) => `<div class=\"bz${x.f ? ' klickbar' : ''}\" ${x.f ? klick(x.titel || x.name, x.f) : ''}><div class=\"oben\"><span class=\"bn\" title=\"${esc(x.name)}\">${esc(x.name)}${x.unter ? ` <small>${esc(x.unter)}<\/small>` : ''}<\/span><span class=\"bw\">${esc(x.wert)}<\/span><\/div>${x.teile && x.teile.length ? teile(x.teile) : ''}<\/div>`).join('') +\n      (o.mehr ? `<button type=\"button\" class=\"btn klein\" data-blick-auf=\"${esc(o.mehr.id)}\">${o.mehr.auf ? 'weniger anzeigen' : `alle ${zahl(o.mehr.n)} anzeigen`}<\/button>` : '');\n    return `<div class=\"karte${o.innen ? ' innen' : ''}\"><div class=\"t\">${esc(o.t)}<\/div>${o.h ? `<div class=\"h\">${esc(o.h)}<\/div>` : ''}<div class=\"zeilen\">${z || '<div class=\"leer\">noch keine Daten<\/div>'}<\/div>` +\n      (o.legende ? `<div class=\"legende\">${o.legende.map(([n, f]) => `<span><i style=\"background:var(--${f})\"><\/i>${esc(n)}<\/span>`).join('')}<\/div>` : '') + '<\/div>';\n  }\n  const kzBlock = (xs) => `<div class=\"kz\">${xs.map(([l, v, n]) => `<div><div class=\"l\">${esc(l)}<\/div><div class=\"v\" title=\"${esc(v)}\">${esc(v)}<\/div><div class=\"n\">${esc(n)}<\/div><\/div>`).join('')}<\/div>`;\n  const reiterKopf = (titel, quelle) => `<div class=\"reiterkopf\"><h2>${esc(titel)}<\/h2><span>${esc(quelle)}<\/span><\/div>`;\n  function gruppeVon(rs, fn) { const m = new Map(); for (const r of rs) for (const k of [].concat(fn(r) ?? [])) { if (k == null || k === '') continue; if (!m.has(k)) m.set(k, []); m.get(k).push(r); } return m; }\n  const meiste = (m) => [...m].sort((a, b) => (b[1].length ?? b[1].rs.size) - (a[1].length ?? a[1].rs.size) || String(a[0]).localeCompare(String(b[0]), 'de'));\n  // Anteil-Zeile: n von g, Balken in Farbe f\n  const anteil = (name, n, g, f, filter, wert) => ({ name, wert: wert || `${zahl(n)} · ${pctT(n, g)} %`, teile: [[pct(n, g), f]], f: filter });\n  // Zufriedenheit: Meldungen und Anteil 👍 (👎 ohne Programmfehler zählt nicht, wie in den Tabellen)\n  const zuf = (name, rs, filter, grenze) => { const s = stat(rs); return { name, wert: `${meldungen(s.n)} · ${s.pt} % 👍`, teile: [[s.p, grenze && s.p < grenze ? 'warn' : 'okBar']], f: filter }; };\n  const lw = (r) => { const l = r.konsole.laufwerk; return l === 'eingebaut' || l === 'gekoppelt' ? 'mit' : l === 'keins (Digital)' || l === 'keins gekoppelt' ? 'ohne' : l === 'unklar' ? 'unklar' : null; };\n  const SPEICHER_NAME = { USB: 'USB-Laufwerk', 'M.2': 'M.2', erweitert: 'erweiterter Speicher (PS4)' };\n  const speicherVon = (r) => (r.speicher == null ? null : r.speicher.length ? r.speicher.map((s) => SPEICHER_NAME[s] || s) : 'nichts');\n  // Ordnernamen, die kein Programm sind\n  const KEIN_PROGRAMM = new Set(['downloads', 'download', 'homebrew', 'payloads', 'payload', 'data', 'temp', 'tmp', 'backup', 'backups', 'logs', 'log', 'cache', 'user',\n    'savedata', 'apps', 'app', 'games', 'game', 'pkg', 'pkgs', 'dumps', 'dump', 'elf', 'elfs', 'test', 'neuer ordner', 'new folder']);\n\n  // ---------- Kennzahlen\n  function kpis() {\n    const n = D.length, gut = D.filter((r) => r.wertung === 'gut').length;\n    /* NEU 12.12.2026 (da_Chris86 08:13: „die Fehler, die keine sind, nicht als Fehler vermerken – das verfälscht die %-Zahl“): wie stat() */\n    const zf = stat(D), kf = n - zf.n;\n    const typ = (t) => D.filter((r) => r.konsole.typ === t).length;\n    const o = typ('Original'), s = typ('Slim'), p = typ('Pro'), alleTyp = o + s + p;\n    const mitFrei = D.filter((r) => r.prot && r.prot.freigeraeumt_gb != null);\n    const fr = mitFrei.reduce((a, r) => a + r.prot.freigeraeumt_gb, 0);\n    const mitProt = D.filter((r) => r.prot).length;\n    const abb = D.filter((r) => r.prot && r.prot.abgebrochen).length;\n    const warte = protokolleFertig ? '' : ' …';\n    const heute = tagVon(new Date()), heuteN = D.filter((r) => tagVon(r.zeit) === heute).length;\n    const aktuell = D.filter(istAktuell).length;\n    const offen = D.filter(eoOffen), wt = offen.filter(wartet);\n    const wtVers = [...new Set(wt.map(behobenIn))].join(', ');\n    const vz = VERS_AUF.slice(-3).reverse().map((v) => `${v}: ${stat(D.filter((r) => r.v === v)).pt} %`).join(' · ');\n    const k = [\n      { l: 'Rückmeldungen', v: zahl(n), s: `${zahl(D.filter((r) => r.hat_protokoll).length)} mit Protokoll · heute ${heuteN}`, t: [[pct(aktuell, n), 'bar']], d: `Aktuell ${zahl(aktuell)} · Archiv ${zahl(n - aktuell)}` },\n      { l: 'Zufriedenheit', v: pz(zf.p) + ' %', c: 'g', s: `👍 ${zahl(zf.g)} · 👎 ${zahl(zf.b)}` + (kf ? ` · ${zahl(kf)} 👎 ohne Fehler nicht gezählt` : ''), t: [[zf.p, 'okBar']], d: vz },\n      { l: 'Konsolentyp', v: `${zahl(o)} · ${zahl(s)} · ${zahl(p)}`, s: 'Original · Slim · Pro (Meldungen)', t: [[pct(o, alleTyp), 'bar'], [pct(s, alleTyp), 'okBar'], [pct(p, alleTyp), 'warn']], d: `${pctT(o, alleTyp)} % · ${pctT(s, alleTyp)} % · ${pctT(p, alleTyp)} %` },\n      { l: 'Freigeräumt gesamt', v: zahl(Math.round(fr)) + ' GB' + warte, s: `bei ${zahl(mitFrei.length)} Bereinigungen`, t: [[100, 'bar']], d: mitFrei.length ? `im Schnitt ${komma(fr / mitFrei.length)} GB pro Bereinigung` : '' },\n      { l: 'Abgebrochen', v: abb + warte, c: 'w', s: 'Nutzer hat vor dem Löschen aufgehört', t: [[Math.max(pct(abb, mitProt), abb ? 1 : 0), 'warn']], d: mitProt ? `${komma((abb / mitProt) * 100)} % aller Läufe mit Protokoll` : '' },\n      { l: 'Offene 👎', v: offen.length, c: 'w', warn: true, s: `${offen.length - wt.length} brauchen dich` + (wt.length ? ` · ${wt.length} wartet auf ${wtVers}` : ''),\n        t: [[pct(offen.length - wt.length, offen.length), 'warn'], [pct(wt.length, offen.length), 'okBar']], d: 'anklicken zeigt nur diese', klick: klick('👎 offen / nicht eingeordnet', eoOffen) },\n    ];\n    $('#kpis').innerHTML = k.map((x) => `<div class=\"kpi${x.klick ? ' klickbar' : ''}${x.warn ? ' warn' : ''}\" ${x.klick || ''}><div class=\"l\">${x.l}<\/div><div class=\"v ${x.c || ''}\">${x.v}<\/div><div class=\"n\">${x.s}<\/div>${teile(x.t)}<div class=\"d\">${esc(x.d)}<\/div><\/div>`).join('');\n    const neu = D[0];\n    $('#stand').textContent = `Rückmeldungen · ${zahl(n)} insgesamt` + (neu ? ` · neueste ${UHR_LANG.format(new Date(neu.zeit)).replace(',', '')} Uhr` : '');\n  }\n\n  // ---------- Reiter Rückmeldungen: Braucht dich, Fehler nach Ursache, Versionen, Konsolen auf einen Blick\n  const kurz = (s, n) => { s = String(s || '').replace(/\\s+/g, ' ').trim(); if (s.length <= n) return s; const k = s.slice(0, n - 1), w = k.lastIndexOf(' '); return (w > n * 0.6 ? k.slice(0, w) : k).replace(/[\\s,;:–-]+$/, '') + ' …'; };\n  function eintrag(r, gestrichelt) {\n    const e = eo(r), x = behobenIn(r);\n    const titel = e.t ? kurz(e.t.split(/\\.\\s/)[0], 200) : r.gr_text ? '👎 ' + r.gr_text : r.text ? '„' + kurz(r.text, 80) + '“' : '👎 ohne Grund und ohne Text';\n    const info = [UHR.format(new Date(r.zeit)).split(',')[0], r.v, r.konsole.typ, r.fw ? 'FW ' + r.fw : '', !e.t && r.gr_text && r.text ? '„' + kurz(r.text, 60) + '“' : '', e.t && r.gr_text ? '👎 ' + r.gr_text : ''].filter(Boolean).join(' · ');\n    const grund = e.t ? '' : [...new Set(r.fehler_liste.map((x) => x.code_text))].join(' · ');   /* 30.12.2026: was PS5 Cleanup selbst dazu gemeldet hat */\n    let badge = `<span class=\"badge\">${e.k === 'offen' ? 'offen' : 'nicht eingeordnet'}<\/span>`;\n    if (gestrichelt) badge = `<span class=\"badge ok\">wird mit ${esc(x)} „behoben“<\/span>`;\n    else if (x && NEUESTE && vgl(x, NEUESTE) <= 0) badge = `<span class=\"badge ok\">${esc(x)} erschienen – als behoben eintragen<\/span>`;\n    return `<button type=\"button\" class=\"eintrag${gestrichelt ? ' gestrichelt' : ''}\" data-meldung=\"${r.id}\" title=\"${esc(e.t)}\"><span class=\"nr ${gestrichelt ? 'g' : 'w'}\">#${r.id}<\/span>` +\n      `<span class=\"was\"><b>${esc(titel)}<\/b>${grund ? `<span class=\"grund\">${esc(grund)}<\/span>` : ''}<span>${esc(info)}<\/span><\/span>${badge}<\/button>`;\n  }\n  function brauchtDich() {\n    const offen = D.filter(eoOffen).sort((a, b) => b.id - a.id), wt = offen.filter(wartet), br = offen.filter((r) => !wartet(r));\n    let h = `<div class=\"kopfzeile\"><h2>Braucht dich · ${br.length}<\/h2><span class=\"cap\">👎 ohne „behoben“ oder „kein Fehler“<\/span><\/div>`;\n    h += `<div class=\"liste-k\" style=\"margin-top:14px\">${br.map((r) => eintrag(r)).join('') || '<div class=\"leer\">Nichts offen.<\/div>'}<\/div>`;\n    if (wt.length) h += `<div class=\"abschnitt g\">WARTET AUF VERÖFFENTLICHUNG · ${wt.length}<\/div><div class=\"liste-k\">${wt.map((r) => eintrag(r, true)).join('')}<\/div>`;\n    $('#braucht').innerHTML = h;\n  }\n  // Fehler nach Ursache: gleiche Ursache (Fehlertext · Art) aus allen Meldungen zusammen. 09.12.2026 (da_Chris86: oben 2 offene 👎, rechts\n  // 9 offene Ursachen): offen = kommt in der neuesten veröffentlichten Version (NEUESTE_VERSION) vor; gehört eine Ursache zu einem offenen 👎,\n  // steht sie dort (nicht doppelt); erledigt = seit einer Version in keiner Meldung mehr (Regel 08.12.2026: taucht es wieder auf, wird gesucht)\n  function ursachenListe() {\n    const m = new Map();\n    for (const r of D) for (const e of r.fehler_liste) {\n      const k = e.code_text + ' · ' + e.art;\n      if (!m.has(k)) m.set(k, { name: k, rs: new Set(), vers: new Set() });\n      const x = m.get(k); x.rs.add(r); if (r.v) x.vers.add(r.v);\n    }\n    const offen = [], erledigt = [];\n    const neueste = NEUESTE || VERS_AUF[VERS_AUF.length - 1] || '';\n    const reihe = [...new Set([...VERS_AUF, neueste].filter(Boolean))].sort(vgl);\n    /* 12.12.2026 (Seitenprüfung): „offen“ hing nur an der Version - Ursachen, deren Meldungen alle behoben sind (#1443, #1585 …), standen\n     * trotzdem bei OFFEN. Jetzt: offen, solange eine ihrer Meldungen weder „behoben“ noch „kein Fehler“ ist (neue Meldung = wieder offen). */\n    const geklaert = (r) => ['behoben', 'kein_fehler'].includes(eo(r).k);\n    for (const x of m.values()) {\n      const vs = [...x.vers].sort(vgl);\n      x.vs = vs;\n      const rs = [...x.rs], ungeklaert = rs.filter((r) => !geklaert(r));\n      if (ungeklaert.length) { if (ungeklaert.every(eoOffen)) continue; offen.push(x); }   /* nur offene 👎: stehen dort (nicht doppelt) */\n      else {\n        const neu = rs.map(behobenIn).filter((v) => v && NEUESTE && vgl(v, NEUESTE) > 0).sort(vgl).pop();\n        if (neu) x.seitText = `behoben in ${neu} (noch nicht veröffentlicht)`;\n        else { const letzte = vs[vs.length - 1] || '0'; x.seit = reihe.find((v) => vgl(v, letzte) > 0) || ''; }\n        erledigt.push(x);\n      }\n    }\n    const nachMenge = (a, b) => b.rs.size - a.rs.size || a.name.localeCompare(b.name, 'de');\n    return { offen: offen.sort(nachMenge), erledigt: erledigt.sort((a, b) => vgl(b.seit || '0', a.seit || '0') || nachMenge(a, b)) };\n  }\n  let URS_SORT = 'viel', URS_AUF = false;\n  const kleineWahl = (was, name, opt, jetzt) => `<label class=\"sortw\">${esc(name)} <select data-klein=\"${was}\" aria-label=\"${esc(name)}\">${opt.map(([k, n]) => `<option value=\"${esc(k)}\"${k === jetzt ? ' selected' : ''}>${esc(n)}<\/option>`).join('')}<\/select><\/label>`;\n  function ursachen() {\n    filterWeg('#ursachen');\n    const u = ursachenListe();\n    const ob = gruppeVon(D.filter((r) => eoOffen(r) && !wartet(r)), (r) => r.gr_text || 'ohne Grund');\n    /* 15.12.2026 (Seitenprüfung: oben „Offene 👎 0“, hier „OFFEN 2“): OFFEN = nur offene 👎 (braucht dich). Ursachen, die nie nachgestellt\n     * werden konnten und an keinem offenen 👎 hängen, heißen VORGEMERKT (Regel da_Chris86 01.12.2026) - bleiben sichtbar, aber nicht als offen */\n    const offen = [...ob].map(([g, rs]) => ({ name: '👎 ' + g, info: rs.map((r) => '#' + r.id).join(' · ') + ' · offenes 👎', rs }));\n    const menge = (x) => x.rs.size ?? x.rs.length;\n    const jung = (rs) => Math.max(0, ...[...rs].map(ms));\n    const nachWahl = { viel: (a, b) => menge(b) - menge(a) || a.name.localeCompare(b.name, 'de'), neu: (a, b) => jung(b.rs) - jung(a.rs), az: (a, b) => a.name.localeCompare(b.name, 'de') }[URS_SORT];\n    u.offen.sort(nachWahl); u.erledigt.sort(nachWahl); offen.sort(nachWahl);\n    const vorg = u.offen.map((x) => ({ name: x.name, info: `${meldungen(x.rs.size)} · ${x.vs.join(', ') || 'ohne Version'}`, rs: [...x.rs] }));\n    const ursZeilen = (liste, teil) => liste.map((x, i) => {\n      const ids = new Set(x.rs.map((r) => r.id));\n      return `<div class=\"ursache\" ${klick('Ursache: ' + x.name, (r) => ids.has(r.id))}${i >= 6 ? ` hidden data-teil=\"${teil}\"` : ''}><b>${esc(x.name)}<\/b><span>${esc(x.info)}<\/span><\/div>`;\n    }).join('');\n    let h = `<div class=\"kopfzeile\"><h2>Fehler nach Ursache<\/h2>${kleineWahl('ursachen', 'Sortieren', [['viel', 'meiste Meldungen'], ['neu', 'neueste zuerst'], ['az', 'A–Z']], URS_SORT)}<\/div><div class=\"cap\" style=\"margin-top:4px\">eine Ursache, alle ihre Meldungen – Klick zeigt sie<\/div>`;\n    h += `<div class=\"abschnitt w\">OFFEN · ${offen.length}<\/div><div class=\"liste-k\">${ursZeilen(offen, 'uo') || '<div class=\"leer\">keine<\/div>'}<\/div>`;\n    if (offen.length > 6) h += `<button type=\"button\" class=\"btn\" style=\"margin-top:8px\" data-teil-knopf=\"uo\" data-n=\"${offen.length}\">alle ${offen.length} anzeigen<\/button>`;\n    if (vorg.length) {\n      h += `<div class=\"abschnitt\">VORGEMERKT · ${vorg.length}<\/div><div class=\"cap\">nicht nachgestellt, kein offenes 👎 – taucht es wieder auf, wird gesucht<\/div><div class=\"liste-k\">${ursZeilen(vorg, 'uv')}<\/div>`;\n      if (vorg.length > 6) h += `<button type=\"button\" class=\"btn\" style=\"margin-top:8px\" data-teil-knopf=\"uv\" data-n=\"${vorg.length}\">alle ${vorg.length} anzeigen<\/button>`;\n    }\n    h += `<details class=\"erl-kl\"${URS_AUF ? ' open' : ''}><summary class=\"abschnitt g\">ERLEDIGT · ${u.erledigt.length}<\/summary><div class=\"erledigt\" id=\"erl\">${u.erledigt.map((x, i) => {\n      const ids = new Set([...x.rs].map((r) => r.id));\n      return `<div ${klick('Erledigt: ' + x.name, (r) => ids.has(r.id))}><span>${esc(x.name)}<\/span><span>${x.seitText ? esc(x.seitText) : x.seit ? 'nicht mehr seit ' + esc(x.seit) : esc(x.vs.join(', '))}<\/span><\/div>`;\n    }).join('') || '<div class=\"leer\">keine<\/div>'}<\/div><\/details>`;\n    $('#ursachen').innerHTML = h;\n  }\n  function versionenKarte() {\n    const vs = VERS_AUF.slice().reverse().slice(0, 4);\n    $('#versionen-k').innerHTML = `<h2>Versionen<\/h2><div class=\"cap\" style=\"margin-top:4px\">Meldungen und Anteil 👍 je Version<\/div>` +\n      `<div class=\"zeilen\">${vs.map((v) => { const rs = D.filter((r) => r.v === v), s = stat(rs); return `<div class=\"bz klickbar\" ${klick('Version ' + v, (r) => r.v === v)}><div class=\"oben\"><b>${esc(v)}<\/b><span class=\"bw\">${meldungen(rs.length)} · ${s.pt} % 👍<\/span><\/div>${teile([[s.p, 'okBar']])}<\/div>`; }).join('') || '<div class=\"leer\">noch keine<\/div>'}<\/div>`;\n  }\n  // Konsolen-Karten (auch im Reiter Konsolen)\n  /* NEU 30.12.2026 (da_Chris86 21:52: „das hier unten hätte ich auch gern übersichtlicher. Auch mit sortieren und so weiter“): Zeitraum, Version und\n   * Reihenfolge wählbar, dazu Firmware und Zusatzspeicher; jede Karte zeigt auf Wunsch alles, kein Name wird abgeschnitten */\n  const BLICK = { sort: 'viel', ver: '', tage: '', ab: 0, auf: new Set() };\n  const BLICK_N = 8, BLICK_MIN = 5;\n  const BLICK_SORT = [['viel', 'meiste zuerst'], ['wenig', 'wenigste zuerst'], ['az', 'nach Name'], ['gut', 'am zufriedensten'], ['schlecht', 'am unzufriedensten']];\n  function konsolenKarten(innen) {\n    const ver = BLICK.ver, ab = BLICK.ab;   /* fest wie beim Zeichnen gezählt: die Liste zeigt nach dem Klick genau diese Meldungen (Prüfung 791) */\n    const basis = innen ? (r) => (!ver || r.v === ver) && (!ab || ms(r) >= ab) : () => true;\n    const sort = innen ? BLICK.sort : 'viel', zufr = sort === 'gut' || sort === 'schlecht';\n    const X = D.filter(basis), dazu = innen ? (BLICK.ver ? ' · Version ' + BLICK.ver : '') + ({ 30: ' · letzte 30 Tage', 7: ' · letzte 7 Tage', 1: ' · letzte 24 Stunden' }[BLICK.tage] || '') : '';\n    const karteAus = (id, t, h, fn, name, farbe, abc2) => {\n      const mit = X.filter((r) => [].concat(fn(r) ?? []).length), m = [...gruppeVon(mit, fn)];\n      const st = new Map(m.map(([k, rs]) => [k, stat(rs)])), wenig = (k) => st.get(k).n < BLICK_MIN;\n      const nachName = abc2 || ((a, b) => name(a[0], a[1])[0].localeCompare(name(b[0], b[1])[0], 'de', { numeric: true }));\n      const viel = (a, b) => b[1].length - a[1].length || nachName(a, b);\n      m.sort({ viel, wenig: (a, b) => a[1].length - b[1].length || nachName(a, b), az: nachName,\n        gut: (a, b) => wenig(a[0]) - wenig(b[0]) || st.get(b[0]).p - st.get(a[0]).p || viel(a, b),\n        schlecht: (a, b) => wenig(a[0]) - wenig(b[0]) || st.get(a[0]).p - st.get(b[0]).p || viel(a, b) }[sort]);\n      const auf = BLICK.auf.has(id), zeigen = auf ? m : m.slice(0, BLICK_N);\n      return karte({ innen, t, h: typeof h === 'function' ? h(mit.length, m.length) : h,\n        mehr: m.length > BLICK_N ? { id, n: m.length, auf } : null,\n        zeilen: zeigen.map(([k, rs]) => { const [n1, n2] = name(k, rs), s = st.get(k);\n          return { name: n1, unter: n2, titel: `${t}: ${n1}${dazu}`, f: (r) => basis(r) && [].concat(fn(r) ?? []).includes(k),\n            wert: zufr ? `${s.pt} % 👍 · ${zahl(rs.length)}` : `${zahl(rs.length)} · ${pctT(rs.length, mit.length)} %`,\n            teile: zufr ? [[s.p, wenig(k) ? 'mut2' : s.p < 90 ? 'warn' : 'okBar']] : [[pct(rs.length, mit.length), farbe]] }; }) });\n    };\n    const lwZeile = (name, rs) => {\n      const mit = rs.filter((r) => lw(r) === 'mit').length, ohne = rs.filter((r) => lw(r) === 'ohne').length, un = rs.filter((r) => lw(r) === 'unklar').length, g = mit + ohne + un;\n      return { name, wert: `${zahl(mit)} mit · ${zahl(ohne)} ohne` + (un ? ` · ${zahl(un)} unklar` : ''), teile: [[pct(mit, g), 'okBar'], [pct(ohne, g), 'bar'], [pct(un, g), 'warn']],\n        f: (r) => basis(r) && (name === 'Alle' || r.konsole.typ === name) && lw(r) === 'unklar', titel: 'Laufwerk unklar · ' + name + dazu };\n    };\n    return [\n      karteAus('fw', 'Firmware', 'Firmware der Konsole', (r) => r.fw || null, (k) => [k], 'bar', (a, b) => vgl(b[0], a[0])),\n      karteAus('mod', 'Modelle', (n, z) => `${zahl(z)} verschiedene · Typ und Verkaufsregion`, (r) => r.m || null, (k, rs) => [k, `${rs[0].konsole.typ} · ${rs[0].konsole.region_kurz}`], 'bar'),\n      karteAus('reg', 'Verkaufsregion', 'aus der Modellnummer – nicht das Land, in dem die Konsole steht', (r) => (r.konsole.region_kurz === '?' ? null : r.konsole.region_kurz), (k) => [k], 'bar'),\n      karteAus('sl', 'Sprache der PS5', (n) => `${zahl(n)} Meldungen mit Sprache (ältere Versionen schickten sie nicht mit)`, (r) => r.sl || null, (k) => [spracheName(k)], 'okBar'),\n      karteAus('sp', 'Zusatzspeicher', (n) => `was eingesteckt war, mehrere möglich · ${zahl(n)} Meldungen mit Angabe`, speicherVon, (k) => [k === 'nichts' ? 'nichts eingesteckt' : k], 'okBar'),\n      karte({ innen, t: 'Mit oder ohne Laufwerk', h: 'Original: aus der Modellnummer · Slim und Pro: ob ein Laufwerk gekoppelt ist · Klick zeigt die unklaren',\n        legende: [['mit Laufwerk', 'okBar'], ['ohne', 'bar'], ['unklar', 'warn']],\n        zeilen: [lwZeile('Alle', X), ...['Original', 'Slim', 'Pro'].map((t) => lwZeile(t, X.filter((r) => r.konsole.typ === t)))] }),\n    ];\n  }\n  function blick() {\n    const vs = VERS_AUF.slice().reverse(); if (BLICK.ver && !vs.includes(BLICK.ver)) BLICK.ver = '';\n    BLICK.ab = BLICK.tage ? Date.now() - Number(BLICK.tage) * 86400000 : 0;\n    const n = D.filter((r) => (!BLICK.ver || r.v === BLICK.ver) && (!BLICK.ab || ms(r) >= BLICK.ab)).length;\n    filterWeg('#blick');\n    $('#blick').innerHTML = `<div class=\"kopfzeile\"><h2>Konsolen auf einen Blick<\/h2><div class=\"blickwahl\">` +\n      kleineWahl('b_tage', 'Zeitraum', [['', 'alle'], ['30', 'letzte 30 Tage'], ['7', 'letzte 7 Tage'], ['1', 'letzte 24 Stunden']], BLICK.tage) +\n      kleineWahl('b_ver', 'Version', [['', 'alle'], ...vs.map((v) => [v, v])], BLICK.ver) + kleineWahl('b_sort', 'Sortieren', BLICK_SORT, BLICK.sort) + '<\/div><\/div>' +\n      `<div class=\"cap\" style=\"margin-top:6px\">${zahl(n)} Rückmeldungen · Klick auf eine Zeile zeigt ihre Meldungen${BLICK.sort === 'gut' || BLICK.sort === 'schlecht' ? ` · Anteil 👍, unter ${BLICK_MIN} Meldungen grau und ganz unten` : ''}<\/div>` +\n      `<div class=\"karten drei\" style=\"margin-top:14px\">${konsolenKarten(true).join('')}<\/div>`;\n  }\n\n  // ---------- Liste: nach Tagen oder wie bisher\n  const OFFENE_TAGE = new Set();\n  function zeile(r) {\n    const p = r.prot || {};\n    const nf = r.fehler_liste.reduce((s, e) => s + (+e.anz || 1), 0);\n    const e = eo(r);   /* 👎 mit Vermerk: ✓ behoben · – kein Programmfehler · ! offen bzw. noch nicht eingeordnet */\n    const erg = r.wertung === 'gut' ? '<span class=\"pill g\">👍<\/span>'\n      : `<span class=\"pill ${e.k === 'behoben' ? 'g' : e.k === 'kein_fehler' ? 'n' : 'b'}\" title=\"${esc(EO_NAME[e.k] + (e.t ? ': ' + e.t : ''))}\">👎${e.k === 'behoben' ? '✓' : e.k === 'kein_fehler' ? '–' : '!'}<\/span>`;\n    return `<details class=\"row\" data-id=\"${r.id}\" id=\"m${r.id}\"><summary>\n      <span class=\"sid\">#${r.id}<\/span>${zeitZelle(r.zeit)}${erg}<span>${esc(r.v || '–')}${r.fremd ? ' <span class=\"pill n\" title=\"Nicht von uns gebaut (aus dem offenen Quellcode) – zählt nirgends mit\">fremd<\/span>' : ''}<\/span>\n      <span class=\"km\"><b>${esc(r.konsole.typ)}<\/b> <span class=\"sm\">${esc(p.modell_voll || r.m || '')} · ${esc(r.konsole.region_kurz)}<\/span><\/span>\n      <span class=\"sm hm\">FW ${esc(r.fw || '?')}<\/span>\n      <span class=\"sm hm\">${r.art === 'komplett' ? 'Alles' : r.art === 'auswahl' ? 'Auswahl' : r.art === 'sichern' ? 'Sichern' : r.art === 'zurueck' ? 'Zurückholen' : '–'}${p.abgebrochen ? ' · <span class=\"w\">Abbruch<\/span>' : ''}<\/span>\n      <span class=\"num hm\">${fmtGB(p.freigeraeumt_gb)}<\/span>\n      <span class=\"num hm ${nf ? 'b' : ''}\">${nf ? nf + ' F' : ''}<\/span><\/summary><div class=\"body\"><\/div><\/details>`;\n  }\n  /* NEU 30.12.2026: zusammenfassen nach Tag, Firmware, Version oder Konsole. „Sortieren nach Firmware“ stellt die Ansicht gleich mit um -\n   * vorher wirkte es nur innerhalb jedes Tages und sah aus, als täte es nichts */\n  const GRUPPEN = {\n    tage: { k: (r) => tagVon(r.zeit) || 'ohne Datum', name: (k) => { const d = new Date(k + 'T12:00:00Z'); return isNaN(d) ? k : TAG.format(d); }, reihe: (a, b) => (F.sort === 'alt' ? a.localeCompare(b) : b.localeCompare(a)) },\n    fw: { k: (r) => r.fw || '?', name: (k) => (k === '?' ? 'ohne Angabe' : 'Firmware ' + k), reihe: (a, b) => (a === '?') - (b === '?') || (F.sort === 'fwalt' ? vgl(a, b) : vgl(b, a)) },\n    ver: { k: (r) => r.v || '?', name: (k) => (k === '?' ? 'ohne Angabe' : 'Version ' + k), reihe: (a, b) => (a === '?') - (b === '?') || vgl(b, a) },\n    typ: { k: (r) => r.konsole.typ, name: (k) => (k === '?' ? 'unbekannt' : k), reihe: (a, b) => (TYP_REIHE[a] ?? 9) - (TYP_REIHE[b] ?? 9) },\n  };\n  const SORT_ANSICHT = { fw: 'fw', fwalt: 'fw', ver: 'ver', modell: 'typ', problem: 'liste', fehler: 'liste', frei: 'liste' };\n  function ansichtSetzen(a) { ANSICHT = ANSICHTEN.includes(a) ? a : 'tage'; OFFENE_TAGE.clear(); ansichtKnoepfe(); }\n  const STUECK = 100;   /* so viele Zeilen auf einmal - tausend Zeilen machten die Seite träge */\n  let STAPEL = new Map();   // Schlüssel -> alle Zeilen einer Gruppe\n  let HALTEN = [];   // offene Meldungen beim Neuzeichnen: ihre Zeilen müssen wieder da sein (Prüfung 791)\n  let BIS = new Map(), LAGE = '';   // Gruppe -> so viele Zeilen waren schon da; gilt, solange Filter und Ansicht gleich bleiben\n  const zeilenAb = (key, ab, bis) => { const rs = STAPEL.get(key) || [], e = Math.min(rs.length, bis); BIS.set(key, Math.max(BIS.get(key) || 0, e)); return rs.slice(ab, e).map(zeile).join('') + (e < rs.length ? `<button type=\"button\" class=\"btn weiter\" data-weiter=\"${esc(key)}\" data-ab=\"${e}\">weitere ${zahl(Math.min(STUECK, rs.length - e))} von ${zahl(rs.length - e)} anzeigen<\/button>` : ''); };\n  const erstes = (key, offenId) => {\n    const ids = new Set([offenId, ...HALTEN].filter(Boolean).map(String));\n    const i = ids.size ? (STAPEL.get(key) || []).reduce((m, r, j) => (ids.has(String(r.id)) ? j : m), -1) : -1;\n    return zeilenAb(key, 0, Math.max(STUECK, BIS.get(key) || 0, i + 1));\n  };\n  let TAGE = new Map();\n  function filterChips() {\n    const c = [];\n    const chip = (k, t) => c.push(`<span class=\"chip\">${esc(t)} <button type=\"button\" data-chip-weg=\"${k}\" aria-label=\"Filter „${esc(t)}“ entfernen\">×<\/button><\/span>`);\n    if (F.extra) chip('extra', F.extra.titel);\n    if (F.suche) chip('suche', 'Suche: ' + F.suche);\n    if (F.erg) chip('erg', ergName(F.erg));\n    for (const [k, f] of Object.entries(FELDER)) if (F[k]) chip(k, k === 'ver' || k === 'typ' || k === 'lw' ? (f.name ? f.name(F[k]) : F[k]) : `${f.titel}: ${f.name ? f.name(F[k]) : F[k]}`);\n    return c;\n  }\n  function liste(offenId) {\n    auswahlFuellen();\n    const lage = [ANSICHT, F.suche, F.erg, F.ans, F.sort, ...Object.keys(FELDER).map((k) => F[k]), F.extra ? F.extra.titel : ''].join('|');\n    if (lage !== LAGE) { LAGE = lage; BIS = new Map(); }\n    const sort = LISTE_SORT[F.sort] || LISTE_SORT.neu;\n    const rows = mitFremden().filter((r) => passt(r)).sort(sort), eigene = (rs) => rs.filter((r) => !r.fremd), anzE = eigene(rows).length, anzF = rows.length - anzE;   /* 08.12.2026: nicht filter(passt) - filter gibt die Zeilennummer als 2. Wert mit, das hob das Archiv ab Zeile 2 auf */\n    const archiv = mitFremden().filter((r) => imArchiv(r) && passt(r, true)).length;   /* Prüfung 633: mit den übrigen Filtern */\n    const chips = filterChips(), sA = stat(eigene(rows)), mehrN = FELD_MEHR.filter((k) => F[k]).length;\n    $('#mehrzahl').textContent = mehrN ? ` · ${mehrN} aktiv` : '';\n    $('#aktiv').innerHTML = `<span class=\"count\"><b>${zahl(anzE)}<\/b> von ${zahl(D.length)} Rückmeldungen${anzE ? ` · ${sA.pt} % 👍` : ''}${anzF ? ` · dazu ${zahl(anzF)} aus fremden Fassungen (zählen nicht mit)` : ''}${F.ans === 'aktuell' ? (ueberAlles() ? ' · auch aus dem Archiv' : ` · Aktuell = die letzten ${AKTUELL_TAGE} Tage und jedes offene 👎`) : ''}${ANSICHT === 'tage' && !['neu', 'alt'].includes(F.sort) ? ' · sortiert innerhalb jedes Tages' : ''}<\/span>` +\n      (archiv ? `<button type=\"button\" class=\"btn\" data-archiv=\"1\">${zahl(archiv)} ältere im Archiv anzeigen<\/button>` : '') +\n      (chips.length ? `<span class=\"chips\">${chips.join('')}<button type=\"button\" class=\"btn klein\" data-chip-weg=\"alles\">Filter zurücksetzen<\/button><\/span>` : '');\n    STAPEL = new Map();\n    if (ANSICHT === 'liste') {\n      STAPEL.set('*', rows);\n      $('#liste').innerHTML = rows.length ? erstes('*', offenId) : '<div class=\"hint\">Keine Rückmeldung passt zum Filter.<\/div>';\n      return;\n    }\n    // je Gruppe eine aufklappbare Zeile mit Balken; innen dieselben Zeilen wie in der Liste\n    const G = GRUPPEN[ANSICHT] || GRUPPEN.tage;\n    TAGE = new Map();\n    for (const r of rows) { const k = G.k(r); if (!TAGE.has(k)) TAGE.set(k, []); TAGE.get(k).push(r); }\n    for (const [k, rs] of TAGE) STAPEL.set(k, rs);\n    const tage = [...TAGE.keys()].sort(G.reihe);\n    const max = Math.max(1, ...[...TAGE.values()].map((x) => x.length));\n    const offenR = offenId ? mitFremden().find((r) => String(r.id) === String(offenId)) : null, offenTag = offenR ? G.k(offenR) : '';\n    const alleAuf = rows.length <= 40 && (F.extra || F.suche || F.erg || F.typ || feldAktiv().length);\n    $('#liste').innerHTML = tage.map((k) => {\n      const rs = TAGE.get(k), rsE = eigene(rs), st = stat(rsE), g = st.g, b = st.b, f = rsE.filter((r) => r.fehler_liste.length).length;   /* 12.12.2026: 👎 ohne Fehler zählt nicht */\n      const fr = rsE.reduce((a, r) => a + (r.prot && r.prot.freigeraeumt_gb > 0 ? r.prot.freigeraeumt_gb : 0), 0);\n      const auf = alleAuf || OFFENE_TAGE.has(k) || k === offenTag;\n      return `<details class=\"tag-gr\" data-tag=\"${esc(k)}\"${auf ? ' open' : ''}><summary><span class=\"pf\">▸<\/span><span class=\"dt\">${esc(G.name(k))}<\/span>` +\n        `<span class=\"tb\"><i style=\"width:${Math.round((rsE.length / max) * 100)}%\"><\/i><\/span>` +\n        `<span class=\"tz\"><span>${zahl(rsE.length)} Meldung${rsE.length === 1 ? '' : 'en'}${rs.length > rsE.length ? ` · ${rs.length - rsE.length} fremd` : ''}<\/span><span class=\"g\">${zahl(g)} 👍<\/span><span class=\"w\">${b ? `<b>${b} 👎<\/b>` : ''}<\/span>` +\n        `<span class=\"${f ? 'b' : 'sm'}\">${f} mit Fehlern<\/span><span class=\"sm\">${ANSICHT === 'tage' ? fmtGB(fr) + ' frei' : st.n ? st.pt + ' % 👍' : ''}<\/span><\/span><\/summary>` +\n        `<div class=\"inhalt\">${auf ? erstes(k, k === offenTag ? offenId : '') : ''}<\/div><\/details>`;\n    }).join('') || '<div class=\"hint\">Keine Rückmeldung passt zum Filter.<\/div>';\n  }\n  document.addEventListener('toggle', (e) => {\n    const d = e.target;\n    if (!d.matches) return;\n    if (d.matches('details.tag-gr')) {\n      const k = d.dataset.tag;\n      if (d.open) {\n        OFFENE_TAGE.add(k);\n        const inh = d.querySelector('.inhalt');\n        if (!inh.firstChild && STAPEL.has(k)) inh.innerHTML = erstes(k);\n      } else OFFENE_TAGE.delete(k);\n    } else if (d.matches('details.erl-kl')) URS_AUF = d.open;\n    else if (d.matches('details.row') && d.open) {\n      const b = d.querySelector('.body');\n      if (!b.dataset.ok) { const r = mitFremden().find((x) => String(x.id) === d.dataset.id); if (r) { b.innerHTML = detail(r); b.dataset.ok = '1'; } }\n    }\n  }, true);\n\n  function kv(a) { return '<div class=\"kv\">' + a.filter((x) => x[1] != null && x[1] !== '').map(([k, v]) => `<div>${k}<\/div><div>${v}<\/div>`).join('') + '<\/div>'; }\n  function detail(r) {\n    const p = r.prot || {}, k = r.konsole;\n    const laufw = esc(k.laufwerk) + (k.laufwerk === 'unklar' ? ` <span class=\"sm\">(${esc(k.kopplung)})<\/span>` : '');\n    const z = (x) => (x == null ? null : esc(x));\n    let h = '';\n    if (r.wertung === 'problem') {\n      const e = eo(r);\n      h += `<div class=\"box full\"><h4>Einordnung<\/h4><div class=\"${e.k === 'behoben' ? 'g' : e.k === 'kein_fehler' ? '' : 'w'}\"><b>${esc(EO_NAME[e.k])}<\/b>${e.t ? ' – ' + esc(e.t) : ''}<\/div><\/div>`;\n    }\n    h += `<div class=\"box\"><h4>Konsole<\/h4>${kv([\n      ['Modell', z(p.modell_voll || r.m)], ['Typ', esc(k.typ) + (p.reihe ? ` <span class=\"sm\">(${esc(p.reihe)})<\/span>` : '')], ['Bauform', z(k.bauform)],\n      ['Verkauft für', z(k.region)], ['Ab Werk', z(k.ausgabe)], ['Laufwerk jetzt', laufw], ['Kopplung', z(k.kopplung)], ['Firmware', z(r.fw)],\n      ['Zusatzspeicher', r.speicher ? (r.speicher.length ? esc(r.speicher.join(', ')) : 'keiner') : null],\n      ['Sprache PS5', r.sl ? esc(spracheName(r.sl)) + ` <span class=\"sm\">(${esc(r.sl)})<\/span>` : null], ['Sprache Gerät', z(r.gl)]])}${k.laufwerk === 'unklar' ? `<div class=\"sm\" style=\"margin-top:6px\">${LAUFW_ERKL}<\/div>` : ''}<\/div>`;\n    h += `<div class=\"box\"><h4>Jailbreak &amp; Programme<\/h4>${kv([['Einstieg', z(r.jb_liste.join(', '))], ['Bedienung', z(r.bt_text)], ['ShadowMount', z(r.sm_text)]])}\n      <div style=\"margin-top:7px\" class=\"tags\">${r.programme.map((x) => `<span class=\"tag ${x.quellen.includes('Kachel') ? 'k' : x.quellen.includes('lief') ? 'l' : 'o'}\" title=\"${esc(x.quellen.join(', '))}\">${esc(x.name)}<\/span>`).join('') || `<span class=\"sm\">${r.hat_protokoll && !protokolleFertig ? 'Protokoll wird geladen …' : 'keine erkannt'}<\/span>`}<\/div>\n      <div class=\"sm\" style=\"margin-top:5px\">blauer Rand = mit Kachel · grüner Rand = lief gerade · gelber Rand = nur Ordner/Daten<\/div><\/div>`;\n    h += `<div class=\"box\"><h4>Bereinigung<\/h4>${kv([['Eingegangen', esc(eingang(r.zeit))], ['Art', r.art === 'komplett' ? 'Alles bereinigen' : r.art === 'auswahl' ? 'Selbst auswählen' : r.art === 'sichern' ? 'Sichern' : r.art === 'zurueck' ? 'Zurückholen' : '–'],\n      ['Fassung', r.b === 't' ? 'Test (löscht nie)' : r.fremd ? '<span class=\"w\">fremd – nicht von uns gebaut, zählt nicht mit<\/span>' : 'normal'], ['Version', esc(r.v) + (r.bd ? ` <span class=\"sm\">Bau ${esc(r.bd)}<\/span>` : '')],\n      ['Gefunden', z(r.n)], ['Ausgewählt', r.g != null ? esc(r.g) + (p.ausgewaehlt_gb != null ? ` (${fmtGB(p.ausgewaehlt_gb)})` : '') : null],\n      ['Freigeräumt', p.freigeraeumt_gb != null ? `${fmtGB(p.freigeraeumt_gb)} · ${(p.dateien || 0).toLocaleString('de-DE')} Dateien · ${(p.ordner || 0).toLocaleString('de-DE')} Ordner` : null],\n      ['Abgebrochen', p.abgebrochen || r.ab ? '<span class=\"w\">ja<\/span>' : 'nein'], ['Laut App geklappt', r.ok == null ? null : r.ok ? 'ja' : '<span class=\"b\">nein<\/span>'],\n      ['Fehler', z(r.f)], ['Nur teilweise', r.p || null], ['PS4-Schutz', r.ps || null], ['Nicht lesbar', r.u || null]])}\n      ${r.bereiche ? `<div class=\"tags\" style=\"margin-top:7px\">${Object.entries(r.bereiche).map(([a, b]) => `<span class=\"tag\">${esc(a)} ${esc(b)}<\/span>`).join('')}<\/div>` : ''}<\/div>`;\n    if (r.fehler_liste_alle.length || r.hb_liste.length || r.uz_liste.length || (p.ablauf_fehler || []).length) {\n      h += `<div class=\"box full\"><h4>Fehler${eo(r).k === 'kein_fehler' ? ' <span class=\"sm\">(eingeordnet: kein Fehler von PS5 Cleanup – zählt nicht)<\/span>' : ''}<\/h4><ul class=\"plain\">${r.fehler_liste_alle.map((e) => `<li><b>${esc(e.code_text)}<\/b> <span class=\"sm\">· ${esc(e.schritt)} · ${esc(e.art)}${e.ort ? ' · ' + esc(e.ort) : ''} · Code ${esc(e.code)}<\/span> ×${esc(e.anz)}<\/li>`).join('')}\n        ${(p.ablauf_fehler || []).map((x) => `<li class=\"b\">${esc(x)}<\/li>`).join('')}<\/ul>\n        ${r.hb_liste.length ? `<div class=\"sm\" style=\"margin-top:5px\">Betroffene Programme: ${r.hb_liste.map((x) => esc(x.text) + ' ×' + esc(x.anz)).join(', ')}<\/div>` : ''}\n        ${r.uz_liste.length ? `<div class=\"sm\">Nicht prüfbare Ordner: ${r.uz_liste.map((x) => esc(x.text) + ' ×' + esc(x.anz)).join(', ')}<\/div>` : ''}\n        ${(p.fehler_zeilen || []).length ? `<details class=\"sub\" style=\"margin-top:5px\"><summary class=\"btn\">Fehlerzeilen aus dem Protokoll (${p.fehler_zeilen.length})<\/summary><pre>${esc(p.fehler_zeilen.join('\\n'))}<\/pre><\/details>` : ''}<\/div>`;\n    }\n    const sp = p.spiele || [], p4 = p.ps4 || [];\n    if (sp.length || p4.length) {\n      h += `<div class=\"box full\"><h4>Spiele &amp; Apps (aus dem Protokoll)<\/h4><div class=\"grid2\">\n        <div><div class=\"sm\">PS5 / ShadowMount (${sp.length})<\/div><ul class=\"plain\">${sp.map((s) => `<li>${esc(s.name)} <span class=\"sm\">${esc(s.id)} · ${esc(s.ort)}${s.spiel_bleibt ? ' · nur Kachel entfernt' : ''}${isHB(s.id) ? ' · Homebrew' : ''}<\/span><\/li>`).join('') || '<li class=\"sm\">–<\/li>'}<\/ul><\/div>\n        <div><div class=\"sm\">PS4 (${p4.length})<\/div><ul class=\"plain\">${p4.map((s) => `<li>${esc(s.name)} <span class=\"sm\">${esc(s.id)} · ${esc(s.ort)} · ${esc(s.info)}<\/span><\/li>`).join('') || '<li class=\"sm\">–<\/li>'}<\/ul><\/div><\/div><\/div>`;\n    }\n    h += `<div class=\"box\"><h4>Leistung<\/h4>${kv([['Start bis erstes Bild', p.zeit_start != null ? Math.round(p.zeit_start) + ' ms' : null],\n      ['Nachschauen', r.t != null ? esc(r.t) + ' s' : p.zeit_scan != null ? (p.zeit_scan / 1000).toFixed(1) + ' s' : null],\n      ['Tastendruck bis Bild', p.zeit_taste != null ? Math.round(p.zeit_taste) + ' ms' : null], ['Bild zeichnen', p.zeit_bild != null ? Math.round(p.zeit_bild) + ' ms' : null],\n      ['Höchster Speicher', r.mb != null ? esc(r.mb) + ' MB' : null], ['Speicherbremse', r.sb ? '<span class=\"w\">ja<\/span>' : r.sb === 0 ? 'nein' : null]])}<\/div>`;\n    h += `<div class=\"box\"><h4>Sonys Titel-Liste<\/h4>${r.db_liste.length ? kv(r.db_liste.map((x) => [esc(x.text), esc(x.anz)])) : p.appdb ? esc(p.appdb) : '<span class=\"sm\">–<\/span>'}\n      ${p.kein_m2_hinweis ? '<div class=\"sm w\" style=\"margin-top:6px\">Hinweis an den Nutzer: keine M.2 gefunden<\/div>' : ''}<\/div>`;\n    h += `<div class=\"box\"><h4>Nutzer sagt<\/h4>${r.gr_text ? `<div class=\"b\">👎 ${esc(r.gr_text)}<\/div>` : ''}${r.text ? `<div>„${esc(r.text)}\"<\/div>` : '<span class=\"sm\">kein Text<\/span>'}<\/div>`;\n    if ((p.geloescht || []).length) h += `<div class=\"box full\"><details class=\"sub\"><summary class=\"btn\">Was gelöscht wurde (${p.geloescht.length} Einträge)<\/summary><ul class=\"plain\" style=\"margin-top:6px\">${p.geloescht.map((x) => `<li>${esc(x)}<\/li>`).join('')}<\/ul><\/details><\/div>`;\n    if (r.hat_protokoll) {\n      h += `<div class=\"box full\">${PROT.has(r.id) ? `<details class=\"sub\"><summary class=\"btn\">Ganzes Protokoll anzeigen<\/summary><pre>${esc(PROT.get(r.id))}<\/pre><\/details>` : '<span class=\"sm\">Protokoll wird geladen …<\/span>'}\n        <a class=\"btn\" style=\"margin-left:6px\" href=\"/protokoll?id=${r.id}\" target=\"_blank\" rel=\"noopener\">als Textdatei öffnen<\/a><\/div>`;\n    }\n    return h;\n  }\n\n  // ---------- Tabellen (wie bisher, unter „Alle Tabellen wie bisher“)\n  function gruppe(fn) { return gruppeVon(D, fn); }\n  function stat(rs) { rs = rs.filter((r) => !(r.wertung === 'problem' && eo(r).k === 'kein_fehler')); const n = rs.length, g = rs.filter((r) => r.wertung === 'gut').length; return { n, g, b: n - g, p: pct(g, n), pt: pctT(g, n) }; }   /* NEU 30.11.2026: 👎 ohne Programmfehler zählt nicht (da_Chris86 29.11., #360) */\n  // ---------- Sortieren (da_Chris86 26.11.2026: \"wie bei Shops ... aufsteigend, absteigend\"): je Tabelle ein Auswahlfeld.\n  // Einträge sind [Schlüssel, Liste der Rückmeldungen] oder [Kennung, {name, rs: Set}] (Spiele).\n  const SORT = new Map();\n  const TYP_REIHE = { Original: 0, Slim: 1, Pro: 2 };\n  const vnum = (k) => String(k).replace(/^FW /, '').split(/[ .]/).map((x) => (isNaN(x) ? 0 : +x));\n  const vgl = (a, b) => { const x = vnum(a), y = vnum(b); for (let i = 0; i < 4; i++) if ((x[i] || 0) !== (y[i] || 0)) return (x[i] || 0) - (y[i] || 0); return 0; };\n  const menge = (e) => (Array.isArray(e[1]) ? e[1].length : e[1].rs.size);\n  const nam = (e) => String(Array.isArray(e[1]) ? e[0] : e[1].name || e[0]);\n  const abc = (a, b) => nam(a).localeCompare(nam(b), 'de', { numeric: true, sensitivity: 'base' });\n  const typNr = (e) => { const r = Array.isArray(e[1]) ? e[1][0] : null; return r ? TYP_REIHE[r.konsole.typ] ?? 9 : 9; };\n  const fwTeil = (k) => { const m = /FW ([\\d.]+)/.exec(k); return m ? m[1] : '0'; };\n  const SA = {\n    typ: ['nach Typ und Nummer', (a, b) => typNr(a) - typNr(b) || abc(a, b)],\n    typfw: ['nach Typ, neueste Firmware zuerst', (a, b) => typNr(a) - typNr(b) || vgl(fwTeil(b[0]), fwTeil(a[0]))],\n    neu: ['neueste zuerst', (a, b) => vgl(b[0], a[0])],\n    alt: ['älteste zuerst', (a, b) => vgl(a[0], b[0])],\n    viel: ['meiste zuerst', (a, b) => menge(b) - menge(a) || abc(a, b)],\n    wenig: ['wenigste zuerst', (a, b) => menge(a) - menge(b) || abc(a, b)],\n    gut: ['am zufriedensten', (a, b) => stat(b[1]).p - stat(a[1]).p || menge(b) - menge(a)],\n    schlecht: ['am unzufriedensten', (a, b) => stat(a[1]).p - stat(b[1]).p || menge(b) - menge(a)],\n    daumen: ['meiste 👎', (a, b) => stat(b[1]).b - stat(a[1]).b || menge(b) - menge(a)],\n    az: ['A–Z', abc],\n    za: ['Z–A', (a, b) => abc(b, a)],\n  };\n  const SORT_STAT = ['viel', 'wenig', 'gut', 'schlecht', 'daumen', 'az', 'za'];\n  function sortiere(id, eintraege, arten) { const w = SORT.get(id), k = arten.includes(w) ? w : arten[0]; return [...eintraege].sort(SA[k][1]); }\n  function sortWahl(id, arten, bereich) {\n    const w = SORT.get(id), k = arten.includes(w) ? w : arten[0];\n    return `<label class=\"sortw\">Sortieren nach <select data-sort=\"${id}\" data-bereich=\"${bereich}\" aria-label=\"Sortieren\">${arten.map((a) => `<option value=\"${a}\"${a === k ? ' selected' : ''}>${SA[a][0]}<\/option>`).join('')}<\/select><\/label>`;\n  }\n  const kopfzeile = (titel, cap, wahl) => `<div class=\"ckopf\"><div><h3>${titel}<\/h3>${cap ? `<p class=\"cap\">${cap}<\/p>` : ''}<\/div>${wahl || ''}<\/div>`;\n  function tabelle(id, kopf, zeilen, max = 15) {\n    const n = zeilen.length;\n    const z = zeilen.map((x, i) => (i < max ? x : x.replace('<tr', '<tr data-mehr-zeile=\"1\" hidden')));\n    return `<table id=\"${id}\"><thead><tr>${kopf.map((k) => `<th>${k}<\/th>`).join('')}<\/tr><\/thead><tbody>${z.join('') || `<tr><td colspan=\"${kopf.length}\" class=\"sm\">noch keine<\/td><\/tr>`}<\/tbody><\/table>` +\n      (n > max ? `<button type=\"button\" class=\"btn\" style=\"margin-top:8px\" data-mehr=\"${id}\" data-n=\"${n}\">alle ${n} anzeigen<\/button>` : '');\n  }\n  function mehr(b) {\n    const rs = document.querySelectorAll(`#${b.dataset.mehr} tr[data-mehr-zeile]`);\n    const zu = rs[0] && rs[0].hidden;\n    rs.forEach((r) => { r.hidden = !zu; });\n    b.textContent = zu ? 'weniger anzeigen' : `alle ${b.dataset.n} anzeigen`;\n  }\n  const balken = (p, c) => `<div class=\"bar ${c || ''}\"><i style=\"width:${p}%\"><\/i><\/div>`;\n  function statZeile(name, rs, f) {\n    const s = stat(rs);\n    return `<tr class=\"click\" ${klick(name, f)}><td>${esc(name)}<\/td><td class=\"num\">${s.n}<\/td><td class=\"num g\">${s.g}<\/td><td class=\"num b\">${s.b}<\/td><td style=\"width:120px\">${balken(s.p)}<span class=\"sm\">${s.pt} %<\/span><\/td><\/tr>`;\n  }\n  const SK = ['Meldungen', '👍', '👎', 'Zufrieden'];\n  const wartetHinweis = () => (protokolleFertig ? '' : '<div class=\"hint\">Die Protokolle werden noch geladen – Angaben daraus fehlen noch.<\/div>');\n\n  function konsolen() {\n    const typen = ['Original', 'Slim', 'Pro'];\n    let h = `<div class=\"hint\">Die Modellnummer verrät Typ, Bauform und Verkaufsregion. „Verkauft für\" ist die Region, für die Sony die Konsole gebaut hat, nicht der Wohnort. Ob ein Laufwerk dran ist, kommt bei Original aus der Nummer, bei Slim und Pro aus der Kopplung.<\/div>`;\n    h += `<div class=\"typ\">${typen.map((t) => {\n      const rs = D.filter((r) => r.konsole.typ === t), s = stat(rs), f = rs.reduce((a, r) => a + (r.f || 0), 0), scan = med(rs.map((r) => r.t));\n      return `<div class=\"t\" ${klick('Konsole: ' + t, (r) => r.konsole.typ === t)}><div style=\"display:flex;justify-content:space-between\"><b>${t}<\/b><span class=\"sm\">${s.n} Meldungen<\/span><\/div>\n        <div class=\"big ${s.p >= 95 ? 'g' : s.p < 88 ? 'b' : ''}\">${s.pt} %<\/div><div class=\"sm\">zufrieden<\/div>\n        <div class=\"row2\"><span>Fehler gesamt<\/span><b>${f}<\/b><\/div><div class=\"row2\"><span>ø Nachschauen<\/span><b>${scan != null ? scan.toFixed(1) + ' s' : '–'}<\/b><\/div><\/div>`;\n    }).join('')}<\/div><div style=\"height:12px\"><\/div>`;\n    const tab2 = (titel, cap, id, kopf, fn, start) => { const m = gruppe(fn), arten = start === 'typ' ? ['typ', ...SORT_STAT] : SORT_STAT; return `<div class=\"card\">${kopfzeile(titel, cap, sortWahl(id, arten, 'konsolen'))}${tabelle(id, [kopf, ...SK], sortiere(id, m, arten).map(([k, rs]) => statZeile(k, rs, (r) => fn(r) === k)))}<\/div>`; };\n    h += `<div class=\"grid2\">${tab2('Typ und Bauform', 'Welche Bauform läuft wie gut', 'tb', 'Typ · Bauform', (r) => r.konsole.typ + ' · ' + r.konsole.bauform, 'typ')}${tab2('Verkaufsregion', 'Für welche Region die Konsole gebaut wurde', 'tr', 'Region', (r) => r.konsole.region)}<\/div>`;\n    h += `<div class=\"grid2\">${tab2('Laufwerk', esc(LAUFW_ERKL), 'tl', 'Typ · Laufwerk', (r) => r.konsole.typ + ' · ' + r.konsole.laufwerk, 'typ')}${tab2('Ausgabe ab Werk', 'Disc Edition oder Digital Edition, aus der vollen Modellnummer', 'ta', 'Typ · Ausgabe', (r) => r.konsole.typ + ' · ' + r.konsole.ausgabe, 'typ')}<\/div>`;\n    const mod = gruppe((r) => r.m);\n    const artenM = ['typ', ...SORT_STAT];\n    h += `<div class=\"card\">${kopfzeile('Alle Modelle', 'Klick zeigt die Rückmeldungen', sortWahl('tm', artenM, 'konsolen'))}${tabelle('tm', ['Modell', 'Typ', 'Bauform', 'Verkauft für', ...SK], sortiere('tm', mod, artenM).map(([k, rs]) => {\n      const kk = rs[0].konsole, s = stat(rs);\n      return `<tr class=\"click\" ${klick('Modell ' + k, (r) => r.m === k)}><td><b>${esc(k)}<\/b><\/td><td>${esc(kk.typ)}<\/td><td class=\"sm\">${esc(kk.bauform)}<\/td><td class=\"sm\">${esc(kk.region)}<\/td><td class=\"num\">${s.n}<\/td><td class=\"num g\">${s.g}<\/td><td class=\"num b\">${s.b}<\/td><td style=\"width:120px\">${balken(s.p)}<span class=\"sm\">${s.pt} %<\/span><\/td><\/tr>`;\n    }))}<\/div>`;\n    $('#a-konsolen').innerHTML = h;\n  }\n\n  function fehler() {\n    const m = new Map();\n    for (const r of D) for (const e of r.fehler_liste) { if (!m.has(e.key)) m.set(e.key, { e, anz: 0, rs: new Set() }); const x = m.get(e.key); x.anz += +e.anz || 1; x.rs.add(r); }\n    const top = (rs, fn) => { const c = new Map(); rs.forEach((r) => { const k = fn(r); c.set(k, (c.get(k) || 0) + 1); }); return [...c].sort((a, b) => b[1] - a[1]).map(([k, n]) => `${esc(k)} (${n})`).join(', '); };\n    const FS = { anz: ['häufigste zuerst', (a, b) => b.anz - a.anz], meld: ['in den meisten Rückmeldungen', (a, b) => b.rs.size - a.rs.size || b.anz - a.anz],\n      az: ['A–Z', (a, b) => a.e.code_text.localeCompare(b.e.code_text, 'de')], selten: ['seltenste zuerst', (a, b) => a.anz - b.anz] };\n    const fk = FS[SORT.get('fe')] ? SORT.get('fe') : 'anz';\n    const fw = `<label class=\"sortw\">Sortieren nach <select data-sort=\"fe\" data-bereich=\"fehler\" aria-label=\"Sortieren\">${Object.entries(FS).map(([k, [t]]) => `<option value=\"${k}\"${k === fk ? ' selected' : ''}>${t}<\/option>`).join('')}<\/select><\/label>`;\n    let h = `<div class=\"hint\">Jeder Fehler mit Anzahl und in wie vielen Rückmeldungen er vorkam. Aufklappen zeigt, auf welchen Konsolen, Firmwares und Versionen er auftritt.<\/div><div class=\"card\">${kopfzeile('Fehler', '', fw)}`;\n    h += [...m.values()].sort(FS[fk][1]).map((x) => {\n      const rs = [...x.rs];\n      return `<details class=\"sub fz\"><summary><span><b>${esc(x.e.code_text)}<\/b> <span class=\"sm\">· ${esc(x.e.schritt)} · ${esc(x.e.art)} · ${esc(x.e.code)}<\/span><\/span><span class=\"num b\">${x.anz}×<\/span><span class=\"num sm\">in ${rs.length} Meld.<\/span><\/summary>\n        <div style=\"padding:6px 0 4px\" class=\"sm\">${kv([['Konsolen', top(rs, (r) => r.konsole.typ)], ['Modelle', top(rs, (r) => r.m)], ['Firmware', top(rs, (r) => r.fw)], ['Versionen', top(rs, (r) => r.v)]])}\n        <button type=\"button\" class=\"btn\" style=\"margin-top:6px\" ${klick('Fehler: ' + x.e.code_text + ' (' + x.e.schritt + ' · ' + x.e.art + ')', (r) => r.fehler_liste.some((e) => e.key === x.e.key))}>${rs.length === 1 ? 'Diese Rückmeldung zeigen' : `Diese ${rs.length} Rückmeldungen zeigen`}<\/button><\/div><\/details>`;\n    }).join('') || '<span class=\"sm\">noch keine<\/span>';\n    h += '<\/div>';\n    const ab = D.filter((r) => r.prot && r.prot.abgebrochen), grs = gruppe((r) => r.gr_text);\n    h += `<div class=\"grid2\"><div class=\"card\"><h3>Abgebrochen<\/h3><p class=\"cap\">Nutzer hat vor dem Löschen aufgehört · ${ab.length} mal<\/p>${tabelle('tab', ['Konsole', 'Anzahl'], ['Original', 'Slim', 'Pro'].map((t) => `<tr class=\"click\" ${klick('Abgebrochen · ' + t, (r) => r.prot && r.prot.abgebrochen && r.konsole.typ === t)}><td>${t}<\/td><td class=\"num\">${ab.filter((r) => r.konsole.typ === t).length}<\/td><\/tr>`))}<\/div>\n      <div class=\"card\">${kopfzeile('👎 Was laut Nutzer nicht ging', 'Tipp bei negativer Rückmeldung (ab 1.3)', sortWahl('tg', ['viel', 'az'], 'fehler'))}${tabelle('tg', ['Grund', 'Anzahl'], sortiere('tg', grs, ['viel', 'az']).map(([k, rs]) => `<tr class=\"click\" ${klick('👎 ' + k, (r) => r.gr_text === k)}><td>${esc(k)}<\/td><td class=\"num\">${rs.length}<\/td><\/tr>`))}<\/div><\/div>`;\n    $('#a-fehler').innerHTML = wartetHinweis() + h;\n  }\n\n  function spieleMaps() {\n    const p4 = new Map(), p5 = new Map();\n    const dazu = (m, s, r) => { if (!m.has(s.id)) m.set(s.id, { name: s.name, rs: new Set(), ort: new Map() }); const x = m.get(s.id); x.rs.add(r); x.ort.set(s.ort, (x.ort.get(s.ort) || 0) + 1); };\n    for (const r of D) { const p = r.prot; if (!p) continue; p.ps4.forEach((s) => dazu(p4, s, r)); p.spiele.forEach((s) => dazu(p5, s, r)); }\n    return { p4, p5 };\n  }\n  function spiele() {\n    const { p4, p5 } = spieleMaps();\n    const zeile5 = (id, x) => `<tr class=\"click\" ${klick(x.name, (r) => r.prot && (r.prot.ps4.some((s) => s.id === id) || r.prot.spiele.some((s) => s.id === id)))}><td>${esc(x.name)}<\/td><td class=\"sm\">${esc(id)}<\/td><td class=\"num\">${x.rs.size}<\/td><td class=\"sm\">${[...x.ort].map(([o, n]) => `${esc(o)} ${n}`).join(', ')}<\/td><\/tr>`;\n    const AS = ['viel', 'az', 'za'];\n    const sortiert = (id, m, f) => sortiere(id, [...m].filter(([k]) => f(k)), AS);\n    const s5 = sortiert('t5', p5, (id) => !isHB(id)), sh = sortiert('th', p5, isHB), s4 = sortiert('t4', p4, () => true);\n    const sw = (id) => sortWahl(id, AS, 'spiele');\n    let h = `<div class=\"hint\">Spiele kennen wir nur, soweit sie im Protokoll stehen: die PS4-Spieleliste und alle Spiele, die gelöscht oder deren Kachel entfernt wurde. Ein Spiel, das niemand angefasst hat, taucht nicht auf. „Meldungen“ heißt: in so vielen Rückmeldungen gesehen.<\/div>`;\n    h += `<div class=\"grid2\"><div class=\"card\">${kopfzeile('PS5-Spiele', s5.length + ' verschiedene', sw('t5'))}${tabelle('t5', ['Spiel', 'Kennung', 'Meldungen', 'wo'], s5.map(([id, x]) => zeile5(id, x)))}<\/div>\n      <div class=\"card\">${kopfzeile('PS4-Spiele', s4.length + ' verschiedene', sw('t4'))}${tabelle('t4', ['Spiel', 'Kennung', 'Meldungen', 'wo'], s4.map(([id, x]) => zeile5(id, x)))}<\/div><\/div>`;\n    h += `<div class=\"card\">${kopfzeile('Homebrew als Spiel eingebunden', 'Programme, die über ShadowMount wie ein Spiel laufen (Kennung FAKE… oder PPSA9…)', sw('th'))}${tabelle('th', ['Programm', 'Kennung', 'Meldungen', 'wo'], sh.map(([id, x]) => zeile5(id, x)))}<\/div>`;\n    $('#a-spiele').innerHTML = wartetHinweis() + h;\n  }\n\n  function programme() {\n    const pm = gruppe((r) => r.programme.map((x) => x.name));\n    const quel = (rs, name) => { const c = {}; rs.forEach((r) => { const p = r.programme.find((x) => x.name === name); (p ? p.quellen : []).forEach((q) => { c[q] = (c[q] || 0) + 1; }); }); return Object.entries(c).map(([q, n]) => `${q} ${n}`).join(', '); };\n    let h = `<div class=\"hint\">Programme kommen aus vier Quellen: Kachel im Menü, lief gerade (beim Senden oder vor dem Löschen beendet), Ordner ohne Kachel, private Daten eines Programms. Pro Meldung wird jedes Programm einmal gezählt.<\/div>`;\n    h += `<div class=\"card\">${kopfzeile('Programme', pm.size + ' verschiedene · in wie vielen Meldungen gesehen', sortWahl('tp', ['viel', 'wenig', 'az', 'za'], 'programme'))}${tabelle('tp', ['Programm', 'Meldungen', 'Anteil', 'woher bekannt'], sortiere('tp', pm, ['viel', 'wenig', 'az', 'za']).map(([k, rs]) => `<tr class=\"click\" ${klick('Programm: ' + k, (r) => r.programme.some((x) => x.name === k))}><td><b>${esc(k)}<\/b><\/td><td class=\"num\">${rs.length}<\/td><td style=\"width:110px\">${balken(pct(rs.length, D.length), 'a')}<\/td><td class=\"sm\">${esc(quel(rs, k))}<\/td><\/tr>`))}<\/div>`;\n    const einfach = (id, t, fn, cap) => { const m = gruppe(fn); return `<div class=\"card\">${kopfzeile(t, cap, sortWahl(id, SORT_STAT, 'programme'))}${tabelle(id, ['', ...SK], sortiere(id, m, SORT_STAT).map(([k, rs]) => statZeile(k, rs, (r) => [].concat(fn(r) ?? []).includes(k))))}<\/div>`; };\n    h += `<div class=\"grid2\">${einfach('tj', 'Jailbreak-Einstieg', (r) => r.jb_liste)}${einfach('tz', 'Zusatzspeicher', (r) => (r.speicher == null ? null : r.speicher.length ? r.speicher.join(' + ') : 'keiner'))}<\/div>`;\n    h += `<div class=\"grid2\">${einfach('ts', 'ShadowMount beim Nachschauen', (r) => r.sm_text)}${einfach('tbt', 'Bedienung', (r) => r.bt_text, 'wird ab 1.4 erfasst')}<\/div>`;\n    $('#a-programme').innerHTML = wartetHinweis() + h;\n  }\n\n  function versionen() {\n    const vk = (r) => (r.v || '?') + (r.b === 't' ? ' · Test-Fassung' : '');\n    const v = gruppe(vk), fw = gruppe((r) => r.fw), tf = gruppe((r) => r.konsole.typ + ' · FW ' + r.fw);\n    const AV = ['neu', 'alt', ...SORT_STAT.filter((x) => x !== 'az' && x !== 'za')];\n    let h = `<div class=\"grid2\"><div class=\"card\">${kopfzeile('Versionen', 'Wird es mit jeder Version besser?', sortWahl('tv', AV, 'versionen'))}${tabelle('tv', ['Version', ...SK], sortiere('tv', v, AV).map(([k, rs]) => statZeile(k, rs, (r) => vk(r) === k)))}<\/div>`;\n    h += `<div class=\"card\">${kopfzeile('Firmware', 'Stand der Konsole beim Senden, gezählt nach Meldungen', sortWahl('tf', AV, 'versionen'))}${tabelle('tf', ['Firmware', ...SK], sortiere('tf', fw, AV).map(([k, rs]) => statZeile('FW ' + k, rs, (r) => r.fw === k)))}<\/div><\/div>`;\n    const AX = ['typfw', ...SORT_STAT.filter((x) => x !== 'az' && x !== 'za')];\n    h += `<div class=\"card\">${kopfzeile('Konsole × Firmware', 'Wo häufen sich Probleme', sortWahl('tx', AX, 'versionen'))}${tabelle('tx', ['Konsole · Firmware', ...SK], sortiere('tx', tf, AX).map(([k, rs]) => statZeile(k, rs, (r) => r.konsole.typ + ' · FW ' + r.fw === k)))}<\/div>`;\n    $('#a-versionen').innerHTML = h;\n  }\n\n  function leistung() {\n    const typen = ['Original', 'Slim', 'Pro'];\n    const z = (f, d = 0, e = '') => typen.map((t) => { const a = med(D.filter((r) => r.konsole.typ === t).map(f)); return `<td class=\"num\">${a == null ? '–' : a.toFixed(d) + e}<\/td>`; }).join('');\n    let h = `<div class=\"card\"><h3>Leistung je Konsole<\/h3><p class=\"cap\">Median aus allen Rückmeldungen mit Messwert<\/p><table><thead><tr><th><\/th>${typen.map((t) => `<th class=\"num\">${t}<\/th>`).join('')}<\/tr><\/thead><tbody>\n      <tr><td>Start bis erstes Bild<\/td>${z((r) => r.prot && r.prot.zeit_start, 0, ' ms')}<\/tr>\n      <tr><td>Nachschauen<\/td>${z((r) => r.t, 1, ' s')}<\/tr>\n      <tr><td>Tastendruck bis Bild<\/td>${z((r) => r.prot && r.prot.zeit_taste, 0, ' ms')}<\/tr>\n      <tr><td>Bild zeichnen<\/td>${z((r) => r.prot && r.prot.zeit_bild, 0, ' ms')}<\/tr>\n      <tr><td>Höchster Speicher<\/td>${z((r) => r.mb, 0, ' MB')}<\/tr>\n      <tr><td>Gefundene Einträge<\/td>${z((r) => r.n, 0)}<\/tr>\n      <tr><td>Freigeräumt pro Bereinigung<\/td>${z((r) => r.prot && r.prot.freigeraeumt_gb, 1, ' GB')}<\/tr><\/tbody><\/table><\/div>`;\n    const fr = D.filter((r) => r.prot && r.prot.freigeraeumt_gb != null);\n    h += `<div class=\"grid2\"><div class=\"card\"><h3>Wie viel wird freigeräumt<\/h3><p class=\"cap\">${fr.length} Bereinigungen<\/p>${tabelle('tfr', ['Menge', 'Bereinigungen', ''], STUFEN.map(([n, a, b]) => { const rs = fr.filter((r) => r.prot.freigeraeumt_gb >= a && r.prot.freigeraeumt_gb < b); return `<tr class=\"click\" ${klick('Freigeräumt ' + n, (r) => r.prot && r.prot.freigeraeumt_gb != null && r.prot.freigeraeumt_gb >= a && r.prot.freigeraeumt_gb < b)}><td>${n}<\/td><td class=\"num\">${rs.length}<\/td><td style=\"width:140px\">${balken(pct(rs.length, fr.length), 'a')}<\/td><\/tr>`; }))}<\/div>`;\n    h += `<div class=\"card\"><h3>Auffällig langsam<\/h3><p class=\"cap\">Nachschauen über 60 Sekunden oder Speicherbremse<\/p>${tabelle('tla', ['', 'Anzahl'], [\n      `<tr class=\"click\" ${klick('Nachschauen über 60 s', (r) => r.t > 60)}><td>Nachschauen über 60 s<\/td><td class=\"num\">${D.filter((r) => r.t > 60).length}<\/td><\/tr>`,\n      `<tr class=\"click\" ${klick('Speicherbremse aktiv', (r) => r.sb)}><td>Speicherbremse aktiv<\/td><td class=\"num\">${D.filter((r) => r.sb).length}<\/td><\/tr>`])}<\/div><\/div>`;\n    $('#a-leistung').innerHTML = wartetHinweis() + h;\n  }\n  const STUFEN = [['unter 1 GB', 0, 1], ['1–10 GB', 1, 10], ['10–100 GB', 10, 100], ['100–500 GB', 100, 500], ['über 500 GB', 500, 1e12]];\n\n  // ---------- NEU 09.12.2026: je Reiter 3 Kennzahlen und die wichtigsten Karten (nur Daten aus Rückmeldung und Protokoll)\n  function sKonsolen() {\n    filterWeg('#s-konsolen');\n    const n = D.length, typ = (t) => D.filter((r) => r.konsole.typ === t).length, o = typ('Original'), s = typ('Slim'), p = typ('Pro'), at = o + s + p;\n    const mit = D.filter((r) => lw(r) === 'mit').length, ohne = D.filter((r) => lw(r) === 'ohne').length, un = D.filter((r) => lw(r) === 'unklar').length, g = mit + ohne + un;\n    const sp = D.filter((r) => r.speicher != null), spAnt = (k) => pctT(sp.filter((r) => [].concat(speicherVon(r)).includes(k)).length, sp.length);\n    const bau = gruppeVon(D, (r) => (r.konsole.typ === '?' ? null : r.konsole.typ + ' · ' + r.konsole.bauform));\n    let h = reiterKopf('Konsolen', `aus Modellnummer, Laufwerks-Kopplung, Sprache und Protokoll · ${zahl(n)} Meldungen`);\n    h += kzBlock([['Original · Slim · Pro', `${pctT(o, at)} · ${pctT(s, at)} · ${pctT(p, at)} %`, `${zahl(o)} · ${zahl(s)} · ${zahl(p)} Meldungen`],\n      ['Mit Laufwerk', `${pctT(mit, g)} %`, `${zahl(mit)} von ${zahl(g)} · ${zahl(un)} unklar`],\n      ['Zusatzspeicher', `${spAnt('USB-Laufwerk')} % USB`, `M.2 ${spAnt('M.2')} % · erweitert ${spAnt('erweiterter Speicher (PS4)')} % · nichts ${spAnt('nichts')} % · ${zahl(sp.length)} mit Angabe`]]);\n    h += `<div class=\"karten\">${konsolenKarten(false).join('')}` +\n      karte({ t: 'Bauform', h: 'aus der Modellnummer', zeilen: meiste(bau).map(([k, rs]) => anteil(k, rs.length, n, 'bar', (r) => r.konsole.typ + ' · ' + r.konsole.bauform === k)) }) +\n      karte({ t: 'Zufriedenheit je Typ', h: 'Anteil 👍 (👎 ohne Programmfehler zählt nicht)', zeilen: ['Original', 'Slim', 'Pro'].map((t) => zuf(t, D.filter((r) => r.konsole.typ === t), (r) => r.konsole.typ === t)) }) + '<\/div>';\n    $('#s-konsolen').innerHTML = h;\n  }\n  function sFehler() {\n    const mitF = D.filter((r) => r.fehler_liste.length), u = ursachenListe();\n    const akt = VERS_AUF.filter((v) => AKTUELL.has(v));\n    const aktF = mitF.filter((r) => AKTUELL.has(r.v));\n    const haeufig = new Map();\n    for (const r of D) for (const e of r.fehler_liste) { const k = e.code_text + ' · ' + e.art; if (!haeufig.has(k)) haeufig.set(k, { rs: new Set(), vs: new Set() }); haeufig.get(k).rs.add(r); if (r.v) haeufig.get(k).vs.add(r.v); }\n    const hz = [...haeufig].sort((a, b) => b[1].rs.size - a[1].rs.size || a[0].localeCompare(b[0], 'de')).slice(0, 6);\n    const maxH = hz.length ? hz[0][1].rs.size : 1;\n    const mitGrR = D.filter((r) => r.gr_text && r.wertung === 'problem'), grs = gruppeVon(mitGrR, (r) => r.gr_text), mitGr = mitGrR.length;   /* 12.12.2026: „kein Fehler“ gilt als 👍 */\n    const offU = gruppeVon(D.filter((r) => eoOffen(r) && !wartet(r)), (r) => r.gr_text || 'ohne Grund').size;   /* 15.12.2026: nur offene 👎 */\n    let h = reiterKopf('Fehler', 'aus der Fehlerliste jeder Meldung und dem 👎-Grund');\n    h += kzBlock([['Meldungen mit Fehlern', zahl(mitF.length), `${pctT(mitF.length, D.length)} % aller Meldungen`],\n      [akt.length ? `In ${akt.join(' und ')}` : 'In den aktuellen Versionen', zahl(aktF.length), akt.map((v) => `${v}: ${aktF.filter((r) => r.v === v).length}`).join(' · ')],\n      ['Ursachen', `${offU} offen`, `${u.offen.length} vorgemerkt · ${u.erledigt.length} erledigt`]]);\n    h += '<div class=\"karten\">' +\n      karte({ t: 'Meldungen mit Fehler je Version', h: 'Anteil an allen Meldungen der Version', zeilen: VERS_AUF.map((v) => { const rs = D.filter((r) => r.v === v), f = rs.filter((r) => r.fehler_liste.length).length; return anteil(v, f, rs.length, 'warn', (r) => r.v === v && r.fehler_liste.length > 0, `${f} von ${zahl(rs.length)} · ${pctT(f, rs.length)} %`); }) }) +\n      karte({ t: 'Häufigste Fehler', h: 'nach Zahl der Meldungen · in welchen Versionen', zeilen: hz.map(([k, x]) => { const ids = new Set([...x.rs].map((r) => r.id)); return { name: k, wert: `${x.rs.size} Meld. · ${[...x.vs].sort(vgl).join(', ')}`, teile: [[pct(x.rs.size, maxH), 'warn']], f: (r) => ids.has(r.id), titel: 'Fehler: ' + k }; }) }) +\n      karte({ t: 'Was Nutzer bei 👎 angaben', h: `Auswahl im 👎-Formular (seit 1.3) · ${mitGr} Meldungen mit Grund`, zeilen: meiste(grs).map(([k, rs]) => anteil(k, rs.length, mitGr, 'warn', (r) => r.gr_text === k, String(rs.length))) }) + '<\/div>';\n    $('#s-fehler').innerHTML = h;\n  }\n  function sSpiele() {\n    const { p4, p5 } = spieleMaps();\n    const konsP4 = D.filter((r) => r.prot && r.prot.ps4.length).length;\n    const n5 = [...p5.keys()].filter((id) => !isHB(id)), hb = [...p5.keys()].filter(isHB);\n    const topK = (m, f, anz) => { const z = [...m].filter(([id]) => f(id)).sort((a, b) => b[1].rs.size - a[1].rs.size || String(a[1].name).localeCompare(String(b[1].name), 'de')).slice(0, anz); const max = z.length ? z[0][1].rs.size : 1;\n      return z.map(([id, x]) => ({ name: !x.name || x.name === id ? `${id} (Name fehlt)` : `${x.name} · ${id}`, wert: meldungen(x.rs.size), teile: [[pct(x.rs.size, max), 'bar']], f: (r) => r.prot && (r.prot.ps4.some((s) => s.id === id) || r.prot.spiele.some((s) => s.id === id)), titel: x.name })); };\n    const ort = new Map(); let alleS = 0;\n    for (const r of D) for (const s of (r.prot ? r.prot.spiele : [])) { ort.set(s.ort, (ort.get(s.ort) || 0) + 1); alleS++; }\n    let h = reiterKopf('Spiele', 'aus dem Protokoll: PS4-Spieleliste und jedes angefasste ShadowMount-Spiel') + wartetHinweis();\n    h += kzBlock([['PS4-Spiele', zahl(p4.size), `verschiedene · in ${meldungen(konsP4)}`], ['PS5-Kennungen', zahl(n5.length), 'Spiele und Apps, gelöscht oder Kachel entfernt'], ['Homebrew als Spiel', zahl(hb.length), 'Kennung FAKE… oder PPSA9…']]);\n    h += '<div class=\"karten\">' + karte({ t: 'Häufigste PS4-Spiele', h: 'in wie vielen Meldungen gesehen', zeilen: topK(p4, () => true, 8) }) +\n      karte({ t: 'Häufigste PS5-Kennungen', h: 'gelöscht oder Kachel entfernt', zeilen: topK(p5, (id) => !isHB(id), 8) }) +\n      karte({ t: 'Homebrew als Spiel', h: 'über ShadowMount eingebunden', zeilen: topK(p5, isHB, 8) }) +\n      karte({ t: 'Wo ShadowMount-Spiele liegen', h: `${zahl(alleS)} angefasste Spiele`, zeilen: [...ort].sort((a, b) => b[1] - a[1]).map(([k, n]) => anteil(k === '?' ? 'unbekannt' : k === 'intern' ? 'interne SSD' : k, n, alleS, 'bar', (r) => r.prot && r.prot.spiele.some((s) => s.ort === k), null)) }) + '<\/div>';\n    $('#s-spiele').innerHTML = h;\n  }\n  function sProgramme() {\n    const n = D.length;\n    const pm = gruppeVon(D, (r) => r.programme.map((x) => x.name).filter((x) => !KEIN_PROGRAMM.has(String(x).toLowerCase())));\n    const bt = D.filter((r) => r.bt_text), btN = (t) => bt.filter((r) => r.bt_text === t).length;\n    const smA = D.filter((r) => r.sm_text), smMit = smA.filter((r) => r.sm === 1 || r.sm === 2).length;\n    // „Browserspeicher“ steht auf fast jeder Konsole (Spur im Browser, kein eigener Einstieg) - getrennt genannt, nicht mitgezählt\n    const BS = 'Browserspeicher', einst = (r) => r.jb_liste.filter((j) => j !== BS);\n    const mitJb = D.filter((r) => einst(r).length), jb = gruppeVon(mitJb, einst), jbTop = meiste(jb)[0], nBs = D.filter((r) => r.jb_liste.includes(BS)).length;\n    let h = reiterKopf('Programme & Jailbreak', 'aus dem Protokoll: Kacheln, laufende Programme, Ordner und Daten') + wartetHinweis();\n    h += kzBlock([['Bedienung', `App ${pctT(btN('App'), bt.length)} %`, `ELF ${pctT(btN('ELF-Oberfläche'), bt.length)} % · nur Browser ${btN('nur Browser')} · ${zahl(bt.length)} mit Angabe`],\n      ['ShadowMount mit Spielen', `${pctT(smMit, smA.length)} %`, `${zahl(smMit)} von ${zahl(smA.length)} Meldungen mit Angabe`],\n      ['Häufigster Einstieg', jbTop ? `${jbTop[0]} ${pctT(jbTop[1].length, mitJb.length)} %` : '–', jbTop ? `${zahl(jbTop[1].length)} von ${zahl(mitJb.length)} Meldungen mit Angabe` : '']]);\n    h += '<div class=\"karten\">' +\n      karte({ t: 'Häufigste Programme', h: 'in wie vielen Meldungen · Ordnernamen wie „downloads“ ausgeblendet', zeilen: meiste(pm).slice(0, 10).map(([k, rs]) => ({ ...anteil(k, rs.length, n, 'bar', (r) => r.programme.some((x) => x.name === k)), titel: 'Programm: ' + k })) }) +\n      karte({ t: 'Jailbreak-Einstieg', h: `mehrere je Konsole möglich · ${zahl(mitJb.length)} mit Angabe · „${BS}“ (in ${meldungen(nBs)}) nicht mitgezählt`, zeilen: meiste(jb).map(([k, rs]) => anteil(k, rs.length, mitJb.length, 'okBar', (r) => r.jb_liste.includes(k), null)) }) +\n      karte({ t: 'ShadowMount beim Nachschauen', h: 'Zustand, den PS5 Cleanup vorfand', zeilen: meiste(gruppeVon(smA, (r) => r.sm_text)).map(([k, rs]) => anteil(k, rs.length, smA.length, 'bar', (r) => r.sm_text === k, null)) }) +\n      karte({ t: 'Bedienung', h: `seit 1.4 erfasst · ${zahl(bt.length)} Meldungen`, zeilen: meiste(gruppeVon(bt, (r) => r.bt_text)).map(([k, rs]) => anteil(k, rs.length, bt.length, 'okBar', (r) => r.bt_text === k, null)) }) + '<\/div>';\n    $('#s-programme').innerHTML = h;\n  }\n  function sVersionen() {\n    const neueste = VERS_AUF[VERS_AUF.length - 1];\n    const fw = gruppeVon(D, (r) => r.fw || null), fwTop = meiste(fw);\n    const haupt = gruppeVon(D, (r) => (r.fw ? String(r.fw).split('.')[0] + '.x' : null));\n    const hz = [...haupt].sort((a, b) => vgl(b[0], a[0]));\n    const schwach = hz.filter(([, rs]) => rs.length >= 5).map(([k, rs]) => [k, stat(rs)]).sort((a, b) => a[1].p - b[1].p)[0];\n    let h = reiterKopf('Versionen & Firmware', 'Version von PS5 Cleanup und Firmware der Konsole · Anteil 👍');\n    h += kzBlock([['Neueste Version mit Meldungen', neueste ? `${neueste} · ${stat(D.filter((r) => r.v === neueste)).pt} %` : '–', neueste ? `${zahl(D.filter((r) => r.v === neueste).length)} Meldungen` + (NEUESTE && vgl(NEUESTE, neueste) > 0 ? ` · ${NEUESTE} noch ohne 3 Meldungen` : '') : ''],\n      ['Häufigste Firmware', fwTop[0] ? fwTop[0][0] : '–', fwTop[0] ? `${meldungen(fwTop[0][1].length)} · ${pctT(fwTop[0][1].length, D.length)} %` : ''],\n      ['Am wenigsten zufrieden', schwach ? `${schwach[0]} · ${schwach[1].pt} %` : '–', schwach ? `Firmware-Hauptversion · ${schwach[1].n} Meldungen` : '']]);\n    /* NEU 15.12.2026 (da_Chris86: „warum bleiben die Leute auf einer älteren Version“): seit die neueste Version erschienen ist (erste echte\n     * Meldung damit) - wie viele Meldungen kamen noch von älteren Versionen, und wie viele davon hatten den Update-Hinweis im Protokoll */\n    const relZeit = NEUESTE ? D.filter((r) => r.v === NEUESTE && r.b === 'r').map((r) => String(r.zeit)).sort()[0] : null;\n    const seitRel = relZeit ? D.filter((r) => String(r.zeit) >= relZeit && r.b === 'r') : [];\n    const altV = seitRel.filter((r) => r.v && vgl(r.v, NEUESTE) < 0), altP = altV.filter((r) => r.prot), altH = altP.filter((r) => r.prot.update_hinweis);   /* Prüfung 678 P3-8 */\n    const altJe = [...gruppeVon(altV, (r) => r.v)].sort((a, b) => vgl(b[0], a[0]));\n    const updKarte = relZeit ? karte({ t: 'Alte Version trotz Update-Hinweis',\n      h: `seit ${NEUESTE} (${String(relZeit).slice(8, 10)}.${String(relZeit).slice(5, 7)}.): ${zahl(altV.length)} von ${zahl(seitRel.length)} Meldungen (${pctT(altV.length, seitRel.length)} %) · ${zahl(altH.length)} von ${zahl(altP.length)} mit Protokoll hatten den Hinweis`,\n      zeilen: altJe.map(([v, rs]) => ({ name: v, wert: `${meldungen(rs.length)} · ${rs.filter((r) => r.prot && r.prot.update_hinweis).length} mit Hinweis`,\n        teile: [[pct(rs.length, seitRel.length), 'warn']], f: (r) => r.v === v && String(r.zeit) >= relZeit && r.b === 'r', titel: `Version ${v} seit ${NEUESTE}` })) }) : '';\n    h += '<div class=\"karten\">' + updKarte +\n      karte({ t: 'Versionen', h: 'Zufriedenheit je Version · unter 85 % gelb', zeilen: [...gruppeVon(D, (r) => r.v || null)].sort((a, b) => vgl(b[0], a[0])).map(([k, rs]) => zuf(k, rs, (r) => r.v === k, 85)) }) +\n      karte({ t: 'Häufigste Firmware', h: 'Zufriedenheit je Firmware · die 8 häufigsten', zeilen: fwTop.slice(0, 8).map(([k, rs]) => zuf('FW ' + k, rs, (r) => r.fw === k)) }) +\n      karte({ t: 'Firmware-Hauptversion', h: 'unter 85 % gelb hervorgehoben', zeilen: hz.map(([k, rs]) => zuf(k, rs, (r) => r.fw && String(r.fw).split('.')[0] + '.x' === k, 85)) }) + '<\/div>';\n    $('#s-versionen').innerHTML = h;\n  }\n  function sLeistung() {\n    /* 15.12.2026: Median nur aus Läufen ohne USB-Laufwerk - mit USB dauert das Nachschauen etwa doppelt so lang, und der Anteil mit USB\n     * stieg von Version zu Version; so sah 1.8 langsamer aus als 1.5, obwohl derselbe Mitschnitt in 1.5 bis 1.9 gleich schnell läuft */\n    const ohneUsb = (r) => r.t > 0 && Array.isArray(r.speicher) && !r.speicher.includes('USB');   /* 0 s = alte Meldung ohne Messung */\n    const vs = VERS_AUF.filter((v) => D.filter((r) => r.v === v && ohneUsb(r)).length >= 10);   /* unter 10 Läufen kein fairer Vergleich (1.1-1.3: ohne Speicher-Angabe) */\n    const je = vs.map((v) => { const rs = D.filter((r) => r.v === v && ohneUsb(r)); return { v, a: med(rs.map((r) => r.t)), l: D.filter((r) => r.v === v && r.t > 60).length }; });\n    const maxA = Math.max(1, ...je.map((x) => x.a || 0));\n    const letzte = je[je.length - 1], erste = je[0];\n    const ueber = D.filter((r) => r.t > 60), aeltAkt = VERS_AUF.find((v) => AKTUELL.has(v));\n    const typen = ['Original', 'Slim', 'Pro'];\n    const jeTyp = (f, d, e) => typen.map((t) => { const a = med(D.filter((r) => r.konsole.typ === t).map(f)); return a == null ? '–' : komma(a, d); }).join(' · ') + e;\n    const fr = D.filter((r) => r.prot && r.prot.freigeraeumt_gb != null);\n    let h = reiterKopf('Leistung', 'Messwerte aus Rückmeldung und Protokoll · Median (typischer Wert, Ausreißer verzerren ihn nicht)') + wartetHinweis();\n    h += kzBlock([[letzte ? `Nachschauen ${letzte.v} (ohne USB)` : 'Nachschauen', letzte ? komma(letzte.a) + ' s' : '–', erste && erste !== letzte ? `${erste.v} waren es ${komma(erste.a)} s` : ''],\n      ['Über 60 s', `${ueber.length} Läufe`, aeltAkt ? `seit ${aeltAkt} nur ${ueber.filter((r) => vgl(r.v || '0', aeltAkt) >= 0).length}` : ''],\n      ['Speicherbremse', `${D.filter((r) => r.sb).length}×`, `in ${zahl(D.length)} Meldungen`]]);\n    h += '<div class=\"karten\">' +\n      karte({ t: 'Nachschauen je Version', h: 'Median ohne USB-Laufwerk (es bremst etwa 2×) · Läufe über 60 s: alle', zeilen: je.map((x) => ({ name: x.v, wert: `${komma(x.a)} s · ${x.l}× über 60 s`, teile: [[pct(x.a, maxA), 'bar']], f: (r) => r.v === x.v && r.t > 60, titel: `Version ${x.v} · Nachschauen über 60 s` })) }) +\n      karte({ t: 'Je Konsole', h: 'Original · Slim · Pro', zeilen: [\n        { name: 'Start bis erstes Bild', wert: jeTyp((r) => r.prot && r.prot.zeit_start, 0, ' ms') }, { name: 'Nachschauen', wert: jeTyp((r) => r.t, 1, ' s') },\n        { name: 'Tastendruck bis Bild', wert: jeTyp((r) => r.prot && r.prot.zeit_taste, 0, ' ms') }, { name: 'Höchster Speicher', wert: jeTyp((r) => r.mb, 1, ' MB') },\n        { name: 'Gefundene Einträge', wert: jeTyp((r) => r.n, 0, '') }] }) +\n      karte({ t: 'Wie viel freigeräumt wird', h: `${zahl(fr.length)} Bereinigungen`, zeilen: STUFEN.map(([n, a, b]) => anteil(n, fr.filter((r) => r.prot.freigeraeumt_gb >= a && r.prot.freigeraeumt_gb < b).length, fr.length, 'okBar',\n        (r) => r.prot && r.prot.freigeraeumt_gb != null && r.prot.freigeraeumt_gb >= a && r.prot.freigeraeumt_gb < b, null)) }) + '<\/div>';\n    $('#s-leistung').innerHTML = h;\n  }\n\n  // ---------- Reiter, Bedienung\n  function tab(t) {\n    document.querySelectorAll('#tabs button').forEach((b) => { const an = b.dataset.t === t; b.classList.toggle('on', an); b.setAttribute('aria-selected', an); });\n    document.querySelectorAll('.panel').forEach((p) => p.classList.toggle('on', p.id === 'p-' + t));\n  }\n  function alles() {\n    FILTER = new Map(); fz = 0;\n    const vers = [...new Set(D.map((r) => r.v).filter(Boolean))].sort((a, b) => vgl(b, a));\n    // Prüfung 633: nur Versionen mit mindestens 3 Meldungen - eine einzelne Meldung mit erfundener Nummer schiebt nichts ins Archiv\n    const anz = new Map(); D.forEach((r) => { if (r.v) anz.set(r.v, (anz.get(r.v) || 0) + 1); });\n    const fest = vers.filter((v) => anz.get(v) >= 3).slice(0, 2);\n    VERS_AUF = vers.filter((v) => anz.get(v) >= 3).reverse();\n    // 08.12.2026 (da_Chris86: #1166 fehlte unter Aktuell): eine frisch veröffentlichte Version mit noch weniger als 3 Meldungen gehört\n    // trotzdem zu Aktuell - alles, was neuer ist als die neueste Version mit 3 Meldungen (schiebt selbst nichts ins Archiv)\n    AKTUELL = new Set([...(fest.length ? vers.filter((v) => vgl(v, fest[0]) > 0) : []), ...fest]);\n    auswahlRang();\n    // ein aktiver Klick-Filter behält seine Bedingung (die Funktion), nur die Nummer ist neu\n    kpis(); brauchtDich(); ursachen(); versionenKarte(); blick(); liste();\n    sKonsolen(); sFehler(); sSpiele(); sProgramme(); sVersionen(); sLeistung();\n    konsolen(); fehler(); spiele(); programme(); versionen(); leistung();\n  }\n  document.addEventListener('click', (e) => {\n    const el = e.target.closest('[data-f],[data-mehr],[data-chip-weg],[data-archiv],[data-weiter],[data-blick-auf],[data-meldung],[data-thema-wahl],[data-ansicht],[data-teil-knopf],#tabs button');\n    if (!el) return;\n    if (el.matches('#tabs button')) tab(el.dataset.t);\n    else if (el.dataset.themaWahl) { thema(el.dataset.themaWahl); merke('ps5c_thema', el.dataset.themaWahl); }\n    else if (el.dataset.ansicht) { ansichtSetzen(el.dataset.ansicht); merke('ps5c_ansicht', ANSICHT); liste(); }\n    else if (el.dataset.meldung) zeigeMeldung(el.dataset.meldung);\n    else if (el.dataset.teilKnopf) {\n      const xs = document.querySelectorAll(`[data-teil=\"${el.dataset.teilKnopf}\"]`), zeigen = xs.length > 0 && xs[0].hidden;\n      xs.forEach((x) => { x.hidden = !zeigen; });\n      el.textContent = zeigen ? 'weniger anzeigen' : `alle ${el.dataset.n} anzeigen`;\n    }\n    else if (el.dataset.archiv) { F.ans = ''; $('#fAns').value = ''; liste(); }\n    else if (el.dataset.weiter != null) { const k = el.dataset.weiter, ab = Number(el.dataset.ab); el.insertAdjacentHTML('beforebegin', zeilenAb(k, ab, ab + STUECK)); el.remove(); }\n    else if (el.dataset.blickAuf) { const k = el.dataset.blickAuf; if (BLICK.auf.has(k)) BLICK.auf.delete(k); else BLICK.auf.add(k); blick(); sKonsolen(); }\n    else if (el.dataset.chipWeg) {\n      const k = el.dataset.chipWeg;\n      if (k === 'alles') { felderLeeren(); F.extra = null; } else if (k === 'extra') F.extra = null;\n      else if (k === 'suche') { F.suche = ''; $('#suche').value = ''; } else if (k === 'erg') { F.erg = ''; $('#fErg').value = ''; }\n      else if (FELDER[k]) { F[k] = ''; $('#' + FELDER[k].id).value = ''; }\n      liste();\n    }\n    else if (el.dataset.mehr) mehr(el);\n    else if (el.dataset.f) { e.preventDefault(); zeigeGefiltert(el.dataset.f); }\n  });\n  // Klick-Zeilen sind auch mit der Tastatur erreichbar (Enter oder Leertaste)\n  document.addEventListener('keydown', (e) => {\n    if ((e.key === 'Enter' || e.key === ' ') && e.target.matches && e.target.matches('[data-f]:not(button)')) { e.preventDefault(); zeigeGefiltert(e.target.dataset.f); }\n  });\n  $('#suche').addEventListener('input', (e) => { F.suche = e.target.value.trim(); if (F.suche) tab('liste'); liste(); });\n  $('#fAns').addEventListener('change', (e) => { F.ans = e.target.value; liste(); });\n  $('#fErg').addEventListener('change', (e) => { F.erg = e.target.value; liste(); });\n  for (const [k, f] of Object.entries(FELDER)) $('#' + f.id).addEventListener('change', (e) => { F[k] = e.target.value; liste(); });\n  $('#fSort').addEventListener('change', (e) => {\n    F.sort = LISTE_SORT[e.target.value] ? e.target.value : 'neu';\n    ansichtSetzen(SORT_ANSICHT[F.sort] || (ANSICHT === 'liste' ? 'liste' : 'tage'));\n    liste();\n  });\n  document.addEventListener('change', (e) => {\n    const s = e.target;\n    if (!s.matches || !s.matches('select[data-klein]')) return;\n    const w = s.dataset.klein;\n    if (w === 'ursachen') { URS_SORT = s.value; ursachen(); } else if (w === 'b_sort') { BLICK.sort = s.value; blick(); }\n    else if (w === 'b_ver') { BLICK.ver = s.value; blick(); } else if (w === 'b_tage') { BLICK.tage = s.value; blick(); }\n    const neu = document.querySelector(`select[data-klein=\"${w}\"]`); if (neu) neu.focus();\n  });\n  // Sortier-Auswahl der Tabellen: nur den betroffenen Reiter neu zeichnen (offene \"alle anzeigen\" bleiben dort zu)\n  const BEREICHE = { konsolen: () => konsolen(), fehler: () => fehler(), spiele: () => spiele(), programme: () => programme(), versionen: () => versionen() };\n  document.addEventListener('change', (e) => {\n    const s = e.target;\n    if (!s.matches || !s.matches('select[data-sort]')) return;\n    SORT.set(s.dataset.sort, s.value);\n    const f = BEREICHE[s.dataset.bereich]; if (f) f();\n    const neu = document.querySelector(`select[data-sort=\"${s.dataset.sort}\"]`); if (neu) neu.focus();\n  });\n  window.addEventListener('hashchange', oeffneAnker);\n  lade();\n})();\n";
const UEBERSICHT_LOGO = "data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAHAAAABwCAYAAADG4PRLAAAWfmNhQlgAABZ+anVtYgAAAB5qdW1kYzJwYQARABCAAACqADibcQNjMnBhAAAAFlhqdW1iAAAAR2p1bWRjMm1hABEAEIAAAKoAOJtxA3VybjpjMnBhOjA5YzFlNjQxLTBjYzctNGUxNi05M2Y4LWVjODBiYmMxZjMxYwAAAAOTanVtYgAAAClqdW1kYzJhcwARABCAAACqADibcQNjMnBhLmFzc2VydGlvbnMAAAAAuGp1bWIAAABEanVtZGNib3IAEQAQgAAAqgA4m3ETYzJwYS5pbmdyZWRpZW50LnYzAAAAABhjMnNoyvf8HqN2xy4UcPlQSeS0OgAAAGxjYm9yo2lkYzpmb3JtYXRpaW1hZ2UvcG5namluc3RhbmNlSUR4LHhtcDppaWQ6NzNhYTY3NTUtOTgxMy00YTI3LTgxMmItZmNlOTJkZGNmMmU1bHJlbGF0aW9uc2hpcGhwYXJlbnRPZgAAAeJqdW1iAAAAQWp1bWRjYm9yABEAEIAAAKoAOJtxE2MycGEuYWN0aW9ucy52MgAAAAAYYzJzaP+7Yq0YyD1VhJG6tGNPl/gAAAGZY2JvcqJnYWN0aW9uc4KiZmFjdGlvbmtjMnBhLm9wZW5lZGpwYXJhbWV0ZXJzoWtpbmdyZWRpZW50c4GiY3VybHgtc2VsZiNqdW1iZj1jMnBhLmFzc2VydGlvbnMvYzJwYS5pbmdyZWRpZW50LnYzZGhhc2hYIBQmSauRuQCTM8LBCNq4om9lXsRzl0aqqii3udB8F/VdpGZhY3Rpb254HWNvbS5hbnRocm9waWMuY2xhdWRlLnByb3ZpZGVkanBhcmFtZXRlcnOheB9jb20uYW50aHJvcGljLm9yaWdpbi1jb25maWRlbmNlZ3Vua25vd25rZGVzY3JpcHRpb254ZkNsYXVkZSBwcm92aWRlZCB0aGlzIGZpbGUgYXQgdGhlIHJlcXVlc3Qgb2YgYSB1c2VyIGFuZCBtYXkgaGF2ZSBjcmVhdGVkIG9yIG1vZGlmaWVkIHRoZSBmaWxlIGNvbnRlbnRzLm1zb2Z0d2FyZUFnZW50oWRuYW1lZkNsYXVkZXJhbGxBY3Rpb25zSW5jbHVkZWT1AAAAyGp1bWIAAABAanVtZGNib3IAEQAQgAAAqgA4m3ETYzJwYS5oYXNoLmRhdGEAAAAAGGMyc2ir1qZUC5HhQA3DB8woHzhWAAAAgGNib3KlY2FsZ2ZzaGEyNTZjcGFkTQAAAAAAAAAAAAAAAABkaGFzaFgg56eJ59i6Tr2lJmBC6zwlKDOTxHAki4276N7AYwoeJ9lkbmFtZW5qdW1iZiBtYW5pZmVzdGpleGNsdXNpb25zgaJlc3RhcnQYIWZsZW5ndGgZFooAAAI+anVtYgAAACdqdW1kYzJjbAARABCAAACqADibcQNjMnBhLmNsYWltLnYyAAAAAg9jYm9ypWNhbGdmc2hhMjU2aXNpZ25hdHVyZXhNc2VsZiNqdW1iZj0vYzJwYS91cm46YzJwYTowOWMxZTY0MS0wY2M3LTRlMTYtOTNmOC1lYzgwYmJjMWYzMWMvYzJwYS5zaWduYXR1cmVqaW5zdGFuY2VJRHgseG1wOmlpZDo5YzA4N2Q5Ny1iNjAyLTRmYjAtODlkYS1kMDQwMmQxNWYxNzVyY3JlYXRlZF9hc3NlcnRpb25zg6JjdXJseC1zZWxmI2p1bWJmPWMycGEuYXNzZXJ0aW9ucy9jMnBhLmluZ3JlZGllbnQudjNkaGFzaFggFCZJq5G5AJMzwsEI2riib2VexHOXRqqqKLe50HwX9V2iY3VybHgqc2VsZiNqdW1iZj1jMnBhLmFzc2VydGlvbnMvYzJwYS5hY3Rpb25zLnYyZGhhc2hYIAI8F54UZRfo1mKl1qrmErV4C1RqvxpD+HVn0NrEaf+aomN1cmx4KXNlbGYjanVtYmY9YzJwYS5hc3NlcnRpb25zL2MycGEuaGFzaC5kYXRhZGhhc2hYIIEONSUWMu2dTlHnWzUQGe55ZA8ecx8hv97d/2k9LB1ZdGNsYWltX2dlbmVyYXRvcl9pbmZvo2RuYW1lb0FudGhyb3BpYyBGaWxlc2d2ZXJzaW9uZTEuMC4wa3NwZWNWZXJzaW9uZTIuNC4wAAAQOGp1bWIAAAAoanVtZGMyY3MAEQAQgAAAqgA4m3EDYzJwYS5zaWduYXR1cmUAAAAQCGNib3LShFkCEqIBJhghWQIKMIICBjCCAY2gAwIBAgIUQOWgCu7COdC+uIP6BkIFPWdVEwAwCgYIKoZIzj0EAwMwSTEXMBUGA1UEChMOQW50aHJvcGljLCBQQkMxLjAsBgNVBAMTJUFudGhyb3BpYyBDb250ZW50IENyZWRlbnRpYWxzIFJvb3QgQ0EwHhcNMjYwODA3MTg0MzU2WhcNMjgwODA2MTk0MzU2WjBEMRcwFQYDVQQKEw5BbnRocm9waWMsIFBCQzEpMCcGA1UEAxMgQW50aHJvcGljIENsYXVkZSBDb250ZW50IFNpZ25pbmcwWTATBgcqhkjOPQIBBggqhkjOPQMBBwNCAASYegpry1AYBRTVNL1CpTlbROnY3dey+UrsF9C3phYrATN3ZHf93Mo8RQN0KOUuOn19P4oWNFWe5n2/She9N7eTo1gwVjAOBgNVHQ8BAf8EBAMCB4AwFQYDVR0lBA4wDAYKKwYBBAGD6F4CATAMBgNVHRMBAf8EAjAAMB8GA1UdIwQYMBaAFM5R4gSBTmRbI/jjxM+aPpzB11zCMAoGCCqGSM49BAMDA2cAMGQCMDFzHRSeAXrSy1WOzkbhPZ6Km2wGTmZ/2gK18k8BQGXyqz88Rdrz6CTX9flAnYNVxgIwcF9c3fVhqmJKpi+UhasNUMko69cyX6STPfta3Q8EjyzDjzoyrol46FP6VFHhvUcJoWNwYWRZDZ4AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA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";
// >>> UEBERSICHT-GEBAUT
