// calibration.cpp - the color calibration screen.

#include <Arduino.h>
#include "calibration.h"
#include "display.h"
#include "settings.h"
#include "album_art.h"

// If nobody touches the Calibrate page for this long, go back to normal
// (and to the saved settings - unsaved changes are dropped).
const unsigned long CALIBRATION_TIMEOUT_MS = 5 * 60 * 1000;   // 5 minutes

bool calibrating = false;
bool screenNeedsRedraw = false;
bool showingCover = false;
unsigned long lastSliderMove = 0;

// ---------------------------------------------------------------------------
// The test pattern
// ---------------------------------------------------------------------------
// Eight horizontal bands, each 8 pixels tall. (The Calibrate web page draws
// exactly the same pattern on your phone, so you can compare.)
//
//   band 0: grey ramp, black -> white        (whites/greys tinted?)
//   band 1: red ramp                         (each color fades evenly?)
//   band 2: green ramp
//   band 3: blue ramp
//   band 4: 8 color swatches                 (red, orange, yellow, green,
//                                             cyan, blue, purple, white)
//   band 5: 4 skin tones                     (warm colors natural?)
//   band 6: very dark greys, 0 -> 60          (shadow detail visible?)
//   band 7: white, light, mid and dark grey   (tint at every brightness?)

const Pixel COLOR_SWATCHES[8] = {
  {255, 0, 0}, {255, 128, 0}, {255, 200, 0}, {0, 200, 0},
  {0, 200, 200}, {0, 60, 255}, {200, 0, 200}, {255, 255, 255}
};
const Pixel SKIN_TONES[4] = {
  {255, 219, 172}, {224, 172, 105}, {198, 134, 66}, {141, 85, 36}
};
const Pixel GREY_PATCHES[4] = {
  {255, 255, 255}, {192, 192, 192}, {128, 128, 128}, {64, 64, 64}
};

Pixel testPatternPixel(int x, int y) {
  int band = y / 8;
  int step = x / 4;                // 16 steps across the ramps
  uint8_t level = step * 17;       // 0, 17, 34 ... 255
  uint8_t darkLevel = step * 4;    // 0, 4, 8 ... 60

  switch (band) {
    case 0:  return {level, level, level};
    case 1:  return {level, 0, 0};
    case 2:  return {0, level, 0};
    case 3:  return {0, 0, level};
    case 4:  return COLOR_SWATCHES[x / 8];
    case 5:  return SKIN_TONES[x / 16];
    case 6:  return {darkLevel, darkLevel, darkLevel};
    default: return GREY_PATCHES[x / 16];
  }
}

// The pattern, color-corrected for the panel.
Image& testPattern() { static Image& image = newImage(); return image; }

void showTestPattern() {
  for (int y = 0; y < HEIGHT; y++) {
    for (int x = 0; x < WIDTH; x++) {
      Pixel p = testPatternPixel(x, y);
      testPattern()[y][x] = correctedPixel(p.r, p.g, p.b);
    }
  }
  showImage(testPattern());
}

// ---------------------------------------------------------------------------
// Calibration mode
// ---------------------------------------------------------------------------

void previewCalibration(bool showCover) {
  applyCalibration();
  calibrating = true;
  showingCover = showCover;
  screenNeedsRedraw = true;
  lastSliderMove = millis();
}

void stopCalibrating() {
  applyCalibration();
  calibrating = false;
}

bool isCalibrating() {
  return calibrating;
}

void updateCalibrationScreen() {
  if (millis() - lastSliderMove > CALIBRATION_TIMEOUT_MS) {
    Serial.println("Calibration page left alone; going back to saved colors");
    loadSettings();       // throw away unsaved slider changes
    stopCalibrating();
    return;
  }

  if (!screenNeedsRedraw) return;
  screenNeedsRedraw = false;

  if (showingCover) {
    makeAlbumArtImage(testPattern());   // reuse the test pattern's memory
    showImage(testPattern());
  } else {
    showTestPattern();
  }
}
