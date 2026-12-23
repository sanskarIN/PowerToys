# Window Inspector: local design prototype

A fork-only experiment for [#37664](https://github.com/microsoft/PowerToys/issues/37664) and the window-identification subset of [#45806](https://github.com/microsoft/PowerToys/issues/45806). [#39806](https://github.com/microsoft/PowerToys/issues/39806) was closed as a duplicate; do not reopen or auto-close either feature request. Maintainer approach approval is not recorded. No Runner, Settings, installer, CI, signing, or PowerToys solution wiring exists.

Use Select window, move the pointer over a visible top-level window, then press Enter. Escape cancels without examining or saving process details. An outlined rectangle identifies the currently pointed-at window. Copy Diagnostics and Copy JSON are explicit; a standard read-only text field supports copying selected text. No hooks, system-wide shortcut, elevation, process management, disk writes, or background polling when idle. The picker ignores its own process. Sampling rather than intercepting clicks keeps the prototype independent of global hook mechanics. A click-through plus marker follows the pointer while it is over a selectable window.

The inspector uses documented HWND, DWM, monitor and limited process-query APIs. The background query rechecks PID/TID before and after reading; same-process HWND reuse remains possible. Hosted app windows identify their HWND owner, not necessarily the application the user expects. Secure desktops, inaccessible image paths, offscreen windows, missing metadata and unavailable DWM bounds are not inferred. Title length is capped at 1023 characters. Window frame and outline use physically addressed screen coordinates in a per-monitor-v2 process; target window DPI and client-area units are labeled separately.

## Reproduce
In a VS Developer Command Prompt (Windows SDK, x64 initially), from this directory:

```cmd
cl /nologo /std:c++20 /EHsc /W4 /DUNICODE /D_UNICODE main.cpp /Fe:WindowInspector.exe /link /SUBSYSTEM:WINDOWS user32.lib dwmapi.lib
cl /nologo /std:c++20 /EHsc /W4 /DUNICODE /D_UNICODE smoke.cpp /Fe:WindowInspectorSmoke.exe /link user32.lib dwmapi.lib
WindowInspectorSmoke.exe
```

No execution is claimed by this document. Next manual checks: Notepad, Explorer, Unicode titles, independent windows of the same process, rapid cancellation, process exit during selection, inaccessible process paths, mixed DPI monitors with negative virtual coordinates, clipboard content only after explicit Copy, keyboard tab navigation and high contrast. ARM64, fullscreen, accessibility tooling, and elevated/hosted windows need separate verification.

If maintainers want this to extend a common picker rather than become a standalone module, retain the small query separation but replace the standalone prototype UI. Before integration agree on UX, crosshair implementation, support boundaries, localization, accessibility, lifecycle and test requirements. Shell actions and process architecture are intentionally not implemented here.
