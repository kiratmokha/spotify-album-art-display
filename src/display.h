// display.h - everything to do with the LED panel itself.
//
// How drawing works:
//   - Clock and text are drawn on `canvas`, an invisible 64x64 drawing area
//     (canvas.drawLine(), canvas.print(), ...). Then call showFrame() to put
//     it on the panel at once, or fadeToFrame() to fade over to it.
//   - Album art is a ready-made picture (an Image), shown with showImage()
//     or fadeToImage().
// The panel remembers what it's showing, so it can always fade from that.

#pragma once
#include <Adafruit_GFX.h>

const int WIDTH  = 64;
const int HEIGHT = 64;

// One pixel's red, green and blue (0-255).
struct Pixel {
  uint8_t r, g, b;
};

// A full-screen picture: one Pixel per position, image[y][x].
typedef Pixel Image[HEIGHT][WIDTH];

// Make a new, all-black Image in PSRAM.
//
// The board has two kinds of memory: a small fast one (which Wi-Fi, the web
// server and secure connections to Spotify all need) and 2 MB of slower
// "PSRAM". Each Image is 12 KB, so they all live in PSRAM. PSRAM only works
// once the board has started, so make Images inside functions, e.g.:
//     Image& myPicture() { static Image& image = newImage(); return image; }
// ("static" means: make it the first time, then keep using the same one.)
Image& newImage();

// The invisible drawing area for the clock and text.
extern GFXcanvas16 canvas;

// Start the panel. Call once in setup(), after loadSettings().
void setupDisplay();

// Use the color calibration in `settings` (call after changing it).
void applyCalibration();

// Make a color from 0-255 red/green/blue values, with gamma correction.
// Use this with canvas.drawLine(), canvas.setTextColor(), etc.
uint16_t color(uint8_t r, uint8_t g, uint8_t b);

// The same correction for a single Pixel (used for album art).
Pixel correctedPixel(uint8_t r, uint8_t g, uint8_t b);

// Put the canvas on the panel straight away / fade over to it.
void showFrame();
void fadeToFrame();

// Put a picture on the panel straight away / fade over to it.
// The picture's colors must already be corrected (see correctedPixel()).
void showImage(const Image& image);
void fadeToImage(const Image& image);
