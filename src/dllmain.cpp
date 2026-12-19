#include <windows.h>
#include <mmsystem.h>
#include <filesystem>
#include <string>
#include <thread>
#include <chrono>

// Exact Mojang Studios Crimson Red (#EF323D)
constexpr COLORREF MOJANG_RED = RGB(239, 50, 61);
static HBRUSH g_mojangBrush = nullptr;

// Helper to find the main Minecraft window
HWND FindMinecraftWindow() {
    DWORD pid = GetCurrentProcessId();
    HWND found = nullptr;
    EnumWindows([](HWND hwnd, LPARAM lParam) -> BOOL {
        DWORD wndPid = 0;
        GetWindowThreadProcessId(hwnd, &wndPid);
        if (wndPid == GetCurrentProcessId() && IsWindowVisible(hwnd) && GetWindow(hwnd, GW_OWNER) == nullptr) {
            RECT r;
            GetClientRect(hwnd, &r);
            if (r.right > 200 && r.bottom > 200) {
                *reinterpret_cast<HWND*>(lParam) = hwnd;
                return FALSE;
            }
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&found));
    return found;
}

// Calculates centered 16:9 rectangle inside any resized window size
void UpdateVideoBounds(HWND overlayWnd, int wndW, int wndH) {
    if (wndW <= 0 || wndH <= 0) return;
    const double targetAspect = 16.0 / 9.0;
    double currentAspect = static_cast<double>(wndW) / static_cast<double>(wndH);

    int vidW = wndW;
    int vidH = wndH;
    int vidX = 0;
    int vidY = 0;

    if (currentAspect > targetAspect) {
        // Window is wider than 16:9 -> pillarbox with Mojang Red on left/right
        vidW = static_cast<int>(wndH * targetAspect);
        vidX = (wndW - vidW) / 2;
    } else if (currentAspect < targetAspect) {
        // Window is taller than 16:9 -> letterbox with Mojang Red on top/bottom
        vidH = static_cast<int>(wndW / targetAspect);
        vidY = (wndH - vidH) / 2;
    }

    std::wstring putCmd = L"put introvid destination at " +
        std::to_wstring(vidX) + L" " + std::to_wstring(vidY) + L" " +
        std::to_wstring(vidW) + L" " + std::to_wstring(vidH);
    mciSendStringW(putCmd.c_str(), nullptr, 0, nullptr);
    InvalidateRect(overlayWnd, nullptr, TRUE);
}

LRESULT CALLBACK SplashWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_ERASEBKGND) {
        HDC hdc = reinterpret_cast<HDC>(wParam);
        RECT rc;
        GetClientRect(hwnd, &rc);
        FillRect(hdc, &rc, g_mojangBrush);
        return 1;
    }
    if (msg == WM_SIZE) {
        UpdateVideoBounds(hwnd, LOWORD(lParam), HIWORD(lParam));
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

std::filesystem::path GetDllDir(HMODULE hModule) {
    wchar_t path[MAX_PATH] = {0};
    GetModuleFileNameW(hModule, path, MAX_PATH);
    return std::filesystem::path(path).parent_path();
}

void PlayIntroVideo(std::filesystem::path dllDir) {
    std::filesystem::path videoPath = dllDir / "intro.wmv";
    if (!std::filesystem::exists(videoPath)) videoPath = dllDir / "intro.mp4";
    if (!std::filesystem::exists(videoPath)) return;

    g_mojangBrush = CreateSolidBrush(MOJANG_RED);

    // Wait up to 3 seconds for Minecraft's window to appear, or fall back to desktop
    HWND mcWnd = nullptr;
    for (int i = 0; i < 60 && !mcWnd; ++i) {
        mcWnd = FindMinecraftWindow();
        if (!mcWnd) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    RECT rc = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    if (mcWnd) GetClientRect(mcWnd, &rc);

    WNDCLASSW wc = {};
    wc.lpfnWndProc = SplashWndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hbrBackground = g_mojangBrush;
    wc.lpszClassName = L"MojangResponsiveSplash";
    RegisterClassW(&wc);

    HWND overlayWnd = CreateWindowExW(
        mcWnd ? 0 : (WS_EX_TOPMOST | WS_EX_TOOLWINDOW),
        L"MojangResponsiveSplash", L"",
        (mcWnd ? WS_CHILD : WS_POPUP) | WS_VISIBLE | WS_CLIPSIBLINGS,
        0, 0, rc.right - rc.left, rc.bottom - rc.top,
        mcWnd, nullptr, wc.hInstance, nullptr
    );

    std::wstring openCmd = L"open \"" + videoPath.wstring() + L"\" type mpegvideo alias introvid style child parent " + std::to_wstring((uintptr_t)overlayWnd);
    mciSendStringW(openCmd.c_str(), nullptr, 0, nullptr);

    UpdateVideoBounds(overlayWnd, rc.right - rc.left, rc.bottom - rc.top);
    mciSendStringW(L"play introvid", nullptr, 0, nullptr);

    RECT lastRc = rc;
    wchar_t status[64] = {0};
    for (int i = 0; i < 300; ++i) {
        // Track live window resizes on Minecraft's window
        if (mcWnd) {
            RECT curRc;
            if (GetClientRect(mcWnd, &curRc) &&
                (curRc.right != lastRc.right || curRc.bottom != lastRc.bottom)) {
                lastRc = curRc;
                SetWindowPos(overlayWnd, HWND_TOP, 0, 0, curRc.right, curRc.bottom, SWP_NOACTIVATE);
                UpdateVideoBounds(overlayWnd, curRc.right, curRc.bottom);
            }
        }

        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }

        mciSendStringW(L"status introvid mode", status, 64, nullptr);
        if (wcscmp(status, L"stopped") == 0) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(33));
    }

    mciSendStringW(L"close introvid", nullptr, 0, nullptr);
    DestroyWindow(overlayWnd);
    UnregisterClassW(L"MojangResponsiveSplash", wc.hInstance);
    DeleteObject(g_mojangBrush);
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved) {
    if (ul_reason_for_call == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
        auto dllDir = GetDllDir(hModule);
        std::thread([dllDir]() { PlayIntroVideo(dllDir); }).detach();
    }
    return TRUE;
}
