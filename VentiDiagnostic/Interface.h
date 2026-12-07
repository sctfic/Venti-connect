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
#blades{transform-origin:306px 131px}.spin{animation:turn var(--fan-turn,2s) linear infinite}@keyframes turn{to{transform:rotate(360deg)}}
@media(prefers-reduced-motion:reduce){.spin{animation:none}}@media(max-width:730px){.cards,.hero{grid-template-columns:1fr}.motor{padding-bottom:0}.house{max-width:430px;margin:auto}.cards .box{display:grid;grid-template-columns:1fr auto;align-items:center;column-gap:8px}.num{grid-area:1/2/3/3;margin:0}.cards h2{font-size:16px}.line{margin-bottom:14px;gap:0}nav{gap:12px}}
.test,.details{margin-top:15px}.test h2,.details h2{font-size:19px}.test input{accent-color:#146552;padding:0;margin:14px 0 8px;cursor:pointer}.test output{color:#116552;font-size:22px;font-weight:650}
.buttons{display:flex;gap:12px;align-items:center;flex-wrap:wrap;margin-top:14px}.buttons button{font-size:15px}.buttons #stop{background:#a0392a}.buttons #stop:disabled{background:#eee;color:#737373}.buttons p{font-size:14px}
dl{display:grid;grid-template-columns:repeat(auto-fit,minmax(185px,1fr));gap:18px;margin-bottom:0}dt{font-size:14px;color:#516562}dd{margin:3px 0;font-size:20px;font-weight:600}dd small{display:block;font-weight:400}
</style>
<main><header><div class="brand"><svg viewBox="0 0 36 36" aria-hidden="true"><rect width="36" height="36" rx="11" fill="#116552"/><path d="M7 17h16a4 4 0 10-4-4M11 22h12a4 4 0 11-4 4M9 12h4" fill="none" stroke="#e4f8ce" stroke-width="2.2" stroke-linecap="round"/></svg>Venti’Connect</div>
<nav><a href="/update">Mise à jour et récupération</a></nav></header>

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
<article class="box"><h2><span class="point roof">1</span>Sous les tuiles</h2><p class="num"><b id="roof">—</b> <span>°C</span></p><p class="note" id="roofNote">Thermistance du panneau</p></article>
<article class="box"><h2><span class="point inlet">2</span>Air au moteur</h2><p class="num"><b id="air">—</b> <span>°C</span></p><p class="note" id="airNote">Air entrant</p></article>
<article class="box"><h2><span class="point inside">3</span>Intérieur · filaire</h2><p class="num"><b id="home">—</b> <span>°C</span></p><p class="note" id="homeNote">Air de la maison</p></article>
</section>
<section class="box details" id="radioPanel" hidden><div class="line"><h2>Sonde intérieure sans fil</h2><small id="radioStatus" role="status">Démarrage du Bluetooth…</small></div>
<dl><div><dt>Température</dt><dd id="radioTemperature">—</dd></div><div><dt>Humidité</dt><dd id="radioHumidity">—</dd></div>
<div><dt>Pile · valeur brute</dt><dd id="radioBattery">—</dd></div><div><dt>Dernière mesure</dt><dd id="radioAge">—</dd></div>
<div><dt>Trames valides</dt><dd id="radioFrames">—</dd></div></dl></section>
<section class="box details" id="probePanel" hidden><div class="line"><h2>Météo Probe</h2><small id="probeStatus" role="status">En attente…</small></div>
<dl><div><dt>Température extérieure</dt><dd id="probeTemperature">—</dd></div><div><dt>Humidité extérieure</dt><dd id="probeHumidity">—</dd></div>
<div><dt>Dernière mesure</dt><dd id="probeAge">—</dd></div></dl>
<p class="note"><a href="/api/probe/series">Suivi des séries Probe</a></p>
<form id="probeForm" class="details">
<label for="probeHost">Nom DNS du serveur Probe</label><input id="probeHost" maxlength="95" placeholder="probe.lan" autocomplete="off" spellcheck="false">
<label for="probeStation">Identifiant de station (facultatif)</label><input id="probeStation" maxlength="63" placeholder="Automatique si une seule station" autocomplete="off" spellcheck="false">
<div class="buttons"><button id="probeSave" type="submit">Enregistrer</button><p class="note" id="probeMessage" role="status"></p></div>
</form></section>
<section class="box details" id="regulationPanel" hidden>
<div class="line"><h2>Mode saisonnier</h2><a href="/historique">Graphiques sur 72 h</a></div>
<dl><div><dt>Mode calculé</dt><dd id="seasonMode">—</dd></div>
<div><dt>Moyenne extérieure sur 72 h</dt><dd id="seasonMean">—</dd></div></dl>
<form id="targetForm"><label for="temperatureTarget">Température intérieure souhaitée (°C)</label>
<input id="temperatureTarget" type="number" min="0" max="50" step="0.1" required style="max-width:210px">
<div class="buttons"><button id="targetSave" type="submit">Enregistrer</button><p class="note" id="targetMessage" role="status"></p></div></form></section>
<section class="box test"><div class="line"><h2>Essai manuel du moteur</h2><strong id="testRpm">— tr/min</strong><output id="target" for="slider">20 %</output></div>
<label for="slider">Consigne PWM</label><input type="range" id="slider" min="15" max="50" value="20" step="1" disabled>
<p class="note">Bouger le curseur démarre le moteur. Chaque nouvelle consigne relance le délai de 30 s. Garde cette page ouverte.</p>
<div class="buttons"><strong id="remaining">Prêt</strong><button id="stop" type="button" disabled>Arrêter</button><p id="motorMsg" role="status">Vérification de la carte…</p></div></section>
<section class="box details"><div class="line"><h2>Capteurs et alimentation</h2><small>Valeurs brutes et converties</small></div>
<dl><div><dt>Thermistance du panneau</dt><dd id="panel">—</dd></div><div><dt>Thermistance extérieure</dt><dd id="outside">—</dd></div><div><dt>Alimentation principale</dt><dd id="supply">—</dd></div><div><dt>Mesure sur GPIO 33</dt><dd id="supplySense">—</dd></div><div><dt>Tension d’alim moteur</dt><dd><span id="aux">—</span><small id="auxRaw"></small></dd></div>
<div><dt>Entrée GPIO 25</dt><dd id="input">—</dd></div><div><dt>Sous-tension détectée</dt><dd id="low">—</dd></div><div><dt>Commande moteur</dt><dd id="command">—</dd></div><div><dt>Consigne active</dt><dd id="duty">—</dd></div></dl></section>
<footer><p>)HTML" DEVICE_LABEL R"HTML( · v)HTML" VENTI_VERSION R"HTML(</p><nav><a href="/api/mesures">Mesures JSON</a><a href="/api/mesures/details">Diagnostic JSON</a><a href="/partitions">Mémoire</a><a href="/reboot">Redémarrer</a></nav></footer>
<noscript>Active JavaScript pour afficher les mesures ou ouvre la page Mesures JSON.</noscript>
</main><script>
const el=id=>document.getElementById(id), fmt=n=>Number.isFinite(n)?n.toLocaleString('fr-FR',{minimumFractionDigits:1,maximumFractionDigits:1}):'—';
function sensor(id,v,note){
 el(id).textContent=fmt(v?.temperature_C);
 el(id+'Note').textContent=Number.isFinite(v?.humidite_pct)?fmt(v.humidite_pct)+' % d’humidité':note;
}
function rawAndConverted(id,raw,value,unit,fallback=''){
 const converted=Number.isFinite(value)?fmt(value)+' '+unit:fallback;
 el(id).textContent=[raw??'—',converted].filter(part=>part!=='').join(' · ');
}
function renderRadio(radio,live){
 const panel=el('radioPanel');
 if(radio)panel.hidden=false;
 if(panel.hidden)return;
 const labels={initialisation:'Démarrage du Bluetooth…',en_ecoute:'En écoute',connecte:'Appareil connecté',erreur:'Bluetooth indisponible'};
 el('radioStatus').textContent=live?(labels[radio?.etat]??'État inconnu'):'Connexion interrompue';
 el('radioTemperature').textContent=Number.isFinite(radio?.temperature_C)?fmt(radio.temperature_C)+' °C':'—';
 el('radioHumidity').textContent=Number.isFinite(radio?.humidite_pct)?fmt(radio.humidite_pct)+' %':'—';
 el('radioBattery').textContent=radio?.pile_brute??'—';
 el('radioAge').textContent=Number.isFinite(radio?.age_ms)?'Il y a '+Math.floor(radio.age_ms/1000).toLocaleString('fr-FR')+' s':'—';
 el('radioFrames').textContent=radio?.trames_valides??'—';
}
let probeSettingsLoaded=false;
let lastProbeReception='';
function renderProbe(probe,live){
 const panel=el('probePanel');
 if(probe){
  panel.hidden=false;
  if(!probeSettingsLoaded){
   el('probeHost').value=probe.hote;
   el('probeStation').value=probe.station_configuree;
   probeSettingsLoaded=true;
  }
 }
 if(panel.hidden)return;
 const labels={desactive:'Non configuré',attente:'Connexion à Probe…',wifi:'Wi-Fi indisponible',connexion:'Serveur inaccessible',
               http:'Erreur HTTP '+(probe?.http??''),reponse:'Réponse Probe invalide',taille:'Réponse trop volumineuse',
               memoire:'Mémoire insuffisante',transfert:'Transfert interrompu',station_absente:'Aucune station disponible',
               stations_multiples:'Plusieurs stations. Renseigne leur identifiant.',mesures_absentes:'Mesures météo indisponibles',
               ok:probe?.station??'Connecté'};
 el('probeStatus').textContent=live?(labels[probe?.etat]??'État inconnu'):'Connexion interrompue';
 el('probeTemperature').textContent=Number.isFinite(probe?.temperature_C)?fmt(probe.temperature_C)+' °C':'—';
 el('probeHumidity').textContent=Number.isFinite(probe?.humidite_pct)?fmt(probe.humidite_pct)+' %':'—';
 el('probeAge').textContent=Number.isFinite(probe?.age_ms)?'Il y a '+Math.floor(probe.age_ms/1000).toLocaleString('fr-FR')+' s':'—';
 if(live&&probe?.etat==='ok'&&Number.isFinite(probe.reception_ms)){
  const reception=JSON.stringify([probe.hote,probe.station,probe.reception_ms]);
  if(reception===lastProbeReception)return;
  lastProbeReception=reception;
  console.info('Météo Probe · '+probe.station,{
   temperature_interieure_C:probe.temperature_interieure_C,temperature_exterieure_C:probe.temperature_exterieure_C,
   humidite_interieure_pct:probe.humidite_interieure_pct,humidite_exterieure_pct:probe.humidite_exterieure_pct,
   irradiance_W_m2:probe.irradiance_W_m2,pluie_jour_mm:probe.pluie_jour_mm
  });
 }
}
el('probeForm').onsubmit=async event=>{
 event.preventDefault();
 const save=el('probeSave'),message=el('probeMessage');
 save.disabled=true;
 try{
  const host=el('probeHost').value.trim(),station=el('probeStation').value.trim();
  const r=await fetch('/reglages/probe',{method:'POST',headers:{'Content-Type':'application/json'},
   body:JSON.stringify({host,station}),signal:AbortSignal.timeout(6000)});
  message.textContent=await r.text();
  if(r.ok)refresh();
 }catch{message.textContent='Impossible de joindre la centrale.'}
 finally{save.disabled=false}
};
const targetInput=el('temperatureTarget');
let targetEdited=false;
targetInput.oninput=()=>{targetEdited=true};
function renderRegulation(regulation){
 if(!regulation)return;
 el('regulationPanel').hidden=false;
 if(!targetEdited)targetInput.value=regulation.consigne_interieure_C??'';
 const labels={chauffage:'Chauffage · hiver',rafraichissement:'Rafraîchissement · été',equilibre:'Équilibre',
  sans_consigne:'Consigne à renseigner',indisponible:'Historique insuffisant ou indisponible'};
 el('seasonMode').textContent=labels[regulation.mode]??'—';
 const mean=regulation.moyenne_exterieure_72h_C;
 el('seasonMean').textContent=Number.isFinite(mean)?mean.toLocaleString('fr-FR',{maximumFractionDigits:2})+' °C':'—';
}
el('targetForm').onsubmit=async event=>{
 event.preventDefault();
 const save=el('targetSave'), message=el('targetMessage'), target=targetInput.valueAsNumber;
 if(!Number.isFinite(target))return;
 save.disabled=true;
 try{
  const response=await fetch('/reglages/consigne',{method:'POST',headers:{'Content-Type':'application/json'},
   body:JSON.stringify({temperature_C:target}),signal:AbortSignal.timeout(6000)});
  message.textContent=await response.text();
  if(response.ok){targetEdited=false;refresh()}
 }catch{message.textContent='Impossible de joindre la centrale.'}
 finally{save.disabled=false}
};
function render(m,live){
 renderRadio(m.radio,live);
 renderProbe(m.probe,live);
 renderRegulation(m.regulation);
 const raw=m.adc_brut_12_bits;
 const conversion=m.analogique;
 rawAndConverted('panel',raw?.thermistance_panneau,conversion?.panneau_C,'°C');
 rawAndConverted('outside',raw?.thermistance_exterieure,conversion?.exterieur_C,'°C',
                  raw?.thermistance_exterieure===0?'Sonde absente':'');
 const sense=conversion?.gpio33_mV;
 const supply=conversion?.alimentation_V;
 el('supply').textContent=Number.isFinite(supply)?(conversion.alimentation_etalonnage?'':'≈ ')+
  supply.toLocaleString('fr-FR',{minimumFractionDigits:2,maximumFractionDigits:2})+' V':'—';
 const supplyRaw=raw?.alimentation_principale;
 el('supplySense').textContent=Number.isFinite(supplyRaw)?
  supplyRaw+' points ADC'+(Number.isFinite(sense)&&sense>0?' · '+(sense/1000).toLocaleString('fr-FR',{maximumFractionDigits:3})+' V sur la broche':''):'—';
 const rail=conversion?.ligne_12V_V, railRaw=raw?.ligne_12V;
 el('aux').textContent=Number.isFinite(rail)?(conversion.ligne_12V_etalonnage?'':'≈ ')+
  rail.toLocaleString('fr-FR',{minimumFractionDigits:2,maximumFractionDigits:2})+' V':'—';
 el('auxRaw').textContent=Number.isFinite(railRaw)?railRaw+' points ADC'+
  (!Number.isFinite(rail)&&conversion?.gpio34_mV===null?' · hors plage mesurable':''):'';
 el('input').textContent=m.etat_gpio25??'—';el('low').textContent=m.sous_tension_detectee==null?'—':m.sous_tension_detectee?'Oui':'Non';
 el('command').textContent=m.etat_moteur??'—';el('duty').textContent=Number.isFinite(m.consigne_pct)?m.consigne_pct+' %':'—';
 const available=typeof m.essai_moteur==='boolean';
 el('slider').disabled=!live||!available||(!active&&(m.essai_moteur||m.ventilateur_tr_min!==0||m.sous_tension_detectee||m.etat_gpio25!==1||!m.repos_moteur_configure));
 el('remaining').textContent=m.essai_moteur?(m.reste_essai_s??'—')+' s restantes':active?'En cours…':el('slider').disabled?'Indisponible':'Prêt';
 el('testRpm').textContent=Number.isFinite(m.ventilateur_tr_min)?m.ventilateur_tr_min.toLocaleString('fr-FR')+' tr/min':'— tr/min';
 if(active&&!busy&&m.essai_moteur===false&&performance.now()-began>600)disarm();
 el('stop').disabled=!active&&!m.essai_moteur;
 if(!active&&!errorShown)el('motorMsg').textContent=live?(available?m.etat_moteur:'Banc de test sans moteur'):'Hors ligne';
 const n=m.ventilateur_tr_min, valid=Number.isFinite(n);
 el('motion').textContent=valid?(n>0?'En rotation':'À l’arrêt'):'État inconnu';
 el('rpm').textContent=(valid?n.toLocaleString('fr-FR'):'—')+' tr/min';
 const blades=el('blades'), pwm=m.consigne_pct;
 const secondsPerTurn=Number.isFinite(pwm)&&pwm>0?2*20/pwm:2;
 blades.style.setProperty('--fan-turn',secondsPerTurn+'s');
 blades.classList.toggle('spin',valid&&n>0);
 const missing=!live?'Connexion interrompue':m.lecture_en_cours?'Première lecture…':'Sonde indisponible';
 const sensorStatus=status=>status==='scl_bas'?'Horloge I²C bloquée à l’état bas'+(m.i2c.gpio_scl?' · GPIO '+m.i2c.gpio_scl:''):
                           status==='sda_bas'?'Données I²C bloquées à l’état bas'+(m.i2c.gpio_sda?' · GPIO '+m.i2c.gpio_sda:''):
                           status==='nack'?'Aucun acquittement à cette adresse':missing;
 sensor('home',m.interieur,sensorStatus(m.i2c?.['0x44']));
 sensor('air',m.air_entrant,sensorStatus(m.i2c?.['0x45']));
 const panelTemperature=conversion?.panneau_C;
 sensor('roof',{temperature_C:panelTemperature},Number.isFinite(panelTemperature)?'Thermistance du panneau':missing);
 el('fresh').textContent=live?'Relevé à '+new Date().toLocaleTimeString('fr-FR'):'Connexion interrompue';
}
let active=false,errorShown=false,pulse=0,busy=false,refreshTimer=0,reading=false,began=0,queued=false,debounce=0,epoch=0;
let lastMeasures={},failedReads=0;
async function refresh(){
 if(reading)return;reading=true;clearTimeout(refreshTimer);
 const c=new AbortController(),timer=setTimeout(()=>c.abort(),8000);
 try{
  const r=await fetch('/api/mesures/details?vue=accueil',{cache:'no-store',signal:c.signal});
  if(!r.ok)throw Error();
  const measures=await r.json();
  render(measures,true);lastMeasures=measures;failedReads=0;
 }catch{
  failedReads=Math.min(failedReads+1,3);render(lastMeasures,false);
 }finally{
  reading=false;clearTimeout(timer);
  refreshTimer=setTimeout(refresh,active?950:5000*(failedReads?2**(failedReads-1):1));
 }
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
  if(!r.ok){disarm();errorShown=true;el('motorMsg').textContent=text||'Commande refusée';return}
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
  el('remaining').textContent=start?'Demande de démarrage…':'Consigne en cours d’envoi…';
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

#define VENTI_STRING_INNER(value) #value
#define VENTI_STRING(value) VENTI_STRING_INNER(value)

static const char installPage[] = UI_START R"HTML(
<html lang="fr"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Mise à jour et récupération · Venti’Connect</title>)HTML" UI_CSS R"HTML(
<style>
main{max-width:620px}.actions{display:grid;gap:14px}.actions h2{font-size:18px}
.actions .note{margin:8px 0 14px}button{width:100%}#result{padding:12px 0}
#result:empty{display:none}summary{cursor:pointer}details button{margin-top:10px}
#install-progress:not([hidden]){display:flex;align-items:center;gap:12px;margin:0 0 16px}
#install-bar{flex:1;min-width:0;height:14px;accent-color:#116552}
#install-percent{font-variant-numeric:tabular-nums;font-weight:650}#open-home:not([hidden]){margin-bottom:16px}
#recover{background:#834326}#recover:disabled{background:#e5ebe6;color:#536660}
</style>
<main><header><a href="/">← Venti’Connect</a><small>)HTML" DEVICE_LABEL R"HTML( · v)HTML" VENTI_VERSION R"HTML(</small></header>
<h1>Mise à jour et récupération</h1>
<p class="note">Une installation peut remplacer l’ancienne application et redémarre la carte. Maintiens l’alimentation.</p>
<p id="result" role="status"></p>
<div id="install-progress" hidden><progress id="install-bar" aria-label="Progression de l’étape"></progress><span id="install-percent" aria-hidden="true"></span></div>
<p id="open-home" hidden><a href="/">Ouvrir l’accueil</a></p>
<div class="actions">
<section class="box"><h2>Dernière version</h2>
<p class="note">Télécharge la dernière version compatible depuis GitHub.</p>
<button id="auto" type="button">Mettre à jour depuis GitHub</button></section>
<form id="firmware-form" class="box">
<label for="image">Fichier du firmware</label><input type="file" id="image" accept=".bin" required>
<p class="note">Choisis un fichier d’application VentiDiagnostic ou Boisurel.</p>
<button id="send" type="submit">Installer le fichier</button></form>
<section class="box" id="boisurel-section"><h2>Récupération Boisurel</h2>
<p class="note">Télécharge et vérifie l’application d’origine. Les données et réglages ne sont pas réinstallés.</p>
<button id="recover" type="button">Restaurer Boisurel depuis GitHub</button></section>
<details class="box"><summary>Applications déjà en mémoire</summary>
<p class="note" id="stock-note">Si la carte contient encore la copie d’origine de Boisurel, elle vérifie son empreinte et redémarre dessus. Si la copie est absente, utilise la récupération Boisurel plus haut.</p>
<button id="stock" type="button" aria-describedby="stock-note">Démarrer Boisurel depuis la mémoire</button>
<p class="warning" id="rollback-note"><strong>Le retour marque la version active comme invalide pour le démarrage.</strong> La carte choisit une application précédente valide en mémoire. Pour revenir à la version actuelle, tu devras peut-être la réinstaller.</p>
<button id="rollback" type="button" aria-describedby="rollback-note">Revenir à l’application précédente</button></details>
</div>
<footer><nav><a href="/partitions">Mémoire</a><a href="https://github.com/sctfic/Venti-connect" rel="noreferrer" target="_blank">Dépôt GitHub</a></nav></footer></main>
<script>
const el=id=>document.getElementById(id);
const form=el('firmware-form'), message=el('result'), image=el('image');
const progressArea=el('install-progress'), progressBar=el('install-bar'), percent=el('install-percent'), homeLink=el('open-home');
const buttons=['send','auto','recover','rollback','stock'].map(el);
const board=')HTML" BUNDLE_NAME R"HTML(', version=')HTML" VENTI_VERSION R"HTML(';
const referenceSize=)HTML" VENTI_STRING(VENTI_REFERENCE_SIZE) R"HTML(;
const base='https://raw.githubusercontent.com/sctfic/Venti-connect/main/distribution/';
el('boisurel-section').hidden=board!=='esp32';
const storedImage=board==='esp32'?'la copie d’origine de Boisurel':'l’image de référence du banc';
if(board!=='esp32'){
 el('stock-note').textContent='Si le banc contient encore son image de référence, il vérifie son empreinte et redémarre dessus.';
 el('stock').textContent='Démarrer l’image de référence du banc';
}

async function perform(action){
 buttons.forEach(button=>button.disabled=true);
 image.disabled=true;
 homeLink.hidden=true;
 let restarting=false;
 try{restarting=await action()}
 catch(error){message.textContent=error.message||'Connexion interrompue. Vérifie la version active.'}
 finally{
  if(!restarting){
   progressArea.hidden=true;
   buttons.forEach(button=>button.disabled=false);
   image.disabled=false;
  }
 }
}

function showProgress(stage,loaded,total){
 progressArea.hidden=false;
 if(message.textContent!==stage)message.textContent=stage;
 if(total>0){
  const value=Math.min(100,Math.floor(100*loaded/total));
  progressBar.max=100;
  progressBar.value=value;
  percent.textContent=value+' %';
 }else{
  progressBar.removeAttribute('value');
  percent.textContent='';
 }
}

async function download(name,maxSize){
 const stage='Téléchargement depuis GitHub…';
 showProgress(stage);
 const response=await fetch(base+name,{
  cache:'no-store',credentials:'omit',referrerPolicy:'no-referrer',signal:AbortSignal.timeout(45000)
 });
 if(response.status===404&&name==='boisurel.esp32.bin')
  throw Error('Le fichier Boisurel est absent du dépôt. Tu peux choisir ta copie locale sur cette page.');
 if(!response.ok)throw Error('Téléchargement impossible (HTTP '+response.status+').');
 const length=Number(response.headers.get('Content-Length'));
 if(length>maxSize)throw Error('La taille annoncée est incompatible avec cette carte.');
 const reader=response.body.getReader(), chunks=[];
 let received=0;
 // A compressed response can carry a Content-Length different from the decoded bytes.
 const total=response.headers.get('Content-Encoding')?0:length;
 while(true){
  const {done,value}=await reader.read();
  if(done)break;
  received+=value.byteLength;
  if(received>maxSize){await reader.cancel();throw Error('Le fichier dépasse la taille maximale.')}
  chunks.push(value);
  showProgress(stage,received,received>total?0:total);
 }
 const bytes=new Uint8Array(received);
 let offset=0;
 for(const chunk of chunks){bytes.set(chunk,offset);offset+=chunk.length}
 return bytes;
}

class TransferError extends Error {}

function postImage(path,body,replace=false,uploadStage='',processingStage='Vérification finale par la centrale…'){
 return new Promise((resolve,reject)=>{
  const request=new XMLHttpRequest();
  request.open('POST',path);
  request.timeout=135000;
  request.setRequestHeader('Content-Type','application/octet-stream');
  if(replace)request.setRequestHeader('X-Venti-Replace','oui');
  if(body!==undefined){
   showProgress(uploadStage,0,body.size??body.byteLength);
   request.upload.onprogress=event=>showProgress(uploadStage,event.loaded,event.lengthComputable?event.total:0);
   request.upload.onload=()=>showProgress(processingStage);
  }else showProgress(processingStage);
  request.onload=()=>resolve(request);
  request.onerror=()=>reject(new TransferError('Connexion interrompue pendant la mise à jour.'));
  request.ontimeout=()=>reject(new TransferError('La centrale a mis trop de temps à répondre.'));
  request.onabort=()=>reject(new TransferError('Envoi interrompu.'));
  request.send(body??null);
 });
}

function answer(response){
 if(response.status<200||response.status>=300)
  throw Error(response.responseText||('Requête refusée (HTTP '+response.status+').'));
}

async function getUpdateStatus(){
 try{
  const response=await fetch('/api/update/status',{cache:'no-store',signal:AbortSignal.timeout(2500)});
  if(response.ok){
   const state=await response.json();
   if(typeof state.demarrage==='string'&&typeof state.version==='string')return state;
  }
 }catch{/* La carte peut être en cours de redémarrage. */}
 return null;
}

function returnToHomeAfterUpdate(confirmedAt,previousBoot,expectedVersion){
 showProgress('La centrale redémarre. Patiente quelques secondes…');
 const wait=Math.max(4000,10000-(performance.now()-confirmedAt));
 const deadline=performance.now()+wait+45000;
 let waitingForMeasures=false;
 async function check(){
  const state=await getUpdateStatus();
  try{
   if(!state||(!state.redemarrage&&state.demarrage!==previousBoot)){
    const home=await fetch('/',{cache:'no-store',signal:AbortSignal.timeout(2500)});
    const boot=home.headers.get('X-Venti-Boot');
    if(home.ok&&(!boot||boot!==previousBoot)){
     const versionMatches=!expectedVersion||(state?state.version===expectedVersion:
       (await home.text()).includes(' · v'+expectedVersion+'</p>'));
     if(!versionMatches){
      progressArea.hidden=true;
      message.textContent='La centrale répond, mais la version attendue n’a pas démarré.';
      homeLink.hidden=false;
      return;
     }
     if(state){
      waitingForMeasures=true;
      showProgress('La centrale a redémarré. Connexion aux mesures…');
      const measures=await fetch('/api/mesures',{cache:'no-store',signal:AbortSignal.timeout(2500)});
      if(!measures.ok)throw Error('Mesures indisponibles');
      const sample=await measures.json();
      if(typeof sample?.mode!=='string'&&typeof sample?.lecture_en_cours!=='boolean')throw Error('Mesures indisponibles');
     }
     location.replace('/');
     return;
    }
   }
  }catch{/* La carte peut être en cours de redémarrage. */}
  if(performance.now()<deadline)setTimeout(check,2000);
  else{
   progressArea.hidden=true;
   message.textContent=waitingForMeasures?'La centrale a redémarré, mais les mesures ne répondent pas.':
     'La centrale n’a pas confirmé son redémarrage. Réessaie d’ouvrir l’accueil.';
   homeLink.hidden=false;
  }
 }
 setTimeout(check,wait);
}

async function verifyReference(file,required){
 if(file instanceof Blob ? file.size!==referenceSize : file.byteLength!==referenceSize){
  if(required)throw Error('La taille du fichier Boisurel ne correspond pas à la référence.');
  return false;
 }
 const check=await postImage('/verification',file,false,'Envoi du fichier pour vérification…',
                             'Contrôle de l’empreinte par la centrale…');
 if(!required&&check.status===400&&check.getResponseHeader('X-Venti-Reference')==='mismatch')return false;
 answer(check);
 return true;
}

async function install(path,file,prompt,replace=false,expectedVersion=''){
 if(!confirm(prompt)){message.textContent='Opération annulée.';return false}
 const confirmedAt=performance.now();
 showProgress('Préparation de l’installation…');
 let previousBoot=(await getUpdateStatus())?.demarrage;
 try{
  const response=await postImage(path,file,replace,'Envoi du firmware à la centrale…',
   file===undefined?'Sélection de l’application…':'Finalisation et vérification de l’image par la centrale…');
  answer(response);
  previousBoot=previousBoot??response.getResponseHeader('X-Venti-Boot');
 }catch(error){
  // The SDK rolls back and restarts before replying on this route.
  if(path!=='/revenir'||!(error instanceof TransferError))throw error;
 }
 returnToHomeAfterUpdate(confirmedAt,previousBoot,expectedVersion);
 return true;
}

el('auto').onclick=()=>perform(async()=>{
 const data=await download(board+'.vcu',2110000);
 const chipId=board==='esp32'?0:9;
 if(data.length<20||String.fromCharCode(...data.slice(0,4))!=='VNT1'||data[4]!==chipId)
  throw Error('Paquet incompatible avec cette carte.');
 const next=Array.from(data.slice(5,8));
 const number=parts=>parts.reduce((sum,part)=>sum*256+Number(part),0);
 if(number(next)<=number(version.split('.'))){
  message.textContent='Version '+version+' à jour.';
  return false;
 }
 answer(await postImage('/update/check',data,false,'Envoi du paquet pour vérification…',
                        'Authentification du paquet par la centrale…'));
 const nextVersion=next.join('.');
 return install('/update/github',data,'Installer la version '+nextVersion+' et redémarrer ?',true,nextVersion);
});

form.onsubmit=event=>{
 event.preventDefault();
 const file=image.files[0];
 if(!file)return;
 return perform(async()=>{
  if(file.size===0||file.size>2097152)throw Error('Choisis un fichier d’application de taille compatible.');
  const requiresReference=board==='esp32'&&file.name.toLowerCase()==='boisurel.esp32.bin';
  if(await verifyReference(file,requiresReference))
   return install('/boisurel',file,'Restaurer l’application d’origine vérifiée et redémarrer ?');
  return install('/update',file,'Installer '+file.name+', remplacer l’ancienne application et redémarrer ?',true);
 });
};

el('recover').onclick=()=>perform(async()=>{
 if(board!=='esp32')return false;
 const file=await download('boisurel.esp32.bin',referenceSize);
 await verifyReference(file,true);
 return install('/boisurel',file,'Restaurer l’application Boisurel vérifiée et redémarrer ?');
});
el('stock').onclick=()=>perform(()=>install('/boisurel',undefined,'Vérifier '+storedImage+' en mémoire et redémarrer dessus ?'));
el('rollback').onclick=()=>perform(()=>install('/revenir',undefined,
 'Revenir à l’application précédente et marquer la version active comme invalide au démarrage ? Tu devras peut-être la réinstaller pour y revenir.'));
</script></html>)HTML";

#undef VENTI_STRING
#undef VENTI_STRING_INNER

static const char rebootPage[] = UI_START R"HTML(
<html lang="fr"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Redémarrage · Venti’Connect</title>)HTML" UI_CSS R"HTML(
<main style="max-width:540px"><a href="/">← Venti’Connect</a><h1>Redémarrer la carte</h1>
<form method="post" action="/reboot" class="box"><p>La connexion sera interrompue quelques instants. Les réglages seront conservés.</p>
<button style="margin-top:20px" type="submit">Redémarrer maintenant</button></form></main></html>)HTML";
#if CONFIG_IDF_TARGET_ESP32
static const char historyPage[] = UI_START R"HTML(
<html lang="fr"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Historique sur 72 h · Venti’Connect</title>)HTML" UI_CSS R"HTML(
<style>
.plot{margin:14px 0}.plot h2{font-size:18px}.plot canvas{display:block;width:100%;height:174px}.legend{display:flex;flex-wrap:wrap;gap:4px 16px;margin:6px 0 0}.legend label{font-weight:500}.legend input{accent-color:currentColor}#reading{margin:10px 0;min-height:44px}.plot .note{margin-top:5px}
</style>
<main><header><a href="/">← Venti’Connect</a><a href="https://probe.lpz.ovh/plotsChart.html?station=VP2_Serramoune&amp;sensorList=irradiance:solar,temperature:inTemp,temperature:outTemp,humidity:inHumidity,humidity:outHumidity" rel="noreferrer" target="_blank">Ouvrir les graphiques Probe ↗</a></header>
<h1>Historique des 72 dernières heures</h1><p id="status" class="note" role="status">Chargement des relevés…</p>
<p id="reading" class="note">Survole un graphique pour consulter ses valeurs.</p><div id="plots"></div></main>
<template id="plot-template"><section class="box plot"><h2></h2><canvas role="img"></canvas><div class="legend"></div><p class="note"></p></section></template>
<script>
const el=id=>document.getElementById(id);
const hour=3600, windowSeconds=72*hour;
const date=new Intl.DateTimeFormat('fr-FR',{weekday:'short',hour:'2-digit',minute:'2-digit'});
const number=new Intl.NumberFormat('fr-FR',{maximumFractionDigits:2});
const groups=[
 ['Températures','°C',[['Probe extérieur','#136453','probe',1],['Probe intérieur','#0762a0','probe',2],
  ['Venti intérieur','#6d458b','venti',1],['Air entrant Venti','#a04a1a','venti',2],['Sous les tuiles','#ae1b53','venti',3]]],
 ['Humidités','%',[['Probe extérieur','#136453','probe',3],['Probe intérieur','#0762a0','probe',4],
  ['Venti intérieur','#6d458b','venti',4],['Air entrant Venti','#a04a1a','venti',5]]],
 ['Irradiance','W/m²',[['Probe solaire','#a6530b','probe',6]]],
 ['Pluie','mm',[['Probe par intervalle','#0762a0','probe',5]]],
 ['Vitesse moteur','tr/min',[['Venti · maximum sur 5 min','#6d458b','venti',6]]]
];
let data={probe:[],venti:[]},end=Date.now()/1000,cursor=null;
const range=()=>[end-windowSeconds,end];
const axes={left:53,right:10,top:14,bottom:29};
const plots=groups.map(([title,unit,series])=>{
 const section=el('plot-template').content.firstElementChild.cloneNode(true);
 section.querySelector('h2').textContent=title+' ('+unit+')';
 const canvas=section.querySelector('canvas'), note=section.querySelector('.note');
 canvas.setAttribute('aria-label',title+' sur les 72 dernières heures');
 const choices=series.map(([name,color,source,index])=>{
  const label=document.createElement('label'), box=document.createElement('input');
  box.type='checkbox';box.checked=true;label.style.color=color;
  label.append(box,name);section.querySelector('.legend').append(label);
  box.onchange=()=>{cursor=null;drawAll()};
  return {name,color,source,index,box};
 });
 const plot={canvas,note,choices,unit};
 canvas.onpointermove=event=>{
  const pos=event.clientX-canvas.getBoundingClientRect().left;
  const fraction=Math.max(0,Math.min(1,(pos-axes.left)/(canvas.clientWidth-axes.left-axes.right)));
  cursor=range()[0]+fraction*windowSeconds;
  const values=choices.filter(choice=>choice.box.checked).map(choice=>{
   const points=visible(choice);
   const nearest=points.reduce((best,row)=>Math.abs(row[0]-cursor)<Math.abs((best?.[0]??Infinity)-cursor)?row:best,null);
   const maxDistance=choice.source==='probe'?hour:Math.max(300,8*windowSeconds/canvas.clientWidth);
   return nearest&&Math.abs(nearest[0]-cursor)<=maxDistance?
    choice.name+' '+number.format(nearest[choice.index])+' '+unit+' ('+new Date(nearest[0]*1000).toLocaleTimeString('fr-FR',{hour:'2-digit',minute:'2-digit'})+')':null;
  }).filter(Boolean);
  el('reading').textContent=date.format(cursor*1000)+' · '+(values.join(' · ')||'Aucune mesure à cette heure');
  drawAll();
 };
 canvas.onpointerleave=()=>{cursor=null;drawAll()};
 el('plots').append(section);
 return plot;
});
function visible(choice){
 const [from,to]=range();
 return data[choice.source].filter(row=>row[0]>=from&&row[0]<=to&&Number.isFinite(row[choice.index]));
}
function draw(plot){
 const {canvas,note,choices}=plot, width=canvas.clientWidth, height=canvas.clientHeight, ratio=devicePixelRatio||1;
 if(!width)return;
 if(canvas.width!==Math.round(width*ratio)||canvas.height!==Math.round(height*ratio)){
  canvas.width=Math.round(width*ratio);canvas.height=Math.round(height*ratio);
 }
 const ctx=canvas.getContext('2d');ctx.setTransform(ratio,0,0,ratio,0,0);ctx.clearRect(0,0,width,height);
 const lines=choices.filter(choice=>choice.box.checked).map(choice=>({choice,points:visible(choice)}));
 const values=lines.flatMap(({choice,points})=>points.map(row=>row[choice.index]));
 note.textContent=values.length?'':choices.some(choice=>choice.box.checked)?'Aucun relevé disponible sur cette période.':'Sélectionne une série.';
 if(!values.length)return;
 const bottom=height-axes.bottom,right=width-axes.right;
 const from=range()[0];
 const x=stamp=>axes.left+(stamp-from)/windowSeconds*(right-axes.left);
 const lowest=Math.min(...values),highest=Math.max(...values);
 const span=Math.max(1,highest-lowest), min=lowest-span*.08,max=highest+span*.08;
 const y=value=>bottom-(value-min)/(max-min)*(bottom-axes.top);
 ctx.font='11px system-ui';ctx.fillStyle='#516562';ctx.strokeStyle='#dbe4dd';ctx.lineWidth=1;
 for(let i=0;i<4;i++){
  const value=min+(max-min)*i/3, py=y(value);
  ctx.beginPath();ctx.moveTo(axes.left,py);ctx.lineTo(right,py);ctx.stroke();
  ctx.fillText(number.format(value),2,py+4);
 }
 for(let i=0;i<4;i++){
  const stamp=from+i*24*hour, label=date.format(stamp*1000);
  ctx.fillText(label,Math.max(axes.left,Math.min(x(stamp),right-ctx.measureText(label).width)),height-6);
 }
 for(const {choice,points} of lines){
  ctx.strokeStyle=ctx.fillStyle=choice.color;ctx.lineWidth=2;ctx.beginPath();
  let prev=0;
  for(const row of points){
   const px=x(row[0]),py=y(row[choice.index]);
   if(prev&&row[0]-prev<=(choice.source==='probe'?5400:450))ctx.lineTo(px,py);else ctx.moveTo(px,py);
   prev=row[0];
  }
  ctx.stroke();
  if(points.length<=140)for(const row of points){ctx.beginPath();ctx.arc(x(row[0]),y(row[choice.index]),2,0,Math.PI*2);ctx.fill()}
 }
 if(cursor!==null){ctx.strokeStyle='#718780';ctx.lineWidth=1;ctx.beginPath();ctx.moveTo(x(cursor),axes.top);ctx.lineTo(x(cursor),bottom);ctx.stroke()}
}
function drawAll(){plots.forEach(draw)}
async function load(url){
 const response=await fetch(url,{cache:'no-store',signal:AbortSignal.timeout(8000)});
 if(!response.ok)throw Error('HTTP '+response.status);
 const result=await response.json();
 if(!Array.isArray(result.points))throw Error('Série indisponible');
 return result;
}
async function refresh(){
 const [probe,venti]=await Promise.allSettled([load('/api/historique/probe'),load('/api/historique/venti')]);
 if(probe.status==='fulfilled')data.probe=probe.value.points;
 if(venti.status==='fulfilled')data.venti=venti.value.points;
 end=(venti.status==='fulfilled'&&venti.value.fin)||Date.now()/1000;
 const source=[['Probe',probe],['Venti’Connect',venti]].map(([label,result])=>{
  if(result.status==='rejected')return label+' indisponible';
  const count=result.value.points.length;
  return label+' · '+(count?count+' relevés':'aucun relevé');
 });
 el('status').textContent=source.join(' / ');
 drawAll();
}
new ResizeObserver(drawAll).observe(el('plots'));
refresh();setInterval(refresh,60000);
</script></html>)HTML";
#endif
#undef UI_START
#undef UI_CSS
#undef DEVICE_LABEL
#undef BUNDLE_NAME
