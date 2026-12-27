// Prints wheel button presses. Usage: shiftertest [seconds]
#include "shifter_input.h"
#include <stdio.h>
#include <stdlib.h>
int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    WheelReader w;
    if (!w.Init(GetModuleHandleA(nullptr)) || !w.Open(0x046D, 0)) { puts("No Logitech wheel found."); return 1; }
    printf("Device: %s (%04X:%04X)\n", w.name, w.vid, w.pid);
    int secs = argc > 1 ? atoi(argv[1]) : 60;
    BYTE now[128], old[128] = {};
    DWORD t0 = GetTickCount();
    bool first = true;
    while (GetTickCount() - t0 < (DWORD)secs * 1000) {
        if (w.Read(now)) {
            for (int i = 0; i < 128; i++) if (now[i] != old[i])
                printf("%6lu ms  Button %d %s%s\n", GetTickCount() - t0, i + 1, now[i] ? "pressed" : "released", first ? " (initial state)" : "");
            memcpy(old, now, sizeof old);
            first = false;
        }
        Sleep(4);
    }
    puts("Done.");
}
