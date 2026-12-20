// calibration.h - the color calibration screen.
//
// While the Calibrate page (http://albumart.local/calibrate) is open, the
// panel shows a test pattern (or the current album cover) instead of the
// usual screens, and updates as you move the sliders.

#pragma once

// A slider moved: show the calibration screen with the new settings.
// showCover = true shows the current album cover instead of the test pattern.
void previewCalibration(bool showCover);

// Leave the calibration screen (after Save or Cancel).
void stopCalibrating();

// True while the calibration screen is showing. Turns itself off (and goes
// back to the saved settings) if the page is left alone for 5 minutes.
bool isCalibrating();

// Redraw the calibration screen if something changed. Call from loop().
void updateCalibrationScreen();
