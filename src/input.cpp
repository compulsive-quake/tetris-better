// Input is read, and withheld from the game while a screen of ours or of a mod is open, where it enters the process:
// XInput for pads, window messages and GetAsyncKeyState for the keyboard and mouse.
#include "loader.h"

static volatile LONG g_pad_btn[4], g_key_btn;
static volatile bool g_pad_last; // the last button came from a pad
static DWORD g_pad_at[4];
int input_is_pad() { return g_pad_last; }
bool input_blocked() { return menu_blocks() || mods_want_input(); }

static uint32_t from_xinput(const XINPUT_GAMEPAD &g) {
    static const uint16_t map[][2] = {{XINPUT_GAMEPAD_A, TB_A}, {XINPUT_GAMEPAD_B, TB_B}, {XINPUT_GAMEPAD_X, TB_X}, {XINPUT_GAMEPAD_Y, TB_Y},
        {XINPUT_GAMEPAD_DPAD_UP, TB_UP}, {XINPUT_GAMEPAD_DPAD_DOWN, TB_DOWN}, {XINPUT_GAMEPAD_DPAD_LEFT, TB_LEFT}, {XINPUT_GAMEPAD_DPAD_RIGHT, TB_RIGHT},
        {XINPUT_GAMEPAD_LEFT_SHOULDER, TB_LB}, {XINPUT_GAMEPAD_RIGHT_SHOULDER, TB_RB}, {XINPUT_GAMEPAD_START, TB_START}, {XINPUT_GAMEPAD_BACK, TB_VIEW}};
    uint32_t b = 0;
    for (auto &m : map) if (g.wButtons & m[0]) b |= m[1];
    if (g.sThumbLY > 18000) b |= TB_UP; else if (g.sThumbLY < -18000) b |= TB_DOWN;
    else if (g.sThumbLX > 18000) b |= TB_RIGHT; else if (g.sThumbLX < -18000) b |= TB_LEFT;
    return b;
}
static uint32_t from_key(WPARAM vk) {
    switch (vk) {
    case VK_UP: return TB_UP; case VK_DOWN: return TB_DOWN; case VK_LEFT: return TB_LEFT; case VK_RIGHT: return TB_RIGHT;
    case VK_RETURN: return TB_A; case VK_ESCAPE: case VK_BACK: return TB_B; case VK_DELETE: case 'X': return TB_X; case 'S': return TB_Y;
    case VK_SPACE: return TB_START; case 'Q': return TB_LB; case 'E': return TB_RB; case 'M': return KEY_MODS;
    }
    return 0;
}

static DWORD(WINAPI *orig_GetState)(DWORD, XINPUT_STATE *);
static DWORD WINAPI hk_GetState(DWORD i, XINPUT_STATE *s) {
    DWORD r;
#ifdef MOD_DEV
    if (!dev_pad(i, s, &r))
#endif
    r = orig_GetState(i, s);
    if (i < 4) {
        g_pad_btn[i] = r ? 0 : (LONG)from_xinput(s->Gamepad);
        if (g_pad_btn[i]) g_pad_last = true;
        g_pad_at[i] = GetTickCount();
        if (!r && input_blocked()) memset(&s->Gamepad, 0, sizeof s->Gamepad);
    }
    return r;
}

// The game reads every menu button (any pad, or the keyboard) through this one function.
static uint32_t *(*orig_ReadInput)(void *self, uint32_t *out, uint32_t player);
static uint32_t *hk_ReadInput(void *self, uint32_t *out, uint32_t player) {
    uint32_t *r = orig_ReadInput(self, out, player);
    if (input_blocked()) { memset(out, 0, 24); memset(out + 7, 0, 0x54 - 28); }
    return r;
}
uint32_t input_held() {
    void *self = *(void **)RVA(0x1ed6738);
    if (!self || !orig_ReadInput) return 0;
    uint32_t b[21], all = g_key_btn;
    for (int i = 0; i < 4; i++) {
        orig_ReadInput(self, b, i);
#ifndef MOD_DEV // with its faked focus, the test build would hear Enter from the real keyboard here
        all |= *b & 0xfff; // whatever else the game supports
#endif
        if (GetTickCount() - g_pad_at[i] < 250) all |= g_pad_btn[i];
    }
    return all;
}
uint32_t mod_buttons() { return menu_blocks() ? 0 : input_held() & 0xffff; }

static SHORT(WINAPI *orig_KeyState)(int);
static SHORT WINAPI hk_KeyState(int k) { return input_blocked() ? 0 : orig_KeyState(k); }
bool input_mouse_down() { return orig_KeyState && (orig_KeyState(VK_LBUTTON) & 0x8000); }

static WNDPROC orig_WndProc;
static LRESULT CALLBACK hk_WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
#ifdef MOD_DEV
    if ((m >= WM_KEYFIRST && m <= WM_KEYLAST) || (m >= WM_MOUSEFIRST && m <= WM_MOUSELAST)) {
        INPUT_MESSAGE_SOURCE from = {};
        GetCurrentInputMessageSource(&from);
        bool real = from.originId == IMO_HARDWARE; // somebody at the computer; the test's messages are posted
        static LONG moves;
        if (m != WM_MOUSEMOVE || moves++ < 3) logf("dev: %s message %x (%llx) at %d,%d", real ? "ignored a real" : "posted", m, (uint64_t)w, (short)LOWORD(l), (short)HIWORD(l));
        if (real) return 0;
    }
#endif
    if (m == WM_KEYUP || m == WM_SYSKEYUP) InterlockedAnd(&g_key_btn, ~(LONG)from_key(w));
    if (m == WM_KEYDOWN) { InterlockedOr(&g_key_btn, (LONG)from_key(w)); g_pad_last = false; }
    if (m == WM_KILLFOCUS) g_key_btn = 0;
    if (m == WM_MOUSEMOVE || m == WM_LBUTTONDOWN || m == WM_LBUTTONUP || m == WM_RBUTTONDOWN) {
        static LPARAM at;
        if (m != WM_MOUSEMOVE || l != at) g_pad_last = false; // Windows repeats moves without movement
        at = l;
        RECT r;
        if (GetClientRect(h, &r) && r.right > 0 && r.bottom > 0) {
            float x = (short)LOWORD(l) * 1920.f / r.right, y = (short)HIWORD(l) * 1080.f / r.bottom;
            int what = m == WM_LBUTTONDOWN ? TB_MOUSE_DOWN : m == WM_LBUTTONUP ? TB_MOUSE_UP : m == WM_RBUTTONDOWN ? TB_MOUSE_RIGHT : TB_MOUSE_MOVE;
            if (menu_mouse(x, y, what)) return 0;
            mods_mouse(x, y, what);
        }
    }
    if ((m == WM_KEYDOWN || m == WM_CHAR || (m >= WM_LBUTTONDOWN && m <= WM_MOUSELAST)) && input_blocked()) return 0;
    return CallWindowProcW(orig_WndProc, h, m, w, l);
}
void input_window(HWND h) { // on the presenting thread, once the window exists
    if (orig_WndProc || !h || !GetWindowThreadProcessId(h, nullptr)) return;
    orig_WndProc = (WNDPROC)GetWindowLongPtrW(h, GWLP_WNDPROC);
    SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)hk_WndProc);
}

bool input_install() {
    if (!code_is(0x2b0b80, "\x80\xb9\xe4\x02\x00\x00\x00\x4c\x8b\xc9", 10)) return false;
    if (!hook(0x2b0b80, 10, (void *)hk_ReadInput, (void **)&orig_ReadInput)) return false;
    // another DLL may have replaced these entries already: go on to whatever is there. Set first, a call may come at once.
    orig_GetState = *(decltype(orig_GetState) *)RVA(0x782a60);
    patch_ptr((void **)RVA(0x782a60), (void *)hk_GetState);
#ifdef MOD_DEV
    orig_KeyState = dev_key;
#else
    orig_KeyState = *(decltype(orig_KeyState) *)RVA(0x7827a0);
#endif
    patch_ptr((void **)RVA(0x7827a0), (void *)hk_KeyState);
    return true;
}
