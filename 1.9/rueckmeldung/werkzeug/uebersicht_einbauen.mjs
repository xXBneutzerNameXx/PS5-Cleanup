// Baut die Übersicht (uebersicht/seite.css, auswertung.js, oberflaeche.js) in src/index.js ein - zwischen die Marken
// "// <<< UEBERSICHT-GEBAUT" und "// >>> UEBERSICHT-GEBAUT". So bleibt der Worker eine einzige Datei
// (auch zum Einfügen im Cloudflare-Dashboard).
//   npm run seite            einbauen
//   npm run seite -- --pruefen   nur prüfen, ob src/index.js zum Stand in uebersicht/ passt (Ausgang 1, wenn nicht)
import { readFileSync, writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import path from 'node:path';

const WURZEL = path.join(path.dirname(fileURLToPath(import.meta.url)), '..');
const ANFANG = '// <<< UEBERSICHT-GEBAUT';
const ENDE = '// >>> UEBERSICHT-GEBAUT';

const lies = (n) => readFileSync(path.join(WURZEL, 'uebersicht', n), 'utf8').replace(/\r\n/g, '\n');
// NEU 09.12.2026: Logo (App-Symbol icon0.png, verkleinert) als eingebettetes Bild - die Seite lädt nichts von fremden Adressen
const bild = (n) => 'data:image/png;base64,' + readFileSync(path.join(WURZEL, 'uebersicht', n)).toString('base64');
// "</" wird zu "<\/": im Skript gleichbedeutend, beendet aber nie das <script>-Element der Seite
const alsKonstante = (name, text) => `const ${name} = ${JSON.stringify(text).replace(/<\//g, '<\\/')};`;

export function gebauterBlock() {
  return [
    `${ANFANG} (nicht von Hand ändern - Quelle: uebersicht/seite.css, auswertung.js, oberflaeche.js, logo.png; einbauen: npm run seite)`,
    alsKonstante('UEBERSICHT_CSS', lies('seite.css')),
    alsKonstante('UEBERSICHT_AUSWERTUNG_JS', lies('auswertung.js')),
    alsKonstante('UEBERSICHT_OBERFLAECHE_JS', lies('oberflaeche.js')),
    alsKonstante('UEBERSICHT_LOGO', bild('logo.png')),
    ENDE,
  ].join('\n');
}

export function mitBlock(quelltext) {
  const a = quelltext.indexOf(ANFANG);
  const e = quelltext.indexOf(ENDE);
  if (a < 0 || e < a) throw new Error('Marken UEBERSICHT-GEBAUT fehlen in src/index.js');
  return quelltext.slice(0, a) + gebauterBlock() + quelltext.slice(e + ENDE.length);
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const datei = path.join(WURZEL, 'src', 'index.js');
  const alt = readFileSync(datei, 'utf8');
  const neu = mitBlock(alt);
  if (process.argv.includes('--pruefen')) {
    if (neu !== alt) { console.error('src/index.js passt nicht zu uebersicht/ - "npm run seite" ausführen'); process.exit(1); }
    console.log('src/index.js passt zu uebersicht/');
  } else if (neu !== alt) {
    writeFileSync(datei, neu);
    console.log('Übersicht in src/index.js eingebaut');
  } else console.log('src/index.js war schon aktuell');
}
