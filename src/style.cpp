#include "style.h"
#include <math.h>
#include <stdio.h>

void ui_caption(const wchar_t *s, Box b, float size, uint32_t colour, Align al, uint32_t ink) {
    cv_text(s, b.x, b.y, b.w, b.h, size, colour, al, ink, size * 0.17f + 3);
}
// The game's halftone: dots on a diagonal grid of 22 units that grow towards the bottom.
static void halftone(Box b, uint32_t c, float from, float to) {
    for (int j = 0; j * 11 < b.h - 6; j++) {
        float t = (j * 11 + 5) / b.h, r = 7.f * (t - from) / (to - from);
        if (r < 0.6f) continue;
        if (r > 7) r = 7;
        for (float x = b.x + (j % 2 ? 17 : 6); x < b.x + b.w - 5; x += 22) cv_ellipse(x, b.y + j * 11 + 5, r, r, c);
    }
}
void ui_dim() { cv_rect(0, 0, 1920, 1080, 0x90300014); }
void ui_window(Box b, bool shadow) {
    if (shadow) cv_rect(b.x + 10, b.y + 12, b.w, b.h, SHADOW);
    cv_rect(b.x, b.y, b.w, b.h, WHITE);
    cv_rect(b.x + 10, b.y + 10, b.w - 20, b.h - 20, INK);
    Box in = {b.x + 14, b.y + 14, b.w - 28, b.h - 28};
    cv_grad(in.x, in.y, in.w, in.h, WINDOW_TOP, WINDOW_BOTTOM);
    halftone(in, (WINDOW_DOT & 0xffffff) | 0xb0000000, 0.1f, 1);
}
void ui_row(Box b, bool selected, uint32_t fill) {
    cv_rect(b.x, b.y, b.w, b.h, WHITE);
    Box in = {b.x + 4, b.y + 4, b.w - 8, b.h - 8};
    if (selected) { cv_grad(in.x, in.y, in.w, in.h, ROW_ON_TOP, ROW_ON_BOTTOM); cv_dots(in.x, in.y, in.w, in.h, 0.35f); }
    else cv_rect(in.x, in.y, in.w, in.h, fill);
}
void ui_button(Box b, const wchar_t *s, bool hot, bool usable, float size) {
    cv_rect(b.x + 6, b.y + 7, b.w, b.h, 0x60400018);
    cv_rect(b.x, b.y, b.w, b.h, WHITE);
    cv_rect(b.x + 8, b.y + 8, b.w - 16, b.h - 16, usable ? INK : 0xff8a6a74);
    Box in = {b.x + 12, b.y + 12, b.w - 24, b.h - 24};
    cv_grad(in.x, in.y, in.w, in.h, usable ? (hot ? 0xffff7aa8 : BUTTON_TOP) : 0xffc09aa6, usable ? (hot ? 0xffff2c74 : BUTTON_BOTTOM) : 0xffa07c88);
    if (usable) for (int j = 0; j * 8 < in.h - 4; j++) for (float x = in.x + (j % 2 ? 12 : 4); x < in.x + in.w - 3; x += 16) cv_ellipse(x, in.y + j * 8 + 4, 2.6f, 2.6f, 0xa0f5adc7);
    ui_caption(s, b, size, usable ? SELECT_TEXT : 0xffe8d8de);
}
void ui_player_label(int p, Box b, float size) {
    static const wchar_t *const N[4] = {L"1P", L"2P", L"3P", L"4P"};
    cv_text(N[p & 3], b.x, b.y, b.w, b.h, size, WHITE, CENTER, PLAYER_INK[p & 3], size * 0.16f, PLAYER_GLOW[p & 3], size * 0.34f);
}
void ui_note(Box b, const wchar_t *s, float size) {
    cv_rect(b.x, b.y, b.w, b.h, NOTE_PAPER);
    cv_frame(b.x + 5, b.y + 5, b.w - 10, b.h - 10, 0xff8c8488, 0, 4, true);
    cv_text(s, b.x + 34, b.y, b.w - 68, b.h, size, NOTE_TEXT, LEFT);
}
void ui_prompt(const wchar_t *key, const wchar_t *meaning, float x, float y) {
    float cap = cv_text_width(key, 28) + 28;
    if (cap < 48) cap = 48;
    cv_rect(x, y - 24, cap, 48, WHITE, 12); cv_frame(x + 2, y - 22, cap - 4, 44, PROMPT_INK, 10, 4);
    cv_text(key, x, y - 24, cap, 48, 28, PROMPT_INK, CENTER);
    cv_text(meaning, x + cap + 12, y - 24, cv_text_width(meaning, 34) + 20, 48, 34, WHITE, LEFT, PROMPT_INK, 9);
}
void ui_sunburst(float cx, float cy, uint32_t top, uint32_t bottom, float w, float h) {
    cv_grad(0, 0, w, h, top, bottom);
    for (int i = 0; i < 16; i++) {
        float t = i * 0.3927f, u = t + 0.196f, r = w + h;
        char p[160];
        snprintf(p, sizeof p, "M%d %d L%d %d L%d %d Z", (int)cx, (int)cy, (int)(cx + r * cosf(t)), (int)(cy + r * sinf(t)), (int)(cx + r * cosf(u)), (int)(cy + r * sinf(u)));
        cv_path(p, 0, 0, 1, 0x38ffffff, 0x38ffffff, 0, 0);
    }
}
void ui_backdrop(const wchar_t *title, const wchar_t *right) {
    ui_sunburst(960, 620, SKY_TOP, SKY_BOTTOM, 1920, 1080);
    cv_tilt(-3.5f, 0, 130);
    cv_rect(-60, 78, 1120, 128, 0x40000000); cv_rect(-60, 64, 1120, 128, WHITE);
    cv_grad(-60, 74, 1110, 108, RIBBON, 0xffff5e8e); cv_dots(-60, 74, 1110, 108, 0.45f);
    cv_text(title, 60, 60, 960, 130, 88, WHITE, LEFT, INK, 24, WHITE, 38);
    cv_level();
    if (right) cv_text(right, 1080, 66, 780, 70, 44, WHITE, RIGHT, INK, 12);
}
