// status.h - what the display is doing right now, for the settings page's
// Home tab. main.cpp keeps it up to date; setup_page.cpp reads it.

#pragma once
#include <Arduino.h>

struct Status {
  // From the last Spotify check.
  bool   isPlaying = false;
  String trackName;
  String artistName;
  String albumArtUrl;

  // What the panel is showing: "Clock" or "Album art".
  const char* screen = "Clock";
};

extern Status currentStatus;   // the one copy, made in main.cpp
