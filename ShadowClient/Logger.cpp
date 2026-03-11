#include "Logger.h"
#include <ctime>
#include <cstdio>
#include <cstring>

namespace Logger {

    // All state is pointers — trivially zero-initialized, no C++ constructors.
    static HANDLE            s_hFile    = nullptr;
    static HANDLE            s_hConsole = nullptr;
    static CRITICAL_SECTION* s_cs       = nullptr;
    static std::deque<std::string>* s_logs = nullptr;
    static bool              s_inited   = false;

    // Open log file using Win32 API (called from Init, not static init)
    static void openFile() {
        HANDLE h = CreateFileA(
            "C:\\Users\\Public\\ShadowClient.log",
            GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
            nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        s_hFile = (h != INVALID_HANDLE_VALUE) ? h : nullptr;
    }

    void Init() {
        if (s_inited) return;
        openFile();
        s_cs = new CRITICAL_SECTION;
        InitializeCriticalSection(s_cs);
        s_logs = new std::deque<std::string>();
        s_hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
        s_inited = true;
    }

    static void addEntry(const char* level, const char* msg) {
        // Build entry string using C arrays (no C++ objects needed)
        char tb[12];
        time_t t = time(nullptr);
        struct tm tm_info;
        localtime_s(&tm_info, &t);
        strftime(tb, sizeof(tb), "%H:%M:%S", &tm_info);

        char entry[512];
        _snprintf_s(entry, sizeof(entry), _TRUNCATE, "[%s] [%s] %s", tb, level, msg);

        // 1. Write to log file FIRST (always works, even before Init)
        if (s_hFile) {
            char line[520];
            _snprintf_s(line, sizeof(line), _TRUNCATE, "%s\r\n", entry);
            DWORD written;
            WriteFile(s_hFile, line, (DWORD)strlen(line), &written, nullptr);
            FlushFileBuffers(s_hFile);
        }

        // 2. Add to deque for ImGui display (only after Init)
        if (s_inited && s_cs && s_logs) {
            EnterCriticalSection(s_cs);
            if (s_logs->size() >= 300u)
                s_logs->pop_front();
            s_logs->push_back(entry);
            LeaveCriticalSection(s_cs);
        }

        // 3. Write to console
        if (s_hConsole && s_hConsole != INVALID_HANDLE_VALUE) {
            char line[540];
            _snprintf_s(line, sizeof(line), _TRUNCATE, "[ShadowClient] %s\n", entry);
            DWORD written;
            WriteConsoleA(s_hConsole, line, (DWORD)strlen(line), &written, nullptr);
        }
    }

    void info (const char* msg)           { addEntry("INFO",  msg); }
    void warn (const char* msg)           { addEntry("WARN",  msg); }
    void error(const char* msg)           { addEntry("ERROR", msg); }
    void info (const std::string& msg)    { addEntry("INFO",  msg.c_str()); }
    void warn (const std::string& msg)    { addEntry("WARN",  msg.c_str()); }
    void error(const std::string& msg)    { addEntry("ERROR", msg.c_str()); }

    // SEH-safe crash note — pure C, safe inside __except
    void crashNote(const char* msg) {
        if (!s_hFile) return;
        DWORD written;
        WriteFile(s_hFile, "[CRASH] ", 8, &written, nullptr);
        WriteFile(s_hFile, msg, (DWORD)strlen(msg), &written, nullptr);
        WriteFile(s_hFile, "\r\n", 2, &written, nullptr);
        FlushFileBuffers(s_hFile);
    }

    // Thread-safe copy of log buffer for ImGui
    std::deque<std::string> snapshot() {
        std::deque<std::string> result;
        if (s_inited && s_cs && s_logs) {
            EnterCriticalSection(s_cs);
            result = *s_logs;
            LeaveCriticalSection(s_cs);
        }
        return result;
    }
}
