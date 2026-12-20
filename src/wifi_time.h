// wifi_time.h - joining Wi-Fi and getting the time from the internet.

#pragma once
#include <Arduino.h>
#include <time.h>

// Join a Wi-Fi network. Gives up after 20 seconds.
// Returns true if connected, false if it didn't work.
bool connectToWifi(const String& name, const String& password);

// Ask an internet time server for the current time. Keeps trying until it works.
// After this, the board keeps time on its own (and re-syncs every hour).
void syncClock();

// Fill in `now` with the current local time (hours, minutes, date, ...).
void getCurrentTime(tm& now);
