// Crisis AI - simple thread-safe file + debugger logger.
#pragma once
#include <string>

namespace crisis::log {

enum class Level { Debug, Info, Warn, Error };

// Opens <logDir>/frontend.log (appending). Safe to call once at startup.
void Init(const std::wstring& logDir);
void Write(Level level, const char* fmt, ...);
std::wstring LogFilePath();

} // namespace crisis::log

#define CLOG_D(...) ::crisis::log::Write(::crisis::log::Level::Debug, __VA_ARGS__)
#define CLOG_I(...) ::crisis::log::Write(::crisis::log::Level::Info,  __VA_ARGS__)
#define CLOG_W(...) ::crisis::log::Write(::crisis::log::Level::Warn,  __VA_ARGS__)
#define CLOG_E(...) ::crisis::log::Write(::crisis::log::Level::Error, __VA_ARGS__)
