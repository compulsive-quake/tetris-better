// The mod loader: stands in for xinput1_3.dll, waits until Steam's DRM has decrypted the game, then starts the mods.
#include "loader.h"
#include <stdarg.h>

uint8_t *g_base;
wchar_t g_dir[260], g_mods_dir[300];
static wchar_t g_log[340];
static CRITICAL_SECTION g_log_cs;

void logf(const char *fmt, ...) {
    char b[1400];
    va_list a;
    va_start(a, fmt);
    int n = vsnprintf(b, sizeof b - 2, fmt, a);
    va_end(a);
    if (n < 0) { strcpy(b, fmt); n = (int)strlen(b); } // a name the C library cannot convert: at least say what happened
    if (n > (int)sizeof b - 3) n = sizeof b - 3;
    b[n++] = '\r'; b[n++] = '\n';
    EnterCriticalSection(&g_log_cs);
    HANDLE h = CreateFileW(g_log, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, 0, nullptr);
    if (h != INVALID_HANDLE_VALUE) { DWORD w; WriteFile(h, b, n, &w, nullptr); CloseHandle(h); }
    LeaveCriticalSection(&g_log_cs);
}

// --- the DLL we stand in for ----------------------------------------------------------------------
static FARPROC real_proc(const char *name) {
    static HMODULE m;
    if (!m) {
        wchar_t p[MAX_PATH];
        UINT n = GetSystemDirectoryW(p, MAX_PATH);
        if (!n || n > MAX_PATH - 20) return nullptr;
        wcscat(p, L"\\xinput1_3.dll");
        HMODULE r = LoadLibraryW(p);
        if (!r) { p[n] = 0; wcscat(p, L"\\xinput1_4.dll"); r = LoadLibraryW(p); } // not installed on every PC: 1_4 has the same functions
        if (!r) return nullptr;
        m = r;
    }
    return GetProcAddress(m, name);
}
#define PROXY(fail, exp, name, params, args) \
    extern "C" DWORD WINAPI exp params { auto f = (DWORD(WINAPI *) params)real_proc(name); return f ? f args : fail; }
PROXY(ERROR_DEVICE_NOT_CONNECTED, px_XInputGetState, "XInputGetState", (DWORD a, void *b), (a, b))
PROXY(ERROR_DEVICE_NOT_CONNECTED, px_XInputSetState, "XInputSetState", (DWORD a, void *b), (a, b))
PROXY(ERROR_DEVICE_NOT_CONNECTED, px_XInputGetCapabilities, "XInputGetCapabilities", (DWORD a, DWORD b, void *c), (a, b, c))
extern "C" void WINAPI px_XInputEnable(BOOL e) { auto f = (void(WINAPI *)(BOOL))real_proc("XInputEnable"); if (f) f(e); }
PROXY(ERROR_DEVICE_NOT_CONNECTED, px_XInputGetDSoundAudioDeviceGuids, "XInputGetDSoundAudioDeviceGuids", (DWORD a, void *b, void *c), (a, b, c))
PROXY(ERROR_DEVICE_NOT_CONNECTED, px_XInputGetBatteryInformation, "XInputGetBatteryInformation", (DWORD a, BYTE b, void *c), (a, b, c))
PROXY(ERROR_EMPTY, px_XInputGetKeystroke, "XInputGetKeystroke", (DWORD a, DWORD b, void *c), (a, b, c))
PROXY(ERROR_DEVICE_NOT_CONNECTED, px_ord100, MAKEINTRESOURCEA(100), (DWORD a, void *b), (a, b))
PROXY(ERROR_DEVICE_NOT_CONNECTED, px_ord101, MAKEINTRESOURCEA(101), (DWORD a, DWORD b, void *c), (a, b, c))
PROXY(ERROR_DEVICE_NOT_CONNECTED, px_ord102, MAKEINTRESOURCEA(102), (DWORD a), (a))
PROXY(ERROR_DEVICE_NOT_CONNECTED, px_ord103, MAKEINTRESOURCEA(103), (DWORD a), (a))

// --- events ---------------------------------------------------------------------------------------
static void (*orig_SceneTick)(void *);
static void hk_SceneTick(void *a) {
#ifdef MOD_DEV
    dev_tick();
#endif
    menu_frame();
    mods_frame();
    orig_SceneTick(a);
}
static HRESULT(WINAPI *orig_Present)(IDXGISwapChain *, UINT, UINT);
static HRESULT WINAPI hk_Present(IDXGISwapChain *sc, UINT interval, UINT flags) {
    DXGI_SWAP_CHAIN_DESC d;
    static bool window;
    if (!window && SUCCEEDED(sc->GetDesc(&d)) && d.OutputWindow) { window = true; input_window(d.OutputWindow); }
    if (!(flags & DXGI_PRESENT_TEST)) { mods_present(sc); overlay_present(sc); }
#ifdef MOD_DEV
    dev_present(sc);
    if (g_speed > 1) interval = 0;
#endif
    return orig_Present(sc, interval, flags);
}
static bool hook_present() { // every swap chain shares one vtable: patch it through a throw-away one
    HWND w = CreateWindowExW(0, L"STATIC", L"", WS_OVERLAPPED, 0, 0, 8, 8, nullptr, nullptr, nullptr, nullptr);
    DXGI_SWAP_CHAIN_DESC d = {};
    d.BufferCount = 1; d.BufferDesc.Width = d.BufferDesc.Height = 8; d.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; d.OutputWindow = w; d.SampleDesc.Count = 1; d.Windowed = TRUE;
    ID3D11Device *dev = nullptr; ID3D11DeviceContext *cx = nullptr; IDXGISwapChain *sc = nullptr;
    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &d, &sc, &dev, nullptr, &cx);
    if (SUCCEEDED(hr)) {
        void **vt = *(void ***)sc;
        orig_Present = (decltype(orig_Present))vt[8]; // set first: another thread may call straight away
        patch_ptr(&vt[8], (void *)hk_Present);
        sc->Release(); cx->Release(); dev->Release();
    } else logf("D3D11 probe failed: %08lx", hr);
    DestroyWindow(w);
    return SUCCEEDED(hr);
}

static const char TICK[] = "\x48\x8b\xc4\x48\x89\x48\x08\x55\x41\x54\x48\x8d\x68\xb8";
static DWORD WINAPI start(void *) {
    DWORD t0 = GetTickCount();
    mods_find();
    while (!code_is(0x461f0, TICK, 14)) { // encrypted until SteamStub has run
        if (GetTickCount() - t0 > 60000) { logf("the game's code is not the expected one: no mods loaded"); return 0; }
        Sleep(1);
    }
    Sleep(500); // imports are resolved by the DRM stub before the entry point; be generous
    if (!input_install() || !menu_install()) { logf("the game's code is not the expected one: no mods loaded"); return 0; }
    mods_start();
    hook(0x461f0, 14, (void *)hk_SceneTick, (void **)&orig_SceneTick);
    hook_present();
    logf("ready after %lu ms", GetTickCount() - t0);
    return 0;
}
static bool known_game() { // headers are not encrypted, so this works at once
    auto nt = (IMAGE_NT_HEADERS64 *)RVA(((IMAGE_DOS_HEADER *)g_base)->e_lfanew);
    return nt->FileHeader.TimeDateStamp == 0x66a9baa1 && nt->OptionalHeader.SizeOfImage >= 0x2026000; // Steam, patch 1.34
}
extern "C" BOOL WINAPI DllMain(HINSTANCE me, DWORD why, LPVOID) {
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(me);
    InitializeCriticalSection(&g_log_cs);
    g_base = (uint8_t *)GetModuleHandleW(nullptr);
    DWORD n = GetModuleFileNameW(me, g_dir, 260);
    wchar_t *s = wcsrchr(g_dir, L'\\');
    if (!n || n >= 260 || !s) return TRUE;
    s[1] = 0;
    swprintf(g_mods_dir, 300, L"%lsmods\\", g_dir);
    CreateDirectoryW(g_mods_dir, nullptr);
    swprintf(g_log, 340, L"%lsloader.log", g_mods_dir);
    DeleteFileW(g_log);
    logf("Tetris Better mod loader %ls", LOADER_VERSION);
    if (!known_game()) { logf("unsupported program or game version: doing nothing"); return TRUE; }
#ifdef MOD_DEV
    dev_start();
#endif
    CloseHandle(CreateThread(nullptr, 0, start, nullptr, 0, nullptr));
    return TRUE;
}
