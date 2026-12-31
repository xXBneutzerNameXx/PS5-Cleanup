// Prüft die Bedienung der Übersicht in einem echten Chrome (unsichtbar) mit einer Kopie der Rückmeldungen - nur zum Prüfen, NICHT Teil des Workers.
//   node werkzeug/pruefen_im_browser.mjs <kopie.sqlite> <profilordner>
// Neu 30.12.2026 (Prüfung 791, Befund 10): Zahl hinter jeder Auswahl = Zahl der Liste, Karten = Treffer nach dem Klick, verlinkte Meldung bleibt nach
// dem Laden der Protokolle offen, nachgeladene Zeilen bleiben, Bedienen vor dem Laden ohne Fehler, kein seitliches Überlaufen am Handy.
import { spawn } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import path from 'node:path';
const [,, kopie, profil] = process.argv;
if (!kopie || !profil) { console.error('Aufruf: node werkzeug/pruefen_im_browser.mjs <kopie.sqlite> <profilordner>'); process.exit(2); }
const hier = path.join(path.dirname(fileURLToPath(import.meta.url)), '..'), PORT = 8798, CDP = 9334;
const warte = (ms) => new Promise((r) => setTimeout(r, ms));
let schlecht = 0; const ok = (b, t) => { console.log((b ? 'OK   ' : 'FAIL ') + t); if (!b) schlecht++; };
const v = spawn(process.execPath, ['werkzeug/vorschau.mjs', kopie, String(PORT)], { cwd: hier, windowsHide: true, stdio: ['ignore', 'pipe', 'ignore'] });
await new Promise((r) => v.stdout.once('data', r));
const c = spawn(process.env.CHROME || 'C:/Program Files/Google/Chrome/Application/chrome.exe', ['--headless=new', '--disable-gpu', '--no-first-run', `--remote-debugging-port=${CDP}`, `--user-data-dir=${profil}`, '--window-size=1400,1000', 'about:blank'], { windowsHide: true, stdio: 'ignore' });
let t; for (let i = 0; i < 60 && !t; i++) { await warte(200); try { t = (await (await fetch(`http://127.0.0.1:${CDP}/json`)).json()).find((x) => x.type === 'page'); } catch { /* noch nicht da */ } }
const ws = new WebSocket(t.webSocketDebuggerUrl); await new Promise((r) => { ws.onopen = r; });
let n = 0; const off = new Map(), fehler = [];
ws.onmessage = (e) => { const m = JSON.parse(e.data); if (m.id) { off.get(m.id)?.(m); off.delete(m.id); } else if (m.method === 'Runtime.exceptionThrown') fehler.push(m.params.exceptionDetails.exception?.description || m.params.exceptionDetails.text); };
const s = (method, params = {}) => new Promise((r) => { const id = ++n; off.set(id, r); ws.send(JSON.stringify({ id, method, params })); });
const js = async (x) => { const m = await s('Runtime.evaluate', { expression: x, awaitPromise: true, returnByValue: true }); if (m.result.exceptionDetails) throw new Error(m.result.exceptionDetails.exception?.description); return m.result.result?.value; };
const HILFE = `window.wahl=(i,v)=>{const e=document.getElementById(i);e.value=v;e.dispatchEvent(new Event('change',{bubbles:true}));return e};window.zahl=()=>document.querySelector('#aktiv .count b').textContent;window.fremd=()=>(/dazu ([\\d.]+) aus/.exec(document.querySelector('#aktiv .count').textContent)||[0,'0'])[1];
window.auswahl=(ohne=[])=>{let n=0,f=[];for(const i of ['fErg','fTyp','fVer','fFw','fReg','fSl','fLw','fSp','fArt','fJb'].filter(i=>!ohne.includes(i))){for(const [v,t] of [...document.getElementById(i).options].map(o=>[o.value,o.text]).filter(o=>o[0])){wahl(i,v);n++;const soll=/\\(([\\d.]+)\\)$/.exec(t)[1],ist=v==='fremd'?fremd():zahl();if(soll!==ist)f.push(i+' '+t+' -> '+ist)}wahl(i,'')}return {n,f}};
window.leer=()=>document.querySelector('[data-chip-weg="alles"]')?.click();`;
const bereit = async () => { for (let i = 0; i < 200; i++) { await warte(100); if (await js(`document.readyState==='complete'&&document.querySelectorAll('#liste .tag-gr,#liste details.row').length`) > 0) return; } throw new Error('Seite lädt nicht'); };
const fertig = async () => { for (let i = 0; i < 300; i++) { await warte(100); if (await js(`!document.querySelector('.status.an')`)) return; } throw new Error('Protokolle laden nicht fertig'); };
const seite = async (hash = '') => { await s('Page.navigate', { url: 'about:blank' }); await s('Page.navigate', { url: `http://127.0.0.1:${PORT}/uebersicht${hash}` }); };
try {
  await s('Runtime.enable'); await s('Page.enable'); await s('Emulation.setDeviceMetricsOverride', { width: 1400, height: 1000, deviceScaleFactor: 1, mobile: false });
  // vor dem Laden der Daten bedienen
  const vorab = await s('Page.addScriptToEvaluateOnNewDocument', { source: `document.addEventListener('DOMContentLoaded',()=>{for(const [i,v] of [['fSort','fw'],['fSort','neu'],['fAns','']]){const e=document.getElementById(i);if(e){e.value=v;e.dispatchEvent(new Event('change',{bubbles:true}))}}window.VORAB=1})` });
  await seite(); await bereit(); ok(await js('window.VORAB') === 1 && !fehler.length, 'Bedienen vor dem Laden: kein Fehler ' + fehler.splice(0).join(' ').slice(0, 200));
  await s('Page.removeScriptToEvaluateOnNewDocument', { identifier: vorab.result.identifier });
  await js(`localStorage.setItem('ps5c_ansicht','tage')`); await seite(); await bereit(); await fertig(); await js(HILFE);
  for (const [name, vor, ohne] of [['Aktuell', `leer()`, []], ['mit Archiv', `wahl('fAns','')`, []], ['Pro + M.2', `wahl('fAns','aktuell');wahl('fTyp','Pro');wahl('fSp','M.2')`, ['fTyp', 'fSp']], ['nur fremde Fassungen', `leer();wahl('fErg','fremd')`, null]]) {
    await js(vor);
    if (ohne === null) { const x = await js(`(()=>{const f=[];for(const i of ['fVer','fFw','fTyp'])for(const o of [...document.getElementById(i).options].filter(o=>o.value).map(o=>[o.value,o.text])){wahl(i,o[0]);const soll=/\\(([\\d.]+)\\)$/.exec(o[1])[1];if(soll!==fremd())f.push(o[1]+' -> '+fremd());wahl(i,'')}return f})()`); ok(!x.length, `Zahl hinter der Auswahl, ${name} ` + x.join(' | ')); continue; }
    const x = await js(`auswahl(${JSON.stringify(ohne)})`); ok(x.n > 20 && !x.f.length, `Zahl hinter der Auswahl = Liste, ${name}: ${x.n} geprüft ` + x.f.slice(0, 5).join(' | '));
  }
  await js('leer()');
  for (const w of [[], ['b_ver', '1.9'], ['b_tage', '7'], ['b_sort', 'schlecht']]) {
    if (w.length) await js(`(()=>{const e=document.querySelector('select[data-klein="${w[0]}"]');e.value='${w[1]}';e.dispatchEvent(new Event('change',{bubbles:true}))})()`);
    const x = await js(`(()=>{let n=0,f=[];const K=()=>[...document.querySelectorAll('#blick .karte')];for(let k=0;k<K().length-1;k++)for(let i=0;i<K()[k].querySelectorAll('.bz').length;i++){const b=K()[k].querySelectorAll('.bz')[i],w=b.querySelector('.bw').textContent,soll=${w[0] === 'b_sort'}?w.split('· ')[1]:w.split(' ')[0];b.click();n++;if(zahl()!==soll)f.push(b.textContent+' -> '+zahl())}leer();return {n,f}})()`);
    ok(x.n > 10 && !x.f.length, `Karten: Zahl = Treffer nach dem Klick (${w.join(' ') || 'alle'}): ${x.n} geprüft ` + x.f.slice(0, 4).join(' | '));
  }
  // verlinkte Meldung weit hinten: nach dem Laden der Protokolle noch da und offen
  for (const a of ['liste', 'fw', 'tage']) {
    await js(`document.querySelector('[data-ansicht="liste"]').click();wahl('fAns','aktuell')`);
    const id = await js(`(()=>{const w=document.querySelector('[data-weiter]');w.click();const z=document.querySelectorAll('#liste details.row');return z[Math.min(z.length-1,160)].dataset.id})()`);
    await js(`localStorage.setItem('ps5c_ansicht','${a}');new Promise(r=>{const q=indexedDB.databases?indexedDB.databases():Promise.resolve([]);q.then(l=>Promise.all(l.map(d=>new Promise(k=>{const x=indexedDB.deleteDatabase(d.name);x.onsuccess=x.onerror=x.onblocked=k})))).then(r)})`);
    await seite('#m' + id); await bereit(); await fertig();
    const da = await js(`(()=>{const d=document.querySelector('details.row[data-id="${id}"]');return d?(d.open?'offen':'zu'):'weg'})()`);
    ok(da === 'offen', `verlinkte Meldung (Stelle 161) nach dem Laden der Protokolle: ${da}, Ansicht ${a}`); await js(HILFE);
  }
  await s('Emulation.setDeviceMetricsOverride', { width: 430, height: 900, deviceScaleFactor: 1, mobile: false }); await warte(200);
  ok(await js('document.documentElement.scrollWidth<=430'), 'Handybreite ohne seitliches Überlaufen');
  ok(!fehler.length, 'keine Fehler im Skript der Seite ' + fehler.join(' ').slice(0, 300));
} catch (e) { ok(false, 'Abbruch: ' + e.message); }
console.log(schlecht ? `FEHLERZAHL ${schlecht}` : 'ALLES OK');
s('Browser.close'); await warte(300); c.kill(); v.kill(); process.exit(schlecht ? 1 : 0);
