// NEU 1.4: Tests für die Übersicht – die Auswertung im Browser (uebersicht/auswertung.js) wird genau so geprüft,
// wie der Worker sie in die Seite einbaut: Seite holen, erstes Skript in einer eigenen Umgebung ausführen.
// Beispiel-Protokoll: test/daten/protokoll_233.txt (eigene Konsole des Entwicklers, CFI-7021, 26.11.2026).
import { describe, it } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import path from 'node:path';
import vm from 'node:vm';
import worker, { istFremd, FASSUNGEN } from '../src/index.js';
import { neueUmgebung, neuerCtx, basicAuth, BASIS, PASSWORT } from './hilfen.mjs';
import { mitBlock } from '../werkzeug/uebersicht_einbauen.mjs';

const HIER = path.dirname(fileURLToPath(import.meta.url));
const PROT_233 = readFileSync(path.join(HIER, 'daten', 'protokoll_233.txt'), 'utf8');

async function seite() {
  const a = await worker.fetch(new Request(BASIS + '/uebersicht', { headers: { Authorization: basicAuth('admin', PASSWORT) } }), neueUmgebung(), neuerCtx());
  return { antwort: a, text: await a.text() };
}
async function auswertung() {
  const { text } = await seite();
  const skripte = [...text.matchAll(/<script nonce="[^"]+">([\s\S]*?)<\/script>/g)].map((m) => m[1]);
  assert.equal(skripte.length, 2);
  const ctx = vm.createContext({});
  vm.runInContext(skripte[0] + '\n;globalThis.A = { KARTEN, protokollAuswerten, konsoleAus, datensatz, programmSchluessel, AUSWERTUNG_VERSION, automatischeEinordnung, istFremd };', ctx);
  return ctx.A;
}

describe('NEU 30.12.2026: fremde Fassungen (#3494 „1.9.2“)', () => {
  const f = [
    [{ v: '1.9.2', b: 'r', bd: '2612300826' }, true, 'Version, die es von uns nicht gibt'], [{ v: '1.9', b: 'r', bd: '2612300826' }, true, 'unsere Nummer, fremder Bau'],
    [{ v: '1.9', b: 'r', bd: '2612231040' }, false, 'unsere 1.9'], [{ v: '1.8', b: 'r', bd: '2612131557' }, false, 'unsere 1.8'], [{ v: '1.2', b: 'r', bd: '2611181437' }, false, 'alte Fassung'],
    [{ v: '2.0', b: 'r', bd: '2612241943' }, false, 'eigener Test vom 25.12.'], [{ v: '2.0', b: 'r', bd: '2612311219' }, false, 'unsere 2.0'], [{ v: '2.1', b: 'r', bd: '2701021800' }, false, 'unsere 2.1'], [{ v: '2.1', b: 'r', bd: '2701010101' }, true, '2.1, fremder Bau'], [{ v: '2.0', b: 'r', bd: '2701010101' }, true, '2.0, fremder Bau'], [{ v: '1.9', b: 't', bd: '2612300826' }, false, 'Test-Fassung'], [{ v: '1.9', b: 'r', bd: null }, false, 'ohne Bau-Stempel'],
    [{ v: null, b: 'r', bd: '2612300826' }, false, 'ohne Version'], [{ v: 'constructor', b: 'r', bd: '2612300826' }, true, 'kein Griff in die Objekt-Vorlage'],
  ];
  it('Server und Browser erkennen sie gleich', async () => {
    const A = await auswertung();
    for (const [z, soll, was] of f) { assert.equal(istFremd(z), soll, 'Server: ' + was); assert.equal(A.istFremd(z), soll, 'Browser: ' + was); assert.equal(A.datensatz({ id: 1, ...z }, null).fremd, soll, was); }
  });
  it('neueste Version steht in FASSUNGEN - mit Bau-Stempel (bei jeder Veröffentlichung eintragen)', () => {
    const neueste = /NEUESTE_VERSION = "([^"]+)"/.exec(readFileSync(path.join(HIER, '..', 'wrangler.toml'), 'utf8'))[1];
    assert.ok(Array.isArray(FASSUNGEN[neueste]) && FASSUNGEN[neueste].length, `Bau-Stempel für ${neueste} fehlt in FASSUNGEN (src/index.js)`);
    for (const l of Object.values(FASSUNGEN)) if (l) for (const b of l) assert.match(b, /^\d{10}$/);
  });
});

describe('NEU 15.12.2026: bekannte Nicht-Fehler und Update-Hinweis', () => {
  const z = (e, einordnung = null) => ({ id: 1, zeit: '2026-12-15T10:00:00Z', wertung: 'problem', v: '1.9', b: 'r', e, einordnung });
  it('nur g-appzu / g-spoffen: von selbst „kein Fehler“', async () => {
    const A = await auswertung();
    const r = A.datensatz(z([{ schritt: 'med', art: 'med', ort: 'i', code: 'g-appzu' }, { schritt: 'ss', art: 'ss', ort: 'i', code: 'g-spoffen' }]), null);
    const t = A.automatischeEinordnung(r);
    assert.ok(t && t.startsWith('kein_fehler|automatisch: '), t);
    assert.ok(t.includes('App nicht offen') && t.includes('Spiel offen'), t);
  });
  it('gemischt mit einem echten Grund (g-nein): bleibt ein Fehler', async () => {
    const A = await auswertung();
    assert.equal(A.automatischeEinordnung(A.datensatz(z([{ schritt: 'med', art: 'med', ort: 'i', code: 'g-appzu' }, { schritt: 'ss', art: 'ss', ort: 'i', code: 'g-nein' }]), null)), null);
  });
  it('Prüfung 678 (P2-2): 👎-Grund, eigener Text oder Ablauffehler - ein Mensch entscheidet', async () => {
    const A = await auswertung();
    const e = [{ schritt: 'med', art: 'med', ort: 'i', code: 'g-appzu' }];
    assert.equal(A.automatischeEinordnung(A.datensatz({ ...z(e), gr: 'falsch' }, null)), null);
    assert.equal(A.automatischeEinordnung(A.datensatz({ ...z(e), text: 'Bilder sind noch da' }, null)), null);
    const pf = A.protokollAuswerten(''), pl = A.protokollAuswerten(''); pf.ablauf_fehler = ['Absturz beim Löschen']; pl.ablauf_fehler = [];
    assert.equal(A.automatischeEinordnung(A.datensatz(z(e), pf)), null);
    assert.ok(A.automatischeEinordnung(A.datensatz({ ...z(e), text: '  ' }, pl)));
  });
  it('von Hand eingeordnet geht vor; ohne Fehler nichts', async () => {
    const A = await auswertung();
    assert.equal(A.automatischeEinordnung(A.datensatz(z([{ schritt: 'med', art: 'med', ort: 'i', code: 'g-appzu' }], 'offen|wird geprüft'), null)), null);
    assert.equal(A.automatischeEinordnung(A.datensatz(z([]), null)), null);
  });
  it('Update-Hinweis wird in jeder Sprache erkannt, sonst null', async () => {
    const A = await auswertung();
    assert.equal(A.protokollAuswerten('Update check: a newer version is available: PS5 Cleanup 1.8 (github.com/xXBneutzerNameXx/PS5-Cleanup).').update_hinweis, '1.8');
    assert.equal(A.protokollAuswerten('Verificação de atualização: há uma versão mais nova: PS5 Cleanup 1.8 (github.com/xXBneutzerNameXx/PS5-Cleanup).').update_hinweis, '1.8');
    assert.equal(A.protokollAuswerten('Update check: no newer version.').update_hinweis, null);
  });
});

describe('NEU 1.4: Übersicht – eingebaute Seite', () => {
  it('src/index.js enthält den aktuellen Stand aus uebersicht/ (sonst "npm run seite")', () => {
    const datei = path.join(HIER, '..', 'src', 'index.js');
    const ist = readFileSync(datei, 'utf8');
    assert.equal(mitBlock(ist), ist);
  });

  it('beide Skripte sind gültiges JavaScript und enthalten kein "</script"', async () => {
    const { text } = await seite();
    const skripte = [...text.matchAll(/<script nonce="[^"]+">([\s\S]*?)<\/script>/g)].map((m) => m[1]);
    for (const s of skripte) {
      assert.doesNotThrow(() => new Function(s));
      assert.ok(!/<\/script/i.test(s));
    }
  });

  it('Zeiten in deutscher Zeit (Europe/Berlin), Daten nur von /uebersicht.json', async () => {
    const { text } = await seite();
    assert.ok(text.includes("timeZone: 'Europe/Berlin'"));
    assert.ok(text.includes('/uebersicht.json?teil='));
    for (const id of ['fAns', 'fErg', 'fTyp', 'fVer', 'fFw', 'fSort', 'fReg', 'fSl', 'fLw', 'fSp', 'fArt', 'fJb']) assert.ok(text.includes(`id="${id}"`), 'Auswahlfeld fehlt: ' + id);   // 30.12.2026
    for (const a of ['tage', 'fw', 'ver', 'typ', 'liste']) assert.ok(text.includes(`data-ansicht="${a}"`), 'Ansicht fehlt: ' + a);
    assert.ok(!/https?:\/\//.test(text.replace(/<script[\s\S]*?<\/script>/g, '').replace(/href="\/export\.json"/, '')), 'keine fremden Adressen im HTML');
  });
});

describe('NEU 1.4: Übersicht – Auswertung der Protokolle', () => {
  it('liest das deutsche Protokoll vollständig', async () => {
    const A = await auswertung();
    const p = A.protokollAuswerten(PROT_233);
    assert.equal(p.modell_voll, 'CFI-7021 B01Y');
    assert.equal(p.reihe, 'PS5 Pro');
    assert.equal(p.gefunden, 218);
    assert.equal(p.ausgewaehlt_gb, 20.8);
    assert.equal(p.freigeraeumt_gb, 20.8);
    assert.equal(p.dateien, 7656);
    assert.equal(p.ordner, 1227);
    assert.equal(p.abgebrochen, false);
    assert.deepEqual([...p.ps4.map((x) => x.id)], ['CUSA00003', 'CUSA09172', 'CUSA08519', 'CUSA02356']);
    assert.equal(p.ps4[2].name, 'Red Dead Redemption 2');
    assert.equal(p.ps4[2].ort, 'intern');
    const spidey = p.spiele.find((x) => x.id === 'PPSA03016');
    assert.deepEqual({ ...spidey }, { name: "Marvel's Spider-Man 2", id: 'PPSA03016', ort: 'M.2', spiel_bleibt: true });
    const gta4 = p.spiele.find((x) => x.id === 'PPSA94004');
    assert.equal(gta4.ort, 'intern');
    assert.equal(gta4.spiel_bleibt, false);
    assert.equal(p.spiele.find((x) => x.id === 'PPSA03524').ort, 'USB');
    assert.equal(new Set(p.spiele.map((x) => x.id)).size, p.spiele.length, 'jedes Spiel nur einmal');
    assert.ok(p.tools.some((t) => t.name === 'Payload Manager' && t.id === 'PLDM00001'));
    assert.ok(p.ohne_kachel.some((t) => t.name === 'patchdl' && t.ordner === '/data/patchdl'));
    assert.ok(p.beendet.includes('nanodns.elf'));
    assert.ok(p.geloescht.length > 50);
    assert.ok(p.geloescht.every((x) => !x.startsWith('–')), 'nur Hauptzeilen');
  });

  it('Zahlenformat je Zeile: englische Zeilen in einem sonst deutschen Protokoll', async () => {
    const A = await auswertung();
    const p = A.protokollAuswerten('Schaue nach, was drauf ist ...\n1.234 Einträge gefunden. Nichts wurde verändert.\n' +
      'Selected: about 2.8 GB in 7,787 files and 760 folders.\nFreed: 2.8 GB in 7,787 files and 762 folders\nTime: scan 8,500 ms (connect 0 ms)');
    assert.equal(p.gefunden, 1234);
    assert.equal(p.ausgewaehlt_gb, 2.8);
    assert.equal(p.freigeraeumt_gb, 2.8);
    assert.equal(p.dateien, 7787);
    assert.equal(p.ordner, 762);
    assert.equal(p.zeit_scan, 8500);
    const q = A.protokollAuswerten('Freigeräumt: 542,1 MB in 10 Dateien und 2 Ordnern');
    assert.equal(q.freigeraeumt_gb, Math.round((542.1 / 1024) * 1000) / 1000);
  });

  it('TB und „mindestens"/„at least" (nicht ganz gezählte Ordner) – Codex-Prüfung 548', async () => {
    const A = await auswertung();
    let p = A.protokollAuswerten('Freed: 1.20 TB in 50 files and 2 folders');
    assert.equal(p.freigeraeumt_gb, 1228.8);
    assert.equal(p.dateien, 50);
    p = A.protokollAuswerten('Freed: at least 20.8 GB in 7,656 files and 1,227 folders');
    assert.equal(p.freigeraeumt_gb, 20.8);
    assert.equal(p.dateien, 7656);
    p = A.protokollAuswerten('Freigeräumt: mindestens 2,01 TB in 12.345 Dateien und 678 Ordnern\nAusgewählt: mindestens 2,01 TB in 12.345 Dateien und 678 Ordnern (große Ordner nicht ganz durchgezählt).');
    assert.equal(p.freigeraeumt_gb, Math.round(2.01 * 1024 * 1000) / 1000);
    assert.equal(p.ordner, 678);
    assert.equal(p.ausgewaehlt_gb, Math.round(2.01 * 1024 * 1000) / 1000);
  });

  it('spanische und portugiesische Protokolle (seit 1.5) – Freigeräumt und Ausgewählt', async () => {
    const A = await auswertung();
    let p = A.protokollAuswerten('Liberado: pelo menos 65,3 GB em 8.933 arquivos e 881 pastas');
    assert.equal(p.freigeraeumt_gb, 65.3);
    assert.equal(p.dateien, 8933);
    assert.equal(p.ordner, 881);
    p = A.protokollAuswerten('Liberado: 44,6 GB em 1 arquivo e 1 pasta');
    assert.equal(p.freigeraeumt_gb, 44.6);
    assert.equal(p.dateien, 1);
    p = A.protokollAuswerten('Liberado: 324,7 MB en 7 archivos y 9 carpetas\nSelected: unos 324,7 MB en 7 archivos y 9 carpetas.');   // so schreibt es die App (Prüfung 628)
    assert.equal(p.freigeraeumt_gb, Math.round(324.7 / 1024 * 1000) / 1000);
    assert.equal(p.ordner, 9);
    assert.equal(p.ausgewaehlt_gb, Math.round(324.7 / 1024 * 1000) / 1000);
    p = A.protokollAuswerten('Liberado: 455 bytes em 3 arquivos e 5 pastas');
    assert.equal(p.dateien, 3);
    assert.equal(A.protokollAuswerten('Cancelado.').abgebrochen, true);
    p = A.protokollAuswerten('Freigeräumt: 44,6 GB in 1 Datei und 1 Ordner');   // deutsche Einzahl (Prüfung 628)
    assert.equal(p.freigeraeumt_gb, 44.6);
    assert.equal(p.dateien, 1);
  });

  it('„abgebrochen" nur, wenn danach nichts gelöscht wurde', async () => {
    const A = await auswertung();
    assert.equal(A.protokollAuswerten('Cancelled - nothing changed.').abgebrochen, true);
    assert.equal(A.protokollAuswerten('Cancelled - nothing changed.\nFreed: 20.0 GB in 77 files and 10 folders').abgebrochen, false);
  });

  it('leeres oder fehlendes Protokoll ergibt leere Werte statt Fehler', async () => {
    const A = await auswertung();
    for (const x of [null, undefined, '', 42]) {
      const p = A.protokollAuswerten(x);
      assert.equal(p.modell_voll, null);
      assert.deepEqual([...p.spiele], []);
    }
  });
});

describe('NEU 1.4: Übersicht – Modellnummer und Laufwerk', () => {
  it('Typ, Bauform, Verkaufsregion und Laufwerk', async () => {
    const A = await auswertung();
    const k = (m, voll, dd) => ({ ...A.konsoleAus(m, voll, dd) });
    assert.deepEqual(k('CFI-7021', 'CFI-7021 B01Y', 1), {
      typ: 'Pro', bauform: 'erste Pro (2024)', region: 'Europa, Emirate', region_kurz: 'Europa', laufwerk: 'gekoppelt',
      ausgabe: 'Digital Edition', kopplung: 'online gekoppelt',
    });
    const o = k('CFI-1215A', null, -1);
    assert.equal(o.typ, 'Original');
    assert.equal(o.bauform, 'dritte Bauform (2022)');
    assert.equal(o.region, 'USA, Kanada');
    assert.equal(o.laufwerk, 'eingebaut');
    assert.equal(o.kopplung, 'nicht abgefragt');
    assert.equal(k('CFI-1214A', null, -1).region, 'Mexiko, Mittel- und Südamerika');
    assert.equal(k('CFI-1000B', null, -1).laufwerk, 'keins (Digital)');
    const s = k('CFI-2016', 'CFI-2016 A01Y', 4);
    assert.equal(s.typ, 'Slim');
    assert.equal(s.ausgabe, 'mit Laufwerk (Disc Edition)');
    assert.equal(s.laufwerk, 'unklar');
    assert.equal(s.kopplung, 'Entkoppeln nicht fertig');
    assert.equal(k('CFI-2114', null, 2).laufwerk, 'keins gekoppelt');
    assert.equal(k('CFI-2016', null, 6).laufwerk, 'gekoppelt');
    assert.equal(k('CFI-7119', null, 2).region, 'USA, Kanada, Mexiko');
    assert.equal(k(null, null, null).typ, '?');
    assert.equal(k('XYZ', null, 1).typ, '?');
  });
});

describe('NEU 1.4: Übersicht – eine Rückmeldung lesbar machen', () => {
  it('Programme zusammengeführt, Fehler im Klartext, Bereiche benannt', async () => {
    const A = await auswertung();
    const p = A.protokollAuswerten(PROT_233);
    const z = {
      id: 233, zeit: '2026-11-26T15:37:20Z', wertung: 'gut', v: '1.4', b: 'r', m: 'CFI-7021', fw: '12.00', dd: 1, jb: 'y2jb,webkit,browser',
      sp: '101', sm: 2, a: '93.102.3.7.4.3.6', hg: 'ftpsrv,kstuff,elfldr,pldmgr', mit_protokoll: 1,
      e: [{ schritt: 'datei', art: 'rest', ort: 'i', code: 'g-550', anz: 3 }, { schritt: 'sony', art: 'ps4', ort: 'i', code: 'g-appdb' }],
      db: 'i42.p7', hb: 'playden*3~hb*1', ek: 'sony.ps5*2~datei.rest*9', gr: null, bt: 'e',
    };
    const r = A.datensatz(z, p);
    assert.equal(r.konsole.typ, 'Pro');
    assert.deepEqual([...r.speicher], ['M.2', 'USB']);
    assert.deepEqual([...r.jb_liste], ['YouTube (Y2JB)', 'WebKit', 'Browserspeicher']);
    assert.equal(r.bereiche.Spiele, 93);
    assert.equal(r.bereiche.Jailbreak, 6);
    assert.equal(r.fehler_liste[0].code_text, 'Zugriff verweigert oder Datei nicht da');
    assert.equal(r.fehler_liste[0].schritt, 'Datei/Ordner löschen');
    assert.equal(r.fehler_liste[0].anz, 3);
    assert.equal(r.fehler_liste[1].anz, 1);
    assert.equal(r.fehler_liste[0].key, 'datei.rest.g-550');
    assert.equal(r.db_liste[0].anz, 42);
    assert.equal(r.hb_liste[0].text, 'Playden');
    assert.equal(r.bt_text, 'ELF-Oberfläche');
    assert.equal(r.sm_text, 'angehalten');
    const pm = r.programme.filter((x) => x.name === 'Payload Manager');
    assert.equal(pm.length, 1, 'Kachel „Payload Manager" und Prozess „pldmgr" sind ein Programm');
    assert.ok(pm[0].quellen.includes('Kachel') && pm[0].quellen.includes('lief'));
    assert.ok(r.programme.some((x) => x.name === 'FTP-Server'));
    assert.ok(!r.programme.some((x) => /^payload$/i.test(x.name)), 'payload.elf (der Lader) ist kein eigenes Programm');
  });

  it('Rückmeldung ohne Protokoll und ohne Gerätedaten', async () => {
    const A = await auswertung();
    const r = A.datensatz({ id: 1, zeit: '2026-11-03T12:00:00Z', wertung: 'problem', mit_protokoll: 0, e: [] }, null);
    assert.equal(r.konsole.typ, '?');
    assert.equal(r.speicher, null);
    assert.equal(r.bereiche, null);
    assert.deepEqual([...r.programme], []);
    assert.equal(r.hat_protokoll, false);
  });

  it('Programm-Namen: Versionen und Endungen fallen weg', async () => {
    const A = await auswertung();
    assert.equal(A.programmSchluessel('ftpsrv-drakmor_1.16-ng-stable.elf'), 'ftpsrv');
    assert.equal(A.programmSchluessel('kstuff-lite_v1.11.elf'), 'kstuff');
    assert.equal(A.programmSchluessel('Payload Manager'), 'pldmgr');
    assert.equal(A.programmSchluessel('ShadowMount+'), 'shadowmountplus');
  });
});
