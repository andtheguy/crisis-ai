#include "log.h"
#include <windows.h>
#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <share.h>

namespace crisis::log {
namespace {
std::mutex g_mutex;
FILE* g_file = nullptr;
std::wstring g_path;
const char* LevelName(Level l) {
    switch (l) {
    case Level::Debug: return "DEBUG";
    case Level::Info:  return "INFO ";
    case Level::Warn:  return "WARN ";
    default:           return "ERROR";
    }
}
} // namespace

void Init(const std::wstring& logDir) {
    std::lock_guard<std::mutex> lock(g_mutex);
    CreateDirectoryW(logDir.c_str(), nullptr);
    g_path = logDir + L"\\frontend.log";
    // Binary append: messages are already UTF-8. (Text mode with ccs=UTF-8 would make the
    // CRT reject narrow fputs() calls with an invalid-parameter fast-fail.)
    g_file = _wfsopen(g_path.c_str(), L"ab", _SH_DENYNO);
}

std::wstring LogFilePath() { return g_path; }

void Write(Level level, const char* fmt, ...) {
    char msg[4096];
    va_list args;
    va_start(args, fmt);
    vsnprintf(msg, sizeof(msg), fmt, args);
    va_end(args);

    SYSTEMTIME st; GetLocalTime(&st);
    char line[4300];
    snprintf(line, sizeof(line), "%04d-%02d-%02d %02d:%02d:%02d.%03d [%s] %s\r\n",
             st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
             st.wMilliseconds, LevelName(level), msg);

    std::lock_guard<std::mutex> lock(g_mutex);
    OutputDebugStringA(line);
    if (g_file) { fputs(line, g_file); fflush(g_file); }
}

} // namespace crisis::log
