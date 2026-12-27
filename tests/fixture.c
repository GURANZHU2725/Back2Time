// A synthetic target for integration tests. Does not steal keyboard focus.
#include <windows.h>

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR title, int show)
{
    (void)previous;
    (void)show;
    HWND hwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", title,
                                WS_POPUP, -30000, -30000, 20, 20, NULL, NULL, instance, NULL);
    if (!hwnd)
        return 1;
    if (wcscmp(title, L"hidden"))
        ShowWindow(hwnd, SW_SHOWNOACTIVATE);
    MSG msg;
    SetTimer(hwnd, 1, 120000, NULL);
    if (!wcscmp(title, L"change-title"))
        SetTimer(hwnd, 2, 100, NULL);
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (msg.message == WM_TIMER && msg.wParam == 2) {
            BOOL match = GetFileAttributesW(L"qa-matched") != INVALID_FILE_ATTRIBUTES;
            SetWindowTextW(hwnd, match ? L"Back2Time-试录-QA-42" : L"waiting");
            continue;
        }
        if (msg.message == WM_TIMER || msg.message == WM_CLOSE)
            break;
        DispatchMessageW(&msg);
    }
    DestroyWindow(hwnd);
    return 0;
}
