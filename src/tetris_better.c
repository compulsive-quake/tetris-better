// tetris-better: adds a 10th gamepad control preset to Puyo Puyo Tetris 2 (Steam, patch 1.34).
//
// The new preset ("X Hard Drop") is "Normal" without any use of D-Pad Up/Down:
//   Left/Right (D-Pad + stick) move, X = Quick/Hard Drop, no Fast/Soft Drop,
//   A/B rotate, L/R hold, skills on Y / L2 / R2.
//
// Built as a proxy dinput8.dll placed next to PuyoPuyoTetris2.exe. The exe is protected by
// SteamStub, so its code is only decrypted after our DllMain runs: a worker thread waits for the
// expected bytes to appear, verifies every patch site, and only then installs the hooks.
// See NOTES.md for how each address was found.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <wchar.h>

// ---------------------------------------------------------------------------------------------
// Logging
// ---------------------------------------------------------------------------------------------

static CRITICAL_SECTION g_log_cs;
static wchar_t g_log_path[MAX_PATH];

static void logf(const char *fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof buf - 2, fmt, ap);
    va_end(ap);
    if (n < 0) return;
    if (n > (int)sizeof buf - 2) n = (int)sizeof buf - 2;
    buf[n++] = '\r';
    buf[n++] = '\n';
    EnterCriticalSection(&g_log_cs);
    HANDLE h = CreateFileW(g_log_path, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD w;
        WriteFile(h, buf, (DWORD)n, &w, NULL);
        CloseHandle(h);
    }
    LeaveCriticalSection(&g_log_cs);
}

// ---------------------------------------------------------------------------------------------
// dinput8.dll proxy exports (forwarded to the real system DLL)
// ---------------------------------------------------------------------------------------------

static HMODULE g_real_dinput8;

static FARPROC real_proc(const char *name) {
    if (!g_real_dinput8) {
        wchar_t path[MAX_PATH];
        UINT n = GetSystemDirectoryW(path, MAX_PATH);
        if (n == 0 || n > MAX_PATH - 16) return NULL;
        wcscat(path, L"\\dinput8.dll");
        g_real_dinput8 = LoadLibraryW(path);
        if (!g_real_dinput8) return NULL;
    }
    return GetProcAddress(g_real_dinput8, name);
}

typedef HRESULT(WINAPI *DirectInput8Create_t)(HINSTANCE, DWORD, const void *, void **, void *);
typedef HRESULT(WINAPI *DllGetClassObject_t)(const void *, const void *, void **);
typedef HRESULT(WINAPI *HresultVoid_t)(void);
typedef const void *(WINAPI *GetdfDIJoystick_t)(void);

HRESULT WINAPI proxy_DirectInput8Create(HINSTANCE inst, DWORD ver, const void *riid, void **out, void *outer) {
    DirectInput8Create_t f = (DirectInput8Create_t)real_proc("DirectInput8Create");
    return f ? f(inst, ver, riid, out, outer) : E_FAIL;
}
HRESULT WINAPI proxy_DllCanUnloadNow(void) {
    HresultVoid_t f = (HresultVoid_t)real_proc("DllCanUnloadNow");
    return f ? f() : S_FALSE;
}
HRESULT WINAPI proxy_DllGetClassObject(const void *clsid, const void *iid, void **out) {
    DllGetClassObject_t f = (DllGetClassObject_t)real_proc("DllGetClassObject");
    return f ? f(clsid, iid, out) : E_FAIL;
}
HRESULT WINAPI proxy_DllRegisterServer(void) {
    HresultVoid_t f = (HresultVoid_t)real_proc("DllRegisterServer");
    return f ? f() : E_FAIL;
}
HRESULT WINAPI proxy_DllUnregisterServer(void) {
    HresultVoid_t f = (HresultVoid_t)real_proc("DllUnregisterServer");
    return f ? f() : E_FAIL;
}
const void *WINAPI proxy_GetdfDIJoystick(void) {
    GetdfDIJoystick_t f = (GetdfDIJoystick_t)real_proc("GetdfDIJoystick");
    return f ? f() : NULL;
}

// ---------------------------------------------------------------------------------------------
// Game addresses (RVAs into PuyoPuyoTetris2.exe, Steam build "patch1_34")
// ---------------------------------------------------------------------------------------------

static uint8_t *g_base;
#define RVA(x) (g_base + (x))

enum {
    RVA_GET_KEY_MASK      = 0x0b8850, // u32 (this, preset, action, dirmask): reads rfl key_config
    RVA_TEXT_LOOKUP       = 0x424180, // entry* (key, lang): global UI text lookup
    RVA_TEXT_LOOKUP_IMPL  = 0x422930, // entry* (db, key, lang)
    RVA_TEXT_DB           = 0x1ed7ad0, // text database pointer
    RVA_KC_DIAGRAM        = 0x1e93a0, // KeyConfigTab: controller diagram + action labels
    RVA_KC_ANIM           = 0x1e9230, // KeyConfigTab: play per-preset layout animation
    RVA_KC_NAME           = 0x1eaf00, // KeyConfigTab: preset name panel
    RVA_KC_HELP           = 0x1ead90, // KeyConfigTab: preset help message
    RVA_KC_ANIM_INDEX     = 0x1e89a0, // int (this, int* value): cursor value -> animation index
    RVA_SKILL_GLYPHS      = 0x05e960, // const u32[3]* (preset, device): skill button glyphs
    RVA_GLYPHS_TABLE      = 0x7ba8b0, // u32[9][3]
    RVA_GLYPHS_TABLE_ALT  = 0x7ba920, // u32[9][3] (devices 7/8)
    RVA_PRESET_ROW        = 0x1d2e9b0, // static option-row descriptor {.., min=9, max=17, cur=9}
    RVA_SCENE_CONTROL     = 0x1d2f2e0, // char* "control"
    RVA_SCENE_CONTROL_LST = 0x1d2f2f0, // char* "control_list"
    RVA_PLAYER_PICKER     = 0x2e24f1, // character select: per-player control type, wraps 0..8
    RVA_GET_UI_OWNER      = 0x180d10, // obj* (obj*): owner that holds the UI layer at +0x50
    RVA_GET_SCENE_NAME    = 0x6c8a50, // const char* (obj*)
    RVA_SET_TEXT          = 0x387bb0, // void (layer, scene, cast, text_key)
};

#define PRESET_COUNT_ORIG 9
#define NEW_PRESET_INDEX  9                     // stored in save data (4-bit field)
#define ROW_FIRST_VALUE   9                     // option-row value for preset 0
#define NEW_ROW_VALUE     (ROW_FIRST_VALUE + NEW_PRESET_INDEX) // 18
#define LAYOUT_ROW_VALUE  15                    // "Expert" preset: its layout labels every button

// Engine button bits. Named after the physical Xbox buttons: the engine's own names are
// swapped for the top/left face buttons (its "TRG_Y" 0x800 is the Xbox X button, confirmed in play).
enum {
    BTN_A = 0x1, BTN_B = 0x2, BTN_RIGHT = 0x10, BTN_LEFT = 0x20, BTN_UP = 0x40, BTN_DOWN = 0x80,
    BTN_R = 0x100, BTN_L = 0x200, BTN_Y = 0x400, BTN_X = 0x800, BTN_L2 = 0x4000, BTN_R2 = 0x8000,
};
// Direction sources for directional buttons: D-Pad (1) | left stick (2)
#define DIR_PAD_AND_STICK 3

typedef struct { uint32_t key, dir; } KeyDirection;
typedef struct { KeyDirection bind[2]; } ActionBind;

// Action order used by the game: moveL, moveR, hard, soft, rotL, rotR, hold, skill1..3
static const ActionBind g_new_preset[10] = {
    {{{BTN_LEFT, DIR_PAD_AND_STICK}, {0, 0}}},  // move left
    {{{BTN_RIGHT, DIR_PAD_AND_STICK}, {0, 0}}}, // move right
    {{{BTN_X, 0}, {0, 0}}},                     // quick / hard drop
    {{{0, 0}, {0, 0}}},                         // fast / soft drop: unbound
    {{{BTN_A, 0}, {0, 0}}},                     // rotate left
    {{{BTN_B, 0}, {0, 0}}},                     // rotate right
    {{{BTN_R, 0}, {BTN_L, 0}}},                 // hold
    {{{BTN_Y, 0}, {0, 0}}},                     // skill 1
    {{{BTN_L2, 0}, {0, 0}}},                    // skill 2
    {{{BTN_R2, 0}, {0, 0}}},                    // skill 3
};
// Skill HUD glyph ids (7 = Xbox Y, 10 = L2, 11 = R2)
static const uint32_t g_new_preset_glyphs[3] = {7, 10, 11};

#define KEY_NAME "mydata_keyconfig_text09"
#define KEY_HELP "mydata_keyconfig_help09"
static const wchar_t TEXT_NAME[] = L"X Hard Drop";
static const wchar_t TEXT_HELP[] = L"D-Pad Up/Down are not used.\n* X: Quick/Hard Drop. No Fast/Soft Drop.";

// ---------------------------------------------------------------------------------------------
// Game function types
// ---------------------------------------------------------------------------------------------

typedef uint32_t (*GetKeyMask_t)(void *self, int preset, int action, uint32_t dirmask);
typedef void *(*TextLookupImpl_t)(void *db, const char *key, int lang);
typedef void (*ThisFn_t)(void *self);
typedef void *(*GetUiOwner_t)(void *obj);
typedef const char *(*GetSceneName_t)(void *obj);
typedef void (*SetText_t)(void *layer, const char *scene, const char *cast, const char *key);

static GetKeyMask_t orig_GetKeyMask;
static ThisFn_t orig_KcDiagram, orig_KcAnim, orig_KcName, orig_KcHelp;

static int *row_value(void *tab) {
    uint8_t *rows = *(uint8_t **)((uint8_t *)tab + 0x20);
    return (int *)(rows + 0x18);
}

static void *ui_layer(void *tab) {
    void *owner = ((GetUiOwner_t)RVA(RVA_GET_UI_OWNER))(*(void **)((uint8_t *)tab + 0x10));
    return *(void **)((uint8_t *)owner + 0x50);
}

static void set_text(void *layer, const char *scene, const char *cast, const char *key) {
    ((SetText_t)RVA(RVA_SET_TEXT))(layer, scene, cast, key);
}

// ---------------------------------------------------------------------------------------------
// Hooks
// ---------------------------------------------------------------------------------------------

// Gameplay: buttons bound to `action` in `preset`. Same evaluation as the original for slot pairs.
static uint32_t hk_GetKeyMask(void *self, int preset, int action, uint32_t dirmask) {
    if (preset != NEW_PRESET_INDEX) return orig_GetKeyMask(self, preset, action, dirmask);
    if ((unsigned)action > 9) return 0;
    uint32_t mask = 0;
    for (int i = 0; i < 2; i++) {
        const KeyDirection *kd = &g_new_preset[action].bind[i];
        if (kd->dir != 0 && (dirmask & kd->dir) == 0) continue;
        if (kd->dir != 0 && !(kd->dir & 4)) {
            mask |= kd->key;
        } else {
            mask |= (dirmask & 4) ? (kd->key << 16) : kd->key;
        }
    }
    return mask;
}

// Text: serve our two new keys, using a real entry of the same language as the template.
typedef struct {
    uint8_t raw[0x40];
} TextEntry;

static CRITICAL_SECTION g_text_cs;
static TextEntry *g_text_cache[2][64];

// lang is -1 ("current language") for UI text casts, otherwise a language index.
static void *make_entry(int which, int lang) {
    int slot = lang + 1;
    if (slot < 0 || slot >= 64) {
        logf("text %s: unexpected lang %d", which ? KEY_HELP : KEY_NAME, lang);
        return NULL;
    }
    EnterCriticalSection(&g_text_cs);
    TextEntry *e = g_text_cache[which][slot];
    if (!e) {
        void *db = *(void **)RVA(RVA_TEXT_DB);
        const char *tmpl_key = which ? "mydata_keyconfig_help00" : "mydata_keyconfig_text00";
        uint8_t *tmpl = db ? ((TextLookupImpl_t)RVA(RVA_TEXT_LOOKUP_IMPL))(db, tmpl_key, lang) : NULL;
        if (tmpl) {
            e = (TextEntry *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *e);
            if (e) {
                memcpy(e->raw, tmpl, 0x28);
                const wchar_t *text = which ? TEXT_HELP : TEXT_NAME;
                const wchar_t *tmpl_text = *(const wchar_t **)(tmpl + 0x18);
                int tmpl_len = *(int *)(tmpl + 0x20);
                int tmpl_wlen = tmpl_text ? (int)wcslen(tmpl_text) : -1;
                // The engine stores the length next to the text; keep its convention
                // (character count, or count + 1 if the template includes the terminator).
                int len = (int)wcslen(text) + (tmpl_len == tmpl_wlen + 1 ? 1 : 0);
                *(const wchar_t **)(e->raw + 0x18) = text;
                *(int *)(e->raw + 0x20) = len;
                g_text_cache[which][slot] = e;
                logf("text entry %s lang=%d (template len=%d wcslen=%d)",
                     which ? KEY_HELP : KEY_NAME, lang, tmpl_len, tmpl_wlen);
            }
        } else {
            logf("text %s: no template entry for lang %d", which ? KEY_HELP : KEY_NAME, lang);
        }
    }
    LeaveCriticalSection(&g_text_cs);
    return e;
}

static void *hk_TextLookup(const char *key, int lang) {
    void *db = *(void **)RVA(RVA_TEXT_DB);
    if (!db) return NULL;
    if (key && key[0] == 'm' && strncmp(key, "mydata_keyconfig_", 17) == 0) {
        if (strcmp(key, KEY_NAME) == 0) return make_entry(0, lang);
        if (strcmp(key, KEY_HELP) == 0) return make_entry(1, lang);
    }
    return ((TextLookupImpl_t)RVA(RVA_TEXT_LOOKUP_IMPL))(db, key, lang);
}

// Options > Controls: draw the Expert layout, then relabel it for the new preset.
static void hk_KcDiagram(void *tab) {
    int *v = row_value(tab);
    if (*v != NEW_ROW_VALUE) { orig_KcDiagram(tab); return; }
    *v = LAYOUT_ROW_VALUE;
    orig_KcDiagram(tab);
    *v = NEW_ROW_VALUE;

    void *layer = ui_layer(tab);
    const char *ctl = *(const char **)RVA(RVA_SCENE_CONTROL);
    const char *lst = *(const char **)RVA(RVA_SCENE_CONTROL_LST);
    // Controller picture labels
    set_text(layer, ctl, "sysf_btn_l_base_drop02", "keyconfig_null");        // D-Pad Up
    set_text(layer, ctl, "sysf_btn_l_base_drop03", "keyconfig_null");        // D-Pad Down
    set_text(layer, ctl, "sysf_btn_l_base_move02", "mydata_keyconfig_moveleft");
    set_text(layer, ctl, "sysf_btn_l_base_move01", "mydata_keyconfig_moveright");
    set_text(layer, ctl, "sysf_btn_r_base_drop01", "keyconfig_skill_1");     // Y
    set_text(layer, ctl, "sysf_btn_r_base_turn_01", "keyconfig_harddrop");   // X
    set_text(layer, ctl, "sysf_btn_r_base_turn_02", "keyconfig_turnright");  // B
    set_text(layer, ctl, "sysf_btn_r_base_drop02", "keyconfig_turnleft");    // A
    set_text(layer, ctl, "sysf_btn_LR_base_skill01", "keyconfig_skill_3");   // R2
    set_text(layer, ctl, "sysf_btn_LR_base_skill02", "keyconfig_skill_2");   // L2
    set_text(layer, ctl, "sysf_btn_LR_base_drop01", "keyconfig_hold");       // R
    set_text(layer, ctl, "sysf_btn_LR_base_hold01", "keyconfig_hold");       // L
    // Button list
    set_text(layer, lst, "sysf_list01", "keyconfig_null");                   // Up
    set_text(layer, lst, "sysf_list02", "mydata_keyconfig_moveleft");        // Left
    set_text(layer, lst, "sysf_list03", "mydata_keyconfig_moveright");       // Right
    set_text(layer, lst, "sysf_list04", "keyconfig_null");                   // Down
    set_text(layer, lst, "sysf_list05", "keyconfig_hold");                   // L
    set_text(layer, lst, "sysf_list06", "keyconfig_skill_2");                // L2
    set_text(layer, lst, "sysf_list07", "keyconfig_harddrop");               // X
    set_text(layer, lst, "sysf_list08", "keyconfig_skill_1");                // Y
    set_text(layer, lst, "sysf_list09", "keyconfig_turnright");              // B
    set_text(layer, lst, "sysf_list10", "keyconfig_turnleft");               // A
    set_text(layer, lst, "sysf_list11", "keyconfig_hold");                   // R
}

static void hk_KcAnim(void *tab) {
    int *v = row_value(tab);
    if (*v != NEW_ROW_VALUE) { orig_KcAnim(tab); return; }
    *v = LAYOUT_ROW_VALUE;
    orig_KcAnim(tab);
    *v = NEW_ROW_VALUE;
}

static void hk_KcName(void *tab) {
    orig_KcName(tab);
    if (*row_value(tab) != NEW_ROW_VALUE) return;
    void *layer = ui_layer(tab);
    void *holder = **(void ***)((uint8_t *)tab + 0x48);
    const char *scene = ((GetSceneName_t)RVA(RVA_GET_SCENE_NAME))((uint8_t *)holder + 0x30);
    set_text(layer, scene, "sysf_panel_deco", KEY_NAME);
    scene = ((GetSceneName_t)RVA(RVA_GET_SCENE_NAME))((uint8_t *)holder + 0x30);
    set_text(layer, scene, "sysf_panel_base", KEY_NAME);
}

static void hk_KcHelp(void *tab) {
    orig_KcHelp(tab);
    if (*row_value(tab) != NEW_ROW_VALUE) return;
    set_text(ui_layer(tab), "message_window", "sysf_mess", KEY_HELP);
}

// Replaces a small leaf function: option-row value -> layout animation index.
static int hk_KcAnimIndex(void *tab, const int *value) {
    (void)tab;
    int v = *value;
    if (v == NEW_ROW_VALUE) v = LAYOUT_ROW_VALUE;
    if (v >= ROW_FIRST_VALUE && v < ROW_FIRST_VALUE + PRESET_COUNT_ORIG) return v - ROW_FIRST_VALUE + 3;
    return 3;
}

// Replaces a small leaf function: skill glyphs for the HUD.
static const uint32_t *hk_SkillGlyphs(int preset, int device) {
    int alt = (unsigned)(device - 7) <= 1;
    if (preset == NEW_PRESET_INDEX) {
        if (!alt) return g_new_preset_glyphs;
        preset = 6;
    }
    if (preset >= PRESET_COUNT_ORIG) return (const uint32_t *)RVA(RVA_GLYPHS_TABLE);
    return (const uint32_t *)RVA(alt ? RVA_GLYPHS_TABLE_ALT : RVA_GLYPHS_TABLE) + (intptr_t)preset * 3;
}

// ---------------------------------------------------------------------------------------------
// Patching
// ---------------------------------------------------------------------------------------------

typedef struct {
    const char *name;
    uint32_t rva;
    const char *expect_hex; // bytes that must be present before patching
    int steal;              // prologue bytes relocated into a trampoline (0 = replace function)
    void *detour;
    void **orig;
} Hook;

static Hook g_hooks[] = {
    {"GetKeyMask", RVA_GET_KEY_MASK, "48895c240848896c2410488974241848", 15, (void *)hk_GetKeyMask, (void **)&orig_GetKeyMask},
    {"TextLookup", RVA_TEXT_LOOKUP, "488bc1488b0d4639ab014885c9740b44", 0, (void *)hk_TextLookup, NULL},
    {"KcDiagram", RVA_KC_DIAGRAM, "48895c24104889742418574883ec50488bd9488b", 15, (void *)hk_KcDiagram, (void **)&orig_KcDiagram},
    {"KcAnim", RVA_KC_ANIM, "48895c240848896c2410488974241848897c2420", 15, (void *)hk_KcAnim, (void **)&orig_KcAnim},
    {"KcName", RVA_KC_NAME, "48895c240848896c24104889742418574881ecc0", 15, (void *)hk_KcName, (void **)&orig_KcName},
    {"KcHelp", RVA_KC_HELP, "48895c24084889742410574881ecc0000000488b", 18, (void *)hk_KcHelp, (void **)&orig_KcHelp},
    {"KcAnimIndex", RVA_KC_ANIM_INDEX, "8b0283c0f783f8087743488d154f76e1", 0, (void *)hk_KcAnimIndex, NULL},
    {"SkillGlyphs", RVA_SKILL_GLYPHS, "83f9097d278d42f983f8014863c1488d", 0, (void *)hk_SkillGlyphs, NULL},
};

// In-place byte patches. Character select's per-player "Controls" picker (used by every player in
// local multiplayer) wraps at 8; make it wrap at 9 so each player can pick the new preset:
//   2e24f1: mov al, 8        (below 0 -> 8)    => mov al, 9
//   2e24fa: cmp edx, 8       (above 8 -> 0)    => cmp edx, 9
typedef struct {
    const char *name;
    uint32_t rva;
    const char *expect_hex;
    const char *patch_hex; // same length as expect_hex
} BytePatch;

static const BytePatch g_patches[] = {
    {"PlayerPicker", RVA_PLAYER_PICKER, "b008eb0b33c90fb6c283fa08", "b009eb0b33c90fb6c283fa09"},
};

static int hexval(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

static int bytes_match(const uint8_t *p, const char *hex) {
    for (size_t i = 0; hex[2 * i]; i++) {
        int b = (hexval(hex[2 * i]) << 4) | hexval(hex[2 * i + 1]);
        if (p[i] != (uint8_t)b) return 0;
    }
    return 1;
}

static void write_abs_jmp(uint8_t *at, const void *target) {
    at[0] = 0xFF; at[1] = 0x25;          // jmp qword ptr [rip+0]
    memset(at + 2, 0, 4);
    memcpy(at + 6, &target, 8);
}

static int install_hook(Hook *h) {
    uint8_t *site = RVA(h->rva);
    if (h->steal) {
        uint8_t *tramp = (uint8_t *)VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (!tramp) return 0;
        memcpy(tramp, site, (size_t)h->steal);
        write_abs_jmp(tramp + h->steal, site + h->steal);
        FlushInstructionCache(GetCurrentProcess(), tramp, 64);
        *h->orig = tramp;
    }
    DWORD old;
    int len = h->steal > 14 ? h->steal : 14;
    if (!VirtualProtect(site, (SIZE_T)len, PAGE_EXECUTE_READWRITE, &old)) return 0;
    write_abs_jmp(site, h->detour);
    for (int i = 14; i < len; i++) site[i] = 0xCC;
    VirtualProtect(site, (SIZE_T)len, old, &old);
    FlushInstructionCache(GetCurrentProcess(), site, (SIZE_T)len);
    return 1;
}

static int install_patch(const BytePatch *bp) {
    uint8_t *site = RVA(bp->rva);
    size_t n = strlen(bp->patch_hex) / 2;
    DWORD old;
    if (!VirtualProtect(site, n, PAGE_EXECUTE_READWRITE, &old)) return 0;
    for (size_t i = 0; i < n; i++)
        site[i] = (uint8_t)((hexval(bp->patch_hex[2 * i]) << 4) | hexval(bp->patch_hex[2 * i + 1]));
    VirtualProtect(site, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), site, n);
    return 1;
}

static int all_sites_ready(void) {
    for (size_t i = 0; i < sizeof g_hooks / sizeof g_hooks[0]; i++)
        if (!bytes_match(RVA(g_hooks[i].rva), g_hooks[i].expect_hex)) return 0;
    for (size_t i = 0; i < sizeof g_patches / sizeof g_patches[0]; i++)
        if (!bytes_match(RVA(g_patches[i].rva), g_patches[i].expect_hex)) return 0;
    return 1;
}

static DWORD WINAPI patch_thread(void *arg) {
    (void)arg;
    // SteamStub decrypts .text after DLL initialisation; wait for the real code.
    DWORD start = GetTickCount();
    while (!all_sites_ready()) {
        if (GetTickCount() - start > 60000) {
            for (size_t i = 0; i < sizeof g_hooks / sizeof g_hooks[0]; i++)
                if (!bytes_match(RVA(g_hooks[i].rva), g_hooks[i].expect_hex))
                    logf("site %s (rva 0x%x) does not match", g_hooks[i].name, g_hooks[i].rva);
            for (size_t i = 0; i < sizeof g_patches / sizeof g_patches[0]; i++)
                if (!bytes_match(RVA(g_patches[i].rva), g_patches[i].expect_hex))
                    logf("site %s (rva 0x%x) does not match", g_patches[i].name, g_patches[i].rva);
            logf("unsupported game version: mod disabled, nothing was patched");
            return 0;
        }
        Sleep(1);
    }

    int32_t *row = (int32_t *)RVA(RVA_PRESET_ROW + 0x10); // {min, max, cur}
    if (row[0] != ROW_FIRST_VALUE || row[1] != ROW_FIRST_VALUE + PRESET_COUNT_ORIG - 1) {
        logf("preset row descriptor unexpected (%d..%d): mod disabled", row[0], row[1]);
        return 0;
    }

    for (size_t i = 0; i < sizeof g_hooks / sizeof g_hooks[0]; i++) {
        if (!install_hook(&g_hooks[i])) {
            logf("failed to install hook %s", g_hooks[i].name);
            return 0;
        }
    }
    for (size_t i = 0; i < sizeof g_patches / sizeof g_patches[0]; i++) {
        if (!install_patch(&g_patches[i])) {
            logf("failed to apply patch %s", g_patches[i].name);
            return 0;
        }
    }
    row[1] = NEW_ROW_VALUE; // let the Controls selector reach the new preset
    logf("installed (%u ms after load)", (unsigned)(GetTickCount() - start));
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(inst);
        InitializeCriticalSection(&g_log_cs);
        InitializeCriticalSection(&g_text_cs);
        g_base = (uint8_t *)GetModuleHandleW(NULL);
        DWORD n = GetModuleFileNameW(inst, g_log_path, MAX_PATH);
        wchar_t *slash = n ? wcsrchr(g_log_path, L'\\') : NULL;
        if (slash) wcscpy(slash + 1, L"tetris_better.log");
        else wcscpy(g_log_path, L"tetris_better.log");
        DeleteFileW(g_log_path);
        logf("tetris-better loaded, exe base %p", (void *)g_base);
        HANDLE t = CreateThread(NULL, 0, patch_thread, NULL, 0, NULL);
        if (t) CloseHandle(t);
    }
    return TRUE;
}
