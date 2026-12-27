// FlatOut 2 H-shifter mod. Loaded by Ultimate ASI Loader (e.g. winmm.dll).
// Hook: "mov eax,[ebp+664h]" in the manual gearbox logic (human players only), found by selfcheck.h.
#include "shifter_input.h"
#include "gearlogic.h"
#include "selfcheck.h"
#include <bcrypt.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>

static const char MOD_VERSION[] = "2026.12.27";   // release date, keep in sync with README.md

static char g_ini[MAX_PATH], g_log[MAX_PATH];
static volatile LONG g_lever = LEVER_UNKNOWN;
static GearLogic g_logic;
static bool g_debug = false;

static void Log(const char* fmt, ...) {
    FILE* f = nullptr;
    if (fopen_s(&f, g_log, "a") || !f) return;
    SYSTEMTIME t; GetLocalTime(&t);
    fprintf(f, "%02d:%02d:%02d.%03d  ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list a; va_start(a, fmt); vfprintf(f, fmt, a); va_end(a);
    fputc('\n', f);
    fclose(f);
}

// ---------------------------------------------------------------- Game version

// Versions tested in the game. Only used for the log: whether the mod runs is decided by the self-check.
struct GameVersion { const char* name; DWORD size; const char* sha256; };
static const GameVersion VERSIONS[] = {
    { "Steam build 26563770", 3004832, "b7f691d098a167ad0c6c6ff4604de6f653efdcf93b6acbdd03960973a122641f" },
    { "Steam build 242397",   1071616, "08f55b1a9df7799e42b875a35b5fafbf10e27e7b395f99124f6a653059e9a00a" },
};

static bool Sha256(const BYTE* data, DWORD size, char (&hex)[65]) {
    BYTE h[32];
    BCRYPT_ALG_HANDLE alg = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) return false;
    BCRYPT_HASH_HANDLE hh = nullptr;
    bool ok = BCryptCreateHash(alg, &hh, nullptr, 0, nullptr, 0, 0) == 0;
    if (ok) {
        ok = BCryptHashData(hh, (PUCHAR)data, size, 0) == 0 && BCryptFinishHash(hh, h, 32, 0) == 0;
        BCryptDestroyHash(hh);
    }
    BCryptCloseAlgorithmProvider(alg, 0);
    if (ok) for (int i = 0; i < 32; i++) sprintf_s(hex + i * 2, 3, "%02x", h[i]);
    return ok;
}

// Returns nullptr for untested versions.
static const GameVersion* IdentifyExe(const char* path) {
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return nullptr;
    const GameVersion* found = nullptr;
    DWORD size = GetFileSize(f, nullptr);
    for (const GameVersion& v : VERSIONS) {
        if (v.size != size) continue;
        BYTE* buf = (BYTE*)malloc(size);
        DWORD got = 0;
        char hex[65];
        if (buf && SetFilePointer(f, 0, nullptr, FILE_BEGIN) == 0 && ReadFile(f, buf, size, &got, nullptr) && got == size &&
            Sha256(buf, size, hex) && strcmp(hex, v.sha256) == 0) found = &v;
        free(buf);
        if (found) break;
    }
    CloseHandle(f);
    return found;
}

static GameCode g_game;
static u32 g_testBase = 0, g_testSize = 0;   // set by hooktest only

// Copies the game module page by page. Safe even while it is still unpacking.
static bool CopyModule(u8*& buf, u32& base, u32& size) {
    if (g_testBase) { base = g_testBase; size = g_testSize; }
    else {
        base = (u32)GetModuleHandleA(nullptr);
        IMAGE_NT_HEADERS32* nt = (IMAGE_NT_HEADERS32*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
        size = nt->OptionalHeader.SizeOfImage;
    }
    if (!buf) buf = (u8*)VirtualAlloc(nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!buf) return false;
    for (u32 o = 0; o < size; o += 0x1000) {
        SIZE_T got = 0;
        if (!ReadProcessMemory(GetCurrentProcess(), (void*)(base + o), buf + o, min(size - o, 0x1000ul), &got)) memset(buf + o, 0, min(size - o, 0x1000ul));
    }
    return true;
}

// Waits until the gearbox code is in memory (some EXEs unpack themselves first) and the game itself
// is running, then checks again. Returns nullptr on success, otherwise the name of the failed check.
static const char* WaitForGame(DWORD timeoutMs) {
    u8* buf = nullptr;
    u32 base, size;
    const char* err = "out of memory";
    DWORD start = GetTickCount();
    while (CopyModule(buf, base, size) && (err = selfcheck::Run(buf, size, base, g_game)) != nullptr) {
        if (GetTickCount() - start > timeoutMs) break;
        Sleep(200);
    }
    if (!err) {
        while (!*(void* volatile*)g_game.flowPtr) Sleep(20);   // set by the game's own startup code
        CopyModule(buf, base, size);
        err = selfcheck::Run(buf, size, base, g_game);
    }
    if (buf) VirtualFree(buf, 0, MEM_RELEASE);
    return err;
}

// ---------------------------------------------------------------- Hook

static int __cdecl WishHook(BYTE* player, BYTE* gearbox, BYTE* car) {
    int wish = *(int*)(player + 0x664);
    const BYTE* flow = *(BYTE**)g_game.flowPtr;
    if (!flow || *(int*)(player + 0x36C) != 1) return wish;       // local player only
    int mode = *(int*)(flow + 0x464);
    if (mode == 10) return wish;                                  // split screen (online = 6 is allowed)
    if (*(int*)(flow + 0x938)) return wish;                       // replay

    int target = *(int*)(gearbox + 0x48), maxGear = *(int*)(gearbox + 0x58);
    if (maxGear < 1 || maxGear > 10 || target < -1 || target > maxGear) return wish;   // implausible: hands off
    int r = g_logic.Step(car, g_lever, wish, target, maxGear);
    if (g_debug && r) {
        static int lt = -100, lr = -100;
        if (lt != target || lr != r) Log("Lever %ld, paddles %d: gear %d -> %d (max %d)", g_lever, wish, target, target + r, maxGear);
        lt = target; lr = r;
    }
    return r;
}

// Replaces "mov eax,[ebp+664h]". ebp = Player, edi = Gearbox, ebx = Car; edx must stay 0.
static __declspec(naked) void HookStub() {
    __asm {
        push ecx
        push edx
        push ebx
        push edi
        push ebp
        call WishHook
        add  esp, 12
        pop  edx
        pop  ecx
        ret
    }
}

static bool InstallHook() {
    BYTE* at = (BYTE*)g_game.hook;
    DWORD old;
    if (!VirtualProtect(at, 6, PAGE_EXECUTE_READWRITE, &old)) return false;
    BYTE code[6] = { 0xE8, 0, 0, 0, 0, 0x90 };
    *(DWORD*)(code + 1) = (DWORD)&HookStub - (DWORD)(at + 5);
    memcpy(at, code, 6);
    VirtualProtect(at, 6, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, 6);
    return true;
}

// ---------------------------------------------------------------- Wheel

static const char DEFAULT_INI[] =
"; FlatOut 2 H-shifter mod. Changes take effect the next time the game starts.\r\n"
"; To uninstall, delete FlatOut2_HShifter.asi.\r\n"
"\r\n"
"[General]\r\n"
"Enabled=1\r\n"
"; 1 = centered lever means neutral, 0 = the last gear stays engaged\r\n"
"NeutralInCenter=1\r\n"
"; How long (ms) the lever must stay centered before neutral is engaged.\r\n"
"; Avoids brief neutral while moving between gears.\r\n"
"NeutralDelay=120\r\n"
"; 1 = write every gear change to FlatOut2_HShifter.log\r\n"
"Logging=0\r\n"
"\r\n"
"[Wheel]\r\n"
"; USB IDs in hexadecimal. ProductID=0 uses the vendor's first wheel.\r\n"
"VendorID=046D\r\n"
"ProductID=0\r\n"
"\r\n"
"[Buttons]\r\n"
"; Button numbers starting at 1 (as shown in Windows joy.cpl), 0 = not assigned\r\n"
"Gear1=13\r\n"
"Gear2=14\r\n"
"Gear3=15\r\n"
"Gear4=16\r\n"
"Gear5=17\r\n"
"Gear6=18\r\n"
"Reverse=19\r\n";

static int IniInt(const char* sec, const char* key, int def) { return (int)GetPrivateProfileIntA(sec, key, def, g_ini); }
static WORD IniHex(const char* sec, const char* key, const char* def) {
    char b[32]; GetPrivateProfileStringA(sec, key, def, b, sizeof b, g_ini);
    return (WORD)strtoul(b, nullptr, 16);
}

static DWORD WINAPI Worker(void* inst) {
    char exe[MAX_PATH];
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    DeleteFileA(g_log);
    Log("FlatOut 2 H-Shifter Mod, version %s", MOD_VERSION);

    if (GetFileAttributesA(g_ini) == INVALID_FILE_ATTRIBUTES) {
        HANDLE f = CreateFileA(g_ini, GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
        if (f != INVALID_HANDLE_VALUE) { DWORD n; WriteFile(f, DEFAULT_INI, sizeof DEFAULT_INI - 1, &n, nullptr); CloseHandle(f); }
    }
    if (!IniInt("General", "Enabled", 1)) { Log("Disabled in the INI file."); return 0; }
    const GameVersion* version = IdentifyExe(exe);
    Log("Game version: %s", version ? version->name : "not tested yet, relying on the self-check");
    if (const char* err = WaitForGame(60000)) {
        Log("Self-check failed (%s): incompatible game version or another mod changed the code. Mod stays off.", err);
        return 0;
    }

    bool neutral = IniInt("General", "NeutralInCenter", 1) != 0;
    DWORD delay = (DWORD)IniInt("General", "NeutralDelay", 120);
    g_debug = IniInt("General", "Logging", 0) != 0;
    WORD vid = IniHex("Wheel", "VendorID", "046D"), pid = IniHex("Wheel", "ProductID", "0");
    int btn[7];   // [0] = R, [1..6] = gears
    btn[0] = IniInt("Buttons", "Reverse", 19);
    for (int g = 1; g <= 6; g++) {
        char key[8]; sprintf_s(key, "Gear%d", g);
        btn[g] = IniInt("Buttons", key, 12 + g);
    }

    WheelReader wheel;
    if (!wheel.Init((HINSTANCE)inst)) { Log("DirectInput not available, mod stays off."); return 0; }
    if (!InstallHook()) { Log("Could not install the hook."); return 0; }
    Log("Self-check passed (hook %08lX), mod active.", g_game.hook);

    bool open = false, reported = false;
    DWORD nextTry = 0, centerSince = 0;
    bool inCenter = false;
    BYTE b[128];
    for (;;) {
        Sleep(4);
        DWORD now = GetTickCount();
        if (!open) {
            if ((LONG)(now - nextTry) < 0) continue;
            nextTry = now + 3000;
            open = wheel.Open(vid, pid);
            if (open) Log("Wheel: %s (%04X:%04X)", wheel.name, wheel.vid, wheel.pid);
            else if (!reported) { Log("No matching wheel found, still searching."); reported = true; }
            if (!open) continue;
            inCenter = false;
        }
        if (!wheel.Read(b)) {
            // Lost or unplugged: lever position is unknown, paddles keep working.
            InterlockedExchange(&g_lever, LEVER_UNKNOWN);
            wheel.Close();
            open = false; reported = false;
            nextTry = now + 1000;
            continue;
        }
        int gear = LEVER_CENTER;
        for (int g = 0; g <= 6; g++)
            if (btn[g] >= 1 && btn[g] <= 128 && b[btn[g] - 1]) { gear = g ? g : -1; break; }
        if (gear != LEVER_CENTER) {
            inCenter = false;
            InterlockedExchange(&g_lever, gear);
        } else {
            if (!inCenter) { inCenter = true; centerSince = now; }
            if (now - centerSince >= delay || g_lever == LEVER_UNKNOWN)
                InterlockedExchange(&g_lever, neutral ? 0 : LEVER_CENTER);
        }
    }
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, void*) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(inst);
        char p[MAX_PATH];
        GetModuleFileNameA(inst, p, MAX_PATH);
        char* dot = strrchr(p, '.');
        if (!dot) return TRUE;
        *dot = 0;
        sprintf_s(g_ini, "%s.ini", p);
        sprintf_s(g_log, "%s.log", p);
        HANDLE t = CreateThread(nullptr, 0, Worker, inst, 0, nullptr);
        if (t) CloseHandle(t);
    }
    return TRUE;
}
