// font.h - a bold font made for LED panels (see font.cpp).
// Draws on the canvas (see display.h); call showFrame() afterwards.

#pragma once
#include <Arduino.h>

const int FONT_HEIGHT = 10;   // every letter is 10 pixels tall
const int LETTER_GAP  = 1;    // pixels between letters

// How many pixels wide `text` will be.
int textWidth(const char* text);

// Draw `text` with its top-left corner at (x, y).
// Returns the x where the next text would start (handy for mixing colors).
int drawText(const char* text, int x, int y, uint16_t textColor);

// Draw `text` centered left-to-right, with its top at y.
void drawCenteredText(const char* text, int y, uint16_t textColor);
