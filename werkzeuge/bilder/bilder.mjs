// Bilder für README und Anleitungen: Aufnahmen der Seite aus der Demo (docs/demo) und die großen Bilder daraus.
//   python3 werkzeuge/demo/demo_bauen.py && node werkzeuge/bilder/bilder.mjs
// Braucht macOS mit Google Chrome und Node ab 22. Schrift: Montserrat aus dem Projekt. rocket_*.png stammen aus dem Repo Rocket-R58.
import fs from "node:fs"; import path from "node:path"; import { fileURLToPath, pathToFileURL } from "node:url";
import { browser } from "./chrome.mjs";
const REPO = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "../.."), ZIEL = path.join(REPO, "docs/bilder"), DEMO = pathToFileURL(path.join(REPO, "docs/demo/index.html")).href;
const r = f => pathToFileURL(path.join(ZIEL, f)).href;

// ---------------------------------------------------------------- Seite der Waage
const auf = u => `document.querySelector('[data-u=${u}]').click();document.activeElement.blur();`;
const SEITEN = [["seite_wiegen", "sek=33", ""], ["seite_aus", "aus&sek=1", ""], ["seite_wlan", "ein&sek=1", "document.querySelector('#l button').click();document.activeElement.blur();"],
  ["seite_wlan_verbunden", "sek=1", auf("uw")], ["seite_name", "sek=1", auf("un")], ["seite_software", "sek=1", auf("uu") + "document.getElementById('ui').click();"]];
const a = await browser(390, 844, 2);
for (const [n, w, tun] of SEITEN) {
  await a.geh("about:blank", 50); await a.geh(`${DEMO}?${w}`, 1200);
  await a.js(`document.body.style.paddingTop='58px';${tun}1`); await a.warte(300);
  await a.bild(path.join(ZIEL, n + ".png"));
}
await a.zu();

// ---------------------------------------------------------------- Gezeichnete Waage: Anzeige mit Timer links und Gewicht rechts
const SEG = { 0: "abcdef", 1: "bc", 2: "abged", 3: "abgcd", 4: "fgbc", 5: "afgcd", 6: "afgedc", 7: "abc", 8: "abcdefg", 9: "abcdfg" };
const BALKEN = { a: "M4 0H24L20 5H8Z", d: "M8 43H20L24 48H4Z", g: "M7 21.5H21L24 24L21 26.5H7L4 24Z", f: "M3 1L7 6V20L3 23Z", b: "M25 1L21 6V20L25 23Z", e: "M3 25L7 28V42L3 47Z", c: "M25 25L21 28V42L25 47Z" };
const ziffern = (t, x, y) => { let s = ""; for (const z of t) { if (z === ":") { s += `<circle cx="${x + 4}" cy="${y + 16}" r="2.6"/><circle cx="${x + 4}" cy="${y + 33}" r="2.6"/>`; x += 14; continue; } if (z === ".") { s += `<circle cx="${x - 2}" cy="${y + 46}" r="2.8"/>`; x += 5; continue; }
  s += `<g transform="translate(${x} ${y})">${[...SEG[z]].map(b => `<path d="${BALKEN[b]}"/>`).join("")}</g>`; x += 36; } return s; };
const waage = (zeit, gramm) => `<svg viewBox="0 0 460 420" width="460" height="420"><defs><linearGradient id="o" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#2b2523"/><stop offset="1" stop-color="#0d0a09"/></linearGradient></defs>
  <rect x="6" y="14" width="448" height="400" rx="34" fill="#050302"/><rect x="6" y="4" width="448" height="396" rx="34" fill="url(#o)" stroke="#6b4a36" stroke-width="2"/>
  <circle cx="230" cy="158" r="92" fill="#1a1412" stroke="#3a2a20"/><path d="M168 158a62 62 0 1 0 124 0 62 62 0 1 0-124 0" fill="#f8ecd6"/><path d="M180 158a50 50 0 1 0 100 0 50 50 0 1 0-100 0" fill="#7a3d17"/><path d="M288 140q46-4 46 20t-46 18" fill="none" stroke="#f8ecd6" stroke-width="13"/>
  <rect x="30" y="288" width="400" height="86" rx="16" fill="#080504"/><g fill="#fff4e2" style="filter:drop-shadow(0 0 5px #ffd9a0aa)">${ziffern(zeit, 62, 307)}${ziffern(gramm, 268, 307)}</g></svg>`;

// ---------------------------------------------------------------- Große Bilder
const SCHRIFT = r("Montserrat-Medium.ttf");
const CSS = `*{box-sizing:border-box}body{margin:0;width:1600px;height:640px;overflow:hidden;background:radial-gradient(70% 110% at 74% 50%,#3a1d0c 0,#1c0e07 55%,#0f0704 100%);color:#f8ecd6;font-family:Montserrat,sans-serif;display:flex;align-items:center}
.t{width:620px;padding-left:82px;flex:none}h1{font-size:54px;line-height:1.1;font-weight:600;margin:0;letter-spacing:-.5px}h1 b{color:#f0a650;font-weight:600}p{font-size:25px;line-height:1.5;color:#cbb8a0;margin:26px 0 0;font-weight:500}
.g{flex:1;height:100%;display:flex;align-items:center;justify-content:center;gap:44px;padding-right:40px}
.h{height:572px;border-radius:46px;border:2px solid #6b4a36;padding:9px;background:#0b0503;box-shadow:0 30px 60px #000a;flex:none}.h img{height:100%;border-radius:36px;display:block}
.d{height:500px;border-radius:34px;border:2px solid #6b4a36;padding:12px;background:#0b0503;box-shadow:0 30px 60px #000a;flex:none}.d img{height:100%;border-radius:20px;display:block}
.w{filter:drop-shadow(0 30px 40px #000a);flex:none}`;
const h = f => `<div class="h"><img src="${r(f)}"></div>`, d = f => `<div class="d"><img src="${r(f)}"></div>`, w = (z, g) => `<div class="w">${waage(z, g)}</div>`;
const seite = (t, p, g) => `<!DOCTYPE html><meta charset="utf-8"><style>@font-face{font-family:Montserrat;font-weight:500 700;src:url("${SCHRIFT}")}${CSS}</style><div class="t"><h1>${t}</h1><p>${p}</p></div><div class="g">${g}</div>`;
const BILDER = {
  banner: ["Timemore-Waage,<br><b>jetzt mit WLAN</b>", "Ein kleiner ESP32 liest die Anzeige mit. Zum Nachbauen und Mitmachen.", w("0:27", "32.4") + h("seite_wiegen.png")],
  zeig_rocket: ["Hebel hoch.<br><b>Brew by Weight.</b>", "Die Waage meldet jedes Gewicht an die Rocket R58. Beim Zielgewicht stoppt die Pumpe.", h("rocket_app.png") + d("rocket_display.png")],
  zeig_wlan: ["Einmal verbinden.<br><b>Fertig.</b>", "Die Waage öffnet ihr eigenes WLAN. Netz antippen, Kennwort eingeben.", h("seite_wlan.png") + h("seite_wlan_verbunden.png")],
  zeig_updates: ["Wird besser.<br><b>Ohne Schraubenzieher.</b>", "Neue Software kommt über WLAN, direkt aus dem Browser.", h("seite_software.png") + h("seite_name.png")],
};
const b = await browser(1600, 640, 1);
for (const [n, x] of Object.entries(BILDER)) {
  const f = path.join(ZIEL, `.seite${process.pid}.html`);
  fs.writeFileSync(f, seite(...x)); await b.geh(pathToFileURL(f).href, 150);
  await b.js("Promise.all([document.fonts.ready,...[...document.images].map(i=>i.decode())]).then(()=>1)");
  await b.bild(path.join(ZIEL, n + ".png")); fs.unlinkSync(f);
}
await b.zu(); console.log("fertig");
