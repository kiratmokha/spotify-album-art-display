// settings.cpp - the settings you enter on the setup page.
//
// Uses the ESP32 "Preferences" library: a small key -> value store in flash.
// Each value is saved under a short name (a "key", max 15 characters).

#include <Preferences.h>
#include "settings.h"
#include "spotify_app.h"

Settings settings;
Preferences storage;

// A "mutex" is FreeRTOS's name for a lock. "Recursive" means the same
// program may take it again while already holding it, without getting stuck.
SemaphoreHandle_t sharedDataLock = xSemaphoreCreateRecursiveMutex();

void lockSharedData() {
  xSemaphoreTakeRecursive(sharedDataLock, portMAX_DELAY);   // wait until it's free
}

void unlockSharedData() {
  xSemaphoreGiveRecursive(sharedDataLock);
}

void loadSettings() {
  lockSharedData();
  storage.begin("config");   // "config" is the name of our group of saved values

  // getString(key, default): the default is used if nothing is saved yet.
  settings.wifiName            = storage.getString("wifi_name", "");
  settings.wifiPassword        = storage.getString("wifi_pass", "");
  settings.spotifyClientId     = storage.getString("sp_client_id", "");
  settings.spotifyClientSecret = storage.getString("sp_secret", "");
  settings.spotifyRefreshToken = storage.getString("sp_refresh", "");

  // Nothing saved for the Spotify app? Use the built-in one.
  if (settings.spotifyClientId == "") {
    settings.spotifyClientId     = DEFAULT_SPOTIFY_CLIENT_ID;
    settings.spotifyClientSecret = DEFAULT_SPOTIFY_CLIENT_SECRET;
  }

  settings.redLevel   = storage.getFloat("cal_red",    DEFAULT_RED_LEVEL);
  settings.greenLevel = storage.getFloat("cal_green",  DEFAULT_GREEN_LEVEL);
  settings.blueLevel  = storage.getFloat("cal_blue",   DEFAULT_BLUE_LEVEL);
  settings.gamma      = storage.getFloat("cal_gamma",  DEFAULT_GAMMA);
  settings.brightness = storage.getInt("cal_bright",   DEFAULT_BRIGHTNESS);

  storage.end();
  unlockSharedData();
}

void saveSpotifyRefreshToken(const String& token) {
  lockSharedData();
  settings.spotifyRefreshToken = token;
  unlockSharedData();
  saveSettings();
}

void saveSettings() {
  storage.begin("config");

  storage.putString("wifi_name",    settings.wifiName);
  storage.putString("wifi_pass",    settings.wifiPassword);
  storage.putString("sp_client_id", settings.spotifyClientId);
  storage.putString("sp_secret",    settings.spotifyClientSecret);
  storage.putString("sp_refresh",   settings.spotifyRefreshToken);

  storage.putFloat("cal_red",    settings.redLevel);
  storage.putFloat("cal_green",  settings.greenLevel);
  storage.putFloat("cal_blue",   settings.blueLevel);
  storage.putFloat("cal_gamma",  settings.gamma);
  storage.putInt("cal_bright",   settings.brightness);

  storage.end();
}
