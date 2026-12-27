// Finds the gearbox code by its machine code instead of by fixed addresses and verifies every
// assumption the mod relies on. If the code differs in any relevant way, the check fails.
#pragma once
#include <string.h>

typedef unsigned char  u8;
typedef unsigned long  u32;

struct GameCode {
    u32 hook = 0;       // address of "mov eax,[player+664h]" in the manual gearbox logic
    u32 flowPtr = 0;    // address of the global GameFlow pointer
};

namespace selfcheck {

// Relative operands and global addresses are wildcards (??). Structure offsets are fixed on purpose.
struct Signature { const char* name; const char* bytes; };
enum { MANUAL, BRAKE, SHIFT, GEARBOX, MODE, AI_TYPE, LOCAL_TYPE, REPLAY, PADDLE, COUNT };
static const Signature SIGS[COUNT] = {
    // Manual shifting: edx = 0, ebx = car, shift request at player+664h, target gear at gearbox+48h,
    // highest gear at gearbox+58h, call of the shift function, request reset.
    { "manual gearbox", "8B 8D 30 03 00 00 33 D2 3B CA 75 ?? 39 95 34 03 00 00 75 ?? 8B 44 24 2C 8B 8D 88 06 00 00 50 8B C3 "
                        "89 8B F4 1D 00 00 E8 ?? ?? ?? ?? 8B 85 64 06 00 00 3B C2 0F 84 ?? ?? ?? ?? 8B 4F 48 03 C8 83 F9 FF "
                        "0F 8C ?? ?? ?? ?? 3B 4F 58 0F 8F ?? ?? ?? ?? 8B F7 E8 ?? ?? ?? ?? 5F 5B 5E C7 85 64 06 00 00 00 00 00 00" },
    // Called right before the hook; must leave edx alone.
    { "brake helper",   "8A 88 F0 1D 00 00 84 C9 74 0D C7 80 F8 1D 00 00 00 00 80 3F C2 04 00 8B 4C 24 04 89 88 F8 1D 00 00 C2 04 00" },
    // Shift function: accepts -1..highest gear.
    { "shift function", "83 F9 FF 7C ?? 3B 4E 58 7F ?? 3B 4E 48 74 ?? 8B 46 4C 85 C0 89 4E 48" },
    // edi = gearbox = car+5F4h
    { "gearbox field",  "8B B3 34 06 00 00 8D BB F4 05 00 00 0F 84" },
    // GameFlow+464h = game mode, 10 = split screen
    { "game mode",      "8B 0D ?? ?? ?? ?? 83 B9 64 04 00 00 0A 74" },
    // player+36Ch = player type, 4 = AI
    { "player type AI", "8B 83 64 03 00 00 85 C0 74 ?? 83 BB 6C 03 00 00 04 74" },
    // player type 1 = local player, tied to GameFlow
    { "player type local", "83 BF 6C 03 00 00 01 75 ?? 8B 15 ?? ?? ?? ?? 83 BA 64 04 00 00" },
    // GameFlow+938h = replay flag
    { "replay flag",    "A1 ?? ?? ?? ?? 39 98 38 09 00 00 0F 85 ?? ?? ?? ?? 39 98 3C 09 00 00" },
    // The game's own paddle input writes -1 to player+664h.
    { "paddle input",   "C7 85 64 06 00 00 FF FF FF FF 8B 16 6A 06" },
};
static const u32 OFS_BRAKE_CALL = 0x27, OFS_HOOK = 0x2C, OFS_SHIFT_CALL = 0x53;

struct Pattern { u8 val[128]; bool any[128]; u32 len; };

static Pattern Parse(const char* s) {
    Pattern p; p.len = 0;
    while (*s && p.len < 128) {
        if (*s == ' ') { s++; continue; }
        int v = 0; bool any = *s == '?';
        for (int i = 0; i < 2; i++, s++) if (!any) v = v * 16 + (*s <= '9' ? *s - '0' : *s - 'A' + 10);
        p.val[p.len] = (u8)v; p.any[p.len++] = any;
    }
    return p;
}

// Number of matches (counting stops at 2), first match in pos.
static int Find(const u8* img, u32 size, const char* sig, u32& pos) {
    const Pattern p = Parse(sig);
    int hits = 0;
    if (size < p.len) return 0;
    const u8* end = img + size - p.len + 1;
    for (const u8* c = img; (c = (const u8*)memchr(c, p.val[0], end - c)) != nullptr; ) {
        u32 i = 1;
        while (i < p.len && (p.any[i] || c[i] == p.val[i])) i++;
        if (i == p.len) { if (!hits) pos = (u32)(c - img); if (++hits == 2) return 2; }
        if (++c >= end) break;
    }
    return hits;
}

static u32 U32(const u8* p) { u32 v; memcpy(&v, p, 4); return v; }

// img: copy of the module as it is in memory, base: its load address.
// Returns nullptr on success, otherwise the name of the check that failed.
static const char* Run(const u8* img, u32 size, u32 base, GameCode& out) {
    u32 at[COUNT] = {};
    for (int i = 0; i < COUNT; i++)
        if (Find(img, size, SIGS[i].bytes, at[i]) != 1) return SIGS[i].name;   // missing or ambiguous

    // The calls next to the hook must lead to exactly the functions verified above.
    u32 m = at[MANUAL];
    if (m + OFS_BRAKE_CALL + 5 + U32(img + m + OFS_BRAKE_CALL + 1) != at[BRAKE]) return "call of brake helper";
    if (m + OFS_SHIFT_CALL + 5 + U32(img + m + OFS_SHIFT_CALL + 1) != at[SHIFT]) return "call of shift function";

    // Three independent places must agree on the GameFlow pointer, and it must lie inside the module.
    u32 flow = U32(img + at[MODE] + 2);
    if (flow != U32(img + at[LOCAL_TYPE] + 11) || flow != U32(img + at[REPLAY] + 1)) return "GameFlow pointer";
    if (flow < base || flow - base > size - 4) return "GameFlow pointer range";

    out.hook = base + m + OFS_HOOK;
    out.flowPtr = flow;
    return nullptr;
}

} // namespace selfcheck
