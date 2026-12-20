// spotify.h - talking to Spotify.
//
// How Spotify login works here:
//   1. The setup page links to Spotify's login page (spotifyLoginLink()).
//   2. After you log in, Spotify sends your browser to our small "bounce"
//      page on GitHub Pages, with a one-time "code" in the address.
//      (Spotify only sends you to secure https:// pages, which the display
//      can't host itself - that's why the bounce page exists.)
//   3. The bounce page passes you straight on to the display's
//      /spotify/callback page, code included. There,
//      connectSpotifyAccount() trades the code for a "refresh token",
//      which is saved and lets the board stay logged in from then on.
//   4. Every hour, the board uses the refresh token to get a fresh
//      "access token", which is what's actually sent with each request.

#pragma once
#include <Arduino.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>

// Where Spotify sends you after logging in (the bounce page).
extern const char* REDIRECT_URI;

// Get ready for logging in. Call once, after Wi-Fi is connected.
void prepareSpotifyLogin();

// The address of Spotify's login page for our app.
String spotifyLoginLink();

// Finish logging in with the code and state Spotify sent back.
// Returns true on success. On failure, `problem` says what went wrong.
bool connectSpotifyAccount(const String& code, const String& state, String& problem);

// True once a Spotify account has been connected.
bool isSpotifyConnected();

// Forget the Spotify login (the display stops checking what's playing).
void disconnectSpotifyAccount();

// What's playing right now.
struct NowPlaying {
  bool isPlaying = false;   // false if paused or nothing is playing
  String trackName;
  String artistName;
  String albumArtUrl;       // address of the album cover (64x64 JPEG)
};

// Ask Spotify what's playing. Returns false if the request failed.
bool getNowPlaying(NowPlaying& result);

// Start a secure (HTTPS) web request that checks the server is genuine.
// Also used to download album covers.
void startSecureRequest(HTTPClient& http, WiFiClientSecure& client, const String& url);
