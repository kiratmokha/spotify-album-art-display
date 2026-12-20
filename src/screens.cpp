// screens.cpp - the status and setup screens shown on the panel.
//
// Layout of a status screen:
//
//     +----------------------+
//     |                      |
//     |        .----.        |   icon (Wi-Fi or clock), centered
//     |       ( .--. )       |
//     |           .          |
//     |                      |
//     |       JOINING        |   one word, bold font
//     |                      |
//     +----------------------+

#include <Arduino.h>
#include "screens.h"
#include "display.h"
#include "font.h"

// Neutral colors only (they look right under a tinted diffuser).
uint16_t white() { return color(255, 255, 255); }
uint16_t grey()  { return color(150, 150, 150); }   // for less important words
uint16_t dim()   { return color(45, 45, 45); }      // for parts that are "off"

const int ICON_BOTTOM = 30;   // the icon sits above this line...
const int WORD_TOP    = 40;   // ...and the word below it

// ---------------------------------------------------------------------------
// Icons
// ---------------------------------------------------------------------------

// The Wi-Fi symbol: a dot with three arcs fanning out above it.
// `litParts` says how many parts are bright (0-4, counting from the dot);
// the rest are drawn dim.
void drawWifiIcon(int litParts) {
  const float CENTER_X = 32;
  // Inner and outer radius of the dot and each arc (2 pixels thick).
  const float PART_START[4] = {0,   4.6, 9.0,  13.4};
  const float PART_END[4]   = {2.3, 6.8, 11.2, 15.6};

  // Look at every pixel near the icon and light the ones on a part.
  for (int y = ICON_BOTTOM - 17; y <= ICON_BOTTOM; y++) {
    for (int x = 10; x < 54; x++) {
      // Distance from the dot's center, measured from the pixel's middle.
      float dx = x + 0.5 - CENTER_X;
      float dy = y + 0.5 - ICON_BOTTOM;
      float distance = sqrt(dx * dx + dy * dy);
      // Arcs only go 45 degrees either side of straight up.
      bool inFan = (dy < 0) && (abs(dx) <= -dy);

      for (int part = 0; part < 4; part++) {
        bool onPart = (distance >= PART_START[part]) && (distance <= PART_END[part]);
        if (part > 0 && !inFan) onPart = false;   // the dot is round, arcs are fans
        if (onPart) {
          canvas.drawPixel(x, y, part < litParts ? white() : dim());
        }
      }
    }
  }
}

// A small clock: a 2-pixel ring with hands pointing at 3 o'clock.
void drawClockIcon() {
  const int CENTER_X = 32;
  const int CENTER_Y = ICON_BOTTOM - 9;

  for (int y = CENTER_Y - 9; y <= CENTER_Y + 9; y++) {
    for (int x = CENTER_X - 9; x <= CENTER_X + 9; x++) {
      float distance = sqrt(sq(x + 0.5 - CENTER_X) + sq(y + 0.5 - CENTER_Y));
      if (distance >= 6.4 && distance <= 8.6) {
        canvas.drawPixel(x, y, white());
      }
    }
  }
  canvas.fillRect(CENTER_X - 1, CENTER_Y - 5, 2, 6, white());   // minute hand (up)
  canvas.fillRect(CENTER_X - 1, CENTER_Y - 1, 5, 2, white());   // hour hand (right)
}

// ---------------------------------------------------------------------------
// Screens
// ---------------------------------------------------------------------------

void showJoiningScreen(int step) {
  canvas.fillScreen(0);
  drawWifiIcon(1 + step % 4);   // 1, 2, 3, 4, 1, 2, ...
  drawCenteredText("Joining", WORD_TOP, white());
  showFrame();
}

void showNoWifiScreen() {
  canvas.fillScreen(0);
  drawWifiIcon(0);              // all dim
  drawCenteredText("No Wi-Fi", WORD_TOP, white());
  showFrame();
}

void showScanningScreen() {
  canvas.fillScreen(0);
  drawWifiIcon(4);              // all bright
  drawCenteredText("Scanning", WORD_TOP, white());
  showFrame();
}

void showSyncingScreen() {
  canvas.fillScreen(0);
  drawClockIcon();
  drawCenteredText("Syncing", WORD_TOP, white());
  showFrame();
}

//     JOIN        (grey)
//     ALBUMART    (white)
//
//     OPEN        (grey)
//     10.0.0.1    (white)
void showSetupScreen(const char* hotspotName, const char* address) {
  canvas.fillScreen(0);
  drawCenteredText("Join", 5, grey());
  drawCenteredText(hotspotName, 18, white());
  drawCenteredText("Open", 36, grey());
  drawCenteredText(address, 49, white());
  showFrame();
}

//     SETTINGS      (grey)
//     ALBUMART      (white)
//     .LOCAL        (white)
//
//     10.0.30.149   (grey, if it fits)
void showSettingsAddressScreen(const char* ipAddress) {
  canvas.fillScreen(0);
  drawCenteredText("Settings", 4, grey());
  drawCenteredText("AlbumArt", 18, white());
  drawCenteredText(".local", 31, white());
  if (textWidth(ipAddress) <= WIDTH) {
    drawCenteredText(ipAddress, 50, grey());
  }
  fadeToFrame();
}

// A small square: filled white when `good`, a hollow grey outline when not.
void drawStatusSquare(int x, int y, bool good) {
  if (good) {
    canvas.fillRoundRect(x, y, 7, 7, 2, white());
  } else {
    canvas.drawRoundRect(x, y, 7, 7, 2, grey());
    canvas.drawRoundRect(x + 1, y + 1, 5, 5, 1, grey());   // 2 pixels thick
  }
}

//     STATUS        (grey)
//
//     [#] WI-FI
//     [#] SPOTIFY
void showStatusScreen(bool wifiConnected, bool spotifyConnected) {
  canvas.fillScreen(0);
  drawText("Status", 4, 6, grey());
  drawStatusSquare(4, 27, wifiConnected);
  drawText("Wi-Fi", 15, 25, wifiConnected ? white() : grey());
  drawStatusSquare(4, 43, spotifyConnected);
  drawText("Spotify", 15, 41, spotifyConnected ? white() : grey());
  fadeToFrame();
}
