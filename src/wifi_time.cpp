// wifi_time.cpp - joining Wi-Fi and getting the time from the internet.

#include <Arduino.h>
#include <WiFi.h>
#include "wifi_time.h"
#include "screens.h"

// US Central time, written in the format the ESP32 understands:
//   CST6CDT          -> standard time is "CST", 6 hours behind UTC; summer time is "CDT"
//   M3.2.0           -> summer time starts on the 2nd Sunday of March
//   M11.1.0          -> and ends on the 1st Sunday of November
const char* TIMEZONE = "CST6CDT,M3.2.0,M11.1.0";

const char* TIME_SERVER = "pool.ntp.org";

// How long to keep trying before giving up on Wi-Fi.
const unsigned long WIFI_TIMEOUT_MS = 20 * 1000;   // 20 seconds

bool connectToWifi(const String& name, const String& password) {
  showJoiningScreen(0);
  Serial.print("Connecting to Wi-Fi: ");
  Serial.println(name);

  WiFi.mode(WIFI_STA);              // act as a normal device, not a hotspot
  WiFi.setHostname("albumart");     // the name your router will show for the board
  WiFi.setAutoReconnect(true);      // if the connection drops later, rejoin automatically
  WiFi.begin(name.c_str(), password.c_str());

  unsigned long startTime = millis();
  int step = 0;   // for the animation on the panel
  while (WiFi.status() != WL_CONNECTED) {
    if (millis() - startTime > WIFI_TIMEOUT_MS) {
      Serial.println();
      Serial.println("Couldn't connect to Wi-Fi");
      showNoWifiScreen();
      delay(2000);
      return false;
    }
    delay(500);
    Serial.print(".");
    step++;
    showJoiningScreen(step);
  }

  // Keep the Wi-Fi radio awake. Normally it naps between check-ins with
  // the router, which made the setup page slow to answer.
  WiFi.setSleep(false);

  // Also get an IPv6 address. Macs and iPhones ask for both kinds of
  // address when opening http://albumart.local, and wait a few seconds
  // if the IPv6 question goes unanswered.
  WiFi.enableIpV6();

  Serial.println();
  Serial.print("Connected! IP address: ");
  Serial.println(WiFi.localIP());
  Serial.print("Wi-Fi signal: ");
  Serial.print(WiFi.RSSI());
  Serial.println(" dBm (-50 is great, -70 is OK, below -80 is weak)");
  return true;
}

void syncClock() {
  showSyncingScreen();
  Serial.println("Getting the time from the internet");

  configTzTime(TIMEZONE, TIME_SERVER);

  // Until the first sync finishes, the board thinks it's 1970.
  // getLocalTime() waits (up to 5 seconds here) for a real time to arrive.
  tm now;
  while (!getLocalTime(&now, 5000)) {
    Serial.println("Still waiting for the time...");
  }

  Serial.println(&now, "Time is %A %B %d %Y %H:%M:%S");
}

void getCurrentTime(tm& now) {
  getLocalTime(&now);
}
