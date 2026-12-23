#include "inspector.h"
#include <iostream>

int main()
{
    if (inspector::extent(RECT{-1200, -40, -800, 160}) != L"-1200, -40    400 x 200")
        return 1;
    HWND control = CreateWindowW(L"STATIC", L"Window \u03a9", WS_POPUP,
                                 0, 0, 100, 50, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!control) return 2;
    const auto id = inspector::identity(control);
    const auto report = inspector::inspect(control, id);
    DestroyWindow(control);
    if (id.pid != GetCurrentProcessId() || id.tid != GetCurrentThreadId()) return 3;
    if (report.text.find(L"Window \u03a9") == std::wstring::npos ||
        report.text.find(L"Process ID: " + std::to_wstring(id.pid)) == std::wstring::npos) return 4;
    if (inspector::inspect(control, id).text != L"Selection is no longer available.") return 5;
    if (inspector::jsonString(L"line\n\"\\") != L"\"line\\u000a\\\"\\\\\"" ||
        report.json.find(L"\"Process ID\":\"" + std::to_wstring(id.pid) + L"\"") == std::wstring::npos) return 6;
    std::cout << "Window Inspector smoke checks passed\n";
}
