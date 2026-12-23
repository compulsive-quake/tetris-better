// Code patching. All hooks, ours and the mods', go through one registry, so that several can share a function.
#include "loader.h"

struct Site { uint32_t rva; int steal; uint8_t old[32]; void **target; };
static Site g_site[256];
static int g_sites;
static SRWLOCK g_lock = SRWLOCK_INIT; // mods may patch from their own threads

static uint8_t *raw_near_alloc(size_t n) {
    static uint8_t *at, *end;
    n = (n + 15) & ~(size_t)15;
    if ((size_t)(end - at) < n) {
        size_t block = n > 0x10000 ? (n + 0xffff) & ~(size_t)0xffff : 0x10000;
        uint8_t *t = nullptr;
        for (uint8_t *p = g_base - block; !t && p > g_base - 0x70000000; p -= 0x10000)
            t = (uint8_t *)VirtualAlloc((void *)((uintptr_t)p & ~(uintptr_t)0xffff), block, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (!t) return nullptr;
        at = t; end = t + block;
    }
    uint8_t *r = at;
    at += n;
    return r;
}
uint8_t *near_alloc(size_t n) {
    AcquireSRWLockExclusive(&g_lock);
    uint8_t *r = raw_near_alloc(n);
    ReleaseSRWLockExclusive(&g_lock);
    return r;
}
int code_is(uint32_t rva, const void *bytes, int n) {
    AcquireSRWLockShared(&g_lock);
    bool same = true;
    for (int i = 0; same && i < n; i++) {
        uint8_t b = *RVA(rva + i);
        for (int s = 0; s < g_sites; s++) if (rva + i >= g_site[s].rva && rva + i < g_site[s].rva + 5) b = g_site[s].old[rva + i - g_site[s].rva];
        same = b == ((const uint8_t *)bytes)[i];
    }
    ReleaseSRWLockShared(&g_lock);
    return same;
}
void patch_code(uint32_t rva, const void *bytes, int n) {
    DWORD old;
    if (!VirtualProtect(RVA(rva), n, PAGE_EXECUTE_READWRITE, &old)) { logf("cannot write to %x", rva); return; }
    memcpy(RVA(rva), bytes, n);
    VirtualProtect(RVA(rva), n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), RVA(rva), n);
}
static void jump(uint8_t *at, const void *to) { // jmp [rip+0]; 14 bytes, changes no register
    at[0] = 0xff; at[1] = 0x25; memset(at + 2, 0, 4); memcpy(at + 6, &to, 8);
}
int hook(uint32_t rva, int steal, void *detour, void **next) {
    bool ok = false;
    AcquireSRWLockExclusive(&g_lock);
    Site *s = nullptr;
    bool clash = steal < 5 || steal > 32 || !detour || !next;
    for (int i = 0; i < g_sites; i++) {
        if (g_site[i].rva == rva) s = &g_site[i];
        else if (rva < g_site[i].rva + 5 && g_site[i].rva < rva + steal) clash = true; // our jump would be cut in half
    }
    if (s && !clash) { *next = *s->target; InterlockedExchangePointer(s->target, detour); ok = true; } // the newest runs first and goes on to the one before
    else if (!clash && g_sites < 256) {
        // +0 jmp [rip+2], +8 the detour, +16 the moved instructions and the way back
        uint8_t *t = raw_near_alloc(80);
        if (t) {
            static const uint8_t to_slot[6] = {0xff, 0x25, 2, 0, 0, 0};
            memcpy(t, to_slot, 6);
            memcpy(t + 8, &detour, 8);
            memcpy(t + 16, RVA(rva), steal);
            jump(t + 16 + steal, RVA(rva) + steal);
            s = &g_site[g_sites];
            s->rva = rva; s->steal = steal; s->target = (void **)(t + 8);
            memcpy(s->old, RVA(rva), steal);
            g_sites++;
            *next = t + 16;
            uint8_t j[5] = {0xe9};
            int32_t rel = (int32_t)(t - (RVA(rva) + 5));
            memcpy(j + 1, &rel, 4);
            patch_code(rva, j, 5);
            ok = true;
        }
    }
    ReleaseSRWLockExclusive(&g_lock);
    if (!ok) logf("hook at %x failed%s", rva, clash ? ": overlaps another one" : "");
    return ok;
}
void *patch_ptr(void **slot, void *value) {
    DWORD old;
    VirtualProtect(slot, 8, PAGE_READWRITE, &old);
    void *was = InterlockedExchangePointer(slot, value);
    VirtualProtect(slot, 8, old, &old);
    return was;
}
