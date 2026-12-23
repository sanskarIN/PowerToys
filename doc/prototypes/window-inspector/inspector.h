// Copyright (c) Microsoft Corporation
// Licensed under the MIT License.
#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <dwmapi.h>
#include <optional>
#include <string>
#include <sstream>
#include <vector>

namespace inspector
{
    struct Identity
    {
        DWORD pid{};
        DWORD tid{};
        bool operator==(const Identity&) const = default;
    };

    inline Identity identity(HWND window)
    {
        Identity id;
        id.tid = GetWindowThreadProcessId(window, &id.pid);
        return id;
    }

    struct ProcessHandle
    {
        HANDLE value;
        ~ProcessHandle() { if (value) CloseHandle(value); }
        ProcessHandle(const ProcessHandle&) = delete;
        ProcessHandle& operator=(const ProcessHandle&) = delete;
        explicit ProcessHandle(HANDLE handle) : value(handle) {}
    };

    inline std::optional<std::wstring> imagePath(Identity id)
    {
        const ProcessHandle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id.pid));
        if (!process.value) return {};
        std::wstring path(32768, L'\0');
        DWORD length = static_cast<DWORD>(path.size());
        if (!QueryFullProcessImageNameW(process.value, 0, path.data(), &length)) return {};
        path.resize(length);
        return path;
    }

    inline std::wstring extent(const RECT& rect)
    {
        std::wostringstream value;
        value << rect.left << L", " << rect.top << L"    "
              << static_cast<long long>(rect.right) - rect.left << L" x "
              << static_cast<long long>(rect.bottom) - rect.top;
        return value.str();
    }

    inline bool copyToClipboard(HWND owner, const std::wstring& value)
    {
        const auto bytes = (value.size() + 1) * sizeof(wchar_t);
        HGLOBAL data = GlobalAlloc(GMEM_MOVEABLE, bytes);
        if (!data) return false;
        void* storage = GlobalLock(data);
        if (!storage)
        {
            GlobalFree(data);
            return false;
        }
        CopyMemory(storage, value.c_str(), bytes);
        GlobalUnlock(data);
        if (!OpenClipboard(owner))
        {
            GlobalFree(data);
            return false;
        }
        const bool copied = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, data);
        CloseClipboard();
        if (!copied) GlobalFree(data);
        return copied;
    }

    struct Snapshot
    {
        std::wstring text;
        std::wstring json;
    };

    inline std::wstring jsonString(const std::wstring& value)
    {
        constexpr wchar_t hex[] = L"0123456789abcdef";
        std::wstring escaped(1, L'"');
        for (const auto ch : value)
        {
            if (ch == L'"' || ch == L'\\') escaped += L'\\';
            if (ch < 32)
            {
                escaped += L"\\u00";
                escaped += hex[(ch >> 4) & 15];
                escaped += hex[ch & 15];
            }
            else escaped += ch;
        }
        return escaped + L'"';
    }

    inline Snapshot inspect(HWND window, Identity expected)
    {
        if (!expected.pid || identity(window) != expected) return {L"Selection is no longer available.", {}};
        wchar_t title[1024]{}, className[256]{};
        const auto titleLength = GetWindowTextW(window, title, ARRAYSIZE(title));
        const auto classLength = GetClassNameW(window, className, ARRAYSIZE(className));
        auto path = imagePath(expected);
        RECT outer{}, client{}, frame{};
        MONITORINFOEXW monitor{};
        monitor.cbSize = sizeof(monitor);
        std::wostringstream handle;
        handle << static_cast<const void*>(window);
        const auto dpi = GetDpiForWindow(window);
        const bool display = GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONULL),
                                             reinterpret_cast<MONITORINFO*>(&monitor)) != FALSE;
        using Value = std::optional<std::wstring>;
        const std::vector<std::pair<const wchar_t*, Value>> fields{
            {L"Window title", titleLength ? Value{title} : std::nullopt},
            {L"Window class", classLength ? Value{className} : std::nullopt},
            {L"HWND", handle.str()},
            {L"Process ID", std::to_wstring(expected.pid)},
            {L"Thread ID", std::to_wstring(expected.tid)},
            {L"Process name", path ? Value{path->substr(path->find_last_of(L"\\/") + 1)} : std::nullopt},
            {L"Executable path", path},
            {L"Visible", Value{IsWindowVisible(window) ? L"Yes" : L"No"}},
            {L"State", Value{IsIconic(window) ? L"Minimized" : IsZoomed(window) ? L"Maximized" : L"Normal"}},
            {L"Foreground", Value{GetForegroundWindow() == window ? L"Yes" : L"No"}},
            {L"Window rectangle (caller physical screen pixels)", GetWindowRect(window, &outer) ? Value{extent(outer)} : std::nullopt},
            {L"Client rectangle (window client units)", GetClientRect(window, &client) ? Value{extent(client)} : std::nullopt},
            {L"DWM frame (physical screen pixels)", SUCCEEDED(DwmGetWindowAttribute(window, DWMWA_EXTENDED_FRAME_BOUNDS, &frame, sizeof(frame))) ? Value{extent(frame)} : std::nullopt},
            {L"Monitor", display ? Value{monitor.szDevice} : std::nullopt},
            {L"Monitor bounds", display ? Value{extent(monitor.rcMonitor)} : std::nullopt},
            {L"Monitor work area", display ? Value{extent(monitor.rcWork)} : std::nullopt},
            {L"Window effective DPI", dpi ? Value{std::to_wstring(dpi)} : std::nullopt}
        };
        if (identity(window) != expected) return {L"Selection changed while inspecting; try again.", {}};
        Snapshot snapshot{ {}, L"{" };
        for (const auto& [name, value] : fields)
        {
            if (!snapshot.text.empty())
            {
                snapshot.text += L"\r\n";
                snapshot.json += L",";
            }
            snapshot.text += std::wstring(name) + L": " + value.value_or(L"Unavailable");
            snapshot.json += jsonString(name) + L":" + (value ? jsonString(*value) : L"null");
        }
        snapshot.json += L"}";
        return snapshot;
    }
}
