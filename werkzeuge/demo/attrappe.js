// Spielt die Waage nach, damit ihre Seite ohne Waage läuft. Alle Werte sind erfunden.
// Ersetzt WebSocket (/snapshot) und fetch (/stand, /wlan, …), sonst ist es dieselbe Seite wie auf der Waage.
// Für Bilder: ?sek=40 zeigt sofort 40 s Verlauf und hält dort an, ?ein öffnet die Einrichtung, ?aus eine ausgeschaltete Waage.
{
  const wahl = new URLSearchParams(location.search), echt = Date.now.bind(Date);
  const RUNDE = 56, stand = { name: 'Waage', adresse: 'http://waage.local', ip: '192.0.2.10', wlan: 'Zuhause', empfang: -58, einrichtung: false, probe: null, fassung: 'FASSUNG', modell: 'MODELL', update: false, freigabe: false, sparen: false, sucht: false, netze: ['Zuhause', 'Gartenhaus', 'Gast'] };
  if (wahl.has('ein')) Object.assign(stand, { wlan: '', ip: '', empfang: 0, einrichtung: true });
  let an = !wahl.has('aus'), null_g = 0, nr = 0, ws = null;
  // Ein Bezug: leer, Tropfen, Fluss, Nachtropfen, Tasse weg
  const kaffee = t => { t %= RUNDE; const x = t - 13; return x <= 0 || t > RUNDE - 5 ? 0 : x < 4 ? x * x * 0.225 : x < 21 ? 3.6 + (x - 4) * 1.8 : 34.2 + 1.8 * (1 - Math.exp(21 - x)); };
  const satz = t => an ? { grams: +(kaffee(t) - null_g).toFixed(1), ms: Math.round(t * 1000), nr: ++nr, ok: true } : { grams: null, ms: Math.round(t * 1000), nr: ++nr, ok: false, grund: 'aus' };
  const start = echt();
  window.WebSocket = class {
    constructor() {
      this.readyState = 0; ws = this;
      setTimeout(() => {
        this.readyState = 1; this.onopen();
        if (wahl.has('sek')) {
          const bis = +wahl.get('sek'), jetzt = echt();
          for (let t = 0; t <= bis; t += 0.25) { Date.now = () => jetzt - (bis - t) * 1000; this.sag(satz(t)); }
          Date.now = () => jetzt; dispatchEvent(new Event('resize')); return;
        }
        const takt = () => { this.sag(satz((echt() - start) / 1000)); setTimeout(takt, an ? 250 : 1000); }; takt();
      }, 150);
    }
    sag(o) { this.onmessage({ data: JSON.stringify(o) }); }
    send(b) {
      const t = (echt() - start) / 1000;
      if (b == 'tare') { if (!an) return this.sag({ type: 'error', cmd: b, grund: 'aus' }); null_g = kaffee(t); }
      if (b == 'an') setTimeout(() => { an = true; null_g = 0; }, 3000);
      if (b == 'aus') setTimeout(() => { an = false; }, 2500);
      this.sag({ type: 'ok', cmd: b });
    }
  };
  const gut = o => ({ ok: true, json: async () => o, text: async () => 'ok' }), nein = t => ({ ok: false, text: async () => t });
  window.fetch = async (u, o) => {
    if (u == '/stand') return gut(structuredClone(stand));
    if (u == '/wlan') { const n = o.body.split('\n')[0]; stand.probe = 'laeuft'; setTimeout(() => Object.assign(stand, { wlan: n, empfang: -58, probe: null, einrichtung: false }), 2000); return gut(); }
    if (u == '/name') { stand.name = o.body; return gut(); }
    if (u == '/suchen') { stand.sucht = true; setTimeout(() => { stand.sucht = false; }, 2500); return gut(); }
    if (u == '/vergessen') { Object.assign(stand, { wlan: '', empfang: 0 }); return gut(); }
    if (u == '/sparen') { stand.sparen = o.body == '1'; return gut(); }
    if (u == '/freigeben') { an = true; stand.freigabe = true; setTimeout(() => Object.assign(stand, { freigabe: false, update: true }), 4000); return gut(); }   // die Waage wartet hier auf zweimal Drücken
    return nein('In der Demo nicht möglich');
  };
}
