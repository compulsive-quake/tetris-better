#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <xinput.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "../include/tetris_better.h"

#define LOADER_VERSION L"2.0.0"
#define MOD_NAME "loader" // pipe of the test build: \\.\pipe\ppt2_loader

extern uint8_t *g_base;            // where PuyoPuyoTetris2.exe is loaded
extern wchar_t g_dir[260];         // the game folder, with a trailing backslash
extern wchar_t g_mods_dir[300];    // its mods folder, likewise
#define RVA(x) (g_base + (x))
void logf(const char *fmt, ...);

// hook.cpp
int code_is(uint32_t rva, const void *bytes, int n);
int hook(uint32_t rva, int steal, void *detour, void **next); // see tetris_better.h
void patch_code(uint32_t rva, const void *bytes, int n);
void *patch_ptr(void **slot, void *value); // import table or vtable entry; returns the old one
uint8_t *near_alloc(size_t n);

// mods.cpp
enum ModState { MOD_WAITING, MOD_RUNNING, MOD_FAILED };
struct Mod {
    wchar_t folder[64], dir[400], dll[100], icon[440];
    wchar_t name[64], version[24], author[64], about[400], error[200];
    ModState state;
    TbApi api;
    TbMod on;
};
enum { MAX_MODS = 64 };
extern Mod g_mods[MAX_MODS];
extern int g_mod_count;
void mods_find();   // reads the mods folder
void mods_start();  // loads the DLLs; the game's code must be decrypted
void mods_frame();
void mods_present(IDXGISwapChain *sc);
bool mods_want_input();
void mods_mouse(float x, float y, int what);

// input.cpp
enum { KEY_MODS = 0x10000 };       // the M key, only for us
bool input_install();
void input_window(HWND h);
uint32_t input_held();             // TB_* bits of all players together
uint32_t mod_buttons();            // the same for mods
int input_is_pad();
bool input_mouse_down();
bool input_blocked();              // the game must not see input now

// menu.cpp
bool menu_install();
void menu_frame();
bool menu_blocks();                // our window is open, or just closed with a button still down
bool menu_mouse(float x, float y, int what); // true: used up
bool menu_visible();
bool menu_take_dirty();
void menu_draw();
void menu_motion(float *x, float *y, float *alpha); // where the picture is now: offset in 1920x1080 units

// overlay.cpp
void overlay_present(IDXGISwapChain *sc);

#ifdef MOD_DEV // test build only, see dev.cpp
void dev_start();
void dev_tick();
void dev_present(IDXGISwapChain *sc);
bool dev_pad(DWORD i, XINPUT_STATE *s, DWORD *result);
SHORT WINAPI dev_key(int k);
extern volatile LONG g_speed;
#endif
