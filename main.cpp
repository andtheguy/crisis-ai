// Crisis AI - desktop frontend entry point (Win32 + Direct3D 11 + Dear ImGui).
#include <windows.h>
#include <dwmapi.h>
#include <objbase.h>
#include <shellapi.h>
#include <string>

#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"

#include "core/log.h"
#include "core/paths.h"
#include "platform/dx11_device.h"
#include "ui/app.h"
#include "ui/theme.h"
#include "../res/resource.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace {
crisis::Dx11Device g_dx;
UINT g_resizeW = 0, g_resizeH = 0;

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp)) return 1;
    switch (msg) {
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED) { g_resizeW = LOWORD(lp); g_resizeH = HIWORD(lp); }
        return 0;
    case WM_GETMINMAXINFO: {
        auto* mmi = reinterpret_cast<MINMAXINFO*>(lp);
        mmi->ptMinTrackSize.x = 900; mmi->ptMinTrackSize.y = 600;
        return 0;
    }
    case WM_SYSCOMMAND:
        if ((wp & 0xfff0) == SC_KEYMENU) return 0;
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void StyleTitleBar(HWND hwnd) {
    BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &dark, sizeof(dark));
    COLORREF caption = RGB(0x14, 0x14, 0x17);
    DwmSetWindowAttribute(hwnd, 35 /*DWMWA_CAPTION_COLOR (Win11)*/, &caption, sizeof(caption));
}

struct Options { int selfTestFrames = 0; };
Options ParseArgs() {
    Options o;
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    for (int i = 1; argv && i < argc; ++i) {
        std::wstring a = argv[i];
        if (a == L"--selftest") o.selfTestFrames = 180;
    }
    if (argv) LocalFree(argv);
    return o;
}
} 

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int nCmdShow) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    crisis::log::Init(crisis::paths::LogDir());
    Options opt = ParseArgs();
    CLOG_I("Crisis AI frontend starting (selftest=%d)", opt.selfTestFrames);

    WNDCLASSEXW wc = { sizeof(wc) };
    wc.style = CS_CLASSDC;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON));
    wc.hIconSm = wc.hIcon;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"CrisisAIWindow";
    RegisterClassExW(&wc);

    float dpi = ImGui_ImplWin32_GetDpiScaleForMonitor(MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY));
    int winW = (int)(1360 * dpi), winH = (int)(860 * dpi);
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"Crisis AI", WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, winW, winH, nullptr, nullptr, hInst, nullptr);
    StyleTitleBar(hwnd);

    if (!g_dx.Create(hwnd)) {
        MessageBoxW(hwnd, L"Direct3D 11 could not be initialised. See the log in %LOCALAPPDATA%\\CrisisAI\\logs.",
                    L"Crisis AI", MB_ICONERROR);
        return 1;
    }
    ShowWindow(hwnd, opt.selfTestFrames ? SW_SHOWNOACTIVATE : nCmdShow);
    UpdateWindow(hwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    static std::string iniPath = crisis::paths::ToUtf8(crisis::paths::DataDir() + L"\\imgui.ini");
    io.IniFilename = iniPath.c_str();

    crisis::theme::LoadFonts(dpi);
    crisis::theme::ApplyStyle(dpi);
    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_dx.Device(), g_dx.Context());

    crisis::App app;
    app.Init(g_dx.Device());

    const float clear[4] = { 0x0E / 255.f, 0x0E / 255.f, 0x10 / 255.f, 1.f };
    int frame = 0;
    bool running = true;
    while (running) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT) running = false;
        }
        if (!running) break;
        if (g_dx.Occluded() && !opt.selfTestFrames) { Sleep(10); g_dx.Present(true); continue; }
        if (g_resizeW) { g_dx.Resize(g_resizeW, g_resizeH); g_resizeW = g_resizeH = 0; }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        if (opt.selfTestFrames) app.SetPage((frame / 40) % 4);  
        app.Frame(io.DisplaySize.x, io.DisplaySize.y);
        ImGui::Render();
        g_dx.BeginFrame(clear);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        g_dx.Present(true);

        ++frame;
        if (opt.selfTestFrames && frame >= opt.selfTestFrames) {
            CLOG_I("SELFTEST PASS: rendered %d frames at %.0fx%.0f, avg %.1f fps", frame,
                   io.DisplaySize.x, io.DisplaySize.y, io.Framerate);
            running = false;
        }
    }

    CLOG_I("Shutting down");
    app.Shutdown();
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    g_dx.Destroy();
    DestroyWindow(hwnd);
    UnregisterClassW(wc.lpszClassName, hInst);
    CoUninitialize();
    return 0;
}
