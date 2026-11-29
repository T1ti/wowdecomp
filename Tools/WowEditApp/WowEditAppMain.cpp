#include "StdAfx.h"
#include <cstdlib>
#include <float.h>
#include "WowEditApp.h"

// WowEdit64 / WowEdit32 entry point and engine fiber (port).
//
// As the 3.3.5 client (WoW/Source/Win32 and Win64 WinMain): Storm's run-time set-up before the C run-time, and the
// engine on a fiber with an 8 MB stack and the client's floating-point state. MFC keeps its own WinMain
// (AfxWinMain, which also sets up the executable's module state); CWowEditApp::Run moves to the fiber for the
// engine's main loop.

extern "C" int WinMainCRTStartup();

// Engine/Source/Storm/H/storm.h, which MFC files do not include (StdAfx.h).
void StormRtlInitialize();

extern "C" int start() {
    StormRtlInitialize();
    return WinMainCRTStartup();
}

struct EngineFiber {
    LPVOID m_caller;
    int (*m_function)(void* param);
    void* m_param;
    int m_result;
};

static void InvalidParameterHandler(const wchar_t* expression, const wchar_t* function, const wchar_t* file, unsigned int line, uintptr_t reserved) {
}

static void CALLBACK RunFiber(LPVOID parameter) {
    auto* fiber = static_cast<EngineFiber*>(parameter);
    _set_invalid_parameter_handler(InvalidParameterHandler);
    _clearfp();
#if defined(WOWDECOMP_ARCH_32)
    _control87(0x9001F, 0xFFFFFFFF);
#else
    _control87(0x9001F & ~(_MCW_PC | _MCW_IC), _MCW_DN | _MCW_EM | _MCW_RC);
#endif
    fiber->m_result = fiber->m_function(fiber->m_param);
    SwitchToFiber(fiber->m_caller);
}

int WowEditRunOnEngineFiber(int (*function)(void* param), void* param) {
    EngineFiber fiber = { ConvertThreadToFiber(nullptr), function, param, -1 };
    if (!fiber.m_caller) {
        return fiber.m_result;
    }

    LPVOID engineFiber = CreateFiberEx(0, 0x800000, 0, RunFiber, &fiber);
    if (engineFiber) {
        SwitchToFiber(engineFiber);
        DeleteFiber(engineFiber);
    }

    ConvertFiberToThread();
    return fiber.m_result;
}
