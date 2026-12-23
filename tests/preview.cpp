// Draws the tab and the window without the game: see preview.py
#include "../src/menu.cpp"
#include <stdarg.h>
#include <stdlib.h>
uint8_t *g_base; wchar_t g_dir[260], g_mods_dir[300]; Mod g_mods[MAX_MODS]; int g_mod_count;
static int g_pad = 1;
void logf(const char *f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); puts(""); }
int code_is(uint32_t, const void *, int) { return 1; }
int hook(uint32_t, int, void *, void **) { return 1; }
uint32_t input_held() { return 0; }
int input_is_pad() { return g_pad; }
bool input_mouse_down() { return false; }
bool mods_want_input() { return false; }
static void save(const char *name, int w = 1920, int h = 1080) {
    canvas_size(w, h);
    LARGE_INTEGER a, b, f; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a);
    canvas_draw(menu_draw, 1920, 1080);
    QueryPerformanceCounter(&b);
    printf("%s %dx%d painted in %.1f ms\n", name, w, h, (b.QuadPart - a.QuadPart) * 1000. / f.QuadPart);
    char p[99]; snprintf(p, 99, "%s.raw", name);
    FILE *o = fopen(p, "wb"); int s[2] = {w, h}; fwrite(s, 4, 2, o); fwrite(g_px, 4, w * h, o); fclose(o);
}
static void add(const wchar_t *n, const wchar_t *v, const wchar_t *a, const wchar_t *d, const wchar_t *icon, const wchar_t *err) {
    Mod &m = g_mods[g_mod_count++];
    wcscpy(m.name, n); wcscpy(m.version, v); wcscpy(m.author, a); wcscpy(m.about, d); wcscpy(m.icon, icon); wcscpy(m.error, err);
    m.state = err[0] ? MOD_FAILED : MOD_RUNNING;
}
int wmain(int, wchar_t **v) { // game folder, icon
    wcscpy(g_dir, v[1]);
    menu_install();
    if (!canvas_init()) return 1;
    g_window = true; save("none"); g_window = false;
    add(L"Championship", L"1.1.0", L"compulsive-quake", L"Adds a Championship to the Multiplayer menu: line up a list of modes, play them with 2 to 4 players and win trophies.", v[2], L"");
    save("tab"); g_pad = 0; g_hot = true; save("tab_key"); g_hot = false; g_pad = 1;
    g_window = g_open = true; save("one"); save("one_small", 960, 540); save("one_4k", 3840, 2160);
    for (int i = 0; i < 7; i++) { wchar_t n[64]; swprintf(n, 64, i == 3 ? L"A Mod with a Remarkably Long Name Indeed" : L"Example Mod %d", i + 1); add(n, L"0.9", L"", i == 3 ? L"" : L"What it does.", L"", i % 3 ? L"" : L"Windows could not load its DLL (error 193)."); }
    pick(4); g_pad = 0; save("many"); pick(7); save("last");
    return 0;
}
