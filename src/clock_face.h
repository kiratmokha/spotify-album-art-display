// clock_face.h - the clock shown when nothing is playing.

#pragma once
#include <time.h>

// Draw the clock for the given time on the canvas. Then call showFrame()
// or fadeToFrame() to put it on the panel.
void drawClock(const tm& now);
