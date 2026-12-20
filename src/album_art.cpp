// album_art.cpp - downloading album covers and drawing them on the panel.
//
// Spotify offers most covers at 64x64 pixels - exactly our panel size -
// as a small JPEG file (about 3-5 KB). So the steps are:
//   1. download the JPEG file into memory
//   2. decode it into 64x64 pixel colors (the JPEGDEC library does this)
//   3. copy those pixels to the panel
//
// Some tracks (ones with a music video) only have a bigger, wide picture,
// e.g. 640x360. Those get shrunk while decoding and the middle square is kept.

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <JPEGDEC.h>
#include "album_art.h"
#include "spotify.h"
#include "display.h"

// Memory note: the board has two kinds of memory.
//   - Internal memory: fast but small. The LED panel and HTTPS both need it.
//   - PSRAM: 2 MB of slower extra memory.
// So the downloaded file and the JPEG decoder are only created while a
// cover is being downloaded, in PSRAM, and freed straight afterwards.

// Biggest JPEG we accept. 64x64 covers are ~3-5 KB; wide video pictures ~50 KB.
const int MAX_JPEG_SIZE = 300 * 1024;

// The decoded cover, one Pixel per position: coverPixels()[y][x].
// These are the cover's original colors; correction is applied when it's
// shown, so changes on the Calibrate page affect it straight away.
Image& coverPixels() { static Image& image = newImage(); return image; }

// ---------------------------------------------------------------------------
// Decoding
// ---------------------------------------------------------------------------

// Which part of the decoded image we keep: a square in the middle.
// For a normal 64x64 cover this is simply the whole image.
int squareSize = 64;   // width/height of the square, in decoded pixels
int squareLeft = 0;    // where the square starts
int squareTop  = 0;

// JPEGDEC decodes the image in small rectangles ("blocks") and calls this
// function for each one. We copy each block's pixels into coverPixels.
int saveDecodedBlock(JPEGDRAW* block) {
  for (int row = 0; row < block->iHeight; row++) {
    for (int col = 0; col < block->iWidth; col++) {
      // Position inside the middle square...
      int squareX = block->x + col - squareLeft;
      int squareY = block->y + row - squareTop;
      if (squareX < 0 || squareY < 0 || squareX >= squareSize || squareY >= squareSize) {
        continue;   // outside the square: not used
      }
      // ...scaled to a position on the 64x64 panel.
      int x = squareX * WIDTH / squareSize;
      int y = squareY * HEIGHT / squareSize;

      // The decoder gives colors in "RGB565" format: 5 bits red, 6 bits green,
      // 5 bits blue packed into 16 bits. Unpack them to 0-255 values.
      uint16_t pixel = block->pPixels[row * block->iWidth + col];
      coverPixels()[y][x].r = ((pixel >> 11) & 0x1F) * 255 / 31;
      coverPixels()[y][x].g = ((pixel >> 5)  & 0x3F) * 255 / 63;
      coverPixels()[y][x].b = ( pixel        & 0x1F) * 255 / 31;
    }
  }
  return 1;   // 1 = keep going
}

bool decodeJpeg(uint8_t* jpegFile, int fileSize) {
  // The decoder is big (~18 KB). Anything this size that's created with
  // "new" while running automatically goes into PSRAM on this board.
  JPEGDEC* jpeg = new JPEGDEC();

  bool worked = false;
  if (jpeg->openRAM(jpegFile, fileSize, saveDecodedBlock)) {
    // Big pictures: let the decoder shrink them (to 1/2, 1/4 or 1/8 size),
    // as long as the shorter side stays at least 64 pixels.
    int width = jpeg->getWidth();
    int height = jpeg->getHeight();
    int shortSide = min(width, height);
    int shrinkOption = 0;   // 0 = full size
    int shrinkBy = 1;
    if (shortSide >= 64 * 8)      { shrinkOption = JPEG_SCALE_EIGHTH;  shrinkBy = 8; }
    else if (shortSide >= 64 * 4) { shrinkOption = JPEG_SCALE_QUARTER; shrinkBy = 4; }
    else if (shortSide >= 64 * 2) { shrinkOption = JPEG_SCALE_HALF;    shrinkBy = 2; }

    // The middle square of the shrunk picture.
    squareSize = shortSide / shrinkBy;
    squareLeft = (width / shrinkBy - squareSize) / 2;
    squareTop  = (height / shrinkBy - squareSize) / 2;

    memset(coverPixels(), 0, sizeof(Image));   // start from black
    worked = jpeg->decode(0, 0, shrinkOption);
    jpeg->close();
  } else {
    Serial.println("Couldn't read the album art JPEG");
  }

  delete jpeg;   // give the memory back
  return worked;
}

// ---------------------------------------------------------------------------
// Downloading
// ---------------------------------------------------------------------------

// Covers are public pictures, so they're downloaded over plain HTTP
// instead of HTTPS. That skips the secure "handshake" - the step that
// sometimes fails when the Wi-Fi drops a few packets - and uses less memory.
// (Spotify's own API, which carries your login, always uses HTTPS.)
CoverResult downloadAlbumArt(const String& url) {
  String plainUrl = url;
  plainUrl.replace("https://", "http://");
  Serial.print("Downloading album art: ");
  Serial.println(plainUrl);

  WiFiClient client;
  HTTPClient http;
  int status = -1;
  for (int attempt = 1; attempt <= 2; attempt++) {
    http.begin(client, plainUrl);
    http.setConnectTimeout(10000);   // wait up to 10 s for the connection to open
    http.setTimeout(10000);          // and up to 10 s for the answer
    status = http.GET();
    if (status >= 0) break;   // got an answer

    Serial.print("Album art download failed (");
    Serial.print(HTTPClient::errorToString(status));
    Serial.print("), Wi-Fi signal: ");
    Serial.print(WiFi.RSSI());
    Serial.println(" dBm");
    http.end();
    if (attempt == 1) {
      Serial.println("Trying again...");
      delay(300);
    }
  }
  if (status < 0) {
    return COVER_TRY_AGAIN;   // connection problem, not a problem with the picture
  }

  if (status != 200) {
    Serial.print("Album art download failed, status ");
    Serial.println(status);
    http.end();
    return COVER_UNUSABLE;
  }

  // The server tells us the file size before sending it.
  int fileSize = http.getSize();
  if (fileSize <= 0 || fileSize > MAX_JPEG_SIZE) {
    Serial.print("Unexpected album art size: ");
    Serial.println(fileSize);
    http.end();
    return COVER_UNUSABLE;
  }

  // Make room for the file in PSRAM (ps_malloc = "PSRAM memory allocate").
  uint8_t* jpegFile = (uint8_t*)ps_malloc(fileSize);
  if (jpegFile == nullptr) {
    Serial.println("Not enough memory for the album art");
    http.end();
    return COVER_TRY_AGAIN;
  }

  // Read the whole file.
  WiFiClient* download = http.getStreamPtr();
  download->setTimeout(5000);   // wait up to 5 seconds for the data
  int received = download->readBytes(jpegFile, fileSize);
  http.end();

  CoverResult result;
  if (received != fileSize) {
    Serial.println("Album art download was cut short");
    result = COVER_TRY_AGAIN;
  } else if (decodeJpeg(jpegFile, fileSize)) {
    result = COVER_OK;
  } else {
    Serial.println("Couldn't decode the album art");
    result = COVER_UNUSABLE;
  }

  free(jpegFile);   // give the memory back
  return result;
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void makeAlbumArtImage(Image& image) {
  for (int y = 0; y < HEIGHT; y++) {
    for (int x = 0; x < WIDTH; x++) {
      Pixel p = coverPixels()[y][x];
      image[y][x] = correctedPixel(p.r, p.g, p.b);
    }
  }
}
