// Copyright (c) Microsoft Corporation
// Licensed under the MIT License.
#include "inspector.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <future>
#include <thread>

namespace
{
    constexpr UINT_PTR timer = 1;
    constexpr int selectId = 1, copyId = 2, jsonId = 3;
    struct Picker
    {
        HWND owner{}, output{}, select{}, copy{}, json{}, crosshair{};
        std::array<HWND, 4> borders{};
        bool selecting{}, enterDown{}, escapeDown{};
        std::wstring report;
        std::wstring jsonReport;
        std::future<inspector::Snapshot> pending;

        void hideBorders()
        {
            for (HWND border : borders) if (border) ShowWindow(border, SW_HIDE);
            if (crosshair) ShowWindow(crosshair, SW_HIDE);
        }

        void stop(std::wstring message)
        {
            selecting = false;
            hideBorders();
            KillTimer(owner, timer);
            report = std::move(message);
            SetWindowTextW(output, report.c_str());
            EnableWindow(select, TRUE);
            EnableWindow(copy, FALSE);
            EnableWindow(json, FALSE);
            jsonReport.clear();
        }

        void start()
        {
            selecting = true;
            enterDown = (GetAsyncKeyState(VK_RETURN) & 0x8000) != 0;
            escapeDown = (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0;
            EnableWindow(select, FALSE);
            EnableWindow(copy, FALSE);
            EnableWindow(json, FALSE);
            jsonReport.clear();
            SetWindowTextW(output, L"Point at a window. Press Enter to inspect; press Escape to cancel.");
            if (!SetTimer(owner, timer, 32, nullptr)) stop(L"Selection could not start.");
        }

        void frame(const RECT& r)
        {
            const int width = r.right - r.left;
            const int height = r.bottom - r.top;
            constexpr int thickness = 3;
            if (width < thickness * 2 || height < thickness * 2)
            {
                hideBorders();
                return;
            }
            const int rects[][4]{
                {r.left, r.top, width, thickness}, {r.left, r.bottom - thickness, width, thickness},
                {r.left, r.top, thickness, height}, {r.right - thickness, r.top, thickness, height}
            };
            for (size_t i = 0; i < borders.size(); ++i)
            {
                const auto& edge = rects[i];
                if (borders[i]) SetWindowPos(borders[i], HWND_TOPMOST, edge[0], edge[1], edge[2], edge[3],
                                             SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_NOOWNERZORDER);
            }
        }

        void tick()
        {
            if (pending.valid())
            {
                if (pending.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
                try
                {
                    auto result = pending.get();
                    stop(std::move(result.text));
                    jsonReport = std::move(result.json);
                    EnableWindow(copy, !jsonReport.empty());
                    EnableWindow(json, !jsonReport.empty());
                }
                catch (...) { stop(L"Inspection failed."); }
                return;
            }
            if (!selecting) return;
            const bool esc = (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0;
            const bool enter = (GetAsyncKeyState(VK_RETURN) & 0x8000) != 0;
            if (esc && !escapeDown)
            {
                stop(L"Selection cancelled.");
                return;
            }
            escapeDown = esc;
            const bool confirm = enter && !enterDown;
            enterDown = enter;
            POINT p{};
            HWND target = GetCursorPos(&p) ? GetAncestor(WindowFromPoint(p), GA_ROOT) : nullptr;
            const auto id = inspector::identity(target);
            RECT bounds{};
            if (!target || target == owner || !id.pid || id.pid == GetCurrentProcessId() ||
                !IsWindowVisible(target) || IsIconic(target))
            {
                hideBorders();
                return;
            }
            if (FAILED(DwmGetWindowAttribute(target, DWMWA_EXTENDED_FRAME_BOUNDS, &bounds, sizeof(bounds))) &&
                !GetWindowRect(target, &bounds))
            {
                hideBorders();
                return;
            }
            if (!confirm)
            {
                frame(bounds);
                if (crosshair) SetWindowPos(crosshair, HWND_TOPMOST, p.x + 8, p.y + 8, 20, 20,
                                            SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_NOOWNERZORDER);
                return;
            }
            selecting = false;
            hideBorders();
            SetWindowTextW(output, L"Reading selected window...");
            try
            {
                std::promise<inspector::Snapshot> promise;
                pending = promise.get_future();
                std::thread([target, id, completion = std::move(promise)]() mutable {
                    try { completion.set_value(inspector::inspect(target, id)); }
                    catch (...) { completion.set_exception(std::current_exception()); }
                }).detach();
            }
            catch (...)
            {
                pending = {};
                stop(L"Could not start inspection.");
            }
        }

        void layout()
        {
            RECT r{};
            GetClientRect(owner, &r);
            const int margin = 10;
            MoveWindow(select, margin, margin, 160, 32, TRUE);
            MoveWindow(copy, 180, margin, 160, 32, TRUE);
            MoveWindow(json, 350, margin, 160, 32, TRUE);
            MoveWindow(output, margin, 52, (std::max)(0L, r.right - 2L * margin), (std::max)(0L, r.bottom - 62), TRUE);
        }
    };
    Picker picker;

    LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
    {
        switch (msg)
        {
        case WM_CREATE:
            picker.owner = hwnd;
            picker.select = CreateWindowW(L"BUTTON", L"&Select window", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                          0, 0, 0, 0, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(selectId)), nullptr, nullptr);
            picker.copy = CreateWindowW(L"BUTTON", L"&Copy diagnostics", WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_DISABLED,
                                        0, 0, 0, 0, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(copyId)), nullptr, nullptr);
            picker.json = CreateWindowW(L"BUTTON", L"Copy &JSON", WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_DISABLED,
                                        0, 0, 0, 0, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(jsonId)), nullptr, nullptr);
            picker.output = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"Select a window to see its details.",
                                            WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_READONLY,
                                            0, 0, 0, 0, hwnd, nullptr, nullptr, nullptr);
            if (!picker.select || !picker.copy || !picker.json || !picker.output) return -1;
            picker.crosshair = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                                                L"STATIC", L"+", WS_POPUP | SS_CENTER | SS_CENTERIMAGE,
                                                0, 0, 1, 1, hwnd, nullptr, nullptr, nullptr);
            if (picker.crosshair && !SetLayeredWindowAttributes(picker.crosshair, 0, 245, LWA_ALPHA))
            {
                DestroyWindow(picker.crosshair);
                picker.crosshair = nullptr;
            }
            for (auto& border : picker.borders)
            {
                border = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                                         L"STATIC", nullptr, WS_POPUP | SS_BLACKRECT, 0, 0, 1, 1,
                                         hwnd, nullptr, nullptr, nullptr);
                if (border && !SetLayeredWindowAttributes(border, 0, 230, LWA_ALPHA))
                {
                    DestroyWindow(border);
                    border = nullptr;
                }
            }
            return 0;
        case WM_SIZE: if (picker.output) picker.layout(); return 0;
        case WM_DPICHANGED:
        {
            const auto& r = *reinterpret_cast<const RECT*>(lp);
            SetWindowPos(hwnd, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }
        case WM_COMMAND:
            if (LOWORD(wp) == selectId && !picker.selecting && !picker.pending.valid()) picker.start();
            if ((LOWORD(wp) == copyId || LOWORD(wp) == jsonId) && !picker.jsonReport.empty() &&
                !inspector::copyToClipboard(hwnd, LOWORD(wp) == jsonId ? picker.jsonReport : picker.report))
                MessageBoxW(hwnd, L"Clipboard unavailable. Try again.", L"Window Inspector", MB_OK | MB_ICONWARNING);
            return 0;
        case WM_TIMER: if (wp == timer) picker.tick(); return 0;
        case WM_DESTROY:
            KillTimer(hwnd, timer);
            for (auto& border : picker.borders) if (border) DestroyWindow(border);
            if (picker.crosshair) DestroyWindow(picker.crosshair);
            PostQuitMessage(0);
            return 0;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show)
{
    if (!SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) return 1;
    WNDCLASSW klass{};
    klass.lpfnWndProc = windowProc;
    klass.hInstance = instance;
    klass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    klass.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
    klass.lpszClassName = L"PowerToysWindowInspectorPrototype";
    if (!RegisterClassW(&klass)) return 2;
    HWND window = CreateWindowW(klass.lpszClassName, L"Window Inspector prototype", WS_OVERLAPPEDWINDOW,
                                CW_USEDEFAULT, CW_USEDEFAULT, 720, 500, nullptr, nullptr, instance, nullptr);
    if (!window) return 3;
    ShowWindow(window, show);
    MSG msg{};
    int result;
    while ((result = GetMessageW(&msg, nullptr, 0, 0)) > 0)
    {
        if (picker.selecting || !IsDialogMessageW(window, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    return result < 0 ? 4 : static_cast<int>(msg.wParam);
}
