// clock_face.cpp - the clock shown when nothing is playing.
//
// An "editorial" design, laid out like a magazine cover:
//
//     +----------------------+
//     | SUN                  |   the day (grey) and date (white), small
//     | DEC 20               |   and precise, in the top corner
//     |   11   00000         |
//     |   11  00   00        |   the hour: huge and faint, running off the
//     |   11  00  :09        |   bottom edge like a background graphic
//     |   11  00   ^^^       |   the minutes: crisp white, in front, with a
//     +----------------------+   thin dark outline so they stand clear
//
// The big numbers are smooth (anti-aliased) pictures of the Inter typeface,
// from clock_digits.h. Each layer is mixed into `light` - how bright every
// pixel is - and then the whole picture is put on the canvas.

#include <Arduino.h>
#include "clock_face.h"
#include "clock_digits.h"
#include "display.h"
#include "font.h"

// How bright each part is (0 = off, 255 = full white).
const uint8_t HOUR_LIGHT    = 50;    // faint: it's a background shape
const uint8_t MINUTES_LIGHT = 255;
const uint8_t DAY_LIGHT     = 130;
const uint8_t DATE_LIGHT    = 255;

// Where things go. A "baseline" is the line the numbers sit on.
const int HOUR_CENTER_X    = 31;
const int HOUR_BASELINE    = 66;   // below the bottom edge, so the hour runs off it
const int MINUTES_RIGHT    = 62;   // right edge of the minutes
const int MINUTES_BASELINE = 55;
const int DATE_LEFT        = 3;

// One brightness value (0-255) per pixel.
typedef uint8_t Layer[HEIGHT][WIDTH];

// Kept in PSRAM, like Images (see newImage() in display.h).
Layer& newLayer() { return *(Layer*)ps_calloc(1, sizeof(Layer)); }

// Brightness of every pixel, built up layer by layer.
Layer& light() { static Layer& layer = newLayer(); return layer; }

// How much of each pixel the minutes cover (0-255), so we can draw a dark
// outline around them before drawing them.
Layer& minutesCover() { static Layer& layer = newLayer(); return layer; }

// ---------------------------------------------------------------------------
// Smooth text
// ---------------------------------------------------------------------------

const SmoothGlyph& findSmoothGlyph(const SmoothGlyph* glyphs, int count, char character) {
  for (int i = 0; i < count; i++) {
    if (glyphs[i].character == character) return glyphs[i];
  }
  return glyphs[0];   // not found (shouldn't happen): use the first one
}

int smoothTextWidth(const SmoothGlyph* glyphs, int count, const char* text) {
  int width = 0;
  for (int i = 0; text[i] != '\0'; i++) {
    width += findSmoothGlyph(glyphs, count, text[i]).advance;
  }
  return width;
}

// Stamp `text` into `layer`: each pixel gets how much the text covers it.
// (x, baseline) is where the text starts, on the line it sits on.
void stampSmoothText(const SmoothGlyph* glyphs, int count, const char* text,
                     int x, int baseline, uint8_t layer[HEIGHT][WIDTH]) {
  for (int i = 0; text[i] != '\0'; i++) {
    const SmoothGlyph& glyph = findSmoothGlyph(glyphs, count, text[i]);
    for (int row = 0; row < glyph.height; row++) {
      for (int col = 0; col < glyph.width; col++) {
        int px = x + glyph.left + col;
        int py = baseline + glyph.top + row;
        if (px < 0 || py < 0 || px >= WIDTH || py >= HEIGHT) continue;   // off the panel
        uint8_t cover = glyph.coverage[row * glyph.width + col];
        layer[py][px] = max(layer[py][px], cover);
      }
    }
    x += glyph.advance;
  }
}

// ---------------------------------------------------------------------------
// The layers
// ---------------------------------------------------------------------------

// The hour, huge and faint, centered and running off the bottom.
void drawHour(int hour) {
  char text[4];
  snprintf(text, sizeof(text), "%d", hour);
  int width = smoothTextWidth(HOUR_DIGITS, HOUR_DIGITS_COUNT, text);
  stampSmoothText(HOUR_DIGITS, HOUR_DIGITS_COUNT, text,
                  HOUR_CENTER_X - width / 2, HOUR_BASELINE, light());
  // `light` was empty, so the cover becomes the brightness, scaled down.
  for (int y = 0; y < HEIGHT; y++) {
    for (int x = 0; x < WIDTH; x++) {
      light()[y][x] = light()[y][x] * HOUR_LIGHT / 255;
    }
  }
}

// The minutes, like ":09", bottom right, in front of the hour.
void drawMinutes(int minutes) {
  char text[4];
  snprintf(text, sizeof(text), ":%02d", minutes);
  int width = smoothTextWidth(MINUTE_DIGITS, MINUTE_DIGITS_COUNT, text);
  memset(minutesCover(), 0, sizeof(Layer));
  stampSmoothText(MINUTE_DIGITS, MINUTE_DIGITS_COUNT, text,
                  MINUTES_RIGHT - width, MINUTES_BASELINE, minutesCover());

  for (int y = 0; y < HEIGHT; y++) {
    for (int x = 0; x < WIDTH; x++) {
      // 1. Outline: darken pixels next to the minutes (look 1 pixel around).
      uint8_t nearby = 0;
      for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
          int nx = x + dx, ny = y + dy;
          if (nx >= 0 && ny >= 0 && nx < WIDTH && ny < HEIGHT) {
            nearby = max(nearby, minutesCover()[ny][nx]);
          }
        }
      }
      light()[y][x] = light()[y][x] * (255 - nearby) / 255;

      // 2. The minutes themselves: mix towards white by how much they cover.
      uint8_t cover = minutesCover()[y][x];
      light()[y][x] += (MINUTES_LIGHT - light()[y][x]) * cover / 255;
    }
  }
}

// ---------------------------------------------------------------------------
// The whole clock
// ---------------------------------------------------------------------------

void drawClock(const tm& now) {
  // 12-hour clock: 0 o'clock is shown as 12.
  int hour = now.tm_hour % 12;
  if (hour == 0) hour = 12;

  memset(light(), 0, sizeof(Layer));
  drawHour(hour);
  drawMinutes(now.tm_min);

  // Put the picture on the canvas (color() applies the color calibration).
  for (int y = 0; y < HEIGHT; y++) {
    for (int x = 0; x < WIDTH; x++) {
      uint8_t l = light()[y][x];
      canvas.drawPixel(x, y, color(l, l, l));
    }
  }

  // The day and date, in the bold panel font, on top.
  const char* days[]   = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
  const char* months[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                          "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
  char dateText[12];
  snprintf(dateText, sizeof(dateText), "%s %d", months[now.tm_mon], now.tm_mday);
  drawText(days[now.tm_wday], DATE_LEFT, 3, color(DAY_LIGHT, DAY_LIGHT, DAY_LIGHT));
  drawText(dateText, DATE_LEFT, 16, color(DATE_LIGHT, DATE_LIGHT, DATE_LIGHT));
}
