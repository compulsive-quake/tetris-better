// The "Mods" tab at the top of the game's main menu, and the window it opens: which mods are installed, and do they run?
#include "loader.h"
#include "style.h"

static CRITICAL_SECTION g_cs; // game thread (frame) against the presenting and window threads
struct Lock { Lock() { EnterCriticalSection(&g_cs); } ~Lock() { LeaveCriticalSection(&g_cs); } };

static bool g_open;            // the window is open
static bool g_window;          // the picture shows the window (also while it fades out), not the tab
static bool g_dirty, g_hot;    // paint again / the pointer is on the tab
static volatile bool g_block;
static float g_tab, g_fade;    // 0 away ... 1 in place
static int g_pick, g_top;      // selected mod, first one in view
static volatile LONG g_click;  // buttons made from clicks, for the next frame

// --- when the main menu waits for a choice --------------------------------------------------------
static volatile LONG g_frame, g_choosing = -100;
static void *(*orig_Choose)(uint8_t *menu, void *result, int *event); // events: -3 enter, -4 leave, 0 every frame
static void *hk_Choose(uint8_t *menu, void *result, int *event) {
    if (*event == 0 && !menu[0x290]) { // the same conditions under which it looks at the buttons
        uint8_t *popup = ((uint8_t * (*)(void *)) RVA(0x463450))(menu + 0x2b8);
        if (!popup || (popup[0x30] & 1)) g_choosing = g_frame;
    }
    return orig_Choose(menu, result, event);
}
static bool main_menu() { return g_frame - g_choosing <= 2; }
bool menu_install() {
    InitializeCriticalSection(&g_cs);
    return code_is(0x32cfd0, "\x48\x89\x74\x24\x10\x48\x89\x7c\x24\x20\x55\x48\x8b\xec", 14) && hook(0x32cfd0, 14, (void *)hk_Choose, (void **)&orig_Choose);
}

// --- places, in 1920x1080 units -------------------------------------------------------------------
enum { ROWS = 6 };
static const Box WINDOW = {210, 152, 1500, 800}, SHEET = {846, 264, 814, 560}, BACK = {1390, 850, 270, 78};
static Box row_box(int i) { return {260, 264 + i * 94.f, 556, 86}; }
static bool in(const Box &b, float x, float y) { return x >= b.x && y >= b.y && x < b.x + b.w && y < b.y + b.h; }
static const Box TAB = {1420, 0, 500, 96}; // where a click counts

static void sound(const char *name) { if (*(void **)RVA(0x1ecfa90)) ((void (*)(const char *))RVA(0x29ea60))(name); }
static void pick(int i) {
    if (i < 0 || i >= g_mod_count) return;
    g_pick = i; g_dirty = true;
    if (g_pick < g_top) g_top = g_pick;
    if (g_pick >= g_top + ROWS) g_top = g_pick - ROWS + 1;
}
bool menu_mouse(float x, float y, int what) {
    Lock l;
    if (!g_open) {
        bool hot = g_tab > 0.5f && !g_window && in(TAB, x, y);
        if (hot != g_hot) { g_hot = hot; g_dirty = true; }
        if (hot && what == TB_MOUSE_DOWN) { InterlockedOr(&g_click, KEY_MODS); return true; }
        return g_block; // a click that closed the window ends here too
    }
    if (what == TB_MOUSE_RIGHT || (what == TB_MOUSE_DOWN && (in(BACK, x, y) || !in(WINDOW, x, y)))) InterlockedOr(&g_click, TB_B);
    else if (what == TB_MOUSE_DOWN) for (int i = 0; i < ROWS && g_top + i < g_mod_count; i++) if (in(row_box(i), x, y) && g_top + i != g_pick) {
        InterlockedOr(&g_click, KEY_MODS << 1); // for the sound: only the game's thread may play one
        pick(g_top + i);
    }
    return true;
}

static uint32_t presses(uint32_t held) { // new ones, and auto-repeat for up and down
    static uint32_t last;
    static DWORD next;
    uint32_t k = held & ~last, dirs = held & (TB_UP | TB_DOWN);
    DWORD now = GetTickCount();
    if (k & dirs) next = now + 350;
    else if (dirs && (int)(now - next) >= 0) { k |= dirs; next = now + 90; }
    last = held;
    return k;
}
static void approach(float &v, bool on, float step) { v += on ? step : -step; if (v < 0) v = 0; if (v > 1) v = 1; }

void menu_frame() {
    InterlockedIncrement(&g_frame);
    bool there = main_menu(), others = mods_want_input();
    uint32_t held = input_held(), k = presses(held);
    Lock l;
    k |= (uint32_t)InterlockedExchange(&g_click, 0);
    if (!g_open) {
        if (there && !others && g_tab > 0.5f && !g_block && (k & (TB_Y | KEY_MODS))) {
            g_open = g_window = g_dirty = true; g_hot = false;
            sound("se_sys02_decide");
        }
    } else if (!there) g_open = false;
    else {
        if (k & KEY_MODS << 1) sound("se_sys05_cursor");
        if ((k & (TB_UP | TB_DOWN)) && g_mod_count > 1) { pick((g_pick + (k & TB_UP ? g_mod_count - 1 : 1)) % g_mod_count); sound("se_sys05_cursor"); }
        if (k & (TB_A | TB_B | TB_Y | TB_START | KEY_MODS)) { g_open = false; sound("se_sys03_cancel"); }
    }
    approach(g_fade, g_open, 0.125f);
    if (g_window && !g_open && g_fade == 0) { g_window = false; g_dirty = true; }
    approach(g_tab, there && !others && !g_window, 0.07f);
    static bool pad;
    if (pad != !!input_is_pad()) { pad = !pad; g_dirty = true; } // other button names
    g_block = g_open || (g_block && (held || input_mouse_down())); // after closing, stay deaf until everything is up
}
bool menu_blocks() { return g_block; }
bool menu_visible() { return g_window ? g_fade > 0 : g_tab > 0; }
bool menu_take_dirty() { Lock l; bool d = g_dirty; g_dirty = false; return d; }
void menu_motion(float *x, float *y, float *alpha) {
    Lock l;
    float t = 1 - g_tab;
    if (g_window) *alpha = g_fade;
    else { *x = 560 * t * t; *y = -34 * t * t; } // along the ribbon
}

// --- pictures -------------------------------------------------------------------------------------
// The main menu's family: the "MAIN MENU" ribbon runs from FLAME_1 to FLAME_2 (measured), its title is cream with red ink.
enum : uint32_t { FLAME_1 = 0xffff1e13, FLAME_2 = 0xffff6a19, RED_INK = 0xffc4000c, DARK_INK = 0xff8c0a00, CREAM = 0xffffffd2, SUN = 0xfffff000,
                  PAPER_LINE = 0xffe3d6cd, SOFT = 0xff8a7a72, GOOD = 0xff27a22d, GOOD_INK = 0xff0b5c14, BAD = 0xffe0202c, BAD_INK = 0xff7c0410 };

static void caption(const wchar_t *s, Box b, float size, uint32_t colour = WHITE, Align al = CENTER) { ui_caption(s, b, size, colour, al, DARK_INK); }
static void title(const wchar_t *s, float x, float y, float w, float h, float size) { cv_text(s, x, y, w, h, size, CREAM, LEFT, RED_INK, size * .3f, WHITE, size * .5f); }
static void key(const wchar_t *k, float x, float cy, float size) {
    float w = cv_text_width(k, size) + size * .9f, h = size * 1.6f;
    if (w < h) w = h;
    cv_rect(x, cy - h / 2, w, h, WHITE, h * .28f);
    cv_frame(x + 2.5f, cy - h / 2 + 2.5f, w - 5, h - 5, DARK_INK, h * .22f, 3.5f);
    cv_text(k, x, cy - h / 2, w, h, size, DARK_INK, CENTER);
}
// A plug-in piece: four blocks, one of them yellow and not quite in place yet
static void piece(float x, float y, float s) {
    static const float at[4][2] = {{0, 1}, {1, 1}, {2, 1}, {1.12f, -.16f}};
    for (int pass = 0; pass < 3; pass++) for (int i = 0; i < 4; i++) {
        float bx = x + at[i][0] * s, by = y + at[i][1] * s;
        if (pass == 0) cv_rect(bx - s * .22f, by - s * .22f, s * 1.44f, s * 1.44f, WHITE, s * .2f);
        else if (pass == 1) cv_rect(bx - s * .1f, by - s * .1f, s * 1.2f, s * 1.2f, DARK_INK, s * .12f);
        else {
            cv_grad(bx + s * .04f, by + s * .04f, s * .92f, s * .92f, i == 3 ? 0xfffffb66 : 0xff63d8ff, i == 3 ? 0xffffb400 : 0xff0f8fe6);
            cv_frame(bx + s * .3f, by + s * .3f, s * .4f, s * .4f, 0x70ffffff, 0, s * .09f);
        }
    }
}
static void dot(float cx, float cy, float r, ModState s) {
    cv_ellipse(cx, cy, r + 7, r + 7, WHITE); cv_ellipse(cx, cy, r + 3, r + 3, s == MOD_RUNNING ? GOOD_INK : BAD_INK);
    cv_ellipse(cx, cy, r, r, s == MOD_RUNNING ? 0xff58dc4a : 0xffff5a50);
    float k = r / 10;
    if (s == MOD_RUNNING) cv_path("M-5 0 L-1.5 4 L5.5 -4.5", cx, cy, k, 0, 0, WHITE, 3.4f);
    else cv_path("M0 -6 L0 1 M0 5 L0 5.4", cx, cy, k, 0, 0, WHITE, 3.6f);
}
static void mod_icon(const Mod &m, float x, float y, float size) {
    if (m.icon[0]) { cv_image(m.icon, x, y, size, size); return; }
    float s = size * .235f;
    piece(x + (size - 3 * s) / 2, y + (size - 2 * s) / 2, s);
}
static int wrap(const wchar_t *s, float x, float y, float w, float size, float line, uint32_t c, int most) { // returns the lines used
    wchar_t b[160] = L"";
    int n = 0, len = 0;
    while (n < most) {
        while (*s == L' ') s++;
        int word = 0;
        while (s[word] && s[word] != L' ' && word < 60) word++;
        wchar_t t[160];
        swprintf(t, 160, L"%ls%ls%.*ls", b, len ? L" " : L"", word, s);
        if (word && len + word < 90 && (!len || cv_text_width(t, size) <= w)) { wcscpy(b, t); len = (int)wcslen(b); s += word; if (*s) continue; }
        if (n == most - 1 && *s) wcscat(b, L" ...");
        if (len) cv_text(b, x, y + n++ * line, w, line, size, c, LEFT);
        b[0] = 0; len = 0;
        if (!*s) break;
    }
    return n;
}

static void draw_tab() { // the title ribbon's little sister, coming in from the other side
    bool pad = input_is_pad();
    cv_tilt(-4, 1920, 44);
    static const char RIBBON[] = "M0 0 H620 V76 H0 L34 38 Z";
    float x = 1436, y = 8;
    cv_path(RIBBON, x + 5, y + 8, 1, 0x50301008, 0x50301008, 0x50301008, 8);
    cv_path(RIBBON, x, y, 1, FLAME_2, FLAME_1, WHITE, 14);
    cv_path(RIBBON, x, y, 1, g_hot ? 0xffff9a30 : FLAME_2, g_hot ? 0xffff4a20 : FLAME_1, 0, 0);
    cv_dots(x + 42, y, 600, 76, .3f);
    piece(x + 62, y + 21, 23);
    cv_text(L"Mods", x + 150, y, 170, 76, 56, g_hot ? SUN : CREAM, LEFT, RED_INK, 17, WHITE, 28);
    wchar_t n[16];
    int bad = 0;
    for (int i = 0; i < g_mod_count; i++) bad += g_mods[i].state != MOD_RUNNING;
    swprintf(n, 16, L"%d", g_mod_count);
    cv_ellipse(x + 336, y + 38, 27, 27, WHITE); cv_ellipse(x + 336, y + 38, 22, 22, bad ? BAD : 0xffffc800);
    cv_text(n, x + 306, y + 8, 60, 60, 32, WHITE, CENTER, DARK_INK, 8);
    key(pad ? L"Y" : L"M", x + 384, y + 38, 30);
    cv_level();
}
static void draw_row(int i, const Mod &m, bool on) {
    Box b = row_box(i);
    cv_rect(b.x + 5, b.y + 6, b.w, b.h, 0x40400800);
    cv_rect(b.x, b.y, b.w, b.h, on ? SELECT_FRAME : WHITE);
    float e = on ? 7 : 4;
    if (on) { cv_rect(b.x + 5, b.y + 5, b.w - 10, b.h - 10, DARK_INK); cv_grad(b.x + e, b.y + e, b.w - 2 * e, b.h - 2 * e, 0xffff9440, 0xffff3a1c); cv_dots(b.x + e, b.y + e, b.w - 2 * e, b.h - 2 * e, .35f); }
    else cv_rect(b.x + e, b.y + e, b.w - 2 * e, b.h - 2 * e, 0xffb93222);
    mod_icon(m, b.x + 16, b.y + 9, 68);
    caption(m.name, {b.x + 102, b.y, b.w - 180, b.h}, 38, on ? SELECT_TEXT : WHITE, LEFT);
    dot(b.x + b.w - 44, b.y + b.h / 2, 14, m.state);
}
static void draw_sheet(const Mod &m) {
    const Box &b = SHEET;
    cv_rect(b.x + 6, b.y + 7, b.w, b.h, 0x40400800);
    cv_rect(b.x, b.y, b.w, b.h, WHITE);
    cv_frame(b.x + 9, b.y + 9, b.w - 18, b.h - 18, 0xffff8a5c, 0, 4, true);
    mod_icon(m, b.x + 36, b.y + 34, 190);
    float x = b.x + 256, w = b.w - 296;
    ui_caption(m.name, {x, b.y + 36, w, 72}, 54, WHITE, LEFT, RED_INK);
    wchar_t t[160] = L"";
    if (m.version[0]) swprintf(t, 160, L"Version %ls", m.version);
    if (m.author[0]) { if (t[0]) wcscat(t, L"  by "); else wcscpy(t, L"By "); wcscat(t, m.author); }
    if (t[0]) cv_text(t, x, b.y + 112, w, 40, 30, SOFT, LEFT);
    bool ok = m.state == MOD_RUNNING;
    const wchar_t *s = ok ? L"Running" : L"Not running";
    float pw = cv_text_width(s, 30) + 86;
    cv_rect(x, b.y + 166, pw, 52, ok ? GOOD : BAD, 26);
    dot(x + 27, b.y + 192, 12, m.state);
    cv_text(s, x + 56, b.y + 166, pw - 56, 52, 30, WHITE, LEFT);
    cv_rect(b.x + 40, b.y + 246, b.w - 80, 3, PAPER_LINE);
    float y = b.y + 266;
    if (!ok) y += 42 * wrap(m.error, b.x + 42, y, b.w - 84, 32, 42, BAD, 3) + 14;
    wrap(m.about[0] ? m.about : ok ? L"This mod has no description." : L"", b.x + 42, y, b.w - 84, 32, 42, m.about[0] ? NOTE_TEXT : SOFT, ok ? 6 : 3);
}
static void draw_window() {
    cv_rect(0, 0, 1920, 1080, 0x98240400);
    const Box &w = WINDOW;
    cv_rect(w.x, w.y, w.w, w.h, WHITE); cv_rect(w.x + 10, w.y + 10, w.w - 20, w.h - 20, DARK_INK);
    Box f = {w.x + 14, w.y + 14, w.w - 28, w.h - 28};
    cv_grad(f.x, f.y, f.w, f.h, 0xffff7a22, 0xfff52414);
    for (int j = 0; j * 11 < f.h - 6; j++) { // the game's halftone: dots grow towards the bottom
        float r = 7 * ((j * 11 + 5) / f.h - .1f) / .9f;
        if (r > .6f) for (float x = f.x + (j % 2 ? 17 : 6); x < f.x + f.w - 5; x += 22) cv_ellipse(x, f.y + j * 11 + 5, r, r, 0xa0c8140c);
    }
    // title: burst, piece and ribbon over the edge of the window, like the menu's own
    cv_path("M92 -6 L112 42 L160 12 L152 62 L214 62 L170 98 L206 142 L148 132 L132 184 L96 144 L52 178 L54 128 L-6 130 L38 92 L2 48 L62 56 Z", 118, 50, 1, 0xffffff40, 0xffffd200, 0xffff3a1c, 14);
    cv_tilt(-4, 210, 170);
    static const char RIBBON[] = "M0 0 H560 L528 50 L560 100 H0 Z";
    cv_path(RIBBON, 176, 116, 1, 0x50301008, 0x50301008, 0x50301008, 8);
    cv_path(RIBBON, 170, 106, 1, FLAME_1, FLAME_1, WHITE, 16);
    cv_path(RIBBON, 170, 106, 1, 0xffff5a1c, FLAME_1, 0, 0); cv_dots(170, 106, 520, 100, .35f);
    piece(206, 134, 32);
    title(L"MODS", 336, 98, 340, 116, 92);
    cv_level();
    wchar_t t[80];
    swprintf(t, 80, g_mod_count == 1 ? L"%d mod installed" : L"%d mods installed", g_mod_count);
    if (g_mod_count) caption(t, {1000, 176, 660, 70}, 38, WHITE, RIGHT);

    if (!g_mod_count) {
        Box b = {260, 264, 1400, 560};
        cv_rect(b.x + 6, b.y + 7, b.w, b.h, 0x40400800); cv_rect(b.x, b.y, b.w, b.h, WHITE);
        cv_frame(b.x + 9, b.y + 9, b.w - 18, b.h - 18, 0xffff8a5c, 0, 4, true);
        piece(960 - 87, 360, 58);
        ui_caption(L"No Mods Yet", {b.x, 530, b.w, 90}, 66, WHITE, CENTER, RED_INK);
        cv_text(L"Put each mod's folder into the \"mods\" folder of the game,", b.x, 640, b.w, 44, 34, NOTE_TEXT, CENTER);
        cv_text(L"then start the game again.", b.x, 684, b.w, 44, 34, NOTE_TEXT, CENTER);
    } else {
        for (int i = 0; i < ROWS && g_top + i < g_mod_count; i++) draw_row(i, g_mods[g_top + i], g_top + i == g_pick);
        if (g_top > 0) cv_path("M0 16 L18 0 L36 16 Z", 520, 240, 1, SUN, SUN, DARK_INK, 8);
        if (g_top + ROWS < g_mod_count) cv_path("M0 0 L18 16 L36 0 Z", 520, 832, 1, SUN, SUN, DARK_INK, 8);
        draw_sheet(g_mods[g_pick]);
    }
    bool pad = input_is_pad();
    swprintf(t, 80, L"Mod Loader %ls", LOADER_VERSION);
    caption(t, {262, 862, 500, 56}, 28, 0xffffe3c8, LEFT);
    if (g_mod_count > 1) { key(L"\x2191\x2193", 846, 889, 30); caption(L"Choose", {928, 861, 260, 56}, 36, WHITE, LEFT); }
    ui_button(BACK, L"");
    key(pad ? L"B" : L"Esc", BACK.x + (pad ? 52 : 36), BACK.y + 39, 26);
    ui_caption(L"Back", {BACK.x + (pad ? 106 : 110), BACK.y, 160, 78}, 44, SELECT_TEXT, LEFT);
}
void menu_draw() {
    Lock l;
    cv_clear(0);
    if (g_window) draw_window(); else draw_tab();
}
