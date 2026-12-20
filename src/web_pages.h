// web_pages.h - the settings website, as one page.
//
// All four tabs (Home, Display, Spotify, Wi-Fi) are in this one page, so
// switching tabs happens instantly in the browser - nothing is downloaded.
// The page gets everything it shows from /status (a small bit of data the
// display sends back), and sends changes with small background requests.
//
// Colors are neutral (near-black, greys, white) to match the panel.

#pragma once

const char APP_PAGE[] = R"html(<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Album Art</title>
<style>
  :root {
    --page:  #0b0b0c;   /* background */
    --card:  #161617;
    --field: #1f1f21;   /* text boxes */
    --line:  rgba(255, 255, 255, 0.08);
    --text:  #f4f4f2;
    --muted: #8b8b90;
  }
  * { box-sizing: border-box; }
  [hidden] { display: none !important; }
  body { margin: 0; background: var(--page); color: var(--text);
         font: 15px/1.45 -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif;
         -webkit-font-smoothing: antialiased; }
  main { max-width: 460px; margin: 0 auto; padding: 22px 16px 48px; }

  header { display: flex; align-items: center; gap: 10px; margin: 4px 4px 18px; }
  .logo  { width: 26px; height: 26px; border-radius: 7px;
           background: linear-gradient(135deg, #f4f4f2, #6d6d72); }
  h1     { font-size: 19px; font-weight: 650; margin: 0; letter-spacing: -0.01em; }

  nav    { display: flex; gap: 4px; padding: 4px; margin-bottom: 18px;
           background: var(--card); border: 1px solid var(--line); border-radius: 14px; }
  nav a  { flex: 1; text-align: center; padding: 9px 0; border-radius: 10px;
           color: var(--muted); text-decoration: none; font-size: 14px; font-weight: 560;
           -webkit-tap-highlight-color: transparent; }
  nav a.here { background: #2a2a2d; color: var(--text); }

  .card    { background: var(--card); border: 1px solid var(--line);
             border-radius: 18px; padding: 18px; margin-bottom: 14px; }
  .card h2 { margin: 0 0 12px; font-size: 12px; font-weight: 600; color: var(--muted);
             text-transform: uppercase; letter-spacing: 0.08em; }

  /* "Name ........ value" lines */
  .row       { display: flex; justify-content: space-between; align-items: center;
               gap: 12px; padding: 11px 0; }
  .row + .row { border-top: 1px solid var(--line); }
  .row > span:first-child { color: var(--muted); }
  .row > span:last-child  { text-align: right; }

  /* Small status labels with a dot: solid = good, hollow = not yet */
  .pill      { display: inline-flex; align-items: center; gap: 7px; font-size: 13px;
               font-weight: 600; padding: 4px 11px; border-radius: 99px; background: #262628; }
  .pill::before { content: ""; width: 7px; height: 7px; border-radius: 50%; background: var(--text); }
  .pill.off  { color: var(--muted); }
  .pill.off::before { background: none; border: 1.5px solid var(--muted); width: 4px; height: 4px; }

  label  { display: block; margin: 14px 0 6px; font-size: 13px; color: var(--muted); }
  input:not([type=range]):not([type=radio]) {
           width: 100%; padding: 12px 14px; font-size: 16px; color: var(--text);
           background: var(--field); border: 1px solid var(--line); border-radius: 12px; outline: none; }
  input:focus { border-color: #77777c; }

  .btn   { display: block; width: 100%; margin-top: 18px; padding: 14px; border: 0;
           border-radius: 14px; font: inherit; font-size: 16px; line-height: 20px; font-weight: 650;
           text-align: center; text-decoration: none; cursor: pointer;
           background: var(--text); color: #0b0b0c; }
  .btn.quiet { background: #262628; color: var(--text); }
  .buttons   { display: flex; gap: 10px; margin-top: 18px; }
  .buttons > * { flex: 1; margin: 0; }

  .hint  { margin: 10px 0 0; font-size: 13px; color: var(--muted); }
  .done  { margin: 12px 0 0; font-size: 13px; text-align: center; color: var(--muted); }
  code   { font: 12.5px ui-monospace, Menlo, monospace; color: var(--text); word-break: break-all; }
  a      { color: var(--text); }
  .footer { text-align: center; font-size: 12px; color: var(--muted); margin-top: 22px; }

  /* Now playing */
  .now     { display: flex; gap: 16px; align-items: center; }
  .cover   { width: 84px; height: 84px; flex: none; border-radius: 12px;
             background: #262628 center/cover; image-rendering: pixelated; }
  .oneline { white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }

  /* Display tab */
  .seg       { display: flex; padding: 4px; margin-bottom: 14px; background: var(--field);
               border: 1px solid var(--line); border-radius: 12px; }
  .seg label { flex: 1; margin: 0; }
  .seg input { display: none; }
  .seg span  { display: block; text-align: center; padding: 8px; border-radius: 9px;
               font-size: 14px; color: var(--muted); cursor: pointer; }
  .seg input:checked + span { background: #333336; color: var(--text); }
  .picture   { display: block; width: 100%; max-width: 256px; aspect-ratio: 1; margin: 0 auto;
               border-radius: 10px; image-rendering: pixelated; background: #262628 center/cover; }
  .slider    { margin-top: 14px; }
  .slider div { display: flex; justify-content: space-between; font-size: 14px; }
  .slider b  { font-weight: 600; font-variant-numeric: tabular-nums; }
  input[type=range] { width: 100%; margin: 8px 0 0; accent-color: var(--text); }
</style>
</head>
<body>
<main>
  <header><div class="logo"></div><h1>Album Art</h1></header>
  <nav>
    <a href="#home"    data-tab="home">Home</a>
    <a href="#display" data-tab="display">Display</a>
    <a href="#spotify" data-tab="spotify">Spotify</a>
    <a href="#wifi"    data-tab="wifi">Wi-Fi</a>
  </nav>

  <!-- ================================ Home ================================ -->
  <section id="home">
    <div class="card" id="welcome" hidden>
      <h2>Welcome</h2>
      <p style="margin:0">Start by connecting the display to your Wi-Fi.</p>
      <a class="btn" href="#wifi">Set up Wi-Fi</a>
    </div>

    <div class="card now">
      <div class="cover" id="cover"></div>
      <div style="min-width:0">
        <div class="hint" id="playState" style="margin:0 0 2px">Loading...</div>
        <div class="oneline" id="track" style="font-size:17px; font-weight:650"></div>
        <div class="oneline" id="artist" style="color:var(--muted)"></div>
      </div>
    </div>

    <div class="card">
      <h2>Status</h2>
      <div class="row"><span>Panel</span><span id="screen"></span></div>
      <div class="row"><span>Spotify</span><span id="spotifyPill"></span></div>
      <div class="row"><span>Wi-Fi</span><span id="wifiPill"></span></div>
      <div class="row"><span>Brightness</span><span id="brightnessNow"></span></div>
      <div class="row"><span>Running for</span><span id="uptime"></span></div>
    </div>
    <div class="footer" id="address"></div>
  </section>

  <!-- =============================== Display ============================== -->
  <section id="display" hidden>
    <div class="card">
      <h2>Preview</h2>
      <div class="seg">
        <label><input type="radio" name="show" value="pattern" checked><span>Test pattern</span></label>
        <label><input type="radio" name="show" value="cover"><span>Album cover</span></label>
      </div>
      <canvas id="pattern" class="picture" width="64" height="64"></canvas>
      <div id="coverPicture" class="picture" hidden></div>
      <p class="hint">While this tab is open the panel shows the same picture. Compare
        them and adjust until they match. Leave without saving to undo.</p>
    </div>

    <div class="card">
      <h2>White balance</h2>
      <div class="slider"><div><span>Red</span><b id="redValue"></b></div>
        <input type="range" id="red" min="0.3" max="1" step="0.01"></div>
      <div class="slider"><div><span>Green</span><b id="greenValue"></b></div>
        <input type="range" id="green" min="0.3" max="1" step="0.01"></div>
      <div class="slider"><div><span>Blue</span><b id="blueValue"></b></div>
        <input type="range" id="blue" min="0.3" max="1" step="0.01"></div>
      <p class="hint">Whites look tinted? Lower the color they lean towards.
        (A brown diffuser makes things look warm: lower red a little.)</p>
    </div>

    <div class="card">
      <h2>Light</h2>
      <div class="slider"><div><span>Contrast (gamma)</span><b id="gammaValue"></b></div>
        <input type="range" id="gamma" min="1" max="3" step="0.05"></div>
      <div class="slider"><div><span>Brightness</span><b id="brightnessValue"></b></div>
        <input type="range" id="brightness" min="20" max="255" step="1"></div>
      <p class="hint">Dark areas lost? Lower contrast. Washed out? Raise it. The
        "very dark greys" band in the test pattern should show separate steps.</p>
    </div>

    <div class="buttons">
      <button class="btn" onclick="saveColors()">Save</button>
      <button class="btn quiet" onclick="resetColors()">Defaults</button>
    </div>
    <p class="done" id="colorsDone"></p>
  </section>

  <!-- =============================== Spotify ============================== -->
  <section id="spotify" hidden>
    <div class="card" id="loginCard" hidden>
      <h2 id="loginHeading">Spotify</h2>
      <p style="margin:0" id="loginMessage">Connecting to Spotify...</p>
    </div>

    <div class="card">
      <h2>Account</h2>
      <div class="row"><span>Status</span><span id="accountPill"></span></div>
      <p class="hint" id="needsWifi" hidden>Logging in needs the internet, so set up
        Wi-Fi first. Then open <b>http://albumart.local</b> to log in.</p>
      <p class="hint" id="needsApp" hidden>First enter your app's Client ID and Client
        Secret below and press Save.</p>
      <a class="btn" id="loginButton" hidden>Log in with Spotify</a>
      <div class="buttons" id="accountButtons" hidden>
        <a class="btn quiet" id="switchButton">Switch account</a>
        <button class="btn quiet" onclick="disconnectSpotify()">Disconnect</button>
      </div>
    </div>

    <form class="card" id="spotifyForm">
      <h2>Spotify app</h2>
      <p class="hint" style="margin-top:0">From your app at developer.spotify.com.
        Its Redirect URI must be exactly:</p>
      <p><code id="redirectUri"></code></p>
      <label>Client ID</label>
      <input name="clientId" id="clientId" autocomplete="off">
      <label>Client Secret</label>
      <input name="clientSecret" id="clientSecret" type="password" autocomplete="off">
      <button class="btn quiet" type="submit">Save</button>
      <p class="done" id="spotifyDone"></p>
    </form>
  </section>

  <!-- ================================ Wi-Fi =============================== -->
  <section id="wifi" hidden>
    <div class="card">
      <h2>Current network</h2>
      <div class="row"><span>Status</span><span id="networkPill"></span></div>
    </div>

    <form class="card" id="wifiForm">
      <h2>Change network</h2>
      <label>Network name</label>
      <input name="wifiName" id="wifiName" list="networks" required autocomplete="off">
      <datalist id="networks"></datalist>
      <label>Password</label>
      <input name="wifiPassword" id="wifiPassword" type="password">
      <p class="hint">Must be a 2.4 GHz network. The display restarts to join it.</p>
      <button class="btn" type="submit">Save and restart</button>
      <p class="done" id="wifiDone"></p>
    </form>
  </section>
</main>

<script>
  // A shortcut: $('track') finds the element with id="track".
  const $ = (id) => document.getElementById(id);

  // Everything the display told us last time (see sendStatus() in setup_page.cpp).
  let state = null;

  // ---------------------------------------------------------------------------
  // Talking to the display
  // ---------------------------------------------------------------------------

  async function loadState() {
    try { state = await (await fetch('/status')).json(); } catch (e) { return; }
    showHome();
    showSpotifyAccount();
    pill($('networkPill'), state.hotspot ? 'Not connected' : state.wifiName, !state.hotspot);
  }

  // Send some values to the display in the background.
  function send(address, values) {
    return fetch(address, { method: 'POST', body: new URLSearchParams(values || {}) });
  }

  // ---------------------------------------------------------------------------
  // Tabs: the address ends in #home, #display, ... and we show that section.
  // ---------------------------------------------------------------------------

  const TABS = ['home', 'display', 'spotify', 'wifi'];
  let currentTab = null;

  function openTab() {
    let name = location.hash.slice(1) || 'home';
    if (name === 'login') {                       // just back from logging in to Spotify
      history.replaceState(null, '', '#spotify');
      name = 'spotify';
      checkLogin();
    }
    if (!TABS.includes(name)) name = 'home';
    if (name === currentTab) return;

    if (currentTab === 'display') stopColors();   // leaving the Display tab
    for (const tab of TABS) $(tab).hidden = (tab !== name);
    for (const link of document.querySelectorAll('nav a')) {
      link.classList.toggle('here', link.dataset.tab === name);
    }
    if (name === 'display') startColors();
    if (name === 'spotify') fillSpotifyForm();
    if (name === 'wifi')    fillWifiForm();
    currentTab = name;
    window.scrollTo(0, 0);
  }
  window.addEventListener('hashchange', openTab);

  // ---------------------------------------------------------------------------
  // Home
  // ---------------------------------------------------------------------------

  // A small status label: solid dot when `good`, hollow when not.
  function pill(element, text, good) {
    element.innerHTML = '<span class="pill' + (good ? '' : ' off') + '"></span>';
    element.firstChild.textContent = text;
  }

  // -50 dBm is great, -70 is OK, below -80 is weak.
  function signalWords(rssi) {
    if (rssi > -60) return 'Strong';
    if (rssi > -70) return 'Good';
    if (rssi > -80) return 'Fair';
    return 'Weak';
  }

  function timeWords(seconds) {
    const minutes = Math.floor(seconds / 60), hours = Math.floor(minutes / 60);
    const days = Math.floor(hours / 24);
    if (days > 0)  return days + ' d ' + (hours % 24) + ' h';
    if (hours > 0) return hours + ' h ' + (minutes % 60) + ' min';
    return minutes + ' min';
  }

  function coverStyle(url) {
    return url ? 'url("' + url.replace(/"/g, '') + '")' : '';
  }

  function showHome() {
    const s = state;
    $('welcome').hidden = !s.hotspot;

    if (!s.spotify.connected) {
      $('playState').textContent = 'Spotify';
      $('track').textContent = 'Not connected';
      $('artist').textContent = 'Connect it on the Spotify tab';
    } else if (s.track) {
      $('playState').textContent = s.playing ? 'Now playing' : 'Paused';
      $('track').textContent = s.track;
      $('artist').textContent = s.artist;
    } else {
      $('playState').textContent = 'Spotify';
      $('track').textContent = 'Nothing playing';
      $('artist').textContent = '';
    }
    $('cover').style.backgroundImage = coverStyle(s.cover);

    $('screen').textContent = s.screen;
    pill($('spotifyPill'), s.spotify.connected ? 'Connected' : 'Not connected', s.spotify.connected);
    if (s.hotspot) pill($('wifiPill'), 'Not set up', false);
    else           pill($('wifiPill'), s.wifiName + ' \u00b7 ' + signalWords(s.signal), true);
    $('brightnessNow').textContent = Math.round(s.colors.brightness * 100 / 255) + '%';
    $('uptime').textContent = timeWords(s.uptime);
    $('address').textContent = s.hotspot ? '' : 'albumart.local \u00b7 ' + s.ip;
  }

  // ---------------------------------------------------------------------------
  // Display (colors)
  // ---------------------------------------------------------------------------

  // The test pattern - same rules as calibration.cpp.
  const swatches = [[255,0,0],[255,128,0],[255,200,0],[0,200,0],
                    [0,200,200],[0,60,255],[200,0,200],[255,255,255]];
  const skin  = [[255,219,172],[224,172,105],[198,134,66],[141,85,36]];
  const greys = [[255,255,255],[192,192,192],[128,128,128],[64,64,64]];
  function patternPixel(x, y) {
    const band = Math.floor(y / 8), step = Math.floor(x / 4);
    const level = step * 17, dark = step * 4;
    switch (band) {
      case 0: return [level, level, level];
      case 1: return [level, 0, 0];
      case 2: return [0, level, 0];
      case 3: return [0, 0, level];
      case 4: return swatches[Math.floor(x / 8)];
      case 5: return skin[Math.floor(x / 16)];
      case 6: return [dark, dark, dark];
      default: return greys[Math.floor(x / 16)];
    }
  }
  const ctx = $('pattern').getContext('2d');
  for (let y = 0; y < 64; y++) {
    for (let x = 0; x < 64; x++) {
      const [r, g, b] = patternPixel(x, y);
      ctx.fillStyle = `rgb(${r},${g},${b})`;
      ctx.fillRect(x, y, 1, 1);
    }
  }

  const SLIDERS = ['red', 'green', 'blue', 'gamma', 'brightness'];
  let colorsOpen = false;

  function showingCover() {
    return document.querySelector('input[name=show]:checked').value === 'cover';
  }

  function colorValues() {
    const values = {};
    for (const id of SLIDERS) values[id] = $(id).value;
    values.show = showingCover() ? 'cover' : 'pattern';
    return values;
  }

  function showSliderValues() {
    for (const id of SLIDERS) $(id + 'Value').textContent = $(id).value;
  }

  // Only one update travels to the display at a time; if a slider moves
  // again meanwhile, send the newest values when the first one is done.
  let sending = false, sendAgain = false;
  function sendPreview() {
    if (!colorsOpen) return;
    if (sending) { sendAgain = true; return; }
    sending = true;
    send('/calibrate/preview', colorValues()).finally(() => {
      sending = false;
      if (sendAgain) { sendAgain = false; sendPreview(); }
    });
  }

  function showPicture() {
    $('pattern').hidden = showingCover();
    $('coverPicture').hidden = !showingCover();
    $('coverPicture').style.backgroundImage = coverStyle(state && state.cover);
  }

  function startColors() {
    if (state) for (const id of SLIDERS) $(id).value = state.colors[id];
    showSliderValues();
    showPicture();
    $('colorsDone').textContent = '';
    colorsOpen = true;
    sendPreview();                       // the panel shows the preview now
  }

  // Leaving the tab: the panel goes back to normal and the saved colors.
  function stopColors() {
    colorsOpen = false;
    navigator.sendBeacon('/calibrate/cancel');
  }

  function saveColors() {
    send('/calibrate/save', colorValues());
    for (const id of SLIDERS) state.colors[id] = Number($(id).value);
    $('colorsDone').textContent = 'Saved';
  }

  function resetColors() {
    for (const id of SLIDERS) $(id).value = state.defaults[id];
    showSliderValues();
    sendPreview();
  }

  for (const id of SLIDERS) {
    $(id).addEventListener('input', () => {
      showSliderValues();
      $('colorsDone').textContent = '';
      sendPreview();
    });
  }
  for (const radio of document.querySelectorAll('input[name=show]')) {
    radio.addEventListener('change', () => { showPicture(); sendPreview(); });
  }
  setInterval(sendPreview, 60 * 1000);   // keep the preview on while the tab is open
  window.addEventListener('pagehide', () => { if (colorsOpen) stopColors(); });

  // ---------------------------------------------------------------------------
  // Spotify
  // ---------------------------------------------------------------------------

  function showSpotifyAccount() {
    const s = state.spotify;
    pill($('accountPill'), s.connected ? 'Connected' : 'Not connected', s.connected);
    $('needsWifi').hidden      = !state.hotspot;
    $('needsApp').hidden       = state.hotspot || s.haveApp;
    $('loginButton').hidden    = state.hotspot || !s.haveApp || s.connected;
    $('accountButtons').hidden = state.hotspot || !s.haveApp || !s.connected;
    $('loginButton').href = s.loginLink;
    $('switchButton').href = s.loginLink;
    $('redirectUri').textContent = s.redirectUri;
  }

  // Fill in the form when the tab opens (not on every refresh, so it
  // doesn't overwrite what you're typing).
  function fillSpotifyForm() {
    if (!state) return;
    $('clientId').value = state.spotify.clientId;
    $('clientSecret').value = '';
    $('clientSecret').placeholder = state.spotify.secretSaved ? 'Saved - leave empty to keep' : '';
    $('spotifyDone').textContent = '';
  }

  $('spotifyForm').addEventListener('submit', async (event) => {
    event.preventDefault();
    await send('/spotify/save', new FormData($('spotifyForm')));
    $('spotifyDone').textContent = 'Saved';
    setTimeout(async () => { await loadState(); fillSpotifyForm(); $('spotifyDone').textContent = 'Saved'; }, 1000);
  });

  async function disconnectSpotify() {
    await send('/spotify/disconnect');
    state.spotify.connected = false;     // show it straight away...
    showSpotifyAccount();
    showHome();
    setTimeout(loadState, 1000);         // ...then check with the display
  }

  // Back from logging in: the display finishes the login (it asks Spotify,
  // which takes a moment), so check back until it's done.
  async function checkLogin() {
    $('loginCard').hidden = false;
    let result;
    try { result = await (await fetch('/spotify/result')).json(); }
    catch (e) { setTimeout(checkLogin, 1000); return; }

    if (result.state === 'working') { setTimeout(checkLogin, 700); return; }
    const worked = (result.state === 'ok');
    $('loginHeading').textContent = worked ? 'Spotify connected' : "That didn't work";
    $('loginMessage').textContent = worked
      ? "The display can now see what you're playing." : result.problem;
    loadState();
  }

  // ---------------------------------------------------------------------------
  // Wi-Fi
  // ---------------------------------------------------------------------------

  function fillWifiForm() {
    if (!state) return;
    $('wifiName').value = state.savedWifiName;
    $('wifiPassword').value = '';
    $('wifiPassword').placeholder = state.passwordSaved ? 'Saved - leave empty to keep' : '';
    $('networks').innerHTML = '';
    for (const name of state.networks) {
      const option = document.createElement('option');
      option.value = name;
      $('networks').append(option);
    }
    $('wifiDone').textContent = '';
  }

  $('wifiForm').addEventListener('submit', async (event) => {
    event.preventDefault();
    await send('/wifi/save', new FormData($('wifiForm')));
    $('wifiDone').textContent = 'Saved. The display is restarting to join ' + $('wifiName').value +
      '. In a minute, open http://albumart.local from a phone or computer on that Wi-Fi.';
  });

  // ---------------------------------------------------------------------------
  // Start
  // ---------------------------------------------------------------------------

  (async () => {
    await loadState();
    openTab();
    setInterval(loadState, 3000);        // keep Home up to date
  })();
</script>
</body>
</html>
)html";
