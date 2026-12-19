#include "mod/MyMod.h"
#include <ll/api/mod/RegisterHelper.h>
#include <windows.h>
#include <mmsystem.h>
#include <gdiplus.h>
#include <filesystem>
#include <thread>
#include <chrono>

namespace my_mod {

void RunSplashAnimation(std::filesystem::path modDir) {
    Gdiplus::GdiplusStartupInput gdiplusStartupInput;
    ULONG_PTR gdiplusToken;
    Gdiplus::GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, nullptr);

    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);

    WNDCLASSW wc = {};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"MojangOpeningSplash";
    RegisterClassW(&wc);

    HWND hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED,
        L"MojangOpeningSplash", L"",
        WS_POPUP | WS_VISIBLE,
        0, 0, screenW, screenH,
        nullptr, nullptr, wc.hInstance, nullptr
    );

    auto logoPath = modDir / "logo.png";
    Gdiplus::Image* logo = std::filesystem::exists(logoPath) ? new Gdiplus::Image(logoPath.c_str()) : nullptr;

    HDC hdcScreen = GetDC(nullptr);
    HDC hdcMem = CreateCompatibleDC(hdcScreen);
    HBITMAP hbmMem = CreateCompatibleBitmap(hdcScreen, screenW, screenH);
    HGDIOBJ hOld = SelectObject(hdcMem, hbmMem);

    // 90 frames (~3 seconds at 30 FPS) synced with mojang.wav
    for (int frame = 0; frame <= 90; ++frame) {
        float t = frame / 90.0f;
        BYTE alpha = 255;
        if (t < 0.2f) alpha = static_cast<BYTE>((t / 0.2f) * 255);
        else if (t > 0.85f) alpha = static_cast<BYTE>(((1.0f - t) / 0.15f) * 255);

        Gdiplus::Graphics g(hdcMem);
        g.Clear(Gdiplus::Color(255, 239, 50, 61)); // Classic Mojang crimson backdrop

        if (logo && logo->GetWidth() > 0) {
            float scale = 1.0f + (0.06f * t); // Subtle zoom-in animation
            int drawW = static_cast<int>(logo->GetWidth() * scale);
            int drawH = static_cast<int>(logo->GetHeight() * scale);
            g.DrawImage(logo, (screenW - drawW) / 2, (screenH - drawH) / 2, drawW, drawH);
        } else {
            // Animated geometric Mojang emblem + loading bar if no logo.png is provided
            Gdiplus::SolidBrush whiteBrush(Gdiplus::Color(255, 255, 255, 255));
            int boxSize = static_cast<int>(120 * (0.85f + 0.15f * (t < 0.3f ? t / 0.3f : 1.0f)));
            g.FillRectangle(&whiteBrush, (screenW - boxSize) / 2, (screenH / 2) - boxSize, boxSize, boxSize);

            int barW = 420;
            int barH = 14;
            int barX = (screenW - barW) / 2;
            int barY = (screenH / 2) + 60;
            Gdiplus::Pen borderPen(Gdiplus::Color(255, 255, 255, 255), 3);
            g.DrawRectangle(&borderPen, barX, barY, barW, barH);
            g.FillRectangle(&whiteBrush, barX + 4, barY + 4, static_cast<int>((barW - 8) * t), barH - 8);
        }

        POINT ptZero = {0, 0};
        SIZE szWnd = {screenW, screenH};
        BLENDFUNCTION bf = {AC_SRC_OVER, 0, alpha, 0};
        UpdateLayeredWindow(hwnd, hdcScreen, &ptZero, &szWnd, hdcMem, &ptZero, 0, &bf, ULW_ALPHA);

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
    ReleaseDC(nullptr, hdcScreen);
    DestroyWindow(hwnd);
    UnregisterClassW(L"MojangOpeningSplash", wc.hInstance);
    Gdiplus::GdiplusShutdown(gdiplusToken);
}

MyMod& MyMod::getInstance() {
    static MyMod instance;
    return instance;
}

bool MyMod::load() {
    auto modDir = getSelf().getModDir();
    auto soundPath = modDir / "mojang.wav";
    if (std::filesystem::exists(soundPath)) {
        PlaySoundW(soundPath.c_str(), nullptr, SND_FILENAME | SND_ASYNC);
    }
    std::thread([modDir]() { RunSplashAnimation(modDir); }).detach();
    return true;
}

bool MyMod::enable() { return true; }
bool MyMod::disable() { return true; }

} // namespace my_mod

LL_REGISTER_MOD(my_mod::MyMod, my_mod::MyMod::getInstance());
