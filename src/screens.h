// screens.h - the status and setup screens shown on the panel.
//
// Status screens are an icon with one word under it, in the bold font.

#pragma once

// Joining Wi-Fi. Call again with step + 1 every half second or so:
// the Wi-Fi icon fills up arc by arc, like a loading animation.
void showJoiningScreen(int step);

// Couldn't join the saved Wi-Fi.
void showNoWifiScreen();

// Looking for nearby Wi-Fi networks.
void showScanningScreen();

// Getting the time from the internet.
void showSyncingScreen();

// Hotspot mode: how to reach the setup page.
void showSetupScreen(const char* hotspotName, const char* address);

// Where the settings page is: albumart.local, plus the IP address
// (for phones that don't understand ".local") when it fits.
// Shown at startup and when the DOWN button is pressed. Fades in.
void showSettingsAddressScreen(const char* ipAddress);

// Is everything working? A solid square = yes, a hollow one = no.
// Shown when the DOWN button is pressed. Fades in.
void showStatusScreen(bool wifiConnected, bool spotifyConnected);
