// Reads the wheel buttons through DirectInput 8 (non-exclusive, background),
// so it interferes with neither the game nor force feedback.
#pragma once
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <dinput.h>

class WheelReader {
public:
    char  name[MAX_PATH] = "";
    WORD  vid = 0, pid = 0;

    bool Init(HINSTANCE inst) {
        WNDCLASSA wc = {};
        wc.lpfnWndProc = DefWindowProcA;
        wc.hInstance = inst;
        wc.lpszClassName = "FO2HShifterHidden";
        RegisterClassA(&wc);
        hwnd = CreateWindowExA(0, wc.lpszClassName, "", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, inst, nullptr);
        return hwnd && SUCCEEDED(DirectInput8Create(inst, DIRECTINPUT_VERSION, IID_IDirectInput8A, (void**)&di, nullptr));
    }

    // wantVid/wantPid: 0 = any. Without a PID only devices of type "driving" are accepted.
    bool Open(WORD wantVid, WORD wantPid) {
        Close();
        Search s = { wantVid, wantPid, false, {} };
        di->EnumDevices(DI8DEVCLASS_GAMECTRL, EnumCb, &s, DIEDFL_ATTACHEDONLY);
        if (!s.found) return false;
        if (FAILED(di->CreateDevice(s.inst.guidInstance, &dev, nullptr))) { dev = nullptr; return false; }
        if (FAILED(dev->SetDataFormat(&c_dfDIJoystick2)) ||
            FAILED(dev->SetCooperativeLevel(hwnd, DISCL_BACKGROUND | DISCL_NONEXCLUSIVE))) { Close(); return false; }
        dev->Acquire();
        lstrcpynA(name, s.inst.tszProductName, MAX_PATH);
        vid = LOWORD(s.inst.guidProduct.Data1);
        pid = HIWORD(s.inst.guidProduct.Data1);
        return true;
    }

    void Close() { if (dev) { dev->Unacquire(); dev->Release(); dev = nullptr; } }

    // false = device lost
    bool Read(BYTE (&buttons)[128]) {
        MSG m;
        while (PeekMessageA(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageA(&m);
        if (!dev) return false;
        DIJOYSTATE2 st;
        if (FAILED(dev->Poll()) && FAILED(dev->Acquire())) return false;
        if (FAILED(dev->GetDeviceState(sizeof st, &st))) return false;
        for (int i = 0; i < 128; i++) buttons[i] = (st.rgbButtons[i] & 0x80) ? 1 : 0;
        return true;
    }

private:
    struct Search { WORD vid, pid; bool found; DIDEVICEINSTANCEA inst; };
    static BOOL CALLBACK EnumCb(const DIDEVICEINSTANCEA* d, void* p) {
        Search* s = (Search*)p;
        if (s->vid && LOWORD(d->guidProduct.Data1) != s->vid) return DIENUM_CONTINUE;
        if (s->pid ? HIWORD(d->guidProduct.Data1) != s->pid
                   : GET_DIDEVICE_TYPE(d->dwDevType) != DI8DEVTYPE_DRIVING) return DIENUM_CONTINUE;
        s->inst = *d; s->found = true;
        return DIENUM_STOP;
    }
    HWND hwnd = nullptr;
    IDirectInput8A* di = nullptr;
    IDirectInputDevice8A* dev = nullptr;
};
