// setup_page.h - the web page for entering Wi-Fi and Spotify settings.
//
// It can run in two ways:
//   1. Hotspot mode: the board makes its own Wi-Fi network called "AlbumArt".
//      Used the first time, or when the saved Wi-Fi doesn't work.
//   2. On your home Wi-Fi: open http://albumart.local from any phone or computer
//      on the same network.

#pragma once

// Start hotspot mode and show joining instructions on the panel.
void startHotspotSetup();

// Start the setup page on the home network (call after Wi-Fi is connected).
void startSetupPageOnHomeNetwork();

// True if we're in hotspot mode (and so not showing the clock).
bool isInHotspotMode();

// Carry out changes made on the settings pages (saving, logging in, color
// sliders...). The pages themselves are answered by the web server on its
// own; this just does what they asked. Call this over and over from loop().
void handleSetupPage();
