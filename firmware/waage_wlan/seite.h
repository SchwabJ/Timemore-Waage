const char SEITE[] = R"HTML(<!doctype html><html lang="de"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover"><meta name="theme-color" content="#150D09"><title>Waage</title>
<style>:root{color-scheme:dark;--g:#150D09;--f:#231710;--o:#2A1B12;--l:#3A2619;--d:#34241A;--t:#FFF0DA;--s:#B8A089;--k:#EBA64F;--r:#F27B63;--z:"Avenir Next",Avenir,-apple-system,"Helvetica Neue",sans-serif}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}[hidden]{display:none!important}
body{margin:0 auto;max-width:520px;padding:calc(20px + env(safe-area-inset-top)) 16px calc(32px + env(safe-area-inset-bottom));background:var(--g);color:var(--t);font:17px/1.35 -apple-system,BlinkMacSystemFont,system-ui,sans-serif;font-variant-numeric:tabular-nums}
h1{font:700 min(48px,12.5vw)/1.12 var(--z);letter-spacing:-.03em;margin:8px 4px 0;overflow-wrap:anywhere}#z{margin:4px 4px 20px;color:var(--s);min-height:23px}
h2{font-size:13px;font-weight:700;letter-spacing:.12em;text-transform:uppercase;color:var(--s);margin:28px 16px 8px}
.c{background:linear-gradient(180deg,var(--o),var(--f));box-shadow:inset 0 0 0 1px var(--l);border-radius:26px;overflow:hidden}
#w{padding:18px 16px 12px;text-align:center}#g{font:700 min(104px,27vw)/1.05 var(--z);letter-spacing:-.04em;white-space:nowrap}#g.a{color:var(--s)}#e{color:var(--s);margin-bottom:12px}
svg{display:block;width:100%}#c text{font-size:13px;fill:var(--s)}#c path{stroke:var(--l);fill:none}#c #k{stroke:var(--k);stroke-width:3;stroke-linejoin:round;stroke-linecap:round}
button,input{font:inherit;color:inherit}button{cursor:pointer}button:active{filter:brightness(1.15)}button:disabled{opacity:.5;cursor:default}:focus-visible{outline:2px solid var(--k);outline-offset:2px}
.b{display:flex;align-items:center;justify-content:center;width:100%;min-height:58px;padding:0 10px;border:0;border-radius:29px;font-weight:700;background:linear-gradient(180deg,var(--o),var(--f));box-shadow:inset 0 0 0 1px var(--l)}.b.p{background:var(--k);color:#2A1608;box-shadow:none}.b.w{color:var(--r)}
.zw{display:flex;gap:12px;margin-top:12px}
.y{display:flex;align-items:center;gap:12px;width:100%;min-height:54px;padding:8px 16px;border:0;background:none;text-align:left;position:relative}.y+.y::before{content:"";position:absolute;top:0;left:16px;right:0;border-top:1px solid var(--l)}
.y span{margin-left:auto;color:var(--s);overflow:hidden;text-overflow:ellipsis;white-space:nowrap}.y svg{flex:none;width:8px;height:14px;fill:none;stroke:#8A705A;stroke-width:2;stroke-linecap:round;stroke-linejoin:round}
.u{position:fixed;inset:0;background:rgba(8,4,2,.66);display:flex;align-items:flex-end;justify-content:center;z-index:2}.u form{background:#1E130C;box-shadow:inset 0 1px 0 rgba(235,166,79,.3);width:100%;max-width:520px;max-height:92vh;overflow:auto;border-radius:32px 32px 0 0;padding:8px 16px calc(24px + env(safe-area-inset-bottom))}
@media(min-width:600px){.u{align-items:center}.u form{border-radius:32px}}
.h{display:grid;grid-template-columns:1fr auto 1fr;align-items:center;min-height:56px;font-weight:700}.h button{border:0;background:none;color:var(--k);min-height:48px;min-width:48px;padding:0 4px}.h button:first-child{justify-self:start}.h button:last-child{justify-self:end;font-weight:700}
#l{max-height:264px;overflow:auto}#l .y::after{content:"";margin-left:auto}#l .y[aria-pressed=true]::after{content:"✓";color:var(--k);font-weight:700}
.x{display:flex;align-items:center;min-height:54px;padding:0 16px;gap:12px}.x+.x{border-top:1px solid var(--l)}.x input{flex:1;min-width:0;border:0;background:none;outline:0;text-align:right;min-height:52px}.x span{margin-left:auto;color:var(--s)}
.i{border:1.5px solid currentColor;border-radius:50%;width:22px;height:22px;padding:0;background:none;color:var(--s);font:700 13px/1 var(--z);position:relative}.i::before{content:"";position:absolute;inset:-13px}
.n{color:var(--s);font-size:15px;margin:10px 16px 0}.m{margin-top:14px}
#s{position:fixed;left:50%;transform:translateX(-50%);bottom:calc(24px + env(safe-area-inset-bottom));z-index:3;width:max-content;max-width:calc(100vw - 32px);padding:12px 20px;border-radius:24px;background:#4A3526;font-weight:600;text-align:center;box-shadow:0 8px 24px rgba(0,0,0,.5)}#s:empty{display:none}</style>
<h1 id="t">Waage</h1><p id="z"></p>
<div class="c" id="w"><div id="g">–</div><div id="e">Gramm</div><svg id="c" viewBox="0 0 340 150" role="img" aria-label="Gewicht der letzten 60 Sekunden"><path d="M36 10H336M36 65H336M36 120H336"/><g text-anchor="end"><text x="28" y="15" id="y2"></text><text x="28" y="70" id="y1"></text><text x="28" y="125">0</text></g><text x="36" y="144">60 s</text><text x="336" y="144" text-anchor="end">jetzt</text><path id="k"/></svg></div>
<div class="zw"><button class="b p" id="ta">Tarieren</button><button class="b" id="ea">Einschalten</button></div>
<h2>Einstellungen</h2><div class="c"><button class="y" data-u="uw">WLAN<span id="ws"></span></button><button class="y" data-u="un">Name<span id="ns"></span></button><button class="y" data-u="uu">Software<span id="fs"></span></button></div>
<div class="u" id="uw" hidden><form role="dialog" aria-modal="true" aria-label="WLAN"><div class="h"><button type="button" data-zu>Schließen</button>WLAN<button>Verbinden</button></div>
<div class="c" id="wj"><div class="x">Verbunden<span id="wn"></span></div><div class="x">Empfang<span id="we"></span></div></div>
<h2>Netze</h2><div class="c"><div id="l" role="group" aria-label="Gefundene Netze"></div></div><div class="zw"><button type="button" class="b" id="nl">Neu suchen</button><button type="button" class="b" id="na">Anderes Netz</button></div>
<div class="c m"><label class="x" id="ln" hidden>Netzname<input id="n" maxlength="32" autocapitalize="off" autocorrect="off" spellcheck="false"></label><label class="x">Kennwort<input id="p" type="password" maxlength="64" autocomplete="off"></label></div><button type="button" class="b w m" id="v">WLAN vergessen</button></form></div>
<div class="u" id="un" hidden><form role="dialog" aria-modal="true" aria-label="Name"><div class="h"><button type="button" data-zu>Abbrechen</button>Name<button>Sichern</button></div><div class="c"><label class="x">Name<input id="nn" maxlength="24" required></label><div class="x">Adresse<span id="ad"></span></div></div></form></div>
<div class="u" id="uu" hidden><form role="dialog" aria-modal="true" aria-label="Software"><div class="h"><button type="button" data-zu>Schließen</button>Software<i></i></div><div class="c"><div class="x">Fassung<span id="fa"></span></div><div class="x">Waage<span id="mo"></span></div><div class="x">Update<button type="button" class="i" id="ui" aria-label="Erklärung zum Update" aria-expanded="false">i</button><span id="us"></span></div></div>
<p class="n" id="ut" hidden>Zum Schutz geht ein Update nur in den ersten 10 Minuten nach dem Einstecken. Stecker kurz ziehen, dann Datei wählen.</p><input id="u" type="file" accept=".bin" hidden><button type="button" class="b m" id="uf">Datei wählen</button><button class="b p m" id="ub" hidden>Aufspielen</button></form></div>
<div id="s" role="status"></div>
<script>const $=i=>document.getElementById(i),s=t=>{$('s').textContent=t;fest=t?Date.now()+4000:0},T=(i,t)=>{if($(i).textContent!=t)$(i).textContent=t};let ws,st={},warte=0,fest=0,an=0,da=0,erst=1,P=[],alt='',auf=null;
const lang=t=>{s(t);fest=Date.now()+20000},b=c=>{if(ws&&ws.readyState==1)ws.send(c);else s('Keine Verbindung')};
document.querySelectorAll('.y').forEach(y=>y.insertAdjacentHTML('beforeend','<svg viewBox="0 0 8 14" aria-hidden="true"><path d="M1 1l6 6-6 6"/></svg>'));
function lage(z,g){T('z',z);T('g',g);$('g').className=g=='–'||g=='Aus'?'a':'';$('e').textContent=g=='Aus'?'\u00a0':'Gramm';T('ea',an?'Ausschalten':'Einschalten');$('ta').disabled=!an;$('ea').disabled=!da}
function kurve(){const j=Date.now();while(P.length&&j-P[0][0]>60000)P.shift();const m=Math.max(5,...P.map(p=>p[1]||0)),h=[10,20,40,60,100,200,300,400,600,1000,2000].find(x=>x>=m)||4000;T('y2',h);T('y1',h/2);
let d='',v=0;for(const[t,g]of P){if(g===null){v=0;continue}d+=(v&&t-v<3000?'L':'M')+(336-(j-t)/200).toFixed(1)+' '+Math.min(124,120-110*g/h).toFixed(1);v=t}$('k').setAttribute('d',d)}
function los(){ws=new WebSocket('ws://'+location.host+'/snapshot');ws.onopen=()=>{da=1};ws.onclose=()=>{da=an=0;lage('Verbindung weg','–');setTimeout(los,2000)};
ws.onmessage=e=>{const d=JSON.parse(e.data);if(d.type){if(d.type=='error')s(d.grund=='aus'?'Waage ist aus':'Bitte nochmal');return}
da=1;an=d.ok||d.grund!='aus';lage(!an?'Aus':d.grund=='ueberlast'?'Zu schwer':'Bereit',!an?'Aus':d.ok?d.grams.toFixed(1).replace('.',',').replace('-','−'):'–');P.push([Date.now(),d.ok?d.grams:null]);kurve()}}
$('ta').onclick=()=>b('tare');$('ea').onclick=()=>b(an?'aus':'an');
function zeig(u){auf=document.activeElement;$(u).hidden=false;$(u).querySelector('button').focus()}function zu(){document.querySelectorAll('.u').forEach(u=>u.hidden=true);$('p').value='';nochmal(0);if(auf)auf.focus()}
document.querySelectorAll('[data-u]').forEach(y=>y.onclick=()=>{if(y.dataset.u=='un')$('nn').value=st.name||'';zeig(y.dataset.u)});document.querySelectorAll('[data-zu]').forEach(x=>x.onclick=zu);
document.querySelectorAll('.u').forEach(u=>u.onclick=e=>{if(e.target==u)zu()});onkeydown=e=>{if(e.key=='Escape')zu()};
function wahl(n){$('n').value=n;$('ln').hidden=true;mark();$('p').focus()}function mark(){for(const o of $('l').children)o.setAttribute('aria-pressed',o.textContent==$('n').value)}
function liste(){const j=JSON.stringify(st.netze);$('nl').disabled=st.sucht;T('nl',st.sucht?'Suche …':'Neu suchen');if(j==alt)return;alt=j;$('l').replaceChildren(...st.netze.map(n=>{const o=document.createElement('button');o.type='button';o.className='y';o.textContent=n;o.onclick=()=>wahl(n);return o}));mark()}
async function stand(){try{const r=await fetch('/stand');if(!r.ok)return;st=await r.json()}catch(e){return}
T('t',st.name);document.title=st.name;T('ns',st.name);T('ws',st.wlan||'Nicht verbunden');T('wn',st.wlan);T('we',(st.empfang>-60?'Sehr gut':st.empfang>-70?'Gut':st.empfang>-80?'Mittel':'Schwach')+', '+String(st.empfang).replace('-','−')+' dBm');$('wj').hidden=$('v').hidden=!st.wlan;
T('fs',st.fassung);T('fa',st.fassung);T('mo',st.modell);T('us',st.update?'Bereit':'Gesperrt');$('uf').disabled=$('ub').disabled=!st.update||warte==2;T('ad',st.adresse.replace('http://',''));
if(erst){erst=0;if(st.einrichtung)zeig('uw')}liste();
if(warte==1){if(st.wlan&&!st.probe){warte=0;zu();lang('Verbunden. Jetzt im Heimnetz: '+st.adresse)}else if(st.probe=='fehler'){warte=0;lang('Klappt nicht. Netz und Kennwort prüfen.')}}}
const post=(u,d)=>fetch(u,{method:'POST',body:d}).then(async r=>{if(!r.ok)throw await r.text()}),form=(u,f)=>$(u).querySelector('form').onsubmit=e=>{e.preventDefault();f()};
$('na').onclick=()=>{$('n').value='';$('ln').hidden=false;mark();$('n').focus()};$('nl').onclick=()=>{$('nl').disabled=true;T('nl','Suche …');post('/suchen').catch(()=>s('Bitte nochmal'))};
form('uw',()=>{if(!$('n').value)return s('Erst dein Netz antippen');post('/wlan',$('n').value+'\n'+$('p').value).then(()=>{$('p').value='';warte=1;lang('Verbinde …')}).catch(()=>s('Eingabe prüfen'))});
form('un',()=>post('/name',$('nn').value).then(()=>{zu();lang('Gesichert, Waage startet neu')}).catch(()=>s('Name: 1 bis 24 Zeichen')));
let v2=0;function nochmal(x){clearTimeout(v2);v2=x?setTimeout(()=>nochmal(0),4000):0;T('v',x?'Wirklich vergessen?':'WLAN vergessen')}
$('v').onclick=()=>{if(!v2)return nochmal(1);nochmal(0);post('/vergessen').then(()=>{zu();lang('Vergessen. Neu verbinden über das Netz der Waage.')}).catch(()=>s('Bitte nochmal'))};
$('ui').onclick=()=>{$('ut').hidden=!$('ut').hidden;$('ui').setAttribute('aria-expanded',!$('ut').hidden)};$('uf').onclick=()=>$('u').click();$('u').onchange=()=>{const d=$('u').files[0];T('uf',d?d.name:'Datei wählen');$('ub').hidden=!d};
form('uu',()=>{const d=$('u').files[0];if(!d||warte)return;warte=2;$('ub').disabled=true;s('Spiele auf, bitte eingesteckt lassen …');fest=Date.now()+180000;post('/update',d).then(()=>lang('Fertig, Waage startet neu')).catch(e=>lang('Nicht aufgespielt: '+e)).finally(()=>setTimeout(()=>{warte=0},9000))});
setInterval(()=>{if(fest&&Date.now()>fest)s('');kurve()},1000);stand();setInterval(stand,3000);lage('Verbinde …','–');kurve();los()</script></html>)HTML";
