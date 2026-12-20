// settings.h - the settings you enter on the setup page.
//
// They're stored in the board's flash memory, so they survive restarts
// and re-flashing the firmware.

#pragma once
#include <Arduino.h>

struct Settings {
  String wifiName;
  String wifiPassword;
  String spotifyClientId;
  String spotifyClientSecret;
  String spotifyRefreshToken;   // set when you log in to Spotify on the setup page

  // Color calibration (set on the Calibrate page).
  float redLevel;       // 0.3 - 1.0: how strong each LED color is (white balance)
  float greenLevel;
  float blueLevel;
  float gamma;          // 1.0 - 3.0: higher = darker mid-tones, more contrast
  int   brightness;     // 20 - 255: overall panel brightness
};

// Calibration values used until you save your own.
// (Found with the Calibrate page on this panel, Dec 2026.)
const float DEFAULT_RED_LEVEL   = 0.95;
const float DEFAULT_GREEN_LEVEL = 0.88;
const float DEFAULT_BLUE_LEVEL  = 0.9;
const float DEFAULT_GAMMA       = 1.8;
const int   DEFAULT_BRIGHTNESS  = 255;

// The current settings. Filled in by loadSettings().
extern Settings settings;

// Read the settings from flash memory into `settings`.
void loadSettings();

// Write `settings` to flash memory.
void saveSettings();

// Change the saved Spotify login (empty = logged out) and save it.
void saveSpotifyRefreshToken(const String& token);

// The shared lock.
//
// The web server runs alongside the main program, at the same time. If one
// of them changed a piece of text (like the Wi-Fi name) while the other was
// reading it, the reader could get garbage, or even crash. So:
//   - only the main program changes `settings` and `currentStatus`, and
//     holds this lock while it does;
//   - the web pages hold this lock while reading them.
// The lock is only ever held for a moment, so nobody waits long.
void lockSharedData();
void unlockSharedData();
