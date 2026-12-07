#pragma once

// No external assets. Keep /update usable even when a sensor or GitHub is offline.
#define UI_START R"HTML(<!doctype html>)HTML"
#define UI_CSS "<style>body{margin:0;color:#172f34;background:#f3f5f0;font:16px/1.45 system-ui,sans-serif}*{box-sizing:border-box}main{max-width:1040px;width:92%;margin:0 auto;padding:26px 0}header,nav,footer,.line{display:flex;align-items:center;justify-content:space-between;gap:16px;flex-wrap:wrap}header{padding-bottom:22px;border-bottom:1px solid #cbd8d3}a{color:#126454;text-underline-offset:4px}nav a,header a{font-size:14px;font-weight:600;text-decoration:none}a:hover{text-decoration:underline}h1{font-size:clamp(1.8rem,4vw,2.55rem);letter-spacing:-.045em;margin:24px 0 16px;line-height:1.12}h2,p{margin:0}small,.note,footer{color:#516562;font-size:14px}.box{border-radius:20px;background:white;padding:clamp(18px,3vw,30px);border:1px solid #dbe4dd}button,.btn{font:inherit;font-weight:600;border:0;padding:12px 18px;background:#116552;color:white;border-radius:10px;cursor:pointer;text-decoration:none}button:disabled{background:#e5ebe6;color:#536660;cursor:default}label{display:block;font-weight:600;font-size:14px}input{font:inherit;display:block;width:100%;min-width:0;padding:12px;border:1px solid #b4c8bf;border-radius:9px;margin:6px 0 18px;background:white;color:inherit}input[type=checkbox]{width:auto;display:inline;margin:0 6px 0 0}footer{padding:22px 0}strong{font-weight:650}.warning{background:#fff1cd;color:#694312;border-radius:12px;padding:14px;margin-top:18px}.warning a{color:inherit;font-weight:700}button:focus-visible,a:focus-visible,input:focus-visible{outline:3px solid #df833d;outline-offset:3px}</style>"

#if CONFIG_IDF_TARGET_ESP32S3
#define DEVICE_LABEL "Banc ESP32-S3"
#define BUNDLE_NAME "esp32s3"
#else
#define DEVICE_LABEL "Centrale ESP32"
#define BUNDLE_NAME "esp32"
#endif

static const char homePage[] = UI_START R"HTML(
<html lang="fr"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Venti’Connect · Vue d’ensemble</title>)HTML" UI_CSS R"HTML(
<style>
.brand{font-size:22px;font-weight:750;letter-spacing:-.04em;display:flex;align-items:center;gap:10px}
.brand svg{width:34px;height:34px}.caps{font-size:12px;font-weight:700;letter-spacing:.1em;text-transform:uppercase}
#fresh{font-size:13px;color:#445f59}.hero{background:#113d41;border-radius:22px;color:#f5fbf6;display:grid;grid-template-columns:43% 57%;overflow:hidden;align-items:center}
.motor{padding:clamp(22px,4vw,42px)}.motor .caps{color:#a6d6c5}.motor h2{font-size:clamp(24px,4vw,42px);letter-spacing:-.035em;margin-top:8px;line-height:1.15}
#rpm{font-variant-numeric:tabular-nums;margin:9px 0 18px;font-size:19px}.motor .note{color:#c7e1d9;max-width:265px}.house{width:100%;display:block}
.cards{display:grid;grid-template-columns:repeat(3,1fr);gap:14px;margin-top:16px}.cards h2{font-size:17px;font-weight:620}
.num{font-size:clamp(32px,4vw,46px);font-variant-numeric:tabular-nums;letter-spacing:-.045em;font-weight:620;margin:10px 0 4px}
.num span{font-size:21px;letter-spacing:0;font-weight:450}.point{display:inline-grid;place-items:center;border-radius:50%;width:25px;height:25px;margin-right:8px;font-size:13px}
.roof{background:#f6d1af}.inlet{background:#a1dfd0}.inside{background:#cae4fb}
#blades{transform-origin:306px 131px}.spin{animation:turn 2s linear infinite}@keyframes turn{to{transform:rotate(360deg)}}
@media(prefers-reduced-motion:reduce){.spin{animation:none}}@media(max-width:730px){.cards,.hero{grid-template-columns:1fr}.motor{padding-bottom:0}.house{max-width:430px;margin:auto}.cards .box{display:grid;grid-template-columns:1fr auto;align-items:center;column-gap:8px}.num{grid-area:1/2/3/3;margin:0}.cards h2{font-size:16px}.line{margin-bottom:14px;gap:0}nav{gap:12px}}
.test,.details{margin-top:15px}.test h2,.details h2{font-size:19px}.test input{accent-color:#146552;padding:0;margin:14px 0 8px;cursor:pointer}.test output{color:#116552;font-size:22px;font-weight:650}
.buttons{display:flex;gap:12px;align-items:center;flex-wrap:wrap;margin-top:14px}.buttons button{font-size:15px}.buttons #stop{background:#a0392a}.buttons #stop:disabled{background:#eee;color:#737373}.buttons p{font-size:14px}
dl{display:grid;grid-template-columns:repeat(auto-fit,minmax(185px,1fr));gap:18px;margin-bottom:0}dt{font-size:14px;color:#516562}dd{margin:3px 0;font-size:20px;font-weight:600}
</style>
<main><header><div class="brand"><svg viewBox="0 0 36 36" aria-hidden="true"><rect width="36" height="36" rx="11" fill="#116552"/><path d="M7 17h16a4 4 0 10-4-4M11 22h12a4 4 0 11-4 4M9 12h4" fill="none" stroke="#e4f8ce" stroke-width="2.2" stroke-linecap="round"/></svg>Venti’Connect</div>
<nav><a href="/update">Mise à jour</a><a href="/firmware">Récupération</a></nav></header>

<div class="line"><h1>Ventilation de la maison</h1><div id="fresh" role="status">Lecture des mesures…</div></div>
<section class="hero"><div class="motor"><p class="caps">Moteur de ventilation</p><h2 id="motion">En attente</h2><p id="rpm">— tr/min</p><p class="note">Mode diagnostic. La régulation automatique est suspendue.</p></div>
<svg class="house" viewBox="0 0 500 260" role="img" aria-label="Coupe de la maison. 1 sous les tuiles, 2 au moteur, 3 à l’intérieur.">
<defs><pattern id="tiles" width="23" height="12" patternUnits="userSpaceOnUse" patternTransform="rotate(-29)"><path d="M0 0H23V12H0Z" fill="none" stroke="#ffddbf" stroke-width="1.3"/></pattern>
<path id="blade" d="M306 130C299 127 286 114 296 110Q309 104 308 114L308 128Z" fill="#c4f5da"/></defs>
<path d="M24 233H478" stroke="#578082" stroke-width="1.5"/>
<path d="M86 140L260 43 426 139V232H86Z" fill="#235257" stroke="#99bab3" stroke-width="2"/>
<path d="M86 163H426V232H86Z" fill="#2e6064"/><path d="M86 163H426M198 163V232" stroke="#9fbfb6" stroke-width="2"/>
<path d="M51 142L260 26 455 139" stroke="#ffc494" stroke-width="14" stroke-linejoin="round" fill="none"/><path d="M51 142L260 26" stroke="url(#tiles)" stroke-width="14" fill="none"/>
<g stroke-linejoin="round" fill="none">
<path d="M171 97L201 124Q209 131 222 131H284M328 131H369Q391 131 391 150V164" stroke="#0b3137" stroke-width="22"/>
<path d="M171 97L201 124Q209 131 222 131H284M328 131H369Q391 131 391 150V164" stroke="#8abcb6" stroke-width="18"/>
<path d="M171 94L201 121Q209 128 222 128H284M328 128H369Q394 128 394 150V164" stroke="#c8e4de" stroke-width="4"/>
<path d="M182 95l-13 15m26-4-14 15m42 1v18m22-18v18m22-18v18m84-18v18m21-18v18m10 11h18" stroke="#42696b" stroke-width="2"/>
<path d="M155 105L186 88M373 164h36" stroke="#c3ded7" stroke-width="5" stroke-linecap="round"/>
<path d="M385 173q-12 23-40 26h-17" stroke="#90d9c7" stroke-dasharray="4 6" stroke-linecap="round" stroke-width="2"/>
</g>
<path d="M118 188h42v29h-42zM139 188v29M118 202h42M255 218v-17a5 5 0 015-5h28a5 5 0 015 5v17M247 221h54v-12h-54z" fill="none" stroke="#87b1ad" stroke-width="2"/>
<circle cx="306" cy="131" r="29" fill="#143c40" stroke="#96dcc9" stroke-width="2.5"/>
<g id="blades"><use href="#blade"/><use href="#blade" transform="rotate(90 306 131)"/><use href="#blade" transform="rotate(180 306 131)"/><use href="#blade" transform="rotate(270 306 131)"/></g><circle cx="306" cy="131" r="5" fill="#9de6c3"/>
<circle cx="219" cy="97" r="14" fill="#f6d1af"/><circle cx="331" cy="106" r="14" fill="#a1dfd0"/><circle cx="326" cy="199" r="14" fill="#cae4fb"/>
<g text-anchor="middle" fill="#193f43" font-size="15" font-weight="700"><text x="219" y="102">1</text><text x="331" y="111">2</text><text x="326" y="204">3</text></g></svg></section>
<section class="cards">
<article class="box"><h2><span class="point roof">1</span>Sous les tuiles</h2><p class="num"><b id="roof">—</b> <span>°C</span></p><p class="note" id="roofNote">Sonde extérieure</p></article>
<article class="box"><h2><span class="point inlet">2</span>Air au moteur</h2><p class="num"><b id="air">—</b> <span>°C</span></p><p class="note" id="airNote">Air entrant</p></article>
<article class="box"><h2><span class="point inside">3</span>Intérieur · filaire</h2><p class="num"><b id="home">—</b> <span>°C</span></p><p class="note" id="homeNote">Air de la maison</p></article>
</section>
<section class="box test"><div class="line"><h2>Essai manuel du moteur</h2><strong id="testRpm">— tr/min</strong><output id="target" for="slider">20 %</output></div>
<label for="slider">Consigne PWM</label><input type="range" id="slider" min="15" max="50" value="20" step="1" disabled>
<p class="note">Bouger le curseur démarre le moteur. Chaque nouvelle consigne relance le délai de 30 s. Garde cette page ouverte.</p>
<div class="buttons"><strong id="remaining">Prêt</strong><button id="stop" type="button" disabled>Arrêter</button><p id="motorMsg" role="status">Vérification de la carte…</p></div></section>
<section class="box details"><div class="line"><h2>Capteurs et alimentation</h2><small>Lectures brutes sur 4 095</small></div>
<dl><div><dt>Thermistance du panneau</dt><dd id="panel">—</dd></div><div><dt>Thermistance extérieure</dt><dd id="outside">—</dd></div><div><dt>Alimentation principale</dt><dd id="supply">—</dd></div><div><dt>Ligne 12 V</dt><dd id="aux">—</dd></div>
<div><dt>Entrée GPIO 25</dt><dd id="input">—</dd></div><div><dt>Sous-tension détectée</dt><dd id="low">—</dd></div><div><dt>Commande moteur</dt><dd id="command">—</dd></div><div><dt>Consigne active</dt><dd id="duty">—</dd></div></dl></section>
<footer><p>)HTML" DEVICE_LABEL R"HTML( · v)HTML" VENTI_VERSION R"HTML(</p><nav><a href="/api/mesures">Mesures JSON</a><a href="/partitions">Mémoire</a><a href="/reboot">Redémarrer</a></nav></footer>
<noscript>Active JavaScript pour afficher les mesures ou ouvre la page Mesures JSON.</noscript>
</main><script>
const el=id=>document.getElementById(id), fmt=n=>Number.isFinite(n)?n.toLocaleString('fr-FR',{minimumFractionDigits:1,maximumFractionDigits:1}):'—';
function sensor(id,v,note){
 el(id).textContent=fmt(v?.temperature_C);
 el(id+'Note').textContent=Number.isFinite(v?.humidite_pct)?fmt(v.humidite_pct)+' % d’humidité':note;
}
function render(m,live){
 const raw=m.adc_brut_12_bits;
 for(const [id,name] of Object.entries({panel:'thermistance_panneau',outside:'thermistance_exterieure',supply:'alimentation_principale',aux:'ligne_12V'}))el(id).textContent=raw?.[name]??'—';
 el('input').textContent=m.etat_gpio25??'—';el('low').textContent=m.sous_tension_detectee==null?'—':m.sous_tension_detectee?'Oui':'Non';
 el('command').textContent=m.etat_moteur??'—';el('duty').textContent=Number.isFinite(m.consigne_pct)?m.consigne_pct+' %':'—';
 const available=typeof m.essai_moteur==='boolean';
 el('slider').disabled=!live||!available||(!active&&(m.essai_moteur||m.ventilateur_tr_min!==0||m.sous_tension_detectee||m.etat_gpio25!==1||!m.repos_moteur_configure));
 el('remaining').textContent=m.essai_moteur?(m.reste_essai_s??'—')+' s restantes':active?'En cours…':el('slider').disabled?'Indisponible':'Prêt';
 el('testRpm').textContent=Number.isFinite(m.ventilateur_tr_min)?m.ventilateur_tr_min.toLocaleString('fr-FR')+' tr/min':'— tr/min';
 if(active&&!busy&&m.essai_moteur===false&&performance.now()-began>1300)disarm();
 el('stop').disabled=!active&&!m.essai_moteur;
 if(!active&&!errorShown)el('motorMsg').textContent=live?(available?m.etat_moteur:'Banc de test sans moteur'):'Hors ligne';
 const n=m.ventilateur_tr_min, valid=Number.isFinite(n);
 el('motion').textContent=valid?(n>0?'En rotation':'À l’arrêt'):'État inconnu';
 el('rpm').textContent=(valid?n.toLocaleString('fr-FR'):'—')+' tr/min';
 el('blades').classList.toggle('spin',valid&&n>0);
 const missing=!live?'Connexion interrompue':m.lecture_en_cours?'Première lecture…':'Sonde indisponible';
 sensor('home',m.interieur,missing);sensor('air',m.air_entrant,missing);
 const adc=m.adc_brut_12_bits?.thermistance_exterieure;
 sensor('roof',m.exterieur,!live?missing:Number.isFinite(m.exterieur?.temperature_C)?'Sonde extérieure':adc>0?'Conversion à étalonner':'Sonde indisponible');
 el('fresh').textContent=live?'Relevé à '+new Date().toLocaleTimeString('fr-FR'):'Connexion interrompue';
}
let active=false,errorShown=false,pulse=0,busy=false,refreshTimer=0,reading=false,began=0,queued=false,debounce=0,epoch=0;
async function refresh(){
 if(reading)return;reading=true;clearTimeout(refreshTimer);
 const c=new AbortController(),timer=setTimeout(()=>c.abort(),8000);
 try{const r=await fetch('/api/mesures',{cache:'no-store',signal:c.signal});if(!r.ok)throw Error();render(await r.json(),true)}
 catch{render({},false)}finally{reading=false;clearTimeout(timer);refreshTimer=setTimeout(refresh,active?950:5000)}
}
const slider=el('slider');
function sendMotor(cmd){return fetch('/moteur',{method:'POST',headers:{'X-Venti-Motor':cmd},keepalive:cmd==='stop',signal:AbortSignal.timeout(4000)})}
function disarm(){active=false;queued=false;busy=false;epoch++;clearInterval(pulse);clearTimeout(debounce);slider.disabled=true}
async function change(cmd){
 if(busy){queued=true;return}
 const token=epoch;busy=true;errorShown=false;
 try{
  const r=await sendMotor(cmd);const text=await r.text();
  if(token!==epoch)return;
  if(!r.ok)throw Error(text);
  if(cmd.startsWith('start:'))pulse=setInterval(()=>change('set:'+slider.value),1800);
  el('motorMsg').textContent='Essai en cours';
 }catch(e){
  if(token!==epoch)return;
  disarm();errorShown=true;el('motorMsg').textContent=e.message||'Liaison interrompue';
  sendMotor('stop').catch(()=>{});setTimeout(refresh,250);
 }finally{
  if(token===epoch){busy=false;if(queued&&active){queued=false;change('set:'+slider.value)}setTimeout(refresh,250)}
 }
}
slider.oninput=()=>{
 el('target').textContent=slider.value+' %';clearTimeout(debounce);
 el('stop').disabled=false;
 debounce=setTimeout(()=>{
  if(slider.disabled)return;
  const start=!active;active=true;began=performance.now();
  el('remaining').textContent='30 s restantes';
  change((start?'start:':'set:')+slider.value);
 },140);
};
el('stop').onclick=async()=>{
 disarm();errorShown=false;el('motorMsg').textContent='Arrêt demandé…';
 try{const r=await sendMotor('stop');el('motorMsg').textContent=await r.text()}
 catch{el('motorMsg').textContent='Liaison perdue, vérifie le moteur.'}
 setTimeout(refresh,250);
};
window.addEventListener('pagehide',()=>{const running=active;disarm();if(running)sendMotor('stop').catch(()=>{})});
refresh();
</script></html>)HTML";

static const char installPage[] = UI_START R"HTML(
<html lang="fr"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Mise à jour · Venti’Connect</title>)HTML" UI_CSS R"HTML(
<style>main{max-width:590px}button{width:100%;margin-top:14px}#result{margin-top:12px}#result:empty{margin:0}.note{margin-bottom:14px}label:has(input[type=checkbox]){font-weight:450}#auto{margin-top:22px}</style>
<main><header><a href="/">← Venti’Connect</a><small>)HTML" DEVICE_LABEL R"HTML( · v)HTML" VENTI_VERSION R"HTML(</small></header>
<h1>Mise à jour du firmware</h1>
<form id="firmware-form" class="box">
<label for="image">Fichier de l’application</label><input type="file" id="image" accept=".bin" required>
<p class="note">Le transfert remplace l’ancienne application, même s’il est interrompu. Maintiens l’alimentation.</p>
<label><input type="checkbox" id="replace" required autocomplete="off">J’autorise le remplacement de l’ancienne version.</label>
<button id="send" type="submit">Installer le fichier</button><p id="result" role="status"></p>
<button id="auto" type="button">Mise à jour automatique via GitHub</button>
<small>Vérifie la dernière version pour cette carte. <a href="https://github.com/sctfic/Venti-connect" rel="noreferrer" target="_blank">Voir le dépôt</a></small></form>
<footer><a href="/firmware">Récupération</a></footer></main>
<script>
const form=document.getElementById('firmware-form'),msg=document.getElementById('result'),btn=document.getElementById('send');
const autoBtn=document.getElementById('auto'),chip=')HTML" BUNDLE_NAME R"HTML(',version=')HTML" VENTI_VERSION R"HTML(';
autoBtn.onclick=async ()=>{
 btn.disabled=autoBtn.disabled=true;let restarting=false;
 try{
  msg.textContent='Téléchargement depuis GitHub…';
  const url='https://raw.githubusercontent.com/sctfic/Venti-connect/main/distribution/'+chip+'.vcu';
  const response=await fetch(url,{cache:'no-store',credentials:'omit',referrerPolicy:'no-referrer',signal:AbortSignal.timeout(45000)});
  if(!response.ok)throw Error('Version GitHub indisponible. Le formulaire local reste accessible.');
  const data=new Uint8Array(await response.arrayBuffer());
  if(data.length<20||data.length>2110000||String.fromCharCode(...data.slice(0,4))!=='VNT1'||data[4]!==({esp32:0,esp32s3:9})[chip])throw Error('Paquet incompatible.');
  const next=Array.from(data.slice(5,8)),value=v=>v.reduce((a,b)=>a*256+Number(b),0);
  if(value(next)<=value(version.split('.'))){msg.textContent='Version '+version+' à jour.';return}
  const send=async path=>{
   const r=await fetch(path,{method:'POST',headers:{'Content-Type':'application/octet-stream','X-Venti-Replace':'oui'},body:data});
   const text=await r.text();if(!r.ok)throw Error(text);return text;
  };
  msg.textContent='Contrôle du paquet avant écriture…';await send('/update/check');
  if(!confirm('Installer la version '+next.join('.')+' ? Cette opération remplace l’ancienne application en mémoire et redémarre la carte.')){msg.textContent='Installation annulée.';return}
  msg.textContent='Installation en cours. Maintiens l’alimentation.';
  msg.textContent=await send('/update/github');restarting=true;
 }catch(e){msg.textContent=e.message||'Connexion interrompue. Vérifie la version active.'}
 finally{if(!restarting)btn.disabled=autoBtn.disabled=false}
};
form.onsubmit=async e=>{
 e.preventDefault();const file=document.getElementById('image').files[0];
 if(!file||!document.getElementById('replace').checked)return;
 if(!confirm('Installer '+file.name+' et redémarrer la carte ?'))return;
 btn.disabled=autoBtn.disabled=true;msg.textContent='Transfert en cours…';
 try{
 const r=await fetch('/update',{method:'POST',headers:{'Content-Type':'application/octet-stream','X-Venti-Replace':'oui'},body:file});
 const answer=await r.text();msg.textContent=answer;
 if(!r.ok){btn.disabled=autoBtn.disabled=false;return}
 form.reset();msg.textContent='Redémarrage en cours. Rouvre l’accueil pour vérifier la version installée.';
 }catch{msg.textContent='Transfert interrompu. Vérifie la version active avant de réessayer.';btn.disabled=autoBtn.disabled=false}
};
</script></html>)HTML";
static const char rebootPage[] = UI_START R"HTML(
<html lang="fr"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Redémarrage · Venti’Connect</title>)HTML" UI_CSS R"HTML(
<main style="max-width:540px"><a href="/">← Venti’Connect</a><h1>Redémarrer la carte</h1>
<form method="post" action="/reboot" class="box"><p>La connexion sera interrompue quelques instants. Les réglages seront conservés.</p>
<button style="margin-top:20px" type="submit">Redémarrer maintenant</button></form></main></html>)HTML";
#undef UI_START
#undef UI_CSS
#undef DEVICE_LABEL
#undef BUNDLE_NAME
