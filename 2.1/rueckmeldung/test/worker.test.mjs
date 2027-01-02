// Automatische Tests für den Rückmeldungs-Worker.
// Start:  npm test   (oder: node --test test/)
import { describe, it, beforeEach, afterEach } from 'node:test';
import assert from 'node:assert/strict';
import worker, { namenAusKatalogen, zahlRund, zahlText, zahlenEinsetzen, zahlenAktualisieren, tagesmeldung } from '../src/index.js';
import {
  neueUmgebung,
  netzAttrappe,
  neuerCtx,
  basicAuth,
  BASIS,
  PASSWORT,
  DUMMY_TOKEN,
  TEST_SECRET_FALSCH,
  TEST_SECRET_DOPPELT,
  SITEVERIFY,
  WEBHOOK,
  KATALOG_P,
  KATALOG_J,
  testKatalogP,
  GITHUB_RELEASES,
} from './hilfen.mjs';

const ECHTES_FETCH = globalThis.fetch;
let netz;

beforeEach(() => {
  netz = netzAttrappe();
  globalThis.fetch = netz.fetchErsatz;
});
afterEach(() => {
  globalThis.fetch = ECHTES_FETCH;
  assert.deepEqual(netz.fremd, [], 'kein Aufruf an fremde Adressen');
});

// Genau so sieht ein echter Link aus der PS5-App aus (Vorgabe aus der App, 03.11.2026).
const ECHTER_LINK =
  '/r?v=1.0.7&b=t&bd=2611031946&s=2&m=CFI-7021&fw=12.00&l=de&dd=1&jb=y2jb,browser&sp=110&sm=1' +
  '&a=12.30.5.8.40.20.3&n=118&g=4&f=1&p=0&ps=0&u=0&sb=0&mb=38&t=12&ab=0&ok=0' +
  '&e=sony.ps4.i.0x80990001~datei.rest.m2.EACCES';

const ERWARTETE_ZEILE = {
  v: '1.0.7', b: 't', bd: '2611031946', s: 2, m: 'CFI-7021', fw: '12.00', l: 'de', dd: 1, jb: 'y2jb,browser',
  sp: '110', sm: 1, a: '12.30.5.8.40.20.3', n: 118, g: 4, f: 1, p: 0, ps: 0, u: 0, sb: 0, mb: 38, t: 12, ab: 0, ok: 0,
  fehler: '[{"schritt":"sony","art":"ps4","ort":"i","code":"0x80990001"},{"schritt":"datei","art":"rest","ort":"m2","code":"EACCES"}]',
  // NEU 1.0.10
  fehler2: '[{"schritt":"sony","art":"ps4","ort":"i","code":"0x80990001"},{"schritt":"datei","art":"rest","ort":"m2","code":"EACCES"}]',
  uz: null,
  db: null, hb: null, ek: null,
  protokoll: null, protokoll2: null,
  art: null, quelle: null, // NEU 1.1: nur bei direkt gesendeten Meldungen
  gr: null, hg: null, // NEU 1.3
  bt: null, // NEU 1.4
  gl: null, sl: null, // NEU 1.4: Sprachkürzel (Gerät, PS5)
  einordnung: null, // 29.11.2026: Vermerk des Entwicklers, nie aus dem Formular
};

const escHtml = (s) =>
  String(s).replace(/[&<>"']/g, (z) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' })[z]);
const zeile = (name, wert) => `<tr><th scope="row">${escHtml(name)}</th><td>${escHtml(wert)}</td></tr>`;
const unesc = (s) => s.replace(/&quot;/g, '"').replace(/&#39;/g, "'").replace(/&lt;/g, '<').replace(/&gt;/g, '>').replace(/&amp;/g, '&');

async function hole(env, pfad, init = {}, ctx = neuerCtx()) {
  const antwort = await worker.fetch(new Request(BASIS + pfad, init), env, ctx);
  const text = await antwort.text();
  return { antwort, text, status: antwort.status, ctx };
}

// Liest die versteckten Formularfelder aus der Seite (so wie der Browser sie mitschicken würde).
function versteckteFelder(html) {
  const felder = {};
  for (const m of html.matchAll(/<input type="hidden" name="([^"]+)" value="([^"]*)">/g)) felder[unesc(m[1])] = unesc(m[2]);
  return felder;
}

function formular(felder) {
  const q = new URLSearchParams();
  for (const [k, v] of Object.entries(felder)) if (v !== undefined) q.set(k, v);
  return q;
}

let fidZaehler = 0;
const neueFid = () => ('testformular' + String(++fidZaehler).padStart(10, '0')).slice(0, 22);

async function sende(env, felder, { kopf = {}, ctx = neuerCtx() } = {}) {
  const alle = { fid: neueFid(), 'cf-turnstile-response': DUMMY_TOKEN, ...felder };
  const ergebnis = await hole(
    env,
    '/senden',
    { method: 'POST', headers: { 'content-type': 'application/x-www-form-urlencoded', ...kopf }, body: formular(alle).toString() },
    ctx
  );
  await ctx.fertig();
  return ergebnis;
}

// Kompletter Weg wie im Browser: Seite holen, versteckte Felder übernehmen, Wertung/Text dazu, absenden.
async function seiteUndSenden(env, link, { wertung = 'problem', text = '', kopf = {}, ctx, ...extra } = {}) {
  const seite = await hole(env, link);
  return sende(env, { ...versteckteFelder(seite.text), wertung, text, ...extra }, { kopf, ctx });
}

function pruefeSicherheitsHeader(antwort) {
  const csp = antwort.headers.get('content-security-policy') || '';
  assert.match(csp, /default-src 'none'/);
  assert.match(csp, /frame-ancestors 'none'/);
  assert.equal(antwort.headers.get('x-content-type-options'), 'nosniff');
  assert.equal(antwort.headers.get('referrer-policy'), 'no-referrer');
  assert.equal(antwort.headers.get('x-frame-options'), 'DENY');
  assert.equal(antwort.headers.get('set-cookie'), null, 'es darf kein Cookie gesetzt werden');
}

const auth = (pw = PASSWORT, benutzer = 'admin') => ({ headers: { Authorization: basicAuth(benutzer, pw) } });

// ---------------------------------------------------------------------------

describe('GET /r – echter Link aus der App', () => {
  it('zeigt alle Angaben in Klartext, gruppiert, mit Hinweisen und Turnstile', async () => {
    const env = neueUmgebung();
    const { antwort, text, status } = await hole(env, ECHTER_LINK);
    assert.equal(status, 200);
    assert.match(antwort.headers.get('content-type'), /^text\/html; charset=utf-8/);
    pruefeSicherheitsHeader(antwort);
    assert.ok(text.includes('<html lang="de">'));
    assert.ok(text.includes('<h1>PS5 Cleanup – Rückmeldung</h1>'));

    // Gruppen in der vorgegebenen Reihenfolge
    const titel = [...text.matchAll(/<h2>([^<]+)<\/h2>/g)].map((m) => m[1]);
    assert.deepEqual(titel, ['Programm', 'Konsole', 'Umgebung', 'Ergebnis', 'Fehler']);

    for (const [name, wert] of [
      ['Version', '1.0.7'],
      ['Fassung', 'Test-Fassung (löscht nie)'],
      ['Bau', '03.11.26 19:46'],
      ['Zeitpunkt', 'am Ende, nach der Simulation'],
      ['Seitensprache', 'Deutsch'],
      ['Modell', 'CFI-7021'],
      ['Firmware', '12.00'],
      ['Laufwerks-Kopplung', 'online gekoppelt (Wert 1)'],
      ['Jailbreak-Einstiege', 'YouTube (Y2JB), Browserspeicher'],
      ['Speicher', 'M.2 ja, erweiterter Speicher ja, USB-Laufwerk nein'],
      ['ShadowMount', 'ShadowMount-Spiele vorhanden'],
      ['Einträge je Bereich', 'Spiele 12 · Apps 30 · Spielstände 5 · Trophäen 8 · Bilder & Videos 40 · Sonstiges 20 · Jailbreak 3'],
      ['Gefundene Einträge', '118'],
      ['Zum Löschen ausgewählt', '4'],
      ['Fehler', '1'],
      ['Nur teilweise entfernt', '0'],
      ['Vom PS4-Schutz zurückgehalten', '0'],
      ['Nicht geprüfte Ordner', '0'],
      ['Speicherbremse', 'nein'],
      ['Höchster Speicherverbrauch', '38 MB'],
      ['Dauer des Nachschauens', '12 s'],
      ['Abgebrochen', 'nein'],
      ['Ergebnis laut App', 'Simulation mit Fehlern (nichts gelöscht)'], // 1.2: ECHTER_LINK ist eine Test-Fassung (b=t)
      ['1.', 'Sony-Deinstallation · PS4-Spiel · intern · 0x80990001'],
      ['2.', 'Datei/Ordner löschen · Reste · M.2 · EACCES'],
    ]) {
      assert.ok(text.includes(zeile(name, wert)), `fehlt: ${name} = ${wert}`);
    }

    // Pflicht-Hinweise
    assert.ok(
      text.includes(
        'Gesendet wird nur, was hier steht, plus dein 👍/👎 und dein Text – und, wenn unten angehakt, das bereinigte Protokoll. Kein Konto, keine IP-Adresse, keine Dateien. Wie bei jedem Webseitenaufruf sieht der Server kurz die Internet-Adresse deines Geräts – wir speichern sie nicht.'
      )
    );
    assert.ok(text.includes('Bitte schreib keine persönlichen Daten in das Textfeld.'));
    assert.ok(text.includes('href="/datenschutz?l=de"'));
    assert.ok(text.includes('👍 Hat geklappt'));
    assert.ok(text.includes('👎 Problem'));
    assert.ok(text.includes('maxlength="500"'));
    assert.ok(text.includes('data-sitekey="1x00000000000000000000AA"'));
    assert.ok(text.includes('action="/senden"'));
    assert.ok(!text.includes('ohne Gerätedaten'));

    // Versteckte Felder = genau die geprüften Werte aus dem Link (in derselben Schreibweise)
    const felder = versteckteFelder(text);
    const erwartet = Object.fromEntries(new URLSearchParams(ECHTER_LINK.slice(3)));
    assert.match(felder.fid, /^[A-Za-z0-9_-]{22}$/);
    delete felder.fid;
    assert.deepEqual(felder, erwartet);

    // Die Seite selbst ruft nichts auf.
    assert.equal(netz.turnstile.length + netz.webhookAufrufe.length, 0);
  });

  it('Englisch mit l=en', async () => {
    const { text } = await hole(neueUmgebung(), ECHTER_LINK.replace('l=de', 'l=en'));
    assert.ok(text.includes('<html lang="en">'));
    assert.ok(text.includes('<h1>PS5 Cleanup – Feedback</h1>'));
    const titel = [...text.matchAll(/<h2>([^<]+)<\/h2>/g)].map((m) => m[1]);
    assert.deepEqual(titel, ['Program', 'Console', 'Environment', 'Result', 'Errors']);
    assert.ok(text.includes(zeile('Build', 'test build (never deletes)')));
    assert.ok(text.includes(zeile('Built', '2026-11-03 19:46')));
    assert.ok(text.includes(zeile('ShadowMount', 'ShadowMount games present')));
    assert.ok(text.includes(zeile('1.', 'Sony uninstall · PS4 game · internal · 0x80990001')));
    assert.ok(text.includes('Only what is shown here is sent, plus your 👍/👎 and your text – and, if ticked below, the cleaned log.'));
    assert.ok(text.includes('Please do not write any personal data into the text field.'));
    assert.ok(text.includes('href="/datenschutz?l=en"'));
    assert.ok(text.includes('data-language="en"'));
  });

  it('Sprachwechsel-Link behält alle Werte', async () => {
    const { text } = await hole(neueUmgebung(), ECHTER_LINK);
    const href = unesc(/<a href="(\/r\?[^"]+)" lang="en">/.exec(text)[1]);
    const neu = Object.fromEntries(new URL(BASIS + href).searchParams);
    const alt = Object.fromEntries(new URLSearchParams(ECHTER_LINK.slice(3)));
    assert.deepEqual(neu, { ...alt, l: 'en' });
  });

  // NEU 1.0.8 (06.11.2026): Kopplung in Worten wie in der App, Zahl in Klammern; erste PS5 nach der Modellnummer
  it('Laufwerks-Kopplung in Worten (alle Werte, erste PS5, Englisch)', async () => {
    const env = neueUmgebung();
    for (const [dd, m, wort] of [
      ['0', 'CFI-2016', 'gekoppelt (Wert 0)'],
      ['1', 'CFI-7021', 'online gekoppelt (Wert 1)'],
      ['2', 'CFI-2116B', 'nicht gekoppelt (Wert 2)'],
      ['3', 'CFI-7021', 'Koppeln nicht fertig (Wert 3)'],
      ['4', 'CFI-2116', 'Entkoppeln nicht fertig (Wert 4)'],
      ['5', 'CFI-2016', 'ab Werk gekoppelt (Wert 5)'],
      ['6', 'CFI-2016', 'ab Werk gekoppelt (Wert 6)'],
      ['7', 'CFI-2016', 'Wert 7'],
      ['0', 'CFI-1216A', 'erste PS5, Laufwerk fest eingebaut (Wert 0)'],
      ['0', 'CFI-1016B', 'erste PS5, Digital Edition (Wert 0)'],
      ['-1', 'CFI-7021', 'nicht abgefragt'],
    ]) {
      const { text } = await hole(env, `/r?v=1.0.8&m=${m}&dd=${dd}`);
      assert.ok(text.includes(zeile('Laufwerks-Kopplung', wort)), `dd=${dd} m=${m}`);
    }
    let { text } = await hole(env, '/r?v=1.0.8&m=CFI-2016&dd=6&l=en');
    assert.ok(text.includes(zeile('Drive pairing', 'factory paired (value 6)')));
    ({ text } = await hole(env, '/r?v=1.0.8&m=CFI-7021&dd=1&l=en'));
    assert.ok(text.includes(zeile('Drive pairing', 'paired online (value 1)')));
    ({ text } = await hole(env, '/r?v=1.0.8&m=CFI-7021&dd=4&l=en'));
    assert.ok(text.includes(zeile('Drive pairing', 'unpairing not finished (value 4)')));
    ({ text } = await hole(env, '/r?v=1.0.8&m=CFI-1016A&dd=0&l=en'));
    assert.ok(text.includes(zeile('Drive pairing', 'original PS5, built-in drive (value 0)')));
    ({ text } = await hole(env, '/r?v=1.0.8&dd=1'));
    assert.ok(text.includes(zeile('Laufwerks-Kopplung', 'online gekoppelt (Wert 1)')), 'ohne Modell: nach dem Wert');
  });

  it('weitere Werte: normale Fassung, ShadowMount-Zustände, Kopplung nicht abgefragt, Jailbreak leer', async () => {
    const env = neueUmgebung();
    let { text } = await hole(env, '/r?v=1.0.7&b=r&s=2&sm=2&dd=-1&jb=');
    assert.ok(text.includes(zeile('Zeitpunkt', 'am Ende, nach dem Löschen')));
    assert.ok(text.includes(zeile('Fassung', 'normale Fassung (löscht)')));
    assert.ok(text.includes(zeile('ShadowMount', 'vor dem Löschen angehalten')));
    assert.ok(text.includes(zeile('Laufwerks-Kopplung', 'nicht abgefragt')));
    assert.ok(text.includes(zeile('Jailbreak-Einstiege', 'keine angegeben')));
    assert.ok(text.includes(zeile('', 'keine Fehlerdetails im Link')));
    ({ text } = await hole(env, '/r?s=0&sm=0'));
    assert.ok(text.includes(zeile('Zeitpunkt', 'vor dem Nachschauen')));
    assert.ok(text.includes(zeile('ShadowMount', 'keine ShadowMount-Spiele')));
    assert.ok(!text.includes('<h2>Ergebnis</h2>'), 'ohne Ergebnis-Werte keine Ergebnis-Gruppe');
    ({ text } = await hole(env, '/r?s=1&sm=3&ok=1&sb=1&ab=1'));
    assert.ok(text.includes(zeile('Zeitpunkt', 'nach dem Nachschauen')));
    assert.ok(text.includes(zeile('ShadowMount', 'Zustand unklar')));
    assert.ok(text.includes(zeile('Ergebnis laut App', 'alles geklappt')));
    assert.ok(text.includes(zeile('Speicherbremse', 'ja')));
    assert.ok(text.includes(zeile('Abgebrochen', 'ja')));
  });

  it('ohne Parameter: funktioniert, Hinweis „ohne Gerätedaten“', async () => {
    for (const pfad of ['/r', '/r?', '/r?l=de']) {
      const { text, status } = await hole(neueUmgebung(), pfad);
      assert.equal(status, 200);
      assert.ok(text.includes('ohne Gerätedaten'), pfad);
      assert.ok(!text.includes('<h2>Programm</h2>'));
      assert.ok(text.includes('<form id="formular"'));
      assert.deepEqual(Object.keys(versteckteFelder(text)), ['l', 'fid']);
    }
    const en = await hole(neueUmgebung(), '/r?l=en');
    assert.ok(en.text.includes('without device data'));
  });

  it('CSP: nur eigenes Skript (Nonce) und Turnstile; Nonce jedes Mal neu; nichts Fremdes geladen', async () => {
    const env = neueUmgebung();
    const a = await hole(env, ECHTER_LINK);
    const b = await hole(env, ECHTER_LINK);
    const csp = a.antwort.headers.get('content-security-policy');
    const nonce = /'nonce-([A-Za-z0-9_-]+)'/.exec(csp)[1];
    assert.match(csp, /script-src 'nonce-[A-Za-z0-9_-]+' https:\/\/challenges\.cloudflare\.com/);
    assert.match(csp, /frame-src https:\/\/challenges\.cloudflare\.com/);
    const skripte = [...a.text.matchAll(/<script\b[^>]*>/g)].map((m) => m[0]);
    assert.equal(skripte.length, 2, 'genau zwei Skripte: eigenes + Turnstile');
    for (const s of skripte) assert.ok(s.includes(`nonce="${nonce}"`));
    assert.ok(skripte[1].includes('src="https://challenges.cloudflare.com/turnstile/v0/api.js"'));
    assert.notEqual(nonce, /'nonce-([A-Za-z0-9_-]+)'/.exec(b.antwort.headers.get('content-security-policy'))[1]);
    assert.notEqual(versteckteFelder(a.text).fid, versteckteFelder(b.text).fid);
    const extern = [...a.text.matchAll(/\b(?:src|href)="(https?:[^"]*)"/g)].map((m) => m[1]);
    assert.deepEqual(extern, ['https://challenges.cloudflare.com/turnstile/v0/api.js']);
    assert.ok(!/<link\b/i.test(a.text));
    assert.ok(!/@import|url\(/i.test(a.text));
  });

  it('HEAD /r liefert Kopfzeilen ohne Inhalt', async () => {
    const antwort = await worker.fetch(new Request(BASIS + ECHTER_LINK, { method: 'HEAD' }), neueUmgebung(), neuerCtx());
    assert.equal(antwort.status, 200);
    assert.equal(await antwort.text(), '');
  });
});

describe('GET /r – bösartige und ungültige Parameter', () => {
  it('m=<script> und Müll in allen Feldern: nichts ungefiltert, „unbekannt“ bzw. weggelassen', async () => {
    const boese = {
      m: '<script>alert(1)</script>',
      v: '"><img src=x onerror=alert(1)>',
      fw: '<svg/onload=alert(1)>',
      l: '"><script>alert(1)</script>',
      b: "t' onmouseover='alert(1)",
      bd: '<b>2611031946</b>',
      s: 'javascript:alert(1)',
      dd: '1<script>',
      jb: '<script>alert(1)</script>,y2jb"onclick="alert(1)',
      sp: '1<1',
      sm: '9',
      a: '1.2.3.4.5.6.<7>',
      n: '<b>1</b>',
      g: '-5',
      f: '100001',
      p: '1e3',
      ok: '1<script>',
      e: '<script>alert(1)</script>~sony.ps4.i.<img src=x onerror=alert(1)>~sony.ps4.i.0x80990001"><b>',
      foo: '<script>alert(2)</script>',
    };
    const { text, status, antwort } = await hole(neueUmgebung(), '/r?' + new URLSearchParams(boese));
    assert.equal(status, 200);
    pruefeSicherheitsHeader(antwort);
    for (const verboten of ['alert(', 'onerror', 'onload', 'onmouseover', 'onclick', '<img', '<svg', '<b>']) {
      assert.ok(!text.includes(verboten), `"${verboten}" darf nicht auftauchen`);
    }
    assert.equal([...text.matchAll(/<script\b/g)].length, 2, 'nur die zwei eigenen Skript-Tags');
    assert.ok(text.includes('<html lang="de">'));
    for (const [name, wert] of [['Version', 'unbekannt'], ['Fassung', 'unbekannt'], ['Zeitpunkt', 'unbekannt'], ['Modell', 'unbekannt'], ['Firmware', 'unbekannt']]) {
      assert.ok(text.includes(zeile(name, wert)), name);
    }
    assert.ok(text.includes(zeile('Jailbreak-Einstiege', 'keine angegeben')));
    for (const weg of ['Bau', 'Laufwerks-Kopplung', 'Speicher', 'ShadowMount', 'Einträge je Bereich', 'Gefundene Einträge']) {
      assert.ok(!text.includes(`<th scope="row">${weg}</th>`), `${weg} sollte weggelassen sein`);
    }
    assert.ok(text.includes(zeile('', 'keine Fehlerdetails im Link')));
    assert.deepEqual(Object.keys(versteckteFelder(text)).sort(), ['fid', 'jb', 'l']);
  });

  it('e mit Müll: ungültige Einzelfehler werden verworfen (NEU 1.0.10: bis zu 16 bleiben)', async () => {
    const e = [
      'sony.ps4.i.0x80990001', // gültig
      'sony.ps4.i.0x8099000G', // kein Hex
      'sony.ps4.i.0X80990001', // großes X
      'x.y.z.w', // unbekannte Liste
      'sony.ps4.i', // zu kurz
      'sony.ps4.i.0x80990001.mehr', // zu lang
      'constructor.ps4.i.-', // kein Eintrag der festen Liste (auch nicht über Prototyp)
      'datei.rest.m2.EACCES', // gültig
      'lesen.sonst.usb.-', // gültig, ohne Code
      'selbst.jb.ext.-12', // gültig
      'med.med.i.E1', // E + nur 1 Zeichen → ungültig
      'appinfo.app.ext.123456', // gültig
      'sm.ss.m2.1234567', // 7 Ziffern → ungültig
      'ss.tr.i.ENOENT', // gültig (6.)
      'sonst.tool.i.0', // gültig (7.)
      'sony.rest4.i.g-appdb*12', // NEU 1.0.10: gültig, Grund-Kürzel mit Anzahl (8.)
      'sony.ps4.i.g-Gross', // Großbuchstaben im Grund → ungültig
      'sony.ps4.i.0x80990001*0', // Anzahl 0 → ungültig
      'sony.ps4.i.0x80990001*2*3', // zwei Sterne → ungültig
    ].join('~');
    const { text } = await hole(neueUmgebung(), '/r?e=' + encodeURIComponent(e));
    assert.equal(versteckteFelder(text).e, 'sony.ps4.i.0x80990001~datei.rest.m2.EACCES~lesen.sonst.usb.-~selbst.jb.ext.-12~appinfo.app.ext.123456~ss.tr.i.ENOENT~sonst.tool.i.0~sony.rest4.i.g-appdb*12');
    assert.ok(text.includes(zeile('3.', 'Nachschauen · Sonstiges · USB-Laufwerk · ohne Code')));
    assert.ok(text.includes(zeile('5.', 'Zusatzinhalt-Reparatur · App · erweiterter Speicher · 123456')));
    assert.ok(text.includes(zeile('8.', 'Sony-Deinstallation · Reste eines PS4-Spiels · intern · nicht im PS5-Menü, steht aber in Sonys App-Datenbank – zur Sicherheit nichts gelöscht · 12×')));
    assert.ok(!text.includes('<th scope="row">9.</th>'));
  });

  it('NEU 1.0.10: höchstens 16 Fehler, nicht lesbare Ordner nach Bereich und Grund', async () => {
    const e = Array.from({ length: 20 }, (_, i) => `sony.ps4.i.0x8099${String(i).padStart(4, '0')}*${i + 1}`).join('~');
    const uz = 'app4.EACCES*280~data.EACCES*4~data.tief*3~m2.lesen*1~kaputt.EACCES*1~app4./etc*1~app4.EACCES*0';
    const { text } = await hole(neueUmgebung(), '/r?e=' + encodeURIComponent(e) + '&uz=' + encodeURIComponent(uz));
    const f = versteckteFelder(text);
    assert.equal(f.e.split('~').length, 16);
    assert.equal(f.uz, 'app4.EACCES*280~data.EACCES*4~data.tief*3~m2.lesen*1');
    assert.ok(text.includes('<h2>Nicht geprüfte Ordner (Bereich · Grund)</h2>'));
    assert.ok(text.includes(zeile('1.', 'App-Ordner PS4-Spiel · kein Zugriff (gehört vermutlich einem anderen Programm) · 280×')));
    assert.ok(text.includes(zeile('3.', 'Homebrew-Daten · zu tief verschachtelt · 3×')));
    assert.ok(!text.includes('/etc'));
  });

  it('Grenzfälle: Kleinbuchstaben, zu lang, falsches Datum, außerhalb des Bereichs → unbekannt/weg', async () => {
    const felder = {
      v: '1.0.700', b: 'R', bd: '2613031946', s: '3', m: 'cfi-7021', fw: '12.0', l: 'EN', dd: '100', jb: 'Y2JB',
      sp: '1101', sm: '-1', a: '1.2.3.4.5.6', n: '0100001', g: '100000', f: ' 1', p: '', ok: 'true', mb: '100001', t: '12.5',
    };
    const { text } = await hole(neueUmgebung(), '/r?' + new URLSearchParams(felder));
    assert.ok(text.includes('<html lang="de">'));
    assert.deepEqual(versteckteFelder(text), { l: 'de', jb: '', g: '100000', fid: versteckteFelder(text).fid });
    assert.ok(!text.includes('<th scope="row">Bau</th>'));
    // bd: 13. Monat, 32. Tag, 24 Uhr, 60. Minute sind ungültig
    for (const bd of ['2600031946', '2611321946', '2611032446', '2611031960']) {
      const r = await hole(neueUmgebung(), '/r?bd=' + bd);
      assert.ok(!r.text.includes('<th scope="row">Bau</th>'), bd);
    }
    const leer = await hole(neueUmgebung(), '/r?m=');
    assert.ok(leer.text.includes(zeile('Modell', 'unbekannt')));
  });

  it('Text mit HTML-Sonderzeichen wird beim erneuten Anzeigen maskiert', async () => {
    const env = neueUmgebung({ TURNSTILE_SECRET: TEST_SECRET_FALSCH });
    const { text } = await sende(env, { wertung: 'gut', text: `<a href="x" onclick='y'>&</a>` });
    assert.ok(text.includes('&lt;a href=&quot;x&quot; onclick=&#39;y&#39;&gt;&amp;&lt;/a&gt;</textarea>'));
    assert.ok(!text.includes("onclick='y'"));
  });
});

describe('POST /senden – Spamschutz (Turnstile)', () => {
  it('ohne Turnstile-Token: abgelehnt, nichts gespeichert, Cloudflare nicht gefragt', async () => {
    const env = neueUmgebung();
    const { status, text } = await sende(env, { wertung: 'gut', 'cf-turnstile-response': undefined });
    assert.equal(status, 400);
    assert.ok(text.includes('Die Spamschutz-Prüfung fehlt.'));
    assert.equal(env.DB.alleZeilen().length, 0);
    assert.equal(netz.turnstile.length, 0);
  });

  it('zu langes Token (> 2048 Zeichen): abgelehnt', async () => {
    const env = neueUmgebung();
    const { status } = await sende(env, { wertung: 'gut', 'cf-turnstile-response': 'x'.repeat(2049) });
    assert.equal(status, 400);
    assert.equal(env.DB.alleZeilen().length, 0);
  });

  it('ungültiges Token (Test-Secret „schlägt immer fehl“): abgelehnt, Eingaben bleiben erhalten', async () => {
    const env = neueUmgebung({ TURNSTILE_SECRET: TEST_SECRET_FALSCH });
    const { status, text } = await sende(env, { text: 'Mein Text <b>bleibt</b>', wertung: 'problem' });
    assert.equal(status, 403);
    assert.ok(text.includes('Die Spamschutz-Prüfung hat nicht geklappt.'));
    assert.equal(env.DB.alleZeilen().length, 0);
    assert.equal(netz.turnstile.length, 1);
    assert.ok(text.includes('Mein Text &lt;b&gt;bleibt&lt;/b&gt;</textarea>'));
    assert.ok(text.includes('value="problem" checked'));
  });

  it('echtes (Nicht-Dummy-)Token mit Test-Secret: abgelehnt', async () => {
    const env = neueUmgebung();
    const { status } = await sende(env, { wertung: 'gut', 'cf-turnstile-response': '0.echtes-token-vom-handy' });
    assert.equal(status, 403);
    assert.equal(env.DB.alleZeilen().length, 0);
  });

  it('schon benutztes/abgelaufenes Token („timeout-or-duplicate“): abgelehnt', async () => {
    const env = neueUmgebung({ TURNSTILE_SECRET: TEST_SECRET_DOPPELT });
    const { status, text } = await sende(env, { wertung: 'gut' });
    assert.equal(status, 403);
    assert.ok(text.includes('abgelaufen oder wurde schon benutzt'));
    assert.equal(env.DB.alleZeilen().length, 0);
  });

  it('falscher Secret-Key (Einrichtungsfehler): 503', async () => {
    const env = neueUmgebung({ TURNSTILE_SECRET: 'falscher-schluessel' });
    const { status, text } = await sende(env, { wertung: 'gut' });
    assert.equal(status, 503);
    assert.ok(text.includes('noch nicht fertig eingerichtet'));
    assert.equal(env.DB.alleZeilen().length, 0);
  });

  it('Cloudflare nicht erreichbar: 503, nichts gespeichert', async () => {
    netz = netzAttrappe({ turnstileWeg: true });
    globalThis.fetch = netz.fetchErsatz;
    const env = neueUmgebung();
    const { status, text } = await sende(env, { wertung: 'gut' });
    assert.equal(status, 503);
    assert.ok(text.includes('gerade nicht erreichbar'));
    assert.equal(env.DB.alleZeilen().length, 0);
  });
});

describe('POST /senden – Speichern mit Test-Schlüssel', () => {
  it('echter Link: speichert genau die geprüften Werte, KEINE IP, keinen User-Agent, kein Land, keine Cookies', async () => {
    const env = neueUmgebung();
    const konsole = [];
    const alt = {};
    for (const art of ['log', 'info', 'warn', 'error', 'debug']) {
      alt[art] = console[art];
      console[art] = (...x) => konsole.push([art, ...x]);
    }
    let ergebnis;
    try {
      ergebnis = await seiteUndSenden(env, ECHTER_LINK, {
        wertung: 'problem',
        text: 'Spiel blieb hängen.',
        kopf: {
          'CF-Connecting-IP': '203.0.113.77',
          'CF-Connecting-IPv6': '2001:db8::77',
          'X-Forwarded-For': '203.0.113.77, 198.51.100.9',
          'X-Real-IP': '203.0.113.77',
          'True-Client-IP': '203.0.113.77',
          'CF-IPCountry': 'DE',
          'User-Agent': 'Testhandy/9.9 (GeheimerBrowser)',
          Cookie: 'sitzung=geheim123',
        },
      });
    } finally {
      for (const art of Object.keys(alt)) console[art] = alt[art];
    }
    const { status, text, antwort } = ergebnis;
    assert.equal(status, 200);
    pruefeSicherheitsHeader(antwort);
    assert.ok(text.includes('Danke! Deine Rückmeldung ist angekommen.'));
    assert.ok(text.includes('Deine Meldungs-Nummer: 1'));

    const zeilen = env.DB.alleZeilen();
    assert.equal(zeilen.length, 1);
    const { zeit, formular_id, ...rest } = zeilen[0];
    assert.match(zeit, /^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}Z$/);
    assert.match(formular_id, /^[A-Za-z0-9_-]{22}$/);
    assert.deepEqual(rest, { id: 1, wertung: 'problem', text: 'Spiel blieb hängen.', ...ERWARTETE_ZEILE });

    // Tabelle hat genau die vorgesehenen Spalten – keine für IP, Browser, Land.
    assert.deepEqual(env.DB.spalten(), [
      'id', 'zeit', 'wertung', 'text', 'v', 'b', 'bd', 's', 'm', 'fw', 'l', 'dd', 'jb', 'sp', 'sm', 'a',
      'n', 'g', 'f', 'p', 'ps', 'u', 'sb', 'mb', 't', 'ab', 'ok', 'fehler', 'fehler2', 'uz', 'db', 'hb', 'ek', 'protokoll', 'protokoll2', 'formular_id',   // NEU 1.0.10: fehler2, uz, db, hb, ek, protokoll
      'art', 'quelle',   // NEU 1.1: Art der Bereinigung, direkt gesendet aus der App bzw. dem Browser
      'gr', 'hg',        // NEU 1.3: Grund bei 👎, Programme im Hintergrund
      'bt',              // NEU 1.4: Bedienung (App, ELF-Oberfläche, Browser)
      'gl', 'sl',        // NEU 1.4: Sprachkürzel des Geräts und der PS5 (ohne Land)
      'einordnung',      // 29.11.2026: Vermerk des Entwicklers (nur von Hand gesetzt)
    ]);

    // Nirgends in der ganzen Datenbank taucht IP, Browser, Land oder Cookie auf.
    const alles = JSON.stringify(env.DB.komplettAbzug());
    for (const verboten of ['203.0.113.77', '198.51.100.9', '2001:db8::77', 'Testhandy', 'GeheimerBrowser', 'geheim123', '"DE"']) {
      assert.ok(!alles.includes(verboten), `"${verboten}" darf nicht in der DB stehen`);
    }

    // An Cloudflare geht nur secret + response, keine IP (remoteip).
    assert.equal(netz.turnstile.length, 1);
    assert.equal(netz.turnstile[0].url, SITEVERIFY);
    assert.equal(netz.turnstile[0].methode, 'POST');
    assert.deepEqual(Object.keys(netz.turnstile[0].felder).sort(), ['response', 'secret']);
    assert.ok(!netz.turnstile[0].koerper.includes('203.0.113.77'));

    // Nichts geloggt.
    assert.deepEqual(konsole, []);
  });

  it('prüft die Daten serverseitig erneut (manipuliertes Formular)', async () => {
    const env = neueUmgebung();
    const { status } = await sende(env, {
      v: '1.0.7.1', b: 'x', bd: '99', s: '9', m: '<script>alert(1)</script>', fw: '12.0', l: 'fr', dd: '-2',
      jb: 'evil,lua', sp: '2', sm: '4', a: '1.2', n: '100001', g: '-1', f: 'abc', p: '5', ok: '2',
      e: 'sony.ps4.i.0x80990001~boese.ps4.i.-', wertung: 'gut',
    });
    assert.equal(status, 200);
    const [z] = env.DB.alleZeilen();
    assert.deepEqual(
      { v: z.v, b: z.b, bd: z.bd, s: z.s, m: z.m, fw: z.fw, l: z.l, dd: z.dd, jb: z.jb, sp: z.sp, sm: z.sm, a: z.a, n: z.n, g: z.g, f: z.f, p: z.p, ok: z.ok },
      { v: null, b: null, bd: null, s: null, m: null, fw: null, l: 'de', dd: null, jb: 'lua', sp: null, sm: null, a: null, n: null, g: null, f: null, p: 5, ok: null }
    );
    assert.equal(z.fehler, '[{"schritt":"sony","art":"ps4","ort":"i","code":"0x80990001"}]');
  });

  it('ohne Parameter (nur Adresse eingetippt): wird ohne Gerätedaten gespeichert', async () => {
    const env = neueUmgebung();
    const { status } = await seiteUndSenden(env, '/r', { wertung: 'gut', text: 'Alles gut' });
    assert.equal(status, 200);
    const [z] = env.DB.alleZeilen();
    assert.equal(z.wertung, 'gut');
    assert.equal(z.l, 'de');
    for (const name of ['v', 'b', 'bd', 's', 'm', 'fw', 'dd', 'jb', 'sp', 'sm', 'a', 'n', 'g', 'f', 'p', 'ps', 'u', 'sb', 'mb', 't', 'ab', 'ok', 'fehler']) {
      assert.equal(z[name], null, name);
    }
  });

  it('ohne oder mit falscher Wertung: abgelehnt, Turnstile-Token wird nicht verbraucht', async () => {
    const env = neueUmgebung();
    const ohne = await sende(env, { wertung: undefined });
    assert.equal(ohne.status, 400);
    assert.ok(ohne.text.includes('Bitte wähle 👍 oder 👎 aus.'));
    const falsch = await sende(env, { wertung: 'super' });
    assert.equal(falsch.status, 400);
    assert.equal(env.DB.alleZeilen().length, 0);
    assert.equal(netz.turnstile.length, 0);
  });

  it('englische Dankeseite bei l=en', async () => {
    const env = neueUmgebung();
    const { text } = await sende(env, { l: 'en', wertung: 'gut' });
    assert.ok(text.includes('Thank you! Your feedback has arrived.'));
    assert.ok(text.includes('<html lang="en">'));
  });

  it('falscher Content-Type (JSON) und zu großer Inhalt werden abgelehnt', async () => {
    const env = neueUmgebung();
    const json = await hole(env, '/senden', { method: 'POST', headers: { 'content-type': 'application/json' }, body: '{"wertung":"gut"}' });
    assert.equal(json.status, 400);
    const gross = await sende(env, { wertung: 'gut', text: 'x'.repeat(1400000) });   // F-080: Grenze 1,25 MB (Protokoll bis 400.000 Zeichen)
    assert.equal(gross.status, 413);
    assert.equal(env.DB.alleZeilen().length, 0);
  });
});

describe('POST /senden – doppeltes Absenden', () => {
  it('dasselbe Formular zweimal (Neu laden / Zurück + Senden): nur 1 Meldung, beide Male „Danke“ mit gleicher Nummer', async () => {
    const env = neueUmgebung();
    const seite = await hole(env, ECHTER_LINK);
    const felder = { ...versteckteFelder(seite.text), wertung: 'gut', text: 'eins' };
    const a = await sende(env, felder);
    const b = await sende(env, { ...felder, text: 'zwei' });
    assert.equal(a.status, 200);
    assert.equal(b.status, 200);
    assert.ok(a.text.includes('Deine Meldungs-Nummer: 1'));
    assert.ok(b.text.includes('Deine Meldungs-Nummer: 1'));
    assert.equal(env.DB.alleZeilen().length, 1);
    assert.equal(env.DB.alleZeilen()[0].text, 'eins');
    assert.equal(netz.turnstile.length, 1, 'beim zweiten Mal wird Turnstile gar nicht mehr gefragt');
  });

  it('gleichzeitig doppelt (Doppel-Tippen): nur 1 Meldung, keine Einzel-Benachrichtigung', async () => {
    const env = neueUmgebung({ HA_WEBHOOK_URL: WEBHOOK });
    const felder = { fid: 'gleichzeitigAbgesendet', wertung: 'problem' };
    const [a, b] = await Promise.all([sende(env, felder), sende(env, felder)]);
    assert.equal(a.status, 200);
    assert.equal(b.status, 200);
    assert.equal(env.DB.alleZeilen().length, 1);
    assert.equal(netz.webhookAufrufe.length, 0, 'Benachrichtigung nur noch abends gesammelt (tagesmeldung)');
  });

  it('zweites Formular (neu geladene Seite) ergibt eine zweite Meldung', async () => {
    const env = neueUmgebung();
    await seiteUndSenden(env, ECHTER_LINK, { wertung: 'gut' });
    await seiteUndSenden(env, ECHTER_LINK, { wertung: 'gut' });
    assert.equal(env.DB.alleZeilen().length, 2);
  });

  it('fehlende oder ungültige Formular-Nummer: nichts gespeichert, Seite mit neuer Nummer erneut gezeigt', async () => {
    const env = neueUmgebung();
    for (const fid of [undefined, '', 'kurz', 'x'.repeat(23), 'ungültig/ungültig/ung']) {
      const r = await sende(env, { fid, wertung: 'gut', text: 'bleibt' });
      assert.equal(r.status, 400, String(fid));
      assert.ok(r.text.includes('Bitte nochmal auf „Senden“ tippen.'));
      assert.match(versteckteFelder(r.text).fid, /^[A-Za-z0-9_-]{22}$/);
      assert.ok(r.text.includes('>bleibt</textarea>'));
    }
    assert.equal(env.DB.alleZeilen().length, 0);
    assert.equal(netz.turnstile.length, 0);
  });

  it('Seite verhindert Doppel-Tippen auch im Browser (Knopf wird gesperrt)', async () => {
    const { text } = await hole(neueUmgebung(), ECHTER_LINK);
    assert.ok(text.includes('if (gesendet) { e.preventDefault(); return; }'));
    assert.ok(text.includes('knopf.disabled = true;'));
  });
});

describe('POST /senden – Textlänge', () => {
  it('501 Zeichen: abgelehnt, nichts gespeichert, Turnstile nicht gefragt', async () => {
    const env = neueUmgebung();
    const { status, text } = await sende(env, { wertung: 'gut', text: 'a'.repeat(501) });
    assert.equal(status, 400);
    assert.ok(text.includes('Der Text ist zu lang.'));
    assert.equal(env.DB.alleZeilen().length, 0);
    assert.equal(netz.turnstile.length, 0);
  });

  it('genau 500 Zeichen: gespeichert', async () => {
    const env = neueUmgebung();
    const { status } = await sende(env, { wertung: 'gut', text: 'a'.repeat(500) });
    assert.equal(status, 200);
    assert.equal(env.DB.alleZeilen()[0].text.length, 500);
  });

  it('Zeilenumbruch zählt wie im Textfeld als 1 Zeichen (Browser senden \\r\\n)', async () => {
    const env = neueUmgebung();
    const { status } = await sende(env, { wertung: 'gut', text: 'a'.repeat(498) + '\r\n' + 'b' });
    assert.equal(status, 200);
    const t = env.DB.alleZeilen()[0].text;
    assert.equal(t.length, 500);
    assert.ok(!t.includes('\r'));
  });

  it('Emojis werden wie im Textfeld gezählt (250 × 😀 = 500)', async () => {
    const env = neueUmgebung();
    assert.equal((await sende(env, { wertung: 'gut', text: '😀'.repeat(250) })).status, 200);
    assert.equal((await sende(env, { wertung: 'gut', text: '😀'.repeat(251) })).status, 400);
    assert.equal(env.DB.alleZeilen().length, 1);
  });

  it('Steuer- und Richtungszeichen werden entfernt, leerer Text wird als NULL gespeichert', async () => {
    const env = neueUmgebung();
    await sende(env, { wertung: 'gut', text: '  a\u0000b\u0007c\u001b‮d⁦\n  ' });
    await sende(env, { wertung: 'gut', text: '   ' });
    const [z1, z2] = env.DB.alleZeilen();
    assert.equal(z1.text, 'abcd');
    assert.equal(z2.text, null);
  });
});

describe('POST /senden – Freitext schwärzen', () => {
  const FAELLE = [
    // [Eingabe, gespeichert]
    ['Meine IP ist 192.168.178.20.', 'Meine IP ist [entfernt].'],
    ['Router 10.0.0.1:8080 und 8.8.8.8', 'Router [entfernt]:8080 und [entfernt]'],
    ['IPv6 2001:db8::1 und fe80::1ff:fe23:4567:890a%eth0 ok', 'IPv6 [entfernt] und [entfernt] ok'],
    ['voll 2001:0db8:85a3:0000:0000:8a2e:0370:7334 und ::ffff:192.0.2.1', 'voll [entfernt] und [entfernt]'],
    ['Mail an max.mustermann+ps5@example.de bitte', 'Mail an [entfernt] bitte'],
    ['jürgen@müller-beispiel.de', '[entfernt]'],
    ['MAC AA:BB:CC:DD:EE:FF oder aa-bb-cc-dd-ee-0f oder aabb.ccdd.eeff', 'MAC [entfernt] oder [entfernt] oder [entfernt]'],
    ['Seriennummer 123456789 und 12345678901234', 'Seriennummer [entfernt] und [entfernt]'],
    ['Ruf an: +49 176 12345678 oder 0176 1234 5678 oder 089/1234567', 'Ruf an: [entfernt] oder [entfernt] oder [entfernt]'],
    // Das hier muss stehen bleiben (nützlich für die Fehlersuche):
    [
      'Version 1.0.7 auf FW 12.00, CFI-7021, Code 0x80990001, EACCES, 12345678, um 12:30:45 am 03.11.2026, 118 Einträge, -2147',
      'Version 1.0.7 auf FW 12.00, CFI-7021, Code 0x80990001, EACCES, 12345678, um 12:30:45 am 03.11.2026, 118 Einträge, -2147',
    ],
    ['0 Fehler, 3 Spiele, 0x8 ok', '0 Fehler, 3 Spiele, 0x8 ok'],
  ];

  for (const [ein, aus] of FAELLE) {
    it(`„${ein.slice(0, 50)}“`, async () => {
      const env = neueUmgebung();
      const { status } = await sende(env, { wertung: 'problem', text: ein });
      assert.equal(status, 200);
      assert.equal(env.DB.alleZeilen()[0].text, aus);
    });
  }

  it('nach dem Schwärzen höchstens 500 Zeichen, keine IP übrig', async () => {
    const env = neueUmgebung();
    const text = '1.1.1.1 '.repeat(62) + '1.1.1'; // 501 Zeichen, unten auf 500 gekürzt; geschwärzt wären es über 600
    assert.equal((await sende(env, { wertung: 'gut', text: text.slice(0, 500) })).status, 200);
    const t = env.DB.alleZeilen()[0].text;
    assert.ok(t.length <= 500);
    assert.ok(!/1\.1\.1\.1/.test(t));
    assert.ok(t.startsWith('[entfernt] [entfernt]'));
  });
});

describe('Benachrichtigung an Home Assistant (13.12.2026: nur 👎, einmal am Tag um 20 Uhr Berliner Zeit)', () => {
  const ABEND = new Date('2026-12-14T19:07:00Z'); // 20:07 Berlin (Winterzeit)
  const zeitSetzen = (env, id, iso) => env.DB.db.prepare('UPDATE meldungen SET zeit = ? WHERE id = ?').run(iso, id);
  const alleAm = (env, iso) => env.DB.db.prepare('UPDATE meldungen SET zeit = ?').run(iso);

  it('nach dem Speichern keine Einzelmeldung mehr (👍 und 👎)', async () => {
    const env = neueUmgebung({ HA_WEBHOOK_URL: WEBHOOK });
    await sende(env, { wertung: 'gut' });
    await sende(env, { wertung: 'problem' });
    assert.equal(env.DB.alleZeilen().length, 2);
    assert.equal(netz.webhookAufrufe.length, 0);
  });

  it('um 20 Uhr: eine Meldung mit allen 👎 seit gestern 20 Uhr – ohne 👍, Test-Fassung und „kein Fehler“; nichts doppelt', async () => {
    const env = neueUmgebung({ HA_WEBHOOK_URL: WEBHOOK });
    await sende(env, { wertung: 'problem', b: 'r', m: 'CFI-7021', fw: '12.00', v: '1.0.7', text: 'Hängt beim\nLöschen' }); // 1
    await sende(env, { wertung: 'gut', b: 'r' }); // 2
    await sende(env, { wertung: 'problem', b: 't' }); // 3 Test-Fassung
    await sende(env, { wertung: 'problem', b: 'r' }); // 4 als „kein Fehler“ eingeordnet
    await sende(env, { wertung: 'problem', b: 'r' }); // 5 älter als gestern 20 Uhr
    for (const id of [1, 2, 3, 4]) zeitSetzen(env, id, '2026-12-14T08:00:00Z');
    zeitSetzen(env, 5, '2026-12-13T10:00:00Z');
    env.DB.db.prepare("UPDATE meldungen SET einordnung = 'kein_fehler|Hinweis nicht gelesen' WHERE id = 4").run();
    await tagesmeldung(env, ABEND);
    assert.equal(netz.webhookAufrufe.length, 1);
    const w = netz.webhookAufrufe[0];
    assert.equal(w.url, WEBHOOK);
    assert.equal(w.methode, 'POST');
    assert.equal(w.kopf['content-type'], 'application/json');
    assert.deepEqual(w.json, {
      titel: 'PS5 Cleanup: 1 × 👎 seit gestern 20 Uhr',
      text: '#1 CFI-7021 · FW 12.00 · 1.0.7 „Hängt beim Löschen“',
      link: 'https://feedback.ps5cleanup.workers.dev/uebersicht',
    });
    await tagesmeldung(env, new Date(ABEND.getTime() + 20 * 60000)); // gleiche Stunde nochmal
    assert.equal(netz.webhookAufrufe.length, 1, 'nichts doppelt');
    await sende(env, { wertung: 'problem', b: 'r' }); // 6
    zeitSetzen(env, 6, '2026-12-15T09:00:00Z');
    await sende(env, { wertung: 'problem', b: 'r', v: '1.9.2', bd: '2612300826' }); // 7 fremde Fassung: meldet nichts (30.12.2026)
    zeitSetzen(env, 7, '2026-12-15T09:30:00Z');
    assert.equal(env.DB.alleZeilen().length, 7, 'angenommen und gespeichert wird sie');
    await tagesmeldung(env, new Date('2026-12-15T19:07:00Z'));
    assert.equal(netz.webhookAufrufe.length, 2);
    assert.match(netz.webhookAufrufe[1].json.titel, /: 1 × 👎/);
    assert.match(netz.webhookAufrufe[1].json.text, /^#6 /, 'nur was seit der letzten Meldung kam');
  });

  it('zu anderen Stunden nichts; Sommerzeit (18:07 UTC = 20:07 Berlin); nur 👍 → keine Meldung', async () => {
    const env = neueUmgebung({ HA_WEBHOOK_URL: WEBHOOK });
    await sende(env, { wertung: 'problem', b: 'r' });
    alleAm(env, '2026-07-14T09:00:00Z');
    await tagesmeldung(env, new Date('2026-07-14T19:07:00Z')); // 21:07 Berlin
    await tagesmeldung(env, new Date('2026-07-14T17:07:00Z')); // 19:07 Berlin
    assert.equal(netz.webhookAufrufe.length, 0);
    await tagesmeldung(env, new Date('2026-07-14T18:07:00Z'));
    assert.equal(netz.webhookAufrufe.length, 1);
    const env2 = neueUmgebung({ HA_WEBHOOK_URL: WEBHOOK });
    await sende(env2, { wertung: 'gut', b: 'r' });
    alleAm(env2, '2026-12-14T08:00:00Z');
    await tagesmeldung(env2, ABEND);
    assert.equal(netz.webhookAufrufe.length, 1, 'nur 👍 → keine Meldung');
  });

  it('mehr als 5 👎: die ersten 5 einzeln, der Rest als Anzahl; Freitext geschwärzt und gekürzt', async () => {
    const env = neueUmgebung({ HA_WEBHOOK_URL: WEBHOOK });
    await sende(env, { wertung: 'problem', b: 'r', text: 'schreib mir: a@b.de, IP 192.168.0.5 ' + 'x'.repeat(200) });
    for (let i = 0; i < 6; i++) await sende(env, { wertung: 'problem', b: 'r' });
    alleAm(env, '2026-12-14T08:00:00Z');
    await tagesmeldung(env, ABEND);
    const m = netz.webhookAufrufe[0].json;
    assert.equal(m.titel, 'PS5 Cleanup: 7 × 👎 seit gestern 20 Uhr');
    assert.ok(!m.text.includes('a@b.de') && !m.text.includes('192.168.0.5') && m.text.includes('[entfernt]'));
    assert.ok(m.text.endsWith(' | und 2 weitere'));
    assert.ok(m.text.split(' | ')[0].length < 140, 'Freitext auf 80 Zeichen gekürzt');
  });

  it('ohne HA_WEBHOOK_URL (oder nicht https) oder ohne Datenbank: nichts, kein Fehler', async () => {
    for (const ziel of [undefined, '', 'http://192.168.0.10:8123/api/webhook/x', 'kein-link']) {
      const env = neueUmgebung({ HA_WEBHOOK_URL: ziel });
      await sende(env, { wertung: 'problem', b: 'r' });
      alleAm(env, '2026-12-14T08:00:00Z');
      await tagesmeldung(env, ABEND);
    }
    await tagesmeldung({ HA_WEBHOOK_URL: WEBHOOK }, ABEND);
    assert.equal(netz.webhookAufrufe.length, 0);
  });

  it('Prüfung 676: 👎 der letzten 2 Minuten kommen erst morgen; gescheiterter Webhook → dieselben 👎 morgen nochmal', async () => {
    const env = neueUmgebung({ HA_WEBHOOK_URL: WEBHOOK });
    await sende(env, { wertung: 'problem', b: 'r' }); // 1 am Vormittag
    await sende(env, { wertung: 'problem', b: 'r' }); // 2 eine Minute vor dem Lauf
    zeitSetzen(env, 1, '2026-12-14T08:00:00Z');
    zeitSetzen(env, 2, '2026-12-14T19:06:00Z');
    await tagesmeldung(env, ABEND);
    assert.equal(netz.webhookAufrufe.length, 1);
    assert.match(netz.webhookAufrufe[0].json.titel, /: 1 × /);
    await tagesmeldung(env, new Date('2026-12-15T19:07:00Z'));
    assert.equal(netz.webhookAufrufe.length, 2);
    assert.match(netz.webhookAufrufe[1].json.text, /^#2 /, 'die 👎 von 20:06 kommt am nächsten Abend');
    netz = netzAttrappe({ webhook: 'fehler500' });
    globalThis.fetch = netz.fetchErsatz;
    const env2 = neueUmgebung({ HA_WEBHOOK_URL: WEBHOOK });
    await sende(env2, { wertung: 'problem', b: 'r' });
    alleAm(env2, '2026-12-14T08:00:00Z');
    await tagesmeldung(env2, ABEND);
    netz = netzAttrappe();
    globalThis.fetch = netz.fetchErsatz;
    await tagesmeldung(env2, new Date('2026-12-15T19:07:00Z'));
    assert.equal(netz.webhookAufrufe.length, 1);
    assert.match(netz.webhookAufrufe[0].json.text, /^#1 /, 'nach dem Fehler am nächsten Abend nachgeholt');
  });

  it('Webhook-Fehler (500, kein Netz) und kaputte Datenbank: kein Fehler nach außen', async () => {
    for (const art of ['fehler500', 'netzweg']) {
      netz = netzAttrappe({ webhook: art });
      globalThis.fetch = netz.fetchErsatz;
      const env = neueUmgebung({ HA_WEBHOOK_URL: WEBHOOK });
      await sende(env, { wertung: 'problem', b: 'r' });
      alleAm(env, '2026-12-14T08:00:00Z');
      await tagesmeldung(env, ABEND);
      assert.equal(netz.webhookAufrufe.length, 1, art);
    }
    const env = neueUmgebung({ HA_WEBHOOK_URL: WEBHOOK });
    env.DB.kaputt = true;
    await tagesmeldung(env, ABEND);
  });
});

describe('GET /uebersicht – Passwortschutz und Inhalt', () => {
  it('ohne Anmeldung: 401 mit eigener Anmeldeseite, ohne Browser-Abfrage (NEU 09.12.2026)', async () => {
    const { status, antwort, text } = await hole(neueUmgebung(), '/uebersicht');
    assert.equal(status, 401);
    assert.equal(antwort.headers.get('www-authenticate'), null);
    assert.ok(text.includes('name="passwort"') && text.includes('action="/anmelden"'));
    assert.ok(text.includes('<input type="hidden" name="ziel" value="/uebersicht">'));
    assert.ok(!text.includes('id="kpis"'));
    assert.match(antwort.headers.get('content-security-policy'), /img-src data:/);
    assert.ok(!/<script/i.test(text), 'Anmeldeseite ohne Skript');
    pruefeSicherheitsHeader(antwort);
    const p = await hole(neueUmgebung(), '/protokoll?id=12');
    assert.ok(p.text.includes('name="ziel" value="/protokoll?id=12"'), 'zurück zum Protokoll');
  });

  it('Anmeldeseite: richtiges Passwort setzt das Cookie (30 Tage), falsches nicht (NEU 09.12.2026)', async () => {
    const env = neueUmgebung();
    const post = (pw, ziel = '/uebersicht') => hole(env, '/anmelden', { method: 'POST', headers: { 'content-type': 'application/x-www-form-urlencoded' }, body: formular({ benutzer: 'x', passwort: pw, ziel }).toString() });
    for (const pw of ['falsch', '', PASSWORT + ' ']) {
      const f = await post(pw);
      assert.equal(f.status, 401);
      assert.equal(f.antwort.headers.get('set-cookie'), null);
      assert.ok(f.text.includes('Das Passwort stimmt nicht.'));
    }
    const r = await post(PASSWORT, '/protokoll?id=7');
    assert.equal(r.status, 303);
    assert.equal(r.antwort.headers.get('location'), '/protokoll?id=7');
    const keks = r.antwort.headers.get('set-cookie');
    assert.match(keks, /^__Host-ps5c_uebersicht=v1\.\d{13}\.[A-Za-z0-9_-]{43}; Max-Age=2592000; Path=\/; Secure; HttpOnly; SameSite=Lax$/);
    // fremde Ziele werden nie übernommen
    for (const ziel of ['//boese.example', 'https://boese.example/', '/uebersicht.json?teil=basis', '/r?x=1', '/protokoll?id=1&x=2']) {
      assert.equal((await post(PASSWORT, ziel)).antwort.headers.get('location'), '/uebersicht', ziel);
    }
    const wert = keks.split(';')[0];
    const mit = (pfad) => hole(env, pfad, { headers: { Cookie: 'a=b; ' + wert } });
    assert.equal((await mit('/uebersicht')).status, 200);
    assert.ok((await mit('/uebersicht')).text.includes('action="/abmelden"'));
    assert.equal((await mit('/uebersicht.json?teil=basis&ab=0')).status, 200);
    assert.equal((await mit('/export.json')).status, 200);
  });

  it('Anmelde-Cookie: verändert, abgelaufen oder nach Passwortwechsel ungültig; Abmelden löscht es (NEU 09.12.2026)', async () => {
    const env = neueUmgebung();
    const r = await hole(env, '/anmelden', { method: 'POST', body: formular({ passwort: PASSWORT }).toString(), headers: { 'content-type': 'application/x-www-form-urlencoded' } });
    const wert = r.antwort.headers.get('set-cookie').split(';')[0];
    const [name, zeichen] = wert.split('=');
    const teile = zeichen.split('.');
    const mit = (z, e = env) => hole(e, '/uebersicht', { headers: { Cookie: `${name}=${z}` } });
    assert.equal((await mit(zeichen)).status, 200);
    const sig = teile[2];
    const anders = sig.slice(0, -1) + (sig.endsWith('A') ? 'B' : 'A');
    assert.equal((await mit(`${teile[0]}.${teile[1]}.${anders}`)).status, 401, 'Unterschrift verändert');
    assert.equal((await mit(`${teile[0]}.${Number(teile[1]) + 1000}.${sig}`)).status, 401, 'Ablauf verändert');
    assert.equal((await mit(zeichen, neueUmgebung({ UEBERSICHT_PASSWORT: 'neues-Passwort-1' }))).status, 401, 'Passwort gewechselt');
    assert.equal((await mit('')).status, 401);
    assert.equal((await hole(env, '/uebersicht', { headers: { Cookie: `x${name}=${zeichen}` } })).status, 401, 'anderer Name');
    const echt = Date.now;
    try {
      Date.now = () => echt() + 31 * 86400000;
      assert.equal((await mit(zeichen)).status, 401, 'abgelaufen');
    } finally {
      Date.now = echt;
    }
    const ab = await hole(env, '/abmelden', { method: 'POST' });
    assert.equal(ab.status, 303);
    assert.match(ab.antwort.headers.get('set-cookie'), /^__Host-ps5c_uebersicht=; Max-Age=0;/);
    assert.equal((await hole(env, '/abmelden')).status, 404, 'Abmelden nur per POST');
  });

  it('falsches Passwort: 401', async () => {
    const env = neueUmgebung();
    for (const pw of ['falsch', PASSWORT + 'x', PASSWORT.slice(0, -1), '', PASSWORT.toUpperCase()]) {
      assert.equal((await hole(env, '/uebersicht', auth(pw))).status, 401, `Passwort "${pw}"`);
    }
    assert.equal((await hole(env, '/uebersicht', { headers: { Authorization: 'Basic %%%' } })).status, 401);
    assert.equal((await hole(env, '/uebersicht', { headers: { Authorization: 'Bearer ' + PASSWORT } })).status, 401);
    assert.equal((await hole(env, '/uebersicht', { headers: { Authorization: 'Basic ' + btoa(PASSWORT) } })).status, 401);
  });

  it('richtiges Passwort (Benutzername egal): 200', async () => {
    const env = neueUmgebung();
    for (const benutzer of ['admin', 'egal', '']) {
      const { status, text } = await hole(env, '/uebersicht', auth(PASSWORT, benutzer));
      assert.equal(status, 200);
      assert.ok(text.includes('id="kpis"'));
    }
  });

  it('Passwort mit Umlauten funktioniert', async () => {
    const env = neueUmgebung({ UEBERSICHT_PASSWORT: 'Grüße-aus-Bayern' });
    assert.equal((await hole(env, '/uebersicht', auth('Grüße-aus-Bayern'))).status, 200);
  });

  it('ohne gesetztes Passwort immer gesperrt', async () => {
    for (const env of [neueUmgebung({ UEBERSICHT_PASSWORT: undefined }), neueUmgebung({ UEBERSICHT_PASSWORT: '' })]) {
      for (const pw of ['', 'undefined', 'irgendwas']) {
        assert.equal((await hole(env, '/uebersicht', auth(pw))).status, 401);
        assert.equal((await hole(env, '/export.json', auth(pw))).status, 401);
      }
    }
  });

  it('Seite: Sicherheit – Skripte nur mit Nonce, keine on…-Attribute, Daten nur von der eigenen Adresse', async () => {
    const env = neueUmgebung();
    await seiteUndSenden(env, ECHTER_LINK, { wertung: 'problem', text: '<img src=x onerror=alert(1)> & "Hallo"' });
    const { status, antwort, text } = await hole(env, '/uebersicht', auth());
    assert.equal(status, 200);
    pruefeSicherheitsHeader(antwort);
    const csp = antwort.headers.get('content-security-policy');
    const nonce = (csp.match(/script-src 'nonce-([A-Za-z0-9+/=_-]+)'/) || [])[1];
    assert.ok(nonce, 'Nonce in der CSP');
    assert.ok(/connect-src 'self'/.test(csp));
    assert.ok(!/unsafe-inline'[^;]*script|script-src[^;]*unsafe/.test(csp));
    const skripte = [...text.matchAll(/<script\b([^>]*)>/g)];
    assert.equal(skripte.length, 2);
    for (const s of skripte) assert.equal(s[1], ` nonce="${nonce}"`);
    const ohneSkripte = text.replace(/<script\b[\s\S]*?<\/script>/g, '');
    assert.ok(!/\son[a-z]+\s*=/i.test(ohneSkripte), 'keine Inline-Ereignisse');
    assert.ok(text.includes('const KARTEN = {'));
    assert.ok(text.includes('href="/export.json" download'));
    assert.ok(!text.includes('onerror=alert'), 'Nutzertext steckt nicht in der Seite, nur in den Daten');
    // zweiter Aufruf: neue Nonce
    const csp2 = (await hole(env, '/uebersicht', auth())).antwort.headers.get('content-security-policy');
    assert.notEqual(csp2, csp);
  });

  it('/uebersicht.json: Passwort, Prüfung der Angaben, Inhalt', async () => {
    const env = neueUmgebung();
    await seiteUndSenden(env, ECHTER_LINK, { wertung: 'problem', text: 'Hallo <b>' });
    await seiteUndSenden(env, '/r', { wertung: 'gut' });
    assert.equal((await hole(env, '/uebersicht.json?teil=basis&ab=0')).status, 401);
    assert.equal((await hole(env, '/uebersicht.json?teil=basis&ab=0', auth('falsch'))).status, 401);
    for (const q of ['', '?teil=alles&ab=0', '?teil=basis&ab=-1', '?teil=basis&ab=1e3', '?teil=basis&ab=1234567890123']) {
      assert.equal((await hole(env, '/uebersicht.json' + q, auth())).status, 400, q);
    }
    const r = await hole(env, '/uebersicht.json?teil=basis&ab=0', auth());
    assert.equal(r.status, 200);
    assert.match(r.antwort.headers.get('content-type'), /^application\/json/);
    pruefeSicherheitsHeader(r.antwort);
    const d = JSON.parse(r.text);
    assert.equal(d.weiter, false);
    assert.equal(d.bis, 2);
    assert.equal(d.zeilen.length, 2);
    const [a, b] = d.zeilen;
    assert.equal(a.id, 1);
    assert.equal(a.wertung, 'problem');
    assert.equal(a.text, 'Hallo <b>');
    assert.equal(a.m, 'CFI-7021');
    assert.equal(a.fw, '12.00');
    assert.ok(Array.isArray(a.e) && a.e.length === 2);
    assert.equal(a.e[0].code, '0x80990001');
    assert.equal(a.mit_protokoll, 0);
    assert.ok(!('protokoll' in a), 'Protokolle kommen getrennt');
    assert.ok(!('formular_id' in a), 'Formular-Nummer wird nicht ausgeliefert');
    assert.deepEqual(b.e, []);
    const p = JSON.parse((await hole(env, '/uebersicht.json?teil=protokolle&ab=0', auth())).text);
    assert.deepEqual(p, { weiter: false, bis: 0, zeilen: [] });
  });

  it('/uebersicht.json: größtmögliche Protokolle voller Sonderzeichen in einem Stück (Codex-Prüfung 548: früher über 2 MB in einem D1-Wert)', async () => {
    const env = neueUmgebung();
    const einfuegen = env.DB.db.prepare("INSERT INTO meldungen (zeit, wertung, l, formular_id, protokoll, fehler2) VALUES ('2026-11-03T12:00:00Z', 'gut', 'de', ?, ?, ?)");
    const gross = '\\"\n'.repeat(40000);
    for (let i = 0; i < 10; i++) einfuegen.run(String(i).padStart(22, 'g'), gross, null);
    const t = performance.now();
    const r = await hole(env, '/uebersicht.json?teil=protokolle&ab=0', auth());
    const ms = performance.now() - t;
    assert.equal(r.status, 200);
    const d = JSON.parse(r.text);
    assert.equal(d.zeilen.length, 5);
    assert.equal(d.weiter, true);
    assert.ok(d.zeilen.every((z) => z.p === gross));
    assert.ok(r.text.length > 1000000, 'über 1 MB zusammen – geht, weil D1 jedes Protokoll einzeln liefert');
    assert.ok(ms < 50, `${ms.toFixed(1)} ms`);
    const b = JSON.parse((await hole(env, '/uebersicht.json?teil=basis&ab=0', auth())).text);
    assert.deepEqual(b.zeilen[0].e, [], 'ohne Fehler: []');
    assert.equal(b.zeilen[0].mit_protokoll, 1);
  });

  it('/uebersicht.json liefert in Stücken: 205 Meldungen = 200 + 5, 26 Protokolle = 6 Stücke zu höchstens 5', async () => {
    const env = neueUmgebung();
    const einfuegen = env.DB.db.prepare(
      "INSERT INTO meldungen (zeit, wertung, l, formular_id, protokoll) VALUES ('2026-11-03T12:00:00Z', 'gut', 'de', ?, ?)"
    );
    for (let i = 0; i < 205; i++) einfuegen.run(String(i).padStart(22, 'f'), i % 8 === 0 ? 'Protokoll ' + i : null);
    const holen = async (teil, ab) => JSON.parse((await hole(env, `/uebersicht.json?teil=${teil}&ab=${ab}`, auth())).text);
    const s1 = await holen('basis', 0);
    assert.equal(s1.zeilen.length, 200);
    assert.equal(s1.weiter, true);
    assert.equal(s1.bis, 200);
    const s2 = await holen('basis', s1.bis);
    assert.equal(s2.zeilen.length, 5);
    assert.equal(s2.weiter, false);
    assert.equal(s2.zeilen[4].id, 205);
    assert.equal(s1.zeilen.filter((z) => z.mit_protokoll).length + s2.zeilen.filter((z) => z.mit_protokoll).length, 26);
    const ids = [];
    let ab = 0;
    let runden = 0;
    for (;;) {
      const t = await holen('protokolle', ab);
      runden++;
      for (const z of t.zeilen) { ids.push(z.id); assert.equal(z.p, 'Protokoll ' + (z.id - 1)); }
      if (!t.weiter) break;
      ab = t.bis;
    }
    assert.equal(ids.length, 26);
    assert.equal(runden, 6);
    assert.deepEqual(ids, [...ids].sort((x, y) => x - y));
  });
});

describe('GET /export.json', () => {
  it('401 ohne und mit falschem Passwort', async () => {
    const env = neueUmgebung();
    const ohne = await hole(env, '/export.json');
    assert.equal(ohne.status, 401);
    assert.equal(ohne.antwort.headers.get('www-authenticate'), null);   // 09.12.2026: Anmeldeseite statt Browser-Abfrage
    assert.ok(ohne.text.includes('name="ziel" value="/export.json"'));
    assert.ok(!ohne.text.includes('"meldungen"'));
    assert.equal((await hole(env, '/export.json', auth('falsch'))).status, 401);
  });

  it('200 mit richtigem Passwort: alle Meldungen als JSON zum Auswerten', async () => {
    const env = neueUmgebung();
    await seiteUndSenden(env, ECHTER_LINK, { wertung: 'problem', text: 'Text' });
    await seiteUndSenden(env, '/r', { wertung: 'gut' });
    const { status, text, antwort } = await hole(env, '/export.json', auth());
    assert.equal(status, 200);
    assert.match(antwort.headers.get('content-type'), /^application\/json; charset=utf-8/);
    assert.match(antwort.headers.get('content-disposition'), /^attachment; filename="ps5cleanup-rueckmeldungen-\d{4}-\d{2}-\d{2}\.json"$/);
    pruefeSicherheitsHeader(antwort);
    const daten = JSON.parse(text);
    assert.equal(daten.anzahl, 2);
    assert.equal(daten.meldungen.length, 2);
    const { zeit, ...erste } = daten.meldungen[0];
    assert.match(zeit, /^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}Z$/);
    assert.deepEqual(erste, {
      id: 1, wertung: 'problem', text: 'Text', v: '1.0.7', b: 't', bd: '2611031946', s: 2, m: 'CFI-7021', fw: '12.00', l: 'de', dd: 1,
      jb: ['y2jb', 'browser'],
      sp: { m2: true, ext: true, usb: false },
      sm: 1,
      a: { spiele: 12, apps: 30, spielstaende: 5, trophaeen: 8, medien: 40, sonstiges: 20, jailbreak: 3 },
      n: 118, g: 4, f: 1, p: 0, ps: 0, u: 0, sb: 0, mb: 38, t: 12, ab: 0, ok: 0,
      e: [
        { schritt: 'sony', art: 'ps4', ort: 'i', code: '0x80990001' },
        { schritt: 'datei', art: 'rest', ort: 'm2', code: 'EACCES' },
      ],
      uz: null,
      db: null, hb: null, ek: null, hg: null, gr: null, bt: null, gl: null, sl: null,
      protokoll: 0,
      art: null, quelle: null,
    });
    assert.equal(daten.meldungen[1].m, null);
    assert.deepEqual(daten.meldungen[1].e, []);
    assert.ok(!text.includes('formular'), 'keine Formular-Nummer im Export');
  });

  it('viele Meldungen (in Stücken zu 500) und Sonderzeichen im Text kommen vollständig und gültig an', async () => {
    const env = neueUmgebung();
    const sonder = 'Zeile 1\nZeile 2 "Zitat" \\ Backslash </script> 😀 ü';
    await sende(env, { wertung: 'problem', text: sonder, jb: '', sp: '001', a: '0.0.0.0.0.0.100000' });
    const einfuegen = env.DB.db.prepare("INSERT INTO meldungen (zeit, wertung, l, formular_id) VALUES ('2026-11-03T12:00:00Z', 'gut', 'en', ?)");
    for (let i = 0; i < 1202; i++) einfuegen.run(String(i).padStart(22, 'e'));
    const { text, status } = await hole(env, '/export.json', auth());
    assert.equal(status, 200);
    const daten = JSON.parse(text);
    assert.equal(daten.anzahl, 1203);
    assert.deepEqual(daten.meldungen.map((m) => m.id), Array.from({ length: 1203 }, (_, i) => i + 1));
    assert.equal(daten.meldungen[0].text, sonder);
    assert.deepEqual(daten.meldungen[0].jb, []);
    assert.deepEqual(daten.meldungen[0].sp, { m2: false, ext: false, usb: true });
    assert.equal(daten.meldungen[0].a.jailbreak, 100000);
    assert.equal(daten.meldungen[1202].l, 'en');
    // leere Datenbank
    const leer = JSON.parse((await hole(neueUmgebung(), '/export.json', auth())).text);
    assert.equal(leer.anzahl, 0);
    assert.deepEqual(leer.meldungen, []);
  });
});

describe('GET /datenschutz', () => {
  it('Deutsch: was gespeichert wird, wofür, keine IP, Cloudflare, Löschen über GitHub', async () => {
    const { status, text, antwort } = await hole(neueUmgebung(), '/datenschutz');
    assert.equal(status, 200);
    pruefeSicherheitsHeader(antwort);
    assert.ok(text.includes('<html lang="de">'));
    assert.ok(text.includes('Was gespeichert wird'));
    assert.ok(text.includes('Keine IP-Adresse'));
    assert.ok(text.includes('Kompatibilität von PS5 Cleanup'));
    assert.ok(text.includes('href="https://www.cloudflare.com/de-de/privacypolicy/"'));
    assert.ok(text.includes('href="https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues"'));
    assert.ok(!/<script\b/.test(text));
    assert.ok(!/@[a-z0-9-]+\.[a-z]{2,}/i.test(text.replace(/<[^>]+>/g, '')), 'keine E-Mail-Adresse');
  });

  it('Englisch mit l=en', async () => {
    const { text } = await hole(neueUmgebung(), '/datenschutz?l=en');
    assert.ok(text.includes('<html lang="en">'));
    assert.ok(text.includes('What is stored'));
    assert.ok(text.includes('No IP address'));
    assert.ok(text.includes('href="https://www.cloudflare.com/privacypolicy/"'));
  });
});

describe('Alles andere → 404, Einrichtung unvollständig → 503', () => {
  it('unbekannte Wege und falsche Methoden geben 404', async () => {
    const env = neueUmgebung();
    const faelle = [
      ['GET', '/r/'], ['GET', '/R'], ['GET', '/admin'], ['GET', '/favicon.ico'], ['GET', '/senden'],
      ['GET', '/export'], ['GET', '/uebersicht/'], ['POST', '/r'], ['PUT', '/uebersicht'], ['DELETE', '/datenschutz'],
      ['OPTIONS', '/senden'], ['POST', '/export.json'],
    ];
    for (const [methode, pfad] of faelle) {
      const { status, antwort } = await hole(env, pfad, { method: methode });
      assert.equal(status, 404, `${methode} ${pfad}`);
      pruefeSicherheitsHeader(antwort);
    }
    assert.equal(env.DB.alleZeilen().length, 0);
  });

  it('NEU 1.8: die blanke Adresse führt zur Datenschutz-Seite (Sprache aus dem Browser)', async () => {
    const env = neueUmgebung();
    let r = await hole(env, '/', { headers: { 'Accept-Language': 'de-DE,de;q=0.9' } });
    assert.equal(r.status, 302); assert.equal(r.antwort.headers.get('location'), '/datenschutz?l=de'); pruefeSicherheitsHeader(r.antwort);
    r = await hole(env, '/', { headers: { 'Accept-Language': 'fr-FR' } });
    assert.equal(r.antwort.headers.get('location'), '/datenschutz?l=en');
    assert.equal(env.DB.alleZeilen().length, 0);
  });

  it('ohne Turnstile-Schlüssel: Seite zeigt Hinweis statt Formular, Senden wird abgelehnt', async () => {
    const env = neueUmgebung({ TURNSTILE_SITEKEY: undefined, TURNSTILE_SECRET: undefined });
    const seite = await hole(env, ECHTER_LINK);
    assert.equal(seite.status, 503);
    assert.ok(seite.text.includes('noch nicht fertig eingerichtet'));
    assert.ok(!seite.text.includes('<form'));
    assert.ok(!/<script\b/.test(seite.text));
    assert.ok(!/script-src/.test(seite.antwort.headers.get('content-security-policy')));
    const senden = await sende(env, { wertung: 'gut' });
    assert.equal(senden.status, 503);
    assert.equal(env.DB.alleZeilen().length, 0);
    assert.equal(netz.turnstile.length, 0);
  });

  it('Datenbank-Ausfall: 500 mit festem Text, nichts über die Anfrage geloggt', async () => {
    const env = neueUmgebung();
    env.DB.kaputt = true;
    const log = [];
    const alt = console.error;
    console.error = (...x) => log.push(x.join(' '));
    try {
      const { status, text } = await sende(env, { wertung: 'gut', text: 'geheimer Text' }, { kopf: { 'CF-Connecting-IP': '203.0.113.5' } });
      assert.equal(status, 500);
      assert.ok(text.includes('Interner Fehler'));
    } finally {
      console.error = alt;
    }
    assert.deepEqual(log, ['Interner Fehler im Rueckmeldungs-Worker']);
  });
});

describe('GET /r – Hinweis auf neuere Version', () => {
  const RELEASES = 'https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest';
  const mitVersion = (v) => ECHTER_LINK.replace('v=1.0.7', `v=${v}`);
  const hatHinweis = (text) => text.includes('<section class="neu">');

  it('ältere Version im Link: Hinweis mit Link zu GitHub, Formular bleibt', async () => {
    const { status, text } = await hole(neueUmgebung({ NEUESTE_VERSION: '1.0.8' }), ECHTER_LINK);
    assert.equal(status, 200);
    assert.ok(hatHinweis(text));
    assert.ok(text.includes('<strong>Es gibt eine neuere Version: 1.0.8</strong>'));
    assert.ok(text.includes('Du nutzt 1.0.7. Deine Rückmeldung kannst du trotzdem schicken.'));
    assert.ok(text.includes(`<a class="knopf zweit" href="${RELEASES}" target="_blank" rel="noopener noreferrer">Zur neuen Version (GitHub)</a>`));
    assert.ok(text.indexOf('<section class="neu">') < text.indexOf('<section class="karte">'));
    assert.ok(text.includes('<form id="formular"'));
  });

  it('gleiche oder neuere Version im Link: kein Hinweis', async () => {
    const faelle = [[ECHTER_LINK, '1.0.7'], [mitVersion('1.0.8'), '1.0.7'], [mitVersion('1.1.0'), '1.0.9'], [mitVersion('2.0.0'), '1.9.9']];
    for (const [link, neueste] of faelle) {
      const { status, text } = await hole(neueUmgebung({ NEUESTE_VERSION: neueste }), link);
      assert.equal(status, 200);
      assert.ok(!hatHinweis(text), `${link} gegen ${neueste}`);
    }
  });

  it('Teile werden als Zahlen verglichen (1.0.9 ist älter als 1.0.10)', async () => {
    const alt = await hole(neueUmgebung({ NEUESTE_VERSION: '1.0.10' }), mitVersion('1.0.9'));
    assert.ok(alt.text.includes('Es gibt eine neuere Version: 1.0.10'));
    const neu = await hole(neueUmgebung({ NEUESTE_VERSION: '1.0.9' }), mitVersion('1.0.10'));
    assert.ok(!hatHinweis(neu.text));
  });

  it('Einstellung fehlt oder ist ungültig: kein Hinweis, Seite geht trotzdem', async () => {
    for (const neueste of [undefined, '', ' ', '1.0', '1.0.8.1', 'v1.0.8', 'abc', '1.0.8<b>', 108, null]) {
      const env = neueUmgebung();
      if (neueste !== undefined) env.NEUESTE_VERSION = neueste;
      const { status, text } = await hole(env, mitVersion('1.0.6'));
      assert.equal(status, 200, String(neueste));
      assert.ok(!hatHinweis(text), String(neueste));
    }
  });

  it('Leerzeichen um die Einstellung stören nicht', async () => {
    const { text } = await hole(neueUmgebung({ NEUESTE_VERSION: ' 1.0.8\n' }), ECHTER_LINK);
    assert.ok(text.includes('Es gibt eine neuere Version: 1.0.8'));
  });

  it('keine oder ungültige Version im Link: kein Hinweis', async () => {
    const env = neueUmgebung({ NEUESTE_VERSION: '1.0.8' });
    const links = ['/r', '/r?l=en', ECHTER_LINK.replace('v=1.0.7&', ''), mitVersion('1'), mitVersion('abc'), mitVersion('1.0.6%3Cb%3E')];
    for (const link of links) {
      const { status, text } = await hole(env, link);
      assert.equal(status, 200, link);
      assert.ok(!hatHinweis(text), link);
    }
  });

  it('Englisch mit l=en', async () => {
    const { text } = await hole(neueUmgebung({ NEUESTE_VERSION: '1.0.8' }), ECHTER_LINK.replace('l=de', 'l=en'));
    assert.ok(text.includes('<strong>A newer version is available: 1.0.8</strong>'));
    assert.ok(text.includes('You are using 1.0.7. You can still send your feedback.'));
    assert.ok(text.includes('>Get the new version (GitHub)</a>'));
  });

  it('bleibt da, wenn das Formular nach einem Fehler neu gezeigt wird', async () => {
    const env = neueUmgebung({ NEUESTE_VERSION: '1.0.8' });
    const seite = await hole(env, ECHTER_LINK);
    const { status, text } = await sende(env, { ...versteckteFelder(seite.text) });
    assert.equal(status, 400);
    assert.ok(text.includes('Es gibt eine neuere Version: 1.0.8'));
    assert.equal(env.DB.alleZeilen().length, 0);
  });

  it('Seite ohne fertige Einrichtung (503) zeigt den Hinweis trotzdem', async () => {
    const env = neueUmgebung({ NEUESTE_VERSION: '1.0.8' });
    delete env.TURNSTILE_SECRET;
    const { status, text } = await hole(env, ECHTER_LINK);
    assert.equal(status, 503);
    assert.ok(hatHinweis(text));
  });
});

describe('NEU 1.0.10: Protokoll mitschicken', () => {
  const PROT = 'PS5 Cleanup 1.0.10\nBrowser-Bedienung eingeschaltet: http://192.168.1.78:9100\n/user/home/1a2b3c4d/savedata/CUSA00001\nKontakt test@example.com\n  gelöscht   Playden (FAKE77031)';
  it('mit Haken: bereinigt gespeichert (IP, E-Mail, Benutzer-Nummer weg, Namen bleiben), ansehen nur mit Passwort', async () => {
    const env = neueUmgebung();
    const { status } = await seiteUndSenden(env, ECHTER_LINK, { wertung: 'problem', mit_protokoll: '1', protokoll: PROT });
    assert.equal(status, 200);
    const z = env.DB.alleZeilen()[0];
    assert.ok(z.protokoll.includes('Playden (FAKE77031)'));
    assert.ok(z.protokoll.includes('/user/home/[Benutzer]/savedata/CUSA00001'));
    assert.ok(!z.protokoll.includes('192.168.1.78') && !z.protokoll.includes('test@example.com') && !z.protokoll.includes('1a2b3c4d'));
    assert.equal((await hole(env, '/protokoll?id=1')).status, 401);
    const p = await hole(env, '/protokoll?id=1', auth());
    assert.equal(p.status, 200);
    assert.match(p.antwort.headers.get('content-type'), /^text\/plain; charset=utf-8/);
    assert.equal(p.text, z.protokoll);
    assert.equal((await hole(env, '/protokoll?id=2', auth())).status, 404);
    const u = JSON.parse((await hole(env, '/uebersicht.json?teil=protokolle&ab=0', auth())).text);
    assert.deepEqual(u.zeilen, [{ id: 1, p: z.protokoll }]);
  });
  it('F-080 (31.12.2026): 380.000 Zeichen kommen ganz an, bereinigt, und schnell genug', async () => {
    const z1 = '11:50:03    gesichert: FileDen (PPSA99923) – Spieldatei · 1:/user/data/homebrew/PPSA99923 · 8 Dateien · staende/000048-1798714218.tar\n';
    const z2 = '  [ ] shadowmountplus · neu herunterladbar · 12 MB · intern · /user/data/pldmgr/payloads/repo/shadowmountplus@e8cce5d1 (+3)\n';
    let lang = 'Fassung: 2.0 App\n';
    while (lang.length < 379000) lang += z1 + z2;
    lang += 'Ende mail müller@example.com, a@b, x@y.de@z.org 10.1.2.3 fe80::1:2 12:34:56 /user/home/1a2b3c4d/x\nSCHLUSS';
    const env = neueUmgebung();
    const { status } = await seiteUndSenden(env, ECHTER_LINK, { wertung: 'gut', mit_protokoll: '1', protokoll: lang });
    assert.equal(status, 200);
    const z = env.DB.alleZeilen()[0], p = z.protokoll + z.protokoll2;   // zwei Spalten, überall zusammen gelesen
    assert.equal(z.protokoll.length, 120000);
    assert.equal((await hole(env, '/protokoll?id=1', auth())).text, p);
    assert.deepEqual(JSON.parse((await hole(env, '/uebersicht.json?teil=protokolle&ab=0', auth())).text).zeilen, [{ id: 1, p }]);
    assert.ok(p.startsWith('Fassung: 2.0 App\n11:50:03') && p.endsWith('SCHLUSS'));
    assert.equal(p.split('\n').length, lang.split('\n').length);
    assert.ok(p.includes('shadowmountplus@e8cce5d1') && p.includes(' 12:34:56 /user/home/[Benutzer]/x'));
    assert.ok(p.includes('Ende mail [entfernt], a@b, ') && !p.includes('müller') && !p.includes('y.de') && !p.includes('10.1.2.3') && !p.includes('fe80'));
  });
  it('ohne Haken: kein Protokoll gespeichert', async () => {
    const env = neueUmgebung();
    await seiteUndSenden(env, ECHTER_LINK, { wertung: 'gut', protokoll: PROT });
    assert.equal(env.DB.alleZeilen()[0].protokoll, null);
  });
  it('Seite: Kasten „Erweiterte Fehlerdiagnose“ erst versteckt (kommt aus dem # des Links), Haken NICHT vorbelegt (da_Chris86 10.11.2026 18:15: nur nach ausdrücklicher Zustimmung)', async () => {
    const { text } = await hole(neueUmgebung(), ECHTER_LINK);
    assert.ok(text.includes('<section class="prot" id="protBox" hidden>'));
    assert.ok(/name="mit_protokoll" value="1">/.test(text) && !/name="mit_protokoll" value="1" checked/.test(text));
    assert.ok(text.includes('Erweiterte Fehlerdiagnose (freiwillig)'));
    assert.ok(text.includes('Nie dabei: Datenbank-Dateien, Zugangsdaten, vollständige Dateilisten'));
    assert.ok(text.includes('DecompressionStream'));
  });
});

describe('NEU 1.0.10: eingebettetes Skript ist gültiges JavaScript', () => {
  it('jedes Inline-Skript der Seite lässt sich übersetzen (de und en)', async () => {
    for (const l of ['de', 'en']) {
      const { text } = await hole(neueUmgebung(), ECHTER_LINK.replace('l=de', 'l=' + l));
      const skripte = [...text.matchAll(/<script nonce="[^"]+">([\s\S]*?)<\/script>/g)].map((m) => m[1]);
      assert.ok(skripte.length >= 1);
      for (const s of skripte) assert.doesNotThrow(() => new Function(s));
    }
  });
});

describe('NEU 1.0.10: Datenbank-Übersicht, Programme der Fehler, was geklappt hat (da_Chris86 10.11.2026 18:15)', () => {
  // 1.2: „Geklappt“ gilt für die normale Fassung (b=r); die Test-Fassung (b=t) löscht nie, siehe Test unten
  const LINK = ECHTER_LINK.replace('b=t', 'b=r') + '&db=i12.p1.v3.u2&hb=playden*3~hb*1~unsinn*4&ek=sony.ps5*2~datei.rest4*9~xyzweg.ps5*1';
  it('Seite zeigt alles in Klartext, bevor etwas gesendet wird', async () => {
    const { status, text } = await hole(neueUmgebung(), LINK);
    assert.equal(status, 200);
    assert.ok(text.includes('Sonys Titel-Liste (nur gelesen)'));
    assert.ok(text.includes(zeile('ohne Installation (nur noch in Sonys Liste)', '3')));
    assert.ok(text.includes(zeile('installiert', '12')));
    assert.ok(text.includes('Fehler gehören zu') && text.includes(zeile('1.', 'Playden · 3×')) && text.includes(zeile('2.', 'Homebrew/App, nicht in der Liste · 1×')));
    assert.ok(!text.includes('unsinn'), 'unbekanntes Programm-Kürzel fällt weg');
    assert.ok(text.includes('Geklappt') && text.includes(zeile('2.', 'Dateien gelöscht · Reste eines PS4-Spiels · 9×')) && text.includes(zeile('1.', 'über Sony entfernt · PS5-Spiel · 2×')));
    assert.ok(!text.includes('xyzweg'), 'unbekannter Weg fällt weg');
  });
  it('NEU 1.2: Test-Fassung (b=t, löscht nie) zeigt „Wäre gelöscht worden“ statt „Geklappt“ (da_Chris86 18.11.2026)', async () => {
    const { status, text } = await hole(neueUmgebung(), LINK.replace('b=r', 'b=t').replace('ok=0', 'ok=1'));
    assert.equal(status, 200);
    assert.ok(LINK.includes('b=r'), 'Vorlage enthält b=r');
    assert.ok(text.includes('Wäre gelöscht worden (Simulation – nichts gelöscht)'));
    assert.ok(!text.includes('>Geklappt<'), 'kein „Geklappt“ bei der Simulation');
    assert.ok(!text.includes(zeile('Ergebnis laut App', 'alles geklappt')));
  });
  it('gespeichert werden nur die geprüften Kürzel', async () => {
    const env = neueUmgebung();
    const { status } = await seiteUndSenden(env, LINK, { wertung: 'gut' });
    assert.equal(status, 200);
    const z = env.DB.alleZeilen()[0];
    assert.equal(z.db, 'i12.p1.v3.u2');
    assert.equal(z.hb, 'playden*3~hb*1');
    assert.equal(z.ek, 'sony.ps5*2~datei.rest4*9');
    const ex = JSON.parse((await hole(env, '/export.json', auth())).text);
    assert.equal(ex.meldungen[0].db, 'i12.p1.v3.u2');
  });
  it('ungültige Datenbank-Zähler werden verworfen (doppelt, fremde Buchstaben)', async () => {
    for (const db of ['i1.i2', 'q5', 'i1..p2', 'i12345']) {
      const env = neueUmgebung();
      await seiteUndSenden(env, ECHTER_LINK + '&db=' + db, { wertung: 'gut' });
      assert.equal(env.DB.alleZeilen()[0].db, null, db);
    }
  });
});

// ---------------------------------------------------------------------------
// NEU 1.1: GET /bereit und POST /direkt (Rückmeldung direkt aus der App bzw. der Browser-Bedienung)
// ---------------------------------------------------------------------------
const DIREKT_LINK = ECHTER_LINK.slice(3).replace('v=1.0.7', 'v=1.1');
async function direkt(env, extra, kopf = {}, ctx = neuerCtx()) {   // NEU 1.4: kopf = zusätzliche Kopfzeilen (Accept-Language)
  const koerper = DIREKT_LINK + extra;
  const r = await hole(env, '/direkt', { method: 'POST', headers: { 'content-type': 'application/x-www-form-urlencoded', ...kopf }, body: koerper }, ctx);
  await ctx.fertig();
  return r;
}
describe('NEU 1.1: /bereit und /direkt', () => {
  const mitVersion = (v) => ECHTER_LINK.replace("v=1.0.7", `v=${v}`);
  const hatHinweis = (text) => text.includes("<section class=\"neu\">");
  it('GET /bereit antwortet kurz mit ok (für die Internet-Prüfung der App)', async () => {
    const { status, text, antwort } = await hole(neueUmgebung(), '/bereit');
    assert.equal(status, 200);
    assert.equal(text, 'ok');
    assert.equal(antwort.headers.get('access-control-allow-origin'), '*');
    assert.equal(antwort.headers.get('cache-control'), 'no-store');
  });

  it('speichert eine direkt gesendete Rückmeldung mit Art und Weg, Text und Protokoll bereinigt', async () => {
    const env = neueUmgebung();
    const { status, text, antwort } = await direkt(env, '&wertung=problem&quelle=browser&art=komplett&fid=web-0123456789abcdef01&text=' +
      encodeURIComponent('Hallo, IP 192.168.1.5') + '&mit_protokoll=1&protokoll=' + encodeURIComponent('Zeile\nPS5 auf 10.0.0.2'));
    assert.equal(status, 200);
    assert.deepEqual(JSON.parse(text), { ok: true, id: 1 });
    assert.equal(antwort.headers.get('access-control-allow-origin'), '*');
    const z = env.DB.db.prepare('SELECT wertung, text, v, m, art, quelle, protokoll, formular_id FROM meldungen').get();
    assert.deepEqual({ ...z }, { wertung: 'problem', text: 'Hallo, IP [entfernt]', v: '1.1', m: 'CFI-7021', art: 'komplett', quelle: 'browser',
      protokoll: 'Zeile\nPS5 auf [entfernt]', formular_id: 'web-0123456789abcdef01' });
  });

  it('NEU 1.3: Grund bei 👎 und Programme im Hintergrund werden gespeichert, Ungültiges nicht', async () => {
    const env = neueUmgebung();
    await direkt(env, '&wertung=problem&quelle=ps5&art=auswahl&fid=ps5-0123456789abcdef21&gr=zuordnung&hg=nanodns,pldmgr,kstuff');
    await direkt(env, '&wertung=gut&quelle=ps5&art=auswahl&fid=ps5-0123456789abcdef22&gr=zuordnung&hg=nanodns');
    await direkt(env, '&wertung=problem&quelle=ps5&art=auswahl&fid=ps5-0123456789abcdef23&gr=quatsch&hg=' + encodeURIComponent('/data/x.elf'));
    const z = env.DB.db.prepare('SELECT gr, hg FROM meldungen ORDER BY id').all().map((x) => ({ ...x }));
    assert.deepEqual(z, [{ gr: 'zuordnung', hg: 'nanodns,pldmgr,kstuff' }, { gr: null, hg: 'nanodns' }, { gr: null, hg: null }]);
  });

  it('F-075 (30.12.2026): Rückmeldung nach Sichern und Zurückholen (2.0) kommt an - die Spalte art kennt nur auswahl/komplett', async () => {
    const env = neueUmgebung(), db = env.DB.db;
    for (const [n, a] of [['51', 'sichern'], ['52', 'zurueck'], ['53', 'auswahl']]) {
      const r = await direkt(env, '&wertung=gut&quelle=ps5&art=' + a + '&fid=ps5-0123456789abcdef' + n);
      assert.equal(r.status, 200, a + ': ' + r.status);
    }
    assert.deepEqual(db.prepare("SELECT art FROM meldungen WHERE formular_id LIKE 'ps5-0123456789abcdef5_' ORDER BY id").all().map((z) => z.art), [null, null, 'auswahl']);
  });
  it('NEU 1.4: bt (Bedienung) wird nur mit a, e oder w gespeichert', async () => {
    const env = neueUmgebung();
    await direkt(env, '&wertung=gut&quelle=ps5&art=auswahl&fid=ps5-0123456789abcdef31&bt=a');
    await direkt(env, '&wertung=gut&quelle=ps5&art=auswahl&fid=ps5-0123456789abcdef32&bt=e');
    await direkt(env, '&wertung=gut&quelle=ps5&art=auswahl&fid=ps5-0123456789abcdef33&bt=x');
    const z = env.DB.db.prepare('SELECT bt FROM meldungen ORDER BY id').all().map((x) => x.bt);
    assert.deepEqual(z, ['a', 'e', null]);
  });

  it('NEU 1.4: Sprache des Geräts (Accept-Language) nur als Kürzel ohne Land, Sprache der PS5 aus dem Link', async () => {
    const env = neueUmgebung();
    const mit = (al) => (al === undefined ? {} : { 'Accept-Language': al });
    await direkt(env, '&wertung=gut&quelle=browser&art=auswahl&fid=web-0123456789abcdef41&sl=fr', mit('fr-FR,fr;q=0.9,en;q=0.8'));
    await direkt(env, '&wertung=gut&quelle=browser&art=auswahl&fid=web-0123456789abcdef42&sl=zh-hant', mit('zh-Hant-TW'));
    await direkt(env, '&wertung=gut&quelle=browser&art=auswahl&fid=web-0123456789abcdef43&sl=FR', mit('*'));
    await direkt(env, '&wertung=gut&quelle=ps5&art=auswahl&fid=ps5-0123456789abcdef44&sl=' + encodeURIComponent('<b>'), mit('x1-<b>'));
    await direkt(env, '&wertung=gut&quelle=ps5&art=auswahl&fid=ps5-0123456789abcdef45', mit(undefined));
    const z = env.DB.db.prepare('SELECT gl, sl FROM meldungen ORDER BY id').all().map((x) => ({ ...x }));
    assert.deepEqual(z, [{ gl: 'fr', sl: 'fr' }, { gl: 'zh-hant', sl: 'zh-hant' }, { gl: null, sl: null }, { gl: null, sl: null }, { gl: null, sl: null }]);
    assert.ok(!JSON.stringify(env.DB.komplettAbzug()).includes('FR'), 'kein Land gespeichert');
  });

  it('NEU 1.4: die Seite zeigt die Sprache des Geräts vor dem Senden, und /senden speichert sie', async () => {
    const env = neueUmgebung();
    const { status, text } = await hole(env, '/r?' + ECHTER_LINK.split('?')[1] + '&sl=it', { headers: { 'Accept-Language': 'es-ES,es;q=0.9' } });
    assert.equal(status, 200);
    assert.ok(text.includes('Sprache deines Geräts'), 'Zeile Gerätesprache');
    assert.ok(text.includes('(es)'), 'Kürzel es');
    assert.ok(text.includes('Sprache der PS5'), 'Zeile PS5-Sprache');
    assert.ok(!text.includes('name="gl"'), 'gl kommt nicht als verstecktes Feld (nur aus dem Kopf)');
    const r = await sende(env, { ...versteckteFelder(text), wertung: 'gut' }, { kopf: { 'Accept-Language': 'pt-BR' } });
    assert.equal(r.status, 200);
    const z = env.DB.db.prepare('SELECT gl, sl FROM meldungen').get();
    assert.deepEqual({ ...z }, { gl: 'pt', sl: 'it' });
  });

  it('NEU 1.3: die Seite zeigt die Programme im Hintergrund und die Grund-Auswahl', async () => {
    const { status, text } = await hole(neueUmgebung(), '/r?' + ECHTER_LINK.split('?')[1] + '&hg=nanodns,pldmgr');
    assert.equal(status, 200);
    assert.ok(text.includes('Liefen im Hintergrund'), 'Gruppe Hintergrund');
    assert.ok(text.includes('pldmgr'), 'Programmname');
    assert.ok(text.includes('name="gr" value="zuordnung"'), 'Grund-Auswahl');
  });

  it('doppelt gesendet: nur eine Meldung, beide Male dieselbe Nummer', async () => {
    const env = neueUmgebung();
    const a = await direkt(env, '&wertung=gut&quelle=ps5&art=auswahl&fid=ps5-0123456789abcdef01');
    const b = await direkt(env, '&wertung=gut&quelle=ps5&art=auswahl&fid=ps5-0123456789abcdef01');
    assert.deepEqual(JSON.parse(a.text), JSON.parse(b.text));
    assert.equal(env.DB.db.prepare('SELECT COUNT(*) AS n FROM meldungen').get().n, 1);
  });

  it('ohne Gerätedaten, ohne Wertung, falscher Weg, falsche Formular-Nummer oder zu langer Text: nichts gespeichert', async () => {
    const env = neueUmgebung();
    const leer = await hole(env, '/direkt', { method: 'POST', headers: { 'content-type': 'application/x-www-form-urlencoded' }, body: 'wertung=gut&quelle=ps5&fid=ps5-0123456789abcdef01' });
    assert.equal(leer.status, 400);
    for (const extra of ['&quelle=ps5&fid=ps5-0123456789abcdef01', '&wertung=gut&quelle=fremd&fid=ps5-0123456789abcdef01', '&wertung=gut&quelle=ps5&fid=kurz',
      '&wertung=gut&quelle=ps5&fid=ps5-0123456789abcdef01&text=' + 'x'.repeat(201)]) {
      assert.equal((await direkt(env, extra)).status, 400, extra);
    }
    const nurVersion = await hole(env, '/direkt', { method: 'POST', headers: { 'content-type': 'application/x-www-form-urlencoded' }, body: 'v=1.1&quelle=ps5&wertung=gut&fid=ps5-0123456789abcdef01' });
    assert.equal(nurVersion.status, 400, 'nur die Version reicht nicht (Codex-Prüfung 339)');
    const json = await hole(env, '/direkt', { method: 'POST', headers: { 'content-type': 'application/json' }, body: '{}' });
    assert.equal(json.status, 400);
    assert.equal(env.DB.db.prepare('SELECT COUNT(*) AS n FROM meldungen').get().n, 0);
  });

  it('höchstens 1000 direkt gesendete Meldungen pro Tag (ohne etwas über den Absender zu speichern)', async () => {
    const env = neueUmgebung();
    const tag = new Date().toISOString().slice(0, 10);
    env.DB.db.prepare("INSERT INTO direkt_tage (tag, anzahl) VALUES (?, 999)").run(tag);
    assert.equal((await direkt(env, '&wertung=gut&quelle=ps5&fid=ps5-0123456789abcdef08')).status, 200); // die 1000. geht noch
    const r = await direkt(env, '&wertung=gut&quelle=ps5&fid=ps5-0123456789abcdef09');
    assert.equal(r.status, 429);
    assert.equal(env.DB.db.prepare('SELECT COUNT(*) AS n FROM meldungen').get().n, 1);
    assert.equal(env.DB.db.prepare('SELECT anzahl FROM direkt_tage WHERE tag = ?').get(tag).anzahl, 1000);
  });

  it('Protokoll: IPv6, Seriennummer und Benutzer-Kennung vor ":" werden entfernt, Uhrzeiten bleiben (Codex-Prüfung 339)', async () => {
    const env = neueUmgebung();
    const prot = '16:31:20 Start\nRouter 2001:db8::1234 und fe80::1\nSeriennummer S0123456789\n/user/home/10000000: Ordner';
    await direkt(env, '&wertung=gut&quelle=ps5&fid=ps5-0123456789abcdef07&mit_protokoll=1&protokoll=' + encodeURIComponent(prot));
    const p = env.DB.db.prepare('SELECT protokoll FROM meldungen').get().protokoll;
    assert.equal(p, '16:31:20 Start\nRouter [entfernt] und [entfernt]\nSeriennummer [entfernt]\n/user/home/[Benutzer]: Ordner');
  });

  it('Version 1.1 (zweiteilig) gilt als gültig und älter als 1.1.1', async () => {
    const { text } = await hole(neueUmgebung({ NEUESTE_VERSION: '1.1.1' }), mitVersion('1.1'));
    assert.ok(hatHinweis(text));
    const gleich = await hole(neueUmgebung({ NEUESTE_VERSION: '1.1' }), mitVersion('1.1'));
    assert.ok(!hatHinweis(gleich.text));
  });
});

describe('GET /kompatibel – Kompatibilitätsliste (NEU 1.8, E4)', () => {
  let nr = 0;
  const meldung = (env, w) => env.DB.db.prepare(
    'INSERT INTO meldungen (zeit, wertung, l, formular_id, v, b, s, m, fw, jb, ok, text, protokoll) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)').run(
    '2026-12-09T20:00:00Z', w.wertung || 'gut', 'de', ('k' + String(++nr)).padEnd(22, '0'), '1.7', w.b ?? 'r', w.s ?? 2, w.m ?? 'CFI-7021', w.fw ?? '12.00',
    w.jb ?? 'y2jb,browser', w.ok ?? 1, w.text ?? null, w.protokoll ?? null);
  it('zählt nur abgeschlossene Läufe der normalen Fassung - je Firmware und Modellreihe, ohne Texte', async () => {
    const env = neueUmgebung();
    meldung(env, { m: 'CFI-7021', fw: '12.00', text: 'GEHEIMTEXT', protokoll: 'GEHEIMPROTOKOLL' });
    meldung(env, { m: 'CFI-7016', fw: '12.00', ok: 0 });
    meldung(env, { m: 'CFI-1216A', fw: '13.60', jb: 'webkit,browser' });
    meldung(env, { m: 'CFI-2016', fw: '13.60', b: 't' });      // Testfassung: zählt nicht
    meldung(env, { m: 'CFI-2016', fw: '13.60', s: 1 });        // nicht abgeschlossen: zählt nicht
    meldung(env, { m: 'XYZ', fw: '13.60' });                   // keine Modellnummer: zählt nicht
    meldung(env, { m: 'CFI-2016', fw: '9<b>' });               // kaputte Firmware: zählt nicht
    env.KOMPATIBEL = '1';
    const r = await hole(env, '/kompatibel?l=de');
    assert.equal(r.status, 200);
    assert.ok(!r.text.includes('GEHEIM'), 'keine Texte und Protokolle');
    assert.ok(!r.text.includes('<b>'), 'nichts Ungeprüftes aus der Datenbank');
    assert.match(r.text, /<tr><th>13\.60<\/th><td><strong>1<\/strong> \/ 1<\/td><td class="klein">–<\/td><td class="klein">–<\/td><td><strong>1<\/strong> \/ 1<\/td><\/tr>/);
    assert.match(r.text, /<tr><th>12\.00<\/th><td class="klein">–<\/td><td class="klein">–<\/td><td><strong>1<\/strong> \/ 2<\/td><td><strong>1<\/strong> \/ 2<\/td><\/tr>/);
    assert.ok(r.text.indexOf('<th>13.60</th>') < r.text.indexOf('<th>12.00</th>'), 'neueste Firmware zuerst');
    assert.match(r.text, /zusammen <strong>2<\/strong> \/ 3/);
    assert.match(r.text, /YouTube \(Y2JB\) <span class="klein">2<\/span>/);
    assert.equal(r.antwort.headers.get('cache-control'), 'public, max-age=3600');
  });
  it('ohne Freigabe (KOMPATIBEL nicht "1"): nicht erreichbar', async () => {
    const r = await hole(neueUmgebung(), '/kompatibel?l=de');
    assert.equal(r.status, 404);
  });
  it('englisch mit ?l=en', async () => {
    const env = neueUmgebung();
    meldung(env, {});
    env.KOMPATIBEL = '1';
    const r = await hole(env, '/kompatibel?l=en');
    assert.match(r.text, /which consoles it runs on/);
    assert.match(r.text, /Firmware and model/);
  });
});

describe('Namensliste – GET /namen und tägliches Holen (NEU 1.8)', () => {
  it('ohne Liste: 204 (die App nimmt ihre eingebaute)', async () => {
    const r = await hole(neueUmgebung(), '/namen');
    assert.equal(r.status, 204);
  });
  it('Zeitplan holt beide Kataloge und speichert die Liste; GET /namen liefert sie als Text', async () => {
    const env = neueUmgebung();
    const ctx = neuerCtx();
    await worker.scheduled({ cron: '7 * * * *' }, env, ctx);
    await ctx.fertig();
    assert.deepEqual([...netz.kataloge].sort(), [KATALOG_J, KATALOG_P].sort());
    const r = await hole(env, '/namen');
    assert.equal(r.status, 200);
    const z = r.text.trim().split('\n');
    assert.ok(z.includes('PPSA91000\tP\tApp 0'), 'ProsperoStore hat Vorrang vor JobeesLair');
    assert.ok(z.includes('PPSA99309\tP\tWind Waker\tProsperoWake'), 'zwei Programme mit derselben Nummer -> beide');
    assert.ok(z.includes('PPSA99310\tP\tMit Tab und Zeile'), 'keine Tabs oder Zeilenumbrüche im Namen');
    assert.ok(z.includes('PPSA99311\tP\tGeteilt'));
    assert.ok(z.includes('PPSA98888\tJ\tNur JobeesLair'));
    assert.ok(!r.text.includes('FAKE78'), 'Playden-Nummern nie');
    assert.ok(!r.text.includes('Zwei Nummern') && !r.text.includes('Ohne Nummer') && !r.text.includes('kaputt'));
    for (const zeile of z) assert.match(zeile, /^[A-Z]{4}\d{5}\t[PJ]\t[^\t]+(\t[^\t]+)?$/);
  });
  it('nicht öfter als einmal am Tag; ohne Netz bleibt die alte Liste', async () => {
    const env = neueUmgebung();
    let ctx = neuerCtx(); await worker.scheduled({}, env, ctx); await ctx.fertig();
    const vorher = (await hole(env, '/namen')).text;
    netz.kataloge.length = 0;
    ctx = neuerCtx(); await worker.scheduled({}, env, ctx); await ctx.fertig();
    assert.equal(netz.kataloge.length, 0, 'innerhalb von 20 Stunden kein zweites Holen');
    env.DB.db.prepare("UPDATE namensliste SET stand = '2000-01-01T00:00:00.000Z'").run();
    globalThis.fetch = netzAttrappe({ kataloge_weg: true }).fetchErsatz;
    ctx = neuerCtx(); await worker.scheduled({}, env, ctx); await ctx.fertig();
    assert.equal((await hole(env, '/namen')).text, vorher);
  });
  it('zu wenige Einträge (Katalog kaputt): die Liste wird nicht ersetzt', async () => {
    const env = neueUmgebung();
    globalThis.fetch = netzAttrappe({ katalogP: testKatalogP(3) }).fetchErsatz;
    const ctx = neuerCtx(); await worker.scheduled({}, env, ctx); await ctx.fertig();
    assert.equal((await hole(env, '/namen')).status, 204);
  });
  it('namenAusKatalogen: ohne JobeesLair nur ProsperoStore', () => {
    const z = namenAusKatalogen(testKatalogP(1), null);
    assert.deepEqual(z, ['PPSA91000\tP\tApp 0', 'PPSA99309\tP\tWind Waker\tProsperoWake', 'PPSA99310\tP\tMit Tab und Zeile', 'PPSA99311\tP\tGeteilt']);
  });
});

describe('GET /karte – Live-Kästchen (NEU 1.8)', () => {
  const zeile = (env, art, version, sprache, titel, punkte, text, ab, bis) => env.DB.db.prepare(
    'INSERT INTO karte (art, version, ab, bis, sprache, titel, punkte, text) VALUES (?, ?, ?, ?, ?, ?, ?, ?)').run(art, version, ab || null, bis || null, sprache, titel, JSON.stringify(punkte || []), text || null);
  it('ohne Einträge: 204 (die App zeigt ihren eingebauten Text)', async () => {
    const r = await hole(neueUmgebung(), '/karte?v=1.8&sp=de');
    assert.equal(r.status, 204);
  });
  it('ungültige Version: 400', async () => {
    assert.equal((await hole(neueUmgebung(), '/karte?v=abc&sp=de')).status, 400);
    assert.equal((await hole(neueUmgebung(), '/karte?v=1.8&upd=1.9<x>&sp=de')).status, 400);
  });
  it('Update: Punkte der angebotenen Version in der eigenen Sprache, sonst Englisch', async () => {
    const env = neueUmgebung();
    zeile(env, 'update', '1.9', 'de', 'Neu in 1.9', ['Erster Punkt', 'Zweiter Punkt']);
    zeile(env, 'update', '1.9', 'en', 'New in 1.9', ['First']);
    const de = JSON.parse((await hole(env, '/karte?v=1.8&upd=1.9&sp=de')).text);
    assert.deepEqual(de, { titel: 'Neu in 1.9', punkte: ['Erster Punkt', 'Zweiter Punkt'], sprache: 'de' });
    const it2 = JSON.parse((await hole(env, '/karte?v=1.8&upd=1.9&sp=it')).text);
    assert.equal(it2.sprache, 'en');
    assert.equal((await hole(env, '/karte?v=1.8&sp=de')).status, 204, 'ohne upd zählt nur "eigen"');
  });
  it('Hinweis gilt nur für Versionen von ab bis bis', async () => {
    const env = neueUmgebung();
    zeile(env, 'hinweis', null, 'de', null, null, 'Bekanntes Problem mit FW 13.x', '1.7', '1.8');
    assert.equal(JSON.parse((await hole(env, '/karte?v=1.8&sp=de')).text).hinweis, 'Bekanntes Problem mit FW 13.x');
    assert.equal((await hole(env, '/karte?v=1.9&sp=de')).status, 204);
    assert.equal((await hole(env, '/karte?v=1.6&sp=de')).status, 204);
  });
  it('begrenzt: höchstens 6 Punkte, je 200 Zeichen, keine Steuerzeichen; nichts wird gespeichert', async () => {
    const env = neueUmgebung();
    zeile(env, 'eigen', '1.8', 'de', 'T', Array.from({ length: 9 }, (_, i) => 'P' + i + '\u0007' + 'x'.repeat(300)));
    const j = JSON.parse((await hole(env, '/karte?v=1.8&sp=de')).text);
    assert.equal(j.punkte.length, 6);
    assert.ok(j.punkte.every((p) => p.length <= 200 && !/[\u0000-\u001f]/.test(p)));
    assert.equal(env.DB.db.prepare('SELECT COUNT(*) AS n FROM meldungen').get().n, 0);
  });
});

describe('Live-Zeile mit Zahlen (NEU 1.8, 13.12.2026)', () => {
  const zeile = (env, sprache, text, ab = '1.8') => env.DB.db.prepare(
    'INSERT INTO karte (art, version, ab, bis, sprache, titel, punkte, text) VALUES (?, ?, ?, ?, ?, ?, ?, ?)').run('hinweis', null, ab, null, sprache, null, null, text);
  const meldung = (env, w) => env.DB.db.prepare(
    "INSERT INTO meldungen (zeit, wertung, l, formular_id, b, s, g, f, p, ps, ab, ok) VALUES ('2026-12-13T00:00:00Z', 'gut', 'de', ?, ?, ?, ?, ?, ?, ?, ?, ?)")
    .run(String(Math.random()).slice(2).padEnd(22, '0').slice(0, 22), w.b ?? 'r', w.s ?? 2, w.g ?? 0, w.f ?? 0, w.p ?? 0, w.ps ?? 0, w.ab ?? 0, w.ok ?? 1);
  it('rundet ab und schreibt Zahlen je Sprache', () => {
    assert.equal(zahlRund(33814), 33000); assert.equal(zahlRund(1691), 1600); assert.equal(zahlRund(345), 340); assert.equal(zahlRund(7), 7);
    assert.equal(zahlText(14232, 'de'), '14.000'); assert.equal(zahlText(14232, 'en'), '14,000'); assert.equal(zahlText(14232, 'fr'), '14 000');
    assert.equal(zahlText(1691, 'it'), '1.600'); assert.equal(zahlText(345, 'de'), '340');
    assert.equal(zahlText(14232, 'ar'), '14,000'); assert.equal(zahlText(14232, 'ru'), '14 000'); assert.equal(zahlText(14232, 'pl'), '14 000'); assert.equal(zahlText(14232, 'tr'), '14.000');   // Prüfung 681: 1.9-Sprachen
  });
  it('setzt Zahlen ein; fehlt eine, fällt der Satz weg', () => {
    assert.equal(zahlenEinsetzen('Über {downloads} Downloads – danke!', { downloads: 14232 }, 'de'), 'Über 14.000 Downloads – danke!');
    assert.equal(zahlenEinsetzen('Über {downloads} Downloads', { downloads: null }, 'de'), null);
    assert.equal(zahlenEinsetzen('Über {downloads} Downloads', null, 'de'), null);
    assert.equal(zahlenEinsetzen('Über {unbekannt}', { downloads: 5 }, 'de'), null);
    assert.equal(zahlenEinsetzen('Ohne Zahl', null, 'de'), 'Ohne Zahl');
  });
  it('Zeitplan zählt gelöschte Einträge und Downloads; /karte zeigt genau einen Satz', async () => {
    const env = neueUmgebung();
    meldung(env, { g: 10, ps: 3 });                     // 7 (PS4-Schutz zählt nicht)
    meldung(env, { g: 3, ps: 5 });                      // 0, nicht negativ
    meldung(env, { g: 40, f: 1, ok: 0 });               // nicht ganz geklappt zählt nicht (Unverändertes kommt nicht mit)
    meldung(env, { g: 50, b: 't' });                    // Testmodus zählt nicht
    meldung(env, { g: 50, ab: 1 });                     // abgebrochen zählt nicht
    meldung(env, { g: 50, s: 1 });                      // nicht bis zum Ende zählt nicht
    const ctx = neuerCtx();
    await worker.scheduled({ cron: '7 * * * *' }, env, ctx);
    await ctx.fertig();
    const z = env.DB.db.prepare('SELECT eintraege, downloads FROM zahlen WHERE id = 1').get();
    assert.deepEqual({ ...z }, { eintraege: 7, downloads: 14232 });
    zeile(env, 'de', 'Über {downloads} Downloads – danke!');
    const j = JSON.parse((await hole(env, '/karte?v=1.8&sp=de')).text);
    assert.equal(j.hinweis, 'Über 14.000 Downloads – danke!');
    zeile(env, 'de', 'Danke für eure Hilfe – 1.9 ist in Arbeit.');
    zeile(env, 'de', 'Über {eintraege} Einträge aufgeräumt – danke!');
    const h = JSON.parse((await hole(env, '/karte?v=1.8&sp=de')).text).hinweis;
    assert.ok(['Über 14.000 Downloads – danke!', 'Danke für eure Hilfe – 1.9 ist in Arbeit.', 'Über 7 Einträge aufgeräumt – danke!'].includes(h), h);
  });
  it('GitHub nicht erreichbar: alte Download-Zahl bleibt, nächster Versuch zur nächsten Stunde', async () => {
    const env = neueUmgebung();
    await zahlenAktualisieren(env, new Date('2026-12-13T08:00:00Z'));
    assert.equal(env.DB.db.prepare('SELECT downloads FROM zahlen').get().downloads, 14232);
    netz = netzAttrappe({ github: 'limit' }); globalThis.fetch = netz.fetchErsatz;
    await zahlenAktualisieren(env, new Date('2026-12-13T09:00:00Z'));
    assert.equal(netz.githubAufrufe.length, 0, 'innerhalb eines Tages kein neuer Abruf');
    await zahlenAktualisieren(env, new Date('2026-12-14T09:00:00Z'));
    const z = env.DB.db.prepare('SELECT stand, downloads FROM zahlen').get();
    assert.equal(z.downloads, 14232);
    assert.equal(z.stand, new Date(0).toISOString());
    netz = netzAttrappe({ github: 'weg' }); globalThis.fetch = netz.fetchErsatz;
    await zahlenAktualisieren(env, new Date('2026-12-14T10:00:00Z'));
    assert.equal(netz.githubAufrufe.length, 1, 'nach einem Fehlschlag gleich wieder versucht');
    assert.equal(env.DB.db.prepare('SELECT downloads FROM zahlen').get().downloads, 14232);
  });
  it('ohne Zahlen: Zahl-Satz fällt weg, der Danke-Satz bleibt', async () => {
    const env = neueUmgebung();
    zeile(env, 'de', 'Über {downloads} Downloads – danke!');
    assert.equal((await hole(env, '/karte?v=1.8&sp=de')).status, 204);
    zeile(env, 'de', 'Danke für eure Hilfe – 1.9 ist in Arbeit.');
    assert.equal(JSON.parse((await hole(env, '/karte?v=1.8&sp=de')).text).hinweis, 'Danke für eure Hilfe – 1.9 ist in Arbeit.');
  });
});
