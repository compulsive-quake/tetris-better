// Tests without the game: the hook registry on code of our own, and loading good and broken mods. See unit.sh
#include "../src/loader.h"
#include <stdarg.h>
uint8_t *g_base; wchar_t g_dir[260], g_mods_dir[300];
void logf(const char *f, ...) { va_list a; va_start(a, f); printf("  log: "); vprintf(f, a); va_end(a); puts(""); }
bool menu_blocks() { return false; }
uint32_t mod_buttons() { return 0; }
int input_is_pad() { return 0; }
static int bad;
#define CHECK(x) do { bool ok_ = (x); printf("%s %s\n", ok_ ? "ok  " : "FAIL", #x); bad += !ok_; } while (0)

// mov eax, ecx; add eax, 1; nop...; ret   and further on a second function
static uint8_t code[64] __attribute__((aligned(16))) = {0x89, 0xc8, 0x83, 0xc0, 0x01, 0x90, 0x90, 0x90, 0x90, 0xc3};
static int (*n1)(int), (*n2)(int), (*n3)(int);
static int d1(int x) { return n1(x) * 10; }
static int d2(int x) { return n2(x) + 7; }
static int d3(int x) { return n3(x); }
int wmain(int, wchar_t **v) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    g_base = (uint8_t *)GetModuleHandleW(nullptr);
    uint32_t rva = (uint32_t)(code - g_base);
    DWORD old; VirtualProtect(code, 64, PAGE_EXECUTE_READWRITE, &old);
    auto f = (int (*)(int))(void *)code;
    uint8_t was[64]; memcpy(was, code, 64);
    CHECK(f(4) == 5 && code_is(rva, was, 10));
    CHECK(hook(rva, 5, (void *)d1, (void **)&n1) && f(4) == 50);
    CHECK(memcmp(code, was, 10) != 0 && code_is(rva, was, 10)); // changed, but only by a hook that can be shared
    CHECK(hook(rva, 5, (void *)d2, (void **)&n2) && f(4) == 57); // two mods on one function
    CHECK(!hook(rva + 2, 5, (void *)d3, (void **)&n3) && !n3 && f(4) == 57); // would cut our jump
    CHECK(!hook(rva, 4, (void *)d3, (void **)&n3) && !hook(rva, 5, nullptr, (void **)&n3));
    patch_code(rva + 20, "\x12", 1);
    CHECK(!code_is(rva + 20, was + 20, 1)); // a patch is a change
    uint8_t *m = near_alloc(100000), *m2 = near_alloc(40);
    CHECK(m && m2 && g_base - m < 0x7fffffff && m[99999] == 0 && (m2 + 40 <= m || m2 >= m + 100000));

    wcscpy(g_dir, v[1]); swprintf(g_mods_dir, 300, L"%lsmods\\", g_dir);
    mods_find(); mods_start();
    auto get = [](const wchar_t *folder) -> Mod & { for (int i = 0; i < g_mod_count; i++) if (!wcscmp(g_mods[i].folder, folder)) return g_mods[i]; static Mod none; return none; };
    CHECK(g_mod_count == 8);
    Mod &g = get(L"good");
    CHECK(g.state == MOD_RUNNING && !wcscmp(g.name, L"G\x00f6\x00f6" L"d Mod") && !wcscmp(g.version, L"1.2") && !wcscmp(g.about, L"a = b; c") && g.icon[0]);
    CHECK(get(L"noini").state == MOD_RUNNING && !wcscmp(get(L"noini").name, L"noini"));
    CHECK(get(L"empty").state == MOD_FAILED && get(L"twodlls").state == MOD_FAILED && get(L"broken").state == MOD_FAILED && get(L"foreign").state == MOD_FAILED && get(L"escape").state == MOD_FAILED);
    CHECK(get(L"refuses").state == MOD_FAILED && !wcscmp(get(L"refuses").error, L"Wrong game version"));
    CHECK(!mods_want_input());
    mods_frame(); mods_frame(); mods_frame(); // the test mod wants input from its third frame on
    CHECK(mods_want_input());
    printf(bad ? "%d FAILED\n" : "all passed\n", bad);
    return bad;
}
