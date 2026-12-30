#pragma once
// The main page, the one a phone opens to drive the robot. The map is in map-page.h, a file of its own so that joystick
// and STOP work even if the map does not. Nothing comes from the internet: letters and drawings are inside.
const char drive_html[] PROGMEM =
    R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>Sesame</title>
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no,viewport-fit=cover">
<meta name="apple-mobile-web-app-capable" content="yes">
<meta name="mobile-web-app-capable" content="yes">
<meta name="theme-color" content="#b4cfc3">
<style>
/* Signika by Anna Giedrys, SIL Open Font License 1.1: only the letters of this page */
@font-face { font-family: Signika; src: url(data:font/woff2;base64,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) }

/* The raccoon walks on green tiles, the boxer on the blue mat of the ring. Yellow is what you hold or have chosen, red is
   only STOP. */
:root {
  --floor: #b4cfc3; --line: #cde0d7; --ink: #12191a; --soft: #2b3a38; --card: #f6faf7; --text: #12191a;
  --mask: #12191a; --well: #25322f; --past: #4b615b; --cap: #f7b32b; --on: #f7b32b; --onText: #12191a; --accent: #12191a;
  --stop: #d3131b; --vh: 1vh; --stick: min(54vw, 37 * var(--vh), 300px); --gap: 12px;
}
:root.boxer {
  --floor: #2858d2; --line: #3f6ee4; --ink: #fff; --soft: #e3ebff; --text: #0a1433;
  --mask: #0a1433; --well: #1c2b63; --past: #44579f; --cap: #ffd23f; --on: #ffd23f; --onText: #0a1433; --accent: #ffd23f;
}
@supports (height: 1dvh) { :root { --vh: 1dvh } }

* {
  box-sizing: border-box;
  -webkit-tap-highlight-color: transparent;
  -webkit-user-select: none;
  user-select: none;
  -webkit-touch-callout: none;
}
[hidden] { display: none !important }
html, body { margin: 0; overflow: hidden; background: var(--floor); overscroll-behavior: none }
body {
  position: fixed; inset: 0 0 auto; height: calc(100 * var(--vh));
  color: var(--ink);
  font: 16px/1.2 Signika, system-ui, sans-serif;
  display: grid;
  grid-template: "head" auto "notice" auto "pages" minmax(0, 1fr) "tabs" auto "grip" auto "stop" auto / minmax(0, 1fr);
}
h2 { margin: 0; font-size: 16px; font-weight: 400 }
p { margin: 0; font-size: 14px; line-height: 1.3; color: var(--soft) }
a { color: inherit; font-size: 16px }
button, input { font: inherit; border: 0; border-radius: 10px; min-height: 44px; min-width: 0; touch-action: manipulation }
button { color: var(--text); background: var(--card); padding: 0 6px }
button:active { transform: scale(.96) }
button:disabled { opacity: .5 }
:focus-visible { outline: 3px solid var(--ink); outline-offset: 2px }
input {
  width: 100%; padding: 0 12px; color: var(--text); background: var(--card);
  -webkit-user-select: text; user-select: text;
}
.on { color: var(--onText); background: var(--on) }

/* ---- To look at: the face of the robot, what it is doing, the floor */
#map { grid-area: 1 / 1 / 5 / -1; margin-bottom: -70px; position: relative }
#mapView { position: absolute; width: 100%; height: 100%; touch-action: none; transition: opacity .2s }
body[data-page]:not([data-page="0"]):not(.driving) #mapView { opacity: 0 }
header {
  grid-area: head; position: relative; display: flex; align-items: center; gap: 12px; pointer-events: none;
  padding: max(10px, env(safe-area-inset-top)) 14px 8px;
}
#face { width: 128px; flex: none; background: #000; border: 5px solid #000; border-radius: 9px; image-rendering: pixelated }
#status { min-width: 0; flex: 1; display: grid; gap: 1px }
#statusText { display: block; font-size: 20px; line-height: 1.1 }  /* two lines are as high as the face */
#statusText::first-letter, #time span::first-letter { text-transform: uppercase }
#news, #time { grid-area: 2 / 1; display: flex; gap: 12px; align-items: center; height: 24px; font-size: 14px; white-space: nowrap; color: var(--soft) }
#time:not([hidden]) + #news { visibility: hidden }
#battery.low, #battery.empty { color: var(--text); background: #ffb62e; border-radius: 5px; padding: 2px 6px; margin-left: -2px }
/* How much is left: the rings of a raccoon's tail go away one by one. */
#time i {
  flex: 0 1 112px; height: 14px; border-radius: 4px 9px 9px 4px; background: var(--line);
}
#time b {
  display: block; height: 100%; border-radius: inherit;
  background: repeating-linear-gradient(90deg, var(--ink) 0 9px, var(--card) 9px 16px);
}
:root.boxer #time b { background: repeating-linear-gradient(90deg, var(--on) 0 9px, var(--mask) 9px 16px) }

/* ---- With the stick at rest: four pages side by side. They go away when a thumb is on the stick. */
#pages {
  grid-area: pages; position: relative; display: flex; overflow: auto hidden; scroll-snap-type: x mandatory;
  pointer-events: none; scrollbar-width: none; transition: opacity .18s;
}
section { flex: 0 0 100%; scroll-snap-align: start; scroll-snap-stop: always; overflow: hidden auto; padding: 4px 14px 12px; pointer-events: auto; scrollbar-width: none; overscroll-behavior-y: contain }
#pages::-webkit-scrollbar, section::-webkit-scrollbar { display: none }
nav { grid-area: tabs; position: relative; display: grid; grid-template-columns: repeat(4, 1fr); gap: 4px; padding: 0 14px 8px; transition: opacity .18s }
nav button { color: var(--ink); background: none }
nav .on { color: var(--onText); background: var(--on) }
.driving #pages, .driving nav { opacity: 0; visibility: hidden; transition: opacity .12s, visibility 0s .12s }

.more { -webkit-mask: linear-gradient(#000 calc(100% - 48px), #0000); mask: linear-gradient(#000 calc(100% - 48px), #0000) }
.off #pages, .off #side button { opacity: .4; pointer-events: none }

#mapPage { display: flex; flex-direction: column; justify-content: flex-end; gap: 8px; pointer-events: none; overflow: hidden }
#mapPage > * { pointer-events: auto }
#mapText { pointer-events: none; font-size: 14px; color: var(--soft) }
#mapText.lost { align-self: flex-start; padding: 6px 10px; border-radius: 6px; color: var(--text); background: #ffb62e }
.row { display: grid; grid-template-columns: 1fr 1fr; gap: 8px }

/* Moves and faces stand on the tiles of the floor. */
.grid { display: grid; grid-template-columns: repeat(auto-fill, minmax(82px, 1fr)); gap: 4px }
.grid button {
  display: flex; flex-direction: column; align-items: center; justify-content: space-between;
  min-height: 86px; padding: 5px 2px 7px; border-radius: 3px; font-size: 15px; line-height: 1; text-align: center;
}
.grid svg { width: 64px; height: 46px; overflow: visible; fill: none; stroke: currentColor; stroke-width: 2; stroke-linecap: round; stroke-linejoin: round }
.grid span { min-height: 16px; display: grid; place-items: center; flex: 1 }
.grid .wide { grid-column: 1 / -1; flex-direction: row; gap: 10px; padding: 6px 12px; text-align: left; justify-content: flex-start }
.wide p { color: inherit; flex: 1 }
.wide b { display: block; font-weight: 400; font-size: 16px; margin-bottom: 2px }
.grid .wide span { display: block; min-height: 0 }
#faces { grid-template-columns: repeat(3, 1fr) }
#faces canvas { width: 100%; max-width: 112px; border-radius: 4px; image-rendering: pixelated }
#faces button { min-height: 80px; gap: 5px; padding: 6px }
#faces .wide { gap: 14px }
#faces .wide canvas { width: 96px }
.sent svg, .sent canvas { animation: sent .5s infinite alternate }
.now svg { animation: now .45s infinite alternate ease-in-out; transform-origin: 50% 90% }
@keyframes sent { to { opacity: .35 } }
@keyframes now { from { transform: rotate(-7deg) } to { transform: rotate(7deg) translateY(-2px) } }

/* The camera on the roof: the slider is what the camera sees, left is left */
#camera, #gripper { display: grid; gap: 6px; margin-bottom: 10px; padding: 10px 12px; border-radius: 10px; background: var(--card) }
#pan { width: 100%; min-height: 44px; padding: 0; background: none; accent-color: var(--on); touch-action: none }
#notice button { width: 100%; margin-top: 10px }

/* Settings: name on the left, choice on the right */
#settings { display: grid; gap: 12px; align-content: start }
.set { display: grid; grid-template-columns: 82px minmax(0, 1fr); gap: 4px 10px; align-items: center }
.set > p, .set > a, .set > .second { grid-column: 2 }
.choice { display: grid; grid-auto-flow: column; grid-auto-columns: 1fr; background: var(--card); border-radius: 10px }
.choice button { background: none; font-size: 15px; padding: 0 2px }
.choice .on { background: var(--on) }
#settings > a { padding: 12px 0 14px 92px }

/* What is wrong and what to do, instead of the pages */
#notice {
  grid-area: notice; position: relative; z-index: 3; margin: 4px 14px;
  padding: 14px 16px; border-radius: 10px; color: var(--text); background: var(--card);
}
#notice b { display: block; font-weight: 400; font-size: 20px; line-height: 1.15; margin-bottom: 6px }
#notice p { font-size: 16px; color: inherit }
#notice.late { animation: late 1.2s }
.warned #mapText { visibility: hidden }  /* one thing to do at a time */
@keyframes late { 0%, 99% { opacity: 0 } }

/* ---- To touch: the mask of the raccoon, a thumb in each eye */
#grip { grid-area: grip; position: relative; display: flex; align-items: stretch }
#stick, #side { background: var(--mask); position: relative; padding: var(--gap) }
#stick { flex: none; display: grid; place-items: center; border-radius: calc(var(--stick) / 2 + var(--gap)) 46px 0 0 }
#side { flex: 1; min-width: 0; display: flex; flex-direction: column; gap: 6px; border-radius: 46px 46px 0 0; padding: 14px 14px var(--gap) 8px }
#joystick {
  position: relative; width: var(--stick); height: var(--stick); border-radius: 50%; touch-action: none;
  background: var(--well); color: #c9ccd6; font-size: 14px;
}
#joystick b { position: absolute; font-weight: 400; transform: translate(-50%, -50%); pointer-events: none; transition: opacity .15s }
.driving #joystick b { opacity: 0 }
#way {  /* lights up on the side where the thumb pushes */
  position: absolute; inset: 0; border-radius: 50%; opacity: 0; pointer-events: none;
  background: conic-gradient(from -32deg, var(--cap) 64deg, transparent 0);
  -webkit-mask: radial-gradient(closest-side, transparent 92%, #000 93%);
  mask: radial-gradient(closest-side, transparent 92%, #000 93%);
}
#knob {
  position: absolute; left: 30%; top: 30%; width: 40%; height: 40%; border-radius: 50%; pointer-events: none;
  background: radial-gradient(circle at 50% 38%, #0000001f, #0000 56%), var(--cap);
  box-shadow: inset 0 0 0 5px var(--cap), inset 0 0 0 7px #0000001c, 0 6px 0 #00000059;
}
.off #knob { background: var(--past); box-shadow: none }
/* In the corner that the round stick leaves free: with it on, left and right walk sideways instead of turning. */
#across {
  position: absolute; right: 5px; bottom: 5px; width: calc(var(--stick) * .21); height: calc(var(--stick) * .21); min-height: 0; padding: 0;
  display: grid; place-items: center; border-radius: 50%; color: #fff; background: var(--well); touch-action: none;
}
#across svg { width: 58%; fill: none; stroke: currentColor; stroke-width: 2.6; stroke-linecap: round; stroke-linejoin: round }
.across #across { color: var(--text); background: var(--cap) }
.across .turning, body:not(.across) .sideways { display: none }
#posture { display: grid; grid-template-columns: 1fr 1fr; gap: 6px; transition: opacity .15s }
#posture button { border-radius: 26px 6px 6px 6px }
#posture button + button { border-radius: 6px 26px 6px 6px }
#posture button, #speed button { color: #fff; background: var(--well); padding: 0 2px }
.driving #posture { opacity: .35 }
/* The lever of the speed fills up from below. */
#speed { flex: 1; display: grid; gap: 3px; touch-action: none; border-radius: 8px; overflow: hidden }
#speed button { border-radius: 3px; font-size: 17px; touch-action: none }
#speed button:active { transform: none }
#speed .on { color: var(--text); background: var(--cap) }
#speed .on ~ button { background: var(--past) }
.slow #speed button:not(:last-child) { opacity: .6 }

/* The whole lower edge of the phone, under both thumbs, in every page */
.stop {
  position: relative; z-index: 4; border-radius: 0; color: #fff; background: var(--stop); border-top: 4px solid #fff;
  height: calc(66px + env(safe-area-inset-bottom)); padding: 0 0 env(safe-area-inset-bottom);
  font-size: 34px; letter-spacing: 7vw; text-indent: 7vw; overflow: hidden; touch-action: none;
}
.stop:active { transform: none; background: #8e0a10 }
#stop { grid-area: stop }

/* PIN: our own keys, so that no keyboard covers STOP */
#pinScreen {
  position: absolute; inset: 0; z-index: 9; background: var(--floor);
  display: grid; grid-template: minmax(0, 1fr) auto / minmax(0, 1fr);
}
#pinBody {
  overflow: auto; display: grid; gap: 10px; align-content: safe center; justify-items: center; justify-content: center;
  padding: max(12px, env(safe-area-inset-top)) 20px 12px; grid-template-columns: minmax(0, 300px);
}
#pinBody canvas { width: 128px; border: 5px solid #000; border-radius: 9px; image-rendering: pixelated }
#pinBody h2 { font-size: 21px }
#pinInput { text-align: center; font-size: 26px; letter-spacing: .3em }
#pinInput::placeholder { letter-spacing: 0 }
#keys { display: grid; grid-template-columns: repeat(3, 1fr); gap: 6px; width: 100% }
#keys button { min-height: 52px; font-size: 24px }
#keys button:nth-child(10), #keys button:nth-child(12) { font-size: 17px }
#pinEnter { color: var(--onText); background: var(--on) }
#pinForgot { min-height: 44px; display: grid; place-items: center; text-align: center }
#pinError { min-height: 20px; text-align: center }

/* Small phone upright */
@media (max-width: 374px), (max-height: 560px) {
  :root { --gap: 8px; --stick: min(51vw, 37 * var(--vh)) }
  header { padding: max(6px, env(safe-area-inset-top)) 10px 5px; gap: 9px }
  #face { width: 96px; border-width: 4px }
  #statusText { font-size: 16px; line-height: 1.05 }
  #news, #time { font-size: 13px; gap: 8px; height: 18px }
  section, nav { padding-left: 10px; padding-right: 10px }
  nav { padding-bottom: 5px }
  #side { padding: 9px 9px 8px 3px; border-radius: 36px 36px 0 0 }
  #posture button { font-size: 14px; line-height: 1 }
  .stop { height: calc(56px + env(safe-area-inset-bottom)); font-size: 28px }
  .set { grid-template-columns: 70px minmax(0, 1fr) }
  .choice button { font-size: 14px }
  #settings > a { padding-left: 80px }
  #pinBody { gap: 6px }
  #pinBody canvas { display: none }
  #keys button { min-height: 46px }
}
/* Lying: a thumb on each side, the floor in the middle */
@media (orientation: landscape) and (min-width: 480px) {
  :root { --stick: min(32vw, 100 * var(--vh) - 78px, 280px) }
  body {
    grid-template: "left head right" auto "left notice right" auto "left pages right" minmax(0, 1fr)
      "left tabs right" auto "stop stop stop" auto / auto minmax(0, 1fr) auto;
  }
  #map { margin-bottom: 0 }
  #grip { display: contents }
  #stick, #side { align-self: end; height: 100%; z-index: 1 }
  #stick { grid-area: left; border-radius: 0 60px 0 0; padding-left: max(var(--gap), env(safe-area-inset-left)); align-content: end }
  #side { grid-area: right; width: calc(136px + env(safe-area-inset-right)); border-radius: 60px 0 0 0; padding: 10px max(10px, env(safe-area-inset-right)) var(--gap) 10px; justify-content: flex-end }
  #posture button { border-radius: 26px 6px 6px 6px }
  #posture button + button { border-radius: 6px }
  #speed { max-height: 190px }
  .stop { height: calc(50px + env(safe-area-inset-bottom)); font-size: 28px; letter-spacing: 7vw; text-indent: 7vw }
  #faces { grid-template-columns: repeat(auto-fill, minmax(82px, 1fr)) }
  #faces .wide, .grid .wide { grid-column: auto / span 2 }
  #faces .wide { grid-column: auto; flex-direction: column; padding: 6px; gap: 5px; text-align: center }
  #faces .wide canvas { width: 100% }
  .left #stick { grid-area: right; border-radius: 60px 0 0 0; padding: var(--gap) max(var(--gap), env(safe-area-inset-right)) var(--gap) var(--gap) }
  .left #side { grid-area: left; border-radius: 0 60px 0 0; padding-left: max(10px, env(safe-area-inset-left)) }
  #pinBody { grid-template-columns: minmax(0, 220px) 250px; column-gap: 28px; align-items: center }
  #keys { grid-area: 1 / 2 / span 5 }
  #keys button { min-height: 44px }
  #pinBody canvas { display: none }
}
@media (orientation: landscape) and (max-width: 600px) {
  .set { grid-template-columns: minmax(0, 1fr) }
  .set > p, .set > a, .set > .second { grid-column: 1 }
  #settings > a { padding-left: 0 }
}
@media (orientation: landscape) and (min-height: 561px) {
  #stick, #side { height: auto }
  #side { width: 210px }
  #speed { min-height: 190px }
  #stick { border-radius: 0 180px 0 0 }
  .stop { height: 72px }
}
@media (min-width: 1000px) {
  #moves { grid-template-columns: repeat(auto-fill, minmax(130px, 1fr)) }
  #moves .wide { grid-column: 1 / -1 }
}
.left #grip { flex-direction: row-reverse }
/* The keyboard is open: the stick is not needed */
.typing #grip, .typing header, .typing nav { display: none }
@media (max-height: 380px) and (max-width: 479px) { #grip, header { display: none } }
@media (prefers-reduced-motion: reduce) {
  *, ::before { animation: none !important; transition: none !important }
}
</style>
</head>
<body data-page="0">
<div id="pinScreen" hidden>
  <div id="pinBody">
    <canvas width="128" height="64"></canvas>
    <h2>Robot PIN</h2>
    <input id="pinInput" type="password" inputmode="none" autocomplete="off" aria-label="PIN">
    <div id="pinError" role="alert"></div>
    <div id="keys"></div>
    <a id="pinForgot" href="#">I forgot the PIN: use the main password</a>
  </div>
  <button id="pinStop" class="stop">STOP</button>
</div>

<div id="map"><canvas id="mapView"></canvas></div>
<header>
  <canvas id="face" width="128" height="64"></canvas>
  <div id="status">
    <span id="statusText" role="status">Connecting...</span>
    <div id="time" hidden><i><b></b></i><span></span></div>
    <div id="news"><span id="battery" hidden></span><span id="signal"></span></div>
  </div>
</header>

<main id="pages">
  <section id="mapPage">
    <span id="mapText"></span>
    <div class="row">
      <button id="goHome" class="on" data-command="p home">Back to the start</button>
      <button data-command="h">The start is here</button>
    </div>
  </section>
  <section>
    <div id="camera" hidden>
      <h2>Camera</h2>
      <input type="range" id="pan" min="-80" max="80" step="5" value="0" aria-label="Camera">
      <div class="row"><button data-command="v s">Look around</button><button id="ahead" data-command="v 0">Look ahead</button></div>
    </div>
    <div id="gripper" hidden>
      <h2>Gripper</h2>
      <div class="row"><button data-command="p pick">Pick up</button><button data-command="p place">Put down</button></div>
      <div class="row"><button data-command="K o">Open</button><button data-command="K c">Close</button></div>
    </div>
    <div class="grid" id="moves">
      <button data-command="p something">Do something</button>
      <button data-command="p demo">Show</button>
      <button data-command="p dance">Dance</button>
      <button data-command="p wave">Wave</button>
      <button data-command="p box">Boxing</button>
      <button data-command="p race">Ready, set, go!</button>
      <button data-command="p wag">Wag</button>
      <button data-command="p spin">Spin</button>
      <button data-command="p bow">Bow</button>
      <button data-command="p pushup">Push-ups</button>
      <button data-command="p stretch">Stretch</button>
      <button data-command="p shake">Shake</button>
      <button data-command="p cute">Cute</button>
      <button data-command="p shrug">Shrug</button>
      <button data-command="p swim">Swim</button>
      <button data-command="p worm">Worm</button>
      <button data-command="p crab">Crab</button>
      <button data-command="p point">Point</button>
      <button data-command="p square">Square</button>
      <button data-command="p sleep">Sleep</button>
      <button class="wide" data-command="p level"><p><b>Keep level</b><span>Put it on a board and tilt the board: its back stays flat.</span></p></button>
    </div>
  </section>
  <section>
    <div class="grid" id="faces">
      <button data-command="f happy">Happy</button>
      <button data-command="f love">Love</button>
      <button data-command="f surprised">Surprised</button>
      <button data-command="f sad">Sad</button>
      <button data-command="f angry">Angry</button>
      <button data-command="f sleepy">Sleepy</button>
      <button data-command="f curious">Curious</button>
      <button data-command="f wink">Wink</button>
      <button data-command="f confused">Confused</button>
      <button class="wide" data-command="f normal">Normal</button>
    </div>
  </section>
  <section id="settings">
    <div class="set"><h2>Language</h2><div class="choice">
      <button data-language="0">Italiano</button><button data-language="1">English</button></div></div>
    <div class="set"><h2>Theme</h2><div class="choice">
      <button data-theme="0">Raccoon</button><button data-theme="1">Boxer</button></div></div>
    <div class="set"><h2>Stick</h2><div class="choice">
      <button data-hand="0">On the left</button><button data-hand="1">On the right</button></div></div>
    <div class="set"><h2>Tiles, cm</h2><div class="choice">
      <button data-tile="30">30</button><button data-tile="40">40</button><button data-tile="45">45</button><button data-tile="50">50</button><button data-tile="60">60</button></div>
      <p>The squares drawn on the map. The robot walks on any floor.</p></div>
    <div class="set"><h2>Eye light</h2><div class="choice">
      <button data-light="0">Off</button><button data-light="1">Low</button><button data-light="2">Medium</button><button data-light="3">High</button></div></div>
    <div class="set"><h2>Battery</h2><div class="row">
      <button data-command="z">Low power</button><button data-command="c">Battery charged</button></div>
      <p>After every charge press “Battery charged”: from there the robot estimates how much is left (~ means about).</p></div>
    <div class="set"><h2>Compass</h2><button data-command="p turns">Turn 5 times</button>
      <p>To do once, it finds the way back better. First put the robot along a straight line, such as the one between two tiles.</p>
      <p>If it ends askew, straighten it with the stick. Then:</p>
      <button data-command="d" class="second">It is straight</button></div>
    <div class="set"><h2>Thighs</h2><div class="choice">
      <button data-legs="0">Short</button><button data-legs="1">Long, +15 mm</button></div>
      <p>The ones mounted on the robot. With the wrong choice the map counts one road for another.</p></div>
    <div class="set"><h2>Camera</h2><div class="choice">
      <button data-camera="0">No</button><button data-camera="1">On the roof</button></div></div>
    <div class="set"><h2>Gripper</h2><div class="choice">
      <button data-gripper="0">No</button><button data-gripper="1">Under the nose</button></div>
      <p>Keep your fingers away from it. STOP lets go of what it holds.</p></div>
    <div class="set" id="frontSet" hidden><h2>Obstacles</h2><div class="choice">
      <button data-front="1">It stops</button><button data-front="0">It goes on</button></div>
      <p>It sees walls and what is right in front. Not stairs: keep it away from them.</p></div>
    <div class="set"><h2>Tail</h2><div class="choice">
      <button data-tail="0">No</button><button data-tail="1">If I ask</button><button data-tail="2">By itself</button></div>
      <p>After a fall it puts the robot back on its feet. Hands away when the screen says so.</p></div>
    <div class="set"><h2>Alone</h2><div class="choice">
      <button data-life="0">Still</button><button data-life="1">Eyes</button><button data-life="2">Legs too</button></div>
      <p>What it does when nobody gives it orders. It never walks by itself.</p></div>
    <div class="set"><h2>PIN</h2><div class="row">
      <input id="newPin" inputmode="numeric" maxlength="4" autocomplete="off" aria-label="PIN"><button id="savePin"></button></div>
      <p>Phones on your saved home Wi-Fi are not asked for it.</p></div>
    <div class="set"><h2>The robot's own Wi-Fi</h2><div class="row">
      <button data-command="N">New password</button><button data-command="N -">Back to 12345678</button></div>
      <p id="ownWifiText">From the factory the password is 12345678, and everybody nearby can get in. The robot makes a new one and writes it on its screen.</p></div>
    <a href="/advanced">Advanced settings and Wi-Fi</a>
  </section>
</main>
<div id="notice" role="alert" hidden><b></b><p></p><button id="getUp" class="on" data-command="p getup" hidden>Get up by yourself</button></div>
<nav>
  <button>Map</button><button>Moves</button><button>Faces</button><button>Settings</button>
</nav>
<div id="grip">
  <div id="stick">
    <div id="joystick">
      <b style="left:50%;top:11%">forward</b>
      <b style="left:50%;top:89%">back</b>
      <b class="turning" style="left:15%;top:50%">turn</b>
      <b class="turning" style="left:85%;top:50%">turn</b>
      <b class="sideways" style="left:15%;top:50%">aside</b>
      <b class="sideways" style="left:85%;top:50%">aside</b>
      <div id="way"></div>
      <div id="knob"></div>
    </div>
    <button id="across" aria-label="aside" aria-pressed="false"><svg viewBox="0 0 24 24"><path d="M8 7L3 12l5 5M16 7l5 5-5 5M3 12h18"/></svg></button>
  </div>
  <div id="side">
    <div id="posture">
      <button data-command="p up">Stand up</button><button data-command="p down">Sit down</button>
    </div>
    <div id="speed">
      <button data-gait="2">Run</button>
      <button data-gait="1" class="on">Walk</button>
      <button data-gait="0">Slow</button>
    </div>
  </div>
</div>
<button id="stop" class="stop">STOP</button>
<script>
const $ = id => document.getElementById(id), body = document.body, root = document.documentElement;

// ---- Language ----
// The page is written in English; this table has the Italian for every text of the HTML.
const ITALIAN = {
  'Robot PIN': 'PIN del robot',
  'Enter': 'Entra',
  'Clear': 'Cancella',
  'I forgot the PIN: use the main password': 'Ho dimenticato il PIN: uso la password principale',
  'The robot\'s own Wi-Fi': 'Rete Wi-Fi del robot',
  'New password': 'Password nuova',
  'Back to 12345678': 'Torna a 12345678',
  'From the factory the password is 12345678, and everybody nearby can get in. The robot makes a new one and writes it on its screen.':
    'Di fabbrica la password è 12345678, e chiunque sia vicino può entrare. Il robot ne inventa una nuova e la scrive sul suo schermo.',
  'Stand up': 'Alzati',
  'Sit down': 'Siediti',
  'forward': 'avanti',
  'back': 'indietro',
  'turn': 'gira',
  'Map': 'Mappa',
  'Back to the start': 'Torna alla partenza',
  'The start is here': 'La partenza \u00e8 qui',
  'Slow': 'Piano',
  'Walk': 'Camminata',
  'Run': 'Corsa',
  'Settings': 'Opzioni',
  'Theme': 'Tema',
  'Raccoon': 'Procione',
  'Boxer': 'Pugile',
  'Language': 'Lingua',
  'Stick': 'Levetta',
  'On the left': 'A sinistra',
  'On the right': 'A destra',
  'Phones on your saved home Wi-Fi are not asked for it.': 'Non si chiede ai telefoni sul Wi-Fi di casa salvato.',
  'Tiles, cm': 'Piastrelle, cm',
  'The squares drawn on the map. The robot walks on any floor.':
    'I quadri disegnati sulla mappa. Il robot cammina su ogni pavimento.',
  'Eye light': 'Luce occhi',
  'Off': 'Spenta',
  'Low': 'Bassa',
  'Medium': 'Media',
  'High': 'Forte',
  'Battery': 'Batteria',
  'Low power': 'Riposo',
  'Battery charged': 'Batteria carica',
  'After every charge press “Battery charged”: from there the robot estimates how much is left (~ means about).':
    'Dopo ogni ricarica premi «Batteria carica»: da l\u00ec il robot stima quanto resta (~ vuol dire circa).',
  'Compass': 'Bussola',
  'To do once, it finds the way back better. First put the robot along a straight line, such as the one between two tiles.':
    'Da fare una volta, poi torna indietro meglio. Prima metti il robot lungo una riga dritta, per esempio tra due piastrelle.',
  'If it ends askew, straighten it with the stick. Then:': 'Se finisce storto, raddrizzalo con la levetta. Poi:',
  'Turn 5 times': 'Gira 5 volte',
  'It is straight': '\u00c8 dritto',
  'Moves': 'Mosse',
  'Ready, set, go!': 'Pronti, via!',
  'Boxing': 'Pugilato',
  'Wag': 'Scodinzola',
  'Keep level': 'Resta piatto',
  'Put it on a board and tilt the board: its back stays flat.':
    'Mettilo su una tavola e inclina la tavola: la schiena resta piatta.',
  'Stretch': 'Stiracchiati',
  'Spin': 'Piroetta',
  'Square': 'Quadrato',
  'Sleep': 'Nanna',
  'Wave': 'Saluta',
  'Dance': 'Balla',
  'Bow': 'Inchino',
  'Point': 'Indica',
  'Push-ups': 'Flessioni',
  'Shake': 'Scuotiti',
  'Cute': 'Tenero',
  'Shrug': 'Boh',
  'Swim': 'Nuota',
  'Worm': 'Verme',
  'Crab': 'Granchio',
  'Faces': 'Facce',
  'Happy': 'Felice',
  'Love': 'Amore',
  'Surprised': 'Sorpreso',
  'Sad': 'Triste',
  'Angry': 'Arrabbiato',
  'Sleepy': 'Assonnato',
  'Curious': 'Curioso',
  'Wink': 'Occhiolino',
  'Confused': 'Confuso',
  'Normal': 'Normale',
  'Advanced settings and Wi-Fi': 'Impostazioni avanzate e Wi-Fi',
  'Camera': 'Camera',
  'Look around': 'Guarda intorno',
  'Look ahead': 'Guarda avanti',
  'Do something': 'Fai tu',
  'Show': 'Spettacolo',
  'Get up by yourself': 'Rialzati da solo',
  'No': 'No',
  'On the roof': 'Sul tetto',
  'Gripper': 'Pinza',
  'Pick up': 'Raccogli',
  'Put down': 'Posa',
  'Open': 'Apri',
  'Close': 'Chiudi',
  'Under the nose': 'Sotto il muso',
  'Keep your fingers away from it. STOP lets go of what it holds.':
    'Tieni lontane le dita. STOP lascia andare quello che stringe.',
  'Obstacles': 'Ostacoli',
  'It stops': 'Si ferma',
  'It goes on': 'Va avanti',
  'It sees walls and what is right in front. Not stairs: keep it away from them.':
    'Vede i muri e quello che ha proprio davanti. Le scale no: tienilo lontano.',
  'Tail': 'Coda',
  'aside': 'di lato',
  'Thighs': 'Cosce',
  'Short': 'Corte',
  'Long, +15 mm': 'Lunghe, +15 mm',
  'The ones mounted on the robot. With the wrong choice the map counts one road for another.':
    'Quelle montate sul robot. Con la scelta sbagliata la mappa conta una strada per un\'altra.',
  'If I ask': 'Se chiedo',
  'By itself': 'Da sola',
  'After a fall it puts the robot back on its feet. Hands away when the screen says so.':
    'Dopo una caduta rimette in piedi il robot. Togli le mani quando lo dice lo schermo.',
  'Alone': 'Da solo',
  'Still': 'Fermo',
  'Eyes': 'Occhi',
  'Legs too': 'Anche zampe',
  'What it does when nobody gives it orders. It never walks by itself.':
    'Che cosa fa quando nessuno gli d\u00e0 ordini. Da solo non cammina mai.',
};
// What the robot is doing, by command name: [Italian, English]. The others: the name of their button.
const DOING = {
  drive: ['sto camminando', 'walking'],
  up: ['mi alzo', 'standing up'],
  down: ['mi siedo', 'sitting down'],
  dance: ['ballo', 'dancing'],
  sleep: ['dormo', 'sleeping'],
  wag: ['scodinzolo', 'wagging'],
  stretch: ['mi stiracchio', 'stretching'],
  spin: ['piroetta', 'spinning'],
  race: ['pronti, partenza, via!', 'ready, set, go!'],
  box: ['mi alleno', 'training'],
  square: ['faccio un quadrato', 'walking a square'],
  home: ['torno indietro', 'going back'],
  turns: ['faccio cinque giri', 'turning five times'],
  level: ['resto piatto', 'keeping level'],
  getup: ['mi rialzo, via le mani', 'getting up, hands away'],
  demo: ['faccio lo spettacolo', 'doing my show'],
  pick: ['raccolgo, via le mani', 'picking up, hands away'],
  place: ['lo poso', 'putting it down'],
  alone: ['mi stiro da solo', 'stretching by myself'],
};
// Seconds from standing, measured by running the robot program on a PC. 0: it goes on until STOP.
const SECONDS = {
  up: 1.7, down: 1.7, sleep: 1.7, pick: 4.2, place: 3.1, stretch: 6.2, wag: 4.4, spin: 9.2, race: 5.2, square: 11.2, box: 10.9, wave: 6.2,
  swim: 4.2, point: 2.4, pushup: 5.9, bow: 4.4, cute: 4.3, worm: 4.7, shake: 4.3, shrug: 3.2, crab: 5.4, turns: 45,
  level: 300, dance: 0,
};

// ---- Drawings ----
// The 20 drawings of the raccoon and of the boxer, the same dots as on the robot.
const drawings = new Image();
drawings.src = 'data:image/png;base64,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';

// Rectangle with round corners, row by row: whole dots only, like the display.
function box(g, x, y, w, h, r, colour) {
  g.fillStyle = colour;
  r = Math.min(r, h / 2, w / 2);
  for (let i = 0; i < h; i++) {
    const d = Math.max(r - i - .5, r - h + i + .5, 0), cut = Math.round(r - Math.sqrt(r * r - d * d));
    g.fillRect(x + cut, y + i, w - 2 * cut, 1);
  }
}

// The eyes of the robot (eyes.h). lookX and lookY as the stick, shut from 0 to 1.
function drawEyes(g, mood, lookX = 0, lookY = 0, shut = 0) {
  g.fillStyle = '#000';
  g.fillRect(0, 0, 128, 64);
  const wide = mood == 'surprised', down = mood == 'sad' || mood == 'sleepy', cross = mood == 'angry' || mood == 'run';
  for (const side of [0, 1]) {
    let w = wide ? 42 : 36, h = wide ? 50 : mood == 'sleepy' ? 16 : mood == 'run' ? 28 : 36;
    let x = (wide ? 15 + side * 56 : 21 + side * 50) + Math.round(lookX * 20);
    if (mood == 'love') {
      const c = 36 + side * 56;
      box(g, c - 21, 14, 22, 22, 11, '#fff');
      box(g, c - 1, 14, 22, 22, 11, '#fff');
      for (let i = 0; i < 25; i++) g.fillRect(c - 20 + i * .8 | 0, 28 + i, 40 - 2 * (i * .8 | 0), 1);
      continue;
    }
    if (mood == 'curious') x -= 16, h = side ? 34 : 43;
    if (mood == 'confused') x -= 12;
    if (mood == 'wink' && !side) h = 3;
    h = Math.max(2, Math.round(h * (1 - shut)));
    const y = Math.round((64 - h) / 2 + (mood == 'sad' ? 14 : mood == 'curious' ? 8 : lookY * 12));
    box(g, x, y, w, h, wide ? 20 : 10, '#fff');
    if (mood == 'happy') box(g, x - 1, y + 20, w + 2, 30, 10, '#000');
    g.fillStyle = '#000';
    if (down || cross) for (let i = 0; i < h / 2; i++) {  // slanted eyelid: low outside if sad, inside if angry
      const cut = Math.round(w * (1 - 2 * i / h));
      g.fillRect(down == !side ? x : x + w - cut, y + i, cut, 1);
    }
  }
}

// What each drawing lasts, in tenths of a second: [drawing, time...]
const RACCOON = [0, 24, 1, 1, 2, 1, 1, 1, 0, 18, 3, 9, 0, 6, 4, 9, 0, 12, 5, 2, 0, 2, 5, 2, 0, 20, 1, 1, 2, 1, 1, 1, 0, 22, 7, 6];
const BOXER = [10, 2, 11, 2, 10, 2, 11, 2, 12, 1, 13, 2, 12, 1, 10, 2, 11, 2, 14, 1, 15, 2, 14, 1, 10, 2, 11, 2, 10, 2, 12, 1, 13, 3,
  12, 1, 10, 3, 16, 4, 17, 4, 16, 4, 17, 4, 18, 3, 19, 2, 18, 3, 19, 2, 18, 3];
const calm = matchMedia('(prefers-reduced-motion: reduce)');
function drawScene(g, scene) {
  let time = calm.matches ? 0 : Date.now() / 100 % scene.reduce((sum, v, i) => i % 2 ? sum + v : sum, 0), i = 0;
  while ((time -= scene[i + 1]) > 0) i += 2;
  g.drawImage(drawings, 0, -64 * scene[i]);
}

// The face of the page is the one that the robot has now: while the thumb pushes, its eyes go where the thumb goes.
const FACE_OF = { up: 'drive', down: 'sleepy', sleep: 'sleepy', stretch: 'sleepy', home: 'drive', square: 'drive', turns: 'drive',
  level: 'drive', race: 'run', drive: 'drive', shrug: 'confused', shake: 'angry', pushup: 'run', point: 'curious' };
const face = $('face').getContext('2d');
let mood = '';  // the one chosen among the faces
function drawFace() {
  const blink = !calm.matches && Date.now() % 3700 < 130 ? .9 : 0;
  const boxer = root.classList.contains('boxer');
  $('face').style.opacity = live() ? 1 : .55;
  if (fallen) {
    face.fillStyle = '#000';
    face.fillRect(0, 0, 128, 64);
    face.fillStyle = '#fff';
    face.font = '34px Signika, sans-serif';
    face.textAlign = 'center';
    face.fillText(tr('AIUTO!', 'HELP!'), 64, 44);
  } else if (!live()) face.drawImage(drawings, 0, -64 * 2);
  else if (pointer !== null) drawEyes(face, gait == 2 ? 'run' : 'drive', x, -y, gait == 2 ? 0 : blink);
  else if (doing == 'box' || !doing && !mood && boxer && !resting) drawScene(face, BOXER);
  else if (doing) drawEyes(face, FACE_OF[doing] || 'happy', 0, 0, blink);
  else if (mood) drawEyes(face, mood, 0, 0, blink);
  else if (resting) face.drawImage(drawings, 0, -64 * 2);
  else drawScene(face, RACCOON);
}
setInterval(() => { if (!document.hidden) drawFace() }, 100);

// The robot seen from the front while it does each move: how much it leans, how much lower it is, right leg (knee x y,
// paw x y, from the middle of its belly), left leg, eyes (0 open, 1 closed, 2 happy, 3 angry), signs around it.
const LEG = [17, -6, 20, 7];
const POSES = {
  dance: [-11, -1, [19, -15, 23, -23], LEG, 2, 'M5 17a2.5 2 0 1 0 5 0a2.5 2 0 1 0-5 0M10 17V6l6-2'],
  wave: [0, 0, [19, -12, 23, -24], LEG, 2, 'M60 5q4 5 1 10M49 3q-2 4 0 8'],
  box: [0, 0, [18, -3, 17, -15], [18, -3, 21, -11], 3, '', 'M49 18h.1M11 22h.1'],
  race: [6, 1, [16, -7, 24, 6], [15, -3, 24, 6], 3, 'M9 11H1M7 19H-3M9 27H3'],
  wag: [-7, 2, LEG, LEG, 2, 'M7 28q-5-5 0-11M57 28q5-5 0-11M2 26q-3-4 0-7M62 26q3-4 0-7'],
  spin: [0, -4, [15, -5, 17, 5], [15, -5, 17, 5], 0, 'M13 31c-16 5-4 12 19 12s35-7 19-12M51 31l1 6M51 31l6 0'],
  bow: [0, 7, [18, -1, 23, 0], [18, -1, 23, 0], 1, 'M27 3l5 5 5-5'],
  pushup: [0, 5, [21, -5, 25, 2], [21, -5, 25, 2], 3, 'M61 5v22M58 8l3-3 3 3M58 24l3 3 3-3'],
  stretch: [0, 6, [20, 0, 30, 1], [20, 0, 30, 1], 1, 'M14 16H4M7 13l-3 3 3 3M50 16h10M57 13l3 3-3 3'],
  shake: [9, 0, LEG, LEG, 3, 'M7 9l-4 4 4 4-4 4 4 4M57 9l4 4-4 4 4 4-4 4'],
  cute: [-7, 0, LEG, LEG, 2, 'M54 17l-5-5c-3-4 3-8 5-3c2-5 8-1 5 3z'],
  shrug: [0, 0, [18, -5, 25, -11], [18, -5, 25, -11], 0, 'M52 6a4 4 0 1 1 5 4q-2 1-2 3M55 17h.1'],
  swim: [0, -3, [20, -8, 28, -4], [20, -8, 28, -4], 0, 'M4 40q4-5 8 0t8 0 8 0 8 0 8 0 8 0 8 0'],
  worm: [0, 7, [20, 0, 28, 0], [20, 0, 28, 0], 2, 'M4 11q4-6 8 0t8 0M44 11q4-6 8 0t8 0'],
  crab: [0, 4, [21, -14, 24, 3], [21, -14, 24, 3], 0, 'M10 6H2M5 3L2 6l3 3M54 6h8M59 3l3 3-3 3'],
  point: [0, 0, [19, -9, 31, -10], LEG, 0, 'M59 14l4-3M60 32l3 3'],
  square: [0, 0, LEG, LEG, 0, 'M50 3h11v11H50zM50 3l-3 3M50 3l3 3'],
  sleep: [0, 7, [19, 0, 27, 0], [19, 0, 27, 0], 1, 'M48 12h7l-7 8h7M57 2h5l-5 6h5'],
  level: [0, -2, [17, -6, 20, 3], [17, -6, 20, 10], 0, 'M4 47L60 35'],
  something: [5, 0, [19, -12, 23, -24], LEG, 2, 'M5 9a4 4 0 1 1 5 4q-2 1-2 3M8 20h.1'],
  demo: [-6, -1, [19, -15, 23, -23], [19, -15, 23, -23], 2, 'M4 34h6M7 31v6M56 32h6M59 29v6'],
};
function drawPose([lean, low, right, left, look, signs, dots]) {
  const leg = ([a, b, c, d], s) => `M${s * 9} -3L${s * a} ${b}L${s * c} ${d}`;
  const eye = ['M-4 -15v3M4 -15v3', 'M-6 -13h4M2 -13h4', 'M-6 -12l2-2 2 2M2 -12l2-2 2 2', 'M-6 -15l4 2M6 -15l-4 2'][look];
  return `<svg viewBox="0 0 64 46"><g transform="translate(32 ${34 + low})rotate(${lean})">` +
    `<path stroke-width="4" d="${leg(right, 1)}${leg(left, -1)}"/>` +
    `<path fill="currentColor" d="M-10 0V-17L-7-24H7L10-17V0z"/><path stroke="#fff" stroke-width="2.2" d="${eye}"/></g>` +
    `<path d="${signs}"/>${dots ? `<path stroke-width="10" d="${dots}"/>` : ''}</svg>`;
}
for (const button of document.querySelectorAll('.grid button')) {
  const [kind, name] = button.dataset.command.split(' ');
  if (!button.children.length) button.innerHTML = `<span>${button.textContent}</span>`;
  if (kind == 'p') button.insertAdjacentHTML('afterbegin', drawPose(POSES[name]));
  else {
    const screen = document.createElement('canvas'), g = screen.getContext('2d');
    screen.width = 128;
    screen.height = 64;
    button.prepend(screen);
    if (name != 'normal') drawEyes(g, name);
    else drawings.addEventListener('load', () => g.drawImage(drawings, 0, 0));
  }
}
drawings.addEventListener('load', () => $('pinBody').querySelector('canvas').getContext('2d').drawImage(drawings, 0, 0));

$('keys').innerHTML = [1, 2, 3, 4, 5, 6, 7, 8, 9, 'Clear', 0].map(key => `<button>${key}</button>`).join('') +
  '<button id="pinEnter">Enter</button>';

const texts = [...document.querySelectorAll('button,h2,b,a,p,span')]
  .filter(element => ITALIAN[element.textContent] && !element.children.length)
  .map(element => [element, element.textContent]);
let language = 0;  // 0 Italian, 1 English, as on the robot
const tr = (italian, english) => language ? english : italian;

function setLanguage(value) {
  language = value == '1' ? 1 : 0;
  texts.forEach(([element, english]) => element.textContent = tr(ITALIAN[english], english));
  root.lang = tr('it', 'en');
  $('across').setAttribute('aria-label', tr('di lato', 'aside'));
  markChoice('language', language);
  showPinState();
}

// ---- PIN ----
let hasPin = 0, sentKey = '', triedSavedPin = 0, pinAsked = 0, robotNumber = '';
let newPin = null, notSaved = 0;  // PIN sent to the robot ('' = none), waiting for its answer
const savedPin = () => (document.cookie.match(/(?:^|; )pin=(\d{4})(?:;|$)/) || [])[1] || '';
const keepPin = pin => document.cookie = `pin=${pin};path=/;max-age=${pin ? 31536000 : 0};SameSite=Lax`;

function showPinState() {
  const typed = $('newPin').value;
  $('newPin').placeholder = hasPin ? tr('PIN attivo', 'PIN is on') : tr('4 numeri', '4 digits');
  $('savePin').textContent =
    notSaved ? tr('Non salvato', 'Not saved') :
    hasPin && !typed ? tr('Togli il PIN', 'Remove PIN') : tr('Salva', 'Save');
}

// The phone remembers the new PIN only after the robot has stored it.
function endSaving(stored) {
  if (newPin === null) return;
  if (stored) {
    keepPin(newPin);
    hasPin = newPin ? 1 : 0;
    $('newPin').value = '';
    $('newPin').blur();
  }
  notSaved = !stored;
  newPin = null;
  showPinState();
}

// SHA-256. The one of the browser does not work on pages without https, like this one.
function sha256(text) {
  const bytes = [...new TextEncoder().encode(text)], bits = bytes.length * 8, K = [], H = [];
  const turn = (x, n) => x >>> n | x << 32 - n, decimals = x => (x - Math.floor(x)) * 2 ** 32 | 0;
  for (let n = 2; K.length < 64; n++) {
    let prime = true;
    for (let d = 2; d * d <= n; d++) prime = prime && n % d > 0;
    if (!prime) continue;
    if (H.length < 8) H.push(decimals(Math.sqrt(n)));
    K.push(decimals(Math.cbrt(n)));
  }
  bytes.push(128);
  while (bytes.length % 64 != 56) bytes.push(0);
  for (let i = 7; i >= 0; i--) bytes.push(Math.floor(bits / 2 ** (8 * i)) & 255);
  for (let at = 0; at < bytes.length; at += 64) {
    const w = [];
    let [a, b, c, d, e, f, g, h] = H;
    for (let i = 0; i < 64; i++) {
      const j = at + 4 * i, x = w[i - 15], y = w[i - 2];
      w[i] = i < 16 ? bytes[j] << 24 | bytes[j + 1] << 16 | bytes[j + 2] << 8 | bytes[j + 3] :
        w[i - 16] + (turn(x, 7) ^ turn(x, 18) ^ x >>> 3) + w[i - 7] + (turn(y, 17) ^ turn(y, 19) ^ y >>> 10) | 0;
      const t = h + (turn(e, 6) ^ turn(e, 11) ^ turn(e, 25)) + (e & f ^ ~e & g) + K[i] + w[i] | 0;
      const u = (turn(a, 2) ^ turn(a, 13) ^ turn(a, 22)) + (a & b ^ a & c ^ b & c) | 0;
      [a, b, c, d, e, f, g, h] = [t + u | 0, a, b, c, d + t | 0, e, f, g];
    }
    [a, b, c, d, e, f, g, h].forEach((value, i) => H[i] = H[i] + value | 0);
  }
  return H.map(value => (value >>> 0).toString(16).padStart(8, '0')).join('');
}

// Answers of the robot: #0 open, #1 PIN needed, #2 wrong, #3 too many errors, #4 new PIN stored, #5 not stored,
// #6 and #7 the same for the password of its Wi-Fi. After 1, 2, 3 there is the number for the main password.
function onPinReply(code, number) {
  if (code > '5') return showOwnWifi(code == '6');
  if (number) robotNumber = number;
  endSaving(code == '4');
  if (code > '3') return;
  pinAsked = code != '0';
  if (code == '0') {
    $('pinScreen').hidden = true;
    $('pinInput').value = '';
    if (/^\d{4}$/.test(sentKey)) keepPin(sentKey);
    return;
  }
  if (code == '1' && !$('pinScreen').hidden) return;
  if (code == '1' && !triedSavedPin && savedPin()) {
    triedSavedPin = 1;
    sentKey = savedPin();
    send('n ' + sentKey);
    return;
  }
  releaseStick();
  $('pinScreen').hidden = false;
  if (code != '1' && $('pinInput').inputMode == 'none') $('pinInput').value = '';
  $('pinError').textContent =
    code == '2' ? tr('Sbagliato, riprova', 'Wrong, try again') :
    code == '3' ? tr('Troppi errori: aspetta un minuto', 'Too many errors: wait one minute') : '';
}

$('newPin').oninput = () => {
  notSaved = 0;
  showPinState();
};
$('savePin').onclick = () => {
  const typed = $('newPin').value;
  if (newPin !== null || (typed ? !/^\d{4}$/.test(typed) : !hasPin)) return;  // one at a time
  newPin = typed;
  if (!send('w ' + (typed || '-'))) endSaving(false);
};
$('pinEnter').onclick = () => {
  sentKey = $('pinInput').value;
  if (sentKey) send('n ' + (/^\d{4}$/.test(sentKey) ? sentKey : '=' + sha256(robotNumber + ':' + sentKey)));
};
function showOwnWifi(stored) {
  $('ownWifiText').textContent = stored ?
    tr('Fatto. Leggila adesso sullo schermo del robot: vale dalla prossima accensione.',
      'Done. Read it now on the screen of the robot: it counts from the next power-on.') :
    tr('Non salvata, riprova.', 'Not saved, try again.');
}
$('pinInput').onkeydown = event => {
  if (event.key == 'Enter') $('pinEnter').onclick();
};
// Our keys: with the fourth digit the PIN goes by itself.
$('keys').onclick = event => {
  const key = event.target.textContent, input = $('pinInput');
  if (event.target.id || !event.target.matches('button')) return;
  $('pinError').textContent = '';
  input.value = /\d/.test(key) ? input.value + key : '';
  if (input.value.length == 4) $('pinEnter').onclick();
};
$('pinForgot').onclick = event => {
  event.preventDefault();
  $('pinInput').inputMode = 'text';
  $('pinInput').blur();
  $('pinInput').focus();
};

// ---- Connection ----
let socket, lastNews = 0;
let mapNews = null;  // the last news, for the map, which arrives after them
let stops = '';  // STOPs that the robot has counted; '' = no news from this connection yet

function connect() {
  socket = new WebSocket('ws://' + location.hostname + ':81/');
  socket.onopen = () => {
    lastNews = Date.now();
    stops = '';
    triedSavedPin = pinAsked = stopAt = 0;
    stopLost = false;
    showNotice();
  };
  socket.onmessage = event => {
    lastNews = Date.now();
    if (event.data[0] == '#') return onPinReply(event.data[1], event.data.slice(3));
    showNews(event.data.split('|'));
  };
  socket.onclose = () => {
    showDisconnected();
    setTimeout(connect, 700);
  };
}

const connected = () => socket && socket.readyState == 1;
const live = () => connected() && stops !== '';

// False if it could not be sent. On a slow network the stick skips messages, STOP and release never.
function send(message) {
  if (!connected() || (socket.bufferedAmount >= 200 && !'sr'.includes(message[0]))) return false;
  socket.send(message);
  return true;
}

// The line the robot sends once a second.
function showNews(news) {
  const [command, dbm, robotGait, light, percent, volts, lowPower, theme, robotLanguage, robotHasPin, robotStops] = news;
  const [robotTail, life, pan, , roof, front, grip, legs] = news.slice(17);  // after the six of the map
  const stopped = stops !== '' && stops !== robotStops;
  stops = robotStops;
  // The robot asks for the PIN before sending any news: news without the question means that it is not needed.
  if (!pinAsked || robotHasPin == '0') $('pinScreen').hidden = true;
  if (robotLanguage != language) setLanguage(robotLanguage);
  if (robotHasPin != hasPin) {
    hasPin = +robotHasPin;
    showPinState();
  }
  const measured = volts > 3;  // otherwise the percentage is an estimate
  flat = percent >= 0 && (measured ? volts < 7 : percent < 10);
  $('battery').hidden = percent < 0;
  $('battery').textContent = tr('Batteria ', 'Battery ') + (measured ? '' : '~') + percent + '%';
  $('battery').className = flat ? 'empty' : (measured ? volts < 7.4 : percent < 25) ? 'low' : '';
  body.classList.toggle('slow', measured && volts < 7);  // the robot takes only slow steps
  gait = robotGait;
  resting = lowPower == '1';
  markChoice('gait', measured && volts < 7 ? 0 : roof == '1' && gait == 2 ? 1 : gait);  // with the camera it does not run
  markChoice('light', light);
  markChoice('tail', tail = robotTail);
  markChoice('life', life);
  markChoice('camera', roof);
  markChoice('legs', legs);
  $('frontSet').hidden = !(front >= 0);  // only with the sensor
  markChoice('front', front > 0 ? 1 : 0);
  obstacle = front == 2;
  $('camera').hidden = roof != '1';
  const gripper = grip > 0;
  $('gripper').hidden = !gripper;
  markChoice('gripper', gripper ? 1 : 0);
  // With the camera it would tip over, or stay down; with the gripper it would push it into the floor.
  for (const move of ['wave', 'box']) buttonOf(move).hidden = roof == '1';
  for (const move of ['bow', 'pushup', 'shake', 'dance', 'level']) buttonOf(move).hidden = gripper;
  buttonOf('worm').hidden = roof == '1' || gripper;
  if (Date.now() - panTouched > 1500) $('pan').value = -pan;
  setTheme(theme);
  // It does not walk although the stick is pushed: STOP from another phone, or a fall. Only a new touch counts.
  if (pushedAt && command != 'drive' && Date.now() - pushedAt > 1200) releaseStick();
  if (stopped) onStopped();
  showCommand(command, news);
  // Between robot and router; 0 = the robot is only on its own network.
  $('signal').textContent = 'Wi-Fi' + (
    dbm == 0 ? '' :
    dbm > -60 ? tr(' forte', ' strong') :
    dbm > -72 ? tr(' medio', ' fair') : tr(' debole', ' weak'));
  mapNews = news;
  if (window.showMap) showMap(news);  // last: the rest must work without it
}

function showDisconnected() {
  dropStick();  // when the connection is back, only a new touch moves the robot
  endSaving(false);
  stops = asked = said = '';
  fallen = false;
  showCommand('');
  $('signal').textContent = '';
  $('battery').hidden = true;
}

// ---- What it is doing, how much is left, whether it heard ----
let doing = '', since = 0, lasts = 0, homeFrom = 0;  // the running move: when it began, how many seconds it lasts
let asked = '', askedAt = 0, answers = 0;  // the move just ordered, until the news say that it has begun
let said = '', saidUntil = 0;              // a sentence for a few seconds
let ownStop = 0, stopAt = 0, stopLost = false;  // STOP pressed here: when; not confirmed yet; never confirmed
let tail = 0, panTouched = 0, obstacle = false;
let fallen = false, flat = false, resting = false, gait = 1, sitting = true;

function say(text, seconds) {
  said = text;
  saidUntil = Date.now() + seconds * 1000;
}

const buttonOf = move => document.querySelector(`[data-command="p ${move}"]`);
const mark = (move, name) => {
  document.querySelectorAll('.' + name).forEach(button => button.classList.remove(name));
  if (move && buttonOf(move)) buttonOf(move).classList.add(name);
};

function showCommand(command, news) {
  if (command != doing) {
    since = command && command == asked ? askedAt : Date.now();
    lasts = command in SECONDS ? SECONDS[command] : -1;
    if (sitting && lasts > 5) lasts += 1.7;  // it stands up first
    if (command) mood = said = '';
    if (doing || command) sitting = /down|sleep/.test(command || doing);
    doing = command;
    mark(command, 'now');
  }
  if (asked && command && (command == asked || asked == 'something')) asked = '';  // “something” begins with its own name
  // Two answers and it does something else: it has not heard, or it could not.
  if (asked && news && ++answers > 1 && Date.now() - askedAt > 1500) {
    say(tr('Non \u00e8 partito, premi ancora', 'It did not start, press again'), 4);
    asked = '';
  }
  mark(asked, 'sent');
  if (news && command == 'home') {
    const road = Math.hypot(news[11], news[12]) / 100;
    if (!homeFrom) homeFrom = road;
    lasts = road;
  } else homeFrom = 0;
  showStatus();
}

function showStatus() {
  if (Date.now() > saidUntil) said = '';
  $('statusText').textContent =
    !connected() ? tr('Robot non collegato', 'Robot not connected') :
    stopLost ? tr('STOP non confermato', 'STOP not confirmed') :
    fallen ? tr('Sono caduto', 'I fell') :
    stopAt ? tr('Mando lo STOP...', 'Sending STOP...') :
    obstacle && doing ? tr('Ho qualcosa davanti', 'Something is in front of me') :
    doing ? DOING[doing] ? tr(...DOING[doing]) : buttonOf(doing) ? buttonOf(doing).textContent : tr('faccio la mossa', 'doing the move') :
    said ? said :
    asked ? tr('Chiedo al robot...', 'Asking the robot...') :
    flat ? tr('Batteria scarica, caricala', 'Battery flat, charge it') :
    resting ? tr('A riposo', 'Resting') : tr('Collegato', 'Connected');
  const left = lasts - (Date.now() - since) / 1000, forever = lasts == 0;
  $('time').hidden = !doing || lasts < 0;
  if ($('time').hidden) return;
  const part = homeFrom ? lasts / homeFrom : forever ? 1 : Math.max(0, left / lasts);
  $('time').querySelector('b').style.clipPath = `inset(0 ${100 - 100 * Math.min(1, part)}% 0 0)`;
  $('time').querySelector('i').hidden = forever;
  $('time').querySelector('span').textContent =
    homeFrom ? tr(`ancora ${lasts.toFixed(1).replace('.', ',')} m`, `${lasts.toFixed(1)} m to go`) :
    forever ? tr('fino allo STOP', 'until you press STOP') :
    left > 90 ? tr('ancora ', '') + Math.ceil(left / 60) + ' min' + tr('', ' left') :
    left > 0 ? tr('ancora ', '') + Math.ceil(left) + ' s' + tr('', ' left') : tr('quasi finito', 'almost done');
}

function showNotice() {
  const notice =
    !connected() ? [tr('Non trovo il robot', 'I cannot find the robot'),
      tr('\u00c8 acceso? Il telefono \u00e8 sul Wi-Fi Sesame-Controller, o su quello di casa? Riprovo da solo.',
         'Is it on? Is the phone on the Wi-Fi Sesame-Controller, or on your home one? I keep trying by myself.')] :
    stopLost ? [tr('Lo STOP non \u00e8 confermato', 'STOP is not confirmed'),
      tr('Premilo ancora. Se il robot si muove, spegnilo con l\u2019interruttore.',
         'Press it again. If the robot moves, switch it off with its switch.')] :
    fallen ? [tr('Ho i motori spenti', 'My motors are off'),
      tr('Rimettimi dritto sul pavimento e togli le mani. Poi muovi la levetta o scegli una mossa.',
         'Put me upright on the floor and take your hands away. Then push the stick or choose a move.')] : null;
  $('notice').hidden = !notice;
  $('getUp').hidden = !(connected() && !stopLost && fallen && tail > 0);
  body.classList.toggle('warned', !!notice);
  body.classList.toggle('off', !connected());
  $('notice').className = connected() ? '' : 'late';  // a short gap is not worth a word
  if (notice) ['b', 'p'].forEach((tag, i) => $('notice').querySelector(tag).textContent = notice[i]);
}

// The robot has counted one more STOP: ours, or it fell, or somebody else.
async function onStopped() {
  if (stopAt || stopLost || Date.now() - ownStop < 3000) {  // two quick presses are both ours
    stopAt = 0;
    stopLost = false;
    say(tr('Fermo, motori spenti', 'Stopped, motors off'), 4);
    return;
  }
  say(tr('Fermato da un altro telefono', 'Stopped by another phone'), 5);
  checkFall();
}

async function checkFall() {
  try {
    const { sensor, tilt } = await (await fetch('/body', { cache: 'no-store' })).json();
    fallen = sensor && tilt > 40;
  } catch (e) {
    fallen = false;
  }
  if (fallen) setTimeout(checkFall, 1500);
}

setInterval(() => {
  if (stopAt && Date.now() - stopAt > 1500) {
    stopAt = 0;
    stopLost = true;
  }
  showStatus();
  showNotice();
  document.querySelectorAll('section:not(#mapPage)').forEach(section =>  // there is more below
    section.classList.toggle('more', section.scrollHeight - section.clientHeight - section.scrollTop > 14));
}, 200);

// ---- Joystick ----
const joystick = $('joystick'), knob = $('knob'), way = $('way');
let pointer = null, touchedAt = 0, pushedAt = 0, x = 0, y = 0;  // pushedAt: 0 = the stick is in the centre
let touchStops = '';  // the STOPs known when the finger went down: after another one the robot ignores this touch
let across = false;  // left and right walk sideways instead of turning
let gripX = 0, gripY = 0;  // where the thumb landed near the centre: there is its zero, no need to look for it

function moveStick(event) {
  const box = joystick.getBoundingClientRect(), radius = box.width / 2 * .68;
  let dx = (event.clientX - box.left - box.width / 2) / radius;
  let dy = (event.clientY - box.top - box.height / 2) / radius;
  if (event.type == 'pointerdown') [gripX, gripY] = Math.hypot(dx, dy) < .45 ? [dx, dy] : [0, 0];
  dx -= gripX;
  dy -= gripY;
  const length = Math.hypot(dx, dy);
  if (length > 1) {
    dx /= length;
    dy /= length;
  }
  knob.style.transform = `translate(${(dx + gripX) * radius}px,${(dy + gripY) * radius}px)`;
  x = Math.abs(dx) < .12 ? 0 : dx;
  y = Math.abs(dy) < .12 ? 0 : -dy;
  way.style.transform = `rotate(${Math.atan2(dx, -dy)}rad)`;
  way.style.opacity = x || y ? .25 + .75 * Math.min(1, length) : 0;
  if (!x && !y) pushedAt = 0;
  else if (!pushedAt) pushedAt = Date.now();
}

function dropStick() {
  pointer = null;
  x = y = pushedAt = 0;
  knob.style.transform = '';
  way.style.opacity = 0;
  clearTimeout(resting_);
  resting_ = setTimeout(() => showDriving(false), 450);  // a thumb that lifts for a moment does not bring the pages back
}

// While a thumb is on the stick there are only map, speed and STOP.
let resting_ = 0;
function showDriving(on) {
  clearTimeout(resting_);
  if (body.classList.contains('driving') == on) return;
  body.classList.toggle('driving', on);
  if (window.frameMap) frameMap();
}

// Finger lifted: the robot goes gently back to standing.
function releaseStick() {
  if (pointer === null) return;
  dropStick();
  send('r');
}

// The emergency, always on both ways: the WebSocket can have no free place, or look open when it is not any more. The
// number tells the robot that the web request is the same STOP, not a second one.
function stopRobot() {
  dropStick();
  const number = Date.now();
  asked = '';
  stopAt = ownStop = number;
  send('s ' + number);
  fetch('/cmd?stop=' + number, { keepalive: true, cache: 'no-store' }).catch(() => {});
  if (navigator.vibrate) navigator.vibrate(40);
}

joystick.onpointerdown = event => {
  if (pointer !== null || event.button || !connected() || !stops) return;  // the right button opens a menu
  pointer = event.pointerId;
  touchedAt = Date.now();
  touchStops = stops;
  joystick.setPointerCapture(pointer);
  moveStick(event);
  showDriving(true);
};
joystick.onpointermove = event => {
  if (event.pointerId !== pointer) return;
  if (event.clientY >= $('stop').getBoundingClientRect().top) stopRobot();  // the thumb has slid down onto STOP
  else moveStick(event);
};
joystick.onpointerup = joystick.onpointercancel = joystick.onlostpointercapture = event => {
  if (event.pointerId === pointer) releaseStick();
};
// On the touch, as for the speed: the other thumb can be on the stick.
$('across').onpointerdown = $('across').onclick = event => {
  if (event.type == 'click' && event.detail) return;
  across = !across;
  body.classList.toggle('across', across);
  $('across').setAttribute('aria-pressed', across);
  if (navigator.vibrate) navigator.vibrate(8);
};
setInterval(() => {
  if (pointer === null) return;
  const turn = across ? 0 : x, aside = across && x ? ' ' + x.toFixed(2) : '';
  send(`g ${turn.toFixed(2)} ${y.toFixed(2)} ${touchStops}${aside}`);
}, 120);
// No news for too long: close, and connect() starts again. In low power the news comes every 5 s, so the short limit
// counts from the touch.
setInterval(() => {
  const silent = Date.now() - (pointer !== null ? Math.max(lastNews, touchedAt) : lastNews);
  if (lastNews && silent > (pointer !== null ? 3000 : 13000)) {
    showDisconnected();
    lastNews = 0;
    socket.close();
  }
}, 500);

// ---- Buttons ----
const markChoice = (name, value) =>
  document.querySelectorAll(`[data-${name}]`).forEach(button => {
    button.className = button.dataset[name] == value ? 'on' : '';
    button.setAttribute('aria-pressed', button.dataset[name] == value);
  });
const setTheme = value => {
  markChoice('theme', value);
  root.classList.toggle('boxer', value == '1');
};

// On the touch, not on the click: a second finger gives no click while the first one is on the stick. The click counts
// only from the keyboard (detail 0), or one touch would be two STOPs.
for (const id of ['stop', 'pinStop']) {
  // While another finger scrolls a list the browser gives no pointerdown, only touchstart.
  $(id).addEventListener('touchstart', stopRobot, { passive: true });
  $(id).onpointerdown = event => { if (event.pointerType != 'touch') stopRobot() };
  $(id).onclick = event => { if (!event.detail) stopRobot() };
}
// First letter of the message for each choice.
for (const [name, letter] of [['light', 'l'], ['theme', 't'], ['language', 'i'], ['tail', 'u'], ['life', 'j'], ['camera', 'o'], ['front', 'D'], ['gripper', 'G'], ['legs', 'L']])
  document.querySelectorAll(`[data-${name}]`).forEach(button => button.onclick = () => {
    const value = button.dataset[name];
    send(letter + ' ' + value);
    name == 'theme' ? setTheme(value) : name == 'language' ? setLanguage(value) : markChoice(name, value);
  });
// The speed changes on the touch too, also while the other thumb drives, and by sliding along the lever.
$('speed').onpointerdown = $('speed').onpointermove = $('speed').onclick = event => {
  if (event.type == 'click' ? event.detail : !event.buttons) return;
  const at = event.detail || event.type != 'click' ? document.elementFromPoint(event.clientX, event.clientY) : event.target;
  const value = at && at.dataset.gait;
  if (!value || (value == gait && event.type != 'pointerdown')) return;
  gait = value;
  send('m ' + value);
  markChoice('gait', value);
  if (navigator.vibrate) navigator.vibrate(8);
};
document.querySelectorAll('[data-command]').forEach(button => button.onclick = () => {
  const command = button.dataset.command, name = command.slice(2);
  if (command[0] == 'f') mood = name == 'normal' ? '' : name;
  if (!'pz'.includes(command[0])) send(command);
  else if (stops && send(command + ' ' + stops) && name) {
    [asked, askedAt, answers] = [name, Date.now(), 0];
    mark(name, 'sent');
    showStatus();
  }
});

// The camera: at most ten orders a second under the finger, and always the last one.
let panTimer = 0;
$('pan').oninput = () => {
  panTouched = Date.now();
  panTimer = panTimer || setTimeout(() => {
    panTimer = 0;
    send('v ' + -$('pan').value);
  }, 100);
};
// The four pages: a touch on the name, or a swipe.
const pages = $('pages'), tabs = [...document.querySelectorAll('nav button')];
let page = 0;
function showPage(value) {
  page = body.dataset.page = value;
  tabs.forEach((tab, i) => {
    tab.className = i == page ? 'on' : '';
    tab.setAttribute('aria-pressed', i == page);
  });
}
tabs.forEach((tab, i) => tab.onclick = () => {
  showPage(i);
  pages.scrollTo({ left: i * pages.clientWidth, behavior: calm.matches ? 'auto' : 'smooth' });
});
pages.onscroll = () => {
  const at = pages.scrollLeft / pages.clientWidth;
  if (Math.abs(at - Math.round(at)) < .05 && Math.round(at) != page) showPage(Math.round(at));
};
showPage(0);

// Stick on the left or on the right: it is of the hand that holds this phone, the robot does not know it.
function setHand(value) {
  try { localStorage.hand = value } catch (e) {}  // a phone can refuse to remember
  markChoice('hand', value);
  root.classList.toggle('left', value == '1');
  if (window.frameMap) frameMap();
}
document.querySelectorAll('[data-hand]').forEach(button => button.onclick = () => setHand(button.dataset.hand));
let hand = '0';
try { hand = localStorage.hand || '0' } catch (e) {}
setHand(hand);

// With the keyboard open on an iPhone the page is as high as what is left, so that STOP stays above the keys.
const view = window.visualViewport;
const fit = () => {
  const keyboard = innerHeight - view.height > 120;
  body.classList.toggle('typing', keyboard);
  body.style.height = keyboard ? view.height + 'px' : '';
  body.style.top = keyboard ? view.offsetTop + 'px' : '';
};
if (view) view.onresize = view.onscroll = fit;
// Turning the phone moves the stick away from under the thumb.
matchMedia('(orientation: landscape)').onchange = releaseStick;
addEventListener('resize', () => pages.scrollLeft = page * pages.clientWidth);

// The page goes away under the finger: the lift would never arrive.
const leavePage = () => { if (pointer !== null) stopRobot() };
document.onvisibilitychange = () => { if (document.hidden) leavePage() };
window.onpagehide = window.onblur = leavePage;
document.addEventListener('gesturestart', event => event.preventDefault());

setLanguage(navigator.language.startsWith('it') ? 0 : 1);
$('statusText').textContent = tr('Mi collego...', 'Connecting...');
connect();
</script>
<script src="/map.js"></script>
</body>
</html>
)HTML";
