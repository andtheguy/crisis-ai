#include "process.h"
#include "log.h"
#include "paths.h"
#include <vector>

namespace crisis::proc {

static bool FileExists(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
static bool DirExists(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

std::wstring FindBackendDir() {
    std::wstring dir = paths::ExeDir();
    for (int i = 0; i < 5; ++i) {
        std::wstring cand = dir + L"\\backend";
        if (DirExists(cand + L"\\crisis_backend")) return cand;
        size_t s = dir.find_last_of(L"\\/");
        if (s == std::wstring::npos) break;
        dir = dir.substr(0, s);
    }
    return L"";
}

std::wstring FindBackendPython(const std::wstring& backendDir) {
    if (backendDir.empty()) return L"";
    for (const wchar_t* rel : { L"\\.venv\\Scripts\\python.exe", L"\\python\\python.exe" }) {
        std::wstring p = backendDir + rel;
        if (FileExists(p)) return p;
    }
    return L"";
}

std::wstring FindOllama() {
    wchar_t buf[MAX_PATH * 2];
    if (GetEnvironmentVariableW(L"LOCALAPPDATA", buf, MAX_PATH * 2)) {
        std::wstring p = std::wstring(buf) + L"\\Programs\\Ollama\\ollama.exe";
        if (FileExists(p)) return p;
    }
    DWORD n = SearchPathW(nullptr, L"ollama.exe", nullptr, MAX_PATH * 2, buf, nullptr);
    return n ? std::wstring(buf) : L"";
}

std::wstring UserEnvVar(const wchar_t* name) {
    wchar_t buf[2048]; DWORD size = sizeof(buf);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Environment", name, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, nullptr, buf, &size) == ERROR_SUCCESS)
        return buf;
    return L"";
}

bool ChildProcess::Start(const std::wstring& exe, const std::wstring& args, const std::wstring& cwd,
                         const std::wstring& logFile, bool killWithParent, const wchar_t* extraEnvName,
                         const std::wstring& extraEnvValue) {
    Terminate();
    SECURITY_ATTRIBUTES sa{ sizeof(sa), nullptr, TRUE };
    HANDLE log = INVALID_HANDLE_VALUE;
    if (!logFile.empty())
        log = CreateFileW(logFile.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                          OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    STARTUPINFOW si{ sizeof(si) };
    si.dwFlags = STARTF_USESHOWWINDOW | (log != INVALID_HANDLE_VALUE ? STARTF_USESTDHANDLES : 0);
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = log; si.hStdError = log; si.hStdInput = nullptr;

    // Environment block: current env + optional override + PYTHONIOENCODING for clean logs.
    std::vector<wchar_t> envBlock;
    {
        LPWCH env = GetEnvironmentStringsW();
        std::wstring skip = extraEnvName ? std::wstring(extraEnvName) + L"=" : L"";
        for (LPWCH p = env; *p; p += wcslen(p) + 1) {
            std::wstring kv(p);
            if (!skip.empty() && _wcsnicmp(kv.c_str(), skip.c_str(), skip.size()) == 0) continue;
            envBlock.insert(envBlock.end(), kv.begin(), kv.end()); envBlock.push_back(0);
        }
        FreeEnvironmentStringsW(env);
        auto add = [&](const std::wstring& kv) { envBlock.insert(envBlock.end(), kv.begin(), kv.end()); envBlock.push_back(0); };
        if (extraEnvName && !extraEnvValue.empty()) add(std::wstring(extraEnvName) + L"=" + extraEnvValue);
        add(L"PYTHONIOENCODING=utf-8");
        add(L"PYTHONUNBUFFERED=1");
        envBlock.push_back(0);
    }

    std::wstring cmd = L"\"" + exe + L"\" " + args;
    BOOL ok = CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, TRUE,
        CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | (killWithParent ? CREATE_SUSPENDED : 0),
        envBlock.data(), cwd.empty() ? nullptr : cwd.c_str(), &si, &m_pi);
    if (log != INVALID_HANDLE_VALUE) CloseHandle(log);
    if (!ok) {
        CLOG_E("CreateProcess failed (%lu) for %s", GetLastError(), paths::ToUtf8(cmd).c_str());
        m_pi = {};
        return false;
    }
    if (killWithParent) {
        m_job = CreateJobObjectW(nullptr, nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
        info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(m_job, JobObjectExtendedLimitInformation, &info, sizeof(info));
        AssignProcessToJobObject(m_job, m_pi.hProcess);
        ResumeThread(m_pi.hThread);
    }
    CLOG_I("Started pid %lu: %s", m_pi.dwProcessId, paths::ToUtf8(cmd).c_str());
    return true;
}

bool ChildProcess::Running() const {
    return m_pi.hProcess && WaitForSingleObject(m_pi.hProcess, 0) == WAIT_TIMEOUT;
}

DWORD ChildProcess::ExitCode() const {
    DWORD code = 0;
    if (m_pi.hProcess) GetExitCodeProcess(m_pi.hProcess, &code);
    return code;
}

void ChildProcess::Terminate() {
    if (m_job) { CloseHandle(m_job); m_job = nullptr; }  // KILL_ON_JOB_CLOSE ends the child
    if (m_pi.hProcess) CloseHandle(m_pi.hProcess);
    if (m_pi.hThread) CloseHandle(m_pi.hThread);
    m_pi = {};
}

} // namespace crisis::proc
