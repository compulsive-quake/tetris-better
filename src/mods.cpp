// Finds the mods in <game>\mods, loads them and passes the game's events on to them.
#include "loader.h"
#include <stdlib.h>

Mod g_mods[MAX_MODS];
int g_mod_count;
static volatile LONG g_ready; // the callbacks may be used

static bool exists(const wchar_t *p) { DWORD a = GetFileAttributesW(p); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }
static void utf8(const char *s, wchar_t *out, int cap) {
    wchar_t b[1024];
    if (!MultiByteToWideChar(CP_UTF8, 0, s, -1, b, 1024)) b[1023] = 0;
    b[1023] = 0;
    wcsncpy(out, b, cap - 1);
    out[cap - 1] = 0;
}
static char *trim(char *s) {
    while (*s == ' ' || *s == '\t') s++;
    char *e = s + strlen(s);
    while (e > s && strchr(" \t\r\n", e[-1])) e--;
    *e = 0;
    return s;
}
static void read_ini(Mod &m) { // [Mod], then Key=Value lines, UTF-8
    wchar_t p[440];
    swprintf(p, 440, L"%lsmod.ini", m.dir);
    FILE *f = _wfopen(p, L"rb");
    if (!f) return;
    char line[1000];
    bool first = true, here = true; // the header may be missing
    while (fgets(line, sizeof line, f)) {
        char *s = trim(first && !strncmp(line, "\xef\xbb\xbf", 3) ? line + 3 : line), *eq = strchr(s, '=');
        first = false;
        if (*s == '[') { here = !_stricmp(s, "[Mod]"); continue; }
        if (!here || !eq || *s == ';' || *s == '#') continue;
        *eq = 0;
        const char *k = trim(s), *v = trim(eq + 1);
        if (!*v) continue;
        if (!_stricmp(k, "Name")) utf8(v, m.name, 64);
        else if (!_stricmp(k, "Version")) utf8(v, m.version, 24);
        else if (!_stricmp(k, "Author")) utf8(v, m.author, 64);
        else if (!_stricmp(k, "Description")) utf8(v, m.about, 400);
        else if (!_stricmp(k, "DLL")) utf8(v, m.dll, 100);
    }
    fclose(f);
}
static void fail(Mod &m, const wchar_t *why) { m.state = MOD_FAILED; wcsncpy(m.error, why, 199); logf("[%ls] not running: %ls", m.folder, why); }
static void find_dll(Mod &m) {
    if (m.dll[0]) return;
    swprintf(m.dll, 100, L"%ls.dll", m.folder);
    wchar_t p[520];
    swprintf(p, 520, L"%ls%ls", m.dir, m.dll);
    if (exists(p)) return;
    WIN32_FIND_DATAW d;
    swprintf(p, 520, L"%ls*.dll", m.dir);
    HANDLE h = FindFirstFileW(p, &d);
    if (h == INVALID_HANDLE_VALUE) return;
    if (wcslen(d.cFileName) < 100) wcscpy(m.dll, d.cFileName);
    if (FindNextFileW(h, &d)) { m.dll[0] = 0; fail(m, L"There are several DLLs in its folder: mod.ini must name one (DLL=...)."); }
    FindClose(h);
}
static int by_name(const void *a, const void *b) { return _wcsicmp(((const Mod *)a)->name, ((const Mod *)b)->name); }

void mods_find() {
    CreateDirectoryW(g_mods_dir, nullptr);
    wchar_t p[440];
    swprintf(p, 440, L"%ls*", g_mods_dir);
    WIN32_FIND_DATAW d;
    HANDLE h = FindFirstFileW(p, &d);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || d.cFileName[0] == L'.') continue;
        if (wcslen(d.cFileName) > 63) { logf("ignored: folder name too long: %ls", d.cFileName); continue; }
        if (g_mod_count == MAX_MODS) { logf("more than %d mods: the rest is ignored", MAX_MODS); break; }
        Mod &m = g_mods[g_mod_count++];
        wcscpy(m.folder, d.cFileName);
        wcscpy(m.name, d.cFileName);
        swprintf(m.dir, 400, L"%ls%ls\\", g_mods_dir, m.folder);
        read_ini(m);
        swprintf(m.icon, 440, L"%lsicon.png", m.dir);
        if (!exists(m.icon)) m.icon[0] = 0;
        find_dll(m);
    } while (FindNextFileW(h, &d));
    FindClose(h);
    qsort(g_mods, g_mod_count, sizeof(Mod), by_name);
    logf("%d mod(s) in the mods folder", g_mod_count);
}

static void mod_log(const TbApi *tb, const char *text) {
    const Mod *m = (const Mod *)((const uint8_t *)tb - offsetof(Mod, api));
    logf("[%ls] %s", m->folder, text);
}
static void start(Mod &m) {
    if (m.state == MOD_FAILED) return;
    wchar_t p[520], why[200];
    if (wcspbrk(m.dll, L"\\/:")) { fail(m, L"mod.ini: DLL must be a file name in the mod's own folder."); return; }
    swprintf(p, 520, L"%ls%ls", m.dir, m.dll);
    if (!exists(p)) { fail(m, L"There is no DLL in its folder."); return; }
    logf("[%ls] loading %ls", m.folder, m.dll); // the last line before a crash names the culprit
    DWORD mode;
    SetThreadErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX, &mode); // no message box over the game for a damaged file
    HMODULE h = LoadLibraryExW(p, nullptr, LOAD_WITH_ALTERED_SEARCH_PATH); // its own DLLs may lie next to it
    DWORD err = GetLastError();
    SetThreadErrorMode(mode, nullptr);
    if (!h) { swprintf(why, 200, L"Windows could not load its DLL (error %lu).", err); fail(m, why); return; }
    TbModInit init = (TbModInit)(void *)GetProcAddress(h, "tb_mod_init");
    if (!init) { fail(m, L"This DLL is not made for the mod loader."); return; }
    TbApi &a = m.api;
    a.size = sizeof a; a.version = TB_API_VERSION; a.base = g_base; a.game_dir = g_dir; a.mod_dir = m.dir;
    a.log = mod_log; a.original = code_is; a.hook = hook; a.patch = patch_code; a.near_alloc = near_alloc;
    a.buttons = mod_buttons; a.last_was_pad = input_is_pad;
    TbMod on = {};
    on.size = sizeof on;
    if (const char *e = init(&a, &on)) { utf8(e, why, 200); fail(m, why); return; }
    m.on = on;
    m.state = MOD_RUNNING;
    logf("[%ls] running", m.folder);
}
void mods_start() {
    for (int i = 0; i < g_mod_count; i++) start(g_mods[i]);
    InterlockedExchange(&g_ready, 1);
}

#define EACH(f) if (g_ready) for (int i = 0; i < g_mod_count; i++) if (g_mods[i].state == MOD_RUNNING && g_mods[i].on.f)
void mods_frame() { EACH(frame) g_mods[i].on.frame(); }
void mods_present(IDXGISwapChain *sc) { EACH(present) g_mods[i].on.present(sc); }
void mods_mouse(float x, float y, int what) { EACH(mouse) g_mods[i].on.mouse(x, y, what); }
bool mods_want_input() { EACH(wants_input) if (g_mods[i].on.wants_input()) return true; return false; }
