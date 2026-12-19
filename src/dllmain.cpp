#include <windows.h>
#include <mmsystem.h>
#include <gdiplus.h>
#include <filesystem>
#include <thread>
#include <chrono>

std::filesystem::path GetDllDir(HMODULE hModule) {
    wchar_t path[MAX_PATH] = {0};
    GetModuleFileNameW(hModule, path, MAX_PATH);
    return std::filesystem::path(path).parent_path();
}

void RunSplashOverlay(std::filesystem::path dllDir) {
    Gdiplus::GdiplusStartupInput gdiplusStartupInput;
    ULONG_PTR gdiplusToken;
    Gdiplus::GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, nullptr);

    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);

    WNDCLASSW wc = {};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"MojangStandaloneSplash";
    RegisterClassW(&wc);

    // Standard WS_POPUP with BitBlt (renders reliably in Blockintosh Wine/GPTK)
    HWND hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        L"MojangStandaloneSplash", L"",
        WS_POPUP | WS_VISIBLE,
        0, 0, screenW, screenH,
        nullptr, nullptr, wc.hInstance, nullptr
    );

    auto logoPath = dllDir / "logo.png";
    Gdiplus::Image* logo = std::filesystem::exists(logoPath) ? new Gdiplus::Image(logoPath.c_str()) : nullptr;

    HDC hdcWnd = GetDC(hwnd);
    HDC hdcMem = CreateCompatibleDC(hdcWnd);
    HBITMAP hbmMem = CreateCompatibleBitmap(hdcWnd, screenW, screenH);
    HGDIOBJ hOld = SelectObject(hdcMem, hbmMem);

    // 90 frames (~3 seconds at 30 FPS) synced with mojang.wav
    for (int frame = 0; frame <= 90; ++frame) {
        float t = frame / 90.0f;

        Gdiplus::Graphics g(hdcMem);
        g.Clear(Gdiplus::Color(255, 255, 255, 255)); // Classic Mojang white backdrop

        if (logo && logo->GetWidth() > 0) {
            float scale = 0.92f + (0.08f * t);
            int drawW = static_cast<int>(logo->GetWidth() * scale);
            int drawH = static_cast<int>(logo->GetHeight() * scale);
            g.DrawImage(logo, (screenW - drawW) / 2, (screenH - drawH) / 2, drawW, drawH);
        } else {
            // Classic orange-red Mojang emblem + animated progress bar
            Gdiplus::SolidBrush mojangOrange(Gdiplus::Color(255, 239, 50, 61));
            int boxSize = static_cast<int>(120 * (0.85f + 0.15f * (t < 0.3f ? t / 0.3f : 1.0f)));
            g.FillRectangle(&mojangOrange, (screenW - boxSize) / 2, (screenH / 2) - boxSize, boxSize, boxSize);

            int barW = 420;
            int barH = 14;
            int barX = (screenW - barW) / 2;
            int barY = (screenH / 2) + 60;
            Gdiplus::Pen borderPen(Gdiplus::Color(255, 239, 50, 61), 3);
            g.DrawRectangle(&borderPen, barX, barY, barW, barH);
            g.FillRectangle(&mojangOrange, barX + 4, barY + 4, static_cast<int>((barW - 8) * t), barH - 8);
        }

        BitBlt(hdcWnd, 0, 0, screenW, screenH, hdcMem, 0, 0, SRCCOPY);

        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(33));
    }

    delete logo;
    SelectObject(hdcMem, hOld);
    DeleteObject(hbmMem);
    DeleteDC(hdcMem);
    ReleaseDC(hwnd, hdcWnd);
    DestroyWindow(hwnd);
    UnregisterClassW(L"MojangStandaloneSplash", wc.hInstance);
    Gdiplus::GdiplusShutdown(gdiplusToken);
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved) {
    if (ul_reason_for_call == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
        auto dllDir = GetDllDir(hModule);
        auto soundPath = dllDir / "mojang.wav";
        if (std::filesystem::exists(soundPath)) {
            PlaySoundW(soundPath.c_str(), nullptr, SND_FILENAME | SND_ASYNC);
        }
        std::thread([dllDir]() { RunSplashOverlay(dllDir); }).detach();
    }
    return TRUE;
}
