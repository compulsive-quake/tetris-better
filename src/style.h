#pragma once
// The menus' look as code. Colours marked "game" were measured in the game (patch 1.34) or read from its layout
// files; the others are ours, chosen to sit well next to them. docs/art-style.md explains when to use which.
#include "canvas.h"

enum : uint32_t {
    INK = 0xff8a0039,           // game: outline of every caption and window
    WHITE = 0xffffffff,         // game: captions, window edge
    SELECT_TEXT = 0xffffff00,   // game: caption of the selected item, OK button
    SELECT_FRAME = 0xffffe600,  // game: frame of the selected panel
    WINDOW_TOP = 0xffff5881, WINDOW_BOTTOM = 0xffff2258, WINDOW_DOT = 0xffcf1d3f, // game
    BUTTON_TOP = 0xffea5f92, BUTTON_BOTTOM = 0xffe73373, BUTTON_DOT = 0xfff5adc7, // game
    RIBBON = 0xffec154c,        // game: "MULTIPLAYER"
    NOTE_PAPER = 0xffffffff, NOTE_TEXT = 0xff3c3c3c, // game: explanation strip
    PROMPT_INK = 0xff666666,    // game: outline of "Back", "OK" at the bottom
    ROW_ON_TOP = 0xffff86ae, ROW_ON_BOTTOM = 0xfff0336e, // ours: selected list row
    SHELF = 0xff5e0a26,         // ours: dark inset
    SHADOW = 0x50400018,        // ours: hard drop shadow, never blurred
    SKY_TOP = 0xff3fc4ff, SKY_BOTTOM = 0xffbdf0ff, // ours: full-screen backdrop
};
// Per player 1..4
static const uint32_t PLAYER_ROW[4] = {0xff817ac4, 0xffe05b6e, 0xff889135, 0xffe38d25};  // game: rows of the player window
static const uint32_t PLAYER_GLOW[4] = {0xff01cfff, 0xffff84a7, 0xff38d700, 0xfffdd200}; // game: outer outline of "1P"
static const uint32_t PLAYER_INK[4] = {0xff0087c6, 0xffed0d4b, 0xff019322, 0xffc97100};  // game: inner outline of "1P"
static const uint32_t PLAYER_BAND[4] = {0xff1e9be8, 0xfff0466e, 0xff3cae34, 0xffeb9a10}; // ours: name bands
static const uint32_t PLAYER_DARK[4] = {0xff0a4a8c, 0xff8a0039, 0xff145a14, 0xff7a3c00}; // ours: outline on those bands

struct Box { float x, y, w, h; };
void ui_caption(const wchar_t *s, Box b, float size, uint32_t colour = WHITE, Align al = CENTER, uint32_t ink = INK);
void ui_dim();                                                  // darkens what is behind a pop-up
void ui_window(Box b, bool shadow = false);                      // the game's pop-ups have no shadow; on a bright full screen it helps
void ui_row(Box b, bool selected, uint32_t fill);
void ui_button(Box b, const wchar_t *s, bool hot = false, bool usable = true, float size = 54);
void ui_player_label(int player, Box b, float size);            // "1P" in its colours; player 0..3
void ui_note(Box b, const wchar_t *s, float size = 34);         // white paper strip with a dashed edge
void ui_prompt(const wchar_t *key, const wchar_t *meaning, float x, float y); // key cap and what it does; y is the middle
void ui_backdrop(const wchar_t *title, const wchar_t *right);   // full screen: sky, rays, tilted ribbon
void ui_sunburst(float cx, float cy, uint32_t top, uint32_t bottom, float w, float h);
