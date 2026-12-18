// Crisis AI - well-known filesystem locations.
#pragma once
#include <string>

namespace crisis::paths {

std::wstring ExeDir();        // folder containing crisis.exe
std::wstring DataDir();       // %LOCALAPPDATA%\CrisisAI (created on demand)
std::wstring LogDir();        // DataDir()\logs
std::string  ToUtf8(const std::wstring& w);
std::wstring FromUtf8(const std::string& s);

} // namespace crisis::paths
