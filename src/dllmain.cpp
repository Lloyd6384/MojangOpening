#include <windows.h>
#include <mmsystem.h>
#include <filesystem>
#include <string>
#include <thread>
#include <chrono>

std::filesystem::path GetDllDir(HMODULE hModule) {
    wchar_t path[MAX_PATH] = {0};
    GetModuleFileNameW(hModule, path, MAX_PATH);
    return std::filesystem::path(path).parent_path();
}

void PlayIntroVideo(std::filesystem::path dllDir) {
    // Checks for intro.wmv first (100% supported in Wine/GPTK), then intro.mp4
    std::filesystem::path videoPath = dllDir / "intro.wmv";
    if (!std::filesystem::exists(videoPath)) {
        videoPath = dllDir / "intro.mp4";
    }
    if (!std::filesystem::exists(videoPath)) return;

    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);

    WNDCLASSW wc = {};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = L"MojangVideoSplash";
    RegisterClassW(&wc);

    HWND hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        L"MojangVideoSplash", L"",
        WS_POPUP | WS_VISIBLE,
        0, 0, screenW, screenH,
        nullptr, nullptr, wc.hInstance, nullptr
    );

    std::wstring openCmd = L"open \"" + videoPath.wstring() + L"\" type mpegvideo alias introvid style child parent " + std::to_wstring((uintptr_t)hwnd);
    mciSendStringW(openCmd.c_str(), nullptr, 0, nullptr);

    std::wstring putCmd = L"put introvid destination at 0 0 " + std::to_wstring(screenW) + L" " + std::to_wstring(screenH);
    mciSendStringW(putCmd.c_str(), nullptr, 0, nullptr);

    mciSendStringW(L"play introvid", nullptr, 0, nullptr);

    // Wait while video plays (up to 15 seconds safety limit)
    wchar_t status[64] = {0};
    for (int i = 0; i < 300; ++i) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        mciSendStringW(L"status introvid mode", status, 64, nullptr);
        if (wcscmp(status, L"stopped") == 0) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    mciSendStringW(L"close introvid", nullptr, 0, nullptr);
    DestroyWindow(hwnd);
    UnregisterClassW(L"MojangVideoSplash", wc.hInstance);
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved) {
    if (ul_reason_for_call == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
        auto dllDir = GetDllDir(hModule);
        std::thread([dllDir]() { PlayIntroVideo(dllDir); }).detach();
    }
    return TRUE;
}
