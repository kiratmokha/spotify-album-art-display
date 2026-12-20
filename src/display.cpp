// display.cpp - everything to do with the LED panel itself.
//
// Uses the ESP32-HUB75-MatrixPanel-DMA library. It sends the picture to the
// panel entirely in hardware (DMA), so Wi-Fi activity can't disturb it.
// (The Adafruit Protomatter library we used first made rows glitch whenever
// Wi-Fi was on - a known problem on the ESP32-S3.)

#include <Arduino.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include "display.h"
#include "settings.h"

// ---------------------------------------------------------------------------
// Panel setup
// ---------------------------------------------------------------------------

// Pins used by the Matrix Portal S3 to drive the panel (from Adafruit's docs).
HUB75_I2S_CFG::i2s_pins panelPins = {
  42, 41, 40,       // R1 G1 B1  (top half of the panel)
  38, 39, 37,       // R2 G2 B2  (bottom half)
  45, 36, 48, 35,   // A B C D   (row address)
  21,               // E         (5th address line, needed for 64 rows)
  47,               // LAT  (latch)
  14,               // OE   (output enable)
  2                 // CLK  (clock)
};

HUB75_I2S_CFG makePanelConfig() {
  HUB75_I2S_CFG config(WIDTH, HEIGHT, 1, panelPins);   // 1 = one panel, not chained
  config.double_buff = true;         // draw on a hidden copy, then swap (no half-drawn frames)
  config.min_refresh_rate = 200;     // refreshes per second; 200+ looks rock steady
  config.clkphase = false;           // which clock edge the panel reads data on. Flipping
                                     // this fixed a garbled right-most column of pixels.
  return config;
}

MatrixPanel_I2S_DMA panel(makePanelConfig());

GFXcanvas16 canvas(WIDTH, HEIGHT);

// The panel library switches its pins as hard as possible (strongest drive).
// That makes very sharp signal edges, which give off radio noise - and the
// Wi-Fi antenna sits right next to the panel connector, so Wi-Fi became slow
// and unreliable. The board plugs straight into the panel, so gentle
// signals are plenty. Drive strength: 0 = weakest ... 3 = strongest.
// (If the panel shows glitches or wrong colors, try GPIO_DRIVE_CAP_1.)
const gpio_drive_cap_t PANEL_PIN_STRENGTH = GPIO_DRIVE_CAP_0;

void softenPanelSignals() {
  int pins[] = {
    panelPins.r1, panelPins.g1, panelPins.b1,
    panelPins.r2, panelPins.g2, panelPins.b2,
    panelPins.a, panelPins.b, panelPins.c, panelPins.d, panelPins.e,
    panelPins.lat, panelPins.oe, panelPins.clk
  };
  for (int pin : pins) {
    gpio_set_drive_capability((gpio_num_t)pin, PANEL_PIN_STRENGTH);
  }
}

void setupDisplay() {
  if (!panel.begin()) {
    Serial.println("Panel failed to start (not enough memory?)");
    while (true) delay(1000);   // stop here; nothing else will work
  }
  softenPanelSignals();
  applyCalibration();
  panel.clearScreen();
  Serial.println("Panel started");

  // The panel's picture memory is large; Wi-Fi and HTTPS need memory too.
  Serial.print("Free internal memory after starting panel: ");
  Serial.print(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024);
  Serial.println(" KB");
}

// ---------------------------------------------------------------------------
// Color correction
// ---------------------------------------------------------------------------

// Two corrections make colors on the LEDs look like they do on a screen:
//
//   Gamma: LED brightness doesn't look linear to our eyes - a value of 128
//   looks much brighter than "half". Gamma darkens the mid-tones. Higher
//   gamma = darker mid-tones and more contrast; lower = brighter shadows.
//   (The panel library has its own version; it's switched off in
//   platformio.ini with NO_CIE1931 so we can tune ours.)
//
//   White balance: the green LEDs are much brighter than the red ones, which
//   makes whites look green and oranges look yellow. Each color gets a
//   "level" (1.0 = full strength) to even them out.
//
// The values come from the Calibrate page (stored in `settings`).
//
// Doing that math for every pixel would be slow, so we work out the answer
// for all 256 possible values of each color once, and store them in tables.
// Correcting a pixel is then just looking up the answer.
uint8_t redTable[256];
uint8_t greenTable[256];
uint8_t blueTable[256];

void applyCalibration() {
  for (int value = 0; value < 256; value++) {
    float withGamma = pow(value / 255.0, settings.gamma) * 255.0;
    redTable[value]   = round(withGamma * settings.redLevel);
    greenTable[value] = round(withGamma * settings.greenLevel);
    blueTable[value]  = round(withGamma * settings.blueLevel);
  }
  // Brightness is done by the panel itself (it shortens how long each row
  // is lit), so it doesn't cost any color detail.
  panel.setBrightness8(settings.brightness);
}

Pixel correctedPixel(uint8_t r, uint8_t g, uint8_t b) {
  Pixel p;
  p.r = redTable[r];
  p.g = greenTable[g];
  p.b = blueTable[b];
  return p;
}

uint16_t color(uint8_t r, uint8_t g, uint8_t b) {
  Pixel p = correctedPixel(r, g, b);
  // Pack into the canvas's 16-bit "RGB565" format: the top 5 bits of red,
  // top 6 bits of green and top 5 bits of blue, side by side.
  return ((p.r & 0xF8) << 8) | ((p.g & 0xFC) << 3) | (p.b >> 3);
}

// ---------------------------------------------------------------------------
// Showing pictures, with or without a fade
// ---------------------------------------------------------------------------

// How long a fade takes.
const unsigned long FADE_DURATION_MS = 800;

Image& newImage() {
  Image* image = (Image*)ps_calloc(1, sizeof(Image));   // calloc = all zeros = black
  if (image == nullptr) {
    Serial.println("Out of PSRAM!");   // shouldn't happen: there's 2 MB
    while (true) delay(1000);
  }
  return *image;
}

// What the panel is showing right now (so we can fade away from it).
Image& onScreen() { static Image& image = newImage(); return image; }

// The canvas, turned into an Image.
Image& canvasImage() { static Image& image = newImage(); return image; }

// Convert the canvas (16-bit "RGB565" colors) into an Image (0-255 values).
void copyCanvasToImage() {
  uint16_t* canvasPixels = canvas.getBuffer();
  for (int y = 0; y < HEIGHT; y++) {
    for (int x = 0; x < WIDTH; x++) {
      uint16_t c = canvasPixels[y * WIDTH + x];
      canvasImage()[y][x].r = ((c >> 11) & 0x1F) * 255 / 31;
      canvasImage()[y][x].g = ((c >> 5)  & 0x3F) * 255 / 63;
      canvasImage()[y][x].b = ( c        & 0x1F) * 255 / 31;
    }
  }
}

void showImage(const Image& image) {
  for (int y = 0; y < HEIGHT; y++) {
    for (int x = 0; x < WIDTH; x++) {
      Pixel p = image[y][x];
      panel.drawPixelRGB888(x, y, p.r, p.g, p.b);
      onScreen()[y][x] = p;
    }
  }
  panel.flipDMABuffer();   // swap the hidden copy onto the panel
}

// Fade from what's on screen to `image`: show a series of in-between
// pictures, each a little closer to the new one.
void fadeToImage(const Image& image) {
  Image& from = onScreen();   // (a nickname, to make this read better)
  unsigned long start = millis();

  while (true) {
    unsigned long elapsed = millis() - start;
    if (elapsed >= FADE_DURATION_MS) break;
    float amount = (float)elapsed / FADE_DURATION_MS;   // 0.0 = old picture, 1.0 = new

    for (int y = 0; y < HEIGHT; y++) {
      for (int x = 0; x < WIDTH; x++) {
        Pixel a = from[y][x];
        Pixel b = image[y][x];
        panel.drawPixelRGB888(x, y,
            a.r + (b.r - a.r) * amount,
            a.g + (b.g - a.g) * amount,
            a.b + (b.b - a.b) * amount);
      }
    }
    panel.flipDMABuffer();
  }

  showImage(image);   // finish exactly on the new picture
}

void showFrame() {
  copyCanvasToImage();
  showImage(canvasImage());
}

void fadeToFrame() {
  copyCanvasToImage();
  fadeToImage(canvasImage());
}
