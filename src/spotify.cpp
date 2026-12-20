// spotify.cpp - talking to Spotify.

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <base64.h>
#include "spotify.h"
#include "settings.h"

// Where Spotify sends you after logging in: the small "bounce" page on
// GitHub Pages (tools/login_page/index.html), which sends you straight on
// to the display. Must match the Redirect URI in your app's settings on
// developer.spotify.com exactly, including the "/" at the end.
const char* REDIRECT_URI = "https://kiratmokha.github.io/album-art-display-login/";

// The same address, "URL-encoded" (special characters swapped for %xx codes)
// so it can be put inside another web address.
String encodedRedirectUri() {
  String encoded = REDIRECT_URI;
  encoded.replace(":", "%3A");
  encoded.replace("/", "%2F");
  return encoded;
}

// A random number, made once at startup, that travels along with the login.
// Spotify hands it back unchanged, so the display can check that a login
// coming back is one it started (and not someone else's link).
String loginCheck = "";

void prepareSpotifyLogin() {
  // Made after Wi-Fi is on: the radio is what makes esp_random() truly random.
  loginCheck = String(esp_random(), HEX);
}

// What we're asking permission to see: just what's currently playing.
const char* SCOPES = "user-read-currently-playing%20user-read-playback-state";

// Trusted root certificates, built into the firmware (see platformio.ini).
// This line is how C++ finds that embedded file.
extern const uint8_t certificateBundle[] asm("_binary_data_cert_x509_crt_bundle_bin_start");

// The current access token, and when it stops working (in millis() time).
String accessToken = "";
unsigned long accessTokenExpiresAt = 0;

// The connection to api.spotify.com is kept open between requests.
// Opening a new secure connection takes about a second, which would make
// the clock stutter every time we check what's playing.
WiFiClientSecure apiConnection;

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

// Start an HTTPS request. The certificate bundle lets the board check
// that it's really talking to Spotify and not an impostor.
void startSecureRequest(HTTPClient& http, WiFiClientSecure& client, const String& url) {
  client.setCACertBundle(certificateBundle);
  http.begin(client, url);
  http.setConnectTimeout(10000);   // wait up to 10 s for the connection to open
  http.setTimeout(10000);          // and up to 10 s for the answer
}

// Print why a connection failed (status codes below 0 mean we never got an
// answer: no internet, or the secure connection couldn't be set up).
void printConnectionProblem(WiFiClientSecure& client, int status) {
  char details[100] = "";   // start empty, in case there's no message
  client.lastError(details, sizeof(details));
  Serial.print("Couldn't reach Spotify (");
  Serial.print(HTTPClient::errorToString(status));
  Serial.print("). Secure connection says: ");
  Serial.println(details);
  Serial.print("Wi-Fi signal: ");
  Serial.print(WiFi.RSSI());
  Serial.println(" dBm (-50 is great, -70 is OK, below -80 is weak)");
  Serial.print("Free internal memory: ");   // HTTPS needs ~40-50 KB of it
  Serial.print(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024);
  Serial.println(" KB");
}

// The result of asking Spotify's login server for tokens.
enum TokenResult {
  TOKENS_OK,           // worked
  TOKENS_REJECTED,     // Spotify said no (details are in the response)
  TOKENS_UNREACHABLE,  // couldn't reach Spotify at all
};

// Ask Spotify's login server for tokens. `requestBody` says what kind of
// request this is (trading a login code, or refreshing).
TokenResult requestTokens(const String& requestBody, JsonDocument& response) {
  WiFiClientSecure client;
  HTTPClient http;
  startSecureRequest(http, client, "https://accounts.spotify.com/api/token");

  // Prove who we are: "Basic " + base64("clientId:clientSecret").
  String credentials = settings.spotifyClientId + ":" + settings.spotifyClientSecret;
  http.addHeader("Authorization", "Basic " + base64::encode(credentials));
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");

  int status = http.POST(requestBody);
  if (status < 0) {
    // Connection dropped: try once more with a fresh connection.
    printConnectionProblem(client, status);
    http.end();
    client.stop();
    Serial.println("Trying again...");
    delay(300);

    startSecureRequest(http, client, "https://accounts.spotify.com/api/token");
    http.addHeader("Authorization", "Basic " + base64::encode(credentials));
    http.addHeader("Content-Type", "application/x-www-form-urlencoded");
    status = http.POST(requestBody);
    if (status < 0) {
      printConnectionProblem(client, status);
      http.end();
      return TOKENS_UNREACHABLE;
    }
  }

  String body = http.getString();
  http.end();

  deserializeJson(response, body);
  if (status != 200) {
    Serial.print("Spotify token request failed, status ");
    Serial.print(status);
    Serial.print(": ");
    Serial.println(body);
    return TOKENS_REJECTED;
  }
  return TOKENS_OK;
}

// Remember a new access token from Spotify's reply.
void storeAccessToken(JsonDocument& response) {
  accessToken = response["access_token"].as<String>();
  int secondsValid = response["expires_in"] | 3600;
  accessTokenExpiresAt = millis() + secondsValid * 1000UL;
}

// Make sure we have an access token that hasn't expired.
bool refreshAccessTokenIfNeeded() {
  bool haveToken = (accessToken != "");
  // Refresh a minute early, so it doesn't expire in the middle of a request.
  bool expiresSoon = ((long)(accessTokenExpiresAt - millis()) < 60 * 1000L);
  if (haveToken && !expiresSoon) {
    return true;
  }

  Serial.println("Getting a new Spotify access token");
  JsonDocument response;
  String requestBody = "grant_type=refresh_token&refresh_token=" + settings.spotifyRefreshToken;
  TokenResult result = requestTokens(requestBody, response);

  // "invalid_grant" means the saved login no longer works (for example,
  // access was removed in your Spotify account settings). Forget it, so the
  // setup page shows "Not connected" and you can log in again.
  if (result == TOKENS_REJECTED && response["error"] == "invalid_grant") {
    Serial.println("Spotify login is no longer valid. Log in again on the setup page.");
    saveSpotifyRefreshToken("");
  }
  if (result != TOKENS_OK) {
    return false;
  }
  storeAccessToken(response);

  // Spotify sometimes hands out a new refresh token too. If so, save it.
  String newRefreshToken = response["refresh_token"] | "";
  if (newRefreshToken != "" && newRefreshToken != settings.spotifyRefreshToken) {
    saveSpotifyRefreshToken(newRefreshToken);
  }
  return true;
}

// ---------------------------------------------------------------------------
// Logging in
// ---------------------------------------------------------------------------

String spotifyLoginLink() {
  // "state" is given back to us untouched after the login. It carries the
  // display's address (so the bounce page knows where to send you) and the
  // check number, e.g. "10.0.30.149_8f3a2c1d".
  String state = WiFi.localIP().toString() + "_" + loginCheck;

  return "https://accounts.spotify.com/authorize"
         "?response_type=code"
         "&client_id=" + settings.spotifyClientId +
         "&scope=" + SCOPES +
         "&redirect_uri=" + encodedRedirectUri() +
         "&state=" + state;
}

bool connectSpotifyAccount(const String& code, const String& state, String& problem) {
  if (loginCheck == "" || !state.endsWith("_" + loginCheck)) {
    problem = "This login wasn't started from this display (or the display "
              "restarted since). Go back to the settings page and log in again.";
    return false;
  }

  // Trade the code for tokens.
  JsonDocument response;
  String requestBody = "grant_type=authorization_code"
                       "&code=" + code +
                       "&redirect_uri=" + encodedRedirectUri();
  TokenResult result = requestTokens(requestBody, response);

  if (result == TOKENS_UNREACHABLE) {
    problem = "The display couldn't reach Spotify (a connection problem, not a "
              "login problem). Check the serial monitor for details.";
    return false;
  }
  if (result == TOKENS_REJECTED) {
    String error = response["error_description"] | "unknown error";
    problem = "Spotify rejected the login (" + error + "). Each code works "
              "only once and expires quickly, so log in again for a fresh one. "
              "Also check the Client ID and Secret are right.";
    return false;
  }

  saveSpotifyRefreshToken(response["refresh_token"].as<String>());
  storeAccessToken(response);
  Serial.println("Spotify account connected!");
  return true;
}

bool isSpotifyConnected() {
  return settings.spotifyRefreshToken != "";
}

void disconnectSpotifyAccount() {
  saveSpotifyRefreshToken("");
  accessToken = "";
  Serial.println("Spotify account disconnected");
}

// ---------------------------------------------------------------------------
// What's playing
// ---------------------------------------------------------------------------

bool getNowPlaying(NowPlaying& result) {
  if (!refreshAccessTokenIfNeeded()) {
    return false;
  }

  HTTPClient http;
  int status = -1;
  for (int attempt = 1; attempt <= 2; attempt++) {
    startSecureRequest(http, apiConnection, "https://api.spotify.com/v1/me/player/currently-playing");
    http.addHeader("Authorization", "Bearer " + accessToken);
    status = http.GET();
    if (status >= 0) break;   // got an answer

    // Connection dropped. The kept-open connection may have gone stale,
    // so close it; the next attempt opens a fresh one.
    printConnectionProblem(apiConnection, status);
    http.end();
    apiConnection.stop();
    if (attempt == 1) {
      Serial.println("Trying again...");
      delay(300);
    }
  }
  if (status < 0) {
    return false;   // still no luck; the next check (in 3 s) will try again
  }

  // 204 = "No Content": nothing is playing right now.
  if (status == 204) {
    http.end();
    result.isPlaying = false;
    return true;
  }

  if (status != 200) {
    // Spotify explains problems in the reply body, so print that too.
    Serial.print("Spotify now-playing request failed, status ");
    Serial.print(status);
    Serial.print(": ");
    Serial.println(http.getString());
    if (status == 401) {
      accessToken = "";   // token was rejected; get a new one next time
    }
    http.end();
    return false;
  }

  String body = http.getString();
  http.end();

  // Spotify's reply is big; this "filter" tells ArduinoJson to keep only
  // the parts we use, which saves a lot of memory.
  JsonDocument filter;
  filter["is_playing"] = true;
  filter["item"]["name"] = true;
  filter["item"]["artists"][0]["name"] = true;
  filter["item"]["album"]["images"][0]["url"] = true;     // [0] here means
  filter["item"]["album"]["images"][0]["width"] = true;   // "every image"

  JsonDocument reply;
  deserializeJson(reply, body, DeserializationOption::Filter(filter));

  result.isPlaying  = reply["is_playing"] | false;
  result.trackName  = reply["item"]["name"] | "";
  result.artistName = reply["item"]["artists"][0]["name"] | "";

  // Spotify lists each cover in a few sizes (640, 300 and 64 pixels wide).
  // Pick the smallest one: 64x64 matches our panel exactly.
  int smallestWidth = 100000;
  for (JsonObject image : reply["item"]["album"]["images"].as<JsonArray>()) {
    int width = image["width"] | 0;
    if (width > 0 && width < smallestWidth) {
      smallestWidth = width;
      result.albumArtUrl = image["url"].as<String>();
    }
  }
  return true;
}
