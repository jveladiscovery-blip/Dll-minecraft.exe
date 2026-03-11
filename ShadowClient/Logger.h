#pragma once
#include <deque>
#include <string>
#include <windows.h>

// Logger -- thread-safe log buffer rendered in the ImGui debug tab.
// All state is heap-allocated via Init() to avoid static init issues in DLLs.
namespace Logger {
    void Init();  // Call once before any logging (allocates internal state)

    void info (const char* msg);
    void warn (const char* msg);
    void error(const char* msg);

    // Overloads for std::string (call sites that use string concatenation)
    void info (const std::string& msg);
    void warn (const std::string& msg);
    void error(const std::string& msg);

    // SEH-safe: pure Win32 API, no C++ objects. Use inside __except handlers.
    void crashNote(const char* msg);

    // Thread-safe snapshot of log buffer for ImGui display.
    std::deque<std::string> snapshot();
}
