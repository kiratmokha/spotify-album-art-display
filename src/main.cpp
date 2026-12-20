// Spotify album art display - main program.
//
// Shows the album cover of what's playing on Spotify.
// When nothing has been playing for a while, it shows the clock instead.
//
// Files:
//   display.cpp     - the LED panel (setup, colors, text)
//   settings.cpp    - saving/loading settings in flash memory
//   setup_page.cpp  - the setup web page (hotspot or http://albumart.local)
//   wifi_time.cpp   - Wi-Fi and internet time
//   spotify.cpp     - Spotify login and "what's playing?"
//   album_art.cpp   - downloading and drawing album covers
//   clock_face.cpp  - drawing the clock (clock_digits.h has its numbers)
//   font.cpp        - the bold font for text on the panel
//   screens.cpp     - status and setup screens
//   calibration.cpp - the color calibration screen (test pattern)
//
// To change settings later: hold the UP button while the board starts
// (or press RESET while holding UP), or open http://albumart.local.
// Press the DOWN button to see the status and the settings address.

#include <Arduino.h>
#include "display.h"
#include "settings.h"
#include "setup_page.h"
#include "wifi_time.h"
#include "clock_face.h"
#include "spotify.h"
#include "album_art.h"
#include "calibration.h"
#include "status.h"
#include "screens.h"
#include <WiFi.h>

Status currentStatus;   // what the settings page's Home tab shows

// The DOWN button. An "interrupt" runs onDownButtonPressed() the moment the
// button goes down - even while the main program is busy downloading - so
// a quick press is never missed. It just notes the time; loop() does the rest.
volatile unsigned long downPressedAt = 0;   // 0 = no press waiting

void IRAM_ATTR onDownButtonPressed() {
  downPressedAt = millis();
}

void setup() {
  Serial.begin(115200);
  delay(1000);   // give the USB serial port a moment to connect
  Serial.println("Starting up");

  loadSettings();
  setupDisplay();   // after loadSettings(): it uses the color calibration

  // The UP button reads LOW while it's pressed.
  pinMode(PIN_BUTTON_UP, INPUT_PULLUP);
  bool upButtonHeld = (digitalRead(PIN_BUTTON_UP) == LOW);
  Serial.print("UP button held: ");
  Serial.println(upButtonHeld ? "yes" : "no");

  // The DOWN button shows the status screens (see loop()).
  pinMode(PIN_BUTTON_DOWN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_BUTTON_DOWN), onDownButtonPressed, FALLING);

  // Go to setup if there's nothing saved yet, or the UP button is held.
  if (settings.wifiName == "" || upButtonHeld) {
    startHotspotSetup();
    return;
  }

  // Go to setup if the saved Wi-Fi doesn't work.
  if (!connectToWifi(settings.wifiName, settings.wifiPassword)) {
    startHotspotSetup();
    return;
  }

  startSetupPageOnHomeNetwork();
  syncClock();
}

// ---------------------------------------------------------------------------
// Checking Spotify
// ---------------------------------------------------------------------------

// How often to ask Spotify what's playing.
const unsigned long SPOTIFY_CHECK_EVERY_MS = 3000;   // 3 seconds

// After music stops (or Spotify can't be reached), keep the cover up this
// long before switching to the clock. Stops a quick pause flashing the clock.
const unsigned long SHOW_CLOCK_AFTER_MS = 30 * 1000;   // 30 seconds

unsigned long lastSpotifyCheck = 0;
unsigned long lastTimeMusicWasPlaying = 0;
bool haveAlbumArt = false;          // has a cover been downloaded yet?
bool newCoverReady = false;         // a new cover was just downloaded; fade to it
String currentAlbumArtUrl = "";     // which cover is downloaded

// If a cover fails to download, wait a bit before trying that one again.
const unsigned long RETRY_FAILED_COVER_AFTER_MS = 30 * 1000;   // 30 seconds
String lastFailedUrl = "";
unsigned long lastFailedTime = 0;
String lastSongPrinted = "";

void checkSpotify() {
  NowPlaying nowPlaying;
  if (!getNowPlaying(nowPlaying)) {
    return;   // the problem was already printed
  }

  // Print the song to the serial monitor when it changes.
  String song = nowPlaying.isPlaying
      ? "Now playing: " + nowPlaying.trackName + " - " + nowPlaying.artistName
      : "Nothing playing";
  if (song != lastSongPrinted) {
    Serial.println(song);
    lastSongPrinted = song;
  }

  // Remember it for the settings page.
  lockSharedData();
  currentStatus.isPlaying   = nowPlaying.isPlaying;
  currentStatus.trackName   = nowPlaying.trackName;
  currentStatus.artistName  = nowPlaying.artistName;
  currentStatus.albumArtUrl = nowPlaying.albumArtUrl;
  unlockSharedData();

  if (!nowPlaying.isPlaying || nowPlaying.albumArtUrl == "") {
    return;   // nothing to show (podcasts have no album cover here)
  }
  lastTimeMusicWasPlaying = millis();

  // Only download the cover when the album changes.
  if (nowPlaying.albumArtUrl == currentAlbumArtUrl) {
    return;
  }
  // Don't keep retrying a cover that just failed.
  bool failedRecently = (nowPlaying.albumArtUrl == lastFailedUrl) &&
                        (millis() - lastFailedTime < RETRY_FAILED_COVER_AFTER_MS);
  if (failedRecently) {
    return;
  }

  CoverResult result = downloadAlbumArt(nowPlaying.albumArtUrl);
  if (result == COVER_OK) {
    currentAlbumArtUrl = nowPlaying.albumArtUrl;
    haveAlbumArt = true;
    newCoverReady = true;   // the main loop fades it in
  } else if (result == COVER_UNUSABLE) {
    // This picture can't be shown: show the clock rather than the previous
    // album's cover, and don't try this one again for a while.
    haveAlbumArt = false;
    currentAlbumArtUrl = "";
    lastFailedUrl = nowPlaying.albumArtUrl;
    lastFailedTime = millis();
  }
  // COVER_TRY_AGAIN: leave the screen as it is; the next check (in 3 s)
  // will try again.
}

// ---------------------------------------------------------------------------
// Main loop
// ---------------------------------------------------------------------------

bool showingAlbumArt = false;
int lastSecondDrawn = -1;
bool fadeInClock = false;   // fade (instead of just switching) to the clock next time

// ---- Status screens (DOWN button) ----
// Two pages, 5 seconds each: "is everything working?", then the settings
// address. Pressing again starts them over.
const unsigned long STATUS_PAGE_MS = 5000;
bool showingStatus = false;
unsigned long statusStartedAt = 0;
int statusPageShown = -1;

// Returns true while the status screens are on the panel.
bool updateStatusScreens() {
  if (downPressedAt != 0) {
    downPressedAt = 0;
    // A button "bounces" (flickers on/off for a moment) when pressed and
    // released, so ignore extra presses in the first second.
    bool justStarted = showingStatus && millis() - statusStartedAt < 1000;
    if (!justStarted) {
      showingStatus = true;
      statusStartedAt = millis();
      statusPageShown = -1;
    }
  }

  if (showingStatus && millis() - statusStartedAt >= 2 * STATUS_PAGE_MS) {
    showingStatus = false;   // time's up
  }
  if (!showingStatus) return false;

  int page = (millis() - statusStartedAt) / STATUS_PAGE_MS;   // 0, then 1
  if (page != statusPageShown) {
    if (page == 0) {
      showStatusScreen(WiFi.status() == WL_CONNECTED, isSpotifyConnected());
    } else {
      showSettingsAddressScreen(WiFi.localIP().toString().c_str());
    }
    statusPageShown = page;
  }
  return true;
}

// The cover, color-corrected and ready for the panel.
Image& albumFrame() { static Image& image = newImage(); return image; }

void loop() {
  handleSetupPage();

  // In hotspot mode the panel keeps showing the setup instructions.
  if (isInHotspotMode()) {
    delay(10);
    return;
  }

  // While the Calibrate page is open, the panel shows the test pattern.
  if (isCalibrating()) {
    updateCalibrationScreen();
    showingAlbumArt = false;   // when calibration ends, fade back in
    lastSecondDrawn = -1;
    delay(10);
    return;
  }

  if (isSpotifyConnected() && millis() - lastSpotifyCheck > SPOTIFY_CHECK_EVERY_MS) {
    lastSpotifyCheck = millis();
    checkSpotify();
  }

  // The DOWN button was pressed: show the status screens for a while.
  if (updateStatusScreens()) {
    showingAlbumArt = false;   // afterwards, fade back to the cover...
    fadeInClock = true;        // ...or the clock
    delay(20);
    return;
  }

  // Decide what to show: the cover if music played recently, else the clock.
  bool musicPlayedRecently = (millis() - lastTimeMusicWasPlaying < SHOW_CLOCK_AFTER_MS);
  bool shouldShowAlbumArt = haveAlbumArt && musicPlayedRecently;

  if (shouldShowAlbumArt) {
    // The cover doesn't move, so it's only drawn when it appears: fading in
    // from the clock, or from the previous song's cover.
    if (!showingAlbumArt || newCoverReady) {
      makeAlbumArtImage(albumFrame());
      fadeToImage(albumFrame());
      showingAlbumArt = true;
      currentStatus.screen = "Album art";
      newCoverReady = false;
    }
  } else {
    tm now;
    getCurrentTime(now);

    if (showingAlbumArt || fadeInClock) {
      // Switching to the clock (from the cover or the status screens): fade.
      drawClock(now);
      fadeToFrame();
      showingAlbumArt = false;
      fadeInClock = false;
      currentStatus.screen = "Clock";
      lastSecondDrawn = now.tm_sec;
    } else if (now.tm_sec != lastSecondDrawn) {
      // Redraw the clock when the second changes, so it ticks once a second.
      drawClock(now);
      showFrame();
      lastSecondDrawn = now.tm_sec;
    }
  }

  delay(20);
}
