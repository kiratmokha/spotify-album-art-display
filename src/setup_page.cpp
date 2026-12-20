// setup_page.cpp - the settings website (Home, Display, Spotify, Wi-Fi).
//
// The web server here is "asynchronous": it answers pages by itself, at the
// same time as the main program runs (fetching covers, drawing the clock...).
// So pages open instantly, even while the display is busy.
//
// Because both run at once, there's one rule to keep things safe:
//   - The web pages only READ settings (holding the shared lock, see
//     settings.h). To CHANGE something, a page leaves a note (see "Notes for
//     the main program" below).
//   - The main program picks up the notes in handleSetupPage(), called
//     from loop(), and does the actual change.

#include <Arduino.h>
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <ArduinoJson.h>
#include "setup_page.h"
#include "settings.h"
#include "screens.h"
#include "spotify.h"
#include "calibration.h"
#include "status.h"
#include "web_pages.h"

const char* HOTSPOT_NAME = "AlbumArt";
const IPAddress HOTSPOT_IP(10, 0, 0, 1);   // short, so it fits on the panel

// If the saved Wi-Fi didn't work and nobody joins the hotspot for this long,
// restart and try the saved Wi-Fi again (maybe the router was just rebooting).
const unsigned long HOTSPOT_TIMEOUT_MS = 5 * 60 * 1000;   // 5 minutes

AsyncWebServer server(80);   // the web server, on the normal web port (80)
DNSServer dnsServer;         // in hotspot mode, answers every web address with our IP
bool hotspotMode = false;
std::vector<String> nearbyNetworks;   // Wi-Fi names found in hotspot mode, to suggest

// ---------------------------------------------------------------------------
// Notes for the main program
// ---------------------------------------------------------------------------
// Written by the web pages, carried out by handleSetupPage(). Always written
// and read while holding the shared lock.

// Wi-Fi: new network to join (then restart).
bool   wifiChangeWaiting = false;
String newWifiName;
String newWifiPassword;            // empty = keep the saved one

// Spotify app: new Client ID / Secret.
bool   spotifyAppChangeWaiting = false;
String newClientId;
String newClientSecret;            // empty = keep the saved one

// Spotify: log out.
bool   disconnectWaiting = false;

// Spotify: finish logging in with the code Spotify sent back.
bool   loginWaiting = false;
String loginCode;
String loginState;
// ...and how that went, for the "Connecting..." page to show.
String loginResult = "working";    // "working", "ok" or "failed"
String loginProblem;

// Display: color slider values.
bool  colorPreviewWaiting = false;
bool  colorSaveWaiting = false;
bool  colorCancelWaiting = false;
float newRed, newGreen, newBlue, newGamma;
int   newBrightness;
bool  newShowCover;

// ---------------------------------------------------------------------------
// The page
// ---------------------------------------------------------------------------
// The whole settings website is one page (web_pages.h). Browsers keep a copy
// of it; each time, they ask "is mine still current?" by sending back the
// version they have, and if so we answer "304: not changed" - a tiny reply
// instead of the whole page. The version changes whenever this file is
// rebuilt (it's the date and time it was compiled).
const char* PAGE_VERSION = "\"" __DATE__ " " __TIME__ "\"";

void showApp(AsyncWebServerRequest* request) {
  if (request->hasHeader("If-None-Match") && request->header("If-None-Match") == PAGE_VERSION) {
    request->send(304);   // the browser's copy is current
    return;
  }
  AsyncWebServerResponse* response =
      request->beginResponse(200, "text/html", (const uint8_t*)APP_PAGE, strlen(APP_PAGE));
  response->addHeader("ETag", PAGE_VERSION);
  response->addHeader("Cache-Control", "no-cache");   // = "keep it, but check first"
  request->send(response);
}

// A value sent with the request: from a form (POST) or the address (GET).
String valueOf(AsyncWebServerRequest* request, const char* name) {
  if (request->hasParam(name, true)) return request->getParam(name, true)->value();
  if (request->hasParam(name))       return request->getParam(name)->value();
  return "";
}

// ---------------------------------------------------------------------------
// Status: everything the page shows, in one small reply
// ---------------------------------------------------------------------------

void sendStatus(AsyncWebServerRequest* request) {
  JsonDocument status;
  status["hotspot"]  = hotspotMode;
  status["wifiName"] = WiFi.SSID();
  status["signal"]   = WiFi.RSSI();
  status["ip"]       = WiFi.localIP().toString();
  status["uptime"]   = millis() / 1000;   // seconds since the display started
  for (const String& name : nearbyNetworks) {
    status["networks"].add(name);
  }
  if (nearbyNetworks.empty()) {
    status["networks"].to<JsonArray>();   // send an empty list rather than nothing
  }

  if (hotspotMode)          status["screen"] = "Setup instructions";
  else if (isCalibrating()) status["screen"] = "Color calibration";
  else                      status["screen"] = currentStatus.screen;

  lockSharedData();
  status["playing"] = currentStatus.isPlaying;
  status["track"]   = currentStatus.trackName;
  status["artist"]  = currentStatus.artistName;
  status["cover"]   = currentStatus.albumArtUrl;

  // Never send saved passwords back to the browser - only whether one is saved.
  status["savedWifiName"] = settings.wifiName;
  status["passwordSaved"] = (settings.wifiPassword != "");

  JsonObject spotify = status["spotify"].to<JsonObject>();
  spotify["connected"]   = isSpotifyConnected();
  spotify["haveApp"]     = (settings.spotifyClientId != "" && settings.spotifyClientSecret != "");
  spotify["clientId"]    = settings.spotifyClientId;
  spotify["secretSaved"] = (settings.spotifyClientSecret != "");
  spotify["redirectUri"] = REDIRECT_URI;
  if (!hotspotMode && settings.spotifyClientId != "") {
    spotify["loginLink"] = spotifyLoginLink();
  }

  JsonObject colors = status["colors"].to<JsonObject>();
  colors["red"]        = settings.redLevel;
  colors["green"]      = settings.greenLevel;
  colors["blue"]       = settings.blueLevel;
  colors["gamma"]      = settings.gamma;
  colors["brightness"] = settings.brightness;
  unlockSharedData();

  JsonObject defaults = status["defaults"].to<JsonObject>();
  defaults["red"]        = DEFAULT_RED_LEVEL;
  defaults["green"]      = DEFAULT_GREEN_LEVEL;
  defaults["blue"]       = DEFAULT_BLUE_LEVEL;
  defaults["gamma"]      = DEFAULT_GAMMA;
  defaults["brightness"] = DEFAULT_BRIGHTNESS;

  String json;
  serializeJson(status, json);
  request->send(200, "application/json", json);
}

// ---------------------------------------------------------------------------
// Changes from the page. Each one leaves a note for the main program and
// answers "ok" straight away.
// ---------------------------------------------------------------------------

void saveWifi(AsyncWebServerRequest* request) {
  String name = valueOf(request, "wifiName");
  name.trim();   // remove stray spaces from copy-pasting

  lockSharedData();
  newWifiName = name;
  newWifiPassword = valueOf(request, "wifiPassword");
  wifiChangeWaiting = true;
  unlockSharedData();
  request->send(200, "text/plain", "ok");
}

void saveSpotifyApp(AsyncWebServerRequest* request) {
  String clientId = valueOf(request, "clientId");
  String clientSecret = valueOf(request, "clientSecret");
  clientId.trim();       // remove stray spaces from copy-pasting
  clientSecret.trim();

  lockSharedData();
  newClientId = clientId;
  newClientSecret = clientSecret;
  spotifyAppChangeWaiting = true;
  unlockSharedData();
  request->send(200, "text/plain", "ok");
}

void disconnectSpotify(AsyncWebServerRequest* request) {
  lockSharedData();
  disconnectWaiting = true;
  unlockSharedData();
  request->send(200, "text/plain", "ok");
}

// Where you land after logging in to Spotify. The address carries either
// "code" and "state" (it worked) or "error" (you pressed Cancel).
// Finishing the login means asking Spotify, which takes a moment, so the
// main program does it; meanwhile we send you to the page's Spotify tab,
// which checks back (/spotify/result) until it's done.
void finishSpotifyLogin(AsyncWebServerRequest* request) {
  lockSharedData();
  if (request->hasParam("error")) {
    loginResult = "failed";
    loginProblem = "Spotify said the login was cancelled or refused. Try again.";
  } else {
    loginCode = valueOf(request, "code");
    loginState = valueOf(request, "state");
    loginResult = "working";
    loginWaiting = true;
  }
  unlockSharedData();
  request->redirect("/#login");
}

void sendLoginResult(AsyncWebServerRequest* request) {
  JsonDocument result;
  lockSharedData();
  result["state"] = loginResult;
  result["problem"] = loginProblem;
  unlockSharedData();

  String json;
  serializeJson(result, json);
  request->send(200, "application/json", json);
}

// Copy the slider values from the request into the note, keeping each
// within its allowed range. (Call while holding the shared lock.)
void readSliderValues(AsyncWebServerRequest* request) {
  newRed        = constrain(valueOf(request, "red").toFloat(),   0.3, 1.0);
  newGreen      = constrain(valueOf(request, "green").toFloat(), 0.3, 1.0);
  newBlue       = constrain(valueOf(request, "blue").toFloat(),  0.3, 1.0);
  newGamma      = constrain(valueOf(request, "gamma").toFloat(), 1.0, 3.0);
  newBrightness = constrain(valueOf(request, "brightness").toInt(), 20, 255);
  newShowCover  = (valueOf(request, "show") == "cover");
}

// A slider moved: try the new values on the panel (not saved yet).
void previewColors(AsyncWebServerRequest* request) {
  lockSharedData();
  readSliderValues(request);
  colorPreviewWaiting = true;
  unlockSharedData();
  request->send(200, "text/plain", "ok");
}

void saveColors(AsyncWebServerRequest* request) {
  lockSharedData();
  readSliderValues(request);
  colorSaveWaiting = true;
  unlockSharedData();
  request->send(200, "text/plain", "saved");
}

// Sent when you leave the Display tab.
void cancelColors(AsyncWebServerRequest* request) {
  lockSharedData();
  colorCancelWaiting = true;
  unlockSharedData();
  request->send(200, "text/plain", "cancelled");
}

// ---------------------------------------------------------------------------
// Addresses
// ---------------------------------------------------------------------------

// Any other address. In hotspot mode we send it to the setup page: this is
// what makes phones pop up the "sign in to network" screen automatically.
void handleUnknownAddress(AsyncWebServerRequest* request) {
  if (hotspotMode) {
    request->redirect("http://10.0.0.1/");
  } else {
    request->send(404, "text/plain", "Not found");
  }
}

void startWebServer() {
  // Order matters: this web server treats "/spotify" as also covering
  // "/spotify/anything", and uses the first match. So longer addresses
  // come before shorter ones they start with.
  server.on("/spotify/callback",   HTTP_GET,  finishSpotifyLogin);
  server.on("/spotify/result",     HTTP_GET,  sendLoginResult);
  server.on("/spotify/save",       HTTP_POST, saveSpotifyApp);
  server.on("/spotify/disconnect", HTTP_POST, disconnectSpotify);
  server.on("/wifi/save",          HTTP_POST, saveWifi);
  server.on("/calibrate/preview",  HTTP_POST, previewColors);
  server.on("/calibrate/save",     HTTP_POST, saveColors);
  server.on("/calibrate/cancel",   HTTP_POST, cancelColors);
  server.on("/status",             HTTP_GET,  sendStatus);
  server.on("/",                   HTTP_GET,  showApp);
  server.onNotFound(handleUnknownAddress);
  server.begin();
}

// ---------------------------------------------------------------------------
// Carrying out the notes (runs in the main program)
// ---------------------------------------------------------------------------

void carryOutNotes() {
  // Wi-Fi changed: save it and restart to join the new network.
  if (wifiChangeWaiting) {
    lockSharedData();
    settings.wifiName = newWifiName;
    if (newWifiPassword != "") {
      settings.wifiPassword = newWifiPassword;
    }
    wifiChangeWaiting = false;
    unlockSharedData();

    saveSettings();
    Serial.println("Wi-Fi settings saved, restarting");
    delay(1000);   // let the "Saved" page finish reaching the phone
    ESP.restart();
  }

  // Spotify app details changed.
  if (spotifyAppChangeWaiting) {
    lockSharedData();
    // A Spotify login belongs to one app. If the Client ID changes,
    // the old login won't work any more, so forget it.
    if (newClientId != settings.spotifyClientId) {
      settings.spotifyRefreshToken = "";
    }
    settings.spotifyClientId = newClientId;
    if (newClientSecret != "") {
      settings.spotifyClientSecret = newClientSecret;
    }
    spotifyAppChangeWaiting = false;
    unlockSharedData();
    saveSettings();
  }

  if (disconnectWaiting) {
    disconnectWaiting = false;
    disconnectSpotifyAccount();
  }

  // Finish a Spotify login. This asks Spotify, so it takes a moment; the
  // lock is NOT held meanwhile, so pages keep opening.
  if (loginWaiting) {
    lockSharedData();
    String code = loginCode;
    String state = loginState;
    loginWaiting = false;
    unlockSharedData();

    String problem;
    bool worked = connectSpotifyAccount(code, state, problem);

    lockSharedData();
    loginResult = worked ? "ok" : "failed";
    loginProblem = problem;
    unlockSharedData();
  }

  // Color sliders: preview (or save) the new values.
  if (colorPreviewWaiting || colorSaveWaiting) {
    lockSharedData();
    settings.redLevel   = newRed;
    settings.greenLevel = newGreen;
    settings.blueLevel  = newBlue;
    settings.gamma      = newGamma;
    settings.brightness = newBrightness;
    bool showCover = newShowCover;
    bool save = colorSaveWaiting;
    colorPreviewWaiting = false;
    colorSaveWaiting = false;
    unlockSharedData();

    if (save) {
      saveSettings();
      stopCalibrating();
      Serial.println("Color calibration saved");
    } else {
      previewCalibration(showCover);
    }
  }

  // Left the Display page: back to the saved colors and the normal screen.
  if (colorCancelWaiting) {
    colorCancelWaiting = false;
    loadSettings();
    stopCalibrating();
  }
}

// ---------------------------------------------------------------------------
// Starting and running
// ---------------------------------------------------------------------------

void startHotspotSetup() {
  hotspotMode = true;
  Serial.println("Starting setup hotspot");

  // Look for nearby Wi-Fi networks first, so the page can suggest their names.
  showScanningScreen();
  WiFi.mode(WIFI_STA);
  int count = WiFi.scanNetworks();
  for (int i = 0; i < count; i++) {
    nearbyNetworks.push_back(WiFi.SSID(i));
  }

  // Create our own Wi-Fi network (no password, it's only on during setup).
  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(HOTSPOT_IP, HOTSPOT_IP, IPAddress(255, 255, 255, 0));
  WiFi.softAP(HOTSPOT_NAME);

  // Answer every web address with our IP, so phones find the setup page.
  dnsServer.start(53, "*", HOTSPOT_IP);
  startWebServer();

  Serial.print("Join Wi-Fi \"");
  Serial.print(HOTSPOT_NAME);
  Serial.println("\" and open http://10.0.0.1");
  showSetupScreen(HOTSPOT_NAME, "10.0.0.1");
}

void startSetupPageOnHomeNetwork() {
  MDNS.begin("albumart");   // makes http://albumart.local work
  prepareSpotifyLogin();    // before the pages can offer "Log in"
  startWebServer();

  Serial.print("Settings page: http://albumart.local  or  http://");
  Serial.println(WiFi.localIP());

  showSettingsAddressScreen(WiFi.localIP().toString().c_str());
  delay(4000);   // leave the address on screen for a few seconds
}

bool isInHotspotMode() {
  return hotspotMode;
}

void handleSetupPage() {
  if (hotspotMode) {
    dnsServer.processNextRequest();

    bool haveSavedWifi = (settings.wifiName != "");
    bool nobodyConnected = (WiFi.softAPgetStationNum() == 0);
    if (haveSavedWifi && nobodyConnected && millis() > HOTSPOT_TIMEOUT_MS) {
      Serial.println("Nobody used the setup hotspot, restarting to retry Wi-Fi");
      ESP.restart();
    }
  }
  carryOutNotes();
}
