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
#fresh{font-size:13px;color:inherit}.hero{background:#113d41;border-radius:22px;color:#f5fbf6;display:grid;grid-template-columns:43% 57%;overflow:hidden;align-items:center;margin-top:20px}
.home-header{flex-wrap:nowrap}.main-menu{position:relative;margin-left:auto}.main-menu summary{display:flex;align-items:center;justify-content:center;list-style:none;width:46px;height:46px;border:1px solid #cbd8d3;border-radius:12px;color:#116552;background:white;cursor:pointer}.main-menu summary::-webkit-details-marker{display:none}.main-menu summary:focus-visible{outline:3px solid #df833d;outline-offset:3px}.main-menu[open] summary{background:#116552;color:white}.main-menu nav{position:absolute;right:0;top:calc(100% + 10px);z-index:20;display:flex;flex-direction:column;align-items:stretch;gap:0;width:min(290px,calc(100vw - 32px));padding:6px;border:1px solid #cbd8d3;border-radius:14px;background:white;box-shadow:0 12px 30px #172f3420}.main-menu nav a{padding:12px;border-radius:9px;color:#172f34;font-weight:550}.main-menu nav a:hover{background:#edf4ee;text-decoration:none}
.motor{padding:clamp(22px,4vw,42px)}.motor .caps{color:#a6d6c5}.motor h2{font-size:clamp(24px,4vw,42px);letter-spacing:-.035em;margin-top:8px;line-height:1.15}
#rpm{font-variant-numeric:tabular-nums;margin:9px 0 18px;font-size:19px}.motor .note{color:#c7e1d9;max-width:265px}.house{width:100%;display:block}
.cards{display:grid;grid-template-columns:repeat(3,1fr);gap:14px;margin-top:16px}.cards h2{font-size:17px;font-weight:620}
.air-estimate{margin-top:16px}.air-estimate h2{font-size:18px}.air-estimate dl{margin:12px 0;grid-template-columns:repeat(auto-fit,minmax(145px,1fr));gap:10px}.air-estimate dd{font-size:22px}.air-estimate details{margin-top:8px;font-size:13px;color:#516562}.air-estimate summary{cursor:pointer}.air-estimate .note{overflow-wrap:anywhere}
.num{font-size:clamp(32px,4vw,46px);font-variant-numeric:tabular-nums;letter-spacing:-.045em;font-weight:620;margin:10px 0 4px}
.num span{font-size:21px;letter-spacing:0;font-weight:450}.point{display:inline-grid;place-items:center;border-radius:50%;width:25px;height:25px;margin-right:8px;font-size:13px}
.roof{background:#f6d1af}.inlet{background:#a1dfd0}.inside{background:#cae4fb}
#blades{transform-origin:306px 131px}.spin{animation:turn var(--fan-turn,2s) linear infinite}@keyframes turn{to{transform:rotate(360deg)}}
@media(prefers-reduced-motion:reduce){.spin{animation:none}}@media(max-width:730px){.cards,.hero{grid-template-columns:1fr}.motor{padding-bottom:0}.house{max-width:430px;margin:auto}.cards .box{display:grid;grid-template-columns:1fr auto;align-items:center;column-gap:8px}.num{grid-area:1/2/3/3;margin:0}.cards h2{font-size:16px}.line{margin-bottom:14px;gap:0}nav{gap:12px}}
.details{margin-top:15px}.details h2{font-size:19px}
.radio-summary{cursor:pointer}.radio-summary .radio-title{font-size:19px;font-weight:600}.radio-summary small{margin-left:12px}.radio-summary:focus-visible{outline:3px solid #df833d;outline-offset:3px}
.season-summary{min-height:28px}
.probe-fields{display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1fr);gap:16px}.probe-fields select{display:block;width:100%;margin:6px 0 18px;padding:12px;border:1px solid #b4c8bf;border-radius:9px;font:inherit;color:inherit;background:white}.probe-actions{display:flex;justify-content:space-between;align-items:flex-end;gap:14px;flex-wrap:wrap}.probe-links{margin-left:auto;text-align:right}.probe-fields select:focus-visible{outline:3px solid #df833d;outline-offset:3px}
@media(max-width:480px){.probe-fields{grid-template-columns:minmax(0,1fr);gap:0}}
#motorModeToggle{position:relative;display:inline-grid;grid-template-columns:1fr 1fr;gap:0;min-width:210px;padding:4px;margin-top:12px;border:1px solid #6c9996;border-radius:30px;background:#0b3035;color:#c7e1d9;font-size:14px}#motorModeToggle[hidden]{display:none}#motorModeToggle::before{content:'';position:absolute;inset:4px auto 4px 4px;width:calc(50% - 4px);border-radius:24px;background:#d8f1e7;transition:transform .18s ease}#motorModeToggle[aria-checked=false]::before{transform:translateX(100%)}#motorModeToggle span{position:relative;z-index:1;padding:8px 14px}#motorModeToggle[aria-checked=true] span:first-child,#motorModeToggle[aria-checked=false] span:last-child{color:#113d41}#motorModeToggle:disabled{opacity:.55}.fresh-line{display:flex;justify-content:flex-end;margin:12px 0}
.hero-controls{grid-column:1/-1;display:flex;justify-content:space-between;align-items:center;gap:20px;flex-wrap:wrap;padding:clamp(22px,4vw,42px) clamp(22px,4vw,42px) 0}.motor-toolbar{display:flex;align-items:center;gap:12px;flex-wrap:wrap}.hero-controls #motorModeToggle{min-width:170px;margin:0}.hero-controls #motorModeToggle span{padding:8px 10px}.mode-current{font-size:14px;color:#d8eee4}.hero-target{display:flex;align-items:center;gap:10px;flex-wrap:wrap;max-width:320px}.hero-target label{flex:1 0 100%;color:#c7e1d9}.hero-target input{width:110px;margin:0;padding:10px}.hero-target button{padding:10px 14px;background:#d8f1e7;color:#113d41}.hero-target #targetMessage{flex-basis:100%;color:#c7e1d9}.house-panel{margin:0;padding:12px 20px 24px}.house-panel figcaption{color:#c7e1d9;text-align:center}.hero .motor{align-self:start;padding-top:24px;padding-bottom:24px}
.hero-target{display:block;width:280px;max-width:100%}.hero-target label{display:flex;align-items:center;justify-content:space-between;gap:12px}.hero-target output{color:#f5fbf6;font-size:18px;font-weight:650;white-space:nowrap}.hero-target input[type=range]{appearance:auto;accent-color:#bde8cf;display:block;width:100%;min-height:38px;padding:0;border:0;margin:6px 0 0;background:transparent;cursor:pointer}.hero-target input:disabled{opacity:.45}.hero-target #targetMessage{min-height:20px;margin-top:4px}.house-panel figcaption{display:flex;justify-content:center;gap:6px 14px;flex-wrap:wrap}
.hero .motor{min-width:0;padding:clamp(22px,4vw,42px)}.hero .mode-current{margin-bottom:12px}.hero #motorModeToggle{min-width:170px;margin:0}.hero #motorModeToggle span{padding:8px 10px}.hero-target{margin-top:22px}.hero .motor #rpm{margin:22px 0 0}.house-panel{align-self:center}.supply-low{color:#ffb29f;font-weight:700}.supply-warning{font-size:14px}.supply-warning p{margin-top:6px}
#supplyVoltage{display:inline;padding:0;border:0;border-radius:3px;background:transparent;color:inherit;font:inherit;text-decoration:underline;text-underline-offset:3px}#supplyVoltage.supply-unread{color:#ffada0;font-weight:700;animation:supplyPulse 1.4s ease-in-out infinite}@keyframes supplyPulse{50%{opacity:.35}}@media(prefers-reduced-motion:reduce){#supplyVoltage.supply-unread{animation:none}}#supplyDialog{width:min(720px,92vw);max-height:85vh;border:1px solid #cbd8d3;border-radius:20px;padding:24px;color:#172f34;background:white}#supplyDialog::backdrop{background:#102e36aa}#supplyDialog h2{margin:0 0 16px}#supplyDialog table{border-collapse:collapse;width:100%;font-size:13px;margin:16px 0}#supplyDialog th,#supplyDialog td{text-align:left;padding:9px 5px;border-bottom:1px solid #dbe4dd}.supply-table{overflow:auto}#supplyDialog .buttons{justify-content:flex-end}
#forceSpeed{appearance:auto;accent-color:#116552;padding:0;border:0;margin:6px 0 0;background:transparent;min-height:44px}
.buttons{display:flex;gap:12px;align-items:center;flex-wrap:wrap;margin-top:14px}.buttons button{font-size:15px}.buttons #forceStop{background:#a0392a}.buttons #forceStop:disabled{background:#eee;color:#737373}.buttons p{font-size:14px}
.target-layout{margin-top:16px}
.simulation{margin:0;min-width:0}.simulation figcaption{font-weight:600}.simulation canvas:not([hidden]){display:block;width:100%;height:220px}
.simulation-controls{display:flex;flex-wrap:wrap;gap:12px;margin:12px 0}.simulation-controls label{flex:1;min-width:150px}.simulation-controls select{display:block;width:100%;padding:12px;margin-top:6px;border:1px solid #b4c8bf;border-radius:9px;font:inherit;background:white;color:inherit}.simulation-controls input{margin-bottom:0}.simulation-controls :focus-visible{outline:3px solid #df833d;outline-offset:3px}
.simulation-controls input[type=range]{appearance:auto;accent-color:#116552;padding:0;border:0;min-height:44px;background:transparent}.simulation-controls output{display:block;font-size:16px;font-weight:600;margin-top:6px}
@media(max-width:640px){.target-layout{grid-template-columns:1fr}}
dl{display:grid;grid-template-columns:repeat(auto-fit,minmax(185px,1fr));gap:18px;margin-bottom:0}dt{font-size:14px;color:#516562}dd{margin:3px 0;font-size:20px;font-weight:600}dd small{display:block;font-weight:400}
</style>
<main><header class="home-header"><div class="brand"><svg viewBox="0 0 36 36" aria-hidden="true"><rect width="36" height="36" rx="11" fill="#116552"/><path d="M7 17h16a4 4 0 10-4-4M11 22h12a4 4 0 11-4 4M9 12h4" fill="none" stroke="#e4f8ce" stroke-width="2.2" stroke-linecap="round"/></svg>Venti’Connect</div>
<details class="main-menu" id="mainMenu"><summary aria-label="Menu de navigation" aria-expanded="false"><svg width="24" height="24" viewBox="0 0 24 24" aria-hidden="true"><path d="M4 6h16M4 12h16M4 18h16" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"/></svg></summary>
<nav aria-label="Navigation principale"><a href="/historique">Historique et prévisions</a><a href="/update">Mise à jour et récupération</a><a href="/reboot">Redémarrer</a><a href="/api/mesures">JSON simplifié</a><a href="/api/mesures/details">JSON complet</a></nav></details></header>
<section class="hero"><div class="motor"><p class="mode-current" id="activeMotorMode">Mode : en attente</p><button id="motorModeToggle" type="button" role="switch" aria-checked="true" aria-label="Pilotage automatique" disabled hidden><span>▶ <b id="switchRunLabel">Auto</b></span><span>Ⅱ Pause</span></button>
<form id="targetForm" class="hero-target"><label for="temperatureTarget">Température de consigne<output id="targetValue" for="temperatureTarget">—</output></label>
<input id="temperatureTarget" type="range" min="0" max="50" step="0.1" value="21" disabled aria-describedby="targetMessage"><p class="note" id="targetMessage" role="status"></p></form>
<p id="rpm">— tr/min</p></div><figure class="house-panel">
<svg class="house" viewBox="0 0 500 260" role="img" aria-label="Températures du collecteur, du flux moteur et de l’intérieur de la maison, en degrés Celsius.">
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
<circle cx="219" cy="97" r="23" fill="#f6d1af"/><circle cx="355" cy="94" r="23" fill="#a1dfd0"/><circle cx="326" cy="199" r="23" fill="#cae4fb"/>
<g text-anchor="middle" dominant-baseline="central" fill="#193f43" font-size="12" font-weight="700"><text id="houseRoof" x="219" y="97">—</text><text id="houseAir" x="355" y="94">—</text><text id="houseInside" x="326" y="199">—</text></g></svg><figcaption class="note"><span>Alimentation · <button id="supplyVoltage" type="button" aria-haspopup="dialog" aria-controls="supplyDialog">—</button></span><span id="fresh" role="status">Lecture des mesures…</span><span id="supplyAckMessage" role="status"></span></figcaption></figure></section>
<section class="box air-estimate" aria-labelledby="airEstimateTitle"><h2 id="airEstimateTitle">Débit et puissance thermique estimés</h2><dl>
<div><dt>Débit d’air</dt><dd id="estimatedFlow">—</dd></div>
<div><dt id="estimatedHeatLabel">Apport à la pièce</dt><dd id="estimatedHeat">—</dd></div>
<div><dt>Gain air entrant / extérieur</dt><dd id="estimatedOutdoorGain">—</dd></div></dl>
<p class="note" id="estimateTemperatures">En attente des mesures.</p><p class="note">Estimation à l’air libre : les gaines et filtres réduisent le débit réel.</p>
<details><summary>Hypothèses du calcul</summary><p>Ventilateur 120 mm : référence CGFAN CGD12038HH12X, 5,142 m³/min à 5 000 tr/min. Débit proportionnel au régime mesuré. Puissance sensible = 20,1 × débit (m³/min) × écart de température (°C), avec une masse volumique de 1,2 kg/m³ et une capacité thermique de 1 005 J/(kg·°C). L’air entrant au moteur sert d’approximation de l’air insufflé ; les pertes en gaines et la consommation électrique ne sont pas déduites. L’extérieur provient de Probe, avec un relevé de moins de trois minutes. Watts instantanés, sans cumul en Wh. <a href="https://rdfans.com/wp-content/uploads/2024/10/12038E_data.jpg" target="_blank" rel="noreferrer">Tableau CGFAN ↗</a></p></details></section>
<section class="cards">
<article class="box"><h2><span class="point roof">1</span>Sonde collecteur thermique</h2><p class="num"><b id="roof">—</b> <span>°C</span></p><p class="note" id="roofNote">Thermistance du collecteur</p></article>
<article class="box"><h2><span class="point inlet">2</span>Sonde de flux moteur</h2><p class="num"><b id="air">—</b> <span>°C</span></p><p class="note" id="airNote">Air entrant</p></article>
<article class="box"><h2><span class="point inside">3</span><span id="homeSource">Température intérieure</span></h2><p class="num"><b id="home">—</b> <span>°C</span></p><p id="homeHumidity" hidden></p><p class="note" id="homeNote">En attente du premier relevé</p></article>
</section>
<details class="box details" id="motorForcePanel" hidden>
<summary class="radio-summary"><span class="radio-title">Forcer la vitesse</span><small id="forceStatus" hidden></small></summary>
<form id="forceForm" class="details">
<label for="forceSpeed">Vitesse cible · <output id="forceValue" for="forceSpeed">—</output></label>
<input id="forceSpeed" type="range" min="0" max="100" value="0" step="1" disabled aria-describedby="forceHint">
<p class="note" id="forceHint">Le forçage se termine au prochain arrêt calculé qui suit une demande de ventilation.</p>
<div class="buttons"><button id="forceSubmit" type="submit" disabled>Forcer la vitesse</button>
<button id="forceStop" type="button" disabled hidden>Stop</button><p class="note" id="motorControlMessage" role="status"></p></div>
</form></details>
<details class="box details" id="probePanel" hidden><summary class="radio-summary"><span class="radio-title">Météo Probe</span><small id="probeStatus" role="status">En attente…</small></summary>
<p class="note">Dernière mesure · <span id="probeAge">—</span></p>
<form id="probeForm" class="details">
<div class="probe-fields"><div><label for="probeHost">Nom DNS du serveur Probe</label><input id="probeHost" maxlength="95" placeholder="probe.lan" autocomplete="off" spellcheck="false"></div>
<div><label for="probeStation">Station météo</label><select id="probeStation"><option value="">Automatique si une seule station</option></select></div></div>
<div id="probeManualField" hidden><label for="probeManualStation">Identifiant de station</label>
<input id="probeManualStation" maxlength="63" autocomplete="off" spellcheck="false"></div>
<p class="note" id="probeStationsStatus" role="status"></p>
<div class="probe-actions"><div class="buttons"><button id="probeSave" type="submit">Enregistrer</button><p class="note" id="probeMessage" role="status"></p></div>
<p class="note probe-links"><a href="/api/probe/diagnostic">Requêtes et réponses Probe</a> · <a href="/api/probe/series">Suivi des séries Probe</a></p></div>
</form></details>
<details class="box details" id="regulationPanel" hidden>
<summary class="radio-summary season-summary"><span class="radio-title">Mode saisonnier</span></summary>
<dl><div><dt>Mode calculé</dt><dd id="seasonMode">—</dd></div>
<div><dt id="seasonMeanLabel">Moyenne extérieure sur 72 h</dt><dd id="seasonMean">—</dd></div></dl>
<p class="note">Calcul après chaque récupération d’historique, avec une récupération au démarrage. Chauffage si la moyenne est à plus de 0,6 °C sous la consigne, rafraîchissement si elle est à plus de 0,6 °C au-dessus. Entre les deux, le ventilateur reste au repos. En cas d’échec de récupération, le dernier mode enregistré est conservé.</p>
<section class="details" id="motorCalculation" hidden>
<h3>Calcul du pilotage moteur</h3>
<p id="motorEquation">—</p>
<p class="note" id="motorCondition">—</p>
<dl>
<div><dt id="motorDemandLabel">Demande théorique</dt><dd id="motorRawDemand">—</dd></div>
<div><dt>Cible automatique après limites</dt><dd id="motorLimitedDemand">—</dd></div>
<div><dt>PWM appliqué et régime mesuré</dt><dd id="motorApplied">—</dd></div>
</dl>
<p class="note" id="motorAutomaticFault" hidden></p>
</section>
<label for="indoorPriority">Priorité des sources intérieures</label>
<select id="indoorPriority" style="display:block;width:100%;margin:6px 0 8px;padding:10px;font:inherit">
<option value="0">Sans fil → Filaire → Probe</option>
<option value="1">Sans fil → Probe → Filaire</option>
<option value="2">Filaire → Sans fil → Probe</option>
<option value="3">Filaire → Probe → Sans fil</option>
<option value="4">Probe → Sans fil → Filaire</option>
<option value="5">Probe → Filaire → Sans fil</option>
</select><p class="note" id="indoorPriorityMessage" role="status"></p>
<div class="target-layout">
<figure class="simulation"><figcaption>Simulation de la vitesse</figcaption>
<div class="simulation-controls"><label for="simulationMode">Mode à simuler<select id="simulationMode">
<option value="actuel">Conditions actuelles</option><option value="chauffage">Chauffage</option><option value="rafraichissement">Rafraîchissement</option>
</select></label><label for="simulationInside">Température intérieure simulée<output id="simulationInsideValue" for="simulationInside">—</output><input id="simulationInside" type="range" min="0" max="50" step="0.5" value="20" disabled></label></div>
<p class="note">L’aperçu utilise la consigne saisie. Le mode et la température simulés servent uniquement au graphique.</p>
<p class="note" id="simulationNote" aria-live="polite"></p>
<canvas id="speedSimulation" role="img" aria-label="Vitesse cible selon la température du collecteur solaire"></canvas></figure></div></details>
<details class="box details" id="radioPanel" hidden><summary class="radio-summary"><span class="radio-title">Sonde intérieure sans fil</span><small id="radioStatus" role="status">Bluetooth à l’arrêt</small></summary>
<dl><div><dt>Température</dt><dd id="radioTemperature">—</dd></div><div><dt>Humidité</dt><dd id="radioHumidity">—</dd></div>
<div><dt>Tension de la pile</dt><dd id="radioBattery">—</dd></div><div><dt>Dernière mesure</dt><dd id="radioAge">—</dd></div>
<div><dt>Trames valides</dt><dd id="radioFrames">—</dd></div></dl>
<div class="buttons"><a href="/api/debug/bluetooth">Diagnostic Bluetooth</a><a href="/api/debug/bluetooth/liaison">Journal des échanges</a>
<button id="radioRetry" type="button" hidden>Démarrer le Bluetooth</button><p class="note" id="radioRetryMessage" role="status"></p></div></details>
<footer><p>)HTML" DEVICE_LABEL R"HTML( · v)HTML" VENTI_VERSION R"HTML(</p></footer>
<dialog id="supplyDialog" aria-labelledby="supplyDialogTitle"><h2 id="supplyDialogTitle">Alertes d’alimentation · 10 derniers jours</h2><p id="supplySummary" role="status"></p><p class="note">Chaque alerte confirme trois mesures consécutives sous 23 V sur 10 secondes. Les détails sont regroupés par périodes de 3 heures et conservés après redémarrage.</p><div class="supply-table"><table><thead><tr><th>Début de période</th><th>Alertes</th><th>Minimum</th><th>Date du minimum</th><th>Dernière alerte</th></tr></thead><tbody id="supplyRows"></tbody></table></div><div class="buttons"><button id="supplyClose" type="button">Fermer</button></div></dialog>
<noscript>Active JavaScript pour afficher les mesures ou ouvre la page Mesures JSON.</noscript>
</main><script>
const el=id=>document.getElementById(id), fmt=n=>Number.isFinite(n)?n.toLocaleString('fr-FR',{minimumFractionDigits:1,maximumFractionDigits:1}):'—';
const mainMenu=el('mainMenu'),menuToggle=mainMenu.querySelector('summary');
mainMenu.addEventListener('toggle',()=>menuToggle.setAttribute('aria-expanded',String(mainMenu.open)));
document.addEventListener('pointerdown',event=>{if(mainMenu.open&&!mainMenu.contains(event.target))mainMenu.open=false});
document.addEventListener('keydown',event=>{if(event.key==='Escape'&&mainMenu.open){mainMenu.open=false;menuToggle.focus()}});
function sensor(id,v,note){
 el(id).textContent=fmt(v?.temperature_C);
 el(id+'Note').textContent=Number.isFinite(v?.humidite_pct)?fmt(v.humidite_pct)+' % d’humidité':note;
}
function renderRadio(radio,live){
 const panel=el('radioPanel');
 if(radio)panel.hidden=false;
 if(panel.hidden)return;
 const labels={arrete:'Bluetooth à l’arrêt',initialisation:'Démarrage du Bluetooth…',en_ecoute:'En écoute',connecte:'Appareil connecté',erreur:'Bluetooth indisponible',
  suspendu:'Bluetooth suspendu après un redémarrage'};
 el('radioStatus').textContent=live?(labels[radio?.etat]??'État inconnu'):'Connexion interrompue';
 el('radioTemperature').textContent=Number.isFinite(radio?.temperature_C)?fmt(radio.temperature_C)+' °C':'—';
 el('radioHumidity').textContent=Number.isFinite(radio?.humidite_pct)?fmt(radio.humidite_pct)+' %':'—';
 const battery=radio?.tension_pile_V;
 el('radioBattery').textContent=Number.isFinite(battery)?'≈ '+battery.toLocaleString('fr-FR',{minimumFractionDigits:2,maximumFractionDigits:2})+' V':'—';
 el('radioAge').textContent=Number.isFinite(radio?.age_ms)?'Il y a '+Math.floor(radio.age_ms/1000).toLocaleString('fr-FR')+' s':'—';
 el('radioFrames').textContent=radio?.trames_valides??'—';
 const button=el('radioRetry');
 button.hidden=!(live&&(radio?.etat==='arrete'||radio?.etat==='suspendu'));
 button.textContent=radio?.etat==='suspendu'?'Réessayer le Bluetooth':'Démarrer le Bluetooth';
}
el('radioRetry').onclick=async()=>{
 const button=el('radioRetry'),message=el('radioRetryMessage');
 button.disabled=true;
 try{
  const response=await fetch('/reglages/bluetooth/reessayer',{method:'POST',signal:AbortSignal.timeout(6000)});
  message.textContent=await response.text();
 }catch{message.textContent='Impossible de joindre la centrale.'}
 finally{button.disabled=false}
};
let probeSettingsLoaded=false;
let lastProbeReception='';
let stationRequest=0,stationTimer;
const stationSelect=el('probeStation');
const manualStation=':manuel';
stationSelect.onchange=()=>{el('probeManualField').hidden=stationSelect.value!==manualStation};
function showStationOptions(ids,selected){
 const options=[new Option('Automatique si une seule station','')];
 for(const id of new Set([...ids,selected]))if(id&&id!==manualStation)options.push(new Option(id,id));
 options.push(new Option('Saisir un identifiant…',manualStation));
 stationSelect.replaceChildren(...options);
 stationSelect.value=selected;
 stationSelect.onchange();
}
function requestProbeStations(selected=''){
 const host=el('probeHost').value.trim(),request=++stationRequest;
 const status=el('probeStationsStatus');
 clearTimeout(stationTimer);
 showStationOptions([],selected);
 status.textContent=host?'Recherche des stations…':'';
 if(!host)return;
 stationTimer=setTimeout(async()=>{
  const deadline=performance.now()+35000;
  try{
   while(request===stationRequest && performance.now()<deadline){
    const response=await fetch('/api/probe/stations',{method:'POST',headers:{'X-Venti-Probe-Host':host},
     cache:'no-store',signal:AbortSignal.timeout(6000)});
    if(request!==stationRequest)return;
    if(!response.ok)throw Error(await response.text());
    const list=await response.json();
    if(request!==stationRequest)return;
    if(list.etat!=='attente'){
     showStationOptions(list.stations,stationSelect.value);
     status.textContent=list.etat==='ok'?'':list.etat==='partiel'?'Liste de stations incomplète.':
      list.etat==='station_absente'?'Aucune station disponible.':'Impossible de lire la liste des stations.';
     return;
    }
    await new Promise(resolve=>setTimeout(resolve,650));
   }
   if(request===stationRequest)status.textContent='La recherche a expiré.';
  }catch(error){if(request===stationRequest)status.textContent=error.message||'Recherche impossible.'}
 },400);
}
el('probeHost').oninput=()=>{el('probeManualStation').value='';requestProbeStations()};
function renderProbe(probe,live){
 const panel=el('probePanel');
 if(probe){
  panel.hidden=false;
  if(!probeSettingsLoaded){
   el('probeHost').value=probe.hote;
   requestProbeStations(probe.station_configuree);
   probeSettingsLoaded=true;
  }
 }
 if(panel.hidden)return;
 const labels={desactive:'Non configuré',attente:'Connexion à Probe…',wifi:'Wi-Fi indisponible',connexion:'Serveur inaccessible',
               http:'Erreur HTTP '+(probe?.http??''),reponse:'Réponse Probe invalide',taille:'Réponse trop volumineuse',
               memoire:'Mémoire insuffisante',transfert:'Transfert interrompu',station_absente:'Aucune station disponible',
               stations_multiples:'Plusieurs stations. Choisis une station.',mesures_absentes:'Mesures météo indisponibles',
               ok:probe?.station??'Connecté'};
 el('probeStatus').textContent=live?(labels[probe?.etat]??'État inconnu'):'Connexion interrompue';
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
  const host=el('probeHost').value.trim();
  const station=(stationSelect.value===manualStation?el('probeManualStation').value:stationSelect.value).trim();
  const r=await fetch('/reglages/probe',{method:'POST',headers:{'Content-Type':'application/json'},
   body:JSON.stringify({host,station}),signal:AbortSignal.timeout(6000)});
  message.textContent=await r.text();
  if(r.ok)refresh();
 }catch{message.textContent='Impossible de joindre la centrale.'}
 finally{save.disabled=false}
};
const targetInput=el('temperatureTarget');
const simulationCanvas=el('speedSimulation');
const simulationMode=el('simulationMode'), simulationInside=el('simulationInside');
let simulationRegulation;
let targetEdited=false,targetConfirmed=null,targetEditRevision=0,targetSavedRevision=0,targetSaveBusy=false,targetSaveQueued=null,targetKeyboardEditing=false;
function showTargetSelection(){
 const text=fmt(targetInput.valueAsNumber)+' °C';
 el('targetValue').textContent=text;targetInput.setAttribute('aria-valuetext',text);
}
const indoorPriority=el('indoorPriority');
indoorPriority.onchange=async()=>{
 indoorPriority.disabled=true;
 const message=el('indoorPriorityMessage');
 try{
  const response=await fetch('/reglages/priorite-interieure',{method:'POST',
   headers:{'X-Venti-Indoor-Priority':indoorPriority.value},signal:AbortSignal.timeout(6000)});
  message.textContent=await response.text();
 }catch{message.textContent='Impossible de joindre la centrale.'}
 finally{indoorPriority.disabled=false;refresh()}
};
function simulationSlope(mode,calculation){
 return mode==='chauffage'?calculation.pente_chauffage_tr_min_par_C??calculation.plafond_tr_min*0.05:
  mode==='rafraichissement'?calculation.pente_rafraichissement_tr_min_par_C??calculation.plafond_tr_min*0.15:0;
}
function simulatedRpm(mode,inside,target,collector,calculation){
 const heating=mode==='chauffage';
 if(!heating&&mode!=='rafraichissement')return 0;
 const direction=heating?1:-1;
 const delta=direction*(collector-inside);
 if(direction*(inside-target)>=200||delta<=0)return 0;
 return Math.min(calculation.plafond_tr_min,Math.max(calculation.plancher_tr_min,
  Math.round(delta*simulationSlope(mode,calculation)/100)));
}
function drawSpeedSimulation(){
 if(!simulationRegulation)return;
 const {calcul_moteur:calculation}=simulationRegulation;
 const actual=simulationMode.value==='actuel';
 const mode=actual?simulationRegulation.mode:simulationMode.value;
 const inside=actual?simulationRegulation.temperature_interieure_moteur_C:simulationInside.valueAsNumber;
 if(actual)simulationInside.value=Number.isFinite(inside)?Math.round(inside*2)/2:20;
 el('simulationInsideValue').textContent=Number.isFinite(inside)?fmt(inside)+' °C':'—';
 simulationInside.setAttribute('aria-valuetext',el('simulationInsideValue').textContent);
 const target=targetInput.valueAsNumber;
 const note=el('simulationNote');
 const modes={chauffage:'Chauffage',rafraichissement:'Rafraîchissement',equilibre:'Équilibre'};
 const ready=Number.isFinite(inside)&&inside>=0&&inside<=50&&Number.isFinite(target)&&target>=0&&target<=50&&
  modes[mode]&&Number.isFinite(calculation?.pente_tr_min_par_C);
 simulationCanvas.hidden=!ready;
 if(!ready){
  note.textContent=!Number.isFinite(target)||target<0||target>50?'Saisis une consigne entre 0 et 50 °C.':
   !Number.isFinite(inside)||inside<0||inside>50?'Renseigne une température intérieure entre 0 et 50 °C.':'Mode saisonnier indisponible.';
  return;
 }
 const rpmSlope=simulationSlope(mode,calculation);
 const slope=100*rpmSlope/calculation.plafond_tr_min;
 note.textContent=modes[mode]+' · Intérieur '+fmt(inside)+' °C · Consigne '+fmt(target)+' °C · '+fmt(slope)+' % par °C';
 const width=simulationCanvas.clientWidth, height=simulationCanvas.clientHeight;
 if(!width||!height)return;
 const ratio=Math.min(2,window.devicePixelRatio||1);
 simulationCanvas.width=Math.round(width*ratio);simulationCanvas.height=Math.round(height*ratio);
 const ctx=simulationCanvas.getContext('2d');
 if(!ctx)return;
 ctx.scale(ratio,ratio);
 const left=46,right=width-15,top=24,bottom=height-45;
 const x=t=>left+(right-left)*(t-500)/4500;
 const y=rpm=>bottom-(bottom-top)*rpm/calculation.plafond_tr_min;
 ctx.font='12px system-ui';ctx.fillStyle='#445f59';ctx.strokeStyle='#dbe4dd';
 ctx.fillText('tr/min',0,13);
 ctx.textAlign='right';ctx.textBaseline='middle';
 for(let i=0;i<=5;i++){
  const rpm=calculation.plafond_tr_min*i/5;
  ctx.beginPath();ctx.moveTo(left,y(rpm));ctx.lineTo(right,y(rpm));ctx.stroke();
  ctx.fillText(rpm.toLocaleString('fr-FR'),left-7,y(rpm));
 }
 ctx.textAlign='center';ctx.textBaseline='top';
 for(const degrees of width<360?[5,20,35,50]:[5,15,25,35,45,50])ctx.fillText(degrees,x(degrees*100),bottom+7);
 ctx.fillText('Collecteur solaire (°C)',(left+right)/2,height-15);
 const targetCenti=Math.round(100*target), insideCenti=Math.round(100*inside);
 const direction=mode==='rafraichissement'?-1:1;
 const threshold=insideCenti;
 const atRpm=rpm=>insideCenti+direction*Math.ceil(rpm*100/rpmSlope);
 const points=[500,5000,threshold,threshold+direction,atRpm(calculation.plancher_tr_min),atRpm(calculation.plafond_tr_min)]
  .filter(t=>t>=500&&t<=5000).sort((a,b)=>a-b);
 const rpmAt=t=>simulatedRpm(mode,insideCenti,targetCenti,t,calculation);
 const speeds=points.map(rpmAt);
 simulationCanvas.setAttribute('aria-label','Vitesse cible de '+Math.min(...speeds)+' à '+Math.max(...speeds)+
  ' tours par minute pour un collecteur entre 5 et 50 degrés.');
 ctx.strokeStyle='#116552';ctx.lineWidth=2.5;ctx.lineJoin='round';ctx.beginPath();
 points.forEach((t,index)=>index?ctx.lineTo(x(t),y(speeds[index])):ctx.moveTo(x(t),y(speeds[index])));
 ctx.stroke();
 const measuredInside=simulationRegulation.temperature_interieure_moteur_C;
 if(Number.isFinite(measuredInside)){
  const markerLabel='Intérieur actuel '+fmt(measuredInside)+' °C';
  const inRange=measuredInside>=5&&measuredInside<=50;
  simulationCanvas.setAttribute('aria-label',simulationCanvas.getAttribute('aria-label')+' Repère : '+markerLabel+(inRange?'.':' (hors graphique).'));
  if(inRange){
   const markerX=x(Math.round(measuredInside*100));
   ctx.strokeStyle='#b4691d';ctx.lineWidth=1.5;ctx.setLineDash([5,4]);ctx.beginPath();
   ctx.moveTo(markerX,top);ctx.lineTo(markerX,bottom);ctx.stroke();ctx.setLineDash([]);
   ctx.fillStyle='#8c521b';ctx.font='11px system-ui';ctx.textAlign='left';ctx.textBaseline='bottom';
   ctx.fillText(markerLabel,Math.max(left,Math.min(markerX+5,right-ctx.measureText(markerLabel).width)),top-4);
  }
 }
}
targetInput.oninput=()=>{targetEdited=true;targetEditRevision++;showTargetSelection();drawSpeedSimulation()};
targetInput.onchange=()=>{if(!targetKeyboardEditing)saveTarget()};
targetInput.onkeydown=event=>{if(['ArrowLeft','ArrowRight','ArrowUp','ArrowDown','Home','End','PageUp','PageDown'].includes(event.key))targetKeyboardEditing=true};
targetInput.onkeyup=event=>{if(['ArrowLeft','ArrowRight','ArrowUp','ArrowDown','Home','End','PageUp','PageDown'].includes(event.key)){targetKeyboardEditing=false;saveTarget()}};
targetInput.onblur=()=>{targetKeyboardEditing=false;if(targetEdited)saveTarget()};
simulationMode.onchange=()=>{
 simulationInside.disabled=simulationMode.value==='actuel';
 if(!simulationInside.disabled)simulationInside.value=simulationMode.value==='rafraichissement'?25:20;
 drawSpeedSimulation();
};
simulationInside.oninput=drawSpeedSimulation;
new ResizeObserver(drawSpeedSimulation).observe(simulationCanvas);
function renderRegulation(regulation,station,live,rpm,snapshotRevision=targetSavedRevision){
 const indoorLabels={wireless:'Sonde intérieure sans fil',filaire:'Sonde filaire intérieure',
  probe:station?'Sonde '+station.replace(/_/g,' '):'Sonde météo'};
 const indoor=regulation?.temperature_interieure_moteur_C;
 const humidity=regulation?.humidite_interieure_moteur_pct;
 const source=indoorLabels[regulation?.source_interieure_moteur];
 const hasIndoor=source&&Number.isFinite(indoor);
 el('homeSource').textContent=hasIndoor?source:'Température intérieure';
 el('home').textContent=hasIndoor?indoor.toLocaleString('fr-FR',{minimumFractionDigits:1,maximumFractionDigits:2}):'—';
 el('homeHumidity').hidden=!hasIndoor;
 el('homeHumidity').textContent=Number.isFinite(humidity)?fmt(humidity)+' % d’humidité relative':'Humidité relative indisponible';
 el('homeNote').hidden=live&&hasIndoor;
 el('homeNote').textContent=live?(hasIndoor?'':'Aucune source disponible'):
  (hasIndoor?'Dernière valeur reçue · connexion interrompue':'Connexion interrompue');
 targetInput.disabled=!live||!regulation;
 if(!regulation)return;
 el('regulationPanel').hidden=false;
 if(live&&!targetEdited&&!targetSaveBusy&&snapshotRevision===targetSavedRevision){
  targetInput.value=regulation.consigne_interieure_C??21;
  targetConfirmed=regulation.consigne_interieure_C??null;
 }
 showTargetSelection();
 simulationRegulation=regulation;
 drawSpeedSimulation();
 if(!indoorPriority.disabled&&Number.isInteger(regulation.priorite_interieure))
  indoorPriority.value=String(regulation.priorite_interieure);
 const labels={chauffage:'Chauffage · hiver',rafraichissement:'Rafraîchissement · été',equilibre:'Équilibre',
  sans_consigne:'Consigne à renseigner',indisponible:'Historique insuffisant ou indisponible'};
 el('seasonMode').textContent=labels[regulation.mode]??'—';
 const usedMean=regulation.moyenne_calcul_mode_C;
 const hasCalculation=Number.isFinite(usedMean);
 el('seasonMeanLabel').textContent='Moyenne extérieure sur 72 h'+(hasCalculation?' au dernier calcul':'');
 const mean=hasCalculation?usedMean:regulation.moyenne_exterieure_72h_C;
 el('seasonMean').textContent=Number.isFinite(mean)?mean.toLocaleString('fr-FR',{maximumFractionDigits:2})+' °C':'—';
 const calculation=regulation.calcul_moteur;
 el('motorCalculation').hidden=!calculation;
 if(!calculation)return;
 el('motorDemandLabel').textContent='Demande théorique à '+fmt(100*calculation.pente_tr_min_par_C/calculation.plafond_tr_min)+
  ' % par °C ('+calculation.pente_tr_min_par_C+' tr/min)';
 const number=n=>n.toLocaleString('fr-FR',{maximumFractionDigits:2});
 const format=(n,unit)=>Number.isFinite(n)?number(n)+' '+unit:'—';
 const heating=regulation.mode==='chauffage';
 const temp=format(indoor,'°C'), collector=format(calculation.collecteur_C,'°C');
 const setpoint=format(regulation.consigne_interieure_C,'°C'), threshold=format(calculation.seuil_interieur_C,'°C');
 if(Number.isFinite(calculation.seuil_interieur_C)){
  el('motorEquation').textContent='Test du seuil intérieur · '+temp+' '+(heating?'<':'>')+' '+threshold+
   ' (consigne '+setpoint+(heating?' + 2 °C':' − 2 °C')+') · ΔT collecteur/intérieur = '+
   (heating?collector+' − '+temp:temp+' − '+collector)+' = '+format(calculation.delta_C,'°C');
 }else el('motorEquation').textContent='Consigne '+setpoint+' · intérieur '+temp+' · collecteur '+collector;
 const conditions={mode:regulation.mode==='equilibre'?'Mode équilibre, ventilateur au repos.':'Mode de pilotage indisponible.',
  mesure:'Une température est indisponible.',seuil:'Le seuil intérieur ne permet pas la ventilation.',
  delta:'Le collecteur ne permet pas un échange utile.',
  consigne:'Le collecteur n’a pas franchi la consigne dans le sens demandé.',demande:'Demande thermique positive.'};
 el('motorCondition').textContent=(live?'':'Dernier relevé · ')+(conditions[calculation.condition]??'');
 el('motorRawDemand').textContent=format(calculation.demande_brute_tr_min,'tr/min');
 el('motorLimitedDemand').textContent=format(calculation.demande_limitee_tr_min,'tr/min');
 el('motorApplied').textContent=format(calculation.pwm_applique_pct,'%')+' · '+format(rpm,'tr/min');
 const fault=el('motorAutomaticFault');
 const messages=[];
 if(calculation.blocage)messages.push('État automatique · '+calculation.blocage);
 if(calculation.dernier_defaut_automatique)messages.push('Dernier défaut moteur · '+calculation.dernier_defaut_automatique);
 fault.hidden=!messages.length;
 fault.textContent=messages.join(' / ');
}
async function saveTarget(){
 if(!targetEdited||targetInput.disabled)return;
 targetSaveQueued={target:targetInput.valueAsNumber,revision:targetEditRevision};
 if(targetSaveBusy)return;
 targetSaveBusy=true;
 const message=el('targetMessage');
 try{
  while(targetSaveQueued){
   const {target,revision}=targetSaveQueued;targetSaveQueued=null;
   if(!Number.isFinite(target)||target<0||target>50)break;
   if(target===targetConfirmed){
    if(revision===targetEditRevision)targetEdited=false;
    message.textContent=targetEdited?'Relâche le curseur pour enregistrer.':'Consigne enregistrée.';continue;
   }
   message.textContent='Enregistrement…';
   try{
    const response=await fetch('/reglages/consigne',{method:'POST',headers:{'Content-Type':'application/json'},
     body:JSON.stringify({temperature_C:target}),signal:AbortSignal.timeout(6000)});
    const text=await response.text();
    if(!response.ok)throw Error(text||'Consigne refusée.');
    targetConfirmed=target;targetSavedRevision++;
    if(revision===targetEditRevision)targetEdited=false;
    message.textContent=targetEdited?'Relâche le curseur pour enregistrer.':(text||'Consigne enregistrée.');
   }catch(error){message.textContent=['TypeError','TimeoutError','AbortError'].includes(error.name)?'Impossible de joindre la centrale. Déplace le curseur pour réessayer.':error.message||'Enregistrement impossible.'}
  }
 }finally{targetSaveBusy=false;refresh()}
}
el('targetForm').onsubmit=event=>{event.preventDefault();saveTarget()};
let lastSupplyHistory=null,supplySeen=0,supplyDisplayed=0,supplyDialogLoading=false;
const supplyDialog=el('supplyDialog');
const supplyDate=stamp=>stamp>0?new Date(stamp*1000).toLocaleString('fr-FR'):'—';
function renderSupplyWarning(history){
 lastSupplyHistory=history;
 const unread=history?.releves_sous_seuil>0&&history.derniere_baisse_utc>Math.max(history.acquitte_utc||0,supplySeen);
 el('supplyVoltage').classList.toggle('supply-unread',Boolean(unread));
 el('supplyVoltage').setAttribute('aria-label',(unread?'Nouvelle alerte. ':'')+'Consulter les alertes d’alimentation');
}
el('supplyVoltage').onclick=async()=>{
 if(supplyDialogLoading)return;
 supplyDialogLoading=true;supplyDisplayed=0;el('supplyRows').replaceChildren();el('supplySummary').textContent='Chargement…';
 supplyDialog.showModal();
 try{
  const response=await fetch('/api/alimentation/alertes',{cache:'no-store',signal:AbortSignal.timeout(8000)});
  if(!response.ok)throw Error();
  const data=await response.json(),summary=data.resume;
  if(!supplyDialog.open)return;
  supplyDisplayed=summary.derniere_baisse_utc||0;
  el('supplySummary').textContent=summary.releves_sous_seuil>0?summary.releves_sous_seuil+' alertes confirmées. Minimum '+fmt(summary.minimum_V)+' V le '+supplyDate(summary.minimum_utc)+'. Dernière alerte : '+supplyDate(summary.derniere_baisse_utc)+'.':'Aucune alerte confirmée sur les 10 derniers jours.';
  if(summary.erreur_persistance)el('supplySummary').textContent+=' Échec de sauvegarde : certaines alertes pourraient être perdues au redémarrage.';
  for(const entry of data.heures.sort((a,b)=>b.heure_utc-a.heure_utc)){
   const row=document.createElement('tr');
   for(const value of [supplyDate(entry.heure_utc),entry.nombre,fmt(entry.minimum_V)+' V',supplyDate(entry.minimum_utc),supplyDate(entry.derniere_utc)]){
    const cell=document.createElement('td');cell.textContent=value;row.append(cell);
   }
   el('supplyRows').append(row);
  }
 }catch{el('supplySummary').textContent='Impossible de charger les alertes.'}
 finally{supplyDialogLoading=false}
};
el('supplyClose').onclick=()=>supplyDialog.close();
supplyDialog.addEventListener('click',event=>{const r=supplyDialog.getBoundingClientRect();if(event.target===supplyDialog&&(event.clientX<r.left||event.clientX>r.right||event.clientY<r.top||event.clientY>r.bottom))supplyDialog.close()});
supplyDialog.addEventListener('close',async()=>{
 const seen=supplyDisplayed;if(!seen)return;
 try{
  const response=await fetch('/api/alimentation/acquitter',{method:'POST',headers:{'X-Venti-Alert':String(seen)},signal:AbortSignal.timeout(6000)});
  if(!response.ok)throw Error();
  supplySeen=Math.max(supplySeen,seen);renderSupplyWarning(lastSupplyHistory);el('supplyAckMessage').textContent='';
 }catch{el('supplyAckMessage').textContent='Consultation non enregistrée. Réessaie en ouvrant les alertes.'}
});
const fanFlowModel={referenceRpm:5000,referenceM3Min:5.142,airDensity:1.2,heatCapacity:1005};
function estimateAirPerformance(m,live){
 const rpm=m.ventilateur_tr_min;
 const flow=live&&Number.isFinite(rpm)&&rpm>=0?fanFlowModel.referenceM3Min*rpm/fanFlowModel.referenceRpm:null;
 const inside=m.regulation?.temperature_interieure_moteur_C;
 const incoming=m.air_entrant?.temperature_C;
 const probe=m.probe;
 const outside=live&&Number.isFinite(probe?.age_ms)&&probe.age_ms>=0&&probe.age_ms<=180000&&Number.isFinite(probe.temperature_exterieure_C)?probe.temperature_exterieure_C:null;
 const watts=delta=>flow===null?null:flow===0?0:Number.isFinite(delta)?fanFlowModel.airDensity*fanFlowModel.heatCapacity*flow*delta/60:null;
 return {flow,inside,incoming,outside,
  roomDelta:live&&Number.isFinite(incoming)&&Number.isFinite(inside)?incoming-inside:null,
  outdoorDelta:outside!==null&&Number.isFinite(inside)?inside-outside:null,
  roomWatts:watts(Number.isFinite(incoming)&&Number.isFinite(inside)?incoming-inside:null),
  outdoorGainWatts:watts(outside!==null&&Number.isFinite(incoming)?incoming-outside:null)};
}
function renderAirPerformance(m,live){
 const e=estimateAirPerformance(m,live);
 el('estimatedFlow').textContent=e.flow===null?'—':e.flow.toLocaleString('fr-FR',{maximumFractionDigits:2})+' m³/min';
 el('estimatedHeatLabel').textContent=e.roomWatts!==null&&e.roomWatts<0?'Chaleur retirée à la pièce':'Apport à la pièce';
 el('estimatedHeat').textContent=e.roomWatts===null?'—':Math.round(Math.abs(e.roomWatts)).toLocaleString('fr-FR')+' W';
 el('estimatedOutdoorGain').textContent=e.outdoorGainWatts===null?'—':(e.outdoorGainWatts>0?'+':'')+Math.round(e.outdoorGainWatts).toLocaleString('fr-FR')+' W';
 const parts=[];
 if(!live)parts.push('Connexion interrompue : estimation indisponible.');
 else{
  if(Number.isFinite(e.inside))parts.push('Intérieur '+fmt(e.inside)+' °C');
  if(Number.isFinite(e.incoming))parts.push('Air entrant '+fmt(e.incoming)+' °C');else parts.push('Température d’air entrant indisponible');
  if(e.outside!==null)parts.push('Extérieur Probe '+fmt(e.outside)+' °C · ΔT intérieur/extérieur '+fmt(e.outdoorDelta)+' °C');else parts.push('Extérieur Probe indisponible');
  if(e.flow===0)parts.push('Ventilateur à l’arrêt');
 }
 el('estimateTemperatures').textContent=parts.join(' · ');
}
function render(m,live,snapshotRevision=targetSavedRevision){
 renderAirPerformance(m,live);
 renderRadio(m.radio,live);
 renderProbe(m.probe,live);
 renderRegulation(m.regulation,m.probe?.station,live,m.ventilateur_tr_min,snapshotRevision);
 renderMotorControl(m,live);
 const conversion=m.analogique;
 const supply=conversion?.alimentation_V;
 el('supplyVoltage').textContent=Number.isFinite(supply)?supply.toLocaleString('fr-FR',{minimumFractionDigits:2,maximumFractionDigits:2})+' V':'—';
 renderSupplyWarning(m.alimentation_historique);
 const n=m.ventilateur_tr_min, valid=Number.isFinite(n);
 const nominal=m.ventilateur_nominal_tr_min;
 const nominalShare=valid&&Number.isFinite(nominal)&&nominal>0?
  ' · '+(100*n/nominal).toLocaleString('fr-FR',{maximumFractionDigits:1})+' % du nominal':'';
 el('rpm').textContent=(valid?n.toLocaleString('fr-FR'):'—')+' tr/min'+nominalShare;
 const blades=el('blades');
 const secondsPerTurn=valid&&n>0?Math.min(5,Math.max(0.35,2000/n)):2;
 blades.style.setProperty('--fan-turn',secondsPerTurn+'s');
 blades.classList.toggle('spin',valid&&n>0);
 const missing=!live?'Connexion interrompue':m.lecture_en_cours?'Première lecture…':'Sonde indisponible';
 const sensorStatus=status=>status==='scl_bas'?'Horloge I²C bloquée à l’état bas'+(m.i2c.gpio_scl?' · GPIO '+m.i2c.gpio_scl:''):
                           status==='sda_bas'?'Données I²C bloquées à l’état bas'+(m.i2c.gpio_sda?' · GPIO '+m.i2c.gpio_sda:''):
                           status==='nack'?'Aucun acquittement à cette adresse':missing;
 sensor('air',m.air_entrant,sensorStatus(m.i2c?.['0x45']));
 const panelTemperature=conversion?.panneau_C;
 const houseTemperature=value=>Number.isFinite(value)?fmt(value)+'°':'—';
 el('houseRoof').textContent=houseTemperature(panelTemperature);
 el('houseAir').textContent=houseTemperature(m.air_entrant?.temperature_C);
 el('houseInside').textContent=houseTemperature(m.regulation?.temperature_interieure_moteur_C);
 sensor('roof',{temperature_C:panelTemperature},Number.isFinite(panelTemperature)?'Thermistance du panneau':missing);
 el('fresh').textContent=live?'Relevé à '+new Date().toLocaleTimeString('fr-FR'):'Connexion interrompue';
}
let refreshTimer=0,reading=false,motorCommandPending=false;
let lastMeasures={},failedReads=0;
async function refresh(){
 if(reading)return;reading=true;clearTimeout(refreshTimer);
 const snapshotRevision=targetSavedRevision;
 const c=new AbortController(),timer=setTimeout(()=>c.abort(),8000);
 try{
  const r=await fetch('/api/mesures/details?vue=accueil',{cache:'no-store',signal:c.signal});
  if(!r.ok)throw Error();
  const measures=await r.json();
  render(measures,true,snapshotRevision);lastMeasures=measures;failedReads=0;
 }catch{
  failedReads=Math.min(failedReads+1,3);render(lastMeasures,false);
 }finally{
  reading=false;clearTimeout(timer);
  refreshTimer=setTimeout(refresh,5000*(failedReads?2**(failedReads-1):1));
 }
}
const forceSpeed=el('forceSpeed');
let forceEdited=false,motorControlLive=false;
function showForcedSelection(m){
 const percent=forceSpeed.valueAsNumber;
 const nominal=m.ventilateur_nominal_tr_min;
 const minimum=m.regulation?.calcul_moteur?.plancher_tr_min;
 const rpm=percent&&Number.isFinite(nominal)&&Number.isFinite(minimum)?Math.max(minimum,Math.floor(percent*nominal/100)):0;
 const suffix=Number.isFinite(nominal)&&Number.isFinite(minimum)?' · '+rpm.toLocaleString('fr-FR')+' tr/min':'';
 el('forceValue').textContent=percent+' %'+suffix;
}
forceSpeed.oninput=()=>{forceEdited=true;renderMotorControl(lastMeasures,motorControlLive)};
function renderMotorControl(m,live){
 motorControlLive=live;
 const mode=m.mode_pilotage;
 const showing=typeof mode==='string';
 const waiting=mode==='force_attente_cycle';
 const forced=waiting||mode==='force_cycle';
 const paused=mode==='pause';
 const seasonal={chauffage:'Chauffage',rafraichissement:'Climatisation',equilibre:'Équilibre',
  sans_consigne:'Consigne à renseigner',indisponible:'Mode saisonnier indisponible'};
 el('activeMotorMode').textContent='Mode : '+(showing?(seasonal[m.regulation?.mode]??'Indisponible'):'en attente');
 const toggle=el('motorModeToggle');
 toggle.hidden=!showing;
 toggle.setAttribute('aria-checked',String(!paused));
 toggle.setAttribute('aria-label',paused?'Ventilation en pause':forced?'Ventilation en marche':'Pilotage automatique');
 el('switchRunLabel').textContent=forced?'Marche':'Auto';
 toggle.dataset.command=paused?'auto':'pause';
 toggle.disabled=!live||motorCommandPending;
 el('motorForcePanel').hidden=!showing;
 el('forceSubmit').disabled=!showing||!live||motorCommandPending||!forceEdited||!forceSpeed.checkValidity();
 forceSpeed.disabled=!showing||!live||motorCommandPending;
 if(!forceEdited){
  const rpm=m.ventilateur_tr_min, nominal=m.ventilateur_nominal_tr_min;
  forceSpeed.value=Number.isFinite(rpm)&&rpm>=0&&Number.isFinite(nominal)&&nominal>0?
   Math.max(0,Math.min(100,Math.round(100*rpm/nominal))):0;
 }
 const stop=el('forceStop');
 stop.hidden=!forced;
 stop.disabled=!live||motorCommandPending;
 const status=el('forceStatus');
 status.hidden=!forced;
 if(forced){
  status.textContent=(Number.isFinite(m.forcage_pct)?m.forcage_pct+' % · ':'')+
   (waiting?'En attente du prochain cycle automatique':'Jusqu’à l’arrêt calculé');
 }
 showForcedSelection(m);
}
async function setMotorMode(command){
 if(motorCommandPending)return;
 motorCommandPending=true;
 renderMotorControl(lastMeasures,true);
 const message=el('motorControlMessage');
 message.textContent='Envoi de la commande…';
 try{
  const response=await fetch('/moteur',{method:'POST',headers:{'X-Venti-Motor':command},signal:AbortSignal.timeout(6000)});
  message.textContent=(await response.text())||(response.ok?'Commande enregistrée.':'Commande refusée.');
  if(response.ok)forceEdited=false;
 }catch{message.textContent='Impossible de joindre la centrale.'}
 finally{motorCommandPending=false;renderMotorControl(lastMeasures,motorControlLive);refresh()}
}
el('motorModeToggle').onclick=()=>setMotorMode(el('motorModeToggle').dataset.command);
el('forceStop').onclick=()=>setMotorMode('pause');
el('forceForm').onsubmit=event=>{
 event.preventDefault();
 if(forceEdited&&!el('forceSubmit').disabled&&forceSpeed.checkValidity())setMotorMode('force-pct:'+forceSpeed.valueAsNumber);
};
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
#result:empty{display:none}
#install-progress:not([hidden]){display:flex;align-items:center;gap:12px;margin:0 0 16px}
#install-bar{flex:1;min-width:40px;height:14px;accent-color:#116552}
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
</div>
<footer><nav><a href="https://github.com/sctfic/Venti-connect" rel="noreferrer" target="_blank">Dépôt GitHub</a></nav></footer></main>
<script>
const el=id=>document.getElementById(id);
const form=el('firmware-form'), message=el('result'), image=el('image');
const progressArea=el('install-progress'), progressBar=el('install-bar'), percent=el('install-percent'), homeLink=el('open-home');
const buttons=['send','auto','recover'].map(el);
const board=')HTML" BUNDLE_NAME R"HTML(', version=')HTML" VENTI_VERSION R"HTML(';
const referenceSize=)HTML" VENTI_STRING(VENTI_REFERENCE_SIZE) R"HTML(;
const base='https://raw.githubusercontent.com/sctfic/Venti-connect/main/distribution/';
el('boisurel-section').hidden=board!=='esp32';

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

function postImage(path,body,uploadStage,processingStage){
 return new Promise((resolve,reject)=>{
  const request=new XMLHttpRequest();
  request.open('POST',path);
  request.timeout=135000;
  request.setRequestHeader('Content-Type','application/octet-stream');
  showProgress(uploadStage,0,body.size??body.byteLength);
  request.upload.onprogress=event=>showProgress(uploadStage,event.loaded,event.lengthComputable?event.total:0);
  request.upload.onload=()=>showProgress(processingStage);
  request.onload=()=>resolve(request);
  request.onerror=()=>reject(new TransferError('Connexion interrompue pendant la mise à jour.'));
  request.ontimeout=()=>reject(new TransferError('La centrale a mis trop de temps à répondre.'));
  request.onabort=()=>reject(new TransferError('Envoi interrompu.'));
  request.send(body);
 });
}

function answer(response){
 if(response.status<200||response.status>=300)
  throw Error(response.responseText||('Requête refusée (HTTP '+response.status+').'));
}

async function transferRequest(path,options={}){
 let response;
 try{response=await fetch(path,{...options,cache:'no-store',signal:AbortSignal.timeout(8000)})}
 catch{throw new TransferError('Connexion interrompue pendant la mise à jour.')}
 if(!response.ok)throw Error((await response.text())||('Requête refusée (HTTP '+response.status+').'));
 return response.json();
}

function showFirmwareProgress(state){
 if(state.erreur)throw Error(state.erreur);
 if(state.phase==='redemarrage')return;
 if(state.pret===false)showProgress('Mode maintenance. La centrale termine les lectures en cours…');
 else if(state.phase==='verification')showProgress('Vérification finale par la centrale…');
 else if(state.total>0)showProgress('Écriture du firmware…',state.ecrits,state.total);
 else showProgress('Envoi du firmware à la centrale…');
}

async function sendFirmware(path,file,replace){
 const total=file.size??file.byteLength;
 const type=path==='/update/github'?'github':path==='/boisurel'?'boisurel':'application';
 const headers={'X-Venti-Image':type,'X-Venti-Length':String(total)};
 if(replace)headers['X-Venti-Replace']='oui';
 const route='/api/update/transfer';
 let state=await transferRequest(route,{method:'POST',headers});
 const {id,bloc,demarrage}=state;
 if(!id||!Number.isInteger(bloc)||bloc<=0||!demarrage)throw Error('Transfert indisponible sur la centrale.');
 showFirmwareProgress(state);
 const preparationDeadline=performance.now()+30000;
 while(state.pret===false){
  if(state.termine||performance.now()>=preparationDeadline)throw Error('La centrale n’a pas préparé le transfert.');
  await new Promise(resolve=>setTimeout(resolve,300));
  state=await transferRequest(route);
  if(state.id!==id||state.demarrage!==demarrage)throw Error('La centrale a interrompu la préparation.');
  showFirmwareProgress(state);
 }
 for(let offset=0;offset<total;){
  const end=Math.min(offset+bloc,total);
  try{
   state=await transferRequest('/api/update/block',{method:'POST',
    headers:{'Content-Type':'application/octet-stream','X-Venti-Transfer':String(id),'X-Venti-Offset':String(offset)},
    body:file.slice(offset,end)});
  }catch(error){
   if(end!==total||!(error instanceof TransferError))throw error;
   // The final acknowledgement can be lost when the board restarts.
   break;
  }
  if(state.id!==id)throw Error('La centrale a interrompu le transfert.');
  showFirmwareProgress(state);
  offset=end;
 }
 const deadline=performance.now()+25000;
 while(true){
  if(state.phase==='redemarrage')return demarrage;
  if(state.termine)throw Error('La centrale n’a pas sélectionné le firmware.');
  if(performance.now()>=deadline)throw Error('La centrale n’a pas confirmé la fin de l’écriture.');
  await new Promise(resolve=>setTimeout(resolve,300));
  try{state=await transferRequest(route)}
  catch{
   const boot=await getUpdateStatus();
   if(boot&&boot.demarrage!==demarrage)return demarrage;
   continue;
  }
  if(state.demarrage!==demarrage)return demarrage;
  if(state.id!==id)throw Error('La centrale a interrompu le transfert.');
  showFirmwareProgress(state);
 }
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

function returnToHomeAfterUpdate(previousBoot,expectedVersion){
 showProgress('La centrale redémarre. Patiente quelques secondes…');
 const deadline=performance.now()+60000;
 async function check(){
  const state=await getUpdateStatus();
  try{
   if(state&&!state.redemarrage&&previousBoot&&state.demarrage!==previousBoot){
    if(!expectedVersion||state.version===expectedVersion){location.replace('/');return}
    progressArea.hidden=true;
    message.textContent='La centrale répond, mais la version attendue n’a pas démarré.';
    homeLink.hidden=false;
    return;
   }
   if(!state&&previousBoot){
    const home=await fetch('/',{cache:'no-store',signal:AbortSignal.timeout(2500)});
    const boot=home.headers.get('X-Venti-Boot');
    if(home.ok&&boot!==previousBoot&&(!expectedVersion||(await home.text()).includes(' · v'+expectedVersion+'</p>'))){
     location.replace('/');
     return;
    }
   }
  }catch{/* La carte peut être en cours de redémarrage. */}
  if(performance.now()<deadline)setTimeout(check,1300);
  else{
   progressArea.hidden=true;
   message.textContent='La centrale n’a pas confirmé son redémarrage. Réessaie d’ouvrir l’accueil.';
   homeLink.hidden=false;
  }
 }
 setTimeout(check,2200);
}

async function verifyReference(file,required){
 if(file instanceof Blob ? file.size!==referenceSize : file.byteLength!==referenceSize){
  if(required)throw Error('La taille du fichier Boisurel ne correspond pas à la référence.');
  return false;
 }
 const check=await postImage('/verification',file,'Envoi du fichier pour vérification…',
                             'Contrôle de l’empreinte par la centrale…');
 if(!required&&check.status===400&&check.getResponseHeader('X-Venti-Reference')==='mismatch')return false;
 answer(check);
 return true;
}

async function install(path,file,prompt,replace=false,expectedVersion=''){
 if(!confirm(prompt)){message.textContent='Opération annulée.';return false}
 showProgress('Préparation de l’installation…');
 const previousBoot=await sendFirmware(path,file,replace);
 returnToHomeAfterUpdate(previousBoot,expectedVersion);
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
 answer(await postImage('/update/check',data,'Envoi du paquet pour vérification…',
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
<title>Historique et prévisions · Venti’Connect</title>)HTML" UI_CSS R"HTML(
<style>
main{max-width:1180px}#legend{display:flex;flex-wrap:wrap;gap:8px 18px;margin:12px 0}
#legend label{display:flex;align-items:center;gap:6px;margin:0;font-size:13px;font-weight:600;cursor:pointer}
#legend input{width:auto;margin:0;accent-color:var(--series)}.swatch{width:12px;height:3px;background:var(--series)}
#chart{display:block;width:100%;height:clamp(280px,55vh,520px);touch-action:none;cursor:crosshair;user-select:none}
#historyZoom{display:flex;justify-content:space-between;align-items:center;gap:12px;flex-wrap:wrap;margin:10px 0}#historyReset{padding:8px 12px;font-size:13px}
#axes{display:flex;flex-wrap:wrap;gap:6px 16px;font-size:12px;margin:0 0 6px}
#values{min-height:44px;margin:10px 0 0;font-size:13px;overflow-wrap:anywhere}
</style>
<main><header><a href="/">← Venti’Connect</a><a href="https://probe.lpz.ovh/plotsChart.html?station=VP2_Serramoune&amp;sensorList=irradiance:solar,temperature:inTemp,temperature:outTemp,humidity:inHumidity,humidity:outHumidity" rel="noreferrer" target="_blank">Graphique Probe ↗</a></header>
<h1>Historique et prévisions</h1>
<p id="status" class="note" role="status">Chargement des relevés…</p>
<aside id="supplyHistoryWarning" class="warning" role="status" hidden></aside>
<section class="box" aria-label="Courbes de Venti’Connect et de Probe">
<div id="legend" role="group" aria-label="Courbes à afficher"></div>
<div id="axes"></div>
<div id="historyZoom"><p class="note" id="zoomRange" role="status">Vue complète · 96 h</p><button id="historyReset" type="button" disabled>Vue complète</button></div>
<p class="note" id="zoomHint">Glisse sur une plage pour zoomer (1 h minimum). Double-clique pour revenir à la vue complète.</p>
<canvas id="chart" tabindex="0" aria-describedby="zoomHint" aria-label="Graphique de −72 h à +24 h. Utilisez les flèches pour consulter les valeurs, Échap pour la vue complète."></canvas>
<p id="values" aria-live="polite">Déplace le curseur sur le graphique pour lire les valeurs.</p>
</section></main>
<script>
const el=id=>document.getElementById(id);
const chart=el('chart'),ctx=chart.getContext('2d'),legend=el('legend'),axes=el('axes'),values=el('values');
const hour=3600, sources={venti:[],probe:[]};
const units={'°C':'#a63827','W/m²':'#a15808','tr/min':'#17685e','%':'#205b97','mm':'#63468f'};
const choices=[
 ['Vitesse moteur','tr/min','#17685e','venti',6,true],
 ['Irradiance','W/m²','#a15808','probe',6,true],
 ['Température collecteur thermique','°C','#a63827','venti',3,true],
 ['Intérieur','°C','#194e94','venti',1,true],
 ['Consigne','°C','#6c429b','venti',7,true],
 ['Sonde de flux moteur','°C','#a83d72','venti',2],
 ['Extérieur Probe','°C','#16829a','probe',1],
 ['Intérieur Probe','°C','#58483f','probe',2],
 ['Humidité intérieure','%','#295fbc','venti',4],
 ['Humidité flux moteur','%','#467947','venti',5],
 ['Humidité extérieure Probe','%','#906519','probe',3],
 ['Humidité intérieure Probe','%','#785684','probe',4],
 ['Pluie Probe','mm','#486aa2','probe',5]
].map(([label,unit,color,source,index,selected])=>{
 const row=document.createElement('label'),check=document.createElement('input'),swatch=document.createElement('span');
 check.type='checkbox';check.checked=Boolean(selected);check.onchange=draw;
 swatch.className='swatch';swatch.setAttribute('aria-hidden','true');row.style.setProperty('--series',color);
 row.append(check,swatch,label);legend.append(row);
 return {label,unit,color,source,index,check};
});
const date=new Intl.DateTimeFormat('fr-FR',{weekday:'short',hour:'2-digit',minute:'2-digit'});
const number=new Intl.NumberFormat('fr-FR',{maximumFractionDigits:1});
let now=Date.now()/1000,from=now-72*hour,to=now+24*hour,probeAnchor=now,currentTarget=null,targetChanges=[],cursor=null,plot=null;
let fullFrom=from,fullTo=to,zoomed=false,brush=null;
let frame=0;
const clamp=(v,min,max)=>Math.max(min,Math.min(max,v));
function scheduleDraw(){
 if(!frame)frame=requestAnimationFrame(()=>{frame=0;draw()});
}

function visiblePoints(points){
 const first=points.findIndex(row=>row[0]>=from);
 if(first<0)return points.length?[points[points.length-1]]:[];
 const end=points.findIndex((row,index)=>index>=first&&row[0]>to);
 return points.slice(Math.max(0,first-1),end<0?points.length:end+1);
}
function lineData(choice){
 if(choice.source==='venti'&&choice.index===7){
  const points=targetChanges.filter(([stamp,value])=>stamp<=now&&Number.isFinite(value))
   .map(([stamp,value])=>{const row=[stamp];row[7]=value;return row});
  if(Number.isFinite(currentTarget))for(const stamp of [now,Math.max(now,to)]){
   const row=[stamp];row[7]=currentTarget;points.push(row);
  }
  return {...choice,points:visiblePoints(points),forecast:now};
 }
 const points=sources[choice.source].filter(row=>Number.isFinite(row[choice.index]));
 return {...choice,points:visiblePoints(points),forecast:choice.source==='probe'?probeAnchor:Infinity};
}

function unitRange(unit,lines){
 const values=lines.filter(line=>line.unit===unit).flatMap(line=>line.points.map(row=>row[line.index]));
 let low=unit==='°C'&&values.length?Math.min(...values):0;
 let high=unit==='%'?100:values.length?Math.max(...values):1;
 const span=Math.max(high-low,1);
 const factor=10**Math.floor(Math.log10(span/4));
 const step=[1,2,2.5,5,10].map(n=>n*factor).find(n=>n>=span/4);
 low=Math.floor(low/step)*step;high=Math.max(low+step,Math.ceil(high/step)*step);
 return {low,high,step};
}

function draw(){
 const bounds=chart.getBoundingClientRect(),width=bounds.width,height=bounds.height;
 if(width<100||height<100)return;
 const dpr=window.devicePixelRatio||1;
 chart.width=Math.round(width*dpr);chart.height=Math.round(height*dpr);
 ctx.setTransform(dpr,0,0,dpr,0,0);
 const selected=choices.filter(choice=>choice.check.checked),lines=selected.map(lineData);
 const activeUnits=Object.keys(units).filter(unit=>selected.some(choice=>choice.unit===unit));
 const count=activeUnits.length;
 axes.replaceChildren(...activeUnits.map((unit,i)=>{
  const label=document.createElement('span');label.style.color=units[unit];
  label.textContent=unit+(i%2?' à droite':' à gauche');return label;
 }));
 const spacing=width<450?35:49;
 const left=Math.ceil(count/2)*spacing+6,right=width-Math.floor(count/2)*spacing-8,top=21,bottom=height-27;
 const x=stamp=>left+(stamp-from)/(to-from)*(right-left);
 plot={left,right,top,bottom,lines};
 el('historyReset').disabled=!zoomed;
 el('zoomRange').textContent=zoomed?date.format(from*1000)+' → '+date.format(to*1000)+' · '+number.format((to-from)/hour)+' h':'Vue complète · 96 h';
 ctx.font='11px system-ui';ctx.textBaseline='middle';
 if(to>now){
  const futureStart=Math.max(left,x(now));
  ctx.fillStyle='#edf5f9';ctx.fillRect(futureStart,top,right-futureStart,bottom-top);
  ctx.fillStyle='#435e66';ctx.fillText('Prévisions',Math.min(futureStart+4,right-54),11);
 }
 if(now>=from&&now<=to){
  ctx.strokeStyle='#7f9797';ctx.setLineDash([4,4]);ctx.beginPath();
  ctx.moveTo(x(now),top);ctx.lineTo(x(now),bottom);ctx.stroke();ctx.setLineDash([]);
 }
 for(let i=0;i<5;i++){
  const y=top+(bottom-top)*i/4;
  ctx.strokeStyle='#dce6e6';ctx.beginPath();ctx.moveTo(left,y);ctx.lineTo(right,y);ctx.stroke();
 }
 const ranges=Object.fromEntries(activeUnits.map(unit=>[unit,unitRange(unit,lines)]));
 const y=(unit,value)=>{
  const {low,high}=ranges[unit];return bottom-(value-low)/(high-low)*(bottom-top);
 };
 activeUnits.forEach((unit,i)=>{
  const onRight=i%2===1,axis=onRight?right+Math.floor(i/2)*spacing:left-Math.floor(i/2)*spacing;
  const {low,high,step}=ranges[unit];
  ctx.fillStyle=units[unit];ctx.textAlign=onRight?'left':'right';
  for(let value=low;value<=high+step/100;value+=step)
   ctx.fillText(number.format(value),axis+(onRight?4:-4),y(unit,value));
 });
 ctx.textAlign='left';ctx.fillStyle='#435e66';
 const tickCount=width<480?2:4;
 const ticks=Array.from({length:tickCount+1},(_,i)=>from+(to-from)*i/tickCount);
 for(const stamp of ticks){
  const label=stamp===now?'Maintenant':date.format(stamp*1000);
  ctx.fillText(label,clamp(x(stamp)-ctx.measureText(label).width/2,0,width-ctx.measureText(label).width),height-9);
 }
 ctx.save();ctx.beginPath();ctx.rect(left,top,right-left,bottom-top);ctx.clip();
 for(const line of lines){
  const {color,unit,index,points,source,forecast}=line;
  const linked=(a,b)=>a&&b&&(index===7||b[0]-a[0]<=
   (source==='probe'||a[0]<now-24*hour?5400:a[0]<now-hour?450:90));
  ctx.strokeStyle=ctx.fillStyle=color;ctx.lineWidth=1.8;
  for(const future of [false,true]){
   ctx.beginPath();ctx.setLineDash(future?[5,4]:[]);
   let previous=null;
   for(const row of points){
    const stamp=row[0];
    if(linked(previous,row)&&(stamp>forecast?future:!future)){
     ctx.moveTo(x(previous[0]),y(unit,previous[index]));
     if(source==='venti'&&index===7)ctx.lineTo(x(stamp),y(unit,previous[index]));
     ctx.lineTo(x(stamp),y(unit,row[index]));
    }
    previous=row;
   }
   ctx.stroke();
  }
  ctx.setLineDash([]);
  for(let i=0;i<points.length;i++){
   const row=points[i];
   if(points.length<=140||(!linked(points[i-1],row)&&!linked(row,points[i+1]))){
    ctx.beginPath();ctx.arc(x(row[0]),y(unit,row[index]),2,0,Math.PI*2);ctx.fill();
   }
  }
 }
 if(cursor!==null){
  ctx.strokeStyle='#53656a';ctx.lineWidth=1;ctx.beginPath();
  ctx.moveTo(x(cursor),top);ctx.lineTo(x(cursor),bottom);ctx.stroke();
 }
 if(brush){
  const start=x(Math.min(brush.start,brush.end)),end=x(Math.max(brush.start,brush.end));
  ctx.fillStyle='rgba(17,101,82,0.18)';ctx.fillRect(start,top,end-start,bottom-top);
  ctx.strokeStyle='#116552';ctx.strokeRect(start,top,end-start,bottom-top);
 }
 ctx.restore();
 if(!lines.some(line=>line.points.length)){
  ctx.fillStyle='#435e66';ctx.textAlign='center';ctx.fillText('Aucun relevé pour les courbes sélectionnées',width/2,height/2);
 }
 if(cursor===null)return;
 const readings=[];
 for(const line of lines){
  const {source,index,points}=line;
  let value;
  if(source==='venti'&&index===7){
   for(const row of points){if(row[0]>cursor)break;value=row[index]}
  }
  else{
   let nearest=null,distance=source==='probe'?2700:cursor<now-24*hour?1800:cursor<now-hour?150:60;
   for(const row of points){
    if(source==='venti'&&row[0]<now&&cursor>now)continue;
    const candidate=Math.abs(row[0]-cursor);
    if(candidate<=distance){nearest=row;distance=candidate}
   }
   if(nearest)value=nearest[index];
  }
  if(Number.isFinite(value))readings.push(line.label+' '+number.format(value)+' '+line.unit);
 }
 values.textContent=date.format(cursor*1000)+' · '+(readings.join(' / ')||'Aucune mesure');
}
function timeAt(event){
 const offset=event.clientX-chart.getBoundingClientRect().left;
 return from+(to-from)*clamp((offset-plot.left)/(plot.right-plot.left),0,1);
}
function cancelBrush(){
 const active=brush;brush=null;
 if(active&&chart.hasPointerCapture(active.id))chart.releasePointerCapture(active.id);
 scheduleDraw();
}
function resetZoom(){
 cancelBrush();zoomed=false;from=fullFrom;to=fullTo;cursor=null;
 values.textContent='Déplace le curseur sur le graphique pour lire les valeurs.';draw();
}
chart.addEventListener('pointerdown',event=>{
 if(!plot||brush||!event.isPrimary||event.button!==0)return;
 const bounds=chart.getBoundingClientRect(),x=event.clientX-bounds.left,y=event.clientY-bounds.top;
 if(x<plot.left||x>plot.right||y<plot.top||y>plot.bottom)return;
 brush={id:event.pointerId,start:timeAt(event),end:timeAt(event),pixel:event.clientX};
 chart.setPointerCapture(event.pointerId);chart.focus({preventScroll:true});scheduleDraw();
});
chart.addEventListener('pointermove',event=>{
 if(!plot)return;
 if(brush){if(event.pointerId!==brush.id)return;brush.end=timeAt(event)}
 cursor=timeAt(event);scheduleDraw();
});
chart.addEventListener('pointerup',event=>{
 if(!brush||event.pointerId!==brush.id)return;
 const selection={...brush,end:timeAt(event)};cancelBrush();
 if(Math.abs(event.clientX-selection.pixel)<5)return;
 const duration=Math.max(hour,Math.abs(selection.end-selection.start));
 const center=(selection.start+selection.end)/2;
 const start=clamp(center-duration/2,from,to-duration);
 from=start;to=start+duration;zoomed=true;cursor=null;
 values.textContent='Déplace le curseur sur le graphique pour lire les valeurs.';draw();
});
chart.addEventListener('pointercancel',event=>{if(brush?.id===event.pointerId)cancelBrush()});
chart.addEventListener('lostpointercapture',event=>{if(brush?.id===event.pointerId)cancelBrush()});
chart.addEventListener('dblclick',event=>{event.preventDefault();resetZoom()});
el('historyReset').onclick=resetZoom;
chart.addEventListener('pointerleave',()=>{
 if(brush)return;
 cursor=null;values.textContent='Déplace le curseur sur le graphique pour lire les valeurs.';scheduleDraw();
});
chart.addEventListener('keydown',event=>{
 if(event.key==='Escape'||event.key==='Home'){event.preventDefault();resetZoom();return}
 if(event.key!=='ArrowLeft'&&event.key!=='ArrowRight')return;
 event.preventDefault();
 cursor=clamp((cursor??now)+(event.key==='ArrowRight'?hour:-hour),from,to);draw();
});
async function load(url){
 const response=await fetch(url,{cache:'no-store',signal:AbortSignal.timeout(8000)});
 if(!response.ok)throw Error('HTTP '+response.status);
 const result=await response.json();
 if(!Array.isArray(result.points))throw Error('Série indisponible');
 result.points.sort((a,b)=>a[0]-b[0]);return result;
}
async function refresh(){
 const [probe,venti]=await Promise.allSettled([load('/api/historique/probe'),load('/api/historique/venti')]);
 now=(venti.value?.fin)||Date.now()/1000;
 fullFrom=now-72*hour;fullTo=now+24*hour;
 if(zoomed){
  const duration=to-from;from=clamp(from,fullFrom,fullTo-duration);to=from+duration;
 }else{from=fullFrom;to=fullTo}
 if(brush)cancelBrush();
 if(probe.status==='fulfilled'){sources.probe=probe.value.points;probeAnchor=probe.value.fin||now}
 if(venti.status==='fulfilled'){
  sources.venti=venti.value.points;
  const supply=venti.value.alimentation_historique,warning=el('supplyHistoryWarning');
  warning.hidden=!(supply?.releves_sous_seuil>0&&Number.isFinite(supply.minimum_V));
  if(!warning.hidden){
   const when=stamp=>stamp>0?new Date(stamp*1000).toLocaleString('fr-FR'):'date indisponible';
   warning.textContent='Alerte alimentation : minimum '+number.format(supply.minimum_V)+' V le '+when(supply.minimum_utc)+
    '. Dernier relevé sous 23 V : '+when(supply.derniere_baisse_utc)+'. '+supply.releves_sous_seuil.toLocaleString('fr-FR')+
    ' alertes confirmées sur les 10 derniers jours.';
  }
  currentTarget=venti.value.consigne??null;
  targetChanges=(venti.value.consignes??[]).sort((a,b)=>a[0]-b[0]);
 }
 if(cursor!==null)cursor=clamp(cursor,from,to);
 el('status').textContent='72 h précédentes · 24 h suivantes'+
  (probe.status==='rejected'?' · Connexion Probe interrompue':sources.probe.length?'':' · Aucun relevé Probe')+
  (venti.status==='rejected'?' · Connexion à la centrale interrompue':sources.venti.length?'':' · Aucun relevé de la centrale');
 draw();
 setTimeout(refresh,60000);
}
new ResizeObserver(draw).observe(chart);
refresh();
</script></html>)HTML";
#endif
#undef UI_START
#undef UI_CSS
#undef DEVICE_LABEL
#undef BUNDLE_NAME
