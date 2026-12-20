// album_art.h - downloading album covers and drawing them on the panel.

#pragma once
#include <Arduino.h>
#include "display.h"

// What happened when downloading a cover.
enum CoverResult {
  COVER_OK,          // downloaded and ready to show
  COVER_TRY_AGAIN,   // the connection dropped; worth trying again soon
  COVER_UNUSABLE,    // the picture itself can't be used (too big, broken, ...)
};

// Download a cover image (a JPEG) from the web and decode it into pixels.
// Doesn't draw anything yet.
CoverResult downloadAlbumArt(const String& url);

// Put the most recently downloaded cover, color-corrected for the panel,
// into `image`. Doesn't draw anything yet.
void makeAlbumArtImage(Image& image);
