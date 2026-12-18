// Crisis AI - child process helpers: locate the backend, spawn hidden processes, job object.
#pragma once
#include <string>
#include <windows.h>

namespace crisis::proc {

// Finds <root>\backend by walking up from the exe folder (works for bin\Release-x64 and packaged layouts).
std::wstring FindBackendDir();
// backend\.venv\Scripts\python.exe if present, else "" (caller reports a setup error).
std::wstring FindBackendPython(const std::wstring& backendDir);
// %LOCALAPPDATA%\Programs\Ollama\ollama.exe or ollama.exe on PATH; "" if not installed.
std::wstring FindOllama();
// Reads a persisted user environment variable (HKCU\Environment), e.g. OLLAMA_MODELS set via setx.
std::wstring UserEnvVar(const wchar_t* name);

class ChildProcess {
public:
    ~ChildProcess() { Terminate(); }
    // Starts hidden. If `killWithParent`, the process is put in a job that ends when Crisis AI exits.
    bool Start(const std::wstring& exe, const std::wstring& args, const std::wstring& cwd,
               const std::wstring& logFile, bool killWithParent, const wchar_t* extraEnvName = nullptr,
               const std::wstring& extraEnvValue = L"");
    bool Running() const;
    DWORD ExitCode() const;
    void Terminate();
    DWORD Pid() const { return m_pi.dwProcessId; }

private:
    PROCESS_INFORMATION m_pi{};
    HANDLE m_job = nullptr;
};

} // namespace crisis::proc
