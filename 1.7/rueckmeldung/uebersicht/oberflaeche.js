// PS5 Cleanup – Oberfläche der Übersicht (/uebersicht). Läuft im Browser; Daten kommen von /uebersicht.json (gleiche Anmeldung).
// Sicherheit: keine Klick-Befehle im HTML (die Seite erlaubt nur Skripte mit Einmal-Schlüssel), alle Texte aus Rückmeldungen
// gehen durch esc() - sie stammen von fremden Konsolen.
(function () {
  'use strict';
  const $ = (s) => document.querySelector(s);
  const esc = (s) => String(s ?? '').replace(/[&<>"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
  const pct = (a, b) => (b ? Math.round((a / b) * 100) : 0);
  const fmtGB = (g) => (g == null ? '–' : g >= 1 ? g.toFixed(1).replace('.', ',') + ' GB' : g * 1024 >= 1 ? Math.round(g * 1024) + ' MB' : '< 1 MB');
  const UHR = new Intl.DateTimeFormat('de-DE', { timeZone: 'Europe/Berlin', day: '2-digit', month: '2-digit', hour: '2-digit', minute: '2-digit' });
  const UHR_LANG = new Intl.DateTimeFormat('de-DE', { timeZone: 'Europe/Berlin', day: '2-digit', month: '2-digit', year: 'numeric', hour: '2-digit', minute: '2-digit' });
  const datum = (z) => UHR.format(new Date(z)).replace(',', '');
  // NEU (da_Chris86 26.11.2026: "ich sehe nicht die Uhrzeit"): Datum und Uhrzeit untereinander, in der Zeile nie abgeschnitten
  const TAG = new Intl.DateTimeFormat('de-DE', { timeZone: 'Europe/Berlin', weekday: 'short', day: '2-digit', month: '2-digit', year: 'numeric' });
  const NUR_UHR = new Intl.DateTimeFormat('de-DE', { timeZone: 'Europe/Berlin', hour: '2-digit', minute: '2-digit' });
  const eingang = (z) => { const d = new Date(z); return isNaN(d) ? '–' : `${TAG.format(d)} · ${NUR_UHR.format(d)} Uhr`; };
  const zeitZelle = (z) => { const d = new Date(z); return isNaN(d) ? '<span class="sm">–</span>' : `<span class="zt"><span>${esc(UHR.format(d).split(',')[0])}</span><b>${esc(NUR_UHR.format(d))} Uhr</b></span>`; };
  const isHB = (id) => /^(FAKE|PPSA99)/.test(id || '');
  const avg = (a) => { a = a.filter((x) => x != null && !isNaN(x)); return a.length ? a.reduce((s, x) => s + x, 0) / a.length : null; };
  const LAUFW_ERKL = '„unklar" heißt: Die PS5 meldet „Entkoppeln nicht fertig". Häufigster Grund: Ein Laufwerk war gekoppelt und wurde abgesteckt, z. B. in eine andere Konsole umgesteckt. Die App fragt außerdem ohne Laufwerks-Kennung, die Antwort ist deshalb nur ungefähr.';

  let BASIS = [];
  const PROT = new Map();
  let D = [];
  let protokolleFertig = false;
  let gescheitert = false;

  // ---------- Laden
  function status(t, fehler) { const s = $('#status'); s.textContent = t || ''; s.className = 'status' + (t ? ' an' : '') + (fehler ? ' b' : ''); }
  async function holeTeil(teil, ab) {
    const a = await fetch(`/uebersicht.json?teil=${teil}&ab=${ab}`, { credentials: 'same-origin', cache: 'no-store' });
    if (!a.ok) throw new Error(`Antwort ${a.status}`);
    return a.json();
  }
  function baue() {
    D = BASIS.map((z) => datensatz(z, PROT.has(z.id) ? protokollAuswerten(PROT.get(z.id)) : null)).sort((a, b) => b.id - a.id);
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
      const S = KARTEN.PROT_STUECK || 5, starts = [];
      for (let i = 0; i < ids.length; i += S) starts.push(i === 0 ? 0 : ids[i - 1]);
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
      const offen = [...document.querySelectorAll('details.row[open]')].map((d) => d.dataset.id);
      baue(); alles();
      offen.forEach((id) => { const d = document.querySelector(`details.row[data-id="${id}"]`); if (d) d.open = true; });
      status('');
    } catch (e) {
      gescheitert = true;
      // was schon da ist, trotzdem zeigen (offene Zeilen bleiben offen)
      if (BASIS.length) {
        const offen = [...document.querySelectorAll('details.row[open]')].map((d) => d.dataset.id);
        baue(); alles();
        offen.forEach((id) => { const d = document.querySelector(`details.row[data-id="${id}"]`); if (d) d.open = true; });
      }
      status('Laden fehlgeschlagen: ' + e.message + ` – ${PROT.size} Protokolle ausgewertet, Rest fehlt. Seite neu laden.`, true);
    }
  }
  function oeffneAnker() {
    const m = /^#m(\d+)$/.exec(location.hash);
    if (!m) return;
    let d = document.querySelector(`details.row[data-id="${m[1]}"]`);
    // Prüfung 633: liegt die Meldung im Archiv, erst "Alle" zeigen (Link aus der Benachrichtigung)
    if (!d && F.ans && D.some((r) => String(r.id) === m[1])) { F.ans = ''; $('#fAns').value = ''; liste(); d = document.querySelector(`details.row[data-id="${m[1]}"]`); }
    if (d) { d.open = true; d.scrollIntoView({ block: 'start' }); }
  }

  // ---------- Filter
  const F = { suche: '', erg: '', typ: '', ver: '', extra: null, sort: 'neu', ans: 'aktuell' };
  // NEU 07.12.2026 (da_Chris86: "unsere Seite des Feedbacks optimieren, alte Protokolle oder Feedbacks rausnehmen"): nichts löschen,
  // nur die Liste aufräumen - "Aktuell" zeigt die zwei neuesten Versionen und jedes noch offene 👎; der Rest liegt im Archiv
  // (Auswahl "Alle"). Suche, Versionsauswahl und Klick-Filter aus den Auswertungen gehen immer über alles.
  let AKTUELL = new Set();
  const imArchiv = (r) => F.ans === 'aktuell' && !F.suche && !F.ver && !F.extra && AKTUELL.size && !AKTUELL.has(r.v) && !eoOffen(r);
  const ms = (r) => +new Date(r.zeit) || 0;
  const frei = (r) => (r.prot && r.prot.freigeraeumt_gb != null ? r.prot.freigeraeumt_gb : -1);
  const LISTE_SORT = {
    neu: (a, b) => ms(b) - ms(a) || b.id - a.id,
    alt: (a, b) => ms(a) - ms(b) || a.id - b.id,
    problem: (a, b) => (a.wertung === 'gut') - (b.wertung === 'gut') || ms(b) - ms(a),
    modell: (a, b) => (TYP_REIHE[a.konsole.typ] ?? 9) - (TYP_REIHE[b.konsole.typ] ?? 9) || String(a.m || '').localeCompare(String(b.m || ''), 'de', { numeric: true }) || ms(b) - ms(a),
    fw: (a, b) => vgl(b.fw || '0', a.fw || '0') || ms(b) - ms(a),
    frei: (a, b) => frei(b) - frei(a) || ms(b) - ms(a),   /* ohne Messwert ganz unten, 0 GB davor (Codex-Prüfung 558) */
    fehler: (a, b) => b.fehler_liste.reduce((s, e) => s + (+e.anz || 1), 0) - a.fehler_liste.reduce((s, e) => s + (+e.anz || 1), 0) || ms(b) - ms(a),
  };
  // NEU 30.11.2026 (da_Chris86: "bei allen, die negativ bewertet worden sind, einen kleinen Kommentar ... ob der Fehler behoben worden ist"):
  // Vermerk des Entwicklers in der Spalte einordnung - "behoben|Text", "kein_fehler|Text" oder "offen|Text"; ohne Vermerk gilt ein 👎 als offen
  function eo(r) { const s = String(r.einordnung || ''), i = s.indexOf('|'); const k = i < 0 ? s : s.slice(0, i); return { k: ['behoben', 'kein_fehler', 'offen'].includes(k) ? k : '', t: i < 0 ? '' : s.slice(i + 1) }; }
  const eoOffen = (r) => r.wertung === 'problem' && !['behoben', 'kein_fehler'].includes(eo(r).k);
  const EO_NAME = { behoben: 'behoben', kein_fehler: 'kein Programmfehler', offen: 'offen', '': 'noch nicht eingeordnet' };
  let FILTER = new Map();
  let fz = 0;
  function passt(r, ohneArchiv) {
    if (F.erg === 'gut' && r.wertung !== 'gut') return false;
    if (F.erg === 'problem' && r.wertung !== 'problem') return false;
    if (F.erg === 'abbruch' && !(r.prot && r.prot.abgebrochen)) return false;
    if (F.erg === 'fehler' && !r.fehler_liste.length) return false;
    if (F.erg === 'eo_offen' && !eoOffen(r)) return false;
    if (F.erg === 'eo_behoben' && !(r.wertung === 'problem' && eo(r).k === 'behoben')) return false;
    if (F.typ && r.konsole.typ !== F.typ) return false;
    if (F.ver && r.v !== F.ver) return false;
    if (!ohneArchiv && imArchiv(r)) return false;
    if (F.extra && !F.extra.f(r)) return false;
    if (F.suche && !suchtext(r).includes(F.suche.toLowerCase())) return false;
    return true;
  }
  function suchtext(r) {
    const p = r.prot || {};
    return [r.id, r.m, p.modell_voll, r.fw, r.v, r.text, r.konsole.region, r.konsole.typ,
      ...(p.spiele || []).map((x) => x.name + ' ' + x.id), ...(p.ps4 || []).map((x) => x.name + ' ' + x.id),
      ...r.programme.map((x) => x.name), ...r.jb_liste, ...r.fehler_liste.map((x) => x.code + ' ' + x.code_text), eo(r).t].join(' ').toLowerCase();
  }
  // Klickbare Zeile: Filter wird hier gemerkt, im HTML steht nur eine Nummer (data-f)
  function klick(titel, f) { const k = 'f' + fz++; FILTER.set(k, { titel, f }); return `data-f="${k}"`; }
  function zeigeGefiltert(k) {
    const x = FILTER.get(k); if (!x) return;
    F.extra = x; F.suche = ''; F.erg = F.typ = F.ver = '';
    $('#suche').value = ''; $('#fErg').value = $('#fTyp').value = $('#fVer').value = '';
    tab('liste'); liste(); window.scrollTo({ top: 0 });
  }

  // ---------- Kennzahlen
  function kpis() {
    const n = D.length, gut = D.filter((r) => r.wertung === 'gut').length;
    const typ = (t) => D.filter((r) => r.konsole.typ === t).length;
    const mitFrei = D.filter((r) => r.prot && r.prot.freigeraeumt_gb != null);
    const frei = mitFrei.reduce((s, r) => s + r.prot.freigeraeumt_gb, 0);
    const abb = D.filter((r) => r.prot && r.prot.abgebrochen).length;
    const warte = protokolleFertig ? '' : ' …';
    $('#kpis').innerHTML = [
      ['Rückmeldungen', n, `${D.filter((r) => r.hat_protokoll).length} mit Protokoll`, ''],
      ['Zufriedenheit', pct(gut, n) + '%', `👍 ${gut} · 👎 ${n - gut}`, 'g'],
      ['Konsolen', `${typ('Original')} · ${typ('Slim')} · ${typ('Pro')}`, 'Original · Slim · Pro', ''],
      ['Freigeräumt gesamt', Math.round(frei).toLocaleString('de-DE') + ' GB' + warte, `bei ${mitFrei.length} Bereinigungen`, ''],
      ['Abgebrochen', abb + warte, 'Nutzer hat vor dem Löschen aufgehört', 'w'],
      ['Offene 👎', D.filter(eoOffen).length, 'offen oder nicht eingeordnet – anklicken', 'b', klick('👎 offen / nicht eingeordnet', eoOffen)],
    ].map(([l, v, s, c, k]) => `<div class="kpi${k ? ' klickbar' : ''}" ${k || ''}><div class="l">${l}</div><div class="v ${c}">${v}</div><div class="n">${s}</div></div>`).join('');
    const neu = D[0];
    $('#stand').textContent = `${n} Rückmeldungen` + (neu ? ` · neueste ${UHR_LANG.format(new Date(neu.zeit)).replace(',', '')} Uhr` : '');
  }

  // ---------- Liste
  function liste() {
    const rows = D.filter((r) => passt(r)).sort(   /* 08.12.2026: nicht filter(passt) - filter gibt die Zeilennummer als 2. Wert mit, das hob das Archiv ab Zeile 2 auf */
      LISTE_SORT[F.sort] || LISTE_SORT.neu);
    $('#aktiv').innerHTML = (F.extra ? `<span class="chip">${esc(F.extra.titel)} <button type="button" data-chip-weg="1" aria-label="Filter entfernen">×</button></span>` : '') +
      `<span class="count">${rows.length} von ${D.length} Rückmeldungen` +
      (() => { const n = D.filter((r) => imArchiv(r) && passt(r, true)).length;   /* Prüfung 633: mit den übrigen Filtern */ return n ? ` · ${n} ältere im Archiv <button type="button" class="btn" data-archiv="1">anzeigen</button>` : ''; })() + '</span>';
    $('#liste').innerHTML = rows.map((r) => {
      const p = r.prot || {};
      const nf = r.fehler_liste.reduce((s, e) => s + (+e.anz || 1), 0);
      const e = eo(r);   /* 👎 mit Vermerk: ✓ behoben · – kein Programmfehler · ! offen bzw. noch nicht eingeordnet */
      const erg = r.wertung === 'gut' ? '<span class="pill g">👍</span>'
        : `<span class="pill ${e.k === 'behoben' ? 'g' : e.k === 'kein_fehler' ? 'n' : 'b'}" title="${esc(EO_NAME[e.k] + (e.t ? ': ' + e.t : ''))}">👎${e.k === 'behoben' ? '✓' : e.k === 'kein_fehler' ? '–' : '!'}</span>`;
      return `<details class="row" data-id="${r.id}" id="m${r.id}"><summary>
        <span class="sid">#${r.id}</span>${zeitZelle(r.zeit)}${erg}<span>${esc(r.v || '–')}</span>
        <span class="km"><b>${esc(r.konsole.typ)}</b> <span class="sm">${esc(p.modell_voll || r.m || '')} · ${esc(r.konsole.region_kurz)}</span></span>
        <span class="sm hm">FW ${esc(r.fw || '?')}</span>
        <span class="sm hm">${r.art === 'komplett' ? 'Alles' : r.art === 'auswahl' ? 'Auswahl' : '–'}${p.abgebrochen ? ' · <span class="w">Abbruch</span>' : ''}</span>
        <span class="num hm">${fmtGB(p.freigeraeumt_gb)}</span>
        <span class="num hm ${nf ? 'b' : ''}">${nf ? nf + ' F' : ''}</span></summary><div class="body"></div></details>`;
    }).join('') || '<div class="hint">Keine Rückmeldung passt zum Filter.</div>';
  }
  document.addEventListener('toggle', (e) => {
    const d = e.target;
    if (d.matches && d.matches('details.row') && d.open) {
      const b = d.querySelector('.body');
      if (!b.dataset.ok) { const r = D.find((x) => String(x.id) === d.dataset.id); if (r) { b.innerHTML = detail(r); b.dataset.ok = '1'; } }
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
      ['Sprache PS5', z(r.sl)], ['Sprache Gerät', z(r.gl)]])}${k.laufwerk === 'unklar' ? `<div class="sm" style="margin-top:6px">${LAUFW_ERKL}</div>` : ''}</div>`;
    h += `<div class="box"><h4>Jailbreak &amp; Programme</h4>${kv([['Einstieg', z(r.jb_liste.join(', '))], ['Bedienung', z(r.bt_text)], ['ShadowMount', z(r.sm_text)]])}
      <div style="margin-top:7px" class="tags">${r.programme.map((x) => `<span class="tag ${x.quellen.includes('Kachel') ? 'k' : x.quellen.includes('lief') ? 'l' : 'o'}" title="${esc(x.quellen.join(', '))}">${esc(x.name)}</span>`).join('') || `<span class="sm">${r.hat_protokoll && !protokolleFertig ? 'Protokoll wird geladen …' : 'keine erkannt'}</span>`}</div>
      <div class="sm" style="margin-top:5px">blau = mit Kachel · grün = lief gerade · gelb = nur Ordner/Daten</div></div>`;
    h += `<div class="box"><h4>Bereinigung</h4>${kv([['Eingegangen', esc(eingang(r.zeit))], ['Art', r.art === 'komplett' ? 'Alles bereinigen' : r.art === 'auswahl' ? 'Selbst auswählen' : '–'],
      ['Fassung', r.b === 't' ? 'Test (löscht nie)' : 'normal'], ['Version', esc(r.v) + (r.bd ? ` <span class="sm">Bau ${esc(r.bd)}</span>` : '')],
      ['Gefunden', z(r.n)], ['Ausgewählt', r.g != null ? esc(r.g) + (p.ausgewaehlt_gb != null ? ` (${fmtGB(p.ausgewaehlt_gb)})` : '') : null],
      ['Freigeräumt', p.freigeraeumt_gb != null ? `${fmtGB(p.freigeraeumt_gb)} · ${(p.dateien || 0).toLocaleString('de-DE')} Dateien · ${(p.ordner || 0).toLocaleString('de-DE')} Ordner` : null],
      ['Abgebrochen', p.abgebrochen || r.ab ? '<span class="w">ja</span>' : 'nein'], ['Laut App geklappt', r.ok == null ? null : r.ok ? 'ja' : '<span class="b">nein</span>'],
      ['Fehler', z(r.f)], ['Nur teilweise', r.p || null], ['PS4-Schutz', r.ps || null], ['Nicht lesbar', r.u || null]])}
      ${r.bereiche ? `<div class="tags" style="margin-top:7px">${Object.entries(r.bereiche).map(([a, b]) => `<span class="tag">${esc(a)} ${esc(b)}</span>`).join('')}</div>` : ''}</div>`;
    if (r.fehler_liste.length || r.hb_liste.length || r.uz_liste.length || (p.ablauf_fehler || []).length) {
      h += `<div class="box full"><h4>Fehler</h4><ul class="plain">${r.fehler_liste.map((e) => `<li><b>${esc(e.code_text)}</b> <span class="sm">· ${esc(e.schritt)} · ${esc(e.art)}${e.ort ? ' · ' + esc(e.ort) : ''} · Code ${esc(e.code)}</span> ×${esc(e.anz)}</li>`).join('')}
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

  // ---------- Tabellen
  function gruppe(fn) { const m = new Map(); for (const r of D) for (const k of [].concat(fn(r) ?? [])) { if (k == null || k === '') continue; if (!m.has(k)) m.set(k, []); m.get(k).push(r); } return m; }
  function stat(rs) { rs = rs.filter((r) => !(r.wertung === 'problem' && eo(r).k === 'kein_fehler')); const n = rs.length, g = rs.filter((r) => r.wertung === 'gut').length; return { n, g, b: n - g, p: pct(g, n) }; }   /* NEU 30.11.2026: 👎 ohne Programmfehler zählt nicht (da_Chris86 29.11., #360) */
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
    return `<tr class="click" ${klick(name, f)}><td>${esc(name)}</td><td class="num">${s.n}</td><td class="num g">${s.g}</td><td class="num b">${s.b}</td><td style="width:120px">${balken(s.p)}<span class="sm">${s.p}%</span></td></tr>`;
  }
  const SK = ['Meldungen', '👍', '👎', 'Zufrieden'];
  const wartet = () => (protokolleFertig ? '' : '<div class="hint">Die Protokolle werden noch geladen – Angaben daraus fehlen noch.</div>');

  function konsolen() {
    const typen = ['Original', 'Slim', 'Pro'];
    let h = `<div class="hint">Die Modellnummer verrät Typ, Bauform und Verkaufsregion. „Verkauft für" ist die Region, für die Sony die Konsole gebaut hat, nicht der Wohnort. Ob ein Laufwerk dran ist, kommt bei Original aus der Nummer, bei Slim und Pro aus der Kopplung.</div>`;
    h += `<div class="typ">${typen.map((t) => {
      const rs = D.filter((r) => r.konsole.typ === t), s = stat(rs), f = rs.reduce((a, r) => a + (r.f || 0), 0), scan = avg(rs.map((r) => r.t));
      return `<div class="t" ${klick('Konsole: ' + t, (r) => r.konsole.typ === t)}><div style="display:flex;justify-content:space-between"><b>${t}</b><span class="sm">${s.n} Meldungen</span></div>
        <div class="big ${s.p >= 95 ? 'g' : s.p < 88 ? 'b' : ''}">${s.p}%</div><div class="sm">zufrieden</div>
        <div class="row2"><span>Fehler gesamt</span><b>${f}</b></div><div class="row2"><span>ø Nachschauen</span><b>${scan != null ? scan.toFixed(1) + ' s' : '–'}</b></div></div>`;
    }).join('')}</div><div style="height:12px"></div>`;
    const tab2 = (titel, cap, id, kopf, fn, start) => { const m = gruppe(fn), arten = start === 'typ' ? ['typ', ...SORT_STAT] : SORT_STAT; return `<div class="card">${kopfzeile(titel, cap, sortWahl(id, arten, 'konsolen'))}${tabelle(id, [kopf, ...SK], sortiere(id, m, arten).map(([k, rs]) => statZeile(k, rs, (r) => fn(r) === k)))}</div>`; };
    h += `<div class="grid2">${tab2('Typ und Bauform', 'Welche Bauform läuft wie gut', 'tb', 'Typ · Bauform', (r) => r.konsole.typ + ' · ' + r.konsole.bauform, 'typ')}${tab2('Verkaufsregion', 'Für welche Region die Konsole gebaut wurde', 'tr', 'Region', (r) => r.konsole.region)}</div>`;
    h += `<div class="grid2">${tab2('Laufwerk', esc(LAUFW_ERKL), 'tl', 'Typ · Laufwerk', (r) => r.konsole.typ + ' · ' + r.konsole.laufwerk, 'typ')}${tab2('Ausgabe ab Werk', 'Disc Edition oder Digital Edition, aus der vollen Modellnummer', 'ta', 'Typ · Ausgabe', (r) => r.konsole.typ + ' · ' + r.konsole.ausgabe, 'typ')}</div>`;
    const mod = gruppe((r) => r.m);
    const artenM = ['typ', ...SORT_STAT];
    h += `<div class="card">${kopfzeile('Alle Modelle', 'Klick zeigt die Rückmeldungen', sortWahl('tm', artenM, 'konsolen'))}${tabelle('tm', ['Modell', 'Typ', 'Bauform', 'Verkauft für', ...SK], sortiere('tm', mod, artenM).map(([k, rs]) => {
      const kk = rs[0].konsole, s = stat(rs);
      return `<tr class="click" ${klick('Modell ' + k, (r) => r.m === k)}><td><b>${esc(k)}</b></td><td>${esc(kk.typ)}</td><td class="sm">${esc(kk.bauform)}</td><td class="sm">${esc(kk.region)}</td><td class="num">${s.n}</td><td class="num g">${s.g}</td><td class="num b">${s.b}</td><td style="width:120px">${balken(s.p)}<span class="sm">${s.p}%</span></td></tr>`;
    }))}</div>`;
    $('#p-konsolen').innerHTML = h;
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
        <button type="button" class="btn" style="margin-top:6px" ${klick('Fehler: ' + x.e.code_text + ' (' + x.e.schritt + ' · ' + x.e.art + ')', (r) => r.fehler_liste.some((e) => e.key === x.e.key))}>Diese ${rs.length} Rückmeldungen zeigen</button></div></details>`;
    }).join('') || '<span class="sm">noch keine</span>';
    h += '</div>';
    const ab = D.filter((r) => r.prot && r.prot.abgebrochen), grs = gruppe((r) => r.gr_text);
    h += `<div class="grid2"><div class="card"><h3>Abgebrochen</h3><p class="cap">Nutzer hat vor dem Löschen aufgehört · ${ab.length} mal</p>${tabelle('tab', ['Konsole', 'Anzahl'], ['Original', 'Slim', 'Pro'].map((t) => `<tr class="click" ${klick('Abgebrochen · ' + t, (r) => r.prot && r.prot.abgebrochen && r.konsole.typ === t)}><td>${t}</td><td class="num">${ab.filter((r) => r.konsole.typ === t).length}</td></tr>`))}</div>
      <div class="card">${kopfzeile('👎 Was laut Nutzer nicht ging', 'Tipp bei negativer Rückmeldung (ab 1.3)', sortWahl('tg', ['viel', 'az'], 'fehler'))}${tabelle('tg', ['Grund', 'Anzahl'], sortiere('tg', grs, ['viel', 'az']).map(([k, rs]) => `<tr class="click" ${klick('👎 ' + k, (r) => r.gr_text === k)}><td>${esc(k)}</td><td class="num">${rs.length}</td></tr>`))}</div></div>`;
    $('#p-fehler').innerHTML = wartet() + h;
  }

  function spiele() {
    const p4 = new Map(), p5 = new Map();
    const dazu = (m, s, r) => { if (!m.has(s.id)) m.set(s.id, { name: s.name, rs: new Set(), ort: new Map() }); const x = m.get(s.id); x.rs.add(r); x.ort.set(s.ort, (x.ort.get(s.ort) || 0) + 1); };
    for (const r of D) { const p = r.prot; if (!p) continue; p.ps4.forEach((s) => dazu(p4, s, r)); p.spiele.forEach((s) => dazu(p5, s, r)); }
    const zeile = (id, x) => `<tr class="click" ${klick(x.name, (r) => r.prot && (r.prot.ps4.some((s) => s.id === id) || r.prot.spiele.some((s) => s.id === id)))}><td>${esc(x.name)}</td><td class="sm">${esc(id)}</td><td class="num">${x.rs.size}</td><td class="sm">${[...x.ort].map(([o, n]) => `${esc(o)} ${n}`).join(', ')}</td></tr>`;
    const AS = ['viel', 'az', 'za'];
    const sortiert = (id, m, f) => sortiere(id, [...m].filter(([k]) => f(k)), AS);
    const s5 = sortiert('t5', p5, (id) => !isHB(id)), sh = sortiert('th', p5, isHB), s4 = sortiert('t4', p4, () => true);
    const sw = (id) => sortWahl(id, AS, 'spiele');
    let h = `<div class="hint">Spiele kennen wir nur, soweit sie im Protokoll stehen: die PS4-Spieleliste und alle Spiele, die gelöscht oder deren Kachel entfernt wurde. Ein Spiel, das niemand angefasst hat, taucht nicht auf. „Konsolen" heißt: auf so vielen Konsolen gesehen.</div>`;
    h += `<div class="grid2"><div class="card">${kopfzeile('PS5-Spiele', s5.length + ' verschiedene', sw('t5'))}${tabelle('t5', ['Spiel', 'Kennung', 'Konsolen', 'wo'], s5.map(([id, x]) => zeile(id, x)))}</div>
      <div class="card">${kopfzeile('PS4-Spiele', s4.length + ' verschiedene', sw('t4'))}${tabelle('t4', ['Spiel', 'Kennung', 'Konsolen', 'wo'], s4.map(([id, x]) => zeile(id, x)))}</div></div>`;
    h += `<div class="card">${kopfzeile('Homebrew als Spiel eingebunden', 'Programme, die über ShadowMount wie ein Spiel laufen (Kennung FAKE… oder PPSA99…)', sw('th'))}${tabelle('th', ['Programm', 'Kennung', 'Konsolen', 'wo'], sh.map(([id, x]) => zeile(id, x)))}</div>`;
    $('#p-spiele').innerHTML = wartet() + h;
  }

  function programme() {
    const pm = gruppe((r) => r.programme.map((x) => x.name));
    const quel = (rs, name) => { const c = {}; rs.forEach((r) => { const p = r.programme.find((x) => x.name === name); (p ? p.quellen : []).forEach((q) => { c[q] = (c[q] || 0) + 1; }); }); return Object.entries(c).map(([q, n]) => `${q} ${n}`).join(', '); };
    let h = `<div class="hint">Programme kommen aus vier Quellen: Kachel im Menü, lief gerade (beim Senden oder vor dem Löschen beendet), Ordner ohne Kachel, private Daten eines Programms. Pro Konsole wird jedes Programm einmal gezählt.</div>`;
    h += `<div class="card">${kopfzeile('Programme', pm.size + ' verschiedene · auf wie vielen Konsolen gesehen', sortWahl('tp', ['viel', 'wenig', 'az', 'za'], 'programme'))}${tabelle('tp', ['Programm', 'Konsolen', 'Anteil', 'woher bekannt'], sortiere('tp', pm, ['viel', 'wenig', 'az', 'za']).map(([k, rs]) => `<tr class="click" ${klick('Programm: ' + k, (r) => r.programme.some((x) => x.name === k))}><td><b>${esc(k)}</b></td><td class="num">${rs.length}</td><td style="width:110px">${balken(pct(rs.length, D.length), 'a')}</td><td class="sm">${esc(quel(rs, k))}</td></tr>`))}</div>`;
    const einfach = (id, t, fn, cap) => { const m = gruppe(fn); return `<div class="card">${kopfzeile(t, cap, sortWahl(id, SORT_STAT, 'programme'))}${tabelle(id, ['', ...SK], sortiere(id, m, SORT_STAT).map(([k, rs]) => statZeile(k, rs, (r) => [].concat(fn(r) ?? []).includes(k))))}</div>`; };
    h += `<div class="grid2">${einfach('tj', 'Jailbreak-Einstieg', (r) => r.jb_liste)}${einfach('tz', 'Zusatzspeicher', (r) => (r.speicher == null ? null : r.speicher.length ? r.speicher.join(' + ') : 'keiner'))}</div>`;
    h += `<div class="grid2">${einfach('ts', 'ShadowMount beim Nachschauen', (r) => r.sm_text)}${einfach('tbt', 'Bedienung', (r) => r.bt_text, 'wird ab 1.4 erfasst')}</div>`;
    $('#p-programme').innerHTML = wartet() + h;
  }

  function versionen() {
    const vk = (r) => (r.v || '?') + (r.b === 't' ? ' · Test-Fassung' : '');
    const v = gruppe(vk), fw = gruppe((r) => r.fw), tf = gruppe((r) => r.konsole.typ + ' · FW ' + r.fw);
    const AV = ['neu', 'alt', ...SORT_STAT.filter((x) => x !== 'az' && x !== 'za')];
    let h = `<div class="grid2"><div class="card">${kopfzeile('Versionen', 'Wird es mit jeder Version besser?', sortWahl('tv', AV, 'versionen'))}${tabelle('tv', ['Version', ...SK], sortiere('tv', v, AV).map(([k, rs]) => statZeile(k, rs, (r) => vk(r) === k)))}</div>`;
    h += `<div class="card">${kopfzeile('Firmware', 'Auf welchem Stand sind die Konsolen', sortWahl('tf', AV, 'versionen'))}${tabelle('tf', ['Firmware', ...SK], sortiere('tf', fw, AV).map(([k, rs]) => statZeile('FW ' + k, rs, (r) => r.fw === k)))}</div></div>`;
    const AX = ['typfw', ...SORT_STAT.filter((x) => x !== 'az' && x !== 'za')];
    h += `<div class="card">${kopfzeile('Konsole × Firmware', 'Wo häufen sich Probleme', sortWahl('tx', AX, 'versionen'))}${tabelle('tx', ['Konsole · Firmware', ...SK], sortiere('tx', tf, AX).map(([k, rs]) => statZeile(k, rs, (r) => r.konsole.typ + ' · FW ' + r.fw === k)))}</div>`;
    $('#p-versionen').innerHTML = h;
  }

  function leistung() {
    const typen = ['Original', 'Slim', 'Pro'];
    const z = (f, d = 0, e = '') => typen.map((t) => { const a = avg(D.filter((r) => r.konsole.typ === t).map(f)); return `<td class="num">${a == null ? '–' : a.toFixed(d) + e}</td>`; }).join('');
    let h = `<div class="card"><h3>Leistung je Konsole</h3><p class="cap">Durchschnitt aus allen Rückmeldungen mit Messwert</p><table><thead><tr><th></th>${typen.map((t) => `<th class="num">${t}</th>`).join('')}</tr></thead><tbody>
      <tr><td>Start bis erstes Bild</td>${z((r) => r.prot && r.prot.zeit_start, 0, ' ms')}</tr>
      <tr><td>Nachschauen</td>${z((r) => r.t, 1, ' s')}</tr>
      <tr><td>Tastendruck bis Bild</td>${z((r) => r.prot && r.prot.zeit_taste, 0, ' ms')}</tr>
      <tr><td>Bild zeichnen</td>${z((r) => r.prot && r.prot.zeit_bild, 0, ' ms')}</tr>
      <tr><td>Höchster Speicher</td>${z((r) => r.mb, 0, ' MB')}</tr>
      <tr><td>Gefundene Einträge</td>${z((r) => r.n, 0)}</tr>
      <tr><td>Freigeräumt pro Bereinigung</td>${z((r) => r.prot && r.prot.freigeraeumt_gb, 1, ' GB')}</tr></tbody></table></div>`;
    const stufen = [['unter 1 GB', 0, 1], ['1–10 GB', 1, 10], ['10–100 GB', 10, 100], ['100–500 GB', 100, 500], ['über 500 GB', 500, 1e12]];
    const fr = D.filter((r) => r.prot && r.prot.freigeraeumt_gb != null);
    h += `<div class="grid2"><div class="card"><h3>Wie viel wird freigeräumt</h3><p class="cap">${fr.length} Bereinigungen</p>${tabelle('tfr', ['Menge', 'Bereinigungen', ''], stufen.map(([n, a, b]) => { const rs = fr.filter((r) => r.prot.freigeraeumt_gb >= a && r.prot.freigeraeumt_gb < b); return `<tr class="click" ${klick('Freigeräumt ' + n, (r) => r.prot && r.prot.freigeraeumt_gb != null && r.prot.freigeraeumt_gb >= a && r.prot.freigeraeumt_gb < b)}><td>${n}</td><td class="num">${rs.length}</td><td style="width:140px">${balken(pct(rs.length, fr.length), 'a')}</td></tr>`; }))}</div>`;
    h += `<div class="card"><h3>Auffällig langsam</h3><p class="cap">Nachschauen über 60 Sekunden oder Speicherbremse</p>${tabelle('tla', ['', 'Anzahl'], [
      `<tr class="click" ${klick('Nachschauen über 60 s', (r) => r.t > 60)}><td>Nachschauen über 60 s</td><td class="num">${D.filter((r) => r.t > 60).length}</td></tr>`,
      `<tr class="click" ${klick('Speicherbremse aktiv', (r) => r.sb)}><td>Speicherbremse aktiv</td><td class="num">${D.filter((r) => r.sb).length}</td></tr>`])}</div></div>`;
    $('#p-leistung').innerHTML = wartet() + h;
  }

  // ---------- Reiter, Bedienung
  function tab(t) {
    document.querySelectorAll('#tabs button').forEach((b) => b.classList.toggle('on', b.dataset.t === t));
    document.querySelectorAll('.panel').forEach((p) => p.classList.toggle('on', p.id === 'p-' + t));
  }
  function alles() {
    FILTER = new Map(); fz = 0;
    const vers = [...new Set(D.map((r) => r.v).filter(Boolean))].sort((a, b) => vgl(b, a));
    // Prüfung 633: nur Versionen mit mindestens 3 Meldungen - eine einzelne Meldung mit erfundener Nummer schiebt nichts ins Archiv
    const anz = new Map(); D.forEach((r) => { if (r.v) anz.set(r.v, (anz.get(r.v) || 0) + 1); });
    const fest = vers.filter((v) => anz.get(v) >= 3).slice(0, 2);
    // 08.12.2026 (da_Chris86: #1166 fehlte unter Aktuell): eine frisch veröffentlichte Version mit noch weniger als 3 Meldungen gehört
    // trotzdem zu Aktuell - alles, was neuer ist als die neueste Version mit 3 Meldungen (schiebt selbst nichts ins Archiv)
    AKTUELL = new Set([...(fest.length ? vers.filter((v) => vgl(v, fest[0]) > 0) : []), ...fest]);
    const fv = $('#fVer'), alt = fv.value;
    fv.innerHTML = '<option value="">alle Versionen</option>' + vers.map((v) => `<option value="${esc(v)}">Version ${esc(v)}</option>`).join('');
    fv.value = alt;
    // ein aktiver Klick-Filter behält seine Bedingung (die Funktion), nur die Nummer ist neu
    kpis(); liste(); konsolen(); fehler(); spiele(); programme(); versionen(); leistung();
  }
  document.addEventListener('click', (e) => {
    const el = e.target.closest('[data-f],[data-mehr],[data-chip-weg],[data-archiv],#tabs button');
    if (!el) return;
    if (el.matches('#tabs button')) tab(el.dataset.t);
    else if (el.dataset.archiv) { F.ans = ''; $('#fAns').value = ''; liste(); }
    else if (el.dataset.chipWeg) { F.extra = null; liste(); }
    else if (el.dataset.mehr) mehr(el);
    else if (el.dataset.f) { e.preventDefault(); zeigeGefiltert(el.dataset.f); }
  });
  $('#suche').addEventListener('input', (e) => { F.suche = e.target.value.trim(); liste(); });
  $('#fAns').addEventListener('change', (e) => { F.ans = e.target.value; liste(); });
  $('#fErg').addEventListener('change', (e) => { F.erg = e.target.value; liste(); });
  $('#fTyp').addEventListener('change', (e) => { F.typ = e.target.value; liste(); });
  $('#fVer').addEventListener('change', (e) => { F.ver = e.target.value; liste(); });
  $('#fSort').addEventListener('change', (e) => { F.sort = LISTE_SORT[e.target.value] ? e.target.value : 'neu'; liste(); });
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
