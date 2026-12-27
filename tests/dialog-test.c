#include <windows.h>
#include <stdio.h>
#include <assert.h>
#include "obs_api.h"
#include "resource.h"

IMPORT bool obs_startup(const char *, const char *, void *);
IMPORT void obs_shutdown(void);
IMPORT int obs_open_module(obs_module_t **, const char *, const char *);
IMPORT bool obs_init_module(obs_module_t *);
IMPORT void test_event(int);
IMPORT void test_menu(void);

static HWND show_dialog(void)
{
    test_menu();
    HWND h = FindWindowW(L"#32770", L"Back2Time  ·  自动录屏");
    DWORD pid;
    assert(h && GetWindowThreadProcessId(h, &pid) && pid == GetCurrentProcessId());
    return h;
}

static void click(HWND dialog, int id)
{
    SendDlgItemMessageW(dialog, id, BM_CLICK, 0, 0);
}

static void snapshot(HWND hwnd)
{
    RECT r;
    GetWindowRect(hwnd, &r);
    int width = r.right - r.left, height = r.bottom - r.top;
    HDC screen = GetDC(hwnd);
    HDC dc = CreateCompatibleDC(screen);
    BITMAPINFO bi = {.bmiHeader = {.biSize = sizeof(BITMAPINFOHEADER),
        .biWidth = width, .biHeight = height, .biPlanes = 1, .biBitCount = 32}};
    void *bits;
    HBITMAP buf = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    HGDIOBJ prev = SelectObject(dc, buf);
    assert(PrintWindow(hwnd, dc, 0));
    GdiFlush();
    BITMAPFILEHEADER head = {.bfType = 0x4D42,
        .bfOffBits = sizeof(head) + sizeof(bi.bmiHeader)};
    head.bfSize = head.bfOffBits + width * height * 4;
    FILE *f = fopen("dialog.bmp", "wb");
    assert(f);
    fwrite(&head, sizeof(head), 1, f);
    fwrite(&bi.bmiHeader, sizeof(bi.bmiHeader), 1, f);
    fwrite(bits, 4, width * height, f);
    fclose(f);
    SelectObject(dc, prev);
    DeleteObject(buf);
    DeleteDC(dc);
    ReleaseDC(hwnd, screen);
}

static BOOL CALLBACK find_expected_control(HWND hwnd, LPARAM ctx)
{
    wchar_t type[128], text[512];
    GetClassNameW(hwnd, type, 128);
    GetWindowTextW(hwnd, text, 512);
#ifdef B2T_EXPECT_CONFLICT
    if (!wcscmp(type, L"Static") && wcsstr(text, L"为保护原文件，安装程序没有替换它。"))
#else
    if (!wcscmp(type, L"Button") && wcsstr(text, L"Back2Time"))
#endif
        *(BOOL *)ctx = TRUE;
    return TRUE;
}

static void cancel_installer(STARTUPINFOW *si)
{
    PROCESS_INFORMATION pi;
    wchar_t command[] = L"Back2Time-1.0.0-Setup-x64.exe";
    assert(CreateProcessW(NULL, command, NULL, NULL, FALSE, 0, NULL, NULL, si, &pi));
    HWND window = NULL;
    for (int i = 0; i < 60 && !window; i++) {
        Sleep(100);
        window = FindWindowW(NULL, L"Back2Time 1.0.0  ·  OBS 自动录屏");
    }
    DWORD pid;
    if (!window || !GetWindowThreadProcessId(window, &pid) || pid != pi.dwProcessId) {
        TerminateProcess(pi.hProcess, 1);
        assert(!"installer prompt not found");
    }
    BOOL found = FALSE;
    for (int i = 0; i < 30 && !found; i++) {
        Sleep(100);
        EnumChildWindows(window, find_expected_control, (LPARAM)&found);
    }
    PostMessageW(window, WM_CLOSE, 0, 0);
    assert(WaitForSingleObject(pi.hProcess, 5000) == WAIT_OBJECT_0);
    DWORD code;
    assert(GetExitCodeProcess(pi.hProcess, &code));
#ifdef B2T_EXPECT_CONFLICT
    assert(code == 1 && found);
    puts("PASS  v1 installer refused to replace a different plugin");
#else
    assert(!code && found);
    puts("PASS  installer confirmation screen and cancel without system installation");
#endif
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
}

int main(void)
{
    // A private desktop isolates window enumeration and focus from the user.
    wchar_t name[80];
    swprintf(name, 80, L"Back2Time-QA-%lu", GetCurrentProcessId());
    HDESK original = GetThreadDesktop(GetCurrentThreadId());
    HDESK desktop = CreateDesktopW(name, NULL, NULL, 0, GENERIC_ALL, NULL);
    assert(desktop && SetThreadDesktop(desktop));
    STARTUPINFOW si = {.cb = sizeof(si), .lpDesktop = name};
    cancel_installer(&si);
    PROCESS_INFORMATION pi;
    wchar_t fixture[] = L"b2t-fixture.exe 试录-窗口-42";
    assert(CreateProcessW(NULL, fixture, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi));
    WaitForInputIdle(pi.hProcess, 3000);
    assert(obs_startup("en-US", "config", NULL));
    obs_module_t *mod = NULL;
    assert(!obs_open_module(&mod, "back2time.dll", "."));
    assert(obs_init_module(mod));
    test_event(OBS_FRONTEND_EVENT_FINISHED_LOADING);
    HWND h = show_dialog();
    assert(!IsDlgButtonChecked(h, IDC_ENABLE));
    click(h, IDC_ENABLE);
    click(h, IDOK);
    assert(IsWindow(h)); // no empty enabled rule
    click(h, IDC_REFRESH);
    int idx = SendDlgItemMessageW(h, IDC_PICK, CB_FINDSTRING, (WPARAM)-1, (LPARAM)L"[b2t-fixture.exe]");
    assert(idx > 0);
    HWND combo = GetDlgItem(h, IDC_PICK);
    SendMessageW(combo, CB_SETCURSEL, idx, 0);
    SendMessageW(h, WM_COMMAND, MAKEWPARAM(IDC_PICK, CBN_SELCHANGE), (LPARAM)combo);
    wchar_t text[512];
    GetDlgItemTextW(h, IDC_TITLE, text, ARRAYSIZE(text));
    assert(!wcscmp(text, L"试录-窗口-42"));
    click(h, IDC_CHECK);
    GetDlgItemTextW(h, IDC_RESULT, text, ARRAYSIZE(text));
    assert(wcsstr(text, L"当前已匹配"));
    click(h, IDC_AUTOSTOP);
    SetDlgItemInt(h, IDC_SECONDS, 0, FALSE);
    click(h, IDOK);
    assert(IsWindow(h)); // invalid delay
    SetDlgItemInt(h, IDC_SECONDS, 15, FALSE);
    click(h, IDC_CHECK);
    snapshot(h);
    click(h, IDC_CLEAR_TITLE);
    assert(!GetWindowTextLengthW(GetDlgItem(h, IDC_TITLE)));
    SetDlgItemTextW(h, IDC_TITLE, L"  新规则-中文   ");
    click(h, IDOK);
    assert(!IsWindow(h));
    h = show_dialog();
    GetDlgItemTextW(h, IDC_TITLE, text, ARRAYSIZE(text));
    assert(!wcscmp(text, L"新规则-中文"));
    assert(GetDlgItemInt(h, IDC_SECONDS, NULL, FALSE) == 15);
    assert(IsDlgButtonChecked(h, IDC_AUTOSTOP) && IsDlgButtonChecked(h, IDC_ENABLE));
    click(h, IDC_CLEAR_EXE);
    click(h, IDCANCEL);
    h = show_dialog();
    GetDlgItemTextW(h, IDC_EXE, text, ARRAYSIZE(text));
    assert(!wcscmp(text, L"b2t-fixture.exe"));
    test_event(OBS_FRONTEND_EVENT_EXIT);
    assert(!IsWindow(h));
    obs_shutdown();
    TerminateProcess(pi.hProcess, 0);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    SetThreadDesktop(original);
    CloseDesktop(desktop);
    puts("PASS  dialog, window picker, match preview, validation, save, cancel, unload");
}
