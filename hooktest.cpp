// Tests the mod against the REAL gearbox code without starting the game:
// maps FlatOut2.exe at 0x400000, fakes Player/Car/Gearbox and calls 0x46FA50.
// Usage: hooktest <FlatOut2.exe> [memory image]
// Compressed EXEs (Steam build 242397) contain no readable code, so they additionally need an image
// of the unpacked module (0x400000, SizeOfImage bytes) saved from the memory of the running process.
#include "hshifter.cpp"
#pragma optimize("", off)   // otherwise the optimizer drops loop iterations around the foreign code
static int fails = 0;
static BYTE player[0x1000], car[0x8000], host[0x21000], flow[0x2000];
static BYTE* gb = car + 0x5F4;
static const DWORD MAP_SIZE = 0x545000;
#define I(p, o) (*(int*)((p) + (o)))
#define F(p, o) (*(float*)((p) + (o)))

static void Tick(int paddle = 0, int n = 1) {
    I(player, 0x664) = paddle;
    for (int i = 0; i < n; i++) {
        void* pl = player; float dt = 0.01f; DWORD fn = 0x46FA50;
        __asm {
            pushad
            push dt
            push pl
            call fn
            popad
        }
        // The game's clutch state machine (0x4421D0, thiscall)
        void* g = gb; DWORD f2 = 0x4421D0;
        __asm {
            pushad
            push dt
            mov ecx, g
            call f2
            popad
        }
    }
}
static void Check(const char* what, int want) {
    bool ok = I(gb, 0x48) == want && I(gb, 0x40) == want;
    if (!ok) fails++;
    printf("%-58s target %2d, gear %2d, expected %2d  %s\n", what, I(gb, 0x48), I(gb, 0x40), want, ok ? "OK" : "FAILED");
}
// Copies the EXE sections to their original address (memory was reserved by the parent process).
static BYTE* MapGame(const char* path, const char* image) {
    BYTE* base = (BYTE*)0x400000;
    FILE* f = nullptr;
    if (fopen_s(&f, image ? image : path, "rb") || !f) return nullptr;
    static BYTE raw[0x600000];
    size_t size = fread(raw, 1, sizeof raw, f); fclose(f);
    if (image) { memcpy(base, raw, min(size, (size_t)MAP_SIZE)); return base; }
    IMAGE_NT_HEADERS32* nt = (IMAGE_NT_HEADERS32*)(raw + ((IMAGE_DOS_HEADER*)raw)->e_lfanew);
    IMAGE_SECTION_HEADER* s = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++)
        memcpy(base + s[i].VirtualAddress, raw + s[i].PointerToRawData, min(s[i].SizeOfRawData, s[i].Misc.VirtualSize));
    return base;
}
static void Expect(const char* what, bool ok) { if (!ok) fails++; printf("%-58s %s\n", what, ok ? "OK" : "FAILED"); }

// Self-check: must find the code wherever it is and must reject every relevant change.
static bool SelfCheckTests(const BYTE* game) {
    using namespace selfcheck;
    const u32 base = 0x400000;
    GameCode g;
    const char* err = Run(game, MAP_SIZE, base, g);
    printf("Self-check: %s, hook %08lX, GameFlow %08lX\n", err ? err : "passed", g.hook, g.flowPtr);
    // The remaining tests call the game code at the known addresses.
    if (err || g.hook != 0x46FDC5 || g.flowPtr != 0x8E8410) return false;
    g_game = g;

    BYTE* c = (BYTE*)VirtualAlloc(nullptr, MAP_SIZE + 0x2000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    GameCode h;
    // Different version: all code moved by 1230h bytes
    memset(c, 0xCC, 0x1230); memcpy(c + 0x1230, game, MAP_SIZE);
    Expect("Self-check finds moved code", !Run(c, MAP_SIZE + 0x1230, base, h) && h.hook == 0x46FDC5 + 0x1230 && h.flowPtr == 0x8E8410);

    // Change every fixed byte of every signature: each one must be noticed.
    memcpy(c, game, MAP_SIZE);
    int tested = 0, missed = 0;
    for (int i = 0; i < COUNT; i++) {
        u32 pos = 0; Find(game, MAP_SIZE, SIGS[i].bytes, pos);
        Pattern p = Parse(SIGS[i].bytes);
        // A window around the signature is enough: here it must no longer match.
        for (u32 k = 0; k < p.len; k++) {
            if (p.any[k]) continue;
            u32 dummy; tested++;
            c[pos + k] ^= 0x04;
            if (Find(c + pos, p.len, SIGS[i].bytes, dummy)) missed++;
            c[pos + k] ^= 0x04;
        }
    }
    printf("Signature bytes changed: %d, unnoticed: %d\n", tested, missed); if (missed || tested < 200) fails++;

    c[0x46FDC5 - base + 2] = 0x68; Expect("Rejects different shift request offset", Run(c, MAP_SIZE, base, h) != nullptr); c[0x46FDC5 - base + 2] = 0x64;
    c[0x46FDEC - base + 1] ^= 1;   Expect("Rejects different shift function", Run(c, MAP_SIZE, base, h) != nullptr); c[0x46FDEC - base + 1] ^= 1;
    c[0x42D423 - base] ^= 4;       Expect("Rejects contradicting GameFlow pointer", Run(c, MAP_SIZE, base, h) != nullptr); c[0x42D423 - base] ^= 4;
    memset(c + 0x46FDC5 - base, 0x90, 6); Expect("Rejects code hooked by another mod", Run(c, MAP_SIZE, base, h) != nullptr); memcpy(c + 0x46FDC5 - base, game + 0x46FDC5 - base, 6);
    memcpy(c + 0x500000, game + 0x46FD99 - base, 0x80); Expect("Rejects ambiguous code", Run(c, MAP_SIZE, base, h) != nullptr); memcpy(c + 0x500000, game + 0x500000, 0x80);
    Expect("Unchanged copy still passes", !Run(c, MAP_SIZE, base, h));
    VirtualFree(c, 0, MEM_RELEASE);

    // Live check of a foreign process image: this test program is not the game.
    Expect("Rejects a foreign program (after waiting)", WaitForGame(300) != nullptr);
    g_game = g;
    return true;
}
int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 2) { puts("Usage: hooktest <FlatOut2.exe> [memory image]"); return 1; }
    if (argc < 4) {   // parent: start child suspended, reserve 0x400000, let it run
        char cmd[1024]; sprintf_s(cmd, "\"%s\" \"%s\" \"%s\" child", argv[0], argv[1], argc > 2 ? argv[2] : "-");
        STARTUPINFOA si = { sizeof si }; PROCESS_INFORMATION pi;
        if (!CreateProcessA(nullptr, cmd, nullptr, nullptr, TRUE, CREATE_SUSPENDED, nullptr, nullptr, &si, &pi)) return 9;
        void* r = VirtualAllocEx(pi.hProcess, (void*)0x400000, MAP_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
        if (!r) { printf("0x400000 not free (%lu)\n", GetLastError()); TerminateProcess(pi.hProcess, 9); return 9; }
        ResumeThread(pi.hThread);
        WaitForSingleObject(pi.hProcess, 20000);
        DWORD c = 99; GetExitCodeProcess(pi.hProcess, &c);
        printf("Child process exited with 0x%lX\n", c);
        return (int)c;
    }
    strcpy_s(g_log, "nul");
    const GameVersion* v = IdentifyExe(argv[1]);
    printf("Version: %s\n", v ? v->name : "not in the list of tested versions");
    BYTE* m = MapGame(argv[1], strcmp(argv[2], "-") ? argv[2] : nullptr);
    if (!m) return 2;
    if (!SelfCheckTests(m)) return 2;

    // 0x442110 ends by calling other game code (0x441020, 0x41A650): disabled for the test.
    DWORD old;
    VirtualProtect((void*)0x441020, 1, PAGE_EXECUTE_READWRITE, &old); *(BYTE*)0x441020 = 0xC3;
    VirtualProtect((void*)0x41A650, 1, PAGE_EXECUTE_READWRITE, &old); *(BYTE*)0x41A650 = 0xC3;
    // Startup of a compressed EXE: code appears late, GameFlow even later. The mod must wait for both.
    static BYTE saved[0x40];
    memcpy(saved, (void*)0x46FDC5, sizeof saved); memset((void*)0x46FDC5, 0, sizeof saved);
    *(void**)0x8E8410 = nullptr;
    g_testBase = 0x400000; g_testSize = MAP_SIZE;
    bool timedOut = WaitForGame(100) != nullptr;
    static volatile LONG stage = 0;
    HANDLE th = CreateThread(nullptr, 0, [](void*) -> DWORD {
        Sleep(300); memcpy((void*)0x46FDC5, saved, sizeof saved); stage = 1;
        Sleep(300); stage = 2; *(void**)0x8E8410 = flow; return 0; }, nullptr, 0, nullptr);
    bool ready = !WaitForGame(5000) && stage == 2 && g_game.hook == 0x46FDC5;
    WaitForSingleObject(th, INFINITE);
    Expect("Waits for unpacking and game start", timedOut && ready);
    if (!InstallHook()) return 3;
    Expect("Hooked code is no longer accepted", WaitForGame(0) != nullptr);

    static DWORD snd[0x400]; snd[0] = (DWORD)car;   // drivetrain -> car body
    *(void**)0x696DC8 = host; *(void**)0x8E8410 = flow;
    I(player, 0x33C) = (int)car; I(player, 0x36C) = 1;
    I(host, 0x2087C) = 1000;
    I(flow, 0x464) = 3;
    I(gb, 0x10) = (int)snd; I(gb, 0x58) = 5;
    F(gb, 0xBC) = 0.05f; F(gb, 0xC0) = 0.05f;
    for (int g = -1; g <= 6; g++) { F(gb, 0x80 + g * 4) = 1.0f + g * 0.1f; F(gb, 0x60 + g * 4) = 1.0f; }

    for (int g = 1; g <= 5; g++) F(gb, 0xA0 + g * 4) = 10.0f * g;   // shift points of the automatic gearbox

    g_lever = LEVER_UNKNOWN; Tick(1); Tick(0, 30); Check("No wheel: paddle up", 1);
    g_lever = 0;  Tick(0, 30); Check("Centered lever at start forces nothing", 1);
    g_lever = 3;  Tick(0, 30); Check("Lever 3 (directly from 1)", 3);
    Tick(1); Tick(0, 30); Check("Paddle up with lever in 3", 4);
    Tick(-1); Tick(0, 30); Check("Paddle down with lever in 3", 3);
    g_lever = 6;  Tick(0, 30); Check("Lever 6, car has 5: highest gear", 5);
    Tick(-1); Tick(0, 30); Check("Paddle down despite lever in 6", 4);
    g_lever = 5;  Tick(0, 30); Check("Lever 5", 5);
    g_lever = 0;  Tick(0, 30); Check("Centered lever = neutral", 0);
    g_lever = -1; Tick(0, 30); Check("Reverse gear", -1);
    g_lever = 2;  Tick(0, 2); g_lever = 4; Tick(0, 30); Check("Moved during a shift: 2 then 4", 4);
    g_lever = LEVER_CENTER; Tick(0, 30); Check("Neutral disabled: center keeps gear", 4);
    g_lever = 2;  Tick(0, 30); Check("then lever 2", 2);
    I(player, 0x69C) = 2; Tick(0, 30); Check("Game forces neutral (countdown/reset)", 0);
    I(player, 0x69C) = 0; Tick(0, 30); Check("then lever gear engaged again", 2);
    I(flow, 0x464) = 6; g_lever = 4; Tick(0, 30); Check("Online: lever 4", 4);
    Tick(-1); Tick(0, 30); Check("Online: paddle works", 3);
    I(player, 0x36C) = 2; g_lever = 1; Tick(0, 30); Check("Online: remote player unaffected", 3); I(player, 0x36C) = 1;
    g_lever = 3; Tick(0, 30);
    I(flow, 0x464) = 10; g_lever = 1; Tick(0, 30); Check("Split screen: lever has no effect", 3);
    I(flow, 0x464) = 1; Tick(0, 30); Check("Career: lever 1", 1);
    I(player, 0x36C) = 2; g_lever = 5; Tick(0, 30); Check("Non-local player: lever has no effect", 1);
    // Automatic gearbox: result must be the same with and without the hook, whatever the lever does.
    I(player, 0x36C) = 1; I(player, 0x334) = 1;
    int res[3];
    for (int k = 0; k < 3; k++) {
        static const BYTE orig[6] = { 0x8B, 0x85, 0x64, 0x06, 0x00, 0x00 };
        if (k == 2) memcpy((void*)0x46FDC5, orig, 6);
        g_lever = k == 0 ? 2 : 3;
        I(gb, 0x40) = I(gb, 0x48) = 1; I(gb, 0x4C) = 0; F(player, 0x6A0) = F(player, 0x6A4) = 0; I(player, 0x6A8) = 0;
        Tick(0, 30);
        res[k] = I(gb, 0x48);
    }
    printf("Automatic (max %d): lever 2 -> %d, lever 3 -> %d, without hook -> %d  %s\n", I(gb, 0x58), res[0], res[1], res[2],
           res[0] == res[2] && res[1] == res[2] ? "OK" : (fails++, "FAILED"));
    printf(fails ? "\n%d FAILED\n" : "\nAll tests passed\n", fails);
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), fails);
}
