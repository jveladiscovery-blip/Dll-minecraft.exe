#include <windows.h>
#include <cstdio>
#include "Hooks.h"
#include "Logger.h"

// Emergency crash log using raw Win32 API — works even if CRT is broken
static void CrashLog(const char* msg) {
    HANDLE hFile = CreateFileA(
        "C:\\Users\\Public\\ShadowClient_crash.log",
        FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile != INVALID_HANDLE_VALUE) {
        DWORD written;
        WriteFile(hFile, msg, (DWORD)strlen(msg), &written, nullptr);
        WriteFile(hFile, "\r\n", 2, &written, nullptr);
        CloseHandle(hFile);
    }
}

// Implementation — can use C++ objects freely (std::string etc.)
static void MainThreadImpl(HMODULE hModule) {
    CrashLog("step1: before AllocConsole");
    AllocConsole();
    SetConsoleTitleA("ShadowClient");

    CrashLog("step2: before Logger::Init");
    Logger::Init();

    CrashLog("step3: before Logger::info");
    Logger::info("=== ShadowClient iniciado ===");

    CrashLog("step4: before Hooks::Init");
    Logger::info("Llamando Hooks::Init()...");
    Hooks::Init();

    CrashLog("step5: Hooks::Init done, waiting for eject");
    Logger::info("Hooks::Init() regreso. Esperando END para ejectar...");

    while (!Hooks::shouldEject)
        Sleep(100);

    Logger::info("Eyectando...");
    Hooks::Restore();
    FreeConsole();
}

// SEH wrapper — NO C++ objects here (MSVC C2712 restriction)
static DWORD WINAPI MainThread(LPVOID param) {
    HMODULE hModule = reinterpret_cast<HMODULE>(param);
    CrashLog("MainThread started");

    __try {
        MainThreadImpl(hModule);
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        char buf[256];
        sprintf_s(buf, "CRASH in MainThread! Exception code: 0x%08lX", GetExceptionCode());
        CrashLog(buf);
        Logger::crashNote(buf);
    }

    FreeLibraryAndExitThread(hModule, 0);
    return 0;
}

static LONG s_dllAttached = 0;

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved) {
    if (ul_reason_for_call == DLL_PROCESS_ATTACH) {
        // Prevent double-injection: only the first attach creates the thread
        if (InterlockedCompareExchange(&s_dllAttached, 1, 0) != 0)
            return TRUE;
        DisableThreadLibraryCalls(hModule);
        HANDLE hThread = CreateThread(nullptr, 0, MainThread, hModule, 0, nullptr);
        if (hThread) CloseHandle(hThread);
    }
    return TRUE;
}
